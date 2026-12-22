// Tests/UltraCloud/test_usage.cpp
// How much an account holds and how much it may (GetUsage): each service's own
// answer read into one StorageUsage, a provider without the call, and an upload
// the account has no room for (ResultCode::StorageFull).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include <UltraCloud/UltraCloudDropbox.h>
#include <UltraCloud/UltraCloudGoogleDrive.h>
#include <UltraCloud/UltraCloudMemory.h>
#include <UltraCloud/UltraCloudNextcloud.h>
#include <UltraCloud/UltraCloudOneDrive.h>
#include <UltraCloud/UltraCloudService.h>
#include <UltraCloud/UltraCloudWebDav.h>
#include "../../UltraCloud/ui/UltraCloudResultText.h"

#include <filesystem>
#include <fstream>
#include <string>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

using namespace UltraCloud;

namespace {

// Answers every request with `status` and `body`, and keeps the last request.
struct Canned {
    int status = 200;
    std::string body;
    UltraNetHttpRequest asked;

    HttpFn Http() {
        return [this](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
            asked = req;
            resp.statusCode = status;
            resp.body.assign(body.begin(), body.end());
            UltraNetResult r;
            r.success = status < 400;
            if (!r.success) r.message = "HTTP " + std::to_string(status);
            return r;
        };
    }
};

Credentials Token() { Credentials c; c.token = "t"; return c; }

std::string QuotaXml(const std::string& used, const std::string& available) {
    return "<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\"><d:response>"
           "<d:href>/remote.php/dav/files/erika/</d:href><d:propstat><d:prop>"
           "<d:quota-used-bytes>" + used + "</d:quota-used-bytes>"
           "<d:quota-available-bytes>" + available + "</d:quota-available-bytes>"
           "</d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response></d:multistatus>";
}

struct TempFile {
    std::filesystem::path path;
    explicit TempFile(std::size_t bytes) {
        path = std::filesystem::temp_directory_path() / "uctest-usage.bin";
        std::ofstream(path, std::ios::binary) << std::string(bytes, 'x');
    }
    ~TempFile() { std::error_code ec; std::filesystem::remove(path, ec); }
    std::string Utf8() const { return UltraCanvas::PathToUtf8(path); }
};

} // namespace

TEST(usage_free_bytes) {
    StorageUsage u;
    REQUIRE(!u.HasLimit());
    REQUIRE_EQ(u.FreeBytes(), (int64_t)StorageUsage::kUnknown);
    u.usedBytes = 30; u.limitBytes = 100;
    REQUIRE(u.HasLimit());
    REQUIRE_EQ(u.FreeBytes(), (int64_t)70);
    u.limitBytes = 20;   // lowered under what is there
    REQUIRE_EQ(u.FreeBytes(), (int64_t)0);
    u.unlimited = true;
    REQUIRE(!u.HasLimit());
    REQUIRE_EQ(u.FreeBytes(), (int64_t)StorageUsage::kUnknown);
}

TEST(usage_webdav_quota_properties) {
    StorageUsage u;
    REQUIRE(ParseQuota(QuotaXml("1000", "4000"), u));
    REQUIRE_EQ(u.usedBytes, (int64_t)1000);
    REQUIRE_EQ(u.limitBytes, (int64_t)5000);
    REQUIRE_EQ(u.FreeBytes(), (int64_t)4000);

    // Over 2 GB, and full.
    REQUIRE(ParseQuota(QuotaXml("5368709120", "0"), u));
    REQUIRE_EQ(u.limitBytes, (int64_t)5368709120LL);
    REQUIRE_EQ(u.FreeBytes(), (int64_t)0);

    // Nextcloud: -3 no limit, -2 not known.
    REQUIRE(ParseQuota(QuotaXml("1000", "-3"), u));
    REQUIRE(u.unlimited);
    REQUIRE(!u.HasLimit());
    REQUIRE(ParseQuota(QuotaXml("1000", "-2"), u));
    REQUIRE(!u.unlimited);
    REQUIRE(!u.HasLimit());

    // A server without the properties: empty elements in a 404 propstat.
    REQUIRE(!ParseQuota("<D:multistatus xmlns:D=\"DAV:\"><D:response><D:href>/</D:href>"
                        "<D:propstat><D:prop><D:quota-used-bytes/><D:quota-available-bytes/>"
                        "</D:prop><D:status>HTTP/1.1 404 Not Found</D:status></D:propstat>"
                        "</D:response></D:multistatus>", u));
    REQUIRE(!ParseQuota("", u));
}

TEST(usage_nextcloud_asks_the_users_root) {
    Canned server;
    server.status = 207;
    server.body = QuotaXml("1000", "4000");
    NextcloudProvider nextcloud(server.Http());
    Account a; a.serverUrl = "https://cloud.example.com"; a.username = "erika";
    StorageUsage u;
    REQUIRE(nextcloud.GetUsage(a, Token(), u).IsOk());
    REQUIRE_EQ(u.limitBytes, (int64_t)5000);
    REQUIRE_EQ(server.asked.url,
               std::string("https://cloud.example.com/remote.php/dav/files/erika/"));
    REQUIRE_EQ(server.asked.customMethod, std::string("PROPFIND"));
    REQUIRE_EQ(server.asked.headers.Get("Depth"), std::string("0"));

    server.body = "<d:multistatus xmlns:d=\"DAV:\"/>";
    REQUIRE(nextcloud.GetUsage(a, Token(), u).code == ResultCode::Unsupported);
    server.status = 401;
    REQUIRE(nextcloud.GetUsage(a, Token(), u).code == ResultCode::AuthFailed);
}

TEST(usage_dropbox_individual_and_team) {
    Canned server;
    DropboxProvider dropbox(server.Http());
    StorageUsage u;
    server.body = R"({"used":314159265,"allocation":{".tag":"individual","allocated":10000000000}})";
    REQUIRE(dropbox.GetUsage({}, Token(), u).IsOk());
    REQUIRE_EQ(server.asked.url, std::string("https://api.dropboxapi.com/2/users/get_space_usage"));
    REQUIRE_EQ(u.usedBytes, (int64_t)314159265);
    REQUIRE_EQ(u.limitBytes, (int64_t)10000000000LL);

    // In a team the space is shared, unless the member has a limit of their own.
    server.body = R"({"used":5,"allocation":{".tag":"team","used":700,"allocated":1000,"user_within_team_space_allocated":0}})";
    REQUIRE(dropbox.GetUsage({}, Token(), u).IsOk());
    REQUIRE_EQ(u.usedBytes, (int64_t)700);
    REQUIRE_EQ(u.limitBytes, (int64_t)1000);
    server.body = R"({"used":5,"allocation":{".tag":"team","used":700,"allocated":1000,"user_within_team_space_allocated":50}})";
    REQUIRE(dropbox.GetUsage({}, Token(), u).IsOk());
    REQUIRE_EQ(u.usedBytes, (int64_t)5);
    REQUIRE_EQ(u.limitBytes, (int64_t)50);
}

TEST(usage_onedrive_and_google_drive) {
    Canned server;
    StorageUsage u;
    OneDriveProvider onedrive(server.Http());
    server.body = R"({"quota":{"total":5368709120,"used":1073741824,"remaining":4294967296,"state":"normal"}})";
    REQUIRE(onedrive.GetUsage({}, Token(), u).IsOk());
    REQUIRE_EQ(u.usedBytes, (int64_t)1073741824);
    REQUIRE_EQ(u.FreeBytes(), (int64_t)4294967296LL);

    GoogleDriveProvider google(server.Http());
    server.body = R"({"storageQuota":{"limit":"16106127360","usage":"6442450944","usageInDrive":"1"}})";
    REQUIRE(google.GetUsage({}, Token(), u).IsOk());
    REQUIRE_EQ(u.usedBytes, (int64_t)6442450944LL);
    REQUIRE_EQ(u.limitBytes, (int64_t)16106127360LL);
    // No "limit": an account without one.
    server.body = R"({"storageQuota":{"usage":"12"}})";
    REQUIRE(google.GetUsage({}, Token(), u).IsOk());
    REQUIRE(u.unlimited);
    REQUIRE_EQ(u.usedBytes, (int64_t)12);
}

TEST(usage_a_full_storage_is_told_from_other_refusals) {
    Canned server;
    TempFile file(10);
    Account dav; dav.serverUrl = "https://dav.example.org"; dav.username = "u";
    WebDavProvider webdav(server.Http());
    server.status = 507;
    REQUIRE(webdav.Upload(dav, Token(), file.Utf8(), "/a.bin").code == ResultCode::StorageFull);

    DropboxProvider dropbox(server.Http());
    server.status = 409;
    server.body = R"({"error_summary":"path/insufficient_space/..","error":{".tag":"path"}})";
    const Result full = dropbox.Upload({}, Token(), file.Utf8(), "/a.bin");
    REQUIRE(full.code == ResultCode::StorageFull);
    REQUIRE_EQ(full.httpStatus, 409);
    REQUIRE(!DescribeResult(full).empty());
    REQUIRE(DescribeResult(full) != DescribeResult(Result::Error(ResultCode::Unknown, "")));
    server.body = R"({"error_summary":"path/conflict/file/..","error":{".tag":"path"}})";
    REQUIRE(dropbox.Upload({}, Token(), file.Utf8(), "/a.bin").code == ResultCode::Server);

    // Google's 403: full in one case, not allowed in the other.
    GoogleDriveProvider google(server.Http());
    StorageUsage u;
    server.status = 403;
    server.body = R"({"error":{"code":403,"message":"Quota exceeded.","errors":[{"reason":"storageQuotaExceeded"}]}})";
    REQUIRE(google.GetUsage({}, Token(), u).code == ResultCode::StorageFull);
    server.body = R"({"error":{"code":403,"message":"No.","errors":[{"reason":"insufficientFilePermissions"}]}})";
    REQUIRE(google.GetUsage({}, Token(), u).code == ResultCode::AuthFailed);
}

TEST(usage_through_the_service) {
    RegisterBuiltInProviders();
    MemoryProvider::Clear();
    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-usage", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);

    Account demo; demo.providerId = "memory"; demo.username = "erika";
    REQUIRE(service.AddAccount(demo, {}, false).IsOk());
    StorageUsage u;
    REQUIRE(service.GetUsage(demo.accountId, u).IsOk());
    REQUIRE(u.unlimited);
    REQUIRE_EQ(u.usedBytes, (int64_t)0);

    MemoryProvider::SetLimit(demo.accountId, 25);
    TempFile file(10);
    REQUIRE(service.Upload(demo.accountId, file.Utf8(), "/1.bin").IsOk());
    REQUIRE(service.Upload(demo.accountId, file.Utf8(), "/2.bin").IsOk());
    REQUIRE(service.Upload(demo.accountId, file.Utf8(), "/3.bin").code == ResultCode::StorageFull);
    // The file it replaces makes room for the new one.
    REQUIRE(service.Upload(demo.accountId, file.Utf8(), "/2.bin").IsOk());
    REQUIRE(service.GetUsage(demo.accountId, u).IsOk());
    REQUIRE_EQ(u.usedBytes, (int64_t)20);
    REQUIRE_EQ(u.FreeBytes(), (int64_t)5);
    // More storage, and the upload goes through.
    MemoryProvider::SetLimit(demo.accountId, 100);
    REQUIRE(service.Upload(demo.accountId, file.Utf8(), "/3.bin").IsOk());

    // FTP has no way to ask.
    Account ftp; ftp.providerId = "ftp"; ftp.username = "erika"; ftp.serverUrl = "ftp://ftp.example.org";
    REQUIRE(service.AddAccount(ftp, {}, false).IsOk());
    REQUIRE(service.GetUsage(ftp.accountId, u).code == ResultCode::Unsupported);
    MemoryProvider::Clear();
}

// Tests/UltraCloud/test_ultraos.cpp
// The ULTRA OS Cloud: what it asks the portal and what it asks the object
// storage behind the links, that the account's token goes to the first alone,
// what happens to an upload that does not get through, and the sign-in.
// Everything against a fake portal and storage in this file; the last test
// runs against real ones when it is told where they are
// (ULTRACLOUD_TEST_ULTRAOS_URL, _TOKEN).
// Version: 0.3.0 - a sign-in that runs out during an upload
// Version: 0.2.0 - a file handed over to somebody without an account
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include <UltraCloud/UltraCloudAccounts.h>
#include <UltraCloud/UltraCloudLog.h>
#include <UltraCloud/UltraCloudService.h>
#include <UltraCloud/UltraCloudUltraOs.h>

#include <DataFormats/UltraCanvasJSON.h>
#include <UltraNet/UltraNetCore.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

using namespace UltraCloud;
namespace JSON = UltraCanvas::JSON;
using UltraCanvas::JSONValue;
namespace fs = std::filesystem;

namespace {

constexpr const char* kStore  = "https://store.test";
constexpr const char* kBucket = "https://abc.eu.r2.example/files/f/";

JSONValue Parsed(const std::string& text) {
    UltraCanvas::JSONParseResult result;
    return JSON::Parse(text, &result);
}

struct Asked { std::string method, url, authorization, body, ifNoneMatch, contentLength, file; int64_t length, from; };

// The portal and the storage in one: `answer` maps an endpoint ("upload") or
// "PUT" / "GET" of the storage to a status and a body.
struct Fake {
    std::vector<Asked> asked;
    std::function<std::pair<int, std::string>(const std::string& what, const JSONValue& body)> answer;

    HttpFn Http() {
        return [this](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
            const bool portal = req.url.rfind(kStore, 0) == 0;
            const std::string method = req.method == UltraNetHttpMethod::Put ? "PUT"
                                     : req.method == UltraNetHttpMethod::Post ? "POST" : "GET";
            const std::string body(req.body.begin(), req.body.end());
            asked.push_back({method, req.url, req.headers.Get("Authorization"), body,
                             req.headers.Get("If-None-Match"), req.headers.Get("Content-Length"),
                             req.bodyFilePath, req.bodyFileLength, req.options.resumeFromOffset});
            const std::string prefix = std::string(kStore) + "/v1/storage/";
            const std::string what = !portal ? method
                : req.url.rfind(prefix, 0) == 0 ? req.url.substr(prefix.size()) : "storage";
            const auto [status, text] = answer(what, Parsed(body));
            resp.statusCode = status;
            const std::vector<uint8_t> bytes(text.begin(), text.end());
            if (req.onHeaders) req.onHeaders(resp);   // a download, streamed as UltraNet does
            if (req.onUploadProgress) req.onUploadProgress(req.bodyFileLength / 2, req.bodyFileLength);
            if (req.onDownloadProgress)
                req.onDownloadProgress(req.options.resumeFromOffset + static_cast<int64_t>(bytes.size()),
                                       req.options.resumeFromOffset + static_cast<int64_t>(bytes.size()));
            if (req.onDataChunk) req.onDataChunk(bytes);
            else resp.body = bytes;
            UltraNetResult r;
            r.success = status > 0 && status < 400;
            if (!r.success) r.message = status ? "HTTP " + std::to_string(status) : "connection lost";
            return r;
        };
    }
    std::string Order() const {
        std::string out;
        for (const Asked& a : asked)
            out += (out.empty() ? "" : " ") +
                   (a.url.rfind(kStore, 0) == 0 ? a.url.substr(a.url.rfind('/') + 1) : a.method);
        return out;
    }
};

Credentials Token() { Credentials c; c.token = "account-token"; return c; }

struct TempDir {
    fs::path path;
    explicit TempDir(const std::string& name) : path(fs::temp_directory_path() / ("uctest-ultraos-" + name)) {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir() { std::error_code ec; fs::remove_all(path, ec); }
    std::string File(const std::string& name) const { return UltraCanvas::PathToUtf8(path / UltraCanvas::PathFromUtf8(name)); }
    std::string Write(const std::string& name, const std::string& text) const {
        std::ofstream(path / UltraCanvas::PathFromUtf8(name), std::ios::binary) << text;
        return File(name);
    }
    std::string Read(const std::string& name) const {
        std::ifstream in(path / UltraCanvas::PathFromUtf8(name), std::ios::binary);
        return {std::istreambuf_iterator<char>(in), {}};
    }
};

const std::string kPutLink = std::string(R"({"upload":"u1","method":"PUT","url":")") + kBucket +
    R"(1?X-Amz-Signature=s","headers":{"Content-Length":"5","If-None-Match":"*"},"expires_in":900})";

} // namespace

TEST(ultraos_a_token_that_runs_out_during_an_upload) {
    // The file is through when the portal finds the token too old: that is
    // renewed, and the file is not sent once more.
    TempDir dir("slow");
    Fake fake;
    fake.answer = [&fake](const std::string& what, const JSONValue&) -> std::pair<int, std::string> {
        if (what == "upload") return {200, kPutLink};
        if (what == "PUT")    return {200, ""};
        return fake.asked.back().authorization == "Bearer next-token"
                   ? std::pair<int, std::string>{200, R"({"item":{"name":"a.txt"}})"}
                   : std::pair<int, std::string>{401, R"({"error":"unauthorized"})"};
    };
    int renewals = 0;
    OAuthHooks hooks;
    hooks.refresh = [&renewals](const UltraNetOAuth2Config&, const std::string& spent, UltraNetOAuth2Token& out) {
        ++renewals;
        REQUIRE_EQ(spent, std::string("r1"));
        out.accessToken = "next-token"; out.refreshToken = "r2"; out.expiresInSeconds = 3600;
        UltraNetResult r; r.success = true; r.code = UltraNetResultCode::Ok;
        return r;
    };
    RegisterProvider(std::make_shared<UltraOsProvider>(fake.Http(), hooks, "", kStore));
    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-ultraos-slow", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);
    Account account; account.providerId = "ultraos"; account.username = "erika@example.org";
    Credentials first = Token(); first.refreshToken = "r1";
    REQUIRE(service.AddAccount(account, first, /*verify=*/false));

    REQUIRE(service.Upload(account.accountId, dir.Write("a.txt", "hello"), "/a.txt"));
    REQUIRE_EQ(fake.Order(), std::string("upload PUT finish finish"));
    REQUIRE_EQ(renewals, 1);
    Credentials kept;
    REQUIRE(secrets.Retrieve(account.accountId, kept));
    REQUIRE_EQ(kept.token, std::string("next-token"));
    REQUIRE_EQ(kept.refreshToken, std::string("r2"));
    RegisterProvider(std::make_shared<UltraOsProvider>());
}

TEST(ultraos_upload_through_a_link) {
    TempDir dir("up");
    Fake fake;
    fake.answer = [](const std::string& what, const JSONValue&) -> std::pair<int, std::string> {
        if (what == "upload") return {200, kPutLink};
        if (what == "PUT")    return {200, ""};
        return {200, R"({"item":{"name":"a.txt"}})"};
    };
    UltraOsProvider cloud(fake.Http(), {}, "", kStore);
    const std::string file = dir.Write("a.txt", "hello");
    fs::last_write_time(dir.path / "a.txt", fs::file_time_type::clock::now() - std::chrono::hours(24 * 30));
    REQUIRE(cloud.Upload({}, Token(), file, "/Größe/a.txt"));
    REQUIRE_EQ(fake.Order(), std::string("upload PUT finish"));

    const JSONValue room = Parsed(fake.asked[0].body);
    REQUIRE_EQ(room["path"].GetString(), std::string("/Größe/a.txt"));
    REQUIRE_EQ(room["size"].GetInteger(), (int64_t)5);
    REQUIRE_EQ(room["modified"].GetString().size(), std::string("2026-12-23T10:00:00Z").size());
    REQUIRE(room["modified"].GetString().back() == 'Z');
    REQUIRE_EQ(Parsed(fake.asked[2].body)["upload"].GetString(), std::string("u1"));

    // The token is the portal's to see and not the storage's; the signed
    // header goes along, and the length is the transport's to write.
    REQUIRE_EQ(fake.asked[0].authorization, std::string("Bearer account-token"));
    REQUIRE_EQ(fake.asked[1].authorization, std::string());
    REQUIRE_EQ(fake.asked[2].authorization, std::string("Bearer account-token"));
    REQUIRE_EQ(fake.asked[1].ifNoneMatch, std::string("*"));
    REQUIRE_EQ(fake.asked[1].contentLength, std::string());
    REQUIRE_EQ(fake.asked[1].file, file);
    REQUIRE_EQ(fake.asked[1].length, (int64_t)5);
}

TEST(ultraos_an_upload_that_does_not_get_through_gives_its_room_back) {
    TempDir dir("fail");
    const std::string file = dir.Write("a.txt", "hello");
    for (const int status : {0, 403, 500}) {
        Fake fake;
        fake.answer = [status](const std::string& what, const JSONValue&) -> std::pair<int, std::string> {
            if (what == "upload") return {200, kPutLink};
            if (what == "PUT")    return {status, "<Error><Code>SignatureDoesNotMatch</Code></Error>"};
            return {200, "{}"};
        };
        UltraOsProvider cloud(fake.Http(), {}, "", kStore);
        const Result r = cloud.Upload({}, Token(), file, "/a.txt");
        REQUIRE(!r);
        // The storage's 403 is not a sign-in to be renewed.
        REQUIRE(r.code == (status == 0 ? ResultCode::Network : ResultCode::Server));
        REQUIRE_EQ(fake.Order(), std::string("upload PUT cancel"));
    }
    // The link was used already: by this upload, whose answer got lost. The
    // portal knows whether the file is there.
    Fake fake;
    fake.answer = [](const std::string& what, const JSONValue&) -> std::pair<int, std::string> {
        if (what == "upload") return {200, kPutLink};
        if (what == "PUT")    return {412, "<Error><Code>PreconditionFailed</Code></Error>"};
        return {200, "{}"};
    };
    UltraOsProvider cloud(fake.Http(), {}, "", kStore);
    REQUIRE(cloud.Upload({}, Token(), file, "/a.txt"));
    REQUIRE_EQ(fake.Order(), std::string("upload PUT finish"));
}

TEST(ultraos_no_room_and_too_large) {
    TempDir dir("full");
    const std::string file = dir.Write("a.txt", "hello");
    Fake fake;
    int status = 507;
    std::string body = R"({"error":"storage_full","error_description":"The cloud storage is full: delete files, or get more storage","used_bytes":9,"limit_bytes":10})";
    fake.answer = [&](const std::string&, const JSONValue&) { return std::make_pair(status, body); };
    UltraOsProvider cloud(fake.Http(), {}, "", kStore);
    Result r = cloud.Upload({}, Token(), file, "/a.txt");
    REQUIRE(r.code == ResultCode::StorageFull);
    REQUIRE(r.message.find("get more storage") != std::string::npos);
    status = 413;
    body = R"({"error":"too_large","error_description":"This file is too large: one file has less than 5 GB"})";
    r = cloud.Upload({}, Token(), file, "/a.txt");
    REQUIRE(r.code == ResultCode::InvalidArgument);
    REQUIRE(r.message.find("too large") != std::string::npos);
    status = 423;   // an account its operator stopped: the reason is the person's to read
    body = R"({"error":"stopped","error_description":"This account stores nothing new at the moment: reported twice"})";
    r = cloud.Upload({}, Token(), file, "/a.txt");
    REQUIRE(!r);
    REQUIRE(r.code != ResultCode::AuthFailed);   // signing in again would not help
    REQUIRE(r.message.find("reported twice") != std::string::npos);
    REQUIRE_EQ(fake.Order(), std::string("upload upload upload"));
    REQUIRE(cloud.Upload({}, Token(), dir.File("none"), "/a.txt").code == ResultCode::IoError);
}

TEST(ultraos_download_through_a_link) {
    TempDir dir("down");
    Fake fake;
    std::string url = std::string(kBucket) + "1?X-Amz-Signature=s";
    int status = 200;
    fake.answer = [&](const std::string& what, const JSONValue&) -> std::pair<int, std::string> {
        if (what == "download")
            return {200, R"({"method":"GET","url":")" + url + R"(","headers":{},"size":5,"modified":"2019-05-04T10:00:00+00:00"})"};
        return {status, status == 200 ? "hello" : "<Error><Code>AccessDenied</Code></Error>"};
    };
    UltraOsProvider cloud(fake.Http(), {}, "", kStore);
    REQUIRE(cloud.Download({}, Token(), "/a.txt", dir.File("a.txt")));
    REQUIRE_EQ(dir.Read("a.txt"), std::string("hello"));
    REQUIRE_EQ(fake.asked[1].authorization, std::string());
    const auto age = fs::file_time_type::clock::now() - fs::last_write_time(dir.path / "a.txt");
    REQUIRE(age > std::chrono::hours(24 * 365));   // the file's own date

    status = 403;
    REQUIRE(cloud.Download({}, Token(), "/a.txt", dir.File("b.txt")).code == ResultCode::Server);
    REQUIRE(!fs::exists(dir.path / "b.txt"));
    // A link that leads out of TLS, or nowhere, is not followed.
    for (const char* bad : {"http://abc.eu.r2.example/f", "file:///etc/passwd", ""}) {
        url = bad;
        fake.asked.clear();
        REQUIRE(cloud.Download({}, Token(), "/a.txt", dir.File("b.txt")).code == ResultCode::Server);
        REQUIRE_EQ(fake.Order(), std::string("download"));
    }
}

TEST(ultraos_folders) {
    Fake fake;
    fake.answer = [](const std::string& what, const JSONValue& body) -> std::pair<int, std::string> {
        if (what != "list") return {200, "{}"};
        if (body["path"].GetString() == "/a.txt") return {200, R"({"folder":false,"items":[{"name":"a.txt"}],"next":null})"};
        if (body["after"].GetInteger(0) == 0)
            return {200, R"({"folder":true,"items":[{"name":"b.txt","folder":false,"size":3,"modified":"2026-01-01T00:00:00+00:00"}],"next":7})"};
        return {200, R"({"folder":true,"items":[{"name":"Z","folder":true,"size":0,"modified":""},{"name":"a.txt","folder":false,"size":1,"modified":""}],"next":null})"};
    };
    UltraOsProvider cloud(fake.Http(), {}, "", kStore);
    std::vector<Entry> entries;
    REQUIRE(cloud.List({}, Token(), "/Photos/", entries));
    REQUIRE_EQ(fake.asked.size(), (size_t)2);
    REQUIRE_EQ(Parsed(fake.asked[1].body)["after"].GetInteger(), (int64_t)7);
    REQUIRE_EQ(entries.size(), (size_t)3);
    REQUIRE_EQ(entries[0].path, std::string("/Photos/Z"));
    REQUIRE(entries[0].isDirectory);
    REQUIRE_EQ(entries[1].name, std::string("a.txt"));
    REQUIRE_EQ(entries[2].size, (int64_t)3);
    REQUIRE(cloud.List({}, Token(), "", entries));
    REQUIRE_EQ(entries[0].path, std::string("/Z"));
    REQUIRE(cloud.List({}, Token(), "/a.txt", entries).code == ResultCode::InvalidArgument);

    fake.asked.clear();
    REQUIRE(cloud.MakeDirectory({}, Token(), "/Photos/2026"));
    REQUIRE(cloud.Rename({}, Token(), "/Photos/2026", "2027"));
    REQUIRE(cloud.Rename({}, Token(), "/Photos", "Pictures"));
    REQUIRE(cloud.Delete({}, Token(), "/Photos/2027", true));
    REQUIRE_EQ(fake.Order(), std::string("folder move move delete"));
    REQUIRE_EQ(Parsed(fake.asked[1].body)["to"].GetString(), std::string("/Photos/2027"));
    REQUIRE_EQ(Parsed(fake.asked[2].body)["to"].GetString(), std::string("/Pictures"));
    REQUIRE(cloud.Rename({}, Token(), "/Photos", "a/b").code == ResultCode::InvalidArgument);
    ShareLink link;
    REQUIRE(cloud.CreateShareLink({}, Token(), "/a", {}, link).code == ResultCode::Unsupported);
    REQUIRE(!cloud.Capabilities().shareLinks);
    REQUIRE(cloud.Capabilities().modify);
}

TEST(ultraos_usage_and_verify) {
    Fake fake;
    std::string storage = R"({"limit_bytes":107374182400,"used_bytes":42,"url":"https://store.test/storage/","connected":true})";
    int files = 200;
    fake.answer = [&](const std::string& what, const JSONValue&) -> std::pair<int, std::string> {
        if (what == "storage") return {200, storage};
        return {files, files == 200 ? R"({"folder":true,"items":[],"next":null})"
                                    : R"({"error":"insufficient_scope","error_description":"This sign-in was not granted the cloud storage"})"};
    };
    UltraOsProvider cloud(fake.Http(), {}, "", kStore);
    StorageUsage usage;
    REQUIRE(cloud.GetUsage({}, Token(), usage));
    REQUIRE_EQ(usage.usedBytes, (int64_t)42);
    REQUIRE_EQ(usage.limitBytes, (int64_t)107374182400);
    REQUIRE_EQ(usage.moreUrl, std::string("https://store.test/storage/"));
    REQUIRE(cloud.Verify({}, Token()));
    files = 403;
    REQUIRE(cloud.Verify({}, Token()).code == ResultCode::AuthFailed);
    storage = R"({"limit_bytes":1,"used_bytes":0,"connected":false})";
    REQUIRE(cloud.Verify({}, Token()).code == ResultCode::Unsupported);
}

TEST(ultraos_a_file_handed_over) {
    Fake fake;
    int status = 200;
    std::string body = R"({"share":"the-word"})";
    fake.answer = [&](const std::string&, const JSONValue&) { return std::make_pair(status, body); };
    UltraOsProvider cloud(fake.Http(), {}, "", kStore);
    std::string word;
    REQUIRE(cloud.HandOver({}, Token(), "ChatCube/a", word));
    REQUIRE_EQ(word, std::string("the-word"));
    REQUIRE(cloud.TakeBack({}, Token(), "/ChatCube/a"));
    REQUIRE_EQ(fake.Order(), std::string("share unshare"));
    REQUIRE_EQ(Parsed(fake.asked[0].body)["path"].GetString(), std::string("/ChatCube/a"));
    REQUIRE_EQ(fake.asked[0].authorization, std::string("Bearer account-token"));

    status = 403;
    body = R"({"error":"not_in_plan","error_description":"Sending files through the cloud comes with paid storage"})";
    REQUIRE(cloud.HandOver({}, Token(), "/a", word).code == ResultCode::NotInPlan);
    status = 413;
    body = R"({"error":"too_large","most_bytes":5})";
    REQUIRE(cloud.HandOver({}, Token(), "/a", word).code == ResultCode::NotInPlan);
    status = 403;
    body = R"({"error":"stopped"})";
    REQUIRE(cloud.HandOver({}, Token(), "/a", word).code == ResultCode::InvalidArgument);
    body = R"({"error":"insufficient_scope"})";
    REQUIRE(cloud.HandOver({}, Token(), "/a", word).code == ResultCode::AuthFailed);

    StorageUsage usage;
    status = 200;
    body = R"({"limit_bytes":9,"used_bytes":4,"connected":true,"chatcube":{"file_bytes":2147483648}})";
    REQUIRE(cloud.GetUsage({}, Token(), usage));
    REQUIRE_EQ(usage.handOverBytes, (int64_t)2147483648);
}

TEST(ultraos_a_handed_over_file_is_fetched_without_an_account) {
    TempDir dir("handed");
    const std::string file = "0123456789";
    Fake fake;
    std::string url = std::string(kBucket) + "1?X-Amz-Signature=s";
    int portal = 200, storage = 200;
    std::string refused, sent = file;
    int64_t from = 0;
    fake.answer = [&](const std::string& what, const JSONValue&) -> std::pair<int, std::string> {
        if (what == "shared")
            return {portal, portal == 200 ? R"({"method":"GET","url":")" + url + R"(","headers":{},"expires_in":900,"size":10})" : refused};
        from = fake.asked.back().from;
        if (from > 0 && storage == 200) return {206, sent.substr(static_cast<size_t>(from))};
        return {storage, storage == 200 ? sent : "<Error><Code>SlowDown</Code></Error>"};
    };
    UltraOsProvider cloud(fake.Http(), {}, "", kStore);
    std::vector<std::pair<int64_t, int64_t>> told;
    SetThreadTransferProgress([&](int64_t done, int64_t total) { told.push_back({done, total}); });
    REQUIRE(cloud.FetchHandedOver("the-word", 10, dir.File("a")));
    REQUIRE_EQ(dir.Read("a"), file);
    REQUIRE_EQ(fake.Order(), std::string("shared GET"));
    REQUIRE_EQ(Parsed(fake.asked[0].body)["share"].GetString(), std::string("the-word"));
    REQUIRE_EQ(fake.asked[0].authorization + fake.asked[1].authorization, std::string());
    REQUIRE_EQ(told.size(), (size_t)1);
    REQUIRE_EQ(told[0].first, (int64_t)10);
    SetThreadTransferProgress(nullptr);

    // The rest of one that was begun - with or without the thread's leave.
    dir.Write("b", "0123");
    REQUIRE(cloud.FetchHandedOver("the-word", 10, dir.File("b")));
    REQUIRE_EQ(from, (int64_t)4);
    REQUIRE_EQ(dir.Read("b"), file);
    REQUIRE(!DownloadContinues());
    // One that is whole already is not asked for again.
    fake.asked.clear();
    REQUIRE(cloud.FetchHandedOver("the-word", 10, dir.File("b")));
    REQUIRE_EQ(fake.Order(), std::string("shared"));

    // Not the size it was said to have, neither by the portal nor by what comes.
    fake.asked.clear();
    REQUIRE(cloud.FetchHandedOver("the-word", 11, dir.File("c")).code == ResultCode::NotFound);
    REQUIRE_EQ(fake.Order(), std::string("shared"));
    sent = "01234567890";
    REQUIRE(cloud.FetchHandedOver("the-word", 10, dir.File("c")).code == ResultCode::Server);
    REQUIRE(!fs::exists(dir.path / "c"));
    sent = file;

    // A failure leaves what was there for the next try.
    dir.Write("d", "0123");
    storage = 503;
    REQUIRE(!cloud.FetchHandedOver("the-word", 10, dir.File("d")));
    REQUIRE_EQ(dir.Read("d"), std::string("0123"));
    storage = 200;
    // Deleted there, stopped, or a link that leads elsewhere.
    portal = 404;
    REQUIRE(cloud.FetchHandedOver("the-word", 10, dir.File("e")).code == ResultCode::NotFound);
    portal = 410;
    refused = R"({"error":"stopped"})";
    REQUIRE(cloud.FetchHandedOver("the-word", 10, dir.File("e")).code == ResultCode::NotFound);
    portal = 429;
    REQUIRE(cloud.FetchHandedOver("the-word", 10, dir.File("e")).code == ResultCode::RateLimited);
    portal = 200;
    url = "http://abc.eu.r2.example/f";
    REQUIRE(cloud.FetchHandedOver("the-word", 10, dir.File("e")).code == ResultCode::Server);
    REQUIRE(!fs::exists(dir.path / "e"));
}

TEST(ultraos_signs_in_at_the_account_itself) {
    UltraNetOAuth2Config used;
    int viaService = 0;
    OAuthHooks hooks;
    hooks.authorize = [&](const UltraNetOAuth2Config& cfg, const std::function<void(const std::string&)>&,
                          UltraNetOAuth2Token& token) {
        used = cfg;
        token.accessToken = "new"; token.refreshToken = "again"; token.expiresInSeconds = 3600;
        UltraNetResult r; r.success = true; return r;
    };
    hooks.refresh = [&](const UltraNetOAuth2Config& cfg, const std::string&, UltraNetOAuth2Token& token) {
        used = cfg;
        token.accessToken = "newer"; token.refreshToken = "and again";
        UltraNetResult r; r.success = true; return r;
    };
    hooks.serviceAuthorize = [&](const UltraNetOAuth2ServiceConfig&, const std::function<void(const std::string&)>&,
                                 UltraNetOAuth2Token&) { ++viaService; return UltraNetResult{}; };
    UltraOsProvider cloud(nullptr, hooks, "https://account.test/", kStore);
    Credentials c;
    REQUIRE(cloud.SignIn({}, nullptr, c));
    REQUIRE_EQ(viaService, 0);
    REQUIRE_EQ(c.token, std::string("new"));
    REQUIRE_EQ(used.clientId, std::string("ultraaccount"));
    REQUIRE_EQ(used.clientSecret, std::string());
    REQUIRE(used.usePkce);
    REQUIRE_EQ(used.authorizationEndpoint, std::string("https://account.test/oauth/authorize"));
    REQUIRE_EQ(used.scopes.back(), std::string("cloud_storage"));
    REQUIRE(cloud.RefreshCredentials({}, c));
    REQUIRE_EQ(c.refreshToken, std::string("and again"));
    REQUIRE_EQ(used.tokenEndpoint, std::string("https://account.test/oauth/token"));
}

TEST(ultraos_a_link_is_not_in_the_log) {
    const std::string shown = LoggableUrl(std::string(kBucket) +
        "1?X-Amz-Algorithm=AWS4-HMAC-SHA256&X-Amz-Credential=ID%2F20261223&X-Amz-Expires=900&X-Amz-Signature=deadbeef");
    REQUIRE(shown.find("deadbeef") == std::string::npos);
    REQUIRE(shown.find("20261223") == std::string::npos);
}

// Against a portal and a storage that run: Server/UltraStorePortal with
// tests/s3_stand_in.py behind it. Skipped when there is none.
TEST(ultraos_against_a_portal) {
    const char* url = std::getenv("ULTRACLOUD_TEST_ULTRAOS_URL");
    const char* token = std::getenv("ULTRACLOUD_TEST_ULTRAOS_TOKEN");
    if (!url || !token) return;
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    TempDir dir("live");
    UltraOsProvider cloud(nullptr, {}, url, url);
    Credentials c;
    c.token = token;
    const Account a;
    std::string user, name;
    REQUIRE(cloud.AccountInfo(a, c, user, name));
    REQUIRE(!user.empty());
    REQUIRE(cloud.Verify(a, c));
    REQUIRE(cloud.MakeDirectory(a, c, "/Größe"));
    REQUIRE(cloud.MakeDirectory(a, c, "/Größe"));
    const std::string large(9 * 1024 * 1024 + 7, 'x');
    for (const std::string& text : {std::string("hello"), std::string(), large}) {
        const Result up = cloud.Upload(a, c, dir.Write("ü 1.bin", text), "/Größe/ü 1.bin");
        if (!up) std::fprintf(stderr, "    %s\n", up.message.c_str());
        REQUIRE(up);
        REQUIRE(cloud.Download(a, c, "/Größe/ü 1.bin", dir.File("back")));
        REQUIRE(dir.Read("back") == text);
    }
    std::vector<Entry> entries;
    REQUIRE(cloud.List(a, c, "/Größe", entries));
    REQUIRE_EQ(entries.size(), (size_t)1);
    REQUIRE_EQ(entries[0].size, (int64_t)large.size());
    StorageUsage usage;
    REQUIRE(cloud.GetUsage(a, c, usage));
    REQUIRE_EQ(usage.usedBytes, (int64_t)large.size());
    // For somebody without an account, when the account's plan has it.
    std::string word;
    const Result handed = cloud.HandOver(a, c, "/Größe/ü 1.bin", word);
    if (usage.handOverBytes >= (int64_t)large.size()) {
        REQUIRE(handed);
        const std::string part = large.substr(0, 5 * 1024 * 1024);
        dir.Write("fetched", part);   // a fetch that broke off
        std::vector<int64_t> told;
        SetThreadTransferProgress([&](int64_t done, int64_t) { told.push_back(done); });
        REQUIRE(cloud.FetchHandedOver(word, (int64_t)large.size(), dir.File("fetched")));
        SetThreadTransferProgress(nullptr);
        REQUIRE(dir.Read("fetched") == large);
        REQUIRE(!told.empty() && told.front() > (int64_t)part.size() && told.back() == (int64_t)large.size());
        REQUIRE(cloud.TakeBack(a, c, "/Größe/ü 1.bin"));
        REQUIRE(cloud.FetchHandedOver(word, (int64_t)large.size(), dir.File("again")).code == ResultCode::NotFound);
    } else {
        REQUIRE(handed.code == ResultCode::NotInPlan);
    }
    REQUIRE(cloud.Rename(a, c, "/Größe", "Other"));
    REQUIRE(cloud.Download(a, c, "/Größe/ü 1.bin", dir.File("back")).code == ResultCode::NotFound);
    REQUIRE(cloud.Delete(a, c, "/Other", true));
    REQUIRE(cloud.GetUsage(a, c, usage));
    REQUIRE_EQ(usage.usedBytes, (int64_t)0);
    c.token = "wrong";
    REQUIRE(cloud.List(a, c, "/", entries).code == ResultCode::AuthFailed);
}

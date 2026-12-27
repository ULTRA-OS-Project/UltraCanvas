// Tests/UltraCloud/test_service.cpp
// CloudService: add an account (id, default, secrets), UploadAndShare end to
// end against a fake Nextcloud (MKCOL, PUT, OCS POST in order), and a shared
// service keeping its stores for a thread that outlives its maker, and the
// transfers a host asks about before it quits.
// Version: 0.3.0
// Last Modified: 2026-10-17
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include <UltraCloud/UltraCloud.h>
#include <UltraCloud/UltraCloudMemory.h>
#include <UltraCloud/UltraCloudNextcloud.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

using namespace UltraCloud;
namespace fs = std::filesystem;

namespace {
// A provider that records what the service asked of it. The three verbs a
// drive needs are the point: they were added to ICloudProvider for FTP, and
// CloudService has to resolve the account and hand them on with the path
// normalised - which is what this checks, without a server or a real backend.
class RecordingProvider : public ICloudProvider {
public:
    struct Call {
        std::string verb;
        std::string path;
        std::string argument;
        bool isDirectory = false;
    };
    std::vector<Call>* log = nullptr;

    std::string Id() const override { return "recorder"; }
    std::string DisplayName() const override { return "Recording provider"; }
    ProviderCapabilities Capabilities() const override {
        ProviderCapabilities c;
        c.browse = true; c.upload = true; c.modify = true;
        c.needsServerUrl = false; c.needsOAuth = false;
        return c;
    }
    Result Verify(const Account&, const Credentials&) override { return Result::Ok(); }
    Result List(const Account&, const Credentials&, const std::string& path,
                std::vector<Entry>& out) override {
        out.clear();
        if (log) log->push_back({"List", path, {}, false});
        return Result::Ok();
    }
    Result MakeDirectory(const Account&, const Credentials&,
                         const std::string& path) override {
        if (log) log->push_back({"MakeDirectory", path, {}, true});
        return Result::Ok();
    }
    Result Upload(const Account&, const Credentials&, const std::string&,
                  const std::string& remotePath) override {
        if (log) log->push_back({"Upload", remotePath, {}, false});
        return Result::Ok();
    }
    Result Download(const Account&, const Credentials&, const std::string& remotePath,
                    const std::string&) override {
        if (log) log->push_back({"Download", remotePath, {}, false});
        return Result::Ok();
    }
    Result Delete(const Account&, const Credentials&, const std::string& path,
                  bool isDirectory) override {
        if (log) log->push_back({"Delete", path, {}, isDirectory});
        return Result::Ok();
    }
    Result Rename(const Account&, const Credentials&, const std::string& path,
                  const std::string& newName) override {
        if (log) log->push_back({"Rename", path, newName, false});
        return Result::Ok();
    }
    Result CreateShareLink(const Account&, const Credentials&, const std::string&,
                           const ShareLinkOptions&, ShareLink&) override {
        return Result::Error(ResultCode::Unsupported, "no links");
    }
};

std::string TempDir(const std::string& tag) {
    fs::path p = fs::temp_directory_path() / ("ultracloud-test-" + tag);
    std::error_code ec;
    fs::remove_all(p, ec);
    fs::create_directories(p, ec);
    return p.string();
}
} // namespace

TEST(service_upload_and_share_through_default_account) {
    std::vector<std::string> calls;   // "METHOD url"
    HttpFn fake = [&calls](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
        std::string m = req.method == UltraNetHttpMethod::Post ? "POST"
                      : req.method == UltraNetHttpMethod::Put  ? "PUT"
                      : !req.customMethod.empty() ? req.customMethod : "GET";
        calls.push_back(m + " " + req.url);
        UltraNetResult r; r.success = true;
        if (m == "MKCOL") { resp.statusCode = 405; r.success = false; r.message = "exists"; return r; }
        if (m == "PUT")   { resp.statusCode = 201; return r; }
        if (m == "POST") {
            const std::string answer =
                R"({"ocs":{"meta":{"statuscode":200},"data":{"id":1,"url":"https://cloud.example.com/s/LINK"}}})";
            resp.statusCode = 200; resp.body.assign(answer.begin(), answer.end());
            return r;
        }
        resp.statusCode = 207;
        const std::string ms = "<d:multistatus xmlns:d=\"DAV:\"></d:multistatus>";
        resp.body.assign(ms.begin(), ms.end());
        return r;
    };
    RegisterProvider(std::make_shared<NextcloudProvider>(fake));

    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-service", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);

    Account a; a.providerId = "nextcloud"; a.serverUrl = "https://cloud.example.com"; a.username = "erika";
    Credentials c; c.password = "app-pw";
    REQUIRE(service.AddAccount(a, c, /*verify=*/true));
    REQUIRE_EQ(a.accountId, std::string("nextcloud-erika-cloud-example-com"));
    REQUIRE(a.isDefault);
    REQUIRE_EQ(a.remoteFolder, std::string("/Shared from ULTRA OS"));
    Credentials stored;
    REQUIRE(secrets.Retrieve(a.accountId, stored));
    REQUIRE_EQ(stored.username, std::string("erika"));
    REQUIRE_EQ(stored.password, std::string("app-pw"));
    calls.clear();

    const std::string dir = TempDir("service-files");
    const std::string local = dir + "/Q3 report.pdf";
    std::ofstream(UltraCanvas::PathFromUtf8(local)) << "%PDF-1.4 demo";

    ShareLink link; std::string remotePath;
    Account def;
    REQUIRE(accounts.GetDefault(def));
    REQUIRE(service.UploadAndShare(def.accountId, local, "", {}, link, &remotePath));
    REQUIRE_EQ(link.url, std::string("https://cloud.example.com/s/LINK"));
    REQUIRE_EQ(remotePath, std::string("/Shared from ULTRA OS/Q3 report.pdf"));
    REQUIRE_EQ(calls.size(), (size_t)3);
    REQUIRE(calls[0].rfind("MKCOL ", 0) == 0);
    REQUIRE(calls[0].find("/remote.php/dav/files/erika/Shared%20from%20ULTRA%20OS") != std::string::npos);
    REQUIRE(calls[1].rfind("PUT ", 0) == 0);
    REQUIRE(calls[1].find("Q3%20report.pdf") != std::string::npos);
    REQUIRE(calls[2].rfind("POST ", 0) == 0);

    REQUIRE(service.RemoveAccount(a.accountId));
    REQUIRE(!secrets.Retrieve(a.accountId, stored));
}

TEST(service_reports_missing_provider_and_account) {
    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-service2", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);
    Account a; a.providerId = "no-such-provider"; a.username = "x";
    REQUIRE(service.AddAccount(a, {}, false).code == ResultCode::Unsupported);
    std::vector<Entry> entries;
    REQUIRE(service.List("missing", "/", entries).code == ResultCode::NotFound);
}

TEST(memory_provider_round_trip) {
    RegisterBuiltInProviders();
    MemoryProvider::Clear();
    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-memory", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);

    Account a; a.providerId = "memory"; a.username = "demo"; a.displayName = "Demo";
    REQUIRE(service.AddAccount(a, {}, true));
    MemoryProvider::Seed(a.accountId, "/Documents", -1);
    MemoryProvider::Seed(a.accountId, "/Documents/notes.txt", 12, "today");
    MemoryProvider::Seed(a.accountId, "/photo.jpg", 2048);

    std::vector<Entry> root;
    REQUIRE(service.List(a.accountId, "/", root));
    REQUIRE_EQ(root.size(), (size_t)2);
    REQUIRE(root[0].isDirectory);
    REQUIRE_EQ(root[0].name, std::string("Documents"));
    REQUIRE_EQ(root[1].name, std::string("photo.jpg"));

    std::vector<Entry> docs;
    REQUIRE(service.List(a.accountId, "/Documents", docs));
    REQUIRE_EQ(docs.size(), (size_t)1);
    REQUIRE_EQ(docs[0].path, std::string("/Documents/notes.txt"));

    ShareLink link;
    REQUIRE(service.CreateShareLink(a.accountId, "/photo.jpg", {}, link));
    REQUIRE(link.url.rfind("https://demo.ultra-os.local/s/", 0) == 0);
    REQUIRE(service.CreateShareLink(a.accountId, "/missing", {}, link).code == ResultCode::NotFound);

    const std::string dir = TempDir("memory-files");
    std::ofstream(UltraCanvas::PathFromUtf8(dir + "/up.bin")) << "12345";
    std::string remote;
    REQUIRE(service.UploadAndShare(a.accountId, dir + "/up.bin", "/Documents", {}, link, &remote));
    REQUIRE_EQ(remote, std::string("/Documents/up.bin"));
    REQUIRE(service.List(a.accountId, "/Documents", docs));
    REQUIRE_EQ(docs.size(), (size_t)2);
}


TEST(service_forwards_the_three_change_verbs) {
    std::vector<RecordingProvider::Call> log;
    auto provider = std::make_shared<RecordingProvider>();
    provider->log = &log;
    RegisterProvider(provider);

    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-service-changes", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);

    Account a; a.providerId = "recorder"; a.username = "erika";
    Credentials c; c.password = "pw";
    REQUIRE(service.AddAccount(a, c, /*verify=*/true));

    // A folder and a file delete differ only in the flag the caller passes,
    // and that flag has to survive the trip: it is what lets the FTP provider
    // pick RMD over DELE without asking the server what the entry is.
    REQUIRE(service.Delete(a.accountId, "/Docs/a.txt", false));
    REQUIRE(service.Delete(a.accountId, "/Docs/Archive", true));
    REQUIRE(service.Rename(a.accountId, "/Docs/a.txt", "b.txt"));
    REQUIRE(service.MakeDirectory(a.accountId, "/Docs/New"));

    // Verify() during AddAccount does not reach any of these, so the log holds
    // exactly the four calls above, in order.
    REQUIRE_EQ(log.size(), (size_t)4);
    REQUIRE_EQ(log[0].verb, std::string("Delete"));
    REQUIRE_EQ(log[0].path, std::string("/Docs/a.txt"));
    REQUIRE(!log[0].isDirectory);
    REQUIRE_EQ(log[1].verb, std::string("Delete"));
    REQUIRE(log[1].isDirectory);
    REQUIRE_EQ(log[2].verb, std::string("Rename"));
    REQUIRE_EQ(log[2].path, std::string("/Docs/a.txt"));
    REQUIRE_EQ(log[2].argument, std::string("b.txt"));
    REQUIRE_EQ(log[3].verb, std::string("MakeDirectory"));
    REQUIRE_EQ(log[3].path, std::string("/Docs/New"));

    // The service normalises the path before the provider sees it, so one
    // folder cannot arrive spelled two ways.
    log.clear();
    REQUIRE(service.Delete(a.accountId, "Docs/x/", false));
    REQUIRE_EQ(log.size(), (size_t)1);
    REQUIRE_EQ(log[0].path, std::string("/Docs/x"));

    // An account that does not exist is refused before any provider is asked.
    log.clear();
    REQUIRE(service.Delete("no-such-account", "/x", false).code == ResultCode::NotFound);
    REQUIRE(service.Rename("no-such-account", "/x", "y").code == ResultCode::NotFound);
    REQUIRE(service.MakeDirectory("no-such-account", "/x").code == ResultCode::NotFound);
    REQUIRE_EQ(log.size(), (size_t)0);
}

TEST(providers_without_the_change_verbs_answer_unsupported_through_the_service) {
    // The verbs are optional on ICloudProvider: a provider that did not
    // implement them must answer Unsupported through the service too, rather
    // than appearing to have done something.
    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-service-unsupported", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);
    RegisterBuiltInProviders();

    Account a; a.providerId = "memory"; a.username = "erika";
    Credentials c;
    REQUIRE(service.AddAccount(a, c, /*verify=*/false));

    REQUIRE(service.Delete(a.accountId, "/x", false).code == ResultCode::Unsupported);
    REQUIRE(service.Rename(a.accountId, "/x", "y").code == ResultCode::Unsupported);
}

// The add-account dialog's sign-in runs on a thread of its own and can wait
// minutes on the browser; the window that made the service can close first.
// A service made over shared stores keeps them alive, so a thread that holds
// it still stores into them after every other handle has gone.
TEST(a_shared_service_keeps_its_stores_for_whoever_still_holds_it) {
    RegisterBuiltInProviders();
    std::weak_ptr<AccountStore> accountsSeen;
    std::shared_ptr<CloudService> held;
    {
        auto accounts = std::make_shared<AccountStore>();
        REQUIRE(accounts->Open("uctest-shared-service", ":memory:"));
        auto secrets = std::make_shared<MemorySecretStore>();
        accountsSeen = accounts;
        held = std::make_shared<CloudService>(accounts, secrets);
    }
    // Only the service holds the stores now.
    REQUIRE(!accountsSeen.expired());

    std::atomic<bool> ownerGone{false};
    Result stored;
    std::size_t listed = 0;
    std::thread signIn([service = held, &ownerGone, &stored, &listed]() {
        while (!ownerGone.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        Account a; a.providerId = "memory"; a.username = "erika";
        Credentials c; c.password = "pw";
        stored = service->AddAccount(a, c, /*verify=*/true);
        std::vector<Account> all;
        if (service->Accounts().List(all)) listed = all.size();
        Credentials back;
        if (!service->Secrets().Retrieve(a.accountId, back) || back.password != "pw")
            listed = 0;
    });
    held.reset();          // the window closes: its handle goes
    ownerGone = true;
    signIn.join();
    REQUIRE(static_cast<bool>(stored));
    REQUIRE_EQ(listed, static_cast<std::size_t>(1));
    // And with the last holder gone, the stores go too.
    REQUIRE(accountsSeen.expired());
}

// A host asks before it quits whether a transfer is running - it ends with the
// process. An upload counts from the moment it starts until it returns,
// whichever thread runs it.
TEST(an_upload_is_listed_as_in_progress_while_it_runs) {
    std::mutex m;
    std::condition_variable cv;
    bool inside = false, release = false;
    HttpFn fake = [&](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
        if (req.method == UltraNetHttpMethod::Put) {
            std::unique_lock<std::mutex> lk(m);
            inside = true;
            cv.notify_all();
            cv.wait(lk, [&] { return release; });
        }
        resp.statusCode = 201;
        UltraNetResult r; r.success = true; return r;
    };
    RegisterProvider(std::make_shared<WebDavProvider>(fake));

    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-transfers", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);
    Account a; a.providerId = "webdav"; a.serverUrl = "https://dav.example.org/files";
    a.username = "erika";
    REQUIRE(service.AddAccount(a, {}, /*verify=*/false));
    const std::string dir = TempDir("transfers");
    const std::string local = dir + "/report.pdf";
    std::ofstream(UltraCanvas::PathFromUtf8(local)) << "%PDF-1.4 demo";
    REQUIRE(service.TransfersInProgress().empty());

    Result uploaded;
    std::thread upload([&] { uploaded = service.Upload(a.accountId, local, "/Inbox/report.pdf"); });
    {
        std::unique_lock<std::mutex> lk(m);
        cv.wait(lk, [&] { return inside; });
    }
    const std::vector<CloudService::Transfer> running = service.TransfersInProgress();
    {
        std::lock_guard<std::mutex> lk(m);
        release = true;
    }
    cv.notify_all();
    upload.join();

    REQUIRE_EQ(running.size(), static_cast<std::size_t>(1));
    REQUIRE(running[0].kind == CloudService::Transfer::Kind::Upload);
    REQUIRE_EQ(running[0].accountId, a.accountId);
    REQUIRE_EQ(running[0].localPath, local);
    REQUIRE_EQ(running[0].remotePath, std::string("/Inbox/report.pdf"));
    REQUIRE(static_cast<bool>(uploaded));
    REQUIRE(service.TransfersInProgress().empty());
    // The registry outlives the test; its fake points at this test's locals.
    RegisterProvider(std::make_shared<WebDavProvider>());
}

// A service that has no links says so before it takes the file: the upload
// would only leave one there that nobody asked for.
TEST(service_upload_and_share_needs_share_links) {
    struct NoLinks : MemoryProvider {
        std::string Id() const override { return "nolinks"; }
        ProviderCapabilities Capabilities() const override {
            ProviderCapabilities c = MemoryProvider::Capabilities();
            c.shareLinks = false;
            return c;
        }
    };
    RegisterProvider(std::make_shared<NoLinks>());
    const std::string dir = TempDir("nolinks");
    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-nolinks", ":memory:"));
    MemorySecretStore secrets;
    CloudService service(accounts, secrets);
    Account a;
    a.providerId = "nolinks";
    REQUIRE(service.AddAccount(a, {}, true));
    MemoryProvider::Seed(a.accountId, "/Documents", -1);
    std::ofstream(UltraCanvas::PathFromUtf8(dir + "/up.bin")) << "12345";
    ShareLink link;
    std::string remote;
    REQUIRE(service.UploadAndShare(a.accountId, dir + "/up.bin", "/Documents", {}, link, &remote).code ==
            ResultCode::Unsupported);
    REQUIRE(remote.empty());
    std::vector<Entry> docs;
    REQUIRE(service.List(a.accountId, "/Documents", docs));
    for (const Entry& e : docs) REQUIRE(e.name != "up.bin");
}

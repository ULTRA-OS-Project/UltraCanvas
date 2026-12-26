// Tests/ChatCubeCloudTest.cpp
// ChatCube and the ULTRA OS Cloud (Apps/ChatCube/ui/ChatCubeCloud.cpp), with a
// stand-in for the storage's service - nothing is contacted:
//   - signing in, what the account has, and that both are there at the next
//     start; a sign-in called off; an account that ended it; signing out;
//   - which files may go, and why another may not;
//   - a file stored and handed over; one stored whose word did not come is
//     not sent again; one refused leaves nothing behind;
//   - what is older than its owner keeps it is deleted - ChatCube's files, not
//     what somebody put beside them;
//   - fetching without an account; a storage nobody here knows.
// Opens no window.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "ChatCubeCloud.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraNet/UltraNetCore.h"

#include <UltraCloud/UltraCloudProvider.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using ChatCube::CloudStorage;
using UltraCloud::Result;
using UltraCloud::ResultCode;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

namespace {

constexpr int64_t kMiB = 1024 * 1024;

std::string TimeDaysAgo(int days) {
    const std::time_t t = std::time(nullptr) - days * 86400;
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &t);
#else
    gmtime_r(&t, &utc);
#endif
    char text[32];
    std::strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%SZ", &utc);
    return text;
}

// The storage's service: one account, its files in memory.
class StandIn final : public UltraCloud::ICloudProvider,
                      public UltraCloud::IStorageUsageProvider,
                      public UltraCloud::IHandOverProvider {
public:
    struct File { std::string content; std::string modified; };

    std::mutex mutex;
    std::map<std::string, File> files;              // path -> what lies there
    std::map<std::string, std::string> words;       // word -> path
    int64_t limit = 5LL * 1024 * kMiB, largest = 2LL * 1024 * kMiB;
    std::string user = "ada@example.org";
    Result accountAnswer = Result::Ok();            // what everything with the account answers
    Result handOverAnswer = Result::Ok();
    std::atomic<int> uploads{0};
    std::atomic<bool> browserAnswers{true};

    std::string Id() const override { return "ultraos"; }
    std::string DisplayName() const override { return "Stand-in"; }
    UltraCloud::ProviderCapabilities Capabilities() const override { return {}; }

    Result Verify(const UltraCloud::Account&, const UltraCloud::Credentials&) override { return Answer(); }
    Result SignIn(const UltraCloud::Account&, const std::function<void(const std::string&)>& openUrl,
                  UltraCloud::Credentials& out) override {
        openUrl("https://account.example.org/sign-in");
        while (!browserAnswers) {
            if (UltraCloud::SignInCancelled()) return Result::Error(ResultCode::Cancelled, "cancelled");
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        out.token = "token";
        return Result::Ok();
    }
    Result AccountInfo(const UltraCloud::Account&, const UltraCloud::Credentials&, std::string& username,
                       std::string& displayName) override {
        std::lock_guard<std::mutex> lock(mutex);
        username = displayName = user;
        return Result::Ok();
    }
    Result List(const UltraCloud::Account&, const UltraCloud::Credentials&, const std::string& path,
                std::vector<UltraCloud::Entry>& out) override {
        std::lock_guard<std::mutex> lock(mutex);
        if (!accountAnswer) return accountAnswer;
        for (const auto& [at, file] : files) {
            if (at.rfind(path + "/", 0) != 0) continue;
            UltraCloud::Entry entry;
            entry.name = at.substr(path.size() + 1);
            entry.path = at;
            entry.size = static_cast<int64_t>(file.content.size());
            entry.modified = file.modified;
            out.push_back(entry);
        }
        return out.empty() ? Result::Error(ResultCode::NotFound, "no such folder") : Result::Ok();
    }
    Result MakeDirectory(const UltraCloud::Account&, const UltraCloud::Credentials&, const std::string&) override {
        return Answer();
    }
    Result Upload(const UltraCloud::Account&, const UltraCloud::Credentials&, const std::string& localPath,
                  const std::string& remotePath) override {
        ++uploads;
        std::ifstream in(UltraCanvas::PathFromUtf8(localPath), std::ios::binary);
        std::lock_guard<std::mutex> lock(mutex);
        if (!accountAnswer) return accountAnswer;
        files[remotePath] = {std::string(std::istreambuf_iterator<char>(in), {}), TimeDaysAgo(0)};
        const auto size = static_cast<int64_t>(files[remotePath].content.size());
        if (const auto& told = UltraCloud::ThreadTransferProgress()) told(size, size);
        return Result::Ok();
    }
    Result Download(const UltraCloud::Account&, const UltraCloud::Credentials&, const std::string&,
                    const std::string&) override {
        return Result::Error(ResultCode::Unsupported, "not asked for");
    }
    Result Delete(const UltraCloud::Account&, const UltraCloud::Credentials&, const std::string& path, bool) override {
        std::lock_guard<std::mutex> lock(mutex);
        if (!accountAnswer) return accountAnswer;
        return files.erase(path) ? Result::Ok() : Result::Error(ResultCode::NotFound, "no such file");
    }
    Result CreateShareLink(const UltraCloud::Account&, const UltraCloud::Credentials&, const std::string&,
                           const UltraCloud::ShareLinkOptions&, UltraCloud::ShareLink&) override {
        return Result::Error(ResultCode::Unsupported, "not asked for");
    }
    Result GetUsage(const UltraCloud::Account&, const UltraCloud::Credentials&, UltraCloud::StorageUsage& out) override {
        std::lock_guard<std::mutex> lock(mutex);
        if (!accountAnswer) return accountAnswer;
        out.usedBytes = 0;
        for (const auto& [at, file] : files) out.usedBytes += static_cast<int64_t>(file.content.size());
        out.limitBytes = limit;
        out.handOverBytes = largest;
        out.moreUrl = "https://store.example.org/storage";
        return Result::Ok();
    }
    Result HandOver(const UltraCloud::Account&, const UltraCloud::Credentials&, const std::string& remotePath,
                    std::string& word) override {
        std::lock_guard<std::mutex> lock(mutex);
        if (!handOverAnswer) return handOverAnswer;
        word = "word-for-" + remotePath.substr(remotePath.rfind('/') + 1);
        words[word] = remotePath;
        return Result::Ok();
    }
    Result TakeBack(const UltraCloud::Account&, const UltraCloud::Credentials&, const std::string&) override {
        return Result::Ok();
    }
    Result FetchHandedOver(const std::string& word, int64_t expectedBytes, const std::string& localPath) override {
        std::lock_guard<std::mutex> lock(mutex);
        const auto at = words.find(word);
        const auto file = at == words.end() ? files.end() : files.find(at->second);
        if (file == files.end() || static_cast<int64_t>(file->second.content.size()) != expectedBytes)
            return Result::Error(ResultCode::NotFound, "no such file");
        std::ofstream out(UltraCanvas::PathFromUtf8(localPath), std::ios::binary | std::ios::trunc);
        out << file->second.content;
        return Result::Ok();
    }

private:
    Result Answer() {
        std::lock_guard<std::mutex> lock(mutex);
        return accountAnswer;
    }
};

// The UI thread: what is posted runs when the test waits.
class Ui {
public:
    std::function<void(std::function<void()>)> Poster() {
        return [this](std::function<void()> task) {
            std::lock_guard<std::mutex> lock(mutex_);
            tasks_.push_back(std::move(task));
            wake_.notify_all();
        };
    }
    // Until `done`, at most ten seconds.
    bool Until(const std::function<bool()>& done) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!done()) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                wake_.wait_for(lock, std::chrono::milliseconds(10), [this]() { return !tasks_.empty(); });
                if (!tasks_.empty()) {
                    task = std::move(tasks_.front());
                    tasks_.pop_front();
                }
            }
            if (task) task();
            if (std::chrono::steady_clock::now() > end) return false;
        }
        return true;
    }

private:
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<std::function<void()>> tasks_;
};

// The answer to what was asked, "(none)" when none came.
std::string AnswerTo(Ui& ui, const std::function<void(CloudStorage::Answer)>& ask) {
    std::string answer = "(none)";
    bool came = false;
    ask([&](const std::string& error) {
        answer = error;
        came = true;
    });
    ui.Until([&]() { return came; });
    return answer;
}

std::string ReadFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

const char* kOne = "0f6b2c1e-3d4a-4b5c-8d7e-9a0b1c2d3e4f";
const char* kTwo = "1a6b2c1e-3d4a-4b5c-8d7e-9a0b1c2d3e4f";
const char* kThree = "2b6b2c1e-3d4a-4b5c-8d7e-9a0b1c2d3e4f";

} // namespace

int main() {
    UltraNet_Initialize();
    const auto store = std::make_shared<StandIn>();
    UltraCloud::RegisterProvider(store);
    const fs::path root = fs::temp_directory_path() /
                          ("chatcube-cloud-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root);
    const std::string folder = UltraCanvas::PathToUtf8(root / "cloud");
    const fs::path sealed = root / "sealed";
    { std::ofstream out(sealed, std::ios::binary); out << std::string(5000, 'x'); }
    const std::string sealedPath = UltraCanvas::PathToUtf8(sealed);
    const UltraIMTransferWatch noWatch;
    Ui ui;
    UltraIMStoredFile stored;

    {   // Nobody signed in.
        CloudStorage cloud(folder, ui.Poster());
        TEST("not ready without an account", !cloud.State().isReady && cloud.GetInfo().canSignIn);
        TEST("up to 64 MB nothing is needed", cloud.Takes(64 * kMiB) == CloudStorage::LargeFile::Goes);
        TEST("a larger one needs an account", cloud.Takes(64 * kMiB + 1) == CloudStorage::LargeFile::NotSignedIn);
        TEST("and it is said", !cloud.WhyNot(CloudStorage::LargeFile::NotSignedIn, 100 * kMiB).empty());
        TEST("asking how it stands leaves no record", AnswerTo(ui, [&](auto done) { cloud.Refresh(done); }).empty() &&
                                                          !fs::exists(root / "cloud" / "accounts.db"));
        TEST("nothing is stored without one",
             cloud.Put(sealedPath, kOne, noWatch, stored).code == UltraIMResultCode::NotAuthenticated);
        TEST("nor deleted", cloud.Remove(kOne).code == UltraIMResultCode::NotAuthenticated);

        // Called off while the browser is open.
        store->browserAnswers = false;
        std::string url;
        const std::string given = AnswerTo(ui, [&](auto done) {
            cloud.SignIn([&](const std::string& u) { url = u; cloud.CancelSignIn(); }, done);
            TEST("it says it waits", cloud.IsSigningIn());
        });
        TEST("called off: no complaint, no account", given.empty() && !cloud.GetInfo().signedIn && !cloud.IsSigningIn());
        TEST("the page was opened", url == "https://account.example.org/sign-in");
        store->browserAnswers = true;

        TEST("signed in", AnswerTo(ui, [&](auto done) { cloud.SignIn([](const std::string&) {}, done); }).empty());
        const CloudStorage::Info info = cloud.GetInfo();
        TEST("whose it is, and what it has", info.signedIn && info.account == "ada@example.org" && info.usedBytes == 0 &&
                                                 info.limitBytes == store->limit && info.largestFile == store->largest &&
                                                 info.moreUrl == "https://store.example.org/storage");
        TEST("ready", cloud.State().isReady && cloud.State().largestFileBytes == store->largest);
        TEST("a large file goes", cloud.Takes(500 * kMiB) == CloudStorage::LargeFile::Goes);
        TEST("a larger one than the plan has does not", cloud.Takes(3000 * kMiB) == CloudStorage::LargeFile::TooLarge);
        cloud.SetChoices({false, 0});
        TEST("switched off", !cloud.State().isReady && cloud.Takes(500 * kMiB) == CloudStorage::LargeFile::SwitchedOff);
        TEST("up to 64 MB still goes", cloud.Takes(kMiB) == CloudStorage::LargeFile::Goes);
    }

    {   // The next start.
        CloudStorage cloud(folder, ui.Poster());
        TEST("still signed in, before anything is asked", cloud.State().isReady && cloud.GetInfo().account == "ada@example.org");

        int64_t done = 0, total = 0;
        UltraIMTransferWatch watch;
        watch.onProgress = [&](int64_t d, int64_t t) { done = d; total = t; };
        TEST("stored", cloud.Put(sealedPath, kOne, watch, stored) && stored.store == "ultraos" && !stored.share.empty());
        TEST("in ChatCube's folder", store->files.count(std::string("/ChatCube/") + kOne) == 1);
        TEST("how far it is was told", done == 5000 && total == 5000);
        TEST("and not after it", !UltraCloud::ThreadTransferProgress());

        // Fetched with the word alone.
        const fs::path fetched = root / "fetched";
        TEST("fetched", cloud.Fetch(stored, UltraCanvas::PathToUtf8(fetched), 5000, noWatch) &&
                            ReadFile(fetched) == ReadFile(sealed));
        TEST("a storage nobody here knows",
             cloud.Fetch({"elsewhere", "word"}, UltraCanvas::PathToUtf8(root / "no"), 5, noWatch).code ==
                 UltraIMResultCode::Unsupported);
        const UltraIMResult gone = cloud.Fetch({"ultraos", "unknown"}, UltraCanvas::PathToUtf8(root / "no"), 5, noWatch);
        TEST("a file that is gone", gone.code == UltraIMResultCode::NotFound && !gone.message.empty());

        // The line breaks before the word comes.
        const int before = store->uploads;
        store->handOverAnswer = Result::Error(ResultCode::Network, "no line");
        TEST("no word: to be tried again",
             cloud.Put(sealedPath, kTwo, noWatch, stored).code == UltraIMResultCode::NetworkError);
        store->handOverAnswer = Result::Ok();
        TEST("then it comes", static_cast<bool>(cloud.Put(sealedPath, kTwo, noWatch, stored)));
        TEST("without storing the file again", store->uploads == before + 1);

        // The plan does not have it.
        store->handOverAnswer = Result::Error(ResultCode::NotInPlan, "not in this plan");
        const UltraIMResult refused = cloud.Put(sealedPath, kThree, noWatch, stored);
        TEST("refused", refused.code == UltraIMResultCode::PermissionDenied && !refused.message.empty());
        TEST("and nothing is left there", store->files.count(std::string("/ChatCube/") + kThree) == 0);
        store->handOverAnswer = Result::Ok();

        // Known before it is sent: nothing is on its way.
        const int sent = store->uploads;
        store->largest = 0;
        TEST("a plan without it: refused",
             cloud.Put(sealedPath, kThree, noWatch, stored).code == UltraIMResultCode::PermissionDenied);
        TEST("before the file is sent", store->uploads == sent && cloud.State().largestFileBytes == 0);
        store->largest = 2048 * kMiB;

        // What is older than it is kept.
        {
            std::lock_guard<std::mutex> lock(store->mutex);
            store->files[std::string("/ChatCube/") + kOne].modified = TimeDaysAgo(31);
            store->files["/ChatCube/ProjectProposalFinalVersion"] = {"mine", TimeDaysAgo(400)};
            store->files["/Taxes/0f6b2c1e-0000-4b5c-8d7e-9a0b1c2d3e4f"] = {"mine", TimeDaysAgo(400)};
        }
        TEST("asked how it stands", AnswerTo(ui, [&](auto a) { cloud.Refresh(a); }).empty());
        TEST("ChatCube's part of it", cloud.GetInfo().ownFiles == 2 && cloud.GetInfo().ownBytes == 10000 &&
                                          cloud.GetInfo().usedBytes == 10008);
        cloud.SetChoices({true, 30});
        TEST("the old one goes", ui.Until([&]() { return cloud.GetInfo().ownFiles == 1; }) &&
                                     store->files.count(std::string("/ChatCube/") + kOne) == 0 &&
                                     store->files.count(std::string("/ChatCube/") + kTwo) == 1);
        TEST("what is not ChatCube's stays", store->files.count("/ChatCube/ProjectProposalFinalVersion") == 1 && store->files.size() == 3);

        // Deleted for everyone.
        TEST("deleted", static_cast<bool>(cloud.Remove(kTwo)) && store->files.count(std::string("/ChatCube/") + kTwo) == 0);
        TEST("deleted already is deleted", static_cast<bool>(cloud.Remove(kTwo)));

        // Not enough room, no plan.
        store->limit = 100 * kMiB;
        store->largest = 0;
        AnswerTo(ui, [&](auto a) { cloud.Refresh(a); });
        TEST("the plan ended", cloud.Takes(65 * kMiB) == CloudStorage::LargeFile::NotInPlan);
        store->largest = 2048 * kMiB;
        AnswerTo(ui, [&](auto a) { cloud.Refresh(a); });
        TEST("too little room", cloud.Takes(100 * kMiB) == CloudStorage::LargeFile::NoRoom &&
                                    cloud.Takes(90 * kMiB) == CloudStorage::LargeFile::Goes);

        // The service said no to one thing, and then to the sign-in.
        store->accountAnswer = Result::Error(ResultCode::Network, "no line");
        TEST("not reached: said, and still signed in", !AnswerTo(ui, [&](auto a) { cloud.Refresh(a); }).empty() &&
                                                           cloud.State().isReady);
        store->accountAnswer = Result::Error(ResultCode::AuthFailed, "ended", 401);
        TEST("the sign-in ended", !AnswerTo(ui, [&](auto a) { cloud.Refresh(a); }).empty() && !cloud.State().isReady &&
                                      cloud.Takes(90 * kMiB) == CloudStorage::LargeFile::SignInAgain);
        store->accountAnswer = Result::Ok();

        // Somebody else signs in: one account, theirs.
        store->user = "bob@example.org";
        TEST("signed in as somebody else",
             AnswerTo(ui, [&](auto a) { cloud.SignIn([](const std::string&) {}, a); }).empty() &&
                 cloud.GetInfo().account == "bob@example.org" && cloud.State().isReady);
        TEST("signed out", AnswerTo(ui, [&](auto a) { cloud.SignOut(a); }).empty() && !cloud.GetInfo().signedIn &&
                               !cloud.State().isReady);
        TEST("with no account left behind", cloud.Remove(kTwo).code == UltraIMResultCode::NotAuthenticated);
        TEST("a file still comes without one",
             cloud.Fetch({"ultraos", "unknown"}, UltraCanvas::PathToUtf8(root / "no"), 5, noWatch).code ==
                 UltraIMResultCode::NotFound);

        // Closed while the browser is open: at once, and nobody is told.
        store->browserAnswers = false;
        bool told = false;
        cloud.SignIn([](const std::string&) {}, [&](const std::string&) { told = true; });
        const auto start = std::chrono::steady_clock::now();
        cloud.Close();
        TEST("closed at once", std::chrono::steady_clock::now() - start < std::chrono::seconds(3) && !told);
        store->browserAnswers = true;
    }
    {
        CloudStorage cloud(folder, ui.Poster());
        TEST("signed out at the next start too", !cloud.GetInfo().signedIn && cloud.GetInfo().account.empty());
    }

    std::error_code ec;
    fs::remove_all(root, ec);
    std::cerr << "\n" << (testCount - failCount) << " of " << testCount << " passed" << std::endl;
    UltraNet_Shutdown();
    return failCount == 0 ? 0 : 1;
}

// Tests/FilerFtpServerTest.cpp
// UltraFiler's remote drives against a real FTP server: what the fake-seam
// tests (Tests/UltraCloud/test_ftp.cpp, test_uploads.cpp) cannot show - the
// commands that actually go over the wire, and the order the window hears
// about them in.
//
//   * a drive is added, its root listed (onListingArrived);
//   * a folder is made, and a batch of files uploaded into it: each upload
//     is in the folder's cached listing when onUploadLanded fires for it,
//     and the server is asked for the folder once, after the last upload -
//     not once per file - although the window refreshes the folder after
//     every one (onOperationFinished -> List, as UltraFilerWindow does);
//   * every file arrives whole, under its name, and no hidden part file is
//     left behind;
//   * MakeDirectory with mayExist makes a missing folder, and passes over
//     one that is there, where without it the server's refusal is reported;
//   * an upload the server refuses (a read-only folder) reaches
//     onTransferFailed, and onOperationFinished then carries no message;
//   * a rename asked for behind a batch of uploads goes ahead of the ones
//     waiting, and a rename of the folder they go into waits for them;
//   * DropQueuedTransfers drops the uploads still waiting, which never reach
//     the server;
//   * a rename, a download and a delete go through.
//
// Needs a server: ULTRAFILER_FTP_TEST_URL (e.g. ftp://127.0.0.1:2121), with
// ULTRAFILER_FTP_TEST_USER / ULTRAFILER_FTP_TEST_PASSWORD, a writable root
// holding a folder "locked" the user cannot write, and - for the command
// counts - ULTRAFILER_FTP_TEST_LOG, a file the server appends every command
// it receives to, one per line ("<time> <COMMAND> <argument> ..."). Without
// the URL it skips. Tests/ftp_test_server.py is such a server (pyftpdlib).
// Point XDG_CONFIG_HOME at a scratch folder: the drive is added to
// UltraFiler's own drive list.
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraFilerRemoteDrives.h"
#include "UltraFilerRemotePath.h"

#include <UltraCloud/UltraCloudService.h>
#include <UltraCloud/UltraCloudTypes.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    if (!condition) ++g_failures;
}

std::string Env(const char* name, const std::string& fallback = std::string()) {
    const char* v = std::getenv(name);
    return v && *v ? std::string(v) : fallback;
}

UltraCanvasApplication* g_app = nullptr;

// Pumps the UI thread - where the drives' callbacks are delivered - until
// `done` holds or `ms` have passed.
template <typename Done>
bool PumpUntil(Done done, int ms) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (!done()) {
        if (std::chrono::steady_clock::now() >= until) return false;
        g_app->RunOnce();
    }
    return true;
}

void PumpFor(int ms) {
    PumpUntil([] { return false; }, ms);
}

// The server's command log, from `from` bytes on.
std::vector<std::string> LogLines(const std::string& path, std::streamoff from) {
    std::vector<std::string> lines;
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    if (!in) return lines;
    in.seekg(from);
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);
    return lines;
}

std::streamoff LogSize(const std::string& path) {
    std::error_code ec;
    const auto size = fs::file_size(PathFromUtf8(path), ec);
    return ec ? 0 : static_cast<std::streamoff>(size);
}

// How many commands `command` the log holds whose line mentions `needle`
// (an argument or the working folder).
int CountCommands(const std::vector<std::string>& lines, const std::string& command,
                  const std::string& needle) {
    int n = 0;
    for (const std::string& line : lines) {
        std::istringstream words(line);
        std::string time, cmd;
        words >> time >> cmd;
        if (cmd == command && line.find(needle) != std::string::npos) ++n;
    }
    return n;
}

int CountListings(const std::vector<std::string>& lines, const std::string& needle) {
    return CountCommands(lines, "LIST", needle) + CountCommands(lines, "MLSD", needle) +
           CountCommands(lines, "NLST", needle);
}

bool Lists(const std::vector<FilerEntry>& entries, const std::string& name) {
    return std::any_of(entries.begin(), entries.end(),
                       [&](const FilerEntry& e) { return e.name == name; });
}

void WriteFile(const fs::path& path, std::size_t size, char fill) {
    std::ofstream out(path, std::ios::binary);
    std::string chunk(64 * 1024, fill);
    for (std::size_t left = size; left > 0;) {
        const std::size_t n = std::min(left, chunk.size());
        out.write(chunk.data(), static_cast<std::streamsize>(n));
        left -= n;
    }
}

std::string ReadAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

}   // namespace

int main() {
    const std::string url = Env("ULTRAFILER_FTP_TEST_URL");
    if (url.empty()) {
        std::cout << "SKIP: ULTRAFILER_FTP_TEST_URL is not set (an FTP server to test against)\n";
        return 0;
    }
    const std::string user = Env("ULTRAFILER_FTP_TEST_USER", "tester");
    const std::string password = Env("ULTRAFILER_FTP_TEST_PASSWORD", "secret");
    const std::string logPath = Env("ULTRAFILER_FTP_TEST_LOG");
    const std::string serverRoot = Env("ULTRAFILER_FTP_TEST_ROOT");   // optional: the server's folder, to look at

    UltraCanvasApplication app;
    if (!app.Initialize("FilerFtpServerTest")) {
        std::cout << "SKIP: the application could not start\n";
        return 0;
    }
    g_app = &app;
    // RunOnce waits for the next native event, posted task or timer; with
    // none of those due it would wait for good, and PumpUntil's deadline
    // would never be looked at. A tick keeps it coming back.
    app.StartTimer(50, true, [](TimerId) {});

    if (!UltraFilerRemoteDrives::Available()) {
        std::cout << "FAIL: this build carries no remote drives (UltraCloud)\n";
        return 1;
    }

    const fs::path scratch = fs::temp_directory_path() /
            ("FilerFtpServerTest-" + std::to_string(std::chrono::steady_clock::now()
                                                            .time_since_epoch().count()));
    fs::create_directories(scratch / "up");
    fs::create_directories(scratch / "down");

    UltraFilerRemoteDrives drives;

    // What the callbacks saw, in the order they fired.
    std::vector<std::string> arrived;
    struct Landed { std::string folder, file; bool inCache; };
    std::vector<Landed> landed;
    struct Finished { std::string folder, message; };
    std::vector<Finished> finished;
    std::vector<RemoteFailedTransfer> failedTransfers;

    drives.onListingArrived = [&](const std::string& path) { arrived.push_back(path); };
    drives.onUploadLanded = [&](const std::string& folder, const std::string& file) {
        std::vector<FilerEntry> cached;
        const bool have = drives.CachedListing(folder, cached) &&
                          Lists(cached, RemoteFilerName(file));
        landed.push_back({folder, file, have});
    };
    drives.onOperationFinished = [&](const std::string& folder, const std::string& message,
                                     RemoteFailure) {
        finished.push_back({folder, message});
        // What the window does: show the folder again, from the cache.
        if (IsRemoteFilerPath(folder)) {
            std::vector<FilerEntry> shown;
            std::string err;
            drives.List(folder, shown, err);
        }
    };
    drives.onTransferFailed = [&](const RemoteFailedTransfer& failed) {
        failedTransfers.push_back(failed);
        return true;   // the window's Retry / Skip question takes it
    };

    // ---- the drive --------------------------------------------------------
    std::cout << "Adding the drive " << url << "\n";
    std::string err;
    drives.Reload(err);
    auto service = drives.Service();
    Check(service != nullptr, "the drive list opened" + (err.empty() ? "" : " (" + err + ")"));
    if (!service) return 1;
    UltraCloud::Account account;
    account.providerId = "ftp";
    account.displayName = "Test FTP";
    account.serverUrl = url;
    account.username = user;
    UltraCloud::Credentials credentials;
    credentials.username = user;
    credentials.password = password;
    const UltraCloud::Result added = service->AddAccount(account, credentials, /*verify=*/true);
    Check(added.IsOk(), "the account was added and signed in" +
                        (added.IsOk() ? "" : " (" + added.message + ")"));
    if (!added.IsOk()) return 1;
    err.clear();
    Check(drives.Reload(err), "the drive list was read again");
    RemoteDrive drive;
    Check(drives.Find(account.accountId, drive), "the drive is listed as " + account.accountId);
    const std::string root = drive.rootPath;

    // ---- the root ---------------------------------------------------------
    std::vector<FilerEntry> listing;
    err.clear();
    drives.List(root, listing, err);   // a miss: queues the fetch
    Check(PumpUntil([&] { return std::count(arrived.begin(), arrived.end(), root) > 0; }, 15000),
          "the root's listing arrived");
    listing.clear();
    Check(drives.List(root, listing, err) && Lists(listing, "locked"),
          "the root lists the folder \"locked\"");

    // ---- a folder, and a batch of uploads into it -------------------------
    const std::string batchName = "batch-" + std::to_string(std::time(nullptr));
    const std::string batch = RemoteFilerChild(root, batchName);
    err.clear();
    Check(drives.Submit(RemoteOperation::MakeDirectory, root, batchName, true, err),
          "making " + batchName + " was queued" + (err.empty() ? "" : " (" + err + ")"));
    Check(PumpUntil([&] { return !finished.empty(); }, 15000) && finished.back().message.empty(),
          "the folder was made" + (finished.empty() ? "" : " " + finished.back().message));
    finished.clear();
    listing.clear();
    drives.List(batch, listing, err);
    Check(PumpUntil([&] { return std::count(arrived.begin(), arrived.end(), batch) > 0; }, 15000),
          "the new folder's listing arrived");

    const int kFiles = 8;
    std::vector<std::string> names;
    for (int i = 0; i < kFiles; ++i) {
        const std::string name = "file-" + std::to_string(i) + ".bin";
        WriteFile(scratch / "up" / name, 300 * 1024 + static_cast<std::size_t>(i) * 1000,
                  static_cast<char>('a' + i));
        names.push_back(name);
    }
    const std::streamoff logBefore = LogSize(logPath);
    const std::size_t arrivedBefore = std::count(arrived.begin(), arrived.end(), batch);
    for (const std::string& name : names) {
        err.clear();
        if (!drives.Upload(batch, PathToUtf8(scratch / "up" / name), err))
            Check(false, "upload of " + name + " queued (" + err + ")");
    }
    const bool allIn = PumpUntil([&] {
        return finished.size() >= static_cast<std::size_t>(kFiles) &&
               drives.PendingTransfers().empty();
    }, 60000);
    Check(allIn, "every upload finished (" + std::to_string(finished.size()) + " of " +
                 std::to_string(kFiles) + ")");
    // The folder's own listing, asked for after the last upload.
    const bool relisted = PumpUntil([&] {
        return static_cast<std::size_t>(std::count(arrived.begin(), arrived.end(), batch)) >
               arrivedBefore;
    }, 15000);
    PumpFor(1500);   // anything more the uploads would set off
    Check(relisted, "the folder was listed again once the uploads were in");

    Check(landed.size() == static_cast<std::size_t>(kFiles),
          "onUploadLanded fired once per upload (" + std::to_string(landed.size()) + ")");
    bool allCached = !landed.empty();
    for (const Landed& l : landed) allCached = allCached && l.inCache && l.folder == batch;
    Check(allCached, "each upload was in its folder's cached listing when it landed");
    bool inOrder = landed.size() == names.size();
    for (std::size_t i = 0; inOrder && i < names.size(); ++i)
        inOrder = RemoteFilerName(landed[i].file) == names[i];
    Check(inOrder, "they landed in the order they were queued");
    bool noMessages = true;
    for (const Finished& f : finished) noMessages = noMessages && f.message.empty() && f.folder == batch;
    Check(noMessages, "onOperationFinished named the folder, with no error, for each");

    if (!logPath.empty()) {
        const auto lines = LogLines(logPath, logBefore);
        const int stores = CountCommands(lines, "STOR", "");
        const int listings = CountListings(lines, batchName);
        std::cout << "  server: " << stores << " STOR, " << listings
                  << " listing(s) of the folder during the batch\n";
        Check(stores == kFiles, "one STOR per file");
        Check(listings >= 1 && listings <= 2,
              "the folder was listed once or twice for the batch, not per file (" +
                      std::to_string(listings) + ")");
    }
    listing.clear();
    drives.List(batch, listing, err);
    bool allListed = true;
    for (const std::string& name : names) allListed = allListed && Lists(listing, name);
    Check(allListed, "the server's listing has every file");
    bool partLeft = false;
    for (const FilerEntry& e : listing)
        if (e.name.find(".part") != std::string::npos || (!e.name.empty() && e.name[0] == '.'))
            partLeft = true;
    Check(!partLeft, "no part file was left behind");
    if (!serverRoot.empty()) {
        bool whole = true;
        for (const std::string& name : names) {
            std::error_code ec;
            whole = whole && fs::file_size(fs::path(serverRoot) / batchName / name, ec) ==
                             fs::file_size(scratch / "up" / name);
        }
        Check(whole, "every file on the server is the size it was sent at");
    }

    // ---- mayExist ---------------------------------------------------------
    finished.clear();
    err.clear();
    drives.Submit(RemoteOperation::MakeDirectory, batch, "sub1", true, err, /*mayExist=*/true);
    Check(PumpUntil([&] { return finished.size() >= 1; }, 15000) && finished[0].message.empty(),
          "mayExist makes a folder that is not there");
    finished.clear();
    drives.Submit(RemoteOperation::MakeDirectory, batch, "sub1", true, err);
    Check(PumpUntil([&] { return finished.size() >= 1; }, 15000) && !finished[0].message.empty(),
          "without mayExist, making it again is refused" +
                  (finished.empty() ? std::string() : " (\"" + finished[0].message + "\")"));
    finished.clear();
    const std::streamoff logMkd = LogSize(logPath);
    drives.Submit(RemoteOperation::MakeDirectory, batch, "sub1", true, err, /*mayExist=*/true);
    Check(PumpUntil([&] { return finished.size() >= 1; }, 15000) && finished[0].message.empty(),
          "with mayExist, a folder that is there counts as made");
    if (!logPath.empty())
        Check(CountCommands(LogLines(logPath, logMkd), "MKD", "") == 0,
              "... and the server was not asked to make it");
    PumpFor(500);

    // ---- an upload the server refuses -------------------------------------
    finished.clear();
    failedTransfers.clear();
    const std::string locked = RemoteFilerChild(root, "locked");
    err.clear();
    drives.Upload(locked, PathToUtf8(scratch / "up" / names[0]), err);
    Check(PumpUntil([&] { return !finished.empty(); }, 15000), "the refused upload finished");
    Check(failedTransfers.size() == 1 && failedTransfers[0].upload &&
                  failedTransfers[0].remoteFolder == locked,
          "onTransferFailed was told" +
                  (failedTransfers.empty() ? std::string()
                                           : " (\"" + failedTransfers[0].message + "\")"));
    Check(!finished.empty() && finished[0].message.empty(),
          "taken on by the question, onOperationFinished says nothing more");
    PumpFor(500);

    // ---- a change goes ahead of the uploads waiting -----------------------
    // A rename asked for behind a batch of uploads is carried out once the
    // one being sent is in, not after the last; a rename of the folder
    // they go into waits for them.
    {
        finished.clear();
        drives.Submit(RemoteOperation::MakeDirectory, batch, "keep", true, err);
        PumpUntil([&] { return !finished.empty(); }, 15000);
        const std::string keep = RemoteFilerChild(batch, "keep");
        std::vector<std::string> queuedNames;
        for (int i = 0; i < 5; ++i) {
            const std::string name = "queued-" + std::to_string(i) + ".bin";
            WriteFile(scratch / "up" / name, 4u * 1024 * 1024, static_cast<char>('k' + i));
            queuedNames.push_back(name);
        }
        const std::streamoff logAhead = LogSize(logPath);
        finished.clear();
        for (const std::string& name : queuedNames)
            drives.Upload(batch, PathToUtf8(scratch / "up" / name), err);
        for (int i = 0; i < 3; ++i)
            drives.Upload(keep, PathToUtf8(scratch / "up" / names[static_cast<std::size_t>(i)]), err);
        drives.Submit(RemoteOperation::Rename, RemoteFilerChild(batch, names[2]), "ahead.bin", false, err);
        drives.Submit(RemoteOperation::Rename, keep, "kept", true, err);
        Check(PumpUntil([&] { return drives.PendingTransfers().empty() && finished.size() >= 10; }, 60000),
              "the uploads and both renames finished (" + std::to_string(finished.size()) + " of 10)");
        bool allFine = true;
        for (const Finished& f : finished) allFine = allFine && f.message.empty();
        Check(allFine, "... without an error");
        if (!logPath.empty()) {
            const auto lines = LogLines(logPath, logAhead);
            int storsBeforeRename = -1, storsIntoKeepBeforeFolderRename = -1, stors = 0, intoKeep = 0;
            for (const std::string& line : lines) {
                std::istringstream words(line);
                std::string time, cmd, arg;
                words >> time >> cmd >> arg;
                if (cmd == "STOR") {
                    ++stors;
                    if (line.find("/keep") != std::string::npos) ++intoKeep;
                }
                if (cmd == "RNTO" && arg == "ahead.bin") storsBeforeRename = stors;
                if (cmd == "RNTO" && arg == "kept") storsIntoKeepBeforeFolderRename = intoKeep;
            }
            std::cout << "  server: the rename came after " << storsBeforeRename << " of 8 STORs\n";
            Check(storsBeforeRename >= 0 && storsBeforeRename <= 2,
                  "the rename went ahead of the uploads waiting");
            Check(storsIntoKeepBeforeFolderRename == 3,
                  "the folder's rename waited for the uploads into it (" +
                          std::to_string(storsIntoKeepBeforeFolderRename) + " of 3 before it)");
        }
        if (!serverRoot.empty()) {
            int inKept = 0;
            for (int i = 0; i < 3; ++i)
                inKept += fs::exists(fs::path(serverRoot) / batchName / "kept" / names[static_cast<std::size_t>(i)]) ? 1 : 0;
            Check(inKept == 3, "the renamed folder holds the three files sent into it");
        }
        PumpFor(500);
    }

    // ---- uploads dropped while waiting ------------------------------------
    const int kQueued = 6;
    std::vector<std::string> big;
    for (int i = 0; i < kQueued; ++i) {
        const std::string name = "big-" + std::to_string(i) + ".bin";
        WriteFile(scratch / "up" / name, 24u * 1024 * 1024, static_cast<char>('A' + i));
        big.push_back(name);
    }
    finished.clear();
    // Dropped once one of them is under way. How many the worker has sent
    // by then depends on the speed of the line, so the checks are that the
    // one under way is not dropped and that exactly the others reach the
    // server.
    for (const std::string& name : big) drives.Upload(batch, PathToUtf8(scratch / "up" / name), err);
    Check(PumpUntil([&] {
              const auto pending = drives.PendingTransfers();
              return !pending.empty() && pending.front().running;
          }, 15000),
          "an upload of the batch is under way");
    const std::size_t pendingBefore = drives.PendingTransfers().size();
    const std::size_t dropped = drives.DropQueuedTransfers();
    std::cout << "  dropped " << dropped << " of " << pendingBefore << " still pending\n";
    Check(pendingBefore >= 1 && dropped == pendingBefore - 1,
          "DropQueuedTransfers dropped the uploads waiting, not the one under way");
    Check(PumpUntil([&] { return drives.PendingTransfers().empty(); }, 60000),
          "the running one ended, nothing is left");
    PumpFor(1500);
    listing.clear();
    drives.RefreshFolder(batch);
    const std::size_t before = std::count(arrived.begin(), arrived.end(), batch);
    PumpUntil([&] { return static_cast<std::size_t>(std::count(arrived.begin(), arrived.end(), batch)) > before; }, 15000);
    drives.List(batch, listing, err);
    int bigThere = 0;
    for (const std::string& name : big) bigThere += Lists(listing, name) ? 1 : 0;
    Check(bigThere == kQueued - static_cast<int>(dropped),
          "only the uploads not dropped reached the server (" + std::to_string(bigThere) + ")");

    // ---- rename, download, delete -----------------------------------------
    finished.clear();
    drives.Submit(RemoteOperation::Rename, RemoteFilerChild(batch, names[1]), "renamed.bin", false, err);
    Check(PumpUntil([&] { return !finished.empty(); }, 15000) && finished[0].message.empty(),
          "a file was renamed");
    finished.clear();
    std::string savedAs;
    err.clear();
    Check(drives.Download(RemoteFilerChild(batch, "renamed.bin"), PathToUtf8(scratch / "down"),
                          savedAs, err),
          "its download was queued" + (err.empty() ? "" : " (" + err + ")"));
    Check(PumpUntil([&] { return !finished.empty(); }, 15000) && finished[0].message.empty(),
          "it came down");
    Check(!savedAs.empty() && ReadAll(PathFromUtf8(savedAs)) == ReadAll(scratch / "up" / names[1]),
          "byte for byte what went up");
    finished.clear();
    drives.Submit(RemoteOperation::Delete, RemoteFilerChild(batch, "sub1"), "", true, err);
    Check(PumpUntil([&] { return !finished.empty(); }, 15000) && finished[0].message.empty(),
          "a folder was deleted" + (finished.empty() ? "" : " " + finished[0].message));

    drives.Stop();
    std::error_code ec;
    fs::remove_all(scratch, ec);
    std::cout << "\n" << (g_failures ? "FAILED" : "PASSED") << ": " << g_failures
              << " failure(s)\n";
    return g_failures ? 1 : 0;
}

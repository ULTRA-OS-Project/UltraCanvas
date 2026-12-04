// Tests/SingleInstanceTakeOverTest.cpp
// UltraCanvasSingleInstance::TakeOverOlderCopies: a start of a newer build
// takes over from an older copy that runs, instead of bringing it forward.
//
//   - CompareVersions, part by part ("0.1.10" after "0.1.9").
//   - A running copy of an older version gives way: it runs its SetOnYield
//     action, and the newer start's Claim() answers First with TookOver().
//   - A running copy of the same or a newer version is brought forward
//     (HandedOff), as before, and keeps running.
//   - A copy built before there was a take-over (it never called
//     TakeOverOlderCopies, so it cannot be asked) is brought forward without
//     endCopiesThatCannotYield, and ended with it.
//
// The running copies are this program again (--child), each started on its
// own; they claim, listen and wait. Everything happens on a private bus
// (XDG_RUNTIME_DIR, XDG_DATA_HOME under a temporary folder) and a private
// lock folder, so a user's own bus and applications are never touched.
// Headless: the copies have no application, so a copy gives way from the bus
// thread. POSIX only (the copies are started with fork/exec and ended with
// signals); elsewhere only CompareVersions runs.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "UltraCanvasSingleInstance.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#if defined(__unix__) && !defined(__ANDROID__)
#define SINGLE_INSTANCE_TEST_PROCESSES 1
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace UltraCanvas;
namespace fs = std::filesystem;

static int failures = 0;
static int checks = 0;

#define CHECK(cond, what) do { \
    ++checks; \
    if (cond) { \
        std::printf("  PASS  %s\n", what); \
    } else { \
        ++failures; \
        std::printf("  FAIL  %s (%s:%d)\n", what, __FILE__, __LINE__); \
    } \
    std::fflush(stdout); \
} while (0)

static const char* kAppId = "org.ultraos.singleinstancetakeovertest";
static const char* kName = "SingleInstanceTakeOverTest";

static void TestCompareVersions() {
    std::printf("CompareVersions\n");
    using SI = UltraCanvasSingleInstance;
    CHECK(SI::CompareVersions("0.1.4", "0.1.3") > 0, "0.1.4 is newer than 0.1.3");
    CHECK(SI::CompareVersions("0.1.3", "0.1.4") < 0, "0.1.3 is older than 0.1.4");
    CHECK(SI::CompareVersions("0.1.10", "0.1.9") > 0, "parts compare as numbers: 0.1.10 after 0.1.9");
    CHECK(SI::CompareVersions("1.2", "1.2.0") == 0, "a missing part counts as 0");
    CHECK(SI::CompareVersions("1.2.1", "1.2") > 0, "1.2.1 after 1.2");
    CHECK(SI::CompareVersions("2.0", "1.99.99") > 0, "the first part decides");
    CHECK(SI::CompareVersions("1.0.0", "1.0.0") == 0, "the same version");
    CHECK(SI::CompareVersions("1.0.0rc2", "1.0.0") == 0, "letters after a part's digits are ignored");
    CHECK(SI::CompareVersions("", "0.0.1") < 0, "no version is older than any");
}

#ifdef SINGLE_INSTANCE_TEST_PROCESSES

// ----- the running copy -----------------------------------------------------

// --child <listen|legacy> <version> <lock folder>: claims, listens and waits
// up to thirty seconds. "listen" opted in to the take-over and exits 0 once it
// gave way; "legacy" did not, as a copy built before there was one.
static int RunChild(const std::string& role, const std::string& version, const std::string& lockDir) {
    UltraCanvasSingleInstance instance(kAppId, kName);
    std::atomic<bool> yielded{false};
    if (role == "listen") {
        instance.TakeOverOlderCopies(version);
        instance.SetOnYield([&yielded]() { yielded = true; });
    }
    if (instance.Claim(JSONValue::MakeObject(), lockDir) != UltraCanvasSingleInstance::Start::First) return 3;
    instance.Listen([](const JSONValue&) {});
    std::ofstream(lockDir + "/ready-" + std::to_string(::getpid())) << version << "\n";
    for (int i = 0; i < 300 && !yielded; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    instance.Close();
    return yielded ? 0 : 2;
}

// ----- the test -------------------------------------------------------------

struct Child {
    pid_t pid = -1;
};

static Child StartChild(const std::string& role, const std::string& version, const std::string& lockDir) {
    Child child;
    const pid_t pid = ::fork();
    if (pid == 0) {
        const char* argv[] = {"SingleInstanceTakeOverTest", "--child", role.c_str(), version.c_str(),
                              lockDir.c_str(), nullptr};
        ::execv("/proc/self/exe", const_cast<char* const*>(argv));
        ::_exit(127);
    }
    child.pid = pid;
    // Ready once it listens: it writes its file after Listen().
    const std::string ready = lockDir + "/ready-" + std::to_string(pid);
    for (int i = 0; i < 200 && !fs::exists(ready); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    // Listen() subscribed from the bus thread; give the broker a moment.
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    return child;
}

// Waits up to `seconds` for the child to end: its wait status, or -1.
static int WaitChild(Child& child, int seconds) {
    for (int i = 0; i < seconds * 20; ++i) {
        int status = 0;
        const pid_t done = ::waitpid(child.pid, &status, WNOHANG);
        if (done == child.pid) {
            child.pid = -1;
            return status;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return -1;
}

static void StopChild(Child& child) {
    if (child.pid <= 0) return;
    ::kill(child.pid, SIGKILL);
    int status = 0;
    ::waitpid(child.pid, &status, 0);
    child.pid = -1;
}

static bool StillRunning(const Child& child) {
    int status = 0;
    return child.pid > 0 && ::waitpid(child.pid, &status, WNOHANG) == 0;
}

// One newer, older or equal start against one running copy.
struct Outcome {
    UltraCanvasSingleInstance::Start start;
    bool tookOver;
};
static Outcome StartAgainst(const std::string& version, bool endUnaskable, const std::string& lockDir) {
    UltraCanvasSingleInstance instance(kAppId, kName);
    instance.TakeOverOlderCopies(version, endUnaskable);
    const auto start = instance.Claim(JSONValue::MakeObject(), lockDir);
    return {start, instance.TookOver()};
    // The lock, when this start got it, goes with `instance`.
}

static void TestTakeOver(const std::string& lockDir) {
    using Start = UltraCanvasSingleInstance::Start;

    std::printf("A newer start takes over from an older copy\n");
    {
        Child old = StartChild("listen", "0.1.3", lockDir);
        CHECK(StillRunning(old), "the 0.1.3 copy runs");
        const Outcome outcome = StartAgainst("0.1.4", false, lockDir);
        CHECK(outcome.start == Start::First, "the 0.1.4 start runs (First)");
        CHECK(outcome.tookOver, "... and says it took over");
        const int status = WaitChild(old, 10);
        CHECK(status != -1 && WIFEXITED(status) && WEXITSTATUS(status) == 0,
              "the 0.1.3 copy gave way (its SetOnYield ran) and ended");
        StopChild(old);
    }

    std::printf("A start of the same version brings the running copy forward\n");
    {
        Child same = StartChild("listen", "0.1.4", lockDir);
        const Outcome outcome = StartAgainst("0.1.4", true, lockDir);
        CHECK(outcome.start == Start::HandedOff, "the second 0.1.4 start hands over");
        CHECK(!outcome.tookOver, "... and took nothing over");
        CHECK(StillRunning(same), "the running 0.1.4 copy keeps running");
        StopChild(same);
    }

    std::printf("An older start brings a newer running copy forward\n");
    {
        Child newer = StartChild("listen", "0.2.0", lockDir);
        const Outcome outcome = StartAgainst("0.1.4", true, lockDir);
        CHECK(outcome.start == Start::HandedOff, "the 0.1.4 start hands over to 0.2.0");
        CHECK(StillRunning(newer), "the running 0.2.0 copy keeps running");
        StopChild(newer);
    }

    std::printf("A copy built before the take-over\n");
    {
        Child legacy = StartChild("legacy", "0.1.3", lockDir);
        const Outcome brought = StartAgainst("0.1.4", false, lockDir);
        CHECK(brought.start == Start::HandedOff,
              "without endCopiesThatCannotYield it is brought forward, as before");
        CHECK(StillRunning(legacy), "... and keeps running");

        const Outcome ended = StartAgainst("0.1.4", true, lockDir);
        CHECK(ended.start == Start::First, "with endCopiesThatCannotYield the newer start runs (First)");
        CHECK(ended.tookOver, "... and says it took over");
        const int status = WaitChild(legacy, 5);
        CHECK(status != -1 && WIFSIGNALED(status),
              "the old copy was ended (it could not be asked to give way)");
        StopChild(legacy);
    }
}

#endif // SINGLE_INSTANCE_TEST_PROCESSES

int main(int argc, char* argv[]) {
#ifdef SINGLE_INSTANCE_TEST_PROCESSES
    if (argc == 5 && std::string(argv[1]) == "--child") return RunChild(argv[2], argv[3], argv[4]);
#else
    (void)argc;
    (void)argv;
#endif
    std::printf("SingleInstanceTakeOverTest\n");
    TestCompareVersions();

#if defined(SINGLE_INSTANCE_TEST_PROCESSES) && defined(ULTRACANVAS_SINGLE_INSTANCE_HAVE_ULTRAMESSAGE)
    // A private bus, journal and lock folder, inherited by the copies.
    const fs::path root = fs::temp_directory_path() / ("SingleInstanceTakeOverTest-" + std::to_string(::getpid()));
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "run", ec);
    fs::create_directories(root / "data", ec);
    fs::create_directories(root / "locks", ec);
    fs::permissions(root / "run", fs::perms::owner_all, ec);
    ::setenv("XDG_RUNTIME_DIR", (root / "run").c_str(), 1);
    ::setenv("XDG_DATA_HOME", (root / "data").c_str(), 1);
    TestTakeOver((root / "locks").string());
    fs::remove_all(root, ec);
#else
    std::printf("SKIP  the take-over between running copies (needs UltraMessage and POSIX processes)\n");
#endif

    std::printf("%d/%d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}

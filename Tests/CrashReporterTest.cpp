// Tests/CrashReporterTest.cpp
// The Windows crash reporter (OS/MSWindows/UltraCanvasWindowsDiagnostics.cpp)
// against real crashes: this test starts itself once for every way a program
// can end by accident, and each has to leave exactly one minidump and one
// report in the log that says what happened.
//
// Most of them never reach an unhandled-exception filter - abort() and all
// that ends in it, a corrupted heap - or reach it on a stack with no room
// left, and until 1.3.0 of the reporter they closed the window without a
// message, a log line or a dump.
//
// "busy" crashes while other threads allocate without a pause. Writing a dump
// stops every other thread, and one stopped inside the heap used to leave the
// heap locked for the writer: the program hung with an empty dump, now and
// then in any program with threads, most times in this one.
//
// "threads" crashes a worker while others work and wait, "together" four
// workers in the same moment: the report has to say which thread crashed and
// what the others were doing. How many others there are is not the test's to
// say: Windows starts idle workers of its own in a program, and a library may
// have a thread at work (GLib reads the registry in one). So the totals are
// held against the threads listed below them, and the test's own threads have
// to be among them.
//
// Windows only: the reporter exists nowhere else. Under Wine, which neither
// ends a program for a corrupted heap nor hands it a stack overflow, and writes
// dumps in a way of its own, "heap", "stack" and "busy" are named as left out.
// Author: UltraCanvas Framework

#include "UltraCanvasWindowsDiagnostics.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const std::string& what) {
    ++g_checks;
    std::printf("  %s  %s\n", condition ? "PASS" : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!condition) ++g_failures;
}

// ----- the ways to crash, in the copy -----

constexpr int kStillRunning = 9;   // the copy's exit code when nothing ended it

[[noreturn]] void ThrowText(const char* text) { throw std::runtime_error(text); }

void ThrowsThroughNoexcept() noexcept { ThrowText("the picture could not be read"); }

// Each call keeps some stack and has work left after the next one returns, so
// no optimiser turns it into a loop.
volatile int g_depth = 0;
int Deeper(int n) {
    volatile char room[1024];
    room[n % 1024] = static_cast<char>(n);
    g_depth = n;
    const int below = g_depth >= 0 ? Deeper(n + 1) : 0;
    return below + room[(n + 7) % 1024];
}

void CrashByFault() {
    volatile int* volatile nowhere = nullptr;   // a store no optimiser drops
    *nowhere = 1;
}

// Blocks too large for the heap's lock-free front end, so that a thread is
// inside the heap's lock most of the time.
void KeepTheHeapBusy() {
    for (SIZE_T size = 20000;; size = size < 200000 ? size + 4096 : 20000)
        HeapFree(GetProcessHeap(), 0, HeapAlloc(GetProcessHeap(), 0, size));
}

std::atomic<int> g_turns{0};
std::atomic<bool> g_now{false};

// SetThreadDescription, which Windows has since 10 1607.
void NameThisThread(const wchar_t* name) {
    using Fn = HRESULT(WINAPI*)(HANDLE, PCWSTR);
    if (HMODULE kernel = GetModuleHandleW(L"kernelbase.dll")) {
        if (const auto set = reinterpret_cast<Fn>(reinterpret_cast<void (*)()>(GetProcAddress(kernel, "SetThreadDescription"))))
            set(GetCurrentThread(), name);
    }
}

void WorkWithoutEnd() {
    NameThisThread(L"busy worker");
    for (;;) ++g_turns;
}

void CrashWhenTold() {
    while (!g_now) ++g_turns;
    CrashByFault();
}

int CrashAs(const std::string& how) {
    UltraCanvas::InstallWindowsCrashReporter("CrashReporterTest");
    if (how == "fault") {
        CrashByFault();
    } else if (how == "busy") {
        for (int i = 0; i < 4; ++i) std::thread(KeepTheHeapBusy).detach();
        Sleep(100);
        CrashByFault();
    } else if (how == "threads") {
        std::thread(WorkWithoutEnd).detach();
        std::thread([] { Sleep(INFINITE); }).detach();
        Sleep(200);
        std::thread(CrashByFault).join();
    } else if (how == "together") {
        for (int i = 0; i < 4; ++i) std::thread(CrashWhenTold).detach();
        Sleep(200);
        g_now = true;
        Sleep(INFINITE);
    } else if (how == "abort") {
        std::abort();
    } else if (how == "installed-twice") {
        UltraCanvas::InstallWindowsCrashReporter("CrashReporterTest");
        ThrowsThroughNoexcept();
    } else if (how == "noexcept") {
        ThrowsThroughNoexcept();
    } else if (how == "worker") {
        std::thread worker([] { ThrowText("thrown on a worker"); });
        worker.join();
    } else if (how == "running-thread") {
        std::thread worker([] { Sleep(20000); });
    } else if (how == "heap") {
        HANDLE heap = GetProcessHeap();
        void* block = HeapAlloc(heap, 0, 4096);
        HeapFree(heap, 0, block);
        HeapFree(heap, 0, block);
    } else if (how == "stack") {
        return Deeper(0) == 0 ? kStillRunning : kStillRunning + 1;
    }
    return kStillRunning;
}

// ----- the test -----

bool UnderWine() {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll && GetProcAddress(ntdll, "wine_get_version") != nullptr;
}

std::wstring OwnPath() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return path;
}

std::wstring Wide(const std::string& ascii) { return std::wstring(ascii.begin(), ascii.end()); }

std::string ReadFileBytes(const std::wstring& path) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {};
    std::string bytes;
    char buffer[4096];
    DWORD got = 0;
    while (ReadFile(file, buffer, sizeof(buffer), &got, nullptr) && got > 0) bytes.append(buffer, got);
    CloseHandle(file);
    return bytes;
}

std::vector<std::wstring> FilesIn(const std::wstring& folder, const wchar_t* pattern) {
    std::vector<std::wstring> files;
    WIN32_FIND_DATAW found = {};
    HANDLE search = FindFirstFileW((folder + L"\\" + pattern).c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return files;
    do {
        if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) files.push_back(folder + L"\\" + found.cFileName);
    } while (FindNextFileW(search, &found));
    FindClose(search);
    return files;
}

size_t CountOf(const std::string& text, const std::string& what) {
    size_t count = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size())) ++count;
    return count;
}

struct Ending {
    bool ended = false;
    DWORD exitCode = 0;
    size_t dumps = 0;
    bool dumpIsOne = false;   // the file starts as a minidump does
    std::string log;
    std::string text;         // the report beside the dump
};

// Runs the copy that crashes as `how`, and takes what it left.
Ending RunCrash(const std::wstring& root, const std::string& how) {
    Ending ending;
    const std::wstring folder = root + L"\\" + Wide(how);
    CreateDirectoryW(folder.c_str(), nullptr);
    const std::wstring log = folder + L"\\log.txt";
    SetEnvironmentVariableW(L"ULTRACANVAS_CRASH_DUMP_DIR", folder.c_str());
    SetEnvironmentVariableW(L"ULTRACANVAS_DEBUG_LOG", log.c_str());

    std::wstring command = L"\"" + OwnPath() + L"\" --crash " + Wide(how);
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup,
                        &process))
        return ending;
    ending.ended = WaitForSingleObject(process.hProcess, 120000) == WAIT_OBJECT_0;
    if (!ending.ended) TerminateProcess(process.hProcess, 1);
    GetExitCodeProcess(process.hProcess, &ending.exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    ending.log = ReadFileBytes(log);
    const std::vector<std::wstring> dumps = FilesIn(folder, L"*.dmp");
    ending.dumps = dumps.size();
    if (!dumps.empty()) ending.dumpIsOne = ReadFileBytes(dumps.front()).compare(0, 4, "MDMP") == 0;
    const std::vector<std::wstring> texts = FilesIn(folder, L"CrashReporterTest-*.txt");
    if (!texts.empty()) ending.text = ReadFileBytes(texts.front());
    for (const std::wstring& file : FilesIn(folder, L"*")) DeleteFileW(file.c_str());
    RemoveDirectoryW(folder.c_str());
    return ending;
}

// The other threads a report has to know of, at least: the test's own.
struct OtherThreads {
    int crashed = 0;
    int atWork = 0;
    int waiting = 0;
    int either = 0;   // at work or waiting, as it happens
};

// The number that stands before `what` in `line`; 0 without one.
int NumberBefore(const std::string& line, const std::string& what) {
    const size_t end = line.find(what);
    if (end == std::string::npos) return 0;
    size_t start = end;
    while (start > 0 && line[start - 1] >= '0' && line[start - 1] <= '9') --start;
    return std::atoi(line.substr(start, end - start).c_str());
}

// The report's totals fit the threads it lists, and the test's own threads are
// among them. One of several that crash at once may come a moment late and is
// then still at work, so those two are counted together.
void CheckOtherThreads(const std::string& report, const OtherThreads& own) {
    size_t at = report.find("\nOther threads: ");
    std::string totals;
    if (at != std::string::npos) totals = report.substr(at + 1, report.find('\n', at + 1) - at - 1);
    Check(!totals.empty() || report.find("\nNo other thread was running.") != std::string::npos,
          "it says how many other threads there were");
    const int crashed = NumberBefore(totals, " crashed too");
    const int atWork = NumberBefore(totals, " at work");
    const int waiting = NumberBefore(totals, " waiting");
    Check(crashed == static_cast<int>(CountOf(report, ") crashed in the same moment:")) &&
              atWork == static_cast<int>(CountOf(report, ") meanwhile:")) &&
              waiting == static_cast<int>(CountOf(report, ") meanwhile, waiting:")),
          "and lists that many (" + totals + ")");
    Check((crashed > 0) == (own.crashed > 0) && crashed + atWork >= own.crashed + own.atWork && waiting >= own.waiting &&
              crashed + atWork + waiting >= own.crashed + own.atWork + own.waiting + own.either,
          "the program's own threads among them");
}

void TestCrash(const std::wstring& root, const std::string& how, const std::vector<std::string>& says,
               const OtherThreads& others = {}) {
    std::printf("%s\n", how.c_str());
    const Ending ending = RunCrash(root, how);
    int before = g_failures;
    Check(ending.ended, "the program ended");
    Check(ending.exitCode != 0 && ending.exitCode != static_cast<DWORD>(kStillRunning), "it ended by the crash");
    // Wine asks the filter twice about one fault.
    const bool twiceIsFine = UnderWine() && (how == "fault" || how == "threads" || how == "together");
    Check(ending.dumps == 1 || (twiceIsFine && ending.dumps == 2), "one dump (" + std::to_string(ending.dumps) + ")");
    Check(ending.dumpIsOne, "the dump is a minidump");
    const size_t reports = CountOf(ending.log, "CrashReporterTest crashed: ");
    Check(reports == 1 || (twiceIsFine && reports == 2), "one report (" + std::to_string(reports) + ")");
    for (const std::string& text : says) {
        Check(ending.log.find(text) != std::string::npos, "it says \"" + text + "\"");
        Check(ending.text.find(text) != std::string::npos, "and so does the text beside the dump");
    }
    CheckOtherThreads(ending.text, others);
    Check(ending.log.find("Memory: ") != std::string::npos, "it says how much memory was in use");
    Check(ending.log.find("Crash dump: ") != std::string::npos, "it names the dump");
    if (g_failures != before)
        std::printf("  exit code 0x%08lX, the log:\n%s\n", static_cast<unsigned long>(ending.exitCode), ending.log.c_str());
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--crash") == 0) return CrashAs(argv[2]);

    // Nobody is there to answer a box, Windows' own included; the copies
    // inherit both.
    SetEnvironmentVariableW(L"ULTRACANVAS_NO_ERROR_DIALOG", L"1");
    SetEnvironmentVariableW(L"ULTRACANVAS_NO_CRASH_DUMP", nullptr);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

    wchar_t temp[MAX_PATH + 1] = L"";
    GetTempPathW(MAX_PATH, temp);
    const std::wstring root = std::wstring(temp) + L"uc-crash-test-" + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(root.c_str(), nullptr);

    const std::string onInterface = "Crashed on the interface's thread (";
    const std::string onWorker = "Crashed on a background thread (";
    TestCrash(root, "fault", {"ACCESS_VIOLATION", onInterface});
    TestCrash(root, "abort", {"the program ended itself (abort)", onInterface});
    TestCrash(root, "noexcept", {"nothing could catch: the picture could not be read"});
    TestCrash(root, "worker", {"nothing could catch: thrown on a worker", onWorker});
    TestCrash(root, "running-thread", {"a std::thread is destroyed"});
    TestCrash(root, "installed-twice", {"nothing could catch: the picture could not be read"});
    TestCrash(root, "threads",
              {onWorker, "The interface's thread (", ") meanwhile, waiting:", "\"busy worker\") meanwhile:"},
              {.atWork = 1, .waiting = 2});
    TestCrash(root, "together", {onWorker, ") crashed in the same moment:"}, {.crashed = 3, .waiting = 1});
    if (UnderWine()) {
        std::printf("heap, stack, busy\n  left out: Wine has none of these ends\n");
    } else {
        TestCrash(root, "busy", {"ACCESS_VIOLATION"}, {.either = 4});   // or in line for the heap
        TestCrash(root, "heap", {"HEAP_CORRUPTION"});
        TestCrash(root, "stack", {"STACK_OVERFLOW", onInterface});
    }
    RemoveDirectoryW(root.c_str());

    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

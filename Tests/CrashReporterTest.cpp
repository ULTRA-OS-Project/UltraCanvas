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
// Windows only: the reporter exists nowhere else. Under Wine, which neither
// ends a program for a corrupted heap nor hands it a stack overflow, those two
// are named as left out.
// Version: 1.1.0 - the dump names the thread that crashed
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasWindowsDiagnostics.h"

#include <windows.h>
#include <dbghelp.h>   // the minidump types only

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

int CrashAs(const std::string& how) {
    UltraCanvas::InstallWindowsCrashReporter("CrashReporterTest");
    if (how == "fault") {
        volatile int* volatile nowhere = nullptr;   // a store no optimiser drops
        *nowhere = 1;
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

// The thread a minidump says the exception came from; 0 = it names none.
DWORD ThreadInDump(const std::string& dump) {
    MINIDUMP_HEADER header = {};
    if (dump.size() < sizeof(header)) return 0;
    std::memcpy(&header, dump.data(), sizeof(header));
    for (ULONG32 i = 0; i < header.NumberOfStreams; ++i) {
        MINIDUMP_DIRECTORY entry = {};
        const size_t at = header.StreamDirectoryRva + i * sizeof(entry);
        if (at + sizeof(entry) > dump.size()) return 0;
        std::memcpy(&entry, dump.data() + at, sizeof(entry));
        MINIDUMP_EXCEPTION_STREAM exception = {};
        if (entry.StreamType != ExceptionStream) continue;
        if (entry.Location.Rva + sizeof(exception) > dump.size()) return 0;
        std::memcpy(&exception, dump.data() + entry.Location.Rva, sizeof(exception));
        return exception.ThreadId;
    }
    return 0;
}

struct Ending {
    bool ended = false;
    DWORD exitCode = 0;
    size_t dumps = 0;
    bool dumpIsOne = false;   // the file starts as a minidump does
    DWORD dumpThread = 0;     // the thread it says crashed
    DWORD mainThread = 0;     // the program's first
    std::string log;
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
    ending.mainThread = process.dwThreadId;

    ending.log = ReadFileBytes(log);
    const std::vector<std::wstring> dumps = FilesIn(folder, L"*.dmp");
    ending.dumps = dumps.size();
    if (!dumps.empty()) {
        const std::string dump = ReadFileBytes(dumps.front());
        ending.dumpIsOne = dump.compare(0, 4, "MDMP") == 0;
        ending.dumpThread = ThreadInDump(dump);
    }
    for (const std::wstring& file : FilesIn(folder, L"*")) DeleteFileW(file.c_str());
    RemoveDirectoryW(folder.c_str());
    return ending;
}

void TestCrash(const std::wstring& root, const std::string& how, const std::string& says) {
    std::printf("%s\n", how.c_str());
    const Ending ending = RunCrash(root, how);
    int before = g_failures;
    Check(ending.ended, "the program ended");
    Check(ending.exitCode != 0 && ending.exitCode != static_cast<DWORD>(kStillRunning), "it ended by the crash");
    // Wine asks the filter twice about one fault.
    const bool twiceIsFine = UnderWine() && how == "fault";
    Check(ending.dumps == 1 || (twiceIsFine && ending.dumps == 2), "one dump (" + std::to_string(ending.dumps) + ")");
    Check(ending.dumpIsOne, "the dump is a minidump");
    // A thread of the reporter's writes the dump; it must not name itself.
    Check(ending.dumpThread != 0 && (ending.dumpThread == ending.mainThread) == (how != "worker"),
          how == "worker" ? "the dump names the worker as the thread that crashed"
                          : "the dump names the main thread as the one that crashed");
    const size_t reports = CountOf(ending.log, "CrashReporterTest crashed: ");
    Check(reports == 1 || (twiceIsFine && reports == 2), "one report (" + std::to_string(reports) + ")");
    Check(ending.log.find(says) != std::string::npos, "it says \"" + says + "\"");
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

    TestCrash(root, "fault", "ACCESS_VIOLATION");
    TestCrash(root, "abort", "the program ended itself (abort)");
    TestCrash(root, "noexcept", "nothing could catch: the picture could not be read");
    TestCrash(root, "worker", "nothing could catch: thrown on a worker");
    TestCrash(root, "running-thread", "a std::thread is destroyed");
    TestCrash(root, "installed-twice", "nothing could catch: the picture could not be read");
    if (UnderWine()) {
        std::printf("heap, stack\n  left out: Wine has neither end\n");
    } else {
        TestCrash(root, "heap", "HEAP_CORRUPTION");
        TestCrash(root, "stack", "STACK_OVERFLOW");
    }
    RemoveDirectoryW(root.c_str());

    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

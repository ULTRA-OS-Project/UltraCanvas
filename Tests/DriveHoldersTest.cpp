// Tests/DriveHoldersTest.cpp
// UltraCanvasRemovableDrives' steps after a refused removal, against a folder
// standing in for a drive's mount point:
//   - ListDriveHolders finds this process holding a file there, and a child
//     whose current folder is there (a forked one on Linux and macOS,
//     ping.exe on Windows), by name and pid, closable; this process is not;
//   - a folder nobody holds has no holders, and no mount point none at all;
//   - CloseHolder asks the child to quit and it goes (Windows: a program
//     with no window is not asked - it is ended); this process is never
//     closed;
//   - the elevated helper's report survives the trip between the two
//     processes, and its task lists the child and leaves the helper out
//     (run here in this process on Linux and macOS; on Windows by a second
//     copy of this test, started as the helper without elevation);
//   - Windows: elevated, the services holding files under the Windows
//     folder (the event log's) are found and marked as services nobody
//     closes; a copy of this test started as a plain user sees none of
//     them, would see more as administrator, and - when
//     UC_TEST_LOOK_AS_ADMINISTRATOR=1, since anywhere but a CI runner it
//     puts up the consent prompt - looks as administrator for real;
//   - CanForceRemove / CloseFileManagerWindows / AdministratorWouldSeeMore
//     answer what the platform can.
// No drive is removed and none is needed: SafelyRemove and ForceRemove act on
// real hardware only.
//
// On a platform without a backend ListDriveHolders reports why and the
// detection checks are skipped.
// Version: 1.1.0 - canClose and services; the elevated helper's report and
//                  task; Windows: a child holding the folder, services seen
//                  elevated, a plain user's copy, looking as administrator
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "UltraCanvasRemovableDrives.h"
#include "UltraCanvasRemovableDrivesBackend.h"
#include "UltraCanvasElevatedFileOperations.h"
#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  include <winsafer.h>   // a plain user's token for the copy of this test
#else
#  include <csignal>
#  include <sys/wait.h>
#  include <unistd.h>
#endif

namespace fs = std::filesystem;
using namespace UltraCanvas;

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
} while (0)

static const DriveHolder* FindPid(const std::vector<DriveHolder>& holders, int64_t pid) {
    for (const DriveHolder& h : holders)
        if (h.pid == pid) return &h;
    return nullptr;
}

static size_t CountServices(const std::vector<DriveHolder>& holders) {
    size_t n = 0;
    for (const DriveHolder& h : holders)
        if (h.isService) ++n;
    return n;
}

static bool NoServiceClosable(const std::vector<DriveHolder>& holders) {
    for (const DriveHolder& h : holders)
        if (h.isService && h.canClose) return false;
    return true;
}

static std::string ReadAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// ===== THE ELEVATED HELPER'S REPORT =====
static void TestReport() {
    std::printf("The elevated helper's report\n");
    DriveHolder word;
    word.pid = 4312;
    word.name = "Microsoft\tWord";
    word.program = "C:\\Program Files\\Microsoft Office\\WINWORD.EXE";
    word.files = {"E:\\Reports\\Q4.docx", "E:\\odd\nname"};
    word.workingFolder = true;
    DriveHolder service;
    service.pid = 881;
    service.name = "svchost";
    service.isService = true;
    service.runsFromDrive = true;
    service.canClose = true;        // the caller's to decide: not carried
    service.isThisProcess = true;   // likewise
    const std::string report = RemovableDrivesBackend::FormatHoldersReport({word, service}, "looked in part");
    std::string error;
    const std::vector<DriveHolder> back = RemovableDrivesBackend::ParseHoldersReport(
            report + "H\tnot-a-pid\t\tx\ty\nF\tbelongs to nobody\nX\tunknown line\n", error);
    CHECK(back.size() == 2, "two holders come back; a malformed one and its files are left out");
    if (back.size() == 2) {
        CHECK(back[0].pid == 4312 && back[0].name == "Microsoft Word" && back[0].program == word.program,
              "pid, name (its tab a space) and program");
        CHECK(back[0].files.size() == 2 && back[0].files[0] == "E:\\Reports\\Q4.docx" &&
                      back[0].files[1] == "E:\\odd name",
              "its files, a line break a space");
        CHECK(back[0].workingFolder && !back[0].runsFromDrive && !back[0].isService && !back[0].isSystemShell,
              "its marks");
        CHECK(back[1].isService && back[1].runsFromDrive && back[1].files.empty(), "the second one's marks");
        CHECK(!back[1].canClose && !back[1].isThisProcess, "what the caller decides is not carried over");
    }
    CHECK(error == "looked in part", "the scan's error comes back");
    std::string none;
    CHECK(RemovableDrivesBackend::ParseHoldersReport("", none).empty() && none.empty(),
          "an empty report: no holders, no error");
}

#ifdef _WIN32
// ===== WINDOWS =====
namespace {
    std::wstring Wide(const std::string& utf8) {
        if (utf8.empty()) return {};
        const int n = ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
        std::wstring out(static_cast<size_t>(n > 0 ? n : 0), L'\0');
        if (n > 0) ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
        return out;
    }

    std::wstring OwnExecutable() {
        std::wstring path(MAX_PATH, L'\0');
        for (;;) {
            const DWORD n = ::GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
            if (n == 0) return {};
            if (n < path.size()) {
                path.resize(n);
                return path;
            }
            path.resize(path.size() * 2);
        }
    }

    std::string WindowsFolder() {
        wchar_t folder[MAX_PATH] = {};
        ::GetWindowsDirectoryW(folder, MAX_PATH);
        return PathToUtf8(fs::path(folder));   // path-string-ok: wide
    }

    DWORD OwnSession() {
        DWORD session = 0;
        ::ProcessIdToSessionId(::GetCurrentProcessId(), &session);
        return session;
    }

    // Where the plain user's copy writes what it checked; the parent prints it.
    fs::path PlainUserLog() {
        return fs::temp_directory_path() / "uc-drive-holders-plain-user.log";
    }

    // The checks a plain user's copy makes, written to PlainUserLog().
    int RunAsPlainUser() {
        if (!::_wfreopen(PlainUserLog().wstring().c_str(), L"w", stdout)) return 3;
        const bool elevated = ElevatedFileOperations::ProcessIsElevated();
        CHECK(!elevated, "the copy runs as a plain user");
        if (!elevated) {
            CHECK(UltraCanvasRemovableDrives::AdministratorWouldSeeMore(), "... and would see more as administrator");
            const std::string windows = WindowsFolder();
            const std::vector<DriveHolder> seen = UltraCanvasRemovableDrives::ListDriveHolders({windows});
            std::printf("  INFO  %lu holders under %s, %lu of them services\n", static_cast<unsigned long>(seen.size()), windows.c_str(),
                        static_cast<unsigned long>(CountServices(seen)));
            if (OwnSession() != 0) CHECK(CountServices(seen) == 0, "... it looks into no service");
            CHECK(UltraCanvasRemovableDrives::CanLookAsAdministrator(),
                  "... and can look as administrator (the helper is wired)");
            if (std::getenv("UC_TEST_LOOK_AS_ADMINISTRATOR")) {
                std::vector<DriveHolder> asAdministrator;
                bool declined = false;
                std::string error;
                const bool listed = UltraCanvasRemovableDrives::ListDriveHoldersAsAdministrator(
                        {windows}, asAdministrator, &declined, &error);
                if (listed) {
                    CHECK(true, "an elevated copy looked and handed its list back");
                    std::printf("  INFO  as administrator: %lu holders, %lu of them services\n",
                                static_cast<unsigned long>(asAdministrator.size()),
                                static_cast<unsigned long>(CountServices(asAdministrator)));
                    CHECK(NoServiceClosable(asAdministrator), "... a service on it is never closable");
                } else {
                    std::printf("  SKIP  looking as administrator: %s\n",
                                declined ? "the consent prompt was declined" : error.c_str());
                }
            } else {
                std::printf("  SKIP  looking as administrator (UC_TEST_LOOK_AS_ADMINISTRATOR=1 to try: it "
                            "puts up the consent prompt)\n");
            }
        }
        std::printf("── plain user: %d checks, %d failed ──\n", checks, failures);
        std::fflush(stdout);
        return failures == 0 ? 0 : 1;
    }

    // This test again, as a plain user: a SAFER "normal user" token (the
    // Administrators group for denying only, the privileges gone) at medium
    // integrity, what Explorer starts a program with. -1 with `why` when it
    // could not be started.
    int StartPlainUserCopy(std::string& why) {
        SAFER_LEVEL_HANDLE level = nullptr;
        if (!::SaferCreateLevel(SAFER_SCOPEID_USER, SAFER_LEVELID_NORMALUSER, SAFER_LEVEL_OPEN, &level, nullptr)) {
            why = "SaferCreateLevel failed (" + std::to_string(::GetLastError()) + ")";
            return -1;
        }
        HANDLE token = nullptr;
        const BOOL computed = ::SaferComputeTokenFromLevel(level, nullptr, &token, 0, nullptr);
        ::SaferCloseLevel(level);
        if (!computed) {
            why = "SaferComputeTokenFromLevel failed (" + std::to_string(::GetLastError()) + ")";
            return -1;
        }
        SID_IDENTIFIER_AUTHORITY mandatory = SECURITY_MANDATORY_LABEL_AUTHORITY;
        PSID medium = nullptr;
        if (::AllocateAndInitializeSid(&mandatory, 1, SECURITY_MANDATORY_MEDIUM_RID, 0, 0, 0, 0, 0, 0, 0, &medium)) {
            TOKEN_MANDATORY_LABEL label{};
            label.Label.Attributes = SE_GROUP_INTEGRITY;
            label.Label.Sid = medium;
            ::SetTokenInformation(token, TokenIntegrityLevel, &label, sizeof(label) + ::GetLengthSid(medium));
            ::FreeSid(medium);
        }
        const std::wstring exe = OwnExecutable();
        std::wstring commandLine = L"\"" + exe + L"\" --plain-user";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        BOOL started = ::CreateProcessAsUserW(token, exe.c_str(), commandLine.data(), nullptr, nullptr, FALSE,
                                              CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
        if (!started)
            started = ::CreateProcessWithTokenW(token, 0, exe.c_str(), commandLine.data(), CREATE_NO_WINDOW, nullptr,
                                                nullptr, &startup, &process);
        const DWORD startError = ::GetLastError();
        ::CloseHandle(token);
        if (!started) {
            why = "the copy could not be started (" + std::to_string(startError) + ")";
            return -1;
        }
        // Three minutes: three scans of every program's open files, and a
        // consent prompt nobody answers would hang it.
        int result = -1;
        if (::WaitForSingleObject(process.hProcess, 180000) == WAIT_OBJECT_0) {
            DWORD code = 1;
            ::GetExitCodeProcess(process.hProcess, &code);
            result = static_cast<int>(code);
        } else {
            ::TerminateProcess(process.hProcess, 1);
            why = "the copy did not finish in three minutes - a consent prompt nobody answers?";
        }
        ::CloseHandle(process.hThread);
        ::CloseHandle(process.hProcess);
        return result;
    }

    // ping.exe with `folder` as its current folder, for a minute: a program
    // holding the drive that has no window to close.
    bool StartChild(const fs::path& folder, PROCESS_INFORMATION& process) {
        std::wstring commandLine = L"ping.exe -n 60 127.0.0.1";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        return ::CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                                folder.wstring().c_str(), &startup, &process) != FALSE;
    }

    // This test again, as the elevated helper is started but without the
    // elevation: <exe> --uc-elevated-drive-holders <report> <mount point>.
    int RunHelperCopy(const fs::path& report, const fs::path& mountPoint) {
        const std::wstring exe = OwnExecutable();
        std::wstring commandLine =
                L"\"" + exe + L"\" " + Wide(RemovableDrivesBackend::kHoldersHelperFlag) + L" " +
                Wide(ElevatedFileOperations::QuoteCommandLineArgument(PathToUtf8(report))) + L" " +
                Wide(ElevatedFileOperations::QuoteCommandLineArgument(PathToUtf8(mountPoint)));
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!::CreateProcessW(exe.c_str(), commandLine.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                              nullptr, &startup, &process))
            return -1;
        DWORD code = 1;
        if (::WaitForSingleObject(process.hProcess, 120000) == WAIT_OBJECT_0)
            ::GetExitCodeProcess(process.hProcess, &code);
        else
            ::TerminateProcess(process.hProcess, 1);
        ::CloseHandle(process.hThread);
        ::CloseHandle(process.hProcess);
        return static_cast<int>(code);
    }
} // namespace
#endif

int main(int argc, char** argv) {
    // Started as the elevated helper - by ListDriveHoldersAsAdministrator,
    // or by this test below? Then that is all this run does.
    int helperExit = 0;
    if (ElevatedFileOperations::RunHelperIfRequested(argc, argv, helperExit)) return helperExit;
#ifdef _WIN32
    if (argc >= 2 && std::string(argv[1]) == "--plain-user") return RunAsPlainUser();
#endif

    std::printf("── UltraCanvasRemovableDrives: holders (backend: %s) ──\n",
                UltraCanvasRemovableDrives::GetBackendName().c_str());
    TestReport();

    // The "drive": a folder of its own, spelled as the system spells it
    // (the long name on Windows, /private/var on macOS) - the form open
    // files are reported in.
    std::error_code ec;
    const fs::path base = fs::temp_directory_path() / "uc-drive-holders-test";
    fs::remove_all(base, ec);
    fs::create_directories(base / "drive" / "folder", ec);
    fs::create_directories(base / "elsewhere", ec);
    const fs::path drive = fs::canonical(base / "drive", ec);
    const fs::path elsewhere = fs::canonical(base / "elsewhere", ec);
    const fs::path held = drive / "held.txt";
    std::ofstream(held) << "held open while the holders are listed";
    const std::string driveS = PathToUtf8(drive);
    const std::string elsewhereS = PathToUtf8(elsewhere);

    // ===== NOTHING TO LOOK AT =====
    std::printf("Holders\n");
    CHECK(UltraCanvasRemovableDrives::ListDriveHolders({}).empty(), "no mount point: no holders");

    // ===== THIS PROCESS HOLDS A FILE ON IT =====
    std::ifstream open(held);
    std::string error;
    std::vector<DriveHolder> holders = UltraCanvasRemovableDrives::ListDriveHolders({driveS + "/"}, &error);
    const bool native = error.empty();
    if (!native) {
        std::printf("  SKIP  no holder lookup here: %s\n", error.c_str());
    } else {
        const DriveHolder* self = nullptr;
        for (const DriveHolder& h : holders)
            if (h.isThisProcess) self = &h;
        CHECK(self != nullptr, "this process is listed as a holder (a trailing separator on the mount point)");
        if (self) {
            bool fileNamed = false;
            for (const std::string& f : self->files)
                if (PathFromUtf8(f) == held) fileNamed = true;
            CHECK(fileNamed, "its open file is named");
            CHECK(!self->name.empty(), "it has a name");
            CHECK(self->Title().find(std::to_string(self->pid)) != std::string::npos, "its title carries the pid");
            CHECK(!self->canClose && !self->isService, "it is not closable from here, nor a service");
        }
        CHECK(holders.empty() || holders.back().isThisProcess, "this process is listed last");
        CHECK(UltraCanvasRemovableDrives::ListDriveHolders({elsewhereS}).empty(),
              "a folder nobody holds has no holders");
    }

    // ===== CLOSING =====
    {
        std::string why;
        CHECK(!UltraCanvasRemovableDrives::CloseHolder(0, false, &why) && !why.empty(), "no pid: refused");
    }

#ifndef _WIN32
    if (native) {
        // A child whose current folder is on the "drive", as a terminal left
        // there would be.
        const pid_t child = ::fork();
        if (child == 0) {
            if (::chdir((drive / "folder").c_str()) != 0) ::_exit(2);
            for (;;) ::pause();
        }
        const DriveHolder* found = nullptr;
        for (int i = 0; i < 50 && !found; ++i) {
            holders = UltraCanvasRemovableDrives::ListDriveHolders({driveS});
            found = FindPid(holders, child);
            if (!found) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(found != nullptr, "a child whose current folder is on the drive is a holder");
        if (found) {
            CHECK(found->workingFolder, "... marked as holding it by its current folder");
            CHECK(!found->isThisProcess, "... and not as this process");
            CHECK(found->canClose && !found->isService, "... closable, and not a service");
        }

        // The elevated helper's task, run here as a copy started with the
        // flag would run it - this process still holding its file.
        std::printf("The elevated helper's task\n");
        const fs::path report = base / "report.txt";
        const std::string reportS = PathToUtf8(report);
        const char* helperArgs[] = {"DriveHoldersTest", RemovableDrivesBackend::kHoldersHelperFlag, reportS.c_str(),
                                    driveS.c_str()};
        int exitCode = -1;
        CHECK(ElevatedFileOperations::RunHelperIfRequested(4, const_cast<char**>(helperArgs), exitCode) &&
                      exitCode == ElevatedFileOperations::kHelperExitOk,
              "the drive-holders flag makes this the helper, and it exits 0");
        std::string reportError;
        const std::vector<DriveHolder> reported =
                RemovableDrivesBackend::ParseHoldersReport(ReadAll(report), reportError);
        CHECK(FindPid(reported, child) != nullptr, "its report names the child");
        CHECK(FindPid(reported, ::getpid()) == nullptr, "... and leaves the helper itself out");
        const char* bare[] = {"DriveHoldersTest", RemovableDrivesBackend::kHoldersHelperFlag};
        CHECK(ElevatedFileOperations::RunHelperIfRequested(2, const_cast<char**>(bare), exitCode) &&
                      exitCode == ElevatedFileOperations::kHelperExitBadArguments,
              "without a report file: the helper, refusing its arguments");

        std::printf("Closing\n");
        std::string why;
        CHECK(UltraCanvasRemovableDrives::CloseHolder(child, false, &why, 5000), "CloseHolder asks it to quit and it goes");
        int status = 0;
        ::waitpid(child, &status, 0);
        CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM, "... by SIGTERM, as a quit asked for");
        holders = UltraCanvasRemovableDrives::ListDriveHolders({driveS});
        CHECK(FindPid(holders, child) == nullptr, "gone, it no longer holds the drive");

        why.clear();
        CHECK(!UltraCanvasRemovableDrives::CloseHolder(::getpid(), true, &why) && !why.empty(),
              "this process is never closed");
    }
#else
    if (native) {
        PROCESS_INFORMATION child{};
        if (!StartChild(drive / "folder", child)) {
            ++failures;
            std::printf("  FAIL  ping.exe could not be started (%lu)\n", static_cast<unsigned long>(::GetLastError()));
        } else {
            const int64_t pid = static_cast<int64_t>(child.dwProcessId);
            const DriveHolder* found = nullptr;
            for (int i = 0; i < 20 && !found; ++i) {
                holders = UltraCanvasRemovableDrives::ListDriveHolders({driveS});
                found = FindPid(holders, pid);
                if (!found) std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
            CHECK(found != nullptr, "a child whose current folder is on the drive is a holder");
            if (found) {
                bool folderNamed = false;
                for (const std::string& f : found->files)
                    if (PathFromUtf8(f) == drive / "folder") folderNamed = true;
                CHECK(folderNamed, "... its current folder named");
                CHECK(!found->isThisProcess && !found->isService, "... not this process, not a service");
                CHECK(found->canClose, "... and closable from here");
            }

            std::printf("The elevated helper's task, in a second copy of this test\n");
            const fs::path report = base / "report.txt";
            CHECK(RunHelperCopy(report, drive) == ElevatedFileOperations::kHelperExitOk,
                  "a copy started with the drive-holders flag is the helper, and exits 0");
            std::string reportError;
            const std::vector<DriveHolder> reported =
                    RemovableDrivesBackend::ParseHoldersReport(ReadAll(report), reportError);
            CHECK(FindPid(reported, pid) != nullptr, "its report names the child");
            CHECK(FindPid(reported, static_cast<int64_t>(::GetCurrentProcessId())) != nullptr,
                  "... and this process, which still holds its file");

            std::printf("Closing\n");
            std::string why;
            CHECK(!UltraCanvasRemovableDrives::CloseHolder(pid, false, &why, 2000) && !why.empty(),
                  "a program with no window is not asked to quit: it says to end it");
            CHECK(UltraCanvasRemovableDrives::CloseHolder(pid, true, &why, 5000), "ended, it goes");
            CHECK(::WaitForSingleObject(child.hProcess, 5000) == WAIT_OBJECT_0, "... the process is gone");
            holders = UltraCanvasRemovableDrives::ListDriveHolders({driveS});
            CHECK(FindPid(holders, pid) == nullptr, "... and no longer holds the drive");
            ::CloseHandle(child.hThread);
            ::CloseHandle(child.hProcess);
        }
        std::string why;
        CHECK(!UltraCanvasRemovableDrives::CloseHolder(static_cast<int64_t>(::GetCurrentProcessId()), true, &why) &&
                      !why.empty(),
              "this process is never closed");

        // ===== ADMINISTRATOR =====
        std::printf("Administrator\n");
        const bool elevated = ElevatedFileOperations::ProcessIsElevated();
        const DWORD session = OwnSession();
        std::printf("  INFO  this test runs %s, in session %lu\n", elevated ? "elevated" : "not elevated",
                    static_cast<unsigned long>(session));
        CHECK(UltraCanvasRemovableDrives::AdministratorWouldSeeMore() == !elevated,
              "an elevated program would see more exactly when this one is not elevated");
        CHECK(!elevated || !UltraCanvasRemovableDrives::CanLookAsAdministrator(),
              "elevated, looking as administrator is not offered");
        const std::string windows = WindowsFolder();
        const std::vector<DriveHolder> system = UltraCanvasRemovableDrives::ListDriveHolders({windows});
        std::printf("  INFO  %lu holders under %s, %lu of them services\n", static_cast<unsigned long>(system.size()), windows.c_str(),
                    static_cast<unsigned long>(CountServices(system)));
        if (session == 0) {
            std::printf("  SKIP  services: this test runs in the services' session\n");
        } else if (elevated) {
            CHECK(CountServices(system) > 0, "elevated: services holding files under the Windows folder are found");
            CHECK(NoServiceClosable(system), "... and never closable");
        } else {
            CHECK(CountServices(system) == 0, "not elevated: no service is looked into");
        }
        if (elevated) {
            // What a person signed in without administrator rights gets.
            std::string why;
            const int code = StartPlainUserCopy(why);
            const std::string log = ReadAll(PlainUserLog());
            if (!log.empty()) std::printf("%s", log.c_str());
            if (code == -1)
                std::printf("  SKIP  a plain user's copy: %s\n", why.c_str());
            else
                CHECK(code == 0, "a plain user's copy of this test passes its checks");
            fs::remove(PlainUserLog(), ec);
        }
    }
#endif
    open.close();

    // ===== WHAT THE PLATFORM CAN DO =====
    std::printf("The platform\n");
#if defined(_WIN32) || defined(__APPLE__)
    CHECK(UltraCanvasRemovableDrives::CanForceRemove() || !native, "Force remove is offered");
#else
    CHECK(!UltraCanvasRemovableDrives::CanForceRemove(), "no Force remove: a lazy unmount loses data");
    {
        std::string why;
        CHECK(!UltraCanvasRemovableDrives::ForceRemove("/org/freedesktop/UDisks2/drives/none", &why) && !why.empty(),
              "ForceRemove refuses with a reason");
    }
#endif
    CHECK(UltraCanvasRemovableDrives::CloseFileManagerWindows({elsewhereS}) == 0,
          "no file manager window shows a fresh folder");
#ifndef _WIN32
    // Only Windows asks to be started as administrator to see every holder.
    CHECK(!UltraCanvasRemovableDrives::AdministratorWouldSeeMore(), "no \"start as administrator\" outside Windows");
    CHECK(!UltraCanvasRemovableDrives::CanLookAsAdministrator(), "... nor offers to look as administrator");
    {
        std::vector<DriveHolder> asAdministrator;
        bool declined = true;
        std::string why;
        CHECK(!UltraCanvasRemovableDrives::ListDriveHoldersAsAdministrator({driveS}, asAdministrator, &declined,
                                                                           &why) &&
                      !declined && !why.empty() && asAdministrator.empty(),
              "... and asked to, says why not");
    }
#endif

    fs::remove_all(base, ec);
    std::printf("── %d checks, %d failed ──\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

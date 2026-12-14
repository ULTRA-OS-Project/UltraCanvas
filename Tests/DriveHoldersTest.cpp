// Tests/DriveHoldersTest.cpp
// UltraCanvasRemovableDrives' steps after a refused removal, against a folder
// standing in for a drive's mount point:
//   - ListDriveHolders finds this process holding a file there, and (POSIX)
//     a child whose current folder is there, by name and pid;
//   - a folder nobody holds has no holders, and no mount point none at all;
//   - CloseHolder asks the child to quit and it goes; this process is never
//     closed;
//   - CanForceRemove / CloseFileManagerWindows answer what the platform can.
// No drive is removed and none is needed: SafelyRemove and ForceRemove act on
// real hardware only.
//
// On a platform without a backend ListDriveHolders reports why and the
// detection checks are skipped.
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "UltraCanvasRemovableDrives.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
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

int main() {
    std::printf("── UltraCanvasRemovableDrives: holders (backend: %s) ──\n",
                UltraCanvasRemovableDrives::GetBackendName().c_str());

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

    // ===== NOTHING TO LOOK AT =====
    CHECK(UltraCanvasRemovableDrives::ListDriveHolders({}).empty(), "no mount point: no holders");

    // ===== THIS PROCESS HOLDS A FILE ON IT =====
    std::ifstream open(held);
    std::string error;
    std::vector<DriveHolder> holders =
            UltraCanvasRemovableDrives::ListDriveHolders({drive.string() + "/"}, &error);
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
                if (fs::path(f) == held) fileNamed = true;
            CHECK(fileNamed, "its open file is named");
            CHECK(!self->name.empty(), "it has a name");
            CHECK(self->Title().find(std::to_string(self->pid)) != std::string::npos, "its title carries the pid");
        }
        CHECK(holders.empty() || holders.back().isThisProcess, "this process is listed last");
        CHECK(UltraCanvasRemovableDrives::ListDriveHolders({elsewhere.string()}).empty(),
              "a folder nobody holds has no holders");
    }
    open.close();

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
            holders = UltraCanvasRemovableDrives::ListDriveHolders({drive.string()});
            found = FindPid(holders, child);
            if (!found) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        CHECK(found != nullptr, "a child whose current folder is on the drive is a holder");
        if (found) {
            CHECK(found->workingFolder, "... marked as holding it by its current folder");
            CHECK(!found->isThisProcess, "... and not as this process");
        }
        std::string why;
        CHECK(UltraCanvasRemovableDrives::CloseHolder(child, false, &why, 5000), "CloseHolder asks it to quit and it goes");
        int status = 0;
        ::waitpid(child, &status, 0);
        CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM, "... by SIGTERM, as a quit asked for");
        holders = UltraCanvasRemovableDrives::ListDriveHolders({drive.string()});
        CHECK(FindPid(holders, child) == nullptr, "gone, it no longer holds the drive");

        why.clear();
        CHECK(!UltraCanvasRemovableDrives::CloseHolder(::getpid(), true, &why) && !why.empty(),
              "this process is never closed");
    }
#endif

    // ===== WHAT THE PLATFORM CAN DO =====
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
    CHECK(UltraCanvasRemovableDrives::CloseFileManagerWindows({elsewhere.string()}) == 0,
          "no file manager window shows a fresh folder");
#ifndef _WIN32
    // Only Windows asks to be started as administrator to see every holder.
    CHECK(!UltraCanvasRemovableDrives::AdministratorWouldSeeMore(), "no \"start as administrator\" outside Windows");
#endif

    fs::remove_all(base, ec);
    std::printf("── %d checks, %d failed ──\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

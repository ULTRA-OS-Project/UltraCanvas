// include/UltraCanvasRemovableDrivesBackend.h
// Internal contract between UltraCanvasRemovableDrives and its per-platform
// backend. Applications include UltraCanvasRemovableDrives.h instead. The
// core sorts what List returns and fills a missing reason.
// Version: 1.1.0 - ListHolders, AdministratorWouldSeeMore, CloseHolder, CloseFileManagerWindows,
//                  CanForceRemove, ForceRemove; CanCloseHolder, CanCloseHolderAsAdministrator;
//                  the elevated helper's reports (holders, programs not closed)
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASREMOVABLEDRIVESBACKEND_H
#define ULTRACANVASREMOVABLEDRIVESBACKEND_H

#include "UltraCanvasRemovableDrives.h"

// A platform has a native backend when one of the OS/<Platform> files is
// compiled into the build; everything else links the fallback in the core.
#if defined(__APPLE__)
    #include <TargetConditionals.h>
#endif
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(_WIN32) || (defined(__APPLE__) && TARGET_OS_OSX)
    #define ULTRACANVAS_REMOVABLEDRIVES_NATIVE 1
#endif

#include <cctype>
#include <cstddef>

namespace UltraCanvas {
namespace RemovableDrivesBackend {

    // Whether `path` is `mountPoint` or below it (a mount point as ListHolders
    // receives it). `ignoreCase` for Windows' drive letters and folders.
    inline bool PathIsOnMount(const std::string& path, const std::string& mountPoint, bool ignoreCase) {
        if (mountPoint.empty() || path.size() < mountPoint.size()) return false;
        if (mountPoint == "/") return !path.empty() && path[0] == '/';
        for (size_t i = 0; i < mountPoint.size(); ++i) {
            const unsigned char a = static_cast<unsigned char>(path[i]);
            const unsigned char b = static_cast<unsigned char>(mountPoint[i]);
            if (ignoreCase ? std::tolower(a) != std::tolower(b) : a != b) return false;
        }
        return path.size() == mountPoint.size() || path[mountPoint.size()] == '/' ||
               path[mountPoint.size()] == '\\';
    }

    std::string BackendName();
    std::vector<RemovableDrive> List(std::string& error);
    bool SafelyRemove(const std::string& id, std::string& error);
    // `mountPoints` without a trailing separator ("E:", "/media/bob/STICK"); "/" stays "/".
    std::vector<DriveHolder> ListHolders(const std::vector<std::string>& mountPoints,
                                         std::string& error);
    bool AdministratorWouldSeeMore();
    // Whether this process may close `pid` (not this process): it may signal
    // it, or open it to end it, and it runs in this desktop session.
    bool CanCloseHolder(int64_t pid);
    // Whether an elevated copy of this process could close `pid` where this
    // one may not: it runs in this desktop session and Windows can run
    // without it. False where there is no elevated helper (all but Windows).
    bool CanCloseHolderAsAdministrator(int64_t pid);
    bool CloseHolder(int64_t pid, bool force, int waitMs, std::string& error);
    int CloseFileManagerWindows(const std::vector<std::string>& mountPoints);
    bool CanForceRemove();
    bool ForceRemove(const std::string& id, std::string& error);

    // ===== THE ELEVATED HELPER (core, every platform) =====
    // ListDriveHoldersAsAdministrator starts
    //   <exe> --uc-elevated-drive-holders <report file> <mount point>...
    // and the copy writes the list into the report: "H\t<pid>\t<marks>\t<name>\t<program>"
    // per holder (marks: w working folder, r runs from the drive, s system
    // shell, v service), an "F\t<path>" line per file under it, an "E\t<text>"
    // line for the scan's error. Tabs and line breaks in a field become spaces.
    constexpr const char* kHoldersHelperFlag = "--uc-elevated-drive-holders";
    std::string FormatHoldersReport(const std::vector<DriveHolder>& holders, const std::string& error);
    std::vector<DriveHolder> ParseHoldersReport(const std::string& report, std::string& error);

    // UltraCanvasRemovableDrives::CloseHoldersAsAdministrator's task:
    //   <exe> --uc-elevated-close-holders <report> close|end <pid>,<pid>... <mount point>...
    // The copy writes the holders it sees afterwards, as above, and an
    // "X\t<pid>\t<reason>" line per program it did not close.
    constexpr const char* kCloseHoldersHelperFlag = "--uc-elevated-close-holders";
    std::string FormatNotClosedReport(const std::vector<DriveHolderNotClosed>& notClosed);
    std::vector<DriveHolderNotClosed> ParseNotClosedReport(const std::string& report);

} // namespace RemovableDrivesBackend
} // namespace UltraCanvas

#endif // ULTRACANVASREMOVABLEDRIVESBACKEND_H

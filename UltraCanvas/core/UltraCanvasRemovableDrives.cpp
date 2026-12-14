// core/UltraCanvasRemovableDrives.cpp
// The shared half of UltraCanvasRemovableDrives: the order of the list, the
// argument check, and the fallback backend for platforms with none. The
// platform halves are OS/Linux/UltraCanvasLinuxRemovableDrives.cpp,
// OS/MSWindows/UltraCanvasWindowsRemovableDrives.cpp and
// OS/MacOS/UltraCanvasMacOSRemovableDrives.mm.
// Version: 1.2.0 - ListDriveHolders, AdministratorWouldSeeMore, CloseHolder, ForceRemove: the mount points handed over
//                  in one spelling, holders sorted, this process never closed
// Version: 1.1.0 - the reasons a drive is not removed, and the labels beside it, go through Tr
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "UltraCanvasRemovableDrivesBackend.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>

namespace UltraCanvas {

std::string UltraCanvasRemovableDrives::GetBackendName() {
    return RemovableDrivesBackend::BackendName();
}

std::vector<RemovableDrive> UltraCanvasRemovableDrives::List(std::string* error) {
    std::string reason;
    std::vector<RemovableDrive> drives = RemovableDrivesBackend::List(reason);
    for (RemovableDrive& drive : drives) {
        if (drive.name.empty()) drive.name = !drive.labels.empty() && !drive.labels.front().empty()
                                                 ? drive.labels.front()
                                                 : Tr("Removable drive");
        drive.labels.resize(drive.mountPoints.size());
    }
    std::stable_sort(drives.begin(), drives.end(), [](const RemovableDrive& a, const RemovableDrive& b) {
        auto lower = [](std::string text) {
            std::transform(text.begin(), text.end(), text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        };
        return lower(a.name) < lower(b.name);
    });
    if (error) *error = reason;
    return drives;
}

bool UltraCanvasRemovableDrives::SafelyRemove(const std::string& id, std::string* error) {
    if (id.empty()) {
        if (error) *error = "No drive was named.";
        return false;
    }
    std::string reason;
    if (RemovableDrivesBackend::SafelyRemove(id, reason)) return true;
    if (error) *error = reason.empty() ? Tr("The drive could not be removed safely.") : reason;
    return false;
}

namespace {
    // One spelling for the backends: no trailing separator ("E:", not "E:\\"),
    // except the root itself.
    std::vector<std::string> NormalizedMountPoints(const std::vector<std::string>& mountPoints) {
        std::vector<std::string> points;
        for (std::string point : mountPoints) {
            while (point.size() > 1 && (point.back() == '/' || point.back() == '\\')) point.pop_back();
            if (!point.empty()) points.push_back(point);
        }
        return points;
    }
} // namespace

std::vector<DriveHolder> UltraCanvasRemovableDrives::ListDriveHolders(
        const std::vector<std::string>& mountPoints, std::string* error) {
    const std::vector<std::string> points = NormalizedMountPoints(mountPoints);
    std::string reason;
    std::vector<DriveHolder> holders;
    if (!points.empty()) holders = RemovableDrivesBackend::ListHolders(points, reason);
    std::stable_sort(holders.begin(), holders.end(), [](const DriveHolder& a, const DriveHolder& b) {
        if (a.isThisProcess != b.isThisProcess) return b.isThisProcess;   // this process last
        auto lower = [](std::string text) {
            std::transform(text.begin(), text.end(), text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        };
        const std::string la = lower(a.name), lb = lower(b.name);
        return la != lb ? la < lb : a.pid < b.pid;
    });
    if (error) *error = reason;
    return holders;
}

bool UltraCanvasRemovableDrives::AdministratorWouldSeeMore() {
    return RemovableDrivesBackend::AdministratorWouldSeeMore();
}

bool UltraCanvasRemovableDrives::CloseHolder(int64_t pid, bool force, std::string* error, int waitMs) {
    if (pid <= 0) {
        if (error) *error = "No program was named.";
        return false;
    }
    std::string reason;
    if (RemovableDrivesBackend::CloseHolder(pid, force, waitMs < 0 ? 0 : waitMs, reason)) return true;
    if (error) *error = reason.empty() ? Tr("The program could not be closed.") : reason;
    return false;
}

int UltraCanvasRemovableDrives::CloseFileManagerWindows(const std::vector<std::string>& mountPoints) {
    const std::vector<std::string> points = NormalizedMountPoints(mountPoints);
    return points.empty() ? 0 : RemovableDrivesBackend::CloseFileManagerWindows(points);
}

bool UltraCanvasRemovableDrives::CanForceRemove() {
    return RemovableDrivesBackend::CanForceRemove();
}

bool UltraCanvasRemovableDrives::ForceRemove(const std::string& id, std::string* error) {
    if (id.empty()) {
        if (error) *error = "No drive was named.";
        return false;
    }
    std::string reason;
    if (RemovableDrivesBackend::ForceRemove(id, reason)) return true;
    if (error) *error = reason.empty() ? Tr("The drive could not be removed.") : reason;
    return false;
}

// ===== FALLBACK BACKEND =====

#ifndef ULTRACANVAS_REMOVABLEDRIVES_NATIVE
namespace RemovableDrivesBackend {
    std::string BackendName() { return "null"; }
    std::vector<RemovableDrive> List(std::string& error) {
        error = Tr("Removable drives are not listed on this platform yet.");
        return {};
    }
    bool SafelyRemove(const std::string&, std::string& error) {
        error = Tr("Removable drives are not removed on this platform yet.");
        return false;
    }
    std::vector<DriveHolder> ListHolders(const std::vector<std::string>&, std::string& error) {
        error = Tr("The programs using the drive could not be looked up.");
        return {};
    }
    bool AdministratorWouldSeeMore() { return false; }
    bool CloseHolder(int64_t, bool, int, std::string& error) {
        error = Tr("The program could not be closed.");
        return false;
    }
    int CloseFileManagerWindows(const std::vector<std::string>&) { return 0; }
    bool CanForceRemove() { return false; }
    bool ForceRemove(const std::string&, std::string& error) {
        error = Tr("Removable drives are not removed on this platform yet.");
        return false;
    }
} // namespace RemovableDrivesBackend
#endif

} // namespace UltraCanvas

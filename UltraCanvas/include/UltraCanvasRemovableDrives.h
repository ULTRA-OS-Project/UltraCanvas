// include/UltraCanvasRemovableDrives.h
// The drives a person plugs in and pulls out - USB sticks, external disks,
// memory cards - and "Safely remove": every volume on the drive unmounted
// (after the system has written out what it still held), then the drive
// powered off or ejected, so it can be pulled without losing data.
//
// doc-check: std::string error;
// doc-check: example
//   for (const RemovableDrive& drive : UltraCanvasRemovableDrives::List()) {
//       if (!UltraCanvasRemovableDrives::SafelyRemove(drive.id, &error)) {
//           // error: "A program still has a file open on /media/bob/STICK."
//       }
//   }
//
// Distinct from UltraCanvasVolumeMonitor, which lists every mounted volume
// (and says when that set changes) - a desktop's USB panel lists the drives
// from here and re-reads them when the monitor fires - and from
// UltraCanvasHardwareInfo, which describes the storage devices.
//
// Both calls are synchronous: listing is quick (a system-service query),
// removing takes as long as the system needs to write out the drive's
// cached data, which on a slow stick is seconds. Call them from a worker
// thread.
//
// Backends: Linux (UDisks2 on the system bus: Filesystem.Unmount, then
// Drive.PowerOff or Eject), Windows (SetupAPI and the storage ioctls to
// find the drives, CM_Request_Device_Eject on the drive's removable parent
// to remove one - Windows' own "Safely Remove Hardware"), macOS (the
// mounted volumes' resource values; NSWorkspace's unmountAndEjectDevice).
// Elsewhere List() is empty and SafelyRemove fails saying so.
//
// When the system refuses - a program still has a file open on the drive -
// the steps after it are here too:
//
//   ListDriveHolders(drive.mountPoints)   who holds it: "Word (4312)" with
//                                         the file, a terminal whose current
//                                         folder is on it, a program run
//                                         from it
//   CloseHolder(pid, false)               asks that program to quit (its
//                                         windows are closed, SIGTERM), as
//                                         if the person had; with `force`
//                                         it is ended (TerminateProcess,
//                                         SIGKILL) and loses what it has
//                                         not saved
//   CloseFileManagerWindows(mountPoints)  Explorer's windows showing the
//                                         drive closed (Explorer cannot be
//                                         closed as a program - it is the
//                                         taskbar too)
//   ForceRemove(id)                       the volumes written out and taken
//                                         away from under the programs still
//                                         holding them, then the drive
//                                         ejected: the drive's own files are
//                                         safe, what those programs have not
//                                         written is lost (Windows and macOS;
//                                         Linux has no safe way - CanForceRemove)
//
// doc-check: std::vector<std::string> mountPoints;
// doc-check: example
//   for (const DriveHolder& h : UltraCanvasRemovableDrives::ListDriveHolders(mountPoints))
//       if (!h.isThisProcess) UltraCanvasRemovableDrives::CloseHolder(h.pid, false);
//
// Holders are found among the programs of the person signed in: another
// user's, one running as administrator and a system service (a search
// indexer, a virus scanner) are not looked into. An empty list therefore
// says "no program of yours", not "nothing". On Windows a program started
// as administrator looks into all of them - AdministratorWouldSeeMore says
// when that would find more than is found now, and
// ListDriveHoldersAsAdministrator has an elevated copy of the program look,
// after one consent prompt, without restarting this one.
// CloseHoldersAsAdministrator closes, the same way, a program this process
// may not close itself (DriveHolder::canCloseAsAdministrator).
// Version: 1.1.0 - ListDriveHolders, CloseHolder, CloseFileManagerWindows, ForceRemove /
//                  CanForceRemove: the steps after a refused removal;
//                  AdministratorWouldSeeMore, CanLookAsAdministrator /
//                  ListDriveHoldersAsAdministrator; DriveHolder::isService,
//                  canClose, canCloseAsAdministrator; CloseHoldersAsAdministrator
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASREMOVABLEDRIVES_H
#define ULTRACANVASREMOVABLEDRIVES_H

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {

    struct RemovableDrive {
        // The handle SafelyRemove takes: the UDisks2 drive object on Linux,
        // the disk's device instance id on Windows, the volume's path on
        // macOS. Stable while the drive stays plugged in.
        std::string id;
        std::string name;                       // "SanDisk Ultra", the vendor and model
        std::string bus;                        // "USB", "SD card", "FireWire", "External", ""
        uint64_t sizeBytes = 0;                 // 0 when the system does not say
        // Where its volumes are mounted ("/media/bob/STICK", "E:\\") and
        // their labels, in the same order; empty for a drive with nothing
        // mounted (a blank card), which can still be removed.
        std::vector<std::string> mountPoints;
        std::vector<std::string> labels;
    };

    // A program that keeps a drive from being removed, and what it holds there.
    struct DriveHolder {
        int64_t pid = 0;
        std::string name;         // "Word", "Terminal", "bash" - the program's own name
        std::string program;      // the executable's path, when the system says
        // Files and folders it has open on the drive, a few of them (UTF-8,
        // the platform's own spelling); a folder is often its current one.
        std::vector<std::string> files;
        bool workingFolder = false;   // its current folder is on the drive (Linux, macOS)
        bool runsFromDrive = false;   // the program itself is on the drive
        bool isThisProcess = false;   // the caller: nothing to close from here
        // The desktop's own file manager - Windows Explorer, Finder. Never
        // closed as a program (Explorer is the taskbar too): its windows on
        // the drive are, by CloseFileManagerWindows.
        bool isSystemShell = false;
        // A system service or the system's own process. Windows: it runs in
        // session 0 (the services' session) while this process does not, or
        // under a system account (LocalSystem, LocalService, NetworkService,
        // the window manager's) that is not this process's own. Linux: a system account (uid below 1000) that is not this
        // process's own, or one systemd started as a service
        // (system.slice). macOS: a system account (uid below 500) that is
        // not this process's own. Listed, so the person knows what holds the
        // drive, but never closed from here.
        bool isService = false;
        // Whether this process may ask it to quit or end it: not this
        // process, not the desktop's file manager, not a service, and one
        // the system lets this process close - not another user's, and not
        // one running as administrator when this process does not. Worked
        // out in the process that asked, for a list an administrator made
        // (ListDriveHoldersAsAdministrator) as for its own.
        bool canClose = false;
        // Whether CloseHoldersAsAdministrator may close it, after a consent
        // prompt, where canClose says this process may not: a program in
        // this desktop session - one started as administrator, as a rule -
        // that is not a service, not the desktop's file manager and not one
        // Windows cannot run without, and the elevated helper is wired
        // (ElevatedFileOperations::IsAvailable). Windows only; never with
        // canClose.
        bool canCloseAsAdministrator = false;
        // "Word (4312)".
        std::string Title() const { return name + " (" + std::to_string(pid) + ")"; }
    };

    // A program CloseHoldersAsAdministrator did not close, and why.
    struct DriveHolderNotClosed {
        int64_t pid = 0;
        std::string reason;
    };

    class UltraCanvasRemovableDrives {
    public:
        // "udisks2" on Linux, "win32" on Windows, "macos" on macOS, "null" elsewhere.
        static std::string GetBackendName();
        // The drives plugged in now, by name. The system's own drive is never
        // listed, even when it is a USB disk the computer started from.
        // `error` is set when the system service did not answer.
        static std::vector<RemovableDrive> List(std::string* error = nullptr);
        // Unmount the drive's volumes and power it off or eject it. False
        // with a sentence for the person in `error` - most often that a
        // program still has a file open on it.
        static bool SafelyRemove(const std::string& id, std::string* error = nullptr);

        // ===== WHEN THE SYSTEM REFUSES =====
        // The programs holding a file or folder at or below any of
        // `mountPoints` (RemovableDrive::mountPoints), sorted by name, this
        // process included and marked. Takes a while - every program's open
        // files are looked at - so call it from a worker thread. `error` is
        // set when this platform cannot look (the list is then empty).
        static std::vector<DriveHolder> ListDriveHolders(const std::vector<std::string>& mountPoints,
                                                         std::string* error = nullptr);
        // Whether this program, started as administrator, would find holders
        // ListDriveHolders cannot see now - other users' programs, ones
        // running as administrator, the system's services: true on Windows
        // when this process is not elevated. False when it is, and on Linux
        // and macOS, where it would mean running a desktop program as root.
        // An empty list with this true says "start as administrator to know".
        static bool AdministratorWouldSeeMore();
        // Whether ListDriveHoldersAsAdministrator can be offered: an elevated
        // program would see more (AdministratorWouldSeeMore) and the elevated
        // helper is wired - the host calls
        // ElevatedFileOperations::RunHelperIfRequested first in main(), and
        // may start an elevated copy (not an MSIX package without
        // allowElevation).
        static bool CanLookAsAdministrator();
        // ListDriveHolders run by an elevated copy of this program: Windows
        // asks the person's consent (the UAC prompt), the copy looks into
        // every program - other users', administrators', the services - and
        // hands the list back; canClose and isThisProcess are then worked out
        // here, so a holder this process cannot close says so. BLOCKS until
        // the prompt is answered and the scan is done: a worker thread. False
        // when nothing was listed - `declined` set when the person said No,
        // otherwise `error` says why.
        static bool ListDriveHoldersAsAdministrator(const std::vector<std::string>& mountPoints,
                                                    std::vector<DriveHolder>& holders,
                                                    bool* declined = nullptr,
                                                    std::string* error = nullptr);
        // CloseHolder run by an elevated copy of this program, for holders
        // marked canCloseAsAdministrator: Windows asks the person's consent,
        // the copy asks each of `pids` to quit (`force`: ends it) and then
        // looks again. It closes only a program that still holds a file or
        // folder on `mountPoints` and that it may close - never a service,
        // the desktop's file manager or a program Windows cannot run
        // without - so a pid that has meanwhile gone, or been given to
        // another program, is left alone. True when the copy ran:
        // `notClosed` names what it did not close and why, `holdersAfter`
        // the holders as it sees them afterwards (finished here, as
        // ListDriveHoldersAsAdministrator's list is). False when nothing was
        // done - `declined` set when the person said No, otherwise `error`
        // says why. BLOCKS until the prompt is answered and the programs
        // have gone or had their time: a worker thread.
        static bool CloseHoldersAsAdministrator(const std::vector<std::string>& mountPoints,
                                                const std::vector<int64_t>& pids, bool force,
                                                std::vector<DriveHolderNotClosed>* notClosed = nullptr,
                                                std::vector<DriveHolder>* holdersAfter = nullptr,
                                                bool* declined = nullptr,
                                                std::string* error = nullptr);
        // Asks the program `pid` to quit and waits up to `waitMs` for it to
        // go: its windows are closed (Windows) or it gets SIGTERM, as when
        // the person quits it - it may still ask to save. `force` ends it at
        // once instead, unsaved work and all. True when it is gone. Never
        // this process.
        static bool CloseHolder(int64_t pid, bool force, std::string* error = nullptr,
                                int waitMs = 5000);
        // Closes the system file manager's windows that show a folder at or
        // below any of `mountPoints` - Explorer's on Windows, as their close
        // boxes would - and answers how many. Finder and the Linux file
        // managers close theirs on their own when a drive goes, so 0 there.
        // From a worker thread: it asks the shell, another process.
        static int CloseFileManagerWindows(const std::vector<std::string>& mountPoints);
        // Whether ForceRemove can work here: Windows and macOS.
        static bool CanForceRemove();
        // SafelyRemove for a drive a program will not let go of: what the
        // system holds is written out, the volumes are dismounted from under
        // the programs (their open files go dead), and the drive is ejected.
        // The drive's file system is left consistent; what those programs
        // had not written yet is lost. On Windows the volume has to be
        // opened for writing, which some setups allow administrators only.
        static bool ForceRemove(const std::string& id, std::string* error = nullptr);
    };

} // namespace UltraCanvas

#endif // ULTRACANVASREMOVABLEDRIVES_H

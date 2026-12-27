# UltraCanvasRemovableDrives

<!-- doc-check: std::string error; -->

The drives a person plugs in and pulls out - USB sticks, external disks,
memory cards - and "Safely remove": every volume on the drive unmounted, after
the system has written out what it still held, then the drive powered off or
ejected, so it can be pulled without losing data.

```cpp
#include "UltraCanvasRemovableDrives.h"

for (const RemovableDrive& drive : UltraCanvasRemovableDrives::List()) {
    // drive.name "SanDisk Ultra", drive.bus "USB", drive.mountPoints {"/media/bob/STICK"}
    if (!UltraCanvasRemovableDrives::SafelyRemove(drive.id, &error)) {
        // error: "A program still has a file open on /media/bob/STICK. Close it and try again."
    }
}
```

It is what the ULTRA OS desktop's USB panel ([UltraDesktop](../UltraDesktop/README.md))
offers "Safely remove" with. Distinct from
[UltraCanvasVolumeMonitor](UltraCanvasVolumeMonitor.md), which lists every
mounted volume and says when that set changes - a panel re-reads the drives
when the monitor fires - and from
[UltraCanvasHardwareInfo](UltraCanvasHardwareInfo.md), which describes the
storage devices.

Headers: `UltraCanvasRemovableDrives.h`; `UltraCanvasRemovableDrivesBackend.h`
is the internal contract with the platform backends.

## API

| Call | What it does |
|---|---|
| `List(&error)` | The drives plugged in now, by name: `RemovableDrive { id, name, bus, sizeBytes, mountPoints, labels }`. `bus` is `"USB"`, `"SD card"`, `"FireWire"`, `"External"` or `""` (*SD card* and *External* in the person's language, as is the name *Removable drive* of a drive that gives none); `labels[i]` names `mountPoints[i]`. A drive with nothing mounted (a blank card) is listed too. The system's own drive never is, even a USB disk the computer started from. `error` is set when the system service did not answer. |
| `SafelyRemove(id, &error)` | Unmount the drive's volumes and power it off or eject it. False with a sentence for the person, in their language (`Tr`) - most often that a program still has a file open on it. What the system itself answered (UDisks' or macOS' own words, the name of the program Windows blames) stays as the system gave it. |
| `GetBackendName()` | `"udisks2"`, `"win32"`, `"macos"` or `"null"`. |

Both calls are synchronous. Listing is a quick system-service query; removing
takes as long as the system needs to write out the drive's cached data -
seconds on a slow stick - so call `SafelyRemove` from a worker thread.

## When the system refuses

`SafelyRemove` fails when a program still has a file or folder open on the
drive. The steps after that are here too, each synchronous and meant for a
worker thread:

<!-- doc-check: std::vector<std::string> mountPoints; std::string id; -->

```cpp
// Who holds it, and what.
for (const DriveHolder& h : UltraCanvasRemovableDrives::ListDriveHolders(mountPoints)) {
    // h.Title() "Microsoft Word (4312)", h.files {"E:\\Reports\\Q4.docx"}
    if (h.canClose)   // not this process, Explorer, a service, or an administrator's
        UltraCanvasRemovableDrives::CloseHolder(h.pid, false);   // as its Quit would
}
UltraCanvasRemovableDrives::CloseFileManagerWindows(mountPoints);    // Explorer's windows on it
if (!UltraCanvasRemovableDrives::SafelyRemove(id) && UltraCanvasRemovableDrives::CanForceRemove())
    UltraCanvasRemovableDrives::ForceRemove(id);   // after warning the person
```

| Call | What it does |
|---|---|
| `ListDriveHolders(mountPoints, &error)` | The programs holding a file or folder at or below any of the mount points (`RemovableDrive::mountPoints`; a trailing separator is fine), sorted by name with this process last: `DriveHolder { pid, name, program, files, workingFolder, runsFromDrive, isThisProcess, isSystemShell, isService, canClose, canCloseAsAdministrator }`. `files` names up to five of what it holds there; `workingFolder` says its current folder is on the drive (Linux, macOS - a terminal left there), `runsFromDrive` that the program itself was started from it, `isSystemShell` that it is Explorer or Finder, `isService` that it is a system service (see the table below). `canClose` says whether `CloseHolder` may be offered for it: not this process, not Explorer or Finder, not a service, and a program the system lets this one close - not another user's, nor one running as administrator while this one does not. `canCloseAsAdministrator` says that `CloseHoldersAsAdministrator` may close one `canClose` rules out: a program in this desktop session (one started as administrator, as a rule), not a service, not the file manager, not one Windows cannot run without, with the elevated helper wired (Windows). `Title()` is `"Microsoft Word (4312)"`. Only the person's own programs are looked into: an empty list means "no program of yours", and another user's program, one running as administrator, or a system service reading the drive for a moment, is not seen - except by a program started as administrator on Windows (`AdministratorWouldSeeMore`). `error` is set when the platform cannot look. Takes a moment: every program's open files are read. |
| `AdministratorWouldSeeMore()` | Whether this program, started as administrator, would find holders `ListDriveHolders` cannot see now: true on Windows when the process is not elevated (an elevated one switches the debug privilege on for the scan and looks into other users' programs and the services too - a protected one, some virus scanners, never). False when it is elevated, and on Linux and macOS, where it would mean running a desktop program as root. An empty list with this true is the place to say so - and, where `CanLookAsAdministrator()`, to offer the look. |
| `CanLookAsAdministrator()` | Whether `ListDriveHoldersAsAdministrator` can be offered: `AdministratorWouldSeeMore()`, and the host has wired the elevated helper - it calls `ElevatedFileOperations::RunHelperIfRequested` first in `main()` and may start an elevated copy ([UltraCanvasElevatedFileOperations](UltraCanvasElevatedFileOperations.md); not an MSIX package without `allowElevation`). |
| `ListDriveHoldersAsAdministrator(mountPoints, holders, &declined, &error)` | `ListDriveHolders` done by an elevated copy of this program, without restarting it: Windows asks for consent (the UAC prompt) once, the copy looks into every program - other users', administrators', the services - and hands the list back. `isThisProcess` and `canClose` are worked out here, in the program that asked, so a holder it still cannot close (a service, a program running as administrator) says so. False when nothing was listed: `declined` set when the person answered *No*, `error` saying why otherwise. Blocks until the prompt is answered and the scan is done. |
| `CloseHoldersAsAdministrator(mountPoints, pids, force, &notClosed, &holdersAfter, &declined, &error)` | `CloseHolder` done by an elevated copy, for the holders marked `canCloseAsAdministrator`: one consent prompt, then each pid asked to quit (`force`: ended), then a fresh look. The copy closes a pid only while it still holds a file or folder on the mount points and its own list says it may be closed - so a program that went meanwhile, a pid Windows has since given to another program, a service, Explorer or a critical process is left alone. True when the copy ran: `notClosed` (`DriveHolderNotClosed { pid, reason }`) says what stayed and why, `holdersAfter` who holds the drive now, as the copy sees it. False when nothing was done - `declined`, or `error` saying why. Blocks. |
| `CloseHolder(pid, force, &error, waitMs)` | Asks the program to quit, as its Quit command or close box would - it may still ask to save - and waits up to `waitMs` (5 s) for it to go; `force` ends it at once, unsaved work and all. True when it is gone. Never this process, never Explorer (closing its windows closes the taskbar too) or Finder, never a process Windows cannot run without (`IsProcessCritical`: winlogon, csrss, lsass...). |
| `CloseFileManagerWindows(mountPoints)` | Closes Explorer's windows showing a folder on the drive and says how many (Windows). Finder and the Linux file managers close theirs when a drive goes, so 0 there. |
| `CanForceRemove()` | Whether `ForceRemove` can work: Windows and macOS. |
| `ForceRemove(id, &error)` | `SafelyRemove` for a drive a program will not let go of: what the system holds is written out, the volumes are dismounted from under the programs (their open files go dead), then the drive is ejected. The drive's file system stays consistent; what those programs had not written yet is lost, so ask the person first. On Windows the volume has to be opened for writing, which some setups allow administrators only - the error says so. |

### Looking as administrator

Not elevated, a Windows program sees only its user's own programs, so the
holder that keeps a stick is often the one it cannot see: a program started
as administrator, another user's, a service. Restarting the program as
administrator would find it, and lose its open windows and tabs.
`ListDriveHoldersAsAdministrator` asks instead: it runs `ListDriveHolders`
in an elevated copy of the executable - the same helper
[UltraCanvasElevatedFileOperations](UltraCanvasElevatedFileOperations.md)
deletes a protected file with, through a task registered under
`--uc-elevated-drive-holders` - and reads the list back from the report file
the copy writes:

```
<exe> --uc-elevated-drive-holders <report file> <mount point>...
H<TAB><pid><TAB><marks><TAB><name><TAB><program>    one per holder; marks: w r s v
F<TAB><path>                                       a file it holds, under its H line
E<TAB><reason>                                     the scan could not look everywhere
```

The marks are `workingFolder`, `runsFromDrive`, `isSystemShell` and
`isService`; the elevated copy leaves itself out. The host has to call
`ElevatedFileOperations::RunHelperIfRequested` first thing in `main()` for
the copy to become the helper - `CanLookAsAdministrator()` is false until it
does - and nothing else about the program runs elevated.

<!-- doc-check: std::vector<std::string> mountPoints; -->

```cpp
std::vector<DriveHolder> holders;
bool declined = false;
std::string reason;
if (UltraCanvasRemovableDrives::CanLookAsAdministrator() &&
    UltraCanvasRemovableDrives::ListDriveHoldersAsAdministrator(mountPoints, holders, &declined, &reason)) {
    for (const DriveHolder& h : holders) {
        // h.isService: name it, badge it "Can't be closed", offer no Close for it
    }
}
```

The list an administrator sees holds programs this one still cannot close:
`canClose` is false for those, and a caller shows them - the person learns
what holds the drive - without a Close button that would only fail. Those
marked `canCloseAsAdministrator` - a program started as administrator, as
a rule - `CloseHoldersAsAdministrator` closes through a second task of the
same helper, after another consent prompt:

```
<exe> --uc-elevated-close-holders <report file> close|end <pid>,<pid>... <mount point>...
X<TAB><pid><TAB><reason>                           one per program not closed, after the list
```

The elevated copy lists the drive's holders itself first and closes only a
pid it finds there with its own `canClose` - the pids on the command line
are a request, not an order - then lists them again for the report.

UltraCanvas' own folder watches let go of a drive being removed by themselves
([UltraCanvasFolderWatcher](UltraCanvasFolderWatcher.md#a-drive-being-removed)),
so another UltraCanvas program showing a folder on the stick no longer vetoes
the removal.

## Platforms

| | List | Safely remove |
|---|---|---|
| Linux | UDisks2's drives on a USB, SD/MMC or FireWire bus or calling themselves removable, with their blocks' mount points (through an unlocked encrypted container too); `id` is the drive's UDisks2 object | `Filesystem.Unmount` on each mounted filesystem, `Encrypted.Lock` on each unlocked container, then `Drive.PowerOff` (or `Eject`). polkit lets the active local session do it without a password |
| Windows | SetupAPI's disks on a USB, SD, MMC or FireWire bus or with removable media, and their drive letters (only removable and fixed letters are opened: no optical drive spins up, no network mapping is waited for); `id` is the disk's device instance id | The volumes flushed, then `CM_Request_Device_Eject` on the disk's parent - Windows' own "Safely Remove Hardware". Windows refuses while a file is open, and the error says so |
| macOS | The mounted local volumes that are removable, ejectable or external, grouped by their physical disk (DiskArbitration's whole disk; for an APFS container the disk under it, found in the IOKit registry, so two containers on one drive are one entry) into one entry named by the drive's vendor and model, with its size and bus; `id` is one of its volumes' mount path | `NSWorkspace unmountAndEjectDeviceAtURL`, as Finder's Eject: every volume of the device, then the device |
| Elsewhere | empty, with `error` saying so | fails saying so |

| | Holders | Closing a program | Force remove |
|---|---|---|---|
| Linux | `/proc`: each process's open files (`fd/`), current folder (`cwd`), program (`exe`) and mapped files (`maps`) - what `fuser -m` and `lsof` read | `SIGTERM`, forced `SIGKILL` | not offered: UDisks2's forced unmount is a lazy one, and the programs go on writing to a device that is then pulled |
| Windows | the system's handle table (`NtQuerySystemInformation`, as Sysinternals' `handle.exe` reads it): each file handle of a process this user may open is copied over and asked its path, on helper threads, one left behind if a handle hangs; and the programs started from the drive. Elevated, with the debug privilege on for the scan: every process but a protected one. Named by their version resource's description ("Microsoft Word") | `WM_CLOSE` to its top-level windows, forced `TerminateProcess` | each volume flushed, locked if it can be, dismounted regardless (`FSCTL_DISMOUNT_VOLUME`), then ejected as `SafelyRemove` does |
| macOS | `libproc`: each process's open files, current folder and program, as `lsof` reads them; named as the Dock names an application | `NSRunningApplication terminate` (an application), else `SIGTERM`; forced `forceTerminate` / `SIGKILL` | DiskArbitration: the drive's disks unmounted by force (`diskutil unmountDisk force`), then the drive ejected |
| Elsewhere | `error` says so | fails saying so | not offered |

| | A service (`isService`) | May be closed (`canClose`) |
|---|---|---|
| Linux | a system account (uid below 1000) that is not this process's own, or that systemd started as a service (`system.slice`, `init.scope`) | `kill(pid, 0)` succeeds: the same user, or this process is root |
| Windows | in session 0, the services' session, while this process is not; or under a system account (LocalSystem, LocalService, NetworkService, the window manager's) that is not this process's own | in this process's session, it opens with `PROCESS_TERMINATE` - not another user's, not an elevated one while this process is not - it is not critical (`IsProcessCritical`), and its account is known and no system account but this process's own (an administrator with the debug privilege opens winlogon and the services' programs too, and not every Windows marks winlogon critical). `canCloseAsAdministrator`: in this session, not critical, its account known and no system account. The account is the program's token's user, or - where the token is not readable, as another account's is to a plain user - the session manager's (`WTSEnumerateProcessesW`, what Task Manager shows) |
| macOS | a system account (uid below 500) that is not this process's own | `kill(pid, 0)` succeeds |

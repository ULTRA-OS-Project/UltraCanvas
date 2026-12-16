// OS/MacOS/UltraCanvasMacOSRemovableDrives.mm
// The macOS backend of UltraCanvasRemovableDrives: the mounted volumes'
// resource values say which are removable, ejectable or external;
// DiskArbitration says which disk each is on, so the volumes of one drive
// are one entry, named after the drive (its vendor and model), with its
// size and bus. NSWorkspace's unmountAndEjectDeviceAtURL then does what
// Finder's Eject does - every volume of the device unmounted, then the
// device ejected.
//
// The id is the path of one of the drive's volumes (ejecting one ejects
// them all). The volumes of an APFS container are grouped by the physical
// disk under the container (the IOKit service plane, from the container's
// synthesized disk up), so a drive with two containers is one entry; a
// build without DiskArbitration lists one entry per volume, as 1.0.0 did.
//
// When the eject is refused: ListHolders asks libproc what every process of
// this user has open (its files, its current folder, its program) - what
// lsof reads; CloseHolder quits an application as its Quit command would
// (NSRunningApplication terminate) and sends anything else SIGTERM, or ends
// it when forced; ForceRemove unmounts the drive's disks by force through
// DiskArbitration (diskutil unmountDisk force) and ejects it. Finder closes
// its own windows on a drive that goes, so CloseFileManagerWindows has
// nothing to do.
// Version: 1.4.0 - ListHolders (a daemon account's holder is a service), CloseHolder,
//                  CanCloseHolder, CloseFileManagerWindows, ForceRemove;
//                  AdministratorWouldSeeMore and CanCloseHolderAsAdministrator are false
// Version: 1.3.0 - the reasons a drive is not removed, and the labels beside it, go through Tr
// Version: 1.2.0 - APFS: grouped by the physical disk, not the container
// Version: 1.1.0 - one entry per drive (DiskArbitration's whole disk), named
//                  by its vendor and model, with its size and bus
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "UltraCanvasRemovableDrivesBackend.h"
#include "UltraLocalisation/UltraLocalisation.h"

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#if __has_include(<DiskArbitration/DiskArbitration.h>)
    #import <DiskArbitration/DiskArbitration.h>
    #include <IOKit/IOKitLib.h>
    #include <IOKit/IOBSD.h>
    #define ULTRACANVAS_DRIVES_HAS_DISKARBITRATION 1
#endif

#include <map>
#include <set>
#include <string>
#include <vector>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstring>
#include <thread>
#include <libproc.h>
#include <sys/mount.h>      // statfs: still mounted after a forced unmount?
#include <sys/param.h>      // MAXCOMLEN
#include <sys/proc_info.h>
#include <unistd.h>

namespace UltraCanvas {
namespace RemovableDrivesBackend {

namespace {
    std::string ToUtf8(NSString* text) {
        return text ? std::string([text UTF8String] ?: "") : std::string();
    }

    NSNumber* NumberOf(NSURL* url, NSURLResourceKey key) {
        id value = nil;
        [url getResourceValue:&value forKey:key error:nil];
        return [value isKindOfClass:[NSNumber class]] ? (NSNumber*)value : nil;
    }

    // What DiskArbitration says about the disk a volume is on.
    struct WholeDisk {
        std::string bsdName;        // "disk4": the key the volumes are grouped by
        std::string name;           // "SanDisk Ultra"
        std::string bus;
        uint64_t size = 0;
    };

    std::string BusOfProtocol(const std::string& protocol) {
        if (protocol == "USB") return "USB";
        if (protocol == "Secure Digital") return TrC("drive connection", "SD card");
        if (protocol == "FireWire") return "FireWire";
        return TrC("drive connection", "External");
    }

#ifdef ULTRACANVAS_DRIVES_HAS_DISKARBITRATION
    std::string StringOfKey(CFDictionaryRef description, CFStringRef key) {
        CFTypeRef value = CFDictionaryGetValue(description, key);
        if (!value || CFGetTypeID(value) != CFStringGetTypeID()) return "";
        NSString* text = (__bridge NSString*)value;
        return std::string([[text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] UTF8String] ?: "");
    }

    // The physical disk under `bsdName`: for an APFS container's
    // synthesized disk ("disk5") the disk that holds its physical store
    // ("disk4"), found by walking the IOKit service plane up from the
    // container's IOMedia to the topmost whole IOMedia; any other whole
    // disk is its own. "" when IOKit does not know the name.
    std::string PhysicalWholeDisk(const std::string& bsdName) {
        CFMutableDictionaryRef matching = IOBSDNameMatching(MACH_PORT_NULL, 0, bsdName.c_str());
        if (!matching) return "";
        io_registry_entry_t entry = IOServiceGetMatchingService(MACH_PORT_NULL, matching);   // consumes `matching`
        if (!entry) return "";
        std::string top = bsdName;
        for (;;) {
            io_registry_entry_t parent = 0;
            if (IORegistryEntryGetParentEntry(entry, kIOServicePlane, &parent) != KERN_SUCCESS) break;
            IOObjectRelease(entry);
            entry = parent;
            if (!IOObjectConformsTo(entry, "IOMedia")) continue;
            CFTypeRef whole = IORegistryEntryCreateCFProperty(entry, CFSTR("Whole"), kCFAllocatorDefault, 0);
            const bool isWhole = whole && CFGetTypeID(whole) == CFBooleanGetTypeID() &&
                                 CFBooleanGetValue(static_cast<CFBooleanRef>(whole));
            if (whole) CFRelease(whole);
            if (!isWhole) continue;
            CFTypeRef name = IORegistryEntryCreateCFProperty(entry, CFSTR("BSD Name"), kCFAllocatorDefault, 0);
            if (name && CFGetTypeID(name) == CFStringGetTypeID()) {
                top = std::string([(__bridge NSString*)name UTF8String] ?: "");
            }
            if (name) CFRelease(name);
        }
        IOObjectRelease(entry);
        return top;
    }

    bool WholeDiskOf(DASessionRef session, NSURL* volume, WholeDisk& out) {
        DADiskRef disk = DADiskCreateFromVolumePath(kCFAllocatorDefault, session, (__bridge CFURLRef)volume);
        if (!disk) return false;
        DADiskRef whole = DADiskCopyWholeDisk(disk);
        CFRelease(disk);
        if (!whole) return false;
        const char* bsd = DADiskGetBSDName(whole);
        out.bsdName = bsd ? bsd : "";
        // An APFS container's volumes sit on a synthesized disk: name, size
        // and bus are the physical disk's, and so is the grouping, so that
        // two containers on one drive are one entry.
        const std::string physical = out.bsdName.empty() ? "" : PhysicalWholeDisk(out.bsdName);
        if (!physical.empty() && physical != out.bsdName) {
            if (DADiskRef store = DADiskCreateFromBSDName(kCFAllocatorDefault, session, physical.c_str())) {
                CFRelease(whole);
                whole = store;
                out.bsdName = physical;
            }
        }
        CFDictionaryRef description = DADiskCopyDescription(whole);
        if (description) {
            const std::string vendor = StringOfKey(description, kDADiskDescriptionDeviceVendorKey);
            const std::string model = StringOfKey(description, kDADiskDescriptionDeviceModelKey);
            out.name = vendor.empty() ? model : model.empty() ? vendor : vendor + " " + model;
            out.bus = BusOfProtocol(StringOfKey(description, kDADiskDescriptionDeviceProtocolKey));
            CFTypeRef size = CFDictionaryGetValue(description, kDADiskDescriptionMediaSizeKey);
            if (size && CFGetTypeID(size) == CFNumberGetTypeID()) {
                out.size = [(__bridge NSNumber*)size unsignedLongLongValue];
            }
            CFRelease(description);
        }
        CFRelease(whole);
        return !out.bsdName.empty();
    }
#endif
} // namespace

std::string BackendName() { return "macos"; }

std::vector<RemovableDrive> List(std::string& error) {
    (void)error;
    std::vector<RemovableDrive> out;
    std::map<std::string, size_t> byDisk;   // whole disk -> index in `out`
    @autoreleasepool {
#ifdef ULTRACANVAS_DRIVES_HAS_DISKARBITRATION
        DASessionRef session = DASessionCreate(kCFAllocatorDefault);
#endif
        NSArray<NSURLResourceKey>* keys = @[ NSURLVolumeNameKey, NSURLVolumeIsRemovableKey, NSURLVolumeIsEjectableKey,
                                             NSURLVolumeIsInternalKey, NSURLVolumeIsLocalKey,
                                             NSURLVolumeTotalCapacityKey, NSURLVolumeIsRootFileSystemKey ];
        NSArray<NSURL*>* volumes =
            [[NSFileManager defaultManager] mountedVolumeURLsIncludingResourceValuesForKeys:keys
                                                                                     options:NSVolumeEnumerationSkipHiddenVolumes];
        for (NSURL* volume in volumes) {
            if ([NumberOf(volume, NSURLVolumeIsRootFileSystemKey) boolValue]) continue;
            if (![NumberOf(volume, NSURLVolumeIsLocalKey) boolValue]) continue;   // network shares
            const bool removable = [NumberOf(volume, NSURLVolumeIsRemovableKey) boolValue];
            const bool ejectable = [NumberOf(volume, NSURLVolumeIsEjectableKey) boolValue];
            NSNumber* internal = NumberOf(volume, NSURLVolumeIsInternalKey);
            const bool external = internal && ![internal boolValue];
            if (!removable && !ejectable && !external) continue;
            id name = nil;
            [volume getResourceValue:&name forKey:NSURLVolumeNameKey error:nil];
            const std::string label =
                [name isKindOfClass:[NSString class]] ? ToUtf8((NSString*)name) : ToUtf8(volume.lastPathComponent);
            const std::string path = ToUtf8(volume.path);
            const uint64_t volumeSize = [NumberOf(volume, NSURLVolumeTotalCapacityKey) unsignedLongLongValue];

            WholeDisk disk;
#ifdef ULTRACANVAS_DRIVES_HAS_DISKARBITRATION
            if (session) WholeDiskOf(session, volume, disk);
#endif
            auto known = disk.bsdName.empty() ? byDisk.end() : byDisk.find(disk.bsdName);
            if (known != byDisk.end()) {
                RemovableDrive& drive = out[known->second];
                drive.mountPoints.push_back(path);
                drive.labels.push_back(label);
                if (disk.size == 0) drive.sizeBytes += volumeSize;
                continue;
            }
            RemovableDrive drive;
            drive.id = path;
            drive.name = disk.name.empty() ? label : disk.name;
            drive.bus = disk.bus.empty() ? TrC("drive connection", "External") : disk.bus;
            drive.sizeBytes = disk.size != 0 ? disk.size : volumeSize;
            drive.mountPoints.push_back(path);
            drive.labels.push_back(label);
            if (!disk.bsdName.empty()) byDisk[disk.bsdName] = out.size();
            out.push_back(drive);
        }
#ifdef ULTRACANVAS_DRIVES_HAS_DISKARBITRATION
        if (session) CFRelease(session);
#endif
    }
    return out;
}

bool SafelyRemove(const std::string& id, std::string& error) {
    @autoreleasepool {
        NSURL* url = [NSURL fileURLWithPath:@(id.c_str()) isDirectory:YES];
        if (![[NSFileManager defaultManager] fileExistsAtPath:url.path]) {
            error = Tr("The drive is no longer plugged in.");
            return false;
        }
        NSError* failure = nil;
        if ([[NSWorkspace sharedWorkspace] unmountAndEjectDeviceAtURL:url error:&failure]) return true;
        const std::string reason = failure ? ToUtf8(failure.localizedDescription) : std::string();
        // (macOS' own sentence, in the system's language, ends with its full stop.)
        error = reason.empty()
                        ? Tr("The drive could not be ejected. If a program still has a file open on it, close it and try again.")
                        : TrF("The drive could not be ejected: {0} If a program still has a file open on it, close it and "
                              "try again.", reason);
        return false;
    }
}

// ===== WHO HOLDS THE DRIVE =====

namespace {
    bool OnAnyMount(const std::string& path, const std::vector<std::string>& mountPoints) {
        if (path.empty() || path[0] != '/') return false;
        for (const std::string& point : mountPoints)
            if (PathIsOnMount(path, point, false)) return true;
        return false;
    }

    constexpr size_t kFilesPerHolder = 5;
} // namespace

std::vector<DriveHolder> ListHolders(const std::vector<std::string>& mountPoints, std::string& error) {
    std::vector<DriveHolder> out;
    const int capacity = proc_listallpids(nullptr, 0);
    if (capacity <= 0) {
        error = Tr("The programs using the drive could not be looked up.");
        return out;
    }
    std::vector<pid_t> pids(static_cast<size_t>(capacity) + 64);
    const int count = proc_listallpids(pids.data(), static_cast<int>(pids.size() * sizeof(pid_t)));
    if (count <= 0) {
        error = Tr("The programs using the drive could not be looked up.");
        return out;
    }
    pids.resize(static_cast<size_t>(count));
    const pid_t self = ::getpid();
    for (pid_t pid : pids) {
        if (pid <= 0) continue;
        DriveHolder holder;
        holder.pid = pid;
        std::set<std::string> seen;
        auto note = [&](const char* path) {
            if (!path || !OnAnyMount(path, mountPoints) || !seen.insert(path).second) return;
            if (holder.files.size() < kFilesPerHolder) holder.files.push_back(path);
        };

        char program[PROC_PIDPATHINFO_MAXSIZE] = {};
        if (proc_pidpath(pid, program, sizeof(program)) > 0) {
            holder.program = program;
            holder.runsFromDrive = OnAnyMount(holder.program, mountPoints);
        }
        // Another user's process answers none of these (EPERM): passed over.
        struct proc_vnodepathinfo folders{};
        if (proc_pidinfo(pid, PROC_PIDVNODEPATHINFO, 0, &folders, sizeof(folders)) == sizeof(folders)) {
            holder.workingFolder = OnAnyMount(folders.pvi_cdir.vip_path, mountPoints);
            if (holder.workingFolder) note(folders.pvi_cdir.vip_path);
        }
        const int fdBytes = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, nullptr, 0);
        if (fdBytes > 0) {
            std::vector<struct proc_fdinfo> fds(static_cast<size_t>(fdBytes) / sizeof(struct proc_fdinfo) + 16);
            const int got = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, fds.data(),
                                         static_cast<int>(fds.size() * sizeof(struct proc_fdinfo)));
            const size_t n = got > 0 ? static_cast<size_t>(got) / sizeof(struct proc_fdinfo) : 0;
            for (size_t i = 0; i < n && i < fds.size(); ++i) {
                if (fds[i].proc_fdtype != PROX_FDTYPE_VNODE) continue;
                struct vnode_fdinfowithpath info{};
                if (proc_pidfdinfo(pid, fds[i].proc_fd, PROC_PIDFDVNODEPATHINFO, &info, sizeof(info)) ==
                    sizeof(info))
                    note(info.pvip.vip_path);
            }
        }
        if (!holder.runsFromDrive && !holder.workingFolder && seen.empty()) continue;
        char name[2 * MAXCOMLEN + 1] = {};
        if (proc_name(pid, name, sizeof(name)) > 0) holder.name = name;
        if (holder.name.empty() && !holder.program.empty()) {
            const size_t slash = holder.program.find_last_of('/');
            holder.name = slash == std::string::npos ? holder.program : holder.program.substr(slash + 1);
        }
        @autoreleasepool {
            // An application by the name the Dock shows ("Microsoft Word").
            NSRunningApplication* app = [NSRunningApplication runningApplicationWithProcessIdentifier:pid];
            if (app.localizedName.length > 0) holder.name = ToUtf8(app.localizedName);
            holder.isSystemShell = [app.bundleIdentifier isEqualToString:@"com.apple.finder"];
        }
        if (holder.name.empty()) holder.name = std::to_string(pid);
        holder.isThisProcess = pid == self;
        // Root and the system's own accounts (_mdworker, _spotlight...) run
        // the daemons; a person's accounts start at 501.
        struct proc_bsdinfo owner{};
        if (proc_pidinfo(pid, PROC_PIDTBSDINFO, 0, &owner, sizeof(owner)) == sizeof(owner))
            holder.isService = owner.pbi_uid < 500 && owner.pbi_uid != ::getuid();
        out.push_back(holder);
    }
    return out;
}

// Signal 0 delivers nothing; it answers whether a signal would be allowed.
bool CanCloseHolder(int64_t pid) {
    const pid_t target = static_cast<pid_t>(pid);
    return target > 0 && target != ::getpid() && ::kill(target, 0) == 0;
}

// No elevated helper here (ElevatedFileOperations has no backend): what this
// process may not signal, nothing here closes.
bool CanCloseHolderAsAdministrator(int64_t) { return false; }

bool CloseHolder(int64_t pid, bool force, int waitMs, std::string& error) {
    const pid_t target = static_cast<pid_t>(pid);
    if (target == ::getpid()) {
        error = Tr("This program cannot close itself.");
        return false;
    }
    bool asked = false;
    @autoreleasepool {
        NSRunningApplication* app = [NSRunningApplication runningApplicationWithProcessIdentifier:target];
        if (app) {
            if ([app.bundleIdentifier isEqualToString:@"com.apple.finder"]) {
                error = Tr("The desktop's file manager is not closed - its windows on the drive are.");
                return false;
            }
            // As its Quit command: it may still ask to save.
            asked = force ? [app forceTerminate] : [app terminate];
        }
    }
    if (!asked && ::kill(target, force ? SIGKILL : SIGTERM) != 0) {
        if (errno == ESRCH) return true;
        error = errno == EPERM
                        ? Tr("The program belongs to another user, to the system or to an administrator, and cannot be closed from here.")
                        : Tr("The program could not be closed.");
        return false;
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(waitMs);
    for (;;) {
        if (::kill(target, 0) != 0 && errno == ESRCH) return true;
        if (std::chrono::steady_clock::now() >= deadline) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    error = force ? Tr("The program did not end.")
                  : Tr("The program is still running - it may be asking whether to save.");
    return false;
}

// Finder closes its windows on a drive that is unmounted.
int CloseFileManagerWindows(const std::vector<std::string>&) { return 0; }

// Root would see every process, but a desktop program is not run as root.
bool AdministratorWouldSeeMore() { return false; }

// ===== FORCE REMOVE =====

#ifdef ULTRACANVAS_DRIVES_HAS_DISKARBITRATION
namespace {
    // One DiskArbitration request, waited for: the answer arrives on the
    // session's queue.
    struct DiskRequest {
        dispatch_semaphore_t done = nullptr;
        bool ok = false;
        std::string reason;
    };

    void RequestDone(DADiskRef, DADissenterRef dissenter, void* context) {
        auto* request = static_cast<DiskRequest*>(context);
        request->ok = dissenter == nullptr;
        if (dissenter) {
            CFStringRef text = DADissenterGetStatusString(dissenter);
            if (text) request->reason = ToUtf8((__bridge NSString*)text);
        }
        dispatch_semaphore_signal(request->done);
    }

    constexpr int64_t kDiskRequestTimeoutNs = 120LL * 1000 * 1000 * 1000;   // a slow stick writing out

    bool Wait(DiskRequest& request) {
        if (dispatch_semaphore_wait(request.done, dispatch_time(DISPATCH_TIME_NOW, kDiskRequestTimeoutNs)) != 0) {
            request.ok = false;
            if (request.reason.empty()) request.reason = "timed out";
        }
        return request.ok;
    }

    bool UnmountWholeByForce(DADiskRef disk, std::string& reason) {
        DiskRequest request;
        request.done = dispatch_semaphore_create(0);
        DADiskUnmount(disk, kDADiskUnmountOptionWhole | kDADiskUnmountOptionForce, RequestDone, &request);
        const bool ok = Wait(request);
#if !(defined(__OBJC__) && __has_feature(objc_arc))
        dispatch_release(request.done);
#endif
        if (!ok) reason = request.reason;
        return ok;
    }
} // namespace

bool CanForceRemove() { return true; }

bool ForceRemove(const std::string& id, std::string& error) {
    @autoreleasepool {
        NSURL* url = [NSURL fileURLWithPath:@(id.c_str()) isDirectory:YES];
        if (![[NSFileManager defaultManager] fileExistsAtPath:url.path]) {
            error = Tr("The drive is no longer plugged in.");
            return false;
        }
        DASessionRef session = DASessionCreate(kCFAllocatorDefault);
        if (!session) {
            error = Tr("The drive could not be removed.");
            return false;
        }
        dispatch_queue_t queue = dispatch_queue_create("UltraCanvas.RemovableDrives", DISPATCH_QUEUE_SERIAL);
        DASessionSetDispatchQueue(session, queue);

        // The disk the volume is on (an APFS container's synthesized disk),
        // and the physical disk under it, which is what is ejected.
        std::string containerName, physicalName;
        if (DADiskRef volume = DADiskCreateFromVolumePath(kCFAllocatorDefault, session, (__bridge CFURLRef)url)) {
            if (DADiskRef whole = DADiskCopyWholeDisk(volume)) {
                const char* bsd = DADiskGetBSDName(whole);
                containerName = bsd ? bsd : "";
                CFRelease(whole);
            }
            CFRelease(volume);
        }
        physicalName = containerName.empty() ? "" : PhysicalWholeDisk(containerName);
        if (physicalName.empty()) physicalName = containerName;

        std::string reason;
        // Every volume, of the container and of the disk, taken away from
        // the programs holding them; what the system held is written first.
        // A disk with nothing mounted may answer with a dissent, so what
        // counts is whether the volume asked about is still mounted after.
        std::vector<std::string> disks;
        if (!containerName.empty()) disks.push_back(containerName);
        if (!physicalName.empty() && physicalName != containerName) disks.push_back(physicalName);
        for (const std::string& name : disks) {
            if (DADiskRef disk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, name.c_str())) {
                std::string why;
                if (!UnmountWholeByForce(disk, why) && reason.empty()) reason = why;
                CFRelease(disk);
            }
        }
        struct statfs mounted{};
        const bool stillMounted = ::statfs(id.c_str(), &mounted) == 0 &&
                                  std::strcmp(mounted.f_mntonname, id.c_str()) == 0;
        const bool ok = !physicalName.empty() && !stillMounted;
        if (ok) {
            if (DADiskRef disk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, physicalName.c_str())) {
                DiskRequest request;
                request.done = dispatch_semaphore_create(0);
                DADiskEject(disk, kDADiskEjectOptionDefault, RequestDone, &request);
                // Unmounted is what matters: a drive that cannot be ejected
                // (a card reader's slot) is safe to pull once nothing is mounted.
                Wait(request);
#if !(defined(__OBJC__) && __has_feature(objc_arc))
                dispatch_release(request.done);
#endif
                CFRelease(disk);
            }
        }
        DASessionSetDispatchQueue(session, nullptr);
        CFRelease(session);
#if !(defined(__OBJC__) && __has_feature(objc_arc))
        dispatch_release(queue);
#endif
        if (ok) return true;
        error = reason.empty() ? Tr("The drive could not be removed.")
                               : TrF("macOS did not let the drive be taken away: {0}", reason);
        return false;
    }
}
#else
bool CanForceRemove() { return false; }

bool ForceRemove(const std::string&, std::string& error) {
    error = Tr("This system cannot take a drive away from the programs still using it without "
               "losing data. Close them, then remove the drive.");
    return false;
}
#endif

} // namespace RemovableDrivesBackend
} // namespace UltraCanvas

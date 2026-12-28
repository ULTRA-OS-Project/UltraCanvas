// OS/Linux/UltraCanvasLinuxRemovableDrives.cpp
// The Linux backend of UltraCanvasRemovableDrives: UDisks2 on the system
// bus, which every desktop's file manager uses to mount and remove drives.
//
//   - List: the Drive objects that hang off a USB, SD/MMC or FireWire bus or
//     call themselves removable, with the Block objects that belong to them
//     (directly, or through an unlocked encrypted container) and those
//     blocks' mount points. A drive with a block mounted at /, /boot or
//     /usr is the system's own and is left out.
//   - SafelyRemove: Filesystem.Unmount on every mounted filesystem of the
//     drive (which writes out what the kernel still held), Encrypted.Lock on
//     every unlocked container, then Drive.PowerOff - or Eject for a disc or
//     a card reader that cannot power off. polkit lets the active local
//     session do all of it without a password.
//   - ListHolders: /proc - each process's open files (fd/), current folder
//     (cwd), program (exe) and mapped files (maps) - what fuser -m and lsof
//     read. Another user's processes cannot be looked into and are passed
//     over.
//   - CloseHolder: SIGTERM (SIGKILL when forced), then wait for it to go.
//   - No ForceRemove: a lazy unmount only hides the mount while the
//     programs keep writing to the device, so pulling it then loses data.
// Version: 1.2.0 - ListHolders (a system account's holder is a service), CloseHolder,
//                  CanCloseHolder; CanForceRemove, AdministratorWouldSeeMore and
//                  CanCloseHolderAsAdministrator are false,
//                  CloseFileManagerWindows 0
// Version: 1.1.0 - the reasons a drive is not removed, and the labels beside it, go through Tr
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "UltraCanvasRemovableDrivesBackend.h"
#include "UltraLocalisation/UltraLocalisation.h"

#if defined(__linux__) && !defined(__ANDROID__)

#include "UltraCanvasLinuxSystemBus.h"

#include <map>
#include <set>
#include <string>
#include <vector>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>
#include <dirent.h>
#include <sys/types.h>
#include <unistd.h>

namespace UltraCanvas {
namespace RemovableDrivesBackend {

namespace {

    using namespace LinuxSystemBus;

    const char* kUDisks = "org.freedesktop.UDisks2";
    const char* kUDisksPath = "/org/freedesktop/UDisks2";
    const char* kDrive = "org.freedesktop.UDisks2.Drive";
    const char* kBlock = "org.freedesktop.UDisks2.Block";
    const char* kFilesystem = "org.freedesktop.UDisks2.Filesystem";
    const char* kEncrypted = "org.freedesktop.UDisks2.Encrypted";
    constexpr int kUnmountTimeoutMs = 120000;   // a slow stick with much to write out

    struct DriveObject {
        std::string path;
        std::string vendor, model, bus;
        uint64_t size = 0;
        bool removable = false;
        bool canPowerOff = false;
        bool ejectable = false;
    };

    struct BlockObject {
        std::string path;
        std::string drive;              // the Drive it is on ("/" when none)
        std::string backing;            // CryptoBackingDevice: the encrypted block under it
        std::string label;
        std::vector<std::string> mountPoints;
        bool encrypted = false;         // an Encrypted container
        bool unlocked = false;          // ... with a cleartext device open
    };

    struct Tree {
        std::map<std::string, DriveObject> drives;
        std::vector<BlockObject> blocks;
    };

    std::string StringOf(GVariant* dict, const char* key) {
        const gchar* text = nullptr;
        if (g_variant_lookup(dict, key, "&s", &text) || g_variant_lookup(dict, key, "&o", &text)) {
            return text ? text : "";
        }
        return "";
    }

    bool BoolOf(GVariant* dict, const char* key) {
        gboolean value = FALSE;
        return g_variant_lookup(dict, key, "b", &value) && value;
    }

    // a{sa{sv}} interfaces -> the one named, or nullptr (to unref).
    GVariant* Interface(GVariant* interfaces, const char* name) {
        return g_variant_lookup_value(interfaces, name, G_VARIANT_TYPE("a{sv}"));
    }

    bool ReadTree(Tree& tree, std::string& error) {
        GVariant* reply = Call(kUDisks, kUDisksPath, "org.freedesktop.DBus.ObjectManager", "GetManagedObjects",
                               nullptr, G_VARIANT_TYPE("(a{oa{sa{sv}}})"), error);
        if (!reply) {
            error = TrF("UDisks does not answer ({0}).", error);
            return false;
        }
        GVariant* objects = g_variant_get_child_value(reply, 0);
        GVariantIter iter;
        g_variant_iter_init(&iter, objects);
        const gchar* path = nullptr;
        GVariant* interfaces = nullptr;
        while (g_variant_iter_loop(&iter, "{&o@a{sa{sv}}}", &path, &interfaces)) {
            if (GVariant* drive = Interface(interfaces, kDrive)) {
                DriveObject entry;
                entry.path = path;
                entry.vendor = StringOf(drive, "Vendor");
                entry.model = StringOf(drive, "Model");
                entry.bus = StringOf(drive, "ConnectionBus");
                guint64 size = 0;
                if (g_variant_lookup(drive, "Size", "t", &size)) entry.size = size;
                entry.removable = BoolOf(drive, "Removable") || BoolOf(drive, "MediaRemovable");
                entry.canPowerOff = BoolOf(drive, "CanPowerOff");
                entry.ejectable = BoolOf(drive, "Ejectable");
                tree.drives[entry.path] = entry;
                g_variant_unref(drive);
            }
            if (GVariant* block = Interface(interfaces, kBlock)) {
                BlockObject entry;
                entry.path = path;
                entry.drive = StringOf(block, "Drive");
                entry.backing = StringOf(block, "CryptoBackingDevice");
                entry.label = StringOf(block, "IdLabel");
                g_variant_unref(block);
                if (GVariant* filesystem = Interface(interfaces, kFilesystem)) {
                    GVariant* points = g_variant_lookup_value(filesystem, "MountPoints", G_VARIANT_TYPE("aay"));
                    if (points) {
                        const gsize count = g_variant_n_children(points);
                        for (gsize i = 0; i < count; ++i) {
                            GVariant* point = g_variant_get_child_value(points, i);
                            std::string text = BytesToString(point);
                            while (!text.empty() && text.back() == '\0') text.pop_back();
                            if (!text.empty()) entry.mountPoints.push_back(text);
                            g_variant_unref(point);
                        }
                        g_variant_unref(points);
                    }
                    g_variant_unref(filesystem);
                }
                if (GVariant* encrypted = Interface(interfaces, kEncrypted)) {
                    entry.encrypted = true;
                    const std::string cleartext = StringOf(encrypted, "CleartextDevice");
                    entry.unlocked = !cleartext.empty() && cleartext != "/";
                    g_variant_unref(encrypted);
                }
                tree.blocks.push_back(entry);
            }
        }
        g_variant_unref(objects);
        g_variant_unref(reply);
        return true;
    }

    // The drive a block is on, following an unlocked container down to the
    // encrypted block that holds it.
    std::string DriveOf(const Tree& tree, const BlockObject& block) {
        if (!block.drive.empty() && block.drive != "/") return block.drive;
        if (block.backing.empty() || block.backing == "/") return "";
        for (const BlockObject& other : tree.blocks) {
            if (other.path == block.backing) return DriveOf(tree, other);
        }
        return "";
    }

    std::string BusName(const std::string& bus) {
        if (bus == "usb") return "USB";
        if (bus == "sdio") return TrC("drive connection", "SD card");
        if (bus == "ieee1394") return "FireWire";
        return "";
    }

    bool IsSystemMount(const std::string& point) {
        return point == "/" || point == "/boot" || point == "/boot/efi" || point == "/usr" || point == "/var" ||
               point == "/home";
    }

    bool Removable(const DriveObject& drive) {
        return drive.removable || !BusName(drive.bus).empty();
    }

} // namespace

std::string BackendName() { return "udisks2"; }

std::vector<RemovableDrive> List(std::string& error) {
    std::vector<RemovableDrive> out;
    Tree tree;
    if (!ReadTree(tree, error)) return out;
    std::set<std::string> system;
    for (const BlockObject& block : tree.blocks) {
        for (const std::string& point : block.mountPoints) {
            if (IsSystemMount(point)) system.insert(DriveOf(tree, block));
        }
    }
    for (const auto& [path, drive] : tree.drives) {
        if (!Removable(drive) || system.count(path)) continue;
        RemovableDrive entry;
        entry.id = path;
        entry.name = drive.vendor.empty() ? drive.model
                     : drive.model.empty() ? drive.vendor
                                           : drive.vendor + " " + drive.model;
        entry.bus = BusName(drive.bus);
        entry.sizeBytes = drive.size;
        for (const BlockObject& block : tree.blocks) {
            if (DriveOf(tree, block) != path) continue;
            for (const std::string& point : block.mountPoints) {
                entry.mountPoints.push_back(point);
                entry.labels.push_back(block.label);
            }
        }
        out.push_back(entry);
    }
    return out;
}

bool SafelyRemove(const std::string& id, std::string& error) {
    Tree tree;
    if (!ReadTree(tree, error)) return false;
    auto found = tree.drives.find(id);
    if (found == tree.drives.end()) {
        error = Tr("The drive is no longer plugged in.");
        return false;
    }
    const DriveObject& drive = found->second;

    // 1. Unmount every filesystem on it, the cleartext ones included.
    for (const BlockObject& block : tree.blocks) {
        if (block.mountPoints.empty() || DriveOf(tree, block) != id) continue;
        GVariantBuilder options;
        g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
        if (!CallVoid(kUDisks, block.path, kFilesystem, "Unmount", g_variant_new("(a{sv})", &options), error,
                      kUnmountTimeoutMs)) {
            const std::string where = block.mountPoints.front();
            if (error.find("busy") != std::string::npos || error.find("Busy") != std::string::npos) {
                error = TrF("A program still has a file open on {0}. Close it and try again.", where);
            } else {
                error = TrF("Could not unmount {0}: {1}", where, error);
            }
            return false;
        }
    }
    // 2. Lock what was unlocked.
    for (const BlockObject& block : tree.blocks) {
        if (!block.encrypted || !block.unlocked || DriveOf(tree, block) != id) continue;
        GVariantBuilder options;
        g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
        if (!CallVoid(kUDisks, block.path, kEncrypted, "Lock", g_variant_new("(a{sv})", &options), error)) {
            error = TrF("Could not lock the encrypted volume: {0}", error);
            return false;
        }
    }
    // 3. Power it off - or eject it. Everything is written out by now, so
    //    a drive that can do neither is still safe to pull.
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
    std::string ignored;
    if (drive.canPowerOff) {
        CallVoid(kUDisks, id, kDrive, "PowerOff", g_variant_new("(a{sv})", &options), ignored, kUnmountTimeoutMs);
    } else if (drive.ejectable) {
        CallVoid(kUDisks, id, kDrive, "Eject", g_variant_new("(a{sv})", &options), ignored, kUnmountTimeoutMs);
    } else {
        g_variant_builder_clear(&options);
    }
    error.clear();
    return true;
}

// ===== WHO HOLDS THE DRIVE =====

namespace {
    // The target of a /proc symlink; empty when it cannot be read (another
    // user's process, a process that just ended).
    std::string ReadLink(const std::string& path) {
        char buffer[4096];
        const ssize_t length = ::readlink(path.c_str(), buffer, sizeof(buffer) - 1);
        if (length <= 0) return std::string();
        std::string target(buffer, static_cast<size_t>(length));
        // A file deleted while it is open still holds the drive.
        const char* deleted = " (deleted)";
        if (target.size() > std::strlen(deleted) &&
            target.compare(target.size() - std::strlen(deleted), std::string::npos, deleted) == 0)
            target.resize(target.size() - std::strlen(deleted));
        return target;
    }

    bool OnAnyMount(const std::string& path, const std::vector<std::string>& mountPoints) {
        if (path.empty() || path[0] != '/') return false;   // "socket:[123]", "pipe:", "anon_inode:"
        for (const std::string& point : mountPoints)
            if (PathIsOnMount(path, point, false)) return true;
        return false;
    }

    std::string BaseName(const std::string& path) {
        const size_t slash = path.find_last_of('/');
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }

    // The process's name: comm, unless the kernel cut it at 15 characters
    // ("gnome-terminal-"), then the program file's name.
    std::string ProcessName(const std::string& procDir, const std::string& program) {
        std::ifstream in(procDir + "/comm");
        std::string comm;
        std::getline(in, comm);
        if ((comm.empty() || comm.size() >= 15) && !program.empty()) return BaseName(program);
        return comm;
    }

    // A zombie has ended: only its parent has still to collect it.
    // A system service: run by a system account (below uid 1000: root, and
    // the daemons' own accounts), and either another account than this
    // process's or in systemd's system slice (or init itself) rather than a
    // person's session. A person's programs are neither - nor, on a CI
    // runner that systemd starts, are its own (an ordinary account).
    bool IsSystemService(const std::string& procDir) {
        long uid = -1;
        {
            std::ifstream status(procDir + "/status");
            std::string line;
            while (std::getline(status, line))
                if (line.rfind("Uid:", 0) == 0) {
                    uid = std::strtol(line.c_str() + 4, nullptr, 10);
                    break;
                }
        }
        if (uid < 0 || uid >= 1000) return false;
        if (uid != static_cast<long>(::getuid())) return true;
        std::ifstream cgroup(procDir + "/cgroup");
        std::string line;
        while (std::getline(cgroup, line))
            if (line.find("/system.slice") != std::string::npos || line.find("/init.scope") != std::string::npos)
                return true;
        return false;
    }

    bool ProcessGone(pid_t pid) {
        if (::kill(pid, 0) != 0 && errno == ESRCH) return true;
        std::ifstream in("/proc/" + std::to_string(pid) + "/stat");
        std::string line;
        if (!std::getline(in, line)) return true;
        const size_t close = line.rfind(')');
        return close != std::string::npos && close + 2 < line.size() && line[close + 2] == 'Z';
    }

    constexpr size_t kFilesPerHolder = 5;
} // namespace

std::vector<DriveHolder> ListHolders(const std::vector<std::string>& mountPoints, std::string& error) {
    (void)error;
    std::vector<DriveHolder> out;
    DIR* proc = ::opendir("/proc");
    if (!proc) {
        error = Tr("The programs using the drive could not be looked up.");
        return out;
    }
    const pid_t self = ::getpid();
    while (dirent* entry = ::readdir(proc)) {
        char* end = nullptr;
        const long pid = std::strtol(entry->d_name, &end, 10);
        if (pid <= 0 || !end || *end != '\0') continue;
        const std::string dir = std::string("/proc/") + entry->d_name;

        DriveHolder holder;
        holder.pid = pid;
        holder.program = ReadLink(dir + "/exe");
        holder.runsFromDrive = OnAnyMount(holder.program, mountPoints);
        const std::string cwd = ReadLink(dir + "/cwd");
        holder.workingFolder = OnAnyMount(cwd, mountPoints);
        std::set<std::string> seen;
        auto note = [&](const std::string& path) {
            if (!OnAnyMount(path, mountPoints) || !seen.insert(path).second) return;
            if (holder.files.size() < kFilesPerHolder) holder.files.push_back(path);
        };
        if (holder.workingFolder) note(cwd);
        if (DIR* fds = ::opendir((dir + "/fd").c_str())) {
            while (dirent* fd = ::readdir(fds)) {
                if (fd->d_name[0] == '.') continue;
                note(ReadLink(dir + "/fd/" + fd->d_name));
            }
            ::closedir(fds);
        }
        // Files mapped into memory - a library, or a database - hold the
        // drive as an open file does.
        {
            std::ifstream maps(dir + "/maps");
            std::string line;
            while (std::getline(maps, line)) {
                const size_t slash = line.find('/');
                if (slash == std::string::npos) continue;
                std::string path = line.substr(slash);
                const char* deleted = " (deleted)";
                if (path.size() > std::strlen(deleted) &&
                    path.compare(path.size() - std::strlen(deleted), std::string::npos, deleted) == 0)
                    path.resize(path.size() - std::strlen(deleted));
                note(path);
            }
        }
        if (!holder.runsFromDrive && !holder.workingFolder && seen.empty()) continue;
        holder.name = ProcessName(dir, holder.program);
        if (holder.name.empty()) holder.name = entry->d_name;
        holder.isThisProcess = pid == self;
        holder.isService = IsSystemService(dir);
        out.push_back(holder);
    }
    ::closedir(proc);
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
    if (::kill(target, force ? SIGKILL : SIGTERM) != 0) {
        if (errno == ESRCH) return true;   // already gone
        error = errno == EPERM
                        ? Tr("The program belongs to another user, to the system or to an administrator, and cannot be closed from here.")
                        : Tr("The program could not be closed.");
        return false;
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(waitMs);
    for (;;) {
        if (ProcessGone(target)) return true;
        if (std::chrono::steady_clock::now() >= deadline) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    error = force ? Tr("The program did not end.")
                  : Tr("The program is still running - it may be asking whether to save.");
    return false;
}

// The file managers of a Linux desktop (GIO's) leave a drive's folders on
// their own when it is about to be unmounted.
int CloseFileManagerWindows(const std::vector<std::string>&) { return 0; }

// Root would see every process, but a desktop program is not run as root.
bool AdministratorWouldSeeMore() { return false; }

bool CanForceRemove() { return false; }

bool ForceRemove(const std::string&, std::string& error) {
    // UDisks2's "force" is a lazy unmount: the mount disappears, the programs
    // go on writing to the device, and pulling it then loses what they wrote.
    error = Tr("This system cannot take a drive away from the programs still using it without "
               "losing data. Close them, then remove the drive.");
    return false;
}

} // namespace RemovableDrivesBackend
} // namespace UltraCanvas

#endif // __linux__ && !__ANDROID__

// OS/MSWindows/UltraCanvasWindowsRemovableDrives.cpp
// The Windows backend of UltraCanvasRemovableDrives - what the notification
// area's "Safely Remove Hardware" does.
//
//   - List: the disks SetupAPI lists (GUID_DEVINTERFACE_DISK) whose bus is
//     USB, SD, MMC or FireWire, or whose media is removable, and the drive
//     letters on each - a letter belongs to a disk when
//     IOCTL_STORAGE_GET_DEVICE_NUMBER answers the same number for both.
//     Only removable and fixed letters are opened: optical drives and
//     network mappings are never touched, so nothing spins up or waits out
//     a timeout. The disk holding the Windows directory is never listed.
//   - SafelyRemove: each of the disk's volumes is flushed, then
//     CM_Request_Device_Eject on the disk's parent - the USB mass-storage
//     device or the card reader, the node Windows ejects. Windows refuses
//     ("vetoes") while a program has a file open there, and the error says
//     which program where Windows names it.
//   - ListHolders: the system's handle table (NtQuerySystemInformation,
//     what Sysinternals' handle.exe reads): every file handle of a process
//     this user may look into is copied over and asked its path; one on the
//     drive makes its process a holder. A program started from the drive is
//     one too. Not elevated, that is the user's own programs only; elevated,
//     the debug privilege is switched on for the scan, so other users'
//     programs and the services are looked into as well (protected ones -
//     some virus scanners - never are). Asking a handle can hang (a pipe
//     with a read waiting), so the handles are asked on helper threads, and
//     a helper that stops answering is left behind and another carries on
//     after the handle it hangs on.
//   - CloseHolder: WM_CLOSE to the program's windows, as its close box
//     would; forced, TerminateProcess. Never a process Windows cannot run
//     without (IsProcessCritical: winlogon, csrss, lsass...), and never
//     Explorer, which is the taskbar
//     and the desktop too: CloseFileManagerWindows closes the Explorer
//     windows showing the drive instead (the shell's window list,
//     IShellWindows, and each one's Quit).
//   - ForceRemove: each volume written out, locked if it can be, dismounted
//     anyway - the handles programs hold on it go dead - then ejected as
//     SafelyRemove ejects.
// Version: 1.2.1 - a program's account also from the session manager (WTSEnumerateProcessesW) when its
//                  token is not readable; CanCloseHolder refuses a system account not this process's
//                  own, and both CanClose* refuse a program whose account is not known
// Version: 1.2.0 - ListHolders (with the debug privilege when elevated; a session-0 holder, or one
//                  under a system account not this process's own, is a service),
//                  AdministratorWouldSeeMore, CanCloseHolder, CanCloseHolderAsAdministrator,
//                  CloseHolder (never a critical process), ForceRemove
// Version: 1.1.0 - the reasons a drive is not removed, and the labels beside it, go through Tr
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0A00
#  undef _WIN32_WINNT
#  define _WIN32_WINNT 0x0A00
#endif

#include "UltraCanvasRemovableDrivesBackend.h"
#include "UltraCanvasElevatedFileOperations.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <windows.h>
#include <winioctl.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <tlhelp32.h>   // CreateToolhelp32Snapshot: the running programs
#include <wtsapi32.h>   // WTSEnumerateProcessesW: any program's account (loaded at run time)
#include <exdisp.h>     // IShellWindows, IWebBrowser2: Explorer's windows
#include <shlwapi.h>    // PathCreateFromUrlW

namespace UltraCanvas {
namespace RemovableDrivesBackend {

namespace {

    // GUID_DEVINTERFACE_DISK, spelled out: <ntddstor.h> is not in every SDK
    // the build meets.
    const GUID kDiskInterface = {0x53f56307, 0xb6bf, 0x11d0, {0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b}};

    std::string WideToUtf8(const wchar_t* text) {
        if (!text || !*text) return std::string();
        const int length = ::WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
        if (length <= 1) return std::string();
        std::string out(static_cast<size_t>(length - 1), '\0');
        ::WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), length, nullptr, nullptr);
        return out;
    }

    std::wstring Utf8ToWide(const std::string& text) {
        if (text.empty()) return std::wstring();
        const int length = ::MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        std::wstring out(static_cast<size_t>(length > 0 ? length : 0), L'\0');
        if (length > 0) {
            ::MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length);
        }
        return out;
    }

    std::string Trim(std::string text) {
        while (!text.empty() && (text.back() == ' ' || text.back() == '\0')) text.pop_back();
        size_t start = 0;
        while (start < text.size() && text[start] == ' ') ++start;
        return text.substr(start);
    }

    // The storage device number of an open disk or volume; -1 when it has none.
    long DeviceNumberOf(HANDLE handle) {
        STORAGE_DEVICE_NUMBER number{};
        DWORD returned = 0;
        if (!::DeviceIoControl(handle, IOCTL_STORAGE_GET_DEVICE_NUMBER, nullptr, 0, &number, sizeof(number),
                               &returned, nullptr)) {
            return -1;
        }
        return number.DeviceType == FILE_DEVICE_DISK ? static_cast<long>(number.DeviceNumber) : -1;
    }

    struct Disk {
        DEVINST devInst = 0;
        std::string instanceId;
        long number = -1;
        STORAGE_BUS_TYPE bus = BusTypeUnknown;
        bool removableMedia = false;
        std::string name;
    };

    void ReadDescriptor(HANDLE handle, Disk& disk) {
        STORAGE_PROPERTY_QUERY query{};
        query.PropertyId = StorageDeviceProperty;
        query.QueryType = PropertyStandardQuery;
        std::vector<BYTE> buffer(1024);
        DWORD returned = 0;
        if (!::DeviceIoControl(handle, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), buffer.data(),
                               static_cast<DWORD>(buffer.size()), &returned, nullptr) ||
            returned < sizeof(STORAGE_DEVICE_DESCRIPTOR)) {
            return;
        }
        const auto* descriptor = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(buffer.data());
        disk.bus = descriptor->BusType;
        disk.removableMedia = descriptor->RemovableMedia != FALSE;
        auto field = [&](DWORD offset) {
            if (offset == 0 || offset >= returned) return std::string();
            return Trim(reinterpret_cast<const char*>(buffer.data() + offset));
        };
        const std::string vendor = field(descriptor->VendorIdOffset);
        const std::string product = field(descriptor->ProductIdOffset);
        disk.name = vendor.empty() ? product : product.empty() ? vendor : vendor + " " + product;
    }

    std::vector<Disk> ListDisks() {
        std::vector<Disk> disks;
        HDEVINFO set = ::SetupDiGetClassDevsW(&kDiskInterface, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (set == INVALID_HANDLE_VALUE) return disks;
        SP_DEVICE_INTERFACE_DATA interfaceData{};
        interfaceData.cbSize = sizeof(interfaceData);
        for (DWORD index = 0; ::SetupDiEnumDeviceInterfaces(set, nullptr, &kDiskInterface, index, &interfaceData);
             ++index) {
            DWORD needed = 0;
            ::SetupDiGetDeviceInterfaceDetailW(set, &interfaceData, nullptr, 0, &needed, nullptr);
            if (needed == 0) continue;
            std::vector<BYTE> detailBuffer(needed);
            auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(detailBuffer.data());
            detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
            SP_DEVINFO_DATA deviceData{};
            deviceData.cbSize = sizeof(deviceData);
            if (!::SetupDiGetDeviceInterfaceDetailW(set, &interfaceData, detail, needed, nullptr, &deviceData)) {
                continue;
            }
            Disk disk;
            disk.devInst = deviceData.DevInst;
            wchar_t instanceId[MAX_DEVICE_ID_LEN] = {};
            if (::CM_Get_Device_IDW(deviceData.DevInst, instanceId, MAX_DEVICE_ID_LEN, 0) == CR_SUCCESS) {
                disk.instanceId = WideToUtf8(instanceId);
            }
            // No access asked: the ioctls used here need none, and a disk
            // another program holds open still answers.
            HANDLE handle = ::CreateFileW(detail->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                          OPEN_EXISTING, 0, nullptr);
            if (handle != INVALID_HANDLE_VALUE) {
                disk.number = DeviceNumberOf(handle);
                ReadDescriptor(handle, disk);
                ::CloseHandle(handle);
            }
            if (!disk.instanceId.empty()) disks.push_back(disk);
        }
        ::SetupDiDestroyDeviceInfoList(set);
        return disks;
    }

    struct Letter {
        wchar_t letter = L'C';
        long number = -1;
        std::string label;
        uint64_t size = 0;
    };

    std::vector<Letter> ListLetters() {
        std::vector<Letter> letters;
        const DWORD mask = ::GetLogicalDrives();
        for (int i = 0; i < 26; ++i) {
            if (!(mask & (1u << i))) continue;
            Letter entry;
            entry.letter = static_cast<wchar_t>(L'A' + i);
            const std::wstring root = std::wstring(1, entry.letter) + L":\\";
            const UINT type = ::GetDriveTypeW(root.c_str());
            if (type != DRIVE_REMOVABLE && type != DRIVE_FIXED) continue;
            const std::wstring device = L"\\\\.\\" + std::wstring(1, entry.letter) + L":";
            HANDLE handle = ::CreateFileW(device.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                          OPEN_EXISTING, 0, nullptr);
            if (handle == INVALID_HANDLE_VALUE) continue;
            entry.number = DeviceNumberOf(handle);
            ::CloseHandle(handle);
            wchar_t label[MAX_PATH + 1] = {};
            if (::GetVolumeInformationW(root.c_str(), label, MAX_PATH + 1, nullptr, nullptr, nullptr, nullptr, 0)) {
                entry.label = WideToUtf8(label);
            }
            ULARGE_INTEGER total{};
            if (::GetDiskFreeSpaceExW(root.c_str(), nullptr, &total, nullptr)) entry.size = total.QuadPart;
            letters.push_back(entry);
        }
        return letters;
    }

    long SystemDiskNumber() {
        wchar_t windows[MAX_PATH] = {};
        if (::GetWindowsDirectoryW(windows, MAX_PATH) == 0 || windows[0] == 0) return -1;
        const std::wstring device = L"\\\\.\\" + std::wstring(1, windows[0]) + L":";
        HANDLE handle = ::CreateFileW(device.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                      0, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return -1;
        const long number = DeviceNumberOf(handle);
        ::CloseHandle(handle);
        return number;
    }

    std::string BusName(STORAGE_BUS_TYPE bus) {
        switch (bus) {
            case BusTypeUsb:  return "USB";
            case BusTypeSd:   return TrC("drive connection", "SD card");
            case BusTypeMmc:  return TrC("drive connection", "SD card");
            case BusType1394: return "FireWire";
            default:          return "";
        }
    }

    bool Removable(const Disk& disk) {
        return disk.removableMedia || !BusName(disk.bus).empty();
    }

    // Write out what Windows still holds for a volume; best effort - the
    // eject request flushes too, but a volume flushed first is ready sooner.
    void FlushVolume(wchar_t letter) {
        const std::wstring device = L"\\\\.\\" + std::wstring(1, letter) + L":";
        HANDLE handle = ::CreateFileW(device.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                      nullptr, OPEN_EXISTING, 0, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return;
        ::FlushFileBuffers(handle);
        ::CloseHandle(handle);
    }

} // namespace

namespace {
    // CM_Request_Device_Eject on the disk's removable parent, asked a few
    // times; the veto explained in `error`.
    bool EjectDisk(DEVINST disk, std::string& error);
} // namespace

std::string BackendName() { return "win32"; }

std::vector<RemovableDrive> List(std::string& error) {
    (void)error;
    std::vector<RemovableDrive> out;
    const long systemDisk = SystemDiskNumber();
    const std::vector<Letter> letters = ListLetters();
    for (const Disk& disk : ListDisks()) {
        if (!Removable(disk) || (disk.number >= 0 && disk.number == systemDisk)) continue;
        RemovableDrive drive;
        drive.id = disk.instanceId;
        drive.name = disk.name;
        drive.bus = BusName(disk.bus);
        for (const Letter& letter : letters) {
            if (disk.number < 0 || letter.number != disk.number) continue;
            drive.mountPoints.push_back(WideToUtf8((std::wstring(1, letter.letter) + L":\\").c_str()));
            drive.labels.push_back(letter.label);
            drive.sizeBytes += letter.size;
        }
        out.push_back(drive);
    }
    return out;
}

bool SafelyRemove(const std::string& id, std::string& error) {
    std::wstring instance = Utf8ToWide(id);
    DEVINST disk = 0;
    if (::CM_Locate_DevNodeW(&disk, instance.data(), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) {
        error = Tr("The drive is no longer plugged in.");
        return false;
    }
    // Flush its volumes first.
    long number = -1;
    for (const Disk& entry : ListDisks()) {
        if (entry.instanceId == id) number = entry.number;
    }
    if (number >= 0) {
        for (const Letter& letter : ListLetters()) {
            if (letter.number == number) FlushVolume(letter.letter);
        }
    }
    return EjectDisk(disk, error);
}

namespace {
bool EjectDisk(DEVINST disk, std::string& error) {
    // The parent is what Windows ejects (the USB mass-storage device, the
    // card reader); the disk itself where it has no removable parent.
    DEVINST parent = 0;
    const DEVINST targets[2] = {::CM_Get_Parent(&parent, disk, 0) == CR_SUCCESS ? parent : disk, disk};
    PNP_VETO_TYPE veto = PNP_VetoTypeUnknown;
    wchar_t vetoName[MAX_PATH] = {};
    for (DEVINST target : targets) {
        // Windows sometimes refuses the first request while it finishes
        // writing; it is asked a few times.
        for (int attempt = 0; attempt < 3; ++attempt) {
            veto = PNP_VetoTypeUnknown;
            vetoName[0] = 0;
            const CONFIGRET result = ::CM_Request_Device_EjectW(target, &veto, vetoName, MAX_PATH, 0);
            if (result == CR_SUCCESS && veto == PNP_VetoTypeUnknown) return true;
            ::Sleep(300);
        }
    }
    const std::string who = WideToUtf8(vetoName);
    if (veto == PNP_VetoOutstandingOpen || veto == PNP_VetoDevice || veto == PNP_VetoLegacyDevice) {
        // (A device path says nothing to a person: only a program's name is named.)
        error = who.empty() || who.find('\\') != std::string::npos
                        ? Tr("A program still has a file open on the drive. Close it and try again.")
                        : TrF("A program still has a file open on the drive ({0}). Close it and try again.", who);
    } else {
        error = who.empty() ? Tr("Windows did not let the drive be removed.")
                            : TrF("Windows did not let the drive be removed ({0}).", who);
    }
    return false;
}
} // namespace

// ===== WHO HOLDS THE DRIVE =====

namespace {
    // NtQuerySystemInformation's SystemExtendedHandleInformation (64): one
    // entry per handle in the system. Declared here, as handle.exe and
    // Process Hacker do - the SDK keeps it to the DDK.
    struct HandleEntry {
        PVOID object;
        ULONG_PTR processId;
        ULONG_PTR handleValue;
        ULONG grantedAccess;
        USHORT creatorBackTraceIndex;
        USHORT objectTypeIndex;
        ULONG handleAttributes;
        ULONG reserved;
    };
    struct HandleTable {
        ULONG_PTR count;
        ULONG_PTR reserved;
        HandleEntry handles[1];
    };
    using NtQuerySystemInformationFn = LONG(NTAPI*)(ULONG, PVOID, ULONG, PULONG);
    constexpr ULONG kSystemExtendedHandleInformation = 64;
    constexpr LONG kStatusInfoLengthMismatch = static_cast<LONG>(0xC0000004L);

    bool ReadHandleTable(std::vector<BYTE>& buffer) {
        HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll");
        auto query = ntdll ? reinterpret_cast<NtQuerySystemInformationFn>(reinterpret_cast<void*>(
                                     ::GetProcAddress(ntdll, "NtQuerySystemInformation")))
                           : nullptr;
        if (!query) return false;
        ULONG size = 4u << 20;
        for (int attempt = 0; attempt < 8; ++attempt) {
            buffer.assign(size, 0);
            ULONG needed = 0;
            const LONG status = query(kSystemExtendedHandleInformation, buffer.data(), size, &needed);
            if (status >= 0) return buffer.size() >= sizeof(HandleTable);
            if (status != kStatusInfoLengthMismatch) return false;
            // The table grows while it is read: more room than it asked for.
            size = std::max<ULONG>(needed + (1u << 20), size * 2);
        }
        return false;
    }

    // "\\?\E:\x" -> "E:\x", "\\?\UNC\server\share" -> "\\server\share".
    std::string DosPath(const std::wstring& path) {
        std::wstring p = path;
        if (p.rfind(L"\\\\?\\UNC\\", 0) == 0) p = L"\\\\" + p.substr(8);
        else if (p.rfind(L"\\\\?\\", 0) == 0) p = p.substr(4);
        return WideToUtf8(p.c_str());
    }

    // The path of an open file handle of this process; empty for anything
    // but a file on a disk (pipes, consoles, sockets are not asked further).
    std::string PathOfHandle(HANDLE handle) {
        if (::GetFileType(handle) != FILE_TYPE_DISK) return std::string();
        std::vector<wchar_t> buffer(1024);
        DWORD length = ::GetFinalPathNameByHandleW(handle, buffer.data(), static_cast<DWORD>(buffer.size()),
                                                   FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        if (length >= buffer.size()) {
            buffer.resize(length + 1);
            length = ::GetFinalPathNameByHandleW(handle, buffer.data(), static_cast<DWORD>(buffer.size()),
                                                 FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        }
        if (length == 0 || length >= buffer.size()) return std::string();
        return DosPath(std::wstring(buffer.data(), length));
    }

    bool OnAnyMount(const std::string& path, const std::vector<std::string>& mountPoints) {
        if (path.empty()) return false;
        for (const std::string& point : mountPoints)
            if (PathIsOnMount(path, point, true)) return true;
        return false;
    }

    // The type index the system gives file objects: read off a handle this
    // process opens for the purpose. 0 when it cannot be found.
    USHORT FileTypeIndex(const HandleTable* table, HANDLE probe) {
        const ULONG_PTR self = ::GetCurrentProcessId();
        for (ULONG_PTR i = 0; i < table->count; ++i) {
            const HandleEntry& e = table->handles[i];
            if (e.processId == self && e.handleValue == reinterpret_cast<ULONG_PTR>(probe))
                return e.objectTypeIndex;
        }
        return 0;
    }

    // The program's own description ("Microsoft Word") from its version
    // resource; empty without one. version.dll is loaded when asked, so the
    // library links no more than it did.
    std::string FileDescription(const std::wstring& program) {
        using SizeFn = DWORD(WINAPI*)(LPCWSTR, LPDWORD);
        using InfoFn = BOOL(WINAPI*)(LPCWSTR, DWORD, DWORD, LPVOID);
        using QueryFn = BOOL(WINAPI*)(LPCVOID, LPCWSTR, LPVOID*, PUINT);
        static HMODULE dll = ::LoadLibraryExW(L"version.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!dll || program.empty()) return std::string();
        auto sizeOf = reinterpret_cast<SizeFn>(reinterpret_cast<void*>(::GetProcAddress(dll, "GetFileVersionInfoSizeW")));
        auto infoOf = reinterpret_cast<InfoFn>(reinterpret_cast<void*>(::GetProcAddress(dll, "GetFileVersionInfoW")));
        auto query = reinterpret_cast<QueryFn>(reinterpret_cast<void*>(::GetProcAddress(dll, "VerQueryValueW")));
        if (!sizeOf || !infoOf || !query) return std::string();
        DWORD ignored = 0;
        const DWORD size = sizeOf(program.c_str(), &ignored);
        if (size == 0) return std::string();
        std::vector<BYTE> data(size);
        if (!infoOf(program.c_str(), 0, size, data.data())) return std::string();
        struct Translation { WORD language, codePage; };
        Translation* translations = nullptr;
        UINT length = 0;
        if (!query(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<LPVOID*>(&translations), &length) ||
            length < sizeof(Translation))
            return std::string();
        wchar_t key[64];
        swprintf(key, 64, L"\\StringFileInfo\\%04x%04x\\FileDescription",
                 translations[0].language, translations[0].codePage);
        wchar_t* text = nullptr;
        if (!query(data.data(), key, reinterpret_cast<LPVOID*>(&text), &length) || !text || length == 0)
            return std::string();
        return Trim(WideToUtf8(text));
    }

    // explorer.exe - the file manager, and the taskbar and desktop as well.
    bool IsExplorer(const std::string& program) {
        const size_t slash = program.find_last_of("\\/");
        const std::string name = slash == std::string::npos ? program : program.substr(slash + 1);
        return _stricmp(name.c_str(), "explorer.exe") == 0;
    }

    // The handles still to ask, and what was found, shared by the helper
    // threads (a helper left behind on a hanging handle may outlive the call).
    struct HolderScan {
        std::mutex mutex;
        std::condition_variable progressed;
        std::vector<std::pair<DWORD, ULONG_PTR>> work;   // (process id, handle value)
        size_t next = 0;
        size_t finished = 0;                             // handles asked to the end
        std::map<DWORD, HANDLE> processes;               // opened for PROCESS_DUP_HANDLE
        std::set<DWORD> unopenable;
        std::map<DWORD, std::vector<std::string>> found; // paths on the drive, per process
        std::vector<std::string> mountPoints;
        std::chrono::steady_clock::time_point lastProgress = std::chrono::steady_clock::now();
        int helpers = 0;                                 // running helpers
        bool abandoned = false;                          // a helper was left behind
    };

    void ScanHandles(std::shared_ptr<HolderScan> scan) {
        const DWORD self = ::GetCurrentProcessId();
        for (;;) {
            DWORD pid = 0;
            ULONG_PTR value = 0;
            HANDLE process = nullptr;
            {
                std::lock_guard<std::mutex> lock(scan->mutex);
                if (scan->next >= scan->work.size()) {
                    --scan->helpers;
                    scan->progressed.notify_all();
                    return;
                }
                pid = scan->work[scan->next].first;
                value = scan->work[scan->next].second;
                ++scan->next;
                scan->lastProgress = std::chrono::steady_clock::now();
                if (pid == self) {
                    process = ::GetCurrentProcess();
                } else if (!scan->unopenable.count(pid)) {
                    auto it = scan->processes.find(pid);
                    if (it != scan->processes.end()) {
                        process = it->second;
                    } else {
                        process = ::OpenProcess(PROCESS_DUP_HANDLE, FALSE, pid);
                        if (process) scan->processes[pid] = process;
                        else scan->unopenable.insert(pid);
                    }
                }
            }
            std::string path;
            if (process) {
                HANDLE copy = nullptr;
                if (::DuplicateHandle(process, reinterpret_cast<HANDLE>(value), ::GetCurrentProcess(), &copy, 0,
                                      FALSE, DUPLICATE_SAME_ACCESS)) {
                    path = PathOfHandle(copy);   // the call that can hang
                    ::CloseHandle(copy);
                }
            }
            std::lock_guard<std::mutex> lock(scan->mutex);
            ++scan->finished;
            scan->lastProgress = std::chrono::steady_clock::now();
            if (OnAnyMount(path, scan->mountPoints)) {
                std::vector<std::string>& files = scan->found[pid];
                if (std::find(files.begin(), files.end(), path) == files.end()) files.push_back(path);
            }
            scan->progressed.notify_all();
        }
    }

    // Whether Windows cannot run without the process - winlogon, csrss,
    // smss, wininit, services, lsass: the system marks them critical, and
    // ending one stops the computer. `process` is opened with
    // PROCESS_QUERY_LIMITED_INFORMATION at least. IsProcessCritical is
    // Windows 8.1's; asked for by name, as older SDK headers lack it.
    bool IsCritical(HANDLE process) {
        using IsProcessCriticalFn = BOOL(WINAPI*)(HANDLE, PBOOL);
        static const auto isCritical = reinterpret_cast<IsProcessCriticalFn>(reinterpret_cast<void*>(
                ::GetProcAddress(::GetModuleHandleW(L"kernel32.dll"), "IsProcessCritical")));
        BOOL critical = FALSE;
        return isCritical && isCritical(process, &critical) && critical;
    }

    // The account `process` runs under (its token's user), into `user`.
    // False when its token cannot be read: another user's process, unless
    // this one is elevated.
    bool TokenUserOf(HANDLE process, std::vector<BYTE>& user) {
        HANDLE token = nullptr;
        if (!::OpenProcessToken(process, TOKEN_QUERY, &token)) return false;
        DWORD size = 0;
        ::GetTokenInformation(token, TokenUser, nullptr, 0, &size);
        bool ok = false;
        if (size >= sizeof(TOKEN_USER)) {
            user.resize(size);
            ok = ::GetTokenInformation(token, TokenUser, user.data(), size, &size) != 0;
        }
        ::CloseHandle(token);
        return ok;
    }

    // One of the system's own accounts: LocalSystem, LocalService,
    // NetworkService, and the virtual ones the window manager (DWM-n,
    // S-1-5-90-...) and the font driver host (UMFD-n, S-1-5-96-...) run as.
    bool IsSystemAccount(PSID sid) {
        if (!sid || !::IsValidSid(sid)) return false;
        if (::IsWellKnownSid(sid, WinLocalSystemSid) || ::IsWellKnownSid(sid, WinLocalServiceSid) ||
            ::IsWellKnownSid(sid, WinNetworkServiceSid))
            return true;
        const SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
        const PSID_IDENTIFIER_AUTHORITY authority = ::GetSidIdentifierAuthority(sid);
        if (!authority || std::memcmp(authority, &nt, sizeof(nt)) != 0 || *::GetSidSubAuthorityCount(sid) < 1)
            return false;
        const DWORD first = *::GetSidSubAuthority(sid, 0);
        return first == 90 || first == 96;
    }

    // The account `pid` runs under, from the session manager's list of
    // processes - what Task Manager shows: it names every program's account,
    // a service's or an administrator's included, to a plain user too, where
    // the program's own token is not readable (another account's, unless
    // this process is elevated with the debug privilege). wtsapi32 is loaded
    // on first use, as the session-lock backend loads it.
    bool SessionAccountOf(DWORD pid, std::vector<BYTE>& sid) {
        using EnumerateFn = BOOL(WINAPI*)(HANDLE, DWORD, DWORD, PWTS_PROCESS_INFOW*, DWORD*);
        using FreeFn = void(WINAPI*)(PVOID);
        static HMODULE wts = ::LoadLibraryW(L"wtsapi32.dll");
        static const auto enumerate = wts ? reinterpret_cast<EnumerateFn>(reinterpret_cast<void*>(
                ::GetProcAddress(wts, "WTSEnumerateProcessesW"))) : nullptr;
        static const auto release = wts ? reinterpret_cast<FreeFn>(reinterpret_cast<void*>(
                ::GetProcAddress(wts, "WTSFreeMemory"))) : nullptr;
        if (!enumerate || !release) return false;
        PWTS_PROCESS_INFOW processes = nullptr;
        DWORD count = 0;
        if (!enumerate(WTS_CURRENT_SERVER_HANDLE, 0, 1, &processes, &count) || !processes) return false;
        bool found = false;
        for (DWORD i = 0; i < count && !found; ++i) {
            if (processes[i].ProcessId != pid) continue;
            const PSID user = processes[i].pUserSid;
            if (user && ::IsValidSid(user)) {
                sid.assign(static_cast<const BYTE*>(user), static_cast<const BYTE*>(user) + ::GetLengthSid(user));
                found = true;
            }
        }
        release(processes);
        return found;
    }

    // The account `process` (`pid`) runs under, into `sid`: its token's user,
    // or the session manager's word for it when the token is not readable.
    // False when neither says.
    bool AccountOf(DWORD pid, HANDLE process, std::vector<BYTE>& sid) {
        std::vector<BYTE> user;
        if (process && TokenUserOf(process, user)) {
            const PSID own = reinterpret_cast<const TOKEN_USER*>(user.data())->User.Sid;
            sid.assign(static_cast<const BYTE*>(own), static_cast<const BYTE*>(own) + ::GetLengthSid(own));
            return true;
        }
        return SessionAccountOf(pid, sid);
    }

    // This process's own account (its token's user).
    const std::vector<BYTE>& OwnAccount() {
        static const std::vector<BYTE> own = [] {
            std::vector<BYTE> sid;
            AccountOf(::GetCurrentProcessId(), ::GetCurrentProcess(), sid);
            return sid;
        }();
        return own;
    }

    // Whether `sid` is a system account (IsSystemAccount) that is not this
    // process's own: a program started by a service, as on a CI runner,
    // runs as the service does, and is not told apart from it.
    bool IsOtherSystemAccount(const std::vector<BYTE>& sid) {
        if (sid.empty() || !IsSystemAccount(const_cast<BYTE*>(sid.data()))) return false;
        const std::vector<BYTE>& own = OwnAccount();
        return own.empty() || !::EqualSid(const_cast<BYTE*>(sid.data()), const_cast<BYTE*>(own.data()));
    }

    // Whether `pid` runs under a system account that is not this process's
    // own. False when its account cannot be read.
    bool RunsAsOtherSystemAccount(DWORD pid) {
        HANDLE process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        std::vector<BYTE> sid;
        const bool read = AccountOf(pid, process, sid);
        if (process) ::CloseHandle(process);
        return read && IsOtherSystemAccount(sid);
    }

    // SeDebugPrivilege on for as long as it lives, then back as it was: with
    // it an administrator opens any process but a protected one, which is
    // what looking into other users' programs and the services takes. An
    // unelevated token does not hold the privilege, and nothing changes.
    class DebugPrivilegeForScan {
    public:
        DebugPrivilegeForScan() {
            if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
                token = nullptr;
                return;
            }
            TOKEN_PRIVILEGES wanted{};
            wanted.PrivilegeCount = 1;
            wanted.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            if (!::LookupPrivilegeValueW(nullptr, SE_DEBUG_NAME, &wanted.Privileges[0].Luid)) return;
            DWORD size = sizeof(previous);
            // ERROR_NOT_ALL_ASSIGNED: the token does not hold it (not elevated).
            if (::AdjustTokenPrivileges(token, FALSE, &wanted, sizeof(previous), &previous, &size) &&
                ::GetLastError() == ERROR_SUCCESS)
                changed = previous.PrivilegeCount > 0;   // 0: it was on already
        }
        ~DebugPrivilegeForScan() {
            if (changed) ::AdjustTokenPrivileges(token, FALSE, &previous, 0, nullptr, nullptr);
            if (token) ::CloseHandle(token);
        }
        DebugPrivilegeForScan(const DebugPrivilegeForScan&) = delete;
        DebugPrivilegeForScan& operator=(const DebugPrivilegeForScan&) = delete;

    private:
        HANDLE token = nullptr;
        TOKEN_PRIVILEGES previous{};
        bool changed = false;
    };

    constexpr size_t kFilesPerHolder = 5;
    // A handle that has not answered in this long is left to its helper.
    constexpr auto kHandleStall = std::chrono::milliseconds(1500);
    // The whole scan: what was found by then is the answer.
    constexpr auto kScanCeiling = std::chrono::seconds(20);
} // namespace

// Elevated as ElevatedFileOperations reckons it - the helper that would look
// is offered by the same rule.
bool AdministratorWouldSeeMore() {
    return !ElevatedFileOperations::ProcessIsElevated();
}

std::vector<DriveHolder> ListHolders(const std::vector<std::string>& mountPoints, std::string& error) {
    std::vector<DriveHolder> out;
    const DWORD self = ::GetCurrentProcessId();
    // Before anything is opened: the names below need it as the handles do.
    const DebugPrivilegeForScan debugPrivilege;

    // The running programs: their names, and which were started from the drive.
    struct ProcessInfo {
        std::wstring exeName;
        std::wstring program;
    };
    std::map<DWORD, ProcessInfo> processes;
    HANDLE snapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        for (BOOL more = ::Process32FirstW(snapshot, &entry); more; more = ::Process32NextW(snapshot, &entry)) {
            ProcessInfo info;
            info.exeName = entry.szExeFile;
            if (HANDLE process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID)) {
                wchar_t path[MAX_PATH * 4];
                DWORD length = MAX_PATH * 4;
                if (::QueryFullProcessImageNameW(process, 0, path, &length)) info.program.assign(path, length);
                ::CloseHandle(process);
            }
            processes[entry.th32ProcessID] = info;
        }
        ::CloseHandle(snapshot);
    }

    // The handles. A file handle of this process first, to learn which type
    // index means "file".
    auto scan = std::make_shared<HolderScan>();
    scan->mountPoints = mountPoints;
    wchar_t windows[MAX_PATH] = {};
    ::GetWindowsDirectoryW(windows, MAX_PATH);
    HANDLE probe = ::CreateFileW(windows, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    std::vector<BYTE> buffer;
    const bool haveTable = probe != INVALID_HANDLE_VALUE && ReadHandleTable(buffer);
    if (haveTable) {
        const auto* table = reinterpret_cast<const HandleTable*>(buffer.data());
        const ULONG_PTR room = (buffer.size() - offsetof(HandleTable, handles)) / sizeof(HandleEntry);
        const ULONG_PTR count = std::min<ULONG_PTR>(table->count, room);
        const USHORT fileType = FileTypeIndex(table, probe);
        for (ULONG_PTR i = 0; fileType != 0 && i < count; ++i) {
            const HandleEntry& e = table->handles[i];
            if (e.objectTypeIndex != fileType || e.processId <= 4) continue;   // Idle, System
            // Access masks that name pipes and consoles opened for
            // synchronous reading carry - the ones that hang when asked.
            const ULONG access = e.grantedAccess;
            if (access == 0x0012019F || access == 0x001A019F || access == 0x00120189 || access == 0x00100000)
                continue;
            scan->work.emplace_back(static_cast<DWORD>(e.processId), e.handleValue);
        }
    }

    if (!scan->work.empty()) {
        auto startHelper = [scan]() {
            {
                std::lock_guard<std::mutex> lock(scan->mutex);
                ++scan->helpers;
            }
            std::thread(ScanHandles, scan).detach();
        };
        startHelper();
        const auto deadline = std::chrono::steady_clock::now() + kScanCeiling;
        std::unique_lock<std::mutex> lock(scan->mutex);
        for (;;) {
            if (scan->helpers == 0) break;   // everything asked
            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                scan->abandoned = true;
                break;
            }
            if (now - scan->lastProgress > kHandleStall) {
                // The helper hangs on a handle: another takes the rest.
                scan->abandoned = true;
                scan->lastProgress = now;
                lock.unlock();
                startHelper();
                lock.lock();
                continue;
            }
            scan->progressed.wait_for(lock, std::chrono::milliseconds(100));
        }
        if (!scan->abandoned) {
            for (auto& [pid, process] : scan->processes) ::CloseHandle(process);
            scan->processes.clear();
        } else {
            // A helper left behind still uses these; it ends when the hanging
            // call returns, or with the program.
            scan->next = scan->work.size();
        }
    } else if (!haveTable) {
        error = Tr("The programs using the drive could not be looked up.");
    }
    if (probe != INVALID_HANDLE_VALUE) ::CloseHandle(probe);

    std::map<DWORD, std::vector<std::string>> found;
    {
        std::lock_guard<std::mutex> lock(scan->mutex);
        found = scan->found;
    }
    // A program started from the drive holds it whatever files it has open.
    for (const auto& [pid, info] : processes)
        if (OnAnyMount(WideToUtf8(info.program.c_str()), mountPoints)) found[pid];

    DWORD ownSession = 0;
    ::ProcessIdToSessionId(self, &ownSession);
    for (const auto& [pid, files] : found) {
        DriveHolder holder;
        holder.pid = pid;
        auto info = processes.find(pid);
        if (info != processes.end()) {
            holder.program = WideToUtf8(info->second.program.c_str());
            holder.name = FileDescription(info->second.program);
            if (holder.name.empty()) {
                std::string exe = WideToUtf8(info->second.exeName.c_str());
                if (exe.size() > 4 && _stricmp(exe.c_str() + exe.size() - 4, ".exe") == 0) exe.resize(exe.size() - 4);
                holder.name = exe;
            }
        }
        if (holder.name.empty()) holder.name = std::to_string(pid);
        holder.runsFromDrive = OnAnyMount(holder.program, mountPoints);
        for (const std::string& file : files) {
            if (holder.files.size() >= kFilesPerHolder) break;
            holder.files.push_back(file);
        }
        holder.isThisProcess = pid == self;
        holder.isSystemShell = IsExplorer(holder.program);
        // Session 0 is the services' own, where no one signs in - unless this
        // process runs there too (started by a service, as a CI runner may
        // be), when nothing is told apart that way. In any session, the
        // system's own accounts are the services' and the window manager's
        // (seen when elevated: another account's token is not readable
        // otherwise).
        DWORD session = 0;
        holder.isService = (ownSession != 0 && ::ProcessIdToSessionId(pid, &session) && session == 0) ||
                           RunsAsOtherSystemAccount(pid);
        out.push_back(holder);
    }
    return out;
}

int CloseFileManagerWindows(const std::vector<std::string>& mountPoints) {
    // This thread's COM, for the call; a thread that already has COM in the
    // other mode (RPC_E_CHANGED_MODE) can use it as it is.
    const HRESULT init = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int closed = 0;
    IShellWindows* windows = nullptr;
    if (SUCCEEDED(::CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL, IID_IShellWindows,
                                     reinterpret_cast<void**>(&windows))) && windows) {
        long count = 0;
        windows->get_Count(&count);
        // Collected first: a window that quits leaves the list being walked.
        std::vector<IWebBrowser2*> onDrive;
        for (long i = 0; i < count; ++i) {
            VARIANT index;
            ::VariantInit(&index);
            index.vt = VT_I4;
            index.lVal = i;
            IDispatch* item = nullptr;
            if (FAILED(windows->Item(index, &item)) || !item) continue;
            IWebBrowser2* browser = nullptr;
            if (SUCCEEDED(item->QueryInterface(IID_IWebBrowser2, reinterpret_cast<void**>(&browser))) && browser) {
                // "file:///E:/Photos" for a folder; empty for This PC and
                // the other places that are no folder.
                BSTR url = nullptr;
                if (SUCCEEDED(browser->get_LocationURL(&url)) && url) {
                    wchar_t path[MAX_PATH * 4];
                    DWORD length = MAX_PATH * 4;
                    if (SUCCEEDED(::PathCreateFromUrlW(url, path, &length, 0)) &&
                        OnAnyMount(WideToUtf8(path), mountPoints)) {
                        browser->AddRef();
                        onDrive.push_back(browser);
                    }
                    ::SysFreeString(url);
                }
                browser->Release();
            }
            item->Release();
        }
        for (IWebBrowser2* browser : onDrive) {
            if (SUCCEEDED(browser->Quit())) ++closed;
            browser->Release();
        }
        windows->Release();
    }
    if (init == S_OK || init == S_FALSE) ::CoUninitialize();
    return closed;
}

// ===== CLOSING A PROGRAM =====

namespace {
    struct CloseWindows {
        DWORD pid = 0;
        int posted = 0;
    };

    BOOL CALLBACK CloseWindowOf(HWND window, LPARAM context) {
        auto* request = reinterpret_cast<CloseWindows*>(context);
        DWORD owner = 0;
        ::GetWindowThreadProcessId(window, &owner);
        // Its own top-level windows, as its close boxes would: not one owned
        // by another window (a dialog closes with the window it belongs to).
        if (owner == request->pid && ::IsWindowVisible(window) && !::GetWindow(window, GW_OWNER)) {
            ::PostMessageW(window, WM_CLOSE, 0, 0);
            ++request->posted;
        }
        return TRUE;
    }
} // namespace

namespace {
    bool InThisSession(DWORD pid) {
        DWORD session = 0, mine = 0;
        return ::ProcessIdToSessionId(pid, &session) && ::ProcessIdToSessionId(::GetCurrentProcessId(), &mine) &&
               session == mine;
    }
} // namespace

// What CloseHolder needs: the program in this desktop session (its windows
// are the ones WM_CLOSE reaches) and opened as CloseHolder opens it - not
// another user's, not an elevated one when this process is not - and not
// one Windows cannot run without. Nor one under a system account not this
// process's own, nor one whose account is not known: an administrator with
// the debug privilege on opens the window manager's and the services'
// programs too (winlogon, which not every Windows marks critical).
bool CanCloseHolder(int64_t pid) {
    const DWORD target = static_cast<DWORD>(pid);
    if (pid <= 0 || target == ::GetCurrentProcessId() || !InThisSession(target)) return false;
    HANDLE process = ::OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
                                   target);
    if (!process) return false;
    std::vector<BYTE> account;
    const bool closable = !IsCritical(process) && AccountOf(target, process, account) &&
                          !IsOtherSystemAccount(account);
    ::CloseHandle(process);
    return closable;
}

// What an elevated copy could close: a program in this desktop session (its
// windows are on this desktop; another user's session is theirs), not
// critical and not under a system account. Only what this process can read
// of it is asked - an administrator's program answers that much, and the
// session manager names its account - and when the account is not known,
// nothing is offered. The elevated copy decides again from its own list
// before it closes anything.
bool CanCloseHolderAsAdministrator(int64_t pid) {
    const DWORD target = static_cast<DWORD>(pid);
    if (pid <= 0 || target == ::GetCurrentProcessId() || !InThisSession(target)) return false;
    HANDLE process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, target);
    if (!process) return false;
    std::vector<BYTE> account;
    const bool closable = !IsCritical(process) && AccountOf(target, process, account) &&
                          !IsSystemAccount(account.data());
    ::CloseHandle(process);
    return closable;
}

bool CloseHolder(int64_t pid, bool force, int waitMs, std::string& error) {
    const DWORD target = static_cast<DWORD>(pid);
    if (target == ::GetCurrentProcessId()) {
        error = Tr("This program cannot close itself.");
        return false;
    }
    HANDLE process = ::OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
                                   target);
    if (!process) {
        if (::GetLastError() == ERROR_INVALID_PARAMETER) return true;   // already gone
        error = Tr("The program belongs to another user, to the system or to an administrator, and cannot be closed from here.");
        return false;
    }
    if (IsCritical(process)) {
        ::CloseHandle(process);
        error = Tr("Windows cannot run without this program, so it is not closed.");
        return false;
    }
    {
        // Closing Explorer's windows would close the taskbar ("shut down
        // Windows?"), and ending it takes the desktop away.
        wchar_t path[MAX_PATH * 4];
        DWORD length = MAX_PATH * 4;
        if (::QueryFullProcessImageNameW(process, 0, path, &length) &&
            IsExplorer(WideToUtf8(std::wstring(path, length).c_str()))) {
            ::CloseHandle(process);
            error = Tr("The desktop's file manager is not closed - its windows on the drive are.");
            return false;
        }
    }
    bool gone = false;
    if (force) {
        if (::TerminateProcess(process, 1)) {
            gone = ::WaitForSingleObject(process, static_cast<DWORD>(waitMs)) == WAIT_OBJECT_0;
            if (!gone) error = Tr("The program did not end.");
        } else {
            error = Tr("The program did not end.");
        }
    } else {
        CloseWindows request;
        request.pid = target;
        ::EnumWindows(&CloseWindowOf, reinterpret_cast<LPARAM>(&request));
        if (request.posted == 0) {
            // A program without a window of its own (a command line, a
            // background tool): only ending it closes it.
            error = Tr("The program has no window to close. End it instead.");
        } else {
            gone = ::WaitForSingleObject(process, static_cast<DWORD>(waitMs)) == WAIT_OBJECT_0;
            if (!gone) error = Tr("The program is still running - it may be asking whether to save.");
        }
    }
    ::CloseHandle(process);
    return gone;
}

// ===== FORCE REMOVE =====

bool CanForceRemove() { return true; }

bool ForceRemove(const std::string& id, std::string& error) {
    std::wstring instance = Utf8ToWide(id);
    DEVINST disk = 0;
    if (::CM_Locate_DevNodeW(&disk, instance.data(), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) {
        error = Tr("The drive is no longer plugged in.");
        return false;
    }
    long number = -1;
    for (const Disk& entry : ListDisks()) {
        if (entry.instanceId == id) number = entry.number;
    }
    bool denied = false;
    if (number >= 0) {
        for (const Letter& letter : ListLetters()) {
            if (letter.number != number) continue;
            const std::wstring device = L"\\\\.\\" + std::wstring(1, letter.letter) + L":";
            HANDLE volume = ::CreateFileW(device.c_str(), GENERIC_READ | GENERIC_WRITE,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (volume == INVALID_HANDLE_VALUE) {
                if (::GetLastError() == ERROR_ACCESS_DENIED) denied = true;
                continue;
            }
            // Everything Windows still holds goes to the drive first, so the
            // file system on it is whole; then the volume is taken away -
            // locked where nothing else has it open, dismounted regardless.
            ::FlushFileBuffers(volume);
            DWORD returned = 0;
            ::DeviceIoControl(volume, FSCTL_LOCK_VOLUME, nullptr, 0, nullptr, 0, &returned, nullptr);
            if (!::DeviceIoControl(volume, FSCTL_DISMOUNT_VOLUME, nullptr, 0, nullptr, 0, &returned, nullptr) &&
                ::GetLastError() == ERROR_ACCESS_DENIED)
                denied = true;
            // Closed before the eject: this handle would veto it as well.
            ::CloseHandle(volume);
        }
    }
    if (EjectDisk(disk, error)) return true;
    if (denied)
        error = Tr("Windows lets only an administrator take the drive away from the programs using it. "
                   "Close them, or run this program as administrator.");
    return false;
}

} // namespace RemovableDrivesBackend
} // namespace UltraCanvas

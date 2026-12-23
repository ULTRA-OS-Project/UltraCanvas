// OS/MSWindows/UltraCanvasWindowsFileLoader.cpp
// Windows implementation of UltraCanvasFileLoader::NotifyRecentFile and
// ListSystemRecentFiles.
// NotifyRecentFile registers the file with the Explorer recent-documents list
// and the per-app JumpList via SHAddToRecentDocs. ListSystemRecentFiles reads
// that list back: the shell keeps one shortcut per recently used file in the
// Recent folder (FOLDERID_Recent, "shell:recent") and rewrites it each time
// the file is used again, so the shortcut's own date is the "last used" that
// Explorer's Home > Recent shows. Each shortcut is resolved through the shell
// (IShellLinkW) - which never looks for the target, so a file on a share that
// is gone costs nothing here - and through the framework's own byte reader
// (UltraCanvasShellLink) where the shell has no path to give.
// Reading a shortcut is what costs: the file is opened, scanned by the virus
// scanner and parsed by a COM object of its own, for a few hundred of them.
// So what each one points at is kept for the life of the process, with the
// date the shortcut was written: the first call reads them all, a later one
// lists the folder and reads the few that are new or were used again.
// Version: 1.2.0 - ListSystemRecentFiles reads a shortcut once: later calls only those written since
// Version: 1.1.0 - ListSystemRecentFiles: the Recent folder's shortcuts, newest first
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"

#if defined(_WIN32) || defined(_WIN64)

#include "UltraCanvasWindowsApplication.h"
#include "UltraCanvasPathUtf8.h"    // PathUtf8Detail::Utf16ToUtf8 / Utf8ToUtf16
#include "UltraCanvasShellLink.h"   // ReadShellLink, for a shortcut the shell gives no path for

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>   // IShellLinkW

#include <algorithm>
#include <ctime>
#include <cwchar>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace UltraCanvas {

    namespace {

        // CLSID_ShellLink, spelled out so nothing depends on which import
        // library a toolchain keeps the symbol in.
        const GUID kClsidShellLink = {0x00021401, 0x0000, 0x0000,
                {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

        // The longest path Windows knows (the "\\?\" limit): IShellLinkW
        // documents no length of its own, and a buffer of MAX_PATH would cut
        // a target in a deep folder short without saying so.
        constexpr size_t kMaxTargetChars = 32768;

        // COM for the length of one call. A thread already in an apartment
        // (RPC_E_CHANGED_MODE) is fine for what is done here, and only a join
        // this scope made is balanced.
        struct RecentComScope {
            bool joined = false;
            RecentComScope() {
                const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                joined = (hr == S_OK || hr == S_FALSE);
            }
            ~RecentComScope() {
                if (joined) CoUninitialize();
            }
            RecentComScope(const RecentComScope&) = delete;
            RecentComScope& operator=(const RecentComScope&) = delete;
        };

        struct RecentShortcut {
            std::wstring linkPath;
            ULONGLONG    written = 0;   // FILETIME ticks of the shortcut's last write
        };

        // What a shortcut pointed at when it was last read.
        struct ResolvedShortcut {
            ULONGLONG    written = 0;   // the shortcut's own date then
            std::wstring target;        // empty: it leads to no file
            bool         isDirectory = false;
        };
        using ResolvedShortcuts = std::unordered_map<std::wstring, ResolvedShortcut>;

        // The shortcuts read so far, by their path. Taken and put back whole
        // by each call, so the lock is never held while the disk is asked.
        // Never destroyed: a caller's worker may still be reading when the
        // process ends.
        std::mutex& ResolvedShortcutsMutex() {
            static std::mutex& mutex = *new std::mutex;
            return mutex;
        }
        ResolvedShortcuts& ResolvedShortcutsStore() {
            static ResolvedShortcuts& store = *new ResolvedShortcuts;
            return store;
        }

        // FILETIME counts 100-nanosecond ticks since 1601-01-01.
        std::time_t FileTimeTicksToEpoch(ULONGLONG ticks) {
            constexpr ULONGLONG kEpochDifference = 116444736000000000ULL;
            if (ticks <= kEpochDifference) return 0;
            return static_cast<std::time_t>((ticks - kEpochDifference) / 10000000ULL);
        }

        std::wstring RecentFolderPath() {
            std::wstring folder;
            PWSTR raw = nullptr;
            if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Recent, 0, nullptr, &raw)) && raw)
                folder = raw;
            if (raw) CoTaskMemFree(raw);
            return folder;
        }

        bool EndsWithLnk(const wchar_t* name) {
            const size_t length = wcslen(name);
            return length > 4 && _wcsicmp(name + length - 4, L".lnk") == 0;
        }

        // Every shortcut directly in the folder, with the date it was last
        // written. The two jump-list stores beside them (AutomaticDestinations,
        // CustomDestinations) are folders and are passed over.
        std::vector<RecentShortcut> ListRecentShortcuts(const std::wstring& folder) {
            std::vector<RecentShortcut> links;
            const std::wstring pattern = folder + L"\\*.lnk";
            WIN32_FIND_DATAW data{};
            HANDLE find = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data,
                                           FindExSearchNameMatch, nullptr,
                                           FIND_FIRST_EX_LARGE_FETCH);
            if (find == INVALID_HANDLE_VALUE) return links;
            do {
                if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                // "*.lnk" also matches a name whose extension merely starts
                // with it, the way every three-letter pattern does.
                if (!EndsWithLnk(data.cFileName)) continue;
                RecentShortcut link;
                link.linkPath = folder + L"\\" + data.cFileName;
                link.written =
                        (static_cast<ULONGLONG>(data.ftLastWriteTime.dwHighDateTime) << 32) |
                        data.ftLastWriteTime.dwLowDateTime;
                links.push_back(std::move(link));
            } while (FindNextFileW(find, &data));
            FindClose(find);
            return links;
        }

        // What the shortcut points at, as the shell reads it. The link is
        // loaded and asked for its path, never resolved (IShellLinkW::Resolve
        // is what searches for a moved target and may ask the user): the
        // answer is what the link stores. False for a shortcut to something
        // that is no file - a settings page, a search, a device.
        bool ResolveThroughShell(const std::wstring& linkPath, std::vector<wchar_t>& buffer,
                                 std::wstring& target, bool& isDirectory) {
            IShellLinkW* shellLink = nullptr;
            if (FAILED(CoCreateInstance(kClsidShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                        IID_PPV_ARGS(&shellLink))) || !shellLink)
                return false;

            bool resolved = false;
            IPersistFile* persist = nullptr;
            if (SUCCEEDED(shellLink->QueryInterface(IID_PPV_ARGS(&persist))) && persist) {
                if (SUCCEEDED(persist->Load(linkPath.c_str(), STGM_READ))) {
                    WIN32_FIND_DATAW found{};
                    buffer[0] = L'\0';
                    if (shellLink->GetPath(buffer.data(), static_cast<int>(buffer.size()),
                                           &found, 0) == S_OK &&
                        buffer[0] != L'\0') {
                        target = buffer.data();
                        isDirectory = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                        resolved = true;
                    }
                }
                persist->Release();
            }
            shellLink->Release();
            return resolved;
        }

        // The same from the file's own bytes: for a thread COM would not
        // serve, and for a target the shell has no path for although the
        // link's LinkInfo block names one.
        bool ResolveFromBytes(const std::wstring& linkPath, std::wstring& target,
                              bool& isDirectory) {
            UCShellLink link;
            if (!ReadShellLink(PathUtf8Detail::Utf16ToUtf8(linkPath), link)) return false;
            if (link.targetPath.empty()) return false;
            target = PathUtf8Detail::Utf8ToUtf16<std::wstring>(
                    ExpandWindowsEnvironmentPath(link.targetPath));
            isDirectory = link.targetIsDirectory;
            return !target.empty();
        }

        // "C:\..." or "\\server\share\...": a path a file can be opened by.
        bool IsAbsoluteFilePath(const std::wstring& path) {
            if (path.size() >= 3 && path[1] == L':' && path[2] == L'\\' &&
                ((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z')))
                return true;
            return path.size() > 2 && path[0] == L'\\' && path[1] == L'\\';
        }

    } // namespace

    void UltraCanvasFileLoader::NotifyRecentFile(const std::string& filePath) {
        if (filePath.empty()) return;

        std::wstring wpath = UltraCanvasWindowsApplication::Utf8ToUtf16(filePath);
        SHAddToRecentDocs(SHARD_PATHW, wpath.c_str());
    }

    std::vector<SystemRecentFile> UltraCanvasFileLoader::ListSystemRecentFiles(size_t maxItems) {
        std::vector<SystemRecentFile> recent;

        const std::wstring folder = RecentFolderPath();
        if (folder.empty()) return recent;
        std::vector<RecentShortcut> links = ListRecentShortcuts(folder);
        if (links.empty()) return recent;
        std::stable_sort(links.begin(), links.end(),
                [](const RecentShortcut& a, const RecentShortcut& b) {
                    return a.written > b.written;
                });

        ResolvedShortcuts known;
        {
            std::lock_guard<std::mutex> lock(ResolvedShortcutsMutex());
            known = ResolvedShortcutsStore();
        }
        // Only what this call met is kept: a shortcut that left the folder is
        // forgotten with it, and the store stays as long as the list is.
        ResolvedShortcuts met;
        FILETIME nowTime{};
        GetSystemTimeAsFileTime(&nowTime);
        const ULONGLONG now = (static_cast<ULONGLONG>(nowTime.dwHighDateTime) << 32) |
                              nowTime.dwLowDateTime;
        constexpr ULONGLONG kMinuteOfTicks = 600000000ULL;

        RecentComScope com;
        std::vector<wchar_t> buffer(kMaxTargetChars);
        // One row per file: the shell names a shortcut after its target, so
        // two of them rarely meet, but a renamed copy of one can.
        std::set<std::wstring> seen;
        recent.reserve(maxItems > 0 ? std::min(maxItems, links.size()) : links.size());
        for (const RecentShortcut& link : links) {
            if (maxItems > 0 && recent.size() >= maxItems) break;

            ResolvedShortcut resolved;
            auto read = known.find(link.linkPath);
            if (read != known.end() && read->second.written == link.written) {
                resolved = std::move(read->second);
            } else {
                resolved.written = link.written;
                if (!ResolveThroughShell(link.linkPath, buffer, resolved.target,
                                         resolved.isDirectory) &&
                    !ResolveFromBytes(link.linkPath, resolved.target, resolved.isDirectory))
                    resolved.target.clear();
                if (!IsAbsoluteFilePath(resolved.target)) resolved.target.clear();
            }
            const std::wstring target = resolved.target;
            const bool isDirectory = resolved.isDirectory;
            // One that led nowhere a moment after it was written may have been
            // read while the shell was still writing it: read again next time.
            if (!target.empty() || link.written + kMinuteOfTicks < now)
                met.emplace(link.linkPath, std::move(resolved));
            if (target.empty()) continue;

            std::wstring key = target;
            CharLowerBuffW(key.data(), static_cast<DWORD>(key.size()));
            if (!seen.insert(std::move(key)).second) continue;

            SystemRecentFile entry;
            entry.path = PathUtf8Detail::Utf16ToUtf8(target);
            entry.lastUsed = FileTimeTicksToEpoch(link.written);
            entry.isDirectory = isDirectory;
            recent.push_back(std::move(entry));
        }
        {
            std::lock_guard<std::mutex> lock(ResolvedShortcutsMutex());
            ResolvedShortcutsStore() = std::move(met);
        }
        return recent;
    }

} // namespace UltraCanvas

#endif // _WIN32 || _WIN64

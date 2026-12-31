// include/UltraCanvasUtils.h
// Utils
// Version: 1.7.0 - OpenAppSettings: this app's page in a phone's settings, where its permissions are
// Version: 1.6.0 - RunsInMacAppSandbox (a Mac App Store program); OpenURLMacOS, OpenURL's half there
// Version: 1.5.0 - OpenURL: never through a shell; OpenURLAndroid, its Android half
// Version: 1.4.0 - ShellLaunchProcess (a program or shortcut as administrator, with extra
//                  variables), CanLaunchElevated
// Version: 1.3.1 - OpenURLiOS: OpenURL's iOS half
// Version: 1.3.0 - UltraCanvas_LibraryVersion()
// Version: 1.2.1 - GetWellKnownUserFolders: its paths are UTF-8 (comment)
// Version: 1.2.0 - RunProcessCaptured takes an onOutput callback: the output as it comes
// Version: 1.1.1 - NormalizePath: '\' is a separator only on Windows (comment)
// Version: 1.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasTextUtils.h"   // Trim/Split/ToLowerCase..., Base64 / Base32
#include "UltraCanvasPathUtf8.h"    // PathFromUtf8 / PathToUtf8
#include <string>
#include <vector>
#include <filesystem>
#include <functional>
#include <memory>
#include <algorithm>
#include <cctype>
#include <utility>   // std::pair, for RunProcessCaptured's environment list
#include <chrono>
#include <iostream>
#include <mutex>
#include <unordered_map>
#include "UltraCanvasDebug.h"

// The library's version ("0.9.402"), with C linkage: a program asks it before
// it trusts the library's classes (UltraCanvasWindowsLibraryCheck.cpp).
extern "C" const char* UltraCanvas_LibraryVersion();

namespace UltraCanvas {
    extern const char* versionString;
    // ToLowerCase, StartsWith, Trim, Split, L/R/TrimWhitespace and the Base64 /
    // Base32 codecs are declared in UltraCanvasTextUtils.h (included above):
    // platform-free text helpers compiled into the UltraCanvasTextUtils
    // library, so headless modules can link them without this file's glue.
    Color ParseColor(const std::string& colorStr);
    std::string GetFileExtension(const std::string& filePath);
    std::string LoadFile(const std::string& filePath);
    std::string FormatFileSize(size_t bytes);

    std::string GetExecutableDir();
    // The path in the platform's form: on Windows with '\' for '/', elsewhere
    // resolved by realpath (a path that does not exist stays as given). A path
    // that ends in a separator ends in exactly one, so a name appends to it;
    // '\' is a separator only on Windows - elsewhere it is part of a name.
    std::string NormalizePath(const std::string& in);

    // Is the file/folder hidden by the conventions of the platform it lives
    // on? A leading dot hides on every platform; Windows additionally hides
    // entries carrying the HIDDEN file attribute (the NTUSER.DAT hives and
    // the "Anwendungsdaten"-style compatibility junctions of a profile
    // folder), macOS entries carrying the UF_HIDDEN flag (~/Library).
    // Costs one file-attribute lookup on Windows/macOS when the name alone
    // does not already decide it; `path` must be the full path of the entry.
    bool IsHiddenFileSystemEntry(const std::filesystem::path& path);

    // The user's well-known folders, resolved through the platform:
    // SHGetKnownFolderPath on Windows (follows folder redirection, e.g. a
    // Documents folder moved into OneDrive), the fixed home subfolders on
    // macOS, the xdg-user-dirs configuration on Linux (localized names,
    // entries pointing at $HOME itself are disabled per the spec). Only
    // folders that exist are returned, in the canonical Desktop, Documents,
    // Downloads, Music, Pictures, Videos, Public, Templates order. `path` and
    // `label` are UTF-8 on every platform (PathToUtf8): on Windows converted
    // from the wide known-folder path, so a profile folder named in Thai or
    // Cyrillic comes back intact - hand them to PathFromUtf8, never to
    // std::filesystem::path(str).
    enum class UserFolderKind {
        Desktop, Documents, Downloads, Music, Pictures, Videos, Public, Templates
    };
    struct UserFolderInfo {
        UserFolderKind kind;
        std::string path;    // absolute path of an existing directory
        std::string label;   // display name (the on-disk folder name)
    };
    std::vector<UserFolderInfo> GetWellKnownUserFolders();

    // Its cloud-storage counterpart - the OneDrive / Google Drive / Dropbox /
    // iCloud folders present on this machine - is GetCloudStorageFolders() in
    // UltraCanvasCloudStorage.h. It lives in its own header because reading
    // the Dropbox configuration needs UltraCanvasJSON, which this bottom-of-
    // the-stack header deliberately does not drag in.

    // PathFromUtf8 / PathToUtf8 - every path <-> std::string conversion -
    // live in UltraCanvasPathUtf8.h (included above), header-only so that
    // headless modules can use them. On Windows the narrow CRT / ANSI Win32
    // APIs read narrow strings in the legacy code page; these two convert
    // UTF-8 <-> UTF-16 so any file name works.
#if defined(_WIN32) || defined(_WIN64)
    std::wstring Utf8ToWide(const std::string& utf8);
    std::string WideToUtf8(const std::wstring& wide);
#endif

    // Opens an address (a web page, mailto:...) in the program the system
    // has for it: the browser, the mail program. The address is that
    // program's own argument, never part of a shell command, so it may come
    // from anyone - a link in a message. One that starts with '-' or holds a
    // control character is refused. Nothing says whether it opened: the
    // opener runs on by itself. Which kinds of address to hand on (http and
    // https alone, say) is the caller's choice.
    void OpenURL(const std::string& url);
#if defined(ULTRACANVAS_IOS)
    // OpenURL's iOS half: UIApplication's openURL (OS/iOS). Not for callers.
    void OpenURLiOS(const std::string& url);
#endif
#if defined(__ANDROID__)
    // OpenURL's Android half: an ACTION_VIEW intent, started by the activity
    // (OS/Android). Not for callers.
    void OpenURLAndroid(const std::string& url);
#endif
#if defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
    // OpenURL's half in the macOS App Sandbox: NSWorkspace's openURL
    // (OS/MacOS/UltraCanvasMacOSOpenURL.mm). Not for callers.
    void OpenURLMacOS(const std::string& url);
#endif

    // Opens this application's own page in a phone's settings, where its
    // permissions are (the camera, the photos): what to offer once a
    // permission was refused, as the system does not ask again. Android and
    // iOS; false elsewhere, and where no page opened. There is no answer to
    // wait for: the person comes back, and the permission says what they
    // chose.
    bool OpenAppSettings();
#if defined(ULTRACANVAS_IOS)
    bool OpenAppSettingsiOS();       // its iOS half (OS/iOS). Not for callers.
#endif
#if defined(__ANDROID__)
    bool OpenAppSettingsAndroid();   // its Android half (OS/Android). Not for callers.
#endif

    // Whether this program runs in the macOS App Sandbox - every program
    // from the Mac App Store does (package-macos.sh --mas-app). There it sees
    // only its own container and what the person hands it: a file chosen in
    // the system's open or save panel, a file dropped on it. It starts no
    // program of its own outside its bundle, and its sign-in item is the
    // system's (SMAppService). False on every other platform and for a Mac
    // program from anywhere else.
    bool RunsInMacAppSandbox();

    // Starts argv[0] with the given arguments, fully detached from the
    // calling process: closing this application never takes the launched one
    // down, and no zombie is left behind (POSIX: double fork + setsid;
    // Windows: CreateProcess into a new detached process group).
    // workingDirectory may be empty (the child inherits the current one).
    // Returns false with a user-presentable outError when nothing could be
    // started; a child that starts but fails to exec reports success — the
    // detachment makes the exec result unobservable.
    bool LaunchDetachedProcess(const std::vector<std::string>& argv,
                               const std::string& workingDirectory,
                               std::string& outError);
    // The same, with `extraEnvironment` added to or replacing variables of
    // the inherited environment for the started program alone (as
    // RunProcessCaptured below takes it): UltraStore puts an application's
    // runtime on its library path this way (kRuntimeDirVariable,
    // UltraCanvasConfig.h).
    bool LaunchDetachedProcess(const std::vector<std::string>& argv,
                               const std::string& workingDirectory,
                               const std::vector<std::pair<std::string, std::string>>& extraEnvironment,
                               std::string& outError);

    // Starts `file` - a program, or on Windows anything the shell opens (a
    // .lnk shortcut too) - with `arguments`, detached, and with
    // `extraEnvironment` set for it, as a launcher's "Run as administrator"
    // and a compatibility mode need it:
    //   - Windows: through the shell (ShellExecuteEx), with the "runas" verb
    //     when `asAdministrator` - the user answers the UAC prompt, and
    //     cancelling it is a failure ("cancelled"). The variables are put in
    //     this process's environment for the moment of the call, which is how
    //     the shell hands them on (__COMPAT_LAYER, a compatibility mode).
    //   - Linux and the BSDs: `asAdministrator` runs it through pkexec, with
    //     the display's variables passed on so a windowed program can open;
    //     without it, LaunchDetachedProcess.
    //   - elsewhere (macOS, Android, the web): `asAdministrator` fails with a
    //     reason; without it, LaunchDetachedProcess.
    // CanLaunchElevated says beforehand whether `asAdministrator` can work.
    bool ShellLaunchProcess(const std::string& file,
                            const std::vector<std::string>& arguments,
                            const std::string& workingDirectory,
                            const std::vector<std::pair<std::string, std::string>>& extraEnvironment,
                            bool asAdministrator,
                            std::string& outError);
    // Whether ShellLaunchProcess can start a program as administrator here:
    // always on Windows; where pkexec is installed on Linux and the BSDs;
    // never elsewhere.
    bool CanLaunchElevated();

    // What a captured child process produced.
    struct ProcessOutput {
        bool started = false;       // the program was found and executed
        int exitCode = -1;          // meaningful only when started
        std::vector<unsigned char> standardOutput;
        std::string standardError;  // diagnostics, for an error message
        std::string error;          // why it could not be run at all

        bool Succeeded() const { return started && exitCode == 0; }
    };

    // Runs argv[0] to completion, writes `input` to its standard input and
    // returns what it wrote back. Unlike LaunchDetachedProcess above, this
    // waits, and the output is the point.
    //
    // **argv is a list, never a command line.** The program is executed
    // directly - execvp on POSIX, CreateProcessW on Windows - so no shell
    // ever sees these strings and an argument containing a space, a quote, a
    // semicolon or a $( is an argument rather than syntax. That is not a
    // stylistic preference: the prototype this module replaces built a
    // command by pasting a device path into a string and handing it to
    // popen(), which runs a shell, so a device path was an injection point.
    // Use this, and there is nothing to escape.
    //
    // `extraEnvironment` adds or replaces variables for the child only; the
    // rest of the environment is inherited.
    //
    // `onOutput`, when given, receives the output as it arrives - each chunk
    // as read from the pipe, `fromStandardError` saying which one - while it
    // is still collected into the result as before. A chunk is not a line
    // (split it yourself) and may end inside a UTF-8 sequence. The calls come
    // from the thread that called RunProcessCaptured or, on Windows, from its
    // reader threads, never two at once; a slow callback slows the child down,
    // so hand the data to another thread rather than doing UI work in it.
    //
    // Input and output are pumped together rather than in sequence, because a
    // filter that writes as it reads will otherwise fill its output pipe and
    // block while we are still blocked writing its input - a deadlock that
    // appears only once the data is bigger than a pipe buffer, which is to
    // say never during development and always on a real page.
    using ProcessOutputCallback =
            std::function<void(const char* data, size_t size, bool fromStandardError)>;

    ProcessOutput RunProcessCaptured(
            const std::vector<std::string>& argv,
            const std::vector<unsigned char>& input,
            const std::vector<std::pair<std::string, std::string>>& extraEnvironment = {},
            const ProcessOutputCallback& onOutput = {});

    template <typename Func, typename... Args>
    void measureExecutionTime(const std::string& logPrefix, Func&& func, Args&&... args) {
        auto start = std::chrono::high_resolution_clock::now();

        // Execute the provided function
        std::invoke(std::forward<Func>(func), std::forward<Args>(args)...);

        auto end = std::chrono::high_resolution_clock::now();

        // Return duration in microseconds
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();

        debugOutput << logPrefix << " Execution time: " << duration << " us\n";
    }


// Cache entry MUST have payload shared pointer, lastAccess and GetEntrySize method, like below
//    struct UCPixmapCairoCacheEntry {
//        std::shared_ptr<UCPixmapCairo> payload;
//        std::chrono::steady_clock::time_point lastAccess;
//        size_t GetEntrySize() {
//            return payload->GetWidth() * payload->GetHeight() * 4 + sizeof(UCPixmapCairoCacheEntry);
//        }
//    };
//
// GetEntrySize() is asked ONCE, when the entry is stored, and the answer is
// what the cache holds against the budget and gives back when the entry goes.
// It is never asked again, because for several payloads it does not stay the
// same: an image's size counts a lazily decoded animation, an SVG document's
// counts pages it rasterizes on demand. Re-asking at eviction time returned
// MORE than was ever added, and `currentCacheSize` is unsigned - so the total
// wrapped to an enormous number, every later insert found itself over budget,
// and the loop below emptied the whole cache to make room for one entry. The
// cache then held one item for the rest of the session: every image was
// decoded again on every use, which is what "the thumbnails stopped showing"
// looked like from the outside. An entry whose payload grows is therefore
// under-counted rather than over-counted, which costs some memory and keeps
// the cache working; a caller that needs the new size re-adds the entry, and
// the overwrite path below accounts for that correctly.

    template <class ET, class CACHEENTRY> class UCCache {
    private:
        // The entry as the caller defined it, plus the size it was charged
        // for. Keeping the two together is what makes add and remove exact
        // inverses of each other.
        struct Slot {
            CACHEENTRY entry;
            size_t bytes = 0;
        };

        std::unordered_map<std::string, Slot> cache;
        std::mutex cacheMutex;
        size_t maxCacheSize = 50 * 1024 * 1024;
        size_t currentCacheSize = 0;

        // Give back exactly what `it` was charged. std::min because a counter
        // that cannot go below zero is worth more than one that is arithmetically
        // pure: an underflow here is not a small error, it is a cache that
        // believes it is permanently full.
        void ReleaseSlot(typename std::unordered_map<std::string, Slot>::iterator it) {
            currentCacheSize -= std::min(currentCacheSize, it->second.bytes);
        }

        void RemoveOldestCacheEntry() {
            // Find oldest entry (no lock needed, called from locked context)
            auto oldest = cache.begin();
            for (auto it = cache.begin(); it != cache.end(); ++it) {
                if (it->second.entry.lastAccess < oldest->second.entry.lastAccess) {
                    oldest = it;
                }
            }

            if (oldest != cache.end()) {
                ReleaseSlot(oldest);
                cache.erase(oldest);
            }
        }
    public:
        UCCache(size_t maxCSize) : maxCacheSize(maxCSize) {}

        void AddToCache(const std::string& key, std::shared_ptr<ET> p) {
            if (!p) return;

            std::lock_guard<std::mutex> lock(cacheMutex);

            Slot slot;
            slot.entry.lastAccess = std::chrono::steady_clock::now();
            slot.entry.payload = p;
            slot.bytes = slot.entry.GetEntrySize();

            const size_t dataSize = slot.bytes;

            // Replacing an entry returns the old one's bytes first: the key
            // holds one payload, not two. Two threads that miss on the same
            // key and both decode it - four thumbnail workers on one picture -
            // arrive here one after the other, and without this the second
            // would charge for a payload the first one's is replacing.
            auto existing = cache.find(key);
            if (existing != cache.end()) {
                ReleaseSlot(existing);
                cache.erase(existing);
            }

            // Check if we need to make room
            while (currentCacheSize + dataSize > maxCacheSize && !cache.empty()) {
                RemoveOldestCacheEntry();
            }

            cache[key] = std::move(slot);
            currentCacheSize += dataSize;
        }

        std::shared_ptr<ET> GetFromCache(const std::string& key) {
            std::lock_guard<std::mutex> lock(cacheMutex);

            auto it = cache.find(key);
            if (it != cache.end()) {
                it->second.entry.lastAccess = std::chrono::steady_clock::now();
                return it->second.entry.payload;
            }

            return nullptr;
        }

        void ClearCache() {
            std::lock_guard<std::mutex> lock(cacheMutex);
            cache.clear();
            currentCacheSize = 0;
        }

        // Drop a single entry by exact key. Returns true if one was removed.
        bool RemoveFromCache(const std::string& key) {
            std::lock_guard<std::mutex> lock(cacheMutex);
            auto it = cache.find(key);
            if (it == cache.end()) return false;
            ReleaseSlot(it);
            cache.erase(it);
            return true;
        }

        // Drop every entry whose key begins with `prefix`, returning how many
        // were removed. Used to evict all derived entries of one source at once
        // (e.g. every cached pixmap size/scale of a single image path).
        size_t RemoveFromCacheByPrefix(const std::string& prefix) {
            std::lock_guard<std::mutex> lock(cacheMutex);
            size_t removed = 0;
            for (auto it = cache.begin(); it != cache.end();) {
                if (it->first.compare(0, prefix.size(), prefix) == 0) {
                    ReleaseSlot(it);
                    it = cache.erase(it);
                    ++removed;
                } else {
                    ++it;
                }
            }
            return removed;
        }

        void SetMaxCacheSize(size_t size) { maxCacheSize = size; }

        // What the cache believes it is holding, and how many entries that is.
        // Public so a test can assert the two stay in step with what was put
        // in - the drift these two numbers used to develop was invisible from
        // the outside until the cache had emptied itself.
        size_t GetCurrentCacheSize() {
            std::lock_guard<std::mutex> lock(cacheMutex);
            return currentCacheSize;
        }
        size_t GetEntryCount() {
            std::lock_guard<std::mutex> lock(cacheMutex);
            return cache.size();
        }
    };

}
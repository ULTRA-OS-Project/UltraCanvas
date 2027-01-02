// include/UltraCanvasFilerHistory.h
// The recently used files, folders and applications that UltraFiler's History
// view shows - and the framework's file dialog (UltraCanvasFileDialog) behind
// its clock button, so what was worked on lately is at hand in every
// application's Open and Save. Two sources make the lists:
//   * what was used through UltraFiler, which keeps it in history.txt in its
//     folder of the UltraCanvas settings folder (ReadFilerHistory). One line
//     per entry, "kind<TAB>last used (epoch seconds)<TAB>use count<TAB>path",
//     the path UTF-8 and the rest of the line, '#' a comment; a line
//     "cleared<TAB>when<TAB>0<TAB>kind" says when a list was last emptied.
//     Recording and clearing stay UltraFiler's (UltraFilerHistory.h);
//   * the system's own recent-files list - Explorer's Recent on Windows, the
//     freedesktop list on Linux, Spotlight's "last used" on macOS -
//     (UltraCanvasFileLoader::ListSystemRecentFiles), which
//     SortSystemRecents() turns into the same three lists:
//       Files    every listed file that is still on disk;
//       Apps     the ones that are applications (the caller's test decides);
//       Folders  the folder each listed file lives in. That is the History's
//                own rule for a folder - it is remembered once work was done
//                in it, and a file used there is work - while a folder the
//                system saw merely opened was looked into, and stays out as
//                it does when it is browsed in UltraFiler.
// MergeFilerHistory() makes one list of the two: newest first, each path once.
//
// SortSystemRecents() asks the disk - one status per entry - and an entry on
// a share that is gone can take the system many seconds to give up on, so it
// runs on a worker thread, never on the UI thread. A root that turned out to
// be unreachable is asked once (FilerDiskProbe), not once per file below it.
//
// doc-check: example
//   UltraCanvas::FilerHistoryLists recorded;
//   UltraCanvas::ReadFilerHistory(recorded);
//   for (const UltraCanvas::FilerHistoryItem& item :
//            recorded.Of(UltraCanvas::FilerHistoryKind::Folder)) {
//       // item.path, the folder last worked in first
//   }
//
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasFileLoader.h"      // SystemRecentFile
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSettingsFolder.h"  // UltraCanvasSettingsFolder

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

namespace UltraCanvas {

// ===== WHAT KIND OF THING WAS USED =====
// One most-recently-used list per kind; the values double as indexes into
// the lists, so keep them contiguous and starting at 0.
enum class FilerHistoryKind {
    File = 0,     // a document that was opened
    Folder,       // a folder that was worked in (not merely browsed)
    App           // an application / installer that was launched
};
constexpr size_t kFilerHistoryKindCount = 3;

inline size_t FilerHistoryKindIndex(FilerHistoryKind kind) {
    const size_t index = static_cast<size_t>(kind);
    return index < kFilerHistoryKindCount ? index : 0;
}

// The kind's name in history.txt.
inline const char* FilerHistoryKindName(FilerHistoryKind kind) {
    switch (kind) {
        case FilerHistoryKind::File:   return "file";
        case FilerHistoryKind::Folder: return "folder";
        case FilerHistoryKind::App:    return "app";
    }
    return "file";
}

inline bool ParseFilerHistoryKind(const std::string& name, FilerHistoryKind& out) {
    if (name == "file")   { out = FilerHistoryKind::File;   return true; }
    if (name == "folder") { out = FilerHistoryKind::Folder; return true; }
    if (name == "app")    { out = FilerHistoryKind::App;    return true; }
    return false;
}

// ===== ONE REMEMBERED PATH =====
struct FilerHistoryItem {
    std::string path;
    std::time_t lastUsed = 0;    // epoch seconds of the most recent use
    uint32_t    useCount = 0;    // how often it was used
};

// One file under two spellings: the system writes "C:\Users\..." where a path
// UltraFiler recorded may say "c:/Users/...". The key the two are compared by
// - never a path to open.
inline std::string FilerHistoryPathKey(const std::string& path) {
    std::string key = path;
#if defined(_WIN32) || defined(_WIN64)
    for (char& c : key) {
        if (c == '/') c = '\\';
        else if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
#endif
    // "C:\Work\" is "C:\Work"; a root ("/", "C:\") keeps its separator.
    while (key.size() > 1 && (key.back() == '/' || key.back() == '\\') &&
           !(key.size() == 3 && key[1] == ':'))
        key.pop_back();
    return key;
}

// ===== WHAT ULTRAFILER RECORDED =====
struct FilerHistoryLists {
    std::vector<FilerHistoryItem> items[kFilerHistoryKindCount];   // newest first
    // When each list was last cleared; 0 when it never was. What the system
    // saw used at or before it is not shown.
    std::time_t clearedAt[kFilerHistoryKindCount] = {};

    std::vector<FilerHistoryItem>& Of(FilerHistoryKind kind) {
        return items[FilerHistoryKindIndex(kind)];
    }
    const std::vector<FilerHistoryItem>& Of(FilerHistoryKind kind) const {
        return items[FilerHistoryKindIndex(kind)];
    }
    std::time_t ClearedAt(FilerHistoryKind kind) const {
        return clearedAt[FilerHistoryKindIndex(kind)];
    }
};

// The first field of the line that says when a list was cleared: a line of
// its own kind, so a release that does not know it skips it like any other it
// cannot read.
constexpr const char* kFilerHistoryClearedLine = "cleared";

// Where UltraFiler keeps it (UltraFilerHistory::GetHistoryPath); empty when the
// environment names no home for the settings folder.
inline std::filesystem::path FilerHistoryFile() {
    const std::filesystem::path shared = UltraCanvasSettingsFolder();
    if (shared.empty()) return {};
    return shared / "UltraFiler" / "history.txt";
}

// Reads the recorded lists, each newest first; false (and empty lists) when
// there is no file to read. `maxPerKind` bounds what a huge or hand-mangled
// file can make this allocate - a caller that wants fewer cuts the sorted
// list: capping the file's first N lines would not keep its N newest.
inline bool ReadFilerHistory(FilerHistoryLists& out,
                             const std::filesystem::path& file = FilerHistoryFile(),
                             size_t maxPerKind = 1000) {
    out = FilerHistoryLists();
    if (file.empty()) return false;
    std::ifstream in(file);
    if (!in.is_open()) return false;

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        // kind \t lastUsed \t useCount \t path   (the path may contain
        // anything but a tab, so it is taken as the rest of the line).
        const size_t t1 = line.find('\t');
        if (t1 == std::string::npos) continue;
        const size_t t2 = line.find('\t', t1 + 1);
        if (t2 == std::string::npos) continue;
        const size_t t3 = line.find('\t', t2 + 1);
        if (t3 == std::string::npos) continue;
        const std::time_t when = static_cast<std::time_t>(
                std::strtoll(line.substr(t1 + 1, t2 - t1 - 1).c_str(), nullptr, 10));

        FilerHistoryKind kind;
        if (line.compare(0, t1, kFilerHistoryClearedLine) == 0) {
            if (ParseFilerHistoryKind(line.substr(t3 + 1), kind))
                out.clearedAt[FilerHistoryKindIndex(kind)] = when;
            continue;
        }
        if (!ParseFilerHistoryKind(line.substr(0, t1), kind)) continue;

        FilerHistoryItem item;
        item.lastUsed = when;
        item.useCount = static_cast<uint32_t>(
                std::strtoul(line.substr(t2 + 1, t3 - t2 - 1).c_str(), nullptr, 10));
        item.path = line.substr(t3 + 1);
        if (item.path.empty()) continue;
        std::vector<FilerHistoryItem>& list = out.Of(kind);
        if (list.size() < maxPerKind) list.push_back(std::move(item));
    }

    // The file is written newest first, but a hand-edited one need not be.
    for (std::vector<FilerHistoryItem>& list : out.items) {
        std::stable_sort(list.begin(), list.end(),
                [](const FilerHistoryItem& a, const FilerHistoryItem& b) {
                    return a.lastUsed > b.lastUsed;
                });
    }
    return true;
}

// ===== ONE LIST OF THE TWO =====
// The paths of what UltraFiler recorded and what the system lists, most
// recently used first, each once, at most `limit`. The system's entries from
// before `clearedAt` are left out - the list is the system's and cannot be
// emptied - and so is every recorded path in `gone`. Asks nothing of the disk.
inline std::vector<std::string> MergeFilerHistory(const std::vector<FilerHistoryItem>& recorded,
                                                  const std::vector<FilerHistoryItem>& system,
                                                  std::time_t clearedAt, size_t limit,
                                                  const std::unordered_set<std::string>& gone = {}) {
    // Both lists by date. The recorded entries go in first and the sort is
    // stable, so of two uses in the same second UltraFiler's own leads; of
    // one file in both, the newer use is the row that stays.
    std::vector<const FilerHistoryItem*> rows;
    rows.reserve(recorded.size() + system.size());
    for (const FilerHistoryItem& item : recorded)
        if (!gone.count(item.path)) rows.push_back(&item);
    for (const FilerHistoryItem& item : system)
        if (item.lastUsed > clearedAt) rows.push_back(&item);
    std::stable_sort(rows.begin(), rows.end(),
            [](const FilerHistoryItem* a, const FilerHistoryItem* b) {
                return a->lastUsed > b->lastUsed;
            });

    std::vector<std::string> paths;
    paths.reserve(std::min(rows.size(), limit));
    std::unordered_set<std::string> shown;
    for (const FilerHistoryItem* row : rows) {
        if (paths.size() >= limit) break;
        if (!shown.insert(FilerHistoryPathKey(row->path)).second) continue;
        paths.push_back(row->path);
    }
    return paths;
}

// ===== WHAT THE SYSTEM LISTS =====
// Indexed by FilerHistoryKind, each newest first.
struct FilerSystemRecents {
    std::vector<FilerHistoryItem> lists[kFilerHistoryKindCount];
};

// Is this path an application - something that is started, not opened?
// `isDirectory` is what the disk says of it: an application bundle is a
// directory. Called on the worker thread.
using FilerApplicationTest = std::function<bool(const std::string& path, bool isDirectory)>;

// ===== IS IT STILL THERE =====
// Asks the disk for one path after the other and remembers which roots
// ("C:\", "\\server\share\", "/") answered: a file that is not there is
// either gone, or its whole drive is - and a drive that is gone costs a
// timeout per question. One probe serves one reading, on one thread.
class FilerDiskProbe {
public:
    // What is at `path`; false when nothing is, or nothing answers there.
    bool StatusOf(const std::filesystem::path& path, std::filesystem::file_status& status) {
        namespace fs = std::filesystem;
        const fs::path rootPath = path.root_path();
        const std::string root = PathToUtf8(rootPath);
        if (unreachableRoots.count(root)) return false;
        std::error_code ec;
        status = fs::status(path, ec);
        if (!ec && fs::exists(status)) {
            reachableRoots.insert(root);
            return true;
        }
        if (!reachableRoots.count(root)) {
            std::error_code rootError;
            if (rootPath.empty() || !fs::exists(rootPath, rootError) || rootError)
                unreachableRoots.insert(root);
            else
                reachableRoots.insert(root);
        }
        return false;
    }

    // Did the root of a path StatusOf() was asked about answer?
    bool RootAnswers(const std::filesystem::path& path) const {
        return !unreachableRoots.count(PathToUtf8(path.root_path()));
    }

private:
    std::unordered_set<std::string> reachableRoots;
    std::unordered_set<std::string> unreachableRoots;
};

// `recent` as ListSystemRecentFiles() gives it, newest first. Each list ends
// up with at most `limitPerKind` entries.
inline FilerSystemRecents SortSystemRecents(const std::vector<SystemRecentFile>& recent,
                                            size_t limitPerKind,
                                            const FilerApplicationTest& isApplication,
                                            FilerDiskProbe& disk) {
    namespace fs = std::filesystem;
    FilerSystemRecents sorted;
    std::vector<FilerHistoryItem>& files =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::File)];
    std::vector<FilerHistoryItem>& folders =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::Folder)];
    std::vector<FilerHistoryItem>& apps =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::App)];

    std::unordered_set<std::string> listedFolders;

    for (const SystemRecentFile& entry : recent) {
        if (files.size() >= limitPerKind && apps.size() >= limitPerKind) break;
        if (entry.path.empty()) continue;

        const fs::path path = PathFromUtf8(entry.path);
        fs::file_status status;
        if (!disk.StatusOf(path, status)) continue;

        const bool isDirectory = fs::is_directory(status);
        const bool application = isApplication && isApplication(entry.path, isDirectory);
        // A folder the system saw opened: looked into, not worked in.
        if (isDirectory && !application) continue;

        FilerHistoryItem item;
        item.path = entry.path;
        item.lastUsed = entry.lastUsed;
        std::vector<FilerHistoryItem>& list = application ? apps : files;
        if (list.size() < limitPerKind) list.push_back(item);
        // Starting an application is no work done in the folder it is
        // installed in.
        if (application) continue;

        // The folder the file lives in, once - at its newest file's date,
        // which is the first one met.
        if (folders.size() >= limitPerKind) continue;
        const std::string folder = PathToUtf8(path.parent_path());
        if (folder.empty()) continue;
        if (!listedFolders.insert(FilerHistoryPathKey(folder)).second) continue;
        FilerHistoryItem folderItem;
        folderItem.path = folder;
        folderItem.lastUsed = entry.lastUsed;
        folders.push_back(std::move(folderItem));
    }
    return sorted;
}

inline FilerSystemRecents SortSystemRecents(const std::vector<SystemRecentFile>& recent,
                                            size_t limitPerKind,
                                            const FilerApplicationTest& isApplication) {
    FilerDiskProbe disk;
    return SortSystemRecents(recent, limitPerKind, isApplication, disk);
}

} // namespace UltraCanvas

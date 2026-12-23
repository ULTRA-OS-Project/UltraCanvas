// Apps/UltraFiler/UltraFilerHistory.h
// Recently used files, folders and applications of UltraFiler — the data
// behind the toolbar's clock button (the History view with its Files /
// Folders / Apps tabs). Three most-recently-used lists, each capped, each
// entry remembering when it was last used and how often it was used.
// Persisted next to the settings (UltraFilerSettings::GetConfigDirectory())
// as a tab separated text file, so paths keep their '=' and spaces: saved
// whenever a list changes, read back once at start-up.
// How many entries a list keeps is Settings > Extras > History & Favorites'
// "Limit of entries" (UltraFilerSettings::historyMaxEntries), applied through
// SetLimit(); the cap is per section, so files cannot crowd out apps.
//
// What UltraFiler records is only what was used through UltraFiler. What was
// used in any other program - a document saved from a word processor, a
// download, a picture a messenger wrote - is in the system's own recent-files
// list, which the window reads off the UI thread and hands over with
// SetSystemItems(). Paths() answers with both: one list, newest first, one
// row per file, as long as the limit allows. The system's entries are never
// written to history.txt - the list is the system's, and is read again each
// in the background. "Clear History" cannot empty that list (it serves
// every other program too), so it remembers when it was asked instead
// (a "cleared" line in history.txt) and shows nothing the system saw used
// before that moment.
//
// Showing the lists asks nothing of the disk: ShownPaths() answers from
// memory. Which recorded entries are still there is found out off the UI
// thread (UltraFilerSystemRecents.h) and handed over with SetMissing() - a
// share that is gone takes the system many seconds to say so, and the clock
// button used to wait for it.
// Version: 1.3.0 - ShownPaths: the lists without touching the disk; SetMissing / ForgetMissing,
//                  which entries are gone being found out on a worker thread
// Version: 1.2.0 - the system's own recent files join the lists (SetSystemItems, a merged
//                  Paths()); Clear / ClearAll remember when, so they hide those too
// Version: 1.1.1 - a name outside the Windows code page is no longer forgotten
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "UltraFilerSettings.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace UltraCanvas {

// ===== WHAT KIND OF THING WAS USED =====
// One most-recently-used list per kind; the values double as indexes into
// UltraFilerHistory's lists, so keep them contiguous and starting at 0.
enum class FilerHistoryKind {
    File = 0,     // a document that was opened
    Folder,       // a folder that was worked in (not merely browsed)
    App           // an application / installer that was launched
};
constexpr size_t kFilerHistoryKindCount = 3;

// ===== ONE REMEMBERED PATH =====
struct FilerHistoryItem {
    std::string path;
    std::time_t lastUsed = 0;    // epoch seconds of the most recent use
    uint32_t    useCount = 0;    // how often it was used
};

class UltraFilerHistory {
public:
    // Longest list kept per kind; the oldest entries drop off the end. The
    // bounds and the default are the settings' own, so the slider on the
    // settings page and the trimming here cannot drift apart.
    static constexpr size_t kMinItemsPerKind =
            static_cast<size_t>(UltraFilerSettings::kMinHistoryEntries);
    static constexpr size_t kMaxItemsPerKind =
            static_cast<size_t>(UltraFilerSettings::kMaxHistoryEntries);
    static constexpr size_t kDefaultItemsPerKind =
            static_cast<size_t>(UltraFilerSettings::kDefaultHistoryEntries);

    // ===== THE LIMIT =====
    size_t Limit() const { return itemsPerKind; }

    // How many entries each list keeps, from the setting. A lowered limit
    // takes effect at once - the entries past it are dropped and the file
    // rewritten - rather than lingering on disk until some later restart
    // happens to trim them. Called before Load() at start-up (so the file is
    // read against the limit in force) and again whenever the setting moves.
    void SetLimit(size_t limit) {
        const size_t clamped = ClampLimit(limit);
        if (clamped == itemsPerKind) return;
        itemsPerKind = clamped;
        if (TrimToLimit()) Save();
    }

    // ===== RECORDING =====
    // Moves `path` to the front of its list (adding it when new) and saves.
    void Record(FilerHistoryKind kind, const std::string& path) {
        if (path.empty()) return;
        std::vector<FilerHistoryItem>& list = ListOf(kind);
        missing[IndexOf(kind)].erase(path);   // used just now, so it is there

        FilerHistoryItem item;
        item.path = path;
        auto it = std::find_if(list.begin(), list.end(),
                [&path](const FilerHistoryItem& i) { return i.path == path; });
        if (it != list.end()) {
            item.useCount = it->useCount;
            list.erase(it);
        }
        item.useCount += 1;
        item.lastUsed = std::time(nullptr);
        list.insert(list.begin(), std::move(item));
        if (list.size() > itemsPerKind) list.resize(itemsPerKind);
        Save();
    }

    // ===== THE SYSTEM'S OWN LIST =====
    // What the platform lists as used lately in any program, already sorted
    // into this history's kinds and newest first (UltraFilerSystemRecents.h
    // does both, off the UI thread, and leaves out what is no longer on
    // disk). Replaces the list handed over before. Says whether anything
    // changed, so a view on screen is redrawn only when it has something new
    // to show.
    bool SetSystemItems(FilerHistoryKind kind, std::vector<FilerHistoryItem> items) {
        std::vector<FilerHistoryItem>& list = systemLists[IndexOf(kind)];
        const bool same = list.size() == items.size() &&
                std::equal(list.begin(), list.end(), items.begin(),
                        [](const FilerHistoryItem& a, const FilerHistoryItem& b) {
                            return a.lastUsed == b.lastUsed && a.path == b.path;
                        });
        if (same) return false;
        list = std::move(items);
        return true;
    }

    const std::vector<FilerHistoryItem>& SystemItems(FilerHistoryKind kind) const {
        return systemLists[IndexOf(kind)];
    }

    // The moment the list was last cleared (0: never). What the system saw
    // used at or before it is not shown.
    std::time_t ClearedAt(FilerHistoryKind kind) const {
        return clearedAt[IndexOf(kind)];
    }

    // One file under two spellings: the system writes "C:\Users\..." where
    // a path UltraFiler recorded may say "c:/Users/...". The key the two are
    // compared by - never a path to open.
    static std::string PathKey(const std::string& path) {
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

    // ===== WHAT IS GONE FROM THE DISK =====
    // The recorded entries found missing, as they were when they were looked
    // for: they are left out of ShownPaths(), but stay recorded - a stick
    // that is pulled out, a share out of reach, comes back. Replaces what was
    // found missing before. An entry used again since it was looked for is
    // there, whatever the search said.
    void SetMissing(FilerHistoryKind kind, const std::vector<FilerHistoryItem>& gone) {
        std::unordered_set<std::string>& set = missing[IndexOf(kind)];
        set.clear();
        for (const FilerHistoryItem& item : gone) {
            const std::vector<FilerHistoryItem>& list = ListOf(kind);
            auto it = std::find_if(list.begin(), list.end(),
                    [&item](const FilerHistoryItem& i) { return i.path == item.path; });
            if (it != list.end() && it->lastUsed == item.lastUsed) set.insert(item.path);
        }
    }

    // Forgets the entries found missing, so the lists heal themselves as the
    // filesystem changes. Asked for when the view is looked at, not each time
    // the disk is checked behind it.
    void ForgetMissing(FilerHistoryKind kind) {
        std::unordered_set<std::string>& gone = missing[IndexOf(kind)];
        if (gone.empty()) return;
        std::vector<FilerHistoryItem>& list = ListOf(kind);
        const size_t before = list.size();
        list.erase(std::remove_if(list.begin(), list.end(),
                [&gone](const FilerHistoryItem& i) { return gone.count(i.path) > 0; }),
                list.end());
        gone.clear();
        if (list.size() != before) Save();
    }

    // ===== READING =====
    // The remembered paths, most recently used first: what UltraFiler
    // recorded and what the system lists (SetSystemItems), as one list with
    // one row per file, cut at the limit. Recorded entries that have
    // meanwhile disappeared from disk are forgotten here rather than shown as
    // dead tiles. Asks the disk for every recorded entry, on the calling
    // thread: the window shows ShownPaths() instead.
    std::vector<std::string> Paths(FilerHistoryKind kind) {
        std::vector<FilerHistoryItem> gone;
        std::error_code ec;
        for (const FilerHistoryItem& item : ListOf(kind)) {
            // The path is UTF-8. Handed over as a plain string, Windows read
            // it in the ANSI code page, found no such file for any name the
            // code page cannot hold (Thai, CJK, emoji) and dropped the entry.
            if (!std::filesystem::exists(UltraCanvas::PathFromUtf8(item.path), ec) || ec)
                gone.push_back(item);
            ec.clear();
        }
        SetMissing(kind, gone);
        ForgetMissing(kind);
        return ShownPaths(kind);
    }

    // The same list from memory: what was last found missing left out, and
    // nothing asked of the disk.
    std::vector<std::string> ShownPaths(FilerHistoryKind kind) const {
        const std::vector<FilerHistoryItem>& list = lists[IndexOf(kind)];
        const std::unordered_set<std::string>& gone = missing[IndexOf(kind)];
        // Both lists by date. The recorded entries go in first and the sort
        // is stable, so of two uses in the same second UltraFiler's own
        // leads; of one file in both, the newer use is the row that stays.
        const std::vector<FilerHistoryItem>& system = systemLists[IndexOf(kind)];
        const std::time_t cleared = clearedAt[IndexOf(kind)];
        std::vector<const FilerHistoryItem*> rows;
        rows.reserve(list.size() + system.size());
        for (const FilerHistoryItem& item : list)
            if (!gone.count(item.path)) rows.push_back(&item);
        for (const FilerHistoryItem& item : system)
            if (item.lastUsed > cleared) rows.push_back(&item);
        std::stable_sort(rows.begin(), rows.end(),
                [](const FilerHistoryItem* a, const FilerHistoryItem* b) {
                    return a->lastUsed > b->lastUsed;
                });

        std::vector<std::string> paths;
        paths.reserve(std::min(rows.size(), itemsPerKind));
        std::unordered_set<std::string> shown;
        for (const FilerHistoryItem* row : rows) {
            if (paths.size() >= itemsPerKind) break;
            if (!shown.insert(PathKey(row->path)).second) continue;
            paths.push_back(row->path);
        }
        return paths;
    }

    const std::vector<FilerHistoryItem>& Items(FilerHistoryKind kind) const {
        return lists[IndexOf(kind)];
    }

    // ===== CLEARING =====
    // Empties what UltraFiler recorded, and notes the moment: the system's
    // list is not UltraFiler's to empty, so what it holds from before now is
    // left out of the view instead.
    void Clear(FilerHistoryKind kind) {
        ListOf(kind).clear();
        missing[IndexOf(kind)].clear();
        clearedAt[IndexOf(kind)] = std::time(nullptr);
        Save();
    }

    void ClearAll() {
        const std::time_t now = std::time(nullptr);
        for (std::vector<FilerHistoryItem>& list : lists) list.clear();
        for (std::unordered_set<std::string>& gone : missing) gone.clear();
        for (std::time_t& cleared : clearedAt) cleared = now;
        Save();
    }

    bool IsEmpty() const {
        for (const std::vector<FilerHistoryItem>& list : lists)
            if (!list.empty()) return false;
        return true;
    }

    // ===== PERSISTENCE =====

    static std::string GetHistoryPath() {
        return UltraFilerSettings::GetConfigDirectory() + "/history.txt";
    }

    bool Load() {
        for (std::vector<FilerHistoryItem>& list : lists) list.clear();
        for (std::unordered_set<std::string>& gone : missing) gone.clear();
        for (std::time_t& cleared : clearedAt) cleared = 0;

        std::ifstream file(UltraCanvas::PathFromUtf8(GetHistoryPath()));
        if (!file.is_open()) return false;

        std::string line;
        while (std::getline(file, line)) {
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

            // "cleared <TAB> when <TAB> 0 <TAB> kind": the moment a list was
            // last cleared. A line of its own kind, so a release that does
            // not know it skips it like any other it cannot read.
            if (line.compare(0, t1, kClearedLine) == 0) {
                FilerHistoryKind clearedKind;
                if (ParseKind(line.substr(t3 + 1), clearedKind))
                    clearedAt[IndexOf(clearedKind)] = static_cast<std::time_t>(
                            std::strtoll(line.substr(t1 + 1, t2 - t1 - 1).c_str(), nullptr, 10));
                continue;
            }

            FilerHistoryKind kind;
            if (!ParseKind(line.substr(0, t1), kind)) continue;

            FilerHistoryItem item;
            item.lastUsed = static_cast<std::time_t>(
                    std::strtoll(line.substr(t1 + 1, t2 - t1 - 1).c_str(), nullptr, 10));
            item.useCount = static_cast<uint32_t>(
                    std::strtoul(line.substr(t2 + 1, t3 - t2 - 1).c_str(), nullptr, 10));
            item.path = line.substr(t3 + 1);
            if (item.path.empty()) continue;

            // Read against the hard ceiling rather than the current limit,
            // because the trimming happens below, after the sort: capping
            // here instead would keep a file's first N lines, and it is its
            // N newest entries that are wanted. The ceiling is still there to
            // bound what a huge or hand-mangled file can make this allocate.
            std::vector<FilerHistoryItem>& list = ListOf(kind);
            if (list.size() < kMaxItemsPerKind) list.push_back(std::move(item));
        }

        // The file is written newest first, but a hand-edited one need not be.
        for (std::vector<FilerHistoryItem>& list : lists) {
            std::stable_sort(list.begin(), list.end(),
                    [](const FilerHistoryItem& a, const FilerHistoryItem& b) {
                        return a.lastUsed > b.lastUsed;
                    });
        }
        // A file longer than the limit in force - the limit was lowered while
        // UltraFiler was not running, or the file was edited by hand - is
        // written back at its new length, the way Paths() writes back the
        // entries it found gone. What the view shows and what the file holds
        // then stay the same thing.
        if (TrimToLimit()) Save();
        return true;
    }

    bool Save() const {
        std::error_code ec;
        std::filesystem::create_directories(
                UltraCanvas::PathFromUtf8(UltraFilerSettings::GetConfigDirectory()), ec);
        if (ec) return false;

        std::ofstream file(UltraCanvas::PathFromUtf8(GetHistoryPath()));
        if (!file.is_open()) return false;

        file << "# UltraFiler History\n";
        file << "# kind<TAB>last used (epoch seconds)<TAB>use count<TAB>path\n";
        for (size_t k = 0; k < kFilerHistoryKindCount; ++k) {
            if (clearedAt[k] > 0)
                file << kClearedLine << '\t' << static_cast<long long>(clearedAt[k])
                     << "\t0\t" << KindName(static_cast<FilerHistoryKind>(k)) << '\n';
        }
        for (size_t k = 0; k < kFilerHistoryKindCount; ++k) {
            for (const FilerHistoryItem& item : lists[k]) {
                file << KindName(static_cast<FilerHistoryKind>(k)) << '\t'
                     << static_cast<long long>(item.lastUsed) << '\t'
                     << item.useCount << '\t' << item.path << '\n';
            }
        }
        return true;
    }

private:
    static size_t ClampLimit(size_t limit) {
        if (limit < kMinItemsPerKind) return kMinItemsPerKind;
        if (limit > kMaxItemsPerKind) return kMaxItemsPerKind;
        return limit;
    }

    // Drops whatever sits past the limit in every list. Says whether it had
    // anything to drop, so the caller only rewrites the file when it changed.
    bool TrimToLimit() {
        bool trimmed = false;
        for (std::vector<FilerHistoryItem>& list : lists) {
            if (list.size() <= itemsPerKind) continue;
            list.resize(itemsPerKind);
            trimmed = true;
        }
        return trimmed;
    }

    static size_t IndexOf(FilerHistoryKind kind) {
        const size_t index = static_cast<size_t>(kind);
        return index < kFilerHistoryKindCount ? index : 0;
    }

    std::vector<FilerHistoryItem>& ListOf(FilerHistoryKind kind) {
        return lists[IndexOf(kind)];
    }

    static const char* KindName(FilerHistoryKind kind) {
        switch (kind) {
            case FilerHistoryKind::File:   return "file";
            case FilerHistoryKind::Folder: return "folder";
            case FilerHistoryKind::App:    return "app";
        }
        return "file";
    }

    static bool ParseKind(const std::string& name, FilerHistoryKind& out) {
        if (name == "file")   { out = FilerHistoryKind::File;   return true; }
        if (name == "folder") { out = FilerHistoryKind::Folder; return true; }
        if (name == "app")    { out = FilerHistoryKind::App;    return true; }
        return false;
    }

    // The first field of the line that says when a list was cleared.
    static constexpr const char* kClearedLine = "cleared";

    std::vector<FilerHistoryItem> lists[kFilerHistoryKindCount];
    // What the system lists, per kind - never saved (see the file's head).
    std::vector<FilerHistoryItem> systemLists[kFilerHistoryKindCount];
    // The recorded paths last found gone from the disk, per kind (SetMissing).
    std::unordered_set<std::string> missing[kFilerHistoryKindCount];
    // When each list was last cleared; 0 when it never was.
    std::time_t clearedAt[kFilerHistoryKindCount] = {};
    size_t itemsPerKind = kDefaultItemsPerKind;
};

} // namespace UltraCanvas

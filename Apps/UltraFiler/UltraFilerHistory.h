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
// SetSystemItems(). ShownPaths() answers with both: one list, newest first, one
// row per file, as long as the limit allows. The system's entries are never
// written to history.txt - the list is the system's, and is read again each
// time in the background. "Clear History" cannot empty that list (it serves
// every other program too), so it remembers when it was asked instead
// (a "cleared" line in history.txt) and shows nothing the system saw used
// before that moment.
//
// Showing the lists asks nothing of the disk: ShownPaths() answers from
// memory. Which recorded entries are still there is found out off the UI
// thread (UltraFilerPathReading.h) and handed over - a share that is gone
// takes the system many seconds to say so, and the clock button used to wait
// for it. An entry that is not there now is left out of the view but stays
// recorded (SetMissing): the stick or the network drive it is on may come
// back. Only one that was deleted for certain is forgotten (Forget).
// Author: UltraCanvas Framework
#pragma once

#include "UltraFilerSettings.h"
#include "UltraCanvasFilerHistory.h"   // the lists' format, how the two are merged
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace UltraCanvas {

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
    // into this history's kinds and newest first (UltraCanvasFilerHistory.h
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
        return FilerHistoryPathKey(path);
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

    // Forgets entries whose file was deleted for certain (CheckHistoryItems),
    // as they were when they were looked for: one used again since stays.
    // Returns how many went.
    size_t Forget(FilerHistoryKind kind, const std::vector<FilerHistoryItem>& deleted) {
        std::vector<FilerHistoryItem>& list = ListOf(kind);
        size_t forgotten = 0;
        for (const FilerHistoryItem& item : deleted) {
            auto it = std::find_if(list.begin(), list.end(),
                    [&item](const FilerHistoryItem& i) { return i.path == item.path; });
            if (it == list.end() || it->lastUsed != item.lastUsed) continue;
            missing[IndexOf(kind)].erase(item.path);
            list.erase(it);
            ++forgotten;
        }
        if (forgotten > 0) Save();
        return forgotten;
    }

    // ===== READING =====
    // The remembered paths, most recently used first: what UltraFiler
    // recorded and what the system lists (SetSystemItems), as one list with
    // one row per file, cut at the limit. From memory: what was last found
    // missing (SetMissing) is left out, and nothing is asked of the disk.
    std::vector<std::string> ShownPaths(FilerHistoryKind kind) const {
        const size_t k = IndexOf(kind);
        return MergeFilerHistory(lists[k], systemLists[k], clearedAt[k], itemsPerKind, missing[k]);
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
        // Read against the hard ceiling rather than the current limit, because
        // the trimming happens below, after the sort: capping the reading
        // would keep a file's first N lines, and it is its N newest entries
        // that are wanted.
        FilerHistoryLists read;
        const bool there = ReadFilerHistory(read, UltraCanvas::PathFromUtf8(GetHistoryPath()),
                                            kMaxItemsPerKind);
        for (size_t k = 0; k < kFilerHistoryKindCount; ++k) {
            lists[k] = std::move(read.items[k]);
            clearedAt[k] = read.clearedAt[k];
            missing[k].clear();
        }
        if (!there) return false;
        // A file longer than the limit in force - the limit was lowered while
        // UltraFiler was not running, or the file was edited by hand - is
        // written back at its new length, so what the view shows and what the
        // file holds stay the same thing.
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
                file << kFilerHistoryClearedLine << '\t' << static_cast<long long>(clearedAt[k])
                     << "\t0\t" << FilerHistoryKindName(static_cast<FilerHistoryKind>(k)) << '\n';
        }
        for (size_t k = 0; k < kFilerHistoryKindCount; ++k) {
            for (const FilerHistoryItem& item : lists[k]) {
                file << FilerHistoryKindName(static_cast<FilerHistoryKind>(k)) << '\t'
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

    static size_t IndexOf(FilerHistoryKind kind) { return FilerHistoryKindIndex(kind); }

    std::vector<FilerHistoryItem>& ListOf(FilerHistoryKind kind) {
        return lists[IndexOf(kind)];
    }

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

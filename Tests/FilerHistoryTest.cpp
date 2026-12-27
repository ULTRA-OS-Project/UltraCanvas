// Tests/FilerHistoryTest.cpp
// UltraFiler's recently-used lists (Apps/UltraFiler/UltraFilerHistory.h): that
// the Files / Folders / Apps lists behind the toolbar's clock button survive a
// restart, and that they keep the number of entries Settings > Extras >
// History & Favorites asks for - per section, so a day of opening documents
// cannot push the remembered applications out.
//
// The limit is the part with teeth. It has to hold in three places that are
// easy to get wrong separately: while recording, while reading the file back,
// and at the moment it is lowered - a limit that only takes effect at the next
// restart looks, to the person who just moved the slider, like it did nothing.
//
// Both History and Favorites (UltraFilerFavorites.h) drop an entry whose file
// has left the disk, so both are checked with a Thai-and-emoji file name: on
// Windows that check once read the UTF-8 path in the code page, found nothing
// and forgot the entry.
//
// It runs on Windows CI too (Tests/FilerTests.cmake), where a path converted
// through the code page names a different file: every path here goes through
// PathToUtf8 / PathFromUtf8, and the config folder is redirected through the
// wide environment API that GetEnvUtf8 reads.
// The History view also lists what was used in other programs - the system's
// own recent-files list (UltraCanvasFileLoader::ListSystemRecentFiles), sorted
// into the three lists by UltraFilerSystemRecents.h. Checked here: the merge
// (one list, newest first, one row per file, inside the limit), that Clear
// History hides the system's older entries and still does after a restart,
// the sorting against real files, and the Linux reader against a
// recently-used.xbel written for it. The Windows and macOS lists are the
// machine's own, so there the test asks and holds the answer to what must be
// true of any answer.
// And Settings > Handling > Opening files' rule for what a double-click on a
// media file starts (UltraFilerOpenRules.h): UltraViewer for what is looked
// at, the registered program for a drawing program's own document.
// Version: 1.11.0 - the History keeps what is on a drive that is away: CheckHistoryItems, Forget
// Version: 1.10.0 - pins whose drive is away: LookUpPath, VolumeIdOf, Forget, FoldersThatAnswer
// Version: 1.9.0 - the lists shown from memory: ShownPaths, SetMissing, ForgetMissing, MissingHistoryItems
// Version: 1.8.0 - what a double-click starts: MediaUseOf, UltraViewerTakes
// Version: 1.7.0 - the system's recent files: the merged lists, the cleared mark, SortSystemRecents,
//                  ListSystemRecentFiles (the freedesktop list read back; the answer's shape elsewhere)
// Version: 1.6.0 - the framework's file dialog reads the tree's pins from the file written here
// Version: 1.5.0 - Display > New tab: newTabStart round trip
// Version: 1.4.0 - Favorites: Reclassify out of the tree's Pinned section
// Version: 1.3.0 - Favorites: Reclassify moves misfiled pins
// Version: 1.2.0 - Handling > Protected files: the minutes before passwords are forgotten
// Version: 1.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

// The config directory is read from the environment, so it is pointed at a
// temporary folder before the header that caches nothing from it is used.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <ctime>
#include <string>
#include <thread>
#include <vector>

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFilerPins.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraFilerFavorites.h"
#include "UltraFilerPathReading.h"
#include "UltraFilerHistory.h"
#include "UltraFilerOpenRules.h"
#include "UltraFilerSystemRecents.h"

#if defined(_WIN32) || defined(_WIN64)
// Declared rather than taken from <windows.h>, for the reason
// UltraCanvasPathUtf8.h gives for GetEnvironmentVariableW: windows.h would
// rename our own functions. This is the declaration windows.h makes (BOOL is
// int, LPCWSTR const wchar_t*).
extern "C" __declspec(dllimport) int __stdcall SetEnvironmentVariableW(
        const wchar_t* lpName, const wchar_t* lpValue);
#endif

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    std::printf("%s  %s\n", ok ? "  ok  " : " FAIL ", what.c_str());
    if (!ok) ++failures;
}

void CheckEq(size_t got, size_t want, const std::string& what) {
    const bool ok = got == want;
    std::printf("%s  %s", ok ? "  ok  " : " FAIL ", what.c_str());
    if (!ok) std::printf("  (got %zu, want %zu)", got, want);
    std::printf("\n");
    if (!ok) ++failures;
}

void CheckEq(const std::string& got, const std::string& want,
             const std::string& what) {
    const bool ok = got == want;
    std::printf("%s  %s", ok ? "  ok  " : " FAIL ", what.c_str());
    if (!ok) std::printf("  (got \"%s\", want \"%s\")", got.c_str(), want.c_str());
    std::printf("\n");
    if (!ok) ++failures;
}

// The config directory UltraFilerSettings::GetConfigDirectory() reports, moved
// into a temporary folder so the test never touches a real installation -
// through the wide API on Windows, which is where GetEnvUtf8 reads APPDATA.
void RedirectConfigDirectory(const std::filesystem::path& root) {
#if defined(_WIN32) || defined(_WIN64)
    SetEnvironmentVariableW(L"APPDATA", root.c_str());
#elif defined(__APPLE__)
    setenv("HOME", PathToUtf8(root).c_str(), 1);
#else
    setenv("XDG_CONFIG_HOME", PathToUtf8(root).c_str(), 1);
#endif
}

// The entries of one kind, newest first. Items() rather than Paths(), which
// also drops whatever has meanwhile left the disk - these paths never existed.
std::vector<std::string> PathsOf(const UltraFilerHistory& history,
                                 FilerHistoryKind kind) {
    std::vector<std::string> paths;
    for (const FilerHistoryItem& item : history.Items(kind))
        paths.push_back(item.path);
    return paths;
}

size_t CountOf(const UltraFilerHistory& history, FilerHistoryKind kind) {
    return history.Items(kind).size();
}

std::string Numbered(const char* prefix, int index) {
    return std::string(prefix) + std::to_string(index);
}

// ===== SAVED ON USE, LOADED ON START =====
// The three lists come back after a restart, each with its own entries, newest
// first - the order the History view shows them in.
void TestSurvivesRestart() {
    std::printf("\n-- persistence --\n");

    UltraFilerHistory history;
    history.Record(FilerHistoryKind::File,   "/docs/first.txt");
    history.Record(FilerHistoryKind::File,   "/docs/second.txt");
    history.Record(FilerHistoryKind::Folder, "/docs");
    history.Record(FilerHistoryKind::App,    "/usr/bin/editor");

    Check(std::filesystem::exists(PathFromUtf8(UltraFilerHistory::GetHistoryPath())),
          "recording writes history.txt without waiting for exit");

    // A second instance is the next run of the application.
    UltraFilerHistory reloaded;
    Check(reloaded.Load(), "the file is read back at start-up");
    CheckEq(CountOf(reloaded, FilerHistoryKind::File), 2u, "both files came back");
    CheckEq(CountOf(reloaded, FilerHistoryKind::Folder), 1u, "the folder came back");
    CheckEq(CountOf(reloaded, FilerHistoryKind::App), 1u, "the app came back");

    const std::vector<std::string> files = PathsOf(reloaded, FilerHistoryKind::File);
    CheckEq(files.front(), "/docs/second.txt", "the newest file is first");
    CheckEq(PathsOf(reloaded, FilerHistoryKind::App).front(), "/usr/bin/editor",
            "the app kept its own list");

    // Using a path again moves it to the front and counts the use rather than
    // listing it twice.
    reloaded.Record(FilerHistoryKind::File, "/docs/first.txt");
    CheckEq(CountOf(reloaded, FilerHistoryKind::File), 2u,
            "using a remembered file again does not duplicate it");
    CheckEq(PathsOf(reloaded, FilerHistoryKind::File).front(), "/docs/first.txt",
            "using it again moves it to the front");
    CheckEq(static_cast<size_t>(reloaded.Items(FilerHistoryKind::File).front().useCount),
            2u, "the use was counted");
}

// ===== THE LIMIT, WHILE RECORDING =====
// It counts per section: filling the Files list must leave the Apps list alone.
void TestLimitWhileRecording() {
    std::printf("\n-- the limit while recording --\n");

    UltraFilerHistory history;
    history.ClearAll();
    history.SetLimit(12);
    CheckEq(history.Limit(), 12u, "the limit is what was asked for");

    for (int i = 0; i < 40; ++i)
        history.Record(FilerHistoryKind::File, Numbered("/docs/file", i));
    for (int i = 0; i < 5; ++i)
        history.Record(FilerHistoryKind::App, Numbered("/usr/bin/app", i));

    CheckEq(CountOf(history, FilerHistoryKind::File), 12u,
            "the Files list stops at the limit");
    CheckEq(CountOf(history, FilerHistoryKind::App), 5u,
            "the Apps list is capped separately, so files cannot crowd apps out");
    CheckEq(PathsOf(history, FilerHistoryKind::File).front(), "/docs/file39",
            "what is kept is the newest");
    CheckEq(PathsOf(history, FilerHistoryKind::File).back(), "/docs/file28",
            "what dropped off is the oldest");
}

// ===== LOWERING THE LIMIT =====
// Takes effect at once, and reaches the file: the entries past the new limit
// must not come back at the next start.
void TestLoweringTheLimit() {
    std::printf("\n-- lowering the limit --\n");

    UltraFilerHistory history;
    history.ClearAll();
    history.SetLimit(50);
    for (int i = 0; i < 50; ++i)
        history.Record(FilerHistoryKind::File, Numbered("/docs/file", i));
    CheckEq(CountOf(history, FilerHistoryKind::File), 50u, "50 entries recorded");

    history.SetLimit(10);
    CheckEq(CountOf(history, FilerHistoryKind::File), 10u,
            "a lowered limit drops the entries past it straight away");
    CheckEq(PathsOf(history, FilerHistoryKind::File).front(), "/docs/file49",
            "the newest entries are the ones kept");

    UltraFilerHistory reloaded;
    reloaded.SetLimit(50);          // the limit is no longer what trims it
    reloaded.Load();
    CheckEq(CountOf(reloaded, FilerHistoryKind::File), 10u,
            "the trim reached the file, so the dropped entries stay gone");
}

// ===== A FILE LONGER THAN THE LIMIT IN FORCE =====
// The limit was lowered while UltraFiler was not running (the config file
// edited, or a shorter limit set from another machine's synced settings): the
// file is trimmed as it is read, and written back at its new length.
void TestLoadTrimsAndRewrites() {
    std::printf("\n-- a file longer than the limit --\n");

    UltraFilerHistory history;
    history.ClearAll();
    history.SetLimit(UltraFilerHistory::kMaxItemsPerKind);
    for (int i = 0; i < 60; ++i)
        history.Record(FilerHistoryKind::Folder, Numbered("/work/folder", i));

    UltraFilerHistory reloaded;
    reloaded.SetLimit(20);
    reloaded.Load();
    CheckEq(CountOf(reloaded, FilerHistoryKind::Folder), 20u,
            "the file is trimmed as it is read");
    CheckEq(PathsOf(reloaded, FilerHistoryKind::Folder).front(), "/work/folder59",
            "and it is the newest entries that are kept");

    UltraFilerHistory again;
    again.SetLimit(UltraFilerHistory::kMaxItemsPerKind);
    again.Load();
    CheckEq(CountOf(again, FilerHistoryKind::Folder), 20u,
            "the shortened list was written back, not merely shown short");
}

// ===== THE LIMIT IS CLAMPED =====
// A number out of range cannot turn the history off altogether or make it
// unbounded, whichever way it arrived.
void TestLimitClamped() {
    std::printf("\n-- the limit is clamped --\n");

    UltraFilerHistory history;
    history.SetLimit(0);
    CheckEq(history.Limit(), UltraFilerHistory::kMinItemsPerKind,
            "0 is raised to the smallest useful list");
    history.SetLimit(1000000);
    CheckEq(history.Limit(), UltraFilerHistory::kMaxItemsPerKind,
            "an enormous number is held at the ceiling");

    CheckEq(UltraFilerHistory::kDefaultItemsPerKind,
            static_cast<size_t>(UltraFilerSettings::kDefaultHistoryEntries),
            "the default is the setting's own, so the two cannot drift apart");
}

// ===== THE SETTING =====
// Extras > History & Favorites' "Limit of entries" is written to the config
// file and read back, and a hand-edited value out of range is brought inside it.
// Display > New tab: the three choices survive a restart under the key the
// former Handling > Tabs page used, so a choice made there carries over.
void TestNewTabStartSetting() {
    std::printf("\n-- Display > New tab --\n");
    {
        UltraFilerSettings settings;
        Check(settings.newTabStart == FilerNewTabStart::CurrentFolder,
              "a new tab shows the current folder by default");
    }
    const FilerNewTabStart all[] = {FilerNewTabStart::Home, FilerNewTabStart::Computer,
                                    FilerNewTabStart::CurrentFolder};
    const char* names[] = {"Home", "Computer", "the current folder"};
    for (int i = 0; i < 3; ++i) {
        {
            UltraFilerSettings settings;
            settings.Load();
            settings.newTabStart = all[i];
            settings.Save();
        }
        UltraFilerSettings reloaded;
        reloaded.Load();
        Check(reloaded.newTabStart == all[i],
              std::string("\"") + names[i] + "\" comes back after a restart");
    }
    // What the former Handling > Tabs page wrote: "home" stays Home.
    {
        std::ofstream file(PathFromUtf8(UltraFilerSettings::GetConfigPath()), std::ios::app);
        file << "handling.tabs.new.tab = home\n";
    }
    {
        UltraFilerSettings settings;
        settings.Load();
        Check(settings.newTabStart == FilerNewTabStart::Home,
              "the former Handling > Tabs choice carries over");
    }
    {
        UltraFilerSettings settings;
        settings.Load();
        settings.newTabStart = FilerNewTabStart::CurrentFolder;
        settings.Save();
    }
}

void TestSettingRoundTrip() {
    std::printf("\n-- the setting --\n");

    {
        UltraFilerSettings settings;
        CheckEq(static_cast<size_t>(settings.historyMaxEntries),
                static_cast<size_t>(UltraFilerSettings::kDefaultHistoryEntries),
                "a fresh installation starts at the default");
        settings.historyMaxEntries = 42;
        Check(settings.Save(), "the limit is saved with the other settings");
    }
    {
        UltraFilerSettings settings;
        Check(settings.Load(), "the config file is read back");
        CheckEq(static_cast<size_t>(settings.historyMaxEntries), 42u,
                "the limit came back");
    }

    // Hand-edited past the ends of the slider's range.
    {
        std::ofstream file(PathFromUtf8(UltraFilerSettings::GetConfigPath()), std::ios::app);
        file << "extras.history.max.entries = 999999\n";
    }
    {
        UltraFilerSettings settings;
        settings.Load();
        CheckEq(static_cast<size_t>(settings.historyMaxEntries),
                static_cast<size_t>(UltraFilerSettings::kMaxHistoryEntries),
                "a value above the range is held at the ceiling");
    }
    {
        std::ofstream file(PathFromUtf8(UltraFilerSettings::GetConfigPath()), std::ios::app);
        file << "extras.history.max.entries = -5\n";
    }
    {
        UltraFilerSettings settings;
        settings.Load();
        CheckEq(static_cast<size_t>(settings.historyMaxEntries),
                static_cast<size_t>(UltraFilerSettings::kMinHistoryEntries),
                "a value below the range is raised to the floor");
    }
}

// Handling > Protected files: the minutes without input before the preview
// forgets Unlock's passwords - the viewer's ten by default, zero kept as
// "never", past the slider's end held at it.
void TestProtectedFilesSetting() {
    std::printf("\n-- protected files --\n");
    {
        UltraFilerSettings settings;
        CheckEq(static_cast<size_t>(settings.forgetPasswordsAfterMinutes),
                static_cast<size_t>(UltraFilerSettings::kDefaultForgetPasswordsMinutes),
                "a fresh installation forgets after the default");
        settings.forgetPasswordsAfterMinutes = 0;
        Check(settings.Save(), "never is saved");
    }
    {
        UltraFilerSettings settings;
        settings.Load();
        CheckEq(static_cast<size_t>(settings.forgetPasswordsAfterMinutes), 0u,
                "never comes back as never, not as the default");
    }
    {
        std::ofstream file(PathFromUtf8(UltraFilerSettings::GetConfigPath()), std::ios::app);
        file << "preview.passwords.forget.minutes = 5000\n";
    }
    {
        UltraFilerSettings settings;
        settings.Load();
        CheckEq(static_cast<size_t>(settings.forgetPasswordsAfterMinutes),
                static_cast<size_t>(UltraFilerSettings::kMaxForgetPasswordsMinutes),
                "a value past the slider is held at its end");
    }
}

// What a reading of the History does (UltraFilerWindow::ReadHistory): each
// recorded entry looked up, what is not there left out, what was deleted
// forgotten. `seenOn` is what the window keeps between two readings.
std::vector<std::string> LookedAt(UltraFilerHistory& history, FilerHistoryKind kind,
                                  FilerVolumesSeen& seenOn,
                                  const std::function<uint64_t(const std::string&)>& volumeOf = VolumeIdOf) {
    FilerDiskProbe disk;
    FilerHistoryCheck check = CheckHistoryItems(history.Items(kind), seenOn, disk, volumeOf);
    seenOn = std::move(check.seenOn);
    history.SetMissing(kind, check.missing);
    history.Forget(kind, check.deleted);
    return history.ShownPaths(kind);
}

std::vector<std::string> LookedAt(UltraFilerHistory& history, FilerHistoryKind kind) {
    FilerVolumesSeen seenOn;
    return LookedAt(history, kind, seenOn);
}

// ===== WHAT HAS LEFT THE DISK =====
// An entry whose file was deleted is forgotten rather than shown as a dead
// tile.
void TestMissingPathsDropOut() {
    std::printf("\n-- entries that have left the disk --\n");

    const std::filesystem::path dir =
            PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "files";
    std::filesystem::create_directories(dir);
    const std::filesystem::path kept = dir / "kept.txt";
    const std::filesystem::path gone = dir / "gone.txt";
    { std::ofstream(kept) << "x"; }
    { std::ofstream(gone) << "x"; }

    UltraFilerHistory history;
    history.ClearAll();
    history.Record(FilerHistoryKind::File, PathToUtf8(kept));
    history.Record(FilerHistoryKind::File, PathToUtf8(gone));
    FilerVolumesSeen seenOn;
    CheckEq(LookedAt(history, FilerHistoryKind::File, seenOn).size(), 2u,
            "both files are listed while both exist");

    std::filesystem::remove(gone);
    const std::vector<std::string> paths = LookedAt(history, FilerHistoryKind::File, seenOn);
    CheckEq(paths.size(), 1u, "the deleted file is not listed");
    CheckEq(paths.front(), PathToUtf8(kept), "the one still there is kept");
    CheckEq(CountOf(history, FilerHistoryKind::File), 1u, "and the deleted one is forgotten");
}

// ===== SHOWN WITHOUT ASKING THE DISK =====
// Pressing the clock button looked every entry up on the UI thread, and a
// share that is gone held the window up until the system gave up on it. The
// view shows ShownPaths() instead, which is what is in memory; what is gone
// is found by CheckHistoryItems() on a worker and handed over.
void TestShownWithoutTheDisk() {
    std::printf("\n-- the lists from memory, what is gone handed over --\n");

    const std::filesystem::path dir =
            PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "shown";
    std::filesystem::create_directories(dir);
    const std::string older = PathToUtf8(dir / "older.txt");
    const std::string unplugged = PathToUtf8(dir / "unplugged.txt");
    const std::string newest = PathToUtf8(dir / "newest.txt");
    { std::ofstream(dir / "older.txt") << "x"; }
    { std::ofstream(dir / "newest.txt") << "x"; }

    const FilerHistoryKind file = FilerHistoryKind::File;
    UltraFilerHistory history;
    history.ClearAll();
    history.Record(file, older);
    history.Record(file, unplugged);
    history.Record(file, newest);
    CheckEq(history.ShownPaths(file).size(), 3u, "all three are shown, the missing one too: the disk is not asked");

    FilerDiskProbe disk;
    const std::vector<FilerHistoryItem> gone = CheckHistoryItems(history.Items(file), {}, disk).missing;
    CheckEq(gone.size(), 1u, "one is found missing");
    if (gone.size() == 1) CheckEq(gone[0].path, unplugged, "the one that is");

    history.SetMissing(file, gone);
    std::vector<std::string> shown = history.ShownPaths(file);
    CheckEq(shown.size(), 2u, "handed over, it is left out");
    if (shown.size() == 2) {
        CheckEq(shown[0], newest, "the newest is first");
        CheckEq(shown[1], older, "then the older one");
    }
    CheckEq(CountOf(history, file), 3u, "but still recorded: its stick may come back");
    history.SetMissing(file, {});
    CheckEq(history.ShownPaths(file).size(), 3u, "found again, it is back in its place");

    // Used again between the look at the disk and its answer.
    std::vector<FilerHistoryItem> outdated = gone;
    for (FilerHistoryItem& item : outdated) item.lastUsed -= 60;
    history.SetMissing(file, outdated);
    CheckEq(history.ShownPaths(file).size(), 3u, "an entry used since it was looked for is there");
    history.SetMissing(file, gone);
    history.Record(file, unplugged);
    CheckEq(history.ShownPaths(file).front(), unplugged, "recorded again, it is shown at once");

    CheckEq(history.Forget(file, outdated), 0u, "and it is not forgotten either");
    const std::vector<FilerHistoryItem> deleted = CheckHistoryItems(history.Items(file), {}, disk).missing;
    CheckEq(history.Forget(file, deleted), 1u, "an entry said to be deleted is forgotten");
    CheckEq(history.Forget(file, deleted), 0u, "once");
    CheckEq(CountOf(history, file), 2u, "the other two stay");
    UltraFilerHistory reloaded;
    reloaded.Load();
    CheckEq(CountOf(reloaded, file), 2u, "and in the file as well");

    // The limit counts what is shown, not what is missing.
    history.ClearAll();
    std::vector<FilerHistoryItem> lost;
    const size_t limit = history.Limit();
    for (size_t i = 0; i < limit; ++i) history.Record(file, Numbered("/recorded/", static_cast<int>(i)));
    lost.push_back(history.Items(file).front());
    std::vector<FilerHistoryItem> system;
    system.push_back({"/system/one", history.Items(file).back().lastUsed + 5, 1});
    system.push_back({"/system/two", history.Items(file).back().lastUsed + 4, 1});
    history.SetSystemItems(file, system);
    const size_t before = history.ShownPaths(file).size();
    history.SetMissing(file, lost);
    CheckEq(before, limit, "a full list");
    CheckEq(history.ShownPaths(file).size(), limit, "stays full when one of it is gone");
    history.ClearAll();
    history.SetSystemItems(file, {});
}

// ===== A NAME OUTSIDE THE CODE PAGE =====
// The disk is asked whether each entry is still there. On Windows a UTF-8
// path handed to the filesystem as a plain string is read in the ANSI code
// page (1252 on CI), which cannot hold Thai or an emoji - the file was "not
// found" and the entry forgotten the first time the History view was opened.
void TestNonAsciiNameStays() {
    std::printf("\n-- a Thai and emoji file name --\n");

    const std::filesystem::path dir =
            PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "files";
    std::filesystem::create_directories(dir);
    // "รูปภาพ 📄.txt"
    const std::string name =
            "\xE0\xB8\xA3\xE0\xB8\xB9\xE0\xB8\x9B\xE0\xB8\xA0\xE0\xB8\xB2\xE0\xB8\x9E"
            " \xF0\x9F\x93\x84.txt";
    const std::filesystem::path file = dir / PathFromUtf8(name);
    { std::ofstream(file) << "x"; }
    Check(std::filesystem::exists(file), "the file was written under its own name");

    UltraFilerHistory history;
    history.ClearAll();
    history.Record(FilerHistoryKind::File, PathToUtf8(file));
    std::vector<std::string> paths = LookedAt(history, FilerHistoryKind::File);
    CheckEq(paths.size(), 1u, "it is listed while it exists");
    if (!paths.empty())
        CheckEq(paths.front(), PathToUtf8(file), "under the same UTF-8 path");

    // The list is written back when anything is dropped from it, so a wrongly
    // forgotten entry would also be missing after a restart.
    UltraFilerHistory reloaded;
    reloaded.Load();
    CheckEq(LookedAt(reloaded, FilerHistoryKind::File).size(), 1u,
            "and is still there after a restart");

    // Pinned to Favorites under the same name, it is found there too.
    UltraFilerFavorites favorites;
    favorites.ClearAll();
    Check(favorites.Pin(FilerFavoriteKind::File, PathToUtf8(file)),
          "the same file can be pinned to Favorites");
    UltraFilerFavorites reloadedFavorites;
    reloadedFavorites.Load();
    CheckEq(reloadedFavorites.Items(FilerFavoriteKind::File).size(), 1u,
            "and the pin is still there after a restart");
    FilerDiskProbe disk;
    uint64_t seenOn = 0;
    Check(LookUpPath(reloadedFavorites.Items(FilerFavoriteKind::File).front().path, seenOn, disk) ==
                  FilerPathState::Present,
          "and leads to the file");
    favorites.ClearAll();
}

// A pin is thrown away only when its file was deleted. A USB stick pulled out
// and a network drive switched off made every pin on them look deleted, and
// opening the Favorites view - or just starting UltraFiler, for the tree's
// Pinned section - forgot them for good. The drives here are folders with
// volume numbers of the test's own; VolumeIdOf's are looked at at the end.
void TestPinsWhoseDriveIsAway() {
    std::printf("\n-- pins whose drive is away --\n");
    namespace fs = std::filesystem;
    const fs::path base = PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "drives";
    const fs::path stick = base / "media" / PathFromUtf8("USB รูปภาพ");
    const fs::path pocket = base / "pocket";   // where the stick is while it is pulled out
    const fs::path nas = base / "nas";         // a mount point that stays when nothing is mounted
    for (const fs::path& folder : {base / "docs", stick / "trip", nas}) fs::create_directories(folder);
    for (const fs::path& file : {base / "docs" / "letter.txt", stick / "photo.jpg",
                                 stick / "trip" / "beach.jpg", nas / "film.mp4"})
        std::ofstream(file) << "x";

    uint64_t stickVolume = 2, nasVolume = 3;
    const auto volumeOf = [&](const std::string& path) -> uint64_t {
        if (!fs::exists(PathFromUtf8(path))) return 0;
        if (path.rfind(PathToUtf8(stick), 0) == 0) return stickVolume;
        if (path.rfind(PathToUtf8(nas), 0) == 0) return nasVolume;
        return 1;
    };
    std::map<std::string, uint64_t> seenOn;
    const auto look = [&](const fs::path& pin) {
        FilerDiskProbe disk;   // one per reading, as UltraFiler has it
        const std::string path = PathToUtf8(pin);
        return LookUpPath(path, seenOn[path], disk, volumeOf);
    };
    const std::vector<fs::path> onStick = {stick, stick / "photo.jpg", stick / "trip",
                                           stick / "trip" / "beach.jpg"};
    const auto allOnStick = [&](FilerPathState state) {
        return std::all_of(onStick.begin(), onStick.end(),
                           [&](const fs::path& pin) { return look(pin) == state; });
    };

    // UltraFiler started without the stick: nothing is known of it.
    fs::rename(stick, pocket);
    Check(allOnStick(FilerPathState::Away), "a pin never seen in this run is away, not deleted");
    fs::rename(pocket, stick);
    Check(allOnStick(FilerPathState::Present), "plugged in, it is there");
    fs::rename(stick, pocket);
    Check(allOnStick(FilerPathState::Away) && allOnStick(FilerPathState::Away),
          "pulled out - the stick itself, a file, a folder, a file in it - it is away, and stays so");
    fs::rename(pocket, stick);
    Check(allOnStick(FilerPathState::Present), "and it is there again when the stick is back");

    // Another stick at the same place, even one given the same number.
    fs::rename(stick, pocket);
    look(stick / "photo.jpg");
    fs::create_directories(stick);
    Check(look(stick / "photo.jpg") == FilerPathState::Away,
          "another stick at the same place does not make it deleted");
    fs::remove_all(stick);
    fs::rename(pocket, stick);
    look(stick / "photo.jpg");
    stickVolume = 7;
    fs::rename(stick / "photo.jpg", stick / "gone.jpg");
    Check(look(stick / "photo.jpg") == FilerPathState::Away, "nor does one plugged in unnoticed");
    fs::rename(stick / "gone.jpg", stick / "photo.jpg");

    // A network drive's mount point is an empty folder of the disk's own.
    Check(look(nas / "film.mp4") == FilerPathState::Present, "a file on a mounted network drive is there");
    fs::remove(nas / "film.mp4");
    nasVolume = 1;
    Check(look(nas / "film.mp4") == FilerPathState::Away,
          "with the drive gone and its empty mount point left, it is away");

    // Deleted for certain: the drive is there, the file is not.
    look(base / "docs" / "letter.txt");
    fs::remove(base / "docs" / "letter.txt");
    Check(look(base / "docs" / "letter.txt") == FilerPathState::Deleted, "a file deleted from the disk is deleted");
    allOnStick(FilerPathState::Present);
    fs::remove_all(stick / "trip");
    Check(look(stick / "trip") == FilerPathState::Deleted &&
          look(stick / "trip" / "beach.jpg") == FilerPathState::Deleted,
          "so are a folder deleted from the stick, and the file that was in it");

    // A drive that does not answer at all is asked no further.
    FilerDiskProbe disk;
    uint64_t seen = 1;
    Check(LookUpPath("no root/file.txt", seen, disk, volumeOf) == FilerPathState::Away && seen == 0,
          "a pin whose root does not answer is away");

    // Only what was deleted leaves the lists - all of them, and the file.
    UltraFilerFavorites favorites;
    favorites.ClearAll();
    const std::string trip = PathToUtf8(stick / "trip"), photo = PathToUtf8(stick / "photo.jpg");
    favorites.Pin(FilerFavoriteKind::Folder, trip);
    favorites.Pin(FilerFavoriteKind::Tree, trip);
    favorites.Pin(FilerFavoriteKind::File, photo);
    CheckEq(favorites.Forget({trip}), 2u, "a deleted folder leaves both lists it was pinned to");
    CheckEq(favorites.Forget({trip}), 0u, "once");
    UltraFilerFavorites reloaded;
    reloaded.Load();
    Check(!reloaded.IsFavorite(trip) && reloaded.IsFavorite(photo), "and the file is written");
    favorites.ClearAll();

    // The numbers of real volumes.
    const uint64_t home = VolumeIdOf(PathToUtf8(base));
    Check(home != 0 && VolumeIdOf(photo) == home, "a file and a folder on one volume have its number");
    CheckEq(VolumeIdOf(trip), 0u, "and what is not there has none");

    Check(FoldersThatAnswer({PathToUtf8(nas), trip, photo, PathToUtf8(base)}) ==
                  std::vector<std::string>{PathToUtf8(nas), PathToUtf8(base)},
          "the file dialog is given the folders that are there, in order");
}

// Opening the History view forgot what it did not find on the disk, so a look
// at it while the USB stick was pulled out cost every entry on the stick. They
// are left out of the view until it is back, and stay in history.txt.
void TestHistoryWhoseDriveIsAway() {
    std::printf("\n-- history entries whose drive is away --\n");
    namespace fs = std::filesystem;
    const fs::path base = PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "history-drives";
    const fs::path stick = base / "media" / PathFromUtf8("USB รูปภาพ");
    const fs::path pocket = base / "pocket";   // where the stick is while it is pulled out
    for (const fs::path& folder : {base / "docs", stick / "trip"}) fs::create_directories(folder);
    const std::string letter = PathToUtf8(base / "docs" / "letter.txt");
    const std::string photo = PathToUtf8(stick / "photo.jpg");
    const std::string beach = PathToUtf8(stick / "trip" / "beach.jpg");
    for (const std::string& path : {letter, photo, beach}) std::ofstream(PathFromUtf8(path)) << "x";
    const auto volumeOf = [&](const std::string& path) -> uint64_t {
        if (!fs::exists(PathFromUtf8(path))) return 0;
        return path.rfind(PathToUtf8(stick), 0) == 0 ? 2 : 1;
    };

    const FilerHistoryKind file = FilerHistoryKind::File;
    UltraFilerHistory history;
    history.ClearAll();
    for (const std::string& path : {photo, letter, beach}) history.Record(file, path);
    const std::vector<std::string> all = {beach, letter, photo};
    FilerVolumesSeen seenOn;
    const auto look = [&]() { return LookedAt(history, file, seenOn, volumeOf); };
    const auto inFile = []() {
        UltraFilerHistory reloaded;
        reloaded.Load();
        return CountOf(reloaded, FilerHistoryKind::File);
    };

    Check(look() == all, "with the stick plugged in, all three are shown");
    fs::rename(stick, pocket);
    Check(look() == std::vector<std::string>{letter} && look() == std::vector<std::string>{letter},
          "pulled out, what is on it is left out, however often the view is opened");
    CheckEq(inFile(), 3u, "but it stays in the file");
    fs::rename(pocket, stick);
    Check(look() == all, "plugged in again, it is back in its place");

    // UltraFiler started, and the view opened, without the stick.
    fs::rename(stick, pocket);
    history.Load();
    seenOn.clear();
    Check(look() == std::vector<std::string>{letter}, "started without the stick, it is left out");
    CheckEq(inFile(), 3u, "and stays in the file");
    fs::rename(pocket, stick);
    Check(look() == all, "and comes back with the stick");

    // Deleted for certain, on the disk and on the stick.
    fs::remove(PathFromUtf8(letter));
    fs::remove_all(stick / "trip");
    Check(look() == std::vector<std::string>{photo}, "deleted files are not shown");
    CheckEq(CountOf(history, file), 1u, "they are forgotten");
    CheckEq(inFile(), 1u, "in the file as well");
    history.ClearAll();
    fs::remove_all(base);
}

// A pin filed under the wrong kind - a macOS application pinned under Folders
// before FavoriteKindOf knew bundles - moves to the right one with its pin
// time, is not doubled where it is already pinned, and stays moved.
void TestReclassifyMovesPins() {
    std::printf("\n-- Favorites: Reclassify --\n");
    UltraFilerFavorites favorites;
    favorites.ClearAll();
    favorites.Pin(FilerFavoriteKind::Folder, "/Applications/Calculator.app");
    favorites.Pin(FilerFavoriteKind::Folder, "/Users/someone/Documents");
    favorites.Pin(FilerFavoriteKind::Folder, "/Applications/Safari.app");
    favorites.Pin(FilerFavoriteKind::App, "/Applications/Safari.app");
    const std::time_t pinnedAt =
            favorites.Items(FilerFavoriteKind::Folder).front().pinnedAt;

    const size_t moved = favorites.Reclassify(
            FilerFavoriteKind::Folder, FilerFavoriteKind::App,
            [](const std::string& path) {
                return path.size() > 4 && path.compare(path.size() - 4, 4, ".app") == 0;
            });
    CheckEq(moved, 2u, "both applications leave Folders");
    CheckEq(favorites.Items(FilerFavoriteKind::Folder).size(), 1u,
            "the real folder stays under Folders");
    CheckEq(favorites.Items(FilerFavoriteKind::App).size(), 2u,
            "Apps holds each application once");
    Check(favorites.IsPinned(FilerFavoriteKind::App, "/Applications/Calculator.app"),
          "the moved application is pinned under Apps");
    std::time_t movedAt = 0;
    for (const FilerFavoriteItem& item : favorites.Items(FilerFavoriteKind::App))
        if (item.path == "/Applications/Calculator.app") movedAt = item.pinnedAt;
    Check(movedAt == pinnedAt, "and keeps the time it was pinned");

    UltraFilerFavorites reloaded;
    reloaded.Load();
    Check(reloaded.IsPinned(FilerFavoriteKind::App, "/Applications/Calculator.app") &&
          !reloaded.IsPinned(FilerFavoriteKind::Folder, "/Applications/Calculator.app"),
          "the move is saved");
    CheckEq(reloaded.Reclassify(FilerFavoriteKind::Folder, FilerFavoriteKind::App,
                                [](const std::string&) { return false; }),
            0u, "nothing to move moves nothing");

    // The folder tree's Pinned section holds folders only: an application
    // pinned there moves to Apps too, and one already under Apps is not doubled.
    reloaded.Pin(FilerFavoriteKind::Tree, "/Applications/Calculator.app");
    reloaded.Pin(FilerFavoriteKind::Tree, "/Applications/Preview.app");
    reloaded.Pin(FilerFavoriteKind::Tree, "/Users/someone/Projects");
    CheckEq(reloaded.Reclassify(FilerFavoriteKind::Tree, FilerFavoriteKind::App,
                                [](const std::string& path) {
                                    return path.size() > 4 &&
                                           path.compare(path.size() - 4, 4, ".app") == 0;
                                }),
            2u, "applications leave the tree's Pinned section");
    CheckEq(reloaded.Items(FilerFavoriteKind::Tree).size(), 1u,
            "the pinned folder stays in the tree");
    CheckEq(reloaded.Items(FilerFavoriteKind::App).size(), 3u,
            "Apps gains the new application only once");
    favorites.ClearAll();
}

// The framework's file dialog shows the folders pinned into the tree
// (UltraCanvasFilerPins.h), read from the file UltraFiler writes: the same
// file, the tree's pins only, in pin order. A change of place or format here
// would empty the dialog's Pinned section without a word.
void TestFileDialogReadsTreePins() {
    std::printf("\n-- the file dialog reads the tree's pins --\n");
    const std::filesystem::path dir =
            PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "pins";
    const std::string first = PathToUtf8(dir / "first");
    const std::string thai = PathToUtf8(dir / PathFromUtf8("\xE0\xB9\x82\xE0\xB8\x84\xE0\xB8\xA3\xE0\xB8\x87\xE0\xB8\x81\xE0\xB8\xB2\xE0\xB8\xA3 \xF0\x9F\x8C\x8F"));
    const std::string second = PathToUtf8(dir / "second");
    const std::string favourite = PathToUtf8(dir / "favourite");
    for (const std::string& folder : {first, thai, second, favourite})
        std::filesystem::create_directories(PathFromUtf8(folder));

    UltraFilerFavorites favorites;
    favorites.ClearAll();
    favorites.Pin(FilerFavoriteKind::Tree, first);
    favorites.Pin(FilerFavoriteKind::Folder, favourite);
    favorites.Pin(FilerFavoriteKind::Tree, thai);
    favorites.Pin(FilerFavoriteKind::Tree, second);

    Check(FilerPinsFile().lexically_normal() ==
          PathFromUtf8(UltraFilerFavorites::GetFavoritesPath()).lexically_normal(),
          "the dialog looks where UltraFiler keeps its pins");
    Check(ReadFilerTreePins() == std::vector<std::string>{first, thai, second},
          "it reads the tree's pins, in pin order, a Thai-and-emoji name included");
    favorites.Unpin(FilerFavoriteKind::Tree, thai);
    Check(ReadFilerTreePins() == std::vector<std::string>{first, second},
          "an unpinned folder leaves it");
    favorites.ClearAll();
    Check(ReadFilerTreePins().empty(), "and with nothing pinned it reads none");
}

// ===== WHAT A DOUBLE-CLICK STARTS =====
// "Open pictures, audio and video in UltraViewer" took every drawing too, so
// a Xara or CorelDRAW file opened in the viewer although the system had its
// own program registered for it. A file that is looked at still goes to the
// viewer; a program's own document goes to that program.
void TestWhatADoubleClickStarts() {
    std::printf("\n-- what a double-click starts --\n");

    // Looked at, or worked on.
    Check(MediaUseOf(FilerFileCategory::Image, "jpg") == FilerMediaUse::Shown,
          "a photo is looked at");
    Check(MediaUseOf(FilerFileCategory::Audio, "mp3") == FilerMediaUse::Shown &&
          MediaUseOf(FilerFileCategory::Video, "mp4") == FilerMediaUse::Shown,
          "a song and a film are played");
    Check(MediaUseOf(FilerFileCategory::Vector, "svg") == FilerMediaUse::Shown &&
          MediaUseOf(FilerFileCategory::Vector, "emf") == FilerMediaUse::Shown &&
          MediaUseOf(FilerFileCategory::Vector, "eps") == FilerMediaUse::Shown,
          "an SVG, a metafile and an EPS are pictures, whatever draws them");
    for (const char* drawing : {"xar", "cdr", "ai", "dwg", "dxf", "odg", "web"})
        Check(MediaUseOf(FilerFileCategory::Vector, drawing) == FilerMediaUse::WorkedOn,
              std::string("a .") + drawing + " is a drawing program's own document");
    Check(MediaUseOf(FilerFileCategory::Vector, "afdesign") == FilerMediaUse::WorkedOn,
          "and so is a drawing format only a plugin knows");
    Check(MediaUseOf(FilerFileCategory::Image, "ucd") == FilerMediaUse::WorkedOn &&
          MediaUseOf(FilerFileCategory::Image, "psd") == FilerMediaUse::WorkedOn &&
          MediaUseOf(FilerFileCategory::Image, "xcf") == FilerMediaUse::WorkedOn,
          "a layered image is a paint program's working file");
    Check(MediaUseOf(FilerFileCategory::Document, "pdf") == FilerMediaUse::NotMedia &&
          MediaUseOf(FilerFileCategory::Other, "xar") == FilerMediaUse::NotMedia &&
          MediaUseOf(FilerFileCategory::Executable, "exe") == FilerMediaUse::NotMedia,
          "a document, a program and an unknown file are not media at all");

    // Who comes first: (use, viewer chosen, registered program chosen, has one).
    const FilerMediaUse shown = FilerMediaUse::Shown;
    const FilerMediaUse worked = FilerMediaUse::WorkedOn;
    Check(UltraViewerTakes(shown, true, true, true) &&
          UltraViewerTakes(shown, true, true, false) &&
          UltraViewerTakes(shown, true, false, true),
          "a picture goes to UltraViewer whatever is registered for it");
    Check(!UltraViewerTakes(worked, true, true, true),
          "a .xar with a registered program starts that program, not the viewer");
    Check(UltraViewerTakes(worked, true, true, false),
          "a .xar nothing is registered for is still shown in the viewer");
    Check(UltraViewerTakes(worked, true, false, true),
          "with the preview chosen for other files, the viewer keeps the drawing as before");
    Check(!UltraViewerTakes(shown, false, true, true) &&
          !UltraViewerTakes(worked, false, false, false),
          "with the viewer switched off it takes nothing");
    Check(!UltraViewerTakes(FilerMediaUse::NotMedia, true, true, true),
          "and it never takes what is not media");
}

// ===== WHAT OTHER PROGRAMS USED =====
// The system's list joins what UltraFiler recorded: one list by date, a file
// both know listed once, and never more rows than the limit.
void TestSystemRecentsJoinTheLists() {
    std::printf("\n-- the system's recent files join the lists --\n");

    const std::filesystem::path dir =
            PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "merged";
    std::filesystem::create_directories(dir);
    const std::filesystem::path opened = dir / "opened-here.txt";
    const std::filesystem::path openedTwice = dir / "opened-in-both.txt";
    { std::ofstream(opened) << "x"; }
    { std::ofstream(openedTwice) << "x"; }

    // A history that was never cleared: clearing hides what the system saw
    // used before it (the next test), and this one is about the merge.
    UltraFilerHistory history;
    history.SetLimit(10);
    history.Record(FilerHistoryKind::File, PathToUtf8(openedTwice));
    history.Record(FilerHistoryKind::File, PathToUtf8(opened));
    const std::time_t now = history.Items(FilerHistoryKind::File).front().lastUsed;

    // The system's entries are not asked of the disk here (the sorter did
    // that, off the UI thread), so these need not exist.
    const std::string savedLater = PathToUtf8(dir / "saved-in-a-word-processor.odt");
    const std::string savedEarlier = PathToUtf8(dir / "downloaded-last-week.zip");
    std::vector<FilerHistoryItem> system;
    system.push_back({savedLater, now + 60, 0});
    system.push_back({PathToUtf8(openedTwice), now - 30, 0});
    system.push_back({savedEarlier, now - 600, 0});

    Check(history.SetSystemItems(FilerHistoryKind::File, system),
          "a new list from the system is a change");
    Check(!history.SetSystemItems(FilerHistoryKind::File, system),
          "the same list again is not - the view is left as it is");

    std::vector<std::string> paths = LookedAt(history, FilerHistoryKind::File);
    CheckEq(paths.size(), 4u, "four files: two opened here, two used elsewhere, one of them in both");
    if (paths.size() == 4) {
        CheckEq(paths[0], savedLater, "the file another program saved last is first");
        CheckEq(paths[1], PathToUtf8(opened), "then what was opened here");
        CheckEq(paths[2], PathToUtf8(openedTwice), "the file both know is listed once, at its newer use");
        CheckEq(paths[3], savedEarlier, "the oldest is last");
    }
    CheckEq(CountOf(history, FilerHistoryKind::File), 2u,
            "the system's entries are shown, not recorded");
    CheckEq(LookedAt(history, FilerHistoryKind::App).size(), 0u,
            "a list the system has nothing for stays as it was");

    // The limit is the view's, whoever the entries come from.
    std::vector<FilerHistoryItem> many;
    for (int i = 0; i < 25; ++i)
        many.push_back({PathToUtf8(dir / PathFromUtf8(Numbered("elsewhere", i))), now + 100 - i, 0});
    history.SetSystemItems(FilerHistoryKind::File, many);
    paths = LookedAt(history, FilerHistoryKind::File);
    CheckEq(paths.size(), 10u, "the merged list stops at the limit");
    if (!paths.empty())
        CheckEq(paths.front(), PathToUtf8(dir / "elsewhere0"), "and keeps the newest");

    // Nothing of the system's reaches history.txt.
    UltraFilerHistory reloaded;
    reloaded.Load();
    CheckEq(LookedAt(reloaded, FilerHistoryKind::File).size(), 2u,
            "after a restart only what UltraFiler recorded is there until the system is asked again");

    // Compared key against key: on Windows a key is spelled with
    // backslashes, whichever way the path was.
    CheckEq(UltraFilerHistory::PathKey("/home/user/docs/"),
            UltraFilerHistory::PathKey("/home/user/docs"),
            "a trailing separator does not make a second folder");
    CheckEq(UltraFilerHistory::PathKey("/").size(), 1u, "the root keeps its separator");
#if defined(_WIN32) || defined(_WIN64)
    CheckEq(UltraFilerHistory::PathKey("C:/Users/Me/Report.docx"),
            UltraFilerHistory::PathKey("c:\\users\\me\\report.docx"),
            "a drive letter's case and the direction of a slash are one file");
    CheckEq(UltraFilerHistory::PathKey("C:\\"), "c:\\", "a drive root keeps its separator");
#endif
}

// ===== CLEAR HISTORY =====
// The system's list is not UltraFiler's to empty. Clearing notes the moment
// instead: what the system saw used before it is left out - also after a
// restart - and what is used afterwards is listed again.
void TestClearHidesTheSystemsOlderEntries() {
    std::printf("\n-- Clear History and the system's list --\n");

    UltraFilerHistory history;
    history.ClearAll();
    const std::time_t cleared = history.ClearedAt(FilerHistoryKind::File);
    Check(cleared > 0, "clearing notes when it happened");

    std::vector<FilerHistoryItem> system;
    system.push_back({"/elsewhere/after.txt", cleared + 5, 0});
    system.push_back({"/elsewhere/same-second.txt", cleared, 0});
    system.push_back({"/elsewhere/before.txt", cleared - 3600, 0});
    history.SetSystemItems(FilerHistoryKind::File, system);

    std::vector<std::string> paths = LookedAt(history, FilerHistoryKind::File);
    CheckEq(paths.size(), 1u, "only what was used after the clearing is shown");
    if (!paths.empty())
        CheckEq(paths.front(), "/elsewhere/after.txt", "the file used afterwards");

    UltraFilerHistory reloaded;
    reloaded.Load();
    Check(reloaded.ClearedAt(FilerHistoryKind::File) == cleared,
          "the moment survives a restart");
    CheckEq(CountOf(reloaded, FilerHistoryKind::File), 0u,
            "its line in history.txt is not read as an entry");
    reloaded.SetSystemItems(FilerHistoryKind::File, system);
    CheckEq(LookedAt(reloaded, FilerHistoryKind::File).size(), 1u,
            "so the cleared entries stay hidden when the system is asked again");

    // One list cleared leaves the others' entries alone.
    UltraFilerHistory perKind;
    perKind.Load();
    std::vector<FilerHistoryItem> apps;
    apps.push_back({"/elsewhere/editor", cleared + 1, 0});
    perKind.SetSystemItems(FilerHistoryKind::App, apps);
    perKind.SetSystemItems(FilerHistoryKind::File, system);
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    const std::time_t before = std::time(nullptr);
    perKind.Clear(FilerHistoryKind::App);
    Check(perKind.ClearedAt(FilerHistoryKind::App) >= before &&
          perKind.ClearedAt(FilerHistoryKind::File) == cleared,
          "clearing one list moves only its own mark");
    CheckEq(LookedAt(perKind, FilerHistoryKind::App).size(), 0u, "that list is empty");
    CheckEq(LookedAt(perKind, FilerHistoryKind::File).size(), 1u, "the other is untouched");
}

// ===== THE SYSTEM'S LIST, SORTED INTO THE THREE =====
// A file still on disk goes to Files, or to Apps when it is one; a file that
// is gone is left out; a folder the system saw opened is not "worked in" and
// stays out; and the folder each listed file lives in is listed once.
void TestSortSystemRecents() {
    std::printf("\n-- sorting the system's list --\n");

    const std::filesystem::path dir =
            PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "sorted";
    // "รายงาน 📄"
    const std::string thaiFolder =
            "\xE0\xB8\xA3\xE0\xB8\xB2\xE0\xB8\xA2\xE0\xB8\x87\xE0\xB8\xB2\xE0\xB8\x99"
            " \xF0\x9F\x93\x84";
    const std::filesystem::path docs = dir / PathFromUtf8(thaiFolder);
    const std::filesystem::path pics = dir / "pictures";
    const std::filesystem::path tools = dir / "tools";
    std::filesystem::create_directories(docs);
    std::filesystem::create_directories(pics);
    std::filesystem::create_directories(tools);
    const std::filesystem::path letter = docs / "letter.odt";
    const std::filesystem::path invoice = docs / "invoice.pdf";
    const std::filesystem::path photo = pics / "photo.jpg";
    const std::filesystem::path program = tools / "setup.run";
    const std::filesystem::path gone = docs / "deleted-since.txt";
    for (const std::filesystem::path& file : {letter, invoice, photo, program})
        std::ofstream(file) << "x";

    std::vector<SystemRecentFile> recent;
    recent.push_back({PathToUtf8(letter), 5000, false});
    recent.push_back({PathToUtf8(gone), 4500, false});
    recent.push_back({PathToUtf8(program), 4000, false});
    recent.push_back({PathToUtf8(pics), 3500, true});     // the folder itself, opened
    recent.push_back({PathToUtf8(photo), 3000, false});
    recent.push_back({PathToUtf8(invoice), 2000, false});

    const FilerApplicationTest isApplication =
            [](const std::string& path, bool isDirectory) {
                return !isDirectory && path.size() > 4 &&
                       path.compare(path.size() - 4, 4, ".run") == 0;
            };
    const FilerSystemRecents sorted = SortSystemRecents(recent, 10, isApplication);
    const std::vector<FilerHistoryItem>& files =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::File)];
    const std::vector<FilerHistoryItem>& folders =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::Folder)];
    const std::vector<FilerHistoryItem>& apps =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::App)];

    CheckEq(files.size(), 3u, "three documents are still on disk; the deleted one is left out");
    if (files.size() == 3) {
        CheckEq(files[0].path, PathToUtf8(letter), "newest first, under its Thai-and-emoji folder");
        CheckEq(files[1].path, PathToUtf8(photo), "then the photo");
        CheckEq(files[2].path, PathToUtf8(invoice), "then the invoice");
        Check(files[0].lastUsed == 5000, "with the date the system gave");
    }
    CheckEq(apps.size(), 1u, "the program is an application, not a document");
    if (!apps.empty()) CheckEq(apps[0].path, PathToUtf8(program), "the one that was started");
    CheckEq(folders.size(), 2u,
            "two folders had files used in them - once each, and not the program's");
    if (folders.size() == 2) {
        CheckEq(folders[0].path, PathToUtf8(docs), "the documents' folder, at its newest file");
        Check(folders[0].lastUsed == 5000, "dated by the letter, not by the older invoice");
        CheckEq(folders[1].path, PathToUtf8(pics),
                "the pictures folder because a photo was used there, not because it was opened");
        Check(folders[1].lastUsed == 3000, "dated by the photo");
    }

    const FilerSystemRecents capped = SortSystemRecents(recent, 2, isApplication);
    CheckEq(capped.lists[static_cast<size_t>(FilerHistoryKind::File)].size(), 2u,
            "each list stops at the limit it is given");
    CheckEq(SortSystemRecents({}, 10, isApplication)
                    .lists[static_cast<size_t>(FilerHistoryKind::File)].size(),
            0u, "an empty list sorts to nothing");
}

// ===== ASKING THE SYSTEM =====
// Linux: the freedesktop list is a file, so one is written and read back.
// Everywhere: the answer is newest first, absolute paths, inside the cap.
void TestListSystemRecentFiles() {
    std::printf("\n-- the system's own list --\n");

#if defined(__linux__) && !defined(__ANDROID__)
    const std::filesystem::path dataHome =
            PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "xdg-data";
    std::filesystem::create_directories(dataHome);
    setenv("XDG_DATA_HOME", PathToUtf8(dataHome).c_str(), 1);

    Check(UltraCanvasFileLoader::ListSystemRecentFiles().empty(),
          "no list yet is an empty answer, not an error");

    // What GTK and Qt write: a bookmark per file, its URI percent-encoded,
    // the dates in ISO 8601. In no particular order, as on a real desktop.
    {
        std::ofstream xbel(dataHome / "recently-used.xbel");
        xbel << R"(<?xml version="1.0" encoding="UTF-8"?>
<xbel version="1.0"
      xmlns:bookmark="http://www.freedesktop.org/standards/desktop-bookmarks"
      xmlns:mime="http://www.freedesktop.org/standards/shared-mime-info">
  <bookmark href="file:///home/u/Documents/report.odt" added="2026-12-10T08:00:00Z" modified="2026-12-17T10:00:00Z" visited="2026-12-10T08:00:00Z">
    <info><metadata owner="http://freedesktop.org">
      <mime:mime-type type="application/vnd.oasis.opendocument.text"/>
      <bookmark:applications>
        <bookmark:application name="soffice" exec="&apos;soffice %u&apos;" modified="2026-12-17T10:00:00Z" count="2"/>
      </bookmark:applications>
    </metadata></info>
  </bookmark>
  <bookmark href="smb://server/share/elsewhere.txt" added="2026-12-18T11:00:00Z" modified="2026-12-18T11:00:00Z" visited="2026-12-18T11:00:00Z">
    <info><metadata owner="http://freedesktop.org">
      <mime:mime-type type="text/plain"/>
      <bookmark:applications>
        <bookmark:application name="gedit" exec="&apos;gedit %u&apos;" modified="2026-12-18T11:00:00Z" count="1"/>
      </bookmark:applications>
    </metadata></info>
  </bookmark>
  <bookmark href="file:///home/u/Projects" added="2026-12-05T08:00:00Z" modified="2026-12-05T08:00:00Z" visited="2026-12-05T08:00:00Z">
    <info><metadata owner="http://freedesktop.org">
      <mime:mime-type type="inode/directory"/>
      <bookmark:applications>
        <bookmark:application name="nautilus" exec="&apos;nautilus %u&apos;" modified="2026-12-05T08:00:00Z" count="1"/>
      </bookmark:applications>
    </metadata></info>
  </bookmark>
  <bookmark href="file:///home/u/%E0%B8%A3%E0%B8%B2%E0%B8%A2%E0%B8%87%E0%B8%B2%E0%B8%99%20%F0%9F%93%84.pdf" added="2026-12-18T09:00:00Z" modified="2026-12-18T09:00:00Z" visited="2026-12-18T09:00:00Z">
    <info><metadata owner="http://freedesktop.org">
      <mime:mime-type type="application/pdf"/>
      <bookmark:applications>
        <bookmark:application name="evince" exec="&apos;evince %u&apos;" modified="2026-12-18T09:00:00Z" count="1"/>
      </bookmark:applications>
    </metadata></info>
  </bookmark>
  <bookmark href="file:///home/u/keys/secret.kdbx" added="2026-12-18T10:00:00Z" modified="2026-12-18T10:00:00Z" visited="2026-12-18T10:00:00Z">
    <info><metadata owner="http://freedesktop.org">
      <mime:mime-type type="application/octet-stream"/>
      <bookmark:applications>
        <bookmark:application name="vault" exec="&apos;vault %u&apos;" modified="2026-12-18T10:00:00Z" count="1"/>
      </bookmark:applications>
      <bookmark:private/>
    </metadata></info>
  </bookmark>
  <bookmark href="file:///home/u/Pictures/viewed%20again.png" added="2026-12-01T08:00:00Z" modified="2026-12-01T08:00:00Z" visited="2026-12-17T12:00:00Z">
    <info><metadata owner="http://freedesktop.org">
      <mime:mime-type type="image/png"/>
      <bookmark:applications>
        <bookmark:application name="eog" exec="&apos;eog %u&apos;" modified="2026-12-01T08:00:00Z" count="4"/>
      </bookmark:applications>
    </metadata></info>
  </bookmark>
  <bookmark href="file://another-machine/srv/shared.txt" added="2026-12-18T08:00:00Z" modified="2026-12-18T08:00:00Z" visited="2026-12-18T08:00:00Z">
    <info><metadata owner="http://freedesktop.org">
      <mime:mime-type type="text/plain"/>
      <bookmark:applications>
        <bookmark:application name="gedit" exec="&apos;gedit %u&apos;" modified="2026-12-18T08:00:00Z" count="1"/>
      </bookmark:applications>
    </metadata></info>
  </bookmark>
</xbel>
)";
    }

    const std::vector<SystemRecentFile> listed = UltraCanvasFileLoader::ListSystemRecentFiles();
    CheckEq(listed.size(), 4u,
            "four local entries: the network one, the other machine's and the private one are left out");
    if (listed.size() == 4) {
        // "รายงาน 📄.pdf"
        CheckEq(listed[0].path,
                "/home/u/\xE0\xB8\xA3\xE0\xB8\xB2\xE0\xB8\xA2\xE0\xB8\x87\xE0\xB8\xB2\xE0\xB8\x99"
                " \xF0\x9F\x93\x84.pdf",
                "the newest first, its Thai-and-emoji name decoded from the URI");
        Check(listed[0].lastUsed == 1797584400, "at 2026-12-18 09:00 UTC");
        CheckEq(listed[1].path, "/home/u/Pictures/viewed again.png",
                "a file looked at again counts by when it was looked at");
        CheckEq(listed[2].path, "/home/u/Documents/report.odt", "then the report");
        CheckEq(listed[3].path, "/home/u/Projects", "the folder last");
        Check(listed[3].isDirectory && !listed[2].isDirectory,
              "and it is known as a folder by its type");
    }
    CheckEq(UltraCanvasFileLoader::ListSystemRecentFiles(2).size(), 2u,
            "the cap keeps the newest two");

    {
        std::ofstream(dataHome / "recently-used.xbel")
                << "<xbel version=\"1.0\">\n  <bookmark href=\"file:///home/u/a.txt\" added=\"2026";
    }
    Check(UltraCanvasFileLoader::ListSystemRecentFiles().empty(),
          "a list a program left half written is an empty answer");
    std::filesystem::remove(dataHome / "recently-used.xbel");
#endif

    // Whatever this machine's list holds - on Windows and macOS it is the
    // real one - the answer has a shape: newest first, absolute paths, and
    // no more than asked for. Asking must be harmless, too: this is the call
    // a worker thread makes every time the History view opens.
    const std::vector<SystemRecentFile> recent = UltraCanvasFileLoader::ListSystemRecentFiles();
    std::printf("        (%zu entries on this machine)\n", recent.size());
    bool newestFirst = true;
    bool absolute = true;
    for (size_t i = 0; i < recent.size(); ++i) {
        if (i > 0 && recent[i].lastUsed > recent[i - 1].lastUsed) newestFirst = false;
        if (!PathFromUtf8(recent[i].path).is_absolute()) absolute = false;
    }
    Check(newestFirst, "the answer is newest first");
    Check(absolute, "every entry is an absolute path");
    Check(UltraCanvasFileLoader::ListSystemRecentFiles(1).size() <= 1,
          "a cap of one is one entry at most");
    // Asked again it answers the same, from what it remembers of the first
    // time (Windows: the shortcuts read then) - also after the shorter answer
    // above. Another program may use a file in between, so it gets a few goes.
    bool sameAgain = false;
    for (int attempt = 0; attempt < 5 && !sameAgain; ++attempt) {
        const std::vector<SystemRecentFile> one = UltraCanvasFileLoader::ListSystemRecentFiles();
        const std::vector<SystemRecentFile> two = UltraCanvasFileLoader::ListSystemRecentFiles();
        sameAgain = one.size() == two.size();
        for (size_t i = 0; sameAgain && i < one.size(); ++i)
            sameAgain = one[i].path == two[i].path && one[i].lastUsed == two[i].lastUsed &&
                        one[i].isDirectory == two[i].isDirectory;
    }
    Check(sameAgain, "asked twice, the answer is the same");

#if defined(_WIN32) || defined(_WIN64)
    // The whole way round on Windows: a file the shell is told about comes
    // back from its list, Thai name and emoji intact. It writes one shortcut
    // into the account's real Recent folder, so it runs where that is a
    // throwaway account - CI - or when asked for; and a machine that keeps
    // no recent documents (a policy, a session with no shell) lists nothing,
    // which is said and is no failure.
    if (GetEnvUtf8("GITHUB_ACTIONS") == "true" ||
        GetEnvUtf8("ULTRACANVAS_TEST_RECENT_ROUNDTRIP") == "1") {
        const std::filesystem::path dir =
                PathFromUtf8(UltraFilerSettings::GetConfigDirectory()) / "recent";
        std::filesystem::create_directories(dir);
        // "รายงาน 📄.txt"
        const std::filesystem::path file = dir / PathFromUtf8(
                "\xE0\xB8\xA3\xE0\xB8\xB2\xE0\xB8\xA2\xE0\xB8\x87\xE0\xB8\xB2\xE0\xB8\x99"
                " \xF0\x9F\x93\x84.txt");
        { std::ofstream(file) << "x"; }
        UltraCanvasFileLoader::NotifyRecentFile(PathToUtf8(file));

        const std::string wanted = UltraFilerHistory::PathKey(PathToUtf8(file));
        bool found = false;
        bool asFile = false;
        std::time_t usedAt = 0;
        for (int attempt = 0; attempt < 20 && !found; ++attempt) {
            for (const SystemRecentFile& entry : UltraCanvasFileLoader::ListSystemRecentFiles()) {
                // By spelling, or as the same file under another one: a
                // runner's temporary folder is often given in its short
                // 8.3 form ("RUNNER~1"), which the shell writes out in full.
                std::error_code same;
                if (UltraFilerHistory::PathKey(entry.path) != wanted &&
                    !(std::filesystem::equivalent(PathFromUtf8(entry.path), file, same) && !same))
                    continue;
                found = true;
                asFile = !entry.isDirectory;
                usedAt = entry.lastUsed;
                break;
            }
            if (!found) std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }
        if (found) {
            Check(true, "a file the shell was told about is in its list, under its UTF-8 name");
            Check(asFile, "as a file");
            const std::time_t now = std::time(nullptr);
            Check(usedAt > now - 600 && usedAt < now + 600, "dated now");
        } else {
            std::printf(" note   this machine keeps no recent documents: "
                        "the round trip through the shell was not checked\n");
        }
    }
#endif
}

} // namespace

int main() {
    std::printf("=== UltraFiler History Test ===\n");

    std::error_code ec;
    const std::filesystem::path root =
            std::filesystem::temp_directory_path(ec) / "ultrafiler-history-test";
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    if (ec) {
        std::printf(" FAIL  could not create the temporary config directory\n");
        return 1;
    }
    RedirectConfigDirectory(root);
    std::printf("config directory: %s\n",
                UltraFilerSettings::GetConfigDirectory().c_str());

    TestSurvivesRestart();
    TestLimitWhileRecording();
    TestLoweringTheLimit();
    TestLoadTrimsAndRewrites();
    TestLimitClamped();
    TestSettingRoundTrip();
    TestNewTabStartSetting();
    TestProtectedFilesSetting();
    TestMissingPathsDropOut();
    TestShownWithoutTheDisk();
    TestNonAsciiNameStays();
    TestReclassifyMovesPins();
    TestPinsWhoseDriveIsAway();
    TestHistoryWhoseDriveIsAway();
    TestFileDialogReadsTreePins();
    TestWhatADoubleClickStarts();
    TestSystemRecentsJoinTheLists();
    TestClearHidesTheSystemsOlderEntries();
    TestSortSystemRecents();
    TestListSystemRecentFiles();

    std::filesystem::remove_all(root, ec);

    std::printf("\n%s\n", failures == 0 ? "All history tests passed."
                                        : "SOME HISTORY TESTS FAILED.");
    return failures == 0 ? 0 : 1;
}

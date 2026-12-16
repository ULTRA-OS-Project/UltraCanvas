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
// Version: 1.6.0 - the framework's file dialog reads the tree's pins from the file written here
// Version: 1.5.0 - Display > New tab: newTabStart round trip
// Version: 1.4.0 - Favorites: Reclassify out of the tree's Pinned section
// Version: 1.3.0 - Favorites: Reclassify moves misfiled pins
// Version: 1.2.0 - Handling > Protected files: the minutes before passwords are forgotten
// Version: 1.1.0
// Last Modified: 2026-10-30
// Author: UltraCanvas Framework

// The config directory is read from the environment, so it is pointed at a
// temporary folder before the header that caches nothing from it is used.
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <string>
#include <vector>

#include "UltraCanvasFilerPins.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraFilerFavorites.h"
#include "UltraFilerHistory.h"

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

// ===== WHAT HAS LEFT THE DISK =====
// Paths() is what the History view is filled from: an entry whose file is gone
// is forgotten rather than shown as a dead tile.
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
    CheckEq(history.Paths(FilerHistoryKind::File).size(), 2u,
            "both files are listed while both exist");

    std::filesystem::remove(gone);
    const std::vector<std::string> paths = history.Paths(FilerHistoryKind::File);
    CheckEq(paths.size(), 1u, "the deleted file is forgotten");
    CheckEq(paths.front(), PathToUtf8(kept), "the one still there is kept");
}

// ===== A NAME OUTSIDE THE CODE PAGE =====
// Paths() asks the disk whether each entry is still there. On Windows a UTF-8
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
    std::vector<std::string> paths = history.Paths(FilerHistoryKind::File);
    CheckEq(paths.size(), 1u, "it is listed while it exists");
    if (!paths.empty())
        CheckEq(paths.front(), PathToUtf8(file), "under the same UTF-8 path");

    // Paths() writes the list back when it drops anything, so a wrongly
    // forgotten entry would also be missing after a restart.
    UltraFilerHistory reloaded;
    reloaded.Load();
    CheckEq(reloaded.Paths(FilerHistoryKind::File).size(), 1u,
            "and is still there after a restart");

    // Favorites prune their dead pins the same way.
    UltraFilerFavorites favorites;
    favorites.ClearAll();
    Check(favorites.Pin(FilerFavoriteKind::File, PathToUtf8(file)),
          "the same file can be pinned to Favorites");
    CheckEq(favorites.Paths(FilerFavoriteKind::File).size(), 1u,
            "the pin is listed while the file exists");
    UltraFilerFavorites reloadedFavorites;
    reloadedFavorites.Load();
    CheckEq(reloadedFavorites.Paths(FilerFavoriteKind::File).size(), 1u,
            "and the pin is still there after a restart");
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
    TestNonAsciiNameStays();
    TestReclassifyMovesPins();
    TestFileDialogReadsTreePins();

    std::filesystem::remove_all(root, ec);

    std::printf("\n%s\n", failures == 0 ? "All history tests passed."
                                        : "SOME HISTORY TESTS FAILED.");
    return failures == 0 ? 0 : 1;
}

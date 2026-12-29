// Apps/UltraDesktop/ui/UltraDesktopAppCategories.h
// Where an application goes in the Apps window: one of ten main categories
// (Recent, Office, Internet, Graphics, Video, Audio, CAD, Games, Tools,
// System) and, when a category holds more applications than the desktop's
// threshold, a sub-category inside it ("Web browsers", "Painting", "Text
// editors"; for Games 3D, Retro, Board games, Adventure, Strategy and
// Simulation).
//
// The category comes from the freedesktop Categories= the application's
// desktop entry declares (Network;WebBrowser -> Internet, Web browsers).
// Windows' Start-menu shortcuts declare none: there the name, the program and
// the Start-menu folder the shortcut lies in are matched against a table of
// well-known applications and words (Outlook -> Internet, Email; a shortcut
// under "Windows Tools" -> System). What matches nothing goes to Tools.
//
// Two groups stand beside the categories: Pinned (the taskbar's pins, for
// the group-box view) and the ULTRA OS app suite (the suite's own
// applications that are installed: UltraFiler, UltraOffice, UltraPaint,
// ArtCreator, UltraVideo, UltraClipboard, UltraToDo, UltraSnip, UltraStore,
// UltraAI, UltraMail, ChatCube, UltraViewer, UltraAuthenticator,
// UltraNotifications, UltraPassword, SmartHome Center, UltraTexter,
// UltraAccount, UltraFeedback, UltraCanvasDemo). They show an application a
// second time - beside its own category; Recent leaves the suite's to the
// suite's group while that is shown - and are no
// target for a move.
//
// No UI in here: the window (UltraDesktopAppStarter) asks GroupApplications
// for the groups and draws each as a card of tiles or as a group box.
// Version: 0.3.0 - the suite has 21 applications; with AppGroupingOptions::suite,
//                  Recent leaves the suite's applications to the suite's group
// Version: 0.2.0 - the Pinned and ULTRA OS app suite groups (AppGroupingOptions::
//                  pinned, ::suite; UltraOSSuiteIndex, IsCategoryGroup)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasDesktopEntry.h"

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace UltraDesktop {

// Folder: a Start-menu folder big enough to be a category of its own (see
// AppGroupingOptions::folderGroupAt); Pinned: the taskbar's pins; Suite: the
// ULTRA OS app suite. None of the three is one of AppCategories().
enum class AppCategory { Recent, Office, Internet, Graphics, Video, Audio, CAD, Games, Tools, System, Folder,
                         Pinned, Suite };

struct AppCategoryInfo {
    AppCategory category;
    const char* key;      // "office": the id the views and the icon file use
    const char* title;    // "Office"
    const char* icon;     // "office.svg", in media/icons/appstarter/
};

// The ten, in the order the window shows them.
const std::vector<AppCategoryInfo>& AppCategories();
const AppCategoryInfo& AppCategoryInfoOf(AppCategory category);
// AppCategoryInfo::title in the person's language, for showing ("" for
// Folder, whose name is the folder's own; "Pinned apps" and "ULTRA OS app
// suite" for the two groups that are no category).
std::string AppCategoryDisplayName(AppCategory category);

// A category an application can be moved to: not Recent, Pinned or the
// suite, which only show applications that belong elsewhere.
bool IsCategoryGroup(AppCategory category);

// The ULTRA OS app suite, in the order its group shows it: the
// applications' names ("UltraFiler", "UltraToDo", "UltraAI").
const std::vector<std::string>& UltraOSSuite();
// Where `entry` stands in UltraOSSuite(), -1 when it is not one of the
// suite. Its name or its program's file name (without ".exe", any case:
// "ultrastore", "UltraAIApp", "Texter" for UltraTexter) is matched; an
// action of one ("Snip an area") is none, and neither is another program
// whose name merely begins the same (UltraFeedback Admin).
int UltraOSSuiteIndex(const UltraCanvas::UCDesktopEntry& entry);

// Where `entry` belongs. `subcategory` is a heading for people ("Web
// browsers"), "" when nothing more specific is known.
struct AppPlace {
    AppCategory category = AppCategory::Tools;
    std::string subcategory;
};
AppPlace PlaceApplication(const UltraCanvas::UCDesktopEntry& entry);

// The heading the applications without a sub-category get once a category
// is split.
extern const char* const kOtherSubcategory;   // "Other"
// The key of a folder's own category: "folder:MAGIX".
extern const char* const kFolderGroupPrefix;  // "folder:"
// A sub-category's heading (AppPlace::subcategory, AppSection::title,
// kOtherSubcategory) in the person's language, for showing; a title that is
// none of them comes back as it is.
std::string AppSubcategoryDisplayName(const std::string& title);

// The Start-menu folder `entry`'s shortcut lies in ("MAGIX"), "" for none, for
// a shortcut at the top of the Start menu, and for Windows' own folders
// (Windows Tools, Accessories, System Tools ...; English and German), whose
// applications System and Tools hold. On macOS, where the shortcut is the
// application bundle, the folder below /Applications ("Adobe Photoshop
// 2025"); /Applications and Utilities themselves are no folder of their own.
std::string AppFolderOf(const UltraCanvas::UCDesktopEntry& entry);

// One heading's applications: indices into the list GroupApplications got.
struct AppSection {
    std::string title;              // "" in a category that is not split
    std::vector<size_t> apps;
};

struct AppGroup {
    AppCategory category;
    std::string key;                // AppCategoryInfo::key
    std::string title;
    std::string icon;
    std::vector<AppSection> sections;
    size_t count = 0;               // applications in all sections
};

// AppGroup::title in the person's language, for showing: the category's
// name, or the folder's own for a folder's category.
std::string AppGroupDisplayName(const AppGroup& group);

struct AppGroupingOptions {
    // The application's history key (the desktop's PinKey), for Recent.
    std::function<std::string(const UltraCanvas::UCDesktopEntry&)> keyOf;
    // History keys, the most recently started first.
    std::vector<std::string> recent;
    size_t recentShown = 8;
    // A category with more applications than this is split into its
    // sub-categories; 0 never splits.
    size_t splitAbove = 8;
    // Words an application's name, generic name or comment must
    // contain to be listed; "" lists every application.
    std::string filter;
    // A Start-menu folder holding at least this many applications (on the
    // host system: a maker's folder - MAGIX, Lenovo, LAV Filters) becomes a
    // category of its own, after the others; 0 never.
    size_t folderGroupAt = 5;
    // Applications the person moved to another category by dragging them:
    // history key -> the group's key ("office", "folder:MAGIX"). A move to a
    // folder category that is no longer there is ignored.
    std::map<std::string, std::string> moved;
    // The taskbar's pins (history keys, in the taskbar's order): a Pinned
    // group first, when any of them is installed. Empty: no such group.
    std::vector<std::string> pinned;
    // The ULTRA OS app suite as a group of its own, after Recent, when any
    // of it is installed. Recent then leaves the suite's applications out:
    // they stand in the group right below it.
    bool suite = false;
};

// The groups to show: Pinned (with options.pinned), Recent, the suite (with
// options.suite), then the categories in AppCategories' order, empty ones
// left out, then the folders' own categories by name. Recent
// holds the applications of the history that are still installed, up to
// recentShown, in the order they were last started, and is never split;
// with options.suite the suite's applications are not among them.
// Inside a split category the sections are sorted by title, "Other" last;
// the applications keep the order of `apps` (by name).
std::vector<AppGroup> GroupApplications(const std::vector<UltraCanvas::UCDesktopEntry>& apps,
                                        const AppGroupingOptions& options);

// Whether GroupApplications keeps the application for this `filter`
// (UltraLocalisation::ContainsText).
bool MatchesAppFilter(const UltraCanvas::UCDesktopEntry& entry, const std::string& filter);

} // namespace UltraDesktop

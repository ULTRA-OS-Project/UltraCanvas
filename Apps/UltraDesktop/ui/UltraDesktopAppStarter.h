// Apps/UltraDesktop/ui/UltraDesktopAppStarter.h
// The Apps window: every installed application, sorted into categories
// (UltraDesktopAppCategories: Recent, Office, Internet, Graphics, Video,
// Audio, CAD, Games, Tools, System), each category a card of its own: a
// coloured bar at its left edge, the category's name over the number of
// applications in it, and to the right of that its applications as tiles -
// the icon, the name under it. The icon stands on a plate (a light rounded
// square, white in the light look) where the person chose that
// (DesktopSettings::appsIconPlate, UOS-Settings > Apps > Apps window); it
// stands alone to begin with.
// A category with more applications than the desktop's threshold
// (DesktopSettings::appsSplitAbove, 8 by default) is split into its
// sub-categories, each a heading over its own tiles inside the card. Recent
// - the last applications started, eight by default - comes first.
// Every tile of a display stands in one grid of columns: a sub-category
// takes the columns its tiles stand in, so the tiles of one line stand
// under those of the line above (its heading has those columns and the gap
// after them, and ends in an ellipsis when it is longer); and the group
// boxes share their columns across the window - a box across it holds
// twice the columns of one of two side by side, at the same places.
// The window is as high as its cards need, up to the screen's height, and
// scrolls past that.
//
// A switch at the window's top left shows the same groups two more ways:
//   - Tree: the groups as a tree (a split category's sub-categories under
//     it) beside a list of the chosen one's applications, the icon, the
//     name and what it is for on each row;
//   - Group boxes: a titled frame per group with its tiles inside, Pinned
//     (the taskbar's pins; only when there are any) beside Recently used
//     apps, then the ULTRA OS app suite across the window, then the
//     categories two side by side.
// The suite's group (UltraFiler, UltraOffice, UltraPaint ...) is in every
// display. The choice is kept (DesktopSettings::appsDisplay).
//
// The list comes from UltraCanvasDesktopShell::ListApplications, which reads
// the freedesktop entries (on Windows the Start menu) and takes a moment: the
// window opens at once, says it is loading, and fills when the list is
// there, read on a thread of its own. The desktop reads the list once ahead
// of time (Preload, a little after it starts), and a later Open shows that
// list at once and reads it again behind it. One click starts an
// application; a right click pins it to the taskbar or unpins it.
// Version: 0.10.2 - Close() and IsFocused(), for the key that opens and closes it
// Version: 0.10.1 - Open(over): on the desktop's monitor - the new window was measured and
//                   centred on whichever monitor the platform first put it on
// Version: 0.10.0 - the display switch as icons, the cards first and the
//                   default; a settings button (Hooks::openSettings); the
//                   cards' style and heading size (Hooks::cardStyle,
//                   Hooks::headingSize, SetCardLook); applications dropped on
//                   the window are added (Hooks::added, AddFiles), Remove from
//                   Apps window (Hooks::hidden, RemoveApp, the Delete key),
//                   Properties with how an application starts (Hooks::
//                   startOptions, ShowProperties)
// Version: 0.9.0 - one grid of columns for every tile (a sub-category takes
//                  its tiles' columns; the group boxes share them across the
//                  window); the icon's plate is a choice (Hooks::iconPlate,
//                  off to begin with); SetOptions
// Version: 0.8.1 - in front and active when it opens, and when it is asked
//                  for again while open (it came up behind the desktop on
//                  Windows, and a minimised one stayed minimised)
// Version: 0.8.0 - the tree beside a list is back, as a third display
// Version: 0.7.0 - a second display: group boxes (Pinned, Recently used apps,
//                  the ULTRA OS app suite, the categories in pairs), and the
//                  switch between it and the cards; the suite's group
// Version: 0.6.0 - a card per category (bar, name, count, tiles on plates), the
//                  window as high as the cards need; the tree-and-list view
//                  and the view switch are gone
// Version: 0.5.0 - the colours from the theme in force (UltraCanvasTheme), and
//                  again when it changes while the window is open (ApplyLook)
// Version: 0.4.0 - an application dragged onto another category (or moved by
//                  its menu) stays there; a big Start-menu folder is a category
// Version: 0.3.0 - categories and sub-categories, Recent, the tiles and the
//                  tree-and-list views, read off the UI thread after the
//                  window is open; names wrap on the tiles
// Version: 0.2.0 - pin to the taskbar
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopAppCategories.h"
#include "UltraDesktopPanelWork.h"

#include "UltraCanvasDesktopEntry.h"
#include "UltraCanvasDesktopShell.h"   // DesktopLaunchOptions

#include "UltraCanvasWindow.h"

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasContainer;
    class UltraCanvasMenu;
    class UltraCanvasTextInput;
    class UltraCanvasLabel;
    class UltraCanvasListView;
    class UltraCanvasSegmentedControl;
    class UltraCanvasSimpleListModel;
    class UltraCanvasTreeView;
    class UltraCanvasUIElement;
    class UltraCanvasWindowBase;
    struct UCEvent;
}

namespace UltraDesktop {

using AppList = std::shared_ptr<const std::vector<UltraCanvas::UCDesktopEntry>>;

class UltraDesktopAppStarter {
public:
    // What the window needs of the desktop.
    struct Hooks {
        // The taskbar's pins, which the right-click menu reads and sets.
        std::function<bool(const UltraCanvas::UCDesktopEntry&)> isPinned;
        std::function<void(const UltraCanvas::UCDesktopEntry&, bool pinned)> setPinned;
        // The application's history key (the desktop's PinKey).
        std::function<std::string(const UltraCanvas::UCDesktopEntry&)> keyOf;
        // An application was started from the window: into the history.
        std::function<void(const UltraCanvas::UCDesktopEntry&)> started;
        // The history, the latest first, and how Recent and the categories
        // are shown (DesktopSettings: recentApps, recentAppsShown,
        // appsSplitAbove).
        std::function<std::vector<std::string>()> recent;
        size_t recentShown = 8;
        size_t splitAbove = 8;
        // How the window shows the groups (DesktopSettings::appsDisplay):
        // "cards" (the default), "groups" (group boxes) or "tree" (a tree
        // beside a list), and the person's switch between them - three
        // icons, in that order - remembered for the next time.
        std::string display = "cards";
        std::function<void(const std::string& display)> setDisplay;
        // Each icon on a plate - a light rounded square behind it, white in
        // the light look (DesktopSettings::appsIconPlate) - or, the default,
        // the icon alone.
        bool iconPlate = false;
        // The cards' look (DesktopSettings::appsCardStyle,
        // appsCardHeadingSize): "classic" (the sub-categories side by side
        // under their headings) or "boxed" (each sub-category in a box a
        // little lighter than the window, its name small on top), and the
        // size of a card's heading, the category's name, in px.
        std::string cardStyle = "classic";
        int headingSize = 13;
        // The settings button at the head's right end: the launcher's page
        // of the system settings (UOS-Settings > Apps > Apps window). Unset,
        // the window has no settings button.
        std::function<void()> openSettings;
        // Applications removed from the window (DesktopSettings::hiddenApps,
        // by keyOf): not listed. hide(key) removes one; the application
        // itself stays installed.
        std::function<std::vector<std::string>()> hidden;
        std::function<void(const std::string& key)> hide;
        // Programs, shortcuts and desktop entries dropped on the window
        // (DesktopSettings::addedApps, by path): listed beside the installed
        // ones. add(path) keeps a new one, removeAdded(path) lets one go -
        // "Remove from Apps window" on an added application.
        std::function<std::vector<std::string>()> added;
        std::function<void(const std::string& path)> add;
        std::function<void(const std::string& path)> removeAdded;
        // How an application starts (DesktopSettings::appStartOptions, by
        // keyOf): as administrator, in a compatibility mode. Properties shows
        // and sets it; every start from the window uses it.
        std::function<UltraCanvas::DesktopLaunchOptions(const std::string& key)> startOptions;
        std::function<void(const std::string& key, const UltraCanvas::DesktopLaunchOptions&)> setStartOptions;
        // Starts an application - the framework's LaunchApplication with the
        // options, when unset. A test hands one in that starts nothing.
        std::function<bool(const UltraCanvas::UCDesktopEntry&, const UltraCanvas::DesktopLaunchOptions&,
                           std::string* error)> launch;
        // The taskbar's pins (history keys, in the taskbar's order): the
        // group boxes' Pinned group, shown only when there are any.
        std::function<std::vector<std::string>()> pinned;
        // How far the window stays from every edge of the screen when it
        // opens, centred: the thickness of one of the desktop's bars, so the
        // window covers neither the taskbar nor the right bar.
        int screenMargin = 52;
        // Applications dragged to another category (DesktopSettings::
        // appMoves: history key -> category key), and a new move ("" puts
        // the application back where its own categories put it).
        std::function<std::map<std::string, std::string>()> moved;
        std::function<void(const std::string& key, const std::string& groupKey)> setMoved;
        // The applications themselves. The desktop leaves this unset and the
        // window reads the machine's desktop entries on a thread of its own,
        // keeping the list between openings. A host with a list of its own -
        // and a test, which must not depend on what is installed - hands one
        // in here instead, and nothing is read from disk or kept.
        std::function<AppList()> applications;
    };

    explicit UltraDesktopAppStarter(Hooks hooks);
    ~UltraDesktopAppStarter();

    // On the monitor of `over` (the desktop's window)
    void Open(UltraCanvas::UltraCanvasWindowBase* over = nullptr);
    // To the front, and onto the monitor of `over` when it is on another.
    void Raise(UltraCanvas::UltraCanvasWindowBase* over = nullptr);
    void Close();
    // Open while its window is: a window destroyed without its close
    // (the system took it down) opens anew rather than being raised.
    bool IsOpen() const { return open_ && window_ && window_->IsCreated(); }
    // Open, and the window the keyboard types into.
    bool IsFocused() const { return IsOpen() && window_->IsWindowFocused(); }

    // What UOS-Settings changed while the desktop runs (Apps > Apps window):
    // the display, when a category is split, how many applications Recent
    // shows and whether the icons stand on a plate. Kept for the next
    // opening, and an open window is built again with them - nothing is
    // told back to the desktop, which is where they come from.
    void SetOptions(const std::string& display, size_t splitAbove, size_t recentShown, bool iconPlate);
    // The same for the cards' look (Hooks::cardStyle, Hooks::headingSize).
    void SetCardLook(const std::string& cardStyle, int headingSize);

    // Files dropped on the window (or handed in by a test): every one that
    // is an application - a desktop entry, a shortcut, a program, an .app
    // bundle - is added (Hooks::add) and, dropped on a category
    // (`groupKey`), put there; the rest are named in the status. Returns
    // how many were added.
    int AddFiles(const std::vector<std::string>& paths, const std::string& groupKey = "");
    // "Remove from Apps window": an added application is let go of
    // (Hooks::removeAdded), an installed one hidden (Hooks::hide).
    void RemoveApp(const UltraCanvas::UCDesktopEntry& entry);
    // The application's Properties (UltraDesktopAppProperties.h): its
    // window, kept while it is open, for a test to look into.
    void ShowProperties(const UltraCanvas::UCDesktopEntry& entry);
    const std::shared_ptr<UltraCanvas::UltraCanvasWindow>& PropertiesWindow() const { return properties_; }
    // The applications listed now - the installed ones less those removed,
    // with the ones dropped on the window - in the order the window keeps
    // them.
    const AppList& Applications() const { return apps_; }

    // Show these applications in place of the ones the window read for
    // itself: the window's own loader calls this, and so does a host - or a
    // test - that hands it a list (Hooks::applications). The page is built
    // again, keeping the scrolling area and the place the user scrolled to.
    void ShowApps(AppList apps);

    // The window the page lives in, once Open() has made one: for a host
    // that places or raises it, and for a test that looks the page's
    // elements up by their identifiers ("appsFilter", "appsDisplay",
    // "appsSettings", "appsTree", "appsList", "appsTiles", a category's "appsCard:<key>", "appsTitle:<key>" and
    // "appsCount:<key>"; in the group boxes a group's "appsBox:<key>" -
    // "pinned", "recent", "suite", "office" - and a row's "appsRow:<n>"; a
    // group's sub-category "appsSection:<key>:<n>", its heading
    // "appsSub:<key>:<n>" and its tiles "appsGrid:<key>:<n>"; the tiles
    // "appTile:<n>" in the order they are made, each with its button
    // "app:<n>" and, with Hooks::iconPlate, its plate "appPlate:<n>").
    const std::shared_ptr<UltraCanvas::UltraCanvasWindow>& Window() const { return window_; }

    // Read the application list on a thread of its own and keep it, so the
    // next Open shows it at once. The desktop calls it a little after it
    // starts; a second call while one runs does nothing.
    static void Preload();

private:
    // The theme changed: the status, and the headings, tiles and drag label
    // made again in the new colours.
    void ApplyLook();
    void Rebuild();
    // The groups into the scrolling area, as cards or as group boxes;
    // returns the height they need at the width the window has.
    float BuildTiles(const std::vector<AppGroup>& groups);
    float BuildCards(UltraCanvas::UltraCanvasContainer* scroll, const std::vector<AppGroup>& groups,
                     float cardWidth);
    float BuildGroupBoxes(UltraCanvas::UltraCanvasContainer* scroll, const std::vector<AppGroup>& groups,
                          float pageWidth);
    // A group's tiles into `into`, in `perLine` columns `tileWidth` wide and
    // `gap` apart - a grid per section under its heading where the group is
    // split, the sections side by side for as long as a line holds them,
    // each on the columns its tiles stand in. Returns their height.
    // `boxed` (the cards' "boxed" style): each titled section in a box of
    // its own, a little lighter than the window, its heading small on top;
    // the boxes are packed by width, `perLine` columns' worth a line.
    float AddSections(UltraCanvas::UltraCanvasContainer* into, const AppGroup& group, float tileWidth,
                      float gap, int perLine, bool boxed = false);
    // AddSections' boxed half.
    float AddBoxedSections(UltraCanvas::UltraCanvasContainer* into, const AppGroup& group, float tileWidth,
                           float gap, int perLine);
    // How wide a card, or a row of group boxes, is in a window
    // `windowWidth` wide.
    float PageWidthOf(int windowWidth) const;
    // What the tiles' lines depend on at a window `windowWidth` wide, in the
    // display shown: how many tiles a card's line holds, and for the group
    // boxes - whose tiles are as wide as the window lets them be - the width
    // itself. A resize that changes it lays the tiles out again.
    int LineLayoutOf(int windowWidth) const;
    // One application's tile, `width` wide: the plate where there is one,
    // the button over it.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeTile(size_t index, float width);
    // "cards", "tree" or "groups": shown now and kept.
    void SetDisplay(const std::string& display);
    // Build the tree pane - the tree, the list beside it - once, and fill
    // the tree's rows from `groups`. A rebuild that still shows the tree
    // keeps the pane and calls FillTree alone, so the group chosen, the rows
    // opened and the scroll position survive a keystroke in the filter box,
    // a new list of applications or an application moved.
    void BuildTreeAndList(const std::vector<AppGroup>& groups);
    void FillTree(const std::vector<AppGroup>& groups);
    void ShowListOf(const std::string& nodeId);
    // Make the window as high as the cards need (`cardsHeight`), no higher
    // than the screen, and centre it again. Once per opening, on the first
    // list shown: a window that changed its size with every keystroke in the
    // filter box would move under the pointer.
    void FitWindow(float cardsHeight);
    void Launch(const UltraCanvas::UCDesktopEntry& entry);
    // The history key of an entry: Hooks::keyOf, else its command and name.
    std::string KeyOf(const UltraCanvas::UCDesktopEntry& entry) const;
    // apps_ from sourceApps_: the hidden ones out, the added ones in.
    void ComposeApps();
    // Files dropped from another program (the window's event filter): AddFiles
    // on the category under the pointer.
    bool OnDropEvent(const UltraCanvas::UCEvent& event);
    // The Delete key on a focused tile: RemoveApp.
    bool OnKeyEvent(const UltraCanvas::UCEvent& event);
    void ShowAppMenu(const UltraCanvas::UCDesktopEntry& entry, int windowX, int windowY);

    // ----- Dragging an application to another category -----
    // The window's event filter: a press on a tile or a list row, a move of
    // a few pixels, a release over a category (a card, a group box, a node
    // of the tree). It only watches - every event still reaches its element
    // - and the tile's click after a drag is ignored.
    bool OnPointerEvent(const UltraCanvas::UCEvent& event);
    // The application under a window point (a tile, or a list row), -1 none.
    long AppAt(const UltraCanvas::Point2Df& point, int* listRow = nullptr) const;
    // The category under a window point ("" none, never Recent).
    std::string GroupAt(const UltraCanvas::Point2Df& point) const;
    // Where its own categories (and its Start-menu folder) put `entry`.
    std::string NaturalGroupOf(const UltraCanvas::UCDesktopEntry& entry) const;
    void MoveApp(const UltraCanvas::UCDesktopEntry& entry, const std::string& groupKey);
    void ShowDragLabel(const UltraCanvas::Point2Di& at, const std::string& text);
    void HideDragLabel();
    void RebuildSoon();

    struct Drag {
        bool pressed = false;
        bool dragging = false;
        long app = -1;
        int listRow = -1;              // the press was on this list row
        UltraCanvas::Point2Di start;
        std::string target;            // the category under the pointer
    };
    Drag drag_;
    bool suppressClick_ = false;       // a drag just ended on a tile: no click
    std::vector<std::pair<UltraCanvas::UltraCanvasUIElement*, size_t>> tileApps_;      // tile -> application
    std::vector<std::pair<UltraCanvas::UltraCanvasUIElement*, std::string>> dropZones_; // card or box -> category
    std::map<std::string, std::string> nodeGroup_;    // tree node id -> category key
    // The scrolling area the cards sit in. Kept across rebuilds: a keystroke
    // in the filter box rebuilds the page, and an area built afresh each
    // time took the user's place in the list with it. The cards inside it
    // are made again; its scroll position is put back.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> tilesScroll_;
    UltraCanvas::UltraCanvasUIElement* tilesArea_ = nullptr;   // tilesScroll_.get(), for the drop hit-tests
    std::vector<AppGroup> groups_;                    // what the view shows now
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> dragLabel_;
    std::shared_ptr<int> alive_ = std::make_shared<int>(0);

    Hooks hooks_;
    UltraDesktopPanelWork work_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> menu_;
    bool open_ = false;
    int themeHandler_ = 0;   // UltraCanvasTheme::AddChangeHandler's id, removed in the destructor
    std::string filter_;
    std::string display_ = "cards";   // "cards" | "groups"
    int tileNo_ = 0;                  // the next tile's number, for its identifiers
    bool fitted_ = false;    // FitWindow has sized this opening's window
    int builtLines_ = 0;     // LineLayoutOf the width the tiles were laid out for
    AppList apps_;           // what the window lists (ComposeApps)
    AppList sourceApps_;     // the installed applications, as read or handed in
    std::map<std::string, std::string> addedPathOf_;                    // key -> the dropped file
    std::map<std::string, UltraCanvas::UCDesktopEntry> addedEntries_;   // path -> its entry, made once
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> properties_;
    std::string notice_;     // the status after the next rebuild: what was added or removed
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> displaySwitch_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> filterBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> settingsButton_;   // Hooks::openSettings
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> body_;
    // The tree display: the group tree, the list beside it, and which
    // applications each tree node stands for.
    std::shared_ptr<UltraCanvas::UltraCanvasTreeView> tree_;
    std::shared_ptr<UltraCanvas::UltraCanvasListView> list_;
    std::shared_ptr<UltraCanvas::UltraCanvasSimpleListModel> listModel_;
    std::map<std::string, std::vector<size_t>> nodeApps_;
    std::vector<size_t> listed_;
    std::string selectedNode_;
    // The tree rows the user opened, by node id. The rows of a filled tree
    // are new nodes, closed as they are created, so without this every
    // rebuild closed the category the user was looking in.
    std::set<std::string> expandedNodes_;
    // The theme changed: the next rebuild makes the tree pane again (its
    // list's colours are set as it is made) rather than keeping it.
    bool lookChanged_ = false;
};

} // namespace UltraDesktop

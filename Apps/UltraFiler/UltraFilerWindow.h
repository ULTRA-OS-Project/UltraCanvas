// Apps/UltraFiler/UltraFilerWindow.h
// UltraFiler - file manager main window (Windows Explorer style layout):
// the folder tab strip at the very top of the window (an
// UltraCanvasTabbedContainer detached from its pages: the strip is the
// window's top bar, the pages live in the folder pane of the split below,
// and the "+" at the end of the tab list opens another tab), then
// a navigation row (the flat Home and Computer buttons, then Back / Forward /
// Up / Refresh, the History clock toggle, the Favorites heart toggle, folder breadcrumb, and
// the settings gear at the far right opening the settings window), a command
// bar (the "New folder ▾" split button — its arrow lists the same kinds as
// the context menu's "New >" submenu —, Cut / Copy / Paste / Rename / Delete, the
// search field — typing filters the shown folder as-you-type; when nothing
// matches, a centered "Scan sub folder" button (and the Enter key, and the
// button inside the search field) escalates to the background sub-folder
// scan whose matches appear while it runs —, Sort and
// View dropdowns, video preview mode, Preview toggle), a three-pane split with
// the lazy folder tree (UltraCanvasTreeView), the folder content display
// (the tab strip's content host, showing the active tab's
// UltraCanvasFilerWidget - one per tab) and
// the detail pane (shown only while a single previewable file OR a folder is
// selected — a folder only once the double-click interval has passed, so a
// double-click that opens it never flashes its preview; a selection gathered
// with Ctrl leaves it as it is; Esc closes it): a
// selected media file shows in the
// UltraCanvasMediaViewer, a selected folder shows its content through a second
// small-thumbnail UltraCanvasFilerWidget — the two share the one pane. Plus a
// status bar describing the folder and the selection (kept in step with the
// folder listing through the filer's onFolderRefreshed callback).
// The clock button swaps the whole tree + folder area for the History view: a
// tabbed container (Files / Folders / Apps) whose pages are UltraCanvasFilerWidgets
// in small-thumbnail mode showing the recently used paths (UltraFilerHistory)
// as a file list instead of a folder listing. Files and applications enter the
// history when they are opened; a folder enters it when work was done in it
// (a file opened there, or content created / pasted / renamed / deleted / ...,
// reported by the filer's onFolderModified) — not by being browsed.
// The heart button swaps the same area for the Favorites view — the same
// Files / Folders / Apps layout, but showing the deliberately pinned paths
// (UltraFilerFavorites) instead of recent ones. The folder tree's "Pinned"
// section holds the tree pins, whose
// entries navigate like bookmarks; the tree's context menu offers Copy /
// Delete / Paste (folders only), a Pin submenu whose "To Treeview" /
// "To Favorites" flags show and toggle where the folder is pinned, and Unpin
// (pinned entries only). The filer context menus' Extras submenu ends with an
// app-provided block (extrasMenuProvider): "Open prompt", then "Set folder
// icon" / "Remove folder icon" (any folder can be given a picture of the
// user's choosing, converted to QOI and kept in the config directory - see
// UltraFilerFolderIcons), then Pin / Unpin submenus with the same flags, all
// acting on the current selection. The main user folders (Desktop, Documents,
// Downloads, Music, Pictures, Videos) carry icons of their own without
// anything being set.
// The tree follows what the user does to folders: every change a filer widget
// reports through onFolderModified (a folder created, renamed, deleted, or
// moved by a cut and paste, a drop or a context menu) re-syncs that folder's
// rows with the disk - see RefreshTreeFolder.
// The tree's drive entries (the drive roots on Windows, "File System" and the
// mounted volumes elsewhere) are painted with the configured drive background
// colour, and the selected folder with the configured highlight colour; both
// come from the settings window's Display > Treeview page.
// The tree's "Computer" entry (and the Up button from a drive root) opens the
// Computer page in the folder pane, in place of the active tab's folder
// display: the Home and Cloud Storage folders as folder tiles, then one card
// per mounted volume with a pie chart of its used against free space
// (UltraCanvasPieChartElement), its name as the button that opens it, and
// the free / total sizes. The sizes are read off the UI thread and the cards
// follow mounts and unmounts like the tree's drive rows do.
// The split-screen button in the navigation row (left of the clock) turns on
// the split view: the folder tree pane leaves the split and two folder
// displays sit side by side in its place - the active tab's display on the
// left, a second display of its own on the right (with its own Back /
// Forward history and its own remembered folder) - each under a header row
// of a folder-tree button and the display's own breadcrumb. The tree button
// docks the one folder tree down the left of that display, under its header
// (one tree, so it moves to whichever pane's button was pressed last).
// Whichever display was clicked last is the active one: the toolbars, the
// search field, the status bar and the preview pane act on it, exactly as
// they act on the active tab. The navigation row's path bar is hidden then
// (each pane has its own), the two displays are kept to equal widths
// (BalanceSplitPanes), and the preview pane sits under the right-hand pane's
// path bar, beside that display. See SetSplitViewVisible / ActivateSplitSide.
// The preview pane follows a previewed file that changes on disk: a rescan
// that finds it changed reopens it, at most every couple of seconds - a video
// or sound only once its file has settled and it is not playing
// (ReloadChangedPreview).
// Version: 1.61.0 - FetchCloudPreview: a file iCloud has not put on the device is downloaded
//                  before the preview pane shows it (iOS)
// Version: 1.60.0 - VisibleFiler is public: what an extension works with
// Version: 1.59.0 - GetHostWindow: what an extension opens its dialogs over (UltraFilerExtension.h)
// Version: 1.58.0 - FitScanButton: the search field's button gives way to the text typed beside it
// Version: 1.57.0 - the History keeps what is on a drive that is not connected and leaves it out
//                  until the drive is back (ReadHistory; HistoryReason::ViewOpened went)
// Version: 1.56.0 - ReadPins: which pins are there is read behind the window; one whose drive is
//                  away stays, greyed out (PinIsAway, ShowPinIsAway)
// Version: 1.55.0 - WirePagePreview, MakePageSplit: the preview pane beside the Favorites view's
//                  pages, as beside the History's; RefreshFavoritesTabs(fromTop)
// Version: 1.54.0 - ShowFileSelected: a file handed over is selected in its folder
// Version: 1.53.0 - PathBarFolderMenu: the right-click menu of the path bars
// Version: 1.52.0 - ReadHistory, ShowHistoryPage: the History view's lists are read behind the
//                  window and shown from memory; PreviewSourceFiler, PreviewHostSplit: the
//                  preview pane beside the History view's pages; FitCommandBar: what a narrow
//                  window takes off the command bar
// Version: 1.51.0 - RefreshSystemRecents: the system's own recent files join the History view;
//                  OpenInUltraViewer leaves a drawing program's own document to its program
// Version: 1.50.0 - ShowComputerCardMenu: a drive card's context menu (Safely remove, Eject,
//                  Open in new tab, Copy path, Pin, ...); RemovableDriveFor, SafelyRemoveDrive with
//                  its steps (CloseDriveViews, RunDriveRemovalStep, ShowDriveInUseDialog)
// Version: 1.49.0 - PreviewZooms, PreviewHasKeyboard: Ctrl++ / Ctrl+- / Ctrl+0 zoom the previewed file
// Version: 1.48.0 - iOS: "+ Drive > Folder from the Files app..." and the tree's "Files app"
//                  section, kept across launches (FolderAccess)
// Version: 1.47.0 - a folder uploads as a tree (QueueRemoteFolderUpload; merged into a folder on
//                  the drive, a subfolder is made only when the drive does not list it); a failed transfer asks
//                  Retry / Skip / Skip all / Stop (AskAboutFailedTransfer); the drives' files
//                  take their thumbnails from the files they were uploaded from
//                  (remoteThumbnails, AttachRemoteThumbnails); a display showing the folder
//                  follows the uploads into it as they land (uploadsFollowed)
// Version: 1.46.0 - PrintProtectedFiles: Print asks for a protected PDF's password
// Version: 1.45.0 - EntryCountOf: what a tab lists for a folder (MobilePC's emulator test)
// Version: 1.44.0 - RecordHistoryStep, GoToHistoryStep: the Computer page is a step of Back / Forward
// Version: 1.43.0 - ClipboardNote: the status line after Copy / Cut
// Version: 1.42.0 - BuildOpenMenuItems: "Edit in ArtCreator" on a drawing's context menu too
// Version: 1.41.0 - BuildOpenMenuItems: "Edit in UltraPaint" on a picture's context menu
// Version: 1.40.0 - IsOpen: whether the window is still open (a host that
//                  carries UltraFiler hands a later start's folders to it)
// Version: 1.39.0 - ShowBackgroundProgress, statusShowButton: an operation run in the background
// Version: 1.38.1 - ComputerDriveCard::noOwnSize: a RAM disc with no size of its own
// Version: 1.38.0 - ApplyDisplayMode: Settings > Display > Display mode through the theme policy
// Version: 1.37.0 - ApplyLook: the filer's own surfaces from the theme, again on every theme change
// Version: 1.36.0 - OpenRemoteFile, OpenRemoteCopy
// Version: 1.35.0 - VolumeDisplayName, RefreshPathBars, pathBarVolumeNamesApplied: the path
//                  bar names a drive by its volume (Display > Path bar)
// Version: 1.34.0 - ConfirmRemoveRemoteDrive, ConfigureRemoteDrive,
//                  RefreshFolderEverywhere, ShowRemoteFileError
// Version: 1.33.0 - PreviewPanePath: the file shown or on its way
// Version: 1.32.0 - RefreshWslNodes, the Network section (OpenNetworkServer and the
//                  network jobs)
// Version: 1.31.0 - a double-click on a picture, audio file or video starts
//                  UltraViewer with it (OpenInUltraViewer, Settings >
//                  Handling > Opening files)
// Version: 1.30.0 - the navigation row starts with flat Home and Computer buttons
// Version: 1.30.0 - Extras > Open location: the UltraCanvas and system folders
//                  (crash dumps, settings, application data, logs, ...), and
//                  Enter location… (Ctrl+L) for a typed %VAR% / $VAR / ~ path
// Version: 1.30.0 - OpenRamDisc: `UltraFiler --ram-disc` (UltraDesktop's RAM
//                  disc button) shows the RAM disc, or offers to make one
// Version: 1.29.1 - a remote drive's path bar is its own (FillRemoteBreadcrumb):
//                  it was resolved as a local path, which on Windows put an
//                  "ultracloud:" node under the user folder that opened an
//                  empty display; a tab on a drive's top folder is titled
//                  with the drive's name, not its ultracloud:// address
//                  (TabTitleFor)
// Version: 1.29.0 - AllowCloseDuringTransfers: closing during an upload or a
//                  download asks first; an upload onto a name that is taken
//                  asks Keep both / Replace / Skip (PlanRemoteUploads)
// Version: 1.29.0 - the split view's right-hand display is retired when the split
//                  view goes off, and made again when it comes back
// Version: 1.28.0 - a closed tab's folder display is destroyed once its workers
//                  have stopped (RetireDisplay), not while the tab closes
// Version: 1.27.1 - the connection log button on every remote drive
// Version: 1.27.0 - OpenFolders: a second start's folders open in tabs here
// Version: 1.26.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasFileStamp.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasMediaViewerWindow.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasBreadcrumb.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasCloudStorage.h"   // CloudStorageInfo (the Cloud Storage section)
#include "UltraCanvasVolumeMonitor.h" // mounted volumes + mount/unmount notification
#include "UltraCanvasPortableDevices.h" // phones and cameras over MTP / PTP
#include "UltraCanvasNetworkPlaces.h"   // the network's computers and shares, WSL
#include "UltraCanvasRemovableDrives.h" // the drives' "Safely remove"
#include "UltraCanvasFolderWatcher.h"   // UltraCanvasFolderWatchHold: watches kept off a drive being removed
#include "Plugins/Charts/UltraCanvasPieChart.h"  // the drive cards' used / free pie
#include "UltraCanvasImageElement.h"              // ... and the symbol for a drive with no size
#include "UltraFilerFavorites.h"
#include "UltraFilerFolderIcons.h"
#include "UltraFilerFolderViews.h"
#include "UltraFilerHistory.h"
#include "UltraFilerOpenRules.h"
#include "UltraFilerPathReading.h"
#include "UltraFilerSystemRecents.h"
#include "UltraFilerRemoteDrives.h"
#include "UltraFilerRemoteThumbnails.h"
#include "UltraFilerRamDisks.h"

#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"   // the transfer bar
#include "UltraFilerSettings.h"
#include "UltraFilerSettingsDialog.h"
#include "UltraFilerFindTextDialog.h"
#include "UltraFilerConnectionLogWindow.h"
#include "UltraFilerFolderExport.h"
#include "UltraFilerVolumeSpace.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {

// One drop's name conflicts on a drive, asked about in turn (UltraFilerWindow.cpp).
struct RemoteUploadConflicts;

class UltraFilerWindow {
public:
    ~UltraFilerWindow();

    // Creates the window and the whole UI; shows `startFolder` (a file's own
    // folder; falls back to the user's home directory when empty or not there).
    bool Initialize(const std::string& startFolder = "");
    void Show();
    // Folders a later start of UltraFiler handed over (absolute, UTF-8 -
    // UltraCanvasSingleInstance::ListenOpen): each opens in a tab of its own,
    // as the tab strip's "+" opens one, so the folders already open stay where
    // they are. A folder a tab shows already is switched to instead; a file
    // opens its folder and is selected in it; what does not exist is skipped.
    // The window comes forward either way.
    void OpenFolders(const std::vector<std::string>& paths);
    // `UltraFiler --ram-disc` (UltraDesktop's RAM disc button), at start-up
    // or handed over by a later start: shows the first RAM disc mounted now
    // (OpenFolders, so a tab on it already is switched to), or, when there
    // is none, opens the New RAM disc dialog (AddRamDisk). Before the
    // start-up probe has answered it waits for it; a system that cannot
    // make RAM discs says so. The window comes forward either way.
    void OpenRamDisc();
    // The window was made and has not been closed: a program that carries
    // UltraFiler (MobilePC) hands a later start's folders to it, as the one
    // copy per user does, and makes a new UltraFilerWindow otherwise.
    bool IsOpen() const;
    // How many entries the tab showing `folder` lists ("/a/b/" and "/a/b"
    // alike); -1 when no tab shows it. A local folder is listed when it is
    // opened, so a host that handed UltraFiler a folder asks right after -
    // MobilePC logs it, and its emulator test waits for that line.
    int EntryCountOf(const std::string& folder) const;
    // The parent of a dialog an extension opens (UltraFilerExtension.h).
    UltraCanvasWindow* GetHostWindow() const { return window.get(); }
    // The filer the user is looking at: a Favorites / History page while one
    // of those views is shown, the Computer page's folders while that is,
    // else the active tab's filer. Null before the window is built.
    UltraCanvasFilerWidget* VisibleFiler() const;

private:
    // Per-tab browsing state: the folder widget of the tab plus its own
    // Back / Forward history. The vector below always mirrors the tab order
    // of the tabbed container, so tab indexes match.
    struct FilerTabState {
        std::shared_ptr<UltraCanvasFilerWidget> filer;
        std::shared_ptr<UltraCanvasContainer>   page;  // tab content wrapper
        // The round "network" button floating in the display's bottom-left
        // corner that opens the connection log, and the count of failures
        // the log window has not shown yet riding on its corner. Both are on
        // show only while this display is on a remote drive
        // (UpdateConnectionLogButton).
        std::shared_ptr<UltraCanvasButton>      connectionLogButton;
        std::shared_ptr<UltraCanvasBadge>       connectionLogBadge;
        std::vector<std::string> history;      // visited folders
        size_t historyIndex = 0;               // current position in `history`
        bool navigatingHistory = false;        // Back/Forward in flight - don't push
        std::string searchQuery;               // active search ("" = folder display)
        bool searchInContents = false;         // searchQuery is a Find text query
    };

    // The three History tabs, in tab order. The enumerators index
    // `historyFilers` and map onto FilerHistoryKind. The Favorites view uses
    // the same three tabs (indexing `favoritesFilers`, mapping onto
    // FilerFavoriteKind's first three values).
    enum HistoryTab { HistoryFiles = 0, HistoryFolders, HistoryApps, HistoryTabCount };

    // ===== UI CONSTRUCTION =====
    std::shared_ptr<UltraCanvasContainer> BuildNavigationRow();
    std::shared_ptr<UltraCanvasContainer> BuildCommandBar();
    void BuildFolderTree();
    void BuildTabbedContainer();
    // What the pages of the History and Favorites views share: the preview
    // pane follows the page's selection, and the split the pane joins.
    void WirePagePreview(UltraCanvasFilerWidget& page);
    std::shared_ptr<UltraCanvasSplitPane> MakePageSplit(
            const std::string& id, const std::shared_ptr<UltraCanvasTabbedContainer>& tabs);
    // Settings > Display > Tab style: dress every tab strip the window shows
    // (its own, the History and Favorites views', the open Connection log
    // window's) in the chosen design - ApplyTabDesign in
    // UltraCanvasTabDesign.h. Called when the strip is built and from
    // ApplySettings.
    void ApplyTabStripStyle();
    // The filer's own surfaces from the theme (UltraFilerLook.h): the
    // window, the tool rows and buttons, the status strip, the tree, the
    // computer page, the tab strips. Called when the theme changes; the
    // elements that follow the theme by themselves have re-styled by then.
    void ApplyLook();
    void ApplyNewButtonColors();     // the New folder split button's look
    void ApplyScanButtonColors();    // the accent, or red while it says Stop
    void BuildSplitLayout();
    // The parts the split view adds to the split (see SetSplitViewVisible):
    // the header row over the left-hand display, and the right-hand pane
    // with its header row and its own folder display. Built once, at
    // start-up; the split view shows and hides them.
    void BuildSplitViewPanes();
    // The History view (hidden until the clock button turns it on): a tabbed
    // container with one small-thumbnail filer per history kind.
    void BuildHistoryView();
    // The Favorites view (hidden until the heart button turns it on): the
    // same layout showing the pinned paths (UltraFilerFavorites).
    void BuildFavoritesView();

    // ===== TABS =====
    // Creates a tab with its own filer widget showing `path`. Wired to the
    // tab strip's "+" button at the end of the tab list.
    void AddNewTab(const std::string& path, bool activate);
    // A folder display with everything a tab's has - the page wrapper, the
    // widget configured from the settings, every callback wired - and no tab
    // yet: AddNewTab puts one into the tab strip, the split view keeps one as
    // its right-hand display. `suffix` makes the widget ids unique.
    std::unique_ptr<FilerTabState> CreateFolderDisplayState(const std::string& suffix);
    void WireFilerCallbacks(FilerTabState* tab);
    // Refreshes breadcrumb, nav buttons, tree, dropdowns, status bar, window
    // title and preview from the newly active tab.
    void HandleTabSwitched(int index);
    // Brings every control that describes the active display in line with
    // `filer`: the breadcrumb, the search field and its button, the nav
    // buttons, the tree selection, the status bar, the window title, the
    // sort / view dropdowns and the preview pane. Shared by a tab switch and
    // by a change of the active split-view pane.
    void SyncControlsToActiveDisplay();
    // The display the toolbars act on: the tab strip's active tab - or, in
    // the split view while its right-hand pane is the active one, that pane's
    // display (which is in no tab). Every "is this the active display?"
    // check goes through here.
    FilerTabState* ActiveTabState() const;
    // The tab strip's active tab, whichever split-view pane is active.
    FilerTabState* TabStripActiveState() const;
    bool IsActiveTab(const FilerTabState* tab) const;
    int  TabIndexOf(const FilerTabState* tab) const;
    // Every folder display that shows a folder of its own: the tabs, and the
    // split view's right-hand display. What is applied to "every tab" - a
    // setting, a vanished volume, a deleted folder - is applied to all of
    // these.
    std::vector<FilerTabState*> FolderDisplayStates() const;

    // ===== SPLIT VIEW (the split-screen button) =====
    // The two panes of the split view, and which of them is meant.
    enum class SplitSide { Left, Right };
    // Turns the split view on or off. On: the folder tree pane leaves the
    // split (the tree is reached through the panes' tree buttons instead),
    // the right-hand pane joins it after the folder pane and the two
    // displays share the width equally (BalanceSplitPanes); the navigation
    // row's path bar gives way to the panes' own. The right-hand display
    // opens on the folder it last showed, or on the active tab's folder the
    // first time. Off: the right-hand pane leaves, the tree pane comes back
    // as wide as it was, and the active tab is the active display again.
    // The preview pane follows: in the split view it sits under the
    // right-hand pane's path bar, beside that display (rightSplit); out of
    // it, it is the split's last pane again. The state is saved with the
    // settings.
    void SetSplitViewVisible(bool visible);
    // Makes one pane the active display - `filer`, and with it everything
    // the toolbars act on and the status bar and preview describe. Left is
    // the tab strip's active tab, Right the second display. Clicking into a
    // pane does this (a window event filter), as does a tab switch (Left).
    void ActivateSplitSide(SplitSide side);
    // Docks the folder tree down the left of `side`'s display, under its
    // header, or takes it away again. There is one tree, so docking it on
    // one side takes it off the other. The docked tree mirrors and navigates
    // the display it sits beside.
    void SetTreeDockVisible(bool visible, SplitSide side);
    // Rebuilds the two pane headers' breadcrumbs from what their displays
    // show (the left one says "Computer" while that page is up). Nothing to
    // do while the split view is off.
    void RefreshPaneBreadcrumbs();
    // Marks the active pane's header, and the tree buttons' pressed state.
    void StyleSplitHeaders();
    // The two panes' minimum widths: a display's minimum, plus the tree's
    // width for the pane the tree is docked in, plus the preview's for the
    // right-hand pane while the preview is up under its path bar.
    void ApplySplitPaneMinSizes();
    // Puts the two displays of the split view back to the same width: the
    // left-hand pane as wide as the right-hand display, the preview (when it
    // is up, under the right-hand path bar) keeping its own width beside
    // that. A docked tree is part of its pane - it narrows the display it
    // sits beside, not the other pane. Done when the split view comes on,
    // the preview opens or closes, the tree docks or leaves, and the window
    // is resized; the divider between the panes can still be dragged in
    // between.
    void BalanceSplitPanes();
    // The preview pane is up and sits in the right-hand pane (rightSplit),
    // not in the window's split.
    bool PreviewInRightPane() const;
    // Takes the preview pane down wherever it is - the folder display beside
    // it gets its width back - and lets go of the file it showed.
    void ClosePreviewPane();
    // The display whose selection the preview pane shows: the page on screen
    // while the History or Favorites view is up, else the folder display.
    UltraCanvasFilerWidget* PreviewSourceFiler() const;
    // The split the preview pane is in - or, while it is down, the one it
    // would join now: beside the History or Favorites view's pages, under
    // the split view's right-hand path bar, or the window's own.
    UltraCanvasSplitPane* PreviewHostSplit() const;
    // UpdatePreviewPane on the next turn of the event loop: for a change of
    // view, which is often the first half of a navigation - the pane is
    // brought up to date once, with where the window ends up.
    void QueuePreviewUpdate();
    // What ApplySplitPaneMinSizes gives `pane` (kFilerMinWidth while the
    // split view is off): the preview pane's sizing leaves each display at
    // least this.
    int FolderPaneMinWidth(const UltraCanvasContainer* pane) const;
    // Takes `amount` pixels (negative: gives them) out of the listed panes
    // of `sizes`, each in proportion to its width - the preview pane's width
    // comes out of the displays this way and goes back the same way.
    static void TakeFromPanes(std::vector<int>& sizes,
                              const std::vector<size_t>& panes, int amount);
    // Whether the folder tree mirrors the active display right now: always
    // while it has its own pane, and while docked beside the active one in
    // the split view. A tree docked beside the OTHER pane keeps following
    // that pane, so a click into it lands on the row that was under the
    // mouse.
    bool TreeFollowsActiveDisplay() const;

    // ===== FOLDER TREE (lazy) =====
    // Adds a folder node under `parentId`. Whether the folder has subfolders —
    // and so gets an expand button, shown as a placeholder child — is answered
    // by the background probe below, not here.
    void AddTreeFolderNode(const std::string& parentId, const std::string& path,
                           const std::string& label, const std::string& iconFile);
    // Scans `node`'s subfolders into real child nodes (once per node) and drops
    // the placeholder that stood for them.
    void EnsureTreeChildren(TreeNode* node);
    // Brings the tree back in line with the disk after the content of `folder`
    // changed - a subfolder created, renamed, deleted, or moved in or out by a
    // cut and paste, a drop or a context menu. Rows that are gone leave the
    // tree with their subtrees, rows that appeared are inserted in name order,
    // and a folder the tree has not scanned yet only has its expand button put
    // right. A folder the tree does not show is not scanned for this.
    void RefreshTreeFolder(const std::string& folder);
    // Takes `path`, everything below it and the record that any of it was ever
    // scanned out of the tree. Used wherever a folder leaves the tree: deleted,
    // moved away, or sitting on a volume that was unmounted.
    void DropTreeSubtree(const std::string& path);
    // Brings the drive rows back in line with what is actually mounted: a row
    // is added for every volume that appeared and removed for every one that
    // is gone, together with everything the tree remembers about it. Any tab
    // that was inside a volume that went away is moved to the home folder, so
    // nothing keeps showing a folder that no longer exists.
    //
    // Driven by the volume monitor (StartVolumeMonitor), which is what makes a
    // USB stick plugged in while UltraFiler is running appear without a
    // restart - the tree used to be enumerated exactly once, at start-up.
    //
    // The listing - the mounted volumes and the RAM discs, which are found
    // among them - is read on a worker thread and applied when it is in
    // (ApplyDriveLists), so a drive that answers slowly never holds the
    // window: one reading at a time, and a request made during a reading is
    // served by one more reading when it completes. Idempotent: a pass that
    // finds nothing changed changes nothing.
    void RefreshDriveNodes();
    // The UI-thread half: the RAM disc rows first (one row per path - a disc
    // that is also a mounted volume gets its row where it can be ejected),
    // then the drive rows brought in line with `volumes`.
    // `removable` is the drives that can be removed safely, read in the
    // same pass (knownRemovableDrives).
    void ApplyDriveLists(const std::vector<UltraFilerRamDisks::RamDisc>& discs,
                         const std::vector<MountedVolume>& volumes,
                         const std::vector<RemovableDrive>& removable);
    // ===== REMOTE DRIVES =====
    // The "+ Drive" button in the navigation row: it offers an FTP / SFTP
    // server or a cloud account, adds it through UltraCloud's shared
    // add-account dialog, and the drive then appears under the tree's
    // "Remote Drives" section as a place you can browse.
    void ShowAddDriveMenu();
    // Runs the add-account dialog with the provider list narrowed to `kind`,
    // then picks the new drive up into the tree.
    void AddDriveOfKind(RemoteDriveKind kind);
    // Brings the "Remote Drives" rows in line with the configured accounts,
    // and hides the section while there are none - like "Pinned" and
    // "Cloud Storage" above it.
    void RefreshRemoteDriveNodes();
    // Delete on a drive's row under "Remote Drives": asks, then forgets the
    // drive (UltraFilerRemoteDrives::RemoveDrive) - its settings and saved
    // password, never a file on the server. A display on the drive goes to
    // the home folder first. Works whether or not the drive still signs in,
    // which is when it is needed: a drive whose password was changed
    // elsewhere could not be got rid of.
    void ConfirmRemoveRemoteDrive(const std::string& rootPath);
    // "Configure drive" on such a row: the account dialog's edit form
    // (UltraCloud::ShowEditAccountDialog) over the drive's settings. Once
    // saved, the drive's row is renamed, what was cached of it is forgotten
    // and every display on it reads it again with the new settings.
    void ConfigureRemoteDrive(const std::string& rootPath);
    // Refresh on a folder - a row of the tree, a folder of a display, the
    // folder a display shows: it is read again, and so are its rows in the
    // tree and every display showing it. On a drive that means asking the
    // server again (UltraFilerRemoteDrives::RefreshFolder) while what was
    // there stays on screen: the one way to see a change made on the drive
    // from another device. A computer of the Network section has its shares
    // listed again.
    void RefreshFolderEverywhere(const std::string& folder);
    // A file on a drive could not be fetched to be shown, for a reason that
    // will not pass by itself (RemoteFailure::NotFound or Lasting): said in a
    // dialog, not only on the status line. Asked once per selection
    // (remoteFileAlertPath). A file that is no longer there has its folder
    // read again, so it leaves the display.
    void ShowRemoteFileError(const std::string& path, const std::string& why,
                             RemoteFailure failure);
    // A file on a drive the preview does not show - a document, a
    // spreadsheet, an archive - double-clicked or Entered: fetched into
    // UltraFilerRemoteDrives::OpenCopyDirectory and opened with the program
    // this system opens its type with, as a file on the disk is; the status
    // line says that changes to the copy do not reach the drive. A copy
    // fetched before, of the same version of the file, is opened again
    // without a request. A program or a launcher is not started from a
    // drive: the user is told to copy it to this computer first.
    void OpenRemoteFile(const FilerEntry& entry);
    // The copy fetched for OpenRemoteFile, opened with the system's program.
    void OpenRemoteCopy(const std::string& localFile, const std::string& name);
    // ===== PHONES AND CAMERAS (MTP / PTP) =====
    // Asks which portable devices are connected, on a worker thread (a device
    // seen for the first time is opened once to learn whether it is a phone
    // or a camera), and brings their rows and cards in line on the UI thread
    // (ApplyDevices). A request while one is running is served by it.
    void RefreshDevices();
    // Hands the devices to the drives (UltraFilerRemoteDrives::SetDevices),
    // rebuilds their rows under Computer and their cards on the Computer page,
    // and moves a display that was showing a device that is gone to Home.
    void ApplyDevices(const std::vector<PortableDeviceInfo>& devices);
    // One row under Computer per connected device, after the drives - the
    // place Explorer shows a phone. Browsed like a remote drive.
    void RefreshDeviceNodes();
    void AddTreeDeviceNode(const RemoteDrive& drive);
    // Starts watching for devices being plugged in and pulled out.
    void StartDeviceMonitor();
    // ===== LINUX (WSL) AND NETWORK (Windows) =====
    // "Linux": one row per installed WSL distribution (\\wsl$\Ubuntu), read
    // from the registry. A row is not probed - touching a distribution starts
    // it - but offered with an expand button and listed when opened.
    void RefreshWslNodes();
    // "Network": one row per computer - those the network lists, the servers
    // of the user's connections, and those opened by name before
    // (settings.networkServers). Listed off the UI thread (RunNetworkJob).
    void RefreshNetworkComputers();
    void ApplyNetworkComputers(const std::vector<NetworkComputer>& computers);
    void AddTreeNetworkComputerNode(const std::string& serverPath, const std::string& label);
    // A computer's shares: listed off the UI thread, then put under its row,
    // and shown in the folder display when the computer was opened there
    // (OpenNetworkServer).
    void QueueNetworkShares(const std::string& serverPath);
    void ApplyNetworkShares(const std::string& serverPath, const std::vector<NetworkShare>& shares,
                            const std::string& error);
    // "\\NAS" - typed into the path bar, or its row clicked: a computer is not
    // a folder, so its row is opened and its shares listed in the display.
    void OpenNetworkServer(const std::string& serverPath);
    // One job at a time on networkWorker: "" lists the computers, a server
    // path lists its shares. Network calls wait out a computer that does not
    // answer, which must never be the UI thread.
    void QueueNetworkJob(const std::string& job);
    void RunNextNetworkJob();
    // ===== RAM DISCS =====
    // Asks the system, on a worker thread, whether it can make RAM discs and
    // which discs are mounted now, then brings the "+ Drive" button and the
    // "RAM Discs" rows in line on the UI thread. The first such question
    // launches a shell on Windows and macOS (`where imdisk`, `command -v
    // hdiutil`) and took seconds - and it used to be asked on the UI thread
    // when the toolbar was built and again every time the "+ Drive" menu
    // opened, which is why that menu took seconds to appear. The answer is
    // kept by VirtualFS for the life of the process, so once this worker
    // has asked, every later call answers at once. Started from Create();
    // the sweep of Extract and Run's leftover folders rides on it, since it
    // needs the list of discs too.
    void StartRamDiskProbe();
    // Sets the "+ Drive" button's tooltip and enabled state from what the
    // build has and what the probe has answered so far.
    void UpdateAddDriveButton();
    // What the "+ Drive" menu offers as a RAM disc: the probe's answer once
    // it is in, else whether the build has the facility at all - a click
    // before the answer waits for it, in the dialog, rather than the menu
    // waiting for it every time.
    bool RamDisksOffered() const;
    // "+ Drive > RAM disc...": asks for a name and a size, creates the disc
    // (UltraFilerRamDisks, over VirtualFS) and opens it in the folder view.
    // What the dialog shows about the machine is read on a worker first.
    void AddRamDisk();
    // Brings the "RAM Discs" rows in line with the discs mounted now - ones
    // made by an earlier run included, since a disc stays until it is
    // ejected - and hides the section while there are none. Lists the discs
    // itself; ApplyRamDiskList takes a list already made (by the probe).
    void RefreshRamDiskNodes();
    void ApplyRamDiskList(const std::vector<UltraFilerRamDisks::RamDisc>& discs);
    // Asks, then unmounts the disc at `mountPath`: tabs inside it move to
    // Home first, and its row leaves the tree. Everything on it is lost,
    // which is why the question names the disc.
    void ConfirmEjectRamDisk(const std::string& mountPath);
    // ===== FOLDERS FROM THE FILES APP (iOS) =====
    // "+ Drive > Folder from the Files app...": the document picker
    // (UltraCanvasNativeDialogs::SelectFolder) for a folder outside the
    // app's container - iCloud Drive, On My iPhone, another app's, a server
    // the Files app knows - remembered (FolderAccess::Remember), shown under
    // the tree's "Files app" section and opened. Only where
    // FolderAccess::Supported().
    void AddFilesAppFolder();
    // Brings the "Files app" rows in line with `filesAppFolders`, and hides
    // the section while there are none.
    void RefreshFilesAppNodes();
    // "Remove from the list" on such a row: forgets the folder
    // (FolderAccess::Forget) - nothing in it is touched. Displays inside it
    // go to the home folder first, as nothing there can be read any more.
    void RemoveFilesAppFolder(const std::string& path);
    // Adds one drive row. Unlike AddTreeFolderNode this queues no subfolder
    // probe: that probe reads the local filesystem, which has nothing to say
    // about a path on a server. The row's expand button comes from the
    // placeholder below instead, and its subfolders from the drive's listing.
    void AddTreeRemoteDriveNode(const RemoteDrive& drive);
    // Adds one folder row inside a remote drive. The remote counterpart of
    // AddTreeFolderNode: same shape, but the expand button is offered up
    // front rather than probed for, because probing a remote folder means
    // listing it over the network.
    void AddTreeRemoteFolderNode(const std::string& parentId,
                                 const std::string& path,
                                 const std::string& label);
    // Gives a remote row the "..." placeholder child that draws its expand
    // button. Does nothing for a row that already holds children, or whose
    // real children are already in.
    void AddRemoteTreePlaceholder(const std::string& path);
    // Fills a remote folder's row with the subfolders its listing holds.
    //
    // Never waits on a server: it reads the drives' cache, and a miss only
    // queues the fetch. That is what `listingReady` is for - a cache miss and
    // a folder that really holds no subfolders both come back as an empty
    // listing, and only the caller knows which it is. onListingArrived passes
    // true (the answer is in, and an empty one is the truth, so rows that are
    // gone leave and the expand button goes with them); an expand passes
    // false (keep the button and wait for the fetch this call just queued).
    void LoadRemoteTreeChildren(const std::string& path, bool listingReady);
    // Gives one filer widget the hooks that let it show a remote folder and
    // change what is on it (UltraCanvasFilerWidget::isRemotePath,
    // remoteListing, remoteDelete, remoteRename, remoteMakeDirectory).
    void WireRemoteDriveHooks(UltraCanvasFilerWidget* widget);
    // What the status line says about a drive that is busy - "Opening \"Videos\"
    // - receiving folder data...", "Uploading \"clip.mp4\" - 3.2 MB of 8.0 MB".
    // Empty while the drives are idle, which is when the status line goes back
    // to describing the folder in front of the user.
    std::string DescribeRemoteActivity() const;
    // The connection log buttons, one in the bottom-left corner of each
    // folder display: shown while that display is on a remote drive, and red,
    // with the number of failed connections the log window has not shown yet
    // on a badge, when there are any. The first form brings every display's
    // button up to date; the second one display's.
    void UpdateConnectionLogButton();
    void UpdateConnectionLogButton(FilerTabState* display);
    // Whether `path` is a folder on a configured remote drive - FTP / FTPS /
    // SFTP or a cloud drive (Dropbox, OneDrive, Google Drive, Nextcloud,
    // WebDAV), the drives whose every connection step the log records.
    // Nothing local is.
    bool IsRemoteDrivePath(const std::string& path) const;
    // Opens the connection log window, or brings it to the front with the
    // log as it is now.
    void OpenConnectionLog();
    // The window's onWindowClosing. Closing it ends UltraFiler - and with it
    // the uploads and downloads still running or waiting on a remote drive,
    // which UltraFilerRemoteDrives::Stop() calls off. So a close that would
    // end the application while there are any (PendingTransfers) asks first
    // - "An upload is still running — quit anyway?" - and holds the window
    // open until "Quit anyway" is chosen. True lets the close go ahead.
    bool AllowCloseDuringTransfers();
    void AskQuitDuringTransfers(const std::vector<RemoteTransfer>& transfers);
    // Hands the open log window the log as it is now; called a moment after
    // a change, so a burst of steps is one refresh.
    void ScheduleConnectionLogRefresh();
    void RefreshConnectionLogWindow();
    // Puts the progress bar in step with `remoteActivity`: a percentage during
    // a transfer whose size the server gave, the gauge's indeterminate slide
    // during one it did not, and hidden the rest of the time.
    void UpdateRemoteProgressBar();
    // Refreshes whatever display is showing `folderPath`. Used both when a
    // queued listing arrives and after a change to the drive.
    void RefreshRemoteFolderDisplays(const std::string& folderPath);
    // Takes one drive row out of the tree and out of the bookkeeping that
    // would otherwise keep it from ever being scanned again.
    void DropDriveNode(const std::string& path);
    // Starts watching for mounts and unmounts. The monitor reports from its
    // own thread, so the refresh is posted back to the UI thread, and a burst
    // of notifications from one insertion is collapsed into a single pass.
    void StartVolumeMonitor();
    // Adds a drive node (a drive root on Windows, "File System" or a mounted
    // volume elsewhere) under `parentId` and remembers it as a drive, so the
    // configured drive background colour reaches it - now and after every
    // change in the settings.
    void AddTreeDriveNode(const std::string& path, const std::string& label);
    // Pushes the configured tree colours (drive row background, selected
    // folder highlight) into the folder tree.
    void ApplyTreeColors();
    // Gives the folder tree the width Display > Treeview asks for: fitted to
    // the rows on show - 10 px wider than the longest - or the fixed width
    // set there, within the tree's limits and never so wide that the file
    // display (and the preview pane, while it is up) drops below its minimum.
    // The tree's own pane takes it, or, while the split view has the tree
    // docked beside a display, the tree's share of that pane. Fitting
    // measures the text with the window's render context: before there is
    // one it tries once more on the next turn of the event loop (allowRetry).
    void ApplyTreeWidth(bool allowRetry = true);
    // Puts `width` on the tree - in its pane, docked, or kept for when it
    // comes back - kept to what the window leaves it (ApplyTreeWidth's
    // second half, shared with FitTreeToRoom).
    void PlaceTreeWidth(int width);
    // The docked tree's half of that: `width`, kept to what a pane
    // `paneWidth` wide leaves beside a display's minimum (the tree fits into
    // its pane in the split view, never the pane around the tree).
    void SetDockedTreeWidth(int width, int paneWidth);
    // The window was resized, so the room beside the tree changed: the width
    // the tree last asked for is placed again - narrower when the file
    // display would otherwise drop below its minimum, and back to full width
    // when a window made wider again has the room. Nothing is measured: the
    // rows did not change. A divider the user dragged since the last fit
    // stands, as far as the window allows.
    void FitTreeToRoom();
    // The tree's rows changed - added, removed, shown, hidden, opened or
    // closed: a fitted tree is fitted again once the current event is done,
    // so a burst of changes (a folder's subfolders arriving one by one, a
    // stick's several mount reports) costs one measuring pass. Nothing to do
    // while the width is fixed.
    void ScheduleTreeFit();
    // Selects (expanding ancestors as needed) the tree node of `path`.
    void SyncTreeSelection(const std::string& path);

    // Fills the "Cloud Storage" section. Which cloud folders exist is asked
    // off the UI thread (GetCloudStorageFolders touches the registry, a config
    // file and the mount table); the answer posts back and reveals the
    // section, which stays hidden while there is nothing in it.
    void QueueCloudStorageDiscovery();
    void StopCloudStorageDiscovery();
    void ApplyCloudStorageFolders(const std::vector<CloudStorageInfo>& found);

    // Re-derives the tree's Home children after Settings > Display > Home
    // folder flips between "Show all content" and "Show only predefined
    // folders" (ApplySettings calls it on a change).
    void RefreshHomeTreeChildren();

    // "Does this folder contain subfolders?" costs a directory open each, and a
    // single expansion asks it once per child — on a slow or network volume
    // that froze the window for seconds. The question is answered on a worker
    // thread instead; each answer posts back to the UI thread and only then
    // gives the node its expand button.
    void QueueSubfolderProbe(const std::string& path);
    void ApplySubfolderProbe(const std::string& path, bool hasSubfolders);
    void StartSubfolderProbeWorkerLocked();
    void StopSubfolderProbeWorker();
    void SubfolderProbeWorkerMain();

    // ===== SEARCH =====
    // Starts a sub-folder scan of the active tab's folder for names containing
    // `query`; an empty query returns the tab to its normal folder display.
    // The walk runs on a worker thread and its matches reach the display in
    // batches while it goes on (see SubfolderSearchWorkerMain) — the scan used
    // to run on the UI thread, which froze the window for as long as the tree
    // took and, on a large volume, long enough for the user to conclude the
    // application had died. Wired to the search field's Enter, to its in-field
    // "Scan sub folder" button and to the filer's centered "Scan sub folder"
    // button. With `findText` the same walk looks inside the files instead
    // of at their names (Extras > Find text): it lists every file whose name
    // matches findText->filePattern and that contains `query` (its text),
    // case-insensitively unless findText->matchCase.
    void RunSearch(const std::string& query,
                   const FilerFindTextOptions* findText = nullptr);
    // Extras > Find text: asks for the text, the file pattern and the case
    // option, then starts a content search of the browsing view's folder and
    // its sub folders (RunSearch).
    void OpenFindTextDialog();
    // Extras > Export: the one folder the menu acts on (the selected folder,
    // or the shown folder while nothing is selected) - empty when the
    // selection is not exactly one local folder.
    std::string ExportTargetFolder() const;
    // Extras > Export > Folder content / Folder tree content / Folder tree as
    // CSV: opens a text window with the export of ExportTargetFolder(),
    // which can be saved.
    void ExportFolder(FolderExportKind kind);
    // Filter-as-you-type: every edit of the search field narrows the active
    // tab's folder listing to the names containing the text (the filer's
    // name filter — no disk walk). When nothing matches, the filer shows the
    // centered "Scan sub folder" button, which escalates to RunSearch.
    // An empty text ends the filter (and leaves an earlier recursive-result
    // display).
    void ApplyLiveSearchFilter(const std::string& text);
    // Ends every search state of the active tab — the field's text, the live
    // filter, a running scan and a result display — used by the file-creation
    // commands, whose fresh entry has to be visible in the folder display.
    void ResetSearchState();

    // ===== SUB-FOLDER SEARCH (background, incremental) =====
    // Everything the worker and the UI thread share about one scan. Held by
    // shared_ptr so a cancelled or superseded scan can be dropped without
    // waiting for its thread, and so a batch still queued for the UI thread
    // can tell which scan it belongs to.
    struct SubfolderSearchState {
        std::mutex mutex;
        std::vector<std::string> pending;      // matches not yet on screen
        std::atomic<bool> cancelled{false};
        std::atomic<bool> drainPosted{false};  // one batch in flight at a time
        std::atomic<bool> finished{false};     // the walk ran out of folders
        std::atomic<bool> truncated{false};    // stopped at kMaxSearchResults
        std::atomic<size_t> matches{0};
        std::atomic<size_t> foldersScanned{0};
        std::atomic<size_t> filesRead{0};      // content search: files opened
        // Hidden folders the walk did not enter because the display does not
        // show hidden files, and the first few of their names (under mutex).
        std::atomic<size_t> hiddenFoldersSkipped{0};
        std::vector<std::string> hiddenFolderNames;
    };
    // The walk itself: an explicit folder stack (no recursive iterator, whose
    // errors are awkward to contain), symlinks and junctions never entered so
    // a reparse-point loop cannot run forever, and a depth cap on top of that.
    void SubfolderSearchWorkerMain(std::shared_ptr<SubfolderSearchState> state,
                                   std::shared_ptr<std::atomic<bool>> alive,
                                   std::string root, std::string needle,
                                   bool inContents, bool matchCase,
                                   std::vector<std::string> filePatterns,
                                   bool includeHidden,
                                   uint64_t generation);
    // Moves what the worker has found onto the display (UI thread), refreshes
    // the status line and, when the walk is done, retires the worker.
    void DrainSubfolderSearch(std::shared_ptr<SubfolderSearchState> state,
                              uint64_t generation);
    // Cancels a running scan; the results found so far stay on screen. The
    // worker is set aside rather than waited for (see StopSubfolderSearch).
    void StopSubfolderSearch();
    // Joins the workers of cancelled scans: the ones that have finished, or
    // all of them when `waitForAll` (window shutdown).
    void ReapSearchWorkers(bool waitForAll);
    // What the command bar shows at the width it has. Down to a point the
    // search field and then the dropdowns' texts give way; the captions
    // never do. Narrower than that the Video setting goes, and at the last
    // the two captions as well and the Preview button's text - the search
    // field and the button itself stay.
    void FitCommandBar();
    // What the search field's button shows: its words while they and all of
    // what was typed fit the field, then an icon, and nothing where even that
    // would leave no readable field.
    enum class ScanButtonForm { Words, Icon, Hidden };
    ScanButtonForm FitScanButton(const std::string& words) const;
    // Defers UpdateScanButton() off the layout pass that changed the width.
    void ApplyScanButtonFit();
    // The search field's in-field button: "Scan sub folder" while there is
    // something to search for, "Stop" while a scan runs.
    void UpdateScanButton();

    // ===== NEW ENTRY (the command bar's "New folder ▾" split button) =====
    // The primary section creates a folder (the old "New folder" button);
    // the arrow opens ShowNewEntryMenu below. Both creation commands end the
    // search first (ResetSearchState), so the fresh entry and its rename
    // editor are on screen.
    void CreateNewFolderCommand();
    void CreateNewDocumentCommand(const FilerNewDocumentType& type);
    // The arrow's menu under the button: the same entries as the filer
    // context menu's "New >" submenu — Folder (Ctrl+F), then the filer's
    // document kinds (Text, Doc, Spreadsheet, Bitmap, Vector, Audio, Video).
    void ShowNewEntryMenu();

    // ===== HISTORY (the clock button) =====
    // Swaps the tree + folder area for the History view and back. It shows
    // what was last read behind the window (ReadHistory), so it opens at once.
    void SetHistoryVisible(bool visible);
    // Shows the three lists as last read and has them read again: what has
    // meanwhile gone from the disk, and what was used in other programs a
    // moment ago, is brought in step when that lands. `fromTop` for a view
    // that is being opened: each list at its top, nothing selected.
    void RefreshHistoryTabs(bool fromTop = false);
    // Why the lists are read again; the later ones ask for more.
    enum class HistoryReason {
        WindowActivated,   // back from another program: read on only when the system's list moved
        ListsNeeded        // start-up, another limit, a drive that came or went, the view
                           // looked at: everything is read
    };
    // Reads what the History view shows on a worker thread: the system's own
    // recent files (UltraFilerSystemRecents.h), which of the recorded ones
    // are still there, and each entry's size, date and type. None of it is
    // asked on the UI thread - a few hundred files, on Windows each a
    // shortcut to open first and any of them on a drive that is gone, held
    // the window up for seconds when the clock button was pressed. An entry
    // that was deleted is forgotten; one whose drive is not connected is left
    // out of the view and back in its place when the drive is.
    void ReadHistory(HistoryReason reason);
    // Hands page `index` the list as it is in memory. A page that shows it
    // already is left alone, unless `fromTop`.
    void ShowHistoryPage(int index, bool fromTop = false);
    // Puts `entries` on a page of the History or Favorites view, unless they
    // are what it shows (`shown`, brought up to date) - always with `fromTop`.
    static void ShowPageEntries(UltraCanvasFilerWidget& page, std::vector<FilerEntry>& shown,
                                std::vector<FilerEntry> entries, bool fromTop);
    // An entry about to be recorded is read here, so its page can show it.
    // False when there is no such file on this computer's disk - it is in an
    // archive, or on a remote drive - and it is not to be recorded.
    bool NoteHistoryEntry(const std::string& path);
    // Remembers an entry the user just opened, in the list its kind belongs to.
    void RecordEntryInHistory(const FilerEntry& entry);
#ifdef ULTRACANVAS_HAS_ULTRAWIN
    // Double-clicked Windows executable: runs it through UltraWin (Wine
    // tier) in a per-app environment, off the UI thread — first launches
    // create the environment, which takes a while. Status-bar feedback only;
    // when Wine is missing the status bar says how to get it.
    void LaunchWindowsExecutable(const FilerEntry& entry);
    // Runs the entry in the given environment on a worker thread, with
    // status-bar feedback (called once the environment is decided).
    void StartWindowsLaunch(const FilerEntry& entry,
                            const std::string& environment);
#endif
    // Remembers a folder the user did something in (opened a file there,
    // created / pasted / renamed / deleted something, ...). Browsing a folder
    // is not enough - the Folders tab lists folders that were worked in.
    void RecordFolderInHistory(const std::string& folder);
    // What the window does with a folder whose content the user changed, from
    // wherever the change came (the file display, the folder preview, a paste
    // or a drop onto a tree node): it joins the History view's Folders tab, the
    // folder tree is re-synced with the disk, and every other display showing
    // that folder re-lists it. `source` is the widget that reported the change
    // and has already re-listed itself; pass it so it is not scanned twice.
    void HandleFolderModified(const std::string& folder,
                              UltraCanvasFilerWidget* source = nullptr);
    // A history tile was activated: leaves the History view and shows the path
    // in the browsing view (a folder is opened, a file's folder is opened).
    // The Favorites view's tiles go through it too.
    void OpenHistoryEntry(const std::string& path, bool isFolder);
    UltraCanvasFilerWidget* ActiveHistoryFiler() const;

    // ===== FAVORITES (the heart button) =====
    // Swaps the tree + folder area for the Favorites view and back; showing
    // it and showing the History view are mutually exclusive.
    void SetFavoritesVisible(bool visible);
    // Leaves whichever of the History / Favorites views is shown - the folder
    // browsing has to be visible for navigation and file commands.
    void ShowBrowsingView();
    // Hands the three favorites filers the pins as last read, and reads them
    // again (ReadPins).
    // `fromTop` is for the view being opened: scrolled to the top, nothing
    // selected; otherwise both stay as they are.
    void RefreshFavoritesTabs(bool fromTop = false);
    void ShowFavoritesPages(bool fromTop = false);
    UltraCanvasFilerWidget* ActiveFavoritesFiler() const;
    // Looks at every pin on a worker thread - the Favorites view's and the
    // tree's: a deleted one is forgotten, one whose drive is not connected
    // stays and is shown greyed out (UltraFilerPathReading.h). Asked for at
    // start, when a drive comes or goes, when a folder was changed here, when
    // the window comes to the front, and whenever pins are shown again.
    // Never on the UI thread: a network drive that is switched off holds the
    // caller up for many seconds, every time.
    void ReadPins();
    // Is a pin's drive away (or, with a drive of the Remote Drives section, no
    // longer set up)? As last read; never asks the disk.
    bool PinIsAway(const std::string& path) const;
    // The tile of a pin: as last read, or - on a remote drive, which the disk
    // knows nothing of - made from its path. False: not read yet.
    bool PinEntry(const std::string& path, bool isFolder, FilerEntry& entry) const;
    // Something was asked of a pin whose drive is away: says so, and looks
    // whether it is back.
    void ShowPinIsAway(const std::string& path);
    static std::string PinIsAwayNote(const std::string& path);
    // The list a selected entry is pinned to or would be. An entry that is not
    // there cannot be asked what it is; the list that holds it knows.
    FilerFavoriteKind PinKindOf(const FilerEntry& entry) const;
    // Hands the keyboard to VisibleFiler() after the view on screen changed
    // - a tab picked, the History or Favorites view shown or left, one of
    // their Files / Folders / Apps pages picked, the Computer page shown or
    // left. A view that goes away takes the focus of whatever was inside it,
    // and a click on a tab or a toolbar button does not take it
    // (SetFocusOnClick(false), MakeToolButton): without this the display's
    // shortcuts (Ctrl+V, Ctrl+A, Delete, F2, ...) reached nothing until the
    // listing was clicked. Taken from nothing, from another folder display
    // (the split view's other pane) and from a button reached with Tab; a
    // text field (the search box), the folder tree and the tab strip
    // reached with F6 keep it.
    void FocusVisibleDisplay();
    // What the Pin / Unpin entries act on: the visible filer's selection, or
    // the shown folder itself while nothing is selected in the browsing view.
    std::vector<FilerEntry> PinTargets() const;

    // ===== COMPUTER PAGE (the tree's "Computer" entry) =====
    // The page lives in the split's folder pane next to the tab content host
    // and replaces it while shown; the tabs keep their folders meanwhile, and
    // anything that shows a folder - a navigation, a tab switch, Back /
    // Forward, an entry opened from History - hides it again. Esc hides it
    // too, and the tree keeps "Computer" selected while it is up.
    void BuildComputerPage();
    void SetComputerPageVisible(bool visible);
    // What a drive is called on the path bar (Display > Path bar): the label
    // its tree row has, from the last drive listing ("My Passport Ultra
    // (D:)"); empty for a root that listing did not have.
    std::string VolumeDisplayName(const std::string& root) const;
    // Rebuild the path bars - the main one and the split view's two - for
    // the folders they show.
    void RefreshPathBars();
    // What the Computer page shows: everything (the tree's Computer row, the
    // breadcrumb, Up), or one section - the tree's Cloud Storage, Remote
    // Drives or RAM Discs row. Opens the page if it is not up.
    enum class ComputerSection { All, Cloud, Remote, Ram };
    void ShowComputerSection(ComputerSection section);
    // Re-lists the page's folders (Home, then the Cloud Storage folders the
    // tree found) and rebuilds the drive cards from what is mounted right
    // now; the sizes come in afterwards (QueueVolumeSpaceQuery).
    void RefreshComputerPage();
    void RefreshComputerFolders();
    void RebuildComputerDriveCards(const std::vector<MountedVolume>& volumes);
    // Pushes a volume's sizes into its card: the pie's two slices (used /
    // free, the used one coloured by how full the volume is), the centre
    // percentage and the "free of" line.
    void ApplyVolumeSpaceToCard(const VolumeSpace& space);
    // Reads the sizes of the listed volumes on a worker thread and posts
    // them back (ApplyVolumeSpaces): std::filesystem::space on a network
    // share that stopped answering waits out a timeout, which the window
    // must not. A query asked for while one runs is run again once that
    // one has answered, so the newest set of volumes is always measured.
    void QueueVolumeSpaceQuery();
    void StopVolumeSpaceQuery();
    void ApplyVolumeSpaces(const std::vector<VolumeSpace>& spaces);
    // The folders the page lists: the home folder, then the cloud folders
    // under the tree's Cloud Storage section, in the tree's order.
    std::vector<std::string> ComputerPageFolderPaths() const;
    // What a card on the Computer page stands for: its context menu offers
    // what can be done to that kind of drive.
    enum class ComputerCardKind { Volume, Device, RamDisc, Remote };
    // The context menu of a drive card, at the pointer: Open, Open in new
    // tab, Copy path, Pin, then what the kind allows - Safely remove for a
    // USB stick or card, Eject for a RAM disc, Configure / Remove for a
    // remote drive, Open prompt and Attributes for a local volume - and
    // Refresh drives.
    void ShowComputerCardMenu(ComputerCardKind kind, const std::string& path,
                              const UCEvent& event);
    // The Pin submenu (To Treeview / To Favorites) for `target`, shared by
    // the tree's context menu and the drive cards'.
    MenuItemData BuildPinSubmenu(const std::string& target, bool enabled);

    // ===== SAFELY REMOVE (USB sticks, memory cards, external disks) =====
    // The removable drive `mountPath` is a volume of, from the list the last
    // drive pass read; null when it is none (the system drive, an internal
    // disk, a network drive) or the list has not come in yet.
    const RemovableDrive* RemovableDriveFor(const std::string& mountPath) const;
    // Unmounts every volume of the drive holding `mountPath` and powers it
    // off, on a worker thread. First every view of it in this window goes
    // (CloseDriveViews) and a watch hold keeps the process's watches off it -
    // a folder being shown is a handle the system refuses to remove a drive
    // with - and Explorer's windows on it are closed. The status line says
    // when it can be pulled out. Refused, it finds out who holds the drive
    // and offers the next steps (ShowDriveInUseDialog).
    void SafelyRemoveDrive(const std::string& mountPath);
    // Every view of the drive in this window goes: a tab showing it is
    // closed (the last one goes Home), the split view's other display goes
    // Home, a preview of a file or folder on it is closed.
    void CloseDriveViews(const std::vector<std::string>& mountPoints);
    // The steps of a removal, each on the worker: remove (closing Explorer's
    // windows on the drive first), ask the programs holding it to quit and
    // remove, end them and remove, take the drive from under them - or only
    // look for who holds it, as administrator, through the elevated helper.
    enum class DriveRemovalStep {
        Remove, ClosePrograms, EndPrograms, Force, LookAsAdministrator, CloseAsAdministrator, EndAsAdministrator
    };
    struct DriveRemovalAnswer {
        bool removed = false;
        std::string error;                  // why the system refused
        std::vector<DriveHolder> holders;   // who holds it now, when refused
        std::string holdersError;           // why they could not be looked up
        std::vector<std::string> notClosed; // "Word (4312): still running - ..."
        bool lookedAsAdministrator = false; // the holders are an elevated copy's list
        bool declined = false;              // an elevated step: No at the consent prompt
        bool elevatedRan = false;           // Close / End as administrator: the elevated copy ran
        std::vector<int64_t> askedAsAdministrator;   // ... and the programs it was asked to close
    };
    void RunDriveRemovalStep(DriveRemovalStep step, std::vector<DriveHolder> programs = {});
    void OnDriveRemovalAnswer(DriveRemovalStep step, const DriveRemovalAnswer& answer);
    // The refusal, who holds the drive and what each holds, and the steps:
    // Look as administrator (nothing found that can be closed), Try again,
    // Close programs (each asked to quit, as its Quit would), End programs
    // (for those that did not), Close / End as administrator (programs only
    // an elevated copy may close, after Windows' consent prompt), Force
    // remove (Windows, macOS: after a warning that what those programs have
    // not saved is lost), Cancel.
    void ShowDriveInUseDialog(const DriveRemovalAnswer& answer);
    void ConfirmForceRemove();
    // The removal is over - done or given up: the watch hold lifts.
    void FinishDriveRemoval();
    // Rebuilds the breadcrumb for `path`, with the strip's leading
    // "Computer" node opening the Computer page rather than the drive root.
    void RebuildBreadcrumb(const std::string& path);
    // The breadcrumb while the Computer page is shown: the single "Computer"
    // node, whose dropdown still lists the drives.
    void ShowComputerBreadcrumb();
    // The two above for any strip: the navigation row's, and the split view's
    // pane headers. `onNavigate` is what a click on a folder node does.
    void FillFolderBreadcrumb(UltraCanvasBreadcrumb* crumb, const std::string& path,
                              std::function<void(const std::string&)> onNavigate);
    void FillComputerBreadcrumb(UltraCanvasBreadcrumb* crumb);
    // FillFolderBreadcrumb for a remote drive's path: Computer, the drive
    // under its tree label, then its folders - never resolved against the
    // local filesystem.
    // A tab's caption for `path`: the folder's name, the home folder's
    // "Home", and on a drive's top folder the drive's name.
    std::string TabTitleFor(const std::string& path) const;
    void FillRemoteBreadcrumb(UltraCanvasBreadcrumb* crumb, const std::string& path,
                              std::function<void(const std::string&)> onNavigate);
    // The right-click menu of a folder on a strip that shows `shown`: Open
    // folder (as a click does, so greyed for the folder shown), Open in new
    // tab, Copy path.
    std::vector<MenuItemData> PathBarFolderMenu(const std::string& folder, const std::string& shown,
                                                const std::function<void(const std::string&)>& onNavigate);
    // Pin > To Favorites: each target goes into the tab its kind belongs to.
    void PinTargetsToFavorites();
    // Pin > To Treeview: each target folder appears under the tree's Pinned
    // node.
    void PinTargetsToTree();
    // Unpin > To Favorites / To Treeview: the reverse of the two Pin actions.
    void UnpinTargetsFromFavorites();
    void UnpinTargetsFromTree();
    // The app's tail of the filer context menus' Extras submenu (wired into
    // every filer's extrasMenuProvider, rebuilt on each open): "Open prompt",
    // the "Open location" submenu, then Pin / Unpin submenus whose "To Treeview" / "To Favorites" flags
    // show whether the current selection is pinned there.
    std::vector<MenuItemData> BuildExtrasMenuItems();

    // ===== FOLDER ICONS (Extras > Set folder icon) =====
    // The icon a folder is drawn with, as an absolute image path: the one the
    // user set for it, else the icon of a well-known user folder (Desktop,
    // Documents, Downloads, Music, Pictures, Videos), else "" — which is what
    // makes the file display draw its own folder shape.
    std::string FolderIconPath(const std::string& folderPath) const;
    // The icon file a tree row shows when its folder has no icon of its own -
    // "drive.png" for a drive entry, "home-user.svg" for Home, "cloud.svg"
    // under Cloud Storage, else the plain folder.
    std::string DefaultTreeIconFile(const TreeNode* node) const;
    // The icon file of a folder's bookmark under "Pinned": the one its own
    // row has (DefaultTreeIconFile of that row), or - with no row in the tree
    // yet - Home's, a drive's for a filesystem root, a folder's otherwise.
    std::string PinnedTreeIconFile(const std::string& path) const;
    // The name of a folder's bookmark under "Pinned": its own row's ("Home",
    // "File System", a volume name), or - with no row yet - those names for
    // the home folder and "/", the folder's name otherwise.
    std::string PinnedTreeLabel(const std::string& path) const;
    // Gives every bookmark under "Pinned" the icon and the name its folder's
    // own row shows. Run once the bookmarks are made and after a section
    // (drives, cloud folders, RAM discs, remote drives, Home) gains rows.
    void SyncPinnedTreeRows();
    // Installs FolderIconPath as a freshly created file display's
    // folderIconProvider, so every view of it draws the icons.
    void WireFolderIconProvider(UltraCanvasFilerWidget* target);
    // Installs the favorite heart: every entry that is in the Favorites view
    // (not one only pinned into the tree) carries it at the left of its row
    // or tile. Not on the Favorites view's own pages, where every entry is
    // one. RepaintFavoriteMarks() redraws the displays after a pin changes.
    void WireFavoriteMarkProvider(UltraCanvasFilerWidget* target);
    // Settings > Display > Favorite folders on one display (the highlight,
    // its colour for the theme shown, the heart), and on every display that
    // marks favorites - after a settings change and a theme change.
    void ApplyFavoriteHighlight(UltraCanvasFilerWidget* target);
    void ApplyFavoriteHighlightEverywhere();
    void RepaintFavoriteMarks();
    // Extras > Set folder icon: opens the image file dialog and gives the
    // chosen picture — converted to QOI — to the selected folders (or, with
    // nothing selected, to the shown folder). Extras > Remove folder icon
    // takes it away again.
    void SetFolderIconForTargets();
    void RemoveFolderIconForTargets();
    // The folders the two entries above act on: the selected ones, or the
    // shown folder while nothing is selected.
    std::vector<std::string> FolderIconTargets() const;
    // Repaints what shows a folder's icon after it changed: its tree row and
    // every file display.
    void RefreshFolderIcons(const std::vector<std::string>& folders);

    // ===== FOLDER TREE: PINNED SECTION + CONTEXT MENU =====
    // Brings the children of the tree's "Pinned" node in line with the pinned
    // folders, and reads which of those are there (ReadPins).
    void RefreshPinnedTreeNodes();
    void ShowPinnedTreeNodes();   // the first half: the pins as last read
    // Expands the tree's "Pinned" node, so a fresh pin is seen rather than
    // left behind a collapsed header.
    void RevealPinnedTreeSection();
    // The folder a tree node stands for: the node id itself, or the target of
    // a pinned entry; "" for the Computer root, the Pinned header and the
    // lazy "..." placeholders.
    std::string TreeNodeTargetPath(const TreeNode* node) const;
    // Drag-and-drop of files/folders onto the tree. `IsTreeDropTarget` reports
    // whether a node accepts a drop (the Pinned section, or a folder node);
    // `DropFilesOnTreeNode` pins onto the Pinned section or moves the files into
    // a folder node, returning whether it handled the drop.
    bool IsTreeDropTarget(const TreeNode* node) const;
    // Queues the upload of `files` into the remote folder `folder`, one request
    // per file, and puts what happened on the status bar: how many are on
    // their way to which drive, and how many were left out (a folder, a
    // remote entry) with the first reason. Returns the number queued; the
    // reason for what was left out comes back in `firstRefusal`. Used by a
    // drop on a remote row of the tree and by a drop onto a remote folder in
    // a display (the widget's remoteUpload hook).
    //
    // A file whose name is already taken in the folder is not replaced
    // without a word: it is asked about the way a paste is (PlanRemoteUploads).
    // The folder is listed afresh first - a file of that name may have
    // appeared since it was last opened - and the files wait for the answer
    // (uploadsAwaitingListing); they count as queued meanwhile.
    int UploadToRemoteFolder(const std::string& folder,
                             const std::vector<std::string>& files,
                             std::string& firstRefusal);
    // The uploads of `files` into `folder` once `there`, its listing, is
    // known. A file whose name is taken there is settled by Settings >
    // Handling's standing answer (settings.conflictPolicy) - or, when that is
    // Ask, asked about: Keep both (uploaded beside it as "name (2)"), Replace,
    // Skip or Stop, with "Apply to all" for the rest. The others are queued
    // at once. Returns how many were queued or are being asked about.
    int PlanRemoteUploads(const std::string& folder, const std::vector<std::string>& files,
                          const std::vector<FilerEntry>& there, std::string& firstRefusal);
    // Asks about the next taken name of `run`, queueing what each answer says.
    void AskRemoteUploadConflict(const std::shared_ptr<RemoteUploadConflicts>& run);
    // Queues (local file, name on the drive - empty for its own) pairs and
    // puts on the status bar how many are on their way where, and why any
    // were left out.
    // A local folder among them goes up as a tree (QueueRemoteFolderUpload);
    // one whose name is in `mergeInto` - a folder already there - is merged
    // into it rather than made.
    int QueueRemoteUploads(const std::string& folder,
                           const std::vector<std::pair<std::string, std::string>>& items,
                           std::string& firstRefusal,
                           const std::set<std::string>& mergeInto = {});
    // Whether the folder an upload goes into is on the drive already.
    enum class RemoteFolderThere {
        No,        // made (MakeDirectory)
        Yes,       // merged into: not made
        Maybe      // a subfolder of one merged into: made only if the drive's
                   // listing does not show it (Submit's mayExist)
    };
    // The local folder `localDir` uploaded into the remote folder `parent` as
    // `name`: the folder made there as `there` says, then its files uploaded
    // into it and its subfolders the same way, in the order the drive's queue
    // runs them. At most `budget` files, counted down; links to folders are
    // not followed. Returns how many files were queued.
    int QueueRemoteFolderUpload(const std::string& parent, const std::string& localDir,
                                const std::string& name, RemoteFolderThere there,
                                std::string& firstRefusal, std::size_t& budget);
    static constexpr std::size_t kMaxFolderUploadFiles = 10000;
    // An upload's thumbnail source (remoteThumbnails): the local file it
    // sends, under the remote path it gets.
    void RecordRemoteUpload(const std::string& folder, const std::string& localFile,
                            const std::string& remoteName);
    void SaveRemoteThumbnailSources();
    static std::string RemoteThumbnailSourcesFile();
    // Each remote file of a listing that has a local file to draw its
    // thumbnail from - the one it was uploaded from, or a preview copy
    // fetched before - is given it (FilerEntry::thumbnailPath).
    void AttachRemoteThumbnails(std::vector<FilerEntry>& entries) const;
    // A failed upload or download (onTransferFailed): asked about - Retry,
    // Skip, Skip all, Stop - one at a time, in the order they failed. False
    // for a failure that is not asked about (a file fetched to be opened,
    // which says why on its own).
    bool AskAboutFailedTransfer(const RemoteFailedTransfer& failed);
    void ShowNextTransferFailure();
    // The mirror of it: queues the download of the remote `files` into the
    // local folder `folder`, one request per file, and puts what happened on
    // the status bar. Returns the number queued, with the first reason for
    // what was left out (a folder, a path that is already local, a drive that
    // is gone) in `firstRefusal`. Used by a drop of a drive's entries on a
    // local row of the tree and by the same drop in a display (the widget's
    // remoteDownload hook).
    int DownloadToLocalFolder(const std::string& folder,
                              const std::vector<std::string>& files,
                              std::string& firstRefusal);
    bool DropFilesOnTreeNode(TreeNode* target,
                             const std::vector<std::string>& files);
    // The tree's context menu (Copy / Delete / Paste / Pin / Unpin) at the
    // pointer.
    void ShowTreeContextMenu(TreeNode* node, const UCEvent& event);
    // Paste the clipboard files into `folder` (tree context menu's Paste).
    void PasteIntoFolder(const std::string& folder);
    // Delete `path` from disk (after the confirm dialog) and take it out of
    // the tree, the pins and every tab that was showing it.
    void ConfirmDeleteTreeFolder(const std::string& path);

    // ===== NAVIGATION =====
    void NavigateTo(const std::string& path);
    void NavigateBack();
    void NavigateForward();
    void NavigateUp();
    void HandlePathChanged(FilerTabState* tab, const std::string& path);
    // A step of the tab's Back / Forward history: a folder, or the Computer
    // page (kComputerHistoryEntry), which is a view over the folder display
    // and no path of its own. A step after the current one is dropped, and
    // the same step twice in a row is one.
    void RecordHistoryStep(FilerTabState* tab, const std::string& entry);
    // Goes to the tab's history step `index`: the Computer page, or a folder.
    void GoToHistoryStep(FilerTabState* tab, size_t index);
    static constexpr const char* kComputerHistoryEntry = "\x01computer";
    // Per-folder display state (UltraFilerFolderViews). Entering a folder puts
    // back the view type and sort order it was last looked at with; changing
    // either while a folder is shown records it against that folder.
    void ApplyFolderView(FilerTabState* tab, const std::string& path);
    void RememberFolderView(FilerTabState* tab);
    void UpdateNavButtons();
    // Repaints the sort-direction button from the filer's own direction:
    // sort-up.svg while ascending, sort-down.svg while descending.
    void UpdateSortOrderButton();
    // Points the command bar's View dropdown, Sort dropdown and sort-direction
    // button at the display on screen (VisibleFiler): the active tab's folder,
    // or a History / Favorites page, or the Computer page. Those three show
    // lists in an order of their own (most recently used first, pin order,
    // Home first) that sorting cannot change, so while one is up the Sort
    // dropdown names that order in an entry of its own and is greyed out
    // together with the direction button; the View dropdown stays live and
    // switches the page shown. Leaving the view puts the tab's own sort back
    // into both. Called whenever what is on screen changes.
    void SyncCommandBarToVisibleDisplay();
    // The fixed order of the display on screen ("Last used", "Order pinned",
    // ...) and its direction, or false for a sortable folder display.
    bool VisibleFixedOrder(std::string& label, bool& ascending) const;

    // ===== SELECTION / PREVIEW / STATUS =====
    void UpdateStatusBar();
    // Turns `display`'s own info bar off and has its line shown in the status
    // bar instead (GetSelectionInfo, onSelectionInfoChanged).
    void ShowInfoInStatusBar(UltraCanvasFilerWidget& display);
    // Window title: app name + version + what is on screen (the active
    // tab's folder path, or the History/Favorites view while shown).
    void UpdateWindowTitle();
    // Turns the preview feature on/off (the command bar toggle; Esc while
    // the preview is shown turns it off the same way).
    void SetPreviewEnabled(bool enabled);
    // Shows the detail pane only while the preview is enabled AND a single
    // previewable file or a folder is selected; otherwise the folder display
    // gets the whole width. Adds / removes the split pane accordingly, and
    // swaps the pane's content between the media viewer (a file) and the
    // folder preview filer (a folder — its content is shown, not a blank
    // pane). The pane takes its width from the folder display only — the
    // tree pane (and the splitter the user dragged) stays where it is — and
    // the selected file is kept scrolled into view when the pane narrows the
    // folder display.
    void UpdatePreviewPane();
    // The selected file is one iCloud (or another provider) keeps elsewhere
    // and has not put on the device (FolderAccess::NeedsDownload): fetches it
    // for the preview pane, once however often the pane is brought up to
    // date meanwhile, and brings the pane up to date again when it is here -
    // or could not come - if it is still the file selected.
    void FetchCloudPreview(const std::string& path);
    // True while the selection change being handled came from a click, a
    // marquee drag or Ctrl+A with Ctrl held - a multiple selection being
    // gathered, which leaves the detail pane as it is.
    static bool SelectionChangedWithCtrl();
    // The pane shows a file that zooms: a picture, a drawing, a PDF or
    // another document shown as pages, an e-book. What Ctrl++ / Ctrl+- /
    // Ctrl+0 act on (the "ufl-preview-zoom" filter).
    bool PreviewZooms() const;
    // The keyboard focus is in the preview - it was clicked into - so its own
    // zoom keys (+ / - / 0 / 1) are its to take, not the type-ahead's.
    bool PreviewHasKeyboard() const;
    // Opens `path` in the media viewer for the preview pane and remembers the
    // file as it was when opened (size and modification time, stamped before
    // the viewer reads it) for ReloadChangedPreview. `asCopy`: a remote file's
    // local copy, shown on its own rather than browsed in its folder.
    // The pane shows a loading ring and the file's name at once, and reads the
    // file after that frame (OpenFileWhenShown): the previous file does not
    // linger, and the window answers again before a large file is decoded.
    void OpenPreviewFile(const std::string& path, bool asCopy);
    // The file the pane is showing - or, while it is loading, the one on its
    // way. What the pane is compared with, so a refresh during the load does
    // not start it over.
    std::string PreviewPanePath() const;
    // The previewed file changed on disk since the pane opened it - a rescan
    // found it with another size or modification time, which is how a picture
    // saved over in an editor shows up: reopen it, so the pane shows what the
    // file holds now rather than what it held when it was selected. Two rules
    // keep a file that goes on changing from churning the pane:
    //   - it is reopened at most once every kPreviewReloadIntervalMs. A log
    //     being written or a download in progress changes many times a
    //     second; the pane catches up every couple of seconds, and a timer
    //     applies the last change, so the final content is always shown;
    //   - a video or sound is reopened only once its file has stopped
    //     changing for kPreviewReloadIntervalMs and it is not playing
    //     (UltraCanvasMediaViewer::IsPlayingMedia): reopening starts it from
    //     the beginning, so a video still downloading is not restarted while
    //     it grows, and one being watched is left alone until it is paused
    //     or ends.
    // A file that cannot be examined any more (deleted, moved) is left to the
    // rescan's own selection handling rather than reopened into an error.
    void ReloadChangedPreview();
    void ArmPreviewReloadTimer(unsigned int delayMs);
    void CancelPreviewReloadTimer();
    // Puts a finished copy / move / delete on the status line for
    // kTransferNoteMs (onTransferFinished / onDeleteFinished of every
    // folder display).
    void WireTransferNotice(UltraCanvasFilerWidget* target);
    // A copy / move / delete / pack / unpack sent to the background from its
    // progress window: its progress on the status bar (gauge and words) and
    // the Show button that brings the window back.
    void ShowBackgroundProgress(UltraCanvasFilerWidget* source,
                                const FilerBackgroundProgress& progress);
    std::string DescribeBackgroundOperation() const;
    void ShowTransferNote(const std::string& message);
    // What the status line says after Copy / Cut: "\"Report.pdf\" copied to
    // the clipboard", "12 items cut - paste them where they should go".
    static std::string ClipboardNote(const std::vector<FilerEntry>& entries, bool cut);
    void ClearTransferNote();
    // Whether a file on a remote drive is previewed: pictures, vector
    // drawings and 3D models only, because showing one means downloading
    // it first. A video or a document there is opened, not previewed.
    static bool IsRemotePreviewKind(const std::string& path);
    // The single selected entry of PreviewSourceFiler(), or nullptr while
    // the selection is empty or holds several entries. The pointer is into
    // the filer's entry vector — use it immediately, don't keep it.
    const FilerEntry* SingleSelectedEntry() const;
    // A single click on a folder shows its content in the detail pane, but a
    // double-click on it OPENS the folder — so the folder preview first
    // waits out the double-click interval: the click arms this timer, and
    // only its firing (with the folder still the single selection) scans
    // the folder into the pane. Opening the folder — or any selection
    // change — in the meantime cancels it, so a double-click never flashes
    // the preview. A shown media/file preview is untouched while the timer
    // runs.
    void ArmFolderPreviewTimer(const std::string& folderPath);
    void CancelFolderPreviewTimer();
    // The folder preview and the round button floating over the pane's left
    // edge go into the detail pane, and come out of it, together: the button
    // moves the previewed folder into the folder display, so it means nothing
    // while the pane holds a file.
    void AttachFolderPreview();
    void DetachFolderPreview();
    // That button's action: the folder display is pointed at whatever the
    // detail pane currently shows, and the pane - having nothing left to
    // preview - folds away.
    void PromoteFolderPreview();
    // A folder opened in the folder preview (double-click or Enter on it
    // there) takes the whole window one level down: the folder display
    // moves to the folder the pane was showing - so the path bar, Back /
    // Forward and the folder tree follow, as for any navigation, the tree
    // bringing its row into view - with the opened folder selected in it,
    // and the pane moves on to the opened folder. The display and the pane therefore always stand one level
    // apart, the pane showing what is selected beside it, and every further
    // folder opened in the pane repeats the step. True when the step was
    // taken here; false leaves the entry to the pane, which then enters it
    // in place - an archive, which the display does not preview as a
    // folder, is browsed that way.
    bool OpenFolderFromPreview(const FilerEntry& entry);
    // The second half of that step where the display could not select the
    // opened folder at once - a drive's folder whose listing arrives later:
    // run when the active display has listed a folder, it selects the
    // folder waited for (which brings the pane up on it), or lets the wait
    // go when the display has moved elsewhere or something was selected
    // meanwhile.
    void FinishPendingPreviewStep();
    // Selects `file` in the active display, which shows its folder. A listing
    // still on its way (a drive's) selects it when it is in: the file waits in
    // pendingShownFile until FinishPendingShownFile, run as the active display
    // has listed a folder. A display that has moved on lets it go.
    void ShowFileSelected(const std::string& file);
    void FinishPendingShownFile();
    // Mirrors the preview toggle into every tab's filer: while the preview is
    // on, deleting the previewed file hands the selection to the neighbouring
    // entry, so the pane shows that file instead of folding away.
    void ApplyPreviewSelectionPolicy();

    // ===== EXTRAS (context menu: Print / Share / Attributes / Access) =====
    // Prints the printable files among `targets` - text, pictures, drawings,
    // PDFs, documents, decks - each through the OS print dialog.
    void HandlePrint(const std::vector<FilerEntry>& targets);
    // The password-protected PDFs Print met, one after another once the rest
    // are sent: each asks for its password, then prints its unlocked pages
    // (PrintFileAskingForPassword). A cancelled dialog leaves the rest.
    void PrintProtectedFiles(std::vector<FilerEntry> queue);
    // Hands the files among `targets` to the platform's e-mail composer as
    // attachments (UltraFilerShare).
    void HandleShare(const std::vector<FilerEntry>& targets);
    // Opens the Attributes window for `targets` (UltraFilerPropertiesDialogs).
    void HandleAttributes(const std::vector<FilerEntry>& targets);
    // Opens the Access (permissions) window for `targets`; applying refreshes
    // the visible listing so the attribute column follows.
    void HandleAccess(const std::vector<FilerEntry>& targets);
    // Re-reads whatever listing is on screen: the History / Favorites lists
    // while one of those views is shown, else the active tab's folder.
    void RefreshVisibleListing();
    // Extras > Open prompt: starts the OS command line program in the folder
    // of the active tab. Which application that is comes from the settings
    // (Extras > Open prompt); an empty setting uses the platform default.
    void OpenSystemPrompt();

    // ===== OPEN LOCATION (Extras > Open location) =====
    // The submenu: the UltraCanvas folders (crash dumps, settings, cache),
    // the system's (application data, temporary files, logs, startup, ...)
    // from FilerOsLocations - a folder that does not exist is listed
    // disabled - then "Enter location…" and the locations typed there
    // before, with "Clear recent locations". Each entry's tooltip is the
    // path it opens (a recent one's: what its variables expand to).
    std::vector<MenuItemData> BuildOpenLocationItems();
    // Shows `path` in a new tab, leaving the active one where it is: a folder
    // is opened, a file is shown selected in its folder (ShowFileSelected).
    void OpenLocation(const std::string& path);
    // Enter location… (also Ctrl+L): asks for a location, pre-filled with
    // the last one typed, and opens it (OpenTypedLocation).
    void PromptForLocation();
    // A location as typed: %VAR% / $VAR / ~ expanded, a relative one taken
    // from the active tab's folder. Opens it in a new tab - a remote drive's
    // address too - and remembers it in the recent list; a location that does
    // not exist is reported with what it expanded to, and is not remembered.
    void OpenTypedLocation(const std::string& typed);

    // ===== SETTINGS =====
    // Pushes the persisted settings into the widgets they configure (the
    // preview's transparent-image backdrop). Called at startup and by the
    // settings dialog after every change.
    void ApplySettings();
    // Display > Display mode: the application's theme policy - FollowHost,
    // Light or Dark - set when it is not that already; the theme change
    // that follows re-styles the window (ApplyLook).
    void ApplyDisplayMode();
    // Every file display of the window - the tabs, the folder preview and the
    // History / Favorites lists - so a setting that governs all of them is
    // applied in one pass.
    std::vector<UltraCanvasFilerWidget*> AllFilers() const;
    // Display > Thumbnails / Detail view: the switches of `source` (the file
    // display whose menu was used) become the persisted setting and are
    // mirrored into every other file display. Guarded against the echo of its
    // own writes - each SetThumbnailKinds() fires the change hook again.
    void AdoptDisplayFormats(UltraCanvasFilerWidget* source);
    // Whether the detail pane can show this entry: the Display > Detail view
    // switches allow it AND the media viewer has a view for the file.
    bool CanShowInDetailView(const FilerEntry& entry) const;
    // Whether this system has an application registered for the file. Used to
    // decide who opens a font on double-click: an installed font viewer wins,
    // Explorer-style, and only a file nothing claims falls to our own window.
    static bool HasRegisteredApplication(const std::string& path);
    // Opens a file full size in its own window (UltraCanvasMediaViewerWindow),
    // over this one. The window is reused, so a second double-click replaces
    // what is in it rather than opening another.
    void OpenInMediaWindow(const std::string& path);
    // Settings > Handling > Opening files: a picture, an audio file or a
    // video on the disk is opened by starting UltraViewer with it (a running
    // UltraViewer shows it in place of what it showed). False - and nothing
    // started - when the setting is off, the entry is anything else (a
    // folder, a shortcut, an entry inside an archive or on a remote drive),
    // or UltraViewer cannot be found or started; the caller then opens the
    // file the way it would have. False as well for a drawing program's own
    // document (a .xar, a .cdr, a CAD drawing, a layered image) when "Start
    // the registered program" is chosen and this system has one for it: that
    // program is the file's, and the caller starts it
    // (UltraFilerOpenRules.h).
    bool OpenInUltraViewer(const FilerEntry& entry);
    // The folder displays' openMenuProvider: BuildEditorMenuItems and what
    // the registered extensions add (UltraFilerExtension.h).
    std::vector<MenuItemData> BuildOpenMenuItems(const std::vector<FilerEntry>& targets);
    // "Edit in UltraPaint" when every target is a picture on the disk, "Edit
    // in ArtCreator" when every one is a drawing a vector reader takes - each
    // only where that editor can be started.
    std::vector<MenuItemData> BuildEditorMenuItems(const std::vector<FilerEntry>& targets);
    // The tail the file display hangs under Display > Thumbnails and
    // Display > Detail view: "File formats...", which opens the matching
    // settings page.
    std::vector<MenuItemData> BuildFormatListMenuItems(FilerPreviewTarget target);
    // Installs the display-format callbacks (menu tail + change hook) on a
    // freshly created file display.
    void WireDisplayFormatCallbacks(UltraCanvasFilerWidget* target);
    // The Display settings every file display carries alike: the thumbnail /
    // detail-view switches and the File extensions ones. Applied by
    // ApplySettings to all of them, and to a display created later (a new tab,
    // the History and Favorites lists) so it opens configured rather than
    // waiting for the next settings change.
    void ApplyDisplaySettingsTo(UltraCanvasFilerWidget* target);
    // Handling > File operations: the standing answers to the questions a
    // copy, move or delete asks, pushed into one display.
    void ApplyFileOperationSettings(UltraCanvasFilerWidget& target);
    // Opens the settings window (the navigation row's gear button and the
    // filer context menus' Settings item), which also hosts the Clear
    // History / Clear Favorites actions. `page` points it straight at one
    // settings page - the Display menu's "File formats..." entries do.
    void OpenSettingsDialog(UltraFilerSettingsDialog::Page page =
                                    UltraFilerSettingsDialog::Page::Default);

    // ===== WIDGETS =====
    std::shared_ptr<UltraCanvasWindow>          window;
    std::shared_ptr<UltraCanvasTreeView>        folderTree;
    // The folder tab strip: the window's topmost bar. Its pages are detached
    // into `tabContentHost` (in the split's folder pane), so the tabs sit above
    // the toolbars while the folder they select is displayed below them.
    std::shared_ptr<UltraCanvasTabbedContainer> tabbedContainer;
    std::shared_ptr<UltraCanvasContainer>       tabContentHost;  // shows the active tab's page
    std::shared_ptr<UltraCanvasFilerWidget>     filer;   // active tab's filer
    std::shared_ptr<UltraCanvasMediaViewer>     preview;
    // The full-size viewer window a double-click opens (see OpenInMediaWindow).
    // Held so it can be reused and closed with the window.
    UltraCanvasMediaViewerWindow                mediaWindow;
    // Folder preview: shows the content of a selected folder in the detail
    // pane, the way `preview` shows a selected file. The two share the pane;
    // UpdatePreviewPane swaps whichever the selection calls for into it.
    std::shared_ptr<UltraCanvasFilerWidget>     folderPreview;
    // Floats over the middle of the detail pane's left edge while the pane
    // shows a folder: it moves that folder into the folder display.
    std::shared_ptr<UltraCanvasButton>          folderPreviewPromoteButton;
    std::shared_ptr<UltraCanvasSplitPane>       split;
    // The split's panes: the tree's (null while the split view is on - the
    // tree is docked into a display's pane then, or parked hidden), the
    // folder pane holding the tab content host, and the split view's
    // right-hand pane (null while the split view is off).
    std::shared_ptr<UltraCanvasContainer>       treePane;
    std::shared_ptr<UltraCanvasContainer>       filerPane;
    std::shared_ptr<UltraCanvasContainer>       rightPane;
    // What the split view puts into the folder pane and the right-hand pane:
    // a header row (tree button + breadcrumb) over a body row that holds the
    // docked tree, when docked, beside the display. The left header is a
    // child of the folder pane from the start and hidden while the split
    // view is off; the right-hand box moves into the right pane when that
    // pane exists.
    std::shared_ptr<UltraCanvasContainer>       leftPaneHeader;
    std::shared_ptr<UltraCanvasContainer>       leftPaneBody;   // tree | tab content host + Computer page
    std::shared_ptr<UltraCanvasContainer>       rightPaneBox;   // header + body
    std::shared_ptr<UltraCanvasContainer>       rightPaneHeader;
    std::shared_ptr<UltraCanvasContainer>       rightPaneBody;  // tree | second display
    // Under the right-hand header: the body above in a split of its own,
    // which the preview pane joins while it is up in the split view - so the
    // preview sits under that pane's path bar, beside its display, instead of
    // beside the header as a pane of the window's split.
    std::shared_ptr<UltraCanvasSplitPane>       rightSplit;
    std::shared_ptr<UltraCanvasContainer>       rightDisplayPane;  // rightSplit's first pane
    // Takes the navigation row's path bar's room while the split view hides
    // it (each pane has a path bar of its own), so the gear stays at the end.
    std::shared_ptr<UltraCanvasContainer>       navPathSpacer;
    std::shared_ptr<UltraCanvasButton>          leftTreeButton;
    std::shared_ptr<UltraCanvasButton>          rightTreeButton;
    std::shared_ptr<UltraCanvasBreadcrumb>      leftPaneBreadcrumb;
    std::shared_ptr<UltraCanvasBreadcrumb>      rightPaneBreadcrumb;
    std::shared_ptr<UltraCanvasButton>          splitViewButton;  // the split-screen toggle
    std::shared_ptr<UltraCanvasContainer>       contentBox;    // holds the split OR the History view
    std::shared_ptr<UltraCanvasContainer>       historyPane;   // History view root
    // In it: the pages, which the preview pane joins while a file of theirs
    // is selected - the History view stands in for the split that holds the
    // pane otherwise. The same for the Favorites view below.
    std::shared_ptr<UltraCanvasSplitPane>       historySplit;
    std::shared_ptr<UltraCanvasTabbedContainer> historyTabs;   // Files / Folders / Apps
    std::shared_ptr<UltraCanvasFilerWidget>     historyFilers[HistoryTabCount];
    std::shared_ptr<UltraCanvasContainer>       favoritesPane; // Favorites view root
    std::shared_ptr<UltraCanvasSplitPane>       favoritesSplit;
    std::shared_ptr<UltraCanvasTabbedContainer> favoritesTabs; // Files / Folders / Apps
    std::shared_ptr<UltraCanvasFilerWidget>     favoritesFilers[HistoryTabCount];
    // The Computer page (see BuildComputerPage): its root in the folder pane,
    // the folder tiles, the row of drive cards and what each card is made of.
    struct ComputerDriveCard {
        std::string path;                                    // mount point
        std::shared_ptr<UltraCanvasPieChartElement> pie;     // used / free
        std::shared_ptr<UltraCanvasLabel> usageLabel;        // "62% used"
        std::shared_ptr<UltraCanvasLabel> spaceLabel;        // "232.9 GB free of 476.2 GB"
        // A RAM disc with no size of its own (the Windows fallback, a folder
        // on the system drive): no volume is read for it - that would be the
        // system drive's - and the card says so instead.
        bool noOwnSize = false;
        // An FTP server or a cloud account: UltraCloud says nothing of how
        // full one is, so the card shows its symbol from the start.
        bool neverSized = false;
        // The picture in the ring's place when no size is known: a memory
        // chip for a RAM disc, the server, the cloud, the phone.
        std::shared_ptr<UltraCanvasImageElement> symbol;
    };
    std::shared_ptr<UltraCanvasContainer>       computerPane;
    std::shared_ptr<UltraCanvasFilerWidget>     computerFolders;  // Home + cloud folders
    std::shared_ptr<UltraCanvasLabel>           computerFoldersHeading;
    std::shared_ptr<UltraCanvasLabel>           computerDrivesHeading;
    std::shared_ptr<UltraCanvasContainer>       computerDriveRow;
    ComputerSection computerSection = ComputerSection::All;
    // The Remote Drives and RAM Discs sections under it: a heading and a row
    // of cards each, hidden while the section has no card.
    std::shared_ptr<UltraCanvasLabel>           computerRemoteHeading;
    std::shared_ptr<UltraCanvasContainer>       computerRemoteRow;
    std::shared_ptr<UltraCanvasLabel>           computerRamHeading;
    std::shared_ptr<UltraCanvasContainer>       computerRamRow;
    std::vector<ComputerDriveCard>              computerDriveCards;
    std::shared_ptr<UltraCanvasMenu>            treeContextMenu; // folder tree right-click
    std::shared_ptr<UltraCanvasMenu>            computerCardMenu; // a drive card's right-click
    std::shared_ptr<UltraCanvasButton>          addDriveButton;  // "+ Drive" in the navigation row
    std::shared_ptr<UltraCanvasMenu>            addDriveMenu;    // its FTP / Cloud choice
    std::shared_ptr<UltraCanvasButton>          newButton;       // "New folder ▾" split button
    std::shared_ptr<UltraCanvasMenu>            newEntryMenu;    // its arrow's dropdown menu
    std::shared_ptr<UltraCanvasContainer>       previewPane;   // split pane hosting the preview
    std::shared_ptr<UltraCanvasBreadcrumb>      breadcrumb;
    std::shared_ptr<UltraCanvasContainer>       searchBox;    // field + in-field button
    std::shared_ptr<UltraCanvasTextInput>       searchInput;
    std::shared_ptr<UltraCanvasButton>          scanButton;   // "Scan sub folder" / "Stop"
    std::shared_ptr<UltraCanvasContainer>       commandBarRow;   // the bar itself: its hairline, its width
    std::shared_ptr<UltraCanvasContainer>       commandBarStretch;   // the empty room before its right end
    // What stands before a dropdown of the command bar and says what it
    // sets: a word, or in a narrow window the icon in its place
    // (FitCommandBar) - never both.
    struct ToolCaption {
        std::shared_ptr<UltraCanvasLabel>        label;
        std::shared_ptr<UltraCanvasImageElement> icon;
    };
    ToolCaption viewCaption, sortCaption, videoCaption;
    // The width each of the bar's fixed controls had when it was last on it.
    std::unordered_map<const UltraCanvasUIElement*, float> commandBarWidths;
    bool commandBarFitPosted = false;
    bool statusNoteIsError = false;          // the status note is painted in the danger colour
    int themeHandler = 0;                    // UltraCanvasTheme change handler: ApplyLook
    // The status strip: the line of text, and the bar that appears beside it
    // while a transfer to a drive is running.
    std::shared_ptr<UltraCanvasContainer>       statusRow;
    // The status row: the shown display's info line on the left, its
    // "1 of 404 selected" beside it, and statusLabel - what is happening,
    // and every message - on the right.
    std::shared_ptr<UltraCanvasLabel>           statusInfoLabel;
    std::shared_ptr<UltraCanvasLabel>           statusSelectionLabel;
    std::shared_ptr<UltraCanvasLabel>           statusLabel;
    // The transfer bar: an UltraCanvasGaugeDiagramElement in LinearBar mode,
    // which is the framework's progress bar. Short enough that the gauge
    // drops its caption and value line and is simply the bar.
    std::shared_ptr<UltraCanvasGaugeDiagramElement> statusProgress;
    // The operation running in the background (ShowBackgroundProgress), the
    // widget it runs in, and the button beside the bar that opens its window.
    FilerBackgroundProgress backgroundOp;
    UltraCanvasFilerWidget* backgroundOpSource = nullptr;
    std::shared_ptr<UltraCanvasButton> statusShowButton;
    std::chrono::steady_clock::time_point backgroundNoteAt{};
    // The log window while it is open; it owns itself (deleteOnClose).
    std::weak_ptr<UltraFilerConnectionLogWindow> connectionLogWindow;
    TimerId connectionLogRefreshTimer = InvalidTimerId;
    // The drive's folder the user expanded in the tree while its subfolders
    // are being fetched: its wait is said on the status bar (TreeFetchStatus),
    // kept current by the timer until the row stops loading.
    std::string treeFetchPath;
    TimerId treeFetchTimer = InvalidTimerId;
    void WatchTreeFetch(const std::string& path);
    void StopTreeFetchTimer();
    // What that fetch waits for, as the status bar says it; empty when there
    // is none, or when it is the folder the display shows (whose own wait is
    // said already).
    std::string TreeFetchStatus() const;
    // How many failed connections the log window has shown: the button
    // counts the ones beyond this.
    std::size_t connectionLogSeenErrors = 0;
    // The answer to AllowCloseDuringTransfers' question: "Quit anyway" lets
    // the close it repeats go through. While the question is open, a second
    // close does not ask it again.
    bool quitConfirmed = false;
    bool quitQuestionOpen = false;
    // Uploads waiting for their folder's listing, so that the names taken
    // there are known before anything is replaced (UploadToRemoteFolder).
    // Taken up again by onListingArrived for that folder.
    struct UploadsAwaitingListing {
        std::string folder;
        std::vector<std::string> files;
    };
    std::vector<UploadsAwaitingListing> uploadsAwaitingListing;
    // Which local file each upload came from, kept between runs: the drives'
    // thumbnails (UltraFilerRemoteThumbnails.h). And the preview copies'
    // folder, looked up once.
    RemoteThumbnailSources remoteThumbnails;
    std::string remotePreviewDirectory;
    // The failed transfers waiting to be asked about, the one being asked
    // about first; and Skip all, which holds until the next drop or paste.
    std::deque<RemoteFailedTransfer> transferFailures;
    bool askingAboutTransferFailure = false;
    bool skipTransferFailures = false;
    // The upload each folder display scrolled to last (onUploadLanded), so
    // it follows the next one only while that one is still on screen.
    // Cleared when a new batch of uploads starts.
    std::map<const UltraCanvasFilerWidget*, std::string> uploadsFollowed;
    // What the drives last said they were doing. Idle most of the time; the
    // status line and the bar are drawn from it.
    RemoteActivity remoteActivity;
    // What a drop could not transfer - onto a drive or off one - held on the
    // status line until the next drop or the next folder: the activity line
    // owns the strip while the files that did go are going, so this would
    // otherwise show for a fraction of a second and vanish.
    std::string remoteDropNote;
    // Why the selected file on a drive has no preview (too large to fetch,
    // or the download failed). Shown on the status line after the drop note
    // and cleared as soon as the selection moves.
    std::string remotePreviewNote;
    // The file on a drive whose failure was put in a dialog last
    // (ShowRemoteFileError). The preview pane is brought up to date again
    // for the same selection - a status change, a copy arriving - and asking
    // again each time would make the dialog impossible to get rid of. Cleared
    // once the selection moves off it, so choosing the file again asks again.
    std::string remoteFileAlertPath;
    // Files iCloud has not put on the device, being downloaded for the
    // preview pane (FetchCloudPreview).
    std::set<std::string> cloudPreviewFetching;
    // The last of them that could not come, and why: said on the status line
    // while it stays selected, rather than asked for again at every update of
    // the pane. Cleared once the selection moves off it, so choosing the file
    // again tries again.
    std::string cloudPreviewFailedPath;
    std::string cloudPreviewFailure;
    // The last of them that came while still selected: readable now, even
    // where the provider goes on calling it out of date (an older copy is on
    // the device and the newest could not be had), which would otherwise
    // fetch it again at every update of the pane. Cleared, as the failure
    // is, once the selection moves off it.
    std::string cloudPreviewArrivedPath;
    // Files being fetched to be opened (OpenRemoteFile), by the local folder
    // each lands in - the folder onOperationFinished names when it is in.
    struct RemoteOpenWaiting {
        std::string remoteFile;
        std::string localFile;
    };
    std::map<std::string, RemoteOpenWaiting> remoteOpensWaiting;
    // Old copies are swept once per run, before the first is fetched.
    bool remoteOpenCopiesSwept = false;
    // What the last copy, move or delete did - "3 files copied to \"alt\"",
    // "\"report.pdf\" moved to the Trash" - said on
    // the status line for kTransferNoteMs after it ends, so a drop or a paste
    // whose window never came up still gets its confirmation.
    std::string transferNote;
    TimerId transferNoteTimer = InvalidTimerId;
    static constexpr unsigned kTransferNoteMs = 6000;
    std::shared_ptr<UltraCanvasButton>          backButton;
    std::shared_ptr<UltraCanvasButton>          forwardButton;
    std::shared_ptr<UltraCanvasButton>          upButton;
    std::shared_ptr<UltraCanvasButton>          previewButton;
    std::shared_ptr<UltraCanvasButton>          sortOrderButton;  // ascending / descending
    std::shared_ptr<UltraCanvasButton>          historyButton;
    std::shared_ptr<UltraCanvasButton>          favoritesButton;
    std::shared_ptr<UltraCanvasDropdown>        sortDropdown;
    std::shared_ptr<UltraCanvasDropdown>        viewDropdown;
    std::shared_ptr<UltraCanvasDropdown>        videoModeDropdown;

    // ===== STATE =====
    std::vector<std::unique_ptr<FilerTabState>> tabStates;  // mirrors tab order
    // Closed tabs whose folder display is still stopping its workers. A
    // display is destroyed on the UI thread, and its destructor waits for
    // every worker - one busy with a slow file (a video grab, a folder walk
    // on a sleeping disk) would freeze the window as the tab closes. So a
    // closed tab's display is told to stop (RequestBackgroundStop), kept
    // here, and destroyed by ReapRetiredDisplays once its workers are gone.
    std::vector<std::unique_ptr<FilerTabState>> retiredDisplays;
    TimerId retiredReapTimer = InvalidTimerId;
    void RetireDisplay(std::unique_ptr<FilerTabState> state);
    void ReapRetiredDisplays();
    int tabCounter = 0;                    // unique widget ids for new tabs
    // The split view's right-hand display: a folder display like a tab's,
    // with its own Back / Forward history, that is in no tab. Created with
    // the window, and again each time the split view comes back on: turning
    // it off retires the display like a closed tab (RetireDisplay), so its
    // workers do not run on behind a hidden pane and the window never waits
    // for them. Null while the split view is off after that.
    std::unique_ptr<FilerTabState> secondPane;
    // Its Back / Forward history while it is retired, given to the next one,
    // which opens on the folder it showed (settings.splitSecondFolder).
    std::vector<std::string> splitHistory;
    size_t splitHistoryIndex = 0;
    void CreateSecondPane();
    bool splitViewShown = false;           // two displays side by side
    SplitSide activeSplitSide = SplitSide::Left;   // the pane the toolbars act on
    bool treeDockShown = false;            // the tree is docked in a pane
    SplitSide treeDockSide = SplitSide::Left;      // ... in this one
    // The tree pane's width while it is out of the split, so it comes back
    // as wide as the user had it. Starts at the start-up width, and follows
    // Display > Treeview's width (ApplyTreeWidth).
    int treePaneWidth = UltraFilerSettings::kDefaultTreeWidth;
    // A ScheduleTreeFit is waiting for its turn of the event loop.
    bool treeFitPosted = false;
    // The width the tree last asked for, before the window's room was taken
    // into account: fitted or fixed, within the tree's limits. 0 until it
    // has asked (a fitted tree before its first measurement). FitTreeToRoom
    // places it again when the window is resized.
    int  treeWantedWidth = 0;
    // A FitTreeToRoom is waiting for its turn of the event loop: the split
    // reports its new width from the middle of a layout pass, and an
    // interactive resize reports many.
    bool treeRoomFitPosted = false;
    // The Display > Treeview width last applied, so ApplySettings re-applies
    // it only when it moved - an unrelated setting must not undo a divider
    // the user dragged. 0 never matches: the first call always applies.
    bool treeWidthAutoApplied  = false;
    int  treeFixedWidthApplied = 0;

    // Tree nodes whose real children have been scanned (EnsureTreeChildren runs
    // once per node); keyed by node id, which is the folder path.
    std::set<std::string> treeChildrenLoaded;
    // Node ids (folder paths) of the drive entries, in the order they were
    // added; ApplyTreeColors repaints exactly these rows.
    std::vector<std::string> treeDriveNodeIds;
    // Background "has subfolders?" probe (see QueueSubfolderProbe).
    std::deque<std::string> probeQueue;
    std::mutex probeMutex;
    std::condition_variable probeCond;
    std::thread probeWorker;
    bool probeShutdown = false;
    // "Which cloud folders exist?" lookup (QueueCloudStorageDiscovery). Re-run
    // when a volume appears - a Google Drive mounted as a virtual drive letter
    // arrives with it - so the flag, not the thread's joinability, is what
    // keeps two lookups from running at once.
    std::thread cloudWorker;
    std::atomic<bool> cloudWorkerBusy{false};
    // The configured remote drives and their listing cache. Held by pointer
    // so the window's header does not force every including file to see it.
    std::unique_ptr<UltraFilerRemoteDrives> remoteDrives;
    // Node ids (the drives' root paths) of the "Remote Drives" rows, so the
    // section can be rebuilt without walking the whole tree.
    std::vector<std::string> treeRemoteDriveNodeIds;
    // The rows under Computer that are connected phones and cameras
    // (RefreshDeviceNodes): their remote root paths.
    std::vector<std::string> treeDeviceNodeIds;
    // Node ids (the mount paths) of the "RAM Discs" rows.
    std::vector<std::string> treeRamDiskNodeIds;
    // The folders picked from the Files app and remembered (iOS), in the
    // order they were added, and the "Files app" rows shown for them.
    std::vector<std::string> filesAppFolders;
    std::vector<std::string> treeFilesAppNodeIds;
    // The RAM discs as last listed (ApplyRamDiskList), for the Computer page.
    std::vector<UltraFilerRamDisks::RamDisc> knownRamDiscs;
    // The start-up probe (StartRamDiskProbe) and what it answered. Both
    // flags are written on the UI thread only, by the callback it posts.
    std::thread ramDiskProbeWorker;
    bool ramDiskProbed = false;
    bool ramDiskAvailable = false;
    // OpenRamDisc was asked for before the probe answered: done when it does.
    bool ramDiskOpenPending = false;
    // The worker reading what the New RAM disc dialog shows (AddRamDisk),
    // and whether its answer is still awaited - a second click meanwhile
    // does nothing rather than opening two dialogs.
    std::thread ramDiskFactsWorker;
    bool ramDiskDialogPending = false;
    // The worker listing the mounted volumes and RAM discs (RefreshDriveNodes),
    // its busy flag and the "ask again when done" flag, like the volume
    // sizes' worker below; and the volumes as last listed, which the Computer
    // page's drive cards are built from, so showing the page lists nothing.
    std::thread driveListWorker;
    std::atomic<bool> driveListBusy{false};
    std::atomic<bool> driveListPending{false};
    // The network jobs (QueueNetworkJob): UI thread only, but for the flag
    // the worker clears when it cannot post its answer back.
    std::thread networkWorker;
    std::atomic<bool> networkBusy{false};
    std::deque<std::string> networkQueue;
    // The computer whose shares go into the folder display once listed.
    std::string networkPendingOpen;
    std::vector<std::string> treeNetworkNodeIds;   // the computer rows
    std::vector<std::string> treeWslNodeIds;       // the distribution rows
    // RefreshDevices' worker, the same arrangement.
    std::thread deviceListWorker;
    std::atomic<bool> deviceListBusy{false};
    std::atomic<bool> deviceListPending{false};
    std::vector<MountedVolume> knownVolumes;
    // The drives that can be removed safely, as the same pass last read them
    // (UltraCanvasRemovableDrives::List is a system-service query, so it is
    // asked on the worker, never when a menu opens).
    std::vector<RemovableDrive> knownRemovableDrives;
    // SafelyRemoveDrive's worker: one removal at a time - the system writes
    // out what the drive still holds, which on a slow stick takes seconds.
    std::thread safeRemoveWorker;
    std::atomic<bool> safeRemoveBusy{false};
    // The removal under way, from the first step to the last answer.
    struct DriveRemoval {
        RemovableDrive drive;
        std::string name;                                   // as the card and the row call it
        std::shared_ptr<UltraCanvasFolderWatchHold> hold;   // this process's watches kept off it
        std::set<int64_t> askedToClose;                     // asked to quit once already
        DriveRemovalAnswer lastAnswer;                      // the dialog shown again after a "no"
    };
    std::unique_ptr<DriveRemoval> driveRemoval;
    // The last failure reported for a drive operation. Deleting five entries
    // queues five operations, and five identical "permission denied" dialogs
    // in a row tell the user nothing the first one did not - so a repeat of
    // the same message is swallowed. Cleared by any success.
    std::string lastRemoteOperationError;
    // The volume sizes the Computer page shows (QueueVolumeSpaceQuery):
    // the last answer per mount point, so a re-opened page shows the sizes
    // it already knows while the fresh ones are read; the worker reading
    // them, its busy flag and the "ask again when done" flag.
    std::map<std::string, VolumeSpace> volumeSpaces;
    std::thread spaceWorker;
    std::atomic<bool> spaceWorkerBusy{false};
    std::atomic<bool> spaceQueryPending{false};
    // Background sub-folder search (see RunSearch). `searchState` is null while
    // no scan runs; `searchGeneration` is bumped for every scan started or
    // stopped, so batches queued by an abandoned one are dropped on arrival.
    std::thread searchWorker;
    std::shared_ptr<SubfolderSearchState> searchState;
    uint64_t searchGeneration = 0;
    FilerTabState* searchTab = nullptr;    // tab the results belong to
    std::string searchQueryText;           // query of the running / last scan
    bool searchInContents = false;         // that scan reads file contents
    // What a Find text scan's status line names besides the text: " in
    // *.cpp; *.h", ", match case" ("" for a plain search of every file).
    std::string searchFindQualifier;
    FilerFindTextOptions lastFindText;     // Find text dialog's previous options
    // The open Extras > Export windows. Each owns the worker building its
    // text, so they are kept (and joined on destruction) here; closed ones
    // are let go when the next export opens.
    std::vector<std::shared_ptr<UltraFilerFolderExportWindow>> exportWindows;
    std::string searchStatus;              // what the status bar says about it
    bool searchResultsShown = false;       // first batch already on display
    bool scanButtonStops = false;          // the in-field button reads "Stop"
    ScanButtonForm scanButtonForm = ScanButtonForm::Words;   // what it shows now
    // Fits the button on the next turn of the event loop - the layout
    // pass that decides it must not also mutate it.
    TimerId scanFitTimer = InvalidTimerId;
    // Workers of cancelled scans, waiting to be joined (ReapSearchWorkers).
    struct RetiredSearch {
        std::thread thread;
        std::shared_ptr<SubfolderSearchState> state;
    };
    std::vector<RetiredSearch> retiredSearches;
    // Display > Home folder mode, mirrored for the probe worker: `settings`
    // belongs to the UI thread, the "has subfolders?" probe does not.
    std::atomic<bool> curatedHomeActive{false};
    // Display > Path bar as last applied: ApplySettings rebuilds the path
    // bars only when it moved.
    bool pathBarVolumeNamesApplied = true;
    // Display > Files > Show hidden files as it was last pushed to the folder
    // displays, so ApplySettings only pushes it when it actually changed and
    // a display revealed by hand stays revealed. Starts at the shipped
    // default, which is what a fresh display is created with.
    bool hiddenFilesApplied = false;
    // Extras > Cache > Compress thumbnails in memory, likewise: changing it
    // makes a display drop its thumbnails and decode them again, so it is
    // pushed only when it moved. Starts at the shipped default.
    bool compressedThumbnailsApplied = false;
    // Set by the monitor's thread, cleared by the UI thread that acts on it:
    // one tree pass per burst, however many notifications an insertion makes.
    std::atomic<bool> volumeRefreshPending{false};
    // Mounts and unmounts (see RefreshDriveNodes). Stopped first thing in the
    // destructor: its callback captures the window, and Stop() joins, so
    // nothing can report into a window that is going away. Declared after the
    // flag its callback touches, so even the implicit Stop() in its own
    // destructor runs while that flag is still alive.
    UltraCanvasVolumeMonitor volumeMonitor;
    // Phones and cameras plugged in and pulled out (StartDeviceMonitor).
    UltraCanvasPortableDeviceMonitor deviceMonitor;
    // Cleared on destruction so results still in flight drop instead of
    // reaching a half-destroyed window.
    std::shared_ptr<std::atomic<bool>> probeAlive =
            std::make_shared<std::atomic<bool>>(true);

    bool syncingTree = false;              // tree selection driven by code
    bool syncingControls = false;          // dropdowns driven by filer callbacks
    // Set while the display-format switches are pushed into the file
    // displays, so their change hooks do not write the setting back.
    bool applyingDisplayFormats = false;
    bool previewEnabled = true;            // the command bar toggle state
    bool previewShown = false;             // preview pane currently in the split
    bool previewShowsFolder = false;       // pane holds folderPreview, not preview
    int  previewPaneWidth = 0;             // last shown width (px), restored on reopen
    // Folder-preview double-click guard (see ArmFolderPreviewTimer): the
    // folder waiting out the delay, and the folder whose delay has elapsed —
    // UpdatePreviewPane shows a folder only once it is the "ready" one.
    TimerId folderPreviewDelayTimer = InvalidTimerId;
    std::string pendingFolderPreviewPath;
    std::string folderPreviewReadyPath;
    // OpenFolderFromPreview at work: the folder display is being moved and
    // its selection set, and UpdatePreviewPane stands back until both are
    // done - it would fold the pane away on the selection the navigation
    // clears and bring it back a moment later, under the very double-click
    // being handled inside it.
    bool previewStepInProgress = false;
    // The step's second half still owed (FinishPendingPreviewStep): the
    // folder the display was moved to, and the folder to select in it once
    // it is listed. Both empty when nothing is waited for.
    std::string pendingPreviewStepParent;
    std::string pendingPreviewStepFolder;
    std::string pendingShownFile;   // ShowFileSelected's, until its folder is listed
    // The file the preview pane last opened in the media viewer, as it was
    // then (its size and modification time, UltraCanvasFileStamp.h), and
    // when; the timer applies a change the throttle or a playing video held
    // back (see ReloadChangedPreview).
    std::string previewOpenedPath;
    bool previewOpenedAsCopy = false;
    FileStamp previewOpenedStamp;
    std::chrono::steady_clock::time_point previewOpenedAt{};
    // A video or sound waits for its file to settle: the version last seen,
    // and since when it has been that version.
    FileStamp previewChangeStamp;
    std::chrono::steady_clock::time_point previewChangeSeenAt{};
    TimerId previewReloadTimer = InvalidTimerId;
    bool historyShown = false;             // History view replaces the split
    bool favoritesShown = false;           // Favorites view replaces the split
    bool computerShown = false;            // Computer page replaces the tab content
    UltraFilerSettings settings;           // persisted application settings
    UltraFilerHistory  history;            // recently used files / folders / apps
    // ReadHistory: a reading is under way; one was asked for during it, and
    // why; when the last one started. UI thread only - the worker's answer
    // is posted there.
    bool historyReadBusy = false;
    bool historyReadPending = false;
    HistoryReason historyReadPendingReason = HistoryReason::WindowActivated;
    std::chrono::steady_clock::time_point historyReadAt{};
    // False until the first reading is in: the pages say "Loading".
    bool historyReadOnce = false;
    // The system's list as the last reading found it, before anything was
    // looked up: the same again means there is nothing new to read.
    std::shared_ptr<const std::vector<SystemRecentFile>> systemRecentsSeen;
    // The entries the pages show, by path, as they were read.
    std::unordered_map<std::string, FilerEntry> historyEntries;
    // The volume each recorded entry was last seen on (CheckHistoryItems).
    FilerVolumesSeen historySeenOn;
    // What each page was last handed.
    std::vector<FilerEntry> historyEntriesShown[HistoryTabCount];
    bool previewUpdateQueued = false;      // QueuePreviewUpdate posted, not run yet
    // The file whose click brought the preview pane up, where that click was
    // and when: its second click finds the files moved (Initialize).
    std::string previewClickPath;
    Point2Di previewClickAt{};
    std::chrono::steady_clock::time_point previewClickTime{};
    UltraFilerFavorites favorites;         // pinned files / folders / apps + tree pins
    // What the last look at the disk said of a pin (ReadPins).
    struct KnownPin {
        FilerEntry entry;      // as it was read last; `unavailable` while its drive is away
        uint64_t seenOn = 0;   // LookUpPath
    };
    std::unordered_map<std::string, KnownPin> knownPins;
    // As with ReadHistory: under way, asked for meanwhile, done once.
    bool pinReadBusy = false;
    bool pinReadPending = false;
    bool pinsReadOnce = false;
    std::vector<FilerEntry> favoritesEntriesShown[HistoryTabCount];   // what each page was last handed
    UltraFilerFolderIcons folderIcons;     // user-set icons of individual folders
    UltraFilerFolderViews folderViews;     // per-folder view type + sort order
    // Set while a stored folder state is being pushed into a filer, so the
    // widget's own onViewTypeChanged / onSortChanged do not record it straight
    // back (and a folder never overwrites its own entry with what it just got).
    bool applyingFolderView = false;
};

} // namespace UltraCanvas

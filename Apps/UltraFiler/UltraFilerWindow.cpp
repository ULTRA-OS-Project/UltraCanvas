// Apps/UltraFiler/UltraFilerWindow.cpp
// UltraFiler main window: Windows Explorer style file manager built from the
// UltraCanvas folder tree (UltraCanvasTreeView), tabbed folder content
// (UltraCanvasTabbedContainer + UltraCanvasFilerWidget per tab), a search
// field with an in-field "Scan sub folder" button — the sub-folder scan it
// starts runs on a worker thread and feeds its matches into the display while
// it walks — and the detail pane: a selected media file shows in the media
// preview (UltraCanvasMediaViewer), a selected folder shows its content
// through the folder preview (a second UltraCanvasFilerWidget in
// small-thumbnail mode) — the two share the pane. The toolbar's
// clock button swaps that whole area for the History view — Files / Folders /
// Apps tabs listing the recently used paths (UltraFilerHistory) as small
// thumbnails; folders get there by being worked in (the filer's
// onFolderModified), not by being browsed. The heart button swaps the same
// area for the Favorites view — the same tabs, but listing what the user
// pinned (UltraFilerFavorites); the folder tree's "Pinned" section holds the
// tree pins, whose bookmark entries navigate on click, and the tree's context
// menu offers Copy / Delete / Paste on folders, a Pin submenu whose
// "To Treeview" / "To Favorites" flags show and toggle where the folder is
// pinned, and Unpin on pinned entries. The filer context menus' Extras
// submenu ends with an app-provided block (extrasMenuProvider): "Find
// text", an Export submenu - "Folder content" / "Folder tree content" / "Folder
// tree as CSV" open a text window with the folder written out as a listing,
// as a tree drawn with line characters or as a CSV table, and save it
// (UltraFilerFolderExport) - "Open prompt", the "Open location" submenu - the
// UltraCanvas folders (crash dumps, settings, cache) and the system's
// (application data, temporary files, logs, startup, ...), then "Enter
// location…" (Ctrl+L), which opens a typed path with its %VAR% / $VAR / ~
// expanded (UltraFilerLocations), each in a tab of its own - then "Set folder
// icon" / "Remove folder icon", then Pin / Unpin
// submenus whose "To Treeview" / "To Favorites" flags follow the current
// selection. Folder icons: the main user folders carry one of their own
// (media/icons), and any folder can be given a picture through "Set folder
// icon", which is converted to QOI and kept with the settings
// (UltraFilerFolderIcons); both are handed to the file displays through the
// filer widget's folderIconProvider and to the folder tree's rows.
// The gear button at the right end of the navigation row opens the settings
// window (UltraFilerSettingsDialog), which also clears the history / the
// favorites; persisted settings load at startup and configure the preview's
// transparent-image backdrop, the width of the page thumbnails in the
// preview's PDF page inventory and the folder tree's colours - the background
// of the drive rows and the highlight of the selected folder - and its width:
// fitted to the rows on show, 10 px wider than the longest, or fixed
// (ApplyTreeWidth). A backdrop colour picked from the strip under a
// transparent image in the preview is saved the same way. Esc closes the
// History or Favorites view, the Computer page, or an open media preview.
// The tree's "Computer" entry - and Up from a drive root, and the
// breadcrumb's leading "Computer" node - opens the Computer page in the folder
// pane, in place of the active tab's folder display: the Home and Cloud
// Storage folders as folder tiles (a file display listing exactly those), then
// one card per mounted volume with a pie chart of used against free space,
// the drive's name as the button that opens it, and the free / total sizes.
// The sizes are read on a worker thread (UltraFilerVolumeSpace.h), and the
// cards follow mounts and unmounts like the tree's drive rows.
// The folder tree follows what the user does to folders as well as what the
// machine does to volumes: every change reported through the filer widgets'
// onFolderModified re-syncs that folder's rows with the disk
// (RefreshTreeFolder), so a folder created, renamed, deleted or moved by a cut
// and paste is in the tree where it is on disk, without a restart.
// The navigation row's split-screen button (left of the clock) turns on the
// split view: the tree pane leaves the split and a second folder display
// joins it to the right of the active tab's, each under a header row of a
// folder-tree button and its own breadcrumb. The tree button docks the one
// folder tree down the left of that display; the display clicked last is
// the one the toolbars, the status bar and the preview act on. The right-hand
// display and the switch itself are remembered in the settings.
// A previewed file that changes on disk is reopened in the preview pane
// (ReloadChangedPreview): throttled, and never restarting a playing video.
// Version: 1.76.0 - an extension's own display type: OnFilerCreated, OnViewChosen, its types in the View list
// Version: 1.75.0 - the preview pane shows a file iCloud has not put on the device once the viewer
//                  has downloaded it, rather than the folder's first picture in its place; a film,
//                  a book or a larger file is left to be opened (iOS)
// Version: 1.74.1 - the folder tree's scrollbar is the theme's, as the file view's beside it
// Version: 1.74.0 - extensions are told of the built window and take part in Extras (UltraFilerExtension.h)
// Version: 1.73.0 - a file's context menu takes the registered extensions' entries (UltraFilerExtension.h), of
//                  which UltraFiler has none
// Version: 1.72.0 - the search field's text stays in sight: its "Scan sub folder" button becomes an
//                  icon as soon as its words and what was typed do not both fit (FitScanButton);
//                  in a language with longer words it covered the whole field
// Version: 1.71.3 - the tab strips' designs are the framework's (UltraCanvasTabDesign)
// Version: 1.71.2 - the home folder's name, the status bar with what a drive is doing, the History
//                  and Favorites tabs, the drive cards, the search's "no match" and the titles of
//                  the message boxes are in the user's language
// Version: 1.71.1 - Extras > Open location (its entries, the System heading, the hover of a folder
//                  that is not there) and the New folder, Drive and Preview buttons go through Tr;
//                  New folder is as wide as its text
// Version: 1.71.0 - Extras > Open location opens every location in a new tab; the active tab
//                  stays on its folder (OpenLocation)
// Version: 1.70.0 - what the History holds of a USB stick or network drive that is not connected
//                  is left out and back with the drive; opening the view forgot it for good
// Version: 1.69.0 - a favorite on a USB stick or network drive that is not connected stays,
//                  greyed out; it was forgotten. Pins are read behind the window (ReadPins)
// Version: 1.68.0 - Favorites: a selected file (or folder) shows in the preview pane, as in the
//                  History (WirePagePreview, MakePageSplit); Refresh and unpinning keep the
//                  scroll position and the selection
// Version: 1.67.0 - a file handed over (command line, a later start) is selected in its folder
// Version: 1.66.0 - right-click on a path bar (the window's, the split view's, a remote drive's):
//                  Open folder, Open in new tab, Copy path (PathBarFolderMenu)
// Version: 1.65.0 - History: a selected file (or folder) shows in the preview pane, as in the
//                  folder display; the three lists are read on a worker thread - at start-up,
//                  whenever the window comes to the front, and when the view opens - and shown
//                  from memory, where opening the view looked up every entry on the UI thread and
//                  only then began to read the system's list (ReadHistory); a narrow window no
//                  longer cuts the command bar's captions: the search field gives way to 200 px,
//                  the dropdowns' texts end in "…", then the captions turn into icons (an eye,
//                  two arrows, a play sign in a frame), then the Video setting goes (FitCommandBar)
// Version: 1.64.0 - a drawing program's own document (a .xar, a .cdr, a CAD drawing, a layered
//                  image) starts the program registered for it instead of UltraViewer, when
//                  "Start the registered program" is chosen (OpenInUltraViewer, UltraFilerOpenRules.h)
// Version: 1.63.0 - the History lists what was used in other programs: the system's own recent
//                  files, read on a worker thread and merged with the recorded lists
//                  (RefreshSystemRecents, UltraFilerSystemRecents.h)
// Version: 1.62.0 - a drive card on the Computer page has a context menu: Open, Open in new tab,
//                  Copy path, Pin, Safely remove (USB sticks, cards, external disks), Eject (RAM
//                  discs), Configure / Remove (remote drives), Open prompt, Attributes, Refresh
//                  drives; the tree's row of a removable drive offers Safely remove too. Safely
//                  remove closes the tabs, split view and preview on the drive and Explorer's
//                  windows on it first; refused, it names the programs holding the drive and
//                  offers Close programs, End programs and Force remove; finding none on
//                  Windows without administrator rights, Look as administrator (an elevated
//                  copy lists them); a program only an administrator may close, Close / End
//                  as administrator; a service is named with "Can't be closed"
// Version: 1.61.0 - the previewed file zooms from the keyboard wherever the focus is: Ctrl++ /
//                  Ctrl+- step, Ctrl+0 fits (the "ufl-preview-zoom" filter, PreviewZoomKeyOf); a
//                  preview that was clicked into keeps + / - / 0 / 1 from the type-ahead
// Version: 1.60.0 - iOS: "+ Drive > Folder from the Files app..." picks a folder outside the
//                  container; the "Files app" section keeps it across launches
// Version: 1.59.1 - iOS: an .app is never a bundle to launch or hide (macOS only)
// Version: 1.59.0 - FTP and the other drives: a pasted or dropped folder uploads as a tree; a
//                  failed upload or download asks Retry / Skip / Skip all / Stop; a file
//                  uploaded shows the thumbnail of the file it came from (or of a preview copy)
//                  without anything being fetched; New Folder on a drive goes into rename;
//                  each upload shows in the display as it lands, which scrolls to follow it
//                  (not while a name is being typed in it: that refresh waits for the rename)
// Version: 1.58.0 - Print asks for a password-protected PDF's password and prints its unlocked
//                  pages (PrintProtectedFiles, PrintFileAskingForPassword), instead of sending
//                  the user to UltraViewer
// Version: 1.57.0 - Print prints pictures, drawings, PDFs, word-processing documents and decks
//                  too, as the Media Viewer prints them (PrintFileWithDialog,
//                  UltraCanvasMediaPrint.h); plain text as before
// Version: 1.56.5 - the toolbar's New menu carries the filer's New > icons (NewFolderIconPath,
//                  NewDocumentIconPath)
// Version: 1.56.4 - the folder tree's context menu and the Add drive menu carry icons
//                  (MenuIconPath): the file display's copy / delete / paste / pin / refresh
//                  pictures, and new ones for the drives - server, cloud, RAM, eject
// Version: 1.56.3 - the Extras entries this window adds carry menu icons (MenuIconPath,
//                  media/icons/menu/), as the filer's own entries above them do
// Version: 1.56.2 - a folder pinned to the tree carries the icon and name of its own row: a drive,
//                  a cloud folder, a RAM disc or Home no longer shows as a plain folder under
//                  Pinned, and Home / File System keep those names there
// Version: 1.56.1 - the tree's sections come and go through SetNodeVisible (the scrollbar follows);
//                  pinning a file closes the menu, pinning a folder keeps it open for the other flag
// Version: 1.56.0 - EntryCountOf (a host asks what a folder it handed over lists)
// Version: 1.55.1 - a conflict's sizes as the person's formats write them (FormatFileSize)
// Version: 1.55.0 - the Computer page is a step of Back / Forward; a drive's ring opens it from
//                  anywhere on it (DriveRingChart); the RAM disc and network symbols half the size
// Version: 1.54.0 - the status line confirms Copy / Cut: what went to the clipboard (ClipboardNote)
// Version: 1.53.0 - Edit in ArtCreator: a drawing's context menu starts ArtCreator with it
// Version: 1.52.0 - Edit in UltraPaint: a picture's context menu starts UltraPaint with it
//                  (BuildOpenMenuItems, on every folder display's openMenuProvider)
// Version: 1.51.0 - IsOpen (MobilePC hands a later start's folders to an open window)
// Version: 1.50.0 - Settings > Display > Favorite folders applied to every file display
//                  (ApplyFavoriteHighlight): a fill, border or shade, its colour, the heart
// Version: 1.49.1 - the preview pane is left as it is while a selection rectangle is drawn in the
//                  folder display, and follows the selection once it is let go
// Version: 1.49.0 - the path bar in the colours of Settings > Display > Path bar: #E4E6E9 for the
//                  folders on the way and #0078D7 for the folder shown, by default, as before
// Version: 1.48.1 - the Computer page's drive cards follow a dark / light switch (ApplyLook rebuilds them)
// Version: 1.48.0 - dark theme: the line-art icons (cloud, network, server, FTP, computer, phone)
//                  in the tree and the file displays drawn in the theme's ink; any light
//                  drive colour in the tree comes down to the ground's depth, not only the
//                  exact default; the Computer page shows a symbol (RAM
//                  chip, server, cloud, phone) for a drive with no size, and why a phone has none
// Version: 1.47.0 - Run in background: the operation on the status bar (words, bar, Show), its
//                  bar's track in the theme's colour
// Version: 1.46.1 - the Computer page's card of a RAM disc without a size of its own (Windows
//                  without ImDisk) no longer shows the system drive's pie: "No size of its own"
// Version: 1.46.0 - Settings > Display > Display mode: the settings are read before the window is
//                  built and the mode is the theme policy, so the window is built in its look
// Version: 1.45.5 - the "New ▾" button's Folder entry is translated, like the context
//                  menu's New > Folder
// Version: 1.45.4 - the path bars under Dark: dark grey segments, the current folder's segment in the
//                  arrow's strong blue with white, the seams in the ground; set again by ApplyLook on
//                  every theme change instead of following the theme themselves
// Version: 1.45.3 - split view under a dark theme: the right-hand pane takes the current theme when
//                  it joins the window (it was built at start-up, under the light look, and out of
//                  the window missed every change since); the preview's viewers likewise when the
//                  pane is put up again; the folder preview follows the theme (its style set by
//                  hand had stopped it)
// Version: 1.45.2 - the status line's quieter half ("3 drives, 424.5 GB free ...") takes the
//                  look's statusQuiet (a fixed #6b6b73 before, near unreadable on the dark well),
//                  and is written again on a theme change
// Version: 1.45.1 - the drive rows of the folder tree keep a dark tint under a dark theme while
//                  their colour is the default (a light blue band before), again on a theme change;
//                  the path bars take the theme's colours (a light grey strip before) and follow it;
//                  the tool buttons name every state's colour (a disabled Back was a light grey block);
//                  the selected tree row's text by contrast with its background (dark on blue in dark)
// Version: 1.45.0 - the look is the theme's (UltraFilerLook.h): every colour set by hand is a role, ApplyLook on a theme change
// Version: 1.44.0 - a file on a drive with no preview is fetched and opened in its
//                  program (OpenRemoteFile); programs and launchers are refused
// Version: 1.43.1 - Display > Path bar: the path bar names a drive by its volume, as the
//                  tree does ("My Passport Ultra (D:)"), or by its letter alone
// Version: 1.43.0 - a drive's row under Remote Drives takes Delete (the drive
//                  is forgotten, its files are not touched) and Configure
//                  drive; Refresh on every folder row of the tree and in the
//                  folder display's menu, asking a drive's server again; a
//                  file on a drive that is gone, or refused, is said in a
//                  dialog
// Version: 1.42.7 - the tree's Cloud Storage, Remote Drives and RAM Discs rows open the
//                  Computer page with only that section (they did nothing)
// Version: 1.42.6 - the Computer page has a Remote Drives and a RAM Discs section,
//                  each with the same cards as Drives, shown while it has one
// Version: 1.42.5 - a drive letter shows its volume's name, as Explorer does ("My Passport Ultra (D:)"), in the tree and on the Computer page
// Version: 1.42.4 - the folder tree follows what a display's folder watch saw
//                  change on disk (onFolderChangedOnDisk), so a folder deleted
//                  after a locked file in it was let go leaves the tree
// Version: 1.42.3 - messages built from English pieces are whole translated sentences: the search status line (started, finished, stopped, its "in *.txt, match case" qualifier) and the quit-during-transfers question and its details, counts through TrN
// Version: 1.42.2 - the texts the wrapping tool 1.1.0 finds (the page kit's buttons, dropdown items, dialog buttons, tree nodes) go through Tr
// Version: 1.42.1 - the interface strings go through Tr (UltraLocalisation)
// Version: 1.42.0 - the viewer window is titled by the file on show (no fixed title), so
//                   the title follows browsing
// Version: 1.41.0 - "Linux" (WSL distributions) and "Network" (computers and their
//                  shares) sections in the folder tree; \\NAS opens a computer
// Version: 1.40.0 - the tab strip's "+" can open the Computer page
//                  (Settings > Display > New tab: newTabStart)
// Version: 1.39.0 - the folder tree no longer lists macOS applications as
//                  folders (IsTreeHiddenAppBundle), as the Finder does not
// Version: 1.38.0 - a macOS application is never pinned into the folder tree's
//                  Pinned section (it was a folder row that opened the bundle);
//                  the tree's own "Pin > To Favorites" files it under Apps, and
//                  earlier tree pins of applications move to Favorites > Apps
// Version: 1.37.0 - a double-click on a macOS application in the folder display
//                  launches it (it did nothing); History lists it under Apps;
//                  pinning one files it under the Favorites' Apps tab, and
//                  earlier pins under Folders are moved there
// Version: 1.36.0 - pictures, audio and video open in UltraViewer
//                  (OpenInUltraViewer)
// Version: 1.35.0 - a drive's folder being fetched or updated says so on the
//                  status bar (the display only slides a thin bar along its
//                  foot); a drop is asked about at once during a transfer,
//                  counting the uploads still on their way
// Version: 1.34.0 - closing during an upload or a download asks first
//                  ("An upload is still running — quit anyway?"); for one to
//                  an FTP drive it says what was sent is removed later
// Version: 1.34.0 - the split view's right-hand display is retired like a closed tab
//                  when the split view goes off (its workers stop, it is destroyed
//                  once they have) and made again, with its folder and history,
//                  when it comes back
// Version: 1.33.0 - a closed tab's folder display is told to stop its workers and
//                  destroyed once they are gone (RetireDisplay), so a busy worker
//                  no longer freezes the window as the tab closes
// Version: 1.32.0 - the connection log button on every remote drive; add-drive
//                  sign-ins in the connection log; "+ Drive > Connection log..."
// Version: 1.31.0 - OpenFolders: a second start's folders open in new tabs
//                  (an open one is switched to) and the window comes forward
// Version: 1.30.1 - the New and Add-drive menus open anchored to their buttons
//                  (OpenMenuAnchored): above them when there is no room below
// Version: 1.30.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraFilerWindow.h"
#include "UltraFilerExtension.h"
#include "UltraFilerLook.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasCheckbox.h"      // the upload conflict question's "Apply to all"
#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasDesktopShell.h"   // LaunchProgram: UltraViewer for media files, UltraPaint / ArtCreator to edit
#include "UltraCanvasHostedApps.h"     // an editor carried by the same program (MobilePC)
#include "UltraCanvasDiskCache.h"         // the cache entry of Extras > Open location
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasFileLoader.h"      // the image dialog of Extras > Set folder icon; CanLoadVectorDocument
#include "UltraCanvasMacBundle.h"      // a pinned application bundle, by path
#include "UltraCanvasFontFile.h"        // IsFontFileExtension, for the double-click rule
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasFolderAccess.h"
#include "UltraCanvasMediaPrint.h"      // Print: a picture, a drawing, a PDF, a document, a deck
#include "UltraCanvasSupportedFormats.h"  // its image formats
#include "UltraCanvasTooltipManager.h"  // the promote button's tooltip outlives it
#include "UltraCanvasUtils.h"
#include "UltraFilerPropertiesDialogs.h"
#include "UltraFilerSettingsDialog.h"
#include "UltraFilerShare.h"
#include "UltraFilerPrompt.h"
#include "UltraFilerRamDiskDialog.h"
#include "UltraFilerLocations.h"           // Extras > Open location
#include "UltraFilerRamDisks.h"
#include "UltraFilerRemoteCache.h"      // RemotePreviewCacheKey: an open copy's folder
#ifdef ULTRAFILER_HAS_ULTRACLOUD
// UltraCloudUI's shared "add account" dialog - the same one UltraMail uses
// for "Attach cloud link". Its include directory comes with the target.
#include "UltraCloudAccountDialog.h"
#endif
#ifdef ULTRACANVAS_HAS_ULTRAWIN
#include "UltraFilerRunWindowsDialog.h"
#include "UltraWin/UltraWin.h"
#endif

#include <algorithm>
#include <cstring>   // std::strchr: the drive dialog's Markdown
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <system_error>
#include <unordered_set>
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

namespace fs = std::filesystem;

namespace UltraCanvas {

namespace {

    // A theme change reaches only what is in a window at the time (the
    // application hands it to each window's tree). A part the filer keeps
    // out of the window while hidden - the split view's right-hand pane, the
    // preview pane's viewers - missed every change made meanwhile, and the
    // one it was built under may be the light look of start-up. Put back, it
    // takes the current theme: an element that follows re-styles, any other
    // ignores it.
    void CatchUpTheme(const std::shared_ptr<UltraCanvasUIElement>& part) {
        if (part) part->OnThemeChanged(UltraCanvasTheme::Current());
    }

    // Suffix marking the lazy placeholder child of an unexpanded folder node.
    constexpr const char* kPlaceholderSuffix = "\n#placeholder";

    // Node id of the folder tree's "Pinned" section header, and the id prefix
    // of its bookmark children ("ufl-pin:" + folder path). The prefix keeps a
    // pinned folder's node id distinct from the same folder's regular node,
    // whose id is the bare path.
    // The folder tree's hidden root. It only carries the two top-level
    // sections ("Pinned" and "Computer") and is never drawn.
    constexpr const char* kTreeRootNodeId = "ufl-tree-root";
    constexpr const char* kPinnedNodeId = "ufl-pinned";
    constexpr const char* kPinnedChildPrefix = "ufl-pin:";
    constexpr size_t kPinnedChildPrefixLen = 8;   // strlen(kPinnedChildPrefix)
    // "Cloud Storage": the section header the OneDrive / Google Drive /
    // Dropbox / iCloud folders hang under. Like "Pinned" it is a header, not a
    // folder, and is never scanned as a path.
    constexpr const char* kCloudNodeId = "ufl-cloud";
    // "Remote Drives": the FTP / SFTP servers and cloud accounts added
    // through "+ Drive". Kept apart from "Cloud Storage" above it, which
    // lists the sync folders a cloud client already put on this disk: one
    // section holds local paths that work offline, the other holds servers.
    constexpr const char* kRemoteNodeId = "ufl-remote-drives";
    // "RAM Discs": the discs made through "+ Drive > RAM disc...". A section
    // of its own because a RAM disc is not a drive the machine came with: it
    // is ejected from UltraFiler, and everything on it goes with it.
    constexpr const char* kRamNodeId = "ufl-ram-discs";
    // "Files app" (iOS): the folders picked with the document picker through
    // "+ Drive > Folder from the Files app..." - outside the app's container,
    // reachable only through what the picker granted, kept across launches
    // by FolderAccess. Only where FolderAccess::Supported().
    constexpr const char* kFilesAppNodeId = "ufl-files-app";
    // "Computer": the section Home, Cloud Storage and the drives hang under -
    // and the entry that opens the Computer page (BuildComputerPage).
    constexpr const char* kComputerNodeId = "ufl-computer";
    // "Linux" and "Network": top-level sections after Computer, as Explorer
    // has them (Windows only) - the WSL distributions, and the computers of
    // the network with their shares. Headers, never scanned as paths.
    constexpr const char* kWslNodeId = "ufl-wsl";
    constexpr const char* kNetworkNodeId = "ufl-network";

    // The one text size of the window's own elements: the theme's body
    // size - the desktop's interface font size, or Appearance.conf's over
    // it. The elements that follow the theme take it again on every change,
    // so a size of the filer's own would not survive one.
    inline float UiFontSize() { return static_cast<float>(UltraCanvasTheme::Current().FontSize(ThemeTextRole::Body)); }

    // ===== SUB-FOLDER SEARCH LIMITS =====
    // How many matches one scan collects. The list is held in memory and
    // stat-ed entry by entry for the display, so a match-everything query on
    // a whole volume has to stop somewhere.
    constexpr size_t kMaxSearchResults = 20000;
    // How deep the walk goes. Symlinks and junctions are never entered, which
    // rules out the usual endless loops; this is the backstop for a genuinely
    // (or pathologically) deep tree.
    constexpr int kMaxSearchDepth = 64;
    // Minimum distance between two result batches reaching the display. Small
    // enough to read as "results appearing while it searches", large enough
    // that the walk is not paced by the re-sort of what is already listed.
    constexpr int kSearchBatchMs = 200;
    // Find text (content search): files larger than this are not read - a
    // disk image or a video would take the walk minutes and never hold the
    // kind of text the user is looking for.
    constexpr uintmax_t kMaxContentSearchFileBytes = 64ull * 1024 * 1024;
    // Content search reads a file in pieces of this size, so memory stays
    // flat however large the file is and a Stop lands between two pieces.
    constexpr size_t kContentSearchChunkBytes = 64 * 1024;
    // A NUL byte in this many leading bytes marks a file as binary, and a
    // binary file is not searched (an executable matches almost any word).
    constexpr size_t kContentSearchBinaryProbeBytes = 8 * 1024;

    // std::tolower for one char of a std::string. The plain ::tolower(char)
    // is undefined for every byte of a UTF-8 sequence (a negative char where
    // char is signed); going through unsigned char keeps what it folds the
    // same and removes the undefined behaviour.
    char ToLowerChar(char c) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    // ASCII-only case folding: multi-byte UTF-8 sequences stay as they are,
    // so a non-ASCII query still matches, just case-sensitively.
    char FoldAsciiCase(char c) {
        return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    }

    // Whether the file at `path` contains `needle` (non-empty; already folded
    // with FoldAsciiCase when `foldCase`, which folds the file's bytes the
    // same way). Binary and unreadable files never match.
    bool FileContainsText(const fs::path& path, const std::string& needle,
                          bool foldCase, const std::atomic<bool>& cancelled) {
        std::ifstream in(UltraCanvas::PathFromUtf8(path), std::ios::binary);
        if (!in) return false;
        std::vector<char> chunk(kContentSearchChunkBytes);
        // The tail of the previous piece is carried over, so a match that
        // straddles two pieces is still found.
        std::string window;
        bool firstChunk = true;
        while (in && !cancelled.load()) {
            in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
            const size_t got = static_cast<size_t>(in.gcount());
            if (got == 0) break;
            if (firstChunk) {
                firstChunk = false;
                const size_t probe = std::min(got, kContentSearchBinaryProbeBytes);
                if (std::find(chunk.begin(), chunk.begin() + probe, '\0')
                        != chunk.begin() + probe)
                    return false;
            }
            if (foldCase) {
                for (size_t i = 0; i < got; ++i) window.push_back(FoldAsciiCase(chunk[i]));
            } else {
                window.append(chunk.data(), got);
            }
            if (window.find(needle) != std::string::npos) return true;
            if (window.size() >= needle.size())
                window.erase(0, window.size() - (needle.size() - 1));
        }
        return false;
    }

    // Split-pane minimum widths (px): the folder display and the detail
    // (preview) pane never get narrower than these.
    constexpr int kFilerMinWidth   = 360;
    // The split view's two folder displays share what the tree and the
    // folder pane had, so each may be narrower than the single display -
    // though never narrower than a few medium thumbnails across.
    constexpr int kSplitPaneMinWidth = 240;
    // Height of the folder tab strip at the top of the window (one tab high -
    // the strip carries no content area of its own).
    constexpr int kTabStripHeight  = 30;
    constexpr int kPreviewMinWidth = 260;
    // A fitted folder tree (Display > Treeview > Width: Auto) leaves this
    // much room after its longest row, as UltraMail's folder list does.
    constexpr int kTreeFitSlack = 10;

    // Delay before a clicked folder's content is shown in the detail pane.
    // A double-click on a folder OPENS it, so the pane must not scan the
    // folder in on the first click of that double-click — like the filer's
    // rename-click delay, this must exceed the platform double-click
    // interval.
    constexpr unsigned int kFolderPreviewClickDelayMs = 500;

    // How far the pointer may move between the two clicks of a double-click
    // (px) - a little more than any platform allows.
    constexpr int kDoubleClickReach = 8;

    // Least time between two reopenings of a previewed file that keeps
    // changing on disk (see ReloadChangedPreview): a growing log or a
    // download is shown again every couple of seconds, not on every write.
    // Also how often a change held back by a playing video is looked at again.
    constexpr unsigned int kPreviewReloadIntervalMs = 2000;

    // The round button that floats over the left edge of the detail pane
    // while that pane shows a folder, and moves the folder into the folder
    // display. Its diameter, and how far its left edge sits from the pane's
    // own - close enough to read as sitting on that edge, clear enough that
    // the entry underneath is still recognisable.
    constexpr int kPromoteButtonSize      = 32;
    constexpr int kPromoteButtonLeftInset = 8;

    // The round button in a folder display's bottom-left corner that opens
    // the connection log while the display is on a remote drive: its diameter,
    // and how far it sits from the display's left and bottom edges.
    constexpr int kConnectionLogButtonSize  = 30;
    constexpr int kConnectionLogButtonInset = 10;

    // ===== COMPUTER PAGE =====
    // The folder tiles row: one row of medium thumbnails (the tile edge, the
    // caption band under it and the display's padding); more folders than
    // fit across scroll inside it.
    constexpr int kComputerFoldersHeight = 180;
    // A drive card: the pie chart's square, and the width and height of the
    // card the name button and the size lines are centred in under it.
    constexpr int kComputerPieSize    = 128;
    // Wide enough for "56.9 GB free of 252.0 GB" in every language.
    constexpr int kComputerCardWidth  = 216;
    constexpr int kComputerCardHeight = kComputerPieSize + 100;

    // The colour of the used slice: green while there is room, amber when it
    // is getting tight, red when the volume is nearly full - so the chart
    // answers "should I care?" before its number is read. The free slice is
    // the theme's line colour (FilerLook::freeSlice); these three read on
    // a light and a dark ground alike.
    Color VolumeUsedColor(double usedPercent) {
        if (usedPercent >= 90.0) return Color(198, 60, 60, 255);
        if (usedPercent >= 75.0) return Color(214, 152, 46, 255);
        return Color(70, 150, 96, 255);
    }

    // The buttons and rows the filer styles by hand, remembered so that
    // ApplyLook can style them again from the theme when it changes (the
    // elements that follow the theme by themselves need no entry). Weak:
    // a drive card's button goes with the card.
    enum class LookKind { ToolButton, FloatingButton, ToggleButton, GroundRow, CaptionIcon };
    struct StyledElement {
        std::weak_ptr<UltraCanvasUIElement> element;
        LookKind kind;
        bool active = false;   // a toggle that is on
    };
    std::vector<StyledElement>& StyledElements() {
        static std::vector<StyledElement> elements;
        return elements;
    }
    void Remember(const std::shared_ptr<UltraCanvasUIElement>& element, LookKind kind, bool active = false) {
        std::vector<StyledElement>& elements = StyledElements();
        elements.erase(std::remove_if(elements.begin(), elements.end(),
                                      [](const StyledElement& e) { return e.element.expired(); }),
                       elements.end());
        for (StyledElement& e : elements) {
            if (e.element.lock() == element) { e.kind = kind; e.active = active; return; }
        }
        elements.push_back({element, kind, active});
    }

    // Flat command-bar button (Windows 11 style): quiet until hovered. A
    // line-art icon is drawn as a mask in the text colour, so it follows the
    // ink (IconDrawnAsMask); a bitmap keeps its colours.
    void ApplyToolLook(UltraCanvasButton& b, const FilerLook& look) {
        // Every state named: the two-colour forms derive pressed and
        // disabled by darkening and lightening, which suits only a light look
        b.SetColors(look.button, look.hover, look.pressed, look.panel);
        b.SetTextColors(look.ink, look.ink, look.ink, look.inkFaint);
        b.SetBorder(1.0f, look.border);
    }
    // A round icon button floating over a pane: the panel surface, the
    // soft accent under the pointer, a light border so it stays legible
    // over whatever it overlays.
    void ApplyFloatingLook(UltraCanvasButton& b, const FilerLook& look) {
        b.SetColors(look.panel, look.active, look.pressed, look.panel);
        b.SetBorder(1.0f, look.border);
    }
    // A toggle-style tool button. On: the soft accent that stays under the
    // pointer - the pressed look must survive the hover right after the
    // click that turned it on - with the accent outline; off: the row's
    // own ground, tinted only under the pointer.
    void ApplyToggleLook(UltraCanvasButton& b, bool active, const FilerLook& look) {
        b.SetColors(active ? look.active : look.ground, active ? look.activeHover : look.hover,
                    look.pressed, look.ground);
        b.SetBorder(active ? 1.0f : 0.0f, active ? look.activeBorder : Colors::Transparent);
    }
    // Every remembered button and row styled again from `look`.
    void RestyleRemembered(const FilerLook& look) {
        for (StyledElement& e : StyledElements()) {
            std::shared_ptr<UltraCanvasUIElement> element = e.element.lock();
            if (!element) continue;
            if (e.kind == LookKind::GroundRow) {
                element->SetBackgroundColor(look.ground);
                continue;
            }
            if (e.kind == LookKind::CaptionIcon) {
                if (auto* icon = dynamic_cast<UltraCanvasImageElement*>(element.get()))
                    icon->SetMaskColor(look.ink);
                continue;
            }
            auto* button = dynamic_cast<UltraCanvasButton*>(element.get());
            if (!button) continue;
            switch (e.kind) {
                case LookKind::ToolButton:     ApplyToolLook(*button, look); break;
                case LookKind::FloatingButton: ApplyFloatingLook(*button, look); break;
                case LookKind::ToggleButton:   ApplyToggleLook(*button, e.active, look); break;
                default: break;
            }
        }
    }

    void ApplyDropdownFontSize(UltraCanvasDropdown* dropdown) {
        DropdownStyle s = dropdown->GetStyle();
        s.fontSize = UiFontSize();
        dropdown->SetStyle(s);
        dropdown->SetFollowTheme(true);   // the theme's colours over this size, again on every change
    }

    std::string IconPath(const std::string& fileName) {
        return NormalizePath(GetResourcesDir() + "media/icons/" + fileName);
    }

    // The icon of a menu entry: the framework's line icons (media/icons/menu/),
    // the set the filer's own context menu draws, so the Extras entries the
    // window adds look like the ones the filer puts above them.
    std::string MenuIconPath(const std::string& fileName) {
        return NormalizePath(GetResourcesDir() + "media/icons/menu/" + fileName);
    }

    std::string PlaceholderId(const std::string& folderPath) {
        return folderPath + kPlaceholderSuffix;
    }

    // UTF-8, like every folder the tree compares it with; on Windows from
    // the wide environment, where getenv answers in the ANSI code page.
    std::string UserHomeDir() {
#ifdef _WIN32
        return GetEnvUtf8("USERPROFILE");
#else
        return GetEnvUtf8("HOME");
#endif
    }

    // Is `path` the user's home folder? Compared through FolderIdentityKey, so
    // a differently spelled or differently cased path for it still matches.
    bool IsUserHomeDir(const std::string& path);

    // The home folder shows only the user's *main* folders in the tree, the way
    // the Explorer and Finder sidebars do: Desktop, Documents, Downloads,
    // Music, Pictures and Videos, resolved through the platform
    // (GetWellKnownUserFolders), so a redirected or localized folder -
    // "Bilder", a Documents folder moved into OneDrive - is the one listed.
    // The rest of the profile ("3D Objects", "Saved Games", "Links", the
    // working folders a user drops in their home, and the sync-client folders
    // that now have their own Cloud Storage section) stays out of the tree;
    // the folder display still lists every one of them. Add a kind here to
    // give it a row of its own.
    constexpr UserFolderKind kHomeTreeFolders[] = {
        UserFolderKind::Desktop,
        UserFolderKind::Documents,
        UserFolderKind::Downloads,
        UserFolderKind::Music,
        UserFolderKind::Pictures,
        UserFolderKind::Videos,
    };

    bool IsHomeTreeFolder(UserFolderKind kind) {
        for (UserFolderKind k : kHomeTreeFolders)
            if (k == kind) return true;
        return false;
    }

    // The icon each of the well-known home folders (GetWellKnownUserFolders)
    // is shown with, in the folder tree and in the file display alike -
    // Explorer / Finder sidebar style. A file in `media/icons`; the user can
    // override any of them through Extras > Set folder icon.
    const char* UserFolderIconFile(UserFolderKind kind) {
        switch (kind) {
            case UserFolderKind::Desktop:   return "user-desktop.svg";
            case UserFolderKind::Documents: return "folder-documents.svg";
            case UserFolderKind::Downloads: return "folder-download.svg";
            case UserFolderKind::Music:     return "folder-music.svg";
            case UserFolderKind::Pictures:  return "folder-images.svg";
            case UserFolderKind::Videos:    return "folder-videos.svg";
            default:                        return "folder-brown.svg";
        }
    }

    // Identity key that makes two spellings of the same folder compare equal
    // (used to keep a curated home folder from listing twice): normalised,
    // no trailing separator, case-folded on Windows.
    std::string FolderIdentityKey(const std::string& path) {
        // One implementation, shared with the folder-icon store: what the
        // tree, the file display and the stored icons call "the same folder"
        // cannot drift apart that way.
        return UltraFilerFolderIcons::IdentityKey(path);
    }

    // The icon file of `path` when it is one of the well-known user folders,
    // else "" - the folder is drawn the ordinary way then. Matched through
    // FolderIdentityKey, so a redirected or differently spelled Documents
    // folder is still recognised.
    //
    // Asked for every folder the file display draws, so where the platform
    // puts those folders (a registry read per folder on Windows,
    // xdg-user-dirs on Linux) is looked up once and kept: they do not move
    // while the application runs.
    std::string WellKnownFolderIconFile(const std::string& path) {
        static const std::map<std::string, std::string> byKey = []() {
            std::map<std::string, std::string> map;
            for (const UserFolderInfo& f : GetWellKnownUserFolders())
                map.emplace(FolderIdentityKey(f.path), UserFolderIconFile(f.kind));
            return map;
        }();
        if (path.empty()) return {};
        auto it = byKey.find(FolderIdentityKey(path));
        return it == byKey.end() ? std::string() : it->second;
    }

    bool IsUserHomeDir(const std::string& path) {
        const std::string home = UserHomeDir();
        return !home.empty() && FolderIdentityKey(path) == FolderIdentityKey(home);
    }

    // One row of the folder tree, as EnsureTreeChildren is about to add it.
    struct TreeChild { std::string path, label, icon; };

    // The rows the home folder shows: its main user folders (kHomeTreeFolders),
    // and nothing else. A well-known folder that resolves to the home folder
    // itself is skipped, so the home folder is never listed inside itself.
    std::vector<TreeChild> HomeTreeChildren() {
        std::vector<TreeChild> children;
        const std::string homeKey = FolderIdentityKey(UserHomeDir());
        for (const UserFolderInfo& f : GetWellKnownUserFolders()) {
            if (!IsHomeTreeFolder(f.kind)) continue;
            if (FolderIdentityKey(f.path) == homeKey) continue;
            children.push_back({f.path, f.label, UserFolderIconFile(f.kind)});
        }
        return children;
    }

    // Would moving `src` into the folder `dest` be a no-op or copy a folder into
    // itself? Both are resolved to canonical form first (following symlinks and
    // "."/".."), so differently spelled paths for the same folder still match.
    // Rejected: dropping a folder onto itself, onto the folder it already lives
    // in, or into its own subtree (a descendant of itself).
    bool IsInvalidMoveInto(const std::string& src, const std::string& dest) {
        std::error_code ec;
        fs::path s = fs::weakly_canonical(PathFromUtf8(src), ec);
        if (ec) { s = PathFromUtf8(src).lexically_normal(); ec.clear(); }
        fs::path d = fs::weakly_canonical(PathFromUtf8(dest), ec);
        if (ec) d = PathFromUtf8(dest).lexically_normal();
        if (s == d) return true;                 // onto itself
        if (s.parent_path() == d) return true;   // already lives in dest
        // dest is src or a descendant of src -> would nest a folder in itself.
        fs::path rel = d.lexically_relative(s);
        return !rel.empty() && *rel.begin() != "..";
    }

    // A macOS application bundle: a directory the Finder shows as one object,
    // never as a folder in its sidebar or column view - and one the file
    // display launches rather than enters. The tree left it as an expandable
    // folder row, which opened the inside of the bundle. Asked for every entry
    // of every folder the tree probes, so it is the cheap form of the file
    // display's test (UltraCanvasMacBundle: the ".app" name and an
    // Info.plist where a bundle keeps one) rather than a plist parse; a folder
    // that merely ends in ".app" has no Info.plist and stays a folder.
    bool IsTreeHiddenAppBundle(const fs::path& dir) {
#if defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
        if (!IsApplicationBundlePath(PathToUtf8(dir))) return false;
        std::error_code ec;
        return fs::is_regular_file(dir / "Contents" / "Info.plist", ec) && !ec;
#else
        (void)dir;
        return false;
#endif
    }

    // Does `path` contain at least one visible subfolder? (Cheap check that
    // decides whether a tree node gets an expand button.)
    // "Hidden" is the platform's own notion (IsHiddenFileSystemEntry): dot
    // names everywhere, plus the hidden attribute on Windows - which is what
    // keeps AppData and the "Anwendungsdaten"-style compatibility junctions
    // of a profile folder out of the tree - and UF_HIDDEN on macOS.
    bool HasSubdirectories(const std::string& path) {
        std::error_code ec;
        // Stepped with the error_code overload: the range-for's operator++
        // throws filesystem_error when a read fails part-way through (a
        // removable or network drive going away), and this runs on the probe
        // worker thread, where a throw ends the process.
        for (fs::directory_iterator it(UltraCanvas::PathFromUtf8(path), fs::directory_options::skip_permission_denied, ec),
                 end; !ec && it != end; it.increment(ec)) {
            std::error_code dec;
            if (it->is_directory(dec) && !dec && !IsHiddenFileSystemEntry(it->path()) &&
                !IsTreeHiddenAppBundle(it->path()))
                return true;
        }
        return false;
    }

    // The folder display's curation of the home folder: the same main folders
    // the tree shows (HomeTreeChildren), as paths for
    // UltraCanvasFilerWidget::SetCuratedHomeFolder.
    std::vector<std::string> HomeCurationPaths() {
        std::vector<std::string> paths;
        for (const TreeChild& c : HomeTreeChildren())
            paths.push_back(c.path);
        return paths;
    }

    // Does the tree show anything below `path`? A CURATED home folder answers
    // from its curated list rather than from the disk: it only ever shows the
    // main user folders, so a profile holding none of them is a leaf however
    // many other folders sit in it - and gets no expand button that opens
    // onto nothing. With Settings > Display > Home folder on "Show all
    // content" the home folder answers like any other folder.
    bool TreeFolderHasChildren(const std::string& path, bool curatedHome) {
        if (curatedHome && IsUserHomeDir(path)) return !HomeTreeChildren().empty();
        return HasSubdirectories(path);
    }

    // Visible subfolders of `path`, sorted case-insensitively by name - an
    // application bundle on macOS is not one (IsTreeHiddenAppBundle).
    std::vector<fs::path> ListSubdirectories(const std::string& path) {
        std::vector<fs::path> dirs;
        std::error_code ec;
        for (fs::directory_iterator it(UltraCanvas::PathFromUtf8(path), fs::directory_options::skip_permission_denied, ec),
                 end; !ec && it != end; it.increment(ec)) {
            std::error_code dec;
            if (it->is_directory(dec) && !dec && !IsHiddenFileSystemEntry(it->path()) &&
                !IsTreeHiddenAppBundle(it->path()))
                dirs.push_back(it->path());
        }
        std::sort(dirs.begin(), dirs.end(), [](const fs::path& a, const fs::path& b) {
            std::string an = PathToUtf8(a.filename()), bn = PathToUtf8(b.filename());
            std::transform(an.begin(), an.end(), an.begin(), ToLowerChar);
            std::transform(bn.begin(), bn.end(), bn.begin(), ToLowerChar);
            return an < bn;
        });
        return dirs;
    }

    // The rows `path` gets in the folder tree, sorted the way the tree shows
    // them. Settings > Display > Home folder decides what the Home entry
    // shows. Curated ("Show only predefined folders", the Windows default):
    // the main user folders (kHomeTreeFolders) and nothing else, so a profile
    // does not spill "3D Objects", "Saved Games" and every working folder into
    // the tree. The paths come from the platform (SHGetKnownFolderPath /
    // xdg-user-dirs), so a redirected or localized folder - "Bilder", a
    // Documents folder moved into OneDrive - is the one listed, under its own
    // icon. "Show all content" (the Linux / macOS default) lists every
    // subfolder, with the main folders still carrying their icons and a
    // redirected one listed once, by its real path.
    std::vector<TreeChild> TreeChildrenOf(const std::string& path, bool curatedHome) {
        std::vector<TreeChild> children;
        const bool isHome = IsUserHomeDir(path);
        if (isHome && curatedHome) {
            children = HomeTreeChildren();
        } else if (isHome) {
            std::unordered_set<std::string> curated;
            for (const TreeChild& c : HomeTreeChildren()) {
                curated.insert(FolderIdentityKey(c.path));
                children.push_back(c);
            }
            for (const fs::path& dir : ListSubdirectories(path)) {
                if (curated.count(FolderIdentityKey(PathToUtf8(dir)))) continue;
                children.push_back({PathToUtf8(dir), PathToUtf8(dir.filename()), "folder-brown.svg"});
            }
        } else {
            for (const fs::path& dir : ListSubdirectories(path))
                children.push_back({PathToUtf8(dir), PathToUtf8(dir.filename()), "folder-brown.svg"});
        }
        std::sort(children.begin(), children.end(),
                  [](const TreeChild& a, const TreeChild& b) {
            std::string an = a.label, bn = b.label;
            std::transform(an.begin(), an.end(), an.begin(), ToLowerChar);
            std::transform(bn.begin(), bn.end(), bn.begin(), ToLowerChar);
            return an < bn;
        });
        return children;
    }

    // Moves `row`, a child of `parent` just appended at the end, to where
    // TreeChildrenOf's order puts it: before the first sibling whose label
    // sorts after its own, case-insensitively. Only that one row moves, so a
    // hidden folder the tree adds on demand (SyncTreeSelection) lands among
    // its siblings rather than below them.
    void PlaceTreeRowByName(TreeNode* parent, TreeNode* row) {
        if (!parent || !row) return;
        auto& rows = parent->children;
        const auto self = std::find_if(rows.begin(), rows.end(),
                [row](const std::unique_ptr<TreeNode>& c) { return c.get() == row; });
        if (self == rows.end()) return;
        const auto lower = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), ToLowerChar);
            return s;
        };
        const std::string key = lower(row->data.text);
        auto before = std::find_if(rows.begin(), self,
                [&](const std::unique_ptr<TreeNode>& c) { return key < lower(c->data.text); });
        if (before != self) std::rotate(before, self, self + 1);
    }

    // What a volume is called in the tree. The framework labels the system
    // root "/" because it has no business choosing an application's wording;
    // in a file manager that row is the whole filesystem, and "File System" is
    // what it has always been called here. Everything else - a drive letter, a
    // stick's volume name - already reads correctly.
    std::string DriveNodeLabel(const MountedVolume& volume) {
        if (volume.path == "/") return Tr("File System");
        return volume.label.empty() ? volume.path : volume.label;
    }

    // A plain flex wrapper that must never scroll itself - the filer, the tree
    // and the preview are the only scroll regions of the window.
    void NeverScroll(UltraCanvasContainer& box) {
        ContainerStyle st;
        st.autoShowScrollbars           = false;
        st.forceShowVerticalScrollbar   = false;
        st.forceShowHorizontalScrollbar = false;
        box.SetContainerStyle(st);
    }

    std::shared_ptr<UltraCanvasContainer> MakeLayoutBox(const std::string& id,
                                                       float width = -1,
                                                       float height = -1) {
        auto c = std::make_shared<UltraCanvasContainer>(id, -1, -1, width, height);
        NeverScroll(*c);
        return c;
    }

    // The split under the toolbars, which says when the window gave it a new
    // width - so the folder tree can be kept to the room the file display
    // leaves it (UltraFilerWindow::FitTreeToRoom). It reports from Arrange,
    // where the new width is known (a resize callback would read the previous
    // one), and the window acts on the report on the next turn of the event
    // loop, not in the middle of the pass that is laying the panes out: a
    // child hidden there leaves its flex line half measured. The panes' sizes do not change the
    // split's own width, so acting on it cannot report back.
    class UltraFilerSplitPane : public UltraCanvasSplitPane {
    public:
        UltraFilerSplitPane(const std::string& id, SplitOrientation orient)
                : UltraCanvasSplitPane(id, orient) {}

        // Fired only when the width changed, not on every layout pass.
        std::function<void(int width)> onWidthChanged;

        void Arrange(const Rect2Df& finalRect,
                     const CSSLayout::LayoutContext& ctx) override {
            UltraCanvasSplitPane::Arrange(finalRect, ctx);
            const int width = static_cast<int>(GetWidth());
            if (width == lastWidth) return;
            lastWidth = width;
            if (onWidthChanged) onWidthChanged(width);
        }

    private:
        int lastWidth = 0;
    };

    // The command bar and the search box on it, which say when the layout
    // gave them a new width: what they show depends on it
    // (UltraFilerWindow::FitCommandBar, FitScanButton). Reported from Arrange
    // and acted on later, as above. The bar is as wide as the window whatever
    // is on it, and the box takes its width from its flex basis, not from the
    // field and the button in it, so acting on it cannot report back.
    class UltraFilerCommandRow : public UltraCanvasContainer {
    public:
        explicit UltraFilerCommandRow(const std::string& id, float w = -1, float h = -1)
                : UltraCanvasContainer(id, -1, -1, w, h) {}

        // Fired only when the width changed, not on every layout pass.
        std::function<void()> onWidthChanged;

        void Arrange(const Rect2Df& finalRect,
                     const CSSLayout::LayoutContext& ctx) override {
            UltraCanvasContainer::Arrange(finalRect, ctx);
            const int width = static_cast<int>(GetWidth());
            if (width == lastWidth) return;
            lastWidth = width;
            if (onWidthChanged) onWidthChanged();
        }

    private:
        int lastWidth = 0;
    };

    // Between two controls of a toolbar row.
    constexpr float kToolGap = 4.0f;

    void StyleToolRow(const std::shared_ptr<UltraCanvasContainer>& row) {
        row->layout.SetFlexRow().SetFlexGap(kToolGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                       .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        row->SetBackgroundColor(Look().ground);
        Remember(row, LookKind::GroundRow);
    }

    std::shared_ptr<UltraCanvasContainer> MakeToolRow(const std::string& id) {
        auto row = MakeLayoutBox(id);
        StyleToolRow(row);
        return row;
    }

    // Whether a button draws `iconFile` as a mask in its text colour (the
    // theme's ink). That suits the line-art SVGs, but turns a full-colour
    // bitmap such as drive.png into a solid black square - those keep their
    // own colours.
    bool IconDrawnAsMask(const std::string& iconFile) {
        return iconFile.size() >= 4 &&
               iconFile.compare(iconFile.size() - 4, 4, ".svg") == 0;
    }

    // Flat command-bar button (Windows 11 style): quiet until hovered.
    // `label` may be empty for an icon-only button; width 0 = auto-size.
    std::shared_ptr<UltraCanvasButton> MakeToolButton(
            const std::string& id, const std::string& label,
            const std::string& iconFile, int width, std::function<void()> onClick) {
        auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, width, 28, label);
        b->SetFontSize(UiFontSize());
        b->SetCornerRadius(4.0f);
        ApplyToolLook(*b, Look());
        Remember(b, LookKind::ToolButton);
        if (!iconFile.empty()) {
            b->SetIcon(IconPath(iconFile));
            b->SetIconSize(15, 15);
            b->SetIconPosition(ButtonIconPosition::Left);
            b->SetIconSpacing(label.empty() ? 0 : 5);
            b->SetUseIconAsMask(IconDrawnAsMask(iconFile));   // line art in the theme's ink
        }
        if (onClick) b->SetOnClick(std::move(onClick));
        // A click leaves the keyboard where it was - in the folder display,
        // usually: after Copy, Back, Up or Refresh, Ctrl+V, Ctrl+A, Delete
        // and the arrow keys still reach the listing, as in Explorer. Tab
        // still reaches the button, and Space / Enter click it then.
        b->SetFocusOnClick(false);
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return b;
    }

    // A caption in front of a command-bar control ("View", "Order by",
    // "Video"). It takes the width of its text, so a longer translation
    // ("Sortieren nach") shows whole wherever the window leaves room - a fixed
    // width cut it to "Sortie…" at any window size. It never gives way: a
    // caption that reads "Sorti…" names nothing. The search field and the
    // text in the dropdowns do, and on a bar still too narrow an icon stands
    // in for it (MakeToolCaptionIcon, UltraFilerWindow::FitCommandBar). The
    // padding on the left keeps it clear of the control before it.
    std::shared_ptr<UltraCanvasLabel> MakeToolLabel(const std::string& id,
                                                    const std::string& text) {
        auto l = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 24);
        l->SetText(text);
        l->SetFontSize(UiFontSize());
        l->SetAlignment(TextAlignment::Right, VerticalAlignment::Middle);
        l->SetPadding(0, 0, 0, 6);
        l->size.width = CSSLayout::Dimension::Auto();
        l->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                     .SetAlignSelf(CSSLayout::AlignSelf::Center);
        return l;
    }

    // The icon that takes a caption's place in a narrow window, with the
    // caption's `text` as its tooltip and accessible name. Hidden until
    // FitCommandBar asks for it.
    constexpr int kCaptionIconSize = 16;
    constexpr int kCaptionIconGap  = 6;    // before it, as the caption's padding
    std::shared_ptr<UltraCanvasImageElement> MakeToolCaptionIcon(
            const std::string& id, const std::string& text, const std::string& iconFile) {
        auto icon = CreateImageFromFile(id, 0, 0, kCaptionIconSize, kCaptionIconSize,
                                        IconPath(iconFile));
        icon->SetFitMode(ImageFitMode::Contain);
        icon->SetMaskColor(Look().ink);
        Remember(icon, LookKind::CaptionIcon);
        icon->SetMargin(0, 0, 0, static_cast<float>(kCaptionIconGap));
        icon->SetTooltip(text);
        icon->SetAccessibleName(text);
        icon->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                        .SetAlignSelf(CSSLayout::AlignSelf::Center);
        icon->SetVisible(false);
        return icon;
    }

    // Lets a command-bar control be narrowed, but not below `px`. False when
    // that was its limit already.
    bool SetLeastWidth(UltraCanvasUIElement& element, float px) {
        CSSLayout::BoxConstraints limits =
                element.boxConstraints.value_or(CSSLayout::BoxConstraints{});
        if (limits.minWidth.unit == CSSLayout::DimensionUnit::Pixels &&
            limits.minWidth.value == px) return false;
        limits.minWidth = CSSLayout::Dimension::Px(px);
        element.boxConstraints = limits;
        return true;
    }

    // How the command bar gives way. The search field is by far the widest
    // thing on it and shrinks first, to a width that still holds its button
    // and a readable field; the dropdowns only once it is there - their full
    // texts are in the list they open - and never below the arrow, the icon
    // and a few letters. The weight is what puts the two after each other in
    // one flex row: next to it the dropdowns' shrink of 1 rounds to nothing.
    constexpr float kSearchShrink    = 1000.0f;
    constexpr float kVideoLeastWidth = 84.0f;
    constexpr int   kToolIconWidth   = 30;     // a button with an icon and no text

    // The search field's "Scan sub folder" / "Stop" button as an icon: a
    // narrower one than the bar's, as the field needs the room. And the least
    // of the field that is kept beside it - about eight characters, enough to
    // see what is being searched for.
    constexpr int   kScanIconWidth   = 26;
    constexpr float kScanGap         = 3.0f;
    constexpr float kFieldLeastWidth = 70.0f;

    // What says what a dropdown sets: its word, the icon, or its tooltip only.
    enum class CaptionForm { Text, Icon, Hidden };

    // What is on the bar as the window narrows, widest first; the first that
    // fits is taken. All the captions change together: a word beside two
    // icons would read as something else than they do.
    struct CommandBarFit {
        bool  videoSetting;       // "Video" and its dropdown
        CaptionForm captions;     // "View", "Order by", "Video"
        bool  previewText;        // the Preview button's; its icon always stays
        float searchLeastWidth;
        float viewLeastWidth;     // it has an icon
        float sortLeastWidth;
    };
    constexpr CommandBarFit kCommandBarFits[] = {
        {true,  CaptionForm::Text,   true,  200.0f, 96.0f, 84.0f},
        {true,  CaptionForm::Icon,   true,  200.0f, 96.0f, 84.0f},
        {false, CaptionForm::Icon,   true,  200.0f, 96.0f, 84.0f},
        {false, CaptionForm::Icon,   true,  120.0f, 96.0f, 84.0f},
        {false, CaptionForm::Icon,   false, 120.0f, 96.0f, 84.0f},
        // What is chosen says more than what it is chosen for: the icons go
        // before the dropdowns are down to a letter and "…".
        {false, CaptionForm::Hidden, false, 120.0f, 96.0f, 84.0f},
        {false, CaptionForm::Hidden, false, 120.0f, 52.0f, 60.0f},
        {false, CaptionForm::Hidden, false, 70.0f,  52.0f, 60.0f},
    };

    // A round icon button that floats over the edge of a pane rather than
    // sitting in a row: no label, a full circle, and a light border so it
    // stays legible over whatever it overlays.
    void StyleFloatingRoundButton(UltraCanvasButton& b, const std::string& iconFile,
                                  int diameter, const std::string& tooltip,
                                  std::function<void()> onClick) {
        b.SetCornerRadius(diameter / 2.0f);
        ApplyFloatingLook(b, Look());
        b.SetIcon(IconPath(iconFile));
        b.SetIconSize(diameter / 2, diameter / 2);
        b.SetIconSpacing(0);
        b.SetUseIconAsMask(IconDrawnAsMask(iconFile));   // line art in the theme's ink
        b.SetTooltip(tooltip);
        // It floats over a folder display: a click must leave the keyboard
        // in the display (see MakeToolButton).
        b.SetFocusOnClick(false);
        if (onClick) b.SetOnClick(std::move(onClick));
    }

    std::shared_ptr<UltraCanvasButton> MakeFloatingRoundButton(
            const std::string& id, const std::string& iconFile, int diameter,
            const std::string& tooltip, std::function<void()> onClick) {
        auto b = std::make_shared<UltraCanvasButton>(
                id, 0, 0, static_cast<float>(diameter),
                static_cast<float>(diameter), "");
        StyleFloatingRoundButton(*b, iconFile, diameter, tooltip, std::move(onClick));
        Remember(b, LookKind::FloatingButton);
        return b;
    }

    // A floating round button that keeps to the bottom-left corner of a
    // folder display's file area: `inset` from its left edge, and `inset`
    // above the display's own strips along its bottom edge (the selection
    // info bar, the hidden-items notice) rather than over them. Those strips
    // come and go with the folder and the Display > Info-Bar switch without
    // telling anybody, so the button checks where they end each time it is
    // painted - the way an anchored UltraCanvasBadge follows its anchor -
    // and its layout insets are kept in step so the next layout pass agrees.
    // It is the display's sibling in the same page.
    class FileAreaCornerButton : public UltraCanvasButton {
    public:
        FileAreaCornerButton(const std::string& id, int diameter, int inset,
                             std::weak_ptr<UltraCanvasFilerWidget> display)
            : UltraCanvasButton(id, 0, 0, static_cast<float>(diameter),
                                static_cast<float>(diameter), ""),
              diameter(static_cast<float>(diameter)),
              inset(static_cast<float>(inset)),
              display(std::move(display)) {
            layoutItem.SetPositionType(CSSLayout::PositionType::Absolute)
                      .SetPositionInsets(CSSLayout::Position{
                              CSSLayout::Dimension::Auto(),                       // top
                              CSSLayout::Dimension::Auto(),                       // right
                              CSSLayout::Dimension::Px(static_cast<float>(inset)),   // bottom
                              CSSLayout::Dimension::Px(static_cast<float>(inset))}); // left
        }

        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
            KeepToCorner();
            UltraCanvasButton::Render(ctx, dirtyRect);
        }

    private:
        void KeepToCorner() {
            std::shared_ptr<UltraCanvasFilerWidget> filer = display.lock();
            if (!filer) return;
            const float bottom = inset + static_cast<float>(filer->GetBottomStripsHeight());
            if (layoutItem.position && layoutItem.position->bottom.value != bottom)
                layoutItem.position->bottom = CSSLayout::Dimension::Px(bottom);
            const Rect2Df area = filer->GetBounds();
            const float x = area.x + inset;
            const float y = area.y + area.height - bottom - diameter;
            if (std::abs(x - GetX()) > 0.5f || std::abs(y - GetY()) > 0.5f) {
                SetBounds(x, y, diameter, diameter);
                // This frame may already have been placed where the button
                // was; the next one has it where it is.
                InvalidateLayout();
                RequestRedraw();
            }
        }

        float diameter;
        float inset;
        std::weak_ptr<UltraCanvasFilerWidget> display;
    };

    // Mark / unmark a toggle-style tool button (the Preview switch).
    void StyleToggleButton(const std::shared_ptr<UltraCanvasButton>& b, bool active) {
        if (!b) return;
        ApplyToggleLook(*b, active, Look());
        Remember(b, LookKind::ToggleButton, active);
    }

    // A flat tool button: no frame, the row's own background, tinted only
    // under the pointer - the look the split-view, History and Favorites
    // switches have while off. Home and Computer, the two places the row
    // goes to rather than steps through, wear it.
    void StyleFlatToolButton(const std::shared_ptr<UltraCanvasButton>& b) { StyleToggleButton(b, false); }

    // White on any colour it reaches 3:1 on, a near-black only on a light
    // one - the theme's rule for text on the accent (DeriveAccent). Not
    // "whichever measures higher": by the WCAG 2 numbers the near-black
    // wins on a mid blue such as #0078D7 or a little lighter, yet dark
    // text on a saturated blue is the pairing that reads worst.
    Color InkOn(const Color& ground) {
        return UltraCanvasTheme::Contrast(ground, Colors::White) >= 3.0 ? Colors::White : Color(32, 32, 36, 255);
    }

    // The path bar: the arrow shape in the colours of Settings > Display >
    // Path bar - the folders on the way (#D0D2D4 by default) and the folder
    // shown (#0078D7, white on it), as the arrow bar was before it took the
    // theme's grey and soft accent. The text on each is white or dark,
    // whichever reads. Under a dark theme the default light grey would glare
    // on the dark row, so the folders keep the theme's raised grey there
    // unless a colour of the user's own was chosen; the seam between two
    // segments is the row's ground in either look. ApplyLook sets it again on
    // a theme change - the bar does not follow the theme by itself.
    BreadcrumbStyle MakePathBreadcrumbStyle(const Color& folderColor, const Color& currentColor) {
        const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
        BreadcrumbStyle s = BreadcrumbStyle::FromTheme(theme, BreadcrumbStyle::Arrow());
        if (!theme.highContrast) {
            const bool themedFolders = theme.dark && folderColor == UltraFilerSettings::kDefaultPathBarFolderColor;
            if (!themedFolders) {
                s.itemBackgroundColor = folderColor;
                s.itemTextColor = InkOn(folderColor);
            }
            s.currentItemBackgroundColor = currentColor;
            s.currentItemTextColor = InkOn(currentColor);
            s.separatorColor = theme.roles.ground;
        }
        s.overflowMode = BreadcrumbOverflowMode::Collapse;
        s.keepFirstItemOnCollapse = true;
        s.minVisibleAfterCollapse = 2;
        s.arrowSize = 8;
        s.itemPaddingHorizontal = 9;
        s.itemPaddingVertical = 4;
        s.fontStyle.fontSize = UiFontSize();
        return s;
    }

    // The icons of ours that are one-colour line art - a black outline with
    // no colours of their own. Drawn as they are, they stay black on a dark
    // theme; the tree and the file displays draw them in the theme's ink
    // instead (TreeNodeIcon::drawnInTextColor, folderIconIsLineArt). An icon
    // the user set on a folder is never one of these, so it keeps its colours.
    bool IsLineArtIcon(const std::string& iconPath) {
        // Resolved once: the file displays ask for every folder they paint.
        static const std::vector<std::string> lineArt = [] {
            std::vector<std::string> paths;
            for (const char* file : {"cloud.svg", "network.svg", "server.svg", "ftp.svg",
                                     "computer.svg", "menu/phone.svg", "ram-chip.svg"})
                paths.push_back(IconPath(file));
            return paths;
        }();
        return std::find(lineArt.begin(), lineArt.end(), iconPath) != lineArt.end();
    }

    // A tree row's 16 px icon, drawn in the row's text colour when it is
    // line art.
    TreeNodeIcon TreeIcon(const std::string& iconPath) {
        TreeNodeIcon icon(iconPath, 16, 16);
        icon.drawnInTextColor = IsLineArtIcon(iconPath);
        return icon;
    }

    TreeNodeData MakeFolderNodeData(const std::string& nodeId, const std::string& label,
                                    const std::string& iconFile) {
        TreeNodeData data;
        data.nodeId = nodeId;
        data.text = label;
        data.leftIcon = TreeIcon(IconPath(iconFile));
        return data;
    }

    // A drive's size, always with one decimal ("56.9 GB", "252.0 GB"), the
    // way the person's formats write it.
    std::string VolumeBytesText(uint64_t bytes) {
        return UltraLocalisation::FormatFileSize(bytes, 1);
    }

    // The home folder's name in the tree, on the tabs and on the Computer
    // page. In a context of its own: "Home" alone is a home page in many
    // languages' catalogues.
    std::string HomeFolderName() { return TrC("folder", "Home"); }

    // What the tab bar calls a folder. The home folder is "Home", not the
    // account name the folder happens to be named after: a tab says which
    // folder it holds, and "Home" is what the tree row, the Computer page's
    // tile and every command that leads there already call it.
    std::string TabTitleForPath(const std::string& path) {
        if (IsUserHomeDir(path)) return HomeFolderName();
        const std::string name = PathToUtf8(PathFromUtf8(path).filename());
        return name.empty() ? (path.empty() ? Tr("New tab") : path) : name;
    }

    // The icon of that tab, "" for a tab that carries none. The home folder
    // has its own - it is also the one tab whose title is not the folder's own
    // name, so it needs the mark the tree and the Computer page put on it.
    //
    // The well-known user folders lend theirs to everything *inside* them as
    // well: a tab deep in Downloads still says which of the user's places it
    // is in, which is the whole use of a mark on a tab. The nearest one wins,
    // so a Pictures folder kept inside Documents shows the pictures icon. They
    // are the icons the folder tree and the file display already draw for
    // those folders (UserFolderIconFile), so the tab agrees with both.
    //
    // The home folder does not lend its icon downwards - everything the user
    // has is under it, and an icon every tab carries marks nothing.
    std::string TabIconForPath(const std::string& path) {
        if (IsUserHomeDir(path)) return IconPath("home-user.svg");
        for (fs::path folder = PathFromUtf8(path).lexically_normal(); !folder.empty(); ) {
            const std::string icon = WellKnownFolderIconFile(PathToUtf8(folder));
            if (!icon.empty()) return IconPath(icon);
            const fs::path parent = folder.parent_path();
            if (parent == folder) break;   // the root is its own parent
            folder = parent;
        }
        return {};
    }

    // ===== HISTORY =====

    // Tab captions of the History view, in HistoryTab order.
    std::string HistoryTabTitle(int index) {
        switch (index) {
            case 0:  return Tr("Files");
            case 1:  return Tr("Folders");
            default: return Tr("Apps");
        }
    }
    // The recorded list behind each of the History view's pages.
    constexpr FilerHistoryKind kHistoryKinds[] = {
        FilerHistoryKind::File, FilerHistoryKind::Folder, FilerHistoryKind::App};
    // Least time between two looks at the system's recent files made because
    // the window came to the front: switching between two windows is not a
    // new question every time.
    constexpr std::chrono::seconds kHistoryReadInterval{10};

    // Does this entry belong in the History view's Apps tab rather than its
    // Files tab? The widget's Executable category answers for every format it
    // knows - and answers it correctly now that libraries have a category of
    // their own, so a .so no longer counts as something the user launches.
    // The list below is what it cannot answer: formats the widget's table
    // does not carry (.com, .bat, .apk, .snap) and, on the Unixes, a plain
    // executable with no extension at all, where the execute bit decides.
    // A macOS application bundle: a directory on disk that the file display
    // launches rather than enters - the same rule the widget applies on
    // activation (UltraCanvasFilerWidget, isBundle + Executable). macOS only,
    // as there: everywhere else - iOS included, where an app starts no other
    // - a Mac application is a folder to look into.
    bool IsLaunchableBundle(const FilerEntry& e) {
#if defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
        return e.isDirectory && e.isBundle &&
               e.category == FilerFileCategory::Executable;
#else
        (void)e;
        return false;
#endif
    }

    // The same question for a path alone - a pin read back from the
    // favorites file, with no FilerEntry behind it. Answered the way the
    // widget answers it: the name says ".app" and its Info.plist says
    // application.
    bool IsLaunchableBundlePath(const std::string& path) {
#if defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
        if (!IsApplicationBundlePath(path)) return false;
        UCAppBundle bundle;
        return ReadApplicationBundle(path, bundle) && bundle.isApplication;
#else
        (void)path;
        return false;
#endif
    }

    // The extensions (lowercase, no dot) of what is started rather than
    // opened: programs, scripts the system runs, installers and packages.
    bool IsApplicationExtension(const std::string& extension) {
        static const char* const kAppExtensions[] = {
            "exe", "msi", "com", "bat", "cmd", "appimage", "desktop",
            "app", "apk", "deb", "rpm", "flatpakref", "snap", "run"};
        for (const char* ext : kAppExtensions)
            if (extension == ext) return true;
        return false;
    }

    // The same question for an entry of the system's own recent-files list
    // (UltraFilerSystemRecents.h): a path with no FilerEntry behind it, asked
    // on a worker thread. Answered by the name - a bundle that is an
    // application, one of the extensions above - and on the Unixes by the
    // execute bit of a file with no extension. Not on Windows, where every
    // file reads as executable and a "LICENSE" would be filed as a program.
    bool IsApplicationPath(const std::string& path, bool isDirectory) {
        if (isDirectory) return IsLaunchableBundlePath(path);
        std::string extension = PathToUtf8(PathFromUtf8(path).extension());
        if (!extension.empty() && extension.front() == '.') extension.erase(0, 1);
        for (char& c : extension)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (IsApplicationExtension(extension)) return true;
#if defined(_WIN32) || defined(_WIN64)
        return false;
#else
        if (!extension.empty()) return false;
        std::error_code ec;
        const fs::perms p = fs::status(UltraCanvas::PathFromUtf8(path), ec).permissions();
        if (ec) return false;
        return (p & (fs::perms::owner_exec | fs::perms::group_exec |
                     fs::perms::others_exec)) != fs::perms::none;
#endif
    }

    bool IsApplicationEntry(const FilerEntry& e) {
        if (IsLaunchableBundle(e)) return true;
        if (e.isDirectory) return false;
        // A Windows shortcut is whatever it points at: one to a program
        // belongs in the Applications list (that is what a Start-Menu entry
        // is), one to a document does not.
        if (e.isShortcut) return e.category == FilerFileCategory::Executable;
        if (e.category == FilerFileCategory::Executable) return true;
        if (IsApplicationExtension(e.extension)) return true;
        if (!e.extension.empty()) return false;
        std::error_code ec;
        const fs::perms p = fs::status(UltraCanvas::PathFromUtf8(e.path), ec).permissions();
        if (ec) return false;
        return (p & (fs::perms::owner_exec | fs::perms::group_exec |
                     fs::perms::others_exec)) != fs::perms::none;
    }

    // The lists behind the Favorites view's tabs, in tab order.
    constexpr FilerFavoriteKind kFavoritesPageKinds[] = {
        FilerFavoriteKind::File, FilerFavoriteKind::Folder, FilerFavoriteKind::App};

    // The favorites list (= Favorites tab) an entry belongs to when pinned.
    // An application bundle is an application here, not the folder it is on
    // disk - it was pinned under Folders, and its tile there opened the
    // folder holding it instead of being one of the user's apps.
    FilerFavoriteKind FavoriteKindOf(const FilerEntry& e) {
        return IsLaunchableBundle(e) ? FilerFavoriteKind::App
                : e.isDirectory ? FilerFavoriteKind::Folder
                : IsApplicationEntry(e) ? FilerFavoriteKind::App
                                        : FilerFavoriteKind::File;
    }

    // The same for a folder tree row, which knows only its path. The tree
    // lists every directory - an application bundle on macOS included - and
    // its "Pin > To Favorites" filed that one under Folders, where the file
    // display's Pin now looks for it under Apps.
    FilerFavoriteKind FavoriteKindOfFolderPath(const std::string& path) {
        return IsLaunchableBundlePath(path) ? FilerFavoriteKind::App
                                            : FilerFavoriteKind::Folder;
    }

    // Whether an entry can go into the folder tree's "Pinned" section. Only a
    // folder can - and an application bundle is not one there: as a tree row
    // it was a brown folder whose click opened the inside of the bundle.
    bool CanPinToTree(const FilerEntry& e) {
        return e.isDirectory && !IsLaunchableBundle(e);
    }

    // Is `path` equal to `folder` or somewhere below it?
    bool IsPathInside(const std::string& path, const std::string& folder) {
        if (folder.empty() || path.size() < folder.size()) return false;
        if (path.compare(0, folder.size(), folder) != 0) return false;
        return path.size() == folder.size() || path[folder.size()] == '/' ||
               path[folder.size()] == '\\' ||
               folder.back() == '/' || folder.back() == '\\';
    }

    // `text` made safe for a markup label: the five characters Pango reads.
    std::string EscapeStatusMarkup(const std::string& text) {
        std::string out;
        out.reserve(text.size());
        for (char c : text) {
            switch (c) {
                case '&':  out += "&amp;"; break;
                case '<':  out += "&lt;"; break;
                case '>':  out += "&gt;"; break;
                case '"':  out += "&quot;"; break;
                case '\'': out += "&#39;"; break;
                default:   out += c;
            }
        }
        return out;
    }

    // The status bar's left line: `primary` in bold, `secondary` after it in
    // the quieter grey - the way the file display's info bar drew them. The
    // grey is the theme's (FilerLook::statusQuiet): a fixed one is lost on
    // the dark well.
    std::string StatusInfoMarkup(const std::string& primary,
                                 const std::string& secondary) {
        std::string markup;
        if (!primary.empty()) markup = "<b>" + EscapeStatusMarkup(primary) + "</b>";
        if (!secondary.empty()) {
            markup += "<span foreground=\"" + Look().statusQuiet.ToHexString() + "\">";
            if (!primary.empty()) markup += "  ·  ";
            markup += EscapeStatusMarkup(secondary) + "</span>";
        }
        return markup;
    }

    // "12 items    |    1 item selected (3.4 MB)" for a filer's current
    // display — the status bar text of both the folder and the History views.
    std::string DescribeFilerContent(const UltraCanvasFilerWidget* f) {
        const size_t total = f->GetEntries().size();
        std::string text = TrN("{n} item", "{n} items", static_cast<long long>(total));
        const std::vector<FilerEntry> sel = f->GetSelectedEntries();
        if (!sel.empty()) {
            uint64_t bytes = 0;
            for (const FilerEntry& e : sel)
                if (!e.isDirectory) bytes += e.size;
            text += "    |    " + TrN("{n} item selected", "{n} items selected",
                                      static_cast<long long>(sel.size()));
            // The widget's own formatting, so the status bar and the info bar
            // under the files never round one selection two ways.
            if (bytes > 0)
                text += " (" + UltraCanvasFilerWidget::FormatSizeText(bytes) + ")";
        }
        return text;
    }

    // Extract and Run's folders on a RAM disc. A dot name, so that browsing
    // the disc on Linux and macOS does not show them.
    std::string RamDiscRunRoot(const std::string& mountPath) {
        return PathToUtf8(PathFromUtf8(mountPath) / ".UltraFiler-Run");
    }

    // Where a program unpacked by Extract and Run goes: a RAM disc when one
    // is mounted with room for the whole archive and some to spare - the
    // unpacking then never touches the disk, and nothing of it is left there
    // - else the widget's default, the temporary folder. The Windows stand-in
    // disc (a folder in %TEMP%) is not memory, and is passed over. An archive
    // whose size is unknown goes to the temporary folder, which is not
    // filled up by a surprise.
    std::string ChooseArchiveRunRoot(uint64_t bytesNeeded) {
        if (bytesNeeded == 0 || !UltraFilerRamDisks::Available()) return std::string();
        const uint64_t wanted = bytesNeeded + bytesNeeded / 10 + (16ull << 20);
        std::string best;
        uintmax_t bestFree = 0;
        for (const auto& disc : UltraFilerRamDisks::List()) {
            if (!disc.trueRam) continue;
            std::error_code ec;
            const fs::space_info space = fs::space(PathFromUtf8(disc.mountPath), ec);
            if (ec || space.available < wanted || space.available <= bestFree) continue;
            bestFree = space.available;
            best = RamDiscRunRoot(disc.mountPath);
        }
        return best;
    }

    // The preview's zoom keys. Both the key code and the character are read,
    // because the platforms differ on which of the two carries a shifted
    // symbol such as "+" - and "+" is its own key on some layouts, Shift+"="
    // on others, and on the numeric keypad on all of them.
    enum class PreviewZoomKey { NoKey, In, Out, Fit };

    PreviewZoomKey PreviewZoomKeyOf(const UCEvent& e) {
        switch (e.virtualKey) {
            case UCKeys::Plus: case UCKeys::Equal: case UCKeys::NumPadPlus:
                return PreviewZoomKey::In;
            case UCKeys::Minus: case UCKeys::Underscore: case UCKeys::NumPadMinus:
                return PreviewZoomKey::Out;
            case UCKeys::Key0: case UCKeys::NumPad0:
                return PreviewZoomKey::Fit;
            default: break;
        }
        switch (e.character) {
            case '+': case '=': return PreviewZoomKey::In;
            case '-': case '_': return PreviewZoomKey::Out;
            case '0':           return PreviewZoomKey::Fit;
            default:            return PreviewZoomKey::NoKey;
        }
    }

    // The characters a focused preview zooms with on its own: + / - step, 0
    // fits, 1 shows the actual size (the image surface and the PDF view).
    bool IsPreviewZoomCharacter(char32_t c) {
        return c == '+' || c == '=' || c == '-' || c == '_' || c == '0' || c == '1';
    }

} // namespace

// ===== INITIALIZATION =====

UltraFilerWindow::~UltraFilerWindow() {
    if (themeHandler) UltraCanvasTheme::RemoveChangeHandler(themeHandler);
    // First: its callback captures the window, and Stop() joins, so after this
    // no mount notification can reach a window that is being destroyed.
    volumeMonitor.Stop();
    deviceMonitor.Stop();       // the same, for phones and cameras
    probeAlive->store(false);   // neutralize queued cross-thread tree updates
    if (window) window->onWindowFocus = nullptr;   // it reads the History lists again
    CancelFolderPreviewTimer(); // its callback captures `this`
    CancelPreviewReloadTimer(); // and so does this one's
    ClearTransferNote();        // and the status note's
    StopSubfolderSearch();
    ReapSearchWorkers(true);    // now the search threads are waited for
    exportWindows.clear();      // each joins the walk building its text
    StopSubfolderProbeWorker();
    // Short - one question to the system - and its callback is already
    // neutralised by the flag above.
    if (ramDiskProbeWorker.joinable()) ramDiskProbeWorker.join();
    if (ramDiskFactsWorker.joinable()) ramDiskFactsWorker.join();
    if (driveListWorker.joinable()) driveListWorker.join();
    if (deviceListWorker.joinable()) deviceListWorker.join();
    // A removal waits for the system to write out the drive; its answer is
    // neutralised by the flag above, but its thread is ours.
    if (safeRemoveWorker.joinable()) safeRemoveWorker.join();
    // A network list can be waiting out a computer that does not answer;
    // its answer is neutralised by the flag above, but its thread is ours.
    if (networkWorker.joinable()) networkWorker.join();
    StopCloudStorageDiscovery();
    // Its worker posts into this window, so it has to be joined here like the
    // others - and before the widgets its callback touches are destroyed. The
    // callback is dropped first: Stop() joins the worker, but a listing it
    // had already posted is queued on the UI thread and cannot be recalled.
    if (remoteDrives) {
        remoteDrives->onListingArrived = nullptr;
        remoteDrives->onActivityChanged = nullptr;
        remoteDrives->onPreviewCopyReady = nullptr;
        remoteDrives->onConnectionLogChanged = nullptr;
        remoteDrives->Stop();
    }
    // Its callback captures the window. A display still retiring is
    // destroyed with the window, waiting for its workers as before.
    if (retiredReapTimer != InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance())
            app->StopTimer(retiredReapTimer);
        retiredReapTimer = InvalidTimerId;
    }
    StopTreeFetchTimer();   // its callback captures the window too
    // The log window lives on its own, but its Clear button calls back here.
    if (connectionLogRefreshTimer != InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance())
            app->StopTimer(connectionLogRefreshTimer);
        connectionLogRefreshTimer = InvalidTimerId;
    }
    if (auto logWindow = connectionLogWindow.lock()) {
        logWindow->onClear = nullptr;
        logWindow->Close();
    }
    StopVolumeSpaceQuery();
}

bool UltraFilerWindow::Initialize(const std::string& startFolder) {
    WindowConfig config;
    config.title = "UltraFiler " ULTRAFILER_VERSION;
    config.width = 1280;
    config.height = 800;
    config.resizable = true;
    config.type = WindowType::Standard;

    // The persisted settings (the preview's transparent-image backdrop, the
    // tree, the tabs ...) are read before anything is built: Display >
    // Display mode decides the theme, and the window and every surface
    // below take their colours from it as they are made. ApplySettings,
    // further down, pushes the rest onto the widgets once they exist.
    settings.Load();
    ApplyDisplayMode();

    window = CreateWindow(config);
    if (!window || !window->IsCreated()) return false;
    // Quitting stops the remote drives' uploads and downloads: asked first.
    window->onWindowClosing = [this]() { return AllowCloseDuringTransfers(); };

    // Whether this system can make RAM discs, and which are mounted: asked
    // on a worker, since the first question launches a shell on Windows and
    // macOS. The sweep of Extract and Run's leftover folders rides on it.
    StartRamDiskProbe();

    window->layout.SetFlexColumn()
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetBackgroundColor(Look().ground);

    // Esc leaves the History or Favorites view, and otherwise closes the media preview,
    // wherever the keyboard focus sits (the filer usually holds it after the
    // click that selected the file). The filter steps back while another
    // interaction claims the key: an open popup / menu, a filer's inline
    // rename, item drag or compress dialog, and the search field.
    window->InstallEventFilter("ufl-preview-escape",
            [this](const UCEvent& e) -> bool {
        if (e.virtualKey != UCKeys::Escape) return false;
        if (window->GetActivePopupElement()) return false;
        if (window->GetFocusedElement() == searchInput.get()) return false;
        if (historyShown) {
            UltraCanvasFilerWidget* hf = ActiveHistoryFiler();
            if (hf && hf->WantsEscapeKey()) return false;
            if (previewShown && previewShowsFolder && folderPreview &&
                folderPreview->WantsEscapeKey()) return false;
            SetHistoryVisible(false);
            return true;
        }
        if (favoritesShown) {
            UltraCanvasFilerWidget* ff = ActiveFavoritesFiler();
            if (ff && ff->WantsEscapeKey()) return false;
            if (previewShown && previewShowsFolder && folderPreview &&
                folderPreview->WantsEscapeKey()) return false;
            SetFavoritesVisible(false);
            return true;
        }
        if (computerShown) {
            // The folder tiles keep their own cancel key (a drag, a rename).
            if (computerFolders && computerFolders->WantsEscapeKey()) return false;
            SetComputerPageVisible(false);
            return true;
        }
        if (filer && filer->WantsEscapeKey()) return false;
        // A tree docked into a split-view pane is the most transient thing
        // on screen: it goes before the preview does.
        if (splitViewShown && treeDockShown) {
            SetTreeDockVisible(false, treeDockSide);
            return true;
        }
        if (!previewShown) return false;
        // The folder preview's own interactions (a rename, a drag) keep
        // their cancel key too.
        if (previewShowsFolder && folderPreview && folderPreview->WantsEscapeKey())
            return false;
        SetPreviewEnabled(false);
        return true;
    }, { UCEventType::KeyDown });

    // The first click of a double-click on a picture brings the preview pane
    // up, and the files move together to make room for it: the second click
    // lands on another file, between two, or on the pane. What it means is
    // the file the first one chose.
    window->InstallEventFilter("ufl-preview-double-click",
            [this](const UCEvent& e) -> bool {
        if (e.button != UCMouseButton::Left || previewClickPath.empty()) return false;
        const std::string path = std::move(previewClickPath);
        previewClickPath.clear();
        if (std::chrono::steady_clock::now() - previewClickTime > std::chrono::seconds(1) ||
            std::abs(e.pointerWindow.x - previewClickAt.x) > kDoubleClickReach ||
            std::abs(e.pointerWindow.y - previewClickAt.y) > kDoubleClickReach) return false;
        const FilerEntry* selected = SingleSelectedEntry();
        return selected && selected->path == path && PreviewSourceFiler()->ActivateSelectedEntry();
    }, { UCEventType::MouseDoubleClick });

    // Split view: the pane the mouse goes down in becomes the active display
    // - its header, its breadcrumb, its docked tree and its display alike -
    // and a click on the tab strip means the left-hand one. A click into a
    // popup (a breadcrumb dropdown, a context menu) changes nothing: the
    // menu may well hang over the other pane, and what it does belongs to
    // the pane it was opened from. The filter only observes; the click goes
    // on to whatever was clicked.
    window->InstallEventFilter("ufl-split-activate",
            [this](const UCEvent& e) -> bool {
        if (!splitViewShown || !rightPane || !filerPane) return false;
        if (window->GetActivePopupElement()) return false;
        const Point2Df p(static_cast<float>(e.pointerWindow.x),
                         static_cast<float>(e.pointerWindow.y));
        if (rightPane->GetBoundsInWindow().Contains(p)) {
            ActivateSplitSide(SplitSide::Right);
        } else if (filerPane->GetBoundsInWindow().Contains(p) ||
                   (tabbedContainer && tabbedContainer->GetBoundsInWindow().Contains(p))) {
            ActivateSplitSide(SplitSide::Left);
        }
        return false;
    }, { UCEventType::MouseDown });

    // A letter typed anywhere in the window — outside a text field — walks
    // the visible folder listing Explorer-style: the first entry starting
    // with it, then, on the same letter again, the next such entry (the
    // filer's type-ahead). This routes the key to the visible filer while
    // the keyboard focus sits on some other control; the filer handles its
    // own keys when it is focused itself.
    window->InstallEventFilter("ufl-typeahead",
            [this](const UCEvent& e) -> bool {
        if (e.ctrl || e.alt || e.meta) return false;
        if (e.character <= 32 ||
            static_cast<unsigned char>(e.character) >= 127) return false;
        if (window->GetActivePopupElement()) return false;
        UltraCanvasUIElement* focused = window->GetFocusedElement();
        // Text entry keeps its characters (the search field, a rename
        // editor, a dialog's name field, ...), and a focused filer — the
        // folder display, the folder preview, a History page — handles its
        // own type-ahead in its OnEvent.
        if (dynamic_cast<UltraCanvasTextInput*>(focused)) return false;
        if (dynamic_cast<UltraCanvasFilerWidget*>(focused)) return false;
        // A preview that was clicked into zooms with + / - / 0 / 1: those
        // stay its own, or "1" would jump to a file called "1.pdf" instead
        // of showing the page at its actual size.
        if (IsPreviewZoomCharacter(e.character) && PreviewZooms() && PreviewHasKeyboard())
            return false;
        UltraCanvasFilerWidget* f = VisibleFiler();
        if (!f) return false;
        if (f->WantsEscapeKey()) return false;  // rename / drag / dialog run
        return f->SelectNextEntryStartingWith(e.character);
    }, { UCEventType::KeyDown });

    // Ctrl+L: Extras > Open location > Enter location…, wherever the focus
    // is - the key a browser and Explorer use to go to a typed address.
    window->InstallEventFilter("ufl-open-location",
            [this](const UCEvent& e) -> bool {
        if (!e.ctrl || e.alt || e.shift || e.virtualKey != UCKeys::L) return false;
        if (window->GetActivePopupElement()) return false;
        PromptForLocation();
        return true;
    }, { UCEventType::KeyDown });

    // Ctrl++ / Ctrl+- / Ctrl+0 (Cmd on a Mac) zoom the previewed file in,
    // out and back to its fit, wherever the focus is - the keys a browser and
    // a PDF reader zoom with. The focus stays in the file display after the
    // click that selected the file, so the preview's own + / - / 0 reach it
    // only once it has been clicked into. Left alone while nothing that
    // zooms is previewed, and while a menu or a text field has the keyboard.
    window->InstallEventFilter("ufl-preview-zoom",
            [this](const UCEvent& e) -> bool {
        if (!(e.ctrl || e.meta) || e.alt) return false;
        const PreviewZoomKey key = PreviewZoomKeyOf(e);
        if (key == PreviewZoomKey::NoKey || !PreviewZooms()) return false;
        if (window->GetActivePopupElement()) return false;
        if (dynamic_cast<UltraCanvasTextInput*>(window->GetFocusedElement())) return false;
        switch (key) {
            case PreviewZoomKey::In:  preview->ZoomIn();    break;
            case PreviewZoomKey::Out: preview->ZoomOut();   break;
            case PreviewZoomKey::Fit: preview->ZoomToFit(); break;
            case PreviewZoomKey::NoKey: break;
        }
        return true;
    }, { UCEventType::KeyDown });

    preview = CreateMediaViewer("ufl-preview", 0, 0, 0, 0);
    // The pane is added / removed as the selection changes; the viewer must
    // not steal the keyboard focus from the filer on every appearance.
    preview->SetGrabFocusOnAttach(false);
    // The filer provides the navigation; the preview shows only the media
    // (no breadcrumb / toolbar rows above the image).
    preview->SetTopBarsVisible(false);
    // A file iCloud had not put on the device came while the pane showed
    // it, or was browsed to in it: the display that lists its folder lists
    // it again, as the file it now is (its cloud mark gone), and the pane
    // does not take its arrival for a change to reopen it for.
    preview->onFileDownloaded = [this](const std::string& path) {
        if (path == previewOpenedPath) previewOpenedStamp = StampFile(path);
        const std::string folder = PathToUtf8(PathFromUtf8(path).parent_path());
        for (UltraCanvasFilerWidget* display : {PreviewSourceFiler(), filer.get()}) {
            if (display && IsPathInside(folder, display->GetPath()) &&
                IsPathInside(display->GetPath(), folder)) {
                display->Refresh();
                break;
            }
        }
    };
    // Picking a backdrop colour from the strip under a transparent image is a
    // setting like any other: it is kept, so the next preview opens with it.
    preview->onTransparentBackgroundChanged =
            [this](TransparentImageBackground mode, const Color& color) {
        settings.previewAutoBackground = (mode == TransparentImageBackground::Auto);
        settings.previewCheckeredBackground =
                (mode == TransparentImageBackground::Checkered);
        // Auto reports the colour it picked for this file, which is no
        // preference: the last colour chosen stays the one kept.
        if (mode == TransparentImageBackground::SolidColor)
            settings.previewTransparentColor = color;
        settings.Save();
    };

    // Folder preview: clicking a folder in the file display shows that
    // folder's content in the same detail pane a file shows its media in —
    // a second filer widget in small-thumbnail mode. It is for looking, so
    // the hover icon menu stays off (the context menu still offers
    // everything); activating a file in it opens that file with the OS
    // default application, and a subfolder opened in it takes the whole
    // window one level down (OpenFolderFromPreview): the folder display
    // moves to the folder the pane showed and the pane to the subfolder.
    folderPreview = CreateFilerWidget("ufl-folder-preview", 0, 0, 0, 0);
    // Selecting a folder on a remote drive previews it like a local one;
    // without this the pane would ask the local filesystem and show nothing.
    WireRemoteDriveHooks(folderPreview.get());
    // Created before settings.Load(); ApplySettings() right after it applies
    // the Display > Home folder mode here.
    FilerStyle folderPreviewStyle = folderPreview->GetStyle();
    folderPreviewStyle.fontSize = UiFontSize();
    folderPreviewStyle.smallFontSize = UiFontSize();
    folderPreviewStyle.folderIconScale = 0.7f;
    folderPreview->SetStyle(folderPreviewStyle);
    // The theme's colours over this shape, as the tabs' displays: the style
    // set by hand had stopped the following, so the pane kept the light look
    folderPreview->SetFollowTheme(true);
    folderPreview->SetViewType(FilerViewType::ThumbnailsSmall);
    folderPreview->SetHoverIconMenuEnabled(false);
    // The pane is narrow; prefetching every subfolder of a merely previewed
    // folder is disk work the user rarely follows up on.
    folderPreview->SetFolderPrefetchEnabled(false);
    folderPreview->SetActivateOpensWithDefaultApp(true);
    // A double-click in the pane opens the file with the system's program -
    // except a picture, audio file or video, which goes to UltraViewer the
    // way it does in the main display (Settings > Handling > Opening files;
    // a drawing program's own document goes to that program there, and so
    // here).
    // An installed onFileActivated takes over from the widget's own launch,
    // so the rest is handed back to it - a macOS application bundle (a
    // directory the widget activates rather than enters) included.
    folderPreview->onFileActivated = [this](const FilerEntry& entry) {
        if (OpenInUltraViewer(entry)) return;
        if (folderPreview) folderPreview->OpenEntryWithOS(entry);
    };
    // A folder opened in the pane is a step of the whole window, not of the
    // pane alone: left to itself the pane moved on while the folder display,
    // the path bar and the folder tree stayed where they were, and nothing
    // on screen said where the pane had got to.
    folderPreview->onFolderActivated = [this](const FilerEntry& entry) {
        return OpenFolderFromPreview(entry);
    };
    // Work done through the pane's context menu (a paste, a delete, ...) is
    // work done in that folder, exactly as in the main folder display - the
    // History and the folder tree follow it the same way.
    folderPreview->onFolderModified = [this](const std::string& folder) {
        HandleFolderModified(folder, folderPreview.get());
    };
    folderPreview->onFolderChangedOnDisk = [this](const std::string& folder) {
        RefreshTreeFolder(folder);
    };
    folderPreview->onError = [this](const std::string& message) {
        if (statusLabel) statusLabel->SetText(TrF("Error: {0}", message));
    };
    WireDisplayFormatCallbacks(folderPreview.get());
    WireFolderIconProvider(folderPreview.get());
    WireFavoriteMarkProvider(folderPreview.get());
    WireTransferNotice(folderPreview.get());

    // The pane is narrow, so it carries the one way out of it: a round button
    // floating over the middle of its left edge that moves the folder it
    // shows into the folder display, where the whole width is available. It
    // belongs to the folder preview and travels with it - AttachFolderPreview
    // / DetachFolderPreview put the two into the detail pane and take them
    // out together, so a previewed FILE never shows it.
    folderPreviewPromoteButton = MakeFloatingRoundButton(
            "ufl-folder-preview-promote", "angle-left.svg", kPromoteButtonSize,
            Tr("Show this folder in the folder display"),
            [this]() { PromoteFolderPreview(); });
    // Out of the pane's flow and over its left edge: top and bottom pinned
    // with the height fixed and the margins left auto, which is what centres
    // it vertically however tall the pane is.
    folderPreviewPromoteButton->layoutItem
            .SetPositionType(CSSLayout::PositionType::Absolute)
            .SetPositionInsets(CSSLayout::Position{
                    CSSLayout::Dimension::Px(0),                          // top
                    CSSLayout::Dimension::Auto(),                         // right
                    CSSLayout::Dimension::Px(0),                          // bottom
                    CSSLayout::Dimension::Px(kPromoteButtonLeftInset)});  // left
    // It overlays the folder preview rather than hiding behind it.
    folderPreviewPromoteButton->SetZIndex(OverlayZOrder::Overlays);

    // The settings read at the top onto the widgets, and the recently used
    // files / folders / applications behind the clock button.
    ApplySettings();
    // After ApplySettings(), which puts the History limit in force: a
    // list longer than the limit allows is then trimmed as the file is read,
    // rather than after the first entry is recorded into it.
    history.Load();
    // Everything the History view shows is read now, in the background, so
    // it is there when the view first opens - and again when the window comes
    // to the front, which is when another program may have used something.
    ReadHistory(HistoryReason::ListsNeeded);
    window->onWindowFocus = [this]() {
        if (historyReadBusy || std::chrono::steady_clock::now() - historyReadAt <
                               kHistoryReadInterval) return;
        // A network drive back on the network reports nothing, so what it
        // holds of the pins, and of the History on screen, is looked for now.
        ReadHistory(historyShown ? HistoryReason::ListsNeeded : HistoryReason::WindowActivated);
        ReadPins();
    };
    favorites.Load();
    // Applications pinned before FavoriteKindOf knew them are filed under
    // Folders: move them to Apps, where the heart toggle now looks for them
    // (left where they were, they could no longer be unpinned).
    favorites.Reclassify(FilerFavoriteKind::Folder, FilerFavoriteKind::App,
                         IsLaunchableBundlePath);
    // ... and those pinned into the folder tree's "Pinned" section, which
    // holds folders only: they become Favorites > Apps rather than being
    // dropped, so nothing the user pinned is lost.
    favorites.Reclassify(FilerFavoriteKind::Tree, FilerFavoriteKind::App,
                         IsLaunchableBundlePath);
    folderViews.Load();
    // Loaded before the tree is built, so a folder the user gave an icon
    // carries it from the first frame rather than after the first repaint.
    folderIcons.Load();

    BuildTabbedContainer();

    // The tab strip is the window's top bar: the tabs name the folders, the
    // toolbars below them act on whichever one is selected.
    window->AddChild(tabbedContainer);
    window->AddChild(BuildNavigationRow());
    window->AddChild(BuildCommandBar());

    BuildFolderTree();
    BuildSplitLayout();
    BuildHistoryView();
    BuildFavoritesView();

    // Status bar under the split.
    // The status strip is a row rather than a single label now: the text on
    // the left, and on the right the bar that appears while a file is going
    // to or from a drive. The row carries the background so the whole strip
    // is one colour whether or not the bar is up.
    statusRow = CreateContainer("ufl-status-row", 0, 0, 0, 24);
    statusRow->layout.SetFlexRow()
                     .SetFlexGap(10)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    statusRow->SetBackgroundColor(Look().statusBar);
    statusRow->SetPadding(4, 10, 4, 10);
    statusRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // Left: what the display shows - the file display's own info line
    // (name, type, size, pixels, date, or the folder summary), which the
    // display no longer draws under its files. Always there: a message never
    // takes its place.
    statusInfoLabel = std::make_shared<UltraCanvasLabel>("ufl-status-info", 0, 0, 0, 16);
    statusInfoLabel->SetFontSize(UiFontSize());
    statusInfoLabel->SetTextColor(Look().inkMuted);
    statusInfoLabel->SetTextIsMarkup(true);
    statusInfoLabel->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
    statusInfoLabel->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    statusRow->AddChild(statusInfoLabel);

    // "1 of 404 selected": the folder's count, kept in sight while the line
    // on the left describes the selection.
    statusSelectionLabel = std::make_shared<UltraCanvasLabel>("ufl-status-selection", 0, 0, 0, 16);
    statusSelectionLabel->SetFontSize(UiFontSize());
    statusSelectionLabel->SetTextColor(Look().inkFaint);
    statusSelectionLabel->SetAlignment(TextAlignment::Right, VerticalAlignment::Middle);
    statusSelectionLabel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    statusRow->AddChild(statusSelectionLabel);

    // Right: what is happening - a drive's activity, a copy that ended, a
    // print or share result, an error. It stays until the next action
    // (UpdateStatusBar on the next selection, folder or refresh).
    statusLabel = std::make_shared<UltraCanvasLabel>("ufl-status", 0, 0, 0, 16);
    statusLabel->SetFontSize(UiFontSize());
    statusLabel->SetTextColor(Look().inkMuted);
    statusLabel->SetAlignment(TextAlignment::Right, VerticalAlignment::Middle);
    statusLabel->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    statusRow->AddChild(statusLabel);

    // The framework's progress bar is the gauge in LinearBar mode. At this
    // height it drops the caption and value line a dashboard gauge draws and
    // is just the bar; the words belong to the label beside it, which can say
    // far more than a number squeezed under 8 px of bar.
    //
    // Hidden until something is actually moving: an empty bar sitting in the
    // status line at all times is furniture, not information.
    statusProgress = CreateGaugeDiagramElement("ufl-status-progress", 0, 0, 160, 8);
    statusProgress->SetMode(GaugeMode::LinearBar);
    statusProgress->SetOrientation(GaugeOrientation::Horizontal);
    statusProgress->SetMinValue(0.0);
    statusProgress->SetMaxValue(100.0);       // a percentage of the transfer
    statusProgress->SetValue(0.0);
    statusProgress->SetTitle("");             // no caption: the label is the caption
    statusProgress->SetUnit("");
    statusProgress->SetGaugeColor(Look().accent);
    statusProgress->SetTrackColor(Look().line);   // the gauge's own light track glares on dark
    statusProgress->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    statusProgress->SetVisible(false);
    statusRow->AddChild(statusProgress);

    // Beside the bar while a copy, delete, pack or unpack runs in the
    // background: opens its progress window again.
    statusShowButton = std::make_shared<UltraCanvasButton>("ufl-status-show", 0, 0, 64, 18);
    statusShowButton->SetText(Tr("Show"));
    statusShowButton->SetFontSize(UiFontSize());
    statusShowButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    statusShowButton->SetFocusOnClick(false);   // the listing keeps the keyboard
    statusShowButton->SetVisible(false);
    statusShowButton->onClick = [this]() {
        if (backgroundOpSource) backgroundOpSource->BringOperationToFront();
    };
    statusRow->AddChild(statusShowButton);

    window->AddChild(statusRow);

    std::string start = startFolder;
    std::error_code ec;
    // Resolved against the working directory while that is still the one we
    // were started in - the move below changes what a relative path means.
    if (!start.empty()) {
        fs::path absolute = fs::absolute(UltraCanvas::PathFromUtf8(start), ec);
        if (!ec) start = PathToUtf8(absolute.lexically_normal());
    }
    // A file: its folder.
    if (!start.empty() && fs::is_regular_file(UltraCanvas::PathFromUtf8(start), ec))
        start = PathToUtf8(UltraCanvas::PathFromUtf8(start).parent_path());
    if (start.empty() || !fs::is_directory(UltraCanvas::PathFromUtf8(start), ec)) start = UserHomeDir();
    if (start.empty()) start = PathToUtf8(fs::current_path(ec));

    // A process holds its working directory open, and on Windows that handle
    // alone is enough to stop the folder being renamed, replaced or deleted.
    // Starting UltraFiler by double-clicking it makes its own folder the
    // working directory, so copying a newer version over that folder fails
    // with "the folder is open in another program" for as long as it runs -
    // for a reason no file in the folder explains. Nothing here reads relative
    // paths (resources are found from the executable, settings from the home
    // folder), so the working directory moves to the home folder, which is
    // not a folder anybody replaces.
    const std::string home = UserHomeDir();
    if (!home.empty() && fs::is_directory(UltraCanvas::PathFromUtf8(home), ec)) {
        fs::current_path(home, ec);   // a refusal changes nothing but the lock
    }

    AddNewTab(start, true);

    // The split view comes back the way it was left, with the right-hand
    // display on the folder it last showed.
    if (settings.splitView) SetSplitViewVisible(true);

    // The look follows the theme from here: the elements that follow it
    // by themselves re-style as it changes, and ApplyLook brings the
    // filer's own surfaces after them (the handler runs after the
    // application's, which was installed first).
    themeHandler = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });

    for (const auto& extension : UltraCanvasAppExtensions<UltraFilerExtension>::All())
        extension->OnWindowBuilt(*this);
    return true;
}

void UltraFilerWindow::ApplyLook() {
    const FilerLook look = Look();
    if (window) window->SetBackgroundColor(look.ground);
    RestyleRemembered(look);
    if (commandBarRow) commandBarRow->SetBorderBottom(1, look.line);
    ApplyNewButtonColors();
    ApplyScanButtonColors();
    if (searchBox) {
        searchBox->SetBackgroundColor(look.panel);
        searchBox->SetBorders(1.0f, look.line, 4.0f);
    }
    if (folderTree) {
        folderTree->SetLineColor(look.inkFaint);
        folderTree->SetBackgroundColor(look.ground);
    }
    if (statusRow) statusRow->SetBackgroundColor(look.statusBar);
    // The path bars: the window's, and the split view's two (styled while
    // the right one is out of the window too)
    for (const auto& crumb : {breadcrumb, leftPaneBreadcrumb, rightPaneBreadcrumb})
        if (crumb) crumb->SetStyle(MakePathBreadcrumbStyle(settings.pathBarFolderColor, settings.pathBarCurrentColor));
    if (statusInfoLabel) statusInfoLabel->SetTextColor(look.inkMuted);
    if (statusSelectionLabel) statusSelectionLabel->SetTextColor(look.inkFaint);
    if (statusLabel) statusLabel->SetTextColor(statusNoteIsError ? look.danger : look.inkMuted);
    UpdateStatusBar();   // the left line's markup carries the quiet grey itself
    if (statusProgress) {
        statusProgress->SetGaugeColor(look.accent);
        statusProgress->SetTrackColor(look.line);
    }
    ApplyTreeColors();   // the default drive rows have a light and a dark tint
    ApplyFavoriteHighlightEverywhere();   // ... and the default favorite colour
    if (computerPane) computerPane->SetBackgroundColor(look.panel);
    // The Computer page's drive cards take their colours when they are
    // built: the ring's border and free slice, the percentage in its hole,
    // the symbol's ink, the lines under it. A dark / light switch while the
    // window is open left them in the old look - after dark to light the
    // percentage was white on the white hole. Built again from the sizes
    // already read (volumeSpaces), so nothing is measured again.
    if (!computerDriveCards.empty()) RebuildComputerDriveCards(knownVolumes);
    ApplyTabStripStyle();   // the strips' colours are the theme's
    if (splitViewShown) StyleSplitHeaders();
    if (window) window->RequestRedraw();
}

void UltraFilerWindow::ApplyNewButtonColors() {
    if (!newButton) return;
    const FilerLook look = Look();
    newButton->SetSplitSecondaryIconColors(look.ink, look.ink, look.ink, look.ink.WithAlpha(128));
    // The same quiet flat look as the primary section.
    newButton->SetSplitColors(look.button, look.ink, look.hover, look.pressed);
    newButton->SetSplitSeparator(true, look.border, 1.0f);
}

void UltraFilerWindow::ApplyScanButtonColors() {
    if (!scanButton) return;
    const FilerLook look = Look();
    // Red while it stops something, the accent while it starts it.
    if (scanButtonStops) {
        scanButton->SetColors(look.danger, look.dangerHover, look.dangerHover, look.dangerHover);
    } else {
        scanButton->SetColors(look.accent, look.accentHover, look.accentHover, look.accentHover);
    }
    scanButton->SetTextColors(look.onAccent);
}

void UltraFilerWindow::Show() {
    if (window) window->Show();
    // The first fit: the text is measured with the window's render context,
    // which is there once the window is.
    ScheduleTreeFit();
}

bool UltraFilerWindow::IsOpen() const {
    return window && window->GetState() != WindowState::Closed;
}

int UltraFilerWindow::EntryCountOf(const std::string& folder) const {
    // "/a/b/" and "/a/b" are one folder, as OpenFolders takes them.
    const auto folderKey = [](const std::string& path) {
        fs::path normal = UltraCanvas::PathFromUtf8(path).lexically_normal();
        if (!normal.has_filename() && normal != normal.root_path()) normal = normal.parent_path();
        return normal;
    };
    if (folder.empty()) return -1;
    const fs::path wanted = folderKey(folder);
    for (const auto& tab : tabStates) {
        if (!tab || !tab->filer) continue;
        const std::string& shown = tab->filer->GetPath();
        if (!shown.empty() && folderKey(shown) == wanted)
            return static_cast<int>(tab->filer->GetEntries().size());
    }
    return -1;
}

void UltraFilerWindow::OpenFolders(const std::vector<std::string>& paths) {
    // "/a/b/" and "/a/b" are one folder.
    const auto folderKey = [](const fs::path& p) {
        fs::path normal = p.lexically_normal();
        if (!normal.has_filename() && normal != normal.root_path()) normal = normal.parent_path();
        return normal;
    };
    for (const std::string& path : paths) {
        std::error_code ec;
        fs::path folder = folderKey(UltraCanvas::PathFromUtf8(path));
        if (!fs::exists(folder, ec)) continue;          // gone, or a URL: nothing to show
        std::string file;
        if (!fs::is_directory(folder, ec)) {   // a file: its folder, with the file selected
            file = PathToUtf8(folder);
            folder = folder.parent_path();
        }
        if (folder.empty() || !fs::is_directory(folder, ec)) continue;
        folder = folderKey(folder);

        // A tab that shows the folder already is switched to, not doubled.
        int existing = -1;
        for (size_t i = 0; i < tabStates.size(); ++i) {
            const auto& tab = tabStates[i];
            if (!tab || !tab->filer) continue;
            const std::string shown = tab->filer->GetPath();
            if (!shown.empty() &&
                folderKey(UltraCanvas::PathFromUtf8(shown)) == folder) {
                existing = static_cast<int>(i);
                break;
            }
        }
        if (existing >= 0) {
            ShowBrowsingView();
            tabbedContainer->SetActiveTab(existing);
        } else {
            AddNewTab(PathToUtf8(folder), true);
        }
        if (!file.empty()) ShowFileSelected(file);
    }
    if (!window) return;
    if (window->IsMinimized()) window->Restore();
    window->RaiseAndFocus();
}

// ===== EXTRAS (context menu: Print / Share / Attributes / Access) =====

void UltraFilerWindow::HandlePrint(const std::vector<FilerEntry>& targets) {
    // Pictures, drawings, PDFs, word-processing documents and decks print as
    // the Media Viewer prints them (PrintFileWithDialog); plain text goes
    // through the OS print dialog as text. Anything else is skipped with a
    // note.
    constexpr uint64_t kMaxPrintBytes = 4ull * 1024 * 1024;   // plain text
    constexpr size_t   kMaxPrintJobs  = 5;   // one dialog per file

    std::vector<FilerEntry> printable;
    size_t skipped = 0;
    for (const FilerEntry& e : targets) {
        if (e.isDirectory) continue;
        if (ClassifyPrintableFile(e.path) != PrintableFileKind::NotPrintable ||
            e.category == FilerFileCategory::Text)
            printable.push_back(e);
        else
            ++skipped;
    }
    if (printable.empty()) {
        if (statusLabel)
            statusLabel->SetText(Tr("Print: nothing printable is selected - text, pictures, drawings, "
                                    "PDFs, documents and presentations print."));
        return;
    }

    size_t printed = 0;
    std::string printedName;   // the one sent, when one was
    std::vector<FilerEntry> locked;   // protected PDFs: asked for once the rest are sent
    bool cancelled = false;
    for (size_t i = 0; i < printable.size() && i < kMaxPrintJobs && !cancelled; ++i) {
        const FilerEntry& e = printable[i];
        if (ClassifyPrintableFile(e.path) != PrintableFileKind::NotPrintable) {
            const IODeviceResult result = PrintFileWithDialog(e.path, window.get());
            if (result.success) {
                ++printed;
                printedName = e.name;
            } else if (PrintNeedsPassword(result)) {
                locked.push_back(e);
            } else if (result.code == IODeviceResultCode::Cancelled) {
                cancelled = true;   // a cancelled dialog cancels the remaining queue too
            } else if (statusLabel) {
                statusLabel->SetText(TrF("Print: \"{0}\" was not printed: {1}", e.name, result.message));
            }
            continue;
        }
        if (e.size > kMaxPrintBytes) {
            if (statusLabel)
                statusLabel->SetText(TrF("Print: \"{0}\" is too large ({1}).", e.name, FormatFileSize(e.size)));
            continue;
        }
        std::ifstream in(PathFromUtf8(e.path), std::ios::binary);
        if (!in) {
            if (statusLabel)
                statusLabel->SetText(TrF("Print: cannot read \"{0}\".", e.name));
            continue;
        }
        std::ostringstream buffer;
        buffer << in.rdbuf();
        if (!UltraCanvasNativeDialogs::ShowPrintDialog(e.name, buffer.str(),
                                                       window.get()))
            cancelled = true;
        else {
            ++printed;
            printedName = e.name;
        }
    }

    if (printed > 0 && statusLabel) {
        std::string text = printed == 1
                ? TrF("Sent \"{0}\" to the printer.", printedName)
                : TrF("Sent {0} files to the printer.", printed);
        if (printable.size() > kMaxPrintJobs)
            text += " " + TrF("First {0} of {1} only.", kMaxPrintJobs, printable.size());
        if (skipped > 0)
            text += " " + TrN("{n} item that does not print was skipped.",
                              "{n} items that do not print were skipped.", static_cast<long long>(skipped));
        statusLabel->SetText(text);
    }
    if (!cancelled) PrintProtectedFiles(std::move(locked));
}

void UltraFilerWindow::PrintProtectedFiles(std::vector<FilerEntry> queue) {
    if (queue.empty()) return;
    const FilerEntry e = queue.front();
    queue.erase(queue.begin());
    // The password dialog answers later; the dialogs belong to this window,
    // so `this` outlives them.
    PrintFileAskingForPassword(e.path, window.get(),
        [this, e, queue = std::move(queue)](const IODeviceResult& result) mutable {
            if (result.code == IODeviceResultCode::Cancelled) return;   // and the rest with it
            if (statusLabel) {
                statusLabel->SetText(result.success
                        ? TrF("Sent \"{0}\" to the printer.", e.name)
                        : TrF("Print: \"{0}\" was not printed: {1}", e.name, result.message));
            }
            PrintProtectedFiles(std::move(queue));
        });
}

void UltraFilerWindow::HandleShare(const std::vector<FilerEntry>& targets) {
    std::vector<std::string> paths;
    for (const FilerEntry& e : targets)
        if (!e.isDirectory) paths.push_back(e.path);
    if (paths.empty()) {
        if (statusLabel)
            statusLabel->SetText(Tr("Share: select files - folders cannot be "
                                 "sent as e-mail attachments."));
        return;
    }
    std::string error;
    if (!UltraFilerShare::ShareByEmail(paths, error))
        UltraCanvasAlert::Error(error, Tr("Share"), nullptr, window.get());
    else if (statusLabel)
        statusLabel->SetText(TrN("Share: handed {n} file to the e-mail composer.",
                                 "Share: handed {n} files to the e-mail composer.", static_cast<long long>(paths.size())));
}

void UltraFilerWindow::HandleAttributes(const std::vector<FilerEntry>& targets) {
    if (targets.empty()) return;
    UltraFilerPropertiesDialogs::ShowAttributes(window.get(), targets);
}

void UltraFilerWindow::HandleAccess(const std::vector<FilerEntry>& targets) {
    if (targets.empty()) return;
    UltraFilerPropertiesDialogs::ShowAccess(window.get(), targets,
            [this]() { RefreshVisibleListing(); });
}

void UltraFilerWindow::RefreshVisibleListing() {
    if (historyShown) RefreshHistoryTabs();
    else if (favoritesShown) RefreshFavoritesTabs();
    else if (filer) filer->Refresh();
}

// ===== SETTINGS =====

std::vector<UltraCanvasFilerWidget*> UltraFilerWindow::AllFilers() const {
    std::vector<UltraCanvasFilerWidget*> out;
    for (const FilerTabState* state : FolderDisplayStates())
        if (state->filer) out.push_back(state->filer.get());
    if (folderPreview) out.push_back(folderPreview.get());
    for (const auto& f : historyFilers)   if (f) out.push_back(f.get());
    for (const auto& f : favoritesFilers) if (f) out.push_back(f.get());
    if (computerFolders) out.push_back(computerFolders.get());
    return out;
}

void UltraFilerWindow::AdoptDisplayFormats(UltraCanvasFilerWidget* source) {
    if (!source || applyingDisplayFormats) return;
    settings.thumbnailKinds  = source->GetThumbnailKinds();
    settings.detailViewKinds = source->GetDetailViewKinds();
    settings.disabledThumbnailFormats  = source->GetDisabledThumbnailFormats();
    settings.disabledDetailViewFormats = source->GetDisabledDetailViewFormats();
    // The same hook reports the Display > File extensions switches.
    settings.showFileExtensions = source->AreFileExtensionsInNames();
    settings.extensionBadge     = source->GetExtensionBadge();
    // And Display > File icons.
    settings.fileIconStyle = source->GetFileIconStyle();
    // And Display > Folder previews.
    settings.folderPreviews = source->AreFolderPreviewsEnabled();
    settings.Save();
    ApplySettings();
    // An open Settings window shows the change too, instead of the tick it
    // had when it was built.
    UltraFilerSettingsDialog::SyncWithSettings();
}

bool UltraFilerWindow::IsRemotePreviewKind(const std::string& path) {
    if (!UltraCanvasMediaViewer::IsSupportedMedia(path)) return false;
    switch (UltraCanvasMediaViewer::ClassifyFile(path)) {
        case MediaKind::Image:    // bitmaps, and SVG through the image pipeline
        case MediaKind::Vector:   // DXF, CorelDRAW, EPS, ...
        case MediaKind::Document: // PDF, now shown in the PDF view rather than as a drawing
        case MediaKind::Model:    // STL, OBJ, ...
            return true;
        default:
            return false;
    }
}

bool UltraFilerWindow::CanShowInDetailView(const FilerEntry& entry) const {
    if (!UltraCanvasMediaViewer::IsSupportedMedia(entry.path)) return false;
    // On a drive the preview is a download (see UpdatePreviewPane), which is
    // worth it for a picture and not for a film or a book.
    if (IsRemoteFilerPath(entry.path) && !IsRemotePreviewKind(entry.path))
        return false;
    // Settings > Display > Detail view. Any file display answers the same -
    // they all carry the same switches - so the active tab's is used, and a
    // window without one falls back to "the viewer decides".
    return !filer || filer->DetailViewEnabledFor(entry);
}

bool UltraFilerWindow::HasRegisteredApplication(const std::string& path) {
    if (path.empty()) return false;
    // The DEFAULT application, not merely a candidate: the question every
    // caller here asks is "would opening this file start a program", and a
    // list of applications that would offer to open it is not that. On
    // Windows it is the difference between an answer and a guess - a file
    // type nothing is registered for still enumerates half the machine.
    // Served from the prewarm cache the folder scan queued, so this is a
    // cache read on the UI thread rather than an association-database parse.
    // A platform with no enumeration backend reports none, which is the right
    // answer here: nothing else will open the file, so we do.
    return FileAssociations::HasDefaultApplication(path);
}

bool UltraFilerWindow::OpenInUltraViewer(const FilerEntry& entry) {
    if (!settings.mediaOpensInUltraViewer) return false;
    if (entry.isDirectory || entry.isShortcut) return false;
    // A picture, an audio file or a video - or a drawing program's own
    // document, which is a different thing to open (UltraFilerOpenRules.h).
    const FilerMediaUse use = MediaUseOf(entry.category, entry.extension);
    if (use == FilerMediaUse::NotMedia) return false;
    // Only a file on the disk: an entry inside an archive or on a remote
    // drive is a path no other program can open - those stay with the
    // preview, which reads them itself.
    std::error_code ec;
    if (!fs::is_regular_file(UltraCanvas::PathFromUtf8(entry.path), ec) || ec)
        return false;
    // A Xara, CorelDRAW or CAD drawing, a layered image: worked on, in the
    // program this system opens it with. With "Start the registered program"
    // chosen that program comes first - the callers start it once this says
    // no - and the viewer shows the file only when nothing is registered for
    // it. The registered program is asked for only where the answer decides
    // something: it is a cache read, but one a photo has no use for.
    const bool hasProgram = use == FilerMediaUse::WorkedOn &&
                            settings.doubleClickOpensRegisteredApp &&
                            HasRegisteredApplication(entry.path);
    if (!UltraViewerTakes(use, true, settings.doubleClickOpensRegisteredApp, hasProgram))
        return false;

    std::string error;
    if (!UltraCanvasDesktopShell::LaunchProgram("UltraViewer", {entry.path}, &error)) {
        // Said once per double-click, and the file still opens the usual way,
        // so a missing UltraViewer never turns a double-click into nothing.
        if (statusLabel) statusLabel->SetText(TrF("UltraViewer could not be started: {0}", error));
        return false;
    }
    return true;
}

std::vector<MenuItemData> UltraFilerWindow::BuildOpenMenuItems(const std::vector<FilerEntry>& targets) {
    std::vector<MenuItemData> items = BuildEditorMenuItems(targets);
    if (targets.empty()) return items;
    for (const auto& extension : UltraCanvasAppExtensions<UltraFilerExtension>::All())
        extension->ExtendFileMenu(*this, targets, items);
    return items;
}

std::vector<MenuItemData> UltraFilerWindow::BuildEditorMenuItems(const std::vector<FilerEntry>& targets) {
    // Every target a file on the disk: an entry inside an archive or on a
    // remote drive is a path no other program can open.
    if (targets.empty()) return {};
    std::vector<std::string> paths;
    bool pictures = true;   // all of them raster pictures: UltraPaint
    bool drawings = true;   // all of them drawings a vector reader takes: ArtCreator
    for (const FilerEntry& entry : targets) {
        if (entry.isDirectory || entry.isShortcut) return {};
        std::error_code ec;
        if (!fs::is_regular_file(UltraCanvas::PathFromUtf8(entry.path), ec) || ec) return {};
        paths.push_back(entry.path);
        if (entry.category != FilerFileCategory::Image) pictures = false;
        // What ArtCreator opens is what the framework's vector readers read
        // (SVG, EPS, DXF, CDR, ... - whichever plug-ins this build has); a
        // raster picture is UltraPaint's even where a reader would take it.
        if (entry.category == FilerFileCategory::Image ||
            !UltraCanvasFileLoader::CanLoadVectorDocument(entry.path))
            drawings = false;
    }
    // Only where the editor can be started: installed beside UltraFiler or
    // on the PATH, or carried by the same program (MobilePC).
    auto editIn = [this, &paths](const char* program, const char* icon) -> std::vector<MenuItemData> {
        if (UltraCanvasHostedApps::IdForProgram(program).empty() &&
            UltraCanvasDesktopShell::FindProgram(program).empty())
            return {};
        const std::string name = program;
        return {MenuItemData::Action(
                TrF("Edit in {0}", name),
                NormalizePath(GetResourcesDir() + "media/appicon/" + icon),
                [this, name, paths]() {
                    std::string error;
                    if (!UltraCanvasDesktopShell::LaunchProgram(name, paths, &error) && statusLabel)
                        statusLabel->SetText(TrF("{0} could not be started: {1}", name, error));
                })};
    };
    if (pictures) return editIn("UltraPaint", "UltraPaint.png");
    if (drawings) return editIn("ArtCreator", "ArtCreator.png");
    return {};
}

void UltraFilerWindow::OpenInMediaWindow(const std::string& path) {
    if (path.empty()) return;
    // The pane and the window would otherwise both hold the file open, which
    // on Windows is what makes a later rename fail.
    if (preview) preview->CloseFile();
    // No title of our own: the window is called after the file on show, and
    // follows it as the arrow keys browse the folder.
    if (!mediaWindow.Show(path, window.get(), MediaViewerWindowOptions())) {
        UltraCanvasAlert::Error(TrF("Could not open a window for {0}", PathToUtf8(PathFromUtf8(path).filename())),
                                Tr("View"), nullptr, window.get());
    }
}

std::vector<MenuItemData> UltraFilerWindow::BuildFormatListMenuItems(
        FilerPreviewTarget target) {
    const auto page = target == FilerPreviewTarget::Thumbnails
                              ? UltraFilerSettingsDialog::Page::Thumbnails
                              : UltraFilerSettingsDialog::Page::DetailView;
    std::vector<MenuItemData> items;
    items.push_back(MenuItemData::Action(Tr("File formats…"),
            [this, page]() { OpenSettingsDialog(page); }));
    return items;
}

void UltraFilerWindow::WireDisplayFormatCallbacks(UltraCanvasFilerWidget* target) {
    if (!target) return;
    target->formatListMenuProvider = [this](FilerPreviewTarget t) {
        return BuildFormatListMenuItems(t);
    };
    target->onDisplayFormatsChanged = [this, target]() {
        AdoptDisplayFormats(target);
    };
    // And the settings themselves, right away. Every file display of the
    // window is wired through here, and they are created at very different
    // moments: the folder preview before the settings file is even read, the
    // first tab after, and the History / Favorites / Computer displays only
    // when one of those views is first opened. ApplySettings() reaches the
    // ones that exist when it runs - which at start-up is the folder preview
    // alone, since the tabs are built after it - so a display that arrives
    // later has to be given them as it is wired, or it browses with the
    // defaults until the user happens to change a setting.
    ApplyDisplaySettingsTo(target);
}

void UltraFilerWindow::ApplyDisplaySettingsTo(UltraCanvasFilerWidget* target) {
    if (!target) return;
    // The flag keeps the widgets' own change hooks from writing the setting
    // straight back while it is being pushed into them.
    const bool wasApplying = applyingDisplayFormats;
    applyingDisplayFormats = true;
    target->SetThumbnailKinds(settings.thumbnailKinds);
    target->SetDetailViewKinds(settings.detailViewKinds);
    target->SetDisabledThumbnailFormats(settings.disabledThumbnailFormats);
    target->SetDisabledDetailViewFormats(settings.disabledDetailViewFormats);
    // Display > File extensions: whether the names keep their extension, and
    // the tag the thumbnail tiles carry.
    target->SetFileExtensionsInNames(settings.showFileExtensions);
    target->SetExtensionBadge(settings.extensionBadge);
    // Display > File names: how many lines a tile caption may wrap over.
    target->SetCaptionMaxLines(settings.fileNameMaxLines);
    // Display > File icons: UltraFiler's own drawn icons, or the ones this
    // desktop draws for the type.
    target->SetFileIconStyle(settings.fileIconStyle);
    // Display > Folder previews: the first pictures inside a folder on its
    // icon.
    target->SetFolderPreviewsEnabled(settings.folderPreviews);
    applyingDisplayFormats = wasApplying;
}

void UltraFilerWindow::ApplyFileOperationSettings(UltraCanvasFilerWidget& target) {
    target.SetConfirmTrashDelete(settings.confirmTrashDelete);
    target.SetConflictPolicy(settings.conflictPolicy);
    target.SetFolderConflictPolicy(settings.folderConflictPolicy);
    target.SetProblemPolicy(settings.problemPolicy);
    target.SetProgressWindowDelay(
            static_cast<unsigned>(std::max(0, settings.progressDelaySeconds)) * 1000u);
    // Archives > TAR: how Compress packs a TAR, and what its menu's
    // tooltips say it packs with.
    target.SetTarSettings(settings.tar);
}

void UltraFilerWindow::ApplyDisplayMode() {
    UltraCanvasApplication* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    const ThemePolicy wanted =
            settings.displayMode == FilerDisplayMode::Light ? ThemePolicy::Light
          : settings.displayMode == FilerDisplayMode::Dark  ? ThemePolicy::Dark
                                                            : ThemePolicy::FollowHost;
    // Set only on a change: SetThemePolicy builds and applies the theme
    // again, and every element of the window re-styles with it.
    if (app->GetThemePolicy() != wanted) app->SetThemePolicy(wanted);
}

void UltraFilerWindow::ApplySettings() {
    // Display > Display mode first, so what follows reads the new look.
    ApplyDisplayMode();
    // Display > Tab style. The strip does not exist yet on the call during
    // start-up; BuildTabbedContainer applies the style itself then.
    ApplyTabStripStyle();
    if (preview) {
        preview->SetTransparentColor(settings.previewTransparentColor);
        preview->SetTransparentBackground(settings.previewAutoBackground
                ? TransparentImageBackground::Auto
                : settings.previewCheckeredBackground
                        ? TransparentImageBackground::Checkered
                        : TransparentImageBackground::SolidColor);
        // Display > PDF Inventory: the width of the page thumbnails beside a
        // shown PDF, either fixed or a share of the preview pane's width.
        if (settings.pdfThumbnailAbsoluteWidth)
            preview->SetPDFThumbnailWidth(settings.pdfThumbnailWidth);
        else
            preview->SetPDFThumbnailWidthFraction(
                    settings.pdfThumbnailWidthPercent / 100.0f);
        // Handling > Protected files: how long without input before the
        // preview forgets Unlock's passwords (0: only a screen lock does).
        preview->SetForgetPasswordsAfterIdle(
                std::chrono::minutes(settings.forgetPasswordsAfterMinutes));
    }
    // Handling > Drag & Drop: every tab's folder display, so the choice holds
    // for tabs that were already open when it changed. The folder preview
    // accepts drops too, so it follows the same setting. Display > Files in
    // use rides along, for the same reason and to the same displays.
    for (FilerTabState* state : FolderDisplayStates()) {
        if (!state->filer) continue;
        state->filer->SetDropOnFolderCopies(settings.dropOnFolderCopies);
        state->filer->SetDropConfirmation(settings.dropConfirmation);
        state->filer->SetTransferDialogStyle(settings.transferDialogStyle);
        state->filer->SetShowLockState(settings.showLockState);
        ApplyFileOperationSettings(*state->filer);
    }
    if (folderPreview) {
        folderPreview->SetDropOnFolderCopies(settings.dropOnFolderCopies);
        folderPreview->SetDropConfirmation(settings.dropConfirmation);
        folderPreview->SetTransferDialogStyle(settings.transferDialogStyle);
        folderPreview->SetShowLockState(settings.showLockState);
        ApplyFileOperationSettings(*folderPreview);
    }
    // Extras > Cache. The disk cache is one per process, so it is set once
    // rather than per display; how thumbnails are held in memory is each
    // display's own and only re-applied when it moved - the widget drops its
    // thumbnails when it changes, and doing that on every unrelated settings
    // change would re-decode the folder on screen for nothing.
    UltraCanvasFilerWidget::SetThumbnailDiskCacheEnabled(
            settings.thumbnailDiskCache);
    if (compressedThumbnailsApplied != settings.compressedThumbnails) {
        compressedThumbnailsApplied = settings.compressedThumbnails;
        for (FilerTabState* state : FolderDisplayStates())
            if (state->filer)
                state->filer->SetCompressedThumbnails(
                        settings.compressedThumbnails);
        if (folderPreview)
            folderPreview->SetCompressedThumbnails(settings.compressedThumbnails);
    }
    // Display > Files: only when the setting itself moved. Re-applying it on
    // every unrelated change would undo a display the user revealed by hand
    // (its Display > Hidden files entry, or the Home folder's button) the
    // next time any other setting is touched.
    if (hiddenFilesApplied != settings.showHiddenFiles) {
        hiddenFilesApplied = settings.showHiddenFiles;
        for (FilerTabState* state : FolderDisplayStates())
            if (state->filer)
                state->filer->SetShowHiddenFiles(settings.showHiddenFiles);
        if (folderPreview)
            folderPreview->SetShowHiddenFiles(settings.showHiddenFiles);
    }
    // Display > Home folder: curate the home folder's display - every tab and
    // the folder preview - or show it whole, and keep the tree's Home entry in
    // step. The widget ignores a SetCuratedHomeFolder that changes nothing, so
    // re-applying on every unrelated settings change costs no rescans.
    const bool curatedHome = settings.homeShowPredefinedOnly;
    const std::string home = UserHomeDir();
    const std::string curatedPath = curatedHome ? home : std::string();
    std::vector<std::string> curatedFolders =
            curatedHome ? HomeCurationPaths() : std::vector<std::string>();
    for (FilerTabState* state : FolderDisplayStates())
        if (state->filer)
            state->filer->SetCuratedHomeFolder(curatedPath, curatedFolders);
    if (folderPreview)
        folderPreview->SetCuratedHomeFolder(curatedPath, curatedFolders);
    if (curatedHomeActive.exchange(curatedHome) != curatedHome)
        RefreshHomeTreeChildren();
    // Display > Favorite folders: how a favorite stands out, on every display.
    ApplyFavoriteHighlightEverywhere();
    // Display > Path bar: its colours, on the window's strip and the split
    // view's two (a restyle, no rebuild)...
    for (const auto& crumb : {breadcrumb, leftPaneBreadcrumb, rightPaneBreadcrumb})
        if (crumb) crumb->SetStyle(MakePathBreadcrumbStyle(settings.pathBarFolderColor,
                                                           settings.pathBarCurrentColor));
    // ... and the strips are rebuilt only when the drive-name choice moved.
    if (pathBarVolumeNamesApplied != settings.pathBarVolumeNames) {
        pathBarVolumeNamesApplied = settings.pathBarVolumeNames;
        RefreshPathBars();
    }
    // Display > Ignored files: the clutter no display lists - the built-in
    // patterns still ticked plus the user's own, confined to the home folder
    // or loose in every folder. The widget ignores a call that changes
    // nothing, so re-applying on every unrelated settings change costs no
    // rescans.
    const std::vector<std::string> ignorePatterns =
            settings.EffectiveIgnorePatterns();
    const std::string ignoreScope =
            settings.ignoreOnlyInHomeFolder ? home : std::string();
    for (FilerTabState* state : FolderDisplayStates())
        if (state->filer)
            state->filer->SetIgnoredNamePatterns(ignorePatterns, ignoreScope);
    if (folderPreview)
        folderPreview->SetIgnoredNamePatterns(ignorePatterns, ignoreScope);
    // Display > Thumbnails / Display > Detail view: which files are worth a
    // thumbnail and which ones the detail pane opens for. Every file display
    // of the window carries the same switches, so the setting holds wherever
    // the user is looking - and the flag keeps the widgets' own change hooks
    // from writing the setting straight back.
    for (UltraCanvasFilerWidget* f : AllFilers()) ApplyDisplaySettingsTo(f);
    // The detail pane may have been showing a file kind that was just switched
    // off - or may now be allowed to open for what is selected. (A no-op
    // before the split exists, i.e. on the call during start-up.)
    UpdatePreviewPane();
    // Extras > History & Favorites: how many entries the History view's
    // three lists keep. A lowered limit drops the entries past it and
    // rewrites history.txt at once, so the view is shown again; a raised one
    // has room for entries of the system's that were not read. (At start-up
    // nothing has been read yet, and the reading comes with the list.)
    const size_t historyLimitBefore = history.Limit();
    history.SetLimit(static_cast<size_t>(settings.historyMaxEntries));
    if (history.Limit() != historyLimitBefore && (historyReadBusy || historyReadOnce)) {
        for (int i = 0; i < HistoryTabCount; ++i) ShowHistoryPage(i);
        ReadHistory(HistoryReason::ListsNeeded);
    }
    // The tree is built after the settings are loaded, so this is a no-op on
    // the first call and does the work on every later one (BuildFolderTree
    // applies the colours itself).
    ApplyTreeColors();
    // Display > Treeview: the tree's width, only when that setting moved - so
    // an unrelated change does not undo a divider the user dragged. On the
    // first call, before the split exists, a fixed width becomes the width
    // the tree pane is built with.
    if (treeWidthAutoApplied != settings.treeWidthAuto ||
        treeFixedWidthApplied != settings.treeFixedWidth) {
        treeWidthAutoApplied = settings.treeWidthAuto;
        treeFixedWidthApplied = settings.treeFixedWidth;
        ApplyTreeWidth();
    }
}

// Re-derives the tree's Home children after the Display > Home folder setting
// flips. The loaded-state of Home AND of everything below it is forgotten:
// the child nodes are recreated, and a stale "already loaded" entry for one
// of them would suppress its placeholder and leave it inexpandable.
void UltraFilerWindow::RefreshHomeTreeChildren() {
    if (!folderTree) return;
    const std::string home = UserHomeDir();
    TreeNode* node = folderTree->FindNode(home);
    if (!node) return;
    const bool wasExpanded = node->IsExpanded();
    while (!node->children.empty())
        folderTree->RemoveNode(node->children.front()->data.nodeId);
    for (auto it = treeChildrenLoaded.begin(); it != treeChildrenLoaded.end();) {
        // Home itself, or a path below it ("/home/me/x", not "/home/mexico").
        const std::string& key = *it;
        const bool underHome = key.size() > home.size() &&
                key.compare(0, home.size(), home) == 0 &&
                (key[home.size()] == '/' || key[home.size()] == '\\');
        if (key == home || underHome) it = treeChildrenLoaded.erase(it);
        else ++it;
    }
    if (wasExpanded) {
        // Repopulate right away: removing the last child demoted the node to
        // a collapsed leaf, so load the children first, then expand through
        // the notifying path (its callback early-returns, already loaded).
        EnsureTreeChildren(node);
        folderTree->ExpandNode(node);
    } else {
        QueueSubfolderProbe(home);
    }
    folderTree->RequestRedraw();
    ScheduleTreeFit();
}

void UltraFilerWindow::OpenSettingsDialog(UltraFilerSettingsDialog::Page page) {
    // What the Extras > Cache page needs from the running application: the
    // memory figures of the display in front (the disk half it reads for
    // itself, being one per process), and the two actions its buttons take.
    UltraFilerSettingsDialog::CacheHooks cacheHooks;
    cacheHooks.memoryStats = [this]() {
        FilerTabState* tab = ActiveTabState();
        return tab && tab->filer ? tab->filer->GetThumbnailCacheStats()
                                 : UltraCanvasFilerWidget::ThumbCacheStats{};
    };
    cacheHooks.clearMemory = [this]() {
        // Every display, not just the one in front: "Empty cache" means the
        // cache, and a tab left open in the background holding a hundred
        // megabytes of thumbnails would make the button look like it lied.
        for (FilerTabState* state : FolderDisplayStates())
            if (state->filer) state->filer->ClearThumbnailMemoryCache();
        if (folderPreview) folderPreview->ClearThumbnailMemoryCache();
    };
    cacheHooks.apply = [this]() { ApplySettings(); };
    UltraFilerSettingsDialog::SetCacheHooks(std::move(cacheHooks));

    UltraFilerSettingsDialog::Show(window.get(), &settings,
            [this]() { ApplySettings(); },
            [this]() {   // Clear History
        history.ClearAll();
        for (int i = 0; i < HistoryTabCount; ++i) ShowHistoryPage(i);
        if (historyShown) UpdateStatusBar();
    },
            [this]() {   // Clear Favorites
        favorites.ClearAll();
        RefreshPinnedTreeNodes();
        RepaintFavoriteMarks();
        if (favoritesShown) {
            RefreshFavoritesTabs();
            UpdateStatusBar();
        }
    },
            [this]() {   // Clear Folder views
        folderViews.ClearAll();
    },
            page);
}

// ===== EXTRAS EXTENSION (filer context menus: Open prompt + Pin / Unpin) =====

void UltraFilerWindow::OpenSystemPrompt() {
    // The prompt opens in the folder the active tab is showing, so the shell
    // starts where the user is looking.
    std::string folder = filer ? filer->GetPath() : std::string();
    if (folder.empty()) folder = UserHomeDir();

    std::string error;
    if (!UltraFilerPrompt::Launch(settings.promptApplication, folder, error))
        UltraCanvasAlert::Error(error, Tr("Open prompt"), nullptr, window.get());
}

std::string UltraFilerWindow::ExportTargetFolder() const {
    const std::vector<FilerEntry> targets = PinTargets();
    if (targets.size() != 1 || !targets.front().isDirectory) return {};
    const std::string& path = targets.front().path;
    // The walk reads the local file system: a remote drive's folders, and
    // the folders inside an archive, are not directories on it.
    if (path.empty() || IsRemoteFilerPath(path)) return {};
    std::error_code ec;
    if (!fs::is_directory(PathFromUtf8(path), ec) || ec) return {};
    return path;
}

void UltraFilerWindow::ExportFolder(FolderExportKind kind) {
    const std::string folder = ExportTargetFolder();
    if (folder.empty()) return;
    exportWindows.erase(
            std::remove_if(exportWindows.begin(), exportWindows.end(),
                           [](const std::shared_ptr<UltraFilerFolderExportWindow>& w) {
                               return !w || w->IsClosed();
                           }),
            exportWindows.end());
    // The export sees what the display shows: hidden entries only while it
    // lists them too.
    UltraCanvasFilerWidget* shown = VisibleFiler();
    const bool includeHidden = shown && shown->GetShowHiddenFiles();
    auto exportWindow = std::make_shared<UltraFilerFolderExportWindow>();
    exportWindow->Open(folder, kind, includeHidden, window.get());
    exportWindows.push_back(std::move(exportWindow));
}

UltraCanvasFilerWidget* UltraFilerWindow::VisibleFiler() const {
    if (favoritesShown) return ActiveFavoritesFiler();
    if (historyShown) return ActiveHistoryFiler();
    if (computerShown) return computerFolders.get();
    return filer.get();
}

void UltraFilerWindow::FocusVisibleDisplay() {
    if (!window) return;
    UltraCanvasFilerWidget* shown = VisibleFiler();
    if (!shown) return;
    UltraCanvasUIElement* focused = window->GetFocusedElement();
    if (focused == shown) return;
    if (focused && !dynamic_cast<UltraCanvasFilerWidget*>(focused) &&
        !dynamic_cast<UltraCanvasButton*>(focused))
        return;
    shown->SetFocus(true);
}

std::vector<FilerEntry> UltraFilerWindow::PinTargets() const {
    UltraCanvasFilerWidget* f = VisibleFiler();
    if (!f) return {};
    std::vector<FilerEntry> sel = f->GetSelectedEntries();
    if (!sel.empty()) return sel;
    // Nothing selected: in the browsing view the shown folder itself is the
    // content, so that is what gets pinned.
    if (!historyShown && !favoritesShown && !computerShown) {
        const std::string path = f->GetPath();
        std::error_code ec;
        if (!path.empty() && fs::is_directory(UltraCanvas::PathFromUtf8(path), ec) && !ec) {
            FilerEntry folder;
            folder.path = path;
            folder.name = PathToUtf8(PathFromUtf8(path).filename());
            folder.isDirectory = true;
            return {folder};
        }
    }
    return {};
}

FilerFavoriteKind UltraFilerWindow::PinKindOf(const FilerEntry& entry) const {
    if (entry.unavailable)
        for (FilerFavoriteKind kind : kFavoritesPageKinds)
            if (favorites.IsPinned(kind, entry.path)) return kind;
    return FavoriteKindOf(entry);
}

std::vector<MenuItemData> UltraFilerWindow::BuildExtrasMenuItems() {
    const std::vector<FilerEntry> targets = PinTargets();
    // A favorite whose drive is away: the one thing to do with it here is to
    // take it off the list, so that is one click and nothing else is offered.
    if (std::any_of(targets.begin(), targets.end(),
                    [](const FilerEntry& e) { return e.unavailable; }))
        return {MenuItemData::Action(Tr("Unpin"), MenuIconPath("unpin.svg"),
                                     [this]() { UnpinTargetsFromFavorites(); })};
    const bool allFolders = !targets.empty() &&
            std::all_of(targets.begin(), targets.end(), CanPinToTree);

    // The flags show where the selection is pinned right now: checked when
    // every target is pinned there. Pin stays enabled while something is
    // still unpinned, Unpin while something is pinned - so the pair also
    // reads as "partly pinned" when a flag is off but Unpin is enabled.
    bool allInFavorites = !targets.empty(), anyInFavorites = false;
    for (const FilerEntry& e : targets) {
        const bool pinned = favorites.IsPinned(PinKindOf(e), e.path);
        allInFavorites = allInFavorites && pinned;
        anyInFavorites = anyInFavorites || pinned;
    }
    bool allInTree = allFolders, anyInTree = false;
    for (const FilerEntry& e : targets) {
        if (!CanPinToTree(e)) continue;
        const bool pinned = favorites.IsPinned(FilerFavoriteKind::Tree, e.path);
        allInTree = allInTree && pinned;
        anyInTree = anyInTree || pinned;
    }

    // Only a folder can live in the folder tree - not an application bundle,
    // which goes to Favorites > Apps instead (CanPinToTree).
    MenuItemData pinTree = MenuItemData::Checkbox(Tr("To Treeview"), allInTree,
            [this](bool) { PinTargetsToTree(); });
    pinTree.enabled = allFolders && !allInTree;

    MenuItemData pinFavorites = MenuItemData::Checkbox(Tr("To Favorites"), allInFavorites,
            [this](bool) { PinTargetsToFavorites(); });
    pinFavorites.enabled = !targets.empty() && !allInFavorites;

    MenuItemData unpinTree = MenuItemData::Checkbox(Tr("To Treeview"), allInTree,
            [this](bool) { UnpinTargetsFromTree(); });
    unpinTree.enabled = anyInTree;

    MenuItemData unpinFavorites = MenuItemData::Checkbox(Tr("To Favorites"), allInFavorites,
            [this](bool) { UnpinTargetsFromFavorites(); });
    unpinFavorites.enabled = anyInFavorites;

    // A folder can go to both places, so its Pin / Unpin lists stay open for
    // the other flag. A file (an app, or a selection with a file in it) can
    // only go to Favorites: there is nothing else to choose, so the menu
    // closes once the flag is set.
    if (!allFolders) {
        pinFavorites.closesMenu = true;
        unpinFavorites.closesMenu = true;
    }

    // Folder icons act on the folders among the targets: "Set folder icon"
    // opens the image dialog, and "Remove folder icon" only lights up while
    // one of them actually carries an icon of its own.
    bool anyCustomIcon = false;
    for (const FilerEntry& e : targets)
        if (e.isDirectory && folderIcons.HasIcon(e.path)) anyCustomIcon = true;

    MenuItemData setIcon = MenuItemData::Action(Tr("Set folder icon"),
            MenuIconPath("folder-icon-set.svg"),
            [this]() { SetFolderIconForTargets(); });
    setIcon.enabled = allFolders;
    MenuItemData removeIcon = MenuItemData::Action(Tr("Remove folder icon"),
            MenuIconPath("folder-icon-remove.svg"),
            [this]() { RemoveFolderIconForTargets(); });
    removeIcon.enabled = anyCustomIcon;

    // Find text searches the folder the browsing view shows; the History,
    // Favorites and Computer views list entries from everywhere, so there is
    // no one folder there to search.
    const std::string findRoot =
            (filer && VisibleFiler() == filer.get()) ? filer->GetPath() : std::string();
    MenuItemData findText = MenuItemData::Action(Tr("Find text…"),
            MenuIconPath("find-text.svg"),
            [this]() { OpenFindTextDialog(); });
    findText.enabled = !findRoot.empty() && !IsRemoteFilerPath(findRoot);

    // Export writes out one folder: the selected one, or the shown one while
    // nothing is selected.
    const bool canExport = !ExportTargetFolder().empty();
    MenuItemData exportContent = MenuItemData::Action(Tr("Folder content"),
            MenuIconPath("list.svg"),
            [this]() { ExportFolder(FolderExportKind::Content); });
    exportContent.enabled = canExport;
    MenuItemData exportTree = MenuItemData::Action(Tr("Folder tree content"),
            MenuIconPath("folder-tree.svg"),
            [this]() { ExportFolder(FolderExportKind::Tree); });
    exportTree.enabled = canExport;
    MenuItemData exportCsv = MenuItemData::Action(Tr("Folder tree as CSV"),
            MenuIconPath("csv.svg"),
            [this]() { ExportFolder(FolderExportKind::Csv); });
    exportCsv.enabled = canExport;

    std::vector<MenuItemData> items = {
            findText,
            MenuItemData::Submenu(Tr("Export"), MenuIconPath("export.svg"),
                                  {exportContent, exportTree, exportCsv}),
            MenuItemData::Action(Tr("Open prompt"), MenuIconPath("prompt.svg"), [this]() { OpenSystemPrompt(); }),
            // Built on open, so a folder that appeared since (a first crash
            // dump) lights up without a restart.
            MenuItemData::Submenu(Tr("Open location"), MenuIconPath("open-location.svg"),
                                  BuildOpenLocationItems()),
            MenuItemData::Separator(),
            setIcon,
            removeIcon,
            MenuItemData::Separator(),
            MenuItemData::Submenu(Tr("Pin"), MenuIconPath("pin.svg"), {pinTree, pinFavorites}),
            MenuItemData::Submenu(Tr("Unpin"), MenuIconPath("unpin.svg"), {unpinTree, unpinFavorites}),
    };
    std::vector<MenuItemData> added;
    for (const auto& extension : UltraCanvasAppExtensions<UltraFilerExtension>::All())
        extension->ExtendExtrasMenu(*this, added);
    if (!added.empty()) {
        items.push_back(MenuItemData::Separator());
        items.insert(items.end(), added.begin(), added.end());
    }
    return items;
}

// ===== EXTRAS EXTENSION: OPEN LOCATION =====

std::vector<MenuItemData> UltraFilerWindow::BuildOpenLocationItems() {
    std::vector<MenuItemData> items;
    const std::vector<FilerLocation> locations = FilerOsLocations(
            DiskCache::Root(), UltraFilerSettings::GetConfigDirectory(),
            [](const char* text) { return Tr(text); });
    for (size_t i = 0; i < locations.size(); ++i) {
        const FilerLocation& location = locations[i];
        if (i == 0 || location.group != locations[i - 1].group) {
            if (i > 0) items.push_back(MenuItemData::Separator());
            items.push_back(MenuItemData::Header(
                    location.group == FilerLocationGroup::UltraCanvas ? std::string("UltraCanvas")
                                                                      : Tr("System")));
        }
        const std::string path = location.path;
        MenuItemData item = MenuItemData::Action(location.label,
                [this, path]() { OpenLocation(path); });
        // A folder that is not there (no crash dump yet, no autostart entry)
        // stays in the list, disabled: that it does not exist is the answer.
        // The hover names the folder either way - where the dumps would go
        // is worth knowing before there are any.
        std::error_code ec;
        item.enabled = fs::is_directory(PathFromUtf8(path), ec) && !ec;
        item.tooltip = item.enabled ? path : path + "\n" + Tr("(does not exist yet)");
        items.push_back(std::move(item));
    }

    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::ActionWithShortcut(Tr("Enter location…"), "Ctrl+L",
            [this]() { PromptForLocation(); }));

    if (!settings.recentLocations.empty()) {
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Header(Tr("Recent")));
        for (const std::string& typed : settings.recentLocations) {
            MenuItemData item = MenuItemData::Action(typed,
                    [this, typed]() { OpenTypedLocation(typed); });
            // The entry is kept as typed; the hover says what its variables
            // name on this machine now.
            const std::string expanded = ExpandFilerLocationText(
                    typed, CurrentDataFolderPlatform(),
                    [](const std::string& name) { return GetEnvUtf8(name.c_str()); });
            if (expanded != typed) item.tooltip = expanded;
            items.push_back(std::move(item));
        }
        items.push_back(MenuItemData::Action(Tr("Clear recent locations"), [this]() {
            settings.recentLocations.clear();
            settings.Save();
        }));
    }
    return items;
}

void UltraFilerWindow::OpenLocation(const std::string& path) {
    if (path.empty()) return;
    std::error_code ec;
    const bool isFolder = fs::is_directory(PathFromUtf8(path), ec) && !ec;
    const std::string folder = isFolder ? path
                                        : PathToUtf8(PathFromUtf8(path).parent_path());
    if (folder.empty()) return;
    // Always a new tab: these folders are looked into beside the work in the
    // active tab, which keeps its folder.
    AddNewTab(folder, true);
    if (!isFolder) ShowFileSelected(path);
}

void UltraFilerWindow::PromptForLocation() {
    // Pre-filled with the last location typed: the usual next step is the
    // same place again, or a folder beside it.
    const std::string last = settings.recentLocations.empty()
                                     ? std::string() : settings.recentLocations.front();
    const std::string prompt =
            CurrentDataFolderPlatform() == DataFolderPlatform::Windows
                    ? Tr("Folder or file to open, e.g. %LOCALAPPDATA%\\UltraCanvas\\CrashDumps:")
                    : Tr("Folder or file to open, e.g. ~/.config or $XDG_DATA_HOME/fonts:");
    UltraCanvasDialogManager::ShowInputDialog(
            prompt, Tr("Enter location"), last, InputType::Text,
            [this](DialogResult result, const std::string& typed) {
                if (result != DialogResult::OK) return;
                OpenTypedLocation(typed);
            },
            window.get());
}

void UltraFilerWindow::OpenTypedLocation(const std::string& typed) {
    const size_t first = typed.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return;
    const std::string entry = typed.substr(first, typed.find_last_not_of(" \t\r\n") - first + 1);

    const std::string expanded = ExpandFilerLocationText(
            entry, CurrentDataFolderPlatform(),
            [](const std::string& name) { return GetEnvUtf8(name.c_str()); });
    if (expanded.empty()) return;

    // A remote drive's address is opened as it is: it is not a path on this
    // file system, and the drive itself says whether it is there.
    if (IsRemoteFilerPath(expanded)) {
        RememberFilerLocation(settings.recentLocations, entry,
                              UltraFilerSettings::kMaxRecentLocations);
        settings.Save();
        AddNewTab(expanded, true);
        return;
    }

    // A relative location is read from the folder the active tab shows, as a
    // shell would; from the home folder when that is no local folder.
    std::string base = filer ? filer->GetPath() : std::string();
    if (base.empty() || IsRemoteFilerPath(base)) base = UserHomeDir();
    const std::string path = ResolveFilerLocation(expanded, base);

    std::error_code ec;
    if (path.empty() || !fs::exists(PathFromUtf8(path), ec) || ec) {
        std::string message = TrF("The location \"{0}\" was not found.", entry);
        // Say what it expanded to: an unset or misspelt variable is the
        // usual reason, and it shows there.
        if (!path.empty() && path != entry) message += "\n\n" + TrF("It names: {0}", path);
        UltraCanvasAlert::Error(message, Tr("Open location"), nullptr, window.get());
        return;
    }

    RememberFilerLocation(settings.recentLocations, entry, UltraFilerSettings::kMaxRecentLocations);
    settings.Save();
    OpenLocation(path);
}

// ===== EXTRAS EXTENSION: FOLDER ICONS =====

// The icon file a tree row falls back to once the folder has no icon of its
// own: what the row was created with. Derived rather than remembered - the
// three rows that are not plain folders are recognisable from the tree itself,
// so removing an icon cannot leave a drive or the Home row showing a folder.
std::string UltraFilerWindow::DefaultTreeIconFile(const TreeNode* node) const {
    if (!node) return "folder-brown.svg";
    // A bookmark under "Pinned" looks like the folder's own row: a pinned
    // drive keeps the drive, a pinned cloud folder the cloud, Home the house.
    if (node->data.nodeId.compare(0, kPinnedChildPrefixLen, kPinnedChildPrefix) == 0)
        return PinnedTreeIconFile(TreeNodeTargetPath(node));
    if (node->parent && (node->parent->data.nodeId == kCloudNodeId ||
                         node->parent->data.nodeId == kRemoteNodeId))
        return "cloud.svg";
    if (node->parent && node->parent->data.nodeId == kRamNodeId)
        return "drive.png";
    const std::string path = TreeNodeTargetPath(node);
    if (std::find(treeDriveNodeIds.begin(), treeDriveNodeIds.end(),
                  node->data.nodeId) != treeDriveNodeIds.end())
        return "drive.png";
    if (IsUserHomeDir(path)) return "home-user.svg";
    return "folder-brown.svg";
}

std::string UltraFilerWindow::FolderIconPath(const std::string& folderPath) const {
    if (folderPath.empty()) return {};
    // What the user picked beats the built-in icon of a well-known folder:
    // setting one on Pictures is exactly the case for it.
    const std::string custom = folderIcons.IconFor(folderPath);
    if (!custom.empty()) return custom;
    const std::string builtIn = WellKnownFolderIconFile(folderPath);
    return builtIn.empty() ? std::string() : IconPath(builtIn);
}

void UltraFilerWindow::WireFolderIconProvider(UltraCanvasFilerWidget* target) {
    if (!target) return;
    target->folderIconProvider = [this](const FilerEntry& entry) {
        return FolderIconPath(entry.path);
    };
    target->folderIconIsLineArt = [](const std::string& icon) { return IsLineArtIcon(icon); };
}

void UltraFilerWindow::WireFavoriteMarkProvider(UltraCanvasFilerWidget* target) {
    if (!target) return;
    target->SetFavoriteMarkProvider([this](const FilerEntry& entry) {
        return favorites.IsFavorite(entry.path);
    });
    ApplyFavoriteHighlight(target);
}

void UltraFilerWindow::ApplyFavoriteHighlight(UltraCanvasFilerWidget* target) {
    if (!target) return;
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    target->SetFavoriteHighlight(settings.favoriteHighlight,
            settings.EffectiveFavoriteHighlightColor(theme.dark, theme.roles.ground));
    target->SetFavoriteHeartShown(settings.favoriteHeart);
}

void UltraFilerWindow::ApplyFavoriteHighlightEverywhere() {
    for (FilerTabState* state : FolderDisplayStates())
        if (state->filer) ApplyFavoriteHighlight(state->filer.get());
    ApplyFavoriteHighlight(folderPreview.get());
    for (const auto& f : historyFilers) ApplyFavoriteHighlight(f.get());
    for (const auto& f : favoritesFilers) ApplyFavoriteHighlight(f.get());
}

void UltraFilerWindow::RepaintFavoriteMarks() {
    // The displays ask the provider while they paint, so a repaint is all a
    // changed pin needs.
    for (UltraCanvasFilerWidget* f : AllFilers()) f->RequestRedraw();
}

std::vector<std::string> UltraFilerWindow::FolderIconTargets() const {
    std::vector<std::string> folders;
    for (const FilerEntry& e : PinTargets())
        if (e.isDirectory) folders.push_back(e.path);
    return folders;
}

void UltraFilerWindow::SetFolderIconForTargets() {
    const std::vector<std::string> folders = FolderIconTargets();
    if (folders.empty()) return;

    // The image formats this build can actually turn into an icon: the
    // runtime inventory's bitmap and vector entries, minus the ones only a
    // graphics plugin understands - the conversion goes through the image
    // pipeline, and offering a format it cannot decode would only produce a
    // failure the user has to read.
    std::vector<std::string> extensions;
    for (MediaFormatCategory category : {MediaFormatCategory::Bitmap,
                                         MediaFormatCategory::Vector}) {
        for (const std::string& ext :
                     UltraCanvasSupportedFormats::GetLoadExtensions(category)) {
            if (UltraCanvasSupportedFormats::CanImagePipelineLoad(ext))
                extensions.push_back(ext);
        }
    }
    std::sort(extensions.begin(), extensions.end());
    extensions.erase(std::unique(extensions.begin(), extensions.end()),
                     extensions.end());

    FileDialogOptions opts;
    opts.SetTitle(folders.size() == 1
                          ? TrF("Icon for {0}", PathToUtf8(PathFromUtf8(folders.front()).filename()))
                          : TrF("Icon for {0} folders", folders.size()))
        .SetInitialDirectory(folders.front())
        // A picture chosen as an icon is not a document the shell should
        // offer under "recently used".
        .SetRegisterAsRecent(false)
        .SetParentWindow(window.get());
    if (!extensions.empty()) opts.AddFilter(Tr("Image files"), extensions);
    opts.AddFilter(Tr("All files"), "*");

    UltraCanvasFileLoader::OpenFileDialog(opts,
            [this, folders](DialogResult result, const std::string& imagePath) {
        if (result != DialogResult::OK || imagePath.empty()) return;
        // The picture is converted once per folder into a QOI file of the
        // application's own config directory, so the icon keeps working after
        // the original is moved, renamed or deleted.
        std::string error;
        std::vector<std::string> changed;
        for (const std::string& folder : folders) {
            if (folderIcons.SetFromImage(folder, imagePath, error))
                changed.push_back(folder);
            else
                break;   // the same picture fails for every folder
        }
        RefreshFolderIcons(changed);
        if (!error.empty()) {
            UltraCanvasAlert::Error(TrF("Cannot use this image as a folder icon.\n{0}", error),
                                    Tr("Set folder icon"), nullptr, window.get());
        }
    });
}

std::string UltraFilerWindow::PinnedTreeIconFile(const std::string& path) const {
    // The folder's own row, where the tree has one, knows what it is.
    if (TreeNode* row = folderTree ? folderTree->FindNode(path) : nullptr)
        return DefaultTreeIconFile(row);
    // Not listed (yet): a deep folder, or a section not filled so far.
    if (IsUserHomeDir(path)) return "home-user.svg";
    const fs::path p = PathFromUtf8(path);
    if (!p.empty() && p == p.root_path()) return "drive.png";   // "/", "C:\"
    return "folder-brown.svg";
}

std::string UltraFilerWindow::PinnedTreeLabel(const std::string& path) const {
    // The folder's own row says what it is called here: "Home", "File
    // System", a drive's volume name, a localised user folder ("Bilder").
    if (TreeNode* row = folderTree ? folderTree->FindNode(path) : nullptr)
        if (!row->data.text.empty()) return row->data.text;
    if (IsUserHomeDir(path)) return HomeFolderName();   // what the Home row is called
    if (path == "/") return Tr("File System");
    std::string label = PathToUtf8(PathFromUtf8(path).filename());
    return label.empty() ? path : label;      // another filesystem root ("C:\")
}

void UltraFilerWindow::SyncPinnedTreeRows() {
    TreeNode* pinned = folderTree ? folderTree->FindNode(kPinnedNodeId) : nullptr;
    if (!pinned || pinned->children.empty()) return;
    for (const std::unique_ptr<TreeNode>& entry : pinned->children) {
        const std::string path = TreeNodeTargetPath(entry.get());
        entry->data.text = PinnedTreeLabel(path);
        // The same order as the folder's own row: an icon of its own (set by
        // the user, or a well-known folder's) first, then what the row is.
        const std::string icon = FolderIconPath(path);
        entry->data.leftIcon = TreeIcon(
                icon.empty() ? IconPath(DefaultTreeIconFile(entry.get())) : icon);
        entry->data.dimmed = PinIsAway(path);
        entry->data.tooltip = entry->data.dimmed ? PinIsAwayNote(path) : std::string();
    }
    folderTree->RequestRedraw();
}

void UltraFilerWindow::RemoveFolderIconForTargets() {
    std::vector<std::string> changed;
    for (const std::string& folder : FolderIconTargets())
        if (folderIcons.Clear(folder)) changed.push_back(folder);
    RefreshFolderIcons(changed);
}

void UltraFilerWindow::RefreshFolderIcons(const std::vector<std::string>& folders) {
    if (folders.empty()) return;
    // The tree draws its rows from the node data, so the changed rows are
    // repointed at their new icon; the file displays ask the provider while
    // they paint, so they only need a repaint.
    if (folderTree) {
        for (const std::string& folder : folders) {
            const std::string icon = FolderIconPath(folder);
            // The folder's regular row and, when it is pinned, its bookmark
            // under the tree's "Pinned" section.
            for (const std::string& nodeId : {folder, kPinnedChildPrefix + folder}) {
                TreeNode* node = folderTree->FindNode(nodeId);
                if (!node) continue;
                node->data.leftIcon = TreeIcon(
                        icon.empty() ? IconPath(DefaultTreeIconFile(node)) : icon);
            }
        }
        folderTree->RequestRedraw();
    }
    // The converted icon of a folder that had one before is a new file at a
    // new path, so nothing stale is cached - but a folder whose icon was
    // removed and set again within one run can land on the same name, and the
    // image cache would then serve the previous picture.
    for (const std::string& folder : folders) {
        const std::string icon = folderIcons.IconFor(folder);
        if (!icon.empty()) UCImage::RemoveFromCache(icon);
    }
    for (UltraCanvasFilerWidget* f : AllFilers()) f->RequestRedraw();
}

void UltraFilerWindow::PinTargetsToFavorites() {
    bool changed = false;
    for (const FilerEntry& e : PinTargets())
        changed |= favorites.Pin(PinKindOf(e), e.path);
    if (changed) RepaintFavoriteMarks();
    if (changed && favoritesShown) {
        RefreshFavoritesTabs();
        UpdateStatusBar();
    }
}

void UltraFilerWindow::PinTargetsToTree() {
    bool changed = false;
    for (const FilerEntry& e : PinTargets()) {
        if (!CanPinToTree(e)) continue;
        changed |= favorites.Pin(FilerFavoriteKind::Tree, e.path);
    }
    if (!changed) return;
    RefreshPinnedTreeNodes();
    RevealPinnedTreeSection();
}

void UltraFilerWindow::UnpinTargetsFromFavorites() {
    bool changed = false;
    for (const FilerEntry& e : PinTargets())
        changed |= favorites.Unpin(PinKindOf(e), e.path);
    if (changed) RepaintFavoriteMarks();
    if (changed && favoritesShown) {
        RefreshFavoritesTabs();
        UpdateStatusBar();
    }
}

void UltraFilerWindow::UnpinTargetsFromTree() {
    bool changed = false;
    for (const FilerEntry& e : PinTargets()) {
        if (!e.isDirectory) continue;
        changed |= favorites.Unpin(FilerFavoriteKind::Tree, e.path);
    }
    if (changed) RefreshPinnedTreeNodes();
}

// ===== NAVIGATION ROW (Home / Computer / Back / Forward / Up / Refresh + breadcrumb + Drive + settings) =====

std::shared_ptr<UltraCanvasContainer> UltraFilerWindow::BuildNavigationRow() {
    auto row = MakeToolRow("ufl-nav-row");
    row->SetPadding(6, 8, 2, 8);

    // No new-tab button here: the tab strip above carries its own "+" at the
    // end of the tab list.

    // The icons of the row's flat buttons - Home, Computer, the split view,
    // History and Favorites - come out as tall as Reload's, 15 px. A tool
    // button draws its icon in a 15 px box, which Reload's drawing fills;
    // the house, the monitor and the heart leave a margin inside theirs
    // (18 to 19 of its 24 units drawn), so at 15 px they stood 11 to 12 px
    // tall beside it. Their boxes are sized for the drawing to reach 15 px.
    // The clock and the split screen do fill their box - they were Reload's
    // height all along - but in hairlines half as heavy, which is what made
    // them read smaller: the row uses their heavier copies (*-bold.svg).
    constexpr int kNavIconHouse = 19;     // 19 of 24 units drawn
    constexpr int kNavIconMonitor = 19;   // 18 of 24, its lines 2 wide
    constexpr int kNavIconHeart = 19;     // 19.3 of 24

    // Home and Computer lead the row: the two places every walk through the
    // folders starts from. Both are flat, unlike the framed arrow buttons
    // that step through the history and the folders.
    // Home: the host's home folder (HOME / USERPROFILE) in the active folder
    // display, from wherever the window is - History, Favorites and the
    // Computer page included, which NavigateTo leaves for the folder view.
    auto home = MakeToolButton("ufl-home", "", "home.svg", 30, [this]() {
        const std::string dir = UserHomeDir();
        if (!dir.empty()) NavigateTo(dir);
    });
    home->SetIconSize(kNavIconHouse, kNavIconHouse);
    home->SetTooltip(Tr("Home folder"));
    StyleFlatToolButton(home);
    row->AddChild(home);

    // Computer: the Computer page - the Home and Cloud Storage folders and a
    // card per drive - as the tree's Computer row and the breadcrumb's
    // leading node open it.
    auto computer = MakeToolButton("ufl-computer", "", "computer.svg", 30,
            [this]() { SetComputerPageVisible(true); });
    computer->SetIconSize(kNavIconMonitor, kNavIconMonitor);
    computer->SetTooltip(Tr("Computer: drives and main folders"));
    StyleFlatToolButton(computer);
    row->AddChild(computer);

    backButton = MakeToolButton("ufl-back", "", "arrow-left.svg", 30,
                                [this]() { NavigateBack(); });
    forwardButton = MakeToolButton("ufl-forward", "", "arrow-right.svg", 30,
                                   [this]() { NavigateForward(); });
    upButton = MakeToolButton("ufl-up", "", "arrow-up.svg", 30,
                              [this]() { NavigateUp(); });
    // Refresh re-reads whatever is on screen: the History or Favorites lists
    // while they are shown (dropping what has meanwhile been deleted), else
    // the folder.
    auto refresh = MakeToolButton("ufl-refresh", "", "reload.svg", 30,
            [this]() {
        if (historyShown) RefreshHistoryTabs();
        else if (favoritesShown) RefreshFavoritesTabs();
        else if (filer) {
            // On a remote folder, Refresh has to mean "ask the server again":
            // re-reading a cache that is already answering would repaint the
            // same listing and look like the button does nothing. The same
            // Refresh as the context menus' - the files stay on screen while
            // the server is asked, and the tree's rows follow the answer.
            if (remoteDrives && IsRemoteFilerPath(filer->GetPath()) &&
                !filer->IsShowingFileList())
                RefreshFolderEverywhere(filer->GetPath());
            else
                filer->Refresh();
        }
    });
    row->AddChild(backButton);
    row->AddChild(forwardButton);
    row->AddChild(upButton);
    row->AddChild(refresh);

    // The split screen: two folder displays side by side in place of the
    // tree and the one display, each with a tree button and a breadcrumb of
    // its own (SetSplitViewVisible). Pressed while on.
    splitViewButton = MakeToolButton("ufl-split-view", "", "split-screen-bold.svg", 30,
            [this]() { SetSplitViewVisible(!splitViewShown); });
    splitViewButton->SetTooltip(Tr("Split view: two folder displays side by side"));
    StyleToggleButton(splitViewButton, splitViewShown);
    row->AddChild(splitViewButton);

    // The clock: shows the History view (Files / Folders / Apps) in place of
    // the folder tree and folder display, and hides it again.
    historyButton = MakeToolButton("ufl-history", "", "clock-five-bold.svg", 30,
            [this]() { SetHistoryVisible(!historyShown); });
    historyButton->SetTooltip(Tr("History"));
    StyleToggleButton(historyButton, historyShown);
    row->AddChild(historyButton);

    // The heart: shows the Favorites view (pinned Files / Folders / Apps) in
    // place of the folder tree and folder display, and hides it again.
    favoritesButton = MakeToolButton("ufl-favorites", "", "rating-heart-on.svg", 30,
            [this]() { SetFavoritesVisible(!favoritesShown); });
    favoritesButton->SetIconSize(kNavIconHeart, kNavIconHeart);
    favoritesButton->SetTooltip(Tr("Favorites"));
    StyleToggleButton(favoritesButton, favoritesShown);
    row->AddChild(favoritesButton);

    breadcrumb = std::make_shared<UltraCanvasBreadcrumb>("ufl-breadcrumb", 0, 0, 0, 28);
    breadcrumb->SetStyle(MakePathBreadcrumbStyle(settings.pathBarFolderColor, settings.pathBarCurrentColor));
    breadcrumb->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                          .SetAlignSelf(CSSLayout::AlignSelf::Center);
    row->AddChild(breadcrumb);
    // In the split view the path bar is hidden - each pane has its own - and
    // this takes its room, so the gear stays at the far right.
    navPathSpacer = MakeLayoutBox("ufl-nav-path-spacer");
    navPathSpacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    navPathSpacer->SetVisible(false);
    row->AddChild(navPathSpacer);

    // "+ Drive": adds an FTP / SFTP server or a cloud account as a place you
    // can browse. It sits at the right end of the row, just left of the
    // gear, with the window-level commands rather than in the file commands
    // row below, which acts on the entries of one folder.
    addDriveButton = MakeToolButton("ufl-add-drive", Tr("Drive"), "add-folder.svg", 0,
            [this]() { ShowAddDriveMenu(); });
    // From what the build has: the system has not been asked yet, and is
    // not asked here (see StartRamDiskProbe). Set again when it answers.
    UpdateAddDriveButton();
    row->AddChild(addDriveButton);

    // The gear at the far right opens the settings window.
    auto settingsButton = MakeToolButton("ufl-settings", "", "settings.svg", 30,
            [this]() { OpenSettingsDialog(); });
    settingsButton->SetTooltip(Tr("Settings"));
    row->AddChild(settingsButton);

    return row;
}

// ===== SEARCH =====

void UltraFilerWindow::ApplyLiveSearchFilter(const std::string& text) {
    // The filter narrows the folder display, so typing leaves the History /
    // Favorites views.
    ShowBrowsingView();
    // Editing the query invalidates a scan of the old one — and the folder
    // filter below is about to take the display back anyway.
    StopSubfolderSearch();
    searchStatus.clear();
    searchQueryText.clear();
    if (!filer) return;
    // Typing filters the folder itself: a recursive-result display from an
    // earlier Enter ends first (SetPath leaves file-list mode and drops the
    // old name filter with it).
    if (filer->IsShowingFileList()) {
        if (FilerTabState* tab = ActiveTabState()) tab->searchQuery.clear();
        filer->SetOpenPathMenuItemVisible(false);
        filer->SetPath(filer->GetPath());
    }
    filer->SetNameFilter(text);
}

void UltraFilerWindow::ResetSearchState() {
    // Programmatic SetText fires no onTextChanged, so clearing the field
    // does not re-enter the filter path.
    if (searchInput) searchInput->SetText("");
    if (FilerTabState* tab = ActiveTabState()) tab->searchQuery.clear();
    StopSubfolderSearch();
    searchQueryText.clear();
    searchStatus.clear();
    UpdateScanButton();
    if (!filer) return;
    if (filer->IsShowingFileList()) {
        filer->SetOpenPathMenuItemVisible(false);
        filer->SetPath(filer->GetPath());   // also drops the name filter
    } else {
        filer->SetNameFilter("");
    }
}

// ===== NEW ENTRY (the command bar's "New folder ▾" split button) =====

void UltraFilerWindow::CreateNewFolderCommand() {
    ShowBrowsingView();
    ResetSearchState();
    if (filer) filer->CreateNewFolder();
}

void UltraFilerWindow::CreateNewDocumentCommand(const FilerNewDocumentType& type) {
    ShowBrowsingView();
    ResetSearchState();
    if (filer) filer->CreateNewDocument(type);
}

void UltraFilerWindow::ShowNewEntryMenu() {
    if (!window || !newButton) return;
    MenuStyle style = MenuStyle::Default();
    style.font.fontSize = UiFontSize();
    newEntryMenu = std::make_shared<UltraCanvasMenu>("ufl-new-menu", 0, 0, 160, 0);
    newEntryMenu->SetMenuType(MenuType::PopupMenu);
    newEntryMenu->SetStyle(style);
    // Mirror of the filer context menu's "New >" submenu: the folder first,
    // set apart from the document kinds.
    newEntryMenu->AddItem(MenuItemData::ActionWithShortcut(
            Tr("Folder"), "Ctrl+F", UltraCanvasFilerWidget::NewFolderIconPath(),
            [this]() { CreateNewFolderCommand(); }));
    if (filer) {
        newEntryMenu->AddItem(MenuItemData::Separator());
        for (const FilerNewDocumentType& t : filer->GetNewDocumentTypes()) {
            FilerNewDocumentType copy = t;
            newEntryMenu->AddItem(MenuItemData::Action(
                    t.label, UltraCanvasFilerWidget::NewDocumentIconPath(t),
                    [this, copy]() { CreateNewDocumentCommand(copy); }));
        }
    }
    newEntryMenu->OpenMenuAnchored(newButton->GetBoundsInWindow(), *window,
                                   PopupElementSettings(), 1);
}

// ===== REMOTE DRIVES =====

void UltraFilerWindow::UpdateAddDriveButton() {
    if (!addDriveButton) return;
    const bool remote = UltraFilerRemoteDrives::Available();
    const bool ram = RamDisksOffered();
    // iOS: a folder of the Files app, whatever else the build has.
    const bool files = FolderAccess::Supported();
    addDriveButton->SetTooltip(
            files && remote ? Tr("Add a drive: a folder from the Files app, an FTP / SFTP server or a cloud account")
            : files         ? Tr("Add a folder from the Files app")
            : remote && ram ? Tr("Add a drive: an FTP / SFTP server, a cloud account or a RAM disc")
            : remote        ? Tr("Add a drive: an FTP / SFTP server or a cloud account")
            : ram           ? Tr("Add a drive: a RAM disc (FTP and cloud drives need UltraCloud)")
                            : Tr("Add a drive - not available in this build"));
    addDriveButton->SetDisabled(!remote && !ram && !files);
}

bool UltraFilerWindow::RamDisksOffered() const {
    return ramDiskProbed ? ramDiskAvailable : UltraFilerRamDisks::BuiltIn();
}

void UltraFilerWindow::StartRamDiskProbe() {
    if (ramDiskProbeWorker.joinable()) return;   // once per window
    auto alive = probeAlive;
    ramDiskProbeWorker = std::thread([this, alive]() {
        bool available = false;
        std::vector<UltraFilerRamDisks::RamDisc> discs;
        try {
            // The first Available() is the slow one, and this is where it is
            // paid for: VirtualFS keeps the answer, so every later call - the
            // menu, the dialog, the tooltip - answers at once.
            available = UltraFilerRamDisks::Available();
            if (available) discs = UltraFilerRamDisks::List();
        } catch (const std::exception&) {
            // An exception leaving a std::thread ends the process; a system
            // that cannot be asked is one without RAM discs.
            available = false;
            discs.clear();
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (app) {
            app->PostToUIThread([this, alive, available, discs]() {
                if (!alive->load()) return;   // window destroyed meanwhile
                ramDiskProbed = true;
                ramDiskAvailable = available;
                UpdateAddDriveButton();
                ApplyRamDiskList(discs);
                if (ramDiskOpenPending) {
                    ramDiskOpenPending = false;
                    OpenRamDisc();
                }
            });
        }
        // Programs started by Extract and Run in an earlier session whose
        // folders could not be removed then (UltraFiler closed while they
        // ran): gone now, unless they still run. A walk of folders that may
        // be large, on paths only, never on this window - and on a thread of
        // its own, so closing the window does not wait for it.
        std::vector<std::string> runRoots{DefaultArchiveRunRoot()};
        for (const auto& disc : discs) runRoots.push_back(RamDiscRunRoot(disc.mountPath));
        std::thread([runRoots]() {
            for (const std::string& root : runRoots) SweepArchiveRunFolders(root);
        }).detach();
    });
}

void UltraFilerWindow::ShowAddDriveMenu() {
    if (!window || !addDriveButton) return;
    const bool remote = UltraFilerRemoteDrives::Available();
    const bool ram = RamDisksOffered();
    const bool files = FolderAccess::Supported();
    if (!remote && !ram && !files) {
        // The button is disabled in such a build, so this is belt and braces -
        // but saying why beats a button that does nothing.
        UltraCanvasAlert::Info(Tr("This build of UltraFiler can add no drives: it "
                               "was made without UltraCloud (FTP and cloud "
                               "drives) and this system offers no RAM disc."),
                               Tr("Add a drive"), nullptr, window.get());
        return;
    }
    MenuStyle style = MenuStyle::Default();
    style.font.fontSize = UiFontSize();
    addDriveMenu = std::make_shared<UltraCanvasMenu>("ufl-add-drive-menu", 0, 0, 260, 0);
    addDriveMenu->SetMenuType(MenuType::PopupMenu);
    addDriveMenu->SetStyle(style);
    // iOS: a folder outside the app's container, through the document
    // picker - first, since on iOS it is what the button is mostly for.
    if (files) {
        addDriveMenu->AddItem(MenuItemData::Action(
                Tr("Folder from the Files app..."), MenuIconPath("folder.svg"),
                [this]() { AddFilesAppFolder(); }));
        addDriveMenu->AddItem(MenuItemData::Separator());
    }
    // Two kinds, because the two are configured differently: a server you
    // type a host and a password for, against an account you sign in to.
    // Shown disabled rather than left out when the build lacks them, so the
    // menu looks the same on every build and the missing kind is visible.
    MenuItemData ftpItem = MenuItemData::Action(
            Tr("FTP / SFTP server..."), MenuIconPath("server.svg"),
            [this]() { AddDriveOfKind(RemoteDriveKind::FtpOrSftp); });
    ftpItem.enabled = remote;
    MenuItemData cloudItem = MenuItemData::Action(
            Tr("Cloud storage..."), MenuIconPath("cloud.svg"),
            [this]() { AddDriveOfKind(RemoteDriveKind::CloudStorage); });
    cloudItem.enabled = remote;
    // A third kind, set up differently again: nothing to sign in to, only a
    // name and a size, and the disc lives in this machine's memory.
    MenuItemData ramItem = MenuItemData::Action(
            Tr("RAM disc..."), MenuIconPath("ram.svg"), [this]() { AddRamDisk(); });
    ramItem.enabled = ram;
    addDriveMenu->AddItem(ftpItem);
    addDriveMenu->AddItem(cloudItem);
    addDriveMenu->AddItem(MenuItemData::Separator());
    addDriveMenu->AddItem(ramItem);
    // The log of the drives' connections - the same window as the network
    // button in a folder display's corner, which is only there while the
    // display is on a drive. Here it is also reachable after a sign-in that
    // failed, before there is any drive to open.
    MenuItemData logItem = MenuItemData::Action(
            Tr("Connection log..."), MenuIconPath("connection-log.svg"),
            [this]() { OpenConnectionLog(); });
    logItem.enabled = remote;
    addDriveMenu->AddItem(MenuItemData::Separator());
    addDriveMenu->AddItem(logItem);
    addDriveMenu->OpenMenuAnchored(addDriveButton->GetBoundsInWindow(), *window,
                                   PopupElementSettings(), 1);
}

void UltraFilerWindow::AddDriveOfKind(RemoteDriveKind kind) {
#ifndef ULTRAFILER_HAS_ULTRACLOUD
    (void)kind;
    UltraCanvasAlert::Info(Tr("This build of UltraFiler was made without "
                           "UltraCloud, so it cannot carry FTP or cloud drives."),
                           Tr("Add a drive"), nullptr, window.get());
#else
    if (!remoteDrives) return;
    std::string error;
    // Opening the account store can fail (no configuration directory, a
    // database that cannot be created); say so rather than showing a dialog
    // whose Add button could only fail.
    if (!remoteDrives->Reload(error)) {
        UltraCanvasAlert::Error(error, Tr("Add a drive"), nullptr, window.get());
        return;
    }
    std::shared_ptr<UltraCloud::CloudService> service = remoteDrives->Service();
    if (!service) {
        UltraCanvasAlert::Error(Tr("The drive list is not available."),
                                Tr("Add a drive"), nullptr, window.get());
        return;
    }
    const bool ftp = kind == RemoteDriveKind::FtpOrSftp;
    // Each sign-in the dialog runs is a session of the connection log, so a
    // refused one can be read step by step - the "+ Drive" menu opens the
    // log before there is a drive to open it from.
    std::shared_ptr<RemoteSignInLog> signInLog = remoteDrives->MakeSignInLog();
    UltraCloud::AddAccountWatch watch;
    watch.onBegin = [signInLog](const UltraCloud::Account& account) {
        signInLog->Begin(account.providerId, account.displayName, account.serverUrl);
    };
    watch.onEnd = [signInLog](const UltraCloud::Account&, const UltraCloud::Result& result) {
        signInLog->End(result);
    };
    // Closing the window calls a sign-in still waiting on the browser off.
    watch.cancelled = [signInLog]() { return signInLog->Cancelled(); };
    // The shared form: the dialog's sign-in thread holds the service until
    // the sign-in ends, which can be after this window has closed.
    UltraCloud::ShowAddAccountDialog(
            window.get(), service,
            [this](const UltraCloud::Account&) {
                // Stored: re-read the list so the new row appears, and drop
                // the listing cache in case an account was replaced under the
                // same id.
                std::string reloadError;
                if (!remoteDrives->Reload(reloadError)) {
                    UltraCanvasAlert::Error(reloadError, Tr("Add a drive"),
                                            nullptr, window.get());
                    return;
                }
                remoteDrives->InvalidateAll();
                RefreshRemoteDriveNodes();
            },
            [ftp](const std::string& providerId) {
                return UltraFilerRemoteDrives::ProviderBelongsToKind(
                        providerId, ftp ? RemoteDriveKind::FtpOrSftp
                                        : RemoteDriveKind::CloudStorage);
            },
            ftp ? Tr("Add an FTP / SFTP drive") : Tr("Add a cloud drive"), std::move(watch));
#endif
}

// ===== RAM DISCS =====

void UltraFilerWindow::AddRamDisk() {
    if (!window) return;
    if (ramDiskDialogPending) return;   // a click while the facts are read
    ramDiskDialogPending = true;
    // What the dialog shows about the machine - the memory free now, a name
    // no disc uses - is a hardware-information capture and a pass over the
    // mounted discs: read on a worker, and the dialog opens when it is in.
    // Normally a moment; when it is not (a drive that answers slowly), the
    // busy pointer says so and the window stays alive. The worker holds only
    // the alive flag: a window closed meanwhile drops the answer.
    window->ShowBusyPointer(UltraCanvasWindowBase::kBusyPointerDelayMs,
                            UltraCanvasWindowBase::kBusyPointerHoldMs);
    // Joined here, not detached: the previous one is done, since the flag
    // above is cleared only by its posted callback.
    if (ramDiskFactsWorker.joinable()) ramDiskFactsWorker.join();
    auto alive = probeAlive;
    ramDiskFactsWorker = std::thread([this, alive]() {
        RamDiskDialogFacts facts;
        try {
            facts = GatherRamDiskDialogFacts();
        } catch (const std::exception&) {
            // An exception leaving a std::thread ends the process; without
            // the facts every size is offered and the name field is empty.
            facts = RamDiskDialogFacts();
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive, facts]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            ramDiskDialogPending = false;
            if (!window) return;
            window->HideBusyPointer();
            ShowRamDiskDialog(facts, [this](const std::string& name, uint64_t sizeBytes) {
                UltraFilerRamDisks::RamDisc disc;
                std::string error;
                if (!UltraFilerRamDisks::Create(name, sizeBytes, disc, error)) {
                    UltraCanvasAlert::Error(error, Tr("New RAM disc"), nullptr, window.get());
                    return;
                }
                RefreshRamDiskNodes();
                // The disc was made to be used: open it, like a folder just
                // created.
                NavigateTo(disc.mountPath);
                if (statusLabel) {
                    statusLabel->SetText(disc.trueRam ? TrF("RAM disc \"{0}\" created", disc.name)
                                                      : TrF("RAM disc \"{0}\" created - on disk, not in memory", disc.name));
                }
            }, window.get());
        });
    });
}

void UltraFilerWindow::OpenRamDisc() {
    if (!window) return;
    if (window->IsMinimized()) window->Restore();
    window->RaiseAndFocus();
    // The probe pays for the slow first question (see StartRamDiskProbe):
    // until it has answered, the request waits for it.
    if (!ramDiskProbed) {
        ramDiskOpenPending = true;
        return;
    }
    if (!ramDiskAvailable) {
        UltraCanvasAlert::Error(Tr("This system cannot make RAM discs."), Tr("RAM disc"),
                                nullptr, window.get());
        return;
    }
    // Asked afresh: a disc made or ejected by another program since the
    // last listing counts. Cheap once the probe has answered.
    std::vector<UltraFilerRamDisks::RamDisc> discs;
    try {
        discs = UltraFilerRamDisks::List();
    } catch (const std::exception&) {
        discs = knownRamDiscs;
    }
    ApplyRamDiskList(discs);
    if (discs.empty()) {
        AddRamDisk();
        return;
    }
    OpenFolders({discs.front().mountPath});
}

void UltraFilerWindow::RefreshRamDiskNodes() {
    if (!folderTree || !folderTree->FindNode(kRamNodeId)) return;
    // Not before the probe has answered: List() would ask the system on the
    // UI thread, which is what the probe exists to avoid, and the probe
    // applies its own list when it is in.
    if (!ramDiskProbed) return;
    ApplyRamDiskList(UltraFilerRamDisks::List());
}

void UltraFilerWindow::ApplyRamDiskList(const std::vector<UltraFilerRamDisks::RamDisc>& discs) {
    // The Computer page's RAM disc cards follow the same list.
    const bool ramChanged = [&]() {
        if (discs.size() != knownRamDiscs.size()) return true;
        for (size_t i = 0; i < discs.size(); ++i)
            if (discs[i].mountPath != knownRamDiscs[i].mountPath ||
                discs[i].name != knownRamDiscs[i].name)
                return true;
        return false;
    }();
    knownRamDiscs = discs;
    if (ramChanged && computerShown) RefreshComputerPage();
    if (!folderTree) return;
    TreeNode* section = folderTree->FindNode(kRamNodeId);
    if (!section) return;

    std::set<std::string> mounted;
    for (const auto& disc : discs) mounted.insert(disc.mountPath);

    // Only what changed, like RefreshDriveNodes: rebuilding every row would
    // collapse a disc the user has open because another one was ejected.
    std::vector<std::string> gone;
    for (const std::string& id : treeRamDiskNodeIds)
        if (!mounted.count(id)) gone.push_back(id);
    for (const std::string& id : gone) {
        DropTreeSubtree(id);
        treeRamDiskNodeIds.erase(
                std::remove(treeRamDiskNodeIds.begin(), treeRamDiskNodeIds.end(), id),
                treeRamDiskNodeIds.end());
    }
    for (const auto& disc : discs) {
        if (std::find(treeRamDiskNodeIds.begin(), treeRamDiskNodeIds.end(),
                      disc.mountPath) != treeRamDiskNodeIds.end())
            continue;
        // Already a row elsewhere: on macOS and with ImDisk the disc is a
        // mounted volume, and may have been listed as a drive first. One row
        // per path - the node id is the path.
        if (folderTree->FindNode(disc.mountPath)) continue;
        std::string label = disc.name;
        if (disc.sizeBytes > 0)
            label += " (" + UltraFilerRamDisks::FormatSize(disc.sizeBytes) + ")";
        // The Windows fallback without ImDisk: say so wherever it is shown.
        if (!disc.trueRam) label += " - " + Tr("on disk");
        AddTreeFolderNode(kRamNodeId, disc.mountPath, label, "drive.png");
        if (folderTree->FindNode(disc.mountPath))
            treeRamDiskNodeIds.push_back(disc.mountPath);
    }

    // Empty stays hidden, like "Remote Drives" above it.
    const bool any = !treeRamDiskNodeIds.empty();
    folderTree->SetNodeVisible(section, any);
    if (any) folderTree->ExpandNode(section);
    folderTree->RequestRedraw();
    ScheduleTreeFit();
    SyncPinnedTreeRows();   // a pinned copy of a row just added takes its icon and name
}

void UltraFilerWindow::ConfirmEjectRamDisk(const std::string& mountPath) {
    if (!window) return;
    std::string name = mountPath;
    for (const auto& disc : UltraFilerRamDisks::List())
        if (disc.mountPath == mountPath) name = disc.name;
    // The answer on the button, the way the file display's own questions
    // put it: Eject, red, since everything on the disc goes with it.
    DialogConfig cfg;
    cfg.title = Tr("Eject RAM disc");
    cfg.dialogType = DialogType::Warning;
    cfg.message = TrF("Eject the RAM disc \"{0}\"?", name);
    cfg.details = Tr("Everything on it is deleted and cannot be recovered.");
    cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
    cfg.width = 480;
    cfg.height = 180;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) return;   // no dialogs: nothing is ejected unasked
    dialog->AddCustomButton(Tr("Eject"), DialogResult::Yes,
                            DialogButtonRole::DestructiveDefault);
    dialog->AddCustomButton(Tr("Cancel"), DialogResult::Cancel, DialogButtonRole::Cancel);
    dialog->onResult = [this, mountPath, name](DialogResult result) {
        if (result != DialogResult::Yes) return;
        // Tabs leave first: a display still listing the disc keeps no file
        // open, but it would show a folder that no longer exists.
        const std::string home = UserHomeDir();
        for (FilerTabState* state : FolderDisplayStates()) {
            if (!state->filer) continue;
            if (!IsPathInside(state->filer->GetPath(), mountPath)) continue;
            if (!home.empty()) state->filer->SetPath(home);
        }
        std::string error;
        if (!UltraFilerRamDisks::Eject(mountPath, error)) {
            UltraCanvasAlert::Error(error, Tr("Eject RAM disc"), nullptr, window.get());
            RefreshRamDiskNodes();   // it may be half gone
            return;
        }
        RefreshRamDiskNodes();
        // A disc that was a mounted volume (macOS, ImDisk) had its drive card
        // on the Computer page; the volume monitor would catch up, but only
        // when the platform reports the unmount.
        RefreshDriveNodes();
        if (statusLabel) statusLabel->SetText(TrF("RAM disc \"{0}\" ejected", name));
    };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
}

// ===== FOLDERS FROM THE FILES APP (iOS) =====

void UltraFilerWindow::AddFilesAppFolder() {
    if (!window || !FolderAccess::Supported()) return;
    const std::string path = UltraCanvasNativeDialogs::SelectFolder(
            Tr("Folder from the Files app"), "", window.get());
    if (path.empty()) return;   // cancelled
    const bool kept = FolderAccess::Remember(path);
    if (std::find(filesAppFolders.begin(), filesAppFolders.end(), path) ==
        filesAppFolders.end())
        filesAppFolders.push_back(path);
    RefreshFilesAppNodes();
    NavigateTo(path);
    // Without a bookmark it is open until UltraFiler quits, and the row
    // goes with it; better said now than found out at the next start.
    if (!kept && statusLabel)
        statusLabel->SetText(Tr("The folder is open until UltraFiler closes: "
                                "iOS did not let it be kept for later."));
}

void UltraFilerWindow::RefreshFilesAppNodes() {
    if (!folderTree) return;
    TreeNode* section = folderTree->FindNode(kFilesAppNodeId);
    if (!section) return;
    // Only what changed, like ApplyRamDiskList: rebuilding every row would
    // collapse a folder the user has open.
    std::vector<std::string> gone;
    for (const std::string& id : treeFilesAppNodeIds)
        if (std::find(filesAppFolders.begin(), filesAppFolders.end(), id) ==
            filesAppFolders.end())
            gone.push_back(id);
    for (const std::string& id : gone) {
        DropTreeSubtree(id);
        treeFilesAppNodeIds.erase(
                std::remove(treeFilesAppNodeIds.begin(), treeFilesAppNodeIds.end(), id),
                treeFilesAppNodeIds.end());
    }
    for (const std::string& path : filesAppFolders) {
        if (std::find(treeFilesAppNodeIds.begin(), treeFilesAppNodeIds.end(), path) !=
            treeFilesAppNodeIds.end())
            continue;
        // One row per path - the node id is the path - so a folder inside
        // another one already shown keeps the row it has.
        if (folderTree->FindNode(path)) continue;
        std::string label = PathToUtf8(PathFromUtf8(path).filename());
        if (label.empty()) label = path;
        AddTreeFolderNode(kFilesAppNodeId, path, label, "folder-brown.svg");
        if (folderTree->FindNode(path)) treeFilesAppNodeIds.push_back(path);
    }
    const bool any = !treeFilesAppNodeIds.empty();
    folderTree->SetNodeVisible(section, any);
    if (any) folderTree->ExpandNode(section);
    folderTree->RequestRedraw();
    ScheduleTreeFit();
    SyncPinnedTreeRows();
}

void UltraFilerWindow::RemoveFilesAppFolder(const std::string& path) {
    // Displays inside it leave first: once its access ends nothing there
    // can be listed any more.
    const std::string home = UserHomeDir();
    for (FilerTabState* state : FolderDisplayStates()) {
        if (!state->filer) continue;
        if (!IsPathInside(state->filer->GetPath(), path)) continue;
        if (!home.empty()) state->filer->SetPath(home);
    }
    FolderAccess::Forget(path);
    filesAppFolders.erase(std::remove(filesAppFolders.begin(), filesAppFolders.end(), path),
                          filesAppFolders.end());
    RefreshFilesAppNodes();
    if (statusLabel)
        statusLabel->SetText(TrF("\"{0}\" removed from the list - the folder is unchanged",
                                 PathToUtf8(PathFromUtf8(path).filename())));
}

void UltraFilerWindow::AddTreeRemoteDriveNode(const RemoteDrive& drive) {
    if (!folderTree) return;
    // No subfolder probe: it reads the local filesystem, which knows nothing
    // about a path on a server.
    // "FTPS: Backup NAS": what kind of server it is, in front of its name.
    TreeNodeData data = MakeFolderNodeData(
            drive.rootPath,
            RemoteDriveTreeLabel(drive.providerId, drive.serverUrl, drive.displayName),
            "cloud.svg");
    if (!folderTree->AddNode(kRemoteNodeId, data)) return;
    treeRemoteDriveNodeIds.push_back(drive.rootPath);
    // A drive opens like any other folder row. What is below it is fetched
    // when the row is expanded - or arrives on its own once the drive has
    // been opened in a display, because that listing comes back here too.
    AddRemoteTreePlaceholder(drive.rootPath);
}

void UltraFilerWindow::AddRemoteTreePlaceholder(const std::string& path) {
    if (!folderTree) return;
    if (treeChildrenLoaded.count(path)) return;   // its real children are in
    TreeNode* node = folderTree->FindNode(path);
    if (!node || !node->children.empty()) return;
    // Only for the expand button: hidden, so a row expanded before its
    // listing is in shows no "..." row under it - its own row slides the
    // loading bar instead (TreeNodeData::loading, LoadRemoteTreeChildren).
    TreeNodeData placeholder;
    placeholder.nodeId = PlaceholderId(path);
    placeholder.text = "...";
    placeholder.visible = false;
    folderTree->AddNode(path, placeholder);
}

void UltraFilerWindow::AddTreeRemoteFolderNode(const std::string& parentId,
                                               const std::string& path,
                                               const std::string& label) {
    if (!folderTree) return;
    if (!folderTree->AddNode(parentId,
                             MakeFolderNodeData(path, label, "folder-brown.svg")))
        return;
    // Offered rather than probed: asking whether a remote folder has
    // subfolders means listing it, which is a round trip per row, for every
    // row, before the user has asked to see any of them. The button is taken
    // away again by LoadRemoteTreeChildren when the listing turns out to hold
    // no folders.
    AddRemoteTreePlaceholder(path);
}

void UltraFilerWindow::LoadRemoteTreeChildren(const std::string& path,
                                              bool listingReady) {
    if (!folderTree || !remoteDrives) return;
    TreeNode* node = folderTree->FindNode(path);
    if (!node) return;   // the tree does not show this folder

    // Answers from the cache; a miss queues the fetch and comes back through
    // onListingArrived. Nothing here blocks on the network.
    std::vector<FilerEntry> entries;
    std::string error;
    if (!remoteDrives->List(path, entries, error)) {
        // The drive refused it - an account that is gone, a folder the server
        // will not list. Nothing below it, and no button promising there is.
        node->data.loading = false;
        folderTree->RemoveNode(PlaceholderId(path));
        folderTree->RequestRedraw();
        ScheduleTreeFit();
        return;
    }
    // Being fetched - for the first time, or again behind the rows it has:
    // the row slides the loading bar along its foot, as the folder display
    // does, until the answer is in (listingReady) and this runs again.
    const bool fetching = !listingReady && !remoteDrives->ListingStatus(path).empty();
    if (node->data.loading != fetching) {
        node->data.loading = fetching;
        folderTree->RequestRedraw();
    }

    std::vector<TreeChild> wanted;
    for (const FilerEntry& e : entries) {
        if (!e.isDirectory || e.isHidden || e.name.empty()) continue;
        // The drive spells each entry's path for us (MakeRemoteFilerPath over
        // the account id and what the server returned), so that is what the
        // row is keyed by - the same string the display and the history use.
        // The fallback is for an entry that arrived carrying only its name.
        const std::string childPath =
                e.path.empty() ? RemoteFilerChild(path, e.name) : e.path;
        if (!childPath.empty())
            wanted.push_back({childPath, e.name, "folder-brown.svg"});
    }

    // An empty answer before the listing is in is "not yet", not "no
    // subfolders": leave the row as it stands and wait to be called again.
    if (wanted.empty() && !listingReady) return;

    std::unordered_set<std::string> wantedPaths;
    for (const TreeChild& c : wanted) wantedPaths.insert(c.path);

    // Rows whose folder is no longer on the server. Collected before anything
    // is removed: dropping a row edits node->children.
    std::vector<std::string> gone;
    if (listingReady) {
        for (const std::unique_ptr<TreeNode>& child : node->children) {
            const std::string& id = child->data.nodeId;
            if (id.find(kPlaceholderSuffix) != std::string::npos) continue;
            if (!wantedPaths.count(id)) gone.push_back(id);
        }
    }
    for (const std::string& id : gone) DropTreeSubtree(id);

    // Rows already there keep their place and their own subtree: an arriving
    // listing is usually the same folders over again.
    bool added = false;
    for (const TreeChild& c : wanted) {
        if (folderTree->FindNode(c.path)) continue;
        AddTreeRemoteFolderNode(path, c.path, c.label);
        added = true;
    }
    // Appended rows would sit below the ones already there; the tree lists a
    // folder's children by name, as TreeChildrenOf sorts the local ones.
    if (added) folderTree->SortNodeChildren(path, false, true);

    if (listingReady) {
        // The real children are in. The placeholder goes last, because a node
        // whose last child is removed is demoted to a leaf and loses its
        // expanded state - and going last is also what turns a folder with
        // nothing below it back into the leaf it is.
        treeChildrenLoaded.insert(path);
        folderTree->RemoveNode(PlaceholderId(path));
    }
    if (added || !gone.empty() || listingReady) {
        folderTree->RequestRedraw();
        ScheduleTreeFit();
    }
}

void UltraFilerWindow::RefreshRemoteDriveNodes() {
    if (!folderTree || !remoteDrives) return;
    TreeNode* section = folderTree->FindNode(kRemoteNodeId);
    if (!section) return;

    // DropTreeSubtree, not RemoveNode: the rows below a drive are real folder
    // rows now, and the record that they were loaded has to go with them, or
    // the same drive added back would never be listed again.
    for (const std::string& id : treeRemoteDriveNodeIds)
        DropTreeSubtree(id);
    treeRemoteDriveNodeIds.clear();

    // A connected phone is not a configured drive: it has its row under
    // Computer (RefreshDeviceNodes).
    for (const RemoteDrive& d : remoteDrives->Drives())
        if (!d.isDevice) AddTreeRemoteDriveNode(d);

    // Empty stays hidden, like "Pinned" and "Cloud Storage": a section that
    // is only ever a header is noise.
    const bool any = !treeRemoteDriveNodeIds.empty();
    folderTree->SetNodeVisible(section, any);
    if (any) folderTree->ExpandNode(section);
    ApplyTreeColors();
    folderTree->RequestRedraw();
    ScheduleTreeFit();
    // A display on a drive that has just gone loses its log button.
    UpdateConnectionLogButton();
    // A drive added or removed has its card on the Computer page.
    if (computerShown) RefreshComputerPage();
    SyncPinnedTreeRows();   // a pinned copy of a row just added takes its icon and name
    ShowFavoritesPages();   // and a favorite on the drive is there, or no longer is
}

void UltraFilerWindow::ConfirmRemoveRemoteDrive(const std::string& rootPath) {
    if (!window || !remoteDrives) return;
    const std::string accountId = RemoteFilerAccountId(rootPath);
    RemoteDrive drive;
    if (accountId.empty() || !remoteDrives->Find(accountId, drive) || drive.isDevice) return;
    const std::string name = drive.displayName;
    // Transfers to or from it that have not finished: one waiting its turn is
    // dropped with the drive, so the question says so rather than letting an
    // upload vanish unannounced.
    long long transfers = 0;
    for (const RemoteTransfer& t : remoteDrives->PendingTransfers())
        if (t.accountId == accountId) ++transfers;

    DialogConfig cfg;
    cfg.title = Tr("Delete drive");
    cfg.dialogType = DialogType::Warning;
    cfg.message = TrF("Delete the drive \"{0}\" from UltraFiler?", name);
    std::string details = Tr("The files on the server are not touched. UltraFiler forgets the "
                             "drive's settings and its saved password; add the drive again to "
                             "reach the files.");
    if (transfers > 0)
        details += "\n" + TrN("{n} transfer to or from this drive has not finished; one still "
                              "waiting to start is dropped.",
                              "{n} transfers to or from this drive have not finished; those "
                              "still waiting to start are dropped.", transfers);
    cfg.details = details;
    cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
    cfg.width = 520;
    cfg.height = transfers > 0 ? 220 : 190;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) return;   // no dialogs: nothing is deleted unasked
    dialog->AddCustomButton(Tr("Delete"), DialogResult::Yes,
                            DialogButtonRole::DestructiveDefault);
    dialog->AddCustomButton(Tr("Cancel"), DialogResult::Cancel, DialogButtonRole::Cancel);
    dialog->onResult = [this, accountId, name](DialogResult result) {
        if (result != DialogResult::Yes || !remoteDrives) return;
        // Displays leave the drive first: one still on it would go on asking
        // for a drive that is no longer there.
        const std::string home = UserHomeDir();
        for (FilerTabState* state : FolderDisplayStates()) {
            if (!state->filer || state->filer->IsShowingFileList()) continue;
            if (RemoteFilerAccountId(state->filer->GetPath()) != accountId) continue;
            if (!home.empty()) state->filer->SetPath(home);
        }
        // Uploads that waited for a listing of one of its folders: there is
        // nowhere left for them to go.
        uploadsAwaitingListing.erase(
                std::remove_if(uploadsAwaitingListing.begin(), uploadsAwaitingListing.end(),
                               [&accountId](const UploadsAwaitingListing& u) {
                                   return RemoteFilerAccountId(u.folder) == accountId;
                               }),
                uploadsAwaitingListing.end());
        std::string error;
        const bool removed = remoteDrives->RemoveDrive(accountId, error);
        // The rows as the list now stands, whichever way it went.
        RefreshRemoteDriveNodes();
        if (!removed) {
            UltraCanvasAlert::Error(error, Tr("Delete drive"), nullptr, window.get());
            return;
        }
        UpdateStatusBar();
        if (statusLabel) statusLabel->SetText(TrF("Drive \"{0}\" deleted from UltraFiler", name));
    };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
}

void UltraFilerWindow::ConfigureRemoteDrive(const std::string& rootPath) {
#ifndef ULTRAFILER_HAS_ULTRACLOUD
    (void)rootPath;
    UltraCanvasAlert::Info(Tr("This build of UltraFiler was made without "
                           "UltraCloud, so it cannot carry FTP or cloud drives."),
                           Tr("Configure drive"), nullptr, window.get());
#else
    if (!window || !remoteDrives) return;
    const std::string accountId = RemoteFilerAccountId(rootPath);
    if (accountId.empty()) return;
    std::string error;
    // Opens the account store if a failure at start-up left it shut, as the
    // "+ Drive" menu does before its dialog.
    if (!remoteDrives->Reload(error)) {
        UltraCanvasAlert::Error(error, Tr("Configure drive"), nullptr, window.get());
        return;
    }
    std::shared_ptr<UltraCloud::CloudService> service = remoteDrives->Service();
    if (!service) {
        UltraCanvasAlert::Error(Tr("The drive list is not available."),
                                Tr("Configure drive"), nullptr, window.get());
        return;
    }
    // A sign-in from this dialog is a session of the connection log like one
    // from the add dialog, so a refused new password can be read step by step.
    std::shared_ptr<RemoteSignInLog> signInLog = remoteDrives->MakeSignInLog(Tr("Configure drive"));
    UltraCloud::AddAccountWatch watch;
    watch.onBegin = [signInLog](const UltraCloud::Account& account) {
        signInLog->Begin(account.providerId, account.displayName, account.serverUrl);
    };
    watch.onEnd = [signInLog](const UltraCloud::Account&, const UltraCloud::Result& result) {
        signInLog->End(result);
    };
    watch.cancelled = [signInLog]() { return signInLog->Cancelled(); };
    const bool shown = UltraCloud::ShowEditAccountDialog(
            window.get(), service, accountId,
            [this, accountId](const UltraCloud::Account& saved) {
                if (!remoteDrives) return;
                std::string reloadError;
                if (!remoteDrives->Reload(reloadError)) {
                    UltraCanvasAlert::Error(reloadError, Tr("Configure drive"),
                                            nullptr, window.get());
                    return;
                }
                // What the old server, user or password answered - a listing,
                // a refused sign-in - is no answer for the new ones.
                remoteDrives->InvalidateDrive(accountId);
                RefreshRemoteDriveNodes();
                // Every display on the drive reads it again, now with the
                // settings that were just saved; its tab takes the new name.
                for (FilerTabState* state : FolderDisplayStates()) {
                    if (!state->filer || state->filer->IsShowingFileList()) continue;
                    if (RemoteFilerAccountId(state->filer->GetPath()) != accountId) continue;
                    state->filer->Refresh();
                    const int index = TabIndexOf(state);
                    if (index >= 0 && tabbedContainer)
                        tabbedContainer->SetTabTitle(index, TabTitleFor(state->filer->GetPath()));
                }
                lastRemoteOperationError.clear();
                UpdateStatusBar();
                if (statusLabel)
                    statusLabel->SetText(TrF("Drive \"{0}\" saved", saved.displayName));
            },
            Tr("Configure drive"), std::move(watch));
    if (!shown) {
        UltraCanvasAlert::Error(Tr("This drive's settings cannot be read - its account is "
                                   "no longer in the drive list, or this build does not "
                                   "know its kind of server."),
                                Tr("Configure drive"), nullptr, window.get());
    }
#endif
}

void UltraFilerWindow::RefreshFolderEverywhere(const std::string& folder) {
    if (folder.empty()) return;
    if (IsRemoteFilerPath(folder)) {
        if (!remoteDrives) return;
        // Asked of the server again, ahead of what is queued. The displays
        // and the tree keep what they show meanwhile, with the loading bar
        // sliding along, and onListingArrived brings both in line with the
        // answer - files added or deleted from another device among it.
        remoteDrives->RefreshFolder(folder);
        RefreshRemoteFolderDisplays(folder);
        LoadRemoteTreeChildren(folder, /*listingReady=*/false);
        UpdateStatusBar();
        return;
    }
    // A computer of the Network section: its shares, listed again.
    if (IsNetworkServerPath(folder)) {
        QueueNetworkShares(folder);
        return;
    }
    // A folder on this computer: its rows in the tree, and every display
    // showing it (the same pass as for a drive's folder, which compares
    // paths and nothing more).
    RefreshTreeFolder(folder);
    RefreshRemoteFolderDisplays(folder);
}

void UltraFilerWindow::ShowRemoteFileError(const std::string& path, const std::string& why,
                                           RemoteFailure failure) {
    if (!window || path.empty()) return;
    if (failure != RemoteFailure::NotFound && failure != RemoteFailure::Lasting) return;
    // Once for this selection: the pane is brought up to date again and
    // again while the same file stays selected.
    if (remoteFileAlertPath == path) return;
    remoteFileAlertPath = path;
    const std::string name = RemoteFilerName(path);
    AlertOptions alert;
    alert.severity = AlertSeverity::Error;
    alert.parent = window.get();
    if (failure == RemoteFailure::NotFound) {
        alert.title = Tr("File not found");
        alert.message = TrF("\"{0}\" is no longer on the drive.", name);
        alert.details = Tr("It was deleted, moved or renamed since the folder was listed - "
                           "from another device, perhaps. The folder is read again.");
    } else {
        alert.title = Tr("Cannot open the file");
        alert.message = TrF("\"{0}\" could not be fetched from the drive.", name);
        alert.details = why.empty() ? std::string() : why + "\n";
        alert.details += Tr("Every step of the connection, with the error codes, is in "
                            "the connection log - the round network button in the bottom-left "
                            "corner of the folder display.");
    }
    if (failure == RemoteFailure::NotFound && !why.empty())
        alert.details = why + "\n" + alert.details;
    // A file that is gone: the listing that still shows it is out of date,
    // and is read again so the file leaves the display rather than inviting
    // another click. Revalidate, not RefreshFolder: the failure just recorded
    // stays, so the selection still on the file does not fetch it again.
    const std::string folder =
            failure == RemoteFailure::NotFound ? RemoteFilerParent(path) : std::string();
    auto show = [this, alert, folder]() {
        if (!folder.empty() && remoteDrives) {
            remoteDrives->Revalidate(folder);
            RefreshRemoteFolderDisplays(folder);
            LoadRemoteTreeChildren(folder, /*listingReady=*/false);
        }
        UltraCanvasAlert::Show(alert);
    };
    // After the event being handled - a click, a key - has run its course:
    // this runs in the middle of a selection change, and neither a display
    // read again nor a dialog taking the input belongs there.
    UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { show(); return; }
    auto alive = probeAlive;
    app->PostToUIThread([alive, show]() {
        if (!alive->load()) return;   // the window closed meanwhile
        show();
    });
}

namespace {

// Whether a file of this name starts something when the system "opens" it:
// a program, a script, an installer, a shortcut. A file fetched from a drive
// is not started on a double-click - on Windows the system's opener runs
// such a file, whatever server it came from.
bool IsProgramOrLauncherName(const std::string& name) {
    std::string ext;
    const auto dot = name.find_last_of('.');
    if (dot != std::string::npos && dot + 1 < name.size()) ext = name.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    static const char* const kLaunching[] = {
        "exe", "com", "bat", "cmd", "msi", "msp", "scr", "pif", "cpl", "lnk", "url",
        "js", "jse", "vbs", "vbe", "wsf", "wsh", "ps1", "psm1", "hta", "reg", "inf",
        "scf", "jar", "app", "desktop", "sh", "bash", "zsh", "csh", "command", "run",
        "appimage", "webloc", "workflow", "pkg", "dmg", "deb", "rpm"};
    for (const char* launching : kLaunching)
        if (ext == launching) return true;
    return false;
}

} // namespace

void UltraFilerWindow::OpenRemoteFile(const FilerEntry& entry) {
    if (!window || !remoteDrives || entry.isDirectory || !IsRemoteFilerPath(entry.path)) return;
    const std::string name = entry.name.empty() ? RemoteFilerName(entry.path) : entry.name;
    if (entry.category == FilerFileCategory::Executable || entry.isShortcut ||
        IsProgramOrLauncherName(name)) {
        UltraCanvasAlert::Info(
                TrF("\"{0}\" is a program, a script or a launcher. UltraFiler does not start one "
                    "straight from a drive: copy it to this computer first, and start it "
                    "there if you trust it.", name),
                Tr("Open a file from a drive"), nullptr, window.get());
        return;
    }
    const std::string root = UltraFilerRemoteDrives::OpenCopyDirectory();
    if (root.empty()) {
        UltraCanvasAlert::Error(Tr("There is no folder to fetch the file into: the cache "
                                   "folder cannot be written."),
                                Tr("Open a file from a drive"), nullptr, window.get());
        return;
    }
    if (!remoteOpenCopiesSwept) {
        remoteOpenCopiesSwept = true;
        UltraFilerRemoteDrives::SweepOpenCopies();
    }
    // One folder per file and version - a file replaced on the server has
    // another size or date, and so another folder.
    const fs::path folder = PathFromUtf8(root) /
            PathFromUtf8(RemotePreviewCacheKey(entry.path, entry.size, entry.modifiedTime));
    const std::string folderUtf8 = PathToUtf8(folder);
    if (remoteOpensWaiting.count(folderUtf8)) {
        if (statusLabel)
            statusLabel->SetText(TrF("\"{0}\" is still being fetched from the drive", name));
        return;
    }
    // Fetched before, completely - the marker is written once it was - and
    // unchanged on the server since: that copy is opened again, with what
    // was changed in it since.
    std::error_code ec;
    if (fs::exists(folder / ".complete", ec)) {
        for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().filename() == ".complete") continue;
            std::error_code fec;
            if (!it->is_regular_file(fec) || fec) continue;
            OpenRemoteCopy(PathToUtf8(it->path()), name);
            return;
        }
    }
    // Anything else in it is what a fetch that did not finish left.
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
    if (ec) {
        UltraCanvasAlert::Error(TrF("The folder to fetch \"{0}\" into cannot be made: {1}",
                                    name, ec.message()),
                                Tr("Open a file from a drive"), nullptr, window.get());
        return;
    }
    // A download like any other: in the queue, on the status line with its
    // progress, and asked about if the window is closed before it is in.
    std::string savedAs, error;
    if (!remoteDrives->Download(entry.path, folderUtf8, savedAs, error)) {
        UltraCanvasAlert::Error(error, Tr("Open a file from a drive"), nullptr, window.get());
        return;
    }
    remoteOpensWaiting[folderUtf8] = RemoteOpenWaiting{entry.path, savedAs};
    if (statusLabel)
        statusLabel->SetText(TrF("Fetching \"{0}\" from the drive to open it…", name));
}

void UltraFilerWindow::OpenRemoteCopy(const std::string& localFile, const std::string& name) {
    if (!window) return;
    std::string error;
    window->ShowBusyPointer(UltraCanvasWindowBase::kBusyPointerDelayMs,
                            UltraCanvasWindowBase::kBusyPointerHoldMs);
    if (!FileAssociations::OpenWithDefaultApplication({localFile}, error)) {
        window->HideBusyPointer();
        UltraCanvasAlert::Error(error.empty() ? TrF("No program on this computer opens \"{0}\".", name)
                                              : error,
                                Tr("Open a file from a drive"), nullptr, window.get());
        return;
    }
    // Said, because nothing else says it: the program shows a file of the
    // same name, and saving in it writes to this computer only.
    if (statusLabel)
        statusLabel->SetText(TrF("Opened a copy of \"{0}\" - changes to it are not saved to "
                                 "the drive", name));
}

void UltraFilerWindow::WireRemoteDriveHooks(UltraCanvasFilerWidget* widget) {
    if (!widget) return;
    // Recognising a remote path costs a string comparison and is asked before
    // any std::filesystem call, which is the point: a path on a server must
    // never be handed to the local filesystem first.
    widget->isRemotePath = [](const std::string& path) {
        return IsRemoteFilerPath(path);
    };
    if (!remoteDrives) return;
    // Answers from the drives' cache. It never blocks: a folder that has not
    // been fetched lists empty for the moment, and the arriving listing
    // refreshes the display (see onListingArrived, set in Initialize).
    widget->remoteListing = [this](const std::string& path,
                                   std::vector<FilerEntry>& out,
                                   std::string& error) {
        if (!remoteDrives->List(path, out, error)) return false;
        AttachRemoteThumbnails(out);
        return true;
    };
    // What that fetch is waiting for - queued behind other requests, or on
    // the server - while the display slides its bar along the foot. A tab's
    // display hands it to the status bar (WireFilerCallbacks).
    widget->remoteListingStatus = [this](const std::string& path) {
        return remoteDrives->ListingStatus(path);
    };
    // Files dropped onto a remote folder shown in the display: uploaded the
    // way a drop on the drive's tree row uploads, with the status bar saying
    // how many went up and why any did not.
    widget->remoteUpload = [this](const std::string& folder,
                                  const std::vector<std::string>& files,
                                  std::string& error) {
        return UploadToRemoteFolder(folder, files, error) > 0;
    };
    // And the way back: a drive's entries dropped on a local folder shown in
    // the display are fetched into it, with the same accounting on the status
    // bar. Without this the drag that most obviously means "copy this off the
    // server" reached std::filesystem with an ultracloud:// path.
    widget->remoteDownload = [this](const std::string& folder,
                                    const std::vector<std::string>& files,
                                    std::string& error) {
        return DownloadToLocalFolder(folder, files, error) > 0;
    };

    // The three changes a drive can take. Each is queued and answered at once;
    // what the server said arrives through onOperationFinished.
    widget->remoteDelete = [this](const std::vector<FilerEntry>& victims,
                                  std::string& error) {
        // One operation per entry, because the provider verb is per entry -
        // and the queue keeps them in order, so the refresh that follows the
        // last one shows the result of all of them.
        bool anyQueued = false;
        for (const FilerEntry& e : victims) {
            std::string one;
            if (remoteDrives->Submit(RemoteOperation::Delete, e.path, std::string(),
                                     e.isDirectory, one)) {
                anyQueued = true;
            } else if (error.empty()) {
                error = one;   // the first refusal is the one worth showing
            }
        }
        return anyQueued;
    };
    widget->remoteRename = [this](const std::string& path,
                                  const std::string& newName,
                                  std::string& error) {
        // The entry's own kind does not matter to a rename; false is fine.
        if (!remoteDrives->Submit(RemoteOperation::Rename, path, newName, false, error))
            return false;
        // Its thumbnail source goes with it (a failed rename leaves the file
        // without one until it is uploaded again - nothing worse).
        if (remoteThumbnails.Rename(path, RemoteFilerChild(RemoteFilerParent(path), newName)))
            SaveRemoteThumbnailSources();
        return true;
    };
    widget->remoteMakeDirectory = [this](const std::string& folderPath,
                                         const std::string& name,
                                         std::string& error) {
        return remoteDrives->Submit(RemoteOperation::MakeDirectory, folderPath,
                                    name, true, error);
    };
}

void UltraFilerWindow::RefreshRemoteFolderDisplays(const std::string& folderPath) {
    if (folderPath.empty()) return;
    for (FilerTabState* tab : FolderDisplayStates()) {
        if (tab->filer && !tab->filer->IsShowingFileList() &&
            tab->filer->GetPath() == folderPath)
            tab->filer->Refresh();
    }
    if (folderPreview && folderPreview->GetPath() == folderPath)
        folderPreview->Refresh();
}

void UltraFilerWindow::RunSearch(const std::string& query,
                                 const FilerFindTextOptions* findText) {
    const bool inContents = findText != nullptr;
    const bool matchCase = inContents && findText->matchCase;
    std::vector<std::string> filePatterns;
    if (inContents) filePatterns = SplitFilePatterns(findText->filePattern);

    // The results are shown in the folder display, so a search leaves the
    // History / Favorites views.
    ShowBrowsingView();
    if (!filer) return;

    // Whatever was being scanned belonged to the previous query.
    StopSubfolderSearch();

    if (query.empty()) {
        // Back to the normal folder display (SetPath leaves file-list mode).
        if (filer->IsShowingFileList()) filer->SetPath(filer->GetPath());
        searchStatus.clear();
        searchQueryText.clear();
        UpdateScanButton();
        UpdateStatusBar();
        return;
    }

    const std::string root = filer->GetPath();
    if (root.empty()) return;
    FilerTabState* tab = ActiveTabState();
    if (!tab) return;

    // Recorded before the display is touched: dropping the name filter below
    // makes the filer report a refresh, and the handler for that puts the
    // filer's (now empty) filter text back into the search field unless the
    // tab is already known to be showing a search.
    tab->searchQuery = query;
    tab->searchInContents = inContents;
    searchTab = tab;
    searchQueryText = query;
    searchInContents = inContents;
    // Appended to the query in the status line (" in *.txt; *.md, match
    // case"), so it keeps its leading space; the words are translated.
    searchFindQualifier.clear();
    if (!filePatterns.empty()) {
        std::string patterns;
        for (size_t i = 0; i < filePatterns.size(); ++i)
            patterns += (i ? "; " : "") + filePatterns[i];
        searchFindQualifier = " " + TrF("in {0}", patterns);
    }
    if (matchCase) searchFindQualifier += ", " + Tr("match case");
    searchResultsShown = false;
    // A Find text query is not a name filter: the field stays empty rather
    // than suggesting that Enter would repeat this search. (Programmatic
    // SetText fires no onTextChanged, so this ends no search.)
    if (inContents && searchInput) searchInput->SetText("");

    // The scan results replace the as-you-type folder filter — they are an
    // explicit file list, not a narrowed folder listing.
    filer->SetNameFilter("");

    std::string needle = query;
    if (inContents) {
        if (!matchCase)
            std::transform(needle.begin(), needle.end(), needle.begin(), FoldAsciiCase);
    } else
        std::transform(needle.begin(), needle.end(), needle.begin(), ToLowerChar);
    filer->SetOpenPathMenuItemVisible(true, Tr("Open path (in new tab)"));
    // An empty result display right away: the folder listing the search was
    // typed against is not what the search is about, and the first matches
    // land in this display a moment later.
    filer->ShowFileList({});

    searchState = std::make_shared<SubfolderSearchState>();
    const uint64_t generation = ++searchGeneration;
    searchStatus = inContents
            ? TrF("Searching files for the text \"{0}\"{1} ...", query, searchFindQualifier)
            : TrF("Searching \"{0}\"{1} ...", query, searchFindQualifier);
    UpdateScanButton();
    UpdateStatusBar();

    // The search sees what the display shows: with hidden files listed it
    // enters hidden folders too (AppData, .config), otherwise it leaves them
    // out - and says so when it is done, rather than finding nothing silently.
    const bool includeHidden = filer->GetShowHiddenFiles();
    auto state = searchState;
    auto alive = probeAlive;
    searchWorker = std::thread([this, state, alive, root, needle, inContents, matchCase,
                                filePatterns, includeHidden, generation]() {
        SubfolderSearchWorkerMain(state, alive, root, needle, inContents, matchCase,
                                  filePatterns, includeHidden, generation);
    });
}

void UltraFilerWindow::OpenFindTextDialog() {
    const std::string folder = filer ? filer->GetPath() : std::string();
    if (folder.empty()) return;
    // The walk reads the local file system; a remote drive's folders are
    // only reachable through its connection.
    if (IsRemoteFilerPath(folder)) {
        UltraCanvasAlert::Info(Tr("Find text searches local folders only."),
                               Tr("Find text"), nullptr, window.get());
        return;
    }
    ShowFindTextDialog(lastFindText,
            [this](const FilerFindTextOptions& options) {
                lastFindText = options;
                RunSearch(options.text, &options);
            },
            window.get());
}

void UltraFilerWindow::SubfolderSearchWorkerMain(
        std::shared_ptr<SubfolderSearchState> state,
        std::shared_ptr<std::atomic<bool>> alive,
        std::string root, std::string needle, bool inContents, bool matchCase,
        std::vector<std::string> filePatterns, bool includeHidden,
        uint64_t generation) {
    // Hands the batch collected so far to the UI thread. Only one is ever in
    // flight: a walk over a fast local tree finds matches far quicker than the
    // display can absorb them, and every posted batch costs a stat per path
    // plus a re-sort of what is already listed.
    auto post = [&](bool force) {
        if (state->drainPosted.exchange(true) && !force) return;
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, state, alive, generation]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            DrainSubfolderSearch(state, generation);
        });
    };

    struct PendingDir { fs::path path; int depth; };
    std::vector<PendingDir> stack;
    stack.push_back({PathFromUtf8(root), 0});
    auto lastPost = std::chrono::steady_clock::now();

    try {
        while (!stack.empty() && !state->cancelled.load()) {
            const PendingDir dir = stack.back();
            stack.pop_back();

            std::error_code ec;
            fs::directory_iterator it(
                    dir.path, fs::directory_options::skip_permission_denied, ec);
            const fs::directory_iterator end;
            if (ec) continue;   // vanished, unreadable, not a directory any more

            std::vector<std::string> found;
            // Moves `found` into the shared state; true once the result cap
            // is reached and the walk has to end.
            auto publish = [&]() {
                const size_t total = state->matches.load() + found.size();
                bool truncated = false;
                if (total >= kMaxSearchResults) {
                    // Bounded so a match-everything query on a huge tree cannot
                    // grow the result list without end.
                    if (found.size() > kMaxSearchResults - state->matches.load())
                        found.resize(kMaxSearchResults - state->matches.load());
                    truncated = true;
                }
                if (!found.empty()) {
                    std::lock_guard<std::mutex> lk(state->mutex);
                    state->matches.fetch_add(found.size());
                    state->pending.insert(state->pending.end(),
                                          std::make_move_iterator(found.begin()),
                                          std::make_move_iterator(found.end()));
                    found.clear();
                }
                if (truncated) state->truncated.store(true);
                return truncated;
            };
            bool stop = false;
            for (; it != end; it.increment(ec)) {
                if (ec || state->cancelled.load()) break;
                const fs::path p = it->path();
                std::error_code dec;
                // A symlink is never followed — and on Windows a directory
                // junction is one, which is what kept the old recursive walk
                // going in circles through the profile's compatibility links.
                const bool link = it->is_symlink(dec) && !dec;
                dec.clear();
                const bool isDir = !link && it->is_directory(dec) && !dec;
                // Consistent with the display: hidden entries are neither
                // reported nor entered unless it shows hidden files. A hidden
                // folder left out is counted, so the end of the search can say
                // where it did not look (AppData holds half of what a Windows
                // profile keeps).
                if (!includeHidden && IsHiddenFileSystemEntry(p)) {
                    if (isDir) {
                        if (state->hiddenFoldersSkipped.fetch_add(1) < 3) {
                            std::lock_guard<std::mutex> lk(state->mutex);
                            state->hiddenFolderNames.push_back(PathToUtf8(p.filename()));
                        }
                    }
                    continue;
                }

                if (isDir && dir.depth < kMaxSearchDepth)
                    stack.push_back({p, dir.depth + 1});

                if (!inContents) {
                    const std::string name = PathToUtf8(p.filename());
                    std::string lower = name;
                    std::transform(lower.begin(), lower.end(), lower.begin(), ToLowerChar);
                    if (lower.find(needle) != std::string::npos)
                        found.push_back(PathToUtf8(p));
                    continue;
                }

                // Find text: only regular files are read - never a folder, a
                // link (see above) or a device - and never an oversized one.
                if (isDir || link) continue;
                // The file pattern is checked first: it costs no disk access.
                if (!FileNameMatchesPatterns(PathToUtf8(p.filename()), filePatterns))
                    continue;
                dec.clear();
                if (!it->is_regular_file(dec) || dec) continue;
                const uintmax_t size = it->file_size(dec);
                if (dec || size == 0 || size > kMaxContentSearchFileBytes) continue;
                state->filesRead.fetch_add(1);
                if (FileContainsText(p, needle, !matchCase, state->cancelled))
                    found.push_back(PathToUtf8(p));

                // Reading a folder of large files takes a while: matches and
                // the files-read count reach the display while it goes on,
                // not only once the folder is done.
                const auto now = std::chrono::steady_clock::now();
                if (now - lastPost >= std::chrono::milliseconds(kSearchBatchMs)) {
                    lastPost = now;
                    if (publish()) { stop = true; break; }
                    post(false);
                }
            }

            state->foldersScanned.fetch_add(1);
            if (stop || publish()) break;

            const auto now = std::chrono::steady_clock::now();
            if (now - lastPost >= std::chrono::milliseconds(kSearchBatchMs)) {
                lastPost = now;
                post(false);
            }
        }
    } catch (const std::exception&) {
        // A walk must never take the application down: whatever the platform
        // layer threw, the search ends with what it has.
    } catch (...) {
    }

    state->finished.store(true);
    post(true);
}

void UltraFilerWindow::DrainSubfolderSearch(
        std::shared_ptr<SubfolderSearchState> state, uint64_t generation) {
    // A batch from a scan that was cancelled or superseded meanwhile.
    if (!state || state != searchState || generation != searchGeneration) return;
    state->drainPosted.store(false);

    std::vector<std::string> batch;
    {
        std::lock_guard<std::mutex> lk(state->mutex);
        batch.swap(state->pending);
    }

    // The results belong to one tab; when the user moves on, the scan has
    // nothing left to fill and stops (keeping what it already found).
    if (!searchTab || !IsActiveTab(searchTab) || !searchTab->filer ||
        searchTab->searchQuery != searchQueryText) {
        StopSubfolderSearch();
        return;
    }

    if (!batch.empty()) {
        if (searchResultsShown) searchTab->filer->AppendToFileList(batch);
        else {
            searchTab->filer->ShowFileList(batch);
            searchResultsShown = true;
        }
    }

    const size_t matches = state->matches.load();
    const size_t folders = state->foldersScanned.load();
    const bool done = state->finished.load();
    const bool truncated = state->truncated.load();

    if (searchInContents) {
        const size_t files = state->filesRead.load();
        if (!done) {
            searchStatus = TrF("Searching files for the text \"{0}\"{1} - {2}, {3}", searchQueryText, searchFindQualifier,
                               TrN("{n} file found", "{n} files found", matches),
                               TrN("{n} file read", "{n} files read", files));
        } else {
            // Each count in the language's plural form; the rest goes in as
            // {0}.. after TrN has picked the form.
            const std::string read = LocalisationDetail::Substitute(
                    TrN("{n} file read in {0}", "{n} files read in {0}",
                        static_cast<long long>(files)),
                    {TrN("{n} folder", "{n} folders", static_cast<long long>(folders))});
            searchStatus = LocalisationDetail::Substitute(
                    TrN("{n} file contains \"{0}\"{1} - {2}", "{n} files contain \"{0}\"{1} - {2}",
                        static_cast<long long>(matches)),
                    {searchQueryText, searchFindQualifier, read});
        }
    } else if (!done) {
        searchStatus = TrF("Searching \"{0}\" - {1}, {2}", searchQueryText,
                           TrN("{n} result", "{n} results", matches),
                           TrN("{n} folder scanned", "{n} folders scanned", folders));
    } else {
        searchStatus = LocalisationDetail::Substitute(
                TrN("{n} result for \"{0}\" in {1}", "{n} results for \"{0}\" in {1}",
                    static_cast<long long>(matches)),
                {searchQueryText,
                 TrN("{n} folder", "{n} folders", static_cast<long long>(folders))});
    }
    if (done && truncated)
        searchStatus += " " + TrF("(stopped at {0})", kMaxSearchResults);

    // Hidden folders the walk left out, because the display hides hidden
    // files: said in the status line, and - when nothing was found - in the
    // middle of the display, where "No entries" alone read as "not there".
    const size_t hiddenSkipped = state->hiddenFoldersSkipped.load();
    if (done && hiddenSkipped > 0) {
        std::string names;
        {
            std::lock_guard<std::mutex> lk(state->mutex);
            for (size_t i = 0; i < state->hiddenFolderNames.size(); ++i)
                names += (i ? ", " : "") + state->hiddenFolderNames[i];
        }
        if (hiddenSkipped > state->hiddenFolderNames.size()) names += ", ...";
        const std::string skipped = LocalisationDetail::Substitute(
                TrN("{n} hidden folder was not searched ({0})",
                    "{n} hidden folders were not searched ({0})",
                    static_cast<long long>(hiddenSkipped)), {names});
        searchStatus += " - " + skipped;
        if (matches == 0 && searchTab && searchTab->filer)
            searchTab->filer->SetFileListEmptyMessage(
                    TrF("No match for \"{0}\".", searchQueryText) + "\n" + skipped + ".\n" +
                    // The menu's and the settings' own names, so the hint
                    // says what stands there in every language.
                    TrF("Turn on {0} (context menu > {1}) or\n{2} to search them too.",
                        Tr("Hidden files"), Tr("Display"),
                        Tr("Settings") + " > " + Tr("Display") + " > " + Tr("Files") +
                                " > " + Tr("Show hidden files")));
    } else if (done && matches == 0 && searchTab && searchTab->filer) {
        searchTab->filer->SetFileListEmptyMessage(
                TrF("No match for \"{0}\" in {1}.", searchQueryText,
                    TrN("{n} folder", "{n} folders", static_cast<long long>(folders))));
    }

    if (done) {
        // The worker is on its way out (it posted this batch as its last act).
        if (searchWorker.joinable()) searchWorker.join();
        searchState.reset();
        searchTab = nullptr;   // the results stay; nothing points at the tab
    }
    UpdateScanButton();
    UpdateStatusBar();
}

void UltraFilerWindow::StopSubfolderSearch() {
    ReapSearchWorkers(false);
    if (!searchState && !searchWorker.joinable()) return;
    const bool wasRunning = static_cast<bool>(searchState);
    if (searchState) searchState->cancelled.store(true);
    // Deliberately not joined here: the walk may be inside a directory read
    // that takes its time (an unresponsive network volume), and making the
    // window wait for it is exactly the freeze this whole change removes. The
    // thread is set aside and joined once it reports itself finished — at the
    // latest when the window closes.
    if (searchWorker.joinable())
        retiredSearches.push_back({std::move(searchWorker), searchState});
    searchState.reset();
    searchTab = nullptr;
    // Batches the worker managed to queue before it noticed the cancel are
    // dropped by the generation bump rather than landing in the next search.
    ++searchGeneration;
    if (wasRunning && !searchQueryText.empty()) {
        searchStatus = searchInContents
                ? TrF("Text search for \"{0}\"{1} stopped", searchQueryText, searchFindQualifier)
                : TrF("Search for \"{0}\"{1} stopped", searchQueryText, searchFindQualifier);
        UpdateStatusBar();
    }
    UpdateScanButton();
}

void UltraFilerWindow::ReapSearchWorkers(bool waitForAll) {
    for (auto it = retiredSearches.begin(); it != retiredSearches.end(); ) {
        // A worker that has set `finished` is on its way out, so this join
        // returns immediately; the others are left for the next round.
        if (!waitForAll && it->state && !it->state->finished.load()) {
            ++it;
            continue;
        }
        if (it->thread.joinable()) it->thread.join();
        it = retiredSearches.erase(it);
    }
}

void UltraFilerWindow::ApplyScanButtonFit() {
    // Off the layout pass that gave the box its width: see UltraFilerCommandRow.
    // A one-shot timer is this window's usual way of saying "next turn of the
    // event loop" (see ArmFolderPreviewDelay).
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) { UpdateScanButton(); return; }
    if (scanFitTimer != InvalidTimerId) return;   // one is already pending
    scanFitTimer = app->StartTimer(1, false, [this](TimerId) {
        scanFitTimer = InvalidTimerId;
        UpdateScanButton();
    });
}

UltraFilerWindow::ScanButtonForm UltraFilerWindow::FitScanButton(const std::string& words) const {
    const float room = searchBox->GetContentArea().width;
    IRenderContext* rc = searchInput->GetRenderContext();
    if (room <= 0.0f || !rc) return ScanButtonForm::Icon;   // its first width comes back here

    const TextInputStyle& field = searchInput->GetStyle();
    rc->PushState();
    rc->SetFontFace(field.fontStyle.fontFamily, field.fontStyle.fontWeight, FontSlant::Normal);
    rc->SetFontSize(UiFontSize());
    const float typed = static_cast<float>(rc->GetTextLineWidth(searchInput->GetText()));
    const float label = static_cast<float>(rc->GetTextLineWidth(words));
    rc->PopState();

    // What was typed comes first: the words stand beside it only while all of
    // it is in sight - with room for the caret and the next character. A text
    // longer than the field scrolls in it as ever.
    const float fieldWidth = std::max(kFieldLeastWidth,
            typed + field.paddingLeft + field.paddingRight + UiFontSize());
    const float wordsWidth = label + scanButton->GetTotalPaddingHorizontal() +
                             scanButton->GetTotalBorderHorizontal();
    if (fieldWidth + kScanGap + wordsWidth <= room) return ScanButtonForm::Words;
    if (kFieldLeastWidth + kScanGap + kScanIconWidth <= room) return ScanButtonForm::Icon;
    return ScanButtonForm::Hidden;
}

void UltraFilerWindow::UpdateScanButton() {
    if (!scanButton || !searchBox || !searchInput) return;
    const bool searching = static_cast<bool>(searchState);
    // Nothing to search for and nothing running: the field is a plain search
    // field again and gets its full width back.
    if (!searching && searchInput->GetText().empty()) {
        scanButton->SetVisible(false);
        return;
    }
    // The button gives way to the text typed next to it, never the other way
    // round: its words turn into an icon, as the bar's captions do, and where
    // even that would leave no readable field it goes - Enter still starts
    // the scan, and the filer still offers it in the middle of an empty
    // result.
    const std::string words = searching ? Tr("Stop") : Tr("Scan sub folder");
    const ScanButtonForm form = FitScanButton(words);
    scanButton->SetVisible(form != ScanButtonForm::Hidden);
    if (form == ScanButtonForm::Hidden) return;
    // Guarded: while a scan runs this is called with every batch of results,
    // and each set here would invalidate the command bar's layout again.
    const bool changed = searching != scanButtonStops;
    if (changed || form != scanButtonForm) {
        scanButtonForm = form;
        const bool icon = form == ScanButtonForm::Icon;
        if (icon) scanButton->SetIcon(IconPath(searching ? "circle-stop.svg" : "menu/folder-tree.svg"));
        else scanButton->SetIcon(std::shared_ptr<UCImage>());   // none: an empty path still takes its room
        scanButton->SetText(icon ? std::string() : words);
        scanButton->SetAccessibleName(words);
        scanButton->InvalidateLayout();
    }
    if (changed || scanButton->GetTooltip().empty()) {
        scanButtonStops = searching;
        scanButton->SetTooltip(searching
                ? Tr("Stop the sub-folder scan")
                : Tr("Search every sub folder of this folder (Enter)"));
        ApplyScanButtonColors();
    }
}

// ===== COMMAND BAR (New / clipboard / rename / delete / search / sort / view / preview) =====

std::shared_ptr<UltraCanvasContainer> UltraFilerWindow::BuildCommandBar() {
    auto row = std::make_shared<UltraFilerCommandRow>("ufl-command-bar");
    NeverScroll(*row);
    StyleToolRow(row);
    row->onWidthChanged = [this]() {
        if (commandBarFitPosted) return;
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        commandBarFitPosted = true;
        auto alive = probeAlive;
        app->PostToUIThread([this, alive]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            commandBarFitPosted = false;
            FitCommandBar();
        });
    };
    commandBarRow = row;
    row->SetPadding(2, 8, 6, 8);
    row->SetBorderBottom(1, Look().line);

    // The file commands work on the folder display and its selection, so each
    // of them leaves the History / Favorites views first - the change they
    // make has to be visible (an inline rename editor especially).
    {
        // "New folder ▾" split button (replaces the New folder / New file
        // pair): the primary section is the folder — the same action as the
        // folder display's "New > Folder" (Ctrl+F) — and the arrow opens a
        // menu with the same entries as the context menu's "New >" submenu.
        // Either way the search ends first (ResetSearchState inside the
        // commands): the fresh entry has to be visible and its rename editor
        // reachable, which a filtered listing or a result display cannot
        // guarantee.
        // As wide as its text, which another language makes longer ("Nouveau
        // dossier"): the arrow's section takes what its icon needs (ratio 0),
        // the primary one the rest.
        newButton = MakeToolButton("ufl-new", Tr("New folder"), "add-folder.svg",
                0, [this]() { CreateNewFolderCommand(); });
        newButton->SetSplitEnabled(true);
        newButton->SetSplitRatio(0.0f);
        // The arrow is the dropdown icon, not a "▾" glyph: a text renderer
        // draws that at a fraction of the button around it, small enough that
        // the section did not read as "this opens a menu" at all. The icon is
        // drawn as a mask (MakeToolButton's flag covers both sections), so the
        // secondary icon colors are what it is painted in.
        newButton->SetSplitSecondaryText("");
        newButton->SetSplitSecondaryIcon(IconPath("dropdown.svg"));
        newButton->SetSplitSecondaryIconSize(14, 14);
        ApplyNewButtonColors();
        newButton->onSecondaryClick = [this]() { ShowNewEntryMenu(); };
        newButton->SetTooltip(Tr("New folder (Ctrl+F) — the arrow lists more kinds"));
        row->AddChild(newButton);
    }

    auto sep1 = std::make_shared<UltraCanvasLabel>("ufl-sep1", 0, 0, 9, 24);
    sep1->SetText("|");
    sep1->SetThemeVariant(LabelVariant::Faint);   // follows the theme
    sep1->SetFontSize(UiFontSize());
    sep1->layoutItem.SetFlexShrink(0);
    row->AddChild(sep1);

    row->AddChild(MakeToolButton("ufl-cut", "", "scissors.svg", 30,
            [this]() { ShowBrowsingView(); if (filer) filer->CutSelection(); }));
    row->AddChild(MakeToolButton("ufl-copy", "", "copy.svg", 30,
            [this]() { ShowBrowsingView(); if (filer) filer->CopySelection(); }));
    row->AddChild(MakeToolButton("ufl-paste", "", "clipboard-list.svg", 30,
            [this]() { ShowBrowsingView(); if (filer) filer->Paste(); }));
    row->AddChild(MakeToolButton("ufl-rename", "", "edit.svg", 30,
            [this]() {
        ShowBrowsingView();
        if (!filer) return;
        auto sel = filer->GetSelectedEntries();
        if (sel.empty()) return;
        const auto& entries = filer->GetEntries();
        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].path == sel.front().path) { filer->StartRename(i); break; }
        }
    }));
    row->AddChild(MakeToolButton("ufl-delete", "", "delete.svg", 30,
            [this]() {
        ShowBrowsingView();
        if (!filer || filer->GetSelectedEntries().empty()) return;
        // The widget's own confirmation asks - with the Move to Trash /
        // Delete permanently choice. A confirmation of this window's in
        // front of it asked the same question twice.
        filer->DeleteSelection(FilerDeleteMode::MoveToTrash);
    }));

    auto sep2 = std::make_shared<UltraCanvasLabel>("ufl-sep2", 0, 0, 9, 24);
    sep2->SetText("|");
    sep2->SetThemeVariant(LabelVariant::Faint);
    sep2->SetFontSize(UiFontSize());
    sep2->layoutItem.SetFlexShrink(0);
    row->AddChild(sep2);

    // Search box: the field plus the "Scan sub folder" button sitting inside
    // it. Typing filters the shown folder as-you-type (the filer's name
    // filter) and makes the button appear; the button — like Enter, and like
    // the "Scan sub folder" button the filer centers when the filter
    // matches nothing — escalates to the sub-folder scan, and reads "Stop"
    // while that scan runs. An empty field returns to the folder display.
    // The box carries the border and the white ground the field used to draw
    // itself, so the two children read as one control.
    // Fixed width: the two share it rather than the whole box growing, so the
    // controls to its right do not shift when the button appears.
    auto box = std::make_shared<UltraFilerCommandRow>("ufl-search-box", 320, 26);
    {
        ContainerStyle st;
        st.autoShowScrollbars           = false;
        st.forceShowVerticalScrollbar   = false;
        st.forceShowHorizontalScrollbar = false;
        box->SetContainerStyle(st);
    }
    box->onWidthChanged = [this]() { ApplyScanButtonFit(); };
    searchBox = box;
    searchBox->layout.SetFlexRow().SetFlexGap(kScanGap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    searchBox->SetBackgroundColor(Look().panel);
    searchBox->SetBorders(1.0f, Look().line, 4.0f);
    searchBox->SetPadding(1, 3, 1, 1);
    searchBox->layoutItem.SetFlexGrow(0).SetFlexShrink(kSearchShrink)
                         .SetAlignSelf(CSSLayout::AlignSelf::Center);
    SetLeastWidth(*searchBox, kCommandBarFits[0].searchLeastWidth);

    searchInput = CreateTextInput("ufl-search", 0, 0, 200, 24);
    searchInput->SetFontSize(UiFontSize());
    searchInput->SetPlaceholder(Tr("Filter / Search"));
    {
        // Borderless inside the box - the box draws the frame.
        TextInputStyle st = searchInput->GetStyle();
        st.fontStyle.fontSize = UiFontSize();
        st.borderWidth = 0;
        st.backgroundColor = Look().panel;
        searchInput->SetStyle(st);
        searchInput->SetFollowTheme(true);   // the theme's colours over this shape, again on every change
    }
    searchInput->onTextChanged = [this](const std::string& text) {
        ApplyLiveSearchFilter(text);
        UpdateScanButton();
    };
    searchInput->onEnterPressed = [this](const std::string& text) {
        RunSearch(text);
        return true;
    };
    // May give way (shrink) when the bar gets tight - the dropdowns cannot.
    searchInput->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Center);
    searchBox->AddChild(searchInput);

    // As wide as the icon; the words, where they fit, widen it to theirs
    // (UpdateScanButton). Never a clipped "Scan sub fol…".
    scanButton = std::make_shared<UltraCanvasButton>(
            "ufl-scan-sub", 0, 0, kScanIconWidth, 22, Tr("Scan sub folder"));
    scanButton->SetFontSize(UiFontSize());
    scanButton->SetIconSize(14, 14);
    scanButton->SetIconSpacing(0);
    scanButton->SetUseIconAsMask(true);   // in the words' colour
    scanButton->SetCornerRadius(3.0f);
    ApplyScanButtonColors();
    scanButton->SetBorder(0.0f, Colors::Transparent);
    // The user is typing in the field next to it; clicking must not take the
    // keyboard away from what they were typing.
    scanButton->SetAcceptsFocus(false);
    scanButton->SetOnClick([this]() {
        if (searchState) StopSubfolderSearch();
        else if (searchInput) RunSearch(searchInput->GetText());
    });
    scanButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Center);
    scanButton->SetVisible(false);   // appears with the first typed character
    searchBox->AddChild(scanButton);

    row->AddChild(searchBox);

    // View type; defaults to medium thumbnails like the Explorer screenshot.
    // It sits ahead of the sort controls: picking the layout is the more
    // frequent choice, and the icon in each entry makes it findable at a
    // glance.
    auto addCaption = [&row](ToolCaption& caption, const std::string& id,
                             const std::string& text, const std::string& iconFile) {
        caption.label = MakeToolLabel(id + "-lbl", text);
        caption.icon  = MakeToolCaptionIcon(id + "-lbl-icon", text, iconFile);
        row->AddChild(caption.label);
        row->AddChild(caption.icon);
    };
    addCaption(viewCaption, "ufl-view", Tr("View"), "ultravideo/eye.svg");

    // 152 is wide enough for the longest English entry ("Extra large icons")
    // once the icon column and the arrow have taken their share; a longer
    // translation widens the button (SetFitWidthToItems) rather than being
    // cut off. Only a narrow window narrows it again (FitCommandBar).
    viewDropdown = CreateDropdown("ufl-view", 0, 0, 152, 26);
    ApplyDropdownFontSize(viewDropdown.get());
    viewDropdown->SetFitWidthToItems(true);
    // Each entry carries a glyph of the layout it selects, so the dropdown
    // reads as a set of layouts rather than a list of names. The value stays
    // the entry text - only onSelectionChanged's index is used. The glyphs
    // are black line icons: drawn as masks in the dropdown's text colour, so
    // they are the theme's ink on a dark dropdown too.
    viewDropdown->SetIconsAsMask(true);
    DropdownStyle viewListStyle = viewDropdown->GetStyle();
    viewListStyle.maxVisibleItems = 10;     // with an extension's types, nothing to scroll for
    viewDropdown->SetStyle(viewListStyle);
    viewDropdown->AddItem(Tr("Details"), "Details", IconPath("view-details.svg"));
    viewDropdown->AddItem(Tr("List"), "List", IconPath("view-list.svg"));
    viewDropdown->AddItem(Tr("Small icons"), "Small icons", IconPath("view-icons-small.svg"));
    viewDropdown->AddItem(Tr("Medium icons"), "Medium icons", IconPath("view-icons-medium.svg"));
    viewDropdown->AddItem(Tr("Large icons"), "Large icons", IconPath("view-icons-large.svg"));
    viewDropdown->AddItem(Tr("Extra large icons"), "Extra large icons", IconPath("view-icons-xlarge.svg"));
    viewDropdown->AddItem(Tr("Size bars"), "Size bars", IconPath("view-size-bars.svg"));
    viewDropdown->AddItem(Tr("Treemap"), "Treemap", IconPath("view-treemap.svg"));
    viewDropdown->SetSelectedIndex(3, false);
    viewDropdown->onSelectionChanged = [this](int index, const DropdownItem&) {
        // The display on screen - a History / Favorites page while one is up,
        // not the folder tab hidden behind it.
        UltraCanvasFilerWidget* shown = VisibleFiler();
        if (syncingControls || !shown) return;
        static const FilerViewType types[] = {
            FilerViewType::Details, FilerViewType::List,
            FilerViewType::ThumbnailsSmall, FilerViewType::ThumbnailsMedium,
            FilerViewType::ThumbnailsBig, FilerViewType::ThumbnailsMaximized,
            FilerViewType::BarSize, FilerViewType::TreeMap};
        if (index >= 0 && index < 8) shown->SetViewType(types[index]);
        else if (index >= 8 && index - 8 < static_cast<int>(extensionViews.size()))
            shown->SetViewType(extensionViews[static_cast<size_t>(index - 8)]);
    };
    viewDropdown->SetTooltip(Tr("View"));   // its caption is an icon in a narrow window, then gone
    viewDropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    SetLeastWidth(*viewDropdown, kCommandBarFits[0].viewLeastWidth);
    row->AddChild(viewDropdown);

    // Sort field + direction. The dropdown mirrors FilerSortField order.
    addCaption(sortCaption, "ufl-sort", Tr("Order by"), "menu/sort.svg");

    sortDropdown = CreateDropdown("ufl-sort", 0, 0, 128, 26);
    ApplyDropdownFontSize(sortDropdown.get());
    sortDropdown->SetFitWidthToItems(true);   // a longer translation widens it
    sortDropdown->AddItem(Tr("Name"));
    sortDropdown->AddItem(Tr("Size"));
    sortDropdown->AddItem(Tr("Type"));
    sortDropdown->AddItem(Tr("Date modified"));
    sortDropdown->AddItem(Tr("Date created"));
    sortDropdown->SetSelectedIndex(0, false);
    sortDropdown->onSelectionChanged = [this](int index, const DropdownItem&) {
        std::string fixedLabel;
        bool fixedAscending = true;
        if (syncingControls || !filer ||
            VisibleFixedOrder(fixedLabel, fixedAscending)) return;
        static const FilerSortField fields[] = {
            FilerSortField::Name, FilerSortField::Size, FilerSortField::Type,
            FilerSortField::ModifiedDate, FilerSortField::CreatedDate};
        if (index >= 0 && index < 5) filer->SetSortField(fields[index]);
    };
    sortDropdown->SetTooltip(Tr("Order by"));
    sortDropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    SetLeastWidth(*sortDropdown, kCommandBarFits[0].sortLeastWidth);
    row->AddChild(sortDropdown);

    // Sort direction. The icon IS the state, so it is repainted from the
    // filer's own direction (UpdateSortOrderButton) rather than toggled here -
    // the direction also changes from the context menu and from a folder's
    // stored view, and the arrow has to follow all of them.
    sortOrderButton = MakeToolButton("ufl-sort-order", "", "sort-up.svg", 30,
            [this]() {
        std::string fixedLabel;
        bool fixedAscending = true;
        if (VisibleFixedOrder(fixedLabel, fixedAscending)) return;
        if (filer) filer->SetSortAscending(!filer->IsSortAscending());
    });
    row->AddChild(sortOrderButton);
    UpdateSortOrderButton();

    // Everything after this stretch sits at the right edge of the bar.
    commandBarStretch = MakeLayoutBox("ufl-cmd-stretch");
    commandBarStretch->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(commandBarStretch);

    // How the preview treats video files: full playback with sound (default),
    // a 5 second muted clip (album hover-preview style) or a still frame.
    addCaption(videoCaption, "ufl-video", Tr("Video"), "menu/video.svg");

    videoModeDropdown = CreateDropdown("ufl-video-mode", 0, 0, 104, 26);
    ApplyDropdownFontSize(videoModeDropdown.get());
    // 104 fits the English entries; "Automatisch abspielen" and the like
    // widen the button instead of reading "Automatisch al…".
    videoModeDropdown->SetFitWidthToItems(true);
    videoModeDropdown->AddItem(Tr("Autoplay"));
    videoModeDropdown->AddItem(Tr("5 s clip"));
    videoModeDropdown->AddItem(Tr("Still image"));
    videoModeDropdown->SetSelectedIndex(0, false);   // autostart is the default
    videoModeDropdown->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (!preview) return;
        static const VideoPreviewMode modes[] = {
            VideoPreviewMode::Autoplay, VideoPreviewMode::PreviewClip,
            VideoPreviewMode::Still};
        if (index >= 0 && index < 3) preview->SetVideoPreviewMode(modes[index]);
    };
    videoModeDropdown->SetTooltip(Tr("Video"));
    videoModeDropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    SetLeastWidth(*videoModeDropdown, kVideoLeastWidth);
    row->AddChild(videoModeDropdown);

    // A picture, not the split screen: that icon is the navigation row's
    // split view now, and two buttons with one icon would read as one thing.
    previewButton = MakeToolButton("ufl-preview-toggle", Tr("Preview"), "image.svg", 0,
            [this]() { SetPreviewEnabled(!previewEnabled); });
    StyleToggleButton(previewButton, previewEnabled);
    row->AddChild(previewButton);

    return row;
}

void UltraFilerWindow::FitCommandBar() {
    if (!commandBarRow || !searchBox || !videoModeDropdown || !previewButton) return;
    const float room = commandBarRow->GetContentArea().width;
    if (room <= 0.0f) return;   // not laid out yet: its first width comes back here

    // The least each control can do with. The ones that give way have their
    // limit; the others keep the width of their text, which is read off them
    // while they are on the bar and remembered for while they are not.
    auto leastWidth = [this](const UltraCanvasUIElement* child, const CommandBarFit& fit) {
        if (child == searchBox.get())         return fit.searchLeastWidth;
        if (child == viewDropdown.get())      return fit.viewLeastWidth;
        if (child == sortDropdown.get())      return fit.sortLeastWidth;
        if (child == videoModeDropdown.get()) return kVideoLeastWidth;
        if (child == commandBarStretch.get()) return 0.0f;
        if (child == viewCaption.icon.get() || child == sortCaption.icon.get() ||
            child == videoCaption.icon.get())
            return static_cast<float>(kCaptionIconGap + kCaptionIconSize);
        if (child == previewButton.get()) {
            if (!fit.previewText) return static_cast<float>(kToolIconWidth);
            if (previewButton->GetText().empty()) return commandBarWidths[child];
        }
        float& width = commandBarWidths[child];
        if (child->IsVisible() && child->GetWidth() > 0) width = static_cast<float>(child->GetWidth());
        return width;
    };
    // Whether `child` is on the bar at `fit`: only what the fits differ in.
    auto isShown = [this](const UltraCanvasUIElement* child, const CommandBarFit& fit) {
        if (child == videoModeDropdown.get()) return fit.videoSetting;
        for (const ToolCaption* caption : {&viewCaption, &sortCaption, &videoCaption}) {
            const bool onBar = caption != &videoCaption || fit.videoSetting;
            if (child == caption->label.get()) return onBar && fit.captions == CaptionForm::Text;
            if (child == caption->icon.get())  return onBar && fit.captions == CaptionForm::Icon;
        }
        return true;
    };
    const CommandBarFit* fit = nullptr;
    for (const CommandBarFit& candidate : kCommandBarFits) {
        fit = &candidate;
        float needed = -kToolGap;
        for (const auto& child : commandBarRow->GetChildren()) {
            const float width = leastWidth(child.get(), candidate);
            if (isShown(child.get(), candidate)) needed += width + kToolGap;
        }
        if (needed <= room) break;
    }

    auto show = [&isShown, fit](const std::shared_ptr<UltraCanvasUIElement>& element) {
        const bool visible = isShown(element.get(), *fit);
        if (element->IsVisible() != visible) element->SetVisible(visible);
    };
    for (const ToolCaption* caption : {&viewCaption, &sortCaption, &videoCaption}) {
        show(caption->label);
        show(caption->icon);
    }
    show(videoModeDropdown);
    if (previewButton->GetText().empty() == fit->previewText) {
        previewButton->SetIconSpacing(fit->previewText ? 5 : 0);
        previewButton->SetText(fit->previewText ? Tr("Preview") : std::string());
        previewButton->SetTooltip(fit->previewText ? std::string() : Tr("Preview"));
        previewButton->InvalidateLayout();
    }
    if (SetLeastWidth(*searchBox, fit->searchLeastWidth))  searchBox->InvalidateLayout();
    if (SetLeastWidth(*viewDropdown, fit->viewLeastWidth)) viewDropdown->InvalidateLayout();
    if (SetLeastWidth(*sortDropdown, fit->sortLeastWidth)) sortDropdown->InvalidateLayout();
}

// ===== FOLDER TREE =====

void UltraFilerWindow::BuildFolderTree() {
    folderTree = std::make_shared<UltraCanvasTreeView>("ufl-tree");
    folderTree->SetFontSize(UiFontSize());
    folderTree->SetRowHeight(24);
    folderTree->SetSelectionMode(TreeSelectionMode::Single);
    // Dotted connectors between a folder and its subfolders, the way a file
    // manager tree reads: which rows belong to which parent stays visible once
    // several branches are open at the same time.
    folderTree->SetLineStyle(TreeLineStyle::Dotted);
    folderTree->SetLineColor(Look().inkFaint);
    folderTree->SetBackgroundColor(Look().ground);

    // A hidden root carries the two top-level sections, so "Pinned" can sit
    // ABOVE "Computer" instead of inside it. Neither the root nor the section
    // headers are folders - never let EnsureTreeChildren scan them as paths.
    folderTree->SetRootVisible(false);
    folderTree->SetRootNode(MakeFolderNodeData(kTreeRootNodeId, "", ""));
    treeChildrenLoaded.insert(kTreeRootNodeId);

    // "Pinned" first: bookmark entries for the folders pinned through
    // Pin > Treeview. Its children are managed by RefreshPinnedTreeNodes,
    // never by a folder scan, and the whole section is hidden while nothing
    // is pinned.
    folderTree->AddNode(kTreeRootNodeId,
            MakeFolderNodeData(kPinnedNodeId, Tr("Pinned"), "rating-heart-on.svg"));
    treeChildrenLoaded.insert(kPinnedNodeId);

    TreeNode* root = folderTree->AddNode(kTreeRootNodeId,
            MakeFolderNodeData(kComputerNodeId, Tr("Computer"), "computer.png"));
    treeChildrenLoaded.insert(kComputerNodeId);

    // "Linux" (the WSL distributions) and "Network" (the network's computers
    // and their shares) after Computer, where Explorer has them. Created
    // here to keep their place; filled once the window is up
    // (RefreshWslNodes, RefreshNetworkComputers). Linux stays hidden while
    // no distribution is installed; Network shows on Windows, where a
    // computer can always be opened by name.
    if (NetworkPlacesAvailable()) {
        folderTree->AddNode(kTreeRootNodeId,
                MakeFolderNodeData(kWslNodeId, Tr("Linux"), "computer.svg"));
        treeChildrenLoaded.insert(kWslNodeId);
        if (TreeNode* wsl = folderTree->FindNode(kWslNodeId)) wsl->data.visible = false;
        folderTree->AddNode(kTreeRootNodeId,
                MakeFolderNodeData(kNetworkNodeId, Tr("Network"), "network.svg"));
        treeChildrenLoaded.insert(kNetworkNodeId);
    }

    RefreshPinnedTreeNodes();

    const std::string home = UserHomeDir();
    if (!home.empty()) {
        AddTreeFolderNode(kComputerNodeId, home, HomeFolderName(), "home-user.svg");
        SyncPinnedTreeRows();   // the Pinned section was filled before Home had its row
    }

    // "Cloud Storage" sits between Home and the drives: OneDrive, Google Drive,
    // Dropbox and iCloud Drive collected into one section instead of scattered
    // through the profile (and, for a Google Drive that mounted as a virtual
    // drive letter, instead of hiding among the real drives). The header is
    // created here so the section keeps its place in the order; which folders
    // exist is answered off the UI thread (QueueCloudStorageDiscovery), and,
    // exactly like the Pinned section, an empty one stays hidden.
    folderTree->AddNode(kComputerNodeId,
            MakeFolderNodeData(kCloudNodeId, Tr("Cloud Storage"), "cloud.svg"));
    treeChildrenLoaded.insert(kCloudNodeId);
    if (TreeNode* cloud = folderTree->FindNode(kCloudNodeId))
        cloud->data.visible = false;
    QueueCloudStorageDiscovery();

    // "Remote Drives" sits between the cloud sync folders and the real
    // drives: the servers added through "+ Drive". Created here so the
    // section keeps its place in the order; empty stays hidden.
    folderTree->AddNode(kComputerNodeId,
            MakeFolderNodeData(kRemoteNodeId, Tr("Remote Drives"), "cloud.svg"));
    treeChildrenLoaded.insert(kRemoteNodeId);
    if (TreeNode* remote = folderTree->FindNode(kRemoteNodeId))
        remote->data.visible = false;

    // "RAM Discs" follows: discs made through "+ Drive > RAM disc...", found
    // again at start-up because a disc stays until it is ejected. Filled
    // before the drives so a disc that is also a mounted volume (macOS,
    // ImDisk) gets its row here, where it can be ejected, and not twice.
    folderTree->AddNode(kComputerNodeId,
            MakeFolderNodeData(kRamNodeId, Tr("RAM Discs"), "drive.png"));
    treeChildrenLoaded.insert(kRamNodeId);
    if (TreeNode* ram = folderTree->FindNode(kRamNodeId))
        ram->data.visible = false;
    // Its rows come from the start-up probe (StartRamDiskProbe), which lists
    // the discs off the UI thread and applies them when it has them.

    // "Files app" (iOS): the folders picked from the Files app in earlier
    // runs, their access opened again (FolderAccess::Restore). Empty stays
    // hidden, like the sections above.
    if (FolderAccess::Supported()) {
        folderTree->AddNode(kComputerNodeId,
                MakeFolderNodeData(kFilesAppNodeId, Tr("Files app"), "folder-open.svg"));
        treeChildrenLoaded.insert(kFilesAppNodeId);
        if (TreeNode* files = folderTree->FindNode(kFilesAppNodeId))
            files->data.visible = false;
        filesAppFolders = FolderAccess::Restore();
        RefreshFilesAppNodes();
    }

    // ListMountedVolumes() reads the mount table in one pass (the drive
    // letters on Windows, the directories volumes are mounted under
    // elsewhere - /media, /run/media, /Volumes, /mnt). Probing every drive
    // letter with is_directory() instead spins up empty optical drives and
    // waits out the timeout of each disconnected network mapping before the
    // window shows; scanning a hand-picked pair of directories instead of the
    // framework's list is how /run/media, where udisks2 mounts on Fedora,
    // RHEL, Arch and openSUSE, used to be missed entirely.
    //
    // This is only the first fill: RefreshDriveNodes keeps the rows in step
    // with what is mounted from here on. On the UI thread, since the rows
    // belong in the first frame; one pass over the mount table, no probe.
    knownVolumes = ListMountedVolumes();
    for (const MountedVolume& volume : knownVolumes)
        AddTreeDriveNode(volume.path, DriveNodeLabel(volume));
    // The volumes' own names ("My Passport Ultra (D:)") come from a
    // listing off the UI thread, since reading them touches each disk; the
    // rows above show the letters until it answers.
    RefreshDriveNodes();

    if (root) root->Expand();
    ApplyTreeColors();

    // The remote drives: read the configured accounts and show a row per
    // drive. A failure here costs the section, not the window - UltraFiler
    // without its remote drives is still a file manager - so it is reported to
    // the log rather than thrown in the user's face at start-up.
    remoteDrives = std::make_unique<UltraFilerRemoteDrives>();
    // Fires on the UI thread once a queued listing has arrived: the folder
    // display is asked again, and this time the cache answers.
    // What the drives are doing, straight into the status line.
    remoteDrives->onActivityChanged = [this](const RemoteActivity& activity) {
        remoteActivity = activity;
        UpdateStatusBar();
    };
    // The connection log grew: the button's count, and the log window if it
    // is open.
    remoteDrives->onConnectionLogChanged = [this]() {
        UpdateConnectionLogButton();
        ScheduleConnectionLogRefresh();
    };
    remoteDrives->onListingArrived = [this](const std::string& path) {
        // Uploads that waited for this folder's listing go on: the names
        // taken there are known now (or the listing failed, and there is
        // nothing to ask about).
        for (std::size_t i = 0; i < uploadsAwaitingListing.size();) {
            if (uploadsAwaitingListing[i].folder != path) { ++i; continue; }
            const std::vector<std::string> files = std::move(uploadsAwaitingListing[i].files);
            uploadsAwaitingListing.erase(uploadsAwaitingListing.begin() +
                                         static_cast<std::ptrdiff_t>(i));
            std::vector<FilerEntry> there;
            remoteDrives->CachedListing(path, there);
            // ... and the names of uploads into it not in yet, which a
            // listing taken while they are on their way does not show.
            remoteDrives->AddUploadsUnderWay(path, there);
            std::string why;
            PlanRemoteUploads(path, files, there, why);
        }
        // Only the display actually showing that folder needs redoing.
        RefreshRemoteFolderDisplays(path);
        // The tree too: this is the answer its row was waiting for, whether
        // it was expanded or the drive was simply opened in a display - which
        // is what makes a drive's folders appear under it once it is browsed.
        LoadRemoteTreeChildren(path, /*listingReady=*/true);
        // And now that the rows below it exist, the tree can follow the
        // display into them. The selection could not be synced while the
        // listing was still in flight: the row to select was not there yet.
        FilerTabState* tab = ActiveTabState();
        if (tab && tab->filer && !tab->filer->IsShowingFileList() &&
            TreeFollowsActiveDisplay() &&
            IsRemoteFilerPath(tab->filer->GetPath()) &&
            IsPathInside(tab->filer->GetPath(), path))
            SyncTreeSelection(tab->filer->GetPath());
    };
    // A preview copy is in (or failed): if that file is still the one
    // selected, the pane shows it now - or the status line says why not.
    remoteDrives->onPreviewCopyReady = [this](const std::string& path) {
        const FilerEntry* e = SingleSelectedEntry();
        if (e && e->path == path) UpdatePreviewPane();
    };
    // A change to a drive finished: the folder it touched has already been
    // marked out of date in the cache (Stale), so refreshing it shows what it
    // held while the server is asked again, ahead of transfers still waiting.
    remoteDrives->onOperationFinished = [this](const std::string& folderPath,
                                               const std::string& message,
                                               RemoteFailure failure) {
        // A file fetched to be opened (OpenRemoteFile): opened now, or the
        // reason it could not be fetched said in a dialog - the user asked
        // for it with a double-click and is waiting. Its folder is a cache
        // folder, not work done anywhere, so the History hears nothing.
        if (auto waiting = remoteOpensWaiting.find(folderPath);
            waiting != remoteOpensWaiting.end()) {
            const RemoteOpenWaiting opened = waiting->second;
            remoteOpensWaiting.erase(waiting);
            const std::string name = RemoteFilerName(opened.remoteFile);
            if (!message.empty()) {
                // Asked about once more: this is a new request, whatever was
                // said about the same file before.
                if (remoteFileAlertPath == opened.remoteFile) remoteFileAlertPath.clear();
                ShowRemoteFileError(opened.remoteFile, message,
                                    failure == RemoteFailure::NotFound ? RemoteFailure::NotFound
                                                                       : RemoteFailure::Lasting);
                return;
            }
            // Complete: the marker says so, and the copy is opened again
            // from here next time rather than fetched.
            if (std::FILE* marker = OpenFileUtf8(
                        PathToUtf8(PathFromUtf8(folderPath) / ".complete"), "wb"))
                std::fclose(marker);
            OpenRemoteCopy(opened.localFile, name);
            return;
        }
        if (IsRemoteFilerPath(folderPath)) {
            RefreshRemoteFolderDisplays(folderPath);
            // The folder was marked out of date when the change finished, so
            // this queues the refetch (if the display did not) that brings the
            // tree's rows back in line - a folder created, renamed or deleted
            // on the drive. No row is removed until that answer arrives.
            LoadRemoteTreeChildren(folderPath, /*listingReady=*/false);
        } else if (!folderPath.empty()) {
            // A download: nothing on the drive moved, a folder on this disk
            // gained a file. Same refresh a paste into it would get, so the
            // tree, every display of that folder and the History all see it.
            HandleFolderModified(folderPath);
        }
        if (message.empty()) {
            lastRemoteOperationError.clear();
            return;
        }
        // Deleting several entries queues several operations; the same refusal
        // repeated once per entry is one dialog's worth of information.
        if (message == lastRemoteOperationError) return;
        lastRemoteOperationError = message;
        AlertOptions alert;
        alert.severity = AlertSeverity::Error;
        alert.title = Tr("Remote drive");
        alert.message = message;
        // The message says what failed; the log says how far it got.
        alert.details = Tr("Every step of the connection, with the error codes, is in "
                           "the connection log - the round network button in the bottom-left "
                           "corner of the folder display.");
        alert.parent = window.get();
        UltraCanvasAlert::Show(alert);
    };
    // An upload went through: the displays showing its folder follow it -
    // the refresh onOperationFinished does next shows the file, and scrolls
    // to it - for as long as the file they scrolled to before is still on
    // screen. Scrolled away from it, the person is looking at something else,
    // and the display is left where they put it until the next upload.
    remoteDrives->onUploadLanded = [this](const std::string& folder, const std::string& file) {
        for (FilerTabState* tab : FolderDisplayStates()) {
            UltraCanvasFilerWidget* display = tab->filer.get();
            if (!display || display->IsShowingFileList() || display->GetPath() != folder) continue;
            // A name being typed there: its refresh waits for the rename
            // (UltraCanvasFilerWidget::Refresh), and so does following - the
            // file it would scroll to is not listed until then.
            if (display->IsRenaming()) continue;
            std::string& followed = uploadsFollowed[display];
            if (followed.empty() || RemoteFilerParent(followed) != folder ||
                display->IsEntryOnScreen(followed)) {
                display->RevealWhenListed(file);
                followed = file;
            }
        }
    };
    // A failed upload or download asks whether to try it again.
    remoteDrives->onTransferFailed = [this](const RemoteFailedTransfer& failed) {
        return AskAboutFailedTransfer(failed);
    };
    // The drives' thumbnails: which local file each upload came from, as
    // recorded in earlier runs, and where the preview copies are.
    remoteThumbnails.Load(RemoteThumbnailSourcesFile());
    remotePreviewDirectory = UltraFilerRemoteDrives::PreviewCacheDirectory();
    if (std::string driveError; !remoteDrives->Reload(driveError)) {
        debugOutput << "UltraFiler: remote drives unavailable: "
                    << driveError << std::endl;
    }
    RefreshRemoteDriveNodes();

    // From here the drive rows follow the machine: a USB stick, a card, an
    // optical disc, a network share or a disk image appearing or going away
    // updates them without a restart (RefreshDriveNodes).
    StartVolumeMonitor();
    // And the phones and cameras, which are no volume: listed once now, then
    // whenever one is plugged in or pulled out.
    StartDeviceMonitor();
    RefreshDevices();
    // The WSL distributions (a registry read) and the network's computers
    // (off the UI thread - a network list can take seconds).
    RefreshWslNodes();
    RefreshNetworkComputers();

    folderTree->onNodeExpanded = [this](TreeNode* node) {
        EnsureTreeChildren(node);
        ScheduleTreeFit();   // a fitted tree follows the rows on show
    };
    folderTree->onNodeCollapsed = [this](TreeNode*) { ScheduleTreeFit(); };
    folderTree->onNodeSelected = [this](TreeNode* node) {
        if (syncingTree || !node) return;
        // "Computer" is not a folder: it opens the page of the machine's
        // places - Home, the cloud folders, the drives with their sizes.
        if (node->data.nodeId == kComputerNodeId) {
            ShowComputerSection(ComputerSection::All);
            return;
        }
        // The section headers under it are not folders either: each opens
        // the page with only its own part - the cloud folders, the remote
        // drives' cards, the RAM discs' cards. They used to do nothing.
        if (node->data.nodeId == kCloudNodeId) {
            ShowComputerSection(ComputerSection::Cloud);
            return;
        }
        if (node->data.nodeId == kRemoteNodeId) {
            ShowComputerSection(ComputerSection::Remote);
            return;
        }
        if (node->data.nodeId == kRamNodeId) {
            ShowComputerSection(ComputerSection::Ram);
            return;
        }
        // "Network" looks again for the computers on the network.
        if (node->data.nodeId == kNetworkNodeId) {
            RefreshNetworkComputers();
            return;
        }
        // A pinned entry navigates to its target folder, like a bookmark.
        const std::string path = TreeNodeTargetPath(node);
        if (path.empty()) return;
        // ... unless its drive is away: said, and looked for behind the window
        // - asked here, a switched-off network drive would hold the window up.
        // On the status line, not in a dialog: the arrow keys come by here.
        if (node->data.dimmed && PinIsAway(path)) {
            if (statusLabel) statusLabel->SetText(PinIsAwayNote(path));
            ReadPins();
            return;
        }
        // A computer is not a folder: its shares are listed and shown.
        if (IsNetworkServerPath(path)) { OpenNetworkServer(path); return; }
        // A remote drive's row is not a local folder, and asking the local
        // filesystem about it would only answer "no" - after a timeout, for a
        // path that looks like a dead mount. The drive answers for itself.
        if (IsRemoteFilerPath(path)) { NavigateTo(path); return; }
        std::error_code ec;
        if (fs::is_directory(UltraCanvas::PathFromUtf8(path), ec) && !ec) NavigateTo(path);
    };
    folderTree->onNodeRightClicked = [this](TreeNode* node, const UCEvent& event) {
        ShowTreeContextMenu(node, event);
    };
    // Drag from the file list onto the tree: dropping on the Pinned section
    // pins it, dropping on a local folder node moves the files into it, and
    // dropping on a folder of a remote drive uploads them to it.
    folderTree->onFilesDragAccept = [this](TreeNode* node) {
        return IsTreeDropTarget(node);
    };
    folderTree->onFilesDroppedOnNode =
            [this](TreeNode* target, const std::vector<std::string>& files) {
        return DropFilesOnTreeNode(target, files);
    };
    // A Save dialog's file icon dropped on a folder row is saved in that
    // folder - not on the Pinned header, and not on a drive's folder, which
    // has no local disk to write to.
    folderTree->onDropFolderOfNode = [this](TreeNode* node) {
        const std::string path = TreeNodeTargetPath(node);
        if (path.empty() || IsRemoteFilerPath(path)) return std::string();
        return path;
    };
}

bool UltraFilerWindow::IsTreeDropTarget(const TreeNode* node) const {
    if (!node) return false;
    const std::string& id = node->data.nodeId;
    if (id == kPinnedNodeId ||
        id.compare(0, kPinnedChildPrefixLen, kPinnedChildPrefix) == 0)
        return true;
    const std::string path = TreeNodeTargetPath(node);
    if (path.empty()) return false;
    // A remote drive's row takes files too - as an upload, when the drive
    // can take one. Asked of the drives, never of the local filesystem.
    if (IsRemoteFilerPath(path))
        return remoteDrives && remoteDrives->CanUpload(path);
    // A regular folder node accepts a move into the folder it stands for.
    std::error_code ec;
    return fs::is_directory(UltraCanvas::PathFromUtf8(path), ec) && !ec;
}



bool UltraFilerWindow::DropFilesOnTreeNode(TreeNode* target,
                                           const std::vector<std::string>& files) {
    if (!target || files.empty()) return false;
    const std::string& id = target->data.nodeId;
    const bool pinnedSection =
            id == kPinnedNodeId ||
            id.compare(0, kPinnedChildPrefixLen, kPinnedChildPrefix) == 0;

    if (pinnedSection) {
        bool changed = false;
        for (const std::string& f : files) {
            std::error_code ec;
            // A folder only; an application bundle dropped here is not one
            // (CanPinToTree).
            if (fs::is_directory(PathFromUtf8(f), ec) && !ec && !IsLaunchableBundlePath(f))
                changed = favorites.Pin(FilerFavoriteKind::Tree, f) || changed;
        }
        if (changed) {
            RefreshPinnedTreeNodes();
            RevealPinnedTreeSection();
        }
        return true;
    }

    const std::string dest = TreeNodeTargetPath(target);
    if (dest.empty()) return false;

    // A remote drive's row: the files are uploaded into that folder, one
    // request each, and the drive's own reply (a refresh of the folder, or
    // the server's refusal) comes back through onOperationFinished. Local
    // entries only - a remote entry has no local file to send; a folder goes
    // up as a tree (QueueRemoteFolderUpload).
    if (IsRemoteFilerPath(dest)) {
        if (!remoteDrives) return false;
        std::string why;
        UploadToRemoteFolder(dest, files, why);
        return true;
    }
    std::error_code ec;
    if (!fs::is_directory(UltraCanvas::PathFromUtf8(dest), ec) || ec) return false;

    // Entries dragged off a drive onto a local folder row: those come DOWN,
    // and none of the local move machinery below applies to them - it would
    // ask std::filesystem about a path no disk has. A drag can carry both
    // kinds at once (two panes, a selection in each), so each half is dealt
    // with on its own.
    std::vector<std::string> localFiles;
    {
        std::vector<std::string> remoteFiles;
        for (const std::string& f : files) {
            if (IsRemoteFilerPath(f)) remoteFiles.push_back(f);
            else                      localFiles.push_back(f);
        }
        if (!remoteFiles.empty()) {
            std::string why;
            DownloadToLocalFolder(dest, remoteFiles, why);
        }
        if (localFiles.empty()) return true;
    }

    // Skip sources that would be a no-op or a copy of a folder into itself: the
    // target itself, a folder already living in the target, or a folder that
    // contains the target (dropping it into its own subtree).
    std::vector<std::string> sources;
    for (const std::string& f : localFiles) {
        if (IsInvalidMoveInto(f, dest)) continue;
        sources.push_back(f);
    }
    if (sources.empty()) return true;
    if (!filer) return false;

    // The filer widget runs the move, so name conflicts go through its
    // Keep both / Replace / Skip dialog exactly like a paste in the view.
    filer->PasteFilesInto(dest, std::move(sources), /*cut=*/true,
                          [this, dest](bool changed) {
        if (!changed) return;
        // Re-lists every display of the folder, the tree and the History.
        HandleFolderModified(dest);
    });
    return true;
}

// One drop's files whose names are taken in the folder they go to, asked
// about one at a time (UltraFilerWindow::AskRemoteUploadConflict).
struct RemoteUploadConflicts {
    std::string folder;
    std::vector<std::string> files;   // the local files, in the order dropped
    std::size_t next = 0;
    std::vector<FilerEntry> there;    // the folder's listing
    std::set<std::string> taken;      // its names, and those Keep both gave out since
    bool applyToAll = false;
    std::size_t applied = 0;          // the answer applied to the rest
};

namespace {

// "28 B", "512 KB", "40 MB" as the person's formats write them: the sizes the
// status bar shows.
std::string SizeForConflict(uint64_t bytes) { return UltraLocalisation::FormatFileSize(bytes); }

// "40.0 MB, modified 10/17/2026 8:10 PM" for the conflict question's two lines.
std::string DescribeForConflict(uint64_t size, std::time_t modified) {
    const std::string out = SizeForConflict(size);
    if (modified <= 0) return out;
    return TrF("{0}, modified {1}", out, UltraLocalisation::FormatDateTime(modified));
}

// A local file's modification time as a time_t: the file clock's distance
// from now, laid onto the system clock (no clock_cast in every library).
std::time_t LocalFileTime(fs::file_time_type t) {
    using namespace std::chrono;
    const auto sys = time_point_cast<system_clock::duration>(
            t - fs::file_time_type::clock::now() + system_clock::now());
    return system_clock::to_time_t(sys);
}

} // namespace

int UltraFilerWindow::UploadToRemoteFolder(const std::string& folder,
                                           const std::vector<std::string>& files,
                                           std::string& firstRefusal) {
    firstRefusal.clear();
    if (!remoteDrives || files.empty()) return 0;
    // What is there now, not what the cache saw when the folder was last
    // opened - someone may have put a file of that name there since. Asked
    // for like any listing, so it never holds this thread; the display goes
    // on showing what it has, and the files wait for the answer.
    uploadsAwaitingListing.push_back({folder, files});
    remoteDrives->Revalidate(folder);
    if (statusLabel) {
        RemoteDrive drive;
        std::string where = remoteDrives->Find(RemoteFilerAccountId(folder), drive)
                                    ? drive.displayName : Tr("the drive");
        const std::string sub = RemoteFilerName(folder);
        if (!sub.empty()) where += " / " + sub;
        statusLabel->SetText(TrF("Looking in {0} for names already taken...", where));
    }
    return static_cast<int>(files.size());
}

int UltraFilerWindow::PlanRemoteUploads(const std::string& folder,
                                        const std::vector<std::string>& files,
                                        const std::vector<FilerEntry>& there,
                                        std::string& firstRefusal) {
    auto run = std::make_shared<RemoteUploadConflicts>();
    run->folder = folder;
    run->there = there;
    for (const FilerEntry& e : there) run->taken.insert(e.name);
    auto findThere = [&there](const std::string& name) -> const FilerEntry* {
        for (const FilerEntry& e : there)
            if (e.name == name) return &e;
        return nullptr;
    };

    std::vector<std::pair<std::string, std::string>> now;
    std::set<std::string> merge;   // folders uploaded into the folder of their name there
    std::error_code ec;
    for (const std::string& f : files) {
        const std::string name = PathToUtf8(PathFromUtf8(f).filename());
        const FilerEntry* existing = findThere(name);
        // Nothing in the way - or nothing that is an upload at all (a remote
        // path), which the drives refuse with their own reason.
        if (!existing || IsRemoteFilerPath(f)) {
            now.emplace_back(f, std::string());
            continue;
        }
        const bool localFolder = fs::is_directory(PathFromUtf8(f), ec);
        FilerConflictPolicy policy = settings.conflictPolicy;
        // A file cannot replace a folder, nor a folder a file: beside it,
        // then. A folder onto a folder is merged into it ("Replace" of the
        // files in it of the same name).
        if (existing->isDirectory != localFolder && policy == FilerConflictPolicy::Replace)
            policy = FilerConflictPolicy::KeepBoth;
        switch (policy) {
            case FilerConflictPolicy::KeepBoth: {
                const std::string free = UniqueRemoteFilerName(
                        name, [&run](const std::string& n) { return run->taken.count(n) > 0; });
                run->taken.insert(free);
                now.emplace_back(f, free);
                break;
            }
            case FilerConflictPolicy::Replace:
                if (localFolder) merge.insert(name);
                now.emplace_back(f, std::string());
                break;
            case FilerConflictPolicy::Skip:
                break;
            case FilerConflictPolicy::Ask:
                run->files.push_back(f);
                break;
        }
    }
    const int queued = now.empty() ? 0 : QueueRemoteUploads(folder, now, firstRefusal, merge);
    if (!run->files.empty()) AskRemoteUploadConflict(run);
    return queued + static_cast<int>(run->files.size());
}

void UltraFilerWindow::AskRemoteUploadConflict(const std::shared_ptr<RemoteUploadConflicts>& run) {
    // The answers, in the order the buttons are offered.
    enum Answer : std::size_t { KeepBoth = 0, Replace = 1, Skip = 2, Stop = 3 };
    auto apply = [this, run](std::size_t answer, const std::string& f) {
        const std::string name = PathToUtf8(PathFromUtf8(f).filename());
        std::string why;
        if (answer == KeepBoth) {
            const std::string free = UniqueRemoteFilerName(
                    name, [&run](const std::string& n) { return run->taken.count(n) > 0; });
            run->taken.insert(free);
            QueueRemoteUploads(run->folder, {{f, free}}, why);
        } else if (answer == Replace) {
            // A folder onto a folder: merged into it.
            std::error_code ec;
            std::set<std::string> merge;
            if (fs::is_directory(PathFromUtf8(f), ec)) merge.insert(name);
            QueueRemoteUploads(run->folder, {{f, std::string()}}, why, merge);
        }
    };

    while (run->next < run->files.size()) {
        const std::string f = run->files[run->next];
        const std::string name = PathToUtf8(PathFromUtf8(f).filename());
        const FilerEntry* existing = nullptr;
        for (const FilerEntry& e : run->there)
            if (e.name == name) { existing = &e; break; }
        std::error_code fec;
        const bool localIsFolder = fs::is_directory(PathFromUtf8(f), fec);
        // Replace - a merge, for two folders - needs two of a kind.
        const bool canReplace = existing && existing->isDirectory == localIsFolder;
        // "Apply to all" - except a Replace this one cannot take.
        if (run->applyToAll && !(run->applied == Replace && !canReplace)) {
            ++run->next;
            apply(run->applied, f);
            continue;
        }

        const std::size_t remaining = run->files.size() - run->next - 1;
        RemoteDrive drive;
        const std::string driveName =
                remoteDrives && remoteDrives->Find(RemoteFilerAccountId(run->folder), drive)
                        ? drive.displayName : Tr("the drive");
        std::string folderName = RemoteFilerName(run->folder);
        if (folderName.empty()) folderName = driveName;
        const bool isFolder = existing && existing->isDirectory;
        const std::string keepBothName = UniqueRemoteFilerName(
                name, [&run](const std::string& n) { return run->taken.count(n) > 0; });

        std::error_code ec;
        const uint64_t localSize = static_cast<uint64_t>(fs::file_size(PathFromUtf8(f), ec));
        std::time_t localModified = 0;
        {
            std::error_code tec;
            const fs::file_time_type t = fs::last_write_time(PathFromUtf8(f), tec);
            if (!tec) localModified = LocalFileTime(t);
        }
        std::string details;
        details += isFolder ? Tr("Existing: a folder") + "\n"
                            : TrF("Existing: {0}", DescribeForConflict(existing ? existing->size : 0,
                                                                        existing ? existing->modifiedTime : 0)) + "\n";
        details += localIsFolder
                ? Tr("Uploaded: a folder") + "\n\n"
                : TrF("Uploaded: {0}", DescribeForConflict(ec ? 0 : localSize, localModified)) + "\n\n";
        details += localIsFolder && isFolder
                ? Tr("Merge puts its files into the folder on the drive, replacing files of the same name. ")
                : isFolder ? Tr("A file cannot replace a folder. ")
                           : localIsFolder ? std::string()
                                           : Tr("Replace overwrites the file on the drive. ");
        details += TrF("Keep both uploads this one as \"{0}\".", keepBothName);

        DialogConfig cfg;
        cfg.title = Tr("Upload: the name is already taken");
        cfg.dialogType = DialogType::Question;
        cfg.message = isFolder
                ? TrF("A folder \"{0}\" already exists in \"{1}\" on {2}.", name, folderName, driveName)
                : TrF("\"{0}\" already exists in \"{1}\" on {2}.", name, folderName, driveName);
        cfg.details = details;
        cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
        cfg.width = 560;
        cfg.height = 240;
        auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
        if (!dialog) return;   // no dialogs: nothing is replaced, nothing more goes up

        auto applyToAll = std::make_shared<bool>(run->applyToAll);
        if (remaining > 0) {
            const std::string label = TrN("Apply to all {n} remaining conflict", "Apply to all {n} remaining conflicts", remaining);
            const float fontSize = dialog->GetStyle().detailsFontSize;
            // An explicit width, as the filer's own question has: the bar is
            // laid out before there is a context to measure the label with.
            const float width = 26.0f + 0.58f * fontSize * static_cast<float>(label.size());
            auto box = std::make_shared<UltraCanvasCheckbox>("UploadConflictApplyAll", 0, 0,
                                                             width, 22.0f, label);
            box->SetFontSize(fontSize);
            box->size.width = CSSLayout::Dimension::Px(width);
            box->size.height = CSSLayout::Dimension::Px(22);
            box->onStateChanged = [applyToAll](CheckedState, CheckedState state) {
                *applyToAll = state == CheckedState::Checked;
            };
            dialog->AddFooterElement(box);
        }
        // The buttons only record which one was pressed; the answer runs once
        // the dialog has closed, so the next question never stacks on it.
        auto chosen = std::make_shared<std::optional<std::size_t>>();
        dialog->AddCustomButton(Tr("Keep both"), DialogResult::Yes, DialogButtonRole::Default,
                                [chosen]() { *chosen = KeepBoth; });
        if (canReplace)
            dialog->AddCustomButton(localIsFolder ? Tr("Merge") : Tr("Replace"), DialogResult::Yes,
                                    DialogButtonRole::Normal, [chosen]() { *chosen = Replace; });
        dialog->AddCustomButton(Tr("Skip"), DialogResult::Yes, DialogButtonRole::Normal,
                                [chosen]() { *chosen = Skip; });
        dialog->AddCustomButton(Tr("Stop"), DialogResult::Cancel, DialogButtonRole::Cancel,
                                [chosen]() { *chosen = Stop; });
        dialog->onResult = [this, run, chosen, applyToAll, apply, f](DialogResult) {
            // Escape and the close box are Stop: nothing more goes up.
            const std::size_t answer = chosen->has_value() ? **chosen : Stop;
            if (answer == Stop) return;
            ++run->next;
            run->applyToAll = *applyToAll;
            run->applied = answer;
            apply(answer, f);
            auto next = [this, run]() { AskRemoteUploadConflict(run); };
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(next);
            else next();
        };
        UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
        return;
    }
}

int UltraFilerWindow::QueueRemoteUploads(
        const std::string& folder, const std::vector<std::pair<std::string, std::string>>& items,
        std::string& firstRefusal, const std::set<std::string>& mergeInto) {
    firstRefusal.clear();
    if (!remoteDrives || items.empty()) return 0;
    skipTransferFailures = false;   // a new transfer: its failures are asked about again
    uploadsFollowed.clear();        // ... and the displays follow its files from the first
    int queued = 0, skipped = 0;
    std::size_t budget = kMaxFolderUploadFiles;
    for (const auto& [f, remoteName] : items) {
        std::string why;
        std::error_code ec;
        if (!IsRemoteFilerPath(f) && fs::is_directory(fs::symlink_status(PathFromUtf8(f), ec))) {
            // A folder: made on the drive, then filled.
            const std::string name =
                    remoteName.empty() ? PathToUtf8(PathFromUtf8(f).filename()) : remoteName;
            const int files = QueueRemoteFolderUpload(
                    folder, f, name,
                    mergeInto.count(name) > 0 ? RemoteFolderThere::Yes : RemoteFolderThere::No, why,
                    budget);
            queued += files;
            if (!why.empty()) { ++skipped; if (firstRefusal.empty()) firstRefusal = why; }
            continue;
        }
        if (remoteDrives->Upload(folder, f, why, remoteName)) {
            ++queued;
            RecordRemoteUpload(folder, f, remoteName);
        } else {
            ++skipped;
            if (firstRefusal.empty()) firstRefusal = why;
        }
    }
    SaveRemoteThumbnailSources();
    if (statusLabel) {
        // Where they are going, as the user knows it: the drive's name, and
        // the folder on it when it is not the drive's root.
        std::string where;
        RemoteDrive drive;
        if (remoteDrives->Find(RemoteFilerAccountId(folder), drive))
            where = drive.displayName;
        if (where.empty()) where = Tr("the drive");
        const std::string sub = RemoteFilerName(folder);
        if (!sub.empty()) where += " / " + sub;
        std::string line;
        if (queued > 0)
            line = TrF("Uploading {0} to {1}...", TrN("{n} file", "{n} files", queued), where);
        if (skipped > 0)
            line += (line.empty() ? "" : "  ") +
                    TrN("{n} item not uploaded:", "{n} items not uploaded:", skipped) + " " +
                    firstRefusal;
        statusLabel->SetText(line);
        // Kept, because the activity line takes the status strip over as
        // soon as the first upload starts: what was NOT sent would
        // otherwise be on screen for a fraction of a second. Shown again
        // by UpdateStatusBar once the drive falls idle.
        remoteDropNote = skipped > 0 ? line : std::string();
    }
    return queued;
}

int UltraFilerWindow::QueueRemoteFolderUpload(const std::string& parent, const std::string& localDir,
                                              const std::string& name, RemoteFolderThere there,
                                              std::string& firstRefusal, std::size_t& budget) {
    if (!remoteDrives || name.empty()) return 0;
    // The folder first: the drive runs its queue in order, so the files
    // queued after it go into a folder that is there by then. One that may
    // be there already is looked for on the drive by the worker, when its
    // turn comes, and made only if it is missing: the cache can be out of
    // date or never have seen the folder, and the server refuses to make a
    // folder twice.
    std::string why;
    if (there != RemoteFolderThere::Yes &&
        !remoteDrives->Submit(RemoteOperation::MakeDirectory, parent, name, true, why,
                              there == RemoteFolderThere::Maybe)) {
        if (firstRefusal.empty()) firstRefusal = why;
        return 0;
    }
    const std::string remoteDir = RemoteFilerChild(parent, name);
    // Its subfolders: in a new folder none is there; in one that is (or may
    // be), any may be - asked of the drive, not of the cache, which can miss
    // a folder or still show one deleted since.
    const RemoteFolderThere subThere =
            there == RemoteFolderThere::No ? RemoteFolderThere::No : RemoteFolderThere::Maybe;
    // Files, then subfolders, each by name: the order they show in.
    std::vector<fs::path> files, folders;
    std::error_code ec;
    for (fs::directory_iterator it(PathFromUtf8(localDir), fs::directory_options::skip_permission_denied, ec), end;
         it != end && !ec; it.increment(ec)) {
        std::error_code tec;
        const fs::file_status st = it->symlink_status(tec);
        if (tec) continue;
        if (fs::is_directory(st)) folders.push_back(it->path());   // a link to one is not followed
        else if (fs::is_regular_file(it->status(tec)) && !tec) files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    std::sort(folders.begin(), folders.end());
    int queued = 0;
    for (const fs::path& file : files) {
        if (budget == 0) {
            if (firstRefusal.empty())
                firstRefusal = TrF("Only the first {0} files are uploaded.", kMaxFolderUploadFiles);
            return queued;
        }
        const std::string local = PathToUtf8(file);
        if (remoteDrives->Upload(remoteDir, local, why)) {
            --budget;
            ++queued;
            RecordRemoteUpload(remoteDir, local, std::string());
        } else if (firstRefusal.empty()) {
            firstRefusal = why;
        }
    }
    for (const fs::path& folder : folders) {
        const std::string sub = PathToUtf8(folder.filename());
        queued += QueueRemoteFolderUpload(remoteDir, PathToUtf8(folder), sub, subThere,
                                          firstRefusal, budget);
    }
    return queued;
}

std::string UltraFilerWindow::RemoteThumbnailSourcesFile() {
    const std::string directory = DiskCache::Directory("remote-thumbnails");
    return directory.empty() ? std::string() : directory + "/sources.txt";
}

void UltraFilerWindow::RecordRemoteUpload(const std::string& folder, const std::string& localFile,
                                          const std::string& remoteName) {
    std::error_code ec;
    const auto size = fs::file_size(PathFromUtf8(localFile), ec);
    if (ec) return;
    const std::string name =
            remoteName.empty() ? PathToUtf8(PathFromUtf8(localFile).filename()) : remoteName;
    remoteThumbnails.Record(RemoteFilerChild(folder, name), localFile, static_cast<uint64_t>(size));
}

void UltraFilerWindow::SaveRemoteThumbnailSources() {
    const std::string file = RemoteThumbnailSourcesFile();
    if (!file.empty()) remoteThumbnails.Save(file);
}

void UltraFilerWindow::AttachRemoteThumbnails(std::vector<FilerEntry>& entries) const {
    for (FilerEntry& e : entries) {
        if (e.isDirectory || !e.thumbnailPath.empty()) continue;
        // The file it was uploaded from, while that is still the same size;
        // else a preview copy fetched for the preview pane before.
        std::string local = remoteThumbnails.Find(e.path, e.size);
        if (local.empty())
            local = RemotePreviewCopyPath(remotePreviewDirectory, e.path,
                                          e.name.empty() ? RemoteFilerName(e.path) : e.name,
                                          e.size, e.modifiedTime);
        e.thumbnailPath = std::move(local);
    }
}

bool UltraFilerWindow::AskAboutFailedTransfer(const RemoteFailedTransfer& failed) {
    // A file fetched to be opened (OpenRemoteFile) says why on its own.
    if (!failed.upload) {
        const std::string landing = PathToUtf8(PathFromUtf8(failed.localFile).parent_path());
        if (remoteOpensWaiting.count(landing)) return false;
    }
    const std::string name = failed.upload
            ? (failed.remoteName.empty() ? PathToUtf8(PathFromUtf8(failed.localFile).filename())
                                         : failed.remoteName)
            : RemoteFilerName(failed.remoteFile);
    if (skipTransferFailures) {
        // Skip all: said on the status line, not asked.
        if (statusLabel) statusLabel->SetText(TrF("\"{0}\" was not copied: {1}", name, failed.message));
        return true;
    }
    transferFailures.push_back(failed);
    if (!askingAboutTransferFailure) ShowNextTransferFailure();
    return true;
}

void UltraFilerWindow::ShowNextTransferFailure() {
    if (transferFailures.empty()) { askingAboutTransferFailure = false; return; }
    askingAboutTransferFailure = true;
    const RemoteFailedTransfer failed = transferFailures.front();
    const std::string name = failed.upload
            ? (failed.remoteName.empty() ? PathToUtf8(PathFromUtf8(failed.localFile).filename())
                                         : failed.remoteName)
            : RemoteFilerName(failed.remoteFile);
    std::string where;
    if (failed.upload) {
        RemoteDrive drive;
        where = remoteDrives && remoteDrives->Find(RemoteFilerAccountId(failed.remoteFolder), drive)
                ? drive.displayName : std::string();
        const std::string sub = RemoteFilerName(failed.remoteFolder);
        if (!sub.empty()) where += (where.empty() ? "" : " / ") + sub;
    } else {
        where = PathToUtf8(PathFromUtf8(failed.localFile).parent_path().filename());
    }

    enum Answer : int { Retry = 0, Skip = 1, SkipAll = 2, Stop = 3 };
    DialogConfig cfg;
    cfg.title = failed.upload ? Tr("Upload failed") : Tr("Download failed");
    cfg.dialogType = DialogType::Warning;
    cfg.message = failed.upload ? TrF("\"{0}\" could not be uploaded to {1}.", name, where)
                                : TrF("\"{0}\" could not be downloaded to {1}.", name, where);
    cfg.details = failed.message;
    cfg.buttons = DialogButtons::NoButtons;
    cfg.width = 520;
    cfg.height = 220;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) {   // no dialogs: said where the other errors go
        transferFailures.pop_front();
        askingAboutTransferFailure = false;
        if (statusLabel) statusLabel->SetText(TrF("\"{0}\" was not copied: {1}", name, failed.message));
        return;
    }
    // The buttons record the answer; it is carried out once the dialog has
    // closed, so the next question never stacks on this one.
    auto chosen = std::make_shared<int>(Stop);
    dialog->AddCustomButton(Tr("Retry"), DialogResult::Yes, DialogButtonRole::Default,
                            [chosen]() { *chosen = Retry; });
    dialog->AddCustomButton(Tr("Skip"), DialogResult::Yes, DialogButtonRole::Normal,
                            [chosen]() { *chosen = Skip; });
    dialog->AddCustomButton(Tr("Skip All"), DialogResult::Yes, DialogButtonRole::Normal,
                            [chosen]() { *chosen = SkipAll; });
    dialog->AddCustomButton(Tr("Stop"), DialogResult::Cancel, DialogButtonRole::Cancel,
                            [chosen]() { *chosen = Stop; });
    dialog->onResult = [this, chosen, failed](DialogResult) {
        // Escape and the close box are Stop.
        if (!transferFailures.empty()) transferFailures.pop_front();
        std::string why;
        switch (*chosen) {
            case Retry:
                if (failed.upload) {
                    if (remoteDrives &&
                        remoteDrives->Upload(failed.remoteFolder, failed.localFile, why, failed.remoteName)) {
                        RecordRemoteUpload(failed.remoteFolder, failed.localFile, failed.remoteName);
                        SaveRemoteThumbnailSources();
                    }
                } else if (remoteDrives) {
                    std::string savedAs;
                    remoteDrives->Download(failed.remoteFile,
                                           PathToUtf8(PathFromUtf8(failed.localFile).parent_path()),
                                           savedAs, why);
                }
                if (!why.empty() && statusLabel) statusLabel->SetText(why);
                break;
            case Skip:
                break;
            case SkipAll:
                // This batch's other failures, those already in and those to
                // come, go by without a question.
                skipTransferFailures = true;
                transferFailures.clear();
                break;
            case Stop:
            default: {
                transferFailures.clear();
                const std::size_t dropped = remoteDrives ? remoteDrives->DropQueuedTransfers() : 0;
                if (dropped > 0 && statusLabel)
                    statusLabel->SetText(TrN("{n} waiting transfer was dropped.",
                                             "{n} waiting transfers were dropped.",
                                             static_cast<long long>(dropped)));
                break;
            }
        }
        auto next = [this]() { ShowNextTransferFailure(); };
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(next);
        else next();
    };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
}

int UltraFilerWindow::DownloadToLocalFolder(const std::string& folder,
                                            const std::vector<std::string>& files,
                                            std::string& firstRefusal) {
    firstRefusal.clear();
    if (!remoteDrives || files.empty()) return 0;
    skipTransferFailures = false;   // a new transfer: its failures are asked about again
    uploadsFollowed.clear();        // ... and the displays follow its files from the first
    int queued = 0, skipped = 0;
    // The name a collision forced, worth saying only when there is one file
    // to say it about: "Downloading 5 files ... as something else" answers
    // nothing, and the folder shows the rest for itself.
    std::string renamedTo;
    for (const std::string& f : files) {
        std::string why, savedAs;
        if (!remoteDrives->Download(f, folder, savedAs, why)) {
            ++skipped;
            if (firstRefusal.empty()) firstRefusal = why;
            continue;
        }
        ++queued;
        const std::string landed = PathToUtf8(PathFromUtf8(savedAs).filename());
        if (queued == 1 && landed != RemoteFilerName(f)) renamedTo = landed;
    }
    if (statusLabel) {
        // Where they are landing, as the user knows it: the folder's own name,
        // and the whole path only when it has none (a drive root).
        std::string where = PathToUtf8(PathFromUtf8(folder).filename());
        if (where.empty()) where = folder;
        std::string line;
        if (queued > 0) {
            line = TrF("Downloading {0} to {1}...", TrN("{n} file", "{n} files", queued), where);
            // A file of that name was already there, so the copy landed
            // beside it. Said now rather than left to be noticed later.
            if (queued == 1 && !renamedTo.empty())
                line += "  " + TrF("saving as \"{0}\"", renamedTo);
        }
        if (skipped > 0)
            line += (line.empty() ? "" : "  ") +
                    TrN("{n} item not downloaded:", "{n} items not downloaded:", skipped) + " " +
                    firstRefusal;
        statusLabel->SetText(line);
        // Same reason as the upload side: the activity line takes the strip
        // over as soon as the first transfer starts, so what was NOT fetched
        // is held until the drive falls idle again.
        remoteDropNote = skipped > 0 ? line : std::string();
    }
    return queued;
}

void UltraFilerWindow::AddTreeFolderNode(const std::string& parentId,
                                         const std::string& path,
                                         const std::string& label,
                                         const std::string& iconFile) {
    TreeNodeData data = MakeFolderNodeData(path, label, iconFile);
    // A folder with an icon of its own - one the user set, or a well-known
    // user folder - carries it in the tree too, not only in the file display.
    const std::string icon = FolderIconPath(path);
    if (!icon.empty()) data.leftIcon = TreeIcon(icon);
    if (!folderTree->AddNode(parentId, data))
        return;
    // The placeholder child that gives the node its expand button is added
    // once the background probe reports that the folder has subfolders.
    QueueSubfolderProbe(path);
}

void UltraFilerWindow::AddTreeDriveNode(const std::string& path,
                                        const std::string& label) {
    // A RAM disc that is also a mounted volume already has its row.
    if (std::find(treeRamDiskNodeIds.begin(), treeRamDiskNodeIds.end(), path) !=
        treeRamDiskNodeIds.end())
        return;
    AddTreeFolderNode(kComputerNodeId, path, label, "drive.png");
    if (folderTree->FindNode(path)) treeDriveNodeIds.push_back(path);
}

void UltraFilerWindow::RefreshDriveNodes() {
    if (!folderTree) return;
    // One reading at a time; a request during a reading is remembered and
    // served by that reading's completion, so the newest set of mounts is
    // what the tree ends up showing.
    if (driveListBusy.exchange(true)) {
        driveListPending.store(true);
        return;
    }
    if (driveListWorker.joinable()) driveListWorker.join();
    auto alive = probeAlive;
    driveListWorker = std::thread([this, alive]() {
        // Both lists in one pass, off the UI thread: the mount table is
        // cheap, but a RAM disc listing reads volume labels, and a drive
        // that answers slowly - a share, a sleeping disk - is paid for here.
        std::vector<UltraFilerRamDisks::RamDisc> discs;
        std::vector<MountedVolume> volumes;
        std::vector<RemovableDrive> removable;
        try {
            // Waits for the start-up probe's answer if it is not in yet (the
            // answer is kept once given) - off the UI thread, so nothing
            // shows it.
            if (UltraFilerRamDisks::Available()) discs = UltraFilerRamDisks::List();
            volumes = ListMountedVolumes();
            // A drive letter with the volume's own name, as Explorer shows
            // it: "My Passport Ultra (D:)". Read here because it touches the
            // disk; empty on Linux and macOS, where the label is the name.
            for (MountedVolume& volume : volumes) {
                const std::string name = ReadVolumeName(volume.path);
                if (!name.empty()) volume.label = name + " (" + volume.label + ")";
            }
            // Which of them can be removed safely: a question to the system
            // service (UDisks2, SetupAPI), so asked here and not when a
            // context menu opens.
            removable = UltraCanvasRemovableDrives::List();
        } catch (const std::exception&) {
            // An exception leaving a std::thread ends the process; a listing
            // that failed is a listing with nothing new to show.
            discs.clear();
            volumes.clear();
            removable.clear();
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || !alive->load()) {
            driveListBusy.store(false);
            return;
        }
        app->PostToUIThread([this, alive, discs = std::move(discs),
                             volumes = std::move(volumes),
                             removable = std::move(removable)]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            driveListBusy.store(false);
            // A failed listing (empty volumes - the system root is always
            // among them) must not strip every drive row.
            if (!volumes.empty()) ApplyDriveLists(discs, volumes, removable);
            if (driveListPending.exchange(false)) RefreshDriveNodes();
        });
    });
}

void UltraFilerWindow::ApplyDriveLists(const std::vector<UltraFilerRamDisks::RamDisc>& discs,
                                       const std::vector<MountedVolume>& volumes,
                                       const std::vector<RemovableDrive>& removable) {
    if (!folderTree) return;
    knownRemovableDrives = removable;
    // RAM discs first, for the same one-row-per-path reason as at start-up -
    // and because this pass is also how a disc another program made or
    // removed reaches the tree.
    ApplyRamDiskList(discs);

    knownVolumes = volumes;
    std::set<std::string> mounted;
    for (const MountedVolume& volume : volumes) mounted.insert(volume.path);

    // ===== VOLUMES THAT WENT AWAY =====
    // Copied first: DropDriveNode edits treeDriveNodeIds.
    std::vector<std::string> gone;
    for (const std::string& nodeId : treeDriveNodeIds)
        if (!mounted.count(nodeId)) gone.push_back(nodeId);
    for (const std::string& path : gone) {
        DropDriveNode(path);
        volumeSpaces.erase(path);   // its sizes describe nothing any more
    }

    // ===== VOLUMES THAT APPEARED =====
    // Appended in the order the enumeration gives them, at the end of the
    // drive rows. Deliberately not re-sorted: sorting means rebuilding every
    // drive row, which would collapse a subtree the user has open just
    // because a stick was plugged in somewhere else.
    bool added = false;
    bool renamed = false;
    for (const MountedVolume& volume : volumes) {
        if (TreeNode* node = folderTree->FindNode(volume.path)) {
            // Already there: the first fill names a drive by its letter
            // alone, and this pass brings the volume's name ("My Passport
            // Ultra (D:)") - or a name the user changed since.
            const std::string label = DriveNodeLabel(volume);
            if (std::find(treeDriveNodeIds.begin(), treeDriveNodeIds.end(), volume.path) !=
                    treeDriveNodeIds.end() &&
                node->data.text != label) {
                node->data.text = label;
                renamed = true;
            }
            continue;
        }
        AddTreeDriveNode(volume.path, DriveNodeLabel(volume));
        added = true;
    }

    if (!added && !renamed && gone.empty()) return;   // nothing moved: nothing to repaint

    // The path bar names a drive the way its tree row does (Display > Path
    // bar): a volume's name that has just arrived goes there too.
    if (renamed && settings.pathBarVolumeNames) RefreshPathBars();

    if (added) {
        // The new rows need the configured drive background, and a volume can
        // carry a cloud folder with it (a Google Drive that mounts as its own
        // drive letter), so the cloud section is asked again as well.
        ApplyTreeColors();
        QueueCloudStorageDiscovery();
    }
    // The Computer page's drive cards follow the same mounts and unmounts.
    if (computerShown) RefreshComputerPage();
    folderTree->RequestRedraw();
    ScheduleTreeFit();
    SyncPinnedTreeRows();   // a pinned copy of a row just added takes its icon and name
}

void UltraFilerWindow::DropDriveNode(const std::string& path) {
    // Tabs first, while the tree still describes where they are: a tab left
    // inside an unmounted volume shows an empty folder that cannot be left by
    // going up, because its parent is gone too.
    const std::string home = UserHomeDir();
    bool moved = false;
    for (FilerTabState* state : FolderDisplayStates()) {
        if (!state->filer) continue;
        if (!IsPathInside(state->filer->GetPath(), path)) continue;
        if (!home.empty()) state->filer->SetPath(home);
        moved = true;
    }

    // Its row, its subtree and the record that any of it was scanned: the same
    // stick plugged back in is a fresh tree, not the one this window last saw.
    DropTreeSubtree(path);
    treeDriveNodeIds.erase(
            std::remove(treeDriveNodeIds.begin(), treeDriveNodeIds.end(), path),
            treeDriveNodeIds.end());

    if (moved && statusLabel)
        statusLabel->SetText(TrF("\"{0}\" is no longer connected", path));
}

void UltraFilerWindow::StartVolumeMonitor() {
    auto alive = probeAlive;
    volumeMonitor.Start([this, alive]() {
        // The monitor's thread. One insertion is reported several times over
        // (the device, then the volume, then the mount), and each report would
        // otherwise cost a pass over the tree: the flag turns the burst into
        // one refresh, and is cleared by the pass that answers it.
        if (volumeRefreshPending.exchange(true)) return;
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) { volumeRefreshPending.store(false); return; }
        app->PostToUIThread([this, alive]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            volumeRefreshPending.store(false);
            RefreshDriveNodes();
            // What is pinned and remembered on the drive that came or went.
            ReadPins();
            ReadHistory(HistoryReason::ListsNeeded);
        });
    });
}

// ===== PHONES AND CAMERAS (MTP / PTP) =====

namespace {
    // The icon of a device's row and card.
    const char* DeviceIconFile(PortableDeviceKind kind) {
        switch (kind) {
            case PortableDeviceKind::Camera: return "DeviceExplorer/camera.svg";
            case PortableDeviceKind::Phone:  return "menu/phone.svg";
            default:                         return "drive.png";
        }
    }

    // What the Computer page says a device is, under its name.
    std::string DeviceKindWord(PortableDeviceKind kind) {
        switch (kind) {
            case PortableDeviceKind::Phone:       return Tr("Phone");
            case PortableDeviceKind::Camera:      return Tr("Camera");
            case PortableDeviceKind::MediaPlayer: return Tr("Media player");
            default:                              return Tr("Portable device");
        }
    }
}

void UltraFilerWindow::StartDeviceMonitor() {
    if (!UltraCanvasPortableDevices::Available()) return;
    auto alive = probeAlive;
    deviceMonitor.Start([this, alive]() {
        // The monitor's thread: hand the news over and return.
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            RefreshDevices();
        });
    });
}

void UltraFilerWindow::RefreshDevices() {
    if (!remoteDrives || !UltraCanvasPortableDevices::Available()) return;
    // One listing at a time; a request during one is served by its end, so
    // the newest set of devices is what the tree ends up showing.
    if (deviceListBusy.exchange(true)) {
        deviceListPending.store(true);
        return;
    }
    if (deviceListWorker.joinable()) deviceListWorker.join();
    auto alive = probeAlive;
    deviceListWorker = std::thread([this, alive]() {
        std::vector<PortableDeviceInfo> devices;
        try {
            devices = UltraCanvasPortableDevices::List();
        } catch (const std::exception&) {
            // An exception leaving a std::thread ends the process.
            devices.clear();
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || !alive->load()) {
            deviceListBusy.store(false);
            return;
        }
        app->PostToUIThread([this, alive, devices = std::move(devices)]() {
            if (!alive->load()) return;
            deviceListBusy.store(false);
            ApplyDevices(devices);
            if (deviceListPending.exchange(false)) RefreshDevices();
        });
    });
}

void UltraFilerWindow::ApplyDevices(const std::vector<PortableDeviceInfo>& devices) {
    if (!remoteDrives) return;
    std::vector<std::string> before;
    for (const RemoteDrive& d : remoteDrives->Drives())
        if (d.isDevice) before.push_back(d.rootPath);
    remoteDrives->SetDevices(devices);
    std::vector<std::string> after;
    for (const RemoteDrive& d : remoteDrives->Drives())
        if (d.isDevice) after.push_back(d.rootPath);

    // A display left on a phone that was pulled out would show a folder
    // nothing can list any more: it goes Home, as one on an ejected RAM
    // disc does.
    const std::string home = UserHomeDir();
    for (const std::string& root : before) {
        if (std::find(after.begin(), after.end(), root) != after.end()) continue;
        for (FilerTabState* state : FolderDisplayStates()) {
            if (!state->filer || !IsPathInside(state->filer->GetPath(), root)) continue;
            if (!home.empty()) state->filer->SetPath(home);
        }
    }
    if (before == after) return;
    RefreshDeviceNodes();
    if (computerShown) RefreshComputerPage();
    UpdateStatusBar();
}

void UltraFilerWindow::AddTreeDeviceNode(const RemoteDrive& drive) {
    if (!folderTree) return;
    TreeNodeData data = MakeFolderNodeData(drive.rootPath, drive.displayName,
                                           DeviceIconFile(drive.deviceKind));
    if (!folderTree->AddNode(kComputerNodeId, data)) return;
    treeDeviceNodeIds.push_back(drive.rootPath);
    // Opened like a remote drive: what is on the device is listed when the
    // row is expanded, through the drive's own listing.
    AddRemoteTreePlaceholder(drive.rootPath);
}

void UltraFilerWindow::RefreshDeviceNodes() {
    if (!folderTree || !remoteDrives) return;
    for (const std::string& id : treeDeviceNodeIds)
        DropTreeSubtree(id);
    treeDeviceNodeIds.clear();
    for (const RemoteDrive& d : remoteDrives->Drives())
        if (d.isDevice) AddTreeDeviceNode(d);
    ApplyTreeColors();
    folderTree->RequestRedraw();
    ScheduleTreeFit();
    SyncPinnedTreeRows();   // a pin on the phone is there, or no longer is
    ShowFavoritesPages();
}

// ===== LINUX (WSL) AND NETWORK =====

void UltraFilerWindow::RefreshWslNodes() {
    if (!folderTree) return;
    TreeNode* section = folderTree->FindNode(kWslNodeId);
    if (!section) return;
    for (const std::string& id : treeWslNodeIds) DropTreeSubtree(id);
    treeWslNodeIds.clear();
    for (const WslDistribution& d : ListWslDistributions()) {
        // Not AddTreeFolderNode: its subfolder probe would open the
        // distribution, and opening one starts it - every distribution, at
        // every start of UltraFiler. The expand button is offered instead,
        // and the folders are listed when the row is opened.
        if (!folderTree->AddNode(kWslNodeId, MakeFolderNodeData(d.path, d.name, "drive.png")))
            continue;
        treeWslNodeIds.push_back(d.path);
        AddRemoteTreePlaceholder(d.path);
    }
    folderTree->SetNodeVisible(section, !treeWslNodeIds.empty());
    folderTree->RequestRedraw();
    ScheduleTreeFit();
}

void UltraFilerWindow::RefreshNetworkComputers() {
    if (!NetworkPlacesAvailable()) return;
    // The computers opened by name before are there at once; the network's
    // own list follows when it has answered.
    for (const std::string& server : settings.networkServers) {
        const std::string path = NetworkServerPath(server);
        if (!path.empty() && folderTree && !folderTree->FindNode(path))
            AddTreeNetworkComputerNode(path, NetworkServerName(path));
    }
    QueueNetworkJob(std::string());
}

void UltraFilerWindow::ApplyNetworkComputers(const std::vector<NetworkComputer>& computers) {
    if (!folderTree) return;
    // Rows are added, never taken away: a computer that missed one look
    // (asleep, or the network list being slow) keeps its row and whatever
    // was opened under it.
    for (const NetworkComputer& c : computers)
        if (!folderTree->FindNode(c.path)) AddTreeNetworkComputerNode(c.path, c.name);
    folderTree->RequestRedraw();
    ScheduleTreeFit();
}

void UltraFilerWindow::AddTreeNetworkComputerNode(const std::string& serverPath,
                                                  const std::string& label) {
    if (!folderTree || serverPath.empty()) return;
    if (!folderTree->AddNode(kNetworkNodeId,
                             MakeFolderNodeData(serverPath, label, "server.svg")))
        return;
    treeNetworkNodeIds.push_back(serverPath);
    // Its shares are listed when it is opened (EnsureTreeChildren).
    AddRemoteTreePlaceholder(serverPath);
}

void UltraFilerWindow::QueueNetworkShares(const std::string& serverPath) {
    const std::string server = NetworkServerPath(serverPath);
    if (server.empty()) return;
    if (TreeNode* row = folderTree ? folderTree->FindNode(server) : nullptr) {
        row->data.loading = true;   // the row's own loading bar while it waits
        folderTree->RequestRedraw();
    }
    QueueNetworkJob(server);
}

void UltraFilerWindow::ApplyNetworkShares(const std::string& serverPath,
                                          const std::vector<NetworkShare>& shares,
                                          const std::string& error) {
    const bool shown = networkPendingOpen == serverPath;
    if (shown) networkPendingOpen.clear();
    if (TreeNode* row = folderTree ? folderTree->FindNode(serverPath) : nullptr) {
        row->data.loading = false;
        // The shares are ordinary folders from here on (UNC paths): rows
        // like any other, probed for subfolders off the UI thread.
        for (const NetworkShare& share : shares)
            if (!folderTree->FindNode(share.path))
                AddTreeFolderNode(serverPath, share.path, share.name, "folder-brown.svg");
        folderTree->RemoveNode(PlaceholderId(serverPath));
        treeChildrenLoaded.insert(serverPath);
        folderTree->RequestRedraw();
        ScheduleTreeFit();
    }
    if (!error.empty()) {
        if (statusLabel) statusLabel->SetText(error);
        return;
    }
    if (!shown) return;
    // Opened in the display: its shares as folders there, one click from
    // each - the way Explorer shows \\NAS.
    std::vector<std::string> paths;
    for (const NetworkShare& share : shares) paths.push_back(share.path);
    if (filer) filer->ShowFileList(paths);
    if (statusLabel)
        statusLabel->SetText(serverPath + ": " + TrN("{n} shared folder", "{n} shared folders", static_cast<long long>(shares.size())));
    // Kept, so it is in the Network section next time even when the network
    // list does not name it.
    auto& kept = settings.networkServers;
    const std::string name = NetworkServerName(serverPath);
    bool known = false;
    for (const std::string& s : kept)
        if (NetworkServerName(NetworkServerPath(s)) == name) known = true;
    if (!known && !name.empty()) {
        kept.insert(kept.begin(), serverPath);
        if (kept.size() > UltraFilerSettings::kMaxNetworkServers)
            kept.resize(UltraFilerSettings::kMaxNetworkServers);
        settings.Save();
    }
}

void UltraFilerWindow::OpenNetworkServer(const std::string& serverPath) {
    const std::string server = NetworkServerPath(serverPath);
    if (server.empty() || !NetworkPlacesAvailable()) return;
    ShowBrowsingView();
    if (folderTree && !folderTree->FindNode(server))
        AddTreeNetworkComputerNode(server, NetworkServerName(server));
    if (TreeNode* row = folderTree ? folderTree->FindNode(server) : nullptr) {
        if (TreeNode* section = folderTree->FindNode(kNetworkNodeId))
            folderTree->ExpandNode(section);
        syncingTree = true;
        folderTree->SelectNode(row);
        syncingTree = false;
    }
    networkPendingOpen = server;
    if (statusLabel) statusLabel->SetText(TrF("Listing the shared folders of {0}...", server));
    // Always asked afresh: a share added on the computer since shows up.
    QueueNetworkShares(server);
}

void UltraFilerWindow::QueueNetworkJob(const std::string& job) {
    if (std::find(networkQueue.begin(), networkQueue.end(), job) != networkQueue.end()) return;
    networkQueue.push_back(job);
    RunNextNetworkJob();
}

void UltraFilerWindow::RunNextNetworkJob() {
    if (networkBusy.load() || networkQueue.empty()) return;
    if (networkWorker.joinable()) networkWorker.join();
    const std::string job = networkQueue.front();
    networkQueue.pop_front();
    networkBusy.store(true);
    auto alive = probeAlive;
    networkWorker = std::thread([this, alive, job]() {
        std::vector<NetworkComputer> computers;
        std::vector<NetworkShare> shares;
        std::string error;
        try {
            if (job.empty()) computers = ListNetworkComputers();
            else ListNetworkShares(job, shares, error);
        } catch (const std::exception& e) {
            // An exception leaving a std::thread ends the process.
            error = e.what();
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || !alive->load()) {
            networkBusy.store(false);
            return;
        }
        app->PostToUIThread([this, alive, job, computers = std::move(computers),
                             shares = std::move(shares), error]() {
            if (!alive->load()) return;
            networkBusy.store(false);
            if (job.empty()) ApplyNetworkComputers(computers);
            else ApplyNetworkShares(job, shares, error);
            RunNextNetworkJob();
        });
    });
}

namespace {
    // A light drive colour for a dark tree: the same hue, at the lightness a
    // row tinted into the dark ground has (about 22 %), its saturation held
    // to a quiet 45 % so a pastel does not turn into a loud blue. A colour
    // already dark enough (luminance under 110) is returned as it is.
    Color DarkVariantOfDriveColor(const Color& c, const Color& ground) {
        const int luminance = (c.r * 299 + c.g * 587 + c.b * 114) / 1000;
        if (luminance < 110) return c;
        const float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
        const float maxC = std::max({r, g, b}), minC = std::min({r, g, b});
        const float lightness = (maxC + minC) / 2.0f;
        const float delta = maxC - minC;
        if (delta < 0.02f) {
            // Grey: a step above the ground, so the rows still stand out.
            const auto up = [](uint8_t v) { return static_cast<uint8_t>(std::min(255, v + 22)); };
            return Color(up(ground.r), up(ground.g), up(ground.b), 255);
        }
        float saturation = delta / (1.0f - std::fabs(2.0f * lightness - 1.0f));
        float hue;
        if (maxC == r)      hue = std::fmod((g - b) / delta, 6.0f);
        else if (maxC == g) hue = (b - r) / delta + 2.0f;
        else                hue = (r - g) / delta + 4.0f;
        hue *= 60.0f;
        if (hue < 0.0f) hue += 360.0f;
        saturation = std::min(saturation, 0.45f);
        const float l = 0.22f;
        const float chroma = (1.0f - std::fabs(2.0f * l - 1.0f)) * saturation;
        const float x = chroma * (1.0f - std::fabs(std::fmod(hue / 60.0f, 2.0f) - 1.0f));
        const float m = l - chroma / 2.0f;
        float rr = 0, gg = 0, bb = 0;
        if (hue < 60)       { rr = chroma; gg = x; }
        else if (hue < 120) { rr = x; gg = chroma; }
        else if (hue < 180) { gg = chroma; bb = x; }
        else if (hue < 240) { gg = x; bb = chroma; }
        else if (hue < 300) { rr = x; bb = chroma; }
        else                { rr = chroma; bb = x; }
        const auto to8 = [m](float v) {
            return static_cast<uint8_t>(std::clamp((v + m) * 255.0f + 0.5f, 0.0f, 255.0f));
        };
        return Color(to8(rr), to8(gg), to8(bb), 255);
    }
}

void UltraFilerWindow::ApplyTreeColors() {
    if (!folderTree) return;
    folderTree->SetSelectionColor(settings.treeSelectedFolderColor);
    // The selected row's text by its own background, as the drive rows'
    // below: the theme's text on the accent is dark under a dark theme (its
    // accent is a light blue), unreadable on the default mid blue
    folderTree->SetSelectionTextColor(InkOn(settings.treeSelectedFolderColor));
    // A dark drive background needs light text: the drive rows are the only
    // ones painted with a user-chosen colour, and black on dark blue is
    // unreadable - as the tree's own ink would be on a light drive row under
    // a dark theme, so the text colour is chosen by the row's own
    // background, not left to the tree (Colors::Black would mean "the
    // tree's default colour", which is the theme's ink).
    // The default drive colour is a light blue made for a light ground;
    // under a dark theme it is the accent tinted into the ground instead,
    // so the drive rows stand out as quietly as they do in light.
    //
    // Any other light colour drew the same light pastel band across a dark
    // tree, with dark text on it - (228, 232, 250), a shade off the default,
    // was reported from a settings file: every save writes the colour out,
    // and the exact match above missed it. Under a dark theme a light colour keeps its
    // hue and comes down to the ground's depth (DarkVariantOfDriveColor);
    // a dark colour the user chose stays as it is, in either look.
    Color drive = settings.treeDriveBackgroundColor;
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    if (theme.dark) {
        const ThemeRoles& r = theme.roles;
        if (drive == UltraFilerSettings::kDefaultTreeDriveBackgroundColor) {
            const auto mix = [](uint8_t a, uint8_t b) { return static_cast<uint8_t>(a + (b - a) * 0.18); };
            drive = Color(mix(r.ground.r, r.accent.r), mix(r.ground.g, r.accent.g), mix(r.ground.b, r.accent.b), 255);
        } else {
            drive = DarkVariantOfDriveColor(drive, r.ground);
        }
    }
    const int luminance = (drive.r * 299 + drive.g * 587 + drive.b * 114) / 1000;
    const Color driveTextColor = luminance < 128 ? Colors::White : Color(32, 32, 36, 255);
    // A connected phone is shown as the drive it is to the user, as Explorer
    // shows it among the drives of "This PC".
    for (const std::vector<std::string>* ids : {&treeDriveNodeIds, &treeDeviceNodeIds}) {
        for (const std::string& nodeId : *ids) {
            if (TreeNode* node = folderTree->FindNode(nodeId)) {
                node->data.backgroundColor = drive;
                node->data.textColor = driveTextColor;
            }
        }
    }
    folderTree->RequestRedraw();
}

// ===== FOLDER TREE: WIDTH =====

void UltraFilerWindow::ApplyTreeWidth(bool allowRetry) {
    int width = settings.treeFixedWidth;
    if (settings.treeWidthAuto) {
        // Before the tree is built there is nothing to fit: Show() asks again.
        if (!folderTree) return;
        const int rows = folderTree->GetRequiredWidth();
        if (rows <= 0) {
            // Not in a window yet, so nothing to measure the text with.
            UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
            if (allowRetry && app) {
                auto alive = probeAlive;
                app->PostToUIThread([this, alive]() {
                    if (alive->load()) ApplyTreeWidth(/*allowRetry=*/false);
                });
            }
            return;
        }
        width = rows + kTreeFitSlack;
    }
    treeWantedWidth = std::clamp(width, UltraFilerSettings::kMinTreeWidth,
                                 UltraFilerSettings::kMaxTreeWidth);
    PlaceTreeWidth(treeWantedWidth);
}

void UltraFilerWindow::PlaceTreeWidth(int width) {
    if (treePane && split) {
        // The tree's own pane. A fixed pane is not held back by the minimum
        // widths of the panes beside it, so it is kept to what they leave.
        const int index = split->GetPaneIndex(treePane.get());
        if (index < 0) return;
        const int axis = static_cast<int>(split->GetWidth());
        if (axis > 0) {
            const int line = split->EffectiveSplitterThickness();
            int room = axis - line - kFilerMinWidth;
            if (previewPane && split->GetPaneIndex(previewPane.get()) >= 0)
                room -= line + kPreviewMinWidth;
            width = std::max(UltraFilerSettings::kMinTreeWidth, std::min(width, room));
        }
        treePaneWidth = width;
        if (split->GetPaneFixedSize(static_cast<size_t>(index)) != width)
            split->SetPaneFixedSize(static_cast<size_t>(index), width);
    } else if (treeDockShown && folderTree) {
        // Docked beside a display in the split view: the pane keeps its
        // width and the display beside the tree takes the difference, down
        // to the display's own minimum. On the right, the pane is the part
        // beside the preview (rightDisplayPane).
        UltraCanvasContainer* pane = treeDockSide == SplitSide::Right
                ? rightDisplayPane.get() : filerPane.get();
        SetDockedTreeWidth(width, pane ? static_cast<int>(pane->GetWidth()) : 0);
    } else {
        // Out of the split view, hidden: the width it comes back with.
        treePaneWidth = width;
    }
}

void UltraFilerWindow::SetDockedTreeWidth(int width, int paneWidth) {
    if (!treeDockShown || !folderTree) return;
    if (paneWidth > 0)
        width = std::max(UltraFilerSettings::kMinTreeWidth,
                         std::min(width, paneWidth - kSplitPaneMinWidth));
    if (width == treePaneWidth) return;
    treePaneWidth = width;
    folderTree->layoutItem.SetFlexBasis(
            CSSLayout::Dimension::Px(static_cast<float>(width)));
    folderTree->InvalidateLayout();
}

void UltraFilerWindow::FitTreeToRoom() {
    // Not asked for yet: the fit still to come keeps itself to the room.
    if (treeWantedWidth <= 0) return;
    if (treePane && split) {
        const int index = split->GetPaneIndex(treePane.get());
        if (index < 0) return;
        // A divider dragged since the last fit moved the pane's width away
        // from what was placed: the dragged width is the one the window keeps
        // to from here, until the next fit.
        const int current = split->GetPaneFixedSize(static_cast<size_t>(index));
        if (current > 0 && current != treePaneWidth) treeWantedWidth = current;
    }
    PlaceTreeWidth(treeWantedWidth);
}

void UltraFilerWindow::ScheduleTreeFit() {
    if (!settings.treeWidthAuto || treeFitPosted) return;
    UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    treeFitPosted = true;
    auto alive = probeAlive;
    app->PostToUIThread([this, alive]() {
        if (!alive->load()) return;   // window destroyed meanwhile
        treeFitPosted = false;
        ApplyTreeWidth();
    });
}

void UltraFilerWindow::EnsureTreeChildren(TreeNode* node) {
    if (!node) return;
    const std::string path = node->data.nodeId;
    // A remote folder's children come from the drive's listing, never from
    // the local filesystem - and never by waiting on a server here, on the UI
    // thread. LoadRemoteTreeChildren answers from the cache and leaves the
    // fetch it queues to arrive through onListingArrived, which calls it
    // again. It keeps its own record of what is loaded, so the guard below
    // (which would mark the path scanned before any answer was in) is not
    // used for remote paths.
    if (IsRemoteFilerPath(path)) {
        LoadRemoteTreeChildren(path, /*listingReady=*/false);
        // Expanded by the user and not in yet: the status bar says what it
        // waits for - a folder being read ahead reports nothing of its own.
        if (TreeNode* row = folderTree ? folderTree->FindNode(path) : nullptr;
            row && row->data.loading)
            WatchTreeFetch(path);
        return;
    }
    // A computer of the Network section: its children are its shares, listed
    // off the UI thread (they arrive through ApplyNetworkShares).
    if (IsNetworkServerPath(path)) {
        if (!treeChildrenLoaded.count(path)) QueueNetworkShares(path);
        return;
    }
    // Once per node: the placeholder is only a hint that a scan is due, and a
    // node may reach this before its probe has even added one.
    if (!treeChildrenLoaded.insert(path).second) return;
    // Add the real children before removing the placeholder: a node whose
    // last child is removed is demoted to a leaf, which drops its expanded
    // state and made the first expansion of a folder appear to do nothing.
    for (const TreeChild& c : TreeChildrenOf(path, settings.homeShowPredefinedOnly))
        AddTreeFolderNode(path, c.path, c.label, c.icon);
    folderTree->RemoveNode(PlaceholderId(path));
    ScheduleTreeFit();
}

void UltraFilerWindow::DropTreeSubtree(const std::string& path) {
    if (folderTree) folderTree->RemoveNode(path);
    ScheduleTreeFit();
    // Forget that anything at or below it was ever scanned: a folder of the
    // same name put back there later is a fresh subtree, not this one.
    for (auto it = treeChildrenLoaded.begin(); it != treeChildrenLoaded.end();) {
        if (IsPathInside(*it, path)) it = treeChildrenLoaded.erase(it);
        else ++it;
    }
}

// Brings the folder tree back in line with the disk after the content of
// `folder` changed - a subfolder created, renamed, deleted, or moved in or out
// by a cut and paste (Ctrl+X / Ctrl+V), a drag and drop or a context menu.
// Without this a folder moved away kept its row (and its whole subtree) until
// the window was restarted, and the folder it landed in never grew one.
// Only what the tree already shows is touched: a folder nobody has expanded
// yet stays unscanned, and only the expand button it would be drawn with is
// put right.
void UltraFilerWindow::RefreshTreeFolder(const std::string& folder) {
    if (!folderTree || folder.empty()) return;
    // A remote folder is not on this disk. Left to the code below, the
    // is_directory test would answer no and the row - with everything under
    // it - would be dropped from the tree. The drive's own listing is what
    // brings a remote row back in line.
    if (IsRemoteFilerPath(folder)) {
        LoadRemoteTreeChildren(folder, /*listingReady=*/false);
        return;
    }
    TreeNode* node = folderTree->FindNode(folder);
    if (!node) return;   // the tree never reached this far: nothing is stale

    std::error_code ec;
    // The changed folder can be the one that went away: a move reports the
    // folder an entry left, and that folder may itself have been moved.
    if (!fs::is_directory(UltraCanvas::PathFromUtf8(folder), ec) || ec) {
        DropTreeSubtree(folder);
        RefreshPinnedTreeNodes();
        folderTree->RequestRedraw();
        return;
    }

    if (!treeChildrenLoaded.count(folder)) {
        // Never expanded, so it holds no rows that could be wrong - only the
        // expand button, which the "..." placeholder child carries.
        if (TreeFolderHasChildren(folder, curatedHomeActive.load()))
            QueueSubfolderProbe(folder);   // adds the placeholder if it is missing
        else
            folderTree->RemoveNode(PlaceholderId(folder));
        folderTree->RequestRedraw();
        return;
    }

    const std::vector<TreeChild> wanted =
            TreeChildrenOf(folder, settings.homeShowPredefinedOnly);
    std::unordered_set<std::string> wantedPaths;
    for (const TreeChild& c : wanted) wantedPaths.insert(c.path);

    // Rows whose folder is gone - moved away, renamed or deleted. Collected
    // before anything is removed: dropping a row edits node->children.
    std::vector<std::string> gone;
    std::unordered_set<std::string> kept;
    for (const std::unique_ptr<TreeNode>& child : node->children) {
        const std::string& id = child->data.nodeId;
        if (id.find(kPlaceholderSuffix) != std::string::npos) continue;
        if (wantedPaths.count(id)) kept.insert(id);
        else                       gone.push_back(id);
    }
    for (const std::string& path : gone) DropTreeSubtree(path);

    // Rows that appeared - a folder created here, or one pasted or dropped in.
    bool added = false;
    for (const TreeChild& c : wanted) {
        if (kept.count(c.path)) continue;
        AddTreeFolderNode(folder, c.path, c.label, c.icon);
        added = true;
    }
    // A new row is appended, so it would sit below the rows already there;
    // the tree lists a folder's children by name, the way TreeChildrenOf
    // sorted them.
    if (added) folderTree->SortNodeChildren(folder, false, true);
    // A pin into a folder that is gone leaves the Pinned section, exactly as
    // it does when the folder is deleted from the tree's own context menu.
    if (!gone.empty()) RefreshPinnedTreeNodes();
    if (added || !gone.empty()) {
        folderTree->RequestRedraw();
        ScheduleTreeFit();
    }
}

// What the window does with a folder the user changed the content of, from
// wherever the change came: the folder joins the History view's Folders tab,
// the folder tree is brought back in line with the disk, and every other
// display of that same folder re-lists it. `source` is the widget that did the
// work and reported it - it has already re-listed itself, and asking it again
// from inside its own notification would only cost a second scan.
void UltraFilerWindow::HandleFolderModified(const std::string& folder,
                                            UltraCanvasFilerWidget* source) {
    RecordFolderInHistory(folder);
    RefreshTreeFolder(folder);
    // A pinned file deleted here is forgotten now, while that is certain: the
    // next start could not tell it from one whose drive is away.
    ReadPins();
    // A folder cut away in one tab and pasted in another changed both folders,
    // and only the pasting widget knows it: without this the tab the folder
    // came from went on listing it until it was navigated away from.
    for (FilerTabState* state : FolderDisplayStates()) {
        UltraCanvasFilerWidget* tabFiler = state->filer.get();
        if (!tabFiler || tabFiler == source) continue;
        if (tabFiler->IsShowingFileList()) continue;   // search results: not a folder
        if (tabFiler->GetPath() == folder) tabFiler->Refresh();
    }
    if (folderPreview && folderPreview.get() != source &&
        folderPreview->GetPath() == folder)
        folderPreview->Refresh();
}

// ===== FOLDER TREE: CLOUD STORAGE SECTION =====

void UltraFilerWindow::QueueCloudStorageDiscovery() {
    // Asking every provider where it put its folder is cheap but not free -
    // a registry read, a JSON file, a volume label per fixed drive on Windows,
    // a GVFS mount listing on Linux - and one wedged mount would hold up the
    // window. It runs on its own thread and the section appears when it
    // answers, the way the expand buttons do.
    //
    // Asked again whenever a volume appears, because a cloud folder can arrive
    // with one - a Google Drive mounted as its own drive letter is the case
    // this exists for. The busy flag, not the thread's joinability, is what
    // keeps two lookups from overlapping; the finished thread of the previous
    // lookup is joined here rather than left dangling.
    if (cloudWorkerBusy.exchange(true)) return;
    if (cloudWorker.joinable()) cloudWorker.join();
    auto alive = probeAlive;
    cloudWorker = std::thread([this, alive]() {
        // Releasing the busy flag is this thread's job, on every way out:
        // a lookup that finds nothing - the normal answer on a machine with
        // no sync client installed - must not cost the Cloud section for the
        // rest of the session, and neither must a provider that throws. The
        // hand-off below is the one exception: once the results are on their
        // way to the UI thread, clearing the flag belongs to the callback
        // that applies them, so the guard is dismissed first. Clearing it
        // here as well would release a *later* lookup's flag and let two
        // overlap - the one thing the flag exists to prevent.
        //
        // Touching the window from this thread is safe: the destructor's
        // StopCloudStorageDiscovery() joins, so the window outlives the
        // guard. Only the posted callback can arrive after the window is
        // gone, which is what `alive` is for.
        struct BusyFlagGuard {
            std::atomic<bool>* flag;
            ~BusyFlagGuard() { if (flag) flag->store(false); }
            void Dismiss() { flag = nullptr; }
        } busy{&cloudWorkerBusy};

        // An exception leaving a std::thread ends the process; a provider
        // whose registry or config cannot be read costs this one lookup.
        std::vector<CloudStorageInfo> found;
        try {
            found = GetCloudStorageFolders();
        } catch (const std::exception& e) {
            debugOutput << "UltraFiler: cloud storage discovery failed: "
                        << e.what() << std::endl;
            return;
        } catch (...) {
            debugOutput << "UltraFiler: cloud storage discovery failed" << std::endl;
            return;
        }
        if (found.empty()) return;
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        // Dismissed before the post, not after: the callback can run the
        // moment it is queued, and a guard that fired afterwards would clear
        // a flag the next lookup had already taken.
        busy.Dismiss();
        app->PostToUIThread([this, alive, found = std::move(found)]() {
            // Window destroyed meanwhile: the flag died with it, so there is
            // nothing to release - and nothing left to read it.
            if (!alive->load()) return;
            ApplyCloudStorageFolders(found);
            cloudWorkerBusy.store(false);
        });
    });
}

void UltraFilerWindow::StopCloudStorageDiscovery() {
    // Joined rather than detached, like the subfolder probe: the thread posts
    // back into the window, so it must not outlive it - nor the application it
    // posts through.
    if (cloudWorker.joinable()) cloudWorker.join();
}

void UltraFilerWindow::ApplyCloudStorageFolders(
        const std::vector<CloudStorageInfo>& found) {
    if (found.empty() || !folderTree) return;
    TreeNode* cloud = folderTree->FindNode(kCloudNodeId);
    if (!cloud) return;
    for (const CloudStorageInfo& c : found) {
        // A re-run answers with the folders that were already there as well;
        // the tree does not reject a duplicate id, it shows the row twice.
        if (folderTree->FindNode(c.path)) continue;
        AddTreeFolderNode(kCloudNodeId, c.path, c.label, "cloud.svg");
    }
    if (cloud->children.empty()) return;   // every folder vanished meanwhile
    // Shown open: a section of two or three entries that has to be unfolded
    // first hides exactly what it was added to surface.
    folderTree->SetNodeVisible(cloud, true);
    folderTree->ExpandNode(cloud);
    folderTree->RequestRedraw();
    ScheduleTreeFit();
    // The Computer page lists the same folders.
    if (computerShown) RefreshComputerFolders();
    SyncPinnedTreeRows();   // a pinned copy of a row just added takes its icon and name
}

// ===== FOLDER TREE: BACKGROUND "HAS SUBFOLDERS?" PROBE =====

void UltraFilerWindow::QueueSubfolderProbe(const std::string& path) {
    std::lock_guard<std::mutex> lk(probeMutex);
    if (probeShutdown) return;
    // Newest first: the folder the user just expanded is answered before the
    // backlog of whatever was expanded earlier.
    probeQueue.push_front(path);
    StartSubfolderProbeWorkerLocked();
    probeCond.notify_one();
}

void UltraFilerWindow::StartSubfolderProbeWorkerLocked() {
    if (probeWorker.joinable() || probeShutdown) return;
    probeWorker = std::thread([this]() { SubfolderProbeWorkerMain(); });
}

void UltraFilerWindow::StopSubfolderProbeWorker() {
    {
        std::lock_guard<std::mutex> lk(probeMutex);
        probeShutdown = true;
        probeQueue.clear();
    }
    probeCond.notify_all();
    if (probeWorker.joinable()) probeWorker.join();
}

void UltraFilerWindow::SubfolderProbeWorkerMain() {
    for (;;) {
        std::string path;
        {
            std::unique_lock<std::mutex> lk(probeMutex);
            probeCond.wait(lk, [this]() { return probeShutdown || !probeQueue.empty(); });
            if (probeShutdown) return;
            path = std::move(probeQueue.front());
            probeQueue.pop_front();
        }

        // The directory open - outside the lock, off the UI thread. The home
        // mode comes through the atomic: `settings` belongs to the UI thread.
        // A throw here would end the process (nothing catches what leaves a
        // std::thread); a folder that cannot be read is shown as a leaf.
        bool has = false;
        try {
            has = TreeFolderHasChildren(path, curatedHomeActive.load());
        } catch (const std::exception& e) {
            debugOutput << "UltraFiler: subfolder probe failed for \"" << path
                        << "\": " << e.what() << std::endl;
        } catch (...) {
            debugOutput << "UltraFiler: subfolder probe failed for \"" << path
                        << "\"" << std::endl;
        }
        if (!has) continue;   // leaf folder: nothing to change on the node

        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) continue;
        auto alive = probeAlive;
        app->PostToUIThread([this, alive, path]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            ApplySubfolderProbe(path, true);
        });
    }
}

void UltraFilerWindow::ApplySubfolderProbe(const std::string& path,
                                           bool hasSubfolders) {
    if (!hasSubfolders || !folderTree) return;
    // A node that has since been expanded already holds its real children.
    if (treeChildrenLoaded.count(path)) return;
    TreeNode* node = folderTree->FindNode(path);
    if (!node || !node->children.empty()) return;
    TreeNodeData placeholder;
    placeholder.nodeId = PlaceholderId(path);
    placeholder.text = "...";
    folderTree->AddNode(path, placeholder);
    folderTree->RequestRedraw();   // the row gained its expand button
}

void UltraFilerWindow::SyncTreeSelection(const std::string& path) {
    if (!folderTree) return;
    TreeNode* node = folderTree->FindNode(path);
    if (!node) {
        // Expand the deepest known ancestor down towards the target folder.
        std::vector<std::string> chain;    // [path, parent, ..., root]
        if (IsRemoteFilerPath(path)) {
            // A remote path climbs by its own scheme. fs::path would read
            // "ultracloud://acct/Videos" as an ordinary relative path and
            // never arrive at the drive's root, which is spelled with the
            // trailing slash RemoteFilerParent returns.
            for (std::string p = path; !p.empty(); p = RemoteFilerParent(p))
                chain.push_back(p);
        } else {
            fs::path p(UltraCanvas::PathFromUtf8(path));
            while (true) {
                chain.push_back(PathToUtf8(p));
                const fs::path parent = p.parent_path();
                if (parent.empty() || parent == p) break;
                p = parent;
            }
        }
        size_t idx = 0;
        TreeNode* anchor = nullptr;
        for (size_t i = 0; i < chain.size() && !anchor; ++i) {
            anchor = folderTree->FindNode(chain[i]);
            idx = i;
        }
        if (!anchor) return;
        // Opening the branch shows rows the tree was not fitted to.
        ScheduleTreeFit();
        while (idx > 0) {
            EnsureTreeChildren(anchor);
            anchor->Expand();
            --idx;
            TreeNode* next = folderTree->FindNode(chain[idx]);
            // A folder the tree's listing leaves out - a hidden one (~/.config,
            // AppData), or one outside the curated Home list - is still where
            // the display now is: Extras > Open location and a typed location
            // go there all the time. Its row is added on demand, so the tree
            // shows where the display is instead of keeping the old selection.
            if (!next && !IsRemoteFilerPath(chain[idx])) {
                std::error_code ec;
                const fs::path dir = UltraCanvas::PathFromUtf8(chain[idx]);
                if (fs::is_directory(dir, ec) && !ec) {
                    std::string label = PathToUtf8(dir.filename());
                    if (label.empty()) label = chain[idx];
                    AddTreeFolderNode(anchor->data.nodeId, chain[idx], label,
                                      "folder-brown.svg");
                    next = folderTree->FindNode(chain[idx]);
                    if (next) {
                        // Drawn lighter: a folder the tree only shows because
                        // the display went there.
                        next->data.dimmed = true;
                        PlaceTreeRowByName(anchor, next);
                    }
                }
            }
            anchor = next;
            if (!anchor) return;   // gone, or not a folder on this disk
        }
        node = anchor;
    }
    syncingTree = true;
    folderTree->SelectNode(node);
    syncingTree = false;
}

// ===== FOLDER TREE: PINNED SECTION + CONTEXT MENU =====

std::string UltraFilerWindow::TreeNodeTargetPath(const TreeNode* node) const {
    if (!node) return {};
    const std::string& id = node->data.nodeId;
    if (id == kTreeRootNodeId || id == kComputerNodeId || id == kPinnedNodeId ||
        id == kCloudNodeId || id == kRemoteNodeId || id == kRamNodeId ||
        id == kFilesAppNodeId || id == kWslNodeId || id == kNetworkNodeId)
        return {};
    if (id.compare(0, kPinnedChildPrefixLen, kPinnedChildPrefix) == 0)
        return id.substr(kPinnedChildPrefixLen);
    // The lazy "..." placeholder children are not folders.
    if (id.find(kPlaceholderSuffix) != std::string::npos) return {};
    return id;
}

void UltraFilerWindow::RefreshPinnedTreeNodes() {
    ShowPinnedTreeNodes();
    ReadPins();
}

void UltraFilerWindow::ShowPinnedTreeNodes() {
    if (!folderTree) return;
    TreeNode* pinned = folderTree->FindNode(kPinnedNodeId);
    if (!pinned) return;
    // The rows are made again only when the pins changed: a reading that finds
    // everything where it was leaves the selection alone.
    const std::vector<FilerFavoriteItem>& items = favorites.Items(FilerFavoriteKind::Tree);
    const bool current = std::equal(
            pinned->children.begin(), pinned->children.end(), items.begin(), items.end(),
            [](const std::unique_ptr<TreeNode>& row, const FilerFavoriteItem& item) {
        return row->data.nodeId == kPinnedChildPrefix + item.path;
    });
    if (!current) {
        while (!pinned->children.empty())
            folderTree->RemoveNode(pinned->children.front()->data.nodeId);
        for (const FilerFavoriteItem& item : items)
            folderTree->AddNode(kPinnedNodeId, MakeFolderNodeData(kPinnedChildPrefix + item.path,
                                                                  PinnedTreeLabel(item.path),
                                                                  "folder-brown.svg"));
    }
    // Each bookmark shows the icon and name of the folder's own row, and
    // whether its drive is away.
    SyncPinnedTreeRows();
    if (current && pinned->data.visible == !pinned->children.empty()) return;
    // An empty section is just a header over nothing: hide it entirely while
    // nothing is pinned, and show it open — its entries are the point of it.
    // SetNodeVisible measures the rows again: setting data.visible by hand
    // left the scrollbar sized for the section after its last entry went.
    folderTree->SetNodeVisible(pinned, !pinned->children.empty());
    if (pinned->data.visible) folderTree->ExpandNode(pinned);
    folderTree->RequestRedraw();
    ScheduleTreeFit();
}

void UltraFilerWindow::RevealPinnedTreeSection() {
    // Show the new entry rather than leaving it behind a collapsed header.
    if (TreeNode* pinned = folderTree ? folderTree->FindNode(kPinnedNodeId) : nullptr) {
        folderTree->ExpandNode(pinned);
        folderTree->RequestRedraw();
    }
}

MenuItemData UltraFilerWindow::BuildPinSubmenu(const std::string& target, bool enabled) {
    // Pin: the flags show where this folder is pinned right now; toggling a
    // flag pins it there / unpins it from there. An application bundle (the
    // tree lists those too on macOS) is pinned as the file display pins it:
    // under Favorites > Apps, and never into the tree's Pinned section.
    const bool isFolder = enabled;
    const FilerFavoriteKind favoriteKind =
            isFolder ? FavoriteKindOfFolderPath(target) : FilerFavoriteKind::Folder;
    const bool isApp = favoriteKind == FilerFavoriteKind::App;
    MenuItemData pinToTree = MenuItemData::Checkbox(Tr("To Treeview"),
            isFolder && favorites.IsPinned(FilerFavoriteKind::Tree, target),
            [this, target](bool checked) {
        if (checked) {
            favorites.Pin(FilerFavoriteKind::Tree, target);
            RefreshPinnedTreeNodes();
            RevealPinnedTreeSection();
        } else {
            favorites.Unpin(FilerFavoriteKind::Tree, target);
            RefreshPinnedTreeNodes();
        }
    });
    pinToTree.enabled = isFolder && !isApp;

    MenuItemData pinToFavorites = MenuItemData::Checkbox(Tr("To Favorites"),
            isFolder && favorites.IsPinned(favoriteKind, target),
            [this, target, favoriteKind](bool checked) {
        if (checked) favorites.Pin(favoriteKind, target);
        else favorites.Unpin(favoriteKind, target);
        RepaintFavoriteMarks();
        if (favoritesShown) {
            RefreshFavoritesTabs();
            UpdateStatusBar();
        }
    });
    pinToFavorites.enabled = isFolder;
    // An application bundle can only go to Favorites, so the menu closes
    // once it is pinned; a folder's list stays open for the other flag.
    pinToFavorites.closesMenu = isApp;

    MenuItemData pinSubmenu = MenuItemData::Submenu(Tr("Pin"), MenuIconPath("pin.svg"),
            {pinToTree, pinToFavorites});
    pinSubmenu.enabled = isFolder;
    return pinSubmenu;
}

void UltraFilerWindow::ShowTreeContextMenu(TreeNode* node, const UCEvent& event) {
    if (!node || !window) return;
    const std::string target = TreeNodeTargetPath(node);
    const bool isFolder = !target.empty();
    const std::string& id = node->data.nodeId;
    const bool isPinnedEntry =
            id.compare(0, kPinnedChildPrefixLen, kPinnedChildPrefix) == 0;
    // Home, File System, the drive roots, the cloud folders and the remote
    // drives are the roots of the tree - the first sit directly under
    // Computer, the others under Cloud Storage and Remote Drives. Deleting one
    // of those from a context menu would be a catastrophe (a cloud folder
    // syncs the deletion to every other device, and a remote drive's root is
    // somebody's server), so they keep Delete disabled.
    const bool isTopLevelRoot = !isPinnedEntry && node->parent &&
            (node->parent->data.nodeId == kComputerNodeId ||
             node->parent->data.nodeId == kCloudNodeId ||
             node->parent->data.nodeId == kRemoteNodeId ||
             node->parent->data.nodeId == kRamNodeId ||
             node->parent->data.nodeId == kFilesAppNodeId);
    // A folder picked from the Files app (iOS): its row can be taken off the
    // list, which forgets the access and leaves the folder as it is.
    const bool isFilesAppRow = isTopLevelRoot &&
            node->parent->data.nodeId == kFilesAppNodeId;
    // ... except a remote drive's own row, where Delete means the drive, not
    // what is on it: UltraFiler forgets the drive's settings and password,
    // and the server keeps every file. It is the one way to be rid of a
    // drive that can no longer sign in, and Configure drive beside it the
    // way to mend one.
    const bool isRemoteDriveRow = isTopLevelRoot &&
            node->parent->data.nodeId == kRemoteNodeId && IsRemoteFilerPath(target);
    // A RAM disc's own row - whichever section it sits in - is the one place
    // it can be ejected from. The list is asked as well as the section: the
    // disc's path can already have had a row elsewhere (a volume on macOS,
    // /dev/shm opened under File System on Linux) when the section was filled.
    bool isRamDisc = false;
    if (isFolder && !isPinnedEntry) {
        isRamDisc = std::find(treeRamDiskNodeIds.begin(), treeRamDiskNodeIds.end(),
                              id) != treeRamDiskNodeIds.end();
        for (const auto& disc : isRamDisc ? std::vector<UltraFilerRamDisks::RamDisc>()
                                          : UltraFilerRamDisks::List())
            if (disc.mountPath == target) isRamDisc = true;
    }

    std::vector<std::string> clipboardFiles;
    bool clipboardCut = false;
    if (UltraCanvasClipboard* cb = GetClipboard())
        cb->GetFiles(clipboardFiles, clipboardCut);

    MenuItemData copyItem = MenuItemData::Action(Tr("Copy"), MenuIconPath("copy.svg"), [target]() {
        if (UltraCanvasClipboard* cb = GetClipboard())
            cb->SetFiles({target}, false);
    });
    copyItem.enabled = isFolder;

    MenuItemData deleteItem = MenuItemData::Action(Tr("Delete"), MenuIconPath("delete.svg"),
            [this, target, isRemoteDriveRow]() {
        if (isRemoteDriveRow) ConfirmRemoveRemoteDrive(target);
        else ConfirmDeleteTreeFolder(target);
    });
    // A pin whose drive is away: nothing there to delete or to paste into.
    const bool isAway = isPinnedEntry && PinIsAway(target);
    deleteItem.enabled = isFolder && (!isTopLevelRoot || isRemoteDriveRow) && !isAway;

    // Paste needs a target folder under the cursor - and files to paste.
    MenuItemData pasteItem = MenuItemData::Action(Tr("Paste"), MenuIconPath("paste.svg"),
            [this, target]() {
        PasteIntoFolder(target);
    });
    pasteItem.enabled = isFolder && !clipboardFiles.empty() && !isAway;

    MenuItemData pinSubmenu = BuildPinSubmenu(target, isFolder);

    MenuItemData unpinItem = MenuItemData::Action(Tr("Unpin"), MenuIconPath("unpin.svg"),
            [this, target]() {
        favorites.Unpin(FilerFavoriteKind::Tree, target);
        RefreshPinnedTreeNodes();
    });
    unpinItem.enabled = isPinnedEntry;

    // The folder read again, with its rows below it - on a drive, asked of
    // the server again, which is the only way to see what another device
    // changed there.
    MenuItemData refreshItem = MenuItemData::Action(Tr("Refresh"), MenuIconPath("refresh.svg"),
            [this, target]() {
        RefreshFolderEverywhere(target);
    });
    refreshItem.enabled = isFolder;

    MenuItemData configureDrive = MenuItemData::Action(Tr("Configure drive"), MenuIconPath("settings.svg"),
            [this, target]() {
        ConfigureRemoteDrive(target);
    });

    // The drive rows follow the machine on their own (RefreshDriveNodes, run
    // from the volume monitor); this is the manual way to the same pass, for a
    // mount the platform reports through a channel nothing listens on.
    MenuItemData refreshDrives = MenuItemData::Action(Tr("Refresh drives"), MenuIconPath("refresh-drives.svg"),
            [this]() {
        RefreshDriveNodes();
    });

    MenuItemData ejectRamDisk = MenuItemData::Action(Tr("Eject RAM disc"), MenuIconPath("eject.svg"),
            [this, target]() {
        ConfirmEjectRamDisk(target);
    });

    // A USB stick's, a memory card's or an external disk's own row: the
    // drive's volumes unmounted and the drive powered off, so it can be
    // pulled out.
    const bool isRemovableRow = isFolder && !isPinnedEntry && !isRamDisc &&
                                std::find(treeDriveNodeIds.begin(), treeDriveNodeIds.end(),
                                          id) != treeDriveNodeIds.end() &&
                                RemovableDriveFor(target) != nullptr;
    MenuItemData safelyRemove = MenuItemData::Action(Tr("Safely remove"), MenuIconPath("eject.svg"),
            [this, target]() {
        SafelyRemoveDrive(target);
    });
    safelyRemove.enabled = !safeRemoveBusy.load() && !driveRemoval;

    MenuItemData removeFilesApp = MenuItemData::Action(Tr("Remove from the list"),
            MenuIconPath("unpin.svg"), [this, target]() {
        RemoveFilesAppFolder(target);
    });

    // Every entry carries an icon of media/icons/menu/ (MenuIconPath), the
    // set of the file display's context menu: Copy, Delete, Paste, Pin and
    // Unpin show the same pictures in both.
    MenuStyle style = MenuStyle::Default();
    style.font.fontSize = UiFontSize();
    treeContextMenu = std::make_shared<UltraCanvasMenu>("ufl-tree-menu", 0, 0, 180, 0);
    treeContextMenu->SetMenuType(MenuType::PopupMenu);
    treeContextMenu->SetStyle(style);
    treeContextMenu->AddItem(copyItem);
    treeContextMenu->AddItem(deleteItem);
    treeContextMenu->AddItem(pasteItem);
    treeContextMenu->AddItem(MenuItemData::Separator());
    treeContextMenu->AddItem(pinSubmenu);
    treeContextMenu->AddItem(unpinItem);
    treeContextMenu->AddItem(MenuItemData::Separator());
    treeContextMenu->AddItem(refreshItem);
    // Only on a remote drive's row, as Eject below is only on a RAM disc's.
    if (isRemoteDriveRow) treeContextMenu->AddItem(configureDrive);
    // Only on a RAM disc's row: on any other row it could only be disabled,
    // and a disabled Eject on every folder suggests folders can be ejected.
    if (isRamDisc) treeContextMenu->AddItem(ejectRamDisk);
    if (isRemovableRow) treeContextMenu->AddItem(safelyRemove);
    if (isFilesAppRow) treeContextMenu->AddItem(removeFilesApp);
    treeContextMenu->AddItem(refreshDrives);
    treeContextMenu->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
}

void UltraFilerWindow::PasteIntoFolder(const std::string& folder) {
    std::vector<std::string> paths;
    bool cut = false;
    if (UltraCanvasClipboard* cb = GetClipboard()) cb->GetFiles(paths, cut);
    if (paths.empty()) return;

    // A drive's folder takes them as an upload - folders as trees - the way
    // a paste into it shown in the display does; the local paste below would
    // only say it is not a folder of this computer.
    if (IsRemoteFilerPath(folder)) {
        std::string why;
        for (const std::string& p : paths) {
            if (IsRemoteFilerPath(p)) {
                why = Tr("Moving or copying within a drive is not supported "
                         "yet - copy the files to this computer first.");
                break;
            }
        }
        if (why.empty() && remoteDrives && remoteDrives->CanUpload(folder)) {
            UploadToRemoteFolder(folder, paths, why);
        } else if (why.empty()) {
            why = Tr("Cannot upload to this drive.");
        }
        if (!why.empty() && statusLabel) statusLabel->SetText(why);
        return;
    }

    if (!filer) return;
    // The filer widget runs the paste, so name conflicts go through its
    // Keep both / Replace / Skip dialog exactly like a paste in the view.
    filer->PasteFilesInto(folder, std::move(paths), cut,
                          [this, folder](bool changed) {
        if (!changed) return;
        // Pasting is work done in the folder, exactly like a paste in the
        // filer: the History, the tree and every display of it follow.
        HandleFolderModified(folder);
    });
}

void UltraFilerWindow::ConfirmDeleteTreeFolder(const std::string& path) {
    if (!filer) return;
    // The filer widget asks and runs the delete, so the tree offers the same
    // Move to Trash / Delete permanently choice (and the preview of what the
    // folder holds) as a delete in the view, and a folder that takes a while
    // to empty gets its progress window - and its "cannot delete" dialog -
    // exactly like one started there.
    const std::string parent = PathToUtf8(PathFromUtf8(path).parent_path());
    filer->ConfirmDeletePaths({path}, [this, path, parent](bool changed) {
        if (!changed) return;
        // Take the folder out of the tree, its pins, and the bookkeeping of
        // scanned nodes (it may be recreated and scanned again later).
        DropTreeSubtree(path);
        RefreshPinnedTreeNodes();
        // Tabs that were inside the deleted folder move to its parent; tabs
        // showing the parent re-list it without the deleted entry.
        for (FilerTabState* state : FolderDisplayStates()) {
            if (!state->filer) continue;
            const std::string shown = state->filer->GetPath();
            if (IsPathInside(shown, path)) state->filer->SetPath(parent);
            else if (shown == parent) state->filer->Refresh();
        }
        RecordFolderInHistory(parent);
        UpdateStatusBar();
    });
}

// ===== TABS =====

void UltraFilerWindow::BuildTabbedContainer() {
    // The strip alone is this element - it is exactly one tab high and sits at
    // the top of the window; the pages go into `tabContentHost`, which
    // BuildSplitLayout puts in the folder pane of the split.
    tabbedContainer = std::make_shared<UltraCanvasTabbedContainer>(
            "ufl-tabs", 0, 0, 0, kTabStripHeight);
    tabbedContainer->fontSize = static_cast<int>(UiFontSize());
    tabbedContainer->SetTabHeight(kTabStripHeight);
    tabbedContainer->SetTabMinWidth(90);
    tabbedContainer->SetCloseMode(TabCloseMode::Closable);
    tabbedContainer->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                               .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    tabContentHost = MakeLayoutBox("ufl-tab-content");
    tabContentHost->layout.SetFlexColumn()
                          .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    tabContentHost->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    tabbedContainer->SetContentHost(tabContentHost);

    // "+" at the end of the tab list opens another tab - on the folder the
    // active tab is showing, on the Home folder, or on the Computer page, per
    // Settings > Display > New tab. The current folder is what it always was
    // and stays the default.
    tabbedContainer->SetNewTabButtonPosition(NewTabButtonPosition::AfterTabs);
    tabbedContainer->SetShowNewTabButton(true);
    // Idle it is just the "+" on the strip; its shape and hover colour only
    // show while the mouse is over it, a gap clear of the last tab's outline,
    // and follow the tab style (ApplyTabStripStyle).
    tabbedContainer->SetNewButtonColor(Colors::Transparent);
    // Settings > Display > Tab style, loaded before the strip was built.
    ApplyTabStripStyle();
    tabbedContainer->onNewTabRequest = [this]() {
        std::string path;
        if (settings.newTabStart == FilerNewTabStart::CurrentFolder && filer)
            path = filer->GetPath();
        if (path.empty()) path = UserHomeDir();
        AddNewTab(path, true);
        // Computer is a page, not a folder: the new tab holds the Home folder
        // and the page goes up over it - as the tree's "Computer" entry does
        // for a tab that is already open - so picking a drive or a folder on
        // it, Esc, or Back leaves the tab with a folder to show.
        if (settings.newTabStart == FilerNewTabStart::Computer)
            SetComputerPageVisible(true);
    };

    tabbedContainer->onTabClose = [this](int index) {
        // The last remaining tab stays open.
        if (tabStates.size() <= 1) return false;
        if (index >= 0 && index < (int)tabStates.size()) {
            // A scan filling this tab has nothing left to fill, and its state
            // must not outlive the tab it points at.
            if (searchTab == tabStates[index].get()) {
                StopSubfolderSearch();
                searchStatus.clear();
                searchQueryText.clear();
            }
            // Not destroyed here: its workers may be busy, and the
            // destructor would wait for them on this thread.
            RetireDisplay(std::move(tabStates[index]));
            tabStates.erase(tabStates.begin() + index);
        }
        return true;
    };
    tabbedContainer->onTabChange = [this](int /*oldIndex*/, int newIndex) {
        HandleTabSwitched(newIndex);
    };
    tabbedContainer->onTabReorder = [this](int from, int to) {
        if (from < 0 || to < 0 || from >= (int)tabStates.size() ||
            to >= (int)tabStates.size() || from == to)
            return;
        auto st = std::move(tabStates[from]);
        tabStates.erase(tabStates.begin() + from);
        tabStates.insert(tabStates.begin() + to, std::move(st));
    };
}

void UltraFilerWindow::RetireDisplay(std::unique_ptr<FilerTabState> state) {
    if (!state) return;
    if (state->filer) state->filer->RequestBackgroundStop();
    retiredDisplays.push_back(std::move(state));
    ReapRetiredDisplays();   // the common case: nothing was running
    if (retiredDisplays.empty() || retiredReapTimer != InvalidTimerId) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;   // no timers: destroyed with the window
    retiredReapTimer = app->StartTimer(100, true, [this](TimerId) {
        ReapRetiredDisplays();
        if (!retiredDisplays.empty()) return;
        if (auto* a = UltraCanvasApplication::GetInstance())
            a->StopTimer(retiredReapTimer);
        retiredReapTimer = InvalidTimerId;
    });
}

void UltraFilerWindow::ReapRetiredDisplays() {
    // Only displays whose workers have all returned: their destructor's
    // waits are then instant.
    retiredDisplays.erase(
            std::remove_if(retiredDisplays.begin(), retiredDisplays.end(),
                           [](const std::unique_ptr<FilerTabState>& st) {
                               return !st->filer || st->filer->BackgroundStopped();
                           }),
            retiredDisplays.end());
}

void UltraFilerWindow::ApplyTabStripStyle() {
    // Every strip the window shows, and the Connection log window's when it
    // is open; a view built later (History, Favorites) applies the style as
    // it is built.
    for (UltraCanvasTabbedContainer* tabs :
         {tabbedContainer.get(), historyTabs.get(), favoritesTabs.get()})
        if (tabs) ApplyTabDesign(*tabs, settings.tabDesign);
    if (auto logWindow = connectionLogWindow.lock())
        logWindow->SetTabDesign(settings.tabDesign);
}

void UltraFilerWindow::AddNewTab(const std::string& path, bool activate) {
    // The new tab has to be visible, so opening one leaves the History /
    // Favorites views.
    if (activate) ShowBrowsingView();

    std::unique_ptr<FilerTabState> state =
            CreateFolderDisplayState(std::to_string(++tabCounter));
    FilerTabState* raw = state.get();
    tabStates.push_back(std::move(state));

    const int index = tabbedContainer->AddTab(TabTitleFor(path), raw->page);
    tabbedContainer->SetTabIcon(index, TabIconForPath(path));
    if (activate) {
        // Fires onTabChange, which points `filer` at the new tab.
        tabbedContainer->SetActiveTab(index);
    }
    raw->filer->SetPath(path);
}

std::unique_ptr<UltraFilerWindow::FilerTabState>
UltraFilerWindow::CreateFolderDisplayState(const std::string& suffix) {
    auto state = std::make_unique<FilerTabState>();

    state->page = MakeLayoutBox("ufl-tab-page-" + suffix);
    state->page->layout.SetFlexColumn()
                       .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    // The pages are children of the content host, which shows one at a time:
    // the visible page takes the whole host, the hidden ones are out of flow.
    state->page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    state->filer = CreateFilerWidget("ufl-filer-" + suffix, 0, 0, 0, 0);
    ShowInfoInStatusBar(*state->filer);
    // Settings > Display > Home folder: when curated (the Windows default),
    // the home folder's display shows its main folders and its files, not the
    // whole profile - like the tree's Home entry. Display > Hidden files
    // always reveals the full listing.
    if (settings.homeShowPredefinedOnly)
        state->filer->SetCuratedHomeFolder(UserHomeDir(), HomeCurationPaths());
    FilerStyle filerStyle = state->filer->GetStyle();
    filerStyle.fontSize = UiFontSize();
    filerStyle.smallFontSize = UiFontSize();
    filerStyle.folderIconScale = 0.7f;
    state->filer->SetStyle(filerStyle);
    state->filer->SetFollowTheme(true);   // the theme's colours over this shape, again on every change
    state->filer->SetViewType(FilerViewType::ThumbnailsMedium);
    // With the preview up, a delete of the previewed file moves the selection
    // (and with it the preview) on to the next entry instead of emptying it.
    state->filer->SetSelectNextAfterDelete(previewEnabled);
    // Handling > Drag & Drop: move or copy on a plain drop onto a folder,
    // and whether the drop asks before it is carried out.
    state->filer->SetDropOnFolderCopies(settings.dropOnFolderCopies);
    state->filer->SetDropConfirmation(settings.dropConfirmation);
    // Display > Copy dialog style: how that question is laid out.
    state->filer->SetTransferDialogStyle(settings.transferDialogStyle);
    // Handling > File operations: the standing answers to a copy, move or
    // delete's questions.
    ApplyFileOperationSettings(*state->filer);
    // Display > Files in use: mark files another program is holding.
    state->filer->SetShowLockState(settings.showLockState);
    // Display > Files: what this display starts with. Its own Display >
    // Hidden files entry - and the Home folder's "Show hidden files" button -
    // still switch this one display without touching the setting.
    state->filer->SetShowHiddenFiles(settings.showHiddenFiles);
    // Display > Ignored files: the names no display of this window lists.
    state->filer->SetIgnoredNamePatterns(settings.EffectiveIgnorePatterns(),
                                         settings.ignoreOnlyInHomeFolder
                                                 ? UserHomeDir() : std::string());
    state->filer->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    state->page->AddChild(state->filer);

    // The connection log: every step of every connection to a remote drive -
    // an FTP server's commands and replies, a cloud service's requests and
    // answers - and the failed ones with their codes. Opened from a round
    // button with the network symbol floating in this display's bottom-left
    // corner - in the display, not the window's status bar, because it is about the
    // drive the display is on, and it is there only while it is on one
    // (UpdateConnectionLogButton). The count of failures the log window has
    // not shown yet rides on its corner in red, so a failure that scrolled
    // past on the status line is not lost.
    // Out of the display's flow, in the corner of its file area - above the
    // info bar, not over it.
    auto logButton = std::make_shared<FileAreaCornerButton>(
            "ufl-connection-log-" + suffix, kConnectionLogButtonSize,
            kConnectionLogButtonInset, state->filer);
    StyleFloatingRoundButton(*logButton, "network.svg", kConnectionLogButtonSize,
                             Tr("Connection log"), [this]() { OpenConnectionLog(); });
    state->connectionLogButton = logButton;
    // Over the entries, not behind them.
    state->connectionLogButton->SetZIndex(OverlayZOrder::Overlays);
    state->connectionLogButton->SetVisible(false);
    state->page->AddChild(state->connectionLogButton);

    state->connectionLogBadge = CreateCountBadge(
            "ufl-connection-log-badge-" + suffix, 0, 0, 0, BadgeVariant::Danger);
    state->connectionLogBadge->AnchorTo(state->connectionLogButton,
                                        BadgeCorner::TopRight, -3, 3);
    state->connectionLogBadge->onClick = [this]() { OpenConnectionLog(); };
    state->connectionLogBadge->SetVisible(false);
    state->page->AddChild(state->connectionLogBadge);

    WireFilerCallbacks(state.get());
    for (const auto& extension : UltraCanvasAppExtensions<UltraFilerExtension>::All())
        extension->OnFilerCreated(*this, *state->filer);
    return state;
}

void UltraFilerWindow::WireFilerCallbacks(FilerTabState* tab) {
    // What lets this display show a remote drive at all.
    WireRemoteDriveHooks(tab->filer.get());
    tab->filer->onPathChanged = [this, tab](const std::string& path) {
        HandlePathChanged(tab, path);
    };
    // When the as-you-type filter matches nothing in the folder, the filer
    // centers this escalation: the same recursive search Enter runs.
    tab->filer->SetFilterEmptyAction(Tr("Scan sub folder"), [this, tab]() {
        if (!IsActiveTab(tab) || !tab->filer) return;
        // Copied: RunSearch clears the filer's filter, which would otherwise
        // empty the query out from under the search.
        const std::string query = tab->filer->GetNameFilter();
        RunSearch(query);
    });
    tab->filer->onSelectionChanged = [this, tab](const std::vector<FilerEntry>&) {
        if (!IsActiveTab(tab)) return;
        UpdateStatusBar();
        // Ctrl+click (a Ctrl marquee, Ctrl+A) gathers several files: the
        // detail pane keeps what it shows rather than folding away on the
        // second file and opening again when one is left. The next selection
        // made without Ctrl brings it back in step.
        if (SelectionChangedWithCtrl()) return;
        // A drag in the folder display - a selection rectangle being drawn -
        // changes the selection with every file it crosses: the preview
        // would open on one file, fold away on the second and open again,
        // moving the files under the pointer. It waits for the drag to end;
        // letting the rectangle go reports the selection once more.
        if (tab->filer && tab->filer->IsDragInProgress()) return;
        UpdatePreviewPane();
    };
    // A drive's folder being fetched, or fetched again: what it waits for is
    // said on the status bar, not over the files.
    tab->filer->onListingPendingChanged = [this, tab](const std::string&) {
        if (!IsActiveTab(tab)) return;
        UpdateStatusBar();
        // The listing a folder opened in the folder preview waited for.
        FinishPendingPreviewStep();
        FinishPendingShownFile();
    };
    tab->filer->onFolderRefreshed = [this, tab]() {
        // The folder listing changed (a file operation, a drop, a rename):
        // the item counts in the status bar describe it, and a previewed file
        // may have moved away.
        if (!IsActiveTab(tab)) return;
        // The widget can end its own name filter (creating an entry does, so
        // the fresh one is visible) — the search field follows it.
        if (searchInput && tab->searchQuery.empty() && tab->filer &&
            searchInput->GetText() != tab->filer->GetNameFilter()) {
            searchInput->SetText(tab->filer->GetNameFilter());
        }
        UpdateStatusBar();
        // A folder opened in the folder preview whose parent this display
        // has only now listed (a drive) is selected here, which is what
        // brings the pane up on it.
        FinishPendingPreviewStep();
        FinishPendingShownFile();
        UpdatePreviewPane();
    };
    tab->filer->onFileActivated = [this, tab](const FilerEntry& entry) {
        // A folder is entered by the widget and never arrives here - except a
        // macOS application bundle, which the widget activates instead of
        // entering (the Finder's rule). Skipping every directory made a
        // double-click on an application in the folder display do nothing.
        if (entry.isDirectory && !IsLaunchableBundle(entry)) return;
        // Opening a file (or launching an application) puts it at the top of
        // the matching History list, and counts as work done in its folder.
        RecordEntryInHistory(entry);
        RecordFolderInHistory(PathToUtf8(PathFromUtf8(entry.path).parent_path()));
        if (!IsActiveTab(tab)) return;
        // The bundle is launched, the way the Finder does and the preview
        // pane's folder peek already did; none of the file rules below - the
        // registered program, UltraViewer, the preview - apply to it.
        if (entry.isDirectory) {
            if (tab->filer) tab->filer->OpenEntryWithOS(entry);
            return;
        }
        // A file on a drive: none of the rules below apply, since each reads
        // the local disk - and the system's opener, handed a drive's path,
        // found nothing and did nothing. A picture, a drawing, a PDF or a
        // model is shown in the preview, as before; anything else is fetched
        // and opened with the program this system opens its type with.
        if (IsRemoteFilerPath(entry.path)) {
            if (!CanShowInDetailView(entry)) {
                OpenRemoteFile(entry);
            } else if (!previewEnabled) {
                SetPreviewEnabled(true);
            } else {
                UpdatePreviewPane();
            }
            return;
        }
#ifdef ULTRACANVAS_HAS_ULTRAWIN
        // Windows executables, installers and program shortcuts go to the
        // UltraWin emulation layer, not to the host's file associations
        // (.msi runs through msiexec inside the environment, and a .lnk
        // through Wine's "start", which keeps the arguments and working
        // directory the shortcut carries). A shortcut whose target is a
        // document is not a Windows program and opens with whatever this
        // system opens that document with; one whose target is not on this
        // machine still goes to Wine, which resolves it inside the prefix.
        // A shortcut to a folder never reaches here — the widget navigates
        // into it instead.
        const bool windowsShortcut =
            entry.isShortcut &&
            (entry.category == FilerFileCategory::Executable ||
             entry.linkTarget.empty());
        if (entry.extension == "exe" || entry.extension == "msi" ||
            windowsShortcut) {
            LaunchWindowsExecutable(entry);
            return;
        }
#endif
        // Settings > Handling > Opening files: with "the registered program"
        // chosen (the default on Windows, where a double-click means exactly
        // that), the program this system assigns to the file type wins over
        // the preview - for previewable files too. A file type nothing is
        // registered for falls through to the preview below, so the setting
        // never turns a double-click into nothing happening.
        //
        // Only for a file that is on the disk: an entry inside an archive is
        // a virtual path, which no other program can open - the preview reads
        // those through VirtualFS, and is the only thing that can show them.
        // Settings > Handling > Opening files: pictures, audio and video go to
        // UltraViewer first - ahead of the registered program and of the
        // preview. Falls through when UltraViewer is off, missing, or the
        // entry is not a media file on the disk - and for a drawing program's
        // own document (a .xar, a .cdr, a layered image) that has a
        // registered program, which is started just below.
        if (OpenInUltraViewer(entry)) return;
        if (settings.doubleClickOpensRegisteredApp) {
            std::error_code ec;
            if (fs::is_regular_file(UltraCanvas::PathFromUtf8(entry.path), ec) && !ec &&
                HasRegisteredApplication(entry.path)) {
                if (tab->filer) tab->filer->OpenEntryWithOS(entry);
                return;
            }
        }
        if (!CanShowInDetailView(entry)) {
            // Not previewable: run it / open it, Explorer-style. The widget
            // launches executables directly (scripts through its Run-or-Open
            // dialog) and everything else with the OS default application;
            // a program inside an archive is unpacked and run from there
            // (Extract and Run), and any other archive entry - a virtual
            // path no application can open - is ignored.
            if (tab->filer) tab->filer->OpenEntryWithOS(entry);
            return;
        }
        // A font is the one previewable kind whose whole point is the part a
        // pane cannot hold: the preview shows a two-letter specimen, and what
        // you double-clicked for is every glyph in the file. So it opens full
        // size in its own window - unless this system has a font viewer
        // registered, which wins the way it does in Explorer.
        if (IsFontFileExtension(entry.path) && !entry.path.empty()) {
            if (HasRegisteredApplication(entry.path)) {
                if (tab->filer) tab->filer->OpenEntryWithOS(entry);
            } else {
                OpenInMediaWindow(entry.path);
            }
            return;
        }
        // Double-click / Enter opens the file in the preview, un-hiding it
        // when needed.
        if (!previewEnabled) SetPreviewEnabled(true);
        else UpdatePreviewPane();
    };
    // Only the tab on screen drives the command bar; one that is behind a
    // History / Favorites view leaves it describing that view
    // (SyncCommandBarToVisibleDisplay decides).
    tab->filer->onSortChanged = [this, tab](FilerSortField, bool) {
        RememberFolderView(tab);
        if (IsActiveTab(tab)) SyncCommandBarToVisibleDisplay();
    };
    tab->filer->onViewTypeChanged = [this, tab](FilerViewType type) {
        if (!applyingFolderView)
            for (const auto& extension : UltraCanvasAppExtensions<UltraFilerExtension>::All())
                extension->OnViewChosen(*this, *tab->filer, type);
        RememberFolderView(tab);
        if (IsActiveTab(tab)) SyncCommandBarToVisibleDisplay();
    };
    // Work done in a folder - a file created, pasted, dropped in or out,
    // renamed, duplicated, deleted, packed or extracted - is what puts it in
    // the History view's Folders tab, and what the folder tree follows.
    // Merely looking at a folder does neither.
    tab->filer->onFolderModified = [this, tab](const std::string& folder) {
        HandleFolderModified(folder, tab->filer.get());
    };
    // What the display's folder watch saw change on disk is not work done
    // here - it stays out of the History - but the folder tree follows it:
    // a subfolder another program deleted, or one deleted here while a
    // program still held a file in it (Windows lists such a folder until
    // the program lets go, so the tree saw it still there when the delete
    // reported, and kept its row).
    tab->filer->onFolderChangedOnDisk = [this](const std::string& folder) {
        RefreshTreeFolder(folder);
    };
    tab->filer->onError = [this](const std::string& message) {
        if (statusLabel) statusLabel->SetText(TrF("Error: {0}", message));
    };
    tab->filer->chooseArchiveRunRoot = [](uint64_t bytesNeeded) {
        return ChooseArchiveRunRoot(bytesNeeded);
    };
    tab->filer->onOpenPath = [this](const FilerEntry& entry) {
        const std::string parent = PathToUtf8(PathFromUtf8(entry.path).parent_path());
        if (!parent.empty()) AddNewTab(parent, true);
    };
    // The context menu's Settings item opens the same settings window as the
    // navigation row's gear button.
    tab->filer->onSettings = [this]() { OpenSettingsDialog(); };
    // The menu's Refresh does what the tree's does: the folder right-clicked,
    // or the one shown, read again - asked of the server again on a drive -
    // with its rows in the tree and every display showing it. Search results
    // are listed again as they stand.
    tab->filer->onRefreshRequested = [this, display = tab->filer.get()](const std::string& folder) {
        if (display->IsShowingFileList()) { display->Refresh(); return; }
        RefreshFolderEverywhere(folder);
    };
    // The gear beside the hidden-items notice's "Show hidden files": the
    // settings that decided what this folder holds back - Display > Home
    // folder in the home folder (curation and hidden files), Display >
    // Ignored files everywhere else, where only those patterns announce.
    tab->filer->onHiddenNoticeSettings = [this, filer = tab->filer.get()]() {
        OpenSettingsDialog(IsUserHomeDir(filer->GetPath())
                ? UltraFilerSettingsDialog::Page::HomeFolder
                : UltraFilerSettingsDialog::Page::IgnoredFiles);
    };
    tab->filer->onPrint = [this](const std::vector<FilerEntry>& t) { HandlePrint(t); };
    tab->filer->onShare = [this](const std::vector<FilerEntry>& t) { HandleShare(t); };
    tab->filer->onAttributes = [this](const std::vector<FilerEntry>& t) { HandleAttributes(t); };
    tab->filer->onAccess = [this](const std::vector<FilerEntry>& t) { HandleAccess(t); };
    tab->filer->extrasMenuProvider = [this]() { return BuildExtrasMenuItems(); };
    tab->filer->openMenuProvider = [this](const std::vector<FilerEntry>& t) { return BuildOpenMenuItems(t); };
    WireDisplayFormatCallbacks(tab->filer.get());
    WireFolderIconProvider(tab->filer.get());
    WireFavoriteMarkProvider(tab->filer.get());
    WireTransferNotice(tab->filer.get());
}

void UltraFilerWindow::HandleTabSwitched(int index) {
    // The strip stays visible while the History / Favorites views replace the
    // folder display, so picking a tab means going back to browsing.
    ShowBrowsingView();
    if (index < 0 || index >= (int)tabStates.size()) return;
    FilerTabState* tab = tabStates[index].get();
    if (!tab->filer) return;
    // A tab is the left-hand pane of the split view: picking one makes that
    // pane the active display.
    activeSplitSide = SplitSide::Left;
    // A scan fills one tab's display; moving to another tab ends it, keeping
    // whatever it found on the tab it was searching.
    if (searchTab && searchTab != tab) {
        StopSubfolderSearch();
        searchStatus.clear();
        searchQueryText.clear();
    }
    filer = tab->filer;
    // The keyboard goes with the tab: Ctrl+V, Ctrl+A, Delete and the rest
    // reach a folder display only while it has the focus. Focus that sits in
    // another folder display (the right-hand split pane) moves too: the tab
    // is the active display now, and a paste must land there.
    FocusVisibleDisplay();
    SyncControlsToActiveDisplay();
    StyleSplitHeaders();
    RefreshPaneBreadcrumbs();
}

void UltraFilerWindow::SyncControlsToActiveDisplay() {
    FilerTabState* tab = ActiveTabState();
    if (!tab || !filer) return;

    const std::string path = filer->GetPath();
    if (!path.empty()) RebuildBreadcrumb(path);
    // The field shows whatever search state the tab is in: the recursive
    // query while its results are displayed, else the tab's live filter.
    if (searchInput) {
        searchInput->SetText(!tab->searchQuery.empty()
                                     ? (tab->searchInContents ? std::string()
                                                              : tab->searchQuery)
                                     : (tab->filer ? tab->filer->GetNameFilter()
                                                   : std::string()));
    }
    UpdateScanButton();
    UpdateNavButtons();
    if (!path.empty() && TreeFollowsActiveDisplay()) SyncTreeSelection(path);
    UpdateStatusBar();
    UpdateWindowTitle();

    // Mirror the sort / view settings of what is on screen into the command
    // bar.
    SyncCommandBarToVisibleDisplay();

    UpdatePreviewPane();
}

bool UltraFilerWindow::VisibleFixedOrder(std::string& label, bool& ascending) const {
    // The orders below are the information these lists carry, so the
    // displays keep them as handed over (SetFileListOrderPreserved) and
    // sorting does nothing there.
    if (historyShown) {
        label = Tr("Last used");
        ascending = false;              // most recently used first
        return true;
    }
    if (favoritesShown) {
        label = Tr("Order pinned");
        ascending = true;               // first pinned first
        return true;
    }
    if (computerShown) {
        label = Tr("Home first");
        ascending = true;
        return true;
    }
    return false;
}

void UltraFilerWindow::SyncCommandBarToVisibleDisplay() {
    UltraCanvasFilerWidget* shown = VisibleFiler();
    if (!shown || !sortDropdown || !viewDropdown) return;
    std::string fixedLabel;
    bool fixedAscending = true;
    const bool fixed = VisibleFixedOrder(fixedLabel, fixedAscending);

    syncingControls = true;
    // The fixed order is not a sort field, so it gets an entry of its own
    // behind the five fields, present only while such a view is up.
    constexpr int kSortFieldCount = 5;
    while (sortDropdown->GetItemCount() > kSortFieldCount)
        sortDropdown->RemoveItem(sortDropdown->GetItemCount() - 1);
    if (fixed) {
        sortDropdown->AddItem(fixedLabel);
        sortDropdown->SetSelectedIndex(kSortFieldCount, false);
    } else {
        switch (shown->GetSortField()) {
            case FilerSortField::Name:         sortDropdown->SetSelectedIndex(0, false); break;
            case FilerSortField::Size:         sortDropdown->SetSelectedIndex(1, false); break;
            case FilerSortField::Type:         sortDropdown->SetSelectedIndex(2, false); break;
            case FilerSortField::ModifiedDate: sortDropdown->SetSelectedIndex(3, false); break;
            case FilerSortField::CreatedDate:  sortDropdown->SetSelectedIndex(4, false); break;
        }
    }
    sortDropdown->SetDisabled(fixed);

    // These are an extension's (SetHostView): listed, behind the eight, on
    // the displays that have them.
    constexpr int kOwnViews = 8;
    std::vector<FilerViewType> offered;
    for (const FilerViewType type : {FilerViewType::GourceTree, FilerViewType::View3D})
        if (shown->GetHostView(type)) offered.push_back(type);
    if (offered != extensionViews) {
        while (viewDropdown->GetItemCount() > kOwnViews)
            viewDropdown->RemoveItem(viewDropdown->GetItemCount() - 1);
        for (const FilerViewType type : offered) {
            if (type == FilerViewType::View3D) viewDropdown->AddItem(Tr("3D"), "3D", IconPath("view-3d.svg"));
            else viewDropdown->AddItem(Tr("Force-directed tree"), "Force-directed tree", IconPath("view-force-tree.svg"));
        }
        extensionViews = std::move(offered);
    }
    switch (shown->GetViewType()) {
        case FilerViewType::Details:             viewDropdown->SetSelectedIndex(0, false); break;
        case FilerViewType::List:                viewDropdown->SetSelectedIndex(1, false); break;
        case FilerViewType::ThumbnailsSmall:     viewDropdown->SetSelectedIndex(2, false); break;
        case FilerViewType::ThumbnailsMedium:    viewDropdown->SetSelectedIndex(3, false); break;
        case FilerViewType::ThumbnailsBig:       viewDropdown->SetSelectedIndex(4, false); break;
        case FilerViewType::ThumbnailsMaximized: viewDropdown->SetSelectedIndex(5, false); break;
        case FilerViewType::BarSize:             viewDropdown->SetSelectedIndex(6, false); break;
        case FilerViewType::TreeMap:             viewDropdown->SetSelectedIndex(7, false); break;
        default:
            for (size_t i = 0; i < extensionViews.size(); ++i)
                if (extensionViews[i] == shown->GetViewType())
                    viewDropdown->SetSelectedIndex(kOwnViews + static_cast<int>(i), false);
            break;
    }
    syncingControls = false;
    sortDropdown->RequestRedraw();
    viewDropdown->RequestRedraw();

    if (!sortOrderButton) return;
    if (!fixed) {
        sortOrderButton->SetDisabled(false);
        UpdateSortOrderButton();
        return;
    }
    sortOrderButton->SetIcon(IconPath(fixedAscending ? "sort-up.svg" : "sort-down.svg"));
    sortOrderButton->SetTooltip(TrF("{0} - this list keeps its own order", fixedLabel));
    sortOrderButton->SetDisabled(true);
    sortOrderButton->RequestRedraw();
}

UltraFilerWindow::FilerTabState* UltraFilerWindow::ActiveTabState() const {
    if (splitViewShown && activeSplitSide == SplitSide::Right && secondPane)
        return secondPane.get();
    return TabStripActiveState();
}

UltraFilerWindow::FilerTabState* UltraFilerWindow::TabStripActiveState() const {
    if (!tabbedContainer) return nullptr;
    const int index = tabbedContainer->GetActiveTab();
    if (index < 0 || index >= (int)tabStates.size()) return nullptr;
    return tabStates[index].get();
}

std::vector<UltraFilerWindow::FilerTabState*> UltraFilerWindow::FolderDisplayStates() const {
    std::vector<FilerTabState*> out;
    out.reserve(tabStates.size() + 1);
    for (const auto& state : tabStates) out.push_back(state.get());
    if (secondPane) out.push_back(secondPane.get());
    return out;
}

bool UltraFilerWindow::IsActiveTab(const FilerTabState* tab) const {
    return tab && tab == ActiveTabState();
}

int UltraFilerWindow::TabIndexOf(const FilerTabState* tab) const {
    for (size_t i = 0; i < tabStates.size(); ++i)
        if (tabStates[i].get() == tab) return (int)i;
    return -1;
}

// ===== SPLIT LAYOUT (tree | tabbed filer | preview) =====

void UltraFilerWindow::BuildSplitLayout() {
    // Everything between the command bar and the status bar lives in this box:
    // the split below, and the History view that replaces it (only one of the
    // two is visible at a time).
    contentBox = MakeLayoutBox("ufl-content");
    contentBox->layout.SetFlexColumn()
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    contentBox->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto splitPane = std::make_shared<UltraFilerSplitPane>("ufl-split",
                                                           SplitOrientation::Horizontal);
    // A resized window changes the room beside the tree: keep the tree to it,
    // and the split view's two displays to equal halves of it.
    splitPane->onWidthChanged = [this](int) {
        if (treeRoomFitPosted) return;
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        treeRoomFitPosted = true;
        auto alive = probeAlive;
        app->PostToUIThread([this, alive]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            treeRoomFitPosted = false;
            FitTreeToRoom();
            BalanceSplitPanes();
        });
    };
    split = splitPane;
    split->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                     .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    treePane = split->AddPane(1.0);
    split->SetPaneMinSize(0, UltraFilerSettings::kMinTreeWidth);
    // The tree keeps an absolute width: fitted to its rows or the fixed
    // width of Display > Treeview (ApplyTreeWidth), then whatever the user
    // drags the splitter to until the next fit. Maximizing or resizing the
    // window changes only the folder display's share — the tree stays as
    // wide as it is.
    split->SetPaneFixedSize(0, treePaneWidth);
    treePane->layout.SetFlexColumn()
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    folderTree->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    treePane->AddChild(folderTree);

    filerPane = split->AddPane(1.0);
    split->SetPaneMinSize(1, kFilerMinWidth);
    filerPane->layout.SetFlexColumn()
                     .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    BuildSplitViewPanes();
    // The split view's header over the left-hand display: hidden until the
    // split view is on. It is added first so it sits on top of the display.
    filerPane->AddChild(leftPaneHeader);
    // The tab strip itself is the window's top bar; this pane shows the page
    // of whichever tab is active - or, while the tree's Computer entry is
    // open, the Computer page in its place. Both sit in a row, so the split
    // view can dock the folder tree to their left.
    leftPaneBody->AddChild(tabContentHost);
    BuildComputerPage();
    leftPaneBody->AddChild(computerPane);
    filerPane->AddChild(leftPaneBody);

    preview->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                       .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    folderPreview->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                             .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // The detail pane is added by UpdatePreviewPane once a previewable file
    // or a folder is selected; until then the folder display uses the whole
    // width.

    contentBox->AddChild(split);
    window->AddChild(contentBox);
}

// ===== THE PAGES OF THE HISTORY AND FAVORITES VIEWS =====

void UltraFilerWindow::WirePagePreview(UltraCanvasFilerWidget& page) {
    // With the preview up, a delete of the previewed file moves on to the
    // next entry, as in the folder display.
    page.SetSelectNextAfterDelete(previewEnabled);
    // The preview pane follows the page's selection by the folder display's
    // rules (see WireFilerCallbacks): not a file gathered with Ctrl, and not
    // while a selection rectangle is being drawn.
    page.onSelectionChanged = [this, self = &page](const std::vector<FilerEntry>&) {
        UpdateStatusBar();
        if (self != PreviewSourceFiler()) return;   // a page that is not on screen
        if (SelectionChangedWithCtrl() || self->IsDragInProgress()) return;
        UpdatePreviewPane();
    };
    page.onFolderRefreshed = [this, self = &page]() {
        UpdateStatusBar();
        // The previewed file may have gone, or changed.
        if (self == PreviewSourceFiler()) UpdatePreviewPane();
    };
}

std::shared_ptr<UltraCanvasSplitPane> UltraFilerWindow::MakePageSplit(
        const std::string& id, const std::shared_ptr<UltraCanvasTabbedContainer>& tabs) {
    auto pageSplit = std::make_shared<UltraCanvasSplitPane>(id, SplitOrientation::Horizontal);
    pageSplit->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto pages = pageSplit->AddPane(1.0);
    pageSplit->SetPaneMinSize(0, kFilerMinWidth);
    pages->layout.SetFlexColumn()
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pages->AddChild(tabs);
    return pageSplit;
}

// ===== HISTORY VIEW (Files | Folders | Apps) =====

void UltraFilerWindow::BuildHistoryView() {
    historyPane = MakeLayoutBox("ufl-history-pane");
    historyPane->layout.SetFlexColumn()
                       .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    historyPane->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    historyTabs = std::make_shared<UltraCanvasTabbedContainer>("ufl-history-tabs");
    historyTabs->fontSize = static_cast<int>(UiFontSize());
    historyTabs->SetTabHeight(30);
    historyTabs->SetTabMinWidth(90);
    historyTabs->SetCloseMode(TabCloseMode::NoClose);
    historyTabs->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ApplyTabDesign(*historyTabs, settings.tabDesign);   // Display > Tab style
    historyTabs->onTabChange = [this](int /*oldIndex*/, int /*newIndex*/) {
        UpdateStatusBar();
        SyncCommandBarToVisibleDisplay();   // each page has its own view
        FocusVisibleDisplay();   // the page left took the focus
        if (historyShown) UpdatePreviewPane();   // and its own selection
    };

    for (int i = 0; i < HistoryTabCount; ++i) {
        const std::string suffix = std::to_string(i);

        auto page = MakeLayoutBox("ufl-history-page-" + suffix);
        page->layout.SetFlexColumn()
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        auto histFiler = CreateFilerWidget("ufl-history-filer-" + suffix, 0, 0, 0, 0);
        ShowInfoInStatusBar(*histFiler);
        FilerStyle filerStyle = histFiler->GetStyle();
        filerStyle.fontSize = UiFontSize();
        filerStyle.smallFontSize = UiFontSize();
        filerStyle.folderIconScale = 0.7f;
        histFiler->SetStyle(filerStyle);
    histFiler->SetFollowTheme(true);   // the theme's colours over this shape, again on every change
        histFiler->SetViewType(FilerViewType::ThumbnailsSmall);
        // The lists are handed over most recently used first, and that order
        // is what a history is about - so it is kept instead of sorted.
        histFiler->SetFileListOrderPreserved(true);
        // A remembered path was opened deliberately, so it belongs in the list
        // even when it is a dotfile / a folder under one.
        histFiler->SetShowHiddenFiles(true);
        // The entries come from all over the filesystem, so the context menu
        // offers to open the folder an entry lives in.
        histFiler->SetOpenPathMenuItemVisible(true, Tr("Open path (in new tab)"));
        histFiler->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                             .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        WirePagePreview(*histFiler);
        histFiler->onFileActivated = [this](const FilerEntry& activated) {
            // A copy: recording it may show the page it came from anew.
            const FilerEntry entry = activated;
            RecordEntryInHistory(entry);
            RecordFolderInHistory(PathToUtf8(PathFromUtf8(entry.path).parent_path()));
            OpenHistoryEntry(entry.path, false);
        };
        // A folder tile is activated by the widget itself (it navigates into
        // the folder); hand that folder to the browsing view instead of
        // browsing it inside the History view.
        histFiler->onPathChanged = [this](const std::string& path) {
            OpenHistoryEntry(path, true);
        };
        histFiler->onOpenPath = [this](const FilerEntry& entry) {
            const std::string parent = PathToUtf8(PathFromUtf8(entry.path).parent_path());
            if (parent.empty()) return;
            SetHistoryVisible(false);
            AddNewTab(parent, true);
        };
        // Work done from this list - an entry cut away, deleted, renamed -
        // changed a real folder, which the folder tree has to follow.
        histFiler->onFolderModified = [this, self = histFiler.get()](const std::string& folder) {
            HandleFolderModified(folder, self);
        };
        histFiler->onError = [this](const std::string& message) {
            if (statusLabel) statusLabel->SetText(TrF("Error: {0}", message));
        };
        histFiler->onSettings = [this]() { OpenSettingsDialog(); };
        histFiler->onPrint = [this](const std::vector<FilerEntry>& t) { HandlePrint(t); };
        histFiler->onShare = [this](const std::vector<FilerEntry>& t) { HandleShare(t); };
        histFiler->onAttributes = [this](const std::vector<FilerEntry>& t) { HandleAttributes(t); };
        histFiler->onAccess = [this](const std::vector<FilerEntry>& t) { HandleAccess(t); };
        histFiler->extrasMenuProvider = [this]() { return BuildExtrasMenuItems(); };
        histFiler->openMenuProvider = [this](const std::vector<FilerEntry>& t) { return BuildOpenMenuItems(t); };
        WireDisplayFormatCallbacks(histFiler.get());
        WireFolderIconProvider(histFiler.get());
        WireFavoriteMarkProvider(histFiler.get());
        WireTransferNotice(histFiler.get());
        // Display > Type from the page's own context menu.
        histFiler->onViewTypeChanged = [this](FilerViewType) {
            SyncCommandBarToVisibleDisplay();
        };

        page->AddChild(histFiler);
        historyFilers[i] = histFiler;
        historyTabs->AddTab(HistoryTabTitle(i), page);
    }
    historyTabs->SetActiveTab(HistoryFiles);

    historySplit = MakePageSplit("ufl-history-split", historyTabs);
    historyPane->AddChild(historySplit);
    historyPane->SetVisible(false);   // the clock button turns it on
    contentBox->AddChild(historyPane);
}

void UltraFilerWindow::SetHistoryVisible(bool visible) {
    if (visible == historyShown || !historyPane || !split) return;
    // Only one of the History / Favorites views can replace the split.
    if (visible) SetFavoritesVisible(false);
    // The preview pane belongs to the view that is being left - and a video
    // in it went on playing behind the other one. It comes up again beside
    // what is shown next, for what is selected there.
    ClosePreviewPane();
    historyShown = visible;
    StyleToggleButton(historyButton, historyShown);

    if (visible) {
        RefreshHistoryTabs(true);
        split->SetVisible(false);
        historyPane->SetVisible(true);
    } else {
        historyPane->SetVisible(false);
        split->SetVisible(true);
    }
    SyncCommandBarToVisibleDisplay();
    UpdateStatusBar();
    UpdateWindowTitle();
    FocusVisibleDisplay();
    QueuePreviewUpdate();
}

void UltraFilerWindow::RefreshHistoryTabs(bool fromTop) {
    for (int i = 0; i < HistoryTabCount; ++i) ShowHistoryPage(i, fromTop);
    ReadHistory(HistoryReason::ListsNeeded);
}

void UltraFilerWindow::ShowHistoryPage(int index, bool fromTop) {
    UltraCanvasFilerWidget* page = historyFilers[index].get();
    if (!page) return;
    if (!historyReadOnce) {
        // Opened faster than the first reading, which hands the pages their
        // lists when it lands.
        page->ShowFileList({});
        page->SetFileListEmptyMessage(Tr("Loading"));
        return;
    }
    std::vector<FilerEntry> entries;
    for (const std::string& path : history.ShownPaths(kHistoryKinds[index])) {
        // Not read yet: it joins the page with the reading that has it.
        auto it = historyEntries.find(path);
        if (it != historyEntries.end()) entries.push_back(it->second);
    }
    ShowPageEntries(*page, historyEntriesShown[index], std::move(entries), fromTop);
}

void UltraFilerWindow::ShowPageEntries(UltraCanvasFilerWidget& page, std::vector<FilerEntry>& shown,
                                       std::vector<FilerEntry> entries, bool fromTop) {
    // A page opened on a folder tile shows that folder until it is handed its
    // list again.
    const bool current = page.IsShowingFileList() &&
            std::equal(entries.begin(), entries.end(), shown.begin(), shown.end(),
                       [](const FilerEntry& a, const FilerEntry& b) {
                return a.path == b.path && a.modifiedTime == b.modifiedTime &&
                       a.createdTime == b.createdTime && a.size == b.size &&
                       a.isDirectory == b.isDirectory && a.isReadOnly == b.isReadOnly &&
                       a.isHidden == b.isHidden && a.unavailable == b.unavailable;
            });
    if (current && !fromTop) return;
    shown = entries;
    page.UpdateFileList(std::move(entries), fromTop);
}

namespace {
    // What a worker thread read for the History view (ReadHistory).
    struct HistoryReading {
        std::shared_ptr<const std::vector<SystemRecentFile>> systemList;   // as the system gave it
        FilerSystemRecents system;                                         // ... sorted into the pages
        FilerHistoryCheck recorded[kFilerHistoryKindCount];                // which of its own are there
        FilerVolumesSeen seenOn;                                           // ... and on which volume
        std::unordered_map<std::string, FilerEntry> entries;               // what the pages show
        bool nothingNew = false;   // the system's list is the one read before
        bool failed = false;
    };

    bool SameRecentFiles(const std::vector<SystemRecentFile>& a,
                         const std::vector<SystemRecentFile>& b) {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                          [](const SystemRecentFile& x, const SystemRecentFile& y) {
            return x.lastUsed == y.lastUsed && x.path == y.path &&
                   x.isDirectory == y.isDirectory;
        });
    }
}

void UltraFilerWindow::ReadHistory(HistoryReason reason) {
    // One reading at a time; a request made during one is served when it
    // lands, so the newest state of the lists is what ends up shown.
    if (historyReadBusy) {
        historyReadPendingReason = historyReadPending
                ? std::max(historyReadPendingReason, reason) : reason;
        historyReadPending = true;
        return;
    }
    historyReadBusy = true;
    historyReadAt = std::chrono::steady_clock::now();

    auto alive = probeAlive;
    // Detached, not joined at shutdown: an entry on a share that is gone can
    // hold the system up for many seconds, and closing the window must not
    // wait for that. The thread works on its own copy of the lists and reaches
    // the window only through PostToUIThread, guarded by the alive flag.
    std::thread([this, alive, reason, seen = systemRecentsSeen, lists = history,
                 seenOn = historySeenOn]() mutable {
        auto reading = std::make_shared<HistoryReading>();
        try {
            // More than one list's worth is asked for: entries whose file is
            // gone fall out, and the applications share the count.
            reading->systemList = std::make_shared<const std::vector<SystemRecentFile>>(
                    UltraCanvasFileLoader::ListSystemRecentFiles(lists.Limit() * 3 + 100));
            reading->nothingNew = reason == HistoryReason::WindowActivated && seen &&
                                  SameRecentFiles(*seen, *reading->systemList);
            if (!reading->nothingNew) {
                FilerDiskProbe disk;
                reading->system = SortSystemRecents(*reading->systemList, lists.Limit(),
                                                    IsApplicationPath, disk);
                for (FilerHistoryKind kind : kHistoryKinds) {
                    const size_t k = static_cast<size_t>(kind);
                    reading->recorded[k] = CheckHistoryItems(lists.Items(kind), seenOn, disk);
                    reading->seenOn.merge(reading->recorded[k].seenOn);
                    lists.SetSystemItems(kind, reading->system.lists[k]);
                    lists.SetMissing(kind, reading->recorded[k].missing);
                    for (const std::string& path : lists.ShownPaths(kind)) {
                        FilerEntry entry;
                        if (UltraCanvasFilerWidget::StatEntryForPath(path, entry))
                            reading->entries.emplace(path, std::move(entry));
                    }
                }
            }
        } catch (const std::exception&) {
            // An exception leaving a std::thread ends the process; a reading
            // that failed leaves the lists as they were.
            reading->failed = true;
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive, reading]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            historyReadBusy = false;
            historyReadOnce = true;
            if (!reading->failed && !reading->nothingNew) {
                systemRecentsSeen = reading->systemList;
                for (FilerHistoryKind kind : kHistoryKinds) {
                    const size_t k = static_cast<size_t>(kind);
                    history.SetSystemItems(kind, std::move(reading->system.lists[k]));
                    // Left out while it is not there; forgotten only when it
                    // was deleted, not when the stick or the network drive it
                    // is on is away.
                    history.SetMissing(kind, reading->recorded[k].missing);
                    history.Forget(kind, reading->recorded[k].deleted);
                    // Recorded while the reading was under way: read then.
                    for (const std::string& path : history.ShownPaths(kind)) {
                        auto known = historyEntries.find(path);
                        if (known != historyEntries.end())
                            reading->entries.emplace(path, std::move(known->second));
                        auto volume = historySeenOn.find(path);
                        if (volume != historySeenOn.end())
                            reading->seenOn.emplace(path, volume->second);
                    }
                }
                historyEntries = std::move(reading->entries);
                historySeenOn = std::move(reading->seenOn);
            }
            for (int i = 0; i < HistoryTabCount; ++i) ShowHistoryPage(i);
            if (historyReadPending) {
                historyReadPending = false;
                ReadHistory(historyReadPendingReason);
            }
        });
    }).detach();
}

bool UltraFilerWindow::NoteHistoryEntry(const std::string& path) {
    FilerEntry entry;
    if (!UltraCanvasFilerWidget::StatEntryForPath(path, entry)) return false;
    historyEntries[path] = std::move(entry);
    historySeenOn[path] = VolumeIdOf(path);
    return true;
}

void UltraFilerWindow::RecordEntryInHistory(const FilerEntry& entry) {
    // An application bundle is a directory, but launching one is using an
    // application: it goes to the Apps list, not the Folders list.
    if (entry.isDirectory && !IsLaunchableBundle(entry)) {
        RecordFolderInHistory(entry.path);
        return;
    }
    if (!NoteHistoryEntry(entry.path)) return;
    history.Record(IsApplicationEntry(entry) ? FilerHistoryKind::App
                                             : FilerHistoryKind::File,
                   entry.path);
}

#ifdef ULTRACANVAS_HAS_ULTRAWIN
void UltraFilerWindow::LaunchWindowsExecutable(const FilerEntry& entry) {
    if (!UltraWin_IsInitialized()) UltraWin_Initialize();
    if (!UltraWin_GetCapabilities().wineTierAvailable) {
        if (statusLabel)
            statusLabel->SetText(
                Tr("Wine is not installed — install it (e.g. 'sudo apt install "
                "wine') to run Windows applications"));
        return;
    }

    // Already decided? A program inside an environment's prefix runs
    // there, and a remembered association covers everything a picker
    // answered before — both resolve inside UltraWin_RunApp.
    std::string decided = UltraWin_EnvironmentForPath(entry.path);
    if (decided.empty()) decided = UltraWin_GetAssociation(entry.path);
    if (!decided.empty()) {
        StartWindowsLaunch(entry, decided);
        return;
    }

    // First launch of an unknown program: ask once. The suggestion is a
    // sibling program's environment when one is associated (multi-exe
    // applications share), else a name derived from folder/file.
    std::vector<std::string> names;
    for (const auto& env : UltraWin_ListEnvironments())
        names.push_back(env.name);
    ShowRunWindowsDialog(
        entry.name, names, UltraWin_SuggestEnvironment(entry.path),
        [this, entry](const std::string& environment, bool remember) {
            if (remember) UltraWin_SetAssociation(entry.path, environment);
            StartWindowsLaunch(entry, environment);
        },
        window.get());
}

void UltraFilerWindow::StartWindowsLaunch(const FilerEntry& entry,
                                          const std::string& environment) {
    const bool firstLaunch = !UltraWin_EnvironmentExists(environment);
    // The pointer says a launch is under way for as long as this one can
    // plausibly still be starting — a first launch runs wineboot first, and
    // that is a minute in which nothing appears on screen. Unlike a plain
    // spawn this path does learn when the run started, and takes the busy
    // pointer down then.
    if (window)
        window->ShowBusyPointer(UltraCanvasWindowBase::kBusyPointerDelayMs,
                                firstLaunch ? 120000
                                            : UltraCanvasWindowBase::kBusyPointerHoldMs);
    const bool installing = entry.extension == "msi";
    if (statusLabel)
        statusLabel->SetText(
            firstLaunch ? (installing ? TrF("Installing {0} — first launch prepares its Windows environment, this can take a minute…", entry.name)
                                      : TrF("Launching {0} — first launch prepares its Windows environment, this can take a minute…", entry.name))
                        : (installing ? TrF("Installing {0}…", entry.name) : TrF("Launching {0}…", entry.name)));

    // Launch off the UI thread: a first launch runs wineboot. The thread
    // only touches the window through PostToUIThread, guarded by the same
    // alive flag the subfolder probe worker uses.
    auto alive = probeAlive;
    std::thread([this, alive, path = entry.path, name = entry.name,
                 environment]() {
        UltraWinRunOptions options;
        options.environment = environment;
        UltraWinHandle handle = UltraWinInvalidHandle;
        UltraWinResult result;
        try {
            result = UltraWin_RunApp(path, options, &handle);
        } catch (const std::exception& e) {
            // Off the UI thread: reported through the status line below
            // rather than by ending the process.
            result = UltraWinResult::Error(UltraWinResultCode::LaunchFailed, e.what());
        }

        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive, name, result]() {
            if (!alive->load()) return;
            if (window) window->HideBusyPointer();
            if (!statusLabel) return;
            statusLabel->SetText(result ? TrF("Launched {0}", name)
                                        : TrF("Could not launch {0}: {1}", name, result.message));
        });
    }).detach();
}
#endif

void UltraFilerWindow::RecordFolderInHistory(const std::string& folder) {
    // Archive interiors are not real directories, and could not be shown.
    std::error_code ec;
    if (folder.empty() || !fs::is_directory(UltraCanvas::PathFromUtf8(folder), ec) || ec) return;
    if (!NoteHistoryEntry(folder)) return;
    history.Record(FilerHistoryKind::Folder, folder);
    // The Folders tab is stale now if it is on screen.
    if (historyShown) ShowHistoryPage(HistoryFolders);
}

void UltraFilerWindow::OpenHistoryEntry(const std::string& path, bool isFolder) {
    if (path.empty()) return;
    ShowBrowsingView();
    // A folder is opened; a file (or application) is shown selected inside the
    // folder it lives in, which also hands it to the preview when it is media.
    const std::string target = isFolder ? path
                                        : PathToUtf8(PathFromUtf8(path).parent_path());
    if (target.empty()) return;
    NavigateTo(target);
    if (isFolder || !filer) return;
    // A folder on a drive may still be on its way: selected when it is in.
    if (IsRemoteFilerPath(path)) ShowFileSelected(path);
    else filer->SelectPath(path);
}

UltraCanvasFilerWidget* UltraFilerWindow::ActiveHistoryFiler() const {
    if (!historyTabs) return nullptr;
    const int index = historyTabs->GetActiveTab();
    if (index < 0 || index >= HistoryTabCount) return nullptr;
    return historyFilers[index].get();
}

// ===== FAVORITES VIEW (Files | Folders | Apps) =====

void UltraFilerWindow::BuildFavoritesView() {
    favoritesPane = MakeLayoutBox("ufl-favorites-pane");
    favoritesPane->layout.SetFlexColumn()
                         .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    favoritesPane->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                             .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    favoritesTabs = std::make_shared<UltraCanvasTabbedContainer>("ufl-favorites-tabs");
    favoritesTabs->fontSize = static_cast<int>(UiFontSize());
    favoritesTabs->SetTabHeight(30);
    favoritesTabs->SetTabMinWidth(90);
    favoritesTabs->SetCloseMode(TabCloseMode::NoClose);
    favoritesTabs->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                             .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ApplyTabDesign(*favoritesTabs, settings.tabDesign);   // Display > Tab style
    favoritesTabs->onTabChange = [this](int /*oldIndex*/, int /*newIndex*/) {
        UpdateStatusBar();
        SyncCommandBarToVisibleDisplay();   // each page has its own view
        FocusVisibleDisplay();   // the page left took the focus
        if (favoritesShown) UpdatePreviewPane();   // and its own selection
    };

    for (int i = 0; i < HistoryTabCount; ++i) {
        const std::string suffix = std::to_string(i);

        auto page = MakeLayoutBox("ufl-favorites-page-" + suffix);
        page->layout.SetFlexColumn()
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        auto favFiler = CreateFilerWidget("ufl-favorites-filer-" + suffix, 0, 0, 0, 0);
        ShowInfoInStatusBar(*favFiler);
        FilerStyle filerStyle = favFiler->GetStyle();
        filerStyle.fontSize = UiFontSize();
        filerStyle.smallFontSize = UiFontSize();
        filerStyle.folderIconScale = 0.7f;
        favFiler->SetStyle(filerStyle);
    favFiler->SetFollowTheme(true);   // the theme's colours over this shape, again on every change
        favFiler->SetViewType(FilerViewType::ThumbnailsSmall);
        // The lists are handed over in pin order — the order the user made.
        favFiler->SetFileListOrderPreserved(true);
        // A pinned path was chosen deliberately, so it belongs in the list
        // even when it is a dotfile / a folder under one.
        favFiler->SetShowHiddenFiles(true);
        // The entries come from all over the filesystem, so the context menu
        // offers to open the folder an entry lives in.
        favFiler->SetOpenPathMenuItemVisible(true, Tr("Open path (in new tab)"));
        favFiler->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        WirePagePreview(*favFiler);
        // Opening a favorite is a real use, so it enters the History too.
        favFiler->onFileActivated = [this](const FilerEntry& entry) {
            RecordEntryInHistory(entry);
            RecordFolderInHistory(PathToUtf8(PathFromUtf8(entry.path).parent_path()));
            OpenHistoryEntry(entry.path, false);
        };
        favFiler->onUnavailableUsed = [this](const FilerEntry& entry) { ShowPinIsAway(entry.path); };
        // A folder tile is activated by the widget itself (it navigates into
        // the folder); hand that folder to the browsing view instead of
        // browsing it inside the Favorites view.
        favFiler->onPathChanged = [this](const std::string& path) {
            OpenHistoryEntry(path, true);
        };
        favFiler->onOpenPath = [this](const FilerEntry& entry) {
            const std::string parent = PathToUtf8(PathFromUtf8(entry.path).parent_path());
            if (parent.empty()) return;
            ShowBrowsingView();
            AddNewTab(parent, true);
        };
        // Work done from this list - an entry cut away, deleted, renamed -
        // changed a real folder, which the folder tree has to follow.
        favFiler->onFolderModified = [this, self = favFiler.get()](const std::string& folder) {
            HandleFolderModified(folder, self);
        };
        WireTransferNotice(favFiler.get());
        favFiler->onError = [this](const std::string& message) {
            if (statusLabel) statusLabel->SetText(TrF("Error: {0}", message));
        };
        favFiler->onSettings = [this]() { OpenSettingsDialog(); };
        favFiler->onPrint = [this](const std::vector<FilerEntry>& t) { HandlePrint(t); };
        favFiler->onShare = [this](const std::vector<FilerEntry>& t) { HandleShare(t); };
        favFiler->onAttributes = [this](const std::vector<FilerEntry>& t) { HandleAttributes(t); };
        favFiler->onAccess = [this](const std::vector<FilerEntry>& t) { HandleAccess(t); };
        favFiler->extrasMenuProvider = [this]() { return BuildExtrasMenuItems(); };
        favFiler->openMenuProvider = [this](const std::vector<FilerEntry>& t) { return BuildOpenMenuItems(t); };
        WireDisplayFormatCallbacks(favFiler.get());
        WireFolderIconProvider(favFiler.get());
        favFiler->onViewTypeChanged = [this](FilerViewType) {
            SyncCommandBarToVisibleDisplay();
        };

        page->AddChild(favFiler);
        favoritesFilers[i] = favFiler;
        favoritesTabs->AddTab(HistoryTabTitle(i), page);
    }
    favoritesTabs->SetActiveTab(HistoryFiles);

    favoritesSplit = MakePageSplit("ufl-favorites-split", favoritesTabs);
    favoritesPane->AddChild(favoritesSplit);
    favoritesPane->SetVisible(false);   // the heart button turns it on
    contentBox->AddChild(favoritesPane);
}

void UltraFilerWindow::SetFavoritesVisible(bool visible) {
    if (visible == favoritesShown || !favoritesPane || !split) return;
    // Only one of the History / Favorites views can replace the split.
    if (visible) SetHistoryVisible(false);
    ClosePreviewPane();   // it belongs to the view being left, as in SetHistoryVisible
    favoritesShown = visible;
    StyleToggleButton(favoritesButton, favoritesShown);

    if (visible) {
        RefreshFavoritesTabs(true);
        split->SetVisible(false);
        favoritesPane->SetVisible(true);
    } else {
        favoritesPane->SetVisible(false);
        split->SetVisible(true);
    }
    SyncCommandBarToVisibleDisplay();
    UpdateStatusBar();
    UpdateWindowTitle();
    FocusVisibleDisplay();
    QueuePreviewUpdate();
}

void UltraFilerWindow::ShowBrowsingView() {
    SetHistoryVisible(false);
    SetFavoritesVisible(false);
    // Showing a folder also means leaving the Computer page.
    SetComputerPageVisible(false);
}

void UltraFilerWindow::RefreshFavoritesTabs(bool fromTop) {
    ShowFavoritesPages(fromTop);
    ReadPins();
}

void UltraFilerWindow::ShowFavoritesPages(bool fromTop) {
    for (int i = 0; i < HistoryTabCount; ++i) {
        UltraCanvasFilerWidget* page = favoritesFilers[i].get();
        if (!page) continue;
        const FilerFavoriteKind kind = kFavoritesPageKinds[i];
        std::vector<FilerEntry> entries;
        for (const FilerFavoriteItem& item : favorites.Items(kind)) {
            // Not read yet: it joins the page with the reading that has it.
            FilerEntry entry;
            if (PinEntry(item.path, kind == FilerFavoriteKind::Folder, entry))
                entries.push_back(std::move(entry));
        }
        const bool loading = !pinsReadOnce && entries.empty();
        ShowPageEntries(*page, favoritesEntriesShown[i], std::move(entries), fromTop);
        page->SetFileListEmptyMessage(loading ? Tr("Loading") : std::string());
    }
}

namespace {
    // Not on this computer's disk, and never to be asked for there: a drive of
    // the Remote Drives section, a computer on the network.
    bool IsPinOffDisk(const std::string& path) {
        return IsRemoteFilerPath(path) || IsNetworkServerPath(path);
    }
}

bool UltraFilerWindow::PinIsAway(const std::string& path) const {
    if (IsNetworkServerPath(path)) return false;   // asked when it is opened
    if (IsRemoteFilerPath(path)) {
        if (!remoteDrives) return true;
        const std::vector<RemoteDrive> drives = remoteDrives->Drives();
        return std::none_of(drives.begin(), drives.end(), [&path](const RemoteDrive& drive) {
            return IsPathInside(path, drive.rootPath);
        });
    }
    const auto known = knownPins.find(path);
    return known != knownPins.end() && known->second.entry.unavailable;
}

bool UltraFilerWindow::PinEntry(const std::string& path, bool isFolder, FilerEntry& entry) const {
    if (IsPinOffDisk(path)) {
        entry = UltraCanvasFilerWidget::UnavailableEntry(path, isFolder);
        if (IsRemoteFilerPath(path)) entry.name = RemoteFilerName(path);
        entry.unavailable = PinIsAway(path);
        return true;
    }
    const auto known = knownPins.find(path);
    if (known == knownPins.end()) return false;
    entry = known->second.entry;
    return true;
}

std::string UltraFilerWindow::PinIsAwayNote(const std::string& path) {
    std::string name = IsRemoteFilerPath(path) ? RemoteFilerName(path)
                                               : PathToUtf8(PathFromUtf8(path).filename());
    return TrF("\"{0}\" is not available at the moment.", name.empty() ? path : name);
}

void UltraFilerWindow::ShowPinIsAway(const std::string& path) {
    ReadPins();   // it may be back
    AlertOptions alert;
    alert.severity = AlertSeverity::Info;
    alert.parent = window.get();
    alert.title = Tr("Favorites");
    alert.message = PinIsAwayNote(path);
    alert.details = Tr("Its drive may not be connected, or it was moved or deleted. "
                       "It stays pinned until you unpin it.");
    UltraCanvasAlert::Show(alert);
}

void UltraFilerWindow::ReadPins() {
    // One reading at a time; a request made during one is served when it
    // lands, so the newest state of the pins is what ends up shown.
    if (pinReadBusy) {
        pinReadPending = true;
        return;
    }
    struct PinRead {
        bool isFolder = false;
        KnownPin pin;
        FilerPathState state = FilerPathState::Away;
    };
    std::unordered_map<std::string, PinRead> pins;
    for (FilerFavoriteKind kind : {FilerFavoriteKind::File, FilerFavoriteKind::Folder,
                                   FilerFavoriteKind::App, FilerFavoriteKind::Tree}) {
        for (const FilerFavoriteItem& item : favorites.Items(kind)) {
            if (IsPinOffDisk(item.path)) continue;
            PinRead& read = pins[item.path];
            read.isFolder = kind == FilerFavoriteKind::Folder || kind == FilerFavoriteKind::Tree;
            if (auto known = knownPins.find(item.path); known != knownPins.end())
                read.pin = known->second;
        }
    }
    pinReadBusy = true;
    auto alive = probeAlive;
    // Detached, not joined at shutdown, for the reason ReadHistory's is.
    std::thread([this, alive, pins = std::move(pins)]() mutable {
        bool failed = false;
        try {
            FilerDiskProbe disk;
            for (auto& [path, read] : pins) {
                FilerEntry& entry = read.pin.entry;
                read.state = LookUpPath(path, read.pin.seenOn, disk);
                if (read.state == FilerPathState::Present) {
                    FilerEntry there;
                    if (UltraCanvasFilerWidget::StatEntryForPath(path, there)) {
                        entry = std::move(there);
                        continue;
                    }
                    read.state = FilerPathState::Away;   // it went between the two questions
                }
                // Seen before in this run, it keeps its icon, size and date.
                if (entry.path.empty())
                    entry = UltraCanvasFilerWidget::UnavailableEntry(path, read.isFolder);
                entry.unavailable = true;
            }
        } catch (const std::exception&) {
            // An exception leaving a std::thread ends the process; a reading
            // that failed leaves the pins as they were.
            failed = true;
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive, failed, pins = std::move(pins)]() mutable {
            if (!alive->load()) return;   // window destroyed meanwhile
            pinReadBusy = false;
            pinsReadOnce = true;
            if (!failed) {
                std::vector<std::string> deleted;
                knownPins.clear();
                for (auto& [path, read] : pins) {
                    if (read.state == FilerPathState::Deleted) deleted.push_back(path);
                    else knownPins[path] = std::move(read.pin);
                }
                if (favorites.Forget(deleted) > 0) RepaintFavoriteMarks();
            }
            ShowPinnedTreeNodes();
            ShowFavoritesPages();
            if (favoritesShown) UpdateStatusBar();
            if (pinReadPending) {
                pinReadPending = false;
                ReadPins();
            }
        });
    }).detach();
}

UltraCanvasFilerWidget* UltraFilerWindow::ActiveFavoritesFiler() const {
    if (!favoritesTabs) return nullptr;
    const int index = favoritesTabs->GetActiveTab();
    if (index < 0 || index >= HistoryTabCount) return nullptr;
    return favoritesFilers[index].get();
}

// ===== COMPUTER PAGE (the tree's "Computer" entry) =====

void UltraFilerWindow::BuildComputerPage() {
    // The page's own scroll region: the folder tiles keep a fixed height and
    // the drive cards wrap into as many rows as they need, so on a machine
    // with a dozen mounts the page scrolls rather than clipping the cards.
    computerPane = std::make_shared<UltraCanvasContainer>("ufl-computer-page");
    computerPane->layout.SetFlexColumn().SetFlexGap(6)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    computerPane->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    computerPane->SetPadding(10, 12, 10, 12);
    computerPane->SetBackgroundColor(Look().panel);
    {
        // A container clips by default: without the vertical bar the cards
        // past the window's foot - the RAM discs, a remote drive's lines -
        // were cut off with no way to reach them.
        ContainerStyle cs = computerPane->GetContainerStyle();
        cs.autoShowScrollbars = true;
        cs.autoShowHorizontalScrollbar = false;
        computerPane->SetContainerStyle(cs);
    }

    auto makeHeading = [](const std::string& id, const std::string& text) {
        auto heading = CreateLabel(id, 0, 0, 200, 22, text);
        heading->SetFontSize(UiFontSize() + 2);
        heading->SetFontWeight(FontWeight::Bold);
        heading->SetTextColor(Look().ink);
        heading->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return heading;
    };
    computerFoldersHeading = makeHeading("ufl-computer-folders-heading", Tr("Folders"));
    computerPane->AddChild(computerFoldersHeading);

    // Home and the cloud folders as folder tiles - the file display's own,
    // so they carry the folder icons, open on a double-click and offer the
    // context menu every other folder tile has.
    computerFolders = CreateFilerWidget("ufl-computer-folders", 0, 0, 0,
                                        kComputerFoldersHeight);
    ShowInfoInStatusBar(*computerFolders);
    FilerStyle filerStyle = computerFolders->GetStyle();
    filerStyle.fontSize = UiFontSize();
    filerStyle.smallFontSize = UiFontSize();
    filerStyle.folderIconScale = 0.7f;
    computerFolders->SetStyle(filerStyle);
    computerFolders->SetFollowTheme(true);   // the theme's colours over this shape, again on every change
    computerFolders->SetViewType(FilerViewType::ThumbnailsMedium);
    // Home first, then the cloud folders in the tree's order.
    computerFolders->SetFileListOrderPreserved(true);
    // A home folder or a cloud folder is listed on purpose, dotted or not.
    computerFolders->SetShowHiddenFiles(true);
    computerFolders->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                               .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    computerFolders->onSelectionChanged = [this](const std::vector<FilerEntry>&) {
        UpdateStatusBar();
    };
    computerFolders->onFolderRefreshed = [this]() { UpdateStatusBar(); };
    computerFolders->onViewTypeChanged = [this](FilerViewType) {
        SyncCommandBarToVisibleDisplay();
    };
    computerFolders->onFileActivated = [this](const FilerEntry& entry) {
        RecordEntryInHistory(entry);
        RecordFolderInHistory(PathToUtf8(PathFromUtf8(entry.path).parent_path()));
        OpenHistoryEntry(entry.path, false);
    };
    // A folder tile is activated by the widget itself (it navigates into the
    // folder); hand that folder to the active tab instead of browsing it
    // inside the page.
    computerFolders->onPathChanged = [this](const std::string& path) {
        OpenHistoryEntry(path, true);
    };
    WireTransferNotice(computerFolders.get());
    computerFolders->onError = [this](const std::string& message) {
        if (statusLabel) statusLabel->SetText(TrF("Error: {0}", message));
    };
    computerFolders->onSettings = [this]() { OpenSettingsDialog(); };
    computerFolders->onPrint = [this](const std::vector<FilerEntry>& t) { HandlePrint(t); };
    computerFolders->onShare = [this](const std::vector<FilerEntry>& t) { HandleShare(t); };
    computerFolders->onAttributes = [this](const std::vector<FilerEntry>& t) { HandleAttributes(t); };
    computerFolders->onAccess = [this](const std::vector<FilerEntry>& t) { HandleAccess(t); };
    computerFolders->extrasMenuProvider = [this]() { return BuildExtrasMenuItems(); };
    computerFolders->openMenuProvider = [this](const std::vector<FilerEntry>& t) { return BuildOpenMenuItems(t); };
    WireDisplayFormatCallbacks(computerFolders.get());
    // The tiles carry the tree's icons for these folders - the house for
    // Home, the cloud for a cloud folder - and otherwise whatever the folder
    // has of its own (a user-set icon, a well-known folder's).
    // ... and the home folder is labelled the way the tree row and the folder
    // tab label it, instead of by the account the folder is named after.
    computerFolders->displayNameProvider = [](const FilerEntry& entry) -> std::string {
        return IsUserHomeDir(entry.path) ? HomeFolderName() : std::string();
    };
    computerFolders->folderIconProvider = [this](const FilerEntry& entry) -> std::string {
        if (!entry.isDirectory) return {};
        if (IsUserHomeDir(entry.path)) return IconPath("home-user.svg");
        const std::string key = FolderIdentityKey(entry.path);
        if (TreeNode* cloud = folderTree ? folderTree->FindNode(kCloudNodeId) : nullptr) {
            for (const auto& child : cloud->children)
                if (child && FolderIdentityKey(child->data.nodeId) == key)
                    return IconPath("cloud.svg");
        }
        return FolderIconPath(entry.path);
    };
    // OneDrive's and Dropbox's cloud in the theme's ink, not black.
    computerFolders->folderIconIsLineArt = [](const std::string& icon) { return IsLineArtIcon(icon); };
    computerPane->AddChild(computerFolders);

    // The card rows, wrapping into as many lines as they need;
    // RebuildComputerDriveCards fills them. None scrolls by itself - the
    // page does. The overview puts every card in the drives' row: the drives
    // (and the phones and cameras), then the RAM discs, then the remote
    // drives. Opened from the tree's Remote Drives or RAM Discs section, the
    // page shows that section's cards alone, under a heading of its own - the
    // name the tree gives the section.
    auto makeCardRow = [](const std::string& id) {
        auto row = MakeLayoutBox(id);
        row->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap)
                   .SetFlexGap(12)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Start);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                       .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return row;
    };
    computerDrivesHeading = makeHeading("ufl-computer-drives-heading", Tr("Drives"));
    computerPane->AddChild(computerDrivesHeading);
    computerDriveRow = makeCardRow("ufl-computer-drives");
    computerPane->AddChild(computerDriveRow);

    computerRemoteHeading = makeHeading("ufl-computer-remote-heading", Tr("Remote Drives"));
    computerRemoteHeading->SetVisible(false);
    computerPane->AddChild(computerRemoteHeading);
    computerRemoteRow = makeCardRow("ufl-computer-remote");
    computerRemoteRow->SetVisible(false);
    computerPane->AddChild(computerRemoteRow);

    computerRamHeading = makeHeading("ufl-computer-ram-heading", Tr("RAM Discs"));
    computerRamHeading->SetVisible(false);
    computerPane->AddChild(computerRamHeading);
    computerRamRow = makeCardRow("ufl-computer-ram");
    computerRamRow->SetVisible(false);
    computerPane->AddChild(computerRamRow);

    computerPane->SetVisible(false);   // the tree's Computer entry turns it on
}

void UltraFilerWindow::SetComputerPageVisible(bool visible) {
    if (visible == computerShown || !computerPane || !tabContentHost) return;
    if (visible) {
        // The page lives inside the split, so the History / Favorites views
        // - which replace the whole split - go first. Not ShowBrowsingView():
        // that hides this page.
        SetHistoryVisible(false);
        SetFavoritesVisible(false);
    }
    computerShown = visible;
    if (visible) {
        // The page lives in the left-hand pane of the split view, and is what
        // the toolbars describe while it is up - so that pane is the active
        // one from here on.
        ActivateSplitSide(SplitSide::Left);
        // A step of Back / Forward, like a folder: Back from the page
        // returns to the folder it was opened from, and Back to it from a
        // folder opened on it shows it again.
        RecordHistoryStep(ActiveTabState(), kComputerHistoryEntry);
        RefreshComputerPage();
        tabContentHost->SetVisible(false);
        computerPane->SetVisible(true);
        ShowComputerBreadcrumb();
        // The tree shows where the page came from, whichever way it was
        // opened (the Up button, the breadcrumb).
        if (TreeNode* node = folderTree ? folderTree->FindNode(kComputerNodeId) : nullptr) {
            syncingTree = true;
            folderTree->SelectNode(node);
            syncingTree = false;
        }
    } else {
        // The next way in - the breadcrumb, the Up button - shows it all.
        computerSection = ComputerSection::All;
        computerPane->SetVisible(false);
        tabContentHost->SetVisible(true);
        // Back to the active tab's folder: the strip, the tree and the
        // status line describe it again.
        const std::string path = filer ? filer->GetPath() : std::string();
        if (!path.empty()) {
            RebuildBreadcrumb(path);
            if (TreeFollowsActiveDisplay()) SyncTreeSelection(path);
        }
    }
    RefreshPaneBreadcrumbs();
    SyncCommandBarToVisibleDisplay();
    UpdateNavButtons();
    UpdateStatusBar();
    UpdateWindowTitle();
    UpdatePreviewPane();
    FocusVisibleDisplay();
}

void UltraFilerWindow::ShowComputerSection(ComputerSection section) {
    computerSection = section;
    if (computerShown) RefreshComputerPage();
    else SetComputerPageVisible(true);   // selects the tree's Computer row
    // The tree keeps the row that was picked: a section header, not Computer.
    const char* nodeId = section == ComputerSection::Cloud  ? kCloudNodeId
                       : section == ComputerSection::Remote ? kRemoteNodeId
                       : section == ComputerSection::Ram    ? kRamNodeId
                                                            : kComputerNodeId;
    if (TreeNode* node = folderTree ? folderTree->FindNode(nodeId) : nullptr) {
        syncingTree = true;
        folderTree->SelectNode(node);
        syncingTree = false;
    }
}

void UltraFilerWindow::RefreshComputerPage() {
    RefreshComputerFolders();
    // The volumes as last listed (the start-up fill, then every drive pass):
    // the cards follow the tree's rows, and the page shows without a listing.
    RebuildComputerDriveCards(knownVolumes);
    QueueVolumeSpaceQuery();
}

void UltraFilerWindow::RefreshComputerFolders() {
    if (computerFolders) computerFolders->ShowFileList(ComputerPageFolderPaths());
}

std::vector<std::string> UltraFilerWindow::ComputerPageFolderPaths() const {
    std::vector<std::string> paths;
    const std::string home = UserHomeDir();
    std::error_code ec;
    // Home is a place on this computer, not cloud storage.
    if (computerSection != ComputerSection::Cloud &&
        !home.empty() && fs::is_directory(UltraCanvas::PathFromUtf8(home), ec) && !ec)
        paths.push_back(home);
    // The cloud folders are the ones the tree's Cloud Storage section holds:
    // found once, off the UI thread, by QueueCloudStorageDiscovery.
    if (TreeNode* cloud = folderTree ? folderTree->FindNode(kCloudNodeId) : nullptr) {
        for (const auto& child : cloud->children)
            if (child) paths.push_back(child->data.nodeId);
    }
    return paths;
}


namespace {
// The ring on a drive's card in the Computer page. The pie chart answers a
// press only on a slice (onSliceClick), and the drive's card wants every
// press on it: a click on the "used" part of the ring was reported to do
// nothing on Windows while the "free" part opened the drive. Any left press
// on the chart is the drive's now; hovering still shows the slices' sizes.
class DriveRingChart : public UltraCanvasPieChartElement {
public:
    using UltraCanvasPieChartElement::UltraCanvasPieChartElement;
    std::function<void()> onPress;
    bool OnEvent(const UCEvent& event) override {
        if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Left &&
            IsVisible() && !IsDisabled() && onPress) {
            onPress();
            return true;
        }
        // A right press is the card's: it goes up to DriveCardBox, which
        // opens the drive's context menu, instead of to the chart.
        if ((event.type == UCEventType::MouseDown || event.type == UCEventType::MouseUp) &&
            event.button == UCMouseButton::Right)
            return false;
        return UltraCanvasPieChartElement::OnEvent(event);
    }
};

// A drive's card on the Computer page: a right press anywhere on it - the
// ring, the symbol, the name's button, the lines under it - reaches it (none
// of those keeps a right press it has no menu for) and opens the drive's
// context menu.
class DriveCardBox : public UltraCanvasContainer {
public:
    using UltraCanvasContainer::UltraCanvasContainer;
    std::function<void(const UCEvent&)> onContextMenu;
    bool OnEvent(const UCEvent& event) override {
        if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Right &&
            IsVisible() && !IsDisabled() && onContextMenu) {
            onContextMenu(event);
            return true;
        }
        return UltraCanvasContainer::OnEvent(event);
    }
};
} // namespace

void UltraFilerWindow::RebuildComputerDriveCards(const std::vector<MountedVolume>& volumes) {
    if (!computerDriveRow) return;
    computerDriveRow->ClearChildren();
    if (computerRemoteRow) computerRemoteRow->ClearChildren();
    if (computerRamRow) computerRamRow->ClearChildren();
    computerDriveCards.clear();

    // One card per volume, then one per connected phone or camera - the same
    // card, so a phone shows its used and free space like a drive does (the
    // sizes come in from QueueVolumeSpaceQuery, which asks the device). The
    // configured remote drives and the RAM discs get the same card in a
    // section of their own.
    struct CardSource {
        std::string path, label, icon;
        std::string under;   // the line at the foot of the card
        ComputerSection section = ComputerSection::All;   // the tree section it belongs to
        bool noOwnSize = false;   // a RAM disc that is a folder on the system drive
        // The picture shown instead of the ring when no size is known.
        std::string symbol;
        bool neverSized = false;  // an FTP server or a cloud account
        // What its context menu offers (ShowComputerCardMenu).
        ComputerCardKind kind = ComputerCardKind::Volume;
    };
    std::vector<CardSource> sources;
    // A RAM disc that is also a mounted volume (ImDisk's drive letter,
    // macOS) is a RAM disc on this page, as in the tree - not a drive.
    std::set<std::string> ramPaths;
    for (const auto& disc : knownRamDiscs) ramPaths.insert(disc.mountPath);
    for (const MountedVolume& volume : volumes) {
        if (ramPaths.count(volume.path)) continue;
        sources.push_back({volume.path, DriveNodeLabel(volume), "drive.png", volume.path,
                           ComputerSection::All, false, "drive.png", false,
                           ComputerCardKind::Volume});
    }
    if (remoteDrives) {
        for (const RemoteDrive& d : remoteDrives->Drives()) {
            if (!d.isDevice) continue;
            // What it is and who made it, where a volume says where it is
            // mounted: a phone has no path worth reading.
            std::string under = DeviceKindWord(d.deviceKind);
            if (!d.serverUrl.empty()) under += " - " + d.serverUrl;   // the manufacturer
            sources.push_back({d.rootPath, d.displayName, DeviceIconFile(d.deviceKind), under,
                               ComputerSection::All, false, DeviceIconFile(d.deviceKind), false,
                               ComputerCardKind::Device});
        }
    }
    // The RAM discs, then the FTP servers and cloud accounts: in the
    // overview they join the drives' row (after the drives), each section of
    // the tree shows its own alone.
    for (const auto& disc : knownRamDiscs) {
        // The Windows fallback without ImDisk is a folder on the disk:
        // said under the name, as the tree says it after it.
        std::string under = disc.mountPath;
        if (!disc.trueRam) under += " - " + Tr("on disk");
        sources.push_back({disc.mountPath, disc.name, "drive.png", under,
                           ComputerSection::Ram, !disc.trueRam, "ram-chip.svg", false,
                           ComputerCardKind::RamDisc});
    }
    if (remoteDrives) {
        // The server under the name, or for an account signed into through
        // the browser, the provider.
        for (const RemoteDrive& d : remoteDrives->Drives()) {
            if (d.isDevice) continue;
            // An FTP / SFTP server by its server, the rest by the cloud.
            const char* symbol = d.providerId == "ftp" ? "ftp.svg" : "cloud.svg";
            sources.push_back({d.rootPath, d.displayName, "cloud.svg",
                               d.serverUrl.empty() ? d.providerId : d.serverUrl,
                               ComputerSection::Remote, false, symbol, true,
                               ComputerCardKind::Remote});
        }
    }

    // Opened from a section of the tree, the page shows that section alone
    // (ShowComputerSection): only its cards are made, so the status line
    // counts what is shown. The Cloud Storage section has folders, no cards.
    const bool all = computerSection == ComputerSection::All;
    if (!all) {
        const ComputerSection only = computerSection;
        sources.erase(std::remove_if(sources.begin(), sources.end(),
                                     [only](const CardSource& c) { return c.section != only; }),
                      sources.end());
    }
    // The overview puts every card in the drives' row; a section view puts
    // its cards under its own heading.
    auto rowFor = [&](const CardSource& c) -> UltraCanvasContainer* {
        if (all || c.section == ComputerSection::All) return computerDriveRow.get();
        if (c.section == ComputerSection::Remote && computerRemoteRow) return computerRemoteRow.get();
        if (c.section == ComputerSection::Ram && computerRamRow) return computerRamRow.get();
        return computerDriveRow.get();
    };

    bool anyRemote = false, anyRam = false;
    for (const CardSource& source : sources) {
        if (rowFor(source) == computerRemoteRow.get()) anyRemote = true;
        if (rowFor(source) == computerRamRow.get()) anyRam = true;
    }
    const bool foldersShown = all || computerSection == ComputerSection::Cloud;
    if (computerFoldersHeading) {
        computerFoldersHeading->SetText(all ? Tr("Folders") : Tr("Cloud Storage"));
        computerFoldersHeading->SetVisible(foldersShown);
    }
    if (computerFolders) computerFolders->SetVisible(foldersShown);
    if (computerDrivesHeading) computerDrivesHeading->SetVisible(all);
    computerDriveRow->SetVisible(all);
    if (computerRemoteHeading) computerRemoteHeading->SetVisible(anyRemote);
    if (computerRemoteRow) computerRemoteRow->SetVisible(anyRemote);
    if (computerRamHeading) computerRamHeading->SetVisible(anyRam);
    if (computerRamRow) computerRamRow->SetVisible(anyRam);

    int index = 0;
    for (const CardSource& source : sources) {
        const std::string id = "ufl-computer-drive-" + std::to_string(index++);
        const std::string path = source.path;
        const std::string label = source.label;

        // MakeLayoutBox's container, as the card's own class.
        auto card = std::make_shared<DriveCardBox>(id, -1, -1, kComputerCardWidth,
                                                   kComputerCardHeight);
        {
            ContainerStyle st;
            st.autoShowScrollbars           = false;
            st.forceShowVerticalScrollbar   = false;
            st.forceShowHorizontalScrollbar = false;
            card->SetContainerStyle(st);
        }
        const ComputerCardKind kind = source.kind;
        card->onContextMenu = [this, kind, path](const UCEvent& event) {
            ShowComputerCardMenu(kind, path, event);
        };
        card->layout.SetFlexColumn().SetFlexGap(2)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        card->layoutItem.SetFlexGrow(0).SetFlexShrink(0);

        // The pie: used against free, as a ring with the percentage in its
        // hole. No slice labels - the lines under it say the numbers - and
        // the pie draws neither grid, axes nor a plot box of its own.
        auto pie = std::make_shared<DriveRingChart>(
                id + "-pie", 0, 0, kComputerPieSize, kComputerPieSize);
        pie->SetDonutMode(true);
        pie->SetInnerRadius(0.52f);
        pie->SetLabelPosition(LabelPosition::NoLabels);
        pie->SetBorderColor(Look().panel);
        pie->SetBorderWidth(2.0f);
        pie->SetCenterFont("Arial", 15.0f, FontWeight::Bold);
        pie->SetCenterTextColor(Look().ink);
        pie->SetTooltipsEnabled(true);
        pie->SetValueFormatter([](double v) {
            return VolumeBytesText(static_cast<uint64_t>(v < 0.0 ? 0.0 : v));
        });
        pie->SetEnableSelection(false);
        pie->SetEnableZoom(false);
        pie->SetEnablePan(false);
        pie->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        // A click anywhere on the chart opens the drive, like the button
        // under it - the ring, its hole and the corners around it alike.
        pie->onPress = [this, path]() { NavigateTo(path); };
        card->AddChild(pie);

        // In the ring's place when no size is known (ApplyVolumeSpaceToCard
        // swaps the two): what the drive is, drawn in the theme's muted ink
        // so the black line icons read on a dark page too. Hidden is
        // display: none, so the card keeps one picture's height.
        // The RAM chip and the network / cloud symbols are line drawings that
        // fill their box: at the ring's size they outweighed the rings
        // beside them, so they are drawn at half of it, centred in the
        // ring's place (the margins keep the card's lines level with its
        // neighbours').
        const bool smallSymbol = source.symbol == "ram-chip.svg" || source.symbol == "ftp.svg" ||
                                 source.symbol == "cloud.svg";
        const int symbolSize = smallSymbol ? kComputerPieSize / 2 : kComputerPieSize;
        auto symbol = CreateImageFromFile(id + "-symbol", 0, 0, symbolSize, symbolSize,
                                          IconPath(source.symbol));
        if (smallSymbol) {
            const float m = static_cast<float>(kComputerPieSize - symbolSize) / 2.0f;
            symbol->SetMargin(m, 0.0f);
        }
        symbol->SetFitMode(ImageFitMode::Contain);
        symbol->SetMaskColor(Look().inkMuted);
        symbol->SetClickable(true);
        symbol->onClick = [this, path]() { NavigateTo(path); };
        symbol->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        symbol->SetVisible(false);
        card->AddChild(symbol);

        // The drive's name is the button that opens it.
        card->AddChild(MakeToolButton(id + "-open", label, source.icon, 0,
                                      [this, path]() { NavigateTo(path); }));

        auto usage = CreateLabel(id + "-usage", 0, 0, kComputerCardWidth, 18, "");
        usage->SetFontSize(UiFontSize());
        usage->SetAlignment(TextAlignment::Center);
        usage->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        card->AddChild(usage);

        auto space = CreateLabel(id + "-space", 0, 0, kComputerCardWidth, 18, "");
        space->SetFontSize(UiFontSize());
        space->SetAlignment(TextAlignment::Center);
        space->SetTextColor(Look().inkMuted);
        space->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        card->AddChild(space);

        // Where it is mounted: "/" under "File System", the /media path under
        // a stick's volume name, the root under a drive letter - and for a
        // phone, what it is and who made it.
        auto mount = CreateLabel(id + "-mount", 0, 0, kComputerCardWidth, 18, source.under);
        mount->SetFontSize(UiFontSize());
        mount->SetAlignment(TextAlignment::Center);
        mount->SetTextColor(Look().inkFaint);
        mount->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        card->AddChild(mount);

        rowFor(source)->AddChild(card);
        computerDriveCards.push_back({path, pie, usage, space, source.noOwnSize,
                                      source.neverSized, symbol});

        // What is already known about the volume goes up at once; the fresh
        // reading replaces it when the worker answers. A volume never seen
        // before shows a neutral ring until then.
        auto known = volumeSpaces.find(path);
        VolumeSpace unknown;
        unknown.path = path;
        ApplyVolumeSpaceToCard(known != volumeSpaces.end() ? known->second : unknown);
    }

    computerDriveRow->RequestRedraw();
    if (computerPane) computerPane->InvalidateLayout();
}

void UltraFilerWindow::ShowComputerCardMenu(ComputerCardKind kind, const std::string& path,
                                            const UCEvent& event) {
    if (!window || path.empty()) return;
    // A volume of this computer - a drive letter, a mount point, a RAM disc -
    // is a folder the system's own programs can open; a phone's or a remote
    // drive's path only means something to UltraFiler.
    const bool local = kind == ComputerCardKind::Volume || kind == ComputerCardKind::RamDisc;

    MenuStyle style = MenuStyle::Default();
    style.font.fontSize = UiFontSize();
    computerCardMenu = std::make_shared<UltraCanvasMenu>("ufl-computer-card-menu", 0, 0, 200, 0);
    computerCardMenu->SetMenuType(MenuType::PopupMenu);
    computerCardMenu->SetStyle(style);

    computerCardMenu->AddItem(MenuItemData::Action(Tr("Open"), MenuIconPath("folder.svg"),
            [this, path]() { NavigateTo(path); }));
    computerCardMenu->AddItem(MenuItemData::Action(Tr("Open in new tab"), MenuIconPath("new.svg"),
            [this, path]() { AddNewTab(path, true); }));
    if (local) {
        // The system's command line, started on the drive.
        computerCardMenu->AddItem(MenuItemData::Action(Tr("Open prompt"), MenuIconPath("prompt.svg"),
                [this, path]() {
            std::string error;
            if (!UltraFilerPrompt::Launch(settings.promptApplication, path, error))
                UltraCanvasAlert::Error(error, Tr("Open prompt"), nullptr, window.get());
        }));
    }
    if (kind != ComputerCardKind::Device) {
        computerCardMenu->AddItem(MenuItemData::Separator());
        computerCardMenu->AddItem(MenuItemData::Action(Tr("Copy path"), MenuIconPath("copy-path.svg"),
                [path]() {
            if (UltraCanvasClipboard* cb = GetClipboard()) cb->SetText(path);
        }));
        computerCardMenu->AddItem(BuildPinSubmenu(path, true));
    }

    // What can be done to this kind of drive - each only on the cards it
    // applies to, as in the tree: a disabled Eject on every card would
    // suggest the system drive can be ejected.
    std::vector<MenuItemData> driveItems;
    if (kind == ComputerCardKind::Volume && RemovableDriveFor(path)) {
        MenuItemData remove = MenuItemData::Action(Tr("Safely remove"), MenuIconPath("eject.svg"),
                [this, path]() { SafelyRemoveDrive(path); });
        remove.enabled = !safeRemoveBusy.load() && !driveRemoval;   // one removal at a time
        driveItems.push_back(remove);
    }
    if (kind == ComputerCardKind::RamDisc) {
        driveItems.push_back(MenuItemData::Action(Tr("Eject RAM disc"), MenuIconPath("eject.svg"),
                [this, path]() { ConfirmEjectRamDisk(path); }));
    }
    if (kind == ComputerCardKind::Remote) {
        driveItems.push_back(MenuItemData::Action(Tr("Configure drive"), MenuIconPath("settings.svg"),
                [this, path]() { ConfigureRemoteDrive(path); }));
        // Forgets the drive's settings and password; the server keeps every file.
        driveItems.push_back(MenuItemData::Action(Tr("Remove drive"), MenuIconPath("delete.svg"),
                [this, path]() { ConfirmRemoveRemoteDrive(path); }));
    }
    if (!driveItems.empty()) {
        computerCardMenu->AddItem(MenuItemData::Separator());
        for (const MenuItemData& item : driveItems) computerCardMenu->AddItem(item);
    }

    computerCardMenu->AddItem(MenuItemData::Separator());
    // The manual way to the pass the volume monitor runs on its own: for a
    // mount the platform reports through a channel nothing listens on.
    computerCardMenu->AddItem(MenuItemData::Action(Tr("Refresh drives"), MenuIconPath("refresh-drives.svg"),
            [this]() {
        RefreshDriveNodes();
        RefreshDevices();
    }));
    computerCardMenu->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
}

const RemovableDrive* UltraFilerWindow::RemovableDriveFor(const std::string& mountPath) const {
    // "E:\" and "E:", "/media/bob/STICK/" and "/media/bob/STICK" are one
    // volume; a drive letter is one in either case.
    auto key = [](std::string p) {
        while (p.size() > 1 && (p.back() == '/' || p.back() == '\\')) p.pop_back();
#ifdef _WIN32
        std::transform(p.begin(), p.end(), p.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
#endif
        return p;
    };
    const std::string wanted = key(mountPath);
    if (wanted.empty()) return nullptr;
    for (const RemovableDrive& drive : knownRemovableDrives)
        for (const std::string& point : drive.mountPoints)
            if (key(point) == wanted) return &drive;
    return nullptr;
}

void UltraFilerWindow::SafelyRemoveDrive(const std::string& mountPath) {
    const RemovableDrive* found = RemovableDriveFor(mountPath);
    if (!found || driveRemoval || safeRemoveBusy.load()) return;

    driveRemoval = std::make_unique<DriveRemoval>();
    driveRemoval->drive = *found;   // the list may be replaced meanwhile
    // The drive by the name a person knows it by: its volume's label where
    // it has one ("64GB (D:)" is what the card says), else vendor and model.
    driveRemoval->name = found->name;
    for (const MountedVolume& volume : knownVolumes)
        if (volume.path == mountPath) driveRemoval->name = DriveNodeLabel(volume);

    // Nothing of this window may hold the drive: every view of it goes, and
    // no watch of this process is let onto it until the removal is over (a
    // folder on display is watched, and the watch is an open handle -
    // Windows refuses to remove a drive while one is open).
    CloseDriveViews(driveRemoval->drive.mountPoints);
    driveRemoval->hold = std::make_shared<UltraCanvasFolderWatchHold>(driveRemoval->drive.mountPoints);
    RunDriveRemovalStep(DriveRemovalStep::Remove);
}

void UltraFilerWindow::CloseDriveViews(const std::vector<std::string>& mountPoints) {
    auto onDrive = [&mountPoints](const std::string& path) {
        if (path.empty()) return false;
        for (const std::string& point : mountPoints)
            if (IsPathInside(path, point)) return true;
        return false;
    };
    // The tabs, from the last: closing one moves the ones after it. The
    // last tab left stays open (the strip refuses to close it) and goes Home.
    for (int i = static_cast<int>(tabStates.size()) - 1; i >= 0; --i) {
        FilerTabState* state = tabStates[static_cast<size_t>(i)].get();
        if (!state || !state->filer || !onDrive(state->filer->GetPath())) continue;
        if (tabbedContainer && tabStates.size() > 1) tabbedContainer->RemoveTab(i);
    }
    // What is left - the last tab, the split view's other display.
    const std::string home = UserHomeDir();
    for (FilerTabState* state : FolderDisplayStates()) {
        if (!state->filer || !onDrive(state->filer->GetPath())) continue;
        if (!home.empty()) state->filer->SetPath(home);
    }
    // A preview of a file on it holds the file open; one of a folder on it
    // lists and watches the folder.
    if (previewShown && (onDrive(previewOpenedPath) ||
                         (folderPreview && onDrive(folderPreview->GetPath()))))
        ClosePreviewPane();
}

void UltraFilerWindow::RunDriveRemovalStep(DriveRemovalStep step, std::vector<DriveHolder> programs) {
    if (!driveRemoval || safeRemoveBusy.exchange(true)) return;
    const RemovableDrive drive = driveRemoval->drive;
    const std::string& name = driveRemoval->name;
    if (statusLabel) {
        switch (step) {
            case DriveRemovalStep::Remove:
                statusLabel->SetText(TrF("Removing {0} safely...", name));
                break;
            case DriveRemovalStep::ClosePrograms:
                statusLabel->SetText(TrF("Asking the programs using {0} to close...", name));
                break;
            case DriveRemovalStep::EndPrograms:
                statusLabel->SetText(TrF("Ending the programs using {0}...", name));
                break;
            case DriveRemovalStep::Force:
                statusLabel->SetText(TrF("Taking {0} away from the programs using it...", name));
                break;
            case DriveRemovalStep::LookAsAdministrator:
                statusLabel->SetText(TrF("Looking as administrator for the programs using {0}...", name));
                break;
            case DriveRemovalStep::CloseAsAdministrator:
                statusLabel->SetText(TrF("Asking the programs using {0} to close, as administrator...", name));
                break;
            case DriveRemovalStep::EndAsAdministrator:
                statusLabel->SetText(TrF("Ending the programs using {0}, as administrator...", name));
                break;
        }
    }
    const bool asAdministrator =
            step == DriveRemovalStep::CloseAsAdministrator || step == DriveRemovalStep::EndAsAdministrator;
    // Asked once the elevated copy has run: a No at its prompt asks nobody.
    if (!asAdministrator)
        for (const DriveHolder& program : programs) driveRemoval->askedToClose.insert(program.pid);

    if (safeRemoveWorker.joinable()) safeRemoveWorker.join();
    auto alive = probeAlive;
    safeRemoveWorker = std::thread([this, alive, step, drive, programs = std::move(programs)]() {
        DriveRemovalAnswer answer;
        try {
            if (step == DriveRemovalStep::LookAsAdministrator) {
                // Nothing is removed: an elevated copy of UltraFiler, after
                // Windows' consent prompt, says who holds the drive.
                answer.lookedAsAdministrator = UltraCanvasRemovableDrives::ListDriveHoldersAsAdministrator(
                        drive.mountPoints, answer.holders, &answer.declined, &answer.holdersError);
            } else {
                const bool asAdministrator = step == DriveRemovalStep::CloseAsAdministrator ||
                                             step == DriveRemovalStep::EndAsAdministrator;
                // The programs only an elevated copy may close: after Windows'
                // consent prompt it closes those still on the drive, then says
                // who holds it now - as an administrator sees it.
                std::vector<DriveHolder> seenByAdministrator;
                if (asAdministrator) {
                    for (const DriveHolder& program : programs) answer.askedAsAdministrator.push_back(program.pid);
                    std::vector<DriveHolderNotClosed> notClosed;
                    answer.elevatedRan = UltraCanvasRemovableDrives::CloseHoldersAsAdministrator(
                            drive.mountPoints, answer.askedAsAdministrator,
                            step == DriveRemovalStep::EndAsAdministrator, &notClosed, &seenByAdministrator,
                            &answer.declined, &answer.holdersError);
                    for (const DriveHolderNotClosed& entry : notClosed) {
                        auto program = std::find_if(programs.begin(), programs.end(),
                                                    [&entry](const DriveHolder& p) { return p.pid == entry.pid; });
                        answer.notClosed.push_back(
                                (program != programs.end() ? program->Title() : std::to_string(entry.pid)) + ": " +
                                entry.reason);
                    }
                }
                if (step == DriveRemovalStep::ClosePrograms || step == DriveRemovalStep::EndPrograms) {
                    const bool force = step == DriveRemovalStep::EndPrograms;
                    for (const DriveHolder& program : programs) {
                        std::string why;
                        if (!UltraCanvasRemovableDrives::CloseHolder(program.pid, force, &why))
                            answer.notClosed.push_back(program.Title() + ": " + why);
                    }
                }
                if (asAdministrator && !answer.elevatedRan) {
                    // Nothing was done - No at the prompt, or the copy did not
                    // start: the dialog comes back as it was.
                } else if (step == DriveRemovalStep::Force) {
                    answer.removed = UltraCanvasRemovableDrives::ForceRemove(drive.id, &answer.error);
                } else {
                    // Explorer's windows on the drive close as their close boxes
                    // would; it lets go of the folders as they do.
                    if (UltraCanvasRemovableDrives::CloseFileManagerWindows(drive.mountPoints) > 0)
                        std::this_thread::sleep_for(std::chrono::milliseconds(500));
                    // As long as the system needs to write out what the drive
                    // still holds: seconds on a slow stick.
                    answer.removed = UltraCanvasRemovableDrives::SafelyRemove(drive.id, &answer.error);
                    // Refused: who holds it, to say so and to offer what can
                    // be done - the elevated copy's list when it just looked,
                    // so what only it sees is not lost again.
                    if (!answer.removed && asAdministrator) {
                        answer.holders = std::move(seenByAdministrator);
                        answer.lookedAsAdministrator = true;
                    } else if (!answer.removed) {
                        answer.holders = UltraCanvasRemovableDrives::ListDriveHolders(drive.mountPoints,
                                                                                       &answer.holdersError);
                    }
                }
                if (step == DriveRemovalStep::Force && !answer.removed)
                    answer.holders = UltraCanvasRemovableDrives::ListDriveHolders(drive.mountPoints,
                                                                                   &answer.holdersError);
            }
        } catch (const std::exception& e) {
            // An exception leaving a std::thread ends the process.
            answer.removed = false;
            if (answer.error.empty()) answer.error = e.what();
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || !alive->load()) {
            safeRemoveBusy.store(false);
            return;
        }
        app->PostToUIThread([this, alive, step, answer = std::move(answer)]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            safeRemoveBusy.store(false);
            OnDriveRemovalAnswer(step, answer);
        });
    });
}

void UltraFilerWindow::OnDriveRemovalAnswer(DriveRemovalStep step, const DriveRemovalAnswer& answer) {
    if (!driveRemoval) return;
    const std::string name = driveRemoval->name;
    if (answer.removed) {
        if (statusLabel) statusLabel->SetText(TrF("{0} can be pulled out now", name));
        FinishDriveRemoval();
        // The card and the tree row go as soon as the system reports the
        // unmount; asked now as well, in case it reports it late.
        RefreshDriveNodes();
        return;
    }
    if (statusLabel) statusLabel->SetText(TrF("{0} is still in use", name));
    if (answer.elevatedRan)
        for (int64_t pid : answer.askedAsAdministrator) driveRemoval->askedToClose.insert(pid);
    const bool elevatedStepNotRun = (step == DriveRemovalStep::CloseAsAdministrator ||
                                     step == DriveRemovalStep::EndAsAdministrator) &&
                                    !answer.elevatedRan;
    if (step == DriveRemovalStep::LookAsAdministrator || elevatedStepNotRun) {
        // The system's refusal stands; only the list is new - the elevated
        // copy's, or why there is none. A No at the prompt changes nothing.
        DriveRemovalAnswer shown = driveRemoval->lastAnswer;
        if (answer.lookedAsAdministrator) {
            shown.holders = answer.holders;
            shown.holdersError.clear();
            shown.notClosed.clear();
            shown.lookedAsAdministrator = true;
        } else if (!answer.declined) {
            shown.holdersError = answer.holdersError.empty() ? answer.error : answer.holdersError;
        }
        driveRemoval->lastAnswer = shown;
        ShowDriveInUseDialog(shown);
        return;
    }
    driveRemoval->lastAnswer = answer;
    ShowDriveInUseDialog(answer);
}

namespace {
    // Text for the dialog's Markdown: the characters it reads as marks
    // taken literally. A path goes in a code span instead (CodeSpan).
    std::string MarkdownText(const std::string& text) {
        std::string out;
        out.reserve(text.size() + 8);
        for (char c : text) {
            if (std::strchr("\\`*_[]<>#|", c)) out += '\\';
            out += c;
        }
        return out;
    }
    // A path as a code span, where a backslash is a backslash.
    std::string CodeSpan(std::string text) {
        text.erase(std::remove(text.begin(), text.end(), '`'), text.end());
        return "`" + text + "`";
    }
} // namespace

void UltraFilerWindow::ShowDriveInUseDialog(const DriveRemovalAnswer& answer) {
    if (!window || !driveRemoval) return;
    const std::string name = driveRemoval->name;

    // Who can be asked to quit, and who was asked already and is still there:
    // by UltraFiler itself, or - one running as administrator while UltraFiler
    // is not - by an elevated copy after Windows' consent prompt. A service,
    // or another user's program, is listed but never offered.
    std::vector<DriveHolder> toAsk, toEnd, toAskAsAdministrator, toEndAsAdministrator;
    for (const DriveHolder& holder : answer.holders) {
        const bool asked = driveRemoval->askedToClose.count(holder.pid) > 0;
        if (holder.canClose)
            (asked ? toEnd : toAsk).push_back(holder);
        else if (holder.canCloseAsAdministrator)
            (asked ? toEndAsAdministrator : toAskAsAdministrator).push_back(holder);
    }
    const bool nothingToClose =
            toAsk.empty() && toEnd.empty() && toAskAsAdministrator.empty() && toEndAsAdministrator.empty();
    // Nothing here to close, and an elevated copy would see more: offered.
    const bool offerLook = !answer.lookedAsAdministrator && nothingToClose &&
                           UltraCanvasRemovableDrives::CanLookAsAdministrator();

    std::string details;
    if (!answer.error.empty()) details += MarkdownText(answer.error) + "\n\n";
    if (!answer.holdersError.empty()) details += MarkdownText(answer.holdersError) + "\n\n";
    if (!answer.holders.empty()) {
        details += Tr("In use by:") + "\n\n";
        for (const DriveHolder& holder : answer.holders) {
            std::string line = "- **" + MarkdownText(holder.Title()) + "**";
            if (holder.isThisProcess)
                line += " - " + MarkdownText(Tr("this program"));
            if (holder.isSystemShell)
                line += " - " + MarkdownText(Tr("its windows on the drive are closed; it may still be reading "
                                                "the drive for a moment - try again"));
            if (holder.canCloseAsAdministrator)
                line += " - **" + MarkdownText(Tr("Needs administrator rights to close")) + "**";
            else if (!holder.canClose && !holder.isThisProcess && !holder.isSystemShell)
                line += " - **" + MarkdownText(Tr("Can't be closed")) + "** (" +
                        MarkdownText(holder.isService ? Tr("a system service")
                                                      : Tr("runs as administrator or as another user")) + ")";
            if (holder.runsFromDrive)
                line += " - " + MarkdownText(Tr("started from the drive"));
            if (holder.workingFolder)
                line += " - " + MarkdownText(Tr("its current folder is on the drive"));
            std::vector<std::string> files;
            for (const std::string& file : holder.files) files.push_back(CodeSpan(file));
            if (!files.empty()) {
                line += ": ";
                for (size_t i = 0; i < files.size(); ++i) line += (i ? ", " : "") + files[i];
            }
            details += line + "\n";
        }
        if (offerLook)
            details += "\n" + MarkdownText(Tr("Programs running as administrator, other users' programs and "
                                               "the system's services are not listed: look as administrator "
                                               "to find them.")) + "\n";
    } else if (!answer.holdersError.empty()) {
        // Said above: there is no list to speak of.
    } else if (answer.lookedAsAdministrator) {
        details += MarkdownText(TrF("Even as administrator, no program was found that locks a file on {0}. "
                                    "The system itself or a virus scanner may be reading it for a moment - "
                                    "try again.", name)) + "\n";
    } else if (offerLook) {
        details += MarkdownText(TrF("No program could be found that locks a file on {0}. To find the "
                                    "programs that do, look as administrator - Windows asks for your "
                                    "permission first.", name)) + "\n";
    } else if (UltraCanvasRemovableDrives::AdministratorWouldSeeMore()) {
        // Windows, not elevated, and no elevated copy can be started (an
        // MSIX package without allowElevation): only an UltraFiler started
        // as administrator can name the programs left.
        details += MarkdownText(TrF("No program could be found that locks a file on {0}. To find the "
                                    "programs that do, UltraFiler must be started with administrator "
                                    "rights.", name)) + "\n";
    } else {
        // Nothing of the person's own: one of the system's, or one they
        // started as administrator - neither can be looked into.
        details += MarkdownText(Tr("No program of yours was found using it. A program running as "
                                   "administrator, or a system service - the search indexer, a virus "
                                   "scanner - may be reading it; try again in a moment.")) + "\n";
    }
    if (!answer.notClosed.empty()) {
        details += "\n" + Tr("Not closed:") + "\n\n";
        for (const std::string& line : answer.notClosed) details += "- " + MarkdownText(line) + "\n";
    }
    if (!toAskAsAdministrator.empty())
        details += "\n" + MarkdownText(Tr("Close as administrator asks Windows for your permission first, then "
                                            "asks those programs to quit.")) + "\n";
    if (toAsk.empty() && toAskAsAdministrator.empty()) {
        if (!toEnd.empty())
            details += "\n" + MarkdownText(Tr("End programs stops them at once: what they have not saved is lost.")) +
                       "\n";
        else if (!toEndAsAdministrator.empty())
            details += "\n" + MarkdownText(Tr("End as administrator stops them at once: what they have not saved is "
                                                "lost.")) + "\n";
    }

    // The steps, in their order. The next one is the default: looking as
    // administrator when nothing here can be closed and an elevated copy
    // would see more, asking the programs to quit while there are some to
    // ask - UltraFiler's own first, then those only an administrator may
    // close - trying again otherwise.
    struct Step {
        std::string label;
        DialogResult result;
        DialogButtonRole role;
    };
    std::vector<Step> steps;
    if (offerLook) steps.push_back({Tr("Look as administrator"), DialogResult::Ignore, DialogButtonRole::Default});
    steps.push_back({Tr("Try again"), DialogResult::Retry,
                     toAsk.empty() && toAskAsAdministrator.empty() && !offerLook ? DialogButtonRole::Default
                                                                                 : DialogButtonRole::Normal});
    if (!toAsk.empty())
        steps.push_back({Tr("Close programs"), DialogResult::Yes, DialogButtonRole::Default});
    else if (!toEnd.empty())
        steps.push_back({Tr("End programs"), DialogResult::No, DialogButtonRole::Destructive});
    if (!toAskAsAdministrator.empty())
        steps.push_back({Tr("Close as administrator"), DialogResult::Apply,
                         toAsk.empty() ? DialogButtonRole::Default : DialogButtonRole::Normal});
    else if (!toEndAsAdministrator.empty())
        steps.push_back({Tr("End as administrator"), DialogResult::Close, DialogButtonRole::Destructive});
    if (UltraCanvasRemovableDrives::CanForceRemove())
        steps.push_back({Tr("Force remove"), DialogResult::Abort, DialogButtonRole::Destructive});
    steps.push_back({Tr("Cancel"), DialogResult::Cancel, DialogButtonRole::Cancel});

    DialogConfig cfg;
    cfg.title = Tr("Safely remove");
    cfg.dialogType = DialogType::Warning;
    cfg.message = TrF("{0} is still in use and cannot be removed yet.", name);
    cfg.details = details;
    cfg.buttons = DialogButtons::NoButtons;   // the steps are added below
    // The width the message reads well at. The dialog widens itself when its
    // row of buttons - five of them, or long labels in another language -
    // needs more.
    cfg.width = 620;
    cfg.height = 320;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) {
        FinishDriveRemoval();
        return;
    }
    for (const Step& step : steps) dialog->AddCustomButton(step.label, step.result, step.role);
    dialog->onResult = [this, toAsk, toEnd, toAskAsAdministrator, toEndAsAdministrator](DialogResult result) {
        if (!driveRemoval) return;
        switch (result) {
            case DialogResult::Retry:
                RunDriveRemovalStep(DriveRemovalStep::Remove);
                break;
            case DialogResult::Yes:
                RunDriveRemovalStep(DriveRemovalStep::ClosePrograms, toAsk);
                break;
            case DialogResult::No:
                RunDriveRemovalStep(DriveRemovalStep::EndPrograms, toEnd);
                break;
            case DialogResult::Abort:
                ConfirmForceRemove();
                break;
            case DialogResult::Ignore:
                RunDriveRemovalStep(DriveRemovalStep::LookAsAdministrator);
                break;
            case DialogResult::Apply:
                RunDriveRemovalStep(DriveRemovalStep::CloseAsAdministrator, toAskAsAdministrator);
                break;
            case DialogResult::Close:
                RunDriveRemovalStep(DriveRemovalStep::EndAsAdministrator, toEndAsAdministrator);
                break;
            default:
                if (statusLabel) statusLabel->SetText(TrF("{0} was not removed", driveRemoval->name));
                FinishDriveRemoval();
                break;
        }
    };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
}

void UltraFilerWindow::ConfirmForceRemove() {
    if (!window || !driveRemoval) return;
    DialogConfig cfg;
    cfg.title = Tr("Force remove");
    cfg.dialogType = DialogType::Warning;
    cfg.message = TrF("Take {0} away from the programs still using it?", driveRemoval->name);
    cfg.details = Tr("What the system still holds for the drive is written to it first, so the files on the "
                     "drive stay whole. The programs using it lose their open files: anything they have not "
                     "saved is lost, and one may report an error or close.");
    cfg.buttons = DialogButtons::NoButtons;
    cfg.width = 540;
    cfg.height = 220;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) return;
    dialog->AddCustomButton(Tr("Force remove"), DialogResult::Yes, DialogButtonRole::DestructiveDefault);
    dialog->AddCustomButton(Tr("Cancel"), DialogResult::Cancel, DialogButtonRole::Cancel);
    dialog->onResult = [this](DialogResult result) {
        if (!driveRemoval) return;
        if (result == DialogResult::Yes) RunDriveRemovalStep(DriveRemovalStep::Force);
        else ShowDriveInUseDialog(driveRemoval->lastAnswer);   // back to the steps
    };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
}

void UltraFilerWindow::FinishDriveRemoval() {
    // The hold lifts with the last reference: watches may go onto the drive
    // again (a removed drive has nothing left to watch).
    driveRemoval.reset();
}

void UltraFilerWindow::ApplyVolumeSpaceToCard(const VolumeSpace& space) {
    // Whether the worker has answered for this path: until it has, a drive
    // shows a neutral ring rather than a symbol it may not keep.
    const bool answered = volumeSpaces.count(space.path) != 0;
    for (ComputerDriveCard& card : computerDriveCards) {
        if (card.path != space.path || !card.pie) continue;
        // A size to show: the ring. None to show - a RAM disc that is a
        // folder on the system drive, an FTP server or cloud account, or a
        // drive or phone that was asked and gave none - the symbol of what
        // the drive is, in the ring's place: a grey ring reading "n/a" says
        // nothing a picture of the drive does not say better.
        const bool sized = !card.noOwnSize && space.known && space.totalBytes > 0;
        const bool showSymbol = !sized && card.symbol &&
                                (card.noOwnSize || card.neverSized || answered);
        card.pie->SetVisible(!showSymbol);
        if (card.symbol) card.symbol->SetVisible(showSymbol);

        std::vector<ChartDataPoint> slices;
        if (sized) {
            const double used = static_cast<double>(VolumeUsedBytes(space));
            const double free = static_cast<double>(space.freeBytes);
            const double percent = VolumeUsedPercent(space);
            // A slice of nothing is left out: the pie would still draw its
            // border as a hairline across the ring.
            if (used > 0.0)
                slices.emplace_back(1, used, 0, TrC("drive space", "Used"), used, VolumeUsedColor(percent));
            if (free > 0.0)
                slices.emplace_back(2, free, 0, TrC("drive space", "Free"), free, Look().freeSlice);
            char kpi[16];
            std::snprintf(kpi, sizeof kpi, "%.0f%%", percent);
            card.pie->SetCenterKPI(kpi, TrC("drive space", "used"));
        } else {
            // Nothing known yet: a neutral full ring until the worker answers.
            slices.emplace_back(1, 1.0, 0, Tr("Size not available"), 1.0, Look().freeSlice);
            card.pie->SetCenterKPI(Tr("n/a"), "");
        }
        auto data = std::make_shared<ChartDataVector>();
        data->LoadFromArray(slices);
        card.pie->SetDataSource(data);

        std::string usage, spaceText;
        if (card.noOwnSize) {
            // A folder on the system drive: whatever its volume says is the
            // system drive's, so the card says why there is no size.
            usage = Tr("Folder on the system drive");
            spaceText = Tr("No size of its own");
        } else if (sized) {
            usage = TrF("{0}% used", std::lround(VolumeUsedPercent(space)));
            spaceText = TrF("{0} free of {1}", VolumeBytesText(space.freeBytes),
                            VolumeBytesText(space.totalBytes));
        } else if (!space.error.empty()) {
            // A phone that was asked and gave none says why where the user
            // can do something about it: one that shows no storage is locked,
            // or was left on "charging only" when it was plugged in. Any
            // other reason (the device's own words, English) goes to the
            // debug output; the card keeps to what it can translate.
            if (space.error.find("no storage") != std::string::npos) {
                spaceText = Tr("Unlock the phone and allow file transfer");
            } else {
                spaceText = Tr("Size could not be read");
                debugOutput << "UltraFiler: no size for " << space.path << ": " << space.error
                            << std::endl;
            }
        } else {
            spaceText = Tr("Size not available");
        }
        if (card.usageLabel) card.usageLabel->SetText(usage);
        if (card.spaceLabel) card.spaceLabel->SetText(spaceText);
        card.pie->RequestRedraw();
        if (card.symbol) card.symbol->RequestRedraw();
    }
    if (computerPane) computerPane->InvalidateLayout();
}

void UltraFilerWindow::QueueVolumeSpaceQuery() {
    if (computerDriveCards.empty()) return;
    // One reading at a time; a request during a reading is remembered and
    // served by that reading's completion, so the newest set of volumes is
    // measured without two workers touching the same shares.
    if (spaceWorkerBusy.exchange(true)) {
        spaceQueryPending.store(true);
        return;
    }
    if (spaceWorker.joinable()) spaceWorker.join();
    // Each card's path, and for a connected phone or camera the device to
    // ask: a device over MTP is no volume std::filesystem can measure.
    std::vector<std::pair<std::string, std::string>> paths;
    std::map<std::string, std::string> deviceIds;
    if (remoteDrives)
        for (const RemoteDrive& d : remoteDrives->Drives())
            if (d.isDevice) deviceIds[d.rootPath] = d.deviceId;
    for (const ComputerDriveCard& card : computerDriveCards) {
        // Nothing to read for a RAM disc without a size of its own: its
        // volume is the system drive (ApplyVolumeSpaceToCard says so).
        if (card.noOwnSize) continue;
        auto device = deviceIds.find(card.path);
        paths.emplace_back(card.path, device != deviceIds.end() ? device->second : std::string());
    }
    auto alive = probeAlive;
    spaceWorker = std::thread([this, alive, paths = std::move(paths)]() {
        // std::filesystem::space with an error_code never throws; this is
        // where a share that stopped answering spends its timeout - and a
        // phone the time it takes to answer over USB.
        std::vector<VolumeSpace> spaces;
        spaces.reserve(paths.size());
        for (const auto& [path, deviceId] : paths) {
            if (deviceId.empty()) {
                if (IsRemoteFilerPath(path)) {
                    // An FTP server or a cloud account: UltraCloud does not
                    // say how full one is, and the address is no path the
                    // filesystem can measure.
                    VolumeSpace unknown;
                    unknown.path = path;
                    spaces.push_back(unknown);
                } else {
                    spaces.push_back(QueryVolumeSpace(path));
                }
                continue;
            }
            VolumeSpace space;
            space.path = path;
            std::string error;
            space.known = UltraCanvasPortableDevices::GetSpace(deviceId, space.totalBytes,
                                                               space.freeBytes, error);
            if (!space.known) space.error = error.empty() ? std::string("no answer") : error;
            spaces.push_back(space);
        }
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || !alive->load()) {
            spaceWorkerBusy.store(false);
            return;
        }
        app->PostToUIThread([this, alive, spaces = std::move(spaces)]() {
            if (!alive->load()) return;   // window destroyed meanwhile
            spaceWorkerBusy.store(false);
            ApplyVolumeSpaces(spaces);
            if (spaceQueryPending.exchange(false)) QueueVolumeSpaceQuery();
        });
    });
}

void UltraFilerWindow::StopVolumeSpaceQuery() {
    // Joined rather than detached, like the cloud lookup: the thread posts
    // back into the window, so it must not outlive it - nor the application
    // it posts through.
    if (spaceWorker.joinable()) spaceWorker.join();
}

void UltraFilerWindow::ApplyVolumeSpaces(const std::vector<VolumeSpace>& spaces) {
    for (const VolumeSpace& space : spaces) {
        volumeSpaces[space.path] = space;
        ApplyVolumeSpaceToCard(space);
    }
    if (computerShown) UpdateStatusBar();
}

void UltraFilerWindow::RebuildBreadcrumb(const std::string& path) {
    FillFolderBreadcrumb(breadcrumb.get(), path,
                         [this](const std::string& folder) { NavigateTo(folder); });
}

void UltraFilerWindow::FillFolderBreadcrumb(
        UltraCanvasBreadcrumb* crumb, const std::string& path,
        std::function<void(const std::string&)> onNavigate) {
    if (!crumb) return;
    if (IsRemoteFilerPath(path)) {
        FillRemoteBreadcrumb(crumb, path, std::move(onNavigate));
        return;
    }
    FolderBreadcrumbOptions options;
    // The strip's leading "Computer" opens the Computer page - the same
    // place the tree's Computer entry opens - rather than the drive root,
    // which the node next to it already is.
    options.onComputerClick = [this]() { SetComputerPageVisible(true); };
    // Display > Path bar: a drive by its volume's name, as the tree calls it
    // ("My Passport Ultra (D:)"). The name comes from the last drive listing,
    // which read it off the UI thread; until that has answered, and for a
    // volume with no name, the strip keeps the letter.
    if (settings.pathBarVolumeNames)
        options.driveLabel = [this](const std::string& root) { return VolumeDisplayName(root); };
    options.folderMenu = [this, path, onNavigate](const std::string& folder) {
        return PathBarFolderMenu(folder, path, onNavigate);
    };
    BuildFolderBreadcrumb(crumb, path, std::move(onNavigate), options);
}

std::vector<MenuItemData> UltraFilerWindow::PathBarFolderMenu(
        const std::string& folder, const std::string& shown,
        const std::function<void(const std::string&)>& onNavigate) {
    // This is the file manager, so Open folder opens it here, not through
    // the system's (FolderPathMenu, what the other path strips offer).
    MenuItemData open = MenuItemData::Action(Tr("Open folder"), MenuIconPath("folder.svg"),
            [onNavigate, folder]() { if (onNavigate) onNavigate(folder); });
    open.enabled = folder != shown;
    return {
        open,
        MenuItemData::Action(Tr("Open in new tab"), MenuIconPath("new.svg"),
                [this, folder]() { AddNewTab(folder, true); }),
        MenuItemData::Action(Tr("Copy path"), MenuIconPath("copy-path.svg"),
                [folder]() { SetClipboardText(folder); }),
    };
}

std::string UltraFilerWindow::VolumeDisplayName(const std::string& root) const {
    // Drive letters compare without case ("d:\\" is "D:\\"), and a root with
    // or without its trailing separator is the same root.
    auto key = [](std::string p) {
        while (p.size() > 1 && (p.back() == '\\' || p.back() == '/')) p.pop_back();
        std::transform(p.begin(), p.end(), p.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return p;
    };
    const std::string wanted = key(root);
    for (const MountedVolume& volume : knownVolumes)
        if (key(volume.path) == wanted) return DriveNodeLabel(volume);
    return {};
}

void UltraFilerWindow::RefreshPathBars() {
    // The main strip describes the active tab's folder - or "Computer"
    // while that page is up, which names no drive - and the split view has
    // a strip over each pane.
    if (!computerShown && filer && !filer->GetPath().empty())
        RebuildBreadcrumb(filer->GetPath());
    RefreshPaneBreadcrumbs();
}

std::string UltraFilerWindow::TabTitleFor(const std::string& path) const {
    // A drive's folder is named by its last segment; its top folder has none,
    // and the local rule (the path's filename) would title the tab with the
    // raw "ultracloud://<account>/" address - so it takes the drive's name.
    if (IsRemoteFilerPath(path)) {
        const std::string name = RemoteFilerName(path);
        if (!name.empty()) return name;
        RemoteDrive drive;
        const std::string accountId = RemoteFilerAccountId(path);
        if (remoteDrives && remoteDrives->Find(accountId, drive) &&
            !drive.displayName.empty())
            return drive.displayName;
        return accountId.empty() ? path : accountId;
    }
    return TabTitleForPath(path);
}

void UltraFilerWindow::FillRemoteBreadcrumb(
        UltraCanvasBreadcrumb* crumb, const std::string& path,
        std::function<void(const std::string&)> onNavigate) {
    // A drive's path is not a filesystem path, and the framework's folder
    // strip resolves what it is given against the filesystem: on Windows
    // "ultracloud://acct/Docs" came out as "C:\Users\<name>\ultracloud:\...",
    // a strip of this computer's folders ending in an "ultracloud:" node that
    // opened a local folder that does not exist - an empty display. So a
    // drive gets a strip of its own: Computer, the drive, then its folders.
    std::string accountId, remote;
    if (!SplitRemoteFilerPath(path, accountId, remote)) return;

    BreadcrumbItem computer("__computer__", Tr("Computer"));
    computer.tooltip = Tr("Computer - show all drives");
    computer.onClick = [this]() { SetComputerPageVisible(true); };
    computer.hasDropdown = true;
    computer.sortDropdownItems = true;
    computer.dropdownAvailableProvider = []() { return !ListDriveRoots().empty(); };
    computer.dropdownItemsProvider = [onNavigate]() {
        std::vector<MenuItemData> out;
        for (const std::string& d : ListDriveRoots())
            out.emplace_back(d, [onNavigate, d]() { if (onNavigate) onNavigate(d); });
        return out;
    };
    std::vector<BreadcrumbItem> items{computer};

    // The drive under the name the tree gives it ("FTP: Chutipa Cloud").
    RemoteDrive drive;
    std::string driveLabel = accountId;
    if (remoteDrives && remoteDrives->Find(accountId, drive))
        driveLabel = RemoteDriveTreeLabel(drive.providerId, drive.serverUrl,
                                          drive.displayName);
    const std::string root = MakeRemoteFilerPath(accountId, "/");
    BreadcrumbItem driveItem(driveLabel);
    driveItem.onClick = [onNavigate, root]() { if (onNavigate) onNavigate(root); };
    driveItem.contextMenuProvider = [this, path, onNavigate, root]() {
        return PathBarFolderMenu(root, path, onNavigate);
    };
    items.push_back(driveItem);

    // One node per folder below the root. No sub-folder dropdowns: listing a
    // drive's folder is a round trip to the server, not a directory read the
    // strip can make while it is laid out.
    std::string accum;
    for (std::string::size_type start = 1; start < remote.size(); ) {
        std::string::size_type slash = remote.find('/', start);
        if (slash == std::string::npos) slash = remote.size();
        const std::string seg = remote.substr(start, slash - start);
        start = slash + 1;
        if (seg.empty()) continue;
        accum += "/" + seg;
        const std::string target = MakeRemoteFilerPath(accountId, accum);
        BreadcrumbItem item(seg);
        item.onClick = [onNavigate, target]() { if (onNavigate) onNavigate(target); };
        item.contextMenuProvider = [this, path, onNavigate, target]() {
            return PathBarFolderMenu(target, path, onNavigate);
        };
        items.push_back(item);
    }
    crumb->SetItems(items);
}

void UltraFilerWindow::ShowComputerBreadcrumb() {
    FillComputerBreadcrumb(breadcrumb.get());
}

void UltraFilerWindow::FillComputerBreadcrumb(UltraCanvasBreadcrumb* crumb) {
    if (!crumb) return;
    BreadcrumbItem computer("__computer__", Tr("Computer"));
    computer.tooltip = Tr("Computer");
    // The drives stay one click away, as they are on every other strip.
    computer.hasDropdown = true;
    computer.sortDropdownItems = true;
    computer.dropdownAvailableProvider = []() { return !ListDriveRoots().empty(); };
    computer.dropdownItemsProvider = [this]() {
        std::vector<MenuItemData> out;
        for (const std::string& d : ListDriveRoots())
            out.emplace_back(d, [this, d]() { NavigateTo(d); });
        return out;
    };
    crumb->SetItems({computer});
}

// ===== NAVIGATION =====

void UltraFilerWindow::NavigateTo(const std::string& path) {
    const bool wasComputer = computerShown;
    // Navigating shows a folder, so it always brings the folder display back.
    ShowBrowsingView();
    // A new folder ends whatever the last drop onto a drive had to report.
    remoteDropNote.clear();
    ClearTransferNote();
    if (!filer || path.empty()) return;
    if (path == filer->GetPath()) {
        // Back from the Computer page to the folder still under it: no new
        // path for the display, but a step for Back / Forward all the same.
        if (wasComputer) RecordHistoryStep(ActiveTabState(), path);
        return;
    }
    // "\\NAS" typed or clicked: no folder to set, a computer to open.
    if (IsNetworkServerPath(path)) {
        OpenNetworkServer(path);
        return;
    }
    filer->SetPath(path);
}

void UltraFilerWindow::NavigateBack() {
    FilerTabState* tab = ActiveTabState();
    if (!tab || tab->historyIndex == 0 || tab->history.empty()) {
        ShowBrowsingView();
        return;
    }
    GoToHistoryStep(tab, tab->historyIndex - 1);
}

void UltraFilerWindow::NavigateForward() {
    FilerTabState* tab = ActiveTabState();
    if (!tab || tab->history.empty() || tab->historyIndex + 1 >= tab->history.size()) {
        ShowBrowsingView();
        return;
    }
    GoToHistoryStep(tab, tab->historyIndex + 1);
}

void UltraFilerWindow::GoToHistoryStep(FilerTabState* tab, size_t index) {
    if (!tab || index >= tab->history.size()) return;
    tab->navigatingHistory = true;
    tab->historyIndex = index;
    const std::string& entry = tab->history[index];
    if (entry == kComputerHistoryEntry) {
        SetComputerPageVisible(true);
    } else {
        ShowBrowsingView();
        tab->filer->SetPath(entry);
    }
    tab->navigatingHistory = false;
    UpdateNavButtons();
}

void UltraFilerWindow::RecordHistoryStep(FilerTabState* tab, const std::string& entry) {
    if (!tab || tab->navigatingHistory || entry.empty()) return;
    if (tab->historyIndex + 1 < tab->history.size())
        tab->history.erase(tab->history.begin() + static_cast<std::ptrdiff_t>(tab->historyIndex) + 1,
                           tab->history.end());
    if (tab->history.empty() || tab->history.back() != entry) {
        tab->history.push_back(entry);
        tab->historyIndex = tab->history.size() - 1;
    }
    UpdateNavButtons();
}

void UltraFilerWindow::NavigateUp() {
    if (!filer || computerShown) return;
    // A remote path is not a filesystem path: fs::path would mangle the
    // "ultracloud://" prefix into a directory of its own. Above a drive's
    // root sits the machine, the same place Up from "C:\\" lands.
    const std::string current = filer->GetPath();
    if (IsRemoteFilerPath(current)) {
        const std::string parent = RemoteFilerParent(current);
        if (!parent.empty()) NavigateTo(parent);
        else SetComputerPageVisible(true);
        return;
    }
    const fs::path p(UltraCanvas::PathFromUtf8(current));
    if (p.has_parent_path() && p.parent_path() != p) {
        NavigateTo(PathToUtf8(p.parent_path()));
        return;
    }
    // Above a drive root sits the machine itself: Up from "/" or "C:\\"
    // opens the Computer page, the way Explorer's Up from a drive lands on
    // "This PC".
    SetComputerPageVisible(true);
}

void UltraFilerWindow::HandlePathChanged(FilerTabState* tab, const std::string& path) {
    RecordHistoryStep(tab, path);
    const int index = TabIndexOf(tab);
    if (index >= 0) {
        tabbedContainer->SetTabTitle(index, TabTitleFor(path));
        tabbedContainer->SetTabIcon(index, TabIconForPath(path));
    }
    // The connection log button comes with a remote drive and goes with it.
    UpdateConnectionLogButton(tab);

    // Entering a folder ends a search-result display (SetPath leaves it) and
    // the scan that was filling it.
    if (searchTab == tab) {
        StopSubfolderSearch();
        searchStatus.clear();
        searchQueryText.clear();
        UpdateScanButton();
    }
    tab->searchQuery.clear();
    tab->filer->SetOpenPathMenuItemVisible(false);

    // The hidden-items strip: the home folder is where the display holds
    // things back the user never asked to hide - the profile's hidden files,
    // and whatever Display > Home folder curates away - so that is where it
    // says so, with the button that shows them. Every other folder hides only
    // what the system calls hidden, which needs no announcement - unless
    // Display > Ignored files dropped something there, which is a setting's
    // doing and does.
    tab->filer->SetHiddenItemsNotice(IsUserHomeDir(path)
            ? FilerHiddenNotice::WhenAnyHidden
            : FilerHiddenNotice::WhenIgnored);

    // Put back how this folder was last looked at. Done for every tab, not
    // only the active one, so a background tab is already right when it is
    // brought forward.
    ApplyFolderView(tab, path);

    // The split view's pane headers follow their own displays whether or
    // not those are the active one; the right-hand display's folder is what
    // the next start opens it on.
    if (tab == secondPane.get()) {
        if (settings.splitSecondFolder != path) {
            settings.splitSecondFolder = path;
            settings.Save();
        }
    }
    if (splitViewShown && (tab == secondPane.get() || tab == TabStripActiveState()))
        RefreshPaneBreadcrumbs();
    // A tree docked beside this display follows it, active or not.
    if (splitViewShown && treeDockShown && !IsActiveTab(tab) &&
        tab == (treeDockSide == SplitSide::Right ? secondPane.get()
                                                 : TabStripActiveState()))
        SyncTreeSelection(path);

    if (!IsActiveTab(tab)) return;

    if (searchInput) searchInput->SetText("");
    UpdateScanButton();   // nothing to search for in the folder just entered

    RebuildBreadcrumb(path);
    UpdateNavButtons();
    if (TreeFollowsActiveDisplay()) SyncTreeSelection(path);
    UpdateStatusBar();
    // Entering a folder clears the selection - fold the preview away.
    UpdatePreviewPane();
    UpdateWindowTitle();
}

void UltraFilerWindow::ApplyFolderView(FilerTabState* tab, const std::string& path) {
    if (!tab || !tab->filer || path.empty()) return;
    const FilerFolderView* stored = folderViews.Find(path);
    // A folder nobody has set up yet keeps whatever the previous one used —
    // carrying the last view forward is what makes browsing feel continuous.
    if (!stored) return;
    applyingFolderView = true;
    // A type only an extension draws, remembered while there was one: without
    // it the folder is shown as one not set up yet, and the choice is kept.
    const bool extensions = stored->view == FilerViewType::GourceTree || stored->view == FilerViewType::View3D;
    if (!extensions || tab->filer->GetHostView(stored->view)) tab->filer->SetViewType(stored->view);
    tab->filer->SetSort(stored->sort, stored->ascending);
    applyingFolderView = false;
    // SetViewType / SetSort fire onViewTypeChanged / onSortChanged themselves,
    // so the command bar's dropdowns follow; the flag above only stops those
    // callbacks from recording the state straight back.
}

void UltraFilerWindow::RememberFolderView(FilerTabState* tab) {
    if (applyingFolderView || !tab || !tab->filer) return;
    // A search-result display is not a folder: it lists entries from many of
    // them, so how it is sorted belongs to no folder in particular.
    if (!tab->searchQuery.empty()) return;
    folderViews.Remember(tab->filer->GetPath(), tab->filer->GetViewType(),
                         tab->filer->GetSortField(),
                         tab->filer->IsSortAscending());
}

void UltraFilerWindow::UpdateSortOrderButton() {
    if (!sortOrderButton) return;
    const bool ascending = filer ? filer->IsSortAscending() : true;
    sortOrderButton->SetIcon(IconPath(ascending ? "sort-up.svg" : "sort-down.svg"));
    // The tooltip names the order that IS in effect (the icon shows it too) and
    // says what the click does, so neither reading can be mistaken for the other.
    sortOrderButton->SetTooltip(ascending
            ? Tr("Ascending (A to Z, oldest first) - click to reverse")
            : Tr("Descending (Z to A, newest first) - click to reverse"));
    sortOrderButton->RequestRedraw();
}

void UltraFilerWindow::UpdateNavButtons() {
    FilerTabState* tab = ActiveTabState();
    if (backButton) backButton->SetDisabled(!tab || tab->historyIndex == 0);
    if (forwardButton)
        forwardButton->SetDisabled(!tab || tab->history.empty() ||
                                   tab->historyIndex + 1 >= tab->history.size());
    // Up is always possible from a folder - a drive root goes up to the
    // Computer page; only that page itself has nothing above it.
    if (upButton) upButton->SetDisabled(!filer || computerShown);
}

// ===== STATUS BAR / PREVIEW =====

std::string UltraFilerWindow::DescribeRemoteActivity() const {
    if (!remoteActivity.IsBusy()) return {};

    // A name in quotes where there is one. A listing of a drive's own root has
    // no name of its own, so it is "the drive" - which is what the user
    // clicked on and what the row is called.
    const std::string name = remoteActivity.what;
    const std::string quoted = name.empty() ? std::string() : "\"" + name + "\"";

    std::string text;
    switch (remoteActivity.kind) {
        case RemoteActivity::Kind::Listing:
            // The step the connection is at, as the connection log has it -
            // "Connecting to 203.0.113.7:21...", "Response: 230 Logged in",
            // "Retrieving directory listing..." - so a wait shows where it
            // waits. A drive whose provider logs no steps says what it can.
            text = TrF("Opening {0} - {1}", quoted.empty() ? Tr("the drive") : quoted,
                       remoteActivity.step.empty() ? Tr("receiving folder data...") : remoteActivity.step);
            break;
        case RemoteActivity::Kind::Uploading: {
            text = TrF("Uploading {0}", quoted.empty() ? Tr("a file") : quoted);
            if (remoteActivity.bytesTotal > 0) {
                text += " - " + TrF("{0} of {1}",
                        FormatFileSize(static_cast<size_t>(remoteActivity.bytesDone)),
                        FormatFileSize(static_cast<size_t>(remoteActivity.bytesTotal)));
                // Every byte sent, the server still taking them in - which on a
                // slow line is a while: the step says so ("Finishing the
                // upload...", then the server's answer) rather than the count
                // standing still.
                if (remoteActivity.bytesDone >= remoteActivity.bytesTotal &&
                    !remoteActivity.step.empty())
                    text += " - " + remoteActivity.step;
            } else if (remoteActivity.bytesDone > 0) {
                // A server that never said how big the file is: what has gone
                // is still worth showing, and is all there is to show.
                text += " - " + TrF("{0} sent",
                        FormatFileSize(static_cast<size_t>(remoteActivity.bytesDone)));
            } else {
                // Not a byte yet: connecting, signing in, opening the data
                // connection - the step says which.
                text += remoteActivity.step.empty() ? "..." : " - " + remoteActivity.step;
            }
            break;
        }
        case RemoteActivity::Kind::Downloading: {
            text = TrF("Downloading {0}", quoted.empty() ? Tr("a file") : quoted);
            if (remoteActivity.bytesTotal > 0) {
                text += " - " + TrF("{0} of {1}",
                        FormatFileSize(static_cast<size_t>(remoteActivity.bytesDone)),
                        FormatFileSize(static_cast<size_t>(remoteActivity.bytesTotal)));
            } else if (remoteActivity.bytesDone > 0) {
                // A server that never said how big the file is: what has come
                // down is still worth showing, and is all there is to show.
                text += " - " + TrF("{0} received",
                        FormatFileSize(static_cast<size_t>(remoteActivity.bytesDone)));
            } else {
                text += remoteActivity.step.empty() ? "..." : " - " + remoteActivity.step;
            }
            break;
        }
        case RemoteActivity::Kind::Deleting:
            text = TrF("Deleting {0} on the drive", quoted.empty() ? Tr("an entry") : quoted);
            break;
        case RemoteActivity::Kind::Renaming:
            text = TrF("Renaming {0} on the drive", quoted.empty() ? Tr("an entry") : quoted);
            break;
        case RemoteActivity::Kind::MakingDirectory:
            text = quoted.empty() ? Tr("Creating folder on the drive") : TrF("Creating folder {0} on the drive", quoted);
            break;
        case RemoteActivity::Kind::Idle:
            return {};
    }
    if (remoteActivity.kind == RemoteActivity::Kind::Deleting ||
        remoteActivity.kind == RemoteActivity::Kind::Renaming ||
        remoteActivity.kind == RemoteActivity::Kind::MakingDirectory)
        text += remoteActivity.step.empty() ? "..." : " - " + remoteActivity.step;
    // What is still behind it, so a drop of five files does not look like one.
    if (remoteActivity.queued > 0) {
        text += "  (" + TrN("{n} more queued", "{n} more queued",
                            static_cast<long long>(remoteActivity.queued)) + ")";
    }
    return text;
}

void UltraFilerWindow::UpdateRemoteProgressBar() {
    if (!statusProgress) return;
    // Only a transfer gets a bar: a listing or a rename is one round trip
    // with nothing to count.
    const bool remote = remoteActivity.IsTransfer();
    // A transfer to a drive has the bar first; else an operation running in
    // the background.
    const bool background = !remote && backgroundOp.active;
    const bool show = remote || background;
    if (statusProgress->IsVisible() != show) statusProgress->SetVisible(show);
    if (statusShowButton && statusShowButton->IsVisible() != backgroundOp.active)
        statusShowButton->SetVisible(backgroundOp.active);
    if (background) {
        statusProgress->SetIndeterminate(backgroundOp.fraction < 0.0);
        if (backgroundOp.fraction >= 0.0)
            statusProgress->SetValue(std::min(100.0, 100.0 * backgroundOp.fraction));
        return;
    }
    if (!show) {
        // Stops the gauge's slide timer as well, so a bar nobody can see is
        // not being animated.
        statusProgress->SetIndeterminate(false);
        return;
    }
    // A server that never said how big the file is gives no progress to draw,
    // but the transfer is running and the bar should say so: the gauge slides
    // a block instead, on its own timer, which keeps moving between the byte
    // reports rather than freezing whenever a chunk is in flight.
    if (remoteActivity.bytesTotal == 0) {
        statusProgress->SetIndeterminate(true);
        return;
    }
    statusProgress->SetIndeterminate(false);
    const double percent = 100.0 *
            static_cast<double>(remoteActivity.bytesDone) /
            static_cast<double>(remoteActivity.bytesTotal);
    statusProgress->SetValue(percent < 0.0 ? 0.0 : percent > 100.0 ? 100.0 : percent);
}

bool UltraFilerWindow::IsRemoteDrivePath(const std::string& path) const {
    if (!remoteDrives || !IsRemoteFilerPath(path)) return false;
    RemoteDrive drive;
    return remoteDrives->Find(RemoteFilerAccountId(path), drive);
}

void UltraFilerWindow::UpdateConnectionLogButton() {
    for (const std::unique_ptr<FilerTabState>& tab : tabStates)
        UpdateConnectionLogButton(tab.get());
    UpdateConnectionLogButton(secondPane.get());
}

void UltraFilerWindow::UpdateConnectionLogButton(FilerTabState* display) {
    if (!display || !display->connectionLogButton) return;
    UltraCanvasButton& button = *display->connectionLogButton;
    UltraCanvasBadge* badge = display->connectionLogBadge.get();

    const bool show = display->filer && IsRemoteDrivePath(display->filer->GetPath());
    if (button.IsVisible() != show) button.SetVisible(show);
    if (!show) {
        if (badge && badge->IsVisible()) badge->SetVisible(false);
        return;
    }

    const RemoteConnectionLog& log = remoteDrives->ConnectionLog();
    const std::size_t sessions = log.SessionCount();
    const std::size_t errors = log.ErrorCount();
    // Failures can also leave: the oldest sessions are dropped, and Clear
    // empties the log.
    if (connectionLogSeenErrors > errors) connectionLogSeenErrors = errors;
    const std::size_t unseen = errors - connectionLogSeenErrors;

    std::string tip = Tr("Connection log - every step of the connections to the drives");
    if (sessions > 0) {
        tip += " (" + TrN("{n} connection", "{n} connections", static_cast<long long>(sessions));
        if (errors > 0)
            tip += ", " + TrN("{n} failed", "{n} failed", static_cast<long long>(errors));
        tip += ")";
    }
    if (unseen > 0)
        tip += ". " + TrN("{n} failure not looked at yet - click for the error codes.",
                          "{n} failures not looked at yet - click for the error codes.",
                          static_cast<long long>(unseen));

    // Called for every line a running connection logs, so the button and
    // the badge are only touched when what they say changes.
    if (button.GetTooltip() != tip) {
        const FilerLook look = Look();
        const Color quiet = look.ink;
        const Color alarm = look.danger;
        button.SetIconMaskColor(unseen > 0 ? alarm : quiet);
        button.SetBorder(1.0f, unseen > 0 ? alarm : look.border);
        button.SetTooltip(tip);
        if (badge) badge->SetTooltip(tip);
    }
    if (badge) {
        const int count = static_cast<int>(unseen);
        if (badge->GetCount() != count) badge->SetCount(count);
        if (badge->IsVisible() != (unseen > 0)) {
            // Anchored afresh as it comes up: anchoring places it at the
            // button's corner as the button is now. It follows the button
            // from its own paint, which is a frame too late for the first.
            if (unseen > 0)
                badge->AnchorTo(display->connectionLogButton, BadgeCorner::TopRight, -3, 3);
            badge->SetVisible(unseen > 0);
        }
    }
}

bool UltraFilerWindow::AllowCloseDuringTransfers() {
    if (quitConfirmed || !remoteDrives || !window) return true;
    // Asked already, and not answered yet: the question stays the one on
    // screen.
    if (quitQuestionOpen) return false;
    // A window that is not the last one closes as it always did: the drives
    // work on behind the ones still open.
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (app && !app->ClosingEndsApplication(window.get())) return true;
    const std::vector<RemoteTransfer> transfers = remoteDrives->PendingTransfers();
    if (transfers.empty()) return true;
    AskQuitDuringTransfers(transfers);
    return false;
}

void UltraFilerWindow::AskQuitDuringTransfers(const std::vector<RemoteTransfer>& transfers) {
    std::size_t uploads = 0, running = 0;
    for (const RemoteTransfer& t : transfers) {
        if (t.upload) ++uploads;
        if (t.running) ++running;
    }
    const std::size_t waiting = transfers.size() - running;
    // "An upload is still running", "3 downloads are still waiting",
    // "4 transfers are still running or waiting": a whole sentence per kind
    // and state, the count in the language's plural form.
    std::string question;
    if (transfers.size() == 1) {
        const bool isRunning = running == 1;
        question = uploads
                ? (isRunning ? Tr("An upload is still running — quit anyway?")
                             : Tr("An upload is still waiting — quit anyway?"))
                : (isRunning ? Tr("A download is still running — quit anyway?")
                             : Tr("A download is still waiting — quit anyway?"));
    } else {
        const long long n = static_cast<long long>(transfers.size());
        const int kind = uploads == transfers.size() ? 0 : uploads == 0 ? 1 : 2;
        const int state = waiting == 0 ? 0 : running == 0 ? 1 : 2;
        if (kind == 0)
            question = state == 0 ? TrN("{n} upload is still running — quit anyway?",
                                        "{n} uploads are still running — quit anyway?", n)
                     : state == 1 ? TrN("{n} upload is still waiting — quit anyway?",
                                        "{n} uploads are still waiting — quit anyway?", n)
                                  : TrN("{n} upload is still running or waiting — quit anyway?",
                                        "{n} uploads are still running or waiting — quit anyway?", n);
        else if (kind == 1)
            question = state == 0 ? TrN("{n} download is still running — quit anyway?",
                                        "{n} downloads are still running — quit anyway?", n)
                     : state == 1 ? TrN("{n} download is still waiting — quit anyway?",
                                        "{n} downloads are still waiting — quit anyway?", n)
                                  : TrN("{n} download is still running or waiting — quit anyway?",
                                        "{n} downloads are still running or waiting — quit anyway?", n);
        else
            question = state == 0 ? TrN("{n} transfer is still running — quit anyway?",
                                        "{n} transfers are still running — quit anyway?", n)
                     : state == 1 ? TrN("{n} transfer is still waiting — quit anyway?",
                                        "{n} transfers are still waiting — quit anyway?", n)
                                  : TrN("{n} transfer is still running or waiting — quit anyway?",
                                        "{n} transfers are still running or waiting — quit anyway?", n);
    }

    std::string details;
    for (const RemoteTransfer& t : transfers) {
        if (!t.running) continue;
        details += (t.upload ? TrF("\"{0}\" is being uploaded to {1}.", t.name, t.drive)
                             : TrF("\"{0}\" is being downloaded from {1}.", t.name, t.drive))
                   + "\n";
    }
    if (waiting > 0) {
        details += running ? Tr("Waiting after it: ") : Tr("Waiting: ");
        std::size_t named = 0;
        for (const RemoteTransfer& t : transfers) {
            if (t.running) continue;
            if (named == 3) break;
            details += (named ? ", " : "") + ("\"" + t.name + "\"");
            ++named;
        }
        if (waiting > named)
            details += " " + TrN("and {n} more", "and {n} more",
                                 static_cast<long long>(waiting - named));
        details += ".\n";
    }
    details += running == 0  ? Tr("Quitting drops them before they start.")
             : waiting == 0  ? Tr("Quitting stops it part way: the file does not arrive whole.")
                             : Tr("Quitting stops the one running part way, and drops the rest "
                               "before they start.");
    // An upload to an FTP or SFTP drive leaves what it sent on the server,
    // which UltraFiler removes the next time that drive is used; a file it
    // was replacing is left as it was.
    for (const RemoteTransfer& t : transfers) {
        if (!t.running || !t.cleanedUpIfStopped) continue;
        details += " " + TrF("What was sent is removed from {0} the next time you use it.",
                             t.drive);
        break;
    }

    DialogConfig cfg;
    cfg.title = Tr("Quit UltraFiler?");
    cfg.dialogType = DialogType::Warning;
    cfg.message = question;
    cfg.details = details;
    cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
    cfg.width = 500;
    cfg.height = 200;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) return;   // no dialogs: the window stays, and so do the transfers
    // The safe answer is the one Return gives: UltraFiler stays.
    dialog->AddCustomButton(Tr("Keep UltraFiler open"), DialogResult::Cancel,
                            DialogButtonRole::Default);
    dialog->AddCustomButton(Tr("Quit anyway"), DialogResult::Yes, DialogButtonRole::Destructive);
    dialog->onResult = [this](DialogResult result) {
        quitQuestionOpen = false;
        if (result != DialogResult::Yes) return;
        quitConfirmed = true;
        // The close the question held back, once the dialog has finished
        // closing - not from inside it. Raw `this`: the window outlives the
        // event loop that runs this.
        auto close = [this]() { if (window) window->Close(); };
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(close);
        else close();
    };
    quitQuestionOpen = true;
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
}

void UltraFilerWindow::OpenConnectionLog() {
    if (!remoteDrives) return;
    const std::vector<RemoteLogSession> sessions = remoteDrives->ConnectionLog().Snapshot();
    std::shared_ptr<UltraFilerConnectionLogWindow> logWindow = connectionLogWindow.lock();
    if (logWindow && logWindow->GetState() != WindowState::Closed) {
        logWindow->Update(sessions);
        logWindow->RaiseAndFocus();
    } else {
        logWindow = ShowConnectionLogWindow(sessions, window.get());
        logWindow->SetTabDesign(settings.tabDesign);   // Display > Tab style
        // Raw `this`: the main window outlives the log window's callback -
        // its destructor clears it before going.
        logWindow->onClear = [this]() {
            if (!remoteDrives) return;
            remoteDrives->ConnectionLog().Clear();
            connectionLogSeenErrors = 0;
            UpdateConnectionLogButton();
            RefreshConnectionLogWindow();
        };
        connectionLogWindow = logWindow;
    }
    // Shown now, so no longer news.
    connectionLogSeenErrors = remoteDrives->ConnectionLog().ErrorCount();
    UpdateConnectionLogButton();
}

void UltraFilerWindow::WatchTreeFetch(const std::string& path) {
    treeFetchPath = path;
    UpdateStatusBar();
    if (treeFetchTimer != InvalidTimerId) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    // A quarter of a second: the step and the seconds waited follow the
    // fetch, as the display's own wait does.
    treeFetchTimer = app->StartTimer(250, true, [this](TimerId) {
        const TreeNode* row = folderTree ? folderTree->FindNode(treeFetchPath) : nullptr;
        if (!row || !row->data.loading) {
            treeFetchPath.clear();
            StopTreeFetchTimer();
        }
        UpdateStatusBar();
    });
}

void UltraFilerWindow::StopTreeFetchTimer() {
    if (treeFetchTimer == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(treeFetchTimer);
    treeFetchTimer = InvalidTimerId;
}

std::string UltraFilerWindow::TreeFetchStatus() const {
    if (treeFetchPath.empty() || !remoteDrives || !folderTree) return {};
    const TreeNode* row = folderTree->FindNode(treeFetchPath);
    if (!row || !row->data.loading) return {};
    if (filer && filer->GetPath() == treeFetchPath && !historyShown && !favoritesShown &&
        !computerShown)
        return {};
    return remoteDrives->ListingStatus(treeFetchPath);
}

void UltraFilerWindow::ScheduleConnectionLogRefresh() {
    std::shared_ptr<UltraFilerConnectionLogWindow> logWindow = connectionLogWindow.lock();
    if (!logWindow || logWindow->GetState() == WindowState::Closed) return;
    if (connectionLogRefreshTimer != InvalidTimerId) return;   // one is on its way
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) {
        RefreshConnectionLogWindow();
        return;
    }
    // A connection logs its steps in bursts; a fifth of a second gathers a
    // burst into one refresh of the window, which renders the whole log.
    connectionLogRefreshTimer = app->StartTimer(200, false, [this](TimerId) {
        connectionLogRefreshTimer = InvalidTimerId;
        RefreshConnectionLogWindow();
    });
}

void UltraFilerWindow::RefreshConnectionLogWindow() {
    std::shared_ptr<UltraFilerConnectionLogWindow> logWindow = connectionLogWindow.lock();
    if (!logWindow || logWindow->GetState() == WindowState::Closed || !remoteDrives) return;
    logWindow->Update(remoteDrives->ConnectionLog().Snapshot());
    // A failure that turns up while the window is open is on screen there.
    connectionLogSeenErrors = remoteDrives->ConnectionLog().ErrorCount();
    UpdateConnectionLogButton();
}

void UltraFilerWindow::ShowInfoInStatusBar(UltraCanvasFilerWidget& display) {
    // The display's info bar says what the status bar says - one of them is
    // enough, and the window-wide one also carries the messages. The display
    // keeps working the line out (GetSelectionInfo) and says when it grew.
    display.SetSelectionInfoVisible(false);
    display.SetInfoBarMenuItemVisible(false);
    display.onSelectionInfoChanged = [this]() { UpdateStatusBar(); };
}

void UltraFilerWindow::UpdateStatusBar() {
    if (!statusLabel || !statusInfoLabel) return;
    UpdateRemoteProgressBar();
    // Two halves. The left says what the window shows and is always there;
    // the right says what is happening - a drive at work, a note on what just
    // ended, an error - and stays until the next update replaces it.
    std::string info;        // markup
    std::string selection;   // "1 of 404 selected"
    std::string note;
    bool noteIsError = false;
    auto addNote = [&note](const std::string& part) {
        if (part.empty()) return;
        if (!note.empty()) note += "    |    ";
        note += part;
    };

    // The drive's folder on show being fetched or updated: what it waits for
    // ("Waiting for Studio FTP - 1 request ahead", "Reading /up from Studio
    // FTP - Command: LIST - 3 s"). The display only slides a bar along its
    // foot; the words are said here.
    const bool folderShown = filer && !historyShown && !favoritesShown && !computerShown;
    const std::string pending = folderShown ? filer->GetListingPendingStatus() : std::string();
    // A drive is busy whatever the window happens to be showing - the History
    // view, the Computer page, another tab - so it leads the right half. What
    // a server is doing is the one thing in this window the user cannot see
    // for themselves. The folder's own wait goes after it, unless the drive is
    // busy reading a folder - most likely that one, said already.
    // A drive's folder the user expanded in the tree, still being fetched:
    // what it waits for - said like the drive's activity, since a folder
    // read ahead has none of its own to report.
    const std::string treeWait = TreeFetchStatus();
    bool pendingSaid = false;
    // An operation the user sent to the background leads: it is the one thing
    // running that has no window of its own.
    addNote(DescribeBackgroundOperation());
    if (const std::string activity = DescribeRemoteActivity(); !activity.empty()) {
        addNote(activity);
        if (remoteActivity.kind != RemoteActivity::Kind::Listing) {
            addNote(pending);
            addNote(treeWait);
        }
        pendingSaid = true;
    } else if (!treeWait.empty()) {
        addNote(treeWait);
    } else if (!remoteDropNote.empty()) {
        // What a drop onto a drive could not send. Held until the next drop
        // or the next folder.
        addNote(remoteDropNote);
    } else if (!transferNote.empty()) {
        // A copy or move that just ended: its refresh would otherwise replace
        // the confirmation the moment it is written.
        addNote(transferNote);
    } else if (!remotePreviewNote.empty()) {
        addNote(remotePreviewNote);
    }

    if (historyShown || favoritesShown) {
        const UltraCanvasTabbedContainer* tabs = historyShown ? historyTabs.get()
                                                              : favoritesTabs.get();
        const int index = tabs ? tabs->GetActiveTab() : -1;
        std::string title = historyShown ? Tr("History") : Tr("Favorites");
        if (index >= 0 && index < HistoryTabCount)
            title += " - " + HistoryTabTitle(index);
        const UltraCanvasFilerWidget* shown = historyShown ? ActiveHistoryFiler()
                                                           : ActiveFavoritesFiler();
        info = StatusInfoMarkup(title, shown ? DescribeFilerContent(shown) : std::string());
    } else if (computerShown) {
        // The drives in one line: how many, and how much is free of how much
        // in total over the ones whose sizes are known.
        std::string text = TrN("{n} drive", "{n} drives",
                               static_cast<long long>(computerDriveCards.size()));
        VolumeSpace sum;
        for (const ComputerDriveCard& card : computerDriveCards) {
            auto it = volumeSpaces.find(card.path);
            if (it == volumeSpaces.end() || !it->second.known) continue;
            sum.known = true;
            sum.totalBytes += it->second.totalBytes;
            sum.freeBytes  += it->second.freeBytes;
        }
        if (sum.known)
            text += ", " + TrF("{0} free of {1} in total", VolumeBytesText(sum.freeBytes),
                               VolumeBytesText(sum.totalBytes));
        if (computerFolders)
            text += "  ·  " + DescribeFilerContent(computerFolders.get());
        info = StatusInfoMarkup(Tr("Computer"), text);
    } else if (filer) {
        // A folder on a drive that could not be listed: the reason stays on
        // the status line, with where to read the rest, rather than giving
        // way to "0 items" the moment the drive falls idle.
        if (remoteDrives && IsRemoteFilerPath(filer->GetPath())) {
            if (const std::string error = remoteDrives->ListingError(filer->GetPath());
                !error.empty()) {
                addNote(TrF("Error: {0}", error) + "  -  " +
                        Tr("every step and the error codes are in the "
                           "connection log (the network button at the bottom left)"));
                noteIsError = true;
            }
        }
        // The display's own line: the selected entry in full, the selection's
        // counts and sizes, or the folder summary.
        std::string primary, secondary;
        filer->GetSelectionInfo(primary, secondary);
        const size_t total = filer->GetEntries().size();
        const size_t picked = filer->GetSelectionIndices().size();
        if (picked > 1) {
            // "3 items selected" says the count; "of 404" keeps the folder's.
            primary = TrF("{0} of {1} selected", picked, total);
        } else if (picked == 1) {
            selection = TrF("{0} of {1} selected", picked, total);
        }
        // A live filter changes what the counts describe - say so.
        if (!filer->GetNameFilter().empty())
            secondary += (secondary.empty() ? "" : "  ·  ") +
                         TrF("filtered by \"{0}\"", filer->GetNameFilter());
        info = StatusInfoMarkup(primary, secondary);
        // What it shows is being fetched (again).
        if (!pending.empty() && !pendingSaid)
            addNote(filer->GetEntries().empty() ? pending : TrF("updating: {0}", pending));
        // What the sub-folder scan is doing (or found), so the counts are not
        // the only thing said about a display the search is still filling.
        addNote(searchStatus);
    }

    statusInfoLabel->SetText(info);
    if (statusSelectionLabel) statusSelectionLabel->SetText(selection);
    statusNoteIsError = noteIsError;
    statusLabel->SetTextColor(noteIsError ? Look().danger : Look().inkMuted);
    statusLabel->SetText(note);
}

void UltraFilerWindow::UpdateWindowTitle() {
    if (!window) return;
    std::string title = "UltraFiler " ULTRAFILER_VERSION;
    if (historyShown) {
        title += " - " + Tr("History");
    } else if (favoritesShown) {
        title += " - " + Tr("Favorites");
    } else if (computerShown) {
        title += " - " + Tr("Computer");
    } else if (filer && !filer->GetPath().empty()) {
        title += " - " + filer->GetPath();
    }
    window->SetWindowTitle(title);
}

UltraCanvasFilerWidget* UltraFilerWindow::PreviewSourceFiler() const {
    if (favoritesShown) return ActiveFavoritesFiler();
    if (historyShown) return ActiveHistoryFiler();
    return filer.get();
}

const FilerEntry* UltraFilerWindow::SingleSelectedEntry() const {
    const UltraCanvasFilerWidget* source = PreviewSourceFiler();
    if (!source) return nullptr;
    const std::vector<size_t>& sel = source->GetSelectionIndices();
    if (sel.size() != 1) return nullptr;
    const std::vector<FilerEntry>& entries = source->GetEntries();
    if (sel.front() >= entries.size()) return nullptr;
    return &entries[sel.front()];
}

bool UltraFilerWindow::SelectionChangedWithCtrl() {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return false;
    // The event being handled, not the remembered key state: a selection
    // changed by a rescan or a timer has no input event of its own, and the
    // last one may be a Ctrl click long finished. Of the Ctrl keys only
    // Ctrl+A selects - Ctrl+D / Ctrl+F select the copy or the new folder they
    // make, which the pane should show.
    const UCEvent& ev = app->GetCurrentEvent();
    if (!ev.ctrl) return false;
    return ev.IsMouseEvent() ||
           (ev.type == UCEventType::KeyDown && ev.virtualKey == UCKeys::A);
}

void UltraFilerWindow::SetPreviewEnabled(bool enabled) {
    if (enabled == previewEnabled) return;
    previewEnabled = enabled;
    StyleToggleButton(previewButton, previewEnabled);
    ApplyPreviewSelectionPolicy();
    UpdatePreviewPane();
}

void UltraFilerWindow::ApplyPreviewSelectionPolicy() {
    for (FilerTabState* state : FolderDisplayStates())
        if (state->filer) state->filer->SetSelectNextAfterDelete(previewEnabled);
    for (const auto& pages : {&historyFilers, &favoritesFilers})
        for (const auto& page : *pages)
            if (page) page->SetSelectNextAfterDelete(previewEnabled);
}

void UltraFilerWindow::ArmFolderPreviewTimer(const std::string& folderPath) {
    if (pendingFolderPreviewPath == folderPath &&
        folderPreviewDelayTimer != InvalidTimerId) {
        return;   // already waiting for exactly this folder
    }
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) {
        // No timer source: show at once rather than never. The re-entry
        // proceeds because the folder is marked ready.
        folderPreviewReadyPath = folderPath;
        UpdatePreviewPane();
        return;
    }
    if (folderPreviewDelayTimer != InvalidTimerId)
        app->StopTimer(folderPreviewDelayTimer);
    pendingFolderPreviewPath = folderPath;
    folderPreviewDelayTimer = app->StartTimer(kFolderPreviewClickDelayMs, false,
            [this](TimerId) {
        folderPreviewDelayTimer = InvalidTimerId;
        const std::string path = pendingFolderPreviewPath;
        pendingFolderPreviewPath.clear();
        // Show only while the folder is STILL the single selection — a
        // double-click opened it (or the selection moved on) meanwhile.
        const FilerEntry* e = SingleSelectedEntry();
        if (!previewEnabled || !e || !e->isDirectory || e->path != path) return;
        folderPreviewReadyPath = path;
        UpdatePreviewPane();
    });
}

void UltraFilerWindow::CancelFolderPreviewTimer() {
    pendingFolderPreviewPath.clear();
    if (folderPreviewDelayTimer == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance())
        app->StopTimer(folderPreviewDelayTimer);
    folderPreviewDelayTimer = InvalidTimerId;
}

bool UltraFilerWindow::PreviewZooms() const {
    return previewShown && !previewShowsFolder && preview &&
           preview->GetAvailableTools().zoom;
}

bool UltraFilerWindow::PreviewHasKeyboard() const {
    if (!window || !preview) return false;
    // The viewer itself, or the view inside it that the click focused.
    for (const UltraCanvasUIElement* e = window->GetFocusedElement(); e;
         e = e->GetParentContainer()) {
        if (e == preview.get()) return true;
    }
    return false;
}

void UltraFilerWindow::OpenPreviewFile(const std::string& path, bool asCopy) {
    CancelPreviewReloadTimer();
    // Stamped before the viewer reads the file, so a save that lands while
    // it opens is a change the next rescan reopens for, not one it misses.
    previewOpenedPath = path;
    previewOpenedAsCopy = asCopy;
    previewOpenedStamp = StampFile(path);
    previewOpenedAt = std::chrono::steady_clock::now();
    previewChangeStamp = FileStamp{};
    // Opened after the pane has drawn its loading ring and the file's name,
    // so selecting a large file never leaves the previous one standing in for
    // it, and keys pressed meanwhile replace it rather than queue behind it.
    if (asCopy) preview->SetFilesWhenShown({path});
    else        preview->OpenFileWhenShown(path);
}

std::string UltraFilerWindow::PreviewPanePath() const {
    if (!preview) return std::string();
    return preview->IsLoading() ? preview->GetLoadingPath() : preview->GetCurrentPath();
}

void UltraFilerWindow::ReloadChangedPreview() {
    // The pane moved on - to another file, to a folder, or folded away -
    // and has nothing of this file left to bring up to date.
    if (!preview || previewOpenedPath.empty() || !previewShown ||
        previewShowsFolder || PreviewPanePath() != previewOpenedPath) {
        CancelPreviewReloadTimer();
        return;
    }
    const FileStamp now = StampFile(previewOpenedPath);
    // Unchanged (or changed back), or gone: nothing to reopen. A file that
    // was deleted or moved is the rescan's to handle - it moves or clears the
    // selection - and reopening it would only show an error in the pane.
    if (!now.valid || now == previewOpenedStamp) {
        CancelPreviewReloadTimer();
        return;
    }
    // A video or sound is reopened only once its file has settled and it is
    // not playing. Reopening one starts it from the beginning - playing,
    // under the default Autoplay - so reopening a video that is still
    // downloading would restart it on every pause; one being watched is left
    // alone until it is paused or ends. The timer looks again meanwhile.
    const MediaKind kind = UltraCanvasMediaViewer::ClassifyFile(previewOpenedPath);
    if (kind == MediaKind::Video || kind == MediaKind::Audio) {
        const auto clock = std::chrono::steady_clock::now();
        if (now != previewChangeStamp) {
            previewChangeStamp = now;          // still being written
            previewChangeSeenAt = clock;
        }
        const bool settled = clock - previewChangeSeenAt >=
                             std::chrono::milliseconds(kPreviewReloadIntervalMs);
        if (!settled || preview->IsPlayingMedia()) {
            ArmPreviewReloadTimer(kPreviewReloadIntervalMs);
            return;
        }
        OpenPreviewFile(previewOpenedPath, previewOpenedAsCopy);
        return;
    }
    // A file written continuously is reopened at most once per interval;
    // the timer applies whatever the last write left.
    const auto sinceOpened = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - previewOpenedAt).count();
    if (sinceOpened < static_cast<long long>(kPreviewReloadIntervalMs)) {
        ArmPreviewReloadTimer(static_cast<unsigned int>(
                kPreviewReloadIntervalMs - sinceOpened));
        return;
    }
    OpenPreviewFile(previewOpenedPath, previewOpenedAsCopy);
}

void UltraFilerWindow::ArmPreviewReloadTimer(unsigned int delayMs) {
    if (previewReloadTimer != InvalidTimerId) return;   // one is already due
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    previewReloadTimer = app->StartTimer(std::max(delayMs, 50u), false,
            [this](TimerId) {
        previewReloadTimer = InvalidTimerId;
        ReloadChangedPreview();
    });
}

void UltraFilerWindow::WireTransferNotice(UltraCanvasFilerWidget* target) {
    if (!target) return;
    target->onTransferFinished = [this](const FilerTransferResult& result) {
        ShowTransferNote(result.message);
    };
    target->onDeleteFinished = [this](const FilerDeleteResult& result) {
        ShowTransferNote(result.message);
    };
    target->onBackgroundProgress = [this, target](const FilerBackgroundProgress& progress) {
        ShowBackgroundProgress(target, progress);
    };
    // Ctrl+C / Ctrl+X give no sign of their own beyond the cut ghosting: the
    // status line says what is now on the clipboard.
    target->onClipboardSet = [this](const std::vector<FilerEntry>& entries, bool cut) {
        ShowTransferNote(ClipboardNote(entries, cut));
    };
}

std::string UltraFilerWindow::ClipboardNote(const std::vector<FilerEntry>& entries, bool cut) {
    if (entries.empty()) return {};
    if (entries.size() == 1)
        return cut ? TrF("\"{0}\" cut - paste it where it should go", entries.front().name)
                   : TrF("\"{0}\" copied to the clipboard", entries.front().name);
    const long long n = static_cast<long long>(entries.size());
    return cut ? TrN("{n} item cut - paste them where they should go",
                     "{n} items cut - paste them where they should go", n)
               : TrN("{n} item copied to the clipboard", "{n} items copied to the clipboard", n);
}

void UltraFilerWindow::ShowBackgroundProgress(UltraCanvasFilerWidget* source,
                                              const FilerBackgroundProgress& progress) {
    if (!progress.active) {
        // Only the operation on show lets go of the bar.
        if (source != backgroundOpSource) return;
        backgroundOp = FilerBackgroundProgress();
        backgroundOpSource = nullptr;
        UpdateStatusBar();
        return;
    }
    const bool fresh = !backgroundOp.active || source != backgroundOpSource;
    backgroundOp = progress;
    backgroundOpSource = source;
    // The bar follows every tick; the words - and the rest of the status
    // line they are composed with - at most four times a second.
    const auto now = std::chrono::steady_clock::now();
    if (fresh || now - backgroundNoteAt >= std::chrono::milliseconds(250)) {
        backgroundNoteAt = now;
        UpdateStatusBar();
    } else {
        UpdateRemoteProgressBar();
    }
}

std::string UltraFilerWindow::DescribeBackgroundOperation() const {
    if (!backgroundOp.active) return {};
    // "Copying ULTRA OS → Projekte · 42 %", "Deleting Fotos · 1,204 items"
    std::string text = backgroundOp.title;
    if (!backgroundOp.from.empty()) {
        text += " " + backgroundOp.from;
        if (!backgroundOp.to.empty()) text += " \u2192 " + backgroundOp.to;
    }
    if (backgroundOp.fraction >= 0.0)
        text += "  \u00b7  " + std::to_string(static_cast<int>(backgroundOp.fraction * 100.0 + 0.5)) + " %";
    else if (backgroundOp.figures.doneItems > 0)
        text += "  \u00b7  " + TrF("{0} items", std::to_string(backgroundOp.figures.doneItems));
    if (backgroundOp.paused) text += "  \u00b7  " + Tr("Paused");
    return text;
}

void UltraFilerWindow::ShowTransferNote(const std::string& message) {
    ClearTransferNote();
    if (message.empty()) return;
    transferNote = message;
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        transferNoteTimer = app->StartTimer(kTransferNoteMs, false, [this](TimerId) {
            transferNoteTimer = InvalidTimerId;
            transferNote.clear();
            UpdateStatusBar();
        });
    }
    UpdateStatusBar();
}

void UltraFilerWindow::ClearTransferNote() {
    if (transferNoteTimer != InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance())
            app->StopTimer(transferNoteTimer);
        transferNoteTimer = InvalidTimerId;
    }
    transferNote.clear();
}

void UltraFilerWindow::CancelPreviewReloadTimer() {
    if (previewReloadTimer == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance())
        app->StopTimer(previewReloadTimer);
    previewReloadTimer = InvalidTimerId;
}

void UltraFilerWindow::AttachFolderPreview() {
    if (!previewPane || !folderPreview) return;
    previewPane->AddChild(folderPreview);
    // Added after it, so it is the later sibling and (with its z-index) both
    // renders over the preview and is hit before it.
    if (folderPreviewPromoteButton)
        previewPane->AddChild(folderPreviewPromoteButton);
    CatchUpTheme(folderPreview);
    CatchUpTheme(folderPreviewPromoteButton);
}

void UltraFilerWindow::DetachFolderPreview() {
    if (!previewPane || !folderPreview) return;
    if (folderPreviewPromoteButton)
        previewPane->RemoveChild(folderPreviewPromoteButton);
    previewPane->RemoveChild(folderPreview);
}

void UltraFilerWindow::PromoteFolderPreview() {
    if (!folderPreview) return;
    // Whatever the pane shows NOW - the folder that was clicked, or the
    // subfolder entered inside the pane since.
    const std::string path = folderPreview->GetPath();
    if (path.empty()) return;
    // The click takes the button off the screen with it, so nothing is left
    // to send the tooltip a mouse-leave: it would hang over the folder
    // display until the pointer moved again.
    UltraCanvasTooltipManager::HideTooltipImmediately();
    NavigateTo(path);
    // Entering the folder clears the file display's selection, so the pane
    // folds away by itself (HandlePathChanged -> UpdatePreviewPane). It does
    // not when the display already stood in that folder, which NavigateTo
    // answers with nothing - fold it away here so the button always does
    // something visible.
    if (previewShown && filer && filer->GetPath() == path) {
        folderPreviewReadyPath.clear();
        if (!filer->GetSelectionIndices().empty()) filer->ClearSelection();
        UpdatePreviewPane();
    }
}

bool UltraFilerWindow::OpenFolderFromPreview(const FilerEntry& entry) {
    if (!filer || !folderPreview || !previewShown || !previewShowsFolder) return false;
    // A folder selected in the folder display is what the pane previews; an
    // archive selected there is not, so the pane could not follow it - it
    // is browsed in the pane, as before.
    if (!entry.isDirectory || entry.path.empty()) return false;
    // Copies: the navigation below re-lists both displays, and `entry` is
    // the pane's.
    const std::string parent = folderPreview->GetPath();
    const std::string opened = entry.path;
    if (parent.empty() || parent == opened) return false;

    pendingPreviewStepParent.clear();
    pendingPreviewStepFolder.clear();
    CancelFolderPreviewTimer();

    // The folder display one level down - Back / Forward, the path bar and
    // the folder tree follow it (HandlePathChanged) - and the opened folder
    // selected in it. The pane is left alone meanwhile.
    previewStepInProgress = true;
    NavigateTo(parent);
    const bool arrived = filer && filer->GetPath() == parent;
    const bool selected = arrived && filer->SelectPath(opened);
    previewStepInProgress = false;

    if (!arrived) {
        // The display went elsewhere (or nowhere): the pane shows whatever
        // is selected there now, and enters the folder itself.
        UpdatePreviewPane();
        return false;
    }
    // The tree has selected the folder the display moved to. Elsewhere it
    // leaves its scroll position to the user, who navigates in the display
    // and sees it move; this step was made in the pane, and a tree whose
    // selected row is out of view would look as though it had not followed.
    if (folderTree && TreeFollowsActiveDisplay())
        folderTree->ScrollTo(folderTree->FindNode(parent));
    if (selected) {
        // This IS the double-click, so the wait that keeps a double-click
        // in the folder display from flashing a preview does not apply: the
        // pane moves on to the opened folder at once.
        folderPreviewReadyPath = opened;
        UpdatePreviewPane();
        return true;
    }
    // The display does not list the folder yet: a drive's folder arrives
    // later, and the pane has nothing selected to show until it does. The
    // selection is made when the listing is in (FinishPendingPreviewStep).
    pendingPreviewStepParent = parent;
    pendingPreviewStepFolder = opened;
    UpdatePreviewPane();
    FinishPendingPreviewStep();   // the listing may be complete after all
    return true;
}

void UltraFilerWindow::FinishPendingPreviewStep() {
    if (pendingPreviewStepFolder.empty() || previewStepInProgress) return;
    // Taken off the books first: the selection made below reports itself
    // (onSelectionChanged), and nothing it starts may find the step still
    // owed.
    const std::string parent = std::move(pendingPreviewStepParent);
    const std::string opened = std::move(pendingPreviewStepFolder);
    pendingPreviewStepParent.clear();
    pendingPreviewStepFolder.clear();
    // The display moved on, or something was chosen in it meanwhile: the
    // step is the user's no longer.
    if (!filer || filer->GetPath() != parent || !filer->GetSelectionIndices().empty())
        return;
    // Ready before the selection is made: the selection is what brings the
    // pane up (onSelectionChanged -> UpdatePreviewPane), and it does so
    // without the double-click wait.
    folderPreviewReadyPath = opened;
    if (filer->SelectPath(opened)) return;
    folderPreviewReadyPath.clear();
    // Not listed. Fetched, and the folder is not in it: nothing to wait
    // for. Still being fetched: the next listing comes back here.
    if (filer->GetListingPendingStatus().empty()) return;
    pendingPreviewStepParent = parent;
    pendingPreviewStepFolder = opened;
}

void UltraFilerWindow::ShowFileSelected(const std::string& file) {
    pendingShownFile = file;
    FinishPendingShownFile();
}

void UltraFilerWindow::FinishPendingShownFile() {
    if (pendingShownFile.empty()) return;
    // Taken off the books first: the selection reports itself, as in
    // FinishPendingPreviewStep.
    const std::string waited = std::move(pendingShownFile);
    pendingShownFile.clear();
    const fs::path file = PathFromUtf8(waited);
    if (!filer || (PathFromUtf8(filer->GetPath()) / "").lexically_normal() !=
                  (file.parent_path() / "").lexically_normal()) return;
    const std::string name = PathToUtf8(file.filename());
    for (const FilerEntry& entry : filer->GetEntries()) {
        if (entry.name != name) continue;
        const std::string path = entry.path;   // a copy: the selection may list the folder again
        filer->SelectPath(path);
        return;
    }
    if (!filer->GetListingPendingStatus().empty()) pendingShownFile = waited;
}

UltraCanvasSplitPane* UltraFilerWindow::PreviewHostSplit() const {
    if (previewPane) {
        for (UltraCanvasSplitPane* host : {favoritesSplit.get(), historySplit.get(),
                                           rightSplit.get(), split.get()})
            if (host && host->GetPaneIndex(previewPane.get()) >= 0) return host;
    }
    if (favoritesShown && favoritesSplit) return favoritesSplit.get();
    if (historyShown && historySplit) return historySplit.get();
    if (splitViewShown && rightSplit) return rightSplit.get();
    return split.get();
}

void UltraFilerWindow::QueuePreviewUpdate() {
    if (previewUpdateQueued) return;
    UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { UpdatePreviewPane(); return; }
    previewUpdateQueued = true;
    auto alive = probeAlive;
    app->PostToUIThread([this, alive]() {
        if (!alive->load()) return;   // window destroyed meanwhile
        previewUpdateQueued = false;
        UpdatePreviewPane();
    });
}

void UltraFilerWindow::UpdatePreviewPane() {
    if (!split || !preview || !folderPreview) return;
    // A folder opened in the pane is moving the folder display: the pane is
    // brought up to date once, when that is done (OpenFolderFromPreview).
    if (previewStepInProgress) return;
    // What the selection calls for: a single media file fills the pane with
    // the media viewer, a single folder with the folder preview filer
    // (showing that folder's content), anything else folds the pane away.
    std::string mediaPath;
    std::string folderPath;
    // A file on a drive is shown from a local copy, so the viewer is given
    // just that one file: browsing the copy's folder would find nothing
    // else, and the drive's other files are not on this disk.
    bool mediaIsRemoteCopy = false;
    std::string previewNote;
    // The Computer page has no selection to preview: the pane folds away
    // while it is shown (the History or Favorites view may be up in front of
    // it).
    if (previewEnabled && (historyShown || favoritesShown || !computerShown)) {
        if (const FilerEntry* e = SingleSelectedEntry(); e && !e->unavailable) {
            if (e->isDirectory) folderPath = e->path;
            else if (CanShowInDetailView(*e))
                mediaPath = e->path;
        }
    }
    // A favorite whose drive is away has nothing to preview: the status line
    // says why the pane stays shut.
    if (const FilerEntry* e = SingleSelectedEntry(); e && e->unavailable)
        previewNote = PinIsAwayNote(e->path);
    // The file whose failure was put in a dialog stays the one asked about
    // only while it stays selected: choosing it again asks again.
    if (const FilerEntry* e = SingleSelectedEntry(); !e || e->path != remoteFileAlertPath)
        remoteFileAlertPath.clear();
    if (!mediaPath.empty() && IsRemoteFilerPath(mediaPath)) {
        // The viewer reads files, and this one is on a server: ask for the
        // local copy. Ready shows it; anything else shows nothing yet, and
        // onPreviewCopyReady comes back here once the copy is in.
        const FilerEntry* e = SingleSelectedEntry();
        std::string copy, why;
        RemoteFailure failure = RemoteFailure::NoFailure;
        const auto state = remoteDrives && e
                ? remoteDrives->RequestPreviewCopy(*e, copy, why, &failure)
                : UltraFilerRemoteDrives::PreviewCopy::Failed;
        const std::string name = RemoteFilerName(mediaPath);
        const std::string remoteFile = mediaPath;
        mediaPath.clear();
        switch (state) {
            case UltraFilerRemoteDrives::PreviewCopy::Ready:
                mediaPath = copy;
                mediaIsRemoteCopy = true;
                break;
            case UltraFilerRemoteDrives::PreviewCopy::Pending:
                // The status line already says the file is downloading. A
                // pane still showing the previous file would show the wrong
                // picture under this name, so it is emptied and kept rather
                // than folded away and reopened a moment later.
                if (previewShown && !previewShowsFolder && preview) {
                    preview->CloseFile();
                    if (remotePreviewNote != previewNote) {
                        remotePreviewNote = previewNote;
                        UpdateStatusBar();
                    }
                    return;
                }
                break;
            case UltraFilerRemoteDrives::PreviewCopy::TooLarge:
                previewNote = TrF("No preview of {0} - it is too large to fetch just to look at; "
                                  "copy it to this computer to open it", name);
                break;
            case UltraFilerRemoteDrives::PreviewCopy::Failed:
                previewNote = why.empty() ? TrF("No preview of {0}", name)
                                          : TrF("No preview of {0}: {1}", name, why);
                // A file deleted on the drive since its folder was listed, a
                // refused sign-in, a refusal: not something to leave on the
                // status line, where a click that did nothing goes unread.
                // The network or a busy service, which may answer the next
                // time, stays there.
                ShowRemoteFileError(remoteFile, why, failure);
                break;
        }
    }
    if (!mediaPath.empty() && !mediaIsRemoteCopy && FolderAccess::NeedsDownload(mediaPath)) {
        // A file iCloud (or another provider) keeps elsewhere and has not put
        // on the device: the viewer downloads it under its loading ring and
        // shows it when it is here (onFileDownloaded lists it again). Only
        // what a drive's file is fetched for, though - a picture, a drawing,
        // a PDF or a model, up to the size a drive's preview fetches. A film,
        // a book or a larger file is not downloaded just because it is
        // selected; opening it does that (FetchBeforeOpening).
        const FilerEntry* e = SingleSelectedEntry();
        if (!e || !IsRemotePreviewKind(mediaPath) || e->size > kRemotePreviewMaxBytes) {
            previewNote = TrF("No preview of {0} - it is not on this device; open it to download it",
                              PathToUtf8(PathFromUtf8(mediaPath).filename()));
            mediaPath.clear();
        }
    }
    if (remotePreviewNote != previewNote) {
        remotePreviewNote = previewNote;
        UpdateStatusBar();
    }
    const bool wantFolder = !folderPath.empty();
    if (wantFolder) {
        const bool alreadyShown = previewShown && previewShowsFolder &&
                                  folderPreview->GetPath() == folderPath;
        if (!alreadyShown && folderPath != folderPreviewReadyPath) {
            // This may be the first click of a double-click that OPENS the
            // folder: wait out the double-click interval before scanning the
            // folder into the pane. The pane keeps whatever it shows
            // meanwhile; the timer's firing comes back here with the folder
            // marked ready (see ArmFolderPreviewTimer).
            ArmFolderPreviewTimer(folderPath);
            return;
        }
    } else {
        // The selection moved off the folder — a pending or elapsed delay
        // belongs to something no longer selected.
        CancelFolderPreviewTimer();
        folderPreviewReadyPath.clear();
    }
    if (wantFolder || !mediaPath.empty()) {
        // Where the pane is, or goes: beside the display it previews.
        UltraCanvasSplitPane* const host = PreviewHostSplit();
        UltraCanvasFilerWidget* const source = PreviewSourceFiler();
        if (!previewShown) {
            // Opened by a click, which may be the first of two.
            auto* app = UltraCanvasApplication::GetInstance();
            const FilerEntry* clicked = SingleSelectedEntry();
            previewClickPath.clear();
            if (app && clicked && (app->GetCurrentEvent().type == UCEventType::MouseDown ||
                                   app->GetCurrentEvent().type == UCEventType::MouseUp)) {
                previewClickPath = clicked->path;
                previewClickAt = app->GetCurrentEvent().pointerWindow;
                previewClickTime = std::chrono::steady_clock::now();
            }
        }
        if (!previewShown && host == rightSplit.get()) {
            // The split view: under the right-hand pane's path bar, beside
            // its display. That pane grows by the preview's width and the two
            // displays stay equal (BalanceSplitPanes).
            previewShown = true;
            previewShowsFolder = wantFolder;
            previewPane = rightSplit->AddPane(1.0);
            rightSplit->SetPaneMinSize(rightSplit->PaneCount() - 1, kPreviewMinWidth);
            previewPane->layout.SetFlexColumn()
                               .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            if (wantFolder) AttachFolderPreview();
            else            { previewPane->AddChild(preview); CatchUpTheme(preview); }
            ApplySplitPaneMinSizes();
            BalanceSplitPanes();
            if (source) source->EnsureSelectionVisible();
        } else if (!previewShown) {
            // Pane sizing is weight-proportional, so plain AddPane would
            // shrink every pane — visibly moving the tree | filer splitter.
            // Capture the arranged widths first and hand the preview its
            // width from the folder display beside it only; the tree keeps
            // its position.
            std::vector<int> sizes;
            bool arranged = true;
            for (size_t i = 0; i < host->PaneCount(); ++i) {
                int w = static_cast<int>(host->GetPane(i)->GetWidth());
                // The tree's pane just put back (the split view went off).
                if (w <= 0) w = host->GetPaneFixedSize(i);
                if (w <= 0) arranged = false;
                sizes.push_back(w);
            }

            previewShown = true;
            previewShowsFolder = wantFolder;
            previewPane = host->AddPane(1.4);
            host->SetPaneMinSize(host->PaneCount() - 1, kPreviewMinWidth);
            previewPane->layout.SetFlexColumn()
                               .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            if (wantFolder) AttachFolderPreview();
            else            { previewPane->AddChild(preview); CatchUpTheme(preview); }

            if (arranged && !sizes.empty()) {
                // The new split line takes its thickness from the donors
                // too, so the sizes sum to exactly the available axis. The
                // donors are the weighted panes - the display - each giving
                // in proportion to its width; the tree pane is fixed and
                // keeps what it has.
                const int line = host->EffectiveSplitterThickness();
                std::vector<size_t> donors;
                int donorSum = 0, donorMin = 0;
                for (size_t i = 0; i < sizes.size(); ++i) {
                    if (host->GetPaneFixedSize(i) > 0) continue;
                    donors.push_back(i);
                    donorSum += sizes[i];
                    donorMin += FolderPaneMinWidth(host->GetPane(i).get());
                }
                // A view just switched back to has not been laid out since the
                // pane was last taken down beside it: the display still has
                // the width it had next to that pane. What it will have is
                // what the split leaves it.
                int room = static_cast<int>(host->GetWidth()) -
                           line * static_cast<int>(sizes.size() - 1);
                for (size_t i = 0; i < sizes.size(); ++i)
                    if (host->GetPaneFixedSize(i) > 0) room -= sizes[i];
                if (room > 0 && donorSum > 0 && room != donorSum) {
                    TakeFromPanes(sizes, donors, donorSum - room);
                    donorSum = room;
                }
                int previewW = previewPaneWidth > 0
                        ? previewPaneWidth
                        : static_cast<int>(std::lround(donorSum * 1.4 / 4.1));
                previewW = std::max(previewW, kPreviewMinWidth);
                previewW = std::min(previewW, donorSum - line - donorMin);
                if (previewW >= kPreviewMinWidth && donorSum > 0) {
                    TakeFromPanes(sizes, donors, line + previewW);
                    sizes.push_back(previewW);
                    host->SetPaneSizes(sizes);
                }
                // else: too narrow for both minimums - let the weight
                // distribution and the min-size clamps sort it out.
            }
            // The narrowed folder display may now cut off the selected file
            // (the preview covers its spot) - keep it scrolled into view.
            if (source) source->EnsureSelectionVisible();
        } else if (previewShowsFolder != wantFolder) {
            // The pane is up but holds the wrong content — the selection
            // moved between a file and a folder. Swap the child; the pane
            // (and the width the user dragged it to) stays.
            if (wantFolder) {
                preview->CloseFile();
                previewPane->RemoveChild(preview);
                AttachFolderPreview();
            } else {
                DetachFolderPreview();
                previewPane->AddChild(preview);
                CatchUpTheme(preview);
            }
            previewShowsFolder = wantFolder;
        }
        if (wantFolder) {
            // SetPath rescans unconditionally, so only a real change goes
            // through it (the folder watch keeps an unchanged one fresh).
            if (folderPreview->GetPath() != folderPath)
                folderPreview->SetPath(folderPath);
        } else {
            if (PreviewPanePath() != mediaPath)
                OpenPreviewFile(mediaPath, mediaIsRemoteCopy);
            else
                ReloadChangedPreview();   // same file - changed since?
        }
    } else if (previewShown) {
        // Nothing to preview - give the folder display the whole width.
        ClosePreviewPane();
    }
}

void UltraFilerWindow::ClosePreviewPane() {
    if (!previewShown || !previewPane) return;
    previewShown = false;
    UltraCanvasSplitPane* const host = PreviewHostSplit();
    const bool inRightPane = host == rightSplit.get();
    std::vector<int> sizes;
    bool arranged = !inRightPane;
    if (!inRightPane) {
        for (size_t i = 0; i + 1 < host->PaneCount(); ++i) {
            const int w = static_cast<int>(host->GetPane(i)->GetWidth());
            if (w <= 0) arranged = false;
            sizes.push_back(w);
        }
    }
    const int prevW  = static_cast<int>(previewPane->GetWidth());
    if (prevW > 0) previewPaneWidth = prevW;   // restored on reopen
    if (previewShowsFolder) {
        DetachFolderPreview();
        previewShowsFolder = false;
    } else {
        // Let go of the file, not just of the playback: a document engine
        // that still holds the previewed file open blocks moving, renaming
        // or deleting it (on Windows an open handle refuses the rename
        // outright).
        preview->CloseFile();
        previewPane->RemoveChild(preview);
    }
    if (inRightPane) {
        // Under the right-hand path bar: that pane gives the width back and
        // the two displays are put back to halves.
        rightSplit->RemovePane(previewPane.get());
        previewPane.reset();
        ApplySplitPaneMinSizes();
        BalanceSplitPanes();
        return;
    }
    host->RemovePane(previewPane.get());
    previewPane.reset();
    // Return the preview's width (and its split line) to the displays it
    // came from, in proportion, keeping the tree pane where the user put
    // it.
    if (arranged && !sizes.empty() && prevW > 0) {
        const int line = host->EffectiveSplitterThickness();
        std::vector<size_t> takers;
        for (size_t i = 0; i < sizes.size(); ++i)
            if (host->GetPaneFixedSize(i) == 0) takers.push_back(i);
        if (takers.empty()) takers.push_back(sizes.size() - 1);
        TakeFromPanes(sizes, takers, -(line + prevW));
        host->SetPaneSizes(sizes);
    }
}

int UltraFilerWindow::FolderPaneMinWidth(const UltraCanvasContainer* pane) const {
    if (!splitViewShown || historyShown || favoritesShown) return kFilerMinWidth;
    int min = kSplitPaneMinWidth;
    const bool rightSide = pane == rightPane.get() || pane == rightDisplayPane.get();
    if (treeDockShown && (treeDockSide == SplitSide::Right ? rightSide : pane == filerPane.get()))
        min += UltraFilerSettings::kMinTreeWidth;   // it narrows to fit the pane
    return min;
}

void UltraFilerWindow::TakeFromPanes(std::vector<int>& sizes,
                                     const std::vector<size_t>& panes, int amount) {
    if (panes.empty()) return;
    double sum = 0.0;
    for (size_t i : panes) sum += std::max(0, sizes[i]);
    if (sum <= 0.0) return;
    // Each pane's share, rounded; the last one absorbs the rounding so the
    // sizes still add up to exactly the axis.
    int taken = 0;
    for (size_t k = 0; k + 1 < panes.size(); ++k) {
        const int share = static_cast<int>(std::lround(amount * sizes[panes[k]] / sum));
        sizes[panes[k]] -= share;
        taken += share;
    }
    sizes[panes.back()] -= amount - taken;
}

// ===== SPLIT VIEW (two folder displays side by side) =====

void UltraFilerWindow::BuildSplitViewPanes() {
    // One header row per pane: the tree button, then that display's own
    // breadcrumb. The active pane's header is tinted (StyleSplitHeaders).
    auto makeHeader = [this](const std::string& suffix, SplitSide side,
                             std::shared_ptr<UltraCanvasButton>& button,
                             std::shared_ptr<UltraCanvasBreadcrumb>& crumb) {
        auto header = MakeToolRow("ufl-pane-header-" + suffix);
        header->SetPadding(3, 6, 3, 6);
        button = MakeToolButton("ufl-pane-tree-" + suffix, "", "treeview.svg", 30,
                [this, side]() {
            // The button belongs to this pane: it makes the pane the active
            // display and docks the tree beside it, or takes the tree away
            // when it is already there.
            ActivateSplitSide(side);
            const bool here = treeDockShown && treeDockSide == side;
            SetTreeDockVisible(!here, side);
        });
        button->SetTooltip(Tr("Folder tree"));
        StyleToggleButton(button, false);
        header->AddChild(button);
        crumb = std::make_shared<UltraCanvasBreadcrumb>("ufl-pane-breadcrumb-" + suffix,
                                                        0, 0, 0, 28);
        crumb->SetStyle(MakePathBreadcrumbStyle(settings.pathBarFolderColor, settings.pathBarCurrentColor));
        crumb->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                         .SetAlignSelf(CSSLayout::AlignSelf::Center);
        header->AddChild(crumb);
        return header;
    };
    auto makeBody = [](const std::string& suffix) {
        auto body = MakeLayoutBox("ufl-pane-body-" + suffix);
        body->layout.SetFlexRow()
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        body->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return body;
    };

    leftPaneHeader = makeHeader("left", SplitSide::Left, leftTreeButton, leftPaneBreadcrumb);
    leftPaneHeader->SetVisible(false);
    leftPaneBody = makeBody("left");

    // The right-hand pane's content: its header, and under it the body that
    // holds the second display (and the tree, while docked there). The box
    // itself is put into the split's pane when the split view goes on.
    rightPaneBox = MakeLayoutBox("ufl-pane-box-right");
    rightPaneBox->layout.SetFlexColumn()
                        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    rightPaneBox->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    rightPaneHeader = makeHeader("right", SplitSide::Right, rightTreeButton, rightPaneBreadcrumb);
    rightPaneBody = makeBody("right");
    rightPaneBox->AddChild(rightPaneHeader);
    // Under the header, a split of its own: the body, and - while it is up -
    // the preview pane beside it, so the preview sits under this pane's path
    // bar instead of beside the header.
    rightSplit = std::make_shared<UltraCanvasSplitPane>("ufl-pane-split-right",
                                                        SplitOrientation::Horizontal);
    rightSplit->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    rightDisplayPane = rightSplit->AddPane(1.0);
    rightSplit->SetPaneMinSize(0, kSplitPaneMinWidth);
    rightDisplayPane->layout.SetFlexColumn()
                            .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    rightDisplayPane->AddChild(rightPaneBody);
    rightPaneBox->AddChild(rightSplit);

    // The second display: everything a tab's display is, in no tab. Its
    // folder is set when the split view first shows it.
    CreateSecondPane();
}

void UltraFilerWindow::CreateSecondPane() {
    if (secondPane || !rightPaneBody) return;
    // A name of its own each time: the one it replaces may still be
    // retiring, and two widgets do not share an identifier.
    secondPane = CreateFolderDisplayState("split-" + std::to_string(++tabCounter));
    rightPaneBody->AddChild(secondPane->page);
}

void UltraFilerWindow::SetSplitViewVisible(bool visible) {
    if (visible == splitViewShown || !split || !filerPane) return;
    if (visible) CreateSecondPane();   // retired when the split view last went off
    if (!secondPane) return;
    // The split has to be on screen for the change to mean anything - and
    // showing a second folder is showing a folder.
    ShowBrowsingView();
    // The preview pane changes homes with the split view (a pane of the
    // window's split, or under the right-hand path bar): it is taken down
    // here and UpdatePreviewPane, at the end, puts it up again where it now
    // belongs.
    if (previewShown) ClosePreviewPane();
    // The sizes as they are, before the panes change: what the tree pane
    // gets back when the split view goes off.
    std::vector<int> sizes;
    bool arranged = true;
    for (size_t i = 0; i < split->PaneCount(); ++i) {
        const int w = static_cast<int>(split->GetPane(i)->GetWidth());
        if (w <= 0) arranged = false;
        sizes.push_back(w);
    }
    const int folderIndex = split->GetPaneIndex(filerPane.get());
    if (folderIndex < 0) return;

    splitViewShown = visible;
    StyleToggleButton(splitViewButton, splitViewShown);

    if (visible) {
        // The tree leaves its pane (parked hidden beside the left display
        // until a tree button docks it) and the pane leaves the split.
        if (treePane) {
            const int treeW = static_cast<int>(treePane->GetWidth());
            if (treeW > 0) treePaneWidth = treeW;
            treeDockShown = false;
            folderTree->SetVisible(false);
            leftPaneBody->AddChild(folderTree);
            split->RemovePane(treePane.get());
            treePane.reset();
        }
        const int leftIndex = split->GetPaneIndex(filerPane.get());
        split->SetPaneMinSize(static_cast<size_t>(leftIndex), kSplitPaneMinWidth);
        // The right-hand pane joins right after the left one.
        rightPane = split->InsertPane(static_cast<size_t>(leftIndex) + 1, 1.0);
        split->SetPaneMinSize(static_cast<size_t>(leftIndex) + 1, kSplitPaneMinWidth);
        rightPane->layout.SetFlexColumn()
                         .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        rightPane->AddChild(rightPaneBox);
        // Built at start-up and out of the window until now: its display,
        // path bar and tree button take the theme as it is
        CatchUpTheme(rightPaneBox);
        leftPaneHeader->SetVisible(true);
        // Each pane has a path bar of its own now; the navigation row's,
        // which only ever said where the active one is, gives way.
        if (breadcrumb) breadcrumb->SetVisible(false);
        if (navPathSpacer) navPathSpacer->SetVisible(true);

        // The two displays share the width equally - as weights until the
        // split has been laid out, in pixels from then on.
        split->SetPaneWeight(static_cast<size_t>(leftIndex), 1.0);
        split->SetPaneWeight(static_cast<size_t>(leftIndex) + 1, 1.0);
        ApplySplitPaneMinSizes();
        BalanceSplitPanes();

        // The right-hand display opens where it was last, or, the first
        // time, on the folder the active display shows.
        if (secondPane->filer->GetPath().empty()) {
            std::string start = settings.splitSecondFolder;
            std::error_code ec;
            if (start.empty() || (!IsRemoteFilerPath(start) &&
                                  (!fs::is_directory(UltraCanvas::PathFromUtf8(start), ec) || ec)))
                start = filer ? filer->GetPath() : std::string();
            if (start.empty()) start = UserHomeDir();
            // A display made again after the split view was off takes up the
            // Back / Forward history of the one it replaces, when it opens on
            // the folder that one was showing.
            const bool resume = splitHistoryIndex < splitHistory.size() &&
                                splitHistory[splitHistoryIndex] == start;
            secondPane->navigatingHistory = resume;
            secondPane->filer->SetPath(start);
            secondPane->navigatingHistory = false;
            if (resume) {
                secondPane->history = std::move(splitHistory);
                secondPane->historyIndex = splitHistoryIndex;
            }
            splitHistory.clear();
            splitHistoryIndex = 0;
        }
        StyleSplitHeaders();
        RefreshPaneBreadcrumbs();
    } else {
        // The tree comes out of whichever pane it was docked in (it is
        // re-homed below), the right-hand pane leaves, and the tree pane
        // comes back in front.
        treeDockShown = false;
        // The left-hand display is the active one again.
        ActivateSplitSide(SplitSide::Left);
        leftPaneHeader->SetVisible(false);
        if (breadcrumb) breadcrumb->SetVisible(true);
        if (navPathSpacer) navPathSpacer->SetVisible(false);
        int rightW = 0;
        if (rightPane) {
            rightW = static_cast<int>(rightPane->GetWidth());
            rightPane->RemoveChild(rightPaneBox);
            split->RemovePane(rightPane.get());
            rightPane.reset();
        }
        // The right-hand display goes the way of a closed tab: its workers
        // are told to stop and it is destroyed once they have, rather than
        // left running behind a hidden pane. Its folder (already in
        // settings.splitSecondFolder) and its history are what the next one
        // opens with.
        if (secondPane) {
            if (searchTab == secondPane.get()) {
                StopSubfolderSearch();
                searchStatus.clear();
                searchQueryText.clear();
            }
            splitHistory = secondPane->history;
            splitHistoryIndex = secondPane->historyIndex;
            if (rightPaneBody) rightPaneBody->RemoveChild(secondPane->page);
            RetireDisplay(std::move(secondPane));
        }
        const int leftIndex = split->GetPaneIndex(filerPane.get());
        if (leftIndex >= 0)
            split->SetPaneMinSize(static_cast<size_t>(leftIndex), kFilerMinWidth);

        treePane = split->InsertPane(0, 1.0);
        split->SetPaneMinSize(0, UltraFilerSettings::kMinTreeWidth);
        treePane->layout.SetFlexColumn()
                        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        folderTree->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                              .SetFlexBasis(CSSLayout::Dimension::Auto())
                              .SetFlexOrder(0)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        treePane->AddChild(folderTree);
        folderTree->SetVisible(true);

        // The tree pane takes its old width out of the two displays' share;
        // the folder display keeps at least its minimum.
        const int leftW = (arranged && folderIndex < static_cast<int>(sizes.size()))
                ? sizes[folderIndex] : 0;
        if (arranged && leftW > 0 && rightW > 0) {
            const int line = split->EffectiveSplitterThickness();
            const int shared = leftW + line + rightW;
            int treeW = std::min(treePaneWidth, shared - line - kFilerMinWidth);
            treeW = std::max(treeW, UltraFilerSettings::kMinTreeWidth);
            std::vector<int> next;
            next.push_back(treeW);
            next.push_back(shared - line - treeW);
            for (size_t i = folderIndex + 2; i < sizes.size(); ++i) next.push_back(sizes[i]);
            split->SetPaneFixedSize(0, treeW);
            split->SetPaneSizes(next);
        } else {
            split->SetPaneFixedSize(0, treePaneWidth);
        }
        // Rows may have come and gone while the tree was out of sight.
        ScheduleTreeFit();
        // The tree describes the active display again.
        if (filer && !filer->GetPath().empty() && !computerShown)
            SyncTreeSelection(filer->GetPath());
        StyleSplitHeaders();
    }

    if (settings.splitView != splitViewShown) {
        settings.splitView = splitViewShown;
        settings.Save();
    }
    UpdateNavButtons();
    UpdateStatusBar();
    UpdateWindowTitle();
    UpdatePreviewPane();
}

void UltraFilerWindow::ActivateSplitSide(SplitSide side) {
    if (!splitViewShown) side = SplitSide::Left;
    FilerTabState* target = side == SplitSide::Right ? secondPane.get()
                                                     : TabStripActiveState();
    if (!target || !target->filer) return;
    const bool changed = side != activeSplitSide || filer != target->filer;
    if (!changed) return;
    // The Computer page is the left-hand pane's; making the right-hand one
    // the active display leaves it, as showing any folder does.
    if (side == SplitSide::Right && computerShown) SetComputerPageVisible(false);
    activeSplitSide = side;
    // A scan fills one display; a change of the active display ends it,
    // keeping whatever it found where it was found.
    if (searchTab && searchTab != target) {
        StopSubfolderSearch();
        searchStatus.clear();
        searchQueryText.clear();
    }
    filer = target->filer;
    SyncControlsToActiveDisplay();
    StyleSplitHeaders();
}

void UltraFilerWindow::SetTreeDockVisible(bool visible, SplitSide side) {
    if (!splitViewShown || !folderTree || !leftPaneBody || !rightPaneBody) return;
    // The tree is part of the pane it docks into: the pane keeps its half
    // of the width and the display beside the tree narrows, so docking it
    // moves no divider (BalanceSplitPanes below keeps the halves equal).
    if (visible) {
        // Into the body row of that pane, in front of its display: the tree
        // has a width of its own and the display takes the rest.
        auto& body = side == SplitSide::Right ? rightPaneBody : leftPaneBody;
        body->AddChild(folderTree);
        folderTree->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                              .SetFlexBasis(CSSLayout::Dimension::Px(
                                      static_cast<float>(treePaneWidth)))
                              .SetFlexOrder(-1)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        folderTree->SetVisible(true);
        treeDockShown = true;
        treeDockSide = side;
        // Fitted again to what the pane can spare beside its display.
        ScheduleTreeFit();
        // It mirrors the display it sits beside.
        const FilerTabState* beside = side == SplitSide::Right ? secondPane.get()
                                                               : TabStripActiveState();
        if (side == SplitSide::Left && computerShown) {
            if (TreeNode* node = folderTree->FindNode(kComputerNodeId)) {
                syncingTree = true;
                folderTree->SelectNode(node);
                syncingTree = false;
            }
        } else if (beside && beside->filer && !beside->filer->GetPath().empty()) {
            SyncTreeSelection(beside->filer->GetPath());
        }
    } else {
        folderTree->SetVisible(false);
        treeDockShown = false;
    }
    ApplySplitPaneMinSizes();
    BalanceSplitPanes();
    StyleSplitHeaders();
}

void UltraFilerWindow::ApplySplitPaneMinSizes() {
    if (!splitViewShown || !split || !filerPane || !rightPane) return;
    // A pane with the tree docked in it needs the tree's width on top of
    // its display's minimum, or the preview pane - which takes its width
    // from the pane beside it - would squeeze that display to a sliver.
    const int leftIndex  = split->GetPaneIndex(filerPane.get());
    const int rightIndex = split->GetPaneIndex(rightPane.get());
    if (leftIndex < 0 || rightIndex < 0) return;
    // A docked tree narrows to fit its pane (SetDockedTreeWidth), so the pane
    // needs only the tree's own minimum beside its display's.
    const int treeExtra = treeDockShown ? UltraFilerSettings::kMinTreeWidth : 0;
    const int rightDisplayMin = kSplitPaneMinWidth +
            (treeDockShown && treeDockSide == SplitSide::Right ? treeExtra : 0);
    // The preview under the right-hand path bar is part of that pane too.
    const int previewExtra = PreviewInRightPane()
            ? rightSplit->EffectiveSplitterThickness() + kPreviewMinWidth : 0;
    split->SetPaneMinSize(static_cast<size_t>(leftIndex), kSplitPaneMinWidth +
            (treeDockShown && treeDockSide == SplitSide::Left ? treeExtra : 0));
    split->SetPaneMinSize(static_cast<size_t>(rightIndex), rightDisplayMin + previewExtra);
    if (rightSplit && rightDisplayPane) {
        const int displayIndex = rightSplit->GetPaneIndex(rightDisplayPane.get());
        if (displayIndex >= 0)
            rightSplit->SetPaneMinSize(static_cast<size_t>(displayIndex), rightDisplayMin);
    }
}

bool UltraFilerWindow::PreviewInRightPane() const {
    return previewShown && previewPane && rightSplit &&
           rightSplit->GetPaneIndex(previewPane.get()) >= 0;
}

void UltraFilerWindow::BalanceSplitPanes() {
    if (!splitViewShown || !split || !filerPane || !rightPane) return;
    const int leftIndex  = split->GetPaneIndex(filerPane.get());
    const int rightIndex = split->GetPaneIndex(rightPane.get());
    if (leftIndex < 0 || rightIndex < 0 || split->PaneCount() != 2) return;
    // Not laid out yet: the split's first width change balances it.
    const int axis = static_cast<int>(split->GetWidth());
    if (axis <= 0) return;
    const int room = axis - split->EffectiveSplitterThickness();
    // What the right-hand pane holds beside its display: the preview, at the
    // width it was dragged to (or last had), within what leaves both
    // displays their minimum.
    int beside = 0;
    if (PreviewInRightPane()) {
        const int previewIndex = rightSplit->GetPaneIndex(previewPane.get());
        const int line = rightSplit->EffectiveSplitterThickness();
        int previewW = rightSplit->GetPaneFixedSize(static_cast<size_t>(previewIndex));
        if (previewW <= 0) previewW = previewPaneWidth;
        if (previewW <= 0) previewW = static_cast<int>(std::lround(room * 1.4 / 4.1));
        const int displayMin = std::max(FolderPaneMinWidth(filerPane.get()),
                                        FolderPaneMinWidth(rightPane.get()));
        previewW = std::min(previewW, room - line - 2 * displayMin);
        previewW = std::max(previewW, kPreviewMinWidth);
        // Fixed: dragging the divider between the panes moves the right-hand
        // display's edge, and the preview keeps its width.
        rightSplit->SetPaneFixedSize(static_cast<size_t>(previewIndex), previewW);
        beside = line + previewW;
    }
    const int left = std::max(0, (room - beside) / 2);
    // The docked tree fits into its half: the left pane, or the right-hand
    // display beside the preview - both `left` wide.
    if (treeDockShown)
        SetDockedTreeWidth(treeWantedWidth > 0 ? treeWantedWidth : treePaneWidth, left);
    std::vector<int> sizes(2);
    sizes[static_cast<size_t>(leftIndex)] = left;
    sizes[static_cast<size_t>(rightIndex)] = room - left;
    split->SetPaneSizes(sizes);
}

bool UltraFilerWindow::TreeFollowsActiveDisplay() const {
    if (!splitViewShown) return true;
    return treeDockShown && treeDockSide == activeSplitSide;
}

void UltraFilerWindow::RefreshPaneBreadcrumbs() {
    if (!splitViewShown || !leftPaneBreadcrumb || !rightPaneBreadcrumb) return;
    // Left: the tab strip's active display - "Computer" while that page is
    // up in its place. A click navigates that pane, active or not.
    if (computerShown) {
        FillComputerBreadcrumb(leftPaneBreadcrumb.get());
    } else if (const FilerTabState* tab = TabStripActiveState();
               tab && tab->filer && !tab->filer->GetPath().empty()) {
        FillFolderBreadcrumb(leftPaneBreadcrumb.get(), tab->filer->GetPath(),
                             [this](const std::string& folder) {
            ActivateSplitSide(SplitSide::Left);
            NavigateTo(folder);
        });
    }
    if (secondPane && secondPane->filer && !secondPane->filer->GetPath().empty()) {
        FillFolderBreadcrumb(rightPaneBreadcrumb.get(), secondPane->filer->GetPath(),
                             [this](const std::string& folder) {
            ActivateSplitSide(SplitSide::Right);
            NavigateTo(folder);
        });
    }
}

void UltraFilerWindow::StyleSplitHeaders() {
    if (!leftPaneHeader || !rightPaneHeader) return;
    // The active pane's header is tinted with the soft accent, the idle one sits on the well.
    const Color active = Look().active;
    const Color idle = Look().statusBar;
    const bool rightActive = splitViewShown && activeSplitSide == SplitSide::Right;
    leftPaneHeader->SetBackgroundColor(rightActive ? idle : active);
    rightPaneHeader->SetBackgroundColor(rightActive ? active : idle);
    StyleToggleButton(leftTreeButton,
                      treeDockShown && treeDockSide == SplitSide::Left);
    StyleToggleButton(rightTreeButton,
                      treeDockShown && treeDockSide == SplitSide::Right);
    leftPaneHeader->RequestRedraw();
    rightPaneHeader->RequestRedraw();
}

} // namespace UltraCanvas

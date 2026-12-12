// Apps/UltraFiler/UltraFilerSettings.h
// Persistent application settings for UltraFiler: a simple key=value file,
// config.ini, in UltraFiler's folder of the shared UltraCanvas settings
// folder (UltraCanvasSettingsFolder(): ~/.config/UltraCanvas/UltraFiler on
// Linux, %APPDATA%\UltraCanvas\UltraFiler on Windows,
// ~/Library/Application Support/UltraCanvas/UltraFiler on macOS), where
// every UltraCanvas application keeps its settings. The history, favorites,
// folder views, folder icons and the remote drive list live beside it.
// Settings are applied live by the settings dialog and saved on every change.
// Version: 1.27.0 - the path bar's parent folders are #D0D2D4 by default (was #E4E6E9); a
//                  settings file that still holds the old default takes the new one
// Version: 1.26.1 - iOS: no pre-1.72.4 settings folder to move
// Version: 1.26.0 - Display > Favorite folders: favoriteHighlight (none, fill, border, shade),
//                  favoriteHighlightColor and favoriteHeart; EffectiveFavoriteHighlightColor
// Version: 1.25.0 - Display > Path bar: pathBarFolderColor / pathBarCurrentColor, the segments'
//                  colours (#E4E6E9 and #0078D7 by default, as the arrow bar was before it took
//                  the theme's)
// Version: 1.24.0 - Display > Display mode: displayMode, the filer light or dark
//                  whatever the desktop says, or following it (the default)
// Version: 1.23.0 - Display > Path bar: pathBarVolumeNames, a drive named by its
//                  volume on the path bar ("My Passport Ultra (D:)")
// Version: 1.22.0 - networkServers: the computers opened by name in the Network section
// Version: 1.21.0 - Display > New tab: newTabStart (current folder / Home / Computer)
//                  replaces newTabOpensHome
// Version: 1.20.0 - Archives > TAR: tar, how Compress packs a TAR (the
//                   compressor levels, threads, zstd long mode, header format,
//                   what each file keeps, links, exclusions)
// Version: 1.19.0 - Extras > Open location: recentLocations, the locations typed there
// Version: 1.18.0 - previewAutoBackground (preview.transparent.auto): the viewer's Auto backdrop,
//                  on unless a colour or the checkerboard was picked
// Version: 1.17.0 - Handling > Protected files: forgetPasswordsAfterMinutes, how long
//                   UltraFiler goes without input before the preview forgets the
//                   passwords Unlock was given
// Version: 1.16.0 - the shared settings folder, and the move of the old one into it
// Version: 1.15.0
// Last Modified: 2026-11-19
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasPathUtf8.h"     // PathFromUtf8 / PathToUtf8 / GetEnvUtf8
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasFilerWidget.h"   // FilerPreviewType, FilerExtensionBadge,
                                     // FilerFileIconStyle

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace UltraCanvas {

// Display > Display mode: whether UltraFiler is light or dark.
enum class FilerDisplayMode {
    System,        // as the desktop says (and UOS-Settings' Look page), live
    Light,         // always light
    Dark           // always dark
};

// Display > New tab: what the "+" at the end of the folder tab strip shows.
enum class FilerNewTabStart {
    CurrentFolder, // another view of the folder the active tab is showing
    Home,          // the Home folder
    Computer       // the Computer page (drives, Home, Cloud Storage)
};

// Display > Tab style: the three looks of the window's tab strip.
enum class FilerTabStripStyle {
    Modern,        // capsules floating in the strip, the open one outlined
    SimpleModern,  // flat tabs, a line under the open one
    Classic        // the rounded tabs joined to the page, as before 1.71.0
};

class UltraFilerSettings {
public:
    // ===== DEFAULTS =====
    // The tree colours ship as named constants so the settings dialog can
    // offer "Restore defaults" without repeating the literals.
    static inline const Color kDefaultTreeDriveBackgroundColor{226, 236, 248, 255};
    static inline const Color kDefaultTreeSelectedFolderColor{0, 120, 215, 255};
    // The path bar's segments: the folders on the way (a light grey) and the
    // folder shown (the strong blue, with white on it).
    static inline const Color kDefaultPathBarFolderColor{208, 210, 212, 255};    // #D0D2D4
    // What that default was until 1.107: every settings file written since
    // the path bar had colours holds it, chosen or not, so Load reads it as
    // "the default" and hands out the current one.
    static inline const Color kFormerPathBarFolderColor{228, 230, 233, 255};     // #E4E6E9
    static inline const Color kDefaultPathBarCurrentColor{0, 120, 215, 255};     // #0078D7

    // Display > Treeview: the folder tree's width - the narrowest the tree
    // pane goes (the divider stops there too; low enough that a tree of a few
    // short names really is fitted to them, as UltraMail's folder list is),
    // the widest a fitted tree grows to (a folder a dozen levels down would
    // otherwise push the file display off the window), and the fixed width a
    // fresh installation would use.
    static constexpr int kMinTreeWidth     = 100;
    static constexpr int kMaxTreeWidth     = 600;
    static constexpr int kDefaultTreeWidth = 280;

    // Display > PDF Inventory: the range the thumbnail width slider offers and
    // the width the preview ships with. A thumbnail below ~32 px shows nothing
    // recognisable, and above ~120 px the inventory starts crowding the page
    // out of a preview pane.
    static constexpr int kMinPdfThumbnailWidth     = 32;
    static constexpr int kMaxPdfThumbnailWidth     = 120;
    static constexpr int kDefaultPdfThumbnailWidth = 56;
    // The same slider in relative mode: percent of the preview's own width.
    static constexpr int kMinPdfThumbnailPercent     = 5;
    static constexpr int kMaxPdfThumbnailPercent    = 40;
    static constexpr int kDefaultPdfThumbnailPercent = 25;

    // Handling > Protected files: the range of the "Forget passwords after"
    // slider, in minutes; 0 is never. The default is the media viewer's own.
    static constexpr int kMaxForgetPasswordsMinutes     = 120;
    static constexpr int kDefaultForgetPasswordsMinutes = 10;

    // Extras > History & Favorites: the range the "Limit of entries" slider
    // offers, and the length the three most-recently-used lists ship with.
    // Below ~10 a list forgets what was used this morning; above ~1000 it
    // stops being a history and becomes a second file system - the view
    // scrolls forever, and every entry costs an existence check when shown.
    static constexpr int kMinHistoryEntries     = 10;
    static constexpr int kMaxHistoryEntries     = 1000;
    static constexpr int kDefaultHistoryEntries = 300;

    // ===== THE SETTINGS =====
    // Media viewer: backdrop behind transparent images and drawings — one
    // picked for each file to suit it (the default), the checkered pattern
    // used by image editors, or a preset solid colour. Chosen from the colour
    // strip the viewer shows under a transparent image; the settings window
    // has no page for it. Auto wins over the other two.
    bool  previewAutoBackground      = true;
    bool  previewCheckeredBackground = false;
    Color previewTransparentColor    = Color(255, 255, 255, 255);

    // Display > PDF Inventory: how wide the page thumbnails in the preview's
    // PDF page inventory are - a fixed pixel width (what a preview pane wants:
    // the same strip whatever the pane's size) or a share of the preview's
    // width, so the inventory grows with the window.
    bool pdfThumbnailAbsoluteWidth = true;
    int  pdfThumbnailWidth         = kDefaultPdfThumbnailWidth;    // pixels
    int  pdfThumbnailWidthPercent  = kDefaultPdfThumbnailPercent;  // % of width

    // Handling > Protected files: how long UltraFiler may go without a key
    // or mouse input before the preview forgets the passwords Unlock was
    // given and shows a file it unlocked locked again. 0: never for
    // idleness - the screen locking still forgets them.
    int forgetPasswordsAfterMinutes = kDefaultForgetPasswordsMinutes;

    // Display > Treeview: the row background of the drive entries in the
    // folder tree (the drive roots on Windows, "File System" and the mounted
    // volumes elsewhere), so the drives stand out from the folders below
    // them, and the highlight of the selected folder.
    Color treeDriveBackgroundColor = kDefaultTreeDriveBackgroundColor;
    Color treeSelectedFolderColor  = kDefaultTreeSelectedFolderColor;
    // ... and its width: fitted to the rows on show, 10 px wider than the
    // longest (following them as branches open and close and drives come and
    // go), or the fixed number of pixels set beside it. Dragging the divider
    // still resizes the tree for the moment.
    bool treeWidthAuto  = true;
    int  treeFixedWidth = kDefaultTreeWidth;   // pixels, when not auto

    // Display > Home folder: what the Home folder shows - in the folder tree
    // and in the file display alike. "Predefined only" lists the main user
    // folders (Desktop, Documents, Downloads, Music, Pictures, Videos) and
    // nothing else; "all" lists every subfolder. A Windows profile carries a
    // dozen system folders ("3D Objects", "Saved Games", the sync clients),
    // so the curated view ships as the default there; a Linux or macOS home
    // folder is the user's own, so those default to showing everything.
#if defined(_WIN32) || defined(_WIN64)
    bool homeShowPredefinedOnly = true;
#else
    bool homeShowPredefinedOnly = false;
#endif

    // Display > Path bar: whether the path bar above the file display calls a
    // drive by its volume's name as well as its letter - "My Passport Ultra
    // (D:)", as the folder tree and the Computer page do - or by the letter
    // alone ("D:"). The names are the ones the tree already read, so the
    // strip never waits on a disk for them. A drive whose volume has no name,
    // and a network drive, keep the letter either way.
    bool pathBarVolumeNames = true;
    // ... and its colours: the segments of the folders on the way to the one
    // shown, and the segment of the folder shown. The text on each is white
    // or dark, whichever reads on it.
    Color pathBarFolderColor  = kDefaultPathBarFolderColor;
    Color pathBarCurrentColor = kDefaultPathBarCurrentColor;

    // Display > Favorite folders: how a favorite folder stands out in the
    // folder display - a solid fill, a border or a shade in one colour, or
    // nothing beyond the heart - and whether it carries the heart. The
    // default colour is a pale rose (EffectiveFavoriteHighlightColor turns it
    // into the heart's red for a border and a dark tint under a dark theme).
    static inline const Color kDefaultFavoriteHighlightColor{253, 226, 228, 255};   // #FDE2E4
    static inline const Color kFavoriteHeartRed{226, 67, 74, 255};                  // the heart's
    FilerFavoriteHighlight favoriteHighlight = FilerFavoriteHighlight::NoHighlight;
    Color favoriteHighlightColor = kDefaultFavoriteHighlightColor;
    bool favoriteHeart = true;

    // The colour the highlight is drawn in. A colour of the user's own is
    // used as it is, in either look. The default pale rose would make a faint
    // border, so a border takes the heart's red; and it would glare on a
    // dark ground, so under a dark theme a fill or shade is a dark tint of
    // the red instead.
    Color EffectiveFavoriteHighlightColor(bool darkTheme, const Color& ground) const {
        if (favoriteHighlightColor != kDefaultFavoriteHighlightColor) return favoriteHighlightColor;
        if (favoriteHighlight == FilerFavoriteHighlight::Border) return kFavoriteHeartRed;
        if (!darkTheme) return favoriteHighlightColor;
        auto mix = [](uint8_t a, uint8_t b) { return static_cast<uint8_t>(a + (b - a) * 0.35); };
        return Color(mix(ground.r, kFavoriteHeartRed.r), mix(ground.g, kFavoriteHeartRed.g),
                     mix(ground.b, kFavoriteHeartRed.b), 255);
    }

    // Display > Thumbnails and Display > Detail view: which file kinds may
    // show a thumbnail in the file display, and which ones the detail pane
    // beside it opens for, as FilerPreviewType bitmasks; plus the per-format
    // exceptions of each - the extensions ticked off in the two lists of
    // files. Everything is on by default, so a fresh installation previews
    // whatever the build can, and both are persisted as what is switched OFF
    // (see FormatDisabledKinds) so a kind or a format the framework learns
    // about later starts on rather than absent.
    uint32_t thumbnailKinds  = kFilerAllPreviewTypes;
    uint32_t detailViewKinds = kFilerAllPreviewTypes;
    std::vector<std::string> disabledThumbnailFormats;
    std::vector<std::string> disabledDetailViewFormats;

    // Display > File extensions: whether the names in the file display still
    // carry their extension ("UltraFiler.exe" or "UltraFiler"), and what the
    // thumbnail tiles show instead of / beside it - nothing, a bar across the
    // foot of the icon with the extension at its right end, or that tag on its
    // own. Names carry their extension and tiles carry no tag by default,
    // which is the display every earlier release had.
    bool showFileExtensions = true;
    FilerExtensionBadge extensionBadge = FilerExtensionBadge::NoneBadge;

    // Display > File names: how many lines a name may take under a thumbnail
    // tile (and in a treemap cell) - 0 for the full name however many lines
    // it needs, otherwise 2, 3 or 4, past which the head of the last line
    // gives way to "…" so the extension stays readable. Three by default, so
    // a long name keeps more of itself; earlier releases drew two. The column
    // views keep one line.
    static constexpr int kFileNameLinesFull = 0;
    static constexpr int kMinFileNameLines  = 2;
    static constexpr int kMaxFileNameLines  = 4;
    int fileNameMaxLines = 3;

    // Display > File icons: whose icons an entry with no picture of its own
    // is drawn with - UltraFiler's own drawn folder shape and coloured sheet,
    // or the icon this desktop uses for the type (the shell's on Windows,
    // Finder's on macOS, the icon theme's on Linux/BSD). The host's icons by
    // default, so a folder listing looks like the rest of the desktop; a
    // system with no desktop to ask draws the simple icons whatever this
    // says, and so does any type the host has no icon for. Files that show a
    // thumbnail of their own content, and programs and shortcuts that carry
    // an icon inside them, are drawn the same way under both.
    FilerFileIconStyle fileIconStyle = FilerFileIconStyle::HostOperatingSystem;

    // Display > Display mode: the filer's look - the desktop's light or
    // dark (the default, and what every earlier release did), or always
    // light, or always dark whatever the desktop says. Applied through the
    // application's theme policy (FollowHost / Light / Dark), so the
    // desktop's accent, fonts and high contrast still come with it.
    FilerDisplayMode displayMode = FilerDisplayMode::System;

    // Display > Tab style: how the window's tab strip draws its tabs.
    // Modern is the capsule look (each tab a pill floating in the strip,
    // the open one white with a blue outline, the others plain text until
    // hovered); Simple modern is flat tabs with a blue line under the open
    // one; Classic is the rounded tabs joined to the page that every release
    // before 1.71.0 drew.
    FilerTabStripStyle tabStripStyle = FilerTabStripStyle::Modern;

    // Display > Files: whether the file display lists what the platform
    // calls hidden - the dot names everywhere, plus the hidden attribute on
    // Windows and the hidden flag on macOS. Off, as every file manager ships:
    // this is the switch a user turns on once and leaves on. It is what each
    // folder display starts with; the display's own Display > Hidden files
    // menu entry (and the "Show hidden files" button of the hidden-items
    // strip) still reveal one display without changing this. Showing hidden
    // files also suspends the Home folder curation below - the toggle means
    // "show me everything".
    bool showHiddenFiles = false;

    // Display > Ignored files: names the file display never lists, as glob
    // patterns. This is the answer to what no hidden-file filter can reach -
    // the clutter a system drops into a folder under a perfectly ordinary,
    // unhidden name: Sti_Trace.log (the Windows Still Image / WIA subsystem's
    // trace log, written into the profile by whatever program last talked to
    // a scanner or camera), Thumbs.db, desktop.ini. The built-in list ships
    // on and is persisted as what is switched OFF, so a pattern a later
    // release adds starts on rather than absent; `ignoredNamePatterns` is
    // whatever the user added on top. Confined to the home folder by default,
    // which is where the clutter collects - "In every folder" widens it.
    bool ignoreClutterFiles = true;
    std::vector<std::string> disabledClutterPatterns;
    std::vector<std::string> ignoredNamePatterns;
    bool ignoreOnlyInHomeFolder = true;

    // The patterns the built-in list offers. One list for every platform on
    // purpose: a Windows share seen from Linux or macOS carries Thumbs.db and
    // desktop.ini with no hidden attribute to filter on - the name is all
    // there is - and a name that never turns up costs one comparison.
    static const std::vector<std::string>& BuiltInClutterPatterns() {
        static const std::vector<std::string> kPatterns = {
            "Sti_Trace.log", "desktop.ini", "Thumbs.db", "ehthumbs.db",
            "ntuser.dat*", "ntuser.ini", ".DS_Store", "._*", ".Trash-*",
            ".directory"
        };
        return kPatterns;
    }

    // What the file displays are actually given: the built-in patterns still
    // ticked, plus the user's own.
    std::vector<std::string> EffectiveIgnorePatterns() const {
        std::vector<std::string> patterns;
        if (ignoreClutterFiles) {
            for (const std::string& p : BuiltInClutterPatterns()) {
                if (std::find(disabledClutterPatterns.begin(),
                              disabledClutterPatterns.end(), p) !=
                    disabledClutterPatterns.end())
                    continue;
                patterns.push_back(p);
            }
        }
        patterns.insert(patterns.end(), ignoredNamePatterns.begin(),
                        ignoredNamePatterns.end());
        return patterns;
    }

    // Display > Files in use: whether the file display marks files another
    // program is holding - the reason an overwrite, a rename or a delete of
    // one fails. Each shown file is probed in the background; on a slow or
    // busy network volume that is one extra open per file, which is the
    // reason this can be turned off. On where the platform can answer at all.
    bool showLockState = true;

    // Display > Folder previews: whether a folder's icon in the thumbnail
    // views shows the first pictures inside it, peeking out of the folder
    // the way Explorer's folder icons do. Each shown folder is listed once in
    // the background and its first pictures decoded like any other
    // thumbnail; on a slow network volume that is one listing per folder on
    // screen, which is the reason this can be turned off.
    bool folderPreviews = true;

    // Extras > Cache: whether finished thumbnails are kept on disk between
    // runs, so a folder that cost minutes of decoding on its first visit
    // draws from disk on every visit after it, restarts included. Entries
    // expire two weeks after they were last served. Off stops reading and
    // writing; what is already on disk is left to expire on its own.
    bool thumbnailDiskCache = true;

    // Extras > Cache: whether finished thumbnails are held QOI-compressed in
    // memory (roughly 3-4x smaller for photos) instead of as raw pixmaps, so
    // the same memory budget holds several times as many tiles. Costs a
    // decompression per tile entering the drawn band, on a worker thread.
    bool compressedThumbnails = false;

    // Extras > History & Favorites: how many entries each of the History
    // view's three lists (Files, Folders and Apps) keeps. The lists are
    // capped per section rather than together, so a morning of opening
    // documents cannot push every remembered application out of the Apps tab.
    // Lowering it takes effect at once: the entries past the new limit are
    // dropped and history.txt rewritten, not kept out of sight on disk.
    int historyMaxEntries = kDefaultHistoryEntries;

    // Handling > Drag & Drop: what dropping dragged files onto a folder of the
    // file display does without a modifier - move them (the default) or copy
    // them. Ctrl at the drop always copies and Shift always moves, whichever
    // way this is set.
    bool dropOnFolderCopies = false;

    // Handling > File operations: whether a move or a copy asks before it is
    // carried out (two checkboxes there: moves, copies). A drag is the one
    // file operation that starts by accident - a press that wandered a few
    // pixels while the hand was on the way somewhere else - and it is done
    // before it is seen, which is why the destructive half of it asks by
    // default: moves. A move asked for with Cut and Paste asks under the
    // same setting; a Ctrl+V copy never does.
    FilerDropConfirmation dropConfirmation = FilerDropConfirmation::MoveOnly;

    // Display > Copy dialog style: how that question is laid out
    // (UltraCanvasFilerWidget::SetTransferDialogStyle) - a summary with the
    // file's icon and the two paths, or the file and its destination as two
    // cards.
    FilerTransferDialogStyle transferDialogStyle = FilerTransferDialogStyle::Summary;

    // ===== HANDLING > FILE OPERATIONS =====
    // The standing answers to the questions a copy, move or delete asks
    // (UltraCanvasFilerWidget::SetConfirmTrashDelete and friends). The drop
    // confirmation above lives on the same page, as two checkboxes.
    static constexpr int kMinProgressDelaySeconds     = 0;
    static constexpr int kMaxProgressDelaySeconds     = 10;
    static constexpr int kDefaultProgressDelaySeconds = 2;
    bool confirmTrashDelete = true;                  // Del asks before the trash
    FilerConflictPolicy conflictPolicy = FilerConflictPolicy::Ask;
    FilerFolderConflictPolicy folderConflictPolicy = FilerFolderConflictPolicy::Merge;
    FilerProblemPolicy problemPolicy = FilerProblemPolicy::Ask;
    int progressDelaySeconds = kDefaultProgressDelaySeconds;

    // Display > New tab: what the "+" at the end of the folder tab strip opens
    // - another view of the folder the active tab is showing (the default, and
    // what every earlier release did: the new tab continues where the work is),
    // the Home folder (a clean starting point, the way a browser opens a new
    // tab on its start page), or the Computer page (the drives, Home and the
    // cloud folders, with the Home folder behind it in the tab). Everything
    // else that opens a tab - "Open containing folder" from a search result, a
    // folder opened in a new tab from the History view - names its own folder
    // and is not affected. Stored under its old key, handling.tabs.new.tab,
    // so the choice made on the former Handling > Tabs page carries over; a
    // build that predates "computer" reads it as the current folder.
    FilerNewTabStart newTabStart = FilerNewTabStart::CurrentFolder;

    // Handling > Opening files: what a double-click (or Enter) on a file does
    // when this system has a program registered for that file type - start
    // that program, the way a double-click in Explorer or the Finder does, or
    // show the file in UltraFiler's own preview. A file type nothing is
    // registered for is previewed either way: there is nothing else to do
    // with it, and the preview is what UltraFiler has that a desktop file
    // manager does not.
    //
    // Windows ships with the registered program, because that is what a
    // double-click means there and every file type on a Windows installation
    // is assigned to something; Linux and macOS ship with the preview, the
    // behaviour every release up to now had on all three.
#if defined(_WIN32) || defined(_WIN64)
    bool doubleClickOpensRegisteredApp = true;
#else
    bool doubleClickOpensRegisteredApp = false;
#endif

    // Handling > Opening files: a double-click (or Enter) on a picture, an
    // audio file or a video starts UltraViewer with it - ahead of the choice
    // above, because UltraViewer is the family's own viewer for exactly these.
    // Where UltraViewer cannot be found or started, the choice above applies
    // as if this were off.
    bool mediaOpensInUltraViewer = true;

    // View > Split view: whether the window shows two folder displays side by
    // side (the navigation row's split-screen toggle), and the folder the
    // right-hand display last showed, so the next start opens the pair the
    // way it was left. The left-hand display is the active tab, which needs
    // no remembering of its own here.
    bool splitView = false;
    std::string splitSecondFolder;

    // Archives > TAR: how the file display's Compress packs a .tar and a
    // .tar.gz / .bz2 / .xz / .zst - each compressor's level, the threads of
    // xz and Zstandard, Zstandard's long mode, the header format, what is
    // kept of each file, symbolic links and the entries left out. The
    // defaults are the compressors' own levels on every core, and each
    // file's own time and permissions without its owner.
    FilerTarSettings tar;

    // Extras > Open prompt: the command line program the "Open prompt" menu
    // entry starts. Empty means "whatever this OS provides" - the platform
    // default is detected at run time (see UltraFilerPrompt).
    std::string promptApplication;

    // Extras > Open location > Enter location…: the locations typed there,
    // newest first, as typed (with their %VAR% / $VAR / ~ unexpanded, so an
    // entry follows the variable), listed at the end of the submenu.
    static constexpr size_t kMaxRecentLocations = 10;
    std::vector<std::string> recentLocations;

    // The Network section's computers that were opened by name ("\\NAS"
    // typed into the path bar) - kept, so a computer the network list does
    // not show (one on another subnet, out of reach of WS-Discovery, or with
    // network discovery off) is still there the next time. One key per entry.
    static constexpr size_t kMaxNetworkServers = 20;
    std::vector<std::string> networkServers;

    // ===== PERSISTENCE =====

    // UltraFiler's folder in the shared UltraCanvas settings folder, as every
    // newer application keeps it. Until 1.72.4 UltraFiler had a folder of its
    // own beside it (~/.config/UltraFiler, %APPDATA%\UltraFiler, ~/Library/
    // Application Support/UltraFiler); the first call after the change moves
    // that folder, whole - config.ini, history, favorites, folder views,
    // folder icons, the remote drive list - into the new place, so nothing
    // is lost, and copies it where a move is not possible (another file
    // system). "UltraFiler", relative, when the environment names no home.
    static std::string GetConfigDirectory() {
        static const std::string directory = []() {
            const std::filesystem::path shared = UltraCanvasSettingsFolder();
            if (shared.empty()) return std::string("UltraFiler");
            const std::filesystem::path current = shared / "UltraFiler";
            MoveLegacyConfigDirectory(current);
            return PathToUtf8(current);
        }();
        return directory;
    }

    // Where UltraFiler kept its settings before 1.72.4; empty when the
    // environment names no home. Every variable is read through GetEnvUtf8,
    // like every path in UltraFiler: the narrow getenv answers in the ANSI
    // code page on Windows, which cannot spell a profile folder named in
    // Thai. This and MoveLegacyConfigDirectory can go once a release has
    // carried the move to every installation.
    static std::filesystem::path LegacyConfigDirectory() {
#if defined(_WIN32) || defined(_WIN64)
        if (const std::string appdata = GetEnvUtf8("APPDATA"); !appdata.empty())
            return PathFromUtf8(appdata) / "UltraFiler";
        return {};
#elif defined(ULTRACANVAS_IOS)
        // UltraFiler came to iOS after 1.72.4: there is nothing to move.
        return {};
#elif defined(__APPLE__)
        const std::string home = GetEnvUtf8("HOME");
        return home.empty() ? std::filesystem::path()
                            : PathFromUtf8(home) / "Library" / "Application Support" / "UltraFiler";
#else
        if (const std::string xdgConfig = GetEnvUtf8("XDG_CONFIG_HOME"); !xdgConfig.empty())
            return PathFromUtf8(xdgConfig) / "UltraFiler";
        const std::string home = GetEnvUtf8("HOME");
        return home.empty() ? std::filesystem::path() : PathFromUtf8(home) / ".config" / "UltraFiler";
#endif
    }

    // Moves the pre-1.72.4 folder to `current` when `current` does not exist
    // yet and the old one does. A failed move (another file system) falls
    // back to a copy, which leaves the old folder behind.
    static void MoveLegacyConfigDirectory(const std::filesystem::path& current) {
        std::error_code ec;
        if (std::filesystem::exists(current, ec)) return;
        const std::filesystem::path legacy = LegacyConfigDirectory();
        if (legacy.empty() || !std::filesystem::is_directory(legacy, ec)) return;
        std::filesystem::create_directories(current.parent_path(), ec);
        ec.clear();
        std::filesystem::rename(legacy, current, ec);
        if (!ec) return;
        ec.clear();
        std::filesystem::copy(legacy, current, std::filesystem::copy_options::recursive, ec);
    }

    static std::string GetConfigPath() { return GetConfigDirectory() + "/config.ini"; }

    bool Load() {
        std::ifstream file(PathFromUtf8(GetConfigPath()));
        if (!file.is_open()) return false;

        std::map<std::string, std::string> kv;
        std::string line;
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            kv[Trim(line.substr(0, eq))] = Trim(line.substr(eq + 1));
        }

        auto it = kv.find("preview.transparent.auto");
        if (it != kv.end())
            previewAutoBackground =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("preview.transparent.checkered");
        if (it != kv.end())
            previewCheckeredBackground =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("preview.transparent.color");
        if (it != kv.end()) ParseColor(it->second, previewTransparentColor);
        it = kv.find("display.pdf.inventory.mode");
        if (it != kv.end()) pdfThumbnailAbsoluteWidth = (it->second != "relative");
        it = kv.find("display.pdf.inventory.width");
        if (it != kv.end())
            ParseInt(it->second, pdfThumbnailWidth,
                     kMinPdfThumbnailWidth, kMaxPdfThumbnailWidth);
        it = kv.find("display.pdf.inventory.percent");
        if (it != kv.end())
            ParseInt(it->second, pdfThumbnailWidthPercent,
                     kMinPdfThumbnailPercent, kMaxPdfThumbnailPercent);
        it = kv.find("preview.passwords.forget.minutes");
        if (it != kv.end())
            ParseInt(it->second, forgetPasswordsAfterMinutes,
                     0, kMaxForgetPasswordsMinutes);
        it = kv.find("tree.drive.background.color");
        if (it != kv.end()) ParseColor(it->second, treeDriveBackgroundColor);
        it = kv.find("tree.selected.folder.color");
        if (it != kv.end()) ParseColor(it->second, treeSelectedFolderColor);
        it = kv.find("tree.width.mode");
        if (it != kv.end()) treeWidthAuto = (it->second != "fixed");
        it = kv.find("tree.width");
        if (it != kv.end())
            ParseInt(it->second, treeFixedWidth, kMinTreeWidth, kMaxTreeWidth);
        it = kv.find("display.home.content");
        if (it != kv.end()) homeShowPredefinedOnly = (it->second == "predefined");
        it = kv.find("display.pathbar.volume.names");
        if (it != kv.end()) pathBarVolumeNames = ParseFlag(it->second);
        it = kv.find("display.pathbar.folders.color");
        if (it != kv.end()) ParseColor(it->second, pathBarFolderColor);
        // The former default was written into every settings file, so it is
        // no sign of a choice: it follows the default to its new colour.
        if (pathBarFolderColor == kFormerPathBarFolderColor)
            pathBarFolderColor = kDefaultPathBarFolderColor;
        it = kv.find("display.pathbar.current.color");
        if (it != kv.end()) ParseColor(it->second, pathBarCurrentColor);
        it = kv.find("display.favorites.highlight");
        if (it != kv.end()) {
            const std::string& v = it->second;
            favoriteHighlight = v == "fill"   ? FilerFavoriteHighlight::Fill
                              : v == "border" ? FilerFavoriteHighlight::Border
                              : v == "shade"  ? FilerFavoriteHighlight::Shade
                                              : FilerFavoriteHighlight::NoHighlight;
        }
        it = kv.find("display.favorites.color");
        if (it != kv.end()) ParseColor(it->second, favoriteHighlightColor);
        it = kv.find("display.favorites.heart");
        if (it != kv.end()) favoriteHeart = ParseFlag(it->second);
        it = kv.find("display.thumbnails.kinds.off");
        if (it != kv.end()) thumbnailKinds = ParseEnabledKinds(it->second);
        it = kv.find("display.thumbnails.formats.off");
        if (it != kv.end()) disabledThumbnailFormats = ParseList(it->second);
        it = kv.find("display.detailview.kinds.off");
        if (it != kv.end()) detailViewKinds = ParseEnabledKinds(it->second);
        it = kv.find("display.detailview.formats.off");
        if (it != kv.end()) disabledDetailViewFormats = ParseList(it->second);
        it = kv.find("display.extensions.in.names");
        if (it != kv.end())
            showFileExtensions =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("display.extensions.badge");
        if (it != kv.end()) extensionBadge = ParseExtensionBadge(it->second);
        it = kv.find("display.file.names.lines");
        if (it != kv.end()) fileNameMaxLines = ParseFileNameLines(it->second);
        // Not "display.file.icons", the key UltraFiler 1.66.1 and earlier
        // wrote: every save put "simple" there whether or not anyone chose
        // it, so it cannot tell a choice from the old default, and reading
        // it would keep every existing installation on the simple icons.
        // Its only other value, "host", is the default now anyway.
        it = kv.find("display.file.icons.style");
        if (it != kv.end()) fileIconStyle = ParseFileIconStyle(it->second);
        it = kv.find("display.tabs.style");
        if (it != kv.end()) tabStripStyle = ParseTabStripStyle(it->second);
        it = kv.find("display.mode");
        if (it != kv.end()) {
            const std::string mode = Trim(it->second);
            displayMode = mode == "light" ? FilerDisplayMode::Light
                        : mode == "dark"  ? FilerDisplayMode::Dark
                                          : FilerDisplayMode::System;
        }
        it = kv.find("display.files.show.hidden");
        if (it != kv.end())
            showHiddenFiles =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("display.ignored.builtin");
        if (it != kv.end())
            ignoreClutterFiles =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("display.ignored.builtin.off");
        if (it != kv.end()) disabledClutterPatterns = ParseList(it->second);
        it = kv.find("display.ignored.patterns");
        if (it != kv.end()) ignoredNamePatterns = ParseList(it->second);
        it = kv.find("display.ignored.scope");
        if (it != kv.end()) ignoreOnlyInHomeFolder = (it->second != "all");
        it = kv.find("display.inuse.marking");
        if (it != kv.end())
            showLockState =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("display.folder.previews");
        if (it != kv.end())
            folderPreviews =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("extras.cache.thumbnails.disk");
        if (it != kv.end())
            thumbnailDiskCache =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("extras.cache.thumbnails.compressed");
        if (it != kv.end())
            compressedThumbnails =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("handling.dragdrop.drop.on.folder");
        if (it != kv.end()) dropOnFolderCopies = (it->second == "copy");
        it = kv.find("handling.dragdrop.confirmation");
        if (it != kv.end()) dropConfirmation = ParseDropConfirmation(it->second);
        it = kv.find("display.copy.dialog.style");
        if (it != kv.end())
            transferDialogStyle = it->second == "cards"
                    ? FilerTransferDialogStyle::Cards : FilerTransferDialogStyle::Summary;
        it = kv.find("handling.fileops.confirm.trash");
        if (it != kv.end())
            confirmTrashDelete =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("handling.fileops.conflict");
        if (it != kv.end()) conflictPolicy = ParseConflictPolicy(it->second);
        it = kv.find("handling.fileops.folder.conflict");
        if (it != kv.end())
            folderConflictPolicy = Trim(it->second) == "ask"
                    ? FilerFolderConflictPolicy::Ask : FilerFolderConflictPolicy::Merge;
        it = kv.find("handling.fileops.failure");
        if (it != kv.end())
            problemPolicy = Trim(it->second) == "skip"
                    ? FilerProblemPolicy::SkipAndReport : FilerProblemPolicy::Ask;
        it = kv.find("handling.fileops.progress.delay");
        if (it != kv.end())
            ParseInt(it->second, progressDelaySeconds,
                     kMinProgressDelaySeconds, kMaxProgressDelaySeconds);
        it = kv.find("handling.tabs.new.tab");
        if (it != kv.end()) {
            const std::string start = Trim(it->second);
            newTabStart = start == "home"     ? FilerNewTabStart::Home
                        : start == "computer" ? FilerNewTabStart::Computer
                                              : FilerNewTabStart::CurrentFolder;
        }
        it = kv.find("handling.files.double.click");
        if (it != kv.end())
            doubleClickOpensRegisteredApp = (it->second == "application");
        it = kv.find("archives.tar.level.gzip");
        if (it != kv.end())
            ParseInt(it->second, tar.gzipLevel, 1, FilerTarSettings::kMaxGzipLevel);
        it = kv.find("archives.tar.level.bzip2");
        if (it != kv.end())
            ParseInt(it->second, tar.bzip2Level, 1, FilerTarSettings::kMaxBzip2Level);
        it = kv.find("archives.tar.level.xz");
        if (it != kv.end())
            ParseInt(it->second, tar.xzLevel, 0, FilerTarSettings::kMaxXzLevel);
        it = kv.find("archives.tar.level.zstd");
        if (it != kv.end())
            ParseInt(it->second, tar.zstdLevel, 1, FilerTarSettings::kMaxZstdLevel);
        it = kv.find("archives.tar.threads");
        if (it != kv.end())
            ParseInt(it->second, tar.threads, 0, FilerTarSettings::kMaxThreads);
        it = kv.find("archives.tar.zstd.long");
        if (it != kv.end()) tar.zstdLongMode = ParseFlag(it->second);
        it = kv.find("archives.tar.format");
        if (it != kv.end()) tar.headerFormat = ParseTarHeaderFormat(it->second);
        it = kv.find("archives.tar.keep.times");
        if (it != kv.end()) tar.keepTimestamps = ParseFlag(it->second);
        it = kv.find("archives.tar.keep.permissions");
        if (it != kv.end()) tar.keepPermissions = ParseFlag(it->second);
        it = kv.find("archives.tar.keep.owner");
        if (it != kv.end()) tar.keepOwner = ParseFlag(it->second);
        it = kv.find("archives.tar.links");
        if (it != kv.end()) tar.storeSymlinks = (Trim(it->second) != "target");
        it = kv.find("archives.tar.exclude");
        if (it != kv.end()) tar.excludePatterns = ParseList(it->second);
        it = kv.find("extras.history.max.entries");
        if (it != kv.end())
            ParseInt(it->second, historyMaxEntries,
                     kMinHistoryEntries, kMaxHistoryEntries);
        it = kv.find("extras.prompt.application");
        if (it != kv.end()) promptApplication = it->second;
        // One key per entry: a path may hold the comma a list would split on.
        recentLocations.clear();
        for (size_t i = 1; i <= kMaxRecentLocations; ++i) {
            it = kv.find("extras.locations.recent." + std::to_string(i));
            if (it != kv.end() && !it->second.empty()) recentLocations.push_back(it->second);
        }
        it = kv.find("view.split");
        if (it != kv.end())
            splitView = (it->second == "true" || it->second == "1" || it->second == "yes");
        it = kv.find("view.split.second.folder");
        if (it != kv.end()) splitSecondFolder = it->second;
        networkServers.clear();
        for (size_t i = 1; i <= kMaxNetworkServers; ++i) {
            it = kv.find("network.server." + std::to_string(i));
            if (it != kv.end() && !it->second.empty()) networkServers.push_back(it->second);
        }
        it = kv.find("handling.files.media.ultraviewer");
        if (it != kv.end())
            mediaOpensInUltraViewer =
                    (it->second == "true" || it->second == "1" || it->second == "yes");
        return true;
    }

    bool Save() const {
        std::error_code ec;
        std::filesystem::create_directories(PathFromUtf8(GetConfigDirectory()), ec);
        if (ec) return false;

        std::ofstream file(PathFromUtf8(GetConfigPath()));
        if (!file.is_open()) return false;

        file << "# UltraFiler Configuration\n\n";
        file << "preview.transparent.auto = "
             << (previewAutoBackground ? "true" : "false") << "\n";
        file << "preview.transparent.checkered = "
             << (previewCheckeredBackground ? "true" : "false") << "\n";
        file << "preview.transparent.color = "
             << FormatColor(previewTransparentColor) << "\n";
        file << "display.pdf.inventory.mode = "
             << (pdfThumbnailAbsoluteWidth ? "absolute" : "relative") << "\n";
        file << "display.pdf.inventory.width = " << pdfThumbnailWidth << "\n";
        file << "display.pdf.inventory.percent = " << pdfThumbnailWidthPercent
             << "\n";
        file << "preview.passwords.forget.minutes = " << forgetPasswordsAfterMinutes
             << "\n";
        file << "tree.drive.background.color = "
             << FormatColor(treeDriveBackgroundColor) << "\n";
        file << "tree.selected.folder.color = "
             << FormatColor(treeSelectedFolderColor) << "\n";
        file << "tree.width.mode = " << (treeWidthAuto ? "auto" : "fixed") << "\n";
        file << "tree.width = " << treeFixedWidth << "\n";
        file << "display.home.content = "
             << (homeShowPredefinedOnly ? "predefined" : "all") << "\n";
        file << "display.pathbar.volume.names = "
             << (pathBarVolumeNames ? "true" : "false") << "\n";
        file << "display.pathbar.folders.color = "
             << FormatColor(pathBarFolderColor) << "\n";
        file << "display.pathbar.current.color = "
             << FormatColor(pathBarCurrentColor) << "\n";
        file << "display.favorites.highlight = "
             << (favoriteHighlight == FilerFavoriteHighlight::Fill   ? "fill"
               : favoriteHighlight == FilerFavoriteHighlight::Border ? "border"
               : favoriteHighlight == FilerFavoriteHighlight::Shade  ? "shade" : "none") << "\n";
        file << "display.favorites.color = " << FormatColor(favoriteHighlightColor) << "\n";
        file << "display.favorites.heart = " << (favoriteHeart ? "true" : "false") << "\n";
        file << "display.thumbnails.kinds.off = "
             << FormatDisabledKinds(thumbnailKinds) << "\n";
        file << "display.thumbnails.formats.off = "
             << FormatList(disabledThumbnailFormats) << "\n";
        file << "display.detailview.kinds.off = "
             << FormatDisabledKinds(detailViewKinds) << "\n";
        file << "display.detailview.formats.off = "
             << FormatList(disabledDetailViewFormats) << "\n";
        file << "display.extensions.in.names = "
             << (showFileExtensions ? "true" : "false") << "\n";
        file << "display.extensions.badge = "
             << FormatExtensionBadge(extensionBadge) << "\n";
        file << "display.file.names.lines = "
             << FormatFileNameLines(fileNameMaxLines) << "\n";
        file << "display.file.icons.style = "
             << FormatFileIconStyle(fileIconStyle) << "\n";
        file << "display.tabs.style = "
             << FormatTabStripStyle(tabStripStyle) << "\n";
        file << "display.mode = "
             << (displayMode == FilerDisplayMode::Light ? "light"
               : displayMode == FilerDisplayMode::Dark  ? "dark"
                                                        : "system")
             << "\n";
        file << "display.files.show.hidden = "
             << (showHiddenFiles ? "true" : "false") << "\n";
        file << "display.ignored.builtin = "
             << (ignoreClutterFiles ? "true" : "false") << "\n";
        file << "display.ignored.builtin.off = "
             << FormatList(disabledClutterPatterns) << "\n";
        file << "display.ignored.patterns = "
             << FormatList(ignoredNamePatterns) << "\n";
        file << "display.ignored.scope = "
             << (ignoreOnlyInHomeFolder ? "home" : "all") << "\n";
        file << "display.inuse.marking = "
             << (showLockState ? "true" : "false") << "\n";
        file << "display.folder.previews = "
             << (folderPreviews ? "true" : "false") << "\n";
        file << "extras.cache.thumbnails.disk = "
             << (thumbnailDiskCache ? "true" : "false") << "\n";
        file << "extras.cache.thumbnails.compressed = "
             << (compressedThumbnails ? "true" : "false") << "\n";
        file << "handling.dragdrop.drop.on.folder = "
             << (dropOnFolderCopies ? "copy" : "move") << "\n";
        file << "handling.dragdrop.confirmation = "
             << FormatDropConfirmation(dropConfirmation) << "\n";
        file << "display.copy.dialog.style = "
             << (transferDialogStyle == FilerTransferDialogStyle::Cards ? "cards" : "summary")
             << "\n";
        file << "handling.fileops.confirm.trash = "
             << (confirmTrashDelete ? "true" : "false") << "\n";
        file << "handling.fileops.conflict = "
             << FormatConflictPolicy(conflictPolicy) << "\n";
        file << "handling.fileops.folder.conflict = "
             << (folderConflictPolicy == FilerFolderConflictPolicy::Ask ? "ask" : "merge")
             << "\n";
        file << "handling.fileops.failure = "
             << (problemPolicy == FilerProblemPolicy::SkipAndReport ? "skip" : "ask")
             << "\n";
        file << "handling.fileops.progress.delay = " << progressDelaySeconds << "\n";
        file << "handling.tabs.new.tab = "
             << (newTabStart == FilerNewTabStart::Home     ? "home"
               : newTabStart == FilerNewTabStart::Computer ? "computer"
                                                           : "current")
             << "\n";
        file << "handling.files.double.click = "
             << (doubleClickOpensRegisteredApp ? "application" : "preview")
             << "\n";
        file << "archives.tar.level.gzip = " << tar.gzipLevel << "\n";
        file << "archives.tar.level.bzip2 = " << tar.bzip2Level << "\n";
        file << "archives.tar.level.xz = " << tar.xzLevel << "\n";
        file << "archives.tar.level.zstd = " << tar.zstdLevel << "\n";
        file << "archives.tar.threads = " << tar.threads << "\n";
        file << "archives.tar.zstd.long = "
             << (tar.zstdLongMode ? "true" : "false") << "\n";
        file << "archives.tar.format = "
             << FormatTarHeaderFormat(tar.headerFormat) << "\n";
        file << "archives.tar.keep.times = "
             << (tar.keepTimestamps ? "true" : "false") << "\n";
        file << "archives.tar.keep.permissions = "
             << (tar.keepPermissions ? "true" : "false") << "\n";
        file << "archives.tar.keep.owner = "
             << (tar.keepOwner ? "true" : "false") << "\n";
        file << "archives.tar.links = "
             << (tar.storeSymlinks ? "link" : "target") << "\n";
        file << "archives.tar.exclude = " << FormatList(tar.excludePatterns) << "\n";
        file << "extras.history.max.entries = " << historyMaxEntries << "\n";
        file << "extras.prompt.application = " << promptApplication << "\n";
        for (size_t i = 0; i < recentLocations.size() && i < kMaxRecentLocations; ++i)
            file << "extras.locations.recent." << (i + 1) << " = " << recentLocations[i] << "\n";
        file << "view.split = " << (splitView ? "true" : "false") << "\n";
        file << "view.split.second.folder = " << splitSecondFolder << "\n";
        for (size_t i = 0; i < networkServers.size() && i < kMaxNetworkServers; ++i)
            file << "network.server." << (i + 1) << " = " << networkServers[i] << "\n";
        file << "handling.files.media.ultraviewer = "
             << (mediaOpensInUltraViewer ? "true" : "false") << "\n";
        return true;
    }

    // ===== THE THUMBNAIL EXTENSION TAG =====
    // Named in the config file rather than stored as a number, for the same
    // reason the preview kinds are: the file stays readable and a mode added
    // later cannot change the meaning of an old value.
    static std::string FormatExtensionBadge(FilerExtensionBadge badge) {
        switch (badge) {
            case FilerExtensionBadge::Bar:  return "bar";
            case FilerExtensionBadge::Icon: return "icon";
            default:                        return "none";
        }
    }

    static FilerExtensionBadge ParseExtensionBadge(const std::string& text) {
        const std::string value = Trim(text);
        if (value == "bar")  return FilerExtensionBadge::Bar;
        if (value == "icon") return FilerExtensionBadge::Icon;
        return FilerExtensionBadge::NoneBadge;
    }

    // ===== HOW MANY LINES A NAME MAY TAKE =====
    // "full" or the line count. A value outside 2..4 - a hand edit, or a file
    // from a release with more choices - is pulled into the range rather
    // than dropped, so "6" still means "long names, please".
    static std::string FormatFileNameLines(int lines) {
        if (lines <= kFileNameLinesFull) return "full";
        return std::to_string(lines);
    }

    static int ParseFileNameLines(const std::string& text) {
        const std::string value = Trim(text);
        if (value == "full") return kFileNameLinesFull;
        int lines = 3;   // the default stays when the value is not a number
        ParseInt(value, lines, kMinFileNameLines, kMaxFileNameLines);
        return lines;
    }

    // ===== WHOSE FILE ICONS THE DISPLAY DRAWS =====
    // Named, like every other choice in the file. An unknown value - a file
    // written by a later release that has a third style - reads back as the
    // simple icons, which every build can draw.
    static std::string FormatFileIconStyle(FilerFileIconStyle style) {
        switch (style) {
            case FilerFileIconStyle::HostOperatingSystem: return "host";
            default:                                      return "simple";
        }
    }

    static FilerFileIconStyle ParseFileIconStyle(const std::string& text) {
        return Trim(text) == "host" ? FilerFileIconStyle::HostOperatingSystem
                                    : FilerFileIconStyle::Simple;
    }

    // ===== HOW THE TAB STRIP DRAWS ITS TABS =====
    // Named, like every other choice in the file. An unknown value - a file
    // written by a later release with a fourth style - reads back as Modern,
    // the default.
    static std::string FormatTabStripStyle(FilerTabStripStyle style) {
        switch (style) {
            case FilerTabStripStyle::SimpleModern: return "simple-modern";
            case FilerTabStripStyle::Classic:      return "classic";
            default:                               return "modern";
        }
    }

    static FilerTabStripStyle ParseTabStripStyle(const std::string& text) {
        const std::string value = Trim(text);
        if (value == "simple-modern") return FilerTabStripStyle::SimpleModern;
        if (value == "classic")       return FilerTabStripStyle::Classic;
        return FilerTabStripStyle::Modern;
    }

    // ===== THE TAR HEADER FORMAT =====
    // Named, like every other choice in the file. An unknown value reads
    // back as pax, the default.
    static std::string FormatTarHeaderFormat(FilerTarHeaderFormat format) {
        switch (format) {
            case FilerTarHeaderFormat::Gnu:   return "gnu";
            case FilerTarHeaderFormat::Ustar: return "ustar";
            default:                          return "pax";
        }
    }

    static FilerTarHeaderFormat ParseTarHeaderFormat(const std::string& text) {
        const std::string value = Trim(text);
        if (value == "gnu")   return FilerTarHeaderFormat::Gnu;
        if (value == "ustar") return FilerTarHeaderFormat::Ustar;
        return FilerTarHeaderFormat::Pax;
    }

    // ===== THE DROP CONFIRMATION =====
    // Named rather than numbered, like every other choice in the file.
    static std::string FormatDropConfirmation(FilerDropConfirmation mode) {
        switch (mode) {
            case FilerDropConfirmation::AlwaysConfirm: return "always";
            case FilerDropConfirmation::MoveOnly:      return "move";
            case FilerDropConfirmation::CopyOnly:      return "copy";
            default:                                   return "none";
        }
    }

    static FilerDropConfirmation ParseDropConfirmation(const std::string& text) {
        const std::string value = Trim(text);
        if (value == "always") return FilerDropConfirmation::AlwaysConfirm;
        if (value == "none")   return FilerDropConfirmation::NeverConfirm;
        if (value == "copy")   return FilerDropConfirmation::CopyOnly;
        return FilerDropConfirmation::MoveOnly;
    }

    // The settings page shows the confirmation as two checkboxes - moves,
    // copies - which is the same four-way choice.
    static FilerDropConfirmation DropConfirmationFor(bool moves, bool copies) {
        if (moves && copies) return FilerDropConfirmation::AlwaysConfirm;
        if (moves)           return FilerDropConfirmation::MoveOnly;
        if (copies)          return FilerDropConfirmation::CopyOnly;
        return FilerDropConfirmation::NeverConfirm;
    }
    static bool ConfirmsMoves(FilerDropConfirmation mode) {
        return mode == FilerDropConfirmation::AlwaysConfirm ||
               mode == FilerDropConfirmation::MoveOnly;
    }
    static bool ConfirmsCopies(FilerDropConfirmation mode) {
        return mode == FilerDropConfirmation::AlwaysConfirm ||
               mode == FilerDropConfirmation::CopyOnly;
    }

    // ===== THE CONFLICT ANSWER =====
    static std::string FormatConflictPolicy(FilerConflictPolicy policy) {
        switch (policy) {
            case FilerConflictPolicy::KeepBoth: return "keep-both";
            case FilerConflictPolicy::Replace:  return "replace";
            case FilerConflictPolicy::Skip:     return "skip";
            default:                            return "ask";
        }
    }

    static FilerConflictPolicy ParseConflictPolicy(const std::string& text) {
        const std::string value = Trim(text);
        if (value == "keep-both") return FilerConflictPolicy::KeepBoth;
        if (value == "replace")   return FilerConflictPolicy::Replace;
        if (value == "skip")      return FilerConflictPolicy::Skip;
        return FilerConflictPolicy::Ask;
    }

    // ===== PREVIEW KIND NAMES =====
    // The config file names the kinds instead of storing a number, so the
    // file stays readable and a kind added later cannot silently change the
    // meaning of an old mask.
    struct KindName { const char* name; FilerPreviewType kind; };

    static const std::vector<KindName>& KindNames() {
        static const std::vector<KindName> names = {
            {"bitmaps",      FilerPreviewType::Bitmaps},
            {"vector",       FilerPreviewType::VectorGraphics},
            {"3d",           FilerPreviewType::Models3D},
            {"pdf",          FilerPreviewType::PDF},
            {"text",         FilerPreviewType::Text},
            {"docs",         FilerPreviewType::Docs},
            {"spreadsheets", FilerPreviewType::Spreadsheets},
            {"videos",       FilerPreviewType::Videos},
            {"audio",        FilerPreviewType::Audio},
            {"fonts",        FilerPreviewType::Fonts},
        };
        return names;
    }

    // Stored as the kinds that are switched OFF, not the ones that are on:
    // a kind the framework adds later is then enabled by default instead of
    // silently missing from an existing config file - the same reason the
    // per-format lists hold exceptions rather than an allow-list. An empty
    // value means everything is on.
    static std::string FormatDisabledKinds(uint32_t mask) {
        std::string out;
        for (const KindName& k : KindNames()) {
            if ((mask & static_cast<uint32_t>(k.kind)) != 0) continue;
            if (!out.empty()) out += ',';
            out += k.name;
        }
        return out;
    }

    static uint32_t ParseEnabledKinds(const std::string& text) {
        uint32_t off = 0;
        for (const std::string& token : ParseList(text)) {
            for (const KindName& k : KindNames())
                if (token == k.name) off |= static_cast<uint32_t>(k.kind);
        }
        return kFilerAllPreviewTypes & ~off;
    }

    // "a, b,c" -> {"a","b","c"}, trimmed and lowercased; empty entries and
    // the "none" placeholder written for an empty mask are dropped.
    static std::vector<std::string> ParseList(const std::string& text) {
        std::vector<std::string> out;
        std::istringstream is(text);
        std::string token;
        while (std::getline(is, token, ',')) {
            token = Trim(token);
            std::transform(token.begin(), token.end(), token.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (!token.empty() && token != "none") out.push_back(token);
        }
        return out;
    }

    static std::string FormatList(const std::vector<std::string>& items) {
        std::string out;
        for (const std::string& item : items) {
            if (!out.empty()) out += ',';
            out += item;
        }
        return out;
    }

private:
    static bool ParseFlag(const std::string& text) {
        const std::string value = Trim(text);
        return value == "true" || value == "1" || value == "yes";
    }

    static std::string Trim(const std::string& s) {
        size_t start = s.find_first_not_of(" \t");
        if (start == std::string::npos) return "";
        size_t end = s.find_last_not_of(" \t");
        return s.substr(start, end - start + 1);
    }

    // A whole number, kept inside [minValue, maxValue]; anything unparseable
    // leaves the setting at the value it had.
    static void ParseInt(const std::string& text, int& out,
                         int minValue, int maxValue) {
        const std::string trimmed = Trim(text);
        if (trimmed.empty()) return;
        char* end = nullptr;
        const long v = std::strtol(trimmed.c_str(), &end, 10);
        if (!end || *end != '\0') return;
        out = static_cast<int>(v < minValue ? minValue
                                            : (v > maxValue ? maxValue : v));
    }

    // "#RRGGBB" — the backdrop colour is always opaque.
    static std::string FormatColor(const Color& c) {
        char buf[8];
        snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
        return std::string(buf);
    }

    static void ParseColor(const std::string& text, Color& out) {
        std::string hex = Trim(text);
        if (hex.size() == 7 && hex[0] == '#') hex.erase(0, 1);
        if (hex.size() != 6) return;
        char* end = nullptr;
        unsigned long v = std::strtoul(hex.c_str(), &end, 16);
        if (!end || *end != '\0') return;
        out = Color(static_cast<uint8_t>((v >> 16) & 0xFF),
                    static_cast<uint8_t>((v >> 8) & 0xFF),
                    static_cast<uint8_t>(v & 0xFF), 255);
    }
};

} // namespace UltraCanvas

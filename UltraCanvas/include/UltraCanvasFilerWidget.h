// include/UltraCanvasFilerWidget.h
// Filer folder widget: displays the content of one folder with selectable view
// types (details table, list, thumbnail grids, size bars, treemap — with
// force-directed tree and 3D reserved), sortable by name / size / type / dates,
// with a full file context menu (Copy / Cut / Delete / Duplicate / Rename /
// New / Display / Open with / Compress / Extract / Print / Extras / Settings)
// and an optional small icon menu shown at the top-right of the hovered item.
// A selection info bar under the folder display describes the selection (type,
// size, dates, attributes, image dimensions, media duration / codec, folder
// content counts, multi-selection totals).
// Self-rendered like UltraCanvasAlbum so large folders stay cheap. Image
// thumbnails are decoded asynchronously on worker threads: the folder page
// renders immediately with placeholder glyphs and tiles fill in as decodes
// complete. Video files fill their tiles the same way with a poster frame
// (the first frame of the clip) when a video backend is available.
// Besides clicking, entries are selected with a rubber band: dragging from
// empty space draws a selection rectangle and everything it touches becomes
// the selection (Ctrl adds the rectangle to the selection held before).
// The inline rename editor is a real UltraCanvasTextInput overlaid on the
// item's name, so editing has a movable caret, click-to-position, text
// selection and clipboard support.
// Entries can be dragged: pressing an item and moving a few pixels picks it
// (or the whole selection it belongs to) up. Inside the widget the drag is
// shown as a badge following the cursor with the folder under it highlighted,
// and dropping on that folder moves the files into it (Ctrl drops a copy);
// leaving the widget hands the same set to the native OS drag & drop so it can
// be dropped on any other window or application (the target performs the
// copy/move). A drag never changes the selection, so dragging a file does not
// re-target a preview attached to onSelectionChanged. Files dropped onto the
// widget from other applications are copied into the shown folder, and
// Copy / Cut / Paste (Ctrl+C/X/V) interoperate with the system clipboard
// so files can be exchanged with external file managers. When the clipboard
// holds raw data instead of files (an image or text copied in another
// program), Paste creates a new file with that content in the shown folder.
// The column-based views (Details / List / BarSize) carry draggable
// UltraCanvasSplitPane-style splitters between their columns, and names that
// do not fit their column show the full name in a tooltip. In the tile-shaped
// views (thumbnail grids, treemap) a name wider than the tile wraps onto
// further lines (FilerStyle::captionMaxLines, 2 by default, 0 = no limit;
// SetCaptionMaxLines), broken between
// whole words wherever the width allows one — the words of a PascalCase name
// included ("UltraCanvas" / "Texter.exe"); what does not fit even then is
// dropped from the front of the last line, which opens with "…".
// An explicit file list (ShowFileList) is sorted like a folder listing unless
// SetFileListOrderPreserved() asks for the given order to be kept — for lists
// whose order is the information, such as a most-recently-used history. A list
// that is still being produced grows through AppendToFileList(), which stats
// only the new paths and leaves the scroll position and the selection alone —
// UltraFiler's sub-folder search shows its matches while the walk runs.
// A name filter (SetNameFilter) narrows the displayed listing to the entries
// whose name contains the text, without touching the disk — hosts wire a
// search field's onTextChanged to it for filter-as-you-type; while the filter
// hides every entry, a host-provided centered action button
// (SetFilterEmptyAction, e.g. "Search in sub folders") offers the escalation.
// A printable key pressed in the widget walks the listing Explorer-style:
// the first entry whose name starts with that character is selected, and the
// same key again moves on to the next such entry (wrapping around).
// Changes the user makes to a folder's content (create / paste / drop /
// rename / duplicate / delete / compress / extract) are reported through
// onFolderModified, apart from the rescan notification onFolderRefreshed; a
// move reports both the folder the entries arrived in and the ones they left.
// Copying, moving and deleting run on a background worker, so the display goes
// on painting and scrolling while they do; if one is still going two seconds
// later it gets a progress window with the percentage, the file being handled
// and Cancel. Anything quicker passes without a window at all. Packing and
// unpacking get the same window, immediately - those are never quick.
// Which file kinds show a real content preview instead of their type glyph is
// selectable per kind (Display > Thumbnails: Bitmaps, Vector graphics, 3D,
// PDF, Text, Docs, Spreadsheets, Videos, Audio, Fonts — all on by default), so
// a folder full of expensive files can be browsed with only the cheap previews
// switched on. Display > Detail view carries the same ten switches for the
// detail pane a host opens beside the display, and both sets take per-format
// exceptions, so one format can be excluded while its kind stays on. The ten
// kinds cover every media category the FileLoader inventory reports, which is
// what lets GetPreviewableFormats() list every format this build can open.
// The context menu's "Open with >" lists the applications the OS registers
// for the selected files (UltraCanvasFileAssociations, prewarmed in the
// background), the host's own entries, and an "Other application…" picker;
// the host can extend the context menu's Extras submenu via
// extrasMenuProvider. A folder can be drawn as an icon of the host's
// choosing rather than as the built-in folder shape (folderIconProvider).
// A folder drawn as the shape shows the first pictures inside it peeking out
// of the folder, Explorer-style (Display > Folder previews): the folder is
// listed by the same background workers that decode the thumbnails, and its
// previews are the ordinary thumbnails of those files.
// The displayed names keep their file extension or drop it, and a thumbnail
// tile can show the extension as a bar or a small tag over the foot of its
// icon box (Display > File extensions). Both are display-only: FilerEntry
// keeps the real name, so renaming, sorting and every file operation are
// unaffected.
// SetDetailsColumnVisible leaves Details columns out of the table.
// SetEntryFilter narrows what the listing shows to the entries a host
// predicate accepts - a file picker's "Files of type" filter.
// A picture whose thumbnail could not be made no longer shortens its row
// (the type glyph drawn instead keeps the full tile), and
// GetThumbnailCacheStats also counts the thumbnails still waiting, being
// made and given up on. A thumbnail job running past 20 s gets another
// worker started beside it, so one stuck file cannot stop every thumbnail.
// TextPreviewLines gives the lines a document's preview page shows - a
// PowerPoint deck's slide text too.
// GetBottomStripsHeight says how much of the bottom edge the info bar and
// the hidden-items notice take, for a host floating something in the corner.
// A remote folder being fetched or updated (remoteListingStatus) shows as a
// thin blue bar sliding along the foot of the file area - its entries, or an
// empty area, stay as they are - and the words go to the host's status line
// (GetListingPendingStatus, onListingPendingChanged).
// Version: 1.78.0 - SetHostView: a display type the host draws; OpenContextMenuAt
// Version: 1.77.0 - the scrollbars are the theme's (FilerStyle::scrollbarStyle for the three scrollbar colours):
//                  as wide as the person chose, stronger under the pointer, a click on the track turns a page
// Version: 1.76.0 - SetPreviewDownloadLimit, FetchForPreview: a thumbnail or text page of a file
//                  iCloud has not put on the device downloads it first, up to a size (iOS)
// Version: 1.75.0 - FetchEntriesThen, EntryNeedsFetching; FileOpItemCredit::failure: why a copy
//                  stopped when no error code says it (a file iCloud could not deliver)
// Version: 1.74.0 - SelectPaths: several entries as the selection
// Version: 1.73.0 - OnWheelTravel: a wheel event's measured travel scrolls the files
// Version: 1.72.0 - FilerEntry::unavailable: a file list's entry whose drive is away stays on
//                  display, greyed out (UnavailableEntry, onUnavailableUsed)
// Version: 1.71.0 - UpdateFileList / StatEntryForPath: a file list read on a worker thread put on
//                  display without looking its entries up again, the scroll position, the
//                  selection and the thumbnails kept; ActivateSelectedEntry
// Version: 1.70.1 - FileOperationCaption takes a FileOperationVerb, not an English word
// Version: 1.70.0 - every file question in the delete question's look: BuildOperationHead (the
//                  entry's icon, the question, the places as breadcrumbs), BuildOperationFigures
//                  (the strip, a wrapped reason), OperationPlace / OperationFigure; the summary
//                  takes places instead of a Markdown line
// Version: 1.69.0 - ReadForDisplay: an entry handed in by its path alone, read as the display
//                   lists it (type, icon, date) before an operation dialog lists it
// Version: 1.68.0 - the delete question in the progress window's look (BuildDeleteSummary): the
//                   entry's icon, the question and where, a strip of figures, the note in a
//                   tinted box (OperationDialogSpec::noteTone)
// Version: 1.67.0 - FilerEntry::notDownloaded: an iCloud file not on the device, fetched before it opens
// Version: 1.66.0 - onFolderActivated: a host can take a double-click / Enter on a folder over
//                   (UltraFiler's folder preview hands the step to the display beside it)
// Version: 1.65.0 - New Folder on a remote drive puts the folder up for renaming once the server
//                  has made it; a paste, a move and a rename carry the thumbnails along
//                  (ThumbnailDiskCache::CarryOver); RevealWhenListed, IsEntryOnScreen; Refresh
//                  waits for a rename being typed (IsRenaming, FinishRename)
// Version: 1.64.0 - NewDocumentIconPath, NewFolderIconPath: the menu icons of New's entries;
//                  New > and Open with > carry an icon on every entry
// Version: 1.63.0 - onClipboardSet: entries went to the clipboard (Copy / Cut), for a confirmation
// Version: 1.62.0 - CountTree, CountPasteTotals, DropFromPasteTotals: a copy of several entries
//                  counts them up front, so its window shows "done / total" and a time left
// Version: 1.61.1 - DetailsColumnTitle: the Details headings in the language shown
// Version: 1.61.0 - openMenuProvider: a host's entries right after "Open with" in a file's
//                  context menu (UltraFiler's "Edit in UltraPaint" / "Edit in ArtCreator")
// Version: 1.60.0 - SetFavoriteHighlight (FilerFavoriteHighlight: Fill, Border, Shade) and
//                  SetFavoriteHeartShown: how a favorite stands out beyond the heart
// Version: 1.59.1 - a rescan of the folder shown keeps the thumbnails, text pages, folder peeks and
//                  picture proportions of the files that did not change (PruneThumbnailCache)
// Version: 1.59.0 - IsDragInProgress; letting a selection rectangle go fires onSelectionChanged once
//                  more, so a host that waited for the drag to end sees the final selection
// Version: 1.58.0 - folderIconIsLineArt: a one-colour folder icon drawn in the view's text colour,
//                  so a black line icon reads on a dark theme
// Version: 1.57.0 - Run in background: onBackgroundProgress, HasBackgroundOperation,
//                  BringOperationToFront - a long operation's window gives way to the host's status bar
// Version: 1.56.0 - the progress window's figures: FileOperation and ArchiveJob count what is done
//                  (items, bytes) and take totals only from the counting the work does anyway;
//                  the route and Pause (FileOperation::paused, ArchiveJob::paused; ArchiveJobLook)
// Version: 1.55.0 - PendingExtract::existingChoice, kept and targetFolder (the Extract dialog's folder,
//                  asked about when it exists); DecideExistingFile; ExtractExistingChoice: what Extract into
//                  existing does with a file that is there already
// Version: 1.54.1 - BuildOperationEntryList: the summary's reason column takes the list's width
// Version: 1.54.0 - PasteReplaceCondition::IfOlder (bring an earlier version back);
//                  PasteConflictAction::KeepBothUnlessIdentical (no duplicate of a file that is there)
// Version: 1.53.0 - PasteReplaceCondition: Replace in the name-conflict question can replace only a
//                  file that is newer, bigger or different, chosen in a foldable options panel;
//                  the summary's "Copy skipped items again" has the same panel (ask, keep both,
//                  replace ...) and no longer re-skips everything under a standing Skip
// Version: 1.52.0 - RenderFileThumbnail: a word-processing document (odt, docx, doc) is its first
//                  page as laid out, not a page of its text lines
// Version: 1.51.0 - FilerStyle: toolGlyphColor / toolHoverColor / toolPressedColor (the hidden-items
//                  notice's gear) and scrollbarTrackColor / scrollbarThumbColor /
//                  scrollbarThumbHeldColor, from the theme in FromTheme
// Version: 1.50.0 - SetTransferDialogStyle: the move / copy question as a summary with the entry's icon
//          and breadcrumb paths (the default) or as two cards, source and destination
// Version: 1.49.1 - a text file's preview page is paper in either look: its text dark ink, not the theme's
// Version: 1.49.0 - FilerStyle::FromTheme, ApplyTheme: the widget follows the theme; a SetStyle by hand
//                   stops the following
// Version: 1.48.0 - the context menu's Refresh, and onRefreshRequested for a
//                  host that answers for remote folders from a cache
// Version: 1.47.1 - Includes UltraCanvasDialogTypes.h, not UltraCanvasModalDialog.h:
//                  the two headers no longer include each other
// Version: 1.47.0 - onFolderChangedOnDisk: the folder watch's re-listings, for a
//                  host's folder tree
// Version: 1.46.3 - Refresh() moves up to the nearest existing folder when the
//                  shown one was deleted (not when its volume went)
// Version: 1.46.2 - a delete, a move and a folder rename hold folder watches off
//                  the folders they change (UltraCanvasFolderWatchHold); a
//                  read-only folder on Windows is deleted without asking
// Version: 1.46.1 - RemoveTreeWithProgress removes through UltraCanvasFileRemoval
//                  and says why a removal failed (FileRemovalProblem): "in
//                  use" is no longer taken for a permission problem
// Version: 1.46.0 - RenderFileThumbnail: a file's content as a picture, for
//                  any caller (the thumbnail workers' switch, shared), with
//                  a page of first lines for text documents
// Version: 1.45.0 - FilerTarSettings (SetTarSettings): how Compress packs a
//                  TAR - each compressor's level, threads, zstd long mode, the
//                  header format, what of a file is kept, links, exclusions;
//                  every Compress menu entry's tooltip names the parameters it
//                  packs with (DescribeCompressParameters)
// Version: 1.44.0 - Details column splitters push the following columns
//                  (FilerColumnResizeMode::PushFollowing, the new default;
//                  SetDetailsColumnResizeMode) and the table scrolls sideways
//                  when it outgrows the view; the last column gets a splitter.
// Version: 1.43.0 - SetCaptionMaxLines / GetCaptionMaxLines, and
//                  FilerStyle::captionMaxLines 0 = no limit: a tile caption
//                  shows the full name over as many lines as it needs.
// Version: 1.42.0 - FormatSizeText: the display's own size formatting for a
//                  host's status bar; the hidden-items notice sits on the file
//                  area's background (no grey strip), its count beside the
//                  blue "Show hidden files" button, plus a gear for the
//                  host's settings (onHiddenNoticeSettings).
//                  GetSelectionInfo / onSelectionInfoChanged /
//                  SetInfoBarMenuItemVisible: a host can show the info bar's
//                  line in its own status bar instead.
// Version: 1.41.1 - the hover icon menu's Copy / Cut buttons flash green with
//                  a checkmark once done (FilerStyle::iconMenuDoneColor);
//                  its Cut is greyed out and inert on a
//                  drive, matching the context menu (IconMenuActionEnabled);
//                  both menus grey Rename / Delete on a drive whose host did
//                  not wire remoteRename / remoteDelete (CanRenameHere,
//                  CanDeleteHere)
// Version: 1.41.0 - a remote folder being fetched or updated: a thin blue bar
//                  at the foot of the file area (FilerStyle::loadingBarColor)
//                  in place of the "Loading folder" notice over it; the status
//                  line for the host (GetListingPendingStatus,
//                  onListingPendingChanged); remoteListingStatus is asked for a
//                  listing with entries too
// Version: 1.40.1 - TextPreviewLines reads a PowerPoint deck's slide text
// Version: 1.40.0 - RequestBackgroundStop / BackgroundStopped: a host can let the workers
//                  end before it destroys the widget
// Version: 1.39.2
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasProgressDialog.h"   // ProgressFigures (FilerBackgroundProgress)
#include "UltraCanvasContainer.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasFolderWatcher.h"
#include "UltraCanvasFileLock.h"
#include "UltraCanvasElevatedFileOperations.h"
#include "UltraCanvasFileRemoval.h"
#include "UltraCanvasArchiveRun.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasTextWrapping.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasThumbnailDiskCache.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <ctime>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "UltraCanvasDialogTypes.h"   // DialogType, DialogButtonRole (the operation dialogs), FileFilter

namespace UltraCanvas {

    class UltraCanvasProgressDialog;   // compress / extract progress window
    class UltraCanvasModalDialog;
    struct ModalDialogStyle;


    class UltraCanvasMenu;
    class UltraCanvasCollapsiblePanel;
    class UltraCanvasButton;
    class UltraCanvasTextInput;
    struct DialogConfig;

    // ===== PASTE NAME CONFLICTS =====
    // What to do with a pasted entry whose name already exists in the target
    // folder. KeepBoth gives the pasted entry the next free "name (2)" style
    // name — the behavior a paste without conflicts always has.
    enum class PasteConflictAction {
        KeepBoth,
        Replace,
        Skip,
        // Folders only: the pasted folder's entries go INTO the existing
        // folder, each of them asked about in turn when its own name is
        // taken there; nothing already in the existing folder is removed.
        // (Replace on a folder removes the existing folder first, with
        // everything in it that the pasted one does not have.)
        Merge,
        // Files only: Keep both, except for a pasted file identical to the
        // existing one (the same size and modified time), which is skipped -
        // no duplicate of a file that is there, and nothing overwritten.
        KeepBothUnlessIdentical
    };

    // When Replace replaces a FILE whose name is taken: always, or only when
    // the pasted file wins a comparison with the existing one - newer
    // (modified later), bigger, or different (another size or another
    // modified time). A file that does not win is left as it is and listed
    // in the summary at the end, with why. Folders are merged or replaced as
    // before; the files a merge brings in are compared one by one.
    // IfOlder is the other way round from IfNewer: the pasted file was
    // modified earlier - an earlier version brought back from a backup.
    enum class PasteReplaceCondition { Unconditionally, IfNewer, IfOlder, IfLarger, IfDifferent };

    // How the summary's "Copy skipped items again" answers a name that is
    // taken, chosen in its options panel: as the host's policy says (no
    // choice made), ask about each, keep both, or replace - unconditionally
    // or on a condition.
    enum class FilerRetryConflicts { Policy, Ask, KeepBoth, KeepBothUnlessIdentical, Replace };
    struct FilerRetryConflictAnswer {
        FilerRetryConflicts how = FilerRetryConflicts::Policy;
        PasteReplaceCondition condition = PasteReplaceCondition::Unconditionally;
    };

    // ===== WHAT THE HOST DECIDED ABOUT CONFLICTS AND FAILURES =====
    // Standing answers a host can give in place of the per-entry dialogs
    // (UltraFiler's Settings > Handling > File operations).
    // A name that is already taken: ask (the default), or always do the same.
    enum class FilerConflictPolicy { Ask, KeepBoth, Replace, Skip };
    // A folder pasted over a folder: merge without asking (the default - the
    // answer every file manager gives), or ask Merge / Replace / Skip.
    enum class FilerFolderConflictPolicy { Merge, Ask };
    // An entry that cannot be copied, moved or deleted: ask Try again / Skip
    // (the default), or skip it and list it in the summary at the end.
    enum class FilerProblemPolicy { Ask, SkipAndReport };

    // ===== HOW COMPRESS PACKS A TAR =====
    // The host's choices for the TAR formats of the context menu's Compress
    // (UltraFiler's Settings > Archives > TAR). ZIP and 7-Zip pack at their
    // library defaults and are not affected.
    enum class FilerTarHeaderFormat {
        Pax,    // POSIX.1-2001, pax extensions only where needed (default)
        Gnu,    // GNU tar's own
        Ustar   // POSIX.1-1988: names to 255 bytes, files to 8 GB
    };
    struct FilerTarSettings {
        // The level each compressor packs at, in its own range; the defaults
        // are the compressors' own.
        static constexpr int kMaxGzipLevel  = 9;    // 1-9
        static constexpr int kMaxBzip2Level = 9;    // 1-9
        static constexpr int kMaxXzLevel    = 9;    // 0-9
        static constexpr int kMaxZstdLevel  = 19;   // 1-19 (20+ needs --ultra memory)
        static constexpr int kMaxThreads    = 64;
        int gzipLevel  = 6;
        int bzip2Level = 9;
        int xzLevel    = 6;
        int zstdLevel  = 3;
        // Worker threads of xz and Zstandard (gzip and bzip2 have none);
        // 0 = one per core, xz/zstd -T0.
        int threads = 0;
        // Zstandard long-distance matching over a 128 MB window
        // (zstd --long=27): smaller archives of large, repetitive data.
        bool zstdLongMode = false;
        FilerTarHeaderFormat headerFormat = FilerTarHeaderFormat::Pax;
        // What is stored of each file: its own modification time (else the
        // packing time), its own permission bits (else 0644, folders 0755),
        // its owner and group (else 0 without names), and a symbolic link
        // as a link (else the file or folder it points to).
        bool keepTimestamps  = true;
        bool keepPermissions = true;
        bool keepOwner       = false;
        bool storeSymlinks   = true;
        // Entries left out of a packed folder: '*' / '?' patterns, ASCII
        // case-insensitive, matched against the name - or, holding a '/',
        // against the path below the packed folder. A selected item is
        // always packed.
        std::vector<std::string> excludePatterns;

        bool operator==(const FilerTarSettings&) const = default;
    };

    // ===== HOW THE FOLDER CONTENT IS PRESENTED =====
    enum class FilerViewType {
        Details,             // text columns: name, size, type, dates, attributes, info
        List,                // compact icon+name entries flowing into columns
        ThumbnailsSmall,     // thumbnail grids of growing tile size
        ThumbnailsMedium,
        ThumbnailsBig,
        ThumbnailsMaximized,
        BarSize,             // one bar per entry, length proportional to its size
        TreeMap,             // squarified treemap weighted by entry size
        GourceTree,          // force-directed tree (Gource style) — the host's, as View3D
        View3D               // 3D view — the host's (SetHostView); a notice without one
    };

    // ===== SORTABLE FIELDS =====
    enum class FilerSortField {
        Name,
        Size,
        Type,
        ModifiedDate,
        CreatedDate
    };

    // ===== DETAILS-VIEW COLUMNS =====
    // The columns of the Details table, left to right. Each one can be resized
    // by dragging the splitter on its right edge, or from code with
    // SetDetailsColumnWidth(). Note that Attributes and Info are not sortable
    // fields, which is why the columns have their own identifiers rather than
    // reusing FilerSortField.
    enum class FilerDetailsColumn {
        Name,
        Path,        // containing folder — only shown for a file list display
        Size,
        Type,
        ModifiedDate,
        CreatedDate,
        Attributes,
        Info
    };
    // Number of Details columns (the enum is contiguous and Info is last).
    constexpr size_t kFilerDetailsColumnCount =
            static_cast<size_t>(FilerDetailsColumn::Info) + 1;

    // ===== THUMBNAIL DATASET FIELDS =====
    // Extra per-file facts shown under the name in the thumbnail views. Combine
    // as a bitmask (Display > Dataset toggles them). Length applies to audio /
    // video, Dimensions to bitmaps; both are skipped for entries they don't fit.
    enum class FilerDatasetField : uint32_t {
        NoneData     = 0,
        Size         = 1u << 0,
        ModifiedDate = 1u << 1,   // "Edit date"
        CreatedDate  = 1u << 2,   // "Creation date"
        Attributes   = 1u << 3,
        Length       = 1u << 4,   // audio / video duration
        Dimensions   = 1u << 5    // bitmap width × height
    };

    // ===== COARSE FILE CATEGORY (drives icons / colors / type sorting) =====
    // Executable and Library are deliberately separate: a .exe is something
    // the user launches, a .dll is something a program loads. They sort apart,
    // they are named apart ("Program" against "Library"), and they are
    // coloured apart - one category for both is how a folder of libraries
    // came to look exactly like a folder of applications.
    enum class FilerFileCategory {
        Folder,
        Image,
        Vector,
        Model3D,       // 3D models (stl, obj, ply, gltf, ...)
        Audio,
        Video,
        Document,
        Text,
        Spreadsheet,
        Archive,
        Executable,    // programs and installers (exe, appimage, deb, ...)
        Library,       // loaded by a program, never launched (dll, so, ...)
        Font,          // font definition files (ttf, otf, woff, ...)
        Other
    };

    // ===== PREVIEWABLE FILE KINDS =====
    // Which kinds of file may be shown with a real content preview — a
    // picture rendered from the file itself — instead of the generic type
    // glyph. Combine as a bitmask; two independent sets of these switches
    // exist, and every kind is on in both by default:
    //
    //   * THUMBNAILS  (Display > Thumbnails) — the tile the widget draws for
    //     an entry. Switching a kind off makes its entries fall back to the
    //     type glyph immediately and stops the widget from reading those
    //     files at all, which is what makes browsing a folder of huge photos,
    //     videos or PDFs on a slow volume bearable.
    //   * DETAIL VIEW (Display > Detail view) — whether the host may open its
    //     detail pane (UltraFiler's preview pane) for a selected entry. The
    //     widget does not own that pane; it answers DetailViewEnabledFor() so
    //     one file manager setting governs both halves of the display.
    //
    // Each set additionally carries a per-format list (the "list of files"):
    // a single extension can be switched off while its kind stays on — see
    // SetThumbnailFormatEnabled() / SetDetailViewFormatEnabled().
    //
    // The kinds are grouped by what the preview costs to produce, not by
    // FilerFileCategory: PDF is split out of Documents because it renders a
    // page, and CSV / TSV count as Spreadsheets because they preview as a
    // cell grid (their file category stays Text). Together they cover every
    // MediaFormatCategory the FileLoader inventory reports, so every format
    // this build can open belongs to exactly one of them — which is what lets
    // the per-format lists be complete. Audio is the one kind with no
    // thumbnail producer at all (nothing here reads cover art yet); its
    // switches govern the detail view, where a host's viewer does play the
    // file, and its Thumbnails rows report themselves as unsupported. Fonts
    // is the one kind that lines up exactly with its FilerFileCategory, and
    // it carries both halves: FreeType rasterizes a line of a font's own
    // glyphs for the tile (UltraCanvasFontFile.h), and the detail view opens
    // the glyph browser (UltraCanvasFontViewer.h) - neither needing the font
    // to be installed.
    enum class FilerPreviewType : uint32_t {
        NonePreview    = 0,
        Bitmaps        = 1u << 0,   // png / jpeg / gif / webp / tiff / ...
        VectorGraphics = 1u << 1,   // svg / eps / cdr / xar
        Models3D       = 1u << 2,   // stl (rendered), other 3D formats
        PDF            = 1u << 3,   // first page of the document
        Text           = 1u << 4,   // txt / log / json / xml / source code / ...
        Docs           = 1u << 5,   // odt / doc / docx / rtf / md / html / tex
        Spreadsheets   = 1u << 6,   // ods / xls / xlsx / csv / tsv
        Videos         = 1u << 7,   // poster frame of the clip
        Audio          = 1u << 8,   // mp3 / flac / wav / ... (detail view only)
        Fonts          = 1u << 9    // ttf / otf / woff / ... — its own glyphs
    };
    // Every previewable kind — the default of both switch sets.
    constexpr uint32_t kFilerAllPreviewTypes = 0x3FFu;

    // ===== ONE FORMAT OF THE "LIST OF FILES" =====
    // What GetPreviewableFormats() reports: every file format the two switch
    // sets can address, so a settings page can list them without repeating
    // the widget's tables. `thumbnailSupported` says whether THIS build can
    // actually produce a thumbnail for the format (no PostScript loader, no
    // PDF plugin, no video backend → false): a list can grey those out
    // instead of offering a switch that changes nothing.
    struct FilerFormatInfo {
        std::string      extension;    // lowercase, without the leading dot
        std::string      label;        // "EPS", "CorelDRAW", "PNG", ...
        FilerPreviewType kind = FilerPreviewType::NonePreview;
        bool             thumbnailSupported = false;
    };

    // Which of the two switch sets an API or a menu hook is about.
    enum class FilerPreviewTarget {
        Thumbnails,   // Display > Thumbnails — the tiles of the file display
        DetailView    // Display > Detail view — the host's preview pane
    };

    // ===== THE EXTENSION TAG OF A THUMBNAIL TILE =====
    // What a tile shows about the file type besides its name (Display >
    // File extensions). Independent of whether the name itself still carries
    // the extension: a display that hides ".exe" in the name can put it back
    // as a tag under the icon, which is where the eye looks for the type
    // anyway — and a display that keeps it in the name can carry the tag too.
    //   NoneBadge — nothing besides the name (the default).
    //   Bar       — a strip across the foot of the icon box with the
    //               extension in a tag at its right end.
    //   Icon      — the tag alone, in the icon box's bottom-right corner.
    // Only the tile-shaped views (the four thumbnail grids) draw it; the row
    // views have a Type column and a whole row width for the name.
    enum class FilerExtensionBadge {
        NoneBadge,
        Bar,
        Icon
    };

    // ===== HOW A FAVORITE STANDS OUT =====
    // Beyond the heart (SetFavoriteHeartShown), a favorite entry
    // (SetFavoriteMarkProvider) can carry one of these, in the colour
    // SetFavoriteHighlight gives:
    //   NoHighlight — nothing more (the default).
    //   Fill        — the whole item, picture and name, on a solid colour; the
    //                 name and columns turn white or dark, whichever reads.
    //   Border      — a 2 px frame around the item.
    //   Shade       — the colour at the top, fading out towards the bottom.
    // A selected item keeps the selection colour (a border still shows on
    // it); a treemap cell, whose colour is its file type, only takes the
    // border.
    enum class FilerFavoriteHighlight {
        NoHighlight,
        Fill,
        Border,
        Shade
    };

    // ===== HOW A DETAILS COLUMN SPLITTER RESIZES =====
    // What dragging the splitter on a Details column's right edge does:
    //   PushFollowing      — only that column changes width; the columns after
    //                        it move along, keeping their own widths. A table
    //                        wider than the view scrolls sideways (the
    //                        default, as in Explorer and the Finder).
    //   SplitWithNeighbour — the width the column gains is taken from the
    //                        column after it, so the table always spans the
    //                        view exactly (split-pane style, the only
    //                        behaviour before PushFollowing was added).
    enum class FilerColumnResizeMode {
        PushFollowing,
        SplitWithNeighbour
    };

    // ===== WHICH ICONS A FILE DISPLAY DRAWS =====
    // Display > File icons. What an entry with no picture of its own is
    // drawn with — the file kinds that thumbnail as their content, and the
    // programs and shortcuts that carry an icon inside them, are unaffected
    // and look the same under both settings.
    //   Simple              — the widget's own icons: the folder shape and
    //                         the coloured sheet with the extension on it.
    //                         The default, and the only thing earlier
    //                         releases drew. Identical on every platform,
    //                         and needs nothing installed.
    //   HostOperatingSystem — what THIS desktop draws for the type: the
    //                         shell's icon on Windows, Finder's on macOS, the
    //                         icon theme's on Linux/BSD, so a folder listing
    //                         matches the rest of the desktop. Resolved once
    //                         per file type on a background thread (see
    //                         UltraCanvasHostFileIcons.h); until the answer
    //                         lands — and on a system that has no icon for
    //                         the type, or no desktop to ask at all — the
    //                         simple icon is drawn, so the display is never
    //                         empty and never blocks on a lookup.
    enum class FilerFileIconStyle {
        Simple,
        HostOperatingSystem
    };

    // ===== ASKING BEFORE A DROP IS CARRIED OUT =====
    // Whether dropping dragged files into a folder asks first. A drag is the
    // one file operation that can be started by accident - a press that
    // wandered a few pixels - and the drop is done before it is noticed, so
    // the host can have the widget confirm it.
    //   NeverConfirm — carry the drop out straight away (the default, and
    //                  what every earlier release did).
    //   MoveOnly     — ask only when the drop moves the files, the case that
    //                  changes where they live; a copy is carried out.
    //   AlwaysConfirm — ask for every drop, copies included.
    enum class FilerDropConfirmation {
        NeverConfirm,
        MoveOnly,
        AlwaysConfirm,
        CopyOnly       // ask only when the drop copies (a move is carried out)
    };

    // ===== HOW THE MOVE / COPY QUESTION LOOKS =====
    // The question a drop or a Cut + Paste asks (SetDropConfirmation) says
    // the same thing in either style - what is going, from where, into which
    // folder, how much - and offers the same answers.
    //   Summary — the entry's icon beside the question with its type and
    //             size under it, then From and Into as two breadcrumb rows:
    //             the part of the path both share is quiet, the folder each
    //             ends in is bold. Move, Copy and Cancel as buttons.
    //   Cards   — what is going and the folder it goes into as two cards
    //             with an arrow between them, the folder they are in on one
    //             line under them. The verb that was asked for and Cancel as
    //             buttons; the other verb sits apart, at the left of the bar.
    enum class FilerTransferDialogStyle {
        Summary,
        Cards
    };

    // ===== WHAT A DELETE DOES =====
    // The choice the delete confirmation offers as two radio buttons, and the
    // one it opens on: Del opens on MoveToTrash, Shift+Del on Permanently -
    // the keys Windows Explorer gives the two. Where the trash cannot take the
    // victims (UltraCanvasTrash is missing on this platform, the entries are
    // inside an archive or on a remote drive) the dialog offers Permanently
    // only, and says why.
    enum class FilerDeleteMode {
        MoveToTrash,   // into the Recycle Bin / Trash, restorable from there
        Permanently    // removed from the disk; cannot be undone
    };

    // ===== THE HIDDEN-ITEMS NOTICE =====
    // When the strip along the foot of the display says what the listing is
    // leaving out. A display that drops entries without a word is how a user
    // comes to believe a folder is empty - but announcing the platform's
    // hidden files in every folder that holds a dot name is noise, which is
    // what the middle case is for.
    //   NoNotice      - no strip (the default).
    //   WhenIgnored   - only while the ignored-name patterns
    //                   (SetIgnoredNamePatterns) dropped something: the
    //                   display is holding back what a *setting* hid, which
    //                   the user has no other way of noticing.
    //   WhenAnyHidden - whenever the listing leaves anything out at all,
    //                   hidden entries and a curated home folder's subfolders
    //                   included.
    // (The plain words "None" and "Always" are X11 macros, which is why the
    // enumerators are spelled out - see FilerExtensionBadge::NoneBadge.)
    enum class FilerHiddenNotice {
        NoNotice,
        WhenIgnored,
        WhenAnyHidden
    };

    // ===== WHAT A FILE TYPE FILTER DOES WITH THE OTHER FILES =====
    // SetFileTypeFilter() names the file types a host is interested in - the
    // extensions a load or save dialog's filter dropdown stands for. The
    // files of every other type are then either left out of the listing, as
    // a file dialog does, or kept in it and drawn greyed out - name and
    // thumbnail alike - so the user still sees what else the folder holds
    // ("the photo IS here, it is just not a PNG") while the picks on offer
    // stand out. Folders are never filtered: they are the way to the files.
    enum class FilerTypeFilterMode {
        Hide,         // other types are not listed (a dialog's usual behaviour)
        ShowDimmed    // other types stay listed, greyed out and not activatable
    };

    // ===== ONE ENTRY OF THE DISPLAYED FOLDER =====
    struct FilerEntry {
        std::string name;            // file / folder name (no path)
        std::string path;            // full path
        std::string extension;       // lowercase, without the leading dot
        std::string typeName;        // "Folder", "PNG Image", "ZIP Archive", ...
        FilerFileCategory category = FilerFileCategory::Other;

        bool isDirectory = false;
        bool isHidden    = false;
        bool isReadOnly  = false;
        bool isSymlink   = false;
        bool isArchive   = false;    // browsable archive (zip / 7z / ...)
        // An entry inside an archive whose recorded Unix mode carries an
        // execute bit - what makes it a program on a POSIX host (see
        // IsRunnableArchiveEntry). Always false for a file on disk.
        bool archiveExecutable = false;
        // A Windows shortcut (.lnk) the widget could read: `linkTarget` is
        // the file it points at as THIS host opens it, empty when the target
        // is not on this machine (or is a shell item rather than a file).
        // The entry's category and icon come from that target, so a shortcut
        // to a program is drawn with the program's own icon.
        bool isShortcut  = false;
        // A directory the platform presents as one object rather than as a
        // folder: a macOS ".app" and its relatives. It is still a directory
        // on disk, but it is drawn with the application's icon, named by the
        // application, and activated by launching it.
        bool isBundle    = false;
        // A file a cloud provider (iCloud Drive) keeps elsewhere and has not
        // put on this device: listed under its own name and size from the
        // provider's stand-in, and fetched before it is opened (iOS).
        bool notDownloaded = false;
        // An entry of a file list (UpdateFileList) the host keeps although it
        // is not there now - a bookmark into a drive that is not connected.
        // It is drawn greyed out and can be selected, but not opened, copied,
        // dragged, renamed or deleted: those go to onUnavailableUsed. The
        // widget does not look for it on the disk; the host says when it is
        // back, with the next UpdateFileList. Always false for what a folder
        // lists.
        bool unavailable = false;
        std::string linkTarget;
        // The name a shortcut calls itself, when that is not its file name:
        // a desktop entry's `Name=` ("Firefox Web Browser" for a file called
        // org.mozilla.firefox.desktop). The file display draws this instead
        // of the file name; renaming, sorting and every file operation still
        // use `name`, which is what is actually on disk. Empty for a
        // shortcut whose file name is its name, which is every .lnk.
        std::string linkDisplayName;

        uint64_t size = 0;           // bytes (uncompressed)
        uint64_t compressedSize = 0; // bytes inside an archive (0 = not compressed)
        // Size used by the size-weighted views (BarSize / TreeMap): for
        // directories this is a lazily computed recursive size, else == size.
        uint64_t effectiveSize = 0;

        std::time_t modifiedTime = 0;
        std::time_t createdTime  = 0;

        std::string attributes;      // compact attribute string, e.g. "D", "RH"
        std::string info;            // extra info column: play duration of audio /
                                     // video, compression factor of archives, ...
        std::string thumbnailPath;   // explicit thumbnail; images fall back to path
    };

    // ===== "NEW >" DOCUMENT KINDS =====
    // The context menu's New submenu offers these; a default set (Text, Doc,
    // Spreadsheet, Bitmap, Vector, Audio, Video) is installed by the widget and
    // can be replaced via SetNewDocumentTypes().
    struct FilerNewDocumentType {
        std::string label;          // menu label, e.g. "Spreadsheet" - the text
                                    // shown, so already in the reader's language
        std::string extension;      // created file extension, e.g. "ods"
        std::string templatePath;   // optional file copied as the new document;
                                    // empty = an empty file is created
        std::string fileName;       // the new file's name without extension, e.g.
                                    // TrC("file name", "New spreadsheet"); empty =
                                    // TrF("New {0}", label). A whole name per kind
                                    // translates; "New " + a label does not
    };

    // ===== A FINISHED COPY / MOVE =====
    // What a paste, a drop or a Move to / Copy to amounted to, handed to
    // UltraCanvasFilerWidget::onTransferFinished once the operation is over
    // (its windows closed, the folders refreshed). The counts are of the
    // entries the user chose - a folder is one item however much it holds.
    // A long operation sent to the background from its progress window ("Run
    // in background"): what the host shows of it instead - a status-bar gauge
    // and a line - reported on every tick while it runs, and once more with
    // `active` false when it has ended or come back to its window.
    struct FilerBackgroundProgress {
        bool active = false;
        std::string title;          // "Copying", "Extracting"
        std::string from;           // the route: "ULTRA OS" -> "Projekte"
        std::string to;
        double fraction = -1.0;     // 0..1; negative: no total known
        std::string currentFile;
        ProgressFigures figures;
        bool paused = false;        // paused before it went to the background
    };

    struct FilerTransferResult {
        bool moved = false;          // a move; false = a copy
        bool cancelled = false;      // stopped from the progress window
        size_t items = 0;            // entries that arrived
        size_t files = 0;            // ... of them files
        size_t folders = 0;          // ... of them folders
        size_t skipped = 0;          // entries that did not (see the summary)
        std::string firstName;       // the entry's name when items == 1
        std::string destination;     // the folder they went into
        // The same as one sentence for a status line: "\"report.pdf\" moved
        // to \"alt\"", "3 files copied to \"alt\"", "Copy cancelled - 2 of 5
        // items copied to \"alt\"". Empty when nothing was asked to go anywhere
        // (a cut pasted back into its own folder).
        std::string message;
    };

    // ===== A FINISHED DELETE =====
    // What a delete amounted to, handed to UltraCanvasFilerWidget::
    // onDeleteFinished once it is over - to the trash or for good, walked to
    // its end or cancelled. Counted like FilerTransferResult: the entries the
    // user chose, a folder once however much it held.
    struct FilerDeleteResult {
        bool toTrash = false;        // moved to the trash; false = removed for good
        bool cancelled = false;      // stopped from the progress window or a problem dialog
        size_t items = 0;            // entries that are gone
        size_t files = 0;            // ... of them files
        size_t folders = 0;          // ... of them folders
        size_t skipped = 0;          // entries that stayed (see the summary)
        std::string firstName;       // the entry's name when items == 1
        std::string trashName;       // "Trash", "Recycle Bin" - TrashDisplayName()
        // The same as one sentence for a status line: "\"report.pdf\" moved
        // to the Trash", "3 files deleted", "Delete cancelled - 2 of 5 items
        // moved to the Trash", "3 of 5 items deleted (2 left)". Empty when
        // nothing was deleted or asked about.
        std::string message;
    };

    // ===== "OPEN WITH >" APPLICATION =====
    struct FilerOpenWithApp {
        std::string label;
        std::string iconPath;
        std::function<void(const std::vector<FilerEntry>&)> onOpen;
    };

    // ===== VISUAL STYLE =====
    struct FilerStyle {
        Color backgroundColor      = Color(255, 255, 255, 255);
        Color textColor            = Color(32, 32, 36, 255);
        Color secondaryTextColor   = Color(120, 120, 126, 255);
        Color headerBackground     = Color(245, 245, 247, 255);
        Color headerTextColor      = Color(70, 70, 76, 255);
        Color gridLineColor        = Color(232, 232, 236, 255);
        Color hoverColor           = Color(238, 244, 252, 255);
        Color selectionColor       = Color(208, 228, 250, 255);
        Color selectionBorderColor = Color(60, 140, 220, 255);
        Color barColor             = Color(90, 160, 235, 255);
        Color barBackground        = Color(240, 240, 244, 255);
        // The thin bar sliding along the foot of the file area while a remote
        // folder is fetched or updated (remoteListingStatus): the accent blue.
        Color loadingBarColor      = Color(37, 99, 235, 255);
        Color iconMenuBackground   = Color(50, 50, 56, 205);
        Color iconMenuGlyphColor   = Color(255, 255, 255, 235);
        // The hover icon menu's Copy / Cut button flashes this colour, with a
        // checkmark in place of its glyph, once the files are on the clipboard.
        Color iconMenuDoneColor    = Color(22, 163, 74, 235);
        Color renameFieldColor     = Color(255, 255, 255, 255);
        Color renameBorderColor    = Color(60, 140, 220, 255);
        // Text (and caret) of the inline rename editor. A dark gray rather
        // than the near-black of a displayed name, so an entry being edited
        // reads as being edited.
        Color renameTextColor      = Color(60, 60, 66, 255);
        Color infoBarBackground    = Color(245, 245, 247, 255);
        Color infoBarTextColor     = Color(50, 50, 56, 255);
        // The extension tag drawn on a thumbnail tile (Display >
        // File extensions): the strip of the Bar variant, and the tag itself,
        // which both variants share.
        Color extensionBarBackground  = Color(190, 190, 196, 235);
        Color extensionTagBackground  = Color(80, 80, 86, 235);
        Color extensionTagTextColor   = Color(255, 255, 255, 240);
        // The small tool button beside the hidden-items notice (its gear):
        // the glyph, and the button's fill under the pointer and held down.
        Color toolGlyphColor       = Color(85, 85, 92, 255);
        Color toolHoverColor       = Color(232, 232, 236, 255);
        Color toolPressedColor     = Color(218, 218, 224, 255);
        ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());

        std::string fontFamily;          // empty = system default
        float fontSize        = 12.0f;   // Windows standard UI size (9pt @ 96dpi)
        float smallFontSize   = 11.0f;

        int detailsRowHeight  = 24;      // details / bar-size row height
        int listRowHeight     = 22;      // list mode row height
        int listColumnWidth   = 220;     // list mode column width
        int outerPadding      = 8;
        int tileGap           = 10;      // thumbnail grid gap
        int captionHeight     = 20;      // thumbnail caption strip (first line)

        // Name wrapping in the caption of a thumbnail tile / treemap cell: a
        // name wider than the tile continues on the next line, up to
        // captionMaxLines lines (1 = the old single-line, tail-ellipsized
        // caption; 0 = no limit, the full name is always shown). What still
        // does not fit is dropped from the *front* of the last line, which
        // then opens with "…" so the end of the name — its extension — stays
        // readable. Every line past the first adds captionLineHeight to the
        // tile. SetCaptionMaxLines() changes it without a whole SetStyle().
        int captionMaxLines   = 2;
        int captionLineHeight = 0;       // 0 = derived from smallFontSize

        // The theme's roles over a base's own shape (heights, gaps, the
        // caption rule): the well for the file area, ink and muted ink for
        // the names and their details, the panel for the header, the info
        // bar and a bar's background with ink on it, hairlines for the
        // grid, the hover fill, the soft accent for the selection with the
        // accent round it, the accent for the bars, the well with the accent
        // for the rename editor; muted ink for the notice's gear on the hover
        // and pressed fills; the scroll bars as a veil over the well (a shade
        // off it for the track, the muted ink for the thumb, the ink while it
        // is dragged); the interface font at the body size, the
        // small text at the caption size. The hover icon menu and the
        // extension tag keep their own dark overlays unless a theme names
        // "filer.icon-menu", "filer.on-icon-menu", "filer.icon-menu-done",
        // "filer.extension-bar", "filer.extension-tag" and
        // "filer.on-extension-tag"
        static FilerStyle FromTheme(const UltraCanvasTheme& theme, const FilerStyle& base);
        static FilerStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, FilerStyle()); }
        static FilerStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

        // Words are kept whole. A name is broken *inside* a word only when it
        // has to be, and never where that would leave captionBreakTolerance
        // characters or fewer on either side of the break: cutting "CoderBox"
        // into "CoderBo" / "x" buys the line a single character. 0 breaks a
        // word wherever it stops fitting (the behaviour before 0.3.79).
        // captionOverflowSlack is how far a line may run past the caption
        // width to keep a word — or a whole last line — in one piece; the
        // caption is inset from the tile edge, so those pixels are free.
        // 0 derives it from smallFontSize.
        int captionBreakTolerance = 3;
        int captionOverflowSlack  = 0;
        // A name written in PascalCase / camelCase counts as the words it is
        // made of: a line may end right before an upper-case letter that
        // opens a new word, so "UltraCanvasTexter.exe" wraps as "UltraCanvas"
        // / "Texter.exe" instead of "UltraCanva" / "sTexter.exe". Off, only
        // the separators (space, -, _, ., …) end a word.
        bool captionCamelCaseBreaks = true;

        // Thumbnail tile edge for the four thumbnail view types.
        int thumbnailSmall     = 72;
        int thumbnailMedium    = 110;
        int thumbnailBig       = 170;
        int thumbnailMaximized = 260;

        // Scale of the folder glyph inside a thumbnail tile's image box
        // (1.0 = fill the box like the file glyphs; UltraFiler uses 0.7).
        float folderIconScale  = 1.0f;

        int iconMenuButtonSize = 20;     // hover icon-menu button edge
        int infoBarHeight      = 26;     // selection info bar under the entries
        // Height of the extension tag / bar on a thumbnail tile. It is drawn
        // over the foot of the icon box, so it never changes a tile's height.
        // 0 = derived from smallFontSize.
        int extensionBadgeHeight = 0;

        // Column splitters of the Details / List / BarSize views. They reuse
        // UltraCanvasSplitPane's divider styling so a resizable Filer column
        // looks and drags exactly like a split-pane divider; splitterHitMargin
        // widens the grab area beyond the painted strip.
        SplitPaneStyle columnSplitter;

        FilerStyle() {
            columnSplitter.splitterThickness = 3;
            columnSplitter.splitterHitMargin = 3;
            columnSplitter.splitterColor = Color(226, 226, 230, 255);
        }
    };

    // ===== A FILE'S PICTURE =====
    // A file's content as a small picture, made the way the Filer's tiles
    // make theirs: a photo or drawing itself, a PDF's or a word-processing
    // document's (Word, LibreOffice) first page, a book's cover, a 3D model,
    // a font specimen, a video's poster frame, the preview a layered image
    // carries - and for another text document (Markdown, RTF, a
    // spreadsheet, plain text) a page with its first lines.
    // `width` x `height` are logical pixels, drawn at `scale` device pixels
    // each. Blocking - it decodes and renders - so call it from a worker
    // thread. nullptr when this build can make no picture of the format (a
    // program, an archive, audio): the caller shows the type's icon.
    std::shared_ptr<UCPixmap> RenderFileThumbnail(const std::string& path, int width, int height,
                                                  float scale = 1.0f);

    // ===== THE FILER ELEMENT =====
    // Self-rendered (Album pattern): rows, tiles, treemap cells, the hover icon
    // menu and the scrollbar are all painted inside Render() rather than being
    // child elements, so a folder with thousands of entries stays cheap.
    class UltraCanvasFilerWidget : public UltraCanvasContainer {
    public:
        UltraCanvasFilerWidget(const std::string& identifier,
                               float x, float y, float w, float h);

        UltraCanvasFilerWidget(const std::string& identifier, float w, float h)
            : UltraCanvasFilerWidget(identifier, -1, -1, w, h) {}

        explicit UltraCanvasFilerWidget(const std::string& identifier)
            : UltraCanvasFilerWidget(identifier, -1, -1, -1, -1) {}

        ~UltraCanvasFilerWidget() override;

        // ===== RETIRING =====
        // The destructor waits for every background worker - thumbnails,
        // previews, media probes, folder statistics, prefetch, the folder
        // watch, a running file operation or archive job - and one busy with
        // a slow file holds the thread that destroys the widget for as long.
        // A host that drops a display while the UI runs (a closed tab) asks
        // them to stop first, keeps the widget, and destroys it once
        // BackgroundStopped() says they are all gone - the destructor's waits
        // are then instant. A file operation or archive job still running is
        // told to stop as its own Cancel would, and nothing reports back.
        // Never blocks. The widget must not be shown or used afterwards.
        void RequestBackgroundStop();
        // True once every worker thread the widget started has returned.
        bool BackgroundStopped() const;

        // ===== FOLDER =====
        void SetPath(const std::string& folderPath);   // scans + displays the folder
        const std::string& GetPath() const { return currentPath; }
        // What the remote folder shown is waiting for (remoteListingStatus):
        // empty when nothing is being fetched for it.
        const std::string& GetListingPendingStatus() const { return listingPendingStatus; }
        // Rescans the current folder. When the folder shown is gone - deleted
        // or renamed by another display or another program - it moves up to
        // the nearest folder above it that is still there (SetPath, so
        // onPathChanged reports it). A folder whose volume went with it (a
        // USB stick pulled out, a share dropped) is waited for instead: the
        // display stays on it and re-lists itself when the volume returns.
        // While a name is being typed in the inline rename editor the rescan
        // is held, and runs once the rename ends - committed or cancelled -
        // so a host that refreshes on its own schedule (uploads to a drive
        // landing, a folder watch, a copy finishing) does not throw the name
        // away. Several held refreshes run as one.
        void Refresh();
        // True while the inline rename editor is open.
        bool IsRenaming() const { return renamingIndex >= 0; }
        // Ends the inline rename as Enter (`commit`) or Escape does; nothing
        // when no rename is open.
        void FinishRename(bool commit);

        // ===== FILE LIST (SEARCH RESULTS) =====
        // Display an explicit list of paths (e.g. search results) instead of
        // the folder listing, in the current view mode. The Details view adds
        // a Path column after the name, showing each entry's containing
        // folder. GetPath() keeps returning the folder shown before; SetPath()
        // returns to the normal folder display. Refresh() re-stats the list
        // (vanished files drop out). Pair with SetOpenPathMenuItemVisible()
        // to let the context menu open an entry's containing folder.
        void ShowFileList(const std::vector<std::string>& paths);
        bool IsShowingFileList() const { return fileListMode; }
        // What an empty file list says in the middle of the display instead of
        // "No entries" - a search can say what it looked through and what it
        // left out. Lines are separated by '\n'. ShowFileList() resets it, so
        // set it after the list it describes; "" restores "No entries".
        void SetFileListEmptyMessage(const std::string& message);

        // Adds paths to the file list already on display, stat-ing only the
        // new ones and leaving the scroll position and the selection alone —
        // for a list that is still being produced (UltraFiler's sub-folder
        // search shows its matches while the walk continues). Handing the
        // whole grown list to ShowFileList() instead would re-stat everything
        // per batch and jump the view back to the top. Called before any
        // ShowFileList() it behaves like one.
        void AppendToFileList(const std::vector<std::string>& paths);

        // Reads what a file list shows of `path` - name, sizes, dates, type -
        // into `e`; false when nothing is there. Uses no widget and is safe on
        // a worker thread, which is where a list from all over the filesystem
        // is best read: a share that is gone can take many seconds to say so.
        static bool StatEntryForPath(const std::string& path, FilerEntry& e);
        // An entry for a path that is not there now (FilerEntry::unavailable):
        // its name, and the type and icon the name says. Safe on a worker
        // thread too.
        static FilerEntry UnavailableEntry(const std::string& path, bool isDirectory);
        // The file list on display becomes `read`, in that order: entries the
        // caller has read with StatEntryForPath(). Unlike ShowFileList() it
        // does not look them up on the disk again, and what the user is
        // looking at stays: the scroll position, the selection on the entries
        // still listed, the thumbnails of the files that did not change. For
        // a list kept current in the background (UltraFiler's History). While
        // a name is being typed the update waits for the rename to end, as
        // Refresh() does. With `fromTop` - and on a display that shows no file
        // list yet - the list starts at its top with nothing selected, the
        // thumbnails still kept: a view that is opened, not brought up to date.
        void UpdateFileList(std::vector<FilerEntry> read, bool fromTop = false);

        // Show a file list exactly in the order the paths were handed over
        // instead of sorting it — for lists whose order is the information
        // (a most-recently-used history, a ranked result list). While this is
        // on, sorting is inert for the file-list display (SetSort and the
        // Details column headers leave the order alone); a folder listing is
        // always sorted.
        void SetFileListOrderPreserved(bool preserved);
        bool IsFileListOrderPreserved() const { return preserveFileListOrder; }

        // ===== NAME FILTER (filter-as-you-type) =====
        // Case-insensitive substring filter over the displayed names: while
        // set, only the matching entries are listed (folder listing and file
        // list alike). The narrowed listing is re-derived from the already
        // scanned entries — no disk rescan per keystroke — and "" shows
        // everything again. SetPath() clears the filter: it belonged to the
        // listing it was typed against. Hosts wire a search field's
        // onTextChanged to this for filter-as-you-type.
        void SetNameFilter(const std::string& filter);
        const std::string& GetNameFilter() const { return nameFilter; }
        // Centered action button shown instead of the plain "no matches"
        // notice while the filter hides every entry — UltraFiler puts
        // "Search in sub folders" there to escalate the filter into its
        // recursive search. An empty label (or callback) shows the plain
        // notice again.
        void SetFilterEmptyAction(const std::string& label,
                                  std::function<void()> action);

        // ===== FILE TYPE FILTER (load / save dialogs) =====
        // Narrows the listing to the files whose extension is in
        // `extensions` (matched lowercase, with or without the leading dot;
        // "*" or an empty list means every file and ends the filter). What
        // happens to the other files is the mode's call: Hide leaves them out
        // of the listing the way a file dialog does, ShowDimmed keeps them in
        // it greyed out - text and thumbnail - and refuses to activate them
        // (double-click / Enter do nothing, onFileActivated never fires for
        // one), while they can still be selected and looked at. Folders
        // always pass: they are how the user reaches the files (an archive is
        // dimmed like any other file, but a double-click still enters it the
        // way it enters a folder). The filter survives SetPath(), rescans and
        // the name filter (both apply), so a dialog sets it once and
        // navigates. A dialog hands over the FileFilter its dropdown picked
        // (UltraCanvasDialogTypes.h) through the second overload.
        void SetFileTypeFilter(const std::vector<std::string>& extensions,
                               FilerTypeFilterMode mode = FilerTypeFilterMode::Hide);
        void SetFileTypeFilter(const FileFilter& filter,
                               FilerTypeFilterMode mode = FilerTypeFilterMode::Hide) {
            SetFileTypeFilter(filter.extensions, mode);
        }
        void ClearFileTypeFilter() {
            SetFileTypeFilter(std::vector<std::string>{}, fileTypeFilterMode);
        }
        bool HasFileTypeFilter() const { return !fileTypeExtensions.empty(); }
        const std::vector<std::string>& GetFileTypeFilter() const { return fileTypeExtensions; }
        // Switches between hiding and dimming the other types without
        // restating the extensions.
        void SetFileTypeFilterMode(FilerTypeFilterMode mode);
        FilerTypeFilterMode GetFileTypeFilterMode() const { return fileTypeFilterMode; }
        // Whether `e` is one of the files the filter asks for (true for every
        // folder, and for everything while no filter is set). A dialog's OK
        // button asks this about the selection; a dimmed entry answers false.
        bool EntryPassesFileTypeFilter(const FilerEntry& e) const;
        // How many files the last listing left out (Hide) or dimmed
        // (ShowDimmed) because of the type filter. A Hide listing with every
        // file filtered out says so instead of "Folder is empty!".
        int GetTypeFilteredCount() const { return typeFilteredCount; }
        // The alpha a dimmed entry is drawn with (0..1); 0.38 by default.
        void SetDimmedEntryOpacity(double opacity);
        double GetDimmedEntryOpacity() const { return dimmedEntryOpacity; }

        // ===== TYPE-AHEAD (single-letter keyboard navigation) =====
        // Selects the next entry — after the current selection, wrapping
        // around — whose name starts with `ch` (case-insensitive); when the
        // current selection does not start with `ch`, the first such entry.
        // This is what a printable key pressed in the widget does, so
        // pressing "a" repeatedly walks through every entry starting with
        // "a"; hosts can also route keys here from a window-level filter.
        // False when no displayed entry matches.
        bool SelectNextEntryStartingWith(char ch);

        // ===== VIEW =====
        void SetViewType(FilerViewType type);
        FilerViewType GetViewType() const { return viewType; }

        // A display type the host draws: while `type` is chosen, `view` fills
        // the file area in place of the widget's own drawing (above the info
        // bar, which stays). It is a child of the widget and painted with it,
        // so it reads what to show as it paints - GetPath(), GetEntries(),
        // GetSelectionIndices() - and every change of those repaints it. It
        // gets the mouse where it lies, and the keys the widget is handed
        // before the widget does: a key its OnEvent answers false for (Delete,
        // Ctrl+C) acts on the selection as in every other type. Null takes
        // the type back.
        void SetHostView(FilerViewType type, std::shared_ptr<UltraCanvasUIElement> view);
        std::shared_ptr<UltraCanvasUIElement> GetHostView(FilerViewType type) const;
        // The widget's context menu, for the entries selected now (none: the
        // folder's own) - what a right-click in a host view opens.
        // `localPoint` is in the widget's own coordinates.
        void OpenContextMenuAt(const Point2Di& localPoint) { OpenContextMenu(localPoint); }

        void SetSort(FilerSortField field, bool ascending);
        void SetSortField(FilerSortField field) { SetSort(field, sortAscending); }
        void SetSortAscending(bool ascending)   { SetSort(sortField, ascending); }
        FilerSortField GetSortField() const { return sortField; }
        bool IsSortAscending() const { return sortAscending; }

        void SetShowHiddenFiles(bool show);
        bool GetShowHiddenFiles() const { return showHiddenFiles; }

        // Hidden-items notice: a line at the foot of the file area, on its own
        // background, naming how many entries the listing leaves out - the
        // hidden ones, plus what a curated home folder (SetCuratedHomeFolder)
        // keeps back - with a "Show hidden files" button that switches this
        // display to showing everything, and a gear right of it when the host
        // sets onHiddenNoticeSettings. It only appears while something IS left out, and takes
        // its height out of the file area, so no entry is drawn under it.
        // NoNotice by default: hosts choose the folders where the display holds
        // something back the user never asked to hide (UltraFiler: WhenAnyHidden
        // in the home folder, WhenIgnored everywhere else).
        void SetHiddenItemsNotice(FilerHiddenNotice mode);
        FilerHiddenNotice GetHiddenItemsNotice() const { return hiddenNotice; }
        // How many entries the current listing leaves out - hidden entries,
        // the names the ignore patterns drop, and in a curated home folder
        // the subfolders the curation drops - and how many of those the
        // ignore patterns accounted for. 0 while hidden files are shown,
        // since then nothing is held back.
        int GetHiddenItemCount() const { return hiddenItemCount; }
        int GetIgnoredItemCount() const { return ignoredItemCount; }

        // ===== IGNORED NAMES =====
        // Names the display never lists: glob patterns ('*' any run of
        // characters, '?' exactly one) matched against the entry's name,
        // case-insensitively, folders included. This is the answer to the
        // clutter a system leaves in a folder under a perfectly ordinary,
        // unhidden name - Sti_Trace.log, Thumbs.db, desktop.ini - which no
        // hidden-file filter can reach; on a Windows share seen from Linux
        // or macOS the hidden attribute is invisible too, so the name is all
        // there is to go on. `onlyInFolder` confines the patterns to one
        // folder (UltraFiler points it at the home folder by default); empty
        // means every folder. Nothing is moved or deleted - the entries are
        // only left out of the display, they still exist, a path still
        // navigates to them, and the file-list display (a search) lists them,
        // since a search is a question the user asked. Show-hidden-files
        // reveals them like any hidden entry, and they count into
        // GetHiddenItemCount() / GetIgnoredItemCount(), so the notice above
        // offers them.
        // Which entries the display lists at all: while set, a scanned entry
        // the predicate answers false for is left out of the listing, in every
        // folder and whatever SetShowHiddenFiles says - a file picker's
        // "Files of type" filter, or a folder picker that lists folders only.
        // Unlike the ignored names above this is not "hidden": nothing counts
        // it into GetHiddenItemCount() and the notice never offers it. Setting
        // or clearing it rescans the folder being shown.
        void SetEntryFilter(std::function<bool(const FilerEntry&)> filter);

        void SetIgnoredNamePatterns(std::vector<std::string> patterns,
                                    const std::string& onlyInFolder = std::string());
        const std::vector<std::string>& GetIgnoredNamePatterns() const {
            return ignoredNamePatterns;
        }

        // "In use" marking: whether the display says that another program is
        // holding a file - the reason an overwrite, a rename or a delete of it
        // fails. Each shown file is probed in the background (one open that is
        // closed again, nothing written) and marked with an attribute letter,
        // X for a file the system will not let be replaced right now and O for
        // one merely open elsewhere; the info bar spells it out for a single
        // selected file, naming the program where the platform can. On by
        // default, and a no-op where nothing can answer
        // (UltraCanvasFileLock::FileLockProbeAvailable()).
        void SetShowLockState(bool show);
        bool GetShowLockState() const { return showLockState; }
        // What the last probe found for `path`, without probing: Unknown when
        // it has not been looked at (or cannot be).
        FileLockState GetEntryLockState(const std::string& path) const;

        // Curated home-folder display: while set, displaying `homePath` lists
        // only the given main folders — each by its resolved full path, so a
        // folder redirected out of the home folder (a Documents moved into
        // OneDrive) is listed too — plus the folder's regular files; every
        // other subfolder is left out of the display (it still exists, and
        // navigating to it by path still works). Show-hidden-files suspends
        // the curation — that toggle means "show me everything", so it
        // reveals the untouched physical listing. An empty homePath turns
        // curation off. Other folders are never affected.
        void SetCuratedHomeFolder(const std::string& homePath,
                                  std::vector<std::string> mainFolders);

        // Background pre-scan of the shown folder's subfolders (one level), so
        // entering one shows its content from memory instead of waiting for a
        // cold directory scan. On by default; turning it off drops the cache
        // and queue. See the FOLDER LISTING PREFETCH section for freshness.
        void SetFolderPrefetchEnabled(bool enabled);
        bool IsFolderPrefetchEnabled() const { return folderPrefetchEnabled; }

        // "Compressed thumbnails": hold finished thumbnails QOI-compressed in
        // memory (roughly 3-4x smaller for photos) instead of as raw ARGB32
        // pixmaps. Tiles being drawn are decompressed on demand into a small
        // hot cache, so scrolling still draws from raw surfaces. Off by
        // default; toggling drops the thumbnail cache and re-decodes lazily.
        void SetCompressedThumbnails(bool enabled);
        bool GetCompressedThumbnails() const { return compressedThumbs.load(); }

        // Files a cloud provider has not put on the device (iOS: iCloud
        // Drive's stand-ins, FilerEntry::notDownloaded): a tile that wants a
        // thumbnail - or a text page - of one downloads it first, on the
        // thumbnail worker, when the file is at most this many bytes (the
        // size its stand-in records). A bigger one keeps its type's icon: a
        // video of gigabytes is not downloaded for one frame. 0 downloads
        // nothing for a preview. Default 50 MB. Only tiles on screen or about
        // to scroll in ask, and one that scrolls away stops its download.
        void SetPreviewDownloadLimit(uint64_t bytes) { previewDownloadLimit.store(bytes); }
        uint64_t GetPreviewDownloadLimit() const { return previewDownloadLimit.load(); }

        // "Shrink thumbnail rows": in the thumbnail grid views the tiles are
        // square (edge = the selected Small / Medium / Big / Maximized size), so
        // a row of landscape photos leaves a wide empty band above and below
        // each image. When enabled (default), a grid row whose images all
        // display shorter than the tile edge is shortened to the tallest image
        // actually shown in it, closing that gap; a row that contains any
        // full-height item (a folder, a generic-glyph file, a portrait/square or
        // not-yet-measured image) keeps the full edge height. Natural image
        // sizes are read from file headers (no decode). Off restores the fixed
        // square grid.
        void SetShrinkThumbnailRows(bool enabled);
        bool GetShrinkThumbnailRows() const { return shrinkThumbnailRows; }

        // "Flexible tile widths": the thumbnail grids derive their column
        // count from the fixed tile edge, which leaves a strip on the right —
        // too narrow for one more column — empty. That strip grows as the
        // window widens, until the next column suddenly snaps in. When this
        // is enabled (default), the leftover is distributed across the row
        // instead (Explorer-style): every cell widens equally so the grid
        // always fills the width, resizing the window stretches the cells
        // smoothly until another column fits, and the extra room benefits the
        // captions (long names wrap later). Only the cell grows — the image
        // box inside it keeps the square Small / Medium / Big / Maximized
        // edge, centered, so thumbnails keep their size while the window is
        // dragged and the async decode cache is not churned by resizes. Off
        // restores the fixed-width grid with the right-hand gap.
        void SetFlexibleTileWidths(bool enabled);
        bool GetFlexibleTileWidths() const { return flexibleTileWidths; }

        // "Keep thumbnails between runs": finished content previews are also
        // written to a per-user cache directory, so the folder that cost
        // minutes of decoding on its first visit draws from disk on every one
        // after it — including after a restart. On by default. Application
        // icons are never stored (the shell is faster than a file read, and
        // an upgraded program must not show yesterday's icon), and an entry
        // whose file has changed size or modification time is not served.
        //
        // Entries are stamped with the day they were last served and swept
        // when they have not been served for two weeks, so a folder the user
        // keeps visiting keeps its thumbnails and one they opened once pays
        // for itself and then goes away. Switching this off stops reading and
        // writing; what is on disk is left to expire on its own.
        // See UltraCanvasThumbnailDiskCache.h.
        static void SetThumbnailDiskCacheEnabled(bool enabled) {
            ThumbnailDiskCache::SetEnabled(enabled);
        }
        static bool IsThumbnailDiskCacheEnabled() {
            return ThumbnailDiskCache::IsEnabled();
        }
        // Where those files are, what they occupy, and how to throw them
        // away now — for a settings page that shows and clears the cache.
        static std::string GetThumbnailDiskCacheDirectory() {
            return ThumbnailDiskCache::Directory();
        }
        static DiskCache::Usage GetThumbnailDiskCacheUsage() {
            return ThumbnailDiskCache::GetUsage();
        }
        static size_t ClearThumbnailDiskCache() {
            return ThumbnailDiskCache::Clear();
        }

        // Snapshot of what the IN-MEMORY thumbnail cache currently holds —
        // lets an application (or an A/B test) compare the footprint of
        // compressed vs. raw storage. rawBytes is what the same thumbnails
        // would take uncompressed; with compression off,
        // storedBytes == rawBytes.
        struct ThumbCacheStats {
            size_t entries = 0;       // finished thumbnails held
            size_t storedBytes = 0;   // bytes actually held (blobs or raw)
            size_t rawBytes = 0;      // raw ARGB32 size of those thumbnails
            size_t hotEntries = 0;    // decompressed tiles in the hot cache
            size_t hotBytes = 0;
            // The ceilings those three are measured against, reported rather
            // than published as constants so a settings page can show "x of y"
            // without keeping its own copy of the numbers to fall out of date.
            size_t contentBudget = 0; // ceiling for content previews
            size_t iconBudget = 0;    // ceiling for application icons
            size_t hotBudget = 0;     // ceiling for the decompressed tiles
            size_t iconEntries = 0;   // how many of `entries` are icons
            size_t iconBytes = 0;     // and what they occupy
            // The thumbnails not held: still waiting for a worker, being made
            // by one right now, and given up on (the tile keeps its type
            // glyph). Waiting ones that never move while nothing is made
            // mean the workers are stuck; failed ones mean the files would
            // not decode - the log names each of those.
            size_t pendingEntries = 0;
            size_t inFlightEntries = 0;
            size_t failedEntries = 0;
            // The background workers, and the job that has kept one of them
            // busy longest right now (empty path / 0 when all are idle). A
            // job running for minutes is what stops a whole folder's
            // thumbnails: see kThumbJobStuckAfter in the source.
            size_t workerCount = 0;
            std::string longestJobPath;
            int longestJobSeconds = 0;
        };
        ThumbCacheStats GetThumbnailCacheStats() const;

        // Throw the retained thumbnails away now, freeing the memory the
        // stats above report; the tiles on screen re-decode on the next
        // frame. What a settings page's "Empty cache" button calls.
        void ClearThumbnailMemoryCache();

        // The small icon menu (Copy / Cut / Rename / Delete) shown at the top
        // right of the hovered item. Also toggled by the Display > Icon-Menu
        // context-menu checkbox.
        void SetHoverIconMenuEnabled(bool enabled);
        bool IsHoverIconMenuEnabled() const { return hoverIconMenu; }

        // "Folder previews": a folder drawn as the built-in shape shows the
        // first pictures inside it peeking out of the folder, the way
        // Explorer's folder icons do. On by default; also toggled by the
        // Display > Folder previews context-menu checkbox. Only the tile-sized
        // icons carry them (the icon column of a Details / List row is too
        // small for a picture to read), and a folder the host gave an icon
        // through folderIconProvider keeps that icon. Fires
        // onDisplayFormatsChanged so a host can persist it.
        void SetFolderPreviewsEnabled(bool enabled);
        bool AreFolderPreviewsEnabled() const { return folderPreviews; }
        // The rects of the cards peeking out of a folder drawn in `rect`,
        // front card first, at most two: `count` is how many pictures the
        // folder has to show. Pure geometry (public so it can be tested);
        // the draw and the prefetch share it so both ask the thumbnail cache
        // for the same size.
        static std::vector<Rect2Di> FolderPreviewCardRects(const Rect2Di& rect,
                                                           size_t count);
        // The lines a document's preview page shows: the start of its text,
        // a line per paragraph (an .html file as a browser lays it out), at
        // most a page of them; `tabular` when they are rows with tab-separated
        // cells (CSV, a spreadsheet). False when this build cannot read the
        // format - the entry then keeps its type glyph. Public so it can be
        // tested.
        static bool TextPreviewLines(const std::string& path,
                                     std::vector<std::string>& lines, bool& tabular);

        // Show the "Open Path" context-menu item as the menu's first entry
        // (useful when the widget displays a search result rather than a plain
        // folder). `label` replaces the item's caption, e.g.
        // "Open path (in new tab)".
        void SetOpenPathMenuItemVisible(bool visible,
                                        const std::string& label = "Open Path") {
            showOpenPathItem = visible;
            openPathItemLabel = label;
        }

        // ===== WATCHING THE SHOWN FOLDER =====
        // Pick up changes made behind the widget's back - another application
        // saving a file into the shown folder, a download finishing, a script
        // creating or deleting one - and rescan when they happen. On by
        // default.
        //
        // Where the operating system can report changes itself (inotify on
        // Linux, ReadDirectoryChangesW on Windows - see
        // UltraCanvasFolderWatcher) that is used, so a change is seen the
        // moment it happens and an idle folder costs nothing. Elsewhere the
        // widget falls back to re-fingerprinting the folder on a background
        // worker, one directory scan per interval, never on the UI thread.
        //
        // Either way the rescan is held back while the user is busy: no
        // refresh interrupts an open rename editor, a running drag, a marquee
        // or a file operation waiting on its dialog - it happens as soon as
        // that ends.
        void SetFolderWatchEnabled(bool enabled);
        bool IsFolderWatchEnabled() const { return folderWatchEnabled; }
        // Polling interval in milliseconds (default 1500; values below 250 are
        // raised to it). Ignored for detection while a native watcher is
        // running - there the OS decides when - and it then only bounds how
        // quickly the UI applies what the watcher reported.
        void SetFolderWatchIntervalMs(int ms);
        int  GetFolderWatchIntervalMs() const { return folderWatchIntervalMs; }
        // True while the shown folder is watched by the operating system
        // rather than polled.
        bool IsFolderWatchNative() const { return nativeWatchActive; }

        // ===== DRAGGING ENTRIES =====
        // Dragging files out of the view (on by default): a press on an item
        // followed by a few pixels of movement picks up that item — or the
        // whole selection when the pressed item is part of it — as a drag.
        // While the cursor stays inside the widget the drag is drawn in-widget
        // (badge under the cursor, drop folder highlighted) and dropping on a
        // folder shown in the view moves the files into it (see
        // SetDropOnFolderCopies). Over the rest of the window the badge keeps
        // following the cursor, and the element under it is told about the
        // drag (DragEnter / DragOver / DragLeave, then Drop on release), the
        // way a drag from another program tells it - so a folder tree or a
        // second file display of the window shows where the files would go.
        // Only once the cursor leaves the window is the set handed to the
        // native OS drag so other windows and applications can accept it.
        // Turning this off leaves presses as plain clicks.
        void SetDragEnabled(bool enabled);
        bool IsDragEnabled() const { return dragEnabled; }

        // What dropping the dragged entries onto a folder of this view does
        // without a modifier: move them (false, the default) or copy them
        // (true). Either way Ctrl at the drop forces a copy and Shift forces a
        // move, so the other action is always one modifier away. A drop onto
        // another file display of the same window - a folder in it, or its
        // empty space, which means the folder it shows - follows the same
        // rule: it is the same gesture, made across a split.
        void SetDropOnFolderCopies(bool copies) { dropOnFolderCopies = copies; }
        bool GetDropOnFolderCopies() const { return dropOnFolderCopies; }

        // Files dragged over this widget from elsewhere - another file display
        // of the window, or another program - land in the folder under the
        // pointer, framed while they are over it, or, over empty space, in
        // the folder the widget shows, which is framed as a whole. This is
        // that folder right now; empty while no such drag is over the widget.
        // Files from another program are copied; from another display of the
        // window they follow SetDropOnFolderCopies and the modifiers.
        std::string GetIncomingDropFolder() const;

        // Whether a drop asks before it is carried out (see
        // FilerDropConfirmation). The question names what is about to happen -
        // how many entries, moved or copied, and into which folder - and
        // nothing is touched until it is answered. Files dragged in from
        // another program are copies and are covered by AlwaysConfirm.
        void SetDropConfirmation(FilerDropConfirmation mode) { dropConfirmation = mode; }
        FilerDropConfirmation GetDropConfirmation() const { return dropConfirmation; }
        // How that question is laid out (see FilerTransferDialogStyle).
        void SetTransferDialogStyle(FilerTransferDialogStyle look) { transferDialogStyle = look; }
        FilerTransferDialogStyle GetTransferDialogStyle() const { return transferDialogStyle; }
        // The confirmation offers both verbs - Move and Copy - with the one
        // the gesture asked for as the coloured default, so a wrong modifier
        // never needs a second drag. A move asked for by Cut + Paste (Ctrl+X,
        // Ctrl+V, or PasteFilesInto with `cut`) asks under the same setting
        // when it covers moves: it changes where the files live just the
        // same. A Ctrl+V copy is deliberate and never asks.

        // ===== STANDING ANSWERS (Settings > Handling > File operations) =====
        // Whether a delete to the trash asks first (true, the default). Off,
        // Del moves the selection to the trash straight away; a permanent
        // delete (Shift+Del, or where no trash can take the entries) always
        // asks - it cannot be undone.
        void SetConfirmTrashDelete(bool ask) { confirmTrashDelete = ask; }
        bool GetConfirmTrashDelete() const { return confirmTrashDelete; }
        // What a paste does with a file whose name is taken: ask (default)
        // or always Keep both / Replace / Skip.
        void SetConflictPolicy(FilerConflictPolicy policy) { conflictPolicy = policy; }
        FilerConflictPolicy GetConflictPolicy() const { return conflictPolicy; }
        // What a paste does with a folder whose name is taken: merge into the
        // existing folder without asking (default), or ask.
        void SetFolderConflictPolicy(FilerFolderConflictPolicy policy) { folderConflictPolicy = policy; }
        FilerFolderConflictPolicy GetFolderConflictPolicy() const { return folderConflictPolicy; }
        // What a paste or delete does with an entry that fails: ask Try
        // again / Skip (default), or skip it and report it in the summary.
        void SetProblemPolicy(FilerProblemPolicy policy) { problemPolicy = policy; }
        FilerProblemPolicy GetProblemPolicy() const { return problemPolicy; }
        // How long a copy, move or delete runs before the progress window
        // opens over it (2000 ms by default; 0 opens it at once). Until
        // then the window shows the busy pointer, so a stalled network
        // volume is not two seconds of nothing.
        void SetProgressWindowDelay(unsigned milliseconds) { progressWindowDelayMs = milliseconds; }
        unsigned GetProgressWindowDelay() const { return progressWindowDelayMs; }

        // How Compress packs the TAR formats (FilerTarSettings above).
        void SetTarSettings(const FilerTarSettings& settings) { tarSettings = settings; }
        const FilerTarSettings& GetTarSettings() const { return tarSettings; }
        // What Compress packs an archive of `extension` ("zip", "7z", "tar",
        // "tar.gz", "tar.bz2", "tar.xz", "tar.zst") with, as the equivalent
        // command line and a line on what each file keeps - the tooltip of
        // the Compress menu's entries. Several lines, '\n'-separated.
        static std::string DescribeCompressParameters(const std::string& extension,
                                                      const FilerTarSettings& settings);

        // The selection info bar shown under the folder display. One line
        // describing the selection: name, type, size, modified date and
        // attributes for a single file, plus pixel dimensions for bitmaps and
        // play length / codec for audio and video (parsed from the file
        // headers, no decoding); recursive content counts and size for a
        // selected folder; the item counts and summed size for a multi
        // selection; a folder summary when nothing is selected. Also toggled
        // by the Display > Info-Bar context-menu checkbox.
        void SetSelectionInfoVisible(bool visible);
        bool IsSelectionInfoVisible() const { return showSelectionInfo; }
        // How much of the display's bottom edge its own strips take, in
        // pixels: the selection info bar and the hidden-items notice above
        // it, 0 while neither is up. Both come and go with the folder and
        // the Display > Info-Bar switch, so a host floating something over
        // the display's bottom corner asks this each time it places it.
        int GetBottomStripsHeight() const { return InfoBarHeight(); }
        // The info bar's line, for a host that shows it in its own status
        // bar instead (SetSelectionInfoVisible(false)): `primary` is the bold
        // lead - the selected entry's name, or "3 items selected" - empty when
        // nothing is selected; `secondary` the details after it ("JPEG Image ·
        // 103.6 KB · 960 × 1704 px · ..."), or the folder summary. Answers
        // whether or not the bar is shown. Folder sizes and media details are
        // worked out in the background, so the line grows after a selection:
        // onSelectionInfoChanged says when it did.
        void GetSelectionInfo(std::string& primary, std::string& secondary);
        // Leave the Display > Info-Bar switch out of the context menu - for a
        // host that shows the line in its own status bar, where switching
        // the bar back on would only say it twice.
        void SetInfoBarMenuItemVisible(bool visible) { showInfoBarMenuItem = visible; }

        // ===== THUMBNAIL DATASET =====
        // Which extra facts are drawn under the file name in the thumbnail
        // views (Display > Dataset). Changing the set relays out the tiles.
        void SetDatasetField(FilerDatasetField field, bool on);
        bool IsDatasetFieldEnabled(FilerDatasetField field) const;
        void SetDatasetFields(uint32_t mask);
        uint32_t GetDatasetFields() const { return datasetFields; }

        // ===== FILE EXTENSIONS =====
        // Display > File extensions. Two independent switches:
        //   * the name — whether the displayed name still carries its
        //     extension ("UltraFiler.exe") or is shown without it
        //     ("UltraFiler"). On by default. Only what is *drawn* changes:
        //     renaming, sorting, the type column, the info bar and every file
        //     operation keep working on the real name, so a hidden extension
        //     can neither be lost by a rename nor duplicated by one.
        //   * the tile tag — a bar or a small tag carrying the extension,
        //     drawn over the foot of a thumbnail tile's icon box, so the type
        //     stays visible in a display whose names have no extension (see
        //     FilerExtensionBadge). Off by default.
        // A name with no plausible extension is never shortened: the tail of
        // "UCDemo-Windows-0.3.27-x86_64" is a version, not a file type.
        void SetFileExtensionsInNames(bool on);
        bool AreFileExtensionsInNames() const { return fileExtensionsInNames; }
        void SetExtensionBadge(FilerExtensionBadge badge);
        FilerExtensionBadge GetExtensionBadge() const { return extensionBadge; }
        // ===== FILE NAMES =====
        // Display > File names: how many lines a name may take in the caption
        // of a thumbnail tile / treemap cell (FilerStyle::captionMaxLines) -
        // 0 for the full name however many lines it needs, otherwise the
        // limit, past which the head of the last line gives way to "…". Rows
        // grow and shrink with it, so a change relays the grid out. The
        // column views (Details / List / Size bars) keep one line per entry.
        void SetCaptionMaxLines(int lines);
        int  GetCaptionMaxLines() const { return style.captionMaxLines; }
        // ===== FAVORITE MARK =====
        // A small red heart at the outermost left of an entry, vertically
        // centred - on the row of the Details / List / Size bars views, beside
        // the icon of a thumbnail tile, inside a treemap cell. The provider is
        // asked for every drawn entry and answers whether it is one of the
        // host's favorites, so it must be a lookup, not a disk walk; the
        // widget keeps no list of its own. While a provider is set the row
        // views reserve a narrow gutter left of the icon for the heart, so a
        // row with and without one keeps its icon and name in line. After the
        // host's favorites change, RequestRedraw() is enough - nothing is
        // cached. Pass an empty function to drop the marks and the gutter.
        void SetFavoriteMarkProvider(std::function<bool(const FilerEntry&)> provider);
        bool HasFavoriteMarkProvider() const { return bool(favoriteMarkProvider); }
        // How a favorite stands out beyond the heart (FilerFavoriteHighlight),
        // and in which colour - used as given, so a host that follows the
        // theme passes the colour for the look shown. A repaint, no relayout.
        void SetFavoriteHighlight(FilerFavoriteHighlight look, const Color& color);
        FilerFavoriteHighlight GetFavoriteHighlight() const { return favoriteHighlight; }
        const Color& GetFavoriteHighlightColor() const { return favoriteHighlightColor; }
        // Whether a favorite carries the heart (on by default). Off, the row
        // views give back the gutter they keep for it.
        void SetFavoriteHeartShown(bool shown);
        bool IsFavoriteHeartShown() const { return favoriteHeartShown; }
        // The menu label of a badge mode ("Bar"), shared by the Display
        // submenu and by an application's settings page.
        static const char* ExtensionBadgeLabel(FilerExtensionBadge badge);
        // The three modes in the order the menus and lists show them.
        static const std::vector<FilerExtensionBadge>& AllExtensionBadges();

        // ===== FILE ICONS =====
        // Display > File icons: the widget's own drawn icons, or the ones
        // this desktop uses for the type (see FilerFileIconStyle). Switching
        // drops the resolved icons and repaints; fires
        // onDisplayFormatsChanged so a host can persist the choice.
        void SetFileIconStyle(FilerFileIconStyle style);
        FilerFileIconStyle GetFileIconStyle() const { return fileIconStyle; }
        // Whether this build has a desktop to take icons from at all. False
        // on the platforms without one, where HostOperatingSystem can be set
        // but draws exactly what Simple draws — a settings page should say so
        // rather than offer a choice that changes nothing.
        static bool AreHostFileIconsAvailable();
        // The menu label of a style ("Host OS icons"), shared by the Display
        // submenu and by an application's settings page.
        static const char* FileIconStyleLabel(FilerFileIconStyle style);
        // The styles in the order the menus and lists show them.
        static const std::vector<FilerFileIconStyle>& AllFileIconStyles();
        // Throw away the icons taken from the host and ask it again — after
        // the user changes desktop theme, or installs an application that
        // brings icons with it.
        void RefreshHostIcons();
        // Draws, into `rect` (the context's coordinates), the icon this
        // display gives the TYPE of `path` - a file name or a whole path,
        // which need not exist - or a folder: the type glyph, or this
        // desktop's icon under File icons = Host OS. Never a thumbnail or a
        // preview of content, since there may be no file to take one from.
        // For a host element that shows a file type the way the listing does
        // (the file dialog's Save icon, UltraCanvasFileDragIcon).
        void DrawTypeIcon(IRenderContext* ctx, const std::string& path, bool isFolder,
                          const Rect2Di& rect);
        // The colours this display gives that type (see EntryColorOf): the
        // family colour of its glyph's band, and the ink for text on it - for
        // a host that draws the type its own way in the listing's colours
        // (the file dialog's big Save icon).
        void GetTypeColors(const std::string& path, bool isFolder, Color& fill, Color& ink) const;

        // The name of `e` as this display draws it — the full name, or the
        // name without its extension while the names carry none. What a host
        // needs to label an entry the way the display does (a drag badge, a
        // breadcrumb, its own tile).
        std::string DisplayNameOf(const FilerEntry& e) const;
        // The extension a tile tag would show for `e` (lowercase, no dot),
        // empty for folders and for names whose tail is not a file type.
        static std::string ExtensionTagOf(const FilerEntry& e);
        // A byte count the way the display writes it ("103.6 KB", "2.41 GB")
        // in its info bar and tooltips. A host that describes the same
        // entries elsewhere (a status bar) uses this so both say one number.
        static std::string FormatSizeText(uint64_t bytes);

        // ===== FILE TYPE COLOURS =====
        // The colour the display gives an entry: the band across the foot of
        // its glyph, its TreeMap cell, the folder shape. Three independent
        // channels carry three facts, and none of them is the file's name:
        //
        //   * HUE says which family the format belongs to - blue images,
        //     green video, yellow-to-orange audio, cyan vector, teal models,
        //     purple documents and spreadsheets, grey text and code, dark red
        //     applications, steel grey libraries, magenta archives, sepia
        //     fonts. Media hues are saturated, working files muted, so a
        //     folder of photographs looks different from a source tree before
        //     a single name is read.
        //   * BRIGHTNESS says how efficient the format is. The modern format
        //     takes the brightest rung of its family and the legacy one sinks
        //     into the dark end: AVIF over HEIC over WebP over JPEG over GIF,
        //     Opus over AAC over Vorbis over MP3, WebM over MKV over MP4 over
        //     AVI. Formats that share a compressor share a rung - zip, jar
        //     and gz are all deflate, and pretending otherwise would invent a
        //     distinction the bytes do not have.
        //   * A HUE TILT inside the family separates lossless from lossy, at
        //     the same chroma rather than by dulling it: indigo beside azure
        //     for images, pure yellow beside orange for audio.
        //
        // What the extension cannot answer, the colour does not pretend to:
        // .webp and .jxl are both lossy and lossless and are coloured lossy,
        // which is what almost every one of them is; .m4a holds AAC or ALAC;
        // and .mp4 / .mkv / .mov name a container, not a codec, so an AV1 MKV
        // and an MPEG-2 MKV share a rung until something reads the file.
        static Color EntryColorOf(const FilerEntry& e);
        // The ink for a caption drawn ON TOP of that colour (the TreeMap's
        // file names). It is a property of the family, never of the single
        // file: every rung of a family clears 3.2:1 against one ink, so no
        // ramp ever switches ink halfway down itself. White for the dark
        // families, near-black for the light ones - audio, text and code,
        // folders - where the switch says "you are in the light half of the
        // palette" rather than "this one file happens to be pale".
        static Color EntryCaptionInkOf(const FilerEntry& e);
        // The colour of a format by extension alone (lowercase, no dot), for
        // a host that draws its own file lists. `category` is the fallback
        // for an extension the format table does not rank - a format a plugin
        // registered, which still belongs to a family but has no place in its
        // efficiency ladder.
        static Color FormatColorOf(const std::string& extension,
                                   FilerFileCategory category);

        // ===== SELECTIVE PREVIEWS =====
        // Which file kinds get a thumbnail rendered from the file instead of
        // their type glyph (Display > Thumbnails). All kinds are on by
        // default. Switching a kind off repaints its entries with the type
        // glyph and stops the widget from opening those files at all;
        // switching it back on re-uses whatever is still cached and decodes
        // the rest in the background as usual.
        void SetThumbnailKind(FilerPreviewType type, bool on);
        bool IsThumbnailKindEnabled(FilerPreviewType type) const;
        void SetThumbnailKinds(uint32_t mask);
        uint32_t GetThumbnailKinds() const { return thumbnailKinds; }

        // Which file kinds the host may open its detail pane for
        // (Display > Detail view). The widget only keeps the answer — see
        // DetailViewEnabledFor() — so that the file display and the detail
        // pane are configured in one place.
        void SetDetailViewKind(FilerPreviewType type, bool on);
        bool IsDetailViewKindEnabled(FilerPreviewType type) const;
        void SetDetailViewKinds(uint32_t mask);
        uint32_t GetDetailViewKinds() const { return detailViewKinds; }

        // The per-format lists. An extension switched off here is skipped
        // even while its kind is on, and one switched on again simply drops
        // out of the exception list — so a format the widget learns about
        // later (a plugin registering a new vector format, say) is enabled by
        // default like every other one. Extensions are matched lowercase and
        // without the leading dot; ".EPS", "EPS" and "eps" are the same.
        void SetThumbnailFormatEnabled(const std::string& extension, bool on);
        bool IsThumbnailFormatEnabled(const std::string& extension) const;
        void SetDetailViewFormatEnabled(const std::string& extension, bool on);
        bool IsDetailViewFormatEnabled(const std::string& extension) const;
        // The exceptions themselves, for an application that persists them.
        // Both lists are sorted, lowercase and dot-less.
        std::vector<std::string> GetDisabledThumbnailFormats() const;
        void SetDisabledThumbnailFormats(const std::vector<std::string>& exts);
        std::vector<std::string> GetDisabledDetailViewFormats() const;
        void SetDisabledDetailViewFormats(const std::vector<std::string>& exts);

        // The English name of a preview kind ("Vector graphics"): a stable
        // name for tests, logs and identifiers - never shown as it is.
        static const char* PreviewTypeLabel(FilerPreviewType type);
        // The same name in the reader's language (Tr), as the Display
        // submenus show it - what an application listing the formats shows.
        static std::string PreviewTypeText(FilerPreviewType type);
        // The eight kinds in the order the menus and lists show them.
        static const std::vector<FilerPreviewType>& AllPreviewTypes();

        // Everything the two lists can address: the widget's own format table
        // plus whatever the FileLoader inventory reports, one entry per
        // extension, sorted by kind and then by extension.
        static std::vector<FilerFormatInfo> GetPreviewableFormats();

        // Whether an entry gets a thumbnail / may be shown in the host's
        // detail pane under the current switches. Both answer true for
        // entries of no preview kind (folders, audio, archives, programs):
        // those are governed by the host, not by these lists.
        bool ThumbnailEnabledFor(const FilerEntry& e) const;
        bool DetailViewEnabledFor(const FilerEntry& e) const;

        // Fired after any of the four sets above — or either File extensions
        // switch — changed, whoever changed it (the Display menu included):
        // the hook an application persists the choice from and mirrors into
        // its other file displays.
        std::function<void()> onDisplayFormatsChanged;

        // The preview kind an entry belongs to, or NonePreview for entries
        // that never carry a content preview (folders, audio, archives,
        // programs, unknown types).
        static FilerPreviewType PreviewTypeOf(const FilerEntry& e);

        void SetStyle(const FilerStyle& s);
        const FilerStyle& GetStyle() const { return style; }
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(FilerStyle::FromTheme(theme, style)); }

        // ===== RESIZABLE COLUMNS =====
        // The column views carry draggable splitters (UltraCanvasSplitPane
        // dividers, styled through FilerStyle::columnSplitter):
        //   Details — one splitter on the right edge of every column, inside
        //             the header strip. By default (PushFollowing) dragging it
        //             widens or narrows that column alone and the columns
        //             after it move along; a table wider than the view gets a
        //             horizontal scrollbar (Shift+wheel or a sideways wheel
        //             scrolls it). SplitWithNeighbour moves the width between
        //             the column and the one after it instead, so the table
        //             keeps filling the widget like split-pane panes do.
        //   List    — one splitter in every gap between the flowing columns;
        //             dragging any of them re-widths all of them (the list
        //             columns are uniform).
        //   BarSize — splitters between the name column, the bar and the size
        //             label column, running the full height of the rows.
        // Widths survive rescans, sorting and view switches. Set them from
        // code to restore a layout saved by the application.
        void SetColumnResizeEnabled(bool enabled);
        bool IsColumnResizeEnabled() const { return columnResizeEnabled; }
        void SetDetailsColumnResizeMode(FilerColumnResizeMode mode);
        FilerColumnResizeMode GetDetailsColumnResizeMode() const {
            return detailsResizeMode;
        }

        // Details columns. The Name column starts out flexible: it absorbs
        // whatever the other columns leave, so the table spans the widget.
        // Under SplitWithNeighbour it stays that way, and setting its width
        // is equivalent to taking that width from the column next to it.
        // Under PushFollowing the first splitter drag - or setting the Name
        // width from code - pins it at its width, after which every column
        // keeps the width it was given; ResetDetailsColumnWidths makes it
        // flexible again.
        void SetDetailsColumnWidth(FilerDetailsColumn column, int pixels);
        int  GetDetailsColumnWidth(FilerDetailsColumn column) const;
        void ResetDetailsColumnWidths();          // back to the built-in widths
        // Leave a Details column out (Name always stays). A compact display -
        // a file picker - shows Name, Size, Type and Modified so the name
        // gets the width the others would take. All are shown by default.
        void SetDetailsColumnVisible(FilerDetailsColumn column, bool visible);
        bool IsDetailsColumnVisible(FilerDetailsColumn column) const;

        // List view column width (same value as FilerStyle::listColumnWidth).
        void SetListColumnWidth(int pixels);
        int  GetListColumnWidth() const { return style.listColumnWidth; }

        // BarSize columns: the name column on the left and the size label on
        // the right; the bar takes what is left between them. A value column
        // width of 0 means "auto" — as wide as the widest formatted size.
        void SetBarSizeNameColumnWidth(int pixels);
        int  GetBarSizeNameColumnWidth() const { return barSizeNameWidth; }
        void SetBarSizeValueColumnWidth(int pixels);
        int  GetBarSizeValueColumnWidth() const { return barSizeValueWidth; }

        // ===== NAME TOOLTIPS =====
        // Names too long for the space they are drawn in are ellipsized; with
        // this on (default) hovering such a name pops a tooltip with the full
        // name. The hover icon-menu buttons keep their own tooltips: while the
        // cursor is on one of them its action tooltip is shown instead, so in
        // the Details view the name column describes the file and the icon
        // strip over the other columns describes its buttons.
        void SetNameTooltipsEnabled(bool enabled);
        bool AreNameTooltipsEnabled() const { return nameTooltips; }

        // ===== DATA ACCESS =====
        const std::vector<FilerEntry>& GetEntries() const { return entries; }
        std::vector<FilerEntry> GetSelectedEntries() const;
        // The selected indices into GetEntries(), copy-free. Prefer this over
        // GetSelectedEntries() for per-event or per-frame inspection — the
        // latter copies every selected FilerEntry (eight strings each), which
        // for a Select All in a large folder is the whole listing.
        const std::vector<size_t>& GetSelectionIndices() const { return selection; }
        void ClearSelection();
        void SelectAll();
        // Makes `path` the only selected entry and scrolls it into view, as a
        // click on it would (onSelectionChanged fires). False when the path is
        // not among the entries currently displayed. Lets a host point the
        // view at one file after opening its folder.
        bool SelectPath(const std::string& path);
        // The same for several: they become the selection, the first of them
        // in view. Returns how many of `paths` are displayed; none clears it.
        size_t SelectPaths(const std::vector<std::string>& paths);
        // Opens the selected entry as a double-click on it or Enter does - for
        // a host that knows what a click meant better than where it landed
        // (the first click of a double-click changed the layout). False when
        // not exactly one entry is selected.
        bool ActivateSelectedEntry();
        // Scroll so the first selected entry is fully in view. The scroll is
        // applied against the next recomputed layout, so a resize still in
        // flight — e.g. the host opening a preview pane that narrows the
        // widget — is taken into account instead of the stale geometry.
        void EnsureSelectionVisible();
        // True while an interaction inside the widget claims the Escape key
        // (the inline rename editor, a running item drag, the compress
        // dialog). Hosts with their own window-level Escape shortcut should
        // stand back while this is set so those interactions keep their
        // cancel key.
        bool WantsEscapeKey() const {
            return renamingIndex >= 0 || draggingItems || marqueeActive ||
                   compressDlg.active;
        }
        // True while the pointer is dragging in the widget: a selection
        // rectangle being drawn, or entries being dragged. While a rectangle
        // is drawn, onSelectionChanged fires on every file it takes in or
        // lets go; a host that follows the selection with something that
        // opens, closes or reflows (a preview pane) waits until this is
        // false. Letting the rectangle go fires onSelectionChanged once more,
        // with this false, so a host that waited sees where it ended. (An
        // entry drag never changes the selection.)
        bool IsDragInProgress() const { return draggingItems || marqueeActive; }

        // ===== FILE OPERATIONS (also wired to the context / icon menus) =====
        // Copy / Cut mirror the selection to the OS clipboard (file-manager
        // formats: text/uri-list + cut/copy marker) besides the internal
        // filer clipboard, so the files can be pasted in external programs.
        // Paste prefers the OS clipboard, falling back to the internal one.
        void CopySelection();
        void CutSelection();
        // Paste into the current folder. Clipboard files are copied (or moved
        // after a Cut); a clipboard image or text without files is written as
        // a new file ("Pasted image.png" / "Pasted text.txt" style names).
        void Paste();
        // Paste `paths` into `folder` (copies, or moves when `cut` is set).
        // A name that already exists in the folder raises the conflict
        // dialog — Replace / Keep both / Skip, optionally applied to all
        // remaining conflicts — and the paste continues with the choice.
        // With `onDone` set the caller owns the post-paste work (refresh,
        // history) and is told whether anything changed; without it the
        // widget refreshes itself and reports to onFolderModified.
        void PasteFilesInto(std::string folder, std::vector<std::string> paths,
                            bool cut,
                            std::function<void(bool changed)> onDone = nullptr);
        // Asks (the built-in confirmation, or confirmDelete when set) and
        // deletes the selection. `preferred` is the choice the dialog opens
        // on - Del passes MoveToTrash, Shift+Del Permanently - and what a
        // confirmDelete host gets when the trash can take the entries.
        void DeleteSelection(FilerDeleteMode preferred = FilerDeleteMode::MoveToTrash);
        // Delete `paths` with no confirmation of the widget's own - the caller
        // has already asked, and chose `mode`. They go through the same worker,
        // progress window and problem dialogs as a delete started in the view,
        // which is the point: UltraFiler's folder-tree delete used a bare
        // remove_all and froze the window for as long as it took. `onDone` is
        // told whether anything was removed. With MoveToTrash, an entry the
        // trash refuses stops at the problem dialog; it is never deleted for
        // good instead.
        void DeletePaths(std::vector<std::string> paths,
                         std::function<void(bool changed)> onDone = nullptr,
                         FilerDeleteMode mode = FilerDeleteMode::Permanently);
        // The same, behind the widget's own confirmation dialog (the trash /
        // permanent choice, the folder preview) - for a host command that
        // deletes paths the display is not showing, such as UltraFiler's
        // folder-tree "Delete". `onDone` hears false when the user cancels.
        void ConfirmDeletePaths(std::vector<std::string> paths,
                                std::function<void(bool changed)> onDone = nullptr,
                                FilerDeleteMode preferred = FilerDeleteMode::MoveToTrash);
        // Whether the trash can take every one of `victims`: this platform has
        // one (TrashAvailable) and each entry is a real file here - not inside
        // an archive, not on a remote drive.
        bool CanMoveToTrash(const std::vector<FilerEntry>& victims) const;
        // A delete to the trash goes without a question when the host turned
        // that question off (SetConfirmTrashDelete(false)) and the trash can
        // take the entries.
        bool TrashDeleteNeedsNoQuestion(const std::vector<FilerEntry>& victims,
                                        FilerDeleteMode preferred) const;
        void DuplicateSelection(); // copy alongside with a unique name
        void StartRename(size_t entryIndex);   // inline rename editor
        // Scrolls the entry `path` into view once the next scan of the folder
        // on screen lists it - a file the host has just added there, such as
        // an upload to a drive that has landed. Dropped when that scan does
        // not list it. The selection is left as it is.
        void RevealWhenListed(const std::string& path);
        // Whether some of the entry `path` is in the visible part of the view
        // now. False when it is not listed or is scrolled out of sight.
        bool IsEntryOnScreen(const std::string& path);
        // What a delete that wipes out the whole selection leaves selected.
        // Off (default): nothing — the selection is simply gone. On: the entry
        // that took the deleted one's place becomes the selection (the next
        // one, or the previous one when the deleted entry was last). Hosts
        // that feed a preview pane from onSelectionChanged switch this on
        // while the preview is up, so deleting the previewed file walks the
        // preview on to its neighbour instead of folding the pane away. The
        // new selection is in place before onFolderRefreshed fires, so the
        // host sees one selection change and no empty state in between.
        void SetSelectNextAfterDelete(bool enabled) { selectNextAfterDelete = enabled; }
        bool IsSelectNextAfterDelete() const { return selectNextAfterDelete; }
        // Pack the selection into an archive alongside it. The extension picks
        // the format (e.g. "zip", "7z", "tar", "tar.gz", "tar.bz2", "tar.xz",
        // "tar.zst"); defaults to a .zip archive.
        void CompressSelection(const std::string& extension = "zip");
        void ExtractSelection();   // unpack selected archives alongside
        // The context menu's Extract: the same overlay dialog as Compress,
        // editing the destination folder name (default: the archive's name
        // without its suffix). The icon can be dragged onto a folder to
        // retarget where the archives unpack; several selected archives each
        // unpack into their own subfolder of the named folder.
        void OpenExtractDialog();
        static bool ClipboardHasContent();
        // The name a "Keep both" paste would give `baseName` in `folder`: the
        // name itself when nothing is there, else the first free "name (2)",
        // "name (3)" ... with the extension kept on the end. Public and
        // static because a host that writes into a folder without going
        // through the widget - UltraFiler saving a file it downloaded from a
        // drive - needs the same answer, and a second implementation of it
        // would be a second set of rules about what "(2)" means.
        // `alsoTaken`, when given, is asked about each candidate as well as
        // the disk, and a true answer walks on to the next one. That is for a
        // caller with files already promised but not yet written - a queue of
        // downloads, say: they are not on the disk, so without this the whole
        // queue would be told the same name is free and the last one to land
        // would be the only one kept.
        static std::string UniquePathIn(
                const std::string& folder, const std::string& baseName,
                const std::function<bool(const std::string&)>& alsoTaken = {});

        // "New >" document kinds (replaces the default seven). The getter
        // lets a host mirror the submenu elsewhere — UltraFiler's command-bar
        // "New folder ▾" split button lists exactly these.
        void SetNewDocumentTypes(const std::vector<FilerNewDocumentType>& types);
        const std::vector<FilerNewDocumentType>& GetNewDocumentTypes() const {
            return newDocumentTypes;
        }
        // The menu icon of a "New >" kind, a line icon of media/icons/menu/
        // picked by its extension: a text page, a document, a sheet, a
        // picture, a curve, a note, a film - a plain page for any other.
        // Static, so a host's mirror of the submenu shows the same pictures.
        static std::string NewDocumentIconPath(const FilerNewDocumentType& type);
        // The menu icon of New > Folder (media/icons/menu/folder.svg).
        static std::string NewFolderIconPath();
        // Creating an entry (either method below) first returns a file-list
        // display to the folder and ends an active name filter: the fresh
        // entry has to be visible and its inline rename editor reachable,
        // which neither a result display nor a narrowed listing guarantees.
        void CreateNewDocument(const FilerNewDocumentType& type);
        // Create a subfolder of the shown folder ("New folder", uniquely
        // numbered when that name is taken) and open the inline rename editor
        // on it, so it can be named straight away. This is what the context
        // menu's "New > Folder" and its Ctrl+F shortcut do.
        void CreateNewFolder();

        // "Open with >" applications. The submenu lists the applications the
        // OS has registered for the selected files (via
        // UltraCanvasFileAssociations, default application first), then the
        // entries added here, then "Other application…" (a file-dialog picker).
        // The OS lookups are prewarmed on a background thread — the first
        // widget triggers the association-database parse, every folder scan
        // pre-resolves the folder's extensions — so opening the menu never
        // parses anything.
        void AddOpenWithApp(const FilerOpenWithApp& app);
        void ClearOpenWithApps();
        // Off = the pre-1.14 behaviour: only AddOpenWithApp entries.
        void SetSystemOpenWithEnabled(bool enabled) { systemOpenWith = enabled; }
        // When enabled, double-click / Enter on a file launches it with the
        // OS default application — but only while no onFileActivated callback
        // is installed (a host with its own activation handling, like
        // UltraFiler's preview, decides there instead).
        void SetActivateOpensWithDefaultApp(bool enabled) { activateOpensDefault = enabled; }

        // Explorer-semantics activation of one file entry: an executable
        // runs — a native binary (or AppImage) directly, a script through
        // the Run / Open / Cancel dialog — and everything else opens with
        // the OS default application. Hosts with their own onFileActivated
        // call this for the "launch it" part of their handling. A program
        // inside an archive goes to ExtractAndRunEntry; any other entry
        // inside an archive (a virtual path no application can open) is
        // ignored.
        void OpenEntryWithOS(const FilerEntry& e);

        // ===== EXTRACT AND RUN =====
        // A program inside an archive cannot be started where it is: its
        // path is virtual, and the system only runs files. This unpacks the
        // archive holding it - the whole archive, because a program's DLLs
        // and data sit beside it - into a run folder of its own, behind the
        // usual progress window; starts the program there, with that folder
        // as its working directory; and deletes the folder once the program
        // and everything it started have ended (see UltraCanvasArchiveRun.h).
        // On Windows a downloaded archive's "from the internet" mark is
        // carried onto what was unpacked, so SmartScreen still checks it.
        //
        // Double-click, Enter and OpenEntryWithOS do this for such an entry;
        // the context menu offers it as "Extract and Run". Does nothing for
        // an entry CanExtractAndRun refuses.
        void ExtractAndRunEntry(const FilerEntry& e);
        // Whether `e` is a program inside an archive that this system can
        // run once it is unpacked (a .exe on Windows, an executable entry on
        // Linux and macOS). False without the VirtualFS module.
        bool CanExtractAndRun(const FilerEntry& e) const;
        // Where the run folders go. Asked with the size the archive unpacks
        // to, on the UI thread; return a folder, or an empty string for the
        // default (DefaultArchiveRunRoot(): a folder in the system's
        // temporary folder). UltraFiler answers with a RAM disc when one with
        // room is mounted.
        std::function<std::string(uint64_t bytesNeeded)> chooseArchiveRunRoot;

        // ===== CALLBACKS =====
        std::function<void(const FilerEntry&)> onFileActivated;   // double-click / Enter on a file
        // Something was asked of an entry that is not there now
        // (FilerEntry::unavailable) - opening, copying, renaming, deleting it.
        // Nothing was done; the host says why.
        std::function<void(const FilerEntry&)> onUnavailableUsed;
        // Double-click / Enter on an entry the widget would enter: a folder,
        // or an archive it can browse (entry.isArchive). Return true when the
        // host has done the navigating itself - the widget then stays where
        // it is; false, or no callback, and it enters the entry as it always
        // did (SetPath). For a display that is one part of a larger one:
        // UltraFiler's folder preview hands the step to the folder display
        // beside it, which moves to the previewed folder while the preview
        // moves on to the one opened. A shortcut to a folder is followed by
        // the widget and does not ask.
        std::function<bool(const FilerEntry&)> onFolderActivated;
        std::function<void(const std::string&)> onPathChanged;    // after SetPath / folder entered
        std::function<void(const std::vector<FilerEntry>&)> onSelectionChanged;
        // After every (re)scan of the shown folder — the listing changed
        // (entries created, deleted, moved in or out, renamed). Hosts refresh
        // their folder description (item counts, status bar) from it. The
        // selection survives a rescan on the files that are still there.
        std::function<void()> onFolderRefreshed;
        // After the user changed a folder's content through this widget — an
        // entry created, pasted, dropped in or out, renamed, duplicated,
        // deleted, packed or extracted. The argument is the folder that
        // changed; normally the displayed one, but a subfolder when that is
        // where the change landed (files dropped onto it, an archive written
        // into it). A move reports both ends, once each: the folder the
        // entries were pasted or dropped into, and every folder they were
        // taken out of — a cut and paste across folders (Ctrl+X here, Ctrl+V
        // there) changes a folder this widget may not even be showing, and a
        // host's folder tree has no other way to hear of it. Unlike
        // onFolderRefreshed this reports *user actions*, not rescans:
        // navigation, sorting, view changes and a plain Refresh() never fire
        // it. A file-list display (ShowFileList) only reports changes whose
        // folder is known, since its entries span many folders.
        std::function<void(const std::string& folderPath)> onFolderModified;
        // After the folder watch noticed the shown folder change on disk and
        // the display re-listed it: what the widget's own operations do not
        // report through onFolderModified. Another program created, deleted
        // or renamed something in it; an entry this widget deleted while a
        // program still held it went at last (Windows keeps such an entry
        // listed, as "delete pending", until the program lets go); or the
        // folder itself was deleted, in which case the display has already
        // moved up and the argument is the folder that went. A host's folder
        // tree re-syncs that folder's rows from it - without it, a subfolder
        // deleted that way stayed in the tree. Not fired for navigation, a
        // sort or a plain Refresh().
        std::function<void(const std::string& folderPath)> onFolderChangedOnDisk;
        // A copy or move has ended - walked to its end, or cancelled part-way
        // - with what arrived where (see FilerTransferResult). For a
        // confirmation on the host's status line; the widget shows nothing
        // of its own beyond the summary window for skipped entries.
        std::function<void(const FilerTransferResult&)> onTransferFinished;
        // Entries have gone to the clipboard - Ctrl+C / Ctrl+X, the context or
        // icon menu's Copy / Cut: the entries, and whether it was a cut. For a
        // confirmation on the host's status line; the widget shows only the
        // cut entries' ghosting.
        std::function<void(const std::vector<FilerEntry>& entries, bool cut)> onClipboardSet;
        // A copy, move, delete, pack or unpack whose window the user sent to
        // the background: its progress, for the host's status bar (see
        // FilerBackgroundProgress). Without a handler the window offers no
        // "Run in background" button - there would be nowhere to show it.
        std::function<void(const FilerBackgroundProgress&)> onBackgroundProgress;
        // An operation runs in the background now, and the call that opens
        // its window again (the host's "Show" beside its gauge).
        bool HasBackgroundOperation() const;
        void BringOperationToFront();
        // The same for a delete (see FilerDeleteResult). A delete on a remote
        // drive is the host's own and does not report here.
        std::function<void(const FilerDeleteResult&)> onDeleteFinished;
        std::function<void(FilerViewType)> onViewTypeChanged;
        std::function<void(FilerSortField, bool)> onSortChanged;
        // After a column splitter drag (or a programmatic width change) — the
        // application can persist the widths and restore them later.
        std::function<void()> onColumnWidthsChanged;

        // Optional veto for DeleteSelection: return false to abort. It replaces
        // the built-in dialog, so the delete then goes the way DeleteSelection
        // was asked for (to the trash when it can take the entries).
        std::function<bool(const std::vector<FilerEntry>&)> confirmDelete;

        // ---- Remote drives (an FTP or a cloud account carried as a drive) --
        // A host that can reach paths this widget cannot answers for them
        // through these two. The widget gains no network dependency of its
        // own: it only asks, in the same spirit as the VirtualFS branch that
        // lists the inside of an archive.
        //
        // `isRemotePath` recognises one of the host's own paths. It is asked
        // BEFORE the local filesystem is consulted, which is the whole point:
        // handing "ultracloud://acc/x" to std::filesystem would at best fail
        // and at worst - for a path that looks like a dead network mount -
        // block the UI thread until the OS times out.
        std::function<bool(const std::string& path)> isRemotePath;

        // Lists a remote folder. Return true and fill `out`; return false and
        // fill `error` to have the message reported the way any listing error
        // is. `out` entries need name, path, isDirectory and (for files) size
        // and modifiedTime - the widget fills in the extension and the type
        // information itself, exactly as it does for an archive interior.
        //
        // IMPORTANT: this is called on the UI thread, inside the folder scan.
        // A host that has to go to the network must answer from what it has
        // already fetched (returning an empty listing while a fetch is in
        // flight) and call Refresh() when the answer arrives. Blocking here
        // freezes the window for as long as the server takes.
        std::function<bool(const std::string& path, std::vector<FilerEntry>& out,
                           std::string& error)> remoteListing;
        // What is going on while the remote listing is still on its way, or
        // being fetched again behind the entries remoteListing answered with:
        // a line such as "Connecting to ftp.example.org" or "Waiting for 2
        // requests ahead". Asked after every remoteListing, and again on every
        // tick while it answers, so the text can follow the fetch. A non-empty
        // answer shows the folder as loading: a thin blue bar slides along the
        // foot of the file area (FilerStyle::loadingBarColor), over the
        // entries there are or an empty area - an empty listing is then not
        // called empty - and the words are the host's to show
        // (GetListingPendingStatus, onListingPendingChanged), on its status
        // line rather than over the files. An empty answer means the listing
        // is the folder as it is. Left unset, a folder being fetched shows as
        // empty until the host's Refresh(), as it did before.
        std::function<std::string(const std::string& path)> remoteListingStatus;
        // The remoteListingStatus line of the folder shown, as it changes:
        // set when a fetch is waited for, updated as it goes, and empty once
        // the listing is in. For the host's status line.
        std::function<void(const std::string& status)> onListingPendingChanged;

        // ---- Changing a remote drive ---------------------------------------
        // Unlike remoteListing these do not answer with the result. The host
        // carries the change out and refreshes the display once the server has
        // answered, so a slow drive never holds the UI thread. Return true
        // when the request was accepted; false with `error` for what can be
        // refused outright (a drive that cannot be written to, a name that is
        // really a path).
        //
        // Left unset, the matching command refuses on a remote folder rather
        // than reaching std::filesystem with a path that resolves to nothing.
        // Each entry carries its own isDirectory, which is what lets a backend
        // pick the right call (FTP's DELE against RMD) without a probe.
        std::function<bool(const std::vector<FilerEntry>& entries,
                           std::string& error)> remoteDelete;
        // `newName` is a bare name: a rename in place, never a move.
        std::function<bool(const std::string& path, const std::string& newName,
                           std::string& error)> remoteRename;
        std::function<bool(const std::string& folderPath, const std::string& name,
                           std::string& error)> remoteMakeDirectory;
        // Puts local files onto the drive: `localFiles` are uploaded into the
        // remote folder `folderPath` under their own names, one request each.
        // Return true when at least one was accepted; `error` carries the
        // first refusal even then (a folder, which is not one transfer; a
        // remote entry, which has no local file to send; a drive that cannot
        // take uploads), so the widget can say what was left out. Files
        // dropped onto a remote folder shown in this widget go through this;
        // left unset, such a drop is refused with a message.
        std::function<bool(const std::string& folderPath,
                           const std::vector<std::string>& localFiles,
                           std::string& error)> remoteUpload;
        // Takes files off a drive: the remote files `remoteFiles` are fetched
        // into the local folder `folderPath` under their own names, one
        // request each. The mirror of remoteUpload in every respect - the
        // host queues the work and refreshes when the server has answered,
        // true means at least one was accepted, and `error` carries the first
        // refusal even then (a folder, which is not one transfer; a local
        // path, which is already here). Entries dragged off a drive onto a
        // local folder shown in this widget go through this; left unset, such
        // a drop is refused with a message rather than reaching
        // std::filesystem with an ultracloud:// path it cannot open.
        std::function<bool(const std::string& folderPath,
                           const std::vector<std::string>& remoteFiles,
                           std::string& error)> remoteDownload;

        // Extra info column provider (e.g. plays a media header to report the
        // duration). Called once per entry at scan time; empty result keeps the
        // built-in value (compression factor for archive-compressed entries).
        std::function<std::string(const FilerEntry&)> infoProvider;

        // Icon for a folder entry, asked while the entry is drawn. Return the
        // path of an image (any format the image pipeline loads - SVG, PNG,
        // QOI, ...) to show it in place of the drawn folder shape, or "" to
        // keep the shape. It is asked for every folder of every view, so it
        // must be a lookup, not a disk walk. UltraFiler answers with the icons
        // of the well-known user folders (Desktop, Documents, Downloads,
        // Music, Pictures, Videos) and with whatever the user set through
        // Extras > Set folder icon.
        std::function<std::string(const FilerEntry&)> folderIconProvider;

        // Whether an icon folderIconProvider answered is one-colour line art
        // (a black outline with no colours of its own, a cloud, a server),
        // asked with the icon's path. True draws it as a mask in the view's
        // text colour (FilerStyle::textColor, the theme's ink), so it reads
        // on a dark theme, where drawn as it is it stays black. Unset, or
        // false, draws the icon in its own colours.
        std::function<bool(const std::string& iconPath)> folderIconIsLineArt;

        // The name an entry is drawn under, asked while the entry is drawn.
        // Return the name to show in place of the file name, or "" to keep it.
        // Like a launcher's own name (FilerEntry::linkDisplayName), it changes
        // only what is drawn - sorting, renaming and every file operation still
        // use the real name - and it is asked for every entry of every view, so
        // it must be a lookup rather than a disk walk. UltraFiler answers with
        // "Home" for the user's home folder on its Computer page, which is what
        // the folder tree's row and the folder tab call it too.
        std::function<std::string(const FilerEntry&)> displayNameProvider;

        // Context-menu hooks. Items without a hook (and no built-in default)
        // are shown disabled.
        std::function<void(const std::vector<FilerEntry>&)> onShare;
        std::function<void(const std::vector<FilerEntry>&)> onPrint;
        std::function<void(const std::vector<FilerEntry>&)> onAttributes;
        std::function<void(const std::vector<FilerEntry>&)> onAccess;
        std::function<void()> onSettings;
        // The context menu's Refresh, with the folder it is for: the one
        // folder entry the menu was opened on, else the folder on display.
        // Set, the host carries the refresh out - this display's own re-read
        // (Refresh()) included, when the folder is the one it shows - so a
        // host that answers for remote folders from a cache (remoteListing)
        // can ask the server again first, and one with a folder tree can
        // bring its rows in line. Unset, Refresh re-reads the folder on
        // display.
        std::function<void(const std::string& folder)> onRefreshRequested;
        // The gear right of the hidden-items notice's "Show hidden files"
        // button: set it and the gear appears there, and a click on it runs
        // this - a host opens the settings that decide what the display holds
        // back (UltraFiler: Settings > Display > Home folder). Unset, no gear.
        std::function<void()> onHiddenNoticeSettings;
        // The info bar's line (GetSelectionInfo) changed: a new selection, a
        // new listing, or background details (folder sizes, pixel sizes,
        // play lengths) arriving. Posted to the UI thread after the paint
        // that noticed it, so the host may set label text from it.
        std::function<void()> onSelectionInfoChanged;
        std::function<void(const FilerEntry&)> onOpenPath;  // default: SetPath(parent)
        // Host entries placed right after "Open with" in the context menu of
        // a file or a selection, asked every time the menu opens with the
        // entries it acts on - so a host offers an entry only where it applies
        // (UltraFiler's "Edit in UltraPaint" for pictures); an empty result
        // adds nothing. Not asked for the menu of the folder's background.
        std::function<std::vector<MenuItemData>(const std::vector<FilerEntry>& targets)> openMenuProvider;
        // Host-provided tail of the context menu's Extras submenu, called
        // every time the menu opens (so item flags can follow the host's
        // state); non-empty results are appended behind a separator. The
        // UltraFiler adds "Open prompt" and its Pin / Unpin submenus here.
        std::function<std::vector<MenuItemData>()> extrasMenuProvider;
        // Host-provided tail of the Display > Thumbnails and Display > Detail
        // view submenus, asked once per submenu every time the menu opens.
        // The per-format lists ("list of files") live in the application, not
        // in a menu; this is where it hangs the entry that opens them —
        // UltraFiler adds "File formats…", which opens the matching settings
        // page.
        std::function<std::vector<MenuItemData>(FilerPreviewTarget)>
                formatListMenuProvider;

        // File-list (search result) display: while active, ScanFolder() builds
        // the entries from these explicit paths instead of listing currentPath.
        bool fileListMode = false;
        std::vector<std::string> fileListPaths;

        // New-document hook: return true when the app handled the creation
        // itself (dialog, template, ...); false lets the widget create the file.
        std::function<bool(const FilerNewDocumentType&, const std::string& folderPath)> onNewDocument;

        std::function<void(const std::string&)> onError;

        // ===== OVERRIDES =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        // A wheel event's measured travel scrolls the files, a touchpad's
        // fraction as it comes (UltraCanvasUIElement)
        bool OnWheelTravel(const UCEvent& event) override;
        bool AcceptsFocus() const override { return true; }

    private:
        // ===== STATE =====
        std::string currentPath;
        std::vector<FilerEntry> entries;          // scanned + sorted
        FilerViewType viewType = FilerViewType::Details;
        std::map<FilerViewType, std::shared_ptr<UltraCanvasUIElement>> hostViews;   // SetHostView; children
        std::shared_ptr<UltraCanvasUIElement> ActiveHostView() const { return GetHostView(viewType); }
        void ShowHostViewOfType();      // the one of the type chosen, the others hidden
        void RenderHostView(IRenderContext* ctx, const Rect2Df& dirtyRect);
        FilerSortField sortField = FilerSortField::Name;
        bool sortAscending = true;
        // Leave a file-list display in the order it was given (see
        // SetFileListOrderPreserved).
        bool preserveFileListOrder = false;
        // ===== NAME FILTER =====
        // The active filter (compared lowercase), the full listing it was
        // applied to — kept only while a filter is set, so widening or
        // dropping the filter never rescans the disk — and the host-provided
        // centered action button of the "no matches" state (a real
        // UltraCanvasButton child, drawn by Render like the rename editor).
        std::string nameFilter;
        std::function<bool(const FilerEntry&)> entryFilter;   // SetEntryFilter
        std::vector<FilerEntry> filterAllEntries;
        std::string filterEmptyLabel;
        std::function<void()> onFilterEmptyAction;
        std::shared_ptr<UltraCanvasButton> filterEmptyButton;
        // ===== FILE TYPE FILTER =====
        // The wanted extensions (lowercase, no dot; empty = no filter), what
        // becomes of the other files, how many the last listing hid or
        // dimmed, and how faint a dimmed entry is drawn.
        std::vector<std::string> fileTypeExtensions;
        FilerTypeFilterMode fileTypeFilterMode = FilerTypeFilterMode::Hide;
        int typeFilteredCount = 0;
        double dimmedEntryOpacity = 0.38;
        bool showHiddenFiles = false;
        std::string fileListEmptyMessage;   // SetFileListEmptyMessage
        // UpdateFileList's entries, for the scan it starts and no other.
        std::optional<std::vector<FilerEntry>> fileListRead;
        // Hidden-items notice (SetHiddenItemsNotice): when the host
        // wants the strip at all, how many entries the last scan left out,
        // and the "Show hidden files" button of the strip - another real
        // UltraCanvasButton child this self-rendered view draws itself.
        FilerHiddenNotice hiddenNotice = FilerHiddenNotice::NoNotice;
        int  hiddenItemCount = 0;
        int  ignoredItemCount = 0;
        std::shared_ptr<UltraCanvasButton> hiddenNoticeButton;
        std::shared_ptr<UltraCanvasButton> hiddenNoticeSettingsButton;
        // Ignored names (SetIgnoredNamePatterns): the glob patterns, and the
        // one folder they are confined to (empty = every folder).
        std::vector<std::string> ignoredNamePatterns;
        std::string ignoredPatternsFolder;
        bool showLockState = true;
        // Whether the shown entries are files on disk (a real folder, or the
        // file-list display's found paths) rather than the interior of an
        // archive, whose "paths" no system call can be asked about. Set by
        // every scan; read by the lock probe, which has nothing to ask about
        // a file that only exists inside a .zip.
        bool listingIsRealDirectory = false;
        // Curated home display (SetCuratedHomeFolder): the folder whose
        // listing is curated, and the main folders it shows.
        std::string curatedHomePath;
        std::vector<std::string> curatedHomeFolders;
        bool hoverIconMenu = true;
        bool folderPreviews = true;
        bool showOpenPathItem = false;
        std::string openPathItemLabel = "Open Path";
        bool showSelectionInfo = true;
        bool showInfoBarMenuItem = true;          // SetInfoBarMenuItemVisible
        std::string reportedSelectionInfo;        // last line onSelectionInfoChanged saw
        bool shrinkThumbnailRows = true;
        bool flexibleTileWidths = true;
        bool columnResizeEnabled = true;
        bool nameTooltips = true;
        // Bitmask of FilerDatasetField values drawn under thumbnail captions.
        uint32_t datasetFields = 0;
        // Display > File extensions: whether a drawn name keeps its extension,
        // and the tag the thumbnail tiles carry instead of / beside it.
        bool fileExtensionsInNames = true;
        FilerExtensionBadge extensionBadge = FilerExtensionBadge::NoneBadge;
        // SetFavoriteMarkProvider: which entries carry the heart.
        std::function<bool(const FilerEntry&)> favoriteMarkProvider;
        FilerFavoriteHighlight favoriteHighlight = FilerFavoriteHighlight::NoHighlight;
        Color favoriteHighlightColor = Color(253, 226, 228, 255);
        bool favoriteHeartShown = true;
        // Display > File icons: whose icons an entry with no picture of its
        // own is drawn with.
        FilerFileIconStyle fileIconStyle = FilerFileIconStyle::Simple;
        // Bitmask of FilerPreviewType values that may show a thumbnail, and
        // the same for the host's detail pane (Display > Thumbnails /
        // Display > Detail view).
        uint32_t thumbnailKinds  = kFilerAllPreviewTypes;
        uint32_t detailViewKinds = kFilerAllPreviewTypes;
        // The per-format exceptions of each set: the extensions explicitly
        // switched off. Kept as exceptions rather than as a full allow-list
        // so a format neither table knows yet is enabled by default.
        std::set<std::string> disabledThumbnailFormats;
        std::set<std::string> disabledDetailViewFormats;
        FilerStyle style;

        std::vector<size_t> selection;            // indices into `entries`
        // Selection membership as one flag per entry, rebuilt at the top of
        // each paint: the draw functions ask "is this item selected?" once per
        // drawn item, and answering with std::find over `selection` made a
        // repaint O(visible × selected) — after Select All in a big folder
        // every hover-move crawled.
        std::vector<uint8_t> frameSelected;
        int lastClickedIndex = -1;                // anchor for shift-range select
        int hoveredIndex = -1;
        // Where the pointer was last seen inside the widget, in widget-local
        // and in window coordinates, and whether it is still in there. The
        // view can move under a standing cursor — the wheel, the scrollbar,
        // keyboard navigation revealing an entry, a resize or a rescan
        // reflowing the layout — and then a different file is under the
        // pointer without a mouse move ever arriving. The hover highlight,
        // the hover icon-menu and the tooltip are re-derived from this
        // position instead of waiting for that move (see RefreshHoverState).
        Point2Di lastPointerLocal{0, 0};
        Point2Di lastPointerWindow{0, 0};
        bool pointerInside = false;
        // What the hover state above was derived against, so the re-derive is
        // skipped while neither the scroll position nor the layout moved.
        int      hoverScrollX = 0;
        int      hoverScrollY = 0;
        uint64_t hoverLayoutGeneration = 0;
        // Set while a gesture that owns the pointer (an item drag, a rubber
        // band, a splitter or scrollbar drag) suppressed a re-derive, so the
        // first paint after it ends works the hover out again instead of
        // waiting for the pointer to move.
        bool     hoverDirty = false;
        // SetSelectNextAfterDelete: when a delete takes the whole selection
        // away, PerformDeletion parks the neighbour that should inherit it
        // here and the rescan selects that path instead of restoring the
        // (now gone) old selection — one selection change, none of it empty.
        bool selectNextAfterDelete = false;
        std::string selectAfterScanPath;
        // A folder New Folder asked a drive for (CreateNewFolder): put up for
        // renaming by the first ScanFolder of `renameWhenListedFolder` that
        // lists it, within kRenameWhenListedFor of the request.
        std::string renameWhenListedFolder;
        std::string renameWhenListedName;
        std::chrono::steady_clock::time_point renameWhenListedSince{};
        static constexpr std::chrono::seconds kRenameWhenListedFor{30};
        // RevealWhenListed: the entry the next ScanFolder scrolls into view.
        std::string revealWhenListedPath;
        // A committed rename, so the rescan can follow the entry from its old
        // path to its new one: the selection is restored by path, and without
        // this the renamed entry would drop out of it (leaving nothing
        // selected, which breaks the very next F2 / Rename command).
        std::string renamedFromPath;
        std::string renamedToPath;

        // Tooltip tracking: what the cursor is currently over, so a tooltip is
        // shown once when the cursor enters it and hidden when it leaves. An
        // icon-menu button wins over the item name underneath it.
        // (NoneTarget, not None: X11 #defines None, same reason
        // FilerDatasetField spells its empty value NoneData.)
        enum class TooltipTarget { NoneTarget, IconButton, ItemName, LockBadge };
        TooltipTarget tooltipTarget = TooltipTarget::NoneTarget;
        size_t tooltipEntry  = 0;
        int    tooltipAction = -1;   // IconMenuAction when target == IconButton

        std::vector<FilerNewDocumentType> newDocumentTypes;
        std::vector<FilerOpenWithApp> openWithApps;
        bool systemOpenWith = true;        // OS-registered apps in "Open with >"
        bool activateOpensDefault = false; // activation fallback (see setter)
        // "Open with > Other application…": file-dialog picker, then launches
        // the selection with the chosen application.
        void OpenSelectionWithChooser();
        // Clicking "Open with" itself: the selection's OS default
        // applications, like a double-click in Explorer / Finder.
        void OpenSelectionWithDefaultApp();

        // Computed per-entry geometry (content space, before scroll offset).
        struct ItemLayout {
            Rect2Di rect;        // whole row / tile / treemap cell
            Rect2Di imageRect;   // icon / thumbnail sub-region
            size_t  entryIndex;
            // Name lines the tile caption reserves (thumbnail views): 1 unless
            // a name in the same grid row has to wrap. All tiles of a row share
            // it so the grid stays aligned.
            int     captionLines = 1;
        };
        std::vector<ItemLayout> items;
        bool layoutValid = false;
        // Bumped by every RecomputeLayout(): `items` are content coordinates,
        // so a reflow can put a different file under a standing cursor even
        // when the scroll position did not budge (a view switch, a rescan, a
        // column resize). RefreshHoverState() watches this to know its hover
        // is stale.
        uint64_t layoutGeneration = 0;
        // Tile heights depend on measured text (wrapped names), so a layout
        // built without a render context — before the widget is on a window —
        // falls back to single-line captions. The first Render() then redoes it
        // with real metrics.
        bool captionLinesMeasured = true;
        // The context of the running Render(), so the layout it triggers can
        // measure text. Null outside a render pass (GetRenderContext() is used
        // then, which is null until the widget is attached to a window).
        IRenderContext* measureContext = nullptr;
        int  contentWidth = 0;
        int  contentHeight = 0;
        int  lastAreaW = -1, lastAreaH = -1;
        int  lastGutter = -1;   // the scrollbar's room it was laid out for
        // Entry to scroll into view right after the next EnsureLayout() pass
        // (set by EnsureSelectionVisible; -1 = nothing pending).
        int  pendingRevealEntry = -1;
        bool effectiveSizesValid = false;         // recursive dir sizes computed

        // Details-view columns (recomputed with the layout).
        struct DetailsColumn {
            FilerDetailsColumn id = FilerDetailsColumn::Name;
            FilerSortField field;
            std::string title;
            int x = 0, width = 0;
            bool rightAligned = false;
            bool sortable = true;
        };
        std::vector<DetailsColumn> detailsColumns;
        int detailsHeaderHeight = 26;
        // Static description of the Details table, in FilerDetailsColumn order.
        // The Name column's defaultWidth only seeds it — layout re-derives that
        // column from what the others leave.
        struct DetailsColumnSpec {
            FilerDetailsColumn id;
            FilerSortField field;
            const char* title;
            int  defaultWidth;
            bool rightAligned;
            bool sortable;
        };
        static const DetailsColumnSpec kDetailsColumnSpecs[kFilerDetailsColumnCount];
        static std::string DetailsColumnTitle(FilerDetailsColumn id);
        // Current width of every Details column, indexed by FilerDetailsColumn
        // — the widths the splitters edit, kept across rescans, sorting and
        // view switches. Index 0 (Name) is derived at layout time from what
        // the other columns leave, so it fills the table out to the widget
        // edge - until a PushFollowing drag pins it (detailsNameFlexible off).
        std::vector<int> detailsColumnWidths;
        FilerColumnResizeMode detailsResizeMode = FilerColumnResizeMode::PushFollowing;
        bool detailsNameFlexible = true;
        uint32_t hiddenDetailsColumns = 0;   // bit per FilerDetailsColumn

        // BarSize columns: the name column on the left, the size label on the
        // right, the bar in between. 0 = auto for the value column (as wide as
        // the widest formatted size).
        int barSizeNameWidth  = 220;
        int barSizeValueWidth = 0;
        // Measured width of the widest formatted size, remembered from the
        // draw pass so a splitter drag (which has no render context) can start
        // from the width the auto column is actually drawn with.
        mutable int barSizeAutoValueWidth = 0;

        // ===== COLUMN SPLITTERS (UltraCanvasSplitPane-style dividers) =====
        // Rebuilt every frame by the draw pass (like iconMenuHits) so hit
        // testing always matches what was painted: the strips are in widget-
        // local coordinates with scrolling already applied.
        struct ColumnSplitterHit {
            Rect2Di rect;    // painted strip (the grab area adds the hit margin)
            int     index;   // Details: column left of it; List: column
                             // boundary; BarSize: 0 = name|bar, 1 = bar|value
        };
        std::vector<ColumnSplitterHit> columnSplitters;
        int hoveredSplitter  = -1;
        int draggingSplitter = -1;
        int splitterDragStartX = 0;   // pointer x when the drag started
        int splitterDragStartA = 0;   // width of the column left of it
        int splitterDragStartB = 0;   // width of the column right of it

        // Scrolling (vertical everywhere; horizontal in List mode).
        int scrollOffsetX = 0;
        int scrollOffsetY = 0;
        // Wheel notches, page steps and keyboard reveals glide to their target
        // instead of jumping (see UltraCanvasSmoothScroll.h). Everything that
        // has to land exactly where the user put it — the scrollbar thumb, the
        // autoscroll of a running drag, a folder change resetting to the top —
        // calls CancelScrollAnimations() first and writes the offsets directly.
        UltraCanvasSmoothScroll scrollAnimX;
        UltraCanvasSmoothScroll scrollAnimY;
        PaintedScrollbar verticalBar, horizontalBar;

        // Hover icon-menu hit rects (screen-local), rebuilt each frame.
        enum class IconMenuAction { Copy, Cut, Rename, Delete };
        struct IconMenuHit {
            Rect2Di rect;
            size_t  entryIndex;
            IconMenuAction action;
        };
        std::vector<IconMenuHit> iconMenuHits;

        // "Done" feedback on a hover icon-menu button: Copy / Cut flash the
        // done colour and show a checkmark that pops in, then fade back to the
        // glyph (kIconMenuFeedbackMs). Keyed by the entry's path, so a rescan
        // reordering the entries cannot move it onto another file.
        int iconFeedbackAction = -1;
        std::string iconFeedbackPath;
        Rect2Di iconFeedbackRect;
        std::chrono::steady_clock::time_point iconFeedbackStart{};
        TimerId iconFeedbackTimer = InvalidTimerId;
        void StartIconMenuFeedback(IconMenuAction action, size_t entryIndex,
                                   const Rect2Di& button);
        void StopIconMenuFeedback();
        // 0..1 through the running feedback for this button, or -1 when none.
        double IconMenuFeedbackPhase(IconMenuAction action, size_t entryIndex) const;

        // Inline rename editor: a real UltraCanvasTextInput added as a child
        // while a rename runs, overlaid on the item's name, so editing has a
        // movable caret, click-to-position, selection and clipboard support.
        // Enter commits, Escape cancels, and losing the keyboard focus
        // (clicking anywhere else) commits, Explorer-style. The editor is
        // created fresh per rename and removed when the rename ends.
        int renamingIndex = -1;
        std::shared_ptr<UltraCanvasTextInput> renameInput;
        // Windows-style rename trigger: pressing the name of the entry that is
        // already the sole selection records it here; releasing without a drag
        // arms a one-shot timer that opens the rename editor. The delay is
        // what tells a "second click = rename" apart from a "double-click =
        // open" — a double-click cancels the pending rename.
        int pendingRenameIndex = -1;
        TimerId pendingRenameTimer = InvalidTimerId;

        // The folder being fetched from a remote drive (see remoteListingStatus):
        // what the host says is happening, for the host's status line, while
        // a bar slides along the foot of the file area on the timer below -
        // which also re-asks the host, so the words follow the fetch. Empty
        // when nothing is being waited for. Changed through
        // SetListingPendingStatus, which tells the host.
        std::string listingPendingStatus;
        TimerId listingPendingTimer = InvalidTimerId;
        std::chrono::steady_clock::time_point listingPendingSince{};
        // Why the last scan of the current folder produced nothing: a remote
        // listing the host refused (an unreachable server, a rejected login).
        // Painted where "Folder is empty!" would otherwise go, since that
        // folder is not known to be empty at all.
        std::string listingFailureNotice;

        // ===== DRAGGING ENTRIES (in-widget drag + native OS drag out) =====
        // A left press on an item arms the gesture and captures the mouse, so
        // even a fast flick out of the widget still delivers the move that
        // starts the drag. Past the slop threshold the pressed item — or the
        // whole selection when the press landed inside it — is picked up:
        //   * inside the widget the drag is drawn here (a badge under the
        //     cursor, the folder below it highlighted) and a drop on a folder
        //     of the view moves the files into it - or copies them, when the
        //     host chose that default (SetDropOnFolderCopies); Ctrl at the
        //     drop always copies, Shift always moves;
        //   * crossing the widget's border does NOT end the drag: the badge
        //     keeps following the cursor over the rest of the window (drawn
        //     through the window's drag overlay, since a widget cannot paint
        //     outside its own bounds). The element under the cursor is sent
        //     DragEnter / DragOver as the cursor moves over it and DragLeave
        //     when it moves on (dragHoverElement), so a folder tree highlights
        //     the row a drop would land on. A release over another element
        //     hands the files to it as a Drop event — that is how a file
        //     reaches a folder tree. A second file display of the window is
        //     handed them directly instead (DropOnOtherDisplay), with the
        //     folder under the cursor and the move / copy the modifiers ask
        //     for, which a Drop event cannot carry;
        //   * only when the cursor leaves the WINDOW is the same set handed to
        //     the native OS drag (window->StartNativeFileDrag), where the drop
        //     target performs the copy / move and a move refreshes this view.
        //     Platforms without a native drag keep the window-wide drag alive
        //     instead of dropping the gesture (dragNativeRefused).
        // Dragging never changes the selection: what a press would select is
        // deferred to the release (see pendingSelectIndex / dragCollapseIndex),
        // so dragging a file does not fire onSelectionChanged and does not
        // re-target an attached preview.
        // ===== FOLDER WATCH (the shown folder, changed by other programs) =====
        // The worker re-fingerprints the shown folder every interval and raises
        // folderWatchDirty when the fingerprint moves; a UI timer turns that
        // into a Refresh() at a moment that does not interrupt the user. The
        // path, the fingerprint and the hidden-files flag are the worker's view
        // of UI state and are only touched under folderWatchMutex.
        void StartFolderWatchWorkerLocked();
        void StopFolderWatchWorker();
        void FolderWatchWorkerMain();
        void ArmFolderWatchTimer();
        void StopFolderWatchTimer();
        // Point the watch at the folder the widget now shows (empty = nothing
        // to watch: an archive interior, a file list, no folder at all).
        void WatchFolder(const std::string& path);
        // A native watch died on its own (its volume was unmounted, its handle
        // went bad): let it go and poll the same folder instead, so the
        // display keeps noticing changes - including the volume coming back.
        // Runs on the UI thread, driven by the flag the watcher's failure
        // callback sets.
        void HandleLostNativeWatch();
        // Refresh()'s first step: when the folder the last scan listed as a
        // real directory is gone and its volume is still there, SetPath to
        // the nearest existing folder above it. True when it moved.
        bool MoveUpFromVanishedFolder();
        // The device a folder is on (POSIX st_dev), 0 when unknown or on
        // Windows - where a volume that went takes its drive root with it.
        static unsigned long long FolderDevice(const std::string& path);
        // True while an interaction owns the view and a rescan would disturb
        // it (an open rename editor, a drag, a file operation and its dialog).
        bool IsBusyForAutoRefresh() const;
        // Cheap fingerprint of a directory, used only where no native backend
        // exists: its own modification time folded
        // together with every entry's name, size and modification time. Two
        // scans of an unchanged folder give the same number; anything created,
        // deleted, renamed, resized or rewritten changes it.
        static uint64_t FolderSignature(const std::string& path, bool includeHidden);

        bool folderWatchEnabled = true;
        int  folderWatchIntervalMs = 1500;
        // The operating system's own change notification (inotify /
        // ReadDirectoryChangesW). When it takes, the fingerprint worker below
        // stays idle and the interval above only governs how quickly the UI
        // picks the flag up; where no backend exists Watch() fails and the
        // polling path runs exactly as before.
        UltraCanvasFolderWatcher folderWatcher;
        bool nativeWatchActive = false;           // UI thread only
        std::atomic<bool> nativeWatchLost{false}; // watcher thread -> UI timer
        std::thread             folderWatchWorker;
        mutable std::mutex      folderWatchMutex;
        std::condition_variable folderWatchCond;
        bool                    folderWatchShutdown = false;
        std::string             folderWatchPath;          // "" = watching nothing
        bool                    folderWatchIncludeHidden = false;
        uint64_t                folderWatchSignature = 0;
        bool                    folderWatchHaveBaseline = false;  // first scan only measures
        std::atomic<bool>       folderWatchDirty{false};  // worker -> UI timer
        // The folder the last scan found a real directory, and its device
        // then: what MoveUpFromVanishedFolder compares against. Empty for an
        // archive interior, a remote drive or a file list, which are never
        // "deleted" from under the display.
        std::string             shownFolderSeenPath;
        unsigned long long      shownFolderDevice = 0;
        TimerId                 folderWatchTimer = InvalidTimerId;

        bool dragEnabled = true;
        bool dropOnFolderCopies = false;   // plain drop on a folder: move / copy
        FilerDropConfirmation dropConfirmation = FilerDropConfirmation::NeverConfirm;
        FilerTransferDialogStyle transferDialogStyle = FilerTransferDialogStyle::Summary;
        // The standing answers (see the setters above).
        bool confirmTrashDelete = true;
        FilerConflictPolicy conflictPolicy = FilerConflictPolicy::Ask;
        FilerFolderConflictPolicy folderConflictPolicy = FilerFolderConflictPolicy::Merge;
        FilerProblemPolicy problemPolicy = FilerProblemPolicy::Ask;
        unsigned progressWindowDelayMs = 2000;
        FilerTarSettings tarSettings;      // how Compress packs a TAR
        bool dragOutArmed = false;         // press may still become a drag
        Point2Di dragOutPressPoint;
        int  dragPressIndex = -1;          // entry the press landed on
        bool dragMouseCaptured = false;    // pointer captured for the gesture
        bool draggingItems = false;        // in-widget drag running
        Point2Di dragPos;                  // cursor while dragging (widget-local)
        std::vector<std::string> dragPaths;  // files being dragged
        std::string dragLabel;             // badge text ("photo.png" / "5 items")
        FilerEntry  dragLeadEntry;         // drives the badge icon / thumbnail
        int  dragDropFolderIndex = -1;     // folder highlighted under the cursor
        // Badge size, measured once when the drag starts (the label does not
        // change while it runs) so every move only has to place it.
        Size2Di dragBadgeSize;
        bool dragOverlayShown = false;     // badge registered with the window
        // The native drag was offered the set and refused it (no window, no
        // implementation on this platform, grab denied): don't ask again for
        // the rest of this gesture, keep drawing the drag instead.
        bool dragNativeRefused = false;
        // The element of the window outside this widget that the cursor of
        // the running drag is over: it has been sent DragEnter and is sent
        // DragOver on every move, and DragLeave when the cursor moves on or
        // the drag ends. Weak, since it can leave the window meanwhile.
        std::weak_ptr<UltraCanvasUIElement> dragHoverElement;
        // A drag that started somewhere else is over THIS widget: another file
        // display of the window, or another program (DragEnter / DragOver
        // events). The folder entry it would be dropped into, framed, or -1
        // for the folder the widget shows, which is then framed as a whole.
        bool incomingDropActive = false;
        int  incomingDropFolderIndex = -1;
        // Press on an already-selected item keeps the (multi-)selection so it
        // can be dragged; the usual "select only this item" collapse is
        // deferred to the release and recorded here (-1 = nothing deferred).
        int dragCollapseIndex = -1;
        // Press on an item outside the selection: selecting it is deferred to
        // the release the same way, so a press that turns into a drag leaves
        // the selection (and any preview fed by it) untouched.
        int pendingSelectIndex = -1;

        // ===== RUBBER-BAND (MARQUEE) SELECTION =====
        // A left press on empty space arms it; moving past the drag slop
        // starts the rectangle. While it runs, every entry it touches is
        // selected (with Ctrl the rectangle adds to the selection held at the
        // press). A press-and-release without movement keeps the old
        // click-on-empty behaviour: the selection is cleared on release.
        bool marqueeArmed = false;         // press may still become a marquee
        bool marqueeActive = false;        // rectangle is being dragged
        bool marqueeAdditive = false;      // Ctrl held at the press
        Point2Di marqueePressLocal;        // widget-local press (slop test)
        Point2Di marqueeAnchor;            // content-space fixed corner
        Point2Di marqueeCurrent;           // content-space moving corner
        std::vector<size_t> marqueeBaseSelection;  // selection at the press

        // ===== ASYNC THUMBNAILS =====
        // Decoding an image for a tile is expensive (full decode + resize).
        // Done inside Render() it blocks the frame until every visible
        // thumbnail is ready, so opening a folder full of photos froze the
        // window. Instead the draw path only consumes pixmaps that finished
        // decoding; missing ones are queued, decoded by background worker
        // threads, and every finished pixmap posts one (coalesced) redraw so
        // tiles fill in as they become available.
        //
        // The decode queue is viewport-driven: each frame rebuilds it from
        // what that frame actually needs — the visible tiles first, then a
        // prefetch band of one viewport in the scroll direction (so the next
        // screenful is usually ready before it scrolls in). Files outside
        // visible + prefetch are never decoded, and pending work that
        // scrolls out of both bands is dropped from the queue instead of
        // wasting a worker on it.
        enum class ThumbState { Pending, Ready, Failed };
        // A Ready slot holds either the raw pixmap (compression off) or a
        // QOI blob (compression on) — never both. `bytes` is whichever is
        // held, `rawBytes` always the uncompressed ARGB32 size.
        struct ThumbSlot {
            ThumbState state = ThumbState::Pending;
            std::shared_ptr<UCPixmap> pixmap;
            std::shared_ptr<std::vector<uint8_t>> qoi;
            size_t bytes = 0;
            size_t rawBytes = 0;
            // Last frame that asked for this slot. Overflowing the byte
            // budget drops the least-recently-drawn slots first, so what is
            // on screen survives; the budget used to drop every finished
            // slot at once, which blanked a whole screenful of tiles.
            uint64_t tick = 0;
            // Application icons (.exe / .dll / .ico) are held in a budget of
            // their own: they are cheap, they are the file's identity rather
            // than a preview of its content, and a folder of photos or
            // videos must not be able to push them out.
            bool nativeIcon = false;
            // Decodes already spent on this slot. A content decode that read
            // the file and found no preview in it fails the same way every
            // time and is retired at once; one that could not read the file
            // at all is a different thing entirely — a file that has just
            // been written is routinely unreadable for a moment (the copy's
            // own handle, the indexer, the virus scanner), and the tile was
            // settling on its type glyph for the life of the listing because
            // of it. Those, and a native icon the shell would serve a moment
            // later, get a few tries before the slot is retired.
            uint8_t attempts = 0;
            // Not before this: a retry that runs immediately runs inside the
            // same moment that just failed, and spends the attempts on it.
            std::chrono::steady_clock::time_point retryAfter{};
            // A file that changed on disk is decoded again; until the new
            // thumbnail is in, the tile keeps showing the one it had rather
            // than falling back to its type glyph (PruneThumbnailCache).
            std::shared_ptr<UCPixmap> stalePixmap;
        };
        struct ThumbRequest {
            std::string path;
            int w = 0, h = 0;
            ImageFitMode fit = ImageFitMode::Contain;
            float scale = 1.0f;
            uint64_t generation = 0;
        };
        std::unordered_map<std::string, ThumbSlot> thumbSlots;  // by ThumbSlotKey
        std::deque<ThumbRequest> thumbQueue;
        // Per-frame decode want-list (UI thread only, no lock): filled in
        // priority order while the frame draws (visible tiles) and prefetches
        // (next-screen band), then swapped into thumbQueue in one commit.
        std::vector<ThumbRequest> thumbFrameWants;
        // One decode per file at a time: UCImageRaster instances are shared
        // via the global image cache and are not safe against two threads
        // rasterizing the same instance concurrently.
        std::unordered_set<std::string> thumbPathsInFlight;
        // Files whose content thumbnail was given up on, at any size. The
        // tile draws its type glyph instead, which needs the full square, so
        // the layout does not shorten a row on behalf of a picture that will
        // never be drawn (EntryAspect). Cleared with the cache.
        std::unordered_set<std::string> thumbFailedPaths;
        // When each running job (image, text read or folder listing) started,
        // keyed "<kind>:<path>". Guarded by thumbMutex. What the watchdog in
        // StartThumbnailWorkersLocked reads to tell a stuck worker, and what
        // GetThumbnailCacheStats reports as the longest job.
        std::unordered_map<std::string, std::chrono::steady_clock::time_point>
                thumbJobsStarted;
        unsigned thumbWorkerBase = 0;   // workers started for the widget
        void NoteThumbJobLocked(const std::string& key, bool running);
        // A worker added to thumbFailedPaths: the next repaint relays out.
        std::atomic<bool> thumbFailuresChanged{false};
        // Compressed mode: LRU of decompressed pixmaps for the tiles being
        // drawn, so repaints never re-inflate. Guarded by thumbMutex.
        struct HotThumb {
            std::shared_ptr<UCPixmap> pixmap;
            size_t bytes = 0;
            uint64_t tick = 0;
        };
        std::unordered_map<std::string, HotThumb> thumbHot;
        size_t thumbHotBytes = 0;
        uint64_t thumbHotTick = 0;
        std::atomic<bool> compressedThumbs{false};
        std::atomic<uint64_t> previewDownloadLimit{50ull * 1024 * 1024};
        // What became of a preview's file that a cloud provider had not put
        // on the device (FetchForPreview): no download needed, fetched, too
        // big for the limit, stopped (the tile scrolled away, the folder
        // changed, the view closed), or the provider could not deliver it.
        enum class PreviewFetch { NotNeeded, Fetched, TooBig, Stopped, Failed };
        // On a thumbnail worker, never the UI thread: fetches `path` for a
        // preview when it needs it and is within previewDownloadLimit.
        // `stop` is asked a few times a second while the download waits.
        PreviewFetch FetchForPreview(const std::string& path,
                                     const std::function<bool()>& stop) const;
        mutable std::mutex thumbMutex;          // guards slots/queue/generation
        std::condition_variable thumbCond;
        std::vector<std::thread> thumbWorkers;
        bool thumbShutdown = false;
        // Every worker thread the widget starts goes through StartWorkerThread,
        // which counts it here until its body returns: what BackgroundStopped
        // reads. Shared with the threads, which may outlive a moved-from count.
        std::shared_ptr<std::atomic<int>> liveWorkerThreads =
                std::make_shared<std::atomic<int>>(0);
        std::thread StartWorkerThread(std::function<void()> body);
        uint64_t thumbGeneration = 0;           // bumped to drop stale results
        size_t thumbBytes = 0;                  // content-preview bytes held
        size_t thumbNativeBytes = 0;            // application-icon bytes held
        uint64_t thumbSlotTick = 0;             // LRU clock for thumbSlots
        std::atomic<bool> thumbRedrawPosted{false};
        // Destructor flips this so a queued PostToUIThread redraw task that
        // outlives the widget becomes a no-op instead of a dangling call.
        std::shared_ptr<std::atomic<bool>> thumbAlive =
                std::make_shared<std::atomic<bool>>(true);

        // Returns the decoded pixmap, or null (draw the placeholder) after
        // queueing a background decode / while one is running / when the
        // file cannot be decoded.
        std::shared_ptr<UCPixmap> AcquireThumbnail(const std::string& path,
                                                   int w, int h,
                                                   ImageFitMode fit,
                                                   float scale);
        // Byte accounting for one slot, on its way out of thumbSlots: takes
        // it off its pool and drops any decompressed copy of it.
        void ReleaseThumbSlotLocked(const std::string& key, ThumbSlot& slot);
        // Drop least-recently-drawn finished slots until both pools are back
        // inside their budgets. `keepKey` (the slot just stored) is never
        // dropped, so the work that triggered the eviction is not undone.
        void EvictThumbSlotsLocked(const std::string& keepKey);
        void StartThumbnailWorkersLocked();
        void StopThumbnailWorkers();
        void ThumbnailWorkerMain();
        void DropThumbnailCache();              // on a new folder / view change
        // A rescan of the folder already shown (a delete, a rename, a copy
        // in, the folder watch): what was drawn for the files that are still
        // there, unchanged, is kept - only the slots of files gone or
        // modified (path, modification time and size) are dropped. Dropping
        // everything redrew the whole folder with type glyphs and then the
        // thumbnails a moment later, after deleting one file.
        // A file in `changedPaths` (still listed, new content) is decoded
        // again in the background, its old thumbnail drawn until the new one
        // is in.
        void PruneThumbnailCache(const std::unordered_set<std::string>& keepPaths,
                                 const std::unordered_set<std::string>& changedPaths = {});
        std::string thumbCacheFolder;           // the folder the slots were drawn for
        void PostThumbnailRedraw();
        static std::string ThumbSlotKey(const std::string& path, int w, int h,
                                        ImageFitMode fit, float scale);
        // The same request as the disk cache keys it (see
        // UltraCanvasThumbnailDiskCache.h). Memory and disk must describe a
        // request identically or every tile misses on disk.
        static ThumbnailDiskCache::Request DiskCacheRequestFor(
                const ThumbRequest& req);
        // The image file a tile displays; empty when the entry has none.
        std::string ThumbSourceFor(const FilerEntry& e) const;
        // The exact icon rect + fit mode the draw call will use for an item
        // — prefetch must request identical parameters or its decode would
        // land under a different cache key than the draw looks up.
        void ThumbGeometryForItem(const ItemLayout& item, Rect2Di& outRect,
                                  ImageFitMode& outFit) const;
        // Queues decodes for the tiles in the prefetch band (one viewport
        // past the visible edge in scroll direction).
        void PrefetchThumbnails(IRenderContext* ctx, const Rect2Di& bounds);
        // Swaps thumbFrameWants into the worker queue and forgets pending
        // slots that fell out of the visible + prefetch bands.
        void CommitThumbnailWants();

        // ===== HOST OPERATING-SYSTEM FILE ICONS =====
        // Display > File icons = HostOperatingSystem. Deliberately NOT part
        // of the thumbnail cache above, because it answers a different
        // question: a thumbnail is a picture OF ONE FILE, while this is the
        // icon of a TYPE. Keyed per type and size (HostFileIconKey), a folder
        // of four thousand ".txt" files therefore costs one lookup and holds
        // one pixmap, where the thumbnail cache would key four thousand
        // slots. It is bounded by its own small budget rather than by the
        // thumbnail pools, which a folder of photos would otherwise be able
        // to push the icons out of.
        struct HostIconSlot {
            ThumbState state = ThumbState::Pending;
            std::shared_ptr<UCPixmap> pixmap;   // null once Failed
            size_t bytes = 0;
            uint64_t tick = 0;      // last frame that asked for it (LRU)
            uint8_t attempts = 0;
        };
        struct HostIconRequest {
            std::string key;              // type + size, as the slots are keyed
            std::string path;             // one file of that type to ask about
            bool isDirectory = false;
            int  edge = 0;                // pixels, already bucketed
            uint64_t generation = 0;      // the cache this was asked for
        };
        std::unordered_map<std::string, HostIconSlot> hostIconSlots;
        std::deque<HostIconRequest> hostIconQueue;
        mutable std::mutex hostIconMutex;   // guards these and the counters
        std::condition_variable hostIconCond;
        // One worker: the lookups are a theme read or a shell call, and a
        // folder asks for a handful of distinct types, not thousands.
        std::thread hostIconWorker;
        bool hostIconShutdown = false;
        size_t   hostIconBytes = 0;       // what the held pixmaps occupy
        uint64_t hostIconTick = 0;        // LRU clock for hostIconSlots
        // The clock as the current frame began, and as the frame before it
        // began. A slot asked for after the earlier of the two was drawn in
        // this frame or the last one, so it is on screen, and an eviction
        // never drops it: dropping an icon that is still drawn re-queues
        // it on the next frame, whose answer then evicts another drawn
        // icon - a maximised window of ninety DLLs never settled, each
        // tile flipping between the host's icon and the simple one for as
        // long as the window was open. Two frames rather than one because
        // an answer can land while a frame is half painted, when the
        // tiles not yet reached in this frame only carry last frame's tick.
        uint64_t hostIconFrameTick = 0;
        uint64_t hostIconPreviousFrameTick = 0;
        // Bumped whenever the cache is dropped, so an answer already being
        // looked up when the user switched theme cannot land in the cache
        // that replaced it — it would be an icon from the old theme, kept
        // until the next drop.
        uint64_t hostIconGeneration = 0;
        // A ceiling, because the types a user visits accumulate: at the
        // largest tile size one icon is a quarter of a megabyte, and a long
        // session across many folders would otherwise hold every type it ever
        // saw. Small next to the thumbnail budgets — these are icons, and
        // re-resolving one is a theme read rather than a decode. It bounds
        // what is kept BEYOND the screen: what is on screen is held whatever
        // it costs (see hostIconFrameTick), and the ceiling is met again as
        // soon as those tiles scroll away.
        static constexpr size_t kHostIconBudget = 8 * 1024 * 1024;

        // The host's icon for `e` at `rect`, or null while it is being
        // resolved / when this system has none — the caller then draws the
        // simple icon. Queues the lookup on first ask; never blocks.
        // `deviceScale` is the surface's, so a HiDPI display resolves the
        // icon at the pixels it will actually be drawn with.
        std::shared_ptr<UCPixmap> AcquireHostIcon(const FilerEntry& e,
                                                  const Rect2Di& rect,
                                                  float deviceScale);
        // Icons are resolved at a few standard edges rather than at every
        // pixel size a view happens to use, so re-sizing tiles re-uses what
        // is already held instead of resolving the same types again.
        static int HostIconEdgeFor(const Rect2Di& rect, float deviceScale);
        // Called as a frame begins: everything asked for from now on is
        // what this frame draws, and is safe from eviction (with last
        // frame's) until the frame after next.
        void BeginHostIconFrame();
        void StartHostIconWorkerLocked();
        void StopHostIconWorker();
        void HostIconWorkerMain();
        // Drop the least-recently-drawn icons until the budget is met again.
        // `keepKey` (the one just stored) is never dropped, and neither is
        // anything drawn in this frame or the last - so with a screen full
        // of distinct types the cache runs over budget rather than thrash.
        void EvictHostIconsLocked(const std::string& keepKey);
        // Drop the resolved icons (Display > File icons switched, or the host
        // asked for a refresh). Safe to call with no worker running.
        void DropHostIconCache();

        // Both switch sets share one implementation: `kinds` is the mask and
        // `disabled` the per-format exception list of the set being asked.
        static bool PreviewAllowed(const FilerEntry& e, uint32_t kinds,
                                   const std::set<std::string>& disabled);
        // Fires onDisplayFormatsChanged (if the host installed one).
        void NotifyDisplayFormatsChanged();
        // True when a preview of `e` is worth drawing in a box that size. A
        // page-shaped preview (PDF, 3D model, text page) needs a tile; in the
        // icon column of a Details / List row it would be an indistinct
        // smudge, so those rows keep the type glyph.
        static bool PreviewFitsRect(const FilerEntry& e, const Rect2Di& rect);

        // ===== TEXT-CONTENT PREVIEWS (Text / Docs / Spreadsheets) =====
        // Text-shaped files have no image to decode, so their preview is the
        // beginning of their own content drawn as a miniature page: the first
        // lines for text and documents, the first cells as a grid for
        // spreadsheets. Reading and un-wrapping the file (plain text, the
        // XML inside an ODF / OOXML package, tags stripped from HTML) happens
        // on the same background workers as the image decodes; the draw pass
        // only ever consumes a finished snippet and paints the type glyph
        // until then.
        struct TextPreviewSnippet {
            std::vector<std::string> lines;   // first lines, already trimmed
            bool tabular = false;             // cells are '\t'-separated
        };
        enum class TextPreviewState { Pending, Ready, Failed };
        struct TextPreviewSlot {
            TextPreviewState state = TextPreviewState::Pending;
            TextPreviewSnippet snippet;
            // Same rule as ThumbSlot's: a file that was read and holds no
            // text is done with, a file that could not be read is tried
            // again a few times - a document pasted into the folder a moment
            // ago is routinely unreadable for exactly that long.
            uint8_t attempts = 0;
            std::chrono::steady_clock::time_point retryAfter{};
        };
        std::unordered_map<std::string, TextPreviewSlot> textSlots;  // by path
        std::deque<std::string> textQueue;             // paths to read
        std::vector<std::string> textFrameWants;       // UI thread, per frame
        std::unordered_set<std::string> textPathsInFlight;

        // Copies the finished snippet into `out` and returns true; returns
        // false (draw the glyph) after queueing a background read, while one
        // runs, or when the file has no readable text.
        bool AcquireTextPreview(const FilerEntry& e, TextPreviewSnippet& out);
        // Swaps textFrameWants into the worker queue, like the thumbnails.
        void CommitTextPreviewWants();
        // Draws a snippet as a miniature page (or cell grid) inside `rect`.
        void DrawTextPreview(IRenderContext* ctx, const Rect2Di& rect,
                             const TextPreviewSnippet& snippet);

        // ===== FOLDER CONTENT PREVIEWS =====
        // A folder's icon shows the first pictures inside it. Which files
        // those are takes a directory listing, which the paint path may not
        // make: like the text previews the folder is queued for the
        // background workers, which list it (one listing, no file opened,
        // no metadata call) and keep its first few previewable files by
        // name. The draw pass then asks the ordinary thumbnail pipeline for
        // those files, so a picture inside a folder is decoded once and
        // shared with the tile it gets when the folder is opened at that
        // size. Until the listing lands the folder is drawn as the plain
        // shape; a folder holding nothing previewable stays that way.
        enum class FolderPeekState { Pending, Ready, Failed };
        struct FolderPeekSlot {
            FolderPeekState state = FolderPeekState::Pending;
            // name / path / extension / category only - enough for
            // ThumbSourceFor, which is what decides whether each file has a
            // preview under the Display > Thumbnails switches in force when
            // the folder is drawn.
            std::vector<FilerEntry> files;
        };
        std::unordered_map<std::string, FolderPeekSlot> peekSlots;  // by path
        std::deque<std::string> peekQueue;             // folders to list
        std::vector<std::string> peekFrameWants;       // UI thread, per frame
        std::unordered_set<std::string> peekPathsInFlight;

        // Copies the folder's previewable files into `out` and returns true;
        // returns false (draw the plain shape) after queueing a background
        // listing, while one runs, or when the folder cannot be listed.
        bool AcquireFolderPeek(const FilerEntry& e, std::vector<FilerEntry>& out);
        // Swaps peekFrameWants into the worker queue, like the thumbnails.
        void CommitFolderPeekWants();
        // The files of a listed folder that get a preview right now - the
        // first up to kFolderPreviewCount with a thumbnail source under the
        // current switches - or an empty list while the listing is pending.
        std::vector<FilerEntry> FolderPreviewFiles(const FilerEntry& e,
                                                   const Rect2Di& rect);
        // Draws the folder shape with `previews` peeking out of it.
        void DrawFolderWithPreviews(IRenderContext* ctx, const Rect2Di& rect,
                                    const Color& color,
                                    const std::vector<FilerEntry>& previews);

        // ===== ASYNC FOLDER STATS =====
        // Recursive folder statistics feed the selection info bar (content
        // counts / size of a selected folder) and the size-weighted views
        // (BarSize / TreeMap directory weights). Computing them walks the
        // whole subtree — up to the traversal cap — which on a big or
        // cold-cache tree takes seconds. Done synchronously it stalled the
        // UI: the click that selects a folder froze the window until the
        // walk finished, so opening such a folder took seconds. Instead the
        // stats are computed by a background worker: readers get a
        // not-yet-ready placeholder immediately, and each finished walk
        // posts one (coalesced) redraw so the info bar / layout fills in.
        struct FolderStats {
            uint64_t files = 0;      // recursive
            uint64_t folders = 0;
            uint64_t bytes = 0;
            bool capped = false;     // hit the traversal safety cap
            bool ready = false;      // background walk finished
        };
        std::map<std::string, FolderStats> folderStatsCache; // by folder path
        std::deque<std::string> statsQueue;                  // paths to walk

        // Natural aspect ratio (width / height) of raster image entries, keyed
        // by file path, read from image headers (ProbeImageDimensions, no
        // decode) for the thumbnail-row shrinking. 0 = no usable dimensions or
        // not probed yet (both mean "full height"); an entry present with 0 is
        // also the marker that its probe is already queued. Cleared on rescan.
        // Filled by the same worker as the folder stats: the grid layout asks
        // for every entry of the folder, and opening one file per image on the
        // UI thread is what made a folder of photos take seconds to appear.
        std::unordered_map<std::string, float> aspectCache;
        std::deque<std::string> aspectQueue;                 // headers to read

        // "Extra info" of a media file — image dimensions, audio / video
        // duration + codec — shown in the info bar and the thumbnail dataset
        // lines. Probing means opening the file (and for exotic image
        // containers decoding it), so like the aspects it runs on the worker:
        // EntryExtraInfo() returns the cached text, or "" after queueing the
        // probe (ready == false marks the pending slot so it queues once).
        struct MediaInfoSlot {
            std::string text;
            bool ready = false;
        };
        struct MediaProbeRequest {
            std::string path;
            std::string extension;
            bool isImage = false;    // image dimensions vs. media duration
        };
        std::unordered_map<std::string, MediaInfoSlot> mediaInfoCache;
        std::deque<MediaProbeRequest> mediaQueue;

        // "Is another program holding this file" per shown file, filled by the
        // same worker: the probe is one open that is closed again, but it is
        // an open, and the paint path may not make one. A slot exists from the
        // moment a file is queued (state Unknown), which is what keeps a file
        // drawn every frame from being queued every frame. Dropped with the
        // rest on a rescan, so a refresh - and the folder watch's rescan after
        // a change - is what makes the marking current.
        std::unordered_map<std::string, FileLockInfo> lockCache;
        std::deque<std::string> lockQueue;
        // WHO holds a file is asked only for the one file the cursor rests on
        // (the badge tooltip): on Windows the answer costs a Restart Manager
        // session per file, which is not something a listing may pay. The
        // answer is merged into the same cache entry; `lockHoldersAsked`
        // keeps a cursor sitting on a badge from queueing it every frame.
        std::deque<std::string> lockHolderQueue;
        std::unordered_set<std::string> lockHoldersAsked;

        // Mutable so a const getter (GetEntryLockState) can read a cache the
        // worker writes; the lock is what makes that read safe.
        mutable std::mutex statsMutex;      // guards caches/queues/generation
        std::condition_variable statsCond;
        std::thread statsWorker;
        bool statsShutdown = false;
        uint64_t statsGeneration = 0;       // bumped to drop stale results
        std::atomic<bool> statsRedrawPosted{false};
        std::atomic<bool> aspectsChanged{false};  // a probe changed a row height

        // Non-blocking: returns the cached stats, or a pending placeholder
        // (ready == false) after queueing a background walk of `path`.
        FolderStats GetFolderStats(const std::string& path);
        void StartFolderStatsWorkerLocked();
        void StopFolderStatsWorker();
        void FolderStatsWorkerMain();
        // Re-derives the hovered badge's tooltip text on the UI thread, for an
        // answer that arrived on the worker after the tooltip was shown.
        void PostTooltipRefresh();
        void PostFolderStatsRedraw();

        std::shared_ptr<UltraCanvasMenu> activePopupMenu;

        // Filer clipboard shared across instances (paths + cut flag).
        static std::vector<std::string> clipboardPaths;
        static bool clipboardCut;

        // ===== SCANNING =====
        // usePrefetched: serve the listing from the prefetch cache when a
        // fresh one is there (SetPath navigations). Refresh and the file-list
        // display always rescan — after a file operation the cache is exactly
        // what must not be shown.
        void ScanFolder(bool usePrefetched = false);
        // The raw listing of a real directory: one readdir plus one stat per
        // entry, no widget state touched — runs on the prefetch worker as well
        // as the UI thread. With includeHidden the hidden entries are listed
        // too (flagged), so a prefetched listing can serve either setting.
        // Without it they are skipped before the stat they would cost, and
        // `hiddenSkipped` (when given) counts how many were left out - what
        // the hidden-items notice says.
        // Refuses a command that would write into the listing on screen when
        // that listing cannot be written to - today, a remote drive: the
        // widget can browse one (remoteListing) but has no way to change it.
        // Reports `refusal` - the whole translated sentence for the command,
        // "Cannot rename on a drive: ..." - followed by what a drive can do,
        // through ReportError, and answers true when it refused, so a command
        // reads `if (RefuseWriteHere(Tr("Cannot ... on a drive: ..."))) return;`.
        //
        // Without this the command would reach std::filesystem with a path
        // like "ultracloud://acc/x", which resolves to nothing: the operation
        // fails anyway, but with an error about a missing file rather than an
        // answer about where it was pointed.
        bool RefuseWriteHere(const std::string& refusal);

        // True while the listing on screen is a remote drive's.
        bool ShowingRemoteFolder() const;
        // Whether a rename / delete can be carried out here: always on this
        // computer, and on a drive only when the host wired remoteRename /
        // remoteDelete. The context menu and the hover icon menu grey the
        // item out when not, rather than offering it and then refusing.
        bool CanRenameHere() const;
        bool CanDeleteHere() const;
        // True for a path on a remote drive (the isRemotePath hook). The
        // background readers - thumbnails, text and folder previews, media
        // probes, folder stats - skip such a path: it is not on this disk.
        bool IsRemoteEntryPath(const std::string& path) const;
        // A child name the listing on screen does not already carry ("New
        // folder", then "New folder (2)"...). The remote counterpart of
        // UniqueChildPath, which asks the local filesystem; here the listing
        // in memory is all there is to go on, and a name it misses is refused
        // by the server rather than silently overwriting anything.
        std::string UniqueRemoteChildName(const std::string& base) const;

        void ScanRealDirectory(const std::string& path, bool includeHidden,
                               std::vector<FilerEntry>& out,
                               int* hiddenSkipped = nullptr) const;
        // `e` as the display lists it: an entry handed in by its path alone
        // (EntriesForPaths - a delete from the folder tree) has no type, no
        // icon and no date, and is read with StatEntryForPath; one that
        // cannot be read here (a remote drive, an archive) comes back as is.
        FilerEntry ReadForDisplay(const FilerEntry& e) const;
        // The entry at `path` as a question pictures it: read as the display
        // lists it, or - gone, or never there - its name, `isDirectory` and
        // the type its name says, so the head still shows the right icon.
        FilerEntry EntryForQuestion(const std::string& path, bool isDirectory) const;
        // The per-entry finishing pass every listing gets: weight, attribute
        // letters, shortcut resolution and the info column (the shortcut's
        // target, a compression ratio, or whatever infoProvider returns).
        void DecorateEntry(FilerEntry& e) const;
        void SortEntries();
        void EnsureEffectiveSizes();   // dir weights from the async folder stats

        static void ApplyEntryTypeInfo(FilerEntry& e);
        // Reads a .lnk and fills the entry from it: what it points at, and
        // with it the type, the category and the icon the entry is drawn
        // with. A file that ends in .lnk but is not a shell link is left as
        // the plain file it is. Answers are cached per file (path, size,
        // modification time), so a rescan of a folder full of shortcuts
        // costs no further reads.
        void ResolveShortcutEntry(FilerEntry& e) const;
        // The same for a directory that is really an application: a macOS
        // bundle, whose Info.plist names it, names its executable and names
        // the icon it is drawn with. Cached like the shortcuts above.
        void ResolveBundleEntry(FilerEntry& e) const;

        // ===== FOLDER LISTING PREFETCH =====
        // After a folder settles, a low-priority worker pre-scans its visible
        // subfolders (one level) so entering one serves the listing from
        // memory instead of a cold directory scan — the win is largest on
        // network volumes and spinning disks. A short grace delay keeps quick
        // successive navigations from triggering wasted scans, and each batch
        // is dropped the moment the user navigates again (generation bump).
        // Freshness on use: the cached listing must be younger than
        // kPrefetchMaxAgeSec AND the directory's mtime must be unchanged;
        // anything else falls back to a normal scan. Oversized listings are
        // scanned but not stored — the scan still warms the OS metadata
        // cache, so the real scan on entry is fast anyway.
        struct PrefetchedListing {
            std::vector<FilerEntry> entries;   // raw listing, hidden included
            std::time_t dirMtime = 0;          // dir mtime when scanned
            std::chrono::steady_clock::time_point when;  // scan time
        };
        std::map<std::string, PrefetchedListing> prefetchCache;
        std::deque<std::string> prefetchLru;   // insertion order for eviction
        size_t prefetchCachedEntries = 0;      // entries held across the cache
        std::deque<std::string> prefetchQueue; // folders to pre-scan
        std::mutex prefetchMutex;
        std::condition_variable prefetchCond;
        std::thread prefetchWorker;
        bool prefetchShutdown = false;
        uint64_t prefetchGeneration = 0;       // bumped per navigation
        bool folderPrefetchEnabled = true;

        // Refills the queue with the current listing's subfolders.
        void QueueFolderPrefetch();
        // Moves a fresh cached listing of `path` into `out` (and drops it from
        // the cache either way); false = miss or stale, scan normally.
        bool TakePrefetchedListing(const std::string& path,
                                   std::vector<FilerEntry>& out);
        void StartFolderPrefetchWorkerLocked();
        void StopFolderPrefetchWorker();
        void FolderPrefetchWorkerMain();

        // ===== LAYOUT =====
        void InvalidateFilerLayout() { layoutValid = false; }
        void EnsureLayout();
        void RecomputeLayout();
        Rect2Di ContentBounds() const;
        int  ThumbnailEdge() const;               // tile edge for the thumb modes
        // Natural width/height of a raster image entry (cached), or 0 when the
        // entry is not a measurable raster image.
        float EntryAspect(const FilerEntry& e);
        // Height an entry's thumbnail actually occupies inside an `edge`-wide
        // tile: `edge` for folders, glyph files, vectors and portrait/square or
        // not-yet-measured images; a smaller value for landscape images. Only
        // shrinks below `edge` when shrinkThumbnailRows is on.
        int  ThumbnailImageHeight(const FilerEntry& e, int edge);
        void LayoutDetails(const Rect2Di& area);
        void LayoutList(const Rect2Di& area);
        // Fills detailsColumnWidths with the built-in widths the first time it
        // is needed (and after a reset).
        void EnsureDetailsColumnWidths();
        // Spec/width indices of the Details columns visible right now — the
        // Path column only shows for a file list (search result) display.
        // Splitter drags and layout go through this so the width slots stay
        // addressed by FilerDetailsColumn even while Path is hidden.
        std::vector<size_t> VisibleDetailsSpecIndices() const;
        // Column geometry of one BarSize row. `autoValueWidth` is the measured
        // width of the widest formatted size, used when the value column is on
        // "auto"; the caller measures it because layout has no render context.
        struct BarSizeColumns {
            int nameX = 0, nameWidth = 0;
            int barX = 0, barWidth = 0;
            int valueX = 0, valueWidth = 0;
        };
        BarSizeColumns BarSizeColumnsFor(const ItemLayout& item,
                                         int autoValueWidth) const;
        // Width the BarSize value column is drawn with (auto = measured).
        int BarSizeValueWidthFor(IRenderContext* ctx) const;
        void LayoutThumbnails(const Rect2Di& area);
        void LayoutBarSize(const Rect2Di& area);
        void LayoutTreeMap(const Rect2Di& area);
        void SquarifyRange(std::vector<std::pair<size_t, double>>& weighted,
                           size_t first, size_t last, Rect2Di rect);

        bool IsHorizontal() const { return viewType == FilerViewType::List; }
        int  MaxScrollY() const;
        int  MaxScrollX() const;
        void ClampScroll();
        // Binds the two scroll animators to the offsets above (once, from the
        // constructor) and drops an in-flight glide.
        void BindScrollAnimators();
        void CancelScrollAnimations();

        // The bars of both axes; one is inactive when the view does not scroll
        // that way. List scrolls sideways only, Details both ways (sideways once
        // its columns are pushed past the view), the other views vertically.
        void LayoutScrollbars();
        // A press on a bar: its thumb is held, its track turns a page. False
        // where the press is not on a bar.
        bool PressScrollbars(const Point2Di& local);
        bool HoldsScrollbar() const { return verticalBar.IsHeld() || horizontalBar.IsHeld(); }
        // What the files leave free at the right: they end six pixels before
        // the bar, the element's padding included.
        int  ScrollbarRoom() const { return std::max(0, style.scrollbarStyle.Gutter() + 6 - style.outerPadding); }
        bool ScrollsHorizontally() const;
        bool ScrollsVertically() const;
        void EnsureVisible(size_t entryIndex);
        // The scroll correction of EnsureVisible against the current layout
        // (assumes EnsureLayout already ran). It glides by default, so keyboard
        // navigation scrolls like the wheel does; `animated` is false only where
        // the offset is re-derived rather than moved (the resize anchor).
        void ScrollEntryIntoView(size_t entryIndex, bool animated = true);

        // ===== SCROLL ANCHORING (resize / preview pane) =====
        // Every view reflows when the display area changes width or height —
        // a thumbnail grid re-wraps into a different number of columns, a
        // list re-columns, a treemap is rebuilt entirely — so keeping the
        // pixel scroll offset would land the viewport on completely different
        // files: dragging the split pane, or opening / closing the preview
        // pane, made the file the user was looking at jump off screen.
        // Instead the entry the view is anchored to is remembered before the
        // relayout and put back at the same place in the viewport afterwards.
        // The reference is the selected entry while it is on screen (what the
        // preview pane shows), otherwise the first entry that is visible.
        struct ScrollAnchor {
            bool   valid = false;
            size_t entryIndex = 0;
            // Distance from the viewport's leading edge to the entry's, in
            // pixels; negative while the entry starts just above / left of it.
            int    offset = 0;
        };
        ScrollAnchor CaptureScrollAnchor() const;
        void RestoreScrollAnchor(const ScrollAnchor& anchor);

        // ===== DRAWING =====
        // The folder view + chrome (has several early-return branches); the
        // public Render() calls this and then paints any modal overlay on top.
        void DrawViewContent(IRenderContext* ctx, const Rect2Di& bounds);
        void DrawDetails(IRenderContext* ctx, const Rect2Di& bounds);
        void DrawDetailsHeader(IRenderContext* ctx, const Rect2Di& bounds);
        void DrawDetailsRow(IRenderContext* ctx, const ItemLayout& item, bool hovered);
        void DrawListItem(IRenderContext* ctx, const ItemLayout& item, bool hovered);
        void DrawThumbnailTile(IRenderContext* ctx, const ItemLayout& item, bool hovered);
        void DrawBarSizeRow(IRenderContext* ctx, const ItemLayout& item, bool hovered);
        void DrawTreeMapCell(IRenderContext* ctx, const ItemLayout& item, bool hovered);
        void DrawPlaceholderView(IRenderContext* ctx, const Rect2Di& bounds,
                                 const std::string& message);
        // "Nothing to show" notice for an empty folder / file list: an
        // attention icon above the message, vertically centered in the view.
        // A remote folder being fetched or updated (listingPendingStatus): a
        // thin bar along the foot of the file area, just above the info bar,
        // with a segment sliding across it - one pass every 1.2 s, so it moves
        // while the server says nothing. The entries, or the empty area, are
        // left as they are.
        void DrawListingPendingBar(IRenderContext* ctx, const Rect2Di& bounds);
        Rect2Di ListingPendingBarRect(const Rect2Di& bounds) const;
        // Keeps the bar sliding and the status line current while a fetch is
        // waited for: a periodic timer that re-asks remoteListingStatus and
        // repaints the bar. Stopped as soon as the listing arrives or the
        // folder changes, and in the destructor.
        void StartListingPendingTicks();
        void StopListingPendingTicks();
        // Changes listingPendingStatus, telling the host
        // (onListingPendingChanged) when it changed.
        void SetListingPendingStatus(const std::string& status);
        void DrawEmptyState(IRenderContext* ctx, const Rect2Di& bounds,
                            const std::string& message);
        // ===== NAME FILTER (helpers) =====
        bool EntryMatchesNameFilter(const FilerEntry& e) const;
        // Erase the entries the active filter hides (no-op without one).
        void ApplyNameFilterToEntries();
        // ===== FILE TYPE FILTER (helpers) =====
        // Erase from `list` the files a Hide-mode type filter leaves out and
        // add them to typeFilteredCount; a ShowDimmed filter only counts the
        // files it will dim. A no-op without a filter.
        void ApplyFileTypeFilter(std::vector<FilerEntry>& list);
        // Tells onUnavailableUsed about the first of `targets` that is not there
        // now, and answers whether there was one: the operation then stops.
        bool RefuseUnavailable(const std::vector<FilerEntry>& targets) const;
        // Drawn greyed out: a file a ShowDimmed type filter does not ask for, and
        // an entry that is not there now (FilerEntry::unavailable).
        bool IsDimmedEntry(const FilerEntry& e) const;
        // Create / show / hide the "no matches" action button to match the
        // current filter and listing; positioned under the notice each frame
        // by PositionFilterEmptyButton (called from Render, which measures
        // the label with the pass's context).
        void UpdateFilterEmptyButton();
        void PositionFilterEmptyButton(IRenderContext* ctx);
        // ===== HIDDEN-ITEMS NOTICE (helpers) =====
        // Is the strip on screen right now? (Wanted by the host, something
        // held back, hidden files off, and a view that has a foot to put it
        // on - the whole-area views have none.)
        bool HiddenNoticeVisible() const;
        // The strip's height when it is shown, and where it sits: across the
        // foot of the display, above the selection info bar.
        int  HiddenNoticeStripHeight() const;
        Rect2Di HiddenNoticeBar() const;
        // "3 items are hidden here" for the count of the current listing.
        std::string HiddenNoticeText() const;
        // Create / show / hide the strip's button for the current listing.
        void UpdateHiddenNoticeButton();
        // The notice's gear in the style's tool colours; again on SetStyle,
        // so a theme change reaches it
        void StyleHiddenNoticeSettingsButton();
        void PositionHiddenNoticeButton(IRenderContext* ctx);
        void DrawHiddenItemsNotice(IRenderContext* ctx);
        void DrawEntryIcon(IRenderContext* ctx, const FilerEntry& e,
                           const Rect2Di& rect,
                           ImageFitMode imageFit = ImageFitMode::Contain);
        // The widget's own drawing of a type, what the icons fall back to:
        // the folder shape, or the sheet with the extension on its band.
        void DrawTypeGlyph(IRenderContext* ctx, const FilerEntry& e, const Rect2Di& rect);
        // An entry of `path`'s type and nothing else (DrawTypeIcon,
        // GetTypeColors): name, extension, category, no file read.
        FilerEntry TypeEntryFor(const std::string& path, bool isFolder) const;
        // The small arrow badge in the corner of a shortcut's icon - the one
        // mark that tells a shortcut apart from the file it points at, whose
        // icon it otherwise wears exactly.
        void DrawShortcutOverlay(IRenderContext* ctx, const Rect2Di& rect);
        // The padlock badge in the bottom-left corner of the icon: another
        // program is holding this file, so replacing, renaming or deleting it
        // fails until that program lets go. Only for a file the system
        // actually refuses (FileLockState::Locked) - a file merely open
        // elsewhere blocks nothing and is left to the attribute letter.
        // Hovering it says which program holds the file.
        // `shortcut` says the arrow badge already owns the bottom-left
        // corner, so the padlock stacks above it instead of on top of it.
        void DrawLockOverlay(IRenderContext* ctx, const Rect2Di& rect,
                             bool shortcut);
        // The favorite heart (SetFavoriteMarkProvider) at the outermost left
        // of the item, vertically centred, and the width the row views keep
        // free for it left of the icon (0 without a provider).
        void DrawFavoriteMark(IRenderContext* ctx, const ItemLayout& item);
        // The favorite highlight under the item (Fill, Shade) and over it
        // (Border). Under returns true when it set the name colours for this
        // item, which the caller puts back after drawing it.
        bool DrawFavoriteHighlightUnder(IRenderContext* ctx, const ItemLayout& item);
        void DrawFavoriteHighlightOver(IRenderContext* ctx, const ItemLayout& item);
        int  FavoriteMarkGutter() const;
        // The box an entry's icon is drawn in, per view - the geometry the
        // badges are placed against, so their hit tests land where they are
        // drawn. `outFit` reports the fit mode the same call decided.
        Rect2Di EntryIconRect(const ItemLayout& item,
                              ImageFitMode* outFit = nullptr) const;
        // Where the padlock badge sits inside an icon box, or an empty rect
        // when the box is too small to carry one.
        Rect2Di LockBadgeRect(const Rect2Di& iconRect, bool shortcut) const;
        // The entry whose padlock badge is under `contentPoint` (a point in
        // content coordinates), if any.
        bool LockBadgeAt(const Point2Di& contentPoint, size_t& outEntry) const;
        void DrawSelectionState(IRenderContext* ctx, const ItemLayout& item, bool hovered);
        // True when the entry sits on the clipboard as a pending "cut", so the
        // view can ghost it until the move completes (Explorer-style).
        bool IsCutEntry(const FilerEntry& e) const;
        void DrawHoverIconMenu(IRenderContext* ctx, const ItemLayout& item);
        void DrawIconMenuGlyph(IRenderContext* ctx, IconMenuAction action,
                               const Rect2Di& button, bool enabled = true);
        // Whether a hover icon-menu button may act here: Cut is greyed out on
        // a drive, as the context menu's Cut is (see CutSelection), and
        // Rename / Delete where CanRenameHere / CanDeleteHere say no.
        bool IconMenuActionEnabled(IconMenuAction action) const;
        // The selection rectangle of a running rubber-band drag.
        void DrawMarquee(IRenderContext* ctx);
        void DrawCompressDialog(IRenderContext* ctx, const Rect2Di& bounds);
        void DrawScrollbars(IRenderContext* ctx);
        // Rebuilds columnSplitters for the current view and paints the
        // dividers (hovered / dragged ones highlight like a split-pane
        // splitter). No-op for the views without columns.
        void DrawColumnSplitters(IRenderContext* ctx, const Rect2Di& bounds);
        void DrawSelectionInfoBar(IRenderContext* ctx, const Rect2Di& bounds);
        // The selection info bar's own height, and the hidden-items strip's
        // above it.
        int  SelectionInfoBarHeight() const {
            return (showSelectionInfo && style.infoBarHeight > 0)
                    ? style.infoBarHeight : 0;
        }
        int  HiddenNoticeHeight() const;
        // Everything the two bottom strips take off the file area. The view
        // layout, the scroll extents and ContentBounds all measure the file
        // area with this, so neither strip ever has an entry under it.
        int  InfoBarHeight() const {
            return SelectionInfoBarHeight() + HiddenNoticeHeight();
        }
        bool IsInInfoBar(const Point2Di& localPoint) const;
        // Selection description for the info bar: `primary` is the bold lead
        // (name / "N items selected"), `secondary` the detail run after it.
        void BuildSelectionInfoText(std::string& primary,
                                    std::string& secondary);
        // Runs onSelectionInfoChanged (posted) when the line differs from the
        // one it last reported; called from every paint.
        void ReportSelectionInfoChange();
        // Cached per-file extra info: "1920 × 1080 px" for bitmaps,
        // "3:45 · H.264" for audio / video. Empty when nothing was probed.
        std::string EntryExtraInfo(const FilerEntry& e);
        // Cached "is another program holding this file", queueing the probe
        // on the first ask. Called from the paint path, so it never probes
        // itself: a miss returns an empty (Unknown) answer and the finished
        // probe posts a redraw. Empty as well while the marking is off, or
        // where the platform cannot answer.
        FileLockInfo EntryLockInfo(const FilerEntry& e);
        // The attribute letters of an entry - what DecorateEntry() worked out
        // from the file itself, plus the lock letter, which is only known once
        // the background probe has answered.
        std::string EntryAttributeText(const FilerEntry& e);
        std::string EllipsizeText(IRenderContext* ctx, const std::string& text,
                                  int maxWidth) const;
        // Plain cut to a width, without the "…" — for the cells of a
        // spreadsheet preview, where a column is only a few characters wide
        // and the ellipsis would be the only thing left of the value.
        std::string TruncateTextToWidth(IRenderContext* ctx, const std::string& text,
                                        int maxWidth) const;
        // Ellipsizes an entry's name for the space it is drawn in and records
        // whether it had to be shortened, so the hover tooltip only pops for
        // names that are actually cut off.
        std::string EllipsizeEntryName(IRenderContext* ctx, size_t entryIndex,
                                       const std::string& name, int maxWidth);
        // Breaks `text` into at most `maxLines` lines that each fit `maxWidth`,
        // for the captions of the tile-shaped views (UltraCanvasTextWrapping.h
        // does the work; these bind it to the context's font and the style).
        // Breaks land after a separator (space, -, _, .), before the capital
        // that opens the next word of a PascalCase name (see
        // captionCamelCaseBreaks) or between whole words; a word is only
        // broken apart when it has to be — never for
        // the sake of the last character or three of it, and a line may use
        // captionOverflowSlack pixels of the caption's inset to keep one
        // whole. When the text still does not fit, the head of what is left
        // is dropped and the last line opens with "…", keeping the end of the
        // name (extension) visible. `outTruncated` reports whether anything
        // was dropped. A text that fits its lines completely is re-broken at
        // the smallest line width needing no extra line, so the lines come out
        // near equal ("CoderBox" / "compiler.png" instead of the greedily
        // filled "CoderBox compiler" / ".png") without changing the count.
        std::vector<std::string> WrapText(IRenderContext* ctx,
                                          const std::string& text,
                                          int maxWidth, int maxLines,
                                          bool* outTruncated = nullptr) const;
        // The greedy pass behind WrapText: fills each line up to `lineWidth`
        // before breaking. Line count only depends on this pass, so the
        // layout's CaptionLinesFor uses it directly, skipping the balancing.
        std::vector<std::string> WrapTextGreedy(IRenderContext* ctx,
                                                const std::string& text,
                                                int lineWidth, int maxLines,
                                                bool* outTruncated) const;
        // Wrapping rules for a caption of `lineWidth`, from the style.
        TextWrapping::Options CaptionWrapOptions(int lineWidth, int maxLines) const;
        // FilerStyle::captionOverflowSlack, resolved (0 = from smallFontSize).
        int  CaptionOverflowSlack() const;
        // WrapText for an entry name; records whether it had to be shortened,
        // so the hover tooltip only pops for names that are really cut off.
        std::vector<std::string> WrapEntryName(IRenderContext* ctx, size_t entryIndex,
                                               const std::string& name,
                                               int maxWidth, int maxLines);
        // FilerStyle::captionMaxLines, resolved: 0 (no limit) as INT_MAX.
        int  CaptionLineLimit() const;
        // Lines a caption needs for `name` at `maxWidth` (1..captionMaxLines).
        int  CaptionLinesFor(IRenderContext* ctx, const std::string& name,
                             int maxWidth) const;
        int  NameLineHeight() const;            // one wrapped caption line
        int  CaptionBandHeight(int lines) const;// caption strip for `lines`
        // FilerStyle::extensionBadgeHeight, resolved (0 = from smallFontSize).
        int  ExtensionBadgeHeight() const;
        // The Display > File extensions tag of a thumbnail tile, painted over
        // the foot of its icon box (`box`) so no tile grows for it. Draws
        // nothing while the badge is off or the entry carries no extension.
        void DrawExtensionBadge(IRenderContext* ctx, const FilerEntry& e,
                                const Rect2Di& box);
        // Per-entry "the drawn name is shortened" flags, refreshed by the draw
        // pass for the items it paints (sized with `entries`).
        std::vector<uint8_t> nameTruncated;

        // Thumbnail dataset lines (Display > Dataset): the formatted values of
        // the enabled fields that apply to this entry, top to bottom.
        std::vector<std::string> DatasetLinesFor(const FilerEntry& e);
        // How many enabled dataset fields there are — the number of caption
        // lines reserved per tile so the grid stays aligned across file kinds.
        int  DatasetLineCount() const;
        int  DatasetLineHeight() const;

        // The font size the item name is drawn at in the current view — the
        // rename editor uses the same so editing matches the display exactly
        // (thumbnail / treemap captions use the small size, rows the base size).
        float ItemNameFontSize() const;

        // ===== HIT TESTING =====
        Point2Di ToContentPoint(const Point2Di& localPoint) const;
        int  ItemAt(const Point2Di& contentPoint) const;   // entry index or -1
        // True when a content-space point falls on the item's name text (not its
        // icon) — a click there on the already-selected entry starts an inline
        // rename (Windows style, after a short delay).
        bool IsOnItemName(const ItemLayout& item, const Point2Di& contentPoint) const;
        int  IconMenuActionAt(const Point2Di& localPoint, size_t& outEntry) const;
        int  DetailsHeaderColumnAt(const Point2Di& localPoint) const;
        // Sorts by the column whose title is at the point, or turns the order
        // round when it is sorted by it already; false when none is there.
        bool ClickDetailsHeader(const Point2Di& localPoint);
        // Splitter under a widget-local point — its own index (the column it
        // belongs to, see ColumnSplitterHit::index), or -1. The grab area is
        // the painted strip grown by splitterHitMargin on both sides.
        int  ColumnSplitterAt(const Point2Di& localPoint) const;

        // ===== INTERACTION =====
        // Column splitter drag, mirroring UltraCanvasSplitPane's splitter:
        // the press snapshots the two adjacent column widths and every move
        // re-splits that pair by the pointer delta.
        void BeginColumnSplitterDrag(int index, const Point2Di& localPoint);
        void UpdateColumnSplitterDrag(const Point2Di& localPoint);
        void EndColumnSplitterDrag();
        void NotifyColumnWidthsChanged();
        // Shows / hides the hover tooltip for the icon-menu button or the
        // truncated item name under the cursor. The window point is where the
        // tooltip pops; it is passed in rather than read from an event so a
        // scroll can refresh the tooltip with no event to hand.
        void UpdateHoverTooltip(const Point2Di& localPoint,
                                const Point2Di& windowPoint);
        void HideHoverTooltip();
        // Puts the current tooltip up again with freshly derived text, for a
        // tooltip whose text arrives after it was shown (the padlock badge,
        // waiting for the holder names). A no-op while nothing is hovered.
        void RefreshHoverTooltip();
        // The sentence a padlock badge shows, and the holder-name probe it
        // starts on first hover.
        std::string LockTooltipText(const FilerEntry& e);
        // Re-derives the hovered item, its icon menu and its tooltip at the
        // last known pointer position. Runs once per paint and returns
        // immediately unless the content moved under the cursor since the
        // hover was last worked out.
        void RefreshHoverState();
        // Records where an incoming pointer event puts the cursor, so the
        // hover can be re-derived later with no event in hand.
        void RememberPointer(const UCEvent& event);

        void HandleItemClick(int index, bool ctrl, bool shift);
        void ActivateEntry(size_t index);          // double-click / Enter
        void OpenActivatedEntry(const FilerEntry& e);   // ActivateEntry's last step: host or OS
        // A file a cloud provider has not put on the device (notDownloaded,
        // or FolderAccess::NeedsDownload): fetches it and calls `open` with
        // it once it is here, and answers true; false, doing nothing, for any
        // other file.
        bool FetchBeforeOpening(const FilerEntry& e,
                                std::function<void(const FilerEntry&)> open);
        // FetchBeforeOpening for several: fetches every file among `list` a
        // cloud provider has not put on the device, side by side, and calls
        // `use` with them all (notDownloaded cleared) once the last is here.
        // When one cannot come, it is reported and `use` is not called. With
        // nothing to fetch `use` runs at once. Open with and the default
        // application's several-file open go through here.
        void FetchEntriesThen(std::vector<FilerEntry> list,
                              std::function<void(std::vector<FilerEntry>)> use);
        // A file (never a folder) whose content is not on the device yet.
        static bool EntryNeedsFetching(const FilerEntry& e);
        void OpenContextMenu(const Point2Di& localPoint);
        void OpenPopupMenuAt(const Point2Di& localPoint);   // activePopupMenu, once it is filled
        void CopySelectedPaths();   // the selection's paths as text, one per line
        std::vector<size_t> SelectionOrItem(int index) const;
        void SelectionToClipboard(bool cut);
        void EntriesToClipboard(const std::vector<FilerEntry>& targets, bool cut);
        // What an action aimed at one entry operates on: the whole selection
        // when that entry is part of it, otherwise just the entry itself. The
        // hover icon-menu buttons use this so pressing one never has to select
        // the entry first (which would re-target an attached preview).
        std::vector<FilerEntry> SelectionOrEntry(size_t entryIndex) const;
        // Delete an explicit set (confirmDelete / the built-in dialog still
        // gate it). DeleteSelection() is this over the selected entries.
        void DeleteEntries(const std::vector<FilerEntry>& victims,
                           FilerDeleteMode preferred = FilerDeleteMode::MoveToTrash);
        // Entry that should inherit the selection once `victims` are gone:
        // the first survivor after them, else the last one before them.
        // Empty when the folder holds nothing else.
        std::string NeighbourPathAfterRemoval(
                const std::vector<FilerEntry>& victims) const;
        // Paste fallback when the clipboard holds no files: writes the raw
        // clipboard data (an image or text copied in another program) as a
        // new file into the current folder. False = nothing pastable there.
        bool PasteClipboardDataAsFile();
        // ===== DRAGGING ENTRIES =====
        // Picks up the pressed item (or the selection containing it) and runs
        // the in-widget drag; the pointer stays captured for its duration.
        void BeginItemDrag(const Point2Di& localPoint);
        // Tracks the cursor: highlights the folder under it, keeps the badge
        // following it across the whole window and hands the drag over to the
        // native OS drag once the cursor leaves the window.
        void UpdateItemDrag(const Point2Di& localPoint);
        // Drop: files land in the highlighted folder (moved, or copied when
        // `copy`); a release over another element of the window hands them to
        // it, and a drop on nothing simply ends the drag.
        void FinishItemDrag(const Point2Di& localPoint, bool copy);
        void CancelItemDrag();             // Escape / lost pointer
        void EndDragGesture();             // clears the armed / running state
        // Moves (or copies) `paths` into `destDir`, skipping sources that are
        // already there and folders dropped into themselves. Rescans on change.
        // Asks first when SetDropConfirmation says this drop needs it.
        void DropPathsInto(const std::vector<std::string>& paths,
                           const std::string& destDir, bool copy);
        // Does dropConfirmation want this drop confirmed?
        bool DropNeedsConfirmation(bool copy) const;
        // A move asked for by a paste (Cut + Paste) asks when the drop
        // confirmation covers moves.
        bool PasteMoveNeedsConfirmation() const;
        // The "Move / Copy N items into <folder>?" dialog: the facts (from,
        // into, how much), the entries, and BOTH verbs as buttons with the
        // one the gesture asked for (`copyRequested`) as the coloured
        // default. `proceed(copy)` runs with the verb that was chosen and
        // nothing runs on Cancel; with dialogs disabled it runs straight
        // away with the requested verb, so a drop is never lost.
        void ConfirmTransfer(const std::vector<std::string>& sources,
                             const std::string& destDir, bool copyRequested,
                             std::function<void(bool copy)> proceed,
                             std::function<void()> onCancel = nullptr);
        // Folder entry under a widget-local point that the running drag may be
        // dropped on (never one of the dragged items), or -1.
        int  DragDropFolderAt(const Point2Di& localPoint) const;
        // The same for any set of dragged paths (empty when the drag does not
        // say what it carries, as one from another program may not).
        int  DropFolderAt(const Point2Di& localPoint,
                          const std::vector<std::string>& dragged) const;
        // Drop-folder highlight (the badge is drawn by the window overlay):
        // this widget's own drag, or one from elsewhere over it.
        void DrawDragFeedback(IRenderContext* ctx, const Rect2Di& bounds);
        // ----- the running drag over the rest of the window -----
        // Tells the element under `windowPoint` about the drag (DragEnter the
        // first time, DragOver on every move) and the one it was over before
        // that it left. `overThisWidget`: the cursor is back over this widget,
        // so no other element is under it.
        void UpdateDragHoverElement(const Point2Di& windowPoint, bool overThisWidget);
        // Sends DragLeave to the element the drag was over, if any.
        void LeaveDragHoverElement();
        // A drag event for `element` at `windowPoint`, carrying the dragged
        // paths, delivered as the window delivers one (to the element, then up
        // through the containers around it until one takes it).
        void SendDragEvent(UltraCanvasUIElement* element, UCEventType type,
                           const Point2Di& windowPoint);
        // The file display of this window under `windowPoint` other than this
        // one, or null: the release lands in it directly (DropOnOtherDisplay).
        UltraCanvasFilerWidget* OtherDisplayAt(const Point2Di& windowPoint) const;
        // ----- a drag from elsewhere over this widget -----
        // Follows the cursor of a drag that started outside this widget: the
        // folder under `localPoint` becomes the framed drop target, or the
        // folder the widget shows when there is none.
        void UpdateIncomingDrop(const Point2Di& localPoint,
                                const std::vector<std::string>& dragged);
        void ClearIncomingDrop();
        // Where files dropped at `localPoint` go: the folder entry under it
        // (never one of `dragged`), else the folder the widget shows.
        std::string IncomingDropFolderAt(const Point2Di& localPoint,
                                         const std::vector<std::string>& dragged) const;
        // Files dragged here from another file display of the same window,
        // released at `localPoint`: moved, or copied when `copy` (the source
        // display read the setting and the modifiers), into the folder under
        // the pointer or the one shown.
        void DropOnOtherDisplay(const std::vector<std::string>& paths,
                                const Point2Di& localPoint, bool copy);
        // ----- drag badge (window overlay, so it survives the widget border) -
        // Widget-local → window coordinates.
        Point2Di ToWindowPoint(const Point2Di& localPoint) const;
        // Is a window-coordinate point still on the window's client area?
        bool IsInsideWindow(const Point2Di& windowPoint) const;
        // Measures dragLabel into dragBadgeSize (once per gesture).
        void MeasureDragBadge();
        // Badge rectangle for a cursor position, kept inside the window.
        Rect2Di DragBadgeRect(const Point2Di& windowPoint) const;
        // (Re)places the badge overlay on the window / takes it down again.
        void UpdateDragOverlay(const Point2Di& localPoint);
        void HideDragOverlay();
        // Paints the badge; `badgeRect` is in window coordinates.
        void DrawDragBadge(IRenderContext* ctx, const Rect2Di& badgeRect);
        // Release over another element of the same window (one that is not a
        // file display - see DropOnOtherDisplay): the files are offered to it
        // as a Drop event, exactly like an external drop.
        void DeliverInWindowDrop(const Point2Di& windowPoint,
                                 const std::vector<std::string>& paths);
        // Starts the native OS drag of the current selection (drag-out).
        bool StartNativeDragOfSelection();
        // Starts the native OS drag of an explicit file set.
        bool StartNativeDragOfPaths(const std::vector<std::string>& paths);
        // Files dropped onto the widget from somewhere else go into `destDir`
        // (empty: the folder the widget shows) - moved, or copied when `copy`
        // (sources already there are skipped). Local files dropped on a
        // remote folder go up to it, a drive's entries dropped on a local
        // folder come down into it.
        void AcceptDroppedFiles(const std::vector<std::string>& paths,
                                const std::string& destDir, bool copy);
        // The remote counterpart: the paths go to the host's remoteUpload,
        // which puts them onto the drive the shown folder is on. Nothing is
        // copied locally; what arrives is shown by the host's refresh.
        // Does any of these live on a drive rather than on this computer?
        // Asked before a path is handed to std::filesystem, to another
        // application, or to the system clipboard - none of which can do
        // anything with an ultracloud:// path.
        bool AnyRemotePath(const std::vector<std::string>& paths) const;
        // `destDir` empty: the folder the widget shows.
        void UploadDroppedFiles(const std::vector<std::string>& paths,
                                const std::string& destDir = std::string());
        // The other direction: remote paths dropped on a LOCAL folder go to
        // the host's remoteDownload, which fetches them into it. Nothing is
        // copied here either; what arrives is shown by the host's refresh.
        void DownloadDroppedFiles(const std::vector<std::string>& paths,
                                  const std::string& destDir);
        // Commit / abandon the inline rename. `restoreFocus` gives the
        // keyboard focus back to the widget after the editor is removed —
        // the Enter / Escape / programmatic paths want that; the focus-loss
        // path must not steal the focus back from whatever just took it.
        void CommitRename(bool restoreFocus = true);
        void CancelRename(bool restoreFocus = true);
        // CancelRename without running a refresh held for the rename: for a
        // caller that rescans next anyway (SetPath) or opens another editor
        // on an entry index it holds (StartRename).
        void CloseRenameEditor(bool restoreFocus = true);
        // A Refresh() asked for while the rename editor was open, run now
        // that it is closed.
        void RunRefreshHeldForRename();
        bool refreshHeldForRename = false;
        // The name-field rectangle the rename editor covers (content space).
        Rect2Di RenameFieldRect(const ItemLayout& item) const;
        // Moves the rename editor onto the renamed item (widget-local, scroll
        // applied); called every frame while a rename runs so the editor
        // tracks scrolling and relayouts.
        void PositionRenameInput();
        // Removes the editor child (see CommitRename for restoreFocus).
        void DestroyRenameInput(bool restoreFocus);
        // Deferred Windows-style rename (single click on the selected entry's
        // name): arm the delay timer on release / drop the pending rename.
        void ArmPendingRenameTimer();
        void CancelPendingRename();
        // ===== RUBBER-BAND SELECTION =====
        Rect2Di MarqueeRect() const;       // normalized, content space
        // Tracks the moving corner: auto-scrolls at the viewport edge and
        // reselects the entries the rectangle touches.
        void UpdateMarquee(const Point2Di& localPoint);
        void FinishMarquee();              // release: keep the result
        void CancelMarquee();              // Escape: restore the old selection
        void FireSelectionChanged();
        // Drop `paths` out of the selection (firing onSelectionChanged) before
        // the widget moves them. A host that feeds a preview pane from the
        // selection - the UltraFiler media preview - still has the file open
        // through its document engine, and an open handle makes the move fail
        // on Windows. The notification is synchronous, so the preview is closed
        // by the time the move runs.
        void DeselectPathsForModification(const std::vector<std::string>& paths);
        // Reports a user-made change to onFolderModified. An empty argument
        // means the displayed folder (skipped in file-list mode, where the
        // displayed folder is not where the change landed).
        void NotifyFolderModified(const std::string& folderPath = "");
        void ReportError(const std::string& message);
        // An extraction of `archivePath` that did not succeed. `detail` is
        // UCVFSBridge::ExtractArchive's outError: when it lists entries (the
        // archive was extracted only in part - entries refused as unsafe,
        // entries that could not be written) a dialog names them, one per
        // line, and the status line says the extraction was incomplete;
        // any other failure goes to the status line as before, with the
        // reason appended.
        void ReportExtractionProblem(const std::string& archivePath,
                                     const std::string& detail);
        // Whether an ExtractArchive outError describes a partial extraction
        // (a heading line ending in ':' followed by entries) rather than an
        // archive that could not be extracted at all.
        static bool IsPartialExtraction(const std::string& detail);
        std::string UniqueChildPath(const std::string& baseName) const;

        // ===== COPY / MOVE / DELETE WORKER =====
        // Copying, moving and deleting run on a worker thread, and a progress
        // window opens over them once the operation has been running for
        // progressWindowDelayMs (2 s unless the host set another). Anything
        // quicker never shows a window at
        // all: a file manager that flashes a dialog for every copied text file
        // is worse than one that shows none. Packing and unpacking (ArchiveJob
        // below) open theirs at once instead, because those are never quick.
        //
        // The queues themselves stay on the UI thread, because their conflict
        // and problem dialogs are answers only the user can give: the worker
        // walks the queue until it reaches an entry that needs one, hands the
        // queue back, and the UI thread asks and starts the next stretch.
        // While a stretch runs, the queue belongs to the worker and the UI
        // thread does not touch it.
        struct FileOperation {
            std::string title;      // window title: "Copying" / "Deleting"
            std::string caption;    // the line above the ring
            std::chrono::steady_clock::time_point started;
            std::shared_ptr<UltraCanvasProgressDialog> dialog;   // after 2 s
            // Set the moment the window was due, whether or not one could be
            // made: with dialogs unavailable Show() answers nullptr, and
            // without this the poll timer would ask it again every tick.
            bool dialogDue = false;
            TimerId timer = InvalidTimerId;
            std::atomic<bool> cancelled{false};
            // What the ring shows. Every entry of the queue is worth
            // kFileOpItemUnits of the total, and the bytes (a copy) or entries
            // (a delete) inside it move the ring within that slice — see
            // FileOpItemCredit. Counting the whole queue up front was the
            // alternative, and it would mean walking every tree before
            // touching anything: for a move, where each entry is one instant
            // rename, that walk is longer than the move itself.
            std::atomic<uint64_t> totalUnits{0};
            std::atomic<uint64_t> doneUnits{0};
            // The progress window's figures. What is done is counted as the
            // work goes (one atomic add per file); the totals are known only
            // when the operation is one entry and the work counted it anyway
            // before starting on it (CountTreeBytes / CountTreeEntries) -
            // nothing is walked for the window's sake.
            std::atomic<uint64_t> doneItems{0};
            std::atomic<uint64_t> doneBytes{0};
            std::atomic<uint64_t> totalItems{0};
            std::atomic<uint64_t> totalBytes{0};
            std::atomic<bool> totalsKnown{false};
            bool singleEntry = false;   // one entry queued: its count is the total
            bool countsBytes = false;   // a copy moves bytes; a delete does not
            // The route the window shows: "ULTRA OS" -> "Projekte".
            std::string routeFrom;
            std::string routeTo;
            // Pause in the window: the worker waits between files and between
            // the chunks of a big one (FileOpItemCredit::Cancelled).
            std::atomic<bool> paused{false};
            // "Run in background": no window opens again; the host hears the
            // progress through onBackgroundProgress instead.
            bool background = false;
            std::mutex mutex;
            std::string currentFile;                  // guarded by mutex
            std::vector<std::string> deferredErrors;  // guarded by mutex
            // The stretch of the queue currently running off the UI thread.
            std::thread worker;
            std::atomic<bool> running{false};
            std::atomic<bool> finished{false};
            std::function<void()> onStretchDone;      // runs on the UI thread
            // Without an application timer (a headless host, a test) there is
            // nothing to collect a worker, so the stretches run on the calling
            // thread — one after the other through here rather than nested, so
            // a long queue does not recurse once per entry.
            std::function<void()> syncWork;
            std::function<void()> syncDone;
            bool syncActive = false;
        };
        std::unique_ptr<FileOperation> fileOp;

        // One queue entry's share of the ring. The worker reports the bytes it
        // copied (or the entries it removed) inside the entry, and this turns
        // them into that entry's kFileOpItemUnits-wide slice of the operation:
        // one huge file moves the ring smoothly, a queue of small ones moves
        // it a step at a time. A `total` of 0 means the size was not counted
        // (a move is one rename, not a walk): the file name is still reported
        // and Finish credits the slice in one go.
        struct FileOpItemCredit {
            FileOperation* op = nullptr;
            uint64_t slice = 0;     // units this queue entry is worth
            uint64_t total = 0;     // bytes / entries in it, 0 = not counted
            // A step that must not be interrupted half way through turns this
            // off - removing the source of a cross-volume move, once the copy
            // is safely there. The file names keep coming; Cancel takes effect
            // at the next entry of the queue instead of inside this one.
            bool heedCancel = true;
            uint64_t done = 0;      // of `total`, so far
            uint64_t credited = 0;  // units already added to op->doneUnits
            // An entry of the queue as it was asked for, not one a folder
            // merge spliced in: only its count can be the operation's total.
            bool topLevel = true;
            // What this entry added to the window's figures, for Rollback.
            uint64_t itemsCounted = 0;
            uint64_t bytesCounted = 0;
            // Why the copy stopped, in words, when no error code can say it: a
            // file the cloud provider could not deliver (CopyTreeWithProgress
            // on iOS). Preferred to the error code's message where it is set.
            std::string failure{};
            // Waits while the window is paused; true once the user cancelled.
            bool Cancelled() const;
            // One file or folder handled, with its bytes (a copy); and bytes
            // of a big file as its chunks go.
            void CountItem(uint64_t bytes = 0);
            void CountBytes(uint64_t bytes);
            void SetFile(const std::string& file);
            void Step(uint64_t units, const std::string& file);
            void Finish();          // credit the rest of the slice
            void Rollback();        // an attempt that failed credits nothing
        };

        // Why the worker handed the queue back: it walked it to the end, the
        // user cancelled, or the entry at `next` needs a dialog — a name that
        // is taken, a write-protected entry, or an attempt that failed.
        enum class FileOpStop { Done, Cancelled, Conflict, Protected, Problem };

        // Opens a progress session for `title` / `caption` over `itemCount`
        // queue entries. No window opens here; the poll timer opens one when
        // the operation turns out to be a long one. Ended by EndFileOperation.
        void BeginFileOperation(const std::string& title,
                                const std::string& caption, size_t itemCount);
        // Runs `work` on the file-operation worker; `onDone` runs on the UI
        // thread once it returns. One stretch at a time.
        void RunFileOperationStretch(std::function<void()> work,
                                     std::function<void()> onDone);
        void PollFileOperation();   // UI timer: opens / feeds / closes the window
        void EndFileOperation();    // joins the worker and drops the session
        bool FileOperationBusy() const;   // a stretch is on the worker right now
        // Shows the errors the worker collected on its way through the queue
        // (it cannot open a dialog, or even touch the widget, itself).
        void FlushFileOperationErrors();
        // The caption above the ring: "3 items to \"Backup\"" and the like.
        // A hold that keeps every folder watch in the process off the
        // folders among `victims` (UltraCanvasFolderWatchHold); null when
        // there are none.
        static std::unique_ptr<UltraCanvasFolderWatchHold>
        HoldWatchesOffFolders(const std::vector<FilerEntry>& victims);
        // What a file operation's window says it is doing, as one translated
        // sentence: one entry by its name, several by their number
        enum class FileOperationVerb { Copying, Moving, MovingToTrash, Deleting };
        static std::string FileOperationCaption(FileOperationVerb verb,
                                                size_t itemCount,
                                                const std::string& firstName,
                                                const std::string& target);

        // Copies `from` to `to` (which must not exist yet), crediting bytes as
        // it goes and stopping when the user cancels. Symlinks are followed,
        // exactly as in the std::filesystem::copy(..., recursive) call this
        // replaces. False = cancelled, or `ec` says why it failed.
        static bool CopyTreeWithProgress(const std::string& from,
                                         const std::string& to,
                                         FileOpItemCredit& credit,
                                         std::error_code& ec);
        // Removes `path` and everything under it, crediting entries as it
        // goes: post-order, and a symlink is removed as the link it is —
        // std::filesystem::remove_all's semantics, which this replaces.
        // `failedPath`, when given, names the entry the failure is about:
        // a file deep inside `path` as often as `path` itself. Every entry
        // goes through RemoveFileSystemEntry (UltraCanvasFileRemoval.h), so
        // a read-only file or folder is no obstacle and an entry Windows
        // still lists as delete pending counts as gone; `problem`, when
        // given, says what a failure means (in use, not permitted, ...). A
        // failure that is "in use" is tried once more after this process
        // let go of the files its image loader still holds - the thumbnails
        // of the pictures being deleted, mapped by libvips, were what made
        // Windows refuse them to everybody.
        static bool RemoveTreeWithProgress(const std::string& path,
                                           FileOpItemCredit& credit,
                                           std::error_code& ec,
                                           std::string* failedPath = nullptr,
                                           FileRemovalProblem* problem = nullptr);
        // One pass of the above, recursive; RemoveTreeWithProgress adds the
        // second attempt.
        static bool RemoveTreeLevel(const std::string& path,
                                    FileOpItemCredit& credit,
                                    std::error_code& ec,
                                    std::string* failedPath,
                                    FileRemovalProblem& problem);
        // Copies one file, in chunks once it is big enough for the ring to
        // move inside it (and for Cancel to be answered before it ends).
        static bool CopyFileWithProgress(const std::string& from,
                                         const std::string& to,
                                         FileOpItemCredit& credit,
                                         std::error_code& ec);
        // What the two above will report for `path`: bytes plus one per entry
        // (so a tree of empty files still moves the ring), or entries. Both
        // give up when the operation `credit` belongs to is cancelled.
        static uint64_t CountTreeBytes(const std::string& path,
                                       const FileOpItemCredit& credit);
        // The same walk, with the entries (the root among them) and the bytes
        // apart; false when it was cancelled half way.
        static bool CountTree(const std::string& path, const FileOpItemCredit& credit,
                              uint64_t& entries, uint64_t& bytes);
        static uint64_t CountTreeEntries(const std::string& path,
                                         const FileOpItemCredit& credit);

        // ===== PASTE CONFLICTS =====
        // One paste in flight: the sources not yet processed and the choices
        // the conflict dialog collected so far.
        // An entry a paste or delete left where it was, for the summary at
        // the end and its "… again" button: the entry, why, and (a paste)
        // the folder it was headed for.
        struct SkippedItem {
            std::string path;
            std::string reason;
            std::string folder;
            // Skipped because its name was taken where it went (a Skip, or a
            // Replace whose condition the pasted file did not meet): what the
            // summary's options for copying again are about.
            bool nameTaken = false;
        };
        // The summary's "Copy skipped items again": the skipped entries
        // grouped by destination, pasted one group after the other (one
        // paste runs at a time).
        struct PasteRetry {
            std::vector<std::pair<std::string, std::vector<std::string>>> groups;
            size_t index = 0;
            bool cut = false;
        };
        std::unique_ptr<PasteRetry> pasteRetry;
        FilerRetryConflictAnswer retryConflicts;   // for the whole retry
        // Set by ContinuePasteRetry for the StartPaste it is about to make,
        // and taken by it in place of the host's conflict policy.
        std::optional<FilerRetryConflictAnswer> nextPasteConflicts;
        void RetrySkippedPaste(const std::vector<SkippedItem>& items, bool cut,
                               FilerRetryConflictAnswer conflicts = FilerRetryConflictAnswer());
        // The last choices of the conflict question's options panel, for the
        // next question of the session: the replace condition, and whether
        // the panel was open.
        PasteReplaceCondition lastReplaceCondition = PasteReplaceCondition::Unconditionally;
        // ... and whether its Keep both skips identical files.
        bool lastKeepBothSkipsIdentical = false;
        bool replaceOptionsOpen = false;
        void ContinuePasteRetry();

        struct PendingPaste {
            std::string folder;
            std::vector<std::string> sources;
            // A move: no watch in the process holds a source folder or
            // anything in it until the paste is through - on Windows a
            // watched subfolder (another display showing it) refuses the
            // folder's rename.
            std::unique_ptr<UltraCanvasFolderWatchHold> watchHold;
            // Per source, where it goes (empty = `folder`) and what it is:
            // an ordinary entry, an entry of a folder being MERGED into an
            // existing folder (it goes into that folder), or the merged
            // folder itself once its entries are through (a move removes it
            // when it is empty by then). Parallel to `sources`; a merge
            // splices its entries in after the folder they came from.
            enum class ItemKind : unsigned char { Entry, MergedEntry, MergedFolder };
            std::vector<std::string> itemFolders;
            std::vector<ItemKind> itemKinds;
            size_t next = 0;
            bool cut = false;
            // A copy of several entries: their sizes, counted once up front
            // (CountPasteTotals) - entries + bytes per source, as CountTreeBytes
            // gives them - and whether that was done.
            struct Counted { uint64_t entries = 0; uint64_t bytes = 0; bool dropped = false; };
            std::unordered_map<std::string, Counted> counted;
            bool totalsCounted = false;
            PasteConflictAction action = PasteConflictAction::KeepBoth;
            bool applyToAll = false;   // reuse `action` for later file conflicts
            // What a Replace of a file asks of the pasted file first.
            PasteReplaceCondition replaceCondition = PasteReplaceCondition::Unconditionally;
            // The same for folders whose name is taken: Merge, Replace or
            // Skip, remembered apart from the file answer because Merge means
            // nothing for a file.
            PasteConflictAction folderAction = PasteConflictAction::Merge;
            bool applyToAllFolders = false;
            bool changed = false;
            // What the summary at the end lists: the entries that were not
            // pasted, with why (a failure the user or the policy skipped, a
            // conflict answered with Skip), and how many were.
            std::vector<SkippedItem> skipped;
            size_t pasted = 0;
            // The chosen entries that arrived - the top of the queue, not the
            // entries a merge spliced in - for onTransferFinished.
            size_t arrivedFiles = 0;
            size_t arrivedFolders = 0;
            std::string firstArrived;
            size_t requested = 0;     // entries the paste was asked to take
            // The folders a move actually emptied - the parent of every
            // source that was renamed away. The caller of a paste knows the
            // destination and nothing else, so these are reported to
            // onFolderModified by FinishPendingPaste (a Ctrl+X in one folder
            // and a Ctrl+V in another is the case this exists for: without
            // it the folder the entry left never hears that it changed).
            std::vector<std::string> vacatedFolders;
            // Failure handling: skip every failing entry / grant each one
            // silent retry, and the per-entry state they consume.
            bool skipFailedForAll = false;
            bool retryFailedForAll = false;
            bool currentRetried = false;
            PasteConflictAction currentAction = PasteConflictAction::KeepBoth;
            // The conflict dialog's answer for the entry at `next` alone
            // (the "for all" answers are the two above it).
            bool currentDecided = false;
            // Where the worker left off: what the UI thread has to ask about
            // before the next stretch can run — with the entry it is about
            // and, for a failure, the operating system's words for it.
            FileOpStop stop = FileOpStop::Done;
            std::string stopSource;
            std::string stopReason;
            std::function<void(bool changed)> onDone;
        };
        std::unique_ptr<PendingPaste> pendingPaste;

        // Hands the queue to the file-operation worker (which stops at the
        // first entry needing a dialog) or finishes it. Called again by every
        // dialog that resumes the paste.
        void ContinuePendingPaste();
        void FinishPendingPaste();
        // Worker-side: counts a chosen entry that arrived (onTransferFinished).
        static void NoteArrived(PendingPaste& pp, const std::string& name, bool isDir);
        // FilerTransferResult::message for a finished paste of `requested` entries.
        static std::string DescribeTransfer(const FilerTransferResult& result,
                                            size_t requested);
        // The worker's walk through the queue: copies / moves entries until
        // one needs an answer, then records it in `pp->stop` and returns.
        // Runs off the UI thread and touches nothing but the queue, the
        // filesystem and the progress counters.
        void PasteWorkerLoop(PendingPaste* pp);
        // A copy of several entries: each counted before the first is
        // touched, their sums the window's totals (a copy of one counts it
        // anyway, CountTreeBytes). Kept in `pp`, so no entry is walked twice.
        static void CountPasteTotals(PendingPaste& pp, FileOperation* op);
        // An entry the paste leaves out: its share comes off those totals.
        static void DropFromPasteTotals(PendingPaste& pp, FileOperation* op, const std::string& src);
        // UI thread, once the worker handed the queue back: opens the dialog
        // the stop asks for, or finishes the paste.
        void AfterPasteStretch();
        // Copy / move one source into the pending paste's folder, honoring
        // `action` when the name is taken. False = failed, with the reason.
        // Worker-side: it reports its bytes into `credit`.
        bool PasteOneEntry(PendingPaste& pp, const std::string& src,
                           const std::string& folder,
                           PasteConflictAction action, bool mergedEntry,
                           FileOpItemCredit& credit, std::string& whyFailed);
        // The paste behind ConfirmTransfer / PasteFilesInto, once any
        // confirmation is answered: builds the queue and starts the worker.
        void StartPaste(std::string folder, std::vector<std::string> paths,
                        bool cut, std::function<void(bool changed)> onDone);
        // The "already exists" dialog: the existing and the pasted entry side
        // by side (icon, name, size, modified, which is newer), the name Keep
        // both would use, and the answers as buttons - Keep both / Replace /
        // Skip / Stop for a file, Merge / Replace / Skip / Stop for a folder -
        // with an "Apply to all N remaining conflicts" checkbox.
        void ShowPasteConflictDialog(const std::string& src);
        // The paste failure dialog: Try again / Skip / Stop, like a failed
        // delete's, with the reason, the source folder and the destination.
        void ShowPasteProblemDialog(const std::string& src,
                                    const std::string& reason);
        // The summary a paste or delete ends on when entries were skipped:
        // how many were done, the skipped ones with why, and a button that
        // runs the operation again for those.
        // `places`: the folder the items went into, the archive they came
        // from - breadcrumbs under the message.
        struct OperationPlace;
        void ShowOperationSummary(const std::string& title,
                                  const std::string& message,
                                  const std::vector<SkippedItem>& skipped,
                                  const std::vector<OperationPlace>& places,
                                  const std::string& retryLabel,
                                  std::function<void()> onRetry,
                                  std::shared_ptr<UltraCanvasCollapsiblePanel> options = nullptr,
                                  std::shared_ptr<void> optionsState = nullptr);

        // ===== THE OPERATION DIALOG =====
        // Every question a copy, move or delete asks is one of these: a
        // question line, the facts under it (from / into / reason, as
        // Markdown), an optional list of entries, a note, and a footer with
        // an optional "Apply to all …" checkbox at the left and the answers
        // as buttons at the right (the checkbox on a row of its own above
        // them: beside four buttons it pushed the last one out of a German
        // window). The answer is the button: Return takes
        // the one with the Default role, Escape the one with the Cancel
        // role, and each button has a mnemonic letter. Every button is as
        // wide as its label.
        // How an operation dialog shows its note: a quiet line under the
        // list (Plain), or a tinted box with a glyph at its left - the
        // accent's tint and the information glyph (Info), the danger
        // colour's and the warning glyph (Caution) - for a note that says
        // what can be undone and what cannot.
        enum class OperationNoteTone { Plain, Info, Caution };
        // A line of breadcrumbs in an operation question's head: the caption
        // ("From:", translated) and the path, its last folder or file bold.
        // An empty path reads "several folders".
        struct OperationPlace {
            std::string caption;
            std::string path;
        };
        // One cell of the strip of figures under the head: a quiet caption
        // over a bold value. `wrap`: a sentence - the system's reason for a
        // failure - wrapped over up to three lines, in the regular weight,
        // the strip growing to hold it.
        struct OperationFigure {
            std::string caption;
            std::string value;
            bool wrap = false;
        };
        struct OperationDialogButton {
            std::string label;
            DialogButtonRole role = DialogButtonRole::Normal;
            // Apart from the answers, at the left of the button bar: the
            // alternative to what was asked for ("Copy instead").
            bool aside = false;
        };
        struct OperationDialogSpec {
            std::string title;
            DialogType type = DialogType::Question;
            std::string question;                 // the message line
            std::string facts;                    // Markdown under it, may be empty
            std::string note;                     // Markdown under the list, may be empty
            OperationNoteTone noteTone = OperationNoteTone::Plain;
            // Elements under the question and the facts, above the list:
            // each carries its own height.
            std::vector<std::shared_ptr<UltraCanvasUIElement>> content;
            // `content` says what `question` and `facts` say: the dialog
            // keeps both as its message and details but does not show them.
            bool messageAsElements = false;
            // Entries listed under the facts (the display's own icons, size,
            // modified) with an optional caption above; `rowNotes`, when
            // given per row, replaces the size / modified columns with one
            // text column (the summary's reason).
            std::vector<FilerEntry> listed;
            std::vector<std::string> rowNotes;
            std::vector<std::string> rowLabels;   // a first column, per row ("Existing")
            bool listDetails = true;              // the Size and Modified columns
            std::string listCaption;
            int listVisibleRows = 10;
            std::string applyToAllLabel;          // empty = no checkbox
            bool applyToAllChecked = false;
            std::vector<OperationDialogButton> buttons;
            int width = 560;
            bool showIcon = false;
            // Re-derives `facts` while the dialog is open: called again each
            // time a background folder walk lands, so a size still being
            // counted fills in without holding the question back.
            std::function<std::string()> liveFacts;
            // The same for `content`: brings its elements up to date.
            std::function<void()> liveContent;
            // A foldable panel of further choices under the note (the
            // conflict question's replace conditions); the dialog grows and
            // shrinks with it. `optionsState` - what its controls report into
            // - lives as long as the dialog.
            std::shared_ptr<UltraCanvasCollapsiblePanel> options;
            std::shared_ptr<void> optionsState;
        };
        // Shows the dialog; `onAnswer(buttonIndex, applyToAll)` runs for the
        // button that was pressed, `onDismiss` when the dialog went without
        // one (Escape without a Cancel-role button, the close box). False =
        // modal dialogs are unavailable and nothing was shown.
        bool ShowOperationDialog(const OperationDialogSpec& spec,
                                 std::function<void(size_t button, bool applyToAll)> onAnswer,
                                 std::function<void()> onDismiss);
        // The open operation dialog whose facts follow the folder walks
        // (OperationDialogSpec::liveFacts), and the source of those facts.
        std::weak_ptr<UltraCanvasModalDialog> liveFactsDialog;
        std::function<std::string()> liveFactsSource;
        std::function<void()> liveContentSource;
        // Puts the current liveFacts into that dialog; asking again also
        // re-queues a walk a rescan dropped.
        void RefreshLiveDialogFacts();
        // A **Size:** value for a move / copy / delete question: a file's
        // own size, a folder's walked contents ("counting…" while the
        // background walk runs), or a set's tally. Call it again as walks
        // land (OperationDialogSpec::liveFacts) for the finished figure.
        std::string CountedSizeFact(const std::vector<FilerEntry>& entries);
        // The move / copy question's elements for the current
        // transferDialogStyle, put into `spec` (content, liveContent, buttons).
        void BuildTransferSummary(OperationDialogSpec& spec,
                                  const std::vector<FilerEntry>& entries,
                                  const std::string& from, const std::string& destDir);
        void BuildTransferCards(OperationDialogSpec& spec,
                                const std::vector<FilerEntry>& entries,
                                const std::string& from, const std::string& destDir);
        // The delete question's elements, put into `spec` (content,
        // liveContent): the entry's icon beside the question and the folder
        // the entries are in, as breadcrumbs; under them a strip of figures
        // in the progress window's look - type, size and date for a file;
        // size, files and folders for what goes with a folder (filled in as
        // the background walks land; `walkable` false: a folder on a remote
        // drive or in an archive, which cannot be walked, and `folderItems`
        // is what it holds).
        void BuildDeleteSummary(OperationDialogSpec& spec,
                                const std::vector<FilerEntry>& victims,
                                const std::string& from, bool walkable,
                                size_t folderItems);
        // The head every file question opens with, in the progress window's
        // look: the entry's icon - or, with none (`pictured` null), the glyph
        // of the dialog's type - beside the question in bold, and under the
        // question each place as breadcrumbs. Sets messageAsElements: the
        // dialog keeps `question` and `facts` as its message and details for
        // anything that asks what it says, without showing them twice.
        void BuildOperationHead(OperationDialogSpec& spec, const FilerEntry* pictured,
                                const std::vector<OperationPlace>& places);
        // The strip of figures under the head: a cell per figure, each as
        // wide as what it holds wants within limits. `live`, when given, is
        // asked again as background walks land, and the values follow it.
        void BuildOperationFigures(OperationDialogSpec& spec,
                                   const std::vector<OperationFigure>& initial,
                                   std::function<std::vector<OperationFigure>()> live = nullptr);
        // How tall `text` is wrapped by word at `width`, at `fontSize`:
        // measured with the display's render context when it has one (an
        // estimated line height cut a five-line German note's last line),
        // estimated without one, at most `maxLines` lines.
        float WrappedTextHeight(const std::string& text, float fontSize, float width,
                                int maxLines) const;
        // The tinted box an operation dialog's note goes into (Info,
        // Caution), `width` wide: its height follows the lines the note
        // wraps to.
        std::shared_ptr<UltraCanvasUIElement> BuildOperationNote(
                const std::string& note, OperationNoteTone tone, float fontSize, int width);
        // The entry list the operation dialogs share (the delete confirmation's
        // list, generalised): at most kOperationListRows rows, `visibleRows`
        // of them at a time, the rest behind a scrollbar. `width` is the room
        // the list has (0: not known): a reason column takes what the name
        // leaves of it, so a longer translation is not cut short.
        std::shared_ptr<UltraCanvasUIElement> BuildOperationEntryList(
                const std::string& id, const std::vector<FilerEntry>& listed,
                const std::vector<std::string>& rowNotes,
                const std::vector<std::string>& rowLabels, bool details,
                int visibleRows, int& outHeight, int width = 0);
        // At most this many rows in an operation dialog's list.
        static constexpr size_t kOperationListRows = 200;

        // ===== DELETE PROBLEMS =====
        // What the delete-problem dialog decides for the entry it is about:
        // delete it after all (a write-protected entry, or another try after
        // a failure), hand it to the administrator retry, or leave it alone.
        enum class DeleteProblemAction { Delete, Skip, Elevate };

        // Which problem the dialog is about: a write-protected entry (asked
        // before the attempt), a failed delete, or a failed delete that a
        // retry with administrator rights may resolve (Windows, when the
        // host wired UltraCanvasElevatedFileOperations).
        // A delete refused because a program holds the file - a running
        // program's own executable or library above all - is InUse: Windows
        // answers it with the same "access denied" as a permission problem,
        // but no administrator can delete it either, so that dialog offers
        // no such retry and names the program instead.
        enum class DeleteProblemKind { WriteProtected, Failed, NeedsPermission, InUse };

        // One delete in flight: the real-filesystem victims not yet processed
        // and the choices the problem dialogs collected so far.
        struct PendingDelete {
            std::vector<FilerEntry> victims;
            size_t next = 0;
            // No watch in the process holds a folder being deleted, or
            // anything in it, until the delete is through: on Windows a
            // second display showing a subfolder kept it open, and on FAT
            // and exFAT a deleted folder stays listed while anything does.
            std::unique_ptr<UltraCanvasFolderWatchHold> watchHold;
            // "Do this for all" answers, kept per dialog flavor.
            bool protectedForAll = false;          // write-protected entries…
            DeleteProblemAction protectedAction = DeleteProblemAction::Skip;
            bool skipFailedForAll = false;         // skip every failing entry
            bool retryFailedForAll = false;        // one silent retry each
            // The entry at `next`: its write-protected question, once
            // answered, and whether its silent retry has been spent.
            bool currentDecided = false;
            DeleteProblemAction currentAction = DeleteProblemAction::Skip;
            bool currentRetried = false;
            // Folders that really lost an entry, for onFolderModified.
            std::vector<std::string> modifiedFolders;
            // Entries the user chose to delete as administrator. They wait
            // here until the queue is through, then go to the elevated
            // helper in ONE run - one consent prompt for the whole delete,
            // as Explorer asks once. elevateForAll sends every later
            // permission failure straight here without asking.
            std::vector<FilerEntry> elevatedVictims;
            bool elevateForAll = false;
            bool elevationStarted = false;   // the helper run is under way / done
            // Where the worker left off (see PendingPaste::stop); the entry it
            // is about is the one at `next`, and `stopKind` says which of the
            // problem dialog's flavors it asks for.
            FileOpStop stop = FileOpStop::Done;
            DeleteProblemKind stopKind = DeleteProblemKind::Failed;
            std::string stopReason;
            // The entry the failure is about when it is not the victim
            // itself: the file inside a folder that refused to go. Empty
            // when the victim is a file, or failed on its own account.
            std::string stopPath;
            // Who holds it (InUse), as "Program (pid)", when the platform
            // can say.
            std::vector<std::string> stopHolders;
            // Runs when the queue is done, if the caller asked to be told.
            std::function<void(bool changed)> onDone;
            // Each entry goes to the trash instead of being removed.
            bool toTrash = false;
            // For the summary at the end: the entries that stayed, with why.
            std::vector<SkippedItem> skipped;
            size_t removed = 0;
            // What is gone, for onDeleteFinished: files and folders apart,
            // the first one's name, and how many the delete was asked for.
            size_t goneFiles = 0;
            size_t goneFolders = 0;
            std::string firstGone;
            size_t requested = 0;
        };
        std::unique_ptr<PendingDelete> pendingDelete;
        // Counts one chosen entry the delete removed (worker or UI thread,
        // never both at once).
        static void NoteDeleted(PendingDelete& pd, const FilerEntry& entry);
        // FilerDeleteResult::message.
        static std::string DescribeDelete(const FilerDeleteResult& result,
                                          size_t requested);

        // Hands the queue to the file-operation worker (which stops at the
        // first victim needing a dialog) or finishes it. Called again by every
        // dialog that resumes the delete.
        void ContinuePendingDelete();
        // Ends the delete: runs the elevated helper first when entries are
        // waiting for it (and returns to itself from that job), then clears
        // the selection, rescans and reports the modified folders.
        void FinishPendingDelete();
        // A problem dialog's Cancel: keeps what was already deleted, drops
        // the rest - the entries waiting for the administrator retry too.
        void CancelPendingDelete();
        // The worker's walk through the queue; see PasteWorkerLoop.
        void DeleteWorkerLoop(PendingDelete* pd);
        // UI thread, once the worker handed the queue back.
        void AfterDeleteStretch();
        void AdvancePendingDelete();   // to the next victim, forgetting the
                                       // per-entry decisions
        // The one elevated helper run for pendingDelete->elevatedVictims, on
        // a worker with a progress window, and what it found when it is back.
        void RunElevatedDeletes();
        void FinishElevatedDeletes(const ElevatedFileOperations::ElevatedDeleteResult& result);
        // The problem dialog, in three flavors: a write-protected (locked)
        // entry before the attempt ("Delete it anyway" / "Skip"), a failed
        // delete ("Try again" / "Skip" with the failure reason), or a failed
        // delete that needs administrator rights ("Delete as administrator" /
        // "Try again" / "Skip").
        void ShowDeleteProblemDialog(const FilerEntry& entry,
                                     DeleteProblemKind kind,
                                     const std::string& reason);
        // Refuses, with a dialog, a delete that would take the running
        // application's own installation apart: a victim inside the
        // folder the executable runs from, or a folder holding it.
        // Deleting files out from under a running program ends it in a
        // crash, and the files it has loaded cannot be deleted anyway.
        // True = refused, nothing was touched.
        bool RefuseDeletingOwnInstallation(const std::vector<FilerEntry>& victims);
        // The dialog fonts of this widget: its own style's sizes, so every
        // dialog it opens reads like the display under it.
        ModalDialogStyle DialogStyleForFonts(const ModalDialogStyle& base) const;

        // Executable script activated: Run / Open (view it) / Cancel.
        void ShowRunOrOpenDialog(const FilerEntry& e);

        // Arms the window's busy pointer around handing a file to another
        // program. Spawning returns long before that program is on screen and
        // nothing tells us when it gets there, so this is the one piece of
        // feedback a double-click leaves behind: after a second the pointer
        // says the launch is under way, and it gives up on its own.
        void ShowLaunchPointer();

        // ===== RENAME CONFLICTS =====
        // The actual rename plus the selection hand-over and refresh.
        void PerformRename(const std::string& oldPath,
                           const std::string& targetPath);
        // Renaming onto an existing name asks: Replace / Cancel.
        void ShowRenameReplaceDialog(const std::string& oldPath,
                                     const std::string& targetPath);

        // ===== EXTRACT CONFLICTS =====
        // One ExtractSelection in flight: the archives not yet extracted and
        // the choice the conflict dialog collected.
        struct PendingExtract {
            std::vector<FilerEntry> archives;
            size_t next = 0;
            PasteConflictAction action = PasteConflictAction::KeepBoth;
            bool applyToAll = false;
            bool changed = false;
            // "Extract into existing": what happens to a file that is there
            // already (ExtractExistingChoice), and the files it left as they
            // were, with why - listed once the queue is through.
            int existingChoice = 0;
            std::vector<SkippedItem> kept;
            // The Extract dialog's own folder (its name field, the folder
            // the icon was dropped on) for its one archive; empty: each
            // archive's stem beside it, as ExtractSelection unpacks.
            std::string targetFolder;
        };
        // Where an archive of the pending extract unpacks to.
        std::string ExtractDestinationFor(const FilerEntry& archive) const;
        // What Extract into existing does with one file that is there
        // already, by ExtractExistingChoice `choice`: 0 write over it, 1 leave
        // it (`whyKept` says why), 2 write the archive's file to `writeAs`.
        // Reads only the file at `destPath`; safe on the archive worker.
        static int DecideExistingFile(int choice, const std::string& destPath,
                                      uint64_t entrySize, int64_t entryModifiedTime,
                                      std::string& writeAs, std::string& whyKept);
        std::unique_ptr<PendingExtract> pendingExtract;
        // What the extract question's options panel says happens to a file
        // that exists already, by the order of its choices: replace always;
        // replace when the archive's file is newer, older, bigger, or the
        // files differ; skip identical files and keep both for the rest.
        enum ExtractExistingChoice {
            ExtractReplaceAlways = 0, ExtractReplaceIfNewer, ExtractReplaceIfOlder,
            ExtractReplaceIfLarger, ExtractReplaceIfDifferent, ExtractKeepBothUnlessIdentical
        };
        // The last answer of the session, and whether the panel was open.
        int lastExtractExistingChoice = ExtractReplaceAlways;
        bool extractOptionsOpen = false;

        // ===== ARCHIVE WORKER (compress / extract with a progress window) =====
        // Packing and unpacking are the widget's only file operations that can
        // run for minutes, so they run on a worker while a progress window
        // shows the ring, the percentage and the file being handled. The
        // worker touches only the atomics and the mutex-guarded name below;
        // everything else - the refresh, the queue, the error - happens on the
        // UI thread when the poll timer sees the job finish.
        struct ArchiveJob {
            std::thread worker;
            std::atomic<bool>     finished{false};
            std::atomic<bool>     succeeded{false};
            std::atomic<bool>     cancelRequested{false};
            std::atomic<uint64_t> doneBytes{0};
            std::atomic<uint64_t> totalBytes{0};
            std::atomic<bool>     paused{false};   // the reporter waits while set
            bool                  background = false;   // Run in background: no window
            // What its window shows, to open it again (BringOperationToFront).
            std::string           title;
            std::string           caption;
            std::string           routeFrom;
            std::string           routeTo;
            bool                  showFigures = true;
            bool                  pausable = true;
            std::mutex            fileMutex;
            std::string           currentFile;      // guarded by fileMutex
            std::string           destination;      // archive path / target folder
            bool                  packing = false;  // true = compress
            TimerId               timer = InvalidTimerId;
            std::shared_ptr<UltraCanvasProgressDialog> dialog;
            // Runs on the UI thread when the job ends: `ok` is false for a
            // failure AND for a cancel (cancelled tells the two apart).
            std::function<void(bool ok, bool cancelled)> onFinished;
        };
        std::unique_ptr<ArchiveJob> archiveJob;

        // Runs `work` on the archive worker behind a progress window titled
        // `title` with `caption` above the ring. `work` is handed a reporter it
        // must call as it goes; the reporter returns false once the user
        // cancels, which the VirtualFS progress callbacks use to stop.
        using ArchiveProgressReporter =
                std::function<bool(uint64_t done, uint64_t total,
                                   const std::string& file)>;
        // What the window of an archive job shows besides the ring: the route
        // ("photos.zip" -> "photos"), the strip of figures (bytes), Pause.
        struct ArchiveJobLook {
            std::string from;
            std::string to;
            bool figures = true;
            bool pausable = true;
        };
        void StartArchiveJob(const std::string& title,
                             const std::string& caption,
                             const std::string& destination,
                             bool packing,
                             std::function<bool(const ArchiveProgressReporter&)> work,
                             std::function<void(bool ok, bool cancelled)> onFinished,
                             const ArchiveJobLook& look);
        // ... with no route, the figures and Pause.
        void StartArchiveJob(const std::string& title,
                             const std::string& caption,
                             const std::string& destination,
                             bool packing,
                             std::function<bool(const ArchiveProgressReporter&)> work,
                             std::function<void(bool ok, bool cancelled)> onFinished);
        void PollArchiveJob();      // UI timer: ring, detail line, completion
        // The archive job's progress window, opened at its start and again
        // when it is brought back from the background.
        void OpenArchiveJobDialog(ArchiveJob* job);
        // Set by "Run in background" on an archive job: the jobs that follow
        // it in the same queue (the next archive of an extract) start in the
        // background too, until the queue is through.
        bool archiveJobsInBackground = false;
        // The host's report for an operation in the background.
        void ReportBackgroundProgress(bool active, const std::string& title,
                                      const std::string& from, const std::string& to,
                                      double fraction, const std::string& file,
                                      const ProgressFigures& figures, bool paused);
        void FinishArchiveJob();    // joins the worker and closes the window
        // Unpacks (archive -> destination folder) pairs one job at a time,
        // each behind its own progress window, then refreshes and reports
        // `notifyFolder` as modified. Cancelling one stops the whole run.
        void ExtractArchivesSequentially(
                std::vector<std::pair<std::string, std::string>> jobs,
                size_t index, std::string notifyFolder);

        // Processes archives until a taken destination folder name needs the
        // dialog (which resumes it) or the queue is done.
        void ContinuePendingExtract();

        // ===== EXTRACT AND RUN: PROGRAMS STARTED FROM A RUN FOLDER =====
        // One program started by ExtractAndRunEntry, and the folder it was
        // unpacked to. `process` is dropped once it has ended; the entry goes
        // once the folder is gone - which, on Windows, can be later: a folder
        // is not removed while anything holds a file in it.
        struct ArchiveRun {
            std::unique_ptr<WatchedProcess> process;
            std::string folder;
        };
        std::vector<ArchiveRun> archiveRuns;
        TimerId archiveRunTimer = InvalidTimerId;
        // Starts the unpacked program and adds it to archiveRuns; on failure
        // reports why and removes the folder.
        void StartExtractedProgram(const std::string& folder,
                                   const std::string& programPath);
        void PollArchiveRuns();     // UI timer: ended programs, removable folders
        void FinishPendingExtract();
        // Starts the extraction of the archive at `next` (KeepBoth renames the
        // destination, Replace merges into the existing folder, Skip does not
        // extract). Returns true when it is already done (a skip) and the
        // caller may go on to the next archive; false when the extraction is
        // running on the archive worker, which resumes the queue when it ends.
        bool ExtractCurrentAndAdvance(PasteConflictAction action);
        // The "folder already exists" dialog: Keep both / Extract into the
        // existing folder / Skip this archive.
        void ShowExtractConflictDialog(const FilerEntry& archive);

        // Selected entries, or the whole folder when nothing is selected —
        // what Compress / Print / Extras operate on.
        std::vector<FilerEntry> SelectionOrAll() const;

        // ===== COMPRESS / EXTRACT DIALOG (modal in-widget overlay) =====
        // Shown when a format is picked from the context menu's "Compress"
        // submenu, and (in extract mode) by the context menu's "Extract". It
        // previews the archive's file-type icon, lets the name be edited —
        // the archive's base name when compressing, the destination folder
        // name when extracting — and shows the destination folder as smaller
        // text. The icon can be dragged onto any folder in the view to
        // retarget that destination — which is why this is an in-widget
        // overlay rather than a separate modal window (a top-level modal
        // would block the folders behind it).
        struct CompressDialogState {
            bool        active = false;
            // Extract mode: the same panel unpacks the selected archives into
            // a folder named by the editor instead of packing the selection.
            bool        extractMode = false;
            std::string extension;      // archive extension, e.g. "zip", "tar.gz"
                                        // (in extract mode: the source archive's
                                        // suffix, driving the icon tag only)
            std::string formatLabel;    // human label, e.g. "TAR + gzip"; in
                                        // extract mode the archive name / count
            std::string nameBuffer;     // base name (no extension), kept in sync
                                        // with the editor below
            std::string destDir;        // folder the archive is written to
            std::vector<std::string> sourcePaths;  // captured at open time

            // Layout, recomputed each frame (widget-local coordinates).
            Rect2Di panel;
            Rect2Di iconRect;
            Rect2Di nameRect;      // whole name row (editor + extension label)
            Rect2Di nameEditRect;  // the editor alone; measured while drawing
            Rect2Di okRect;
            Rect2Di cancelRect;

            // Icon drag-to-folder interaction.
            bool     draggingIcon = false;
            Point2Di dragPos;               // cursor while dragging (widget-local)
            int      dropFolderIndex = -1;  // folder entry highlighted under the icon

        };
        CompressDialogState compressDlg;

        // The name field is a real UltraCanvasTextInput child, exactly like the
        // inline rename editor: a hand-rolled key handler could only append and
        // backspace at the end, and it went deaf the moment anything else in
        // the window took the keyboard focus.
        std::shared_ptr<UltraCanvasTextInput> compressNameInput;
        // Compress / Cancel are UltraCanvasButton children too, so they carry
        // their own hover, press and disabled painting instead of a private
        // hover flag and a bespoke painter.
        std::shared_ptr<UltraCanvasButton> compressOkButton;
        std::shared_ptr<UltraCanvasButton> compressCancelButton;
        std::shared_ptr<UltraCanvasButton> MakeCompressButton(
                const std::string& identifier, const std::string& label,
                bool primary, std::function<void()> action);
        void DestroyCompressButtons();
        // While the dialog is up it also claims the window's KeyDown stream, so
        // a keystroke reaches the editor even when the focus sits elsewhere.
        bool compressKeyFilterInstalled = false;
        std::string CompressKeyFilterId() const;
        void InstallCompressKeyFilter();
        void RemoveCompressKeyFilter();
        bool HandleCompressFilteredKey(const UCEvent& event);

        void OpenCompressDialog(const std::string& extension,
                                const std::string& formatLabel);
        // Shared dialog chrome (name editor, OK/Cancel buttons, key filter);
        // the state fields must be filled before this is called.
        void OpenArchiveDialogChrome(const std::string& defaultName,
                                     const std::string& okLabel);
        void LayoutCompressDialog(const Rect2Di& bounds);
        void PositionCompressNameInput();
        void DestroyCompressNameInput();
        bool HandleCompressDialogEvent(const UCEvent& event);
        void CommitCompressDialog();
        void CloseCompressDialog();
        // Folder entry index under a widget-local point (ignoring the panel), or
        // -1 when the point is over the panel or not over a folder.
        int  FolderIndexAtLocal(const Point2Di& localPoint) const;
        // Short uppercase tag drawn on the archive icon for a given extension.
        static std::string ArchiveIconTag(const std::string& extension);

        // ===== DELETE CONFIRMATION =====
        // Actually removes the given entries from disk (no confirmation).
        // `onDone` is told, when the queue is through, whether anything went.
        // `mode` MoveToTrash sends each real-filesystem entry to the trash;
        // entries inside an archive are always removed from it.
        void PerformDeletion(const std::vector<FilerEntry>& victims,
                             std::function<void(bool changed)> onDone = nullptr,
                             FilerDeleteMode mode = FilerDeleteMode::Permanently);
        // Shows the built-in modal confirmation dialog (used when no
        // confirmDelete veto is installed): "Move to Trash" / "Delete
        // permanently" as two radio buttons opened on `preferred`, the
        // warning line following the choice. Deletes on confirm; `onDone`
        // hears false on cancel. Under the choice a scrolling list (icon,
        // name, size, modified; at most 40 rows) shows what is about to go:
        // the selected items when there are several, the folder's contents
        // when one folder is deleted.
        void ShowDeleteConfirmation(const std::vector<FilerEntry>& victims,
                                    FilerDeleteMode preferred = FilerDeleteMode::MoveToTrash,
                                    std::function<void(bool changed)> onDone = nullptr);
        // DeletePaths' entries: what the filesystem says about each path.
        std::vector<FilerEntry> EntriesForPaths(const std::vector<std::string>& paths) const;
    };

    // ===== FACTORY =====
    inline std::shared_ptr<UltraCanvasFilerWidget> CreateFilerWidget(
            const std::string& identifier, float x, float y, float w, float h) {
        return std::make_shared<UltraCanvasFilerWidget>(identifier, x, y, w, h);
    }

    inline std::shared_ptr<UltraCanvasFilerWidget> CreateFilerWidget(
            const std::string& identifier, const std::string& folderPath,
            float x, float y, float w, float h) {
        auto filer = std::make_shared<UltraCanvasFilerWidget>(identifier, x, y, w, h);
        filer->SetPath(folderPath);
        return filer;
    }

} // namespace UltraCanvas

// core/UltraCanvasFilerWidget.cpp
// Filer folder widget: displays one folder's content with selectable view types
// (details, list, thumbnails, size bars, treemap), sorting, an inline rename
// editor, a hover icon menu, the full file context menu and a selection info
// bar (type / size / dates / attributes, image dimensions, media duration and
// codec via lightweight header probes, recursive folder stats). Image
// thumbnails decode asynchronously (see ASYNC THUMBNAILS) so the folder page
// never waits for image files.
// Entries are draggable (see DRAGGING ENTRIES): the drag is drawn here and a
// drop on a folder of the view moves the files into it (Ctrl copies). Crossing
// the widget's border does not end it — the badge keeps following the cursor
// over the rest of the window (through the window's drag overlay) and a release
// over another element hands it the files as a Drop event; only leaving the
// window turns the same set into a native OS drag onto other applications.
// Dragging never changes the selection. External drops are copied into the
// shown folder, and Copy / Cut / Paste go through the system clipboard so
// files can be exchanged with other programs (external file managers,
// editors, ...). Pasting a clipboard that
// holds raw data instead of files (an image or text copied elsewhere) writes
// that content as a new file into the shown folder.
// The column views (details, list, size bars) carry UltraCanvasSplitPane-style
// splitters between their columns (see COLUMN SPLITTERS), and names too long
// for the space they are drawn in show the full name in a hover tooltip.
// Tile captions (thumbnail grids, treemap) wrap long names over several lines
// instead of cutting them off after one, keeping words whole — a PascalCase
// name counting as the words it is made of — and the breaks balanced so the
// lines come out near equal (see WRAPPED CAPTIONS).
// Besides clicking, entries are selected with a rubber band: dragging from
// empty space draws a selection rectangle and everything it touches becomes
// the selection (Ctrl adds the rectangle to the selection held before).
// The inline rename editor is a real UltraCanvasTextInput overlaid on the
// item's name, and video files show their poster frame in the thumbnail
// views (decoded on the same worker threads as the image thumbnails).
// A file list shown with ShowFileList can keep the order it was handed over in
// (SetFileListOrderPreserved) instead of being sorted. Every content change
// the user makes is reported through onFolderModified with the folder it
// landed in, next to the plain rescan notification onFolderRefreshed.
// Content previews are produced per file kind (see SELECTIVE PREVIEWS): image
// pipeline for bitmaps and vectors, poster frame for videos, first page for
// PDFs and for word-processing documents (.odt, .docx, .doc), a shaded
// software render for 3D models and a miniature page of the file's own text
// for text, the other documents and spreadsheets. Each kind can be
// switched off individually (Display > Thumbnails), which drops its entries
// back to the plain type glyph and stops the widget from reading those files;
// a single format can be switched off inside a kind, and Display > Detail view
// carries the same switches for the detail pane a host opens beside the
// display.
// The names the display draws keep their file extension or drop it
// (Display > File extensions), and a thumbnail tile can carry the extension
// as a bar or a small tag over the foot of its icon box instead — the name
// itself is never touched, so renaming and every file operation still work on
// the real one. A name that is not UTF-8 — written in a legacy code page by an
// old tool or an unconverting unzip — is drawn decoded rather than as U+FFFD.
// Version: 1.73.0 - every file question in the delete question's look (BuildOperationHead,
//                  BuildOperationFigures): the paste and delete problems, the name-taken
//                  questions, extract, Run or open, the own-folder refusal, the summary; the
//                  "apply to all" checkbox on a row of its own (it pushed a German button out);
//                  plain notes, list labels and row notes sized to their text; the copy / move
//                  list read from disk (icons, dates); the compress location as breadcrumbs
// Version: 1.72.0 - Run or open is translated: its question, note and buttons went past Tr
// Version: 1.71.0 - the destructor forgets a window going down with it (UltraCanvasWindowBase::
//                  IsAlive) and the host's onError: ending an operation still running at exit
//                  hid the busy pointer through the half-destroyed window and crashed
// Version: 1.70.0 - StatEntryForPath reads with GetFileAttributesExW on Windows (a Thai / CJK /
//                  emoji name had no date); ReadForDisplay fills path-only rows of the delete
//                  question; an operation list's Modified column measured to its dates
// Version: 1.69.0 - the delete question in the progress window's look: the entry's icon beside the
//                  question and the folder as breadcrumbs, a strip of figures (type / size /
//                  date, or size / files / folders as the walks land), the note in a tinted box
// Version: 1.68.0 - a file iCloud has not put on the device lists under its own name (iOS) and is
//                  downloaded before it opens (FolderAccess::Download)
// Version: 1.67.0 - onFolderActivated: a folder opened in the display (double-click / Enter) asks
//                  the host first, which may take the step over (ActivateEntry)
// Version: 1.66.0 - New Folder on a remote drive goes into rename once the server has made it
//                  and it is listed; a pasted, moved or renamed entry takes its thumbnails along
//                  (ThumbnailDiskCache::CarryOver) instead of having them decoded again;
//                  RevealWhenListed / IsEntryOnScreen, for a host following files as they land;
//                  a Refresh while a name is being typed waits for the rename to end
// Version: 1.65.0 - New > and Open with > carry an icon on every entry: Folder and each
//                   document kind (NewDocumentIconPath), an application without an icon of
//                   its own a plain window, Other application an app grid
// Version: 1.64.2 - the Extras submenu's entries carry icons (share, attributes, copy-path,
//                   access of media/icons/menu/), like every other entry of the menu
// Version: 1.64.1 - sizes and dates as the person's formats write them (UltraLocalisation::FormatFileSize,
//                   FormatDateTime): "1,5 MB", "28.11.2026 14:05"
// Version: 1.64.0 - a vector document's thumbnail is the preview it carries (Xara, CorelDRAW, ...)
//                  where it has one; the Vector plugin's rendering only where it has none
// Version: 1.63.0 - onClipboardSet after Copy / Cut put entries on the clipboard
// Version: 1.62.0 - a copy of several entries counts them before the first is touched: the
//                  progress window's items and size read "done / total" (they had no total), and
//                  an entry the paste skips comes off them
// Version: 1.61.1 - the Details headings and the type names go through Tr
// Version: 1.61.0 - openMenuProvider: the host's entries after "Open with"
// Version: 1.60.0 - a favorite can stand out by a solid fill, a border or a shade in a colour of the
//                  host's (SetFavoriteHighlight), and the heart can be switched off
// Version: 1.59.1 - a rescan of the folder shown keeps the previews of unchanged files: deleting one
//                  file no longer redraws the whole folder with type glyphs before the thumbnails
// Version: 1.59.0 - letting a selection rectangle go fires onSelectionChanged once more (IsDragInProgress)
// Version: 1.57.0 - Run in background: the progress window's button, onBackgroundProgress on every
//                  tick, BringOperationToFront; queued archive jobs stay in the background
// Version: 1.56.0 - the progress window's figures, route and Pause: copies, moves and deletes count the
//                  files and bytes done (totals only from the counting the work does anyway), archive
//                  jobs report bytes; the window's titles are translated ("Copying" was English)
// Version: 1.55.0 - Extract into existing: a foldable Options panel says what happens to a file that is
//                  there already (replace always / when newer, older, bigger, different / keep both
//                  unless identical); the files left as they were are listed when the extract is through
// Version: 1.54.1 - the summary's reason column takes the width the name leaves (a German reason was cut
//                  off at 260 px), and the summary is 700 wide like the conflict question
// Version: 1.54.0 - Replace when the pasted file is older; Keep both that skips identical files
// Version: 1.53.0 - the operation lists' "Reason" column header goes through Tr
// Version: 1.52.0 - FilerNewDocumentType::fileName: a new document is named as a
//                  whole per kind (TrC("file name", "New spreadsheet")), its
//                  fallback TrF("New {0}", label); the default kinds' labels and
//                  names are translated
// Version: 1.51.0 - PreviewTypeText: a preview kind's translated name, shared by
//                  the Display submenus and an application's settings; the
//                  extract-conflict dialog is translated whole (captions,
//                  note, apply-to-all and its four buttons), and so is the
//                  progress window of a pack, an unpack or an administrator
//                  delete (titles and captions)
// Version: 1.50.4 - the context menu is translated whole (every entry, the Display
//                  submenu's sort fields, view types, file kinds, dataset fields,
//                  badges, icon styles and switches - the public *Label functions
//                  stay English names); the default names "New folder", "Pasted
//                  image" and "Pasted text" are in the reader's language; every
//                  error the widget reports is a translated sentence (paths as
//                  {0}), RefuseWriteHere taking the whole refusal per command
// Version: 1.50.3 - the Compress / Extract dialog is translated whole: its title,
//                  buttons, "Location: {0}" line and archive count (TrN); the
//                  default names ("archive", "Extracted") are in the reader's
//                  language, in the dialog and in the direct Compress alike
// Version: 1.50.2 - the hidden-files notice's and the empty filter's buttons are the theme's Primary
//                  part, not a fixed blue (StyleThemedButton, shared with the Compress / Extract dialog)
// Version: 1.50.1 - a password-protected .ods keeps its type glyph rather than a page of its ciphertext
// Version: 1.50.0 - an OpenDocument presentation (.odp, .otp, .fodp) is a document named
//                  "OpenDocument" and previews its slides' text; .ppsm, .potm and the legacy
//                  .ppt are named "PowerPoint"
// Version: 1.49.2 - the Compress / Extract dialog follows the theme: its buttons are the theme's
//                  Primary and Standard parts (Cancel was a fixed light-grey face under the theme's
//                  ink - blank under a dark theme), and its panel edge, field border and drag
//                  placeholder are veils of the ink rather than of black
// Version: 1.49.1 - the move / copy / delete dialogs' entry list follows the theme: its rows and
//                  header were the light look's white and grey under a dark theme (a style
//                  set by hand had stopped the list following)
// Version: 1.49.0 - a word-processing document (.odt, .docx, .doc) shows its first page as laid
//                  out - fonts, pictures, colours, header - drawn on the thumbnail workers by the
//                  "word-processing" preview provider, not a page of its text lines; the text page
//                  stays as the fallback for a page that cannot be drawn
// Version: 1.48.0 - dark-theme greys: the scroll bars (FilerStyle::scrollbar*), the hidden-items
//                  notice's gear (FilerStyle::tool*) and the operation dialogs' list caption and
//                  note (LabelVariant::Muted) follow the theme - fixed light-look greys before,
//                  near unreadable on a dark well or dialog
// Version: 1.47.0 - a text file's tile: the white page's text is dark ink in either look (it took the
//                  theme's ink, near-white on the white page under a dark theme)
// Version: 1.46.0 - a film's media info (the Length line, the info bar) comes from
//                  ReadVideoFileInfo, as the viewer's Details do, and names its
//                  picture size: "1:23 · 1920 × 1080 · H.264"; the Filer's own
//                  MP4 / AVI / Matroska parsers are gone
// Version: 1.45.0 - a copy keeps the original's dates: CopyFileTimes after each
//                  file (both the copy_file and the chunked path) and after
//                  each folder's contents - paste, drop, Duplicate, a move
//                  between drives
// Version: 1.44.0 - Refresh in the context menu (onRefreshRequested): the
//                  folder on display, or the one folder right-clicked, read
//                  again
// Version: 1.43.7 - the last English messages are whole translated sentences:
//                  the status line a copy or a move ends on (one sentence per
//                  verb and kind, counts through TrN, names as {0}) and the
//                  refusal to delete the running program's own folder
// Version: 1.43.6 - the summaries a delete, a copy or a move ends on are
//                  translated: the messages (counts through TrN, the trash by
//                  the platform's name), the skip reasons, the administrator
//                  delete's outcome, the list caption and the buttons
// Version: 1.43.5 - the move / copy dialogs are translated whole: the drop
//                  confirmation, the paste problem and name-conflict dialogs
//                  and the rename-replace dialog, per verb and kind, counts
//                  through TrN, the newer / older notes as TrC("age", ...)
// Version: 1.44.0 - onFolderChangedOnDisk after every re-listing the folder watch
//                  asked for
// Version: 1.43.4 - Refresh() moves up to the nearest existing folder when the
//                  shown folder is gone and its volume is not
// Version: 1.43.3 - a delete that Windows answers "access denied" is told
//                  apart (UltraCanvasFileRemoval): read-only folders inside
//                  the tree are lifted like files, delete-pending entries
//                  count as gone, and a file in use - a picture this program
//                  drew a thumbnail of, memory-mapped by libvips - is let go
//                  of and tried again, or reported as in use; only a refusal
//                  of the access list offers "Delete as administrator"
// Version: 1.43.2 - the delete confirmation is translated whole: question,
//                  facts, the folder's list caption, notes and buttons, per
//                  platform's trash name; the size facts (DescribeEntries,
//                  CountedSizeFact) count files and folders through TrN
// Version: 1.43.1 - the delete-problem dialog is translated whole: titles,
//                  questions, facts, notes, scope and buttons, per kind and
//                  trash name, no longer an English "file" / "folder" /
//                  "Trash" passed into a translated sentence
// Version: 1.43.0 - RenderFileThumbnail; the workers' decode switch is
//                  DecodeContentThumbnail, shared with it; RenderTextPagePixmap
// Version: 1.42.0 - Compress packs a TAR with the host's FilerTarSettings
//                  (CompressOptionsFor), ZIP and 7-Zip storing what a link
//                  points to; each Compress menu entry's tooltip is the
//                  command line it packs with (DescribeCompressParameters)
// Version: 1.41.0 - a remote folder being fetched or updated shows a thin blue
//                  bar sliding along the foot of the file area, not a
//                  "Loading folder" notice over it; its status line goes to
//                  the host (onListingPendingChanged)
// Version: 1.40.1 - a PowerPoint deck (.pptx, .pptm, .ppsx, .potx) previews its
//                  slides' text; a document that cannot be read (a protected
//                  .docx or .pptx) keeps its type glyph instead of an empty page
// Version: 1.39.0 - RequestBackgroundStop / BackgroundStopped; every worker thread is
//                  counted (StartWorkerThread) so a host can tell when they are gone
// Version: 1.38.5 - a file or folder on a remote drive (isRemotePath) is never
//                  handed to the background readers - thumbnails, text and folder
//                  previews, media probes, folder stats, prefetch - so a closing
//                  tab on an FTP folder no longer waits out a video grab
// Version: 1.38.4 - layered images (LayeredImage: *.ucd, *.ucraster) are filed as images; a
//                  bitmap the image pipeline does not decode thumbnails from the preview
//                  it carries (a *.ucd's)
// Version: 1.38.3 - host icons that are on screen are never evicted from the
//                  icon cache, and a program or library keys by type: a
//                  maximised window of DLLs no longer flickers forever
// Version: 1.38.2 - the details header's sort direction is a drawn triangle, not
//                  "▲" / "▼", which the bundled UI font lacks
// Version: 1.38.1 - a picture saved over gets a new thumbnail: the workers ask
//                  the image cache with UCImage::GetFresh, and the disk cache
//                  keeps a thumbnail only against the file as it was before
//                  the decode (ThumbnailDiskCache::Store's madeFrom)
// Version: 1.38.0 - an .xls file previews as a cell grid like .xlsx and .ods: the
//                  first rows of its first sheet, read by the .xls reader
//                  (UltraCanvasSpreadsheetXls.h) - or, for the HTML, XML, ZIP or
//                  text that travels under the name, by the matching reader
// Version: 1.37.0 - an .html file's preview is the page as a browser lays it out
//                  (HTML::ExtractPlainText, PlainTextLayout::Lines): a line per
//                  paragraph, hidden text left out; TextPreviewLines (public)
// Version: 1.36.1 - the text preview decodes entities through the HTMLReader module
//                  (HTML::DecodeEntities): every named and numeric reference, where
//                  a numeric one was a blank before
// Version: 1.36.0 - an icon on every entry of the context menu and its Display submenu
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#ifdef ULTRACANVAS_HAS_VIRTUALFS
#include "VirtualFS/VirtualFS.h"
#include "UltraCanvasVirtualFSBridge.h"
#endif

#include "UltraCanvasFilerWidget.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasDrawnMarks.h"
#include "HTMLReader/HTMLDocument.h"   // HTML::DecodeEntities (the text preview)
#include "UltraCanvasApplication.h"
#include "UltraCanvasFolderAccess.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasEmbeddedPreview.h"
#include "UltraCanvasFontFile.h"
#include "UltraCanvasNativeFileIcons.h"
#include "UltraCanvasHostFileIcons.h"
#include "UltraCanvasDesktopEntry.h"
#include "UltraCanvasMacBundle.h"
#include "UltraCanvasShellLink.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasSupportedFormats.h"
#include "UltraCanvasSpreadsheetXls.h"   // the .xls preview
#include "UltraCanvasCSVImport.h"         // CSVDecodeToUtf8 - an .xls that is UTF-16 text
#include "UltraCanvasUtils.h"
#include "UltraCanvasConfig.h"     // GetResourcesDir - the context menu's icons
#include "UltraCanvasTrash.h"
#include "UltraCanvasFileTimes.h"   // CopyFileTimes: a copy keeps the original's dates
#include "UltraCanvasVideoFileInfo.h"   // ReadVideoFileInfo: a film's length, size and codec
#include "UltraCanvasSyntaxTokenizer.h"   // which extensions are source text
#include "../libspecific/Cairo/QoiPixmapCodec.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasRadio.h"
#include "UltraCanvasCollapsiblePanel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListDelegate.h"
#include "UltraCanvasProgressDialog.h"
#include "UltraCanvasFolderWatcher.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasFilePreviews.h"   // thumbnails and preview text from the formats' providers
#include "UltraCanvasRichDocument.h"   // a provider's preview document
#include "UltraCanvasZipPackage.h"
#include "UltraCanvasOdfEncryption.h"   // a protected .ods has no preview page
#include "Models/STL/UltraCanvasSTLLoader.h"
#include "UltraCanvasModelPreview.h"
#include "UltraCanvasVectorPreview.h"
#include "UltraCanvasVectorRaster.h"
#include "UltraCanvasModelRaster.h"
#include <algorithm>
#include <optional>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <chrono>
#include <mutex>
#include <set>
#include <sys/stat.h>
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"
#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>   // GetFileAttributesExW: the attribute bits ::stat cannot see
// The MSVC UCRT <sys/stat.h> exposes _S_IREAD/_S_IWRITE/_S_IEXEC but not the POSIX permission-bit
// names (S_IRUSR/S_IWUSR/S_IXUSR) UltraCanvas uses; map the ones referenced here.
#ifndef S_IRUSR
#define S_IRUSR _S_IREAD
#endif
#ifndef S_IWUSR
#define S_IWUSR _S_IWRITE
#endif
#ifndef S_IXUSR
#define S_IXUSR _S_IEXEC
#endif
#endif

namespace fs = std::filesystem;

namespace UltraCanvas {

    std::vector<std::string> UltraCanvasFilerWidget::clipboardPaths;
    bool UltraCanvasFilerWidget::clipboardCut = false;

    namespace {
        // A button of the display (a dialog's answer, the notice and filter
        // strips' action) in the theme's colours for its part - the accent
        // for the main action, the raised surface with the control border
        // for the others - over the display's own shape and type, so it reads
        // in a dark look too. Fixed light colours had made a Cancel button a
        // blank grey block under the dark theme's near-white ink. A display
        // that follows the theme keeps its buttons following it: a theme
        // change while they are on show re-styles them, keeping their size.
        void StyleThemedButton(UltraCanvasButton& button, ButtonVariant variant,
                               float cornerRadius, const std::string& fontFamily,
                               float fontSize, bool followTheme) {
            ButtonStyle shape = button.GetStyle();
            shape.borderWidth = variant == ButtonVariant::Standard ? 1.0f : 0.0f;
            shape.cornerRadius = cornerRadius;
            shape.fontWeight = FontWeight::Bold;
            button.SetStyle(ButtonStyle::FromTheme(UltraCanvasTheme::Current(), shape, variant));
            button.SetThemeVariant(variant);
            button.SetFont(fontFamily, fontSize, FontWeight::Bold);
            if (followTheme) button.SetFollowTheme(true);
        }

        constexpr int kWheelStep = 64;                 // px per wheel notch
        constexpr uint64_t kDirSizeEntryCap = 50000;   // recursive-size safety cap
        constexpr int kDragStartSlop = 5;              // px before a press becomes a drag-out
        // Delay before a click on the selected entry's name opens the rename
        // editor (Windows style). Must exceed the platform double-click
        // interval so the first click of a double-click never renames.
        constexpr unsigned int kRenameClickDelayMs = 500;
        // How often the UI reads the archive worker's counters. Fast enough
        // that the ring moves smoothly, slow enough to cost nothing.
        constexpr unsigned int kArchivePollIntervalMs = 100;
        // How often the programs started by Extract and Run are asked whether
        // they have ended. Their folders only have to go eventually; a
        // program's end is not something anyone waits for on screen.
        constexpr unsigned int kArchiveRunPollIntervalMs = 2000;
        // How long a copy / move / delete has to run before it gets a progress
        // window. Everything shorter is over before a window would have
        // finished appearing, and a file manager that flashes a dialog for
        // every copied text file is worse than one that shows none.
        // How often the UI reads the copy / move / delete worker's counters -
        // and checks whether the window above has become due.
        constexpr unsigned int kFileOpPollIntervalMs = 100;
        // What one entry of a copy / move / delete queue is worth on the ring.
        // The bytes copied (or entries removed) inside it move the ring within
        // its slice, so one huge file fills the ring smoothly and a thousand
        // small ones fill it a step at a time.
        constexpr uint64_t kFileOpItemUnits = 1000000;
        // Files up to this size are copied by std::filesystem::copy_file in
        // one call (the platform can hand the copy to the filesystem itself);
        // bigger ones are copied in chunks of kFileOpChunkBytes, so the ring
        // moves inside the file and Cancel is answered before it ends.
        constexpr uint64_t kFileOpChunkThreshold = 8ull * 1024 * 1024;
        constexpr size_t   kFileOpChunkBytes = 1024 * 1024;
        // How often the UI applies a change the NATIVE watcher reported. The
        // OS tells us immediately; this is only the hand-over to the UI thread,
        // so it is short - and it costs one atomic read per tick.
        constexpr unsigned int kNativeWatchApplyIntervalMs = 200;

        // Runs one unit of background work so that an exception it throws is
        // logged and the worker goes on to its next job. Nothing catches an
        // exception that leaves a std::thread: the process ends, and on
        // Windows all the user sees is the crash-reporter dialog with an
        // unwinder address in ntdll (0xC00000FF / 0x20474343) - the throw and
        // its text are lost. Every job a filer worker runs opens a file the
        // user pointed at, and one file that makes a decoder throw must cost
        // that file its thumbnail, not the user their file manager. `job`
        // names the work and `path` the file it was on: the two facts the
        // log line needs.
        template <typename Fn>
        void RunGuarded(const char* job, const std::string& path, Fn&& fn) {
            try {
                fn();
            } catch (const std::exception& e) {
                debugOutput << "UltraCanvasFilerWidget: " << job << " failed for \""
                            << path << "\": " << e.what() << std::endl;
            } catch (...) {
                debugOutput << "UltraCanvasFilerWidget: " << job << " failed for \""
                            << path << "\": exception of a non-std::exception type"
                            << std::endl;
            }
        }

        // ===== RESIZABLE COLUMNS =====
        // Narrowest a column can be dragged; the Name column keeps more so it
        // never collapses to the icon.
        constexpr int kMinColumnWidth = 44;
        constexpr int kMinNameColumnWidth = 120;
        // A pushed Details column stops here: wide enough for any path, and
        // the sideways scroll stays something a scrollbar can still handle.
        constexpr int kMaxDetailsColumnWidth = 4000;
        constexpr int kMinListColumnWidth = 80;
        constexpr int kMinBarWidth = 60;             // BarSize: shortest bar area
        constexpr int kScrollbarGutter = 10;         // reserved on the right edge
        constexpr int kListColumnGap = 12;           // List: gap between columns

        int clampi(int v, int lo, int hi) {
            return v < lo ? lo : (v > hi ? hi : v);
        }

        // Cached per-extension answer to "can the UCImage pipeline decode
        // this?". The Image/Vector file categories are broader than what the
        // image pipeline loads (e.g. xar/cdr render through graphics plugins),
        // and feeding such files to the loader just produces libvips warnings
        // and a failed decode.
        bool ImagePipelineLoadsExtension(const std::string& ext) {
            static std::map<std::string, bool> cache;
            static std::mutex cacheMutex;
            std::lock_guard<std::mutex> lk(cacheMutex);
            auto it = cache.find(ext);
            if (it == cache.end()) {
                it = cache.emplace(
                        ext, UltraCanvasSupportedFormats::CanImagePipelineLoad(ext)).first;
            }
            return it->second;
        }

        std::string LowerExtension(const std::string& name);   // defined below

        int CompareNoCase(const std::string& a, const std::string& b) {
            size_t n = std::min(a.size(), b.size());
            for (size_t i = 0; i < n; ++i) {
                int ca = std::tolower(static_cast<unsigned char>(a[i]));
                int cb = std::tolower(static_cast<unsigned char>(b[i]));
                if (ca != cb) return ca < cb ? -1 : 1;
            }
            if (a.size() == b.size()) return 0;
            return a.size() < b.size() ? -1 : 1;
        }

        // ===== FILE TYPE COLOUR FAMILIES =====
        // A family is a hue (what kind of file this is) plus a ladder of
        // shades (how efficient the format is, brightest first). The rungs
        // below are not free-hand colours: each one is a fixed contrast step
        // against the white glyph sheet, so rung 1 of the blues and rung 1 of
        // the greens are equally deep, and every rung of a family clears
        // 3.2:1 against the family's single ink. Two formats share a rung
        // when they share a compressor - zip, jar and gz are all deflate.
        //
        // Lossless formats are their own family beside their lossy sibling
        // (indigo beside azure, pure yellow beside orange) rather than a
        // dulled version of it: media stays saturated, which is what makes a
        // picture folder look like a picture folder.
        enum class ColorFamily : uint8_t {
            NoneFamily,     // no ladder: the category's own colour is used
            ImageLossy,
            ImageLossless,
            Video,
            AudioLossy,
            AudioLossless,
            VectorArt,
            Model3D,
            Document,
            Spreadsheet,
            TextCode,
            Application,
            Library,
            Archive,
            Font
        };

        const Color kImageLossyShades[] = {
            Color( 45, 134, 234, 255),
            Color( 22, 114, 219, 255),
            Color( 18,  96, 186, 255),
            Color( 15,  79, 152, 255),
            Color( 12,  63, 122, 255)};
        const Color kImageLosslessShades[] = {
            Color(111, 121, 204, 255),
            Color( 87,  97, 196, 255),
            Color( 65,  77, 184, 255),
            Color( 54,  63, 152, 255),
            Color( 43,  51, 122, 255)};
        const Color kVideoShades[] = {
            Color( 28, 160,  75, 255),
            Color( 26, 149,  69, 255),
            Color( 24, 136,  63, 255),
            Color( 21, 121,  56, 255),
            Color( 18,  99,  46, 255),
            Color( 15,  83,  38, 255)};
        const Color kAudioLossyShades[] = {
            Color(255, 170,  84, 255),
            Color(255, 152,  48, 255),
            Color(255, 132,   8, 255),
            Color(243, 121,   0, 255),
            Color(226, 113,   0, 255)};
        const Color kAudioLosslessShades[] = {
            Color(255, 220,  77, 255),
            Color(253, 202,   0, 255),
            Color(237, 189,   0, 255),
            Color(222, 178,   0, 255)};
        const Color kVectorArtShades[] = {
            Color( 14, 147, 174, 255),
            Color( 13, 136, 160, 255),
            Color( 12, 121, 142, 255),
            Color( 10, 103, 122, 255),
            Color(  8,  86, 102, 255)};
        const Color kModel3DShades[] = {
            Color( 38, 153, 138, 255),
            Color( 36, 145, 130, 255),
            Color( 33, 133, 119, 255),
            Color( 30, 119, 107, 255),
            Color( 26, 102,  92, 255),
            Color( 22,  88,  79, 255)};
        const Color kDocumentShades[] = {
            Color(168, 118, 212, 255),
            Color(159, 105, 207, 255),
            Color(151,  91, 203, 255),
            Color(139,  73, 198, 255),
            Color(126,  58, 185, 255),
            Color(109,  51, 160, 255),
            Color( 92,  43, 135, 255)};
        const Color kSpreadsheetShades[] = {
            Color(137,  53, 137, 255),
            Color(167,  65, 167, 255),
            Color(189,  87, 189, 255)};
        const Color kTextCodeShades[] = {
            Color(129, 139, 152, 255),
            Color(148, 157, 168, 255),
            Color(171, 177, 186, 255),
            Color(186, 191, 199, 255)};
        const Color kApplicationShades[] = {
            Color(220,  54,  68, 255),
            Color(202,  36,  49, 255),
            Color(174,  31,  43, 255),
            Color(145,  26,  36, 255)};
        const Color kLibraryShades[] = {
            Color( 68,  86,  98, 255),
            Color( 80, 101, 115, 255),
            Color( 92, 115, 132, 255),
            Color(104, 131, 150, 255)};
        const Color kArchiveShades[] = {
            Color(132,  42,  87, 255),
            Color(158,  50, 104, 255),
            Color(185,  58, 121, 255),
            Color(199,  78, 138, 255),
            Color(207, 102, 155, 255)};
        const Color kFontShades[] = {
            Color(110,  74,  54, 255),
            Color(129,  87,  63, 255),
            Color(148, 100,  73, 255),
            Color(164, 112,  81, 255),
            Color(174, 122,  91, 255),
            Color(180, 132, 103, 255)};

        struct FamilyRamp {
            const Color* shades = nullptr;
            uint8_t      count  = 0;
            // Captions drawn on top of these shades (the TreeMap's file
            // names). One ink for the whole family, never per file.
            bool         darkInk = false;
        };

        const FamilyRamp& RampOf(ColorFamily family) {
            static const FamilyRamp kNone;
            static const FamilyRamp kRamps[] = {
                kNone,
                {kImageLossyShades,    5, false},
                {kImageLosslessShades, 5, false},
                {kVideoShades,         6, false},
                {kAudioLossyShades,    5, true},
                {kAudioLosslessShades, 4, true},
                {kVectorArtShades,     5, false},
                {kModel3DShades,       6, false},
                {kDocumentShades,      7, false},
                {kSpreadsheetShades,   3, false},
                {kTextCodeShades,      4, true},
                {kApplicationShades,   4, false},
                {kLibraryShades,       4, false},
                {kArchiveShades,       5, false},
                {kFontShades,          6, false},
            };
            const size_t i = static_cast<size_t>(family);
            return i < sizeof(kRamps) / sizeof(kRamps[0]) ? kRamps[i] : kNone;
        }

        // A rank past the end of its ladder is the ladder's last rung rather
        // than a fallback colour: a format filed one rung too far is still a
        // format of that family, and a grey hole in a row of blues would be
        // read as a different kind of file.
        Color RampShade(ColorFamily family, uint8_t rank) {
            const FamilyRamp& ramp = RampOf(family);
            if (!ramp.shades || ramp.count == 0) return Color(158, 158, 158, 255);
            return ramp.shades[rank < ramp.count ? rank : ramp.count - 1];
        }

        // Extension -> (type label, category, colour family, rank in it). The
        // label is completed to "<LABEL> <category noun>" ("PNG Image") in
        // ApplyEntryTypeInfo. An entry with no family (a format a plugin
        // registered, which the table below does not list) falls back to its
        // category's own colour.
        struct TypeInfo {
            const char* label;
            FilerFileCategory category;
            ColorFamily family = ColorFamily::NoneFamily;
            uint8_t     rank   = 0;
        };

        const std::map<std::string, TypeInfo>& ExtensionTypeMap() {
            static const std::map<std::string, TypeInfo> m = {
                {"png",  {"PNG",  FilerFileCategory::Image, ColorFamily::ImageLossless, 0}},
                {"jpg",  {"JPEG", FilerFileCategory::Image, ColorFamily::ImageLossy, 3}},
                {"jpeg", {"JPEG", FilerFileCategory::Image, ColorFamily::ImageLossy, 3}},
                {"gif",  {"GIF",  FilerFileCategory::Image, ColorFamily::ImageLossy, 4}},
                {"bmp",  {"BMP",  FilerFileCategory::Image, ColorFamily::ImageLossless, 4}},
                {"webp", {"WebP", FilerFileCategory::Image, ColorFamily::ImageLossy, 2}},
                {"avif", {"AVIF", FilerFileCategory::Image, ColorFamily::ImageLossy, 0}},
                {"heif", {"HEIF", FilerFileCategory::Image, ColorFamily::ImageLossy, 1}},
                {"heic", {"HEIC", FilerFileCategory::Image, ColorFamily::ImageLossy, 1}},
                {"tif",  {"TIFF", FilerFileCategory::Image, ColorFamily::ImageLossless, 2}},
                {"tiff", {"TIFF", FilerFileCategory::Image, ColorFamily::ImageLossless, 2}},
                {"qoi",  {"QOI",  FilerFileCategory::Image, ColorFamily::ImageLossless, 1}},
                {"ico",  {"Icon", FilerFileCategory::Image, ColorFamily::ImageLossless, 3}},
                // Vector: every format the FileLoader inventory reports for
                // MediaFormatCategory::Vector - the image pipeline's own
                // (svg/svgz, and eps/ps where the libvips build has a
                // PostScript loader) plus the whole load and save matrix of
                // the vector graphics plugins. An extension no table here
                // knows still lands in the right category through
                // RegisteredCategoryForExtension below; these entries only
                // give the well-known ones a proper name.
                {"svg",  {"SVG",  FilerFileCategory::Vector, ColorFamily::VectorArt, 1}},
                {"svgz", {"SVG (compressed)", FilerFileCategory::Vector, ColorFamily::VectorArt, 0}},
                {"eps",  {"EPS",  FilerFileCategory::Vector, ColorFamily::VectorArt, 3}},
                {"epsf", {"EPS",  FilerFileCategory::Vector, ColorFamily::VectorArt, 3}},
                {"ps",   {"PostScript", FilerFileCategory::Vector, ColorFamily::VectorArt, 3}},
                {"ai",   {"Illustrator", FilerFileCategory::Vector, ColorFamily::VectorArt, 2}},
                {"cdr",  {"CorelDRAW", FilerFileCategory::Vector, ColorFamily::VectorArt, 2}},
                {"cdt",  {"CorelDRAW Template", FilerFileCategory::Vector, ColorFamily::VectorArt, 2}},
                {"cmx",  {"Corel Metafile", FilerFileCategory::Vector, ColorFamily::VectorArt, 2}},
                {"ccx",  {"Corel Exchange", FilerFileCategory::Vector, ColorFamily::VectorArt, 2}},
                {"xar",  {"Xara", FilerFileCategory::Vector, ColorFamily::VectorArt, 1}},
                {"web",  {"Xara Web", FilerFileCategory::Vector, ColorFamily::VectorArt, 1}},
                {"wix",  {"Xara Web", FilerFileCategory::Vector, ColorFamily::VectorArt, 1}},
                {"emf",  {"Enhanced Metafile", FilerFileCategory::Vector, ColorFamily::VectorArt, 4}},
                {"wmf",  {"Windows Metafile", FilerFileCategory::Vector, ColorFamily::VectorArt, 4}},
                {"dxf",  {"AutoCAD DXF", FilerFileCategory::Vector, ColorFamily::VectorArt, 4}},
                {"dwg",  {"AutoCAD DWG", FilerFileCategory::Vector, ColorFamily::VectorArt, 3}},
                // The same drawing database under AutoCAD's other suffixes.
                {"dwt",  {"AutoCAD Template", FilerFileCategory::Vector, ColorFamily::VectorArt, 3}},
                {"dws",  {"AutoCAD Standards", FilerFileCategory::Vector, ColorFamily::VectorArt, 3}},
                {"sv$",  {"AutoCAD Autosave", FilerFileCategory::Vector, ColorFamily::VectorArt, 3}},
                {"odg",  {"OpenDocument Drawing", FilerFileCategory::Vector, ColorFamily::VectorArt, 2}},
                {"otg",  {"OpenDocument Drawing Template", FilerFileCategory::Vector, ColorFamily::VectorArt, 2}},
                {"fodg", {"OpenDocument Drawing", FilerFileCategory::Vector, ColorFamily::VectorArt, 2}},
                {"stl",  {"STL",  FilerFileCategory::Model3D, ColorFamily::Model3D, 2}},
                {"obj",  {"Wavefront", FilerFileCategory::Model3D, ColorFamily::Model3D, 5}},
                {"ply",  {"PLY",  FilerFileCategory::Model3D, ColorFamily::Model3D, 3}},
                {"3ds",  {"3D Studio", FilerFileCategory::Model3D, ColorFamily::Model3D, 3}},
                {"3mf",  {"3MF",  FilerFileCategory::Model3D, ColorFamily::Model3D, 1}},
                {"gltf", {"glTF", FilerFileCategory::Model3D, ColorFamily::Model3D, 4}},
                {"glb",  {"glTF Binary", FilerFileCategory::Model3D, ColorFamily::Model3D, 0}},
                {"dae",  {"COLLADA", FilerFileCategory::Model3D, ColorFamily::Model3D, 5}},
                {"fbx",  {"FBX",  FilerFileCategory::Model3D, ColorFamily::Model3D, 2}},
                // The CAD exchange formats: exact solids rather than meshes,
                // in verbose text - STEP a rung below glTF, IGES (the older,
                // fixed 80-column one) on the last.
                {"step", {"STEP", FilerFileCategory::Model3D, ColorFamily::Model3D, 4}},
                {"stp",  {"STEP", FilerFileCategory::Model3D, ColorFamily::Model3D, 4}},
                {"p21",  {"STEP", FilerFileCategory::Model3D, ColorFamily::Model3D, 4}},
                {"igs",  {"IGES", FilerFileCategory::Model3D, ColorFamily::Model3D, 5}},
                {"iges", {"IGES", FilerFileCategory::Model3D, ColorFamily::Model3D, 5}},
                {"mp3",  {"MP3",  FilerFileCategory::Audio, ColorFamily::AudioLossy, 4}},
                {"wav",  {"WAV",  FilerFileCategory::Audio, ColorFamily::AudioLossless, 2}},
                {"flac", {"FLAC", FilerFileCategory::Audio, ColorFamily::AudioLossless, 0}},
                {"ogg",  {"OGG",  FilerFileCategory::Audio, ColorFamily::AudioLossy, 3}},
                {"m4a",  {"M4A",  FilerFileCategory::Audio, ColorFamily::AudioLossy, 1}},
                {"m4b",  {"M4B",  FilerFileCategory::Audio, ColorFamily::AudioLossy, 2}},
                {"aac",  {"AAC",  FilerFileCategory::Audio, ColorFamily::AudioLossy, 1}},
                {"opus", {"Opus", FilerFileCategory::Audio, ColorFamily::AudioLossy, 0}},
                {"aiff", {"AIFF", FilerFileCategory::Audio, ColorFamily::AudioLossless, 3}},
                {"aif",  {"AIFF", FilerFileCategory::Audio, ColorFamily::AudioLossless, 3}},
                {"mp4",  {"MP4",  FilerFileCategory::Video, ColorFamily::Video, 2}},
                {"mkv",  {"MKV",  FilerFileCategory::Video, ColorFamily::Video, 1}},
                {"avi",  {"AVI",  FilerFileCategory::Video, ColorFamily::Video, 4}},
                {"mov",  {"QuickTime", FilerFileCategory::Video, ColorFamily::Video, 3}},
                {"webm", {"WebM", FilerFileCategory::Video, ColorFamily::Video, 0}},
                {"wmv",  {"WMV",  FilerFileCategory::Video, ColorFamily::Video, 5}},
                {"pdf",  {"PDF",  FilerFileCategory::Document, ColorFamily::Document, 0}},
                {"odt",  {"OpenDocument", FilerFileCategory::Document, ColorFamily::Document, 2}},
                {"doc",  {"Word", FilerFileCategory::Document, ColorFamily::Document, 4}},
                {"docx", {"Word", FilerFileCategory::Document, ColorFamily::Document, 3}},
                {"pptx", {"PowerPoint", FilerFileCategory::Document, ColorFamily::Document, 1}},
                {"pptm", {"PowerPoint", FilerFileCategory::Document, ColorFamily::Document, 1}},
                {"ppsx", {"PowerPoint", FilerFileCategory::Document, ColorFamily::Document, 1}},
                {"potx", {"PowerPoint", FilerFileCategory::Document, ColorFamily::Document, 1}},
                {"ppsm", {"PowerPoint", FilerFileCategory::Document, ColorFamily::Document, 1}},
                {"potm", {"PowerPoint", FilerFileCategory::Document, ColorFamily::Document, 1}},
                {"ppt",  {"PowerPoint", FilerFileCategory::Document, ColorFamily::Document, 4}},
                {"odp",  {"OpenDocument", FilerFileCategory::Document, ColorFamily::Document, 2}},
                {"otp",  {"OpenDocument", FilerFileCategory::Document, ColorFamily::Document, 2}},
                {"fodp", {"OpenDocument", FilerFileCategory::Document, ColorFamily::Document, 2}},
                {"rtf",  {"RTF",  FilerFileCategory::Document, ColorFamily::Document, 5}},
                {"md",   {"Markdown", FilerFileCategory::Document, ColorFamily::Document, 6}},
                {"html", {"HTML", FilerFileCategory::Document, ColorFamily::Document, 6}},
                {"htm",  {"HTML", FilerFileCategory::Document, ColorFamily::Document, 6}},
                {"tex",  {"LaTeX", FilerFileCategory::Document, ColorFamily::Document, 6}},
                {"epub", {"EPUB", FilerFileCategory::Document, ColorFamily::Document, 1}},
                {"txt",  {"Text", FilerFileCategory::Text, ColorFamily::TextCode, 2}},
                {"log",  {"Log",  FilerFileCategory::Text, ColorFamily::TextCode, 3}},
                {"ini",  {"Config", FilerFileCategory::Text, ColorFamily::TextCode, 1}},
                {"conf", {"Config", FilerFileCategory::Text, ColorFamily::TextCode, 1}},
                {"json", {"JSON", FilerFileCategory::Text, ColorFamily::TextCode, 1}},
                {"xml",  {"XML",  FilerFileCategory::Text, ColorFamily::TextCode, 1}},
                {"yaml", {"YAML", FilerFileCategory::Text, ColorFamily::TextCode, 1}},
                {"yml",  {"YAML", FilerFileCategory::Text, ColorFamily::TextCode, 1}},
                {"csv",  {"CSV",  FilerFileCategory::Text, ColorFamily::TextCode, 1}},
                {"tsv",  {"TSV",  FilerFileCategory::Text, ColorFamily::TextCode, 1}},
                {"cpp",  {"C++ Source", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"cc",   {"C++ Source", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"h",    {"C Header", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"hpp",  {"C++ Header", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"c",    {"C Source", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"py",   {"Python", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"js",   {"JavaScript", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"ts",   {"TypeScript", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"sh",   {"Shell Script", FilerFileCategory::Text, ColorFamily::TextCode, 0}},
                {"ods",  {"OpenDocument", FilerFileCategory::Spreadsheet, ColorFamily::Spreadsheet, 1}},
                {"xls",  {"Excel", FilerFileCategory::Spreadsheet, ColorFamily::Spreadsheet, 2}},
                {"xlsx", {"Excel", FilerFileCategory::Spreadsheet, ColorFamily::Spreadsheet, 0}},
                {"zip",  {"ZIP",  FilerFileCategory::Archive, ColorFamily::Archive, 3}},
                {"7z",   {"7-Zip", FilerFileCategory::Archive, ColorFamily::Archive, 0}},
                {"rar",  {"RAR",  FilerFileCategory::Archive, ColorFamily::Archive, 2}},
                {"tar",  {"TAR",  FilerFileCategory::Archive, ColorFamily::Archive, 4}},
                {"gz",   {"GZip", FilerFileCategory::Archive, ColorFamily::Archive, 3}},
                {"tgz",  {"TAR GZip", FilerFileCategory::Archive, ColorFamily::Archive, 3}},
                {"bz2",  {"BZip2", FilerFileCategory::Archive, ColorFamily::Archive, 2}},
                {"xz",   {"XZ",   FilerFileCategory::Archive, ColorFamily::Archive, 1}},
                {"zst",  {"Zstandard", FilerFileCategory::Archive, ColorFamily::Archive, 0}},
                {"lzma", {"LZMA", FilerFileCategory::Archive, ColorFamily::Archive, 1}},
                {"jar",  {"Java Archive", FilerFileCategory::Archive, ColorFamily::Archive, 3}},
                {"exe",  {"Executable", FilerFileCategory::Executable, ColorFamily::Application, 0}},
                {"appimage", {"AppImage", FilerFileCategory::Executable, ColorFamily::Application, 1}},
                {"deb",  {"Debian Package", FilerFileCategory::Executable, ColorFamily::Application, 3}},
                {"rpm",  {"RPM Package", FilerFileCategory::Executable, ColorFamily::Application, 3}},
                {"msi",  {"Installer", FilerFileCategory::Executable, ColorFamily::Application, 2}},
                // Loaded by a program, never launched by the user: their own
                // category, their own noun, their own ramp of greys.
                {"so",   {"Shared Object", FilerFileCategory::Library, ColorFamily::Library, 0}},
                {"dll",  {"Dynamic Link", FilerFileCategory::Library, ColorFamily::Library, 1}},
                {"dylib",{"Dynamic", FilerFileCategory::Library, ColorFamily::Library, 2}},
                {"a",    {"Static", FilerFileCategory::Library, ColorFamily::Library, 3}},
                {"lib",  {"Static", FilerFileCategory::Library, ColorFamily::Library, 3}},
                {"ttf",  {"TrueType Font", FilerFileCategory::Font, ColorFamily::Font, 3}},
                {"ttc",  {"TrueType Collection", FilerFileCategory::Font, ColorFamily::Font, 4}},
                {"otf",  {"OpenType Font", FilerFileCategory::Font, ColorFamily::Font, 2}},
                {"otc",  {"OpenType Collection", FilerFileCategory::Font, ColorFamily::Font, 4}},
                {"woff", {"Web Font", FilerFileCategory::Font, ColorFamily::Font, 1}},
                {"woff2",{"Web Font 2", FilerFileCategory::Font, ColorFamily::Font, 0}},
                {"pfb",  {"Type 1 Font", FilerFileCategory::Font, ColorFamily::Font, 5}},
                {"pfa",  {"Type 1 Font", FilerFileCategory::Font, ColorFamily::Font, 5}},
                {"bdf",  {"Bitmap Font", FilerFileCategory::Font, ColorFamily::Font, 5}},
                {"pcf",  {"Bitmap Font", FilerFileCategory::Font, ColorFamily::Font, 5}},
                {"fon",  {"Bitmap Font", FilerFileCategory::Font, ColorFamily::Font, 5}},
                {"fnt",  {"Bitmap Font", FilerFileCategory::Font, ColorFamily::Font, 5}},
            };
            return m;
        }

        // ===== FOLLOW THE FILE LOADER'S FORMAT INVENTORY =====
        // The table above names the formats; the inventory the FileLoader
        // offers decides which ones exist in this build - it is assembled
        // from the installed libvips and from whatever graphics, document and
        // media plugins the application registered, so it grows with the
        // application while a table compiled into the widget cannot. An
        // extension the table does not list is therefore looked up there
        // before it is written off as "some file": that is what keeps a
        // vector format the host can open from being displayed as a nameless
        // blob with no preview.
        //
        // Built once, on the first miss: assembling the inventory probes
        // libvips per format, far too much to repeat per directory entry.
        // Plugins register at start-up, before any folder is listed.
        FilerFileCategory CategoryFromMediaCategory(MediaFormatCategory c) {
            switch (c) {
                case MediaFormatCategory::Bitmap:      return FilerFileCategory::Image;
                case MediaFormatCategory::Vector:      return FilerFileCategory::Vector;
                case MediaFormatCategory::Model3D:     return FilerFileCategory::Model3D;
                case MediaFormatCategory::Document:    return FilerFileCategory::Document;
                case MediaFormatCategory::Spreadsheet: return FilerFileCategory::Spreadsheet;
                case MediaFormatCategory::Audio:       return FilerFileCategory::Audio;
                case MediaFormatCategory::Video:       return FilerFileCategory::Video;
                case MediaFormatCategory::Font:        return FilerFileCategory::Font;
                // A picture, whose layers the file keeps.
                case MediaFormatCategory::LayeredImage: return FilerFileCategory::Image;
            }
            return FilerFileCategory::Other;
        }

        bool RegisteredCategoryForExtension(const std::string& ext,
                                            FilerFileCategory& out) {
            static std::map<std::string, FilerFileCategory> byExtension;
            static std::mutex mutex;
            static bool built = false;
            if (ext.empty()) return false;
            std::lock_guard<std::mutex> lk(mutex);
            if (!built) {
                for (const MediaFormatInfo& f : UltraCanvasSupportedFormats::GetAll()) {
                    const FilerFileCategory c = CategoryFromMediaCategory(f.category);
                    byExtension.emplace(f.extension, c);
                    for (const std::string& alias : f.aliases)
                        byExtension.emplace(alias, c);
                }
                built = true;
            }
            auto it = byExtension.find(ext);
            if (it == byExtension.end()) return false;
            out = it->second;
            return true;
        }

        // The file category of an extension: the table first (it also carries
        // the type name), the registered formats after it.
        // Source text the widget's own table does not name: every extension
        // a language of the syntax highlighter claims (Swift, Rust, SQL, Go,
        // Kotlin, the assemblers, ...), with that language's name. Without it
        // those files were "Other": no miniature page of their text on the
        // tile, and no switch for them under Display > Thumbnails > Text.
        // Binary files that ride along in a language's list stay out:
        // gzip-compressed .svgz, and - should a language list them again -
        // MATLAB's .mat data and .mlx live scripts (a ZIP).
        const std::map<std::string, std::string>& SourceTextExtensions() {
            static const std::map<std::string, std::string> map = [] {
                static const std::set<std::string> binary = {"mat", "mlx", "svgz"};
                std::map<std::string, std::string> out;
                const SyntaxTokenizer tokenizer;
                for (const auto& [language, extensions] : tokenizer.GetLanguageExtensions()) {
                    for (std::string ext : extensions) {
                        std::transform(ext.begin(), ext.end(), ext.begin(),
                                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                        if (ext.empty() || binary.count(ext)) continue;
                        // A shared extension (.pl: Perl or Prolog) is named
                        // after its default, not after whichever language
                        // the tokenizer's unordered map happened to list first.
                        const auto& shared = SyntaxTokenizer::SharedExtensionLanguages(ext);
                        if (!shared.empty()) out[ext] = shared.front();
                        else out.emplace(ext, language);   // first claimant names it
                    }
                }
                return out;
            }();
            return map;
        }

        FilerFileCategory FilerCategoryForExtension(const std::string& ext) {
            const auto& m = ExtensionTypeMap();
            auto it = m.find(ext);
            if (it != m.end()) return it->second.category;
            FilerFileCategory c = FilerFileCategory::Other;
            if (RegisteredCategoryForExtension(ext, c)) return c;
            // Last: what the syntax highlighter knows as source text. The
            // table and the registered plugins speak first, so .svg stays a
            // vector graphic and .ts TypeScript.
            if (SourceTextExtensions().count(ext)) return FilerFileCategory::Text;
            return FilerFileCategory::Other;
        }

        // The type a listing shows: the format's or language's name with the
        // kind of file ("PNG Image", "Swift Text"), one entry per kind so a
        // language can put the name where its grammar wants it ("Image PNG").
        std::string CategoryTypeName(FilerFileCategory c, const std::string& what) {
            switch (c) {
                case FilerFileCategory::Folder:      return Tr("Folder");
                case FilerFileCategory::Image:       return TrF("{0} Image", what);
                case FilerFileCategory::Vector:      return TrF("{0} Vector", what);
                case FilerFileCategory::Model3D:     return TrF("{0} Model", what);
                case FilerFileCategory::Audio:       return TrF("{0} Audio", what);
                case FilerFileCategory::Video:       return TrF("{0} Video", what);
                case FilerFileCategory::Document:    return TrF("{0} Document", what);
                case FilerFileCategory::Text:        return TrF("{0} Text", what);
                case FilerFileCategory::Spreadsheet: return TrF("{0} Spreadsheet", what);
                case FilerFileCategory::Archive:     return TrF("{0} Archive", what);
                case FilerFileCategory::Executable:  return TrF("{0} Program", what);
                case FilerFileCategory::Library:     return TrF("{0} Library", what);
                case FilerFileCategory::Font:        return TrF("{0} Font", what);
                default:                             return TrF("{0} File", what);
            }
        }

        // The colour of a category with no ranked format behind it: a folder,
        // a format one of the plugins registered (it has a family but no rung
        // in its ladder), a file whose extension nothing recognises. Each one
        // is the rung the everyday formats of that family sit on, so an
        // unranked image still lands among the images instead of in a grey
        // hole. The folder amber is the one colour kept from the old palette:
        // it is the icon nobody should have to relearn.
        Color CategoryColor(FilerFileCategory c) {
            switch (c) {
                case FilerFileCategory::Folder:      return Color(247, 190, 80, 255);
                case FilerFileCategory::Image:       return RampShade(ColorFamily::ImageLossy, 2);
                case FilerFileCategory::Vector:      return RampShade(ColorFamily::VectorArt, 2);
                case FilerFileCategory::Model3D:     return RampShade(ColorFamily::Model3D, 2);
                case FilerFileCategory::Audio:       return RampShade(ColorFamily::AudioLossy, 2);
                case FilerFileCategory::Video:       return RampShade(ColorFamily::Video, 2);
                case FilerFileCategory::Document:    return RampShade(ColorFamily::Document, 3);
                case FilerFileCategory::Text:        return RampShade(ColorFamily::TextCode, 1);
                case FilerFileCategory::Spreadsheet: return RampShade(ColorFamily::Spreadsheet, 1);
                case FilerFileCategory::Archive:     return RampShade(ColorFamily::Archive, 3);
                case FilerFileCategory::Executable:  return RampShade(ColorFamily::Application, 0);
                case FilerFileCategory::Library:     return RampShade(ColorFamily::Library, 1);
                case FilerFileCategory::Font:        return RampShade(ColorFamily::Font, 2);
                default:                             return Color(158, 158, 158, 255);
            }
        }

        // Which half of the palette a category lives in, for the entries that
        // never reach a ladder. The light families - the folder amber, the
        // oranges and yellows of audio, the text greys, the unrecognised grey
        // - take dark captions; everything else takes white ones.
        bool CategoryUsesDarkInk(FilerFileCategory c) {
            switch (c) {
                case FilerFileCategory::Folder:
                case FilerFileCategory::Audio:
                case FilerFileCategory::Text:
                case FilerFileCategory::Other: return true;
                default:                       return false;
            }
        }

        // The colour of a format: its rung when the table ranks it, its
        // category's colour when it does not.
        Color FormatColor(const std::string& ext, FilerFileCategory category) {
            const auto& m = ExtensionTypeMap();
            auto it = m.find(ext);
            if (it != m.end() && it->second.family != ColorFamily::NoneFamily)
                return RampShade(it->second.family, it->second.rank);
            return CategoryColor(category);
        }

        bool FormatUsesDarkInk(const std::string& ext, FilerFileCategory category) {
            const auto& m = ExtensionTypeMap();
            auto it = m.find(ext);
            if (it != m.end() && it->second.family != ColorFamily::NoneFamily)
                return RampOf(it->second.family).darkInk;
            return CategoryUsesDarkInk(category);
        }

        // As the person's formats write it: "1,5 MB", "28.11.2026 14:05".
        std::string FormatSize(uint64_t bytes) { return UltraLocalisation::FormatFileSize(bytes); }

        // Uniform size string for the "Bar size" view: always a mantissa with
        // exactly one decimal place plus a unit chosen so the value stays below
        // 1024 (e.g. "100.9 KB", "23.2 MB", "1.5 TB").  Keeping every value in
        // the same "NNN.N UU" shape lets the number column line up and every bar
        // share the same width.
        std::string FormatSizeFixed(uint64_t bytes) { return UltraLocalisation::FormatFileSize(bytes, 1); }

        std::string FormatTime(std::time_t t) {
            if (t == 0) return "";
            return UltraLocalisation::FormatDateTime(t);
        }

        std::time_t ParseIso8601(const std::string& s) {
            int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;
            if (sscanf(s.c_str(), "%d-%d-%d%*c%d:%d:%d", &y, &mo, &d, &h, &mi, &se) < 3)
                return 0;
            std::tm tmv{};
            tmv.tm_year = y - 1900; tmv.tm_mon = mo - 1; tmv.tm_mday = d;
            tmv.tm_hour = h; tmv.tm_min = mi; tmv.tm_sec = se;
            tmv.tm_isdst = -1;
            return std::mktime(&tmv);
        }

        std::string LowerExtension(const std::string& name) {
            size_t dot = name.find_last_of('.');
            if (dot == std::string::npos || dot == 0 || dot + 1 >= name.size())
                return "";
            std::string ext = name.substr(dot + 1);
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return std::tolower(c); });
            return ext;
        }

        // True when the tail after the last dot is a real file-type suffix and
        // not simply part of the name. Version numbers and architecture tags
        // carry dots too — "UCDemo-Windows-0.3.27-x86_64" ends in
        // ".27-x86_64", which is no more an extension than ".3" is.
        bool LooksLikeFileExtension(const std::string& lowerExt) {
            if (lowerExt.empty() || lowerExt.size() > 8) return false;
            bool anyAlpha = false;
            for (unsigned char c : lowerExt) {
                if (!std::isalnum(c)) return false;   // '-', '_', ' ' -> not a type
                if (std::isalpha(c)) anyAlpha = true;
            }
            return anyAlpha;   // a pure number ("0.3", "2024") is not a type
        }

        // Default archive name for an entry: its name without the file-type
        // suffix. Folders keep their full name — a folder has no extension, so
        // every dot in it belongs to the name — and so do files whose tail is
        // not a plausible extension.
        std::string ArchiveBaseNameOf(const std::string& name, bool isDirectory) {
            if (isDirectory) return name;
            size_t dot = name.find_last_of('.');
            if (dot == std::string::npos || dot == 0) return name;
            if (!LooksLikeFileExtension(LowerExtension(name))) return name;
            std::string base = name.substr(0, dot);
            // Compound suffixes: dropping ".gz" off "sources.tar.gz" leaves a
            // ".tar" that belongs to the suffix, not to the name.
            if (base.size() > 4) {
                std::string tail = base.substr(base.size() - 4);
                std::transform(tail.begin(), tail.end(), tail.begin(),
                               [](unsigned char c) { return std::tolower(c); });
                if (tail == ".tar") base.erase(base.size() - 4);
            }
            return base;
        }

        // Detaching a child from inside its own event handler must not drop the
        // last reference to it: the handler keeps touching the object after the
        // callback returns (UltraCanvasButton::OnEvent calls RequestRedraw()
        // straight after onClick, and a text input's Enter/Escape callbacks
        // return through HandleKeyDown). Park it on the UI queue so it dies a
        // turn of the loop later instead. The task holds only the element.
        void ReleaseAfterEventLoopTurn(std::shared_ptr<UltraCanvasUIElement> element) {
            if (!element) return;
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([element]() {});
            }
        }

        // ===== SELECTIVE PREVIEWS =====
        // The preview kind a file belongs to — what a content preview for it
        // would cost to produce, and therefore which Display > Thumbnails and
        // Display > Detail view switch
        // governs it. The extension decides first because the kinds do not
        // line up with FilerFileCategory one to one: PDF is its own kind
        // (it renders a page) and CSV / TSV preview as a cell grid like the
        // real spreadsheet formats although their category is Text.
        FilerPreviewType PreviewTypeForFile(const std::string& ext,
                                            FilerFileCategory category) {
            if (ext == "pdf") return FilerPreviewType::PDF;
            if (ext == "csv" || ext == "tsv") return FilerPreviewType::Spreadsheets;
            switch (category) {
                case FilerFileCategory::Image:       return FilerPreviewType::Bitmaps;
                case FilerFileCategory::Vector:      return FilerPreviewType::VectorGraphics;
                case FilerFileCategory::Model3D:     return FilerPreviewType::Models3D;
                case FilerFileCategory::Video:       return FilerPreviewType::Videos;
                case FilerFileCategory::Audio:       return FilerPreviewType::Audio;
                case FilerFileCategory::Document:    return FilerPreviewType::Docs;
                case FilerFileCategory::Text:        return FilerPreviewType::Text;
                case FilerFileCategory::Spreadsheet: return FilerPreviewType::Spreadsheets;
                case FilerFileCategory::Font:        return FilerPreviewType::Fonts;
                default:                             return FilerPreviewType::NonePreview;
            }
        }

        // Same answer for a bare path — used by the decode workers, which see
        // only the file they were handed (that may be an entry's explicit
        // thumbnail image rather than the entry itself).
        FilerPreviewType PreviewTypeForPath(const std::string& path) {
            const std::string ext = LowerExtension(path);
            return PreviewTypeForFile(ext, FilerCategoryForExtension(ext));
        }

        // True when a preview provider renders a PDF page in this process
        // (the PDF plugin, with an engine).
        bool PdfPreviewAvailable() {
            return CanRenderFileThumbnail("pdf");
        }

        // A PDF wearing another extension: every Illustrator file since CS2 is
        // one, and so is the occasional .ai a converter wrote. Reading four
        // bytes is cheaper than a failed parse, and it is what lets the PDF
        // renderer produce a thumbnail for a format nothing else can draw.
        bool FileStartsWithPdfSignature(const std::string& path) {
            std::ifstream f(PathFromUtf8(path), std::ios::binary);
            if (!f.is_open()) return false;
            char sig[5] = {0};
            f.read(sig, 4);
            return f.gcount() == 4 && std::memcmp(sig, "%PDF", 4) == 0;
        }

        // An extension as the format switches store it: lowercase, no dot, so
        // ".EPS", "EPS" and "eps" address the same format.
        std::string NormalizedFormatExtension(const std::string& extension) {
            std::string ext = extension;
            if (!ext.empty() && ext.front() == '.') ext.erase(0, 1);
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return ext;
        }

        // Whether a text-shaped preview (Text / Docs / Spreadsheets) can be
        // read out of this format at all. Everything in those kinds is either
        // plain text already or has a reader in ExtractTextPreview below —
        // except these, which are ZIP or record containers nothing here
        // unpacks: reading their head yields a few bytes of container magic,
        // which is neither a page of text nor an honest "no preview". Naming
        // them in one place keeps the format lists' "this build cannot render
        // it" and the extractor's answer the same fact. (An EPUB's or a
        // Kindle book's tile is its cover instead - DocumentPictureReadable
        // below.)
        bool TextPreviewReadable(const std::string& ext) {
            static const std::set<std::string> containersWithoutReader = {
                "epub", "fb2.zip",   // ZIP e-book containers
                "mobi", "prc", "azw", "azw3",   // Mobipocket record files
            };
            return containersWithoutReader.find(ext) == containersWithoutReader.end();
        }

        // ===== DOCUMENT PICTURES: A BOOK'S COVER, A DOCUMENT'S FIRST PAGE =====
        // A book shows its cover, the way Finder shows a folder of books: the
        // picture the book declares, which a preview provider reads without
        // unpacking a chapter (the e-book engines', for EPUB and Mobipocket /
        // Kindle). A word-processing document (.odt, .docx, .doc) shows its
        // first page as it is laid out - fonts, pictures, colours - which the
        // "word-processing" provider draws. FB2, RTF, Markdown and the rest
        // keep their page of text. True for a document whose format has a
        // thumbnail provider.
        bool DocumentPictureReadable(const std::string& ext) {
            return CanRenderFileThumbnail(ext);
        }

        // A cover is drawn as it is, but a white one would melt into the
        // white tile around it. Its outermost pixels are darkened by a fifth:
        // a grey edge on a light cover, nothing visible on a dark one.
        void ShadeCoverEdge(UCPixmap& pm) {
            pm.Flush();
            uint32_t* px = pm.GetPixelData();
            const int w = pm.GetRawWidth(), h = pm.GetRawHeight();
            if (!px || w < 3 || h < 3) return;
            // Premultiplied ARGB: scaling the colour leaves alpha alone and
            // keeps every channel within it.
            auto shade = [](uint32_t& p) {
                const uint32_t r = ((p >> 16) & 0xFFu) * 4 / 5;
                const uint32_t g = ((p >> 8) & 0xFFu) * 4 / 5;
                const uint32_t b = (p & 0xFFu) * 4 / 5;
                p = (p & 0xFF000000u) | (r << 16) | (g << 8) | b;
            };
            for (int x = 0; x < w; ++x) {
                shade(px[x]);
                shade(px[static_cast<size_t>(h - 1) * w + x]);
            }
            for (int y = 1; y < h - 1; ++y) {
                shade(px[static_cast<size_t>(y) * w]);
                shade(px[static_cast<size_t>(y) * w + w - 1]);
            }
            pm.MarkDirty();
        }

        // Whether THIS build can produce a thumbnail for the format at all —
        // the same question ThumbSourceFor answers per entry, asked of a bare
        // extension so a settings list can grey out what no switch can turn
        // on (no PostScript loader, no PDF plugin, no video backend).
        bool ThumbnailProducibleFor(const std::string& ext, FilerPreviewType kind) {
            switch (kind) {
                case FilerPreviewType::Bitmaps:
                    // Decoded, or - a layered image (*.ucd) - the preview
                    // it carries.
                    return ImagePipelineLoadsExtension(ext) || FormatCarriesEmbeddedPreview(ext);
                case FilerPreviewType::VectorGraphics:
                    // Three ways to a picture, in the order the worker tries
                    // them: the image pipeline rasterizes it, a registered
                    // Vector plugin reads it into a document this draws
                    // itself, or the file carries a preview bitmap. Only the
                    // first and last used to count, so dxf/dwg/emf/wmf were
                    // greyed on the settings page of a build whose Vector
                    // plugin read them perfectly well.
                    return ImagePipelineLoadsExtension(ext) ||
                           CanPreviewVectorExtension(ext) ||
                           IsVectorGraphicsPath("file." + ext) ||
                           FormatCarriesEmbeddedPreview(ext);
                case FilerPreviewType::Models3D:
                    return CanPreviewModelExtension(ext);
                // FreeType is a hard dependency, so a specimen can always be
                // rasterized - except for the two web formats, which need the
                // zlib / Brotli support the installed FreeType may lack.
                case FilerPreviewType::Fonts:
                    return ext != "woff" && ext != "woff2";
                case FilerPreviewType::PDF:
                    return PdfPreviewAvailable();
                case FilerPreviewType::Videos:
#ifdef ULTRACANVAS_ENABLE_VIDEO
                    return true;
#else
                    return false;
#endif
                // Text-shaped kinds are read, not decoded - but only where
                // there is something readable to find.
                case FilerPreviewType::Text:
                case FilerPreviewType::Spreadsheets:
                    return TextPreviewReadable(ext);
                // ... or, for a book, a cover to show.
                case FilerPreviewType::Docs:
                    return TextPreviewReadable(ext) || DocumentPictureReadable(ext);
                // Audio files have no picture in them that anything here
                // reads (cover art is not extracted yet), so no switch can
                // give them a thumbnail. They are listed all the same: the
                // detail view does play them, and a row that says so is what
                // explains the missing tile.
                case FilerPreviewType::Audio:
                default:
                    return false;
            }
        }

        // Straight (non-premultiplied) RGBA rows into a fresh pixmap. The
        // pixmap holds premultiplied ARGB32 in little-endian byte order, which
        // is what every Cairo-backed surface in the framework expects.
        std::shared_ptr<UCPixmap> PixmapFromRGBA(const uint8_t* rgba, int w, int h,
                                                 int srcStride) {
            if (!rgba || w <= 0 || h <= 0) return nullptr;
            auto pm = std::make_shared<UCPixmap>();
            if (!pm->Init(w, h)) return nullptr;
            uint32_t* dst = pm->GetPixelData();
            if (!dst) return nullptr;
            for (int y = 0; y < h; ++y) {
                const uint8_t* src = rgba + static_cast<size_t>(y) * srcStride;
                uint32_t* row = dst + static_cast<size_t>(y) * w;
                for (int x = 0; x < w; ++x, src += 4) {
                    const uint8_t r = src[0], g = src[1], b = src[2], a = src[3];
                    row[x] = (uint32_t(a) << 24)
                           | (uint32_t((uint16_t(r) * a + 127) / 255) << 16)
                           | (uint32_t((uint16_t(g) * a + 127) / 255) << 8)
                           |  uint32_t((uint16_t(b) * a + 127) / 255);
                }
            }
            pm->MarkDirty();
            return pm;
        }

        // ===== PDF PREVIEW (first page) =====
        // Rendered by the PDF preview provider on the thumbnail workers, so a
        // folder of PDFs pages in the same way a folder of photos does (each
        // call opens its own document). Always the "pdf" provider, so a file
        // whose name hides a PDF - an Illustrator .ai - is drawn as one.
        std::shared_ptr<UCPixmap> RenderPdfPreviewPixmap(const std::string& path,
                                                         int w, int h, float scale) {
            FileThumbnailRequest request;
            request.width = w;
            request.height = h;
            request.scale = scale;
            auto pm = RenderFileThumbnailAs(path, "pdf", request);
            if (!pm) return nullptr;
            // A page is white on a white widget: outline it so the tile shows
            // a sheet of paper rather than floating text.
            pm->Flush();
            const int pw = pm->GetRawWidth(), ph = pm->GetRawHeight();
            if (uint32_t* px = pm->GetPixelData(); px && pw > 0 && ph > 0) {
                constexpr uint32_t kEdge = 0xFFB4B4B8u;
                for (int x = 0; x < pw; ++x) {
                    px[x] = kEdge;
                    px[static_cast<size_t>(ph - 1) * pw + x] = kEdge;
                }
                for (int y = 0; y < ph; ++y) {
                    px[static_cast<size_t>(y) * pw] = kEdge;
                    px[static_cast<size_t>(y) * pw + pw - 1] = kEdge;
                }
                pm->MarkDirty();
            }
            return pm;
        }

        // ===== EMBEDDED PREVIEW (vector documents) =====
        // Xara and the ZIP-based CorelDRAW files carry a preview bitmap of
        // the drawing; decoding it costs a read and a normal image decode,
        // which is the whole reason these formats can have a thumbnail at all
        // without a renderer that needs a window. Runs on the thumbnail
        // workers like every other producer here.
        std::shared_ptr<UCPixmap> RenderEmbeddedPreviewPixmap(const std::string& path,
                                                              int w, int h,
                                                              ImageFitMode fit,
                                                              float scale) {
            std::vector<uint8_t> bytes = ExtractEmbeddedPreviewBytes(path);
            if (bytes.empty()) return nullptr;
            auto img = UCImage::LoadFromMemory(bytes);
            if (!img || img->GetWidth() <= 0 || img->GetHeight() <= 0) return nullptr;
            return img->GetPixmap(w, h, fit, scale);
        }

        // ===== DOCUMENT PICTURE (A BOOK'S COVER, A DOCUMENT'S FIRST PAGE) =====
        // The picture a provider draws (UltraCanvasFilePreviews.h), with the
        // edge shaded so a white cover or page keeps its outline on a white
        // tile.
        std::shared_ptr<UCPixmap> RenderDocumentPicturePixmap(const std::string& path,
                                                         int w, int h,
                                                         ImageFitMode fit,
                                                         float scale) {
            FileThumbnailRequest request;
            request.width = w;
            request.height = h;
            request.fit = fit;
            request.scale = scale;
            auto pm = RenderFileThumbnailFromProvider(path, request);
            if (pm) ShadeCoverEdge(*pm);
            return pm;
        }

        // Logical size times the display scale, floored at one pixel.
        int DeviceEdge(int logical, float scale) {
            if (logical <= 0) return 0;
            return std::max(1, static_cast<int>(std::lround(
                    logical * std::max(1.0f, scale))));
        }

        // ===== VECTOR DRAWING PREVIEW =====
        // The drawing itself, for the formats a registered Vector plugin
        // reads (UltraCanvasVectorPreview.h): DXF, DWG and the rest, which
        // rasterize through neither libvips nor an embedded preview bitmap
        // and so used to keep the plain type glyph.
        //
        // Serialized, unlike every other producer here. The rest of them own
        // everything they touch - a PDF document with its own engine context,
        // a FreeType library per specimen, a mesh rasterizer that is pure
        // arithmetic - which is what makes running several at once safe.
        // Drawing a document does not: it goes through a render context, and
        // the text in it through the process-wide font machinery. One at a
        // time costs nothing worth having (a folder of drawings is not a
        // folder of photos) and keeps that promise unbroken.
        std::shared_ptr<UCPixmap> RenderVectorDrawingPixmap(const std::string& path,
                                                            int w, int h, float scale) {
            static std::mutex renderMutex;
            std::lock_guard<std::mutex> lock(renderMutex);
            if (auto pm = RenderVectorPreviewPixmap(path, w, h, scale)) return pm;
            // Formats no reader turns into a document, but a registered
            // graphics plugin can draw: the CorelDRAW files libcdr parses,
            // and anything else a plugin claims. The plugin's own element is
            // rendered into an offscreen context by UltraCanvasVectorRaster
            // and handed back as pixels, which is why this shares the mutex
            // above rather than getting one of its own.
            if (!IsVectorGraphicsPath(path)) return nullptr;
            VectorRasterOptions options;
            options.width = DeviceEdge(w, scale);
            options.height = DeviceEdge(h, scale);
            std::string error;
            auto layer = RasterizeVectorFile(path, options, error);
            if (!layer || !layer->IsValid()) {
                if (!error.empty())
                    debugOutput << "Filer: " << path << ": " << error << std::endl;
                return nullptr;
            }
            return PixmapFromRGBA(layer->Row(0), layer->GetWidth(),
                                  layer->GetHeight(), layer->GetWidth() * 4);
        }

        // ===== 3D MODEL PREVIEW =====
        // A shaded three-quarter view of the mesh, rasterized in software on
        // the worker thread: the GL-backed viewer needs a window and a current
        // context, neither of which a background decode has. The drawing is
        // UltraCanvasModelRaster.h, shared with the media viewer's non-GL
        // fallback; kModelPreviewTriangleCap lives there with it.

        std::shared_ptr<UCPixmap> RenderModelPreviewPixmap(const std::string& path,
                                                           int w, int h, float scale) {
            Mesh3D mesh;
            // Every format this build can turn into triangles, not just STL:
            // core's own loader for .stl, and the Models plugin through the
            // provider seam for the rest. The drawing is then
            // UltraCanvasModelRaster.h, shared with the media viewer's non-GL
            // fallback; the cap and the bounds are checked in there.
            if (!LoadModelPreviewMesh(path, mesh)) return nullptr;
            return RenderMeshPreviewPixmap(mesh, w, h, scale);
        }

        // Smallest box a page-shaped preview is drawn in. Below it a page of
        // text, a PDF page or a shaded model is an indistinct smudge, so the
        // small icon slots of the Details / List rows keep the type glyph —
        // and the widget never opens those files for a preview.
        constexpr int kContentPreviewMinEdge = 40;

        // ===== TEXT-CONTENT PREVIEWS (Text / Docs / Spreadsheets) =====
        // These files have nothing to decode: their preview is the beginning
        // of their own content, drawn later as a miniature page. Only the
        // reading and un-wrapping happens here (on a worker thread) — enough
        // lines to fill the biggest tile, each cut to a length no tile can
        // show in full anyway.
        constexpr size_t kPreviewMaxLines   = 18;
        constexpr size_t kPreviewMaxColumns = 8;     // spreadsheet cells per row
        constexpr size_t kPreviewLineChars  = 160;
        constexpr size_t kPreviewReadBytes  = 128 * 1024;
        // A binary .xls is read whole for its preview; beyond this it keeps
        // its type glyph.
        constexpr uintmax_t kXlsPreviewMaxBytes = 32ull * 1024 * 1024;

        // First bytes of a file, stopping at a NUL (binary files preview as
        // nothing rather than as mojibake).
        std::string ReadFileHead(const std::string& path, size_t maxBytes) {
            std::ifstream f(PathFromUtf8(path), std::ios::binary);
            if (!f) return {};
            std::string buf(maxBytes, '\0');
            f.read(buf.data(), static_cast<std::streamsize>(maxBytes));
            buf.resize(static_cast<size_t>(std::max<std::streamsize>(0, f.gcount())));
            size_t nul = buf.find('\0');
            if (nul != std::string::npos) buf.resize(nul);
            return buf;
        }

        // Collapses runs of whitespace, trims the ends and caps the length —
        // one preview line is a single short line of prose whatever the file
        // did with tabs, CRs and indentation. Tabs are kept when `keepTabs`
        // is set, because they separate the cells of a tabular preview.
        std::string TidyPreviewLine(const std::string& raw, bool keepTabs) {
            std::string out;
            out.reserve(std::min(raw.size(), kPreviewLineChars));
            bool pendingSpace = false;
            for (char ch : raw) {
                const unsigned char c = static_cast<unsigned char>(ch);
                if (ch == '\t' && keepTabs) {
                    pendingSpace = false;
                    out.push_back('\t');
                    continue;
                }
                if (c < 0x20 || c == 0x7F) { pendingSpace = !out.empty(); continue; }
                if (ch == ' ') { pendingSpace = !out.empty(); continue; }
                if (pendingSpace) { out.push_back(' '); pendingSpace = false; }
                out.push_back(ch);
                if (out.size() >= kPreviewLineChars) break;
            }
            return out;
        }

        // Appends a line unless it is empty or the snippet is already full.
        // Leading blank lines of a file are skipped so the preview starts on
        // content instead of on the file's top margin.
        void AppendPreviewLine(std::vector<std::string>& lines,
                               const std::string& raw, bool keepTabs = false) {
            if (lines.size() >= kPreviewMaxLines) return;
            std::string tidy = TidyPreviewLine(raw, keepTabs);
            if (tidy.empty()) return;
            lines.push_back(std::move(tidy));
        }

        void SplitPreviewLines(const std::string& text,
                               std::vector<std::string>& lines) {
            size_t pos = 0;
            while (pos <= text.size() && lines.size() < kPreviewMaxLines) {
                size_t nl = text.find('\n', pos);
                AppendPreviewLine(lines, text.substr(pos, nl == std::string::npos
                                                              ? std::string::npos
                                                              : nl - pos));
                if (nl == std::string::npos) break;
                pos = nl + 1;
            }
        }

        // Text of a spreadsheet's XML (a cell, a shared string) with the tags
        // removed. `breakTags` names the elements that end a preview line
        // (an ODS cell's text:p); everything else is treated as inline. HTML
        // is not read here: it goes through HTML::ExtractPlainText.
        void MarkupToPreviewLines(const std::string& markup,
                                  const std::vector<std::string>& breakTags,
                                  std::vector<std::string>& lines) {
            auto isBreakTag = [&](const std::string& tag) {
                for (const std::string& b : breakTags) {
                    if (tag == b || tag.rfind(b + " ", 0) == 0) return true;
                }
                return false;
            };
            std::string current;
            for (size_t i = 0; i < markup.size() && lines.size() < kPreviewMaxLines;) {
                if (markup[i] != '<') { current.push_back(markup[i++]); continue; }
                size_t end = markup.find('>', i + 1);
                if (end == std::string::npos) break;
                std::string tag = markup.substr(i + 1, end - i - 1);
                i = end + 1;
                if (!tag.empty() && (tag[0] == '!' || tag[0] == '?')) continue;
                const bool closing = !tag.empty() && tag[0] == '/';
                if (closing) tag.erase(0, 1);
                std::string name = tag.substr(0, tag.find_first_of(" \t\r\n/"));
                std::transform(name.begin(), name.end(), name.begin(),
                               [](unsigned char c) { return std::tolower(c); });
                if (isBreakTag(name)) {
                    AppendPreviewLine(lines, HTML::DecodeEntities(current));
                    current.clear();
                }
            }
            AppendPreviewLine(lines, HTML::DecodeEntities(current));
        }

        // RTF: drop the control words, the groups the reader is meant to skip
        // and the braces, keeping the literal text.
        void RtfToPreviewLines(const std::string& rtf,
                               std::vector<std::string>& lines) {
            std::string current;
            for (size_t i = 0; i < rtf.size() && lines.size() < kPreviewMaxLines;) {
                if (rtf[i] == '\\') {
                    size_t j = i + 1;
                    while (j < rtf.size() && (std::isalpha(static_cast<unsigned char>(rtf[j])))) ++j;
                    const std::string word = rtf.substr(i + 1, j - i - 1);
                    while (j < rtf.size() && (rtf[j] == '-' || std::isdigit(
                            static_cast<unsigned char>(rtf[j])))) ++j;
                    if (j < rtf.size() && rtf[j] == ' ') ++j;
                    if (word == "par" || word == "line" || word == "pard") {
                        AppendPreviewLine(lines, current);
                        current.clear();
                    } else if (word.empty() && j < rtf.size()) {
                        ++j;   // escaped literal (\{, \}, \\)
                    }
                    i = j;
                    continue;
                }
                if (rtf[i] == '{' || rtf[i] == '}') { ++i; continue; }
                current.push_back(rtf[i++]);
            }
            AppendPreviewLine(lines, current);
        }

        // ODF spreadsheet: the first cells of the first rows of content.xml.
        void OdsToPreviewLines(const std::string& contentXml,
                               std::vector<std::string>& lines) {
            size_t pos = 0;
            while (lines.size() < kPreviewMaxLines) {
                size_t rowStart = contentXml.find("<table:table-row", pos);
                if (rowStart == std::string::npos) break;
                size_t rowEnd = contentXml.find("</table:table-row>", rowStart);
                const std::string row = contentXml.substr(
                        rowStart, rowEnd == std::string::npos ? std::string::npos
                                                              : rowEnd - rowStart);
                pos = (rowEnd == std::string::npos) ? contentXml.size()
                                                    : rowEnd + 18;
                std::vector<std::string> cells;
                size_t cpos = 0;
                while (cells.size() < kPreviewMaxColumns) {
                    size_t cellStart = row.find("<table:table-cell", cpos);
                    if (cellStart == std::string::npos) break;
                    size_t cellEnd = row.find("</table:table-cell>", cellStart);
                    if (cellEnd == std::string::npos) {
                        // Self-closing cell: an empty one.
                        cells.emplace_back();
                        cpos = cellStart + 17;
                        continue;
                    }
                    std::vector<std::string> cellText;
                    MarkupToPreviewLines(row.substr(cellStart, cellEnd - cellStart),
                                         {"text:p"}, cellText);
                    cells.push_back(cellText.empty() ? std::string() : cellText.front());
                    cpos = cellEnd + 19;
                }
                std::string joined;
                for (size_t i = 0; i < cells.size(); ++i) {
                    if (i) joined.push_back('\t');
                    joined += cells[i];
                }
                AppendPreviewLine(lines, joined, true);
            }
        }

        // OOXML spreadsheet: the first sheet's rows, with the string cells
        // resolved through the shared string table.
        void XlsxToPreviewLines(const UCZipPackageReader& zip,
                                std::vector<std::string>& lines) {
            std::string sheetXml;
            if (!zip.ReadEntry("xl/worksheets/sheet1.xml", sheetXml)) return;

            std::vector<std::string> shared;
            std::string sharedXml;
            if (zip.ReadEntry("xl/sharedStrings.xml", sharedXml)) {
                size_t pos = 0;
                while (true) {
                    size_t si = sharedXml.find("<si", pos);
                    if (si == std::string::npos) break;
                    size_t siEnd = sharedXml.find("</si>", si);
                    if (siEnd == std::string::npos) break;
                    std::vector<std::string> parts;
                    MarkupToPreviewLines(sharedXml.substr(si, siEnd - si), {}, parts);
                    shared.push_back(parts.empty() ? std::string() : parts.front());
                    pos = siEnd + 5;
                }
            }

            size_t pos = 0;
            while (lines.size() < kPreviewMaxLines) {
                size_t rowStart = sheetXml.find("<row", pos);
                if (rowStart == std::string::npos) break;
                size_t rowEnd = sheetXml.find("</row>", rowStart);
                if (rowEnd == std::string::npos) break;
                const std::string row = sheetXml.substr(rowStart, rowEnd - rowStart);
                pos = rowEnd + 6;

                std::vector<std::string> cells;
                size_t cpos = 0;
                while (cells.size() < kPreviewMaxColumns) {
                    size_t cellStart = row.find("<c", cpos);
                    if (cellStart == std::string::npos) break;
                    size_t tagEnd = row.find('>', cellStart);
                    if (tagEnd == std::string::npos) break;
                    const std::string attrs = row.substr(cellStart, tagEnd - cellStart);
                    const bool sharedString = attrs.find("t=\"s\"") != std::string::npos;
                    size_t cellEnd = row.find("</c>", tagEnd);
                    if (row[tagEnd - 1] == '/' || cellEnd == std::string::npos) {
                        cells.emplace_back();
                        cpos = tagEnd + 1;
                        continue;
                    }
                    std::vector<std::string> value;
                    MarkupToPreviewLines(row.substr(tagEnd + 1, cellEnd - tagEnd - 1),
                                         {}, value);
                    std::string text = value.empty() ? std::string() : value.front();
                    if (sharedString) {
                        const long idx = std::strtol(text.c_str(), nullptr, 10);
                        text = (idx >= 0 && static_cast<size_t>(idx) < shared.size())
                                       ? shared[static_cast<size_t>(idx)]
                                       : std::string();
                    }
                    cells.push_back(std::move(text));
                    cpos = cellEnd + 4;
                }
                std::string joined;
                for (size_t i = 0; i < cells.size(); ++i) {
                    if (i) joined.push_back('\t');
                    joined += cells[i];
                }
                AppendPreviewLine(lines, joined, true);
            }
        }

        // Legacy Excel workbook: the first rows of its first sheet, each row's
        // cells at their own columns (a gap stays a gap). Numbers are shown as
        // stored, as the .xlsx preview shows them.
        void XlsToPreviewLines(const XlsSheet& sheet, std::vector<std::string>& lines) {
            std::map<int, std::vector<std::string>> rows;
            for (const XlsCell& cell : sheet.cells) {
                if (cell.col < 0 || static_cast<size_t>(cell.col) >= kPreviewMaxColumns) continue;
                std::string text = XlsCellText(cell);
                if (text.empty()) continue;
                std::vector<std::string>& row = rows[cell.row];
                if (row.size() <= static_cast<size_t>(cell.col)) row.resize(cell.col + 1);
                row[static_cast<size_t>(cell.col)] = std::move(text);
            }
            for (const auto& entry : rows) {
                if (lines.size() >= kPreviewMaxLines) break;
                std::string joined;
                for (size_t i = 0; i < entry.second.size(); ++i) {
                    if (i) joined.push_back('\t');
                    joined += entry.second[i];
                }
                AppendPreviewLine(lines, joined, true);
            }
        }

        // CSV / TSV: the separator becomes a tab so the drawing code lays the
        // values out as cells. Quoted fields keep their separators.
        void DelimitedToPreviewLines(const std::string& text, char separator,
                                     std::vector<std::string>& lines) {
            size_t pos = 0;
            while (pos <= text.size() && lines.size() < kPreviewMaxLines) {
                size_t nl = text.find('\n', pos);
                const std::string row = text.substr(
                        pos, nl == std::string::npos ? std::string::npos : nl - pos);
                std::string cells;
                bool quoted = false;
                size_t columns = 1;
                for (char ch : row) {
                    if (ch == '"') { quoted = !quoted; continue; }
                    if (ch == separator && !quoted) {
                        if (++columns > kPreviewMaxColumns) break;
                        cells.push_back('\t');
                        continue;
                    }
                    cells.push_back(ch);
                }
                AppendPreviewLine(lines, cells, true);
                if (nl == std::string::npos) break;
                pos = nl + 1;
            }
        }

        // A rich document's blocks as preview lines: a line per paragraph,
        // a table's rows as tab-separated cells.
        void RichBlocksToPreviewLines(const UCRichDocument& doc,
                                      std::vector<std::string>& lines) {
            for (const RichDocBlock& block : doc.blocks) {
                if (lines.size() >= kPreviewMaxLines) break;
                std::string text;
                for (const RichTextRun& run : block.runs) {
                    if (run.lineBreakBefore && !text.empty()) text.push_back(' ');
                    text += run.text;
                    if (text.size() > kPreviewLineChars) break;
                }
                if (text.empty() && !block.tableRows.empty()) {
                    for (const RichTableRow& row : block.tableRows) {
                        if (lines.size() >= kPreviewMaxLines) break;
                        std::string joined;
                        size_t column = 0;
                        for (const RichTableCell& cell : row.cells) {
                            if (++column > kPreviewMaxColumns) break;
                            if (column > 1) joined.push_back('\t');
                            for (const RichTextRun& run : cell.runs) joined += run.text;
                        }
                        AppendPreviewLine(lines, joined, true);
                    }
                    continue;
                }
                AppendPreviewLine(lines, text);
            }
        }

        // Fills `lines` (and `tabular`) with the start of the file's content.
        // False when this build cannot read the format — the entry then keeps
        // its type glyph instead of showing an empty page.
        bool ExtractTextPreview(const std::string& path,
                                std::vector<std::string>& lines, bool& tabular) {
            const std::string ext = LowerExtension(path);
            tabular = false;

            if (ext == "csv" || ext == "tsv") {
                tabular = true;
                DelimitedToPreviewLines(ReadFileHead(path, kPreviewReadBytes),
                                        ext == "tsv" ? '\t' : ',', lines);
                return true;
            }
            if (ext == "xls") {
                // What the name holds decides the reader: a real binary
                // workbook, or the HTML, Excel 2003 XML, renamed .xlsx or
                // delimited text that applications also save as .xls.
                const XlsFileKind kind = DetectXlsFileKind(path);
                if (kind == XlsFileKind::Missing || kind == XlsFileKind::Unknown) return false;
                tabular = true;
                if (kind == XlsFileKind::Text) {
                    std::string head = ReadFileHead(path, kPreviewReadBytes);
                    const bool utf16 = head.size() >= 2 &&
                                       ((static_cast<unsigned char>(head[0]) == 0xFF &&
                                         static_cast<unsigned char>(head[1]) == 0xFE) ||
                                        (static_cast<unsigned char>(head[0]) == 0xFE &&
                                         static_cast<unsigned char>(head[1]) == 0xFF));
                    if (utf16) {
                        // UTF-16 (Excel's "Unicode Text"): its NULs end the
                        // head at once, so read and decode it raw.
                        std::string raw(kPreviewReadBytes, '\0');
                        if (std::FILE* f = OpenFileUtf8(path, "rb")) {
                            raw.resize(std::fread(raw.data(), 1, raw.size(), f));
                            std::fclose(f);
                        } else {
                            raw.clear();
                        }
                        const bool bigEndian = raw.size() >= 2 &&
                                               static_cast<unsigned char>(raw[0]) == 0xFE;
                        head = CSVDecodeToUtf8(raw, bigEndian ? CSVImportOptions::Encoding::UTF16BE
                                                              : CSVImportOptions::Encoding::UTF16LE);
                    }
                    const std::string firstLine = head.substr(0, head.find('\n'));
                    const auto count = [&](char c) {
                        return std::count(firstLine.begin(), firstLine.end(), c);
                    };
                    const char separator = count('\t') ? '\t'
                                         : count(';') > count(',') ? ';' : ',';
                    DelimitedToPreviewLines(head, separator, lines);
                    return true;
                }
                if (kind == XlsFileKind::OpenXml) {
                    UCZipPackageReader zip;
                    if (!zip.Open(path)) return false;
                    XlsxToPreviewLines(zip, lines);
                    return true;
                }
                // A binary workbook is read whole - its first sheet follows
                // the workbook's string table and formats - so a very large
                // one keeps its glyph rather than stall a preview worker.
                std::error_code sizeError;
                const auto size = fs::file_size(PathFromUtf8(path), sizeError);
                if (sizeError || size > kXlsPreviewMaxBytes) return false;
                XlsReadOptions options;
                options.maxSheets = 1;
                options.maxRows = static_cast<int>(kPreviewMaxLines) * 4;
                options.maxColumns = static_cast<int>(kPreviewMaxColumns);
                options.translateFormulas = false;
                XlsWorkbook workbook;
                std::string error;
                if (!ReadXlsWorkbook(path, workbook, error, options) || workbook.sheets.empty())
                    return false;
                XlsToPreviewLines(workbook.sheets.front(), lines);
                return true;
            }
            if (ext == "ods" || ext == "xlsx") {
                UCZipPackageReader zip;
                if (!zip.Open(path)) return false;
                tabular = true;
                if (ext == "ods") {
                    // A password-protected .ods keeps its type glyph: its
                    // content.xml is ciphertext, and the preview has no
                    // password to ask for.
                    if (IsEncryptedOdfPackage(zip)) return false;
                    std::string contentXml;
                    if (!zip.ReadEntry("content.xml", contentXml)) return false;
                    OdsToPreviewLines(contentXml, lines);
                } else {
                    XlsxToPreviewLines(zip, lines);
                }
                return true;
            }
            // Word-processing documents and PowerPoint decks (and any other
            // format a preview provider reads): its text as a rich document,
            // laid out as lines here - a .tex shows its title and sections, a
            // deck each slide's title and bullets. A document the provider
            // cannot read (a password-protected .docx) keeps the type glyph.
            if (CanReadPreviewDocument(ext)) {
                UCRichDocument doc;
                if (!ReadPreviewDocument(path, doc)) return false;
                RichBlocksToPreviewLines(doc, lines);
                return true;
            }
            if (ext == "html" || ext == "htm") {
                // The page as a browser lays it out: a line per paragraph,
                // list item or table row, its cells a tab apart, the head,
                // scripts and hidden text left out.
                SplitPreviewLines(HTML::ExtractPlainText(ReadFileHead(path, kPreviewReadBytes),
                                                         HTML::PlainTextLayout::Lines),
                                  lines);
                return true;
            }
            if (ext == "rtf") {
                RtfToPreviewLines(ReadFileHead(path, kPreviewReadBytes), lines);
                return true;
            }
            // Everything else in the Text / Docs kinds is plain text already
            // (txt, log, json, xml, yaml, markdown, LaTeX, source code, ...).
            // The container formats no reader here unpacks are refused rather
            // than read as text: their head is a few bytes of ZIP or record
            // magic before the first NUL, which would draw a "page" holding
            // "PK" instead of leaving the honest type glyph.
            if (!TextPreviewReadable(ext)) return false;
            const std::string head = ReadFileHead(path, kPreviewReadBytes);
            if (head.empty()) return false;
            SplitPreviewLines(head, lines);
            return true;
        }

        // A page of a text document's first lines, as a picture - what a
        // tile draws for Text / Docs / Spreadsheets, rasterized so a caller
        // that wants a picture (the desktop's Sticker board) gets one: a
        // white portrait page in the box, the lines in a small font.
        std::shared_ptr<UCPixmap> RenderTextPagePixmap(const std::string& path, int width, int height,
                                                       float scale) {
            std::vector<std::string> previewLines;
            bool tabular = false;
            if (!ExtractTextPreview(path, previewLines, tabular) || previewLines.empty()) return nullptr;
            const float s = std::max(1.0f, scale);
            const int pw = std::max(16, static_cast<int>(std::lround(width * s)));
            const int ph = std::max(16, static_cast<int>(std::lround(height * s)));
            auto pixmap = std::make_shared<UCPixmap>();
            if (!pixmap->Init(pw, ph)) return nullptr;
            std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(pw, ph), nullptr);
            if (!ctx) return nullptr;
            ctx->Clear(Colors::Transparent);
            // A page three quarters as wide as it is tall, centred.
            const double pageH = ph - 2.0;
            const double pageW = std::min(static_cast<double>(pw) - 2.0, pageH * 0.75);
            const Rect2Dd page((pw - pageW) / 2.0, 1.0, pageW, pageH);
            ctx->DrawFilledRectangle(page, Colors::White, 1.0f, Color(170, 170, 170, 255));
            const double margin = std::max(2.0, pageW * 0.08);
            const double fontSize = std::max(4.0, pageH / 16.0);
            const double lineHeight = fontSize * 1.3;
            ctx->ClipRect(Rect2Dd(page.x + margin, page.y + margin, page.width - 2 * margin,
                                  page.height - 2 * margin));
            ctx->SetFontSize(fontSize);
            ctx->SetTextPaint(Color(60, 60, 60, 255));
            double y = page.y + margin;
            for (const std::string& line : previewLines) {
                if (y + lineHeight > page.y + page.height - margin) break;
                if (!line.empty()) ctx->DrawText(line, Point2Dd(page.x + margin, y));
                y += lineHeight;
            }
            ctx->ClearClipRect();
            ctx->FlushToSurface(pixmap->GetSurface(), Point2Dd(0, 0));
            pixmap->MarkDirty();
            return pixmap;
        }

        // A file's content as a picture `w` x `h` (logical pixels at `scale`):
        // the switch the thumbnail workers run, shared with
        // RenderFileThumbnail. With `textPages`, a text document gets a page
        // of its first lines; the Filer's own tiles draw those as text.
        std::shared_ptr<UCPixmap> DecodeContentThumbnail(const std::string& path, int w, int h,
                                                         ImageFitMode fit, float scale, bool textPages) {
            std::shared_ptr<UCPixmap> pm;
            switch (PreviewTypeForPath(path)) {
                case FilerPreviewType::Videos: {
                    // Poster frame of a video, from the video provider (may
                    // block for a few seconds on a cold file — that is exactly
                    // what these workers are for).
                    FileThumbnailRequest request;
                    request.width = w;
                    request.height = h;
                    request.fit = fit;
                    request.scale = scale;
                    pm = RenderFileThumbnailFromProvider(path, request);
                    break;
                }
                case FilerPreviewType::PDF:
                    pm = RenderPdfPreviewPixmap(path, w, h, scale);
                    break;
                case FilerPreviewType::Models3D:
                    pm = RenderModelPreviewPixmap(path, w, h, scale);
                    break;
                case FilerPreviewType::Fonts:
                    pm = RenderFontSpecimenPixmap(path, w, h, scale);
                    break;
                // A book shows its cover, a word-processing document its
                // first page. (The Filer's workers see a document only when
                // ThumbSourceFor asked for its picture; its tiles draw the
                // other documents' text themselves.) A document whose page
                // cannot be drawn falls back to the page of its text, which
                // a book - no text reader - does not have.
                case FilerPreviewType::Docs: {
                    const bool picture = DocumentPictureReadable(LowerExtension(path));
                    if (picture) pm = RenderDocumentPicturePixmap(path, w, h, fit, scale);
                    if (!pm && (picture || textPages)) pm = RenderTextPagePixmap(path, w, h, scale);
                    break;
                }
                case FilerPreviewType::Text:
                case FilerPreviewType::Spreadsheets:
                    if (textPages) pm = RenderTextPagePixmap(path, w, h, scale);
                    break;
                case FilerPreviewType::VectorGraphics: {
                    // The image pipeline first (svg/svgz, and eps/ps on a
                    // libvips build with a PostScript loader); a format it
                    // does not rasterize - or one it fails on - falls back to
                    // the preview bitmap the document carries.
                    const std::string ext = LowerExtension(path);
                    if (ImagePipelineLoadsExtension(ext)) {
                        auto img = UCImage::GetFresh(path);
                        if (img && img->GetWidth() > 0 && img->GetHeight() > 0)
                            pm = img->GetPixmap(w, h, fit, scale);
                    }
                    // The preview the document carries (Xara, CorelDRAW,
                    // OpenDocument drawings, PostScript): the authoring
                    // program's own picture of the drawing, which is what the
                    // drawing really looks like. Xara's is a JPEG of about
                    // 512 px, enough for any tile.
                    if (!pm && FormatCarriesEmbeddedPreview(ext)) {
                        pm = RenderEmbeddedPreviewPixmap(path, w, h,
                                                         fit, scale);
                    }
                    // The drawing itself, where a registered Vector plugin
                    // reads the format and the file has no preview of its
                    // own (DXF, DWG, EMF, WMF, a document saved without one).
                    // It came first once, and drew what the converter makes
                    // of the file: a Xara drawing lost its text and shading,
                    // a CorelDRAW line drawing came out as a black block.
                    if (!pm && CanPreviewVectorExtension(path)) {
                        pm = RenderVectorDrawingPixmap(path, w, h,
                                                       scale);
                    }
                    // PDF-compatible Illustrator files (CS2 and newer) carry
                    // no EPS preview but are a PDF from the first byte, so
                    // the page renderer draws them like any document.
                    if (!pm && PdfPreviewAvailable() &&
                        FileStartsWithPdfSignature(path)) {
                        pm = RenderPdfPreviewPixmap(path, w, h,
                                                    scale);
                    }
                    break;
                }
                default: {
                    const std::string ext = LowerExtension(path);
                    if (ImagePipelineLoadsExtension(ext) || !FormatCarriesEmbeddedPreview(ext)) {
                        auto img = UCImage::GetFresh(path);
                        if (img && img->GetWidth() > 0 && img->GetHeight() > 0) {
                            pm = img->GetPixmap(w, h, fit, scale);
                        }
                    }
                    // A layered image (*.ucd): the thumbnail it carries.
                    if (!pm && FormatCarriesEmbeddedPreview(ext)) {
                        pm = RenderEmbeddedPreviewPixmap(path, w, h,
                                                         fit, scale);
                    }
                    break;
                }
            }
            return pm;
        }

        bool IsBrowsableArchiveExt(const std::string& ext) {
            static const char* exts[] = {"zip", "7z", "rar", "tar", "gz", "tgz",
                                         "bz2", "xz", "zst", "jar"};
            for (const char* e : exts) if (ext == e) return true;
            return false;
        }

        // The context menu's entries, in the reader's language. The public
        // *Label functions (PreviewTypeLabel, ExtensionBadgeLabel,
        // FileIconStyleLabel) stay English: tests and applications use them
        // as names and identifiers; a preview kind's translated name is the
        // public PreviewTypeText, which an application's settings share.
        std::string SortFieldMenuText(FilerSortField f) {
            switch (f) {
                case FilerSortField::Name:         return Tr("Name");
                case FilerSortField::Size:         return Tr("Size");
                case FilerSortField::Type:         return Tr("Type");
                case FilerSortField::ModifiedDate: return Tr("Modified");
                case FilerSortField::CreatedDate:  return Tr("Created");
            }
            return std::string();
        }

        std::string ViewTypeMenuText(FilerViewType v) {
            switch (v) {
                case FilerViewType::Details:             return Tr("Details");
                case FilerViewType::List:                return Tr("List");
                case FilerViewType::ThumbnailsSmall:     return Tr("Thumbnails, small");
                case FilerViewType::ThumbnailsMedium:    return Tr("Thumbnails, medium");
                case FilerViewType::ThumbnailsBig:       return Tr("Thumbnails, big");
                case FilerViewType::ThumbnailsMaximized: return Tr("Thumbnails, maximized");
                case FilerViewType::BarSize:             return Tr("Bar size");
                case FilerViewType::TreeMap:             return Tr("Treemap");
                case FilerViewType::GourceTree:          return Tr("Force-directed tree");
                case FilerViewType::View3D:              return Tr("3D");
            }
            return std::string();
        }

        std::string ExtensionBadgeMenuText(FilerExtensionBadge badge) {
            switch (badge) {
                case FilerExtensionBadge::Bar:  return TrC("file extension tag", "Bar");
                case FilerExtensionBadge::Icon: return Tr("Icon");
                default:                        return Tr("None");
            }
        }

        std::string FileIconStyleMenuText(FilerFileIconStyle style) {
            switch (style) {
                case FilerFileIconStyle::HostOperatingSystem: return Tr("Host OS icons");
                default:                                      return Tr("UltraFiler simple");
            }
        }

        // The icon of a context-menu entry: a file of media/icons/menu/, drawn
        // for a menu - dark strokes on its light background, one set so the
        // entries read as one menu.
        std::string MenuIconPath(const char* fileName) {
            return NormalizePath(GetResourcesDir() + "media/icons/menu/" + fileName);
        }

        // Display > Type's entries carry the glyphs UltraFiler's view selector
        // shows (media/icons/view-*.svg), so a layout has the same picture in
        // the menu and in the toolbar.
        std::string ViewTypeIconPath(FilerViewType v) {
            const char* file = "view-details.svg";
            switch (v) {
                case FilerViewType::Details:             file = "view-details.svg"; break;
                case FilerViewType::List:                file = "view-list.svg"; break;
                case FilerViewType::ThumbnailsSmall:     file = "view-icons-small.svg"; break;
                case FilerViewType::ThumbnailsMedium:    file = "view-icons-medium.svg"; break;
                case FilerViewType::ThumbnailsBig:       file = "view-icons-large.svg"; break;
                case FilerViewType::ThumbnailsMaximized: file = "view-icons-xlarge.svg"; break;
                case FilerViewType::BarSize:             file = "view-size-bars.svg"; break;
                case FilerViewType::TreeMap:             file = "view-treemap.svg"; break;
                case FilerViewType::GourceTree:          file = "view-force-tree.svg"; break;
                case FilerViewType::View3D:              file = "view-3d.svg"; break;
            }
            return NormalizePath(GetResourcesDir() + "media/icons/" + file);
        }

        std::string FormatDuration(double seconds) {
            if (seconds < 0) return "";
            long total = std::lround(seconds);
            long h = total / 3600, m = (total % 3600) / 60, s = total % 60;
            char buf[32];
            // Append the largest applicable unit: seconds ("34 s"),
            // minutes ("3:45 min") or hours ("2:32:20 h").
            if (h > 0)         snprintf(buf, sizeof(buf), "%ld:%02ld:%02ld h", h, m, s);
            else if (m > 0)    snprintf(buf, sizeof(buf), "%ld:%02ld min", m, s);
            else               snprintf(buf, sizeof(buf), "%ld s", s);
            return buf;
        }

        // ===== LIGHTWEIGHT FILE-HEADER PROBES (selection info bar) =====
        // Parse just the container headers so describing a selection never
        // decodes an image or plays a media file. Every probe reads a bounded
        // number of bytes and fails soft — the info bar simply omits the
        // detail it could not determine.

        uint16_t U16LE(const unsigned char* p) { return uint16_t(p[0] | (p[1] << 8)); }
        uint32_t U24LE(const unsigned char* p) {
            return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16);
        }
        uint32_t U32LE(const unsigned char* p) {
            return uint32_t(p[0]) | (uint32_t(p[1]) << 8)
                 | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
        }
        uint64_t U64LE(const unsigned char* p) {
            return uint64_t(U32LE(p)) | (uint64_t(U32LE(p + 4)) << 32);
        }
        uint16_t U16BE(const unsigned char* p) { return uint16_t((p[0] << 8) | p[1]); }
        uint32_t U24BE(const unsigned char* p) {
            return (uint32_t(p[0]) << 16) | (uint32_t(p[1]) << 8) | p[2];
        }
        uint32_t U32BE(const unsigned char* p) {
            return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16)
                 | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
        }

        std::vector<unsigned char> ReadFileBytes(std::ifstream& f, uint64_t offset,
                                                 size_t count) {
            std::vector<unsigned char> out(count);
            f.clear();
            f.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
            f.read(reinterpret_cast<char*>(out.data()),
                   static_cast<std::streamsize>(count));
            out.resize(static_cast<size_t>(std::max<std::streamsize>(0, f.gcount())));
            return out;
        }

        // --- Bitmap dimensions (PNG / GIF / BMP / QOI / WebP / ICO / JPEG / TIFF) ---
        bool ProbeImageDimensions(const std::string& path, int& w, int& h) {
            w = h = 0;
            std::ifstream f(PathFromUtf8(path), std::ios::binary);
            if (!f) return false;
            auto head = ReadFileBytes(f, 0, 64);
            if (head.size() < 16) return false;
            const unsigned char* p = head.data();

            static const unsigned char pngSig[8] =
                {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
            if (head.size() >= 24 && std::memcmp(p, pngSig, 8) == 0) {
                w = int(U32BE(p + 16)); h = int(U32BE(p + 20));
                return w > 0 && h > 0;
            }
            if (std::memcmp(p, "GIF8", 4) == 0) {
                w = U16LE(p + 6); h = U16LE(p + 8);
                return w > 0 && h > 0;
            }
            if (head.size() >= 26 && p[0] == 'B' && p[1] == 'M') {
                w = int(int32_t(U32LE(p + 18)));
                h = std::abs(int(int32_t(U32LE(p + 22))));
                return w > 0 && h > 0;
            }
            if (std::memcmp(p, "qoif", 4) == 0) {
                w = int(U32BE(p + 4)); h = int(U32BE(p + 8));
                return w > 0 && h > 0;
            }
            if (head.size() >= 30 && std::memcmp(p, "RIFF", 4) == 0 &&
                std::memcmp(p + 8, "WEBP", 4) == 0) {
                if (std::memcmp(p + 12, "VP8X", 4) == 0) {
                    w = int(U24LE(p + 24)) + 1; h = int(U24LE(p + 27)) + 1;
                    return true;
                }
                if (std::memcmp(p + 12, "VP8L", 4) == 0 && p[20] == 0x2F) {
                    uint32_t bits = U32LE(p + 21);
                    w = int(bits & 0x3FFF) + 1; h = int((bits >> 14) & 0x3FFF) + 1;
                    return true;
                }
                if (std::memcmp(p + 12, "VP8 ", 4) == 0 &&
                    p[23] == 0x9D && p[24] == 0x01 && p[25] == 0x2A) {
                    w = U16LE(p + 26) & 0x3FFF; h = U16LE(p + 28) & 0x3FFF;
                    return w > 0 && h > 0;
                }
                return false;
            }
            if (p[0] == 0 && p[1] == 0 && (p[2] == 1 || p[2] == 2) && p[3] == 0 &&
                U16LE(p + 4) > 0) {   // ICO / CUR, first directory entry
                w = p[6] ? p[6] : 256; h = p[7] ? p[7] : 256;
                return true;
            }
            if (p[0] == 0xFF && p[1] == 0xD8) {   // JPEG: walk to the first SOF
                uint64_t pos = 2;
                for (int i = 0; i < 256; ++i) {
                    auto m = ReadFileBytes(f, pos, 4);
                    if (m.size() < 4 || m[0] != 0xFF) return false;
                    unsigned char marker = m[1];
                    if (marker == 0xFF) { ++pos; continue; }   // fill byte
                    if (marker == 0xD8 || marker == 0x01 ||
                        (marker >= 0xD0 && marker <= 0xD7)) { pos += 2; continue; }
                    if (marker == 0xD9 || marker == 0xDA) return false;   // EOI / SOS
                    uint32_t len = U16BE(m.data() + 2);
                    if (len < 2) return false;
                    bool sof = (marker >= 0xC0 && marker <= 0xCF &&
                                marker != 0xC4 && marker != 0xC8 && marker != 0xCC);
                    if (sof) {
                        auto d = ReadFileBytes(f, pos + 4, 5);
                        if (d.size() < 5) return false;
                        h = U16BE(d.data() + 1); w = U16BE(d.data() + 3);
                        return w > 0 && h > 0;
                    }
                    pos += 2 + len;
                }
                return false;
            }
            bool tiffLE = std::memcmp(p, "II\x2A\x00", 4) == 0;
            bool tiffBE = std::memcmp(p, "MM\x00\x2A", 4) == 0;
            if (tiffLE || tiffBE) {
                auto rd16 = [tiffLE](const unsigned char* q) {
                    return tiffLE ? U16LE(q) : U16BE(q);
                };
                auto rd32 = [tiffLE](const unsigned char* q) {
                    return tiffLE ? U32LE(q) : U32BE(q);
                };
                uint32_t ifd = rd32(p + 4);
                auto cnt = ReadFileBytes(f, ifd, 2);
                if (cnt.size() < 2) return false;
                uint32_t n = rd16(cnt.data());
                if (n == 0 || n > 512) return false;
                auto dir = ReadFileBytes(f, ifd + 2, size_t(n) * 12);
                if (dir.size() < size_t(n) * 12) return false;
                for (uint32_t i = 0; i < n; ++i) {
                    const unsigned char* e = dir.data() + i * 12;
                    uint16_t tag = rd16(e), type = rd16(e + 2);
                    uint32_t val = (type == 3) ? rd16(e + 8) : rd32(e + 8);
                    if (tag == 256) w = int(val);
                    else if (tag == 257) h = int(val);
                }
                return w > 0 && h > 0;
            }
            return false;
        }

        // --- Audio / video duration + codec ---
        struct FilerMediaProbe {
            double seconds = -1.0;
            std::string size;     // a film's picture, "1920 × 1080"; empty for a sound
            std::string codec;
        };

        bool ProbeWav(std::ifstream& f, uint64_t fileSize, FilerMediaProbe& out) {
            auto head = ReadFileBytes(f, 0, 12);
            if (head.size() < 12 || std::memcmp(head.data(), "RIFF", 4) != 0 ||
                std::memcmp(head.data() + 8, "WAVE", 4) != 0) return false;
            uint64_t pos = 12;
            uint16_t fmtTag = 0;
            uint32_t byteRate = 0;
            uint64_t dataSize = 0;
            for (int i = 0; i < 64 && pos + 8 <= fileSize; ++i) {
                auto ch = ReadFileBytes(f, pos, 8);
                if (ch.size() < 8) break;
                uint32_t sz = U32LE(ch.data() + 4);
                if (std::memcmp(ch.data(), "fmt ", 4) == 0) {
                    auto fmt = ReadFileBytes(f, pos + 8, std::min<uint32_t>(sz, 16));
                    if (fmt.size() >= 16) {
                        fmtTag = U16LE(fmt.data());
                        byteRate = U32LE(fmt.data() + 8);
                    }
                } else if (std::memcmp(ch.data(), "data", 4) == 0) {
                    dataSize = (sz == 0 || sz == 0xFFFFFFFFu)
                            ? (fileSize > pos + 8 ? fileSize - pos - 8 : 0) : sz;
                }
                pos += 8 + uint64_t(sz) + (sz & 1);
            }
            if (byteRate && dataSize) out.seconds = double(dataSize) / byteRate;
            switch (fmtTag) {
                case 0x01:   out.codec = "PCM"; break;
                case 0x03:   out.codec = "PCM Float"; break;
                case 0x06:   out.codec = "A-law"; break;
                case 0x07:   out.codec = "µ-law"; break;
                case 0x55:   out.codec = "MP3"; break;
                case 0xFFFE: out.codec = "PCM"; break;
                default:     out.codec = fmtTag ? "WAV" : ""; break;
            }
            return out.seconds >= 0 || !out.codec.empty();
        }

        bool ProbeFlac(std::ifstream& f, FilerMediaProbe& out) {
            auto head = ReadFileBytes(f, 0, 4);
            if (head.size() < 4 || std::memcmp(head.data(), "fLaC", 4) != 0)
                return false;
            uint64_t pos = 4;
            for (int i = 0; i < 64; ++i) {
                auto bh = ReadFileBytes(f, pos, 4);
                if (bh.size() < 4) break;
                bool last = (bh[0] & 0x80) != 0;
                int type = bh[0] & 0x7F;
                uint32_t sz = U24BE(bh.data() + 1);
                if (type == 0 && sz >= 18) {   // STREAMINFO
                    auto d = ReadFileBytes(f, pos + 4, 18);
                    if (d.size() >= 18) {
                        uint32_t sr = (uint32_t(d[10]) << 12)
                                    | (uint32_t(d[11]) << 4) | (d[12] >> 4);
                        uint64_t samples = (uint64_t(d[13] & 0x0F) << 32)
                                         | U32BE(d.data() + 14);
                        if (sr && samples) out.seconds = double(samples) / sr;
                    }
                }
                pos += 4 + uint64_t(sz);
                if (last) break;
            }
            out.codec = "FLAC";
            return true;
        }

        bool ProbeMp3(std::ifstream& f, uint64_t fileSize, FilerMediaProbe& out) {
            uint64_t off = 0;
            auto id3 = ReadFileBytes(f, 0, 10);
            if (id3.size() >= 10 && std::memcmp(id3.data(), "ID3", 3) == 0) {
                off = 10 + ((uint32_t(id3[6] & 0x7F) << 21)
                          | (uint32_t(id3[7] & 0x7F) << 14)
                          | (uint32_t(id3[8] & 0x7F) << 7) | (id3[9] & 0x7F));
            }
            auto buf = ReadFileBytes(f, off, 16384);
            static const int kBitrateV1L3[16] =
                {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};
            static const int kBitrateV2L3[16] =
                {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};
            static const int kRateV1[4] = {44100, 48000, 32000, 0};
            for (size_t i = 0; i + 4 <= buf.size(); ++i) {
                if (buf[i] != 0xFF || (buf[i + 1] & 0xE0) != 0xE0) continue;
                int verBits = (buf[i + 1] >> 3) & 3;     // 0 = 2.5, 2 = 2, 3 = 1
                int layerBits = (buf[i + 1] >> 1) & 3;   // 1 = Layer III
                if (verBits == 1 || layerBits != 1) continue;
                int brIdx = buf[i + 2] >> 4;
                int srIdx = (buf[i + 2] >> 2) & 3;
                if (brIdx == 0 || brIdx == 15 || srIdx == 3) continue;
                bool v1 = (verBits == 3);
                int sr = kRateV1[srIdx];
                if (verBits == 2) sr /= 2;
                else if (verBits == 0) sr /= 4;
                int bitrate = (v1 ? kBitrateV1L3 : kBitrateV2L3)[brIdx] * 1000;
                if (!sr || !bitrate) continue;
                int spf = v1 ? 1152 : 576;   // samples per frame, Layer III
                bool mono = ((buf[i + 3] >> 6) & 3) == 3;
                size_t xing = i + 4 + (v1 ? (mono ? 17 : 32) : (mono ? 9 : 17));
                uint32_t frames = 0;
                if (xing + 12 <= buf.size() &&
                    (std::memcmp(&buf[xing], "Xing", 4) == 0 ||
                     std::memcmp(&buf[xing], "Info", 4) == 0)) {
                    if (U32BE(&buf[xing + 4]) & 1) frames = U32BE(&buf[xing + 8]);
                } else if (i + 4 + 32 + 18 <= buf.size() &&
                           std::memcmp(&buf[i + 4 + 32], "VBRI", 4) == 0) {
                    frames = U32BE(&buf[i + 4 + 32 + 14]);
                }
                if (frames) out.seconds = double(frames) * spf / sr;
                else if (fileSize > off + i)
                    out.seconds = double(fileSize - off - i) * 8.0 / bitrate;
                out.codec = "MP3";
                return true;
            }
            return false;
        }

        bool ProbeOgg(std::ifstream& f, uint64_t fileSize, FilerMediaProbe& out) {
            auto b = ReadFileBytes(f, 0, 512);
            if (b.size() < 28 || std::memcmp(b.data(), "OggS", 4) != 0) return false;
            size_t pk = 27 + b[26];   // first packet, after the segment table
            uint32_t rate = 0;
            if (pk + 8 <= b.size()) {
                if (std::memcmp(&b[pk], "\x01vorbis", 7) == 0) {
                    out.codec = "Vorbis";
                    if (pk + 16 <= b.size()) rate = U32LE(&b[pk + 12]);
                } else if (std::memcmp(&b[pk], "OpusHead", 8) == 0) {
                    out.codec = "Opus";
                    rate = 48000;   // Opus granules always run at 48 kHz
                } else if (std::memcmp(&b[pk], "\x80theora", 7) == 0) {
                    out.codec = "Theora";
                } else if (std::memcmp(&b[pk], "\x7f""FLAC", 5) == 0) {
                    out.codec = "FLAC";
                } else {
                    out.codec = "OGG";
                }
            }
            if (rate) {
                // Duration = granule position of the last page.
                size_t tailLen = size_t(std::min<uint64_t>(fileSize, 65536));
                auto tail = ReadFileBytes(f, fileSize - tailLen, tailLen);
                if (tail.size() >= 27) {
                    for (size_t i = tail.size() - 27;; --i) {
                        if (std::memcmp(&tail[i], "OggS", 4) == 0) {
                            uint64_t granule = U64LE(&tail[i + 6]);
                            if (granule && granule != ~0ull)
                                out.seconds = double(granule) / rate;
                            break;
                        }
                        if (i == 0) break;
                    }
                }
            }
            return !out.codec.empty();
        }

        bool ProbeAsf(std::ifstream& f, FilerMediaProbe& out) {
            static const unsigned char kAsfHeader[16] =
                {0x30, 0x26, 0xB2, 0x75, 0x8E, 0x66, 0xCF, 0x11,
                 0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C};
            static const unsigned char kFileProps[16] =
                {0xA1, 0xDC, 0xAB, 0x8C, 0x47, 0xA9, 0xCF, 0x11,
                 0x8E, 0xE4, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65};
            auto b = ReadFileBytes(f, 0, 65536);
            if (b.size() < 30 || std::memcmp(b.data(), kAsfHeader, 16) != 0)
                return false;
            size_t pos = 30;
            for (int i = 0; i < 64 && pos + 24 <= b.size(); ++i) {
                uint64_t sz = U64LE(&b[pos + 16]);
                if (sz < 24) break;
                if (std::memcmp(&b[pos], kFileProps, 16) == 0 &&
                    pos + 24 + 64 <= b.size()) {
                    uint64_t play = U64LE(&b[pos + 24 + 40]);      // 100 ns units
                    uint64_t preroll = U64LE(&b[pos + 24 + 56]);   // ms
                    double s = double(play) / 1e7 - double(preroll) / 1000.0;
                    if (s > 0) out.seconds = s;
                    break;
                }
                if (sz > b.size() - pos) break;
                pos += size_t(sz);
            }
            out.codec = "WMV";
            return true;
        }

        bool ProbeMediaFile(const std::string& path, const std::string& ext,
                            FilerMediaProbe& out) {
            std::ifstream f(PathFromUtf8(path), std::ios::binary);
            if (!f) return false;
            f.seekg(0, std::ios::end);
            uint64_t fileSize = uint64_t(std::max<std::streamoff>(0, f.tellg()));
            if (fileSize < 16) return false;

            if (ext == "wav")  return ProbeWav(f, fileSize, out);
            if (ext == "flac") return ProbeFlac(f, out);
            if (ext == "mp3")  return ProbeMp3(f, fileSize, out);
            if (ext == "ogg" || ext == "oga" || ext == "opus")
                return ProbeOgg(f, fileSize, out);
            if (ext == "mp4" || ext == "m4a" || ext == "m4b" || ext == "m4v" ||
                ext == "mov" || ext == "3gp" || ext == "3g2" || ext == "avi" ||
                ext == "mkv" || ext == "webm" || ext == "mka") {
                // The containers the media viewer reads too (ReadVideoFileInfo,
                // UltraCanvasVideoFileInfo.h): one reader, so the list and the
                // viewer's Details never disagree about a file. A film says its
                // length, its picture size as shown (a phone's portrait clip
                // upright) and its codec; a sound its length and codec.
                VideoFileInfo info;
                if (!ReadVideoFileInfo(path, info)) return false;
                if (info.duration > 0) out.seconds = info.duration;
                if (info.hasVideo) {
                    int w = info.displayWidth > 0 ? info.displayWidth : info.width;
                    int h = info.displayHeight > 0 ? info.displayHeight : info.height;
                    if (info.rotation == 90 || info.rotation == 270) std::swap(w, h);
                    if (w > 0 && h > 0) out.size = std::to_string(w) + " \xC3\x97 " + std::to_string(h);
                    out.codec = info.videoCodec;
                } else {
                    out.codec = info.audioCodec;
                }
                return out.seconds >= 0 || !out.codec.empty() || !out.size.empty();
            }
            if (ext == "wmv" || ext == "asf" || ext == "wma") return ProbeAsf(f, out);
            return false;
        }
    }

    // ===== A FILE'S PICTURE, FOR ANYONE =====
    std::shared_ptr<UCPixmap> RenderFileThumbnail(const std::string& path, int width, int height, float scale) {
        if (path.empty() || width <= 0 || height <= 0) return nullptr;
        std::shared_ptr<UCPixmap> pixmap;
        try {
            pixmap = DecodeContentThumbnail(path, width, height, ImageFitMode::Contain, scale, /*textPages=*/true);
        } catch (const std::exception& e) {
            debugOutput << "RenderFileThumbnail: " << path << ": " << e.what() << std::endl;
            pixmap = nullptr;
        }
        return pixmap;
    }

    // ===== CONSTRUCTION =====
    UltraCanvasFilerWidget::UltraCanvasFilerWidget(const std::string& identifier,
                                                   float x, float y, float w, float h)
            : UltraCanvasContainer(identifier, x, y, w, h) {
        SetMouseCursor(UCMouseCursor::Default);
        SetBackgroundColor(style.backgroundColor);
        // The filer paints its own content; hide the container's child scrollbars.
        ContainerStyle cs = GetContainerStyle();
        cs.autoShowScrollbars = false;
        cs.forceShowVerticalScrollbar = false;
        cs.forceShowHorizontalScrollbar = false;
        SetContainerStyle(cs);
        BindScrollAnimators();
        EnsureDetailsColumnWidths();

        // Each kind names its new file as a whole, in the reader's language:
        // "New " + a translated label is not a name any language but English
        // builds that way.
        newDocumentTypes = {
            {Tr("Text"),        "txt", "", TrC("file name", "New text document")},
            {Tr("Doc"),         "odt", "", TrC("file name", "New document")},
            {Tr("Spreadsheet"), "ods", "", TrC("file name", "New spreadsheet")},
            {Tr("Bitmap"),      "png", "", TrC("file name", "New image")},
            {Tr("Vector"),      "svg", "", TrC("file name", "New drawing")},
            {Tr("Audio"),       "wav", "", TrC("file name", "New audio file")},
            {Tr("Video"),       "mp4", "", TrC("file name", "New video file")},
        };

        // Parse the OS association database on its background worker while
        // the first folder is still scanning, so the context menu's
        // "Open with >" is a cache read by the time it can be opened.
        FileAssociations::PrewarmAsync();
        ApplyThemeIfFollowing();
    }

    UltraCanvasFilerWidget::~UltraCanvasFilerWidget() {
        // Going down with its window (the program ends, the window closes):
        // a window releases its elements only after its own destructor has
        // run, and what is left of it must not be called. Ending a copy /
        // move / delete still running hid the busy pointer through it, and
        // the process died in the cursor code. The window has its elements
        // forget it first (ForgetDestroyedWindow); this covers a widget it
        // did not reach that way - held somewhere outside its element tree.
        // Either way every step below that reaches for the window - the busy
        // pointer, the compress dialog's key filter, the drag overlay - finds
        // none. A widget taken out of a window that stays had its pointer
        // cleared then.
        if (window && !UltraCanvasWindowBase::IsAlive(window)) window = nullptr;
        CancelPendingRename();      // the timer callback captures `this`
        StopListingPendingTicks();  // so does this one
        StopIconMenuFeedback();     // and this one
        // Detach the rename editor now: its callbacks capture `this`, and the
        // container teardown dropping its focus must not commit into a
        // half-destroyed widget.
        DestroyRenameInput(false);
        // Same for the compress dialog's name editor and its window key filter:
        // both hold callbacks bound to `this`.
        RemoveCompressKeyFilter();
        DestroyCompressNameInput();
        DestroyCompressButtons();
        if (dragMouseCaptured) {    // never leave the pointer grabbed
            if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
            dragMouseCaptured = false;
        }
        HideDragOverlay();          // its renderer captures `this`
        thumbAlive->store(false);   // neutralize queued cross-thread redraws
        StopThumbnailWorkers();
        StopHostIconWorker();
        StopFolderWatchTimer();     // its callback captures `this`
        folderWatcher.Stop();       // joins its thread; its callback too
        // Nothing reaches the host from here on: a background operation
        // ended by the widget going away is not news for its status bar, and
        // neither is what the stopped operation could not do - its errors
        // are flushed as it ends, and a host that went before its windows
        // (UltraFiler's own window object does) would be called after it
        // was gone. They go to the diagnostic output instead.
        onBackgroundProgress = nullptr;
        onError = nullptr;
        // A pack / unpack still running: ask it to stop, then wait for it. The
        // worker holds no widget state, but its thread must not outlive the
        // widget whose poll timer would report it.
        if (archiveJob) {
            archiveJob->cancelRequested.store(true);
            archiveJob->onFinished = nullptr;   // nothing left to refresh
            FinishArchiveJob();
        }
        // A copy / move / delete still running: ask it to stop and wait for
        // it. Unlike the archive worker this one walks the widget's own
        // queues, so it must be gone before they are.
        if (fileOp) {
            fileOp->onStretchDone = nullptr;   // nothing left to continue
            EndFileOperation();
        }
        pendingPaste.reset();
        pendingDelete.reset();
        StopFolderStatsWorker();
        StopFolderPrefetchWorker();
        StopFolderWatchWorker();
        // Programs started by Extract and Run outlive the widget. What has
        // ended is cleaned up now; a folder still in use stays, with its
        // marker naming the program, until a later sweep finds it free.
        if (archiveRunTimer != InvalidTimerId) {
            if (auto* app = UltraCanvasApplication::GetInstance())
                app->StopTimer(archiveRunTimer);
            archiveRunTimer = InvalidTimerId;
        }
        for (ArchiveRun& run : archiveRuns)
            if (!run.process || !run.process->IsRunning())
                RemoveArchiveRunFolder(run.folder);
        archiveRuns.clear();
    }

    // ===== RETIRING =====
    std::thread UltraCanvasFilerWidget::StartWorkerThread(std::function<void()> body) {
        std::shared_ptr<std::atomic<int>> live = liveWorkerThreads;
        live->fetch_add(1);
        return std::thread([live, body = std::move(body)]() {
            // Counted down however the body ends: a worker that let an
            // exception out ends the process anyway, but the count must not be
            // what keeps a retired widget alive until then.
            struct Done {
                std::shared_ptr<std::atomic<int>> live;
                ~Done() { live->fetch_sub(1); }
            } done{live};
            body();
        });
    }

    void UltraCanvasFilerWidget::RequestBackgroundStop() {
        // The destructor's teardown, minus every wait. Timers first: their
        // callbacks capture `this` and could start a worker again.
        CancelPendingRename();
        StopListingPendingTicks();
        StopIconMenuFeedback();
        StopFolderWatchTimer();
        thumbAlive->store(false);   // results still in flight redraw nothing
        {
            std::lock_guard<std::mutex> lk(thumbMutex);
            thumbShutdown = true;
            thumbQueue.clear();
            textQueue.clear();
            peekQueue.clear();
        }
        thumbCond.notify_all();
        {
            std::lock_guard<std::mutex> lk(hostIconMutex);
            hostIconShutdown = true;
            hostIconQueue.clear();
        }
        hostIconCond.notify_all();
        {
            std::lock_guard<std::mutex> lk(statsMutex);
            statsShutdown = true;
            statsQueue.clear();
            aspectQueue.clear();
            mediaQueue.clear();
            lockQueue.clear();
            lockHolderQueue.clear();
        }
        statsCond.notify_all();
        {
            std::lock_guard<std::mutex> lk(prefetchMutex);
            prefetchShutdown = true;
            prefetchQueue.clear();
        }
        prefetchCond.notify_all();
        {
            std::lock_guard<std::mutex> lk(folderWatchMutex);
            folderWatchShutdown = true;
            folderWatchPath.clear();
        }
        folderWatchCond.notify_all();
        // A copy / move / delete or a pack / unpack: stopped as their Cancel
        // stops them, with nothing left to continue or refresh afterwards.
        if (fileOp) {
            fileOp->onStretchDone = nullptr;
            fileOp->cancelled.store(true);
        }
        if (archiveJob) {
            archiveJob->onFinished = nullptr;
            archiveJob->cancelRequested.store(true);
        }
    }

    bool UltraCanvasFilerWidget::BackgroundStopped() const {
        return liveWorkerThreads->load() == 0;
    }

    // ===== FOLDER =====
    void UltraCanvasFilerWidget::SetPath(const std::string& folderPath) {
        currentPath = folderPath;
        fileListMode = false;
        fileListPaths.clear();
        // A new listing starts unfiltered: the name filter belonged to the
        // listing it was typed against.
        nameFilter.clear();
        filterAllEntries.clear();
        CancelScrollAnimations();   // the new folder starts at the top, at once
        scrollOffsetX = scrollOffsetY = 0;
        CloseRenameEditor();   // a refresh held for it is the scan below
        CancelPendingRename();
        ClearSelection();
        // A navigation may serve the listing straight from the prefetch cache.
        ScanFolder(true);
        if (onPathChanged) onPathChanged(currentPath);
    }

    void UltraCanvasFilerWidget::SetFileListEmptyMessage(const std::string& message) {
        if (fileListEmptyMessage == message) return;
        fileListEmptyMessage = message;
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::ShowFileList(const std::vector<std::string>& paths) {
        fileListMode = true;
        fileListPaths = paths;
        fileListEmptyMessage.clear();
        CancelScrollAnimations();
        scrollOffsetX = scrollOffsetY = 0;
        CloseRenameEditor();   // a refresh held for it is the scan below
        CancelPendingRename();
        ClearSelection();
        ScanFolder();
    }

    void UltraCanvasFilerWidget::AppendToFileList(const std::vector<std::string>& paths) {
        if (!fileListMode) { ShowFileList(paths); return; }
        if (paths.empty()) return;

        // Only the new paths are stat-ed, and what is already on screen is
        // left where it is: this runs once per batch of a search that is
        // still walking the tree, so re-scanning the whole list per batch
        // would cost O(n^2) stats and reset the scroll under the user.
        std::vector<FilerEntry> added;
        added.reserve(paths.size());
        for (const std::string& p : paths) {
            FilerEntry e;
            if (!StatEntryForPath(p, e)) continue;
            if (e.isHidden && !showHiddenFiles) continue;
            DecorateEntry(e);
            added.push_back(std::move(e));
        }
        fileListPaths.insert(fileListPaths.end(), paths.begin(), paths.end());
        ApplyFileTypeFilter(added);
        if (added.empty()) return;

        // The selection is held by index, and the sort below moves the
        // entries around - remember it by path and put it back afterwards.
        std::unordered_set<std::string> selectedPaths;
        for (size_t i : selection)
            if (i < entries.size()) selectedPaths.insert(entries[i].path);

        if (!nameFilter.empty()) {
            // A filtered display keeps the unfiltered list beside it so the
            // filter can be widened without a rescan - the new entries join
            // both, and only the matching ones become visible.
            filterAllEntries.insert(filterAllEntries.end(),
                                    added.begin(), added.end());
            for (FilerEntry& e : added)
                if (EntryMatchesNameFilter(e)) entries.push_back(std::move(e));
        } else {
            for (FilerEntry& e : added) entries.push_back(std::move(e));
        }

        effectiveSizesValid = false;
        SortEntries();

        std::vector<size_t> restored;
        for (size_t i = 0; i < entries.size(); ++i)
            if (selectedPaths.count(entries[i].path)) restored.push_back(i);
        const bool changed = restored.size() != selectedPaths.size();
        selection.swap(restored);
        if (changed) FireSelectionChanged();

        // Deliberately no scroll reset: the point of appending is that the
        // user can already work with the results while more arrive.
        if (nameTruncated.size() != entries.size())
            nameTruncated.assign(entries.size(), 0);
        InvalidateFilerLayout();
        UpdateFilterEmptyButton();
        RequestRedraw();
        if (onFolderRefreshed) onFolderRefreshed();
    }

    void UltraCanvasFilerWidget::SetFileListOrderPreserved(bool preserved) {
        if (preserveFileListOrder == preserved) return;
        preserveFileListOrder = preserved;
        // Turning it on has to restore the order the paths came in, which only
        // a rescan of fileListPaths can do (the entries have been sorted).
        if (fileListMode) Refresh();
    }

    void UltraCanvasFilerWidget::SetEntryFilter(std::function<bool(const FilerEntry&)> filter) {
        entryFilter = std::move(filter);
        if (!currentPath.empty() || fileListMode) Refresh();
    }

    void UltraCanvasFilerWidget::Refresh() {
        // A name being typed: the rescan would rebuild the entries under the
        // editor and close it, losing what was typed. Held until the rename
        // ends (RunRefreshHeldForRename).
        if (renamingIndex >= 0) {
            refreshHeldForRename = true;
            return;
        }
        CancelRename();
        CancelPendingRename();
        // The folder itself may be what changed: deleted from the other pane
        // or by another program. Listing a folder that is not there showed an
        // empty display with nowhere to go; the display moves up instead.
        if (MoveUpFromVanishedFolder()) return;
        ScanFolder();
    }

    unsigned long long UltraCanvasFilerWidget::FolderDevice(const std::string& path) {
#if defined(_WIN32) || defined(_WIN64)
        (void)path;
        return 0;
#else
        struct stat sb {};
        if (::stat(PathFromUtf8(path).c_str(), &sb) != 0) return 0;
        return static_cast<unsigned long long>(sb.st_dev);
#endif
    }

    bool UltraCanvasFilerWidget::MoveUpFromVanishedFolder() {
        // Only a folder the last scan saw as a real directory can have been
        // deleted from under the display: an archive interior, a remote
        // drive and a file list are not on the local disk to begin with.
        if (fileListMode || currentPath.empty() || currentPath != shownFolderSeenPath)
            return false;
        if (isRemotePath && isRemotePath(currentPath)) return false;

        fs::path shown = PathFromUtf8(currentPath).lexically_normal();
        if (!shown.has_filename() && shown.has_relative_path()) shown = shown.parent_path();
        std::error_code ec;
        // Gone, and nothing less: a folder Windows still lists as delete
        // pending, or one a network hiccup could not answer for, is left to
        // the next look.
        if (fs::symlink_status(shown, ec).type() != fs::file_type::not_found)
            return false;

        // The nearest folder above it that is still there. When none is -
        // not even the drive root - the volume went (a stick pulled out on
        // Windows, a share dropped), and the display waits for it.
        fs::path up = shown;
        for (;;) {
            if (!up.has_relative_path()) return false;   // the root itself is gone
            up = up.parent_path();
            std::error_code uec;
            if (fs::is_directory(up, uec)) break;
        }
        const std::string target = PathToUtf8(up);
        // On Linux and macOS a pulled stick's mount point vanishes with it,
        // and what is left above it is on another device: that too is a
        // volume gone, not a folder deleted, and is waited for.
        if (shownFolderDevice != 0) {
            const unsigned long long device = FolderDevice(target);
            if (device != 0 && device != shownFolderDevice) return false;
        }
        SetPath(target);
        return true;
    }

    // ===== NAME FILTER (filter-as-you-type) =====

    bool UltraCanvasFilerWidget::EntryMatchesNameFilter(const FilerEntry& e) const {
        if (nameFilter.empty()) return true;
        std::string needle = nameFilter;
        std::transform(needle.begin(), needle.end(), needle.begin(),
                       [](unsigned char c) { return std::tolower(c); });
        auto matches = [&needle](std::string value) {
            std::transform(value.begin(), value.end(), value.begin(),
                           [](unsigned char c) { return std::tolower(c); });
            return value.find(needle) != std::string::npos;
        };
        // The name on screen counts as well as the name on disk: typing
        // "firefox" has to find a launcher shown as "Firefox Web Browser",
        // whatever its file is called.
        return matches(e.name) ||
               (!e.linkDisplayName.empty() && matches(e.linkDisplayName));
    }

    // ===== FILE TYPE FILTER (load / save dialogs) =====

    namespace {
        // "*.PNG", ".png" and "png" all name the same type; FilerEntry keeps
        // its extension lowercase without the dot, so the wanted list is
        // normalised to that form once, when it is set.
        std::string NormalizeFilterExtension(std::string ext) {
            while (!ext.empty() && (ext.front() == '*' || ext.front() == '.'))
                ext.erase(ext.begin());
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return std::tolower(c); });
            return ext;
        }
    }

    void UltraCanvasFilerWidget::SetFileTypeFilter(const std::vector<std::string>& extensions,
                                                   FilerTypeFilterMode mode) {
        std::vector<std::string> wanted;
        for (const std::string& raw : extensions) {
            std::string ext = NormalizeFilterExtension(raw);
            // "*" (or "*.*", which normalises to "") is "every file": a
            // dialog's "All files" entry, and the end of the filter.
            if (ext.empty()) { wanted.clear(); break; }
            if (std::find(wanted.begin(), wanted.end(), ext) == wanted.end())
                wanted.push_back(ext);
        }
        if (wanted == fileTypeExtensions && mode == fileTypeFilterMode) return;
        fileTypeExtensions = std::move(wanted);
        fileTypeFilterMode = mode;
        // The listing is re-derived from disk: a Hide filter dropped entries
        // the display no longer holds, and the prefetch cache serves a
        // navigation only, so this is one scan per filter change - a
        // dropdown pick, not a keystroke.
        if (!currentPath.empty() || fileListMode) Refresh();
        else RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetFileTypeFilterMode(FilerTypeFilterMode mode) {
        SetFileTypeFilter(fileTypeExtensions, mode);
    }

    void UltraCanvasFilerWidget::SetDimmedEntryOpacity(double opacity) {
        opacity = std::max(0.0, std::min(1.0, opacity));
        if (opacity == dimmedEntryOpacity) return;
        dimmedEntryOpacity = opacity;
        RequestRedraw();
    }

    bool UltraCanvasFilerWidget::EntryPassesFileTypeFilter(const FilerEntry& e) const {
        if (fileTypeExtensions.empty() || e.isDirectory) return true;
        // A shortcut to a folder is a way to the files, like the folder is.
        if (e.isShortcut && !e.linkTarget.empty()) {
            std::error_code lec;
            if (fs::is_directory(PathFromUtf8(e.linkTarget), lec) && !lec) return true;
        }
        return std::find(fileTypeExtensions.begin(), fileTypeExtensions.end(),
                         e.extension) != fileTypeExtensions.end();
    }

    bool UltraCanvasFilerWidget::IsDimmedEntry(const FilerEntry& e) const {
        return fileTypeFilterMode == FilerTypeFilterMode::ShowDimmed &&
               !EntryPassesFileTypeFilter(e);
    }

    void UltraCanvasFilerWidget::ApplyFileTypeFilter(std::vector<FilerEntry>& list) {
        if (fileTypeExtensions.empty()) return;
        if (fileTypeFilterMode == FilerTypeFilterMode::ShowDimmed) {
            for (const FilerEntry& e : list)
                if (!EntryPassesFileTypeFilter(e)) ++typeFilteredCount;
            return;
        }
        auto dropped = std::remove_if(list.begin(), list.end(),
                                      [this](const FilerEntry& e) {
                                          return !EntryPassesFileTypeFilter(e);
                                      });
        typeFilteredCount += static_cast<int>(std::distance(dropped, list.end()));
        list.erase(dropped, list.end());
    }

    void UltraCanvasFilerWidget::ApplyNameFilterToEntries() {
        if (nameFilter.empty()) return;
        entries.erase(std::remove_if(entries.begin(), entries.end(),
                                     [this](const FilerEntry& e) {
                                         return !EntryMatchesNameFilter(e);
                                     }),
                      entries.end());
    }

    void UltraCanvasFilerWidget::SetNameFilter(const std::string& filter) {
        if (nameFilter == filter) return;
        const bool hadFilter = !nameFilter.empty();
        nameFilter = filter;
        if (!hadFilter && !nameFilter.empty()) {
            // The full listing the filter narrows, kept until it ends so no
            // keystroke ever rescans the disk.
            filterAllEntries = entries;
        }

        // `selection` indexes `entries`, which is rebuilt below — remember it
        // by path (as ScanFolder does) so the files that stay visible stay
        // selected.
        std::unordered_set<std::string> selectedPaths;
        for (size_t idx : selection)
            if (idx < entries.size()) selectedPaths.insert(entries[idx].path);

        // A refresh held for the rename runs at the end, on the filtered
        // listing: run here it would rebuild what this is swapping.
        CloseRenameEditor();
        CancelPendingRename();
        hoveredIndex = -1;
        lastClickedIndex = -1;

        if (nameFilter.empty()) {
            entries = std::move(filterAllEntries);
            filterAllEntries.clear();
        } else {
            entries = filterAllEntries;
            ApplyNameFilterToEntries();
        }
        // The kept listing carries the sort of when the filter was set; the
        // user may have re-sorted since, so sort what is shown now. The
        // size-weighted views recompute their recursive sizes for the swapped
        // listing lazily, exactly as after a rescan.
        effectiveSizesValid = false;
        SortEntries();

        std::vector<size_t> restored;
        for (size_t i = 0; i < entries.size(); ++i)
            if (selectedPaths.count(entries[i].path)) restored.push_back(i);
        const bool changed = restored.size() != selectedPaths.size();
        selection.swap(restored);
        if (changed) FireSelectionChanged();

        CancelScrollAnimations();   // the narrowed listing starts at the top
        scrollOffsetX = scrollOffsetY = 0;
        InvalidateFilerLayout();
        UpdateFilterEmptyButton();
        RequestRedraw();
        // What is listed changed — hosts refresh their folder description
        // (item counts, status bar) from it, like after a rescan.
        if (onFolderRefreshed) onFolderRefreshed();
        RunRefreshHeldForRename();
    }

    void UltraCanvasFilerWidget::SetFilterEmptyAction(const std::string& label,
                                                      std::function<void()> action) {
        filterEmptyLabel = label;
        onFilterEmptyAction = std::move(action);
        if (filterEmptyButton) filterEmptyButton->SetText(filterEmptyLabel);
        UpdateFilterEmptyButton();
    }

    void UltraCanvasFilerWidget::UpdateFilterEmptyButton() {
        const bool wanted = !nameFilter.empty() && entries.empty() &&
                            !filterEmptyLabel.empty() &&
                            static_cast<bool>(onFilterEmptyAction) &&
                            viewType != FilerViewType::GourceTree &&
                            viewType != FilerViewType::View3D;
        if (!wanted) {
            if (filterEmptyButton) filterEmptyButton->SetVisible(false);
            return;
        }
        if (!filterEmptyButton) {
            filterEmptyButton = CreateButton(
                    GetIdentifier() + "-filter-empty", 0, 0, 160, 30,
                    filterEmptyLabel);
            StyleThemedButton(*filterEmptyButton, ButtonVariant::Primary, 5.0f,
                              style.fontFamily, style.fontSize, GetFollowTheme());
            // The search field keeps the keyboard while the user types the
            // filter; the click must not pull the focus away from it.
            filterEmptyButton->SetAcceptsFocus(false);
            filterEmptyButton->SetOnClick([this]() {
                if (onFilterEmptyAction) onFilterEmptyAction();
            });
            AddChild(filterEmptyButton);
        }
        filterEmptyButton->SetText(filterEmptyLabel);
        filterEmptyButton->SetVisible(true);
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::PositionFilterEmptyButton(IRenderContext* ctx) {
        if (!filterEmptyButton || !filterEmptyButton->IsVisible()) return;
        Rect2Di area = ContentBounds();
        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.fontSize;
        ctx->SetFontStyle(fsty);
        Size2Di ts = ctx->GetTextLineDimensions(filterEmptyLabel);
        const int w = std::min(area.width - 16, ts.width + 32);
        const int h = 30;
        // Under the "no matches" notice DrawEmptyState centers in the same
        // area (its icon + gap + message block is ~70px tall, so half of it
        // plus a margin clears the message); a too-flat area centers instead.
        int y = area.y + area.height / 2 + 48;
        if (y + h > area.y + area.height) y = area.y + (area.height - h) / 2;
        PlaceChildAt(filterEmptyButton,
                     Rect2Df(area.x + (area.width - w) / 2.0f,
                             static_cast<float>(y),
                             static_cast<float>(w), static_cast<float>(h)));
    }

    // ===== HIDDEN-ITEMS NOTICE =====
    // A folder display that silently drops entries is how a user comes to
    // believe a folder is empty. Where the host asks for it, the display says
    // so along its foot instead - how many entries it is holding back, and a
    // button that shows them.

    void UltraCanvasFilerWidget::SetIgnoredNamePatterns(
            std::vector<std::string> patterns, const std::string& onlyInFolder) {
        if (ignoredNamePatterns == patterns &&
            ignoredPatternsFolder == onlyInFolder)
            return;
        ignoredNamePatterns = std::move(patterns);
        ignoredPatternsFolder = onlyInFolder;
        // What the display lists changes, so the folder is read again - the
        // dropped entries are not kept anywhere to be put back.
        Refresh();
    }

    void UltraCanvasFilerWidget::SetHiddenItemsNotice(FilerHiddenNotice mode) {
        if (hiddenNotice == mode) return;
        hiddenNotice = mode;
        // The strip takes its height out of the file area, so the view has to
        // reflow around it - appearing and disappearing alike.
        InvalidateFilerLayout();
        UpdateHiddenNoticeButton();
        RequestRedraw();
    }

    int UltraCanvasFilerWidget::HiddenNoticeStripHeight() const {
        return std::max(26, static_cast<int>(style.fontSize) + 14);
    }

    bool UltraCanvasFilerWidget::HiddenNoticeVisible() const {
        if (hiddenNotice == FilerHiddenNotice::NoNotice || hiddenItemCount <= 0 ||
            showHiddenFiles)
            return false;
        // WhenIgnored speaks up only for what a setting hid; the platform's
        // own hidden files are what every file manager leaves out silently.
        if (hiddenNotice == FilerHiddenNotice::WhenIgnored && ignoredItemCount <= 0)
            return false;
        // The whole-area views paint every pixel they are given and have no
        // foot to put a strip on.
        if (viewType == FilerViewType::GourceTree ||
            viewType == FilerViewType::View3D)
            return false;
        // In a pane too short to hold the files and the strip, the files win.
        auto b = GetLocalBounds();
        return static_cast<int>(b.height) >=
               SelectionInfoBarHeight() + HiddenNoticeStripHeight() * 3;
    }

    int UltraCanvasFilerWidget::HiddenNoticeHeight() const {
        return HiddenNoticeVisible() ? HiddenNoticeStripHeight() : 0;
    }

    Rect2Di UltraCanvasFilerWidget::HiddenNoticeBar() const {
        auto b = GetLocalBounds();
        const int h = HiddenNoticeHeight();
        return Rect2Di(static_cast<int>(b.x),
                       static_cast<int>(b.y + b.height)
                               - SelectionInfoBarHeight() - h,
                       static_cast<int>(b.width), h);
    }

    void UltraCanvasFilerWidget::StyleHiddenNoticeSettingsButton() {
        if (!hiddenNoticeSettingsButton) return;
        ButtonStyle gs;
        gs.normalColor  = Colors::Transparent;
        gs.hoverColor   = style.toolHoverColor;
        gs.pressedColor = style.toolPressedColor;
        gs.borderWidth = 0.0f;
        gs.cornerRadius = 4.0f;
        gs.useIconAsMask = true;
        gs.iconMaskColor = style.toolGlyphColor;
        hiddenNoticeSettingsButton->SetStyle(gs);
    }

    std::string UltraCanvasFilerWidget::HiddenNoticeText() const {
        return hiddenItemCount == 1
                ? std::string("1 item is hidden here")
                : std::to_string(hiddenItemCount) + " items are hidden here";
    }

    void UltraCanvasFilerWidget::UpdateHiddenNoticeButton() {
        if (!HiddenNoticeVisible()) {
            if (hiddenNoticeButton) hiddenNoticeButton->SetVisible(false);
            if (hiddenNoticeSettingsButton) hiddenNoticeSettingsButton->SetVisible(false);
            return;
        }
        if (!hiddenNoticeButton) {
            hiddenNoticeButton = CreateButton(
                    GetIdentifier() + "-hidden-notice", 0, 0, 140, 24,
                    Tr("Show hidden files"));
            StyleThemedButton(*hiddenNoticeButton, ButtonVariant::Primary, 4.0f,
                              style.fontFamily, style.smallFontSize, GetFollowTheme());
            // The strip is a notice, not a stop on the way through the
            // window: Tab must not land on it.
            hiddenNoticeButton->SetAcceptsFocus(false);
            hiddenNoticeButton->SetOnClick([this]() {
                // Exactly what the Display > Hidden files menu entry does -
                // for this display only, and only until it is switched back.
                SetShowHiddenFiles(true);
            });
            AddChild(hiddenNoticeButton);
        }
        hiddenNoticeButton->SetVisible(true);
        // The gear beside it: only for a host that has settings deciding what
        // is held back (onHiddenNoticeSettings), and it opens those.
        if (onHiddenNoticeSettings && !hiddenNoticeSettingsButton) {
            hiddenNoticeSettingsButton = CreateButton(
                    GetIdentifier() + "-hidden-notice-settings", 0, 0, 24, 24, "");
            StyleHiddenNoticeSettingsButton();
            hiddenNoticeSettingsButton->SetIcon(
                    NormalizePath(GetResourcesDir() + "media/icons/settings.svg"));
            hiddenNoticeSettingsButton->SetIconSize(15, 15);
            hiddenNoticeSettingsButton->SetIconSpacing(0);
            hiddenNoticeSettingsButton->SetTooltip("Settings for what is hidden here");
            hiddenNoticeSettingsButton->SetAcceptsFocus(false);
            hiddenNoticeSettingsButton->SetOnClick([this]() {
                if (onHiddenNoticeSettings) onHiddenNoticeSettings();
            });
            AddChild(hiddenNoticeSettingsButton);
        }
        if (hiddenNoticeSettingsButton)
            hiddenNoticeSettingsButton->SetVisible(
                    static_cast<bool>(onHiddenNoticeSettings));
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::PositionHiddenNoticeButton(IRenderContext* ctx) {
        if (!hiddenNoticeButton || !hiddenNoticeButton->IsVisible()) return;
        const Rect2Di bar = HiddenNoticeBar();
        const bool gear = hiddenNoticeSettingsButton &&
                          hiddenNoticeSettingsButton->IsVisible();
        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.smallFontSize;
        fsty.fontWeight = FontWeight::Normal;
        ctx->SetFontStyle(fsty);
        const int countW = ctx->GetTextLineDimensions(HiddenNoticeText()).width;
        fsty.fontWeight = FontWeight::Bold;
        ctx->SetFontStyle(fsty);
        Size2Di ts = ctx->GetTextLineDimensions(hiddenNoticeButton->GetText());
        const int h = std::max(18, bar.height - 6);
        const int w = std::min(std::max(60, bar.width / 2), ts.width + 24);
        const int gearW = gear ? h : 0;
        const int gap = 10, gearGap = gear ? 4 : 0;
        // Count, button and gear make one group centred in the file area;
        // in a pane too narrow for the group it keeps to the right edge and
        // the count is ellipsized.
        const int buttonsW = w + gearGap + gearW;
        const int left = bar.x + (bar.width - (countW + gap + buttonsW)) / 2;
        const int buttonX = std::max(bar.x + 8,
                std::min(left + countW + gap, bar.x + bar.width - 8 - buttonsW));
        const int y = bar.y + (bar.height - h) / 2;
        PlaceChildAt(hiddenNoticeButton,
                     Rect2Df(static_cast<float>(buttonX), static_cast<float>(y),
                             static_cast<float>(w), static_cast<float>(h)));
        if (gear)
            PlaceChildAt(hiddenNoticeSettingsButton,
                         Rect2Df(static_cast<float>(buttonX + w + gearGap),
                                 static_cast<float>(y),
                                 static_cast<float>(gearW), static_cast<float>(h)));
    }

    void UltraCanvasFilerWidget::DrawHiddenItemsNotice(IRenderContext* ctx) {
        const Rect2Di bar = HiddenNoticeBar();
        if (bar.height <= 0 || bar.width <= 0) return;
        // Part of the folder display, not a strip of its own: the display's
        // background, no rule above it.
        ctx->SetFillPaint(style.backgroundColor);
        ctx->FillRectangle(Rect2Dd(bar));

        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.smallFontSize;
        fsty.fontWeight = FontWeight::Normal;
        ctx->SetFontStyle(fsty);
        const int pad = 8;
        // The count ends just left of the button; it is the less important
        // half of the line, and is ellipsized rather than drawn under it.
        const bool button = hiddenNoticeButton && hiddenNoticeButton->IsVisible();
        const std::string text = HiddenNoticeText();
        int right = bar.x + bar.width - pad;
        if (button) right = static_cast<int>(hiddenNoticeButton->GetBounds().x) - 10;
        Size2Di full = ctx->GetTextLineDimensions(text);
        int avail = right - bar.x - pad;
        if (avail <= 12) return;
        std::string shown = EllipsizeText(ctx, text, avail);
        Size2Di ts = ctx->GetTextLineDimensions(shown);
        const int x = button ? right - ts.width
                             : bar.x + (bar.width - full.width) / 2;
        ctx->SetTextPaint(style.secondaryTextColor);
        ctx->DrawText(shown, Point2Dd(std::max(bar.x + pad, x),
                                      bar.y + (bar.height - ts.height) / 2.0));
    }

    void UltraCanvasFilerWidget::ApplyEntryTypeInfo(FilerEntry& e) const {
        if (e.isDirectory) {
            // A macOS bundle is a directory the platform presents as one
            // object; what it actually is (ResolveBundleEntry, once the
            // Info.plist has been read) refines this.
            if (IsBundlePath(e.name)) {
                e.category = FilerFileCategory::Executable;
                e.typeName = IsApplicationBundlePath(e.name) ? Tr("Application")
                                                             : Tr("Bundle");
                return;
            }
            e.category = FilerFileCategory::Folder;
            e.typeName = Tr("Folder");
            return;
        }
        if (e.extension == "lnk" || e.extension == "desktop" ||
            e.extension == "webloc") {
            // A shortcut is not a kind of file, it is a reference to one — a
            // Windows .lnk, a freedesktop desktop entry, or a macOS web
            // location. The name says so; what it points at
            // (ResolveShortcutEntry, once the file has actually been read)
            // says the rest.
            e.category = FilerFileCategory::Other;
            e.typeName = Tr("Shortcut");
            return;
        }
        const auto& m = ExtensionTypeMap();
        auto it = m.find(e.extension);
        if (it != m.end()) {
            e.category = it->second.category;
            e.typeName = CategoryTypeName(it->second.category, it->second.label);
        } else {
            // Not in the table: a format one of the registered plugins knows
            // still gets its real category (and with it its colour, its
            // grouping and the preview switch that governs it) - only the
            // pretty name falls back to the extension.
            e.category = FilerCategoryForExtension(e.extension);
            std::string upper = e.extension;
            std::transform(upper.begin(), upper.end(), upper.begin(),
                           [](unsigned char c) { return std::toupper(c); });
            // Source text is named after its language ("Swift Text").
            const auto& source = SourceTextExtensions();
            const auto language = source.find(e.extension);
            if (e.category == FilerFileCategory::Text && language != source.end())
                e.typeName = CategoryTypeName(e.category, language->second);
            else
                e.typeName = upper.empty() ? Tr("File") : CategoryTypeName(e.category, upper);
        }
        if (e.category == FilerFileCategory::Archive) e.isArchive = true;
    }

#if defined(_WIN32) || defined(_WIN64)
    namespace {
        // A FILETIME (100 ns steps since 1601) as a time_t (seconds since
        // 1970); 0 - no date - for one before 1970, which would wrap round.
        std::time_t FileTimeToTimeT(const FILETIME& ft) {
            constexpr unsigned long long kUnixEpoch = 116444736000000000ULL;
            ULARGE_INTEGER u;
            u.LowPart = ft.dwLowDateTime;
            u.HighPart = ft.dwHighDateTime;
            if (u.QuadPart < kUnixEpoch) return 0;
            return static_cast<std::time_t>((u.QuadPart - kUnixEpoch) / 10000000ULL);
        }
    }
#endif

    bool UltraCanvasFilerWidget::StatEntryForPath(const std::string& path,
                                                  FilerEntry& e) const {
        std::error_code ec;
        const fs::path native = PathFromUtf8(path);
        fs::file_status st = fs::symlink_status(native, ec);
        if (ec || !fs::exists(st)) return false;
        e.name = PathToUtf8(native.filename());
        e.path = path;
        e.isSymlink = fs::is_symlink(st);
        e.isDirectory = fs::is_directory(native, ec) && !ec;
        // Dot names plus the platform's own notion of hidden (the attribute
        // bit on Windows, UF_HIDDEN on macOS) - so NTUSER.DAT and the
        // profile-folder compatibility junctions filter like dot files do.
        e.isHidden = IsHiddenFileSystemEntry(PathFromUtf8(path));
        if (!e.isDirectory) {
            std::error_code sec;
            e.size = fs::file_size(UltraCanvas::PathFromUtf8(path), sec);
            if (sec) e.size = 0;
        }
        e.extension = e.isDirectory ? "" : LowerExtension(e.name);

#if defined(_WIN32) || defined(_WIN64)
        // The wide call, as the folder listing makes it: a narrow ::stat reads
        // the name in the ANSI code page and fails on one it cannot hold -
        // Thai, CJK, emoji - and such an entry (a search result, a row of the
        // delete question's list) was shown with no date.
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExW(native.c_str(), GetFileExInfoStandard, &fad)) {
            e.modifiedTime = FileTimeToTimeT(fad.ftLastWriteTime);
            e.createdTime = FileTimeToTimeT(fad.ftCreationTime);
            e.isReadOnly = (fad.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0;
        }
#else
        struct stat sb{};
        if (::stat(path.c_str(), &sb) == 0) {
            e.modifiedTime = sb.st_mtime;
            e.createdTime = sb.st_ctime;
            e.isReadOnly = (sb.st_mode & S_IWUSR) == 0;
        }
#endif
        ApplyEntryTypeInfo(e);
        return true;
    }

    FilerEntry UltraCanvasFilerWidget::ReadForDisplay(const FilerEntry& e) const {
        if (!e.typeName.empty() && e.modifiedTime != 0) return e;
        FilerEntry read;
        return StatEntryForPath(e.path, read) ? read : e;
    }

    FilerEntry UltraCanvasFilerWidget::EntryForQuestion(const std::string& path,
                                                       bool isDirectory) const {
        FilerEntry e;
        if (StatEntryForPath(path, e)) return e;
        e = FilerEntry();
        e.path = path;
        e.name = PathToUtf8(PathFromUtf8(path).filename());
        if (e.name.empty()) e.name = path;
        e.isDirectory = isDirectory;
        if (!isDirectory) e.extension = LowerExtension(e.name);
        ApplyEntryTypeInfo(e);
        return e;
    }

    // What a shortcut resolved to, kept between rescans. A folder watcher
    // fires a rescan on every change while a copy runs, and re-reading every
    // .lnk in the folder each time would be paid on the UI thread; the file's
    // size and modification time say when the cached answer is stale.
    namespace {
        struct ShortcutCacheEntry {
            uint64_t size = 0;
            std::time_t modifiedTime = 0;
            bool isShortcut = false;
            bool isBundle = false;
            std::string linkTarget;
            std::string displayName;
            std::string info;
            std::string typeName;
            FilerFileCategory category = FilerFileCategory::Other;
        };
        // Bounded: a listing of a Start-Menu tree can hold thousands of
        // shortcuts, and this is a convenience, not a store.
        constexpr size_t kShortcutCacheLimit = 2048;
        std::mutex& ShortcutCacheMutex() {
            static std::mutex m;
            return m;
        }
        std::unordered_map<std::string, ShortcutCacheEntry>& ShortcutCache() {
            static std::unordered_map<std::string, ShortcutCacheEntry> cache;
            return cache;
        }
    } // namespace

    void UltraCanvasFilerWidget::ResolveShortcutEntry(FilerEntry& e) const {
        if (e.isDirectory) return;
        const bool shortcutExtension = e.extension == "lnk" ||
                                       e.extension == "desktop" ||
                                       e.extension == "webloc";
#ifdef __APPLE__
        // A Finder alias carries no extension to recognise it by, so the file
        // itself has to be asked - and only on macOS, which is the only place
        // its bookmark data can be resolved. Everywhere else an alias stays
        // the plain file nothing can follow.
        const bool alias = !shortcutExtension && IsFinderAliasFile(e.path);
#else
        constexpr bool alias = false;
#endif
        if (!shortcutExtension && !alias) return;

        {
            std::lock_guard<std::mutex> lk(ShortcutCacheMutex());
            auto it = ShortcutCache().find(e.path);
            if (it != ShortcutCache().end() && it->second.size == e.size &&
                it->second.modifiedTime == e.modifiedTime) {
                if (!it->second.isShortcut) return;
                e.isShortcut = true;
                e.linkTarget = it->second.linkTarget;
                e.linkDisplayName = it->second.displayName;
                e.info = it->second.info;
                e.category = it->second.category;
                return;
            }
        }

        ShortcutCacheEntry cached;
        cached.size = e.size;
        cached.modifiedTime = e.modifiedTime;
        UCDesktopEntry desktop;
        UCShellLink link;
        std::string webUrl;
        std::string aliasTarget;
        if (e.extension == "webloc" && ReadWebLocation(e.path, webUrl)) {
            // A web location holds an address, which is not a file: there is
            // nothing for linkTarget, and the address is what to show.
            cached.isShortcut = true;
            cached.category = FilerFileCategory::Other;
            cached.info = webUrl;
        } else if (alias && ResolveFinderAlias(e.path, aliasTarget)) {
            cached.isShortcut = true;
            cached.linkTarget = aliasTarget;
            cached.info = aliasTarget;
            std::error_code aec;
            if (fs::is_directory(UltraCanvas::PathFromUtf8(aliasTarget), aec) && !aec) {
                cached.category = FilerFileCategory::Folder;
            } else {
                FilerEntry probe;
                probe.extension =
                        LowerExtension(PathToUtf8(PathFromUtf8(aliasTarget).filename()));
                if (!probe.extension.empty()) {
                    ApplyEntryTypeInfo(probe);
                    cached.category = probe.category;
                }
            }
        } else if (e.extension == "desktop" && ReadDesktopEntry(e.path, desktop)) {
            cached.isShortcut = true;
            // A launcher is called what it says it is called: the file name
            // of a desktop entry is an id ("org.mozilla.firefox.desktop"),
            // not something to show anyone.
            cached.displayName = desktop.name;
            switch (desktop.kind) {
                case UCDesktopEntry::Kind::Application:
                    cached.category = FilerFileCategory::Executable;
                    // The program it starts, resolved on this machine when
                    // it is installed; the raw command otherwise, which is
                    // still what the entry says it runs.
                    cached.linkTarget = desktop.program;
                    cached.info = desktop.program.empty() ? desktop.exec
                                                          : desktop.program;
                    break;
                case UCDesktopEntry::Kind::Link:
                    // A web shortcut: the address is the target, and it is
                    // not a file, so linkTarget (a host path) stays empty.
                    cached.category = FilerFileCategory::Other;
                    cached.info = desktop.url;
                    break;
                case UCDesktopEntry::Kind::Directory:
                    cached.category = FilerFileCategory::Folder;
                    cached.info = desktop.comment;
                    break;
                case UCDesktopEntry::Kind::Unknown:
                    cached.category = FilerFileCategory::Other;
                    cached.info = desktop.comment;
                    break;
            }
        } else if (ReadShellLink(e.path, link)) {
            cached.isShortcut = true;
            cached.linkTarget = link.hostTargetPath;
            // The info column shows the target the way Windows writes it -
            // that is the string the user recognizes from the shortcut's
            // properties, and it stays informative for a link whose target is
            // not on this machine.
            cached.info = link.targetPath.empty() ? link.description
                                                  : link.targetPath;
            // The category comes from the target, so the entry sorts, groups
            // and colours as the thing it stands for. The icon follows the
            // same rule, but is drawn from the icon the link names rather
            // than from the category (DrawEntryIcon / LoadNativeFileIconPixmap).
            std::error_code ec;
            const bool directory =
                    link.targetIsDirectory ||
                    (!link.hostTargetPath.empty() &&
                     fs::is_directory(PathFromUtf8(link.hostTargetPath), ec) && !ec);
            if (directory) {
                cached.category = FilerFileCategory::Folder;
            } else {
                const std::string target = link.hostTargetPath.empty()
                                                   ? link.targetPath
                                                   : link.hostTargetPath;
                FilerEntry probe;
                probe.extension = LowerExtension(PathToUtf8(PathFromUtf8(target).filename()));
                if (!probe.extension.empty()) {
                    ApplyEntryTypeInfo(probe);
                    cached.category = probe.category;
                }
            }
        }
        {
            std::lock_guard<std::mutex> lk(ShortcutCacheMutex());
            auto& cache = ShortcutCache();
            if (cache.size() >= kShortcutCacheLimit) cache.clear();
            cache[e.path] = cached;
        }
        if (!cached.isShortcut) return;
        e.isShortcut = true;
        e.linkTarget = cached.linkTarget;
        e.linkDisplayName = cached.displayName;
        e.info = cached.info;
        e.category = cached.category;
    }

    void UltraCanvasFilerWidget::ResolveBundleEntry(FilerEntry& e) const {
        if (!e.isDirectory || !IsBundlePath(e.name)) return;

        {
            std::lock_guard<std::mutex> lk(ShortcutCacheMutex());
            auto it = ShortcutCache().find(e.path);
            if (it != ShortcutCache().end() && it->second.size == e.size &&
                it->second.modifiedTime == e.modifiedTime) {
                // The type is applied either way: a directory that only ends
                // in ".app" is a folder, and was named an application on the
                // strength of its name alone until the read settled it.
                e.category = it->second.category;
                e.typeName = it->second.typeName;
                if (!it->second.isBundle) return;
                e.isBundle = true;
                e.linkTarget = it->second.linkTarget;
                e.linkDisplayName = it->second.displayName;
                e.info = it->second.info;
                return;
            }
        }

        ShortcutCacheEntry cached;
        cached.size = e.size;
        cached.modifiedTime = e.modifiedTime;
        // Until the Info.plist says otherwise this is a plain folder that
        // happens to be named like a package.
        cached.category = FilerFileCategory::Folder;
        cached.typeName = Tr("Folder");
        UCAppBundle bundle;
        if (ReadApplicationBundle(e.path, bundle)) {
            cached.isBundle = true;
            // The application's own name, not the directory's: a bundle is
            // called "Visual Studio Code", its folder "Visual Studio
            // Code.app", and localized installs differ by more than that.
            cached.displayName = bundle.displayName;
            cached.linkTarget = bundle.executable;
            cached.info = bundle.identifier.empty() ? bundle.version
                                                    : bundle.identifier;
            cached.category = bundle.isApplication ? FilerFileCategory::Executable
                                                   : FilerFileCategory::Other;
            cached.typeName = bundle.isApplication ? Tr("Application") : Tr("Bundle");
        }
        {
            std::lock_guard<std::mutex> lk(ShortcutCacheMutex());
            auto& cache = ShortcutCache();
            if (cache.size() >= kShortcutCacheLimit) cache.clear();
            cache[e.path] = cached;
        }
        e.category = cached.category;
        e.typeName = cached.typeName;
        if (!cached.isBundle) return;
        e.isBundle = true;
        e.linkTarget = cached.linkTarget;
        e.linkDisplayName = cached.displayName;
        e.info = cached.info;
    }

    namespace {
        // .cls is a VBA class module or a LaTeX class, .m MATLAB or
        // Objective-C: the extension alone names the language wrong for one
        // of each pair. The file's head settles it, read once per path and
        // size / modification time.
        struct SharedExtensionCacheEntry {
            uint64_t size = 0;
            std::time_t modifiedTime = 0;
            std::string language;
        };
        std::string SharedExtensionLanguage(const FilerEntry& e) {
            static std::mutex mutex;
            static std::unordered_map<std::string, SharedExtensionCacheEntry> cache;
            {
                std::lock_guard<std::mutex> lk(mutex);
                auto it = cache.find(e.path);
                if (it != cache.end() && it->second.size == e.size &&
                    it->second.modifiedTime == e.modifiedTime)
                    return it->second.language;
            }
            SharedExtensionCacheEntry entry;
            entry.size = e.size;
            entry.modifiedTime = e.modifiedTime;
            // Only a local file: a remote or archive path is not opened here.
            std::ifstream f(PathFromUtf8(e.path), std::ios::binary);
            if (f) {
                std::string head(8192, '\0');
                f.read(head.data(), static_cast<std::streamsize>(head.size()));
                head.resize(static_cast<size_t>(f.gcount()));
                entry.language = SyntaxTokenizer::LanguageFromContent(e.extension, head);
            }
            std::lock_guard<std::mutex> lk(mutex);
            if (cache.size() >= 2048) cache.clear();
            cache[e.path] = entry;
            return entry.language;
        }
    }

    void UltraCanvasFilerWidget::DecorateEntry(FilerEntry& e) const {
        e.effectiveSize = e.size;
        // A shortcut takes its type, category and info column from the file
        // it points at, and an application bundle from the application it
        // holds; everything below (attributes, the info column the host may
        // override) then applies to the entry as resolved.
        ResolveShortcutEntry(e);
        ResolveBundleEntry(e);
        if (!e.isDirectory && e.category == FilerFileCategory::Text &&
            !SyntaxTokenizer::SharedExtensionLanguages(e.extension).empty() &&
            !(isRemotePath && isRemotePath(e.path))) {
            const std::string language = SharedExtensionLanguage(e);
            if (!language.empty())
                e.typeName = CategoryTypeName(e.category, language);
        }

        std::string attr;
        if (e.isDirectory) attr += 'D';
        if (e.isSymlink)   attr += 'L';
        if (e.isReadOnly)  attr += 'R';
        if (e.isHidden)    attr += 'H';
        if (e.isArchive)   attr += 'A';
        e.attributes = attr;

        if (e.compressedSize > 0 && e.size > 0 && e.compressedSize <= e.size) {
            char buf[32];
            snprintf(buf, sizeof(buf), "%.0f%% compressed",
                     100.0 * (1.0 - double(e.compressedSize) / double(e.size)));
            e.info = buf;
        }
        if (infoProvider) {
            std::string s = infoProvider(e);
            if (!s.empty()) e.info = s;
        }
    }

    bool UltraCanvasFilerWidget::ShowingRemoteFolder() const {
        return !fileListMode && !currentPath.empty() &&
               isRemotePath && isRemotePath(currentPath);
    }

    bool UltraCanvasFilerWidget::CanRenameHere() const {
        return !ShowingRemoteFolder() || static_cast<bool>(remoteRename);
    }

    bool UltraCanvasFilerWidget::CanDeleteHere() const {
        return !ShowingRemoteFolder() || static_cast<bool>(remoteDelete);
    }

    bool UltraCanvasFilerWidget::IsRemoteEntryPath(const std::string& path) const {
        return !path.empty() && isRemotePath && isRemotePath(path);
    }

    std::string UltraCanvasFilerWidget::UniqueRemoteChildName(
            const std::string& base) const {
        auto taken = [this](const std::string& name) {
            for (const FilerEntry& e : entries) {
                if (e.name == name) return true;
            }
            return false;
        };
        if (!taken(base)) return base;
        for (int n = 2; n < 1000; ++n) {
            const std::string candidate = base + " (" + std::to_string(n) + ")";
            if (!taken(candidate)) return candidate;
        }
        return base;   // a thousand of them: let the server object
    }

    bool UltraCanvasFilerWidget::RefuseWriteHere(const std::string& refusal) {
        if (currentPath.empty() || !isRemotePath || !isRemotePath(currentPath))
            return false;
        // What a drive CAN do from here is the provider's verb list: upload,
        // download, rename, delete, create a folder. This is the fallback for
        // the operations outside it - a duplicate (a server-side copy no
        // provider offers) and writing a fresh file's bytes - so the message
        // says which those are rather than claiming a drive is read-only,
        // which it has not been since uploads landed.
        ReportError(refusal + " " + Tr("Files can be copied to and from a drive, renamed and "
                                       "deleted, and folders created."));
        return true;
    }

    void UltraCanvasFilerWidget::ScanRealDirectory(const std::string& path,
                                                   bool includeHidden,
                                                   std::vector<FilerEntry>& out,
                                                   int* hiddenSkipped) const {
        std::error_code ec;
        for (fs::directory_iterator it(UltraCanvas::PathFromUtf8(path), ec), end; it != end;
             it.increment(ec)) {
            if (ec) break;
            FilerEntry e;
            e.name = PathToUtf8(it->path().filename());
            e.path = PathToUtf8(it->path());
            e.isSymlink = it->is_symlink(ec);   // d_type, no extra syscall
            e.isHidden = !e.name.empty() && e.name[0] == '.';

#ifdef ULTRACANVAS_IOS
            // iCloud Drive keeps a file it has not put on the device as a
            // hidden stand-in, ".Name.ext.icloud": list it as the file it
            // stands for, which ActivateEntry fetches before opening.
            if (e.isHidden) {
                std::string cloudName;
                uint64_t cloudSize = 0;
                if (FolderAccess::ReadCloudPlaceholder(e.path, cloudName, cloudSize)) {
                    const fs::path real = it->path().parent_path() / PathFromUtf8(cloudName);
                    std::error_code rec;
                    if (fs::exists(real, rec)) continue;   // listed in its own right
                    e.name = cloudName;
                    e.path = PathToUtf8(real);
                    e.isHidden = false;
                    e.isSymlink = false;
                    e.size = cloudSize;
                    e.notDownloaded = true;
                    struct stat cst{};
                    if (::stat(PathToUtf8(it->path()).c_str(), &cst) == 0) {
                        e.modifiedTime = cst.st_mtime;
                        e.createdTime = cst.st_ctime;
                    }
                    e.extension = LowerExtension(e.name);
                    ApplyEntryTypeInfo(e);
                    out.push_back(std::move(e));
                    continue;
                }
            }
#endif

            // A dot name is hidden on every platform - skip it before paying
            // for the metadata call. Entries hidden by attribute (Windows) or
            // file flag (macOS) are only recognisable from that call and are
            // skipped below.
            if (e.isHidden && !includeHidden) {
                if (hiddenSkipped) ++*hiddenSkipped;
                continue;
            }

            // One metadata call per entry: type, size, times, the write bit
            // and (Windows / macOS) the hidden state all come from the same
            // call. A second lookup per file doubled the scan time on a big
            // or network folder, so nothing here may add one.
#if defined(_WIN32) || defined(_WIN64)
            // ::stat cannot see the attribute bits, so the one call is
            // GetFileAttributesExW - which is also what makes NTUSER.DAT and
            // the hidden "Anwendungsdaten"-style profile junctions filter
            // here the way Explorer filters them.
            WIN32_FILE_ATTRIBUTE_DATA fad{};
            if (GetFileAttributesExW(it->path().c_str(), GetFileExInfoStandard,
                                     &fad)) {
                e.isHidden = e.isHidden ||
                        (fad.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0;
                if (e.isHidden && !includeHidden) {
                    if (hiddenSkipped) ++*hiddenSkipped;
                    continue;
                }
                e.isDirectory =
                        (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                if (!e.isDirectory)
                    e.size = (uint64_t(fad.nFileSizeHigh) << 32) |
                             fad.nFileSizeLow;
                e.modifiedTime = FileTimeToTimeT(fad.ftLastWriteTime);
                e.createdTime = FileTimeToTimeT(fad.ftCreationTime);
                e.isReadOnly =
                        (fad.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0;
            }
#else
            struct stat st{};
            if (::stat(e.path.c_str(), &st) == 0) {
#ifdef UF_HIDDEN
                // macOS / BSD: the Finder-hidden flag (chflags hidden) - what
                // keeps ~/Library out of sight there.
                e.isHidden = e.isHidden || (st.st_flags & UF_HIDDEN) != 0;
                if (e.isHidden && !includeHidden) {
                    if (hiddenSkipped) ++*hiddenSkipped;
                    continue;
                }
#endif
                e.isDirectory = (st.st_mode & S_IFMT) == S_IFDIR;
                if (!e.isDirectory)
                    e.size = static_cast<uint64_t>(st.st_size);
                e.modifiedTime = st.st_mtime;
                e.createdTime = st.st_ctime;
                e.isReadOnly = (st.st_mode & S_IWUSR) == 0;
            }
#endif
            else {
                // Broken symlink or a name the metadata call cannot resolve
                // (e.g. a non-ACP name on Windows): keep the iterator's
                // cached view so the entry still lists with its type and size.
                e.isDirectory = it->is_directory(ec);
                if (!e.isDirectory) {
                    std::error_code sec;
                    e.size = it->file_size(sec);
                    if (sec) e.size = 0;
                }
            }
            e.extension = e.isDirectory ? "" : LowerExtension(e.name);
            ApplyEntryTypeInfo(e);
            out.push_back(std::move(e));
        }
    }

    namespace {
        // Identity key that makes two spellings of the same folder compare
        // equal for the curated-home display: normalised, no trailing
        // separator, case-folded on Windows — the same rule the UltraFiler's
        // folder tree applies to its curated Home section.
        std::string CuratedIdentityKey(const std::string& path) {
            std::string key = PathToUtf8(PathFromUtf8(path).lexically_normal());
            while (key.size() > 1 && (key.back() == '/' || key.back() == '\\'))
                key.pop_back();
#ifdef _WIN32
            std::transform(key.begin(), key.end(), key.begin(), ::tolower);
#endif
            return key;
        }
    }

    namespace {
        // One name against one glob pattern, case-insensitively: '*' matches
        // any run of characters (the empty run included), '?' exactly one.
        // Iterative with a single backtrack point rather than recursive, so a
        // pattern of nothing but stars cannot blow the stack on a long name.
        bool GlobMatchesName(const std::string& name, const std::string& pattern) {
            auto lower = [](char c) {
                return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            };
            size_t n = 0, p = 0;
            size_t starP = std::string::npos, starN = 0;
            while (n < name.size()) {
                if (p < pattern.size() &&
                    (pattern[p] == '?' || lower(pattern[p]) == lower(name[n]))) {
                    ++n; ++p;
                } else if (p < pattern.size() && pattern[p] == '*') {
                    starP = p++;      // remember where to resume on a mismatch
                    starN = n;
                } else if (starP != std::string::npos) {
                    // Backtrack: let the last '*' swallow one more character.
                    p = starP + 1;
                    n = ++starN;
                } else {
                    return false;
                }
            }
            while (p < pattern.size() && pattern[p] == '*') ++p;
            return p == pattern.size();
        }
    }

    void UltraCanvasFilerWidget::ScanFolder(bool usePrefetched) {
        refreshHeldForRename = false;   // this is the rescan it was waiting for
        // `selection` indexes `entries`, which is rebuilt below — remember what
        // is selected by path so a rescan (Refresh after a file operation, a
        // drop, ...) keeps the same files selected instead of whatever ends up
        // at the old indices.
        std::unordered_set<std::string> selectedPaths;
        for (size_t idx : selection) {
            if (idx >= entries.size()) continue;
            // A just-committed rename moved one of them: follow it to its new
            // name instead of losing it (CommitRename sets the pair), so the
            // renamed entry stays selected and the restore below counts it as
            // unchanged — no spurious selection-changed for the host.
            const std::string& path = entries[idx].path;
            selectedPaths.insert((!renamedFromPath.empty() && path == renamedFromPath)
                                 ? renamedToPath : path);
        }
        // Kept for the reveal below: the new name can sort anywhere in the
        // listing, so the entry the user just renamed is scrolled back into
        // view rather than left wherever the new order put it.
        const std::string renamedTo = renamedToPath;
        renamedFromPath.clear();
        renamedToPath.clear();

        // The folder already shown, listed again (a delete, a rename, a copy
        // in, the folder watch): the thumbnails of the files that are still
        // there, unchanged, stay. Dropping them all redrew the whole folder
        // with type glyphs and the thumbnails a moment later, every time one
        // file was deleted. Each file's stamp is kept to tell a file that
        // changed (same name, new content) from one that did not.
        const bool keepPreviews = !fileListMode && !currentPath.empty() &&
                                  currentPath == thumbCacheFolder;
        std::unordered_map<std::string, std::pair<std::time_t, uint64_t>> previousStamps;
        if (keepPreviews) {
            const std::vector<FilerEntry>& listed = filterAllEntries.empty() ? entries : filterAllEntries;
            previousStamps.reserve(listed.size());
            for (const FilerEntry& e : listed) previousStamps[e.path] = {e.modifiedTime, e.size};
        }

        entries.clear();
        effectiveSizesValid = false;
        hoveredIndex = -1;
        lastClickedIndex = -1;
        // Both describe the listing being built now, not the one before it.
        // The host hears of a changed status once the scan is done.
        listingFailureNotice.clear();
        const std::string pendingBefore = listingPendingStatus;
        listingPendingStatus.clear();
        {
            // Files may have changed on disk: forget the folder stats and
            // drop queued / in-flight background walks of the old view.
            std::lock_guard<std::mutex> lk(statsMutex);
            ++statsGeneration;
            statsQueue.clear();
            folderStatsCache.clear();
            aspectQueue.clear();
            // A picture's proportions are kept with its thumbnail on a
            // rescan of the same folder (PruneThumbnailCache drops those of
            // changed files), so the rows keep their heights; a 0 is also
            // the "probe queued" mark, and the queue was just emptied.
            if (keepPreviews) {
                for (auto it = aspectCache.begin(); it != aspectCache.end();)
                    it = it->second == 0.0f ? aspectCache.erase(it) : std::next(it);
            } else {
                aspectCache.clear();
            }
            mediaQueue.clear();
            mediaInfoCache.clear();
            lockQueue.clear();
            lockCache.clear();
            lockHolderQueue.clear();
            lockHoldersAsked.clear();
        }
        // An open question still counting a folder lost its walk with the
        // stats above: queue it again.
        RefreshLiveDialogFacts();
        if (!keepPreviews) DropThumbnailCache();
        thumbCacheFolder = fileListMode ? std::string() : currentPath;

        std::error_code ec;
        // A remote drive's path is the host's to answer (see remoteListing),
        // and is recognised before std::filesystem is asked anything: such a
        // path is not on this machine, so is_directory() could only fail -
        // after however long the OS takes to decide that.
        const bool isRemoteDir = !fileListMode && !currentPath.empty() &&
                                 isRemotePath && isRemotePath(currentPath);
        bool isRealDir = !isRemoteDir && !currentPath.empty() &&
                         fs::is_directory(UltraCanvas::PathFromUtf8(currentPath), ec);
        // Stays false for a remote listing: what it gates - the folder
        // previews, the lock column - reads the local filesystem per entry,
        // which is exactly what a remote drive cannot serve.
        listingIsRealDirectory = fileListMode || isRealDir;
        // What MoveUpFromVanishedFolder needs to tell a deleted folder from
        // a volume that went: the folder, seen real, and its device then.
        // Kept while the same path lists as gone - that is the case it is for.
        if (!fileListMode && isRealDir) {
            if (shownFolderSeenPath != currentPath) {
                shownFolderSeenPath = currentPath;
                shownFolderDevice = FolderDevice(currentPath);
            }
        } else if (fileListMode || shownFolderSeenPath != currentPath) {
            shownFolderSeenPath.clear();
            shownFolderDevice = 0;
        }

        // Watch first, read second. Started after the read, the watch missed
        // whatever the folder did while it was being read - a file saved into
        // a folder just opened stayed invisible until something else changed.
        // Started here, such a change is reported and lists the folder once
        // more. A rescan of the folder already watched keeps its watch, so this
        // costs nothing on a Refresh().
        if (!fileListMode && isRealDir) WatchFolder(currentPath);

        // What this listing leaves out, for the hidden-items notice: the
        // hidden entries filtered below, plus the subfolders a curated home
        // folder keeps back. Counted while the listing is built - afterwards
        // the entries that were dropped are gone.
        int heldBack = 0;

        if (fileListMode) {
            for (const std::string& p : fileListPaths) {
                FilerEntry e;
                if (!StatEntryForPath(p, e)) continue;
                if (e.isHidden && !showHiddenFiles) { ++heldBack; continue; }
                entries.push_back(std::move(e));
            }
        } else if (isRealDir) {
            // A prefetched listing (navigation only) skips the directory scan
            // entirely; it holds hidden entries too, so it serves either
            // hidden-files setting. A miss or a stale hit scans normally.
            std::vector<FilerEntry> listing;
            bool fromCache = usePrefetched && folderPrefetchEnabled &&
                             TakePrefetchedListing(currentPath, listing);
            if (!fromCache)
                ScanRealDirectory(currentPath, showHiddenFiles, listing,
                                  &heldBack);
            if (fromCache && !showHiddenFiles) {
                for (FilerEntry& e : listing) {
                    if (e.isHidden) { ++heldBack; continue; }
                    entries.push_back(std::move(e));
                }
            } else {
                entries = std::move(listing);
            }
        } else if (isRemoteDir) {
            // A remote drive. The host answers from what it already holds; an
            // empty listing with no error is the "still fetching" case, and
            // the Refresh() it posts when the data lands brings us back here.
            std::vector<FilerEntry> listing;
            std::string error;
            if (!remoteListing ||
                !remoteListing(currentPath, listing, error)) {
                if (!error.empty()) {
                    ReportError(error);
                    // Nothing is known about this folder, least of all that
                    // it is empty: the display says why instead.
                    listingFailureNotice = error;
                }
            } else {
                for (FilerEntry& e : listing) {
                    if (e.isHidden && !showHiddenFiles) { ++heldBack; continue; }
                    // The host supplies the facts it knows; the type
                    // information is derived here, the way the archive branch
                    // below derives it, so a remote file gets the same icon
                    // and category as a local one of the same name.
                    e.extension = e.isDirectory ? "" : LowerExtension(e.name);
                    ApplyEntryTypeInfo(e);
                    entries.push_back(std::move(e));
                }
                // "Nothing yet" and "nothing at all" look the same in the
                // listing, and so do "as it is" and "as it was, being
                // fetched again": the host's status line tells them apart.
                if (remoteListingStatus)
                    listingPendingStatus = remoteListingStatus(currentPath);
            }
        }
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        else if (!currentPath.empty()) {
            // Not a real directory: let VirtualFS list it (an archive interior —
            // "/path/archive.zip" or a path inside one). VirtualFS registers
            // its providers in Initialize(); without it every archive lists
            // as empty, so make sure it ran (idempotent, cheap after the
            // first call).
            if (!UltraCanvasVirtualFSBridge::Initialize()) {
                ReportError(TrF("Archives cannot be read: {0}",
                                UltraCanvasVirtualFSBridge::GetLastError()));
            }
            for (const VirtualFS::VirtualFSEntry& v
                 : VirtualFS::VirtualFS_ListDirectory(currentPath)) {
                FilerEntry e;
                e.name = v.name;
                // v.path is the archive-internal path ("media/photo.jpg");
                // the widget needs the full virtual path so navigation and
                // file operations can resolve the entry again.
                e.path = (!currentPath.empty() && currentPath.back() == '/')
                             ? currentPath + v.name
                             : currentPath + "/" + v.name;
                e.isDirectory = v.IsDirectory();
                e.isSymlink = v.IsSymlink();
                e.isHidden = v.isHidden;
                e.isReadOnly = v.isReadOnly;
                e.isArchive = v.isArchive;
                e.archiveExecutable = v.IsFile() && (v.permissions & 0111) != 0;
                e.size = v.size;
                e.compressedSize = v.compressedSize;
                e.modifiedTime = ParseIso8601(v.modifiedTime);
                e.createdTime = ParseIso8601(v.createdTime);
                e.extension = e.isDirectory ? "" : LowerExtension(e.name);
                ApplyEntryTypeInfo(e);
                if (e.isHidden && !showHiddenFiles) { ++heldBack; continue; }
                entries.push_back(std::move(e));
            }
            if (entries.empty()) {
                // An unreadable archive and a genuinely empty one both produce
                // an empty listing. When the path denotes the archive itself,
                // ask the provider layer which case it is, so a failed open
                // (no provider for the format, corrupt or password-protected
                // file) is reported instead of masquerading as "(empty folder)".
                auto resolved = VirtualFS::VirtualFSPath::Resolve(currentPath);
                if (!resolved.archiveStack.empty() && !resolved.isInsideArchive &&
                    VirtualFS::VirtualFS_GetArchiveInfo(currentPath).path.empty()) {
                    ReportError(TrF("Cannot read the archive {0}", currentPath));
                }
            }
        }
#endif

        // Curated home folder (SetCuratedHomeFolder): the home folder's
        // display shows its main folders and its files, nothing else — the
        // profile clutter ("3D Objects", "Saved Games", the working folders)
        // stays out, matching the folder tree. A main folder that physically
        // lives elsewhere (a Documents redirected into OneDrive) is listed by
        // its real path. Hidden-files ON means "show me everything" and
        // suspends the curation entirely.
        if (isRealDir && !fileListMode && !showHiddenFiles &&
            !curatedHomePath.empty() &&
            CuratedIdentityKey(currentPath) == CuratedIdentityKey(curatedHomePath)) {
            std::unordered_set<std::string> curated;
            for (const std::string& p : curatedHomeFolders)
                curated.insert(CuratedIdentityKey(p));
            std::unordered_set<std::string> present;
            std::vector<FilerEntry> kept;
            kept.reserve(entries.size());
            for (FilerEntry& e : entries) {
                if (e.isDirectory) {
                    const std::string key = CuratedIdentityKey(e.path);
                    if (!curated.count(key)) { ++heldBack; continue; }
                    present.insert(key);
                }
                kept.push_back(std::move(e));
            }
            entries = std::move(kept);
            for (const std::string& p : curatedHomeFolders) {
                if (present.count(CuratedIdentityKey(p))) continue;
                FilerEntry e;
                if (StatEntryForPath(p, e) && e.isDirectory)
                    entries.push_back(std::move(e));
            }
        }

        // Ignored names (SetIgnoredNamePatterns): the clutter a system leaves
        // under an ordinary, unhidden name. Left out of the display only -
        // the entries are still there, and a file-list display (a search) is
        // exempt, since a search is a question the user asked. Show-hidden-
        // files suspends this too: it means "show me everything".
        int ignored = 0;
        if (!fileListMode && !showHiddenFiles && !ignoredNamePatterns.empty() &&
            (ignoredPatternsFolder.empty() ||
             CuratedIdentityKey(currentPath) ==
                     CuratedIdentityKey(ignoredPatternsFolder))) {
            std::vector<FilerEntry> kept;
            kept.reserve(entries.size());
            for (FilerEntry& e : entries) {
                bool drop = false;
                for (const std::string& pattern : ignoredNamePatterns) {
                    if (!GlobMatchesName(e.name, pattern)) continue;
                    drop = true;
                    break;
                }
                if (drop) { ++ignored; continue; }
                kept.push_back(std::move(e));
            }
            entries = std::move(kept);
            heldBack += ignored;
        }

        // The host's own idea of what belongs in the listing (SetEntryFilter):
        // a file picker's type filter. Not "hidden", so it counts nowhere.
        if (entryFilter) {
            entries.erase(std::remove_if(entries.begin(), entries.end(),
                                         [this](const FilerEntry& e) {
                                             return !entryFilter(e);
                                         }),
                          entries.end());
        }

        // Showing everything holds nothing back, whatever the scan counted
        // (a prefetched listing carries the hidden entries, and the curation
        // is suspended) - so the notice has nothing to offer either.
        hiddenItemCount = showHiddenFiles ? 0 : heldBack;
        ignoredItemCount = showHiddenFiles ? 0 : ignored;

        for (FilerEntry& e : entries) DecorateEntry(e);

        // A file type filter (a dialog's "Images (*.png, *.jpg)") goes first:
        // the listing the name filter keeps beside itself must never hold a
        // file the type filter hid, or widening the name filter would bring
        // it back.
        typeFilteredCount = 0;
        ApplyFileTypeFilter(entries);

        // A live name filter narrows the listing; the full scan is kept so
        // the filter can be widened or dropped without another disk scan.
        if (!nameFilter.empty()) {
            filterAllEntries = entries;
            ApplyNameFilterToEntries();
        } else {
            filterAllEntries.clear();
        }

        SortEntries();

        if (keepPreviews) {
            // What is still listed, with the stamp it had: its previews stay.
            // What changed (same name, new size or time) is decoded again in
            // the background, keeping its old picture until the new one is in.
            std::unordered_set<std::string> unchanged, changed;
            const std::vector<FilerEntry>& listed = filterAllEntries.empty() ? entries : filterAllEntries;
            for (const FilerEntry& e : listed) {
                auto it = previousStamps.find(e.path);
                if (it == previousStamps.end()) continue;
                if (it->second.first == e.modifiedTime && it->second.second == e.size)
                    unchanged.insert(e.path);
                else
                    changed.insert(e.path);
            }
            PruneThumbnailCache(unchanged, changed);
        }

        // A delete that wiped out the whole selection left the entry that
        // inherits it here (SetSelectNextAfterDelete): it replaces the restore
        // below, so the new selection is in place before onFolderRefreshed
        // fires and a host feeding a preview from it never sees an empty one.
        if (!selectAfterScanPath.empty()) {
            const std::string wanted = selectAfterScanPath;
            selectAfterScanPath.clear();
            selection.clear();
            for (size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].path != wanted) continue;
                selection.push_back(i);
                lastClickedIndex = static_cast<int>(i);
                // Deferred reveal: the layout is rebuilt below, and the host
                // may narrow the widget in the same frame (its preview pane
                // stays open), so the scroll uses the new geometry.
                pendingRevealEntry = static_cast<int>(i);
                break;
            }
            FireSelectionChanged();
        } else {
            // Restore the selection on the entries that are still there. Files
            // that vanished (moved away, deleted elsewhere) drop out of it,
            // which is a real selection change and is reported.
            std::vector<size_t> restored;
            for (size_t i = 0; i < entries.size(); ++i) {
                if (selectedPaths.count(entries[i].path)) {
                    restored.push_back(i);
                }
            }
            bool changed = restored.size() != selectedPaths.size();
            selection.swap(restored);
            if (changed) FireSelectionChanged();
        }

        if (!renamedTo.empty()) {
            for (size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].path != renamedTo) continue;
                pendingRevealEntry = static_cast<int>(i);
                // Shift-range anchor, but only when it really is selected —
                // an icon-menu rename leaves the selection where it was.
                if (std::find(selection.begin(), selection.end(), i)
                    != selection.end()) {
                    lastClickedIndex = static_cast<int>(i);
                }
                break;
            }
        }

        InvalidateFilerLayout();
        UpdateFilterEmptyButton();
        UpdateHiddenNoticeButton();
        RequestRedraw();

        // The folder is on screen — line up its subfolders for the prefetch
        // worker so entering one of them can skip the cold scan.
        if (!fileListMode && isRealDir) QueueFolderPrefetch();

        // And its distinct file extensions for the "Open with >" prewarm, so
        // a right-click finds the OS application lists already resolved.
        if (systemOpenWith) {
            std::unordered_set<std::string> distinct;
            for (const FilerEntry& e : entries)
                if (!e.isDirectory && !e.extension.empty())
                    distinct.insert(e.extension);
            if (!distinct.empty())
                FileAssociations::PrewarmExtensionsAsync(
                        {distinct.begin(), distinct.end()});
        }

        // Point the folder watch at what is now on screen. A real folder is
        // already watched (see above) and this keeps that watch; anything else
        // - a file list, an archive interior, a remote drive - stops it.
        WatchFolder((fileListMode || !isRealDir) ? std::string() : currentPath);

        if (listingPendingStatus != pendingBefore && onListingPendingChanged)
            onListingPendingChanged(listingPendingStatus);

        // The listing itself changed (entries added / removed / renamed) —
        // hosts use this to refresh what they show about the folder.
        if (onFolderRefreshed) onFolderRefreshed();

        // A folder New Folder asked a drive for: once the server has made it
        // and it is listed, its name is put up for editing, as a local new
        // folder's is at once. Only in the folder it was made in, and not
        // after the user has had time to move on to other things.
        if (!renameWhenListedName.empty()) {
            const bool expired = std::chrono::steady_clock::now() - renameWhenListedSince >
                                 kRenameWhenListedFor;
            if (expired || currentPath != renameWhenListedFolder || fileListMode) {
                renameWhenListedName.clear();
            } else {
                for (size_t i = 0; i < entries.size(); ++i) {
                    if (!entries[i].isDirectory || entries[i].name != renameWhenListedName) continue;
                    renameWhenListedName.clear();
                    if (renamingIndex < 0) StartRename(i);
                    break;
                }
            }
        }

        // A file the host asked to see as soon as it is listed: scrolled to
        // once the layout of this listing is built (EnsureLayout).
        if (!revealWhenListedPath.empty()) {
            const std::string wanted = std::move(revealWhenListedPath);
            revealWhenListedPath.clear();
            for (size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].path != wanted) continue;
                pendingRevealEntry = static_cast<int>(i);
                break;
            }
        }
    }

    void UltraCanvasFilerWidget::RevealWhenListed(const std::string& path) {
        revealWhenListedPath = path;
    }

    bool UltraCanvasFilerWidget::IsEntryOnScreen(const std::string& path) {
        if (path.empty()) return false;
        EnsureLayout();   // the items below are of the entries as listed now
        auto b = GetLocalBounds();
        const bool horizontal = IsHorizontal();
        // The band a file can be seen in, as CaptureScrollAnchor measures it.
        const int viewLead = (!horizontal && viewType == FilerViewType::Details)
                                ? detailsHeaderHeight : 0;
        const int viewEnd  = horizontal ? static_cast<int>(b.width)
                                        : static_cast<int>(b.height) - InfoBarHeight();
        // Where a glide in flight is heading, as ScrollEntryIntoView measures:
        // an entry just revealed counts as on screen before it has arrived.
        const int scroll = static_cast<int>(std::lround(
                horizontal ? scrollAnimX.PendingValue() : scrollAnimY.PendingValue()));
        for (const ItemLayout& it : items) {
            if (it.entryIndex >= entries.size() || entries[it.entryIndex].path != path) continue;
            const int lead = (horizontal ? it.rect.x : it.rect.y) - scroll;
            const int size = horizontal ? it.rect.width : it.rect.height;
            return lead + size > viewLead && lead < viewEnd;
        }
        return false;
    }

    void UltraCanvasFilerWidget::SortEntries() {
        // A file list whose order is the information it carries (see
        // SetFileListOrderPreserved) is left exactly as it was handed over.
        if (fileListMode && preserveFileListOrder) return;
        const FilerSortField field = sortField;
        const bool asc = sortAscending;
        std::stable_sort(entries.begin(), entries.end(),
                         [field, asc](const FilerEntry& a, const FilerEntry& b) {
            // Folders always list before files, regardless of direction.
            if (a.isDirectory != b.isDirectory) return a.isDirectory;
            int cmp = 0;
            switch (field) {
                case FilerSortField::Name:
                    cmp = CompareNoCase(a.name, b.name);
                    break;
                case FilerSortField::Size:
                    cmp = a.size < b.size ? -1 : (a.size > b.size ? 1 : 0);
                    break;
                case FilerSortField::Type:
                    cmp = CompareNoCase(a.typeName, b.typeName);
                    break;
                case FilerSortField::ModifiedDate:
                    cmp = a.modifiedTime < b.modifiedTime ? -1
                        : (a.modifiedTime > b.modifiedTime ? 1 : 0);
                    break;
                case FilerSortField::CreatedDate:
                    cmp = a.createdTime < b.createdTime ? -1
                        : (a.createdTime > b.createdTime ? 1 : 0);
                    break;
            }
            if (cmp == 0) cmp = CompareNoCase(a.name, b.name);
            return asc ? cmp < 0 : cmp > 0;
        });
    }

    void UltraCanvasFilerWidget::EnsureEffectiveSizes() {
        if (effectiveSizesValid) return;
        // Directory weights come from the async folder stats: not-yet-walked
        // folders keep weight 0 for now and the layout reflows when their
        // background walk lands (PostFolderStatsRedraw invalidates us).
        bool allReady = true;
        for (FilerEntry& e : entries) {
            e.effectiveSize = e.size;
            if (!e.isDirectory) continue;
            FolderStats st = GetFolderStats(e.path);
            if (st.ready) e.effectiveSize = st.bytes;
            else allReady = false;
        }
        effectiveSizesValid = allReady;
    }

    // ===== VIEW SETTINGS =====
    void UltraCanvasFilerWidget::SetViewType(FilerViewType type) {
        if (viewType == type) return;
        viewType = type;
        CancelScrollAnimations();
        scrollOffsetX = scrollOffsetY = 0;
        CancelRename();
        CancelPendingRename();
        // The old view's splitters are gone; their hit strips are rebuilt by
        // the next frame.
        EndColumnSplitterDrag();
        hoveredSplitter = -1;
        columnSplitters.clear();
        HideHoverTooltip();
        DropThumbnailCache();   // tile size changed; free the old-size pixmaps
        InvalidateFilerLayout();
        RequestRedraw();
        if (onViewTypeChanged) onViewTypeChanged(viewType);
    }

    void UltraCanvasFilerWidget::SetSort(FilerSortField field, bool ascending) {
        if (sortField == field && sortAscending == ascending) return;
        sortField = field;
        sortAscending = ascending;
        SortEntries();
        InvalidateFilerLayout();
        RequestRedraw();
        if (onSortChanged) onSortChanged(sortField, sortAscending);
    }

    void UltraCanvasFilerWidget::SetShowHiddenFiles(bool show) {
        if (showHiddenFiles == show) return;
        showHiddenFiles = show;
        Refresh();
    }

    void UltraCanvasFilerWidget::SetCuratedHomeFolder(const std::string& homePath,
                                                      std::vector<std::string> mainFolders) {
        // Hosts re-apply their settings wholesale; only a real change is
        // worth the rescan a Refresh costs.
        if (curatedHomePath == homePath && curatedHomeFolders == mainFolders)
            return;
        curatedHomePath = homePath;
        curatedHomeFolders = std::move(mainFolders);
        Refresh();
    }

    void UltraCanvasFilerWidget::SetHoverIconMenuEnabled(bool enabled) {
        hoverIconMenu = enabled;
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetFolderPreviewsEnabled(bool enabled) {
        if (folderPreviews == enabled) return;
        folderPreviews = enabled;
        // The listings and the pictures they led to stay cached: switching
        // the previews off and on again must not re-list every folder on
        // screen. Off, the draw pass simply never asks for them.
        RequestRedraw();
        NotifyDisplayFormatsChanged();
    }

    void UltraCanvasFilerWidget::SetSelectionInfoVisible(bool visible) {
        if (showSelectionInfo == visible) return;
        showSelectionInfo = visible;
        InvalidateFilerLayout();   // the bar changes the content area height
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetDatasetField(FilerDatasetField field, bool on) {
        uint32_t bit = static_cast<uint32_t>(field);
        uint32_t next = on ? (datasetFields | bit) : (datasetFields & ~bit);
        SetDatasetFields(next);
    }

    bool UltraCanvasFilerWidget::IsDatasetFieldEnabled(FilerDatasetField field) const {
        return (datasetFields & static_cast<uint32_t>(field)) != 0;
    }

    void UltraCanvasFilerWidget::SetDatasetFields(uint32_t mask) {
        if (datasetFields == mask) return;
        datasetFields = mask;
        // Each enabled field adds a caption line, so the tile height changes.
        InvalidateFilerLayout();
        RequestRedraw();
    }

    // ===== SELECTIVE PREVIEWS =====
    FilerPreviewType UltraCanvasFilerWidget::PreviewTypeOf(const FilerEntry& e) {
        if (e.isDirectory) return FilerPreviewType::NonePreview;
        return PreviewTypeForFile(e.extension, e.category);
    }

    bool UltraCanvasFilerWidget::PreviewAllowed(
            const FilerEntry& e, uint32_t kinds,
            const std::set<std::string>& disabled) {
        const FilerPreviewType type = PreviewTypeOf(e);
        // Entries of no preview kind (folders, audio, archives, programs) are
        // never gated: a host that attached an explicit thumbnail to one still
        // gets it drawn, and a folder is always worth a detail pane.
        if (type == FilerPreviewType::NonePreview) return true;
        if ((kinds & static_cast<uint32_t>(type)) == 0) return false;
        return disabled.find(e.extension) == disabled.end();
    }

    bool UltraCanvasFilerWidget::ThumbnailEnabledFor(const FilerEntry& e) const {
        return PreviewAllowed(e, thumbnailKinds, disabledThumbnailFormats);
    }

    bool UltraCanvasFilerWidget::DetailViewEnabledFor(const FilerEntry& e) const {
        return PreviewAllowed(e, detailViewKinds, disabledDetailViewFormats);
    }

    void UltraCanvasFilerWidget::SetThumbnailKind(FilerPreviewType type, bool on) {
        const uint32_t bit = static_cast<uint32_t>(type);
        SetThumbnailKinds(on ? (thumbnailKinds | bit) : (thumbnailKinds & ~bit));
    }

    bool UltraCanvasFilerWidget::IsThumbnailKindEnabled(FilerPreviewType type) const {
        return (thumbnailKinds & static_cast<uint32_t>(type)) != 0;
    }

    void UltraCanvasFilerWidget::SetDetailViewKind(FilerPreviewType type, bool on) {
        const uint32_t bit = static_cast<uint32_t>(type);
        SetDetailViewKinds(on ? (detailViewKinds | bit) : (detailViewKinds & ~bit));
    }

    bool UltraCanvasFilerWidget::IsDetailViewKindEnabled(FilerPreviewType type) const {
        return (detailViewKinds & static_cast<uint32_t>(type)) != 0;
    }

    void UltraCanvasFilerWidget::SetThumbnailFormatEnabled(
            const std::string& extension, bool on) {
        const std::string ext = NormalizedFormatExtension(extension);
        if (ext.empty()) return;
        const bool changed = on ? (disabledThumbnailFormats.erase(ext) > 0)
                                : disabledThumbnailFormats.insert(ext).second;
        if (!changed) return;
        // A tile that falls back to the type glyph fills its square again, so
        // the shrink-to-image row heights of the thumbnail grid change with it.
        InvalidateFilerLayout();
        RequestRedraw();
        NotifyDisplayFormatsChanged();
    }

    bool UltraCanvasFilerWidget::IsThumbnailFormatEnabled(
            const std::string& extension) const {
        const std::string ext = NormalizedFormatExtension(extension);
        return disabledThumbnailFormats.find(ext) == disabledThumbnailFormats.end();
    }

    void UltraCanvasFilerWidget::SetDetailViewFormatEnabled(
            const std::string& extension, bool on) {
        const std::string ext = NormalizedFormatExtension(extension);
        if (ext.empty()) return;
        const bool changed = on ? (disabledDetailViewFormats.erase(ext) > 0)
                                : disabledDetailViewFormats.insert(ext).second;
        if (!changed) return;
        // Nothing of this widget is drawn from it — the host reads the answer
        // when its selection changes — so there is nothing to repaint here.
        NotifyDisplayFormatsChanged();
    }

    bool UltraCanvasFilerWidget::IsDetailViewFormatEnabled(
            const std::string& extension) const {
        const std::string ext = NormalizedFormatExtension(extension);
        return disabledDetailViewFormats.find(ext) == disabledDetailViewFormats.end();
    }

    std::vector<std::string>
    UltraCanvasFilerWidget::GetDisabledThumbnailFormats() const {
        return {disabledThumbnailFormats.begin(), disabledThumbnailFormats.end()};
    }

    void UltraCanvasFilerWidget::SetDisabledThumbnailFormats(
            const std::vector<std::string>& exts) {
        std::set<std::string> next;
        for (const std::string& e : exts) {
            const std::string ext = NormalizedFormatExtension(e);
            if (!ext.empty()) next.insert(ext);
        }
        if (next == disabledThumbnailFormats) return;
        disabledThumbnailFormats = std::move(next);
        InvalidateFilerLayout();
        RequestRedraw();
        NotifyDisplayFormatsChanged();
    }

    std::vector<std::string>
    UltraCanvasFilerWidget::GetDisabledDetailViewFormats() const {
        return {disabledDetailViewFormats.begin(), disabledDetailViewFormats.end()};
    }

    void UltraCanvasFilerWidget::SetDisabledDetailViewFormats(
            const std::vector<std::string>& exts) {
        std::set<std::string> next;
        for (const std::string& e : exts) {
            const std::string ext = NormalizedFormatExtension(e);
            if (!ext.empty()) next.insert(ext);
        }
        if (next == disabledDetailViewFormats) return;
        disabledDetailViewFormats = std::move(next);
        NotifyDisplayFormatsChanged();
    }

    const char* UltraCanvasFilerWidget::PreviewTypeLabel(FilerPreviewType type) {
        switch (type) {
            case FilerPreviewType::Bitmaps:        return "Bitmaps";
            case FilerPreviewType::VectorGraphics: return "Vector graphics";
            case FilerPreviewType::Models3D:       return "3D";
            case FilerPreviewType::PDF:            return "PDF";
            case FilerPreviewType::Text:           return "Text";
            case FilerPreviewType::Docs:           return "Docs";
            case FilerPreviewType::Spreadsheets:   return "Spreadsheets";
            case FilerPreviewType::Videos:         return "Videos";
            case FilerPreviewType::Audio:          return "Audio";
            case FilerPreviewType::Fonts:          return "Fonts";
            default:                               return "";
        }
    }

    std::string UltraCanvasFilerWidget::PreviewTypeText(FilerPreviewType type) {
        switch (type) {
            case FilerPreviewType::Bitmaps:        return Tr("Bitmaps");
            case FilerPreviewType::VectorGraphics: return Tr("Vector graphics");
            case FilerPreviewType::Models3D:       return Tr("3D");
            case FilerPreviewType::PDF:            return "PDF";
            case FilerPreviewType::Text:           return Tr("Text");
            case FilerPreviewType::Docs:           return Tr("Docs");
            case FilerPreviewType::Spreadsheets:   return Tr("Spreadsheets");
            case FilerPreviewType::Videos:         return Tr("Videos");
            case FilerPreviewType::Audio:          return Tr("Audio");
            case FilerPreviewType::Fonts:          return Tr("Fonts");
            default:                               return std::string();
        }
    }

    const std::vector<FilerPreviewType>&
    UltraCanvasFilerWidget::AllPreviewTypes() {
        static const std::vector<FilerPreviewType> types = {
            FilerPreviewType::Bitmaps,      FilerPreviewType::VectorGraphics,
            FilerPreviewType::Models3D,     FilerPreviewType::PDF,
            FilerPreviewType::Text,         FilerPreviewType::Docs,
            FilerPreviewType::Spreadsheets, FilerPreviewType::Videos,
            FilerPreviewType::Audio,        FilerPreviewType::Fonts,
        };
        return types;
    }

    // ===== THE "LIST OF FILES" =====
    std::vector<FilerFormatInfo> UltraCanvasFilerWidget::GetPreviewableFormats() {
        std::map<std::string, FilerFormatInfo> byExtension;
        auto add = [&byExtension](const std::string& ext, const std::string& label,
                                  FilerFileCategory category) {
            if (ext.empty() || byExtension.count(ext)) return;
            const FilerPreviewType kind = PreviewTypeForFile(ext, category);
            if (kind == FilerPreviewType::NonePreview) return;
            FilerFormatInfo info;
            info.extension = ext;
            info.label     = label;
            info.kind      = kind;
            info.thumbnailSupported = ThumbnailProducibleFor(ext, kind);
            byExtension.emplace(ext, std::move(info));
        };
        // The widget's own table first — it carries the readable names — then
        // whatever else the FileLoader inventory reports for this build, so a
        // format a plugin registered is listed without the widget knowing it.
        for (const auto& [ext, info] : ExtensionTypeMap())
            add(ext, info.label, info.category);
        for (const MediaFormatInfo& f : UltraCanvasSupportedFormats::GetAll()) {
            const FilerFileCategory c = CategoryFromMediaCategory(f.category);
            add(f.extension, f.description, c);
            for (const std::string& alias : f.aliases) add(alias, f.description, c);
        }
        // Then every source-text extension the syntax highlighter knows, so
        // Display > Thumbnails > Text has a switch for each of them. Only
        // where nothing above claimed the extension (add() keeps the first),
        // and only as Text where that is what the display will treat it as.
        for (const auto& [ext, language] : SourceTextExtensions()) {
            if (FilerCategoryForExtension(ext) != FilerFileCategory::Text) continue;
            // One switch covers every language a shared extension can be,
            // so its label names them all: "VBA / LaTeX".
            std::string label = language;
            const auto& shared = SyntaxTokenizer::SharedExtensionLanguages(ext);
            if (!shared.empty()) {
                label.clear();
                for (const std::string& name : shared)
                    label += (label.empty() ? "" : " / ") + name;
            }
            add(ext, label, FilerFileCategory::Text);
        }
        std::vector<FilerFormatInfo> out;
        out.reserve(byExtension.size());
        for (auto& [ext, info] : byExtension) out.push_back(info);
        // Grouped by kind (the order the enum declares), extensions sorted
        // inside each group — the order a settings list wants to show.
        std::stable_sort(out.begin(), out.end(),
                         [](const FilerFormatInfo& a, const FilerFormatInfo& b) {
            if (a.kind != b.kind)
                return static_cast<uint32_t>(a.kind) < static_cast<uint32_t>(b.kind);
            return a.extension < b.extension;
        });
        return out;
    }

    void UltraCanvasFilerWidget::NotifyDisplayFormatsChanged() {
        if (onDisplayFormatsChanged) onDisplayFormatsChanged();
    }

    // ===== FILE EXTENSIONS =====
    // Whether a drawn name keeps its extension, and the tag a thumbnail tile
    // carries instead of it. Both only change what is painted: `FilerEntry`
    // keeps the real name throughout, so renaming, sorting and every file
    // operation are untouched by either switch.

    void UltraCanvasFilerWidget::SetFileExtensionsInNames(bool on) {
        if (fileExtensionsInNames == on) return;
        fileExtensionsInNames = on;
        // A shorter name may fit a tile caption in fewer lines, which is what
        // sizes the rows of the thumbnail grids.
        InvalidateFilerLayout();
        RequestRedraw();
        NotifyDisplayFormatsChanged();
    }

    void UltraCanvasFilerWidget::SetExtensionBadge(FilerExtensionBadge badge) {
        if (extensionBadge == badge) return;
        extensionBadge = badge;
        // The tag is painted over the icon box, so nothing is relaid out.
        RequestRedraw();
        NotifyDisplayFormatsChanged();
    }

    void UltraCanvasFilerWidget::SetCaptionMaxLines(int lines) {
        lines = std::max(0, lines);
        if (style.captionMaxLines == lines) return;
        style.captionMaxLines = lines;
        // The caption band of a row is its deepest wrapped name, so the grid
        // is laid out again with the new limit.
        InvalidateFilerLayout();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetFavoriteMarkProvider(
            std::function<bool(const FilerEntry&)> provider) {
        const bool hadGutter = FavoriteMarkGutter() > 0;
        favoriteMarkProvider = std::move(provider);
        // The row views move their icon right to make room for the heart, so
        // gaining or losing the provider is a relayout, not just a repaint.
        if (hadGutter != (FavoriteMarkGutter() > 0)) InvalidateFilerLayout();
        RequestRedraw();
    }

    const char* UltraCanvasFilerWidget::ExtensionBadgeLabel(
            FilerExtensionBadge badge) {
        switch (badge) {
            case FilerExtensionBadge::Bar:  return "Bar";
            case FilerExtensionBadge::Icon: return "Icon";
            default:                        return "None";
        }
    }

    const std::vector<FilerExtensionBadge>&
    UltraCanvasFilerWidget::AllExtensionBadges() {
        static const std::vector<FilerExtensionBadge> all = {
            FilerExtensionBadge::NoneBadge,
            FilerExtensionBadge::Bar,
            FilerExtensionBadge::Icon,
        };
        return all;
    }

    void UltraCanvasFilerWidget::SetFileIconStyle(FilerFileIconStyle style) {
        if (fileIconStyle == style) return;
        fileIconStyle = style;
        // Switching back to the simple icons frees what the host answered;
        // switching to them resolves the visible types on the next frames.
        DropHostIconCache();
        // Only what is painted inside the icon boxes changes - the boxes
        // themselves keep their geometry, so nothing is relaid out.
        RequestRedraw();
        NotifyDisplayFormatsChanged();
    }

    bool UltraCanvasFilerWidget::AreHostFileIconsAvailable() {
        return HostFileIconsAvailable();
    }

    const char* UltraCanvasFilerWidget::FileIconStyleLabel(
            FilerFileIconStyle style) {
        switch (style) {
            case FilerFileIconStyle::HostOperatingSystem:
                return "Host OS icons";
            default:
                return "UltraFiler simple";
        }
    }

    const std::vector<FilerFileIconStyle>&
    UltraCanvasFilerWidget::AllFileIconStyles() {
        static const std::vector<FilerFileIconStyle> all = {
            FilerFileIconStyle::Simple,
            FilerFileIconStyle::HostOperatingSystem,
        };
        return all;
    }

    void UltraCanvasFilerWidget::RefreshHostIcons() {
        // The host's own lookups first - the theme it resolved names
        // against may be a different theme now - then what we held of them.
        RefreshHostFileIcons();
        DropHostIconCache();
        RequestRedraw();
    }

    std::string UltraCanvasFilerWidget::FormatSizeText(uint64_t bytes) {
        return FormatSize(bytes);
    }

    std::string UltraCanvasFilerWidget::ExtensionTagOf(const FilerEntry& e) {
        if (e.isDirectory) return "";
        return LooksLikeFileExtension(e.extension) ? e.extension : std::string();
    }

    Color UltraCanvasFilerWidget::EntryColorOf(const FilerEntry& e) {
        // A directory is coloured by what it is and never by a dot in its
        // name: a folder called "render.mp4" is a folder, not a video. That
        // also keeps a bundle (a directory the platform presents as one
        // object) on its application colour.
        if (e.isDirectory) return CategoryColor(e.category);
        // A shortcut has the category of what it points at but its own
        // extension (.lnk, .desktop), which no ladder ranks - so it lands on
        // that category's colour, which is exactly the target's family.
        return FormatColor(e.extension, e.category);
    }

    Color UltraCanvasFilerWidget::EntryCaptionInkOf(const FilerEntry& e) {
        const bool dark = e.isDirectory
                                  ? CategoryUsesDarkInk(e.category)
                                  : FormatUsesDarkInk(e.extension, e.category);
        return dark ? Color(28, 28, 34, 255) : Color(255, 255, 255, 255);
    }

    Color UltraCanvasFilerWidget::FormatColorOf(const std::string& extension,
                                                FilerFileCategory category) {
        return FormatColor(extension, category);
    }

    std::string UltraCanvasFilerWidget::DisplayNameOf(const FilerEntry& e) const {
        // What the host calls this entry wins over every rule below: it is the
        // only one of them that knows the entry means something other than a
        // file of that name (UltraFiler's Computer page shows the home folder
        // as "Home" rather than under the account it is named after).
        if (displayNameProvider) {
            const std::string provided = displayNameProvider(e);
            if (!provided.empty()) return RepairLegacyEncodedName(provided);
        }
        // A launcher that carries its own name is shown by it: the file name
        // of a desktop entry is an id nobody reads
        // ("org.mozilla.firefox.desktop"), while its Name= is what the menus
        // of the machine call it. Only the drawn name changes — renaming,
        // sorting and every file operation still use the real one.
        if (!e.linkDisplayName.empty()) return RepairLegacyEncodedName(e.linkDisplayName);
        // A name on disk is whatever bytes the program that made it wrote; one
        // written in a legacy code page ("Namens\xE4nderung" from an old
        // Latin-1 tool, "Namens\x84nderung" out of a ZIP made on Windows) is
        // not UTF-8, and drawn as it is each such byte became U+FFFD —
        // "Namens\uFFFDnderung". Show it decoded; the file is still reached by
        // e.name / e.path, its real bytes. UTF-8 names (Thai, Cyrillic, CJK)
        // pass through unchanged.
        const std::string name = RepairLegacyEncodedName(e.name);
        if (fileExtensionsInNames) return name;
        // Only a plausible file type is dropped: the tail of
        // "UCDemo-Windows-0.3.27-x86_64" is a version, not an extension, and a
        // folder has no extension at all, so every dot in it belongs to it.
        if (ExtensionTagOf(e).empty()) return name;
        const size_t dot = name.find_last_of('.');
        if (dot == std::string::npos || dot == 0) return name;
        return name.substr(0, dot);
    }

    bool UltraCanvasFilerWidget::PreviewFitsRect(const FilerEntry& e,
                                                 const Rect2Di& rect) {
        switch (PreviewTypeOf(e)) {
            case FilerPreviewType::PDF:
            case FilerPreviewType::Models3D:
            // A specimen shrunk into the icon column of a Details row is a
            // smear of ink that says nothing about the face; the type glyph
            // with "TTF" on it says more.
            case FilerPreviewType::Fonts:
                return rect.width >= kContentPreviewMinEdge &&
                       rect.height >= kContentPreviewMinEdge;
            default:
                // Bitmaps, vectors, video poster frames and book covers read
                // fine even in the icon column of a Details row.
                return true;
        }
    }

    void UltraCanvasFilerWidget::SetThumbnailKinds(uint32_t mask) {
        mask &= kFilerAllPreviewTypes;
        if (thumbnailKinds == mask) return;
        thumbnailKinds = mask;
        // A tile that falls back to the type glyph fills its square again, so
        // the shrink-to-image row heights of the thumbnail grid change with it.
        InvalidateFilerLayout();
        RequestRedraw();
        NotifyDisplayFormatsChanged();
    }

    void UltraCanvasFilerWidget::SetDetailViewKinds(uint32_t mask) {
        mask &= kFilerAllPreviewTypes;
        if (detailViewKinds == mask) return;
        detailViewKinds = mask;
        NotifyDisplayFormatsChanged();
    }

    int UltraCanvasFilerWidget::DatasetLineCount() const {
        int n = 0;
        for (uint32_t m = datasetFields; m; m &= (m - 1)) ++n;
        return n;
    }

    int UltraCanvasFilerWidget::DatasetLineHeight() const {
        return static_cast<int>(style.smallFontSize) + 3;
    }

    std::vector<std::string> UltraCanvasFilerWidget::DatasetLinesFor(
            const FilerEntry& e) {
        std::vector<std::string> lines;
        if (datasetFields == 0) return lines;

        auto has = [this](FilerDatasetField f) {
            return (datasetFields & static_cast<uint32_t>(f)) != 0;
        };
        if (has(FilerDatasetField::Size) && !e.isDirectory) {
            lines.push_back(FormatSize(e.size));
        }
        if (has(FilerDatasetField::ModifiedDate) && e.modifiedTime != 0) {
            lines.push_back(FormatTime(e.modifiedTime));
        }
        if (has(FilerDatasetField::CreatedDate) && e.createdTime != 0) {
            lines.push_back(FormatTime(e.createdTime));
        }
        if (has(FilerDatasetField::Attributes)) {
            std::string attrs = EntryAttributeText(e);
            if (!attrs.empty()) lines.push_back(attrs);
        }
        // Length (audio / video) and Dimensions (bitmaps) both come from the
        // lazily-probed, cached media info — gated by category so each only
        // shows where it applies.
        if (has(FilerDatasetField::Length) &&
            (e.category == FilerFileCategory::Audio ||
             e.category == FilerFileCategory::Video)) {
            std::string info = EntryExtraInfo(e);
            if (!info.empty()) lines.push_back(info);
        }
        if (has(FilerDatasetField::Dimensions) &&
            e.category == FilerFileCategory::Image) {
            std::string info = EntryExtraInfo(e);
            if (!info.empty()) lines.push_back(info);
        }
        return lines;
    }

    void UltraCanvasFilerWidget::SetStyle(const FilerStyle& s) {
        StyleSetByHand();
        style = s;
        SetBackgroundColor(style.backgroundColor);
        StyleHiddenNoticeSettingsButton();
        InvalidateFilerLayout();
        RequestRedraw();
    }

    // ===== RESIZABLE COLUMNS =====
    void UltraCanvasFilerWidget::SetDetailsColumnResizeMode(FilerColumnResizeMode mode) {
        if (detailsResizeMode == mode) return;
        detailsResizeMode = mode;
        // Split-pane resizing needs the flexible Name column that keeps the
        // table at the view's width.
        if (mode == FilerColumnResizeMode::SplitWithNeighbour) detailsNameFlexible = true;
        InvalidateFilerLayout();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetColumnResizeEnabled(bool enabled) {
        if (columnResizeEnabled == enabled) return;
        columnResizeEnabled = enabled;
        if (!enabled) {
            EndColumnSplitterDrag();
            hoveredSplitter = -1;
            columnSplitters.clear();
            SetMouseCursor(UCMouseCursor::Default);
        }
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetDetailsColumnVisible(FilerDetailsColumn column, bool visible) {
        const size_t index = static_cast<size_t>(column);
        if (index == 0 || index >= kFilerDetailsColumnCount) return;   // Name stays
        const uint32_t bit = 1u << index;
        const uint32_t next = visible ? (hiddenDetailsColumns & ~bit) : (hiddenDetailsColumns | bit);
        if (next == hiddenDetailsColumns) return;
        hiddenDetailsColumns = next;
        InvalidateFilerLayout();
        RequestRedraw();
    }

    bool UltraCanvasFilerWidget::IsDetailsColumnVisible(FilerDetailsColumn column) const {
        const size_t index = static_cast<size_t>(column);
        if (index >= kFilerDetailsColumnCount) return false;
        return index == 0 || !(hiddenDetailsColumns & (1u << index));
    }

    void UltraCanvasFilerWidget::SetDetailsColumnWidth(FilerDetailsColumn column,
                                                       int pixels) {
        EnsureDetailsColumnWidths();
        size_t index = static_cast<size_t>(column);
        if (index >= kFilerDetailsColumnCount) return;
        int minWidth = (column == FilerDetailsColumn::Name) ? kMinNameColumnWidth
                                                            : kMinColumnWidth;
        int width = std::max(minWidth, pixels);
        if (detailsColumnWidths[index] == width) return;
        // Under PushFollowing a Name width set from code is kept as given;
        // under SplitWithNeighbour Name is derived from what the others leave,
        // so widening it means taking that width from the visible column next
        // to it.
        if (column == FilerDetailsColumn::Name &&
            detailsResizeMode == FilerColumnResizeMode::PushFollowing) {
            detailsNameFlexible = false;
        } else if (column == FilerDetailsColumn::Name) {
            int delta = width - detailsColumnWidths[0];
            const std::vector<size_t> vis = VisibleDetailsSpecIndices();
            size_t next = vis.size() > 1 ? vis[1]
                                         : static_cast<size_t>(FilerDetailsColumn::Size);
            detailsColumnWidths[next] = std::max(kMinColumnWidth,
                                                 detailsColumnWidths[next] - delta);
        }
        detailsColumnWidths[index] = width;
        InvalidateFilerLayout();
        NotifyColumnWidthsChanged();
        RequestRedraw();
    }

    int UltraCanvasFilerWidget::GetDetailsColumnWidth(FilerDetailsColumn column) const {
        size_t index = static_cast<size_t>(column);
        return (index < detailsColumnWidths.size()) ? detailsColumnWidths[index] : 0;
    }

    void UltraCanvasFilerWidget::ResetDetailsColumnWidths() {
        detailsColumnWidths.clear();
        EnsureDetailsColumnWidths();
        detailsNameFlexible = true;   // Name fills the view again
        InvalidateFilerLayout();
        NotifyColumnWidthsChanged();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetListColumnWidth(int pixels) {
        int width = std::max(kMinListColumnWidth, pixels);
        if (style.listColumnWidth == width) return;
        style.listColumnWidth = width;
        InvalidateFilerLayout();
        NotifyColumnWidthsChanged();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetBarSizeNameColumnWidth(int pixels) {
        int width = std::max(kMinColumnWidth, pixels);
        if (barSizeNameWidth == width) return;
        barSizeNameWidth = width;
        InvalidateFilerLayout();
        NotifyColumnWidthsChanged();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetBarSizeValueColumnWidth(int pixels) {
        int width = (pixels <= 0) ? 0 : std::max(kMinColumnWidth, pixels);
        if (barSizeValueWidth == width) return;
        barSizeValueWidth = width;
        InvalidateFilerLayout();
        NotifyColumnWidthsChanged();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetNameTooltipsEnabled(bool enabled) {
        if (nameTooltips == enabled) return;
        nameTooltips = enabled;
        if (!enabled && tooltipTarget == TooltipTarget::ItemName) HideHoverTooltip();
    }

    // ===== SELECTION =====
    std::vector<FilerEntry> UltraCanvasFilerWidget::GetSelectedEntries() const {
        std::vector<FilerEntry> out;
        for (size_t idx : selection)
            if (idx < entries.size()) out.push_back(entries[idx]);
        return out;
    }

    void UltraCanvasFilerWidget::ClearSelection() {
        if (selection.empty()) return;
        selection.clear();
        FireSelectionChanged();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SelectAll() {
        selection.clear();
        for (size_t i = 0; i < entries.size(); ++i) selection.push_back(i);
        FireSelectionChanged();
        RequestRedraw();
    }

    bool UltraCanvasFilerWidget::SelectPath(const std::string& path) {
        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].path != path) continue;
            selection.clear();
            selection.push_back(i);
            lastClickedIndex = static_cast<int>(i);
            EnsureSelectionVisible();
            FireSelectionChanged();
            RequestRedraw();
            return true;
        }
        return false;
    }

    void UltraCanvasFilerWidget::FireSelectionChanged() {
        if (onSelectionChanged) onSelectionChanged(GetSelectedEntries());
    }

    void UltraCanvasFilerWidget::DeselectPathsForModification(
            const std::vector<std::string>& paths) {
        if (selection.empty() || paths.empty()) return;
        std::vector<size_t> keep;
        keep.reserve(selection.size());
        for (size_t idx : selection) {
            if (idx >= entries.size()) continue;
            if (std::find(paths.begin(), paths.end(), entries[idx].path) == paths.end())
                keep.push_back(idx);
        }
        if (keep.size() == selection.size()) return;   // none of them selected
        selection = std::move(keep);
        // Synchronous: a host preview pane closes the file inside this call.
        FireSelectionChanged();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::NotifyFolderModified(const std::string& folderPath) {
        if (!onFolderModified) return;
        // A file list spans many folders, so its "current folder" is not where
        // a change landed — only an explicitly named folder is reported there.
        if (folderPath.empty() && (fileListMode || currentPath.empty())) return;
        onFolderModified(folderPath.empty() ? currentPath : folderPath);
    }

    std::vector<size_t> UltraCanvasFilerWidget::SelectionOrItem(int index) const {
        if (!selection.empty()) return selection;
        if (index >= 0 && index < (int)entries.size())
            return {static_cast<size_t>(index)};
        return {};
    }

    std::vector<FilerEntry> UltraCanvasFilerWidget::SelectionOrEntry(
            size_t entryIndex) const {
        if (entryIndex >= entries.size()) return {};
        if (std::find(selection.begin(), selection.end(), entryIndex)
            != selection.end()) {
            return GetSelectedEntries();
        }
        return {entries[entryIndex]};
    }

    std::vector<FilerEntry> UltraCanvasFilerWidget::SelectionOrAll() const {
        std::vector<FilerEntry> out = GetSelectedEntries();
        if (out.empty()) out = entries;
        return out;
    }

    // ===== CLIPBOARD / FILE OPERATIONS =====
    bool UltraCanvasFilerWidget::ClipboardHasContent() {
        if (!clipboardPaths.empty()) return true;
        // Files copied in another application (text/uri-list), or raw
        // clipboard data — an image or text — that Paste writes as a new
        // file. One format scan instead of per-format queries: on X11 each
        // IsFormatAvailable() is a TARGETS round trip to the selection owner.
        if (UltraCanvasClipboard* cb = GetClipboard()) {
            for (const std::string& f : cb->GetAvailableFormats()) {
                if (f.rfind("image/", 0) == 0 || f.rfind("text/", 0) == 0 ||
                    f == "UTF8_STRING" || f == "STRING" || f == "TEXT") {
                    return true;
                }
            }
        }
        return false;
    }

    bool UltraCanvasFilerWidget::IsCutEntry(const FilerEntry& e) const {
        if (!clipboardCut) return false;
        return std::find(clipboardPaths.begin(), clipboardPaths.end(), e.path)
               != clipboardPaths.end();
    }

    void UltraCanvasFilerWidget::SelectionToClipboard(bool cut) {
        EntriesToClipboard(GetSelectedEntries(), cut);
    }

    void UltraCanvasFilerWidget::EntriesToClipboard(
            const std::vector<FilerEntry>& targets, bool cut) {
        clipboardPaths.clear();
        for (const FilerEntry& e : targets) clipboardPaths.push_back(e.path);
        clipboardCut = cut && !clipboardPaths.empty();
        // Mirror to the system clipboard (text/uri-list + cut/copy marker) so
        // the files can be pasted in other programs - but only what those
        // programs can open. An entry on a drive has no file on this computer
        // yet, and putting its ultracloud:// path on the system clipboard
        // offers every other application a path it cannot resolve. It stays on
        // the internal clipboard, which is what a paste in this application
        // reads, so copying off a drive and pasting into a local folder works
        // (Paste turns it into a download).
        if (UltraCanvasClipboard* cb = GetClipboard(); cb && !clipboardPaths.empty()) {
            if (!AnyRemotePath(clipboardPaths)) {
                cb->SetFiles(clipboardPaths, clipboardCut);
            } else {
                // The names as text instead. Two things have to be true at
                // once: no other application may be handed a path it cannot
                // open, and the system clipboard must still be TAKEN - Paste
                // reads it first, so leaving the previous copy's file list
                // there would paste those files instead of these. Writing
                // text does both, and gives another application something it
                // can actually use.
                std::string names;
                for (const FilerEntry& e : targets) {
                    if (!names.empty()) names += "\n";
                    names += e.name;
                }
                cb->SetText(names);
            }
        }
        RequestRedraw();   // reflect (or clear) the cut ghosting immediately
        if (onClipboardSet && !targets.empty()) onClipboardSet(targets, clipboardCut);
    }

    void UltraCanvasFilerWidget::CopySelection() { SelectionToClipboard(false); }
    void UltraCanvasFilerWidget::CutSelection()  {
        // A cut is a move, and moving a file off a drive is a download plus a
        // delete on the server - two provider verbs, the second destructive,
        // with nothing to undo it if the first only half arrived. Refused
        // rather than offered: a cut that ghosts the entries and then cannot
        // complete is worse than one that never starts. Copy, then delete.
        if (ShowingRemoteFolder()) {
            ReportError(Tr("Cannot cut from a drive - copy the files, then delete "
                           "them once they have arrived."));
            return;
        }
        SelectionToClipboard(true);
    }

    // ===== DRAGGING ENTRIES =====
    void UltraCanvasFilerWidget::SetDragEnabled(bool enabled) {
        if (dragEnabled == enabled) return;
        dragEnabled = enabled;
        if (!dragEnabled && (draggingItems || dragOutArmed)) CancelItemDrag();
    }

    void UltraCanvasFilerWidget::BeginItemDrag(const Point2Di& localPoint) {
        dragOutArmed = false;
        // A drag is not a click: whatever the press deferred (collapsing a
        // multi-selection, selecting the pressed item, the rename click) is
        // dropped, so the selection — and any preview fed by it — is untouched.
        dragCollapseIndex = -1;
        pendingSelectIndex = -1;
        CancelPendingRename();
        HideHoverTooltip();

        // The pressed item alone, unless the press landed inside the selection
        // — then the whole selection travels.
        std::vector<size_t> indices;
        if (dragPressIndex >= 0 &&
            std::find(selection.begin(), selection.end(),
                      static_cast<size_t>(dragPressIndex)) != selection.end()) {
            indices = selection;
        } else if (dragPressIndex >= 0 &&
                   dragPressIndex < static_cast<int>(entries.size())) {
            indices.push_back(static_cast<size_t>(dragPressIndex));
        }

        dragPaths.clear();
        for (size_t idx : indices)
            if (idx < entries.size()) dragPaths.push_back(entries[idx].path);
        if (dragPaths.empty()) return;

        // Badge contents: the single dragged entry, or the item count.
        const FilerEntry& lead = entries[indices.front()];
        dragLabel = dragPaths.size() == 1
                ? lead.name
                : (std::to_string(dragPaths.size()) + " items");
        dragLeadEntry = lead;

        draggingItems = true;
        dragNativeRefused = false;
        dragPos = localPoint;
        dragDropFolderIndex = DragDropFolderAt(localPoint);
        if (hoveredIndex != -1) hoveredIndex = -1;
        SetMouseCursor(UCMouseCursor::Hand);
        MeasureDragBadge();
        UpdateDragOverlay(localPoint);
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::UpdateItemDrag(const Point2Di& localPoint) {
        dragPos = localPoint;

        // Left the window: the same set continues as a native OS drag, so it
        // can be dropped on any other window or application. Crossing the
        // widget's own border does NOT end the drag — the badge simply keeps
        // travelling over the rest of the window (see UpdateDragOverlay).
        Point2Di windowPoint = ToWindowPoint(localPoint);
        if (!IsInsideWindow(windowPoint) && !dragNativeRefused) {
            std::vector<std::string> paths = dragPaths;
            EndDragGesture();
            // Entries that live on a drive have no file on this computer, and
            // an ultracloud:// path handed to another application is a path
            // nothing there can open - it would accept the drop and then fail,
            // or silently paste the text. The gesture is kept as our own drag
            // instead, which still works everywhere inside this window (a
            // local folder in the tree, a local pane) and downloads them.
            if (AnyRemotePath(paths) || !StartNativeDragOfPaths(paths)) {
                // No native drag available (no window / no implementation on
                // this platform / refused grab): keep our own drag running so
                // the gesture is not lost, and stop asking for this gesture.
                draggingItems = true;
                dragNativeRefused = true;
                dragPaths = paths;
                dragPos = localPoint;
                if (auto* app = UltraCanvasApplication::GetInstance()) {
                    app->CaptureMouse(this);
                    dragMouseCaptured = true;
                }
                UpdateDragOverlay(localPoint);
            }
            RequestRedraw();
            return;
        }

        // Inside the widget the folder under the cursor is the drop target;
        // outside it there is none to highlight here - the element under the
        // cursor is told about the drag instead, and shows its own target.
        auto lb = GetLocalBounds();
        Rect2Di local(static_cast<int>(lb.x), static_cast<int>(lb.y),
                      static_cast<int>(lb.width), static_cast<int>(lb.height));
        const bool inWidget = local.Contains(localPoint);
        int folder = inWidget ? DragDropFolderAt(localPoint) : -1;
        if (folder != dragDropFolderIndex) dragDropFolderIndex = folder;
        UpdateDragHoverElement(windowPoint, inWidget);
        UpdateDragOverlay(localPoint);
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::FinishItemDrag(const Point2Di& localPoint,
                                                bool copy) {
        std::vector<std::string> paths = dragPaths;
        auto lb = GetLocalBounds();
        Rect2Di local(static_cast<int>(lb.x), static_cast<int>(lb.y),
                      static_cast<int>(lb.width), static_cast<int>(lb.height));
        bool inWidget = local.Contains(localPoint);
        int folder = inWidget ? DragDropFolderAt(localPoint) : -1;
        std::string destDir = (folder >= 0 && folder < static_cast<int>(entries.size()))
                ? entries[folder].path : std::string();
        Point2Di windowPoint = ToWindowPoint(localPoint);
        const bool overWindow = !inWidget && IsInsideWindow(windowPoint);
        // Another file display under the release (the other pane of a split
        // view) is found before the drag state goes. Held weakly: ending the
        // gesture tells it the drag left, and nothing here may outlive it.
        std::weak_ptr<UltraCanvasUIElement> otherDisplay;
        if (overWindow) {
            if (UltraCanvasFilerWidget* other = OtherDisplayAt(windowPoint))
                otherDisplay = other->weak_from_this();
        }
        EndDragGesture();
        RequestRedraw();
        if (!paths.empty()) {
            if (!destDir.empty()) {
                DropPathsInto(paths, destDir, copy);
            } else if (auto other = otherDisplay.lock()) {
                // Released over another file display of this window: the files
                // go into the folder under the cursor there, or the folder it
                // shows - moved or copied as a drop on a folder here would be,
                // and asked about under the same confirmation. A Drop event
                // could say neither where nor which verb, and used to copy
                // everything into the shown folder.
                auto* display = static_cast<UltraCanvasFilerWidget*>(other.get());
                const Point2Df there = display->MapToLocal(
                        Point2Df(static_cast<float>(windowPoint.x),
                                 static_cast<float>(windowPoint.y)));
                display->DropOnOtherDisplay(paths,
                        Point2Di(static_cast<int>(there.x), static_cast<int>(there.y)),
                        copy);
            } else if (overWindow) {
                // Released over another element of this window (a folder
                // tree, a preview, ...): offer it the files the same way an
                // external drop would.
                DeliverInWindowDrop(windowPoint, paths);
            }
            // A drop on nothing (empty space of this view, outside the window
            // with no native drag) just ends the drag.
        }
    }

    void UltraCanvasFilerWidget::CancelItemDrag() {
        if (!draggingItems && !dragOutArmed) return;
        EndDragGesture();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::EndDragGesture() {
        // Whatever the drag was over outside this widget stops showing a
        // drop target: the drag is over, dropped or not.
        LeaveDragHoverElement();
        if (dragMouseCaptured) {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
            dragMouseCaptured = false;
        }
        if (draggingItems) SetMouseCursor(UCMouseCursor::Default);
        HideDragOverlay();
        draggingItems = false;
        dragOutArmed = false;
        dragNativeRefused = false;
        dragPressIndex = -1;
        dragDropFolderIndex = -1;
        dragPaths.clear();
        dragLabel.clear();
    }

    Point2Di UltraCanvasFilerWidget::ToWindowPoint(const Point2Di& localPoint) const {
        Point2Df origin = GetPositionInWindow();
        return Point2Di(localPoint.x + static_cast<int>(origin.x),
                        localPoint.y + static_cast<int>(origin.y));
    }

    bool UltraCanvasFilerWidget::IsInsideWindow(const Point2Di& windowPoint) const {
        auto* win = GetWindow();
        if (!win) return false;
        int w = 0, h = 0;
        win->GetWindowSize(w, h);
        return windowPoint.x >= 0 && windowPoint.y >= 0 &&
               windowPoint.x < w && windowPoint.y < h;
    }

    void UltraCanvasFilerWidget::MeasureDragBadge() {
        // The label is fixed for the whole gesture, so one measurement is
        // enough; without a render context (widget not on a window yet) an
        // estimate keeps the badge roughly the right size.
        const int iconSz = 20, padX = 8, padY = 6, gap = 6;
        Size2Di ts(static_cast<int>(dragLabel.size()) * 7, 16);
        if (IRenderContext* ctx = GetRenderContext()) {
            FontStyle fsty;
            fsty.fontFamily = style.fontFamily;
            fsty.fontSize = style.smallFontSize;
            ctx->PushState();
            ctx->SetFontStyle(fsty);
            ts = ctx->GetTextLineDimensions(EllipsizeText(ctx, dragLabel, 220));
            ctx->PopState();
        }
        dragBadgeSize = Size2Di(padX * 2 + iconSz + gap + ts.width,
                                std::max(iconSz, ts.height) + padY * 2);
    }

    Rect2Di UltraCanvasFilerWidget::DragBadgeRect(const Point2Di& windowPoint) const {
        int bw = dragBadgeSize.width, bh = dragBadgeSize.height;
        int bx = windowPoint.x + 14;
        int by = windowPoint.y + 14;
        auto* win = GetWindow();
        if (win) {
            // Keep it on screen: flipped above the cursor at the bottom edge.
            int ww = 0, wh = 0;
            win->GetWindowSize(ww, wh);
            if (bx + bw > ww) bx = ww - bw;
            if (by + bh > wh) by = windowPoint.y - bh - 6;
            if (bx < 0) bx = 0;
            if (by < 0) by = 0;
        }
        return Rect2Di(bx, by, bw, bh);
    }

    void UltraCanvasFilerWidget::UpdateDragOverlay(const Point2Di& localPoint) {
        auto* win = GetWindow();
        if (!win || !draggingItems || dragPaths.empty()) return;
        Rect2Di badge = DragBadgeRect(ToWindowPoint(localPoint));
        win->SetDragOverlay(this, badge,
                [this](IRenderContext* ctx, const Rect2Di& rect) {
                    DrawDragBadge(ctx, rect);
                });
        dragOverlayShown = true;
    }

    void UltraCanvasFilerWidget::HideDragOverlay() {
        if (!dragOverlayShown) return;
        dragOverlayShown = false;
        if (auto* win = GetWindow()) win->ClearDragOverlay(this);
    }

    void UltraCanvasFilerWidget::DeliverInWindowDrop(
            const Point2Di& windowPoint, const std::vector<std::string>& paths) {
        auto* win = GetWindow();
        auto* app = UltraCanvasApplication::GetInstance();
        if (!win || !app || paths.empty()) return;

        UCEvent drop;
        drop.type = UCEventType::Drop;
        drop.targetWindow = win->GetWindowWeakPtr();
        drop.nativeWindowHandle = win->GetNativeHandle();
        drop.pointerWindow = windowPoint;
        drop.pointer = windowPoint;
        drop.droppedFiles = paths;
        drop.dragMimeType = "text/uri-list";
        std::string joined;
        for (const std::string& p : paths) {
            if (!joined.empty()) joined += "\n";
            joined += p;
        }
        drop.dragData = joined;
        // Queued, not dispatched inline: the release that produced it is still
        // being handled, and the drop is routed to the element under the
        // cursor exactly like a drop arriving from another application.
        app->PushEvent(drop);
    }

    void UltraCanvasFilerWidget::SendDragEvent(UltraCanvasUIElement* element,
                                               UCEventType type,
                                               const Point2Di& windowPoint) {
        auto* win = GetWindow();
        auto* app = UltraCanvasApplication::GetInstance();
        // An element that has left this window meanwhile is told nothing.
        if (!element || !win || !app || element->GetWindow() != win) return;
        UCEvent e;
        e.type = type;
        e.targetWindow = win->GetWindowWeakPtr();
        e.nativeWindowHandle = win->GetNativeHandle();
        e.pointerWindow = windowPoint;
        e.pointer = windowPoint;
        e.droppedFiles = dragPaths;
        e.dragMimeType = "text/uri-list";
        // Inline, like the release that ends the drag in the same widget: the
        // element shows its target under the cursor on this very move.
        app->HandleEventWithBubbling(element, e);
    }

    void UltraCanvasFilerWidget::UpdateDragHoverElement(const Point2Di& windowPoint,
                                                        bool overThisWidget) {
        UltraCanvasUIElement* hit = nullptr;
        auto* win = GetWindow();
        if (!overThisWidget && win && IsInsideWindow(windowPoint)) {
            hit = win->FindElementAtPoint(Point2Df(static_cast<float>(windowPoint.x),
                                                   static_cast<float>(windowPoint.y)),
                                          true);
            // This widget's own elements (the rename field, the filter's
            // buttons) are this widget, and the window itself is no target.
            for (UltraCanvasUIElement* e = hit; e; e = e->GetParentContainer()) {
                if (e == this) { hit = nullptr; break; }
            }
            if (hit == win) hit = nullptr;
        }
        if (dragHoverElement.lock().get() != hit) {
            LeaveDragHoverElement();
            if (hit) {
                dragHoverElement = hit->weak_from_this();
                SendDragEvent(hit, UCEventType::DragEnter, windowPoint);
            }
        }
        if (hit) SendDragEvent(hit, UCEventType::DragOver, windowPoint);
    }

    void UltraCanvasFilerWidget::LeaveDragHoverElement() {
        std::shared_ptr<UltraCanvasUIElement> previous = dragHoverElement.lock();
        dragHoverElement.reset();
        if (previous) SendDragEvent(previous.get(), UCEventType::DragLeave, ToWindowPoint(dragPos));
    }

    UltraCanvasFilerWidget* UltraCanvasFilerWidget::OtherDisplayAt(
            const Point2Di& windowPoint) const {
        auto* win = GetWindow();
        if (!win) return nullptr;
        UltraCanvasUIElement* hit = win->FindElementAtPoint(
                Point2Df(static_cast<float>(windowPoint.x), static_cast<float>(windowPoint.y)),
                true);
        // The element under the cursor, or the display it is part of (the
        // display's own rename field, filter button, ...).
        for (UltraCanvasUIElement* e = hit; e; e = e->GetParentContainer()) {
            if (e == this) return nullptr;
            if (auto* display = dynamic_cast<UltraCanvasFilerWidget*>(e)) {
                if (display->IsDisabled() || !display->IsVisible()) return nullptr;
                return display;
            }
        }
        return nullptr;
    }

    void UltraCanvasFilerWidget::UpdateIncomingDrop(const Point2Di& localPoint,
                                                    const std::vector<std::string>& dragged) {
        const int folder = DropFolderAt(localPoint, dragged);
        if (incomingDropActive && folder == incomingDropFolderIndex) return;
        incomingDropActive = true;
        incomingDropFolderIndex = folder;
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::ClearIncomingDrop() {
        if (!incomingDropActive) return;
        incomingDropActive = false;
        incomingDropFolderIndex = -1;
        RequestRedraw();
    }

    std::string UltraCanvasFilerWidget::GetIncomingDropFolder() const {
        if (!incomingDropActive) return std::string();
        if (incomingDropFolderIndex >= 0 &&
            incomingDropFolderIndex < static_cast<int>(entries.size()))
            return entries[static_cast<size_t>(incomingDropFolderIndex)].path;
        return currentPath;
    }

    std::string UltraCanvasFilerWidget::IncomingDropFolderAt(
            const Point2Di& localPoint, const std::vector<std::string>& dragged) const {
        const int folder = DropFolderAt(localPoint, dragged);
        if (folder >= 0) return entries[static_cast<size_t>(folder)].path;
        return currentPath;
    }

    void UltraCanvasFilerWidget::DropOnOtherDisplay(const std::vector<std::string>& paths,
                                                    const Point2Di& localPoint, bool copy) {
        ClearIncomingDrop();
        // The compress dialog is modal over this display: a drop is no more
        // its business than a click is.
        if (compressDlg.active || paths.empty()) return;
        AcceptDroppedFiles(paths, IncomingDropFolderAt(localPoint, paths), copy);
    }

    int UltraCanvasFilerWidget::DragDropFolderAt(const Point2Di& localPoint) const {
        return DropFolderAt(localPoint, dragPaths);
    }

    int UltraCanvasFilerWidget::DropFolderAt(const Point2Di& localPoint,
                                             const std::vector<std::string>& dragged) const {
        if (IsInInfoBar(localPoint)) return -1;
        int idx = ItemAt(ToContentPoint(localPoint));
        if (idx < 0 || idx >= static_cast<int>(entries.size())) return -1;
        if (!entries[idx].isDirectory) return -1;
        // A folder cannot be dropped on itself.
        if (std::find(dragged.begin(), dragged.end(), entries[idx].path)
            != dragged.end()) {
            return -1;
        }
        return idx;
    }

    bool UltraCanvasFilerWidget::AnyRemotePath(
            const std::vector<std::string>& paths) const {
        if (!isRemotePath) return false;
        for (const std::string& p : paths)
            if (isRemotePath(p)) return true;
        return false;
    }

    void UltraCanvasFilerWidget::UploadDroppedFiles(const std::vector<std::string>& paths,
                                                    const std::string& destDir) {
        if (paths.empty()) return;
        const std::string folder = destDir.empty() ? currentPath : destDir;
        if (!remoteUpload) {
            ReportError(Tr("Cannot upload to this drive."));
            return;
        }
        // The host queues what it can and names the first thing it could
        // not; with nothing accepted that is the whole answer, with some
        // accepted it is the part worth saying while the rest goes up.
        std::string error;
        const bool any = remoteUpload(folder, paths, error);
        if (!any) ReportError(error.empty() ? Tr("Cannot upload to this drive.") : error);
        else if (!error.empty()) ReportError(error);
    }

    void UltraCanvasFilerWidget::DownloadDroppedFiles(
            const std::vector<std::string>& paths, const std::string& destDir) {
        if (paths.empty()) return;
        if (!remoteDownload) {
            ReportError(Tr("Cannot copy files off this drive."));
            return;
        }
        std::error_code ec;
        if (!fs::is_directory(UltraCanvas::PathFromUtf8(destDir), ec)) {
            ReportError(TrF("Cannot drop here: {0} is not a folder", destDir));
            return;
        }
        // Same contract as the upload side: the host queues what it can and
        // names the first thing it could not, so "nothing happened" and "four
        // of five are coming" read differently.
        std::string error;
        const bool any = remoteDownload(destDir, paths, error);
        if (!any) ReportError(error.empty() ? Tr("Cannot copy files off this drive.")
                                            : error);
        else if (!error.empty()) ReportError(error);
    }

    void UltraCanvasFilerWidget::DropPathsInto(const std::vector<std::string>& paths,
                                               const std::string& destDir,
                                               bool copy) {
        // A folder tile on a remote drive: the dragged items are this
        // display's own entries, which live on the server too, and a move or
        // copy between two places on a drive is not a provider verb yet. Said
        // so, rather than "not a folder", which it plainly is.
        if (isRemotePath && isRemotePath(destDir)) {
            ReportError(Tr("Moving or copying within a drive is not supported yet - "
                           "drop files from a local folder to upload them."));
            return;
        }
        std::error_code ec;
        if (!fs::is_directory(UltraCanvas::PathFromUtf8(destDir), ec)) {
            ReportError(TrF("Cannot drop here: {0} is not a folder", destDir));
            return;
        }
        fs::path canonicalDest = fs::weakly_canonical(PathFromUtf8(destDir), ec);

        // Entries the drop cannot mean: the target itself, and entries
        // already living in the target (a move would be a no-op, a copy
        // would just litter it with a duplicate). Everything else goes
        // through the paste machinery, so a taken name raises the conflict
        // dialog and a failure the retry dialog; the folder-into-itself
        // guard lives there too.
        std::vector<std::string> sources;
        for (const std::string& src : paths) {
            ec.clear();
            fs::path canonicalFrom = fs::weakly_canonical(PathFromUtf8(src), ec);
            if (canonicalFrom == canonicalDest) continue;
            if (canonicalFrom.parent_path() == canonicalDest) continue;
            sources.push_back(src);
        }
        if (sources.empty()) return;

        // The paste machinery takes the sources by value; the confirmation
        // hands it a copy so the same set can be described in the question.
        // It goes straight to the paste - the confirmation, when there is
        // one, has just been answered here, and the verb it was answered
        // with is the one that runs.
        auto perform = [this, sources, destDir](bool copy) {
            StartPaste(destDir, std::vector<std::string>(sources),
                       /*cut=*/!copy,
                       [this, destDir](bool changed) {
                if (!changed) return;
                Refresh();
                NotifyFolderModified(destDir);
                // The folder the files came from is reported by the paste
                // itself (PendingPaste::vacatedFolders), which names it even
                // when it is not the folder this widget shows.
            });
        };

        if (DropNeedsConfirmation(copy))
            ConfirmTransfer(sources, destDir, copy, perform);
        else
            perform(copy);
    }

    bool UltraCanvasFilerWidget::DropNeedsConfirmation(bool copy) const {
        switch (dropConfirmation) {
            case FilerDropConfirmation::AlwaysConfirm: return true;
            case FilerDropConfirmation::MoveOnly:      return !copy;
            case FilerDropConfirmation::CopyOnly:      return copy;
            default:                                   return false;
        }
    }

    bool UltraCanvasFilerWidget::PasteMoveNeedsConfirmation() const {
        return dropConfirmation == FilerDropConfirmation::AlwaysConfirm ||
               dropConfirmation == FilerDropConfirmation::MoveOnly;
    }

    namespace {
        // The folder every path lives in, or empty when they come from more
        // than one.
        std::string CommonParentFolder(const std::vector<std::string>& paths) {
            std::string common;
            for (const std::string& p : paths) {
                const std::string parent = PathToUtf8(PathFromUtf8(p).parent_path());
                if (common.empty()) common = parent;
                else if (common != parent) return {};
            }
            return common;
        }

        // What one folder's walk has found so far, as a Size fact value.
        struct FolderTally {
            uint64_t bytes = 0;
            bool pending = false;   // a walk still running
            bool capped = false;    // a walk stopped at the entry cap
        };

        // "1 folder and 2 files (2.6 MB)" - what a set of entries amounts to.
        // With `folderTally` the folders' contents are included once their
        // background walks are in ("counting…" until then); without it only
        // the files' own sizes are added up.
        std::string DescribeEntries(const std::vector<FilerEntry>& entries,
                                    const FolderTally* folderTally = nullptr) {
            size_t folders = 0, files = 0;
            uint64_t bytes = folderTally ? folderTally->bytes : 0;
            for (const FilerEntry& e : entries) {
                if (e.isDirectory) ++folders;
                else { ++files; bytes += e.size; }
            }
            // Translated, with each count's plural form from the language's
            // own rule ("3 папки", "5 папок").
            const std::string folderText = TrN("{n} folder", "{n} folders", static_cast<long long>(folders));
            const std::string fileText = TrN("{n} file", "{n} files", static_cast<long long>(files));
            std::string text = (folders && files) ? TrF("{0} and {1}", folderText, fileText)
                             : folders            ? folderText
                                                  : fileText;
            if (!folderTally) {
                if (files) text = folders ? TrF("{0} ({1} in the files)", text, FormatSize(bytes))
                                          : text + " (" + FormatSize(bytes) + ")";
            } else if (folderTally->pending) {
                text = bytes ? TrF("{0} ({1} so far, counting…)", text, FormatSize(bytes))
                             : TrF("{0} (counting…)", text);
            } else {
                text += " (" + std::string(folderTally->capped ? "≥ " : "") + FormatSize(bytes) + ")";
            }
            return text;
        }

        // A path as a Markdown fact value: in a code span, so a Windows
        // backslash survives the Markdown pass.
        std::string FactPath(const std::string& path) {
            return "`" + path + "`";
        }
    }

    std::string UltraCanvasFilerWidget::CountedSizeFact(
            const std::vector<FilerEntry>& entries) {
        FolderTally tally;
        uint64_t walkedFiles = 0, walkedFolders = 0;
        for (const FilerEntry& e : entries) {
            if (!e.isDirectory) continue;
            const FolderStats st = GetFolderStats(e.path);
            tally.bytes += st.bytes;
            tally.pending = tally.pending || !st.ready;
            tally.capped = tally.capped || st.capped;
            walkedFiles += st.files;
            walkedFolders += st.folders;
        }
        if (entries.size() > 1) return DescribeEntries(entries, &tally);
        if (entries.empty()) return {};
        if (!entries.front().isDirectory) return FormatSize(entries.front().size);
        if (tally.pending) return Tr("counting…");
        const std::string atLeast = tally.capped ? "≥ " : "";
        std::string size = atLeast + FormatSize(tally.bytes) + " (" + atLeast
                + TrN("{n} file", "{n} files", static_cast<long long>(walkedFiles));
        // "in 3 folders" whole, so a language can put the noun in the case
        // its preposition wants ("в 3 папках").
        if (walkedFolders)
            size += " " + TrN("in {n} folder", "in {n} folders", static_cast<long long>(walkedFolders));
        return size + ")";
    }

    namespace {
        // ===== THE MOVE / COPY QUESTION'S ELEMENTS =====
        // An entry's icon as the file display draws it - thumbnail or type
        // icon, shortcut arrow and padlock included - as an element a dialog
        // can hold.
        // ui-reuse-exempt: the picture is the file display's own drawing of the entry (DrawEntryIcon)
        class FilerEntryIconElement : public UltraCanvasUIElement {
        public:
            FilerEntry entry;
            std::function<void(IRenderContext*, const FilerEntry&, const Rect2Di&)> drawIcon;

            FilerEntryIconElement(const std::string& id, float side)
                    : UltraCanvasUIElement(id, side, side) {
                layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            }
            void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
                if (!IsVisible()) return;
                UltraCanvasUIElement::Render(ctx, dirtyRect);
                if (!drawIcon) return;
                const Rect2Df b = GetLocalBounds();
                ctx->PushState();
                drawIcon(ctx, entry, Rect2Di(static_cast<int>(b.x), static_cast<int>(b.y),
                                             static_cast<int>(b.width), static_cast<int>(b.height)));
                ctx->PopState();
            }
        };

        // Text as Pango markup takes it.
        std::string EscapeTransferMarkup(const std::string& text) {
            std::string out;
            out.reserve(text.size());
            for (char c : text) {
                if (c == '&') out += "&amp;";
                else if (c == '<') out += "&lt;";
                else if (c == '>') out += "&gt;";
                else out += c;
            }
            return out;
        }

        // The folders of a path, outermost first: "C:", "Projekte", "Charts".
        std::vector<std::string> PathCrumbs(const std::string& path) {
            std::vector<std::string> crumbs;
            if (!path.empty() && path.front() == '/') crumbs.emplace_back("/");
            std::string part;
            for (char c : path) {
                if (c == '/' || c == '\\') {
                    if (!part.empty()) crumbs.push_back(part);
                    part.clear();
                } else {
                    part += c;
                }
            }
            if (!part.empty()) crumbs.push_back(part);
            return crumbs;
        }

        // How many characters a UTF-8 text has.
        size_t CrumbLength(const std::string& text) {
            size_t n = 0;
            for (unsigned char c : text) if ((c & 0xC0) != 0x80) ++n;
            return n;
        }

        // A path as one line of breadcrumbs: the folders leading up to the
        // last one in `quiet`, the last one bold - it is the one a reader
        // looks for. Past `budget` characters the middle folders give way to
        // an ellipsis; the drive and the folders nearest the end stay.
        std::string CrumbMarkup(const std::string& path, const Color& quiet, size_t budget,
                                const std::string& caption = std::string()) {
            static const std::string kSeparator = " \xE2\x80\xBA ";   // a single right angle quote
            std::vector<std::string> crumbs = PathCrumbs(path);
            const std::string lead0 = caption.empty() ? std::string() : caption + " ";
            if (crumbs.empty())
                return "<span foreground=\"" + quiet.ToHexString() + "\">"
                     + EscapeTransferMarkup(lead0 + path) + "</span>";
            const std::string last = crumbs.back();
            crumbs.pop_back();
            size_t used = CrumbLength(lead0) + CrumbLength(last);
            size_t firstKept = crumbs.size();
            while (firstKept > 0 && used + CrumbLength(crumbs[firstKept - 1]) + 3 <= budget) {
                used += CrumbLength(crumbs[firstKept - 1]) + 3;
                --firstKept;
            }
            if (firstKept == 1) firstKept = 0;   // an ellipsis for one folder saves nothing
            std::string lead = lead0;
            if (firstKept > 0) lead += crumbs.front() + kSeparator + "\xE2\x80\xA6" + kSeparator;
            for (size_t i = firstKept; i < crumbs.size(); ++i) lead += crumbs[i] + kSeparator;
            return "<span foreground=\"" + quiet.ToHexString() + "\">" + EscapeTransferMarkup(lead)
                 + "</span><b>" + EscapeTransferMarkup(last) + "</b>";
        }

        // `t` of the way from `a` to `b`.
        Color MixColors(const Color& a, const Color& b, float t) {
            auto mix = [t](float x, float y) {
                return static_cast<uint8_t>(std::lround(x + (y - x) * t));
            };
            return Color(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), 255);
        }

        std::shared_ptr<UltraCanvasLabel> TransferLabel(const std::string& id, float height,
                                                        const std::string& text, float fontSize,
                                                        const Color& color) {
            auto label = std::make_shared<UltraCanvasLabel>(id, 0.0f, height);
            label->SetText(text);
            label->SetFontSize(fontSize);
            label->SetTextColor(color);
            label->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
            label->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            return label;
        }

        // The question's own line: bold, wrapped onto a second line when the
        // names in it are long.
        std::shared_ptr<UltraCanvasLabel> TransferQuestionLabel(const std::string& question,
                                                                float fontSize, const Color& color,
                                                                size_t charsPerLine) {
            const float line = std::ceil(fontSize * 1.6f);
            const bool two = CrumbLength(question) > charsPerLine;
            auto label = TransferLabel("FilerOpQuestion", two ? 2.0f * line : line, question,
                                       fontSize + 1.0f, color);
            label->SetFontWeight(FontWeight::Bold);
            label->SetWrap(TextWrap::WrapWord);
            label->SetAlignment(TextAlignment::Left,
                                two ? VerticalAlignment::Top : VerticalAlignment::Middle);
            return label;
        }

        // What is going, under its name: "JPEG Image · 47.1 KB".
        std::string TransferSubLine(const std::vector<FilerEntry>& entries,
                                    const std::string& size) {
            if (entries.size() == 1 && !entries.front().typeName.empty() && !size.empty())
                return entries.front().typeName + " \xC2\xB7 " + size;
            return entries.size() == 1 && size.empty() ? entries.front().typeName : size;
        }
    }

    void UltraCanvasFilerWidget::BuildTransferSummary(OperationDialogSpec& spec,
                                                      const std::vector<FilerEntry>& entries,
                                                      const std::string& from,
                                                      const std::string& destDir) {
        const float font = style.fontSize > 0.0f ? style.fontSize : 12.0f;
        const float small = style.smallFontSize > 0.0f ? style.smallFontSize : 11.0f;
        const Color quiet = MixColors(style.textColor, style.backgroundColor, 0.35f);

        // ----- the icon, the question, type and size -----
        auto question = TransferQuestionLabel(spec.question, font, style.textColor,
                                              entries.empty() ? 62 : 54);
        auto sub = TransferLabel("FilerOpSubLine", std::ceil(small * 1.6f),
                                 TransferSubLine(entries, CountedSizeFact(entries)), small, quiet);
        auto words = std::make_shared<UltraCanvasContainer>("FilerOpWords");
        words->layout.SetFlexColumn().SetFlexGap(2.0f)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        words->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        words->AddChild(question);
        words->AddChild(sub);
        const float wordsHeight = question->GetHeight() + 2.0f + sub->GetHeight();
        words->size.height = CSSLayout::Dimension::Px(wordsHeight);

        constexpr float kIcon = 40.0f;
        auto head = std::make_shared<UltraCanvasContainer>(
                "FilerOpHead", 0.0f, std::max(kIcon, wordsHeight));
        head->layout.SetFlexRow().SetFlexGap(12.0f)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        head->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        if (!entries.empty()) {
            auto icon = std::make_shared<FilerEntryIconElement>("FilerOpIcon", kIcon);
            icon->entry = entries.front();
            icon->drawIcon = [this](IRenderContext* ctx, const FilerEntry& e, const Rect2Di& r) {
                DrawEntryIcon(ctx, e, r);
            };
            head->AddChild(icon);
        }
        head->AddChild(words);
        spec.content.push_back(head);

        // ----- From and Into, as breadcrumbs on a quiet ground -----
        const std::string fromCaption = Tr("From:"), intoCaption = Tr("Into:");
        const float captionWidth = 10.0f + 0.6f * small * static_cast<float>(
                std::max(CrumbLength(fromCaption), CrumbLength(intoCaption)));
        const float rowHeight = std::ceil(font * 1.7f);
        auto row = [&](const std::string& id, const std::string& caption,
                       const std::string& markup) {
            auto line = std::make_shared<UltraCanvasContainer>(id, 0.0f, rowHeight);
            line->layout.SetFlexRow().SetFlexGap(8.0f)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Center);
            line->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            auto name = std::make_shared<UltraCanvasLabel>(id + "Caption", captionWidth, rowHeight,
                                                          caption);
            name->SetFontSize(small);
            name->SetTextColor(quiet);
            name->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            auto path = std::make_shared<UltraCanvasLabel>(id + "Path", 0.0f, rowHeight);
            path->SetTextIsMarkup(true);
            path->SetText(markup);
            path->SetFontSize(font);
            path->SetTextColor(style.textColor);
            path->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            line->AddChild(name);
            line->AddChild(path);
            return line;
        };
        constexpr size_t kCrumbBudget = 54;
        auto places = std::make_shared<UltraCanvasContainer>(
                "FilerOpPlaces", 0.0f, 2.0f * rowHeight + 6.0f + 20.0f);
        places->SetBackgroundColor(MixColors(style.backgroundColor, style.textColor, 0.05f));
        places->SetBorderRadius(6.0f);
        places->SetPadding(10.0f, 12.0f);
        places->layout.SetFlexColumn().SetFlexGap(6.0f)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        places->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        places->AddChild(row("FilerOpFrom", fromCaption,
                from.empty() ? EscapeTransferMarkup(Tr("several folders"))
                             : CrumbMarkup(from, quiet, kCrumbBudget)));
        places->AddChild(row("FilerOpInto", intoCaption,
                             CrumbMarkup(destDir, quiet, kCrumbBudget)));
        spec.content.push_back(places);

        // The size of a folder is still being counted when the dialog opens.
        spec.liveContent = [this, sub, entries]() {
            const std::string now = TransferSubLine(entries, CountedSizeFact(entries));
            if (now != sub->GetText()) sub->SetText(now);
        };
    }

    void UltraCanvasFilerWidget::BuildTransferCards(OperationDialogSpec& spec,
                                                    const std::vector<FilerEntry>& entries,
                                                    const std::string& from,
                                                    const std::string& destDir) {
        const float font = style.fontSize > 0.0f ? style.fontSize : 12.0f;
        const float small = style.smallFontSize > 0.0f ? style.smallFontSize : 11.0f;
        const Color quiet = MixColors(style.textColor, style.backgroundColor, 0.35f);
        const Color edge = MixColors(style.backgroundColor, style.textColor, 0.22f);
        const Color accent = MixColors(style.selectionColor, style.textColor, 0.45f);

        spec.content.push_back(TransferQuestionLabel(spec.question, font, style.textColor, 62));

        // ----- what is going -> where it goes -----
        constexpr float kIcon = 44.0f;
        const float nameHeight = std::ceil(font * 1.6f), subHeight = std::ceil(small * 1.6f);
        const float cardHeight = 12.0f + kIcon + 6.0f + nameHeight + 2.0f + subHeight + 12.0f;
        std::shared_ptr<UltraCanvasLabel> sizeLine;
        auto card = [&](const std::string& id, const FilerEntry& pictured,
                        const std::string& name, const std::string& under, bool target) {
            auto box = std::make_shared<UltraCanvasContainer>(id, 0.0f, cardHeight);
            box->SetBorders(1.0f, target ? accent : edge, 6.0f);
            if (target)
                box->SetBackgroundColor(MixColors(style.backgroundColor, style.selectionColor, 0.45f));
            box->SetPadding(12.0f, 10.0f);
            box->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Center);
            box->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
            auto icon = std::make_shared<FilerEntryIconElement>(id + "Icon", kIcon);
            icon->entry = pictured;
            icon->drawIcon = [this](IRenderContext* ctx, const FilerEntry& e, const Rect2Di& r) {
                DrawEntryIcon(ctx, e, r);
            };
            icon->SetMargin(0, 0, 6, 0);
            auto title = TransferLabel(id + "Name", nameHeight, name, font, style.textColor);
            title->SetFontWeight(FontWeight::Bold);
            title->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
            title->SetMargin(0, 0, 2, 0);
            auto line = TransferLabel(id + "Sub", subHeight, under, small, quiet);
            line->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
            box->AddChild(icon);
            box->AddChild(title);
            box->AddChild(line);
            if (!target) sizeLine = line;
            return box;
        };

        auto cards = std::make_shared<UltraCanvasContainer>("FilerOpCards", 0.0f, cardHeight);
        cards->layout.SetFlexRow().SetFlexGap(8.0f)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        cards->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        const fs::path destPath = PathFromUtf8(destDir);
        const std::string destName = PathToUtf8(destPath.filename());
        const std::string destParent = PathToUtf8(destPath.parent_path());
        const std::string destParentName = PathToUtf8(destPath.parent_path().filename());
        if (!entries.empty()) {
            const std::string name = entries.size() == 1
                    ? RepairLegacyEncodedName(entries.front().name)
                    : TrN("{n} item", "{n} items", static_cast<long long>(entries.size()));
            cards->AddChild(card("FilerOpSource", entries.front(), name,
                                 TransferSubLine(entries, CountedSizeFact(entries)), false));
            auto arrow = std::make_shared<UltraCanvasLabel>("FilerOpArrow", 28.0f, 28.0f,
                                                            "\xE2\x86\x92");
            arrow->SetFontSize(font + 8.0f);
            arrow->SetTextColor(accent);
            arrow->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
            arrow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            cards->AddChild(arrow);
        }
        const bool intoSubfolder = !from.empty() && destParent == from && !destParentName.empty();
        cards->AddChild(card("FilerOpTarget", TypeEntryFor(destDir, true),
                             destName.empty() ? destDir : destName,
                             intoSubfolder ? TrF("Subfolder of \"{0}\"", destParentName)
                                           : destParentName,
                             true));
        spec.content.push_back(cards);

        // ----- where that is: one line when the folder is a subfolder of
        // the one the entries are in, From and Into otherwise -----
        constexpr size_t kLineBudget = 66;
        auto place = [&](const std::string& id, const std::string& caption,
                         const std::string& path) {
            auto line = std::make_shared<UltraCanvasLabel>(id, 0.0f, std::ceil(small * 1.6f));
            line->SetTextIsMarkup(true);
            line->SetText(path.empty()
                    ? EscapeTransferMarkup(caption + " " + Tr("several folders"))
                    : CrumbMarkup(path, quiet, kLineBudget, caption));
            line->SetFontSize(small);
            line->SetTextColor(style.textColor);
            line->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            spec.content.push_back(line);
        };
        place("FilerOpFrom", Tr("From:"), from);
        if (!intoSubfolder) place("FilerOpInto", Tr("Into:"), destDir);

        if (sizeLine) {
            spec.liveContent = [this, sizeLine, entries]() {
                const std::string now = TransferSubLine(entries, CountedSizeFact(entries));
                if (now != sizeLine->GetText()) sizeLine->SetText(now);
            };
        }
    }

    namespace {
        // About how wide `text` is at `fontSize`, for an element laid out
        // before there is a render context to measure with: 0.62 em a
        // character, a whole em for one of the wide scripts (CJK, Hangul,
        // the full-width forms) - a Japanese note is half as many characters
        // as its English one and takes as much room.
        float EstimatedTextWidth(const std::string& text, float fontSize) {
            float ems = 0.0f;
            for (size_t i = 0; i < text.size();) {
                const unsigned char c = static_cast<unsigned char>(text[i]);
                uint32_t cp = c;
                size_t len = 1;
                if (c >= 0xF0)      { cp = c & 0x07u; len = 4; }
                else if (c >= 0xE0) { cp = c & 0x0Fu; len = 3; }
                else if (c >= 0xC0) { cp = c & 0x1Fu; len = 2; }
                for (size_t k = 1; k < len && i + k < text.size(); ++k)
                    cp = (cp << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3Fu);
                const bool wide = (cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) ||
                                  (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xF900 && cp <= 0xFAFF) ||
                                  (cp >= 0xFF00 && cp <= 0xFF60) || cp >= 0x20000;
                ems += wide ? 1.0f : 0.62f;
                i += len;
            }
            return ems * fontSize;
        }

        // `text`, cut with an ellipsis where it would be wider than `width`
        // at `fontSize` (EstimatedTextWidth): a figure's cell is laid out
        // before there is a render context to measure with.
        std::string ShortenForCell(const std::string& text, float fontSize, float width) {
            if (EstimatedTextWidth(text, fontSize) <= width) return text;
            const std::string dots = "\xE2\x80\xA6";
            const float room = width - EstimatedTextWidth(dots, fontSize);
            size_t at = 0;
            while (at < text.size()) {
                size_t next = at + 1;
                while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
                if (EstimatedTextWidth(text.substr(0, next), fontSize) > room) break;
                at = next;
            }
            return text.substr(0, at) + dots;
        }
    }

    void UltraCanvasFilerWidget::BuildOperationHead(OperationDialogSpec& spec,
                                                    const FilerEntry* pictured,
                                                    const std::vector<OperationPlace>& places) {
        // The dialog's own colours, as the progress window takes them: the
        // dialog is drawn in the theme's, whatever the display's style is.
        const ThemeRoles& roles = UltraCanvasTheme::Current().roles;
        const float font = style.fontSize > 0.0f ? style.fontSize : 12.0f;
        const float small = style.smallFontSize > 0.0f ? style.smallFontSize : 11.0f;
        const float room = static_cast<float>(spec.width) - 2.0f * ModalDialogStyle().padding;
        spec.messageAsElements = true;

        // ----- the icon | the question, and under it the places -----
        constexpr float kIcon = 48.0f;
        constexpr float kHeadGap = 14.0f;
        constexpr float kLineGap = 3.0f;
        const float column = room - kIcon - kHeadGap;
        // One line or two: measured in the question's own bold font where a
        // context is at hand - the estimate by characters let a German
        // question run onto a second line its label had no room for -, by
        // characters otherwise.
        size_t perLine = static_cast<size_t>(std::max(24.0f, column / (0.6f * (font + 1.0f))));
        if (IRenderContext* mctx = measureContext ? measureContext : GetRenderContext()) {
            mctx->PushState();
            mctx->SetFontSize(font + 1.0f);
            mctx->SetFontWeight(FontWeight::Bold);
            const int wide = mctx->GetTextLineWidth(spec.question);
            mctx->PopState();
            if (wide > 0)
                perLine = static_cast<float>(wide) > column - 4.0f
                        ? 0 : std::numeric_limits<size_t>::max();
        }
        auto question = TransferQuestionLabel(spec.question, font, roles.ink, perLine);
        auto words = std::make_shared<UltraCanvasContainer>("FilerOpWords");
        words->layout.SetFlexColumn().SetFlexGap(kLineGap)
                     .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        words->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        words->AddChild(question);
        float wordsHeight = question->GetHeight();
        const float placeHeight = std::ceil(small * 1.6f);
        const size_t budget = static_cast<size_t>(std::max(24.0f, column / (0.68f * small)));
        for (size_t i = 0; i < places.size(); ++i) {
            const OperationPlace& at = places[i];
            const std::string id = i == 0 ? std::string("FilerOpFromPath")
                                 : i == 1 ? std::string("FilerOpIntoPath")
                                          : "FilerOpPlace" + std::to_string(i);
            auto place = std::make_shared<UltraCanvasLabel>(id, 0.0f, placeHeight);
            place->SetTextIsMarkup(true);
            place->SetText(at.path.empty()
                    ? "<span foreground=\"" + roles.inkMuted.ToHexString() + "\">"
                      + EscapeTransferMarkup(at.caption + " " + Tr("several folders")) + "</span>"
                    : CrumbMarkup(at.path, roles.inkMuted, budget, at.caption));
            place->SetFontSize(small);
            place->SetTextColor(roles.ink);
            place->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
            place->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                             .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            words->AddChild(place);
            wordsHeight += kLineGap + placeHeight;
        }
        words->size.height = CSSLayout::Dimension::Px(wordsHeight);

        auto head = std::make_shared<UltraCanvasContainer>(
                "FilerOpHead", 0.0f, std::max(kIcon, wordsHeight));
        head->layout.SetFlexRow().SetFlexGap(kHeadGap)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        head->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        if (pictured) {
            auto icon = std::make_shared<FilerEntryIconElement>("FilerOpIcon", kIcon);
            icon->entry = *pictured;
            icon->drawIcon = [this](IRenderContext* ctx, const FilerEntry& e, const Rect2Di& r) {
                DrawEntryIcon(ctx, e, r);
            };
            head->AddChild(icon);
        } else {
            // Nothing to picture (a summary of several operations): the
            // glyph of the dialog's kind, drawn as a mask - the accent's
            // colour for news and questions, the danger colour's for a
            // warning - in the room an entry's icon takes.
            const bool alarming = spec.type == DialogType::Warning || spec.type == DialogType::Error;
            const char* glyphName = spec.type == DialogType::Warning ? "warning"
                                  : spec.type == DialogType::Error   ? "error"
                                  : spec.type == DialogType::Question ? "question"
                                                                      : "information";
            constexpr float kGlyph = 36.0f;
            auto glyph = std::make_shared<UltraCanvasImageElement>("FilerOpIcon", 0, 0,
                    static_cast<long>(kGlyph), static_cast<long>(kGlyph));
            glyph->size.width = CSSLayout::Dimension::Px(kGlyph);
            glyph->size.height = CSSLayout::Dimension::Px(kGlyph);
            glyph->SetMargin(0, (kIcon - kGlyph) / 2.0f, 0, (kIcon - kGlyph) / 2.0f);
            glyph->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            glyph->SetFitMode(ImageFitMode::Contain);
            if (glyph->LoadFromFile(NormalizePath(GetResourcesDir() + "media/icons/dialog/" +
                                                  glyphName + ".svg"))) {
                glyph->SetMaskColor(alarming ? roles.danger : roles.accent);
                head->AddChild(glyph);
            }
        }
        head->AddChild(words);
        spec.content.push_back(head);
        // Room under it, as an element of its own (the dialog fits its
        // window to its elements' heights, not to their margins): a list or
        // a strip of figures right under the breadcrumbs touched them.
        auto below = std::make_shared<UltraCanvasContainer>("FilerOpHeadBelow", 0.0f, 4.0f);
        below->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        spec.content.push_back(below);
    }

    void UltraCanvasFilerWidget::BuildOperationFigures(
            OperationDialogSpec& spec, const std::vector<OperationFigure>& initial,
            std::function<std::vector<OperationFigure>()> live) {
        if (initial.empty()) return;
        const ThemeRoles& roles = UltraCanvasTheme::Current().roles;
        const float font = style.fontSize > 0.0f ? style.fontSize : 12.0f;
        const float small = style.smallFontSize > 0.0f ? style.smallFontSize : 11.0f;
        const float room = static_cast<float>(spec.width) - 2.0f * ModalDialogStyle().padding;

        // The room under the strip as an element of its own: the dialog
        // fits its window to its elements' heights, not to their margins.
        // (The head above it leaves its own.)
        auto spacer = [](const std::string& id, float height) {
            auto gap = std::make_shared<UltraCanvasContainer>(id, 0.0f, height);
            gap->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            return gap;
        };
        constexpr float kCellPad = 12.0f;
        constexpr float kStripPadY = 8.0f;
        constexpr int kWrapLines = 3;
        // Each cell's share of the strip follows what it holds - a date or a
        // long type name gets more of it than a count - within limits, so the
        // strip still reads as cells of one kind. The bold value runs about a
        // twentieth wider than the estimate.
        const float valueFont = font * 1.05f;
        std::vector<float> shares;
        float shareSum = 0.0f;
        for (const OperationFigure& cell : initial) {
            const float want = std::max(EstimatedTextWidth(cell.caption, small),
                                        EstimatedTextWidth(cell.value, cell.wrap ? font : valueFont))
                             + 2.0f * kCellPad;
            shares.push_back(want);
            shareSum += want;
        }
        const float evenShare = shareSum / static_cast<float>(std::max<size_t>(1, shares.size()));
        shareSum = 0.0f;
        for (float& share : shares) {
            share = std::clamp(share / std::max(1.0f, evenShare), 0.8f, 1.7f);
            shareSum += share;
        }
        // A wrapped value takes the lines it wraps to at its cell's width,
        // up to three (a tenth to spare for the room a break by word
        // leaves); the strip is as tall as its tallest cell.
        const float captionHeight = std::ceil(small * 1.4f);
        const float lineHeight = std::ceil(font * 1.45f);
        auto valueWidths = std::make_shared<std::vector<float>>();
        std::vector<int> lines;
        int mostLines = 1;
        for (size_t i = 0; i < initial.size(); ++i) {
            const float width = room * shares[i] / std::max(0.01f, shareSum) - 2.0f * kCellPad - 1.0f;
            valueWidths->push_back(width);
            int n = 1;
            if (initial[i].wrap)
                n = std::clamp(static_cast<int>(std::ceil(
                        1.1f * EstimatedTextWidth(initial[i].value, font) / std::max(40.0f, width))),
                        1, kWrapLines);
            lines.push_back(n);
            mostLines = std::max(mostLines, n);
        }
        // What a cell shows of its value: one line cut with an ellipsis, or
        // a wrapped value cut where three lines of it end.
        auto wraps = std::make_shared<std::vector<bool>>();
        for (const OperationFigure& cell : initial) wraps->push_back(cell.wrap);
        auto fitted = [valueFont, font, valueWidths, wraps](size_t i, const std::string& text) {
            return (*wraps)[i]
                    ? ShortenForCell(text, font, static_cast<float>(kWrapLines) * (*valueWidths)[i] / 1.1f)
                    : ShortenForCell(text, valueFont, (*valueWidths)[i]);
        };
        const float stripHeight = 2.0f * kStripPadY + captionHeight + 2.0f
                                + static_cast<float>(mostLines) * lineHeight;
        auto strip = std::make_shared<UltraCanvasContainer>("FilerOpFigures", 0.0f, stripHeight);
        strip->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        strip->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        strip->SetBackgroundColor(roles.well);
        strip->SetBorders(1.0f, roles.line, 8.0f);
        auto values = std::make_shared<std::vector<std::shared_ptr<UltraCanvasLabel>>>();
        for (size_t i = 0; i < initial.size(); ++i) {
            const std::string id = "FilerOpFigure" + std::to_string(i);
            auto cell = std::make_shared<UltraCanvasContainer>(id);
            cell->layout.SetFlexColumn().SetFlexGap(2.0f)
                        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            cell->layoutItem.SetFlexGrow(shares[i]).SetFlexShrink(1)
                            .SetFlexBasis(CSSLayout::Dimension::Px(0))
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            cell->SetPadding(0.0f, kCellPad, 0.0f, kCellPad);
            if (i > 0) cell->SetBorderLeft(1.0f, roles.line);
            auto caption = TransferLabel(id + "Name", captionHeight,
                                         initial[i].caption, small, roles.inkMuted);
            caption->SetThemeVariant(LabelVariant::Muted);
            auto value = TransferLabel(id + "Value", static_cast<float>(lines[i]) * lineHeight,
                                       fitted(i, initial[i].value), font, roles.ink);
            if (initial[i].wrap) {
                value->SetWrap(TextWrap::WrapWord);
                value->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
            } else {
                value->SetFontWeight(FontWeight::Bold);
            }
            cell->AddChild(caption);
            cell->AddChild(value);
            strip->AddChild(cell);
            values->push_back(value);
        }
        spec.content.push_back(strip);
        spec.content.push_back(spacer("FilerOpFiguresBelow", 4.0f));

        // Figures still being counted fill in as the walks land.
        if (live) {
            spec.liveContent = [live, values, fitted]() {
                const auto now = live();
                for (size_t i = 0; i < values->size() && i < now.size(); ++i) {
                    const std::string text = fitted(i, now[i].value);
                    if ((*values)[i]->GetText() != text) (*values)[i]->SetText(text);
                }
            };
        }
    }

    void UltraCanvasFilerWidget::BuildDeleteSummary(OperationDialogSpec& spec,
                                                    const std::vector<FilerEntry>& victims,
                                                    const std::string& from, bool walkable,
                                                    size_t folderItems) {
        if (victims.empty()) return;
        // An entry handed in by its path (a delete from the folder tree)
        // carries no type and no date: the display's own reading of it, for
        // the icon and the figures. One that cannot be read here (a remote
        // drive, an archive) stays as it came.
        const FilerEntry shown = ReadForDisplay(victims.front());
        BuildOperationHead(spec, &shown, {{Tr("From:"), from}});

        // ----- the strip of figures: what goes, and how much -----
        // A file: its type, size and date. A folder that can be walked, or
        // several entries: the size, the files and the folders that go with
        // them, the walks' figures included as they land. A folder that
        // cannot (a remote drive, an archive): its type, what it holds, its
        // date. A count that is not known yet reads as a dash, as the
        // progress window's time left does.
        auto figures = [this, victims, shown, walkable, folderItems]() {
            std::vector<OperationFigure> cells;
            const std::string unknown = "\xE2\x80\x94";   // —
            auto count = [](uint64_t n) {
                return UltraLocalisation::FormatInteger(static_cast<long long>(n));
            };
            const FilerEntry& first = shown;
            if (victims.size() == 1 && (!first.isDirectory || !walkable)) {
                cells.push_back({Tr("Type"), first.typeName.empty() ? unknown : first.typeName});
                if (first.isDirectory)
                    cells.push_back({Tr("Items"), count(folderItems)});
                else
                    cells.push_back({Tr("Size"), FormatSize(first.size)});
                cells.push_back({Tr("Modified"),
                                 first.modifiedTime ? FormatTime(first.modifiedTime) : unknown});
                return cells;
            }
            uint64_t files = 0, folders = 0, bytes = 0;
            bool pending = false, atLeast = false;
            for (const FilerEntry& e : victims) {
                if (!e.isDirectory) {
                    ++files;
                    bytes += e.size;
                    continue;
                }
                // A folder of the selection counts itself; the one folder
                // asked about is the question, not one of its figures.
                if (victims.size() > 1) ++folders;
                if (!walkable) {   // what it holds cannot be counted here
                    atLeast = true;
                    continue;
                }
                const FolderStats st = GetFolderStats(e.path);
                files += st.files;
                folders += st.folders;
                bytes += st.bytes;
                pending = pending || !st.ready;
                atLeast = atLeast || st.capped;
            }
            const std::string bound = atLeast ? "\xE2\x89\xA5 " : "";   // ≥
            if (victims.size() > 1) cells.push_back({Tr("Items"), count(victims.size())});
            cells.push_back({Tr("Size"), pending ? Tr("counting…") : bound + FormatSize(bytes)});
            cells.push_back({Tr("Files"), pending ? unknown : bound + count(files)});
            cells.push_back({Tr("Folders"), pending ? unknown : bound + count(folders)});
            return cells;
        };
        // A folder's figures fill in as its walk lands.
        bool counted = false;
        for (const FilerEntry& e : victims) counted = counted || (walkable && e.isDirectory);
        BuildOperationFigures(spec, figures(),
                              counted ? std::function<std::vector<OperationFigure>()>(figures)
                                      : nullptr);
    }

    float UltraCanvasFilerWidget::WrappedTextHeight(const std::string& text, float fontSize,
                                                    float width, int maxLines) const {
        const float lineHeight = std::ceil(fontSize * 1.45f);
        IRenderContext* mctx = measureContext ? measureContext : GetRenderContext();
        if (mctx && width > 0.0f) {
            mctx->PushState();
            mctx->SetFontSize(fontSize);
            const Size2Di wrapped = mctx->GetTextDimensions(text, Size2Di(static_cast<int>(width), 0));
            const int oneLine = mctx->GetTextLineHeight("Ag");
            mctx->PopState();
            if (wrapped.height > 0 && oneLine > 0)
                return static_cast<float>(std::min(wrapped.height, oneLine * maxLines));
        }
        // No context: the lines the text wraps to by an estimate of its
        // width, a tenth to spare for the room a break by word leaves.
        const int lines = std::clamp(static_cast<int>(std::ceil(
                1.1f * EstimatedTextWidth(text, fontSize) / std::max(40.0f, width))), 1, maxLines);
        return static_cast<float>(lines) * lineHeight;
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasFilerWidget::BuildOperationNote(
            const std::string& note, OperationNoteTone tone, float fontSize, int width) {
        const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
        const ThemeRoles& roles = theme.roles;
        const bool caution = tone == OperationNoteTone::Caution;
        const Color hue = caution ? roles.danger : roles.accent;
        constexpr float kGlyph = 16.0f, kPadX = 12.0f, kPadY = 9.0f, kGap = 10.0f;
        // As tall as the note is, wrapped at the box's width less its glyph
        // and padding (WrappedTextHeight: measured, or estimated without a
        // context), up to six lines.
        const float textWidth = std::max(120.0f, static_cast<float>(width) - 2.0f * kPadX - kGlyph - kGap);
        const float textHeight = WrappedTextHeight(note, fontSize, textWidth, 6) + 2.0f;
        auto box = std::make_shared<UltraCanvasContainer>(
                "FilerOpNoteBox", 0.0f, 2.0f * kPadY + std::max(kGlyph, textHeight) + 2.0f);
        box->layout.SetFlexRow().SetFlexGap(kGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Start);
        box->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                       .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        box->SetPadding(kPadY, kPadX, kPadY, kPadX);
        // A tint of the hue over the dialog's own ground, a stronger one for
        // the edge: Info in the accent's, Caution in the danger colour's.
        box->SetBackgroundColor(MixColors(roles.panel, hue, theme.dark ? 0.16f : 0.08f));
        box->SetBorders(1.0f, MixColors(roles.panel, hue, theme.dark ? 0.45f : 0.30f), 6.0f);

        // The dialogs' own glyphs, drawn as a mask in the hue.
        auto glyph = std::make_shared<UltraCanvasImageElement>("FilerOpNoteGlyph", 0, 0,
                static_cast<long>(kGlyph), static_cast<long>(kGlyph));
        glyph->size.width = CSSLayout::Dimension::Px(kGlyph);
        glyph->size.height = CSSLayout::Dimension::Px(kGlyph);
        glyph->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        glyph->SetFitMode(ImageFitMode::Contain);
        if (glyph->LoadFromFile(NormalizePath(GetResourcesDir() + "media/icons/dialog/" +
                                              (caution ? "warning" : "information") + ".svg"))) {
            glyph->SetMaskColor(hue);
            box->AddChild(glyph);
        }

        auto text = std::make_shared<UltraCanvasLabel>("FilerOpNote", 0.0f, textHeight);
        text->SetText(note);
        text->SetFontSize(fontSize);
        text->SetWrap(TextWrap::WrapWord);
        text->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
        text->SetTextColor(roles.ink);
        text->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        box->AddChild(text);
        return box;
    }

    void UltraCanvasFilerWidget::ConfirmTransfer(const std::vector<std::string>& sources,
                                                 const std::string& destDir,
                                                 bool copyRequested,
                                                 std::function<void(bool copy)> proceed,
                                                 std::function<void()> onCancel) {
        if (!proceed) return;

        // Whole sentences per verb, translated: names as {0}, the count in
        // the language's plural form.
        const std::string verb = copyRequested ? Tr("Copy") : Tr("Move");
        const std::string other = copyRequested ? Tr("Move") : Tr("Copy");
        const std::string destName = PathToUtf8(PathFromUtf8(destDir).filename());
        const std::string into = destName.empty() ? destDir : destName;
        std::vector<FilerEntry> entries = EntriesForPaths(sources);
        // What the question pictures and lists, read as the display lists
        // it: by their paths alone the entries had grey icons and no date.
        for (size_t i = 0; i < entries.size() && i < kOperationListRows; ++i)
            entries[i] = ReadForDisplay(entries[i]);

        OperationDialogSpec spec;
        spec.title = copyRequested ? Tr("Copy files") : Tr("Move files");
        spec.type = DialogType::Question;
        if (sources.size() == 1) {
            const std::string name = RepairLegacyEncodedName(
                    PathToUtf8(PathFromUtf8(sources.front()).filename()));
            spec.question = copyRequested ? TrF("Copy \"{0}\" into \"{1}\"?", name, into)
                                          : TrF("Move \"{0}\" into \"{1}\"?", name, into);
        } else {
            const long long n = static_cast<long long>(sources.size());
            spec.question = LocalisationDetail::Substitute(
                    copyRequested ? TrN("Copy {n} item into \"{0}\"?", "Copy {n} items into \"{0}\"?", n)
                                  : TrN("Move {n} item into \"{0}\"?", "Move {n} items into \"{0}\"?", n),
                    {into});
        }
        // The full paths answer "which folder of that name" - a drop lands on
        // whatever folder happened to be under the cursor.
        const std::string from = CommonParentFolder(sources);
        spec.facts = "**" + Tr("From:") + "** " + (from.empty() ? Tr("several folders")
                                                               : FactPath(from))
                   + "\n\n**" + Tr("Into:") + "** " + FactPath(destDir);
        const std::string sizeLabel = "\n\n**" + Tr("Size:") + "** ";
        // How much is going: the set's tally, or a single entry's own size.
        // What a folder holds comes from the background walk the info bar
        // uses; the dialog opens at once and the line fills in as walks land.
        const std::string placeFacts = spec.facts;
        auto sizeFacts = [this, placeFacts, sizeLabel, entries]() {
            if (entries.empty()) return placeFacts;
            return placeFacts + sizeLabel + CountedSizeFact(entries);
        };
        spec.facts = sizeFacts();
        spec.liveFacts = sizeFacts;
        if (entries.size() > 1) {
            spec.listed.assign(entries.begin(), entries.begin() +
                    static_cast<std::ptrdiff_t>(std::min(entries.size(), kOperationListRows)));
            if (entries.size() > spec.listed.size())
                spec.listCaption = TrF("The first {0} of {1} items:", spec.listed.size(),
                                       entries.size());
        }
        // Both verbs, the requested one as the coloured default: a drop with
        // the wrong modifier is put right here instead of by a second drag.
        spec.buttons = {{verb, DialogButtonRole::Default},
                        {other, DialogButtonRole::Normal},
                        {Tr("Cancel"), DialogButtonRole::Cancel}};
        spec.width = entries.size() > 1 ? 600 : 540;
        // The question and its facts as elements, in the style the host
        // chose. The dialog keeps both as its message and details all the
        // same - what it says, to anything that asks it - without showing
        // them a second time.
        spec.messageAsElements = true;
        if (transferDialogStyle == FilerTransferDialogStyle::Cards) {
            BuildTransferCards(spec, entries, from, destDir);
            // One answer stands out; the other verb sits apart from it.
            spec.buttons[1].label = copyRequested ? Tr("Move instead") : Tr("Copy instead");
            spec.buttons[1].aside = true;
        } else {
            BuildTransferSummary(spec, entries, from, destDir);
        }

        const bool shown = ShowOperationDialog(spec,
                [proceed, onCancel, copyRequested](size_t button, bool) {
                    if (button == 0) proceed(copyRequested);
                    else if (button == 1) proceed(!copyRequested);
                    else if (onCancel) onCancel();
                },
                onCancel);
        if (!shown) proceed(copyRequested);   // dialogs disabled - the drop still happens
    }

    // ===== NATIVE DRAG & DROP =====
    bool UltraCanvasFilerWidget::StartNativeDragOfSelection() {
        std::vector<std::string> paths;
        for (const FilerEntry& e : GetSelectedEntries()) paths.push_back(e.path);
        return StartNativeDragOfPaths(paths);
    }

    bool UltraCanvasFilerWidget::StartNativeDragOfPaths(
            const std::vector<std::string>& paths) {
        UltraCanvasWindowBase* win = GetWindow();
        if (!win || paths.empty()) return false;

        // The pointer leaves for the drag: drop the hover state now, the
        // widget won't see mouse events until the drag ends.
        if (hoveredIndex != -1) { hoveredIndex = -1; RequestRedraw(); }
        HideHoverTooltip();

        // The drop target performs the copy / move itself; after a move this
        // folder needs a rescan to drop the vanished entries.
        std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
        return win->StartNativeFileDrag(paths,
                [weakSelf](bool accepted, bool moved) {
                    if (!accepted || !moved) return;
                    if (auto self = weakSelf.lock()) {
                        auto* filer = static_cast<UltraCanvasFilerWidget*>(self.get());
                        filer->Refresh();
                        filer->NotifyFolderModified();   // files left this folder
                    }
                });
    }

    void UltraCanvasFilerWidget::AcceptDroppedFiles(const std::vector<std::string>& paths,
                                                    const std::string& destDir,
                                                    bool copy) {
        if (paths.empty()) return;
        const std::string dest = destDir.empty() ? currentPath : destDir;
        if (dest.empty()) return;   // a page of tiles that shows no folder
        // A remote folder has no local disk to copy onto: the files go up.
        if (isRemotePath && isRemotePath(dest)) {
            UploadDroppedFiles(paths, dest);
            return;
        }
        std::error_code ec;
        if (!fs::is_directory(UltraCanvas::PathFromUtf8(dest), ec)) return;

        // The reverse of the upload above: entries dropped here that live
        // on a drive come DOWN into this folder, and the local paste below
        // would only hand std::filesystem an ultracloud:// path no disk has.
        // A drop can carry both kinds at once - a selection dragged from a
        // drive pane and one from a local pane - so each half goes its own
        // way.
        std::vector<std::string> remoteSources, localSources;
        for (const std::string& p : paths) {
            if (isRemotePath && isRemotePath(p)) remoteSources.push_back(p);
            else                                 localSources.push_back(p);
        }
        if (!remoteSources.empty()) DownloadDroppedFiles(remoteSources, dest);
        if (localSources.empty()) return;

        // The rest goes the way a drop on a folder of this display goes:
        // entries already in the folder are skipped, the question is asked
        // when the drop confirmation covers this verb (and offers the other
        // one beside it), a taken name raises the conflict dialog, and the
        // folder is re-read and reported once the paste is done.
        DropPathsInto(localSources, dest, copy);
    }

    std::string UltraCanvasFilerWidget::UniquePathIn(
            const std::string& folder, const std::string& baseName,
            const std::function<bool(const std::string&)>& alsoTaken) {
        fs::path base(UltraCanvas::PathFromUtf8(baseName));
        std::string stem = PathToUtf8(base.stem());
        std::string ext = PathToUtf8(base.extension());   // includes the dot
        fs::path dir(UltraCanvas::PathFromUtf8(folder));
        fs::path candidate = dir / PathFromUtf8(baseName);
        std::error_code ec;
        int n = 2;
        // A name is free when nothing on the disk has it and the caller has
        // not already promised it to something still on its way.
        auto taken = [&](const fs::path& p) {
            if (fs::exists(p, ec)) return true;
            return alsoTaken && alsoTaken(PathToUtf8(p));
        };
        while (taken(candidate)) {
            candidate = dir / PathFromUtf8(stem + " (" + std::to_string(n++) + ")" + ext);
        }
        return PathToUtf8(candidate);
    }

    std::string UltraCanvasFilerWidget::UniqueChildPath(const std::string& baseName) const {
        return UniquePathIn(currentPath, baseName);
    }

    void UltraCanvasFilerWidget::Paste() {
        // The system clipboard wins: it holds whatever was copied last,
        // whether here (mirrored by SelectionToClipboard) or in another
        // program. The internal clipboard is the fallback when no system
        // clipboard is available - and the only place entries copied off a
        // drive are kept, since their paths are no use to other programs.
        std::vector<std::string> paths;
        bool cut = false;
        if (UltraCanvasClipboard* cb = GetClipboard()) {
            cb->GetFiles(paths, cut);
        }
        if (paths.empty()) {
            paths = clipboardPaths;
            cut = clipboardCut;
        }
        if (paths.empty()) {
            // No files on either clipboard: paste raw clipboard data (an
            // image or text copied in another program) as a new file. That
            // writes with std::filesystem, so a drive cannot take it.
            if (RefuseWriteHere(Tr("Cannot paste on a drive: there is no single server operation for it."))) return;
            PasteClipboardDataAsFile();
            return;
        }

        // Pasting INTO a drive is an upload, exactly as dropping the same
        // files on it is. This used to be refused outright, so the keyboard
        // could not do what the mouse already did.
        if (ShowingRemoteFolder()) {
            if (AnyRemotePath(paths)) {
                ReportError(Tr("Moving or copying within a drive is not supported "
                               "yet - copy the files to this computer first."));
                return;
            }
            UploadDroppedFiles(paths);
            return;
        }

        // Pasting a drive's entries into a local folder is a download. The
        // paste machinery below would hand std::filesystem an ultracloud://
        // path no disk has, which is why this used to do nothing at all. A
        // clipboard can hold both kinds at once, so each half goes its own way.
        std::vector<std::string> remoteSources, localSources;
        for (const std::string& p : paths) {
            if (isRemotePath && isRemotePath(p)) remoteSources.push_back(p);
            else                                 localSources.push_back(p);
        }
        if (!remoteSources.empty()) DownloadDroppedFiles(remoteSources, currentPath);
        if (localSources.empty()) return;

        PasteFilesInto(currentPath, std::move(localSources), cut,
                       [this, cut](bool changed) {
            // A cut is consumed by its paste, even a partially skipped one.
            if (cut) { clipboardPaths.clear(); clipboardCut = false; }
            Refresh();
            if (changed) NotifyFolderModified();
        });
    }

    namespace {
        // Is `path` equal to `ancestor` or somewhere below it?
        bool PathIsSameOrBelow(const std::string& path, const std::string& ancestor) {
            if (ancestor.empty() || path.size() < ancestor.size()) return false;
            if (path.compare(0, ancestor.size(), ancestor) != 0) return false;
            return path.size() == ancestor.size() ||
                   path[ancestor.size()] == '/' || path[ancestor.size()] == '\\' ||
                   ancestor.back() == '/' || ancestor.back() == '\\';
        }

        // The same, by the platform's rule for names: Windows paths differ
        // in case ("c:\\Users" from one API, "C:\\Users" from another) and
        // in nothing else.
        bool PathIsSameOrBelowCI(const std::string& path, const std::string& ancestor) {
#if defined(_WIN32) || defined(_WIN64)
            return PathIsSameOrBelow(ToLowerCase(path), ToLowerCase(ancestor));
#else
            return PathIsSameOrBelow(path, ancestor);
#endif
        }

        // The operation dialogs' list delegate: the default one, with the
        // file display's own icon for the entry drawn in front of the name.
        class FilerOperationListDelegate : public UltraCanvasDefaultListDelegate {
        public:
            std::vector<FilerEntry> entries;
            int iconColumn = 0;   // the Name column
            std::function<void(IRenderContext*, const FilerEntry&, const Rect2Di&)> drawIcon;

            void RenderItem(IRenderContext* ctx, const IListModel* listModel,
                            int row, int column,
                            const ListItemStyleOption& option) override {
                if (column != iconColumn || row < 0 ||
                    row >= static_cast<int>(entries.size()) || !drawIcon) {
                    UltraCanvasDefaultListDelegate::RenderItem(ctx, listModel, row, column, option);
                    return;
                }
                constexpr int kIcon = 16, kGap = 6, kPad = 4;
                const Rect2Di icon(option.columnX + kPad,
                                   option.rect.y + (option.rect.height - kIcon) / 2,
                                   kIcon, kIcon);
                ctx->PushState();
                drawIcon(ctx, entries[static_cast<size_t>(row)], icon);
                ctx->PopState();
                ListItemStyleOption shifted = option;
                shifted.columnX += kPad + kIcon + kGap - 6;   // the default pads by 6
                shifted.columnWidth -= kPad + kIcon + kGap - 6;
                UltraCanvasDefaultListDelegate::RenderItem(ctx, listModel, row, column, shifted);
            }
        };

        constexpr int kOperationListRowHeight = 22;
        constexpr int kOperationSummaryWidth = 700;   // the summary at the end, as wide as a question
        constexpr int kOperationListHeaderHeight = 24;

        // Whether a Replace on `condition` replaces `dest` with `src` - and
        // when it does not, the reason the summary lists. Worker-side: reads
        // the two files' sizes and times and nothing else.
        bool ReplaceConditionMet(PasteReplaceCondition condition, const fs::path& src,
                                 const fs::path& dest, std::string& whyKept) {
            if (condition == PasteReplaceCondition::Unconditionally) return true;
            std::error_code ec1, ec2, ec3, ec4;
            const auto srcSize = fs::file_size(src, ec1);
            const auto destSize = fs::file_size(dest, ec2);
            const auto srcTime = fs::last_write_time(src, ec3);
            const auto destTime = fs::last_write_time(dest, ec4);
            switch (condition) {
                case PasteReplaceCondition::IfNewer:
                    // A time that cannot be read is no reason to replace.
                    if (!ec3 && !ec4 && srcTime > destTime) return true;
                    whyKept = Tr("Kept: the existing file is not older");
                    return false;
                case PasteReplaceCondition::IfOlder:
                    if (!ec3 && !ec4 && srcTime < destTime) return true;
                    whyKept = Tr("Kept: the existing file is not newer");
                    return false;
                case PasteReplaceCondition::IfLarger:
                    if (!ec1 && !ec2 && srcSize > destSize) return true;
                    whyKept = Tr("Kept: the existing file is not smaller");
                    return false;
                case PasteReplaceCondition::IfDifferent:
                    // What cannot be compared counts as different: replacing
                    // is what was asked for.
                    if (ec1 || ec2 || ec3 || ec4 || srcSize != destSize || srcTime != destTime)
                        return true;
                    whyKept = Tr("Kept: same size and date");
                    return false;
                default:
                    return true;
            }
        }

        // Whether two files are the same as far as the conflict question
        // tells them apart: the same size and the same modified time. What
        // cannot be read is not called identical. Worker-side.
        bool FilesIdentical(const fs::path& a, const fs::path& b) {
            std::error_code ec1, ec2, ec3, ec4;
            const auto sizeA = fs::file_size(a, ec1);
            const auto sizeB = fs::file_size(b, ec2);
            const auto timeA = fs::last_write_time(a, ec3);
            const auto timeB = fs::last_write_time(b, ec4);
            return !ec1 && !ec2 && !ec3 && !ec4 && sizeA == sizeB && timeA == timeB;
        }

        // The controls of a dialog's foldable options panel, and the choice
        // they report: kept alive with the dialog (OperationDialogSpec::
        // optionsState), since the group's handlers point into it. `flag` is
        // an optional checkbox under the radios (Keep both: skip identical),
        // and `detailSuffix` what it adds to the header's detail while on.
        struct OptionsPanelState {
            UltraCanvasRadioGroup group;
            std::vector<std::shared_ptr<UltraCanvasRadio>> radios;
            int choice = 0;
            std::shared_ptr<UltraCanvasCheckbox> flagBox;
            bool flag = false;
            std::string detailSuffix;
            std::function<std::string(int)> detailFor;
        };

        // The width of a row in an options panel of a dialog `dialogWidth`
        // wide: the dialog's padding, the panel's border and the body's.
        int OptionsRowWidth(int dialogWidth) {
            return dialogWidth - 2 * static_cast<int>(ModalDialogStyle().padding) - 2 - 20;
        }

        // A panel that folds to a header ("Replace options") over one radio
        // per choice, `initial` checked. The header's detail names the choice
        // in force (`details`, one per choice), so a folded panel still says
        // what it will do. Its height is set for its rows, so the dialog can
        // grow by exactly that when it opens.
        std::shared_ptr<UltraCanvasCollapsiblePanel> BuildChoicePanel(
                const std::string& id, const std::string& title,
                const std::vector<std::string>& choices,
                const std::vector<std::string>& details, int initial, bool open,
                float fontSize, int rowWidth, std::shared_ptr<OptionsPanelState>& outState) {
            auto state = std::make_shared<OptionsPanelState>();
            state->choice = initial;
            auto panel = CreateCollapsiblePanel(id, title);
            panel->SetResizable(false);
            auto body = panel->GetBody();
            body->layout.SetFlexColumn().SetFlexGap(2)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Start);
            body->SetPadding(6, 10, 6, 10);
            constexpr float kRow = 22.0f;
            for (size_t i = 0; i < choices.size(); ++i) {
                auto radio = UltraCanvasRadio::Create(id + "-" + std::to_string(i), -1, -1,
                                                      choices[i], static_cast<int>(i) == initial);
                if (fontSize > 0.0f) {
                    RadioVisualStyle vs = radio->GetVisualStyle();
                    vs.base.fontSize = fontSize;
                    radio->SetVisualStyle(vs);
                    radio->SetFollowTheme(true);   // the theme's colours over the size
                }
                // Radios do not wrap: a row takes the whole width the dialog
                // gives the panel, so a long translation is not cut short.
                radio->size.width = CSSLayout::Dimension::Px(rowWidth);
                radio->size.height = CSSLayout::Dimension::Px(kRow);
                radio->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                state->group.AddRadioButton(radio);
                state->radios.push_back(radio);
                body->AddChild(radio);
            }
            state->detailFor = [details](int i) {
                return i >= 0 && static_cast<size_t>(i) < details.size()
                        ? details[static_cast<size_t>(i)] : std::string();
            };
            panel->SetDetail(state->detailFor(initial));
            OptionsPanelState* raw = state.get();
            UltraCanvasCollapsiblePanel* rawPanel = panel.get();
            state->group.onSelectionChanged = [raw, rawPanel](
                    std::shared_ptr<UltraCanvasRadio> selected) {
                for (size_t i = 0; i < raw->radios.size(); ++i)
                    if (raw->radios[i] == selected) raw->choice = static_cast<int>(i);
                rawPanel->SetDetail(raw->detailFor(raw->choice) +
                                    (raw->flag ? raw->detailSuffix : std::string()));
            };
            panel->SetExpandedHeight(static_cast<float>(choices.size()) * (kRow + 2.0f) + 14.0f
                                     + panel->GetStyle().headerHeight);
            panel->SetExpanded(open);
            panel->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                             .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            outState = state;
            return panel;
        }

        // A checkbox under a choice panel's radios (`state->flag`), the
        // panel made taller by its row; while it is on, the header's detail
        // ends in `detailSuffix`.
        void AddPanelFlag(UltraCanvasCollapsiblePanel& panel, OptionsPanelState& state,
                          const std::string& id, const std::string& text,
                          const std::string& detailSuffix, bool on, float fontSize, int rowWidth) {
            constexpr float kRow = 22.0f;
            auto box = std::make_shared<UltraCanvasCheckbox>(id, 0, 0, static_cast<float>(rowWidth),
                                                             kRow, text);
            if (fontSize > 0.0f) box->SetFontSize(fontSize);
            box->SetChecked(on);
            box->size.width = CSSLayout::Dimension::Px(rowWidth);
            box->size.height = CSSLayout::Dimension::Px(kRow);
            box->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            box->SetMargin(6, 0, 0, 0);
            state.flag = on;
            state.detailSuffix = detailSuffix;
            OptionsPanelState* raw = &state;
            UltraCanvasCollapsiblePanel* rawPanel = &panel;
            box->onStateChanged = [raw, rawPanel](CheckedState, CheckedState now) {
                raw->flag = (now == CheckedState::Checked);
                rawPanel->SetDetail(raw->detailFor(raw->choice) +
                                    (raw->flag ? raw->detailSuffix : std::string()));
            };
            panel.GetBody()->AddChild(box);
            state.flagBox = box;
            panel.SetExpandedHeight(panel.GetExpandedHeight() + kRow + 8.0f);
            panel.SetDetail(state.detailFor(state.choice) + (on ? detailSuffix : std::string()));
        }
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasFilerWidget::BuildOperationEntryList(
            const std::string& id, const std::vector<FilerEntry>& listed,
            const std::vector<std::string>& rowNotes,
            const std::vector<std::string>& rowLabels, bool details,
            int visibleRows, int& outHeight, int width) {
        outHeight = 0;
        if (listed.empty()) return nullptr;
        const bool labels = rowLabels.size() == listed.size();
        const bool notes = rowNotes.size() == listed.size();
        const int rows = static_cast<int>(std::min<size_t>(listed.size(),
                static_cast<size_t>(std::max(1, visibleRows))));
        outHeight = kOperationListHeaderHeight + rows * kOperationListRowHeight + 2;

        // Name (with the display's own icon for the entry), size, date - the
        // columns of the Details view, formatted the same way - plus a label
        // column in front ("Existing" / "Pasted") and a note column after
        // ("newer", or why an entry was skipped) when the rows carry them.
        // Name and reason alone (the summary): the name up to 45 % of the
        // list, the reason the rest - a reason in German or Finnish runs far
        // longer than "In use", and a fixed column cut it off mid-word.
        constexpr int kScrollbarAndBorder = 18;
        int nameWidth = details ? (notes ? 230 : 270) : 280;
        int reasonWidth = details ? 90 : 260;
        if (notes && !details && !labels && width > 0) {
            const int room = std::max(300, width - kScrollbarAndBorder);
            nameWidth = std::min(280, room * 45 / 100);
            reasonWidth = room - nameWidth;
        }
        // Modified as wide as the longest date it shows, as the person's
        // formats write it: "12/14/2026 3:12 PM" is half again as long as
        // "14.12.2026 15:12", and a fixed 130 px cut the English one off
        // while the list had room to spare. The dates are measured in the
        // rows' font where a context is at hand (the widget is on a window) -
        // an estimate per character still cut "PM" off - and estimated
        // without one. The name takes what the other columns leave of the
        // list, so the room is used, not left empty at the right.
        constexpr int kSizeWidth = 80, kCellPadding = 12;
        const float rowFont = style.smallFontSize > 0.0f ? style.smallFontSize : 11.0f;
        int modifiedWidth = 130;
        // The label in front and the note after ("Existing" ... "same date")
        // as wide as the widest of them, measured as the dates are: fixed,
        // they cut the German "Vorhanden" and "gleiches Datum" short.
        int labelWidth = 76;
        IRenderContext* mctx = measureContext ? measureContext : GetRenderContext();
        if (mctx) mctx->PushState();
        auto widthOf = [mctx](const std::string& text, float size) {
            if (!mctx) return EstimatedTextWidth(text, size);
            mctx->SetFontSize(size);
            return static_cast<float>(mctx->GetTextLineWidth(text));
        };
        if (labels) {
            float widest = 0.0f;
            for (const std::string& label : rowLabels) widest = std::max(widest, widthOf(label, rowFont));
            labelWidth = std::max(labelWidth, static_cast<int>(std::ceil(widest)) + kCellPadding + 8);
        }
        // Folders have no size of their own here: a list of folders alone
        // (the folder name-taken question) leaves the column out.
        const bool sizes = details && std::any_of(listed.begin(), listed.end(),
                [](const FilerEntry& e) { return !e.isDirectory; });
        if (details) {
            float widest = widthOf(Tr("Modified"), 10.0f);
            for (const FilerEntry& e : listed)
                if (e.modifiedTime)
                    widest = std::max(widest, widthOf(FormatTime(e.modifiedTime), rowFont));
            modifiedWidth = std::max(110, static_cast<int>(std::ceil(widest)) + kCellPadding + 8);
            if (notes) {
                float widestNote = 0.0f;
                for (const std::string& note : rowNotes) widestNote = std::max(widestNote, widthOf(note, rowFont));
                reasonWidth = std::max(reasonWidth, static_cast<int>(std::ceil(widestNote)) + kCellPadding + 8);
            }
            if (width > 0) {
                // The columns within the list: past its width a horizontal
                // scrollbar came up over the second of two rows. Short names
                // give up their spare room first (a fixed 160 px for the name
                // cut the German "gleiches Datum" beside "Budget.xlsx"), then
                // the note, down to what "newer" needs, then the name.
                const int room = width - kScrollbarAndBorder;
                const int fixed = (labels ? labelWidth : 0) + (sizes ? kSizeWidth : 0) + modifiedWidth;
                float widestName = 0.0f;
                for (const FilerEntry& e : listed)
                    widestName = std::max(widestName, widthOf(RepairLegacyEncodedName(e.name), rowFont));
                constexpr int kIconRoom = 24;
                const int nameFloor = std::clamp(static_cast<int>(std::ceil(widestName)) + kIconRoom
                                                 + kCellPadding + 8, 120, 160);
                if (notes) reasonWidth = std::max(90, std::min(reasonWidth, room - fixed - nameFloor));
                nameWidth = std::max(120, room - fixed - (notes ? reasonWidth : 0));
            }
        }
        if (mctx) mctx->PopState();
        auto model = std::make_shared<UltraCanvasMultiColumnListModel>();
        if (labels) model->AddColumn(ListColumnDef("", labelWidth));
        model->AddColumn(ListColumnDef(Tr("Name"), nameWidth));
        if (details) {
            if (sizes) model->AddColumn(ListColumnDef(Tr("Size"), kSizeWidth, TextAlignment::Right));
            model->AddColumn(ListColumnDef(Tr("Modified"), modifiedWidth));
        }
        if (notes) model->AddColumn(ListColumnDef(details ? "" : Tr("Reason"), reasonWidth));
        for (size_t i = 0; i < listed.size(); ++i) {
            const FilerEntry& e = listed[i];
            std::vector<std::string> cells;
            if (labels) cells.push_back(rowLabels[i]);
            cells.push_back(RepairLegacyEncodedName(e.name));
            if (details) {
                if (sizes) cells.push_back(e.isDirectory ? std::string() : FormatSize(e.size));
                cells.push_back(e.modifiedTime ? FormatTime(e.modifiedTime) : std::string());
            }
            if (notes) cells.push_back(rowNotes[i]);
            MultiColumnListItem item(cells);
            item.tooltip = RepairLegacyEncodedName(e.path);
            model->AddItem(item);
        }

        auto list = std::make_shared<UltraCanvasListView>(id, 0, 0, 0, outHeight);
        // The list's own shape over the theme's colours. Setting a style by
        // hand stops an element following the theme, which left the rows
        // white and the header light grey in a dark dialog: a list that was
        // following picks the theme up again below, once its delegate is in.
        const bool followTheme = list->GetFollowTheme();
        ListViewStyle listStyle = list->GetStyle();
        listStyle.showHeader = true;
        listStyle.headerHeight = kOperationListHeaderHeight;
        listStyle.headerFontSize = 10;
        listStyle.rowHeight = kOperationListRowHeight;
        listStyle.alternateRowColors = true;
        list->SetStyle(listStyle);
        auto delegate = std::make_shared<FilerOperationListDelegate>();
        delegate->entries = listed;
        delegate->iconColumn = labels ? 1 : 0;
        delegate->drawIcon = [this](IRenderContext* ctx, const FilerEntry& e,
                                    const Rect2Di& r) { DrawEntryIcon(ctx, e, r); };
        delegate->SetFontSize(rowFont);
        delegate->SetRowHeight(kOperationListRowHeight);
        list->SetModel(model);
        list->SetDelegate(delegate);
        if (followTheme) list->SetFollowTheme(true);
        list->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return list;
    }

    bool UltraCanvasFilerWidget::ShowOperationDialog(
            const OperationDialogSpec& spec,
            std::function<void(size_t button, bool applyToAll)> onAnswer,
            std::function<void()> onDismiss) {
        if (spec.buttons.empty()) return false;

        int listHeight = 0;
        // The room the list has: the dialog's width less its padding.
        const int listWidth = spec.width - 2 * static_cast<int>(ModalDialogStyle().padding);
        auto list = BuildOperationEntryList("FilerOpList", spec.listed, spec.rowNotes,
                                            spec.rowLabels, spec.listDetails,
                                            spec.listVisibleRows, listHeight, listWidth);

        DialogConfig cfg;
        cfg.title = spec.title;
        cfg.dialogType = spec.type;
        cfg.message = spec.question;
        cfg.details = spec.facts;
        cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
        cfg.showIcon = spec.showIcon;
        cfg.width = spec.width;
        // A starting height; ShowModal fits the window to the message and to
        // the elements below it (each of which carries its own height).
        cfg.height = 200 + (spec.listCaption.empty() ? 0 : 24)
                   + (list ? listHeight + 8 : 0) + (spec.note.empty() ? 0 : 44)
                   + (spec.applyToAllLabel.empty() ? 0 : 30)
                   + 22 * static_cast<int>(std::count(spec.facts.begin(), spec.facts.end(), '\n') / 2);

        auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
        if (!dialog) return false;
        // The display's own sizes, for the message and the buttons alike:
        // a host running its UI at 9 gets a dialog at 9, not the dialog's
        // default 12 over a window of smaller text. Before the buttons are
        // added, so each takes the size as it is created.
        const ModalDialogStyle fonts = DialogStyleForFonts(dialog->GetStyle());
        dialog->SetStyle(fonts);
        const float smallFont = fonts.detailsFontSize;

        if (spec.messageAsElements) dialog->SetMessageVisible(false);
        for (const auto& element : spec.content) {
            if (element) dialog->AddDialogElement(element);
        }
        if (!spec.listCaption.empty()) {
            auto caption = std::make_shared<UltraCanvasLabel>("FilerOpListCaption", 0, 0, 0, 18);
            caption->SetText(spec.listCaption);
            caption->SetFontSize(smallFont);
            caption->SetThemeVariant(LabelVariant::Muted);   // the theme's muted ink, light or dark
            caption->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            dialog->AddDialogElement(caption);
        }
        if (list) dialog->AddDialogElement(list);
        if (!spec.note.empty() && spec.noteTone != OperationNoteTone::Plain) {
            // Under the list too, in a tinted box of its own.
            dialog->AddDialogElement(BuildOperationNote(spec.note, spec.noteTone, smallFont, listWidth));
        } else if (!spec.note.empty()) {
            // Under the list, so it is read after what it is about, wrapped
            // by word over as many lines as it takes at the list's width (up
            // to six): two fixed lines cut a German note's third one off.
            auto note = std::make_shared<UltraCanvasLabel>("FilerOpNote", 0.0f,
                    WrappedTextHeight(spec.note, smallFont, static_cast<float>(listWidth), 6) + 4.0f);
            note->SetText(spec.note);
            note->SetFontSize(smallFont);
            note->SetWrap(TextWrap::WrapWord);
            note->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
            note->SetThemeVariant(LabelVariant::Muted);
            note->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            dialog->AddDialogElement(note);
        }
        if (spec.options) {
            // The foldable panel, last above the answers. The window was
            // fitted to it as it opens; folding or unfolding it later moves
            // the window's foot by what the panel's body takes.
            dialog->AddDialogElement(spec.options);
            const CollapsiblePanelStyle& ps = spec.options->GetStyle();
            const int delta = static_cast<int>(std::lround(
                    spec.options->GetExpandedHeight() - (ps.headerHeight + 2.0f * ps.borderWidth)));
            auto previous = spec.options->onExpandedChanged;
            UltraCanvasModalDialog* raw = dialog.get();
            spec.options->onExpandedChanged = [raw, delta, previous](bool expanded) {
                if (delta > 0)
                    raw->SetWindowSize(static_cast<int>(raw->GetWidth()),
                                       static_cast<int>(raw->GetHeight()) + (expanded ? delta : -delta));
                if (previous) previous(expanded);
            };
        }

        // The scope, on a row of its own above the answers: "Apply to all
        // 7 remaining conflicts". Beside three or four buttons it did not
        // fit a German window - the label was cut short and the last button
        // pushed out of it - so it takes the dialog's whole width here.
        auto applyToAll = std::make_shared<bool>(spec.applyToAllChecked);
        if (!spec.applyToAllLabel.empty()) {
            auto box = std::make_shared<UltraCanvasCheckbox>("FilerOpApplyAll", 0, 0,
                    static_cast<float>(listWidth), 22.0f, spec.applyToAllLabel);
            box->SetFontSize(smallFont);
            box->SetChecked(spec.applyToAllChecked);
            box->size.height = CSSLayout::Dimension::Px(22);
            box->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            box->onStateChanged = [applyToAll](CheckedState, CheckedState now) {
                *applyToAll = (now == CheckedState::Checked);
            };
            dialog->AddDialogElement(box);
        }

        // The buttons only record which one was pressed; the answer runs from
        // onResult, once the dialog is closed, so a continuation that opens
        // the next question never stacks a window on this one. Escape and
        // the close box land in onResult without a recorded button.
        auto chosen = std::make_shared<std::optional<size_t>>();
        for (size_t i = 0; i < spec.buttons.size(); ++i) {
            const OperationDialogButton& b = spec.buttons[i];
            const DialogResult result = b.role == DialogButtonRole::Cancel
                    ? DialogResult::Cancel : DialogResult::Yes;
            if (b.aside) {
                // Apart from the answers, and quieter than them: no frame
                // until the pointer is over it.
                const float width = 24.0f + 0.6f * fonts.buttonFontSize
                                          * static_cast<float>(b.label.size());
                auto aside = std::make_shared<UltraCanvasButton>(
                        "FilerOpAside", 0, 0, static_cast<long>(width),
                        static_cast<long>(fonts.buttonHeight));
                aside->SetText(b.label);
                ButtonStyle quiet = aside->GetStyle();
                quiet.normalColor = Color(0, 0, 0, 0);
                quiet.borderWidth = 0.0f;
                aside->SetStyle(quiet);
                if (fonts.buttonFontSize > 0.0f) aside->SetFontSize(fonts.buttonFontSize);
                aside->onClick = [chosen, i, result, dialog = dialog.get()]() {
                    *chosen = i;
                    dialog->CloseDialog(result);
                };
                dialog->AddFooterElement(aside);
                continue;
            }
            dialog->AddCustomButton(b.label, result, b.role, [chosen, i]() { *chosen = i; });
        }
        if (spec.liveFacts || spec.liveContent) {
            liveFactsDialog = dialog;
            liveFactsSource = spec.liveFacts;
            liveContentSource = spec.liveContent;
        }
        auto alive = thumbAlive;
        // The options panel's state reports into memory the radios' handlers
        // point at: it goes with the dialog's answer, not before.
        std::shared_ptr<void> optionsState = spec.optionsState;
        dialog->onResult = [this, alive, chosen, applyToAll, onAnswer, onDismiss,
                            optionsState](DialogResult) {
            // The answer is in: later walks have nothing left to update.
            if (alive->load()) {
                liveFactsDialog.reset();
                liveFactsSource = nullptr;
                liveContentSource = nullptr;
            }
            if (chosen->has_value()) {
                if (onAnswer) onAnswer(**chosen, *applyToAll);
            } else if (onDismiss) {
                onDismiss();
            }
        };
        UltraCanvasDialogManager::ShowDialog(dialog, nullptr, GetWindow());
        return true;
    }

    void UltraCanvasFilerWidget::RefreshLiveDialogFacts() {
        if (!liveFactsSource && !liveContentSource) return;
        auto dialog = liveFactsDialog.lock();
        if (!dialog) {
            liveFactsSource = nullptr;
            liveContentSource = nullptr;
            return;
        }
        if (liveContentSource) liveContentSource();
        if (!liveFactsSource) return;
        const std::string facts = liveFactsSource();
        if (facts != dialog->GetDetails()) dialog->SetDetails(facts);
    }

    void UltraCanvasFilerWidget::PasteFilesInto(std::string folder,
                                                std::vector<std::string> paths,
                                                bool cut,
                                                std::function<void(bool changed)> onDone) {
        // A move changes where the files live whichever gesture asked for it:
        // when the confirmation covers moves, a Cut + Paste asks the question
        // a dropped move asks - and offers Copy beside Move, as that does.
        // (A drop has already asked by the time it gets here; it goes through
        // StartPaste directly.) The paste checks the same preconditions.
        std::error_code ec;
        if (cut && !paths.empty() && !pendingPaste && !fileOp &&
            PasteMoveNeedsConfirmation() &&
            fs::is_directory(PathFromUtf8(folder), ec)) {
            auto done = std::make_shared<std::function<void(bool)>>(std::move(onDone));
            ConfirmTransfer(paths, folder, /*copyRequested=*/false,
                    [this, folder, paths, done](bool copy) {
                        StartPaste(folder, paths, /*cut=*/!copy, *done);
                    },
                    [done]() { if (*done) (*done)(false); });
            return;
        }
        StartPaste(std::move(folder), std::move(paths), cut, std::move(onDone));
    }

    void UltraCanvasFilerWidget::StartPaste(std::string folder,
                                            std::vector<std::string> paths,
                                            bool cut,
                                            std::function<void(bool changed)> onDone) {
        // The copy again's answer for names that are taken, meant for this
        // paste alone: taken now, so a paste that cannot start leaves none
        // behind for the next.
        const std::optional<FilerRetryConflictAnswer> chosen = nextPasteConflicts;
        nextPasteConflicts.reset();
        // One paste (and its dialogs) at a time, and one file operation at a
        // time: a paste started while a delete is still running would share
        // the progress session with it and report into the wrong window.
        if (pendingPaste || fileOp || paths.empty()) {
            if (onDone) onDone(false);
            return;
        }
        std::error_code ec;
        if (!fs::is_directory(PathFromUtf8(folder), ec)) {
            ReportError(TrF("Cannot paste here: {0} is not a writable folder", folder));
            if (onDone) onDone(false);
            return;
        }
        // A move renames the source away, which fails while something still
        // holds it open - the host's preview pane being the usual culprit.
        // Letting the sources go out of the selection closes that preview
        // before the first rename is attempted.
        if (cut) DeselectPathsForModification(paths);
        pendingPaste = std::make_unique<PendingPaste>();
        // A move renames its folders away, which Windows refuses while
        // anything holds a folder inside one open - a folder watch of
        // another display showing it, say. Watches let go until it is done.
        if (cut) {
            std::vector<std::string> folders;
            for (const std::string& p : paths)
                if (fs::is_directory(fs::symlink_status(PathFromUtf8(p), ec))) folders.push_back(p);
            ec.clear();
            if (!folders.empty())
                pendingPaste->watchHold =
                        std::make_unique<UltraCanvasFolderWatchHold>(std::move(folders));
        }
        pendingPaste->folder = std::move(folder);
        pendingPaste->sources = std::move(paths);
        pendingPaste->itemFolders.assign(pendingPaste->sources.size(), std::string());
        pendingPaste->itemKinds.assign(pendingPaste->sources.size(),
                                       PendingPaste::ItemKind::Entry);
        pendingPaste->cut = cut;
        pendingPaste->requested = pendingPaste->sources.size();
        pendingPaste->onDone = std::move(onDone);
        // A copy again from the summary brings the answer chosen there for
        // names that are taken, in place of the host's standing one - under a
        // standing Skip the copy again would otherwise skip every file again.
        FilerConflictPolicy policy = conflictPolicy;
        if (chosen && chosen->how != FilerRetryConflicts::Policy) {
            policy = chosen->how == FilerRetryConflicts::KeepBoth ? FilerConflictPolicy::KeepBoth
                   : chosen->how == FilerRetryConflicts::Replace  ? FilerConflictPolicy::Replace
                                                             : FilerConflictPolicy::Ask;
            pendingPaste->replaceCondition = chosen->condition;
        }
        // Keep both but skip identical files is no host policy: it is set as
        // the answer for every file conflict of the paste, as one is.
        if (chosen && chosen->how == FilerRetryConflicts::KeepBothUnlessIdentical) {
            pendingPaste->action = PasteConflictAction::KeepBothUnlessIdentical;
            pendingPaste->applyToAll = true;
        }
        // The host's standing answers, where it gave any: they stand in for
        // the first dialog of each kind, the way an "Apply to all" does.
        switch (policy) {
            case FilerConflictPolicy::KeepBoth:
                pendingPaste->action = PasteConflictAction::KeepBoth;
                pendingPaste->applyToAll = true;
                break;
            case FilerConflictPolicy::Replace:
                pendingPaste->action = PasteConflictAction::Replace;
                pendingPaste->applyToAll = true;
                break;
            case FilerConflictPolicy::Skip:
                pendingPaste->action = PasteConflictAction::Skip;
                pendingPaste->applyToAll = true;
                break;
            default:
                break;
        }
        if (folderConflictPolicy == FilerFolderConflictPolicy::Merge) {
            pendingPaste->folderAction = PasteConflictAction::Merge;
            pendingPaste->applyToAllFolders = true;
        }
        if (problemPolicy == FilerProblemPolicy::SkipAndReport)
            pendingPaste->skipFailedForAll = true;   // listed in the summary
        // The work runs on the file-operation worker; the window over it opens
        // only if the paste is still going two seconds from now.
        const std::string verb = cut ? "Moving" : "Copying";
        std::string target = PathToUtf8(PathFromUtf8(pendingPaste->folder).filename());
        if (target.empty()) target = pendingPaste->folder;   // a drive root
        const std::string firstName = PathToUtf8(PathFromUtf8(pendingPaste->sources.front()).filename());
        BeginFileOperation(cut ? Tr("Moving") : Tr("Copying"),
                FileOperationCaption(verb, pendingPaste->sources.size(), firstName, target),
                pendingPaste->sources.size());
        if (fileOp) {
            const size_t n = pendingPaste->sources.size();
            fileOp->routeFrom = n == 1 ? firstName
                                       : TrN("{n} item", "{n} items", static_cast<long long>(n));
            fileOp->routeTo = target;
            fileOp->countsBytes = true;
            fileOp->singleEntry = n == 1;
        }
        ContinuePendingPaste();
    }

    void UltraCanvasFilerWidget::ContinuePendingPaste() {
        if (!pendingPaste) return;
        if (FileOperationBusy()) return;   // the worker still has the queue
        PendingPaste* pp = pendingPaste.get();
        RunFileOperationStretch([this, pp]() { PasteWorkerLoop(pp); },
                                [this]() { AfterPasteStretch(); });
    }

    void UltraCanvasFilerWidget::PasteWorkerLoop(PendingPaste* pp) {
        using ItemKind = PendingPaste::ItemKind;
        std::error_code ec;
        FileOperation* op = fileOp.get();
        auto advance = [pp]() {
            ++pp->next;
            pp->currentRetried = false;
            pp->currentDecided = false;
        };
        CountPasteTotals(*pp, op);
        while (pp->next < pp->sources.size()) {
            if (op && op->cancelled.load()) {
                pp->stop = FileOpStop::Cancelled;
                return;
            }
            const std::string src = pp->sources[pp->next];
            const fs::path from = PathFromUtf8(src);
            const ItemKind kind = pp->itemKinds[pp->next];
            const std::string folder = pp->itemFolders[pp->next].empty()
                    ? pp->folder : pp->itemFolders[pp->next];

            if (kind == ItemKind::MergedFolder) {
                // The merged folder's entries are through. A move leaves the
                // folder itself behind; it goes once nothing is left in it
                // (an entry that was skipped keeps it, and its place).
                // A folder the user chose (not one nested in another merge)
                // has arrived once its entries are through.
                if (folder == pp->folder)
                    NoteArrived(*pp, PathToUtf8(from.filename()), /*isDir=*/true);
                if (pp->cut && fs::is_directory(UltraCanvas::PathFromUtf8(from), ec) && fs::is_empty(UltraCanvas::PathFromUtf8(from), ec)) {
                    fs::remove(UltraCanvas::PathFromUtf8(from), ec);
                    if (!ec) {
                        const std::string vacated = PathToUtf8(from.parent_path());
                        if (!vacated.empty()) pp->vacatedFolders.push_back(vacated);
                    }
                }
                FileOpItemCredit credit{.op = op, .slice = kFileOpItemUnits};
                credit.Finish();
                advance();
                continue;
            }
            if (!fs::exists(UltraCanvas::PathFromUtf8(from), ec)) { advance(); continue; }
            // Cut-pasting into the folder the file already lives in is a no-op,
            // and a folder must never be pasted into itself.
            if (pp->cut && from.parent_path() == PathFromUtf8(folder)) {
                advance();
                continue;
            }
            const bool isDir = fs::is_directory(UltraCanvas::PathFromUtf8(from), ec);
            if (isDir && PathIsSameOrBelow(folder, src)) {
                // The worker cannot report anything itself: the message is
                // handed to the UI thread, which shows it when the stretch ends.
                if (op) {
                    std::lock_guard<std::mutex> lk(op->mutex);
                    op->deferredErrors.push_back(
                            TrF("Cannot paste a folder into itself: {0}", src));
                }
                advance();
                continue;
            }
            // What to do about a name that is already taken: the answer this
            // entry was given, the answer given for all of its kind (files
            // and folders are remembered apart), or a dialog. Copy-pasting
            // alongside the original never asks — the copy simply takes the
            // next free name, exactly like Duplicate.
            PasteConflictAction action = PasteConflictAction::KeepBoth;
            const std::string dest = PathToUtf8(PathFromUtf8(folder) / from.filename());
            if (fs::exists(PathFromUtf8(dest), ec) && dest != src) {
                const bool bothFolders = isDir && fs::is_directory(PathFromUtf8(dest), ec);
                if (pp->currentDecided)                         action = pp->currentAction;
                else if (bothFolders && pp->applyToAllFolders)  action = pp->folderAction;
                else if (!bothFolders && pp->applyToAll)        action = pp->action;
                else {
                    pp->stop = FileOpStop::Conflict;
                    pp->stopSource = src;
                    return;
                }
                if (action == PasteConflictAction::Merge && !bothFolders)
                    action = PasteConflictAction::KeepBoth;   // a file cannot be merged
                if (action == PasteConflictAction::Merge) {
                    // Merge: the folder's entries go INTO the existing folder,
                    // spliced into the queue right after it - each asked about
                    // in turn when its own name is taken there - and the
                    // folder itself comes round again once they are through.
                    // Nothing already in the existing folder is touched.
                    std::vector<std::string> children;
                    for (fs::directory_iterator it(UltraCanvas::PathFromUtf8(from), ec), endIt; !ec && it != endIt;
                         it.increment(ec))
                        children.push_back(PathToUtf8(it->path()));
                    std::sort(children.begin(), children.end());
                    const auto at = static_cast<std::ptrdiff_t>(pp->next + 1);
                    pp->sources.insert(pp->sources.begin() + at, children.begin(), children.end());
                    pp->itemFolders.insert(pp->itemFolders.begin() + at, children.size(), dest);
                    pp->itemKinds.insert(pp->itemKinds.begin() + at, children.size(),
                                         ItemKind::MergedEntry);
                    const auto after = at + static_cast<std::ptrdiff_t>(children.size());
                    pp->sources.insert(pp->sources.begin() + after, src);
                    pp->itemFolders.insert(pp->itemFolders.begin() + after, folder);
                    pp->itemKinds.insert(pp->itemKinds.begin() + after, ItemKind::MergedFolder);
                    if (op) op->totalUnits.fetch_add((children.size() + 1) * kFileOpItemUnits);
                    // This entry's own slice: there is nothing to copy for the
                    // folder itself, its entries carry their own.
                    FileOpItemCredit credit{.op = op, .slice = kFileOpItemUnits};
                    credit.SetFile(PathToUtf8(from.filename()));
                    credit.Finish();
                    advance();
                    continue;
                }
                // A Replace with a condition replaces a file only when the
                // pasted one wins the comparison; otherwise it is left as it
                // is and listed, with why.
                std::string whySkipped = Tr("File exists already");
                // Keep both unless identical: a file the same as the one there
                // is skipped, any other gets the next free name.
                if (action == PasteConflictAction::KeepBothUnlessIdentical) {
                    if (!bothFolders && FilesIdentical(from, PathFromUtf8(dest))) {
                        action = PasteConflictAction::Skip;
                        whySkipped = Tr("An identical file exists already");
                    } else {
                        action = PasteConflictAction::KeepBoth;
                    }
                }
                if (action == PasteConflictAction::Replace && !bothFolders &&
                    !ReplaceConditionMet(pp->replaceCondition, from, PathFromUtf8(dest), whySkipped))
                    action = PasteConflictAction::Skip;
                if (action == PasteConflictAction::Skip)
                    pp->skipped.push_back({src, whySkipped, folder, true});
            }
            if (action == PasteConflictAction::Skip) DropFromPasteTotals(*pp, op, src);
            pp->currentAction = action;
            for (;;) {
                FileOpItemCredit credit{.op = op, .slice = kFileOpItemUnits};
                credit.topLevel = (kind == ItemKind::Entry);   // a merge's entries are no total
                credit.SetFile(PathToUtf8(from.filename()));
                std::string why;
                if (PasteOneEntry(*pp, src, folder, action,
                                  kind == ItemKind::MergedEntry, credit, why)) {
                    credit.Finish();          // this entry's slice, in full
                    if (action != PasteConflictAction::Skip) {
                        ++pp->pasted;
                        if (kind == ItemKind::Entry)
                            NoteArrived(*pp, PathToUtf8(from.filename()), isDir);
                    }
                    break;
                }
                credit.Rollback();            // an attempt that failed counts
                if (op && op->cancelled.load()) {   // for nothing on the ring
                    pp->stop = FileOpStop::Cancelled;
                    return;
                }
                if (pp->skipFailedForAll) {         // skip it, for the summary
                    pp->skipped.push_back({src, why.empty() ? Tr("unknown error") : why,
                                           folder});
                    break;
                }
                if (pp->retryFailedForAll && !pp->currentRetried) {
                    pp->currentRetried = true;      // one silent retry, then ask
                    continue;
                }
                pp->stop = FileOpStop::Problem;
                pp->stopSource = src;
                pp->stopReason = why;
                return;
            }
            advance();
        }
        pp->stop = FileOpStop::Done;
    }

    void UltraCanvasFilerWidget::AfterPasteStretch() {
        if (!pendingPaste) return;
        const FileOpStop stop = pendingPaste->stop;
        const std::string source = pendingPaste->stopSource;
        if (stop == FileOpStop::Conflict) {
            ShowPasteConflictDialog(source);
            return;
        }
        if (stop == FileOpStop::Problem) {
            ShowPasteProblemDialog(source, pendingPaste->stopReason);
            return;
        }
        FinishPendingPaste();   // walked to the end, or cancelled
    }

    void UltraCanvasFilerWidget::FinishPendingPaste() {
        if (!pendingPaste) return;
        EndFileOperation();   // the window goes before the refresh it triggers
        const bool changed = pendingPaste->changed;
        const bool cut = pendingPaste->cut;
        const bool walkedToEnd = pendingPaste->stop == FileOpStop::Done;
        const size_t pasted = pendingPaste->pasted;
        const std::string destination = pendingPaste->folder;
        FilerTransferResult result;
        result.moved = cut;
        result.cancelled = pendingPaste->stop == FileOpStop::Cancelled;
        result.files = pendingPaste->arrivedFiles;
        result.folders = pendingPaste->arrivedFolders;
        result.items = result.files + result.folders;
        result.firstName = pendingPaste->firstArrived;
        result.skipped = pendingPaste->skipped.size();
        result.destination = destination;
        result.message = DescribeTransfer(result, pendingPaste->requested);
        std::vector<std::string> vacated = std::move(pendingPaste->vacatedFolders);
        std::vector<SkippedItem> skipped = std::move(pendingPaste->skipped);
        std::function<void(bool)> onDone = std::move(pendingPaste->onDone);
        pendingPaste.reset();
        if (onDone) onDone(changed);               // the caller owns refresh / history
        else {
            Refresh();
            if (changed) NotifyFolderModified();
        }
        // The destination was just reported (by onDone or by the branch above);
        // the folders a move emptied were not, and only this widget knows them.
        // A folder cut here and pasted somewhere else has to leave the host's
        // folder tree here as well as appear there.
        std::unordered_set<std::string> reported{destination};
        for (const std::string& folder : vacated)
            if (reported.insert(folder).second) NotifyFolderModified(folder);
        if (onTransferFinished && !result.message.empty()) onTransferFinished(result);

        // The summary: what was skipped and why, once the queue ran to its
        // end. A Stop or a Cancel already said what happened, and a paste
        // where nothing was skipped needs no window after its own.
        if (walkedToEnd && !skipped.empty()) {
            // Two sentences, each count in the language's plural form; the
            // first count is the total's, the done count goes in as {0}.
            const long long total = static_cast<long long>(pasted + skipped.size());
            const std::string message = LocalisationDetail::Substitute(
                        cut ? TrN("Moved {0} of {n} item.", "Moved {0} of {n} items.", total)
                            : TrN("Copied {0} of {n} item.", "Copied {0} of {n} items.", total),
                        {std::to_string(pasted)})
                    + " " + TrN("{n} was skipped.", "{n} were skipped.",
                                static_cast<long long>(skipped.size()));
            // Entries skipped because their name was taken: the copy again
            // gets its own answer for them, chosen in a panel under the list -
            // ask about each, keep both, or replace (always, or when newer,
            // bigger or different).
            const bool anyNameTaken = std::any_of(skipped.begin(), skipped.end(),
                    [](const SkippedItem& item) { return item.nameTaken; });
            std::shared_ptr<UltraCanvasCollapsiblePanel> options;
            std::shared_ptr<OptionsPanelState> state;
            if (anyNameTaken) {
                options = BuildChoicePanel("FilerRetryOptions",
                        cut ? Tr("Options for moving again") : Tr("Options for copying again"),
                        {Tr("Ask about each file that exists already"),
                         Tr("Keep both - the copy gets a number, e.g. \"photo (2).jpg\""),
                         Tr("Skip identical files (same size and date), keep both for the rest"),
                         Tr("Replace always"),
                         Tr("Replace only when the pasted file is newer"),
                         Tr("Replace only when the pasted file is older"),
                         Tr("Replace only when the pasted file is bigger"),
                         Tr("Replace only when the files differ (other size or date)")},
                        {Tr("ask"), Tr("keep both"), Tr("skip identical, keep both"),
                         Tr("replace always"), Tr("replace when newer"), Tr("replace when older"),
                         Tr("replace when bigger"), Tr("replace when different")},
                        0, true, style.smallFontSize, OptionsRowWidth(kOperationSummaryWidth), state);
            }
            OptionsPanelState* chosen = state.get();   // alive with the dialog (optionsState)
            ShowOperationSummary(cut ? Tr("Move finished") : Tr("Copy finished"), message, skipped,
                    {{Tr("Into:"), destination}},
                    cut ? Tr("Move skipped items again") : Tr("Copy skipped items again"),
                    [this, skipped, cut, chosen]() {
                        FilerRetryConflictAnswer answer;
                        if (chosen) {
                            static const FilerRetryConflicts kHow[8] = {
                                FilerRetryConflicts::Ask, FilerRetryConflicts::KeepBoth,
                                FilerRetryConflicts::KeepBothUnlessIdentical,
                                FilerRetryConflicts::Replace, FilerRetryConflicts::Replace,
                                FilerRetryConflicts::Replace, FilerRetryConflicts::Replace,
                                FilerRetryConflicts::Replace };
                            static const PasteReplaceCondition kCondition[8] = {
                                PasteReplaceCondition::Unconditionally, PasteReplaceCondition::Unconditionally,
                                PasteReplaceCondition::Unconditionally,
                                PasteReplaceCondition::Unconditionally, PasteReplaceCondition::IfNewer,
                                PasteReplaceCondition::IfOlder, PasteReplaceCondition::IfLarger,
                                PasteReplaceCondition::IfDifferent };
                            const int i = std::clamp(chosen->choice, 0, 7);
                            answer.how = kHow[i];
                            answer.condition = kCondition[i];
                        }
                        RetrySkippedPaste(skipped, cut, answer);
                    },
                    options, state);
        }
    }

    void UltraCanvasFilerWidget::NoteArrived(PendingPaste& pp, const std::string& name,
                                             bool isDir) {
        if (isDir) ++pp.arrivedFolders;
        else ++pp.arrivedFiles;
        if (pp.firstArrived.empty()) pp.firstArrived = name;
    }

    std::string UltraCanvasFilerWidget::DescribeTransfer(const FilerTransferResult& r,
                                                         size_t requested) {
        if (r.items == 0 && !r.cancelled && r.skipped == 0) return {};   // nothing asked to move
        std::string where = PathToUtf8(PathFromUtf8(r.destination).filename());
        if (where.empty()) where = r.destination;                      // a drive root
        where = RepairLegacyEncodedName(where);
        // A whole sentence per verb and kind, the counts in the language's
        // plural forms, the names as {0}.. so a translation can place them
        // and quote them its own way: a verb or a noun passed in would stay
        // English.
        const bool moved = r.moved;
        if (r.cancelled)
            return LocalisationDetail::Substitute(
                    moved ? TrN("Move cancelled - {0} of {n} item moved to \"{1}\"",
                                "Move cancelled - {0} of {n} items moved to \"{1}\"",
                                static_cast<long long>(requested))
                          : TrN("Copy cancelled - {0} of {n} item copied to \"{1}\"",
                                "Copy cancelled - {0} of {n} items copied to \"{1}\"",
                                static_cast<long long>(requested)),
                    {std::to_string(r.items), where});
        if (r.skipped)
            return LocalisationDetail::Substitute(
                    moved ? TrN("{0} of {n} item moved to \"{1}\" ({2} skipped)",
                                "{0} of {n} items moved to \"{1}\" ({2} skipped)",
                                static_cast<long long>(r.items + r.skipped))
                          : TrN("{0} of {n} item copied to \"{1}\" ({2} skipped)",
                                "{0} of {n} items copied to \"{1}\" ({2} skipped)",
                                static_cast<long long>(r.items + r.skipped)),
                    {std::to_string(r.items), where, std::to_string(r.skipped)});
        if (r.items == 1)
            return moved ? TrF("\"{0}\" moved to \"{1}\"", RepairLegacyEncodedName(r.firstName), where)
                         : TrF("\"{0}\" copied to \"{1}\"", RepairLegacyEncodedName(r.firstName), where);
        const long long n = static_cast<long long>(r.items);
        std::string pattern;
        if (r.folders == 0)
            pattern = moved ? TrN("{n} file moved to \"{0}\"", "{n} files moved to \"{0}\"", n)
                            : TrN("{n} file copied to \"{0}\"", "{n} files copied to \"{0}\"", n);
        else if (r.files == 0)
            pattern = moved ? TrN("{n} folder moved to \"{0}\"", "{n} folders moved to \"{0}\"", n)
                            : TrN("{n} folder copied to \"{0}\"", "{n} folders copied to \"{0}\"", n);
        else
            pattern = moved ? TrN("{n} item moved to \"{0}\"", "{n} items moved to \"{0}\"", n)
                            : TrN("{n} item copied to \"{0}\"", "{n} items copied to \"{0}\"", n);
        return LocalisationDetail::Substitute(pattern, {where});
    }

    void UltraCanvasFilerWidget::RetrySkippedPaste(const std::vector<SkippedItem>& items,
                                                   bool cut, FilerRetryConflictAnswer conflicts) {
        if (items.empty() || pasteRetry) return;
        retryConflicts = conflicts;
        auto retry = std::make_unique<PasteRetry>();
        retry->cut = cut;
        for (const SkippedItem& item : items) {
            auto group = std::find_if(retry->groups.begin(), retry->groups.end(),
                    [&item](const auto& g) { return g.first == item.folder; });
            if (group == retry->groups.end()) {
                retry->groups.emplace_back(item.folder, std::vector<std::string>{item.path});
            } else {
                group->second.push_back(item.path);
            }
        }
        pasteRetry = std::move(retry);
        ContinuePasteRetry();
    }

    void UltraCanvasFilerWidget::ContinuePasteRetry() {
        if (!pasteRetry) return;
        if (pasteRetry->index >= pasteRetry->groups.size()) {
            pasteRetry.reset();
            retryConflicts = FilerRetryConflictAnswer();
            return;
        }
        auto& group = pasteRetry->groups[pasteRetry->index++];
        const std::string folder = group.first;
        nextPasteConflicts = retryConflicts;
        StartPaste(folder, group.second, pasteRetry->cut,
                   [this, folder](bool changed) {
                       Refresh();
                       if (changed) NotifyFolderModified(folder);
                       ContinuePasteRetry();
                   });
    }

    void UltraCanvasFilerWidget::ShowOperationSummary(
            const std::string& title, const std::string& message,
            const std::vector<SkippedItem>& skipped, const std::vector<OperationPlace>& places,
            const std::string& retryLabel, std::function<void()> onRetry,
            std::shared_ptr<UltraCanvasCollapsiblePanel> options,
            std::shared_ptr<void> optionsState) {
        OperationDialogSpec spec;
        spec.title = title;
        spec.type = DialogType::Information;
        spec.options = std::move(options);
        spec.optionsState = std::move(optionsState);
        spec.question = message;
        for (const OperationPlace& at : places)
            spec.facts += std::string(spec.facts.empty() ? "" : "\n\n")
                        + "**" + at.caption + "** " + FactPath(at.path);
        for (const SkippedItem& item : skipped) {
            if (spec.listed.size() >= kOperationListRows) break;
            FilerEntry e;
            if (!StatEntryForPath(item.path, e)) {   // gone, or never there
                e.path = item.path;
                e.name = PathToUtf8(PathFromUtf8(item.path).filename());
                e.extension = LowerExtension(e.name);
                ApplyEntryTypeInfo(e);
            }
            spec.listed.push_back(std::move(e));
            spec.rowNotes.push_back(item.reason);
        }
        spec.listDetails = false;   // the reason takes the room
        spec.listVisibleRows = 8;
        if (skipped.size() > spec.listed.size())
            spec.listCaption = TrF("The first {0} of {1} skipped items:", spec.listed.size(),
                                   skipped.size());
        if (!retryLabel.empty() && onRetry)
            spec.buttons.push_back({retryLabel, DialogButtonRole::Normal});
        spec.buttons.push_back({Tr("Close"), DialogButtonRole::Default});
        spec.width = kOperationSummaryWidth;
        // In the delete question's look: the glyph of news beside the
        // message - a summary is about several entries, not one to picture
        // - and the places as breadcrumbs under it.
        BuildOperationHead(spec, nullptr, places);
        const bool hasRetry = !retryLabel.empty() && onRetry;
        if (!ShowOperationDialog(spec,
                [hasRetry, onRetry](size_t button, bool) {
                    if (hasRetry && button == 0 && onRetry) onRetry();
                },
                nullptr)) {
            // No dialogs: the count goes where the other errors go.
            ReportError(message);
        }
    }

    bool UltraCanvasFilerWidget::PasteOneEntry(PendingPaste& pp,
                                               const std::string& src,
                                               const std::string& folder,
                                               PasteConflictAction action,
                                               bool mergedEntry,
                                               FileOpItemCredit& credit,
                                               std::string& whyFailed) {
        whyFailed.clear();
        if (action == PasteConflictAction::Skip) return true;
        std::error_code ec;
        const fs::path from = PathFromUtf8(src);
        std::string dest = PathToUtf8(PathFromUtf8(folder) / from.filename());
        if (fs::exists(PathFromUtf8(dest), ec)) {
            if (action == PasteConflictAction::Replace && dest != src) {
                fs::remove_all(PathFromUtf8(dest), ec);
                if (ec) {
                    whyFailed = ec.message();
                    return false;
                }
            } else {   // keep both (also a copy pasted alongside its original)
                dest = UniquePathIn(folder, PathToUtf8(from.filename()));
            }
        }
        ec.clear();
        if (pp.cut) {
            fs::rename(UltraCanvas::PathFromUtf8(from), PathFromUtf8(dest), ec);
            if (ec) {
                // Either the two paths are on different volumes - where a
                // rename cannot work and copy + delete is the move - or the
                // rename was refused outright (the usual reason: something
                // still holds the file open). Keep the rename's own error:
                // when the fallback fails too, that is the one that names the
                // real cause.
                const std::error_code renameError = ec;
                std::error_code fallback;
                // A move that turned into a copy is the slow kind: count what
                // it is about to move, so the ring advances inside this entry
                // instead of standing still for a gigabyte.
                credit.total = CountTreeBytes(src, credit);
                if (!CopyTreeWithProgress(src, dest, credit, fallback) || fallback) {
                    // Nothing of a move that did not happen stays behind.
                    std::error_code cleanup;
                    fs::remove_all(PathFromUtf8(dest), cleanup);
                    whyFailed = credit.Cancelled() ? Tr("cancelled")
                                                   : renameError.message();
                    return false;
                }
                // The copy is there; the original goes. Its entries are not
                // counted onto the ring - the copy above is the long half -
                // but their names keep coming so the window stays alive. And
                // it runs to the end even if Cancel was pressed: stopping
                // here would leave the entry half in both places.
                FileOpItemCredit removal{.op = credit.op, .heedCancel = false};
                if (!RemoveTreeWithProgress(src, removal, fallback) || fallback) {
                    // The copy landed but the original would not go: undo the
                    // copy, so a move that failed does not leave the entry in
                    // both places.
                    std::error_code cleanup;
                    fs::remove_all(PathFromUtf8(dest), cleanup);
                    whyFailed = renameError.message();
                    return false;
                }
                ec.clear();
            }
        } else {
            const auto counted = credit.topLevel ? pp.counted.find(src) : pp.counted.end();
            credit.total = counted != pp.counted.end()
                    ? counted->second.entries + counted->second.bytes   // counted up front
                    : CountTreeBytes(src, credit);
            if (!CopyTreeWithProgress(src, dest, credit, ec)) {
                // Half a copy is not a paste: it goes, whether the copy was
                // cancelled or failed. Left there, it would also make the
                // "Try again" of the problem dialog paste alongside it.
                std::error_code cleanup;
                fs::remove_all(PathFromUtf8(dest), cleanup);
                whyFailed = ec ? ec.message() : Tr("cancelled");
                return false;
            }
        }
        if (ec) {
            whyFailed = ec.message();
            return false;
        }
        // A move leaves the folder the entry came from one entry shorter:
        // remember it, so FinishPendingPaste can report it as changed too.
        // An entry of a merged folder came from the folder being merged, which
        // is reported (or removed) when the merge is through.
        if (pp.cut && !mergedEntry) {
            const std::string vacated = PathToUtf8(from.parent_path());
            if (!vacated.empty()) pp.vacatedFolders.push_back(vacated);
        }
        // The copy shows the thumbnails the original already had, rather
        // than having them decoded over again.
        ThumbnailDiskCache::CarryOver(src, dest, pp.cut);
        pp.changed = true;
        return true;
    }

    void UltraCanvasFilerWidget::ShowPasteProblemDialog(const std::string& src,
                                                        const std::string& reason) {
        if (!pendingPaste) return;
        std::error_code ec;
        const fs::path from = PathFromUtf8(src);
        const std::string name = RepairLegacyEncodedName(PathToUtf8(from.filename()));
        // Whole sentences per kind and verb: a word passed in would stay
        // English, and most languages inflect around it.
        const bool isFolder = fs::is_directory(UltraCanvas::PathFromUtf8(from), ec);
        const bool moving = pendingPaste->cut;
        const size_t at = pendingPaste->next;
        const std::string folder =
                at < pendingPaste->itemFolders.size() && !pendingPaste->itemFolders[at].empty()
                ? pendingPaste->itemFolders[at] : pendingPaste->folder;
        const std::string why = reason.empty() ? Tr("unknown error") : reason;

        OperationDialogSpec spec;
        spec.title = moving ? (isFolder ? Tr("Move: a folder could not be moved")
                                        : Tr("Move: a file could not be moved"))
                            : (isFolder ? Tr("Copy: a folder could not be copied")
                                        : Tr("Copy: a file could not be copied"));
        spec.type = DialogType::Warning;
        spec.question = moving ? TrF("\"{0}\" could not be moved.", name)
                               : TrF("\"{0}\" could not be copied.", name);
        // The whole failure, spelled out: the operating system's own words for
        // why, the folder it was in and the one it was headed for.
        spec.facts = "**" + Tr("Reason:") + "** " + why
                   + "\n\n**" + Tr("From:") + "** " + FactPath(PathToUtf8(from.parent_path()))
                   + "\n\n**" + Tr("Into:") + "** " + FactPath(folder);
        if (moving)
            spec.note = isFolder
                    ? Tr("A folder that another program still holds open - or that is shown "
                         "in a preview - cannot be moved until that program lets go of it. "
                         "Close it there, then try again.")
                    : Tr("A file that another program still holds open - or that is shown "
                         "in a preview - cannot be moved until that program lets go of it. "
                         "Close it there, then try again.");
        else
            spec.note = isFolder
                    ? Tr("A folder that another program still holds open - or that is shown "
                         "in a preview - cannot be copied until that program lets go of it. "
                         "Close it there, then try again.")
                    : Tr("A file that another program still holds open - or that is shown "
                         "in a preview - cannot be copied until that program lets go of it. "
                         "Close it there, then try again.");
        spec.noteTone = OperationNoteTone::Info;
        spec.applyToAllLabel = Tr("Apply to all later failures");
        spec.buttons = {{Tr("Try again"), DialogButtonRole::Default},
                        {Tr("Skip"), DialogButtonRole::Normal},
                        {Tr("Stop"), DialogButtonRole::Cancel}};
        spec.width = 620;
        // In the delete question's look: the entry's icon beside the
        // question, where it came from and where it was going as
        // breadcrumbs, the system's reason in the strip, and what to do
        // about it in a tinted box.
        const FilerEntry pictured = EntryForQuestion(src, isFolder);
        BuildOperationHead(spec, &pictured, {{Tr("From:"), PathToUtf8(from.parent_path())},
                                             {Tr("Into:"), folder}});
        BuildOperationFigures(spec, {{Tr("Reason"), why, true}});

        auto self = this;
        const bool shown = ShowOperationDialog(spec,
                [self, src, why, folder](size_t button, bool all) {
                    if (!self->pendingPaste) return;
                    PendingPaste& pp = *self->pendingPaste;
                    if (button == 0) {
                        // Try again now; a stored "for all" grants every later
                        // failing entry one silent retry before asking again.
                        if (all) pp.retryFailedForAll = true;
                        pp.currentRetried = true;
                        // Keep the answer the conflict dialog gave this entry
                        // (pp.currentAction) when the worker picks it up again.
                        pp.currentDecided = true;
                    } else if (button == 1) {
                        if (all) pp.skipFailedForAll = true;
                        pp.skipped.push_back({src, why, folder});
                        ++pp.next;
                        pp.currentRetried = false;
                        pp.currentDecided = false;
                    } else {
                        // Stop keeps what was already pasted and drops the rest.
                        self->FinishPendingPaste();
                        return;
                    }
                    self->ContinuePendingPaste();
                },
                [self]() { self->FinishPendingPaste(); });
        if (!shown) {   // dialogs disabled — the old fixed behavior
            ReportError(moving ? TrF("Moving {0} failed: {1}", src, reason)
                               : TrF("Copying {0} failed: {1}", src, reason));
            pendingPaste->skipped.push_back({src, why, folder});
            ++pendingPaste->next;
            pendingPaste->currentRetried = false;
            pendingPaste->currentDecided = false;
            ContinuePendingPaste();
        }
    }

    namespace {
        // How many entries a folder holds, straight under it.
        size_t CountDirectEntries(const std::string& folder) {
            std::error_code ec;
            size_t n = 0;
            for (fs::directory_iterator it(PathFromUtf8(folder), ec), end; !ec && it != end;
                 it.increment(ec))
                ++n;
            return n;
        }
        // Why an entry stayed because a program holds it, for the summary
        // row: "in use", or "in use by A, B" naming the programs.
        std::string InUseReason(const std::vector<std::string>& holders) {
            if (holders.empty()) return Tr("in use");
            std::string list;
            for (size_t i = 0; i < holders.size(); ++i) list += (i ? ", " : "") + holders[i];
            return TrF("in use by {0}", list);
        }
        // "3 items", in the language's plural form.
        std::string Items(size_t n) {
            return TrN("{n} item", "{n} items", static_cast<long long>(n));
        }
        // What tells two entries of the same name apart, for the row beside
        // each: which is newer, or that nothing does ("same": a file of the
        // same size and date).
        void NewerOlderNotes(const FilerEntry& a, const FilerEntry& b,
                             std::string& aNote, std::string& bNote) {
            const bool identical = !a.isDirectory && !b.isDirectory &&
                                   a.size == b.size && a.modifiedTime == b.modifiedTime;
            // A context ("age|newer"): the words stand alone beside a row and
            // a language may need a different form than elsewhere.
            if (identical)                              aNote = bNote = TrC("age", "same");
            else if (a.modifiedTime == b.modifiedTime)  aNote = bNote = TrC("age", "same date");
            else if (b.modifiedTime > a.modifiedTime) { aNote = TrC("age", "older"); bNote = TrC("age", "newer"); }
            else                                      { aNote = TrC("age", "newer"); bNote = TrC("age", "older"); }
        }
    }

    void UltraCanvasFilerWidget::ShowPasteConflictDialog(const std::string& src) {
        if (!pendingPaste) return;
        using ItemKind = PendingPaste::ItemKind;
        PendingPaste& pp = *pendingPaste;
        std::error_code ec;
        const size_t at = pp.next;
        const std::string folder =
                at < pp.itemFolders.size() && !pp.itemFolders[at].empty()
                ? pp.itemFolders[at] : pp.folder;
        const fs::path from = PathFromUtf8(src);
        const std::string name = RepairLegacyEncodedName(PathToUtf8(from.filename()));
        const std::string dest = PathToUtf8(PathFromUtf8(folder) / from.filename());
        const bool isDir = fs::is_directory(UltraCanvas::PathFromUtf8(from), ec) &&
                           fs::is_directory(PathFromUtf8(dest), ec);
        std::string folderName = PathToUtf8(PathFromUtf8(folder).filename());
        if (folderName.empty()) folderName = folder;

        // The two of them side by side, with what tells them apart.
        FilerEntry existing, pasted;
        if (!StatEntryForPath(dest, existing)) {
            existing.path = dest; existing.name = name; existing.isDirectory = isDir;
        }
        if (!StatEntryForPath(src, pasted)) {
            pasted.path = src; pasted.name = name; pasted.isDirectory = isDir;
        }
        const size_t existingCount = isDir ? CountDirectEntries(dest) : 0;
        const size_t pastedCount = isDir ? CountDirectEntries(src) : 0;
        const bool identical = !isDir && existing.size == pasted.size &&
                               existing.modifiedTime == pasted.modifiedTime;
        std::string existingNote, pastedNote;
        NewerOlderNotes(existing, pasted, existingNote, pastedNote);
        if (isDir) {
            existingNote = Items(existingCount) + ", " + existingNote;
            pastedNote = Items(pastedCount) + ", " + pastedNote;
        }

        // How many more of this kind are waiting, for the scope checkbox:
        // the entries after this one whose name is taken where they go.
        // (What a folder still to be merged holds is not known yet.)
        size_t remaining = 0;
        for (size_t i = at + 1; i < pp.sources.size(); ++i) {
            if (pp.itemKinds[i] == ItemKind::MergedFolder) continue;
            const fs::path f = PathFromUtf8(pp.sources[i]);
            const std::string fol = pp.itemFolders[i].empty() ? pp.folder : pp.itemFolders[i];
            const std::string d = PathToUtf8(PathFromUtf8(fol) / f.filename());
            if (d == pp.sources[i] || !fs::exists(PathFromUtf8(d), ec)) continue;
            const bool folders = fs::is_directory(f, ec) && fs::is_directory(PathFromUtf8(d), ec);
            if (folders == isDir) ++remaining;
        }

        const std::string keepBothName = PathToUtf8(PathFromUtf8(
                UniquePathIn(folder, PathToUtf8(from.filename()))).filename());

        OperationDialogSpec spec;
        spec.title = pp.cut ? Tr("Move: the name is already taken")
                            : Tr("Copy: the name is already taken");
        spec.type = DialogType::Question;
        spec.question = isDir
                ? TrF("A folder \"{0}\" already exists in \"{1}\".", name, folderName)
                : TrF("\"{0}\" already exists in \"{1}\".", name, folderName);
        spec.listed = {existing, pasted};
        spec.rowLabels = {Tr("Existing"), Tr("Pasted")};
        spec.rowNotes = {existingNote, pastedNote};
        spec.listVisibleRows = 2;
        if (isDir) {
            // {0} and {1} are counts already in the language's plural form
            // ("3 items").
            spec.note = pp.cut
                    ? TrF("Merge moves the {0} into the existing folder and asks about any "
                          "name that is taken inside it. Replace deletes the existing folder "
                          "and its {1} first.", Items(pastedCount), Items(existingCount))
                    : TrF("Merge copies the {0} into the existing folder and asks about any "
                          "name that is taken inside it. Replace deletes the existing folder "
                          "and its {1} first.", Items(pastedCount), Items(existingCount));
        } else if (identical) {
            spec.note = TrF("The two files have the same size and date. Keep both renames "
                            "the pasted file to \"{0}\".", keepBothName);
        } else {
            spec.note = TrF("Keep both renames the pasted file to \"{0}\".", keepBothName);
        }
        if (remaining > 0) {
            const long long n = static_cast<long long>(remaining);
            spec.applyToAllLabel = isDir
                    ? TrN("Apply to the {n} remaining folder conflict",
                          "Apply to all {n} remaining folder conflicts", n)
                    : TrN("Apply to the {n} remaining conflict",
                          "Apply to all {n} remaining conflicts", n);
            spec.applyToAllChecked = isDir ? pp.applyToAllFolders : pp.applyToAll;
        }
        if (isDir) {
            spec.buttons = {{Tr("Merge"), DialogButtonRole::Default},
                            {Tr("Replace"), DialogButtonRole::Destructive},
                            {Tr("Skip"), DialogButtonRole::Normal},
                            {Tr("Stop"), DialogButtonRole::Cancel}};
        } else {
            spec.buttons = {{Tr("Keep both"), identical ? DialogButtonRole::Normal
                                                        : DialogButtonRole::Default},
                            {Tr("Replace"), DialogButtonRole::Normal},
                            {Tr("Skip"), identical ? DialogButtonRole::Default
                                                   : DialogButtonRole::Normal},
                            {Tr("Stop"), DialogButtonRole::Cancel}};
        }
        spec.width = 700;
        spec.noteTone = OperationNoteTone::Info;
        // In the delete question's look: the pasted entry's icon beside the
        // question, where it comes from and where it goes as breadcrumbs,
        // and the two entries side by side in the list under them.
        BuildOperationHead(spec, &pasted, {{Tr("From:"), PathToUtf8(from.parent_path())},
                                           {Tr("Into:"), folder}});

        // Files: the foldable options - what Replace asks of the pasted file
        // before it replaces the existing one, and whether Keep both skips a
        // file identical to the one there. They open as the last question
        // left them.
        OptionsPanelState* replaceOptions = nullptr;
        if (!isDir) {
            std::shared_ptr<OptionsPanelState> state;
            spec.options = BuildChoicePanel("FilerReplaceOptions", Tr("Options"),
                    {Tr("Replace always"),
                     Tr("Replace only when the pasted file is newer"),
                     Tr("Replace only when the pasted file is older"),
                     Tr("Replace only when the pasted file is bigger"),
                     Tr("Replace only when the files differ (other size or date)")},
                    {Tr("replace always"), Tr("replace when newer"), Tr("replace when older"),
                     Tr("replace when bigger"), Tr("replace when different")},
                    static_cast<int>(lastReplaceCondition), replaceOptionsOpen,
                    style.smallFontSize, OptionsRowWidth(spec.width), state);
            AddPanelFlag(*spec.options, *state, "FilerKeepBothIdentical",
                         Tr("Keep both: skip files that are identical (same size and date)"),
                         ", " + Tr("keep both skips identical"), lastKeepBothSkipsIdentical,
                         style.smallFontSize, OptionsRowWidth(spec.width));
            spec.options->onExpandedChanged = [this](bool open) { replaceOptionsOpen = open; };
            replaceOptions = state.get();   // alive as long as the dialog (optionsState)
            spec.optionsState = state;
        }

        auto self = this;
        const bool shown = ShowOperationDialog(spec,
                [self, isDir, replaceOptions](size_t button, bool all) {
                    if (!self->pendingPaste) return;
                    PendingPaste& q = *self->pendingPaste;
                    // Replace on a file: on the condition the options hold,
                    // for this file and - with the scope - for the rest.
                    if (!isDir && button == 1 && replaceOptions) {
                        const auto condition = static_cast<PasteReplaceCondition>(
                                std::clamp(replaceOptions->choice, 0, 4));
                        q.replaceCondition = condition;
                        self->lastReplaceCondition = condition;
                    }
                    if (button >= 3) {   // Stop keeps what was pasted, drops the rest
                        self->FinishPendingPaste();
                        return;
                    }
                    static const PasteConflictAction kFile[3] = {
                        PasteConflictAction::KeepBoth, PasteConflictAction::Replace,
                        PasteConflictAction::Skip };
                    static const PasteConflictAction kFolder[3] = {
                        PasteConflictAction::Merge, PasteConflictAction::Replace,
                        PasteConflictAction::Skip };
                    PasteConflictAction action = isDir ? kFolder[button] : kFile[button];
                    // Keep both on a file: skipping an identical one when the
                    // options say so (remembered for the next question).
                    if (!isDir && replaceOptions) {
                        self->lastKeepBothSkipsIdentical = replaceOptions->flag;
                        if (button == 0 && replaceOptions->flag)
                            action = PasteConflictAction::KeepBothUnlessIdentical;
                    }
                    if (isDir) { q.folderAction = action; q.applyToAllFolders = all; }
                    else       { q.action = action;       q.applyToAll = all; }
                    // This one applies to the entry the worker stopped on; the
                    // scope decides whether it also applies to the rest.
                    q.currentAction = action;
                    q.currentDecided = true;
                    self->ContinuePendingPaste();
                },
                [self]() { self->FinishPendingPaste(); });
        if (!shown) {   // dialogs disabled — keep both / merge, the old fixed behavior
            pp.action = PasteConflictAction::KeepBoth;
            pp.applyToAll = true;
            pp.folderAction = PasteConflictAction::Merge;
            pp.applyToAllFolders = true;
            ContinuePendingPaste();
        }
    }

    namespace {
        // File extension for a clipboard image MIME type ("image/png" → "png").
        std::string ImageMimeExtension(const std::string& mimeType) {
            std::string sub = mimeType.substr(mimeType.find('/') + 1);
            size_t params = sub.find(';');   // "image/png;foo=bar"
            if (params != std::string::npos) sub = sub.substr(0, params);
            if (sub == "jpeg") return "jpg";
            if (sub == "svg+xml") return "svg";
            if (sub == "x-bmp" || sub == "x-ms-bmp") return "bmp";
            if (sub.empty()) return "png";
            return sub;
        }

        bool WriteFileBytes(const std::string& path, const void* data, size_t size) {
            std::ofstream out(UltraCanvas::PathFromUtf8(path), std::ios::binary);
            if (!out) return false;
            out.write(static_cast<const char*>(data),
                      static_cast<std::streamsize>(size));
            out.close();   // flush now — the folder is rescanned right after
            return out.good();
        }
    }

    bool UltraCanvasFilerWidget::PasteClipboardDataAsFile() {
        UltraCanvasClipboard* cb = GetClipboard();
        if (!cb) return false;

        std::error_code ec;
        if (!fs::is_directory(UltraCanvas::PathFromUtf8(currentPath), ec)) {
            ReportError(TrF("Cannot paste here: {0} is not a writable folder", currentPath));
            return false;
        }

        // An image wins over text: copying a bitmap in a browser typically
        // offers its URL / alt text as a text target too, and the image is
        // what the user copied.
        std::vector<uint8_t> imageData;
        std::string mimeType;
        if (cb->GetImage(imageData, mimeType) && !imageData.empty()) {
            std::string dest =
                    UniqueChildPath(TrC("file name", "Pasted image") + "."
                                    + ImageMimeExtension(mimeType));
            if (!WriteFileBytes(dest, imageData.data(), imageData.size())) {
                ReportError(TrF("The clipboard image could not be pasted as {0}", dest));
                return false;
            }
            Refresh();
            NotifyFolderModified();
            return true;
        }

        std::string text;
        if (cb->GetText(text) && !text.empty()) {
            std::string dest = UniqueChildPath(TrC("file name", "Pasted text") + ".txt");
            if (!WriteFileBytes(dest, text.data(), text.size())) {
                ReportError(TrF("The clipboard text could not be pasted as {0}", dest));
                return false;
            }
            Refresh();
            NotifyFolderModified();
            return true;
        }
        return false;
    }

    void UltraCanvasFilerWidget::DeleteSelection(FilerDeleteMode preferred) {
        // No guard here: a remote delete is supported when the host wired
        // remoteDelete, and PerformDeletion - which every route to a delete
        // passes through, the confirmation dialog and a host's own
        // confirmDelete veto alike - is where the two part company.
        DeleteEntries(GetSelectedEntries(), preferred);
    }

    void UltraCanvasFilerWidget::DeletePaths(
            std::vector<std::string> paths,
            std::function<void(bool changed)> onDone,
            FilerDeleteMode mode) {
        std::vector<FilerEntry> victims = EntriesForPaths(paths);
        if (victims.empty()) {
            if (onDone) onDone(false);
            return;
        }
        PerformDeletion(victims, std::move(onDone), mode);
    }

    void UltraCanvasFilerWidget::ConfirmDeletePaths(
            std::vector<std::string> paths,
            std::function<void(bool changed)> onDone,
            FilerDeleteMode preferred) {
        std::vector<FilerEntry> victims = EntriesForPaths(paths);
        if (victims.empty()) {
            if (onDone) onDone(false);
            return;
        }
        if (TrashDeleteNeedsNoQuestion(victims, preferred)) {
            PerformDeletion(victims, std::move(onDone), FilerDeleteMode::MoveToTrash);
            return;
        }
        ShowDeleteConfirmation(victims, preferred, std::move(onDone));
    }

    bool UltraCanvasFilerWidget::TrashDeleteNeedsNoQuestion(
            const std::vector<FilerEntry>& victims, FilerDeleteMode preferred) const {
        // The host switched the question off for the trash (the delete can
        // be undone from there), and the trash can take these entries. A
        // permanent delete always asks.
        return !confirmTrashDelete && preferred == FilerDeleteMode::MoveToTrash &&
               CanMoveToTrash(victims);
    }

    std::vector<FilerEntry> UltraCanvasFilerWidget::EntriesForPaths(
            const std::vector<std::string>& paths) const {
        std::vector<FilerEntry> victims;
        victims.reserve(paths.size());
        std::error_code ec;
        for (const std::string& path : paths) {
            if (path.empty()) continue;
            const fs::file_status st = fs::status(UltraCanvas::PathFromUtf8(path), ec);
            if (ec) continue;                  // gone already: nothing to do
            FilerEntry entry;
            entry.path = path;
            entry.name = PathToUtf8(PathFromUtf8(path).filename());
            if (entry.name.empty()) entry.name = path;   // a drive root
            entry.isDirectory = fs::is_directory(st);
            // The move / copy / delete questions show what a file weighs;
            // a folder is not walked for it.
            if (fs::is_regular_file(st)) {
                const uintmax_t bytes = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
                if (!ec) entry.size = entry.effectiveSize = static_cast<uint64_t>(bytes);
                ec.clear();
            }
            // The queue asks before touching a write-protected entry, so this
            // has to be right; the listing reads the same bit for its "R".
            entry.isReadOnly = (st.permissions() & fs::perms::owner_write)
                    == fs::perms::none;
            victims.push_back(std::move(entry));
        }
        return victims;
    }

    void UltraCanvasFilerWidget::DeleteEntries(
            const std::vector<FilerEntry>& victims, FilerDeleteMode preferred) {
        if (victims.empty()) return;
        // An app-provided veto takes precedence over the built-in dialog so
        // existing hosts keep full control of the confirmation flow. It has
        // no trash / permanent choice to offer, so the delete goes the way
        // it was asked for - as far as the trash can take the entries.
        if (confirmDelete) {
            if (!confirmDelete(victims)) return;
            const FilerDeleteMode mode =
                    preferred == FilerDeleteMode::MoveToTrash && CanMoveToTrash(victims)
                    ? FilerDeleteMode::MoveToTrash : FilerDeleteMode::Permanently;
            PerformDeletion(victims, nullptr, mode);
            return;
        }
        if (TrashDeleteNeedsNoQuestion(victims, preferred)) {
            PerformDeletion(victims, nullptr, FilerDeleteMode::MoveToTrash);
            return;
        }
        ShowDeleteConfirmation(victims, preferred);
    }

    bool UltraCanvasFilerWidget::CanMoveToTrash(
            const std::vector<FilerEntry>& victims) const {
        if (!TrashAvailable() || ShowingRemoteFolder()) return false;
        // Entries inside an archive exist only as VirtualFS paths: there is no
        // file for the trash to take, only an archive to rewrite.
        std::error_code ec;
        for (const FilerEntry& e : victims) {
            if (!fs::exists(fs::symlink_status(UltraCanvas::PathFromUtf8(e.path), ec))) return false;
        }
        return true;
    }

    std::string UltraCanvasFilerWidget::NeighbourPathAfterRemoval(
            const std::vector<FilerEntry>& victims) const {
        auto isVictim = [&victims](const std::string& path) {
            for (const FilerEntry& v : victims) if (v.path == path) return true;
            return false;
        };
        // First / last position the removal touches, so a scattered
        // multi-selection walks outwards from the block it spans.
        size_t first = entries.size(), last = 0;
        for (size_t i = 0; i < entries.size(); ++i) {
            if (!isVictim(entries[i].path)) continue;
            if (first == entries.size()) first = i;
            last = i;
        }
        if (first == entries.size()) return {};   // nothing of it is listed
        for (size_t i = last + 1; i < entries.size(); ++i)
            if (!isVictim(entries[i].path)) return entries[i].path;
        for (size_t i = first; i-- > 0; )
            if (!isVictim(entries[i].path)) return entries[i].path;
        return {};                                // the folder empties out
    }

    void UltraCanvasFilerWidget::PerformDeletion(
            const std::vector<FilerEntry>& victims,
            std::function<void(bool changed)> onDone,
            FilerDeleteMode mode) {
        // A remote drive's entries are the host's to remove: the queue below
        // works in std::filesystem terms and would simply find nothing there.
        // The host accepts the request at once and refreshes the display when
        // the server has answered.
        if (ShowingRemoteFolder()) {
            std::string error;
            if (!remoteDelete) {
                ReportError(Tr("Cannot delete on this drive."));
            } else if (!remoteDelete(victims, error)) {
                ReportError(error.empty() ? Tr("Cannot delete on this drive.") : error);
            }
            // No local change either way, so the caller hears "nothing moved";
            // what did happen arrives with the refresh.
            if (onDone) onDone(false);
            return;
        }
        // One delete (and its dialogs) at a time, and one file operation at a
        // time: a delete started while a paste is still running would share
        // the progress session with it and report into the wrong window.
        if (pendingDelete || fileOp) {
            if (onDone) onDone(false);
            return;
        }
        // Not the running application's own files: see the dialog.
        if (RefuseDeletingOwnInstallation(victims)) {
            if (onDone) onDone(false);
            return;
        }
        // When the delete takes the whole selection away, hand the selection
        // on to the entry that fills its place instead of leaving nothing
        // selected (SetSelectNextAfterDelete). Picked here, while the old
        // listing still describes the folder; the rescan below applies it.
        // A delete of entries that are not selected — the hover icon menu
        // acting on the entry under the cursor — leaves the selection alone.
        if (selectNextAfterDelete && !selection.empty()) {
            bool selectionSurvives = false;
            for (const FilerEntry& s : GetSelectedEntries()) {
                bool doomed = false;
                for (const FilerEntry& v : victims)
                    if (v.path == s.path) { doomed = true; break; }
                if (!doomed) { selectionSurvives = true; break; }
            }
            if (!selectionSurvives)
                selectAfterScanPath = NeighbourPathAfterRemoval(victims);
        }

        // A delete is refused while something still holds the file open, the
        // same way a move's rename is. Let the victims go out of the selection
        // now that the neighbour above has been picked from the old listing, so
        // a host preview pane closes the file before it is removed.
        {
            std::vector<std::string> doomedPaths;
            doomedPaths.reserve(victims.size());
            for (const FilerEntry& v : victims) doomedPaths.push_back(v.path);
            DeselectPathsForModification(doomedPaths);
        }

        // Folders that already lost an entry (archive deletions below) —
        // seeds the queue's onFolderModified reports.
        std::vector<std::string> archiveModified;
        std::vector<FilerEntry> archiveGone;   // ... and the entries that went
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        std::error_code ec;
        // Entries living inside an archive cannot be removed via the real
        // filesystem. They are grouped per archive and deleted with ONE
        // batched VirtualFS call each, so the archive is rewritten once for
        // the whole selection — deleting entries one-by-one would rewrite
        // the archive once per entry, which for thousands of files takes
        // practically forever.
        std::vector<std::string> archiveOrder;
        std::map<std::string, std::vector<FilerEntry>> archiveEntries;
        std::map<std::string, std::vector<std::string>> archiveVictims;
        std::map<std::string, std::vector<std::string>> archiveParents;
        std::vector<FilerEntry> fsVictims;
        for (const FilerEntry& e : victims) {
            // A real file/dir always wins - even if a path component looks
            // like an archive name (a real folder named "backup.zip").
            if (!fs::exists(PathFromUtf8(e.path), ec)) {
                auto resolved = VirtualFS::VirtualFSPath::Resolve(e.path);
                if (resolved.isInsideArchive && !resolved.virtualPath.empty()) {
                    auto& list = archiveVictims[resolved.realPath];
                    if (list.empty()) archiveOrder.push_back(resolved.realPath);
                    list.push_back(resolved.virtualPath);
                    archiveEntries[resolved.realPath].push_back(e);
                    archiveParents[resolved.realPath].push_back(
                            PathToUtf8(PathFromUtf8(e.path).parent_path()));
                    continue;
                }
            }
            fsVictims.push_back(e);
        }
        for (const std::string& archive : archiveOrder) {
            auto result = VirtualFS::VirtualFS_DeleteFromArchive(
                    archive, archiveVictims[archive]);
            if (result != VirtualFS::VirtualFSResult::Ok) {
                ReportError(TrF("Deleting inside {0} failed: {1}", archive,
                                VirtualFS::VirtualFSResultToString(result)));
                continue;
            }
            for (const std::string& folder : archiveParents[archive])
                if (!folder.empty()) archiveModified.push_back(folder);
            for (const FilerEntry& gone : archiveEntries[archive])
                archiveGone.push_back(gone);
        }
#else
        const std::vector<FilerEntry>& fsVictims = victims;
#endif
        // Real-filesystem victims go through an interactive queue: a
        // write-protected (locked) entry asks before the attempt, a failed
        // delete asks afterwards — see ShowDeleteProblemDialog.
        pendingDelete = std::make_unique<PendingDelete>();
        pendingDelete->victims = fsVictims;   // copy: Refresh() rebuilds `entries`
        // Every folder watch in the process lets go of the folders about to
        // go - another display showing a subfolder of one, above all - and
        // none comes back until the delete is through (FinishPendingDelete
        // drops the hold with the queue). On Windows a watch holds its
        // folder open, which keeps a deleted folder listed on FAT and exFAT
        // and refuses moving a folder above it to the Recycle Bin.
        pendingDelete->watchHold = HoldWatchesOffFolders(fsVictims);
        pendingDelete->modifiedFolders = std::move(archiveModified);
        pendingDelete->onDone = std::move(onDone);
        pendingDelete->toTrash = mode == FilerDeleteMode::MoveToTrash;
        pendingDelete->requested = victims.size();
        for (const FilerEntry& gone : archiveGone) {
            ++pendingDelete->removed;
            NoteDeleted(*pendingDelete, gone);
        }
        if (problemPolicy == FilerProblemPolicy::SkipAndReport)
            pendingDelete->skipFailedForAll = true;   // listed in the summary
        // The removals run on the file-operation worker; the window over them
        // opens only if the delete is still going two seconds from now.
        const std::string verb = pendingDelete->toTrash
                ? "Moving to the " + TrashDisplayName() : std::string("Deleting");
        BeginFileOperation(pendingDelete->toTrash ? TrF("Moving to the {0}", TrashDisplayName())
                                                  : Tr("Deleting"),
                FileOperationCaption(verb, pendingDelete->victims.size(),
                        pendingDelete->victims.empty()
                                ? std::string()
                                : pendingDelete->victims.front().name,
                        std::string()),
                pendingDelete->victims.size());
        if (fileOp) {
            const size_t n = pendingDelete->victims.size();
            fileOp->routeFrom = n == 1 ? pendingDelete->victims.front().name
                                       : TrN("{n} item", "{n} items", static_cast<long long>(n));
            fileOp->routeTo = pendingDelete->toTrash ? TrashDisplayName() : std::string();
            fileOp->countsBytes = false;
            if (pendingDelete->toTrash) {
                // One move per selected entry, whatever it holds: their number
                // is the total, known from the start.
                fileOp->totalItems.store(n);
                fileOp->totalsKnown.store(true);
            } else {
                fileOp->singleEntry = n == 1;   // its count (CountTreeEntries) is the total
            }
        }
        ContinuePendingDelete();
    }

    void UltraCanvasFilerWidget::ContinuePendingDelete() {
        if (!pendingDelete) return;
        if (FileOperationBusy()) return;   // the worker still has the queue
        PendingDelete* pd = pendingDelete.get();
        RunFileOperationStretch([this, pd]() { DeleteWorkerLoop(pd); },
                                [this]() { AfterDeleteStretch(); });
    }

    std::unique_ptr<UltraCanvasFolderWatchHold>
    UltraCanvasFilerWidget::HoldWatchesOffFolders(const std::vector<FilerEntry>& victims) {
        std::vector<std::string> folders;
        for (const FilerEntry& v : victims)
            if (v.isDirectory && !v.path.empty()) folders.push_back(v.path);
        if (folders.empty()) return nullptr;
        return std::make_unique<UltraCanvasFolderWatchHold>(std::move(folders));
    }

    namespace {
        // Whether a delete asks "write-protected?" before touching `e`. A
        // read-only file does, everywhere. A read-only FOLDER does not on
        // Windows: the attribute protects nothing there - the folder's
        // entries can be added and removed as ever - and Windows sets it
        // itself on a folder with a desktop.ini (a custom icon or a
        // localised name) and on folders copied off a CD or a camera card,
        // so Explorer deletes such a folder without a word. The removal
        // lifts it as it goes (RemoveFileSystemEntry). Elsewhere a folder
        // without write permission is a real one: nothing in it can be
        // deleted, and the question is the place to hear it.
        bool AsksBeforeDeleting(const FilerEntry& e) {
            if (!e.isReadOnly) return false;
#if defined(_WIN32) || defined(_WIN64)
            if (e.isDirectory) return false;
#endif
            return true;
        }
    }

    void UltraCanvasFilerWidget::DeleteWorkerLoop(PendingDelete* pd) {
        std::error_code ec;
        FileOperation* op = fileOp.get();
        while (pd->next < pd->victims.size()) {
            if (op && op->cancelled.load()) {
                pd->stop = FileOpStop::Cancelled;
                return;
            }
            const FilerEntry& e = pd->victims[pd->next];
            // To the trash: one move per entry, whatever it holds - nothing
            // inside a folder is touched, so there is nothing to count and a
            // write-protected entry needs no question (moving it does not
            // write to it; Explorer recycles read-only files the same way).
            if (pd->toTrash) {
                FileOpItemCredit credit{.op = op, .slice = kFileOpItemUnits};
                credit.SetFile(PathToUtf8(PathFromUtf8(e.path).filename()));
                std::string trashError;
                if (!MoveToTrash(e.path, trashError)) {
                    credit.Rollback();
                    if (pd->skipFailedForAll) {
                        pd->skipped.push_back({e.path, trashError.empty()
                                ? Tr("unknown error") : trashError, {}});
                        AdvancePendingDelete();
                        continue;
                    }
                    if (pd->retryFailedForAll && !pd->currentRetried) {
                        pd->currentRetried = true;   // one silent retry, then ask
                        continue;
                    }
                    // Never deleted for good instead: the user chose the
                    // trash, and the problem dialog says why it refused.
                    pd->stop = FileOpStop::Problem;
                    pd->stopKind = DeleteProblemKind::Failed;
                    pd->stopReason = trashError;
                    pd->stopPath.clear();
                    pd->stopHolders.clear();
                    return;
                }
                credit.Finish();
                ++pd->removed;
                NoteDeleted(*pd, e);
                const std::string folder = PathToUtf8(PathFromUtf8(e.path).parent_path());
                if (!folder.empty()) pd->modifiedFolders.push_back(folder);
                AdvancePendingDelete();
                continue;
            }
            // A write-protected (locked) entry asks before the attempt -
            // except a read-only folder on Windows (AsksBeforeDeleting).
            if (AsksBeforeDeleting(e)) {
                DeleteProblemAction action;
                if (pd->currentDecided)       action = pd->currentAction;
                else if (pd->protectedForAll) action = pd->protectedAction;
                else {
                    pd->stop = FileOpStop::Protected;
                    pd->stopKind = DeleteProblemKind::WriteProtected;
                    pd->stopPath.clear();
                    pd->stopHolders.clear();
                    return;
                }
                if (action == DeleteProblemAction::Skip) {
                    pd->skipped.push_back({e.path, Tr("Skipped: write-protected"), {}});
                    AdvancePendingDelete();
                    continue;
                }
                // Delete anyway: lift the protection first — a read-only
                // entry cannot be removed at all on Windows without this.
                std::error_code pec;
                fs::permissions(PathFromUtf8(e.path), fs::perms::owner_write,
                                fs::perm_options::add, pec);
            }
            FileOpItemCredit credit{.op = op, .slice = kFileOpItemUnits};
            credit.SetFile(PathToUtf8(PathFromUtf8(e.path).filename()));
            // What this entry holds, so the ring advances inside a big folder
            // instead of jumping once it is gone.
            credit.total = CountTreeEntries(e.path, credit);
            ec.clear();
            std::string failedPath;
            FileRemovalProblem problem = FileRemovalProblem::NoProblem;
            if (!RemoveTreeWithProgress(e.path, credit, ec, &failedPath, &problem)) {
                // A removal that got part way - cancelled inside a big folder,
                // or stopped by one locked file in it - still emptied part of
                // the folder, and whoever shows that folder has to hear about
                // it. FinishPendingDelete reports each folder once.
                const bool partly = credit.done > 0;
                credit.Rollback();
                if (partly) {
                    const std::string parent =
                            PathToUtf8(PathFromUtf8(e.path).parent_path());
                    if (!parent.empty()) pd->modifiedFolders.push_back(parent);
                }
                if (op && op->cancelled.load()) {
                    pd->stop = FileOpStop::Cancelled;
                    return;
                }
                // The failure is about the file that refused, which inside a
                // folder is rarely the folder: the dialog names it, and the
                // questions below are asked of it.
                if (failedPath == e.path) failedPath.clear();
                const std::string& culprit = failedPath.empty() ? e.path : failedPath;
                // "Access is denied" is several things on Windows, and
                // RemoveFileSystemEntry has already told them apart: a
                // read-only entry it lifted, a delete-pending one it counted
                // as gone, and a file mapped into a process - a running
                // program's executable or DLL, a picture an image library
                // holds - comes back as InUse: no administrator can delete
                // that either. Only NotPermitted is Explorer's shield-button
                // case: deletable, just not by this user. Where the host
                // wired the elevated helper the dialog offers that retry; the
                // entry then waits for the one helper run at the end of the
                // queue. The lock probe (Restart Manager) names who holds an
                // entry in use - and catches a sharing violation a runtime
                // reported as plain EACCES (libc++ does).
                if (problem == FileRemovalProblem::NoProblem && ec)
                    problem = ClassifyFileRemovalError(ec);
                const bool permissionDenied = problem == FileRemovalProblem::NotPermitted;
                std::vector<std::string> holders;
                bool inUse = problem == FileRemovalProblem::InUse;
                if ((permissionDenied || inUse) && FileLockProbeAvailable()) {
                    const FileLockInfo lock = ProbeFileLock(culprit, /*wantHolders=*/true);
                    inUse = inUse || lock.Blocks() || !lock.holders.empty();
                    holders = lock.holders;
                }
                const bool needsPermission = !inUse && permissionDenied &&
                                             ElevatedFileOperations::IsAvailable();
                if (needsPermission && pd->elevateForAll) {
                    pd->elevatedVictims.push_back(e);
                    AdvancePendingDelete();
                    continue;
                }
                std::string reason = ec ? ec.message() : std::string("unknown error");
                if (inUse) reason = InUseReason(holders);
                if (pd->skipFailedForAll) {
                    pd->skipped.push_back({e.path, failedPath.empty()
                            ? reason
                            : PathToUtf8(PathFromUtf8(failedPath).filename()) + ": " + reason,
                            {}});
                    AdvancePendingDelete();
                    continue;
                }
                if (pd->retryFailedForAll && !pd->currentRetried) {
                    pd->currentRetried = true;   // one silent retry, then ask
                    continue;
                }
                pd->stop = FileOpStop::Problem;
                pd->stopKind = inUse           ? DeleteProblemKind::InUse
                             : needsPermission ? DeleteProblemKind::NeedsPermission
                                               : DeleteProblemKind::Failed;
                pd->stopReason = ec ? ec.message() : Tr("unknown error");
                pd->stopPath = failedPath;
                pd->stopHolders = holders;
                return;
            }
            credit.Finish();
            ++pd->removed;
            NoteDeleted(*pd, e);
            const std::string folder = PathToUtf8(PathFromUtf8(e.path).parent_path());
            if (!folder.empty()) pd->modifiedFolders.push_back(folder);
            AdvancePendingDelete();
        }
        pd->stop = FileOpStop::Done;
    }

    void UltraCanvasFilerWidget::AfterDeleteStretch() {
        if (!pendingDelete) return;
        PendingDelete& pd = *pendingDelete;
        const bool onEntry = pd.next < pd.victims.size();
        if (pd.stop == FileOpStop::Protected && onEntry) {
            ShowDeleteProblemDialog(pd.victims[pd.next],
                                    DeleteProblemKind::WriteProtected, {});
            return;
        }
        if (pd.stop == FileOpStop::Problem && onEntry) {
            ShowDeleteProblemDialog(pd.victims[pd.next], pd.stopKind,
                                    pd.stopReason);
            return;
        }
        FinishPendingDelete();   // walked to the end, or cancelled
    }

    void UltraCanvasFilerWidget::AdvancePendingDelete() {
        if (!pendingDelete) return;
        ++pendingDelete->next;
        pendingDelete->currentDecided = false;
        pendingDelete->currentRetried = false;
    }

    void UltraCanvasFilerWidget::CancelPendingDelete() {
        if (!pendingDelete) return;
        pendingDelete->elevatedVictims.clear();
        FinishPendingDelete();
    }

    void UltraCanvasFilerWidget::RunElevatedDeletes() {
        if (!pendingDelete) return;
        PendingDelete& pd = *pendingDelete;
        pd.elevationStarted = true;
        std::vector<std::string> paths;
        paths.reserve(pd.elevatedVictims.size());
        for (const FilerEntry& v : pd.elevatedVictims) paths.push_back(v.path);

        const std::string caption = paths.size() == 1
                ? TrF("Windows is asking for permission to delete \"{0}\".",
                      pd.elevatedVictims.front().name)
                : TrN("Windows is asking for permission to delete {n} item.",
                      "Windows is asking for permission to delete {n} items.",
                      static_cast<long long>(paths.size()));
        auto result = std::make_shared<ElevatedFileOperations::ElevatedDeleteResult>();
        auto work = [paths, result](const ArchiveProgressReporter&) {
            // Blocks for the consent prompt and the helper; that is why it
            // runs on the job's worker and not on the UI thread.
            *result = ElevatedFileOperations::DeleteElevated(paths);
            return result->outcome == ElevatedFileOperations::ElevatedOutcome::Completed;
        };
        // The pack / unpack job is the widget's "one background task with a
        // progress window, finished on the UI thread" - a delete that waits
        // on another process needs exactly that. Its Cancel cannot take the
        // consent prompt down, so the window offers none of the job's
        // cancel semantics beyond closing when the helper is back.
        if (archiveJob) {
            // Another job has the worker: run inline rather than never.
            work(ArchiveProgressReporter());
            FinishElevatedDeletes(*result);
            return;
        }
        StartArchiveJob(Tr("Deleting as Administrator"), caption, "", false,
                        std::move(work),
                        [this, result](bool, bool) { FinishElevatedDeletes(*result); },
                        ArchiveJobLook{.figures = false, .pausable = false});
    }

    void UltraCanvasFilerWidget::FinishElevatedDeletes(
            const ElevatedFileOperations::ElevatedDeleteResult& result) {
        if (!pendingDelete) return;
        PendingDelete& pd = *pendingDelete;
        using ElevatedFileOperations::ElevatedOutcome;

        // What the helper really removed is what is gone now - it reports
        // the failures, so the successes are read off the disk.
        std::error_code ec;
        size_t gone = 0;
        for (const FilerEntry& v : pd.elevatedVictims) {
            if (fs::exists(PathFromUtf8(v.path), ec)) continue;
            ++gone;
            ++pd.removed;
            NoteDeleted(pd, v);
            const std::string folder = PathToUtf8(PathFromUtf8(v.path).parent_path());
            if (!folder.empty()) pd.modifiedFolders.push_back(folder);
        }
        const size_t left = pd.elevatedVictims.size() - gone;

        switch (result.outcome) {
            case ElevatedOutcome::Completed:
                if (!result.failures.empty()) {
                    // The system's reason per entry, in the summary every
                    // delete with leftovers ends on; without dialogs the
                    // count goes to onError.
                    std::vector<SkippedItem> failed;
                    for (const auto& f : result.failures)
                        failed.push_back({f.path, f.reason, std::string()});
                    const std::string message = result.failures.size() == 1
                            ? TrF("\"{0}\" could not be deleted even with administrator permission.",
                                  PathToUtf8(PathFromUtf8(result.failures.front().path).filename()))
                            : TrN("{n} item could not be deleted even with administrator permission.",
                                  "{n} items could not be deleted even with administrator permission.",
                                  static_cast<long long>(result.failures.size()));
                    ShowOperationSummary(Tr("Delete finished"), message, failed,
                                         {}, std::string(), nullptr);
                }
                break;
            case ElevatedOutcome::Declined:
                ReportError(TrN("Administrator permission was not granted; {n} item left in place.",
                                "Administrator permission was not granted; {n} items left in place.",
                                static_cast<long long>(left)));
                break;
            case ElevatedOutcome::Failed:
                ReportError(TrF("Could not delete as administrator: {0}", result.error));
                break;
            case ElevatedOutcome::Unavailable:
                ReportError(TrF("Deleting as administrator is not available: {0}", result.error));
                break;
        }
        FinishPendingDelete();   // elevationStarted: the ordinary finish now
    }

    void UltraCanvasFilerWidget::FinishPendingDelete() {
        if (!pendingDelete) return;
        // The queue is through: its worker and its progress window go before
        // anything else, because what follows opens windows of its own.
        EndFileOperation();
        // Entries the user handed to the administrator retry go to the
        // helper in one run before the delete is finished; the job's end
        // returns here with elevationStarted set.
        if (!pendingDelete->elevatedVictims.empty() &&
            !pendingDelete->elevationStarted) {
            RunElevatedDeletes();
            return;
        }
        std::unique_ptr<PendingDelete> pd = std::move(pendingDelete);
        const bool walkedToEnd = pd->stop == FileOpStop::Done;
        FilerDeleteResult result;
        result.toTrash = pd->toTrash;
        // Anything short of the end - a Cancel in the progress window or in
        // a problem dialog - left part of the selection in place.
        result.cancelled = !walkedToEnd;
        result.files = pd->goneFiles;
        result.folders = pd->goneFolders;
        result.items = result.files + result.folders;
        result.firstName = pd->firstGone;
        result.skipped = pd->skipped.size();
        result.trashName = TrashDisplayName();
        result.message = DescribeDelete(result, pd->requested);
        // Silent clear when a neighbour is waiting to inherit the selection:
        // the rescan reports that one change. Firing an empty selection first
        // would fold an attached preview pane away and open it again.
        if (selectAfterScanPath.empty()) ClearSelection();
        else                             selection.clear();
        Refresh();
        // Report every folder that really lost an entry: in a file-list
        // display the victims can come from different folders. For a folder
        // listing they all share currentPath, so this reports it once.
        if (onFolderModified) {
            std::unordered_set<std::string> reported;
            for (const std::string& folder : pd->modifiedFolders)
                if (reported.insert(folder).second) NotifyFolderModified(folder);
        }
        // A caller that ran its own confirmation (DeletePaths) is told what
        // came of it, the way a paste's caller is.
        if (pd->onDone) pd->onDone(!pd->modifiedFolders.empty());
        if (onDeleteFinished && !result.message.empty()) onDeleteFinished(result);

        // The summary: what stayed and why, once the queue ran to its end.
        // (Entries handed to the administrator were reported by that run.)
        if (walkedToEnd && !pd->skipped.empty()) {
            const bool toTrash = pd->toTrash;
            // Two sentences, the counts in the language's plural forms, the
            // trash by the platform's name for it - whole sentences, since a
            // name passed in would stay English.
            const long long total = static_cast<long long>(pd->removed + pd->skipped.size());
#if defined(_WIN32) || defined(_WIN64)
            const std::string first = toTrash
                    ? TrN("Moved {0} of {n} item to the Recycle Bin.",
                          "Moved {0} of {n} items to the Recycle Bin.", total)
                    : TrN("Deleted {0} of {n} item.", "Deleted {0} of {n} items.", total);
#else
            const std::string first = toTrash
                    ? TrN("Moved {0} of {n} item to the Trash.",
                          "Moved {0} of {n} items to the Trash.", total)
                    : TrN("Deleted {0} of {n} item.", "Deleted {0} of {n} items.", total);
#endif
            const std::string message =
                    LocalisationDetail::Substitute(first, {std::to_string(pd->removed)})
                    + " " + TrN("{n} was skipped.", "{n} were skipped.",
                                static_cast<long long>(pd->skipped.size()));
            std::vector<std::string> again;
            for (const SkippedItem& item : pd->skipped) again.push_back(item.path);
            ShowOperationSummary(Tr("Delete finished"), message, pd->skipped, {},
                    Tr("Delete skipped items again"),
                    [this, again, toTrash]() {
                        DeletePaths(again, nullptr, toTrash ? FilerDeleteMode::MoveToTrash
                                                            : FilerDeleteMode::Permanently);
                    });
        }
    }

    void UltraCanvasFilerWidget::NoteDeleted(PendingDelete& pd, const FilerEntry& entry) {
        if (entry.isDirectory) ++pd.goneFolders;
        else ++pd.goneFiles;
        if (pd.firstGone.empty()) pd.firstGone = entry.name;
    }

    std::string UltraCanvasFilerWidget::DescribeDelete(const FilerDeleteResult& r,
                                                       size_t requested) {
        if (requested == 0 || (r.items == 0 && r.skipped == 0 && !r.cancelled)) return {};
        auto count = [](size_t n, const char* one, const char* many) {
            return std::to_string(n) + " " + (n == 1 ? one : many);
        };
        const std::string done = r.toTrash ? "moved to the " + r.trashName
                                           : std::string("deleted");
        std::string what;
        if (r.items == 1)
            what = "\"" + RepairLegacyEncodedName(r.firstName) + "\"";
        else if (r.folders == 0)
            what = count(r.items, "file", "files");
        else if (r.files == 0)
            what = count(r.items, "folder", "folders");
        else
            what = count(r.items, "item", "items");
        if (r.cancelled)
            return "Delete cancelled - " + std::to_string(r.items) + " of "
                 + count(requested, "item", "items") + " " + done;
        // Short of the whole selection: skipped entries, and entries an
        // administrator prompt that was declined left in place.
        if (r.items < requested)
            return std::to_string(r.items) + " of " + count(requested, "item", "items")
                 + " " + done + " (" + std::to_string(requested - r.items) + " left)";
        return what + " " + done;
    }

    void UltraCanvasFilerWidget::ShowDeleteProblemDialog(const FilerEntry& entry,
                                                         DeleteProblemKind kind,
                                                         const std::string& reason) {
        if (!pendingDelete) return;
        // Every text is translated whole, per kind (and, for the trash, per
        // the platform's name for it): "file", "folder" and
        // TrashDisplayName() passed in through a placeholder would stay
        // English in every language, and most languages need the noun's
        // gender or case in the sentence around it anyway. Names go in as
        // {0} / {1}, so a translation can put them where its grammar wants.
        const bool isFolder = entry.isDirectory;
        const std::string kindLabel = isFolder ? Tr("Folder:") : Tr("File:");
        const bool writeProtected = kind == DeleteProblemKind::WriteProtected;
        const bool needsPermission = kind == DeleteProblemKind::NeedsPermission;
        const bool inUse = kind == DeleteProblemKind::InUse;
        const bool toTrash = pendingDelete->toTrash;
        const std::string name = RepairLegacyEncodedName(entry.name);
        const std::string why = reason.empty() ? Tr("unknown error") : reason;
        // The file inside the folder that refused, when the failure is not
        // the entry's own: the question is about the entry the user chose,
        // the facts name the file that stopped it.
        const std::string culprit = pendingDelete->stopPath;
        const std::string culpritName = culprit.empty()
                ? std::string()
                : RepairLegacyEncodedName(PathToUtf8(PathFromUtf8(culprit).filename()));
        const std::vector<std::string> holders = pendingDelete->stopHolders;
        auto entryFact = [&]() {
            std::string facts = "**" + kindLabel + "** " + FactPath(entry.path);
            if (!culprit.empty())
                facts += "\n\n**" + Tr("Stopped at:") + "** " + FactPath(culprit);
            return facts;
        };
        // Whether the file belongs to this very program: the delete is then
        // taking the running application apart, which is what the refusal
        // up front is for - this catches what reaches the folder from
        // elsewhere (a link, a second copy of the installation).
        const std::string ownDir = GetExecutableDir();
        const bool ownFile = !ownDir.empty() &&
                PathIsSameOrBelowCI(culprit.empty() ? entry.path : culprit, ownDir);

        // Which button means what, per flavor (the Stop button is always last).
        enum Answer { Proceed, TryAgain, Skip, Elevate };
        std::vector<Answer> answers;

        OperationDialogSpec spec;
        spec.type = DialogType::Warning;
        spec.width = 640;
        if (writeProtected) {
            spec.title = isFolder ? Tr("Delete: a folder is write-protected")
                                  : Tr("Delete: a file is write-protected");
            spec.question = TrF("\"{0}\" is write-protected.", name);
            spec.facts = "**" + kindLabel + "** " + FactPath(entry.path)
                       + "\n\n**" + Tr("Why:") + "** " + Tr("the read-only attribute is set");
            spec.note = Tr("Delete anyway removes the protection first.");
            spec.applyToAllLabel = Tr("Apply to all remaining write-protected items");
            // Skipping is the safe default for a locked entry.
            spec.buttons = {{Tr("Skip"), DialogButtonRole::Default},
                            {Tr("Delete anyway"), DialogButtonRole::Destructive},
                            {Tr("Stop"), DialogButtonRole::Cancel}};
            answers = {Skip, Proceed};
        } else if (inUse) {
            // A program holds the file - a running program's own executable
            // or library, as a rule. Not a permission problem, whatever the
            // system's wording: an administrator cannot delete it either, so
            // the answer is to close that program, and the dialog names it.
            spec.title = !culprit.empty() ? Tr("Delete: a file in the folder is in use")
                       : isFolder         ? Tr("Delete: the folder is in use")
                                          : Tr("Delete: the file is in use");
            spec.question = culprit.empty()
                    ? TrF("\"{0}\" is in use by another program.", name)
                    : TrF("\"{0}\" in \"{1}\" is in use by another program.", culpritName, name);
            std::string facts = entryFact();
            if (!holders.empty()) {
                facts += "\n\n**" + Tr("In use by:") + "** ";
                for (size_t i = 0; i < holders.size(); ++i)
                    facts += (i ? ", " : "") + holders[i];
            }
            facts += "\n\n**" + Tr("Reason:") + "** " + why;
            spec.facts = facts;
            if (ownFile) {
                spec.note = Tr("That program is this one: it is running from the folder "
                               "being deleted. Close it, then delete the folder from "
                               "another file manager or from a copy started elsewhere.");
            } else {
                spec.note = Tr("Close the program that holds it, then try again. "
                               "Administrator rights do not help: a file a running "
                               "program has loaded cannot be deleted by anyone.");
            }
            spec.applyToAllLabel = Tr("Apply to all later files in use");
            spec.buttons = {{Tr("Skip"), DialogButtonRole::Default},
                            {Tr("Try again"), DialogButtonRole::Normal},
                            {Tr("Stop"), DialogButtonRole::Cancel}};
            answers = {Skip, TryAgain};
        } else if (needsPermission) {
            // Explorer's "You'll need to provide administrator permission to
            // delete this file": the entry is deletable, just not by this
            // user. Windows asks for consent before the helper runs.
            spec.title = Tr("Delete: administrator permission needed");
            spec.question = culprit.empty()
                    ? TrF("\"{0}\" needs administrator permission to be deleted.", name)
                    : TrF("\"{0}\" in \"{1}\" needs administrator permission to be deleted.",
                          culpritName, name);
            spec.facts = entryFact() + "\n\n**" + Tr("Reason:") + "** " + why;
            spec.note = Tr("Windows asks you to confirm once, at the end, for every item "
                           "handed to the administrator.");
            spec.applyToAllLabel = Tr("Apply to all later permission failures");
            spec.buttons = {{Tr("Delete as administrator"), DialogButtonRole::Default},
                            {Tr("Try again"), DialogButtonRole::Normal},
                            {Tr("Skip"), DialogButtonRole::Normal},
                            {Tr("Stop"), DialogButtonRole::Cancel}};
            answers = {Elevate, TryAgain, Skip};
        } else if (toTrash) {
#if defined(_WIN32) || defined(_WIN64)
            spec.title = isFolder ? Tr("Delete: a folder could not be moved to the Recycle Bin")
                                  : Tr("Delete: a file could not be moved to the Recycle Bin");
            spec.question = TrF("\"{0}\" could not be moved to the Recycle Bin.", name);
#else
            spec.title = isFolder ? Tr("Delete: a folder could not be moved to the Trash")
                                  : Tr("Delete: a file could not be moved to the Trash");
            spec.question = TrF("\"{0}\" could not be moved to the Trash.", name);
#endif
            spec.facts = "**" + kindLabel + "** " + FactPath(entry.path)
                       + "\n\n**" + Tr("Reason:") + "** " + why;
            spec.note = Tr("It is never deleted for good instead. To remove it anyway, "
                           "stop and delete it with Delete permanently (Shift+Del).");
            spec.applyToAllLabel = Tr("Apply to all later failures");
            spec.buttons = {{Tr("Try again"), DialogButtonRole::Default},
                            {Tr("Skip"), DialogButtonRole::Normal},
                            {Tr("Stop"), DialogButtonRole::Cancel}};
            answers = {TryAgain, Skip};
        } else {
            spec.title = isFolder ? Tr("Delete: a folder could not be deleted")
                                  : Tr("Delete: a file could not be deleted");
            spec.question = culprit.empty()
                    ? TrF("\"{0}\" could not be deleted.", name)
                    : TrF("\"{0}\" in \"{1}\" could not be deleted.", culpritName, name);
            spec.facts = entryFact() + "\n\n**" + Tr("Reason:") + "** " + why;
            spec.note = (culprit.empty() && isFolder)
                    ? Tr("The folder may be locked or in use by another program. "
                         "Close it there, then try again.")
                    : Tr("The file may be locked or in use by another program. "
                         "Close it there, then try again.");
            spec.applyToAllLabel = Tr("Apply to all later failures");
            spec.buttons = {{Tr("Try again"), DialogButtonRole::Default},
                            {Tr("Skip"), DialogButtonRole::Normal},
                            {Tr("Stop"), DialogButtonRole::Cancel}};
            answers = {TryAgain, Skip};
        }
        // In the delete question's look: the entry's icon beside the
        // question; under it the folder it is in and - when a file inside it
        // stopped the delete - that file, as breadcrumbs; why in the strip,
        // beside who holds a file in use; and what to do in a tinted box, in
        // the danger colour's when the program holding it is this one.
        const FilerEntry pictured = ReadForDisplay(entry);
        std::vector<OperationPlace> places = {
                {Tr("From:"), PathToUtf8(PathFromUtf8(entry.path).parent_path())}};
        if (!culprit.empty()) places.push_back({Tr("Stopped at:"), culprit});
        std::vector<OperationFigure> figures;
        if (inUse && !holders.empty()) {
            std::string who;
            for (size_t i = 0; i < holders.size(); ++i) who += (i ? ", " : "") + holders[i];
            figures.push_back({Tr("In use by"), who, true});
        }
        figures.push_back({Tr("Reason"),
                           writeProtected ? Tr("the read-only attribute is set") : why, true});
        spec.noteTone = inUse && ownFile ? OperationNoteTone::Caution : OperationNoteTone::Info;
        BuildOperationHead(spec, &pictured, places);
        BuildOperationFigures(spec, figures);

        auto self = this;
        const FilerEntry victim = entry;   // `entry` aliases the queue
        // What the summary says about a skipped entry: the file that
        // stopped it and, for one in use, who holds it.
        std::string skipReason = inUse ? InUseReason(holders) : why;
        if (!culpritName.empty()) skipReason = culpritName + ": " + skipReason;
        const bool shown = ShowOperationDialog(spec,
                [self, kind, victim, answers, skipReason](size_t button, bool all) {
                    if (!self->pendingDelete) return;
                    PendingDelete& pd = *self->pendingDelete;
                    if (button >= answers.size()) {   // Stop: keep what went, drop the rest
                        self->CancelPendingDelete();
                        return;
                    }
                    switch (answers[button]) {
                        case Proceed:   // a write-protected entry: delete it anyway
                            if (all) {
                                pd.protectedForAll = true;
                                pd.protectedAction = DeleteProblemAction::Delete;
                            }
                            pd.currentDecided = true;
                            pd.currentAction = DeleteProblemAction::Delete;
                            break;
                        case Skip:
                            if (kind == DeleteProblemKind::WriteProtected) {
                                if (all) {
                                    pd.protectedForAll = true;
                                    pd.protectedAction = DeleteProblemAction::Skip;
                                }
                                pd.skipped.push_back({victim.path, Tr("Skipped: write-protected"), {}});
                            } else {
                                if (all) pd.skipFailedForAll = true;
                                pd.skipped.push_back({victim.path, skipReason, {}});
                            }
                            self->AdvancePendingDelete();
                            break;
                        case Elevate:
                            // Deferred to the one helper run at the end of the
                            // queue; "for all" sends every later permission
                            // failure there without asking.
                            if (all) pd.elevateForAll = true;
                            pd.elevatedVictims.push_back(victim);
                            self->AdvancePendingDelete();
                            break;
                        case TryAgain:
                            // Try again now; a stored "for all" grants every
                            // later failing entry one silent retry before
                            // asking again.
                            if (all) pd.retryFailedForAll = true;
                            pd.currentRetried = true;
                            break;
                    }
                    self->ContinuePendingDelete();
                },
                [self]() { self->CancelPendingDelete(); });
        if (!shown) {   // dialogs disabled — the old fixed behavior
            if (writeProtected) {   // attempt the delete like before
                pendingDelete->currentDecided = true;
                pendingDelete->currentAction = DeleteProblemAction::Delete;
            } else {
                ReportError(TrF("Deleting {0} failed: {1}", entry.path, reason));
                pendingDelete->skipped.push_back({entry.path, why, {}});
                AdvancePendingDelete();
            }
            ContinuePendingDelete();
        }
    }

    bool UltraCanvasFilerWidget::RefuseDeletingOwnInstallation(
            const std::vector<FilerEntry>& victims) {
        const std::string ownDir = GetExecutableDir();
        if (ownDir.empty() || victims.empty()) return false;
        // A victim at or below the executable's folder takes a piece out of
        // the running program; a victim above it takes the whole program.
        // Either way the files it has loaded refuse to go (Windows answers
        // "access denied", which is not a permission problem and not one an
        // administrator can get past), and the ones it has not loaded yet
        // go - the fonts, the icons, the plugins - and the program ends in
        // a crash the moment it reaches for one of them. That is how the
        // Filer, started from an unpacked download, deleted that download.
        const FilerEntry* hit = nullptr;
        for (const FilerEntry& v : victims) {
            if (PathIsSameOrBelowCI(v.path, ownDir) || PathIsSameOrBelowCI(ownDir, v.path)) {
                hit = &v;
                break;
            }
        }
        if (!hit) return false;

        std::string program = PathToUtf8(PathFromUtf8(ownDir).filename());
        if (auto* app = UltraCanvasApplication::GetInstance())
            if (!app->GetAppName().empty()) program = app->GetAppName();
        const std::string name = RepairLegacyEncodedName(hit->name);
        const bool whole = PathIsSameOrBelowCI(ownDir, hit->path);

        OperationDialogSpec spec;
        spec.title = TrF("Cannot delete: {0} is running from here", program);
        spec.type = DialogType::Warning;
        // Whole sentences, the item and the program's name as {0} / {1}.
        spec.question = whole
                ? TrF("\"{0}\" holds the {1} you are using right now.", name, program)
                : TrF("\"{0}\" is part of the {1} you are using right now.", name, program);
        spec.facts = "**" + Tr("Program folder:") + "** " + FactPath(ownDir);
        spec.note = TrF("A running program cannot delete its own files: the ones it has "
                        "loaded refuse to go, and taking the rest away makes it crash. "
                        "Close this {0} and delete the folder from another file manager, "
                        "or from a copy of {0} started elsewhere.", program);
        spec.noteTone = OperationNoteTone::Caution;
        spec.buttons = {{Tr("OK"), DialogButtonRole::Default}};
        spec.width = 560;
        // In the delete question's look: the item's icon beside the
        // question, the program's folder as breadcrumbs, why not in the
        // danger colour's box.
        const FilerEntry pictured = ReadForDisplay(*hit);
        BuildOperationHead(spec, &pictured, {{Tr("Program folder:"), ownDir}});
        if (!ShowOperationDialog(spec, nullptr, nullptr))
            ReportError(spec.question + " " + Tr("Close it and delete the folder from elsewhere."));
        return true;
    }

    ModalDialogStyle UltraCanvasFilerWidget::DialogStyleForFonts(
            const ModalDialogStyle& base) const {
        ModalDialogStyle fonts = base;
        if (style.fontSize > 0.0f) {
            fonts.messageFontSize = style.fontSize;
            fonts.buttonFontSize = style.fontSize;
        }
        if (style.smallFontSize > 0.0f) fonts.detailsFontSize = style.smallFontSize;
        return fonts;
    }

    void UltraCanvasFilerWidget::ShowDeleteConfirmation(
            const std::vector<FilerEntry>& victims, FilerDeleteMode preferred,
            std::function<void(bool changed)> onDone) {
        if (victims.empty()) return;
        // ===== WHAT IS ABOUT TO GO =====
        // A list of it - icon, name, size, modified - under the facts: the
        // selected items when there are several, what the folder holds when
        // one folder is deleted (folders first, then by name, as the display
        // sorts). A single file needs none: the question already names it.
        std::vector<FilerEntry> listed;
        size_t listedTotal = 0;
        std::string listCaption;
        if (victims.size() > 1) {
            // Entries handed in by their paths (a delete from the folder
            // tree) carry no type and no date: each row shown is read as the
            // display would list it, for its icon and its Modified column.
            listedTotal = victims.size();
            const size_t rows = std::min(victims.size(), kOperationListRows);
            listed.reserve(rows);
            for (size_t i = 0; i < rows; ++i) listed.push_back(ReadForDisplay(victims[i]));
        } else if (victims.front().isDirectory) {
            const FilerEntry& folder = victims.front();
            std::error_code ec;
            if (fs::is_directory(PathFromUtf8(folder.path), ec)) {
                // Every name first (the listing's own file type is cached, so
                // this costs no stat per entry), then only the rows shown are
                // stat-ed in full.
                std::vector<std::pair<bool, std::string>> names;
                for (fs::directory_iterator it(PathFromUtf8(folder.path), ec), end;
                     !ec && it != end; it.increment(ec)) {
                    std::error_code dec;
                    names.emplace_back(it->is_directory(dec), PathToUtf8(it->path()));
                }
                std::sort(names.begin(), names.end(), [](const auto& a, const auto& b) {
                    if (a.first != b.first) return a.first;   // folders first
                    return a.second < b.second;
                });
                listedTotal = names.size();
                for (const auto& [isDir, path] : names) {
                    if (listed.size() >= kOperationListRows) break;
                    FilerEntry e;
                    if (StatEntryForPath(path, e)) listed.push_back(std::move(e));
                }
            }
#ifdef ULTRACANVAS_HAS_VIRTUALFS
            else {
                // A folder inside an archive: what VirtualFS knows of it.
                const auto inner = VirtualFS::VirtualFS_ListDirectory(folder.path);
                listedTotal = inner.size();
                for (const VirtualFS::VirtualFSEntry& v : inner) {
                    if (listed.size() >= kOperationListRows) break;
                    FilerEntry e;
                    e.name = v.name;
                    e.path = folder.path + "/" + v.name;
                    e.isDirectory = v.IsDirectory();
                    e.size = e.isDirectory ? 0 : v.size;
                    e.extension = e.isDirectory ? "" : LowerExtension(e.name);
                    ApplyEntryTypeInfo(e);
                    listed.push_back(std::move(e));
                }
            }
#endif
            // The count's plural form from the language, the folder's name
            // put in after it (TrN fills only {n}).
            const std::string folderName = RepairLegacyEncodedName(folder.name);
            listCaption = listedTotal == 0
                    ? TrF("Folder \"{0}\" is empty.", folderName)
                    : LocalisationDetail::Substitute(
                          TrN("Folder \"{0}\" contains {n} item", "Folder \"{0}\" contains {n} items",
                              static_cast<long long>(listedTotal)),
                          {folderName});
        }
        if (listedTotal > listed.size())
            listCaption = listCaption.empty()
                    ? TrF("The first {0} of {1} items:", listed.size(), listedTotal)
                    : listCaption + " " + TrF("(the first {0} shown)", listed.size());

        // The trash / permanent choice. Where the trash cannot take these
        // entries only the permanent delete is offered, and the note says why
        // rather than leaving a greyed-out button unexplained.
        // Whole sentences per platform's name for the trash: a name passed
        // in through a placeholder would stay English in every language.
        const bool trashPossible = CanMoveToTrash(victims);
        std::string noTrashWhy;
        if (!trashPossible) {
#if defined(_WIN32) || defined(_WIN64)
            if (!TrashAvailable())
                noTrashWhy = Tr("This system has no Recycle Bin.");
            else if (ShowingRemoteFolder())
                noTrashWhy = Tr("Items on a remote drive cannot go to the Recycle Bin.");
            else
                noTrashWhy = Tr("Items inside an archive cannot go to the Recycle Bin.");
#else
            if (!TrashAvailable())
                noTrashWhy = Tr("This system has no Trash.");
            else if (ShowingRemoteFolder())
                noTrashWhy = Tr("Items on a remote drive cannot go to the Trash.");
            else
                noTrashWhy = Tr("Items inside an archive cannot go to the Trash.");
#endif
        }
        const bool startInTrash =
                trashPossible && preferred == FilerDeleteMode::MoveToTrash;
        const bool one = victims.size() == 1;

        OperationDialogSpec spec;
        spec.title = Tr("Delete");
        spec.type = DialogType::Warning;
        // A folder asked about alone says so: the folder goes with all it
        // holds. A link to a folder is not one - only the link goes.
        const bool oneFolder = one && victims.front().isDirectory && !victims.front().isSymlink;
        const std::string oneName = one ? RepairLegacyEncodedName(victims.front().name) : std::string();
        spec.question = oneFolder ? TrF("Delete folder \"{0}\"?", oneName)
                      : one       ? TrF("Delete \"{0}\"?", oneName)
                                  : TrN("Delete {n} item?", "Delete {n} items?",
                                        static_cast<long long>(victims.size()));
        std::vector<std::string> paths;
        for (const FilerEntry& v : victims) paths.push_back(v.path);
        const std::string from = CommonParentFolder(paths);
        spec.facts = "**" + Tr("From:") + "** " + (from.empty() ? Tr("several folders")
                                                               : FactPath(from));
        const std::string sizeLabel = "\n\n**" + Tr("Size:") + "** ";
        // How much goes, as the move / copy question counts it: the folders'
        // contents from the background walk, the line filling in as walks
        // land. Only a folder on this machine's file system can be walked -
        // one on a remote drive or inside an archive would read as empty -
        // so with any of those the files alone are added up, as before.
        bool walkable = !ShowingRemoteFolder();
        for (const FilerEntry& v : victims) {
            if (!walkable) break;
            std::error_code ec;
            if (v.isDirectory && !fs::is_directory(PathFromUtf8(v.path), ec)) walkable = false;
        }
        if (walkable) {
            const std::string placeFacts = spec.facts;
            auto sizeFacts = [this, placeFacts, sizeLabel, victims]() {
                return placeFacts + sizeLabel + CountedSizeFact(victims);
            };
            spec.facts = sizeFacts();
            spec.liveFacts = sizeFacts;
        } else if (victims.size() > 1) {
            spec.facts += sizeLabel + DescribeEntries(victims);
        } else if (!victims.front().isDirectory) {
            spec.facts += sizeLabel + FormatSize(victims.front().size);
        }
        spec.listed = std::move(listed);
        spec.listCaption = listCaption;
        spec.listVisibleRows = 10;
        spec.width = spec.listed.empty() ? 540 : 640;
        // The question and its facts as elements - the entry's icon, the
        // folder as breadcrumbs, a strip of figures - in the progress
        // window's look. The dialog keeps both as its message and details
        // all the same, for anything that asks it what it says.
        spec.messageAsElements = true;
        BuildDeleteSummary(spec, victims, from, walkable, one ? listedTotal : 0);
        // What can be undone and what cannot, in a box of its own: the
        // accent's tint beside a trash, the danger colour's without one.
        spec.noteTone = trashPossible ? OperationNoteTone::Info : OperationNoteTone::Caution;
        if (trashPossible) {
#if defined(_WIN32) || defined(_WIN64)
            spec.note = Tr("Move to Recycle Bin can be undone from the Recycle Bin. "
                           "Delete permanently cannot be undone.");
            const std::string toTrashLabel = Tr("Move to Recycle Bin");
#else
            spec.note = Tr("Move to Trash can be undone from the Trash. "
                           "Delete permanently cannot be undone.");
            const std::string toTrashLabel = Tr("Move to Trash");
#endif
            spec.buttons = {{toTrashLabel, startInTrash ? DialogButtonRole::Default
                                                        : DialogButtonRole::Normal},
                            {Tr("Delete permanently"), startInTrash ? DialogButtonRole::Destructive
                                                                    : DialogButtonRole::DestructiveDefault},
                            {Tr("Cancel"), DialogButtonRole::Cancel}};
        } else {
            spec.note = Tr("This cannot be undone.") + " " + noTrashWhy;
            spec.buttons = {{Tr("Delete permanently"), DialogButtonRole::DestructiveDefault},
                            {Tr("Cancel"), DialogButtonRole::Cancel}};
        }

        auto self = this;
        std::vector<FilerEntry> captured = victims;
        auto done = std::make_shared<std::function<void(bool)>>(std::move(onDone));
        const bool shown = ShowOperationDialog(spec,
                [self, captured, done, trashPossible](size_t button, bool) {
                    const size_t cancel = trashPossible ? 2 : 1;
                    if (button >= cancel) {
                        if (*done) (*done)(false);
                        return;
                    }
                    const FilerDeleteMode mode = trashPossible && button == 0
                            ? FilerDeleteMode::MoveToTrash : FilerDeleteMode::Permanently;
                    self->PerformDeletion(captured, *done, mode);
                },
                [done]() { if (*done) (*done)(false); });
        if (!shown) {   // dialogs disabled — fall back to an immediate delete
            PerformDeletion(victims, *done,
                            startInTrash ? FilerDeleteMode::MoveToTrash
                                         : FilerDeleteMode::Permanently);
        }
    }

    void UltraCanvasFilerWidget::DuplicateSelection() {
        if (RefuseWriteHere(Tr("Cannot duplicate on a drive: there is no single server operation for it."))) return;
        std::vector<FilerEntry> sources = GetSelectedEntries();
        if (sources.empty()) return;
        std::vector<std::string> paths;
        paths.reserve(sources.size());
        for (const FilerEntry& e : sources) paths.push_back(e.path);
        // A duplicate IS a copy into the folder the entry already lives in,
        // and the paste queue already gives that the next free name without
        // asking. Going through it means a long duplicate gets the progress
        // window, the failure dialog and the responsive window that a paste
        // gets, instead of freezing on a bare recursive copy.
        PasteFilesInto(currentPath, std::move(paths), /*cut=*/false);
    }

    void UltraCanvasFilerWidget::StartRename(size_t entryIndex) {
        // On a remote drive the editor opens only if the host can actually
        // carry the rename out; otherwise refuse now rather than let someone
        // type a new name that goes nowhere.
        if (ShowingRemoteFolder()) {
            if (!CanRenameHere()) {
                ReportError(Tr("Cannot rename on this drive."));
                return;
            }
        } else if (RefuseWriteHere(Tr("Cannot rename on a drive: there is no single server operation for it."))) {
            return;
        }
        if (entryIndex >= entries.size()) return;
        CancelPendingRename();   // the editor opens now; drop any armed click
        // Only one editor at a time. A refresh held for the one open stays
        // held for this one: run now, it would move `entryIndex`.
        if (renamingIndex >= 0) CloseRenameEditor();
        renamingIndex = static_cast<int>(entryIndex);
        EnsureVisible(entryIndex);

        // A real text field, created fresh per rename so no caret / selection /
        // undo state leaks from an earlier edit. It is positioned over the
        // item's name by PositionRenameInput() on every frame.
        const FilerEntry& e = entries[entryIndex];
        renameInput = CreateTextInput("filer-rename-input", 1, 1, 120, 24);
        TextInputStyle ts;
        ts.backgroundColor  = style.renameFieldColor;
        ts.borderColor      = style.renameBorderColor;
        ts.focusBorderColor = style.renameBorderColor;
        ts.textColor        = style.renameTextColor;
        ts.caretColor       = style.renameTextColor;
        ts.selectionColor   = Color(style.selectionColor.r, style.selectionColor.g,
                                    style.selectionColor.b, 170);
        ts.borderWidth = 1;
        ts.borderRadius = 0;
        ts.paddingLeft = 3;
        ts.paddingRight = 3;
        ts.paddingTop = 1;
        ts.paddingBottom = 1;
        ts.fontStyle.fontFamily = style.fontFamily;
        ts.fontStyle.fontSize = ItemNameFontSize();  // match the on-screen name
        renameInput->SetStyle(ts);
        // A rename field is not a form: no validation state (its ✓/✗ glyph
        // would sit inside the narrow field) and no clear button.
        renameInput->SetShowValidationState(false);
        // The name as the display shows it: a legacy-encoded one decoded (see
        // DisplayNameOf), not its raw bytes, which the field could only show -
        // and save back - as U+FFFD. An edited name is written as UTF-8.
        const std::string shownName = RepairLegacyEncodedName(e.name);
        renameInput->SetText(shownName);
        // Windows-style initial selection: the base name without the extension
        // (folders select whole), so typing replaces the name and keeps ".ext".
        size_t selEnd = shownName.size();
        if (!e.isDirectory) {
            size_t dot = shownName.rfind('.');
            if (dot != std::string::npos && dot > 0) selEnd = dot;
        }
        renameInput->SetSelection(0, selEnd);
        renameInput->onEnterPressed = [this](const std::string&) {
            CommitRename();
            return true;
        };
        renameInput->onEscapePressed = [this]() {
            CancelRename();
            return true;
        };
        // Clicking anywhere else — another entry, another widget — takes the
        // focus and commits, Explorer-style. Commit drops renamingIndex before
        // tearing the editor down, so the teardown's own focus loss cannot
        // re-enter. restoreFocus=false: whatever took the focus keeps it.
        renameInput->onFocusLost = [this]() {
            if (renamingIndex >= 0) CommitRename(false);
        };
        AddChild(renameInput);
        PositionRenameInput();
        renameInput->SetFocus(true);
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::CommitRename(bool restoreFocus) {
        if (renamingIndex < 0 || renamingIndex >= (int)entries.size()) {
            renamingIndex = -1;
            DestroyRenameInput(restoreFocus);
            RunRefreshHeldForRename();
            return;
        }
        // Copies: Refresh() below rebuilds `entries`.
        const std::string oldName = entries[renamingIndex].name;
        const std::string oldPath = entries[renamingIndex].path;
        std::string newName = renameInput ? renameInput->GetText() : std::string();
        renamingIndex = -1;
        DestroyRenameInput(restoreFocus);
        // What changed in the folder while the name was typed is listed now,
        // before the rename itself: everything below works from the copies
        // above, and the entry renamed is still there by its old path.
        RunRefreshHeldForRename();
        // The field opened on the decoded spelling of a legacy-encoded name
        // (StartRename): committing that unedited is no rename either.
        if (newName.empty() || newName == oldName ||
            newName == RepairLegacyEncodedName(oldName) ||
            newName.find('/') != std::string::npos) {
            RequestRedraw();
            return;
        }
        // A remote drive: the name goes to the host, and the "does the target
        // already exist" question goes with it. Asking std::filesystem here
        // would be asking the local disk about a path on a server, and the
        // replace dialog below has nothing it could act on either.
        if (ShowingRemoteFolder()) {
            std::string error;
            if (!remoteRename) {
                ReportError(Tr("Cannot rename on this drive."));
            } else if (!remoteRename(oldPath, newName, error)) {
                ReportError(error.empty() ? Tr("Cannot rename on this drive.") : error);
            }
            RequestRedraw();
            return;
        }
        std::error_code ec;
        // Rename in place: in the file-list (search result) display the entry
        // may live outside currentPath, so target its own parent folder.
        fs::path target = PathFromUtf8(oldPath).parent_path() / newName;
        // "Already exists" must not fire when the target IS this entry: on a
        // case-insensitive filesystem (Windows, macOS) "photos" -> "Photos"
        // resolves to the same directory, and rejecting it would make a
        // case-only rename impossible.
        if (fs::exists(UltraCanvas::PathFromUtf8(target), ec) && !fs::equivalent(UltraCanvas::PathFromUtf8(oldPath), UltraCanvas::PathFromUtf8(target), ec)) {
            ShowRenameReplaceDialog(oldPath, PathToUtf8(target));
            return;
        }
        PerformRename(oldPath, PathToUtf8(target));
    }

    void UltraCanvasFilerWidget::PerformRename(const std::string& oldPath,
                                               const std::string& targetPath) {
        // A rename is refused while another program holds the file open, and
        // the entry being renamed is the one most likely to be held: it stays
        // selected for the whole time the editor is open, so a host preview
        // pane is showing it. Only a SOLE selection can be previewed, which is
        // also the only case the rename path ever produces (F2 and the rename
        // click both require one selected entry; an icon-menu rename of an
        // unselected entry leaves the selection alone), so releasing that one
        // case covers it. The selection goes back on afterwards through
        // selectAfterScanPath: the follow-up commands that need a single
        // selected entry - F2 and the Rename button above all - have to keep
        // finding one.
        const bool wasOnlySelection =
                selection.size() == 1 && selection.front() < entries.size() &&
                entries[selection.front()].path == oldPath;
        if (wasOnlySelection) DeselectPathsForModification({oldPath});

        std::error_code ec;
        // Windows refuses to rename a folder while anything holds a folder
        // inside it open - a folder watch of another display showing it, say.
        std::unique_ptr<UltraCanvasFolderWatchHold> watchHold;
        if (fs::is_directory(fs::symlink_status(UltraCanvas::PathFromUtf8(oldPath), ec)))
            watchHold = std::make_unique<UltraCanvasFolderWatchHold>(
                    std::vector<std::string>{oldPath});
        ec.clear();
        fs::rename(UltraCanvas::PathFromUtf8(oldPath), UltraCanvas::PathFromUtf8(targetPath), ec);
        if (ec) {
            ReportError(TrF("Renaming {0} failed: {1}", oldPath, ec.message()));
            // Nothing moved: the entry keeps its old name, so put the
            // selection back on it rather than leaving the user with none.
            if (wasOnlySelection) selectAfterScanPath = oldPath;
        } else {
            ThumbnailDiskCache::CarryOver(oldPath, targetPath, /*moved=*/true);
            if (wasOnlySelection) selectAfterScanPath = targetPath;
            // The rescan restores the selection by path, and the renamed
            // entry's old path is gone — without this substitution it drops
            // out and the entry ends up unselected, which silently breaks
            // every follow-up command that works on the selection (F2 and the
            // Rename button most visibly: they need a single selected entry,
            // so a second rename in a row did nothing at all). Renaming an
            // entry that was not selected still leaves the selection alone.
            renamedFromPath = oldPath;
            renamedToPath = targetPath;
        }
        // The rescan below clears renamedToPath, so decide here whether the
        // rename went through — only then was work done in the folder.
        const bool renamed = !ec;
        Refresh();
        if (renamed)
            NotifyFolderModified(PathToUtf8(PathFromUtf8(targetPath).parent_path()));
    }

    void UltraCanvasFilerWidget::ShowRenameReplaceDialog(
            const std::string& oldPath, const std::string& targetPath) {
        std::error_code ec;
        const fs::path target = PathFromUtf8(targetPath);
        const std::string newName = RepairLegacyEncodedName(PathToUtf8(target.filename()));
        const std::string oldName = RepairLegacyEncodedName(
                PathToUtf8(PathFromUtf8(oldPath).filename()));
        const bool isDir = fs::is_directory(UltraCanvas::PathFromUtf8(target), ec);

        // The two of them side by side: the entry that has the name, and the
        // entry about to take it.
        FilerEntry existing, renamed;
        if (!StatEntryForPath(targetPath, existing)) {
            existing.path = targetPath; existing.name = newName; existing.isDirectory = isDir;
        }
        if (!StatEntryForPath(oldPath, renamed)) {
            renamed.path = oldPath; renamed.name = oldName;
        }
        std::string existingNote, renamedNote;
        NewerOlderNotes(existing, renamed, existingNote, renamedNote);

        OperationDialogSpec spec;
        spec.title = Tr("Rename: the name is already taken");
        spec.type = DialogType::Warning;
        spec.question = isDir ? TrF("A folder \"{0}\" already exists in this folder.", newName)
                              : TrF("A file \"{0}\" already exists in this folder.", newName);
        spec.facts = "**" + Tr("Folder:") + "** " + FactPath(PathToUtf8(target.parent_path()));
        spec.listed = {existing, renamed};
        spec.rowLabels = {Tr("Existing"), Tr("Renamed")};
        spec.rowNotes = {existingNote, renamedNote};
        spec.listVisibleRows = 2;
        spec.note = isDir
                ? TrF("Replace deletes the existing folder and gives \"{0}\" its name. "
                      "This cannot be undone.", oldName)
                : TrF("Replace deletes the existing file and gives \"{0}\" its name. "
                      "This cannot be undone.", oldName);
        spec.buttons = {{Tr("Replace"), DialogButtonRole::DestructiveDefault},
                        {Tr("Cancel"), DialogButtonRole::Cancel}};
        spec.width = 640;
        // In the delete question's look: the renamed entry's icon beside the
        // question and the folder as breadcrumbs; what cannot be undone in
        // the danger colour's box.
        spec.noteTone = OperationNoteTone::Caution;
        BuildOperationHead(spec, &renamed, {{Tr("Folder:"), PathToUtf8(target.parent_path())}});

        auto self = this;
        const bool shown = ShowOperationDialog(spec,
                [self, oldPath, targetPath](size_t button, bool) {
                    if (button != 0) {   // keep the old name
                        self->RequestRedraw();
                        return;
                    }
                    std::error_code rec;
                    // A picture there this program drew a thumbnail of must
                    // not keep it: libvips holds what it decoded mapped, and
                    // Windows refuses to delete a mapped file.
                    UCImage::ReleaseCachedFiles();
                    RemoveFileSystemTree(PathFromUtf8(targetPath), rec);
                    if (rec) {
                        self->ReportError(TrF("Renaming could not replace {0}: {1}",
                                              targetPath, rec.message()));
                        return;
                    }
                    self->PerformRename(oldPath, targetPath);
                },
                [self]() { self->RequestRedraw(); });
        if (!shown) {   // dialogs disabled — refuse, the old fixed behavior
            ReportError(TrF("Cannot rename: \"{0}\" already exists", newName));
            RequestRedraw();
        }
    }

    void UltraCanvasFilerWidget::CancelRename(bool restoreFocus) {
        if (renamingIndex == -1 && !renameInput) return;
        CloseRenameEditor(restoreFocus);
        RunRefreshHeldForRename();
    }

    void UltraCanvasFilerWidget::CloseRenameEditor(bool restoreFocus) {
        if (renamingIndex == -1 && !renameInput) return;
        renamingIndex = -1;
        DestroyRenameInput(restoreFocus);
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::RunRefreshHeldForRename() {
        if (!refreshHeldForRename || renamingIndex >= 0) return;
        refreshHeldForRename = false;
        Refresh();
    }

    void UltraCanvasFilerWidget::FinishRename(bool commit) {
        if (renamingIndex < 0) return;
        if (commit) CommitRename();
        else CancelRename();
    }

    void UltraCanvasFilerWidget::DestroyRenameInput(bool restoreFocus) {
        if (!renameInput) return;
        auto input = renameInput;
        renameInput.reset();
        // Teardown must not fire the finish callbacks again: RemoveChild drops
        // the editor's focus, which would call onFocusLost mid-destruction.
        input->onFocusLost = nullptr;
        input->onEnterPressed = nullptr;
        input->onEscapePressed = nullptr;
        RemoveChild(input);
        // Enter / Escape end the edit with the keyboard still "in" the editor;
        // hand the focus back to the widget so list navigation carries on.
        if (restoreFocus) SetFocus(true);
    }

    Rect2Di UltraCanvasFilerWidget::RenameFieldRect(const ItemLayout& item) const {
        // The editable field sits where the item's name is shown.
        if (viewType == FilerViewType::Details || viewType == FilerViewType::List ||
            viewType == FilerViewType::BarSize) {
            int x = item.imageRect.x + item.imageRect.width + 4;
            Rect2Di field(x, item.rect.y + 1,
                          std::max(80, item.rect.width - (x - item.rect.x) - 8),
                          item.rect.height - 2);
            if (viewType == FilerViewType::Details && !detailsColumns.empty()) {
                field.width = std::max(80, detailsColumns[0].x
                                       + detailsColumns[0].width - x - 4);
            }
            return field;
        }
        // A treemap cell has no caption band below its icon — the cell IS the
        // icon rect and the name is drawn inside it, at the top — so the band
        // formula below would put the editor under the cell, off the item
        // entirely (it lands on the next cell or past the last row, which is
        // why renaming looked like it did nothing here). Put it over the name.
        if (viewType == FilerViewType::TreeMap) {
            int h = NameLineHeight() + 4;
            // Cells get arbitrarily small; keep the field usable by growing it
            // over the neighbours rather than shrinking it to a few pixels,
            // and keep it inside the viewport so it stays reachable.
            int w = std::max(80, item.rect.width - 4);
            int x = item.rect.x + 2;
            // The treemap fills the viewport exactly, so its right edge is the
            // visible one: pull a widened field back inside it.
            if (contentWidth > 0 && x + w > contentWidth - 2)
                x = std::max(0, contentWidth - 2 - w);
            return Rect2Di(x, item.rect.y + 2, w, h);
        }
        // Thumbnails: the whole (possibly multi-line) caption band; the editor
        // itself is a single line filling it.
        int capTop = item.imageRect.y + item.imageRect.height;
        return Rect2Di(item.rect.x + 2, capTop, item.rect.width - 4,
                       std::max(CaptionBandHeight(item.captionLines),
                                NameLineHeight() + 4));
    }

    void UltraCanvasFilerWidget::PositionRenameInput() {
        if (renamingIndex < 0 || !renameInput) return;
        for (const ItemLayout& it : items) {
            if (static_cast<int>(it.entryIndex) != renamingIndex) continue;
            Rect2Di field = RenameFieldRect(it);
            Rect2Df want(field.x - scrollOffsetX, field.y - scrollOffsetY,
                         field.width, field.height);
            if (renameInput->GetBounds() == want) return;
            // Keep the CSS-layout position in sync with the immediate bounds:
            // the next Arrange pass must place the editor where it is drawn.
            renameInput->layoutItem.position = CSSLayout::Position();
            renameInput->layoutItem.position->left = CSSLayout::Dimension::Px(want.x);
            renameInput->layoutItem.position->top  = CSSLayout::Dimension::Px(want.y);
            renameInput->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
            renameInput->SetElementSize(Size2Df(want.width, want.height));
            renameInput->SetBounds(want);
            return;
        }
    }

    void UltraCanvasFilerWidget::ArmPendingRenameTimer() {
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app || pendingRenameIndex < 0) {
            pendingRenameIndex = -1;
            return;
        }
        if (pendingRenameTimer != InvalidTimerId) app->StopTimer(pendingRenameTimer);
        pendingRenameTimer = app->StartTimer(kRenameClickDelayMs, false,
                                             [this](TimerId) {
            pendingRenameTimer = InvalidTimerId;
            int idx = pendingRenameIndex;
            pendingRenameIndex = -1;
            // Only rename if the entry is still the sole selection — a
            // refresh, keyboard move or programmatic change in the meantime
            // means the click no longer applies.
            if (idx >= 0 && idx < (int)entries.size() &&
                selection.size() == 1 && (int)selection.front() == idx) {
                StartRename(static_cast<size_t>(idx));
            }
        });
    }

    void UltraCanvasFilerWidget::CancelPendingRename() {
        pendingRenameIndex = -1;
        if (pendingRenameTimer == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance())
            app->StopTimer(pendingRenameTimer);
        pendingRenameTimer = InvalidTimerId;
    }

    // ===== COPY / MOVE / DELETE WORKER =====

    bool UltraCanvasFilerWidget::FileOpItemCredit::Cancelled() const {
        if (!op) return false;
        // Pause in the window holds the work here - between files, and between
        // the chunks of a big one; a cancel still gets through.
        while (op->paused.load(std::memory_order_relaxed) && !op->cancelled.load())
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return heedCancel && op->cancelled.load();
    }

    void UltraCanvasFilerWidget::FileOpItemCredit::CountItem(uint64_t bytes) {
        if (!op) return;
        ++itemsCounted;
        op->doneItems.fetch_add(1, std::memory_order_relaxed);
        CountBytes(bytes);
    }

    void UltraCanvasFilerWidget::FileOpItemCredit::CountBytes(uint64_t bytes) {
        if (!op || bytes == 0) return;
        bytesCounted += bytes;
        op->doneBytes.fetch_add(bytes, std::memory_order_relaxed);
    }

    void UltraCanvasFilerWidget::FileOpItemCredit::SetFile(const std::string& file) {
        if (!op || file.empty()) return;
        std::lock_guard<std::mutex> lk(op->mutex);
        op->currentFile = file;
    }

    void UltraCanvasFilerWidget::FileOpItemCredit::Step(uint64_t units,
                                                        const std::string& file) {
        SetFile(file);
        if (!op) return;
        done += units;
        // Without a slice (a step that only names files) or a total (a size
        // nobody counted) there is nothing to scale the bytes into: the ring
        // moves when the entry is done, in Finish.
        if (slice == 0 || total == 0) return;
        double fraction = static_cast<double>(done) / static_cast<double>(total);
        if (fraction > 1.0) fraction = 1.0;
        uint64_t want = static_cast<uint64_t>(fraction * static_cast<double>(slice));
        if (want > slice) want = slice;
        if (want <= credited) return;
        op->doneUnits.fetch_add(want - credited);
        credited = want;
    }

    void UltraCanvasFilerWidget::FileOpItemCredit::Finish() {
        // An entry handled in one go - a move that was a rename, a skip, a
        // trip to the Trash - is one item done.
        if (op && itemsCounted == 0) CountItem();
        if (!op || credited >= slice) return;
        op->doneUnits.fetch_add(slice - credited);
        credited = slice;
    }

    void UltraCanvasFilerWidget::FileOpItemCredit::Rollback() {
        if (op && (itemsCounted || bytesCounted)) {
            op->doneItems.fetch_sub(itemsCounted, std::memory_order_relaxed);
            op->doneBytes.fetch_sub(bytesCounted, std::memory_order_relaxed);
            itemsCounted = bytesCounted = 0;
        }
        if (!op || credited == 0) return;
        op->doneUnits.fetch_sub(credited);
        credited = 0;
        done = 0;
    }

    bool UltraCanvasFilerWidget::CountTree(const std::string& path, const FileOpItemCredit& credit,
                                           uint64_t& entries, uint64_t& bytes) {
        entries = 1;
        bytes = 0;
        std::error_code ec;
        const fs::path root(UltraCanvas::PathFromUtf8(path));
        const fs::file_status st = fs::status(root, ec);   // follows links, as the copy does
        if (ec) return true;
        if (!fs::is_directory(st)) {
            if (!fs::is_regular_file(st)) return true;
            const uintmax_t size = fs::file_size(root, ec);
            if (!ec) bytes = static_cast<uint64_t>(size);
            return true;
        }
        std::error_code iterEc;
        fs::recursive_directory_iterator it(root, iterEc), end;
        if (iterEc) return true;
        for (; it != end; it.increment(iterEc)) {
            if (iterEc) break;
            if (credit.Cancelled()) return false;
            ++entries;
            std::error_code fec;
            // symlink_status, because a link's target is counted where the
            // target lives - or not at all, when it leaves the tree.
            if (!fs::is_regular_file(it->symlink_status(fec)) || fec) continue;
            const uintmax_t size = it->file_size(fec);
            if (!fec) bytes += static_cast<uint64_t>(size);
        }
        return true;
    }

    uint64_t UltraCanvasFilerWidget::CountTreeBytes(const std::string& path,
                                                    const FileOpItemCredit& credit) {
        // One unit per entry on top of its bytes: a folder of ten thousand
        // empty files is real work, and a ring that stands at 0 % all through
        // it is a ring that says the operation is stuck.
        // The window's totals come from this count, which the copy makes
        // anyway: the operation's own, when it is this one entry.
        uint64_t entries = 0, bytes = 0;
        const bool whole = CountTree(path, credit, entries, bytes);
        FileOperation* op = credit.op;
        if (whole && op && credit.topLevel && op->singleEntry && !op->totalsKnown.load()) {
            op->totalItems.store(entries);
            op->totalBytes.store(bytes);
            op->totalsKnown.store(true);
        }
        return entries + bytes;
    }

    void UltraCanvasFilerWidget::CountPasteTotals(PendingPaste& pp, FileOperation* op) {
        // A move is mostly renames, each instant: walking every tree first
        // would take longer than the move. A copy of one entry counts it
        // where it copies it (CountTreeBytes).
        if (pp.totalsCounted || pp.cut || !op || op->singleEntry || op->totalsKnown.load()) return;
        pp.totalsCounted = true;
        using ItemKind = PendingPaste::ItemKind;
        uint64_t entries = 0, bytes = 0;
        FileOpItemCredit credit{.op = op};
        for (size_t i = pp.next; i < pp.sources.size(); ++i) {
            if (pp.itemKinds[i] != ItemKind::Entry) continue;
            credit.SetFile(PathToUtf8(PathFromUtf8(pp.sources[i]).filename()));
            PendingPaste::Counted c;
            if (!CountTree(pp.sources[i], credit, c.entries, c.bytes)) return;   // cancelled
            pp.counted[pp.sources[i]] = c;
            entries += c.entries;
            bytes += c.bytes;
        }
        // What is done already (a paste resumed after a dialog) is in too.
        op->totalItems.store(entries + op->doneItems.load());
        op->totalBytes.store(bytes + op->doneBytes.load());
        op->totalsKnown.store(true);
    }

    void UltraCanvasFilerWidget::DropFromPasteTotals(PendingPaste& pp, FileOperation* op,
                                                     const std::string& src) {
        if (!pp.totalsCounted || !op || !op->totalsKnown.load()) return;
        // Once per entry: the paste comes back to it after a dialog.
        PendingPaste::Counted& c = pp.counted[src];
        if (c.dropped) return;
        if (c.entries == 0) {   // an entry of a merged folder: not counted up front
            FileOpItemCredit credit{.op = op, .heedCancel = false};
            CountTree(src, credit, c.entries, c.bytes);
        }
        c.dropped = true;
        auto drop = [](std::atomic<uint64_t>& total, uint64_t n) {
            const uint64_t t = total.load();
            total.store(t > n ? t - n : 0);
        };
        drop(op->totalItems, c.entries);
        drop(op->totalBytes, c.bytes);
    }

    uint64_t UltraCanvasFilerWidget::CountTreeEntries(const std::string& path,
                                                      const FileOpItemCredit& credit) {
        std::error_code ec;
        const fs::path root = PathFromUtf8(path);
        if (!fs::is_directory(fs::symlink_status(root, ec)) || ec) return 1;
        uint64_t entries = 1;
        std::error_code iterEc;
        fs::recursive_directory_iterator it(UltraCanvas::PathFromUtf8(root), iterEc), end;
        bool cancelled = false;
        if (!iterEc) {
            for (; it != end; it.increment(iterEc)) {
                if (iterEc) break;
                if (credit.Cancelled()) { cancelled = true; break; }
                ++entries;
            }
        }
        // The delete's own count, the window's total when it is this one entry.
        FileOperation* op = credit.op;
        if (op && !cancelled && credit.topLevel && op->singleEntry && !op->totalsKnown.load()) {
            op->totalItems.store(entries);
            op->totalsKnown.store(true);
        }
        return entries;
    }

    bool UltraCanvasFilerWidget::CopyFileWithProgress(const std::string& from,
                                                      const std::string& to,
                                                      FileOpItemCredit& credit,
                                                      std::error_code& ec) {
        ec.clear();
        credit.SetFile(PathToUtf8(PathFromUtf8(from).filename()));
        std::error_code sizeEc;
        const uintmax_t size = fs::file_size(UltraCanvas::PathFromUtf8(from), sizeEc);
        const uint64_t bytes = sizeEc ? 0 : static_cast<uint64_t>(size);
        if (sizeEc || bytes <= kFileOpChunkThreshold) {
            fs::copy_file(UltraCanvas::PathFromUtf8(from), UltraCanvas::PathFromUtf8(to), fs::copy_options::overwrite_existing, ec);
            if (ec) return false;
            // The copy keeps the original's dates: copy_file leaves the creation
            // date at "now" everywhere and the modification date too off Windows.
            CopyFileTimes(from, to);
            credit.Step(1 + bytes, {});
            credit.CountItem(bytes);
            return true;
        }

        // A big file is copied in chunks so the ring moves inside it: a single
        // four-gigabyte file is the case a percentage is most wanted for, and
        // it is also the case where Cancel must not mean "wait for the file".
        std::ifstream in(UltraCanvas::PathFromUtf8(from), std::ios::binary);
        std::ofstream out(UltraCanvas::PathFromUtf8(to), std::ios::binary | std::ios::trunc);
        if (!in || !out) {
            ec = std::make_error_code(std::errc::io_error);
            return false;
        }
        std::vector<char> buffer(kFileOpChunkBytes);
        credit.Step(1, {});                     // the entry itself
        while (in.good()) {
            if (credit.Cancelled()) {
                in.close();
                out.close();
                std::error_code rm;
                fs::remove(UltraCanvas::PathFromUtf8(to), rm);             // half a file helps nobody
                return false;
            }
            in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const std::streamsize got = in.gcount();
            if (got <= 0) break;
            out.write(buffer.data(), got);
            if (!out) {
                ec = std::make_error_code(std::errc::io_error);
                return false;
            }
            credit.Step(static_cast<uint64_t>(got), {});
            credit.CountBytes(static_cast<uint64_t>(got));
        }
        const bool readFailed = in.bad();
        in.close();
        out.close();
        if (readFailed || !out) {
            ec = std::make_error_code(std::errc::io_error);
            std::error_code rm;
            fs::remove(UltraCanvas::PathFromUtf8(to), rm);
            return false;
        }
        // copy_file gives the copy the original's permissions; a chunked copy
        // has to do it itself, or the two halves of this function would
        // produce different files.
        std::error_code pec;
        const fs::file_status st = fs::status(UltraCanvas::PathFromUtf8(from), pec);
        if (!pec) fs::permissions(UltraCanvas::PathFromUtf8(to), st.permissions(),
                                  fs::perm_options::replace, pec);
        // ...and its dates, as the small-file path does.
        CopyFileTimes(from, to);
        credit.CountItem();   // its bytes were counted chunk by chunk
        return true;
    }

    bool UltraCanvasFilerWidget::CopyTreeWithProgress(const std::string& from,
                                                      const std::string& to,
                                                      FileOpItemCredit& credit,
                                                      std::error_code& ec) {
        ec.clear();
        if (credit.Cancelled()) return false;
        const fs::path source(UltraCanvas::PathFromUtf8(from));
        const fs::path target(UltraCanvas::PathFromUtf8(to));
        // status(), not symlink_status(): this replaces a
        // std::filesystem::copy(..., recursive) call, which follows symlinks,
        // and a copy that suddenly stopped following them would be a silent
        // change of what lands in the destination.
        const fs::file_status st = fs::status(UltraCanvas::PathFromUtf8(source), ec);
        if (ec) return false;

        if (fs::is_directory(st)) {
            fs::create_directories(UltraCanvas::PathFromUtf8(target), ec);
            if (ec) return false;
            credit.Step(1, PathToUtf8(source.filename()));
            credit.CountItem();
            std::error_code iterEc;
            fs::directory_iterator it(UltraCanvas::PathFromUtf8(source), iterEc), end;
            if (iterEc) { ec = iterEc; return false; }
            for (; it != end; it.increment(iterEc)) {
                if (iterEc) { ec = iterEc; return false; }
                if (credit.Cancelled()) return false;
                if (!CopyTreeWithProgress(PathToUtf8(it->path()),
                                          PathToUtf8(target / it->path().filename()),
                                          credit, ec))
                    return false;
            }
            // The folder's own permissions go on last: a read-only source
            // folder would otherwise refuse the children being written into
            // the copy of it.
            std::error_code pec;
            fs::permissions(target, st.permissions(),
                            fs::perm_options::replace, pec);
            // Its dates last of all: writing the children into the copy just
            // made its modification date "now".
            CopyFileTimes(from, to);
            return true;
        }
        if (fs::is_regular_file(st))
            return CopyFileWithProgress(from, to, credit, ec);
        // Anything else - a device node, a socket, a link the library has its
        // own idea about: hand it to the library, which knows what it can do.
        fs::copy(UltraCanvas::PathFromUtf8(source), UltraCanvas::PathFromUtf8(target), fs::copy_options::recursive, ec);
        if (ec) return false;
        credit.Step(1, PathToUtf8(source.filename()));
        credit.CountItem();
        return true;
    }

    bool UltraCanvasFilerWidget::RemoveTreeWithProgress(const std::string& path,
                                                        FileOpItemCredit& credit,
                                                        std::error_code& ec,
                                                        std::string* failedPath,
                                                        FileRemovalProblem* problem) {
        FileRemovalProblem why = FileRemovalProblem::NoProblem;
        bool removed = RemoveTreeLevel(path, credit, ec, failedPath, why);
        if (!removed && why == FileRemovalProblem::InUse && !credit.Cancelled()) {
            // The program holding it may be this one. libvips keeps the
            // pictures it decoded - every thumbnail and folder preview drawn
            // of the folder being deleted - mapped into this process, and
            // Windows refuses to delete a mapped file to everybody, an
            // administrator included. Let go of them, give a decode still
            // running on a thumbnail worker a moment to finish, and go on
            // from where the first attempt stopped.
            UCImage::ReleaseCachedFiles();
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            ec.clear();
            if (failedPath) failedPath->clear();
            why = FileRemovalProblem::NoProblem;
            removed = RemoveTreeLevel(path, credit, ec, failedPath, why);
        }
        if (problem) *problem = removed ? FileRemovalProblem::NoProblem : why;
        return removed;
    }

    bool UltraCanvasFilerWidget::RemoveTreeLevel(const std::string& path,
                                                 FileOpItemCredit& credit,
                                                 std::error_code& ec,
                                                 std::string* failedPath,
                                                 FileRemovalProblem& problem) {
        ec.clear();
        if (credit.Cancelled()) return false;
        const fs::path victim = PathFromUtf8(path);
        // Whatever fails below is about this entry unless a deeper call
        // already named a deeper one.
        auto failedHere = [&](FileRemovalProblem why) {
            if (failedPath && failedPath->empty()) *failedPath = path;
            problem = why;
            return false;
        };
        // symlink_status: a link is removed as the link it is and never
        // followed - std::filesystem::remove_all's rule, and the one that
        // keeps a link into somebody's home folder from taking the home
        // folder with it.
        std::error_code statEc;
        const fs::file_status st = fs::symlink_status(UltraCanvas::PathFromUtf8(victim), statEc);
        // Nothing there is not a failure: std::filesystem::remove_all says as
        // much by answering 0 for a path that is not there, and a delete whose
        // entry vanished under it (a folder watcher, another program) must not
        // stop the queue with a dialog about it.
        if (st.type() == fs::file_type::not_found) return true;
        if (statEc) {
            // Windows keeps listing an entry that was deleted while a
            // program still holds it (a scanner, the indexer), and answers
            // "access denied" to every look at it until that program lets
            // go. It is gone as far as this delete is concerned.
            if (FileSystemEntryIsDeletePending(victim)) return true;
            ec = statEc;
            return failedHere(ClassifyFileRemovalError(ec));
        }
        if (fs::is_directory(st)) {
            // Reading a directory while unlinking out of it may skip entries
            // (POSIX leaves it unspecified), so the pass is repeated until it
            // finds nothing it has not handled. A name already handled is
            // not handled twice: Windows lists an entry removed while a
            // program holds it until that program lets go, and that is not
            // work left. The repeat costs one readdir per folder and buys a
            // delete that cannot silently leave files.
            std::set<fs::path::string_type> handled;
            for (int pass = 0; pass < 8; ++pass) {
                bool sawEntry = false;
                std::error_code iterEc;
                fs::directory_iterator it(victim, iterEc), end;
                if (iterEc) {
                    if (FileSystemEntryIsDeletePending(victim)) return true;
                    ec = iterEc;
                    return failedHere(ClassifyFileRemovalError(ec));
                }
                for (; it != end; it.increment(iterEc)) {
                    if (iterEc) { ec = iterEc; return failedHere(ClassifyFileRemovalError(ec)); }
                    if (credit.Cancelled()) return false;
                    if (!handled.insert(it->path().filename().native()).second) continue;
                    sawEntry = true;
                    if (!RemoveTreeLevel(PathToUtf8(it->path()), credit, ec,
                                         failedPath, problem))
                        return false;
                }
                if (iterEc) { ec = iterEc; return failedHere(ClassifyFileRemovalError(ec)); }
                if (!sawEntry) break;
            }
        }
        // One entry, through RemoveFileSystemEntry: a read-only file or
        // folder is lifted first (Windows refuses either with the "access
        // denied" a real permission problem gives, and Explorer lifts both
        // without asking), a folder whose last entries are still held is
        // waited for briefly, and a failure comes back saying whether it is
        // in use or not permitted.
        FileRemovalProblem why = FileRemovalProblem::NoProblem;
        if (!RemoveFileSystemEntry(victim, ec, &why)) return failedHere(why);
        credit.Step(1, PathToUtf8(victim.filename()));
        credit.CountItem();
        return true;
    }

    std::string UltraCanvasFilerWidget::FileOperationCaption(
            const std::string& verb, size_t itemCount,
            const std::string& firstName, const std::string& target) {
        std::string caption = verb + " ";
        caption += (itemCount == 1 && !firstName.empty())
                ? "\"" + firstName + "\""
                : std::to_string(itemCount) + " items";
        if (!target.empty()) caption += " to \"" + target + "\"";
        return caption;
    }

    void UltraCanvasFilerWidget::BeginFileOperation(const std::string& title,
                                                    const std::string& caption,
                                                    size_t itemCount) {
        if (fileOp) return;   // one operation at a time; the callers check too
        fileOp = std::make_unique<FileOperation>();
        fileOp->title = title;
        fileOp->caption = caption;
        fileOp->started = std::chrono::steady_clock::now();
        fileOp->totalUnits.store(std::max<uint64_t>(1, itemCount) * kFileOpItemUnits);
        // Until the progress window is due the pointer says something is
        // going on - a stalled network volume is not two seconds of nothing.
        // Shown at once, held until the window opens or the operation ends.
        if (auto* win = GetWindow())
            win->ShowBusyPointer(0, static_cast<int>(progressWindowDelayMs) + 1000);
        if (auto* app = UltraCanvasApplication::GetInstance())
            fileOp->timer = app->StartTimer(kFileOpPollIntervalMs, true,
                                            [this](TimerId) { PollFileOperation(); });
    }

    bool UltraCanvasFilerWidget::FileOperationBusy() const {
        return fileOp && fileOp->running.load();
    }

    void UltraCanvasFilerWidget::RunFileOperationStretch(
            std::function<void()> work, std::function<void()> onDone) {
        if (!work) return;
        // No session, or no application timer to collect a worker with (a
        // headless host, a test): the queue runs on the calling thread, the
        // way it did before there was a progress window at all. Queued rather
        // than nested, so a paste that opens a dialog per entry does not
        // recurse once per entry.
        if (!fileOp || fileOp->timer == InvalidTimerId) {
            if (fileOp) {
                fileOp->syncWork = std::move(work);
                fileOp->syncDone = std::move(onDone);
                if (fileOp->syncActive) return;
                fileOp->syncActive = true;
                while (fileOp && fileOp->syncWork) {
                    std::function<void()> queuedWork, queuedDone;
                    queuedWork.swap(fileOp->syncWork);
                    queuedDone.swap(fileOp->syncDone);
                    queuedWork();
                    FlushFileOperationErrors();
                    if (queuedDone) queuedDone();
                }
                if (fileOp) fileOp->syncActive = false;
                return;
            }
            work();
            if (onDone) onDone();
            return;
        }
        FileOperation* op = fileOp.get();
        if (op->running.load()) return;   // the worker already has the queue
        op->onStretchDone = std::move(onDone);
        op->finished.store(false);
        op->running.store(true);
        op->worker = StartWorkerThread([op, work = std::move(work)]() {
            RunGuarded("file operation", op->caption, work);
            op->finished.store(true);
        });
    }

    void UltraCanvasFilerWidget::PollFileOperation() {
        if (!fileOp) return;
        FileOperation* op = fileOp.get();
        const bool stretchEnded = op->running.load() && op->finished.load();

        if (!stretchEnded && op->running.load() && !op->dialogDue &&
            !op->cancelled.load() && !op->background) {
            const auto elapsed = std::chrono::steady_clock::now() - op->started;
            if (elapsed >= std::chrono::milliseconds(progressWindowDelayMs)) {
                op->dialogDue = true;
                // The window takes over from the busy pointer.
                if (auto* win = GetWindow()) win->HideBusyPointer();
                // The window is measured from the start of the whole
                // operation, not of this stretch: a paste that spent the first
                // two seconds in a conflict dialog does not start the wait
                // again for every entry after it.
                ProgressDialogOptions options;
                options.from = op->routeFrom;
                options.to = op->routeTo;
                options.figures = true;
                options.items = true;
                options.bytes = op->countsBytes;
                options.onPause = [this](bool paused) { if (fileOp) fileOp->paused.store(paused); };
                options.startPaused = op->paused.load();   // paused, then sent to the background
                // "Run in background" only where the host can show the
                // progress somewhere else.
                if (onBackgroundProgress)
                    options.onBackground = [this]() {
                        if (!fileOp) return;
                        fileOp->background = true;
                        fileOp->dialog.reset();   // closed by the window itself
                    };
                op->dialog = UltraCanvasProgressDialog::Show(
                        GetWindow(), op->title, op->caption,
                        [this]() { if (fileOp) fileOp->cancelled.store(true); },
                        options);
            }
        }
        if (op->dialog && !stretchEnded) {
            // The figures first: the ring's reading below is what takes the
            // sample speed and time left are worked out from.
            ProgressFigures figures;
            figures.doneItems = op->doneItems.load(std::memory_order_relaxed);
            figures.doneBytes = op->doneBytes.load(std::memory_order_relaxed);
            if (op->totalsKnown.load()) {
                figures.totalItems = op->totalItems.load();
                figures.totalBytes = op->totalBytes.load();
            }
            op->dialog->SetFigures(figures);
            const uint64_t total = op->totalUnits.load();
            const uint64_t done = op->doneUnits.load();
            op->dialog->SetProgress(total > 0
                    ? std::min(1.0, static_cast<double>(done) /
                                    static_cast<double>(total))
                    : -1.0);
            std::string file;
            {
                std::lock_guard<std::mutex> lk(op->mutex);
                file = op->currentFile;
            }
            op->dialog->SetDetail(file);
        } else if (op->background && !stretchEnded && op->running.load()) {
            // In the background: the same numbers to the host's status bar.
            ProgressFigures figures;
            figures.doneItems = op->doneItems.load(std::memory_order_relaxed);
            figures.doneBytes = op->doneBytes.load(std::memory_order_relaxed);
            if (op->totalsKnown.load()) {
                figures.totalItems = op->totalItems.load();
                figures.totalBytes = op->totalBytes.load();
            }
            const uint64_t total = op->totalUnits.load();
            const uint64_t done = op->doneUnits.load();
            std::string file;
            {
                std::lock_guard<std::mutex> lk(op->mutex);
                file = op->currentFile;
            }
            ReportBackgroundProgress(true, op->title, op->routeFrom, op->routeTo,
                    total > 0 ? std::min(1.0, static_cast<double>(done) /
                                              static_cast<double>(total))
                              : -1.0,
                    file, figures, op->paused.load());
        }
        if (!stretchEnded) return;

        // The stretch is over. Collect the worker and take the window down:
        // what comes next is either a dialog of its own - two modal windows
        // at once is nobody's idea of a file manager - or the end of the
        // operation. A next stretch reopens it on the following tick, without
        // a second two-second wait.
        op->running.store(false);
        op->finished.store(false);
        if (op->worker.joinable()) op->worker.join();
        if (op->dialog) { op->dialog->Close(); op->dialog.reset(); }
        if (!op->background) op->paused.store(false);   // a new window starts running
        op->dialogDue = false;   // the next stretch may open its own window
        FlushFileOperationErrors();
        std::function<void()> stretchDone;
        stretchDone.swap(op->onStretchDone);
        if (stretchDone) stretchDone();   // may end the operation: `op` is gone
    }

    void UltraCanvasFilerWidget::FlushFileOperationErrors() {
        if (!fileOp) return;
        std::vector<std::string> errors;
        {
            std::lock_guard<std::mutex> lk(fileOp->mutex);
            errors.swap(fileOp->deferredErrors);
        }
        for (const std::string& message : errors) ReportError(message);
    }

    void UltraCanvasFilerWidget::EndFileOperation() {
        if (!fileOp) return;
        FileOperation* op = fileOp.get();
        // A worker still on the queue (the widget is going away, or the queue
        // was cancelled from a dialog) is told to stop and then waited for:
        // it walks widget state, so it must not outlive it.
        op->cancelled.store(true);
        if (op->timer != InvalidTimerId) {
            if (auto* app = UltraCanvasApplication::GetInstance())
                app->StopTimer(op->timer);
            op->timer = InvalidTimerId;
        }
        if (op->worker.joinable()) op->worker.join();
        if (op->dialog) { op->dialog->Close(); op->dialog.reset(); }
        if (auto* win = GetWindow()) win->HideBusyPointer();
        const bool wasBackground = op->background;
        FlushFileOperationErrors();
        fileOp.reset();
        if (wasBackground) ReportBackgroundProgress(false, {}, {}, {}, -1.0, {}, {}, false);
    }

    void UltraCanvasFilerWidget::ReportBackgroundProgress(
            bool active, const std::string& title, const std::string& from,
            const std::string& to, double fraction, const std::string& file,
            const ProgressFigures& figures, bool paused) {
        if (!onBackgroundProgress) return;
        FilerBackgroundProgress progress;
        progress.active = active;
        progress.title = title;
        progress.from = from;
        progress.to = to;
        progress.fraction = fraction;
        progress.currentFile = file;
        progress.figures = figures;
        progress.paused = paused;
        onBackgroundProgress(progress);
    }

    bool UltraCanvasFilerWidget::HasBackgroundOperation() const {
        return (fileOp && fileOp->background) || (archiveJob && archiveJob->background);
    }

    void UltraCanvasFilerWidget::BringOperationToFront() {
        if (fileOp && fileOp->background) {
            // The window opens on the next tick, with no wait: the operation
            // is long past its first two seconds.
            fileOp->background = false;
            fileOp->dialogDue = false;
            ReportBackgroundProgress(false, {}, {}, {}, -1.0, {}, {}, false);
            return;
        }
        if (archiveJob && archiveJob->background) {
            archiveJob->background = false;
            archiveJobsInBackground = false;
            OpenArchiveJobDialog(archiveJob.get());
            ReportBackgroundProgress(false, {}, {}, {}, -1.0, {}, {}, false);
        }
    }

    // ===== ARCHIVE WORKER =====

    void UltraCanvasFilerWidget::StartArchiveJob(
            const std::string& title, const std::string& caption,
            const std::string& destination, bool packing,
            std::function<bool(const ArchiveProgressReporter&)> work,
            std::function<void(bool ok, bool cancelled)> onFinished) {
        StartArchiveJob(title, caption, destination, packing, std::move(work),
                        std::move(onFinished), ArchiveJobLook());
    }

    void UltraCanvasFilerWidget::StartArchiveJob(
            const std::string& title, const std::string& caption,
            const std::string& destination, bool packing,
            std::function<bool(const ArchiveProgressReporter&)> work,
            std::function<void(bool ok, bool cancelled)> onFinished,
            const ArchiveJobLook& look) {
        if (archiveJob) return;   // one at a time

        archiveJob = std::make_unique<ArchiveJob>();
        ArchiveJob* job = archiveJob.get();
        job->destination = destination;
        job->packing = packing;
        job->onFinished = std::move(onFinished);
        job->title = title;
        job->caption = caption;
        job->routeFrom = look.from;
        job->routeTo = look.to;
        job->showFigures = look.figures;
        job->pausable = look.pausable;

        // A job queued behind one sent to the background (the next archive of
        // an extract) starts there too.
        if (archiveJobsInBackground && onBackgroundProgress) job->background = true;
        else OpenArchiveJobDialog(job);

        // The reporter is the worker's only way to talk to the UI: it stores
        // numbers the poll timer reads, and answers whether to keep going.
        ArchiveProgressReporter report =
                [job](uint64_t done, uint64_t total, const std::string& file) {
            // Pause holds the packer / unpacker here, between its blocks.
            while (job->paused.load(std::memory_order_relaxed) && !job->cancelRequested.load())
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            job->doneBytes.store(done);
            job->totalBytes.store(total);
            if (!file.empty()) {
                std::lock_guard<std::mutex> lk(job->fileMutex);
                job->currentFile = file;
            }
            return !job->cancelRequested.load();
        };

        job->worker = StartWorkerThread([job, work = std::move(work), report]() {
            bool ok = false;
            try {
                ok = work(report);
            } catch (...) {
                ok = false;      // a throwing backend must not take the app down
            }
            job->succeeded.store(ok);
            job->finished.store(true);
        });

        if (auto* app = UltraCanvasApplication::GetInstance()) {
            job->timer = app->StartTimer(kArchivePollIntervalMs, true,
                                         [this](TimerId) { PollArchiveJob(); });
        }
    }

    void UltraCanvasFilerWidget::OpenArchiveJobDialog(ArchiveJob* job) {
        // The window is optional: without it (dialogs disabled, no parent) the
        // work still runs, it just runs unannounced.
        // No severity badge on the pack / unpack window: the progress ring is
        // its graphic, and the icon column would push the ring off centre.
        ProgressDialogOptions options;
        options.from = job->routeFrom;
        options.to = job->routeTo;
        options.figures = job->showFigures;
        options.bytes = job->showFigures;   // archives report bytes, not items
        if (job->pausable)
            options.onPause = [job](bool paused) { job->paused.store(paused); };
        options.startPaused = job->paused.load();
        if (onBackgroundProgress)
            options.onBackground = [this]() {
                if (!archiveJob) return;
                archiveJob->background = true;
                archiveJob->dialog.reset();   // closed by the window itself
                archiveJobsInBackground = true;
            };
        job->dialog = UltraCanvasProgressDialog::Show(
                GetWindow(), job->title, job->caption,
                [this]() { if (archiveJob) archiveJob->cancelRequested.store(true); },
                options);
    }

    void UltraCanvasFilerWidget::PollArchiveJob() {
        if (!archiveJob) return;
        ArchiveJob* job = archiveJob.get();

        if (job->dialog) {
            const uint64_t total = job->totalBytes.load();
            const uint64_t done = job->doneBytes.load();
            ProgressFigures figures;   // before the ring's reading, which takes the sample
            figures.doneBytes = done;
            figures.totalBytes = total;
            job->dialog->SetFigures(figures);
            // An unknown total (a backend that only names files) shows the busy
            // ring rather than a percentage invented from nothing.
            job->dialog->SetProgress(total > 0
                    ? static_cast<double>(done) / static_cast<double>(total)
                    : -1.0);
            std::string file;
            {
                std::lock_guard<std::mutex> lk(job->fileMutex);
                file = job->currentFile;
            }
            job->dialog->SetDetail(PathToUtf8(PathFromUtf8(file).filename()));
        } else if (job->background && !job->finished.load()) {
            const uint64_t total = job->totalBytes.load();
            const uint64_t done = job->doneBytes.load();
            ProgressFigures figures;
            figures.doneBytes = done;
            figures.totalBytes = total;
            std::string file;
            {
                std::lock_guard<std::mutex> lk(job->fileMutex);
                file = job->currentFile;
            }
            ReportBackgroundProgress(true, job->title, job->routeFrom, job->routeTo,
                    total > 0 ? static_cast<double>(done) / static_cast<double>(total) : -1.0,
                    PathToUtf8(PathFromUtf8(file).filename()), figures, job->paused.load());
        }
        if (job->finished.load()) FinishArchiveJob();
    }

    void UltraCanvasFilerWidget::FinishArchiveJob() {
        if (!archiveJob) return;
        // Move the job out first: onFinished may start the next one (the
        // extract queue does exactly that).
        std::unique_ptr<ArchiveJob> job = std::move(archiveJob);
        if (job->timer != InvalidTimerId) {
            if (auto* app = UltraCanvasApplication::GetInstance())
                app->StopTimer(job->timer);
            job->timer = InvalidTimerId;
        }
        if (job->worker.joinable()) job->worker.join();
        if (job->dialog) { job->dialog->Close(); job->dialog.reset(); }

        const bool cancelled = job->cancelRequested.load();
        const bool ok = job->succeeded.load() && !cancelled;
        // A cancelled pack leaves a half-written archive behind; nobody wants
        // that in the folder listing. A cancelled extraction keeps what it
        // already wrote - those are real files the user may still want.
        if (cancelled && job->packing && !job->destination.empty()) {
            std::error_code ec;
            fs::remove(PathFromUtf8(job->destination), ec);
        }
        if (job->onFinished) job->onFinished(ok, cancelled);
        // The queue is through (no next job started): the status bar lets go,
        // and the next archive job opens its window again.
        if (!archiveJob) {
            archiveJobsInBackground = false;
            if (job->background) ReportBackgroundProgress(false, {}, {}, {}, -1.0, {}, {}, false);
        }
    }

    namespace {
        // The TAR formats of Compress: a plain .tar and every .tar.<filter>.
        bool IsTarExtension(const std::string& extension) {
            return extension == "tar" || extension.rfind("tar.", 0) == 0;
        }

        // The level FilerTarSettings gives the compressor of `extension`,
        // clamped to that compressor's range; -1 for a plain .tar.
        int TarCompressorLevel(const std::string& extension,
                               const FilerTarSettings& tar) {
            using T = FilerTarSettings;
            if (extension == "tar.gz")  return std::clamp(tar.gzipLevel, 1, T::kMaxGzipLevel);
            if (extension == "tar.bz2") return std::clamp(tar.bzip2Level, 1, T::kMaxBzip2Level);
            if (extension == "tar.xz")  return std::clamp(tar.xzLevel, 0, T::kMaxXzLevel);
            if (extension == "tar.zst") return std::clamp(tar.zstdLevel, 1, T::kMaxZstdLevel);
            return -1;
        }

        int TarThreads(const FilerTarSettings& tar) {
            return std::clamp(tar.threads, 0, FilerTarSettings::kMaxThreads);
        }

#ifdef ULTRACANVAS_HAS_VIRTUALFS
        // What CreateArchive is handed for an archive of `extension`: the TAR
        // settings for a TAR; for ZIP and 7-Zip the library defaults, storing
        // what a link points to, as zip -r and 7z a do.
        UCVFSCompressionOptions CompressOptionsFor(const std::string& extension,
                                                   const FilerTarSettings& tar) {
            UCVFSCompressionOptions options = UCVFSCompressionOptions::Default();
            UCVFSArchiveWriteOptions& write = options.archive;
            if (!IsTarExtension(extension)) {
                write.storeSymlinks = false;
                return options;
            }
            write.filterLevel = TarCompressorLevel(extension, tar);
            write.threads = TarThreads(tar);
            write.zstdLongWindowLog = (extension == "tar.zst" && tar.zstdLongMode) ? 27 : 0;
            switch (tar.headerFormat) {
                case FilerTarHeaderFormat::Pax:   write.tarFormat = UCVFSTarFormat::Pax;   break;
                case FilerTarHeaderFormat::Gnu:   write.tarFormat = UCVFSTarFormat::Gnu;   break;
                case FilerTarHeaderFormat::Ustar: write.tarFormat = UCVFSTarFormat::Ustar; break;
            }
            write.keepTimestamps = tar.keepTimestamps;
            write.keepPermissions = tar.keepPermissions;
            write.keepOwner = tar.keepOwner;
            write.storeSymlinks = tar.storeSymlinks;
            write.excludePatterns = tar.excludePatterns;
            return options;
        }
#endif
    }

    std::string UltraCanvasFilerWidget::NewDocumentIconPath(const FilerNewDocumentType& type) {
        std::string ext = type.extension;
        if (!ext.empty() && ext.front() == '.') ext.erase(0, 1);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        // By the kind of file the extension makes, not by the one: a host's
        // "Markdown" (md) is a text page as "Text" (txt) is.
        static const std::pair<const char*, const char*> kIcons[] = {
            {"txt", "file-text.svg"}, {"md", "file-text.svg"}, {"csv", "file-spreadsheet.svg"},
            {"odt", "file-document.svg"}, {"docx", "file-document.svg"}, {"doc", "file-document.svg"},
            {"rtf", "file-document.svg"}, {"html", "file-document.svg"},
            {"ods", "file-spreadsheet.svg"}, {"xlsx", "file-spreadsheet.svg"}, {"xls", "file-spreadsheet.svg"},
            {"png", "image.svg"}, {"jpg", "image.svg"}, {"jpeg", "image.svg"}, {"bmp", "image.svg"},
            {"webp", "image.svg"}, {"gif", "image.svg"},
            {"svg", "vector.svg"}, {"xar", "vector.svg"},
            {"wav", "audio.svg"}, {"mp3", "audio.svg"}, {"ogg", "audio.svg"}, {"flac", "audio.svg"},
            {"mp4", "video.svg"}, {"webm", "video.svg"}, {"mkv", "video.svg"}, {"mov", "video.svg"},
        };
        for (const auto& [e, icon] : kIcons)
            if (ext == e) return MenuIconPath(icon);
        return MenuIconPath("file.svg");
    }

    std::string UltraCanvasFilerWidget::NewFolderIconPath() {
        return MenuIconPath("folder.svg");
    }

    std::string UltraCanvasFilerWidget::DescribeCompressParameters(
            const std::string& extension, const FilerTarSettings& tar) {
        // ZIP and 7-Zip pack at libarchive's defaults.
        if (extension == "zip")
            return "zip -r -6 <files>   (Deflate, level 6)\n"
                   "Each file: own modification time, own permissions; "
                   "links as the files they point to";
        if (extension == "7z")
            return "7z a -m0=LZMA -mx=6 <files>   (LZMA, level 6)\n"
                   "Each file: own modification time; "
                   "links as the files they point to";
        if (!IsTarExtension(extension)) return std::string();

        std::string command = "tar";
        switch (tar.headerFormat) {
            case FilerTarHeaderFormat::Pax:   command += " --format=pax";   break;
            case FilerTarHeaderFormat::Gnu:   command += " --format=gnu";   break;
            case FilerTarHeaderFormat::Ustar: command += " --format=ustar"; break;
        }
        if (!tar.storeSymlinks) command += " -h";
        if (!tar.keepOwner) command += " --owner=0 --group=0 --numeric-owner";
        if (!tar.keepTimestamps) command += " --mtime=now";
        for (const std::string& pattern : tar.excludePatterns)
            if (!pattern.empty()) command += " --exclude='" + pattern + "'";

        const int level = TarCompressorLevel(extension, tar);
        const std::string threads = " -T" + std::to_string(TarThreads(tar));
        std::string compressor;
        if (extension == "tar.gz")  compressor = "gzip -" + std::to_string(level);
        if (extension == "tar.bz2") compressor = "bzip2 -" + std::to_string(level);
        if (extension == "tar.xz")  compressor = "xz -" + std::to_string(level) + threads;
        if (extension == "tar.zst")
            compressor = "zstd -" + std::to_string(level) + threads +
                         (tar.zstdLongMode ? " --long=27" : "");
        if (compressor.empty())
            command += " -cf archive." + extension + " <files>";
        else
            command += " -cf - <files> | " + compressor;

        std::string kept = "Each file: ";
        kept += tar.keepTimestamps ? "own modification time" : "the packing time";
        kept += tar.keepPermissions ? ", own permissions" : ", permissions 0644 (folders 0755)";
        kept += tar.keepOwner ? ", owner and group" : ", no owner";
        kept += tar.storeSymlinks ? "; links as links" : "; links as the files they point to";
        return command + "\n" + kept;
    }

    void UltraCanvasFilerWidget::CompressSelection(const std::string& extension) {
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        std::vector<FilerEntry> targets = SelectionOrAll();
        if (targets.empty()) return;
        std::vector<std::string> paths;
        for (const FilerEntry& e : targets) paths.push_back(e.path);
        std::string base = (targets.size() == 1)
                ? ArchiveBaseNameOf(targets[0].name, targets[0].isDirectory)
                : PathToUtf8(PathFromUtf8(currentPath).filename());
        if (base.empty()) base = TrC("file name", "archive");
        // The extension drives the archive format chosen by the VirtualFS bridge.
        std::string ext = extension.empty() ? std::string("zip") : extension;
        if (!ext.empty() && ext.front() == '.') ext.erase(ext.begin());
        std::string dest = UniqueChildPath(base + "." + ext);
        if (archiveJob) return;   // one pack / unpack at a time
        // Initialize on the UI thread: the worker must not be the first caller
        // to build the VirtualFS provider registry.
        UCVFSBridge::Initialize();
        const std::string archiveName = PathToUtf8(PathFromUtf8(dest).filename());
        const UCVFSCompressionOptions options = CompressOptionsFor(ext, tarSettings);
        StartArchiveJob(Tr("Compressing"), TrF("Creating \"{0}\"", archiveName),
                        dest, /*packing=*/true,
                        [dest, paths, options](const ArchiveProgressReporter& report) {
            return UCVFSBridge::CreateArchive(dest, paths, options,
                    [&report](uint64_t done, uint64_t total,
                              const std::string& file) {
                return report(done, total, file);
            });
        },
                        [this, dest](bool ok, bool cancelled) {
            if (!ok && !cancelled) ReportError(TrF("Compressing into {0} failed", dest));
            Refresh();
            if (ok) NotifyFolderModified(PathToUtf8(PathFromUtf8(dest).parent_path()));
        },
                        ArchiveJobLook{.from = paths.size() == 1 ? PathToUtf8(PathFromUtf8(paths.front()).filename())
                                                          : TrN("{n} item", "{n} items", static_cast<long long>(paths.size())),
                                       .to = archiveName});
#else
        (void)extension;
        ReportError(Tr("Compressing needs the VirtualFS module, which this program was built without."));
#endif
    }

    int UltraCanvasFilerWidget::DecideExistingFile(int choice, const std::string& destPath,
                                                   uint64_t entrySize, int64_t entryModifiedTime,
                                                   std::string& writeAs, std::string& whyKept) {
        if (choice == ExtractReplaceAlways) return 0;
        const fs::path dest = PathFromUtf8(destPath);
        std::error_code sizeEc, timeEc;
        const uint64_t destSize = fs::file_size(dest, sizeEc);
        const fs::file_time_type written = fs::last_write_time(dest, timeEc);
        // The file's time as seconds since the epoch, by the offset between
        // the two clocks now: within a second or so, and the comparison
        // allows two (a ZIP keeps times to two seconds).
        int64_t destTime = 0;
        if (!timeEc) {
            using namespace std::chrono;
            const auto asSystem = time_point_cast<system_clock::duration>(
                    written - fs::file_time_type::clock::now() + system_clock::now());
            destTime = static_cast<int64_t>(system_clock::to_time_t(asSystem));
        }
        constexpr int64_t kSlack = 2;
        const bool timesKnown = !timeEc && entryModifiedTime != 0;
        const bool newer = timesKnown && entryModifiedTime > destTime + kSlack;
        const bool older = timesKnown && entryModifiedTime < destTime - kSlack;
        const bool identical = !sizeEc && destSize == entrySize && timesKnown && !newer && !older;
        switch (choice) {
            case ExtractReplaceIfNewer:
                if (newer) return 0;
                whyKept = Tr("Kept: the existing file is not older");
                return 1;
            case ExtractReplaceIfOlder:
                if (older) return 0;
                whyKept = Tr("Kept: the existing file is not newer");
                return 1;
            case ExtractReplaceIfLarger:
                if (!sizeEc && entrySize > destSize) return 0;
                whyKept = Tr("Kept: the existing file is not smaller");
                return 1;
            case ExtractReplaceIfDifferent:
                if (!identical) return 0;
                whyKept = Tr("Kept: same size and date");
                return 1;
            case ExtractKeepBothUnlessIdentical:
                if (!identical) {
                    writeAs = UniquePathIn(PathToUtf8(dest.parent_path()), PathToUtf8(dest.filename()));
                    return 2;
                }
                whyKept = Tr("An identical file exists already");
                return 1;
            default:
                return 0;
        }
    }

    std::string UltraCanvasFilerWidget::ExtractDestinationFor(const FilerEntry& archive) const {
        if (pendingExtract && !pendingExtract->targetFolder.empty())
            return pendingExtract->targetFolder;
        return PathToUtf8(PathFromUtf8(currentPath) / PathFromUtf8(archive.name).stem());
    }

    void UltraCanvasFilerWidget::ExtractSelection() {
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        if (pendingExtract) return;   // one extract (and its dialog) at a time
        std::vector<FilerEntry> archives;
        for (const FilerEntry& e : GetSelectedEntries())
            if (e.isArchive) archives.push_back(e);
        if (archives.empty()) return;
        pendingExtract = std::make_unique<PendingExtract>();
        pendingExtract->archives = std::move(archives);
        ContinuePendingExtract();
#else
        ReportError(Tr("Extracting needs the VirtualFS module, which this program was built without."));
#endif
    }

#ifdef ULTRACANVAS_HAS_VIRTUALFS
    void UltraCanvasFilerWidget::ContinuePendingExtract() {
        std::error_code ec;
        while (pendingExtract &&
               pendingExtract->next < pendingExtract->archives.size()) {
            PendingExtract& pe = *pendingExtract;
            const FilerEntry& e = pe.archives[pe.next];
            const std::string destDir = ExtractDestinationFor(e);
            if (fs::exists(UltraCanvas::PathFromUtf8(destDir), ec) && !pe.applyToAll) {
                ShowExtractConflictDialog(e);
                return;
            }
            if (!ExtractCurrentAndAdvance(fs::exists(UltraCanvas::PathFromUtf8(destDir), ec)
                                                  ? pe.action
                                                  : PasteConflictAction::KeepBoth))
                return;   // running on the archive worker; it resumes the queue
        }
        FinishPendingExtract();
    }

    void UltraCanvasFilerWidget::FinishPendingExtract() {
        if (!pendingExtract) return;
        const bool changed = pendingExtract->changed;
        const std::vector<SkippedItem> kept = std::move(pendingExtract->kept);
        const std::string target = pendingExtract->targetFolder;
        pendingExtract.reset();
        if (changed) {
            Refresh();
            // The Extract dialog's folder can sit where its icon was
            // dropped, not in the folder shown.
            if (!target.empty()) NotifyFolderModified(PathToUtf8(PathFromUtf8(target).parent_path()));
            else                 NotifyFolderModified();
        }
        // The files "Extract into existing" left as they were, by the
        // options' choice: listed with why, the way a copy lists what it
        // skipped. Nothing to copy again - the archive is still there.
        if (!kept.empty())
            ShowOperationSummary(Tr("Extract finished"),
                                 TrF("Existing files kept: {0}", kept.size()), kept,
                                 {}, std::string(), nullptr);
    }

    bool UltraCanvasFilerWidget::ExtractCurrentAndAdvance(
            PasteConflictAction action) {
        PendingExtract& pe = *pendingExtract;
        const FilerEntry& e = pe.archives[pe.next];
        if (action == PasteConflictAction::Skip) {
            ++pe.next;
            return true;
        }
        if (archiveJob) return false;   // a job is already running

        std::string destDir = ExtractDestinationFor(e);
        std::error_code ec;
        // Keep both renames the destination - "name (2)" beside it; Replace
        // merges the archive content into the existing folder.
        if (action == PasteConflictAction::KeepBoth && fs::exists(UltraCanvas::PathFromUtf8(destDir), ec)) {
            const fs::path wanted = PathFromUtf8(destDir);
            fs::path candidate = wanted;
            for (int n = 2; fs::exists(candidate, ec); ++n)
                candidate = wanted.parent_path() /
                            PathFromUtf8(PathToUtf8(wanted.filename()) + " (" + std::to_string(n) + ")");
            destDir = PathToUtf8(candidate);
        }
        fs::create_directories(UltraCanvas::PathFromUtf8(destDir), ec);

        // Extract into existing: each file of the archive whose name is taken
        // there is decided on by the options' choice - written over, left as
        // it is (and listed at the end), or written beside it under the next
        // free name. Runs on the archive worker, so it only reads the two
        // files and collects what it kept.
        UCVFSExistingFileCallback onExisting;
        auto kept = std::make_shared<std::vector<SkippedItem>>();
        auto keptMutex = std::make_shared<std::mutex>();
        if (action == PasteConflictAction::Replace &&
            pe.existingChoice != ExtractReplaceAlways) {
            const int choice = pe.existingChoice;
            onExisting = [choice, kept, keptMutex](const UCVFSExistingFile& file,
                                                   std::string& writeAs) {
                std::string whyKept;
                const int decision = DecideExistingFile(choice, file.destPath, file.entrySize,
                                                        file.entryModifiedTime, writeAs, whyKept);
                if (decision == 0) return UCVFSExistingFileAction::Overwrite;
                if (decision == 2) return UCVFSExistingFileAction::WriteAs;
                std::lock_guard<std::mutex> lock(*keptMutex);
                kept->push_back({file.destPath, whyKept,
                                 PathToUtf8(PathFromUtf8(file.destPath).parent_path()), true});
                return UCVFSExistingFileAction::Skip;
            };
        }

        // Initialize on the UI thread: the worker must not be the first caller
        // to build the VirtualFS provider registry.
        UCVFSBridge::Initialize();
        const std::string archivePath = e.path;
        const std::string archiveName = e.name;
        // Written by the worker, read by the completion callback once the job
        // is over: what went wrong, in the extractor's words.
        auto detail = std::make_shared<std::string>();
        StartArchiveJob(Tr("Extracting"), TrF("Unpacking \"{0}\"", archiveName),
                        destDir, /*packing=*/false,
                        [archivePath, destDir, detail, onExisting](const ArchiveProgressReporter& report) {
            return UCVFSBridge::ExtractArchive(archivePath, destDir,
                    [&report](uint64_t done, uint64_t total,
                              const std::string& file) {
                return report(done, total, file);
            }, detail.get(), onExisting);
        },
                        [this, archivePath, detail, kept, keptMutex](bool ok, bool cancelled) {
            if (!pendingExtract) return;
            {
                std::lock_guard<std::mutex> lock(*keptMutex);
                pendingExtract->kept.insert(pendingExtract->kept.end(), kept->begin(), kept->end());
            }
            // A partial extraction still put files into the folder.
            if (ok || IsPartialExtraction(*detail)) pendingExtract->changed = true;
            if (!ok && !cancelled) ReportExtractionProblem(archivePath, *detail);
            ++pendingExtract->next;
            // Cancelling stops the whole queue, not just this archive.
            if (cancelled) FinishPendingExtract();
            else           ContinuePendingExtract();
        },
                        ArchiveJobLook{.from = archiveName, .to = PathToUtf8(PathFromUtf8(destDir).filename())});
        return false;   // the queue resumes from the callback above
    }

    void UltraCanvasFilerWidget::ShowExtractConflictDialog(
            const FilerEntry& archive) {
        const std::string destination = ExtractDestinationFor(archive);
        const std::string folderName = PathToUtf8(PathFromUtf8(destination).filename());

        auto self = this;
        OperationDialogSpec spec;
        spec.title = Tr("Extract: the folder name is already taken");
        spec.type = DialogType::Question;
        spec.question = TrF("A folder named \"{0}\" already exists in this folder.", folderName);
        spec.facts = "**" + Tr("Archive:") + "** " + FactPath(archive.path)
                   + "\n\n**" + Tr("Folder:") + "** " + FactPath(destination);
        spec.note = Tr("Keep both extracts into a renamed folder; Extract into existing "
                       "adds the archive's entries to the folder that is there.");
        if (pendingExtract->archives.size() > pendingExtract->next + 1)
            spec.applyToAllLabel = Tr("Apply to all remaining archives");
        spec.applyToAllChecked = pendingExtract->applyToAll;
        spec.buttons = {{Tr("Keep both"), DialogButtonRole::Default},
                        {Tr("Extract into existing"), DialogButtonRole::Normal},
                        {Tr("Skip"), DialogButtonRole::Normal},
                        {Tr("Stop"), DialogButtonRole::Cancel}};
        spec.width = 640;
        // In the delete question's look: the archive's icon beside the
        // question, the archive and the folder of that name as breadcrumbs,
        // and what the answers do in a tinted box.
        spec.noteTone = OperationNoteTone::Info;
        const FilerEntry pictured = ReadForDisplay(archive);
        BuildOperationHead(spec, &pictured, {{Tr("Archive:"), archive.path},
                                             {Tr("Folder:"), destination}});
        // What "Extract into existing" does with a file that is there
        // already: the options the copy question offers, worded for an
        // archive. They open as the last question left them.
        std::shared_ptr<OptionsPanelState> state;
        spec.options = BuildChoicePanel("FilerExtractOptions", Tr("Options"),
                {Tr("Replace always"),
                 Tr("Replace only when the archive's file is newer"),
                 Tr("Replace only when the archive's file is older"),
                 Tr("Replace only when the archive's file is bigger"),
                 Tr("Replace only when the files differ (other size or date)"),
                 Tr("Skip identical files (same size and date), keep both for the rest")},
                {Tr("replace always"), Tr("replace when newer"), Tr("replace when older"),
                 Tr("replace when bigger"), Tr("replace when different"),
                 Tr("skip identical, keep both")},
                lastExtractExistingChoice, extractOptionsOpen,
                style.smallFontSize, OptionsRowWidth(spec.width), state);
        spec.options->onExpandedChanged = [this](bool open) { extractOptionsOpen = open; };
        OptionsPanelState* existingOptions = state.get();   // alive with the dialog (optionsState)
        spec.optionsState = state;
        const bool shown = ShowOperationDialog(spec,
                [self, existingOptions](size_t button, bool all) {
                    if (!self->pendingExtract) return;
                    if (existingOptions) {
                        const int choice = std::clamp(existingOptions->choice, 0,
                                                      static_cast<int>(ExtractKeepBothUnlessIdentical));
                        self->pendingExtract->existingChoice = choice;
                        self->lastExtractExistingChoice = choice;
                    }
                    if (button >= 3) {   // Stop keeps what was extracted, drops the rest
                        self->FinishPendingExtract();
                        return;
                    }
                    static const PasteConflictAction kActions[3] = {
                        PasteConflictAction::KeepBoth, PasteConflictAction::Replace,
                        PasteConflictAction::Skip,
                    };
                    self->pendingExtract->action = kActions[button];
                    self->pendingExtract->applyToAll = all;
                    // A started extraction resumes the queue itself when it is
                    // through; going on here as well found the same archive
                    // first in the queue and asked about it a second time.
                    if (self->ExtractCurrentAndAdvance(self->pendingExtract->action))
                        self->ContinuePendingExtract();
                },
                [self]() { self->FinishPendingExtract(); });
        if (!shown) {   // dialogs disabled — keep both, the old fixed behavior
            pendingExtract->action = PasteConflictAction::KeepBoth;
            pendingExtract->applyToAll = true;
            ContinuePendingExtract();
        }
    }
#endif   // ULTRACANVAS_HAS_VIRTUALFS

    // ===== COMPRESS DIALOG =====

    std::string UltraCanvasFilerWidget::ArchiveIconTag(const std::string& extension) {
        if (extension == "zip")     return "ZIP";
        if (extension == "7z")      return "7Z";
        if (extension == "tar")     return "TAR";
        if (extension == "tar.gz")  return "TGZ";
        if (extension == "tar.bz2") return "TBZ";
        if (extension == "tar.xz")  return "TXZ";
        if (extension == "tar.zst") return "ZST";
        // Fallback: the last extension token, uppercased and clipped.
        std::string tag = extension;
        size_t dot = tag.rfind('.');
        if (dot != std::string::npos) tag = tag.substr(dot + 1);
        tag = tag.substr(0, 4);
        std::transform(tag.begin(), tag.end(), tag.begin(),
                       [](unsigned char c) { return std::toupper(c); });
        return tag;
    }

    void UltraCanvasFilerWidget::OpenCompressDialog(const std::string& extension,
                                                    const std::string& formatLabel) {
        std::vector<FilerEntry> targets = SelectionOrAll();
        if (targets.empty()) return;

        compressDlg = CompressDialogState();
        compressDlg.active = true;
        compressDlg.extension = extension;
        compressDlg.formatLabel = formatLabel;
        for (const FilerEntry& e : targets) compressDlg.sourcePaths.push_back(e.path);

        // Same default name the direct CompressSelection() would pick.
        std::string base = (targets.size() == 1)
                ? ArchiveBaseNameOf(targets[0].name, targets[0].isDirectory)
                : PathToUtf8(PathFromUtf8(currentPath).filename());
        // The fallback is a name a person reads in the field and keeps on
        // disk, so it is in their language, as the desktops name it.
        if (base.empty()) base = TrC("file name", "archive");
        compressDlg.destDir = currentPath;

        OpenArchiveDialogChrome(base, Tr("Compress"));
    }

    void UltraCanvasFilerWidget::OpenExtractDialog() {
        std::vector<FilerEntry> archives;
        for (const FilerEntry& e : GetSelectedEntries())
            if (e.isArchive) archives.push_back(e);
        if (archives.empty()) return;

        compressDlg = CompressDialogState();
        compressDlg.active = true;
        compressDlg.extractMode = true;
        for (const FilerEntry& e : archives) compressDlg.sourcePaths.push_back(e.path);
        compressDlg.destDir = currentPath;

        // The first archive's suffix drives the icon tag; the label under the
        // icon names what is being unpacked.
        std::string firstBase = ArchiveBaseNameOf(archives[0].name, false);
        if (archives[0].name.size() > firstBase.size() + 1) {
            std::string suffix = archives[0].name.substr(firstBase.size() + 1);
            std::transform(suffix.begin(), suffix.end(), suffix.begin(),
                           [](unsigned char c) { return std::tolower(c); });
            compressDlg.extension = suffix;
        }
        compressDlg.formatLabel = (archives.size() == 1)
                ? archives[0].name
                : TrN("{n} archive", "{n} archives", static_cast<long long>(archives.size()));

        // Default destination folder: the archive's own name without its
        // suffix — what the direct ExtractSelection() would pick. The
        // fallback is a folder name the person reads and keeps, so it is
        // in their language.
        std::string base = (archives.size() == 1) ? firstBase : std::string();
        if (base.empty()) base = TrC("folder name", "Extracted");

        OpenArchiveDialogChrome(base, Tr("Extract"));
    }

    void UltraCanvasFilerWidget::OpenArchiveDialogChrome(const std::string& defaultName,
                                                         const std::string& okLabel) {
        compressDlg.nameBuffer = defaultName;

        if (renamingIndex >= 0) CancelRename();

        // A real editor for the name — the same component the inline rename
        // uses, so the field has a caret, click-to-position, selection and
        // clipboard instead of append-and-backspace-only editing.
        DestroyCompressNameInput();
        compressNameInput = CreateTextInput("filer-compress-name", 1, 1, 120, 26);
        TextInputStyle ts;
        ts.backgroundColor  = style.renameFieldColor;
        // The resting border is a veil of the ink: a black one vanished on
        // a dark dialog.
        ts.borderColor      = style.textColor.WithAlpha(70);
        ts.focusBorderColor = style.renameBorderColor;
        ts.textColor        = style.textColor;
        ts.caretColor       = style.textColor;
        ts.selectionColor   = Color(style.selectionColor.r, style.selectionColor.g,
                                    style.selectionColor.b, 170);
        ts.borderWidth = 1;
        ts.borderRadius = 4;
        ts.paddingLeft = 7;
        ts.paddingRight = 4;
        ts.paddingTop = 1;
        ts.paddingBottom = 1;
        ts.fontStyle.fontFamily = style.fontFamily;
        ts.fontStyle.fontSize = style.fontSize;
        compressNameInput->SetStyle(ts);
        compressNameInput->SetShowValidationState(false);
        compressNameInput->SetText(defaultName);
        // Whole name selected, so typing replaces the suggestion outright.
        compressNameInput->SelectAll();
        compressNameInput->onTextChanged = [this](const std::string& t) {
            compressDlg.nameBuffer = t;
        };
        compressNameInput->onEnterPressed = [this](const std::string&) {
            CommitCompressDialog();
            return true;
        };
        compressNameInput->onEscapePressed = [this]() {
            CloseCompressDialog();
            return true;
        };
        AddChild(compressNameInput);
        PositionCompressNameInput();
        compressNameInput->SetFocus(true);

        DestroyCompressButtons();
        compressOkButton = MakeCompressButton(
                "filer-compress-ok", okLabel, true,
                [this]() { CommitCompressDialog(); });
        compressCancelButton = MakeCompressButton(
                "filer-compress-cancel", Tr("Cancel"), false,
                [this]() { CloseCompressDialog(); });

        InstallCompressKeyFilter();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::DestroyCompressNameInput() {
        if (!compressNameInput) return;
        auto input = compressNameInput;
        compressNameInput.reset();
        // Teardown must not fire the callbacks again: RemoveChild drops the
        // editor's focus, which would otherwise re-enter this dialog.
        input->onTextChanged = nullptr;
        input->onEnterPressed = nullptr;
        input->onEscapePressed = nullptr;
        RemoveChild(input);
        ReleaseAfterEventLoopTurn(input);
    }

    void UltraCanvasFilerWidget::DestroyCompressButtons() {
        for (std::shared_ptr<UltraCanvasButton>* slot :
                 {&compressOkButton, &compressCancelButton}) {
            if (!*slot) continue;
            auto button = *slot;
            slot->reset();
            button->onClick = nullptr;   // never re-enter a closing dialog
            RemoveChild(button);
            ReleaseAfterEventLoopTurn(button);
        }
    }

    std::shared_ptr<UltraCanvasButton> UltraCanvasFilerWidget::MakeCompressButton(
            const std::string& identifier, const std::string& label, bool primary,
            std::function<void()> action) {
        auto button = CreateButton(identifier, 0, 0, 104, 30, label);
        StyleThemedButton(*button, primary ? ButtonVariant::Primary : ButtonVariant::Standard,
                          5.0f, style.fontFamily, style.fontSize, GetFollowTheme());
        // The name editor keeps the keyboard: a click on Compress / Cancel must
        // not pull the focus out of the field it is about to act on.
        button->SetAcceptsFocus(false);
        button->SetOnClick(std::move(action));
        AddChild(button);
        return button;
    }

    void UltraCanvasFilerWidget::PositionCompressNameInput() {
        PlaceChildAt(compressNameInput, Rect2Df(compressDlg.nameEditRect));
    }

    std::string UltraCanvasFilerWidget::CompressKeyFilterId() const {
        return GetIdentifier() + "_compress_keys";
    }

    void UltraCanvasFilerWidget::InstallCompressKeyFilter() {
        auto* win = GetWindow();
        if (!win || compressKeyFilterInstalled) return;
        compressKeyFilterInstalled = true;
        win->InstallEventFilter(CompressKeyFilterId(),
                [this](const UCEvent& e) -> bool {
            return HandleCompressFilteredKey(e);
        }, { UCEventType::KeyDown });
    }

    void UltraCanvasFilerWidget::RemoveCompressKeyFilter() {
        if (!compressKeyFilterInstalled) return;
        compressKeyFilterInstalled = false;
        if (auto* win = GetWindow())
            win->UnInstallWindowEventFilter(CompressKeyFilterId());
    }

    bool UltraCanvasFilerWidget::HandleCompressFilteredKey(const UCEvent& event) {
        // The dialog is modal: while it is up every keystroke in the window
        // belongs to it, whoever the window currently considers focused. Without
        // this the field went dead as soon as anything else claimed the focus —
        // and stayed dead for every dialog opened afterwards.
        if (!compressDlg.active) return false;
        auto* win = GetWindow();
        if (!win) return false;
        // A menu or dropdown on top owns the keyboard while it is up.
        if (win->GetActivePopupElement()) return false;
        UltraCanvasUIElement* focused = win->GetFocusedElement();
        if (focused == compressNameInput.get()) return false;   // already there
        if (focused == this) return false;                      // OnEvent handles it
        return HandleCompressDialogEvent(event);
    }

    void UltraCanvasFilerWidget::CloseCompressDialog() {
        if (compressDlg.draggingIcon) {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
        }
        RemoveCompressKeyFilter();
        DestroyCompressNameInput();
        DestroyCompressButtons();
        compressDlg = CompressDialogState();
        // The editor held the keyboard; hand it back so the folder display
        // answers the arrow keys again.
        SetFocus(true);
        RequestRedraw();
    }

#ifdef ULTRACANVAS_HAS_VIRTUALFS
    void UltraCanvasFilerWidget::ExtractArchivesSequentially(
            std::vector<std::pair<std::string, std::string>> jobs, size_t index,
            std::string notifyFolder) {
        if (index >= jobs.size()) {
            Refresh();
            if (!notifyFolder.empty()) NotifyFolderModified(notifyFolder);
            return;
        }
        const std::string src = jobs[index].first;
        const std::string dest = jobs[index].second;
        const std::string caption = jobs.size() > 1
                ? TrF("Unpacking \"{0}\" ({1} of {2})", PathToUtf8(PathFromUtf8(src).filename()),
                      index + 1, jobs.size())
                : TrF("Unpacking \"{0}\"", PathToUtf8(PathFromUtf8(src).filename()));
        UCVFSBridge::Initialize();
        auto detail = std::make_shared<std::string>();   // see ExtractCurrentAndAdvance
        StartArchiveJob(Tr("Extracting"), caption, dest, /*packing=*/false,
                        [src, dest, detail](const ArchiveProgressReporter& report) {
            return UCVFSBridge::ExtractArchive(src, dest,
                    [&report](uint64_t done, uint64_t total,
                              const std::string& file) {
                return report(done, total, file);
            }, detail.get());
        },
                        [this, jobs, index, notifyFolder, src, detail](bool ok, bool cancelled) mutable {
            if (!ok && !cancelled) ReportExtractionProblem(src, *detail);
            // Cancelling stops the whole run, not just the archive in flight.
            if (cancelled) {
                Refresh();
                if (!notifyFolder.empty()) NotifyFolderModified(notifyFolder);
                return;
            }
            ExtractArchivesSequentially(std::move(jobs), index + 1, notifyFolder);
        },
                        ArchiveJobLook{.from = PathToUtf8(PathFromUtf8(src).filename()),
                                       .to = PathToUtf8(PathFromUtf8(dest).filename())});
    }
#endif

    void UltraCanvasFilerWidget::CommitCompressDialog() {
        // Read the editor before closing tears it down.
        if (compressNameInput) compressDlg.nameBuffer = compressNameInput->GetText();
        CompressDialogState d = compressDlg;   // copy: we close before the work
        CloseCompressDialog();
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        if (d.sourcePaths.empty()) return;
        // The editor accepts any text; a name is not a path, so separators are
        // dropped and surrounding blanks trimmed before it becomes a file name.
        std::string baseName;
        for (char c : d.nameBuffer) {
            if (c == '/' || c == '\\') continue;
            if (static_cast<unsigned char>(c) < 32) continue;
            baseName += c;
        }
        size_t first = baseName.find_first_not_of(' ');
        size_t last  = baseName.find_last_not_of(' ');
        baseName = (first == std::string::npos)
                 ? std::string() : baseName.substr(first, last - first + 1);
        if (baseName.empty()) baseName = d.extractMode ? TrC("folder name", "Extracted")
                                                       : TrC("file name", "archive");

        std::error_code ec;
        fs::path dir = PathFromUtf8(d.destDir.empty() ? currentPath : d.destDir);
        if (!fs::is_directory(dir, ec)) dir = PathFromUtf8(currentPath);

        if (d.extractMode) {
            // The name is the destination folder the archives unpack into.
            fs::path target = dir / PathFromUtf8(baseName);
            // One archive and a folder of that name there already: asked,
            // like a direct extract - a numbered folder beside it (Keep
            // both), into the folder that is there, with the options for its
            // files that exist already, or not at all.
            FilerEntry single;
            if (d.sourcePaths.size() == 1 && !pendingExtract && !archiveJob &&
                fs::is_directory(target, ec) && StatEntryForPath(d.sourcePaths[0], single)) {
                pendingExtract = std::make_unique<PendingExtract>();
                pendingExtract->archives = {single};
                pendingExtract->targetFolder = PathToUtf8(target);
                ContinuePendingExtract();
                return;
            }
            int n = 2;
            while (fs::exists(UltraCanvas::PathFromUtf8(target), ec))
                target = dir / PathFromUtf8(baseName + " (" + std::to_string(n++) + ")");
            fs::create_directories(UltraCanvas::PathFromUtf8(target), ec);
            if (ec || !fs::is_directory(UltraCanvas::PathFromUtf8(target), ec)) {
                ReportError(TrF("Extracting failed: the folder {0} cannot be created", PathToUtf8(target)));
                return;
            }
            std::vector<std::pair<std::string, std::string>> jobs;
            for (const std::string& src : d.sourcePaths) {
                fs::path dest = UltraCanvas::PathFromUtf8(target);
                if (d.sourcePaths.size() > 1) {
                    // Several archives: each unpacks into its own subfolder so
                    // their contents cannot collide.
                    std::string stem =
                            ArchiveBaseNameOf(PathToUtf8(PathFromUtf8(src).filename()), false);
                    if (stem.empty()) stem = TrC("file name", "archive");
                    dest = target / PathFromUtf8(stem);
                    int m = 2;
                    while (fs::exists(UltraCanvas::PathFromUtf8(dest), ec))
                        dest = target / PathFromUtf8(stem + " (" + std::to_string(m++) + ")");
                    fs::create_directories(UltraCanvas::PathFromUtf8(dest), ec);
                }
                jobs.emplace_back(src, PathToUtf8(dest));
            }
            // The target can sit inside a folder the icon was dragged onto.
            ExtractArchivesSequentially(std::move(jobs), 0, PathToUtf8(dir));
            return;
        }

        std::string ext = d.extension.empty() ? std::string("zip") : d.extension;

        // Uniquify while keeping the full (possibly compound) extension intact,
        // so ".tar.gz" stays ".tar.gz" rather than becoming ".tar (2).gz".
        fs::path candidate = dir / PathFromUtf8(baseName + "." + ext);
        int n = 2;
        while (fs::exists(UltraCanvas::PathFromUtf8(candidate), ec)) {
            candidate = dir / PathFromUtf8(baseName + " (" + std::to_string(n++) + ")." + ext);
        }
        std::string dest = PathToUtf8(candidate);

        if (archiveJob) return;   // one pack / unpack at a time
        // Initialize on the UI thread: the worker must not be the first caller
        // to build the VirtualFS provider registry.
        UCVFSBridge::Initialize();
        const std::vector<std::string> sources = d.sourcePaths;
        const UCVFSCompressionOptions options = CompressOptionsFor(ext, tarSettings);
        StartArchiveJob(Tr("Compressing"),
                        TrF("Creating \"{0}\"", PathToUtf8(candidate.filename())),
                        dest, /*packing=*/true,
                        [dest, sources, options](const ArchiveProgressReporter& report) {
            return UCVFSBridge::CreateArchive(dest, sources, options,
                    [&report](uint64_t done, uint64_t total,
                              const std::string& file) {
                return report(done, total, file);
            });
        },
                        [this, dest](bool ok, bool cancelled) {
            if (!ok && !cancelled) ReportError(TrF("Compressing into {0} failed", dest));
            Refresh();
            // The archive can be written into a folder the icon was dragged onto.
            if (ok) NotifyFolderModified(PathToUtf8(PathFromUtf8(dest).parent_path()));
        },
                        ArchiveJobLook{.from = sources.size() == 1 ? PathToUtf8(PathFromUtf8(sources.front()).filename())
                                                            : TrN("{n} item", "{n} items", static_cast<long long>(sources.size())),
                                       .to = PathToUtf8(candidate.filename())});
#else
        ReportError(d.extractMode
                ? Tr("Extracting needs the VirtualFS module, which this program was built without.")
                : Tr("Compressing needs the VirtualFS module, which this program was built without."));
#endif
    }

    int UltraCanvasFilerWidget::FolderIndexAtLocal(const Point2Di& localPoint) const {
        // Points over the dialog panel are never folder drop targets.
        if (compressDlg.panel.Contains(localPoint)) return -1;
        int idx = ItemAt(ToContentPoint(localPoint));
        if (idx >= 0 && idx < static_cast<int>(entries.size()) &&
            entries[idx].isDirectory) {
            return idx;
        }
        return -1;
    }

    void UltraCanvasFilerWidget::LayoutCompressDialog(const Rect2Di& bounds) {
        CompressDialogState& d = compressDlg;

        int pw = std::min(400, std::max(280, bounds.width - 60));
        // The drag hint wraps onto a second line where a translation runs
        // past the panel (the German one was cut off mid-word), the field and
        // the place line moving down under it; each button is as wide as its
        // label in the buttons' bold font ("Komprimieren" ran past 104 px).
        // Measured where a context is at hand, the old sizes otherwise.
        int hintExtra = 0;
        int okW = 104, cancelW = 104;
        if (IRenderContext* mctx = measureContext ? measureContext : GetRenderContext()) {
            mctx->PushState();
            FontStyle smallFont;
            smallFont.fontFamily = style.fontFamily;
            smallFont.fontSize = style.smallFontSize;
            mctx->SetFontStyle(smallFont);
            mctx->SetTextWrap(TextWrap::WrapWord);
            const int oneLine = mctx->GetTextLineHeight("Ag");
            const int wrapped = mctx->GetTextDimensions(
                    Tr("Drag the icon onto a folder to change the location"), Size2Di(pw - 32, 0)).height;
            if (oneLine > 0 && wrapped > oneLine + oneLine / 2) hintExtra = oneLine;
            FontStyle buttonFont;
            buttonFont.fontFamily = style.fontFamily;
            buttonFont.fontSize = style.fontSize;
            buttonFont.fontWeight = FontWeight::Bold;
            mctx->SetFontStyle(buttonFont);
            auto fit = [mctx](const std::shared_ptr<UltraCanvasButton>& button) {
                return button ? std::max(104, mctx->GetTextLineWidth(button->GetText()) + 28) : 104;
            };
            okW = fit(compressOkButton);
            cancelW = fit(compressCancelButton);
            mctx->PopState();
        }
        int ph = 300 + hintExtra;
        int px = bounds.x + (bounds.width - pw) / 2;
        int py = bounds.y + (bounds.height - ph) / 2;
        if (py < bounds.y + 8) py = bounds.y + 8;
        d.panel = Rect2Di(px, py, pw, ph);

        int iconSz = 64;
        d.iconRect = Rect2Di(px + (pw - iconSz) / 2, py + 44, iconSz, iconSz);

        // Below the icon: format label (~18) + hint (~16) + gap, then the field.
        int nameY = d.iconRect.y + iconSz + 8 + 18 + 16 + hintExtra + 12;
        d.nameRect = Rect2Di(px + 16, nameY, pw - 32, 30);

        int btnH = 30, gap = 10;
        int by = py + ph - btnH - 14;
        d.cancelRect = Rect2Di(px + pw - 16 - cancelW, by, cancelW, btnH);
        d.okRect     = Rect2Di(d.cancelRect.x - gap - okW, by, okW, btnH);
        PlaceChildAt(compressOkButton, Rect2Df(d.okRect));
        PlaceChildAt(compressCancelButton, Rect2Df(d.cancelRect));
    }


    void UltraCanvasFilerWidget::DrawCompressDialog(IRenderContext* ctx,
                                                    const Rect2Di& bounds) {
        LayoutCompressDialog(bounds);
        const CompressDialogState& d = compressDlg;

        // A synthetic archive entry drives the file-type icon glyph.
        FilerEntry synth;
        synth.isDirectory = false;
        synth.category = FilerFileCategory::Archive;
        synth.extension = ArchiveIconTag(d.extension);

        ctx->PushState();
        ctx->ClipRect(Rect2Dd(bounds));

        // Dimmed, semi-transparent backdrop — folders stay visible so the icon
        // can be dragged onto one of them.
        ctx->SetFillPaint(Color(20, 22, 28, 96));
        ctx->FillRectangle(Rect2Dd(bounds));

        // Highlight the folder currently under the dragged icon.
        if (d.draggingIcon && d.dropFolderIndex >= 0) {
            for (const ItemLayout& it : items) {
                if (static_cast<int>(it.entryIndex) == d.dropFolderIndex) {
                    Rect2Di r(it.rect.x - scrollOffsetX, it.rect.y - scrollOffsetY,
                              it.rect.width, it.rect.height);
                    Color fillc = style.selectionColor; fillc.a = 130;
                    ctx->SetFillPaint(fillc);
                    ctx->FillRoundedRectangle(Rect2Dd(r), 6);
                    ctx->SetStrokePaint(style.selectionBorderColor);
                    ctx->SetStrokeWidth(2.5f);
                    ctx->DrawRoundedRectangle(Rect2Dd(r), 6);
                    break;
                }
            }
        }

        // Panel.
        ctx->SetFillPaint(style.backgroundColor);
        ctx->FillRoundedRectangle(Rect2Dd(d.panel), 10);
        // Its edge is a veil of the ink, so it shows on a dark panel too.
        ctx->SetStrokePaint(style.textColor.WithAlpha(45));
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRoundedRectangle(Rect2Dd(d.panel), 10);

        // Title.
        FontStyle titleFont;
        titleFont.fontFamily = style.fontFamily;
        titleFont.fontSize = style.fontSize + 2;
        titleFont.fontWeight = FontWeight::Bold;
        ctx->SetFontStyle(titleFont);
        ctx->SetTextPaint(style.textColor);
        ctx->DrawText(d.extractMode ? Tr("Extract") : Tr("Compress"),
                      Point2Dd(d.panel.x + 16, d.panel.y + 12));

        // File-type icon on top. While being dragged a ghost follows the cursor
        // and the panel shows a faint placeholder in its place.
        if (d.draggingIcon) {
            ctx->SetFillPaint(style.textColor.WithAlpha(22));
            ctx->FillRoundedRectangle(Rect2Dd(d.iconRect), 4);
        } else {
            DrawEntryIcon(ctx, synth, d.iconRect);
        }

        // Format label under the icon: the archive format when compressing,
        // the archive name / count when extracting.
        FontStyle bodyFont;
        bodyFont.fontFamily = style.fontFamily;
        bodyFont.fontSize = style.fontSize;
        ctx->SetFontStyle(bodyFont);
        ctx->SetTextPaint(style.textColor);
        std::string fmtFit = EllipsizeText(ctx, d.formatLabel, d.panel.width - 32);
        Size2Di fts = ctx->GetTextLineDimensions(fmtFit);
        int fmtY = d.iconRect.y + d.iconRect.height + 8;
        ctx->DrawText(fmtFit,
                      Point2Dd(d.panel.x + (d.panel.width - fts.width) / 2.0, fmtY));

        // Drag hint (smaller, grey).
        FontStyle smallFont;
        smallFont.fontFamily = style.fontFamily;
        smallFont.fontSize = style.smallFontSize;
        ctx->SetFontStyle(smallFont);
        ctx->SetTextPaint(style.secondaryTextColor);
        // Wrapped and centred in the room the layout left it above the
        // field (two lines where the translation needs them); one cut short
        // with an ellipsis should it need more.
        std::string hint = Tr("Drag the icon onto a folder to change the location");
        const int hintTop = fmtY + fts.height + 4;
        const int hintRoom = d.nameRect.y - 6 - hintTop;
        ctx->SetTextWrap(TextWrap::WrapWord);
        const Size2Di wrappedHint = ctx->GetTextDimensions(hint, Size2Di(d.panel.width - 32, 0));
        if (wrappedHint.height > 0 && wrappedHint.height <= hintRoom + 2) {
            // No height: a layout given one ellipsizes, and Pango left one
            // line of two in exactly two lines' height.
            ctx->SetTextAlignment(TextAlignment::Center);
            ctx->DrawTextInRect(hint, Rect2Dd(d.panel.x + 16, hintTop, d.panel.width - 32, 0));
            ctx->SetTextAlignment(TextAlignment::Left);
        } else {
            std::string hintFit = EllipsizeText(ctx, hint, d.panel.width - 24);
            Size2Di hts = ctx->GetTextLineDimensions(hintFit);
            ctx->DrawText(hintFit, Point2Dd(d.panel.x + (d.panel.width - hts.width) / 2.0, hintTop));
        }

        // Name row: the editor holds the base name; when compressing the
        // archive extension is fixed and shown next to it in grey (when
        // extracting the name is a folder, so there is no suffix). The editor
        // is a real text input child, so it draws (and scrolls) its own
        // content.
        ctx->SetFontStyle(bodyFont);
        const std::string extText = d.extractMode ? std::string()
                                                  : "." + d.extension;
        int editW = d.nameRect.width;
        Size2Di extSz{0, 0};
        if (!extText.empty()) {
            extSz = ctx->GetTextLineDimensions(extText);
            editW = std::max(80, d.nameRect.width - extSz.width - 8);
        }
        compressDlg.nameEditRect = Rect2Di(d.nameRect.x, d.nameRect.y,
                                           editW, d.nameRect.height);
        PositionCompressNameInput();
        if (compressNameInput) {
            Rect2Df b = compressNameInput->GetBounds();
            ctx->PushState();
            ctx->Translate(Point2Df(b.x, b.y));
            compressNameInput->Render(ctx, Rect2Df(0, 0, b.width, b.height));
            ctx->PopState();
        }
        if (!extText.empty()) {
            ctx->SetFontStyle(bodyFont);
            ctx->SetTextPaint(style.secondaryTextColor);
            ctx->DrawText(extText,
                          Point2Dd(d.nameRect.x + editW + 6,
                                   d.nameRect.y + (d.nameRect.height - extSz.height) / 2.0));
        }

        // Where it goes, as breadcrumbs like the places of the file
        // questions: the caption and the folders up to it quiet, the folder
        // itself bold - past the room, the middle folders give way to an
        // ellipsis. The caption as the translation words it, the crumbs
        // where its {0} is.
        ctx->SetFontStyle(smallFont);
        ctx->SetTextPaint(style.textColor);
        const std::string dir = d.destDir.empty() ? currentPath : d.destDir;
        const std::string quiet = "<span foreground=\"" + style.secondaryTextColor.ToHexString() + "\">";
        const std::string marker = "\x01";
        const std::string pattern = TrF("Location: {0}", marker);
        const size_t cut = pattern.find(marker);
        const int room = d.panel.width - 32;
        const float smallSize = style.smallFontSize > 0.0f ? style.smallFontSize : 11.0f;
        const size_t budget = static_cast<size_t>(std::max(24.0f, room / (0.62f * smallSize)));
        std::string place;
        if (cut == std::string::npos) {   // a translation without {0}: the path after it
            place = quiet + EscapeTransferMarkup(pattern) + "</span> "
                  + CrumbMarkup(dir, style.secondaryTextColor, budget);
        } else {
            const std::string before = pattern.substr(0, cut);
            const std::string after = pattern.substr(cut + marker.size());
            place = (before.empty() ? std::string() : quiet + EscapeTransferMarkup(before) + "</span>")
                  + CrumbMarkup(dir, style.secondaryTextColor, budget)
                  + (after.empty() ? std::string() : quiet + EscapeTransferMarkup(after) + "</span>");
        }
        const int placeHeight = ctx->GetTextLineHeight("Ag") + 4;
        ctx->DrawTextInRect(place,
                            Rect2Dd(d.panel.x + 16, d.nameRect.y + d.nameRect.height + 8,
                                    room, placeHeight),
                            true);

        // Buttons — real UltraCanvasButton children, drawn here because this
        // widget renders its own content and never paints its children.
        for (const auto& button : {compressOkButton, compressCancelButton}) {
            if (!button) continue;
            Rect2Df b = button->GetBounds();
            ctx->PushState();
            ctx->Translate(Point2Df(b.x, b.y));
            button->Render(ctx, Rect2Df(0, 0, b.width, b.height));
            ctx->PopState();
        }

        // Ghost icon under the cursor, drawn last so it floats above everything.
        if (d.draggingIcon) {
            Rect2Di ghost(d.dragPos.x - 24, d.dragPos.y - 24, 48, 48);
            DrawEntryIcon(ctx, synth, ghost);
        }

        ctx->PopState();
    }

    bool UltraCanvasFilerWidget::HandleCompressDialogEvent(const UCEvent& event) {
        CompressDialogState& d = compressDlg;
        switch (event.type) {
            case UCEventType::KeyDown:
            case UCEventType::TextInput: {
                if (event.virtualKey == UCKeys::Escape) { CloseCompressDialog(); return true; }
                if (event.virtualKey == UCKeys::Return ||
                    event.virtualKey == UCKeys::NumPadEnter) { CommitCompressDialog(); return true; }
                // Everything else is text: hand it (and the keyboard) to the
                // name editor. Reaching this point at all means the focus had
                // drifted off the editor — anything from the click that opened
                // the dialog to a background pane claiming it — and without
                // this the field would simply stop responding. A key the
                // editor already saw and declined bubbles up here too; it must
                // not be delivered a second time.
                auto* win = GetWindow();
                bool editorHasKeys = compressNameInput && win &&
                        win->GetFocusedElement() == compressNameInput.get();
                if (compressNameInput && !editorHasKeys) {
                    compressNameInput->SetFocus(true);
                    compressNameInput->OnEvent(event);
                    RequestRedraw();
                }
                return true;   // stay modal: no key escapes to the folder view
            }
            case UCEventType::MouseDown: {
                if (event.button != UCMouseButton::Left) return true;
                Point2Di local(event.pointer.x, event.pointer.y);
                if (d.iconRect.Contains(local)) {
                    // Keyboard events go to the window's focused element, so a
                    // click that is not for the editor must not leave the focus
                    // on it — but the dialog still needs the keys, which the
                    // window key filter takes care of.
                    SetFocus(true);
                    d.draggingIcon = true;
                    d.dragPos = local;
                    d.dropFolderIndex = -1;
                    if (auto* app = UltraCanvasApplication::GetInstance())
                        app->CaptureMouse(this);
                    RequestRedraw();
                    return true;
                }
                // The Compress / Cancel buttons are child elements and are hit
                // before this handler sees the press, so there is nothing to
                // test for here. A click anywhere else in the modal (including
                // the name row beside the editor) puts the caret back in the
                // name.
                if (compressNameInput) {
                    compressNameInput->SetFocus(true);
                    RequestRedraw();
                }
                return true;   // modal: clicks elsewhere do nothing
            }
            case UCEventType::MouseMove: {
                Point2Di local(event.pointer.x, event.pointer.y);
                if (d.draggingIcon) {
                    d.dragPos = local;
                    d.dropFolderIndex = FolderIndexAtLocal(local);
                    RequestRedraw();
                }
                // Button hover is the buttons' own business — they get the
                // move directly as the elements under the pointer.
                return true;
            }
            case UCEventType::MouseUp: {
                if (d.draggingIcon) {
                    Point2Di local(event.pointer.x, event.pointer.y);
                    if (auto* app = UltraCanvasApplication::GetInstance())
                        app->ReleaseMouse();
                    d.draggingIcon = false;
                    int fi = FolderIndexAtLocal(local);
                    if (fi >= 0) d.destDir = entries[fi].path;
                    d.dropFolderIndex = -1;
                    RequestRedraw();
                }
                return true;
            }
            default:
                return true;   // stay modal
        }
    }

    void UltraCanvasFilerWidget::SetNewDocumentTypes(
            const std::vector<FilerNewDocumentType>& types) {
        newDocumentTypes = types;
    }

    void UltraCanvasFilerWidget::CreateNewDocument(const FilerNewDocumentType& type) {
        if (RefuseWriteHere(Tr("Cannot create a file on a drive: there is no single server operation for it."))) return;
        // The fresh document lands in the shown folder and has to be visible
        // there (with its rename editor reachable): a file-list (search
        // result) display returns to the folder first, and an active name
        // filter ends — a narrowed listing cannot guarantee either.
        if (fileListMode) SetPath(currentPath);
        else SetNameFilter("");
        if (onNewDocument && onNewDocument(type, currentPath)) {
            Refresh();
            NotifyFolderModified();
            return;
        }
        std::error_code ec;
        if (!fs::is_directory(UltraCanvas::PathFromUtf8(currentPath), ec)) {
            ReportError(TrF("Cannot create a document in {0}", currentPath));
            return;
        }
        const std::string stem = type.fileName.empty() ? TrF("New {0}", type.label)
                                                       : type.fileName;
        std::string dest = UniqueChildPath(stem + "." + type.extension);
        if (!type.templatePath.empty() && fs::exists(UltraCanvas::PathFromUtf8(type.templatePath), ec)) {
            fs::copy_file(UltraCanvas::PathFromUtf8(type.templatePath), UltraCanvas::PathFromUtf8(dest), ec);
            if (ec) { ReportError(TrF("Creating the document failed: {0}", ec.message())); return; }
        } else {
            std::ofstream out(UltraCanvas::PathFromUtf8(dest), std::ios::binary);
            if (!out) { ReportError(TrF("Creating the document {0} failed", dest)); return; }
        }
        Refresh();
        NotifyFolderModified();
        // Put the fresh file straight into rename mode.
        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].path == dest) { StartRename(i); break; }
        }
    }

    void UltraCanvasFilerWidget::CreateNewFolder() {
        // On a remote drive the folder is the host's to create. The name is
        // picked from the listing on screen rather than by asking a
        // filesystem, and the entry cannot be put straight into rename mode
        // the way the local one is: it does not exist until the server has
        // answered and the refresh has landed. It goes into rename mode then.
        if (ShowingRemoteFolder()) {
            if (!remoteMakeDirectory) {
                ReportError(Tr("Cannot create a folder on this drive."));
                return;
            }
            std::string error;
            const std::string name = UniqueRemoteChildName(TrC("folder name", "New folder"));
            if (!remoteMakeDirectory(currentPath, name, error)) {
                ReportError(error.empty() ? Tr("Cannot create a folder on this drive.")
                                          : error);
                return;
            }
            // Put up for renaming as soon as the listing shows it (ScanFolder).
            renameWhenListedFolder = currentPath;
            renameWhenListedName = name;
            renameWhenListedSince = std::chrono::steady_clock::now();
            return;
        }
        if (RefuseWriteHere(Tr("Cannot create a folder on a drive: there is no single server operation for it."))) return;
        // Same as CreateNewDocument: the fresh folder must be visible in the
        // folder display, so the search-result display and the name filter
        // both end here.
        if (fileListMode) SetPath(currentPath);
        else SetNameFilter("");
        std::error_code ec;
        if (!fs::is_directory(UltraCanvas::PathFromUtf8(currentPath), ec)) {
            ReportError(TrF("Cannot create a folder in {0}", currentPath));
            return;
        }
        const std::string dest = UniqueChildPath(TrC("folder name", "New folder"));
        fs::create_directory(UltraCanvas::PathFromUtf8(dest), ec);
        if (ec) {
            ReportError(TrF("Creating the folder failed: {0}", ec.message()));
            return;
        }
        Refresh();
        NotifyFolderModified();
        // Put the fresh folder straight into rename mode, like New > <document>.
        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].path == dest) { StartRename(i); break; }
        }
    }

    void UltraCanvasFilerWidget::OpenSelectionWithChooser() {
        std::vector<std::string> paths;
        for (const FilerEntry& e : GetSelectedEntries())
            if (!e.isDirectory) paths.push_back(e.path);
        if (paths.empty()) return;

        const FileAssociations::ApplicationFilter filter =
                FileAssociations::GetApplicationFilter();
        FileDialogOptions opts;
        opts.SetTitle(Tr("Select the application to open with"))
            .SetInitialDirectory(FileAssociations::GetApplicationsDirectory())
            // Picking a program is not a document the shell should remember.
            .SetRegisterAsRecent(false)
            .SetParentWindow(GetWindow())
            .AddFilter(filter.description, filter.extensions);
        // On platforms whose executables carry no extension the application
        // filter already shows everything - a second all-files entry would
        // just be the same list under another name.
        const bool showsEverything =
                filter.extensions.size() == 1 && filter.extensions.front() == "*";
        if (!showsEverything) opts.AddFilter("All files", "*");

        // The dialog outlives this call; the widget may not (a tab closed
        // while it is open), so the result is delivered through a weak ref.
        std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
        UltraCanvasFileLoader::OpenFileDialog(opts,
                [weakSelf, paths](DialogResult result, const std::string& appPath) {
            if (result != DialogResult::OK || appPath.empty()) return;
            auto self = std::dynamic_pointer_cast<UltraCanvasFilerWidget>(weakSelf.lock());
            std::string error;
            if (!FileAssociations::OpenWithApplicationPath(appPath, paths, error)) {
                if (self) self->ReportError(error);
            }
        });
    }

    void UltraCanvasFilerWidget::OpenSelectionWithDefaultApp() {
        const std::vector<FilerEntry> sel = GetSelectedEntries();
        if (sel.empty()) return;
        if (sel.size() == 1) {
            // One entry: OpenEntryWithOS also knows what to do with an
            // executable (run a program, ask about a script).
            OpenEntryWithOS(sel.front());
            return;
        }
        // Several files in one call, so applications that group their
        // documents open them in one window — the service splits the
        // selection per default handler itself.
        std::vector<std::string> paths;
        std::error_code ec;
        for (const FilerEntry& e : sel) {
            if (e.isDirectory) continue;
            if (!fs::is_regular_file(UltraCanvas::PathFromUtf8(e.path), ec) || ec) continue;
            paths.push_back(e.path);
        }
        if (paths.empty()) return;
        std::string error;
        if (!FileAssociations::OpenWithDefaultApplication(paths, error))
            ReportError(error);
    }

    void UltraCanvasFilerWidget::AddOpenWithApp(const FilerOpenWithApp& app) {
        openWithApps.push_back(app);
    }

    void UltraCanvasFilerWidget::ClearOpenWithApps() {
        openWithApps.clear();
    }

    void UltraCanvasFilerWidget::ReportError(const std::string& message) {
        // A launch that failed is not a launch in progress: whatever the busy
        // pointer was armed for is over, and the message says what happened.
        if (auto* win = GetWindow()) win->HideBusyPointer();
        if (onError) onError(message);
        else std::cerr << "UltraCanvasFilerWidget: " << message << std::endl;
    }

    bool UltraCanvasFilerWidget::IsPartialExtraction(const std::string& detail) {
        return detail.find(":\n") != std::string::npos;
    }

    void UltraCanvasFilerWidget::ReportExtractionProblem(const std::string& archivePath,
                                                         const std::string& detail) {
        const std::string name = RepairLegacyEncodedName(
                PathToUtf8(PathFromUtf8(archivePath).filename()));
        if (!IsPartialExtraction(detail)) {
            ReportError(detail.empty() ? TrF("Extracting {0} failed", archivePath)
                                       : TrF("Extracting {0} failed: {1}", archivePath, detail));
            return;
        }
        // One line for the status bar, and the list where it can be read.
        ReportError(TrF("\"{0}\" was extracted only in part - some entries were skipped", name));

        // The extractor's text: a heading per kind of problem, ending in ':',
        // then one entry per line. The heading is the reason beside each of
        // the entries under it; entry names are shown decoded.
        std::vector<SkippedItem> skipped;
        std::string reason;
        size_t start = 0;
        while (start <= detail.size()) {
            size_t end = detail.find('\n', start);
            if (end == std::string::npos) end = detail.size();
            const std::string line = detail.substr(start, end - start);
            start = end + 1;
            if (line.empty()) continue;
            if (line.back() == ':') {
                reason = line.substr(0, line.size() - 1);
            } else {
                skipped.push_back({RepairLegacyEncodedName(line),
                                   reason.empty() ? Tr("skipped") : reason,
                                   std::string()});
            }
        }
        const std::string message = TrF("Not everything in \"{0}\" was extracted. The rest of the archive was unpacked.", name);
        if (skipped.empty()) {   // text in a shape not expected: still say it
            ReportError(message + " " + detail);
            return;
        }
        ShowOperationSummary(Tr("Extraction incomplete"), message, skipped,
                             {{Tr("Archive:"), archivePath}},
                             std::string(), nullptr);
    }

    // ===== EXTRACT AND RUN =====
    bool UltraCanvasFilerWidget::CanExtractAndRun(const FilerEntry& e) const {
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        if (e.isDirectory || e.isArchive || e.path.empty()) return false;
        if (!IsRunnableArchiveEntry(e.extension, e.archiveExecutable)) return false;
        // A real file always wins, even one under a folder named like an
        // archive ("backup.zip/setup.exe" on disk): that one runs as it is.
        std::error_code ec;
        if (fs::exists(PathFromUtf8(e.path), ec)) return false;
        return VirtualFS::VirtualFSPath::Resolve(e.path).isInsideArchive;
#else
        (void)e;
        return false;
#endif
    }

    void UltraCanvasFilerWidget::ExtractAndRunEntry(const FilerEntry& e) {
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        if (!CanExtractAndRun(e)) return;
        if (archiveJob) {   // one pack / unpack at a time
            ReportError(TrF("Wait until the archive being packed or unpacked is done, "
                            "then run \"{0}\" again", e.name));
            return;
        }
        // The archive the program is directly in - the innermost one, for a
        // program in a zip inside a zip - and the program's path in there.
        // Nested entries of the stack are paths inside the outermost archive.
        const VirtualFS::VirtualFSResolvedPath resolved =
                VirtualFS::VirtualFSPath::Resolve(e.path);
        std::string archive = resolved.realPath;
        if (resolved.archiveStack.size() > 1)
            archive += "/" + resolved.archiveStack.back();
        if (resolved.fullPath.size() <= archive.size() + 1 ||
            resolved.fullPath.compare(0, archive.size(), archive) != 0 ||
            resolved.fullPath[archive.size()] != '/') {
            ReportError(TrF("Cannot find \"{0}\" in its archive", e.name));
            return;
        }
        const std::string inner = resolved.fullPath.substr(archive.size() + 1);

        // Initialize on the UI thread: the worker must not be the first
        // caller to build the VirtualFS provider registry.
        UCVFSBridge::Initialize();
        const uint64_t unpackedBytes =
                VirtualFS::VirtualFS_GetArchiveInfo(archive).uncompressedSize;
        std::string root = chooseArchiveRunRoot ? chooseArchiveRunRoot(unpackedBytes)
                                                : std::string();
        if (root.empty()) root = DefaultArchiveRunRoot();
        std::string folder, error;
        if (!CreateArchiveRunFolder(root, folder, error)) {
            ReportError(error);
            return;
        }
        fs::path programPath = PathFromUtf8(folder) / PathFromUtf8(inner);
        programPath.make_preferred();
        const std::string program = PathToUtf8(programPath);
        // The file on disk is what a browser marked as downloaded - for a zip
        // inside a zip, the outer one.
        const std::string downloaded = resolved.realPath;
        const std::string archiveName = RepairLegacyEncodedName(
                PathToUtf8(PathFromUtf8(archive).filename()));
        const std::string programName = e.name;
        auto detail = std::make_shared<std::string>();   // see ReportExtractionProblem

        StartArchiveJob(Tr("Extract and Run"),
                        TrF("Unpacking \"{0}\" to run \"{1}\"", archiveName, programName),
                        folder, /*packing=*/false,
                        [archive, folder, root, downloaded, detail](
                                const ArchiveProgressReporter& report) {
            // Folders an earlier run left behind - its program still ran when
            // the application closed - go once nothing holds them. Swept on
            // the worker: it is file system work, and can be slow.
            SweepArchiveRunFolders(root);
            const bool ok = UCVFSBridge::ExtractArchive(archive, folder,
                    [&report](uint64_t done, uint64_t total, const std::string& file) {
                return report(done, total, file);
            }, detail.get());
            CopyDownloadMarking(downloaded, folder);
            return ok;
        },
                        [this, folder, program, programName, archive, detail](
                                bool ok, bool cancelled) {
            if (cancelled) {
                RemoveArchiveRunFolder(folder);
                return;
            }
            // An archive unpacked only in part is reported, and the program
            // still started when it was among what did unpack: what was held
            // back were entries that would have been written outside the
            // folder, which a well-made archive does not contain anyway.
            if (!ok) ReportExtractionProblem(archive, *detail);
            std::error_code ec;
            if (!fs::is_regular_file(PathFromUtf8(program), ec)) {
                if (ok) ReportError(TrF("\"{0}\" could not be unpacked", programName));
                RemoveArchiveRunFolder(folder);
                return;
            }
            StartExtractedProgram(folder, program);
        },
                        ArchiveJobLook{.from = archiveName});
#else
        (void)e;
        ReportError(Tr("Extract and Run needs the VirtualFS module, which this program was built without."));
#endif
    }

    void UltraCanvasFilerWidget::StartExtractedProgram(const std::string& folder,
                                                       const std::string& programPath) {
        // Its own folder is where a program looks for what came with it.
        const std::string workingDirectory =
                PathToUtf8(PathFromUtf8(programPath).parent_path());
        std::string error;
        ShowLaunchPointer();
        std::unique_ptr<WatchedProcess> process =
                LaunchWatchedProgram(programPath, workingDirectory, error);
        if (!process) {
            ReportError(error);
            RemoveArchiveRunFolder(folder);
            return;
        }
        RecordArchiveRunProcess(folder, process->GetProcessId());
        archiveRuns.push_back(ArchiveRun{std::move(process), folder});
        if (archiveRunTimer == InvalidTimerId) {
            if (auto* app = UltraCanvasApplication::GetInstance()) {
                archiveRunTimer = app->StartTimer(kArchiveRunPollIntervalMs, true,
                                                  [this](TimerId) { PollArchiveRuns(); });
            }
        }
    }

    void UltraCanvasFilerWidget::PollArchiveRuns() {
        for (auto it = archiveRuns.begin(); it != archiveRuns.end();) {
            if (it->process && it->process->IsRunning()) { ++it; continue; }
            it->process.reset();
            // Not removable yet means a file in it is still open - a program
            // that slipped out of the watch is still using it. Asked again on
            // the next tick.
            if (RemoveArchiveRunFolder(it->folder)) it = archiveRuns.erase(it);
            else ++it;
        }
        if (archiveRuns.empty() && archiveRunTimer != InvalidTimerId) {
            if (auto* app = UltraCanvasApplication::GetInstance())
                app->StopTimer(archiveRunTimer);
            archiveRunTimer = InvalidTimerId;
        }
    }

    // ===== LAYOUT =====
    Rect2Di UltraCanvasFilerWidget::ContentBounds() const {
        auto b = GetLocalBounds();
        int pad = style.outerPadding;
        return Rect2Di(static_cast<int>(b.x) + pad, static_cast<int>(b.y) + pad,
                       std::max(0, static_cast<int>(b.width) - 2 * pad),
                       std::max(0, static_cast<int>(b.height) - 2 * pad
                                   - InfoBarHeight()));
    }

    int UltraCanvasFilerWidget::ThumbnailEdge() const {
        switch (viewType) {
            case FilerViewType::ThumbnailsSmall:     return style.thumbnailSmall;
            case FilerViewType::ThumbnailsMedium:    return style.thumbnailMedium;
            case FilerViewType::ThumbnailsBig:       return style.thumbnailBig;
            case FilerViewType::ThumbnailsMaximized: return style.thumbnailMaximized;
            default:                                 return style.thumbnailMedium;
        }
    }

    void UltraCanvasFilerWidget::EnsureLayout() {
        auto b = GetLocalBounds();
        int w = static_cast<int>(b.width), h = static_cast<int>(b.height);
        if (!layoutValid || w != lastAreaW || h != lastAreaH) {
            // A changed display area reflows the view, so the scroll offset
            // has to be re-derived instead of kept (see ScrollAnchor): note
            // which entry the viewport is anchored to while the old layout is
            // still there, and put it back once the new one is built. Only a
            // resize does this — a relayout at an unchanged size comes from a
            // rescan or a view switch, which bring their own scroll position.
            const bool resized = lastAreaW >= 0 && lastAreaH >= 0
                                 && (w != lastAreaW || h != lastAreaH);
            ScrollAnchor anchor;
            if (resized) anchor = CaptureScrollAnchor();
            lastAreaW = w;
            lastAreaH = h;
            RecomputeLayout();
            layoutValid = true;
            RestoreScrollAnchor(anchor);
        }
        // The hidden-items strip stands down in a display too short to hold
        // both it and the files, so its button follows the display's height -
        // which changes with no rescan to hang the update on.
        // The gear follows onHiddenNoticeSettings, which a host may set after
        // the notice is already up.
        const bool noticeUp = HiddenNoticeVisible();
        const bool gearWanted = noticeUp && static_cast<bool>(onHiddenNoticeSettings);
        if (noticeUp != (hiddenNoticeButton && hiddenNoticeButton->IsVisible()) ||
            gearWanted != (hiddenNoticeSettingsButton &&
                           hiddenNoticeSettingsButton->IsVisible()))
            UpdateHiddenNoticeButton();
        // A reveal requested while a resize was still in flight (see
        // EnsureSelectionVisible) is applied here, against the settled layout.
        if (pendingRevealEntry >= 0) {
            size_t idx = static_cast<size_t>(pendingRevealEntry);
            pendingRevealEntry = -1;
            ScrollEntryIntoView(idx);
        }
    }

    void UltraCanvasFilerWidget::RecomputeLayout() {
        ++layoutGeneration;      // see RefreshHoverState()
        items.clear();
        detailsColumns.clear();
        captionLinesMeasured = true;   // only the thumbnail grid measures names
        contentWidth = contentHeight = 0;
        Rect2Di area = ContentBounds();
        if (area.width <= 0 || area.height <= 0) return;

        switch (viewType) {
            case FilerViewType::Details:   LayoutDetails(area); break;
            case FilerViewType::List:      LayoutList(area); break;
            case FilerViewType::ThumbnailsSmall:
            case FilerViewType::ThumbnailsMedium:
            case FilerViewType::ThumbnailsBig:
            case FilerViewType::ThumbnailsMaximized:
                LayoutThumbnails(area);
                break;
            case FilerViewType::BarSize:   LayoutBarSize(area); break;
            case FilerViewType::TreeMap:   LayoutTreeMap(area); break;
            case FilerViewType::GourceTree:
            case FilerViewType::View3D:
                contentHeight = area.height;   // placeholder page, no scrolling
                break;
        }
        ClampScroll();
    }

    // The Details table description: the Name column is flexible (it absorbs
    // whatever the others leave), the rest carry the widths the splitters edit.
    // Ordered exactly like FilerDetailsColumn.
    const UltraCanvasFilerWidget::DetailsColumnSpec
            UltraCanvasFilerWidget::kDetailsColumnSpecs[kFilerDetailsColumnCount] = {
        {FilerDetailsColumn::Name,         FilerSortField::Name,         "Name",     260, false, true},
        {FilerDetailsColumn::Path,         FilerSortField::Name,         "Path",     220, false, false},
        {FilerDetailsColumn::Size,         FilerSortField::Size,         "Size",     90,  true,  true},
        {FilerDetailsColumn::Type,         FilerSortField::Type,         "Type",     130, false, true},
        {FilerDetailsColumn::ModifiedDate, FilerSortField::ModifiedDate, "Modified", 150, false, true},
        {FilerDetailsColumn::CreatedDate,  FilerSortField::CreatedDate,  "Created",  150, false, true},
        {FilerDetailsColumn::Attributes,   FilerSortField::Name,         "Attr",     55,  false, false},
        {FilerDetailsColumn::Info,         FilerSortField::Name,         "Info",     120, false, false},
    };

    // A Details column's heading in the language shown (the table above
    // keeps the English, read before any language is loaded).
    std::string UltraCanvasFilerWidget::DetailsColumnTitle(FilerDetailsColumn id) {
        switch (id) {
            case FilerDetailsColumn::Name:         return Tr("Name");
            case FilerDetailsColumn::Path:         return Tr("Path");
            case FilerDetailsColumn::Size:         return Tr("Size");
            case FilerDetailsColumn::Type:         return Tr("Type");
            case FilerDetailsColumn::ModifiedDate: return Tr("Modified");
            case FilerDetailsColumn::CreatedDate:  return Tr("Created");
            case FilerDetailsColumn::Attributes:   return TrC("column", "Attr");
            case FilerDetailsColumn::Info:         return TrC("column", "Info");
        }
        return std::string();
    }

    void UltraCanvasFilerWidget::EnsureDetailsColumnWidths() {
        if (detailsColumnWidths.size() == kFilerDetailsColumnCount) return;
        detailsColumnWidths.assign(kFilerDetailsColumnCount, 0);
        for (size_t i = 0; i < kFilerDetailsColumnCount; ++i)
            detailsColumnWidths[i] = kDetailsColumnSpecs[i].defaultWidth;
    }

    std::vector<size_t> UltraCanvasFilerWidget::VisibleDetailsSpecIndices() const {
        std::vector<size_t> vis;
        vis.reserve(kFilerDetailsColumnCount);
        for (size_t i = 0; i < kFilerDetailsColumnCount; ++i) {
            if (!fileListMode &&
                kDetailsColumnSpecs[i].id == FilerDetailsColumn::Path)
                continue;
            if (i != 0 && (hiddenDetailsColumns & (1u << i))) continue;
            vis.push_back(i);
        }
        return vis;
    }

    void UltraCanvasFilerWidget::LayoutDetails(const Rect2Di& area) {
        EnsureDetailsColumnWidths();
        const std::vector<size_t> vis = VisibleDetailsSpecIndices();
        // While it is flexible, the name column absorbs whatever the
        // (splitter-resized) rest leaves, so the table spans the widget. Once
        // a PushFollowing drag has pinned it, every column keeps its own
        // width and a table wider than the view scrolls sideways.
        if (detailsNameFlexible) {
            int othersTotal = 0;
            for (size_t k = 1; k < vis.size(); ++k)
                othersTotal += detailsColumnWidths[vis[k]];
            detailsColumnWidths[0] = std::max(kMinNameColumnWidth,
                                              area.width - othersTotal - kScrollbarGutter);
        }

        int x = area.x;
        for (size_t k = 0; k < vis.size(); ++k) {
            const DetailsColumnSpec& spec = kDetailsColumnSpecs[vis[k]];
            DetailsColumn c;
            c.id = spec.id;
            c.field = spec.field;
            c.title = DetailsColumnTitle(spec.id);
            c.x = x;
            c.width = detailsColumnWidths[vis[k]];
            c.rightAligned = spec.rightAligned;
            c.sortable = spec.sortable;
            detailsColumns.push_back(c);
            x += c.width;
        }

        // A row spans the table, and at least the view: the strip right of
        // a table narrower than the widget still selects and opens the entry.
        const int tableWidth = x - area.x;
        const int rowWidth = std::max(tableWidth, area.width - kScrollbarGutter);
        int rowH = style.detailsRowHeight;
        int y = area.y + detailsHeaderHeight;
        for (size_t i = 0; i < entries.size(); ++i) {
            ItemLayout it;
            it.entryIndex = i;
            it.rect = Rect2Di(area.x, y, rowWidth, rowH);
            it.imageRect = Rect2Di(area.x + 4 + FavoriteMarkGutter(), y + 3,
                                   rowH - 6, rowH - 6);
            items.push_back(it);
            y += rowH;
        }
        // Wide enough that the last scroll position puts the table's right
        // edge where an exactly fitting table has it; no wider than the view
        // (no sideways scrolling) while the table fits.
        contentWidth = std::max(area.width,
                                tableWidth + kScrollbarGutter + 2 * style.outerPadding);
        contentHeight = y + style.outerPadding;
    }

    void UltraCanvasFilerWidget::LayoutList(const Rect2Di& area) {
        int rowH = style.listRowHeight;
        int colW = std::max(kMinListColumnWidth, style.listColumnWidth);
        int gap = kListColumnGap;
        int rowsPerColumn = std::max(1, area.height / rowH);
        for (size_t i = 0; i < entries.size(); ++i) {
            int col = static_cast<int>(i) / rowsPerColumn;
            int row = static_cast<int>(i) % rowsPerColumn;
            ItemLayout it;
            it.entryIndex = i;
            it.rect = Rect2Di(area.x + col * (colW + gap), area.y + row * rowH,
                              colW, rowH);
            it.imageRect = Rect2Di(it.rect.x + 2 + FavoriteMarkGutter(),
                                   it.rect.y + 2, rowH - 4, rowH - 4);
            items.push_back(it);
        }
        int cols = (static_cast<int>(entries.size()) + rowsPerColumn - 1)
                   / std::max(1, rowsPerColumn);
        contentWidth = cols * (colW + gap) - gap + 2 * style.outerPadding;
        contentHeight = area.height;
    }

    void UltraCanvasFilerWidget::LayoutThumbnails(const Rect2Di& area) {
        int edge = ThumbnailEdge();
        int gap = style.tileGap;
        // The name occupies the caption band (one line, more when a name in the
        // row wraps); each enabled dataset field adds one line below it
        // (reserved uniformly so the grid stays aligned).
        int datasetH = DatasetLineCount() * DatasetLineHeight();
        int tileW = edge;
        int scrollbarGutter = 10;
        int availW = area.width - scrollbarGutter;
        int cols = std::max(1, (availW + gap) / (tileW + gap));
        // Flexible tile widths (Explorer-style): the leftover strip on the
        // right — too narrow for one more column — is folded into the tiles,
        // so the row always fills the width and resizing stretches the cells
        // smoothly until the next column fits. Only the cell widens (the
        // caption gets the room); the image box keeps the square edge (see
        // below), so decode sizes — and the async thumbnail cache keyed on
        // them — are unaffected. The division remainder (< cols px) stays on
        // the right so all columns are equally wide.
        if (flexibleTileWidths)
            tileW = std::max(tileW, (availW - (cols - 1) * gap) / cols);
        size_t n = entries.size();

        // Wrapping needs text metrics. Outside a render pass the widget may not
        // be on a window yet: captions then stay single-line and the first
        // Render() rebuilds the layout with real measurements.
        int maxNameLines = CaptionLineLimit();
        IRenderContext* mctx = measureContext ? measureContext : GetRenderContext();
        captionLinesMeasured = (mctx != nullptr);
        if (mctx && maxNameLines > 1) {
            mctx->PushState();
            FontStyle nameFont;
            nameFont.fontFamily = style.fontFamily;
            nameFont.fontSize = style.smallFontSize;
            mctx->SetFontStyle(nameFont);
        } else {
            mctx = nullptr;
        }

        // Rows are laid out one grid line at a time so each can take its own
        // height. A row's image band is the tallest thumbnail actually shown in
        // it: any full-height item (folder / glyph / portrait or not-yet-measured
        // image) keeps the whole row at the square edge, and only a row whose
        // every tile is a shorter landscape image shrinks to close the gap.
        int y = area.y;
        for (size_t rowStart = 0; rowStart < n; rowStart += static_cast<size_t>(cols)) {
            size_t rowEnd = std::min(n, rowStart + static_cast<size_t>(cols));
            int rowImageH = 0;
            for (size_t i = rowStart; i < rowEnd; ++i) {
                rowImageH = std::max(rowImageH, ThumbnailImageHeight(entries[i], edge));
                if (rowImageH >= edge) break;   // pinned to full height already
            }
            if (rowImageH <= 0) rowImageH = edge;
            // Caption band of the row: the deepest wrapped name in it, so every
            // tile of the row keeps the same height and the grid stays aligned.
            int rowNameLines = 1;
            for (size_t i = rowStart; mctx && i < rowEnd; ++i) {
                rowNameLines = std::max(rowNameLines,
                                        CaptionLinesFor(mctx,
                                                        DisplayNameOf(entries[i]),
                                                        tileW - 8));
                if (rowNameLines >= maxNameLines) break;
            }
            int tileH = rowImageH + CaptionBandHeight(rowNameLines) + datasetH;
            for (size_t i = rowStart; i < rowEnd; ++i) {
                int col = static_cast<int>(i - rowStart);
                ItemLayout it;
                it.entryIndex = i;
                it.rect = Rect2Di(area.x + col * (tileW + gap), y, tileW, tileH);
                // The image box stays the square edge, centered in the (possibly
                // stretched) cell, so a resize never changes what the decode
                // workers are asked for.
                it.imageRect = Rect2Di(it.rect.x + (tileW - edge) / 2,
                                       it.rect.y, edge, rowImageH);
                it.captionLines = rowNameLines;
                items.push_back(it);
            }
            y += tileH + gap;
        }
        if (mctx) mctx->PopState();
        contentWidth = area.width;
        contentHeight = (n == 0) ? area.height : (y - gap + style.outerPadding);
    }

    void UltraCanvasFilerWidget::LayoutBarSize(const Rect2Di& area) {
        EnsureEffectiveSizes();
        int rowH = style.detailsRowHeight;
        int y = area.y;
        for (size_t i = 0; i < entries.size(); ++i) {
            ItemLayout it;
            it.entryIndex = i;
            it.rect = Rect2Di(area.x, y, area.width - kScrollbarGutter, rowH);
            it.imageRect = Rect2Di(area.x + 4 + FavoriteMarkGutter(), y + 3,
                                   rowH - 6, rowH - 6);
            items.push_back(it);
            y += rowH;
        }
        contentWidth = area.width;
        contentHeight = y + style.outerPadding;
    }

    int UltraCanvasFilerWidget::BarSizeValueWidthFor(IRenderContext* ctx) const {
        if (barSizeValueWidth > 0) return barSizeValueWidth;
        // Auto: the widest value FormatSizeFixed() can produce, so every bar
        // ends at the same x no matter how wide the individual number is. It
        // is remembered because a splitter drag has no render context to
        // measure it with.
        barSizeAutoValueWidth = ctx->GetTextLineDimensions("1023.9 MB").width;
        return barSizeAutoValueWidth;
    }

    // Name column | bar | value column. The name column is what the first
    // splitter drags; the value column is fixed-width (auto or dragged) and
    // right-aligned, and the bar takes what is left between them.
    UltraCanvasFilerWidget::BarSizeColumns
    UltraCanvasFilerWidget::BarSizeColumnsFor(const ItemLayout& item,
                                              int autoValueWidth) const {
        const int rightPad = 14;
        const int labelGap = 8;
        BarSizeColumns c;
        int iconRight = item.imageRect.x + item.imageRect.width;
        c.nameX = iconRight + 6;
        int nameSpan = iconRight - item.rect.x + 6;   // icon + gaps before the name

        int valueW = std::max(kMinColumnWidth, autoValueWidth);
        // Keep name + bar + value inside the row even on a narrow widget.
        int available = std::max(0, item.rect.width - nameSpan - rightPad - labelGap);
        valueW = std::min(valueW, std::max(0, available - kMinBarWidth - kMinColumnWidth));
        int nameW = clampi(barSizeNameWidth, kMinColumnWidth,
                           std::max(kMinColumnWidth, available - valueW - kMinBarWidth));

        c.nameWidth = nameW;
        c.valueWidth = std::max(0, valueW);
        c.valueX = item.rect.x + item.rect.width - rightPad - c.valueWidth;
        c.barX = c.nameX + nameW;
        c.barWidth = c.valueX - labelGap - c.barX;
        return c;
    }

    // Squarified treemap: lay the weighted entries into `area` so every cell's
    // aspect ratio stays close to 1 (Bruls / Huizing / van Wijk).
    void UltraCanvasFilerWidget::LayoutTreeMap(const Rect2Di& area) {
        EnsureEffectiveSizes();
        if (entries.empty()) { contentHeight = area.height; return; }

        std::vector<std::pair<size_t, double>> weighted;
        weighted.reserve(entries.size());
        for (size_t i = 0; i < entries.size(); ++i) {
            weighted.emplace_back(i, double(std::max<uint64_t>(1, entries[i].effectiveSize)));
        }
        std::stable_sort(weighted.begin(), weighted.end(),
                         [](const auto& a, const auto& b) { return a.second > b.second; });

        // Normalize weights to the pixel area.
        double totalWeight = 0;
        for (auto& wp : weighted) totalWeight += wp.second;
        double areaPixels = double(area.width) * double(area.height);
        for (auto& wp : weighted) wp.second *= areaPixels / totalWeight;

        SquarifyRange(weighted, 0, weighted.size(), area);
        contentWidth = area.width;
        contentHeight = area.height;   // treemap always fits the viewport
    }

    void UltraCanvasFilerWidget::SquarifyRange(
            std::vector<std::pair<size_t, double>>& weighted,
            size_t first, size_t last, Rect2Di rect) {
        while (first < last && rect.width > 0 && rect.height > 0) {
            bool horizontal = rect.width >= rect.height;   // row along the short side
            double side = horizontal ? rect.height : rect.width;
            side = std::max(1.0, side);

            // Grow the current row while the worst aspect ratio improves.
            size_t rowEnd = first;
            double rowSum = 0, rowMax = 0, rowMin = 1e300, worst = 1e300;
            while (rowEnd < last) {
                double w = weighted[rowEnd].second;
                double ns = rowSum + w;
                double nMax = std::max(rowMax, w);
                double nMin = std::min(rowMin, w);
                double nWorst = std::max(side * side * nMax / (ns * ns),
                                         ns * ns / (side * side * nMin));
                if (rowEnd > first && nWorst > worst) break;
                rowSum = ns; rowMax = nMax; rowMin = nMin; worst = nWorst;
                ++rowEnd;
            }

            double thickness = rowSum / side;   // row depth in pixels
            double offset = 0;
            for (size_t k = first; k < rowEnd; ++k) {
                double len = weighted[k].second / std::max(1e-9, thickness);
                ItemLayout it;
                it.entryIndex = weighted[k].first;
                if (horizontal) {
                    it.rect = Rect2Di(rect.x, rect.y + int(std::floor(offset)),
                                      std::max(1, int(std::lround(thickness))),
                                      std::max(1, int(std::lround(len))));
                } else {
                    it.rect = Rect2Di(rect.x + int(std::floor(offset)), rect.y,
                                      std::max(1, int(std::lround(len))),
                                      std::max(1, int(std::lround(thickness))));
                }
                it.imageRect = it.rect;
                items.push_back(it);
                offset += len;
            }

            int t = std::max(1, int(std::lround(thickness)));
            if (horizontal) {
                rect.x += t;
                rect.width = std::max(0, rect.width - t);
            } else {
                rect.y += t;
                rect.height = std::max(0, rect.height - t);
            }
            first = rowEnd;
        }
    }

    // ===== SCROLLING =====
    int UltraCanvasFilerWidget::MaxScrollY() const {
        auto b = GetLocalBounds();
        return std::max(0, contentHeight
                           - (static_cast<int>(b.height) - InfoBarHeight()));
    }

    int UltraCanvasFilerWidget::MaxScrollX() const {
        auto b = GetLocalBounds();
        return std::max(0, contentWidth - static_cast<int>(b.width));
    }

    void UltraCanvasFilerWidget::ClampScroll() {
        scrollOffsetY = clampi(scrollOffsetY, 0, MaxScrollY());
        scrollOffsetX = clampi(scrollOffsetX, 0, MaxScrollX());
    }

    // Each animated step writes its eased offset here, so a glide goes through
    // exactly the same clamp and repaint as an instant scroll would.
    void UltraCanvasFilerWidget::BindScrollAnimators() {
        scrollAnimX.Bind([this] { return static_cast<double>(scrollOffsetX); },
                         [this](double v) {
                             scrollOffsetX = static_cast<int>(std::lround(v));
                             ClampScroll();
                             RequestRedraw();
                         });
        scrollAnimY.Bind([this] { return static_cast<double>(scrollOffsetY); },
                         [this](double v) {
                             scrollOffsetY = static_cast<int>(std::lround(v));
                             ClampScroll();
                             RequestRedraw();
                         });
    }

    void UltraCanvasFilerWidget::CancelScrollAnimations() {
        scrollAnimX.Cancel();
        scrollAnimY.Cancel();
    }

    bool UltraCanvasFilerWidget::ScrollsHorizontally() const {
        return IsHorizontal() || viewType == FilerViewType::Details;
    }

    bool UltraCanvasFilerWidget::ScrollsVertically() const {
        return !IsHorizontal();
    }

    UltraCanvasFilerWidget::ScrollbarGeom
    UltraCanvasFilerWidget::ScrollbarGeometry(bool horizontal) const {
        ScrollbarGeom g;
        if (horizontal ? !ScrollsHorizontally() : !ScrollsVertically()) return g;
        auto b = GetLocalBounds();
        constexpr int kBarThickness = 6;
        constexpr int kMinThumb = 30;
        if (horizontal) {
            int maxX = MaxScrollX();
            if (maxX <= 0) return g;
            int y = static_cast<int>(b.y + b.height) - InfoBarHeight()
                    - kBarThickness - 2;
            // Stops short of the vertical bar's column when there is one, so
            // the two thumbs never overlap in the corner.
            int trackW = static_cast<int>(b.width);
            if (ScrollsVertically() && MaxScrollY() > 0) trackW -= kBarThickness + 4;
            trackW = std::max(1, trackW);
            double frac = static_cast<double>(b.width) / std::max(1, contentWidth);
            int thumbW = std::min(trackW, std::max(kMinThumb, static_cast<int>(trackW * frac)));
            int travel = std::max(0, trackW - thumbW);
            int tx = static_cast<int>(b.x) + (maxX > 0 ? travel * scrollOffsetX / maxX : 0);
            g.active = true; g.horizontal = true; g.travel = travel; g.maxScroll = maxX;
            g.track = Rect2Di(static_cast<int>(b.x), y, trackW, kBarThickness);
            g.thumb = Rect2Di(tx, y, thumbW, kBarThickness);
        } else {
            int maxY = MaxScrollY();
            if (maxY <= 0) return g;
            int viewH = static_cast<int>(b.height) - InfoBarHeight();
            int x = static_cast<int>(b.x + b.width) - kBarThickness - 2;
            double frac = static_cast<double>(viewH) / std::max(1, contentHeight);
            int thumbH = std::max(kMinThumb, static_cast<int>(viewH * frac));
            int travel = std::max(0, viewH - thumbH);
            int ty = static_cast<int>(b.y) + (maxY > 0 ? travel * scrollOffsetY / maxY : 0);
            g.active = true; g.horizontal = false; g.travel = travel; g.maxScroll = maxY;
            g.track = Rect2Di(x, static_cast<int>(b.y), kBarThickness, viewH);
            g.thumb = Rect2Di(x, ty, kBarThickness, thumbH);
        }
        return g;
    }

    void UltraCanvasFilerWidget::ScrollThumbTo(int thumbLeadPx, bool horizontal) {
        ScrollbarGeom g = ScrollbarGeometry(horizontal);
        if (!g.active || g.travel <= 0) return;
        // Dragging the thumb positions the view directly: a glide chasing the
        // pointer would lag behind the grabbed thumb.
        CancelScrollAnimations();
        auto b = GetLocalBounds();
        if (g.horizontal) {
            int rel = clampi(thumbLeadPx - static_cast<int>(b.x), 0, g.travel);
            scrollOffsetX = rel * g.maxScroll / g.travel;
        } else {
            int rel = clampi(thumbLeadPx - static_cast<int>(b.y), 0, g.travel);
            scrollOffsetY = rel * g.maxScroll / g.travel;
        }
        ClampScroll();
    }

    void UltraCanvasFilerWidget::EnsureVisible(size_t entryIndex) {
        EnsureLayout();
        ScrollEntryIntoView(entryIndex);
    }

    void UltraCanvasFilerWidget::EnsureSelectionVisible() {
        if (selection.empty()) return;
        // Deferred to the next EnsureLayout() (every Render runs one): when
        // the widget is being resized in the same frame — the UltraFiler
        // preview pane opening narrows the folder display — the reveal then
        // uses the new geometry instead of the stale one.
        pendingRevealEntry = static_cast<int>(selection.front());
        RequestRedraw();
    }

    // Keyboard navigation lands here through EnsureVisible(), so revealing the
    // next entry glides like a wheel notch does. `animated` is false where the
    // scroll position is being re-derived rather than moved — a resize putting
    // the viewport back on its anchor entry, which must not look like a scroll.
    void UltraCanvasFilerWidget::ScrollEntryIntoView(size_t entryIndex, bool animated) {
        for (const ItemLayout& it : items) {
            if (it.entryIndex != entryIndex) continue;
            auto b = GetLocalBounds();
            // Measured against where an in-flight glide is heading, not against
            // the offset it happens to have reached, so a held-down arrow key
            // does not re-reveal what the running glide already has covered.
            if (IsHorizontal()) {
                int from = static_cast<int>(std::lround(scrollAnimX.PendingValue()));
                int target = from;
                if (it.rect.x - from < 0)
                    target = it.rect.x;
                else if (it.rect.x + it.rect.width - from > (int)b.width)
                    target = it.rect.x + it.rect.width - (int)b.width;
                if (animated) scrollAnimX.AnimateTo(target, 0, MaxScrollX());
                else          scrollAnimX.Jump(target, 0, MaxScrollX());
            } else {
                int top = (viewType == FilerViewType::Details) ? detailsHeaderHeight : 0;
                int viewH = static_cast<int>(b.height) - InfoBarHeight();
                int from = static_cast<int>(std::lround(scrollAnimY.PendingValue()));
                int target = from;
                if (it.rect.y - from < top)
                    target = it.rect.y - top;
                else if (it.rect.y + it.rect.height - from > viewH)
                    target = it.rect.y + it.rect.height - viewH;
                if (animated) scrollAnimY.AnimateTo(target, 0, MaxScrollY());
                else          scrollAnimY.Jump(target, 0, MaxScrollY());
            }
            break;
        }
    }

    UltraCanvasFilerWidget::ScrollAnchor
    UltraCanvasFilerWidget::CaptureScrollAnchor() const {
        ScrollAnchor anchor;
        if (items.empty()) return anchor;
        auto b = GetLocalBounds();
        const bool horizontal = IsHorizontal();
        // The band a file can actually be seen in: the widget minus the info
        // bar, and minus the Details header the rows scroll under.
        const int viewLead = (!horizontal && viewType == FilerViewType::Details)
                                ? detailsHeaderHeight : 0;
        const int viewEnd  = horizontal
                                ? static_cast<int>(b.width)
                                : static_cast<int>(b.height) - InfoBarHeight();
        if (viewEnd <= viewLead) return anchor;

        for (const ItemLayout& it : items) {
            const int lead = horizontal ? it.rect.x - scrollOffsetX
                                        : it.rect.y - scrollOffsetY;
            const int size = horizontal ? it.rect.width : it.rect.height;
            if (lead + size <= viewLead || lead >= viewEnd) continue;  // off screen
            const bool selected = std::find(selection.begin(), selection.end(),
                                            it.entryIndex) != selection.end();
            if (!anchor.valid || selected) {
                anchor.valid = true;
                anchor.entryIndex = it.entryIndex;
                anchor.offset = lead;
            }
            // The first visible entry only holds the place until a selected
            // one turns up on screen — that one is the reference (it is what
            // the preview pane shows, and what the user is working with).
            if (selected) break;
        }
        return anchor;
    }

    void UltraCanvasFilerWidget::RestoreScrollAnchor(const ScrollAnchor& anchor) {
        if (!anchor.valid) return;
        for (const ItemLayout& it : items) {
            if (it.entryIndex != anchor.entryIndex) continue;
            // The viewport is being put back where it already was against a
            // rebuilt layout, so it lands at once — animating it would read as
            // the folder sliding about while the window is resized.
            CancelScrollAnimations();
            if (IsHorizontal()) scrollOffsetX = it.rect.x - anchor.offset;
            else                scrollOffsetY = it.rect.y - anchor.offset;
            ClampScroll();
            // Putting it back at the same offset can leave it hanging over an
            // edge when the reflow changed its size (a wrapped caption, a
            // taller row) or when the clamp pulled the scroll back at the end
            // of the content, so finish with the usual reveal.
            ScrollEntryIntoView(anchor.entryIndex, false);
            return;
        }
    }

    // ===== RENDER =====
    void UltraCanvasFilerWidget::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        UltraCanvasUIElement::Render(ctx, dirtyRect);
        // Tile heights depend on measured names, so hand the layout the context
        // of this pass; a layout that ran without one is redone here.
        measureContext = ctx;
        if (!captionLinesMeasured) InvalidateFilerLayout();
        EnsureLayout();
        measureContext = nullptr;
        // The layout has settled for this frame: if it (or the scroll offset)
        // moved a different file under a standing cursor, the hover follows it
        // here, before anything is drawn with it.
        RefreshHoverState();
        // What this frame asks the host-icon cache for is what is on screen.
        BeginHostIconFrame();

        auto lb = GetLocalBounds();
        Rect2Di bounds(static_cast<int>(lb.x), static_cast<int>(lb.y),
                       static_cast<int>(lb.width), static_cast<int>(lb.height));

        DrawViewContent(ctx, bounds);
        ReportSelectionInfoChange();

        // The name filter's "no matches" action button is a real child
        // element this self-rendered view must draw itself; placed fresh each
        // frame so it stays centered through resizes.
        if (filterEmptyButton && filterEmptyButton->IsVisible()) {
            PositionFilterEmptyButton(ctx);
            Rect2Df b = filterEmptyButton->GetBounds();
            ctx->PushState();
            ctx->ClipRect(Rect2Dd(lb.x, lb.y, lb.width, lb.height));
            ctx->Translate(Point2Df(b.x, b.y));
            filterEmptyButton->Render(ctx, Rect2Df(0, 0, b.width, b.height));
            ctx->PopState();
        }

        // The hidden-items line along the foot of the file area: the count as
        // text, plus the real button children (Show hidden files, and the
        // gear when the host has settings for it) placed and drawn here.
        if (HiddenNoticeVisible()) {
            PositionHiddenNoticeButton(ctx);
            DrawHiddenItemsNotice(ctx);
            for (UltraCanvasButton* nb : { hiddenNoticeButton.get(),
                                           hiddenNoticeSettingsButton.get() }) {
                if (!nb || !nb->IsVisible()) continue;
                Rect2Df hb = nb->GetBounds();
                ctx->PushState();
                ctx->ClipRect(Rect2Dd(lb.x, lb.y, lb.width, lb.height));
                ctx->Translate(Point2Df(hb.x, hb.y));
                nb->Render(ctx, Rect2Df(0, 0, hb.width, hb.height));
                ctx->PopState();
            }
        }

        // A remote folder being fetched or updated: the bar along the foot of
        // the file area, over whatever it shows.
        if (!listingPendingStatus.empty()) DrawListingPendingBar(ctx, bounds);

        // The inline rename editor is a child element the self-rendered view
        // must draw itself (the widget's Render never paints children). Placed
        // fresh each frame so it tracks scrolling and relayouts of its item.
        if (renamingIndex >= 0 && renameInput) {
            PositionRenameInput();
            Rect2Df b = renameInput->GetBounds();
            ctx->PushState();
            ctx->ClipRect(Rect2Dd(lb.x, lb.y, lb.width, lb.height));
            ctx->Translate(Point2Df(b.x, b.y));
            renameInput->Render(ctx, Rect2Df(dirtyRect.x - b.x, dirtyRect.y - b.y,
                                             dirtyRect.width, dirtyRect.height));
            ctx->PopState();
        }

        // Modal overlay painted last so it sits above the folder view and chrome.
        if (compressDlg.active) DrawCompressDialog(ctx, bounds);
    }

    void UltraCanvasFilerWidget::DrawViewContent(IRenderContext* ctx,
                                                 const Rect2Di& bounds) {
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(bounds));
        ctx->SetFillPaint(style.backgroundColor);
        ctx->FillRectangle(Rect2Dd(bounds));

        iconMenuHits.clear();
        columnSplitters.clear();
        // Refreshed per drawn item; only the items the last frame painted can
        // be hovered, so their flags are always the current ones.
        if (nameTruncated.size() != entries.size())
            nameTruncated.assign(entries.size(), 0);
        // Selection membership per entry for this paint (see frameSelected).
        frameSelected.assign(entries.size(), 0);
        for (size_t idx : selection)
            if (idx < frameSelected.size()) frameSelected[idx] = 1;

        if (viewType == FilerViewType::GourceTree) {
            DrawPlaceholderView(ctx, bounds,
                                "Force-directed tree view (Gource) — to be implemented");
            DrawSelectionInfoBar(ctx, bounds);
            ctx->PopState();
            return;
        }
        if (viewType == FilerViewType::View3D) {
            DrawPlaceholderView(ctx, bounds, "3D view — to be implemented");
            DrawSelectionInfoBar(ctx, bounds);
            ctx->PopState();
            return;
        }

        if (entries.empty()) {
            if (currentPath.empty() && !fileListMode) {
                // No folder was ever set - a programmatic state, not an
                // attention-worthy one.
                ctx->SetTextPaint(style.secondaryTextColor);
                FontStyle fsty;
                fsty.fontFamily = style.fontFamily;
                fsty.fontSize = style.fontSize;
                ctx->SetFontStyle(fsty);
                ctx->DrawTextInRect("(no folder)", Rect2Dd(bounds));
            } else if (!nameFilter.empty()) {
                // The filter hid everything; the host's escalation button
                // (e.g. "Search in sub folders") is drawn under this by
                // Render.
                DrawEmptyState(ctx, bounds,
                               "No matches for \"" + nameFilter + "\"");
            } else if (typeFilteredCount > 0 &&
                       fileTypeFilterMode == FilerTypeFilterMode::Hide) {
                // The folder has files, just none of the type the host asked
                // for - "Folder is empty!" would send the user elsewhere.
                DrawEmptyState(ctx, bounds, "No files of the chosen type");
            } else if (!listingPendingStatus.empty()) {
                // A remote folder still on its way: not "empty", which it may
                // well not be. Nothing over the area - the bar along its foot
                // (Render) says it is coming, the host's status line what it
                // waits for.
            } else if (!listingFailureNotice.empty()) {
                DrawEmptyState(ctx, bounds, listingFailureNotice);
            } else {
                DrawEmptyState(ctx, bounds,
                               !fileListMode ? std::string("Folder is empty!")
                               : fileListEmptyMessage.empty() ? std::string("No entries")
                                                              : fileListEmptyMessage);
            }
            DrawSelectionInfoBar(ctx, bounds);
            ctx->PopState();
            return;
        }

        // Scrolled content. Every drawn tile records the decode it wants;
        // the prefetch pass below adds the next screenful, and the commit
        // rebuilds the worker queue from exactly that set.
        thumbFrameWants.clear();
        ctx->PushState();
        ctx->Translate(-scrollOffsetX, -scrollOffsetY);
        // Except for the treemap, `items` is ordered along the scroll axis
        // (rows top-down, List columns left-to-right), so the loop can stop at
        // the first item past the viewport instead of testing every entry of
        // a large folder each frame.
        const bool xOrdered = IsHorizontal();
        const bool ordered = viewType != FilerViewType::TreeMap;
        for (const ItemLayout& item : items) {
            int top = item.rect.y - scrollOffsetY;
            int left = item.rect.x - scrollOffsetX;
            if (ordered) {
                if (!xOrdered && top > bounds.y + bounds.height) break;
                if (xOrdered && left > bounds.x + bounds.width) break;
            }
            if (top + item.rect.height < bounds.y || top > bounds.y + bounds.height) continue;
            if (left + item.rect.width < bounds.x || left > bounds.x + bounds.width) continue;
            bool hov = (static_cast<int>(item.entryIndex) == hoveredIndex);
            // A file the type filter does not ask for (ShowDimmed) is drawn
            // greyed out as a whole - name, columns, icon or thumbnail, the
            // badges on it - through the context's global alpha, the way a
            // disabled button fades its icon. Hidden-mode filtering never
            // gets here: those entries are not in the listing.
            const bool dimmed = IsDimmedEntry(entries[item.entryIndex]);
            if (dimmed) {
                ctx->PushState();
                ctx->SetAlpha(dimmedEntryOpacity);
            }
            // A favorite's highlight goes under the item (a fill, a shade)
            // and over it (a border); the name colours a fill set are put
            // back once the item is drawn.
            const bool favorite = favoriteMarkProvider && favoriteMarkProvider(entries[item.entryIndex]);
            const Color savedText = style.textColor;
            const Color savedSecondary = style.secondaryTextColor;
            const bool inked = favorite && DrawFavoriteHighlightUnder(ctx, item);
            switch (viewType) {
                case FilerViewType::Details: DrawDetailsRow(ctx, item, hov); break;
                case FilerViewType::List:    DrawListItem(ctx, item, hov); break;
                case FilerViewType::BarSize: DrawBarSizeRow(ctx, item, hov); break;
                case FilerViewType::TreeMap: DrawTreeMapCell(ctx, item, hov); break;
                default:                     DrawThumbnailTile(ctx, item, hov); break;
            }
            if (inked) {
                style.textColor = savedText;
                style.secondaryTextColor = savedSecondary;
            }
            if (favorite) {
                DrawFavoriteHighlightOver(ctx, item);
                if (favoriteHeartShown) DrawFavoriteMark(ctx, item);
            }
            if (dimmed) ctx->PopState();
            // Ghost entries that are pending a "cut": wash the tile toward the
            // background so it reads as dimmed until the move is pasted.
            if (IsCutEntry(entries[item.entryIndex])) {
                Color wash = style.backgroundColor;
                wash.a = 150;
                ctx->SetFillPaint(wash);
                ctx->FillRoundedRectangle(Rect2Dd(item.rect), 5);
            }
        }
        ctx->PopState();

        PrefetchThumbnails(ctx, bounds);
        CommitThumbnailWants();
        CommitFolderPeekWants();
        CommitTextPreviewWants();

        if (viewType == FilerViewType::Details) DrawDetailsHeader(ctx, bounds);
        DrawColumnSplitters(ctx, bounds);
        // Hover icon menu on top of its item. It is painted after the column
        // dividers because in the List and BarSize views those run down the
        // whole height of the entries, straight through the spot at the
        // item's right end where the buttons sit — painted with the items,
        // the menu ended up behind the divider line. It stays in the scrolled
        // space so it tracks the item (hit rects are recorded in content
        // space), and under the Details header, which a row can be scrolled
        // beneath.
        if (hoverIconMenu && hoveredIndex >= 0 && renamingIndex < 0 &&
            viewType != FilerViewType::TreeMap) {
            for (const ItemLayout& item : items) {
                if (static_cast<int>(item.entryIndex) != hoveredIndex) continue;
                Rect2Di clip = bounds;
                if (viewType == FilerViewType::Details) {
                    int headerBottom = ContentBounds().y + detailsHeaderHeight;
                    clip.height = std::max(0, clip.y + clip.height - headerBottom);
                    clip.y = headerBottom;
                }
                ctx->PushState();
                ctx->ClipRect(Rect2Dd(clip));
                ctx->Translate(-scrollOffsetX, -scrollOffsetY);
                DrawHoverIconMenu(ctx, item);
                ctx->PopState();
                break;
            }
        }
        DrawScrollbar(ctx);
        DrawSelectionInfoBar(ctx, bounds);
        // Drop-folder highlight above the whole view (including chrome); the
        // badge travels on the window overlay so it survives the widget border.
        // A drag from elsewhere over this view is framed the same way.
        if (draggingItems || incomingDropActive) DrawDragFeedback(ctx, bounds);
        // Rubber-band rectangle of a running drag selection.
        if (marqueeActive) DrawMarquee(ctx);
        ctx->PopState();
    }

    void UltraCanvasFilerWidget::DrawDragFeedback(IRenderContext* ctx,
                                                  const Rect2Di& bounds) {
        // The folder the drop would land in, framed like a selected item: for
        // this view's own drag, or for one from elsewhere passing over it.
        const int folder = draggingItems ? dragDropFolderIndex : incomingDropFolderIndex;
        if (folder >= 0) {
            for (const ItemLayout& it : items) {
                if (static_cast<int>(it.entryIndex) != folder) continue;
                Rect2Di r(it.rect.x - scrollOffsetX, it.rect.y - scrollOffsetY,
                          it.rect.width, it.rect.height);
                Color fillc = style.selectionColor; fillc.a = 130;
                ctx->SetFillPaint(fillc);
                ctx->FillRoundedRectangle(Rect2Dd(r), 6);
                ctx->SetStrokePaint(style.selectionBorderColor);
                ctx->SetStrokeWidth(2.5f);
                ctx->DrawRoundedRectangle(Rect2Dd(r), 6);
                break;
            }
        } else if (incomingDropActive && !draggingItems) {
            // From elsewhere, over no folder: the drop lands in the folder this
            // view shows, so the view itself is framed - the files' new home
            // is visible before the button goes up, not guessed afterwards.
            Rect2Dd frame(bounds.x + 1.5, bounds.y + 1.5,
                          std::max(0, bounds.width - 3), std::max(0, bounds.height - 3));
            ctx->SetStrokePaint(style.selectionBorderColor);
            ctx->SetStrokeWidth(2.5f);
            ctx->DrawRoundedRectangle(frame, 6);
        }

        // The badge that follows the cursor is NOT drawn here: it has to stay
        // visible after the cursor leaves this widget, and an element cannot
        // paint outside its own bounds. It goes onto the window's drag overlay
        // instead (UpdateDragOverlay → DrawDragBadge).
    }

    void UltraCanvasFilerWidget::DrawDragBadge(IRenderContext* ctx,
                                               const Rect2Di& badgeRect) {
        // The dragged entry's icon plus its name (or the item count), so it is
        // always visible what is being carried. Window coordinates.
        if (dragLabel.empty()) return;
        const int iconSz = 20, padX = 8, padY = 6, gap = 6;

        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.smallFontSize;
        ctx->PushState();
        ctx->SetFontStyle(fsty);
        std::string label = EllipsizeText(ctx, dragLabel, 220);
        Size2Di ts = ctx->GetTextLineDimensions(label);

        Color back = style.backgroundColor; back.a = 235;
        ctx->SetFillPaint(back);
        ctx->FillRoundedRectangle(Rect2Dd(badgeRect), 5);
        ctx->SetStrokePaint(style.selectionBorderColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRoundedRectangle(Rect2Dd(badgeRect), 5);

        DrawEntryIcon(ctx, dragLeadEntry,
                      Rect2Di(badgeRect.x + padX,
                              badgeRect.y + (badgeRect.height - iconSz) / 2,
                              iconSz, iconSz));
        ctx->SetFontStyle(fsty);
        ctx->SetTextPaint(style.textColor);
        ctx->DrawText(label,
                      Point2Dd(badgeRect.x + padX + iconSz + gap,
                               badgeRect.y + (badgeRect.height - ts.height) / 2.0));
        ctx->PopState();
    }

    void UltraCanvasFilerWidget::DrawPlaceholderView(IRenderContext* ctx,
                                                     const Rect2Di& bounds,
                                                     const std::string& message) {
        ctx->SetTextPaint(style.secondaryTextColor);
        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.fontSize + 2;
        ctx->SetFontStyle(fsty);
        ctx->DrawTextInRect(message, Rect2Dd(bounds));
    }

    Rect2Di UltraCanvasFilerWidget::ListingPendingBarRect(const Rect2Di& bounds) const {
        // Along the foot of the file area, just above the info bar (and the
        // hidden-items strip): where the eye goes for "more is coming" without
        // anything covering a file.
        const int height = 3;
        return Rect2Di(bounds.x, bounds.y + bounds.height - InfoBarHeight() - height,
                       bounds.width, height);
    }

    void UltraCanvasFilerWidget::DrawListingPendingBar(IRenderContext* ctx,
                                                       const Rect2Di& bounds) {
        // The ticker keeps it sliding and re-asks the host for its words.
        StartListingPendingTicks();
        const Rect2Di bar = ListingPendingBarRect(bounds);
        if (bar.width <= 0 || bar.y < bounds.y) return;
        // A faint track the full width, and over it a segment a quarter of
        // that width sliding in from the left and out at the right, one pass
        // every 1.2 s: a fetch has no total to fill a bar towards, and the
        // movement is what says it is still going.
        Color track = style.loadingBarColor;
        track.a = 50;
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(bar));
        ctx->SetFillPaint(track);
        ctx->FillRectangle(Rect2Dd(bar));
        const double elapsed = std::chrono::duration<double>(
                std::chrono::steady_clock::now() - listingPendingSince).count();
        const double phase = std::fmod(elapsed, 1.2) / 1.2;
        const double segment = std::max(24.0, bar.width / 4.0);
        const double x = bar.x - segment + phase * (bar.width + segment);
        ctx->SetFillPaint(style.loadingBarColor);
        ctx->FillRectangle(Rect2Dd(x, bar.y, segment, bar.height));
        ctx->PopState();
    }

    void UltraCanvasFilerWidget::SetListingPendingStatus(const std::string& status) {
        if (status == listingPendingStatus) return;
        listingPendingStatus = status;
        if (onListingPendingChanged) onListingPendingChanged(listingPendingStatus);
    }

    void UltraCanvasFilerWidget::StartListingPendingTicks() {
        if (listingPendingTimer != InvalidTimerId) return;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        listingPendingSince = std::chrono::steady_clock::now();
        // 40 ms: a smooth slide. Only the bar's strip is repainted, so a
        // folder of thousands of entries shown under it costs no more.
        listingPendingTimer = app->StartTimer(40, true, [this](TimerId) {
            if (listingPendingStatus.empty()) {
                StopListingPendingTicks();
                return;
            }
            // The host's words follow the fetch ("Connecting", then
            // "Reading"...). An empty answer means the data has landed and
            // the host's Refresh() is on its way: the bar stays until that
            // rescan replaces it, rather than flashing "empty".
            if (remoteListingStatus) {
                const std::string now = remoteListingStatus(currentPath);
                if (!now.empty()) SetListingPendingStatus(now);
            }
            const auto lb = GetLocalBounds();
            const Rect2Di bar = ListingPendingBarRect(
                    Rect2Di(static_cast<int>(lb.x), static_cast<int>(lb.y),
                            static_cast<int>(lb.width), static_cast<int>(lb.height)));
            InvalidateRect(Rect2Df(static_cast<float>(bar.x), static_cast<float>(bar.y),
                                   static_cast<float>(bar.width),
                                   static_cast<float>(bar.height)));
        });
    }

    void UltraCanvasFilerWidget::StopListingPendingTicks() {
        if (listingPendingTimer == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance())
            app->StopTimer(listingPendingTimer);
        listingPendingTimer = InvalidTimerId;
    }

    void UltraCanvasFilerWidget::DrawEmptyState(IRenderContext* ctx,
                                                const Rect2Di& bounds,
                                                const std::string& message) {
        // "Nothing to show" notice: an attention icon above the message,
        // vertically centered in the area above the info bar. The icon is a
        // vector-drawn warning triangle, like the icon-menu glyphs, so no
        // icon assets are required.
        Rect2Di area(bounds.x, bounds.y, bounds.width,
                     bounds.height - InfoBarHeight());
        ctx->SetTextPaint(style.secondaryTextColor);
        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.fontSize;
        ctx->SetFontStyle(fsty);

        const int iconEdge = 44;
        const int gap = 10;
        // One centred line per '\n'-separated part of the message.
        std::vector<std::string> lines;
        for (size_t start = 0;;) {
            const size_t nl = message.find('\n', start);
            lines.push_back(message.substr(start, nl == std::string::npos
                                                  ? std::string::npos : nl - start));
            if (nl == std::string::npos) break;
            start = nl + 1;
        }
        Size2Di ts = ctx->GetTextLineDimensions(message.empty() ? std::string(" ") : lines.front());
        const int lineHeight = ts.height + 4;
        const int textHeight = ts.height + lineHeight * static_cast<int>(lines.size() - 1);
        const int blockHeight = iconEdge + gap + textHeight;
        if (area.height < blockHeight + 8) {
            // Too flat for the stacked layout - the centered text alone.
            ctx->DrawTextInRect(message, Rect2Dd(area));
            return;
        }

        const double cx = area.x + area.width / 2.0;
        const int top = area.y + (area.height - blockHeight) / 2;

        // Triangle sitting on the icon box's bottom edge, apex centered.
        const double w = iconEdge;
        const double h = iconEdge * 0.9;
        const double baseY = top + (iconEdge + h) / 2.0;
        ctx->PushState();
        ctx->SetStrokePaint(style.secondaryTextColor);
        ctx->SetStrokeWidth(2.2f);
        ctx->SetLineCap(LineCap::Round);
        ctx->DrawLinePath({Point2Dd(cx, baseY - h),
                           Point2Dd(cx + w / 2.0, baseY),
                           Point2Dd(cx - w / 2.0, baseY)}, true);
        // Exclamation mark: bar + dot, kept clear of the apex and the base.
        ctx->SetStrokeWidth(2.6f);
        ctx->DrawLine(Point2Dd(cx, baseY - h * 0.60),
                      Point2Dd(cx, baseY - h * 0.32));
        ctx->SetFillPaint(style.secondaryTextColor);
        ctx->FillCircle(Point2Dd(cx, baseY - h * 0.16), 2.0);
        ctx->PopState();

        int y = top + iconEdge + gap;
        for (const std::string& line : lines) {
            const int width = ctx->GetTextLineDimensions(line).width;
            ctx->DrawText(line, Point2Dd(cx - width / 2.0, y));
            y += lineHeight;
        }
    }

    namespace {
        // The wrapping itself lives in UltraCanvasTextWrapping.h, which measures
        // text through a callable instead of a render context so it can be
        // unit-tested against a synthetic font (Tests/TextWrapTest.cpp). This
        // is the callable: the width of one line in the context's current font.
        struct ContextMeasure {
            IRenderContext* ctx;
            int operator()(const std::string& s) const {
                return ctx->GetTextLineDimensions(s).width;
            }
        };
    }

    std::string UltraCanvasFilerWidget::EllipsizeText(IRenderContext* ctx,
                                                      const std::string& text,
                                                      int maxWidth) const {
        if (!ctx) return "";
        return TextWrapping::Ellipsize(ContextMeasure{ctx}, text, maxWidth);
    }

    std::string UltraCanvasFilerWidget::TruncateTextToWidth(IRenderContext* ctx,
                                                            const std::string& text,
                                                            int maxWidth) const {
        // Without the trailing "…": in a page preview the marker would be most
        // of what a narrow spreadsheet column has room for.
        if (!ctx) return "";
        return TextWrapping::Truncate(ContextMeasure{ctx}, text, maxWidth);
    }

    std::string UltraCanvasFilerWidget::EllipsizeEntryName(IRenderContext* ctx,
                                                           size_t entryIndex,
                                                           const std::string& name,
                                                           int maxWidth) {
        std::string shown = EllipsizeText(ctx, name, maxWidth);
        if (entryIndex < nameTruncated.size())
            nameTruncated[entryIndex] = (shown != name) ? 1 : 0;
        return shown;
    }

    // ===== WRAPPED CAPTIONS =====
    // Tile captions (thumbnail grids, treemap cells) are only as wide as the
    // tile, which is far less than a file name often needs. Instead of cutting
    // the name off after one line it is broken over up to captionMaxLines
    // lines; only what does not fit even then is dropped, from the front of the
    // last line, so the tail — the extension — always remains readable.
    // Words are kept whole: a name is only broken *inside* a word when it has
    // to be, and a line may run captionOverflowSlack pixels into the caption's
    // inset to keep one whole ("Logo CoderBox" / "with text.png" rather than
    // the "Logo CoderBo" / "x with text.png" the exact fit produced). A
    // PascalCase name counts as the words it is made of, so "UltraCanvas" /
    // "Texter.exe" rather than "UltraCanva" / "sTexter.exe"
    // (captionCamelCaseBreaks).
    // A name that fits its lines completely is then re-broken so the lines
    // come out near equal — "CoderBox" / "compiler.png" rather than the
    // greedy "CoderBox compiler" / ".png" (see UltraCanvasTextWrapping.h).

    int UltraCanvasFilerWidget::CaptionLineLimit() const {
        // No limit is a limit nothing reaches: the wrap stops at the end of
        // the name, long before the line counter would.
        if (style.captionMaxLines <= 0) return std::numeric_limits<int>::max();
        return style.captionMaxLines;
    }

    int UltraCanvasFilerWidget::CaptionOverflowSlack() const {
        if (style.captionOverflowSlack > 0) return style.captionOverflowSlack;
        // Auto: about half a character of the caption font — enough for the
        // one or two glyphs a word is regularly short by, and well inside the
        // 4 px the caption is inset from the tile edge on either side.
        return clampi(static_cast<int>(style.smallFontSize * 0.5f), 2, 6);
    }

    TextWrapping::Options UltraCanvasFilerWidget::CaptionWrapOptions(int lineWidth,
                                                                int maxLines) const {
        TextWrapping::Options o;
        o.lineWidth = lineWidth;
        o.maxLines = std::max(1, maxLines);
        o.breakTolerance = std::max(0, style.captionBreakTolerance);
        o.overflowSlack = CaptionOverflowSlack();
        o.camelCaseBreaks = style.captionCamelCaseBreaks;
        return o;
    }

    std::vector<std::string> UltraCanvasFilerWidget::WrapTextGreedy(
            IRenderContext* ctx, const std::string& text,
            int lineWidth, int maxLines, bool* outTruncated) const {
        if (outTruncated) *outTruncated = false;
        if (!ctx) return {};
        return TextWrapping::WrapGreedy(ContextMeasure{ctx}, text,
                                        CaptionWrapOptions(lineWidth, maxLines),
                                        outTruncated);
    }

    std::vector<std::string> UltraCanvasFilerWidget::WrapText(
            IRenderContext* ctx, const std::string& text,
            int maxWidth, int maxLines, bool* outTruncated) const {
        if (outTruncated) *outTruncated = false;
        if (!ctx) return {};
        return TextWrapping::Wrap(ContextMeasure{ctx}, text,
                                  CaptionWrapOptions(maxWidth, maxLines),
                                  outTruncated);
    }

    std::vector<std::string> UltraCanvasFilerWidget::WrapEntryName(
            IRenderContext* ctx, size_t entryIndex, const std::string& name,
            int maxWidth, int maxLines) {
        bool truncated = false;
        std::vector<std::string> lines = WrapText(ctx, name, maxWidth, maxLines,
                                                  &truncated);
        if (entryIndex < nameTruncated.size())
            nameTruncated[entryIndex] = truncated ? 1 : 0;
        return lines;
    }

    int UltraCanvasFilerWidget::CaptionLinesFor(IRenderContext* ctx,
                                                const std::string& name,
                                                int maxWidth) const {
        int maxLines = CaptionLineLimit();
        if (!ctx || maxLines == 1 || maxWidth <= 0) return 1;
        return TextWrapping::LineCount(ContextMeasure{ctx}, name,
                                       CaptionWrapOptions(maxWidth, maxLines));
    }

    int UltraCanvasFilerWidget::NameLineHeight() const {
        return style.captionLineHeight > 0 ? style.captionLineHeight
                                           : static_cast<int>(style.smallFontSize) + 3;
    }

    int UltraCanvasFilerWidget::CaptionBandHeight(int lines) const {
        return style.captionHeight + (std::max(1, lines) - 1) * NameLineHeight();
    }

    int UltraCanvasFilerWidget::ExtensionBadgeHeight() const {
        if (style.extensionBadgeHeight > 0) return style.extensionBadgeHeight;
        return clampi(static_cast<int>(style.smallFontSize) + 5, 12, 24);
    }

    // ===== THE EXTENSION TAG OF A TILE =====
    // Display > File extensions: "exe" in a dark tag at the foot of the icon
    // box, either alone (Icon) or at the right end of a strip across the box
    // (Bar). It is drawn *over* the box rather than under it, so switching it
    // on never changes a tile's height and never relays out the grid.
    void UltraCanvasFilerWidget::DrawExtensionBadge(IRenderContext* ctx,
                                                    const FilerEntry& e,
                                                    const Rect2Di& box) {
        if (!ctx || extensionBadge == FilerExtensionBadge::NoneBadge) return;
        const std::string tag = ExtensionTagOf(e);
        if (tag.empty()) return;
        const int h = ExtensionBadgeHeight();
        if (box.width < 16 || box.height < h) return;

        ctx->PushState();
        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = std::max(8.0f, style.smallFontSize - 1.0f);
        fsty.fontWeight = FontWeight::Bold;
        ctx->SetFontStyle(fsty);

        const Size2Di ts = ctx->GetTextLineDimensions(tag);
        const int tagW = clampi(ts.width + 10, 16, box.width);
        const int y = box.y + box.height - h;
        if (extensionBadge == FilerExtensionBadge::Bar) {
            ctx->SetFillPaint(style.extensionBarBackground);
            ctx->FillRectangle(Rect2Dd(box.x, y, box.width, h));
        }
        const int tagX = box.x + box.width - tagW;
        ctx->SetFillPaint(style.extensionTagBackground);
        if (extensionBadge == FilerExtensionBadge::Bar)
            ctx->FillRectangle(Rect2Dd(tagX, y, tagW, h));
        else
            ctx->FillRoundedRectangle(Rect2Dd(tagX, y, tagW, h), 3);

        ctx->SetTextPaint(style.extensionTagTextColor);
        ctx->DrawText(tag, Point2Dd(tagX + (tagW - ts.width) / 2.0,
                                    y + (h - ts.height) / 2.0));
        ctx->PopState();
    }

    void UltraCanvasFilerWidget::DrawSelectionState(IRenderContext* ctx,
                                                    const ItemLayout& item,
                                                    bool hovered) {
        bool selected = item.entryIndex < frameSelected.size() &&
                        frameSelected[item.entryIndex];
        if (selected) {
            ctx->SetFillPaint(style.selectionColor);
            ctx->FillRectangle(Rect2Dd(item.rect));
        } else if (hovered) {
            ctx->SetFillPaint(style.hoverColor);
            ctx->FillRectangle(Rect2Dd(item.rect));
        }
    }

    // ===== ASYNC THUMBNAILS =====
    // The decode results are held per (path, size, fit, scale) so the same
    // file can appear at several sizes (details icon vs. thumbnail tile).
    std::string UltraCanvasFilerWidget::ThumbSlotKey(const std::string& path,
                                                     int w, int h,
                                                     ImageFitMode fit,
                                                     float scale) {
        return path + '|' + std::to_string(w) + 'x' + std::to_string(h)
             + '|' + std::to_string(static_cast<int>(fit))
             + '|' + std::to_string(static_cast<int>(scale * 100.0f));
    }

    // The same request, in the form the disk cache keys on. Kept next to
    // ThumbSlotKey because the two must describe the same thing: a tile that
    // asked memory for one geometry and disk for another would miss on disk
    // every time and never notice.
    ThumbnailDiskCache::Request UltraCanvasFilerWidget::DiskCacheRequestFor(
            const ThumbRequest& req) {
        ThumbnailDiskCache::Request out;
        out.sourcePath = req.path;
        out.width = req.w;
        out.height = req.h;
        out.fit = static_cast<int>(req.fit);
        out.scale = req.scale;
        return out;
    }

    std::string UltraCanvasFilerWidget::ThumbSourceFor(const FilerEntry& e) const {
        // Programs show their embedded application icon (.exe / .dll / .ico —
        // Explorer-style), and a shortcut shows the icon it names, which is
        // normally the icon of the program it starts. Not a content preview,
        // so it is not gated by the Display > Thumbnails toggles; an explicit
        // thumbnail still wins below. The cache key is the shortcut's own
        // path, not the icon file's: two shortcuts into the same library can
        // name different icons in it.
        // A bundle is a directory, and the one directory that has an icon of
        // its own to draw.
        // A file on a remote drive is not on this disk: no decoder can open
        // "ultracloud://...", and a video grab waits out its timeout before
        // it gives up - on a background worker that a closing tab has to join.
        // Only a local copy the host supplied is read.
        // That copy - the local file a remote one was uploaded from, or a
        // preview copy fetched before - is then treated as the file itself:
        // what it would show here is what the remote file shows, by the same
        // rules (Display > Thumbnails included), without a byte from the drive.
        if (IsRemoteEntryPath(e.path)) {
            if (e.thumbnailPath.empty() || IsRemoteEntryPath(e.thumbnailPath)) return {};
            FilerEntry local = e;
            local.path = e.thumbnailPath;
            local.thumbnailPath.clear();
            return ThumbSourceFor(local);
        }
        if ((!e.isDirectory || e.isBundle) && e.thumbnailPath.empty() &&
            NativeFileIconAvailable(e.path))
            return e.path;
        // Display > Thumbnails: a switched-off kind (or format) is never read
        // at all.
        if (!ThumbnailEnabledFor(e)) return {};
        if (!e.thumbnailPath.empty()) return e.thumbnailPath;
        switch (PreviewTypeOf(e)) {
            case FilerPreviewType::Bitmaps:
                // The Image category is wider than what the image pipeline
                // decodes; a layered image (*.ucd) carries a preview.
                return ImagePipelineLoadsExtension(e.extension) ||
                               FormatCarriesEmbeddedPreview(e.extension)
                           ? e.path : std::string{};
            case FilerPreviewType::VectorGraphics:
                // svg/svgz rasterize through the built-in SVG renderer, and
                // eps/ps through libvips where that build has a PostScript
                // loader. The rest of the Vector category has no renderer
                // that works without a window - but Xara, the ZIP-based
                // CorelDRAW documents and the PostScript formats carry a
                // preview bitmap of their own, which the workers extract and
                // decode like any other image (and a PDF-compatible .ai is
                // rendered as the PDF it is). What is left - emf, wmf, dxf,
                // the DWG family (dwg/dwt/dws/sv$), an EPS written without a
                // preview - keeps the type glyph.
                return (ImagePipelineLoadsExtension(e.extension) ||
                        CanPreviewVectorExtension(e.path) ||
                        IsVectorGraphicsPath(e.path) ||
                        FormatCarriesEmbeddedPreview(e.extension))
                               ? e.path : std::string{};
            // Videos thumbnail as their poster frame (the first frame of the
            // clip), decoded by the same background workers. Without a video
            // backend the capture fails once, the slot is marked Failed and the
            // tile keeps its generic glyph.
            case FilerPreviewType::Videos:
                return e.path;
            // The first page of the document, rendered by the PDF plugin.
            case FilerPreviewType::PDF:
                return PdfPreviewAvailable() ? e.path : std::string{};
            // Rasterized on the CPU from whatever this build can read: core's
            // STL loader always, and every format the Models plugin registers
            // once the application has called RegisterModelFormatsPlugin().
            // None of it needs a GL context - the preview projects and shades
            // the triangles itself.
            case FilerPreviewType::Models3D:
                return CanPreviewModelExtension(e.path) ? e.path : std::string{};
            // A line of the font's own glyphs, rasterized by FreeType. The
            // font does not have to be installed for this, so a folder of
            // downloaded fonts previews as readily as one of photos; a
            // format this FreeType cannot open (WOFF2 without Brotli) fails
            // once and the tile keeps its glyph.
            case FilerPreviewType::Fonts:
                return e.path;
            // A book's cover, read out of the EPUB or Kindle file, and a
            // word-processing document's first page, laid out and drawn. The
            // other documents (RTF, Markdown, HTML, ...) have no picture.
            case FilerPreviewType::Docs:
                return DocumentPictureReadable(NormalizedFormatExtension(e.extension))
                               ? e.path : std::string{};
            // Text and Spreadsheets have no image to decode either: they -
            // and the documents above without a picture - preview through
            // AcquireTextPreview instead.
            default:
                return {};
        }
    }

    void UltraCanvasFilerWidget::ThumbGeometryForItem(const ItemLayout& item,
                                                      Rect2Di& outRect,
                                                      ImageFitMode& outFit) const {
        switch (viewType) {
            case FilerViewType::ThumbnailsSmall:
            case FilerViewType::ThumbnailsMedium:
            case FilerViewType::ThumbnailsBig:
            case FilerViewType::ThumbnailsMaximized: {
                int inset = std::max(4, item.imageRect.width / 12);
                outRect = Rect2Di(item.imageRect.x + inset,
                                  item.imageRect.y + inset,
                                  item.imageRect.width - 2 * inset,
                                  item.imageRect.height - 2 * inset);
                // ScaleDown keeps images smaller than the tile at their
                // original size (centered) instead of blowing them up.
                outFit = ImageFitMode::ScaleDown;
                break;
            }
            default:
                outRect = item.imageRect;
                outFit = ImageFitMode::Contain;
                break;
        }
    }

    Rect2Di UltraCanvasFilerWidget::EntryIconRect(const ItemLayout& item,
                                                  ImageFitMode* outFit) const {
        Rect2Di rect;
        ImageFitMode fit;
        ThumbGeometryForItem(item, rect, fit);
        if (outFit) *outFit = fit;
        // The thumbnail grid shrinks a folder glyph inside its image box; the
        // badges follow the glyph, not the box it was centered in.
        if (item.entryIndex < entries.size() &&
            entries[item.entryIndex].isDirectory &&
            style.folderIconScale < 1.0f) {
            switch (viewType) {
                case FilerViewType::ThumbnailsSmall:
                case FilerViewType::ThumbnailsMedium:
                case FilerViewType::ThumbnailsBig:
                case FilerViewType::ThumbnailsMaximized: {
                    const int w = std::max(2, static_cast<int>(
                            rect.width * style.folderIconScale));
                    const int h = std::max(2, static_cast<int>(
                            rect.height * style.folderIconScale));
                    rect = Rect2Di(rect.x + (rect.width - w) / 2,
                                   rect.y + (rect.height - h) / 2, w, h);
                    break;
                }
                default: break;
            }
        }
        return rect;
    }

    bool UltraCanvasFilerWidget::LockBadgeAt(const Point2Di& contentPoint,
                                             size_t& outEntry) const {
        if (!showLockState) return false;
        for (const ItemLayout& item : items) {
            if (!item.rect.Contains(contentPoint)) continue;
            if (item.entryIndex >= entries.size()) return false;
            const FilerEntry& e = entries[item.entryIndex];
            // Exactly the entries that draw one: the badge marks a file the
            // system refuses right now, nothing else.
            if (e.isDirectory || e.path.empty()) return false;
            if (GetEntryLockState(e.path) != FileLockState::Locked) return false;
            const Rect2Di badge =
                    LockBadgeRect(EntryIconRect(item), e.isShortcut);
            if (badge.width <= 0 || !badge.Contains(contentPoint)) return false;
            outEntry = item.entryIndex;
            return true;
        }
        return false;
    }

    namespace {
        // Keeps the retained pixmap bytes bounded: browsing a huge folder in
        // a big tile size cannot grow without limit.
        //
        // Two pools, because the two kinds of picture are not interchangeable.
        // A content preview is a courtesy — the tile reads fine without it —
        // and a single video poster frame can be megabytes. An application
        // icon is the file's identity: an .exe drawn with the generic "EXE"
        // glyph looks broken, and the icon costs a few hundred kilobytes at
        // most. Sharing one budget let a folder of photos or videos evict
        // every icon on screen, which is exactly what "the icons stopped
        // showing" looked like.
        constexpr size_t kThumbBudgetBytes = 96 * 1024 * 1024;
        constexpr size_t kNativeIconBudgetBytes = 16 * 1024 * 1024;
        // And the third: the decompressed tiles kept hot for drawing when
        // compressed thumbnails are on. Beside the other two rather than
        // inside the function that evicts against it, because
        // GetThumbnailCacheStats reports all three and a settings page shows
        // them - one definition each, no copies.
        constexpr size_t kHotThumbBudgetBytes = 32 * 1024 * 1024;
        // Tries an application icon gets from the shell before the tile
        // settles on its type glyph.
        constexpr uint8_t kNativeIconMaxAttempts = 3;
        // Tries a content decode gets when the file could not be READ - see
        // ThumbSlot::attempts - and how long the slot waits between them. A
        // file that was just copied into the folder is held by whatever wrote
        // it, by the search indexer or by the virus scanner for a moment, and
        // a moment is longer than the microseconds an immediate retry takes.
        constexpr uint8_t kUnreadableMaxAttempts = 4;
        constexpr auto kUnreadableRetryDelay = std::chrono::milliseconds(300);
        // A job that has kept a worker this long is taken to be stuck - a
        // video in a cloud folder being downloaded in full before its first
        // frame can be read, a file on a drive that stopped answering, a
        // shell call that never returns. Nothing can interrupt it, but with
        // every worker on such a job no other thumbnail in any folder was
        // made again for the rest of the session; so for each stuck job one
        // more worker is started, up to kThumbExtraWorkersMax.
        constexpr auto kThumbJobStuckAfter = std::chrono::seconds(20);
        constexpr unsigned kThumbExtraWorkersMax = 8;

        // ===== FOLDER CONTENT PREVIEWS =====
        // Below this icon edge a picture inside a folder is a smudge: the
        // icon column of the Details / List rows keeps the plain shape, the
        // thumbnail tiles get the previews.
        constexpr int kFolderPreviewMinEdge = 32;
        // Cards peeking out of one folder. Two is what reads at a small
        // tile; more would be slivers.
        constexpr size_t kFolderPreviewCount = 2;
        // Previewable files a listing keeps, by name - more than are drawn,
        // so that a kind the Display > Thumbnails switches turn off still
        // leaves enough to fill the cards.
        constexpr size_t kFolderPeekKeep = 8;
        // Entries one listing reads before giving up on finding more: a
        // folder of a hundred thousand files is listed by the folder scan
        // when it is opened, not by its icon.
        constexpr size_t kFolderPeekScanCap = 4096;
        // Where the front flap of a folder drawn with previews starts, as a
        // fraction of the icon height.
        constexpr double kFolderFlapTop = 0.52;

        // The files a folder's icon can preview: its first kFolderPeekKeep
        // previewable files by name. One directory listing and nothing more -
        // no file is opened and no metadata call is made, the kind comes from
        // the name and file-or-folder from the listing itself - which is what
        // keeps a screenful of folders on a network volume from costing a
        // stat per file inside each of them. Returns false when the folder
        // cannot be listed (no directory, no permission, an archive interior).
        bool PeekFolderContents(const std::string& path,
                                std::vector<FilerEntry>& out) {
            std::error_code ec;
            fs::directory_iterator it(UltraCanvas::PathFromUtf8(path), ec);
            if (ec) return false;
            auto lessByName = [](const FilerEntry& a, const FilerEntry& b) {
                const size_t n = std::min(a.name.size(), b.name.size());
                for (size_t i = 0; i < n; ++i) {
                    const int ca = std::tolower(static_cast<unsigned char>(a.name[i]));
                    const int cb = std::tolower(static_cast<unsigned char>(b.name[i]));
                    if (ca != cb) return ca < cb;
                }
                return a.name.size() < b.name.size();
            };
            auto trim = [&]() {
                std::sort(out.begin(), out.end(), lessByName);
                if (out.size() > kFolderPeekKeep) out.resize(kFolderPeekKeep);
            };
            size_t scanned = 0;
            for (fs::directory_iterator end; it != end; it.increment(ec)) {
                if (ec) break;
                if (++scanned > kFolderPeekScanCap) break;
                const std::string name = PathToUtf8(it->path().filename());
                if (name.empty() || name[0] == '.') continue;
                const std::string ext = LowerExtension(name);
                if (ext.empty()) continue;
                const FilerFileCategory category = FilerCategoryForExtension(ext);
                switch (PreviewTypeForFile(ext, category)) {
                    case FilerPreviewType::Bitmaps:
                    case FilerPreviewType::VectorGraphics:
                    case FilerPreviewType::Videos:
                    case FilerPreviewType::PDF:
                    case FilerPreviewType::Models3D:
                    case FilerPreviewType::Fonts:
                        break;
                    // A book is its cover, a document its first page - a
                    // folder of books shows books.
                    case FilerPreviewType::Docs:
                        if (!DocumentPictureReadable(ext)) continue;
                        break;
                    // Text-shaped files preview as a page of their own
                    // content, which a card this size cannot show.
                    default:
                        continue;
                }
                // Asked after the cheap name tests: on most systems the
                // listing itself says file or folder, a symlink costs a
                // stat, which is why it comes last.
                std::error_code tec;
                if (!it->is_regular_file(tec)) continue;
                FilerEntry e;
                e.name = name;
                e.path = PathToUtf8(it->path());
                e.extension = ext;
                e.category = category;
                out.push_back(std::move(e));
                // Kept small on the way: a folder of ten thousand photos
                // must not build a ten-thousand-entry vector to keep eight.
                if (out.size() >= kFolderPeekKeep * 8) trim();
            }
            trim();
            return true;
        }

        // Can this file be read right now? Asked only after a decode produced
        // nothing, to tell "there is no preview in this file" (final) from
        // "the file could not be opened" (try again in a moment). An empty
        // file counts as readable: it was read, and it holds no preview.
        bool FileReadableNow(const std::string& path) {
            std::ifstream f(PathFromUtf8(path), std::ios::binary);
            if (!f.is_open()) return false;
            char probe = 0;
            f.read(&probe, 1);
            return f.good() || f.eof();
        }

        // How long after it was written a file still counts as "just
        // arrived", and its failed decode as something to try again.
        constexpr auto kFreshFileWindow = std::chrono::seconds(10);

        // The question above catches a file that is STILL held. A file whose
        // holder let go in the microseconds between the failed decode and
        // that question reads fine and would be retired on the strength of
        // one attempt that never got at its content - which is exactly the
        // file that was just pasted into the folder. So a file written
        // moments ago is given the same benefit of the doubt.
        bool WrittenVeryRecently(const std::string& path) {
            std::error_code ec;
            const auto written = fs::last_write_time(UltraCanvas::PathFromUtf8(path), ec);
            if (ec) return false;
            const auto age = fs::file_time_type::clock::now() - written;
            // A timestamp in the future (a clock that was set back, a file
            // from another machine) is not "just written".
            return age >= decltype(age)::zero() && age < kFreshFileWindow;
        }
    } // namespace

    void UltraCanvasFilerWidget::ReleaseThumbSlotLocked(const std::string& key,
                                                        ThumbSlot& slot) {
        if (slot.state == ThumbState::Ready) {
            size_t& pool = slot.nativeIcon ? thumbNativeBytes : thumbBytes;
            pool -= std::min(pool, slot.bytes);
        }
        auto hit = thumbHot.find(key);
        if (hit != thumbHot.end()) {
            thumbHotBytes -= std::min(thumbHotBytes, hit->second.bytes);
            thumbHot.erase(hit);
        }
    }

    void UltraCanvasFilerWidget::EvictThumbSlotsLocked(const std::string& keepKey) {
        struct Pool { size_t* held; size_t budget; bool native; };
        const Pool pools[2] = {
            { &thumbBytes,       kThumbBudgetBytes,      false },
            { &thumbNativeBytes, kNativeIconBudgetBytes, true  },
        };
        for (const Pool& pool : pools) {
            while (*pool.held > pool.budget) {
                // Least recently drawn first: tiles the user scrolled past
                // long ago go before the ones still on screen.
                auto oldest = thumbSlots.end();
                for (auto it = thumbSlots.begin(); it != thumbSlots.end(); ++it) {
                    if (it->first == keepKey) continue;
                    if (it->second.state != ThumbState::Ready) continue;
                    if (it->second.nativeIcon != pool.native) continue;
                    if (oldest == thumbSlots.end() ||
                        it->second.tick < oldest->second.tick) {
                        oldest = it;
                    }
                }
                // Only the kept slot is left in this pool: it is over budget
                // on its own, and dropping it would undo the decode that
                // just finished.
                if (oldest == thumbSlots.end()) break;
                ReleaseThumbSlotLocked(oldest->first, oldest->second);
                thumbSlots.erase(oldest);
            }
        }
    }

    std::shared_ptr<UCPixmap> UltraCanvasFilerWidget::AcquireThumbnail(
            const std::string& path, int w, int h,
            ImageFitMode fit, float scale) {
        if (w <= 0 || h <= 0 || path.empty()) return nullptr;
        const std::string key = ThumbSlotKey(path, w, h, fit, scale);
        std::shared_ptr<std::vector<uint8_t>> blob;
        {
            std::lock_guard<std::mutex> lk(thumbMutex);
            auto it = thumbSlots.find(key);
            if (it != thumbSlots.end()) {
                // Touched by this frame — the eviction sweep reads this.
                it->second.tick = ++thumbSlotTick;
                if (it->second.state == ThumbState::Ready) {
                    if (it->second.pixmap) return it->second.pixmap;
                    // Compressed slot: serve from the hot cache, or take a
                    // reference to the blob and inflate outside the lock.
                    auto hot = thumbHot.find(key);
                    if (hot != thumbHot.end()) {
                        hot->second.tick = ++thumbHotTick;
                        return hot->second.pixmap;
                    }
                    blob = it->second.qoi;
                }
                if (!blob) {
                    if (it->second.state == ThumbState::Failed) return nullptr;
                    // Pending: re-record the want so the item keeps its place
                    // when the queue is rebuilt - and a file that changed on
                    // disk keeps showing its old thumbnail meanwhile.
                    if (it->second.stalePixmap) {
                        thumbFrameWants.push_back(ThumbRequest{path, w, h, fit, scale, 0});
                        return it->second.stalePixmap;
                    }
                }
            } else {
                ThumbSlot fresh;
                fresh.tick = ++thumbSlotTick;
                fresh.nativeIcon = NativeFileIconAvailable(path);
                thumbSlots.emplace(key, std::move(fresh));
            }
        }

        if (blob) {
            // ~0.1-2 ms per tile, only when a tile (re-)enters the drawn
            // band; repaints afterwards hit the hot cache above.
            auto pm = QoiDecompressPixmap(*blob);
            if (!pm) return nullptr;   // cannot happen for our own blobs
            std::lock_guard<std::mutex> lk(thumbMutex);
            HotThumb& he = thumbHot[key];
            if (!he.pixmap) {
                he.pixmap = pm;
                he.bytes = static_cast<size_t>(pm->GetRawWidth())
                         * static_cast<size_t>(pm->GetRawHeight()) * 4;
                thumbHotBytes += he.bytes;
            }
            he.tick = ++thumbHotTick;
            // Evict least-recently-drawn tiles beyond the hot budget — it
            // only needs to cover the visible + prefetch bands.
            while (thumbHotBytes > kHotThumbBudgetBytes && thumbHot.size() > 1) {
                auto oldest = thumbHot.end();
                for (auto hit = thumbHot.begin(); hit != thumbHot.end(); ++hit) {
                    if (hit->first == key) continue;
                    if (oldest == thumbHot.end() ||
                        hit->second.tick < oldest->second.tick) {
                        oldest = hit;
                    }
                }
                if (oldest == thumbHot.end()) break;
                thumbHotBytes -= oldest->second.bytes;
                thumbHot.erase(oldest);
            }
            return pm;
        }

        thumbFrameWants.push_back(ThumbRequest{path, w, h, fit, scale, 0});
        return nullptr;
    }

    void UltraCanvasFilerWidget::PrefetchThumbnails(IRenderContext* ctx,
                                                    const Rect2Di& bounds) {
        // The treemap always fills the viewport (nothing to scroll to), and
        // the placeholder views draw no entries.
        if (viewType == FilerViewType::TreeMap) return;

        const bool horiz = IsHorizontal();
        const int viewEnd = horiz ? bounds.x + bounds.width
                                  : bounds.y + bounds.height;
        const int band = horiz ? bounds.width : bounds.height;
        const float scale = ctx->GetDeviceScale();

        for (const ItemLayout& item : items) {
            int lead = horiz ? item.rect.x - scrollOffsetX
                             : item.rect.y - scrollOffsetY;
            // Items are viewport-ordered (the treemap, which is not, returned
            // above): past the prefetch band nothing further is wanted.
            if (lead > viewEnd + band) break;
            // Items overlapping the viewport were already requested by their
            // draw call; take only the next viewport-sized band past it.
            if (lead <= viewEnd) continue;
            const FilerEntry& e = entries[item.entryIndex];
            if (e.isDirectory) {
                // A folder's previews: the listing first, then - once it has
                // landed - the pictures, at the card size the draw will ask
                // for (EntryIconRect is the folder's own box, shrunk by
                // folderIconScale like the draw's).
                const Rect2Di box = EntryIconRect(item);
                const std::vector<FilerEntry> previews =
                        FolderPreviewFiles(e, box);
                const std::vector<Rect2Di> cards =
                        FolderPreviewCardRects(box, previews.size());
                for (size_t i = 0; i < previews.size() && i < cards.size(); ++i) {
                    const std::string src = ThumbSourceFor(previews[i]);
                    if (src.empty()) continue;
                    AcquireThumbnail(src, cards[i].width, cards[i].height,
                                     ImageFitMode::Cover, scale);
                }
                continue;
            }
            std::string src = ThumbSourceFor(e);
            if (src.empty()) continue;
            Rect2Di r;
            ImageFitMode fit;
            ThumbGeometryForItem(item, r, fit);
            if (!PreviewFitsRect(e, r)) continue;
            AcquireThumbnail(src, r.width, r.height, fit, scale);
        }
    }

    void UltraCanvasFilerWidget::CommitThumbnailWants() {
        std::lock_guard<std::mutex> lk(thumbMutex);
        // The queue is rebuilt from scratch each frame in want order —
        // visible tiles first, prefetch band after — so decode priority
        // always tracks the current viewport.
        thumbQueue.clear();
        std::unordered_set<std::string> wantedKeys;
        wantedKeys.reserve(thumbFrameWants.size());
        for (ThumbRequest& r : thumbFrameWants) {
            r.generation = thumbGeneration;
            wantedKeys.insert(ThumbSlotKey(r.path, r.w, r.h, r.fit, r.scale));
            thumbQueue.push_back(r);
        }
        // Forget pending slots that fell out of the visible + prefetch
        // bands: files scrolled past are never decoded. (Finished slots are
        // kept for scroll-back; the byte budget bounds those.)
        for (auto it = thumbSlots.begin(); it != thumbSlots.end();) {
            if (it->second.state == ThumbState::Pending &&
                wantedKeys.find(it->first) == wantedKeys.end()) {
                ReleaseThumbSlotLocked(it->first, it->second);
                it = thumbSlots.erase(it);
            } else {
                ++it;
            }
        }
        thumbFrameWants.clear();
        if (!thumbQueue.empty()) {
            StartThumbnailWorkersLocked();
            thumbCond.notify_all();
        }
    }

    // ===== TEXT-CONTENT PREVIEWS =====
    bool UltraCanvasFilerWidget::AcquireTextPreview(const FilerEntry& e,
                                                    TextPreviewSnippet& out) {
        if (e.isDirectory || e.path.empty()) return false;
        if (IsRemoteEntryPath(e.path)) return false;   // not on this disk
        std::lock_guard<std::mutex> lk(thumbMutex);
        auto it = textSlots.find(e.path);
        if (it != textSlots.end()) {
            if (it->second.state == TextPreviewState::Ready) {
                out = it->second.snippet;
                return true;
            }
            if (it->second.state == TextPreviewState::Failed) return false;
            // Pending: re-record the want so the file keeps its place when the
            // queue is rebuilt for this frame.
        } else {
            textSlots.emplace(e.path, TextPreviewSlot{});
        }
        textFrameWants.push_back(e.path);
        return false;
    }

    void UltraCanvasFilerWidget::CommitTextPreviewWants() {
        std::lock_guard<std::mutex> lk(thumbMutex);
        // Rebuilt from scratch each frame in want order, exactly like the
        // image decode queue: only what the current viewport shows is read.
        textQueue.clear();
        std::unordered_set<std::string> wanted;
        wanted.reserve(textFrameWants.size());
        for (const std::string& p : textFrameWants) {
            if (!wanted.insert(p).second) continue;
            textQueue.push_back(p);
        }
        // Finished snippets are kept for scroll-back, but a folder with tens of
        // thousands of documents must not grow the cache without limit: past
        // the cap everything outside the current want set goes.
        constexpr size_t kTextSlotCap = 4096;
        const bool overCap = textSlots.size() > kTextSlotCap;
        for (auto it = textSlots.begin(); it != textSlots.end();) {
            const bool wantedNow = wanted.find(it->first) != wanted.end();
            if (!wantedNow &&
                (overCap || it->second.state == TextPreviewState::Pending)) {
                it = textSlots.erase(it);
            } else {
                ++it;
            }
        }
        textFrameWants.clear();
        if (!textQueue.empty()) {
            StartThumbnailWorkersLocked();
            thumbCond.notify_all();
        }
    }

    // ===== FOLDER CONTENT PREVIEWS =====
    bool UltraCanvasFilerWidget::AcquireFolderPeek(const FilerEntry& e,
                                                   std::vector<FilerEntry>& out) {
        if (!e.isDirectory || e.path.empty()) return false;
        if (IsRemoteEntryPath(e.path)) return false;   // not on this disk
        std::lock_guard<std::mutex> lk(thumbMutex);
        auto it = peekSlots.find(e.path);
        if (it != peekSlots.end()) {
            if (it->second.state == FolderPeekState::Ready) {
                out = it->second.files;
                return true;
            }
            if (it->second.state == FolderPeekState::Failed) return false;
            // Pending: re-record the want so the folder keeps its place when
            // the queue is rebuilt for this frame.
        } else {
            peekSlots.emplace(e.path, FolderPeekSlot{});
        }
        peekFrameWants.push_back(e.path);
        return false;
    }

    void UltraCanvasFilerWidget::CommitFolderPeekWants() {
        std::lock_guard<std::mutex> lk(thumbMutex);
        // Rebuilt from scratch each frame in want order, exactly like the
        // image decode queue: only the folders the viewport shows are listed.
        peekQueue.clear();
        std::unordered_set<std::string> wanted;
        wanted.reserve(peekFrameWants.size());
        for (const std::string& p : peekFrameWants) {
            if (!wanted.insert(p).second) continue;
            peekQueue.push_back(p);
        }
        // Finished listings are kept for scroll-back, but a tree of tens of
        // thousands of folders must not grow the cache without limit: past
        // the cap everything outside the current want set goes.
        constexpr size_t kPeekSlotCap = 4096;
        const bool overCap = peekSlots.size() > kPeekSlotCap;
        for (auto it = peekSlots.begin(); it != peekSlots.end();) {
            const bool wantedNow = wanted.find(it->first) != wanted.end();
            if (!wantedNow &&
                (overCap || it->second.state == FolderPeekState::Pending)) {
                it = peekSlots.erase(it);
            } else {
                ++it;
            }
        }
        peekFrameWants.clear();
        if (!peekQueue.empty()) {
            StartThumbnailWorkersLocked();
            thumbCond.notify_all();
        }
    }

    std::vector<FilerEntry> UltraCanvasFilerWidget::FolderPreviewFiles(
            const FilerEntry& e, const Rect2Di& rect) {
        std::vector<FilerEntry> previews;
        // Only where a picture would read at all, and only for a folder the
        // shape is drawn for: a bundle is an application with an icon of its
        // own, an archive interior is not a directory the workers can list.
        if (!folderPreviews || !listingIsRealDirectory) return previews;
        if (!e.isDirectory || e.isBundle || e.path.empty()) return previews;
        if (std::min(rect.width, rect.height) < kFolderPreviewMinEdge)
            return previews;
        std::vector<FilerEntry> listed;
        if (!AcquireFolderPeek(e, listed)) return previews;
        // The listing kept every previewable kind; which of them shows a
        // picture right now is the Display > Thumbnails switches' call, the
        // same as for the file's own tile.
        for (FilerEntry& f : listed) {
            if (ThumbSourceFor(f).empty()) continue;
            previews.push_back(std::move(f));
            if (previews.size() >= kFolderPreviewCount) break;
        }
        return previews;
    }

    bool UltraCanvasFilerWidget::TextPreviewLines(const std::string& path,
                                                  std::vector<std::string>& lines,
                                                  bool& tabular) {
        lines.clear();
        return ExtractTextPreview(path, lines, tabular);
    }

    std::vector<Rect2Di> UltraCanvasFilerWidget::FolderPreviewCardRects(
            const Rect2Di& rect, size_t count) {
        // The cards stand in the folder like photos in a wallet: their upper
        // part shows above the front flap (which starts at kFolderFlapTop of
        // the height), their lower part is hidden behind it. With two, the
        // front one sits a little right and lower, the one behind it a
        // little left and higher, so both show.
        std::vector<Rect2Di> cards;
        count = std::min<size_t>(count, kFolderPreviewCount);
        if (count == 0) return cards;
        const double w = rect.width, h = rect.height;
        const double cardW = w * 0.62, cardH = h * 0.56;
        const double left = rect.x + (w - cardW) / 2.0;
        const double top = rect.y + h * 0.20;
        for (size_t i = 0; i < count; ++i) {
            double dx = 0.0, dy = 0.0;
            if (count > 1) {
                dx = (i == 0 ? 1.0 : -1.0) * w * 0.07;
                dy = (i == 0 ? 1.0 : -1.0) * h * 0.03;
            }
            cards.emplace_back(static_cast<int>(std::lround(left + dx)),
                               static_cast<int>(std::lround(top + dy)),
                               std::max(2, static_cast<int>(std::lround(cardW))),
                               std::max(2, static_cast<int>(std::lround(cardH))));
        }
        return cards;
    }

    void UltraCanvasFilerWidget::DrawFolderWithPreviews(
            IRenderContext* ctx, const Rect2Di& rect, const Color& color,
            const std::vector<FilerEntry>& previews) {
        // Back plate: the tab and the darker back of the folder, which is
        // what shows behind and between the cards.
        const double tabW = rect.width * 0.45;
        const double tabH = std::max(2.0, rect.height * 0.18);
        ctx->SetFillPaint(color);
        ctx->FillRoundedRectangle(Rect2Dd(rect.x, rect.y, tabW, tabH * 2), 2);
        ctx->FillRoundedRectangle(Rect2Dd(rect.x, rect.y + tabH,
                                          rect.width, rect.height - tabH), 2);

        // The cards, back to front. Each is a white sheet with the picture
        // filling it (Cover: a landscape photo is cropped to the card rather
        // than leaving white bands, which is what Explorer does too); while
        // the decode is still on its way, or failed, the sheet alone stands
        // for the file. Clipped to the back plate so a card never leaves the
        // folder.
        const std::vector<Rect2Di> cards =
                FolderPreviewCardRects(rect, previews.size());
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(rect.x, rect.y + tabH,
                              rect.width, rect.height - tabH));
        for (size_t n = cards.size(); n-- > 0;) {
            const Rect2Di& card = cards[n];
            ctx->SetFillPaint(Color(255, 255, 255, 255));
            ctx->FillRoundedRectangle(Rect2Dd(card), 1);
            const int frame = card.width >= 40 ? 2 : 1;
            const Rect2Di inner(card.x + frame, card.y + frame,
                                card.width - 2 * frame, card.height - 2 * frame);
            if (inner.width > 0 && inner.height > 0 && n < previews.size()) {
                const std::string src = ThumbSourceFor(previews[n]);
                std::shared_ptr<UCPixmap> pm;
                if (!src.empty())
                    pm = AcquireThumbnail(src, card.width, card.height,
                                          ImageFitMode::Cover,
                                          ctx->GetDeviceScale());
                if (pm) {
                    ctx->DrawPixmap(*pm, Rect2Dd(inner), ImageFitMode::Cover);
                } else {
                    ctx->SetFillPaint(Color(232, 232, 236, 255));
                    ctx->FillRectangle(Rect2Dd(inner));
                }
            }
            ctx->SetStrokePaint(Color(0, 0, 0, 50));
            ctx->SetStrokeWidth(1.0f);
            ctx->DrawRoundedRectangle(Rect2Dd(card), 1);
        }
        ctx->PopState();

        // Front flap: the lighter body colour of the closed shape, over the
        // lower part of the cards, with a lighter edge along its top so it
        // reads as the front of the folder rather than a band across it.
        const Color body(std::min(255, color.r + 20), std::min(255, color.g + 20),
                         std::min(255, color.b + 25), 255);
        const double flapTop = rect.y + rect.height * kFolderFlapTop;
        const Rect2Dd flap(rect.x, flapTop, rect.width,
                           rect.y + rect.height - flapTop);
        ctx->SetFillPaint(body);
        ctx->FillRoundedRectangle(flap, 2);
        if (rect.height >= 48) {
            ctx->SetFillPaint(Color(255, 255, 255, 70));
            ctx->FillRectangle(Rect2Dd(rect.x + 1, flapTop, rect.width - 2,
                                       std::max(1.0, rect.height * 0.03)));
        }
    }

    void UltraCanvasFilerWidget::StartThumbnailWorkersLocked() {
        if (thumbShutdown) return;
        if (thumbWorkers.empty()) {
            unsigned hw = std::thread::hardware_concurrency();
            thumbWorkerBase = std::min(4u, std::max(1u, hw / 2));
            thumbWorkers.reserve(thumbWorkerBase + kThumbExtraWorkersMax);
            for (unsigned i = 0; i < thumbWorkerBase; ++i)
                thumbWorkers.push_back(StartWorkerThread([this]() { ThumbnailWorkerMain(); }));
            return;
        }
        // Watchdog: one more worker for every job that has run past
        // kThumbJobStuckAfter, so the stuck ones no longer hold up the rest.
        const auto now = std::chrono::steady_clock::now();
        unsigned stuck = 0;
        const std::string* stuckKey = nullptr;
        for (const auto& [key, started] : thumbJobsStarted) {
            if (now - started < kThumbJobStuckAfter) continue;
            ++stuck;
            stuckKey = &key;
        }
        const unsigned target =
                thumbWorkerBase + std::min(stuck, kThumbExtraWorkersMax);
        while (thumbWorkers.size() < target) {
            debugOutput << "UltraCanvasFilerWidget: a thumbnail job has run for "
                        << "over 20 s (" << (stuckKey ? *stuckKey : std::string())
                        << "); starting another worker" << std::endl;
            thumbWorkers.push_back(StartWorkerThread([this]() { ThumbnailWorkerMain(); }));
        }
    }

    void UltraCanvasFilerWidget::NoteThumbJobLocked(const std::string& key,
                                                    bool running) {
        if (running) thumbJobsStarted[key] = std::chrono::steady_clock::now();
        else thumbJobsStarted.erase(key);
    }

    void UltraCanvasFilerWidget::StopThumbnailWorkers() {
        {
            std::lock_guard<std::mutex> lk(thumbMutex);
            thumbShutdown = true;
            thumbQueue.clear();
            textQueue.clear();
            peekQueue.clear();
        }
        thumbCond.notify_all();
        for (std::thread& t : thumbWorkers) {
            if (t.joinable()) t.join();
        }
        thumbWorkers.clear();
    }

    void UltraCanvasFilerWidget::DropThumbnailCache() {
        std::lock_guard<std::mutex> lk(thumbMutex);
        ++thumbGeneration;   // results of in-flight decodes are discarded
        thumbQueue.clear();
        thumbSlots.clear();
        thumbBytes = 0;
        thumbNativeBytes = 0;
        thumbHot.clear();
        thumbHotBytes = 0;
        thumbFailedPaths.clear();
        textQueue.clear();
        textSlots.clear();
        peekQueue.clear();
        peekSlots.clear();
    }

    void UltraCanvasFilerWidget::PruneThumbnailCache(const std::unordered_set<std::string>& keepPaths,
                                                     const std::unordered_set<std::string>& changedPaths) {
        // A slot's key is "<path>|<w>x<h>|<fit>|<scale>": the path is what
        // stands before the last three separators.
        auto pathOfKey = [](const std::string& key) {
            size_t end = key.size();
            for (int i = 0; i < 3; ++i) {
                if (end == 0) return key;
                end = key.rfind('|', end - 1);
                if (end == std::string::npos) return key;
            }
            return key.substr(0, end);
        };
        {
            std::lock_guard<std::mutex> lk(thumbMutex);
            for (auto it = thumbSlots.begin(); it != thumbSlots.end();) {
                const std::string path = pathOfKey(it->first);
                if (keepPaths.count(path)) { ++it; continue; }
                // Changed, not gone: decoded again, and until then the tile
                // keeps the picture it had (a compressed slot's from its hot
                // copy, or inflated here - a few tiles, not the folder).
                std::shared_ptr<UCPixmap> previous;
                if (changedPaths.count(path)) {
                    if (it->second.state == ThumbState::Ready) {
                        previous = it->second.pixmap;
                        if (!previous) {
                            auto hot = thumbHot.find(it->first);
                            if (hot != thumbHot.end()) previous = hot->second.pixmap;
                            else if (it->second.qoi) previous = QoiDecompressPixmap(*it->second.qoi);
                        }
                    } else {
                        previous = it->second.stalePixmap;   // changed again while re-decoding
                    }
                }
                ReleaseThumbSlotLocked(it->first, it->second);
                if (previous) {
                    ThumbSlot fresh;
                    fresh.tick = it->second.tick;
                    fresh.nativeIcon = it->second.nativeIcon;
                    fresh.stalePixmap = std::move(previous);
                    it->second = std::move(fresh);
                    ++it;
                } else {
                    it = thumbSlots.erase(it);
                }
            }
            // Queued work for files that are gone or changed is let go; what
            // the kept tiles still want is asked for again by the next frame.
            thumbQueue.clear();
            textQueue.clear();
            peekQueue.clear();
            for (auto it = thumbFailedPaths.begin(); it != thumbFailedPaths.end();)
                it = keepPaths.count(*it) ? std::next(it) : thumbFailedPaths.erase(it);
            for (auto it = textSlots.begin(); it != textSlots.end();)
                it = keepPaths.count(it->first) ? std::next(it) : textSlots.erase(it);
            for (auto it = peekSlots.begin(); it != peekSlots.end();)
                it = keepPaths.count(it->first) ? std::next(it) : peekSlots.erase(it);
        }
        std::lock_guard<std::mutex> lk(statsMutex);
        for (auto it = aspectCache.begin(); it != aspectCache.end();)
            it = keepPaths.count(it->first) ? std::next(it) : aspectCache.erase(it);
    }

    void UltraCanvasFilerWidget::SetCompressedThumbnails(bool enabled) {
        if (compressedThumbs.exchange(enabled) == enabled) return;
        // Existing slots hold the other representation; drop them and let
        // the visible tiles re-decode into the new one.
        DropThumbnailCache();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetFlexibleTileWidths(bool enabled) {
        if (flexibleTileWidths == enabled) return;
        flexibleTileWidths = enabled;
        // Only the thumbnail grid layout depends on this, and the image boxes
        // keep their size either way — relayout, no decode is redone.
        InvalidateFilerLayout();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetShrinkThumbnailRows(bool enabled) {
        if (shrinkThumbnailRows == enabled) return;
        shrinkThumbnailRows = enabled;
        // Only the thumbnail grid layout depends on this; recompute it (and its
        // decode geometry) on the next paint.
        InvalidateFilerLayout();
        RequestRedraw();
    }

    float UltraCanvasFilerWidget::EntryAspect(const FilerEntry& e) {
        // Only raster images have a meaningful, cheaply-probeable pixel size.
        // Vectors scale to fill the tile, everything else draws a glyph — and
        // so does a bitmap whose preview kind is switched off.
        if (e.category != FilerFileCategory::Image) return 0.0f;
        if (!ThumbnailEnabledFor(e)) return 0.0f;
        {
            // A picture whose thumbnail could not be made is drawn as its
            // type glyph, and a glyph needs the whole square: a row shortened
            // for the picture squeezed the glyph instead, so a folder whose
            // thumbnails failed showed its glyphs at two sizes - one per row,
            // changing whenever the thumbnail switches were touched.
            const std::string& src =
                    e.thumbnailPath.empty() ? e.path : e.thumbnailPath;
            std::lock_guard<std::mutex> lk(thumbMutex);
            if (thumbFailedPaths.count(src) != 0) return 0.0f;
        }
        std::lock_guard<std::mutex> lk(statsMutex);
        auto it = aspectCache.find(e.path);
        if (it != aspectCache.end()) return it->second;
        // Not probed yet. The layout asks this for every entry of the folder,
        // so the header read goes to the background worker and the row keeps
        // the full tile height until the answer lands (which the layout
        // already treats as the "not yet measured" case). The 0 stored here
        // doubles as the marker that the probe is queued.
        aspectCache.emplace(e.path, 0.0f);
        aspectQueue.push_back(e.path);
        StartFolderStatsWorkerLocked();
        statsCond.notify_one();
        return 0.0f;
    }

    int UltraCanvasFilerWidget::ThumbnailImageHeight(const FilerEntry& e, int edge) {
        if (!shrinkThumbnailRows || edge <= 0) return edge;
        float aspect = EntryAspect(e);
        if (aspect <= 1.0f) return edge;   // unknown / portrait / square: fill
        // The image is drawn ScaleDown-fit inside a symmetric inset box (see
        // ThumbGeometryForItem). Predict its displayed height for that same box
        // and re-add the inset so the tile keeps equal padding all around, the
        // way a portrait tile does.
        int inset = std::max(4, edge / 12);
        int box = edge - 2 * inset;
        if (box <= 0) return edge;
        int shown = static_cast<int>(std::lround(box / aspect)) + 2 * inset;
        // Never grow past the square tile, and keep at least the inset padding.
        return std::max(2 * inset + 1, std::min(edge, shown));
    }

    UltraCanvasFilerWidget::ThumbCacheStats
    UltraCanvasFilerWidget::GetThumbnailCacheStats() const {
        ThumbCacheStats st;
        // The ceilings, from the one place they are defined - a settings page
        // showing "x of y" must not carry its own copy of y.
        st.contentBudget = kThumbBudgetBytes;
        st.iconBudget = kNativeIconBudgetBytes;
        st.hotBudget = kHotThumbBudgetBytes;
        std::lock_guard<std::mutex> lk(thumbMutex);
        st.inFlightEntries = thumbPathsInFlight.size();
        st.workerCount = thumbWorkers.size();
        const auto now = std::chrono::steady_clock::now();
        for (const auto& [key, started] : thumbJobsStarted) {
            const int secs = static_cast<int>(
                    std::chrono::duration_cast<std::chrono::seconds>(
                            now - started).count());
            if (st.longestJobPath.empty() || secs > st.longestJobSeconds) {
                st.longestJobSeconds = secs;
                st.longestJobPath = key.substr(key.find(':') + 1);
            }
        }
        for (const auto& kv : thumbSlots) {
            if (kv.second.state == ThumbState::Pending) {
                ++st.pendingEntries;
                continue;
            }
            if (kv.second.state == ThumbState::Failed) {
                ++st.failedEntries;
                continue;
            }
            if (kv.second.state != ThumbState::Ready) continue;
            ++st.entries;
            st.storedBytes += kv.second.bytes;
            st.rawBytes += kv.second.rawBytes;
            if (kv.second.nativeIcon) {
                ++st.iconEntries;
                st.iconBytes += kv.second.bytes;
            }
        }
        st.hotEntries = thumbHot.size();
        st.hotBytes = thumbHotBytes;
        return st;
    }

    void UltraCanvasFilerWidget::ClearThumbnailMemoryCache() {
        DropThumbnailCache();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::ThumbnailWorkerMain() {
        // Where native icon extraction goes through the OS shell it wants
        // the calling thread to have joined a COM apartment; held for the
        // life of the worker rather than per extraction. A no-op where the
        // icons are read from the files themselves.
        NativeFileIconThreadScope nativeIconScope;

        // Expire what the disk cache has not served in two weeks. Here, on a
        // worker, rather than at widget construction: it walks a directory,
        // and nothing that touches the filesystem may run on the UI thread or
        // under the mutex the paint path takes. Only the first worker of the
        // process does any work; the rest see the flag already set.
        ThumbnailDiskCache::SweepOnce();

        for (;;) {
            ThumbRequest req;
            std::string textPath;      // set instead of req for a text preview
            uint64_t textGeneration = 0;
            std::string peekPath;      // set instead of req for a folder listing
            uint64_t peekGeneration = 0;
            {
                std::unique_lock<std::mutex> lk(thumbMutex);
                for (;;) {
                    if (thumbShutdown) return;
                    // Pick the highest-priority request that is still worth
                    // decoding (slot pending) and whose file no other worker
                    // is on right now (same file at two sizes must
                    // serialize). Entries whose slot was pruned or already
                    // finished — the queue is rebuilt every frame and may
                    // repeat in-flight work — are dropped on the way.
                    const auto now = std::chrono::steady_clock::now();
                    // The earliest moment a request that is only waiting out
                    // its retry delay becomes takeable; the wait below ends
                    // then rather than on the next notify, which may never
                    // come (nothing repaints while a tile waits for a file to
                    // become readable).
                    std::chrono::steady_clock::time_point due{};
                    auto qit = thumbQueue.begin();
                    while (qit != thumbQueue.end()) {
                        auto sit = thumbSlots.find(ThumbSlotKey(
                                qit->path, qit->w, qit->h, qit->fit, qit->scale));
                        if (sit == thumbSlots.end() ||
                            sit->second.state != ThumbState::Pending) {
                            qit = thumbQueue.erase(qit);
                            continue;
                        }
                        if (sit->second.retryAfter > now) {
                            if (due == std::chrono::steady_clock::time_point{} ||
                                sit->second.retryAfter < due)
                                due = sit->second.retryAfter;
                            ++qit;
                            continue;
                        }
                        if (thumbPathsInFlight.count(qit->path) == 0) break;
                        ++qit;
                    }
                    if (qit != thumbQueue.end()) {
                        req = std::move(*qit);
                        thumbQueue.erase(qit);
                        thumbPathsInFlight.insert(req.path);
                        NoteThumbJobLocked("image:" + req.path, true);
                        break;
                    }
                    // Nothing to decode: read a text-content preview instead.
                    // Image work always wins, because a tile waiting for a
                    // photo is the more visible gap.
                    for (auto tit = textQueue.begin(); tit != textQueue.end();) {
                        auto sit = textSlots.find(*tit);
                        if (sit == textSlots.end() ||
                            sit->second.state != TextPreviewState::Pending ||
                            textPathsInFlight.count(*tit) != 0) {
                            tit = textQueue.erase(tit);
                            continue;
                        }
                        // Waiting out a retry delay: leave it where it is and
                        // let the wait below end when it comes due.
                        if (sit->second.retryAfter > now) {
                            if (due == std::chrono::steady_clock::time_point{} ||
                                sit->second.retryAfter < due)
                                due = sit->second.retryAfter;
                            ++tit;
                            continue;
                        }
                        textPathsInFlight.insert(*tit);
                        NoteThumbJobLocked("text:" + *tit, true);
                        textGeneration = thumbGeneration;
                        textPath = std::move(*tit);
                        textQueue.erase(tit);
                        break;
                    }
                    if (!textPath.empty()) break;
                    // Nothing to decode or read: list a folder for the
                    // pictures its icon shows. Behind the image work because
                    // a tile waiting for its own photo is the more visible
                    // gap, and behind the text reads because those were
                    // asked for by files already on screen.
                    for (auto pit = peekQueue.begin(); pit != peekQueue.end();) {
                        auto sit = peekSlots.find(*pit);
                        if (sit == peekSlots.end() ||
                            sit->second.state != FolderPeekState::Pending ||
                            peekPathsInFlight.count(*pit) != 0) {
                            pit = peekQueue.erase(pit);
                            continue;
                        }
                        peekPathsInFlight.insert(*pit);
                        NoteThumbJobLocked("folder:" + *pit, true);
                        peekGeneration = thumbGeneration;
                        peekPath = std::move(*pit);
                        peekQueue.erase(pit);
                        break;
                    }
                    if (!peekPath.empty()) break;
                    if (due != std::chrono::steady_clock::time_point{})
                        thumbCond.wait_until(lk, due);
                    else
                        thumbCond.wait(lk);
                }
            }

            if (!peekPath.empty()) {
                // One directory listing, outside the lock.
                std::vector<FilerEntry> files;
                bool listed = false;
                RunGuarded("folder preview", peekPath, [&]() {
                    listed = PeekFolderContents(peekPath, files);
                });
                bool peekReport = false;
                {
                    std::lock_guard<std::mutex> lk(thumbMutex);
                    peekPathsInFlight.erase(peekPath);
                    NoteThumbJobLocked("folder:" + peekPath, false);
                    if (thumbShutdown) return;
                    if (peekGeneration == thumbGeneration) {
                        FolderPeekSlot& slot = peekSlots[peekPath];
                        // A folder that cannot be listed stays the plain
                        // shape until the next rescan drops the cache; there
                        // is nothing a retry would find.
                        slot.state = listed ? FolderPeekState::Ready
                                            : FolderPeekState::Failed;
                        slot.files = std::move(files);
                        // The repaint is what asks for the pictures: it queues
                        // their decodes, and the folder fills in as they land.
                        peekReport = !slot.files.empty();
                    }
                }
                if (peekReport) PostThumbnailRedraw();
                continue;
            }

            if (!textPath.empty()) {
                // Reading + un-wrapping a document, outside the lock.
                TextPreviewSnippet snippet;
                bool readable = false;
                RunGuarded("text preview", textPath, [&]() {
                    readable = ExtractTextPreview(textPath, snippet.lines,
                                                  snippet.tabular);
                });
                bool textReport = false;
                {
                    std::lock_guard<std::mutex> lk(thumbMutex);
                    textPathsInFlight.erase(textPath);
                    NoteThumbJobLocked("text:" + textPath, false);
                    if (thumbShutdown) return;
                    if (textGeneration == thumbGeneration) {
                        TextPreviewSlot& slot = textSlots[textPath];
                        if (readable && !snippet.lines.empty()) {
                            slot.state = TextPreviewState::Ready;
                            slot.snippet = std::move(snippet);
                            textReport = true;
                        } else if (!readable &&
                                   ++slot.attempts < kUnreadableMaxAttempts) {
                            // The file could not be read - said by the reader
                            // itself, so no second open is needed to find out.
                            // Not an answer about the file: try again shortly.
                            slot.state = TextPreviewState::Pending;
                            slot.retryAfter = std::chrono::steady_clock::now() +
                                              kUnreadableRetryDelay * slot.attempts;
                            // The repaint is what re-records the want, which
                            // is what puts the file back in the queue.
                            textReport = true;
                        } else {
                            slot.state = TextPreviewState::Failed;
                            slot.snippet = std::move(snippet);
                        }
                    }
                }
                if (textReport) PostThumbnailRedraw();
                continue;
            }

            // The expensive part — outside the lock. UCImage::GetFresh and
            // GetPixmap populate the shared mutex-guarded caches, so later
            // synchronous users (e.g. the media viewer) get free cache hits.
            // GetFresh rather than Get: the shared cache is keyed by path, so
            // a picture saved over since it was first drawn came back from it
            // as it was - after every rescan, and into the disk cache below
            // under the new file's stamp, so on every run after as well.
            // Which producer runs is decided by the file itself, not by the
            // entry: the request may name an entry's explicit thumbnail image
            // rather than the entry's own file.
            // A throw out of a decoder leaves `pm` empty: the slot is marked
            // Failed below and the tile keeps its glyph.
            std::shared_ptr<UCPixmap> pm;
            const bool nativeIcon = NativeFileIconAvailable(req.path);
            // The file as it is before anything reads it. A thumbnail goes to
            // the disk cache only against this stamp, and only while the file
            // still matches it: one drawn from content the file no longer
            // holds is not kept (see ThumbnailDiskCache::Store). Taken here,
            // on the worker - it is a stat, and the paint path never touches
            // the filesystem.
            ThumbnailDiskCache::SourceStamp madeFrom;
            if (!nativeIcon && ThumbnailDiskCache::IsEnabled()) {
                RunGuarded("thumbnail source stamp", req.path, [&]() {
                    madeFrom = ThumbnailDiskCache::StampSource(req.path);
                });
            }

            // The thumbnail this machine already made, on an earlier run.
            // Asked before anything is decoded, because that is the whole
            // point: a folder of photos or videos costs minutes of decode the
            // first time and a few milliseconds every time after it.
            //
            // Application icons are deliberately not stored (see
            // UltraCanvasThumbnailDiskCache.h): the shell extracts one faster
            // than this could read a file, and an icon that changed because
            // the program was upgraded must never come from yesterday.
            std::shared_ptr<std::vector<uint8_t>> diskBlob;
            if (!nativeIcon) {
                RunGuarded("thumbnail disk cache read", req.path, [&]() {
                    std::vector<uint8_t> stored =
                            ThumbnailDiskCache::Load(DiskCacheRequestFor(req));
                    if (!stored.empty()) {
                        diskBlob = std::make_shared<std::vector<uint8_t>>(
                                std::move(stored));
                    }
                });
                if (diskBlob) {
                    // A blob the slot can hold as it stands when compressed
                    // thumbnails are on; otherwise inflated here on the
                    // worker, so the UI thread never pays for either.
                    // Guarded like every other decode: these bytes came off
                    // disk, where a truncated write or a foreign file is
                    // always possible, and a worker must not die of one.
                    RunGuarded("thumbnail disk cache inflate", req.path, [&]() {
                        pm = QoiDecompressPixmap(*diskBlob);
                    });
                    // A blob that will not inflate is not this build's -
                    // fall through and decode the file as if it had missed.
                    if (!pm) diskBlob = nullptr;
                }
            }

            RunGuarded("thumbnail decode", req.path, [&]() {
            if (pm) {
                // Served from disk above; nothing to decode.
            } else if (nativeIcon) {
                // The icon a program, icon file or shortcut carries, at the
                // nearest size it embeds.
                const int edge = std::max(1, static_cast<int>(std::lround(
                        std::max(req.w, req.h) * req.scale)));
                pm = LoadNativeFileIconPixmap(req.path, edge);
            } else {
                pm = DecodeContentThumbnail(req.path, req.w, req.h, req.fit, req.scale, /*textPages=*/false);
            }
            });

            // One QOI blob serves two purposes, so it is made once: it is
            // what "compressed thumbnails" holds in memory, and it is what
            // the disk cache stores. Compressing on the worker means the UI
            // thread never pays for it. (Should compression throw, the slot
            // keeps the raw pixmap and nothing is written to disk.)
            //
            // A thumbnail that CAME from disk already has its blob and is
            // already on disk: neither step is redone for it.
            std::shared_ptr<std::vector<uint8_t>> blob = diskBlob;
            const bool wantBlob =
                    pm && !blob && (compressedThumbs.load() ||
                                    (!nativeIcon && ThumbnailDiskCache::IsEnabled()));
            if (wantBlob) {
                RunGuarded("thumbnail compression", req.path, [&]() {
                    std::vector<uint8_t> v = QoiCompressPixmap(*pm);
                    if (!v.empty()) {
                        blob = std::make_shared<std::vector<uint8_t>>(std::move(v));
                    }
                });
            }

            // Keep it for the next run. Failure here is not reported: a disk
            // cache is an optimisation, and a full or read-only disk must
            // cost the user a re-decode, never a missing thumbnail.
            if (blob && !diskBlob && !nativeIcon) {
                RunGuarded("thumbnail disk cache write", req.path, [&]() {
                    ThumbnailDiskCache::Store(DiskCacheRequestFor(req), *blob,
                                              madeFrom);
                });
            }

            // With compression switched off the slot holds the raw pixmap;
            // the blob above was made for the disk and has done its job.
            if (!compressedThumbs.load()) blob = nullptr;

            // Whether this failure says anything about the file, asked
            // before the lock is taken: it opens the file, and nothing that
            // opens a file may run under the mutex the UI thread's paint path
            // takes. Only a decode that produced nothing asks at all - see
            // the retry rule below.
            const bool unreadable =
                    !pm && !nativeIcon && !FileReadableNow(req.path);
            const bool transientFailure =
                    unreadable ||
                    (!pm && !nativeIcon && WrittenVeryRecently(req.path));

            bool report = false;
            bool producedNothing = false;
            {
                std::lock_guard<std::mutex> lk(thumbMutex);
                thumbPathsInFlight.erase(req.path);
                NoteThumbJobLocked("image:" + req.path, false);
                if (thumbShutdown) return;
                if (req.generation == thumbGeneration) {
                    const std::string key = ThumbSlotKey(req.path, req.w, req.h,
                                                         req.fit, req.scale);
                    ThumbSlot& slot = thumbSlots[key];
                    // A re-decode into a slot that already holds something
                    // (the request outlived a prune and came back) must not
                    // count its bytes twice.
                    ReleaseThumbSlotLocked(key, slot);
                    slot.nativeIcon = nativeIcon;
                    if (pm) {
                        slot.state = ThumbState::Ready;
                        slot.stalePixmap.reset();   // the new picture replaces the old
                        slot.rawBytes = static_cast<size_t>(pm->GetRawWidth())
                                      * static_cast<size_t>(pm->GetRawHeight()) * 4;
                        if (blob) {
                            slot.qoi = blob;
                            slot.pixmap = nullptr;
                            slot.bytes = blob->size();
                        } else {
                            slot.pixmap = pm;
                            slot.qoi = nullptr;
                            slot.bytes = slot.rawBytes;
                        }
                        (slot.nativeIcon ? thumbNativeBytes : thumbBytes) += slot.bytes;
                        EvictThumbSlotsLocked(key);
                    } else {
                        slot.pixmap = nullptr;
                        slot.qoi = nullptr;
                        slot.bytes = 0;
                        slot.rawBytes = 0;
                        // A content decode that READ the file and found no
                        // preview in it produces nothing the second time too,
                        // so the slot is retired and the tile stops asking.
                        // One that could not read the file at all says
                        // nothing about the file: a file that was just
                        // written - pasted into the folder a moment ago - is
                        // routinely held by whatever wrote it, by the search
                        // indexer or by the virus scanner, and retiring the
                        // slot on that left the tile with its type glyph
                        // until something rescanned the folder. It goes back
                        // to Pending with a moment's grace instead. An
                        // application icon can likewise fail on a file the
                        // shell would serve a moment later. The attempt count
                        // keeps either from becoming a loop, and a slot the
                        // view scrolls away from is pruned along with its
                        // count, so coming back is a fresh start.
                        const uint8_t maxAttempts =
                                nativeIcon ? kNativeIconMaxAttempts
                                           : kUnreadableMaxAttempts;
                        const bool retryable = nativeIcon || transientFailure;
                        if (retryable && ++slot.attempts < maxAttempts) {
                            slot.state = ThumbState::Pending;
                            // Growing grace: whatever is holding the file has
                            // longer for each try, and four tries span not
                            // quite two seconds in all.
                            slot.retryAfter = std::chrono::steady_clock::now() +
                                              kUnreadableRetryDelay * slot.attempts;
                        } else {
                            slot.state = ThumbState::Failed;
                            slot.stalePixmap.reset();
                            producedNothing = true;
                            // Its row no longer shrinks for it (EntryAspect).
                            if (!nativeIcon &&
                                thumbFailedPaths.insert(req.path).second)
                                thumbFailuresChanged.store(true);
                        }
                    }
                    report = true;
                }
            }
            // A tile that silently keeps its type glyph is indistinguishable
            // from one whose preview kind is switched off, so name the file
            // that produced nothing: when a whole folder of pictures loses its
            // thumbnails, this log is what says where it went. Only a slot
            // that has actually been retired gets here - a decode waiting out
            // its retry delay has not given up on the file yet.
            if (producedNothing) {
                debugOutput << "UltraCanvasFilerWidget: no thumbnail produced for \""
                            << req.path << "\""
                            << (unreadable ? " (the file could not be read)" : "")
                            << std::endl;
            }
            // A sibling worker may be parked on a queued request for the
            // path just released.
            thumbCond.notify_all();
            if (report) PostThumbnailRedraw();
        }
    }

    // ===== HOST OPERATING-SYSTEM FILE ICONS =====
    // Display > File icons = HostOperatingSystem. What the desktop draws for
    // a file TYPE, resolved on a worker and held per type rather than per
    // file, so a folder of four thousand ".txt" files costs one lookup.

    int UltraCanvasFilerWidget::HostIconEdgeFor(const Rect2Di& rect,
                                               float deviceScale) {
        // The sizes the icon sources themselves keep (16 / 24 / 32 / 48 / 64
        // / 128 / 256). Resolving at the box's exact pixel height instead
        // would re-resolve every type each time a window is dragged wider,
        // and would ask a theme for sizes it does not have anyway.
        static const int kEdges[] = { 16, 24, 32, 48, 64, 128, 256 };
        // The DEVICE pixels the icon will be drawn with: on a HiDPI display
        // an icon resolved at the logical size is drawn at twice its own
        // resolution, which is exactly the blur this size chain exists to
        // avoid.
        const double scale = deviceScale > 0.0f ? deviceScale : 1.0;
        const int want = std::max(1, static_cast<int>(std::lround(
                std::min(rect.width, rect.height) * scale)));
        for (int edge : kEdges)
            if (edge >= want) return edge;
        return kEdges[std::size(kEdges) - 1];
    }

    std::shared_ptr<UCPixmap> UltraCanvasFilerWidget::AcquireHostIcon(
            const FilerEntry& e, const Rect2Di& rect, float deviceScale) {
        if (fileIconStyle != FilerFileIconStyle::HostOperatingSystem)
            return nullptr;
        if (!HostFileIconsAvailable() || e.path.empty()) return nullptr;
        // A bundle is a directory that is drawn as an application, and it
        // carries its own icon: that is the native module's job, not a type
        // lookup. It never reaches here (ThumbSourceFor claims it first);
        // asking for the folder icon on its behalf would be wrong if it did.
        const bool directory = e.isDirectory && !e.isBundle;
        const int edge = HostIconEdgeFor(rect, deviceScale);
        const std::string key = HostFileIconKey(e.path, directory) + "|" +
                                std::to_string(edge);

        std::lock_guard<std::mutex> lk(hostIconMutex);
        auto it = hostIconSlots.find(key);
        if (it != hostIconSlots.end()) {
            // Drawn now, so it is the last thing an eviction should drop.
            it->second.tick = ++hostIconTick;
            if (it->second.state == ThumbState::Ready) return it->second.pixmap;
            return nullptr;   // pending, or this system has no icon for it
        }
        // First ask for this type: queue it and draw the simple icon in the
        // meantime. The frame never waits for a lookup.
        HostIconSlot& slot = hostIconSlots[key];
        slot.state = ThumbState::Pending;
        slot.tick = ++hostIconTick;
        HostIconRequest request;
        request.key = key;
        request.path = e.path;
        request.isDirectory = directory;
        request.edge = edge;
        request.generation = hostIconGeneration;
        hostIconQueue.push_back(std::move(request));
        StartHostIconWorkerLocked();
        hostIconCond.notify_one();
        return nullptr;
    }

    void UltraCanvasFilerWidget::BeginHostIconFrame() {
        std::lock_guard<std::mutex> lk(hostIconMutex);
        hostIconPreviousFrameTick = hostIconFrameTick;
        hostIconFrameTick = hostIconTick;
    }

    void UltraCanvasFilerWidget::StartHostIconWorkerLocked() {
        if (hostIconWorker.joinable() || hostIconShutdown) return;
        hostIconWorker = StartWorkerThread([this]() { HostIconWorkerMain(); });
    }

    void UltraCanvasFilerWidget::StopHostIconWorker() {
        {
            std::lock_guard<std::mutex> lk(hostIconMutex);
            hostIconShutdown = true;
            hostIconQueue.clear();
        }
        hostIconCond.notify_all();
        if (hostIconWorker.joinable()) hostIconWorker.join();
    }

    void UltraCanvasFilerWidget::HostIconWorkerMain() {
        // The Windows shell wants the calling thread in a COM apartment, and
        // held for the life of the thread rather than per lookup - the same
        // setup the thumbnail workers hold for extracting application icons.
        NativeFileIconThreadScope hostIconScope;
        for (;;) {
            HostIconRequest request;
            {
                std::unique_lock<std::mutex> lk(hostIconMutex);
                hostIconCond.wait(lk, [this]() {
                    return hostIconShutdown || !hostIconQueue.empty();
                });
                if (hostIconShutdown) return;
                request = std::move(hostIconQueue.front());
                hostIconQueue.pop_front();
            }

            // Outside the lock: a theme lookup reads directories, and a shell
            // call is a shell call.
            std::shared_ptr<UCPixmap> pixmap;
            RunGuarded("host file icon", request.path, [&]() {
                pixmap = LoadHostFileIconPixmap(request.path,
                                                request.isDirectory,
                                                request.edge);
            });

            {
                std::lock_guard<std::mutex> lk(hostIconMutex);
                if (hostIconShutdown) return;
                // The cache was dropped while this ran (the setting changed,
                // the theme changed): the answer is for a cache that no
                // longer exists - and under a theme that may no longer be the
                // one in use - so it goes nowhere.
                if (request.generation != hostIconGeneration) continue;
                auto it = hostIconSlots.find(request.key);
                if (it == hostIconSlots.end()) continue;
                if (pixmap) {
                    it->second.bytes =
                            static_cast<size_t>(std::max(0, pixmap->GetRawWidth())) *
                            static_cast<size_t>(std::max(0, pixmap->GetRawHeight())) * 4;
                    hostIconBytes += it->second.bytes;
                    it->second.pixmap = std::move(pixmap);
                    it->second.state = ThumbState::Ready;
                    EvictHostIconsLocked(request.key);
                } else {
                    // No icon for this type on this system. Retried once: a
                    // theme is read from disk, and the first read of a folder
                    // can fail for the same transient reasons any other can.
                    // After that the type keeps the simple icon and is never
                    // asked about again.
                    if (++it->second.attempts < 2) {
                        HostIconRequest retry = request;
                        hostIconQueue.push_back(std::move(retry));
                        hostIconCond.notify_one();
                        continue;
                    }
                    it->second.state = ThumbState::Failed;
                }
            }
            PostThumbnailRedraw();
        }
    }

    void UltraCanvasFilerWidget::EvictHostIconsLocked(const std::string& keepKey) {
        if (hostIconBytes <= kHostIconBudget) return;
        // Least recently drawn first, so what is on screen survives - and
        // what was drawn in this frame or the last is not droppable at all,
        // however far over budget the screen puts the cache: an icon that
        // is still drawn would only be asked for again on the next frame,
        // and its answer would evict the next drawn icon, without end. Only
        // finished slots are droppable either: a pending one has a lookup in
        // flight that would land in a slot that is no longer there.
        std::vector<std::pair<uint64_t, std::string>> droppable;
        droppable.reserve(hostIconSlots.size());
        for (const auto& [key, slot] : hostIconSlots) {
            if (key == keepKey || slot.state != ThumbState::Ready) continue;
            if (slot.tick > hostIconPreviousFrameTick) continue;   // on screen
            droppable.emplace_back(slot.tick, key);
        }
        std::sort(droppable.begin(), droppable.end());
        for (const auto& [tick, key] : droppable) {
            if (hostIconBytes <= kHostIconBudget) break;
            auto it = hostIconSlots.find(key);
            if (it == hostIconSlots.end()) continue;
            hostIconBytes -= std::min(hostIconBytes, it->second.bytes);
            hostIconSlots.erase(it);
        }
    }

    void UltraCanvasFilerWidget::DropHostIconCache() {
        std::lock_guard<std::mutex> lk(hostIconMutex);
        hostIconSlots.clear();
        hostIconQueue.clear();
        hostIconBytes = 0;
        // The LRU clock keeps running, so the frame marks stay valid.
        // Anything already in flight belongs to the cache just thrown away.
        ++hostIconGeneration;
    }


    void UltraCanvasFilerWidget::PostThumbnailRedraw() {
        // Coalesced: one queued UI task repaints however many thumbnails
        // finished before it ran.
        if (thumbRedrawPosted.exchange(true)) return;
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) {
            thumbRedrawPosted.store(false);
            return;
        }
        auto alive = thumbAlive;
        app->PostToUIThread([this, alive]() {
            if (!alive->load()) return;   // widget destroyed meanwhile
            thumbRedrawPosted.store(false);
            // A picture given up on gives its row back the full height.
            if (thumbFailuresChanged.exchange(false) && shrinkThumbnailRows)
                InvalidateFilerLayout();
            RequestRedraw();
        });
    }

    void UltraCanvasFilerWidget::DrawEntryIcon(IRenderContext* ctx, const FilerEntry& e,
                                               const Rect2Di& rect,
                                               ImageFitMode imageFit) {
        if (rect.width <= 2 || rect.height <= 2) return;
        // A shortcut wears the icon of what it points at, so the arrow badge
        // drawn over it afterwards is the only thing that says it is one; the
        // padlock is the same idea for a file another program is holding, and
        // shares the same corner - stacked above the arrow where an entry
        // carries both. Asking whether it is held only queues the probe - the
        // answer arrives with a repaint, which is why this is read here and
        // not waited for.
        struct EntryBadges {
            UltraCanvasFilerWidget* widget;
            IRenderContext* ctx;
            const Rect2Di& rect;
            bool shortcut;
            bool locked;
            ~EntryBadges() {
                if (shortcut) widget->DrawShortcutOverlay(ctx, rect);
                if (locked) widget->DrawLockOverlay(ctx, rect, shortcut);
            }
        } badge{this, ctx, rect, e.isShortcut, EntryLockInfo(e).Blocks()};

        // Real image thumbnails (explicit thumbnail, else the bitmap itself).
        // Never decoded here: the frame must not wait for image files, so the
        // pixmap is fetched from the async loader and the tile shows the
        // generic glyph until its decode lands (which then repaints us).
        std::string thumb = ThumbSourceFor(e);
        if (!PreviewFitsRect(e, rect)) thumb.clear();
        if (!thumb.empty()) {
            auto pm = AcquireThumbnail(thumb, rect.width, rect.height,
                                       imageFit, ctx->GetDeviceScale());
            if (pm) {
                ctx->DrawPixmap(*pm, Rect2Dd(rect), imageFit);
                return;
            }
        }

        // Text-shaped files (Text / Docs / Spreadsheets) preview as a
        // miniature page of their own content once the background read
        // finished. Only where a page would be legible at all: the icon
        // column of the Details and List rows keeps the type glyph.
        if (thumb.empty() && !e.isDirectory && rect.width >= kContentPreviewMinEdge &&
            rect.height >= kContentPreviewMinEdge && ThumbnailEnabledFor(e)) {
            const FilerPreviewType kind = PreviewTypeOf(e);
            if (kind == FilerPreviewType::Text || kind == FilerPreviewType::Docs ||
                kind == FilerPreviewType::Spreadsheets) {
                TextPreviewSnippet snippet;
                if (AcquireTextPreview(e, snippet)) {
                    DrawTextPreview(ctx, rect, snippet);
                    return;
                }
            }
        }

        Color color = EntryColorOf(e);
        if (e.isDirectory) {
            // A folder the host gave an icon (the well-known user folders, or
            // one the user picked) is drawn as that image instead of the
            // shape. Cached by the shared image cache per path and size, so
            // the same six icons cost one rasterization each however many
            // folders and views show them.
            if (folderIconProvider) {
                const std::string icon = folderIconProvider(e);
                // An icon file that cannot be read falls through to the shape:
                // an empty box where a folder should be is worse than the
                // look the host meant to replace.
                auto img = icon.empty() ? nullptr : UCImage::Get(icon);
                if (img && img->IsValid()) {
                    if (folderIconIsLineArt && folderIconIsLineArt(icon))
                        ctx->DrawMask(style.textColor, *img, Rect2Dd(rect), ImageFitMode::Contain);
                    else
                        ctx->DrawImage(*img, Rect2Dd(rect), ImageFitMode::Contain);
                    return;
                }
            }
            // Display > File icons = Host OS: this desktop's folder icon,
            // which is the point of the setting - a listing that matches the
            // rest of the desktop. It therefore wins over the folder previews
            // below: those are drawn INTO the built-in folder shape, and
            // there is no shape to draw them into here. Null while the
            // lookup is still running, and on a system with no icon to give,
            // so both fall through to what the widget draws itself.
            if (auto hostIcon = AcquireHostIcon(e, rect, ctx->GetDeviceScale())) {
                ctx->DrawPixmap(*hostIcon, Rect2Dd(rect), ImageFitMode::Contain);
                return;
            }
            // Display > Folder previews: the first pictures inside the folder
            // peeking out of it. Only once the listing has landed and found
            // some - a folder with nothing to show, or one still being
            // listed, is the plain shape below.
            const std::vector<FilerEntry> previews = FolderPreviewFiles(e, rect);
            if (!previews.empty()) {
                DrawFolderWithPreviews(ctx, rect, color, previews);
                return;
            }
            DrawTypeGlyph(ctx, e, rect);
            return;
        }

        // Display > File icons = Host OS: what this desktop draws for the
        // type. Asked here rather than before the thumbnail above because a
        // file with a picture of its own shows the picture on every desktop -
        // Explorer, Finder and the Linux file managers all do that, and the
        // type icon is what they fall back to. Null while the lookup runs, or
        // where the system has no icon for the type: the sheet below.
        if (auto hostIcon = AcquireHostIcon(e, rect, ctx->GetDeviceScale())) {
            ctx->DrawPixmap(*hostIcon, Rect2Dd(rect), ImageFitMode::Contain);
            return;
        }

        DrawTypeGlyph(ctx, e, rect);
    }

    void UltraCanvasFilerWidget::DrawTypeGlyph(IRenderContext* ctx, const FilerEntry& e,
                                               const Rect2Di& rect) {
        const Color color = EntryColorOf(e);
        if (e.isDirectory) {
            // Folder shape: a tab above the body.
            double tabW = rect.width * 0.45, tabH = std::max(2.0, rect.height * 0.18);
            ctx->SetFillPaint(color);
            ctx->FillRoundedRectangle(Rect2Dd(rect.x, rect.y, tabW, tabH * 2), 2);
            Color body(std::min(255, color.r + 20), std::min(255, color.g + 20),
                       std::min(255, color.b + 25), 255);
            ctx->SetFillPaint(body);
            ctx->FillRoundedRectangle(Rect2Dd(rect.x, rect.y + tabH,
                                              rect.width, rect.height - tabH), 2);
            return;
        }
        // Generic file glyph: a colored "sheet" with the extension on it.
        ctx->SetFillPaint(Color(252, 252, 253, 255));
        ctx->FillRoundedRectangle(Rect2Dd(rect), 2);
        ctx->SetStrokePaint(Color(0, 0, 0, 40));
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRoundedRectangle(Rect2Dd(rect), 2);
        double bandH = std::max(3.0, rect.height * 0.30);
        ctx->SetFillPaint(color);
        ctx->FillRoundedRectangle(Rect2Dd(rect.x, rect.y + rect.height - bandH,
                                          rect.width, bandH), 2);
        if (rect.height >= 26 && !e.extension.empty()) {
            std::string ext = e.extension.substr(0, 4);
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return std::toupper(c); });
            FontStyle fsty;
            fsty.fontFamily = style.fontFamily;
            fsty.fontSize = std::max(8.0, rect.height * 0.24);
            fsty.fontWeight = FontWeight::Bold;
            ctx->SetFontStyle(fsty);
            ctx->SetTextPaint(Color(60, 60, 66, 255));
            Size2Di ts = ctx->GetTextLineDimensions(ext);
            ctx->DrawText(ext, Point2Dd(rect.x + (rect.width - ts.width) / 2.0,
                                        rect.y + (rect.height - bandH - ts.height) / 2.0));
        }
    }

    void UltraCanvasFilerWidget::DrawTypeIcon(IRenderContext* ctx, const std::string& path,
                                              bool isFolder, const Rect2Di& rect) {
        if (!ctx || rect.width <= 2 || rect.height <= 2) return;
        // An entry with nothing but a name: no file is read, so there is no
        // thumbnail, content preview or folder preview to show - the type.
        const FilerEntry e = TypeEntryFor(path, isFolder);
        if (auto hostIcon = AcquireHostIcon(e, rect, ctx->GetDeviceScale())) {
            ctx->DrawPixmap(*hostIcon, Rect2Dd(rect), ImageFitMode::Contain);
            return;
        }
        DrawTypeGlyph(ctx, e, rect);
    }

    void UltraCanvasFilerWidget::GetTypeColors(const std::string& path, bool isFolder,
                                               Color& fill, Color& ink) const {
        const FilerEntry e = TypeEntryFor(path, isFolder);
        fill = EntryColorOf(e);
        ink = EntryCaptionInkOf(e);
    }

    FilerEntry UltraCanvasFilerWidget::TypeEntryFor(const std::string& path, bool isFolder) const {
        FilerEntry e;
        e.path = path;
        std::string name = path;
        while (name.size() > 1 && (name.back() == '/' || name.back() == '\\')) name.pop_back();
        const size_t slash = name.find_last_of("/\\");
        e.name = slash == std::string::npos ? name : name.substr(slash + 1);
        e.isDirectory = isFolder;
        if (!isFolder) {
            const size_t dot = e.name.find_last_of('.');
            if (dot != std::string::npos && dot > 0 && dot + 1 < e.name.size()) {
                e.extension = e.name.substr(dot + 1);
                std::transform(e.extension.begin(), e.extension.end(), e.extension.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            }
        }
        ApplyEntryTypeInfo(e);
        return e;
    }

    void UltraCanvasFilerWidget::DrawShortcutOverlay(IRenderContext* ctx,
                                                     const Rect2Di& rect) {
        // The badge Explorer and Finder both put in the bottom-left corner:
        // a white tile with an arrow leaving it. Below a certain size
        // it would be a smudge over the icon it is meant to annotate, so it
        // is left off - the type column still says "Shortcut".
        const int edge = std::min(rect.width, rect.height);
        if (edge < 24) return;
        const double box = std::max(10.0, edge * 0.38);
        const Rect2Dd badge(rect.x + 1, rect.y + rect.height - box - 1, box, box);

        ctx->SetFillPaint(Color(255, 255, 255, 235));
        ctx->FillRoundedRectangle(badge, 2);
        ctx->SetStrokePaint(Color(0, 0, 0, 60));
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRoundedRectangle(badge, 2);

        // The arrow: a shaft from the lower left to the upper right with a
        // filled head, drawn in the same dark ink as the type glyph text.
        const double pad = box * 0.26;
        const Point2Dd tail(badge.x + pad, badge.y + box - pad);
        const Point2Dd head(badge.x + box - pad, badge.y + pad);
        ctx->SetStrokePaint(Color(45, 45, 52, 255));
        ctx->SetStrokeWidth(std::max(1.2f, static_cast<float>(box * 0.12)));
        ctx->DrawLine(tail, head);
        const double barb = box * 0.34;
        ctx->SetFillPaint(Color(45, 45, 52, 255));
        std::vector<Point2Dd> arrowHead = {
                head,
                Point2Dd(head.x - barb, head.y),
                Point2Dd(head.x, head.y + barb)};
        ctx->FillLinePath(arrowHead);
    }

    Rect2Di UltraCanvasFilerWidget::LockBadgeRect(const Rect2Di& iconRect,
                                                  bool shortcut) const {
        // Below this the badge is a smudge over the icon it annotates, and
        // the attribute letter and the info bar still say the file is held.
        const int edge = std::min(iconRect.width, iconRect.height);
        if (edge < 24) return Rect2Di();
        // A mark, not a second icon: a quarter of the icon's edge, and capped
        // so a maximized tile does not carry a padlock the size of a file.
        const int box = std::max(9, std::min(22, static_cast<int>(
                std::lround(edge * 0.24))));
        // Bottom-left, the corner an overlay badge lives in. A shortcut's
        // arrow already has that corner, so on a locked shortcut the padlock
        // stacks directly above it - both marks stay on the same side.
        int y = iconRect.y + iconRect.height - box - 1;
        if (shortcut) {
            const int arrow = static_cast<int>(std::lround(
                    std::max(10.0, edge * 0.38)));
            y -= arrow + 2;
        }
        return Rect2Di(iconRect.x + 1, y, box, box);
    }

    void UltraCanvasFilerWidget::DrawLockOverlay(IRenderContext* ctx,
                                                 const Rect2Di& rect,
                                                 bool shortcut) {
        // A white tile with a padlock in it, in the bottom-left corner of the
        // icon (above the arrow badge on a shortcut).
        const Rect2Di badgeRect = LockBadgeRect(rect, shortcut);
        if (badgeRect.width <= 0) return;
        const double box = badgeRect.width;
        const Rect2Dd badge(badgeRect.x, badgeRect.y, box, box);

        ctx->SetFillPaint(Color(255, 255, 255, 235));
        ctx->FillRoundedRectangle(badge, 2);
        ctx->SetStrokePaint(Color(0, 0, 0, 60));
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRoundedRectangle(badge, 2);

        // The padlock: a shackle arc over a body block, in the warning ink the
        // rest of the widget uses for "this will not work".
        const Color ink(176, 58, 46, 255);
        const double bodyW = box * 0.52;
        const double bodyH = box * 0.34;
        const Rect2Dd body(badge.x + (box - bodyW) / 2.0,
                           badge.y + box * 0.52, bodyW, bodyH);
        ctx->SetFillPaint(ink);
        ctx->FillRoundedRectangle(body, 1);

        const double shackleR = bodyW * 0.34;
        ctx->SetStrokePaint(ink);
        ctx->SetStrokeWidth(std::max(1.0f, static_cast<float>(box * 0.09)));
        ctx->DrawArc(body.x + bodyW / 2.0, body.y, shackleR, M_PI, 2.0 * M_PI);
    }

    int UltraCanvasFilerWidget::FavoriteMarkGutter() const {
        // Room for a heart of up to 12 px plus a pixel either side. Only the
        // row views use it; tiles and treemap cells have space of their own.
        return (favoriteMarkProvider && favoriteHeartShown) ? 14 : 0;
    }

    bool UltraCanvasFilerWidget::DrawFavoriteHighlightUnder(IRenderContext* ctx,
                                                           const ItemLayout& item) {
        if (favoriteHighlight != FilerFavoriteHighlight::Fill &&
            favoriteHighlight != FilerFavoriteHighlight::Shade) return false;
        // A treemap cell's colour is its file type; the selection colour is
        // what says a selected item is selected. Neither is painted over.
        if (viewType == FilerViewType::TreeMap) return false;
        const bool selected = item.entryIndex < frameSelected.size() && frameSelected[item.entryIndex];
        if (selected) return false;
        const Color& c = favoriteHighlightColor;
        const Rect2Dd box(item.rect);
        if (favoriteHighlight == FilerFavoriteHighlight::Fill) {
            ctx->SetFillPaint(c);
            ctx->FillRoundedRectangle(box, 5);
            // The name and columns in white or dark, whichever reads on the
            // colour - unless the style's own already does.
            if (UltraCanvasTheme::Contrast(style.textColor, c) < 4.5) {
                const Color dark(32, 32, 36, 255);
                const Color ink = UltraCanvasTheme::Contrast(c, Colors::White) >=
                                  UltraCanvasTheme::Contrast(c, dark) ? Colors::White : dark;
                style.textColor = ink;
                style.secondaryTextColor = Color(ink.r, ink.g, ink.b, 200);
                return true;
            }
            return false;
        }
        // Shade: the colour at the top, gone at the bottom - the name below
        // the picture sits on the ground as before, so its colour stays.
        ctx->PushState();
        auto pattern = ctx->CreateLinearGradientPattern(
                box.x, box.y, box.x, box.y + box.height,
                {GradientStop(0.0, c), GradientStop(1.0, Color(c.r, c.g, c.b, 0))});
        ctx->ClearPath();
        ctx->RoundedRect(box.x, box.y, box.width, box.height, 5);
        ctx->SetFillPaint(pattern);
        ctx->FillPathPreserve();
        ctx->ClearPath();
        ctx->PopState();
        return false;
    }

    void UltraCanvasFilerWidget::DrawFavoriteHighlightOver(IRenderContext* ctx,
                                                          const ItemLayout& item) {
        if (favoriteHighlight != FilerFavoriteHighlight::Border) return;
        // Inside the item, so a neighbour's frame never covers it; on the
        // selection colour too.
        ctx->SetStrokePaint(favoriteHighlightColor);
        ctx->SetStrokeWidth(2.0f);
        const Rect2Dd frame(item.rect.x + 1.0, item.rect.y + 1.0,
                            item.rect.width - 2.0, item.rect.height - 2.0);
        ctx->DrawRoundedRectangle(frame, viewType == FilerViewType::TreeMap ? 0 : 5);
    }

    void UltraCanvasFilerWidget::SetFavoriteHighlight(FilerFavoriteHighlight look, const Color& color) {
        if (favoriteHighlight == look && favoriteHighlightColor == color) return;
        favoriteHighlight = look;
        favoriteHighlightColor = color;
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::SetFavoriteHeartShown(bool shown) {
        if (favoriteHeartShown == shown) return;
        const int gutterBefore = FavoriteMarkGutter();
        favoriteHeartShown = shown;
        // The row views keep a gutter for the heart: losing or gaining it
        // moves every icon and name, a relayout.
        if (gutterBefore != FavoriteMarkGutter()) InvalidateFilerLayout();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::DrawFavoriteMark(IRenderContext* ctx,
                                                  const ItemLayout& item) {
        // Where it goes: the outermost left of the item, vertically centred
        // on the row - or, on a tile, on the icon box, so the heart sits
        // beside the picture rather than beside the caption.
        int edge = 0;
        double left = item.rect.x + 1.0;
        double midY = item.rect.y + item.rect.height / 2.0;
        switch (viewType) {
            case FilerViewType::Details:
            case FilerViewType::List:
            case FilerViewType::BarSize:
                edge = std::min(12, std::max(0, item.rect.height - 6));
                break;
            case FilerViewType::TreeMap:
                // A cell too small to also carry the heart keeps its colour:
                // the treemap is about sizes, and a heart would hide them.
                if (item.rect.width < 46 || item.rect.height < 42) return;
                edge = 12;
                left = item.rect.x + 4.0;
                break;
            default:
                edge = std::max(12, std::min(20, static_cast<int>(
                        std::lround(item.imageRect.height * 0.2))));
                left = item.rect.x + 3.0;
                midY = item.imageRect.y + item.imageRect.height / 2.0;
                break;
        }
        if (edge < 8) return;

        // The heart of the toolbar's Favorites button (rating-heart-on.svg):
        // its 24-unit outline, which spans x 2..22 and y 3..21.35, scaled to
        // `edge` across.
        const double k = edge / 20.0;
        const double ox = left - 2.0 * k;
        const double oy = midY - 12.175 * k;
        auto X = [&](double v) { return ox + v * k; };
        auto Y = [&](double v) { return oy + v * k; };
        ctx->ClearPath();
        ctx->MoveTo(X(12), Y(21.35));
        ctx->BezierCurveTo(X(12), Y(21.35), X(2), Y(14.6), X(2), Y(8.5));
        ctx->BezierCurveTo(X(2), Y(5.42), X(4.42), Y(3), X(7.5), Y(3));
        ctx->BezierCurveTo(X(9.24), Y(3), X(10.91), Y(3.81), X(12), Y(5.09));
        ctx->BezierCurveTo(X(13.09), Y(3.81), X(14.76), Y(3), X(16.5), Y(3));
        ctx->BezierCurveTo(X(19.58), Y(3), X(22), Y(5.42), X(22), Y(8.5));
        ctx->BezierCurveTo(X(22), Y(14.6), X(12), Y(21.35), X(12), Y(21.35));
        ctx->ClosePath();
        ctx->SetFillPaint(Color(226, 67, 74, 255));
        ctx->FillPathPreserve();
        // A light rim keeps it a heart where it overlaps an icon or sits on
        // the selection colour.
        ctx->SetStrokePaint(Color(255, 255, 255, 200));
        ctx->SetStrokeWidth(1.0f);
        ctx->StrokePathPreserve();
        ctx->ClearPath();
    }

    void UltraCanvasFilerWidget::DrawTextPreview(IRenderContext* ctx,
                                                 const Rect2Di& rect,
                                                 const TextPreviewSnippet& snippet) {
        // The sheet the content sits on: a white page with a hairline border,
        // so a text preview reads as a document even where the content itself
        // is too small to decipher. The page is paper in either look - as the
        // rasterized page (RenderTextPagePixmap) and a PDF's first page are -
        // so its text is the light look's ink whatever the theme: the theme's ink is
        // near-white under a dark one and vanished on the white page.
        static const ThemeRoles paper = UltraCanvasTheme::Light().roles;
        const Color& pageInk = paper.ink;
        const Color& pageInkMuted = paper.inkMuted;
        ctx->SetFillPaint(Color(255, 255, 255, 255));
        ctx->FillRoundedRectangle(Rect2Dd(rect), 2);
        ctx->SetStrokePaint(Color(0, 0, 0, 45));
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRoundedRectangle(Rect2Dd(rect), 2);

        const int pad = std::max(2, rect.height / 18);
        const Rect2Di inner(rect.x + pad, rect.y + pad,
                            rect.width - 2 * pad, rect.height - 2 * pad);
        if (inner.width < 8 || inner.height < 8 || snippet.lines.empty()) return;

        // Scale the type to the tile: a maximized tile shows readable text, a
        // small one shows the shape of the content.
        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = std::max(4.5, std::min<double>(style.smallFontSize,
                                                       inner.height / 11.0));
        ctx->SetFontStyle(fsty);
        const int lineH = std::max(4, static_cast<int>(
                std::lround(fsty.fontSize * 1.35)));
        const size_t maxLines = std::min<size_t>(
                snippet.lines.size(),
                std::max(1, inner.height / lineH));

        ctx->PushState();
        ctx->ClipRect(Rect2Dd(inner));
        if (snippet.tabular) {
            // Spreadsheet-shaped content: the cells of each row spread over
            // equal columns with the grid drawn behind them.
            size_t columns = 1;
            for (size_t i = 0; i < maxLines; ++i) {
                columns = std::max<size_t>(
                        columns,
                        static_cast<size_t>(std::count(snippet.lines[i].begin(),
                                                       snippet.lines[i].end(),
                                                       '\t')) + 1);
            }
            const double colW = static_cast<double>(inner.width) / columns;
            ctx->SetStrokePaint(Color(0, 0, 0, 28));
            ctx->SetStrokeWidth(1.0f);
            for (size_t c = 1; c < columns; ++c) {
                const double x = inner.x + c * colW;
                ctx->DrawLine(Point2Dd(x, inner.y),
                              Point2Dd(x, inner.y + maxLines * lineH));
            }
            for (size_t i = 1; i <= maxLines; ++i) {
                const double y = inner.y + i * lineH;
                if (y > inner.y + inner.height) break;
                ctx->DrawLine(Point2Dd(inner.x, y),
                              Point2Dd(inner.x + inner.width, y));
            }
            for (size_t i = 0; i < maxLines; ++i) {
                const std::string& row = snippet.lines[i];
                size_t start = 0, column = 0;
                while (start <= row.size() && column < columns) {
                    const size_t tab = row.find('\t', start);
                    const std::string cell = row.substr(
                            start, tab == std::string::npos ? std::string::npos
                                                            : tab - start);
                    if (!cell.empty()) {
                        ctx->SetTextPaint(i == 0 ? pageInk : pageInkMuted);
                        // Cells are cut, not ellipsized: in a tile-sized grid
                        // the "…" would be all that is left of the value.
                        ctx->DrawText(TruncateTextToWidth(
                                              ctx, cell, static_cast<int>(colW) - 3),
                                      Point2Dd(inner.x + column * colW + 2,
                                               inner.y + i * lineH + 1));
                    }
                    if (tab == std::string::npos) break;
                    start = tab + 1;
                    ++column;
                }
            }
        } else {
            // The first line stands out like a document title; what follows is
            // body text. Lines are cut at the right margin the way a page cuts
            // them, without an ellipsis.
            ctx->SetTextPaint(pageInk);
            for (size_t i = 0; i < maxLines; ++i) {
                if (i == 1) ctx->SetTextPaint(pageInkMuted);
                ctx->DrawText(TruncateTextToWidth(ctx, snippet.lines[i], inner.width),
                              Point2Dd(inner.x, inner.y + i * lineH));
            }
        }
        ctx->PopState();
    }

    void UltraCanvasFilerWidget::DrawDetailsHeader(IRenderContext* ctx,
                                                   const Rect2Di& bounds) {
        Rect2Di area = ContentBounds();
        Rect2Di header(bounds.x, bounds.y, bounds.width,
                       area.y - bounds.y + detailsHeaderHeight);
        ctx->SetFillPaint(style.headerBackground);
        ctx->FillRectangle(Rect2Dd(header));
        ctx->SetStrokePaint(style.gridLineColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawLine(Point2Dd(header.x, header.y + header.height),
                      Point2Dd(header.x + header.width, header.y + header.height));

        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.fontSize;
        fsty.fontWeight = FontWeight::Bold;
        ctx->SetFontStyle(fsty);
        // Titles of columns scrolled off to the left stay inside the strip.
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(header));
        for (const DetailsColumn& c : detailsColumns) {
            // The sort direction is a triangle drawn after the title: the
            // bundled UI font has no "▲" or "▼", and where no fallback font
            // has them either they showed as hex boxes.
            const bool sorted = c.sortable && c.field == sortField;
            const int markWidth = sorted ? 13 : 0;   // a 5 px gap and the 8 px triangle
            std::string title = EllipsizeText(ctx, c.title, c.width - 12 - markWidth);
            ctx->SetTextPaint(style.headerTextColor);
            Size2Di ts = ctx->GetTextLineDimensions(title);
            // The header stays put vertically but scrolls sideways with the
            // rows.
            const int cx = c.x - scrollOffsetX;
            int tx = c.rightAligned ? cx + c.width - ts.width - markWidth - 8 : cx + 6;
            int ty = area.y + (detailsHeaderHeight - ts.height) / 2;
            ctx->DrawText(title, Point2Dd(tx, ty));
            if (sorted) {
                DrawSortTriangle(ctx, Point2Dd(tx + ts.width + 9, ty + ctx->GetCapCentreOffset(fsty)), 8,
                                 sortAscending, style.headerTextColor);
            }
        }
        ctx->PopState();
    }

    void UltraCanvasFilerWidget::DrawDetailsRow(IRenderContext* ctx,
                                                const ItemLayout& item, bool hovered) {
        const FilerEntry& e = entries[item.entryIndex];
        DrawSelectionState(ctx, item, hovered);
        DrawEntryIcon(ctx, e, item.imageRect);

        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.fontSize;
        ctx->SetFontStyle(fsty);

        int textInsetTop = 0;
        for (const DetailsColumn& c : detailsColumns) {
            std::string value;
            Color color = style.secondaryTextColor;
            switch (c.id) {
                case FilerDetailsColumn::Name:
                    value = DisplayNameOf(e);
                    color = style.textColor;
                    break;
                case FilerDetailsColumn::Path:
                    value = PathToUtf8(PathFromUtf8(e.path).parent_path());
                    break;
                case FilerDetailsColumn::Size:
                    value = e.isDirectory ? "" : FormatSize(e.size);
                    break;
                case FilerDetailsColumn::Type:
                    value = e.typeName;
                    break;
                case FilerDetailsColumn::ModifiedDate:
                    value = FormatTime(e.modifiedTime);
                    break;
                case FilerDetailsColumn::CreatedDate:
                    value = FormatTime(e.createdTime);
                    break;
                case FilerDetailsColumn::Attributes:
                    // Not e.attributes: the lock letter is only known once the
                    // background probe has answered, so it is added here.
                    value = EntryAttributeText(e);
                    break;
                case FilerDetailsColumn::Info:
                    value = e.info;
                    break;
            }
            if (value.empty()) continue;

            int pad = 6;
            int textX = c.x + pad;
            int avail = c.width - 2 * pad;
            if (c.id == FilerDetailsColumn::Name) {
                textX = item.imageRect.x + item.imageRect.width + 6;
                avail = c.x + c.width - textX - pad;
            }
            std::string shown = (c.id == FilerDetailsColumn::Name)
                    ? EllipsizeEntryName(ctx, item.entryIndex, value, avail)
                    : EllipsizeText(ctx, value, avail);
            ctx->SetTextPaint(color);
            Size2Di ts = ctx->GetTextLineDimensions(shown);
            if (textInsetTop == 0) textInsetTop = (item.rect.height - ts.height) / 2;
            int tx = c.rightAligned ? c.x + c.width - ts.width - 8 : textX;
            ctx->DrawText(shown, Point2Dd(tx, item.rect.y + textInsetTop));
        }

        ctx->SetStrokePaint(style.gridLineColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawLine(Point2Dd(item.rect.x, item.rect.y + item.rect.height),
                      Point2Dd(item.rect.x + item.rect.width,
                               item.rect.y + item.rect.height));
    }

    void UltraCanvasFilerWidget::DrawListItem(IRenderContext* ctx,
                                              const ItemLayout& item, bool hovered) {
        const FilerEntry& e = entries[item.entryIndex];
        DrawSelectionState(ctx, item, hovered);
        DrawEntryIcon(ctx, e, item.imageRect);

        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.fontSize;
        ctx->SetFontStyle(fsty);
        ctx->SetTextPaint(style.textColor);
        int textX = item.imageRect.x + item.imageRect.width + 6;
        int avail = item.rect.x + item.rect.width - textX - 4;
        std::string shown = EllipsizeEntryName(ctx, item.entryIndex,
                                               DisplayNameOf(e), avail);
        Size2Di ts = ctx->GetTextLineDimensions(shown);
        ctx->DrawText(shown, Point2Dd(textX,
                item.rect.y + (item.rect.height - ts.height) / 2));
    }

    void UltraCanvasFilerWidget::DrawThumbnailTile(IRenderContext* ctx,
                                                   const ItemLayout& item, bool hovered) {
        const FilerEntry& e = entries[item.entryIndex];
        bool selected = item.entryIndex < frameSelected.size() &&
                        frameSelected[item.entryIndex];
        if (selected || hovered) {
            ctx->SetFillPaint(selected ? style.selectionColor : style.hoverColor);
            ctx->FillRoundedRectangle(Rect2Dd(item.rect), 5);
        }
        // Same geometry the prefetch requests, so the cache keys line up -
        // and the same the badge hit tests use (a folder glyph shrunk inside
        // its image box included).
        ImageFitMode fit;
        const Rect2Di img = EntryIconRect(item, &fit);
        DrawEntryIcon(ctx, e, img, fit);
        // Display > File extensions: the type tag over the foot of the icon
        // box. The box, not the fitted image: a landscape photo leaves the
        // tag hanging in the gap below it otherwise.
        DrawExtensionBadge(ctx, e, item.imageRect);

        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.smallFontSize;
        ctx->SetFontStyle(fsty);
        ctx->SetTextPaint(style.textColor);
        // The name wraps over the lines the row reserved for it; a name too
        // long even for those keeps its tail behind a leading "…".
        int capTop = item.imageRect.y + item.imageRect.height;
        int capH = CaptionBandHeight(item.captionLines);
        int nameLineH = NameLineHeight();
        std::vector<std::string> nameLines = WrapEntryName(
                ctx, item.entryIndex, DisplayNameOf(e), item.rect.width - 8,
                std::max(1, item.captionLines));
        double ny = capTop + (capH - static_cast<int>(nameLines.size()) * nameLineH) / 2.0;
        for (const std::string& ln : nameLines) {
            Size2Di ts = ctx->GetTextLineDimensions(ln);
            ctx->DrawText(ln, Point2Dd(
                    item.rect.x + (item.rect.width - ts.width) / 2.0,
                    ny + (nameLineH - ts.height) / 2.0));
            ny += nameLineH;
        }

        // Dataset lines (Display > Dataset) under the name, smaller and greyed.
        if (datasetFields != 0) {
            std::vector<std::string> lines = DatasetLinesFor(e);
            if (!lines.empty()) {
                ctx->SetTextPaint(style.secondaryTextColor);
                int lineH = DatasetLineHeight();
                int y = capTop + capH;
                for (const std::string& raw : lines) {
                    std::string ln = EllipsizeText(ctx, raw, item.rect.width - 8);
                    Size2Di lts = ctx->GetTextLineDimensions(ln);
                    ctx->DrawText(ln, Point2Dd(
                            item.rect.x + (item.rect.width - lts.width) / 2.0,
                            y + (lineH - lts.height) / 2.0));
                    y += lineH;
                }
            }
        }

        if (selected) {
            ctx->SetStrokePaint(style.selectionBorderColor);
            ctx->SetStrokeWidth(2.0f);
            ctx->DrawRoundedRectangle(Rect2Dd(item.rect), 5);
        }
    }

    void UltraCanvasFilerWidget::DrawBarSizeRow(IRenderContext* ctx,
                                                const ItemLayout& item, bool hovered) {
        const FilerEntry& e = entries[item.entryIndex];
        DrawSelectionState(ctx, item, hovered);
        DrawEntryIcon(ctx, e, item.imageRect);

        uint64_t maxSize = 1;
        for (const FilerEntry& x : entries) maxSize = std::max(maxSize, x.effectiveSize);

        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.fontSize;
        ctx->SetFontStyle(fsty);

        // Size bar scaled against the folder's largest entry. The size label
        // lives in a fixed-width column on the right so every bar ends at the
        // same x and all bars share the same width, regardless of how wide the
        // individual number happens to be. Both column widths are draggable
        // (see DrawColumnSplitters); "auto" sizes the label column for the
        // widest value we can format ("NNN.N UU").
        BarSizeColumns cols = BarSizeColumnsFor(item, BarSizeValueWidthFor(ctx));

        std::string shown = EllipsizeEntryName(ctx, item.entryIndex,
                                               DisplayNameOf(e),
                                               cols.nameWidth - 8);
        ctx->SetTextPaint(style.textColor);
        Size2Di ts = ctx->GetTextLineDimensions(shown);
        int textY = item.rect.y + (item.rect.height - ts.height) / 2;
        ctx->DrawText(shown, Point2Dd(cols.nameX, textY));

        std::string sizeText = EllipsizeText(ctx, FormatSizeFixed(e.effectiveSize),
                                             cols.valueWidth);
        Size2Di sts = ctx->GetTextLineDimensions(sizeText);
        int sizeColW = cols.valueWidth;
        int sizeColX = cols.valueX;
        int barX = cols.barX;
        int barMaxW = cols.barWidth;
        if (barMaxW > 20) {
            int barH = std::max(6, item.rect.height - 12);
            int barY = item.rect.y + (item.rect.height - barH) / 2;
            ctx->SetFillPaint(style.barBackground);
            ctx->FillRoundedRectangle(Rect2Dd(barX, barY, barMaxW, barH), 3);
            double frac = double(e.effectiveSize) / double(maxSize);
            int w = std::max(e.effectiveSize > 0 ? 2 : 0,
                             int(std::lround(barMaxW * frac)));
            if (w > 0) {
                Color bar = e.isDirectory ? CategoryColor(FilerFileCategory::Folder)
                                          : style.barColor;
                ctx->SetFillPaint(bar);
                ctx->FillRoundedRectangle(Rect2Dd(barX, barY, w, barH), 3);
            }
            // Right-align the number within its fixed-width column.
            ctx->SetTextPaint(style.secondaryTextColor);
            ctx->DrawText(sizeText,
                          Point2Dd(sizeColX + (sizeColW - sts.width), textY));
        }
    }

    void UltraCanvasFilerWidget::DrawTreeMapCell(IRenderContext* ctx,
                                                 const ItemLayout& item, bool hovered) {
        const FilerEntry& e = entries[item.entryIndex];
        bool selected = item.entryIndex < frameSelected.size() &&
                        frameSelected[item.entryIndex];
        Color base = EntryColorOf(e);
        // Vary the shade a little by index so equal categories stay separable.
        int delta = int(item.entryIndex % 5) * 6 - 12;
        Color fill(clampi(base.r + delta, 0, 255), clampi(base.g + delta, 0, 255),
                   clampi(base.b + delta, 0, 255), 255);
        if (hovered) fill = Color(clampi(fill.r + 24, 0, 255),
                                  clampi(fill.g + 24, 0, 255),
                                  clampi(fill.b + 24, 0, 255), 255);
        ctx->SetFillPaint(fill);
        ctx->FillRectangle(Rect2Dd(item.rect));
        ctx->SetStrokePaint(Color(255, 255, 255, 200));
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(Rect2Dd(item.rect));

        if (item.rect.width < 46 || item.rect.height < 26) {
            // The cell is too small for a caption: the name is not shown at
            // all, so the hover tooltip is the only way to read it.
            if (item.entryIndex < nameTruncated.size())
                nameTruncated[item.entryIndex] = 1;
        } else {
            ctx->PushState();
            ctx->ClipRect(Rect2Dd(item.rect));
            FontStyle fsty;
            fsty.fontFamily = style.fontFamily;
            fsty.fontSize = style.smallFontSize;
            fsty.fontWeight = FontWeight::Bold;
            ctx->SetFontStyle(fsty);
            // The caption sits ON the category colour, so its ink comes from
            // the entry's family rather than being white by assumption: white
            // on the dark families, near-black on the light ones (audio, text
            // and code, folders), where white would be unreadable.
            const Color ink = EntryCaptionInkOf(e);
            ctx->SetTextPaint(Color(ink.r, ink.g, ink.b, 235));
            // The name wraps into whatever the cell has room for above the size
            // line (cells are sized by the treemap, not by the caption).
            int lineH = NameLineHeight();
            bool showSize = item.rect.height >= 42;
            int nameRoom = item.rect.height - 6 - (showSize ? lineH : 0);
            int maxLines = clampi(nameRoom / std::max(1, lineH), 1,
                                  CaptionLineLimit());
            std::vector<std::string> nameLines = WrapEntryName(
                    ctx, item.entryIndex, DisplayNameOf(e),
                    item.rect.width - 8, maxLines);
            int ny = item.rect.y + 3;
            for (const std::string& ln : nameLines) {
                ctx->DrawText(ln, Point2Dd(item.rect.x + 4, ny));
                ny += lineH;
            }
            if (showSize) {
                fsty.fontWeight = FontWeight::Normal;
                ctx->SetFontStyle(fsty);
                ctx->SetTextPaint(Color(ink.r, ink.g, ink.b, 190));
                ctx->DrawText(FormatSize(e.effectiveSize),
                              Point2Dd(item.rect.x + 4, ny + 1));
            }
            ctx->PopState();
        }

        if (selected) {
            ctx->SetStrokePaint(style.selectionBorderColor);
            ctx->SetStrokeWidth(2.0f);
            ctx->DrawRectangle(Rect2Dd(item.rect));
        }
    }

    void UltraCanvasFilerWidget::DrawHoverIconMenu(IRenderContext* ctx,
                                                   const ItemLayout& item) {
        static const IconMenuAction actions[] = {
            IconMenuAction::Copy, IconMenuAction::Cut,
            IconMenuAction::Rename, IconMenuAction::Delete,
        };
        int sz = style.iconMenuButtonSize;
        int gap = 2;
        int total = 4 * sz + 3 * gap;
        // Right-align the strip inside the item, but never let it spill past the
        // item's left edge: on narrow thumbnail tiles the four buttons are wider
        // than the tile, so clamp the start to the left edge instead.
        int right = item.rect.x + item.rect.width;
        // A Details row wider than the view (its columns pushed past it) keeps
        // the strip at the visible right edge rather than off-screen.
        if (viewType == FilerViewType::Details) {
            const Rect2Di area = ContentBounds();
            right = std::min(right, area.x + area.width - kScrollbarGutter + scrollOffsetX);
        }
        int x = right - total - 4;
        if (x < item.rect.x) x = item.rect.x;
        int y = item.rect.y + 2;
        for (IconMenuAction a : actions) {
            Rect2Di button(x, y, sz, sz);
            const double phase = IconMenuFeedbackPhase(a, item.entryIndex);
            if (phase < 0) {
                ctx->SetFillPaint(style.iconMenuBackground);
                ctx->FillRoundedRectangle(Rect2Dd(button), 4);
                DrawIconMenuGlyph(ctx, a, button, IconMenuActionEnabled(a));
            } else {
                // The done colour holds for the first 60 %, then blends back.
                const double k = phase < 0.6 ? 1.0 : 1.0 - (phase - 0.6) / 0.4;
                auto mix = [k](uint8_t from, uint8_t to) {
                    return static_cast<uint8_t>(from + (to - from) * k + 0.5);
                };
                const Color& b0 = style.iconMenuBackground;
                const Color& b1 = style.iconMenuDoneColor;
                ctx->SetFillPaint(Color(mix(b0.r, b1.r), mix(b0.g, b1.g),
                                        mix(b0.b, b1.b), mix(b0.a, b1.a)));
                ctx->FillRoundedRectangle(Rect2Dd(button), 4);
                if (phase < 0.75) {
                    // A checkmark that pops: up to 1.3x over the first 30 %,
                    // settling back to its size.
                    const double pop = 1.0 + 0.3 * std::sin(
                            3.14159265358979 * std::min(1.0, phase / 0.3));
                    const double cx = button.x + button.width / 2.0;
                    const double cy = button.y + button.height / 2.0;
                    const double r = button.width * 0.26 * pop;
                    ctx->SetStrokePaint(style.iconMenuGlyphColor);
                    ctx->SetStrokeWidth(1.8f);
                    ctx->DrawLine(Point2Dd(cx - r, cy), Point2Dd(cx - r * 0.3, cy + r * 0.7));
                    ctx->DrawLine(Point2Dd(cx - r * 0.3, cy + r * 0.7),
                                  Point2Dd(cx + r, cy - r * 0.7));
                } else {
                    DrawIconMenuGlyph(ctx, a, button, IconMenuActionEnabled(a));
                }
            }
            // A greyed button keeps its hit rect, so pressing it is swallowed
            // rather than falling through to the item, and its tooltip can
            // say why it is off.
            iconMenuHits.push_back({button, item.entryIndex, a});
            x += sz + gap;
        }
    }

    // ===== HOVER ICON-MENU FEEDBACK =====
    // Copy and Cut change nothing on screen (a cut ghosts the entries, but a
    // copy shows nothing at all), so the pressed button answers instead: it
    // flashes the done colour with a checkmark and fades back to its glyph.
    namespace { constexpr int kIconMenuFeedbackMs = 700; }

    void UltraCanvasFilerWidget::StartIconMenuFeedback(IconMenuAction action,
                                                       size_t entryIndex,
                                                       const Rect2Di& button) {
        if (entryIndex >= entries.size()) return;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        StopIconMenuFeedback();
        iconFeedbackAction = static_cast<int>(action);
        iconFeedbackPath   = entries[entryIndex].path;
        iconFeedbackRect   = button;
        iconFeedbackStart  = std::chrono::steady_clock::now();
        // 30 ms ticks repaint only the button (its rect is in content
        // coordinates, like every icon-menu hit rect).
        iconFeedbackTimer = app->StartTimer(30, true, [this](TimerId) {
            const Rect2Df dirty(static_cast<float>(iconFeedbackRect.x - scrollOffsetX),
                                static_cast<float>(iconFeedbackRect.y - scrollOffsetY),
                                static_cast<float>(iconFeedbackRect.width),
                                static_cast<float>(iconFeedbackRect.height));
            if (std::chrono::steady_clock::now() - iconFeedbackStart >=
                std::chrono::milliseconds(kIconMenuFeedbackMs)) {
                StopIconMenuFeedback();
            }
            InvalidateRect(dirty);
        });
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::StopIconMenuFeedback() {
        iconFeedbackAction = -1;
        iconFeedbackPath.clear();
        if (iconFeedbackTimer == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance())
            app->StopTimer(iconFeedbackTimer);
        iconFeedbackTimer = InvalidTimerId;
    }

    double UltraCanvasFilerWidget::IconMenuFeedbackPhase(IconMenuAction action,
                                                         size_t entryIndex) const {
        if (iconFeedbackAction != static_cast<int>(action) ||
            entryIndex >= entries.size() ||
            entries[entryIndex].path != iconFeedbackPath) return -1.0;
        const double ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - iconFeedbackStart).count();
        if (ms >= kIconMenuFeedbackMs) return -1.0;
        return ms / kIconMenuFeedbackMs;
    }

    bool UltraCanvasFilerWidget::IconMenuActionEnabled(IconMenuAction action) const {
        switch (action) {
            case IconMenuAction::Cut:    return !ShowingRemoteFolder();
            case IconMenuAction::Rename: return CanRenameHere();
            case IconMenuAction::Delete: return CanDeleteHere();
            default:                     return true;
        }
    }

    void UltraCanvasFilerWidget::DrawIconMenuGlyph(IRenderContext* ctx,
                                                   IconMenuAction action,
                                                   const Rect2Di& button,
                                                   bool enabled) {
        // Small vector glyphs so no icon assets are required.
        double cx = button.x + button.width / 2.0;
        double cy = button.y + button.height / 2.0;
        double r = button.width * 0.26;
        Color glyph = style.iconMenuGlyphColor;
        if (!enabled) glyph.a = static_cast<uint8_t>(glyph.a * 0.35);
        ctx->SetStrokePaint(glyph);
        ctx->SetStrokeWidth(1.4f);
        switch (action) {
            case IconMenuAction::Copy: {
                // Two overlapping sheets.
                ctx->DrawRectangle(Rect2Dd(cx - r, cy - r * 1.2, r * 1.4, r * 1.7));
                ctx->DrawRectangle(Rect2Dd(cx - r * 0.4, cy - r * 0.5, r * 1.4, r * 1.7));
                break;
            }
            case IconMenuAction::Cut: {
                // Scissors: crossing blades + finger rings.
                ctx->DrawLine(Point2Dd(cx - r, cy - r), Point2Dd(cx + r * 0.7, cy + r));
                ctx->DrawLine(Point2Dd(cx + r, cy - r), Point2Dd(cx - r * 0.7, cy + r));
                ctx->DrawCircle(Point2Dd(cx - r * 0.85, cy + r * 1.05), r * 0.35);
                ctx->DrawCircle(Point2Dd(cx + r * 0.85, cy + r * 1.05), r * 0.35);
                break;
            }
            case IconMenuAction::Rename: {
                // A serif "T" beside a text caret: it edits the NAME, so it
                // reads as "type text" rather than a pencil, which looked like
                // "edit the file's contents".
                double tx = cx - r * 0.3;
                ctx->DrawLine(Point2Dd(tx - r * 0.9, cy - r), Point2Dd(tx + r * 0.9, cy - r));
                ctx->DrawLine(Point2Dd(tx - r * 0.9, cy - r), Point2Dd(tx - r * 0.9, cy - r * 0.7));
                ctx->DrawLine(Point2Dd(tx + r * 0.9, cy - r), Point2Dd(tx + r * 0.9, cy - r * 0.7));
                ctx->DrawLine(Point2Dd(tx, cy - r), Point2Dd(tx, cy + r));
                ctx->DrawLine(Point2Dd(tx - r * 0.35, cy + r), Point2Dd(tx + r * 0.35, cy + r));
                ctx->DrawLine(Point2Dd(cx + r * 1.15, cy - r * 0.6), Point2Dd(cx + r * 1.15, cy + r));
                break;
            }
            case IconMenuAction::Delete: {
                // Trash can: body, lid and handle.
                ctx->DrawRectangle(Rect2Dd(cx - r * 0.8, cy - r * 0.5, r * 1.6, r * 1.6));
                ctx->DrawLine(Point2Dd(cx - r * 1.1, cy - r * 0.5),
                              Point2Dd(cx + r * 1.1, cy - r * 0.5));
                ctx->DrawLine(Point2Dd(cx - r * 0.35, cy - r * 0.5),
                              Point2Dd(cx - r * 0.35, cy - r * 0.95));
                ctx->DrawLine(Point2Dd(cx - r * 0.35, cy - r * 0.95),
                              Point2Dd(cx + r * 0.35, cy - r * 0.95));
                ctx->DrawLine(Point2Dd(cx + r * 0.35, cy - r * 0.95),
                              Point2Dd(cx + r * 0.35, cy - r * 0.5));
                break;
            }
        }
    }

    void UltraCanvasFilerWidget::DrawMarquee(IRenderContext* ctx) {
        Rect2Di r = MarqueeRect();
        Rect2Dd lr(r.x - scrollOffsetX, r.y - scrollOffsetY, r.width, r.height);
        Color fill = style.selectionColor;
        fill.a = 70;
        ctx->SetFillPaint(fill);
        ctx->FillRectangle(lr);
        ctx->SetStrokePaint(style.selectionBorderColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(lr);
    }

    void UltraCanvasFilerWidget::DrawScrollbar(IRenderContext* ctx) {
        // Details can carry both bars: the vertical one for the rows and the
        // horizontal one once its columns are pushed past the view.
        for (bool horizontal : {false, true}) {
            ScrollbarGeom g = ScrollbarGeometry(horizontal);
            if (!g.active) continue;
            const bool held = draggingScrollbar && draggingScrollbarHorizontal == horizontal;
            const Color thumbColor = held ? style.scrollbarThumbHeldColor
                                          : style.scrollbarThumbColor;
            if (g.horizontal) {
                ctx->SetFillPaint(style.scrollbarTrackColor);
                ctx->FillRoundedRectangle(Rect2Dd(g.track.x + 2, g.track.y,
                                                  g.track.width - 4, g.track.height), 3);
            } else {
                ctx->SetFillPaint(style.scrollbarTrackColor);
                ctx->FillRoundedRectangle(Rect2Dd(g.track.x, g.track.y + 2,
                                                  g.track.width, g.track.height - 4), 3);
            }
            ctx->SetFillPaint(thumbColor);
            ctx->FillRoundedRectangle(Rect2Dd(g.thumb), 3);
        }
    }

    // ===== COLUMN SPLITTERS =====
    // The column views get UltraCanvasSplitPane dividers between their
    // columns: the same look (FilerStyle::columnSplitter is a SplitPaneStyle),
    // the same drag feel (a press snapshots the two neighbouring widths and
    // the move re-splits that pair) and the same SizeWE cursor. They are drawn
    // — and their hit strips recorded — here rather than being child elements,
    // because the filer paints its whole view itself (Album pattern).
    //
    // Where the strip sits differs per view: the Details table has a header,
    // so its splitters live there (Explorer style) and the rows stay fully
    // clickable; List and BarSize have no header, so their dividers run the
    // full height of the entries, which is also the only place they are
    // visible.
    void UltraCanvasFilerWidget::DrawColumnSplitters(IRenderContext* ctx,
                                                     const Rect2Di& bounds) {
        if (!columnResizeEnabled) return;
        Rect2Di area = ContentBounds();
        if (area.width <= 0 || area.height <= 0) return;

        int thickness = std::max(1, style.columnSplitter.splitterThickness);
        int viewBottom = std::min(bounds.y + bounds.height - InfoBarHeight(),
                                  area.y + area.height);

        // Strip geometry per view: (x of the divider centre, top, bottom).
        struct Strip { int centerX, top, bottom; };
        std::vector<Strip> strips;

        switch (viewType) {
            case FilerViewType::Details: {
                // One splitter on the right edge of every column, inside the
                // header strip only. Splitting with the neighbour leaves the
                // last one out - that edge is the view's - while pushing the
                // following columns makes the last column resizable too.
                const bool push = detailsResizeMode == FilerColumnResizeMode::PushFollowing;
                const size_t n = push ? detailsColumns.size()
                                      : (detailsColumns.empty() ? 0 : detailsColumns.size() - 1);
                for (size_t i = 0; i < n; ++i) {
                    const DetailsColumn& c = detailsColumns[i];
                    strips.push_back({c.x + c.width - scrollOffsetX, area.y,
                                      area.y + detailsHeaderHeight});
                }
                break;
            }
            case FilerViewType::List: {
                // The list columns are uniform, so every gap carries a
                // splitter and dragging any of them re-widths all of them.
                int colW = std::max(kMinListColumnWidth, style.listColumnWidth);
                // Items run column by column, so the last one is in the last
                // column.
                int cols = items.empty() ? 0
                        : (items.back().rect.x - area.x) / (colW + kListColumnGap) + 1;
                for (int k = 0; k < cols; ++k) {
                    int right = area.x + k * kListColumnGap + (k + 1) * colW;
                    strips.push_back({right + kListColumnGap / 2 - scrollOffsetX,
                                      area.y, viewBottom});
                }
                break;
            }
            case FilerViewType::BarSize: {
                if (items.empty()) break;
                BarSizeColumns cols = BarSizeColumnsFor(items.front(),
                                                        BarSizeValueWidthFor(ctx));
                strips.push_back({cols.barX - 3, area.y, viewBottom});
                strips.push_back({cols.valueX - 4, area.y, viewBottom});
                break;
            }
            default:
                return;   // the other views have no columns to resize
        }

        for (size_t i = 0; i < strips.size(); ++i) {
            const Strip& s = strips[i];
            Rect2Di rect(s.centerX - thickness / 2, s.top, thickness,
                         std::max(0, s.bottom - s.top));
            if (rect.height <= 0) continue;
            // Skip dividers scrolled out of the view (List scrolls sideways).
            if (rect.x + rect.width < bounds.x ||
                rect.x > bounds.x + bounds.width - kScrollbarGutter) {
                continue;
            }
            columnSplitters.push_back({rect, static_cast<int>(i)});

            if (!style.columnSplitter.showSplitterBackground) continue;
            bool dragging = (draggingSplitter == static_cast<int>(i));
            Color fill = style.columnSplitter.splitterColor;
            if (dragging) fill = style.columnSplitter.splitterActiveColor;
            else if (hoveredSplitter == static_cast<int>(i))
                fill = style.columnSplitter.splitterHoverColor;
            ctx->SetFillPaint(fill);
            ctx->FillRectangle(Rect2Dd(rect));

            // While dragging, a guide line down the whole view shows where the
            // boundary will land — the Details splitters only live in the
            // header, so without it the drag would have no visible effect
            // until it is released.
            if (dragging && rect.y + rect.height < viewBottom) {
                Color guide = style.columnSplitter.splitterActiveColor;
                guide.a = 120;
                ctx->SetFillPaint(guide);
                ctx->FillRectangle(Rect2Dd(rect.x, rect.y + rect.height,
                                           rect.width, viewBottom - rect.y - rect.height));
            }
        }
    }

    // Returns the splitter's own index (the column it belongs to), not its
    // position in columnSplitters — that vector only holds the strips the last
    // frame painted, and a drag must survive one scrolling out of view.
    int UltraCanvasFilerWidget::ColumnSplitterAt(const Point2Di& localPoint) const {
        if (!columnResizeEnabled) return -1;
        int margin = std::max(0, style.columnSplitter.splitterHitMargin);
        for (const ColumnSplitterHit& h : columnSplitters) {
            Rect2Di grab = h.rect;
            grab.x -= margin;
            grab.width += 2 * margin;
            if (grab.Contains(localPoint)) return h.index;
        }
        return -1;
    }

    void UltraCanvasFilerWidget::BeginColumnSplitterDrag(int index,
                                                         const Point2Di& localPoint) {
        if (index < 0) return;
        draggingSplitter = index;
        splitterDragStartX = localPoint.x;
        splitterDragStartA = 0;
        splitterDragStartB = 0;

        switch (viewType) {
            case FilerViewType::Details: {
                EnsureDetailsColumnWidths();
                // The splitter index counts visible columns; the widths stay
                // indexed by FilerDetailsColumn (Path may be hidden).
                const std::vector<size_t> vis = VisibleDetailsSpecIndices();
                const bool push = detailsResizeMode == FilerColumnResizeMode::PushFollowing;
                if (index >= (int)vis.size() || (!push && index + 1 >= (int)vis.size())) {
                    draggingSplitter = -1;
                    return;
                }
                splitterDragStartA = detailsColumnWidths[vis[index]];
                splitterDragStartB = (index + 1 < (int)vis.size())
                        ? detailsColumnWidths[vis[index + 1]] : 0;
                break;
            }
            case FilerViewType::List:
                splitterDragStartA = std::max(kMinListColumnWidth, style.listColumnWidth);
                break;
            case FilerViewType::BarSize: {
                if (items.empty()) { draggingSplitter = -1; return; }
                // The value column may be on auto: snapshot the width it is
                // actually drawn with, so the drag continues from there.
                BarSizeColumns cols = BarSizeColumnsFor(
                        items.front(), barSizeValueWidth > 0 ? barSizeValueWidth
                                                             : barSizeAutoValueWidth);
                splitterDragStartA = cols.nameWidth;
                splitterDragStartB = cols.valueWidth;
                break;
            }
            default:
                draggingSplitter = -1;
                return;
        }
        if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
        SetMouseCursor(UCMouseCursor::SizeWE);
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::UpdateColumnSplitterDrag(const Point2Di& localPoint) {
        if (draggingSplitter < 0) return;
        int index = draggingSplitter;
        int delta = localPoint.x - splitterDragStartX;

        switch (viewType) {
            case FilerViewType::Details: {
                const std::vector<size_t> vis = VisibleDetailsSpecIndices();
                if (index >= (int)vis.size()) return;
                if (detailsResizeMode == FilerColumnResizeMode::PushFollowing) {
                    // Only the dragged column changes; the ones after it move
                    // along with their widths intact. The flexible Name column
                    // is pinned at the width it is drawn with first, or it
                    // would give way to the column being widened.
                    if (delta == 0) return;
                    detailsNameFlexible = false;
                    int minWidth = (index == 0) ? kMinNameColumnWidth : kMinColumnWidth;
                    detailsColumnWidths[vis[index]] =
                            clampi(splitterDragStartA + delta, minWidth, kMaxDetailsColumnWidth);
                    break;
                }
                // Split-pane semantics: the width the left column gains is
                // taken from the column on the right, so the table keeps
                // spanning the widget. The Name column is derived from what
                // the others leave, which makes dragging the first splitter
                // resize Name by the same amount in the opposite direction.
                if (index + 1 >= (int)vis.size()) return;
                int pairTotal = splitterDragStartA + splitterDragStartB;
                int minLeft = (index == 0) ? kMinNameColumnWidth : kMinColumnWidth;
                int newLeft = clampi(splitterDragStartA + delta, minLeft,
                                     std::max(minLeft, pairTotal - kMinColumnWidth));
                detailsColumnWidths[vis[index]] = newLeft;
                detailsColumnWidths[vis[index + 1]] = pairTotal - newLeft;
                break;
            }
            case FilerViewType::List: {
                // Boundary k sits after k+1 columns and k gaps, so the pointer
                // position divides by the number of columns before it.
                int colsBefore = index + 1;
                int width = splitterDragStartA + delta / colsBefore;
                style.listColumnWidth = std::max(kMinListColumnWidth, width);
                break;
            }
            case FilerViewType::BarSize: {
                if (index == 0) {
                    barSizeNameWidth = std::max(kMinColumnWidth,
                                                splitterDragStartA + delta);
                } else {
                    // Dragging the value splitter right shrinks the label
                    // column: its right edge is pinned to the row's edge.
                    int rowWidth = items.empty() ? 0 : items.front().rect.width;
                    barSizeValueWidth = clampi(splitterDragStartB - delta,
                                               kMinColumnWidth,
                                               std::max(kMinColumnWidth, rowWidth / 2));
                }
                break;
            }
            default:
                return;
        }
        InvalidateFilerLayout();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::EndColumnSplitterDrag() {
        if (draggingSplitter < 0) return;
        draggingSplitter = -1;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
        NotifyColumnWidthsChanged();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::NotifyColumnWidthsChanged() {
        if (onColumnWidthsChanged) onColumnWidthsChanged();
    }

    // ===== ASYNC FOLDER STATS =====
    // The recursive walk behind these stats is the single most expensive
    // thing the widget can do (up to kDirSizeEntryCap directory entries per
    // folder — seconds on a big subtree, cold cache or slow storage). It
    // used to run inline here, on the UI thread, so merely selecting a
    // folder — including the first click of the double-click that opens it —
    // froze the window until the whole subtree had been visited. Now the
    // walk runs on a background worker and callers immediately get a
    // placeholder that is filled in by a posted redraw.
    UltraCanvasFilerWidget::FolderStats
    UltraCanvasFilerWidget::GetFolderStats(const std::string& path) {
        // A remote folder has nothing on this disk to walk.
        if (IsRemoteEntryPath(path)) return FolderStats{};
        std::lock_guard<std::mutex> lk(statsMutex);
        auto it = folderStatsCache.find(path);
        if (it != folderStatsCache.end()) return it->second;

        // Pending marker so repeated calls (every frame while the info bar
        // shows this folder) queue the walk only once.
        folderStatsCache.emplace(path, FolderStats{});
        statsQueue.push_back(path);
        StartFolderStatsWorkerLocked();
        statsCond.notify_one();
        return FolderStats{};
    }

    void UltraCanvasFilerWidget::StartFolderStatsWorkerLocked() {
        if (statsWorker.joinable() || statsShutdown) return;
        statsWorker = StartWorkerThread([this]() { FolderStatsWorkerMain(); });
    }

    void UltraCanvasFilerWidget::StopFolderStatsWorker() {
        {
            std::lock_guard<std::mutex> lk(statsMutex);
            statsShutdown = true;
            statsQueue.clear();
            aspectQueue.clear();
            mediaQueue.clear();
            lockQueue.clear();
            lockHolderQueue.clear();
        }
        statsCond.notify_all();
        if (statsWorker.joinable()) statsWorker.join();
    }

    void UltraCanvasFilerWidget::FolderStatsWorkerMain() {
        for (;;) {
            std::string path;
            std::string aspectPath;
            MediaProbeRequest media;
            std::vector<std::string> lockBatch;
            std::string holderPath;
            bool haveMedia = false;
            uint64_t gen;
            {
                std::unique_lock<std::mutex> lk(statsMutex);
                statsCond.wait(lk, [this]() {
                    return statsShutdown || !statsQueue.empty() ||
                           !aspectQueue.empty() || !mediaQueue.empty() ||
                           !lockQueue.empty() || !lockHolderQueue.empty();
                });
                if (statsShutdown) return;
                // Shortest jobs first: lock probes are one open per file and
                // the whole queue goes in ONE call (on Linux the open-file
                // information is system-wide, so a batch costs what a single
                // file costs), aspect probes (one header read) settle the grid
                // geometry the user is looking at, media probes are a few
                // reads for the info bar / dataset lines, and a recursive
                // folder walk can run for seconds.
                if (!lockQueue.empty()) {
                    lockBatch.assign(lockQueue.begin(), lockQueue.end());
                    lockQueue.clear();
                } else if (!lockHolderQueue.empty()) {
                    // One file, and a cursor is resting on its badge waiting
                    // for the answer: ahead of everything but the listing's
                    // own lock marking.
                    holderPath = std::move(lockHolderQueue.front());
                    lockHolderQueue.pop_front();
                } else if (!aspectQueue.empty()) {
                    aspectPath = std::move(aspectQueue.front());
                    aspectQueue.pop_front();
                } else if (!mediaQueue.empty()) {
                    media = std::move(mediaQueue.front());
                    mediaQueue.pop_front();
                    haveMedia = true;
                } else {
                    path = std::move(statsQueue.front());
                    statsQueue.pop_front();
                }
                gen = statsGeneration;
            }

            if (!lockBatch.empty()) {
                std::vector<FileLockInfo> found;
                RunGuarded("file lock probe", lockBatch.front(), [&]() {
                    // No holder names here: naming the program costs a
                    // Restart Manager session per file on Windows, and the
                    // listing only needs to know THAT a file is held. The
                    // info bar asks for the name of the one selected file.
                    found = ProbeFileLocks(lockBatch, false);
                });
                bool report = false;
                {
                    std::lock_guard<std::mutex> lk(statsMutex);
                    if (statsShutdown) return;
                    if (gen == statsGeneration) {
                        for (size_t i = 0; i < lockBatch.size() && i < found.size(); ++i) {
                            lockCache[lockBatch[i]] = found[i];
                            // Only a file somebody holds changes what is drawn;
                            // "free" is what the pending slot already showed.
                            report = report || found[i].InUse();
                        }
                    }
                }
                if (report) PostFolderStatsRedraw();
                continue;
            }

            if (!holderPath.empty()) {
                // Naming the programs that hold one file: a Restart Manager
                // session on Windows, a /proc walk on Linux - which is why
                // only the hovered file is ever asked.
                FileLockInfo info;
                RunGuarded("file lock holders", holderPath, [&]() {
                    info = ProbeFileLock(holderPath, true);
                });
                bool report = false;
                {
                    std::lock_guard<std::mutex> lk(statsMutex);
                    if (statsShutdown) return;
                    if (gen == statsGeneration && info.InUse()) {
                        lockCache[holderPath] = info;
                        report = !info.holders.empty();
                    }
                }
                // The tooltip is already up with the state-only sentence; put
                // it up again now that it can name the program.
                if (report) PostTooltipRefresh();
                continue;
            }

            if (haveMedia) {
                std::string out;
                RunGuarded("media probe", media.path, [&]() {
                if (media.isImage) {
                    int w = 0, h = 0;
                    if (!ProbeImageDimensions(media.path, w, h)) {
                        // Unknown container (AVIF, HEIC, ...): ask the shared
                        // image cache — same call the thumbnail workers make,
                        // so a later tile decode is a free cache hit, and a
                        // picture saved over is measured as it is now.
                        auto img = UCImage::GetFresh(media.path);
                        if (img) { w = img->GetWidth(); h = img->GetHeight(); }
                    }
                    if (w > 0 && h > 0)
                        out = std::to_string(w) + " × " + std::to_string(h) + " px";
                } else {
                    FilerMediaProbe probe;
                    if (ProbeMediaFile(media.path, media.extension, probe)) {
                        out = FormatDuration(probe.seconds);
                        for (const std::string* part : {&probe.size, &probe.codec}) {
                            if (part->empty()) continue;
                            if (!out.empty()) out += " · ";
                            out += *part;
                        }
                    }
                }
                });
                bool report = false;
                {
                    std::lock_guard<std::mutex> lk(statsMutex);
                    if (statsShutdown) return;
                    if (gen == statsGeneration) {
                        MediaInfoSlot& slot = mediaInfoCache[media.path];
                        slot.text = std::move(out);
                        slot.ready = true;
                        // An empty answer changes nothing the pending ""
                        // did not already show.
                        report = !slot.text.empty();
                    }
                }
                if (report) PostFolderStatsRedraw();
                continue;
            }

            if (!aspectPath.empty()) {
                int w = 0, h = 0;
                float aspect = 0.0f;
                RunGuarded("image size probe", aspectPath, [&]() {
                    if (ProbeImageDimensions(aspectPath, w, h) && w > 0 && h > 0)
                        aspect = static_cast<float>(w) / static_cast<float>(h);
                });
                bool report = false;
                {
                    std::lock_guard<std::mutex> lk(statsMutex);
                    if (statsShutdown) return;
                    if (gen == statsGeneration) {
                        aspectCache[aspectPath] = aspect;
                        // Only a landscape image shortens its row; anything
                        // else keeps the full-height layout already drawn.
                        report = aspect > 1.0f;
                    }
                }
                if (report) {
                    aspectsChanged.store(true);
                    PostFolderStatsRedraw();
                }
                continue;
            }

            // The expensive walk — outside the lock, one folder at a time
            // (a single worker is enough: deep walks are I/O bound).
            FolderStats st;
            st.ready = true;
            std::error_code ec;
            // UTF-8 in, UTF-16 on Windows: a plain string here goes through
            // the ANSI code page and misses a Thai or CJK folder.
            const fs::path walkRoot = PathFromUtf8(path);
            if (fs::is_directory(walkRoot, ec)) {
                // Guarded although every call takes an error_code: the
                // iterator still builds a path object per entry, and a
                // subtree the walk cannot represent must end the count, not
                // the process. Whatever was counted up to there is reported.
                RunGuarded("folder size walk", path, [&]() {
                uint64_t visited = 0;
                for (fs::recursive_directory_iterator rit(
                         walkRoot, fs::directory_options::skip_permission_denied, ec), end;
                     rit != end; rit.increment(ec)) {
                    if (ec) break;
                    if (visited++ >= kDirSizeEntryCap) { st.capped = true; break; }
                    std::error_code fec;
                    if (rit->is_directory(fec)) {
                        ++st.folders;
                    } else {
                        ++st.files;
                        uint64_t sz = rit->file_size(fec);
                        if (!fec) st.bytes += sz;
                    }
                }
                });
            }

            bool report = false;
            {
                std::lock_guard<std::mutex> lk(statsMutex);
                if (statsShutdown) return;
                if (gen == statsGeneration) {   // folder view unchanged
                    folderStatsCache[path] = st;
                    report = true;
                }
            }
            if (report) PostFolderStatsRedraw();
        }
    }

    void UltraCanvasFilerWidget::PostTooltipRefresh() {
        // Not coalesced with the redraw above: this one has to run on the UI
        // thread whether or not anything needs repainting, and there is at
        // most one of them in flight anyway (one cursor, one hovered badge).
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        auto alive = thumbAlive;
        app->PostToUIThread([this, alive]() {
            if (!alive->load()) return;   // widget destroyed meanwhile
            RefreshHoverTooltip();
        });
    }

    void UltraCanvasFilerWidget::PostFolderStatsRedraw() {
        // Coalesced like the thumbnail redraw: one queued UI task picks up
        // however many finished walks preceded it.
        if (statsRedrawPosted.exchange(true)) return;
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) {
            statsRedrawPosted.store(false);
            return;
        }
        auto alive = thumbAlive;
        app->PostToUIThread([this, alive]() {
            if (!alive->load()) return;   // widget destroyed meanwhile
            statsRedrawPosted.store(false);
            // A move / copy question counting a folder shows the new total.
            RefreshLiveDialogFacts();
            // New directory weights change the size-weighted geometries.
            if (viewType == FilerViewType::BarSize ||
                viewType == FilerViewType::TreeMap) {
                effectiveSizesValid = false;
                InvalidateFilerLayout();
            }
            // A freshly probed landscape image shortens the row it sits in.
            if (aspectsChanged.exchange(false) && shrinkThumbnailRows) {
                InvalidateFilerLayout();
            }
            RequestRedraw();
        });
    }

    // ===== FOLDER LISTING PREFETCH =====

    namespace {
        // Grace delay before a batch starts: quick successive navigations
        // replace the queue without any wasted scans, and the folder the user
        // is looking at gets the disk first (thumbnails, stats).
        constexpr auto kPrefetchGraceDelay = std::chrono::milliseconds(300);
        // A cached listing older than this is discarded on use — there is no
        // change watcher, so age bounds how stale a served listing can be.
        constexpr auto kPrefetchMaxAge = std::chrono::seconds(60);
        constexpr size_t kPrefetchMaxFolders = 24;     // cached listings
        constexpr size_t kPrefetchMaxEntries = 50000;  // entries across them
    }

    void UltraCanvasFilerWidget::SetFolderPrefetchEnabled(bool enabled) {
        if (folderPrefetchEnabled == enabled) return;
        folderPrefetchEnabled = enabled;
        std::lock_guard<std::mutex> lk(prefetchMutex);
        ++prefetchGeneration;
        prefetchQueue.clear();
        prefetchCache.clear();
        prefetchLru.clear();
        prefetchCachedEntries = 0;
    }

    void UltraCanvasFilerWidget::QueueFolderPrefetch() {
        if (!folderPrefetchEnabled) return;
        // A remote drive's subfolders are fetched ahead by its host (the
        // remoteListing hook), never by reading this disk.
        if (ShowingRemoteFolder()) return;
        std::lock_guard<std::mutex> lk(prefetchMutex);
        if (prefetchShutdown) return;
        ++prefetchGeneration;      // drops whatever the last folder queued
        prefetchQueue.clear();
        const auto now = std::chrono::steady_clock::now();
        for (const FilerEntry& e : entries) {
            // Real subfolders only: archives list through VirtualFS.
            if (!e.isDirectory || e.isArchive) continue;
            // A listing scanned moments ago is still good; older ones are
            // re-queued so a hit at entry time passes the age check.
            auto it = prefetchCache.find(e.path);
            if (it != prefetchCache.end() &&
                now - it->second.when < std::chrono::seconds(5))
                continue;
            prefetchQueue.push_back(e.path);
            if (prefetchQueue.size() >= kPrefetchMaxFolders) break;
        }
        if (!prefetchQueue.empty()) {
            StartFolderPrefetchWorkerLocked();
            prefetchCond.notify_one();
        }
    }

    bool UltraCanvasFilerWidget::TakePrefetchedListing(const std::string& path,
                                                       std::vector<FilerEntry>& out) {
        PrefetchedListing listing;
        {
            std::lock_guard<std::mutex> lk(prefetchMutex);
            auto it = prefetchCache.find(path);
            if (it == prefetchCache.end()) return false;
            listing = std::move(it->second);
            prefetchCachedEntries -= listing.entries.size();
            prefetchCache.erase(it);   // it becomes the live listing (or is stale)
        }
        if (std::chrono::steady_clock::now() - listing.when > kPrefetchMaxAge)
            return false;
        // The folder must not have changed since the pre-scan. The mtime
        // covers entries added / removed / renamed; a file merely growing
        // inside the window is caught by the age bound above.
        struct stat st{};
        if (::stat(path.c_str(), &st) != 0 || st.st_mtime != listing.dirMtime)
            return false;
        out = std::move(listing.entries);
        return true;
    }

    // ===== FOLDER WATCH =====
    // The shown folder can change without the widget doing anything: another
    // application saves a file into it, a download finishes, a script deletes
    // one. A background worker re-fingerprints the folder every interval and
    // the UI timer below turns a changed fingerprint into a Refresh().

    void UltraCanvasFilerWidget::SetFolderWatchEnabled(bool enabled) {
        if (folderWatchEnabled == enabled) return;
        folderWatchEnabled = enabled;
        if (enabled) {
            WatchFolder(fileListMode ? std::string() : currentPath);
        } else {
            WatchFolder("");        // also stops the native watcher
            StopFolderWatchTimer();
            folderWatchDirty.store(false);
        }
    }

    void UltraCanvasFilerWidget::SetFolderWatchIntervalMs(int ms) {
        const int clamped = std::max(250, ms);
        if (folderWatchIntervalMs == clamped) return;
        folderWatchIntervalMs = clamped;
        folderWatchCond.notify_all();   // the worker picks the new period up
        if (folderWatchTimer != InvalidTimerId) {
            StopFolderWatchTimer();
            ArmFolderWatchTimer();
        }
    }

    uint64_t UltraCanvasFilerWidget::FolderSignature(const std::string& path,
                                                     bool includeHidden) {
        // FNV-1a over the facts a listing shows. Order-independent per entry
        // (each entry's own hash is mixed in with a commutative add), so the
        // order directory_iterator happens to return does not matter.
        auto fnv = [](uint64_t h, uint64_t v) {
            h ^= v;
            h *= 1099511628211ull;
            return h;
        };
        uint64_t total = 0;
        uint64_t count = 0;

        // std::filesystem throughout rather than ::stat: a path is wide on
        // Windows, where ::stat neither takes what path::c_str() returns nor
        // reaches a name outside the local codepage.
        std::error_code ec;
        const auto dirTime = fs::last_write_time(UltraCanvas::PathFromUtf8(path), ec);
        if (ec) return 0;   // gone or unreadable: signature 0
        uint64_t dirHash = fnv(1469598103934665603ull,
                static_cast<uint64_t>(dirTime.time_since_epoch().count()));

        for (fs::directory_iterator it(UltraCanvas::PathFromUtf8(path), ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            const std::string name = PathToUtf8(it->path().filename());
            if (!includeHidden && !name.empty() && name[0] == '.') continue;
            uint64_t h = 1469598103934665603ull;
            for (unsigned char c : name) h = fnv(h, c);
            // The directory_entry answers from what the scan already read where
            // the platform supplies it, so these are not extra syscalls.
            std::error_code entryEc;
            uint64_t sizeValue = 0;
            if (!it->is_directory(entryEc)) {
                const auto size = it->file_size(entryEc);
                sizeValue = entryEc ? 0ull : static_cast<uint64_t>(size);
            }
            h = fnv(h, sizeValue);
            entryEc.clear();
            const auto mtime = it->last_write_time(entryEc);
            if (!entryEc)
                h = fnv(h, static_cast<uint64_t>(mtime.time_since_epoch().count()));
            total += h;
            ++count;
        }
        return fnv(dirHash, total) ^ (count * 1099511628211ull);
    }

    void UltraCanvasFilerWidget::WatchFolder(const std::string& path) {
        std::error_code ec;
        // Only a real directory is watched: an archive interior or a file list
        // has no folder whose changes would mean anything here.
        const std::string target =
                (folderWatchEnabled && !path.empty() &&
                 fs::is_directory(PathFromUtf8(path), ec))
                        ? path : std::string();

        // Every scan ends here, so most calls are a Refresh() of the folder
        // already watched - most often one the watch itself asked for. Read
        // before anything changes; folderWatchPath is only written on this
        // thread, so reading it without the lock is safe.
        const std::string previous =
                nativeWatchActive ? folderWatcher.WatchedPath() : folderWatchPath;
        const bool sameTarget = !target.empty() && target == previous;

        // The operating system can usually tell us the moment something
        // changes - inotify, ReadDirectoryChangesW - which beats re-reading
        // the folder on a timer on both latency and cost. The callback runs on
        // the watcher's thread and does nothing but raise the flag the UI timer
        // already polls, so the rest of the machinery is unchanged.
        //
        // A live watch on this same folder is kept. Restarting it after every
        // scan dropped whatever the folder did in between - and a save is
        // several steps (Firefox writes a placeholder, then a .part file, then
        // renames it): the first step triggered the scan, the rest landed
        // while it ran or while the watch was being replaced, and the listing
        // stayed on the half-saved state for good.
        const bool keepNativeWatch =
                sameTarget && nativeWatchActive && !nativeWatchLost.load();
        if (!keepNativeWatch) {
            folderWatcher.Stop();
            nativeWatchActive = false;
            // Stop() joined the previous backend, so nothing can still be
            // about to report the folder we just left: whatever sets these
            // from here on belongs to the watch started below.
            nativeWatchLost.store(false);
            // News pending about another folder means nothing here. News
            // about this one is kept: the timer clears the flag before it
            // refreshes, so a flag raised since came from a change the scan
            // that just ran may not have seen.
            if (!sameTarget) folderWatchDirty.store(false);
        }
        if (!target.empty() && !keepNativeWatch) {
            nativeWatchActive = folderWatcher.Watch(target,
                    [this]() { folderWatchDirty.store(true); },
                    // A native watch can die on its own - the volume it is on
                    // is unmounted, the share drops, the handle is
                    // invalidated - and until this existed the widget simply
                    // stopped noticing changes and looked frozen. Flagged
                    // here, acted on by the UI timer: the recovery re-targets
                    // the watch machinery, which is the UI thread's to touch.
                    [this]() { nativeWatchLost.store(true); });
        }

        {
            std::lock_guard<std::mutex> lk(folderWatchMutex);
            if (folderWatchShutdown) return;
            const bool sameFolder = (folderWatchPath == target) &&
                                    (folderWatchIncludeHidden == showHiddenFiles);
            // With a native watcher running the fingerprint worker has nothing
            // to do: it would re-scan the folder every interval to learn what
            // the OS just told us.
            folderWatchPath = nativeWatchActive ? std::string() : target;
            folderWatchIncludeHidden = showHiddenFiles;
            // A new folder (or a changed hidden-files setting) needs a fresh
            // baseline: the worker's first fingerprint of it only measures.
            if (!sameFolder) {
                folderWatchHaveBaseline = false;
                folderWatchSignature = 0;
            }
            if (target.empty()) return;
            if (!nativeWatchActive) StartFolderWatchWorkerLocked();
        }
        folderWatchCond.notify_all();
        ArmFolderWatchTimer();
    }

    void UltraCanvasFilerWidget::HandleLostNativeWatch() {
        if (!nativeWatchActive) return;
        // The folder the dead watch was on. Taken before Stop(), which clears
        // it - and Stop() is what joins the backend's finished thread and
        // gives back its descriptor / handle.
        const std::string target = folderWatcher.WatchedPath();
        folderWatcher.Stop();
        nativeWatchActive = false;

        {
            std::lock_guard<std::mutex> lk(folderWatchMutex);
            if (folderWatchShutdown) return;
            // Polled from here on, and deliberately polled even when the
            // folder is gone: a signature of 0 is what a missing folder
            // fingerprints to, so the same comparison notices the volume
            // being plugged back in and re-lists it.
            folderWatchPath = target;
            folderWatchIncludeHidden = showHiddenFiles;
            folderWatchHaveBaseline = false;   // first pass only measures
            folderWatchSignature = 0;
            if (!target.empty()) StartFolderWatchWorkerLocked();
        }
        folderWatchCond.notify_all();
        // A watch normally dies *because* something happened to the folder:
        // list it once now rather than waiting a poll interval to show that
        // the volume it was on is gone.
        if (!target.empty()) folderWatchDirty.store(true);
    }

    void UltraCanvasFilerWidget::StartFolderWatchWorkerLocked() {
        if (folderWatchWorker.joinable() || folderWatchShutdown) return;
        folderWatchWorker = StartWorkerThread([this]() { FolderWatchWorkerMain(); });
    }

    void UltraCanvasFilerWidget::StopFolderWatchWorker() {
        {
            std::lock_guard<std::mutex> lk(folderWatchMutex);
            folderWatchShutdown = true;
            folderWatchPath.clear();
        }
        folderWatchCond.notify_all();
        if (folderWatchWorker.joinable()) folderWatchWorker.join();
    }

    void UltraCanvasFilerWidget::FolderWatchWorkerMain() {
        // The worker never touches widget state beyond the guarded fields and
        // the atomic flag, so teardown is a plain shutdown + join.
        for (;;) {
            std::string path;
            bool includeHidden = false;
            uint64_t known = 0;
            bool haveBaseline = false;
            {
                std::unique_lock<std::mutex> lk(folderWatchMutex);
                folderWatchCond.wait_for(
                        lk, std::chrono::milliseconds(folderWatchIntervalMs),
                        [this]() { return folderWatchShutdown; });
                if (folderWatchShutdown) return;
                path = folderWatchPath;
                includeHidden = folderWatchIncludeHidden;
                known = folderWatchSignature;
                haveBaseline = folderWatchHaveBaseline;
            }
            if (path.empty()) continue;

            // A fingerprint that cannot be taken reads as 0, the same as a
            // folder that is gone: nothing is reported until it works again.
            uint64_t now = 0;
            RunGuarded("folder fingerprint", path, [&]() {
                now = FolderSignature(path, includeHidden);
            });

            std::lock_guard<std::mutex> lk(folderWatchMutex);
            if (folderWatchShutdown) return;
            // Navigated (or the setting changed) while we were scanning: that
            // fingerprint describes a folder nobody is looking at any more.
            if (path != folderWatchPath || includeHidden != folderWatchIncludeHidden)
                continue;
            folderWatchSignature = now;
            if (!haveBaseline) {
                folderWatchHaveBaseline = true;   // first pass only measures
                continue;
            }
            if (now != known) folderWatchDirty.store(true);
        }
    }

    bool UltraCanvasFilerWidget::IsBusyForAutoRefresh() const {
        // A rescan rebuilds `entries` and drops the thumbnail cache: harmless
        // on its own, disastrous in the middle of something the user is doing.
        // The dirty flag stays set, so the refresh lands the moment they stop.
        return renamingIndex >= 0 || pendingRenameIndex >= 0 ||
               draggingItems || dragOutArmed || marqueeActive || marqueeArmed ||
               compressDlg.active || activePopupMenu || archiveJob ||
               fileOp || pendingPaste || pendingDelete
#ifdef ULTRACANVAS_HAS_VIRTUALFS
               || pendingExtract
#endif
               ;
    }

    void UltraCanvasFilerWidget::ArmFolderWatchTimer() {
        if (folderWatchTimer != InvalidTimerId) return;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        // Polling: no point checking more often than the worker re-fingerprints.
        // Native: the flag is already set when the OS said so, and this
        // interval is the only delay left before the user sees it.
        const unsigned int tick = nativeWatchActive
                ? kNativeWatchApplyIntervalMs
                : static_cast<unsigned int>(folderWatchIntervalMs);
        folderWatchTimer = app->StartTimer(tick, true,
                                           [this](TimerId) {
            // The native watch reported itself dead: move to polling before
            // deciding whether anything needs re-listing.
            if (nativeWatchLost.exchange(false)) HandleLostNativeWatch();
            if (!folderWatchDirty.load()) return;
            if (IsBusyForAutoRefresh()) return;   // try again on the next tick
            folderWatchDirty.store(false);
            // Taken before Refresh(), which moves up when the folder itself
            // is what went - and then the folder that went is the news.
            const std::string changed = fileListMode ? std::string() : currentPath;
            Refresh();
            // The listing changed under the host too: its status bar counts and
            // any preview fed from the selection describe the folder as well.
            if (onFolderRefreshed) onFolderRefreshed();
            // And so may its folder tree, which hears of the widget's own
            // operations through onFolderModified but of nothing else: a
            // subfolder another program deleted, or one this widget deleted
            // while a program still held it, which Windows went on listing
            // until that program let go - the tree checked it then, saw it
            // still there, and kept its row for good.
            if (onFolderChangedOnDisk && !changed.empty()) onFolderChangedOnDisk(changed);
        });
    }

    void UltraCanvasFilerWidget::StopFolderWatchTimer() {
        if (folderWatchTimer == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance())
            app->StopTimer(folderWatchTimer);
        folderWatchTimer = InvalidTimerId;
    }

    void UltraCanvasFilerWidget::StartFolderPrefetchWorkerLocked() {
        if (prefetchWorker.joinable() || prefetchShutdown) return;
        prefetchWorker = StartWorkerThread([this]() { FolderPrefetchWorkerMain(); });
    }

    void UltraCanvasFilerWidget::StopFolderPrefetchWorker() {
        {
            std::lock_guard<std::mutex> lk(prefetchMutex);
            prefetchShutdown = true;
            prefetchQueue.clear();
        }
        prefetchCond.notify_all();
        if (prefetchWorker.joinable()) prefetchWorker.join();
    }

    void UltraCanvasFilerWidget::FolderPrefetchWorkerMain() {
        // The worker never posts to the UI thread — it only fills the cache
        // that the next SetPath reads — so teardown is a plain shutdown+join.
        uint64_t gracedGeneration = 0;
        for (;;) {
            std::string path;
            uint64_t gen;
            {
                std::unique_lock<std::mutex> lk(prefetchMutex);
                prefetchCond.wait(lk, [this]() {
                    return prefetchShutdown || !prefetchQueue.empty();
                });
                if (prefetchShutdown) return;
                gen = prefetchGeneration;
                if (gen != gracedGeneration) {
                    // New batch: idle a moment first. A navigation during the
                    // wait bumps the generation and restarts the grace.
                    prefetchCond.wait_for(lk, kPrefetchGraceDelay, [this]() {
                        return prefetchShutdown;
                    });
                    if (prefetchShutdown) return;
                    gracedGeneration = gen;   // this batch had its grace
                    if (gen != prefetchGeneration) continue;   // superseded:
                    // the next round graces the replacing batch itself
                }
                if (prefetchQueue.empty()) continue;
                path = std::move(prefetchQueue.front());
                prefetchQueue.pop_front();
            }

            // Take the folder's mtime before the scan: a change while
            // scanning then fails the equality check at entry time.
            struct stat st{};
            if (::stat(path.c_str(), &st) != 0) continue;

            PrefetchedListing listing;
            listing.dirMtime = st.st_mtime;
            bool scanned = false;
            RunGuarded("folder prefetch", path, [&]() {
                ScanRealDirectory(path, true, listing.entries);
                scanned = true;
            });
            // A listing the scan could not finish is not cached: SetPath
            // would show it as the folder's full content.
            if (!scanned) continue;
            listing.when = std::chrono::steady_clock::now();

            // An oversized listing is not stored — the scan already warmed
            // the OS metadata cache, which is most of the win — and neither
            // is anything from a superseded batch.
            if (listing.entries.size() > kPrefetchMaxEntries) continue;
            {
                std::lock_guard<std::mutex> lk(prefetchMutex);
                if (prefetchShutdown) return;
                if (gen != prefetchGeneration) continue;
                auto it = prefetchCache.find(path);
                if (it != prefetchCache.end()) {
                    prefetchCachedEntries -= it->second.entries.size();
                    prefetchCache.erase(it);
                }
                prefetchCachedEntries += listing.entries.size();
                prefetchCache.emplace(path, std::move(listing));
                prefetchLru.push_back(path);
                // Evict oldest-inserted listings past the budget. The LRU
                // deque may hold paths already taken or replaced; those
                // simply no longer match a cache entry and are skipped.
                while (!prefetchLru.empty() &&
                       (prefetchCache.size() > kPrefetchMaxFolders ||
                        prefetchCachedEntries > kPrefetchMaxEntries)) {
                    std::string victim = std::move(prefetchLru.front());
                    prefetchLru.pop_front();
                    if (victim == path) continue;   // never evict the newest
                    auto vit = prefetchCache.find(victim);
                    if (vit != prefetchCache.end()) {
                        prefetchCachedEntries -= vit->second.entries.size();
                        prefetchCache.erase(vit);
                    }
                }
            }
        }
    }

    // ===== SELECTION INFO BAR =====

    std::string UltraCanvasFilerWidget::EntryExtraInfo(const FilerEntry& e) {
        if (e.isDirectory) return "";
        const bool isImage = e.category == FilerFileCategory::Image;
        if (!isImage && e.category != FilerFileCategory::Audio &&
            e.category != FilerFileCategory::Video)
            return "";
        // Probing reads the file, and a remote one is not on this disk.
        if (IsRemoteEntryPath(e.path)) return "";

        std::lock_guard<std::mutex> lk(statsMutex);
        auto it = mediaInfoCache.find(e.path);
        if (it != mediaInfoCache.end())
            return it->second.text;   // "" while the probe is still pending

        // Probing opens the file — for an exotic image container it decodes
        // it — and this is asked from the paint path (info bar, dataset
        // lines), so the read goes to the worker. The pending slot keeps
        // repeated calls from queueing the file twice; the finished probe
        // posts a redraw that picks the text up.
        mediaInfoCache.emplace(e.path, MediaInfoSlot{});
        mediaQueue.push_back(MediaProbeRequest{e.path, e.extension, isImage});
        StartFolderStatsWorkerLocked();
        statsCond.notify_one();
        return "";
    }

    FileLockInfo UltraCanvasFilerWidget::EntryLockInfo(const FilerEntry& e) {
        // Directories are not probed (what holds one is a program's current
        // directory, which no probe here looks at), and neither is anything
        // inside an archive - those paths are not files on disk.
        if (!showLockState || e.isDirectory || e.path.empty()) return FileLockInfo{};
        if (!listingIsRealDirectory) return FileLockInfo{};
        if (!FileLockProbeAvailable()) return FileLockInfo{};

        std::lock_guard<std::mutex> lk(statsMutex);
        auto it = lockCache.find(e.path);
        if (it != lockCache.end()) return it->second;

        // The probe opens the file, and this is asked from the paint path, so
        // it goes to the worker. The pending slot (Unknown) keeps a file drawn
        // every frame from being queued more than once; the finished probe
        // posts a redraw that picks the answer up.
        lockCache.emplace(e.path, FileLockInfo{});
        lockQueue.push_back(e.path);
        StartFolderStatsWorkerLocked();
        statsCond.notify_one();
        return FileLockInfo{};
    }

    std::string UltraCanvasFilerWidget::EntryAttributeText(const FilerEntry& e) {
        std::string text = e.attributes;
        if (char letter = FileLockAttributeLetter(EntryLockInfo(e).state))
            text += letter;
        return text;
    }

    void UltraCanvasFilerWidget::SetShowLockState(bool show) {
        if (showLockState == show) return;
        showLockState = show;
        {
            // Turning it off drops what was probed; turning it on starts from
            // nothing, so every shown file is asked about again.
            std::lock_guard<std::mutex> lk(statsMutex);
            lockQueue.clear();
            lockCache.clear();
            lockHolderQueue.clear();
            lockHoldersAsked.clear();
        }
        RequestRedraw();
    }

    FileLockState UltraCanvasFilerWidget::GetEntryLockState(const std::string& path) const {
        std::lock_guard<std::mutex> lk(statsMutex);
        auto it = lockCache.find(path);
        return it == lockCache.end() ? FileLockState::Unknown : it->second.state;
    }

    void UltraCanvasFilerWidget::BuildSelectionInfoText(std::string& primary,
                                                        std::string& secondary) {
        primary.clear();
        secondary.clear();

        auto addPart = [&secondary](const std::string& part) {
            if (part.empty()) return;
            if (!secondary.empty()) secondary += " · ";
            secondary += part;
        };
        auto countsText = [](uint64_t files, uint64_t folders) {
            std::string s;
            if (files)
                s += std::to_string(files) + (files == 1 ? " file" : " files");
            if (folders) {
                if (!s.empty()) s += ", ";
                s += std::to_string(folders) + (folders == 1 ? " folder" : " folders");
            }
            return s;
        };

        // The selection is inspected in place: this runs on every repaint, and
        // copying the selected FilerEntrys (GetSelectedEntries) made each
        // frame after a Select All duplicate the whole listing.
        std::vector<const FilerEntry*> sel;
        sel.reserve(selection.size());
        for (size_t idx : selection)
            if (idx < entries.size()) sel.push_back(&entries[idx]);

        if (sel.empty()) {
            // A remote folder of which nothing is in yet: not "0 items".
            if (entries.empty() && !listingPendingStatus.empty()) {
                addPart("Loading folder...");
                return;
            }
            // Folder summary: entry counts + non-recursive size of its files.
            uint64_t files = 0, folders = 0, bytes = 0;
            for (const FilerEntry& e : entries) {
                if (e.isDirectory) ++folders;
                else { ++files; bytes += e.size; }
            }
            addPart(std::to_string(entries.size())
                    + (entries.size() == 1 ? " item" : " items"));
            if (files && folders) addPart(countsText(files, folders));
            if (files) addPart(FormatSize(bytes));
            return;
        }

        if (sel.size() == 1) {
            const FilerEntry& e = *sel.front();
            primary = e.name;
            addPart(e.typeName);
            if (e.isDirectory) {
                FolderStats st = GetFolderStats(e.path);
                if (!st.ready) {
                    // Background walk still running; the finished stats
                    // arrive with a posted redraw.
                    addPart("…");
                } else if (st.files || st.folders || st.bytes) {
                    std::string prefix = st.capped ? "≥ " : "";
                    addPart(prefix + countsText(st.files, st.folders));
                    addPart(prefix + FormatSize(st.bytes));
                }
            } else {
                addPart(FormatSize(e.size));
            }
            std::string extra = EntryExtraInfo(e);
            if (extra.empty()) extra = e.info;   // provider / compression fallback
            addPart(extra);
            addPart(FormatTime(e.modifiedTime));
            std::string attrs = EntryAttributeText(e);
            if (!attrs.empty()) addPart("[" + attrs + "]");
            // Spelled out for the one file the user is looking at: the letter
            // says something is holding it, this says what that means.
            addPart(FileLockText(EntryLockInfo(e)));
            return;
        }

        // Multi selection: counts + summed sizes (folders counted recursively).
        uint64_t files = 0, folders = 0, bytes = 0;
        bool capped = false;
        for (const FilerEntry* ep : sel) {
            const FilerEntry& e = *ep;
            if (e.isDirectory) {
                ++folders;
                FolderStats st = GetFolderStats(e.path);
                bytes += st.bytes;
                // Walks still pending make the sum a lower bound, same as a
                // capped traversal; the posted redraw refines it.
                capped = capped || st.capped || !st.ready;
            } else {
                ++files;
                bytes += e.size;
            }
        }
        primary = std::to_string(sel.size()) + " items selected";
        addPart(countsText(files, folders));
        addPart(std::string(capped ? "≥ " : "") + FormatSize(bytes) + " total");
    }

    void UltraCanvasFilerWidget::DrawSelectionInfoBar(IRenderContext* ctx,
                                                      const Rect2Di& bounds) {
        int h = SelectionInfoBarHeight();
        if (h <= 0 || bounds.height <= h) return;
        Rect2Di bar(bounds.x, bounds.y + bounds.height - h, bounds.width, h);
        ctx->SetFillPaint(style.infoBarBackground);
        ctx->FillRectangle(Rect2Dd(bar));
        ctx->SetStrokePaint(style.gridLineColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawLine(Point2Dd(bar.x, bar.y), Point2Dd(bar.x + bar.width, bar.y));

        std::string primary, secondary;
        BuildSelectionInfoText(primary, secondary);
        if (primary.empty() && secondary.empty()) return;

        FontStyle fsty;
        fsty.fontFamily = style.fontFamily;
        fsty.fontSize = style.fontSize;

        int pad = 8;
        int x = bar.x + pad;
        int avail = bar.width - 2 * pad;
        if (avail <= 0) return;

        if (!primary.empty()) {
            fsty.fontWeight = FontWeight::Bold;
            ctx->SetFontStyle(fsty);
            // Leave room for the details after a long name.
            int nameMax = secondary.empty() ? avail : std::max(60, avail * 3 / 5);
            std::string shown = EllipsizeText(ctx, primary, nameMax);
            Size2Di ts = ctx->GetTextLineDimensions(shown);
            ctx->SetTextPaint(style.infoBarTextColor);
            ctx->DrawText(shown, Point2Dd(x, bar.y + (h - ts.height) / 2.0));
            x += ts.width;
            avail -= ts.width;
        }
        if (!secondary.empty() && avail > 12) {
            std::string text = primary.empty() ? secondary : ("  ·  " + secondary);
            fsty.fontWeight = FontWeight::Normal;
            ctx->SetFontStyle(fsty);
            std::string shown = EllipsizeText(ctx, text, avail);
            Size2Di ts = ctx->GetTextLineDimensions(shown);
            ctx->SetTextPaint(style.secondaryTextColor);
            ctx->DrawText(shown, Point2Dd(x, bar.y + (h - ts.height) / 2.0));
        }
    }

    void UltraCanvasFilerWidget::GetSelectionInfo(std::string& primary,
                                                  std::string& secondary) {
        BuildSelectionInfoText(primary, secondary);
    }

    void UltraCanvasFilerWidget::ReportSelectionInfoChange() {
        if (!onSelectionInfoChanged) return;
        std::string primary, secondary;
        BuildSelectionInfoText(primary, secondary);
        std::string key = primary + '\x1f' + secondary;
        if (key == reportedSelectionInfo) return;
        reportedSelectionInfo = std::move(key);
        // Posted, not called: this runs inside the paint, and a host that
        // answers by setting a label's text should not do it mid-frame.
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        auto alive = thumbAlive;
        app->PostToUIThread([this, alive]() {
            if (!alive->load()) return;   // widget destroyed meanwhile
            if (onSelectionInfoChanged) onSelectionInfoChanged();
        });
    }

    bool UltraCanvasFilerWidget::IsInInfoBar(const Point2Di& localPoint) const {
        int h = InfoBarHeight();
        if (h <= 0) return false;
        auto b = GetLocalBounds();
        return localPoint.y >= static_cast<int>(b.y + b.height) - h;
    }

    // ===== HIT TESTING =====
    Point2Di UltraCanvasFilerWidget::ToContentPoint(const Point2Di& localPoint) const {
        return Point2Di(localPoint.x + scrollOffsetX, localPoint.y + scrollOffsetY);
    }

    int UltraCanvasFilerWidget::ItemAt(const Point2Di& contentPoint) const {
        for (const ItemLayout& it : items) {
            if (it.rect.Contains(contentPoint))
                return static_cast<int>(it.entryIndex);
        }
        return -1;
    }

    float UltraCanvasFilerWidget::ItemNameFontSize() const {
        switch (viewType) {
            case FilerViewType::ThumbnailsSmall:
            case FilerViewType::ThumbnailsMedium:
            case FilerViewType::ThumbnailsBig:
            case FilerViewType::ThumbnailsMaximized:
            case FilerViewType::TreeMap:
                return style.smallFontSize;
            default:
                return style.fontSize;
        }
    }

    bool UltraCanvasFilerWidget::IsOnItemName(const ItemLayout& item,
                                              const Point2Di& contentPoint) const {
        // The icon is never the name (clicking it never starts a rename).
        if (item.imageRect.Contains(contentPoint)) return false;

        switch (viewType) {
            case FilerViewType::ThumbnailsSmall:
            case FilerViewType::ThumbnailsMedium:
            case FilerViewType::ThumbnailsBig:
            case FilerViewType::ThumbnailsMaximized:
            case FilerViewType::TreeMap: {
                // Caption sits below the icon.
                int capTop = item.imageRect.y + item.imageRect.height;
                return contentPoint.y >= capTop;
            }
            default: {
                // Row views: the name runs to the right of the icon. In the
                // column views it is limited to its own column, so the other
                // columns (and the size bar) still open the entry.
                int nameLeft = item.imageRect.x + item.imageRect.width;
                int nameRight = item.rect.x + item.rect.width;
                if (viewType == FilerViewType::Details && !detailsColumns.empty()) {
                    nameRight = detailsColumns[0].x + detailsColumns[0].width;
                } else if (viewType == FilerViewType::BarSize) {
                    BarSizeColumns cols = BarSizeColumnsFor(
                            item, barSizeValueWidth > 0 ? barSizeValueWidth
                                                        : barSizeAutoValueWidth);
                    nameRight = cols.nameX + cols.nameWidth;
                }
                return contentPoint.x >= nameLeft && contentPoint.x < nameRight;
            }
        }
    }

    int UltraCanvasFilerWidget::IconMenuActionAt(const Point2Di& localPoint,
                                                 size_t& outEntry) const {
        for (const IconMenuHit& h : iconMenuHits) {
            Rect2Di screenRect(h.rect.x - scrollOffsetX, h.rect.y - scrollOffsetY,
                               h.rect.width, h.rect.height);
            if (screenRect.Contains(localPoint)) {
                outEntry = h.entryIndex;
                return static_cast<int>(h.action);
            }
        }
        return -1;
    }

    int UltraCanvasFilerWidget::DetailsHeaderColumnAt(const Point2Di& localPoint) const {
        if (viewType != FilerViewType::Details) return -1;
        Rect2Di area = ContentBounds();
        if (localPoint.y < area.y || localPoint.y > area.y + detailsHeaderHeight)
            return -1;
        const int x = localPoint.x + scrollOffsetX;   // the header scrolls sideways
        for (size_t i = 0; i < detailsColumns.size(); ++i) {
            const DetailsColumn& c = detailsColumns[i];
            if (c.sortable && x >= c.x && x < c.x + c.width)
                return static_cast<int>(i);
        }
        return -1;
    }

    // ===== HOVER TOOLTIPS =====
    // Two things under the cursor can describe themselves: a hover icon-menu
    // button (its action) and an item name that did not fit the space it was
    // drawn in (the full name). The button wins where they overlap, so in the
    // Details view the name column tells the user the file name while the icon
    // strip — which sits over the columns to its right — keeps describing its
    // buttons.
    void UltraCanvasFilerWidget::UpdateHoverTooltip(const Point2Di& localPoint,
                                                    const Point2Di& windowPoint) {
        TooltipTarget target = TooltipTarget::NoneTarget;
        size_t entry = 0;
        int action = -1;
        std::string text;

        size_t iconEntry = 0;
        int iconAction = IconMenuActionAt(localPoint, iconEntry);
        if (iconAction >= 0) {
            // Say what each button does to the file and give its keyboard
            // shortcut, so the strip also teaches the keys.
            static const char* kIconMenuTips[] = {
                "Copy to clipboard (Ctrl+C)",
                "Cut to clipboard (Ctrl+X)",
                "Rename (F2)",
                "Delete (Del)",
            };
            target = TooltipTarget::IconButton;
            entry  = iconEntry;
            action = iconAction;
            text   = kIconMenuTips[iconAction];
            if (!IconMenuActionEnabled(static_cast<IconMenuAction>(iconAction))) {
                static const char* kIconMenuOffTips[] = {
                    "",
                    "Cut is not available on a drive - copy, then delete",
                    "Rename is not available on this drive",
                    "Delete is not available on this drive",
                };
                text = kIconMenuOffTips[iconAction];
            }
        } else if (renamingIndex < 0 && !IsInInfoBar(localPoint) &&
                   hoveredSplitter < 0) {
            Point2Di content = ToContentPoint(localPoint);
            // The padlock badge says what it means: which program is holding
            // the file, and what that stops. It wins over the name underneath
            // it - it is the smaller target, and the one the cursor was aimed
            // at - and it answers whether or not name tooltips are on.
            size_t lockEntry = 0;
            if (LockBadgeAt(content, lockEntry)) {
                text = LockTooltipText(entries[lockEntry]);
                if (!text.empty()) {
                    target = TooltipTarget::LockBadge;
                    entry  = lockEntry;
                }
            }
            if (target == TooltipTarget::NoneTarget && nameTooltips) {
                for (const ItemLayout& item : items) {
                    if (!item.rect.Contains(content)) continue;
                    if (item.entryIndex < nameTruncated.size() &&
                        nameTruncated[item.entryIndex] &&
                        IsOnItemName(item, content)) {
                        target = TooltipTarget::ItemName;
                        entry  = item.entryIndex;
                        text   = DisplayNameOf(entries[item.entryIndex]);
                    }
                    break;
                }
            }
        }

        // Nothing changed: leave the tooltip (and its show timer) alone so it
        // does not restart on every pixel of movement.
        if (target == tooltipTarget && entry == tooltipEntry && action == tooltipAction)
            return;
        tooltipTarget = target;
        tooltipEntry  = entry;
        tooltipAction = action;

        auto* win = GetWindow();
        if (!win || target == TooltipTarget::NoneTarget || text.empty()) {
            UltraCanvasTooltipManager::HideTooltip();
            return;
        }
        UltraCanvasTooltipManager::UpdateAndShowTooltip(win, text, windowPoint);
    }

    void UltraCanvasFilerWidget::HideHoverTooltip() {
        if (tooltipTarget == TooltipTarget::NoneTarget) return;
        tooltipTarget = TooltipTarget::NoneTarget;
        tooltipAction = -1;
        UltraCanvasTooltipManager::HideTooltip();
    }

    void UltraCanvasFilerWidget::RefreshHoverTooltip() {
        // Only the padlock badge's text can arrive after the tooltip is up
        // (the holder probe is a background call), and re-deriving it is what
        // turns "In use by another program" into the program's name without
        // the user moving the cursor.
        if (tooltipTarget != TooltipTarget::LockBadge) return;
        if (tooltipEntry >= entries.size()) return;
        auto* win = GetWindow();
        if (!win) return;
        const std::string text = LockTooltipText(entries[tooltipEntry]);
        if (text.empty()) { HideHoverTooltip(); return; }
        UltraCanvasTooltipManager::UpdateAndShowTooltip(win, text,
                                                        lastPointerWindow);
    }

    std::string UltraCanvasFilerWidget::LockTooltipText(const FilerEntry& e) {
        const FileLockInfo info = EntryLockInfo(e);
        std::string text = FileLockText(info);
        if (text.empty()) return text;
        // Nothing named the holder yet: ask for this one file, once. The
        // answer lands in the same cache entry and puts the tooltip up again
        // with the program's name in it.
        if (info.holders.empty()) {
            std::lock_guard<std::mutex> lk(statsMutex);
            if (lockHoldersAsked.insert(e.path).second) {
                lockHolderQueue.push_back(e.path);
                StartFolderStatsWorkerLocked();
                statsCond.notify_one();
            }
        }
        return text;
    }

    void UltraCanvasFilerWidget::RememberPointer(const UCEvent& event) {
        pointerInside = true;
        lastPointerLocal  = Point2Di(event.pointer.x, event.pointer.y);
        lastPointerWindow = Point2Di(event.pointerWindow.x, event.pointerWindow.y);
    }

    // The hover highlight, the hover icon-menu and the tooltip describe the
    // file under the pointer — but the pointer is not the only thing that
    // moves. The wheel, the scrollbar, keyboard navigation revealing an entry,
    // a resize or a rescan all slide the files past a cursor that never moved,
    // and a hover worked out only on MouseMove then stays glued to the file it
    // was first put on: the icon-menu toolbar rides away with the old item
    // instead of appearing on the one now under the cursor. Every paint runs
    // this, which re-derives the hover whenever the content moved under the
    // pointer since it was last worked out.
    void UltraCanvasFilerWidget::RefreshHoverState() {
        const bool contentMoved = scrollOffsetX != hoverScrollX ||
                                  scrollOffsetY != hoverScrollY ||
                                  layoutGeneration != hoverLayoutGeneration;
        if (!contentMoved && !hoverDirty) return;
        hoverScrollX = scrollOffsetX;
        hoverScrollY = scrollOffsetY;
        hoverLayoutGeneration = layoutGeneration;
        hoverDirty = false;
        if (!pointerInside) return;
        // A gesture that owns the pointer is not hovering: an item drag and a
        // rubber band both drop the hover for their duration (and autoscroll
        // while they run), a splitter drag keeps the pointer on the splitter
        // and a scrollbar drag keeps it on the bar. Their own end restores the
        // hover on the next move.
        if (draggingItems || marqueeActive || draggingSplitter >= 0 ||
            draggingScrollbar) {
            hoverDirty = true;   // worked out by the first paint after it ends
            return;
        }

        const Point2Di local = lastPointerLocal;
        int newHover = IsInInfoBar(local) ? -1 : ItemAt(ToContentPoint(local));
        // Unlike MouseMove this cannot let an icon-menu button hold the hover
        // on its item: iconMenuHits still says where the buttons were *before*
        // the content moved. The paint this runs in rebuilds them under the
        // item that is there now, so the next move has current rects again.
        // No RequestRedraw() here: this runs from the paint that is about to
        // draw the items, so the new hover lands in that same frame.
        hoveredIndex = newHover;
        UpdateHoverTooltip(local, lastPointerWindow);
    }

    // ===== INTERACTION =====
    void UltraCanvasFilerWidget::HandleItemClick(int index, bool ctrl, bool shift) {
        if (index < 0) {
            ClearSelection();
            return;
        }
        size_t idx = static_cast<size_t>(index);
        if (shift && lastClickedIndex >= 0) {
            size_t from = std::min<size_t>(lastClickedIndex, idx);
            size_t to = std::max<size_t>(lastClickedIndex, idx);
            if (!ctrl) selection.clear();
            for (size_t i = from; i <= to; ++i) {
                if (std::find(selection.begin(), selection.end(), i) == selection.end())
                    selection.push_back(i);
            }
        } else if (ctrl) {
            auto it = std::find(selection.begin(), selection.end(), idx);
            if (it != selection.end()) selection.erase(it);
            else selection.push_back(idx);
            lastClickedIndex = index;
        } else {
            selection.clear();
            selection.push_back(idx);
            lastClickedIndex = index;
        }
        FireSelectionChanged();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::ActivateEntry(size_t index) {
        if (index >= entries.size()) return;
        const FilerEntry e = entries[index];   // copy: SetPath frees `entries`
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        // Archives open like folders: descending SetPath()s into the archive
        // and ScanFolder() lists its interior through VirtualFS.
        bool enters = e.isDirectory || e.isArchive;
#else
        // Without VirtualFS an archive can't be browsed — activate it like
        // any other file instead of navigating into an empty view.
        bool enters = e.isDirectory;
#endif
#ifdef __APPLE__
        // On the system that can run them, an application bundle is launched
        // rather than opened as the folder it is — the Finder's rule.
        // Everywhere else navigating in is the only thing the machine can do
        // with a Mac application, so it keeps the folder behaviour.
        if (e.isBundle && e.category == FilerFileCategory::Executable)
            enters = false;
#endif
        if (enters) {
            // A host that shows this display beside another may take the
            // step over (onFolderActivated); otherwise the folder is entered
            // here.
            if (onFolderActivated && onFolderActivated(e)) return;
            SetPath(e.path);
            return;
        }
        // A shortcut to a folder opens that folder - the file it is stays
        // out of the way, exactly as it does in Explorer.
        if (e.isShortcut && !e.linkTarget.empty()) {
            std::error_code lec;
            if (fs::is_directory(PathFromUtf8(e.linkTarget), lec) && !lec) {
                SetPath(e.linkTarget);
                return;
            }
        }
        // A file the type filter dims is on display, not on offer: the user
        // can see it is there, and opening it does nothing, as a disabled
        // control does nothing. (Folders and archives entered above, filter
        // or not; a Hide filter never lists such a file in the first place.)
        if (!EntryPassesFileTypeFilter(e)) return;
        if (FetchBeforeOpening(e, [this](const FilerEntry& here) { OpenActivatedEntry(here); }))
            return;
        OpenActivatedEntry(e);
    }

    bool UltraCanvasFilerWidget::FetchBeforeOpening(
            const FilerEntry& e, std::function<void(const FilerEntry&)> open) {
        // A file iCloud (or another provider) has not put on the device is
        // fetched first, and opened once it is here: nothing could read it
        // before. The view lists it again afterwards, as the file it now is.
        if (!e.notDownloaded && !FolderAccess::NeedsDownload(e.path)) return false;
        ShowLaunchPointer();
        auto alive = thumbAlive;
        FolderAccess::Download(e.path, [this, alive, e, open = std::move(open)](
                                               bool ok, const std::string& why) {
            if (!alive->load()) return;
            if (!ok) {
                ReportError(TrF("\"{0}\" could not be downloaded: {1}", e.name, why));
                return;
            }
            FilerEntry here = e;
            here.notDownloaded = false;
            Refresh();
            if (open) open(here);
        });
        return true;
    }

    void UltraCanvasFilerWidget::OpenActivatedEntry(const FilerEntry& e) {
        if (onFileActivated) {
            onFileActivated(e);
            return;
        }
        if (activateOpensDefault) {
            // No host callback: Explorer semantics for simple embedders.
            OpenEntryWithOS(e);
        }
    }

    void UltraCanvasFilerWidget::ShowLaunchPointer() {
        if (auto* win = GetWindow()) win->ShowBusyPointer();
    }

    void UltraCanvasFilerWidget::OpenEntryWithOS(const FilerEntry& e) {
        if (FetchBeforeOpening(e, [this](const FilerEntry& here) { OpenEntryWithOS(here); }))
            return;
        std::error_code ec;
        // An application bundle is a directory, and launching it is the
        // platform's business: the "Other application" launch path already
        // knows what a .app is on macOS.
        if (e.isBundle && fs::is_directory(UltraCanvas::PathFromUtf8(e.path), ec) && !ec) {
            std::string bundleError;
            ShowLaunchPointer();
            if (!FileAssociations::OpenWithApplicationPath(e.path, {}, bundleError))
                ReportError(bundleError);
            return;
        }
        // Only a real file — an entry inside an archive is a virtual path no
        // external application (or the kernel) can read. A program in there
        // is unpacked first and started from where it was unpacked to.
        if (!fs::is_regular_file(UltraCanvas::PathFromUtf8(e.path), ec) || ec) {
            if (CanExtractAndRun(e)) ExtractAndRunEntry(e);
            return;
        }
        // A web location holds an address, and opening the file itself would
        // hand a property list to a text editor.
        if (e.isShortcut && e.extension == "webloc") {
            std::string url;
            if (ReadWebLocation(e.path, url) && !url.empty()) {
                ShowLaunchPointer();
                OpenURL(url);
                return;
            }
        }
        // A desktop entry is a launcher: what it means is the program it
        // names, or the address it points at. Opening the file itself would
        // hand a text file to a text editor.
        if (e.isShortcut && e.extension == "desktop") {
            UCDesktopEntry desktop;
            if (ReadDesktopEntry(e.path, desktop)) {
                if (desktop.kind == UCDesktopEntry::Kind::Link &&
                    !desktop.url.empty()) {
                    ShowLaunchPointer();
                    OpenURL(desktop.url);
                    return;
                }
                if (!desktop.exec.empty()) {
                    // The platform's launcher expands the Exec line and
                    // detaches the process; on a system that does not know
                    // desktop entries this falls back to running the file,
                    // which fails cleanly and is reported.
                    std::string launchError;
                    ShowLaunchPointer();
                    if (!FileAssociations::OpenWithApplicationPath(
                                e.path, {}, launchError))
                        ReportError(launchError);
                    return;
                }
            }
        }
#ifndef _WIN32
        // Off Windows nothing knows what a .lnk is, so opening the shortcut
        // would open the shortcut - what the user means is the file it
        // points at. (On Windows the shell resolves it, and better: it keeps
        // the arguments and the working directory the link carries.) A host
        // that can run Windows programs itself installs onFileActivated and
        // never reaches this.
        if (e.isShortcut && !e.linkTarget.empty() &&
            fs::is_regular_file(PathFromUtf8(e.linkTarget), ec) && !ec) {
            FilerEntry target = e;
            target.path = e.linkTarget;
            target.name = PathToUtf8(PathFromUtf8(e.linkTarget).filename());
            target.extension = LowerExtension(target.name);
            target.isShortcut = false;
            target.linkTarget.clear();
            ApplyEntryTypeInfo(target);
            OpenEntryWithOS(target);
            return;
        }
#endif
        std::string error;
        switch (FileAssociations::ClassifyExecutable(e.path)) {
            case FileAssociations::ExecutableKind::Binary:
                // A native program: running it IS opening it (on Windows
                // this case never fires — ShellExecute's "open" verb below
                // already runs executables).
                ShowLaunchPointer();
                if (!FileAssociations::LaunchExecutable(e.path, error))
                    ReportError(error);
                return;
            case FileAssociations::ExecutableKind::Script:
                // A script is as much a document as a program — ask.
                ShowRunOrOpenDialog(e);
                return;
            default:
                break;
        }
        ShowLaunchPointer();
        if (!FileAssociations::OpenWithDefaultApplication({e.path}, error))
            ReportError(error);
    }

    void UltraCanvasFilerWidget::ShowRunOrOpenDialog(const FilerEntry& e) {
        auto self = this;
        const std::string path = e.path;
        auto run = [self, path]() {
            std::string error;
            self->ShowLaunchPointer();
            if (!FileAssociations::LaunchExecutable(path, error))
                self->ReportError(error);
        };
        auto open = [self, path]() {
            std::string error;
            self->ShowLaunchPointer();
            if (!FileAssociations::OpenWithDefaultApplication({path}, error))
                self->ReportError(error);
        };

        OperationDialogSpec spec;
        spec.title = Tr("Run or open");
        spec.type = DialogType::Question;
        // Whole sentences, translated, the name as {0}: the question was
        // English in every language.
        spec.question = TrF("\"{0}\" is an executable script.", RepairLegacyEncodedName(e.name));
        spec.facts = "**" + Tr("File:") + "** " + FactPath(e.path);
        spec.note = Tr("Run starts it. Open shows its contents in the program for its type.");
        spec.buttons = {{Tr("Run"), DialogButtonRole::Default},
                        {Tr("Open"), DialogButtonRole::Normal},
                        {Tr("Cancel"), DialogButtonRole::Cancel}};
        spec.width = 560;
        // In the delete question's look: the script's icon beside the
        // question, its folder as breadcrumbs, what the answers do in a
        // tinted box.
        spec.noteTone = OperationNoteTone::Info;
        const FilerEntry pictured = ReadForDisplay(e);
        BuildOperationHead(spec, &pictured,
                           {{Tr("Folder:"), PathToUtf8(PathFromUtf8(e.path).parent_path())}});
        const bool shown = ShowOperationDialog(spec,
                [run, open](size_t button, bool) {
                    if (button == 0) run();
                    else if (button == 1) open();
                },
                nullptr);
        if (!shown) open();   // dialogs disabled — open, the old fixed behavior
    }

    void UltraCanvasFilerWidget::OpenContextMenu(const Point2Di& localPoint) {
        auto win = GetWindow();
        if (!win) return;

        std::vector<FilerEntry> targets = GetSelectedEntries();
        bool hasSel = !targets.empty();
        bool singleSel = targets.size() == 1;
        bool anyArchive = false;
        for (const FilerEntry& t : targets) if (t.isArchive) anyArchive = true;

        activePopupMenu = std::make_shared<UltraCanvasMenu>(
                GetIdentifier() + "_ctx", 0, 0, 230, 0);
        activePopupMenu->SetMenuType(MenuType::PopupMenu);
        auto& menu = *activePopupMenu;

        // Every entry of this menu carries an icon (MenuIconPath), so the
        // labels line up behind one icon column.
        auto addAction = [&menu](const std::string& label, const char* icon,
                                 bool enabled, std::function<void()> cb,
                                 const std::string& shortcut = "") {
            MenuItemData item = shortcut.empty()
                    ? MenuItemData::Action(label, MenuIconPath(icon), std::move(cb))
                    : MenuItemData::ActionWithShortcut(label, shortcut,
                                                       MenuIconPath(icon),
                                                       std::move(cb));
            item.enabled = enabled;
            menu.AddItem(item);
        };

        // Open with > , first in the menu: opening a file is what the menu
        // is opened for most often. The entry itself opens the selection
        // with the OS default application — a click on "Open with" is a
        // double-click. Its submenu lists the applications the OS registers
        // for the selection (default application first — see
        // UltraCanvasFileAssociations), then the host's AddOpenWithApp
        // entries, then the file-dialog picker. Both need launchable paths:
        // files only (no folders), really on disk (an entry inside an
        // archive is a virtual path no external application can read).
        {
            bool openable = hasSel;
            std::vector<std::string> targetPaths;
            for (const FilerEntry& t : targets) {
                if (t.isDirectory) { openable = false; break; }
                targetPaths.push_back(t.path);
            }
            if (openable) {
                std::error_code ec;
                for (const std::string& p : targetPaths) {
                    if (fs::is_regular_file(PathFromUtf8(p), ec) && !ec) continue;
                    openable = false;
                    break;
                }
            }
            // The OS-registered section is what SetSystemOpenWithEnabled
            // switches off; the default-open click stays either way.
            const bool launchable = systemOpenWith && openable;

            std::vector<MenuItemData> openItems;
            if (launchable) {
                // Served from the prewarm cache (the folder scan queued this
                // folder's extensions) — no database parse on the UI thread.
                for (const FileAssociationApp& app :
                     FileAssociations::GetApplicationsForFiles(targetPaths)) {
                    auto cb = [this, app]() {
                        std::vector<std::string> paths;
                        for (const FilerEntry& e : GetSelectedEntries())
                            if (!e.isDirectory) paths.push_back(e.path);
                        if (paths.empty()) return;
                        std::string error;
                        if (!FileAssociations::OpenWithApplication(app, paths, error))
                            ReportError(error);
                    };
                    // The application's own icon where the system names one,
                    // else a plain window: every entry keeps the icon column.
                    openItems.push_back(MenuItemData::Action(
                            app.name,
                            app.iconPath.empty() ? MenuIconPath("application.svg") : app.iconPath,
                            cb));
                }
            }
            if (!openWithApps.empty() && !openItems.empty())
                openItems.push_back(MenuItemData::Separator());
            for (const FilerOpenWithApp& app : openWithApps) {
                auto onOpen = app.onOpen;
                auto cb = [this, onOpen]() {
                    if (onOpen) onOpen(GetSelectedEntries());
                };
                openItems.push_back(MenuItemData::Action(
                        app.label,
                        app.iconPath.empty() ? MenuIconPath("application.svg") : app.iconPath,
                        cb));
            }
            if (launchable) {
                if (!openItems.empty())
                    openItems.push_back(MenuItemData::Separator());
                openItems.push_back(MenuItemData::Action(
                        Tr("Other application…"), MenuIconPath("apps-choose.svg"),
                        [this]() { OpenSelectionWithChooser(); }));
            }
            if (openItems.empty()) {
                MenuItemData none = MenuItemData::Action(Tr("(no applications)"), []() {});
                none.enabled = false;
                openItems.push_back(none);
            }
            MenuItemData openWith = MenuItemData::Submenu(
                    Tr("Open with"), MenuIconPath("open-with.svg"), openItems);
            if (openable) {
                openWith.onClick = [this]() { OpenSelectionWithDefaultApp(); };
            }
            menu.AddItem(openWith);
        }
        // The host's own ways to open these (openMenuProvider), beside the
        // system's.
        if (hasSel && openMenuProvider) {
            for (const MenuItemData& item : openMenuProvider(targets)) menu.AddItem(item);
        }
        // A program inside an archive: the one way to start it. Only shown
        // where it applies - greyed out on every other entry, it would be
        // noise in the menu of every file.
        if (singleSel && CanExtractAndRun(targets.front())) {
            const FilerEntry program = targets.front();
            addAction(Tr("Extract and Run"), "run.svg", true,
                      [this, program]() { ExtractAndRunEntry(program); });
        }
        menu.AddItem(MenuItemData::Separator());

        // Search-result displays put "Open Path" first: the entries come from
        // different folders, so jumping to an entry's folder is the primary
        // action there.
        if (showOpenPathItem) {
            size_t openIdx = hasSel ? selection.front() : 0;
            addAction(openPathItemLabel, "folder.svg", hasSel, [this, openIdx]() {
                if (openIdx >= entries.size()) return;
                const FilerEntry e = entries[openIdx];
                if (onOpenPath) onOpenPath(e);
                else SetPath(PathToUtf8(PathFromUtf8(e.path).parent_path()));
            });
            menu.AddItem(MenuItemData::Separator());
        }

        addAction(Tr("Copy"), "copy.svg", hasSel, [this]() { CopySelection(); }, "Ctrl+C");
        // Cut and Duplicate are greyed out on a drive rather than offered and
        // then refused: a move off a drive is a download plus a destructive
        // delete, and a duplicate is a server-side copy no provider has.
        // Paste stays live - into a drive it uploads, out of one it downloads.
        addAction(Tr("Cut"), "cut.svg", hasSel && !ShowingRemoteFolder(),
                  [this]() { CutSelection(); }, "Ctrl+X");
        addAction(Tr("Paste"), "paste.svg", ClipboardHasContent(),
                  [this]() { Paste(); }, "Ctrl+V");
        // Rename and the deletes are greyed out on a drive the host cannot
        // carry them out on, rather than offered and then refused.
        addAction(Tr("Delete"), "delete.svg", hasSel && CanDeleteHere(), [this]() {
            DeleteSelection(FilerDeleteMode::MoveToTrash);
        }, "Del");
        addAction(Tr("Delete Permanently"), "delete-permanently.svg",
                  hasSel && CanDeleteHere(), [this]() {
            DeleteSelection(FilerDeleteMode::Permanently);
        }, "Shift+Del");
        addAction(Tr("Duplicate"), "duplicate.svg", hasSel && !ShowingRemoteFolder(),
                  [this]() { DuplicateSelection(); }, "Ctrl+D");
        {
            size_t renameIdx = singleSel ? selection.front() : 0;
            addAction(Tr("Rename"), "rename.svg", singleSel && CanRenameHere(),
                      [this, renameIdx]() { StartRename(renameIdx); }, "F2");
        }
        menu.AddItem(MenuItemData::Separator());

        // New >
        {
            std::vector<MenuItemData> newItems;
            // A folder first, above the document kinds and set apart from them
            // — it is the entry this submenu is opened for most often.
            newItems.push_back(MenuItemData::ActionWithShortcut(
                    Tr("Folder"), "Ctrl+F", NewFolderIconPath(), [this]() { CreateNewFolder(); }));
            newItems.push_back(MenuItemData::Separator());
            for (const FilerNewDocumentType& t : newDocumentTypes) {
                FilerNewDocumentType copy = t;
                newItems.push_back(MenuItemData::Action(
                        t.label, NewDocumentIconPath(t), [this, copy]() { CreateNewDocument(copy); }));
            }
            menu.AddItem(MenuItemData::Submenu(Tr("New"), MenuIconPath("new.svg"), newItems));
        }
        // Refresh: the folder read again - the one folder entry right-clicked,
        // or the folder on display. What changed there behind the display's
        // back (another program, another device on a remote drive) shows
        // without leaving the folder and coming back. The host carries it out
        // when it asked to (onRefreshRequested): a remote folder answered
        // from a cache has to be asked of its server again first.
        {
            const bool onFolder = singleSel && targets.front().isDirectory;
            const std::string folder = onFolder ? targets.front().path : currentPath;
            addAction(Tr("Refresh"), "refresh.svg", true, [this, folder]() {
                if (onRefreshRequested && !folder.empty()) onRefreshRequested(folder);
                else Refresh();
            });
        }
        menu.AddItem(MenuItemData::Separator());

        // Compress > (pick the archive format)
        {
            bool canCompress = !entries.empty();
            struct CompressFormat { const char* label; const char* ext; };
            static const CompressFormat compressFormats[] = {
                {"ZIP (.zip)",             "zip"},
                {"7-Zip (.7z)",            "7z"},
                {"TAR (.tar)",             "tar"},
                {"TAR + gzip (.tar.gz)",   "tar.gz"},
                {"TAR + bzip2 (.tar.bz2)", "tar.bz2"},
                {"TAR + xz (.tar.xz)",     "tar.xz"},
                {"TAR + Zstd (.tar.zst)",  "tar.zst"},
            };
            std::vector<MenuItemData> compressItems;
            for (const CompressFormat& f : compressFormats) {
                std::string ext = f.ext;
                std::string label = f.label;
                MenuItemData item = MenuItemData::Action(
                        f.label,
                        [this, ext, label]() { OpenCompressDialog(ext, label); });
                item.enabled = canCompress;
                // What the entry packs with, as a command line - so the TAR
                // settings the host offers can be read off the menu itself.
                item.tooltip = DescribeCompressParameters(ext, tarSettings);
                compressItems.push_back(item);
            }
            MenuItemData compressSub = MenuItemData::Submenu(
                    Tr("Compress"), MenuIconPath("compress.svg"), compressItems);
            compressSub.enabled = canCompress;
            menu.AddItem(compressSub);
        }
        addAction(Tr("Extract"), "extract.svg", anyArchive, [this]() { OpenExtractDialog(); });
        menu.AddItem(MenuItemData::Separator());

        addAction(Tr("Print"), "print.svg", static_cast<bool>(onPrint), [this]() {
            if (onPrint) onPrint(SelectionOrAll());
        }, "Ctrl+P");
        menu.AddItem(MenuItemData::Separator());

        // Extras > - its entries carry icons too (MenuIconPath), as does the
        // host's tail, so the submenu lines up like the menu it opens from.
        {
            std::vector<MenuItemData> extraItems;
            MenuItemData share = MenuItemData::Action(Tr("Share"), MenuIconPath("share.svg"), [this]() {
                if (onShare) onShare(SelectionOrAll());
            });
            share.enabled = static_cast<bool>(onShare);
            extraItems.push_back(share);

            MenuItemData attrs = MenuItemData::Action(Tr("Attributes"), MenuIconPath("attributes.svg"), [this]() {
                if (onAttributes) onAttributes(SelectionOrAll());
            });
            attrs.enabled = static_cast<bool>(onAttributes);
            extraItems.push_back(attrs);

            extraItems.push_back(MenuItemData::Action(Tr("Copy path"), MenuIconPath("copy-path.svg"), [this]() {
                std::string text;
                std::vector<FilerEntry> sel = GetSelectedEntries();
                if (sel.empty()) text = currentPath;
                else for (const FilerEntry& e : sel) {
                    if (!text.empty()) text += '\n';
                    text += e.path;
                }
                SetClipboardText(text);
            }));

            MenuItemData access = MenuItemData::Action(Tr("Access"), MenuIconPath("access.svg"), [this]() {
                if (onAccess) onAccess(SelectionOrAll());
            });
            access.enabled = static_cast<bool>(onAccess);
            extraItems.push_back(access);

            // The host's tail (extrasMenuProvider) — asked on every open so
            // item flags can follow the host's state (e.g. pinned-or-not).
            if (extrasMenuProvider) {
                std::vector<MenuItemData> hostItems = extrasMenuProvider();
                if (!hostItems.empty()) {
                    extraItems.push_back(MenuItemData::Separator());
                    for (MenuItemData& item : hostItems)
                        extraItems.push_back(std::move(item));
                }
            }

            menu.AddItem(MenuItemData::Submenu(Tr("Extras"), MenuIconPath("extras.svg"),
                                               extraItems));
        }

        // Display > Sort / Type / Icon-Menu
        {
            std::vector<MenuItemData> sortItems;
            static const FilerSortField fields[] = {
                FilerSortField::Name, FilerSortField::Size, FilerSortField::Type,
                FilerSortField::ModifiedDate, FilerSortField::CreatedDate,
            };
            for (FilerSortField f : fields) {
                sortItems.push_back(MenuItemData::Radio(
                        SortFieldMenuText(f), 1, sortField == f,
                        [this, f]() { SetSortField(f); }));
            }
            sortItems.push_back(MenuItemData::Separator());
            sortItems.push_back(MenuItemData::Radio(
                    Tr("Ascending"), 2, sortAscending,
                    [this]() { SetSortAscending(true); }));
            sortItems.push_back(MenuItemData::Radio(
                    Tr("Descending"), 2, !sortAscending,
                    [this]() { SetSortAscending(false); }));

            std::vector<MenuItemData> typeItems;
            static const FilerViewType views[] = {
                FilerViewType::Details, FilerViewType::List,
                FilerViewType::ThumbnailsSmall, FilerViewType::ThumbnailsMedium,
                FilerViewType::ThumbnailsBig, FilerViewType::ThumbnailsMaximized,
                FilerViewType::BarSize, FilerViewType::TreeMap,
                FilerViewType::GourceTree, FilerViewType::View3D,
            };
            for (FilerViewType v : views) {
                MenuItemData typeItem = MenuItemData::Radio(
                        ViewTypeMenuText(v), 3, viewType == v,
                        [this, v]() { SetViewType(v); });
                typeItem.iconPath = ViewTypeIconPath(v);
                typeItems.push_back(std::move(typeItem));
            }

            // Dataset > extra per-file facts under thumbnail captions.
            std::vector<MenuItemData> datasetItems;
            struct DatasetOption { std::string label; FilerDatasetField field; };
            const DatasetOption datasetOptions[] = {
                {Tr("Size"),                 FilerDatasetField::Size},
                {Tr("Edit date"),            FilerDatasetField::ModifiedDate},
                {Tr("Creation date"),        FilerDatasetField::CreatedDate},
                {Tr("Attributes"),           FilerDatasetField::Attributes},
                {Tr("Length (audio/video)"), FilerDatasetField::Length},
                {Tr("Dimensions (bitmaps)"), FilerDatasetField::Dimensions},
            };
            for (const DatasetOption& o : datasetOptions) {
                FilerDatasetField f = o.field;
                datasetItems.push_back(MenuItemData::Checkbox(
                        o.label, IsDatasetFieldEnabled(f),
                        [this, f](bool on) { SetDatasetField(f, on); }));
            }

            // Thumbnails > which file kinds show their content instead of
            // the plain type glyph, and Detail view > which kinds the host
            // may open its detail pane for. The same nine kinds in both, all
            // on by default; the per-format lists behind them are the
            // application's (UltraFiler: Settings > Display > Thumbnails /
            // Detail view), because a hundred formats do not belong in a menu.
            std::vector<MenuItemData> thumbnailItems;
            std::vector<MenuItemData> detailViewItems;
            for (FilerPreviewType t : AllPreviewTypes()) {
                thumbnailItems.push_back(MenuItemData::Checkbox(
                        PreviewTypeText(t), IsThumbnailKindEnabled(t),
                        [this, t](bool on) { SetThumbnailKind(t, on); }));
                detailViewItems.push_back(MenuItemData::Checkbox(
                        PreviewTypeText(t), IsDetailViewKindEnabled(t),
                        [this, t](bool on) { SetDetailViewKind(t, on); }));
            }
            // The host's own entry point into the per-format lists, appended
            // to both submenus when it installed one (UltraFiler opens the
            // matching settings page).
            if (formatListMenuProvider) {
                std::vector<MenuItemData> extra =
                        formatListMenuProvider(FilerPreviewTarget::Thumbnails);
                if (!extra.empty()) {
                    thumbnailItems.push_back(MenuItemData::Separator());
                    for (MenuItemData& item : extra)
                        thumbnailItems.push_back(std::move(item));
                }
                extra = formatListMenuProvider(FilerPreviewTarget::DetailView);
                if (!extra.empty()) {
                    detailViewItems.push_back(MenuItemData::Separator());
                    for (MenuItemData& item : extra)
                        detailViewItems.push_back(std::move(item));
                }
            }

            // File extensions > whether the drawn names carry them, and the
            // tag the thumbnail tiles show instead of / beside them.
            std::vector<MenuItemData> extensionItems;
            extensionItems.push_back(MenuItemData::Checkbox(
                    Tr("Show in names"), fileExtensionsInNames,
                    [this](bool on) { SetFileExtensionsInNames(on); }));
            extensionItems.push_back(MenuItemData::Separator());
            for (FilerExtensionBadge b : AllExtensionBadges()) {
                extensionItems.push_back(MenuItemData::Radio(
                        ExtensionBadgeMenuText(b), 4, extensionBadge == b,
                        [this, b]() { SetExtensionBadge(b); }));
            }

            // File icons > the widget's own drawn icons, or the ones this
            // desktop uses for the type. Only offered where there is a
            // desktop to take them from: on a platform without one the second
            // choice would draw exactly what the first does.
            std::vector<MenuItemData> fileIconItems;
            if (AreHostFileIconsAvailable()) {
                for (FilerFileIconStyle s : AllFileIconStyles()) {
                    fileIconItems.push_back(MenuItemData::Radio(
                            FileIconStyleMenuText(s), 5, fileIconStyle == s,
                            [this, s]() { SetFileIconStyle(s); }));
                }
            }

            std::vector<MenuItemData> displayItems;
            // A list shown in the order it was handed over (a history, a
            // pin order - SetFileListOrderPreserved) cannot be sorted, so
            // the choice is greyed out rather than offered and ignored.
            // The switches carry an icon as well as their tick, so every label
            // of this submenu starts behind the same two columns.
            auto addSwitch = [&displayItems](const std::string& label, const char* icon,
                                             bool on, std::function<void(bool)> cb) {
                MenuItemData item = MenuItemData::Checkbox(label, on, std::move(cb));
                item.iconPath = MenuIconPath(icon);
                displayItems.push_back(std::move(item));
            };
            MenuItemData sortSub = MenuItemData::Submenu(
                    Tr("Sort"), MenuIconPath("sort.svg"), sortItems);
            sortSub.enabled = !(fileListMode && preserveFileListOrder);
            displayItems.push_back(std::move(sortSub));
            displayItems.push_back(MenuItemData::Submenu(
                    Tr("Type"), MenuIconPath("view-type.svg"), typeItems));
            displayItems.push_back(MenuItemData::Submenu(
                    Tr("File extensions"), MenuIconPath("file-extensions.svg"),
                    extensionItems));
            if (!fileIconItems.empty()) {
                displayItems.push_back(MenuItemData::Submenu(
                        Tr("File icons"), MenuIconPath("file-icons.svg"), fileIconItems));
            }
            displayItems.push_back(MenuItemData::Submenu(
                    Tr("Thumbnails"), MenuIconPath("thumbnails.svg"), thumbnailItems));
            displayItems.push_back(MenuItemData::Submenu(
                    Tr("Detail view"), MenuIconPath("detail-view.svg"), detailViewItems));
            displayItems.push_back(MenuItemData::Submenu(
                    Tr("Dataset"), MenuIconPath("dataset.svg"), datasetItems));
            addSwitch(Tr("Icon-Menu"), "icon-menu.svg", hoverIconMenu,
                      [this](bool on) { SetHoverIconMenuEnabled(on); });
            // The first pictures inside a folder peeking out of its icon.
            addSwitch(Tr("Folder previews"), "folder-previews.svg", folderPreviews,
                      [this](bool on) { SetFolderPreviewsEnabled(on); });
            // Left out where the host shows the same line in its own status
            // bar (SetInfoBarMenuItemVisible) - switching the bar back on
            // there would only say it twice.
            if (showInfoBarMenuItem)
                addSwitch(Tr("Info-Bar"), "info-bar.svg", showSelectionInfo,
                          [this](bool on) { SetSelectionInfoVisible(on); });
            // "Show me everything": hidden entries, and the full physical
            // listing of a curated home folder (SetCuratedHomeFolder).
            addSwitch(Tr("Hidden files"), "hidden-files.svg", showHiddenFiles,
                      [this](bool on) { SetShowHiddenFiles(on); });
            menu.AddItem(MenuItemData::Submenu(Tr("Display"), MenuIconPath("display.svg"),
                                               displayItems));
        }

        addAction(Tr("Settings"), "settings.svg", static_cast<bool>(onSettings), [this]() {
            if (onSettings) onSettings();
        });

        Point2Di winPos(static_cast<int>(GetXInWindow()) + localPoint.x,
                        static_cast<int>(GetYInWindow()) + localPoint.y);
        PopupElementSettings settings;
        // Deliberately leave popupOwner unset. The owner would be this whole
        // widget, and the window's dismissal logic treats a click on the owner as
        // "inside" the popup — so a left click anywhere in the file view would
        // fail to close the context menu. With no owner, any click outside the
        // menu bounds (including on the file view itself) dismisses it.
        settings.closeByClickOutside = true;
        activePopupMenu->OpenMenu(winPos, *win, settings);
    }

    // ===== RUBBER-BAND SELECTION =====
    Rect2Di UltraCanvasFilerWidget::MarqueeRect() const {
        int x0 = std::min(marqueeAnchor.x, marqueeCurrent.x);
        int y0 = std::min(marqueeAnchor.y, marqueeCurrent.y);
        int x1 = std::max(marqueeAnchor.x, marqueeCurrent.x);
        int y1 = std::max(marqueeAnchor.y, marqueeCurrent.y);
        return Rect2Di(x0, y0, x1 - x0, y1 - y0);
    }

    void UltraCanvasFilerWidget::UpdateMarquee(const Point2Di& localPoint) {
        // Auto-scroll at the viewport edge so the rectangle can grow past it.
        // It steps per mouse move and is already continuous, so it positions
        // the view directly — a glide would trail the rubber band's edge.
        CancelScrollAnimations();
        Rect2Di area = ContentBounds();
        if (IsHorizontal()) {
            if (localPoint.x > area.x + area.width)
                scrollOffsetX += std::min(localPoint.x - (area.x + area.width),
                                          kWheelStep);
            else if (localPoint.x < area.x)
                scrollOffsetX -= std::min(area.x - localPoint.x, kWheelStep);
        } else {
            if (localPoint.y > area.y + area.height)
                scrollOffsetY += std::min(localPoint.y - (area.y + area.height),
                                          kWheelStep);
            else if (localPoint.y < area.y)
                scrollOffsetY -= std::min(area.y - localPoint.y, kWheelStep);
        }
        ClampScroll();
        marqueeCurrent = ToContentPoint(localPoint);

        // Reselect from scratch every move: the rectangle's touch set plus —
        // with Ctrl — whatever was selected when the band started. Membership
        // is tracked in a flat flag array; deduplicating with std::find made
        // every move of a band over thousands of items quadratic.
        Rect2Di r = MarqueeRect();
        std::vector<size_t> newSel = marqueeAdditive ? marqueeBaseSelection
                                                     : std::vector<size_t>();
        std::vector<uint8_t> inSel(entries.size(), 0);
        for (size_t idx : newSel)
            if (idx < inSel.size()) inSel[idx] = 1;
        for (const ItemLayout& it : items) {
            if (!it.rect.Intersects(r)) continue;
            if (it.entryIndex < inSel.size() && !inSel[it.entryIndex]) {
                inSel[it.entryIndex] = 1;
                newSel.push_back(it.entryIndex);
            }
        }
        if (newSel != selection) {
            selection = std::move(newSel);
            FireSelectionChanged();
        }
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::FinishMarquee() {
        bool wasActive = marqueeActive;
        marqueeArmed = false;
        marqueeActive = false;
        if (dragMouseCaptured) {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
            dragMouseCaptured = false;
        }
        if (!wasActive) {
            // The press never moved: it was a plain click on empty space,
            // which keeps its old meaning — clear the selection (a Ctrl
            // click on empty space leaves it alone).
            if (!marqueeAdditive) HandleItemClick(-1, false, false);
        } else {
            // The rectangle is let go: the selection it leaves, once more,
            // now that IsDragInProgress() is false - a host that waited for
            // the drag to end (a preview pane) follows it from here.
            FireSelectionChanged();
        }
        marqueeBaseSelection.clear();
        RequestRedraw();
    }

    void UltraCanvasFilerWidget::CancelMarquee() {
        if (!marqueeArmed && !marqueeActive) return;
        bool wasActive = marqueeActive;
        marqueeArmed = false;
        marqueeActive = false;
        if (dragMouseCaptured) {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
            dragMouseCaptured = false;
        }
        if (wasActive && selection != marqueeBaseSelection) {
            selection = marqueeBaseSelection;   // back to the pre-band state
            FireSelectionChanged();
        }
        marqueeBaseSelection.clear();
        RequestRedraw();
    }

    // ===== EVENTS =====
    // ===== TYPE-AHEAD (single-letter keyboard navigation) =====
    bool UltraCanvasFilerWidget::SelectNextEntryStartingWith(char ch) {
        if (entries.empty()) return false;
        const unsigned char wanted =
                static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(ch)));
        auto startsWith = [&](const FilerEntry& e) {
            return !e.name.empty() &&
                   std::tolower(static_cast<unsigned char>(e.name[0])) == wanted;
        };
        const size_t n = entries.size();
        // Explorer semantics: while the selection already starts with the
        // character, the same key again moves on to the next such entry
        // (wrapping); otherwise the hunt starts at the top, so the first
        // matching entry is selected.
        size_t begin = 0;
        if (!selection.empty() && selection.front() < n &&
            startsWith(entries[selection.front()])) {
            begin = (selection.front() + 1) % n;
        }
        for (size_t off = 0; off < n; ++off) {
            const size_t i = (begin + off) % n;
            if (!startsWith(entries[i])) continue;
            if (selection.size() == 1 && selection.front() == i) {
                EnsureVisible(i);   // the only match — already selected
                return true;
            }
            selection.clear();
            selection.push_back(i);
            lastClickedIndex = static_cast<int>(i);
            EnsureVisible(i);
            FireSelectionChanged();
            RequestRedraw();
            return true;
        }
        return false;
    }

    // Whether a press landed on one of the widget's own child elements - the
    // element the window hands a press to before the widget. Hit-tested as the
    // window does it (visible, interactive, scrolling, clipping), from the
    // parent's frame, where FindElementAtPoint starts.
    static bool PressOnChildElement(UltraCanvasContainer& widget, const UCEvent& event) {
        const Rect2Df bounds = widget.GetBounds();
        UltraCanvasUIElement* hit = widget.FindElementAtPoint(
                Point2Df(bounds.x + event.pointer.x, bounds.y + event.pointer.y), true);
        return hit && hit != &widget;
    }

    bool UltraCanvasFilerWidget::OnEvent(const UCEvent& event) {
        if (IsDisabled() || !IsVisible()) return false;

        // The compress dialog is a modal in-widget overlay: while it is up it
        // consumes every event and nothing behind it reacts.
        if (compressDlg.active) return HandleCompressDialogEvent(event);

        // A press one of the widget's own elements (the filter's "clear"
        // button, the hidden-files notice, the rename field) did not take
        // climbs here, but it is not a press on the files painted under that
        // element: a right-click on "clear" took the keyboard from the search
        // field, committed an open rename and opened the folder's menu. A
        // release is not filtered - a drag the widget captured ends on it,
        // over a button or not.
        if ((event.type == UCEventType::MouseDown || event.type == UCEventType::MouseDoubleClick) &&
            PressOnChildElement(*this, event)) {
            return false;
        }

        switch (event.type) {
            case UCEventType::MouseLeave: {
                pointerInside = false;   // nothing to re-derive a hover at
                // The pointer is the mouse's again: a drag from another
                // program whose DragLeave went to another element is over.
                ClearIncomingDrop();
                if (hoveredIndex != -1) { hoveredIndex = -1; RequestRedraw(); }
                if (hoveredSplitter != -1 && draggingSplitter < 0) {
                    hoveredSplitter = -1;
                    RequestRedraw();
                }
                HideHoverTooltip();
                // Do not cancel an active drag here: the pointer is captured
                // for the whole gesture and it ends on the button release, so
                // a leave (the pointer crossing an edge — which is exactly how
                // a drag reaches another window) must not interrupt it.
                return true;
            }
            case UCEventType::MouseWheel:
            case UCEventType::MouseWheelHorizontal: {
                RememberPointer(event);
                // Glide to the new position instead of jumping (see
                // UltraCanvasSmoothScroll.h); each eased step repaints, and the
                // files sliding under a cursor that never moved re-derive the
                // hover, its icon menu and its tooltip on every one of those
                // paints (RefreshHoverState) rather than staying on the old
                // file.
                // A sideways wheel - or Shift with the normal one - scrolls a
                // Details table that is wider than the view; the List view
                // scrolls sideways with the normal wheel.
                const bool tilt = event.type == UCEventType::MouseWheelHorizontal;
                if (tilt && !ScrollsHorizontally()) return false;
                if (tilt || IsHorizontal() || (event.shift && ScrollsHorizontally())) {
                    if (MaxScrollX() <= 0) return false;
                    // A tilt to the right reports +1 (see the platform layers),
                    // a notch away from the user on the normal wheel +1 too.
                    const int step = tilt ? event.wheelDelta : -event.wheelDelta;
                    scrollAnimX.AnimateBy(step * kWheelStep, 0, MaxScrollX());
                } else {
                    if (MaxScrollY() <= 0) return false;
                    scrollAnimY.AnimateBy(-event.wheelDelta * kWheelStep,
                                          0, MaxScrollY());
                }
                return true;
            }
            case UCEventType::MouseMove: {
                Point2Di local(event.pointer.x, event.pointer.y);
                ClearIncomingDrop();   // as on MouseLeave
                // Remembered for RefreshHoverState(): scrolling and relayouts
                // move files under the pointer with no move event to read.
                RememberPointer(event);
                // A column splitter drag owns the pointer until it is released.
                if (draggingSplitter >= 0) {
                    UpdateColumnSplitterDrag(local);
                    return true;
                }
                // A running item drag owns the pointer too.
                if (draggingItems) {
                    UpdateItemDrag(local);
                    return true;
                }
                // Armed gesture: once the press moves past the slop the
                // pressed item (or the selection it belongs to) is picked up.
                if (dragOutArmed) {
                    int dx = local.x - dragOutPressPoint.x;
                    int dy = local.y - dragOutPressPoint.y;
                    if (dx * dx + dy * dy >= kDragStartSlop * kDragStartSlop) {
                        BeginItemDrag(local);
                        if (draggingItems) {
                            // The press may already be outside the widget when
                            // the first move arrives (a fast flick out): hand
                            // the drag straight over to the OS.
                            UpdateItemDrag(local);
                            return true;
                        }
                    }
                }
                // A running rubber-band selection owns the pointer as well.
                if (marqueeActive) {
                    UpdateMarquee(local);
                    return true;
                }
                // Armed on empty space: past the slop the press becomes the
                // rubber band instead of a click.
                if (marqueeArmed) {
                    int dx = local.x - marqueePressLocal.x;
                    int dy = local.y - marqueePressLocal.y;
                    if (dx * dx + dy * dy >= kDragStartSlop * kDragStartSlop) {
                        marqueeActive = true;
                        UpdateMarquee(local);
                        return true;
                    }
                }
                if (draggingScrollbar) {
                    ScrollThumbTo((draggingScrollbarHorizontal ? local.x : local.y)
                                  - scrollbarGrabOffset, draggingScrollbarHorizontal);
                    RequestRedraw();
                    return true;
                }
                // Column splitters: highlight the one under the cursor and
                // show the resize cursor, so they are discoverable the same
                // way a split-pane divider is.
                {
                    int splitter = ColumnSplitterAt(local);
                    if (splitter != hoveredSplitter) {
                        hoveredSplitter = splitter;
                        RequestRedraw();
                    }
                    SetMouseCursor(splitter >= 0 ? UCMouseCursor::SizeWE
                                                 : UCMouseCursor::Default);
                }

                int newHover = IsInInfoBar(local) ? -1 : ItemAt(ToContentPoint(local));
                // Keep the item hovered while the pointer is over one of its
                // hover icon-menu buttons. On narrow tiles the button strip can
                // extend past the item's own rect, so a plain ItemAt() test
                // would drop the hover the moment the cursor reaches a button
                // and the menu would flicker away.
                if (hoverIconMenu) {
                    size_t iconEntry = 0;
                    if (IconMenuActionAt(local, iconEntry) >= 0)
                        newHover = static_cast<int>(iconEntry);
                }
                if (newHover != hoveredIndex) {
                    hoveredIndex = newHover;
                    RequestRedraw();
                }
                // This hover is current for the scroll position and layout it
                // was read from; RefreshHoverState() only redoes it once one
                // of those moves.
                hoverScrollX = scrollOffsetX;
                hoverScrollY = scrollOffsetY;
                hoverLayoutGeneration = layoutGeneration;
                hoverDirty = false;

                UpdateHoverTooltip(local, lastPointerWindow);
                // While the gesture holds the pointer capture this move is
                // ours: consuming it keeps the dispatcher from handing the
                // same move to whatever else is under the cursor.
                return dragMouseCaptured;
            }
            case UCEventType::MouseDown: {
                RememberPointer(event);
                // A running drag owns the pointer until it is released.
                if (draggingItems) return true;
                Point2Di local(event.pointer.x, event.pointer.y);
                // Read before SetFocus: taking the focus away from the rename
                // editor commits it (its onFocusLost), which already clears
                // renamingIndex by the time SetFocus returns.
                bool wasRenaming = renamingIndex >= 0;
                SetFocus(true);

                // Any new press supersedes a not-yet-fired rename click and
                // whatever an earlier press left deferred (its release may
                // have gone elsewhere).
                CancelPendingRename();
                pendingSelectIndex = -1;
                dragCollapseIndex = -1;

                // The info bar covers items scrolled behind it.
                if (IsInInfoBar(local)) return true;

                if (event.button == UCMouseButton::Right) {
                    if (renamingIndex >= 0) CommitRename();
                    int index = ItemAt(ToContentPoint(local));
                    // Right-click keeps an existing multi-selection when it hits
                    // one of its items; otherwise it selects what's under it.
                    if (index >= 0 &&
                        std::find(selection.begin(), selection.end(),
                                  static_cast<size_t>(index)) == selection.end()) {
                        HandleItemClick(index, false, false);
                    } else if (index < 0) {
                        ClearSelection();
                    }
                    OpenContextMenu(local);
                    return true;
                }
                if (event.button != UCMouseButton::Left) return false;

                if (renamingIndex >= 0) CommitRename();

                // Scrollbars first: they sit above the content (Details can
                // have one along each axis).
                for (bool horizontal : {false, true}) {
                    ScrollbarGeom g = ScrollbarGeometry(horizontal);
                    if (g.active) {
                        Rect2Di hit = g.track;
                        if (g.horizontal) { hit.y -= 6; hit.height += 8; }
                        else              { hit.x -= 6; hit.width  += 8; }
                        if (hit.Contains(local)) {
                            if (g.thumb.Contains(local)) {
                                scrollbarGrabOffset = g.horizontal
                                        ? (local.x - g.thumb.x) : (local.y - g.thumb.y);
                            } else {
                                scrollbarGrabOffset =
                                        (g.horizontal ? g.thumb.width : g.thumb.height) / 2;
                                ScrollThumbTo((g.horizontal ? local.x : local.y)
                                              - scrollbarGrabOffset, g.horizontal);
                            }
                            draggingScrollbar = true;
                            draggingScrollbarHorizontal = g.horizontal;
                            // The pointer is parked on the bar for the whole
                            // drag, not on a file: drop the hover so its icon
                            // menu does not sit under the thumb the user is
                            // dragging (the bar hugs the item edge).
                            if (hoveredIndex != -1) hoveredIndex = -1;
                            HideHoverTooltip();
                            // Capture the mouse so the drag keeps tracking even
                            // when the pointer leaves the widget (the vertical
                            // scrollbar hugs the right edge, so dragging right
                            // would otherwise trigger a MouseLeave that killed
                            // the drag). Captured MouseMove/MouseUp route here
                            // directly and the spurious leave is never sent.
                            if (auto* app = UltraCanvasApplication::GetInstance())
                                app->CaptureMouse(this);
                            RequestRedraw();
                            return true;
                        }
                    }
                }

                // Hover icon-menu buttons take precedence over the item.
                {
                    size_t entryIdx = 0;
                    int action = IconMenuActionAt(local, entryIdx);
                    if (action >= 0) {
                        // A greyed button (Cut on a drive) swallows the press
                        // and does nothing, like a greyed menu item.
                        if (!IconMenuActionEnabled(static_cast<IconMenuAction>(action)))
                            return true;
                        // The buttons act on the hovered entry — or on the
                        // whole selection when that entry is part of it — and
                        // never change the selection themselves: pressing one
                        // is "do this to that file", not "show me that file",
                        // so it must not fire onSelectionChanged and re-target
                        // (or open) a preview pane fed by it.
                        std::vector<FilerEntry> targets = SelectionOrEntry(entryIdx);
                        switch (static_cast<IconMenuAction>(action)) {
                            case IconMenuAction::Copy:
                            case IconMenuAction::Cut: {
                                const auto a = static_cast<IconMenuAction>(action);
                                EntriesToClipboard(targets, a == IconMenuAction::Cut);
                                for (const IconMenuHit& h : iconMenuHits) {
                                    if (h.entryIndex == entryIdx && h.action == a) {
                                        StartIconMenuFeedback(a, entryIdx, h.rect);
                                        break;
                                    }
                                }
                                break;
                            }
                            case IconMenuAction::Rename:
                                StartRename(entryIdx); break;
                            case IconMenuAction::Delete:
                                DeleteEntries(targets); break;
                        }
                        return true;
                    }
                }

                // A column splitter grabs the press before the header sort
                // click and before the entries underneath it.
                {
                    int splitter = ColumnSplitterAt(local);
                    if (splitter >= 0) {
                        HideHoverTooltip();
                        BeginColumnSplitterDrag(splitter, local);
                        return true;
                    }
                }

                // Details header: click toggles / switches the sort column.
                {
                    int col = DetailsHeaderColumnAt(local);
                    if (col >= 0) {
                        FilerSortField f = detailsColumns[col].field;
                        if (sortField == f) SetSortAscending(!sortAscending);
                        else SetSort(f, true);
                        return true;
                    }
                }

                {
                    Point2Di content = ToContentPoint(local);
                    int index = ItemAt(content);
                    bool alreadySelected = index >= 0 &&
                            std::find(selection.begin(), selection.end(),
                                      static_cast<size_t>(index)) != selection.end();
                    if (index >= 0 && !alreadySelected && !event.ctrl && !event.shift
                        && dragEnabled) {
                        // A plain press on an unselected item may still turn
                        // into a drag, and a drag must not change the selection
                        // (an attached preview would load the file that is only
                        // being carried). Selecting it waits for the release.
                        pendingSelectIndex = index;
                    } else if (alreadySelected && !event.ctrl && !event.shift) {
                        // Keep the (multi-)selection so it can be dragged as a
                        // whole; collapsing to just this item happens on
                        // release when no drag started.
                        dragCollapseIndex = index;
                        // Windows-style rename: pressing the name of the entry
                        // that is already the sole selection is a rename click
                        // — unless it turns into a drag or a double-click. The
                        // delay timer is armed on release. The press that
                        // commits an active rename doesn't count.
                        if (!wasRenaming && selection.size() == 1) {
                            const ItemLayout* layout = nullptr;
                            for (const ItemLayout& it : items) {
                                if (static_cast<int>(it.entryIndex) == index) {
                                    layout = &it;
                                    break;
                                }
                            }
                            if (layout && IsOnItemName(*layout, content))
                                pendingRenameIndex = index;
                        }
                    } else if (index >= 0) {
                        HandleItemClick(index, event.ctrl, event.shift);
                        dragCollapseIndex = -1;
                    } else {
                        // Empty space: arm the rubber band. What a plain
                        // click means (clear the selection) waits for the
                        // release, so a drag selects instead of clearing.
                        marqueeArmed = true;
                        marqueeAdditive = event.ctrl;
                        marqueePressLocal = local;
                        marqueeAnchor = content;
                        marqueeCurrent = content;
                        marqueeBaseSelection = selection;
                        if (auto* app = UltraCanvasApplication::GetInstance()) {
                            app->CaptureMouse(this);
                            dragMouseCaptured = true;
                        }
                    }
                    // Pressing on an item arms the drag gesture; the drag starts
                    // once the pointer moves past the slop threshold. The mouse
                    // is captured for the gesture so a fast flick out of the
                    // widget still delivers the move that starts it (without
                    // the capture that move goes to whatever is under the
                    // cursor and the drag is simply lost).
                    if (index >= 0 && dragEnabled) {
                        dragOutArmed = true;
                        dragOutPressPoint = local;
                        dragPressIndex = index;
                        if (auto* app = UltraCanvasApplication::GetInstance()) {
                            app->CaptureMouse(this);
                            dragMouseCaptured = true;
                        }
                    }
                }
                return true;
            }
            case UCEventType::MouseUp: {
                if (draggingSplitter >= 0) {
                    EndColumnSplitterDrag();
                    return true;
                }
                if (marqueeArmed || marqueeActive) {
                    FinishMarquee();
                    return true;
                }
                if (draggingItems) {
                    // Drop: the configured default (move, unless the host set
                    // "copy files"), with Ctrl forcing a copy and Shift a move.
                    bool copy = dropOnFolderCopies;
                    if (event.ctrl)       copy = true;
                    else if (event.shift) copy = false;
                    FinishItemDrag(Point2Di(event.pointer.x, event.pointer.y),
                                   copy);
                    pendingRenameIndex = -1;
                    return true;
                }
                if (dragOutArmed && dragCollapseIndex >= 0) {
                    // The press on a selected item turned out to be a plain
                    // click: apply the deferred "select only this item".
                    HandleItemClick(dragCollapseIndex, false, false);
                } else if (dragOutArmed && pendingSelectIndex >= 0) {
                    // Same for the press on an unselected item: no drag
                    // started, so it was a plain click after all.
                    HandleItemClick(pendingSelectIndex, false, false);
                }
                if (dragOutArmed && pendingRenameIndex >= 0) {
                    // Plain click on the sole selection's name: rename after
                    // the delay unless a double-click cancels it first.
                    ArmPendingRenameTimer();
                } else {
                    pendingRenameIndex = -1;
                }
                pendingSelectIndex = -1;
                dragCollapseIndex = -1;
                // Consume the release when the gesture held the pointer
                // capture: the dispatcher offers a captured release to the
                // capturing element first and then, if it was not handled,
                // again to whatever sits under the cursor — a second pass
                // through here would undo what this one just armed.
                bool ownedRelease = dragMouseCaptured;
                EndDragGesture();
                if (draggingScrollbar) {
                    draggingScrollbar = false;
                    if (auto* app = UltraCanvasApplication::GetInstance())
                        app->ReleaseMouse();
                    RequestRedraw();
                    return true;
                }
                return ownedRelease;
            }
            case UCEventType::MouseDoubleClick: {
                // Only the left button opens an entry. Windows reports a
                // double-click for the right and middle buttons too, and a
                // second right-click on a file is aiming at the context menu,
                // not at opening it.
                if (event.button != UCMouseButton::Left) return false;
                // While the rename editor is open a double-click can only be
                // inside it (a click anywhere else commits on its MouseDown):
                // it belongs to the editor, never opens the entry behind it.
                if (renamingIndex >= 0) return true;
                // The first click of this double-click may have armed the
                // deferred rename — opening the entry supersedes it.
                CancelPendingRename();
                Point2Di local(event.pointer.x, event.pointer.y);
                if (IsInInfoBar(local)) return true;
                // A double-click on a divider must not open the entry behind it.
                if (ColumnSplitterAt(local) >= 0) return true;
                int index = ItemAt(ToContentPoint(local));
                if (index >= 0) {
                    ActivateEntry(static_cast<size_t>(index));
                    return true;
                }
                return false;
            }
            case UCEventType::KeyDown: {
                // Escape abandons a running drag (nothing is moved).
                if (draggingItems && event.virtualKey == UCKeys::Escape) {
                    CancelItemDrag();
                    return true;
                }
                // Escape abandons a running rubber band (selection restored).
                if (marqueeActive && event.virtualKey == UCKeys::Escape) {
                    CancelMarquee();
                    return true;
                }
                CancelPendingRename();   // keyboard action outruns the click
                // While the rename editor (a focused child) is open, the only
                // keys that reach the widget are ones the editor did not
                // consume — swallow them so shortcuts / navigation stay off.
                if (renamingIndex >= 0) return true;

                if (event.ctrl) {
                    // Letter keys arrive as UCKeys::A..Z on every backend
                    // (the Linux one upper-cases the keysym); a lowercase
                    // 'a' is not a key code and could never match.
                    switch (event.virtualKey) {
                        case UCKeys::A: SelectAll(); return true;
                        case UCKeys::C: CopySelection(); return true;
                        case UCKeys::X: CutSelection(); return true;
                        case UCKeys::V: Paste(); return true;
                        case UCKeys::D: DuplicateSelection(); return true;
                        case UCKeys::F: CreateNewFolder(); return true;
                        case UCKeys::P:
                            if (onPrint) onPrint(SelectionOrAll());
                            return true;
                        default: break;
                    }
                    return false;
                }
                switch (event.virtualKey) {
                    // Both Enters open the selected entry: the numeric
                    // keypad's Return arrives as its own key code.
                    case UCKeys::NumPadEnter:
                    case UCKeys::Return:
                        if (!selection.empty()) ActivateEntry(selection.front());
                        return true;
                    // Del asks with "Move to the Trash" chosen, Shift+Del
                    // with "Delete permanently" - Explorer's two keys.
                    case UCKeys::Delete:
                        DeleteSelection(event.shift ? FilerDeleteMode::Permanently
                                                    : FilerDeleteMode::MoveToTrash);
                        return true;
                    case UCKeys::F2:
                        if (selection.size() == 1) StartRename(selection.front());
                        return true;
                    case UCKeys::Up:
                    case UCKeys::Down:
                    case UCKeys::Left:
                    case UCKeys::Right: {
                        if (entries.empty()) return true;
                        // Per-view arrow steps: rows step by 1; grids by column
                        // count; the list flows down first, so left/right jump
                        // a whole column.
                        int step = 1;
                        bool vertical = (event.virtualKey == UCKeys::Up ||
                                         event.virtualKey == UCKeys::Down);
                        bool negative = (event.virtualKey == UCKeys::Up ||
                                         event.virtualKey == UCKeys::Left);
                        Rect2Di area = ContentBounds();
                        if (viewType == FilerViewType::List) {
                            int rowsPerColumn =
                                    std::max(1, area.height / style.listRowHeight);
                            step = vertical ? 1 : rowsPerColumn;
                        } else if (viewType == FilerViewType::Details ||
                                   viewType == FilerViewType::BarSize) {
                            if (!vertical) return true;
                            step = 1;
                        } else {
                            int edge = ThumbnailEdge();
                            int cols = std::max(1, (area.width - 10 + style.tileGap)
                                                   / (edge + style.tileGap));
                            step = vertical ? cols : 1;
                        }
                        int current = selection.empty()
                                ? (negative ? (int)entries.size() : -1)
                                : (int)selection.front();
                        int next = clampi(current + (negative ? -step : step),
                                          0, (int)entries.size() - 1);
                        selection.clear();
                        selection.push_back(static_cast<size_t>(next));
                        lastClickedIndex = next;
                        EnsureVisible(static_cast<size_t>(next));
                        FireSelectionChanged();
                        RequestRedraw();
                        return true;
                    }
                    default:
                        break;
                }
                // Type-ahead: a printable character selects the first entry
                // whose name starts with it; the same key again walks on to
                // the next one (see SelectNextEntryStartingWith).
                if (!event.alt && !event.meta &&
                    event.character > 32 &&
                    static_cast<unsigned char>(event.character) < 127) {
                    if (SelectNextEntryStartingWith(event.character)) return true;
                }
                return false;
            }
            case UCEventType::DragEnter:
            case UCEventType::DragOver: {
                // A drag from elsewhere - another program, or another element
                // of this window - is over the display: frame the folder under
                // the pointer that a drop would land in, or, over empty space,
                // the display itself, whose folder it would land in then.
                UpdateIncomingDrop(Point2Di(event.pointer.x, event.pointer.y),
                                   event.droppedFiles);
                return true;
            }
            case UCEventType::DragLeave:
                ClearIncomingDrop();
                return true;
            case UCEventType::Drop: {
                // Files dragged in from other applications / windows are
                // copied into the folder under the pointer, or the shown
                // folder. (Another file display of this window hands its
                // files over directly instead - DropOnOtherDisplay - so that
                // they are moved when that is what the gesture means.)
                const Point2Di local(event.pointer.x, event.pointer.y);
                const std::string dest = IncomingDropFolderAt(local, event.droppedFiles);
                ClearIncomingDrop();
                // A Save dialog's file icon from another window or program
                // brings no file: it asks which folder it landed on, and is
                // saved there. A drive's folder is no place to save to.
                if (event.dropFolderReply) {
                    if (compressDlg.active || dest.empty() ||
                        (isRemotePath && isRemotePath(dest)))
                        return false;
                    event.dropFolderReply(dest);
                    return true;
                }
                if (event.droppedFiles.empty()) return false;
                AcceptDroppedFiles(event.droppedFiles, dest, /*copy=*/true);
                return true;
            }
            default:
                break;
        }
        return UltraCanvasContainer::OnEvent(event);
    }


// ===== THE THEME =====
    FilerStyle FilerStyle::FromTheme(const UltraCanvasTheme& theme, const FilerStyle& base) {
        FilerStyle s = base;
        const ThemeRoles& r = theme.roles;
        s.fontFamily = theme.fonts.ui.fontFamily;
        s.fontSize = static_cast<float>(theme.FontSize(ThemeTextRole::Body));
        s.smallFontSize = static_cast<float>(theme.FontSize(ThemeTextRole::Caption));
        s.backgroundColor = r.well;
        s.textColor = r.ink;
        s.secondaryTextColor = r.inkMuted;
        s.headerBackground = r.panel;
        s.headerTextColor = r.inkMuted;
        s.gridLineColor = r.line;
        s.hoverColor = r.hover;
        s.selectionColor = r.accentSoft;
        s.selectionBorderColor = r.accent;
        s.barColor = r.accent;
        s.barBackground = r.panel;
        s.loadingBarColor = r.accent;
        // the element's own roles: the overlays keep their dark look unless a theme names another
        s.iconMenuBackground = theme.Role("filer.icon-menu", base.iconMenuBackground);
        s.iconMenuGlyphColor = theme.Role("filer.on-icon-menu", base.iconMenuGlyphColor);
        s.iconMenuDoneColor = theme.Role("filer.icon-menu-done", base.iconMenuDoneColor);
        s.renameFieldColor = r.well;
        s.renameBorderColor = r.accent;
        s.renameTextColor = r.ink;
        s.infoBarBackground = r.panel;
        s.infoBarTextColor = r.ink;
        s.extensionBarBackground = theme.Role("filer.extension-bar", base.extensionBarBackground);
        s.extensionTagBackground = theme.Role("filer.extension-tag", base.extensionTagBackground);
        s.extensionTagTextColor = theme.Role("filer.on-extension-tag", base.extensionTagTextColor);
        s.toolGlyphColor = r.inkMuted;
        s.toolHoverColor = r.hover;
        s.toolPressedColor = r.pressed;
        s.scrollbarTrackColor = theme.dark ? Color(255, 255, 255, 30) : Color(0, 0, 0, 30);
        s.scrollbarThumbColor = Color(r.inkMuted.r, r.inkMuted.g, r.inkMuted.b, 180);
        s.scrollbarThumbHeldColor = Color(r.ink.r, r.ink.g, r.ink.b, 200);
        return s;
    }
} // namespace UltraCanvas

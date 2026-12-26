// Apps/UltraClipboard/ui/UltraClipboardWindow.h
// UltraClipboard's main window: the whole clipboard history as a list
// (Docs/Research/UltraClipboard/UltraClipboard-Overview.svg). A search field,
// a filter by kind, the recording switch, settings; pinned entries first,
// then by day; a thumbnail and Copy / Edit / Save as / Delete on every row; a
// status line with the counts, and Undo after a removal.
//
// Save as writes the entry to a file where the user chooses - text as a text
// file (formatted text also as HTML, ODT or DOCX), an image as any picture
// type this build writes, copied files into a folder (files that were cut
// are moved there, as pasting them would) - and then asks whether to delete
// the entry from the clipboard history.
//
// The history is the one UltraDesktop records into; this window shows it and
// edits it, and reloads when the desktop records (the history's generation
// number). Where no desktop records - another desktop, Windows, macOS - the
// window records itself while it is open.
//
// Extract text (the row menu, Ctrl+T) reads the words in an image (text
// recognition) or in copied files - a word processor document, a PDF, a
// spreadsheet, a text file, a picture, and a recording or a video when a
// speech-to-text engine is installed (UltraCanvasFileLoader::ExtractText) -
// on a worker thread - a picture by an UltraAI vision provider when one reads
// text, else by the OCR plugin. The text arrives as a new text entry, on the
// clipboard.
//
// Keys: typing in the search field filters; Up / Down choose; Enter copies;
// F2 or Ctrl+E edits; Ctrl+S saves as; Ctrl+T extracts the text; Delete
// deletes; Ctrl+P pins; Ctrl+F finds; Escape closes the preview, then clears
// the search.
//
// The preview: resting the pointer on an image's thumbnail (or on the
// thumbnail of copied files whose first file the media viewer shows - a
// picture, a PDF, a drawing, a 3D model, a video's first frame) opens the
// entry at full size in an UltraCanvasMediaViewer, in a 12 px frame, in one
// of two styles (Settings, "Image preview"; ClipboardHistoryPolicy::
// previewStyle): Modern, a pane over the right 60 % of the list with the
// viewer's info line, so the thumbnails and the start of every title stay
// readable beside it; or Classic, the picture alone, floating over the
// middle of the list at the size it fits in 60 % of the list's width. It
// stays while the pointer is on that row or on the preview itself, where
// the wheel zooms; it follows the wheel scrolling the list; Escape or
// moving elsewhere closes it.
//
// The tray icon (Settings, "Show an icon in the notification area"; on by
// default): shown while the program runs, so a window closed after a copy
// or one started in the background is a click away. A click on it opens the
// window (on macOS the click opens its menu, whose first entry does); its
// menu has Open UltraClipboard, Recording (a check mark, as the switch) and
// Quit UltraClipboard. The tooltip says when recording is paused.
// Version: 0.2.7 - an icon in the notification area (UltraCanvasTrayIcon) while the program
//                  runs: a click opens the window, its menu has Open, Recording and Quit;
//                  Settings turns it off (UltraClipboard's settings.json, "trayIcon")
// Version: 0.2.6 - CopyFromList: after a Copy from the list the window stays, minimizes or
//                  closes, as ClipboardHistoryPolicy::afterCopy says
// Version: 0.2.5 - a PowerPoint deck (.pptx ...) previews its slides (PageUp / PageDown)
// Version: 0.2.4 - the preview shows a copied spreadsheet (.ods, .xlsx, .xls, .csv) in the viewer
//                  and a word-processing document (.odt, .docx, .doc) as its first page, drawn
//                  on a worker (StartPagePreview)
// Version: 0.2.3 - ApplyLook: the colours it sets by hand follow the theme
// Version: 0.2.2 - Extract text says which UltraAI provider read a picture
// Version: 0.2.1 - Extract text
// Version: 0.2.0 - in the background (SetKeepRunning): closing the window
//                  hides it, a later start shows it again, Quit in the
//                  More menu ends the program
// Version: 0.1.5
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboardHistory.h"   // ClipboardPreviewStyle
#include "UltraCanvasTimer.h"
#include "UltraCanvasTrayIcon.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasClipboardHistory;
    class UltraCanvasClipboardRecorder;
    class ClipboardHistoryListModel;
    class ClipboardHistoryRowDelegate;
    class UltraCanvasContainer;
    class UltraCanvasLabel;
    class UltraCanvasListView;
    class UltraCanvasMediaViewer;
    class UltraCanvasMenu;
    class UltraCanvasSegmentedControl;
    class UltraCanvasSwitch;
    class UltraCanvasTextInput;
    struct ClipboardHistoryEntry;
    struct ClipboardSnapshot;
    struct UCEvent;
}

namespace UltraClipboard {

class UltraClipboardWindow {
public:
    // A copied document's first page, drawn for the preview (StartPagePreview).
    struct PagePicture {
        int64_t entryId = 0;
        std::string source;              // the document, UTF-8
        std::filesystem::file_time_type sourceTime{};   // as it was drawn: a later save draws it again
        std::vector<std::filesystem::path> pictures;   // PNG: a document's first page, a deck's slides;
                                                       // none when it could not be drawn
        int width = 0;                   // the first picture's
        int height = 0;
    };

    explicit UltraClipboardWindow(UltraCanvas::UltraCanvasApplication& app);
    ~UltraClipboardWindow();

    // `search`: start with this search; `editId`: open that entry's edit
    // dialog at once (the desktop's quick panel asks for both).
    bool Create(const std::string& search, int64_t editId);
    void Show();
    // Another start of UltraClipboard handed this over (UltraCanvasSingleInstance): the
    // window comes forward - shown first when it was hidden - with that
    // search, or that entry's edit dialog.
    void Present(const std::string& search, int64_t editId);
    // Started in the background (--background, UltraDesktop's "start with
    // the desktop"): closing the window hides it and the program stays, so
    // the next start shows it at once; Quit in the More menu ends it.
    void SetKeepRunning(bool keep) { keepRunning_ = keep; }

private:
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildToolbar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildStatusBar();
    void Reload();
    void UpdateStatus();
    // The look (UltraCanvasTheme): the list and its row delegate, the Undo
    // button, and all the colours set by hand again on a change of theme.
    void StyleList(bool actionsLeftOfText);
    void StyleUndo();
    void ApplyLook();
    void Tick();
    bool OnKey(const UltraCanvas::UCEvent& event);

    const UltraCanvas::ClipboardHistoryEntry* SelectedEntry() const;
    void SelectRow(int row);
    void Move(int step);

    // Puts the entry on the clipboard; false, after saying so, when it can
    // no longer be read.
    bool CopyEntry(int64_t id);
    // The user's Copy (the button, Enter, a double-click, the row menu):
    // CopyEntry, then the window stays, minimizes or closes (hides, the
    // program staying) as the policy's afterCopy says. A copy made for the
    // user - Save and copy in the edit dialog, Extract text - leaves it open.
    void CopyFromList(int64_t id);
    void EditEntry(int64_t id);
    void DeleteEntry(int64_t id);
    void Undo();
    void TogglePin(int64_t id);
    void OpenInUltraPaint(int64_t id);
    // Save as (see the top of this file), one per kind of entry.
    void SaveEntryAs(int64_t id);
    void SaveTextAs(const UltraCanvas::ClipboardHistoryEntry& entry, const UltraCanvas::ClipboardSnapshot& content);
    void SaveImageAs(const UltraCanvas::ClipboardHistoryEntry& entry, const UltraCanvas::ClipboardSnapshot& content);
    void SaveFilesTo(const UltraCanvas::ClipboardHistoryEntry& entry, const UltraCanvas::ClipboardSnapshot& content);
    // Extract text (see the top of this file): whether the entry has words to
    // read (an image, or files of a type that has); starting it; and taking
    // the result in, from Tick, once the worker is done.
    bool CanExtractText(const UltraCanvas::ClipboardHistoryEntry& entry) const;
    void ExtractText(int64_t id);
    void FinishExtractText();
    // After a save: "Delete the item from the clipboard?"
    void OfferToDelete(int64_t id, const std::string& saved);
    void ShowRowMenu(int row, const UltraCanvas::UCEvent& event);
    void ShowMoreMenu();
    void OpenSettings();
    void ConfirmClear();
    void SetRecording(bool on);
    // The tray icon (see the top of this file): shown or taken away as the
    // setting says, and its menu and tooltip kept in step with recording.
    void ApplyTrayIcon();
    void UpdateTrayIcon();
    void Message(const std::string& text);

    // The hover preview (see the top of this file).
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildPreview();
    void OnCellHovered(int row, const UltraCanvas::Point2Di& posInCell);
    bool OnPointerMoved(const UltraCanvas::UCEvent& event);
    void RequestPreview(int64_t id);     // after a short rest on the thumbnail
    void ShowPreview(const UltraCanvas::ClipboardHistoryEntry& entry);
    void HidePreview();
    void ApplyPreviewStyle();            // the policy's style onto the viewer and the panel
    void PlacePreview();                 // Modern: the right 60 % of the list; Classic: centred, sized to the picture
    // The file the viewer shows for an entry: an image written to the
    // hand-off folder (once per entry), the first of copied files when the
    // viewer can show it; "" when there is nothing to preview.
    std::string PreviewFileFor(const UltraCanvas::ClipboardHistoryEntry& entry);
    // A copied word-processing document or PowerPoint deck has no view of its
    // own in the viewer: its first page, or its slides, are drawn as pictures
    // on a worker, and the preview opens when they are there, if the pointer
    // still rests on the entry. True when that is under way (the entry is such
    // a document).
    bool StartPagePreview(const UltraCanvas::ClipboardHistoryEntry& entry);
    void FinishPagePreview();

    UltraCanvas::UltraCanvasApplication& app_;
    std::unique_ptr<UltraCanvas::UltraCanvasClipboardHistory> history_;
    std::unique_ptr<UltraCanvas::UltraCanvasClipboardRecorder> recorder_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    bool keepRunning_ = false;
    bool shown_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> kinds_;
    std::shared_ptr<UltraCanvas::UltraCanvasSwitch> recording_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> settingsButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> moreButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> toolbar_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> statusBar_;
    int themeHandler_ = 0;           // UltraCanvasTheme::AddChangeHandler, removed in the destructor
    bool statusIsError_ = false;     // the status line says the history could not be opened
    std::shared_ptr<UltraCanvas::UltraCanvasListView> list_;
    std::shared_ptr<UltraCanvas::ClipboardHistoryListModel> model_;
    std::shared_ptr<UltraCanvas::ClipboardHistoryRowDelegate> rows_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> message_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> undo_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> hint_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> menu_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> preview_;
    std::shared_ptr<UltraCanvas::UltraCanvasMediaViewer> previewViewer_;

    UltraCanvas::TimerId timer_ = 0;
    uint64_t generation_ = 0;
    int64_t removedId_ = 0;
    int generationTicks_ = 0;
    int messageTicks_ = 0;
    int undoTicks_ = 0;
    bool copiedShowing_ = false;
    bool updatingRecording_ = false;
    UltraCanvas::UltraCanvasTrayIcon tray_;
    int trayRecording_ = -1;         // what the tray's menu says: -1 not built, 0 paused, 1 recording
    int64_t pendingEdit_ = 0;
    struct ExtractedText {
        std::string text;
        std::string error;
        size_t sources = 0;              // the files (or the image) the text came from
        std::string reader;              // the UltraAI provider that read a picture; "" for the built-in OCR
    };
    std::future<ExtractedText> extracting_;   // valid while a worker reads
    int64_t extractingId_ = 0;
    std::string saveFolder_;             // where the last Save as went: the next one starts there

    int64_t previewId_ = 0;              // the entry on show; 0 while hidden
    int64_t newestSeenAt_ = 0;           // the latest lastUsedAt listed: a later one is a new copy (Reload)
    int64_t previewWantedId_ = 0;        // the thumbnail the pointer rests on, until the delay passes
    bool previewLeaveCheck_ = false;     // the list lost the pointer: on the preview, or gone?
    UltraCanvas::ClipboardPreviewStyle previewStyle_ = UltraCanvas::ClipboardPreviewStyle::Modern;
    int previewWidth_ = 0;               // the picture on show, in pixels; 0 when not known (a file)
    int previewHeight_ = 0;
    UltraCanvas::TimerId previewTimer_ = 0;
    UltraCanvas::Rect2Df previewListBounds_;   // the list as the preview was last placed over it
    UltraCanvas::Point2Di pointer_;      // where the pointer last was, in window coordinates
    std::filesystem::path previewFolder_;
    std::map<int64_t, std::filesystem::path> previewFiles_;   // images written for the viewer
    std::map<int64_t, PagePicture> pagePictures_;   // first pages drawn, by entry
    std::future<PagePicture> pageRendering_;        // valid while a worker draws one
    int64_t pageWantedId_ = 0;           // the entry whose page the preview waits for; 0: none
    UltraCanvas::TimerId pageTimer_ = 0; // watches the worker
};

} // namespace UltraClipboard

// Apps/UltraPaint/UltraPaintWindow.h
// UltraPaint main window: menu bar, main toolbar, the tool palette on the
// left, the paint surface in the middle, the colour / tool options / layers
// panels on the right and a status bar at the bottom. Owns the document,
// the tools and every command (file, edit, image, layer, select, adjust,
// filter, view).
//
// The editor is multi-document: each window holds its images in tabs (an
// UltraCanvasTabbedContainer over the canvas, one paint surface per tab), so
// File > New, Open, "Open in new tab" on a dropped image and the files a
// second start hands over add a tab rather than a window. The class also
// holds the registry of open windows - File > New Window still opens one -
// and the application exits with the last of them.
// Version: 2.16.0 - KeepUnsavedImages / OfferKeptImages: a copy of each unsaved image when UltraPaint has to
//                  quit unasked, offered at the next start (UltraPaintRecovery.h)
// Version: 2.15.0 - GetMenuBar, GetActiveDocument, GetHostWindow: what an extension works with (UltraPaintExtension.h)
// Version: 2.14.0 - StyleTabStrip: the tab strip in the design of Settings > Display > Tab style
// Version: 2.13.0 - AimMagnifier: the glass has the pointer's whole pixel at its centre
// Version: 2.12.0 - zoomBar: the zoom buttons at the right end of the status bar
// Version: 2.11.0 - ToolAction: the main toolbar's buttons that go with the active tool
//                  (RebuildToolActions); CmdFlip mirrors the selection, CmdSwapColours, CmdDefaultColours
// Version: 2.10.0 - ShowStartTab: the tab strip's "+" shows the start page in a tab; LiftPreview
// Version: 2.9.0 - the Adjust panel (UltraPaintAdjustPanel) in the right panel's place: CmdAdjust,
//                  its preview, Apply and Reset, its histogram; CmdCurves and CmdColourToAlpha are gone
// Version: 2.8.0 - ApplyLook: what the window styled by hand follows a change of the look
// Version: 2.7.0 - ImageSizeOf: the size of the image open from a file (MobilePC's emulator
//                  test asks it after handing UltraPaint a picture)
// Version: 2.6.0 - DocumentFonts: the image's fonts for the text bar's font list
// Version: 2.5.0 - closing the window and Quit ask Save / Don't save / Cancel for each unsaved
//                  image in turn (ReviewUnsavedTabs); files dropped on the start page open
// Version: 2.4.0 - closing a tab with unsaved changes asks Save / Don't save / Cancel
//                  (AskSaveBeforeClosing); CmdSave / CmdSaveAs take what to do once saved
// Version: 2.3.0 - the start page (Create new bitmap, Paste image, Clipboard history) in place of
//                  a blank canvas while no image is open; CmdClipboardHistory
// Version: 2.2.0 - PastedFrom / PastedText: a paste's status line as one translatable sentence per source
// Version: 2.1.0 - lastScaleOptions: Scale Image offers the resampling method and sharpening chosen last
// Version: 2.0.0 - images in tabs: DocumentTab (document + its own surface), the tab strip
//                  over the canvas, AddDocumentTab / SwitchToTab / CloseTab, OpenPaths,
//                  OpenInRunningWindow; New, Open and a new image go to a tab
// Version: 1.9.0 - the user's own palettes kept (picker.userpalettes); a hovered palette
//                  swatch floods the picker
// Version: 1.8.5 - DropPasswords forgets its passwords when the desktop session locks
//                  (UltraCanvasSessionLock); a drop's first file then asks again
// Version: 1.8.4 - DropPasswords: every password given in a drop (up to eight, newest
//                  first) is tried on each protected file after it, not only the last
// Version: 1.8.3 - DropPassword: the password given for one file of a drop is tried first
//                  on the next protected file of it, and forgotten when the drop is done;
//                  PasteAsNewImage says what it pasted
// Version: 1.8.2 - LoadDocumentAsking: a protected file asks for its password wherever a
//                  file is read - each of a multi-file drop in turn (ApplyImports), a
//                  pasted one; AskForFilePassword's notOpened
// Version: 1.8.1 - AskForFilePassword: one password question for a protected *.ucd and a
//                  protected PDF; ImportFile takes the PDF's password on to the rasterizer
// Version: 1.8.0 - password-protected *.ucd: CmdPassword (File > Password Protection...),
//                  OpenProtectedFile asks for a file's password, SaveLossQuestion
// Version: 1.7.0 - the palette rows under the picker (UltraCanvasColorPaletteManager):
//                  palettes added from a gallery, an entry set with a right click;
//                  RememberPalettes keeps them between starts
// Version: 1.6.2 - RememberColourPicker: the picker opens as it was left
// Version: 1.7.0 - the text bar (UltraCanvasTextFormatBar) under the toolbar with the Text tool:
//                  strikethrough, line and letter spacing join the font, size, style and
//                  alignment; ReturnKeyboardToText is the bar's onControlDone
// Version: 1.6.1 - ReturnKeyboardToText: a Text option's list closed without a choice gives
//                  the keyboard back to the text being typed
// Version: 1.6.0 - the Text tool types on the canvas: an UltraCanvasRichTextEdit over the
//                  canvas at its zoom edits a text layer; Layer > Edit Text / Rasterize Layer
// Version: 1.5.0 - the right panel's sections are group boxes (optionsPanel, layersPanel)
// Version: 1.4.0 - BringForward: restores and raises the window (a file handed over by a
//                  second start opens in a window of its own and comes to the front)
// Version: 1.3.0 - toolSlots: the palette's tools in groups, one slot each, with a fold-out bar
// Version: 1.2.0 - the mouse pointer magnification glass (a loupe over the canvas while the
//                  rectangle selection is active) and Edit > Settings... with its page
// Version: 1.1.3 - StartLayerRename / FinishLayerRename: a layer is renamed in the list
// Version: 1.1.2 - ScheduleLayerPanelRebuild: the layer list is rebuilt after the event that changed it
// Version: 1.1.1 - ToolIconPath / MenuIconPath: the palette's 28 px and the menus' 16 px icons
// Version: 1.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasColorPicker.h"
#include "UltraCanvasColorPaletteManager.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasPaintSurface.h"
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasFileSaveSettings.h"   // FileSaveImageSize
#include "UltraCanvasSessionLock.h"        // a drop's passwords go when the session locks

#include "UltraPaintTools.h"
#include "UltraPaintFilters.h"
#include "UltraPaintAdjustPanel.h"
#include "UltraPaintDialogs.h"
#include "UltraPaintRecovery.h"
#include "UltraPaintSettings.h"
#include "UltraPaintSettingsDialog.h"

#include <cstdint>
#include "UltraCanvasTextFormatBar.h"

#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

class UltraPaintWindow {
public:
    UltraPaintWindow();
    ~UltraPaintWindow();

    // Creates the window with a tab for each of `paths`, or one blank canvas
    // when there are none.
    bool Initialize(const std::vector<std::string>& paths);
    void Show();

    // Creates, registers and shows a further editor window on `paths` (empty:
    // a blank canvas), each path in a tab of its own - a selection dropped on
    // the application's icon, or a command line of them. The windows own
    // themselves - the registry drops one when it closes, and the application
    // exits with the last of them - so the pointer may be ignored.
    static std::shared_ptr<UltraPaintWindow> OpenWindow(const std::vector<std::string>& paths);
    // What a second start hands over: `paths` open as tabs of the window used
    // last (a window of their own when none is open), which comes forward.
    static std::shared_ptr<UltraPaintWindow> OpenInRunningWindow(const std::vector<std::string>& paths);
    // UltraPaint has to quit and nobody can be asked (a logout, the display
    // gone): a copy of every image with unsaved changes, in every window, for
    // the next start to offer. Main thread; asks and shows nothing.
    static void KeepUnsavedImages();
    // At the start, once the window has drawn: the copies kept last time, if
    // there are any - open them again, delete them, or not now.
    void OfferKeptImages();
    static int WindowCount();
    // Opens each of `paths` in a tab of this window: the first may take the
    // place of a blank canvas nobody has touched, the others get new tabs.
    void OpenPaths(const std::vector<std::string>& paths);
    // The size in pixels of the image opened from `path` in one of this
    // window's tabs; false when no tab holds it (the file could not be read,
    // which only a dialog says). What a host that started UltraPaint with a
    // file asks to know it was read - MobilePC logs it, and its emulator test
    // waits for that line.
    bool ImageSizeOf(const std::string& path, int& width, int& height) const;
    // Restores the window when minimised and raises it with the keyboard
    // focus: what a file a second start handed over opened in comes forward.
    void BringForward();

    // ===== FOR AN EXTENSION (UltraPaintExtension.h) =====
    // The menu bar, to add entries to.
    UltraCanvasMenu& GetMenuBar() { return *menuBar; }
    // The image in the tab shown, with a text being typed finished first -
    // it is part of the image a command works on; null on the start page.
    std::shared_ptr<UCRasterDocument> GetActiveDocument();
    // The parent of a dialog about this window's images.
    UltraCanvasWindow* GetHostWindow() const { return window.get(); }

private:
    // ----- window registry -----
    static std::vector<std::shared_ptr<UltraPaintWindow>>& OpenWindows();
    // Drops `window` from the registry on the next turn of the event loop:
    // the call arrives from inside that window's own close, so the object
    // cannot be destroyed yet.
    static void RetireWindow(UltraPaintWindow* closed);

    // ----- construction -----
    void BuildMenuBar();
    void BuildToolbar();
    void BuildToolPalette();
    void BuildRightPanel();
    // The colour picker's design and open / folded channels, into the
    // settings file: the next editor opens it the way it was left.
    void RememberColourPicker();
    // The palette rows under the picker into the settings file.
    void RememberPalettes();
    // The Adjust panel's open sections into the settings file.
    void RememberAdjustSections();
    void BuildStatusBar();
    void StyleTabStrip();  // the image tabs in the design chosen in the settings
    void StyleZoomBar();   // the zoom buttons in the look in force, on the status bar's ground
    // What this window styled by hand, in the look in force: called when the
    // theme changes (the desktop's look, or Settings > Display > Theme).
    void ApplyLook();
    void StylePaletteRows();
    void InstallShortcuts();
    std::string IconPath(const std::string& file) const;
    // A menu entry's icon: the 16 px set (media/icons/ultrapaint/16).
    std::string MenuIconPath(const std::string& file) const;
    // A tool's icon for the palette: the 28 px set (media/icons/ultrapaint/28).
    std::string ToolIconPath(const std::string& file) const;
    std::string TexterIconPath(const std::string& file) const;

    // ----- documents in tabs -----
    // One open image: its document and the surface that shows it (each tab
    // keeps its own zoom and scroll). `document` and `surface` below are the
    // active tab's. The start page's tab (ShowStartTab) has neither.
    struct DocumentTab {
        std::shared_ptr<UCRasterDocument> document;
        std::shared_ptr<UltraCanvasPaintSurface> surface;
        UCRasterDocument::ListenerId listener = 0;   // the window's, on this document
        int untitledNumber = 0;                     // "Untitled 2" until it has a file
        std::string keptCopy;                       // the image's copy in the recovery folder, if it has one
    };
    // The strip of tabs over the canvas and the container their surfaces
    // live in (the tab strip shows the active one); the magnifying glass and
    // the text editor lie over the surfaces in that same container.
    void BuildDocumentTabs();
    // A new tab on `doc`, made the active one.
    void AddDocumentTab(std::shared_ptr<UCRasterDocument> doc);
    // `doc` in a tab: in place of the active tab's when that is a blank
    // canvas nobody has touched, else a new one.
    void ShowInTab(std::shared_ptr<UCRasterDocument> doc);
    // The start page: what the window shows while no image is open (at the
    // start, and once the last tab has closed) - Create new bitmap, Paste
    // image and Clipboard history, one under the other in the middle of the
    // canvas area. `document` and `surface` are null while it shows. With
    // images open it is a tab of its own, under the strip.
    void BuildStartPage();
    void ShowStartPage(bool show);
    // The strip's "+": the start page in a tab, the one already there or a
    // new one. The image made, pasted or opened from it takes that tab.
    void ShowStartTab();
    bool IsStartTab(int index) const;
    // The images copied last (the clipboard history's 20 newest), as
    // thumbnails to pick one from: it opens as a new image.
    void CmdClipboardHistory();
    // Makes tab `index` the active one: the panels, the title, the tools and
    // the glass follow its document.
    void SwitchToTab(int index);
    // Closes tab `index`. A tab that is not on show is brought to the front
    // and the close asked about first; one with unsaved changes asks Save,
    // Don't save or Cancel, and closes after a save only once it is saved.
    // The last tab closing leaves the start page in its place.
    void CloseTab(int index);
    void RemoveTabNow(int index);
    // The surfaces' callbacks to the tools, the status line and the glass.
    void WireSurface(const std::shared_ptr<UltraCanvasPaintSurface>& s);
    // The tab's caption: the file's name, or "Untitled N"; a dot marks
    // unsaved changes, and the tooltip is the full path.
    void UpdateTabCaption(int index);
    int TabIndexOf(const UCRasterDocument* doc) const;
    // A blank canvas nobody has touched: no file, no changes, no history.
    bool IsPristine(const DocumentTab& tab) const;
    int UnsavedTabCount() const;
    void KeepUnsavedTabs();
    // The image was saved or let go: its copy is not needed any more.
    void ReleaseKeptCopy(DocumentTab& tab);
    // Opens the copies from `index` on, each in a tab, asking for a protected
    // one's password. One that is not opened stays for the next start.
    void OpenKeptCopies(std::shared_ptr<std::vector<PaintRecoveryCopy>> copies, size_t index);
    void CmdCloseTab();
    void CmdNextTab(int delta);

    // Replaces the active tab's document with `doc`.
    void SetDocument(std::shared_ptr<UCRasterDocument> doc, const std::string& title);
    void NewImage(const UltraPaintNewImageResult& r);
    void OpenFile(const std::string& path);
    // The straight "replace what is open with this file" path; OpenFile()
    // sends vector artwork through the import dialog first.
    bool LoadIntoWindow(const std::string& path);

    // ----- import: dropped files and vector artwork -----
    // Files dropped on the canvas: asks once what to do with them, then does
    // it to all of them.
    void HandleDroppedFiles(const std::vector<std::string>& files);
    // Asks what to do with `path` — open it, open it in a new tab, or merge
    // it into the open image — and carries the answer out.
    // `fromDrop` decides which of those the dialog offers; `alsoFiles` are the
    // rest of a multi-file drop, which follow the same answer.
    // `preloaded`: the file already read (a password-protected *.ucd, opened
    // once its password was given), so it is not read again. `password`: the
    // one given for it - a PDF is rasterized with it, and the rest of a drop
    // try it first (DropPasswords).
    void ImportFile(const std::string& path, bool fromDrop,
                    const std::vector<std::string>& alsoFiles = {},
                    std::shared_ptr<UCRasterDocument> preloaded = nullptr,
                    const std::string& password = std::string());
    // What a password does when it is tried on a file: opens it, is not its
    // password, or is right but the file would not open (`error` says why).
    enum class PasswordTry { Opened, Wrong, Failed };
    // A password-protected file - a *.ucd to open, a PDF to import: asks for
    // its password and tries it with `attempt`, asking again (`note` says
    // why) while it is not right. Cancel opens nothing; a failure is shown.
    // `notOpened` runs when the question ends without opening the file
    // (Cancel, or once the failure's message is closed).
    void AskForFilePassword(const std::string& path,
                            const std::function<PasswordTry(const std::string& password,
                                                            std::string& error)>& attempt,
                            const std::function<void()>& notOpened = nullptr,
                            const std::string& note = std::string());
    // A 3D model takes the framework's model-view dialog instead: it has no
    // view either, and one has to be chosen before there are any pixels.
    void ImportModel(const std::string& path, bool fromDrop,
                     const std::vector<std::string>& alsoFiles = {});
    // Carries out the dialog's answer. `preloaded` is the document already
    // read for the dialog (a dropped bitmap is decoded to measure it), so the
    // file is not read a second time; null means read it now.
    void ApplyImport(const std::string& path, const UltraPaintImportResult& result,
                     std::shared_ptr<UCRasterDocument> preloaded = nullptr);
    // The passwords given for the files of a drop, tried - the one that
    // last opened a file first - on each protected file after them: files
    // dropped together often share a password, or a few, so each is typed
    // once, not once per file. Held in UltraCryptSecureBuffers (zeroed when
    // freed), at most kMax distinct ones, and only while the drop is being
    // read: ApplyImports lets go of them when the drop is done, and so does
    // the desktop session locking - a drop left half-answered while the user
    // steps away asks again for what comes after.
    struct DropPasswords {
        static constexpr size_t kMax = 8;
        std::vector<std::shared_ptr<UltraCryptSecureBuffer>> values;   // newest first
        DropPasswords() = default;
        ~DropPasswords();
        DropPasswords(const DropPasswords&) = delete;
        DropPasswords& operator=(const DropPasswords&) = delete;
        // To the front - a password already held moves there; the oldest
        // goes past kMax. While any is held, a session lock forgets them.
        void Remember(const std::string& password);
        std::vector<std::string> All() const;   // newest first
        std::string Newest() const;
        bool Empty() const { return values.empty(); }
        void Forget();
    private:
        SessionLockListenerId lockListener = 0;
    };
    // The rest of a multi-file drop: each read and given the same answer, one
    // after the other - a password-protected one tries the passwords
    // `remembered` holds first, else asks for its password, and the next waits for the answer; one
    // cancelled or unreadable is left out and the next goes on.
    void ApplyImports(std::vector<std::string> files, const UltraPaintImportResult& result,
                      std::shared_ptr<DropPasswords> remembered = nullptr);
    // Runs `task` once the editor has drawn again (a task posted from a
    // posted task runs after the loop's render), so what it asks is not
    // asked over a dialog that has just closed or a canvas that has not
    // caught up - the desktop's own dialogs hold the loop while they ask.
    void AfterNextDraw(std::function<void()> task);
    // What the answer does with a document that has been read.
    void ApplyLoaded(const std::string& path, const UltraPaintImportResult& result,
                     const std::shared_ptr<UCRasterDocument>& incoming);
    // Reads a file into a document, rasterizing vector artwork at `result`'s
    // size and page. Null with the reason already shown when it cannot be read.
    std::shared_ptr<UCRasterDocument> LoadDocument(const std::string& path,
                                                   const UltraPaintImportResult& result);
    // LoadDocument for a file that may be password-protected (a *.ucd, a
    // PDF): asks for its password first, again while it is wrong. `loaded`
    // gets the document; `notLoaded` runs instead when there is none
    // (cancelled, or unreadable - the reason already shown). Either runs at
    // once for a file that needs no password, and on a later turn of the
    // loop - once the question has closed - for one that did.
    // `remembered`, when given: its passwords are tried before asking, and
    // the one that is then given joins them.
    void LoadDocumentAsking(const std::string& path, const UltraPaintImportResult& result,
                            const std::function<void(std::shared_ptr<UCRasterDocument>)>& loaded,
                            const std::function<void()>& notLoaded = nullptr,
                            std::shared_ptr<DropPasswords> remembered = nullptr);
    // Merges a document's flattened pixels into the open image as a new layer.
    void MergeDocument(const std::shared_ptr<UCRasterDocument>& incoming,
                       const std::string& path, bool scaleToFit);
    // `size`: the pixel size chosen in the Save dialog's Settings for this
    // save (Save As); the picture's own size otherwise.
    bool SaveToPath(const std::string& path, const FileSaveImageSize& size = FileSaveImageSize());
    // Opens a dialog as this window's own: created, marked transient for the
    // editor and centred on it. A dialog that skips this is a top-level window
    // as far as the desktop is concerned, and gets placed like one — behind
    // the editor, in a screen corner, or (on a window manager that maximises
    // plain windows) over the whole image. The adjustment dialogs did skip it,
    // which is what made the Adjust menu look as though it did nothing.
    void ShowDialog(const std::shared_ptr<UltraCanvasWindow>& dialog);
    // The resampling method and sharpening last chosen in Scale Image, offered again
    UCScaleImageOptions lastScaleOptions;
    void ConfirmDiscard(const std::string& question, const std::function<void()>& proceed);
    // Closing an image with unsaved changes: Save, Don't save or Cancel.
    enum class SaveAnswer { Save, Discard, Cancel };
    void AskSaveBeforeClosing(const std::string& name, const std::function<void(SaveAnswer)>& onAnswer);
    // Before the window closes or the application quits: each image with
    // unsaved changes is brought to the front in turn and asks Save, Don't
    // save or Cancel. `done` runs once every one has been saved or let go;
    // Cancel (or a save cancelled or failed) stops there and changes nothing
    // - the images let go of so far keep their changes and their mark.
    void ReviewUnsavedTabs(const std::function<void()>& done);
    void ReviewUnsavedFrom(std::shared_ptr<std::vector<const UCRasterDocument*>> letGo,
                           const std::function<void()>& done);
    // What saving the open image to `path` would lose - its layers (a flat
    // format, when `layers` is asked), its password (anything but a *.ucd) -
    // as the question to confirm first; empty when nothing is lost.
    std::string SaveLossQuestion(const std::string& path, bool layers) const;
    void UpdateTitle();
    void UpdateStatus();
    void UpdateUndoButtons();

    // ----- commands -----
    static std::vector<std::string> OpenableExtensions();
    void CmdNew();
    void CmdNewWindow();
    void CmdOpen();
    void CmdImport();
    // `afterSaved` runs once the image has been written - not when the save
    // was cancelled or failed (closing a tab saves first with it).
    void CmdSave(const std::function<void()>& afterSaved = nullptr);
    void CmdSaveAs(const std::function<void()>& afterSaved = nullptr);
    void CmdExport();
    void CmdPassword();
    void CmdUndo();
    void CmdRedo();
    void CmdCut();
    void CmdCopy(bool merged);
    void CmdPaste();
    void CmdPasteAsNew();
    // The newest image in the clipboard history, whatever the clipboard holds
    // now (text copied after the picture, for one).
    void CmdPasteLastImage();
    void CmdDelete();
    void CmdFill(bool foreground);
    void CmdSwapColours();
    void CmdDefaultColours();   // black on white
    void CmdScaleImage();
    void CmdCanvasSize();
    void CmdCropToSelection();
    // Mirrors what is selected - on the active layer, in its place - or the
    // whole image when nothing is.
    void CmdFlip(bool horizontal);
    void CmdRotate90(bool clockwise);
    void CmdFlatten();
    void CmdLayerAdd();
    void CmdLayerDuplicate();
    void CmdLayerDelete();
    void CmdLayerMergeDown();
    void CmdLayerMove(int delta);
    void CmdLayerProperties();
    void CmdSelectAll();
    void CmdSelectNone();
    void CmdSelectInvert();
    void CmdSelectModify(int kind);   // 0 feather, 1 grow, 2 shrink
    void CmdSelectFromAlpha();
    // The Adjust menu: the adjustments' panel in the place of the colour,
    // tool option and layer cards - or the cards back, when it is showing.
    // `section` unfolds one of its sections ("curves" for Ctrl+M) and never
    // closes the panel.
    void CmdAdjust(const std::string& section = "");
    void CmdFilter(const PaintFilter& filter);
    void CmdSettings();
    void CmdAbout();
    void CmdQuit();

    // ----- tools -----
    void SelectTool(PaintToolId id);
    void RebuildToolOptions();
    // The end of the main toolbar is the active tool's: the commands that go
    // with it (UltraPaintWindow.cpp: ToolActionIds). Rebuild puts the tool's
    // buttons there; Update greys the ones with nothing to work on, and names
    // the mirror buttons after what they mirror.
    void BuildToolActions();
    void RebuildToolActions();
    void UpdateToolActions();
    void RebuildLayerPanel();
    // Rebuilds the layer list once the current event has been handled: the
    // request usually comes from a widget in that list (a row's button or
    // visibility box), which the rebuild would destroy under its own handler.
    void ScheduleLayerPanelRebuild();
    // Renaming a layer in the list: a double-click on its name puts a text
    // field in the name's place; Enter or a click elsewhere keeps what was
    // typed, Escape the old name.
    void StartLayerRename(int index);
    void FinishLayerRename(bool keep, const std::string& name);
    PaintTool* ActiveTool() const;

    // ----- the Text tool: typing on the canvas -----
    // A text is typed into an UltraCanvasRichTextEdit lying over the canvas
    // at the canvas's zoom, in the text's box; it lays the words out as the
    // text layer will hold them (UltraCanvasRasterText.h), so what is typed is
    // what the layer gets. The layer being edited is left out of the canvas
    // meanwhile (UCRasterDocument::SetInPlaceEditLayer), and the edit goes
    // into the document - a new text layer, or the edited one drawn again -
    // as one undo step when it is committed.
    struct TextEditSession {
        std::shared_ptr<UCRasterLayer> layer;      // the text layer being edited; null for a new text
        RasterTextContent content;                 // its box and default font (the edit's words are the editor's)
        float lineSpacing = 0.0f;                  // % of a line's largest letters; 0: the font's own
    };
    // Starts typing at (x, y): into the text layer whose box is there, or a
    // new text there. `boxWidth` > 0 when a box was dragged out.
    void BeginTextEdit(double x, double y, double boxWidth);
    // The editor opened on layer `layerIndex` (a text layer), or on a new
    // text at (x, y) when it is -1.
    void OpenTextSession(int layerIndex, double x, double y, double boxWidth);
    // Puts what was typed into the document and closes the editor. A new text
    // left empty adds nothing; an edited text emptied is removed.
    void CommitTextEdit();
    bool IsEditingText() const { return textSession != nullptr; }
    // Keeps the editor on the box as the view zooms and pans, and as tall as
    // what is typed.
    void PlaceTextEditor();
    // A Text tool option changed: applied to the editor's selection (or what
    // is typed next), else to the whole active text layer.
    void ApplyTextOption(const std::string& option);
    // The text bar (the framework's UltraCanvasTextFormatBar) under the
    // toolbar while the Text tool is active: font, size, bold, italic,
    // underline, strikethrough, alignment, line and letter spacing. While a
    // text is typed the character attributes go to its selection (or what is
    // typed next), alignment to the selected paragraphs, the spacings to the
    // whole text; otherwise everything to the active text layer.
    void BuildTextBar();
    void ShowTextBar(bool show);
    // The bar shows the caret's attributes, else the active text layer's,
    // else what a new text starts in.
    void SyncTextBar();
    // The fonts the image's texts use - the one being typed, every text
    // layer's - for the font list's "In this document".
    std::vector<std::string> DocumentFonts() const;
    // The text being typed keeps its line spacing on every paragraph.
    void StampTextLineSpacing();
    // The topmost visible text layer whose box holds (x, y), or -1.
    int TextLayerAt(double x, double y) const;
    // Before painting on a text layer: asks whether to rasterize it.
    void AskRasterize(const std::string& action);
    // For a command that changes the active layer's pixels (a filter, Fill,
    // Delete): finishes a text being typed and, when the active layer is a
    // text layer, asks to rasterize it and returns true - the command stops.
    bool StopsAtTextLayer(const std::string& action);
    // Draws the box of the text being typed (and, with the Text tool, every
    // text layer's) over the canvas.
    void DrawTextBoxes(IRenderContext* ctx, const PaintViewTransform& view);
    void CmdEditText();
    void CmdRasterizeLayer();

    // ----- the mouse pointer magnification glass -----
    // A loupe over a corner of the canvas (a UltraCanvasPaintSurface in loupe
    // mode inside a framed container) that shows the pixels around the
    // pointer at the view's zoom times the configured factor, with a
    // crosshair on the pointer's pixel. Shown while the active tool asks for
    // it (PaintTool::WantsMagnifier) and Settings > Display has it on.
    void BuildMagnifier();
    // Applies settings.magnifier*: size, zoom, and whether it shows at all.
    void ApplySettings();
    // Shows or hides it for the active tool and the settings.
    void UpdateMagnifierVisibility();
    // Follows the pointer: the view, and the corner when the pointer comes
    // near. `view` is the pointer in the surface's own coordinates.
    void UpdateMagnifier(double imageX, double imageY, const Point2Di& view);
    // Turns the glass on the image pixel the point is in: that whole pixel at
    // its centre, so the crosshair's diagonals meet the pixel's corners.
    void AimMagnifier(double imageX, double imageY);
    // Moves the glass to `corner` (0 top-left, 1 top-right, 2 bottom-left,
    // 3 bottom-right) of the canvas.
    void PlaceMagnifier(int corner);
    Rect2Df MagnifierRectForCorner(int corner) const;

    // ----- filters with preview -----
#ifdef HAS_LIBVIPS
    void BeginPreview();
    void ShowPreview(const std::function<PixelFX::PFXImage(const PixelFX::PFXImage&)>& op);
    void EndPreview(bool commit, const std::string& label,
                    const std::function<PixelFX::PFXImage(const PixelFX::PFXImage&)>& op);
    // The layer an open adjustment works on, brought up to date first: the
    // dialog stays open while the image changes under it - a paste adds a
    // layer, Paste as New Image swaps the document, a stroke or an undo
    // repaints the layer - and the preview follows what is there now rather
    // than putting back the pixels it saw when it opened. Null when the
    // active layer cannot take it (locked, a text layer, none).
    std::shared_ptr<UCRasterLayer> SyncPreviewTarget();
    // Shows the open adjustment again on the image as it is now, once the
    // current event has been handled.
    void SchedulePreviewRefresh();
    // The image on show is about to be left for another tab: its layer gets
    // its own pixels back. The preview goes on on the next image shown.
    void LiftPreview();
#endif

    // ----- the Adjust panel -----
    void BuildAdjustPanel();
    void SetAdjustMode(bool on);
    // Back to the cards; adjustments not applied yet are asked about first.
    void CloseAdjustPanel();
    // The panel's stack changed: it is previewed once the current event has
    // been handled (a dragged slider reports many values in one turn).
    void OnAdjustChanged();
    void ShowAdjustPreview();
    void ApplyAdjustments();
    void DiscardAdjustments();
    // The panel's histogram from the active layer as it is shown, once the
    // current event has been handled.
    void ScheduleAdjustHistogram();
    void UpdateAdjustHistogram();

    // ----- members -----
    std::shared_ptr<UltraCanvasWindow>         window;
    std::shared_ptr<UltraCanvasMenu>           menuBar;
    std::shared_ptr<UltraCanvasToolbar>        toolbar;
    std::shared_ptr<UltraCanvasToolbar>        zoomBar;          // the zoom buttons, at the status bar's right end
    std::shared_ptr<UltraCanvasContainer>      body;          // palette | surface | right panel
    std::shared_ptr<UltraCanvasToolbar>        palette;
    std::shared_ptr<UltraCanvasContainer>      canvasColumn;  // the tab strip over the pages
    std::shared_ptr<UltraCanvasTabbedContainer> tabStrip;
    std::shared_ptr<UltraCanvasContainer>      tabPages;      // the tabs' surfaces, the glass, the text editor
    std::shared_ptr<UltraCanvasContainer>      startPage;     // in place of the pages while no image is on show
    std::vector<std::shared_ptr<DocumentTab>>  documentTabs;  // in the strip's order
    int activeTab = -1;
    int surfaceSerial = 0;                                    // names each tab's surface
    bool closingTab = false;                                  // RemoveTab asks onTabClose again
    std::shared_ptr<UltraCanvasPaintSurface>   surface;       // the active tab's
    std::shared_ptr<UltraCanvasContainer>      rightPanel;
    std::shared_ptr<UltraPaintAdjustPanel>     adjustPanel;      // in rightPanel's place while Adjust is chosen
    bool adjustMode = false;
    bool adjustPreviewing = false;        // the preview on the image is the panel's
    bool adjustPreviewPending = false;
    bool adjustHistogramPending = false;
    std::shared_ptr<UltraCanvasColorPicker>    colorPicker;
    std::shared_ptr<UltraCanvasColorPaletteManager> palettes;   // the palette rows under the picker
    // Two of the right panel's cards (BuildRightPanel; the Colour card holds
    // the picker and swatches): the active tool's options, captioned with the
    // tool's name, and Layers.
    std::shared_ptr<UltraCanvasGroupBox>       optionsPanel;
    std::shared_ptr<UltraCanvasGroupBox>       layersPanel;
    std::shared_ptr<UltraCanvasContainer>      layerRows;
    std::shared_ptr<UltraCanvasSlider>         layerOpacity;
    std::shared_ptr<UltraCanvasDropdown>       layerBlend;
    std::shared_ptr<UltraCanvasContainer>      statusBar;
    // For ApplyLook: the pieces a theme change styles again.
    std::shared_ptr<UltraCanvasGroupBox>       colourCard;
    std::shared_ptr<UltraCanvasToolbar>        layerButtons;
    struct StartButton {
        std::shared_ptr<UltraCanvasButton> button;
        Color face, hover;          // its pastel under a light look
    };
    std::vector<StartButton>                   startButtons;
    int                                        themeHandler = 0;   // UltraCanvasTheme::AddChangeHandler's id
    std::shared_ptr<UltraCanvasLabel>          statusPos, statusZoom, statusSize, statusHint;
    std::shared_ptr<UltraCanvasButton>         undoButton, redoButton;
    // A command a tool can put on the main toolbar, and what it works on.
    struct ToolAction {
        enum class Needs { Nothing, Image, Selection, TextLayer };
        std::string id;             // as ToolActionIds names it
        std::string iconPath;
        std::string tooltip;
        Needs needs = Needs::Image;
        std::function<void()> run;
    };
    std::vector<ToolAction>                    toolActions;       // every one of them
    std::vector<std::string>                   shownToolActions;  // the ids on the toolbar, "|" a separator
    // The palette's slots, one per tool group (UltraPaintWindow.cpp:
    // PaletteGroups), top to bottom.
    std::vector<std::shared_ptr<UltraCanvasToolGroupButton>> toolSlots;
    std::shared_ptr<UltraCanvasContainer>      textEditorHost;   // over the canvas while a text is typed
    std::shared_ptr<UltraCanvasRichTextEdit>   textEditor;       // in it, on the text's box
    std::shared_ptr<UltraCanvasTextFormatBar>  textBar;          // under the toolbar with the Text tool
    std::unique_ptr<TextEditSession>           textSession;
    std::shared_ptr<UltraCanvasContainer>      magnifierFrame;   // the glass's border, over the canvas
    std::shared_ptr<UltraCanvasPaintSurface>   magnifier;        // the loupe inside it
    int magnifierCorner = 1;                                      // where it sits now
    std::weak_ptr<UltraPaintSettingsDialog>    settingsDialog;   // raised instead of reopened

    UltraPaintSettings settings;

    std::shared_ptr<UCRasterDocument> document;          // the active tab's
    std::vector<std::unique_ptr<PaintTool>> tools;
    PaintToolOptions toolOptions;
    PaintToolContext toolContext;
    PaintToolId activeTool = PaintToolId::Brush;
    RasterPixel foreground = RasterPixel(0, 0, 0, 255);
    RasterPixel background = RasterPixel(255, 255, 255, 255);

    // in-app clipboard (the system clipboard gets a PNG too when it can)
    std::shared_ptr<UCRasterLayer> clipboardLayer;
    Point2Di clipboardOrigin;
    // the PNG the last copy put on the system clipboard: while the clipboard
    // still holds exactly these bytes, a paste is this window's own copy
    std::vector<uint8_t> clipboardPng;

    // What a paste brings in: a picture, or an image file copied in a file
    // manager. fromHere marks this window's own copy, which goes back where
    // it was copied from.
    struct PasteSource {
        std::shared_ptr<UCRasterLayer> image;
        bool fromHere = false;
        std::string file;
    };
    PasteSource ReadPasteSource();
public:
    // Where a pasted picture came from, as the status line names it: the
    // clipboard (nothing more said), a copied file, the clipboard history's
    // newest image, or the history's image copied at a given time.
    enum class PastedFrom { Clipboard, File, LastCopied, CopiedWhen };
private:
    // The status line after a paste, one whole sentence per source (so a
    // translation can order it): `detail` is the file's name (File) or when
    // it was copied (CopiedWhen).
    static std::string PastedText(PastedFrom from, const std::string& detail, int w, int h, bool asNewImage);
    // `image` as a new layer: where it was copied from when it came from
    // here and still fits, centred otherwise. `from` and `detail` name it in
    // the status line.
    void PasteAsLayer(std::shared_ptr<UCRasterLayer> image, const std::string& layerName, bool fromHere,
                      PastedFrom from = PastedFrom::Clipboard, const std::string& detail = std::string());
    // `image` as a new image; `from` names it in the status line ("the last
    // copied image").
    void PasteAsNewImage(std::shared_ptr<UCRasterLayer> image, PastedFrom from = PastedFrom::Clipboard);
    // The clipboard history's newest image (UltraCanvasClipboardHistory, the
    // one UltraDesktop keeps) and when it was copied ("5 min ago"); null when
    // there is no history or no image in it.
    std::shared_ptr<UCRasterLayer> LastCopiedImage(std::string& when);
    // Nothing to paste: offers the history's newest image to `use`.
    void OfferLastCopiedImage(const std::function<void(std::shared_ptr<UCRasterLayer>)>& use);

    // filter preview state
    std::shared_ptr<UCRasterLayer> previewOriginal;    // the target's pixels without the preview
    std::weak_ptr<UCRasterDocument> previewDocument;   // where the target lives
    std::weak_ptr<UCRasterLayer> previewLayer;         // the layer the preview is shown on
    uint64_t previewShownHash = 0;                     // its pixels as the preview left them
#ifdef HAS_LIBVIPS
    std::function<PixelFX::PFXImage(const PixelFX::PFXImage&)> previewOp;   // shown now; null: the original
#endif
    // The dialog's own view of the target - Curves' histogram - redrawn when
    // the target changes.
    std::function<void(const UCRasterLayer&)> previewSourceChanged;
    bool previewActive = false;
    bool previewRefreshPending = false;
    std::weak_ptr<UltraCanvasWindow> activeDialog;

    UltraPaintNewImageResult lastNewImage;
    // Command-line vector drawings (and protected files): their questions
    // wait until the window is on screen rather than opening behind it.
    std::vector<std::string> pendingImports;
    bool shown = false;
    void RunPendingImports();
    double pointerX = 0, pointerY = 0;
    bool pointerInside = false;
    bool layerPanelRebuildPending = false;
    int renamingLayer = -1;   // the layer whose name the list is editing, or -1
    // Expires with the window, so a rebuild posted to the event loop does
    // not run on a window that closed in between.
    std::shared_ptr<bool> lifeToken = std::make_shared<bool>(true);
};

} // namespace UltraCanvas

// Apps/ArtCreator/ArtCreatorWindow.h
// ArtCreator main window: menu bar, main toolbar, the tool palette on the
// left, the vector canvas in the middle, the colour / fill / tool options /
// layers panels on the right and a status bar at the bottom. Owns the
// document, its selection and history, the tools and every command.
//
// A window holds several drawings, one per tab of a tab strip over the
// canvas (UltraCanvasTabbedContainer, its pages detached into the canvas
// area): each drawing has its own canvas, selection and undo history, and
// New, Open, a dropped file, more files on the command line and a second
// start's files all add a tab rather than a window. The class also holds the
// registry of open windows - File > New Window opens another - and the
// application exits with the last of them.
// Version: 1.29.0 - GetActiveDocument, GetSelection, GetHistory, GetHostWindow: what an extension works with
//                  (ArtCreatorExtension.h)
// Version: 1.28.0 - CmdSettings: the settings window (how the tabs look); StyleTabStrip, SetTabDesign
// Version: 1.27.0 - zoomBar: the zoom buttons at the right end of the status bar, no longer on the toolbar
// Version: 1.26.0 - StartRecording / StopRecording (ArtCreatorScriptRecorder); RunCommand: the panels'
//                  buttons run the menus' commands; the looks before a colour preview are kept for Undo
// Version: 1.25.0 - the drawing's undo list (DrawingTab::undoSteps / redoSteps, ArtPageStep): page
//                  add, delete, move and rename are undone with the edits, in order; pages
//                  dragged in the Pages card (OnPageDrag / OnPageDrop)
// Version: 1.24.0 - scripts: RunScript, the Script menu's editor and Run Script (ArtCreatorScript);
//                  RefreshDrawing, the part of OnDocumentChanged a script puts off to its end
// Version: 1.23.0 - SetLineWidth
// Version: 1.22.0 - the page manager is the Pages card (pageManager a group box, pageThumbs its rows);
//                  MakeFoldable
// Version: 1.21.1 - statusPage: the status bar's "Page N of M" box
// Version: 1.21.0 - pages: a drawing holds pages (DrawingTab::pageList, each an ArtDrawingPage with
//                   its own document, selection and history) shown in the page manager beside
//                   the canvas (New page, Duplicate, Delete, Help, a thumbnail per page; the
//                   Page menu); Open reads every page (XAR, PDF, DOCX, ODT), Save keeps them
//                   (XAR, PDF) or saves the page shown as a copy
// Version: 1.20.0 - SaveToPath(asCopy): an export writes the file and leaves the drawing its own
// Version: 1.19.0 - the option bar's groups (transformGroup, optionsPanel, linePanel) in a strip with
//                  arrows at its ends (ShowOptionArrows, RelayoutOptionBar)
// Version: 1.18.0 - ObjectCountOf: how many objects the drawing open from a file has
//                   (MobilePC's emulator test asks it after opening an SVG)
// Version: 1.17.0 - DocumentFonts: the drawing's fonts for the text bar's font list
// Version: 1.16.0 - several drawings per window, in tabs: DrawingTab holds a drawing's
//                   document, canvas, selection, history and file; document / canvas /
//                   selection / history are the active tab's (SwitchToTab); New, Open, a
//                   drop, the command line's further files and a second start's files open
//                   tabs (OpenInRunningWindow); Close Tab (Ctrl+W), Ctrl+Tab / Ctrl+Shift+Tab;
//                   closing the window or quitting asks once for every unsaved drawing
// Version: 1.15.0 - text is typed on the page: an UltraCanvasRichTextEdit over the canvas at
//                   its zoom, in the text's font and colour, edits a new or a clicked text in
//                   place (BeginTextEdit / CommitTextEdit); the Text dialog is gone; the text
//                   bar (font, size, bold, italic, underline, strikethrough, alignment, line
//                   and letter spacing) in the transform bar's place with the Text tool
// Version: 1.14.0 - menus, toolbar, palette and shortcuts built from one command registry
//                   per window (ArtCreatorCommands.cpp): the menu and the toolbars follow
//                   the commands' state, the toolbar and palette are groups the user shows,
//                   hides, reorders and folds (a right click, or View > Customise Menus
//                   and Toolbars), kept in ArtCreator's settings folder
// Version: 1.13.1 - settings are changed through ArtCreatorSettings::Update, so one window
//                   no longer writes back another's changes
// Version: 1.13.0 - the transform bar's rotation centre (fields on the page or from the middle,
//                   a picker for its nine points or a ring for a dragged one) while the Rotate
//                   handles show; typed rotation and shear turn about that centre then; every
//                   field of the bar one width
// Version: 1.12.0 - the user's own palettes kept (picker.userpalettes); a hovered palette
//                  swatch floods the picker
// Version: 1.11.0 - the palette rows under the picker (UltraCanvasColorPaletteManager):
//                   palettes added from a gallery, an entry set with a right click
// Version: 1.10.0 - the right panel in SectionCard group boxes with small captions, as
//                   UltraPaint's; a tool's cards (Tool Options, Gradient, Line) only while it
//                   is active (UpdateToolCards)
// Version: 1.9.0 - the transform bar: position, size, scale with a locked aspect ratio,
//                  rotation and shear of the selection about a reference point
// Version: 1.8.0 - settings (ArtCreatorSettings): the colour picker opens as it was left
// Version: 1.7.0 - icon mode: an icon size, a pixel grid, pixel snapping aware of the
//                  line width, Snap to Pixels and the pixel preview; the palette's
//                  tools in groups (toolSlots)
// Version: 1.6.0 - BringForward: restores and raises the window (a file handed over by a
//                  second start opens in a window of its own and comes to the front)
// Version: 1.5.0 - SaveToPath takes the bitmap size: Export saves every type through FileLoader
// Version: 1.4.0 - ToolIconPath / SharedIconPath; MenuIconPath is the app's 16 px menu set
// Version: 1.3.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasToolGroupButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasColorPicker.h"
#include "UltraCanvasColorPaletteManager.h"
#include "UltraCanvasGradientEditor.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasReferencePointPicker.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasTextFormatBar.h"
#include "UltraCanvasVectorCanvas.h"
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorEdit.h"
#include "UltraCanvasFileSaveSettings.h"   // FileSaveImageSize
#include "UltraCanvasCommandRegistry.h"
#include "UltraCanvasMenuLayout.h"
#include "UltraCanvasToolbarLayout.h"
#include "UltraCanvasAppSettings.h"
#include "UltraScript/UltraScriptValue.h"

#include "ArtCreatorTools.h"
#include "ArtCreatorDialogs.h"
#include "ArtCreatorIcon.h"
#include "ArtCreatorSettings.h"
#include "ArtCreatorPages.h"

#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

class ArtCreatorScriptRecorder;
class UltraCanvasScriptWindow;
class UltraCanvasGalleryPicker;
namespace SettingsPageKit { class UltraCanvasSettingsWindow; }

class ArtCreatorWindow {
public:
    ArtCreatorWindow();
    ~ArtCreatorWindow();

    // Creates the window; opens `paths[0]` when given, else a new A4 drawing.
    bool Initialize(const std::vector<std::string>& paths);
    void Show();

    // Creates, registers and shows a further editor window on `paths`
    // (empty: a new drawing), each path in a tab of its own. The windows own
    // themselves.
    static std::shared_ptr<ArtCreatorWindow> OpenWindow(const std::vector<std::string>& paths);
    // Opens `paths` as tabs of the window used last (a second start's files),
    // or a new window when there is none; the window they went to.
    static std::shared_ptr<ArtCreatorWindow> OpenInRunningWindow(const std::vector<std::string>& paths);
    static int WindowCount();
    // Restores the window when minimised and raises it with the keyboard
    // focus: what a file a second start handed over opened in comes forward.
    void BringForward();

    // The extensions this build reads and writes (empty without the Vector
    // plugin).
    static std::vector<std::string> OpenableExtensions();
    static std::vector<std::string> SaveableExtensions();

    // How many objects (shapes, texts, images - the contents of groups
    // counted too, layers and groups themselves not) the drawing opened from
    // `path` has in one of this window's tabs; -1 when no tab holds it. What a
    // host that started ArtCreator with a file asks to know it was read
    // (MobilePC logs it, and its emulator test waits for that line).
    int ObjectCountOf(const std::string& path) const;

    // Runs an UltraScript on the drawing shown (ArtCreatorScript.h), as one
    // undo step; one that fails changes nothing. `log` gets each line it
    // writes with log().
    UltraScriptResult RunScript(const std::string& script, const std::function<void(const std::string&)>& log = {});
    // The same once the other applications the script names are running and
    // have allowed it. `progress` says what is waited for; `done` is called
    // with the result - at once for a script that names none.
    void RunScriptWhenReady(const std::string& script, const std::function<void(const std::string&)>& log,
                            const std::function<void(const std::string&)>& progress, const std::function<void(const UltraScriptResult&)>& done);

    // Records what is done to the drawing shown, from now on, as an
    // UltraScript (ArtCreatorScriptRecorder.h); StopRecording hands it over,
    // empty when nothing was done. It stops by itself when the drawing goes.
    void StartRecording();
    std::string StopRecording();
    bool IsRecording() const { return static_cast<bool>(recorder); }

    // ===== FOR AN EXTENSION (ArtCreatorExtension.h) =====
    // The drawing in the tab shown, with a text being typed finished first -
    // it is part of the drawing a command works on - and then what is
    // selected in it and its undo history: a change made inside
    // GetHistory().Record() is one undo step and is drawn. For a command,
    // which runs with a drawing open.
    std::shared_ptr<VectorStorage::VectorDocument> GetActiveDocument();
    VectorEdit::VectorSelection& GetSelection() { return *selection; }
    VectorEdit::VectorHistory& GetHistory() { return *history; }
    // The parent of a dialog about this window's drawings.
    UltraCanvasWindow* GetHostWindow() const { return window.get(); }

private:
    friend class ArtCreatorScriptHost;      // what a script reaches of the window
    friend class ArtCreatorScriptRecorder;  // ... and what a recording follows

    // ----- window registry -----
    static std::vector<std::shared_ptr<ArtCreatorWindow>>& OpenWindows();
    static void RetireWindow(ArtCreatorWindow* closed);
    // The window that last had the focus (a second start's files go there).
    static ArtCreatorWindow*& LastFocusedWindow();

    // ----- tabs: one drawing each -----
    // What belongs to one drawing: its pages, each with its own document,
    // selection, undo history and active layer, and the one canvas they are
    // edited in. The active tab's active page is also in the window's
    // document / selection / history / activeLayerIndex members, its canvas
    // in `canvas` (and documentPath, modified, lastPage and the icon mode's
    // state, which SwitchToTab stores back here when the tab is left).
    struct DrawingTab {
        std::vector<std::unique_ptr<ArtDrawingPage>> pageList;   // in page order
        int activePage = 0;
        // The drawing's undo list (ArtPageStep): its pages' edits and the
        // changes to the pages, in the order they were made.
        std::vector<ArtPageStep> undoSteps, redoSteps;
        std::shared_ptr<UltraCanvasVectorCanvas>       canvas;
        std::string documentPath;
        bool modified = false;
        int untitledNumber = 0;                 // "Untitled 2"; 0 once it has a file
        ArtCreatorPageResult page;
        int iconSize = 0;
        VectorGridSpec gridBeforeIcon;
        VectorSnapOptions snapBeforeIcon;
        std::shared_ptr<const ArtIconRaster> iconRaster;
    };
    void BuildTabs();
    // A new tab with a canvas of its own (its view settings taken from the
    // active canvas), made the active one; its drawing is set by the caller.
    void AddDrawingTab();
    // The canvas a new tab draws in, wired to the tools like every other.
    std::shared_ptr<UltraCanvasVectorCanvas> CreateTabCanvas();
    void WireCanvas(UltraCanvasVectorCanvas* c);
    // Leaves the active tab (its state stored back) and makes `index` the
    // active one: the window's members, the tool context and the panels
    // follow it.
    void SwitchToTab(int index);
    // Stores the window's copies of the active drawing's state in its tab.
    void StoreActiveTab();
    // Closes tab `index`, asking first when it has unsaved changes; the last
    // tab closed leaves a new drawing in its place.
    void RequestCloseTab(int index);
    void RemoveDrawingTab(int index);
    // The active tab holds a new drawing nobody has touched: Open replaces
    // it instead of adding a tab beside it.
    bool ActiveTabIsPristine() const;
    bool TabModified(int index) const;
    int UnsavedDrawingCount() const;
    std::string TabTitle(int index) const;
    void UpdateTabTitle(int index);
    void CmdCloseTab();
    void CmdNextTab(int direction);

    // ----- pages: the active drawing's (the page manager) -----
    // A page with its own selection and history, its notifications going to
    // the window while it is the one shown.
    std::unique_ptr<ArtDrawingPage> MakePage(std::shared_ptr<VectorStorage::VectorDocument> doc);
    // The active drawing's pages, and which one is edited.
    std::vector<std::unique_ptr<ArtDrawingPage>>& Pages();
    int PageCount() const;
    int ActivePageIndex() const;
    // Stores the window's copies of the active page's state in it.
    void StoreActivePage();
    // Makes page `index` of the active drawing the one edited: the canvas,
    // the tools, the layers and the panels follow it.
    void ShowPage(int index);
    // The active drawing's pages become `docs` (Open, New): the first shown.
    void SetPages(std::vector<std::shared_ptr<VectorStorage::VectorDocument>> docs, const std::string& path);
    // The page manager: a column beside the canvas with New page /
    // Duplicate / Delete / Help over the pages' thumbnails.
    void BuildPageManager();
    // A right-hand card that folds to its title, remembered under `name`.
    void MakeFoldable(const std::shared_ptr<UltraCanvasGroupBox>& card, const std::string& name);
    void RebuildPageManager();
    // The active page's thumbnail drawn again (after an edit).
    void ScrollPageIntoView(int index);
    void RefreshActiveThumbnail();
    // ----- the drawing's undo list (ArtPageStep) -----
    // A page's history made a step of its own (or joined one to the last).
    void NoteEdit(ArtDrawingPage* page, bool joined);
    // A change to the pages, made and put on the list (Redo's list emptied).
    void DoPageStep(ArtPageStep step);
    // Makes (forward) or takes back a page change; the page it is about shown.
    void ApplyPageStep(ArtPageStep& step, bool forward);
    // The step Undo / Redo would take, or none; edits a page's history no
    // longer holds (it keeps a budget) are dropped on the way.
    ArtPageStep* NextUndoStep();
    ArtPageStep* NextRedoStep();
    bool CanUndoStep() { return NextUndoStep() != nullptr; }
    bool CanRedoStep() { return NextRedoStep() != nullptr; }
    std::string StepLabel(const ArtPageStep& step, bool undo) const;
    void UndoStep();
    void RedoStep();
    int IndexOfPage(const ArtDrawingPage* page) const;
    // The recorder, while it is the active drawing it records.
    ArtCreatorScriptRecorder* ActiveRecorder() const;
    // The page list changed: `show` is shown (the canvas rebound when it is
    // not the page edited), the page manager rebuilt.
    void AfterPagesChanged(ArtDrawingPage* show);
    // A page dragged in the Pages card: the place it would go marked, and
    // moved there when let go (an undoable step).
    int PageDropSlot(const Point2Di& pointerWindow) const;
    void OnPageDrag(int from, const Point2Di& pointerWindow);
    void OnPageDrop(int from, const Point2Di& pointerWindow);
    void MovePage(int from, int to);

    void CmdPageNew();
    void CmdPageDuplicate();
    void CmdPageDelete();
    void CmdPageMove(int direction);
    void CmdPageRename(int index);
    void CmdPageStep(int direction);
    void CmdPagesHelp();
    void CmdTogglePageManager();
    // The pages as the writers take them.
    std::vector<const VectorStorage::VectorDocument*> PageDocuments() const;

    // ----- construction -----
    void BuildMenuBar();
    void BuildToolbar();
    void BuildTransformBar();
    void BuildToolPalette();
    void BuildRightPanel();
    // The colour picker's design and open / folded channels, into the
    // settings file: the next window opens it the way it was left.
    void RememberColourPicker();
    void BuildStatusBar();
    void StyleZoomBar();   // the zoom buttons in the look in force, on the status bar's ground
    void InstallShortcuts();
    // The app's icons come in three sizes, each drawn on its own pixel grid
    // so its lines land on whole pixels at the size it is shown at:
    // media/icons/artcreator/ (24 px: toolbar and panel buttons), .../28/
    // (the tool palette) and .../16/ (the menus).
    std::string IconPath(const std::string& file) const;
    std::string ToolIconPath(const std::string& file) const;
    std::string MenuIconPath(const std::string& file) const;
    // The framework's shared line icons (media/icons/menu/, 24 px): the
    // toolbar's New, Open, Save, Undo, Redo and zoom buttons.
    std::string SharedIconPath(const std::string& file) const;

    // ----- commands (ArtCreatorCommands.cpp) -----
    // Every command once, in this window's registry: the menu bar, the
    // toolbar, the palette and the keyboard are all built from it, so a
    // label, an icon, a shortcut or a state is written in one place.
    void RegisterCommands();
    // The program's arrangements - what Reset in the editor returns to.
    static MenuLayoutSet DefaultMenuLayout();
    static ToolbarLayout DefaultToolbarLayout();
    static ToolbarLayout DefaultPaletteLayout();
    // A command icon's file at `pixels`: the app's set drawn for that size,
    // else the shared one, else the nearest size there is.
    std::string ResolveCommandIcon(const std::string& name, int pixels) const;
    // The user's arrangement: the menus in menus.txt and the toolbars in
    // settings.json, both in ArtCreator's settings folder.
    void LoadLayouts();
    void SaveLayouts();
    void ApplyMenuLayout();
    void ApplyToolbarLayout();
    // Flat buttons with rounded corners, their icons in the ink of a dark look.
    static void StyleBarButtons(UltraCanvasToolbar& bar);
    void ApplyPaletteLayout();
    // The menu, the toolbar and the palette follow the commands' state
    // (Undo with its step, what needs a selection, the active tool).
    void RefreshCommandStates();
    // The editor for the menus and both toolbars, in a window of its own;
    // `selectNode` picks what it opens on ("t0" the toolbar, "t1" the palette).
    void OpenCustomise(const std::string& selectNode = std::string());
    // A key press to the command whose shortcut it is; false for none.
    bool RunShortcut(const UCEvent& e);

    // ----- document -----
    // In a new tab, or in the active one when `inNewTab` is false.
    void NewDrawing(const ArtCreatorPageResult& page, bool inNewTab = true);
    void SetDocument(std::shared_ptr<VectorStorage::VectorDocument> doc, const std::string& path);
    // In a new tab - or in the active one when it holds an untouched new
    // drawing. False, after saying why, when the file cannot be read.
    bool OpenFile(const std::string& path);
    // Saves through UltraCanvasFileLoader::SaveVectorDocument: a vector type
    // through its writer, a bitmap one with the page drawn at `size`
    // (IsOriginal: the page at 96 DPI). False, after saying why, on failure.
    // `asCopy`: an export - the file is written, the drawing stays the file it was.
    bool SaveToPath(const std::string& path, const FileSaveImageSize& size = FileSaveImageSize(), bool asCopy = false);
    void ShowDialog(const std::shared_ptr<UltraCanvasWindow>& dialog);
    void ConfirmDiscard(const std::string& question, const std::function<void()>& proceed);
    void OnDocumentChanged();
    void RefreshDrawing();      // everything that shows the drawing
    void OnSelectionChanged();
    void UpdateTitle();
    void UpdateStatus();
    void UpdateUndoButtons();
    std::shared_ptr<VectorStorage::VectorLayer> ActiveLayer() const;
    void SetActiveLayer(int index);

    // ----- commands -----
    void CmdNew();
    void CmdNewWindow();
    void CmdOpen();
    void CmdSave();
    void CmdSaveAs();
    void CmdExport();
    void CmdDocumentSetup();
    void CmdUndo();
    void CmdRedo();
    void CmdCut();
    void CmdCopy();
    void CmdPaste();
    // ----- the system clipboard (copy and paste with other programs) -----
    void PutPictureOnSystemClipboard(const std::vector<std::shared_ptr<VectorStorage::VectorElement>>& elements);
    bool PasteFromSystemClipboard();
    void PasteCopiedElements();
    bool PlacePicture(std::vector<uint8_t> bytes, std::string mimeType, const std::string& what);
    bool PlaceDrawingFile(const std::string& path, std::optional<Point2Dd> centre = std::nullopt);

    // ----- pictures -----
    // A picture's bytes as the drawing keeps them: PNG, JPEG, GIF and WebP
    // as they are, anything else made PNG first (so a saved SVG carries a
    // picture every reader shows); false when it does not decode.
    bool PreparePicture(std::vector<uint8_t> bytes, std::string mimeType, const std::string& name, ArtPicture& out);
    // A picture file read through the FileLoader; reports what went wrong
    // unless `quiet`.
    bool LoadPictureFile(const std::string& path, ArtPicture& out, bool quiet = false);
    // The picture as an image object at a pixel a point (shrunk to the page
    // when larger), centred on `centre` or the page.
    bool PlacePictureAt(const ArtPicture& picture, std::optional<Point2Dd> centre, const std::string& label);
    // Files dropped on the canvas: pictures go into the drawing where they
    // were dropped (onto a shape with the Fill tool, they fill it), drawings
    // open in tabs of their own.
    void OnFilesDropped(const std::vector<std::string>& files, const Point2Dd& at);
    // A picture file chosen in the open dialog.
    void ChoosePicture(std::function<void(const ArtPicture&)> done);
    // The one selected image object, or null.
    std::shared_ptr<VectorStorage::VectorImage> SelectedPicture() const;
    // The bytes and MIME type of an image object's picture.
    static bool PictureBytesOf(const VectorStorage::VectorImage& image, std::vector<uint8_t>& bytes, std::string& mimeType);
    static std::vector<std::string> PictureExtensions();
    void CmdImport();
    void CmdFillWithPicture();
    void CmdReplacePicture();
    void CmdSavePicture();
    // Traces the selected picture into shapes (the Vectorizer plug-in), in
    // colour or in black and white, placed over it.
    void CmdTraceBitmap(bool blackAndWhite);
    // The selection drawn into one picture at `dpi` (72 is a pixel a point),
    // which takes its place.
    void CmdConvertToBitmap(double dpi);
    // Bitmap > Picture Effects: the effects dialog over the selected
    // pictures, shown on them while it is open, one undo step on Apply.
    void CmdPictureEffects();
    // Bitmap > Crop Picture to Shape: the selected picture cut to the
    // selected shape's outline, at the picture's own resolution; the shape
    // goes.
    void CmdCropPictureToShape();
    bool CanCropPicture() const;
    std::vector<std::shared_ptr<VectorStorage::VectorImage>> SelectedPictures() const;
    // The open effects dialog (one at a time).
    std::shared_ptr<UltraCanvasWindow> effectsDialog;
    // Script > Script Editor and Run Script (ArtCreatorScript.cpp).
    void CmdScriptEditor();
    void CmdRunScriptFile();
    void CmdScriptPermissions();
    void CmdStopRecording();
    void ShowRecorded(const std::string& script);
    void UpdateRecordingStatus();
    // The recording ends when `tab`, the drawing it follows, closes or gets
    // another document.
    void EndRecordingOf(const DrawingTab* tab);
    std::shared_ptr<ArtCreatorScriptRecorder> recorder;     // while recording
    // A command as its menu item runs it: what the panels' buttons press.
    void RunCommand(const std::string& id);
    std::shared_ptr<UltraCanvasScriptWindow> scriptWindow;
    bool scriptRunning = false;     // what shows the drawing waits for its end
    int lastStepId = 0;             // of the undo lists (ArtPageStep::id)
    bool CanTraceBitmap() const;
    // Picture sizes in pixels for the status bar, by image object.
    std::map<const VectorStorage::VectorImage*, std::pair<size_t, Size2Di>> pictureSizes;
    void PlaceElement(const std::shared_ptr<VectorStorage::VectorElement>& element, const std::string& label,
                      const std::function<void()>& alongside = {});
    void CmdDuplicate();
    void CmdDelete();
    void CmdSelectAll();
    void CmdSelectNone();
    void CmdReorder(VectorEdit::ZOrderMove move);
    void CmdGroup();
    void CmdUngroup();
    void CmdMirror(bool horizontal);
    void CmdAlign(VectorEdit::AlignMode mode);
    void CmdCentreOnPage();
    void CmdDistribute(VectorEdit::DistributeMode mode);
    void CmdConvertToPath();
    void CmdCombine(VectorEdit::CombineOp op);
    void CmdApplyClipView();
    void CmdRemoveContainer();
    void CmdRemoveFill();
    void CmdRemoveLine();
    void CmdLineWidth(float width);
    // The width for new lines and for the selected elements; `merge` puts it
    // into the last width change's undo step. The width fields are brought
    // up to date where they stand, never rebuilt: one may be typed in.
    void SetLineWidth(float width, bool merge);
    // `pixels` icon pixels in icon mode, 96 DPI pixels (0.75 pt) otherwise.
    void CmdLineWidthPixels(int pixels);
    void CmdLayerAdd();
    void CmdLayerDelete();
    void CmdLayerMove(int delta);
    void CmdLayerToggle(bool visible);
    void CmdAbout();
    void CmdQuit();

    // ----- transform bar -----
    // The selection's position, size, scale, rotation and shear, under the
    // toolbar. X / Y are the reference point's place on the page and every
    // change keeps that point where it is. One object shows its own rotation
    // and shear; several show 0 and turn by what is typed. Lengths are in
    // the page's unit, or icon pixels in icon mode. `merge` folds the change
    // into the undo step before it: the steps of one held arrow are one.
    void RefreshTransformBar();
    void TransformUnit(double& pointsPerUnit, std::string& symbol) const;
    Point2Dd TransformPivot() const;
    // The rotation (counter-clockwise) and shear (top to the right) of one
    // selected object in degrees; 0, 0 for several.
    void SelectionAngles(double& rotation, double& shear) const;
    void ApplyPosition(bool horizontal, double value, bool merge = false);
    void ApplySize(bool horizontal, double value, bool merge = false);
    void ApplyScalePercent(bool horizontal, double percent, bool merge = false);
    void ApplyRotation(double degrees, bool merge = false);
    void ApplyShear(double degrees, bool merge = false);
    // The rotation centre group at the bar's right end, shown while the
    // Selector's Rotate handles are: its fields read the centre on the page
    // or from the middle of the selection (settings.centreRelative).
    void ShowCentreGroup();
    void ShowCentreMode();
    void ApplyCentre(bool horizontal, double value);
    bool RotateHandlesShown() const;
    // What typed rotation and shear turn about: the rotation centre while
    // the Rotate handles show, else the reference point.
    Point2Dd TurnPivot() const;

    // ----- icon mode -----
    // An icon is drawn for the size it is shown at (16 to 256 px). Icon mode
    // lays a grid of that many pixels across the page, snaps the pointer to
    // it - onto pixel centres for a line an odd number of pixels wide, onto
    // pixel edges otherwise - and shows the page drawn at that size with the
    // pixels it leaves soft (ArtCreatorIcon.h). Off is 0.
    void CmdNewIcon(int pixels);
    void CmdSnapToPixels();
    void SetIconSize(int pixels);
    // The width of one icon pixel in document units; 0 when icon mode is off.
    double IconPixel() const;
    int IconRasterHeight() const;
    // Whether the pointer should go to pixel centres for what the active
    // tool does: a new line of an odd number of pixels, or a selection whose
    // first line is one.
    bool IconCentred() const;
    VectorPointerEvent IconEvent(const VectorPointerEvent& e) const;
    void BuildIconPanel();
    void LayoutIconPanel();
    void RefreshIconPreview();
    void DrawIconOverlay(IRenderContext* ctx, const VectorViewTransform& view);

    // ----- tools and panels -----
    void SelectTool(ArtToolId id);
    ArtTool* ActiveTool() const;
    // Display quality from the toolbar slider: 0 outlines, 1 fills and
    // lines, 2 antialiased (VectorDisplayQuality).
    void SetDisplayQuality(int level);
    static std::string DisplayQualityName(VectorDisplayQuality quality);
    void RebuildToolOptions();
    // ----- the look -----
    // Every colour ArtCreator chose itself, in the look in force (ArtLook):
    // the window ground, the bars, the toolbar and palette buttons, the
    // right panel and its cards, the colour picker, the option panels. The
    // framework's elements follow the theme by themselves; the drawing's
    // page stays white. Run at start and on every theme change.
    void ApplyLook();
    // View > Look: the application's theme policy from settings.look.
    void ApplyLookChoice();
    // Edit > Settings: the settings window, Display > Tab style.
    void CmdSettings();
    void CloseSettings();
    // The drawings' tab strip in the design settings.tabDesign, in the
    // colours of the look in force.
    void StyleTabStrip();
    // The design in this window: its settings, its strip and, when it is
    // open, its settings window. Writes no file.
    void SetTabDesign(TabDesign design);
    std::shared_ptr<SettingsPageKit::UltraCanvasSettingsWindow> settingsWindow;
    std::weak_ptr<UltraCanvasGalleryPicker> tabDesigns;   // the gallery on its page
    int themeHandler = 0;   // UltraCanvasTheme::AddChangeHandler's id
    // Shows the cards that belong to the active tool and hides the rest:
    // Tool Options when the tool has any, Gradient with the Fill tool, Line with
    // the tools that draw lines, and with the Selector or Shape Editor while
    // a line (an open stroke) is selected.
    void UpdateToolCards();
    void ShowOptionArrows();
    void RelayoutOptionBar(bool fromStart);
    void RebuildLayerPanel();
    void RebuildLinePanel();
    void RefreshLineWidthPreviews();
    void SyncColourPanelFromSelection();
    void SyncLinePanelFromSelection();
    // Applies the options' line gallery (arrowheads, profile, brush) to the
    // selection's strokes.
    void ApplyLineGallery(const std::string& label);
    void ApplyFillColour(const Color& c, bool commit);
    // While the mouse is down in the colour picker or on the gradient ramp the
    // drawing shows the colour under it, outside the undo history: what the
    // shapes looked like before is kept, and the undo step begins there.
    struct LooksBefore { VectorStorage::VectorStyle style; std::vector<std::optional<Color>> words; };
    std::map<std::string, LooksBefore> beforePreview;       // by the shape's Id
    void KeepLooksBeforePreview();
    void RestoreLooksBeforePreview();
    void ApplyLineColour(const Color& c, bool commit);
    void ApplyRamp(bool commit);

    // ----- typing text on the page -----
    // A text is typed into an UltraCanvasRichTextEdit lying over the canvas
    // where the text lies, at the canvas's zoom, in the text's font and
    // fill colour on a transparent ground - so what is typed looks as the
    // drawing will show it. Enter starts a new line (a paragraph of the
    // editor is a line of the text); bold, italic, font and size set on part
    // of it (the editor's own keys, Ctrl+B / Ctrl+I) become spans of their
    // own. The text being edited is left out of the drawing meanwhile, and
    // the edit goes into the document as one undo step when it is
    // committed: Escape, Ctrl+Enter, a click outside, another tool or any
    // command that changes the drawing.
    struct TextEditSession {
        std::string elementId;                               // the text edited; empty for a new one
        std::shared_ptr<VectorStorage::VectorText> model;    // its position, styles and colour
        std::shared_ptr<UCRichDocument> startWords;          // what the editor opened with
        VectorStorage::Matrix3x3 toDocument;                 // the text's own space to the page's
        bool fillChanged = false;                            // a colour was picked while typing
        Rect2Dd viewRect;                                    // the editor, in the canvas's view coordinates
        bool arming = false;                                 // an empty line is being armed
    };
    // Starts typing: into `text` when given, else a new text whose first
    // baseline starts at the document point.
    void BeginTextEdit(const Point2Dd& docPoint, const std::shared_ptr<VectorStorage::VectorText>& text);
    // Puts what was typed into the document and closes the editor. A new
    // text left empty adds nothing; an edited text emptied is deleted.
    void CommitTextEdit();
    // Closes the editor without touching the document (it is being replaced).
    void DropTextEdit();
    bool IsEditingText() const { return textSession != nullptr; }
    // Keeps the editor on the text as the view zooms and pans, and as wide
    // and tall as what is typed.
    void PlaceTextEditor();
    // The editor's look for the session's text: its base font at the
    // engine's points, its colour, no frame, padding or paragraph gaps.
    RichTextEditStyle TextEditorStyle() const;
    // A dashed frame round the words being typed, over the canvas.
    void DrawTextEditFrame(IRenderContext* ctx);
    // The text bar (the framework's UltraCanvasTextFormatBar), in the
    // transform bar's place while the Text tool is active: Font (the
    // drawing's fonts, the recent ones and every installed family, each
    // shown in itself, with the styles beyond bold and italic), Size, Bold, Italic, Underline,
    // Strikethrough, Align left / centre / right, Line spacing and Letter
    // spacing. While a text is typed, the character attributes (font, size,
    // bold, italic, underline, strikethrough) go to the selected words - or,
    // with none selected, to the whole text - and the others to the whole
    // text; with no text being typed, everything goes to the selected texts
    // as one undo step. Each choice is also what the next new text starts
    // in.
    void BuildTextBar();
    // Shows the text bar or the transform bar, for the active tool.
    void ShowTextBar(bool show);
    // The bar shows the attributes at the caret (or of the selected words)
    // of the text being typed, else of the first selected text, else the
    // ones a new text starts in.
    void SyncTextBar();
    // The fonts the drawing's texts use - the one being typed, every text
    // on every layer, its words' own - for the font list's "In this
    // document".
    std::vector<std::string> DocumentFonts() const;
    // An attribute of the bar changed ("font", "size", "bold", "italic",
    // "underline", "strike", "align", "line-spacing", "letter-spacing").
    void ApplyTextAttribute(const std::string& attribute);
    // The editor's paragraphs set as the text will be: each line exactly
    // the text's line spacing apart, aligned as its anchor says.
    void StampEditorParagraphs();
    // Re-selects elements by Id after a history edit replaced them.
    void Reselect(const std::vector<std::string>& ids);

    // ----- members -----
    // The window's commands; declared first, so it outlives everything
    // built from it.
    UltraCanvasCommandRegistry                  commands;
    MenuLayoutSet                               menuLayout;
    std::shared_ptr<ToolbarLayout>              toolbarLayout;
    std::shared_ptr<ToolbarLayout>              paletteLayout;
    std::shared_ptr<UltraCanvasWindowBase>      customiseWindow;
    std::shared_ptr<UltraCanvasWindow>          window;
    std::shared_ptr<UltraCanvasMenu>            menuBar;
    std::shared_ptr<UltraCanvasToolbar>         toolbar;
    std::shared_ptr<UltraCanvasContainer>       body;
    std::shared_ptr<UltraCanvasToolbar>         palette;
    std::shared_ptr<UltraCanvasTabbedContainer> tabStrip;     // the drawings' tabs, over the canvas
    std::shared_ptr<UltraCanvasContainer>       pages;        // the tabs' canvases (one shows)
    std::vector<std::unique_ptr<DrawingTab>>    drawings;     // in tab order
    int activeDrawing = -1;
    bool closingTab = false;                                  // RemoveTab asks onTabClose itself
    bool toolIdle = false;                                    // deactivated on the tab left
    std::shared_ptr<UltraCanvasVectorCanvas>    canvas;       // the active tab's
    std::shared_ptr<UltraCanvasContainer>       rightPanel;
    std::shared_ptr<UltraCanvasGroupBox>        pageManager;   // the Pages card in the right-hand panel
    std::shared_ptr<UltraCanvasContainer>       pageThumbs;    // its thumbnails, two to a row
    float                                       pageThumbWidth = 128.0f;
    std::vector<std::shared_ptr<ArtPageThumbnail>> thumbnails; // the active drawing's, in page order
    std::shared_ptr<UltraCanvasColorPicker>     colorPicker;
    ArtCreatorSettings                          settings;
    std::shared_ptr<UltraCanvasColorPaletteManager> palettes;   // the palette rows under the picker
    std::shared_ptr<UltraCanvasGradientEditor>  ramp;
    // The right panel's cards (SectionCard group boxes, as UltraPaint's).
    // The option bar's groups (transformBar holds them): the options of the
    // tool in use, and a line's
    std::shared_ptr<ArtOptionBar>               optionsPanel;
    std::shared_ptr<UltraCanvasGroupBox>        fillPanel;
    std::shared_ptr<ArtOptionBar>               linePanel;
    std::shared_ptr<UltraCanvasGroupBox>        layersPanel;
    std::shared_ptr<UltraCanvasContainer>       layerRows;
    std::shared_ptr<UltraCanvasContainer>       statusBar;
    std::shared_ptr<UltraCanvasToolbar>         zoomBar;      // the zoom buttons, at the status bar's right end
    std::shared_ptr<UltraCanvasLabel>           statusPos, statusZoom, statusPage, statusSelection, statusHint;
    std::shared_ptr<UltraCanvasLabel>           statusRecording;    // "Recording: 3 steps", and its Stop button
    std::shared_ptr<UltraCanvasButton>          stopRecording;
    std::shared_ptr<UltraCanvasSlider>          qualitySlider;
    std::shared_ptr<UltraCanvasLabel>           qualityLabel;
    std::shared_ptr<UltraCanvasContainer>       transformBar;     // the option bar
    std::shared_ptr<UltraCanvasContainer>       transformGroup;   // the Selector's place, size and angles
    std::shared_ptr<UltraCanvasContainer>       optionsDivider, lineDivider;
    std::shared_ptr<ArtOptionStrip>             optionStrip;      // the groups, scrolled where wider than the bar
    std::shared_ptr<UltraCanvasButton>          optionsBack, optionsOn;   // the arrows at its ends
    std::shared_ptr<UltraCanvasReferencePointPicker> referencePicker;
    std::shared_ptr<UltraCanvasSpinner>         posXBox, posYBox, sizeWBox, sizeHBox, scaleWBox, scaleHBox;
    std::shared_ptr<UltraCanvasSpinner>         rotationBox, shearBox;
    std::shared_ptr<UltraCanvasButton>          ratioLockButton;
    std::vector<std::shared_ptr<UltraCanvasImageElement>> transformIcons;   // the rotation and shear marks
    std::shared_ptr<UltraCanvasContainer>       centreGroup;
    std::shared_ptr<UltraCanvasButton>          centreModeButton;
    std::shared_ptr<UltraCanvasLabel>           centreXCaption, centreYCaption;
    std::shared_ptr<UltraCanvasSpinner>         centreXBox, centreYBox;
    std::shared_ptr<UltraCanvasReferencePointPicker> centrePicker;
    std::shared_ptr<UltraCanvasGroupBox>        iconPanel;
    std::shared_ptr<UltraCanvasDropdown>        iconSizeBox;
    std::shared_ptr<ArtIconPreview>             iconPreview;
    std::shared_ptr<UltraCanvasLabel>           iconCaption;

    std::shared_ptr<VectorStorage::VectorDocument> document;
    // The active tab's drawing, selection and history (DrawingTab).
    std::shared_ptr<VectorEdit::VectorSelection>   selection;
    VectorEdit::VectorHistory*                     history = nullptr;
    VectorEdit::VectorHistory                      noHistory;   // `history` before the first tab
    std::string documentPath;
    bool modified = false;
    int activeLayerIndex = 0;

    std::vector<std::unique_ptr<ArtTool>> tools;
    ArtToolOptions toolOptions;
    ArtToolContext toolContext;
    ArtToolId activeTool = ArtToolId::Selector;
    Color fillColour = Color(60, 120, 220, 255);
    Color lineColour = Color(30, 30, 40, 255);
    bool syncingColours = false;
    bool settingLineWidth = false;      // SetLineWidth is at it: the line's cells are not rebuilt
    bool syncingTransform = false;
    // The change being applied is a step of a spinner's arrows, keys or
    // wheel; and a run of such steps is open (one undo step so far).
    bool transformStepping = false;
    bool transformRunOpen = false;
    // The selection the bar last showed: while it stays the same the
    // rotation field counts on past 180 deg instead of jumping to -180.
    std::vector<std::string> transformBarIds;
    bool lockAspectRatio = true;
    ArtCreatorPageResult lastPage;
    int iconSize = 0;
    bool iconGrid = true, iconSnap = true, iconMarkSoft = true;
    VectorGridSpec gridBeforeIcon;
    VectorSnapOptions snapBeforeIcon;
    std::shared_ptr<const ArtIconRaster> iconRaster;
    std::unique_ptr<TextEditSession>            textSession;
    std::shared_ptr<UltraCanvasContainer>       textEditorHost;   // over the canvas while typing
    std::shared_ptr<UltraCanvasRichTextEdit>    textEditor;
    // Measures text as the drawing's renderer does (baselines, line boxes,
    // widths), so the editor sits where the text will.
    std::unique_ptr<IRenderContext>             textMeasure;
    std::shared_ptr<UltraCanvasTextFormatBar>   textBar;          // the framework's text bar

    // in-app clipboard: clones of the copied elements
    std::vector<std::shared_ptr<VectorStorage::VectorElement>> clipboard;
    int pasteCount = 0;
    // the picture of them the last copy put on the system clipboard: while
    // the clipboard still holds exactly these bytes, a paste is this
    // window's own copy and comes back as the objects themselves
    std::vector<uint8_t> clipboardPng;

    double pointerX = 0, pointerY = 0;
    bool pointerInside = false;
};

} // namespace UltraCanvas

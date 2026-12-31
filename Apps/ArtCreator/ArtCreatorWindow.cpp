// Apps/ArtCreator/ArtCreatorWindow.cpp
// ArtCreator main window: menus, toolbars, palette, canvas, panels, status
// bar, shortcuts, file open / save through the Vector plugin's converters,
// and every command; the drawings' tabs (one canvas each) and their pages
// (a selection and history each).
// Version: 1.30.1 - the corners are the theme's
// Version: 1.30.0 - GetActiveDocument: the drawing shown, for an extension (ArtCreatorExtension.h)
// Version: 1.29.0 - the drawings' tabs in one of the framework's designs (UltraCanvasTabDesign), chosen in
//                  Edit > Settings > Display > Tab style; the open one was hard to tell
// Version: 1.28.0 - the zoom buttons sit at the status bar's right end, the zoom between them (zoomBar),
//                  no longer on the toolbar
// Version: 1.27.0 - a recording follows the drawing and shows in the status bar; Undo of a colour
//                  dragged in the picker or on the ramp gives back the looks from before the drag; all
//                  a script did is undone in one, and a page step is on its list before the pages
//                  change (the steps made on the page were lost while it was out)
// Version: 1.26.0 - one undo list per drawing: adding, deleting (no longer asked first), moving and
//                  renaming a page are undone and redone with the edits, in the order made, the
//                  page concerned shown; a page is dragged to its place in the Pages card
// Version: 1.25.0 - RefreshDrawing; while a script runs, what shows the drawing waits for its end
// Version: 1.24.0 - Export's settings after the system's save window are FileLoader's own step
//                  (UltraCanvasFileLoader::SaveFileDialog), no longer this window's
// Version: 1.23.0 - Export's settings show a preview of the file, the drawing drawn at the size chosen
// Version: 1.22.0 - SetLineWidth: one way to change the line width, for every tool's width field and the
//                  Line width commands; it reaches the selection as it is typed, and leaves the line's
//                  option cells standing (they were rebuilt under a held arrow or a typed number)
// Version: 1.21.0 - the page manager is a card in the right-hand panel (Pages, under Layers, two pages
//                  to a row), and every card there folds to its title, remembered (panels.folded)
// Version: 1.20.2 - a click that selects (the Selector's cancelled edit) no longer marks the drawing
//                  changed
// Version: 1.20.1 - the status bar's page box ("Page 3 of 12", after the zoom); Page Up / Page Down step
//                  through the pages
// Version: 1.20.0 - pages and the page manager: a drawing holds pages (MakePage, ShowPage, SetPages), a
//                  column of thumbnails with New page / Duplicate / Delete / Help..., the Page menu's
//                  commands; Open reads every page (LoadVectorPages: XAR, PDF, DOCX, ODT, DOC) and Save
//                  keeps every page in XAR and PDF, the page shown as a copy in a format with one page
// Version: 1.19.0 - Open and Save As take their file types from FileLoader alone (no list kept here);
//                  Export asks a bitmap type's size and settings after the system's save window, puts
//                  the proposed name's type first, and writes a copy: the drawing stays its own file
// Version: 1.18.1 - the transform fields' lock, rotation centre button and rotation / shear marks take
//                  the look: they stayed light-styled, their dark icons unseen on a dark bar
// Version: 1.18.0 - the line's options as samples of the line (picture lists) with a style of dashes
//                  among them; a line's width set here keeps its dashes' proportions
// Version: 1.17.0 - the option bar: the bar under the toolbar shows the options of the tool in use and
//                  nothing else - the Selector's transform fields with its handles, arrange and align
//                  buttons, every other tool's own cells, a line's options after them - in a strip
//                  that scrolls where they are wider than the window; no Tool Options or Line card
// Version: 1.16.0 - the line width rows follow the zoom and the line colour (RefreshLineWidthPreviews);
//                  the Crop tool hides the selection frame; a cropped picture is "1 cropped picture";
//                  the transform fields keep their 11 pt through a theme change (SetFontSize)
// Version: 1.15.1 - a text typed on the page keeps its lines' baselines a line spacing apart, as the
//                  drawing does: a line of a larger font, or of two fonts, no longer lower
// Version: 1.15.0 - ObjectCountOf (a host asks whether a file it handed over was read)
// Version: 1.14.0 - the text bar's font list (the framework's font picker): the drawing's fonts
//                  under "In this document", the recent fonts kept in the settings
//                  (text.recentfonts)
// Version: 1.13.0 - several drawings per window, in tabs over the canvas (BuildTabs,
//                  AddDrawingTab, SwitchToTab): New, Open, a drop, the command line and a
//                  second start add a tab, Open takes an untouched new drawing's place and
//                  brings a drawing open already forward; Close Tab asks for an unsaved
//                  drawing, closing the window or quitting asks once for all of them
// Version: 1.12.0 - selected words of a text being typed take a letter spacing and a colour of
//                  their own (the fill colour, picked while words are selected), as they took
//                  a font, size and style; the drawing keeps both per span. A size typed into
//                  the text bar (or a font looked up by its letters) no longer runs the
//                  window's shortcuts - Ctrl+A finished the text, and the size went to all of it
// Version: 1.11.0 - text is typed on the page (an UltraCanvasRichTextEdit over the canvas, at its
//                  zoom, in the text's font, colour, alignment and spacing) and edited where it
//                  lies; the text bar - font, size, bold, italic, underline, strikethrough,
//                  alignment, line and letter spacing - in the transform bar's place with the
//                  Text tool; the Text dialog is gone
// Version: 1.10.1 - Convert to Editable Shapes is Ctrl+Shift+C: the menu showed Ctrl+Shift+S,
//                  which is Save As
// Version: 1.10.0 - the right panel's sections are SectionCard group boxes on the
//                  section page, as UltraPaint's, with a smaller caption; Tool Options,
//                  Gradient (was Fill) and Line show only while their tool is active; the transform
//                  bar's ratio lock holds for the selector's handles, its percentage
//                  fields have no arrows and every field steps by 1; the Line card also
//                  with the Selector or Shape Editor while a line is selected
// Version: 1.9.0 - the colour picker opens with the design and channels it was left with
//                 (ArtCreatorSettings: picker.design, picker.channels in config.ini)
// Version: 1.8.2 - the colour picker offers its design list, folds its channels and is
//                 as tall as its content (SetAutoHeight)
// Version: 1.8.1 - the colour picker in the framework's light style (ColorPickerStyle::Light)
// Version: 1.8.0 - icon mode: File > New Icon (16 to 256 px), an Icon panel with the
//                 icon size, a pixel grid, pointer snapping that puts lines of odd
//                 pixel widths on pixel centres, Arrange > Snap to Pixels, the page
//                 drawn at the icon's size with its soft pixels, marked on the canvas
//                 too; Export writes the icon at its size; Object > line widths in
//                 pixels (1 to 4 px: icon pixels in icon mode); the tool palette in
//                 groups with fold-out bars, as UltraPaint's
// Version: 1.7.0 - BringForward: restores and raises the window
// Version: 1.6.0 - Export offers FileLoader's types (AddVectorDocumentSaveTypes):
//                 every vector writer and every bitmap type this build writes -
//                 PNG, JPEG, WebP, AVIF, HEIC, TIFF, GIF, QOI, ICO ... - and
//                 saves through UltraCanvasFileLoader::SaveVectorDocument, a
//                 bitmap drawn at the size the Settings give, sharp at any
// Version: 1.5.0 - icons redrawn on pixel grids, in three sets: the palette's tools at
//                 28 px (media/icons/artcreator/28) in 36 px buttons, the toolbar and
//                 panel icons on a 24 px grid (toolbars draw them at 24 px now),
//                 and a 16 px set for every menu entry (media/icons/artcreator/16);
//                 flat palette and toolbar buttons, as UltraPaint's
// Version: 1.4.0 - flat one-tone icons throughout: the menu set's for the file
//                 and edit commands (was the black Texter set), and an icon on
//                 most menu items
// Version: 1.3.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "ArtCreatorWindow.h"
#include "ArtCreatorPictureEffects.h"
#include "ArtCreatorScriptRecorder.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasClipboardDib.h"   // ClipboardDib::EncodePng
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasGalleryPicker.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasTextUtils.h"      // Base64Encode
#include "UltraCanvasVectorRaster.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasTextFormatBar.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"
#if defined(ULTRACANVAS_HAS_VECTORIZER_PLUGIN) && defined(ULTRACANVAS_HAS_VECTOR_PLUGIN)
#include "UltraCanvasVectorizerPlugin.h"   // Trace Bitmap
#include "UltraCanvasVectorConverter.h"    // SVGConverter: the trace read as shapes
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iterator>
#include <map>
#include <utility>
#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#endif

// ARTCREATOR_VERSION comes from the build alone: CMake reads the first
// line of Docs/ArtCreator/CHANGELOG.md (cmake/UltraCanvasVersion.cmake)
// and passes it as a compile definition. No fallback here, so a build
// that lost it fails instead of reporting a wrong number.
#ifndef ARTCREATOR_VERSION
#error "ARTCREATOR_VERSION is not defined: build ArtCreator through the top-level CMakeLists.txt"
#endif

namespace fs = std::filesystem;

namespace UltraCanvas {

using namespace VectorStorage;
using namespace VectorEdit;

namespace {
    constexpr float kMenuHeight = 28.0f;
    constexpr float kToolbarHeight = 38.0f;
    constexpr float kPaletteWidth = 48.0f;
    constexpr float kToolIcon = 28.0f;     // the palette's icons (its buttons: ArtCreatorCommands.cpp)
    constexpr float kRightWidth = 300.0f;
    constexpr float kRightInner = 268.0f;   // what is visible next to the scrollbar, less its gap
    constexpr float kStatusHeight = 28.0f;      // room for the zoom buttons
    constexpr float kZoomLabelWidth = 66.0f;    // "25600 %"
    const Size2Df kZoomButtonSize(28.0f, 24.0f);
    constexpr float kPanelGap = 8.0f;       // between the cards, and around them

    std::string FileNameOf(const std::string& path) {
        if (path.empty()) return Tr("Untitled");
        return PathToUtf8(PathFromUtf8(path).filename());
    }

    std::string ExtensionOf(const std::string& path) {
        std::string e = PathToUtf8(PathFromUtf8(path).extension());
        if (!e.empty() && e[0] == '.') e.erase(0, 1);
        std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return e;
    }

    // The MIME type a picture file is embedded under, from its extension.
    std::string PictureMimeOf(const std::string& path) {
        const std::string ext = ExtensionOf(path);
        if (ext == "jpg" || ext == "jpeg" || ext == "jpe" || ext == "jfif") return "image/jpeg";
        if (ext == "tif") return "image/tiff";
        return "image/" + ext;
    }

    // A file a file manager copied that holds a picture, by extension.
    bool IsPictureFile(const std::string& path) {
        const std::string ext = ExtensionOf(path);
        if (ext.empty()) return false;
        const auto bitmaps = UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::Bitmap);
        return std::find(bitmaps.begin(), bitmaps.end(), ext) != bitmaps.end();
    }

    // Every element of a subtree gets a fresh Id: pasted or imported objects
    // must not share one with what the drawing already holds, or selection
    // and undo rebind to the wrong object.
    void RenewIds(const ElementPtr& element) {
        if (!element) return;
        element->Id = GenerateId();
        if (auto* group = dynamic_cast<VectorGroup*>(element.get())) {
            for (const auto& child : group->Children) RenewIds(child);
        }
    }

    bool FocusIsTextEntry(UltraCanvasWindowBase* win) {
        if (!win) return false;
        UltraCanvasUIElement* f = win->GetFocusedElement();
        return f && (dynamic_cast<UltraCanvasTextInput*>(f) != nullptr ||
                     dynamic_cast<UltraCanvasRichTextEdit*>(f) != nullptr);
    }

    // ui-reuse-exempt: helper that only sizes framework elements; nothing is painted here.
    // One section of the right panel, as UltraPaint's: a SectionCard captioned
    // `title`, its content a column, as wide as what is visible beside the
    // scrollbar and as tall as its content. The caption is smaller than the
    // card's own: it only names the section, the content is what matters.
    // A card of the right panel in the look in force.
    GroupBoxVisualStyle PanelCardStyle() {
        GroupBoxVisualStyle style = GroupBoxVisualStyle::SectionCard(UltraCanvasTheme::Current());
        style.titleFont.fontSize = 9.0f;
        style.titleVerticalPadding = 2.0f;
        return style;
    }

    std::shared_ptr<UltraCanvasGroupBox> PanelCard(const std::string& id, const std::string& title) {
        auto card = CreateGroupBox(id, 0, 0, kRightInner, 0, title);
        card->SetFrameStyle(GroupBoxFrameStyle::Header);
        card->SetVisualStyle(PanelCardStyle());
        card->layout.SetFlexColumn().SetFlexGap(3).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        card->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Start);
        return card;
    }

    // What a card leaves its content: its width, less its border and its
    // padding on each side.
    float CardInnerWidth(const UltraCanvasGroupBox& card) {
        const GroupBoxVisualStyle& s = card.GetVisualStyle();
        return kRightInner - 2.0f * (s.borderWidth + s.contentPadding);
    }

    // A line in the sense of the Line card: an open stroke that arrowheads,
    // a width profile and a brush go along - a straight line, a polyline or
    // an open path, not a closed shape.
    bool IsOpenLine(const VectorElement& e) {
        switch (e.Type) {
            case VectorElementType::Line: case VectorElementType::Polyline: return true;
            case VectorElementType::Path: {
                const auto* path = dynamic_cast<const VectorPath*>(&e);
                if (!path || path->Path.Closed) return false;
                for (const auto& c : path->Path.commands)
                    if (c.Type == PathCommandType::ClosePath) return false;
                return true;
            }
            default: return false;
        }
    }

    // What the status bar calls one selected object.
    std::string ElementKindName(const VectorElement& e) {
        switch (e.Type) {
            case VectorElementType::Rectangle: case VectorElementType::RoundedRectangle: return Tr("1 rectangle");
            case VectorElementType::Circle: return Tr("1 circle");
            case VectorElementType::Ellipse: return Tr("1 ellipse");
            case VectorElementType::Line: return Tr("1 line");
            case VectorElementType::Polyline: return Tr("1 polyline");
            case VectorElementType::Polygon: return Tr("1 polygon");
            case VectorElementType::Path: return Tr("1 shape");
            case VectorElementType::Text: return Tr("1 text");
            case VectorElementType::Group: return Tr("1 group");
            case VectorElementType::ClipView: {
                // The Crop tool's cropped picture: a rectangle keyhole and a picture.
                const auto& cv = static_cast<const VectorClipView&>(e);
                const bool cropped = cv.Keyholes == 1 && cv.Children.size() == 2 && cv.Children[0] && cv.Children[1] &&
                                     cv.Children[0]->Type == VectorElementType::Rectangle &&
                                     cv.Children[1]->Type == VectorElementType::Image;
                return cropped ? Tr("1 cropped picture") : Tr("1 clip view");
            }
            case VectorElementType::Blend: return Tr("1 blend");
            case VectorElementType::Mould: return Tr("1 mould");
            case VectorElementType::Image: return Tr("1 picture");
            default: return Tr("1 object");
        }
    }
}

// ===========================================================================
// LIFECYCLE
// ===========================================================================

ArtCreatorWindow::ArtCreatorWindow() : selection(std::make_shared<VectorSelection>()), history(&noHistory) {}
ArtCreatorWindow::~ArtCreatorWindow() {
    if (themeHandler) UltraCanvasTheme::RemoveChangeHandler(themeHandler);
    CloseSettings();   // its controls act on this window
}

std::string ArtCreatorWindow::IconPath(const std::string& file) const {
    return NormalizePath(GetResourcesDir() + "media/icons/artcreator/" + file);
}

std::string ArtCreatorWindow::ToolIconPath(const std::string& file) const {
    return NormalizePath(GetResourcesDir() + "media/icons/artcreator/28/" + file);
}

std::string ArtCreatorWindow::MenuIconPath(const std::string& file) const {
    return NormalizePath(GetResourcesDir() + "media/icons/artcreator/16/" + file);
}

// The framework's shared line set (New, Open, Save, Undo, Zoom, ...).
std::string ArtCreatorWindow::SharedIconPath(const std::string& file) const {
    return NormalizePath(GetResourcesDir() + "media/icons/menu/" + file);
}

bool ArtCreatorWindow::Initialize(const std::vector<std::string>& paths) {
    WindowConfig config;
    config.title = "ArtCreator " ARTCREATOR_VERSION;
    config.width = 1280;
    config.height = 840;
    config.minWidth = 900;
    config.minHeight = 600;
    config.resizable = true;
    config.type = WindowType::Standard;

    window = CreateWindow(config);
    if (!window || !window->IsCreated()) return false;
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetBackgroundColor(Color(236, 236, 238, 255));

    settings.Load();   // no file yet: the defaults stand
    ApplyLookChoice();  // before anything is built, so it is built in that look
    tools = CreateArtTools();
    // Every command once; the menus, toolbars and keys are built from them,
    // in the arrangement the user left (or the program's).
    RegisterCommands();
    LoadLayouts();

    BuildMenuBar();
    BuildToolbar();
    BuildTransformBar();
    BuildTextBar();

    body = std::make_shared<UltraCanvasContainer>("ac-body", 0, 0, 0, 0);
    body->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    window->AddChild(body);

    BuildToolPalette();

    // The middle of the body: the drawings' tabs over their canvases.
    BuildTabs();
    BuildRightPanel();
    BuildStatusBar();

    // ----- tool context -----
    // The drawing's own parts (selection, history, canvas) are the active
    // tab's: SwitchToTab points the context at them.
    toolContext.getDocument = [this]() { return document; };
    toolContext.activeLayer = [this]() { return ActiveLayer(); };
    toolContext.options = &toolOptions;
    toolContext.fillColor = [this]() { return fillColour; };
    toolContext.lineColor = [this]() { return lineColour; };
    toolContext.setStatus = [this](const std::string& s) { if (statusHint) statusHint->SetText(s); };
    toolContext.requestText = [this](const Point2Dd& at, const std::shared_ptr<VectorText>& text) {
        BeginTextEdit(at, text);
    };
    toolContext.selectTool = [this](ArtToolId id) { SelectTool(id); };
    toolContext.refreshOptions = [this]() { RebuildToolOptions(); };
    toolContext.choosePicture = [this](std::function<void(const ArtPicture&)> done) { ChoosePicture(std::move(done)); };
    toolContext.lockAspectRatio = lockAspectRatio;
    toolContext.iconPath = [this](const std::string& file) { return IconPath(file); };
    toolContext.runCommand = [this](const std::string& id) { RunCommand(id); };
    toolContext.setLineWidth = [this](float width, bool merge) { SetLineWidth(width, merge); };
    toolContext.lengthUnit = [this](double& pointsPerUnit, std::string& symbol) { TransformUnit(pointsPerUnit, symbol); };
    toolContext.setRotationHandleStyle = [this](VectorRotationHandleStyle style) {
        for (const auto& d : drawings) d->canvas->SetRotationHandleStyle(style);
        settings.Update([style](ArtCreatorSettings& s) { s.rotationHandle = style; });
    };

    InstallShortcuts();

    // A change of the look - the desktop's, or View > Look - reaches the
    // colours ArtCreator chose itself; the framework's elements follow it
    // on their own.
    ApplyLook();
    themeHandler = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });

    window->onWindowClosing = [this]() -> bool {
        CommitTextEdit();
        const int unsaved = UnsavedDrawingCount();
        if (unsaved == 0) return true;
        ConfirmDiscard(TrN("A drawing in this window has unsaved changes. Close anyway?",
                           "{n} drawings in this window have unsaved changes. Close anyway?", unsaved),
                       [this]() {
                           StoreActiveTab();
                           for (auto& d : drawings) d->modified = false;
                           modified = false;
                           window->Close();
                       });
        return false;
    };
    window->onWindowFocus = [this]() { LastFocusedWindow() = this; };

    // ----- the first drawings: one tab each -----
    NewDrawing(lastPage);
    for (const auto& path : paths) OpenFile(path);
    SelectTool(ArtToolId::Selector);
    RefreshCommandStates();   // the checks of View, now the canvas is there
    return true;
}

std::shared_ptr<VectorStorage::VectorDocument> ArtCreatorWindow::GetActiveDocument() {
    CommitTextEdit();
    return document;
}

void ArtCreatorWindow::Show() {
    if (window) window->Show();
}

// ===========================================================================
// WINDOW REGISTRY
// ===========================================================================

std::vector<std::shared_ptr<ArtCreatorWindow>>& ArtCreatorWindow::OpenWindows() {
    static std::vector<std::shared_ptr<ArtCreatorWindow>> windows;
    return windows;
}

int ArtCreatorWindow::WindowCount() {
    return static_cast<int>(OpenWindows().size());
}

void ArtCreatorWindow::BringForward() {
    if (!window) return;
    if (window->IsMinimized()) window->Restore();
    window->RaiseAndFocus();
}

std::shared_ptr<ArtCreatorWindow> ArtCreatorWindow::OpenWindow(const std::vector<std::string>& paths) {
    auto editor = std::make_shared<ArtCreatorWindow>();
    if (!editor->Initialize(paths)) return nullptr;
    OpenWindows().push_back(editor);
    ArtCreatorWindow* raw = editor.get();
    editor->window->onWindowClosed = [raw]() { RetireWindow(raw); };
    LastFocusedWindow() = raw;
    editor->Show();
    return editor;
}

int ArtCreatorWindow::ObjectCountOf(const std::string& path) const {
    if (path.empty()) return -1;
    std::function<int(const std::vector<std::shared_ptr<VectorStorage::VectorElement>>&)> count =
        [&count](const std::vector<std::shared_ptr<VectorStorage::VectorElement>>& elements) {
            int n = 0;
            for (const auto& element : elements) {
                if (!element) continue;
                if (auto group = std::dynamic_pointer_cast<VectorStorage::VectorGroup>(element)) n += count(group->Children);
                else ++n;
            }
            return n;
        };
    const std::string wanted = NormalizePath(path);
    for (int i = 0; i < static_cast<int>(drawings.size()); ++i) {
        const bool active = i == activeDrawing;
        const std::string& open = active ? documentPath : drawings[i]->documentPath;
        if (open.empty() || NormalizePath(open) != wanted) continue;
        // Every page's objects.
        int n = 0;
        for (const auto& page : drawings[i]->pageList) {
            if (!page || !page->document) continue;
            for (const auto& layer : page->document->Layers) if (layer) n += count(layer->Children);
        }
        return n;
    }
    return -1;
}

std::shared_ptr<ArtCreatorWindow> ArtCreatorWindow::OpenInRunningWindow(const std::vector<std::string>& paths) {
    auto& windows = OpenWindows();
    std::shared_ptr<ArtCreatorWindow> target;
    for (const auto& w : windows) if (w && w.get() == LastFocusedWindow()) target = w;
    if (!target && !windows.empty()) target = windows.back();
    if (!target) return OpenWindow(paths);
    for (const auto& path : paths) target->OpenFile(path);
    return target;
}

ArtCreatorWindow*& ArtCreatorWindow::LastFocusedWindow() {
    static ArtCreatorWindow* last = nullptr;
    return last;
}

void ArtCreatorWindow::RetireWindow(ArtCreatorWindow* closed) {
    if (LastFocusedWindow() == closed) LastFocusedWindow() = nullptr;
    auto drop = [closed]() {
        auto& windows = OpenWindows();
        windows.erase(std::remove_if(windows.begin(), windows.end(),
                                     [closed](const std::shared_ptr<ArtCreatorWindow>& w) { return w.get() == closed; }),
                      windows.end());
    };
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(drop);
    else drop();
}

// ===========================================================================
// TABS: ONE DRAWING EACH
// ===========================================================================

void ArtCreatorWindow::BuildTabs() {
    // A column between the palette and the right panel: the tab strip, and
    // under it the pages - every tab's canvas, of which the active one shows
    // - with the text editor lying over them while a text is typed.
    auto column = std::make_shared<UltraCanvasContainer>("ac-documents", 0, 0, 0, 0);
    column->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    column->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    tabStrip = std::make_shared<UltraCanvasTabbedContainer>("ac-tabs");
    tabStrip->SetTabPosition(TabPosition::Top);
    tabStrip->SetCloseMode(TabCloseMode::Closable);
    tabStrip->SetShowNewTabButton(true);
    tabStrip->SetNewTabButtonPosition(NewTabButtonPosition::AfterTabs);
    tabStrip->SetOverflowDropdownPosition(OverflowDropdownPosition::Left);
    tabStrip->allowTabReordering = true;
    tabStrip->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    tabStrip->size.height = CSSLayout::Dimension::Px(static_cast<float>(tabStrip->GetTabHeight()));

    pages = std::make_shared<UltraCanvasContainer>("ac-pages", 0, 0, 0, 0);
    pages->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pages->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    tabStrip->SetContentHost(pages);

    tabStrip->onTabChange = [this](int, int newIndex) { if (!closingTab) SwitchToTab(newIndex); };
    tabStrip->onTabClose = [this](int index) {
        // RemoveTab asks this too: a close this window decided on goes ahead.
        if (closingTab) return true;
        RequestCloseTab(index);
        return false;
    };
    tabStrip->onNewTabRequest = [this]() { CmdNew(); };
    tabStrip->onTabReorder = [this](int from, int to) {
        const int n = static_cast<int>(drawings.size());
        if (from < 0 || from >= n || to < 0 || to >= n) return;
        auto moved = std::move(drawings[from]);
        drawings.erase(drawings.begin() + from);
        drawings.insert(drawings.begin() + to, std::move(moved));
        activeDrawing = tabStrip->GetActiveTab();
    };

    column->AddChild(tabStrip);
    column->AddChild(pages);
    body->AddChild(column);
}

std::shared_ptr<UltraCanvasVectorCanvas> ArtCreatorWindow::CreateTabCanvas() {
    static int serial = 0;
    auto c = CreateVectorCanvas("ac-canvas-" + std::to_string(++serial));
    c->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    c->SetRulerUnit(72.0 / 25.4, "mm");
    if (canvas) {
        // A new tab looks as the one beside it does: rulers, guides, grid,
        // snapping, display quality.
        c->SetShowRulers(canvas->GetShowRulers());
        c->SetShowGuides(canvas->GetShowGuides());
        c->SetDisplayQuality(canvas->GetDisplayQuality());
        VectorGridSpec grid = iconSize > 0 ? gridBeforeIcon : canvas->GetGrid();
        c->SetGrid(grid);
        c->SetSnapOptions(iconSize > 0 ? snapBeforeIcon : canvas->GetSnapOptions());
    } else {
        VectorSnapOptions snap;
        snap.toGuides = true; snap.toGrid = false; snap.toObjects = true; snap.toPage = true;
        c->SetSnapOptions(snap);
        VectorGridSpec grid;
        grid.visible = false; grid.spacing = 72.0 / 25.4 * 10; grid.subdivisions = 2;   // 10 mm, 5 mm minor
        c->SetGrid(grid);
    }
    c->SetRotationHandleStyle(settings.rotationHandle);
    WireCanvas(c.get());
    return c;
}

void ArtCreatorWindow::WireCanvas(UltraCanvasVectorCanvas* c) {
    // Only the active tab's canvas shows, so only it is handed events; the
    // handlers work on the window's (the active tab's) members.
    // In icon mode the pointer goes to the icon's pixel grid first (IconEvent).
    c->onToolPress = [this](const VectorPointerEvent& e) { if (auto* t = ActiveTool()) t->OnPress(toolContext, IconEvent(e)); };
    c->onToolDrag = [this](const VectorPointerEvent& e) {
        pointerX = e.doc.x; pointerY = e.doc.y; pointerInside = true;
        if (auto* t = ActiveTool()) t->OnDrag(toolContext, IconEvent(e));
        RefreshTransformBar();   // the selection follows a drag live
        UpdateStatus();
    };
    c->onToolRelease = [this](const VectorPointerEvent& e) { if (auto* t = ActiveTool()) t->OnRelease(toolContext, IconEvent(e)); };
    c->onToolHover = [this](const VectorPointerEvent& e) {
        pointerX = e.doc.x; pointerY = e.doc.y; pointerInside = true;
        if (auto* t = ActiveTool()) t->OnHover(toolContext, IconEvent(e));
        UpdateStatus();
    };
    c->onToolDoubleClick = [this](const VectorPointerEvent& e) { if (auto* t = ActiveTool()) t->OnDoubleClick(toolContext, IconEvent(e)); };
    c->onToolKey = [this](const UCEvent& ev) { auto* t = ActiveTool(); return t && t->OnKey(toolContext, ev); };
    c->onDrawOverlay = [this](IRenderContext* ctx, const VectorViewTransform& v) {
        DrawIconOverlay(ctx, v);
        DrawTextEditFrame(ctx);
        if (auto* t = ActiveTool()) t->DrawOverlay(toolContext, ctx, v);
    };
    c->onViewChanged = [this]() { UpdateStatus(); PlaceTextEditor(); RefreshLineWidthPreviews(); };
    c->onHandleModeChanged = [this](VectorHandleMode) { ShowCentreGroup(); };
    c->onRotationCenterChanged = [this]() { RefreshTransformBar(); };
    // Dropped drawings open in tabs of their own (nothing open is replaced);
    // dropped pictures go into the drawing where they were dropped.
    c->onFilesDroppedAt = [this](const std::vector<std::string>& files, const Point2Dd& at) { OnFilesDropped(files, at); };
}

void ArtCreatorWindow::AddDrawingTab() {
    CommitTextEdit();
    auto tab = std::make_unique<DrawingTab>();
    // One page to begin with, its drawing set by the caller (SetPages).
    tab->pageList.push_back(MakePage(nullptr));
    tab->canvas = CreateTabCanvas();
    tab->canvas->SetSelection(tab->pageList.front()->selection);
    tab->page = lastPage;
    // "Untitled", "Untitled 2" ...: the lowest number no open new drawing has.
    for (int n = 1; tab->untitledNumber == 0; ++n) {
        bool taken = false;
        for (int i = 0; i < static_cast<int>(drawings.size()); ++i) {
            const std::string& path = i == activeDrawing ? documentPath : drawings[i]->documentPath;
            if (path.empty() && drawings[i]->untitledNumber == n) taken = true;
        }
        if (!taken) tab->untitledNumber = n;
    }
    auto c = tab->canvas;
    drawings.push_back(std::move(tab));
    const int index = static_cast<int>(drawings.size()) - 1;
    tabStrip->AddTab(TabTitle(index), c);
    tabStrip->SetActiveTab(index);   // SwitchToTab, through onTabChange - or not, for the first
    if (activeDrawing != index) SwitchToTab(index);
}

void ArtCreatorWindow::StoreActiveTab() {
    if (activeDrawing < 0 || activeDrawing >= static_cast<int>(drawings.size())) return;
    DrawingTab& d = *drawings[activeDrawing];
    StoreActivePage();
    d.documentPath = documentPath;
    d.modified = modified;
    d.page = lastPage;
    d.iconSize = iconSize;
    d.gridBeforeIcon = gridBeforeIcon;
    d.snapBeforeIcon = snapBeforeIcon;
    d.iconRaster = iconRaster;
}

void ArtCreatorWindow::SwitchToTab(int index) {
    if (index < 0 || index >= static_cast<int>(drawings.size())) return;
    if (index == activeDrawing && canvas == drawings[index]->canvas) return;
    if (activeDrawing >= 0) {
        // What is being typed and what a tool holds belong to the drawing left.
        CommitTextEdit();
        if (auto* t = ActiveTool()) t->Deactivate(toolContext);
        toolIdle = true;
        StoreActiveTab();
    }

    activeDrawing = index;
    DrawingTab& d = *drawings[index];
    canvas = d.canvas;
    {
        // The page the drawing was left on.
        d.activePage = std::clamp(d.activePage, 0, std::max(0, static_cast<int>(d.pageList.size()) - 1));
        ArtDrawingPage& page = *d.pageList[d.activePage];
        document = page.document;
        selection = page.selection;
        history = page.history.get();
        activeLayerIndex = page.activeLayerIndex;
    }
    documentPath = d.documentPath;
    modified = d.modified;
    lastPage = d.page;
    iconSize = d.iconSize;
    gridBeforeIcon = d.gridBeforeIcon;
    snapBeforeIcon = d.snapBeforeIcon;
    iconRaster = d.iconRaster;
    transformBarIds.clear();

    toolContext.selection = selection.get();
    toolContext.history = history;
    toolContext.canvas = canvas.get();
    toolContext.iconPixel = IconPixel();
    if (tabStrip && tabStrip->GetActiveTab() != index) tabStrip->SetActiveTab(index);

    if (iconSizeBox) {
        int boxIndex = 0;
        const auto& sizes = ArtIconSizes();
        for (size_t i = 0; i < sizes.size(); ++i) if (sizes[i] == iconSize) boxIndex = static_cast<int>(i) + 1;
        if (iconSizeBox->GetSelectedIndex() != boxIndex) iconSizeBox->SetSelectedIndex(boxIndex, false);
    }
    if (iconPanel) iconPanel->SetVisible(iconSize > 0);
    // A new tab gets its drawing next: SetDocument finishes the switch.
    RebuildPageManager();
    if (document) {
        if (toolIdle) { toolIdle = false; SelectTool(activeTool); }   // activated again, on this drawing
        RebuildLayerPanel();
        OnSelectionChanged();
        RefreshIconPreview();
        UpdateTitle();
        RefreshLineWidthPreviews();   // this drawing's zoom
        canvas->Refresh();
    }
}

bool ArtCreatorWindow::TabModified(int index) const {
    if (index < 0 || index >= static_cast<int>(drawings.size())) return false;
    return index == activeDrawing ? modified : drawings[index]->modified;
}

int ArtCreatorWindow::UnsavedDrawingCount() const {
    int n = 0;
    for (int i = 0; i < static_cast<int>(drawings.size()); ++i) if (TabModified(i)) ++n;
    return n;
}

std::string ArtCreatorWindow::TabTitle(int index) const {
    if (index < 0 || index >= static_cast<int>(drawings.size())) return std::string();
    const DrawingTab& d = *drawings[index];
    const std::string& path = index == activeDrawing ? documentPath : d.documentPath;
    if (!path.empty()) return FileNameOf(path);
    return d.untitledNumber <= 1 ? Tr("Untitled") : TrF("Untitled {0}", d.untitledNumber);
}

void ArtCreatorWindow::UpdateTabTitle(int index) {
    if (!tabStrip || index < 0 || index >= tabStrip->GetTabCount()) return;
    const std::string title = TabTitle(index);
    if (tabStrip->GetTabTitle(index) != title) tabStrip->SetTabTitle(index, title);
    const std::string& path = index == activeDrawing ? documentPath : drawings[index]->documentPath;
    tabStrip->SetTabTooltip(index, path.empty() ? title : path);
    const bool unsaved = TabModified(index);
    if (tabStrip->IsTabShowMarker(index) != unsaved) tabStrip->SetTabShowMarker(index, unsaved);
}

bool ArtCreatorWindow::ActiveTabIsPristine() const {
    return activeDrawing >= 0 && document && documentPath.empty() && !modified && PageCount() == 1 &&
           history && !history->CanUndo() && !history->CanRedo() &&
           drawings[activeDrawing]->undoSteps.empty() && drawings[activeDrawing]->redoSteps.empty();
}

void ArtCreatorWindow::RequestCloseTab(int index) {
    if (index < 0 || index >= static_cast<int>(drawings.size())) return;
    if (index == activeDrawing) CommitTextEdit();
    if (!TabModified(index)) { RemoveDrawingTab(index); return; }
    DrawingTab* tab = drawings[index].get();
    ConfirmDiscard(TrF("{0} has unsaved changes. Close it anyway?", TabTitle(index)), [this, tab]() {
        // The tabs may have moved while the question was open.
        for (int i = 0; i < static_cast<int>(drawings.size()); ++i)
            if (drawings[i].get() == tab) { RemoveDrawingTab(i); return; }
    });
}

void ArtCreatorWindow::RemoveDrawingTab(int index) {
    if (index < 0 || index >= static_cast<int>(drawings.size())) return;
    if (drawings.size() == 1) {
        // The window keeps a drawing: a new one takes the last one's place.
        NewDrawing(lastPage, false);
        drawings[0]->untitledNumber = 1;
        UpdateTitle();
        return;
    }
    EndRecordingOf(drawings[index].get());
    const bool wasActive = index == activeDrawing;
    if (wasActive) {
        CommitTextEdit();
        if (auto* t = ActiveTool()) t->Deactivate(toolContext);
        toolIdle = true;
    }
    // The strip picks the tab shown next as it removes this one (closingTab
    // keeps its notifications out meanwhile); the window then follows: the
    // strip's choice when the closed tab was the active one, else the same
    // drawing as before, wherever it moved.
    std::unique_ptr<DrawingTab> gone = std::move(drawings[index]);
    drawings.erase(drawings.begin() + index);
    if (wasActive) { activeDrawing = -1; canvas.reset(); }
    else if (activeDrawing > index) --activeDrawing;
    closingTab = true;
    tabStrip->RemoveTab(index);
    closingTab = false;
    for (auto& page : gone->pageList) if (page && page->history) page->history->onChanged = nullptr;
    gone->undoSteps.clear();
    gone->redoSteps.clear();
    const int last = static_cast<int>(drawings.size()) - 1;
    if (wasActive) SwitchToTab(std::clamp(tabStrip->GetActiveTab(), 0, last));
    else if (tabStrip->GetActiveTab() != activeDrawing) tabStrip->SetActiveTab(activeDrawing);
}

void ArtCreatorWindow::CmdCloseTab() {
    RequestCloseTab(activeDrawing);
}

void ArtCreatorWindow::CmdNextTab(int direction) {
    const int n = static_cast<int>(drawings.size());
    if (n < 2) return;
    SwitchToTab(((activeDrawing + direction) % n + n) % n);
}

// ===========================================================================
// CONSTRUCTION
// ===========================================================================

void ArtCreatorWindow::BuildMenuBar() {
    // The entries come from the commands, in the menu layout
    // (ArtCreatorCommands.cpp).
    menuBar = std::make_shared<UltraCanvasMenu>("ac-menubar", 0, 0, 0, kMenuHeight);
    menuBar->SetMenuType(MenuType::Menubar);
    ApplyMenuLayout();
    menuBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    window->AddChild(menuBar);
}

void ArtCreatorWindow::BuildToolbar() {
    toolbar = std::make_shared<UltraCanvasToolbar>("ac-toolbar", 0, 0, 0, kToolbarHeight);
    toolbar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ToolbarAppearance app = toolbar->GetAppearance();
    app.showIconLabels = false;
    app.style = ToolbarStyle::Flat;
    app.hoverBackgroundColor = Color(0, 0, 0, 18);
    toolbar->SetAppearance(ToolbarAppearance::FromTheme(UltraCanvasTheme::Current(), app));
    // What does not fit a narrow window goes into the chevron's menu.
    toolbar->SetOverflowMode(ToolbarOverflowMode::Menu);
    // The buttons come from the commands, in the toolbar's groups; a right
    // click shows, hides and folds the groups.
    ApplyToolbarLayout();
    InstallToolbarContextMenu(*toolbar, toolbarLayout, commands,
                              [this]() { ApplyToolbarLayout(); SaveLayouts(); },
                              [this]() { OpenCustomise("t0"); });
    window->AddChild(toolbar);
}

std::string ArtCreatorWindow::DisplayQualityName(VectorDisplayQuality quality) {
    switch (quality) {
        case VectorDisplayQuality::Outline: return Tr("Outlines");
        case VectorDisplayQuality::Simple:  return Tr("Fills + lines");
        default:                            return Tr("Antialiased");
    }
}

void ArtCreatorWindow::SetDisplayQuality(int level) {
    const auto quality = static_cast<VectorDisplayQuality>(std::clamp(level, 0, 2));
    if (qualityLabel) qualityLabel->SetText(DisplayQualityName(quality));
    if (canvas) canvas->SetDisplayQuality(quality);
}

// ===========================================================================
// TRANSFORM BAR
// ===========================================================================

namespace {
    constexpr float kTransformBarHeight = 50.0f;
    constexpr float kTransformRowHeight = 21.0f;
    // Every field of the bar is this wide, in both rows.
    constexpr float kTransformFieldWidth = 96.0f;
    constexpr double kDegrees = 180.0 / 3.14159265358979323846;
}

void ArtCreatorWindow::BuildTransformBar() {
    transformBar = std::make_shared<UltraCanvasContainer>("ac-transform", 0, 0, 0, kTransformBarHeight);
    transformBar->layout.SetFlexRow().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    transformBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    transformBar->SetPadding(0, 8);
    transformBar->SetBackgroundColor(Color(228, 228, 232, 255));

    // The groups stand in a strip between two arrows. The arrows show while
    // the groups are wider than the bar - a narrow window, long words, a
    // line selected with the Selector - and move them along; so does the
    // wheel over the strip.
    auto arrow = [this](const std::string& id, const char* glyph, int direction, const std::string& tooltip) {
        auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, 14, kTransformBarHeight - 8, glyph);
        b->SetTooltip(tooltip);
        b->SetAcceptsFocus(false);
        b->SetPadding(0);
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        b->onClick = [this, direction]() { if (optionStrip) optionStrip->Step(direction); };
        b->SetVisible(false);
        return b;
    };
    optionsBack = arrow("ac-options-back", "\xE2\x80\xB9", -1, Tr("Show the options to the left"));
    optionsOn = arrow("ac-options-on", "\xE2\x80\xBA", 1, Tr("Show the options to the right"));
    optionStrip = std::make_shared<ArtOptionStrip>("ac-option-strip", kTransformBarHeight - 4);
    optionStrip->onEndsChanged = [this]() { ShowOptionArrows(); };
    transformBar->AddChild(optionsBack);
    transformBar->AddChild(optionStrip);
    transformBar->AddChild(optionsOn);

    // The bar shows the options of the tool in use, and nothing else: the
    // Selector's are the selection's place, size and angles (this group),
    // then its handles and the arrange and align buttons; every other tool's
    // are its own cells (optionsPanel), and a line's arrowheads, profile and
    // brush follow where a line is drawn or selected (linePanel).
    transformGroup = std::make_shared<UltraCanvasContainer>("ac-tf-group", 0, 0, 0, kTransformBarHeight - 4);
    transformGroup->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    transformGroup->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    optionStrip->AddChild(transformGroup);

    referencePicker = CreateReferencePointPicker("ac-tf-reference", 0, 0, 40, 40);
    referencePicker->SetTooltip(Tr("Reference point: the point of the selection that stays put"));
    referencePicker->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    referencePicker->onPointChanged = [this](ReferencePoint) { RefreshTransformBar(); };
    transformGroup->AddChild(referencePicker);

    // A column of two rows, each a caption and a field.
    auto column = [&](const std::string& id, float width) {
        auto c = std::make_shared<UltraCanvasContainer>("ac-tf-col-" + id, 0, 0, width, kTransformBarHeight - 4);
        c->layout.SetFlexColumn().SetFlexGap(4).SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
        c->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        transformGroup->AddChild(c);
        return std::make_pair(c, width);
    };
    auto row = [&](const std::pair<std::shared_ptr<UltraCanvasContainer>, float>& col, const std::string& id) {
        auto r = std::make_shared<UltraCanvasContainer>("ac-tf-row-" + id, 0, 0, col.second, kTransformRowHeight);
        r->layout.SetFlexRow().SetFlexGap(3).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        r->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        col.first->AddChild(r);
        return r;
    };
    auto caption = [&](const std::shared_ptr<UltraCanvasContainer>& r, const std::string& id, const std::string& text) {
        auto l = CreateLabel("ac-tf-cap-" + id, 0, 0, 14, kTransformRowHeight, text);
        l->SetFontSize(11);
        l->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        r->AddChild(l);
    };
    auto icon = [&](const std::shared_ptr<UltraCanvasContainer>& r, const std::string& id, const std::string& file) {
        auto image = CreateImageFromFile("ac-tf-icon-" + id, 0, 0, 16, 16, MenuIconPath(file));
        image->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        r->AddChild(image);
        transformIcons.push_back(image);   // drawn in the ink under a dark look (ApplyLook)
    };
    auto field = [&](const std::shared_ptr<UltraCanvasContainer>& r, const std::string& id, float width,
                     double minimum, double maximum, int decimals, double step, const std::string& tooltip,
                     std::function<void(double, bool)> apply) {
        auto s = CreateSpinner("ac-tf-" + id, 0, 0, width, kTransformRowHeight);
        s->SetDecimals(decimals);
        s->SetSnapToStep(false);
        s->SetRange(minimum, maximum);
        s->SetStep(step);
        s->SetLayout(SpinnerLayout::UpDownRight);
        s->SetButtonThickness(14.0f);
        s->SetFontSize(11.0f);
        s->SetTooltip(tooltip);
        s->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        // Every step applies at once, so the drawing follows a held arrow;
        // the steps of one run go into one undo step, which the run's end
        // closes.
        s->onValueChanging = [this](double) { if (!syncingTransform) transformStepping = true; };
        s->onValueChanged = [this, apply = std::move(apply)](double v) {
            if (syncingTransform) return;
            const bool step = transformStepping;
            transformStepping = false;
            const size_t before = history->UndoCount();
            apply(v, step && transformRunOpen);
            // Open only once a step made an undo step to merge into.
            if (step && history->UndoCount() > before) transformRunOpen = true;
        };
        s->onStepsFinished = [this](double) { transformRunOpen = false; };
        r->AddChild(s);
        return s;
    };

    constexpr double kFar = 1.0e6;
    // A column of a caption (or an icon) and a field: 14 + 3 + the field.
    constexpr float kColumn = 17 + kTransformFieldWidth;
    auto position = column("pos", kColumn);
    auto posX = row(position, "x");
    caption(posX, "x", "X");
    posXBox = field(posX, "x", kTransformFieldWidth, -kFar, kFar, 2, 1, Tr("Horizontal position of the reference point"),
                    [this](double v, bool merge) { ApplyPosition(true, v, merge); });
    auto posY = row(position, "y");
    caption(posY, "y", "Y");
    posYBox = field(posY, "y", kTransformFieldWidth, -kFar, kFar, 2, 1, Tr("Vertical position of the reference point"),
                    [this](double v, bool merge) { ApplyPosition(false, v, merge); });

    auto size = column("size", kColumn);
    auto sizeW = row(size, "w");
    caption(sizeW, "w", "W");
    sizeWBox = field(sizeW, "w", kTransformFieldWidth, 0, kFar, 2, 1, Tr("Width of the selection"),
                     [this](double v, bool merge) { ApplySize(true, v, merge); });
    auto sizeH = row(size, "h");
    caption(sizeH, "h", "H");
    sizeHBox = field(sizeH, "h", kTransformFieldWidth, 0, kFar, 2, 1, Tr("Height of the selection"),
                     [this](double v, bool merge) { ApplySize(false, v, merge); });

    auto scale = column("scale", kColumn);
    auto scaleW = row(scale, "sw");
    caption(scaleW, "sw", "W");
    scaleWBox = field(scaleW, "sw", kTransformFieldWidth, 0.1, 100000, 1, 1, Tr("Scale the width by a percentage"),
                      [this](double v, bool merge) { ApplyScalePercent(true, v, merge); });
    scaleWBox->SetSuffix(" %");
    // Typed, not stepped: no arrows (the keys and the wheel still step by 1).
    scaleWBox->SetLayout(SpinnerLayout::FieldOnly);
    auto scaleH = row(scale, "sh");
    caption(scaleH, "sh", "H");
    scaleHBox = field(scaleH, "sh", kTransformFieldWidth, 0.1, 100000, 1, 1, Tr("Scale the height by a percentage"),
                      [this](double v, bool merge) { ApplyScalePercent(false, v, merge); });
    scaleHBox->SetSuffix(" %");
    scaleHBox->SetLayout(SpinnerLayout::FieldOnly);

    ratioLockButton = std::make_shared<UltraCanvasButton>("ac-tf-lock", 0, 0, 28, 28, "");
    ratioLockButton->SetIcon(IconPath("lock-ratio.svg"));
    ratioLockButton->SetIconSize(18, 18);
    ratioLockButton->SetCanToggled(true);
    ratioLockButton->SetPressed(lockAspectRatio);
    ratioLockButton->SetTooltip(Tr("Lock the aspect ratio: width and height scale together"));
    ButtonStyle lockStyle = ratioLockButton->GetStyle();
    lockStyle.cornerRadius = ThemeRadius::Control;
    ratioLockButton->SetStyle(lockStyle);
    ratioLockButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    // The lock holds for the selector's handles too: dragging one scales
    // both ways alike.
    ratioLockButton->onToggle = [this](bool on) { lockAspectRatio = on; toolContext.lockAspectRatio = on; };
    transformGroup->AddChild(ratioLockButton);

    auto angles = column("angles", 19 + kTransformFieldWidth);
    auto rotation = row(angles, "rot");
    icon(rotation, "rot", "rotate.svg");
    rotationBox = field(rotation, "rot", kTransformFieldWidth, -3600, 3600, 1, 1,
                        Tr("Rotation, counter-clockwise, about the reference point (with the Rotate handles, about the rotation centre)"),
                        [this](double v, bool merge) { ApplyRotation(v, merge); });
    rotationBox->SetSuffix("\xC2\xB0");
    auto shear = row(angles, "shear");
    icon(shear, "shear", "shear.svg");
    shearBox = field(shear, "shear", kTransformFieldWidth, -89, 89, 1, 1, Tr("Shear: how far the top leans to the right"),
                     [this](double v, bool merge) { ApplyShear(v, merge); });
    shearBox->SetSuffix("\xC2\xB0");

    // The rotation centre, while the Selector shows its Rotate handles: a
    // button that switches the fields between the centre's place on the
    // page and how far it lies from the middle of the selection, the two
    // fields, and a reference point picker that puts it on a corner, an
    // edge's middle or the middle of the frame. A centre dragged anywhere
    // else shows there as a ring pointing its way.
    centreGroup = std::make_shared<UltraCanvasContainer>("ac-tf-centre", 0, 0, 0, kTransformBarHeight - 4);
    centreGroup->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    centreGroup->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    transformGroup->AddChild(centreGroup);
    centreModeButton = std::make_shared<UltraCanvasButton>("ac-tf-centre-mode", 0, 0, 30, 30, "");
    centreModeButton->SetIconSize(22, 22);
    ButtonStyle modeStyle = centreModeButton->GetStyle();
    modeStyle.cornerRadius = ThemeRadius::Control;
    centreModeButton->SetStyle(modeStyle);
    centreModeButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    centreModeButton->onClick = [this]() {
        const bool relative = !settings.centreRelative;
        settings.Update([relative](ArtCreatorSettings& s) { s.centreRelative = relative; });
        ShowCentreMode();
        RefreshTransformBar();
    };
    centreGroup->AddChild(centreModeButton);
    auto centreColumn = std::make_shared<UltraCanvasContainer>("ac-tf-col-centre", 0, 0, 27 + kTransformFieldWidth, kTransformBarHeight - 4);
    centreColumn->layout.SetFlexColumn().SetFlexGap(4).SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    centreColumn->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    centreGroup->AddChild(centreColumn);
    const std::pair<std::shared_ptr<UltraCanvasContainer>, float> centreCol(centreColumn, 27 + kTransformFieldWidth);
    auto centreCaption = [&](const std::shared_ptr<UltraCanvasContainer>& r, const std::string& id) {
        // Wide enough for "ΔX" in the relative mode.
        auto l = CreateLabel("ac-tf-cap-" + id, 0, 0, 24, kTransformRowHeight, "");
        l->SetFontSize(11);
        l->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        r->AddChild(l);
        return l;
    };
    auto centreX = row(centreCol, "cx");
    centreXCaption = centreCaption(centreX, "cx");
    centreXBox = field(centreX, "cx", kTransformFieldWidth, -kFar, kFar, 2, 1, "",
                       [this](double v, bool) { ApplyCentre(true, v); });
    auto centreY = row(centreCol, "cy");
    centreYCaption = centreCaption(centreY, "cy");
    centreYBox = field(centreY, "cy", kTransformFieldWidth, -kFar, kFar, 2, 1, "",
                       [this](double v, bool) { ApplyCentre(false, v); });
    centrePicker = CreateReferencePointPicker("ac-tf-centre-point", 0, 0, 40, 40);
    centrePicker->SetTooltip(Tr("Put the rotation centre on a corner, the middle of an edge or the middle of the selection"));
    centrePicker->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    centrePicker->onPointChanged = [this](ReferencePoint point) {
        if (!canvas || selection->Empty()) return;
        // The middle is the centre's own place: no centre of its own then.
        if (point == ReferencePoint::Centre) canvas->SetRotationCenter(std::nullopt);
        else {
            const Point2Dd f = ReferencePointFraction(point);
            canvas->SetRotationCenter(canvas->SelectionFramePoint(f.x, f.y));
        }
    };
    centreGroup->AddChild(centrePicker);
    centreGroup->SetVisible(false);
    ShowCentreMode();

    // A hairline between two groups of the bar, shown while both are.
    auto divider = [this](const std::string& id) {
        auto line = std::make_shared<UltraCanvasContainer>(id, 0, 0, 1, kTransformBarHeight - 12);
        line->SetBackgroundColor(ArtLook(Color(196, 198, 204, 255)));
        line->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        line->SetVisible(false);
        optionStrip->AddChild(line);
        return line;
    };
    optionsDivider = divider("ac-options-divider");
    optionsPanel = std::make_shared<ArtOptionBar>("ac-options");
    optionStrip->AddChild(optionsPanel);
    lineDivider = divider("ac-line-divider");
    linePanel = std::make_shared<ArtOptionBar>("ac-line");
    linePanel->SetVisible(false);
    optionStrip->AddChild(linePanel);

    window->AddChild(transformBar);
}

// The arrows at the ends of the option bar: both while the groups are wider
// than the bar, each dimmed where nothing more lies its way. They go once
// the groups would fit the room they take themselves.
void ArtCreatorWindow::ShowOptionArrows() {
    if (!optionStrip || !optionsBack || !optionsOn) return;
    const int left = optionStrip->Hidden(false), right = optionStrip->Hidden(true);
    const bool shown = optionsBack->IsVisible();
    const int arrowsTake = static_cast<int>(optionsBack->GetWidth() + optionsOn->GetWidth()) + 4;   // and the gaps beside them
    const bool show = shown ? (left + right > arrowsTake) : (left + right > 0);
    if (show != shown) {
        optionsBack->SetVisible(show);
        optionsOn->SetVisible(show);
        transformBar->InvalidateLayout();
    }
    optionsBack->SetDisabled(left <= 0);
    optionsOn->SetDisabled(right <= 0);
    transformBar->RequestRedraw();
}

// The groups of the option bar changed: laid out again, from its start.
void ArtCreatorWindow::RelayoutOptionBar(bool fromStart) {
    if (!transformBar || !optionStrip) return;
    optionStrip->InvalidateLayout();
    transformBar->InvalidateLayout();
    if (fromStart) optionStrip->ScrollToStart();
    transformBar->RequestRedraw();
}

void ArtCreatorWindow::ShowCentreMode() {
    if (!centreModeButton) return;
    const bool relative = settings.centreRelative;
    centreModeButton->SetIcon(IconPath(relative ? "rotation-centre-relative.svg" : "rotation-centre.svg"));
    centreModeButton->SetTooltip(relative
        ? Tr("Rotation centre from the middle of the selection - click for its place on the page")
        : Tr("Rotation centre on the page - click for how far it lies from the middle of the selection"));
    centreXCaption->SetText(relative ? "\xCE\x94X" : "X");
    centreYCaption->SetText(relative ? Tr("\xCE\x94Y") : "Y");
    centreXBox->SetTooltip(relative ? Tr("How far the rotation centre lies right of the middle of the selection")
                                    : Tr("Horizontal position of the rotation centre"));
    centreYBox->SetTooltip(relative ? Tr("How far the rotation centre lies below the middle of the selection")
                                    : Tr("Vertical position of the rotation centre"));
}

void ArtCreatorWindow::ShowCentreGroup() {
    if (!centreGroup || !canvas) return;
    const bool on = canvas->GetHandleMode() == VectorHandleMode::Rotate;
    if (centreGroup->IsVisible() == on) return;
    centreGroup->SetVisible(on);
    RelayoutOptionBar(false);
    RefreshTransformBar();
}

bool ArtCreatorWindow::RotateHandlesShown() const {
    return canvas && canvas->GetHandleMode() == VectorHandleMode::Rotate;
}

Point2Dd ArtCreatorWindow::TurnPivot() const {
    return RotateHandlesShown() ? canvas->GetRotationCenter() : TransformPivot();
}

void ArtCreatorWindow::ApplyCentre(bool horizontal, double value) {
    if (!canvas || selection->Empty()) return;
    double k = 1;
    std::string unit;
    TransformUnit(k, unit);
    Point2Dd c = canvas->GetRotationCenter();
    const Point2Dd origin = settings.centreRelative ? canvas->SelectionFramePoint(0.5, 0.5) : Point2Dd(0, 0);
    if (horizontal) c.x = origin.x + value * k;
    else c.y = origin.y + value * k;
    canvas->SetRotationCenter(c);
}

void ArtCreatorWindow::TransformUnit(double& pointsPerUnit, std::string& symbol) const {
    if (iconSize > 0 && IconPixel() > 0) {
        pointsPerUnit = IconPixel();
        symbol = "px";
    } else {
        pointsPerUnit = lastPage.PointsPerUnit();
        symbol = ArtCreatorPageResult::UnitSymbol(lastPage.unit);
    }
    if (pointsPerUnit <= 0) pointsPerUnit = 1.0;
}

Point2Dd ArtCreatorWindow::TransformPivot() const {
    const ReferencePoint point = referencePicker ? referencePicker->GetPoint() : ReferencePoint::Centre;
    return ReferencePointIn(point, selection->Bounds());
}

void ArtCreatorWindow::SelectionAngles(double& rotation, double& shear) const {
    rotation = 0;
    shear = 0;
    if (selection->Count() != 1) return;
    const auto e = selection->First();
    const Matrix3x3 m = ParentToDocument(e) * e->Transform.value_or(Matrix3x3::Identity());
    // m = R(theta) * [sx sh; 0 sy]: the rotation turns the x axis, the
    // shear is what is left of the y axis once it is turned back.
    const double theta = std::atan2(m.m[1][0], m.m[0][0]);
    const double c = std::cos(theta), s = std::sin(theta);
    const double sh = m.m[0][1] * c + m.m[1][1] * s;
    const double sy = -m.m[0][1] * s + m.m[1][1] * c;
    // The page's y runs down: a positive angle turns clockwise on screen
    // and a positive SkewX leans the top left, so both change sign.
    rotation = -theta * kDegrees;
    shear = std::fabs(sy) > 1e-12 ? -std::atan(sh / sy) * kDegrees : 0.0;
    if (std::fabs(rotation) < 0.005) rotation = 0;
    if (std::fabs(shear) < 0.005) shear = 0;
}

void ArtCreatorWindow::RefreshTransformBar() {
    if (!transformBar || !document) return;
    syncingTransform = true;
    const bool any = !selection->Empty();
    for (UltraCanvasUIElement* e : std::initializer_list<UltraCanvasUIElement*>{
             posXBox.get(), posYBox.get(), sizeWBox.get(), sizeHBox.get(), scaleWBox.get(), scaleHBox.get(),
             rotationBox.get(), shearBox.get(), centreXBox.get(), centreYBox.get(), centrePicker.get()})
        if (e->IsDisabled() == any) e->SetDisabled(!any);
    double k = 1;
    std::string unit;
    TransformUnit(k, unit);
    for (auto* s : {posXBox.get(), posYBox.get(), sizeWBox.get(), sizeHBox.get(), centreXBox.get(), centreYBox.get()}) {
        if (s->GetSuffix() != unit) s->SetSuffix(unit);
    }
    const auto ids = selection->Ids();
    const bool sameSelection = ids == transformBarIds;
    transformBarIds = ids;
    if (any) {
        const Rect2Dd b = selection->Bounds();
        const Point2Dd p = TransformPivot();
        posXBox->SetValue(p.x / k);
        posYBox->SetValue(p.y / k);
        sizeWBox->SetValue(b.width / k);
        sizeHBox->SetValue(b.height / k);
        double rotation = 0, shear = 0;
        SelectionAngles(rotation, shear);
        // The object's angle is only known to a turn: show the one nearest
        // what the field holds, so stepping on from 165 gives 180, 195 ...
        // rather than -165. A new selection starts from -180 to 180.
        if (sameSelection) rotation += 360.0 * std::round((rotationBox->GetValue() - rotation) / 360.0);
        rotationBox->SetValue(rotation);
        shearBox->SetValue(shear);
        // The rotation centre, on the page or from the middle of the frame;
        // on the picker, one of its nine points or a ring pointing its way.
        const Point2Dd c = canvas->GetRotationCenter();
        const Point2Dd origin = settings.centreRelative ? canvas->SelectionFramePoint(0.5, 0.5) : Point2Dd(0, 0);
        centreXBox->SetValue((c.x - origin.x) / k);
        centreYBox->SetValue((c.y - origin.y) / k);
        const Point2Dd f = canvas->SelectionFrameFraction(c);
        std::optional<ReferencePoint> onPoint;
        for (int i = 0; i < 9 && !onPoint; ++i) {
            const Point2Dd p = ReferencePointFraction(static_cast<ReferencePoint>(i));
            if (std::fabs(p.x - f.x) < 1e-6 && std::fabs(p.y - f.y) < 1e-6) onPoint = static_cast<ReferencePoint>(i);
        }
        if (onPoint) centrePicker->SetPoint(*onPoint);
        else centrePicker->SetFreePoint(f);
    } else {
        for (auto* s : {posXBox.get(), posYBox.get(), sizeWBox.get(), sizeHBox.get(), rotationBox.get(), shearBox.get(),
                        centreXBox.get(), centreYBox.get()})
            s->SetValue(0);
        centrePicker->SetPoint(ReferencePoint::Centre);
    }
    scaleWBox->SetValue(100);
    scaleHBox->SetValue(100);
    syncingTransform = false;
}

void ArtCreatorWindow::ApplyPosition(bool horizontal, double value, bool merge) {
    if (selection->Empty()) return;
    double k = 1;
    std::string unit;
    TransformUnit(k, unit);
    const Point2Dd p = TransformPivot();
    const double dx = horizontal ? value * k - p.x : 0.0;
    const double dy = horizontal ? 0.0 : value * k - p.y;
    if (std::fabs(dx) < 1e-9 && std::fabs(dy) < 1e-9) return;
    auto ids = selection->Ids();
    history->Record(Tr("Move"), [&]() { TranslateElements(selection->Elements(), dx, dy); }, merge);
    Reselect(ids);
    // A rotation centre of the selection's own goes with it.
    if (canvas->HasRotationCenter()) {
        const Point2Dd c = canvas->GetRotationCenter();
        canvas->SetRotationCenter(Point2Dd(c.x + dx, c.y + dy));
    }
}

void ArtCreatorWindow::ApplySize(bool horizontal, double value, bool merge) {
    if (selection->Empty()) return;
    double k = 1;
    std::string unit;
    TransformUnit(k, unit);
    const Rect2Dd b = selection->Bounds();
    const double current = horizontal ? b.width : b.height;
    // A line along one axis has no size across it to scale.
    if (current < 1e-9 || value <= 0) { RefreshTransformBar(); return; }
    const double factor = value * k / current;
    ApplyScalePercent(horizontal, factor * 100.0, merge);
}

void ArtCreatorWindow::ApplyScalePercent(bool horizontal, double percent, bool merge) {
    if (selection->Empty() || percent <= 0) { RefreshTransformBar(); return; }
    const double factor = percent / 100.0;
    const double sx = horizontal || lockAspectRatio ? factor : 1.0;
    const double sy = !horizontal || lockAspectRatio ? factor : 1.0;
    if (std::fabs(sx - 1.0) < 1e-9 && std::fabs(sy - 1.0) < 1e-9) { RefreshTransformBar(); return; }
    const Point2Dd pivot = TransformPivot();
    auto ids = selection->Ids();
    history->Record(Tr("Resize"), [&]() { ScaleElements(selection->Elements(), sx, sy, pivot); }, merge);
    Reselect(ids);
}

void ArtCreatorWindow::ApplyRotation(double degrees, bool merge) {
    if (selection->Empty()) return;
    double rotation = 0, shear = 0;
    SelectionAngles(rotation, shear);
    // The shortest turn there: 375 typed over 0 turns by 15.
    const double turn = std::remainder(degrees - rotation, 360.0);
    if (std::fabs(turn) < 1e-9) { RefreshTransformBar(); return; }
    const Point2Dd pivot = TurnPivot();
    auto ids = selection->Ids();
    history->Record(Tr("Rotate"), [&]() { RotateElements(selection->Elements(), -turn / kDegrees, pivot); }, merge);
    Reselect(ids);
}

void ArtCreatorWindow::ApplyShear(double degrees, bool merge) {
    if (selection->Empty()) return;
    double rotation = 0, shear = 0;
    SelectionAngles(rotation, shear);
    const double target = std::clamp(degrees, -89.0, 89.0);
    // In the object's own turned frame the shear is a SkewX; going from one
    // angle to another adds the difference of their tangents.
    const double delta = std::atan(std::tan(-target / kDegrees) - std::tan(-shear / kDegrees));
    if (std::fabs(delta) < 1e-9) return;
    const double theta = -rotation / kDegrees;
    const Point2Dd pivot = TurnPivot();
    const Matrix3x3 m = Matrix3x3::Translate(pivot.x, pivot.y) * Matrix3x3::Rotate(theta) *
                        Matrix3x3::SkewX(delta) * Matrix3x3::Rotate(-theta) *
                        Matrix3x3::Translate(-pivot.x, -pivot.y);
    auto ids = selection->Ids();
    history->Record(Tr("Shear"), [&]() { TransformElements(selection->Elements(), m); }, merge);
    Reselect(ids);
}

void ArtCreatorWindow::BuildToolPalette() {
    palette = std::make_shared<UltraCanvasToolbar>("ac-palette", 0, 0, kPaletteWidth, 0);
    palette->SetOrientation(ToolbarOrientation::Vertical);
    ToolbarAppearance app = palette->GetAppearance();
    app.showIconLabels = false;
    app.itemSpacing = 1.0f;
    // The palette's icons are drawn on a 28 px grid (media/icons/artcreator/
    // 28) with 2 px strokes on whole units: shown at 28 px they land on whole
    // pixels and stay sharp; at any other size every line falls between two
    // pixels and blurs.
    app.iconSize = ToolbarIconSize::Custom;
    app.customIconWidth = static_cast<int>(kToolIcon);
    app.customIconHeight = static_cast<int>(kToolIcon);
    palette->SetAppearance(app);
    // The buttons keep their size: where the window is too short for all of
    // them the column scrolls (wheel, or the hints at its ends) rather than
    // squeezing every icon into a button too small for it.
    palette->SetOverflowMode(ToolbarOverflowMode::Scroll);
    palette->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // A slot per group of tools, the others in its fold-out bar
    // (ArtCreatorCommands.cpp); a right click shows, hides and folds them.
    ApplyPaletteLayout();
    InstallToolbarContextMenu(*palette, paletteLayout, commands,
                              [this]() { ApplyPaletteLayout(); SaveLayouts(); },
                              [this]() { OpenCustomise("t1"); });
    body->AddChild(palette);
}

void ArtCreatorWindow::BuildRightPanel() {
    rightPanel = CreateScrollableContainer("ac-right", 0, 0, kRightWidth, 0);
    // Up and down only: the cards are as wide as what the vertical scrollbar
    // leaves, and a horizontal bar would only scroll the strip that one takes.
    ContainerStyle rightStyle = rightPanel->GetContainerStyle();
    rightStyle.autoShowHorizontalScrollbar = false;
    rightPanel->SetContainerStyle(rightStyle);
    rightPanel->layout.SetFlexColumn().SetFlexGap(kPanelGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    rightPanel->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    rightPanel->SetPadding(kPanelGap, 0, kPanelGap, kPanelGap);
    rightPanel->SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor());

    // ----- icon: on top, and only in icon mode - the icon at its size -----
    BuildIconPanel();

    // ----- colour: foreground = fill, background = line -----
    auto colourPanel = PanelCard("ac-color-card", Tr("Colour (fill / line)"));
    const float cardInner = CardInnerWidth(*colourPanel);
    colorPicker = CreateColorPicker("ac-color", fillColour, 0, 0, cardInner, 300);
    // The framework's light picker on the white card: left as constructed it
    // is a charcoal block with a red accent in the middle of a light panel.
    colorPicker->SetStyle(ColorPickerStyle::Light());
    colorPicker->SetUIScale(0.78f);
    colorPicker->SetBackgroundColor(lineColour);
    colorPicker->SetShowAlpha(true);
    // The design list top right (circle, square, rectangle, two sliders), and
    // the HSV / HSL / RGB channels under their disclosure row - both as the
    // user left them (folded the first time).
    colorPicker->SetWheelStyle(settings.pickerDesign);
    colorPicker->SetShowWheelStyleSelector(true);
    colorPicker->SetSlidersCollapsible(true, settings.pickerChannelsOpen);
    colorPicker->onWheelStyleChanged = [this](ColorPickerWheelStyle) { RememberColourPicker(); };
    colorPicker->onSlidersExpandedChanged = [this](bool) { RememberColourPicker(); };
    // As tall as its content: the hue ring fills the card's width, and the
    // card and the cards below move up and down as the channels fold or
    // another design is chosen. The height is also the picker's flex basis.
    colorPicker->SetAutoHeight(true);
    // Not stretched: the picker lays its hex field and channel values out to
    // the width it is given, and that is the card's inner width exactly.
    colorPicker->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Start);
    colorPicker->onColorChanged = [this](const Color& c) { fillColour = c; ApplyFillColour(c, true); };
    colorPicker->onColorChanging = [this](const Color& c) { fillColour = c; ApplyFillColour(c, false); };
    colorPicker->onBackgroundChanged = [this](const Color& c) { lineColour = c; RefreshLineWidthPreviews(); ApplyLineColour(c, true); };
    colorPicker->onBackgroundChanging = [this](const Color& c) { lineColour = c; RefreshLineWidthPreviews(); ApplyLineColour(c, false); };
    colourPanel->AddChild(colorPicker);

    // The palettes under the picker: rows of swatches, more added from the
    // gallery behind the "+" at the end of the last row, and a right click
    // sets one entry. Remembered between starts (picker.palettes).
    palettes = CreateColorPaletteManager("ac-palettes", 0, 0, cardInner);
    palettes->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    // Outlined as the picker above them outlines its fields, so a white
    // swatch still shows its edge on the white card.
    const ColorPickerStyle& pickerStyle = colorPicker->GetStyle();
    ColorPaletteManagerStyle paletteStyle = palettes->GetManagerStyle();
    paletteStyle.swatchBorder         = pickerStyle.fieldBorderColor;
    paletteStyle.swatchHoverBorder    = pickerStyle.mutedTextColor;
    paletteStyle.swatchSelectedBorder = pickerStyle.accentColor;
    paletteStyle.accentColor          = pickerStyle.accentColor;
    paletteStyle.editorPickerStyle    = pickerStyle;
    palettes->SetManagerStyle(paletteStyle);
    std::vector<NamedColorPalette> saved;
    if (UltraCanvasColorPaletteManager::ParsePalettes(settings.palettes, saved)) palettes->SetPalettes(saved);
    std::vector<NamedColorPalette> own;
    if (UltraCanvasColorPaletteManager::ParsePalettes(settings.userPalettes, own)) palettes->SetUserPalettes(own);
    palettes->onColorSelected = [this](const Color& c) {
        fillColour = c;
        colorPicker->SetForegroundColor(c, false);
        ApplyFillColour(c, true);
    };
    palettes->onPalettesChanged = [this]() {
        // Only the rows go to the file; another window's other settings stay.
        const std::string rows = UltraCanvasColorPaletteManager::SerializePalettes(palettes->GetPalettes());
        settings.Update([&rows](ArtCreatorSettings& s) { s.palettes = rows; });
    };
    palettes->onUserPalettesChanged = [this]() {
        const std::string own = UltraCanvasColorPaletteManager::SerializePalettes(palettes->GetUserPalettes());
        settings.Update([&own](ArtCreatorSettings& s) { s.userPalettes = own; });
    };
    // A swatch under the pointer floods the picker too, as the rows, so the
    // colour is seen on the whole of the card.
    palettes->onColorHovered = [this](const Color& c) { colorPicker->SetSurfacePreview(c); };
    palettes->onColorHoverEnded = [this]() { colorPicker->ClearSurfacePreview(); };
    colourPanel->AddChild(palettes);
    rightPanel->AddChild(colourPanel);

    // The tools' options are in the option bar under the toolbar
    // (BuildTransformBar), not in a card here: this side is the colours and
    // the layers.

    // ----- fill ramp: with the Fill tool, under the colours -----
    fillPanel = PanelCard("ac-fill", Tr("Gradient"));
    ramp = CreateGradientEditor("ac-ramp", 0, 0, static_cast<int>(cardInner), 46);
    ramp->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    ramp->onStopsChanged = [this]() { ApplyRamp(true); };
    ramp->onStopsChanging = [this]() { ApplyRamp(false); };
    ramp->onSelectionChanged = [this](int i) {
        if (i < 0 || syncingColours) return;
        syncingColours = true;
        colorPicker->SetForegroundColor(ramp->GetSelectedColor(), false);
        syncingColours = false;
    };
    fillPanel->AddChild(ramp);
    rightPanel->AddChild(fillPanel);

    RebuildLinePanel();   // the line's options, in the option bar

    // ----- layers -----
    layersPanel = PanelCard("ac-layers", Tr("Layers"));

    // Flat icon buttons, as UltraPaint's and the Selector's Arrange / Align bars.
    ArtOptionWidgets::AddIconBar(*layersPanel, "ac-layer-buttons", {
        { IconPath("layer-add.svg"), Tr("New layer"), [this]() { RunCommand("layer.new"); } },
        { IconPath("layer-delete.svg"), Tr("Delete layer"), [this]() { RunCommand("layer.delete"); } },
        { IconPath("layer-up.svg"), Tr("Move up"), [this]() { RunCommand("layer.up"); } },
        { IconPath("layer-down.svg"), Tr("Move down"), [this]() { RunCommand("layer.down"); } },
    });

    layerRows = std::make_shared<UltraCanvasContainer>("ac-layer-rows", 0, 0, 0, 0);
    layerRows->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    layerRows->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    layersPanel->AddChild(layerRows);
    rightPanel->AddChild(layersPanel);

    // ----- pages: the active drawing's, under its layers -----
    BuildPageManager();

    // Every card folds to its title (remembered).
    MakeFoldable(colourPanel, "colour");
    MakeFoldable(fillPanel, "gradient");
    MakeFoldable(layersPanel, "layers");

    body->AddChild(rightPanel);
}

void ArtCreatorWindow::RememberColourPicker() {
    // Whichever window changed its picker last is the one remembered; the
    // other settings stay as the file has them (another window may have
    // changed them since this one opened).
    const ColorPickerWheelStyle design = colorPicker->GetWheelStyle();
    const bool open = colorPicker->GetSlidersExpanded();
    settings.Update([design, open](ArtCreatorSettings& s) {
        s.pickerDesign = design;
        s.pickerChannelsOpen = open;
    });
}

void ArtCreatorWindow::BuildStatusBar() {
    statusBar = std::make_shared<UltraCanvasContainer>("ac-status", 0, 0, 0, kStatusHeight);
    statusBar->layout.SetFlexRow().SetFlexGap(16).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    statusBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    statusBar->SetPadding(0, 8);
    statusBar->SetBackgroundColor(Color(228, 228, 232, 255));
    auto mk = [&](const std::string& id, float w, bool grow) {
        auto l = CreateLabel(id, 0, 0, w, kStatusHeight - 2, "");
        l->SetFontSize(11);
        l->layoutItem.SetFlexGrow(grow ? 1.0f : 0.0f).SetFlexShrink(grow ? 1.0f : 0.0f);
        statusBar->AddChild(l);
        return l;
    };
    // Shown while a script is recorded, in front of everything else.
    statusRecording = mk("ac-st-recording", 160, false);
    statusRecording->SetTextColor(Color(190, 20, 20, 255));
    statusRecording->SetVisible(false);
    stopRecording = std::make_shared<UltraCanvasButton>("ac-st-stop", 0, 0, 140, kStatusHeight - 4, Tr("Stop Recording"));
    ButtonStyle stopStyle = stopRecording->GetStyle();
    stopStyle.fontSize = 11.0f;
    stopRecording->SetStyle(stopStyle);
    stopRecording->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    stopRecording->onClick = [this]() { RunCommand("script.stop-recording"); };
    stopRecording->SetVisible(false);
    statusBar->AddChild(stopRecording);
    statusPos = mk("ac-st-pos", 150, false);
    statusPage = mk("ac-st-page", 110, false);   // "Page 3 of 12"
    // As wide as its text (a picture's has its pixels and dpi too): what a
    // short one leaves is the hint's.
    statusSelection = mk("ac-st-sel", 0, false);
    statusSelection->size.width = CSSLayout::Dimension::Auto();
    {
        // and down to nothing, for the zoom buttons
        CSSLayout::BoxConstraints limits = statusSelection->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(0.0f);
        statusSelection->boxConstraints = limits;
    }
    statusHint = mk("ac-st-hint", 0, true);
    // The hint takes the room that is left; with none left the selection's
    // text gives way, the zoom buttons never.
    statusHint->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0.0f));
    statusSelection->layoutItem.SetFlexShrink(1);

    // The zoom, at the right end: out, how much, in; the page, its width,
    // 100 %. The buttons run the View commands.
    zoomBar = std::make_shared<UltraCanvasToolbar>("ac-zoombar", 0, 0, 0, kStatusHeight);
    zoomBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    zoomBar->SetPadding(0);
    ToolbarAppearance app = zoomBar->GetAppearance();
    app.showIconLabels = false;
    app.style = ToolbarStyle::Flat;
    app.iconSize = ToolbarIconSize::Small;
    app.itemSpacing = 2;
    zoomBar->SetAppearance(app);
    const auto add = [this](const std::string& id) {
        const MenuCommand* cmd = commands.Find(id);
        if (!cmd) return;
        auto b = zoomBar->AddButton("ac-st-" + id, "", commands.ResolveIcon(*cmd, 16), [this, id]() { RunCommand(id); });
        b->SetElementSize(kZoomButtonSize);   // a toolbar's own 32 px do not fit here
        b->SetAcceptsFocus(false);            // the keys stay the canvas's: Space + drag pans
        b->SetTooltip(cmd->TooltipText());
    };
    add("view.zoom-out");
    statusZoom = zoomBar->AddLabel("ac-st-zoom", "");
    statusZoom->SetFontSize(11);
    statusZoom->SetAlignment(TextAlignment::Center);
    statusZoom->size.width = CSSLayout::Dimension::Px(kZoomLabelWidth);   // the buttons stay where they are
    add("view.zoom-in");
    zoomBar->AddSeparator("ac-st-zoom-sep");
    add("view.fit-page");
    add("view.fit-width");
    add("view.actual");
    StyleZoomBar();
    statusBar->AddChild(zoomBar);
    window->AddChild(statusBar);
}

void ArtCreatorWindow::StyleZoomBar() {
    if (!zoomBar) return;
    const UltraCanvasTheme& look = UltraCanvasTheme::Current();
    ToolbarAppearance app = ToolbarAppearance::FromTheme(look, zoomBar->GetAppearance());
    app.backgroundColor = Colors::Transparent;   // the status bar's own shows
    zoomBar->SetAppearance(app);
    StyleBarButtons(*zoomBar);
}

void ArtCreatorWindow::InstallShortcuts() {
    window->InstallEventFilter("ac-shortcuts", [this](const UCEvent& e) -> bool {
        if (e.type != UCEventType::KeyDown) return false;
        if (window->GetActivePopupElement()) return false;
        // The file commands still work while a text is typed (it is
        // finished first); every other key is the text's.
        const bool fileKey = e.ctrl && (e.virtualKey == UCKeys::S || e.virtualKey == UCKeys::O ||
                                        e.virtualKey == UCKeys::N || e.virtualKey == UCKeys::E ||
                                        e.virtualKey == UCKeys::Q || e.virtualKey == UCKeys::W);
        // A control of the text bar has the keyboard (a size typed, a font
        // looked up by its first letters): the keys are its, and the text
        // being typed stays open - a shortcut that finished it sent the
        // size to the whole text. Escape gives the keys back to the text.
        if (textBar && textBar->IsVisible() && textBar->HasKeyboardFocus() && !fileKey) {
            if (e.virtualKey == UCKeys::Escape && IsEditingText() && textEditor) {
                textEditor->SetFocus(true);
                return true;
            }
            return false;
        }
        // Typing on the page: Escape, or Ctrl+Enter, finishes the text
        // (Enter starts a new line in it).
        if (IsEditingText() && (e.virtualKey == UCKeys::Escape ||
                                (e.ctrl && (e.virtualKey == UCKeys::Return || e.virtualKey == UCKeys::NumPadEnter)))) {
            CommitTextEdit();
            return true;
        }
        // Ctrl+Tab and Ctrl+Shift+Tab go through the drawings' tabs.
        if (e.ctrl && !e.alt && e.virtualKey == UCKeys::Tab) {
            CmdNextTab(e.shift ? -1 : 1);
            return true;
        }
        if (IsEditingText() && fileKey) return RunShortcut(e);
        if (FocusIsTextEntry(window.get())) return false;
        // Delete is the Shape Editor's own while it is active (its nodes).
        if (!e.ctrl && !e.alt && e.virtualKey == UCKeys::Delete) {
            if (activeTool == ArtToolId::ShapeEditor) return false;
            CmdDelete();
            return true;
        }
        // Ctrl with a letter or digit, and a tool's letter alone: the
        // command whose shortcut that is - the one its menu entry shows.
        if (!e.ctrl && (e.alt || e.shift)) return false;
        return RunShortcut(e);
    }, { UCEventType::KeyDown });
}

// ===========================================================================
// DOCUMENT
// ===========================================================================

void ArtCreatorWindow::NewDrawing(const ArtCreatorPageResult& page, bool inNewTab) {
    if (inNewTab) AddDrawingTab();
    lastPage = page;
    auto doc = std::make_shared<VectorDocument>();
    const double w = page.landscape ? std::max(page.WidthPoints(), page.HeightPoints()) : std::min(page.WidthPoints(), page.HeightPoints());
    const double h = page.landscape ? std::min(page.WidthPoints(), page.HeightPoints()) : std::max(page.WidthPoints(), page.HeightPoints());
    doc->Size = Size2Dd{w, h};
    doc->ViewBox = Rect2Dd{0, 0, w, h};
    doc->AddLayer(Tr("Layer 1"));
    EnsureIds(*doc);
    SetDocument(doc, "");
    canvas->SetRulerUnit(page.PointsPerUnit(), ArtCreatorPageResult::UnitSymbol(page.unit));
    SetIconSize(0);
}

void ArtCreatorWindow::SetDocument(std::shared_ptr<VectorDocument> doc, const std::string& path) {
    SetPages({std::move(doc)}, path);
}

void ArtCreatorWindow::SetPages(std::vector<std::shared_ptr<VectorDocument>> docs, const std::string& path) {
    DropTextEdit();
    if (activeDrawing < 0 || docs.empty()) return;
    DrawingTab& d = *drawings[activeDrawing];
    EndRecordingOf(&d);
    for (auto& page : d.pageList) if (page && page->history) page->history->onChanged = nullptr;
    d.undoSteps.clear();
    d.redoSteps.clear();
    d.pageList.clear();
    for (auto& doc : docs) {
        if (!doc) continue;
        if (doc->ViewBox.width <= 0 || doc->ViewBox.height <= 0)
            doc->ViewBox = Rect2Dd{0, 0, doc->Size.width, doc->Size.height};
        d.pageList.push_back(MakePage(doc));
    }
    d.activePage = 0;
    ArtDrawingPage& first = *d.pageList.front();
    document = first.document;
    selection = first.selection;
    history = first.history.get();
    activeLayerIndex = first.activeLayerIndex;
    toolContext.selection = selection.get();
    toolContext.history = history;
    documentPath = path;
    modified = false;
    canvas->SetSelection(selection);
    canvas->SetDocument(document);
    canvas->ClearGuides();
    canvas->ZoomToPage();
    RebuildPageManager();
    // A new tab's switch ends here, now there is a drawing to start the tool on.
    if (toolIdle) { toolIdle = false; SelectTool(activeTool); }
    RebuildLayerPanel();
    RefreshCommandStates();
    UpdateTitle();
    UpdateStatus();
    RefreshTransformBar();
}

// Every vector format goes through the FileLoader, which reads into and
// writes from the shared VectorStorage model with the Vector plugin's
// converters (registered in main.cpp). Without the plugin the lists are empty
// and Open / Save say so.
std::vector<std::string> ArtCreatorWindow::OpenableExtensions() {
    // The drawings, and the word-processing documents opened as pages.
    return UltraCanvasFileLoader::GetVectorPagesLoadExtensions();
}

std::vector<std::string> ArtCreatorWindow::SaveableExtensions() {
    return UltraCanvasFileLoader::GetVectorSaveExtensions();
}

bool ArtCreatorWindow::OpenFile(const std::string& path) {
    // A drawing open already comes forward rather than opening twice.
    if (!path.empty()) {
        const std::string wanted = NormalizePath(path);
        for (int i = 0; i < static_cast<int>(drawings.size()); ++i) {
            const std::string& open = i == activeDrawing ? documentPath : drawings[i]->documentPath;
            if (!open.empty() && NormalizePath(open) == wanted) {
                SwitchToTab(i);
                if (statusHint) statusHint->SetText(TrF("{0} is open already", FileNameOf(path)));
                return true;
            }
        }
    }
    std::string error;
    std::vector<std::string> warnings;
    // Every page: XAR's spreads, a PDF's pages, a word-processing
    // document's pages as it prints; any other drawing is its one page.
    auto docs = UltraCanvasFileLoader::LoadVectorPages(path, error, &warnings);
    if (docs.empty()) {
        std::string msg = error + "\n" + path;
        const auto readable = OpenableExtensions();
        if (!readable.empty() && !UltraCanvasFileLoader::CanLoadVectorPages(path)) {
            msg += "\n" + Tr("This build opens:");
            for (const auto& e : readable) msg += " " + e;
        }
        UltraCanvasDialogManager::ShowError(msg, Tr("Open"), nullptr, window.get());
        return false;
    }
    for (auto& doc : docs) {
        if (doc->Layers.empty()) doc->AddLayer(Tr("Layer 1"));
        EnsureIds(*doc);
    }
    // A tab of its own - unless the one shown holds a new drawing nobody
    // has touched, which the file takes the place of.
    if (!ActiveTabIsPristine()) AddDrawingTab();
    // A document that is not a drawing (a .docx) names the tab, but Save
    // asks where to put the drawing (CmdSave).
    SetPages(std::move(docs), path);
    canvas->SetRulerUnit(lastPage.PointsPerUnit(), ArtCreatorPageResult::UnitSymbol(lastPage.unit));
    // A square page of one of the icon sizes - 24 x 24, the way icons are
    // saved as SVG - opens in icon mode at that size.
    int openedIcon = 0;
    const Rect2Dd vb = document->ViewBox;
    for (int n : ArtIconSizes())
        if (PageCount() == 1 && std::fabs(vb.width - n) < 1e-6 && std::fabs(vb.height - n) < 1e-6) openedIcon = n;
    SetIconSize(openedIcon);
    if (statusHint) {
        std::string s = PageCount() > 1 ? TrF("Opened {0}: {1} pages", FileNameOf(path), PageCount())
                                        : TrF("Opened {0}", FileNameOf(path));
        if (!warnings.empty())
            s += "  (" + TrN("1 reader note", "{n} reader notes", static_cast<long long>(warnings.size())) + ": " + warnings.front() + ")";
        statusHint->SetText(s);
    }
    return true;
}

bool ArtCreatorWindow::SaveToPath(const std::string& path, const FileSaveImageSize& size, bool asCopy) {
    if (!document) return false;
    std::string error;
    std::vector<std::string> warnings;
    // Every type through FileLoader. A format with pages (XAR, PDF) keeps
    // every page; a bitmap is the page shown, drawn at `size`; any other
    // vector format keeps one page, so a drawing of several saves the page
    // shown there as a copy - the drawing stays the file it was.
    const bool bitmap = UltraCanvasFileLoader::CanSaveImage(path) &&
                        !UltraCanvasFileLoader::CanLoadVectorDocument(path);
    const bool allPages = !bitmap && UltraCanvasFileLoader::CanSaveVectorPages(path);
    const bool onePageOfMany = !bitmap && !allPages && PageCount() > 1;
    if (onePageOfMany) asCopy = true;
    const bool ok = allPages
        ? UltraCanvasFileLoader::SaveVectorPages(PageDocuments(), path, error, &warnings)
        : UltraCanvasFileLoader::SaveVectorDocument(*document, path, size, error, &warnings);
    if (!ok) {
        UltraCanvasDialogManager::ShowError(error + "\n" + path, Tr("Save"), nullptr, window.get());
        return false;
    }
    // Only a format that keeps the drawing editable becomes the document's
    // file - and never an export, which is a copy: the drawing stays the
    // file it was (an exported PDF had become it, and the next Save wrote
    // the PDF again instead of the drawing).
    if (!asCopy && UltraCanvasFileLoader::CanLoadVectorDocument(path)) {
        documentPath = path;
        modified = false;
        if (activeDrawing >= 0) drawings[activeDrawing]->untitledNumber = 0;
    }
    UpdateTitle();
    if (statusHint && UltraCanvasFileLoader::CanSaveImage(path)) {
        const Size2Di pixels = size.IsOriginal() ? UltraCanvasFileLoader::GetVectorDocumentPixelSize(*document)
                                                 : Size2Di(size.width, size.height);
        statusHint->SetText(TrF("Exported {0} at {1} x {2} px", FileNameOf(path), pixels.width, pixels.height));
    } else if (statusHint && onePageOfMany) {
        statusHint->SetText(TrF("{0} keeps one page: page {1} was saved as a copy. Save as XAR or PDF to keep every page.",
                                FileNameOf(path), ActivePageIndex() + 1));
    } else if (statusHint) {
        std::string s = asCopy ? TrF("Exported {0}", FileNameOf(path)) : TrF("Saved {0}", FileNameOf(path));
        if (!warnings.empty())
            s += "  (" + TrN("1 writer note", "{n} writer notes", static_cast<long long>(warnings.size())) + ": " + warnings.front() + ")";
        statusHint->SetText(s);
    }
    return true;
}

void ArtCreatorWindow::ShowDialog(const std::shared_ptr<UltraCanvasWindow>& dialog) {
    if (!dialog) return;
    dialog->Create();
    if (window) {
        dialog->SetTransientParent(window.get());
        dialog->CenterOnParent(window.get());
    }
    dialog->Show();
}

void ArtCreatorWindow::ConfirmDiscard(const std::string& question, const std::function<void()>& proceed) {
    UltraCanvasDialogManager::ShowConfirmation(question, "ArtCreator", [proceed](bool yes) { if (yes) proceed(); }, window.get());
}

void ArtCreatorWindow::OnDocumentChanged() {
    // A cancelled edit - a click on an object that moved nothing, a drag
    // given up - puts back the drawing as it was: it is no more changed than
    // before. Everything below still follows, as its content was replaced.
    if (!history || history->LastChange() != VectorHistory::Change::Cancel) modified = true;
    if (selection && document) selection->Rebind(*document);
    if (activeLayerIndex >= static_cast<int>(document->Layers.size())) activeLayerIndex = std::max(0, static_cast<int>(document->Layers.size()) - 1);
    beforePreview.clear();
    if (recorder) recorder->DocumentChanged();
    if (!scriptRunning) RefreshDrawing();
}

void ArtCreatorWindow::RefreshDrawing() {
    canvas->Refresh();
    RebuildLayerPanel();
    RefreshCommandStates();
    UpdateTitle();
    UpdateStatus();
    RefreshIconPreview();
    RefreshTransformBar();
    RefreshActiveThumbnail();
    if (auto* t = ActiveTool()) t->OnSelectionChanged(toolContext);
}

void ArtCreatorWindow::OnSelectionChanged() {
    if (scriptRunning) return;
    SyncColourPanelFromSelection();
    SyncLinePanelFromSelection();
    RefreshTransformBar();
    if (auto* t = ActiveTool()) t->OnSelectionChanged(toolContext);
    UpdateToolCards();   // the Line card follows a selected line
    if (activeTool == ArtToolId::Text && !IsEditingText()) SyncTextBar();   // the selected text's attributes
    UpdateStatus();
    RefreshCommandStates();   // what needs a selection follows it
}

void ArtCreatorWindow::UpdateTitle() {
    UpdateTabTitle(activeDrawing);
    if (!window) return;
    std::string t = TabTitle(activeDrawing);
    if (modified) t = "*" + t;
    window->SetWindowTitle(t + " - ArtCreator " ARTCREATOR_VERSION);
}

void ArtCreatorWindow::UpdateStatus() {
    if (!document || !statusPos) return;
    char buf[160];
    // In icon mode positions and sizes are in the icon's pixels.
    const bool icon = iconSize > 0 && IconPixel() > 0;
    const double k = icon ? IconPixel() : lastPage.PointsPerUnit();
    const char* unit = icon ? "px" : ArtCreatorPageResult::UnitSymbol(lastPage.unit);
    if (pointerInside) std::snprintf(buf, sizeof(buf), "%.1f, %.1f %s", pointerX / k, pointerY / k, unit);
    else std::snprintf(buf, sizeof(buf), "--, --");
    statusPos->SetText(buf);
    std::snprintf(buf, sizeof(buf), "%.0f %%", canvas->GetZoom() * 100.0);
    statusZoom->SetText(buf);
    if (statusPage) statusPage->SetText(TrF("Page {0} of {1}", ActivePageIndex() + 1, std::max(1, PageCount())));
    std::string selText;
    if (selection->Empty()) selText = Tr("Nothing selected");
    else if (selection->Count() == 1) {
        const Rect2Dd b = selection->Bounds();
        std::snprintf(buf, sizeof(buf), "  %.1f x %.1f %s", b.width / k, b.height / k, unit);
        selText = ElementKindName(*selection->First()) + buf;
        // A picture's pixels, and how finely it lies on the page.
        if (auto image = SelectedPicture()) {
            auto it = pictureSizes.find(image.get());
            if (it == pictureSizes.end() || it->second.first != image->Source.size()) {
                Size2Di px(0, 0);
                std::vector<uint8_t> bytes;
                std::string mime;
                if (PictureBytesOf(*image, bytes, mime))
                    if (auto decoded = UCImage::LoadFromMemory(bytes)) px = Size2Di(decoded->GetWidth(), decoded->GetHeight());
                if (pictureSizes.size() > 64) pictureSizes.clear();
                it = pictureSizes.insert_or_assign(image.get(), std::make_pair(image->Source.size(), px)).first;
            }
            const Size2Di px = it->second.second;
            if (px.width > 0 && image->Bounds.width > 0) {
                const long dpi = std::lround(px.width / (image->Bounds.width / 72.0));
                selText += "  " + TrF("({0} x {1} px, {2} dpi)", px.width, px.height, dpi);
            }
        }
    } else selText = TrN("1 object selected", "{n} objects selected", static_cast<long long>(selection->Count()));
    statusSelection->SetText(selText);
}

std::shared_ptr<VectorLayer> ArtCreatorWindow::ActiveLayer() const {
    if (!document || document->Layers.empty()) return nullptr;
    const int i = std::clamp(activeLayerIndex, 0, static_cast<int>(document->Layers.size()) - 1);
    return document->Layers[i];
}

void ArtCreatorWindow::SetActiveLayer(int index) {
    if (!document) return;
    activeLayerIndex = std::clamp(index, 0, std::max(0, static_cast<int>(document->Layers.size()) - 1));
    RebuildLayerPanel();
}

void ArtCreatorWindow::Reselect(const std::vector<std::string>& ids) {
    if (!document) return;
    std::vector<ElementPtr> fresh;
    for (const auto& id : ids) if (auto e = document->FindElementById(id)) fresh.push_back(e);
    selection->Set(fresh);
}

// ===========================================================================
// FILE COMMANDS
// ===========================================================================

void ArtCreatorWindow::CmdNew() {
    auto dlg = std::make_shared<ArtCreatorPageDialog>(lastPage, false);
    // The new drawing opens in a tab of its own: nothing open is replaced.
    dlg->onAccept = [this](const ArtCreatorPageResult& r) { NewDrawing(r); };
    ShowDialog(dlg);
}

void ArtCreatorWindow::CmdNewWindow() { OpenWindow({}); }

void ArtCreatorWindow::CmdOpen() {
    const auto exts = OpenableExtensions();
    if (exts.empty()) { OpenFile(""); return; }
    FileDialogOptions opts;
    // One filter with every type FileLoader reads as a drawing: no list of
    // this program's own beside it.
    opts.SetTitle(Tr("Open drawing"))
        .AddFilter(Tr("Drawings"), exts)
        .AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult r, const std::string& path) {
        if (r != DialogResult::OK || path.empty()) return;
        OpenFile(path);   // in a tab of its own: nothing open is replaced
    });
}

void ArtCreatorWindow::CmdSave() {
    if (!document) return;
    if (documentPath.empty()) { CmdSaveAs(); return; }
    // A drawing of several pages opened from a one-page format, and one
    // opened from a document that is not a drawing (a .docx), are saved
    // where they are kept: Save As, on XAR.
    if (!UltraCanvasFileLoader::CanSaveVectorPages(documentPath) &&
        (PageCount() > 1 || !UltraCanvasFileLoader::CanLoadVectorDocument(documentPath))) { CmdSaveAs(); return; }
    SaveToPath(documentPath);
}

void ArtCreatorWindow::CmdSaveAs() {
    if (!document) return;
    FileDialogOptions opts;
    std::string def = documentPath.empty() ? "untitled.xar" : FileNameOf(documentPath);
    // Several pages go to XAR, Xara's own format, unless the file already
    // is one that keeps them.
    if (!documentPath.empty() && !UltraCanvasFileLoader::CanSaveVectorPages(documentPath) &&
        (PageCount() > 1 || !UltraCanvasFileLoader::CanLoadVectorDocument(documentPath)))
        def = PathToUtf8(PathFromUtf8(documentPath).stem()) + ".xar";
    // FileLoader's types: every vector writer this build has, each under
    // its name, the proposed name's first - no list kept here, so a writer
    // a plugin adds is offered at once. (Bitmap types are Export's.)
    opts.SetTitle(Tr("Save drawing as")).SetDefaultFileName(def);
    UltraCanvasFileLoader::AddVectorDocumentSaveTypes(opts, *document, false);
    opts.AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult r, const std::string& path) {
        // The dialog hands back the name with the chosen type's extension.
        if (r != DialogResult::OK || path.empty()) return;
        SaveToPath(path);
    });
}

void ArtCreatorWindow::CmdExport() {
    if (!document) return;
    FileDialogOptions opts;
    // An icon is exported as a picture at its size; a drawing as a PDF.
    const std::string ext = iconSize > 0 ? ".png" : ".pdf";
    std::string def = documentPath.empty() ? "untitled" + ext : PathToUtf8(PathFromUtf8(documentPath).stem()) + ext;
    // FileLoader's types: every vector writer and every bitmap type this
    // build writes, the proposed name's first, and the page's size, so a
    // bitmap type's Settings offer any size - a drawing has no pixel size
    // and is drawn sharp at any.
    opts.SetTitle(Tr("Export drawing")).SetDefaultFileName(def);
    UltraCanvasFileLoader::AddVectorDocumentSaveTypes(opts, *document);
    if (iconSize > 0) opts.SetDrawingSize(iconSize, IconRasterHeight());
    opts.SetPicturePixels(UltraCanvasFileLoader::DrawingPixels(document));   // the Settings' preview
    opts.AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult r, const std::string& path,
                                                       const FileSaveImageSize& size) {
        // The dialog hands back the name with the chosen type's extension,
        // and with Cancel the one whose settings were given up.
        if (r != DialogResult::OK) {
            if (!path.empty() && statusHint) statusHint->SetText(TrF("{0} was not exported", FileNameOf(path)));
            return;
        }
        if (path.empty() || !document) return;
        FileSaveImageSize at = size;
        if (iconSize > 0 && at.IsOriginal()) { at.width = iconSize; at.height = IconRasterHeight(); }
        SaveToPath(path, at, true);
    });
}

void ArtCreatorWindow::CmdDocumentSetup() {
    if (!document) return;
    ArtCreatorPageResult cur = lastPage;
    cur.width = document->Size.width / cur.PointsPerUnit();
    cur.height = document->Size.height / cur.PointsPerUnit();
    cur.landscape = document->Size.width > document->Size.height;
    auto dlg = std::make_shared<ArtCreatorPageDialog>(cur, true);
    dlg->onAccept = [this](const ArtCreatorPageResult& r) {
        lastPage = r;
        const double w = r.landscape ? std::max(r.WidthPoints(), r.HeightPoints()) : std::min(r.WidthPoints(), r.HeightPoints());
        const double h = r.landscape ? std::min(r.WidthPoints(), r.HeightPoints()) : std::max(r.WidthPoints(), r.HeightPoints());
        history->Record(Tr("Document Setup"), [&]() {
            document->Size = Size2Dd{w, h};
            document->ViewBox = Rect2Dd{0, 0, w, h};
        });
        canvas->SetRulerUnit(r.PointsPerUnit(), ArtCreatorPageResult::UnitSymbol(r.unit));
        SetIconSize(iconSize);   // the pixel grid of the new page
        canvas->ZoomToPage();
    };
    ShowDialog(dlg);
}

void ArtCreatorWindow::CmdQuit() {
    CommitTextEdit();
    int unsaved = 0;
    for (const auto& editor : OpenWindows()) if (editor) unsaved += editor->UnsavedDrawingCount();
    auto go = []() { if (auto* app = UltraCanvasApplication::GetInstance()) app->RequestExit(); };
    if (unsaved == 0) { go(); return; }
    ConfirmDiscard(TrN("A drawing has unsaved changes. Quit anyway?",
                       "{n} drawings have unsaved changes. Quit anyway?", unsaved), go);
}

void ArtCreatorWindow::StyleTabStrip() {
    if (tabStrip) ApplyTabDesign(*tabStrip, settings.tabDesign);
}

void ArtCreatorWindow::SetTabDesign(TabDesign design) {
    settings.tabDesign = design;
    StyleTabStrip();
    if (auto picker = tabDesigns.lock()) SetPickedTabDesign(*picker, design);
}

void ArtCreatorWindow::CmdSettings() {
    using namespace SettingsPageKit;
    constexpr const char* kPageDisplay = "display";
    constexpr const char* kPageTabStyle = "display/tabs";
    if (settingsWindow && settingsWindow->IsOpen()) {
        settingsWindow->window->RaiseAndFocus();
        return;
    }
    settingsWindow = std::make_shared<UltraCanvasSettingsWindow>();
    SettingsWindowOptions options;
    options.height = 690;   // every tab design in view at once
    options.closeLabel = Tr("Close");
    if (!settingsWindow->Create(window.get(), Tr("ArtCreator - Settings"), options)) {
        settingsWindow.reset();
        return;
    }
    // Saved at once; the windows of one application look alike, and none of
    // them goes on with the design it opened with.
    auto choose = [this](TabDesign design) {
        settings.Update([design](ArtCreatorSettings& s) { s.tabDesign = design; });
        SetTabDesign(design);
        for (const auto& editor : OpenWindows())
            if (editor && editor.get() != this) editor->SetTabDesign(design);
    };
    settingsWindow->AddSection(kPageDisplay, Tr("Display"));
    settingsWindow->AddTreeNode(kPageDisplay, kPageTabStyle, Tr("Tab style"));
    TabDesignPickerOptions examples;
    examples.titles = { "logo.svg", "flyer.svg", "map.svg" };   // what the strip shows: file names
    examples.showUnsavedDot = true;
    const TabDesignPage tabStyle = MakeTabDesignPage("ac-settings-tabs", settings.tabDesign, choose, examples);
    tabDesigns = tabStyle.designs;
    settingsWindow->AddPage(kPageTabStyle, tabStyle.page);
    settingsWindow->resets[kPageTabStyle] = PageReset{ Tr("Restore defaults"), 170,
                                                       [choose]() { choose(ArtCreatorSettings::kDefaultTabDesign); } };
    settingsWindow->Finish(kPageTabStyle);
    settingsWindow->SelectPage(kPageTabStyle);
}

void ArtCreatorWindow::CloseSettings() {
    if (settingsWindow && settingsWindow->IsOpen()) settingsWindow->window->Close();
}

void ArtCreatorWindow::CmdAbout() {
    UltraCanvasDialogManager::ShowInformation(
            std::string("ArtCreator ") + ARTCREATOR_VERSION + "\n\n" +
            Tr("Vector drawing editor on the UltraCanvas framework:\n"
               "VectorStorage::VectorDocument, the VectorEdit layer, UltraCanvasVectorCanvas,\n"
               "and the Vector plugin's converters for SVG, XAR, PDF, AI, EPS, CDR, EMF, WMF, DXF and DWG."),
            Tr("About ArtCreator"), nullptr, window.get());
}

// ===========================================================================
// EDIT COMMANDS
// ===========================================================================

void ArtCreatorWindow::CmdUndo() { CommitTextEdit(); UndoStep(); }
void ArtCreatorWindow::CmdRedo() { CommitTextEdit(); RedoStep(); }

void ArtCreatorWindow::CmdCopy() {
    clipboard.clear();
    const auto ordered = SortByDrawingOrder(selection->Elements());
    for (const auto& e : ordered) if (e) clipboard.push_back(e->Clone());
    pasteCount = 0;
    PutPictureOnSystemClipboard(ordered);
    if (statusHint && !clipboard.empty()) statusHint->SetText(TrN("1 object copied", "{n} objects copied", static_cast<long long>(clipboard.size())));
}

// Copy used to keep the objects to itself, so nothing copied here could be
// pasted in another program. The system clipboard now gets their picture -
// what a paint program, a word processor or a chat takes - at a pixel a
// point, the size UltraPaint renders a drawing at.
void ArtCreatorWindow::PutPictureOnSystemClipboard(const std::vector<ElementPtr>& elements) {
    clipboardPng.clear();
    if (!document || elements.empty()) return;
    std::string error;
    auto layer = RasterizeVectorElements(*document, elements, 1.0, error);
    if (!layer) {
        debugOutput << "ArtCreator: the copy has no picture for other programs: " << error << std::endl;
        return;
    }
    ClipboardDib::RgbaImage image;
    image.width = layer->GetWidth();
    image.height = layer->GetHeight();
    image.pixels.resize(static_cast<size_t>(image.width) * image.height * 4);
    for (int y = 0; y < image.height; ++y) {
        std::copy_n(layer->Row(y), static_cast<size_t>(image.width) * 4,
                    image.pixels.data() + static_cast<size_t>(y) * image.width * 4);
    }
    std::vector<uint8_t> png;
    if (!ClipboardDib::EncodePng(image, png)) return;
    if (auto* cb = GetClipboard(); cb && cb->SetImage(png, "image/png")) clipboardPng = std::move(png);
}

void ArtCreatorWindow::CmdCut() {
    if (selection->Empty()) return;
    CmdCopy();
    CmdDelete();
}

// What was copied last wins. A picture another program put on the system
// clipboard becomes an image object; so does an image file copied in a file
// manager (UltraFiler, Explorer, Finder), and a drawing file comes in as a
// group. This window's own copy comes back as the objects themselves, not
// as their picture. Paste used to read only the in-app copy, so a picture
// or a file copied anywhere else pasted nothing.
void ArtCreatorWindow::CmdPaste() {
    if (!document) return;
    if (PasteFromSystemClipboard()) return;
    PasteCopiedElements();
}

bool ArtCreatorWindow::PasteFromSystemClipboard() {
    auto* cb = GetClipboard();
    if (!cb) return false;
    std::vector<uint8_t> bytes;
    std::string format;
    if (cb->GetImage(bytes, format) && !bytes.empty()) {
        if (!clipboard.empty() && bytes == clipboardPng) return false;   // our own copy
        if (PlacePicture(std::move(bytes), format, Tr("the picture"))) return true;
    }
    std::vector<std::string> files;
    if (cb->GetFiles(files)) {
        for (const auto& file : files) {
            if (UltraCanvasFileLoader::CanLoadVectorDocument(file)) return PlaceDrawingFile(file);
            if (IsPictureFile(file)) {
                std::ifstream in(PathFromUtf8(file), std::ios::binary);
                std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                if (data.empty()) {
                    UltraCanvasDialogManager::ShowError(TrF("Could not read {0}", file), Tr("Paste"), nullptr, window.get());
                    return true;   // answered: the file was what the clipboard held
                }
                return PlacePicture(std::move(data), PictureMimeOf(file), FileNameOf(file));
            }
        }
    }
    return false;
}

// A picture from the clipboard, in the middle of the page.
bool ArtCreatorWindow::PlacePicture(std::vector<uint8_t> bytes, std::string mimeType, const std::string& what) {
    ArtPicture picture;
    if (!PreparePicture(std::move(bytes), std::move(mimeType), what, picture)) {
        if (statusHint) statusHint->SetText(TrF("Could not read {0} on the clipboard", what));
        return false;
    }
    return PlacePictureAt(picture, std::nullopt, Tr("Paste picture"));
}

// A drawing file copied in a file manager: its visible layers' objects, as
// one group in the middle of the page. Gradients, clip paths and symbols it
// defines come along unless the drawing already has one of that name.
bool ArtCreatorWindow::PlaceDrawingFile(const std::string& path, std::optional<Point2Dd> centre) {
    std::string error;
    auto incoming = UltraCanvasFileLoader::LoadVectorDocument(path, error);
    if (!incoming) {
        UltraCanvasDialogManager::ShowError(error + "\n" + path, Tr("Paste"), nullptr, window.get());
        return true;   // answered: the file was what the clipboard held
    }
    auto group = std::make_shared<VectorGroup>();
    for (const auto& layer : incoming->Layers) {
        if (!layer || !layer->Visible) continue;
        for (const auto& child : layer->Children) if (child) group->AddChild(child);
    }
    if (group->Children.empty()) {
        if (statusHint) statusHint->SetText(TrF("{0} has nothing to paste", FileNameOf(path)));
        return true;
    }
    RenewIds(group);
    // centre what it draws on the page, or on the point given
    const Rect2Dd box = group->GetBoundingBox();
    const Rect2Dd page = document->ViewBox;
    const Point2Dd c = centre ? *centre : Point2Dd(page.x + page.width / 2, page.y + page.height / 2);
    if (box.width >= 0 && box.height >= 0) {
        TranslateElements({group}, c.x - box.width / 2 - box.x, c.y - box.height / 2 - box.y);
    }
    PlaceElement(group, Tr("Paste drawing"), [&]() {
        for (const auto& [id, definition] : incoming->Definitions) {
            if (definition && !document->Definitions.count(id)) document->Definitions[id] = definition;
        }
    });
    if (statusHint) statusHint->SetText(TrF("Pasted {0}", FileNameOf(path)));
    return true;
}

// One undo step that adds the element to the active layer and selects it.
void ArtCreatorWindow::PlaceElement(const ElementPtr& element, const std::string& label,
                                    const std::function<void()>& alongside) {
    auto layer = ActiveLayer();
    if (!layer || !element) return;
    if (element->Id.empty()) element->Id = GenerateId();
    history->Record(label, [&]() {
        if (alongside) alongside();
        layer->AddChild(element);
    });
    Reselect({element->Id});
}

// ===========================================================================
// PICTURES: import, drop, bitmap fills, trace, convert to bitmap
// ===========================================================================

std::vector<std::string> ArtCreatorWindow::PictureExtensions() {
    return UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::Bitmap);
}

bool ArtCreatorWindow::PreparePicture(std::vector<uint8_t> bytes, std::string mimeType, const std::string& name,
                                      ArtPicture& out) {
    if (bytes.empty()) return false;
    if (mimeType != "image/png" && mimeType != "image/jpeg" && mimeType != "image/gif" && mimeType != "image/webp") {
#ifdef HAS_LIBVIPS
        try {
            std::vector<uint8_t> png = PixelFX::FileIO::SaveToBuffer(PixelFX::FileIO::LoadFromMemory(bytes, ""), ".png");
            if (!png.empty()) {
                bytes = std::move(png);
                mimeType = "image/png";
            }
        } catch (...) {}
#endif
    }
    auto decoded = UCImage::LoadFromMemory(bytes);
    if (!decoded || decoded->GetWidth() <= 0 || decoded->GetHeight() <= 0) return false;
    out.width = decoded->GetWidth();
    out.height = decoded->GetHeight();
    out.mimeType = mimeType;
    out.source = "data:" + mimeType + ";base64," + Base64Encode(bytes, false);
    out.name = name;
    return true;
}

bool ArtCreatorWindow::LoadPictureFile(const std::string& path, ArtPicture& out, bool quiet) {
    const FileBytesResult r = UltraCanvasFileLoader::LoadFile(path);
    if (!r.success || r.bytes.empty()) {
        if (!quiet) UltraCanvasDialogManager::ShowError(TrF("Could not read {0}", path) + (r.error.empty() ? "" : "\n" + r.error),
                                                        Tr("Picture"), nullptr, window.get());
        return false;
    }
    if (!PreparePicture(r.bytes, PictureMimeOf(path), FileNameOf(path), out)) {
        if (!quiet) UltraCanvasDialogManager::ShowError(TrF("{0} is not a picture this build can read", FileNameOf(path)),
                                                        Tr("Picture"), nullptr, window.get());
        return false;
    }
    return true;
}

// A picture as an image object at a pixel a point - shrunk to the page when
// it is larger - centred where it was dropped, or in the middle of the page.
bool ArtCreatorWindow::PlacePictureAt(const ArtPicture& picture, std::optional<Point2Dd> centre, const std::string& label) {
    if (!document || !picture.Valid()) return false;
    double w = picture.width, h = picture.height;
    const Rect2Dd page = document->ViewBox;
    if (page.width > 0 && page.height > 0 && (w > page.width || h > page.height)) {
        const double k = std::min(page.width / w, page.height / h);
        w *= k;
        h *= k;
    }
    const Point2Dd c = centre ? *centre : Point2Dd(page.x + page.width / 2, page.y + page.height / 2);
    auto image = std::make_shared<VectorImage>();
    image->Bounds = Rect2Dd(c.x - w / 2, c.y - h / 2, w, h);
    image->MimeType = picture.mimeType;
    image->Source = picture.source;
    PlaceElement(image, label);
    if (statusHint) {
        statusHint->SetText(TrF("Placed {0} ({1} x {2} pixels)", picture.name.empty() ? Tr("the picture") : picture.name,
                                picture.width, picture.height));
    }
    return true;
}

void ArtCreatorWindow::OnFilesDropped(const std::vector<std::string>& files, const Point2Dd& at) {
    CommitTextEdit();
    // With the Fill tool, a picture dropped on a shape fills it (Xara's
    // drop on an object).
    ElementPtr fillTarget;
    if (ActiveTool() && ActiveTool()->id == ArtToolId::Fill && canvas) {
        auto hit = canvas->HitTest(at, 4.0);
        if (hit && hit->element && !IsGroupType(hit->element->Type) && hit->element->Type != VectorElementType::Image)
            fillTarget = hit->element;
    }
    Point2Dd place = at;
    for (const auto& f : files) {
        if (IsPictureFile(f) && document) {
            ArtPicture picture;
            if (!LoadPictureFile(f, picture)) continue;
            if (fillTarget) {
                history->Record(Tr("Bitmap fill"), [&]() { ArtApplyBitmapFill(*fillTarget, picture); });
                toolOptions.fillPicture = picture;
                Reselect({fillTarget->Id});
                RebuildToolOptions();
                if (statusHint) statusHint->SetText(TrF("Filled with {0}", picture.name));
                fillTarget = nullptr;   // one shape, one picture; the rest are placed
                continue;
            }
            PlacePictureAt(picture, place, Tr("Drop picture"));
            // the next picture of the same drop a little further on
            place = Point2Dd(place.x + 20, place.y + 20);
        } else {
            OpenFile(f);   // a drawing: a tab of its own
        }
    }
}

void ArtCreatorWindow::ChoosePicture(std::function<void(const ArtPicture&)> done) {
    const auto exts = PictureExtensions();
    FileDialogOptions opts;
    opts.SetTitle(Tr("Choose picture"))
        .AddFilter(Tr("Pictures"), exts)
        .AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::OpenFileDialog(opts, [this, done](DialogResult r, const std::string& path) {
        if (r != DialogResult::OK || path.empty()) return;
        ArtPicture picture;
        if (LoadPictureFile(path, picture) && done) done(picture);
    });
}

void ArtCreatorWindow::CmdImport() {
    if (!document) return;
    std::vector<std::string> exts = PictureExtensions();
    const auto drawings = OpenableExtensions();
    exts.insert(exts.end(), drawings.begin(), drawings.end());
    FileDialogOptions opts;
    opts.SetTitle(Tr("Import into the drawing"))
        .AddFilter(Tr("Pictures and drawings"), exts)
        .AddFilter(Tr("Pictures"), PictureExtensions())
        .AddFilter(Tr("Drawings"), drawings)
        .AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult r, const std::string& path) {
        if (r != DialogResult::OK || path.empty() || !document) return;
        // Into this drawing, in the middle of the page - unlike Open, which
        // gives a drawing a tab of its own.
        if (IsPictureFile(path)) {
            ArtPicture picture;
            if (LoadPictureFile(path, picture)) PlacePictureAt(picture, std::nullopt, Tr("Import picture"));
        } else if (UltraCanvasFileLoader::CanLoadVectorDocument(path)) {
            PlaceDrawingFile(path);
        } else {
            UltraCanvasDialogManager::ShowError(TrF("{0} is neither a picture nor a drawing this build reads", FileNameOf(path)),
                                                Tr("Import"), nullptr, window.get());
        }
    });
}

void ArtCreatorWindow::CmdFillWithPicture() {
    if (!document || selection->Empty()) {
        if (statusHint) statusHint->SetText(Tr("Select the shapes to fill with a picture"));
        return;
    }
    std::vector<std::string> ids;
    for (const auto& e : selection->Elements()) if (e) ids.push_back(e->Id);
    ChoosePicture([this, ids](const ArtPicture& picture) {
        if (!document) return;
        std::vector<ElementPtr> targets;
        for (const auto& id : ids) {
            auto e = document->FindElementById(id);
            if (e && !IsGroupType(e->Type) && e->Type != VectorElementType::Image) targets.push_back(e);
        }
        if (targets.empty()) {
            if (statusHint) statusHint->SetText(Tr("Groups and pictures take no bitmap fill: select shapes"));
            return;
        }
        history->Record(Tr("Fill with picture"), [&]() { for (auto& e : targets) ArtApplyBitmapFill(*e, picture); });
        toolOptions.fillPicture = picture;
        Reselect(ids);
        RebuildToolOptions();
    });
}

std::shared_ptr<VectorImage> ArtCreatorWindow::SelectedPicture() const {
    if (!selection || selection->Count() != 1) return nullptr;
    auto e = selection->First();
    if (!e || e->Type != VectorElementType::Image) return nullptr;
    return std::static_pointer_cast<VectorImage>(e);
}

bool ArtCreatorWindow::PictureBytesOf(const VectorImage& image, std::vector<uint8_t>& bytes, std::string& mimeType) {
    mimeType = image.MimeType;
    if (!image.EmbeddedData.empty()) {
        bytes = image.EmbeddedData;
    } else if (image.Source.compare(0, 5, "data:") == 0) {
        const size_t comma = image.Source.find(',');
        if (comma == std::string::npos) return false;
        const std::string header = image.Source.substr(5, comma - 5);
        if (header.find(";base64") == std::string::npos) return false;
        if (mimeType.empty()) mimeType = header.substr(0, header.find(';'));
        bytes = Base64Decode(image.Source.substr(comma + 1));
    } else if (!image.Source.empty()) {
        const FileBytesResult r = UltraCanvasFileLoader::LoadFile(image.Source);
        if (!r.success) return false;
        bytes = r.bytes;
        if (mimeType.empty()) mimeType = PictureMimeOf(image.Source);
    }
    if (mimeType.empty()) mimeType = "image/png";
    return !bytes.empty();
}

void ArtCreatorWindow::CmdReplacePicture() {
    auto image = SelectedPicture();
    if (!image) { if (statusHint) statusHint->SetText(Tr("Select one picture to replace")); return; }
    const std::string id = image->Id;
    ChoosePicture([this, id](const ArtPicture& picture) {
        if (!document) return;
        auto e = document->FindElementById(id);
        if (!e || e->Type != VectorElementType::Image) return;
        auto* img = static_cast<VectorImage*>(e.get());
        // The new picture keeps the old one's width and place; its height
        // follows its own shape.
        history->Record(Tr("Replace picture"), [&]() {
            const Rect2Dd b = img->Bounds;
            const double h = b.width * picture.height / picture.width;
            img->Bounds = Rect2Dd(b.x, b.y + (b.height - h) / 2, b.width, h);
            img->Source = picture.source;
            img->MimeType = picture.mimeType;
            img->EmbeddedData.clear();
        });
        pictureSizes.clear();
        Reselect({id});
    });
}

void ArtCreatorWindow::CmdSavePicture() {
    auto image = SelectedPicture();
    std::vector<uint8_t> bytes;
    std::string mime;
    if (!image || !PictureBytesOf(*image, bytes, mime)) {
        if (statusHint) statusHint->SetText(Tr("Select one picture to save"));
        return;
    }
    std::string ext = mime.size() > 6 ? mime.substr(6) : "png";
    if (ext == "jpeg") ext = "jpg";
    if (ext == "svg+xml") ext = "svg";
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save picture as"))
        .AddFilter(TrF("{0} picture", ext), std::vector<std::string>{ ext })
        .SetDefaultFileName("picture." + ext)
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, bytes](DialogResult r, const std::string& path) {
        if (r != DialogResult::OK || path.empty()) return;
        std::string error;
        if (!UltraCanvasFileLoader::SaveFile(path, bytes, error)) {
            UltraCanvasDialogManager::ShowError(error + "\n" + path, Tr("Save picture"), nullptr, window.get());
            return;
        }
        if (statusHint) statusHint->SetText(TrF("Saved {0}", FileNameOf(path)));
    });
}

bool ArtCreatorWindow::CanTraceBitmap() const {
#if defined(ULTRACANVAS_HAS_VECTORIZER_PLUGIN) && defined(ULTRACANVAS_HAS_VECTOR_PLUGIN)
    return SelectedPicture() != nullptr && UltraCanvasVectorizer::IsAvailable();
#else
    return false;
#endif
}

void ArtCreatorWindow::CmdTraceBitmap(bool blackAndWhite) {
#if defined(ULTRACANVAS_HAS_VECTORIZER_PLUGIN) && defined(ULTRACANVAS_HAS_VECTOR_PLUGIN)
    auto image = SelectedPicture();
    std::vector<uint8_t> bytes;
    std::string mime;
    if (!image || !PictureBytesOf(*image, bytes, mime)) {
        if (statusHint) statusHint->SetText(Tr("Select one picture to trace"));
        return;
    }
    VectorizerConfig cfg;
    if (blackAndWhite) cfg.colorMode = VectorizerColorMode::Binary;
    UltraCanvasVectorizer tracer(cfg);
    if (statusHint) statusHint->SetText(Tr("Tracing..."));
    const VectorizerResult traced = tracer.VectorizeBuffer(bytes.data(), bytes.size());
    if (!traced.Ok() || traced.svg.empty()) {
        UltraCanvasDialogManager::ShowError(TrF("The picture could not be traced: {0}", traced.error), Tr("Trace Bitmap"),
                                            nullptr, window.get());
        return;
    }
    VectorConverter::SVGConverter svg;
    VectorConverter::ConversionOptions copts;
    auto doc = svg.ImportFromString(traced.svg, copts);
    auto group = std::make_shared<VectorGroup>();
    if (doc)
        for (const auto& layer : doc->Layers)
            if (layer) for (const auto& c : layer->Children) if (c) group->AddChild(c);
    if (group->Children.empty()) {
        if (statusHint) statusHint->SetText(Tr("The trace found no shapes in the picture"));
        return;
    }
    RenewIds(group);
    // The trace is in the picture's pixels: laid over the picture's box,
    // turned with it.
    const Rect2Dd b = image->Bounds;
    const double pw = traced.width > 0 ? traced.width : b.width, ph = traced.height > 0 ? traced.height : b.height;
    Matrix3x3 m = Matrix3x3::Translate(b.x, b.y) * Matrix3x3::Scale(b.width / pw, b.height / ph);
    if (image->Transform) m = *image->Transform * m;
    group->Transform = m;
    auto parent = ParentOf(image);
    const int index = IndexInParent(image);
    const std::string id = group->Id;
    history->Record(blackAndWhite ? Tr("Trace bitmap (black and white)") : Tr("Trace bitmap"), [&]() {
        if (!parent) return;
        parent->AddChild(group);
        // just above the picture
        auto& kids = parent->Children;
        if (index >= 0 && index + 1 < static_cast<int>(kids.size()))
            std::rotate(kids.begin() + index + 1, kids.end() - 1, kids.end());
    });
    Reselect({id});
    if (statusHint) statusHint->SetText(TrF("Traced into {0} shapes, over the picture", group->Children.size()));
#else
    (void)blackAndWhite;
    if (statusHint) statusHint->SetText(Tr("This build has no Vectorizer plug-in to trace pictures with"));
#endif
}

void ArtCreatorWindow::CmdConvertToBitmap(double dpi) {
    if (!document || selection->Empty()) {
        if (statusHint) statusHint->SetText(Tr("Select what to convert to a bitmap"));
        return;
    }
    const auto ordered = SortByDrawingOrder(selection->Elements());
    std::string error;
    Rect2Dd area;
    auto layer = RasterizeVectorElements(*document, ordered, dpi / 72.0, error, &area);
    if (!layer) {
        UltraCanvasDialogManager::ShowError(error, Tr("Convert to Bitmap"), nullptr, window.get());
        return;
    }
    ClipboardDib::RgbaImage rgba;
    rgba.width = layer->GetWidth();
    rgba.height = layer->GetHeight();
    rgba.pixels.resize(static_cast<size_t>(rgba.width) * rgba.height * 4);
    for (int y = 0; y < rgba.height; ++y)
        std::copy_n(layer->Row(y), static_cast<size_t>(rgba.width) * 4, rgba.pixels.data() + static_cast<size_t>(y) * rgba.width * 4);
    std::vector<uint8_t> png;
    if (!ClipboardDib::EncodePng(rgba, png)) return;
    auto image = std::make_shared<VectorImage>();
    image->Id = GenerateId();
    image->MimeType = "image/png";
    image->Source = "data:image/png;base64," + Base64Encode(png, false);
    // In document space: the picture goes where the topmost object was,
    // in its parent, so any ancestor transform is undone first.
    const ElementPtr top = ordered.back();
    auto parent = ParentOf(top);
    if (!parent) return;
    const Matrix3x3 toParent = ParentToDocument(top).Inverse();
    if (toParent.IsIdentity()) {
        image->Bounds = area;
    } else {
        image->Bounds = Rect2Dd(0, 0, area.width, area.height);
        image->Transform = toParent * Matrix3x3::Translate(area.x, area.y);
    }
    const int index = IndexInParent(top);
    history->Record(Tr("Convert to bitmap"), [&]() {
        parent->AddChild(image);
        auto& kids = parent->Children;
        if (index >= 0 && index + 1 < static_cast<int>(kids.size()))
            std::rotate(kids.begin() + index + 1, kids.end() - 1, kids.end());
        DeleteElements(ordered);
    });
    Reselect({image->Id});
    if (statusHint) statusHint->SetText(TrF("Converted to a {0} x {1} pixel bitmap", rgba.width, rgba.height));
}

std::vector<std::shared_ptr<VectorImage>> ArtCreatorWindow::SelectedPictures() const {
    std::vector<std::shared_ptr<VectorImage>> out;
    if (!selection) return out;
    for (const auto& e : selection->Elements())
        if (e && e->Type == VectorElementType::Image) out.push_back(std::static_pointer_cast<VectorImage>(e));
    return out;
}

void ArtCreatorWindow::CmdPictureEffects() {
    if (effectsDialog) { effectsDialog->RaiseAndFocus(); return; }
    const auto pictures = SelectedPictures();
    if (pictures.empty() || !document) {
        if (statusHint) statusHint->SetText(Tr("Select the pictures to change"));
        return;
    }
    // Each picture's pixels once, as they are now; every preview starts
    // from them.
    struct Original { std::string id; ArtRgba pixels; };
    auto originals = std::make_shared<std::vector<Original>>();
    for (const auto& image : pictures) {
        std::vector<uint8_t> bytes;
        std::string mime;
        Original o;
        o.id = image->Id;
        if (PictureBytesOf(*image, bytes, mime) && ArtDecodePicture(bytes, o.pixels)) originals->push_back(std::move(o));
    }
    if (originals->empty()) {
        if (statusHint) statusHint->SetText(Tr("The selected pictures could not be read"));
        return;
    }
    CommitTextEdit();
    history->BeginEdit(Tr("Picture effect"));
    auto dlg = std::make_shared<ArtCreatorPictureEffectsDialog>();
    dlg->onPreview = [this, originals](int effect, int amount) {
        if (!document) return;
        for (const auto& o : *originals) {
            auto e = document->FindElementById(o.id);
            if (!e || e->Type != VectorElementType::Image) continue;
            ArtRgba changed = o.pixels;
            ArtApplyPictureEffect(changed, static_cast<ArtPictureEffect>(effect), amount);
            std::vector<uint8_t> png;
            if (!ArtEncodePng(changed, png)) continue;
            auto* img = static_cast<VectorImage*>(e.get());
            img->Source = "data:image/png;base64," + Base64Encode(png, false);
            img->MimeType = "image/png";
            img->EmbeddedData.clear();
        }
        pictureSizes.clear();
        if (canvas) canvas->Refresh();
    };
    auto ids = std::make_shared<std::vector<std::string>>();
    for (const auto& o : *originals) ids->push_back(o.id);
    dlg->onAccept = [this, ids]() {
        if (history->IsEditing()) history->EndEdit();
        Reselect(*ids);
    };
    dlg->onCancel = [this, ids]() {
        if (history->IsEditing()) history->CancelEdit();
        Reselect(*ids);
        if (canvas) canvas->Refresh();
    };
    effectsDialog = dlg;
    auto closed = dlg->onWindowClosed;
    dlg->onWindowClosed = [this, closed]() {
        if (closed) closed();
        effectsDialog.reset();
    };
    ShowDialog(dlg);
    // The first effect at its first amount, on the pictures at once.
    if (dlg->onPreview) dlg->onPreview(0, ArtPictureEffectDefaultAmount(ArtPictureEffect::Brightness));
}

bool ArtCreatorWindow::CanCropPicture() const {
    if (!selection || selection->Count() != 2) return false;
    int pictures = 0, shapes = 0;
    for (const auto& e : selection->Elements()) {
        if (!e) continue;
        if (e->Type == VectorElementType::Image) ++pictures;
        else if (!IsGroupType(e->Type) && e->Type != VectorElementType::Text) ++shapes;
    }
    return pictures == 1 && shapes == 1;
}

void ArtCreatorWindow::CmdCropPictureToShape() {
    if (!document || !CanCropPicture()) {
        if (statusHint) statusHint->SetText(Tr("Select a picture and the shape to crop it to"));
        return;
    }
    ElementPtr picture, shape;
    for (const auto& e : selection->Elements())
        (e->Type == VectorElementType::Image ? picture : shape) = e;
    auto* image = static_cast<VectorImage*>(picture.get());
    // At the picture's own resolution, so cropping takes nothing else away.
    std::vector<uint8_t> bytes;
    std::string mime;
    ArtRgba pixels;
    double pixelsPerPoint = 1.0;
    if (PictureBytesOf(*image, bytes, mime) && ArtDecodePicture(bytes, pixels) && image->Bounds.width > 0) {
        Matrix3x3 m = ParentToDocument(picture);
        if (image->Transform) m = m * *image->Transform;
        const double scale = std::sqrt(std::fabs(m.Determinant()));
        pixelsPerPoint = std::clamp(pixels.width / (image->Bounds.width * (scale > 1e-9 ? scale : 1.0)), 0.05, 16.0);
    }
    // The picture inside the shape, in document space, as a clip view that
    // is drawn once and not kept.
    auto inDocument = [](const ElementPtr& e) {
        ElementPtr copy = e->Clone();
        Matrix3x3 m = ParentToDocument(e);
        if (e->Transform) m = m * *e->Transform;
        copy->Transform = m;
        return copy;
    };
    auto clip = std::make_shared<VectorClipView>();
    clip->Keyholes = 1;
    ElementPtr keyhole = inDocument(shape);
    keyhole->Style.Fill = Color(0, 0, 0, 255);
    keyhole->Style.Stroke.reset();
    clip->AddChild(keyhole);
    clip->AddChild(inDocument(picture));
    std::string error;
    Rect2Dd area;
    auto layer = RasterizeVectorElements(*document, {clip}, pixelsPerPoint, error, &area);
    if (!layer) {
        UltraCanvasDialogManager::ShowError(error.empty() ? Tr("The shape and the picture do not overlap") : error,
                                            Tr("Crop Picture to Shape"), nullptr, window.get());
        return;
    }
    ArtRgba cropped;
    cropped.width = layer->GetWidth();
    cropped.height = layer->GetHeight();
    cropped.pixels.resize(static_cast<size_t>(cropped.width) * cropped.height * 4);
    for (int y = 0; y < cropped.height; ++y)
        std::copy_n(layer->Row(y), static_cast<size_t>(cropped.width) * 4,
                    cropped.pixels.data() + static_cast<size_t>(y) * cropped.width * 4);
    std::vector<uint8_t> png;
    if (!ArtEncodePng(cropped, png)) return;
    auto result = std::make_shared<VectorImage>();
    result->Id = GenerateId();
    result->MimeType = "image/png";
    result->Source = "data:image/png;base64," + Base64Encode(png, false);
    auto parent = ParentOf(picture);
    if (!parent) return;
    const Matrix3x3 toParent = ParentToDocument(picture).Inverse();
    if (toParent.IsIdentity()) {
        result->Bounds = area;
    } else {
        result->Bounds = Rect2Dd(0, 0, area.width, area.height);
        result->Transform = toParent * Matrix3x3::Translate(area.x, area.y);
    }
    const int index = IndexInParent(picture);
    history->Record(Tr("Crop picture"), [&]() {
        parent->AddChild(result);
        auto& kids = parent->Children;
        if (index >= 0 && index + 1 < static_cast<int>(kids.size()))
            std::rotate(kids.begin() + index + 1, kids.end() - 1, kids.end());
        DeleteElements({picture, shape});
    });
    pictureSizes.clear();
    Reselect({result->Id});
    if (statusHint) statusHint->SetText(TrF("Cropped to a {0} x {1} pixel picture", cropped.width, cropped.height));
}

void ArtCreatorWindow::PasteCopiedElements() {
    if (clipboard.empty() || !document) return;
    ++pasteCount;
    std::vector<std::string> ids;
    history->Record(Tr("Paste"), [&]() {
        auto layer = ActiveLayer();
        if (!layer) return;
        for (const auto& c : clipboard) {
            auto copy = c->Clone();
            copy->Id = GenerateId();
            if (auto* g = dynamic_cast<VectorGroup*>(copy.get())) {
                std::function<void(VectorGroup&)> fix = [&](VectorGroup& grp) {
                    for (auto& k : grp.Children) if (k) { k->Id = GenerateId(); k->Parent = std::dynamic_pointer_cast<VectorGroup>(copy); if (auto* kg = dynamic_cast<VectorGroup*>(k.get())) fix(*kg); }
                };
                fix(*g);
            }
            layer->AddChild(copy);
            TranslateElements({copy}, 12.0 * pasteCount, 12.0 * pasteCount);
            ids.push_back(copy->Id);
        }
    });
    Reselect(ids);
}

void ArtCreatorWindow::CmdDuplicate() {
    if (selection->Empty()) return;
    std::vector<std::string> ids;
    history->Record(Tr("Duplicate"), [&]() { for (auto& e : DuplicateElements(selection->Elements(), 12, 12)) ids.push_back(e->Id); });
    Reselect(ids);
}

void ArtCreatorWindow::CmdDelete() {
    if (selection->Empty()) return;
    history->Record(Tr("Delete"), [&]() { DeleteElements(selection->Elements()); });
    selection->Clear();
}

void ArtCreatorWindow::CmdSelectAll() {
    if (!document) return;
    std::vector<ElementPtr> all;
    for (const auto& layer : document->Layers) {
        if (!layer || !layer->Visible || layer->Locked) continue;
        for (const auto& c : layer->Children) if (c) all.push_back(c);
    }
    selection->Set(all);
}

void ArtCreatorWindow::CmdSelectNone() { selection->Clear(); }

void ArtCreatorWindow::CmdReorder(ZOrderMove move) {
    if (selection->Empty()) return;
    auto ids = selection->Ids();
    history->Record(move == ZOrderMove::ToFront ? Tr("Bring to Front") : move == ZOrderMove::ToBack ? Tr("Send to Back")
                   : move == ZOrderMove::Forward ? Tr("Bring Forward") : Tr("Send Backward"),
                   [&]() { ReorderElements(selection->Elements(), move); });
    Reselect(ids);
}

void ArtCreatorWindow::CmdGroup() {
    if (selection->Count() < 2) return;
    std::string id;
    history->Record(Tr("Group"), [&]() { if (auto g = GroupElements(selection->Elements())) id = g->Id; });
    if (!id.empty()) Reselect({id});
}

void ArtCreatorWindow::CmdUngroup() {
    if (selection->Empty()) return;
    std::vector<std::string> ids;
    history->Record(Tr("Ungroup"), [&]() { for (auto& e : UngroupElements(selection->Elements())) ids.push_back(e->Id); });
    Reselect(ids);
}

// Flips the selection about the centre of its bounds: left-right for
// horizontal, top-bottom for vertical. A scale of -1 on one axis through
// the editing layer, so it composes into each element's Transform like any
// other and the bounds stay where they were.
void ArtCreatorWindow::CmdMirror(bool horizontal) {
    if (selection->Empty()) return;
    auto ids = selection->Ids();
    const Rect2Dd b = selection->Bounds();
    const Point2Dd pivot{b.x + b.width / 2.0, b.y + b.height / 2.0};
    history->Record(horizontal ? Tr("Mirror Horizontally") : Tr("Mirror Vertically"), [&]() {
        ScaleElements(selection->Elements(), horizontal ? -1.0 : 1.0, horizontal ? 1.0 : -1.0, pivot);
    });
    Reselect(ids);
}

void ArtCreatorWindow::CmdAlign(AlignMode mode) {
    if (selection->Count() < 2 || !document) return;
    auto ids = selection->Ids();
    history->Record(Tr("Align"), [&]() { AlignElements(selection->Elements(), mode); });
    Reselect(ids);
}

void ArtCreatorWindow::CmdCentreOnPage() {
    if (selection->Empty() || !document) return;
    auto ids = selection->Ids();
    const Rect2Dd page(0, 0, document->Size.width, document->Size.height);
    history->Record(Tr("Centre on Page"), [&]() {
        AlignElements(selection->Elements(), AlignMode::HorizontalCenter, page);
        AlignElements(selection->Elements(), AlignMode::VerticalCenter, page);
    });
    Reselect(ids);
}

void ArtCreatorWindow::CmdDistribute(DistributeMode mode) {
    if (selection->Count() < 3) return;
    auto ids = selection->Ids();
    history->Record(Tr("Distribute"), [&]() { DistributeElements(selection->Elements(), mode); });
    Reselect(ids);
}

void ArtCreatorWindow::CmdConvertToPath() {
    if (selection->Empty()) return;
    auto ids = selection->Ids();
    history->Record(Tr("Convert to Editable Shapes"), [&]() { for (auto& e : selection->Elements()) ConvertToPath(e); });
    Reselect(ids);
}

// Xara's Combine Shapes: the result replaces the selection.
void ArtCreatorWindow::CmdCombine(CombineOp op) {
    if (selection->Count() < 2) return;
    const std::string labels[] = { Tr("Add Shapes"), Tr("Subtract Shapes"), Tr("Intersect Shapes"), Tr("Slice Shapes") };
    std::vector<std::string> ids;
    history->Record(labels[static_cast<int>(op)], [&]() {
        for (auto& e : CombineShapes(selection->Elements(), op)) ids.push_back(e->Id);
    });
    if (ids.empty() && toolContext.setStatus) toolContext.setStatus(Tr("Combine shapes needs two or more shapes with outlines"));
    Reselect(ids);
}

// The front shape of the selection becomes the keyhole the others show
// through.
void ArtCreatorWindow::CmdApplyClipView() {
    if (selection->Count() < 2) return;
    std::string id;
    history->Record(Tr("Apply ClipView"), [&]() {
        const auto ordered = SortByDrawingOrder(selection->Elements());
        auto parent = ParentOf(ordered.back());
        if (!parent) return;
        auto clip = std::make_shared<VectorClipView>();
        clip->Id = GenerateId("clip");
        clip->Keyholes = 1;
        std::vector<ElementPtr> members;
        members.push_back(ordered.back());
        for (size_t i = 0; i + 1 < ordered.size(); ++i) members.push_back(ordered[i]);
        const int index = IndexInParent(ordered.front());
        ArtToolHelpers::WrapInContainer(clip, parent, index, {});
        int at = 0;
        for (const auto& m : members) ReparentElement(m, clip, at++);
        id = clip->Id;
    });
    if (!id.empty()) Reselect({id});
}

void ArtCreatorWindow::CmdRemoveContainer() {
    if (selection->Empty()) return;
    std::vector<ElementPtr> containers;
    for (const auto& e : selection->Elements())
        if (e && (e->Type == VectorElementType::ClipView || e->Type == VectorElementType::Blend || e->Type == VectorElementType::Mould))
            containers.push_back(e);
    if (containers.empty()) { if (toolContext.setStatus) toolContext.setStatus(Tr("Select a clip view, blend or mould to remove")); return; }
    std::vector<std::string> ids;
    history->Record(Tr("Remove Container"), [&]() { for (auto& e : UngroupElements(containers)) ids.push_back(e->Id); });
    Reselect(ids);
}

void ArtCreatorWindow::CmdRemoveFill() {
    if (selection->Empty()) return;
    auto ids = selection->Ids();
    history->Record(Tr("No Fill"), [&]() { for (auto& e : selection->Elements()) e->Style.Fill.reset(); });
    Reselect(ids);
}

void ArtCreatorWindow::CmdRemoveLine() {
    if (selection->Empty()) return;
    auto ids = selection->Ids();
    history->Record(Tr("No Line"), [&]() { for (auto& e : selection->Elements()) e->Style.Stroke.reset(); });
    Reselect(ids);
}

void ArtCreatorWindow::CmdLineWidth(float width) { SetLineWidth(width, false); }

void ArtCreatorWindow::SetLineWidth(float width, bool merge) {
    toolOptions.strokeWidth = width;
    RefreshLineWidthPreviews();
    if (selection->Empty()) return;
    auto ids = selection->Ids();
    const bool wasSetting = std::exchange(settingLineWidth, true);
    history->Record(Tr("Line Width"), [&]() {
        for (auto& e : selection->Elements()) {
            if (!e) continue;
            if (!e->Style.Stroke.has_value()) {
                if (width <= 0) continue;   // no line, and none asked for
                // The line it gets is the one the options show.
                StrokeData st;
                st.Fill = lineColour;
                st.Width = width;
                ArtLineGallery::ApplyToStroke(st, toolOptions);
                e->Style.Stroke = st;
            }
            ArtLineGallery::SetWidth(*e->Style.Stroke, width);   // its dashes keep their proportions
        }
    }, merge);
    Reselect(ids);
    settingLineWidth = wasSetting;
}

// A line width in pixels: in icon mode the icon's own, so the line covers
// whole rows of the pixels it is shown at; otherwise the page's 96 DPI pixel
// (0.75 pt), the px of Document Setup.
void ArtCreatorWindow::CmdLineWidthPixels(int pixels) {
    const double pixel = IconPixel() > 0 ? IconPixel() : 72.0 / 96.0;
    CmdLineWidth(static_cast<float>(pixels * pixel));
    if (!statusHint) return;
    std::string hint = TrF("Line width {0} px", pixels);
    // A line that turns odd (or even) wants the other half of the grid.
    if (IconPixel() > 0 && !selection->Empty())
        hint += " - " + (pixels % 2 ? Tr("on pixel centres it is sharp: Snap to Pixels (Ctrl+Shift+P) moves it there")
                                    : Tr("on pixel edges it is sharp: Snap to Pixels (Ctrl+Shift+P) moves it there"));
    statusHint->SetText(hint);
}

// ===========================================================================
// LAYER COMMANDS
// ===========================================================================

void ArtCreatorWindow::CmdLayerAdd() {
    if (!document) return;
    const int n = static_cast<int>(document->Layers.size());
    history->Record(Tr("New Layer"), [&]() {
        auto layer = document->AddLayer(TrF("Layer {0}", n + 1));
        layer->Id = GenerateId("layer");
    });
    SetActiveLayer(static_cast<int>(document->Layers.size()) - 1);
}

void ArtCreatorWindow::CmdLayerDelete() {
    if (!document || document->Layers.size() <= 1) return;
    const int i = activeLayerIndex;
    history->Record(Tr("Delete Layer"), [&]() {
        if (i >= 0 && i < static_cast<int>(document->Layers.size())) document->Layers.erase(document->Layers.begin() + i);
    });
    selection->Clear();
    SetActiveLayer(std::max(0, i - 1));
}

void ArtCreatorWindow::CmdLayerMove(int delta) {
    if (!document) return;
    const int i = activeLayerIndex, j = i + delta;
    if (j < 0 || j >= static_cast<int>(document->Layers.size())) return;
    history->Record(delta > 0 ? Tr("Move Layer Up") : Tr("Move Layer Down"), [&]() { std::swap(document->Layers[i], document->Layers[j]); });
    SetActiveLayer(j);
}

void ArtCreatorWindow::CmdLayerToggle(bool visible) {
    auto layer = ActiveLayer();
    if (!layer) return;
    history->Record(visible ? Tr("Show Layer") : Tr("Hide Layer"), [&]() { layer->Visible = visible; });
    if (!visible) selection->Clear();
}

// ===========================================================================
// TOOLS AND PANELS
// ===========================================================================

ArtTool* ArtCreatorWindow::ActiveTool() const {
    for (const auto& t : tools) if (t->id == activeTool) return t.get();
    return nullptr;
}

void ArtCreatorWindow::SelectTool(ArtToolId id) {
    if (id != ArtToolId::Text) CommitTextEdit();
    ShowTextBar(id == ArtToolId::Text);
    if (auto* old = ActiveTool()) { if (old->id != id) old->Deactivate(toolContext); }
    activeTool = id;
    ArtTool* t = ActiveTool();
    // The slot of the tool's group shows it and is pressed; the others not.
    if (palette) palette->RefreshCommandStates();
    if (!t) return;
    t->Activate(toolContext);
    canvas->SetToolCursor(t->Cursor());
    canvas->SetHandleMode(VectorHandleMode::Scale);
    canvas->SetShowSelection(id != ArtToolId::ShapeEditor && id != ArtToolId::Crop);
    if (statusHint) statusHint->SetText(t->name + ": " + t->hint);
    RebuildToolOptions();
    canvas->Refresh();
}

void ArtCreatorWindow::ApplyLookChoice() {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    const ThemePolicy wanted = settings.look == ArtCreatorSettings::Look::Light ? ThemePolicy::Light
                             : settings.look == ArtCreatorSettings::Look::Dark  ? ThemePolicy::Dark
                                                                                 : ThemePolicy::FollowHost;
    // Only on a change: SetThemePolicy builds the theme again and every
    // window re-styles with it.
    if (app->GetThemePolicy() != wanted) app->SetThemePolicy(wanted);
}

void ArtCreatorWindow::ApplyLook() {
    if (!window) return;
    const UltraCanvasTheme& look = UltraCanvasTheme::Current();
    window->SetBackgroundColor(ArtLook(Color(236, 236, 238, 255)));
    const Color barGround = ArtLook(Color(228, 228, 232, 255));
    if (transformBar) transformBar->SetBackgroundColor(barGround);
    for (const auto& line : { optionsDivider, lineDivider })
        if (line) line->SetBackgroundColor(ArtLook(Color(196, 198, 204, 255)));
    // The bar's own buttons and icons are built once, with the bar, and kept
    // the look they were built in: the aspect lock and the rotation centre's
    // button stayed light-styled, and their icons and the rotation and shear
    // marks - dark grey drawings - could not be seen on a dark bar. They
    // take the look's button colours and, under a dark look, are drawn in
    // its ink; a pressed lock is the accent, as a pressed toggle of the
    // option bar is.
    for (const auto& button : { ratioLockButton, centreModeButton }) {
        if (!button) continue;
        ButtonStyle style = ButtonStyle::FromTheme(look, button->GetStyle());
        style.cornerRadius = ThemeRadius::Control;
        if (look.dark) style.pressedColor = look.roles.accent.WithAlpha(110);
        button->SetStyle(style);
        if (look.dark) button->SetIconMaskColor(look.roles.ink);
        button->SetUseIconAsMask(look.dark);
    }
    for (const auto& icon : transformIcons)
        if (icon) icon->SetMaskColor(look.dark ? look.roles.ink : Colors::Transparent);
    if (statusBar) statusBar->SetBackgroundColor(barGround);
    if (textBar) textBar->SetBackgroundColor(barGround);
    if (toolbar) {
        toolbar->SetAppearance(ToolbarAppearance::FromTheme(look, toolbar->GetAppearance()));
        ApplyToolbarLayout();
    }
    StyleZoomBar();
    StyleTabStrip();
    if (palette) {
        palette->SetAppearance(ToolbarAppearance::FromTheme(look, palette->GetAppearance()));
        ApplyPaletteLayout();
    }
    for (const auto& thumb : thumbnails) if (thumb) thumb->SetCaptionColor(look.roles.ink);
    if (rightPanel) {
        rightPanel->SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor(look));
        for (const auto& child : rightPanel->GetChildren())
            if (auto card = std::dynamic_pointer_cast<UltraCanvasGroupBox>(child)) card->SetVisualStyle(PanelCardStyle());
    }
    if (colorPicker) {
        colorPicker->SetStyle(ColorPickerStyle::FromTheme(look));
        colorPicker->SetUIScale(0.78f);
    }
    // The canvases of the tabs not shown are not in the window's tree.
    for (const auto& d : drawings)
        if (d && d->canvas && d->canvas->GetFollowTheme()) d->canvas->ApplyTheme(look);
    // The option panels are built in the look in force; until a drawing is
    // shown they are not built at all.
    if (canvas && document && toolContext.canvas) {
        RebuildToolOptions();
        RebuildLinePanel();
        RebuildLayerPanel();
    }
    window->RequestRedraw();
}

void ArtCreatorWindow::RebuildToolOptions() {
    if (!optionsPanel) return;
    optionsPanel->Reset();
    if (ArtTool* t = ActiveTool()) t->BuildOptions(toolContext, *optionsPanel, [this]() { canvas->Refresh(); });
    // Its own Width field or the tool's: which, follows the tool.
    RebuildLinePanel();
    UpdateToolCards();
}

// Which groups the option bar shows for the tool in use - only that tool's:
// the Selector's place, size and angles of the selection with it alone, the
// tool's own cells where it has any, and the line's options with the tools
// that draw lines and while the Selector or the Shape Editor has one
// selected. The Gradient card on the right comes with the Fill tool.
void ArtCreatorWindow::UpdateToolCards() {
    if (!optionsPanel || !transformBar) return;
    const ArtToolId id = activeTool;
    bool lineOptions = id == ArtToolId::Pen || id == ArtToolId::Freehand || id == ArtToolId::Line;
    // The Selector and the Shape Editor show them while a line is selected,
    // so its arrowheads and brush are set without changing tools.
    if (!lineOptions && (id == ArtToolId::Selector || id == ArtToolId::ShapeEditor)) {
        for (const auto& e : selection->Elements())
            if (e && IsOpenLine(*e)) { lineOptions = true; break; }
    }
    bool barChanged = false;
    auto showInBar = [&barChanged](const std::shared_ptr<UltraCanvasContainer>& group, bool on) {
        if (group && group->IsVisible() != on) { group->SetVisible(on); barChanged = true; }
    };
    const bool transform = id == ArtToolId::Selector;
    // Zoom and Push have nothing to set: an empty bar.
    const bool ownOptions = optionsPanel->HasOptions();
    showInBar(transformGroup, transform);
    showInBar(optionsPanel, ownOptions);
    showInBar(linePanel, lineOptions);
    showInBar(optionsDivider, transform && ownOptions);
    showInBar(lineDivider, lineOptions && (transform || ownOptions));
    RelayoutOptionBar(barChanged);

    const bool ramp = id == ArtToolId::Fill && toolOptions.fillKind < 3;   // no ramp for a bitmap or fractal fill
    if (fillPanel && fillPanel->IsVisible() != ramp) {
        fillPanel->SetVisible(ramp);
        rightPanel->InvalidateLayout();
    }
    rightPanel->RequestRedraw();
}

// The line's options in the option bar: arrowheads, a width profile and a
// brush for new lines and for the selection.
void ArtCreatorWindow::RebuildLinePanel() {
    if (!linePanel) return;
    using namespace ArtOptionWidgets;
    linePanel->Reset();
    ArtToolOptions& o = toolOptions;
    // The tools that draw lines have a width field among their own options;
    // with the Selector and the Shape Editor it is here, for the line
    // selected: a list of widths and a field to type in, with the line as
    // it shows at this zoom.
    const bool toolHasWidth = activeTool == ArtToolId::Pen || activeTool == ArtToolId::Freehand ||
                              activeTool == ArtToolId::Line;
    // Each choice is a sample of the line it makes (ArtOptionPreviews),
    // not its name; the name is the row's tooltip.
    auto width = [this, &o]() {
        AddLineWidthRow(*linePanel, "ac-ln-width", Tr("Width"), o.strokeWidth, canvas ? canvas->GetZoom() : 1.0, lineColour,
                        toolContext.setLineWidth);
    };
    auto dashes = [this, &o]() {
        AddPictureDropdown(*linePanel, "ac-ln-dash", Tr("Style"), ArtLineGallery::DashNames(), ArtOptionPreviews::Dashes(), o.lineDash,
                           [this, &o](int i) { o.lineDash = i; ApplyLineGallery(Tr("Line Style")); });
    };
    // Columns: the width over the style (with the Selector), the two ends,
    // the profile over the brush (with a drawing tool: the style over the
    // profile, the brush over the arrow size).
    if (!toolHasWidth) { width(); dashes(); }
    AddPictureDropdown(*linePanel, "ac-ln-start", Tr("Start"), ArtLineGallery::ArrowheadNames(), ArtOptionPreviews::Arrowheads(true),
                       o.lineStartArrow, [this, &o](int i) { o.lineStartArrow = i; ApplyLineGallery(Tr("Start Arrowhead")); });
    AddPictureDropdown(*linePanel, "ac-ln-end", Tr("End"), ArtLineGallery::ArrowheadNames(), ArtOptionPreviews::Arrowheads(false),
                       o.lineEndArrow, [this, &o](int i) { o.lineEndArrow = i; ApplyLineGallery(Tr("End Arrowhead")); });
    if (toolHasWidth) dashes();
    AddPictureDropdown(*linePanel, "ac-ln-profile", Tr("Profile"), ArtLineGallery::ProfileNames(), ArtOptionPreviews::Profiles(),
                       o.lineProfile, [this, &o](int i) { o.lineProfile = i; ApplyLineGallery(Tr("Width Profile")); });
    AddPictureDropdown(*linePanel, "ac-ln-brush", Tr("Brush"), ArtLineGallery::BrushNames(), ArtOptionPreviews::Brushes(),
                       o.lineBrush, [this, &o](int i) { o.lineBrush = i; ApplyLineGallery(Tr("Brush")); });
    AddSliderRow(*linePanel, "ac-ln-arrow", Tr("Arrow size"), 0.5f, 4.0f, o.lineArrowScale, 0.25f, false,
                 [this, &o](float v) { o.lineArrowScale = v; ApplyLineGallery(Tr("Arrowhead Size")); });
    RelayoutOptionBar(false);
}

// Every line width field and its preview: the width, the zoom and the line
// colour now.
void ArtCreatorWindow::RefreshLineWidthPreviews() {
    if (!canvas) return;
    ArtOptionWidgets::RefreshLineWidthRows(toolOptions.strokeWidth, canvas->GetZoom(), lineColour);
}

void ArtCreatorWindow::ApplyLineGallery(const std::string& label) {
    if (syncingColours || selection->Empty()) return;
    auto ids = selection->Ids();
    history->Record(label, [&]() {
        for (auto& e : selection->Elements()) {
            if (!e) continue;
            if (!e->Style.Stroke.has_value()) { StrokeData st; st.Fill = lineColour; st.Width = toolOptions.strokeWidth; e->Style.Stroke = st; }
            ArtLineGallery::ApplyToStroke(*e->Style.Stroke, toolOptions);
        }
    }, true);
    Reselect(ids);
}

void ArtCreatorWindow::SyncLinePanelFromSelection() {
    if (!linePanel || selection->Count() != 1) return;
    auto e = selection->First();
    if (!e || !e->Style.Stroke.has_value()) return;
    const bool wasSyncing = syncingColours;
    syncingColours = true;
    toolOptions.strokeWidth = e->Style.Stroke->Width;
    ArtLineGallery::ReadFromStroke(*e->Style.Stroke, toolOptions);
    // A width set in one of the fields changes nothing else of the line:
    // the cells stay, and with them the field being typed in.
    if (!settingLineWidth) RebuildLinePanel();
    RefreshLineWidthPreviews();   // the tool's own width field too
    syncingColours = wasSyncing;
}

void ArtCreatorWindow::RebuildLayerPanel() {
    if (!layerRows || !document) return;
    layerRows->ClearChildren();
    const int n = static_cast<int>(document->Layers.size());
    for (int i = n - 1; i >= 0; --i) {
        auto layer = document->Layers[i];
        if (!layer) continue;
        auto row = std::make_shared<UltraCanvasContainer>("ac-lrow-" + std::to_string(i), 0, 0, 0, 26);
        row->layout.SetFlexRow().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        auto vis = std::make_shared<UltraCanvasCheckbox>("ac-lvis-" + std::to_string(i), 0, 0, 24, 24, "");
        vis->SetChecked(layer->Visible);
        vis->SetTooltip(Tr("Visible"));
        vis->onStateChanged = [this, i](CheckedState, CheckedState s) {
            if (i >= static_cast<int>(document->Layers.size())) return;
            auto l = document->Layers[i];
            const bool on = s == CheckedState::Checked;
            history->Record(on ? Tr("Show Layer") : Tr("Hide Layer"), [&]() { l->Visible = on; });
        };
        vis->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->AddChild(vis);
        auto lock = std::make_shared<UltraCanvasCheckbox>("ac-llock-" + std::to_string(i), 0, 0, 24, 24, "");
        lock->SetChecked(layer->Locked);
        lock->SetTooltip(Tr("Locked"));
        lock->onStateChanged = [this, i](CheckedState, CheckedState s) {
            if (i >= static_cast<int>(document->Layers.size())) return;
            auto l = document->Layers[i];
            const bool on = s == CheckedState::Checked;
            history->Record(on ? Tr("Lock Layer") : Tr("Unlock Layer"), [&]() { l->Locked = on; });
        };
        lock->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->AddChild(lock);
        auto btn = std::make_shared<UltraCanvasButton>("ac-lsel-" + std::to_string(i), 0, 0, 0, 24, layer->Name.empty() ? Tr("Layer") : layer->Name);
        btn->SetCanToggled(true);
        btn->SetPressed(i == activeLayerIndex);
        ButtonStyle st = btn->GetStyle();
        st.fontSize = 11.0f;
        btn->SetStyle(st);
        btn->onToggle = [this, i](bool) { SetActiveLayer(i); };
        btn->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        row->AddChild(btn);
        layerRows->AddChild(row);
    }
    rightPanel->RequestRedraw();
}

void ArtCreatorWindow::SyncColourPanelFromSelection() {
    if (syncingColours || !colorPicker) return;
    syncingColours = true;
    if (selection->Count() == 1) {
        auto e = selection->First();
        if (e && e->Style.Fill.has_value()) {
            if (auto* c = std::get_if<Color>(&*e->Style.Fill)) {
                fillColour = *c;
                colorPicker->SetForegroundColor(*c, false);
                ramp->SetStops({{0.0, *c}, {1.0, *c}});
            } else if (auto* g = std::get_if<GradientData>(&*e->Style.Fill)) {
                if (auto* l = std::get_if<LinearGradientData>(g)) ramp->SetStops(l->Stops);
                else if (auto* r = std::get_if<RadialGradientData>(g)) ramp->SetStops(r->Stops);
            }
        }
        if (e && e->Style.Stroke.has_value()) {
            if (auto* c = std::get_if<Color>(&e->Style.Stroke->Fill)) {
                lineColour = *c;
                colorPicker->SetBackgroundColor(*c);
                RefreshLineWidthPreviews();
            }
        }
    }
    syncingColours = false;
}

void ArtCreatorWindow::KeepLooksBeforePreview() {
    for (const auto& e : selection->Elements()) {
        if (!e || beforePreview.count(e->Id)) continue;
        LooksBefore& looks = beforePreview[e->Id];
        looks.style = e->Style;
        if (const auto* t = dynamic_cast<VectorText*>(e.get()))
            for (const auto& span : t->Spans) looks.words.push_back(span.Style.FillColor);
    }
}

void ArtCreatorWindow::RestoreLooksBeforePreview() {
    const auto kept = std::move(beforePreview);
    beforePreview.clear();
    for (const auto& [id, looks] : kept) {
        const auto e = document->FindElementById(id);
        if (!e) continue;
        e->Style = looks.style;
        if (auto* t = dynamic_cast<VectorText*>(e.get()))
            for (size_t i = 0; i < t->Spans.size() && i < looks.words.size(); ++i) t->Spans[i].Style.FillColor = looks.words[i];
    }
}

void ArtCreatorWindow::ApplyFillColour(const Color& c, bool commit) {
    if (syncingColours) return;
    // While a text is typed, the colour is the text's: it goes into the
    // edit, and the keys go back to the text once the choice is made.
    if (textSession && textEditor) {
        if (textEditor->HasSelection()) {
            // The selected words take it, as runs of their own.
            RichCharFormatDelta delta;
            delta.setColor = true;
            delta.color = Color(c.r, c.g, c.b).ToHexString();
            textEditor->ApplyCharFormat(delta);
        } else {
            // Nothing selected: the whole text, its words' own colours too.
            textSession->model->Style.Fill = c;
            textSession->fillChanged = true;
            if (auto words = textEditor->GetDocument()) {
                for (auto& block : words->blocks)
                    for (auto& run : block.runs) run.color.clear();
            }
            textEditor->SetStyle(TextEditorStyle());
            textEditor->InvalidateDocument();
        }
        if (commit) textEditor->SetFocus(true);
        return;
    }
    if (selection->Empty()) return;
    auto ids = selection->Ids();
    auto apply = [&]() {
        for (auto& e : selection->Elements()) {
            if (!e) continue;
            bool done = false;
            if (e->Style.Fill.has_value()) {
                if (auto* g = std::get_if<GradientData>(&*e->Style.Fill)) {
                    // A gradient: the colour goes to the ramp's selected stop.
                    const int stop = ramp ? ramp->GetSelectedStop() : -1;
                    auto setStop = [&](std::vector<GradientStop>& stops) { if (stop >= 0 && stop < static_cast<int>(stops.size())) { stops[stop].color = c; done = true; } };
                    if (auto* l = std::get_if<LinearGradientData>(g)) setStop(l->Stops);
                    else if (auto* r = std::get_if<RadialGradientData>(g)) setStop(r->Stops);
                }
            }
            if (!done) e->Style.Fill = c;
            // A whole text takes the colour: its words' own colours go.
            if (!done)
                if (auto* t = dynamic_cast<VectorText*>(e.get()))
                    for (auto& span : t->Spans) span.Style.FillColor.reset();
        }
    };
    if (commit) { RestoreLooksBeforePreview(); history->Record(Tr("Fill Colour"), apply, true); Reselect(ids); }
    else { KeepLooksBeforePreview(); apply(); canvas->Refresh(); }
    if (commit) { syncingColours = true; SyncColourPanelFromSelection(); syncingColours = false; }
}

void ArtCreatorWindow::ApplyLineColour(const Color& c, bool commit) {
    if (syncingColours || selection->Empty()) return;
    auto ids = selection->Ids();
    auto apply = [&]() {
        for (auto& e : selection->Elements()) {
            if (!e) continue;
            if (!e->Style.Stroke.has_value()) { StrokeData st; st.Width = toolOptions.strokeWidth; e->Style.Stroke = st; }
            e->Style.Stroke->Fill = c;
        }
    };
    if (commit) { RestoreLooksBeforePreview(); history->Record(Tr("Line Colour"), apply, true); Reselect(ids); }
    else { KeepLooksBeforePreview(); apply(); canvas->Refresh(); }
}

void ArtCreatorWindow::ApplyRamp(bool commit) {
    if (syncingColours || selection->Count() != 1 || !ramp) return;
    auto e = selection->First();
    if (!e) return;
    const std::string id = e->Id;
    auto apply = [&]() {
        auto el = document->FindElementById(id);
        if (!el) return;
        if (el->Style.Fill.has_value()) {
            if (auto* g = std::get_if<GradientData>(&*el->Style.Fill)) {
                if (auto* l = std::get_if<LinearGradientData>(g)) { l->Stops = ramp->GetStops(); return; }
                if (auto* r = std::get_if<RadialGradientData>(g)) { r->Stops = ramp->GetStops(); return; }
            }
        }
        // A flat (or no) fill becomes a linear gradient across the shape.
        LinearGradientData lg;
        lg.Start = {0, 0}; lg.End = {1, 0};
        lg.Stops = ramp->GetStops();
        el->Style.Fill = GradientData{lg};
    };
    if (commit) { RestoreLooksBeforePreview(); history->Record(Tr("Gradient"), apply, true); Reselect({id}); }
    else { KeepLooksBeforePreview(); apply(); canvas->Refresh(); }
}

// ===========================================================================
// TYPING TEXT ON THE PAGE
// ===========================================================================

namespace {
    // The text engine takes sizes in points at 96 dpi; the drawing's text
    // sizes are in its own units (VectorRenderer::RenderText).
    constexpr float kTextPointsPerUnit = 72.0f / 96.0f;

    FontStyle SpanFont(const VectorTextStyle& style, const VectorTextStyle& base) {
        VectorTextStyle st = style;
        if (st.FontFamily.empty()) st.FontFamily = base.FontFamily;
        if (st.FontSize <= 0) st.FontSize = base.FontSize;
        FontStyle fs = st.ToFontStyle();
        if (fs.fontFamily.empty()) fs.fontFamily = "Sans";
        fs.fontSize *= kTextPointsPerUnit;
        return fs;
    }

    // From one baseline of a text to the next: its line spacing (a factor
    // of its size, 1.2 when it states none) times its size.
    double LineAdvance(const VectorText& text) {
        const double size = std::max(1.0f, text.BaseStyle.FontSize);
        const double factor = text.BaseStyle.LineHeight > 0.0f ? text.BaseStyle.LineHeight : 1.2;
        return size * factor;
    }

    // How far below the top of a line the editor puts its baseline when the
    // line is `advance` tall exactly, as StampEditorParagraphs makes them:
    // measured the way the editor lays it out (its layouts, its absolute
    // line height), in document units.
    double EditorBaseline(IRenderContext* ctx, const FontStyle& font, double advance) {
        double baseline = font.fontSize / kTextPointsPerUnit * 0.8 + (advance - font.fontSize / kTextPointsPerUnit * 1.2) / 2.0;
        if (!ctx) return baseline;
        ctx->PushState();
        if (auto probe = ctx->CreateTextLayout("Ag", false)) {
            probe->SetFontStyle(font);
            if (auto height = TextAttributeFactory::CreateAbsoluteLineHeight(advance)) {
                height->SetRange(0, 2);
                probe->InsertAttribute(std::move(height));
            }
            if (probe->GetBaseline() > 0) baseline = probe->GetBaseline();
        }
        ctx->PopState();
        return baseline;
    }

    // The editor's lines set so their baselines lie the text's line spacing
    // apart, as the drawing puts them: a line of exactly `advance` centres
    // its fonts in it (a larger font's baseline lower, a line of two fonts
    // taller), so each line after the first gets the height that brings its
    // baseline one spacing below the last one's. Each paragraph's height in
    // document units, and how far below the first line's top its baseline
    // lies - measured as the editor lays the lines out.
    struct EditorLines {
        std::vector<double> heights;
        double firstBaseline = 0.0;
    };
    EditorLines EditorLineHeights(IRenderContext* ctx, const UCRichDocument& words, const VectorText& text,
                                  double advance) {
        EditorLines lines;
        const FontStyle base = SpanFont(text.BaseStyle, text.BaseStyle);
        lines.firstBaseline = EditorBaseline(ctx, base, advance);
        // The part of a line below its baseline, which with the next line's
        // part above it makes the spacing.
        double below = advance - lines.firstBaseline;
        for (size_t k = 0; k < words.blocks.size(); ++k) {
            const RichDocBlock& block = words.blocks[k];
            std::string all = UCRichDocument::ConcatenateRunText(block.runs);
            // The spaces a line ends with take no room in the editor.
            size_t used = all.find_last_not_of(' ');
            used = used == std::string::npos ? 0 : used + 1;
            double height = advance;
            if (ctx && used > 0 && all.find('\n') == std::string::npos) {
                ctx->PushState();
                if (auto probe = ctx->CreateDocumentTextLayout(all.substr(0, used))) {
                    probe->SetFontStyle(base);
                    probe->SetLineSpacing(0.0f);
                    int at = 0;
                    for (const RichTextRun& run : block.runs) {
                        const int from = std::min<int>(at, static_cast<int>(used));
                        at += static_cast<int>(run.text.size());
                        const int to = std::min<int>(at, static_cast<int>(used));
                        if (from >= to) continue;
                        auto put = [&](std::unique_ptr<ITextAttribute> attribute) {
                            if (!attribute) return;
                            attribute->SetRange(from, to);
                            probe->InsertAttribute(std::move(attribute));
                        };
                        if (run.bold) put(TextAttributeFactory::CreateFontWeight(FontWeight::Bold));
                        if (run.italic) put(TextAttributeFactory::CreateFontStyle(FontSlant::Italic));
                        if (!run.fontFamily.empty()) put(TextAttributeFactory::CreateFontFamily(run.fontFamily));
                        if (run.fontSizePt > 0.0f) put(TextAttributeFactory::CreateFontSize(run.fontSizePt));
                    }
                    if (auto exactly = TextAttributeFactory::CreateAbsoluteLineHeight(advance)) {
                        exactly->SetRange(0, static_cast<int>(used));
                        probe->InsertAttribute(std::move(exactly));
                    }
                    // A line of height h has its baseline (h + top) / 2 below
                    // its top and reaches (h - bottom) / 2 below it, `top` and
                    // `bottom` of its fonts (what the editor's text layout does
                    // with a line of a set height).
                    const double baseline = probe->GetBaseline();
                    const double tall = probe->GetLayoutHeight();
                    if (baseline > 0.0 && tall > 0.0) {
                        const double top = 2.0 * baseline - advance;
                        const double bottom = top - 2.0 * (tall - advance);
                        if (k == 0) {
                            lines.firstBaseline = baseline;
                        } else {
                            height = std::max(1.0, 2.0 * (advance - below) - top);
                        }
                        below = (height - bottom) / 2.0;
                        ctx->PopState();
                        lines.heights.push_back(height);
                        continue;
                    }
                }
                ctx->PopState();
            }
            // An empty line (or one this cannot measure) is the spacing tall:
            // the next line's baseline a spacing below where its own would be.
            lines.heights.push_back(height);
        }
        return lines;
    }

    // A run of the editor in a span's style, against the text's base style
    // (which is the editor's base font). Underline and strikethrough are the
    // runs' own, always stated.
    RichTextRun RunFromSpan(const VectorTextStyle& span, const VectorTextStyle& base) {
        RichTextRun run;
        const bool baseBold = base.Weight >= FontWeight::Bold;
        const bool baseItalic = base.Slant != FontSlant::Normal;
        run.bold = span.Weight >= FontWeight::Bold && !baseBold;
        run.italic = span.Slant != FontSlant::Normal && !baseItalic;
        run.underline = span.Underline;
        run.strikethrough = span.StrikeThrough;
        if (!span.FontFamily.empty() && span.FontFamily != base.FontFamily) run.fontFamily = span.FontFamily;
        if (span.FontSize > 0 && std::fabs(span.FontSize - base.FontSize) > 1e-3f)
            run.fontSizePt = span.FontSize * kTextPointsPerUnit;
        if (std::fabs(span.LetterSpacing - base.LetterSpacing) > 1e-4f)
            run.letterSpacingPt = span.LetterSpacing * kTextPointsPerUnit;
        if (span.FillColor) run.color = span.FillColor->ToHexString();
        return run;
    }

    // "#RRGGBB" (a run's colour) as a colour; nothing for anything else.
    std::optional<Color> ColourOfHex(const std::string& hex) {
        if (hex.size() != 7 || hex[0] != '#') return std::nullopt;
        unsigned value = 0;
        for (size_t i = 1; i < 7; ++i) {
            const char c = hex[i];
            const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                            : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) return std::nullopt;
            value = value * 16 + static_cast<unsigned>(digit);
        }
        return Color(static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value));
    }

    // A text's words as the editor's document: a paragraph for each line -
    // a span placed on a lower baseline starts one, so does a line break in
    // a span's text - and a run for each span.
    std::shared_ptr<UCRichDocument> WordsOfText(const VectorText& text) {
        const double lineAdvance = LineAdvance(text);
        auto words = std::make_shared<UCRichDocument>();
        words->blocks.emplace_back();
        double lineY = text.Position.y;
        for (const auto& span : text.Spans) {
            if (span.Position.has_value() && std::fabs(span.Position->y - lineY) > 1e-6) {
                // Lines left empty in between stay, as empty paragraphs.
                const double lines = lineAdvance > 0 ? std::round((span.Position->y - lineY) / lineAdvance) : 1.0;
                const int count = static_cast<int>(std::clamp(lines, 1.0, 1000.0));
                for (int i = 0; i < count; ++i) words->blocks.emplace_back();
                lineY = span.Position->y;
            }
            const RichTextRun style = RunFromSpan(span.Style, text.BaseStyle);
            size_t start = 0;
            for (;;) {
                const size_t nl = span.Text.find('\n', start);
                const std::string piece = span.Text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
                if (!piece.empty()) {
                    RichTextRun run = style;
                    run.text = piece;
                    words->blocks.back().runs.push_back(run);
                }
                if (nl == std::string::npos) break;
                words->blocks.emplace_back();
                lineY += lineAdvance;
                start = nl + 1;
            }
        }
        return words;
    }

    // The editor's lines: a paragraph each, and each line break inside one.
    std::vector<std::vector<const RichTextRun*>> LinesOfWords(const UCRichDocument& words) {
        std::vector<std::vector<const RichTextRun*>> lines;
        for (const auto& block : words.blocks) {
            lines.emplace_back();
            for (const auto& run : block.runs) {
                if (run.lineBreakBefore) lines.emplace_back();
                if (run.mediaIndex >= 0 || run.text.empty()) continue;
                lines.back().push_back(&run);
            }
        }
        return lines;
    }

    // A run's style in the drawing: the text's base style with what the run
    // sets of its own.
    VectorTextStyle StyleOfRun(const RichTextRun& run, const VectorTextStyle& base) {
        VectorTextStyle st = base;
        if (run.bold) st.Weight = FontWeight::Bold;
        if (run.italic) st.Slant = FontSlant::Italic;
        st.Underline = run.underline;
        st.StrikeThrough = run.strikethrough;
        if (!run.fontFamily.empty()) st.FontFamily = run.fontFamily;
        if (run.fontSizePt > 0) st.FontSize = run.fontSizePt / kTextPointsPerUnit;
        if (run.letterSpacingPt) st.LetterSpacing = *run.letterSpacingPt / kTextPointsPerUnit;
        st.FillColor = ColourOfHex(run.color);
        return st;
    }

    // The spans of what was typed: one a run, the first of each line after
    // the first placed on its own baseline, a line spacing below the last.
    std::vector<TextSpanData> SpansOfWords(const UCRichDocument& words, const VectorText& model) {
        const double lineAdvance = LineAdvance(model);
        std::vector<TextSpanData> spans;
        const auto lines = LinesOfWords(words);
        for (size_t k = 0; k < lines.size(); ++k) {
            bool first = true;
            for (const RichTextRun* run : lines[k]) {
                TextSpanData span;
                span.Style = StyleOfRun(*run, model.BaseStyle);
                std::string piece = run->text;
                piece.erase(std::remove(piece.begin(), piece.end(), '\n'), piece.end());
                span.Text = piece;
                if (first && k > 0)
                    span.Position = Point2Dd(model.Position.x, model.Position.y + static_cast<double>(k) * lineAdvance);
                first = false;
                spans.push_back(std::move(span));
            }
        }
        return spans;
    }

    bool SameTextStyle(const VectorTextStyle& a, const VectorTextStyle& b) {
        return a.FontFamily == b.FontFamily && std::fabs(a.FontSize - b.FontSize) < 1e-4f &&
               a.Weight == b.Weight && a.Slant == b.Slant && a.Anchor == b.Anchor &&
               std::fabs(a.LetterSpacing - b.LetterSpacing) < 1e-4f && std::fabs(a.LineHeight - b.LineHeight) < 1e-4f &&
               a.Underline == b.Underline && a.StrikeThrough == b.StrikeThrough && a.FillColor == b.FillColor;
    }

    bool SameSpans(const std::vector<TextSpanData>& a, const std::vector<TextSpanData>& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) {
            const auto& x = a[i]; const auto& y = b[i];
            if (x.Text != y.Text || x.Position.has_value() != y.Position.has_value()) return false;
            if (x.Position && (std::fabs(x.Position->x - y.Position->x) > 1e-6 || std::fabs(x.Position->y - y.Position->y) > 1e-6)) return false;
            if (!SameTextStyle(x.Style, y.Style)) return false;
        }
        return true;
    }

    RichTextAlign AlignOfAnchor(TextAnchor anchor) {
        return anchor == TextAnchor::Middle ? RichTextAlign::Center
             : anchor == TextAnchor::End ? RichTextAlign::Right : RichTextAlign::Left;
    }

    TextAnchor AnchorOfAlign(int align) {
        return align == 1 ? TextAnchor::Middle : align == 2 ? TextAnchor::End : TextAnchor::Start;
    }

    int AlignOfTextAnchor(TextAnchor anchor) {
        return anchor == TextAnchor::Middle ? 1 : anchor == TextAnchor::End ? 2 : 0;
    }

    // The frame of the editor: as big as the canvas and over it, so the
    // editor is cut off where the text runs past what the canvas shows
    // instead of drawing over the panels beside it. A press on it - outside
    // the editor - finishes the text; the pointer's moves and the wheel go
    // on to the canvas below (same bounds, so the same coordinates).
    class TextEditorHost : public UltraCanvasContainer {
    public:
        explicit TextEditorHost(const std::string& id) : UltraCanvasContainer(id) {}
        std::function<void()> onPressOutside;
        UltraCanvasUIElement* passTo = nullptr;
        bool OnEvent(const UCEvent& event) override {
            if (event.type == UCEventType::MouseDown || event.type == UCEventType::MouseDoubleClick) {
                if (onPressOutside) onPressOutside();
                return true;
            }
            if (passTo && (event.type == UCEventType::MouseMove || event.type == UCEventType::MouseWheel))
                return passTo->OnEvent(event);
            return UltraCanvasContainer::OnEvent(event);
        }
    };
}

RichTextEditStyle ArtCreatorWindow::TextEditorStyle() const {
    RichTextEditStyle style;
    if (!textSession || !textSession->model) return style;
    const VectorText& t = *textSession->model;
    style.baseFont = SpanFont(t.BaseStyle, t.BaseStyle);
    Color colour = Colors::Black;
    if (t.Style.Fill.has_value())
        if (const auto* c = std::get_if<Color>(&*t.Style.Fill)) colour = *c;
    colour.a = static_cast<uint8_t>(std::clamp(colour.a * t.Style.FillOpacity, 0.0f, 255.0f));
    style.textColor = colour;
    style.backgroundColor = Colors::Transparent;
    style.drawBorder = false;
    style.padding = 0.0f;
    style.blockSpacing = 0.0f;
    style.paragraphLeading = 0.0f;
    style.letterSpacing = t.BaseStyle.LetterSpacing;
    style.selectionColor = Color(64, 128, 255, 96);
    // A caret that shows on any colour: the text's, made opaque, unless it
    // is nearly white.
    const int light = (colour.r * 299 + colour.g * 587 + colour.b * 114) / 1000;
    style.cursorColor = light > 225 ? Color(30, 30, 40, 255) : Color(colour.r, colour.g, colour.b, 255);
    return style;
}

void ArtCreatorWindow::StampEditorParagraphs() {
    if (!textSession || !textEditor) return;
    auto words = textEditor->GetDocument();
    if (!words) return;
    const VectorText& t = *textSession->model;
    if (!textMeasure) textMeasure = CreateRenderContext(Size2Di(4, 4), nullptr);
    const EditorLines lines = EditorLineHeights(textMeasure.get(), *words, t, LineAdvance(t));
    const RichTextAlign align = AlignOfAnchor(t.BaseStyle.Anchor);
    bool changed = false;
    for (size_t k = 0; k < words->blocks.size(); ++k) {
        RichDocBlock& block = words->blocks[k];
        const float heightPt = static_cast<float>(lines.heights[k]) * kTextPointsPerUnit;
        if (std::fabs(block.lineHeightPt - heightPt) > 1e-4f || block.lineHeightAtLeast || block.align != align) {
            block.lineHeightPt = heightPt;
            block.lineHeightAtLeast = false;
            block.align = align;
            changed = true;
        }
    }
    if (changed) textEditor->InvalidateDocument();
}

void ArtCreatorWindow::BeginTextEdit(const Point2Dd& docPoint, const std::shared_ptr<VectorText>& text) {
    if (!document || !canvas) return;
    CommitTextEdit();
    if (!textMeasure) textMeasure = CreateRenderContext(Size2Di(4, 4), nullptr);

    auto session = std::make_unique<TextEditSession>();
    if (text) {
        session->elementId = text->Id;
        session->model = std::static_pointer_cast<VectorText>(text->Clone());
        session->toDocument = text->GetGlobalTransform();
        // The bar shows the text's own attributes, and a new text starts in them.
        const VectorTextStyle& b = text->BaseStyle;
        if (!b.FontFamily.empty()) toolOptions.textFont = b.FontFamily;
        toolOptions.textSize = std::max(1.0f, b.FontSize);
        toolOptions.textBold = b.Weight >= FontWeight::Bold;
        toolOptions.textItalic = b.Slant != FontSlant::Normal;
        toolOptions.textUnderline = b.Underline;
        toolOptions.textStrike = b.StrikeThrough;
        toolOptions.textAlign = AlignOfTextAnchor(b.Anchor);
        toolOptions.textLineSpacing = (b.LineHeight > 0 ? b.LineHeight : 1.2f) * 100.0f;
        toolOptions.textLetterSpacing = b.LetterSpacing;
    } else {
        auto model = std::make_shared<VectorText>();
        model->Position = docPoint;
        VectorTextStyle& b = model->BaseStyle;
        b.FontFamily = toolOptions.textFont;
        b.FontSize = std::max(1.0f, toolOptions.textSize);
        b.Weight = toolOptions.textBold ? FontWeight::Bold : FontWeight::Normal;
        b.Slant = toolOptions.textItalic ? FontSlant::Italic : FontSlant::Normal;
        b.Underline = toolOptions.textUnderline;
        b.StrikeThrough = toolOptions.textStrike;
        b.Anchor = AnchorOfAlign(toolOptions.textAlign);
        b.LineHeight = std::max(0.1f, toolOptions.textLineSpacing / 100.0f);
        b.LetterSpacing = toolOptions.textLetterSpacing;
        model->Style.Fill = fillColour;
        session->model = model;
        session->toDocument = Matrix3x3::Identity();
    }
    session->startWords = WordsOfText(*session->model);

    if (!textEditorHost) {
        auto host = std::make_shared<TextEditorHost>("ac-text-host");
        host->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
        if (!host->layoutItem.position) host->layoutItem.position = CSSLayout::Position();
        host->SetZIndex(OverlayZOrder::Overlays);
        host->SetBackgroundColor(Colors::Transparent);
        host->SetMouseCursor(UCMouseCursor::Text);
        host->passTo = canvas.get();
        host->onPressOutside = [this]() { CommitTextEdit(); };
        host->SetVisible(false);
        textEditor = std::make_shared<UltraCanvasRichTextEdit>("ac-text-editor", 0, 0, 10, 10);
        textEditor->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
        if (!textEditor->layoutItem.position) textEditor->layoutItem.position = CSSLayout::Position();
        textEditor->SetSpellCheckEnabled(false);
        textEditor->SetShowComments(false);
        textEditor->SetShowFontNotice(false);
        textEditor->SetZoomRange(1.0f / 64.0f, 256.0f);
        // The box grows with what is typed; a new line is set as the others.
        textEditor->onDocumentChanged = [this]() {
            StampEditorParagraphs();
            // A new, empty line of a text underlined or struck through as
            // a whole is typed that way too (Enter leaves the line it ends
            // behind with what it was typed in).
            if (textSession && textEditor && !textSession->arming && !textEditor->HasSelection()) {
                const VectorTextStyle& b = textSession->model->BaseStyle;
                const RichDocPosition caret = textEditor->GetEditor().GetCaret();
                auto words = textEditor->GetDocument();
                if ((b.Underline || b.StrikeThrough) && words && caret.cellRow < 0 &&
                    caret.blockIndex >= 0 && caret.blockIndex < static_cast<int>(words->blocks.size())) {
                    bool empty = true;
                    for (const auto& run : words->blocks[static_cast<size_t>(caret.blockIndex)].runs)
                        empty = empty && run.text.empty();
                    if (empty) {
                        RichCharFormatDelta armed;
                        if (b.Underline) { armed.setUnderline = true; armed.underline = true; }
                        if (b.StrikeThrough) { armed.setStrikethrough = true; armed.strikethrough = true; }
                        textSession->arming = true;   // arming may report a change: not again
                        textEditor->ApplyCharFormat(armed);
                        if (textSession) textSession->arming = false;
                    }
                }
            }
            PlaceTextEditor();
        };
        // The bar follows the caret.
        textEditor->onSelectionChanged = [this]() { SyncTextBar(); };
        // Ctrl+wheel over the text zooms the canvas, which the editor follows.
        textEditor->onZoomChanged = [this](float zoom) {
            if (!textSession || !canvas) return;
            const double scale = std::sqrt(std::max(1e-12, std::fabs(textSession->toDocument.Determinant())));
            const double canvasZoom = zoom / scale;
            if (std::fabs(canvas->GetZoom() - canvasZoom) > 1e-6) canvas->SetZoom(canvasZoom);
            PlaceTextEditor();
        };
        host->AddChild(textEditor);
        // Beside the canvases, whose bounds it is placed by.
        pages->AddChild(host);
        textEditorHost = host;
    }

    textSession = std::move(session);
    textEditor->SetStyle(TextEditorStyle());
    // The editor edits a copy: the session keeps what it opened with.
    textEditor->SetDocument(std::make_shared<UCRichDocument>(*textSession->startWords));
    StampEditorParagraphs();
    textEditor->GetEditor().SetCaret(textEditor->GetEditor().DocumentEnd());
    if (!text && (toolOptions.textUnderline || toolOptions.textStrike)) {
        // A new text is typed underlined or struck through as the bar says.
        RichCharFormatDelta armed;
        armed.setUnderline = true;     armed.underline = toolOptions.textUnderline;
        armed.setStrikethrough = true; armed.strikethrough = toolOptions.textStrike;
        textEditor->ApplyCharFormat(armed);
    }
    textEditor->SetModified(false);

    // The text itself is left out of the drawing while its words are typed
    // over it, and out of the selection (its handles would frame nothing).
    if (text) {
        text->Style.Visible = false;
        selection->Clear();
    }
    textEditorHost->SetVisible(true);
    PlaceTextEditor();
    SyncTextBar();
    textEditor->SetFocus(true);
    if (statusHint) {
        statusHint->SetText(text ? Tr("Editing the text: Enter starts a new line; Escape, Ctrl+Enter or a click outside finishes")
                                 : Tr("Typing a new text: Enter starts a new line; Escape, Ctrl+Enter or a click outside finishes"));
    }
    canvas->Refresh();
}

void ArtCreatorWindow::PlaceTextEditor() {
    if (!textSession || !textEditor || !textEditorHost || !canvas) return;
    const VectorText& t = *textSession->model;
    // The text's own scale (its transform and its groups'), so a text drawn
    // twice as large is typed twice as large; a turn or a slant is not
    // followed - the words are typed upright at the text's start.
    const Matrix3x3& m = textSession->toDocument;
    const double scale = std::sqrt(std::max(1e-12, std::fabs(m.Determinant())));
    const double zoom = canvas->GetZoom() * scale;
    if (std::fabs(textEditor->GetZoom() - zoom) > 1e-6) textEditor->SetZoom(static_cast<float>(zoom));

    const Rect2Df c = canvas->GetBounds();
    textEditorHost->layoutItem.position->left = CSSLayout::Dimension::Px(c.x);
    textEditorHost->layoutItem.position->top = CSSLayout::Dimension::Px(c.y);
    textEditorHost->size.width = CSSLayout::Dimension::Px(c.width);
    textEditorHost->size.height = CSSLayout::Dimension::Px(c.height);

    // What is typed, as the drawing will hold it: its widest line sets the
    // editor's width (with room for the next letters, so it never wraps),
    // its lines its height.
    const double advance = LineAdvance(t);
    double baseline = EditorBaseline(textMeasure.get(), SpanFont(t.BaseStyle, t.BaseStyle), advance);
    if (auto words = textEditor->GetDocument())
        baseline = EditorLineHeights(textMeasure.get(), *words, t, advance).firstBaseline;
    double widest = 0;
    int lineCount = 1;
    // The lines' heights as their largest letters need them: the editor
    // lays a larger word out on its next frame, and a box sized before that
    // showed a scrollbar.
    double linesHeight = advance;
    if (auto words = textEditor->GetDocument()) {
        const auto lines = LinesOfWords(*words);
        lineCount = std::max<int>(1, static_cast<int>(lines.size()));
        linesHeight = 0;
        for (const auto& line : lines) {
            double width = 0;
            double lineHeight = advance;
            for (const RichTextRun* run : line) {
                const VectorTextStyle st = StyleOfRun(*run, t.BaseStyle);
                const FontStyle fs = SpanFont(st, t.BaseStyle);
                lineHeight = std::max(lineHeight, fs.fontSize / kTextPointsPerUnit * 1.3);
                size_t letters = 0;
                for (unsigned char ch : run->text) if ((ch & 0xC0) != 0x80) ++letters;
                width += static_cast<double>(letters) * st.LetterSpacing;   // the run's own, or the text's
                if (textMeasure) {
                    textMeasure->SetFontFace(fs.fontFamily, fs.fontWeight, fs.fontSlant);
                    textMeasure->SetFontSize(fs.fontSize);
                    width += textMeasure->GetTextLineWidth(run->text);
                } else {
                    width += static_cast<double>(letters) * fs.fontSize / kTextPointsPerUnit * 0.6;
                }
            }
            widest = std::max(widest, width);
            linesHeight += lineHeight;
        }
    }

    const double size = std::max(1.0f, t.BaseStyle.FontSize);
    const double contentHeight = std::max({static_cast<double>(textEditor->GetContentHeight()), advance * lineCount, linesHeight});
    const Point2Dd at = canvas->DocToView(m.Transform(t.Position));
    const double width = std::ceil((widest + size * 2.0) * zoom) + 4.0;
    // The lines start at the text's point, or centre on it, or end there -
    // as the editor aligns them in its box, so the box goes round the point
    // that way.
    double left = at.x;
    if (t.BaseStyle.Anchor == TextAnchor::Middle) left = at.x - width / 2.0;
    else if (t.BaseStyle.Anchor == TextAnchor::End) left = at.x - width;
    const double top = at.y - baseline * zoom;
    Rect2Dd& r = textSession->viewRect;
    r = Rect2Dd(std::floor(left), std::floor(top), width, std::ceil(contentHeight * zoom) + 2.0);
    textEditor->layoutItem.position->left = CSSLayout::Dimension::Px(static_cast<float>(r.x));
    textEditor->layoutItem.position->top = CSSLayout::Dimension::Px(static_cast<float>(r.y));
    textEditor->size.width = CSSLayout::Dimension::Px(static_cast<float>(r.width));
    textEditor->size.height = CSSLayout::Dimension::Px(static_cast<float>(r.height));
    textEditorHost->InvalidateLayout();
    pages->InvalidateLayout();
    pages->RequestRedraw();
    canvas->Refresh();
}

void ArtCreatorWindow::DrawTextEditFrame(IRenderContext* ctx) {
    if (!ctx || !textSession) return;
    // Where the words go: a dashed frame round the editor, in the canvas's
    // view coordinates (the host lies on the canvas, so the editor's are the same).
    const Rect2Dd& b = textSession->viewRect;
    if (b.width <= 0 || b.height <= 0) return;
    const Rect2Dd r(b.x - 2.5, b.y - 2.5, b.width + 5.0, b.height + 5.0);
    ctx->SetStrokeWidth(1.0);
    ctx->SetLineDash(UCDashPattern());
    ctx->SetStrokePaint(Color(255, 255, 255, 160));
    ctx->DrawRectangle(r);
    ctx->SetLineDash(UCDashPattern({4.0, 4.0}));
    ctx->SetStrokePaint(Color(30, 110, 230, 230));
    ctx->DrawRectangle(r);
    ctx->SetLineDash(UCDashPattern());
}

void ArtCreatorWindow::DropTextEdit() {
    if (!textSession) return;
    textSession.reset();
    if (textEditorHost) textEditorHost->SetVisible(false);
    if (body) body->RequestRedraw();
}

void ArtCreatorWindow::CommitTextEdit() {
    if (!textSession) return;
    // Null from here on, so a commit that re-enters (a focus change, the
    // history's notifications) finds nothing to commit twice.
    std::unique_ptr<TextEditSession> session = std::move(textSession);
    std::shared_ptr<UCRichDocument> words = textEditor ? textEditor->GetDocument() : nullptr;
    if (textEditorHost) textEditorHost->SetVisible(false);
    if (window && textEditor && window->GetFocusedElement() == textEditor.get()) canvas->SetFocus(true);
    if (body) body->RequestRedraw();
    if (!document) return;

    ElementPtr existing = session->elementId.empty() ? nullptr : document->FindElementById(session->elementId);
    auto* edited = existing ? dynamic_cast<VectorText*>(existing.get()) : nullptr;
    if (edited) edited->Style.Visible = session->model->Style.Visible;
    canvas->Refresh();
    if (!words) return;

    VectorText& model = *session->model;
    std::vector<TextSpanData> spans = SpansOfWords(*words, model);
    bool blank = true;
    for (const auto& span : spans) {
        if (span.Text.find_first_not_of(" \t") != std::string::npos) { blank = false; break; }
    }

    if (blank) {
        // Nothing typed: no text. An edited text emptied is deleted.
        if (edited) {
            const std::string id = session->elementId;
            history->Record(Tr("Delete Text"), [&]() {
                if (auto e = document->FindElementById(id))
                    if (auto parent = e->Parent.lock()) parent->RemoveChild(id);
            });
            if (statusHint) statusHint->SetText(Tr("The text was emptied, so it was deleted"));
        } else if (statusHint) {
            statusHint->SetText(Tr("Nothing was typed"));
        }
        return;
    }

    if (edited) {
        // Looked at, not changed: no undo step.
        if (SameSpans(edited->Spans, spans) && SameTextStyle(edited->BaseStyle, model.BaseStyle) && !session->fillChanged) {
            Reselect({session->elementId});
            return;
        }
        const std::string id = session->elementId;
        history->Record(Tr("Edit Text"), [&]() {
            auto e = document->FindElementById(id);
            auto* t = e ? dynamic_cast<VectorText*>(e.get()) : nullptr;
            if (!t) return;
            t->BaseStyle = model.BaseStyle;
            if (session->fillChanged) t->Style.Fill = model.Style.Fill;
            t->Spans = spans;
        });
        Reselect({id});
        if (statusHint) statusHint->SetText(Tr("Changed the text"));
        return;
    }

    auto text = std::static_pointer_cast<VectorText>(model.Clone());
    text->Spans = spans;
    text->Id = GenerateId("text");
    const std::string id = text->Id;
    history->Record(Tr("Text"), [&]() { if (auto layer = ActiveLayer()) layer->AddChild(text); });
    Reselect({id});
    if (statusHint) statusHint->SetText(Tr("Added the text: click it with the Text tool, or double-click it, to edit it"));
}

// ===========================================================================
// THE TEXT BAR
// ===========================================================================

void ArtCreatorWindow::BuildTextBar() {
    // The framework's text bar (UltraCanvasTextFormatBar); sizes in points,
    // the drawing's units.
    textBar = CreateTextFormatBar("ac-textbar", 50.0f);
    textBar->SetSizeUnit(" pt", 1, 2000, 1, 1);
    textBar->SetLetterSpacingUnit(" pt", -100, 1000, 1, 0.5);
    textBar->SetBackgroundColor(Color(228, 228, 232, 255));   // the transform bar's, whose place it takes
    textBar->onFormatChanged = [this](TextFormatAttribute attribute, const TextFormat& f) {
        toolOptions.textFont = f.fontFamily;
        toolOptions.textSize = f.size;
        toolOptions.textBold = f.bold;
        toolOptions.textItalic = f.italic;
        toolOptions.textUnderline = f.underline;
        toolOptions.textStrike = f.strikethrough;
        toolOptions.textAlign = static_cast<int>(f.align);
        toolOptions.textLineSpacing = f.lineSpacing;
        toolOptions.textLetterSpacing = f.letterSpacing;
        static const char* names[] = { "font", "size", "bold", "italic", "underline", "strike",
                                       "align", "line-spacing", "letter-spacing" };
        ApplyTextAttribute(names[static_cast<int>(attribute)]);
    };
    // After a control of the bar, the keys go back to the text being typed.
    textBar->onControlDone = [this]() {
        if (IsEditingText() && textEditor && textEditorHost && textEditorHost->IsVisible()) textEditor->SetFocus(true);
    };
    // The font list: the drawing's fonts on top, then the ones chosen last
    // (kept in the settings), then every installed font.
    textBar->onFontListOpening = [this]() { textBar->SetDocumentFonts(DocumentFonts()); };
    textBar->SetRecentFonts(settings.recentFonts);
    textBar->onRecentFontsChanged = [this](const std::vector<std::string>& fonts) {
        settings.Update([&fonts](ArtCreatorSettings& s) { s.recentFonts = fonts; });
    };
    textBar->SetVisible(false);
    window->AddChild(textBar);
    SyncTextBar();
}

std::vector<std::string> ArtCreatorWindow::DocumentFonts() const {
    std::vector<std::string> fonts;
    if (textSession && textSession->model && textEditor)
        AddTextFormatFonts(fonts, textSession->model->BaseStyle.FontFamily, textEditor->GetDocument().get());
    if (!document) return fonts;
    std::function<void(const std::shared_ptr<VectorElement>&)> visit = [&](const std::shared_ptr<VectorElement>& e) {
        if (!e) return;
        if (const auto* text = dynamic_cast<const VectorText*>(e.get())) {
            AddTextFormatFonts(fonts, text->BaseStyle.FontFamily, nullptr);
            for (const auto& span : text->Spans) AddTextFormatFonts(fonts, span.Style.FontFamily, nullptr);
        } else if (const auto* onPath = dynamic_cast<const VectorTextPath*>(e.get())) {
            for (const auto& span : onPath->Data.Spans) AddTextFormatFonts(fonts, span.Style.FontFamily, nullptr);
        } else if (const auto* group = dynamic_cast<const VectorGroup*>(e.get())) {
            for (const auto& child : group->Children) visit(child);
        }
    };
    for (const auto& layer : document->Layers)
        if (layer) for (const auto& child : layer->Children) visit(child);
    return fonts;
}

void ArtCreatorWindow::ShowTextBar(bool show) {
    if (!textBar || !transformBar) return;
    if (textBar->IsVisible() == show) return;
    textBar->SetVisible(show);
    transformBar->SetVisible(!show);
    if (show) SyncTextBar();
    window->InvalidateLayout();
    window->RequestRedraw();
}

void ArtCreatorWindow::SyncTextBar() {
    if (!textBar) return;
    // What the bar shows: the caret's (or the selected words') attributes
    // in the text being typed, else the first selected text's, else what a
    // new text starts in.
    auto formatOf = [](const VectorTextStyle& st) {
        TextFormat f;
        f.fontFamily = st.FontFamily.empty() ? std::string("Sans") : st.FontFamily;
        f.size = std::max(0.1f, st.FontSize);
        f.bold = st.Weight >= FontWeight::Bold;
        f.italic = st.Slant != FontSlant::Normal;
        f.underline = st.Underline;
        f.strikethrough = st.StrikeThrough;
        f.align = static_cast<TextFormatAlign>(AlignOfTextAnchor(st.Anchor));
        f.lineSpacing = (st.LineHeight > 0 ? st.LineHeight : 1.2f) * 100.0f;
        f.letterSpacing = st.LetterSpacing;
        return f;
    };
    TextFormat shown;
    shown.fontFamily = toolOptions.textFont;
    shown.size = toolOptions.textSize;
    shown.bold = toolOptions.textBold;
    shown.italic = toolOptions.textItalic;
    shown.underline = toolOptions.textUnderline;
    shown.strikethrough = toolOptions.textStrike;
    shown.align = static_cast<TextFormatAlign>(std::clamp(toolOptions.textAlign, 0, 2));
    shown.lineSpacing = toolOptions.textLineSpacing;
    shown.letterSpacing = toolOptions.textLetterSpacing;
    if (textSession && textEditor) {
        const RichCharFormatState state = textEditor->GetFormatState();
        shown = TextFormatAtCaret(state, formatOf(textSession->model->BaseStyle), kTextPointsPerUnit);
        // The colour picker shows the caret's colour too: the selected
        // words' own, else the text's.
        if (colorPicker && !syncingColours) {
            std::optional<Color> colour = state.colorMixed ? std::nullopt : ColourOfHex(state.color);
            if (colour) colour->a = fillColour.a;   // a word's colour has no opacity of its own
            if (!colour && textSession->model->Style.Fill.has_value())
                if (const auto* c = std::get_if<Color>(&*textSession->model->Style.Fill)) colour = *c;
            if (colour) {
                syncingColours = true;
                fillColour = *colour;
                colorPicker->SetForegroundColor(*colour, false);
                syncingColours = false;
            }
        }
    } else {
        for (const auto& e : selection->Elements()) {
            if (auto* t = e ? dynamic_cast<VectorText*>(e.get()) : nullptr) {
                shown = formatOf(t->BaseStyle);
                // Underlined or struck through all along, as the spans say.
                bool under = !t->Spans.empty(), strike = !t->Spans.empty();
                for (const auto& span : t->Spans) { under = under && span.Style.Underline; strike = strike && span.Style.StrikeThrough; }
                shown.underline = under;
                shown.strikethrough = strike;
                break;
            }
        }
    }
    textBar->SetFormat(shown);
}

void ArtCreatorWindow::ApplyTextAttribute(const std::string& attribute) {
    if (!document) return;
    const bool character = attribute == "font" || attribute == "size" || attribute == "bold" ||
                           attribute == "italic" || attribute == "underline" || attribute == "strike" ||
                           attribute == "letter-spacing";
    // An attribute in a text's style, as the options now say.
    auto applyTo = [&](VectorTextStyle& style) {
        if (attribute == "font") style.FontFamily = toolOptions.textFont;
        else if (attribute == "size") style.FontSize = std::max(1.0f, toolOptions.textSize);
        else if (attribute == "bold") style.Weight = toolOptions.textBold ? FontWeight::Bold : FontWeight::Normal;
        else if (attribute == "italic") style.Slant = toolOptions.textItalic ? FontSlant::Italic : FontSlant::Normal;
        else if (attribute == "underline") style.Underline = toolOptions.textUnderline;
        else if (attribute == "strike") style.StrikeThrough = toolOptions.textStrike;
        else if (attribute == "align") style.Anchor = AnchorOfAlign(toolOptions.textAlign);
        else if (attribute == "line-spacing") style.LineHeight = std::max(0.1f, toolOptions.textLineSpacing / 100.0f);
        else if (attribute == "letter-spacing") style.LetterSpacing = toolOptions.textLetterSpacing;
    };

    if (textSession && textEditor) {
        if (character && textEditor->HasSelection()) {
            // The selected words take it, as spans of their own.
            static const std::map<std::string, TextFormatAttribute> which = {
                { "font", TextFormatAttribute::Font }, { "size", TextFormatAttribute::Size },
                { "bold", TextFormatAttribute::Bold }, { "italic", TextFormatAttribute::Italic },
                { "underline", TextFormatAttribute::Underline }, { "strike", TextFormatAttribute::Strikethrough },
                { "letter-spacing", TextFormatAttribute::LetterSpacing } };
            const RichCharFormatDelta delta = TextFormatCharDelta(which.at(attribute), textBar->GetFormat(), kTextPointsPerUnit);
            textEditor->ApplyCharFormat(delta);
        } else {
            // Nothing selected, or a paragraph attribute: the whole text -
            // its base style, and every run gives up its own setting of it.
            applyTo(textSession->model->BaseStyle);
            if (auto words = textEditor->GetDocument()) {
                for (auto& block : words->blocks) {
                    for (auto& run : block.runs) {
                        if (attribute == "font") run.fontFamily.clear();
                        else if (attribute == "size") run.fontSizePt = 0.0f;
                        else if (attribute == "bold") run.bold = false;
                        else if (attribute == "italic") run.italic = false;
                        else if (attribute == "underline") run.underline = toolOptions.textUnderline;
                        else if (attribute == "strike") run.strikethrough = toolOptions.textStrike;
                        else if (attribute == "letter-spacing") run.letterSpacingPt.reset();
                    }
                }
            }
            if (attribute == "underline" || attribute == "strike") {
                // ... and what is typed next.
                RichCharFormatDelta armed;
                if (attribute == "underline") { armed.setUnderline = true; armed.underline = toolOptions.textUnderline; }
                else { armed.setStrikethrough = true; armed.strikethrough = toolOptions.textStrike; }
                textEditor->ApplyCharFormat(armed);
            }
            textEditor->SetStyle(TextEditorStyle());
            StampEditorParagraphs();
            textEditor->InvalidateDocument();
        }
        textEditor->SetFocus(true);
        PlaceTextEditor();
        SyncTextBar();
        return;
    }

    // Otherwise the selected texts, as one undo step (a run of a spinner's
    // steps as one).
    std::vector<std::string> ids;
    for (const auto& e : selection->Elements())
        if (e && e->Type == VectorElementType::Text) ids.push_back(e->Id);
    if (ids.empty()) return;
    const std::map<std::string, std::string> labels = {
        { "font", Tr("Text Font") }, { "size", Tr("Text Size") }, { "bold", Tr("Text Bold") },
        { "italic", Tr("Text Italic") }, { "underline", Tr("Text Underline") },
        { "strike", Tr("Text Strikethrough") }, { "align", Tr("Text Alignment") },
        { "line-spacing", Tr("Line Spacing") }, { "letter-spacing", Tr("Letter Spacing") } };
    const auto label = labels.find(attribute);
    if (label == labels.end()) return;
    const auto all = selection->Ids();
    history->Record(label->second, [&]() {
        for (const auto& id : ids) {
            auto e = document->FindElementById(id);
            auto* t = e ? dynamic_cast<VectorText*>(e.get()) : nullptr;
            if (!t) continue;
            const double oldAdvance = LineAdvance(*t);
            applyTo(t->BaseStyle);
            for (auto& span : t->Spans) applyTo(span.Style);
            // The lines move to the new spacing (the size's or the line
            // spacing's): each stays the same number of lines down.
            const double newAdvance = LineAdvance(*t);
            if (oldAdvance > 0 && std::fabs(newAdvance - oldAdvance) > 1e-9) {
                for (auto& span : t->Spans) {
                    if (!span.Position) continue;
                    const double lines = std::round((span.Position->y - t->Position.y) / oldAdvance);
                    span.Position->y = t->Position.y + lines * newAdvance;
                }
            }
        }
    }, attribute == "size" || attribute == "line-spacing" || attribute == "letter-spacing");
    Reselect(all);
}

// ===========================================================================
// ICON MODE
// ===========================================================================

void ArtCreatorWindow::CmdNewIcon(int pixels) {
    // In a tab of its own - or the untouched new drawing's.
    {
        if (!ActiveTabIsPristine()) AddDrawingTab();
        // One document unit a pixel, as icons are saved: an SVG of
        // width="24" height="24" viewBox="0 0 24 24".
        auto doc = std::make_shared<VectorDocument>();
        doc->Size = Size2Dd{static_cast<double>(pixels), static_cast<double>(pixels)};
        doc->ViewBox = Rect2Dd{0, 0, static_cast<double>(pixels), static_cast<double>(pixels)};
        doc->AddLayer(Tr("Layer 1"));
        EnsureIds(*doc);
        SetDocument(doc, "");
        SetIconSize(pixels);
        canvas->ZoomToPage();
        if (statusHint) statusHint->SetText(TrF("New {0} px icon: draw on the pixel grid, the panel shows it at its size", pixels));
    }
}

double ArtCreatorWindow::IconPixel() const {
    if (iconSize <= 0 || !document || document->ViewBox.width <= 0) return 0;
    return document->ViewBox.width / iconSize;
}

int ArtCreatorWindow::IconRasterHeight() const {
    const double p = IconPixel();
    if (p <= 0) return 0;
    return std::max(1, static_cast<int>(std::lround(document->ViewBox.height / p)));
}

void ArtCreatorWindow::SetIconSize(int pixels) {
    const bool wasOn = iconSize > 0;
    iconSize = std::max(0, pixels);
    if (iconSize > 0 && !wasOn) {
        gridBeforeIcon = canvas->GetGrid();
        snapBeforeIcon = canvas->GetSnapOptions();
    }
    const double p = IconPixel();
    toolContext.iconPixel = p;
    if (iconSize > 0 && p > 0) {
        // Major lines every few pixels, and every pixel once the view is
        // close enough for them to be told apart (the canvas shows minor
        // lines from minPixelSpacing on).
        const int major = iconSize <= 32 ? 4 : iconSize <= 96 ? 8 : 16;
        VectorGridSpec grid = gridBeforeIcon;
        grid.spacing = p * major;
        grid.subdivisions = major;
        grid.visible = iconGrid;
        canvas->SetGrid(grid);
        // The pixel grid is snapped to here (IconEvent), knowing the line
        // width; the canvas's own grid snap would only know pixel edges.
        VectorSnapOptions snap = snapBeforeIcon;
        snap.toGrid = false;
        canvas->SetSnapOptions(snap);
        canvas->SetRulerUnit(p, "px");
        // New lines a whole number of pixels wide; none (0) stays none.
        const float whole = toolOptions.strokeWidth <= 0 ? 0.0f : static_cast<float>(std::max(1.0, std::round(toolOptions.strokeWidth / p)) * p);
        if (std::fabs(whole - toolOptions.strokeWidth) > 1e-4f) {
            toolOptions.strokeWidth = whole;
            RebuildLinePanel();
            RefreshLineWidthPreviews();
        }
    } else if (wasOn) {
        canvas->SetGrid(gridBeforeIcon);
        canvas->SetSnapOptions(snapBeforeIcon);
        canvas->SetRulerUnit(lastPage.PointsPerUnit(), ArtCreatorPageResult::UnitSymbol(lastPage.unit));
    }
    if (iconSizeBox) {
        int index = 0;
        const auto& sizes = ArtIconSizes();
        for (size_t i = 0; i < sizes.size(); ++i) if (sizes[i] == iconSize) index = static_cast<int>(i) + 1;
        if (iconSizeBox->GetSelectedIndex() != index) iconSizeBox->SetSelectedIndex(index, false);
    }
    if (iconPanel) iconPanel->SetVisible(iconSize > 0);
    RefreshIconPreview();
    RefreshTransformBar();   // lengths in icon pixels, or the page's unit
    UpdateStatus();
    canvas->Refresh();
}

bool ArtCreatorWindow::IconCentred() const {
    const double p = IconPixel();
    if (p <= 0) return false;
    auto odd = [p](double width) { return (std::max(1L, std::lround(width / p)) % 2) == 1; };
    if (activeTool == ArtToolId::Selector || activeTool == ArtToolId::ShapeEditor) {
        // moving or reshaping what is there: the selection's line decides
        for (const auto& e : selection->Elements())
            if (e && e->Style.Stroke.has_value() && e->Style.Stroke->Width > 0) {
                const double scale = std::sqrt(std::fabs(e->GetGlobalTransform().Determinant()));
                return odd(e->Style.Stroke->Width * (scale > 0 ? scale : 1.0));
            }
        return false;
    }
    return toolOptions.shapeStroke && toolOptions.strokeWidth > 0 && odd(toolOptions.strokeWidth);
}

VectorPointerEvent ArtCreatorWindow::IconEvent(const VectorPointerEvent& e) const {
    const double p = IconPixel();
    if (p <= 0 || !iconSnap) return e;
    VectorPointerEvent out = e;
    const bool centre = IconCentred();
    out.snapped = Point2Dd(SnapToPixel(e.snapped.x, p, document->ViewBox.x, centre),
                           SnapToPixel(e.snapped.y, p, document->ViewBox.y, centre));
    return out;
}

void ArtCreatorWindow::CmdSnapToPixels() {
    if (!document) return;
    const double p = IconPixel();
    if (p <= 0) {
        if (statusHint) statusHint->SetText(Tr("Snap to Pixels works on an icon: choose its size under Icon in the panel"));
        return;
    }
    // The selection, or everything on the visible, unlocked layers.
    std::vector<ElementPtr> targets = selection->Elements();
    if (targets.empty())
        for (const auto& layer : document->Layers) {
            if (!layer || !layer->Visible || layer->Locked) continue;
            for (const auto& c : layer->Children) if (c) targets.push_back(c);
        }
    if (targets.empty()) return;
    const auto ids = selection->Ids();
    PixelSnapResult result;
    history->Record(Tr("Snap to Pixels"), [&]() {
        result = SnapToPixels(targets, p, Point2Dd(document->ViewBox.x, document->ViewBox.y));
    });
    Reselect(ids);
    if (statusHint) {
        std::string msg = TrF(TrN("Snapped 1 shape to the {0} px grid", "Snapped {n} shapes to the {0} px grid",
                                  result.aligned), iconSize);
        if (result.skipped > 0)
            msg += "; " + TrN("1 left as it is (text, pictures, rotated shapes)",
                              Tr("{n} left as they are (text, pictures, rotated shapes)"), result.skipped);
        statusHint->SetText(msg);
    }
}

void ArtCreatorWindow::BuildIconPanel() {
    using namespace ArtOptionWidgets;
    // Built once and shown only in icon mode; nothing in it is rebuilt, so
    // the size box can switch icon mode off from its own callback.
    iconPanel = PanelCard("ac-icon", Tr("Icon"));
    const float cardInner = CardInnerWidth(*iconPanel);

    std::vector<std::string> sizes = {Tr("Off")};
    for (int n : ArtIconSizes()) sizes.push_back(TrF("{0} x {0} px", n));
    AddDropdown(*iconPanel, "ac-icon-size", Tr("Size"), sizes, 0, [this](int index) {
        const auto& all = ArtIconSizes();
        SetIconSize(index <= 0 || index > static_cast<int>(all.size()) ? 0 : all[index - 1]);
    });
    if (auto row = std::dynamic_pointer_cast<UltraCanvasContainer>(iconPanel->GetChildren().back()))
        if (!row->GetChildren().empty())
            iconSizeBox = std::dynamic_pointer_cast<UltraCanvasDropdown>(row->GetChildren().back());

    // grid, snapping, marks: one row where the three fit, and onto a second
    // line where they do not. Each box is as wide as its own text: at widths
    // fixed for the English words, the German ones were cut off ("Raste",
    // "Ausric", "Weiche mar").
    auto toggles = std::make_shared<UltraCanvasContainer>("ac-icon-toggles", 0, 0, 0, 0);
    toggles->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(4)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    toggles->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto toggle = [&](const std::string& id, const std::string& label, bool on,
                      const std::string& tip, std::function<void(bool)> changed) {
        auto cb = std::make_shared<UltraCanvasCheckbox>(id, 0, 0, 0, 24, label);
        cb->SetChecked(on);
        cb->SetTooltip(tip);
        cb->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        cb->onStateChanged = [changed](CheckedState, CheckedState n) { changed(n == CheckedState::Checked); };
        toggles->AddChild(cb);
    };
    toggle("ac-icon-grid", Tr("Grid"), iconGrid, Tr("Show the icon's pixel grid on the page"), [this](bool on) {
        iconGrid = on;
        VectorGridSpec g = canvas->GetGrid();
        g.visible = on;
        canvas->SetGrid(g);
    });
    toggle("ac-icon-snap", Tr("Snap"), iconSnap,
           Tr("Snap the pointer to the pixel grid: lines an odd number of pixels wide to pixel centres, "
              "the rest to pixel edges"), [this](bool on) { iconSnap = on; });
    toggle("ac-icon-soft", Tr("Mark soft"), iconMarkSoft,
           Tr("Mark the pixels the drawing only partly covers, on the page"), [this](bool on) { iconMarkSoft = on; canvas->Refresh(); });
    iconPanel->AddChild(toggles);
    AddButtonRow(*iconPanel, "ac-icon-snapnow", {{Tr("Snap to Pixels"), [this]() { CmdSnapToPixels(); }}});

    iconPreview = std::make_shared<ArtIconPreview>("ac-icon-preview", cardInner);
    iconPreview->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Start);
    iconPanel->AddChild(iconPreview);
    iconCaption = CreateLabel("ac-icon-caption", 0, 0, cardInner, 46, "");
    iconCaption->SetFontSize(11);
    iconCaption->SetWrap(TextWrap::WrapWord);
    iconCaption->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    iconPanel->AddChild(iconCaption);
    iconPanel->SetVisible(false);
    MakeFoldable(iconPanel, "icon");
    rightPanel->AddChild(iconPanel);
    LayoutIconPanel();
}

void ArtCreatorWindow::LayoutIconPanel() {
    if (!iconPanel) return;
    iconPanel->InvalidateLayout();
    if (rightPanel) rightPanel->RequestRedraw();
}

void ArtCreatorWindow::RefreshIconPreview() {
    if (!iconPreview) return;
    if (iconSize <= 0 || !document || IconPixel() <= 0) {
        iconRaster.reset();
        iconPreview->SetRaster(nullptr);
        if (iconCaption) iconCaption->SetText("");
        LayoutIconPanel();
        return;
    }
    const int w = iconSize, h = IconRasterHeight();
    auto raster = std::make_shared<ArtIconRaster>(RasterizeIcon(*document, w, h));
    iconRaster = raster;
    iconPreview->SetRaster(raster);
    if (iconCaption) {
        std::string text = TrF("{0} x {1} px: ", w, h);
        const size_t soft = raster->softPixels.size();
        if (!raster->error.empty()) text = TrF("Nothing drawn yet: {0}", raster->error);
        else if (raster->coveredPixels == 0) text += Tr("nothing drawn yet");
        else if (soft == 0) text += Tr("sharp, no soft pixels");
        else text += TrN("1 soft pixel (red). Curves and slants always leave some; a straight edge should leave none.",
                         "{n} soft pixels (red). Curves and slants always leave some; a straight edge should leave none.",
                         static_cast<long long>(soft));
        iconCaption->SetText(text);
    }
    LayoutIconPanel();
    canvas->Refresh();
}

void ArtCreatorWindow::DrawIconOverlay(IRenderContext* ctx, const VectorViewTransform& view) {
    if (!ctx || iconSize <= 0 || !iconMarkSoft || !iconRaster || !document) return;
    const double p = IconPixel();
    if (p <= 0 || view.DocToViewLength(p) < 4) return;   // too small on screen to mark
    const Rect2Dd vb = document->ViewBox;
    ctx->SetFillPaint(Color(230, 40, 40, 64));
    for (const auto& px : iconRaster->softPixels)
        ctx->FillRectangle(view.DocToView(Rect2Dd(vb.x + px.x * p, vb.y + px.y * p, p, p)));
}

// ===========================================================================
// PAGES (the page manager)
// ===========================================================================

namespace {
    constexpr float kPageThumbGap = 6.0f;   // between the page buttons, and the pages
}

std::unique_ptr<ArtDrawingPage> ArtCreatorWindow::MakePage(std::shared_ptr<VectorDocument> doc) {
    auto page = std::make_unique<ArtDrawingPage>();
    page->selection = std::make_shared<VectorSelection>();
    page->history = std::make_unique<VectorHistory>();
    if (doc) {
        page->history->SetDocument(doc);
        page->activeLayerIndex = std::max(0, static_cast<int>(doc->Layers.size()) - 1);
    }
    page->document = std::move(doc);
    // A page's notifications reach the window only while it is the one
    // edited; the others catch up when they are shown.
    // Its edits go on the drawing's undo list too, in the order made.
    VectorHistory* h = page->history.get();
    ArtDrawingPage* self = page.get();
    // A page not shown can change too (a script edits any page).
    h->onChanged = [this, h, self]() {
        if (h->LastChange() == VectorHistory::Change::Edit) NoteEdit(self, h->LastEditJoined());
        if (h == history) OnDocumentChanged();
    };
    VectorSelection* sel = page->selection.get();
    sel->AddListener([this, sel]() { if (sel == selection.get()) OnSelectionChanged(); });
    return page;
}

std::vector<std::unique_ptr<ArtDrawingPage>>& ArtCreatorWindow::Pages() {
    return drawings[activeDrawing]->pageList;
}

int ArtCreatorWindow::PageCount() const {
    if (activeDrawing < 0 || activeDrawing >= static_cast<int>(drawings.size())) return 0;
    return static_cast<int>(drawings[activeDrawing]->pageList.size());
}

int ArtCreatorWindow::ActivePageIndex() const {
    if (activeDrawing < 0 || activeDrawing >= static_cast<int>(drawings.size())) return 0;
    return drawings[activeDrawing]->activePage;
}

std::vector<const VectorDocument*> ArtCreatorWindow::PageDocuments() const {
    std::vector<const VectorDocument*> out;
    if (activeDrawing < 0 || activeDrawing >= static_cast<int>(drawings.size())) return out;
    for (const auto& page : drawings[activeDrawing]->pageList)
        if (page && page->document) out.push_back(page->document.get());
    return out;
}

void ArtCreatorWindow::StoreActivePage() {
    if (activeDrawing < 0 || activeDrawing >= static_cast<int>(drawings.size())) return;
    DrawingTab& d = *drawings[activeDrawing];
    if (d.activePage < 0 || d.activePage >= static_cast<int>(d.pageList.size())) return;
    d.pageList[d.activePage]->activeLayerIndex = activeLayerIndex;
}

void ArtCreatorWindow::ShowPage(int index) {
    if (activeDrawing < 0 || index < 0 || index >= PageCount()) return;
    DrawingTab& d = *drawings[activeDrawing];
    if (index == d.activePage && document == d.pageList[index]->document) return;
    // What is being typed and what a tool holds belong to the page left.
    CommitTextEdit();
    if (auto* t = ActiveTool()) t->Deactivate(toolContext);
    StoreActivePage();

    d.activePage = index;
    ArtDrawingPage& page = *d.pageList[index];
    document = page.document;
    selection = page.selection;
    history = page.history.get();
    activeLayerIndex = page.activeLayerIndex;
    toolContext.selection = selection.get();
    toolContext.history = history;
    transformBarIds.clear();
    canvas->SetSelection(selection);
    canvas->SetDocument(document);
    canvas->ZoomToPage();   // pages may differ in size

    SelectTool(activeTool);   // activated again, on this page
    for (int i = 0; i < static_cast<int>(thumbnails.size()); ++i)
        if (thumbnails[i]) thumbnails[i]->SetActive(i == index);
    ScrollPageIntoView(index);
    if (recorder) recorder->PageShown();
    RebuildLayerPanel();
    OnSelectionChanged();
    RefreshIconPreview();
    RefreshTransformBar();
    RefreshCommandStates();
    UpdateTitle();
    UpdateStatus();
    canvas->Refresh();
}

void ArtCreatorWindow::MakeFoldable(const std::shared_ptr<UltraCanvasGroupBox>& card, const std::string& name) {
    // A click on the title folds the card to its title bar or opens it, so
    // the cards below move up - the pages get the room the colours leave.
    // Remembered between starts (panels.folded).
    if (!card) return;
    card->SetCollapsible(true);
    card->SetCollapsed(settings.IsPanelFolded(name));
    card->onCollapsedChanged = [this, name](bool folded) {
        settings.Update([&name, folded](ArtCreatorSettings& st) { st.SetPanelFolded(name, folded); });
        if (rightPanel) rightPanel->InvalidateLayout();
    };
}

void ArtCreatorWindow::BuildPageManager() {
    // A card in the right-hand panel, as Xara's page gallery: four buttons
    // over the pages, each drawn small with its number and name, two to a
    // row, the page being edited marked. A click shows a page, a double
    // click names it. The panel scrolls; the card folds like the others.
    pageManager = PanelCard("ac-pages", Tr("Pages"));
    const float inner = CardInnerWidth(*pageManager);
    pageThumbWidth = std::floor((inner - kPageThumbGap) / 2.0f);

    // The buttons two by two: a row of two, twice.
    std::shared_ptr<UltraCanvasContainer> row;
    int inRow = 0;
    auto button = [&](const char* id, const std::string& label, const std::string& tip, std::function<void()> run) {
        if (!row || inRow == 2) {
            row = std::make_shared<UltraCanvasContainer>(std::string(id) + "-row", 0, 0, inner, 24);
            row->layout.SetFlexRow().SetFlexGap(kPageThumbGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
            row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            pageManager->AddChild(row);
            inRow = 0;
        }
        auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, pageThumbWidth, 24, label);
        ButtonStyle st = b->GetStyle();
        st.fontSize = 11.0f;
        b->SetStyle(st);
        b->SetTooltip(tip);
        b->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        b->onClick = [this, run = std::move(run)]() { CommitTextEdit(); run(); };
        row->AddChild(b);
        ++inRow;
    };
    button("ac-page-new", Tr("New page"), Tr("A new empty page after this one, the same size"), [this]() { RunCommand("page.new"); });
    button("ac-page-duplicate", Tr("Duplicate"), Tr("A copy of this page after it"), [this]() { RunCommand("page.duplicate"); });
    button("ac-page-delete", Tr("Delete"), Tr("Delete this page"), [this]() { CmdPageDelete(); });
    button("ac-page-help", Tr("Help..."), Tr("About pages"), [this]() { CmdPagesHelp(); });

    pageThumbs = std::make_shared<UltraCanvasContainer>("ac-page-thumbs", 0, 0, inner, 0);
    pageThumbs->layout.SetFlexColumn().SetFlexGap(kPageThumbGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    pageThumbs->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    pageManager->AddChild(pageThumbs);

    MakeFoldable(pageManager, "pages");
    pageManager->SetVisible(settings.showPageManager);
    rightPanel->AddChild(pageManager);
}

void ArtCreatorWindow::RebuildPageManager() {
    if (!pageThumbs || activeDrawing < 0) return;
    pageThumbs->ClearChildren();
    thumbnails.clear();
    const UltraCanvasTheme& look = UltraCanvasTheme::Current();
    const int n = PageCount();
    std::shared_ptr<UltraCanvasContainer> row;
    for (int i = 0; i < n; ++i) {
        const auto& page = Pages()[static_cast<size_t>(i)];
        // Two to a row; the row as tall as its taller page.
        if (i % 2 == 0) {
            float h = 0;
            for (int k = i; k < std::min(n, i + 2); ++k) {
                const auto& d = Pages()[static_cast<size_t>(k)]->document;
                h = std::max(h, ArtPageThumbnail::HeightFor(pageThumbWidth, d ? d->Size.width : 1, d ? d->Size.height : 1));
            }
            row = std::make_shared<UltraCanvasContainer>("ac-page-row-" + std::to_string(i / 2), 0, 0, 0, h);
            row->layout.SetFlexRow().SetFlexGap(kPageThumbGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
            row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            pageThumbs->AddChild(row);
        }
        auto thumb = std::make_shared<ArtPageThumbnail>("ac-page-" + std::to_string(i), pageThumbWidth);
        thumb->SetCaptionColor(look.roles.ink);
        thumb->SetPage(page->document, i + 1);
        thumb->SetActive(i == ActivePageIndex());
        thumb->onPick = [this, i]() { CommitTextEdit(); ShowPage(i); };
        thumb->onRename = [this, i]() { CmdPageRename(i); };
        thumb->onDrag = [this, i](const Point2Di& at) { OnPageDrag(i, at); };
        thumb->onDrop = [this, i](const Point2Di& at) { OnPageDrop(i, at); };
        thumb->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->AddChild(thumb);
        thumbnails.push_back(thumb);
    }
    pageThumbs->InvalidateLayout();
    if (rightPanel) rightPanel->InvalidateLayout();
    pageManager->RequestRedraw();
    // A page added at the end is not laid out yet: the panel follows it once
    // the rows have their places. The rows' container goes with the window.
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        std::weak_ptr<UltraCanvasContainer> rows = pageThumbs;
        app->StartTimer(80, false, [this, rows](TimerId) {
            if (rows.lock() && rows.lock() == pageThumbs) ScrollPageIntoView(ActivePageIndex());
        });
    }
}

void ArtCreatorWindow::ScrollPageIntoView(int index) {
    // The right-hand panel scrolls so the page's thumbnail shows, when the
    // Pages card is open.
    if (!rightPanel || !pageManager || !pageManager->IsVisible() || pageManager->IsCollapsed()) return;
    if (index < 0 || index >= static_cast<int>(thumbnails.size()) || !thumbnails[index]) return;
    const auto& thumb = thumbnails[index];
    const float top = thumb->GetPositionInWindow().y;
    const float bottom = top + thumb->GetHeight();
    const float viewTop = rightPanel->GetPositionInWindow().y;
    const int view = rightPanel->GetContentArea().height;
    const int at = rightPanel->GetVerticalScrollPosition();
    if (view <= 0 || thumb->GetHeight() <= 0) return;
    if (top < viewTop) rightPanel->ScrollToVertical(std::max(0, at - static_cast<int>(viewTop - top) - 4));
    else if (bottom > viewTop + view) rightPanel->ScrollToVertical(at + static_cast<int>(bottom - viewTop - view) + 4);
}

void ArtCreatorWindow::RefreshActiveThumbnail() {
    const int i = ActivePageIndex();
    if (i >= 0 && i < static_cast<int>(thumbnails.size()) && thumbnails[i]) thumbnails[i]->Invalidate();
}

// ----- the drawing's undo list -----

ArtCreatorScriptRecorder* ArtCreatorWindow::ActiveRecorder() const {
    return recorder && activeDrawing >= 0 && recorder->Records(drawings[activeDrawing].get()) ? recorder.get() : nullptr;
}

int ArtCreatorWindow::IndexOfPage(const ArtDrawingPage* page) const {
    if (activeDrawing < 0 || activeDrawing >= static_cast<int>(drawings.size()) || !page) return -1;
    const auto& pages = drawings[activeDrawing]->pageList;
    for (size_t i = 0; i < pages.size(); ++i)
        if (pages[i].get() == page) return static_cast<int>(i);
    return -1;
}

void ArtCreatorWindow::NoteEdit(ArtDrawingPage* page, bool joined) {
    // On the list of the drawing the page is in, shown or not.
    DrawingTab* owner = nullptr;
    for (const auto& tab : drawings) {
        if (!tab) continue;
        for (const auto& p : tab->pageList)
            if (p.get() == page) { owner = tab.get(); break; }
        if (owner) break;
    }
    if (!owner) return;
    DrawingTab& d = *owner;
    // Something new was done: what was undone is gone (pages an undone
    // New page held with it).
    d.redoSteps.clear();
    if (joined) return;   // the page's history grew its last step, not a new one
    ArtPageStep step;
    step.kind = ArtPageStep::Kind::Edit;
    step.page = page;
    step.id = ++lastStepId;
    d.undoSteps.push_back(std::move(step));
}

ArtPageStep* ArtCreatorWindow::NextUndoStep() {
    if (activeDrawing < 0 || activeDrawing >= static_cast<int>(drawings.size())) return nullptr;
    auto& steps = drawings[activeDrawing]->undoSteps;
    while (!steps.empty()) {
        ArtPageStep& s = steps.back();
        if (s.kind != ArtPageStep::Kind::Edit) return &s;
        if (IndexOfPage(s.page) >= 0 && s.page->history && s.page->history->CanUndo()) return &s;
        if (IndexOfPage(s.page) >= 0 && s.page->history && s.page->history->IsGrouping()) return nullptr;   // not now: a script is at it
        steps.pop_back();   // the page's history let it go
    }
    return nullptr;
}

ArtPageStep* ArtCreatorWindow::NextRedoStep() {
    if (activeDrawing < 0 || activeDrawing >= static_cast<int>(drawings.size())) return nullptr;
    auto& steps = drawings[activeDrawing]->redoSteps;
    while (!steps.empty()) {
        ArtPageStep& s = steps.back();
        if (s.kind != ArtPageStep::Kind::Edit) return &s;
        if (IndexOfPage(s.page) >= 0 && s.page->history && s.page->history->CanRedo()) return &s;
        if (IndexOfPage(s.page) >= 0 && s.page->history && s.page->history->IsGrouping()) return nullptr;
        steps.pop_back();
    }
    return nullptr;
}

std::string ArtCreatorWindow::StepLabel(const ArtPageStep& step, bool undo) const {
    if (step.script != 0) return Tr("Run Script");
    if (step.kind != ArtPageStep::Kind::Edit) return step.label;
    if (!step.page || !step.page->history) return std::string();
    return undo ? step.page->history->UndoLabel() : step.page->history->RedoLabel();
}

void ArtCreatorWindow::UndoStep() {
    if (scriptRunning || (history && history->IsEditing())) return;     // a script's changes are one step once it is done
    ArtPageStep* next = NextUndoStep();
    if (!next) return;
    DrawingTab& d = *drawings[activeDrawing];
    const int script = next->script;
    std::string label = StepLabel(*next, true);
    do {        // all that one script did
        ArtPageStep step = std::move(d.undoSteps.back());
        d.undoSteps.pop_back();
        if (step.kind == ArtPageStep::Kind::Edit) {
            // On the page it was made on, shown first.
            ShowPage(IndexOfPage(step.page));
            step.page->history->Undo();
            d.redoSteps.push_back(std::move(step));
        } else {
            // On the list first: the menus ask for the next step while the
            // pages change, and must find this one before those of its page.
            d.redoSteps.push_back(std::move(step));
            ApplyPageStep(d.redoSteps.back(), false);
        }
        if (auto* r = ActiveRecorder()) r->StepUndone(d.redoSteps.back(), label);
        label.clear();
        next = NextUndoStep();
    } while (script != 0 && next && next->script == script);
    RefreshCommandStates();
}

void ArtCreatorWindow::RedoStep() {
    if (scriptRunning || (history && history->IsEditing())) return;     // a script's changes are one step once it is done
    ArtPageStep* next = NextRedoStep();
    if (!next) return;
    DrawingTab& d = *drawings[activeDrawing];
    const int script = next->script;
    do {
        ArtPageStep step = std::move(d.redoSteps.back());
        d.redoSteps.pop_back();
        if (step.kind == ArtPageStep::Kind::Edit) {
            ShowPage(IndexOfPage(step.page));
            step.page->history->Redo();
            d.undoSteps.push_back(std::move(step));
        } else {
            d.undoSteps.push_back(std::move(step));
            ApplyPageStep(d.undoSteps.back(), true);
        }
        if (auto* r = ActiveRecorder()) r->StepRedone(d.undoSteps.back());
        next = NextRedoStep();
    } while (script != 0 && next && next->script == script);
    RefreshCommandStates();
}

void ArtCreatorWindow::DoPageStep(ArtPageStep step) {
    CommitTextEdit();       // a step of its own, before this one
    if (activeDrawing < 0 || (history && history->IsEditing())) return;
    DrawingTab& d = *drawings[activeDrawing];
    d.redoSteps.clear();
    step.id = ++lastStepId;
    d.undoSteps.push_back(std::move(step));
    ApplyPageStep(d.undoSteps.back(), true);
    if (auto* r = ActiveRecorder()) r->PageStepDone(d.undoSteps.back());
    RefreshCommandStates();
}

void ArtCreatorWindow::MovePage(int from, int to) {
    auto& pages = Pages();
    const int n = static_cast<int>(pages.size());
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) return;
    std::unique_ptr<ArtDrawingPage> page = std::move(pages[from]);
    pages.erase(pages.begin() + from);
    pages.insert(pages.begin() + to, std::move(page));
}

void ArtCreatorWindow::ApplyPageStep(ArtPageStep& step, bool forward) {
    if (activeDrawing < 0) return;
    DrawingTab& d = *drawings[activeDrawing];
    StoreActivePage();
    ArtDrawingPage* shown = d.activePage >= 0 && d.activePage < PageCount() ? d.pageList[d.activePage].get() : nullptr;
    auto& pages = d.pageList;
    // Insert forward and Delete back put the held page in; the others take it out.
    const bool putIn = (step.kind == ArtPageStep::Kind::Insert) == forward;
    switch (step.kind) {
        case ArtPageStep::Kind::Insert:
        case ArtPageStep::Kind::Delete: {
            if (putIn) {
                if (!step.held) return;
                ArtDrawingPage* page = step.held.get();
                const int at = std::clamp(step.index, 0, static_cast<int>(pages.size()));
                pages.insert(pages.begin() + at, std::move(step.held));
                AfterPagesChanged(page);
            } else {
                if (step.index < 0 || step.index >= static_cast<int>(pages.size()) || pages.size() <= 1) return;
                step.held = std::move(pages[step.index]);
                pages.erase(pages.begin() + step.index);
                // The page that took its place shows, if it was the one shown.
                ArtDrawingPage* next = shown == step.held.get()
                    ? pages[std::clamp(step.index, 0, static_cast<int>(pages.size()) - 1)].get() : shown;
                AfterPagesChanged(next);
            }
            break;
        }
        case ArtPageStep::Kind::Move:
            if (forward) MovePage(step.index, step.to);
            else MovePage(step.to, step.index);
            AfterPagesChanged(step.page);
            break;
        case ArtPageStep::Kind::Rename:
            if (step.page && step.page->document)
                SetPageName(*step.page->document, forward ? step.after : step.before);
            AfterPagesChanged(step.page);
            break;
        case ArtPageStep::Kind::Edit:
            break;
    }
}

void ArtCreatorWindow::AfterPagesChanged(ArtDrawingPage* show) {
    DrawingTab& d = *drawings[activeDrawing];
    modified = true;
    int index = IndexOfPage(show);
    if (index < 0) index = std::clamp(d.activePage, 0, PageCount() - 1);
    if (show && show->document == document) {
        // The page edited stays; only its place (or name) changed.
        d.activePage = index;
        RebuildPageManager();
        RefreshCommandStates();
        UpdateTitle();
        UpdateStatus();
        return;
    }
    // Another page is edited: the window lets go of the one it had (which
    // may have left the list) and binds this one.
    d.activePage = -1;
    document.reset();
    RebuildPageManager();
    ShowPage(index);
}

// ----- the page commands -----

void ArtCreatorWindow::CmdPageNew() {
    if (!document) return;
    // As big as the page shown, with one empty layer.
    auto doc = std::make_shared<VectorDocument>();
    doc->Size = document->Size;
    doc->ViewBox = document->ViewBox.width > 0 && document->ViewBox.height > 0
                   ? document->ViewBox : Rect2Dd{0, 0, document->Size.width, document->Size.height};
    doc->AddLayer(Tr("Layer 1"));
    EnsureIds(*doc);
    ArtPageStep step;
    step.kind = ArtPageStep::Kind::Insert;
    step.index = ActivePageIndex() + 1;
    step.held = MakePage(doc);
    step.label = Tr("New Page");
    DoPageStep(std::move(step));
}

void ArtCreatorWindow::CmdPageDuplicate() {
    if (!document) return;
    auto doc = document->Clone();
    if (!doc) return;
    ArtPageStep step;
    step.kind = ArtPageStep::Kind::Insert;
    step.index = ActivePageIndex() + 1;
    step.held = MakePage(doc);
    step.label = Tr("Duplicate Page");
    DoPageStep(std::move(step));
}

void ArtCreatorWindow::CmdPageDelete() {
    // At once: Undo brings the page back, with what was on it and its own
    // undo history.
    if (PageCount() <= 1) {
        if (statusHint) statusHint->SetText(Tr("A drawing keeps at least one page"));
        return;
    }
    ArtPageStep step;
    step.kind = ArtPageStep::Kind::Delete;
    step.index = ActivePageIndex();
    step.label = Tr("Delete Page");
    DoPageStep(std::move(step));
}

void ArtCreatorWindow::CmdPageMove(int direction) {
    const int from = ActivePageIndex();
    const int to = from + direction;
    if (to < 0 || to >= PageCount()) return;
    ArtPageStep step;
    step.kind = ArtPageStep::Kind::Move;
    step.page = Pages()[from].get();
    step.index = from;
    step.to = to;
    step.label = Tr("Move Page");
    DoPageStep(std::move(step));
}

void ArtCreatorWindow::CmdPageStep(int direction) {
    ShowPage(ActivePageIndex() + direction);
}

void ArtCreatorWindow::CmdPageRename(int index) {
    if (index < 0 || index >= PageCount()) return;
    ArtDrawingPage* page = Pages()[index].get();
    std::shared_ptr<VectorDocument> doc = page->document;
    if (!doc) return;
    DrawingTab* tab = drawings[activeDrawing].get();
    UltraCanvasDialogManager::ShowInputDialog(TrF("Name of page {0}:", index + 1), Tr("Rename Page"), PageName(*doc),
                                             InputType::Text, [this, doc, page, tab](DialogResult r, const std::string& name) {
        if (r != DialogResult::OK) return;
        // The drawing and its pages may have changed while the question was open.
        if (activeDrawing < 0 || drawings[activeDrawing].get() != tab || IndexOfPage(page) < 0) return;
        if (name == PageName(*doc)) return;
        ArtPageStep step;
        step.kind = ArtPageStep::Kind::Rename;
        step.page = page;
        step.before = PageName(*doc);
        step.after = name;
        step.label = Tr("Rename Page");
        DoPageStep(std::move(step));
    }, window.get());
}

// ----- dragging a page in the Pages card -----

int ArtCreatorWindow::PageDropSlot(const Point2Di& at) const {
    // The thumbnail nearest the pointer; before it in the left half, after
    // it in the right. A slot is a place between pages: 0 before the first,
    // n after the last.
    int best = -1;
    float bestDistance = 0;
    for (int i = 0; i < static_cast<int>(thumbnails.size()); ++i) {
        if (!thumbnails[i]) continue;
        const Point2Df p = thumbnails[i]->GetPositionInWindow();
        const float w = thumbnails[i]->GetWidth(), h = thumbnails[i]->GetHeight();
        const float dx = std::max({p.x - at.x, 0.0f, at.x - (p.x + w)});
        const float dy = std::max({p.y - at.y, 0.0f, at.y - (p.y + h)});
        // Rows first: a page level with the pointer beats one nearer above.
        const float distance = dy * 4 + dx;
        if (best < 0 || distance < bestDistance) { best = i; bestDistance = distance; }
    }
    if (best < 0) return -1;
    const Point2Df p = thumbnails[best]->GetPositionInWindow();
    return at.x < p.x + thumbnails[best]->GetWidth() / 2 ? best : best + 1;
}

void ArtCreatorWindow::OnPageDrag(int from, const Point2Di& at) {
    const int slot = PageDropSlot(at);
    const int n = static_cast<int>(thumbnails.size());
    // No mark where the page would not move.
    const bool still = slot == from || slot == from + 1;
    for (int i = 0; i < n; ++i) {
        if (!thumbnails[i]) continue;
        ArtPageThumbnail::DropMark mark = ArtPageThumbnail::DropMark::Off;
        if (!still && slot == i) mark = ArtPageThumbnail::DropMark::Before;
        else if (!still && slot == n && i == n - 1) mark = ArtPageThumbnail::DropMark::After;
        thumbnails[i]->SetDropMark(mark);
    }
    // Near the panel's top or bottom edge, the panel scrolls on.
    if (rightPanel) {
        const float top = rightPanel->GetPositionInWindow().y;
        const int view = rightPanel->GetContentArea().height;
        const int scroll = rightPanel->GetVerticalScrollPosition();
        constexpr float edge = 24;
        if (at.y < top + edge) rightPanel->ScrollToVertical(std::max(0, scroll - 12));
        else if (view > 0 && at.y > top + view - edge) rightPanel->ScrollToVertical(scroll + 12);
    }
}

void ArtCreatorWindow::OnPageDrop(int from, const Point2Di& at) {
    for (const auto& thumb : thumbnails) if (thumb) thumb->SetDropMark(ArtPageThumbnail::DropMark::Off);
    const int slot = PageDropSlot(at);
    if (slot < 0 || from < 0 || from >= PageCount()) return;
    const int to = slot > from ? slot - 1 : slot;
    if (to == from) return;
    // After the thumbnail that was let go has finished with the release: the
    // move builds the column again.
    ArtDrawingPage* page = Pages()[from].get();
    DrawingTab* tab = drawings[activeDrawing].get();
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        app->StartTimer(1, false, [this, page, tab, from, to](TimerId) {
            if (activeDrawing < 0 || drawings[activeDrawing].get() != tab || IndexOfPage(page) != from) return;
            ArtPageStep step;
            step.kind = ArtPageStep::Kind::Move;
            step.page = page;
            step.index = from;
            step.to = to;
            step.label = Tr("Move Page");
            DoPageStep(std::move(step));
        });
    }
}

void ArtCreatorWindow::CmdPagesHelp() {
    UltraCanvasDialogManager::ShowInformation(
        Tr("A drawing can have several pages, each with its own size, layers and undo history.\n\n"
           "New page adds an empty page after the one shown, the same size. Duplicate adds a copy of it. "
           "Delete removes it (a drawing keeps at least one page). Click a page to edit it, double-click "
           "it to give it a name, drag it to put it in another place; the Page menu also moves pages up "
           "and down. Undo takes back a page added, deleted, moved or renamed, as it does an edit.\n\n"
           "XAR and PDF keep every page. Opening a multi-page XAR or PDF, or a word-processing document "
           "(DOCX, ODT, DOC), gives a page for each of its pages. Other formats keep one page: saving "
           "to them saves the page shown, as a copy. Export as a picture draws the page shown."),
        Tr("Pages"), nullptr, window.get());
}

void ArtCreatorWindow::CmdTogglePageManager() {
    const bool show = !settings.showPageManager;
    settings.Update([show](ArtCreatorSettings& st) { st.showPageManager = show; });
    if (pageManager) {
        pageManager->SetVisible(show);
        if (rightPanel) rightPanel->InvalidateLayout();
    }
    RefreshCommandStates();
}

} // namespace UltraCanvas

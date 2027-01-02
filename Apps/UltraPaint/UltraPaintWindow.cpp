// Apps/UltraPaint/UltraPaintWindow.cpp
// UltraPaint main window: composition of the framework elements (menu bar,
// toolbars, paint surface, colour picker, option / layer panels, status
// bar) and every command the menus and shortcuts run, plus the open-window
// registry and the import path a dropped or opened file takes.
// Author: UltraCanvas Framework

#include "UltraPaintWindow.h"
#include "UltraPaintExtension.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasClipboard.h"
#ifdef ULTRAPAINT_HAVE_CLIPBOARD_HISTORY
#include "UltraCanvasClipboardHistory.h"
#include "UltraCanvasClipboardHistoryView.h"
#include "UltraCanvasPathUtf8.h"
#endif
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasSeparator.h"
#include "UltraCanvasTabDesign.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasUCDContainer.h"
#include "UltraCrypt/UltraCryptCore.h"   // a drop's password, held zeroed-on-free
#include "UltraCanvasRasterText.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasVectorRaster.h"
#include "UltraCanvasModelRaster.h"
#include "UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "../dialogs/UltraCanvasModelViewDialog.h"
#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#endif

#include <algorithm>
#include <cstring>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <map>
#include <system_error>
#include <thread>

// ULTRAPAINT_VERSION comes from the build alone: CMake reads the first line of
// Docs/UltraPaint/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and passes it as a
// compile definition. No fallback, so a build that lost it fails instead of
// showing a wrong number in the window title.
#ifndef ULTRAPAINT_VERSION
#error "ULTRAPAINT_VERSION is not defined: build through CMake, which reads it from Docs/UltraPaint/CHANGELOG.md"
#endif

namespace fs = std::filesystem;

namespace UltraCanvas {

namespace {
    // A menu entry with an icon beside its check box.
    MenuItemData WithIcon(MenuItemData item, const std::string& iconPath) {
        item.iconPath = iconPath;
        return item;
    }

    constexpr int   kMenuHeight    = 28;
    constexpr int   kToolbarHeight = 38;
    constexpr int   kPaletteWidth  = 48;
    constexpr int   kToolButton    = 36;   // a tool's button, square, 4 px around its 28 px icon
    constexpr int   kToolIcon      = 28;
    constexpr int   kRightWidth    = 300;
    constexpr int   kRightInner    = 268;   // what is visible next to the scrollbar, less its gap
    constexpr int   kStatusHeight  = 28;   // room for the zoom buttons
    constexpr float kZoomLabelWidth = 66.0f;   // "12800 %"
    const Size2Df   kZoomButtonSize(28.0f, 24.0f);
    constexpr float kRowH          = 24.0f;

    // The right panel is the framework's SectionCard look, as UltraMail's
    // panes are: white cards on a light page, each a group box whose caption
    // is a quiet bold grey over a hairline (GroupBoxVisualStyle::SectionCard),
    // with the colour picker in its light style (ColorPickerStyle::Light).
    // The layer list's rows take the framework's list-row colours
    // (Colors::ListRowHover / ListRowSelected), as UltraMail's lists do.
    constexpr float kPanelGap = 8.0f;    // between the cards, and around them

    // The bitmap formats this build reads, as FileLoader's format inventory
    // says (UltraCanvasFileLoader::GetSupportedLoadExtensions) - not a list
    // of the editor's own, so a format a plugin or a libvips build adds is
    // opened too.
    std::vector<std::string> ReadableImageExtensions() {
        return UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::Bitmap);
    }

    std::string FileNameOf(const std::string& path) {
        if (path.empty()) return Tr("Untitled");
        return PathToUtf8(PathFromUtf8(path).filename());
    }

    std::string LowerExtOf(const std::string& path) {
        std::string e = PathToUtf8(PathFromUtf8(path).extension());
        if (!e.empty() && e[0] == '.') e.erase(0, 1);
        std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return std::tolower(c); });
        return e;
    }

    // The name Save as proposes: the image's own, or "untitled.png", in a
    // type this build writes. A name in another type (an imported drawing's
    // .svg) takes PNG's extension instead, or .ucd's - which every build
    // writes - where PNG is not written (a browser page without libvips):
    // the dialog would otherwise add the type's extension to the old one
    // ("untitled.png.ucd").
    std::string SaveAsName(const std::string& path) {
        std::string name = path.empty() ? std::string("untitled.png") : FileNameOf(path);
        if (UltraCanvasFileLoader::CanSaveImage(name)) return name;
        const std::vector<std::string> layered =
            UltraCanvasFileLoader::GetSupportedSaveExtensions(MediaFormatCategory::LayeredImage);
        if (std::find(layered.begin(), layered.end(), LowerExtOf(name)) != layered.end()) return name;
        const char* ext = UltraCanvasFileLoader::CanSaveImage("png") ? ".png" : ".ucd";
        return PathToUtf8(PathFromUtf8(name).replace_extension(ext));
    }

    // The name Export proposes: a bitmap type always, so a layered "work.ucd"
    // is exported as "work.png" (not "work.ucd.png").
    std::string ExportName(const std::string& path) {
        const std::string name = path.empty() ? std::string("untitled.png") : FileNameOf(path);
        if (UltraCanvasFileLoader::CanSaveImage(name)) return name;
        return PathToUtf8(PathFromUtf8(name).replace_extension(".png"));
    }

    // Files the editor will take from a drop: everything the image pipeline
    // decodes, its own projects, any vector artwork this build can rasterize
    // (.svg, .pdf, .dxf, ...) and any 3D model it can read (.stl, .obj,
    // .ply, ... — whatever the Models plugin brought).
    bool IsOpenablePath(const std::string& path) {
        if (UCRasterDocument::IsProjectFile(path)) return true;
        const std::string ext = LowerExtOf(path);
        const std::vector<std::string> images = ReadableImageExtensions();
        if (std::find(images.begin(), images.end(), ext) != images.end()) return true;
        return IsVectorGraphicsPath(path) || IsModelGraphicsPath(path);
    }

    // A 3D model: no pixels, and not even a natural size — somebody has to
    // choose a view as well, which is a different question from a drawing's.
    // A project is never one of these even if a plugin claims its extension.
    bool IsModelPath(const std::string& path) {
        if (UCRasterDocument::IsProjectFile(path)) return false;
        return IsModelGraphicsPath(path);
    }

    // Vector artwork: no pixels of its own, so the editor has to be told a
    // size before it can hold it.
    bool IsVectorPath(const std::string& path) {
        if (UCRasterDocument::IsProjectFile(path)) return false;
        if (IsModelGraphicsPath(path)) return false;   // a model is asked differently
        return IsVectorGraphicsPath(path);
    }

    // True for a file the editor cannot simply decode — it has to ask
    // something first. Both of the above qualify.
    bool NeedsImportDialog(const std::string& path) {
        return IsModelPath(path) || IsVectorPath(path);
    }

    // libvips reports a failure as its whole error buffer, which for a missing
    // file is the same line repeated once per loader it tried. A dialog wants
    // the reason, not the log: keep the first few distinct lines.
    std::string ShortError(const std::string& error) {
        std::vector<std::string> lines;
        std::string line;
        for (char c : error) {
            if (c == '\n') {
                if (!line.empty() && std::find(lines.begin(), lines.end(), line) == lines.end()) lines.push_back(line);
                line.clear();
            } else {
                line += c;
            }
        }
        if (!line.empty() && std::find(lines.begin(), lines.end(), line) == lines.end()) lines.push_back(line);
        std::string out;
        for (size_t i = 0; i < lines.size() && i < 3; ++i) {
            if (!out.empty()) out += "\n";
            out += lines[i].size() > 160 ? lines[i].substr(0, 157) + "..." : lines[i];
        }
        if (lines.size() > 3) out += "\n...";
        return out;
    }

    // Resamples a layer, through PixelFX when it is available so a photo
    // scaled into a small canvas does not alias.
    std::shared_ptr<UCRasterLayer> ScaleLayerTo(const UCRasterLayer& src, int w, int h) {
        if (src.GetWidth() <= 0 || src.GetHeight() <= 0) return src.Clone();
#ifdef HAS_LIBVIPS
        try {
            PixelFX::PFXImage img = src.ToPixelFX();
            img = PixelFX::Resample::Resize(img,
                                            static_cast<double>(w) / src.GetWidth(),
                                            static_cast<double>(h) / src.GetHeight(),
                                            PixelFX::Kernel::Lanczos3);
            auto scaled = std::make_shared<UCRasterLayer>();
            if (scaled->FromPixelFX(img) && scaled->GetWidth() == w && scaled->GetHeight() == h) {
                scaled->name = src.name;
                return scaled;
            }
        } catch (...) {
            // fall through to the bilinear path
        }
#endif
        auto copy = src.Clone();
        copy->ResampleBilinear(w, h);
        return copy;
    }

    bool FocusIsTextEntry(UltraCanvasWindowBase* win) {
        if (!win) return false;
        UltraCanvasUIElement* f = win->GetFocusedElement();
        return f && (dynamic_cast<UltraCanvasTextInput*>(f) != nullptr ||
                     dynamic_cast<UltraCanvasRichTextEdit*>(f) != nullptr);
    }

    // The frame of the Text tool's editor: as big as the canvas and over it,
    // so the editor is cut off where the text's box runs past what the canvas
    // shows instead of drawing over the panels beside it. A press on it -
    // outside the editor - finishes the text; the pointer's moves and the
    // wheel go on to the canvas below (same bounds, so the same coordinates).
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

    // ui-reuse-exempt: helper that only sizes framework elements; nothing is painted here.
    // One section of the right panel: a SectionCard captioned `title`, its
    // content a column. As wide as what is visible beside the scrollbar, as
    // tall as its content.
    std::shared_ptr<UltraCanvasGroupBox> PanelCard(const std::string& id, const std::string& title) {
        auto card = CreateGroupBox(id, 0, 0, kRightInner, 0, title);
        card->SetFrameStyle(GroupBoxFrameStyle::Header);
        card->SetVisualStyle(GroupBoxVisualStyle::SectionCard());
        card->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        card->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Start);
        return card;
    }

    using UltraPaintDialogParts::LookColor;   // the light design's colour, or the theme's role under a dark look

    // The colour picker's look: its light style, the theme's under a dark look.
    ColorPickerStyle PickerLook() {
        const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
        return theme.dark ? ColorPickerStyle::FromTheme(theme) : ColorPickerStyle::Light();
    }

    // A flat bar's buttons: rounded, with `pressed` under a press.
    void RoundBarButtons(UltraCanvasToolbar& bar, const Color& pressed) {
        for (auto& c : bar.Children()) {
            if (auto b = std::dynamic_pointer_cast<UltraCanvasButton>(c)) {
                ButtonStyle flat = b->GetStyle();
                flat.cornerRadius = ThemeRadius::Control;
                flat.pressedColor = pressed;
                b->SetStyle(flat);
            }
        }
    }

    // A tool's slot in the palette. Flat: no box around a tool; a soft grey
    // under the pointer and the active tool on the accent as a wash, both
    // rounded.
    void StyleToolSlot(UltraCanvasButton& b) {
        ButtonStyle flat = b.GetStyle();
        flat.normalColor = Colors::Transparent;
        flat.borderWidth = 0;
        flat.cornerRadius = ThemeRadius::Control;
        flat.hoverColor = LookColor(Color(0, 0, 0, 18), &ThemeRoles::hover);
        flat.pressedColor = UltraCanvasTheme::Current().roles.accent.WithAlpha(46);
        b.SetStyle(flat);
    }

    // A start page button: a pastel of its own with dark ink under a light
    // look, the same hue as a dark tile with light ink under a dark one.
    void StyleStartButton(UltraCanvasButton& b, const Color& face, const Color& hover) {
        const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
        b.SetColors(theme.ForThisLook(face), theme.ForThisLook(hover));
        b.SetTextColors(theme.dark ? theme.roles.ink : Color(40, 44, 52, 255));
        b.SetBorder(1.0f, theme.dark ? theme.roles.line : Color(0, 0, 0, 30));
        // its icon is dark line art: under a dark look it is drawn in the
        // button's ink instead
        b.SetUseIconAsMask(theme.dark);
    }

    // The tool palette's outline: the toolbar's own grey, the theme's line
    // under a dark look (a light grey frame around a dark column otherwise).
    void StylePaletteFrame(UltraCanvasToolbar& bar) {
        bar.SetBorders(1, LookColor(Color(180, 180, 180, 255), &ThemeRoles::line));
    }

    // What a card leaves its content: its width, less its border and its
    // padding on each side.
    float CardInnerWidth(const UltraCanvasGroupBox& card) {
        const GroupBoxVisualStyle& s = card.GetVisualStyle();
        return kRightInner - 2.0f * (s.borderWidth + s.contentPadding);
    }
}

// ===========================================================================
// LIFECYCLE
// ===========================================================================

UltraPaintWindow::UltraPaintWindow() = default;
UltraPaintWindow::~UltraPaintWindow() {
    if (themeHandler) UltraCanvasTheme::RemoveChangeHandler(themeHandler);
}

std::string UltraPaintWindow::IconPath(const std::string& file) const {
    return NormalizePath(GetResourcesDir() + "media/icons/ultrapaint/" + file);
}

std::string UltraPaintWindow::MenuIconPath(const std::string& file) const {
    return NormalizePath(GetResourcesDir() + "media/icons/ultrapaint/16/" + file);
}

std::string UltraPaintWindow::ToolIconPath(const std::string& file) const {
    return NormalizePath(GetResourcesDir() + "media/icons/ultrapaint/28/" + file);
}

std::string UltraPaintWindow::TexterIconPath(const std::string& file) const {
    return NormalizePath(GetResourcesDir() + "media/icons/texter/" + file);
}

bool UltraPaintWindow::Initialize(const std::vector<std::string>& paths) {
    WindowConfig config;
    config.title = "UltraPaint " ULTRAPAINT_VERSION;
    config.width = 1280;
    config.height = 840;
    config.minWidth = 900;
    config.minHeight = 600;
    config.resizable = true;
    config.type = WindowType::Standard;

    window = CreateWindow(config);
    if (!window || !window->IsCreated()) return false;
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetBackgroundColor(LookColor(Color(236, 236, 238, 255), &ThemeRoles::ground));
    // The window's own colours again when the look changes (the desktop's,
    // or Settings > Display > Theme). Added after the application's own
    // handler, so it runs once the elements that follow the theme have.
    themeHandler = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });

    settings.Load();   // no file yet: the defaults stand
    tools = CreatePaintTools();

    BuildMenuBar();
    BuildToolbar();
    BuildTextBar();

    body = std::make_shared<UltraCanvasContainer>("up-body", 0, 0, 0, 0);
    body->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    window->AddChild(body);

    BuildToolPalette();
    BuildDocumentTabs();
    BuildRightPanel();
    BuildMagnifier();
    BuildStatusBar();

    // ----- tool context -----
    // The surface is the active tab's: SwitchToTab points it at another.
    toolContext.getDocument = [this]() { return document; };
    toolContext.options = &toolOptions;
    toolContext.foreground = [this]() { return foreground; };
    toolContext.background = [this]() { return background; };
    toolContext.setForeground = [this](const RasterPixel& p) {
        foreground = p;
        if (colorPicker) colorPicker->SetForegroundColor(p.ToColor(), false);
    };
    toolContext.setBackground = [this](const RasterPixel& p) {
        background = p;
        if (colorPicker) colorPicker->SetBackgroundColor(p.ToColor());
    };
    toolContext.setStatus = [this](const std::string& s) { if (statusHint) statusHint->SetText(s); };
    toolContext.requestText = [this](double x, double y, double boxWidth) { BeginTextEdit(x, y, boxWidth); };
    toolContext.askRasterize = [this](const std::string& action) { AskRasterize(action); };
    toolContext.refreshOptions = [this]() { RebuildToolOptions(); };

    InstallShortcuts();

    window->onWindowClosing = [this]() -> bool {
        CommitTextEdit();
        const int unsaved = UnsavedTabCount();
        if (unsaved == 0) {
            if (auto dlg = settingsDialog.lock()) dlg->Close();
            return true;
        }
        // Each unsaved image asks in turn: Save, Don't save or Cancel.
        std::weak_ptr<bool> alive = lifeToken;
        ReviewUnsavedTabs([this, alive]() {
            if (alive.expired()) return;
            window->Close();   // comes back through here, and closes the settings window
        });
        return false;
    };
    // The window used last is the one a second start's files open in.
    UltraPaintWindow* self = this;
    window->onWindowFocus = [self]() {
        auto& windows = OpenWindows();
        auto it = std::find_if(windows.begin(), windows.end(),
                               [self](const std::shared_ptr<UltraPaintWindow>& w) { return w.get() == self; });
        if (it != windows.end() && it + 1 != windows.end()) std::rotate(it, it + 1, windows.end());
    };

    // ----- the first documents -----
    // No blank canvas: the start page offers what to begin with, until a
    // file given on the command line takes its place.
    SelectTool(PaintToolId::Brush);
    ShowStartPage(true);
    for (const auto& extension : UltraCanvasAppExtensions<UltraPaintExtension>::All()) extension->OnWindowBuilt(*this);
    OpenPaths(paths);
    return true;
}

std::shared_ptr<UCRasterDocument> UltraPaintWindow::GetActiveDocument() {
    CommitTextEdit();
    return document;
}

bool UltraPaintWindow::ImageSizeOf(const std::string& path, int& width, int& height) const {
    if (path.empty()) return false;
    const std::string wanted = NormalizePath(path);
    for (const auto& tab : documentTabs) {
        if (!tab || !tab->document) continue;
        const std::string& file = tab->document->GetFilePath();
        if (file.empty() || NormalizePath(file) != wanted) continue;
        width = tab->document->GetWidth();
        height = tab->document->GetHeight();
        return true;
    }
    return false;
}

void UltraPaintWindow::OpenPaths(const std::vector<std::string>& paths) {
    for (const auto& path : paths) {
        if (NeedsImportDialog(path) || UCRasterDocument::IsPasswordProtected(path)) {
            // Vector artwork needs a raster size, and a 3D model a view as
            // well, before either becomes an image; the dialog that asks waits
            // until the window is on screen - this is also the path a file
            // dropped on the application's icon takes, since the shell starts
            // us with it on the command line. So does a password-protected
            // document's question for its password.
            pendingImports.push_back(path);
            continue;
        }
        OpenFile(path);
    }
    if (shown) RunPendingImports();
}

void UltraPaintWindow::RunPendingImports() {
    if (pendingImports.empty()) return;
    std::vector<std::string> paths;
    paths.swap(pendingImports);
    // Whatever each asks - the import dialog, a protected file's password -
    // is asked once the editor has drawn, not over a window with nothing in
    // it. Each opens in a tab of its own.
    for (const auto& path : paths) AfterNextDraw([this, path]() { ImportFile(path, false); });
}

void UltraPaintWindow::Show() {
    if (window) window->Show();
    shown = true;
    RunPendingImports();
}

// ===========================================================================
// WINDOW REGISTRY
// ===========================================================================

std::vector<std::shared_ptr<UltraPaintWindow>>& UltraPaintWindow::OpenWindows() {
    static std::vector<std::shared_ptr<UltraPaintWindow>> windows;
    return windows;
}

int UltraPaintWindow::WindowCount() {
    return static_cast<int>(OpenWindows().size());
}

void UltraPaintWindow::BringForward() {
    if (!window) return;
    if (window->IsMinimized()) window->Restore();
    window->RaiseAndFocus();
}

std::shared_ptr<UltraPaintWindow> UltraPaintWindow::OpenWindow(const std::vector<std::string>& paths) {
    // Every path gets a tab of this one window. This is what a selection
    // dropped on the application's icon in a dock or taskbar looks like: the
    // desktop expands the launcher's "Exec=UltraPaint %F" with every dropped
    // path at once.
    auto editor = std::make_shared<UltraPaintWindow>();
    if (!editor->Initialize(paths)) return nullptr;
    OpenWindows().push_back(editor);
    UltraPaintWindow* raw = editor.get();
    editor->window->onWindowClosed = [raw]() { RetireWindow(raw); };
    editor->Show();
    return editor;
}

std::shared_ptr<UltraPaintWindow> UltraPaintWindow::OpenInRunningWindow(const std::vector<std::string>& paths) {
    auto& windows = OpenWindows();
    if (windows.empty()) return OpenWindow(paths);
    // The registry keeps the window focused last at its end.
    std::shared_ptr<UltraPaintWindow> editor = windows.back();
    editor->OpenPaths(paths);
    return editor;
}

void UltraPaintWindow::RetireWindow(UltraPaintWindow* closed) {
    // The call comes from inside the window's own PerformClose, and this
    // object owns that window: dropping the last reference here would destroy
    // the window mid-close. Let the event loop come back to it.
    auto drop = [closed]() {
        auto& windows = OpenWindows();
        windows.erase(std::remove_if(windows.begin(), windows.end(),
                                     [closed](const std::shared_ptr<UltraPaintWindow>& w) {
                                         return w.get() == closed;
                                     }),
                      windows.end());
    };
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(drop);
    else drop();
}

// ===========================================================================
// CONSTRUCTION
// ===========================================================================

void UltraPaintWindow::BuildMenuBar() {
    using M = MenuItemData;
    // The Filter menu from the catalogue, a header per category. The
    // catalogue's adjustments are not in a menu: the Adjust entry shows them
    // all in a panel beside the picture (UltraPaintAdjustPanel).
    std::vector<MenuItemData> filterItems;
    std::string lastCategory;
    for (const auto& f : PaintFilterCatalogue()) {
        if (f.category == "Adjust") continue;
        const PaintFilter* fp = &f;
        if (f.category != lastCategory) {
            lastCategory = f.category;
            if (!filterItems.empty()) filterItems.push_back(M::Separator());
            filterItems.push_back(M::Header(f.DisplayCategory()));
        }
        filterItems.push_back(M::Action(f.DisplayName(), MenuIconPath(f.id + ".svg"), [this, fp]() { CmdFilter(*fp); }));
    }

    menuBar = MenuBuilder("up-menubar", 0, 0, 0, kMenuHeight)
        .SetType(MenuType::Menubar)
        .AddSubmenu(Tr("File"), {
            M::ActionWithShortcut(Tr("New..."), "Ctrl+N", MenuIconPath("new.svg"), [this]() { CmdNew(); }),
            M::ActionWithShortcut(Tr("New Window"), "Ctrl+Alt+N", MenuIconPath("new-window.svg"), [this]() { CmdNewWindow(); }),
            M::ActionWithShortcut(Tr("Open..."), "Ctrl+O", MenuIconPath("open.svg"), [this]() { CmdOpen(); }),
            M::Action(Tr("Import Image..."), MenuIconPath("import.svg"), [this]() { CmdImport(); }),
            M::Separator(),
            M::ActionWithShortcut(Tr("Save"), "Ctrl+S", MenuIconPath("save.svg"), [this]() { CmdSave(); }),
            M::ActionWithShortcut(Tr("Save As..."), "Ctrl+Shift+S", MenuIconPath("save-as.svg"), [this]() { CmdSaveAs(); }),
            M::ActionWithShortcut(Tr("Export with Options..."), "Ctrl+E", MenuIconPath("export.svg"), [this]() { CmdExport(); }),
            M::Action(Tr("Password Protection..."), MenuIconPath("password.svg"), [this]() { CmdPassword(); }),
            M::Separator(),
            M::ActionWithShortcut(Tr("Close Tab"), "Ctrl+W", MenuIconPath("close-tab.svg"), [this]() { CmdCloseTab(); }),
            M::ActionWithShortcut(Tr("Next Tab"), "Ctrl+Tab", [this]() { CmdNextTab(1); }),
            M::ActionWithShortcut(Tr("Previous Tab"), "Ctrl+Shift+Tab", [this]() { CmdNextTab(-1); }),
            M::Separator(),
            M::ActionWithShortcut(Tr("Quit"), "Ctrl+Q", MenuIconPath("quit.svg"), [this]() { CmdQuit(); }),
        })
        .AddSubmenu(Tr("Edit"), {
            M::ActionWithShortcut(Tr("Undo"), "Ctrl+Z", MenuIconPath("undo.svg"), [this]() { CmdUndo(); }),
            M::ActionWithShortcut(Tr("Redo"), "Ctrl+Y", MenuIconPath("redo.svg"), [this]() { CmdRedo(); }),
            M::Separator(),
            M::ActionWithShortcut(Tr("Cut"), "Ctrl+X", MenuIconPath("cut.svg"), [this]() { CmdCut(); }),
            M::ActionWithShortcut(Tr("Copy"), "Ctrl+C", MenuIconPath("copy.svg"), [this]() { CmdCopy(false); }),
            M::ActionWithShortcut(Tr("Copy Merged"), "Ctrl+Shift+C", MenuIconPath("copy-merged.svg"), [this]() { CmdCopy(true); }),
            M::ActionWithShortcut(Tr("Paste as New Layer"), "Ctrl+V", MenuIconPath("paste-layer.svg"), [this]() { CmdPaste(); }),
            M::ActionWithShortcut(Tr("Paste as New Image"), "Ctrl+Shift+V", MenuIconPath("paste-image.svg"), [this]() { CmdPasteAsNew(); }),
            M::ActionWithShortcut(Tr("Paste Last Copied Image"), "Ctrl+Alt+V", MenuIconPath("paste-last.svg"), [this]() { CmdPasteLastImage(); }),
            M::Separator(),
            M::ActionWithShortcut(Tr("Delete"), "Del", MenuIconPath("delete.svg"), [this]() { CmdDelete(); }),
            M::ActionWithShortcut(Tr("Fill with Foreground"), "Alt+Backspace", MenuIconPath("fill-fg.svg"), [this]() { CmdFill(true); }),
            M::ActionWithShortcut(Tr("Fill with Background"), "Ctrl+Backspace", MenuIconPath("fill-bg.svg"), [this]() { CmdFill(false); }),
            M::Separator(),
            M::Action(Tr("Settings..."), MenuIconPath("settings.svg"), [this]() { CmdSettings(); }),
        })
        .AddSubmenu(Tr("Image"), {
            M::Action(Tr("Scale Image..."), MenuIconPath("scale.svg"), [this]() { CmdScaleImage(); }),
            M::Action(Tr("Canvas Size..."), MenuIconPath("canvas-size.svg"), [this]() { CmdCanvasSize(); }),
            M::ActionWithShortcut(Tr("Crop to Selection"), "Ctrl+Shift+X", MenuIconPath("crop-selection.svg"), [this]() { CmdCropToSelection(); }),
            M::Separator(),
            M::Action(Tr("Flip Horizontal"), MenuIconPath("flip-h.svg"), [this]() { CommitTextEdit(); if (document) document->FlipHorizontal(); }),
            M::Action(Tr("Flip Vertical"), MenuIconPath("flip-v.svg"), [this]() { CommitTextEdit(); if (document) document->FlipVertical(); }),
            M::Action(Tr("Rotate 90° Clockwise"), MenuIconPath("rotate-cw.svg"), [this]() { CmdRotate90(true); }),
            M::Action(Tr("Rotate 90° Counter-clockwise"), MenuIconPath("rotate-ccw.svg"), [this]() { CmdRotate90(false); }),
            M::Action(Tr("Rotate 180°"), MenuIconPath("rotate-180.svg"), [this]() { CommitTextEdit(); if (document) document->Rotate180(); }),
            M::Action(Tr("Straighten"), MenuIconPath("straighten.svg"), [this]() { CmdStraighten(); }),
            M::Separator(),
            M::Action(Tr("Flatten Image"), MenuIconPath("flatten.svg"), [this]() { CmdFlatten(); }),
        })
        .AddSubmenu(Tr("Layer"), {
            M::ActionWithShortcut(Tr("New Layer"), "Ctrl+Shift+N", MenuIconPath("layer-add.svg"), [this]() { CmdLayerAdd(); }),
            M::ActionWithShortcut(Tr("Duplicate Layer"), "Ctrl+J", MenuIconPath("layer-duplicate.svg"), [this]() { CmdLayerDuplicate(); }),
            M::Action(Tr("Delete Layer"), MenuIconPath("layer-delete.svg"), [this]() { CmdLayerDelete(); }),
            M::Separator(),
            M::ActionWithShortcut(Tr("Merge Down"), "Ctrl+Shift+M", MenuIconPath("layer-merge.svg"), [this]() { CmdLayerMergeDown(); }),
            M::Action(Tr("Move Layer Up"), MenuIconPath("layer-up.svg"), [this]() { CmdLayerMove(1); }),
            M::Action(Tr("Move Layer Down"), MenuIconPath("layer-down.svg"), [this]() { CmdLayerMove(-1); }),
            M::Separator(),
            M::Action(Tr("Edit Text"), MenuIconPath("text.svg"), [this]() { CmdEditText(); }),
            M::Action(Tr("Rasterize Layer"), MenuIconPath("rasterize.svg"), [this]() { CmdRasterizeLayer(); }),
            M::Separator(),
            M::Action(Tr("Layer Properties..."), MenuIconPath("layer-props.svg"), [this]() { CmdLayerProperties(); }),
        })
        .AddSubmenu(Tr("Select"), {
            M::ActionWithShortcut(Tr("All"), "Ctrl+A", MenuIconPath("select-all.svg"), [this]() { CmdSelectAll(); }),
            M::ActionWithShortcut(Tr("None"), "Ctrl+Shift+A", MenuIconPath("select-none.svg"), [this]() { CmdSelectNone(); }),
            M::ActionWithShortcut(Tr("Invert"), "Ctrl+I", MenuIconPath("select-invert.svg"), [this]() { CmdSelectInvert(); }),
            M::Action(Tr("From Layer Alpha"), MenuIconPath("select-alpha.svg"), [this]() { CmdSelectFromAlpha(); }),
            M::Separator(),
            M::Action(Tr("Feather..."), MenuIconPath("select-feather.svg"), [this]() { CmdSelectModify(0); }),
            M::Action(Tr("Grow..."), MenuIconPath("select-grow.svg"), [this]() { CmdSelectModify(1); }),
            M::Action(Tr("Shrink..."), MenuIconPath("select-shrink.svg"), [this]() { CmdSelectModify(2); }),
        })
        // No list under it: choosing it swaps the right panel for the
        // adjustments (and back).
        .AddItem(M::Action(Tr("Adjust"), [this]() { CmdAdjust(); }))
        .AddSubmenu(Tr("Filter"), filterItems)
        .AddSubmenu(Tr("View"), {
            M::ActionWithShortcut(Tr("Zoom In"), "+", MenuIconPath("zoom-in.svg"), [this]() { if (surface) surface->ZoomIn(); }),
            M::ActionWithShortcut(Tr("Zoom Out"), "-", MenuIconPath("zoom-out.svg"), [this]() { if (surface) surface->ZoomOut(); }),
            M::ActionWithShortcut(Tr("Fit to Window"), "Ctrl+0", MenuIconPath("zoom-fit.svg"), [this]() { if (surface) surface->ZoomToFit(); }),
            M::ActionWithShortcut(Tr("Actual Pixels"), "Ctrl+1", MenuIconPath("zoom-100.svg"), [this]() { if (surface) surface->ZoomToActual(); }),
            M::Separator(),
            WithIcon(M::Checkbox(Tr("Pixel Grid (at 8x and above)"), true, [this](bool on) { if (surface) surface->SetShowPixelGrid(on); }),
                     MenuIconPath("pixel-grid.svg")),
            WithIcon(M::Checkbox(Tr("Show Selection Outline"), true, [this](bool on) { if (surface) surface->SetShowSelection(on); }),
                     MenuIconPath("selection-outline.svg")),
        })
        .AddSubmenu(Tr("Help"), {
            // UltraFeedback's form, with this application and its version filled in.
            M::Action(Tr("Report a problem"), [this]() {
                if (!UltraCanvasDesktopShell::LaunchProgram("UltraFeedback", {"--kind", "error", "--product", "app.ultrapaint", "--app-version", ULTRAPAINT_VERSION}))
                    UltraCanvasDialogManager::ShowError(Tr("UltraFeedback could not be started."), Tr("Report a problem"), nullptr,
                                                        window.get());
            }),
            M::Separator(),
            M::Action(Tr("About UltraPaint"), MenuIconPath("about.svg"), [this]() { CmdAbout(); }),
        })
        .Build();
    menuBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    window->AddChild(menuBar);
}

void UltraPaintWindow::BuildToolbar() {
    toolbar = std::make_shared<UltraCanvasToolbar>("up-toolbar", 0, 0, 0, kToolbarHeight);
    toolbar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ToolbarAppearance app = toolbar->GetAppearance();
    app.showIconLabels = false;
    app.style = ToolbarStyle::Flat;
    app.hoverBackgroundColor = LookColor(Color(0, 0, 0, 18), &ThemeRoles::hover);
    toolbar->SetAppearance(app);
    toolbar->AddButton("up-tb-new", "", TexterIconPath("add-document.svg"), [this]() { CmdNew(); })->SetTooltip(Tr("New image (Ctrl+N)"));
    toolbar->AddButton("up-tb-open", "", TexterIconPath("folder-open.svg"), [this]() { CmdOpen(); })->SetTooltip(Tr("Open (Ctrl+O)"));
    toolbar->AddButton("up-tb-save", "", TexterIconPath("save.svg"), [this]() { CmdSave(); })->SetTooltip(Tr("Save (Ctrl+S)"));
    toolbar->AddSeparator("up-tb-s1");
    undoButton = toolbar->AddButton("up-tb-undo", "", TexterIconPath("undo.svg"), [this]() { CmdUndo(); });
    undoButton->SetTooltip(Tr("Undo (Ctrl+Z)"));
    redoButton = toolbar->AddButton("up-tb-redo", "", TexterIconPath("redo.svg"), [this]() { CmdRedo(); });
    redoButton->SetTooltip(Tr("Redo (Ctrl+Y)"));
    toolbar->AddSeparator("up-tb-s2");
    toolbar->AddButton("up-tb-layer", "", IconPath("layer-add.svg"), [this]() { CmdLayerAdd(); })->SetTooltip(Tr("New layer (Ctrl+Shift+N)"));
    toolbar->AddButton("up-tb-export", "", IconPath("export.svg"), [this]() { CmdExport(); })->SetTooltip(Tr("Export with options (Ctrl+E)"));
    // After these come the active tool's commands (RebuildToolActions). A
    // window too narrow for all of them lists the rest behind a chevron.
    toolbar->SetOverflowMode(ToolbarOverflowMode::Menu);
    if (auto more = toolbar->GetOverflowButton()) more->SetTooltip(Tr("More"));
    RoundBarButtons(*toolbar, LookColor(Color(0, 0, 0, 30), &ThemeRoles::pressed));
    window->AddChild(toolbar);
    BuildToolActions();
}

namespace {
    // The commands that go with a tool, in the order the main toolbar shows
    // them; "|" is a separator. Zoom and Pan have none of their own: the
    // zoom buttons are always in the status bar.
    std::vector<std::string> ToolActionIds(PaintToolId tool) {
        using T = PaintToolId;
        switch (tool) {
            case T::RectSelect: case T::EllipseSelect: case T::Lasso: case T::MagicWand:
                return { "crop-selection", "flip-h", "flip-v", "|",
                         "cut", "copy", "delete", "fill-fg", "|",
                         "select-all", "select-none", "select-invert", "|",
                         "select-feather", "select-grow", "select-shrink" };
            case T::Move:
                return { "flip-h", "flip-v", "|",
                         "layer-duplicate", "layer-up", "layer-down", "layer-merge" };
            case T::Crop:
                return { "crop-selection", "|", "flip-h", "flip-v", "rotate-ccw", "rotate-cw", "rotate-180", "straighten", "|",
                         "scale", "canvas-size" };
            case T::Pencil: case T::Brush: case T::Airbrush: case T::Eyedropper:
            case T::Line: case T::Polyline: case T::Arrow: case T::Curve: case T::Rectangle: case T::Ellipse:
                return { "swap-colours", "default-colours" };
            case T::Fill: case T::Gradient:
                return { "fill-fg", "fill-bg", "|", "swap-colours", "default-colours" };
            case T::Eraser:
                return { "delete", "colour-to-alpha" };
            case T::Clone: case T::Smudge:
                return { "gaussian-blur", "sharpen", "despeckle" };
            case T::Dodge: case T::Burn:
                return { "brightness-contrast", "levels", "curves" };
            case T::Text:
                return { "text", "rasterize" };
            default:
                return {};
        }
    }

    // A command's toolbar id.
    std::string ToolActionItemId(const std::string& action) { return "up-ta-" + action; }

    // A tooltip with the key that does the same: "Cut (Ctrl+X)".
    std::string WithKey(const std::string& text, const char* key) { return text + " (" + key + ")"; }
}

void UltraPaintWindow::BuildToolActions() {
    using Needs = ToolAction::Needs;
    toolActions.clear();
    auto add = [this](const char* id, const std::string& tooltip, Needs needs, std::function<void()> run,
                      const std::string& icon = std::string()) {
        toolActions.push_back({ id, icon.empty() ? IconPath(std::string(id) + ".svg") : icon, tooltip, needs, std::move(run) });
    };
    add("crop-selection", WithKey(Tr("Crop to Selection"), "Ctrl+Shift+X"), Needs::Selection, [this]() { CmdCropToSelection(); });
    add("flip-h", Tr("Flip Horizontal"), Needs::Image, [this]() { CmdFlip(true); });
    add("flip-v", Tr("Flip Vertical"), Needs::Image, [this]() { CmdFlip(false); });
    add("rotate-cw", Tr("Rotate 90° Clockwise"), Needs::Image, [this]() { CmdRotate90(true); });
    add("rotate-ccw", Tr("Rotate 90° Counter-clockwise"), Needs::Image, [this]() { CmdRotate90(false); });
    add("rotate-180", Tr("Rotate 180°"), Needs::Image, [this]() { CommitTextEdit(); if (document) document->Rotate180(); });
    add("straighten", Tr("Straighten"), Needs::Image, [this]() { CmdStraighten(); });
    add("scale", Tr("Scale Image"), Needs::Image, [this]() { CmdScaleImage(); });
    add("canvas-size", Tr("Canvas Size"), Needs::Image, [this]() { CmdCanvasSize(); });

    add("cut", WithKey(Tr("Cut"), "Ctrl+X"), Needs::Image, [this]() { CmdCut(); }, TexterIconPath("scissors.svg"));
    add("copy", WithKey(Tr("Copy"), "Ctrl+C"), Needs::Image, [this]() { CmdCopy(false); }, TexterIconPath("copy.svg"));
    add("delete", WithKey(Tr("Delete"), "Del"), Needs::Image, [this]() { CmdDelete(); });
    add("fill-fg", WithKey(Tr("Fill with Foreground"), "Alt+Backspace"), Needs::Image, [this]() { CmdFill(true); });
    add("fill-bg", WithKey(Tr("Fill with Background"), "Ctrl+Backspace"), Needs::Image, [this]() { CmdFill(false); });

    add("select-all", WithKey(Tr("Select All"), "Ctrl+A"), Needs::Image, [this]() { CmdSelectAll(); });
    add("select-none", WithKey(Tr("Deselect"), "Ctrl+Shift+A"), Needs::Selection, [this]() { CmdSelectNone(); });
    add("select-invert", WithKey(Tr("Invert Selection"), "Ctrl+I"), Needs::Image, [this]() { CmdSelectInvert(); });
    add("select-feather", Tr("Feather Selection"), Needs::Selection, [this]() { CmdSelectModify(0); });
    add("select-grow", Tr("Grow Selection"), Needs::Selection, [this]() { CmdSelectModify(1); });
    add("select-shrink", Tr("Shrink Selection"), Needs::Selection, [this]() { CmdSelectModify(2); });

    add("layer-duplicate", WithKey(Tr("Duplicate Layer"), "Ctrl+J"), Needs::Image, [this]() { CmdLayerDuplicate(); });
    add("layer-up", Tr("Move Layer Up"), Needs::Image, [this]() { CmdLayerMove(1); });
    add("layer-down", Tr("Move Layer Down"), Needs::Image, [this]() { CmdLayerMove(-1); });
    add("layer-merge", WithKey(Tr("Merge Down"), "Ctrl+Shift+M"), Needs::Image, [this]() { CmdLayerMergeDown(); });
    add("text", Tr("Edit Text"), Needs::TextLayer, [this]() { CmdEditText(); });
    add("rasterize", Tr("Rasterize Layer"), Needs::TextLayer, [this]() { CmdRasterizeLayer(); });

    add("swap-colours", WithKey(Tr("Swap colours"), "X"), Needs::Nothing, [this]() { CmdSwapColours(); });
    add("default-colours", WithKey(Tr("Default colours"), "Shift+D"), Needs::Nothing, [this]() { CmdDefaultColours(); });

    // The catalogue's, named as its menu and panel name them: a filter opens
    // its window, an adjustment its section of the Adjust panel.
    for (const char* id : { "gaussian-blur", "sharpen", "despeckle" }) {
        if (const PaintFilter* f = FindPaintFilter(id)) add(id, f->DisplayTitle(), Needs::Image, [this, f]() { CmdFilter(*f); });
    }
    if (const PaintFilter* f = FindPaintFilter("brightness-contrast"))
        add("brightness-contrast", f->DisplayTitle(), Needs::Image, [this]() { CmdAdjust("light"); });
    if (const PaintFilter* f = FindPaintFilter("levels"))
        add("levels", f->DisplayTitle(), Needs::Image, [this]() { CmdAdjust("levels"); });
    add("curves", WithKey(Tr("Curves"), "Ctrl+M"), Needs::Image, [this]() { CmdAdjust("curves"); });
    add("colour-to-alpha", Tr("Colour to Alpha"), Needs::Image, [this]() { CmdAdjust("alpha"); });
}

void UltraPaintWindow::RebuildToolActions() {
    if (!toolbar) return;
    const std::vector<std::string> wanted = ToolActionIds(activeTool);
    if (wanted == shownToolActions) return;   // another tool of the same kind
    // None of these commands picks a tool with other commands, so no button
    // is taken off the bar by its own click.
    toolbar->RemoveItem("up-ta-start");
    for (size_t i = 0; i < shownToolActions.size(); ++i) {
        toolbar->RemoveItem(ToolActionItemId(shownToolActions[i] == "|" ? "sep" + std::to_string(i) : shownToolActions[i]));
    }
    shownToolActions = wanted;
    if (!wanted.empty()) toolbar->AddSeparator("up-ta-start");
    for (size_t i = 0; i < wanted.size(); ++i) {
        if (wanted[i] == "|") { toolbar->AddSeparator(ToolActionItemId("sep" + std::to_string(i))); continue; }
        auto it = std::find_if(toolActions.begin(), toolActions.end(),
                               [&](const ToolAction& a) { return a.id == wanted[i]; });
        if (it == toolActions.end()) continue;
        toolbar->AddButton(ToolActionItemId(it->id), "", it->iconPath, it->run)->SetTooltip(it->tooltip);
    }
    RoundBarButtons(*toolbar, LookColor(Color(0, 0, 0, 30), &ThemeRoles::pressed));
    UpdateToolActions();
}

void UltraPaintWindow::UpdateToolActions() {
    if (!toolbar) return;
    const bool image = document && surface;
    const bool selected = image && document->GetSelection().IsActive();
    const auto layer = image ? document->GetActiveLayer() : nullptr;
    for (const auto& action : toolActions) {
        auto button = toolbar->GetWidget(ToolActionItemId(action.id));
        if (!button) continue;
        bool on = true;
        switch (action.needs) {
            case ToolAction::Needs::Nothing:   break;
            case ToolAction::Needs::Image:     on = image; break;
            // Crop to Selection takes the Crop tool's own rectangle as well.
            case ToolAction::Needs::Selection:
                on = selected || (image && activeTool == PaintToolId::Crop && action.id == "crop-selection");
                break;
            case ToolAction::Needs::TextLayer: on = layer && layer->IsTextLayer(); break;
        }
        button->SetDisabled(!on);
        if (action.id == "flip-h") button->SetTooltip(selected ? Tr("Flip Selection Horizontally") : action.tooltip);
        if (action.id == "flip-v") button->SetTooltip(selected ? Tr("Flip Selection Vertically") : action.tooltip);
    }
}

namespace {
    // The palette's groups, top to bottom: tools of a kind share one slot,
    // the group's main tool first. The slot shows the tool last picked from
    // its group (an adaptive toolbar) or always the main one (a static
    // toolbar, Settings > Display > Tool palette), and resting the pointer
    // on it folds out a bar with the whole group. A group of one tool is a
    // plain button. A tool missing here still gets a slot of its own, after
    // these, so a tool added to CreatePaintTools() never goes missing.
    struct PaletteGroup {
        const char* id;
        std::vector<PaintToolId> tools;
    };
    const std::vector<PaletteGroup>& PaletteGroups() {
        using T = PaintToolId;
        static const std::vector<PaletteGroup> groups = {
            { "select",  { T::RectSelect, T::EllipseSelect, T::Lasso, T::MagicWand } },
            { "pen",     { T::Brush, T::Pencil, T::Airbrush } },
            { "lines",   { T::Line, T::Polyline, T::Arrow, T::Curve } },
            { "shapes",  { T::Rectangle, T::Ellipse } },
            { "morph",   { T::Smudge, T::Clone } },          // reshape the pixels already there
            { "shading", { T::Dodge, T::Burn } },
            { "move",    { T::Move } },
            { "crop",    { T::Crop } },
            { "picker",  { T::Eyedropper } },
            { "eraser",  { T::Eraser } },
            { "fill",    { T::Fill, T::Gradient } },
            { "text",    { T::Text } },
            { "view",    { T::Zoom, T::Pan } },
        };
        return groups;
    }

    // A tool's id among the palette's group items.
    std::string ToolItemId(PaintToolId id) {
        return "tool-" + std::to_string(static_cast<int>(id));
    }
}

void UltraPaintWindow::BuildToolPalette() {
    palette = std::make_shared<UltraCanvasToolbar>("up-palette", 0, 0, kPaletteWidth, 0);
    palette->SetOrientation(ToolbarOrientation::Vertical);
    ToolbarAppearance app = palette->GetAppearance();
    app.showIconLabels = false;
    app.itemSpacing = 1.0f;
    palette->SetAppearance(app);
    // The buttons keep their size: where the window is too short for all of
    // them the column scrolls (wheel, or the hints at its ends) rather than
    // squeezing every icon into a button too small for it.
    palette->SetOverflowMode(ToolbarOverflowMode::Scroll);
    StylePaletteFrame(*palette);
    palette->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto findTool = [this](PaintToolId id) -> const PaintTool* {
        for (const auto& t : tools) if (t->id == id) return t.get();
        return nullptr;
    };
    auto itemOf = [this](const PaintTool& t) {
        ToolGroupItem item;
        item.id = ToolItemId(t.id);
        item.iconPath = ToolIconPath(t.iconFile);
        item.tooltip = t.name;
        if (t.shortcutKey) item.tooltip += " (" + t.ShortcutLabel() + ")";
        return item;
    };

    std::vector<std::pair<std::string, std::vector<ToolGroupItem>>> slots;
    std::vector<PaintToolId> placed;
    for (const auto& g : PaletteGroups()) {
        std::vector<ToolGroupItem> items;
        for (PaintToolId id : g.tools) {
            if (const PaintTool* t = findTool(id)) { items.push_back(itemOf(*t)); placed.push_back(id); }
        }
        if (!items.empty()) slots.emplace_back(g.id, std::move(items));
    }
    for (const auto& t : tools) {
        if (std::find(placed.begin(), placed.end(), t->id) != placed.end()) continue;
        slots.emplace_back(ToolItemId(t->id), std::vector<ToolGroupItem>{ itemOf(*t) });
    }

    toolSlots.clear();
    for (auto& [groupId, items] : slots) {
        auto b = palette->AddToolGroup("up-tools-" + groupId, items, [this](const std::string& itemId) {
            for (const auto& t : tools) {
                if (ToolItemId(t->id) == itemId) { SelectTool(t->id); return; }
            }
        });
        b->SetSlotShowsLastPicked(settings.paletteAdaptive);
        // The palette's icons are drawn on a 28-unit grid (media/icons/
        // ultrapaint/28) with 2-unit strokes on whole units: shown at 28 px
        // they land on whole pixels and stay sharp. The 24-unit set beside
        // them is the same tools for 24 px and smaller (menus). Shown at a
        // size of neither, every line falls between two pixels and blurs, as
        // the old 24-unit icons did at 22 px. The fold-out bar's buttons
        // take the slot's size, icon size and style.
        b->SetIconSize(kToolIcon, kToolIcon);
        b->SetElementSize(Size2Df(kToolButton, kToolButton));
        StyleToolSlot(*b);
        toolSlots.push_back(b);
    }
    body->AddChild(palette);
}

void UltraPaintWindow::BuildRightPanel() {
    rightPanel = CreateScrollableContainer("up-right", 0, 0, kRightWidth, 0);
    // Up and down only: the cards are as wide as what the vertical scrollbar
    // leaves, and a horizontal bar would only scroll the strip that one takes.
    ContainerStyle rightStyle = rightPanel->GetContainerStyle();
    rightStyle.autoShowHorizontalScrollbar = false;
    rightPanel->SetContainerStyle(rightStyle);
    rightPanel->layout.SetFlexColumn().SetFlexGap(kPanelGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    rightPanel->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    rightPanel->SetPadding(kPanelGap, 0, kPanelGap, kPanelGap);
    rightPanel->SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor());

    // ----- colour -----
    auto colourPanel = PanelCard("up-color-card", Tr("Colour"));
    colourCard = colourPanel;
    const float cardInner = CardInnerWidth(*colourPanel);
    colorPicker = CreateColorPicker("up-color", foreground.ToColor(), 0, 0, cardInner, 300);
    colorPicker->SetStyle(PickerLook());
    colorPicker->SetUIScale(0.78f);
    colorPicker->SetBackgroundColor(background.ToColor());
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
    colorPicker->onColorChanged = [this](const Color& c) {
        foreground = RasterPixel(c);
        ApplyTextOption("colour");   // the text being typed, or the active text layer, takes it
    };
    colorPicker->onColorChanging = [this](const Color& c) { foreground = RasterPixel(c); };
    colorPicker->onBackgroundChanged = [this](const Color& c) { background = RasterPixel(c); };
    colorPicker->onBackgroundChanging = [this](const Color& c) { background = RasterPixel(c); };
    colourPanel->AddChild(colorPicker);

    // The palettes under the picker: rows of swatches, more added from the
    // gallery behind the "+" at the end of the last row, and a right click
    // sets one entry. Remembered between starts (picker.palettes).
    palettes = CreateColorPaletteManager("up-palettes", 0, 0, cardInner);
    palettes->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    StylePaletteRows();
    std::vector<NamedColorPalette> saved;
    if (UltraCanvasColorPaletteManager::ParsePalettes(settings.palettes, saved)) palettes->SetPalettes(saved);
    std::vector<NamedColorPalette> own;
    if (UltraCanvasColorPaletteManager::ParsePalettes(settings.userPalettes, own)) palettes->SetUserPalettes(own);
    palettes->onColorSelected = [this](const Color& c) {
        foreground = RasterPixel(c);
        colorPicker->SetForegroundColor(c, false);
        ApplyTextOption("colour");   // as the picker does
    };
    palettes->onPalettesChanged = [this]() { RememberPalettes(); };
    palettes->onUserPalettesChanged = [this]() { RememberPalettes(); };
    // A swatch under the pointer floods the picker too, as the rows, so the
    // colour is seen on the whole of the card.
    palettes->onColorHovered = [this](const Color& c) { colorPicker->SetSurfacePreview(c); };
    palettes->onColorHoverEnded = [this]() { colorPicker->ClearSurfacePreview(); };
    colourPanel->AddChild(palettes);
    rightPanel->AddChild(colourPanel);

    // ----- tool options: captioned with the active tool's name -----
    optionsPanel = PanelCard("up-options", Tr("Tool Options"));
    rightPanel->AddChild(optionsPanel);

    // ----- layers -----
    layersPanel = PanelCard("up-layers", Tr("Layers"));

    auto buttons = std::make_shared<UltraCanvasToolbar>("up-layer-buttons", 0, 0, 0, 30);
    layerButtons = buttons;
    ToolbarAppearance app = buttons->GetAppearance();
    app.showIconLabels = false;
    app.style = ToolbarStyle::Flat;
    app.itemSpacing = 4.0f;
    app.backgroundColor = layersPanel->GetVisualStyle().backgroundColor;
    app.hoverBackgroundColor = LookColor(Colors::ListRowHover, &ThemeRoles::hover);
    app.activeBackgroundColor = LookColor(Colors::ListRowSelected, &ThemeRoles::accentSoft);
    buttons->SetAppearance(app);
    buttons->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    buttons->AddButton("up-l-add", "", IconPath("layer-add.svg"), [this]() { CmdLayerAdd(); })->SetTooltip(Tr("New layer"));
    buttons->AddButton("up-l-dup", "", IconPath("layer-duplicate.svg"), [this]() { CmdLayerDuplicate(); })->SetTooltip(Tr("Duplicate layer"));
    buttons->AddButton("up-l-del", "", IconPath("layer-delete.svg"), [this]() { CmdLayerDelete(); })->SetTooltip(Tr("Delete layer"));
    buttons->AddButton("up-l-up", "", IconPath("layer-up.svg"), [this]() { CmdLayerMove(1); })->SetTooltip(Tr("Move up"));
    buttons->AddButton("up-l-down", "", IconPath("layer-down.svg"), [this]() { CmdLayerMove(-1); })->SetTooltip(Tr("Move down"));
    buttons->AddButton("up-l-merge", "", IconPath("layer-merge.svg"), [this]() { CmdLayerMergeDown(); })->SetTooltip(Tr("Merge down"));
    buttons->AddButton("up-l-props", "", IconPath("layer-props.svg"), [this]() { CmdLayerProperties(); })->SetTooltip(Tr("Layer properties"));
    // Flat, as the main toolbar's, and just round their 24 px icons: the
    // seven of them fit the card's width (in the toolbar's own size, the
    // last one was cut off by the panel's edge).
    for (auto& c : buttons->Children()) {
        if (auto b = std::dynamic_pointer_cast<UltraCanvasButton>(c)) {
            b->SetPadding(3);
            b->SetElementSize(Size2Df(30, 30));
            b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        }
    }
    RoundBarButtons(*buttons, LookColor(Colors::ListRowSelected, &ThemeRoles::accentSoft));
    layersPanel->AddChild(buttons);

    auto opRow = std::make_shared<UltraCanvasContainer>("up-l-oprow", 0, 0, 0, kRowH);
    opRow->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    opRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto opLabel = CreateLabel("up-l-oplabel", 0, 0, 52, kRowH, Tr("Opacity"));
    opLabel->SetFontSize(11);
    // At least the English width, wider for a longer word ("Deckkraft")
    opLabel->size.width = CSSLayout::Dimension::Auto();
    {
        CSSLayout::BoxConstraints limits = opLabel->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(52.0f);
        opLabel->boxConstraints = limits;
    }
    opLabel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    opRow->AddChild(opLabel);
    layerOpacity = CreateHorizontalSlider("up-l-opacity", 0, 0, 100, kRowH, 0, 100);
    layerOpacity->SetStep(1);
    layerOpacity->SetValue(100);
    layerOpacity->SetValueDisplay(SliderValueDisplay::NoDisplay);
    layerOpacity->SetFocusOnClick(false);   // the canvas keeps the keys
    layerOpacity->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    layerOpacity->onValueChanged = [this](float v) {
        if (document) document->SetLayerOpacity(document->GetActiveLayerIndex(), v / 100.0f);
    };
    opRow->AddChild(layerOpacity);
    layersPanel->AddChild(opRow);

    // The blend mode on a row of its own, the list as wide as the panel: a
    // mode's name runs much longer in some languages than "Normal"
    auto blendRow = std::make_shared<UltraCanvasContainer>("up-l-blendrow", 0, 0, 0, kRowH);
    blendRow->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    blendRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto blendLabel = CreateLabel("up-l-blendlabel", 0, 0, 52, kRowH, Tr("Blend mode"));
    blendLabel->SetFontSize(11);
    blendLabel->size.width = CSSLayout::Dimension::Auto();
    {
        CSSLayout::BoxConstraints limits = blendLabel->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(52.0f);
        blendLabel->boxConstraints = limits;
    }
    blendLabel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    blendRow->AddChild(blendLabel);
    layerBlend = CreateDropdown("up-l-blend", 0, 0, 96, kRowH);
    for (RasterBlendMode m : AllRasterBlendModes()) layerBlend->AddItem(UltraPaintDialogParts::BlendModeDisplayName(m));
    layerBlend->SetSelectedIndex(0, false);
    layerBlend->onSelectionChanged = [this](int i, const DropdownItem&) {
        if (document) document->SetLayerBlendMode(document->GetActiveLayerIndex(), AllRasterBlendModes()[static_cast<size_t>(std::max(0, i))]);
    };
    layerBlend->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    blendRow->AddChild(layerBlend);
    layersPanel->AddChild(blendRow);

    layerRows = std::make_shared<UltraCanvasContainer>("up-layer-rows", 0, 0, 0, 0);
    layerRows->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    layerRows->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    layersPanel->AddChild(layerRows);
    rightPanel->AddChild(layersPanel);

    body->AddChild(rightPanel);
    BuildAdjustPanel();
}

// The adjustments' panel: beside the right panel, in its place while the
// Adjust menu is chosen.
void UltraPaintWindow::BuildAdjustPanel() {
    UltraPaintAdjustPanel::Host host;
    host.menuIconPath = [this](const std::string& file) { return MenuIconPath(file); };
    host.foreground = [this]() { return foreground.ToColor(); };
    host.background = [this]() { return background.ToColor(); };
    host.pickerLook = []() { return PickerLook(); };
    host.pickerDesign = [this]() { return settings.pickerDesign; };
    adjustPanel = std::make_shared<UltraPaintAdjustPanel>("up-adjust", static_cast<float>(kRightWidth), host);
    adjustPanel->onChanged = [this]() { OnAdjustChanged(); };
    adjustPanel->onApply = [this]() { ApplyAdjustments(); };
    adjustPanel->onReset = [this]() { DiscardAdjustments(); };
    adjustPanel->onClose = [this]() { CloseAdjustPanel(); };
    // The sections open as they were left, and are remembered as they change.
    adjustPanel->SetOpenSections(settings.adjustSections);
    adjustPanel->onSectionsChanged = [this]() { RememberAdjustSections(); };
    adjustPanel->SetVisible(false);
    body->AddChild(adjustPanel);
}

// The palette rows outlined as the picker above them outlines its fields, so
// a white swatch still shows its edge on the white card (and a dark one on
// the dark card).
void UltraPaintWindow::StylePaletteRows() {
    if (!palettes || !colorPicker) return;
    const ColorPickerStyle& pickerStyle = colorPicker->GetStyle();
    ColorPaletteManagerStyle paletteStyle = palettes->GetManagerStyle();
    paletteStyle.swatchBorder         = pickerStyle.fieldBorderColor;
    paletteStyle.swatchHoverBorder    = pickerStyle.mutedTextColor;
    paletteStyle.swatchSelectedBorder = pickerStyle.accentColor;
    paletteStyle.accentColor          = pickerStyle.accentColor;
    paletteStyle.editorPickerStyle    = pickerStyle;
    palettes->SetManagerStyle(paletteStyle);
}

// The look changed (the desktop's, or Settings > Display > Theme): what this
// window styled by hand - and so no longer follows the theme - takes the new
// look. The elements left to the framework have followed already.
void UltraPaintWindow::ApplyLook() {
    if (!window) return;
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();

    // the desk behind the image, the bars above and below it
    window->SetBackgroundColor(LookColor(Color(236, 236, 238, 255), &ThemeRoles::ground));
    if (textBar) textBar->SetBackgroundColor(LookColor(Color(236, 236, 238, 255), &ThemeRoles::ground));
    if (statusBar) statusBar->SetBackgroundColor(LookColor(Color(228, 228, 232, 255), &ThemeRoles::raised));

    // the main toolbar: the theme over it, then its flat look
    if (toolbar) {
        toolbar->ApplyTheme(theme);
        ToolbarAppearance app = toolbar->GetAppearance();
        app.hoverBackgroundColor = LookColor(Color(0, 0, 0, 18), &ThemeRoles::hover);
        toolbar->SetAppearance(app);
        RoundBarButtons(*toolbar, LookColor(Color(0, 0, 0, 30), &ThemeRoles::pressed));
    }
    StyleTabStrip();
    // the zoom buttons in the status bar
    if (zoomBar) {
        zoomBar->ApplyTheme(theme);
        StyleZoomBar();
    }
    // the tool palette and its slots
    if (palette) {
        palette->ApplyTheme(theme);
        StylePaletteFrame(*palette);
        for (const auto& slot : toolSlots) if (slot) StyleToolSlot(*slot);
    }

    // the right panel: its page, its cards, the picker and the palette rows
    if (rightPanel) rightPanel->SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor());
    if (adjustPanel) adjustPanel->ApplyLook();
    for (const auto& card : { colourCard, optionsPanel, layersPanel }) {
        if (card) card->SetVisualStyle(GroupBoxVisualStyle::SectionCard());
    }
    if (colorPicker) {
        ColorPickerStyle look = PickerLook();
        look.uiScale = colorPicker->GetUIScale();   // the scale is part of the style: keep the panel's
        colorPicker->SetStyle(look);
    }
    // the palette rows: the theme over them (their small buttons, their
    // popups), then the picker's borders as when they were built
    if (palettes) palettes->ApplyTheme(theme);
    StylePaletteRows();
    if (layerButtons) {
        layerButtons->ApplyTheme(theme);
        ToolbarAppearance app = layerButtons->GetAppearance();
        if (layersPanel) app.backgroundColor = layersPanel->GetVisualStyle().backgroundColor;
        app.hoverBackgroundColor = LookColor(Colors::ListRowHover, &ThemeRoles::hover);
        app.activeBackgroundColor = LookColor(Colors::ListRowSelected, &ThemeRoles::accentSoft);
        layerButtons->SetAppearance(app);
        RoundBarButtons(*layerButtons, LookColor(Colors::ListRowSelected, &ThemeRoles::accentSoft));
    }
    // the layer rows are built with the look's colours: build them again
    if (document) ScheduleLayerPanelRebuild();

    for (const auto& start : startButtons) {
        if (start.button) StyleStartButton(*start.button, start.face, start.hover);
    }
    window->RequestRedraw();
}

void UltraPaintWindow::BuildStatusBar() {
    statusBar = std::make_shared<UltraCanvasContainer>("up-status", 0, 0, 0, kStatusHeight);
    statusBar->layout.SetFlexRow().SetFlexGap(16).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    statusBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    statusBar->SetPadding(0, 8);
    statusBar->SetBackgroundColor(LookColor(Color(228, 228, 232, 255), &ThemeRoles::raised));
    auto mk = [&](const std::string& id, float w, bool grow) {
        auto l = CreateLabel(id, 0, 0, w, kStatusHeight - 2, "");
        l->SetFontSize(11);
        l->layoutItem.SetFlexGrow(grow ? 1.0f : 0.0f).SetFlexShrink(grow ? 1.0f : 0.0f);
        statusBar->AddChild(l);
        return l;
    };
    statusPos  = mk("up-st-pos", 130, false);
    statusSize = mk("up-st-size", 160, false);
    // "{0} x {1} px, {n} layers" runs longer in some languages: 160 at least,
    // as wide as the text when it needs more
    statusSize->size.width = CSSLayout::Dimension::Auto();
    {
        CSSLayout::BoxConstraints limits = statusSize->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(160.0f);
        statusSize->boxConstraints = limits;
    }
    statusHint = mk("up-st-hint", 0, true);

    // The zoom, at the right end: out, how much, in; the whole image, 100 %.
    zoomBar = std::make_shared<UltraCanvasToolbar>("up-zoombar", 0, 0, 0, kStatusHeight);
    zoomBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    zoomBar->SetPadding(0);
    ToolbarAppearance app = zoomBar->GetAppearance();
    app.showIconLabels = false;
    app.style = ToolbarStyle::Flat;
    app.iconSize = ToolbarIconSize::Small;
    app.itemSpacing = 2;
    zoomBar->SetAppearance(app);
    const auto add = [this](const char* id, const char* icon, const std::string& tooltip, std::function<void()> run) {
        auto b = zoomBar->AddButton(id, "", MenuIconPath(icon), std::move(run));
        b->SetElementSize(kZoomButtonSize);   // a toolbar's own 32 px do not fit here
        b->SetAcceptsFocus(false);            // the keys stay the canvas's: Space + drag pans
        b->SetTooltip(tooltip);
    };
    add("up-zoom-out", "zoom-out.svg", Tr("Zoom out (-)"), [this]() { if (surface) surface->ZoomOut(); });
    statusZoom = zoomBar->AddLabel("up-st-zoom", "");
    statusZoom->SetFontSize(11);
    statusZoom->SetAlignment(TextAlignment::Center);
    statusZoom->size.width = CSSLayout::Dimension::Px(kZoomLabelWidth);   // the buttons stay where they are
    add("up-zoom-in", "zoom-in.svg", Tr("Zoom in (+)"), [this]() { if (surface) surface->ZoomIn(); });
    zoomBar->AddSeparator("up-zoom-sep");
    add("up-zoom-fit", "zoom-fit.svg", Tr("Fit to window (Ctrl+0)"), [this]() { if (surface) surface->ZoomToFit(); });
    add("up-zoom-100", "zoom-100.svg", Tr("Actual pixels (Ctrl+1)"), [this]() { if (surface) surface->ZoomToActual(); });
    StyleZoomBar();
    statusBar->AddChild(zoomBar);
    window->AddChild(statusBar);
}

void UltraPaintWindow::StyleZoomBar() {
    if (!zoomBar) return;
    ToolbarAppearance app = zoomBar->GetAppearance();
    app.backgroundColor = Colors::Transparent;   // the status bar's own shows
    app.hoverBackgroundColor = LookColor(Color(0, 0, 0, 18), &ThemeRoles::hover);
    zoomBar->SetAppearance(app);
    RoundBarButtons(*zoomBar, LookColor(Color(0, 0, 0, 30), &ThemeRoles::pressed));
}

void UltraPaintWindow::InstallShortcuts() {
    window->InstallEventFilter("up-shortcuts", [this](const UCEvent& e) -> bool {
        if (e.type != UCEventType::KeyDown) return false;
        if (window->GetActivePopupElement()) return false;
        // A control of the text bar has the keyboard (a size typed, a font
        // looked up by its first letters): the keys are its, and the text
        // being typed stays open. Escape gives the keys back to the text;
        // the file commands still work.
        if (textBar && textBar->IsVisible() && textBar->HasKeyboardFocus() &&
            !(e.ctrl && (e.virtualKey == UCKeys::S || e.virtualKey == UCKeys::O || e.virtualKey == UCKeys::N ||
                         e.virtualKey == UCKeys::E || e.virtualKey == UCKeys::Q))) {
            if (e.virtualKey == UCKeys::Escape && IsEditingText() && textEditor) {
                textEditor->SetFocus(true);
                return true;
            }
            return false;
        }
        // Typing on the canvas: Escape, or Ctrl+Enter, finishes the text
        // (Enter starts a new line in it).
        if (IsEditingText() && (e.virtualKey == UCKeys::Escape ||
                                (e.ctrl && (e.virtualKey == UCKeys::Return || e.virtualKey == UCKeys::NumPadEnter)))) {
            CommitTextEdit();
            return true;
        }
        // The file commands still work while a text is typed (it is finished
        // first); every other key is the text's.
        const bool fileKey = e.ctrl && (e.virtualKey == UCKeys::S || e.virtualKey == UCKeys::O ||
                                        e.virtualKey == UCKeys::N || e.virtualKey == UCKeys::E ||
                                        e.virtualKey == UCKeys::Q);
        if (FocusIsTextEntry(window.get()) && !(IsEditingText() && fileKey)) return false;
        const UCKeys k = e.virtualKey;
        if (e.ctrl) {
            switch (k) {
                case UCKeys::N:
                    if (e.alt) CmdNewWindow();
                    else if (e.shift) CmdLayerAdd();
                    else CmdNew();
                    return true;
                case UCKeys::O: CmdOpen(); return true;
                case UCKeys::S: if (e.shift) CmdSaveAs(); else CmdSave(); return true;
                case UCKeys::E: CmdExport(); return true;
                case UCKeys::Q: CmdQuit(); return true;
                case UCKeys::W: CmdCloseTab(); return true;
                case UCKeys::Tab: CmdNextTab(e.shift ? -1 : 1); return true;
                case UCKeys::Z: if (e.shift) CmdRedo(); else CmdUndo(); return true;
                case UCKeys::Y: CmdRedo(); return true;
                case UCKeys::X: if (e.shift) CmdCropToSelection(); else CmdCut(); return true;
                case UCKeys::C: CmdCopy(e.shift); return true;
                case UCKeys::V:
                    if (e.alt) CmdPasteLastImage();
                    else if (e.shift) CmdPasteAsNew();
                    else CmdPaste();
                    return true;
                case UCKeys::A: if (e.shift) CmdSelectNone(); else CmdSelectAll(); return true;
                case UCKeys::I: CmdSelectInvert(); return true;
                case UCKeys::J: CmdLayerDuplicate(); return true;
                case UCKeys::M: if (e.shift) CmdLayerMergeDown(); else CmdAdjust("curves"); return true;
                case UCKeys::Backspace: CmdFill(false); return true;
                case UCKeys::Key0: if (surface) surface->ZoomToFit(); return true;
                case UCKeys::Key1: if (surface) surface->ZoomToActual(); return true;
                default: break;
            }
            return false;
        }
        if (e.alt && k == UCKeys::Backspace) { CmdFill(true); return true; }
        if (k == UCKeys::Delete) { CmdDelete(); return true; }
        if (k == UCKeys::X && !e.shift) { CmdSwapColours(); return true; }
        if (k == UCKeys::D && e.shift) { CmdDefaultColours(); return true; }
        // Single-letter tool keys, plain or with Shift as the tool says: the
        // Eraser is Shift+X, plain X being the colour swap above. Matching the
        // Shift as well is what makes it reachable - the loop used to skip any
        // key pressed with Shift, so the Eraser had no working key at all.
        if (!e.alt && k >= UCKeys::A && k <= UCKeys::Z) {
            for (const auto& t : tools) {
                if (t->shortcutKey && t->shortcutKey == static_cast<char>(k) && t->shortcutShift == e.shift) {
                    SelectTool(t->id);
                    return true;
                }
            }
        }
        return false;
    }, { UCEventType::KeyDown });
}

// ===========================================================================
// DOCUMENT
// ===========================================================================

// ----- documents in tabs ---------------------------------------------------

void UltraPaintWindow::BuildDocumentTabs() {
    // The middle of the body: the strip of tabs over the pages that hold
    // the tabs' surfaces. The strip shows nothing but the tabs; each page is
    // laid out by the pages container, which shows the active one.
    canvasColumn = std::make_shared<UltraCanvasContainer>("up-canvas-column", 0, 0, 0, 0);
    canvasColumn->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    canvasColumn->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    body->AddChild(canvasColumn);

    tabStrip = std::make_shared<UltraCanvasTabbedContainer>("up-tabs");
    tabStrip->SetTabPosition(TabPosition::Top);
    tabStrip->SetCloseMode(TabCloseMode::Closable);
    tabStrip->SetShowNewTabButton(true);
    tabStrip->SetNewTabButtonPosition(NewTabButtonPosition::AfterTabs);
    tabStrip->SetOverflowDropdownPosition(OverflowDropdownPosition::Left);
    tabStrip->SetTabMaxWidth(220);
    tabStrip->SetAllowTabReordering(true);
    tabStrip->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    tabStrip->size.height = CSSLayout::Dimension::Px(static_cast<float>(tabStrip->GetTabHeight()));
    StyleTabStrip();
    canvasColumn->AddChild(tabStrip);

    tabPages = std::make_shared<UltraCanvasContainer>("up-tab-pages", 0, 0, 0, 0);
    tabPages->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    tabPages->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    canvasColumn->AddChild(tabPages);
    tabStrip->SetContentHost(tabPages);
    BuildStartPage();

    tabStrip->onTabChange = [this](int, int newIndex) {
        if (closingTab) return;   // RemoveTabNow picks the tab on show itself
        SwitchToTab(newIndex);
    };
    tabStrip->onTabClose = [this](int index) {
        if (closingTab) return true;   // RemoveTabNow is taking it away
        CloseTab(index);
        return false;                  // CloseTab removes it once it may go
    };
    tabStrip->onNewTabRequest = [this]() { ShowStartTab(); };
    tabStrip->onTabReorder = [this](int from, int to) {
        const int count = static_cast<int>(documentTabs.size());
        if (from < 0 || from >= count || to < 0 || to >= count) return;
        auto moved = documentTabs[from];
        documentTabs.erase(documentTabs.begin() + from);
        documentTabs.insert(documentTabs.begin() + to, moved);
        activeTab = tabStrip->GetActiveTab();
    };
}

void UltraPaintWindow::WireSurface(const std::shared_ptr<UltraCanvasPaintSurface>& s) {
    // Only the active tab's surface is on show, so whichever reports is the
    // one `surface` names. While the start page shows there is none, and the
    // tools, which draw on it, are not asked.
    auto tool = [this]() { return surface ? ActiveTool() : nullptr; };
    s->onToolPress = [this, tool](const PaintPointerEvent& e) {
        toolPressed = true;
        if (auto* t = tool()) t->OnPress(toolContext, e);
    };
    s->onToolDrag = [this, tool](const PaintPointerEvent& e) {
        pointerX = e.x; pointerY = e.y; pointerInside = e.insideImage;
        if (auto* t = tool()) t->OnDrag(toolContext, e);
        UpdateStatus();
        UpdateMagnifier(e.x, e.y, e.view);
    };
    s->onToolRelease = [this, tool](const PaintPointerEvent& e) {
        if (auto* t = tool()) t->OnRelease(toolContext, e);
        toolPressed = false;
#ifdef HAS_LIBVIPS
        SchedulePreviewRefresh();
#endif
    };
    s->onToolHover = [this, tool](const PaintPointerEvent& e) {
        pointerX = e.x; pointerY = e.y; pointerInside = e.insideImage;
        if (auto* t = tool()) t->OnHover(toolContext, e);
        UpdateStatus();
        UpdateMagnifier(e.x, e.y, e.view);
    };
    s->onToolDoubleClick = [this, tool](const PaintPointerEvent& e) { if (auto* t = tool()) t->OnDoubleClick(toolContext, e); };
    s->onToolKey = [this, tool](const UCEvent& ev) { auto* t = tool(); return t && t->OnKey(toolContext, ev); };
    s->onDrawOverlay = [this, tool](IRenderContext* ctx, const PaintViewTransform& v) {
        if (auto* t = tool()) t->DrawOverlay(toolContext, ctx, v);
        DrawTextBoxes(ctx, v);
    };
    s->onViewChanged = [this]() {
        UpdateStatus();
        PlaceTextEditor();   // the text being typed stays on its box
        // The glass magnifies the view's own zoom, so it follows a zoom change.
        if (magnifier && magnifier->IsVisible() && pointerInside && surface)
            AimMagnifier(pointerX, pointerY);
    };
    s->onFilesDropped = [this](const std::vector<std::string>& files) { HandleDroppedFiles(files); };
}

void UltraPaintWindow::AddDocumentTab(std::shared_ptr<UCRasterDocument> doc) {
    if (!doc || !tabStrip) return;
    ShowStartPage(false);
    // Begun on the start page's tab, the image takes that tab.
    const bool takesStartTab = IsStartTab(activeTab);
    auto tab = takesStartTab ? documentTabs[activeTab] : std::make_shared<DocumentTab>();
    tab->surface = CreatePaintSurface("up-surface-" + std::to_string(++surfaceSerial));
    tab->surface->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    WireSurface(tab->surface);
    if (doc->GetFilePath().empty()) {
        // The lowest number no open tab has: "Untitled", "Untitled 2", ...
        int n = 1;
        auto taken = [this](int k) {
            return std::any_of(documentTabs.begin(), documentTabs.end(),
                               [k](const std::shared_ptr<DocumentTab>& t) {
                                   return t->untitledNumber == k && t->document &&
                                          t->document->GetFilePath().empty();
                               });
        };
        while (taken(n)) ++n;
        tab->untitledNumber = n;
    }
    int index = activeTab;
    if (takesStartTab) {
        tabStrip->SetTabContent(index, tab->surface);
    } else {
        documentTabs.push_back(tab);
        index = tabStrip->AddTab(Tr("Untitled"), tab->surface);
    }
    // The first tab is made active by AddTab itself, without a change to
    // report, and the start page's tab is the active one already; any other
    // is switched to here (onTabChange does the rest).
    if (tabStrip->GetActiveTab() != index) tabStrip->SetActiveTab(index);
    else SwitchToTab(index);
    SetDocument(std::move(doc), std::string());
    UpdateTabCaption(index);
}

void UltraPaintWindow::ShowInTab(std::shared_ptr<UCRasterDocument> doc) {
    if (!doc) return;
    if (activeTab >= 0 && activeTab < static_cast<int>(documentTabs.size()) &&
        IsPristine(*documentTabs[activeTab])) {
        if (!doc->GetFilePath().empty()) documentTabs[activeTab]->untitledNumber = 0;
        SetDocument(std::move(doc), std::string());
        return;
    }
    AddDocumentTab(std::move(doc));
}

// ===========================================================================
// THE START PAGE
// ===========================================================================

namespace {
    std::shared_ptr<UCRasterLayer> DecodeClipboardImage(std::vector<uint8_t>& bytes);   // under PASTE
}

void UltraPaintWindow::BuildStartPage() {
    startPage = std::make_shared<UltraCanvasContainer>("up-start", 0, 0, 0, 0);
    startPage->layout.SetFlexColumn().SetFlexGap(14)
              .SetFlexAlignItems(CSSLayout::AlignItems::Center)
              .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    startPage->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    startPage->SetVisible(false);
    canvasColumn->AddChild(startPage);

    // Files dropped anywhere on the window while the start page shows open
    // the way a drop on the canvas does (there is no canvas to drop on).
    window->InstallEventFilter("up-start-drop", [this](const UCEvent& e) -> bool {
        if (e.type != UCEventType::Drop || e.droppedFiles.empty()) return false;
        if (!startPage || !startPage->IsVisible()) return false;
        HandleDroppedFiles(e.droppedFiles);
        return true;
    }, { UCEventType::Drop });

    // Each a pastel of its own with dark ink; under a dark look the same hue
    // as a dark tile with light ink (StyleStartButton).
    startButtons.clear();
    auto add = [this](const std::string& id, const std::string& text, const std::string& icon,
                      const Color& face, const Color& hover, const std::string& tooltip,
                      std::function<void()> action) {
        auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, 300, 64, text);
        b->SetIcon(icon);
        b->SetIconPosition(ButtonIconPosition::Left);
        b->SetIconSize(32, 32);
        b->SetIconSpacing(14);
        b->SetFontSize(15.0f);
        StyleStartButton(*b, face, hover);
        b->SetCornerRadius(10.0f);
        startButtons.push_back({b, face, hover});
        b->SetTooltip(tooltip);
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        b->onClick = std::move(action);
        startPage->AddChild(b);
    };
    add("up-start-new", Tr("Create new bitmap"), IconPath("new.svg"),
        Color(205, 239, 217, 255), Color(184, 229, 199, 255),
        Tr("A new, empty image: its size and background are asked first (Ctrl+N)"),
        [this]() { CmdNew(); });
    add("up-start-paste", Tr("Paste image"), MenuIconPath("paste-image.svg"),
        Color(255, 222, 196, 255), Color(250, 205, 170, 255),
        Tr("The picture on the clipboard as a new image (Ctrl+V)"),
        [this]() { CmdPasteAsNew(); });
#ifdef ULTRAPAINT_HAVE_CLIPBOARD_HISTORY
    add("up-start-history", Tr("Clipboard history"), MenuIconPath("paste-last.svg"),
        Color(206, 226, 250, 255), Color(184, 212, 246, 255),
        Tr("The last 20 images copied, to pick one from"),
        [this]() { CmdClipboardHistory(); });
#endif
}

bool UltraPaintWindow::IsStartTab(int index) const {
    return index >= 0 && index < static_cast<int>(documentTabs.size()) && !documentTabs[index]->surface;
}

void UltraPaintWindow::ShowStartTab() {
    if (!tabStrip || documentTabs.empty()) return;   // the start page has the window already
    for (int i = 0; i < static_cast<int>(documentTabs.size()); ++i) {
        if (!IsStartTab(i)) continue;
        tabStrip->SetActiveTab(i);   // one is enough
        return;
    }
    documentTabs.push_back(std::make_shared<DocumentTab>());
    tabStrip->SetActiveTab(tabStrip->AddTab(Tr("New Image"), nullptr));   // SwitchToTab through onTabChange
}

void UltraPaintWindow::ShowStartPage(bool show) {
    if (!startPage) return;
    // With images open the start page is a tab, and the strip stays over it.
    const bool strip = !show || !documentTabs.empty();
    if (startPage->IsVisible() == show && (!tabStrip || tabStrip->IsVisible() == strip)) return;
    startPage->SetVisible(show);
    if (tabStrip) tabStrip->SetVisible(strip);
    if (tabPages) tabPages->SetVisible(!show);
    // There is nothing to zoom on the start page.
    if (zoomBar)
        for (const auto& item : zoomBar->GetItems())
            if (auto b = std::dynamic_pointer_cast<UltraCanvasButton>(item)) b->SetDisabled(show);
    if (show) {
        // The canvas that goes out of sight gives the keyboard back.
        if (window) window->ClearFocus();
        // No image is on show: the panels that show one are emptied.
        if (magnifierFrame) magnifierFrame->SetVisible(false);
        if (layerRows) layerRows->ClearChildren();
        if (undoButton) undoButton->SetDisabled(true);
        if (redoButton) redoButton->SetDisabled(true);
        UpdateToolActions();
        for (const auto& label : {statusPos, statusZoom, statusSize}) if (label) label->SetText("");
        if (window) window->SetWindowTitle("UltraPaint " ULTRAPAINT_VERSION);
    }
    if (canvasColumn) {
        canvasColumn->InvalidateLayout();
        canvasColumn->RequestRedraw();
    }
}

void UltraPaintWindow::CmdClipboardHistory() {
#ifdef ULTRAPAINT_HAVE_CLIPBOARD_HISTORY
    namespace fs = std::filesystem;
    constexpr size_t kShown = 20;
    std::vector<ClipboardHistoryEntry> entries;
    std::error_code ec;
    // Only a history the desktop or UltraClipboard keeps: none is started here.
    if (UltraCanvasClipboardHistory::IsAvailable() &&
        fs::is_directory(PathFromUtf8(UltraCanvasClipboardHistory::DefaultDirectory()), ec)) {
        UltraCanvasClipboardHistory history;
        if (history.Open()) {
            ClipboardHistoryQuery query;
            query.kinds = {ClipboardEntryKind::Image};
            query.newestFirst = true;
            query.limit = kShown;
            entries = history.List(query);
        }
    }
    if (entries.empty()) {
        UltraCanvasDialogManager::ShowInformation(Tr("There is no image in the clipboard history"), "UltraPaint",
                                                  nullptr, window.get());
        return;
    }
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    std::vector<UltraPaintPickerItem> items;
    std::vector<int64_t> ids;
    for (const auto& e : entries) {
        UltraPaintPickerItem item;
        if (!e.thumbnailPath.empty() && fs::is_regular_file(PathFromUtf8(e.thumbnailPath), ec))
            item.thumbnailPath = e.thumbnailPath;
        item.caption = TrF("{0} x {1}", e.width, e.height);
        item.tooltip = TrF("Copied {0}", FormatClipboardAge(e.lastUsedAt, now));
        items.push_back(std::move(item));
        ids.push_back(e.id);
    }
    auto dlg = std::make_shared<UltraPaintImagePickerDialog>(Tr("Clipboard History"), items,
                                                             MenuIconPath("paste-image.svg"));
    std::weak_ptr<bool> alive = lifeToken;
    dlg->onPick = [this, alive, ids, entries](int index) {
        if (alive.expired() || index < 0 || index >= static_cast<int>(ids.size())) return;
        UltraCanvasClipboardHistory history;
        ClipboardSnapshot snapshot;
        std::shared_ptr<UCRasterLayer> layer;
        if (history.Open() && history.ReadFormats(ids[index], snapshot.formats)) {
            if (const ClipboardFormat* image = snapshot.FindImage()) {
                std::string extension;
                std::vector<uint8_t> bytes = ClipboardImageFile(*image, extension);
                layer = DecodeClipboardImage(bytes);
            }
        }
        if (!layer || !layer->IsValid()) {
            if (statusHint) statusHint->SetText(Tr("That image could not be read from the clipboard history"));
            return;
        }
        const int64_t at = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
        PasteAsNewImage(layer, PastedFrom::CopiedWhen);
        if (statusHint) {
            statusHint->SetText(PastedText(PastedFrom::CopiedWhen, FormatClipboardAge(entries[index].lastUsedAt, at),
                                           layer->GetWidth(), layer->GetHeight(), true));
        }
    };
    ShowDialog(dlg);
#endif
}

bool UltraPaintWindow::IsPristine(const DocumentTab& tab) const {
    const auto& d = tab.document;
    return d && d->GetFilePath().empty() && !d->IsModified() && !d->CanUndo() && !d->CanRedo();
}

int UltraPaintWindow::UnsavedTabCount() const {
    int unsaved = 0;
    for (const auto& tab : documentTabs) if (tab->document && tab->document->IsModified()) ++unsaved;
    return unsaved;
}

// ===========================================================================
// COPIES OF THE UNSAVED IMAGES: EVERY FEW MINUTES, AND WHEN NOBODY CAN ASK
// ===========================================================================

namespace {
    // A name in a dialog's message, which is Markdown: "my_photo_2.png".
    std::string AsPlainMarkdown(const std::string& text) {
        std::string out;
        for (const char c : text) {
            if (std::strchr("\\`*_[]<>#|~$&", c)) out += '\\';
            out += c;
        }
        return out;
    }

    // The copy a thread is writing while the work goes on. One at a time: it
    // holds the image's pixels a second time.
    struct TimedCopy {
        std::weak_ptr<UCRasterDocument> document;
        PaintRecoveryWork work;
        std::string error;
        bool written = false;
        bool wanted = true;        // the image was neither saved nor let go since
        std::thread thread;
        ~TimedCopy() { if (thread.joinable()) thread.join(); }
    };
    std::unique_ptr<TimedCopy> timedCopy;
    std::deque<std::weak_ptr<UCRasterDocument>> copyQueue;   // the images after it
    TimerId copyTimer = InvalidTimerId;                      // runs: timed copies are kept

    void LogNoCopy(const UCRasterDocument* doc, const std::string& error) {
        debugOutput << "UltraPaint: no copy of the unsaved image "
                    << (!doc || doc->GetFilePath().empty() ? std::string("(untitled)") : doc->GetFilePath())
                    << ": " << error << std::endl;
    }
}

void UltraPaintWindow::StartTimedCopies(unsigned int everyMs) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app || copyTimer != InvalidTimerId) return;
    copyTimer = app->StartTimer(everyMs, true, [](TimerId) { QueueTimedCopies(); });
}

void UltraPaintWindow::StopTimedCopies() {
    copyQueue.clear();
    SettleTimedCopy();
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (app && copyTimer != InvalidTimerId) app->StopTimer(copyTimer);
    copyTimer = InvalidTimerId;
}

void UltraPaintWindow::QueueTimedCopies() {
    for (const auto& editor : OpenWindows()) {
        if (!editor) continue;
        for (const auto& tab : editor->documentTabs) {
            if (!tab->changedSinceCopy || !editor->HasUnsavedWork(*tab)) continue;
            const bool queued = std::any_of(copyQueue.begin(), copyQueue.end(),
                                            [&](const auto& d) { return d.lock() == tab->document; });
            if (!queued) copyQueue.push_back(tab->document);
        }
    }
    if (!timedCopy) BeginNextTimedCopy();
}

void UltraPaintWindow::BeginNextTimedCopy() {
    while (!copyQueue.empty()) {
        const auto doc = copyQueue.front().lock();
        copyQueue.pop_front();
        if (!doc) continue;   // closed meanwhile
        for (const auto& editor : OpenWindows()) {
            const int index = editor ? editor->TabIndexOf(doc.get()) : -1;
            if (index >= 0 && editor->BeginTimedCopy(*editor->documentTabs[index])) return;
        }
    }
}

bool UltraPaintWindow::BeginTimedCopy(DocumentTab& tab) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app || !HasUnsavedWork(tab)) return false;
    auto copy = std::make_unique<TimedCopy>();
    copy->document = tab.document;
    const auto stack = tab.document == document ? LayersForCopy() : std::vector<std::shared_ptr<UCRasterLayer>>();
    if (!PaintRecovery::Take(*tab.document, tab.untitledNumber, stack, copy->work, copy->error)) {
        LogNoCopy(tab.document.get(), copy->error);   // tried again the next time round
        return false;
    }
    try {
        copy->thread = std::thread([app, c = copy.get()]() {
            c->written = PaintRecovery::Write(c->work, c->error);
            app->PostToUIThread([]() { SettleTimedCopy(); BeginNextTimedCopy(); });
        });
    } catch (const std::system_error& e) {   // the system has no thread to give
        PaintRecovery::Remove(copy->work.path);
        LogNoCopy(tab.document.get(), e.what());
        return false;
    }
    // A change from here on is not in it.
    tab.changedSinceCopy = false;
    timedCopy = std::move(copy);
    return true;
}

void UltraPaintWindow::SettleTimedCopy() {
    if (!timedCopy) return;
    const std::unique_ptr<TimedCopy> copy = std::move(timedCopy);
    copy->thread.join();
    DocumentTab* tab = nullptr;
    const auto doc = copy->document.lock();
    for (const auto& editor : OpenWindows()) {
        const int index = editor && doc ? editor->TabIndexOf(doc.get()) : -1;
        if (index >= 0) tab = editor->documentTabs[index].get();
    }
    if (!copy->written) {
        LogNoCopy(doc.get(), copy->error);
        if (tab) tab->changedSinceCopy = true;   // the copy from before, if any, stays
    } else if (tab && copy->wanted) {
        PaintRecovery::Remove(tab->keptCopy);
        tab->keptCopy = copy->work.path;
    } else {
        PaintRecovery::Remove(copy->work.path);
    }
}

bool UltraPaintWindow::HasUnsavedWork(const DocumentTab& tab) const {
    return tab.document && (tab.document->IsModified() || (tab.document == document && TypedTextWaits()));
}

void UltraPaintWindow::KeepUnsavedImages() {
    copyQueue.clear();
    SettleTimedCopy();
    for (const auto& editor : OpenWindows()) if (editor) editor->KeepUnsavedTabs();
}

void UltraPaintWindow::KeepUnsavedTabs() {
    // What is under way belongs to the image on show: a text being typed, the
    // line a tool still holds, adjustments shown but not applied (as Save
    // does); the preview of a filter's window does not.
    CommitTextEdit();
    if (auto* t = ActiveTool()) if (surface) t->Deactivate(toolContext);
    if (adjustPreviewing) ApplyAdjustments();
#ifdef HAS_LIBVIPS
    LiftPreview();
#endif
    for (const auto& tab : documentTabs) {
        if (!tab->document || !tab->document->IsModified()) continue;
        if (!tab->changedSinceCopy && PaintRecovery::IsThere(tab->keptCopy)) continue;   // the last one has it all
        std::string copy, error;
        if (!PaintRecovery::Keep(*tab->document, tab->untitledNumber, copy, error)) {
            LogNoCopy(tab->document.get(), error);
            continue;   // the copy it had from before, if any, stays
        }
        PaintRecovery::Remove(tab->keptCopy);
        tab->keptCopy = copy;
        tab->changedSinceCopy = false;
    }
}

void UltraPaintWindow::ReleaseKeptCopy(DocumentTab& tab) {
    PaintRecovery::Remove(tab.keptCopy);
    tab.keptCopy.clear();
    tab.changedSinceCopy = true;
    if (timedCopy && timedCopy->document.lock() == tab.document) timedCopy->wanted = false;
}

void UltraPaintWindow::OfferKeptImages() {
    auto copies = std::make_shared<std::vector<PaintRecoveryCopy>>(PaintRecovery::List());
    if (copies->empty()) return;
    AfterNextDraw([this, copies]() {
        constexpr size_t kListed = 8;
        std::string list;
        for (size_t i = 0; i < copies->size() && i < kListed; ++i) {
            const PaintRecoveryCopy& copy = (*copies)[i];
            list += "\n- " + AsPlainMarkdown(copy.Name());
            if (copy.keptAt > 0) list += " (" + UltraLocalisation::FormatDateTime(copy.keptAt) + ")";
        }
        if (copies->size() > kListed) list += "\n- " + TrF("and {0} more", std::to_string(copies->size() - kListed));

        DialogConfig config;
        config.title = "UltraPaint";
        config.heading = TrN("Open {n} unsaved image again?", "Open {n} unsaved images again?",
                             static_cast<long long>(copies->size()));
        config.message = Tr("UltraPaint was closed before these changes were saved:") + "\n" + list;
        config.dialogType = DialogType::Question;
        config.buttons = DialogButtons::NoButtons;
        config.width = 460;
        config.height = 190 + 20 * static_cast<int>(std::min(copies->size(), kListed + 1));
        auto dialog = UltraCanvasDialogManager::CreateDialog(config);
        dialog->AddCustomButton(Tr("Not now"), DialogResult::Cancel, DialogButtonRole::Cancel);
        dialog->AddCustomButton(Tr("Delete"), DialogResult::No, DialogButtonRole::Destructive);
        dialog->AddCustomButton(Tr("Open"), DialogResult::Yes, DialogButtonRole::Default);
        dialog->SetFollowTheme(true);
        std::weak_ptr<bool> alive = lifeToken;
        UltraCanvasDialogManager::ShowDialog(dialog, [this, alive, copies](DialogResult result) {
            if (alive.expired()) return;
            if (result == DialogResult::No) for (const auto& copy : *copies) PaintRecovery::Remove(copy.path);
            // Once this question is gone from the screen: a copy may ask for
            // its password, or not open.
            if (result == DialogResult::Yes) AfterNextDraw([this, copies]() { OpenKeptCopies(copies, 0); });
        }, window.get());
    });
}

void UltraPaintWindow::OpenKeptCopies(std::shared_ptr<std::vector<PaintRecoveryCopy>> copies, size_t index) {
    if (index >= copies->size()) return;
    const PaintRecoveryCopy copy = (*copies)[index];
    const std::string name = copy.Name();
    std::weak_ptr<bool> alive = lifeToken;
    // After a draw each time, so that no question opens over the one before.
    auto next = [this, alive, copies, index]() {
        if (!alive.expired()) AfterNextDraw([this, copies, index]() { OpenKeptCopies(copies, index + 1); });
    };
    auto show = [this, copy, name](const std::shared_ptr<UCRasterDocument>& doc) {
        AddDocumentTab(doc);
        DocumentTab& tab = *documentTabs[activeTab];
        tab.keptCopy = copy.path;
        // The number it had, unless another image has it.
        const bool taken = std::any_of(documentTabs.begin(), documentTabs.end(), [&](const auto& t) {
            return t.get() != &tab && t->untitledNumber == copy.untitledNumber;
        });
        if (tab.untitledNumber > 0 && copy.untitledNumber > 0 && !taken) tab.untitledNumber = copy.untitledNumber;
        // As good as new, unless the image goes by another name now.
        tab.changedSinceCopy = tab.untitledNumber != copy.untitledNumber;
        UpdateTabCaption(activeTab);
        UpdateTitle();
        if (!statusHint) return;
        statusHint->SetText(copy.imageChangedSince
            ? TrF("{0} has been changed since, so its unsaved version opens as a new image", name)
            : TrF("Opened {0}", name));
    };
    if (UCRasterDocument::IsPasswordProtected(copy.path)) {
        AskForFilePassword(name, [this, copy, show, next](const std::string& password, std::string& error) {
            auto doc = PaintRecovery::Open(copy, password, error);
            if (!doc) return error == UCD::kWrongPassword ? PasswordTry::Wrong : PasswordTry::Failed;
            AfterNextDraw([show, next, doc]() { show(doc); next(); });
            return PasswordTry::Opened;
        }, next);
        return;
    }
    std::string error;
    if (auto doc = PaintRecovery::Open(copy, std::string(), error)) {
        show(doc);
        next();
        return;
    }
    UltraCanvasDialogManager::ShowError(TrF("Could not open {0}", name) + "\n" + ShortError(error), Tr("Open"),
        [next](DialogResult) { next(); }, window.get());
}

int UltraPaintWindow::TabIndexOf(const UCRasterDocument* doc) const {
    for (size_t i = 0; i < documentTabs.size(); ++i)
        if (documentTabs[i]->document.get() == doc) return static_cast<int>(i);
    return -1;
}

void UltraPaintWindow::SwitchToTab(int index) {
    if (index < 0 || index >= static_cast<int>(documentTabs.size())) return;
    const bool same = index == activeTab && surface == documentTabs[index]->surface;
    if (same) return;
    // What is under way on the image being left is finished there: a text
    // being typed goes into its layer, the tool lets go of what it holds.
    CommitTextEdit();
    if (auto* t = ActiveTool()) if (surface) t->Deactivate(toolContext);
#ifdef HAS_LIBVIPS
    LiftPreview();
#endif
    toolPressed = false;
    renamingLayer = -1;
    activeTab = index;
    const auto& tab = documentTabs[index];
    surface = tab->surface;
    document = tab->document;
    toolContext.surface = surface.get();
    pointerInside = false;
    if (magnifier) magnifier->SetDocument(document);
    ShowStartPage(IsStartTab(index));
    if (!surface) {
        ScheduleAdjustHistogram();   // of no image: empty
        return;
    }
    if (auto* t = ActiveTool()) {
        t->Activate(toolContext);
        surface->SetToolCursor(t->Cursor());
        surface->SetCursorRadius(t->CursorRadius(toolContext));
        surface->SetCursorSquare(t->CursorSquare(toolContext));
    }
    if (!document) return;   // AddDocumentTab's SetDocument follows
    RebuildLayerPanel();
    RebuildToolOptions();
    UpdateUndoButtons();
    UpdateToolActions();
    UpdateTitle();
    UpdateStatus();
    UpdateMagnifierVisibility();
#ifdef HAS_LIBVIPS
    SchedulePreviewRefresh();
#endif
    surface->Refresh();
}

void UltraPaintWindow::UpdateTabCaption(int index) {
    if (!tabStrip || index < 0 || index >= static_cast<int>(documentTabs.size())) return;
    const auto& tab = documentTabs[index];
    if (!tab->document) return;
    const std::string& path = tab->document->GetFilePath();
    std::string caption;
    if (!path.empty()) caption = FileNameOf(path);
    else if (tab->untitledNumber > 1) caption = TrF("Untitled {0}", std::to_string(tab->untitledNumber));
    else caption = Tr("Untitled");
    if (tabStrip->GetTabTitle(index) != caption) tabStrip->SetTabTitle(index, caption);
    tabStrip->SetTabTooltip(index, path.empty() ? caption : path);
    const bool modified = tab->document->IsModified();
    if (tabStrip->IsTabShowMarker(index) != modified) {
        tabStrip->SetTabShowMarker(index, modified);
        tabStrip->RequestRedraw();
    }
}

void UltraPaintWindow::CloseTab(int index) {
    if (index < 0 || index >= static_cast<int>(documentTabs.size())) return;
    if (index == activeTab) CommitTextEdit();
    auto doc = documentTabs[index]->document;
    const bool modified = doc && doc->IsModified();
    // The image on show, unchanged, goes at once. Any other image is brought
    // to the front first, so the person sees what they are closing, and the
    // close waits for their yes.
    if (!doc || (!modified && index == activeTab)) { RemoveTabNow(index); return; }
    if (index != activeTab && tabStrip) tabStrip->SetActiveTab(index);   // the image the question is about
    const std::string name = tabStrip ? tabStrip->GetTabTitle(index) : std::string();
    std::weak_ptr<bool> alive = lifeToken;
    std::weak_ptr<UCRasterDocument> weakDoc = doc;
    auto removeIt = [this, alive, weakDoc]() {
        if (alive.expired()) return;
        auto d = weakDoc.lock();
        const int at = d ? TabIndexOf(d.get()) : -1;   // the tabs may have moved meanwhile
        if (at >= 0) RemoveTabNow(at);
    };
    if (!modified) {
        ConfirmDiscard(TrF("Close {0}?", name), removeIt);
        return;
    }
    // Unsaved: Save (then close, once it is saved), Don't save, or Cancel.
    AskSaveBeforeClosing(name, [this, alive, weakDoc, removeIt](SaveAnswer answer) {
        if (alive.expired()) return;
        if (answer == SaveAnswer::Discard) { removeIt(); return; }
        if (answer != SaveAnswer::Save) return;
        auto d = weakDoc.lock();
        const int at = d ? TabIndexOf(d.get()) : -1;
        if (at < 0) return;
        // Saving works on the image on show: this one, brought to the front
        // above (or back to it, should another tab have been picked since).
        if (at != activeTab && tabStrip) tabStrip->SetActiveTab(at);
        CmdSave(removeIt);   // Save As for an untitled image; a cancelled save keeps the tab
    });
}

void UltraPaintWindow::AskSaveBeforeClosing(const std::string& name, const std::function<void(SaveAnswer)>& onAnswer) {
    DialogConfig config;
    config.title = "UltraPaint";
    config.message = TrF("Save the changes to {0} before closing it?", name);
    config.dialogType = DialogType::Question;
    config.buttons = DialogButtons::NoButtons;
    config.width = 460;
    config.height = 170;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->AddCustomButton(Tr("Cancel"), DialogResult::Cancel, DialogButtonRole::Cancel);
    dialog->AddCustomButton(Tr("Don't save"), DialogResult::No, DialogButtonRole::Destructive);
    dialog->AddCustomButton(Tr("Save"), DialogResult::Yes, DialogButtonRole::Default);
    dialog->SetFollowTheme(true);
    UltraCanvasDialogManager::ShowDialog(dialog, [onAnswer](DialogResult result) {
        if (!onAnswer) return;
        if (result == DialogResult::Yes) onAnswer(SaveAnswer::Save);
        else if (result == DialogResult::No) onAnswer(SaveAnswer::Discard);
        else onAnswer(SaveAnswer::Cancel);
    }, window.get());
}

void UltraPaintWindow::ReviewUnsavedTabs(const std::function<void()>& done) {
    CommitTextEdit();
    ReviewUnsavedFrom(std::make_shared<std::vector<const UCRasterDocument*>>(), done);
}

void UltraPaintWindow::ReviewUnsavedFrom(std::shared_ptr<std::vector<const UCRasterDocument*>> letGo,
                                         const std::function<void()>& done) {
    // The first image, in the strip's order, with changes nobody has
    // answered for yet.
    int index = -1;
    for (size_t i = 0; i < documentTabs.size(); ++i) {
        const auto& d = documentTabs[i]->document;
        if (d && d->IsModified() && std::find(letGo->begin(), letGo->end(), d.get()) == letGo->end()) {
            index = static_cast<int>(i);
            break;
        }
    }
    if (index < 0) {
        // Every one answered: the ones let go of lose their mark now, so
        // closing does not ask about them again.
        for (const auto& tab : documentTabs)
            if (tab->document && std::find(letGo->begin(), letGo->end(), tab->document.get()) != letGo->end())
                tab->document->SetModified(false);
        if (done) done();
        return;
    }
    if (index != activeTab && tabStrip) tabStrip->SetActiveTab(index);   // the image the question is about
    const std::string name = tabStrip ? tabStrip->GetTabTitle(index) : std::string();
    std::weak_ptr<bool> alive = lifeToken;
    std::weak_ptr<UCRasterDocument> weakDoc = documentTabs[index]->document;
    AskSaveBeforeClosing(name, [this, alive, weakDoc, letGo, done](SaveAnswer answer) {
        if (alive.expired() || answer == SaveAnswer::Cancel) return;
        auto d = weakDoc.lock();
        if (!d) { ReviewUnsavedFrom(letGo, done); return; }   // closed meanwhile
        if (answer == SaveAnswer::Discard) {
            letGo->push_back(d.get());
            ReviewUnsavedFrom(letGo, done);
            return;
        }
        const int at = TabIndexOf(d.get());
        if (at < 0) { ReviewUnsavedFrom(letGo, done); return; }
        if (at != activeTab && tabStrip) tabStrip->SetActiveTab(at);
        // Saved, it has no changes left; a save cancelled or failed stops here.
        CmdSave([this, alive, letGo, done]() {
            if (!alive.expired()) ReviewUnsavedFrom(letGo, done);
        });
    });
}

void UltraPaintWindow::RemoveTabNow(int index) {
    if (index < 0 || index >= static_cast<int>(documentTabs.size()) || !tabStrip) return;
    auto tab = documentTabs[index];
    // The tab on show stays on show when another one closes.
    const bool onShow = index == activeTab;
    if (onShow) {
        CommitTextEdit();
        if (auto* t = ActiveTool()) if (surface) t->Deactivate(toolContext);
        // Nothing points at the closing image while the next is chosen.
        document = nullptr;
        surface = nullptr;
        toolContext.surface = nullptr;
        activeTab = -1;
        if (magnifier) magnifier->SetDocument(nullptr);
    }
    if (tab->document && tab->listener) tab->document->RemoveListener(tab->listener);
    tab->listener = 0;
    if (tab->surface) tab->surface->SetDocument(nullptr);
    ReleaseKeptCopy(*tab);
    documentTabs.erase(documentTabs.begin() + index);
    if (!onShow && activeTab > index) --activeTab;
    closingTab = true;
    tabStrip->RemoveTab(index);
    if (documentTabs.size() == 1 && IsStartTab(0)) {
        // No image is left: the start page needs no tab any more.
        documentTabs.clear();
        tabStrip->RemoveTab(0);
        activeTab = -1;
    }
    closingTab = false;
    if (documentTabs.empty()) {
        // The window stays, with the start page.
        ShowStartPage(true);
        return;
    }
    // The strip keeps its active index where it was, which after a removal
    // can name another image: it is told which one is on show.
    const int last = static_cast<int>(documentTabs.size()) - 1;
    const int target = !onShow ? activeTab : std::clamp(tabStrip->GetActiveTab(), 0, last);
    tabStrip->SetActiveTab(target);   // SwitchToTab through onTabChange
}

void UltraPaintWindow::CmdCloseTab() {
    if (activeTab >= 0) CloseTab(activeTab);
}

void UltraPaintWindow::CmdNextTab(int delta) {
    const int count = static_cast<int>(documentTabs.size());
    if (count < 2 || !tabStrip) return;
    tabStrip->SetActiveTab(((activeTab + delta) % count + count) % count);
}

void UltraPaintWindow::SetDocument(std::shared_ptr<UCRasterDocument> doc, const std::string& title) {
    (void)title;
    if (!doc) return;
    if (activeTab < 0 || activeTab >= static_cast<int>(documentTabs.size())) {
        AddDocumentTab(std::move(doc));   // comes back here with its tab
        return;
    }
    CommitTextEdit();
    auto& tab = *documentTabs[activeTab];
    if (tab.document && tab.listener) tab.document->RemoveListener(tab.listener);
    tab.listener = 0;
    tab.document = std::move(doc);
    document = tab.document;
    renamingLayer = -1;
    // The window's own listener beside the surfaces' (the editing view and
    // the magnifying glass each add theirs in SetDocument): the panels, the
    // title and the tab follow the document without chaining behind anyone's
    // slot. Every tab's document keeps its listener while it is open - a
    // background tab's caption still follows - but only the active one moves
    // the panels.
    UCRasterDocument* raw = tab.document.get();
    UCRasterDocument::Listener l;
#ifdef HAS_LIBVIPS
    // The preview of an adjustment or a filter stands in the layer itself: out
    // of it before anything is made of its pixels - turned, scaled, painted on,
    // kept for undo - and on the result afterwards.
    l.aboutToChange = [this, raw]() {
        if (raw != document.get() || !previewActive) return;
        LiftPreview();
        SchedulePreviewRefresh();
    };
#endif
    l.stateChanged = [this, raw]() {
        const int index = TabIndexOf(raw);
        UpdateTabCaption(index);
        if (index >= 0) {
            documentTabs[index]->changedSinceCopy = true;
            if (!raw->IsModified()) ReleaseKeptCopy(*documentTabs[index]);
        }
        if (raw != document.get()) return;
        UpdateUndoButtons();
        UpdateTitle();
#ifdef HAS_LIBVIPS
        // An open adjustment follows the image: a pasted layer, an undo,
        // another image altogether.
        SchedulePreviewRefresh();
#endif
    };
    l.structureChanged = [this, raw]() {
        if (const int index = TabIndexOf(raw); index >= 0) documentTabs[index]->changedSinceCopy = true;
        if (raw != document.get()) return;
        ScheduleLayerPanelRebuild();
        UpdateStatus();
        UpdateToolActions();   // a text layer has commands of its own
#ifdef HAS_LIBVIPS
        SchedulePreviewRefresh();
#endif
        ScheduleAdjustHistogram();
    };
    l.selectionChanged = [this, raw]() {
        if (raw == document.get()) UpdateToolActions();
    };
    // The Adjust panel's histogram counts what is on the picture now: a
    // stroke, a paste, the preview itself.
    l.pixelsChanged = [this, raw](const Rect2Di&) {
        if (const int index = TabIndexOf(raw); index >= 0) documentTabs[index]->changedSinceCopy = true;
        if (raw == document.get()) ScheduleAdjustHistogram();
    };
    tab.listener = tab.document->AddListener(std::move(l));
    ScheduleAdjustHistogram();
    surface->SetDocument(document);
    if (magnifier) magnifier->SetDocument(document);
    surface->ZoomToFit();
    UpdateTabCaption(activeTab);   // before the title, which shows it
    RebuildLayerPanel();
    UpdateUndoButtons();
    UpdateToolActions();
    UpdateTitle();
    UpdateStatus();
#ifdef HAS_LIBVIPS
    SchedulePreviewRefresh();
#endif
}

void UltraPaintWindow::NewImage(const UltraPaintNewImageResult& r) {
    lastNewImage = r;
    RasterPixel bg(255, 255, 255, 255);
    switch (r.background) {
        case 1: bg = RasterPixel(0, 0, 0, 255); break;
        case 2: bg = RasterPixel(0, 0, 0, 0); break;
        case 3: bg = foreground; break;
        case 4: bg = background; break;
        default: break;
    }
    // A new image always gets a tab of its own; the window's first is made
    // here too.
    AddDocumentTab(std::make_shared<UCRasterDocument>(r.width, r.height, bg));
    if (statusHint) statusHint->SetText(TrF("New {0} x {1} image", r.width, r.height));
}

void UltraPaintWindow::OpenFile(const std::string& path) {
    // Vector artwork carries no pixels and a model carries neither pixels
    // nor a view, so neither can just be opened: the import dialog asks first.
    // A password-protected document asks for its password there too.
    if (NeedsImportDialog(path) || UCRasterDocument::IsPasswordProtected(path)) {
        ImportFile(path, false);
        return;
    }
    LoadIntoWindow(path);
}

void UltraPaintWindow::AskForFilePassword(const std::string& path,
                                          const std::function<PasswordTry(const std::string& password,
                                                                          std::string& error)>& attempt,
                                          const std::function<void()>& notOpened,
                                          const std::string& note) {
    const std::string prompt = (note.empty() ? std::string() : note + "\n") +
                               TrF("Password for {0}:", FileNameOf(path));
    std::weak_ptr<bool> alive = lifeToken;
    UltraCanvasDialogManager::ShowInputDialog(prompt, TrF("Open {0}", FileNameOf(path)), std::string(), InputType::Password,
        [this, alive, path, attempt, notOpened](DialogResult r, const std::string& password) {
            if (alive.expired()) return;
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            if (r != DialogResult::OK) {
                // Cancelled: whatever waits on the answer goes on without
                // the file, once this dialog has closed.
                if (notOpened) {
                    if (app) app->PostToUIThread([alive, notOpened]() { if (!alive.expired()) notOpened(); });
                    else notOpened();
                }
                return;
            }
            // Asked again on the next turn of the loop, once the dialog that
            // answered has closed.
            auto askAgain = [this, alive, path, attempt, notOpened, app](const std::string& why) {
                if (!app) return;
                app->PostToUIThread([this, alive, path, attempt, notOpened, why]() {
                    if (!alive.expired()) AskForFilePassword(path, attempt, notOpened, why);
                });
            };
            if (password.empty()) { askAgain(Tr("Type the password.")); return; }
            std::string error;
            switch (attempt(password, error)) {
                case PasswordTry::Opened:
                    return;
                case PasswordTry::Wrong:
                    askAgain(Tr("That password is not right."));
                    return;
                case PasswordTry::Failed:
                    UltraCanvasDialogManager::ShowError(TrF("Could not open {0}", path) + "\n" + ShortError(error), Tr("Open"),
                        [alive, notOpened](DialogResult) { if (!alive.expired() && notOpened) notOpened(); },
                        window.get());
                    return;
            }
        }, window.get());
}

bool UltraPaintWindow::LoadIntoWindow(const std::string& path) {
    auto doc = std::make_shared<UCRasterDocument>();
    std::string error;
    if (!doc->LoadFromFile(path, error)) {
        UltraCanvasDialogManager::ShowError(TrF("Could not open {0}", path) + "\n" + ShortError(error), Tr("Open"), nullptr, window.get());
        return false;
    }
    ShowInTab(doc);
    if (statusHint) statusHint->SetText(TrF("Opened {0}", FileNameOf(path)));
    return true;
}

// ===========================================================================
// IMPORT: DROPPED FILES AND VECTOR ARTWORK
// ===========================================================================

void UltraPaintWindow::HandleDroppedFiles(const std::vector<std::string>& files) {
    std::vector<std::string> usable;
    for (const auto& f : files) {
        if (IsOpenablePath(f)) usable.push_back(f);
    }
    if (usable.empty()) {
        if (statusHint) {
            statusHint->SetText(files.empty() ? Tr("Nothing was dropped")
                                              : TrF("UltraPaint cannot open {0}", FileNameOf(files.front())));
        }
        return;
    }
    const std::string first = usable.front();
    ImportFile(first, true, std::vector<std::string>(usable.begin() + 1, usable.end()));
}

void UltraPaintWindow::ImportModel(const std::string& path, bool fromDrop,
                                   const std::vector<std::string>& alsoFiles) {
    // A model needs a view before it needs a size, so it gets the framework's
    // 3D import dialog: the media viewer with its top bars off, which is the
    // same 3D pane the file manager and the viewer use, plus the bitmap size
    // and the background. Whatever the user orbits to is what gets rendered.
    std::vector<ModelViewAction> actions;
    if (fromDrop && document && document->IsValid()) {
        actions.push_back(ModelViewAction{"merge", Tr("Merge image"), false});
        actions.push_back(ModelViewAction{"tab", Tr("Open in new tab"), true});
    } else {
        actions.push_back(ModelViewAction{"open", Tr("Open"), true});
    }

    ShowModelViewDialog(path, actions, window.get(),
                        [this, path, alsoFiles](UltraCanvasModelViewDialog& dialog,
                                                const ModelViewResult& view) {
        // Render from the mesh the dialog's viewer already holds — asking it
        // rather than the path keeps a big model from being parsed twice.
        std::string error;
        std::shared_ptr<UCRasterLayer> layer = dialog.Rasterize(error);
        if (!layer) {
            UltraCanvasDialogManager::ShowError(TrF("Could not render {0}", path) + "\n" + ShortError(error),
                                                Tr("Import"), nullptr, window.get());
            return;
        }

        auto incoming = std::make_shared<UCRasterDocument>(layer->GetWidth(), layer->GetHeight(),
                                                           view.background);
        incoming->GetLayer(0)->CopyFrom(*layer, 0, 0);
        incoming->SetLayerName(0, layer->name);
        incoming->InvalidateComposite();
        incoming->ClearHistory();
        // A rendered view is an unsaved image: it has no file of its own, so
        // Save asks where to put it rather than writing pixels over the model.
        incoming->SetModified(true);

        UltraPaintImportResult result;
        if (view.actionId == "merge")       result.action = UltraPaintImportResult::Action::Merge;
        else if (view.actionId == "tab")    result.action = UltraPaintImportResult::Action::NewTab;
        else                                result.action = UltraPaintImportResult::Action::Open;
        ApplyImport(path, result, incoming);

        // The rest of a multi-file drop follow the same answer; each is read
        // on its own terms (a model at its default view, a drawing at its
        // natural size).
        UltraPaintImportResult forTheRest = result;
        forTheRest.width = 0;
        forTheRest.height = 0;
        forTheRest.page = 0;
        AfterNextDraw([this, alsoFiles, forTheRest]() {
            ApplyImports(alsoFiles, forTheRest, std::make_shared<DropPasswords>());
        });
    });
}

void UltraPaintWindow::ImportFile(const std::string& path, bool fromDrop,
                                  const std::vector<std::string>& alsoFiles,
                                  std::shared_ptr<UCRasterDocument> preloaded,
                                  const std::string& password) {
    if (!preloaded && UCRasterDocument::IsPasswordProtected(path)) {
        // Its password first; it comes back here opened.
        AskForFilePassword(path, [this, path, fromDrop, alsoFiles](const std::string& given, std::string& error) {
            auto doc = std::make_shared<UCRasterDocument>();
            if (!doc->LoadUCD(path, error, given))
                return error == UCD::kWrongPassword ? PasswordTry::Wrong : PasswordTry::Failed;
            ImportFile(path, fromDrop, alsoFiles, doc, given);
            return PasswordTry::Opened;
        });
        return;
    }
    if (IsModelPath(path)) {
        ImportModel(path, fromDrop, alsoFiles);
        return;
    }

    UltraPaintImportRequest request;
    request.path = path;
    request.extraFiles = alsoFiles.size();
    request.offerMerge = fromDrop && document && document->IsValid();
    if (document) {
        request.canvasWidth = document->GetWidth();
        request.canvasHeight = document->GetHeight();
    }

    // The file has to be measured before the dialog can show a size: vector
    // artwork reports its natural size without rendering, and a bitmap is
    // decoded here so the dialog can say how big it is (and so merging it
    // does not decode it a second time).
    if (preloaded) {
        request.naturalWidth = preloaded->GetWidth();
        request.naturalHeight = preloaded->GetHeight();
        if (!fromDrop) {
            ShowInTab(preloaded);
            if (statusHint) statusHint->SetText(TrF("Opened {0} (password-protected)", FileNameOf(path)));
            return;
        }
    } else if (IsVectorPath(path)) {
        const VectorSourceInfo info = InspectVectorFile(path, password);
        if (!info.ok && info.passwordRequired && password.empty()) {
            // A password-protected PDF: its password first - it is what
            // measures the page as well as what draws it - and back here
            // with it.
            AskForFilePassword(path, [this, path, fromDrop, alsoFiles](const std::string& given, std::string& error) {
                const VectorSourceInfo withIt = InspectVectorFile(path, given);
                if (withIt.passwordWrong) return PasswordTry::Wrong;
                if (!withIt.ok) { error = withIt.error; return PasswordTry::Failed; }
                ImportFile(path, fromDrop, alsoFiles, nullptr, given);
                return PasswordTry::Opened;
            });
            return;
        }
        if (!info.ok) {
            UltraCanvasDialogManager::ShowError(TrF("Could not read {0}", path) + "\n" + ShortError(info.error),
                                                Tr("Open"), nullptr, window.get());
            return;
        }
        request.vector = true;
        request.naturalWidth = info.naturalWidth;
        request.naturalHeight = info.naturalHeight;
        request.pageCount = info.pageCount;
        request.provider = info.provider;
    } else {
        preloaded = std::make_shared<UCRasterDocument>();
        std::string error;
        if (!preloaded->LoadFromFile(path, error)) {
            UltraCanvasDialogManager::ShowError(TrF("Could not open {0}", path) + "\n" + ShortError(error),
                                                Tr("Open"), nullptr, window.get());
            return;
        }
        request.naturalWidth = preloaded->GetWidth();
        request.naturalHeight = preloaded->GetHeight();
        if (!fromDrop) {
            // Opening a bitmap from the File menu asks nothing.
            ShowInTab(preloaded);
            if (statusHint) statusHint->SetText(TrF("Opened {0}", FileNameOf(path)));
            return;
        }
    }

    // The password given for this file, held for the drop (the rest try it
    // first) in a secure buffer rather than in the dialog's callback.
    auto remembered = std::make_shared<DropPasswords>();
    if (!password.empty()) remembered->Remember(password);
    auto dialog = std::make_shared<UltraPaintImportDialog>(request);
    dialog->onAccept = [this, path, alsoFiles, preloaded, remembered](const UltraPaintImportResult& result) {
        if (result.action == UltraPaintImportResult::Action::Cancel) { remembered->Forget(); return; }
        // The rest of a multi-file drop take the same action, but the size the
        // dialog settled on belongs to the file it was shown for: the others
        // come in at their own natural size.
        UltraPaintImportResult forTheRest = result;
        forTheRest.width = 0;
        forTheRest.height = 0;
        forTheRest.page = 0;
        // Once this dialog has closed and the first file is on show: the
        // rest may ask for passwords.
        auto rest = [this, alsoFiles, forTheRest, remembered]() {
            AfterNextDraw([this, alsoFiles, forTheRest, remembered]() { ApplyImports(alsoFiles, forTheRest, remembered); });
        };
        if (preloaded) {
            ApplyImport(path, result, preloaded);
            rest();
            return;
        }
        // Read now (a PDF is rasterized at the size chosen) with the password
        // given for it - or, when the session locked while this dialog was up
        // and it was forgotten, with its password asked for again.
        LoadDocumentAsking(path, result,
            [this, path, result, rest](std::shared_ptr<UCRasterDocument> incoming) {
                ApplyLoaded(path, result, incoming);
                rest();
            },
            rest, remembered);
    };
    // A drop answers a gesture made on this window, so the question belongs
    // over it rather than wherever the window manager would drop it.
    ShowDialog(dialog);
}

void UltraPaintWindow::ApplyImport(const std::string& path, const UltraPaintImportResult& result,
                                   std::shared_ptr<UCRasterDocument> preloaded) {
    if (result.action == UltraPaintImportResult::Action::Cancel) return;

    auto incoming = preloaded ? preloaded : LoadDocument(path, result);
    if (incoming) ApplyLoaded(path, result, incoming);
}

UltraPaintWindow::DropPasswords::~DropPasswords() {
    Forget();
}

void UltraPaintWindow::DropPasswords::Forget() {
    values.clear();
    if (lockListener) {
        RemoveSessionLockListener(lockListener);
        lockListener = 0;
    }
}

void UltraPaintWindow::DropPasswords::Remember(const std::string& password) {
    if (password.empty()) return;
    // Listened for only while a password is held; removed by Forget, which
    // the destructor runs, so `this` never outlives it.
    if (!lockListener) {
        lockListener = AddSessionLockListener([this](bool locked) { if (locked) Forget(); });
    }
    values.erase(std::remove_if(values.begin(), values.end(),
                                [&password](const std::shared_ptr<UltraCryptSecureBuffer>& held) {
                                    return held && held->GetSize() == password.size() &&
                                           std::memcmp(held->Data(), password.data(), password.size()) == 0;
                                }),
                 values.end());
    values.insert(values.begin(), std::make_shared<UltraCryptSecureBuffer>(password.data(), password.size()));
    if (values.size() > kMax) values.resize(kMax);
}

std::vector<std::string> UltraPaintWindow::DropPasswords::All() const {
    std::vector<std::string> out;
    for (const auto& held : values) {
        if (held && !held->IsEmpty())
            out.emplace_back(reinterpret_cast<const char*>(held->Data()), held->GetSize());
    }
    return out;
}

std::string UltraPaintWindow::DropPasswords::Newest() const {
    const std::vector<std::string> all = All();
    return all.empty() ? std::string() : all.front();
}

void UltraPaintWindow::ApplyImports(std::vector<std::string> files, const UltraPaintImportResult& result,
                                   std::shared_ptr<DropPasswords> remembered) {
    if (files.empty() || result.action == UltraPaintImportResult::Action::Cancel) {
        // The drop is done: its password is not kept past it.
        if (remembered) remembered->Forget();
        return;
    }
    const std::string path = files.front();
    files.erase(files.begin());
    // One at a time: a protected file's question has to be answered before
    // the next file is read, or the questions would pile up on each other;
    // and the next one comes once this one is on show.
    auto next = [this, files, result, remembered]() {
        if (files.empty()) { if (remembered) remembered->Forget(); return; }
        AfterNextDraw([this, files, result, remembered]() { ApplyImports(files, result, remembered); });
    };
    LoadDocumentAsking(path, result,
        [this, path, result, next](std::shared_ptr<UCRasterDocument> incoming) {
            ApplyLoaded(path, result, incoming);
            next();
        },
        next, remembered);
}

void UltraPaintWindow::AfterNextDraw(std::function<void()> task) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { task(); return; }
    std::weak_ptr<bool> alive = lifeToken;
    app->PostToUIThread([app, alive, task]() {
        if (alive.expired()) return;
        app->PostToUIThread([alive, task]() { if (!alive.expired()) task(); });
    });
}

void UltraPaintWindow::ApplyLoaded(const std::string& path, const UltraPaintImportResult& result,
                                   const std::shared_ptr<UCRasterDocument>& incoming) {
    if (!incoming) return;
    switch (result.action) {
        case UltraPaintImportResult::Action::Merge:
            MergeDocument(incoming, path, result.scaleToFit);
            break;
        case UltraPaintImportResult::Action::NewTab:
            AddDocumentTab(incoming);
            if (statusHint) statusHint->SetText(TrF("Opened {0}", FileNameOf(path)));
            break;
        case UltraPaintImportResult::Action::Open:
            ShowInTab(incoming);
            if (statusHint) statusHint->SetText(TrF("Opened {0}", FileNameOf(path)));
            break;
        default:
            break;
    }
}

std::shared_ptr<UCRasterDocument> UltraPaintWindow::LoadDocument(const std::string& path,
                                                                 const UltraPaintImportResult& result) {
    if (IsModelPath(path)) {
        // Reached for the other files of a multi-file drop: nobody framed
        // these, so they come in at the viewer's opening view.
        ModelRasterOptions options;
        if (result.width > 0) options.width = result.width;
        if (result.height > 0) options.height = result.height;
        std::string error;
        auto layer = RasterizeModelFile(path, options, error);
        if (!layer) {
            UltraCanvasDialogManager::ShowError(TrF("Could not render {0}", path) + "\n" + ShortError(error),
                                                Tr("Import"), nullptr, window.get());
            return nullptr;
        }
        auto doc = std::make_shared<UCRasterDocument>(layer->GetWidth(), layer->GetHeight(),
                                                      RasterPixel(0, 0, 0, 0));
        doc->GetLayer(0)->CopyFrom(*layer, 0, 0);
        doc->SetLayerName(0, layer->name);
        doc->InvalidateComposite();
        doc->ClearHistory();
        doc->SetModified(true);
        return doc;
    }

    if (IsVectorPath(path)) {
        VectorRasterOptions options;
        options.width = std::max(0, result.width);
        options.height = std::max(0, result.height);
        options.page = std::max(0, result.page);
        options.password = result.password;
        std::string error;
        auto layer = RasterizeVectorFile(path, options, error);
        if (!layer) {
            UltraCanvasDialogManager::ShowError(TrF("Could not rasterize {0}", path) + "\n" + ShortError(error),
                                                Tr("Open"), nullptr, window.get());
            return nullptr;
        }
        // A rasterized drawing starts as an unsaved image: writing it back to
        // the .svg it came from would throw the vector data away, so it keeps
        // no file path and Save asks where to put it.
        auto doc = std::make_shared<UCRasterDocument>(layer->GetWidth(), layer->GetHeight(),
                                                      RasterPixel(0, 0, 0, 0));
        doc->GetLayer(0)->CopyFrom(*layer, 0, 0);
        doc->SetLayerName(0, layer->name);
        doc->InvalidateComposite();
        doc->ClearHistory();
        doc->SetModified(true);
        return doc;
    }

    auto doc = std::make_shared<UCRasterDocument>();
    std::string error;
    if (!doc->LoadFromFile(path, error)) {
        UltraCanvasDialogManager::ShowError(TrF("Could not open {0}", path) + "\n" + ShortError(error),
                                            Tr("Open"), nullptr, window.get());
        return nullptr;
    }
    return doc;
}

void UltraPaintWindow::LoadDocumentAsking(const std::string& path, const UltraPaintImportResult& result,
                                          const std::function<void(std::shared_ptr<UCRasterDocument>)>& loaded,
                                          const std::function<void()>& notLoaded,
                                          std::shared_ptr<DropPasswords> remembered) {
    const bool protectedUCD = UCRasterDocument::IsPasswordProtected(path);
    const bool protectedPDF = !protectedUCD && result.password.empty() && IsVectorPath(path) &&
                              InspectVectorFile(path).passwordRequired;
    if (!protectedUCD && !protectedPDF) {
        if (auto doc = LoadDocument(path, result)) { if (loaded) loaded(doc); }
        else if (notLoaded) notLoaded();
        return;
    }
    // The passwords given for files before this one in the same drop, tried
    // first and without a word - the one that last opened a file first:
    // files dropped together often share one, or a few.
    std::string note;
    if (remembered && !remembered->Empty()) {
        const std::vector<std::string> before = remembered->All();
        for (const std::string& candidate : before) {
            if (protectedUCD) {
                auto doc = std::make_shared<UCRasterDocument>();
                std::string ignored;
                if (doc->LoadUCD(path, ignored, candidate)) {
                    remembered->Remember(candidate);   // the next file tries it first
                    if (loaded) loaded(doc);
                    return;
                }
            } else if (InspectVectorFile(path, candidate).ok) {
                remembered->Remember(candidate);
                UltraPaintImportResult withPassword = result;
                withPassword.password = candidate;
                if (auto doc = LoadDocument(path, withPassword)) { if (loaded) loaded(doc); }
                else if (notLoaded) notLoaded();
                return;
            }
        }
        // One password has a sentence of its own; TrN's forms all carry the count
        note = before.size() == 1
                   ? Tr("The password given before does not open this one.")
                   : TrN("None of the {n} password given before opens this one.",
                         "None of the {n} passwords given before opens this one.",
                         static_cast<long long>(before.size()));
    }
    // Its password first. The answer is tried in the question's own
    // callback; the document comes back on the next turn of the loop, once
    // the question has closed - so whatever `loaded` asks next (the next
    // file's password, a confirmation) is not asked over it.
    std::weak_ptr<bool> alive = lifeToken;
    AskForFilePassword(path,
        [this, alive, path, result, protectedUCD, loaded, notLoaded, remembered](const std::string& given,
                                                                                  std::string& error) {
            std::shared_ptr<UCRasterDocument> opened;
            if (protectedUCD) {
                opened = std::make_shared<UCRasterDocument>();
                if (!opened->LoadUCD(path, error, given))
                    return error == UCD::kWrongPassword ? PasswordTry::Wrong : PasswordTry::Failed;
            } else {
                const VectorSourceInfo info = InspectVectorFile(path, given);
                if (info.passwordWrong) return PasswordTry::Wrong;
                if (!info.ok) { error = info.error; return PasswordTry::Failed; }
            }
            // The next protected file of the drop tries this one first.
            if (remembered) remembered->Remember(given);
            UltraPaintImportResult withPassword = result;
            withPassword.password = given;
            auto finish = [this, alive, path, withPassword, opened, loaded, notLoaded]() {
                if (alive.expired()) return;
                // A PDF is rasterized with it now (LoadDocument says why if not).
                auto doc = opened ? opened : LoadDocument(path, withPassword);
                if (doc) { if (loaded) loaded(doc); }
                else if (notLoaded) notLoaded();
            };
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(finish);
            else finish();
            return PasswordTry::Opened;
        },
        notLoaded, note);
}

void UltraPaintWindow::MergeDocument(const std::shared_ptr<UCRasterDocument>& incoming,
                                     const std::string& path, bool scaleToFit) {
    if (!document || !incoming || !incoming->IsValid()) return;
    auto image = incoming->Flatten();
    if (!image || !image->IsValid()) return;

    const int canvasW = document->GetWidth(), canvasH = document->GetHeight();
    if (scaleToFit && (image->GetWidth() > canvasW || image->GetHeight() > canvasH)) {
        const double k = std::min(static_cast<double>(canvasW) / image->GetWidth(),
                                  static_cast<double>(canvasH) / image->GetHeight());
        image = ScaleLayerTo(*image, std::max(1, static_cast<int>(std::lround(image->GetWidth() * k))),
                                     std::max(1, static_cast<int>(std::lround(image->GetHeight() * k))));
    }

    auto layer = std::make_shared<UCRasterLayer>(canvasW, canvasH, FileNameOf(path));
    layer->CopyFrom(*image, (canvasW - image->GetWidth()) / 2, (canvasH - image->GetHeight()) / 2);
    document->AddLayer(layer);
    SelectTool(PaintToolId::Move);
    if (statusHint) {
        const bool cropped = image->GetWidth() > canvasW || image->GetHeight() > canvasH;
        statusHint->SetText(cropped ? TrF("Merged {0} as a new layer (cropped to the canvas)", FileNameOf(path))
                                    : TrF("Merged {0} as a new layer", FileNameOf(path)));
    }
}

void UltraPaintWindow::ShowDialog(const std::shared_ptr<UltraCanvasWindow>& dialog) {
    if (!dialog) return;
    dialog->Create();
    if (window) {
        // Transient: the desktop then knows this window belongs to the editor,
        // keeps it above it, and moves it with it. Without that a dialog is
        // just another application window — the window manager is free to put
        // it behind the editor or to maximise it over the image, and either
        // way the user sees nothing happen.
        dialog->SetTransientParent(window.get());
        dialog->CenterOnParent(window.get());
    }
    dialog->Show();
}

bool UltraPaintWindow::SaveToPath(const std::string& path, const FileSaveImageSize& size) {
    if (!document) return false;
    // What is seen is what is written: adjustments the Adjust panel shows on
    // the picture become part of it first, as one step to undo - the file
    // would hold them either way, and the picture must not differ from it.
    if (adjustPreviewing) ApplyAdjustments();
#ifdef HAS_LIBVIPS
    // A filter's window still open has not been answered: what it shows is not
    // in the picture, nor in the file.
    LiftPreview();
    SchedulePreviewRefresh();
#endif
    std::string error;
    // Another size than the picture's: the image writer's options at that
    // size (and the format's save settings). Without one, SaveToFile takes
    // the settings itself.
    UCImageSave::ImageExportOptions options;
    const bool resized = !size.IsOriginal() && !UCRasterDocument::IsProjectFile(path) &&
                         UltraCanvasFileLoader::GetImageExportOptions(path, size, options);
    if (!document->SaveToFile(path, error, resized ? &options : nullptr)) {
        UltraCanvasDialogManager::ShowError(TrF("Could not save {0}", path) + "\n" + ShortError(error), Tr("Save"), nullptr, window.get());
        return false;
    }
    UpdateTitle();
    if (statusHint) {
        const bool protectedFile = document->HasUCDPassword() && UCRasterDocument::IsUCDFile(path);
        statusHint->SetText(resized ? TrF("Saved {0} at {1} x {2} px", FileNameOf(path), size.width, size.height)
                            : protectedFile ? TrF("Saved {0} (password-protected)", FileNameOf(path))
                                            : TrF("Saved {0}", FileNameOf(path)));
    }
    return true;
}

void UltraPaintWindow::ConfirmDiscard(const std::string& question, const std::function<void()>& proceed) {
    UltraCanvasDialogManager::ShowConfirmation(question, "UltraPaint", [proceed](bool yes) { if (yes) proceed(); }, window.get());
}

void UltraPaintWindow::UpdateTitle() {
    if (!window) return;
    // The active tab's caption ("Untitled 2" before it has a file), brought
    // up to date first: a Save As names the file.
    UpdateTabCaption(activeTab);
    std::string t = (tabStrip && activeTab >= 0) ? tabStrip->GetTabTitle(activeTab) : std::string();
    if (t.empty()) t = document ? FileNameOf(document->GetFilePath()) : Tr("Untitled");
    if (t.empty()) t = Tr("Untitled");
    if (document && document->IsModified()) t = "*" + t;
    window->SetWindowTitle(t + " - UltraPaint " ULTRAPAINT_VERSION);
}

void UltraPaintWindow::UpdateStatus() {
    if (!document || !statusPos) return;
    char buf[96];
    if (pointerInside) std::snprintf(buf, sizeof(buf), "%d, %d", static_cast<int>(std::floor(pointerX)), static_cast<int>(std::floor(pointerY)));
    else std::snprintf(buf, sizeof(buf), "--, --");
    statusPos->SetText(buf);
    std::snprintf(buf, sizeof(buf), "%.0f %%", surface->GetZoom() * 100.0);
    statusZoom->SetText(buf);
    statusSize->SetText(TrF("{0} x {1} px, {2}", document->GetWidth(), document->GetHeight(),
                            TrN("{n} layer", "{n} layers", document->GetLayerCount())));
}

void UltraPaintWindow::UpdateUndoButtons() {
    if (!document) return;
    if (undoButton) {
        undoButton->SetDisabled(!document->CanUndo());
        undoButton->SetTooltip(document->CanUndo() ? TrF("Undo {0} (Ctrl+Z)", document->GetUndoLabel()) : Tr("Undo (Ctrl+Z)"));
    }
    if (redoButton) {
        redoButton->SetDisabled(!document->CanRedo());
        redoButton->SetTooltip(document->CanRedo() ? TrF("Redo {0} (Ctrl+Y)", document->GetRedoLabel()) : Tr("Redo (Ctrl+Y)"));
    }
}

// ===========================================================================
// TOOLS
// ===========================================================================

PaintTool* UltraPaintWindow::ActiveTool() const {
    for (const auto& t : tools) if (t->id == activeTool) return t.get();
    return nullptr;
}

void UltraPaintWindow::SelectTool(PaintToolId id) {
    if (id != PaintToolId::Text) CommitTextEdit();
    ShowTextBar(id == PaintToolId::Text);
    if (auto* old = ActiveTool()) { if (old->id != id && surface) old->Deactivate(toolContext); }
    activeTool = id;
    PaintTool* t = ActiveTool();
    // The slot of the tool's group shows it (on an adaptive toolbar) and is
    // pressed; every other slot is let go - however the tool was picked:
    // in the palette, by its shortcut key or by a command (Paste picks Move).
    for (const auto& slot : toolSlots) {
        const bool on = slot->SetCurrentItem(ToolItemId(id));
        if (slot->IsPressed() != on) slot->SetPressed(on);
    }
    if (!t) return;
    if (statusHint) statusHint->SetText(t->name + ": " + t->hint);
    RebuildToolOptions();
    RebuildToolActions();
    if (!surface) return;   // the start page: SwitchToTab activates it on the first image
    t->Activate(toolContext);
    surface->SetToolCursor(t->Cursor());
    surface->SetCursorRadius(t->CursorRadius(toolContext));
    surface->SetCursorSquare(t->CursorSquare(toolContext));
    UpdateMagnifierVisibility();
    surface->Refresh();
}

// ===========================================================================
// THE MOUSE POINTER MAGNIFICATION GLASS
// ===========================================================================

namespace {
    // How far the glass keeps from the canvas's edges, and how near the
    // pointer may come before it moves to another corner.
    constexpr float kMagnifierMargin = 12.0f;
    constexpr float kMagnifierAvoidDistance = 48.0f;
}

void UltraPaintWindow::BuildMagnifier() {
    // The frame is the glass's border; it lies over the canvas, out of the
    // body's flex flow, above the surface, and takes no pointer - the
    // surface under it gets every event, so a drag can pass beneath it.
    magnifierFrame = std::make_shared<UltraCanvasContainer>("up-magnifier-frame");
    magnifierFrame->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    magnifierFrame->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
    if (!magnifierFrame->layoutItem.position) magnifierFrame->layoutItem.position = CSSLayout::Position();
    magnifierFrame->SetZIndex(OverlayZOrder::Overlays);
    magnifierFrame->SetBackgroundColor(Color(40, 40, 44, 255));
    magnifierFrame->SetBorderLeft(1, Color(255, 255, 255, 200));
    magnifierFrame->SetBorderRight(1, Color(255, 255, 255, 200));
    magnifierFrame->SetBorderTop(1, Color(255, 255, 255, 200));
    magnifierFrame->SetBorderBottom(1, Color(255, 255, 255, 200));
    magnifierFrame->SetPadding(1);
    magnifierFrame->SetInteractive(false);
    magnifierFrame->SetVisible(false);

    magnifier = CreatePaintSurface("up-magnifier");
    magnifier->SetLoupeMode(true);
    magnifier->SetCanvasColor(Color(40, 40, 44, 255));
    magnifier->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // The rubber band of the tool, magnified along with the pixels.
    magnifier->onDrawOverlay = [this](IRenderContext* ctx, const PaintViewTransform& v) {
        if (auto* t = ActiveTool()) t->DrawOverlay(toolContext, ctx, v);
    };
    magnifierFrame->AddChild(magnifier);
    tabPages->AddChild(magnifierFrame);
    ApplySettings();
}

void UltraPaintWindow::RememberColourPicker() {
    settings.pickerDesign = colorPicker->GetWheelStyle();
    settings.pickerChannelsOpen = colorPicker->GetSlidersExpanded();
    // The other editors' copies too: whichever saves its settings next (its
    // settings window) writes the picker as it was left last, not as it was
    // when that editor opened. Their pickers stay as they are.
    for (const auto& editor : OpenWindows()) {
        editor->settings.pickerDesign = settings.pickerDesign;
        editor->settings.pickerChannelsOpen = settings.pickerChannelsOpen;
    }
    settings.SavePicker();
}

void UltraPaintWindow::RememberAdjustSections() {
    if (!adjustPanel) return;
    settings.adjustSections = adjustPanel->OpenSections();
    // As the picker: the other editors' copies too, so whichever saves its
    // settings next does not write back the sections it opened with. Their
    // panels stay as they are.
    for (const auto& editor : OpenWindows()) editor->settings.adjustSections = settings.adjustSections;
    settings.SaveAdjustSections();
}

void UltraPaintWindow::RememberPalettes() {
    settings.palettes = UltraCanvasColorPaletteManager::SerializePalettes(palettes->GetPalettes());
    settings.userPalettes = UltraCanvasColorPaletteManager::SerializePalettes(palettes->GetUserPalettes());
    // As the picker: the other editors' copies too, so whichever saves its
    // settings next does not write back the rows it opened with.
    for (const auto& editor : OpenWindows()) {
        editor->settings.palettes = settings.palettes;
        editor->settings.userPalettes = settings.userPalettes;
    }
    settings.SavePalettes();
}

void UltraPaintWindow::ApplySettings() {
    for (const auto& slot : toolSlots) slot->SetSlotShowsLastPicked(settings.paletteAdaptive);
    StyleTabStrip();
    if (!magnifierFrame) return;
    const float size = static_cast<float>(std::clamp(settings.magnifierSize,
            UltraPaintSettings::kMinMagnifierSize, UltraPaintSettings::kMaxMagnifierSize));
    magnifierFrame->size.width  = CSSLayout::Dimension::Px(size);
    magnifierFrame->size.height = CSSLayout::Dimension::Px(size);
    PlaceMagnifier(magnifierCorner);
    UpdateMagnifierVisibility();
    if (magnifier && magnifier->IsVisible() && pointerInside && surface)
        AimMagnifier(pointerX, pointerY);
}

// Settings > Display > Tab style, in the colours of the look in force.
void UltraPaintWindow::StyleTabStrip() {
    if (tabStrip) ApplyTabDesign(*tabStrip, settings.tabDesign);
}

void UltraPaintWindow::AimMagnifier(double imageX, double imageY) {
    if (!magnifier || !surface) return;
    magnifier->SetLoupeView(surface->GetZoom() * settings.magnifierFactor,
                            std::floor(imageX) + 0.5, std::floor(imageY) + 0.5);
}

void UltraPaintWindow::UpdateMagnifierVisibility() {
    if (!magnifierFrame) return;
    PaintTool* t = ActiveTool();
    const bool show = settings.magnifierEnabled && t && t->WantsMagnifier() && document && surface;
    if (show == magnifierFrame->IsVisible()) return;
    magnifierFrame->SetVisible(show);
    if (show) {
        // Until the pointer moves, the glass shows the middle of the image,
        // or the last place the pointer was.
        const double ix = pointerInside ? pointerX : document->GetWidth() * 0.5;
        const double iy = pointerInside ? pointerY : document->GetHeight() * 0.5;
        AimMagnifier(ix, iy);
        PlaceMagnifier(magnifierCorner);
    }
    tabPages->RequestRedraw();
}

Rect2Df UltraPaintWindow::MagnifierRectForCorner(int corner) const {
    const Rect2Df s = surface->GetBounds();   // in the tab pages, where the frame lives
    const float size = static_cast<float>(std::clamp(settings.magnifierSize,
            UltraPaintSettings::kMinMagnifierSize, UltraPaintSettings::kMaxMagnifierSize));
    const float x = (corner % 2 == 0) ? s.x + kMagnifierMargin : s.x + s.width - size - kMagnifierMargin;
    const float y = (corner < 2) ? s.y + kMagnifierMargin : s.y + s.height - size - kMagnifierMargin;
    return Rect2Df(x, y, size, size);
}

void UltraPaintWindow::PlaceMagnifier(int corner) {
    if (!magnifierFrame || !surface) return;
    magnifierCorner = std::clamp(corner, 0, 3);
    const Rect2Df r = MagnifierRectForCorner(magnifierCorner);
    magnifierFrame->layoutItem.position->left = CSSLayout::Dimension::Px(r.x);
    magnifierFrame->layoutItem.position->top  = CSSLayout::Dimension::Px(r.y);
    magnifierFrame->InvalidateLayout();
    tabPages->RequestRedraw();
}

void UltraPaintWindow::UpdateMagnifier(double imageX, double imageY, const Point2Di& view) {
    if (!magnifier || !magnifierFrame || !magnifierFrame->IsVisible() || !surface) return;
    AimMagnifier(imageX, imageY);

    // The canvas may have been resized since the glass was placed (the window
    // or a panel): its corner is where it was placed in, not where it is.
    {
        const Rect2Df want = MagnifierRectForCorner(magnifierCorner);
        const Rect2Df have = magnifierFrame->GetBounds();
        if (std::fabs(want.x - have.x) > 0.5f || std::fabs(want.y - have.y) > 0.5f) PlaceMagnifier(magnifierCorner);
    }

    // Keep out of the pointer's way: when it comes within reach of the
    // glass, move to the corner farthest from it.
    const Rect2Df s = surface->GetBounds();
    const Point2Df p(s.x + static_cast<float>(view.x), s.y + static_cast<float>(view.y));
    auto distance = [&p](const Rect2Df& r) {
        const float dx = std::max({r.x - p.x, 0.0f, p.x - (r.x + r.width)});
        const float dy = std::max({r.y - p.y, 0.0f, p.y - (r.y + r.height)});
        return std::sqrt(dx * dx + dy * dy);
    };
    if (distance(MagnifierRectForCorner(magnifierCorner)) >= kMagnifierAvoidDistance) return;
    int best = magnifierCorner;
    float bestDistance = -1.0f;
    for (int c = 0; c < 4; ++c) {
        const float d = distance(MagnifierRectForCorner(c));
        if (d > bestDistance) { bestDistance = d; best = c; }
    }
    if (best != magnifierCorner) PlaceMagnifier(best);
}

void UltraPaintWindow::RebuildToolOptions() {
    if (!optionsPanel) return;
    optionsPanel->ClearChildren();
    PaintTool* t = ActiveTool();
    if (!t) return;
    optionsPanel->SetTitle(t->name);
    t->BuildOptions(toolContext, *optionsPanel, [this]() {
        if (auto* a = ActiveTool(); a && surface) {
            surface->SetCursorRadius(a->CursorRadius(toolContext));
            surface->SetCursorSquare(a->CursorSquare(toolContext));
        }
    });
    // Zoom and Pan have nothing to set: say so rather than show an empty card.
    if (optionsPanel->GetChildren().empty())
        PaintOptionWidgets::AddCaption(*optionsPanel, "up-options-none", Tr("No options for this tool"));
    rightPanel->RequestRedraw();
}

void UltraPaintWindow::ScheduleLayerPanelRebuild() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { RebuildLayerPanel(); return; }
    if (layerPanelRebuildPending) return;
    layerPanelRebuildPending = true;
    std::weak_ptr<bool> alive = lifeToken;
    app->PostToUIThread([this, alive]() {
        if (alive.expired()) return;
        layerPanelRebuildPending = false;
        RebuildLayerPanel();
    });
}

void UltraPaintWindow::StartLayerRename(int index) {
    if (!document || !document->GetLayer(index)) return;
    document->SetActiveLayerIndex(index);
    renamingLayer = index;
    // From the name button's own double-click: the rebuild that swaps the
    // button for the field runs once that click has been handled.
    ScheduleLayerPanelRebuild();
}

void UltraPaintWindow::FinishLayerRename(bool keep, const std::string& name) {
    const int index = renamingLayer;
    if (index < 0) return;
    // First: the rebuild below removes the field, and its focus loss then
    // finds no rename to finish again.
    renamingLayer = -1;
    const std::string trimmed = Trim(name);
    if (keep && document && document->GetLayer(index) && !trimmed.empty())
        document->SetLayerName(index, trimmed);   // undoable, as "Rename Layer"
    ScheduleLayerPanelRebuild();   // the name button back, also when nothing changed
}

void UltraPaintWindow::RebuildLayerPanel() {
    if (!layerRows || !document) return;
    layerRows->ClearChildren();
    const int n = document->GetLayerCount();
    const int active = document->GetActiveLayerIndex();
    if (renamingLayer >= n) renamingLayer = -1;   // the layer went (undo, delete)
    std::shared_ptr<UltraCanvasTextInput> renameField;
    // top of the stack first
    for (int i = n - 1; i >= 0; --i) {
        auto layer = document->GetLayer(i);
        if (!layer) continue;
        auto row = std::make_shared<UltraCanvasContainer>("up-lrow-" + std::to_string(i), 0, 0, 0, 26);
        row->layout.SetFlexRow().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        auto vis = std::make_shared<UltraCanvasCheckbox>("up-lvis-" + std::to_string(i), 0, 0, 24, 24, "");
        vis->SetChecked(layer->visible);
        vis->SetTooltip(Tr("Visible"));
        vis->onStateChanged = [this, i](CheckedState, CheckedState s) { document->SetLayerVisible(i, s == CheckedState::Checked); };
        vis->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->AddChild(vis);
        if (i == renamingLayer) {
            auto field = CreateTextInput("up-lname-" + std::to_string(i), 0, 0, 0, 24);
            TextInputStyle ts = field->GetStyle();
            ts.fontStyle.fontSize = 11.0f;
            field->SetStyle(ts);
            field->SetShowValidationState(false);   // a name, not a form
            field->SetText(layer->name);
            field->onEnterPressed = [this](const std::string& text) {
                FinishLayerRename(true, text);
                return true;
            };
            field->onEscapePressed = [this]() {
                FinishLayerRename(false, "");
                return true;
            };
            // A click anywhere else keeps the name, as Enter does.
            UltraCanvasTextInput* raw = field.get();
            field->onFocusLost = [this, raw]() { FinishLayerRename(true, raw->GetText()); };
            field->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            row->AddChild(field);
            renameField = field;
        } else {
            std::string label = layer->name;
            if (layer->locked) label = TrF("{0}  [locked]", layer->name);
            auto btn = std::make_shared<UltraCanvasButton>("up-lsel-" + std::to_string(i), 0, 0, 0, 24, label);
            btn->SetCanToggled(true);
            btn->SetPressed(i == active);
            if (layer->IsTextLayer()) {
                // A text layer says so: it is still words, editable with the
                // Text tool, until it is merged or rasterized.
                btn->SetIcon(MenuIconPath("text.svg"));
                btn->SetIconSize(16, 16);
                btn->SetTooltip(Tr("Text layer - click its text with the Text tool to edit it. Double-click to rename"));
            } else {
                btn->SetTooltip(Tr("Double-click to rename"));
            }
            // A row of a list, as UltraMail's: no box, the name from the
            // left, a soft grey under the pointer and the active layer on
            // the light accent tint.
            ButtonStyle st = btn->GetStyle();
            st.fontSize          = 11.0f;
            st.textAlign         = TextAlignment::Left;
            st.normalColor       = Colors::Transparent;
            st.hoverColor        = LookColor(Colors::ListRowHover, &ThemeRoles::hover);
            st.pressedColor      = LookColor(Colors::ListRowSelected, &ThemeRoles::accentSoft);
            st.borderWidth       = 0.0f;
            st.cornerRadius      = ThemeRadius::Control;
            btn->SetStyle(st);
            btn->onToggle = [this, i](bool) {
                document->SetActiveLayerIndex(i);
                // Also when `i` was already active: the click released the
                // button, and the rebuild presses it again.
                ScheduleLayerPanelRebuild();
            };
            // The first click has selected the layer; the second renames it.
            btn->onDoubleClick = [this, i]() { StartLayerRename(i); };
            btn->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            row->AddChild(btn);
        }
        layerRows->AddChild(row);
    }
    if (renameField) {
        // In the window now: it can take the keyboard. The whole name is
        // selected, so typing replaces it.
        renameField->SetFocus(true);
        renameField->SelectAll();
    }
    if (auto layer = document->GetActiveLayer()) {
        layerOpacity->SetValue(layer->opacity * 100.0f);
        const auto& modes = AllRasterBlendModes();
        const auto it = std::find(modes.begin(), modes.end(), layer->blendMode);
        layerBlend->SetSelectedIndex(it == modes.end() ? 0 : static_cast<int>(it - modes.begin()), false);
    }
    rightPanel->RequestRedraw();
}

// ===========================================================================
// THE TEXT TOOL: TYPING ON THE CANVAS
// ===========================================================================

namespace {
    // The editor takes sizes in points at 96 dpi; the tool's are pixels.
    constexpr float kTextPointsPerPixel = 72.0f / 96.0f;

    RichTextAlign AlignOption(int option) {
        return option == 1 ? RichTextAlign::Center : option == 2 ? RichTextAlign::Right : RichTextAlign::Left;
    }

    std::string HexColour(const RasterPixel& p) {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", p.r, p.g, p.b);
        return buf;
    }

    // A new text's words: one empty paragraph, aligned as the options say.
    std::shared_ptr<UCRichDocument> NewTextDocument(int align) {
        auto words = std::make_shared<UCRichDocument>();
        RichDocBlock paragraph;
        paragraph.align = AlignOption(align);
        words->blocks.push_back(paragraph);
        return words;
    }

    int LayerIndexOf(const UCRasterDocument& doc, const std::shared_ptr<UCRasterLayer>& layer) {
        const auto& layers = doc.GetLayers();
        const auto it = std::find(layers.begin(), layers.end(), layer);
        return it == layers.end() ? -1 : static_cast<int>(it - layers.begin());
    }
}

int UltraPaintWindow::TextLayerAt(double x, double y) const {
    if (!document) return -1;
    for (int i = document->GetLayerCount() - 1; i >= 0; --i) {
        auto l = document->GetLayer(i);
        if (!l || !l->visible || !l->text) continue;
        const Rect2Dd box = l->text->GetBox();
        // At least a line tall, so a short text is easy to hit.
        const double h = std::max(box.height, static_cast<double>(l->text->fontSizePx));
        if (x >= box.x && x <= box.x + box.width && y >= box.y && y <= box.y + h) return i;
    }
    return -1;
}

void UltraPaintWindow::BeginTextEdit(double x, double y, double boxWidth) {
    if (!document || !surface) return;
    CommitTextEdit();
    OpenTextSession(boxWidth > 0.0 ? -1 : TextLayerAt(x, y), x, y, boxWidth);
}

void UltraPaintWindow::OpenTextSession(int layerIndex, double x, double y, double boxWidth) {
    if (!document || !surface) return;
    auto session = std::make_unique<TextEditSession>();
    std::shared_ptr<UCRichDocument> words;
    auto layer = layerIndex >= 0 ? document->GetLayer(layerIndex) : nullptr;
    if (layer && layer->text && layer->text->document) {
        if (layer->locked) {
            if (statusHint) statusHint->SetText(Tr("The text layer is locked"));
            return;
        }
        document->SetActiveLayerIndex(layerIndex);
        session->layer = layer;
        session->content = *layer->text;
        words = std::make_shared<UCRichDocument>(*layer->text->document);
        // A new text starts in this one's font, size and spacing; the bar
        // shows them.
        toolOptions.textFont = layer->text->fontFamily;
        toolOptions.textSize = std::max(1, static_cast<int>(std::lround(layer->text->fontSizePx)));
        toolOptions.textLetterSpacing = layer->text->letterSpacingPx;
        session->lineSpacing = GetTextLineSpacing(*words, layer->text->fontSizePx);
        if (session->lineSpacing > 0.0f) toolOptions.textLineSpacing = session->lineSpacing;
    } else {
        RasterTextContent& c = session->content;
        c.x = std::round(x);
        c.y = std::round(y);
        c.fontFamily = toolOptions.textFont;
        c.fontSizePx = static_cast<float>(std::max(1, toolOptions.textSize));
        c.letterSpacingPx = toolOptions.textLetterSpacing;
        c.colour = foreground;
        // Dragged, the lines wrap at the box; clicked, at the image's right
        // edge - but never in less room than a few words.
        c.width = boxWidth > 0.0 ? std::round(boxWidth)
                                 : std::max<double>(document->GetWidth() - c.x, c.fontSizePx * 8.0);
        c.width = std::max(c.width, 8.0);
        words = NewTextDocument(toolOptions.textAlign);
        session->lineSpacing = toolOptions.textLineSpacing;
        SetTextLineSpacing(*words, c.fontSizePx, session->lineSpacing);
    }

    if (!textEditorHost) {
        auto host = std::make_shared<TextEditorHost>("up-text-host");
        host->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
        if (!host->layoutItem.position) host->layoutItem.position = CSSLayout::Position();
        host->SetZIndex(OverlayZOrder::Overlays);
        host->SetBackgroundColor(Colors::Transparent);
        host->SetMouseCursor(UCMouseCursor::Arrow);
        host->onPressOutside = [this]() { CommitTextEdit(); };
        host->SetVisible(false);
        textEditor = std::make_shared<UltraCanvasRichTextEdit>("up-text-editor", 0, 0, 10, 10);
        textEditor->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
        if (!textEditor->layoutItem.position) textEditor->layoutItem.position = CSSLayout::Position();
        // The box grows with what is typed; a new paragraph is spaced as the
        // others, a line with larger letters opens up.
        textEditor->onDocumentChanged = [this]() {
            StampTextLineSpacing();
            PlaceTextEditor();
            if (activeTab >= 0) documentTabs[activeTab]->changedSinceCopy = true;
        };
        // The text bar follows the caret.
        textEditor->onSelectionChanged = [this]() { SyncTextBar(); };
        // Ctrl+wheel over the text zooms the canvas, which the editor follows.
        textEditor->onZoomChanged = [this](float zoom) {
            if (surface && std::fabs(surface->GetZoom() - zoom) > 1e-4) surface->SetZoom(zoom);
        };
        host->AddChild(textEditor);
        tabPages->AddChild(host);
        textEditorHost = host;
    }
    // Over the active tab's surface, which gets the moves and the wheel.
    static_cast<TextEditorHost*>(textEditorHost.get())->passTo = surface.get();

    textSession = std::move(session);
    PrepareTextLayerEditor(*textEditor, textSession->content, surface->GetZoom());
    textEditor->SetDocument(words);
    textEditor->GetEditor().SetCaret(textEditor->GetEditor().DocumentEnd());
    if (!textSession->layer) {
        // A new text is typed the way the options say.
        RichCharFormatDelta armed;
        armed.setBold = true;      armed.bold = toolOptions.textBold;
        armed.setItalic = true;    armed.italic = toolOptions.textItalic;
        armed.setUnderline = true; armed.underline = toolOptions.textUnderline;
        armed.setStrikethrough = true; armed.strikethrough = toolOptions.textStrike;
        textEditor->ApplyCharFormat(armed);
    }
    SyncTextBar();
    // The layer's own pixels would show under the words being typed.
    document->SetInPlaceEditLayer(textSession->layer);
    textEditorHost->SetVisible(true);
    PlaceTextEditor();
    textEditor->SetFocus(true);
    if (statusHint) {
        statusHint->SetText(textSession->layer
            ? Tr("Editing the text: Escape, Ctrl+Enter or a click outside finishes; Ctrl+Z takes back typing")
            : Tr("Typing a new text: Escape, Ctrl+Enter or a click outside finishes; Ctrl+Z takes back typing"));
    }
    surface->Refresh();
}

void UltraPaintWindow::PlaceTextEditor() {
    if (!textSession || !textEditor || !textEditorHost || !surface) return;
    // The host lies on the canvas; the editor on the box, in the canvas's
    // view coordinates (the host's are the same).
    const Rect2Df s = surface->GetBounds();
    textEditorHost->layoutItem.position->left = CSSLayout::Dimension::Px(s.x);
    textEditorHost->layoutItem.position->top = CSSLayout::Dimension::Px(s.y);
    textEditorHost->size.width = CSSLayout::Dimension::Px(s.width);
    textEditorHost->size.height = CSSLayout::Dimension::Px(s.height);
    const double zoom = surface->GetZoom();
    if (std::fabs(textEditor->GetZoom() - zoom) > 1e-6) textEditor->SetZoom(static_cast<float>(zoom));
    const RasterTextContent& c = textSession->content;
    const Point2Dd at = surface->ImageToView(c.x, c.y);
    // At least a line tall while there is nothing in it, never so short it
    // scrolls: GetContentHeight is in canvas pixels, the editor in view ones.
    const double lines = std::max<double>(textEditor->GetContentHeight(), c.fontSizePx * 1.5);
    textEditor->layoutItem.position->left = CSSLayout::Dimension::Px(static_cast<float>(at.x));
    textEditor->layoutItem.position->top = CSSLayout::Dimension::Px(static_cast<float>(at.y));
    textEditor->size.width = CSSLayout::Dimension::Px(static_cast<float>(c.width * zoom));
    textEditor->size.height = CSSLayout::Dimension::Px(static_cast<float>(std::ceil(lines * zoom) + 2.0));
    textEditorHost->InvalidateLayout();
    tabPages->InvalidateLayout();
    tabPages->RequestRedraw();
    surface->Refresh();
}

bool UltraPaintWindow::TypedTextWaits() const {
    const auto words = textSession && textEditor && document ? textEditor->GetDocument() : nullptr;
    if (!words || IsTextLayerDocumentEmpty(*words)) return false;
    const auto& layer = textSession->layer;
    return !layer || !layer->text || !layer->text->document || layer->text->document->ToHTML() != words->ToHTML();
}

std::shared_ptr<UCRasterLayer> UltraPaintWindow::RenderTypedText(const TextEditSession& session,
                                                                 const UCRichDocument& words,
                                                                 std::string& error) const {
    RasterTextContent content = session.content;
    // A copy: the editor goes on editing its own, the layer keeps this one.
    content.document = std::make_shared<UCRichDocument>(words);
    return LayerIndexOf(*document, session.layer) >= 0
        ? RenderTextLayerLike(*session.layer, content, error)
        : RenderTextLayer(content, document->GetWidth(), document->GetHeight(), error);
}

void UltraPaintWindow::CommitTextEdit() {
    if (!textSession) return;
    // A timed copy may hold words that are now dropped.
    auto dropCopyIfSaved = [this]() {
        if (activeTab >= 0 && !document->IsModified()) ReleaseKeptCopy(*documentTabs[activeTab]);
    };
    // Null from here on, so a commit that re-enters (a focus change, the
    // document's notifications) finds nothing to commit twice.
    std::unique_ptr<TextEditSession> session = std::move(textSession);
    std::shared_ptr<UCRichDocument> words = textEditor ? textEditor->GetDocument() : nullptr;
    if (textEditorHost) textEditorHost->SetVisible(false);
    if (window && textEditor && window->GetFocusedElement() == textEditor.get()) surface->SetFocus(true);
    if (!document) return;
    document->SetInPlaceEditLayer(nullptr);
    surface->Refresh();
    tabPages->RequestRedraw();
    if (!words) return;

    const int index = session->layer ? LayerIndexOf(*document, session->layer) : -1;
    if (IsTextLayerDocumentEmpty(*words)) {
        // Nothing typed: no layer. An edited text emptied goes with its layer.
        if (index >= 0 && document->GetLayerCount() > 1) {
            document->RemoveLayer(index);
            if (statusHint) statusHint->SetText(Tr("The text was emptied, so its layer was removed"));
        } else if (statusHint) {
            statusHint->SetText(Tr("Nothing was typed"));
        }
        dropCopyIfSaved();
        return;
    }
    if (index >= 0 && session->layer->text && session->layer->text->document &&
        session->layer->text->document->ToHTML() == words->ToHTML()) {
        if (statusHint) statusHint->SetText(Tr("The text is unchanged"));
        dropCopyIfSaved();
        return;   // looked at, not changed: no undo step
    }
    std::string error;
    const std::shared_ptr<UCRasterLayer> rendered = RenderTypedText(*session, *words, error);
    if (rendered) {
        if (index >= 0) document->ReplaceLayer(index, rendered, Tr("Edit Text"));
        else document->AddLayer(rendered, -1, Tr("Text"));
    }
    if (!rendered) {
        UltraCanvasDialogManager::ShowError(TrF("Could not draw the text: {0}", error), Tr("Text"), nullptr, window.get());
    } else if (statusHint) {
        statusHint->SetText(index >= 0
            ? TrF("Changed the text layer \"{0}\" - it stays editable until it is merged or rasterized", rendered->name)
            : TrF("Added the text layer \"{0}\" - it stays editable until it is merged or rasterized", rendered->name));
    }
}

void UltraPaintWindow::ApplyTextOption(const std::string& option) {
    if (!document) return;
    RichCharFormatDelta delta;
    bool align = false, lines = false, tracking = false;
    if (option == "font")      { delta.setFontFamily = true; delta.fontFamily = toolOptions.textFont; }
    else if (option == "size") { delta.setFontSize = true; delta.fontSizePt = static_cast<float>(std::max(1, toolOptions.textSize)) * kTextPointsPerPixel; }
    else if (option == "bold") { delta.setBold = true; delta.bold = toolOptions.textBold; }
    else if (option == "italic") { delta.setItalic = true; delta.italic = toolOptions.textItalic; }
    else if (option == "underline") { delta.setUnderline = true; delta.underline = toolOptions.textUnderline; }
    else if (option == "strike") { delta.setStrikethrough = true; delta.strikethrough = toolOptions.textStrike; }
    else if (option == "colour") { delta.setColor = true; delta.color = HexColour(foreground); }
    else if (option == "align") align = true;
    else if (option == "line-spacing") lines = true;
    else if (option == "letter-spacing") tracking = true;
    else return;

    if (textSession && textEditor) {
        // While typing: the selection, or what is typed next; alignment the
        // selected paragraphs; the spacings the whole text - and the
        // keyboard back in the text.
        if (align) textEditor->SetAlignment(AlignOption(toolOptions.textAlign));
        else if (lines) {
            textSession->lineSpacing = toolOptions.textLineSpacing;
            StampTextLineSpacing();
        } else if (tracking && textEditor->HasSelection()) {
            // The selected words, as runs of their own.
            RichCharFormatDelta spacing;
            spacing.setLetterSpacing = true;
            spacing.letterSpacingPt = toolOptions.textLetterSpacing * kTextPointsPerPixel;
            textEditor->ApplyCharFormat(spacing);
        } else if (tracking) {
            // Nothing selected: the whole text, its words' own spacing too.
            textSession->content.letterSpacingPx = toolOptions.textLetterSpacing;
            RichTextEditStyle style = textEditor->GetStyle();
            style.letterSpacing = toolOptions.textLetterSpacing;
            textEditor->SetStyle(style);
            if (auto words = textEditor->GetDocument())
                for (auto& block : words->blocks)
                    for (auto& run : block.runs) run.letterSpacingPt.reset();
            textEditor->InvalidateDocument();
        } else {
            textEditor->ApplyCharFormat(delta);
            if (option == "size") StampTextLineSpacing();   // the lines follow their largest letters
        }
        textEditor->SetFocus(true);
        PlaceTextEditor();
        SyncTextBar();
        return;
    }
    // Otherwise the whole of the active text layer, while the Text tool is
    // the one in use (a colour picked to paint with leaves texts alone).
    if (activeTool != PaintToolId::Text) return;
    const int index = document->GetActiveLayerIndex();
    auto layer = document->GetLayer(index);
    if (!layer || !layer->text || !layer->text->document || layer->locked) return;
    RasterTextContent content = *layer->text;
    auto words = std::make_shared<UCRichDocument>(*layer->text->document);
    UCRichDocumentEditor editor;
    editor.SetDocument(words);
    editor.SelectAll();
    if (align) editor.SetAlignment(AlignOption(toolOptions.textAlign));
    else if (tracking) {
        content.letterSpacingPx = toolOptions.textLetterSpacing;
        for (auto& block : words->blocks)
            for (auto& run : block.runs) run.letterSpacingPt.reset();
    }
    else if (!lines) editor.ApplyCharFormat(delta);
    // The default the runs without their own fall back on follows too.
    if (option == "font") content.fontFamily = toolOptions.textFont;
    if (option == "size") content.fontSizePx = static_cast<float>(std::max(1, toolOptions.textSize));
    if (option == "colour") content.colour = foreground;
    // The line spacing: set now, or kept through a change of size.
    const float spacing = lines ? toolOptions.textLineSpacing : GetTextLineSpacing(*words, content.fontSizePx);
    if (spacing > 0.0f) SetTextLineSpacing(*words, content.fontSizePx, spacing);
    content.document = words;
    std::string error;
    auto rendered = RenderTextLayerLike(*layer, content, error);
    const std::map<std::string, std::string> labels = {
        { "font", Tr("Text Font") }, { "size", Tr("Text Size") }, { "bold", Tr("Text Bold") },
        { "italic", Tr("Text Italic") }, { "underline", Tr("Text Underline") },
        { "strike", Tr("Text Strikethrough") }, { "colour", Tr("Text Colour") },
        { "align", Tr("Text Alignment") }, { "line-spacing", Tr("Line Spacing") },
        { "letter-spacing", Tr("Letter Spacing") } };
    if (rendered) document->ReplaceLayer(index, rendered, labels.at(option));
    else if (statusHint) statusHint->SetText(TrF("Could not draw the text: {0}", error));
}

// ===========================================================================
// THE TEXT BAR
// ===========================================================================

void UltraPaintWindow::BuildTextBar() {
    // The framework's text bar (UltraCanvasTextFormatBar), in pixels: shown
    // under the toolbar while the Text tool is active.
    textBar = CreateTextFormatBar("up-textbar", 44.0f);
    textBar->SetSizeUnit(" px", 1, 2000, 0, 1);
    textBar->SetLetterSpacingUnit(" px", -100, 1000, 1, 0.5);
    textBar->SetBackgroundColor(LookColor(Color(236, 236, 238, 255), &ThemeRoles::ground));
    textBar->onFormatChanged = [this](TextFormatAttribute attribute, const TextFormat& f) {
        toolOptions.textFont = f.fontFamily;
        toolOptions.textSize = std::max(1, static_cast<int>(std::lround(f.size)));
        toolOptions.textBold = f.bold;
        toolOptions.textItalic = f.italic;
        toolOptions.textUnderline = f.underline;
        toolOptions.textStrike = f.strikethrough;
        toolOptions.textAlign = static_cast<int>(f.align);
        toolOptions.textLineSpacing = f.lineSpacing;
        toolOptions.textLetterSpacing = f.letterSpacing;
        static const char* names[] = { "font", "size", "bold", "italic", "underline", "strike",
                                       "align", "line-spacing", "letter-spacing" };
        ApplyTextOption(names[static_cast<int>(attribute)]);
    };
    // After a control of the bar, the keys go back to the text being typed.
    textBar->onControlDone = [this]() {
        if (textSession && textEditor && textEditorHost && textEditorHost->IsVisible()) textEditor->SetFocus(true);
    };
    // The font list: the image's fonts on top, then the ones chosen last
    // (kept in the settings), then every installed font.
    textBar->onFontListOpening = [this]() { textBar->SetDocumentFonts(DocumentFonts()); };
    textBar->SetRecentFonts(settings.recentFonts);
    textBar->onRecentFontsChanged = [this](const std::vector<std::string>& fonts) {
        settings.recentFonts = fonts;
        settings.SaveRecentFonts();
    };
    textBar->SetVisible(false);
    window->AddChild(textBar);
}

std::vector<std::string> UltraPaintWindow::DocumentFonts() const {
    std::vector<std::string> fonts;
    if (textSession && textEditor) AddTextFormatFonts(fonts, textSession->content.fontFamily, textEditor->GetDocument().get());
    if (document) {
        for (const auto& layer : document->GetLayers())
            if (layer && layer->text) AddTextFormatFonts(fonts, layer->text->fontFamily, layer->text->document.get());
    }
    return fonts;
}

void UltraPaintWindow::ShowTextBar(bool show) {
    if (!textBar || textBar->IsVisible() == show) return;
    textBar->SetVisible(show);
    if (show) SyncTextBar();
    window->InvalidateLayout();
    window->RequestRedraw();
}

void UltraPaintWindow::SyncTextBar() {
    if (!textBar) return;
    // The caret's (or the selection's) attributes in the text being typed,
    // else the active text layer's, else what a new text starts in.
    TextFormat base;
    base.fontFamily = toolOptions.textFont;
    base.size = static_cast<float>(toolOptions.textSize);
    base.bold = toolOptions.textBold;
    base.italic = toolOptions.textItalic;
    base.underline = toolOptions.textUnderline;
    base.strikethrough = toolOptions.textStrike;
    base.align = static_cast<TextFormatAlign>(std::clamp(toolOptions.textAlign, 0, 2));
    base.lineSpacing = toolOptions.textLineSpacing;
    base.letterSpacing = toolOptions.textLetterSpacing;
    auto ofContent = [&](const RasterTextContent& c, const UCRichDocument& words) {
        TextFormat f = base;
        f.fontFamily = c.fontFamily;
        f.size = c.fontSizePx;
        f.letterSpacing = c.letterSpacingPx;
        const float spacing = GetTextLineSpacing(words, c.fontSizePx);
        f.lineSpacing = spacing > 0.0f ? spacing : 120.0f;
        if (!words.blocks.empty()) {
            const RichTextAlign a = words.blocks.front().align;
            f.align = a == RichTextAlign::Center ? TextFormatAlign::Centre
                    : a == RichTextAlign::Right ? TextFormatAlign::Right : TextFormatAlign::Left;
        }
        return f;
    };
    TextFormat shown = base;
    if (textSession && textEditor && textEditor->GetDocument()) {
        shown = ofContent(textSession->content, *textEditor->GetDocument());
        const RichDocPosition caret = textEditor->GetEditor().GetCaret();
        const auto& blocks = textEditor->GetDocument()->blocks;
        if (caret.blockIndex >= 0 && caret.blockIndex < static_cast<int>(blocks.size())) {
            const RichTextAlign a = blocks[static_cast<size_t>(caret.blockIndex)].align;
            shown.align = a == RichTextAlign::Center ? TextFormatAlign::Centre
                        : a == RichTextAlign::Right ? TextFormatAlign::Right : TextFormatAlign::Left;
        }
        shown.bold = shown.italic = shown.underline = shown.strikethrough = false;
        shown = TextFormatAtCaret(textEditor->GetFormatState(), shown, kTextPointsPerPixel);
    } else if (document) {
        auto layer = document->GetActiveLayer();
        if (layer && layer->text && layer->text->document) shown = ofContent(*layer->text, *layer->text->document);
    }
    textBar->SetFormat(shown);
}

void UltraPaintWindow::StampTextLineSpacing() {
    if (!textSession || !textEditor || textSession->lineSpacing <= 0.0f) return;
    auto words = textEditor->GetDocument();
    if (!words) return;
    if (SetTextLineSpacing(*words, textSession->content.fontSizePx, textSession->lineSpacing))
        textEditor->InvalidateDocument();
}

void UltraPaintWindow::AskRasterize(const std::string& action) {
    if (!document) return;
    auto layer = document->GetActiveLayer();
    if (!layer || !layer->IsTextLayer()) return;
    const std::string question = action.empty()
        ? TrF("\"{0}\" is a text layer. Rasterize it, so that it can be painted on?\n\n"
              "The text can then no longer be edited (Undo makes it text again).", layer->name)
        : TrF("\"{0}\" is a text layer. Rasterize it, so that {1} can work on it?\n\n"
              "The text can then no longer be edited (Undo makes it text again).", layer->name, action);
    std::weak_ptr<UCRasterLayer> weak = layer;
    UltraCanvasDialogManager::ShowConfirmation(question, Tr("Rasterize Layer"), [this, weak](bool yes) {
        auto l = weak.lock();
        if (!yes || !l || !document) return;
        const int index = LayerIndexOf(*document, l);
        if (index >= 0 && document->RasterizeLayer(index) && statusHint)
            statusHint->SetText(TrF("\"{0}\" is a bitmap layer now", l->name));
    }, window.get());
}

bool UltraPaintWindow::StopsAtTextLayer(const std::string& action) {
    CommitTextEdit();
    if (!document) return false;
    auto layer = document->GetActiveLayer();
    if (!layer || !layer->IsTextLayer()) return false;
    AskRasterize(action);
    return true;
}

void UltraPaintWindow::DrawTextBoxes(IRenderContext* ctx, const PaintViewTransform& v) {
    if (!document || !ctx) return;
    auto frame = [&](const Rect2Dd& box, const Color& colour) {
        const Point2Dd a = v.ImageToView(box.x, box.y);
        const Point2Dd b = v.ImageToView(box.x + box.width, box.y + box.height);
        const Rect2Dd r(std::floor(a.x) - 0.5, std::floor(a.y) - 0.5,
                        std::ceil(b.x) - std::floor(a.x) + 1.0, std::ceil(b.y) - std::floor(a.y) + 1.0);
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern());
        ctx->SetStrokePaint(Color(255, 255, 255, 160));
        ctx->DrawRectangle(r);
        ctx->SetLineDash(UCDashPattern({4.0, 4.0}));
        ctx->SetStrokePaint(colour);
        ctx->DrawRectangle(r);
        ctx->SetLineDash(UCDashPattern());
    };
    if (textSession && textEditor) {
        const RasterTextContent& c = textSession->content;
        const double h = std::max<double>(textEditor->GetContentHeight(), c.fontSizePx * 1.5);
        frame(Rect2Dd(c.x, c.y, c.width, h), Color(30, 110, 230, 230));
        return;
    }
    // With the Text tool, where the texts are: a click in one edits it.
    if (activeTool != PaintToolId::Text) return;
    for (const auto& l : document->GetLayers()) {
        if (!l || !l->visible || !l->text) continue;
        frame(l->text->GetBox(), Color(90, 90, 100, 150));
    }
}

void UltraPaintWindow::CmdEditText() {
    CommitTextEdit();
    if (!document) return;
    const int index = document->GetActiveLayerIndex();
    auto layer = document->GetLayer(index);
    if (!layer || !layer->text) {
        if (statusHint) statusHint->SetText(Tr("The active layer is not a text layer"));
        return;
    }
    SelectTool(PaintToolId::Text);
    OpenTextSession(index, layer->text->x, layer->text->y, 0.0);
}

void UltraPaintWindow::CmdRasterizeLayer() {
    CommitTextEdit();
    if (!document) return;
    if (!document->RasterizeLayer(document->GetActiveLayerIndex()) && statusHint)
        statusHint->SetText(Tr("The active layer is not a text layer"));
}

// ===========================================================================
// FILE COMMANDS
// ===========================================================================

void UltraPaintWindow::CmdNew() {
    CommitTextEdit();
    auto dlg = std::make_shared<UltraPaintNewImageDialog>(lastNewImage);
    // The new image gets a tab of its own: nothing open is touched.
    dlg->onAccept = [this](const UltraPaintNewImageResult& r) { NewImage(r); };
    ShowDialog(dlg);
}

void UltraPaintWindow::CmdNewWindow() {
    if (!OpenWindow({})) {
        UltraCanvasDialogManager::ShowError(Tr("Could not open another UltraPaint window"),
                                            Tr("New Window"), nullptr, window.get());
    }
}

// Everything this build will take in the Open / Import dialogs: the bitmap
// formats, the layered images (UltraCanvas documents, UltraPaint projects),
// and whatever vector artwork it can rasterize (which depends on libvips and
// on the registered plugins) - all from FileLoader's inventory.
std::vector<std::string> UltraPaintWindow::OpenableExtensions() {
    std::vector<std::string> exts = ReadableImageExtensions();
    for (const auto& l : UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::LayeredImage)) {
        if (std::find(exts.begin(), exts.end(), l) == exts.end()) exts.push_back(l);
    }
    for (const auto& v : GetVectorRasterExtensions()) {
        if (std::find(exts.begin(), exts.end(), v) == exts.end()) exts.push_back(v);
    }
    for (const auto& m : GetModelRasterExtensions()) {
        if (std::find(exts.begin(), exts.end(), m) == exts.end()) exts.push_back(m);
    }
    return exts;
}

void UltraPaintWindow::CmdOpen() {
    CommitTextEdit();
    FileDialogOptions opts;
    opts.SetTitle(Tr("Open image"))
        .AddFilter(Tr("Images, drawings and layered images"), OpenableExtensions());
    UltraCanvasFileLoader::AddLoadTypes(opts, Tr("Layered images (layers and text kept)"),
                                        { MediaFormatCategory::LayeredImage });
    opts.AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult r, const std::string& path) {
        if (r != DialogResult::OK || path.empty()) return;
        // In a tab of its own (or in place of a blank canvas nobody has
        // touched): nothing open is touched.
        OpenFile(path);
    });
}

void UltraPaintWindow::CmdImport() {
    CommitTextEdit();
    FileDialogOptions opts;
    opts.SetTitle(Tr("Import image"))
        .AddFilter(Tr("Images, drawings and layered images"), OpenableExtensions())
        .AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult r, const std::string& path) {
        if (r != DialogResult::OK || path.empty()) return;
        // The same question a dropped file asks: merge it into this image, or
        // give it a tab of its own.
        ImportFile(path, true);
    });
}

std::string UltraPaintWindow::SaveLossQuestion(const std::string& path, bool layers) const {
    if (!document) return std::string();
    // A layered document saved to a flat format loses its layers.
    const bool flattens = layers && document->GetLayerCount() > 1 && !UCRasterDocument::IsProjectFile(path);
    // Only an UltraCanvas document carries a password.
    const bool dropsPassword = document->HasUCDPassword() && !UCRasterDocument::IsUCDFile(path);
    const std::string name = FileNameOf(path);
    if (flattens && dropsPassword)
        return TrF("Saving to {0} flattens the layers in the file (the open image keeps them), and drops the "
                   "password protection (only a .ucd keeps it). Continue?", name);
    if (flattens)
        return TrF("Saving to {0} flattens the layers in the file (the open image keeps them). Continue?", name);
    if (dropsPassword)
        return TrF("Saving to {0} drops the password protection (only a .ucd keeps it). Continue?", name);
    return std::string();
}

void UltraPaintWindow::CmdSave(const std::function<void()>& afterSaved) {
    CommitTextEdit();
    if (!document) return;
    if (document->GetFilePath().empty()) { CmdSaveAs(afterSaved); return; }
    // What the file would lose, said once.
    const std::string question = SaveLossQuestion(document->GetFilePath(), true);
    if (!question.empty()) {
        ConfirmDiscard(question, [this, afterSaved]() {
            if (SaveToPath(document->GetFilePath()) && afterSaved) afterSaved();
        });
        return;
    }
    if (SaveToPath(document->GetFilePath()) && afterSaved) afterSaved();
}

// The picture as it is saved, its layers put together: what the Save
// dialog's Settings show a preview of.
static FileSavePixelSource PixelsOf(const std::shared_ptr<UCRasterDocument>& picture) {
    return [picture](int, int, FileSavePixels& out) {
        const auto flat = picture ? picture->Flatten() : nullptr;
        if (!flat || !flat->IsValid()) return false;
        out.width = flat->GetWidth();
        out.height = flat->GetHeight();
        out.rgba.assign(flat->Data(), flat->Data() + static_cast<size_t>(out.width) * out.height * 4);
        return true;
    };
}

void UltraPaintWindow::CmdSaveAs(const std::function<void()>& afterSaved) {
    CommitTextEdit();
    if (!document) return;
    FileDialogOptions opts;
    // The name first: the type it ends in is the one the dialog starts on.
    opts.SetTitle(Tr("Save image as")).SetDefaultFileName(SaveAsName(document->GetFilePath()));
    // FileLoader's types: every bitmap type this build writes, and the
    // layered images, which keep the layers and the text as text.
    UltraCanvasFileLoader::AddImageSaveTypes(opts);
    UltraCanvasFileLoader::AddSaveTypes(opts, MediaFormatCategory::LayeredImage);
    opts.AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        // The picture's size, so the Settings of a bitmap type offer to write
        // it at another size.
        .SetImageSize(document->GetWidth(), document->GetHeight())
        .SetPicturePixels(PixelsOf(document))
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, afterSaved](DialogResult r, const std::string& path,
                                                                   const FileSaveImageSize& size) {
        // The dialog hands back the name with the chosen type's extension.
        if (r != DialogResult::OK || path.empty()) return;
        // The type was picked here, so its layers go without a word; a
        // password going is not something a file type says.
        const std::string question = SaveLossQuestion(path, false);
        if (!question.empty()) {
            ConfirmDiscard(question, [this, path, size, afterSaved]() {
                if (SaveToPath(path, size) && afterSaved) afterSaved();
            });
            return;
        }
        if (SaveToPath(path, size) && afterSaved) afterSaved();
    });
}

void UltraPaintWindow::CmdExport() {
    CommitTextEdit();
#ifdef HAS_LIBVIPS
    if (!document) return;
    FileDialogOptions opts;
    opts.SetTitle(Tr("Export image"));
    UltraCanvasFileLoader::AddImageSaveTypes(opts);   // every bitmap type this build writes
    opts.AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetDefaultFileName(ExportName(document->GetFilePath()))
        .SetImageSize(document->GetWidth(), document->GetHeight())
        .SetPicturePixels(PixelsOf(document))
        .SetParentWindow(window.get());
    UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult r, const std::string& path,
                                                       const FileSaveImageSize& size) {
        if (r != DialogResult::OK || path.empty() || !document) return;
        // A copy, written with the format's save settings, as the dialog left
        // them, at the size chosen in them: the image stays with its own
        // file, and what is unsaved there stays unsaved.
        UCImageSave::ImageExportOptions options;
        const bool known = UltraCanvasFileLoader::GetImageExportOptions(path, size, options);
        std::string error;
        // With the adjustments on show, as Save, but without what a filter's
        // open window is trying out.
        if (!adjustPreviewing) LiftPreview();
        if (!document->ExportToFile(path, error, known ? &options : nullptr))
            UltraCanvasDialogManager::ShowError(TrF("Could not export {0}", path) + "\n" + ShortError(error), Tr("Export"), nullptr, window.get());
        else if (statusHint) statusHint->SetText(TrF("Exported {0}", FileNameOf(path)));
        SchedulePreviewRefresh();
    });
#else
    UltraCanvasDialogManager::ShowError(Tr("Export needs a build with libvips."), Tr("Export"), nullptr, window.get());
#endif
}

void UltraPaintWindow::CmdPassword() {
    CommitTextEdit();
    if (!document) return;
    auto dlg = std::make_shared<UltraPaintPasswordDialog>(document->HasUCDPassword(),
                                                          document->GetUCDHidesPreview(),
                                                          UCD::EncryptionAvailable());
    std::weak_ptr<bool> alive = lifeToken;
    dlg->onAccept = [this, alive](const UltraPaintPasswordResult& r) {
        if (alive.expired() || !document) return;
        const bool had = document->HasUCDPassword();
        document->SetUCDPassword(r.remove ? std::string() : r.password, r.hidePreview);
        // The file changes with the next save, so the image has unsaved changes.
        document->SetModified(true);
        // Nor does a copy made before keep what is protected now.
        if (activeTab >= 0) ReleaseKeptCopy(*documentTabs[activeTab]);
        if (copyTimer != InvalidTimerId) QueueTimedCopies();
        UpdateTitle();
        if (!statusHint) return;
        const bool asUCD = UCRasterDocument::IsUCDFile(document->GetFilePath());
        if (r.remove) statusHint->SetText(asUCD ? Tr("Password protection removed - Save writes the file without it")
                                                : Tr("Password protection removed"));
        else if (asUCD) statusHint->SetText(had ? Tr("Password changed - Save writes the file protected")
                                                : Tr("Password set - Save writes the file protected"));
        else statusHint->SetText(had ? Tr("Password changed - it protects the image saved as an UltraCanvas document (.ucd)")
                                     : Tr("Password set - it protects the image saved as an UltraCanvas document (.ucd)"));
    };
    ShowDialog(dlg);
}

void UltraPaintWindow::CmdQuit() {
    CommitTextEdit();
    // Quit ends the whole application, so every window's unsaved work is at
    // stake — not only this one's.
    int unsaved = 0;
    for (const auto& editor : OpenWindows()) {
        if (editor) unsaved += editor->UnsavedTabCount();
    }
    auto go = []() { if (auto* app = UltraCanvasApplication::GetInstance()) app->RequestExit(); };
    if (unsaved == 0) { go(); return; }
    // Window by window, each unsaved image asks Save, Don't save or Cancel;
    // a Cancel anywhere keeps the application running.
    std::vector<std::weak_ptr<UltraPaintWindow>> windows;
    for (const auto& editor : OpenWindows()) if (editor) windows.push_back(editor);
    auto next = std::make_shared<std::function<void(size_t)>>();
    *next = [windows, go, weakNext = std::weak_ptr<std::function<void(size_t)>>(next)](size_t i) {
        while (i < windows.size() && !windows[i].lock()) ++i;
        if (i >= windows.size()) { go(); return; }
        auto editor = windows[i].lock();
        auto self = weakNext.lock();
        if (!self) return;
        if (editor->window) editor->window->RaiseAndFocus();
        editor->ReviewUnsavedTabs([self, i]() { (*self)(i + 1); });
    };
    // While a question is open, its callback holds the chain; once the last
    // window has answered (or one cancels) it goes with it.
    (*next)(0);
}

// ===========================================================================
// EDIT COMMANDS
// ===========================================================================

void UltraPaintWindow::CmdUndo() { CommitTextEdit(); if (document) { document->Undo(); UpdateUndoButtons(); } }
void UltraPaintWindow::CmdRedo() { CommitTextEdit(); if (document) { document->Redo(); UpdateUndoButtons(); } }

void UltraPaintWindow::CmdCopy(bool merged) {
    CommitTextEdit();
    if (!document) return;
    Point2Di origin;
    auto layer = merged ? document->CopySelectionMerged(origin) : document->CopySelection(origin);
    if (!layer || !layer->IsValid()) return;
    clipboardLayer = layer;
    clipboardOrigin = origin;
    clipboardPng.clear();
#ifdef HAS_LIBVIPS
    try {
        std::vector<uint8_t> png = PixelFX::FileIO::SaveToBuffer(layer->ToPixelFX(), ".png");
        if (!png.empty()) {
            if (auto* cb = GetClipboard(); cb && cb->SetImage(png, "image/png")) clipboardPng = std::move(png);
        }
    } catch (...) {}
#endif
    if (statusHint) statusHint->SetText(TrF("Copied {0} x {1} pixels", layer->GetWidth(), layer->GetHeight()));
}

void UltraPaintWindow::CmdCut() {
    if (StopsAtTextLayer(Tr("Cut"))) return;
    if (!document) return;
    CmdCopy(false);
    document->DeleteSelection();
}

void UltraPaintWindow::CmdDelete() {
    if (StopsAtTextLayer(Tr("Delete"))) return;
    if (document) document->DeleteSelection();
}

void UltraPaintWindow::CmdFill(bool fg) {
    if (StopsAtTextLayer(Tr("Fill"))) return;
    if (document) document->FillSelection(fg ? foreground : background);
}

void UltraPaintWindow::CmdSwapColours() {
    std::swap(foreground, background);
    colorPicker->SetForegroundColor(foreground.ToColor(), false);
    colorPicker->SetBackgroundColor(background.ToColor());
}

void UltraPaintWindow::CmdDefaultColours() {
    foreground = RasterPixel(0, 0, 0, 255);
    background = RasterPixel(255, 255, 255, 255);
    colorPicker->SetForegroundColor(foreground.ToColor(), false);
    colorPicker->SetBackgroundColor(background.ToColor());
}

namespace {
    // A picture from the system clipboard as a layer; null when it cannot be
    // decoded. Every backend hands images over as encoded file bytes (PNG
    // on Windows, whatever the source offered elsewhere).
    std::shared_ptr<UCRasterLayer> DecodeClipboardImage(std::vector<uint8_t>& bytes) {
#ifdef HAS_LIBVIPS
        try {
            auto layer = std::make_shared<UCRasterLayer>();
            if (layer->FromPixelFX(PixelFX::FileIO::LoadFromMemory(bytes, ""))) return layer;
        } catch (...) {}
#else
        (void)bytes;
#endif
        return nullptr;
    }
}

// The status line after a paste: what came in and its size - a whole
// sentence for each source, so a translation can order it freely.
std::string UltraPaintWindow::PastedText(PastedFrom from, const std::string& detail, int w, int h, bool asNewImage) {
    using F = PastedFrom;
    if (asNewImage) {
        switch (from) {
            case F::File:       return TrF("Pasted {0} as a new image, {1} x {2} pixels", detail, w, h);
            case F::LastCopied: return TrF("Pasted the last copied image as a new image, {0} x {1} pixels", w, h);
            case F::CopiedWhen: return TrF("Pasted the image copied {0} as a new image, {1} x {2} pixels", detail, w, h);
            default:            return TrF("Pasted as a new image, {0} x {1} pixels", w, h);
        }
    }
    switch (from) {
        case F::File:       return TrF("Pasted {0}, {1} x {2} pixels", detail, w, h);
        case F::LastCopied: return TrF("Pasted the last copied image, {0} x {1} pixels", w, h);
        case F::CopiedWhen: return TrF("Pasted the image copied {0}, {1} x {2} pixels", detail, w, h);
        default:            return TrF("Pasted {0} x {1} pixels", w, h);
    }
}

// What a paste brings in, in the order a person expects. First the picture
// on the system clipboard - copied in another application, or here. Then an
// image file copied in a file manager (UltraFiler, Explorer, Finder): a file
// list is all the clipboard holds then, and paste used to ignore it and
// report "Nothing to paste". Last this window's own copy, which is the only
// one there is when no system clipboard is. The picture this window put on
// the clipboard itself comes back as the in-app copy: it holds the pixels
// exactly and knows where they were copied from. That used to be decided by
// size, so a different picture of the same size copied in another
// application pasted this window's old copy instead.
UltraPaintWindow::PasteSource UltraPaintWindow::ReadPasteSource() {
    PasteSource source;
    if (auto* cb = GetClipboard()) {
        std::vector<uint8_t> bytes;
        std::string format;
        if (cb->GetImage(bytes, format) && !bytes.empty()) {
            if (clipboardLayer && !clipboardPng.empty() && bytes == clipboardPng) {
                source.image = clipboardLayer;
                source.fromHere = true;
                return source;
            }
            source.image = DecodeClipboardImage(bytes);
            if (source.image && source.image->IsValid()) return source;
            source.image.reset();
        }
        std::vector<std::string> files;
        if (cb->GetFiles(files)) {
            for (const auto& file : files) {
                if (IsOpenablePath(file)) {
                    source.file = file;
                    return source;
                }
            }
        }
    }
    source.image = clipboardLayer;
    source.fromHere = clipboardLayer != nullptr;
    return source;
}

void UltraPaintWindow::CmdPaste() {
    CommitTextEdit();
    if (!document) { CmdPasteAsNew(); return; }   // the start page: the paste becomes the image
    PasteSource source = ReadPasteSource();
    std::string layerName = TrC("layer name", "Pasted");
    if (!source.file.empty()) {
        // A copied file comes in whole, flattened, at its natural size -
        // drawings and models included, rendered the way a drop renders the
        // extra files it carries; a password-protected one once its password
        // has been given.
        const std::string file = source.file;
        LoadDocumentAsking(file, UltraPaintImportResult{}, [this, file](std::shared_ptr<UCRasterDocument> incoming) {
            if (!document) return;
            PasteAsLayer(incoming->Flatten(), FileNameOf(file), false, PastedFrom::File, FileNameOf(file));
        });
        return;   // LoadDocumentAsking says why when it cannot
    }
    auto img = source.image;
    if (!img || !img->IsValid()) {
        OfferLastCopiedImage([this](std::shared_ptr<UCRasterLayer> last) {
            PasteAsLayer(std::move(last), TrC("layer name", "Last copied image"), false, PastedFrom::LastCopied);
        });
        return;
    }
    PasteAsLayer(img, layerName, source.fromHere);
}

void UltraPaintWindow::PasteAsLayer(std::shared_ptr<UCRasterLayer> img, const std::string& layerName, bool fromHere,
                                    PastedFrom from, const std::string& detail) {
    if (!document || !img || !img->IsValid()) return;
    auto layer = std::make_shared<UCRasterLayer>(document->GetWidth(), document->GetHeight(), layerName);
    // paste where it was copied from when that still fits, else centred
    int ox = clipboardOrigin.x, oy = clipboardOrigin.y;
    if (!fromHere || ox + img->GetWidth() > document->GetWidth() || oy + img->GetHeight() > document->GetHeight()) {
        ox = (document->GetWidth() - img->GetWidth()) / 2;
        oy = (document->GetHeight() - img->GetHeight()) / 2;
    }
    layer->CopyFrom(*img, ox, oy);
    document->AddLayer(layer);
    SelectTool(PaintToolId::Move);
    if (statusHint) {
        statusHint->SetText(PastedText(from, detail, img->GetWidth(), img->GetHeight(), false));
    }
}

void UltraPaintWindow::CmdPasteLastImage() {
    CommitTextEdit();
    if (!document) return;
    std::string when;
    auto img = LastCopiedImage(when);
    if (!img) {
        if (statusHint) statusHint->SetText(Tr("There is no image in the clipboard history"));
        return;
    }
    PasteAsLayer(img, TrC("layer name", "Last copied image"), false, PastedFrom::CopiedWhen, when);
}

// Paste found nothing - text was copied after the picture, say, or nothing
// at all since this window opened. Rather than "Nothing to paste", the
// picture copied last is offered, saying when it was copied: pasted only
// when asked, so a picture from an hour ago never arrives unannounced.
void UltraPaintWindow::OfferLastCopiedImage(const std::function<void(std::shared_ptr<UCRasterLayer>)>& use) {
    std::string when;
    auto img = LastCopiedImage(when);
    if (!img) {
        if (statusHint) statusHint->SetText(Tr("Nothing to paste"));
        return;
    }
    const std::string question = TrF("There is no picture on the clipboard. Paste the image copied {0} ({1} x {2} pixels)?",
                                     when, img->GetWidth(), img->GetHeight());
    UltraCanvasDialogManager::ShowConfirmation(question, "UltraPaint", [use, img](bool yes) {
        if (yes) use(img);
    }, window.get());
}

std::shared_ptr<UCRasterLayer> UltraPaintWindow::LastCopiedImage(std::string& when) {
#ifdef ULTRAPAINT_HAVE_CLIPBOARD_HISTORY
    namespace fs = std::filesystem;
    // Only a history the desktop or UltraClipboard keeps: none is started here.
    std::error_code ec;
    if (!UltraCanvasClipboardHistory::IsAvailable() ||
        !fs::is_directory(PathFromUtf8(UltraCanvasClipboardHistory::DefaultDirectory()), ec)) {
        return nullptr;
    }
    UltraCanvasClipboardHistory history;
    if (!history.Open()) return nullptr;
    ClipboardHistoryQuery query;
    query.kinds = {ClipboardEntryKind::Image};
    query.newestFirst = true;
    query.limit = 1;
    const std::vector<ClipboardHistoryEntry> entries = history.List(query);
    if (entries.empty()) return nullptr;
    ClipboardSnapshot snapshot;
    if (!history.ReadFormats(entries[0].id, snapshot.formats)) return nullptr;
    const ClipboardFormat* image = snapshot.FindImage();
    if (!image) return nullptr;
    std::string extension;
    std::vector<uint8_t> bytes = ClipboardImageFile(*image, extension);
    auto layer = DecodeClipboardImage(bytes);
    if (!layer || !layer->IsValid()) return nullptr;
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    when = FormatClipboardAge(entries[0].lastUsedAt, now);
    return layer;
#else
    (void)when;
    return nullptr;
#endif
}

void UltraPaintWindow::CmdPasteAsNew() {
    CommitTextEdit();
    PasteSource source = ReadPasteSource();
    if (!source.file.empty()) {
        // The file's own layers come along, but not its path: this is a new,
        // unsaved image, so Save asks where to put it instead of writing
        // over the file that was copied. A password-protected one asks for
        // its password first, and the new image keeps it, as the file opened
        // would: saved as a .ucd it is protected the same way.
        const std::string file = source.file;
        LoadDocumentAsking(file, UltraPaintImportResult{}, [this, file](std::shared_ptr<UCRasterDocument> fromFile) {
            fromFile->SetFilePath("");
            fromFile->ClearHistory();
            fromFile->SetModified(true);
            // A new image, in a tab of its own.
            AddDocumentTab(fromFile);
            if (statusHint) {
                statusHint->SetText(PastedText(PastedFrom::File, FileNameOf(file),
                                               fromFile->GetWidth(), fromFile->GetHeight(), true));
            }
        });
        return;   // LoadDocumentAsking says why when it cannot
    }
    auto img = source.image;
    if (!img || !img->IsValid()) {
        OfferLastCopiedImage([this](std::shared_ptr<UCRasterLayer> last) {
            PasteAsNewImage(std::move(last), PastedFrom::LastCopied);
        });
        return;
    }
    PasteAsNewImage(img);
}

void UltraPaintWindow::PasteAsNewImage(std::shared_ptr<UCRasterLayer> img, PastedFrom from) {
    if (!img || !img->IsValid()) return;
    // A new image, in a tab of its own.
    auto doc = std::make_shared<UCRasterDocument>(img->GetWidth(), img->GetHeight(), RasterPixel(0, 0, 0, 0));
    doc->GetLayer(0)->CopyFrom(*img, 0, 0);
    doc->InvalidateComposite();
    doc->ClearHistory();
    doc->SetModified(true);
    AddDocumentTab(doc);
    if (statusHint) {
        statusHint->SetText(PastedText(from, std::string(), img->GetWidth(), img->GetHeight(), true));
    }
}

// ===========================================================================
// IMAGE COMMANDS
// ===========================================================================

void UltraPaintWindow::CmdScaleImage() {
    CommitTextEdit();
    if (!document) return;
    auto dlg = std::make_shared<UltraPaintResizeDialog>(document->GetWidth(), document->GetHeight(), false, lastScaleOptions);
    dlg->onAccept = [this](const UltraPaintResizeResult& r) {
        lastScaleOptions = r.scale;   // offered again next time
        document->ScaleImage(r.width, r.height, r.scale);
        surface->ZoomToFit();
    };
    ShowDialog(dlg);
}

void UltraPaintWindow::CmdCanvasSize() {
    CommitTextEdit();
    if (!document) return;
    auto dlg = std::make_shared<UltraPaintResizeDialog>(document->GetWidth(), document->GetHeight(), true);
    dlg->onAccept = [this](const UltraPaintResizeResult& r) {
        const int col = r.anchor % 3, row = r.anchor / 3;
        const int dx = (r.width - document->GetWidth()) * col / 2;
        const int dy = (r.height - document->GetHeight()) * row / 2;
        document->ResizeCanvas(r.width, r.height, dx, dy);
        surface->ZoomToFit();
    };
    ShowDialog(dlg);
}

void UltraPaintWindow::CmdCropToSelection() {
    CommitTextEdit();
    if (!document) return;
    // The Crop tool's dragged rectangle looks exactly like a selected area -
    // the rest of the image is dimmed around it - so this is the command the
    // user reaches for to apply it. Take it before asking for a selection.
    if (auto* tool = ActiveTool()) {
        if (tool->ApplyPendingCrop(toolContext)) return;
    }
    if (!document->GetSelection().IsActive()) {
        if (statusHint) statusHint->SetText(Tr("Nothing is selected: drag an area with a selection tool, or with the Crop tool, first"));
        return;
    }
    document->CropTo(document->GetSelection().GetBounds());
    surface->ZoomToFit();
}

void UltraPaintWindow::CmdFlip(bool horizontal) {
    CommitTextEdit();
    if (!document) return;
    if (!document->GetSelection().IsActive()) {
        if (horizontal) document->FlipHorizontal(); else document->FlipVertical();
        return;
    }
    if (StopsAtTextLayer(horizontal ? Tr("Flip Selection Horizontally") : Tr("Flip Selection Vertically"))) return;
    if (!document->FlipSelection(horizontal) && statusHint) statusHint->SetText(Tr("The active layer is locked"));
}

void UltraPaintWindow::CmdRotate90(bool clockwise) {
    CommitTextEdit();
    if (!document) return;
    document->Rotate90(clockwise);
    surface->ZoomToFit();
}

void UltraPaintWindow::CmdStraighten() {
    CommitTextEdit();
    if (!document) return;
#ifdef HAS_LIBVIPS
    LiftPreview();   // the lines are looked for in the picture, not in an adjustment of it
    const std::optional<double> skew = document->FindSkew();
    // Less than this is a pixel and a half over a sheet at 200 dpi: every turn
    // softens the picture a little, and that is not worth it.
    constexpr double kLeastAngle = 0.05;
    std::string result;
    if (!skew) {
        result = Tr("No lines of text or straight edges found to straighten the image by");
    } else if (std::abs(*skew) < kLeastAngle) {
        result = Tr("The image is straight already");
    } else if (!document->Straighten(*skew)) {
        result = TrF("{0} could not be applied", Tr("Straighten"));
    } else {
        result = TrF("Straightened by {0}°", std::round(std::abs(*skew) * 10.0) / 10.0);
    }
    SchedulePreviewRefresh();
    if (statusHint) statusHint->SetText(result);
#else
    UltraCanvasDialogManager::ShowError(Tr("Filters need a build with libvips."), Tr("Straighten"), nullptr, window.get());
#endif
}

void UltraPaintWindow::CmdFlatten() { CommitTextEdit(); if (document) document->FlattenImage(); }

// ===========================================================================
// LAYER COMMANDS
// ===========================================================================

void UltraPaintWindow::CmdLayerAdd() { CommitTextEdit(); if (document) document->AddLayer(); }
void UltraPaintWindow::CmdLayerDuplicate() { CommitTextEdit(); if (document) document->DuplicateLayer(document->GetActiveLayerIndex()); }
void UltraPaintWindow::CmdLayerDelete() {
    CommitTextEdit();
    if (!document) return;
    if (document->GetLayerCount() <= 1) { if (statusHint) statusHint->SetText(Tr("The last layer cannot be deleted")); return; }
    document->RemoveLayer(document->GetActiveLayerIndex());
}
void UltraPaintWindow::CmdLayerMergeDown() { CommitTextEdit(); if (document) document->MergeLayerDown(document->GetActiveLayerIndex()); }
void UltraPaintWindow::CmdLayerMove(int delta) {
    CommitTextEdit();
    if (!document) return;
    const int i = document->GetActiveLayerIndex();
    document->MoveLayer(i, i + delta);
}

void UltraPaintWindow::CmdLayerProperties() {
    CommitTextEdit();
    if (!document) return;
    auto layer = document->GetActiveLayer();
    if (!layer) return;
    UltraPaintLayerProps init;
    init.name = layer->name; init.opacity = layer->opacity; init.visible = layer->visible; init.locked = layer->locked;
    const auto& modes = AllRasterBlendModes();
    const auto it = std::find(modes.begin(), modes.end(), layer->blendMode);
    init.blendIndex = it == modes.end() ? 0 : static_cast<int>(it - modes.begin());
    auto dlg = std::make_shared<UltraPaintLayerDialog>(init);
    dlg->onAccept = [this](const UltraPaintLayerProps& r) {
        const int i = document->GetActiveLayerIndex();
        document->SetLayerName(i, r.name);
        document->SetLayerOpacity(i, r.opacity);
        document->SetLayerBlendMode(i, AllRasterBlendModes()[static_cast<size_t>(std::max(0, r.blendIndex))]);
        document->SetLayerVisible(i, r.visible);
        document->SetLayerLocked(i, r.locked);
    };
    ShowDialog(dlg);
}

// ===========================================================================
// SELECT COMMANDS
// ===========================================================================

void UltraPaintWindow::CmdSelectAll() { CommitTextEdit(); if (document) { document->GetSelection().SelectAll(); document->CommitSelectionChange(Tr("Select All")); } }
void UltraPaintWindow::CmdSelectNone() { CommitTextEdit(); if (document) { document->GetSelection().SelectNone(); document->CommitSelectionChange(Tr("Deselect")); } }
void UltraPaintWindow::CmdSelectInvert() { CommitTextEdit(); if (document) { document->GetSelection().Invert(); document->CommitSelectionChange(Tr("Invert Selection")); } }

void UltraPaintWindow::CmdSelectFromAlpha() {
    CommitTextEdit();
    if (!document) return;
    auto layer = document->GetActiveLayer();
    if (!layer) return;
    std::vector<uint8_t> mask(static_cast<size_t>(layer->GetWidth()) * layer->GetHeight());
    for (int y = 0; y < layer->GetHeight(); ++y) {
        const uint8_t* row = layer->Row(y);
        for (int x = 0; x < layer->GetWidth(); ++x) mask[static_cast<size_t>(y) * layer->GetWidth() + x] = row[static_cast<size_t>(x) * 4 + 3];
    }
    document->GetSelection().SetMask(mask);
    document->CommitSelectionChange(Tr("Select from Alpha"));
}

void UltraPaintWindow::CmdSelectModify(int kind) {
    CommitTextEdit();
    if (!document) return;
    if (!document->GetSelection().IsActive()) { if (statusHint) statusHint->SetText(Tr("Nothing is selected")); return; }
    const std::string title = kind == 0 ? Tr("Feather Selection") : kind == 1 ? Tr("Grow Selection") : Tr("Shrink Selection");
    const std::string prompt = kind == 0 ? Tr("Feather radius (pixels):")
                             : kind == 1 ? Tr("Grow by (pixels):") : Tr("Shrink by (pixels):");
    UltraCanvasDialogManager::ShowInputDialog(prompt, title, "4", InputType::Number,
        [this, kind](DialogResult r, const std::string& text) {
            if (r != DialogResult::OK) return;
            const int n = std::clamp(std::atoi(text.c_str()), 0, 500);
            if (n <= 0) return;
            UCRasterSelection& sel = document->GetSelection();
            if (kind == 0) sel.Feather(n); else if (kind == 1) sel.Grow(n); else sel.Shrink(n);
            document->CommitSelectionChange(kind == 0 ? Tr("Feather") : kind == 1 ? Tr("Grow Selection") : Tr("Shrink Selection"));
        }, window.get());
}

// ===========================================================================
// ADJUST / FILTER
// ===========================================================================

#ifdef HAS_LIBVIPS
namespace {
    // FNV-1a over the pixels, a word at a time: tells whether a layer still
    // holds what the preview left in it without keeping a second copy.
    uint64_t PixelHash(const UCRasterLayer& layer) {
        uint64_t h = 1469598103934665603ULL;
        const uint8_t* p = layer.Data();
        const size_t n = layer.DataSize();
        size_t i = 0;
        for (; i + 8 <= n; i += 8) {
            uint64_t w;
            std::memcpy(&w, p + i, 8);
            h = (h ^ w) * 1099511628211ULL;
        }
        for (; i < n; ++i) h = (h ^ p[i]) * 1099511628211ULL;
        return h;
    }
}

void UltraPaintWindow::BeginPreview() {
    if (!document) return;
    previewActive = true;
    previewOp = nullptr;
    SyncPreviewTarget();
}

std::shared_ptr<UCRasterLayer> UltraPaintWindow::SyncPreviewTarget() {
    auto shownOn = previewLayer.lock();
    const bool sameDocument = document && previewDocument.lock() == document;
    // Painted on, undone, redone by something other than the preview: what
    // the layer holds now is the user's, and the preview starts from it.
    const bool changedElsewhere = shownOn && PixelHash(*shownOn) != previewShownHash;
    auto active = document ? document->GetActiveLayer() : nullptr;
    if (shownOn && shownOn == active && sameDocument && !changedElsewhere) return active;

    // The target moved - a pasted layer on top, another image: the layer
    // left behind gets its own pixels back, unless it left with its document.
    if (shownOn && sameDocument && !changedElsewhere && previewOriginal && LayerIndexOf(*document, shownOn) >= 0) {
        shownOn->CopyFrom(*previewOriginal, 0, 0);
        document->NotifyChanged(shownOn->GetRect());
    }
    previewOriginal.reset();
    previewLayer.reset();
    previewDocument = document;
    if (!active || active->locked || active->IsTextLayer()) {
        if (statusHint && active) {
            statusHint->SetText(active->locked ? Tr("The active layer is locked") : Tr("The active layer is a text layer"));
        }
        return nullptr;
    }
    previewOriginal = active->Clone();
    previewLayer = active;
    previewShownHash = PixelHash(*active);
    if (previewSourceChanged) previewSourceChanged(*active);
    return active;
}

void UltraPaintWindow::LiftPreview() {
    if (!previewActive) return;
    auto shownOn = previewLayer.lock();
    // Unless something else changed the layer since: then its pixels are the
    // user's (see SyncPreviewTarget).
    if (document && shownOn && previewOriginal && previewDocument.lock() == document &&
        PixelHash(*shownOn) == previewShownHash && LayerIndexOf(*document, shownOn) >= 0) {
        shownOn->CopyFrom(*previewOriginal, 0, 0);
        document->NotifyChanged(shownOn->GetRect());
    }
    previewOriginal.reset();
    previewLayer.reset();
    previewDocument.reset();
}

void UltraPaintWindow::SchedulePreviewRefresh() {
    if (!previewActive || previewRefreshPending) return;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    previewRefreshPending = true;
    std::weak_ptr<bool> alive = lifeToken;
    app->PostToUIThread([this, alive]() {
        if (alive.expired()) return;
        previewRefreshPending = false;
        // Not under a brush that is down: the end of the stroke asks again.
        if (!previewActive || !document || toolPressed) return;
        auto shownOn = previewLayer.lock();
        if (shownOn && shownOn == document->GetActiveLayer() && previewDocument.lock() == document &&
            PixelHash(*shownOn) == previewShownHash) return;   // nothing under the preview changed
        ShowPreview(previewOp);
    });
}

void UltraPaintWindow::ShowPreview(const std::function<PixelFX::PFXImage(const PixelFX::PFXImage&)>& op) {
    if (!previewActive || !document) return;
    previewOp = op;
    auto layer = SyncPreviewTarget();
    if (!layer || !previewOriginal) return;
    if (!op) {   // preview off: show the original
        layer->CopyFrom(*previewOriginal, 0, 0);
        previewShownHash = PixelHash(*layer);
        document->NotifyChanged(layer->GetRect());
        return;
    }
    try {
        UCRasterLayer result;
        if (!result.FromPixelFX(op(previewOriginal->ToPixelFX())) ||
            result.GetWidth() != layer->GetWidth() || result.GetHeight() != layer->GetHeight()) return;
        const UCRasterSelection& sel = document->GetSelection();
        layer->CopyFrom(*previewOriginal, 0, 0);
        const Rect2Di area = sel.IsActive() ? sel.GetBounds() : layer->GetRect();
        for (int y = area.y; y < area.y + area.height; ++y) {
            const uint8_t* s = result.Row(y);
            uint8_t* d = layer->Row(y);
            for (int x = area.x; x < area.x + area.width; ++x) {
                const int cov = sel.Coverage(x, y);
                if (!cov) continue;
                const uint8_t* sp = s + static_cast<size_t>(x) * 4;
                uint8_t* dp = d + static_cast<size_t>(x) * 4;
                for (int c = 0; c < 4; ++c) dp[c] = static_cast<uint8_t>(dp[c] + ((sp[c] - dp[c]) * cov + 127) / 255);
            }
        }
    } catch (const std::exception& e) {
        layer->CopyFrom(*previewOriginal, 0, 0);
        if (statusHint) statusHint->SetText(TrF("Filter failed: {0}", e.what()));
    }
    previewShownHash = PixelHash(*layer);
    document->NotifyChanged(layer->GetRect());
}

void UltraPaintWindow::EndPreview(bool commit, const std::string& label,
                                  const std::function<PixelFX::PFXImage(const PixelFX::PFXImage&)>& op) {
    if (!previewActive) return;
    // Whatever the image became while the dialog was open is what it applies to.
    auto layer = document ? SyncPreviewTarget() : nullptr;
    previewActive = false;
    if (layer && previewOriginal) {
        // put the original back silently, then apply through the document so
        // the change is one undo entry
        layer->CopyFrom(*previewOriginal, 0, 0);
        document->InvalidateComposite();
        if (commit && op) {
            if (!document->ApplyFilterToLayer(label, LayerIndexOf(*document, layer), op) && statusHint)
                statusHint->SetText(TrF("{0} could not be applied", label));
        } else {
            document->NotifyChanged(layer->GetRect());
        }
    } else if (commit && op && statusHint) {
        statusHint->SetText(TrF("{0} could not be applied", label));
    }
    previewOriginal.reset();
    previewLayer.reset();
    previewDocument.reset();
    previewOp = nullptr;
    previewSourceChanged = nullptr;
}
#endif

std::vector<std::shared_ptr<UCRasterLayer>> UltraPaintWindow::LayersForCopy() const {
    std::vector<std::shared_ptr<UCRasterLayer>> stack = document->GetLayers();
#ifdef HAS_LIBVIPS
    // The Adjust panel's preview stays in, as Save keeps it.
    const auto shownOn = previewLayer.lock();
    if (previewActive && !adjustPreviewing && shownOn && previewOriginal && previewDocument.lock() == document &&
        PixelHash(*shownOn) == previewShownHash) {
        const int index = LayerIndexOf(*document, shownOn);
        if (index >= 0) stack[index] = previewOriginal;
    }
#endif
    if (TypedTextWaits()) {
        std::string error;
        if (auto text = RenderTypedText(*textSession, *textEditor->GetDocument(), error)) {
            const int index = LayerIndexOf(*document, textSession->layer);
            if (index >= 0) stack[index] = text;
            else stack.insert(stack.begin() + document->GetActiveLayerIndex() + 1, text);
        }
    }
    return stack;
}

void UltraPaintWindow::CmdFilter(const PaintFilter& filter) {
    if (StopsAtTextLayer(filter.DisplayTitle())) return;
#ifdef HAS_LIBVIPS
    if (!document || !filter.apply) return;
    auto layer = document->GetActiveLayer();
    if (!layer || layer->locked) { if (statusHint) statusHint->SetText(Tr("The active layer is locked")); return; }
    if (previewActive) {
        if (statusHint) statusHint->SetText(adjustPreviewing ? Tr("Apply or reset the adjustments first")
                                                              : Tr("Finish the open filter dialog first"));
        return;
    }
    auto apply = filter.apply;
    if (!filter.HasParams()) {
        std::vector<float> none;
        if (!document->ApplyFilter(filter.DisplayTitle(), [apply, none](const PixelFX::PFXImage& img) { return apply(img, none); }) && statusHint)
            statusHint->SetText(TrF("{0} could not be applied", filter.DisplayName()));
        return;
    }
    BeginPreview();
    auto dlg = std::make_shared<UltraPaintFilterDialog>(filter);
    const std::string label = filter.DisplayTitle();
    dlg->onPreview = [this, apply](const std::vector<float>& values) {
        if (values.empty()) { ShowPreview(nullptr); return; }
        ShowPreview([apply, values](const PixelFX::PFXImage& img) { return apply(img, values); });
    };
    dlg->onAccept = [this, apply, label](const std::vector<float>& values) {
        EndPreview(true, label, [apply, values](const PixelFX::PFXImage& img) { return apply(img, values); });
    };
    dlg->onCancel = [this, label]() { EndPreview(false, label, nullptr); };
    ShowDialog(dlg);
    // initial preview with the defaults
    ShowPreview([apply, v = dlg->GetValues()](const PixelFX::PFXImage& img) { return apply(img, v); });
#else
    (void)filter;
    UltraCanvasDialogManager::ShowError(Tr("Filters need a build with libvips."), Tr("Filter"), nullptr, window.get());
#endif
}

// ===========================================================================
// THE ADJUST PANEL
// ===========================================================================

void UltraPaintWindow::CmdAdjust(const std::string& section) {
    if (!adjustPanel) return;
    if (adjustMode && section.empty()) { CloseAdjustPanel(); return; }
    if (!adjustMode) SetAdjustMode(true);
    if (!section.empty()) adjustPanel->ExpandSection(section);
}

void UltraPaintWindow::SetAdjustMode(bool on) {
    if (!adjustPanel || !rightPanel || adjustMode == on) return;
    CommitTextEdit();
    adjustMode = on;
    if (on) adjustPanel->OfferForeground();
    rightPanel->SetVisible(!on);
    adjustPanel->SetVisible(on);
    if (body) { body->InvalidateLayout(); body->RequestRedraw(); }
    if (on) {
        ScheduleAdjustHistogram();
        if (statusHint) statusHint->SetText(Tr("Adjust: move a control and the picture follows; Apply keeps it"));
    }
}

void UltraPaintWindow::CloseAdjustPanel() {
    if (!adjustPanel || !adjustMode) return;
    if (adjustPanel->Stack().IsNeutral()) { DiscardAdjustments(); SetAdjustMode(false); return; }
    // Adjustments on the picture that are not part of it yet: kept, dropped,
    // or back to the panel.
    std::weak_ptr<bool> alive = lifeToken;
    UltraCanvasDialogManager::ShowMessage(
        Tr("The adjustments are shown on the picture but not applied yet. Apply them?"), Tr("Adjust"),
        DialogType::Question, DialogButtons::YesNoCancel,
        [this, alive](DialogResult result) {
            if (alive.expired()) return;
            if (result == DialogResult::Yes) ApplyAdjustments();
            else if (result == DialogResult::No) DiscardAdjustments();
            else return;
            SetAdjustMode(false);
        }, window.get());
}

void UltraPaintWindow::OnAdjustChanged() {
    if (adjustPreviewPending) return;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { ShowAdjustPreview(); return; }
    adjustPreviewPending = true;
    std::weak_ptr<bool> alive = lifeToken;
    app->PostToUIThread([this, alive]() {
        if (alive.expired()) return;
        adjustPreviewPending = false;
        ShowAdjustPreview();
    });
}

void UltraPaintWindow::ShowAdjustPreview() {
#ifdef HAS_LIBVIPS
    if (!adjustPanel || !document) return;
    const PaintAdjustStack::Op op = adjustPanel->Stack().Compose();
    if (!op) {
        // Every control back at neutral: the picture as it was.
        if (adjustPreviewing) { adjustPreviewing = false; EndPreview(false, Tr("Adjustments"), nullptr); }
        ScheduleAdjustHistogram();
        return;
    }
    if (!adjustPreviewing) {
        if (previewActive) {    // a filter's own window is previewing
            if (statusHint) statusHint->SetText(Tr("Finish the open filter dialog first"));
            return;
        }
        if (StopsAtTextLayer(Tr("Adjust"))) return;
        // The curve editor's backdrop: the picture before the adjustments,
        // again whenever the layer they work on changes.
        std::weak_ptr<bool> alive = lifeToken;
        previewSourceChanged = [this, alive](const UCRasterLayer& source) {
            if (alive.expired() || !adjustPanel) return;
            adjustPanel->SetSourceHistogram(ComputeImageHistogram(source.Data(), source.GetWidth(), source.GetHeight(),
                                                                  source.GetWidth() * 4, HistogramPixelFormat::RGBA8));
        };
        BeginPreview();
        adjustPreviewing = true;
    }
    ShowPreview(op);
    ScheduleAdjustHistogram();
#else
    if (statusHint) statusHint->SetText(Tr("Adjustments need a build with libvips."));
#endif
}

void UltraPaintWindow::ApplyAdjustments() {
    if (!adjustPanel) return;
#ifdef HAS_LIBVIPS
    const PaintAdjustStack& stack = adjustPanel->Stack();
    const PaintAdjustStack::Op op = stack.Compose();
    // One adjustment is named in the undo list; several are "Adjustments".
    std::string label = Tr("Adjustments");
    const std::vector<std::string> changed = stack.ChangedSteps();
    if (changed.size() == 1) {
        if (const PaintFilter* filter = stack.FilterOf(changed.front())) label = filter->DisplayTitle();
        else if (changed.front() == PaintAdjustStack::CurvesId()) label = Tr("Curves");
        else if (changed.front() == PaintAdjustStack::TintId()) label = Tr("Tint");
        else if (changed.front() == PaintAdjustStack::ColourToAlphaId()) label = Tr("Colour to Alpha");
    }
    if (adjustPreviewing) {
        adjustPreviewing = false;
        EndPreview(op != nullptr, label, op);
    } else if (op && statusHint) {
        statusHint->SetText(TrF("{0} could not be applied", label));
    }
#endif
    adjustPanel->ResetControls();
    ScheduleAdjustHistogram();
}

void UltraPaintWindow::DiscardAdjustments() {
    if (!adjustPanel) return;
#ifdef HAS_LIBVIPS
    if (adjustPreviewing) { adjustPreviewing = false; EndPreview(false, Tr("Adjustments"), nullptr); }
#endif
    adjustPanel->ResetControls();
    ScheduleAdjustHistogram();
}

void UltraPaintWindow::ScheduleAdjustHistogram() {
    if (!adjustMode || adjustHistogramPending) return;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { UpdateAdjustHistogram(); return; }
    adjustHistogramPending = true;
    std::weak_ptr<bool> alive = lifeToken;
    app->PostToUIThread([this, alive]() {
        if (alive.expired()) return;
        adjustHistogramPending = false;
        UpdateAdjustHistogram();
    });
}

void UltraPaintWindow::UpdateAdjustHistogram() {
    if (!adjustMode || !adjustPanel) return;
    ImageHistogram shown;
    auto layer = document ? document->GetActiveLayer() : nullptr;
    if (layer && layer->GetWidth() > 0 && layer->GetHeight() > 0) {
        // A sample of a large layer: every k-th pixel of every k-th row, at
        // most about 600,000 of them. The histogram's shape is the same and
        // it keeps up with a dragged slider or a brush stroke.
        const int w = layer->GetWidth(), h = layer->GetHeight();
        const double pixels = static_cast<double>(w) * h;
        const int k = std::max(1, static_cast<int>(std::ceil(std::sqrt(pixels / 600000.0))));
        if (k == 1) {
            shown = ComputeImageHistogram(layer->Data(), w, h, w * 4, HistogramPixelFormat::RGBA8);
        } else {
            const int sw = (w + k - 1) / k, sh = (h + k - 1) / k;
            std::vector<uint8_t> sample(static_cast<size_t>(sw) * sh * 4);
            for (int y = 0; y < sh; ++y) {
                const uint8_t* row = layer->Row(y * k);
                uint8_t* out = sample.data() + static_cast<size_t>(y) * sw * 4;
                for (int x = 0; x < sw; ++x) std::copy_n(row + static_cast<size_t>(x) * k * 4, 4, out + static_cast<size_t>(x) * 4);
            }
            shown = ComputeImageHistogram(sample.data(), sw, sh, sw * 4, HistogramPixelFormat::RGBA8);
        }
    }
    adjustPanel->SetHistogram(shown);
    // Nothing previewed: what is shown is what the curves start from.
    if (!adjustPreviewing) adjustPanel->SetSourceHistogram(shown);
}

// ===========================================================================
// HELP
// ===========================================================================

void UltraPaintWindow::CmdSettings() {
    // Raise the open window instead of opening a second one.
    if (auto open = settingsDialog.lock()) { open->Show(); return; }
    auto dlg = std::make_shared<UltraPaintSettingsDialog>(&settings);
    // The dialog reads this window's settings, so it must not outlive it:
    // the editor's own close takes it down (onWindowClosing), and the token
    // guards the callbacks for the turn of the loop in between.
    std::weak_ptr<bool> alive = lifeToken;
    dlg->onChanged = [this, alive]() {
        if (alive.expired()) return;
        ApplySettings();
        // The windows of one application look alike, and none of them writes
        // back the design it opened with.
        for (const auto& editor : OpenWindows()) {
            if (editor.get() == this) continue;
            editor->settings.tabDesign = settings.tabDesign;
            editor->StyleTabStrip();
        }
    };
    dlg->onWindowClosed = [this, alive]() { if (!alive.expired()) settingsDialog.reset(); };
    settingsDialog = dlg;
    ShowDialog(dlg);
}

void UltraPaintWindow::CmdAbout() {
    std::string text = std::string("UltraPaint " ULTRAPAINT_VERSION "\n\n") +
                       Tr("Bitmap editor built on the UltraCanvas framework.") + "\n" +
                       Tr("Raster editing: UCRasterDocument, brush engine, UltraCanvasPaintSurface.") + "\n" +
#ifdef HAS_LIBVIPS
                       TrF("Filters and file formats: PixelFX (libvips {0}).", PixelFX::GetVersion());
#else
                       Tr("This build has no libvips: filters and most file formats are unavailable.");
#endif
    UltraCanvasDialogManager::ShowInformation(text, Tr("About UltraPaint"), nullptr, window.get());
}

} // namespace UltraCanvas

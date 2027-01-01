// Apps/UltraVideo/UltraVideoWindow.cpp
// The editor window (UltraVideoWindow.h).
// Version: 0.16.3 - Alt+Space is a shortcut of the desktop, not the play key
// Version: 0.16.2 - the scrollbars the person chose (TakeHostShape)
// Version: 0.16.1 - the zoom slider is reached by Tab; dragging it leaves the keys with the timeline
// Version: 0.16.0 - the eye opens the Theme choice - System, Light or Dark for UltraVideo alone
//                  (the application's own look, kept across starts) - where it only flipped light and dark
// Version: 0.7.0 - the theme under the Own policy: the provider picks the palette (the project's look or the desktop's) and takes the host's fonts; ApplyOwnLooks after the theme
// Version: 0.15.0 - the text bar's font list (the framework's font picker): the project's title
//                  fonts under "In this document", the recent fonts kept in the settings
//                  (text.recentFonts in settings.json)
// Version: 0.14.0 - the export's progress window names its size, frame rate, codec and sound; the
//                  path in "Saved ..." keeps its backslashes (escaped for the Markdown message)
// Version: 0.13.0 - selected words of a title take a letter spacing and a colour (the Clip
//                  panel's, while words are selected) of their own; a size typed into the text
//                  bar (or a font looked up by its letters) no longer finishes the title
// Version: 0.12.0 - titles typed on the frame with the text bar, drawn by UltraCanvas as the engine's
//                  text renderer (VideoFXUltraCanvasText) for the viewer and the export
// Version: 0.11.0 - a tile's press arms the file drag as a button's arms the others: one filter, one cancel for all four
// Version: 0.10.1 - the bin notes and the title styles' hints wrap to their width, as tall as their text
// Version: 0.10.0 - one carried drag for files, effect presets and title styles; a title dragged onto its lane
// Version: 0.9.0 - presets on overlay clips, by click or drop; a slider's drag one undo step
// Version: 0.8.0 - an effect preset dragged from its bin button onto a clip
// Version: 0.7.0 - the panels, controls, buttons, labels and dialogs follow the theme; the draft at the project's shape, its settings from the document
// Version: 0.6.0 - OpenFiles: files handed over by a second start
// Version: 0.5.0 - Import, the overlay and a sound on A2 offer FileLoader's types the engine reads
// Version: 0.4.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#include "UltraVideoWindow.h"
#include "UltraVideoFormats.h"
#include "UltraVideoMapping.h"
#include "VideoFXUltraCanvasText.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasAppSettings.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRasterText.h"
#include "UltraCanvasVideoTimelineModel.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <locale>
#include <sstream>
#include <system_error>

// ULTRAVIDEO_VERSION comes from the build alone: CMake reads the first line
// of Docs/UltraVideo/CHANGELOG.md and passes it as a compile definition.
#ifndef ULTRAVIDEO_VERSION
#error "ULTRAVIDEO_VERSION is not defined: build through CMake, which reads it from Docs/UltraVideo/CHANGELOG.md"
#endif

using namespace UltraCanvas;
using namespace VideoFX;
namespace fs = std::filesystem;

namespace UltraVideo {

namespace {

constexpr unsigned kTickMs = 20;
constexpr int kMessageTicks = 200;       // 4 s
constexpr double kMinZoom = 2.0;
constexpr double kMaxZoom = 2000.0;

// Free text into a dialog's message, which is Markdown: a Windows path's
// backslashes would otherwise escape the letter after them and vanish
std::string EscapeMarkdown(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (const char c : text) {
        if (c == '\\' || c == '*' || c == '_' || c == '`' || c == '[' || c == ']' || c == '<' || c == '>' ||
            c == '$' || c == '#' || c == '|' || c == '~')
            out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

const char* VideoCodecName(VideoFXVideoCodec codec, VideoFXContainer container) {
    if (codec == VideoFXVideoCodec::Auto) {
        switch (container) {
            case VideoFXContainer::WebM: codec = VideoFXVideoCodec::VP9; break;
            case VideoFXContainer::GIF: codec = VideoFXVideoCodec::GIF; break;
            default: codec = VideoFXVideoCodec::H264; break;
        }
    }
    switch (codec) {
        case VideoFXVideoCodec::H264: return "H.264";
        case VideoFXVideoCodec::H265: return "H.265";
        case VideoFXVideoCodec::VP8: return "VP8";
        case VideoFXVideoCodec::VP9: return "VP9";
        case VideoFXVideoCodec::AV1: return "AV1";
        case VideoFXVideoCodec::MPEG4: return "MPEG-4";
        case VideoFXVideoCodec::MJPEG: return "MJPEG";
        case VideoFXVideoCodec::ProRes: return "ProRes";
        case VideoFXVideoCodec::FFV1: return "FFV1";
        case VideoFXVideoCodec::GIF: return "GIF";
        default: return "";
    }
}

const char* AudioCodecName(VideoFXAudioCodec codec, VideoFXContainer container) {
    if (codec == VideoFXAudioCodec::Auto) {
        switch (container) {
            case VideoFXContainer::WebM: case VideoFXContainer::OGG: codec = VideoFXAudioCodec::Opus; break;
            case VideoFXContainer::MP3: codec = VideoFXAudioCodec::MP3; break;
            case VideoFXContainer::WAV: codec = VideoFXAudioCodec::PCM16; break;
            case VideoFXContainer::FLAC: codec = VideoFXAudioCodec::FLAC; break;
            case VideoFXContainer::GIF: codec = VideoFXAudioCodec::Disabled; break;
            default: codec = VideoFXAudioCodec::AAC; break;
        }
    }
    switch (codec) {
        case VideoFXAudioCodec::AAC: return "AAC";
        case VideoFXAudioCodec::MP3: return "MP3";
        case VideoFXAudioCodec::Opus: return "Opus";
        case VideoFXAudioCodec::Vorbis: return "Vorbis";
        case VideoFXAudioCodec::FLAC: return "FLAC";
        case VideoFXAudioCodec::PCM16: return "PCM";
        default: return "";
    }
}

// What the export writes, in one line under the file name in the progress
// window: "1920 × 1080 · 25 fps · H.264 · AAC stereo". The engine's rules
// for what the settings leave open: no size takes the project's, one side
// alone keeps the project's shape (even numbers, as the encoders want), no
// rate takes the project's, no channel count is stereo.
std::string ExportSummary(const VideoFXExportSettings& s, const Document& doc) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    const char* dot = " \xC2\xB7 ";
    const bool video = s.videoCodec != VideoFXVideoCodec::Disabled;
    if (video) {
        const int docW = std::max(1, doc.Width()), docH = std::max(1, doc.Height());
        int w = s.width, h = s.height;
        auto even = [](double v) { return std::max(2, static_cast<int>(std::lround(v / 2.0)) * 2); };
        if (w <= 0 && h <= 0) { w = docW; h = docH; }
        else if (w <= 0) w = even(static_cast<double>(h) * docW / docH);
        else if (h <= 0) h = even(static_cast<double>(w) * docH / docW);
        const double fps = s.frameRate > 0.0 ? s.frameRate : doc.FrameRate();
        out << w << " \xC3\x97 " << h << dot;
        if (std::fabs(fps - std::round(fps)) < 0.01) out << static_cast<int>(std::lround(fps));
        else out << std::fixed << std::setprecision(2) << fps;
        out << ' ' << Tr("fps");
        const char* codec = VideoCodecName(s.videoCodec, s.container);
        if (*codec) out << dot << codec;
    }
    const char* audio = AudioCodecName(s.audioCodec, s.container);
    if (video) out << dot;
    if (!*audio) {
        out << Tr("no sound");
    } else {
        out << audio << ' ' << (s.channels == 1 ? Tr("mono") : s.channels > 2 ? std::to_string(s.channels) + " ch" : Tr("stereo"));
        out.unsetf(std::ios::floatfield);
        if (s.sampleRate > 0) out << ' ' << std::setprecision(3) << s.sampleRate / 1000.0 << " kHz";
        if (s.audioBitRate > 0) out << ' ' << s.audioBitRate / 1000 << " kbit/s";
    }
    return out.str();
}

bool IsProjectFile(const std::string& path) {
    return PathToUtf8(PathFromUtf8(path).extension()) == ".ultravideo";
}

double ZoomToSlider(double pixelsPerSecond) {
    return std::log(std::clamp(pixelsPerSecond, kMinZoom, kMaxZoom) / kMinZoom) / std::log(kMaxZoom / kMinZoom);
}

double SliderToZoom(double value) {
    return kMinZoom * std::pow(kMaxZoom / kMinZoom, std::clamp(value, 0.0, 1.0));
}

} // namespace

UltraVideoWindow::UltraVideoWindow(UltraCanvasApplication& app) : app_(app) {}

UltraVideoWindow::~UltraVideoWindow() {
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    if (timer_) app_.StopTimer(timer_);
    if (job_) job_->Cancel();
    if (draftJob_) draftJob_->Cancel();
    viewer_.HideDraft();
    RemoveDraftFile(draftPath_);
    RemoveDraftFile(draftPending_);
}

// ============================================================================
// building
// ============================================================================
bool UltraVideoWindow::Create(const std::vector<std::string>& paths) {
    // The design's palette as the framework theme, under the application's
    // Own policy: the provider picks the palette - the look a saved project
    // brought, else the application's own (the eye's choice: System, Light
    // or Dark, which the host appearance carries) - and takes the host's fonts; the policy calls it now and on
    // every change of the desktop, and the change handler re-applies the
    // window's own looks after the elements that follow have re-styled.
    app_.SetThemePolicy(ThemePolicy::Own);
    app_.SetThemeProvider([this](const HostAppearance& host) {
        dark_ = document_.view.darkChosen ? document_.view.dark : host.dark;
        palette_ = &PaletteFor(dark_);
        UltraCanvasTheme theme = ThemeFor(*palette_);
        theme.TakeHostFonts(host);
        theme.TakeHostShape(host);
        return theme;
    });
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) {
        if (built_) ApplyOwnLooks();
    });
    WindowConfig config;
    config.title = std::string("Untitled - UltraVideo ") + ULTRAVIDEO_VERSION;
    config.width = 1440;
    config.height = 860;
    config.minWidth = 960;
    config.minHeight = 600;
    config.backgroundColor = ToColor(palette_->Bg000);
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    window->AddChild(BuildAppBar());

    // The work area over the timeline dock
    rows_ = CreateVerticalSplitPane("uv.rows", 0, 0, 1440, 820);
    rows_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0))
        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto work = rows_->AddPane(100.0 - document_.view.dockPercent);
    auto dockPane = rows_->AddPane(document_.view.dockPercent);
    rows_->SetPaneMinSize(0, 240);
    rows_->SetPaneMinSize(1, 160);
    rows_->onWeightsChanged = [this](const std::vector<double>& weights) {
        if (weights.size() == 2 && weights[0] + weights[1] > 0.0)
            document_.view.dockPercent = static_cast<int>(std::lround(100.0 * weights[1] / (weights[0] + weights[1])));
    };

    // The three columns
    columns_ = CreateHorizontalSplitPane("uv.columns", 0, 0, 1440, 540);
    columns_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // the splitters' width once; their colours follow the theme
    for (auto& pane : {rows_, columns_}) {
        SplitPaneStyle split = pane->GetSplitPaneStyle();
        split.splitterThickness = static_cast<int>(Tokens::SplitterW);
        pane->SetSplitPaneStyle(split);
        pane->SetFollowTheme(true);
    }
    auto binPane = columns_->AddPane(static_cast<double>(Tokens::BinW));
    viewerPane_ = columns_->AddPane(1440.0 - Tokens::BinW - Tokens::InspectorW);
    inspectorPane_ = columns_->AddPane(static_cast<double>(Tokens::InspectorW));
    columns_->SetPaneMinSize(0, 220);
    columns_->SetPaneMinSize(1, 320);
    columns_->SetPaneMinSize(2, 260);
    for (auto& pane : {binPane, viewerPane_, inspectorPane_}) {
        pane->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    }
    binPanel_ = binPane;
    binPane->AddChild(BuildMediaBin());
    // The text bar over the viewer, shown with a title
    BuildTextBar();
    viewerPane_->AddChild(textBar_);
    viewerPane_->AddChild(viewer_.Build(*palette_));
    if (auto surface = viewer_.GetSurface()) {
        surface->onDoubleClick = [this](const Point2Df& p) {
            const int index = TitleAtViewerPoint(p);
            if (index >= 0) BeginTitleEdit(index);
        };
    }
    inspectorTabs_ = inspector_.Build(*palette_);
    inspector_.onEdit = [this](const std::string& label, std::function<void(Document&)> edit, const std::string& mergeKey) {
        Edit(label, edit, mergeKey);
    };
    inspector_.onEditEnd = [this]() { history_.EndMerge(); };
    inspector_.onAddMusic = [this]() { ImportMedia(); };
    inspector_.onUseProxies = [this](bool on) { SetUseProxies(on); };
    inspector_.onTitleColour = [this](int title, uint32_t rgb) { return ColourTitle(title, rgb); };
    proxies_.onDone = [this](const std::string& clip, ProxyMaker::State state) { ProxyDone(clip, state); };
    proxies_.onProgress = [this]() { RefreshBin(); };
    inspectorPane_->AddChild(inspectorTabs_);
    work->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    work->AddChild(columns_);

    dockPane->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dockPane->AddChild(BuildTimelineDock());
    window->AddChild(rows_);

    // the viewer's transport
    viewer_.onToStart = [this]() { StopPlayback(); SetPlayhead(0.0, false); };
    viewer_.onToEnd = [this]() { StopPlayback(); SetPlayhead(document_.Length(), false); };
    viewer_.onStepBack = [this]() { StopPlayback(); StepFrames(-1); };
    viewer_.onStepForward = [this]() { StopPlayback(); StepFrames(1); };
    viewer_.onPlayPause = [this]() { TogglePlay(); };

    // the engine's answers
    preview_.onFrame = [this](double, const VideoFXFrame& frame) { viewer_.ShowFrame(frame); };
    preview_.onOpened = [this]() { RequestFrame(); };
    preview_.onError = [this](const std::string& error) { Message("Preview: " + error); };

    window->InstallEventFilter("ultravideo-keys", [this](const UCEvent& event) { return OnKey(event); },
                               {UCEventType::KeyDown, UCEventType::Drop});
    // A drag the window carries from the bin to the timeline: a file, an
    // effect preset or a title style. A tile's or a button's press arms its
    // drag (the albums' onItemPressed and the buttons' onPress below);
    // moving away from the press starts it
    window->InstallEventFilter("ultravideo-drag", [this](const UCEvent& event) {
        if (event.type == UCEventType::MouseDown) { armedAt_ = event.pointerWindow; pointerDown_ = true; return false; }
        if (event.type == UCEventType::MouseUp) pointerDown_ = false;
        if (dragKind_ != DragKind::Nothing) {
            CarryDrag(event, event.type == UCEventType::MouseUp);
            return true;
        }
        if (armedKind_ == DragKind::Nothing) return false;
        if (event.type == UCEventType::MouseUp) { armedKind_ = DragKind::Nothing; armedKey_.clear(); return false; }   // a click: the button acts
        const int dx = event.pointerWindow.x - armedAt_.x, dy = event.pointerWindow.y - armedAt_.y;
        if (dx * dx + dy * dy < 36) return false;
        const DragKind kind = armedKind_;
        const std::string key = armedKey_;
        armedKind_ = DragKind::Nothing;
        armedKey_.clear();
        StartDrag(kind, key);
        CarryDrag(event, false);
        return true;
    }, {UCEventType::MouseDown, UCEventType::MouseMove, UCEventType::MouseUp});
    window->onWindowClosing = [this]() {
        if (history_.IsClean()) {
            app_.RequestExit();
            return true;
        }
        ConfirmThen([this]() { app_.RequestExit(); });
        return false;
    };

    built_ = true;
    ApplyPalette();   // the theme is the policy's already; this brings the window's own looks
    SweepOldDrafts();

    // What the command line brought
    if (paths.size() == 1 && IsProjectFile(paths.front())) {
        OpenProjectFile(paths.front());
    } else {
        RefreshAll();
        if (!paths.empty()) ImportFiles(paths);
    }
    history_.MarkClean();
    RefreshAppBar();
    timer_ = app_.StartTimer(kTickMs, true, [this](TimerId) { Tick(); });
    return true;
}

void UltraVideoWindow::Show() {
    if (window_) window_->Show();
}

std::shared_ptr<UltraCanvasContainer> UltraVideoWindow::BuildAppBar() {
    appBar_ = std::make_shared<UltraCanvasContainer>("uv.appbar", 0, 0, 1440, static_cast<int>(Tokens::AppbarH));
    appBar_->layout.SetFlexRow().SetFlexGap(static_cast<int>(Tokens::Space2)).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    appBar_->layoutItem.SetFlexShrink(0).SetFlexBasis(CSSLayout::Dimension::Px(Tokens::AppbarH));
    appBar_->SetPadding(0, static_cast<float>(Tokens::Space3));

    auto logo = std::make_shared<UltraCanvasButton>("uv.logo", 0, 0, 28, 28, "");
    logo->SetStyle(ButtonShape(false));
    logo->SetThemeVariant(ButtonVariant::Ghost);
    logo->SetFollowTheme(true);
    logo->SetIcon(IconPath("logo"));
    logo->SetIconSize(18, 18);
    logo->SetTooltip(std::string("UltraVideo ") + ULTRAVIDEO_VERSION);
    logo->layoutItem.SetFlexShrink(0);
    appBar_->AddChild(logo);

    title_ = CreateLabel("uv.title", 0, 0, 200, 28, "Untitled");
    title_->SetFont(Tokens::Title.family, Tokens::Title.size * 0.75f, FontWeight::Bold);
    FollowTheme(title_, LabelVariant::Heading);
    title_->layoutItem.SetFlexShrink(0);
    appBar_->AddChild(title_);
    status_ = CreateLabel("uv.status", 0, 0, 400, 28, "");
    status_->SetFont(Tokens::Body.family, Tokens::Body.size * 0.75f);
    FollowTheme(status_, LabelVariant::Muted);
    status_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    appBar_->AddChild(status_);

    undo_ = MakeIconButton("uv.undo", "undo", "Undo  Ctrl+Z");
    undo_->SetOnClick([this]() { if (history_.Undo(document_)) { RefreshAll(); Message("Undid " + history_.RedoLabel()); } });
    appBar_->AddChild(undo_);
    redo_ = MakeIconButton("uv.redo", "redo", "Redo  Ctrl+Shift+Z");
    redo_->SetOnClick([this]() { if (history_.Redo(document_)) { RefreshAll(); Message("Redid " + history_.UndoLabel()); } });
    appBar_->AddChild(redo_);
    auto gap = std::make_shared<UltraCanvasContainer>("uv.appbar.gap", 0, 0, 12, 28);
    gap->layoutItem.SetFlexShrink(0);
    appBar_->AddChild(gap);
    open_ = MakeIconButton("uv.open", "film", "Open project  Ctrl+O");
    open_->SetOnClick([this]() { OpenProject(); });
    appBar_->AddChild(open_);
    save_ = MakeIconButton("uv.save", "duplicate", "Save  Ctrl+S");
    save_->SetOnClick([this]() { SaveProject(); });
    appBar_->AddChild(save_);
    import_ = MakeIconButton("uv.import", "upload", "Import media  Ctrl+I");
    import_->SetOnClick([this]() { ImportMedia(); });
    appBar_->AddChild(import_);
    story_ = MakeIconButton("uv.story", "image", "Make a story from photos and clips  Ctrl+Shift+N");
    story_->SetOnClick([this]() { MakeStory(); });
    appBar_->AddChild(story_);
    theme_ = MakeIconButton("uv.theme", "eye", AppLookCaption());
    // The eye opens the choice of UltraVideo's own look: System, Light or Dark
    theme_->SetOnClick([this]() { ShowThemeMenu(); });
    appBar_->AddChild(theme_);
    export_ = MakeTextButton("uv.export", "Export", 96, true);
    export_->SetIcon(IconPath("export"));
    export_->SetIconSize(16, 16);
    export_->SetTooltip("Export the video  Ctrl+E");
    export_->SetOnClick([this]() { Export(); });
    appBar_->AddChild(export_);
    return appBar_;
}

std::shared_ptr<UltraCanvasTabbedContainer> UltraVideoWindow::BuildMediaBin() {
    const Palette& p = *palette_;
    binTabs_ = std::make_shared<UltraCanvasTabbedContainer>("uv.bin.tabs", 0, 0, static_cast<int>(Tokens::BinW), 500);
    binTabs_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    binTabs_->SetCloseMode(TabCloseMode::NoClose);
    binTabs_->SetTabMinWidth(52);
    binTabs_->SetTabStyle(TabStyle::Flat);
    binTabs_->SetFollowTheme(true);

    // Media: the search field over the grid, or the empty state
    auto mediaPage = std::make_shared<UltraCanvasContainer>("uv.bin.media", 0, 0, static_cast<int>(Tokens::BinW), 480);
    mediaPage->layout.SetFlexColumn().SetFlexGap(static_cast<int>(Tokens::Space2)).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    mediaPage->SetPadding(static_cast<float>(Tokens::Space2));
    binSearch_ = CreateTextInput("uv.bin.search", 0, 0, 200, static_cast<int>(Tokens::ControlH));
    binSearch_->SetPlaceholder("Search media");
    TextInputStyle search = binSearch_->GetStyle();
    search.borderRadius = static_cast<int>(Tokens::RadiusSm);
    binSearch_->SetStyle(search);
    binSearch_->SetFollowTheme(true);
    binSearch_->onTextChanged = [this](const std::string&) { RefreshBin(); };
    binSearch_->layoutItem.SetFlexShrink(0);
    mediaPage->AddChild(binSearch_);

    auto makeAlbum = [&](const std::string& id, std::shared_ptr<UltraCanvasAlbum>& album, bool music) {
        album = std::make_shared<UltraCanvasAlbum>(id, 0, 0, 260, 400);
        album->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0))
            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        AlbumConfig cfg;
        cfg.layout = AlbumLayout::UniformGrid;
        cfg.sizingMode = AlbumSizingMode::ItemsPerRow;
        cfg.itemsPerRow = 2;
        cfg.gap = static_cast<int>(Tokens::Space2);
        cfg.outerPadding = 0;
        cfg.imageDisplay = AlbumImageDisplay::Crop;
        cfg.actionDisplay = AlbumActionDisplay::OnHover;
        cfg.showBorder = false;
        cfg.mode = AlbumMode::Display;       // no reorder, no selection: the hover actions, a double-click, and the window's own drag from a press
        album->SetConfig(cfg);
        album->SetFollowTheme(true);         // the panel, raised tiles, captions
        AlbumAction add;
        add.id = "add";
        add.label = music ? "Use as music" : "Add to the timeline";
        add.iconPath = IconPath("plus");
        add.onTrigger = [this, music](size_t row) {
            const std::vector<size_t>& rows = music ? musicRows_ : binRows_;
            if (row < rows.size() && rows[row] < document_.media.size()) AddMediaToTimeline(document_.media[rows[row]].path);
        };
        album->AddAction(add);
        if (!music) {
            AlbumAction over;
            over.id = "overlay";
            over.label = "Over the picture (V2)";
            over.iconPath = IconPath("image");
            over.onTrigger = [this](size_t row) {
                if (row < binRows_.size() && binRows_[row] < document_.media.size())
                    AddOverlay(document_.media[binRows_[row]].path, document_.view.playhead);
            };
            album->AddAction(over);
        } else {
            AlbumAction voice;
            voice.id = "voice";
            voice.label = "Voice-over at the playhead (A2)";
            voice.iconPath = IconPath("wave");
            voice.onTrigger = [this](size_t row) {
                if (row < musicRows_.size() && musicRows_[row] < document_.media.size())
                    AddSound(document_.media[musicRows_[row]].path, document_.view.playhead, true);
            };
            album->AddAction(voice);
            AlbumAction effect;
            effect.id = "effect";
            effect.label = "Sound effect at the playhead (A2)";
            effect.iconPath = IconPath("speaker");
            effect.onTrigger = [this](size_t row) {
                if (row < musicRows_.size() && musicRows_[row] < document_.media.size())
                    AddSound(document_.media[musicRows_[row]].path, document_.view.playhead, false);
            };
            album->AddAction(effect);
        }
        AlbumAction remove;
        remove.id = "remove";
        remove.label = "Remove from the bin";
        remove.iconPath = IconPath("trash");
        remove.onTrigger = [this, music](size_t row) {
            const std::vector<size_t>& rows = music ? musicRows_ : binRows_;
            if (row >= rows.size() || rows[row] >= document_.media.size()) return;
            const std::string path = document_.media[rows[row]].path;
            if (document_.MediaInUse(path)) {
                Message("The timeline still uses it: remove its clips first.");
                return;
            }
            Edit("Remove media", [path](Document& d) { d.RemoveMedia(path); });
        };
        album->AddAction(remove);
        album->onItemActivated = [this, music](size_t row) {
            const std::vector<size_t>& rows = music ? musicRows_ : binRows_;
            if (row < rows.size() && rows[row] < document_.media.size()) AddMediaToTimeline(document_.media[rows[row]].path);
        };
        // A tile's press arms the window's file drag, as a button's press
        // arms an effect's or a title's; the window lets the album go when
        // the drag starts (StartDrag), so no reorder follows the press
        album->onItemPressed = [this, music](size_t row) {
            const std::vector<size_t>& rows = music ? musicRows_ : binRows_;
            if (row >= rows.size() || rows[row] >= document_.media.size()) return;
            const MediaItem& m = document_.media[rows[row]];
            if (m.error.empty()) ArmDrag(DragKind::File, m.path);   // a file that failed to load has nothing to put on the timeline
        };
    };
    makeAlbum("uv.bin.album", binAlbum_, false);
    mediaPage->AddChild(binAlbum_);

    // The empty state: the drop zone with the two ways in
    binEmpty_ = CreateLabel("uv.bin.empty", 0, 0, 240, 120,
                            "Drop clips here to start\n\nVideos, photos and songs. Or import them with the button above, "
                            "or make a story from photos with the picture button.");
    binEmpty_->SetFont(Tokens::Body.family, Tokens::Body.size * 0.75f);
    FollowTheme(binEmpty_, LabelVariant::Muted);
    binEmpty_->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
    binEmpty_->layoutItem.SetFlexShrink(0);
    binEmpty_->SetPadding(static_cast<float>(Tokens::Space4));
    mediaPage->AddChild(binEmpty_);
    binTabs_->AddTab("Media", mediaPage);

    auto musicPage = std::make_shared<UltraCanvasContainer>("uv.bin.musicPage", 0, 0, static_cast<int>(Tokens::BinW), 480);
    musicPage->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    musicPage->SetPadding(static_cast<float>(Tokens::Space2));
    makeAlbum("uv.bin.music", musicAlbum_, true);
    musicPage->AddChild(musicAlbum_);
    binTabs_->AddTab("Music", musicPage);

    // Titles: one button per style, each adding a span at the playhead
    auto titlesPage = std::make_shared<UltraCanvasContainer>("uv.bin.titlesPage", 0, 0, static_cast<int>(Tokens::BinW), 480);
    titlesPage->layout.SetFlexColumn().SetFlexGap(static_cast<int>(Tokens::Space2)).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    titlesPage->SetPadding(static_cast<float>(Tokens::Space3));
    titlesNote_ = CreateLabel("uv.bin.titles", 0, 0, 240, 40,
                              "A click puts a title on the title lane at the playhead, or drag one there at a time; trim it and set its text in the inspector.");
    titlesNote_->SetFont(Tokens::Caption.family, Tokens::Caption.size * 0.75f);
    WrapToWidth(titlesNote_);
    FollowTheme(titlesNote_, LabelVariant::Muted);
    titlesNote_->layoutItem.SetFlexShrink(0);
    titlesPage->AddChild(titlesNote_);
    for (const TitleStyle& st : TitleStyles()) {
        auto button = MakeTextButton(std::string("uv.bin.title.") + st.key, st.label, 240);
        button->SetIcon(IconPath("title"));
        button->SetIconSize(16, 16);
        button->SetTooltip(st.hint);
        button->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        const std::string key = st.key;
        button->SetOnClick([this, key]() { AddTitle(key, document_.view.playhead); });
        button->onPress = [this, key]() { ArmDrag(DragKind::Title, key); };   // a move away drags it onto the title lane
        titleButtons_.push_back(button);
        titlesPage->AddChild(button);
        auto hint = CreateLabel(std::string("uv.bin.titleHint.") + st.key, 0, 0, 240, 18, st.hint);
        hint->SetFont(Tokens::Caption.family, Tokens::Caption.size * 0.75f);
        WrapToWidth(hint);
        hint->layoutItem.SetFlexShrink(0);
        FollowTheme(hint, LabelVariant::Faint);
        titlesPage->AddChild(hint);
    }
    binTabs_->AddTab("Titles", titlesPage);

    // Effects: one button per preset, each putting it on the selected clip
    auto effectsPage = std::make_shared<UltraCanvasContainer>("uv.bin.effectsPage", 0, 0, static_cast<int>(Tokens::BinW), 480);
    effectsPage->layout.SetFlexColumn().SetFlexGap(static_cast<int>(Tokens::Space1)).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    effectsPage->SetPadding(static_cast<float>(Tokens::Space3));
    effectsNote_ = CreateLabel("uv.bin.effects", 0, 0, 240, 40,
                               "A click puts the effect on the selected clip, or drag it onto a clip; the inspector lists the clip's effects and removes them.");
    effectsNote_->SetFont(Tokens::Caption.family, Tokens::Caption.size * 0.75f);
    WrapToWidth(effectsNote_);
    FollowTheme(effectsNote_, LabelVariant::Muted);
    effectsNote_->layoutItem.SetFlexShrink(0);
    effectsPage->AddChild(effectsNote_);
    for (const bool blurGroup : {false, true}) {
        auto heading = CreateLabel(blurGroup ? "uv.bin.effects.detail" : "uv.bin.effects.looks", 0, 0, 240, 22,
                                   blurGroup ? "Blur and detail" : "Colour looks");
        heading->SetFont(Tokens::Caption.family, Tokens::Caption.size * 0.75f);
        heading->layoutItem.SetFlexShrink(0);
        FollowTheme(heading, LabelVariant::Faint);
        effectsPage->AddChild(heading);
        for (const EffectPreset& e : EffectPresets()) {
            if (e.blur != blurGroup) continue;
            auto button = MakeTextButton(std::string("uv.bin.effect.") + e.key, e.label, 240);
            button->SetIcon(IconPath("fx"));
            button->SetIconSize(16, 16);
            button->SetTooltip(e.hint);
            button->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
            const std::string key = e.key;
            button->SetOnClick([this, key]() { ApplyEffect(key); });
            button->onPress = [this, key]() { ArmDrag(DragKind::Effect, key); };   // a move away starts the drag
            effectButtons_.push_back(button);
            effectsPage->AddChild(button);
        }
    }
    binTabs_->AddTab("Effects", effectsPage);

    (void)p;
    return binTabs_;
}

std::shared_ptr<UltraCanvasToolbar> UltraVideoWindow::BuildTimelineToolbar() {
    timelineBar_ = std::make_shared<UltraCanvasToolbar>("uv.timelineBar", 0, 0, 1440, static_cast<int>(Tokens::ToolbarH));
    timelineBar_->layoutItem.SetFlexShrink(0).SetFlexBasis(CSSLayout::Dimension::Px(Tokens::ToolbarH))
        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ToolbarAppearance bar;
    bar.style = ToolbarStyle::Flat;
    bar.showIconLabels = false;
    bar.hasShadow = false;
    bar.iconSize = ToolbarIconSize::Small;
    timelineBar_->SetAppearance(bar);
    timelineBar_->SetFollowTheme(true);

    toolSelect_ = MakeIconButton("uv.tool.select", "select", "Select  V");
    toolSelect_->SetOnClick([this]() { SetTool(TimelineTool::Select); });
    toolBlade_ = MakeIconButton("uv.tool.blade", "blade", "Blade  B");
    toolBlade_->SetOnClick([this]() { SetTool(TimelineTool::Blade); });
    toolTrim_ = MakeIconButton("uv.tool.trim", "clipIn", "Trim  T");
    toolTrim_->SetOnClick([this]() { SetTool(TimelineTool::Trim); });
    toolSlip_ = MakeIconButton("uv.tool.slip", "slip", "Slip  Y");
    toolSlip_->SetOnClick([this]() { SetTool(TimelineTool::Slip); });
    for (auto& b : {toolSelect_, toolBlade_, toolTrim_, toolSlip_}) timelineBar_->AddChild(b);
    timelineBar_->AddSeparator("uv.sep1");
    split_ = MakeIconButton("uv.act.split", "split", "Split at the playhead  S");
    split_->SetOnClick([this]() { SplitAtPlayhead(); });
    delete_ = MakeIconButton("uv.act.delete", "trash", "Delete  Del");
    delete_->SetOnClick([this]() { DeleteSelection(); });
    marker_ = MakeIconButton("uv.act.marker", "marker", "Add a marker  M");
    marker_->SetOnClick([this]() { AddMarker(); });
    for (auto& b : {split_, delete_, marker_}) timelineBar_->AddChild(b);
    timelineBar_->AddSeparator("uv.sep2");
    magnet_ = MakeIconButton("uv.mode.magnet", "magnet", "Magnetic main track  P");
    magnet_->SetOnClick([this]() {
        TimelineTrack* track = nullptr;
        TimelineModel model = BuildTimelineModel(document_);
        track = model.FindTrack(kMainTrackId);
        const bool on = track ? !track->magnetic : true;
        Message(on ? "The main track closes its gaps again." : "Gaps on the main track stay as they are.");
        (void)on;
    });
    magnet_->SetDisabled(true);   // the main track is always magnetic in this release
    snap_ = MakeIconButton("uv.mode.snap", "snap", "Snapping  N");
    snap_->SetOnClick([this]() {
        snapping_ = !snapping_;
        if (timeline_) timeline_->SetSnapping(snapping_);
        RefreshToolbarLooks();
    });
    beats_ = MakeIconButton("uv.mode.beats", "beat", "Beat marks");
    beats_->SetOnClick([this]() {
        showBeats_ = !showBeats_;
        if (timeline_) timeline_->SetShowBeats(showBeats_);
        RefreshToolbarLooks();
        if (showBeats_) RequestBeats();
        RefreshTimeline();
    });
    for (auto& b : {magnet_, snap_, beats_}) timelineBar_->AddChild(b);
    timelineBar_->AddStretch();

    playheadField_ = CreateTimecodeField("uv.playhead", 0, 0, 120, static_cast<int>(Tokens::ControlH));
    playheadField_->onCommit = [this](long long frames) { StopPlayback(); SetPlayhead(frames / document_.FrameRate(), false); };
    playheadField_->layoutItem.SetFlexShrink(0);
    timelineBar_->AddChild(playheadField_);
    lengthLabel_ = CreateLabel("uv.length", 0, 0, 100, static_cast<int>(Tokens::ControlH), "/ 00:00:00:00");
    lengthLabel_->SetFont(Tokens::Timecode.family, Tokens::Timecode.size * 0.75f);
    FollowTheme(lengthLabel_, LabelVariant::Muted);
    lengthLabel_->layoutItem.SetFlexShrink(0);
    timelineBar_->AddChild(lengthLabel_);
    timelineBar_->AddStretch();

    zoomOut_ = MakeIconButton("uv.zoom.out", "zoomOut", "Zoom out  -");
    zoomOut_->SetOnClick([this]() { if (timeline_) timeline_->ZoomBy(0.8, document_.view.playhead); });
    timelineBar_->AddChild(zoomOut_);
    zoom_ = CreateSlider("uv.zoom", 0, 0, 120, static_cast<int>(Tokens::ControlH));
    zoom_->SetRange(0.0f, 1.0f);
    zoom_->SetValue(static_cast<float>(ZoomToSlider(document_.view.pixelsPerSecond)));
    zoom_->SetValueDisplay(SliderValueDisplay::NoDisplay);
    zoom_->SetFocusOnClick(false);         // the arrow keys go on stepping the playhead
    zoom_->onValueChanged = [this](float v) { if (timeline_) timeline_->SetPixelsPerSecond(SliderToZoom(v)); };
    zoom_->layoutItem.SetFlexShrink(0);
    SliderVisualStyle zoomStyle = zoom_->GetStyle();
    zoomStyle.trackHeight = 4.0f;
    zoomStyle.handleSize = 12.0f;
    zoom_->SetStyle(zoomStyle);
    zoom_->SetFollowTheme(true);           // the colours, with the slider.handle roles
    timelineBar_->AddChild(zoom_);
    zoomIn_ = MakeIconButton("uv.zoom.in", "zoomIn", "Zoom in  =");
    zoomIn_->SetOnClick([this]() { if (timeline_) timeline_->ZoomBy(1.25, document_.view.playhead); });
    timelineBar_->AddChild(zoomIn_);
    zoomFit_ = MakeIconButton("uv.zoom.fit", "fit", "Fit the project  Shift+Z");
    zoomFit_->SetOnClick([this]() { if (timeline_) timeline_->ZoomToFit(); });
    timelineBar_->AddChild(zoomFit_);
    timelineBar_->AddSpacer(static_cast<int>(Tokens::Space2));
    return timelineBar_;
}

std::shared_ptr<UltraCanvasContainer> UltraVideoWindow::BuildTimelineDock() {
    dock_ = std::make_shared<UltraCanvasContainer>("uv.dock");
    dock_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dock_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    dock_->AddChild(BuildTimelineToolbar());

    timeline_ = CreateVideoTimeline("uv.timeline", 0, 0, 1440, 260);
    timeline_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0))
        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    timeline_->SetSnapping(snapping_);
    timeline_->SetShowBeats(showBeats_);

    // Thumbnails and peaks: decoded by the engine on its worker, delivered on the UI thread
    timeline_->thumbnailProvider = [this](const std::string& source, double in, double out, int frames, int height,
                                          std::function<void(std::vector<UCPixmapPtr>)> done) {
        const bool still = Document::KindOfPath(source) == MediaKind::Image;
        auto decoded = std::make_shared<std::vector<VideoFXFrame>>();
        preview_.Run(
            [source, in, out, frames, height, still, decoded]() {
                const int count = still ? 1 : std::max(1, frames);
                for (int i = 0; i < count; ++i) {
                    const double t = still ? 0.0 : (count > 1 ? in + (out - in) * i / (count - 1) : in);
                    // a picture that cannot be read leaves its slot empty
                    // (an empty frame, no pixmap), so the others keep their places
                    VideoFXFrame frame;
                    if (VideoFX_ExtractFrame(source, t, frame, 0, height) != VideoFXResult::Ok) frame = VideoFXFrame{};
                    decoded->push_back(std::move(frame));
                }
            },
            [decoded, frames, still, done]() {
                std::vector<UCPixmapPtr> strip;
                for (const VideoFXFrame& f : *decoded) {
                    if (f.width <= 0 || f.height <= 0 || f.pixels.size() < static_cast<size_t>(f.width) * f.height * 4) {
                        strip.push_back(nullptr);
                        continue;
                    }
                    auto pix = std::make_shared<UCPixmap>(f.width, f.height);
                    uint32_t* out = pix->GetPixelData();
                    if (!out) { strip.push_back(nullptr); continue; }
                    const uint8_t* in = f.pixels.data();
                    const size_t n = static_cast<size_t>(f.width) * f.height;
                    for (size_t i = 0; i < n; ++i, in += 4)
                        out[i] = 0xFF000000u | (static_cast<uint32_t>(in[0]) << 16) | (static_cast<uint32_t>(in[1]) << 8) | in[2];
                    pix->MarkDirty();
                    strip.push_back(pix);
                }
                if (still && !strip.empty() && strip.front()) strip.resize(static_cast<size_t>(std::max(1, frames)), strip.front());
                done(std::move(strip));
            });
    };
    timeline_->peaksProvider = [this](const std::string& source, double in, double out, double blocksPerSecond,
                                      std::function<void(WaveformChannelData)> done) {
        auto waveform = std::make_shared<VideoFXWaveform>();
        preview_.Run(
            [source, in, out, blocksPerSecond, waveform]() {
                VideoFX_ExtractWaveform(source, *waveform, blocksPerSecond, in, out);
            },
            [waveform, done]() {
                WaveformChannelData data;
                data.minValues = waveform->minValues;
                data.maxValues = waveform->maxValues;
                data.rmsValues = waveform->rmsValues;
                data.samplesPerBlock = waveform->samplesPerBlock;
                data.totalBlocks = waveform->totalBlocks;
                data.duration = waveform->duration;
                done(std::move(data));
            });
    };

    // The change loop: the element reports, the window applies and feeds back
    timeline_->onChangeRequested = [this](const TimelineChange& change) {
        Document trial = document_;
        if (!ApplyChange(trial, change)) {
            Message("That edit is not possible here.");
            return false;
        }
        Edit(DescribeChange(change), [&change](Document& d) { ApplyChange(d, change); });
        return true;
    };
    timeline_->onSelectionChanged = [this](const std::vector<std::string>& ids) {
        CommitTitleEdit();
        selectedClip_ = ids.empty() ? "" : ids.back();
        RefreshInspector();
        if (SongOfClip(selectedClip_) >= 0) inspector_.ShowAudioTab();
    };
    timeline_->onClipActivated = [this](const std::string& id) {
        // A title double-clicked on its lane opens for typing on the frame,
        // at a time it shows
        const int title = document_.TitleIndex(id);
        if (title >= 0) {
            const TitleSpan& t = document_.titles[static_cast<size_t>(title)];
            if (document_.view.playhead < t.start || document_.view.playhead >= t.End())
                SetPlayhead(t.start + std::min(t.duration / 2.0, t.fadeIn + 0.5), false);
            BeginTitleEdit(title);
            return;
        }
        selectedClip_ = id;
        RefreshInspector();
        if (SongOfClip(id) >= 0) inspector_.ShowAudioTab();
        else inspector_.ShowClipTab();
    };
    timeline_->onTransitionActivated = [this](const std::string& id) {
        selectedClip_ = id;
        RefreshInspector();
        inspector_.ShowClipTab();
    };
    timeline_->onPlayheadChanged = [this](double seconds) { CommitTitleEdit(); StopPlayback(); SetPlayhead(seconds, true); };
    timeline_->onRangeChanged = [this](double in, double out) {
        document_.view.rangeIn = in;
        document_.view.rangeOut = out;
        RefreshTimeline();
    };
    timeline_->onFilesDropped = [this](const std::vector<std::string>& files, const std::string& trackId, double seconds) {
        if (trackId == kOverlayTrackId) {
            double at = seconds;
            for (const std::string& f : files) {
                AddOverlay(f, at);
                if (const OverlaySpan* v = document_.overlays.empty() ? nullptr : &document_.overlays.back()) at = v->End();
            }
            return;
        }
        if (trackId == kSoundTrackId) {
            double at = seconds;
            for (const std::string& f : files) {
                const size_t before = document_.sounds.size();
                AddSound(f, at, true);
                if (document_.sounds.size() > before) at = document_.sounds.back().End();
            }
            return;
        }
        ImportFiles(files, seconds);
    };
    timeline_->onContextMenuRequested = [this](const std::string& trackId, double seconds, const std::string& clipId, int x, int y) {
        ShowTimelineMenu(trackId, seconds, clipId, x, y);
    };
    timeline_->onTrackToggled = [this](const std::string&, TimelineTrackToggle toggle, bool) {
        if (toggle == TimelineTrackToggle::Magnetic) Message("The main track is always magnetic in this release.");
        RefreshTimeline();
    };
    timeline_->onZoomChanged = [this](double pixelsPerSecond) {
        document_.view.pixelsPerSecond = pixelsPerSecond;
        if (zoom_) zoom_->SetValue(static_cast<float>(ZoomToSlider(pixelsPerSecond)));
    };
    timeline_->onToolChanged = [this](TimelineTool) { RefreshToolbarLooks(); };
    dock_->AddChild(timeline_);
    return dock_;
}

// The eye's menu: the look of UltraVideo alone - System (the desktop's),
// Light or Dark, whatever the desktop shows. The choice is the application's
// (SetAppLook), so the next start has it. A project saved by a version whose
// eye picked a look for the project still opens in that look; a choice made
// here takes the project's look away, so what is chosen is what shows.
void UltraVideoWindow::ShowThemeMenu() {
    if (!window_ || !theme_) return;
    menu_ = std::make_shared<UltraCanvasMenu>("uv.themeMenu", 0, 0, 200, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->SetFollowTheme(true);
    menu_->AddItem(MenuItemData::Header(AppLookCaption()));
    const std::string current = document_.view.darkChosen ? std::string(document_.view.dark ? "dark" : "light")
                                                          : CurrentAppLook();
    for (const std::string& look : AppLookNames()) {
        menu_->AddItem(MenuItemData::Radio(AppLookLabel(look), 1, look == current, [this, look]() {
            document_.view.darkChosen = false;
            ChooseAppLook(look, window_.get());
            ApplyPalette();   // the same look again still drops the project's
        }));
    }
    const Rect2Df at = theme_->GetBoundsInWindow();
    PopupElementSettings settings;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height + 2)), *window_, settings);
}

void UltraVideoWindow::ApplyPalette() {
    // The framework's theme is the palette: the policy builds it again
    // through the provider (which picks the palette), the elements that
    // follow it (split panes, tabs, fields, albums, toolbars, dropdowns,
    // menus, tooltips) re-style themselves, and the change handler brings
    // the app's own looks after them (ApplyOwnLooks)
    app_.ApplyThemePolicy();
}

void UltraVideoWindow::ApplyOwnLooks() {
    const Palette& p = *palette_;
    window_->SetBackgroundColor(ToColor(p.Bg000));
    appBar_->SetBackgroundColor(ToColor(p.Bg100));
    appBar_->SetBorderBottom(1, ToColor(p.Line));
    theme_->SetIcon(IconPath(dark_ ? "eye" : "eyeOff"));

    binPanel_->SetBackgroundColor(ToColor(p.Bg100));
    inspectorPane_->SetBackgroundColor(ToColor(p.Bg100));
    viewerPane_->SetBackgroundColor(ToColor(p.Bg000));
    binTabs_->SetBackgroundColor(ToColor(p.Bg100));
    binTabs_->SetInactiveTabBorderColor(ToColor(p.Line));   // the theme leaves these transparent
    binTabs_->SetHoveredTabBorderColor(ToColor(p.Line));
    binEmpty_->SetBorders(1, ToColor(p.LineStrong), Tokens::RadiusLg, UCDashPattern({6.0, 4.0}));
    viewer_.ApplyPalette(p);
    inspector_.ApplyPalette(p);

    dock_->SetBackgroundColor(ToColor(p.Bg100));
    playheadField_->SetStyle(TimecodeStyleFor(p));
    timeline_->SetStyle(TimelineStyleFor(p));
    RefreshToolbarLooks();
    window_->RequestRedraw();
}

// ============================================================================
// the document
// ============================================================================
void UltraVideoWindow::Edit(const std::string& label, const std::function<void(Document&)>& edit,
                            const std::string& mergeKey) {
    CommitTitleEdit();   // a title typed on the frame goes in first
    Document before = document_;
    edit(document_);
    history_.Push(label, before, document_, mergeKey);
    InvalidateDraft();
    RefreshAll();
}

void UltraVideoWindow::SetDocument(Document document) {
    StopPlayback();
    editingTitle_.clear();   // the document goes: its title being typed with it
    if (titleHost_) titleHost_->SetVisible(false);
    document_ = std::move(document);
    InvalidateDraft();
    history_.Clear();
    selectedClip_.clear();
    if (timeline_) {
        timeline_->ClearCaches();
        timeline_->SetPixelsPerSecond(document_.view.pixelsPerSecond);
        timeline_->SetScrollSeconds(document_.view.scrollSeconds);
    }
    ApplyPalette();
    RefreshAll();
    SetPlayhead(document_.view.playhead, false);
}

void UltraVideoWindow::RefreshAll() {
    RefreshTimeline();
    RefreshBin();
    RefreshInspector();
    RefreshPreview();
    RefreshAppBar();
}

void UltraVideoWindow::RefreshAppBar() {
    title_->SetText(document_.Name());
    const std::string state = history_.IsClean() ? "Saved" : "Edited";
    if (messageTicks_ <= 0) status_->SetText(document_.Describe() + " \xC2\xB7 " + state);
    undo_->SetDisabled(!history_.CanUndo());
    undo_->SetTooltip(history_.CanUndo() ? "Undo " + history_.UndoLabel() + "  Ctrl+Z" : "Nothing to undo");
    redo_->SetDisabled(!history_.CanRedo());
    redo_->SetTooltip(history_.CanRedo() ? "Redo " + history_.RedoLabel() + "  Ctrl+Shift+Z" : "Nothing to redo");
    export_->SetDisabled(document_.project.segments.empty());
    if (window_) window_->SetWindowTitle(document_.Name() + (history_.IsClean() ? "" : " *") + " - UltraVideo " ULTRAVIDEO_VERSION);
}

void UltraVideoWindow::RefreshBin() {
    const std::string filter = binSearch_ ? binSearch_->GetText() : "";
    auto matches = [&](const MediaItem& m) {
        if (filter.empty()) return true;
        std::string a = m.name, b = filter;
        std::transform(a.begin(), a.end(), a.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::transform(b.begin(), b.end(), b.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return a.find(b) != std::string::npos;
    };
    std::vector<AlbumItem> items, songs;
    binRows_.clear();
    musicRows_.clear();
    // every readable video gets a proxy while proxies are on; ones gone from
    // the bin stop being made
    std::vector<std::string> videos;
    for (const MediaItem& m : document_.media)
        if (m.kind == MediaKind::Video && m.error.empty()) videos.push_back(m.path);
    if (!document_.view.useProxies) videos.clear();
    proxies_.Keep(videos);
    for (const std::string& v : videos) proxies_.Want(v);
    for (size_t i = 0; i < document_.media.size(); ++i) {
        const MediaItem& m = document_.media[i];
        AlbumItem item;
        item.mediaPath = m.path;
        item.title = m.name;
        item.subtitle = m.Badge();
        if (m.kind == MediaKind::Video && document_.view.useProxies) {
            const std::string proxy = proxies_.Badge(m.path);
            if (!proxy.empty()) item.subtitle += " \xC2\xB7 " + proxy;
        }
        item.id = m.path;
        if (m.kind == MediaKind::Audio) {
            item.mediaType = AlbumMediaType::Music;
            item.thumbnailPath = IconPath("music");
            songs.push_back(item);
            musicRows_.push_back(i);
            continue;
        }
        if (!matches(m)) continue;
        item.mediaType = m.kind == MediaKind::Image ? AlbumMediaType::Photo : AlbumMediaType::Video;
        if (!m.error.empty()) item.thumbnailPath = IconPath("film");
        items.push_back(item);
        binRows_.push_back(i);
    }
    binAlbum_->SetItems(items);
    musicAlbum_->SetItems(songs);
    const bool empty = document_.media.empty();
    binEmpty_->SetVisible(empty);
    binAlbum_->SetVisible(!empty);
}

void UltraVideoWindow::RefreshTimeline() {
    if (!timeline_) return;
    TimelineModel model = BuildTimelineModel(document_);
    // the first song's beats, as timeline times (the song may start into itself)
    const VideoFXMusic& music = document_.project.settings.music;
    if (showBeats_ && music.IsSet()) {
        const std::vector<std::string> songs = music.Songs();
        auto found = songBeats_.find(songs.front());
        if (found != songBeats_.end()) {
            const double length = document_.Length();
            for (double b : found->second) {
                const double t = b - music.start;
                if (t >= 0.0 && (length <= 0.0 || t <= length)) model.beats.push_back(t);
            }
        } else {
            RequestBeats();
        }
    }
    timeline_->SetModel(model);
    if (!selectedClip_.empty() && SegmentOfClip(document_, selectedClip_) < 0 && document_.TitleIndex(selectedClip_) < 0 &&
        document_.OverlayIndex(selectedClip_) < 0 && document_.SoundIndex(selectedClip_) < 0 &&
        !(SongOfClip(selectedClip_) >= 0 && static_cast<size_t>(SongOfClip(selectedClip_)) < music.Songs().size()))
        selectedClip_.clear();
    const double length = document_.Length();
    const double fps = document_.FrameRate();
    playheadField_->SetFrameRate(fps);
    playheadField_->SetMaximumFrames(static_cast<long long>(length * fps));
    lengthLabel_->SetText("/ " + TimelineTimecode(length, fps));
    viewer_.SetFrameRate(fps);
    viewer_.SetProjectSize(document_.Width(), document_.Height());
    viewer_.SetTime(document_.view.playhead, length);
    if (document_.view.playhead > length) SetPlayhead(length, false);
}

void UltraVideoWindow::RefreshInspector() {
    inspector_.Show(document_, SegmentOfClip(document_, selectedClip_), document_.TitleIndex(selectedClip_),
                    document_.OverlayIndex(selectedClip_), document_.SoundIndex(selectedClip_));
    ShowTextBar();
}

void UltraVideoWindow::RefreshPreview() {
    VideoFXExportSettings settings = document_.project.settings;
    settings.width = document_.Width();
    settings.height = document_.Height();
    settings.frameRate = document_.FrameRate();
    preview_.Open(SegmentsToPlay(), settings);
    if (document_.project.segments.empty()) viewer_.ClearFrame();
}

// ============================================================================
// files
// ============================================================================
void UltraVideoWindow::ConfirmThen(std::function<void()> then) {
    if (history_.IsClean()) {
        then();
        return;
    }
    AskToSave(window_.get(), document_.Name(), [this, then](DiscardAnswer answer) {
        if (answer == DiscardAnswer::Cancel) return;
        if (answer == DiscardAnswer::Save && !SaveProject()) return;
        then();
    });
}

void UltraVideoWindow::NewProject() {
    ConfirmThen([this]() {
        Document fresh;
        fresh.view.dark = dark_;                            // the look stays as it is
        fresh.view.darkChosen = document_.view.darkChosen;   // and whose it is
        SetDocument(std::move(fresh));
        Message("A new project.");
    });
}

void UltraVideoWindow::OpenProject() {
    ConfirmThen([this]() {
        FileDialogOptions opts;
        opts.SetTitle("Open project").SetParentWindow(window_.get());
        opts.AddFilter("UltraVideo project", "ultravideo");
        UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult result, const std::string& path) {
            if (result == DialogResult::OK && !path.empty()) OpenProjectFile(path);
        });
    });
}

bool UltraVideoWindow::OpenProjectFile(const std::string& path) {
    Document loaded;
    std::string error;
    std::vector<std::string> missing;
    if (!Document::Load(path, loaded, error, &missing)) {
        UltraCanvasAlert::Error(error, "Open project", nullptr, window_.get());
        return false;
    }
    SetDocument(std::move(loaded));
    history_.MarkClean();
    RefreshAppBar();
    if (!missing.empty()) {
        std::string list;
        for (const std::string& m : missing) list += "\n" + PathToUtf8(PathFromUtf8(m).filename());
        UltraCanvasAlert::Warning("These files are missing; their clips stay on the timeline until they are found:" + list,
                                  "Open project", nullptr, window_.get());
    }
    Message("Opened " + document_.Name() + ".");
    return true;
}

bool UltraVideoWindow::SaveProject() {
    if (document_.path.empty()) return SaveProjectAs();
    return SaveTo(document_.path);
}

bool UltraVideoWindow::SaveProjectAs() {
    FileDialogOptions opts;
    opts.SetTitle("Save project as").SetDefaultFileName(document_.Name() + ".ultravideo").SetDefaultExtension("ultravideo")
        .SetConfirmOverwrite(true).SetParentWindow(window_.get());
    opts.AddFilter("UltraVideo project", "ultravideo");
    UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult result, const std::string& path) {
        if (result == DialogResult::OK && !path.empty()) SaveTo(path);
    });
    return false;   // the dialog decides later; callers that need the save to be done ask again
}

bool UltraVideoWindow::SaveTo(const std::string& path) {
    std::string error;
    if (!document_.Save(path, error)) {
        UltraCanvasAlert::Error(error, "Save project", nullptr, window_.get());
        return false;
    }
    history_.MarkClean();
    RefreshAppBar();
    Message("Saved " + PathToUtf8(PathFromUtf8(path).filename()) + ".");
    return true;
}

void UltraVideoWindow::ImportMedia() {
    FileDialogOptions opts;
    opts.SetTitle("Import media").SetParentWindow(window_.get());
    AddImportTypes(opts, "Video, pictures and sound", true, true, true);
    UltraCanvasFileLoader::OpenMultipleFilesDialog(opts, [this](DialogResult result, const std::vector<std::string>& files) {
        if (result == DialogResult::OK && !files.empty()) ImportFiles(files);
    });
}

void UltraVideoWindow::MakeStory() {
    ConfirmThen([this]() {
        // what the bin holds goes in as a start
        std::vector<std::string> files;
        for (const MediaItem& m : document_.media) if (m.error.empty()) files.push_back(m.path);
        const bool dark = dark_;
        ShowStoryWizard(window_.get(), files, [this, dark](const StoryChoice& choice) {
            Message("Planning the story\xE2\x80\xA6");
            auto segments = std::make_shared<std::vector<VideoFXSegment>>();
            auto settings = std::make_shared<VideoFXExportSettings>();
            auto error = std::make_shared<std::string>();
            auto ok = std::make_shared<bool>(false);
            preview_.Run(
                [choice, segments, settings, error, ok]() { *ok = PlanStory(choice, *segments, *settings, *error); },
                [this, choice, segments, settings, error, ok, dark]() {
                    if (!*ok) {
                        UltraCanvasAlert::Error("The story could not be planned: " + *error, "Make a story", nullptr, window_.get());
                        Message("The story was not made.");
                        return;
                    }
                    Document story = BuildStoryDocument(choice, *segments, *settings);
                    story.view.dark = dark;
                    SetDocument(std::move(story));
                    if (timeline_) timeline_->ZoomToFit();
                    Message("The story is on the timeline: change anything, then export.");
                });
        });
    });
}

void UltraVideoWindow::ImportFiles(const std::vector<std::string>& files, double at) {
    if (files.empty()) return;
    if (files.size() == 1 && IsProjectFile(files.front())) {
        ConfirmThen([this, path = files.front()]() { OpenProjectFile(path); });
        return;
    }
    std::vector<std::string> paths;
    for (const std::string& f : files) {
        std::error_code ec;
        if (fs::is_directory(PathFromUtf8(f), ec)) {
            for (const auto& entry : fs::directory_iterator(PathFromUtf8(f), ec)) {
                if (entry.is_regular_file(ec) && Document::KindOfPath(PathToUtf8(entry.path())) != MediaKind::Unknown)
                    paths.push_back(PathToUtf8(entry.path()));
            }
        } else {
            paths.push_back(f);
        }
    }
    std::sort(paths.begin(), paths.end());
    const bool onto = at >= 0.0 || document_.project.segments.empty();
    Edit(paths.size() == 1 ? "Import " + PathToUtf8(PathFromUtf8(paths.front()).filename()) : "Import " + std::to_string(paths.size()) + " files",
         [paths, onto, at](Document& d) {
             size_t index = d.project.segments.size();
             if (at >= 0.0) {
                 TimelineModel model = BuildTimelineModel(d);
                 if (const TimelineTrack* main = model.FindTrack(kMainTrackId)) {
                     index = 0;
                     for (const TimelineClip& c : main->clips) if (c.start + c.duration / 2.0 < at) ++index;
                 }
             }
             for (const std::string& p : paths) {
                 const MediaItem& item = d.Import(p);
                 if (onto && item.error.empty() && item.kind != MediaKind::Audio) {
                     const int placed = d.InsertMedia(index, item);
                     if (placed >= 0) index = static_cast<size_t>(placed) + 1;
                 } else if (onto && item.error.empty() && item.kind == MediaKind::Audio) {
                     d.AppendMedia(item);   // sound becomes music
                 }
             }
         });
    size_t unreadable = 0;
    for (const std::string& p : paths) if (const MediaItem* m = document_.FindMedia(p)) if (!m->error.empty()) ++unreadable;
    if (unreadable > 0) Message(std::to_string(unreadable) + " of the files cannot be read; the bin shows them with the reason.");
    else Message(paths.size() == 1 ? "Imported." : "Imported " + std::to_string(paths.size()) + " files.");
}

void UltraVideoWindow::OpenFiles(const std::vector<std::string>& paths) {
    std::string project;
    std::vector<std::string> media;
    size_t otherProjects = 0;
    for (const std::string& p : paths) {
        if (!IsProjectFile(p)) media.push_back(p);
        else if (project.empty()) project = p;
        else ++otherProjects;
    }
    if (project.empty()) {
        ImportFiles(media);   // what a drop on the window does
        return;
    }
    // One project at a time: the first one opens, through the same question
    // File > Open asks when the current project has changes
    ConfirmThen([this, project, media, otherProjects]() {
        // Media that came with a project belongs to it: when the project
        // does not open, nothing goes into the one that stays
        if (!OpenProjectFile(project)) return;
        if (!media.empty()) ImportFiles(media);
        if (otherProjects > 0)
            Message("UltraVideo opens one project at a time: " + std::to_string(otherProjects) +
                    (otherProjects == 1 ? " other project was" : " other projects were") + " not opened.");
    });
}

// A note of the bin's width and as many lines as its text takes: the
// label's height follows the wrapped text, so none of it ends in an ellipsis
void UltraVideoWindow::WrapToWidth(const std::shared_ptr<UltraCanvasLabel>& label) {
    label->SetWrap(TextWrap::WrapWord);
    label->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    label->size.height = CSSLayout::Dimension::Auto();
}

void UltraVideoWindow::ArmDrag(DragKind kind, const std::string& key) {
    if (!pointerDown_) return;   // a keyboard press clicks, it never drags
    armedKind_ = kind;
    armedKey_ = key;
}

// The drag begins: the button it came from lets go (its MouseUp goes to the
// drag now), and the status line says where the thing can land
void UltraVideoWindow::StartDrag(DragKind kind, std::string key) {   // by value: a caller may pass a member cleared here
    CancelDrag();
    const std::string prefix = kind == DragKind::Effect ? "uv.bin.effect." : kind == DragKind::Title ? "uv.bin.title." : "";
    if (!prefix.empty()) {
        for (const auto& b : kind == DragKind::Effect ? effectButtons_ : titleButtons_)
            if (b->GetIdentifier() == prefix + key) { b->SetPressed(false); b->SetHovered(false); }
    }
    dragKind_ = kind;
    dragKey_ = key;
    dragHover_.clear();
    if (kind == DragKind::File) {
        binAlbum_->ReleaseDrag();   // the tile's press is the window's drag now, not the album's reorder
        musicAlbum_->ReleaseDrag();
        const MediaItem* m = document_.FindMedia(key);
        Message(m && m->kind == MediaKind::Audio ? "Drop it on the music lane to make it the music, or on Voice & sound (A2) at a time."
                                                 : "Drop it on the main track at a time, or on the overlay lane to put it over the picture.");
    } else if (kind == DragKind::Effect) {
        const EffectPreset* preset = FindEffectPreset(key);
        Message("Drop " + std::string(preset ? preset->label : key.c_str()) + " on a clip on the main track or the overlay lane. Esc lets go.");
    } else {
        Message("Drop " + TitleLabel(key) + " on the title lane at a time. Esc lets go.");
    }
}

// Every pointer move of the drag and its drop. A file goes to the element's
// own drop path as synthetic drag events; an effect's target is the clip
// under the pointer, ringed; a title's is the title lane at the time under
// the pointer, the element's marker showing where it would land
void UltraVideoWindow::CarryDrag(const UCEvent& source, bool drop) {
    if (dragKind_ == DragKind::Nothing || !timeline_) return;
    const Point2Df inWindow(static_cast<float>(source.pointerWindow.x), static_cast<float>(source.pointerWindow.y));
    const bool over = timeline_->IsVisible() && timeline_->ContainsInWindow(inWindow);
    const Point2Df local = over ? timeline_->MapToLocal(inWindow) : Point2Df();
    const DragKind kind = dragKind_;
    const std::string key = dragKey_;

    if (kind == DragKind::File) {
        UCEvent e = source;
        e.targetElement = timeline_.get();
        e.droppedFiles = {key};
        e.pointer = Point2Di(static_cast<int>(local.x), static_cast<int>(local.y));
        e.type = !over ? UCEventType::DragLeave : drop ? UCEventType::Drop : UCEventType::DragOver;
        timeline_->OnEvent(e);
        if (drop) {
            dragKind_ = DragKind::Nothing;
            dragKey_.clear();
            if (!over) Message("Dropped outside the timeline: nothing added.");
        }
        return;
    }

    std::string clipId, trackId;
    if (over) clipId = timeline_->ClipAt(local.x, local.y, &trackId);

    if (kind == DragKind::Effect) {
        const EffectPreset* preset = FindEffectPreset(key);
        const std::string label = preset ? preset->label : key;
        const EffectTarget target = EffectTargetOf(clipId);
        const bool takes = target.segment >= 0 || target.overlay >= 0;
        if (!drop) {
            const std::string hover = takes ? "clip:" + clipId : clipId.empty() ? "" : "other";
            if (hover == dragHover_) return;
            dragHover_ = hover;
            UltraCanvasVideoTimeline::DropFeedback feedback;
            feedback.clipId = takes ? clipId : "";
            timeline_->SetDropFeedback(feedback);
            if (takes) Message("Drop to put " + label + " on " + EffectClipName(target) + ".");
            else if (!clipId.empty()) Message("Effects go on clips on the main track and the overlay lane, not on titles or sounds.");
            else Message("Drop " + label + " on a clip on the main track or the overlay lane. Esc lets go.");
            return;
        }
        CancelDrag();
        if (takes) ApplyEffectTo(key, clipId);
        else if (!clipId.empty()) Message("Effects go on clips on the main track and the overlay lane, not on titles or sounds: nothing applied.");
        else Message("Dropped outside a clip: nothing applied.");
        return;
    }

    // a title style
    const std::string label = TitleLabel(key);
    const bool onLane = over && trackId == kTitleTrackId;
    UltraCanvasVideoTimeline::DropFeedback feedback;   // the marker on the lane, or nothing
    if (onLane) { feedback.trackId = kTitleTrackId; feedback.seconds = timeline_->XToSeconds(local.x); feedback.label = label; }
    const double at = timeline_->SetDropFeedback(feedback);
    if (!drop) {
        const std::string hover = onLane ? "lane" : trackId;
        if (hover == dragHover_) return;
        dragHover_ = hover;
        if (onLane) Message("Drop to put " + label + " on the title lane where the marker is.");
        else if (!trackId.empty()) Message("Titles go on the title lane (T1).");
        else Message("Drop " + label + " on the title lane at a time. Esc lets go.");
        return;
    }
    CancelDrag();
    if (at >= 0.0) AddTitle(key, at);
    else if (!trackId.empty()) Message("Titles go on the title lane (T1): nothing added.");
    else Message("Dropped outside the timeline: nothing added.");
}

void UltraVideoWindow::CancelDrag() {
    if (dragKind_ == DragKind::Nothing) return;
    if (timeline_) {   // a DragLeave ends a carried drag as it ends a system drag: marker, ring and readout go
        UCEvent leave;
        leave.type = UCEventType::DragLeave;
        timeline_->OnEvent(leave);
    }
    dragKind_ = DragKind::Nothing;
    dragKey_.clear();
    dragHover_.clear();
}

std::string UltraVideoWindow::TitleLabel(const std::string& styleKey) const {
    for (const TitleStyle& st : TitleStyles()) if (st.key == styleKey) return st.label;
    return styleKey;
}

void UltraVideoWindow::AddMediaToTimeline(const std::string& path, double at) {
    const MediaItem* m = document_.FindMedia(path);
    if (!m || !m->error.empty()) {
        Message("That file cannot be read.");
        return;
    }
    const MediaItem item = *m;
    Edit(item.kind == MediaKind::Audio ? "Add music" : "Add " + item.name, [item, at](Document& d) {
        size_t index = d.project.segments.size();
        if (at >= 0.0) {
            TimelineModel model = BuildTimelineModel(d);
            if (const TimelineTrack* main = model.FindTrack(kMainTrackId)) {
                index = 0;
                for (const TimelineClip& c : main->clips) if (c.start + c.duration / 2.0 < at) ++index;
            }
        }
        d.InsertMedia(index, item);
    });
}

// ============================================================================
// playback and the playhead
// ============================================================================
void UltraVideoWindow::SetPlayhead(double seconds, bool fromTimeline) {
    const double length = document_.Length();
    seconds = std::clamp(seconds, 0.0, std::max(0.0, length));
    document_.view.playhead = seconds;
    if (!fromTimeline && timeline_) timeline_->SetPlayhead(seconds);
    if (playheadField_ && !playheadField_->IsEditing()) playheadField_->SetSeconds(seconds);
    viewer_.SetTime(seconds, length);
    RequestFrame();
}

void UltraVideoWindow::RequestFrame() {
    frameWanted_ = true;
}

void UltraVideoWindow::StepFrames(long long frames) {
    const double fps = document_.FrameRate();
    const double now = TimelineToFrame(document_.view.playhead, fps);
    SetPlayhead(now + frames / fps, false);
}

void UltraVideoWindow::TogglePlay() {
    CommitTitleEdit();
    if (playing_) {
        StopPlayback();
        return;
    }
    if (document_.project.segments.empty()) return;
    const double length = document_.Length();
    if (document_.view.playhead >= length - 1e-6) SetPlayhead(0.0, false);
    playing_ = true;
    playFrom_ = document_.view.playhead;
    playStarted_ = std::chrono::steady_clock::now();
    viewer_.SetPlaying(true);
    if (timeline_) timeline_->SetFollowPlayhead(true);
    // With sound when the draft of this very edit is ready; else frame by
    // frame while it renders, and over to the draft the moment it is
    if (!draftPath_.empty() && draftRevision_ == documentRevision_) StartDraftPlayback();
    else RenderDraft();
}

void UltraVideoWindow::StopPlayback() {
    if (!playing_) return;
    playing_ = false;
    viewer_.SetPlaying(false);
    if (timeline_) timeline_->SetFollowPlayhead(false);
    if (draftPlaying_ || draftStarting_) {
        const double at = draftPlaying_ ? viewer_.DraftPosition() : document_.view.playhead;
        viewer_.DraftPause();
        viewer_.HideDraft();
        draftPlaying_ = false;
        draftStarting_ = false;
        SetPlayhead(at, false);        // the surface shows the frame the sound stopped at
    }
}

void UltraVideoWindow::RenderDraft() {
    if (draftUnavailable_) return;
    if (draftJob_ && draftJob_->IsRunning()) return;
    if (!draftPath_.empty() && draftRevision_ == documentRevision_) return;
    std::vector<VideoFXSegment> segments = SegmentsToPlay();
    if (segments.empty()) return;
    VideoFXExportSettings settings = document_.DraftSettings();
    PutSounds(document_, settings);
    std::error_code ec;
    const fs::path dir = fs::temp_directory_path(ec);
    if (ec) {
        Message("No place for a draft render: playing frame by frame, without sound.");
        return;
    }
    const std::string name = "ultravideo-draft-" + std::to_string(static_cast<long long>(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000)) +
                             "-" + std::to_string(++draftFiles_) + ".mp4";
    RemoveDraftFile(draftPending_);
    draftPending_ = PathToUtf8(dir / PathFromUtf8(name));
    draftJob_ = std::make_unique<VideoFXExportJob>();
    draftRevision_ = documentRevision_;
    if (!draftJob_->Start(segments, draftPending_, settings)) {
        Message("The draft render could not start (" + draftJob_->GetError() + "): playing without sound.");
        draftJob_.reset();
        draftPending_.clear();
        return;
    }
    Message("Rendering a draft for playback with sound; playing frame by frame until it is ready.");
}

void UltraVideoWindow::PollDraft() {
    if (draftStarting_) {
        // the player has the file: start it once it is ready, give up if it
        // cannot (an error, or nothing loaded after a few seconds)
        const VideoPlaybackState state = viewer_.DraftState();
        bool failed = state == VideoPlaybackState::Error ||
                      (state == VideoPlaybackState::Idle && ++draftStartTicks_ > 250);
        if (!failed && state != VideoPlaybackState::Loading && state != VideoPlaybackState::Buffering &&
            state != VideoPlaybackState::Idle) {
            viewer_.DraftSeek(document_.view.playhead);
            // the player may refuse (no audio sink it can open): then the
            // frame-by-frame path, not a playhead that jumps to the end
            if (viewer_.DraftPlay()) {
                draftStarting_ = false;
                draftPlaying_ = true;
            } else {
                failed = true;
            }
        }
        if (failed) {
            viewer_.HideDraft();
            draftStarting_ = false;
            RemoveDraftFile(draftPath_);
            draftPath_.clear();
            draftUnavailable_ = true;
            Message("The player cannot play the draft here: playing frame by frame, without sound.");
            playFrom_ = document_.view.playhead;
            playStarted_ = std::chrono::steady_clock::now();
        }
    }
    if (!draftJob_ || draftJob_->IsRunning()) return;
    const VideoFXResult result = draftJob_->GetResult();
    const std::string error = draftJob_->GetError();
    draftJob_.reset();
    const std::string file = draftPending_;
    draftPending_.clear();
    if (result != VideoFXResult::Ok) {
        RemoveDraftFile(file);
        if (result != VideoFXResult::Cancelled)
            Message("The draft render failed (" + (error.empty() ? VideoFX_ResultToString(result) : error) + "): playing without sound.");
        return;
    }
    if (draftRevision_ != documentRevision_) {   // edited meanwhile: stale before it was done
        RemoveDraftFile(file);
        if (playing_) RenderDraft();
        return;
    }
    RemoveDraftFile(draftPath_);
    draftPath_ = file;
    if (playing_ && !draftPlaying_ && !draftStarting_) StartDraftPlayback();
    else if (!playing_) Message("The draft is ready: Play now runs with sound.");
}

void UltraVideoWindow::StartDraftPlayback() {
    if (draftPath_.empty()) return;
    if (!viewer_.ShowDraft(draftPath_)) {
        Message("The player cannot open the draft here: playing frame by frame, without sound.");
        RemoveDraftFile(draftPath_);
        draftPath_.clear();
        draftUnavailable_ = true;      // no more drafts this session
        return;
    }
    draftStarting_ = true;
    draftStartTicks_ = 0;
    Message("Playing with sound.");
}

// Drafts are removed when the window closes; ones a crash or a kill left
// behind go when they are an hour old
void UltraVideoWindow::SweepOldDrafts() {
    std::error_code ec;
    const fs::path dir = fs::temp_directory_path(ec);
    if (ec) return;
    const auto now = fs::file_time_type::clock::now();
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (ec) break;
        const std::string name = PathToUtf8(entry.path().filename());
        if (name.rfind("ultravideo-draft-", 0) != 0) continue;
        const auto written = entry.last_write_time(ec);
        if (!ec && now - written > std::chrono::hours(1)) fs::remove(entry.path(), ec);
    }
}

void UltraVideoWindow::InvalidateDraft() {
    ++documentRevision_;
    if (draftJob_ && draftJob_->IsRunning()) draftJob_->Cancel();   // PollDraft drops its file
    if (draftPlaying_ || draftStarting_) {
        // the picture changed under the sound: back to frames from where it was
        const double at = draftPlaying_ ? viewer_.DraftPosition() : document_.view.playhead;
        viewer_.DraftPause();
        viewer_.HideDraft();
        draftPlaying_ = false;
        draftStarting_ = false;
        document_.view.playhead = at;
        playFrom_ = at;
        playStarted_ = std::chrono::steady_clock::now();
        if (playing_) RenderDraft();
    }
    RemoveDraftFile(draftPath_);
    draftPath_.clear();
}

void UltraVideoWindow::RemoveDraftFile(const std::string& path) {
    if (path.empty()) return;
    std::error_code ec;
    fs::remove(PathFromUtf8(path), ec);
}

std::vector<VideoFXSegment> UltraVideoWindow::SegmentsToPlay() const {
    // The titles as text overlays the engine has UltraCanvas draw; the one
    // being typed on the frame left out (its words lie over the frame).
    std::vector<VideoFXSegment> segments = document_.SegmentsForEngine(editingTitle_);
    return document_.view.useProxies ? proxies_.Use(segments) : segments;
}

void UltraVideoWindow::ProxyDone(const std::string& clip, ProxyMaker::State state) {
    RefreshBin();
    if (state == ProxyMaker::State::Failed) {
        const MediaItem* m = document_.FindMedia(clip);
        Message("No proxy for " + (m ? m->name : clip) + " (" + proxies_.Error(clip) +
                "): it plays from the original.");
    }
    if (state != ProxyMaker::State::Ready) return;
    ++proxiesMade_;
    // a clip on the timeline: the viewer plays from the proxy from now on;
    // a draft already rendered stays (it is the same picture)
    bool used = false;
    for (const VideoFXSegment& s : document_.project.segments) used = used || s.path == clip;
    for (const OverlaySpan& o : document_.overlays) used = used || o.path == clip;
    if (used) {
        RefreshPreview();
        RequestFrame();
    }
    if (proxies_.Pending() == 0) {
        Message(proxiesMade_ == 1 ? "A proxy is ready: the viewer plays the clip from it."
                                  : std::to_string(proxiesMade_) + " proxies are ready: the viewer plays the clips from them.");
        proxiesMade_ = 0;
    }
}

void UltraVideoWindow::SetUseProxies(bool on) {
    if (document_.view.useProxies == on) return;
    document_.view.useProxies = on;
    InvalidateDraft();
    RefreshBin();
    RefreshPreview();
    RequestFrame();
    Message(on ? "The viewer plays clips from their proxies (the export uses the originals)."
               : "The viewer plays the original clips.");
}

void UltraVideoWindow::Tick() {
    preview_.Pump();
    proxies_.Pump();
    PollDraft();
    if (playing_ && draftPlaying_) {
        const double at = viewer_.DraftPosition();
        const double length = document_.Length();
        const VideoPlaybackState state = viewer_.DraftState();
        if (at >= length - 0.02 || state == VideoPlaybackState::Stopped || state == VideoPlaybackState::Idle ||
            state == VideoPlaybackState::Error) {
            StopPlayback();
            SetPlayhead(length, false);
        } else {
            SetPlayhead(at, false);
        }
    } else if (playing_) {
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - playStarted_).count();
        const double at = playFrom_ + elapsed;
        const double length = document_.Length();
        if (at >= length) {
            SetPlayhead(length, false);
            StopPlayback();
        } else {
            SetPlayhead(at, false);
        }
    }
    // One frame request per tick at most, and never a repeat of the same
    // time; none while the draft's picture is on
    if (frameWanted_ && !preview_.IsBusy() && !draftPlaying_ && !draftStarting_) {
        frameWanted_ = false;
        if (!document_.project.segments.empty() && preview_.IsOpen()) {
            preview_.RequestFrame(document_.view.playhead, viewer_.SurfaceWidth(), viewer_.SurfaceHeight());
            lastRequested_ = document_.view.playhead;
        }
    }
    if (job_) PollExport();
    if (messageTicks_ > 0 && --messageTicks_ == 0) RefreshAppBar();
}

// ============================================================================
// the timeline toolbar
// ============================================================================
void UltraVideoWindow::SetTool(TimelineTool tool) {
    if (timeline_) timeline_->SetTool(tool);
    RefreshToolbarLooks();
}

void UltraVideoWindow::RefreshToolbarLooks() {
    if (!timeline_) return;
    const TimelineTool tool = timeline_->GetTool();
    SetToggleLook(*toolSelect_, tool == TimelineTool::Select);
    SetToggleLook(*toolBlade_, tool == TimelineTool::Blade);
    SetToggleLook(*toolTrim_, tool == TimelineTool::Trim);
    SetToggleLook(*toolSlip_, tool == TimelineTool::Slip);
    SetToggleLook(*magnet_, true);
    SetToggleLook(*snap_, snapping_);
    SetToggleLook(*beats_, showBeats_);
}

void UltraVideoWindow::SplitAtPlayhead() {
    if (!timeline_) return;
    const double at = document_.view.playhead;
    TimelineModel model = BuildTimelineModel(document_);
    const TimelineTrack* main = model.FindTrack(kMainTrackId);
    if (!main) return;
    if (document_.TitleIndex(selectedClip_) >= 0) main = model.FindTrack(kTitleTrackId);   // a selected title splits instead
    if (document_.OverlayIndex(selectedClip_) >= 0) main = model.FindTrack(kOverlayTrackId);   // or overlay
    if (document_.SoundIndex(selectedClip_) >= 0) main = model.FindTrack(kSoundTrackId);       // or sound
    if (!main) return;
    std::string target = selectedClip_;
    if (target.empty() || !main->FindClip(target)) {
        for (const TimelineClip& c : main->clips) if (at > c.start && at < c.End()) target = c.id;
    }
    const TimelineClip* clip = main->FindClip(target);
    if (!clip || at <= clip->start || at >= clip->End()) {
        Message("Put the playhead inside a clip to split it.");
        return;
    }
    TimelineTrack track = *main;
    if (!TimelineSplitClip(track, target, at, document_.FrameRate(), target + ":2")) {
        Message("The split is too close to the clip's edge.");
        return;
    }
    TimelineChange change;
    change.kind = TimelineChangeKind::Split;
    change.trackId = main->id;
    change.before = {*clip};
    change.after = {*track.FindClip(target), *track.FindClip(target + ":2")};
    change.at = at;
    Edit(main->id == kTitleTrackId ? "Split title" : main->id == kOverlayTrackId ? "Split overlay"
         : main->id == kSoundTrackId ? "Split sound" : "Split clip",
         [&change](Document& d) { ApplyChange(d, change); });
}

void UltraVideoWindow::DeleteSelection() {
    if (!timeline_) return;
    std::vector<std::string> ids = timeline_->GetSelection();
    if (ids.empty() && !selectedClip_.empty()) ids.push_back(selectedClip_);
    if (ids.empty()) {
        Message("Select a clip first.");
        return;
    }
    Edit(ids.size() > 1 ? "Delete clips" : "Delete clip", [ids](Document& d) {
        std::vector<int> songs;
        for (const std::string& id : ids) {
            const int song = SongOfClip(id);
            if (song >= 0) songs.push_back(song);
        }
        std::sort(songs.begin(), songs.end(), std::greater<int>());
        for (int song : songs) RemoveSong(d, static_cast<size_t>(song));
        for (const std::string& id : ids) {
            if (SongOfClip(id) >= 0) continue;
            const int titleIndex = d.TitleIndex(id);
            if (titleIndex >= 0) {
                d.titles.erase(d.titles.begin() + titleIndex);
                continue;
            }
            const int overlayIndex = d.OverlayIndex(id);
            if (overlayIndex >= 0) {
                d.overlays.erase(d.overlays.begin() + overlayIndex);
                continue;
            }
            const int soundIndex = d.SoundIndex(id);
            if (soundIndex >= 0) {
                d.sounds.erase(d.sounds.begin() + soundIndex);
                continue;
            }
            const int index = SegmentOfClip(d, id);
            if (index < 0) continue;
            d.project.segments.erase(d.project.segments.begin() + index);
            d.clipIds.erase(d.clipIds.begin() + index);
        }
        if (!d.project.segments.empty()) d.project.segments.front().transitionIn = VideoFXTransition{};
    });
    selectedClip_.clear();
}

void UltraVideoWindow::AddTitle(const std::string& styleKey, double at) {
    std::string id;
    Edit("Add title", [styleKey, at, &id](Document& d) {
        const int index = d.AddTitle(styleKey, at);
        if (index >= 0) id = d.titles[static_cast<size_t>(index)].id;
    });
    if (!id.empty()) {
        selectedClip_ = id;
        if (timeline_) timeline_->SetSelection({id});
        RefreshInspector();
        inspector_.ShowClipTab();
        Message("A title on the title lane: set its text in the inspector.");
    }
}

void UltraVideoWindow::ApplyEffect(const std::string& key) {
    const EffectTarget target = EffectTargetOf(selectedClip_);
    if (target.segment < 0 && target.overlay < 0) {
        Message("Select a clip on the main track or the overlay lane first, or drag the effect onto one.");
        return;
    }
    ApplyEffectTo(key, selectedClip_);
}

void UltraVideoWindow::ApplyEffectTo(const std::string& key, const std::string& clipId) {
    const EffectPreset* preset = FindEffectPreset(key);
    if (!preset) return;
    // a main-track clip, or an overlay clip's own picture
    const EffectTarget target = EffectTargetOf(clipId);
    if (target.segment < 0 && target.overlay < 0) return;
    if (selectedClip_ != clipId) {   // the clip it lands on is the one the inspector shows
        selectedClip_ = clipId;
        if (timeline_) timeline_->SetSelection({clipId});
    }
    Document trial = document_;
    if (!trial.ApplyEffectPreset(target, key)) {
        Message(std::string(preset->label) + " is already on this clip.");
        return;
    }
    Edit(std::string("Apply ") + preset->label, [target, key](Document& d) { d.ApplyEffectPreset(target, key); });
    inspector_.ShowClipTab();
    Message(std::string(preset->label) + " on " + EffectClipName(target) + ": the inspector lists its effects.");
}

EffectTarget UltraVideoWindow::EffectTargetOf(const std::string& clipId) const {
    const int segment = clipId.empty() ? -1 : SegmentOfClip(document_, clipId);
    return segment >= 0 ? EffectTarget{segment, -1} : EffectTarget{-1, clipId.empty() ? -1 : document_.OverlayIndex(clipId)};
}

std::string UltraVideoWindow::EffectClipName(EffectTarget target) const {
    if (target.segment >= 0) return ClipName(document_, static_cast<size_t>(target.segment));
    if (target.overlay >= 0 && static_cast<size_t>(target.overlay) < document_.overlays.size())
        return document_.overlays[static_cast<size_t>(target.overlay)].Name();
    return "";
}

void UltraVideoWindow::AddOverlay(const std::string& path, double at) {
    if (document_.project.segments.empty()) {
        Message("Put a clip on the main track first: an overlay sits over the picture.");
        return;
    }
    std::string id;
    Edit("Add overlay", [path, at, &id](Document& d) {
        const int index = d.AddOverlay(path, at);
        if (index >= 0) id = d.overlays[static_cast<size_t>(index)].id;
    });
    if (id.empty()) {
        Message("That file cannot go over the picture: it has no picture of its own.");
        return;
    }
    selectedClip_ = id;
    if (timeline_) timeline_->SetSelection({id});
    RefreshInspector();
    inspector_.ShowClipTab();
    Message("Over the picture, bottom right: place and size it in the inspector.");
}

void UltraVideoWindow::ChooseOverlay(double at) {
    FileDialogOptions opts;
    opts.SetTitle("A file over the picture").SetParentWindow(window_.get());
    AddImportTypes(opts, "Video and pictures", true, true, false);
    UltraCanvasFileLoader::OpenFileDialog(opts, [this, at](DialogResult result, const std::string& path) {
        if (result == DialogResult::OK && !path.empty()) AddOverlay(path, at);
    });
}

void UltraVideoWindow::AddSound(const std::string& path, double at, bool voiceOver) {
    std::string id;
    Edit(voiceOver ? "Add voice-over" : "Add sound effect", [path, at, voiceOver, &id](Document& d) {
        const int index = d.AddSound(path, at, voiceOver);
        if (index >= 0) id = d.sounds[static_cast<size_t>(index)].id;
    });
    if (id.empty()) {
        Message("That file has no sound to put on the timeline.");
        return;
    }
    selectedClip_ = id;
    if (timeline_) timeline_->SetSelection({id});
    RefreshInspector();
    inspector_.ShowClipTab();
    Message(voiceOver ? "A voice-over on A2: the music dips under it. Volume and fades are in the inspector."
                      : "A sound effect on A2, over the music. Volume and fades are in the inspector.");
}

void UltraVideoWindow::ChooseSound(double at, bool voiceOver) {
    FileDialogOptions opts;
    opts.SetTitle(voiceOver ? "A voice-over" : "A sound effect").SetParentWindow(window_.get());
    AddImportTypes(opts, "Sound, and video with sound", true, false, true);
    UltraCanvasFileLoader::OpenFileDialog(opts, [this, at, voiceOver](DialogResult result, const std::string& path) {
        if (result == DialogResult::OK && !path.empty()) AddSound(path, at, voiceOver);
    });
}

void UltraVideoWindow::PutSounds(const Document& document, VideoFXExportSettings& settings) const {
    settings.audioClips = document.AudioClipsForEngine();
}

void UltraVideoWindow::RequestBeats() {
    const VideoFXMusic& music = document_.project.settings.music;
    if (!music.IsSet()) return;
    const std::string song = music.Songs().front();
    if (songBeats_.count(song) || beatsPending_ == song) return;
    beatsPending_ = song;
    auto info = std::make_shared<VideoFXBeatInfo>();
    preview_.Run([song, info]() { VideoFX_DetectBeats(song, *info); },
                 [this, song, info]() {
                     songBeats_[song] = info->beats;
                     if (beatsPending_ == song) beatsPending_.clear();
                     if (info->HasBeat()) {
                         char text[96];
                         std::snprintf(text, sizeof text, "Beat marks: %.0f beats a minute in %s.", info->bpm,
                                       PathToUtf8(PathFromUtf8(song).filename()).c_str());
                         Message(text);
                     } else {
                         Message("No steady beat found in " + PathToUtf8(PathFromUtf8(song).filename()) + ".");
                     }
                     RefreshTimeline();
                 });
}

void UltraVideoWindow::AddMarker() {
    const double at = document_.view.playhead;
    Edit("Add marker", [at](Document& d) {
        TimelineMarker m;
        m.id = "m" + std::to_string(d.markers.size() + 1) + "-" + std::to_string(static_cast<long long>(at * 1000));
        m.seconds = at;
        d.markers.push_back(m);
    });
}

void UltraVideoWindow::ShowTimelineMenu(const std::string& trackId, double seconds, const std::string& clipId, int x, int y) {
    menu_ = std::make_shared<UltraCanvasMenu>("uv.timelineMenu", 0, 0, 240, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->SetFollowTheme(true);       // the raised panel, ink and hairlines of the current look
    const int index = SegmentOfClip(document_, clipId);
    const int titleIndex = document_.TitleIndex(clipId);
    const int overlayIndex = document_.OverlayIndex(clipId);
    if (trackId == kOverlayTrackId && overlayIndex >= 0) {
        menu_->AddItem(MenuItemData::Header(document_.overlays[static_cast<size_t>(overlayIndex)].Name()));
        menu_->AddItem(MenuItemData::Action("Place, size and fades\xE2\x80\xA6", [this, clipId]() {
            selectedClip_ = clipId;
            RefreshInspector();
            inspector_.ShowClipTab();
        }));
        menu_->AddItem(MenuItemData::ActionWithShortcut("Split at the playhead", "S", [this, clipId]() {
            selectedClip_ = clipId;
            SplitAtPlayhead();
        }));
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::ActionWithShortcut("Delete", "Del", [this, clipId]() {
            selectedClip_ = clipId;
            if (timeline_) timeline_->SetSelection({clipId});
            DeleteSelection();
        }));
    } else if (trackId == kOverlayTrackId) {
        menu_->AddItem(MenuItemData::Header("Overlay video"));
        menu_->AddItem(MenuItemData::Action("Put a file over the picture here\xE2\x80\xA6", [this, seconds]() { ChooseOverlay(seconds); }));
        size_t offered = 0;
        for (const MediaItem& m : document_.media) {
            if (!m.error.empty() || m.kind == MediaKind::Audio || m.kind == MediaKind::Unknown) continue;
            if (offered++ == 0) menu_->AddItem(MenuItemData::Separator());
            if (offered > 8) break;
            const std::string path = m.path;
            menu_->AddItem(MenuItemData::Action(m.name + " here", [this, path, seconds]() { AddOverlay(path, seconds); }));
        }
    } else if (trackId == kSoundTrackId && document_.SoundIndex(clipId) >= 0) {
        const SoundSpan& a = document_.sounds[static_cast<size_t>(document_.SoundIndex(clipId))];
        menu_->AddItem(MenuItemData::Header(a.Name()));
        menu_->AddItem(MenuItemData::Action("Volume, fades and ducking\xE2\x80\xA6", [this, clipId]() {
            selectedClip_ = clipId;
            RefreshInspector();
            inspector_.ShowClipTab();
        }));
        menu_->AddItem(MenuItemData::Action(a.ducksMusic ? "Make it a sound effect (the music stays)" : "Make it a voice-over (the music dips)",
                                            [this, clipId, ducks = !a.ducksMusic]() {
            Edit(ducks ? "Make voice-over" : "Make sound effect", [clipId, ducks](Document& d) {
                const int i = d.SoundIndex(clipId);
                if (i >= 0) d.sounds[static_cast<size_t>(i)].ducksMusic = ducks;
            });
        }));
        menu_->AddItem(MenuItemData::ActionWithShortcut("Split at the playhead", "S", [this, clipId]() {
            selectedClip_ = clipId;
            SplitAtPlayhead();
        }));
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::ActionWithShortcut("Delete", "Del", [this, clipId]() {
            selectedClip_ = clipId;
            if (timeline_) timeline_->SetSelection({clipId});
            DeleteSelection();
        }));
    } else if (trackId == kSoundTrackId) {
        menu_->AddItem(MenuItemData::Header("Voice & sound"));
        menu_->AddItem(MenuItemData::Action("Add a voice-over here\xE2\x80\xA6", [this, seconds]() { ChooseSound(seconds, true); }));
        menu_->AddItem(MenuItemData::Action("Add a sound effect here\xE2\x80\xA6", [this, seconds]() { ChooseSound(seconds, false); }));
        size_t offered = 0;
        for (const MediaItem& m : document_.media) {
            if (!m.error.empty() || !(m.kind == MediaKind::Audio || (m.kind == MediaKind::Video && m.hasAudio))) continue;
            if (offered++ == 0) menu_->AddItem(MenuItemData::Separator());
            if (offered > 8) break;
            const std::string path = m.path;
            menu_->AddItem(MenuItemData::Action(m.name + " here", [this, path, seconds]() { AddSound(path, seconds, true); }));
        }
    } else if (trackId == kTitleTrackId && titleIndex >= 0) {
        menu_->AddItem(MenuItemData::Header(document_.titles[static_cast<size_t>(titleIndex)].Name()));
        menu_->AddItem(MenuItemData::Action("Edit the text\xE2\x80\xA6", [this, clipId]() {
            selectedClip_ = clipId;
            RefreshInspector();
            inspector_.ShowClipTab();
        }));
        menu_->AddItem(MenuItemData::ActionWithShortcut("Split at the playhead", "S", [this, clipId]() {
            selectedClip_ = clipId;
            SplitAtPlayhead();
        }));
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::ActionWithShortcut("Delete", "Del", [this, clipId]() {
            selectedClip_ = clipId;
            if (timeline_) timeline_->SetSelection({clipId});
            DeleteSelection();
        }));
    } else if (trackId == kTitleTrackId) {
        menu_->AddItem(MenuItemData::Header("Titles"));
        for (const TitleStyle& st : TitleStyles()) {
            const std::string key = st.key;
            menu_->AddItem(MenuItemData::Action(std::string(st.label) + " here", [this, key, seconds]() { AddTitle(key, seconds); }));
        }
    } else if (trackId == kMusicTrackId && SongOfClip(clipId) >= 0) {
        const int song = SongOfClip(clipId);
        const std::vector<std::string> songs = document_.project.settings.music.Songs();
        const std::string name = static_cast<size_t>(song) < songs.size() ? PathToUtf8(PathFromUtf8(songs[static_cast<size_t>(song)]).filename()) : "Song";
        menu_->AddItem(MenuItemData::Header(name));
        menu_->AddItem(MenuItemData::Action("Volume, fades and ducking\xE2\x80\xA6", [this, clipId]() {
            selectedClip_ = clipId;
            RefreshInspector();
            inspector_.ShowAudioTab();
        }));
        menu_->AddItem(MenuItemData::Action("Add a song after it\xE2\x80\xA6", [this]() { ImportMedia(); }));
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::ActionWithShortcut("Remove this song", "Del", [this, song]() {
            Edit("Remove song", [song](Document& d) { RemoveSong(d, static_cast<size_t>(song)); });
            selectedClip_.clear();
        }));
    } else if (trackId == kMainTrackId && index >= 0) {
        const VideoFXSegment& s = document_.project.segments[static_cast<size_t>(index)];
        menu_->AddItem(MenuItemData::Header(ClipName(document_, static_cast<size_t>(index))));
        menu_->AddItem(MenuItemData::ActionWithShortcut("Split at the playhead", "S", [this, clipId]() {
            selectedClip_ = clipId;
            SplitAtPlayhead();
        }));
        menu_->AddItem(MenuItemData::ActionWithShortcut("Duplicate", "Ctrl+D", [this, index]() {
            Edit("Duplicate clip", [index](Document& d) {
                if (static_cast<size_t>(index) >= d.project.segments.size()) return;
                VideoFXSegment copy = d.project.segments[static_cast<size_t>(index)];
                copy.transitionIn = VideoFXTransition{};
                d.project.segments.insert(d.project.segments.begin() + index + 1, copy);
                d.clipIds.insert(d.clipIds.begin() + index + 1, d.NewClipId());
            });
        }));
        menu_->AddItem(MenuItemData::Action(s.mute ? "Unmute" : "Mute", [this, index, muted = !s.mute]() {
            Edit(muted ? "Mute clip" : "Unmute clip", [index, muted](Document& d) {
                if (static_cast<size_t>(index) < d.project.segments.size()) d.project.segments[static_cast<size_t>(index)].mute = muted;
            });
        }));
        if (!s.effects.empty()) {
            menu_->AddItem(MenuItemData::Action("Remove the effects", [this, index]() {
                Edit("Remove effects", [index](Document& d) {
                    if (static_cast<size_t>(index) < d.project.segments.size()) d.project.segments[static_cast<size_t>(index)].effects.clear();
                });
            }));
        }
        if (index > 0) {
            menu_->AddItem(MenuItemData::Separator());
            if (s.transitionIn.IsCut()) {
                menu_->AddItem(MenuItemData::Action("Cross dissolve into it (1 s)", [this, index]() {
                    Edit("Set transition", [index](Document& d) {
                        if (static_cast<size_t>(index) < d.project.segments.size())
                            d.project.segments[static_cast<size_t>(index)].transitionIn = VideoFXTransition::Crossfade(1.0);
                    });
                }));
            } else {
                menu_->AddItem(MenuItemData::Action("Change the transition\xE2\x80\xA6", [this, clipId]() {
                    selectedClip_ = clipId;
                    RefreshInspector();
                    inspector_.ShowClipTab();
                }));
                menu_->AddItem(MenuItemData::Action("Remove the transition (back to a cut)", [this, index]() {
                    Edit("Remove transition", [index](Document& d) {
                        if (static_cast<size_t>(index) < d.project.segments.size())
                            d.project.segments[static_cast<size_t>(index)].transitionIn = VideoFXTransition{};
                    });
                }));
            }
        }
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::ActionWithShortcut("Delete", "Del", [this, clipId]() {
            selectedClip_ = clipId;
            if (timeline_) timeline_->SetSelection({clipId});
            DeleteSelection();
        }));
    } else {
        menu_->AddItem(MenuItemData::Header(trackId == kMusicTrackId ? "Music" : "Main track"));
        if (trackId == kMusicTrackId) {
            menu_->AddItem(MenuItemData::Action("Add a song\xE2\x80\xA6", [this]() { ImportMedia(); }));
            if (document_.project.settings.music.IsSet())
                menu_->AddItem(MenuItemData::Action("Remove the music", [this]() {
                    Edit("Remove music", [](Document& d) { d.project.settings.music = VideoFXMusic{}; });
                }));
        } else {
            menu_->AddItem(MenuItemData::ActionWithShortcut("Import media here\xE2\x80\xA6", "Ctrl+I", [this, seconds]() {
                FileDialogOptions opts;
                opts.SetTitle("Import media").SetParentWindow(window_.get());
                AddImportTypes(opts, "Video, pictures and sound", true, true, true);
                UltraCanvasFileLoader::OpenMultipleFilesDialog(opts, [this, seconds](DialogResult result, const std::vector<std::string>& files) {
                    if (result == DialogResult::OK && !files.empty()) ImportFiles(files, seconds);
                });
            }));
        }
        menu_->AddItem(MenuItemData::ActionWithShortcut("Add a marker", "M", [this, seconds]() {
            SetPlayhead(seconds, false);
            AddMarker();
        }));
    }
    PopupElementSettings settings;
    menu_->OpenMenu(Point2Di(x, y), *window_, settings);
}

void UltraVideoWindow::ShowBinMenu(size_t, int, int) {}

// ============================================================================
// export
// ============================================================================
void UltraVideoWindow::Export() {
    if (document_.project.segments.empty()) {
        Message("Put something on the timeline first.");
        return;
    }
    if (job_ && job_->IsRunning()) {
        Message("An export is already running.");
        return;
    }
    ShowExportDialog(window_.get(), document_, [this](const ExportChoice& choice) { StartExport(choice); });
}

void UltraVideoWindow::StartExport(const ExportChoice& choice) {
    Document exported = document_;
    if (choice.workAreaOnly && document_.view.rangeOut > document_.view.rangeIn) {
        // Keep what the work area covers: trim the clips at its edges, and
        // the titles with them
        const double rangeIn = document_.view.rangeIn, rangeOut = document_.view.rangeOut;
        TimelineModel model = BuildTimelineModel(document_);
        const TimelineTrack* main = model.FindTrack(kMainTrackId);
        std::vector<VideoFXSegment> kept;
        std::vector<std::string> keptIds;
        if (main) {
            for (size_t i = 0; i < main->clips.size() && i < document_.project.segments.size(); ++i) {
                const TimelineClip& c = main->clips[i];
                const double in = std::max(c.start, rangeIn);
                const double out = std::min(c.End(), rangeOut);
                if (out - in < 0.04) continue;
                VideoFXSegment s = document_.project.segments[i];
                if (s.kind == VideoFXSourceKind::File) {
                    s.start = c.sourceIn + (in - c.start) * c.speed;
                    s.end = c.sourceIn + (out - c.start) * c.speed;
                } else {
                    s.duration = out - in;
                }
                if (in > c.start) s.transitionIn = VideoFXTransition{};
                kept.push_back(s);
                keptIds.push_back(document_.clipIds[i]);
            }
        }
        if (!kept.empty()) kept.front().transitionIn = VideoFXTransition{};
        exported.project.segments = kept;
        exported.clipIds = keptIds;
        std::vector<TitleSpan> titles;
        for (TitleSpan t : document_.titles) {
            const double a = std::max(t.start, rangeIn), b = std::min(t.End(), rangeOut);
            if (b - a < 0.04) continue;
            t.start = a - rangeIn;
            t.duration = b - a;
            titles.push_back(t);
        }
        exported.titles = titles;
        std::vector<OverlaySpan> pips;
        for (OverlaySpan v : document_.overlays) {
            const double a = std::max(v.start, rangeIn), b = std::min(v.End(), rangeOut);
            if (b - a < 0.04) continue;
            v.sourceIn += a - v.start;
            v.start = a - rangeIn;
            v.duration = b - a;
            pips.push_back(v);
        }
        exported.overlays = pips;
        std::vector<SoundSpan> lane;
        for (SoundSpan a : document_.sounds) {
            const double from = std::max(a.start, rangeIn), to = std::min(a.End(), rangeOut);
            if (to - from < 0.04) continue;
            a.sourceIn += from - a.start;
            if (from > a.start) a.fadeIn = 0.0;
            if (to < a.End()) a.fadeOut = 0.0;
            a.start = from - rangeIn;
            a.duration = to - from;
            lane.push_back(a);
        }
        exported.sounds = lane;
    }
    VideoFXExportSettings settings = choice.settings;
    // The titles go as text overlays with their formatting; the engine has
    // UltraCanvas draw them (VideoFXUltraCanvasText) at the export's height
    std::vector<VideoFXSegment> segments = exported.SegmentsForEngine();
    if (segments.empty()) {
        Message("The work area holds no clip.");
        return;
    }
    settings.music = document_.project.settings.music;
    PutSounds(exported, settings);
    if (settings.frameRate <= 0.0 && document_.project.settings.frameRate > 0.0) settings.frameRate = document_.project.settings.frameRate;
    settings.fitMode = document_.project.settings.fitMode;
    job_ = std::make_unique<VideoFXExportJob>();
    exportPath_ = choice.outputPath;
    if (!job_->Start(segments, exportPath_, settings)) {
        UltraCanvasAlert::Error("The export could not start: " + EscapeMarkdown(job_->GetError()), "Export", nullptr, window_.get());
        job_.reset();
        return;
    }
    progress_ = UltraCanvasProgressDialog::Show(window_.get(), "Exporting",
                                                EscapeMarkdown(PathToUtf8(PathFromUtf8(exportPath_).filename())),
                                                [this]() { if (job_) job_->Cancel(); });
    if (progress_) progress_->SetDetail(ExportSummary(settings, exported));
    Message("Exporting\xE2\x80\xA6");
}

void UltraVideoWindow::PollExport() {
    if (!job_) return;
    if (job_->IsRunning()) {
        if (progress_) progress_->SetProgress(job_->GetProgress());
        return;
    }
    const VideoFXResult result = job_->GetResult();
    const std::string error = job_->GetError();
    job_.reset();
    if (progress_) {
        progress_->Close();
        progress_.reset();
    }
    if (result == VideoFXResult::Ok) {
        Message("Exported " + PathToUtf8(PathFromUtf8(exportPath_).filename()) + ".");
        UltraCanvasAlert::Successful("Saved " + EscapeMarkdown(exportPath_), "Export", nullptr, window_.get());
    } else if (result == VideoFXResult::Cancelled) {
        Message("Export cancelled.");
    } else {
        Message("Export failed.");
        UltraCanvasAlert::Error(EscapeMarkdown(error.empty() ? VideoFX_ResultToString(result) : error), "Export", nullptr, window_.get());
    }
}

// ============================================================================
// titles typed on the frame
// ============================================================================
namespace {
    // The frame of the title editor: as big as the frame surface and over
    // it, so the editor is cut off at the surface's edge; a press on it -
    // outside the editor - finishes the title.
    class TitleEditorHost : public UltraCanvasContainer {
    public:
        explicit TitleEditorHost(const std::string& id) : UltraCanvasContainer(id) {}
        std::function<void()> onPressOutside;
        bool OnEvent(const UCEvent& event) override {
            if (event.type == UCEventType::MouseDown || event.type == UCEventType::MouseDoubleClick) {
                if (onPressOutside) onPressOutside();
                return true;
            }
            return UltraCanvasContainer::OnEvent(event);
        }
    };

    TextFormatAlign BarAlign(int align) {
        return align == 0 ? TextFormatAlign::Left : align == 2 ? TextFormatAlign::Right : TextFormatAlign::Centre;
    }

    RichTextAlign EditorAlign(int align) {
        return align == 0 ? RichTextAlign::Left : align == 2 ? RichTextAlign::Right : RichTextAlign::Center;
    }

    // A whole-title change of a character attribute in rich text: every
    // run takes it (font and size give up their own, back to the title's).
    void ApplyToAllRuns(UCRichDocument& words, TextFormatAttribute attribute, const TextFormat& f) {
        for (auto& block : words.blocks) {
            for (auto& run : block.runs) {
                switch (attribute) {
                    case TextFormatAttribute::Font: run.fontFamily.clear(); break;
                    case TextFormatAttribute::Size: run.fontSizePt = 0.0f; break;
                    case TextFormatAttribute::Bold: run.bold = f.bold; break;
                    case TextFormatAttribute::Italic: run.italic = f.italic; break;
                    case TextFormatAttribute::Underline: run.underline = f.underline; break;
                    case TextFormatAttribute::Strikethrough: run.strikethrough = f.strikethrough; break;
                    case TextFormatAttribute::LetterSpacing: run.letterSpacingPt.reset(); break;
                    default: break;
                }
            }
        }
    }

    // A title's look from the bar: the title's own fields for the
    // attributes that are the whole title's.
    void ApplyToSpan(TitleSpan& t, TextFormatAttribute attribute, const TextFormat& f, int frameHeight) {
        const double h = std::max(16, frameHeight);
        switch (attribute) {
            case TextFormatAttribute::Font: t.look.fontFamily = f.fontFamily; break;
            case TextFormatAttribute::Size: t.look.fontSize = std::max(1.0, static_cast<double>(f.size)) / h; break;
            case TextFormatAttribute::Align: t.look.textAlign = static_cast<int>(f.align); break;
            case TextFormatAttribute::LineSpacing: t.look.lineSpacing = std::clamp(static_cast<double>(f.lineSpacing), 10.0, 1000.0); break;
            case TextFormatAttribute::LetterSpacing: t.look.letterSpacing = f.letterSpacing / h; break;
            default: break;
        }
    }
}

// The text bar's recent fonts in UltraVideo's settings.json
constexpr const char* kRecentFontsKey = "text.recentFonts";

void UltraVideoWindow::BuildTextBar() {
    // The framework's text bar, in pixels of the project's frame; it follows
    // the theme (the palette) as the panels do.
    textBar_ = CreateTextFormatBar("uv.textbar", 44.0f);
    textBar_->SetSizeUnit(" px", 4, 1000, 0, 1);
    textBar_->SetLetterSpacingUnit(" px", -50, 500, 1, 0.5);
    textBar_->SetFollowTheme(true);
    textBar_->onFormatChanged = [this](TextFormatAttribute attribute, const TextFormat& f) {
        ApplyTitleAttribute(attribute, f);
    };
    textBar_->onControlDone = [this]() {
        if (!editingTitle_.empty() && titleEditor_) titleEditor_->SetFocus(true);
    };
    // The font list: the project's title fonts on top, then the ones chosen
    // last (kept in the settings), then every installed font.
    textBar_->onFontListOpening = [this]() { textBar_->SetDocumentFonts(DocumentFonts()); };
    {
        UltraCanvasAppSettings settings("UltraVideo");
        settings.Load();
        textBar_->SetRecentFonts(settings.GetList(kRecentFontsKey));
    }
    textBar_->onRecentFontsChanged = [](const std::vector<std::string>& fonts) {
        UltraCanvasAppSettings settings("UltraVideo");
        settings.Load();
        settings.Set(kRecentFontsKey, fonts);
        settings.Save();
    };
    textBar_->SetVisible(false);
}

std::vector<std::string> UltraVideoWindow::DocumentFonts() const {
    std::vector<std::string> fonts;
    const int h = document_.Height();
    if (!editingTitle_.empty() && titleEditor_)
        AddTextFormatFonts(fonts, editingSpan_.Look().fontFamily, titleEditor_->GetDocument().get());
    for (const auto& title : document_.titles) {
        const VideoFXOverlay look = title.Look();
        AddTextFormatFonts(fonts, look.fontFamily, TextOverlayWords(look, h).get());
    }
    return fonts;
}

void UltraVideoWindow::ShowTextBar() {
    if (!textBar_) return;
    const bool show = !editingTitle_.empty() || document_.TitleIndex(selectedClip_) >= 0;
    if (textBar_->IsVisible() != show) {
        textBar_->SetVisible(show);
        if (viewerPane_) viewerPane_->InvalidateLayout();
        if (window_) window_->RequestRedraw();
    }
    if (show) SyncTextBar();
}

void UltraVideoWindow::SyncTextBar() {
    if (!textBar_) return;
    const int h = document_.Height();
    const TitleSpan* t = nullptr;
    if (!editingTitle_.empty()) t = &editingSpan_;
    else {
        const int index = document_.TitleIndex(selectedClip_);
        if (index >= 0) t = &document_.titles[static_cast<size_t>(index)];
    }
    if (!t) return;
    const VideoFXOverlay look = t->Look();
    TextFormat f;
    f.fontFamily = look.fontFamily;
    f.size = static_cast<float>(look.fontSize * h);
    f.align = BarAlign(look.textAlign);
    f.lineSpacing = static_cast<float>(look.lineSpacing);
    f.letterSpacing = static_cast<float>(look.letterSpacing * h);
    if (!editingTitle_.empty() && titleEditor_) {
        f = TextFormatAtCaret(titleEditor_->GetFormatState(), f, kTextOverlayPointsPerPixel);
    } else {
        // Bold, italic, underline, struck through: all along, as the words say
        auto words = TextOverlayWords(look, h);
        bool any = false, bold = true, italic = true, under = true, strike = true;
        for (const auto& block : words->blocks) {
            for (const auto& run : block.runs) {
                if (run.text.empty()) continue;
                any = true;
                bold = bold && run.bold; italic = italic && run.italic;
                under = under && run.underline; strike = strike && run.strikethrough;
            }
        }
        f.bold = any && bold; f.italic = any && italic; f.underline = any && under; f.strikethrough = any && strike;
    }
    textBar_->SetFormat(f);
}

int UltraVideoWindow::TitleAtViewerPoint(const Point2Df& p) const {
    auto surface = viewer_.GetSurface();
    if (!surface) return -1;
    const int w = document_.Width(), h = document_.Height();
    const Rect2Dd picture = surface->PictureRect();
    if (picture.width <= 0 || picture.height <= 0) return -1;
    const double scale = picture.height / h;
    const double now = document_.view.playhead;
    // The topmost title showing now whose picture holds the point
    for (int i = static_cast<int>(document_.titles.size()) - 1; i >= 0; --i) {
        const TitleSpan& t = document_.titles[static_cast<size_t>(i)];
        if (t.look.text.empty() || now < t.start || now >= t.End()) continue;
        const VideoFXOverlay look = t.Look();
        const TextOverlayPicture pic = DrawTextOverlay(look, h);
        if (!pic.image.IsValid()) continue;
        const Rect2Dd r = OverlayPictureRect(look, w, h, pic.image.width, pic.image.height);
        const double x = picture.x + r.x * scale, y = picture.y + r.y * scale;
        if (p.x >= x && p.x <= x + r.width * scale && p.y >= y && p.y <= y + r.height * scale) return i;
    }
    return -1;
}

void UltraVideoWindow::BeginTitleEdit(int index) {
    if (index < 0 || static_cast<size_t>(index) >= document_.titles.size()) return;
    CommitTitleEdit();
    StopPlayback();
    auto surface = viewer_.GetSurface();
    auto panel = viewer_.GetPanel();
    if (!surface || !panel) return;
    if (!titleMeasure_) titleMeasure_ = CreateRenderContext(Size2Di(4, 4), nullptr);
    const TitleSpan& t = document_.titles[static_cast<size_t>(index)];
    editingTitle_ = t.id;
    editingSpan_ = t;
    selectedClip_ = t.id;

    if (!titleHost_) {
        auto host = std::make_shared<TitleEditorHost>("uv.title-host");
        host->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
        if (!host->layoutItem.position) host->layoutItem.position = CSSLayout::Position();
        host->SetZIndex(OverlayZOrder::Overlays);
        host->SetBackgroundColor(Colors::Transparent);
        host->onPressOutside = [this]() { CommitTitleEdit(); };
        host->SetVisible(false);
        titleEditor_ = std::make_shared<UltraCanvasRichTextEdit>("uv.title-editor", 0, 0, 10, 10);
        titleEditor_->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
        if (!titleEditor_->layoutItem.position) titleEditor_->layoutItem.position = CSSLayout::Position();
        // A new line is set as the others; the box follows the words.
        titleEditor_->onDocumentChanged = [this]() {
            if (editingTitle_.empty() || !titleEditor_) return;
            if (auto words = titleEditor_->GetDocument()) {
                const VideoFXOverlay look = editingSpan_.Look();
                const float size = static_cast<float>(std::max(4.0, look.fontSize * document_.Height()));
                bool changed = SetTextLineSpacing(*words, size, static_cast<float>(look.lineSpacing));
                for (auto& block : words->blocks) {
                    if (block.align != EditorAlign(look.textAlign)) { block.align = EditorAlign(look.textAlign); changed = true; }
                }
                if (changed) titleEditor_->InvalidateDocument();
            }
            PlaceTitleEditor();
        };
        titleEditor_->onSelectionChanged = [this]() { SyncTextBar(); };
        host->AddChild(titleEditor_);
        panel->AddChild(host);
        titleHost_ = host;
    }

    // The words as the title holds them, for the project's frame
    const int h = document_.Height();
    RasterTextContent content = TextOverlayContent(editingSpan_.Look(), h, 100.0);
    PrepareTextLayerEditor(*titleEditor_, content, 1.0);
    RichTextEditStyle style = titleEditor_->GetStyle();
    style.blockSpacing = 0.0f;
    titleEditor_->SetStyle(style);
    titleEditor_->SetDocument(std::make_shared<UCRichDocument>(*content.document));
    titleEditor_->GetEditor().SetCaret(titleEditor_->GetEditor().DocumentEnd());
    titleHost_->SetVisible(true);

    // The title itself leaves the frame while its words are typed over it
    RefreshPreview();
    RequestFrame();
    PlaceTitleEditor();
    ShowTextBar();
    RefreshInspector();
    titleEditor_->SetFocus(true);
    Message(Tr("Typing the title on the frame: Escape, Ctrl+Enter or a click outside puts it in the video"));
}

void UltraVideoWindow::PlaceTitleEditor() {
    if (editingTitle_.empty() || !titleEditor_ || !titleHost_) return;
    auto surface = viewer_.GetSurface();
    if (!surface) return;
    const int w = document_.Width(), h = document_.Height();
    const Rect2Df s = surface->GetBounds();
    titleHost_->layoutItem.position->left = CSSLayout::Dimension::Px(s.x);
    titleHost_->layoutItem.position->top = CSSLayout::Dimension::Px(s.y);
    titleHost_->size.width = CSSLayout::Dimension::Px(s.width);
    titleHost_->size.height = CSSLayout::Dimension::Px(s.height);

    const Rect2Dd picture = surface->PictureRect();
    const double scale = picture.height > 0 ? picture.height / h : 1.0;
    if (std::fabs(titleEditor_->GetZoom() - scale) > 1e-6) titleEditor_->SetZoom(static_cast<float>(scale));

    // The words as the title will lay them out: its widest line and its
    // height, in the project's pixels, give the picture's place by the
    // title's anchor - and the editor's box lies where the text lies in it.
    const VideoFXOverlay t = editingSpan_.Look();
    const double size = std::max(4.0, t.fontSize * h);
    const double tracking = t.letterSpacing * h;
    double widest = 0.0;
    // The lines' heights as their largest letters need them: the editor lays
    // a larger or smaller word out on its next frame, and a box sized before
    // that showed a scrollbar.
    const double lineAdvance = size * t.lineSpacing / 100.0;
    double linesHeight = 0.0;
    if (auto words = titleEditor_->GetDocument()) {
        for (const auto& block : words->blocks) {
            double width = 0.0;
            double lineHeight = lineAdvance;
            for (const auto& run : block.runs) {
                if (run.text.empty()) continue;
                FontStyle fs;
                fs.fontFamily = run.fontFamily.empty() ? t.fontFamily : run.fontFamily;
                fs.fontSize = run.fontSizePt > 0.0f ? run.fontSizePt : static_cast<float>(size * kTextOverlayPointsPerPixel);
                fs.fontWeight = run.bold ? FontWeight::Bold : FontWeight::Normal;
                fs.fontSlant = run.italic ? FontSlant::Italic : FontSlant::Normal;
                lineHeight = std::max(lineHeight, fs.fontSize / kTextOverlayPointsPerPixel * 1.3);
                size_t letters = 0;
                for (unsigned char ch : run.text) if ((ch & 0xC0) != 0x80) ++letters;
                // A word's own letter spacing, or the title's
                width += letters * (run.letterSpacingPt ? *run.letterSpacingPt / kTextOverlayPointsPerPixel : tracking);
                if (titleMeasure_) {
                    titleMeasure_->SetFontFace(fs.fontFamily, fs.fontWeight, fs.fontSlant);
                    titleMeasure_->SetFontSize(fs.fontSize);
                    width += titleMeasure_->GetTextLineWidth(run.text);
                }
            }
            widest = std::max(widest, width);
            linesHeight += lineHeight;
        }
    }
    const double textH = std::max({static_cast<double>(titleEditor_->GetContentHeight()), lineAdvance, linesHeight});
    const int band = t.box ? std::max(2, static_cast<int>(std::lround(size / 3.0))) : 0;
    const int drop = t.shadow ? std::max(1, static_cast<int>(std::lround(size / 18.0))) : 0;
    const int pad = std::max(band, drop);
    const double textW = widest + size * 0.1;
    const Rect2Dd r = OverlayPictureRect(t, w, h, static_cast<int>(std::ceil(textW)) + 2 * pad,
                                       static_cast<int>(std::ceil(textH)) + 2 * pad);
    // Room for the next letters, on the side the lines grow to
    const double room = size * 2.0;
    double left = r.x + pad, boxW = textW + room;
    if (t.textAlign == 1) left -= room / 2.0;
    else if (t.textAlign == 2) left -= room;
    const double top = r.y + pad;
    titleEditor_->layoutItem.position->left = CSSLayout::Dimension::Px(static_cast<float>(std::floor(picture.x + left * scale)));
    titleEditor_->layoutItem.position->top = CSSLayout::Dimension::Px(static_cast<float>(std::floor(picture.y + top * scale)));
    titleEditor_->size.width = CSSLayout::Dimension::Px(static_cast<float>(std::ceil(boxW * scale) + 2.0));
    titleEditor_->size.height = CSSLayout::Dimension::Px(static_cast<float>(std::ceil(textH * scale) + 2.0));
    titleHost_->InvalidateLayout();
    if (auto panel = viewer_.GetPanel()) panel->InvalidateLayout();
    if (window_) window_->RequestRedraw();
}

void UltraVideoWindow::RestyleTitleEditor() {
    if (editingTitle_.empty() || !titleEditor_) return;
    const int h = document_.Height();
    const VideoFXOverlay look = editingSpan_.Look();
    RasterTextContent content = TextOverlayContent(look, h, 100.0);
    RichTextEditStyle style = TextLayerEditStyle(content);
    style.blockSpacing = 0.0f;
    titleEditor_->SetStyle(style);
    if (auto words = titleEditor_->GetDocument()) {
        SetTextLineSpacing(*words, content.fontSizePx, static_cast<float>(look.lineSpacing));
        for (auto& block : words->blocks) block.align = EditorAlign(look.textAlign);
    }
    titleEditor_->InvalidateDocument();
    PlaceTitleEditor();
}

bool UltraVideoWindow::ColourTitle(int title, uint32_t rgb) {
    char hex[8];
    std::snprintf(hex, sizeof hex, "#%06X", static_cast<unsigned>(rgb & 0xFFFFFFu));
    if (!editingTitle_.empty() && titleEditor_ && titleEditor_->HasSelection()) {
        // The selected words, as runs of their own
        RichCharFormatDelta colour;
        colour.setColor = true;
        colour.color = hex;
        titleEditor_->ApplyCharFormat(colour);
        titleEditor_->SetFocus(true);
        return true;
    }
    // The whole title: its colour, and its words' own colours go (Edit puts
    // a title being typed in first)
    if (title < 0 || static_cast<size_t>(title) >= document_.titles.size()) return false;
    const int h = document_.Height();
    Edit(Tr("Colour title"), [title, rgb, h](Document& d) {
        if (title < 0 || static_cast<size_t>(title) >= d.titles.size()) return;
        TitleSpan& t = d.titles[static_cast<size_t>(title)];
        t.look.textColor = rgb;
        if (!t.look.richText.empty()) {
            auto words = TextOverlayWords(t.Look(), h);
            for (auto& block : words->blocks)
                for (auto& run : block.runs) run.color.clear();
            t.look.richText = TextOverlayWordsToHtml(*words);
            t.look.richTextHeight = h;
        }
    });
    return true;
}

void UltraVideoWindow::ApplyTitleAttribute(TextFormatAttribute attribute, const TextFormat& f) {
    const int h = document_.Height();
    if (!editingTitle_.empty() && titleEditor_) {
        if (IsCharacterAttribute(attribute) && titleEditor_->HasSelection()) {
            // The selected words take it, as runs of their own
            titleEditor_->ApplyCharFormat(TextFormatCharDelta(attribute, f, kTextOverlayPointsPerPixel));
        } else {
            // The whole title
            ApplyToSpan(editingSpan_, attribute, f, h);
            if (auto words = titleEditor_->GetDocument()) ApplyToAllRuns(*words, attribute, f);
            if (IsCharacterAttribute(attribute) && attribute != TextFormatAttribute::Font &&
                attribute != TextFormatAttribute::Size && attribute != TextFormatAttribute::LetterSpacing) {
                titleEditor_->ApplyCharFormat(TextFormatCharDelta(attribute, f, kTextOverlayPointsPerPixel));   // and what is typed next
            }
            RestyleTitleEditor();
        }
        titleEditor_->SetFocus(true);
        PlaceTitleEditor();
        SyncTextBar();
        return;
    }
    // No title being typed: the selected title, as one undo step
    const int index = document_.TitleIndex(selectedClip_);
    if (index < 0) return;
    const std::string labels[] = { Tr("Title Font"), Tr("Title Size"), Tr("Title Bold"), Tr("Title Italic"),
                                   Tr("Title Underline"), Tr("Title Strikethrough"), Tr("Title Alignment"),
                                   Tr("Title Line Spacing"), Tr("Title Letter Spacing") };
    const bool slider = attribute == TextFormatAttribute::Size || attribute == TextFormatAttribute::LineSpacing ||
                        attribute == TextFormatAttribute::LetterSpacing;
    Edit(labels[static_cast<int>(attribute)], [index, attribute, f, h](Document& d) {
        if (index < 0 || static_cast<size_t>(index) >= d.titles.size()) return;
        TitleSpan& t = d.titles[static_cast<size_t>(index)];
        ApplyToSpan(t, attribute, f, h);
        if (IsCharacterAttribute(attribute) && attribute != TextFormatAttribute::Size) {
            auto words = TextOverlayWords(t.Look(), h);
            ApplyToAllRuns(*words, attribute, f);
            t.look.richText = TextOverlayWordsToHtml(*words);
            t.look.richTextHeight = h;
        }
    }, slider ? "title-bar-" + std::to_string(static_cast<int>(attribute)) : std::string());
    SyncTextBar();
}

void UltraVideoWindow::CommitTitleEdit() {
    if (editingTitle_.empty()) return;
    // Cleared first: the edit below re-enters through the refreshes
    const std::string id = editingTitle_;
    editingTitle_.clear();
    TitleSpan span = editingSpan_;
    std::shared_ptr<UCRichDocument> words = titleEditor_ ? titleEditor_->GetDocument() : nullptr;
    if (titleHost_) titleHost_->SetVisible(false);
    if (window_ && titleEditor_ && window_->GetFocusedElement() == titleEditor_.get()) {
        if (auto surface = viewer_.GetSurface()) surface->SetFocus(true);
    }
    const int index = document_.TitleIndex(id);
    if (!words || index < 0) { RefreshPreview(); RequestFrame(); ShowTextBar(); return; }

    std::string plain = words->ToPlainText();
    while (!plain.empty() && (plain.back() == '\n' || plain.back() == '\r')) plain.pop_back();
    const int h = document_.Height();
    span.look.text = plain;
    span.look.richText = TextOverlayWordsToHtml(*words);
    span.look.richTextHeight = h;
    const TitleSpan& before = document_.titles[static_cast<size_t>(index)];
    const VideoFXOverlay a = before.Look(), b = span.Look();
    const bool unchanged = a.text == b.text && a.fontFamily == b.fontFamily && a.textAlign == b.textAlign &&
                           a.lineSpacing == b.lineSpacing && a.letterSpacing == b.letterSpacing &&
                           a.fontSize == b.fontSize && TextOverlayWordsToHtml(*TextOverlayWords(a, h)) == b.richText;
    if (unchanged) {
        RefreshPreview();
        RequestFrame();
        ShowTextBar();
        Message(Tr("The title is unchanged"));
        return;
    }
    if (plain.find_first_not_of(" \t\r\n") == std::string::npos) {
        Message(Tr("The title was emptied: it keeps its text (delete the title on its lane to remove it)"));
        RefreshPreview();
        RequestFrame();
        ShowTextBar();
        return;
    }
    Edit(Tr("Edit Title"), [id, span](Document& d) {
        const int i = d.TitleIndex(id);
        if (i < 0) return;
        TitleSpan& t = d.titles[static_cast<size_t>(i)];
        t.look.text = span.look.text;
        t.look.fontSize = span.look.fontSize;
        t.look.richText = span.look.richText;
        t.look.richTextHeight = span.look.richTextHeight;
        t.look.fontFamily = span.look.fontFamily;
        t.look.textAlign = span.look.textAlign;
        t.look.lineSpacing = span.look.lineSpacing;
        t.look.letterSpacing = span.look.letterSpacing;
    });
    RequestFrame();
    Message(Tr("The title is in the video"));
}

// ============================================================================
// keys, drops, messages
// ============================================================================
bool UltraVideoWindow::TextHasFocus() const {
    UltraCanvasUIElement* focused = window_ ? window_->GetFocusedElement() : nullptr;
    return focused && (dynamic_cast<UltraCanvasTextInput*>(focused) || dynamic_cast<UltraCanvasTimecodeField*>(focused) ||
                       dynamic_cast<UltraCanvasRichTextEdit*>(focused) ||
                       (textBar_ && textBar_->HasKeyboardFocus()));   // a size typed, a font looked up
}

bool UltraVideoWindow::OnKey(const UCEvent& event) {
    if (event.type == UCEventType::Drop) {
        if (event.droppedFiles.empty()) return false;
        ImportFiles(event.droppedFiles);
        return true;
    }
    if (event.type != UCEventType::KeyDown) return false;
    const bool ctrl = event.ctrl || event.meta;
    // A title typed on the frame: Escape or Ctrl+Enter puts it in the video
    // (Enter starts a new line); the file keys still work, after it; every
    // other key is the title's.
    if (!editingTitle_.empty()) {
        const bool fileKey = ctrl && (event.virtualKey == UCKeys::S || event.virtualKey == UCKeys::O ||
                                      event.virtualKey == UCKeys::N || event.virtualKey == UCKeys::E);
        // A control of the text bar has the keyboard (a size typed, a font
        // looked up by its first letters): the keys are its, and the title
        // stays open - finishing it sent the size to the whole title.
        // Escape gives the keys back to the title.
        if (!fileKey && textBar_ && textBar_->IsVisible() && textBar_->HasKeyboardFocus()) {
            if (event.virtualKey == UCKeys::Escape && titleEditor_) {
                titleEditor_->SetFocus(true);
                return true;
            }
            return false;
        }
        if (event.virtualKey == UCKeys::Escape ||
            (ctrl && (event.virtualKey == UCKeys::Return || event.virtualKey == UCKeys::NumPadEnter))) {
            CommitTitleEdit();
            return true;
        }
        if (!fileKey && TextHasFocus()) return false;
        CommitTitleEdit();
    }
    if (ctrl) {
        switch (event.virtualKey) {
            case UCKeys::Z:
                if (event.shift) { if (history_.Redo(document_)) { RefreshAll(); } }
                else if (history_.Undo(document_)) { RefreshAll(); }
                return true;
            case UCKeys::Y: if (history_.Redo(document_)) RefreshAll(); return true;
            case UCKeys::S: if (event.shift) SaveProjectAs(); else SaveProject(); return true;
            case UCKeys::O: OpenProject(); return true;
            case UCKeys::N: if (event.shift) MakeStory(); else NewProject(); return true;
            case UCKeys::I: ImportMedia(); return true;
            case UCKeys::E: Export(); return true;
            default: break;
        }
        return false;
    }
    if (TextHasFocus()) return false;
    switch (event.virtualKey) {
        case UCKeys::Escape:
            if (dragKind_ != DragKind::Nothing) {   // a drag from the bin let go
                CancelDrag();
                Message("Drag cancelled.");
                return true;
            }
            return false;
        case UCKeys::Space:
            // With Alt it is somebody's shortcut (the window's menu, on many
            // desktops), as with Ctrl or Super, which went back above.
            if (event.alt) return false;
            TogglePlay();
            return true;
        case UCKeys::V: SetTool(TimelineTool::Select); return true;
        case UCKeys::B: SetTool(TimelineTool::Blade); return true;
        case UCKeys::T: SetTool(TimelineTool::Trim); return true;
        case UCKeys::Y: SetTool(TimelineTool::Slip); return true;
        case UCKeys::N: snapping_ = !snapping_; if (timeline_) timeline_->SetSnapping(snapping_); RefreshToolbarLooks(); return true;
        default: break;
    }
    return false;
}

void UltraVideoWindow::Message(const std::string& text) {
    if (status_) status_->SetText(text);
    messageTicks_ = kMessageTicks;
}

} // namespace UltraVideo

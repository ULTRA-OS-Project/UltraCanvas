// Apps/UltraSnip/ui/UltraSnipWindow.cpp
// See the header.
// Version: 0.13.0 - a recording with the computer's sound, the microphone and the mouse pointer, as the
//                   settings say; the status line says what of the sound is missing
// Version: 0.12.2 - Save as: its Settings show a preview of the file
// Version: 0.12.1 - the Print Screen key brings the bar up with Full screen as the shape too (it took
//                   the screen at once: with several monitors the chooser over the dimmed screen,
//                   no bar); the bar is raised above the dimmed screen again once it has settled
// Version: 0.12.0 - the selection's hint centred under the bar (SetHintCentre), on its monitor, not
//                   across two; the settings page says when another program holds Print Screen
// Version: 0.11.0 - Full screen with two or more monitors connected: a panel a monitor (1, 2, 3 ...,
//                   its part of the capture on it) and All, over the frozen screen dimmed, each
//                   monitor's number drawn large in its middle there (SetScreenMarks)
// Version: 0.10.5 - the selection is told where the bar is (SetCoveredArea), also when the bar is
//                   moved: the magnification glass lies in the corner and gives way to the bar only
// Version: 0.10.4 - the selection shows the mouse pointer magnification glass as the settings say
// Version: 0.10.3 - what is placed from the capture's pixels (the hint, the recording bar) goes
//                   through the capture's scale: right on a Mac's second display, which is
//                   captured now when the pointer is on it
// Version: 0.10.2 - while the screen is dimmed the bar opens on a screen the selection covers
//                   (macOS dims one display); macOS lists its displays and says where the
//                   pointer is now, so the bar opens on the pointer's display there
// Version: 0.10.1 - the bar and the hint are placed in the units the window is placed in (points
//                   on macOS), and on the window's own screen where no screens are listed
//                   (macOS): the bar opened where the system put it, not at the top centre
// Version: 0.10.0 - the Print Screen key brings the bar up over the dimmed screen for a new snip,
//                   as starting UltraSnip does (it opened the selection without the bar); the
//                   bar is kept above the selection, which is above every window now; a
//                   cancelled selection puts the window back as it was
// Version: 0.9.3 - the bar opens at the top centre of the screen the mouse pointer is on
//                  (the primary where the platform does not say), also when the window
//                  of a resident UltraSnip comes back
// Version: 0.9.2 - the overlay and the pickable windows are the framework's
//                  (UltraCanvasScreenAreaPicker), the same as before
// Version: 0.9.1 - zoomed to 200 % or more, the picture's pixels are hard-edged squares
// Version: 0.9.0 - the picture in an UltraCanvasZoomPanImage: the wheel zooms it about the
//                  cursor, a drag moves it while it is larger than the pane (never off it),
//                  a double-click fits it again; a small snip still starts at its own size
// Version: 0.8.0 - the bar, the snip's ground, the rules and the status line are the theme's
//                  roles, again on every theme change (ApplyLook): a dark desktop gives a dark bar
// Version: 0.7.1 - the kit's colours and sizes as functions (UltraCanvasSettingsPageKit 1.2.0)
// Version: 0.7.0 - resident (--background, started by UltraDesktop): a close hides the window
// Version: 0.6.0 - the Print Screen key starts a snip, taken from the system (StartExclusive)
// Version: 0.5.1 - the Start button as wide as its measured icon and text
// Version: 0.5.0 - opens at the top centre of the screen over the screen already dimmed
//                  (Arm); the delay a segmented choice like the shape and the kind;
//                  each segment its own tooltip
// Version: 0.4.1 - the delay list measured in its font, not estimated (Thai ran wide)
// Version: 0.4.0 - the texts go through Tr (UltraLocalisation)
// Version: 0.3.0 - one bar at the top, icons for the choices and actions, the settings
//                  window's type size; the bar alone until there is a snip; New is Start
// Version: 0.2.0 - the settings window; the picture type, folders and after-snip behaviour
// Version: 0.1.1 - the result shown from its pixels (UCImage::FromRgba)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraSnipWindow.h"

#include "UltraSnipSettingsDialog.h"
#include "UltraSnipSound.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageViewer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <utility>
#include <vector>

#ifndef ULTRASNIP_VERSION
#error "ULTRASNIP_VERSION must come from Docs/UltraSnip/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace UltraSnip {

namespace {
// The window's colours: roles of the current theme, read when they are set
// (and again by ApplyLook when the theme changes)
const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }
Color ChromeColor() { return Roles().panel; }        // the bar
Color LineColor() { return Roles().line; }           // the rules, the line under the bar
Color CanvasColor() { return Roles().ground; }       // under the snip
Color StatusColor() { return Roles().inkMuted; }     // the line of news
Color ErrorColor() { return Roles().danger; }        // ... when something went wrong
constexpr int kBarHeight = 44;              // the bar: 28-high controls with 8 above and below
constexpr int kControlHeight = 28;
constexpr int kChoiceWidth = 34;            // one icon segment
constexpr int kIconButtonWidth = 30;
constexpr int kMinWidth = 700;              // every control of the bar, and room for the news
constexpr int kMinOpenHeight = 360;         // opened out: room for the snip under the bar
constexpr int kDelays[] = {0, 3, 5, 10};
constexpr unsigned kSettleMs = 350;         // the window has left the screen by then
constexpr unsigned kRecordingTickMs = 250;
constexpr int kBarTopMargin = 8;            // the armed bar's distance from the top of the screen

std::string LowerExtension(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
    std::string ext = path.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

std::string ParentFolder(const std::string& path) {
    const std::filesystem::path p = PathFromUtf8(path);
    return p.has_parent_path() ? PathToUtf8(p.parent_path()) : std::string();
}

std::string FileName(const std::string& path) { return PathToUtf8(PathFromUtf8(path).filename()); }

// What a window is placed in, per logical pixel: SetWindowPosition,
// GetContentScreenOrigin and GetScreenBounds count physical pixels on X11
// and Windows (the device scale) and points on macOS (1) - the ratio of the
// window's size in those units to its logical size
float GeometryScale(const UltraCanvasWindow& window) {
    int nativeWidth = 0, nativeHeight = 0, width = 0, height = 0;
    window.GetNativeWindowSize(nativeWidth, nativeHeight);
    window.GetWindowSize(width, height);
    return nativeWidth > 0 && width > 0 ? static_cast<float>(nativeWidth) / static_cast<float>(width) : 1.0f;
}

int IndexOf(const int* values, size_t count, int value) {
    for (size_t i = 0; i < count; ++i)
        if (values[i] == value) return static_cast<int>(i);
    return 0;
}
} // namespace

UltraSnipWindow::UltraSnipWindow(UltraCanvasApplication& app) : app_(app) {}

UltraSnipWindow::~UltraSnipWindow() {
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    printKey_.Stop();   // no press reaches a window being taken down
    UltraSnipSettingsDialog::Shutdown();
    if (delayTimer_) app_.StopTimer(delayTimer_);
    if (hintTimer_) app_.StopTimer(hintTimer_);
    if (recordingTimer_) app_.StopTimer(recordingTimer_);
    recordingBar_.reset();
    if (recorder_) recorder_->Stop();
    recorder_.reset();
    screenChooser_.reset();
    overlay_.reset();
    if (window_) {
        window_->onWindowClosing = nullptr;
        window_->Close();
    }
}

// ===== BUILDING =====

bool UltraSnipWindow::Create() {
    settings_.Load();

    // Until there is a snip the window is its bar alone; the picture or the
    // recording opens it out below the bar (SetCompact).
    WindowConfig config;
    config.title = std::string("UltraSnip ") + ULTRASNIP_VERSION;
    config.width = 820;
    config.height = kBarHeight;
    config.minWidth = kMinWidth;
    config.minHeight = kBarHeight;
    config.backgroundColor = CanvasColor();
    window_ = CreateWindow(config);
    if (!window_) return false;

    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetBackgroundColor(CanvasColor());
    window->AddChild(BuildToolbar());
    window->AddChild(BuildContent());
    ApplySettingsToControls();
    ShowNothing(Tr("Click Start, or press Ctrl+N, to take a snip."));
    // The theme changing while UltraSnip runs (a dark desktop, Dark on the
    // Look page): the elements that follow it re-style by themselves,
    // ApplyLook brings the colours set here along
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });
    ApplyLook();

    window->InstallEventFilter("ultrasnip-keys", [this](const UCEvent& event) { return OnKey(event); },
                               {UCEventType::KeyDown});
    // The bar moved while the screen is dimmed: the hint under it and the
    // magnification glass beside it follow (nothing while it is not)
    window->onWindowMove = [this](int, int) { PlaceHintUnderBar(); };
    window->onWindowClosing = [this]() {
        Disarm();
        if (recorder_ && recorder_->IsRecording()) StopRecording();
        settings_.Save();
        if (resident_) {
            // Started by the desktop for the session: the window goes, UltraSnip
            // and the Print Screen key stay
            window_->Hide();
            return false;
        }
        app_.RequestExit();
        return true;
    };
    return true;
}

namespace {
// The bar's segmented choices: icons only, in the settings window's type
// size, each segment naming itself in its own tooltip.
std::shared_ptr<UltraCanvasSegmentedControl> MakeIconChoice(const std::string& id,
                                                            const std::vector<std::pair<std::string, std::string>>& segments) {
    auto control = CreateSegmentedControl(id, 0, 0, static_cast<long>(segments.size()) * kChoiceWidth, kControlHeight);
    SegmentedControlStyle look = control->GetStyle();
    look.fontSize = SettingsPageKit::TextFontSize();
    look.iconSize = 16;
    look.iconAsMask = true;
    look.paddingHorizontal = 6;
    look.paddingVertical = 4;
    look.cornerRadius = 4.0f;
    control->SetStyle(look);
    control->SetFollowTheme(true);   // the sizes above, the theme's colours over them
    for (const auto& segment : segments) control->AddSegment("", SettingsPageKit::IconPath(segment.first));
    for (size_t i = 0; i < segments.size(); ++i) control->SetSegmentTooltip(static_cast<int>(i), segments[i].second);
    control->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    return control;
}

std::shared_ptr<UltraCanvasContainer> MakeBarRule(const std::string& id) {
    auto rule = std::make_shared<UltraCanvasContainer>(id, 0, 0, 1, 22);
    rule->SetBackgroundColor(LineColor());
    rule->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    return rule;
}
} // namespace

// One bar for everything: Start, the shape, the kind and the delay; then
// what can be done with the snip (shown once there is one), its line of
// news, and Settings at the far end.
std::shared_ptr<UltraCanvasContainer> UltraSnipWindow::BuildToolbar() {
    using SettingsPageKit::MakeButton;
    auto bar = std::make_shared<UltraCanvasContainer>("snip.bar");
    bar->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bar->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    bar->size.height = CSSLayout::Dimension::Px(kBarHeight);
    bar->SetPadding(0, 10, 0, 10);
    bar->SetBackgroundColor(ChromeColor());
    bar_ = bar;

    // As wide as its icon and its word in the language shown, measured in its
    // own font when the bar is laid out (the button grows to its text, and a
    // width of 1 leaves it nothing else): "Start" and "開始" are no longer
    // padded out to the same 72 px, and "Démarrer" is not cut
    startButton_ = MakeButton("snip.start", Tr("Start"), 1, [this]() { StartCapture(RequestFromControls()); },
                              "scissors.svg");
    startButton_->SetGrowToFitText(true);
    startButton_->SetTooltip(Tr("Take a snip with the shape, kind and delay chosen here (Ctrl+N)"));
    bar->AddChild(startButton_);

    modes_ = MakeIconChoice("snip.mode", {{"snip-rectangle.svg", Tr("Rectangle: an area you drag out")},
                                          {"snip-window.svg", Tr("Window: the window you click")},
                                          {"snip-screen.svg", Tr("Full screen: the whole screen")}});
    modes_->onSegmentSelected = [this](int index) {
        settings_.mode = index == 1 ? SnipMode::Window : index == 2 ? SnipMode::FullScreen : SnipMode::Rectangle;
        if (armed_ && overlay_) overlay_->SetMode(settings_.mode);
    };
    bar->AddChild(modes_);

    kinds_ = MakeIconChoice("snip.kind", {{"image.svg", Tr("Picture: a screenshot")},
                                          {"snip-video.svg", Tr("Video: a recording of the area")}});
    kinds_->onSegmentSelected = [this](int index) { settings_.kind = index == 1 ? SnipKind::Video : SnipKind::Picture; };
    bar->AddChild(kinds_);

    // The delay as a choice like the shape and the kind: 0, 3, 5 or 10
    // seconds, every segment as wide as the widest caption in the language
    // shown - measured in the control's font by the window, which has its
    // render context before the bar is built (an estimate of ~0.62 em a
    // character without one).
    std::vector<std::string> delayItems;
    for (int seconds : kDelays) delayItems.push_back(TrF("{0} s", seconds));
    delays_ = CreateSegmentedControl("snip.delay", 0, 0, 0, kControlHeight);
    SegmentedControlStyle delayLook = delays_->GetStyle();
    delayLook.fontSize = SettingsPageKit::TextFontSize();
    delayLook.paddingHorizontal = 6;
    delayLook.paddingVertical = 4;
    delayLook.cornerRadius = 4.0f;
    delays_->SetStyle(delayLook);
    delays_->SetFollowTheme(true);
    IRenderContext* measure = window_ ? window_->GetRenderContext() : nullptr;
    if (measure) {
        measure->PushState();
        measure->SetFontFace(delayLook.fontFamily, FontWeight::Normal, FontSlant::Normal);
        measure->SetFontSize(delayLook.fontSize);
    }
    int widest = 0;
    for (const std::string& item : delayItems) {
        const int width = measure ? measure->GetTextLineWidth(item)
                                  : static_cast<int>(utf8_length(item) * delayLook.fontSize * 0.62f);
        widest = std::max(widest, width);
        delays_->AddSegment(item);
    }
    if (measure) measure->PopState();
    const int segmentWidth = std::clamp(widest + static_cast<int>(delayLook.paddingHorizontal) * 2 + 4, kChoiceWidth, 90);
    const int delayWidth = segmentWidth * static_cast<int>(delayItems.size());
    delays_->SetSize(delayWidth, kControlHeight);
    delays_->size.width = CSSLayout::Dimension::Px(static_cast<float>(delayWidth));
    delays_->SetSegmentTooltip(0, Tr("No delay: the screen is taken at once"));
    for (int i = 1; i < static_cast<int>(std::size(kDelays)); ++i)
        delays_->SetSegmentTooltip(i, TrF("Wait {0} seconds before the screen is taken, so a menu can be opened first",
                                          kDelays[i]));
    delays_->onSegmentSelected = [this](int index) {
        settings_.delaySeconds = kDelays[std::clamp(index, 0, 3)];
    };
    delays_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    bar->AddChild(delays_);

    // What can be done with the snip: there only while there is one
    actions_ = std::make_shared<UltraCanvasContainer>("snip.actions");
    actions_->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    actions_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    actionsRule_ = MakeBarRule("snip.actions-rule");
    actions_->AddChild(actionsRule_);

    saveButton_ = MakeButton("snip.save", "", kIconButtonWidth, [this]() { SaveAs(); }, "save.svg");
    saveButton_->SetTooltip(Tr("Save as: the snip under another name or type (Ctrl+S)"));
    actions_->AddChild(saveButton_);

    copyButton_ = MakeButton("snip.copy", "", kIconButtonWidth, [this]() {
        if (CopyPictureToClipboard()) SetStatus(Tr("Copied to the clipboard."));
    }, "copy.svg");
    copyButton_->SetTooltip(Tr("Copy: the picture to the clipboard (Ctrl+C)"));
    actions_->AddChild(copyButton_);

    folderButton_ = MakeButton("snip.folder", "", kIconButtonWidth, [this]() { OpenFolder(); }, "folder-open.svg");
    folderButton_->SetTooltip(Tr("Open folder: the saved file's folder in the file manager"));
    actions_->AddChild(folderButton_);

    paintButton_ = MakeButton("snip.paint", "", kIconButtonWidth, [this]() { EditInPaint(); }, "edit.svg");
    paintButton_->SetTooltip(Tr("Edit in UltraPaint: open the saved picture there"));
    actions_->AddChild(paintButton_);
    bar->AddChild(actions_);

    // What just happened: the size, saved, copied - short enough for two
    // lines in any language; the saved file's whole path is the tooltip
    status_ = CreateLabel("snip.status", "");
    status_->SetTextColor(StatusColor());
    status_->SetFontSize(SettingsPageKit::NoteFontSize());
    status_->SetWrap(TextWrap::WrapWord);
    status_->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
    status_->size.height = CSSLayout::Dimension::Px(kBarHeight);
    status_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    bar->AddChild(status_);

    settingsButton_ = MakeButton("snip.settings", "", kIconButtonWidth, [this]() { OpenSettings(); }, "settings.svg");
    settingsButton_->SetTooltip(Tr("Settings: the picture type and folder, the recording's type and frame rate, "
                                   "what happens after a snip"));
    bar->AddChild(settingsButton_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> UltraSnipWindow::BuildContent() {
    content_ = std::make_shared<UltraCanvasContainer>("snip.content");
    content_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    content_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    content_->SetBackgroundColor(CanvasColor());
    content_->SetBorderTop(1, LineColor());
    content_->SetPadding(12);

    // Shown whole and never enlarged, as before; the wheel zooms about the
    // cursor, a drag moves it once it is larger than the pane, a double-click
    // fits it again
    picture_ = std::make_shared<UltraCanvasZoomPanImage>("snip.picture");
    picture_->SetFitEnlarges(false);
    picture_->SetPanKeptInView(true);
    picture_->SetSharpPixelsFrom(2.0);          // from 200 %: pixels as squares, to read a snip closely
    picture_->SetCanvasColor(CanvasColor());
    picture_->SetTooltip(Tr("Scroll to zoom, drag to move, double-click to fit"));
    picture_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    picture_->SetVisible(false);
    content_->AddChild(picture_);

    viewer_ = CreateMediaViewer("snip.viewer", 0, 0, 0, 0);
    viewer_->SetTopBarsVisible(false);          // one recording, not a folder to browse
    viewer_->SetGrabFocusOnAttach(false);
    viewer_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    viewer_->SetVisible(false);
    content_->AddChild(viewer_);
    content_->SetVisible(false);
    return content_;
}

// The bar alone, or the bar with the snip under it. Opened out, the window
// takes the height it last had opened out.
void UltraSnipWindow::SetCompact(bool compact) {
    if (!window_ || compact == compact_) return;
    compact_ = compact;
    const int width = static_cast<int>(window_->GetWidth());
    if (compact) {
        const int height = static_cast<int>(window_->GetHeight());
        if (height > kBarHeight + 100) openHeight_ = height;
        if (content_) content_->SetVisible(false);
        window_->SetWindowSize(width, kBarHeight);
    } else {
        if (content_) content_->SetVisible(true);
        window_->SetWindowSize(width, std::max(openHeight_, kMinOpenHeight));
    }
}

void UltraSnipWindow::ApplySettingsToControls() {
    if (modes_) modes_->SetSelectedIndex(settings_.mode == SnipMode::Window ? 1 : settings_.mode == SnipMode::FullScreen ? 2 : 0);
    if (kinds_) kinds_->SetSelectedIndex(settings_.kind == SnipKind::Video ? 1 : 0);
    if (delays_) delays_->SetSelectedIndex(IndexOf(kDelays, 4, settings_.delaySeconds));
    ApplyPrintKey();
}

// ===== THE PRINT SCREEN KEY =====
// Taken from the system while UltraSnip runs (StartExclusive: on Windows a
// low-level hook swallows it, so the Snipping Tool does not open as well).
// Without a way to take it - another program holds it, a platform with no
// global shortcuts - the key stays the system's, and UltraSnip says so only
// in its log: it is a convenience, not something to stop for.
void UltraSnipWindow::ApplyPrintKey() {
    if (!settings_.takePrintKey) {
        printKey_.Stop();
        printKeyProblem_.clear();
        return;
    }
    if (printKey_.IsRunning()) {
        printKeyProblem_.clear();
        return;
    }
    std::string error;
    const bool taken = printKey_.StartExclusive("Print", [this]() {
        app_.PostToUIThread([this]() { OnPrintKey(); });   // the shortcut's thread
    }, &error);
    // The settings page says so too (a window manager's own screenshot
    // shortcut holds it on many Linux desktops), where the log alone went unread
    printKeyProblem_ = taken ? std::string() : (error.empty() ? std::string("Print") : error);
    if (!taken) std::cerr << "UltraSnip: the Print Screen key stays the system's: " << error << std::endl;
}

// The bar over the dimmed screen, as starting UltraSnip gives it: the shape
// last chosen can be dragged out (or a window clicked) at once, and the bar
// is there to choose another shape, a video or a delay. After the delay on
// the bar, when there is one, so a menu can be opened first. Whatever the
// shape: with the whole screen as the shape the bar comes up too, and Start
// (or Enter, over the dimmed screen) takes it - the key used to take it at
// once, and with several monitors that put up the monitor chooser over the
// dimmed screen without the bar, which read as a rectangle selection with
// no UltraSnip window. A snip already under way - the screen dimmed for a
// choice, the delay running, a recording - is left to finish. A snip on
// show stays UltraSnip's until the new one is taken: cancelled, the window
// is back as it was, hidden if it was hidden.
void UltraSnipWindow::OnPrintKey() {
    if (!window_ || armed_ || capturing_ || (recorder_ && recorder_->IsRecording())) return;
    const SnipRequest request = RequestFromControls();
    armedByKey_ = true;
    shownBeforeArm_ = window_->IsWindowVisible();
    BeginArm(request.delaySeconds);
}

void UltraSnipWindow::OpenSettings() {
    if (!window_) return;
    Disarm();   // the settings window would open under the dimmed screen
    UltraSnipSettingsDialog::Show(window_.get(), &settings_, [this]() { ApplySettingsToControls(); },
                                  [this]() { return printKeyProblem_; });
}

SnipRequest UltraSnipWindow::RequestFromControls() const {
    SnipRequest request;
    request.mode = settings_.mode;
    request.kind = settings_.kind;
    request.delaySeconds = settings_.delaySeconds;
    request.startAtOnce = true;
    return request;
}

void UltraSnipWindow::Show() {
    if (!window_) return;
    window_->Show();
    window_->RaiseAndFocus();
}

void UltraSnipWindow::Present(const SnipRequest& request) {
    // The desktop starting it in the background while it runs: stay as it is
    if (request.background) {
        resident_ = true;
        return;
    }
    if (request.startAtOnce) {
        StartCapture(request);
        return;
    }
    Arm();
}

// ===== THE BAR OVER THE DIMMED SCREEN =====

void UltraSnipWindow::Arm() {
    if (!window_) return;
    // A snip on show, one in flight, or the screen already dimmed: the
    // window forward, as it is
    if (armed_ || capturing_ || (recorder_ && recorder_->IsRecording()) || result_ != ResultKind::Nothing ||
        !compact_) {
        // Hidden (a resident UltraSnip whose window was closed): back at the
        // top of the screen the person is working on
        const bool hidden = !window_->IsWindowVisible();
        if (hidden && !armed_ && !capturing_) PlaceBarTopCentre();
        Show();
        if (hidden && !armed_ && !capturing_) PlaceBarTopCentre();   // once mapped, as ArmNow does
        return;
    }
    armedByKey_ = false;
    BeginArm(0);
}

// The screen is taken without the bar on it: the window goes, and once it
// has left the screen and the delay has passed, the screen is frozen
void UltraSnipWindow::BeginArm(int delaySeconds) {
    capturing_ = true;
    const bool shown = window_->IsWindowVisible();
    if (shown) window_->Hide();
    const unsigned wait = (shown ? kSettleMs : 0u) + static_cast<unsigned>(std::max(0, delaySeconds)) * 1000u;
    if (delayTimer_) app_.StopTimer(delayTimer_);
    delayTimer_ = 0;
    if (wait == 0) {
        ArmNow();
        return;
    }
    delayTimer_ = app_.StartTimer(wait, false, [this](TimerId) {
        delayTimer_ = 0;
        ArmNow();
    });
}

void UltraSnipWindow::ArmNow() {
    capturing_ = false;
    // What the bar said, for a selection that is cancelled over a snip on show
    statusBeforeArm_ = status_ ? status_->GetText() : std::string();
    statusErrorBeforeArm_ = statusError_;
    std::string error;
    if (!UltraCanvasDesktopShell::CaptureScreenImage(shot_, &error)) {
        shot_ = DesktopScreenImage();
        PlaceBarTopCentre();
        Show();
        SetStatus(TrF("The screen could not be captured: {0}", error), true);
        return;
    }
    screenBounds_ = Rect2Di(shot_.x, shot_.y, shot_.width, shot_.height);
    screenScale_ = shot_.scale > 0.0f ? shot_.scale : 1.0f;
    overlay_ = std::make_unique<UltraCanvasScreenAreaPicker>();
    overlay_->SetTitle("UltraSnip");
    overlay_->SetMagnifier(settings_.magnifierEnabled, settings_.magnifierFactor, settings_.magnifierSize);
    overlay_->onSelected = [this](const Rect2Di& area) {
        app_.PostToUIThread([this, area]() {
            overlay_.reset();
            LeaveArmed();
            pending_ = RequestFromControls();
            if (pending_.kind == SnipKind::Video) {
                const std::string reason = UltraSnipRecorder::UnavailableReason();
                if (!reason.empty()) {
                    shot_ = DesktopScreenImage();
                    Show();
                    UltraCanvasAlert::Error(TrF("A video cannot be recorded: {0}", reason), "UltraSnip", nullptr,
                                            window_.get());
                    return;
                }
                window_->Hide();   // not in the recording
            }
            settings_.Save();
            capturing_ = true;
            // The bar a start brought up is the window the snip returns to.
            // The Print Screen key's came up for this snip alone: where the
            // window was hidden, it stays away unless the settings show it
            // with the result (as after a snip from the desktop's button)
            windowWasShown_ = !armedByKey_ || shownBeforeArm_;
            if (!windowWasShown_ && !settings_.showWindowAfterSnip) window_->Hide();
            OnAreaChosen(area);
        });
    };
    overlay_->onCancelled = [this]() {
        app_.PostToUIThread([this]() { CancelArmed(); });
    };
    // A click on the dimmed screen raises it over the bar: the bar comes back
    overlay_->onReleased = [this]() {
        if (window_ && armed_) window_->RaiseAndFocus();
    };
    if (!overlay_->Open(shot_, settings_.mode, ListPickableWindows(), &error)) {
        overlay_.reset();
        shot_ = DesktopScreenImage();
        PlaceBarTopCentre();
        Show();
        SetStatus(error, true);
        return;
    }
    armed_ = true;
    // A snip on show (the Print Screen key over one): the bar alone while
    // the screen is chosen from, without that snip's actions, which would
    // leave the hint no room; LeaveArmed brings both back
    SetCompact(true);
    if (actions_) actions_->SetVisible(false);
    SetStatus(Tr("Drag an area on the screen now, or choose a delay and click Start."));
    overlay_->SetHintTop(static_cast<float>(kBarTopMargin + kBarHeight + 12));
    // The selection is above every window: so is the bar while it is up
    window_->SetAlwaysOnTop(true);
    PlaceBarTopCentre();
    Show();                // after the overlay, so the bar is raised above it
    PlaceBarTopCentre();   // again once mapped: a window manager may place a new window itself
    // The hint below the bar's content, not behind it: now, and again when
    // the window manager has framed the bar (X11 does that after the map)
    PlaceHintUnderBar();
    if (hintTimer_) app_.StopTimer(hintTimer_);
    hintTimer_ = app_.StartTimer(kSettleMs, false, [this](TimerId) {
        hintTimer_ = 0;
        // The bar above the dimmed screen once more, where the system has
        // put the selection's window over it after all - it took the
        // foreground late (a key through a hook), or a window manager mapped
        // it after the bar - and at the top centre again, framed
        if (armed_ && window_) {
            window_->SetAlwaysOnTop(true);
            if (!window_->IsWindowVisible()) window_->Show();
            window_->RaiseAndFocus();
            PlaceBarTopCentre();
        }
        PlaceHintUnderBar();
    });
}

// The bar's content begins under the title bar the system gives the window,
// so the hint goes below where the content really ends - never higher than
// under a bar without a frame
void UltraSnipWindow::PlaceHintUnderBar() {
    if (!armed_ || !overlay_ || !window_) return;
    int x = 0, y = 0;
    window_->GetContentScreenOrigin(x, y);
    // The bar's content in the units the window is placed in, the top of
    // the selection in the capture's pixels - over the capture's scale, in
    // those units too: both in logical pixels, which the hint is placed in
    const float contentTop = static_cast<float>(y) / GeometryScale(*window_);
    const float selectionTop = static_cast<float>(screenBounds_.y) / screenScale_ / GeometryScale(*window_);
    const float unframed = static_cast<float>(kBarTopMargin + kBarHeight + 12);
    const float below = contentTop - selectionTop + static_cast<float>(kBarHeight + 12);
    overlay_->SetHintTop(std::max(unframed, below));
    // Where the bar is over the selection, for the magnification glass: its
    // content, and above that up to the selection's top edge - the title
    // bar the system gave it, and the strip over it
    Rect2Di dimmed;
    int width = 0, height = 0;
    window_->GetNativeWindowSize(width, height);
    if (overlay_->GetPlacement(dimmed) && width > 0 && height > 0) {
        overlay_->SetCoveredArea(Rect2Di(x, dimmed.y, width, std::max(0, y + height - dimmed.y)));
        // ... and the hint centred under it, on the bar's monitor: centred
        // on the whole desktop it lay across the seam of two monitors
        overlay_->SetHintCentre(x + width / 2);
    }
}

void UltraSnipWindow::Disarm() {
    if (!armed_) return;
    if (overlay_) overlay_->Close();
    overlay_.reset();
    shot_ = DesktopScreenImage();
    LeaveArmed();
}

void UltraSnipWindow::CancelArmed() {
    if (!armed_) return;
    Disarm();
    // The key's bar goes with the selection where the window was hidden
    // before; a start's bar stays
    if (armedByKey_ && !shownBeforeArm_) window_->Hide();
    else Show();
}

void UltraSnipWindow::LeaveArmed() {
    if (!armed_) return;
    armed_ = false;
    if (hintTimer_) app_.StopTimer(hintTimer_);
    hintTimer_ = 0;
    if (window_) window_->SetAlwaysOnTop(false);
    UpdateActions();
    if (result_ != ResultKind::Nothing) {
        // The snip that was on show, and what was said about it
        SetStatus(statusBeforeArm_, statusErrorBeforeArm_);
        SetCompact(false);
    } else {
        SetStatus(Tr("Click Start, or press Ctrl+N, to take a snip."));
    }
}

// Centred across the screen the mouse pointer is on, at its top - the
// primary one (the first one without a primary) where the platform does not
// say where the pointer is: in the units of ListScreens, which
// SetWindowPosition takes (pixels on X11 and Windows, points on macOS).
// While the screen is dimmed the bar belongs over the dimmed picture: of
// the screens the selection covers only - macOS captures one display, the
// one the pointer was on, and a bar on the display beside it would stand
// apart from what it chooses from (the pointer may have moved on since).
// Where no screens are listed, the screen the window is on.
void UltraSnipWindow::PlaceBarTopCentre() {
    if (!window_) return;
    int screenX = 0, screenY = 0, screenWidth = 0, screenHeight = 0;
    std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
    Rect2Di dimmed;
    if (armed_ && overlay_ && overlay_->GetPlacement(dimmed)) {
        std::vector<DesktopScreenInfo> covered;
        for (const DesktopScreenInfo& s : screens) {
            if (s.x < dimmed.x + dimmed.width && dimmed.x < s.x + s.width && s.y < dimmed.y + dimmed.height &&
                dimmed.y < s.y + s.height) {
                covered.push_back(s);
            }
        }
        if (!covered.empty()) screens = std::move(covered);
    }
    if (screens.empty()) {
        window_->GetScreenBounds(screenX, screenY, screenWidth, screenHeight);
        if (screenWidth <= 0) return;
    } else {
        DesktopScreenInfo screen = screens.front();
        for (const DesktopScreenInfo& s : screens) {
            if (s.primary) {
                screen = s;
                break;
            }
        }
        int px = 0, py = 0;
        if (UltraCanvasDesktopShell::GetPointerPosition(px, py)) {
            for (const DesktopScreenInfo& s : screens) {
                if (px >= s.x && px < s.x + s.width && py >= s.y && py < s.y + s.height) {
                    screen = s;
                    break;
                }
            }
        }
        screenX = screen.x;
        screenY = screen.y;
        screenWidth = screen.width;
    }
    int w = 0, h = 0;
    window_->GetNativeWindowSize(w, h);
    const int x = screenX + std::max(0, (screenWidth - w) / 2);
    const int y = screenY + static_cast<int>(std::lround(kBarTopMargin * GeometryScale(*window_)));
    window_->SetWindowPosition(x, y);
}

std::vector<SnipWindowBounds> UltraSnipWindow::ListPickableWindows() const {
    return ScreenArea::ListPickableWindows();
}

// ===== THE CAPTURE =====

void UltraSnipWindow::StartCapture(const SnipRequest& request) {
    if (!window_) return;
    Disarm();   // taken afresh, after the delay
    if (capturing_ || (recorder_ && recorder_->IsRecording())) return;
    if (request.kind == SnipKind::Video) {
        const std::string reason = UltraSnipRecorder::UnavailableReason();
        if (!reason.empty()) {
            Show();
            UltraCanvasAlert::Error(TrF("A video cannot be recorded: {0}", reason), "UltraSnip", nullptr, window_.get());
            return;
        }
    }
    pending_ = request;
    settings_.mode = request.mode;
    settings_.kind = request.kind;
    settings_.delaySeconds = request.delaySeconds;
    ApplySettingsToControls();
    settings_.Save();
    capturing_ = true;
    windowWasShown_ = window_->IsWindowVisible();
    if (windowWasShown_) window_->Hide();
    const unsigned wait = kSettleMs + static_cast<unsigned>(std::max(0, request.delaySeconds)) * 1000u;
    if (delayTimer_) app_.StopTimer(delayTimer_);
    delayTimer_ = app_.StartTimer(wait, false, [this](TimerId) {
        delayTimer_ = 0;
        TakeScreen();
    });
}

void UltraSnipWindow::TakeScreen() {
    std::string error;
    if (!UltraCanvasDesktopShell::CaptureScreenImage(shot_, &error)) {
        Fail(TrF("The screen could not be captured: {0}", error));
        return;
    }
    screenBounds_ = Rect2Di(shot_.x, shot_.y, shot_.width, shot_.height);
    screenScale_ = shot_.scale > 0.0f ? shot_.scale : 1.0f;
    if (pending_.mode == SnipMode::FullScreen) {
        // One monitor (or a Mac, which captures the pointer's display
        // alone): all of it at once; more: which one
        const std::vector<SnipScreen> screens = ScreensInShot(UltraCanvasDesktopShell::ListScreens(), screenBounds_, screenScale_);
        if (screens.size() < 2) {
            OnAreaChosen(screenBounds_);
            return;
        }
        OpenScreenChooser(screens);
        return;
    }
    std::vector<SnipWindowBounds> windows;
    if (pending_.mode == SnipMode::Window) windows = ListPickableWindows();
    overlay_ = std::make_unique<UltraCanvasScreenAreaPicker>();
    overlay_->SetTitle("UltraSnip");
    overlay_->SetMagnifier(settings_.magnifierEnabled, settings_.magnifierFactor, settings_.magnifierSize);
    overlay_->onSelected = [this](const Rect2Di& area) {
        app_.PostToUIThread([this, area]() {
            overlay_.reset();
            OnAreaChosen(area);
        });
    };
    overlay_->onCancelled = [this]() {
        app_.PostToUIThread([this]() {
            overlay_.reset();
            OnCaptureCancelled();
        });
    };
    if (!overlay_->Open(shot_, pending_.mode, windows, &error)) {
        overlay_.reset();
        Fail(error);
    }
}

// The frozen screen goes up dimmed, as for a rectangle - it is what the
// panels choose from - and the chooser over it. A panel takes its monitor,
// All (or Enter, held for the dimmed screen) the whole capture; a drag on
// the dimmed screen an area of it; Escape gives up.
void UltraSnipWindow::OpenScreenChooser(const std::vector<SnipScreen>& screens) {
    std::string error;
    overlay_ = std::make_unique<UltraCanvasScreenAreaPicker>();
    overlay_->SetTitle("UltraSnip");
    overlay_->SetMagnifier(settings_.magnifierEnabled, settings_.magnifierFactor, settings_.magnifierSize);
    overlay_->onSelected = [this](const Rect2Di& area) {
        app_.PostToUIThread([this, area]() {
            if (!overlay_) return;   // the chooser answered first
            overlay_.reset();
            CloseScreenChooser();
            OnAreaChosen(area);
        });
    };
    overlay_->onCancelled = [this]() {
        app_.PostToUIThread([this]() {
            if (!overlay_) return;   // the chooser answered first (Escape reaches both)
            overlay_.reset();
            CloseScreenChooser();
            OnCaptureCancelled();
        });
    };
    // A click on the dimmed screen raises it over the chooser: the chooser comes back
    overlay_->onReleased = [this]() {
        if (screenChooser_) screenChooser_->Raise();
    };
    // Each monitor's number large in its middle, as on the panels
    std::vector<ScreenAreaMark> marks;
    for (const SnipScreen& screen : screens) marks.push_back({screen.pixels, std::to_string(screen.number)});
    overlay_->SetScreenMarks(marks);
    if (!overlay_->Open(shot_, SnipMode::Rectangle, {}, &error)) {
        // Without the dimmed screen the panels are still a choice
        overlay_.reset();
    }
    screenChooser_ = std::make_unique<UltraSnipScreenChooser>();
    screenChooser_->onChosen = [this](const Rect2Di& area) {
        app_.PostToUIThread([this, area]() {
            if (!screenChooser_) return;   // the dimmed screen answered first
            screenChooser_.reset();
            if (overlay_) overlay_->Close();   // closed without a word: no onCancelled
            overlay_.reset();
            OnAreaChosen(area);
        });
    };
    screenChooser_->onCancelled = [this]() {
        app_.PostToUIThread([this]() {
            if (!screenChooser_) return;
            screenChooser_.reset();
            if (overlay_) overlay_->Close();
            overlay_.reset();
            OnCaptureCancelled();
        });
    };
    if (!screenChooser_->Open(shot_, screens)) {
        // No chooser: the dimmed screen alone, where Enter takes everything
        screenChooser_.reset();
        if (!overlay_) OnAreaChosen(screenBounds_);
    }
}

void UltraSnipWindow::CloseScreenChooser() {
    if (!screenChooser_) return;
    screenChooser_->onChosen = nullptr;
    screenChooser_->onCancelled = nullptr;
    screenChooser_->Close();
    screenChooser_.reset();
}

void UltraSnipWindow::OnCaptureCancelled() {
    shot_ = DesktopScreenImage();
    capturing_ = false;
    ShowWindowAgain();
    SetStatus(Tr("Cancelled."));
}

void UltraSnipWindow::OnAreaChosen(const Rect2Di& area) {
    if (pending_.kind == SnipKind::Video) {
        BeginRecording(area);
        return;
    }
    FinishPicture(area);
}

void UltraSnipWindow::FinishPicture(const Rect2Di& area) {
    ClipboardDib::RgbaImage image;
    Rect2Di taken;
    const bool cropped = CropToRgba(shot_, area, image, &taken);
    shot_ = DesktopScreenImage();
    capturing_ = false;
    if (!cropped) {
        Fail(Tr("The chosen area lies outside the screen picture."));
        return;
    }
    std::vector<uint8_t> png;
    if (!ClipboardDib::EncodePng(image, png)) {
        Fail(Tr("The picture could not be encoded as PNG."));
        return;
    }
    result_ = ResultKind::Picture;
    resultImage_ = std::move(image);
    resultPng_ = std::move(png);
    resultPath_.clear();
    ShowPicture();

    const std::string dot = "  \xC2\xB7  ";
    std::string status = TrF("{0} \xC3\x97 {1} px", resultImage_.width, resultImage_.height);
    bool error = false;
    if (settings_.autoSave) {
        const std::string path = settings_.NewPicturePath();
        std::string reason;
        if (SavePictureTo(path, reason)) {
            status += dot + Tr("saved");
            if (!reason.empty()) status += " (" + reason + ")";
        } else {
            status += dot + TrF("not saved: {0}", reason);
            error = true;
        }
    }
    if (settings_.autoCopy) {
        if (CopyPictureToClipboard()) status += dot + Tr("copied");
        else {
            status += dot + Tr("not copied");
            error = true;
        }
    }
    SetStatus(status, error);
    if (settings_.showWindowAfterSnip || windowWasShown_ || error) ShowWindowAgain();
}

void UltraSnipWindow::BeginRecording(const Rect2Di& area) {
    shot_ = DesktopScreenImage();
    // The overlay is still leaving the screen: give it a moment, or its
    // dimmed picture is the first frame
    if (delayTimer_) app_.StopTimer(delayTimer_);
    delayTimer_ = app_.StartTimer(kSettleMs, false, [this, area](TimerId) {
        delayTimer_ = 0;
        recorder_ = std::make_unique<UltraSnipRecorder>();
        recorder_->onFailed = [this](const std::string& reason) {
            app_.PostToUIThread([this, reason]() { OnRecordingFailed(reason); });
        };
        std::string error;
        const std::string path = settings_.NewRecordingPath();
        UltraSnipRecorder::Options options;
        options.frameRate = settings_.frameRate;
        options.pointer = settings_.recordPointer;
        options.computerSound = settings_.recordComputerSound && UltraSnipSound::CanRecordComputer();
        options.microphone = settings_.recordMicrophone;
        if (!recorder_->Start(area, path, options, &error)) {
            recorder_.reset();
            capturing_ = false;
            Fail(error);
            return;
        }
        recordingBar_ = std::make_unique<UltraSnipRecordingBar>();
        recordingBar_->onPause = [this]() { if (recorder_) recorder_->Pause(); TickRecording(); };
        recordingBar_->onResume = [this]() { if (recorder_) recorder_->Resume(); TickRecording(); };
        recordingBar_->onStop = [this]() { app_.PostToUIThread([this]() { StopRecording(); }); };
        if (!recordingBar_->Open(area, screenBounds_, screenScale_)) {
            // Without the bar there is no way to stop: do not record blind
            recorder_->Stop();
            recorder_.reset();
            recordingBar_.reset();
            capturing_ = false;
            Fail(Tr("The recording bar could not be opened."));
            return;
        }
        recordingTimer_ = app_.StartTimer(kRecordingTickMs, true, [this](TimerId) { TickRecording(); });
        TickRecording();
    });
}

void UltraSnipWindow::TickRecording() {
    if (!recorder_ || !recordingBar_) return;
    recordingBar_->SetElapsed(recorder_->ElapsedSeconds(), recorder_->IsPaused());
}

void UltraSnipWindow::OnRecordingFailed(const std::string& reason) {
    if (!recorder_) return;
    StopRecording();
    SetStatus(reason, true);
    UltraCanvasAlert::Error(reason, "UltraSnip", nullptr, window_.get());
}

void UltraSnipWindow::StopRecording() {
    if (recordingTimer_) {
        app_.StopTimer(recordingTimer_);
        recordingTimer_ = 0;
    }
    recordingBar_.reset();
    if (!recorder_) {
        capturing_ = false;
        return;
    }
    std::string error;
    const bool complete = recorder_->Stop(&error);
    const std::string path = recorder_->Path();
    const double seconds = recorder_->ElapsedSeconds();
    const int64_t frames = recorder_->FrameCount();
    const std::string soundNote = recorder_->SoundNote();
    recorder_.reset();
    capturing_ = false;
    if (frames == 0) {
        std::error_code ec;
        std::filesystem::remove(PathFromUtf8(path), ec);
        ShowNothing(Tr("Nothing was recorded."));
        SetStatus(complete ? Tr("The recording was empty.") : error, !complete);
        ShowWindowAgain();
        return;
    }
    result_ = ResultKind::Video;
    resultImage_ = ClipboardDib::RgbaImage();
    resultPng_.clear();
    resultPath_ = path;
    ShowVideo(path);
    SetStatus(TrF("{0} recorded", FormatElapsed(seconds)) + "  \xC2\xB7  " + Tr("saved") +
                  (soundNote.empty() ? "" : "  \xC2\xB7  " + soundNote) + (complete ? "" : "  \xC2\xB7  " + error),
              !complete);
    if (settings_.showWindowAfterSnip || windowWasShown_ || !complete) ShowWindowAgain();
}

void UltraSnipWindow::ShowWindowAgain() {
    if (!window_) return;
    window_->Show();
    window_->RaiseAndFocus();
}

void UltraSnipWindow::Fail(const std::string& message) {
    shot_ = DesktopScreenImage();
    capturing_ = false;
    ShowWindowAgain();
    SetStatus(message, true);
    UltraCanvasAlert::Error(message, "UltraSnip", nullptr, window_.get());
}

// ===== THE RESULT =====

void UltraSnipWindow::ShowNothing(const std::string& message) {
    if (viewer_) {
        viewer_->CloseFile();
        viewer_->SetVisible(false);
    }
    if (picture_) picture_->SetVisible(false);
    result_ = ResultKind::Nothing;
    resultImage_ = ClipboardDib::RgbaImage();
    resultPng_.clear();
    resultPath_.clear();
    SetCompact(true);
    SetStatus(message);
    UpdateActions();
}

void UltraSnipWindow::ShowPicture() {
    if (viewer_) {
        viewer_->CloseFile();
        viewer_->SetVisible(false);
    }
    if (picture_) {
        // Straight from the pixels; the PNG is for the clipboard and the file
        picture_->SetImage(UCImage::FromRgba(resultImage_.pixels.data(), resultImage_.width, resultImage_.height));
        picture_->SetVisible(true);
    }
    SetCompact(false);
    UpdateActions();
}

void UltraSnipWindow::ShowVideo(const std::string& path) {
    if (picture_) picture_->SetVisible(false);
    if (viewer_) {
        viewer_->SetVisible(true);
        viewer_->OpenFile(path);
    }
    SetCompact(false);
    UpdateActions();
}

void UltraSnipWindow::UpdateActions() {
    const bool any = result_ != ResultKind::Nothing;
    const bool picture = result_ == ResultKind::Picture;
    if (actions_) actions_->SetVisible(any);
    if (saveButton_) saveButton_->SetDisabled(!any);
    if (copyButton_) copyButton_->SetDisabled(!picture);
    if (folderButton_) folderButton_->SetDisabled(resultPath_.empty());
    if (paintButton_) paintButton_->SetDisabled(!picture || resultPath_.empty());
}

void UltraSnipWindow::SetStatus(const std::string& text, bool error) {
    if (!status_) return;
    status_->SetText(text);
    statusError_ = error;
    status_->SetTextColor(error ? ErrorColor() : StatusColor());
    // The whole path in the tooltip; the line names the file only
    status_->SetTooltip(resultPath_.empty() ? std::string() : resultPath_);
}

// The colours set by hand, from the theme now in force: the bar, its rule,
// the snip's ground, the status line and the kit's buttons (the segmented
// choices and the media viewer follow the theme by themselves).
void UltraSnipWindow::ApplyLook() {
    if (!window_) return;
    window_->SetBackgroundColor(CanvasColor());
    if (bar_) bar_->SetBackgroundColor(ChromeColor());
    if (actionsRule_) actionsRule_->SetBackgroundColor(LineColor());
    if (content_) {
        content_->SetBackgroundColor(CanvasColor());
        content_->SetBorderTop(1, LineColor());
    }
    if (picture_) picture_->SetCanvasColor(CanvasColor());   // the ground around a picture shown whole
    if (status_) status_->SetTextColor(statusError_ ? ErrorColor() : StatusColor());
    for (const auto& button : {startButton_, saveButton_, copyButton_, folderButton_, paintButton_, settingsButton_}) {
        if (!button) continue;
        // every state named: the kit's two-colour form lightens the disabled
        // face, a light grey block on a dark bar
        const ThemeRoles& r = Roles();
        button->SetColors(r.raised, r.hover, r.pressed, r.panel);
        button->SetTextColors(r.ink, r.ink, r.ink, r.inkFaint);
        button->SetBorder(1.0f, SettingsPageKit::Rule());
    }
    window_->RequestRedraw();
}

bool UltraSnipWindow::CopyPictureToClipboard() {
    if (result_ != ResultKind::Picture || resultPng_.empty()) return false;
    UltraCanvasClipboard* clipboard = GetClipboard();
    if (!clipboard) {
        SetStatus(Tr("The clipboard is not available."), true);
        return false;
    }
    if (!clipboard->SetImage(resultPng_, "image/png")) {
        SetStatus(Tr("The picture could not be put on the clipboard."), true);
        return false;
    }
    return true;
}

// A PNG is written as the bytes already encoded; any other type goes through
// the framework's image writer with the type's own settings (the Save
// dialog's Settings, shared with the other applications). A type this build
// cannot write falls back to PNG beside it, and says so.
bool UltraSnipWindow::SavePictureTo(const std::string& path, std::string& error) {
    if (result_ != ResultKind::Picture || resultPng_.empty()) {
        error = Tr("There is no picture to save.");
        return false;
    }
    std::string target = path;
    const std::string type = LowerExtension(path);
    if (type == "png") {
        if (!WriteFileBytes(target, resultPng_, error)) return false;
    } else {
        UCImageSave::ImageExportOptions options;
        if (!UltraCanvasFileLoader::CanSaveImage(type) || !UltraCanvasFileLoader::GetImageExportOptions(target, options)) {
            target = SnipFilePath(path, "", "png");
            if (!WriteFileBytes(target, resultPng_, error)) return false;
            error = TrF("this build cannot write .{0}, saved as PNG", type);
        } else {
            const std::shared_ptr<UCImage> picture =
                UCImage::FromRgba(resultImage_.pixels.data(), resultImage_.width, resultImage_.height);
            if (!picture) {
                error = Tr("The picture could not be prepared.");
                return false;
            }
            std::error_code ec;
            const std::filesystem::path folder = PathFromUtf8(target).parent_path();
            if (!folder.empty()) std::filesystem::create_directories(folder, ec);
            error = picture->Save(target, options);
            if (!error.empty()) return false;
        }
    }
    resultPath_ = target;
    UpdateActions();
    return true;
}

void UltraSnipWindow::SaveAs() {
    if (result_ == ResultKind::Nothing || !window_) return;
    FileDialogOptions opts;
    opts.SetParentWindow(window_.get()).SetInitialDirectory(settings_.saveFolder);
    if (result_ == ResultKind::Video) {
        const std::string type = LowerExtension(resultPath_);
        opts.SetTitle(Tr("Save the recording as"))
            .SetDefaultFileName(FileName(resultPath_))
            .SetDefaultExtension(type)
            .AddFilter(type == "webm" ? Tr("WebM video") : type == "mkv" ? Tr("Matroska video") : Tr("MP4 video"), type);
        const std::string source = resultPath_;
        UltraCanvasFileLoader::SaveFileDialog(opts, [this, source](DialogResult result, const std::string& path) {
            if (result != DialogResult::OK || path.empty()) return;
            std::string error;
            if (!CopyFileTo(source, path, error)) {
                UltraCanvasAlert::Error(TrF("Could not save {0}", path) + "\n" + error, Tr("Save as"), nullptr, window_.get());
                return;
            }
            settings_.saveFolder = ParentFolder(path);
            settings_.Save();
            SetStatus(TrF("Saved as {0}", FileName(path)));
        });
        return;
    }
    const std::string defaultType = UltraCanvasFileLoader::CanSaveImage(settings_.pictureFormat) ? settings_.pictureFormat : "png";
    opts.SetTitle(Tr("Save the picture as"))
        .SetDefaultFileName(resultPath_.empty() ? FileName(settings_.NewPicturePath()) : FileName(resultPath_))
        .SetDefaultExtension(defaultType)
        .SetImageSize(resultImage_.width, resultImage_.height)
        .SetPicturePixels(UltraCanvasFileLoader::PicturePixels(UCImage::LoadFromMemory(resultPng_)));
    UltraCanvasFileLoader::AddImageSaveTypes(opts);
    UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult result, const std::string& path,
                                                      const FileSaveImageSize& size) {
        if (result != DialogResult::OK || path.empty()) return;
        std::string error;
        const std::string type = LowerExtension(path);
        if (size.IsOriginal() && type == "png") {
            WriteFileBytes(path, resultPng_, error);
        } else {
            // Another type or size: the framework's image writer, with the
            // type's own settings (the Save dialog's Settings edits them)
            UCImageSave::ImageExportOptions options;
            const std::shared_ptr<UCImage> picture = UCImage::LoadFromMemory(resultPng_);
            if (!picture) error = Tr("The picture could not be read.");
            else if (!UltraCanvasFileLoader::GetImageExportOptions(path, size, options))
                error = TrF("This build cannot write .{0} pictures.", type);
            else error = picture->Save(path, options);
        }
        if (!error.empty()) {
            UltraCanvasAlert::Error(TrF("Could not save {0}", path) + "\n" + error, Tr("Save as"), nullptr, window_.get());
            return;
        }
        resultPath_ = path;
        settings_.saveFolder = ParentFolder(path);
        settings_.Save();
        UpdateActions();
        SetStatus(TrF("Saved as {0}", FileName(path)));
    });
}

void UltraSnipWindow::OpenFolder() {
    if (resultPath_.empty()) return;
    const std::string folder = ParentFolder(resultPath_);
    if (folder.empty()) return;
    std::string error;
    if (!FileAssociations::OpenWithDefaultApplication({folder}, error))
        UltraCanvasAlert::Error(TrF("The folder could not be opened: {0}", error), "UltraSnip", nullptr, window_.get());
}

void UltraSnipWindow::EditInPaint() {
    if (result_ != ResultKind::Picture) return;
    if (resultPath_.empty()) {
        std::string error;
        if (!SavePictureTo(settings_.NewPicturePath(), error)) {
            UltraCanvasAlert::Error(TrF("The picture could not be saved for UltraPaint: {0}", error), "UltraSnip", nullptr,
                                    window_.get());
            return;
        }
    }
    std::string error;
    if (!UltraCanvasDesktopShell::LaunchProgram("UltraPaint", {resultPath_}, &error))
        UltraCanvasAlert::Error(TrF("UltraPaint could not be started: {0}", error), "UltraSnip", nullptr, window_.get());
}

bool UltraSnipWindow::OnKey(const UCEvent& event) {
    if (event.type != UCEventType::KeyDown) return false;
    if (armed_ && event.virtualKey == UCKeys::Escape) {
        CancelArmed();
        return true;
    }
    if (event.ctrl && event.virtualKey == UCKeys::N) {
        StartCapture(RequestFromControls());
        return true;
    }
    if (event.ctrl && event.virtualKey == UCKeys::S) {
        SaveAs();
        return true;
    }
    if (event.ctrl && event.virtualKey == UCKeys::C && result_ == ResultKind::Picture) {
        if (CopyPictureToClipboard()) SetStatus(Tr("Copied to the clipboard."));
        return true;
    }
    return false;
}

} // namespace UltraSnip

// Apps/UltraSnip/ui/UltraSnipRecordingBar.cpp
// See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraSnipRecordingBar.h"

#include "UltraSnipCapture.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <string>

using namespace UltraCanvas;

namespace UltraSnip {

namespace {
constexpr int kBarWidth = 280;
constexpr int kBarHeight = 44;
constexpr int kGap = 12;
constexpr int kPauseWidth = 76;
constexpr int kStopWidth = 64;
constexpr int kSoundWidth = 34;
constexpr int kItemGap = 8;
const Color kBarBackground(28, 28, 30, 255);
const Color kRecording(230, 60, 60, 255);
const Color kPausedMark(180, 180, 180, 255);
const Color kText(245, 245, 245, 255);
} // namespace

UltraSnipRecordingBar::UltraSnipRecordingBar() = default;

UltraSnipRecordingBar::~UltraSnipRecordingBar() { Close(); }

bool UltraSnipRecordingBar::Open(const Rect2Di& area, const Rect2Di& screen, float pixelsPerUnit) {
    Close();
    WindowConfig config;
    config.title = Tr("Recording");
    config.type = WindowType::Notification;
    config.width = kBarWidth;
    config.height = kBarHeight;
    config.resizable = false;
    config.minimizable = false;
    config.maximizable = false;
    config.minWidth = kBarWidth;
    config.minHeight = kBarHeight;
    config.backgroundColor = kBarBackground;
    config.alwaysOnTop = true;
    window_ = CreateWindow(config);
    if (!window_) return false;
    window_->SetBackgroundColor(kBarBackground);

    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexRow().SetFlexGap(kItemGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    window->SetPadding(6, 12, 6, 12);

    mark_ = CreateLabel("snip.bar.mark", "\xE2\x97\x8F");       // ●
    mark_->SetFontSize(16);
    mark_->SetTextColor(kRecording);
    mark_->SetTooltip(Tr("Recording"));
    mark_->layoutItem.SetFlexShrink(0);
    window->AddChild(mark_);

    time_ = CreateLabel("snip.bar.time", "0:00");
    time_->SetFontSize(15);
    time_->SetTextColor(kText);
    time_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    window->AddChild(time_);

    if (offersComputer_) window->AddChild(computer_ = MakeSoundButton(Sound::Computer));
    if (offersMicrophone_) window->AddChild(microphone_ = MakeSoundButton(Sound::Microphone));

    pause_ = CreateButton("snip.bar.pause", 0, 0, kPauseWidth, 30, Tr("Pause"));
    pause_->SetTooltip(Tr("Pause the recording; Resume goes on where it stopped"));
    pause_->onClick = [this]() {
        if (paused_) { if (onResume) onResume(); }
        else if (onPause) onPause();
    };
    window->AddChild(pause_);

    stop_ = CreateButton("snip.bar.stop", 0, 0, kStopWidth, 30, Tr("Stop"));
    stop_->SetTooltip(Tr("Finish the recording"));
    stop_->onClick = [this]() { if (onStop) onStop(); };
    window->AddChild(stop_);

    // As wide as the bar is at its widest in this language - an hour's time
    // with "paused", the longer of Pause and Resume - and placed with that
    // width: at 280 px the time lost "paused" even in English, and German
    // kept only "1:02:...".
    const int barWidth = BarWidth();
    window_->SetWindowSize(barWidth, kBarHeight);
    // Everything in the units SetWindowPosition takes. The bar's size: its
    // logical size times what a window's native size is to its logical one
    // (the device scale on X11 and Windows, 1 on macOS, where a window is
    // placed in points). The area and the screen: the capture's pixels over
    // the capture's scale (1 on X11 and Windows).
    int nativeWidth = 0, nativeHeight = 0, logicalWidth = 0, logicalHeight = 0;
    window_->GetNativeWindowSize(nativeWidth, nativeHeight);
    window_->GetWindowSize(logicalWidth, logicalHeight);
    const float perLogical = nativeWidth > 0 && logicalWidth > 0
                                 ? static_cast<float>(nativeWidth) / static_cast<float>(logicalWidth)
                                 : 1.0f;
    auto native = [perLogical](int logical) { return static_cast<int>(std::lround(logical * perLogical)); };
    const Rect2Di at = PlaceBarOutside(ToWindowUnits(area, pixelsPerUnit), ToWindowUnits(screen, pixelsPerUnit),
                                       native(barWidth), native(kBarHeight), native(kGap));
    window_->SetWindowPosition(at.x, at.y);

    paused_ = false;
    window_->onWindowClosed = [this]() { Forget(); };
    window_->Show();
    return true;
}

// On: the symbol; off: the same one struck out, so the two are told apart
// without their colour
std::shared_ptr<UltraCanvasButton> UltraSnipRecordingBar::MakeSoundButton(Sound sound) {
    const bool microphone = sound == Sound::Microphone;
    auto button = CreateButton(microphone ? "snip.bar.microphone" : "snip.bar.computer", 0, 0, kSoundWidth, 30, "");
    button->SetIconSize(18, 18);
    button->SetIconSpacing(0);
    button->SetUseIconAsMask(true);
    button->layoutItem.SetFlexShrink(0);
    button->onClick = [this, sound]() {
        // A hint still waiting to be shown would say what was true before
        UltraCanvasTooltipManager::HideTooltipImmediately();
        if (onSound) onSound(sound, !(sound == Sound::Microphone ? microphoneOn_ : computerOn_));
    };
    return button;
}

void UltraSnipRecordingBar::ShowSoundState(Sound sound) {
    const bool microphone = sound == Sound::Microphone;
    const bool on = microphone ? microphoneOn_ : computerOn_;
    UltraCanvasButton* button = (microphone ? microphone_ : computer_).get();
    if (!button) return;
    const char* icon = microphone ? (on ? "desktop/mic.svg" : "desktop/mic-off.svg")
                                  : (on ? "volume-2.svg" : "volume-x.svg");
    button->SetIcon(SettingsPageKit::IconPath(icon));
    button->SetTooltip(microphone ? (on ? Tr("The microphone is recorded. Click to switch it off.")
                                        : Tr("The microphone is not recorded. Click to switch it on."))
                                  : (on ? Tr("The computer's sound is recorded. Click to switch it off.")
                                        : Tr("The computer's sound is not recorded. Click to switch it on.")));
}

void UltraSnipRecordingBar::SetSound(bool computer, bool microphone) {
    computerOn_ = computer;
    microphoneOn_ = microphone;
    ShowSoundState(Sound::Computer);
    ShowSoundState(Sound::Microphone);
}

void UltraSnipRecordingBar::ShowSoundProblem(Sound sound, const std::string& reason) {
    UltraCanvasButton* button = (sound == Sound::Microphone ? microphone_ : computer_).get();
    if (!window_ || !button) return;
    const Rect2Df at = button->GetBoundsInWindow();
    UltraCanvasTooltipManager::UpdateAndShowTooltipImmediately(
        window_.get(), reason, Point2Di(static_cast<int>(at.x + at.width / 2), static_cast<int>(at.y + at.height / 2)));
}

int UltraSnipRecordingBar::BarWidth() const {
    IRenderContext* rc = window_ ? window_->GetRenderContext() : nullptr;
    if (!rc || !mark_ || !time_ || !pause_ || !stop_) return kBarWidth;
    // A button's width for the longest of its texts, padding and border
    // included, and never less than it was made with.
    auto buttonWidth = [rc](UltraCanvasButton& button, int least, std::initializer_list<std::string> texts) {
        const ButtonStyle& style = button.GetStyle();
        rc->PushState();
        rc->SetFontFace(style.fontFamily, style.fontWeight, FontSlant::Normal);
        rc->SetFontSize(style.fontSize);
        int text = 0;
        for (const std::string& t : texts) text = std::max(text, rc->GetTextLineWidth(t));
        rc->PopState();
        const float needed = text + button.GetTotalPaddingHorizontal() + button.GetTotalBorderHorizontal() + 1.0f;
        return std::max(least, static_cast<int>(std::ceil(needed)));
    };
    const std::string shown = time_->GetText();
    time_->SetText(FormatElapsed(9 * 3600 + 59 * 60 + 59) + "  " + Tr("paused"));
    const float timeWidth = time_->GetNaturalTextWidth() + time_->GetTotalPaddingHorizontal();
    time_->SetText(shown);
    const float markWidth = mark_->GetNaturalTextWidth() + mark_->GetTotalPaddingHorizontal();
    const float padding = window_->GetTotalPaddingHorizontal();
    const int soundButtons = (computer_ ? 1 : 0) + (microphone_ ? 1 : 0);
    const float gaps = (3 + soundButtons) * static_cast<float>(kItemGap);
    const float needed = padding + gaps + markWidth + timeWidth + static_cast<float>(soundButtons * kSoundWidth) +
                         buttonWidth(*pause_, kPauseWidth, {Tr("Pause"), Tr("Resume")}) +
                         buttonWidth(*stop_, kStopWidth, {Tr("Stop")});
    return std::max(kBarWidth, static_cast<int>(std::ceil(needed)) + 2);
}

void UltraSnipRecordingBar::SetElapsed(double seconds, bool paused) {
    if (!window_) return;
    if (time_) time_->SetText(FormatElapsed(seconds) + (paused ? "  " + Tr("paused") : std::string()));
    if (paused != paused_) {
        paused_ = paused;
        if (pause_) pause_->SetText(paused ? Tr("Resume") : Tr("Pause"));
        if (mark_) mark_->SetTextColor(paused ? kPausedMark : kRecording);
    }
}

void UltraSnipRecordingBar::Close() {
    if (!window_) return;
    window_->onWindowClosed = nullptr;
    window_->Close();
    Forget();
}

void UltraSnipRecordingBar::Forget() {
    window_.reset();
    mark_.reset();
    time_.reset();
    computer_.reset();
    microphone_.reset();
    pause_.reset();
    stop_.reset();
}

} // namespace UltraSnip

// core/UltraCanvasAudioPlayerElement.cpp
// Composite UI control wrapping UltraCanvasAudioPlayer, built from child widgets
// (icon buttons, sliders, label) arranged by a flex row layout.
// Author: UltraCanvas Framework

#include "UltraCanvasAudioPlayerElement.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasApplication.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <cstdio>

namespace UltraCanvas {

namespace {
    constexpr int kPadding = 8;
    constexpr int kGap = 8;
    constexpr int kTimeWidth = 90;     // "00:00 / 00:00"
    constexpr int kVolumeWidth = 90;
    constexpr int kVolumeMinWidth = 48; // volume bar may shrink down to this
    constexpr int kMinSeekWidth = 60;  // below this a seek bar isn't usable
    constexpr int kCtrlHeight = 20;    // height of sliders/label inside the row
    constexpr int kIconSize = 18;      // transport icon size inside the buttons
    // The program that installs a missing decoder (Apps/UltraDrivers).
    constexpr const char* kInstaller = "UltraDrivers";
    constexpr int kInstallWidth = 100;
    constexpr int kInstallHeight = 28;
}

UltraCanvasAudioPlayerElement::UltraCanvasAudioPlayerElement(
        const std::string& identifier, long x, long y, long w, long h)
    : UltraCanvasContainer(identifier, static_cast<float>(x), static_cast<float>(y),
                           static_cast<float>(w), static_cast<float>(h)) {
    player = std::make_shared<UltraCanvasAudioPlayer>();

    // Fixed-height bar: never show scrollbars.
    ContainerStyle cs;
    cs.autoShowScrollbars = false;
    cs.forceShowVerticalScrollbar = false;
    cs.forceShowHorizontalScrollbar = false;
    SetContainerStyle(cs);

    // Horizontal flex row with all children vertically centred — this is what
    // makes the time label and controls line up without hand-tuned offsets.
    SetPadding(static_cast<float>(kPadding));
    layout.SetFlexRow().SetFlexGap(static_cast<float>(kGap))
          .SetFlexAlignItems(CSSLayout::AlignItems::Center)
          .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);

    BuildChildren();
    HookPlayerCallbacks();
    ApplyStyleToChildren();
    UpdatePlayIcon();
    UpdateMuteIcon();
    SyncTimeAndSeek();
    ApplyThemeIfFollowing();
}

void UltraCanvasAudioPlayerElement::ApplyTheme(const UltraCanvasTheme& theme) {
    UltraCanvasContainer::ApplyTheme(theme);
    SetStyle(AudioPlayerStyle::FromTheme(theme, style));
}

UltraCanvasAudioPlayerElement::~UltraCanvasAudioPlayerElement() {
    uiAlive->store(false);   // cancel queued cross-thread UI tasks
    // The player can outlive this element via GetPlayer() — disconnect the
    // callbacks that capture `this`.
    player->onPlaybackStateChanged = nullptr;
    player->onPositionChanged = nullptr;
    player->onEnded = nullptr;
    StopPosTimer();
}

void UltraCanvasAudioPlayerElement::BuildChildren() {
    const int btn = style.buttonSize;
    auto fixed = [](const std::shared_ptr<UltraCanvasUIElement>& e) {
        e->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                     .SetAlignSelf(CSSLayout::AlignSelf::Center);
    };

    // ----- Play / Pause -----
    playButton = MakeAudioIconButton(GetIdentifier() + ".Play", btn, kIconSize,
                                     "play.svg", style.iconColor);
    playButton->onClick = [this]() { TogglePlayPause(); };
    fixed(playButton);
    AddChild(playButton);

    // ----- Stop -----
    stopButton = MakeAudioIconButton(GetIdentifier() + ".Stop", btn, kIconSize,
                                     "circle-stop.svg", style.iconColor);
    stopButton->onClick = [this]() { Stop(); };
    fixed(stopButton);
    AddChild(stopButton);

    // ----- Seek bar (absorbs the slack) -----
    seekSlider = std::make_shared<UltraCanvasSlider>(GetIdentifier() + ".Seek", 0, 0, 0, kCtrlHeight - 4);
    seekSlider->SetSliderStyle(SliderStyle::Horizontal);
    seekSlider->SetRange(0.0f, 1.0f);
    seekSlider->SetStep(0.0f);            // continuous (default step 1.0 would snap to ends)
    seekSlider->SetValue(0.0f);
    // Like the buttons: the viewer the player sits in keeps its keys.
    seekSlider->SetFocusOnClick(false);
    seekSlider->SetTrackHeight(static_cast<float>(style.sliderHeight));
    seekSlider->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                          .SetFlexBasis(CSSLayout::Dimension::Px(0))
                          .SetAlignSelf(CSSLayout::AlignSelf::Center);
    {
        auto cb = [this](float v) {
            if (suppressSeekCallback) return;
            double dur = player->GetDuration();
            if (dur > 0.0) Seek(v * dur);
        };
        seekSlider->onValueChanging = cb;
        seekSlider->onValueChanged  = cb;
    }
    AddChild(seekSlider);

    // ----- Time label -----
    timeLabel = std::make_shared<UltraCanvasLabel>(GetIdentifier() + ".Time",
                                                   0, 0, kTimeWidth, kCtrlHeight, "0:00 / 0:00");
    timeLabel->SetFontSize(11);
    timeLabel->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
    fixed(timeLabel);
    AddChild(timeLabel);

    // ----- Mute toggle -----
    muteButton = MakeAudioIconButton(GetIdentifier() + ".Mute", btn, kIconSize,
                                     "volume-2.svg", style.iconColor);
    muteButton->onClick = [this]() {
        player->SetMute(!player->IsMuted());
        UpdateMuteIcon();
        RequestRedraw();
    };
    fixed(muteButton);
    AddChild(muteButton);

    // ----- Volume bar -----
    volumeSlider = std::make_shared<UltraCanvasSlider>(GetIdentifier() + ".Vol",
                                                       0, 0, kVolumeWidth, kCtrlHeight - 4);
    volumeSlider->SetSliderStyle(SliderStyle::Horizontal);
    volumeSlider->SetRange(0.0f, 1.0f);
    volumeSlider->SetStep(0.0f);
    volumeSlider->SetFocusOnClick(false);
    volumeSlider->SetValue(player->GetVolume());
    volumeSlider->SetTrackHeight(static_cast<float>(style.sliderHeight));
    {
        auto cb = [this](float v) {
            player->SetVolume(v);
            if (player->IsMuted() && v > 0.0f) { player->SetMute(false); UpdateMuteIcon(); }
        };
        volumeSlider->onValueChanging = cb;
        volumeSlider->onValueChanged  = cb;
    }
    // Unlike the other fixed children the volume bar may give up width (down
    // to kVolumeMinWidth) when the row runs out of space, instead of pushing
    // itself past the right edge; ApplyResponsiveVisibility() hides it
    // entirely when even the minimum doesn't fit.
    volumeSlider->layoutItem.SetFlexGrow(0).SetFlexShrink(1)
                            .SetFlexBasis(CSSLayout::Dimension::Px(kVolumeWidth))
                            .SetAlignSelf(CSSLayout::AlignSelf::Center);
    CSSLayout::BoxConstraints volumeLimits;
    volumeLimits.minWidth = CSSLayout::Dimension::Px(kVolumeMinWidth);
    volumeSlider->boxConstraints = volumeLimits;
    AddChild(volumeSlider);

    // ----- Why the file does not open, and what installs the decoder -----
    failureLabel = std::make_shared<UltraCanvasLabel>(GetIdentifier() + ".Failure", 0, 0, 0, kCtrlHeight);
    failureLabel->SetFontSize(11);
    failureLabel->SetWrap(TextWrap::WrapWordChar);
    failureLabel->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
    // As wide as the text, so that the button stands beside it in a wide view
    failureLabel->size.width = failureLabel->size.height = CSSLayout::Dimension::Auto();
    failureLabel->layoutItem.SetFlexGrow(0).SetFlexShrink(1)
                            .SetAlignSelf(CSSLayout::AlignSelf::Center);
    CSSLayout::BoxConstraints failureLimits;
    failureLimits.minWidth = CSSLayout::Dimension::Px(0);   // cut short before the button is pushed out
    failureLabel->boxConstraints = failureLimits;
    AddChild(failureLabel);

    installButton = std::make_shared<UltraCanvasButton>(GetIdentifier() + ".Install", 0, 0,
                                                        kInstallWidth, kInstallHeight, Tr("Install"));
    installButton->onClick = []() { UltraCanvasDesktopShell::LaunchProgram(kInstaller, { "--audio" }); };
    fixed(installButton);
    AddChild(installButton);
}

void UltraCanvasAudioPlayerElement::ApplyStyleToChildren() {
    // Visibility from style toggles. SetVisible(false) drops the child from flex
    // flow, so the seek slider re-absorbs the freed space automatically.
    const bool controls = !ShowsFailure();
    if (playButton)   playButton->SetVisible(controls);
    if (seekSlider)   seekSlider->SetVisible(controls);
    if (stopButton)   stopButton->SetVisible(controls && !style.compact);
    if (timeLabel)    timeLabel->SetVisible(controls && style.showTimeLabels);
    const bool showVol = controls && style.showVolumeSlider && !style.compact;
    if (muteButton)   muteButton->SetVisible(showVol);
    if (volumeSlider) volumeSlider->SetVisible(showVol);
    if (failureLabel) failureLabel->SetVisible(!controls);
    if (installButton)
        installButton->SetVisible(!controls && !player->GetMissingPackage().empty() &&
                                  !UltraCanvasDesktopShell::FindProgram(kInstaller).empty());

    // Colors from style. The icon buttons tint via their (masked) text colour.
    if (playButton)   playButton->SetTextColors(style.iconColor, style.iconColor);
    if (stopButton)   stopButton->SetTextColors(style.iconColor, style.iconColor);
    if (muteButton)   muteButton->SetTextColors(style.iconColor, style.iconColor);
    if (timeLabel)    timeLabel->SetTextColor(style.textColor);
    if (failureLabel) failureLabel->SetTextColor(style.textColor);
    if (seekSlider)   seekSlider->SetColors(style.progressTrackColor,
                                            style.progressFillColor, style.knobColor);
    if (volumeSlider) volumeSlider->SetColors(style.progressTrackColor,
                                              style.progressFillColor, style.knobColor);
    ApplyResponsiveVisibility();   // re-apply the width limits on top of style
    InvalidateLayout();
}

bool UltraCanvasAudioPlayerElement::ComputeResponsiveWants(bool& wantVol,
                                                           bool& wantTime) const {
    if (!volumeSlider || !timeLabel || ShowsFailure()) return false;
    const float w = GetWidth();
    if (w <= 0.0f) return false;   // not laid out yet

    const bool styleVol  = style.showVolumeSlider && !style.compact;
    const bool styleTime = style.showTimeLabels;

    // Width the always-present controls need beside a still-usable seek bar.
    float base = 2.0f * kPadding + style.buttonSize + kGap + kMinSeekWidth; // play + seek
    if (!style.compact) base += style.buttonSize + kGap;                    // stop
    if (styleVol)       base += style.buttonSize + kGap;                    // mute
    const float needTime   = base + kTimeWidth + kGap;
    // Volume appears only when it fits at full width beside a usable seek
    // bar (its shrink-to-kVolumeMinWidth remains as a safety net between
    // layout passes) — otherwise the seek bar would get shorter with a wider
    // row around the threshold.
    const float needVolume = needTime + kVolumeWidth + kGap;

    // Drop the volume slider first, then the time label. The mute button
    // stays visible so the sound can still be silenced from a narrow pane.
    wantVol  = styleVol  && w >= needVolume;
    wantTime = styleTime && w >= needTime;
    return true;
}

void UltraCanvasAudioPlayerElement::ApplyResponsiveVisibility() {
    bool wantVol = false, wantTime = false;
    if (!ComputeResponsiveWants(wantVol, wantTime)) return;
    bool changed = false;
    if (volumeSlider->IsVisible() != wantVol) { volumeSlider->SetVisible(wantVol); changed = true; }
    if (timeLabel->IsVisible() != wantTime)   { timeLabel->SetVisible(wantTime); changed = true; }
    // SetVisible invalidates layout but doesn't schedule a frame; without a
    // repaint request the new arrangement would only appear with the next
    // unrelated event.
    if (changed) RequestRedraw();
}

void UltraCanvasAudioPlayerElement::Arrange(const Rect2Df& finalRect,
                                            const CSSLayout::LayoutContext& ctx) {
    UltraCanvasContainer::Arrange(finalRect, ctx);
    // With every control at a fixed width, a narrow host (the UltraFiler
    // preview pane can go down to ~260px) used to overflow the flex row and
    // clip the volume slider at the right edge. Re-check what fits against
    // the arranged width. The visibility flip cannot happen inside this pass:
    // the unwinding Arrange recursion re-marks ancestors layout-valid, which
    // swallows the invalidation — queue it to run right after the pass.
    bool wantVol = false, wantTime = false;
    if (ComputeResponsiveWants(wantVol, wantTime) &&
        (volumeSlider->IsVisible() != wantVol || timeLabel->IsVisible() != wantTime)) {
        RunOnUIThread([this]() { ApplyResponsiveVisibility(); });
    }
    if (ShowsFailure()) {
        TextWrap wrap;
        if (PickFailureText(wrap) != failureLabel->GetText() || wrap != failureLabel->GetStyle().wrap)
            RunOnUIThread([this]() { ApplyFailureText(); });
    }
}

void UltraCanvasAudioPlayerElement::UpdatePlayIcon() {
    if (!playButton) return;
    std::string icon = AudioIconPath(player->IsPlaying() ? "pause.svg" : "play.svg");
    if (icon == appliedPlayIcon) return;
    appliedPlayIcon = icon;
    playButton->SetIcon(icon);
}

void UltraCanvasAudioPlayerElement::UpdateMuteIcon() {
    if (!muteButton) return;
    std::string icon = AudioIconPath(player->IsMuted() ? "volume-x.svg" : "volume-2.svg");
    if (icon == appliedMuteIcon) return;
    appliedMuteIcon = icon;
    muteButton->SetIcon(icon);
}

void UltraCanvasAudioPlayerElement::SyncTimeAndSeek() {
    double pos = player->GetPosition();
    double dur = player->GetDuration();
    if (timeLabel) timeLabel->SetText(FormatTime(pos) + " / " + FormatTime(dur));
    // Don't fight the user's drag, and suppress the re-entrant Seek that SetValue
    // would otherwise trigger via onValueChanged.
    if (seekSlider && !seekSlider->IsDragging()) {
        suppressSeekCallback = true;
        seekSlider->SetValue(dur > 0.0 ? static_cast<float>(pos / dur) : 0.0f);
        suppressSeekCallback = false;
    }
    // Runs on every position tick (UI thread), so the transport icons heal
    // even if a state-change notification was lost; the applied-icon guard
    // makes this free when nothing changed.
    UpdatePlayIcon();
    UpdateMuteIcon();
}

void UltraCanvasAudioPlayerElement::StartPosTimer() {
    if (posTimerId != InvalidTimerId) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    posTimerId = app->StartTimer(200, true, [this](TimerId) { SyncTimeAndSeek(); });
}

void UltraCanvasAudioPlayerElement::StopPosTimer() {
    if (posTimerId == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(posTimerId);
    posTimerId = InvalidTimerId;
}

void UltraCanvasAudioPlayerElement::RunOnUIThread(std::function<void()> fn) {
    // Player callbacks arrive on the audio backend thread (position pumping,
    // end-of-stream). Child widgets, the layout caches and the window's
    // dirty-rect list are not thread-safe, so all UI work is queued to the
    // event loop; `uiAlive` cancels tasks that would land after this element
    // is destroyed. Without an application (headless use) run inline — there
    // is no event loop to race against.
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { fn(); return; }
    app->PostToUIThread([alive = uiAlive, fn = std::move(fn)]() {
        if (alive->load()) fn();
    });
}

void UltraCanvasAudioPlayerElement::HookPlayerCallbacks() {
    player->onPlaybackStateChanged = [this](AudioPlaybackState) {
        RunOnUIThread([this]() {
            UpdatePlayIcon();
            if (player->IsPlaying()) StartPosTimer(); else StopPosTimer();
            SyncTimeAndSeek();
            RequestRedraw();
        });
    };
    player->onPositionChanged = [this](double) {
        RunOnUIThread([this]() { SyncTimeAndSeek(); });
    };
    player->onEnded = [this]() {
        RunOnUIThread([this]() {
            if (player->IsPlaying()) return;   // restarted before this task ran
            StopPosTimer();
            // Halt the output device: after end-of-stream it keeps running
            // (feeding silence) until a transport call stops it.
            player->Stop();
            UpdatePlayIcon();
            SyncTimeAndSeek();
            if (onEnded) onEnded();
            RequestRedraw();
        });
    };
}

bool UltraCanvasAudioPlayerElement::OffersInstall() const {
    return ShowsFailure() && installButton->IsVisible();
}

void UltraCanvasAudioPlayerElement::ShowLoadResult(bool ok) {
    const bool before = loadFailed;
    loadFailed = !ok;
    if (before || loadFailed) ApplyStyleToChildren();
    ApplyFailureText();
}

std::string UltraCanvasAudioPlayerElement::GetFailureText() const {
    return ShowsFailure() ? failureLabel->GetText() : std::string();
}

bool UltraCanvasAudioPlayerElement::FailureTextFits(const std::string& text, TextWrap wrap) const {
    const float height = GetHeight() - 2 * kPadding;
    const float width = GetWidth() - 2 * kPadding - (installButton->IsVisible() ? kInstallWidth + kGap : 0);
    if (GetWidth() <= 0.0f || GetHeight() <= 0.0f) return true;     // not laid out yet
    if (width <= 0.0f) return false;
    IRenderContext* ctx = GetRenderContext();
    auto layout = ctx ? ctx->CreateTextLayout(text, false) : nullptr;
    if (!layout) return true;
    layout->SetFontStyle(failureLabel->GetStyle().fontStyle);
    layout->SetWrap(wrap);
    layout->SetExplicitWidth(width);
    const auto size = layout->GetLayoutSize();
    // Wider: with WrapWord, one word alone is
    return size.width <= width + 0.5f && size.height <= height + 0.5f;
}

std::string UltraCanvasAudioPlayerElement::PickFailureText(TextWrap& wrap) const {
    wrap = TextWrap::WrapWordChar;
    const std::string& whole = player->GetLastError();
    if (FailureTextFits(whole, wrap)) return whole;
    const std::string& format = player->GetMissingFormat();
    const std::string brief = format.empty() ? Tr("This file cannot be played.") : TrF("No decoder for {0}", format);
    // One line, cut short with "...", where not even that fits in whole words
    if (!FailureTextFits(brief, TextWrap::WrapWord)) wrap = TextWrap::WrapNone;
    return brief;
}

void UltraCanvasAudioPlayerElement::ApplyFailureText() {
    if (!ShowsFailure()) {
        failureLabel->SetText(std::string());
        return;
    }
    TextWrap wrap;
    const std::string text = PickFailureText(wrap);
    const std::string& whole = player->GetLastError();
    failureLabel->SetWrap(wrap);
    failureLabel->SetText(text);
    failureLabel->SetTooltip(text == whole ? std::string() : whole);
    RequestRedraw();
}

bool UltraCanvasAudioPlayerElement::LoadFromFile(const std::string& filePath) {
    bool ok = player->LoadFromFile(filePath);
    ShowLoadResult(ok);
    if (volumeSlider) volumeSlider->SetValue(player->GetVolume());
    SyncTimeAndSeek();
    RequestRedraw();
    return ok;
}

bool UltraCanvasAudioPlayerElement::LoadFromAudio(std::shared_ptr<UCAudio> audio) {
    bool ok = player->LoadFromAudio(std::move(audio));
    ShowLoadResult(ok);
    if (volumeSlider) volumeSlider->SetValue(player->GetVolume());
    SyncTimeAndSeek();
    RequestRedraw();
    return ok;
}

void UltraCanvasAudioPlayerElement::ShowOpenDialog() {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Open Audio File"))
        .AddFilter(Tr("Audio files"),
                   std::vector<std::string>{"wav", "mp3", "flac", "ogg", "oga"})
        .AddFilter(TrF("{0} Audio", "WAV"), "wav")
        .AddFilter(TrF("{0} Audio", "MP3"), "mp3")
        .AddFilter(TrF("{0} Audio", "FLAC"), "flac")
        .AddFilter("Ogg Vorbis", "ogg")
        .AddFilter(Tr("All files"), "*")
        .SetParentWindow(GetWindow());

    auto self = this;
    UltraCanvasFileLoader::OpenFileDialog(opts,
        [self](DialogResult result, const std::string& path) {
            if (result == DialogResult::OK && !path.empty()) {
                if (self->LoadFromFile(path)) {
                    if (self->onFileOpened) self->onFileOpened(path);
                }
            } else {
                if (self->onOpenCancelled) self->onOpenCancelled();
            }
        });
}

void UltraCanvasAudioPlayerElement::Play()   { player->Play();   if (onPlay)  onPlay(); }
void UltraCanvasAudioPlayerElement::Pause()  { player->Pause();  if (onPause) onPause(); }
void UltraCanvasAudioPlayerElement::Stop()   { player->Stop();   if (onStop)  onStop(); }
void UltraCanvasAudioPlayerElement::Unload() {
    player->Stop();
    player->Unload();      // releases the audio and the file behind it
    ShowLoadResult(true);
    RequestRedraw();
}
void UltraCanvasAudioPlayerElement::Seek(double s) { player->Seek(s); if (onSeek) onSeek(s); }

void UltraCanvasAudioPlayerElement::TogglePlayPause() {
    if (player->IsPlaying()) Pause(); else Play();
}

void UltraCanvasAudioPlayerElement::SetStyle(const AudioPlayerStyle& s) {
    StyleSetByHand();
    style = s;
    ApplyStyleToChildren();
    RequestRedraw();
}

void UltraCanvasAudioPlayerElement::SetTrackTitle(const std::string& title) {
    trackTitle = title;
    RequestRedraw();
}

std::string UltraCanvasAudioPlayerElement::FormatTime(double seconds) {
    if (seconds < 0 || !std::isfinite(seconds)) seconds = 0;
    int total = static_cast<int>(seconds);
    int m = total / 60;
    int s = total % 60;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d:%02d", m, s);
    return std::string(buf);
}

void UltraCanvasAudioPlayerElement::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    if (!ctx) return;
    Rect2Df b = GetLocalBounds();

    // Background panel (rounded, with border) drawn before the children.
    ctx->DrawFilledRectangle(Rect2Dd(b.x, b.y, b.width, b.height),
                             style.backgroundColor, 1.0f,
                             style.borderColor,
                             ThemeCorners(static_cast<float>(style.cornerRadius)));

    // Container renders the child widgets (with clipping + translation).
    UltraCanvasContainer::Render(ctx, dirtyRect);
}


// ===== THE THEME =====
AudioPlayerStyle AudioPlayerStyle::FromTheme(const UltraCanvasTheme& theme, const AudioPlayerStyle& base) {
    AudioPlayerStyle s = base;
    const ThemeRoles& r = theme.roles;
    s.backgroundColor = r.panel;
    s.borderColor = r.line;
    s.progressTrackColor = r.pressed;
    s.progressFillColor = r.accent;
    s.knobColor = r.raised;
    s.knobBorderColor = r.lineStrong;
    s.textColor = r.ink;
    s.iconColor = r.inkMuted;
    s.iconHoverColor = r.accent;
    return s;
}
} // namespace UltraCanvas

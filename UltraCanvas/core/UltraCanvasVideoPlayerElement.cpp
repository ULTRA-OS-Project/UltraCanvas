// core/UltraCanvasVideoPlayerElement.cpp
// Composite UI control wrapping UltraCanvasVideoPlayer: video surface + transport bar
// Author: UltraCanvas Framework

#include "UltraCanvasVideoPlayerElement.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasFileLoader.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasUtils.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace UltraCanvas {

namespace {
    constexpr int kPadding = 10;
    constexpr int kGap = 8;
    constexpr int kTimeWidth = 100;
    constexpr int kVolumeWidth = 80;
    constexpr int kSeekKnobR = 6;
    constexpr double kControlsIdleHideSec = 2.5;
    // Throttle scrub seeks: each flushing seek flushes+refills the audio sink,
    // and a per-MouseMove storm of them eventually stalls the PulseAudio clock
    // (whole-pipeline freeze). Issue at most one per interval; the final drag
    // position is always applied on MouseUp.
    constexpr double kScrubSeekIntervalSec = 0.20;

    inline bool Hit(const Rect2Di& r, const Point2Di& p) {
        return r.width > 0 && r.height > 0 &&
               p.x >= r.x && p.x < r.x + r.width &&
               p.y >= r.y && p.y < r.y + r.height;
    }
    double NowSeconds() {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }
    // How far Left and Right go in a player that has the whole screen.
    constexpr double kKeySeekSec = 5.0;
    // The program that installs a missing decoder (Apps/UltraDrivers).
    constexpr const char* kInstaller = "UltraDrivers";
    constexpr int kInstallWidth = 120;
    constexpr int kInstallHeight = 28;
    // Resolve a transport icon (SVG) under the framework resources dir.
    std::string VideoIconPath(const std::string& name) {
        return NormalizePath(GetResourcesDir() + "media/icons/" + name);
    }
}

UltraCanvasVideoPlayerElement::UltraCanvasVideoPlayerElement(
        const std::string& identifier, long x, long y, long w, long h)
    : UltraCanvasUIElement(identifier, static_cast<float>(x), static_cast<float>(y),
                           static_cast<float>(w), static_cast<float>(h)) {
    player = std::make_shared<UltraCanvasVideoPlayer>();
    HookPlayerCallbacks();
    Relayout();
    ApplyThemeIfFollowing();
}

UltraCanvasVideoPlayerElement::~UltraCanvasVideoPlayerElement() {
    sourceTurn->store(-1);
    StopFrameTimer();
}

void UltraCanvasVideoPlayerElement::LetGoOfSource() {
    player->Unload();       // returns once its threads are done,
    ++*sourceTurn;          // so what they still reported counts as the old source's
}

bool UltraCanvasVideoPlayerElement::LoadFromFile(const std::string& filePath) {
    ResetFrameState();                  // don't keep showing the previous file
    LetGoOfSource();
    bool ok = player->LoadFromFile(filePath);
    if (ok) StartFrameTimer();          // timer runs while a source is loaded
    lastInteractionTime = NowSeconds();
    RequestRedraw();
    return ok;
}

bool UltraCanvasVideoPlayerElement::LoadFromUrl(const std::string& url) {
    ResetFrameState();                  // don't keep showing the previous file
    LetGoOfSource();
    bool ok = player->LoadFromUrl(url);
    if (ok) StartFrameTimer();          // timer runs while a source is loaded
    RequestRedraw();
    return ok;
}

void UltraCanvasVideoPlayerElement::ResetFrameState() {
    // A new source invalidates everything derived from the old one: the shown
    // frame (or the surface displays the previous video until — with a paused
    // still preview, possibly never — a new frame arrives), a scrub target
    // still pending from the old timeline, and the time readout.
    shownFrame.reset();
    haveFrame = false;
    failure.clear();
    shownMissing = 0;
    offersInstall = hoverInstall = false;
    installRect = Rect2Di();
    lastShownSecond = -1;
    pendingScrubSeek = false;
    draggingSeek = draggingVolume = false;
}

void UltraCanvasVideoPlayerElement::ShowOpenDialog() {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Open Video File"))
        .AddFilter(Tr("Video files"),
                   std::vector<std::string>{"mp4", "m4v", "mov", "mkv", "webm", "avi"})
        .AddFilter(TrF("{0} Video", "MP4"), "mp4")
        .AddFilter(TrF("{0} Video", "Matroska"), "mkv")
        .AddFilter(TrF("{0} Video", "WebM"), "webm")
        .AddFilter(TrF("{0} Video", "QuickTime"), "mov")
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

void UltraCanvasVideoPlayerElement::Play() {
    // The frame timer's lifetime is tied to a loaded source (started in
    // LoadFrom*, stopped in the destructor), not to playback state, so the time
    // readout keeps tracking the audio clock even when our optimistic engine
    // state lags the real pipeline. Re-arm it here anyway (no-op if running):
    // a replay after end-of-stream must resume frame uploads or the surface
    // stays frozen while the audio restarts.
    StartFrameTimer();
    player->Play();
    lastInteractionTime = NowSeconds();
    if (onPlay) onPlay();
}
void UltraCanvasVideoPlayerElement::Pause() {
    player->Pause();
    if (onPause) onPause();
    RequestRedraw();
}
void UltraCanvasVideoPlayerElement::Stop() {
    player->Stop();
    if (onStop) onStop();
    RequestRedraw();
}
void UltraCanvasVideoPlayerElement::Unload() {
    player->Stop();
    LetGoOfSource();       // the decoder closes the file; Stop() would not
    haveFrame = false;
    failure.clear();
    RequestRedraw();
}
void UltraCanvasVideoPlayerElement::Seek(double s) {
    player->Seek(s);
    if (onSeek) onSeek(s);
    RequestRedraw();
}
void UltraCanvasVideoPlayerElement::TogglePlayPause() {
    if (player->IsPlaying()) Pause(); else Play();
}

void UltraCanvasVideoPlayerElement::SetFullScreen(bool on) {
    if (fullScreen == on) return;
    fullScreen = on;
    lastInteractionTime = NowSeconds();     // the bar shows: how to get back
    hoverPlay = hoverFullScreen = false;
    RequestRedraw();
}

void UltraCanvasVideoPlayerElement::RequestFullScreen(bool on) {
    if (onFullScreenRequested) onFullScreenRequested(on);
}

void UltraCanvasVideoPlayerElement::SetStyle(const VideoPlayerStyle& s) {
    StyleSetByHand();
    style = s;
    Relayout();
    RequestRedraw();
}

// The player reports a clip's end and its states from the decoder's threads, or
// - on a Mac - from inside the decoder's own callback. The element, its window
// and its listeners belong to the UI thread, and a listener that loads the next
// clip destroys the decoder that is reporting. So every report waits for the
// event loop, and one about a source let go of meanwhile is dropped, as is one
// to an element that is gone. Without an application there is no loop to wait for.
void UltraCanvasVideoPlayerElement::HookPlayerCallbacks() {
    auto report = [source = sourceTurn](std::function<void()> task) {
        const int turn = source->load();
        if (turn < 0) return;
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) { task(); return; }
        app->PostToUIThread([source, turn, task = std::move(task)]() {
            if (source->load() == turn) task();
        });
    };
    player->onPlaybackStateChanged = [this, report](VideoPlaybackState state) {
        // Timer lifetime is tied to a loaded source (see LoadFrom*), not state.
        // Here we only refresh the play/pause icon - and keep why a source
        // failed: the state does not stay at Error when Play() follows.
        std::string why;
        if (state == VideoPlaybackState::Error) why = player->GetLastError();
        report([this, why]() {
            if (!why.empty()) failure = why;
            RequestRedraw();
        });
    };
    player->onEnded = [this, report]() {
        // Keep the frame timer running: it's tied to the loaded source, and a
        // replay (Play/Seek after EOS) needs it to keep uploading frames. The
        // per-tick early-out makes an idle ended player as cheap as a paused one.
        report([this]() {
            if (player->IsPlaying()) return;        // played again before this came up
            RequestRedraw();
            if (auto listener = onEnded) listener();    // last: it may destroy the element
        });
    };
    // Frame delivery happens on a backend thread; the frame timer (main thread)
    // is what actually uploads + repaints, so we don't touch the renderer here.
}

void UltraCanvasVideoPlayerElement::StartFrameTimer() {
    if (frameTimerId != InvalidTimerId) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    int fps = std::clamp(style.targetFps, 1, 120);
    unsigned int ms = static_cast<unsigned int>(1000 / fps);
    frameTimerId = app->StartTimer(ms, true, [this](TimerId) { OnFrameTick(); });
}

void UltraCanvasVideoPlayerElement::StopFrameTimer() {
    if (frameTimerId == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(frameTimerId);
    frameTimerId = InvalidTimerId;
}

void UltraCanvasVideoPlayerElement::OnFrameTick() {
    if (!IsVisible()) return;
    // Flush a throttled scrub target that stopped moving without a MouseUp yet.
    if (pendingScrubSeek && (NowSeconds() - lastScrubSeekTime) >= kScrubSeekIntervalSec) {
        lastScrubSeekTime = NowSeconds();
        pendingScrubSeek = false;
        Seek(pendingScrubSeconds);
    }
    // Only repaint when something actually changed, so a paused/idle player
    // (timer now runs for the whole loaded lifetime) doesn't repaint every tick.
    UCVideoFramePtr before = shownFrame;
    UploadCurrentFrame();
    bool frameChanged = (shownFrame != before);
    int sec = static_cast<int>(player->GetPosition());
    bool timeChanged = (sec != lastShownSecond);
    lastShownSecond = sec;
    const auto missing = player->GetMissingDecoders();
    const bool missingChanged = (missing.size() != shownMissing);
    shownMissing = missing.size();
    if (missingChanged) {
        offersInstall = std::any_of(missing.begin(), missing.end(),
                                    [](const MissingVideoDecoder& one) { return !one.broughtBy.empty(); }) &&
                        !UltraCanvasDesktopShell::FindProgram(kInstaller).empty();
    }
    if (frameChanged || timeChanged || missingChanged) RequestRedraw();
}

void UltraCanvasVideoPlayerElement::UploadCurrentFrame() {
    UCVideoFramePtr f = player->GetCurrentFrame();
    if (!f || !f->IsValid()) return;
    if (f == shownFrame) return;          // nothing new
    shownFrame = f;

    const int w = f->GetWidth();
    const int h = f->GetHeight();
    if (!framePixmap || frameW != w || frameH != h) {
        framePixmap = std::make_shared<UCPixmap>();
        framePixmap->Init(w, h);
        frameW = w; frameH = h;
    }
    if (!framePixmap || !framePixmap->IsValid()) return;

    cairo_surface_t* surf = framePixmap->GetSurface();
    if (!surf) return;
    unsigned char* dst = cairo_image_surface_get_data(surf);
    const int dstStride = cairo_image_surface_get_stride(surf);
    const uint8_t* src = f->GetData();
    const int srcStride = f->GetStride();
    const bool swapRB = (f->GetInfo().pixelFormat == VideoPixelFormat::RGBA32);

    for (int y = 0; y < h; ++y) {
        const uint8_t* sr = src + static_cast<size_t>(y) * srcStride;
        uint8_t* dr = dst + static_cast<size_t>(y) * dstStride;
        if (!swapRB) {
            std::memcpy(dr, sr, static_cast<size_t>(w) * 4);
        } else {
            for (int x = 0; x < w; ++x) {
                dr[x * 4 + 0] = sr[x * 4 + 2];  // B <- R
                dr[x * 4 + 1] = sr[x * 4 + 1];  // G
                dr[x * 4 + 2] = sr[x * 4 + 0];  // R <- B
                dr[x * 4 + 3] = sr[x * 4 + 3];  // A
            }
        }
    }
    framePixmap->MarkDirty();
    haveFrame = true;
}

Rect2Di UltraCanvasVideoPlayerElement::FitContain(const Rect2Di& dst, int srcW, int srcH) {
    if (srcW <= 0 || srcH <= 0) return dst;
    double sx = static_cast<double>(dst.width) / srcW;
    double sy = static_cast<double>(dst.height) / srcH;
    double s = std::min(sx, sy);
    int w = static_cast<int>(srcW * s);
    int h = static_cast<int>(srcH * s);
    int x = dst.x + (dst.width - w) / 2;
    int y = dst.y + (dst.height - h) / 2;
    return Rect2Di(x, y, w, h);
}

void UltraCanvasVideoPlayerElement::Relayout() {
    Rect2Df b = GetLocalBounds();
    videoRect = Rect2Di(static_cast<int>(b.x), static_cast<int>(b.y),
                        static_cast<int>(b.width), static_cast<int>(b.height));

    int barH = style.controlBarHeight;
    controlBarRect = Rect2Di(videoRect.x, videoRect.y + videoRect.height - barH,
                             videoRect.width, barH);

    int cy = controlBarRect.y + barH / 2;
    int btn = style.buttonSize;
    int x = controlBarRect.x + kPadding;

    playButtonRect = Rect2Di(x, cy - btn / 2, btn, btn);
    x += btn + kGap;

    int rightX = controlBarRect.x + controlBarRect.width - kPadding;

    if (style.showFullScreenButton) {
        fullScreenRect = Rect2Di(rightX - btn, cy - btn / 2, btn, btn);
        rightX = fullScreenRect.x - kGap;
    } else {
        fullScreenRect = Rect2Di();
    }

    if (style.showVolumeSlider) {
        volumeBarRect = Rect2Di(rightX - kVolumeWidth, cy - style.sliderHeight / 2,
                                kVolumeWidth, style.sliderHeight);
        muteButtonRect = Rect2Di(volumeBarRect.x - btn - kGap, cy - btn / 2, btn, btn);
        rightX = muteButtonRect.x - kGap;
    } else {
        volumeBarRect = Rect2Di();
        muteButtonRect = Rect2Di();
    }

    if (style.showTimeLabels) {
        timeLabelRect = Rect2Di(rightX - kTimeWidth, cy - 8, kTimeWidth, 16);
        rightX = timeLabelRect.x - kGap;
    } else {
        timeLabelRect = Rect2Di();
    }

    int seekW = std::max(20, rightX - x);
    seekBarRect = Rect2Di(x, cy - style.sliderHeight / 2, seekW, style.sliderHeight);
}

std::string UltraCanvasVideoPlayerElement::FormatTime(double seconds) {
    if (seconds < 0 || !std::isfinite(seconds)) seconds = 0;
    int total = static_cast<int>(seconds);
    int m = total / 60;
    int s = total % 60;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d:%02d", m, s);
    return std::string(buf);
}

bool UltraCanvasVideoPlayerElement::ControlsVisible() const {
    if (!style.showControls) return false;
    if (!style.autoHideControls) return true;
    if (!player->IsPlaying()) return true;
    return (NowSeconds() - lastInteractionTime) < kControlsIdleHideSec;
}

void UltraCanvasVideoPlayerElement::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
    if (!ctx) return;
    Relayout();
    DrawVideoSurface(ctx);
    if (ControlsVisible()) {
        DrawSoundNote(ctx);
        DrawControlBar(ctx);
    }
}

std::string UltraCanvasVideoPlayerElement::GetStageMessage() const {
    if (haveFrame) return {};
    if (!player->IsLoaded()) return Tr("No video loaded");
    // Before any failure: with its sound still playing there is none
    const auto missing = player->GetMissingDecoders();
    for (const MissingVideoDecoder& one : missing) {
        if (!one.sound) return DescribeMissingVideoDecoders(missing);
    }
    if (!failure.empty()) return Tr("This video cannot be played.") + "\n" + failure;
    return Tr("Buffering...");
}

void UltraCanvasVideoPlayerElement::DrawSoundNote(IRenderContext* ctx) {
    if (!haveFrame || shownMissing == 0) return;
    const std::string text = DescribeMissingVideoDecoders(player->GetMissingDecoders());
    if (text.empty()) return;
    auto layout = ctx->CreateTextLayout(text, false);
    FontStyle font;
    font.fontSize = 12;
    layout->SetFontStyle(font);
    layout->SetWrap(TextWrap::WrapWordChar);
    const bool button = offersInstall && videoRect.width > 3 * kInstallWidth;
    layout->SetExplicitWidth(std::max(1, videoRect.width - 2 * kPadding - (button ? kInstallWidth + kPadding : 0)));
    const int height = std::max(static_cast<int>(std::ceil(layout->GetLayoutSize().height)), button ? kInstallHeight : 0) +
                       2 * kGap;
    if (height > controlBarRect.y - videoRect.y) return;    // no room: the picture goes first
    ctx->DrawFilledRectangle(Rect2Dd(videoRect.x, videoRect.y, videoRect.width, height),
                             style.controlBarColor, 0.0f, Color(0, 0, 0, 0), 0);
    ctx->SetTextPaint(style.textColor);
    ctx->DrawTextLayout(*layout, Point2Dd(videoRect.x + kPadding, videoRect.y + kGap));
    if (!button) return;
    installRect = Rect2Di(videoRect.x + videoRect.width - kPadding - kInstallWidth, videoRect.y + kGap,
                          kInstallWidth, kInstallHeight);
    DrawInstallButton(ctx);
}

void UltraCanvasVideoPlayerElement::DrawInstallButton(IRenderContext* ctx) {
    const Rect2Dd rect(installRect.x, installRect.y, installRect.width, installRect.height);
    ctx->PushState();
    ctx->DrawFilledRectangle(rect, hoverInstall ? style.progressFillColor : style.controlBarColor, 1.0f,
                             hoverInstall ? style.progressFillColor : style.textColor, 5.0f);
    ctx->SetFontSize(13);
    ctx->SetTextPaint(style.textColor);
    ctx->SetTextAlignment(TextAlignment::Center);
    ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
    ctx->DrawTextInRect(Tr("Install"), rect);
    ctx->PopState();
}

void UltraCanvasVideoPlayerElement::DrawVideoSurface(IRenderContext* ctx) {
    installRect = Rect2Di();
    // Letterbox background
    ctx->DrawFilledRectangle(Rect2Dd(videoRect.x, videoRect.y, videoRect.width, videoRect.height),
                             style.backgroundColor, 0.0f, Color(0, 0, 0, 0), 0);

    if (haveFrame && framePixmap && framePixmap->IsValid()) {
        const int inset = std::max(0, style.videoInset);
        const Rect2Di area(videoRect.x + inset, videoRect.y + inset,
                           std::max(1, videoRect.width - 2 * inset), std::max(1, videoRect.height - 2 * inset));
        Rect2Di fit;
        switch (style.videoFit) {
            case VideoPlayerFit::Cover: {
                const double s = std::max(static_cast<double>(area.width) / std::max(1, frameW),
                                          static_cast<double>(area.height) / std::max(1, frameH));
                const int w = static_cast<int>(frameW * s), h = static_cast<int>(frameH * s);
                fit = Rect2Di(area.x + (area.width - w) / 2, area.y + (area.height - h) / 2, w, h);
                break;
            }
            case VideoPlayerFit::Pixels: {
                double z = std::max(1.0f, style.zoomPercent) / 100.0;
                if (style.zoomReferenceHeight > 0 && frameH > 0) z *= static_cast<double>(style.zoomReferenceHeight) / frameH;
                const int w = static_cast<int>(frameW * z), h = static_cast<int>(frameH * z);
                fit = Rect2Di(area.x + (area.width - w) / 2, area.y + (area.height - h) / 2, w, h);
                break;
            }
            default:
                fit = FitContain(area, frameW, frameH);
                break;
        }
        // a picture larger than the element (Cover, a zoom) stays inside it
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(videoRect.x, videoRect.y, videoRect.width, videoRect.height));
        ctx->DrawPixmap(*framePixmap, Rect2Dd(fit.x, fit.y, fit.width, fit.height),
                        ImageFitMode::Fill);
        if (style.showSafeArea && fit.width > 0 && fit.height > 0) {
            const double inset = std::clamp(static_cast<double>(style.safeAreaInset), 0.0, 0.45);
            const double dx = fit.width * inset, dy = fit.height * inset;
            ctx->SetStrokePaint(style.safeAreaColor);
            ctx->SetStrokeWidth(1.0);
            ctx->SetLineDash(UCDashPattern({4.0, 4.0}));
            ctx->DrawRectangle(Rect2Dd(fit.x + dx, fit.y + dy, fit.width - 2 * dx, fit.height - 2 * dy));
            ctx->SetLineDash(UCDashPattern());
        }
        ctx->PopState();
    } else {
        // No-signal placeholder
        const std::string msg = GetStageMessage();
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(videoRect.x, videoRect.y, videoRect.width, videoRect.height));
        ctx->SetFontSize(14);
        ctx->SetTextPaint(Color(160, 160, 160));
        // Centred in the stage whatever its length: at a fixed 50 px left of
        // the middle, only the English "Buffering..." sat in the middle.
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        // A reason is a sentence or two: on as many lines as it takes, clear
        // of the edges and of the bar
        const int barH = style.showControls ? controlBarRect.height : 0;
        ctx->SetTextWrap(TextWrap::WrapWordChar);
        const int textW = std::max(1, videoRect.width - 4 * kPadding);
        const int stageH = std::max(1, videoRect.height - barH);
        int buttonH = 0;
        if (offersInstall) {
            // Under the text, the two centred together
            auto layout = ctx->CreateTextLayout(msg, false);
            FontStyle font;
            font.fontSize = 14;
            layout->SetFontStyle(font);
            layout->SetWrap(TextWrap::WrapWordChar);
            layout->SetExplicitWidth(textW);
            const int textH = static_cast<int>(std::ceil(layout->GetLayoutSize().height));
            buttonH = kInstallHeight + kPadding;
            if (textH + buttonH <= stageH)
                installRect = Rect2Di(videoRect.x + (videoRect.width - kInstallWidth) / 2,
                                      videoRect.y + (stageH + textH - buttonH) / 2 + kPadding,
                                      kInstallWidth, kInstallHeight);
            else
                buttonH = 0;
        }
        ctx->DrawTextInRect(msg, Rect2Dd(videoRect.x + 2 * kPadding, videoRect.y, textW,
                                         std::max(1, stageH - buttonH)));
        ctx->PopState();
        if (buttonH > 0) DrawInstallButton(ctx);
    }
}

void UltraCanvasVideoPlayerElement::DrawControlBar(IRenderContext* ctx) {
    ctx->DrawFilledRectangle(Rect2Dd(controlBarRect.x, controlBarRect.y,
                                     controlBarRect.width, controlBarRect.height),
                             style.controlBarColor, 0.0f, Color(0, 0, 0, 0), 0);

    // With no media loaded, or none that plays, the transport bar is inert:
    // draw every control in the muted "disabled" colour and skip the progress
    // fill / seek knob. OnEvent ignores control interactions in the same state.
    const bool loaded = IsPlayable();
    const Color iconCol  = loaded ? (hoverPlay ? style.iconHoverColor : style.iconColor)
                                  : style.disabledColor;
    const Color fillCol  = loaded ? style.progressFillColor : style.disabledColor;
    const Color knobCol  = loaded ? style.knobColor : style.disabledColor;
    const Color textCol  = loaded ? style.textColor : style.disabledColor;

    // Play / Pause icon
    int cx = playButtonRect.x + playButtonRect.width / 2;
    int cy = playButtonRect.y + playButtonRect.height / 2;
    int r = playButtonRect.width / 3;
    ctx->SetFillPaint(iconCol);
    if (player->IsPlaying()) {
        int bw = r / 2, gap = bw / 2;
        ctx->FillRectangle(Rect2Dd(cx - gap - bw, cy - r, bw, r * 2));
        ctx->FillRectangle(Rect2Dd(cx + gap, cy - r, bw, r * 2));
    } else {
        std::vector<Point2Dd> tri = {
            Point2Dd(cx - r * 0.6, cy - r), Point2Dd(cx - r * 0.6, cy + r),
            Point2Dd(cx + r, cy)
        };
        ctx->FillLinePath(tri);
    }

    // Seek bar
    ctx->DrawFilledRectangle(Rect2Dd(seekBarRect.x, seekBarRect.y, seekBarRect.width, seekBarRect.height),
                             style.progressTrackColor, 0.0f, Color(0, 0, 0, 0), seekBarRect.height / 2);
    double dur = player->GetDuration();
    double pos = player->GetPosition();
    float pct = (dur > 0.0) ? static_cast<float>(pos / dur) : 0.0f;
    pct = std::clamp(pct, 0.0f, 1.0f);
    int fillW = static_cast<int>(seekBarRect.width * pct);
    if (loaded && fillW > 0) {
        ctx->DrawFilledRectangle(Rect2Dd(seekBarRect.x, seekBarRect.y, fillW, seekBarRect.height),
                                 fillCol, 0.0f, Color(0, 0, 0, 0), seekBarRect.height / 2);
    }
    // No seek knob when nothing is loaded (there is nothing to scrub).
    if (loaded) {
        ctx->SetFillPaint(knobCol);
        ctx->FillCircle(Point2Dd(seekBarRect.x + fillW, seekBarRect.y + seekBarRect.height / 2), kSeekKnobR);
    }

    // Mute / volume icon (SVG, tinted via the icon-as-mask path)
    if (muteButtonRect.width > 0) {
        const std::string icon = player->IsMuted() ? "volume-x.svg" : "volume.svg";
        int isz = 18;
        Rect2Dd ir(muteButtonRect.x + (muteButtonRect.width - isz) / 2,
                   muteButtonRect.y + (muteButtonRect.height - isz) / 2, isz, isz);
        ctx->DrawMask(iconCol, VideoIconPath(icon), ir, ImageFitMode::Contain);
    }

    // Volume bar
    if (volumeBarRect.width > 0) {
        ctx->DrawFilledRectangle(Rect2Dd(volumeBarRect.x, volumeBarRect.y,
                                         volumeBarRect.width, volumeBarRect.height),
                                 style.progressTrackColor, 0.0f, Color(0, 0, 0, 0), volumeBarRect.height / 2);
        float v = player->IsMuted() ? 0.0f : player->GetVolume();
        int vw = static_cast<int>(volumeBarRect.width * v);
        if (vw > 0) {
            ctx->DrawFilledRectangle(Rect2Dd(volumeBarRect.x, volumeBarRect.y, vw, volumeBarRect.height),
                                     fillCol, 0.0f, Color(0, 0, 0, 0), volumeBarRect.height / 2);
        }
    }

    // Full screen, or back from it. Not greyed without a video: it is about
    // the player's place, and the way back has to be there.
    if (fullScreenRect.width > 0) {
        const int isz = 16;
        const Rect2Dd ir(fullScreenRect.x + (fullScreenRect.width - isz) / 2,
                         fullScreenRect.y + (fullScreenRect.height - isz) / 2, isz, isz);
        ctx->DrawMask(hoverFullScreen ? style.iconHoverColor : style.iconColor,
                      VideoIconPath(fullScreen ? "fullscreen-exit.svg" : "fullscreen.svg"), ir, ImageFitMode::Contain);
    }

    // Time label
    if (timeLabelRect.width > 0) {
        std::string label = FormatTime(pos) + " / " + FormatTime(dur);
        ctx->SetFontSize(11);
        ctx->SetTextPaint(textCol);
        ctx->SetTextAlignment(TextAlignment::Left);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect(label, Rect2Dd(timeLabelRect.x, timeLabelRect.y,
                                           timeLabelRect.width, timeLabelRect.height));
        ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
    }
}

bool UltraCanvasVideoPlayerElement::OnEvent(const UCEvent& event) {
    if (!IsVisible() || IsDisabled()) return false;
    Point2Di p = event.pointer;

    switch (event.type) {
        case UCEventType::MouseEnter:
            lastInteractionTime = NowSeconds();
            RequestRedraw();
            return true;

        case UCEventType::MouseLeave:
            hoverPlay = hoverFullScreen = hoverInstall = draggingSeek = draggingVolume = false;
            RequestRedraw();
            return true;

        case UCEventType::KeyDown:
            return HandleKey(event);

        case UCEventType::MouseDoubleClick: {
            // On the picture: full screen, or back. Its first press played or
            // paused, which is not what was meant: undone.
            if (!style.showFullScreenButton || event.button != UCMouseButton::Left) return false;
            lastInteractionTime = NowSeconds();
            if (!Hit(videoRect, p) || Hit(installRect, p) || (ControlsVisible() && Hit(controlBarRect, p))) return false;
            if (IsPlayable()) TogglePlayPause();
            RequestFullScreen(!fullScreen);
            return true;
        }

        case UCEventType::MouseDown: {
            if (event.button != UCMouseButton::Left) return false;
            // Seen to be pressed only while it is drawn.
            const bool barShown = ControlsVisible();
            lastInteractionTime = NowSeconds();
            if (barShown && Hit(fullScreenRect, p)) { RequestFullScreen(!fullScreen); return true; }
            if (Hit(installRect, p)) {
                UltraCanvasDesktopShell::LaunchProgram(kInstaller, { "--videos" });
                return true;
            }
            if (!IsPlayable()) {
                // Controls are disabled with nothing to play: swallow clicks on the
                // (greyed) bar so they don't fall through, but act on nothing.
                return ControlsVisible() && Hit(controlBarRect, p);
            }
            if (Hit(playButtonRect, p)) { TogglePlayPause(); return true; }
            if (muteButtonRect.width > 0 && Hit(muteButtonRect, p)) {
                player->SetMute(!player->IsMuted()); RequestRedraw(); return true;
            }
            if (Hit(seekBarRect, p)) {
                draggingSeek = true;
                // The release ends the scrub wherever it happens; uncaptured,
                // one off the player never arrived and the scrub stayed on.
                if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
                lastScrubSeekTime = NowSeconds();   // initial click seeks now; reset throttle
                pendingScrubSeek = false;
                float pct = std::clamp(static_cast<float>(p.x - seekBarRect.x) /
                                       std::max(1, seekBarRect.width), 0.0f, 1.0f);
                Seek(pct * player->GetDuration());
                return true;
            }
            if (volumeBarRect.width > 0 && Hit(volumeBarRect, p)) {
                draggingVolume = true;
                if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
                float pct = std::clamp(static_cast<float>(p.x - volumeBarRect.x) /
                                       std::max(1, volumeBarRect.width), 0.0f, 1.0f);
                player->SetVolume(pct); RequestRedraw();
                return true;
            }
            // Clicks on the control-bar background (anything not a control above)
            // must not toggle playback — consume them. Only the video surface
            // above the bar toggles. When controls are auto-hidden, the whole
            // surface is clickable.
            if (ControlsVisible() && Hit(controlBarRect, p)) return true;
            if (Hit(videoRect, p)) { TogglePlayPause(); return true; }
            return false;
        }

        case UCEventType::MouseMove: {
            lastInteractionTime = NowSeconds();
            // No hover highlight on the disabled (no-media) play button.
            bool nh = IsPlayable() && Hit(playButtonRect, p);
            if (nh != hoverPlay) { hoverPlay = nh; RequestRedraw(); }
            const bool nf = Hit(fullScreenRect, p);
            if (nf != hoverFullScreen) { hoverFullScreen = nf; RequestRedraw(); }
            const bool ni = Hit(installRect, p);
            if (ni != hoverInstall) { hoverInstall = ni; RequestRedraw(); }
            if (draggingSeek) {
                float pct = std::clamp(static_cast<float>(p.x - seekBarRect.x) /
                                       std::max(1, seekBarRect.width), 0.0f, 1.0f);
                double target = pct * player->GetDuration();
                pendingScrubSeconds = target;
                pendingScrubSeek = true;
                double now = NowSeconds();
                if (now - lastScrubSeekTime >= kScrubSeekIntervalSec) {
                    lastScrubSeekTime = now;
                    pendingScrubSeek = false;
                    Seek(target);                 // throttled: at most one per interval
                } else {
                    RequestRedraw();              // keep the knob tracking the cursor
                }
                return true;
            }
            if (draggingVolume) {
                float pct = std::clamp(static_cast<float>(p.x - volumeBarRect.x) /
                                       std::max(1, volumeBarRect.width), 0.0f, 1.0f);
                player->SetVolume(pct); RequestRedraw();
                return true;
            }
            return false;
        }

        case UCEventType::MouseUp: {
            // Always land the exact release position, even if the last move fell
            // inside the throttle window.
            if (draggingSeek && pendingScrubSeek) {
                pendingScrubSeek = false;
                Seek(pendingScrubSeconds);
            }
            // A release that ended a drag was the player's; any other goes on
            // to the elements around it.
            const bool endedDrag = draggingSeek || draggingVolume;
            draggingSeek = draggingVolume = false;
            return endedDrag;
        }

        default:
            return false;
    }
}

bool UltraCanvasVideoPlayerElement::HandleKey(const UCEvent& event) {
    if (!fullScreen || event.ctrl || event.alt || event.meta) return false;
    if (event.virtualKey == UCKeys::Escape || event.virtualKey == UCKeys::F11) {
        RequestFullScreen(false);
        return true;
    }
    if (!IsPlayable()) return false;
    const double duration = player->GetDuration();
    switch (event.virtualKey) {
        case UCKeys::Space:
            TogglePlayPause();
            break;
        case UCKeys::Left:
            Seek(std::max(0.0, player->GetPosition() - kKeySeekSec));
            break;
        case UCKeys::Right:
            Seek(duration > 0.0 ? std::min(duration, player->GetPosition() + kKeySeekSec)
                                : player->GetPosition() + kKeySeekSec);
            break;
        default:
            return false;
    }
    lastInteractionTime = NowSeconds();     // the bar shows where it went
    RequestRedraw();
    return true;
}

// ===== THE THEME =====
VideoPlayerStyle VideoPlayerStyle::FromTheme(const UltraCanvasTheme& theme, const VideoPlayerStyle& base) {
    VideoPlayerStyle s = base;
    const ThemeRoles& r = theme.roles;
    s.backgroundColor = theme.Role("video-player.stage", base.backgroundColor);
    s.controlBarColor = theme.Role("video-player.control-bar", base.controlBarColor);
    s.progressFillColor = r.accent;
    s.iconHoverColor = r.accent;
    return s;
}
} // namespace UltraCanvas

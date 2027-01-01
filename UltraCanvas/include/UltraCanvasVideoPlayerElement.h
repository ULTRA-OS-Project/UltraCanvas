// include/UltraCanvasVideoPlayerElement.h
// Composite UI control wrapping UltraCanvasVideoPlayer: video surface + transport bar
// Version: 0.3.1 - onEnded comes on the UI thread, from the event loop, and only for the clip that is still loaded:
//                  a listener may load the next one in it
// Version: 0.3.0 - full screen: VideoPlayerStyle::showFullScreenButton (a button in the bar, a double click on
//                  the picture), onFullScreenRequested asks the host for the screen, SetFullScreen says it has it;
//                  the keys of a player that has it (Escape, F11, Space, Left, Right)
// Version: 0.2.0 - VideoPlayerStyle::FromTheme, ApplyTheme: the player takes the theme's accent; a SetStyle by
//                  hand stops the following
// Version: 0.1.6
// Last Modified: 2026-12-31
// V0.1.6: VideoPlayerStyle::showSafeArea draws a dashed title-safe guide
//   (safeAreaInset of the picture in from each edge, safeAreaColor) over it;
//   zoomReferenceHeight makes a Pixels zoom relative to a picture of that
//   height (a proxy file's zoom agrees with the original's).
// V0.1.5: VideoPlayerStyle::videoFit (Contain, Cover, Pixels with zoomPercent)
//   and videoInset place the picture as a host's own frame surface does, so a
//   player shown in its place puts the picture where the surface had it.
// V0.1.4: LoadFrom* resets the per-file frame state; HasVideoFrame() reports
//   whether a frame of the current source has been shown yet (hosts use it to
//   request a still frame explicitly when the load-time preroll delivered none).
// V0.1.3: The transport bar is drawn greyed out and stops responding to input
//   when no media is loaded (VideoPlayerStyle::disabledColor).
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasVideoPlayer.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasTimer.h"
#include <atomic>
#include <string>
#include <memory>
#include <functional>

namespace UltraCanvas {

// Where the picture goes in the element: fitted whole (Contain, letterboxed),
// filling the element (Cover, cropped), or at a zoom of its own pixels
// (Pixels) - what a viewer's Fit menu offers
enum class VideoPlayerFit { Contain, Cover, Pixels };

// ===== VISUAL STYLE =====
struct VideoPlayerStyle {
    Color backgroundColor = Color(16, 16, 16);          // letterbox / no-signal fill
    VideoPlayerFit videoFit = VideoPlayerFit::Contain;
    float zoomPercent = 100.0f;                         // Pixels: the frame's own pixels, in percent
    int   zoomReferenceHeight = 0;                      // Pixels: percent of a picture this high instead (0 = the frame's own)
    int   videoInset = 0;                               // the picture's distance from the element's edges
    // A dashed title-safe guide over the picture, safeAreaInset of its
    // width and height in from each edge: what an editor's viewer shows
    bool  showSafeArea = false;
    float safeAreaInset = 0.05f;
    Color safeAreaColor = Color(255, 255, 255, 60);
    Color controlBarColor = Color(0, 0, 0, 160);        // translucent overlay
    Color progressTrackColor = Color(90, 90, 90);
    Color progressFillColor = Color(0, 150, 230);
    Color knobColor = Colors::White;
    Color textColor = Color(235, 235, 235);
    Color iconColor = Color(235, 235, 235);
    Color iconHoverColor = Color(0, 170, 255);
    Color disabledColor = Color(110, 110, 110);   // controls when no media is loaded

    int   controlBarHeight = 40;
    int   buttonSize = 28;
    int   sliderHeight = 5;
    bool  showVolumeSlider = true;
    bool  showTimeLabels = true;
    bool  autoHideControls = true;     // fade the bar out while playing + idle
    bool  showControls = true;
    bool  showFullScreenButton = false;   // at the bar's end, and a double click on the picture: onFullScreenRequested
    int   targetFps = 30;              // frame-pull / redraw cadence

    // A player is a dark stage with a translucent bar whatever the window:
    // the theme gives it the accent for the progress fill and the hovered
    // icons; the stage and the bar are the element roles
    // "video-player.stage" and "video-player.control-bar" where a theme
    // names them, else the base's own
    static VideoPlayerStyle FromTheme(const UltraCanvasTheme& theme, const VideoPlayerStyle& base);
    static VideoPlayerStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, VideoPlayerStyle()); }
    static VideoPlayerStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
};

// ===== VIDEO PLAYER UI ELEMENT =====
class UltraCanvasVideoPlayerElement : public UltraCanvasUIElement {
public:
    UltraCanvasVideoPlayerElement(const std::string& identifier = "VideoPlayer",
                                  long x = 0, long y = 0, long w = 640, long h = 400);
    ~UltraCanvasVideoPlayerElement() override;

    // ===== SOURCE =====
    bool LoadFromFile(const std::string& filePath);
    bool LoadFromUrl(const std::string& url);

    // Opens the platform's native open dialog pre-filled with video filters.
    void ShowOpenDialog();

    // Lets go of the loaded clip: playback stops and the decoder releases the
    // file, which is what frees it for renaming, replacing or deleting (on
    // Windows an open handle refuses all three). Stop() alone does not - it
    // parks the pipeline on the same still-open source. The element stays
    // usable: a later LoadFrom* loads again.
    void Unload();

    // ===== TRANSPORT =====
    void Play();
    void Pause();
    void Stop();
    void Seek(double seconds);
    void TogglePlayPause();

    // ===== FULL SCREEN =====
    // A player does not take the screen itself: with
    // VideoPlayerStyle::showFullScreenButton the button in the bar, a double
    // click on the picture and, while it has the screen, Escape and F11 call
    // onFullScreenRequested with what is wanted. The host then lays the
    // player over its window (and makes that full screen), or puts it back,
    // and says so with SetFullScreen: the button's icon follows, and the
    // player takes the keyboard while it has the screen - Space plays and
    // pauses, Left and Right go 5 seconds back and on. Called from within the
    // player's event: a host that moves the player to another container does
    // it once the event is over (PostToUIThread).
    void SetFullScreen(bool on);
    bool IsFullScreen() const { return fullScreen; }
    std::function<void(bool on)> onFullScreenRequested;

    // ===== STYLE =====
    void SetStyle(const VideoPlayerStyle& s);
    void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(VideoPlayerStyle::FromTheme(theme, style)); }
    const VideoPlayerStyle& GetStyle() const { return style; }

    // ===== ACCESS =====
    std::shared_ptr<UltraCanvasVideoPlayer> GetPlayer() const { return player; }
    // A decoded frame of the *current* source has been uploaded to the surface
    // (LoadFrom* resets this). While false the surface shows the placeholder.
    bool HasVideoFrame() const { return haveFrame; }

    // ===== EVENTS =====
    std::function<void()> onPlay;
    std::function<void()> onPause;
    std::function<void()> onStop;
    std::function<void(double)> onSeek;
    // The clip ran to its end. On the UI thread, after the player is done with
    // it: loading the next clip here, or destroying the player, is fine. Not
    // called when another source was loaded, or this one played again, by then.
    std::function<void()> onEnded;
    std::function<void(const std::string& filePath)> onFileOpened;
    std::function<void()> onOpenCancelled;

    // ===== UIElement OVERRIDES =====
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;
    // The keys go to a player that has the whole screen.
    bool AcceptsFocus() const override { return fullScreen; }

private:
    std::shared_ptr<UltraCanvasVideoPlayer> player;
    VideoPlayerStyle style;

    // Which source this is, counted up by every load and unload; -1 once the
    // element is gone. Shared with the reports of the player's threads, which
    // can outlive both.
    const std::shared_ptr<std::atomic<int>> sourceTurn = std::make_shared<std::atomic<int>>(0);

    // Frame upload target. Re-inited when frame dimensions change.
    std::shared_ptr<UCPixmap> framePixmap;
    UCVideoFramePtr shownFrame;        // keeps the uploaded frame alive
    bool haveFrame = false;
    int  frameW = 0, frameH = 0;
    int  lastShownSecond = -1;         // OnFrameTick early-out: last second drawn

    // Frame/redraw timer (main thread)
    TimerId frameTimerId = InvalidTimerId;

    // Scrub-seek throttle: coalesce per-MouseMove seeks to one per interval (the
    // backend flushes the audio sink per seek; a storm stalls its clock). The
    // last target is held and applied on MouseUp / next eligible tick.
    bool   pendingScrubSeek = false;
    double pendingScrubSeconds = 0.0;
    double lastScrubSeekTime = 0.0;

    // Cached hit-test regions
    Rect2Di videoRect;
    Rect2Di controlBarRect;
    Rect2Di playButtonRect;
    Rect2Di seekBarRect;
    Rect2Di volumeBarRect;
    Rect2Di muteButtonRect;
    Rect2Di timeLabelRect;
    Rect2Di fullScreenRect;

    bool fullScreen = false;
    bool hoverFullScreen = false;
    bool draggingSeek = false;
    bool draggingVolume = false;
    bool hoverPlay = false;
    double lastInteractionTime = 0.0;

    void HookPlayerCallbacks();
    void LetGoOfSource();              // the decoder stops; its reports still on the way are dropped
    void ResetFrameState();            // per-source state, cleared by LoadFrom*
    void Relayout();
    void StartFrameTimer();
    void StopFrameTimer();
    void OnFrameTick();
    void UploadCurrentFrame();
    void DrawVideoSurface(IRenderContext* ctx);
    void DrawControlBar(IRenderContext* ctx);
    bool ControlsVisible() const;
    void RequestFullScreen(bool on);
    bool HandleKey(const UCEvent& event);
    static std::string FormatTime(double seconds);
    static Rect2Di FitContain(const Rect2Di& dst, int srcW, int srcH);
};

// ===== FACTORIES =====
inline std::shared_ptr<UltraCanvasVideoPlayerElement> CreateVideoPlayer(
        const std::string& identifier, long x, long y, long w, long h) {
    return UltraCanvasUIElementFactory::Create<UltraCanvasVideoPlayerElement>(identifier, x, y, w, h);
}

inline std::shared_ptr<UltraCanvasVideoPlayerElement> CreateVideoPlayerFromFile(
        const std::string& identifier, long x, long y, long w, long h,
        const std::string& filePath) {
    auto el = CreateVideoPlayer(identifier, x, y, w, h);
    el->LoadFromFile(filePath);
    return el;
}

} // namespace UltraCanvas

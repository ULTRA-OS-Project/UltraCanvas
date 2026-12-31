// include/UltraCanvasVideoRecorderElement.h
// Composite UI control wrapping UltraCanvasVideoRecorder: camera preview + REC controls
// Version: 0.4.2 - every callback comes on the UI thread
// Version: 0.4.1 - GetCameraLabel says "Default camera" in the person's language
// Version: 0.4.0 - two fingers on the preview zoom a camera that can (VideoRecorderStyle::pinchZoomLimit,
//                  onZoomChanged)
// Version: 0.3.0 - VideoRecorderStyle::previewFit (the camera filling the element) and cornerRadius; no bar
//                  when nothing in it is shown
// Version: 0.2.0 - VideoRecorderStyle::FromTheme, ApplyTheme: the recorder takes the theme's danger; a SetStyle
//                  by hand stops the following
// Version: 0.1.1
// Last Modified: 2026-12-31
// V0.1.1: Expose onError so hosts can surface camera/pipeline failures (a silent
//   backend error otherwise leaves a stale status message on screen).
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasVideoRecorder.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasTimer.h"
#include <atomic>
#include <string>
#include <memory>
#include <functional>
#include <thread>

namespace UltraCanvas {

// ===== VISUAL STYLE =====
struct VideoRecorderStyle {
    Color backgroundColor = Color(16, 16, 16);
    Color controlBarColor = Color(0, 0, 0, 160);
    Color recordButtonColor = Color(220, 30, 30);
    Color recordingPulseColor = Color(255, 90, 90);
    Color textColor = Color(235, 235, 235);
    Color iconColor = Color(235, 235, 235);
    Color disabledColor = Color(120, 120, 120);

    int   controlBarHeight = 44;
    int   buttonSize = 34;
    bool  showElapsedTime = true;
    bool  showCameraSelect = true;
    // Preview-only consumers turn the record affordance off. A QR scanner, for
    // instance, opens the camera but must never write a file — leaving a record
    // button on screen would offer the user the one action the feature exists
    // to avoid. Clearing this removes the button from the layout, the drawing
    // and the hit test, not just the paint.
    bool  showRecordButton = true;
    int   targetFps = 30;

    // How the camera's picture sits in the element: Contain shows all of it,
    // with the stage at its sides; Cover fills the element and cuts off what
    // does not fit - a phone's viewfinder. The frames of GetPreviewFrame are
    // whole either way.
    ImageFitMode previewFit = ImageFitMode::Contain;
    // The element's rounded corners.
    float cornerRadius = 0.0f;

    // Two fingers moved apart on the preview zoom the camera, where it can
    // (UltraCanvasVideoRecorder::GetMaxZoom), as far as this: beyond some ten
    // times a phone's camera only enlarges its pixels. 1.0: they do nothing.
    double pinchZoomLimit = 10.0;

    // The bar at the bottom is there for what is in it: with the record
    // button, the elapsed time and the camera list all off, there is none.
    bool  HasControlBar() const { return showRecordButton || showElapsedTime || showCameraSelect; }

    // A recorder is a dark stage with a translucent bar whatever the
    // window: the theme gives it danger for the record button; the stage
    // and the bar are the element roles "video-recorder.stage" and
    // "video-recorder.control-bar" where a theme names them, else the
    // base's own
    static VideoRecorderStyle FromTheme(const UltraCanvasTheme& theme, const VideoRecorderStyle& base);
    static VideoRecorderStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, VideoRecorderStyle()); }
    static VideoRecorderStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
};

// ===== VIDEO RECORDER UI ELEMENT =====
class UltraCanvasVideoRecorderElement : public UltraCanvasUIElement {
public:
    UltraCanvasVideoRecorderElement(const std::string& identifier = "VideoRecorder",
                                    long x = 0, long y = 0, long w = 640, long h = 420);
    ~UltraCanvasVideoRecorderElement() override;

    // ===== SESSION =====
    // Open the camera. live=true starts the moving preview immediately; live=false
    // grabs a single frame and holds it as a frozen still (switch to the live feed
    // later with SetPreviewLive(true), or by starting a recording).
    bool OpenCamera(bool live = true);
    void CloseCamera();

    // Switch a frozen still preview to the live feed (or back). No-op unless the
    // camera is currently open.
    void SetPreviewLive(bool live);
    bool IsPreviewLive() const { return previewLive; }

    // ===== TRANSPORT =====
    void StartRecording();
    void PauseRecording();
    void ResumeRecording();
    void StopRecording();
    void ToggleRecording();

    // Opens the native save dialog and records to the chosen path.
    void ShowSaveDialog();

    // ===== CONFIG =====
    void SetConfig(const VideoCaptureConfig& cfg);
    const VideoCaptureConfig& GetConfig() const;
    void SetOutputPath(const std::string& path);
    void SetCamera(const std::string& deviceId);

    // Select a camera by backend id (empty = system default) and update the
    // on-screen label. If the preview is already live (and not mid-recording),
    // it is restarted on the newly chosen device.
    void SelectCamera(const std::string& deviceId, const std::string& displayLabel);
    // The camera's name as the selector shows it.
    std::string GetCameraLabel() const;

    // ===== STYLE =====
    void SetStyle(const VideoRecorderStyle& s);
    void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(VideoRecorderStyle::FromTheme(theme, style)); }
    const VideoRecorderStyle& GetStyle() const { return style; }

    // ===== ACCESS =====
    std::shared_ptr<UltraCanvasVideoRecorder> GetRecorder() const { return recorder; }

    // ===== EVENTS =====
    // On the UI thread, all of them: what the camera reports on a thread of its
    // own comes with the event loop's next turn.
    std::function<void()> onRecordStarted;
    std::function<void()> onRecordStopped;
    std::function<void(const std::string& filePath)> onSaved;
    std::function<void(CameraPermission)> onPermissionChanged;
    std::function<void(const std::string& message)> onError;
    // The person zoomed with two fingers, to this factor; SetZoom of the
    // recorder does not call it.
    std::function<void(double factor)> onZoomChanged;

    // ===== UIElement OVERRIDES =====
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;

private:
    // What the camera's threads ask of the element: whose thread it is, whether
    // it is still there, and which opening of the camera they speak of
    const std::thread::id uiThread = std::this_thread::get_id();
    const std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    std::atomic<int> cameraTurn{0};
    void OnUIThread(std::function<void()> task);

    std::shared_ptr<UltraCanvasVideoRecorder> recorder;
    VideoRecorderStyle style;

    std::shared_ptr<UCPixmap> framePixmap;
    UCVideoFramePtr shownFrame;
    bool haveFrame = false;
    int  frameW = 0, frameH = 0;

    TimerId frameTimerId = InvalidTimerId;
    bool pulseOn = false;
    bool previewLive = true;   // false: hold the first grabbed frame as a still
    // A pinch in progress: the event's scale and the zoom it began from
    bool pinching = false;
    double pinchBaseScale = 1.0;
    double pinchBaseZoom = 1.0;

    Rect2Di videoRect;
    Rect2Di controlBarRect;
    Rect2Di recordButtonRect;
    Rect2Di timeLabelRect;
    Rect2Di cameraSelectRect;

    std::string currentCameraLabel;                 // empty: the default camera
    std::shared_ptr<class UltraCanvasMenu> cameraPopupMenu;

    void HookRecorderCallbacks();
    void Relayout();
    void StartFrameTimer();
    void StopFrameTimer();
    void OnFrameTick();
    void UploadPreviewFrame();
    void DrawVideoSurface(IRenderContext* ctx);
    void DrawControlBar(IRenderContext* ctx);
    void OpenCameraPicker();
    bool HandlePinch(const UCEvent& event);
    static std::string FormatTime(double seconds);
    static Rect2Di FitPreview(const Rect2Di& dst, int srcW, int srcH, ImageFitMode fit);
};

// ===== FACTORIES =====
inline std::shared_ptr<UltraCanvasVideoRecorderElement> CreateVideoRecorder(
        const std::string& identifier, long x, long y, long w, long h) {
    return UltraCanvasUIElementFactory::Create<UltraCanvasVideoRecorderElement>(identifier, x, y, w, h);
}

} // namespace UltraCanvas

// libspecific/Video/VideoBackendAVFoundation.mm
// AVFoundation-backed video backend (macOS and iOS platform-native).
// Objective-C++. Compiled with -fobjc-arc when ULTRACANVAS_ENABLE_VIDEO is ON
// and the platform is macOS or iOS; otherwise the null backend is used.
//
// iOS uses it as it is - every class here is in the iOS SDK - with two
// additions: a player with sound takes the app's audio session for playback
// when it starts (OS/iOS/UltraCanvasiOSAudioSession.h), so it is heard with
// the silent switch on, and gives it back when it is torn down; and the app's
// Info.plist names why it uses the camera and microphone, without which iOS
// ends an app that opens them (OS/iOS/packaging/Info.plist.in).
//
//   Playback : AVPlayer + AVPlayerItemVideoOutput. AVPlayer renders the audio
//              track itself, so A/V stays in sync against its clock; we pull
//              BGRA frames on a display-rate GCD timer.
//   Capture  : AVCaptureSession with an AVCaptureVideoDataOutput (live preview)
//              and an AVCaptureMovieFileOutput (records video + audio to file).
//
// Version: 0.4.1
// Last Modified: 2026-12-29
// V0.4.1: Closing the camera waits for the frame being delivered and drops what a
//   recording still had to say: either could reach a session that was gone, and crash.
// V0.4.0: the open camera's light, and on iOS its zoom (SetTorch, SetZoom).
// V0.3.0: iOS: the camera's picture is upright however the phone is held, in the preview
//   and in a recording (the capture connections follow the interface's orientation).
// V0.2.1: Closing a player waits for the frame being fetched and drops an end-of-clip
//   notice still on its way: either could run on in a player that was gone, and crash.
// V0.2.0: iOS. A player with sound holds the app's audio session (Playback)
//   from its first Play() until its teardown.
// V0.1.3: Native fast poster-frame grab. AVFBackend now implements GrabThumbnail
//   via AVAssetImageGenerator (synchronous, no playback / audio device), so video
//   thumbnails no longer fall back to the generic decode-session path that spins
//   up an AVPlayer and can wait up to 8s per clip. Turns each grab into ~50-200ms
//   (e.g. the Album demo's video posters), returning null on failure so the
//   generic fallback still applies.
// V0.1.2: Camera capture adapts to any camera mode. The session preset is chosen from
//   a graceful fallback chain (a tier near the requested height, else High/Medium/Low)
//   instead of hard-pinning 1280x720, and frame conversion defensively refuses any
//   non-BGRA pixel buffer. Resolution/stride are already read from the pixel buffer.
// Author: UltraCanvas Framework

#include "IVideoBackend.h"
#include "VideoCallbackGate.h"
#if defined(ULTRACANVAS_IOS)
#include "../../OS/iOS/UltraCanvasiOSAudioSession.h"
#endif

#import <AVFoundation/AVFoundation.h>
#import <CoreVideo/CoreVideo.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreGraphics/CoreGraphics.h>
#if defined(ULTRACANVAS_IOS)
#import <UIKit/UIKit.h>   // the interface's orientation
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>

namespace UltraCanvas {

namespace {

// Build a UCVideoFrame (packed BGRA) from a CoreVideo pixel buffer.
UCVideoFramePtr FrameFromPixelBuffer(CVPixelBufferRef pb, double pts) {
    if (!pb) return nullptr;
    // We only fast-path packed 32-bit BGRA (what capture + decode both request). A
    // planar YUV buffer would make the w*4 row copy read garbage / out of bounds, so
    // refuse anything else rather than corrupt memory.
    if (CVPixelBufferGetPixelFormatType(pb) != kCVPixelFormatType_32BGRA) return nullptr;
    CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
    const int w = (int)CVPixelBufferGetWidth(pb);
    const int h = (int)CVPixelBufferGetHeight(pb);
    const int srcStride = (int)CVPixelBufferGetBytesPerRow(pb);
    const uint8_t* base = (const uint8_t*)CVPixelBufferGetBaseAddress(pb);

    UCVideoFramePtr frame;
    if (base && w > 0 && h > 0) {
        frame = std::make_shared<UCVideoFrame>();
        VideoFrameInfo fi;
        fi.width = w; fi.height = h;
        fi.pixelFormat = VideoPixelFormat::BGRA32;
        fi.stride = w * 4;
        fi.pts = pts;
        auto& out = frame->MutableData();
        out.resize((size_t)fi.stride * h);
        for (int y = 0; y < h; ++y) {
            memcpy(out.data() + (size_t)y * fi.stride,
                   base + (size_t)y * srcStride, (size_t)w * 4);
        }
        frame->SetInfo(fi);
    }
    CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
    return frame;
}

// Build a UCVideoFrame (packed BGRA) from a CGImage — the poster / thumbnail
// path (AVAssetImageGenerator hands back a CGImage, not a pixel buffer). Matches
// FrameFromPixelBuffer's layout exactly: tightly packed, stride = w*4, byte order
// B,G,R,A (kCGImageAlphaPremultipliedFirst | ByteOrder32Little), so the downstream
// FitWithin() / SaveFrameAsQoi() read the channels correctly.
UCVideoFramePtr FrameFromCGImage(CGImageRef img, double pts) {
    if (!img) return nullptr;
    const int w = (int)CGImageGetWidth(img);
    const int h = (int)CGImageGetHeight(img);
    if (w <= 0 || h <= 0) return nullptr;

    const size_t stride = (size_t)w * 4;
    auto frame = std::make_shared<UCVideoFrame>();
    VideoFrameInfo fi;
    fi.width = w; fi.height = h;
    fi.pixelFormat = VideoPixelFormat::BGRA32;
    fi.stride = (int)stride;
    fi.pts = pts;
    auto& out = frame->MutableData();
    out.resize(stride * (size_t)h);

    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    if (!cs) return nullptr;
    CGContextRef ctx = CGBitmapContextCreate(
        out.data(), (size_t)w, (size_t)h, 8, stride, cs,
        static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst) | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(cs);
    if (!ctx) return nullptr;

    // A raw CGBitmapContext is NOT pre-flipped (unlike a UIKit/AppKit context):
    // its data buffer's first scanline already maps to the top of the image, so
    // drawing the upright CGImage with an identity CTM yields an upright
    // top-to-bottom buffer — matching UCVideoFrame's row order. No flip needed
    // (flipping the CTM here would store it upside-down).
    CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), img);
    CGContextRelease(ctx);

    frame->SetInfo(fi);
    return frame;
}

} // namespace
} // namespace UltraCanvas

// ===== ObjC delegate helpers (file scope) =====

@interface UCAVFrameDelegate : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate>
@property (nonatomic, copy) void (^onFrame)(CVPixelBufferRef, double);
@end

@implementation UCAVFrameDelegate
- (void)captureOutput:(AVCaptureOutput *)output
  didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer
         fromConnection:(AVCaptureConnection *)connection {
    if (!self.onFrame) return;
    CVImageBufferRef pb = CMSampleBufferGetImageBuffer(sampleBuffer);
    CMTime t = CMSampleBufferGetPresentationTimeStamp(sampleBuffer);
    double pts = CMTIME_IS_VALID(t) ? CMTimeGetSeconds(t) : 0.0;
    if (pb) self.onFrame(pb, pts);
}
@end

@interface UCAVRecordDelegate : NSObject <AVCaptureFileOutputRecordingDelegate>
@property (nonatomic, copy) void (^onStart)(void);
@property (nonatomic, copy) void (^onFinish)(NSError *);
@end

@implementation UCAVRecordDelegate
- (void)captureOutput:(AVCaptureFileOutput *)output
didStartRecordingToOutputFileAtURL:(NSURL *)fileURL
      fromConnections:(NSArray<AVCaptureConnection *> *)connections {
    if (self.onStart) self.onStart();
}
- (void)captureOutput:(AVCaptureFileOutput *)output
didFinishRecordingToOutputFileAtURL:(NSURL *)outputFileURL
      fromConnections:(NSArray<AVCaptureConnection *> *)connections
                error:(NSError *)error {
    if (self.onFinish) self.onFinish(error);
}
@end

namespace UltraCanvas {

namespace {

// ---- Decode session -------------------------------------------------------

class AVFDecodeSession : public IVideoDecodeSession {
public:
    explicit AVFDecodeSession(const std::string& source) : sourceStr(source) {}
    ~AVFDecodeSession() override { Teardown(); }

    bool Build() {
        NSString* s = [NSString stringWithUTF8String:sourceStr.c_str()];
        NSURL* url = [s containsString:@"://"] ? [NSURL URLWithString:s]
                                               : [NSURL fileURLWithPath:s];
        if (!url) return false;

        item = [AVPlayerItem playerItemWithURL:url];
        if (!item) return false;

        NSDictionary* attrs = @{
            (id)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA)
        };
        videoOutput = [[AVPlayerItemVideoOutput alloc] initWithPixelBufferAttributes:attrs];
        [item addOutput:videoOutput];

        player = [AVPlayer playerWithPlayerItem:item];
        player.volume = 1.0f;

        // End-of-stream notification (block-based; token removed on teardown).
        // Removing the token does not take back a block already waiting on the
        // main queue, so the block asks whether there is still a session.
        AVFDecodeSession* self_ = this;
        const std::shared_ptr<std::atomic<bool>> stillAlive = alive;
        endObserver = [[NSNotificationCenter defaultCenter]
            addObserverForName:AVPlayerItemDidPlayToEndTimeNotification
                        object:item
                         queue:[NSOperationQueue mainQueue]
                    usingBlock:^(NSNotification* note) {
            if (!*stillAlive) return;
            if (self_->looping) {
                [self_->player seekToTime:kCMTimeZero];
                [self_->player play];
            } else if (self_->onEnded) {
                self_->onEnded();
            }
        }];

        StartFrameTimer();
        return true;
    }

    bool Play() override {
#if defined(ULTRACANVAS_IOS)
        if (!holdsAudioSession && !audioDisabled)
            holdsAudioSession = iOSAudioSessionAcquire(iOSAudioUse::Playback);
#endif
        [player play]; player.rate = rate; return true;
    }
    // OpenDecoder's disableAudio: the player is muted and takes no audio
    // session, so a silent preview does not stop the user's music.
    void DisableAudio() {
#if defined(ULTRACANVAS_IOS)
        audioDisabled = true;
#endif
        SetMute(true);
    }
    bool Pause() override { [player pause]; return true; }
    bool Stop() override  { [player pause]; [player seekToTime:kCMTimeZero]; return true; }
    bool Seek(double seconds) override {
        CMTime t = CMTimeMakeWithSeconds(seconds, 600);
        [player seekToTime:t toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero];
        return true;
    }

    double GetPosition() const override {
        if (!player) return 0.0;
        double s = CMTimeGetSeconds(player.currentTime);
        return std::isfinite(s) ? s : 0.0;
    }
    double GetDuration() const override {
        if (!item) return 0.0;
        double s = CMTimeGetSeconds(item.duration);
        return std::isfinite(s) ? s : 0.0;
    }
    const VideoStreamInfo& GetStreamInfo() const override { return streamInfo; }

    void SetVolume(float v) override { if (player) player.volume = v; }
    void SetMute(bool mute) override { if (player) player.muted = mute ? YES : NO; }
    void SetLoop(bool loop) override { looping = loop; }
    void SetPlaybackRate(float r) override {
        rate = (r > 0.01f) ? r : 1.0f;
        if (player && player.rate != 0.0f) player.rate = rate;
    }

private:
    void StartFrameTimer() {
        timerQueue = dispatch_queue_create("ultracanvas.avf.decode", DISPATCH_QUEUE_SERIAL);
        dispatch_queue_set_specific(timerQueue, this, this, nullptr);   // OnTimerQueue
        frameTimer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, timerQueue);
        uint64_t intervalNs = (uint64_t)(NSEC_PER_SEC / 60);  // poll at 60 Hz
        dispatch_source_set_timer(frameTimer, DISPATCH_TIME_NOW, intervalNs, intervalNs / 10);
        AVFDecodeSession* self_ = this;
        dispatch_source_set_event_handler(frameTimer, ^{ self_->PullFrame(); });
        dispatch_resume(frameTimer);
    }

    bool OnTimerQueue() const { return dispatch_get_specific(this) == this; }

    void PullFrame() {
        if (!videoOutput || !item) return;
        // False after a callback below that closed this very session: nothing
        // of it may be touched then.
        const std::shared_ptr<std::atomic<bool>> stillAlive = alive;
        if (!infoReady && item.status == AVPlayerItemStatusReadyToPlay) {
            CGSize sz = item.presentationSize;
            streamInfo.width = (int)sz.width;
            streamInfo.height = (int)sz.height;
            streamInfo.duration = GetDuration();
            infoReady = true;
            if (onLoaded) onLoaded();
            if (!*stillAlive) return;
        }
        CMTime now = [item currentTime];
        if (![videoOutput hasNewPixelBufferForItemTime:now]) return;
        CMTime display;
        CVPixelBufferRef pb = [videoOutput copyPixelBufferForItemTime:now
                                                   itemTimeForDisplay:&display];
        if (!pb) return;
        double pts = CMTIME_IS_VALID(display) ? CMTimeGetSeconds(display) : GetPosition();
        if (auto f = FrameFromPixelBuffer(pb, pts)) {
            if (onFrame) onFrame(std::move(f));
        }
        CVPixelBufferRelease(pb);
    }

    void Teardown() {
        *alive = false;
        if (frameTimer) {
            // Cancelling only keeps the timer from firing again. A PullFrame()
            // already running goes on, on its own thread, with the player, the
            // item and the callbacks that go next - so it is waited for, as the
            // other backends join their threads. Not from inside one of its own
            // callbacks: that would wait for itself.
            dispatch_source_cancel(frameTimer);
            if (!OnTimerQueue()) dispatch_sync(timerQueue, ^{});
            frameTimer = nullptr;
        }
        if (endObserver) {
            [[NSNotificationCenter defaultCenter] removeObserver:endObserver];
            endObserver = nil;
        }
        if (player) [player pause];
        player = nil; item = nil; videoOutput = nil;
#if defined(ULTRACANVAS_IOS)
        if (holdsAudioSession) iOSAudioSessionRelease(iOSAudioUse::Playback);
        holdsAudioSession = false;
#endif
    }

    std::string sourceStr;
    AVPlayer* player = nil;
    AVPlayerItem* item = nil;
    AVPlayerItemVideoOutput* videoOutput = nil;
    id endObserver = nil;
    dispatch_queue_t timerQueue = nullptr;
    dispatch_source_t frameTimer = nullptr;
    // False once the session is being torn down; outlives it, for the blocks
    // that may still come.
    const std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    VideoStreamInfo streamInfo;
    std::atomic<bool> infoReady{false};
    bool looping = false;
    float rate = 1.0f;
#if defined(ULTRACANVAS_IOS)
    bool audioDisabled = false;
    bool holdsAudioSession = false;
#endif
};

// ---- Capture session ------------------------------------------------------

class AVFCaptureSession : public IVideoCaptureSession {
public:
    explicit AVFCaptureSession(const VideoCaptureParams& p) : params(p) {}
    ~AVFCaptureSession() override { Close(); }

    bool Open() override {
        if (session) return true;
        session = [[AVCaptureSession alloc] init];
        [session beginConfiguration];
        // Pick the first supported preset from a graceful fallback chain rather than
        // hard-pinning 1280x720: prefer a tier near the requested height, then step
        // down. AVCaptureSessionPresetHigh is always supported, so the session always
        // lands on a valid preset and adapts to whatever the camera provides (the
        // frame path reads the actual dimensions/stride).
        NSMutableArray<AVCaptureSessionPreset>* presets = [NSMutableArray array];
        if (params.height >= 1000) {
            // 1080p preset is macOS 10.15+; guard so it compiles/runs on older targets.
            if (@available(macOS 10.15, *)) [presets addObject:AVCaptureSessionPreset1920x1080];
        }
        [presets addObjectsFromArray:@[ AVCaptureSessionPreset1280x720,
                                        AVCaptureSessionPresetHigh,
                                        AVCaptureSessionPresetMedium,
                                        AVCaptureSessionPresetLow ]];
        for (AVCaptureSessionPreset p in presets) {
            if ([session canSetSessionPreset:p]) { session.sessionPreset = p; break; }
        }

        // ----- Camera input -----
        AVCaptureDevice* cam = nil;
        if (!params.cameraId.empty()) {
            NSString* uid = [NSString stringWithUTF8String:params.cameraId.c_str()];
            cam = [AVCaptureDevice deviceWithUniqueID:uid];
        }
        if (!cam) cam = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
        if (!cam) { Fail("No camera available"); return false; }

        NSError* err = nil;
        AVCaptureDeviceInput* camIn = [AVCaptureDeviceInput deviceInputWithDevice:cam error:&err];
        if (!camIn || ![session canAddInput:camIn]) { Fail("Cannot add camera input"); return false; }
        [session addInput:camIn];
        camera = cam;

        // ----- Mic input (optional) -----
        if (params.captureAudio) {
            AVCaptureDevice* mic = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeAudio];
            if (mic) {
                AVCaptureDeviceInput* micIn = [AVCaptureDeviceInput deviceInputWithDevice:mic error:&err];
                if (micIn && [session canAddInput:micIn]) [session addInput:micIn];
            }
        }

        // ----- Preview output -----
        frameDelegate = [[UCAVFrameDelegate alloc] init];
        // The blocks run on AVFoundation's threads and may still come after
        // Close(), so they hold the gate and not this session.
        const std::shared_ptr<VideoCallbackGate<AVFCaptureSession>> way =
            std::make_shared<VideoCallbackGate<AVFCaptureSession>>(this);
        gate = way;
        frameDelegate.onFrame = ^(CVPixelBufferRef pb, double pts) {
            way->Enter([&](AVFCaptureSession& self) {
                if (!self.onPreviewFrame) return;
                if (auto f = FrameFromPixelBuffer(pb, pts)) self.onPreviewFrame(std::move(f));
            });
        };
        dataOutput = [[AVCaptureVideoDataOutput alloc] init];
        dataOutput.videoSettings = @{
            (id)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA)
        };
        dataOutput.alwaysDiscardsLateVideoFrames = YES;
        previewQueue = dispatch_queue_create("ultracanvas.avf.preview", DISPATCH_QUEUE_SERIAL);
        [dataOutput setSampleBufferDelegate:frameDelegate queue:previewQueue];
        if ([session canAddOutput:dataOutput]) [session addOutput:dataOutput];

        // ----- Movie file output (records audio + video) -----
        movieOutput = [[AVCaptureMovieFileOutput alloc] init];
        if ([session canAddOutput:movieOutput]) [session addOutput:movieOutput];

        recordDelegate = [[UCAVRecordDelegate alloc] init];
        recordDelegate.onStart = ^{
            way->Enter([](AVFCaptureSession& self) { if (self.onStarted) self.onStarted(); });
        };
        recordDelegate.onFinish = ^(NSError* e) {
            way->Enter([&](AVFCaptureSession& self) {
                if (e && self.onError) self.onError(e.localizedDescription.UTF8String);
                if (self.onStopped) self.onStopped();
            });
        };

        [session commitConfiguration];
        FollowInterfaceOrientation();
        [session startRunning];
        opened = true;
        SetZoom(1.0);   // the device may still have the last session's
        return true;
    }

    void Close() override {
        recording = false;
        if (torchOn) SetTorch(false);
        camera = nil;
        if (orientationTimer) { dispatch_source_cancel(orientationTimer); orientationTimer = nil; }
        if (session) { [session stopRunning]; }
        // stopRunning ends the camera, not a frame that is being delivered, nor
        // the notice that a recording is finished, which comes later.
        if (gate) { gate->Close(); gate.reset(); }
        session = nil; dataOutput = nil; movieOutput = nil;
        frameDelegate = nil; recordDelegate = nil;
        opened = false;
    }
    bool IsOpen() const override { return opened; }

    bool Start() override {
        if (!opened && !Open()) return false;
        NSString* path = [NSString stringWithUTF8String:params.outputPath.c_str()];
        NSURL* url = [NSURL fileURLWithPath:path];
        [[NSFileManager defaultManager] removeItemAtURL:url error:nil];
        [movieOutput startRecordingToOutputFileURL:url recordingDelegate:recordDelegate];
        recording = true;
        startTime = CFAbsoluteTimeGetCurrent();
        return true;
    }
    bool Pause() override  { return false; }   // AVCaptureMovieFileOutput has no pause
    bool Resume() override { return false; }
    bool Stop() override {
        if (!recording) return false;
        recording = false;
        [movieOutput stopRecording];           // onFinish fires onStopped
        return true;
    }

    double GetElapsed() const override {
        return recording ? (CFAbsoluteTimeGetCurrent() - startTime) : 0.0;
    }
    const VideoCaptureParams& GetParams() const override { return params; }

    bool HasTorch() const override {
        return camera.hasTorch && [camera isTorchModeSupported:AVCaptureTorchModeOn];
    }
    bool SetTorch(bool on) override {
        if (!HasTorch()) return !on;
        if (![camera lockForConfiguration:nil]) return false;
        camera.torchMode = on ? AVCaptureTorchModeOn : AVCaptureTorchModeOff;
        [camera unlockForConfiguration];
        torchOn = on;
        return true;
    }
#if defined(ULTRACANVAS_IOS)
    // A Mac's camera has no zoom of its own to set
    double GetMaxZoom() const override { return camera ? std::max(1.0, (double)camera.maxAvailableVideoZoomFactor) : 1.0; }
    bool SetZoom(double factor) override {
        if (![camera lockForConfiguration:nil]) return false;
        camera.videoZoomFactor = std::clamp(factor, 1.0, GetMaxZoom());
        [camera unlockForConfiguration];
        return true;
    }
#endif

private:
    void Fail(const std::string& msg) { if (onError) onError(msg); }

    // A phone's camera gives its frames as the sensor lies in it: upright
    // with the home indicator on the right, and on their side when the phone
    // is held as phones are. The connections turn them to the way the
    // interface is shown, looked at twice a second while the camera is open -
    // iOS has no one event for every turn (from landscape to the other
    // landscape no size changes). Nothing to do on a Mac.
    void FollowInterfaceOrientation() {
#if defined(ULTRACANVAS_IOS)
        TurnUpright();
        orientationTimer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
        dispatch_source_set_timer(orientationTimer, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 2),
                                  NSEC_PER_SEC / 2, NSEC_PER_SEC / 20);
        // Cancelled in Close, on this same thread: never called after it
        dispatch_source_set_event_handler(orientationTimer, ^{ TurnUpright(); });
        dispatch_resume(orientationTimer);
#endif
    }

#if defined(ULTRACANVAS_IOS)
    // Main thread, as UIKit asks for.
    void TurnUpright() {
        UIInterfaceOrientation shownAs = UIInterfaceOrientationUnknown;
        for (UIScene* scene in [UIApplication sharedApplication].connectedScenes) {
            if ([scene isKindOfClass:[UIWindowScene class]]) {
                shownAs = ((UIWindowScene*)scene).interfaceOrientation;
                break;   // the application has one (Info.plist.in)
            }
        }
        AVCaptureVideoOrientation orientation = AVCaptureVideoOrientationPortrait;
        switch (shownAs) {
            case UIInterfaceOrientationPortraitUpsideDown: orientation = AVCaptureVideoOrientationPortraitUpsideDown; break;
            case UIInterfaceOrientationLandscapeLeft:      orientation = AVCaptureVideoOrientationLandscapeLeft; break;
            case UIInterfaceOrientationLandscapeRight:     orientation = AVCaptureVideoOrientationLandscapeRight; break;
            default:                                       break;
        }
        Turn([dataOutput connectionWithMediaType:AVMediaTypeVideo], orientation);
        // A file keeps the way up it was begun with
        if (!recording) Turn([movieOutput connectionWithMediaType:AVMediaTypeVideo], orientation);
    }

    static void Turn(AVCaptureConnection* connection, AVCaptureVideoOrientation orientation) {
        if (connection.isVideoOrientationSupported && connection.videoOrientation != orientation) {
            connection.videoOrientation = orientation;
        }
    }
#endif

    VideoCaptureParams params;
    dispatch_source_t orientationTimer = nil;
    AVCaptureSession* session = nil;
    AVCaptureDevice* camera = nil;
    bool torchOn = false;
    AVCaptureVideoDataOutput* dataOutput = nil;
    AVCaptureMovieFileOutput* movieOutput = nil;
    UCAVFrameDelegate* frameDelegate = nil;
    UCAVRecordDelegate* recordDelegate = nil;
    dispatch_queue_t previewQueue = nullptr;
    std::shared_ptr<VideoCallbackGate<AVFCaptureSession>> gate;   // of the open camera
    bool opened = false;
    std::atomic<bool> recording{false};
    double startTime = 0.0;
};

// ---- Backend --------------------------------------------------------------

class AVFBackend : public IVideoBackend {
public:
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::string GetName() const override { return "avfoundation"; }

    std::vector<VideoDeviceInfo> ListCameras() override {
        std::vector<VideoDeviceInfo> out;
        // Built-in + USB cameras both surface as wide-angle devices through the
        // discovery session across supported macOS versions.
        NSArray<AVCaptureDeviceType>* types = @[ AVCaptureDeviceTypeBuiltInWideAngleCamera ];
        AVCaptureDeviceDiscoverySession* disc =
            [AVCaptureDeviceDiscoverySession discoverySessionWithDeviceTypes:types
                                                                   mediaType:AVMediaTypeVideo
                                                                    position:AVCaptureDevicePositionUnspecified];
        bool first = true;
        for (AVCaptureDevice* d in disc.devices) {
            VideoDeviceInfo info;
            info.id = d.uniqueID.UTF8String;
            info.name = d.localizedName.UTF8String;
            info.isDefault = first; first = false;
            out.push_back(std::move(info));
        }
        return out;
    }
    VideoDeviceInfo GetDefaultCamera() override {
        auto cams = ListCameras();
        return cams.empty() ? VideoDeviceInfo{} : cams.front();
    }

    CameraPermission GetCameraPermission() override {
        switch ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo]) {
            case AVAuthorizationStatusAuthorized:    return CameraPermission::Granted;
            case AVAuthorizationStatusDenied:        return CameraPermission::Denied;
            case AVAuthorizationStatusRestricted:    return CameraPermission::Restricted;
            case AVAuthorizationStatusNotDetermined:
            default:                                 return CameraPermission::Undetermined;
        }
    }
    void RequestCameraPermission(std::function<void(bool)> cb) override {
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo
                                 completionHandler:^(BOOL granted) {
            if (cb) cb(granted ? true : false);
        }];
    }

    std::unique_ptr<IVideoDecodeSession> OpenDecoder(const std::string& source,
                                                     const VideoDecodeOptions& opts) override {
        auto s = std::make_unique<AVFDecodeSession>(source);
        if (!s->Build()) return nullptr;
        // disableAudio degrades to a hard mute here (AVPlayer manages its own
        // audio session; a muted player doesn't hold the output device open).
        if (opts.disableAudio) s->DisableAudio();
        return s;
    }
    std::unique_ptr<IVideoCaptureSession> OpenCapture(const VideoCaptureParams& p) override {
        return std::make_unique<AVFCaptureSession>(p);
    }

    // Fast single-frame poster grab. AVAssetImageGenerator decodes one frame
    // synchronously without starting playback or touching the audio device, so
    // this avoids the generic decode-session fallback (a full AVPlayer + exact
    // seek that can wait up to 8s per clip). Returns null on any failure so the
    // caller still falls back to the generic path.
    UCVideoFramePtr GrabThumbnail(const std::string& source,
                                  const VideoThumbnailRequest& req) override {
        if (source.empty()) return nullptr;
        @autoreleasepool {
            NSString* s = [NSString stringWithUTF8String:source.c_str()];
            NSURL* url = [s containsString:@"://"] ? [NSURL URLWithString:s]
                                                   : [NSURL fileURLWithPath:s];
            if (!url) return nullptr;

            AVURLAsset* asset = [AVURLAsset URLAssetWithURL:url options:nil];
            if (!asset) return nullptr;
            AVAssetImageGenerator* gen =
                [AVAssetImageGenerator assetImageGeneratorWithAsset:asset];
            if (!gen) return nullptr;
            gen.appliesPreferredTrackTransform = YES;   // upright + correct aspect
            // A small tolerance grabs the nearest already-decodable frame, which
            // is far faster than an exact (keyframe-walk) seek and invisible for a
            // poster.
            gen.requestedTimeToleranceBefore = CMTimeMakeWithSeconds(0.5, 600);
            gen.requestedTimeToleranceAfter  = CMTimeMakeWithSeconds(0.5, 600);
            // Optional pre-scale. FitWithin() still enforces the exact box, so this
            // is purely an optimization; maximumSize is an aspect-preserving bound.
            if (req.maxWidth > 0 && req.maxHeight > 0)
                gen.maximumSize = CGSizeMake(req.maxWidth, req.maxHeight);

            // Match the generic fallback's auto position (~10% in, capped at 1s) so
            // we skip black intros; honour an explicit request otherwise.
            double target = req.timeSeconds;
            if (target < 0.0) {
                double dur = CMTimeGetSeconds(asset.duration);
                if (!std::isfinite(dur)) dur = 0.0;
                target = (dur > 1.0) ? std::min(dur * 0.1, 1.0) : 0.0;
            }

            NSError* err = nil;
            CMTime actual = kCMTimeZero;
            CGImageRef img = [gen copyCGImageAtTime:CMTimeMakeWithSeconds(target, 600)
                                         actualTime:&actual
                                              error:&err];
            if (!img) return nullptr;   // → generic decode-session fallback runs
            double pts = CMTimeGetSeconds(actual);
            if (!std::isfinite(pts)) pts = target;
            UCVideoFramePtr frame = FrameFromCGImage(img, pts);
            CGImageRelease(img);        // copyCGImage returns +1; ARC won't free CF
            return frame;
        }
    }
};

} // namespace

IVideoBackend* GetNullVideoBackend();   // from VideoBackendNull.cpp

IVideoBackend* GetVideoBackend() {
    static AVFBackend backend;
    static IVideoBackend* selected =
        backend.Initialize() ? static_cast<IVideoBackend*>(&backend)
                             : GetNullVideoBackend();
    return selected;
}

} // namespace UltraCanvas

// OS/MacOS/UltraCanvasMacOSScreenCapture.mm
// The screen captured on macOS, for UltraCanvasDesktopShell::CaptureScreen,
// CaptureScreenImage and CaptureScreenArea (ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE):
// UltraSnip, ChatCube's screenshot button, UltraAuthenticator's QR scan.
//
//   - How: ScreenCaptureKit's SCScreenshotManager (macOS 14, the oldest
//     macOS the suite runs on). CGDisplayCreateImage and
//     CGWindowListCreateImage are obsolete from the macOS 15 SDK on.
//   - What: one display, whole, at its own pixels (a Retina display at
//     twice its points), without the pointer - CaptureScreenArea draws it
//     where it is asked to, as a recording does. CaptureScreen and
//     CaptureScreenImage take the display the mouse pointer is on - the
//     main one, with the menu bar, where that cannot be told: each display
//     has pixels of its own and a window cannot span two (Displays have
//     separate Spaces), so the screen a person chooses from is one display,
//     as with the system's own selection (Cmd+Shift+4).
//   - Where: the image's x and y are the display's place in points
//     (UltraCanvasDesktopShell::ListScreens) times its backing scale, and
//     `scale` is that scale: the main display's top-left corner is 0,0.
//   - CaptureScreenArea takes its rectangle in the same pixels and finds
//     the display it lies on. Displays of different scales can overlap
//     counted that way (a Retina display beside one that is not): the
//     display captured whole last is asked first, which is the one the
//     rectangle was chosen on.
//   - A recording asks for the same rectangle many times a second. The
//     second such call opens a stream of that rectangle alone (SCStream
//     with a source rectangle) and the calls after it return the stream's
//     newest frame: a copy of the area's rows instead of a screenshot of
//     the whole display, converted and cropped, for every frame. A single
//     call, the calls before the stream's first frame and every call after
//     a stream that failed take the screenshot as before. The stream closes
//     itself two seconds after the last call, or when another rectangle is
//     asked for.
//   - The permission: macOS asks the person once (Screen & System Audio
//     Recording, in Privacy & Security). Until it is given the capture
//     fails with the reason, and the first try opens the system's request;
//     the program needs starting again after it is granted.
//   - The pixels: B, G, R, unused, rows top to bottom - DesktopScreenImage's
//     layout, drawn into a bitmap context of that format.
//
// ScreenCaptureKit answers on a queue of its own; the call waits for it
// (at most ten seconds), so it may be made from the UI thread. A frame of
// the stream is returned without waiting.
// Version: 1.3.0 - CaptureScreenArea with the mouse pointer (showsCursor)
// Version: 1.2.0 - CaptureScreenArea asked repeatedly (a recording) reads a stream of
//                  the area alone instead of a screenshot of the whole display a frame
// Version: 1.1.0 - the display the mouse pointer is on, not always the main one;
//                  DesktopScreenImage::scale; CaptureScreenArea on any display
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasDesktopShellBackend.h"

#ifdef ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE

#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasScreenAreaPicker.h"

#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#if __has_include(<ScreenCaptureKit/ScreenCaptureKit.h>)
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#define UC_HAVE_SCREENCAPTUREKIT 1
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

#ifdef UC_HAVE_SCREENCAPTUREKIT

// ===== ONE AREA OF A DISPLAY AS A STREAM =====
// What a recording reads its frames from. ScreenCaptureKit hands a frame to
// the stream's queue whenever the area's picture changed; the newest one is
// kept, so a caller gets it without waiting. An Objective-C class cannot be
// declared inside a namespace, hence its place here.
API_AVAILABLE(macos(14.0))
@interface UCAreaStream : NSObject <SCStreamOutput, SCStreamDelegate>
// `source`: the area in the display's points, from its top-left corner;
// `width` x `height`: the same area in the display's pixels
- (instancetype)initWithDisplay:(CGDirectDisplayID)display
                         source:(CGRect)source
                          width:(int)width
                         height:(int)height
                    withPointer:(bool)withPointer;
// Returns at once; the frames come later, or -isOver turns true
- (void)start;
- (void)stop;
// The newest frame as B G R x rows of width * 4 bytes; NO until one came
- (BOOL)copyFrameInto:(std::vector<uint8_t>&)pixels;
// No frame will come any more: stopped, or failed
- (BOOL)isOver;
// Over because the stream could not be opened or delivered something else
// than asked for - not because nobody read it any more
- (BOOL)hasFailed;
@end

@implementation UCAreaStream {
    CGDirectDisplayID _display;
    CGRect _source;
    int _width;
    int _height;
    bool _withPointer;
    dispatch_queue_t _queue;
    // Everything below is read and written under _lock: the frames arrive
    // on _queue, the callers are a recording's thread
    std::mutex _lock;
    SCStream* _stream;
    std::vector<uint8_t> _frame;
    bool _haveFrame;
    bool _over;
    bool _failed;
    std::chrono::steady_clock::time_point _lastAsked;
}

- (instancetype)initWithDisplay:(CGDirectDisplayID)display
                         source:(CGRect)source
                          width:(int)width
                         height:(int)height
                    withPointer:(bool)withPointer {
    self = [super init];
    if (self) {
        _display = display;
        _source = source;
        _width = width;
        _height = height;
        _withPointer = withPointer;
        _queue = dispatch_queue_create("eu.ultraos.ultracanvas.areastream", DISPATCH_QUEUE_SERIAL);
        _haveFrame = false;
        _over = false;
        _failed = false;
        _lastAsked = std::chrono::steady_clock::now();
    }
    return self;
}

- (void)start {
    [SCShareableContent getShareableContentExcludingDesktopWindows:NO
                                               onScreenWindowsOnly:YES
                                                 completionHandler:^(SCShareableContent* content, NSError* e) {
        (void)e;
        dispatch_async(self->_queue, ^{
            [self openWith:content];
        });
    }];
}

// On _queue: the stream of the area, once macOS said which displays there are
- (void)openWith:(SCShareableContent*)content {
    SCDisplay* display = nil;
    for (SCDisplay* d in content.displays) {
        if (d.displayID == _display) {
            display = d;
            break;
        }
    }
    if (!display) {
        [self endAsFailed:YES];
        return;
    }
    SCContentFilter* filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
    SCStreamConfiguration* configuration = [[SCStreamConfiguration alloc] init];
    configuration.sourceRect = _source;
    configuration.width = static_cast<size_t>(_width);
    configuration.height = static_cast<size_t>(_height);
    // B G R A in memory - DesktopScreenImage's layout - in the colours the
    // screenshot is converted to
    configuration.pixelFormat = kCVPixelFormatType_32BGRA;
    configuration.colorSpaceName = kCGColorSpaceSRGB;
    configuration.showsCursor = _withPointer ? YES : NO;
    // A recording reads twenty frames a second; more are not made for it
    configuration.minimumFrameInterval = CMTimeMake(1, 30);

    SCStream* stream = [[SCStream alloc] initWithFilter:filter configuration:configuration delegate:self];
    NSError* failure = nil;
    if (!stream || ![stream addStreamOutput:self
                                       type:SCStreamOutputTypeScreen
                         sampleHandlerQueue:_queue
                                      error:&failure]) {
        [self endAsFailed:YES];
        return;
    }
    {
        std::lock_guard<std::mutex> lock(_lock);
        // Stopped while macOS was answering: nothing is opened
        if (_over) return;
        _stream = stream;
    }
    [stream startCaptureWithCompletionHandler:^(NSError* e) {
        if (e) [self endAsFailed:YES];
    }];
    [self watch];
}

// Once a second: a stream nobody read for two seconds closes itself - the
// recording is over, and nothing says so
- (void)watch {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), _queue, ^{
        bool idle = false;
        {
            std::lock_guard<std::mutex> lock(self->_lock);
            if (self->_over) return;
            idle = std::chrono::steady_clock::now() - self->_lastAsked > std::chrono::seconds(2);
        }
        if (idle) {
            [self endAsFailed:NO];
        } else {
            [self watch];
        }
    });
}

- (void)endAsFailed:(BOOL)failed {
    SCStream* stream = nil;
    {
        std::lock_guard<std::mutex> lock(_lock);
        if (failed && !_over) _failed = true;
        _over = true;
        _haveFrame = false;
        std::vector<uint8_t>().swap(_frame);
        stream = _stream;
        _stream = nil;
    }
    if (stream) [stream stopCaptureWithCompletionHandler:nil];
}

- (void)stop {
    [self endAsFailed:NO];
}

- (BOOL)copyFrameInto:(std::vector<uint8_t>&)pixels {
    std::lock_guard<std::mutex> lock(_lock);
    _lastAsked = std::chrono::steady_clock::now();
    if (_over || !_haveFrame) return NO;
    pixels = _frame;
    return YES;
}

- (BOOL)isOver {
    std::lock_guard<std::mutex> lock(_lock);
    return _over ? YES : NO;
}

- (BOOL)hasFailed {
    std::lock_guard<std::mutex> lock(_lock);
    return _failed ? YES : NO;
}

// SCStreamOutput, on _queue
- (void)stream:(SCStream*)stream
    didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer
                   ofType:(SCStreamOutputType)type {
    (void)stream;
    if (type != SCStreamOutputTypeScreen || !sampleBuffer || !CMSampleBufferIsValid(sampleBuffer)) return;
    // Only a frame that carries a picture: while nothing changes on the
    // screen the stream sends idle ones without any, and the newest
    // picture kept here is still what the screen shows
    CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(sampleBuffer, false);
    if (!attachments || CFArrayGetCount(attachments) == 0) return;
    NSDictionary* info = (__bridge NSDictionary*)CFArrayGetValueAtIndex(attachments, 0);
    NSNumber* status = info[SCStreamFrameInfoStatus];
    if (!status || status.integerValue != SCFrameStatusComplete) return;
    CVImageBufferRef image = CMSampleBufferGetImageBuffer(sampleBuffer);
    if (!image) return;
    if (CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess) return;
    const size_t width = CVPixelBufferGetWidth(image);
    const size_t height = CVPixelBufferGetHeight(image);
    const size_t rowBytes = CVPixelBufferGetBytesPerRow(image);
    const uint8_t* base = static_cast<const uint8_t*>(CVPixelBufferGetBaseAddress(image));
    const bool asAsked = base && width == static_cast<size_t>(_width) && height == static_cast<size_t>(_height) &&
                         rowBytes >= width * 4 && CVPixelBufferGetPixelFormatType(image) == kCVPixelFormatType_32BGRA;
    if (asAsked) {
        std::lock_guard<std::mutex> lock(_lock);
        if (!_over) {
            _frame.resize(width * height * 4);
            for (size_t row = 0; row < height; ++row) {
                std::memcpy(_frame.data() + row * width * 4, base + row * rowBytes, width * 4);
            }
            _haveFrame = true;
        }
    }
    CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
    // Another size or layout than asked for: the screenshot is right, this
    // is not - the caller goes back to it
    if (!asAsked) [self endAsFailed:YES];
}

// SCStreamDelegate: macOS ended the stream (the display went away, the
// permission was taken back, the person stopped it from the menu bar)
- (void)stream:(SCStream*)stream didStopWithError:(NSError*)error {
    (void)stream;
    (void)error;
    [self endAsFailed:YES];
}

@end

#endif // UC_HAVE_SCREENCAPTUREKIT

namespace UltraCanvas {
namespace DesktopShellBackend {

namespace {

constexpr int64_t kWaitSeconds = 10;

const char* const kNoPermission =
    "macOS has not allowed this program to record the screen. Allow it in System Settings > "
    "Privacy & Security > Screen & System Audio Recording, then start the program again.";

// More displays than a Mac drives; the list is cut there
constexpr uint32_t kMaxDisplays = 32;

// The display captured whole last (0: none yet), for CaptureScreenArea
std::atomic<CGDirectDisplayID> g_lastCaptured{0};

// One display as a capture of it counts
struct DisplayPixels {
    CGDirectDisplayID id = 0;
    Rect2Di area;          // its place in points times its scale, its size in pixels
    float scale = 1.0f;    // pixels per point of its current mode
};

bool PixelsOf(CGDirectDisplayID id, DisplayPixels& out) {
    const CGRect bounds = CGDisplayBounds(id);
    if (CGRectIsEmpty(bounds)) return false;
    float scale = 1.0f;
    if (CGDisplayModeRef mode = CGDisplayCopyDisplayMode(id)) {
        const size_t points = CGDisplayModeGetWidth(mode);
        const size_t pixels = CGDisplayModeGetPixelWidth(mode);
        if (points > 0 && pixels > 0) scale = static_cast<float>(pixels) / static_cast<float>(points);
        CGDisplayModeRelease(mode);
    }
    out.id = id;
    out.scale = scale;
    out.area = Rect2Di(static_cast<int>(std::lround(bounds.origin.x * scale)),
                       static_cast<int>(std::lround(bounds.origin.y * scale)),
                       static_cast<int>(std::lround(bounds.size.width * scale)),
                       static_cast<int>(std::lround(bounds.size.height * scale)));
    return out.area.width > 0 && out.area.height > 0;
}

// The display the mouse pointer is on; the main one where macOS does not say
CGDirectDisplayID DisplayUnderPointer() {
    CGDirectDisplayID found = CGMainDisplayID();
    // An event that is posted nowhere: it carries where the pointer is now
    if (CGEventRef event = CGEventCreate(nullptr)) {
        const CGPoint at = CGEventGetLocation(event);
        CFRelease(event);
        CGDirectDisplayID under = 0;
        uint32_t count = 0;
        if (CGGetDisplaysWithPoint(at, 1, &under, &count) == kCGErrorSuccess && count > 0) found = under;
    }
    return found;
}

// The display `wanted` (a capture's pixels) lies on: the one captured whole
// last if it touches it, else the one holding its centre, else any it touches
bool DisplayOfArea(const Rect2Di& wanted, DisplayPixels& out) {
    CGDirectDisplayID ids[kMaxDisplays];
    uint32_t count = 0;
    if (CGGetActiveDisplayList(kMaxDisplays, ids, &count) != kCGErrorSuccess) return false;
    std::vector<DisplayPixels> displays;
    for (uint32_t i = 0; i < count && i < kMaxDisplays; ++i) {
        DisplayPixels display;
        if (PixelsOf(ids[i], display)) displays.push_back(display);
    }
    auto touches = [&wanted](const DisplayPixels& display) {
        const Rect2Di part = ScreenArea::ClipRect(wanted, display.area);
        return part.width > 0 && part.height > 0;
    };
    const CGDirectDisplayID last = g_lastCaptured.load();
    for (const DisplayPixels& display : displays) {
        if (display.id == last && touches(display)) {
            out = display;
            return true;
        }
    }
    const int cx = wanted.x + wanted.width / 2, cy = wanted.y + wanted.height / 2;
    for (const DisplayPixels& display : displays) {
        if (cx >= display.area.x && cx < display.area.x + display.area.width && cy >= display.area.y &&
            cy < display.area.y + display.area.height) {
            out = display;
            return true;
        }
    }
    for (const DisplayPixels& display : displays) {
        if (touches(display)) {
            out = display;
            return true;
        }
    }
    return false;
}

// `image` into `out` as B G R x rows, top to bottom
bool ImageToBgrx(CGImageRef image, DesktopScreenImage& out) {
    const size_t width = CGImageGetWidth(image);
    const size_t height = CGImageGetHeight(image);
    if (width == 0 || height == 0) return false;
    out.width = static_cast<int>(width);
    out.height = static_cast<int>(height);
    out.stride = static_cast<int>(width * 4);
    out.pixels.assign(height * width * 4, 0);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    // A 32-bit word x R G B, little-endian: B G R x in memory
    CGContextRef context = CGBitmapContextCreate(out.pixels.data(), width, height, 8, width * 4, space,
                                                 kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(space);
    if (!context) {
        out = DesktopScreenImage();
        return false;
    }
    // A bitmap context's first row is the top of what is drawn
    CGContextDrawImage(context, CGRectMake(0, 0, static_cast<CGFloat>(width), static_cast<CGFloat>(height)), image);
    CGContextRelease(context);
    return true;
}

std::string Describe(NSError* error, const char* fallback) {
    if (error && error.localizedDescription) return std::string([error.localizedDescription UTF8String]);
    return fallback;
}

#ifdef UC_HAVE_SCREENCAPTUREKIT
API_AVAILABLE(macos(14.0))
bool CaptureDisplay(CGDirectDisplayID wanted, DesktopScreenImage& out, std::string& error,
                    CGDirectDisplayID& capturedDisplay, bool withPointer) {
    @autoreleasepool {
        // Asking first: without the permission ScreenCaptureKit fails with
        // a less helpful error, and this opens the system's request once
        if (!CGPreflightScreenCaptureAccess()) {
            CGRequestScreenCaptureAccess();
            error = kNoPermission;
            return false;
        }

        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        __block SCShareableContent* content = nil;
        __block NSError* failure = nil;
        [SCShareableContent getShareableContentExcludingDesktopWindows:NO
                                                   onScreenWindowsOnly:YES
                                                     completionHandler:^(SCShareableContent* found, NSError* e) {
            content = found;
            failure = e;
            dispatch_semaphore_signal(done);
        }];
        if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, kWaitSeconds * NSEC_PER_SEC)) != 0) {
            error = "macOS did not say which displays there are in time.";
            return false;
        }
        if (!content) {
            error = Describe(failure, kNoPermission);
            return false;
        }

        // The display asked for; the main one when it is not among those
        // that can be captured (one that mirrors another), else the first
        SCDisplay* display = nil;
        for (const CGDirectDisplayID id : {wanted, CGMainDisplayID()}) {
            for (SCDisplay* d in content.displays) {
                if (d.displayID == id) {
                    display = d;
                    break;
                }
            }
            if (display) break;
        }
        if (!display) display = content.displays.firstObject;
        if (!display) {
            error = "macOS lists no display to capture.";
            return false;
        }

        // The display's own pixels, not its points, and where it lies
        DisplayPixels place;
        size_t pixelWidth = static_cast<size_t>(display.width);
        size_t pixelHeight = static_cast<size_t>(display.height);
        if (PixelsOf(display.displayID, place)) {
            pixelWidth = static_cast<size_t>(place.area.width);
            pixelHeight = static_cast<size_t>(place.area.height);
        }

        SCContentFilter* filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
        SCStreamConfiguration* configuration = [[SCStreamConfiguration alloc] init];
        configuration.width = pixelWidth;
        configuration.height = pixelHeight;
        configuration.showsCursor = withPointer ? YES : NO;

        __block CGImageRef captured = NULL;
        failure = nil;
        [SCScreenshotManager captureImageWithFilter:filter
                                      configuration:configuration
                                  completionHandler:^(CGImageRef image, NSError* e) {
            if (image) captured = CGImageRetain(image);
            failure = e;
            dispatch_semaphore_signal(done);
        }];
        if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, kWaitSeconds * NSEC_PER_SEC)) != 0) {
            // The handler may still come: it releases nothing then, the
            // image leaks once rather than the program waiting forever
            error = "macOS did not capture the screen in time.";
            return false;
        }
        if (!captured) {
            error = Describe(failure, "macOS did not capture the screen.");
            return false;
        }
        const bool ok = ImageToBgrx(captured, out);
        CGImageRelease(captured);
        if (!ok) {
            error = "The screen picture could not be read.";
            return false;
        }
        // Where the picture lies: the display's place in its own pixels
        out.x = place.area.x;
        out.y = place.area.y;
        out.scale = place.scale;
        capturedDisplay = display.displayID;
        return true;
    }
}
#endif

// One display, whole, and which it was; `out` empty and the reason when it fails
bool CaptureOneDisplay(CGDirectDisplayID display, DesktopScreenImage& out, std::string& error,
                       CGDirectDisplayID& captured, bool withPointer = false) {
    out = DesktopScreenImage();
    captured = 0;
#ifdef UC_HAVE_SCREENCAPTUREKIT
    if (@available(macOS 14.0, *)) {
        if (CaptureDisplay(display, out, error, captured, withPointer)) return true;
        out = DesktopScreenImage();
        return false;
    }
    error = "Screenshots need macOS 14 or later.";
    return false;
#else
    (void)display;
    (void)withPointer;
    error = "This program was built without ScreenCaptureKit, so it cannot capture the screen.";
    return false;
#endif
}

#ifdef UC_HAVE_SCREENCAPTUREKIT
// The stream a recording reads, and what was asked for last. All under
// g_areaLock: a recording calls from a thread of its own.
std::mutex g_areaLock;
id g_areaStream = nil;                  // a UCAreaStream (macOS 14), or nil
CGDirectDisplayID g_areaStreamDisplay = 0;
Rect2Di g_areaStreamArea;
float g_areaStreamScale = 1.0f;
bool g_areaStreamPointer = false;
bool g_areaAsked = false;               // the three below hold a call
CGDirectDisplayID g_areaAskedDisplay = 0;
Rect2Di g_areaAskedArea;
std::chrono::steady_clock::time_point g_areaAskedAt;
std::chrono::steady_clock::time_point g_areaNoStreamBefore;   // after a stream failed

// Two calls for one rectangle closer than this are a recording
constexpr std::chrono::milliseconds kRepeatWithin{1000};
// A stream that failed is not tried again sooner than this
constexpr std::chrono::seconds kRetryAfter{30};

// `area` (a part of `display`, in its pixels) from the stream of it, when
// one runs and has a frame. Opens the stream when the same area is asked
// for a second time; false means: take the screenshot.
API_AVAILABLE(macos(14.0))
bool FrameFromStream(const DisplayPixels& display, const Rect2Di& area, bool withPointer, DesktopScreenImage& out) {
    @autoreleasepool {
        const auto now = std::chrono::steady_clock::now();
        UCAreaStream* stream = nil;
        UCAreaStream* dropped = nil;
        {
            std::lock_guard<std::mutex> lock(g_areaLock);
            UCAreaStream* current = (UCAreaStream*)g_areaStream;
            if (current) {
                const bool same = g_areaStreamDisplay == display.id && g_areaStreamArea == area &&
                                  g_areaStreamScale == display.scale && g_areaStreamPointer == withPointer;
                if ([current isOver]) {
                    if ([current hasFailed]) g_areaNoStreamBefore = now + kRetryAfter;
                    g_areaStream = nil;
                } else if (!same) {
                    // Another rectangle, with the pointer or without it now,
                    // or the display changed its mode
                    dropped = current;
                    g_areaStream = nil;
                } else {
                    stream = current;
                }
            }
            if (!g_areaStream) {
                const bool repeat = g_areaAsked && g_areaAskedDisplay == display.id && g_areaAskedArea == area &&
                                    now - g_areaAskedAt < kRepeatWithin;
                g_areaAsked = true;
                g_areaAskedDisplay = display.id;
                g_areaAskedArea = area;
                g_areaAskedAt = now;
                if (repeat && now >= g_areaNoStreamBefore && display.scale > 0.0f &&
                    CGPreflightScreenCaptureAccess()) {
                    // The area from the display's corner, in its points
                    const CGRect source = CGRectMake((area.x - display.area.x) / display.scale,
                                                     (area.y - display.area.y) / display.scale,
                                                     area.width / display.scale, area.height / display.scale);
                    UCAreaStream* opened = [[UCAreaStream alloc] initWithDisplay:display.id
                                                                         source:source
                                                                          width:area.width
                                                                         height:area.height
                                                                    withPointer:withPointer];
                    g_areaStream = opened;
                    g_areaStreamDisplay = display.id;
                    g_areaStreamArea = area;
                    g_areaStreamScale = display.scale;
                    g_areaStreamPointer = withPointer;
                    [opened start];
                }
            }
        }
        if (dropped) [dropped stop];
        if (!stream || ![stream copyFrameInto:out.pixels]) return false;
        out.x = area.x;
        out.y = area.y;
        out.scale = display.scale;
        out.width = area.width;
        out.height = area.height;
        out.stride = area.width * 4;
        return true;
    }
}
#endif

} // namespace

bool CaptureScreenImage(DesktopScreenImage& out, std::string& error) {
    CGDirectDisplayID captured = 0;
    if (!CaptureOneDisplay(DisplayUnderPointer(), out, error, captured)) return false;
    g_lastCaptured.store(captured);
    return true;
}

bool CanCapturePointer() { return true; }

bool CaptureScreenArea(int x, int y, int width, int height, DesktopScreenImage& out, std::string& error,
                       bool withPointer) {
    out = DesktopScreenImage();
    DisplayPixels display;
    if (!DisplayOfArea(Rect2Di(x, y, width, height), display)) {
        error = "The area is not on the screen.";
        return false;
    }
#ifdef UC_HAVE_SCREENCAPTUREKIT
    if (@available(macOS 14.0, *)) {
        // A recording: the newest frame of the area's stream, once it runs
        const Rect2Di part = ScreenArea::ClipRect(Rect2Di(x, y, width, height), display.area);
        if (part.width > 0 && part.height > 0 && FrameFromStream(display, part, withPointer, out)) return true;
        out = DesktopScreenImage();
    }
#endif
    DesktopScreenImage whole;
    CGDirectDisplayID captured = 0;
    if (!CaptureOneDisplay(display.id, whole, error, captured, withPointer)) return false;
    const Rect2Di area = ScreenArea::ClipRect(Rect2Di(x, y, width, height),
                                              Rect2Di(whole.x, whole.y, whole.width, whole.height));
    if (area.width <= 0 || area.height <= 0) {
        error = "The area is not on the screen.";
        return false;
    }
    out.x = area.x;
    out.y = area.y;
    out.scale = whole.scale;
    out.width = area.width;
    out.height = area.height;
    out.stride = area.width * 4;
    out.pixels.resize(static_cast<size_t>(out.stride) * static_cast<size_t>(area.height));
    for (int row = 0; row < area.height; ++row) {
        const uint8_t* src = whole.pixels.data() + static_cast<size_t>(area.y - whole.y + row) * whole.stride +
                             static_cast<size_t>(area.x - whole.x) * 4;
        std::memcpy(out.pixels.data() + static_cast<size_t>(row) * out.stride, src, static_cast<size_t>(out.stride));
    }
    return true;
}

bool CaptureScreen(const std::string& pngPath, std::string& error) {
    DesktopScreenImage shot;
    if (!CaptureScreenImage(shot, error)) return false;
    ClipboardDib::RgbaImage image;
    if (!ScreenArea::CropToRgba(shot, Rect2Di(shot.x, shot.y, shot.width, shot.height), image)) {
        error = "The screen picture could not be read.";
        return false;
    }
    std::vector<uint8_t> png;
    if (!ClipboardDib::EncodePng(image, png)) {
        error = "The screen picture could not be written as PNG.";
        return false;
    }
    namespace fs = std::filesystem;
    const fs::path target = PathFromUtf8(pngPath);
    std::error_code ec;
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    std::FILE* file = OpenFileUtf8(pngPath, "wb");
    if (!file) {
        error = "The file \"" + pngPath + "\" could not be created.";
        return false;
    }
    const bool written = std::fwrite(png.data(), 1, png.size(), file) == png.size();
    const bool closed = std::fclose(file) == 0;
    if (!written || !closed) {
        fs::remove(target, ec);
        error = "The file \"" + pngPath + "\" could not be written.";
        return false;
    }
    return true;
}

} // namespace DesktopShellBackend
} // namespace UltraCanvas

#endif // ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE

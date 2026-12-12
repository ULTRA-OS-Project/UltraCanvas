// OS/MacOS/UltraCanvasMacOSScreenCapture.mm
// The screen captured on macOS, for UltraCanvasDesktopShell::CaptureScreen,
// CaptureScreenImage and CaptureScreenArea (ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE):
// UltraSnip, ChatCube's screenshot button, UltraAuthenticator's QR scan.
//
//   - How: ScreenCaptureKit's SCScreenshotManager (macOS 14, the oldest
//     macOS the suite runs on). CGDisplayCreateImage and
//     CGWindowListCreateImage are obsolete from the macOS 15 SDK on.
//   - What: one display, whole, at its own pixels (a Retina display at
//     twice its points), without the pointer. CaptureScreen and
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
//   - The permission: macOS asks the person once (Screen & System Audio
//     Recording, in Privacy & Security). Until it is given the capture
//     fails with the reason, and the first try opens the system's request;
//     the program needs starting again after it is granted.
//   - The pixels: B, G, R, unused, rows top to bottom - DesktopScreenImage's
//     layout, drawn into a bitmap context of that format.
//
// ScreenCaptureKit answers on a queue of its own; the call waits for it
// (at most ten seconds), so it may be made from the UI thread.
// Version: 1.1.0 - the display the mouse pointer is on, not always the main one;
//                  DesktopScreenImage::scale; CaptureScreenArea on any display
// Version: 1.0.0
// Last Modified: 2026-12-12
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
#define UC_HAVE_SCREENCAPTUREKIT 1
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <system_error>
#include <vector>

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
                    CGDirectDisplayID& capturedDisplay) {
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
        configuration.showsCursor = NO;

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
                       CGDirectDisplayID& captured) {
    out = DesktopScreenImage();
    captured = 0;
#ifdef UC_HAVE_SCREENCAPTUREKIT
    if (@available(macOS 14.0, *)) {
        if (CaptureDisplay(display, out, error, captured)) return true;
        out = DesktopScreenImage();
        return false;
    }
    error = "Screenshots need macOS 14 or later.";
    return false;
#else
    (void)display;
    error = "This program was built without ScreenCaptureKit, so it cannot capture the screen.";
    return false;
#endif
}

} // namespace

bool CaptureScreenImage(DesktopScreenImage& out, std::string& error) {
    CGDirectDisplayID captured = 0;
    if (!CaptureOneDisplay(DisplayUnderPointer(), out, error, captured)) return false;
    g_lastCaptured.store(captured);
    return true;
}

bool CaptureScreenArea(int x, int y, int width, int height, DesktopScreenImage& out, std::string& error) {
    out = DesktopScreenImage();
    DisplayPixels display;
    if (!DisplayOfArea(Rect2Di(x, y, width, height), display)) {
        error = "The area is not on the screen.";
        return false;
    }
    DesktopScreenImage whole;
    CGDirectDisplayID captured = 0;
    if (!CaptureOneDisplay(display.id, whole, error, captured)) return false;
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

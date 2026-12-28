// OS/MacOS/UltraCanvasMacOSScreens.cpp
// The displays and the mouse pointer on macOS, for
// UltraCanvasDesktopShell::GetScreenSize, ListScreens and GetPointerPosition
// (ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS): a window opened on the display
// the person is working on - UltraSnip's bar, a slide show on the second
// display.
//
//   - How: Quartz Display Services (CGGetActiveDisplayList, CGDisplayBounds)
//     and an event made for the purpose (CGEventCreate, CGEventGetLocation).
//     Both answer on any thread and ask the person for no permission.
//   - The units: points of the global display space, y down from the top of
//     the main display - the one with the menu bar, whose top-left corner is
//     0,0; a display left of or above it lies at negative coordinates. They
//     are the units UltraCanvasMacOSWindow places and sizes a window in
//     (SetWindowPosition, GetScreenBounds), so a rectangle from here goes
//     to a window as it is. They are not the capture's pixels: a display
//     has `scale` times as many (DesktopScreenInfo::scale, its backing
//     scale: the current mode's pixels across over its points across).
//   - Which displays: the active ones. Of displays that mirror one another
//     macOS lists one; a display that is asleep or closed is left out.
//   - `number` stays 0: macOS numbers no display for the person.
//   - What a display is called is AppKit's to say (NSScreen, in
//     OS/MacOS/UltraCanvasMacOSScreenNames.mm); whether it is the Mac's own
//     panel, Quartz' (CGDisplayIsBuiltin), and so is its size
//     (CGDisplayScreenSize), which Quartz makes up from 72 points an inch
//     where the display gives none - such a size is left out.
//
// An embedded host (a window manager inside the program) answers before
// macOS does, as in the fallback backend this replaces.
// Version: 1.3.0 - the display's size in millimetres
// Version: 1.2.0 - DesktopScreenInfo::model and builtIn
// Version: 1.1.0 - DesktopScreenInfo::scale: the display's backing scale
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasDesktopShellBackend.h"

#ifdef ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS

#include <CoreGraphics/CoreGraphics.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace DesktopShellBackend {

// OS/MacOS/UltraCanvasMacOSScreenNames.mm
std::string MacDisplayName(uint32_t display);

namespace {

// More displays than a Mac drives; the list is cut there
constexpr uint32_t kMaxDisplays = 32;

int Whole(CGFloat value) { return static_cast<int>(std::lround(value)); }

// Pixels per point of the display's current mode: 2 on a Retina display, 1
// where the mode does not say
float BackingScale(CGDirectDisplayID display) {
    float scale = 1.0f;
    if (CGDisplayModeRef mode = CGDisplayCopyDisplayMode(display)) {
        const size_t points = CGDisplayModeGetWidth(mode);
        const size_t pixels = CGDisplayModeGetPixelWidth(mode);
        if (points > 0 && pixels > 0) scale = static_cast<float>(pixels) / static_cast<float>(points);
        CGDisplayModeRelease(mode);
    }
    return scale;
}

} // namespace

bool GetScreenSize(int& width, int& height) {
    if (EmbeddedHost* host = GetEmbeddedHost()) return host->GetScreenSize(width, height);
    const CGRect bounds = CGDisplayBounds(CGMainDisplayID());
    if (CGRectIsEmpty(bounds)) return false;   // no display: a login without a screen
    width = Whole(bounds.size.width);
    height = Whole(bounds.size.height);
    return width > 0 && height > 0;
}

std::vector<DesktopScreenInfo> ListScreens() {
    if (EmbeddedHost* host = GetEmbeddedHost()) return host->ListScreens();
    std::vector<DesktopScreenInfo> screens;
    CGDirectDisplayID displays[kMaxDisplays];
    uint32_t count = 0;
    if (CGGetActiveDisplayList(kMaxDisplays, displays, &count) != kCGErrorSuccess) return screens;
    const CGDirectDisplayID mainDisplay = CGMainDisplayID();
    for (uint32_t i = 0; i < count && i < kMaxDisplays; ++i) {
        const CGRect bounds = CGDisplayBounds(displays[i]);
        DesktopScreenInfo screen;
        screen.x = Whole(bounds.origin.x);
        screen.y = Whole(bounds.origin.y);
        screen.width = Whole(bounds.size.width);
        screen.height = Whole(bounds.size.height);
        screen.primary = displays[i] == mainDisplay;
        screen.scale = BackingScale(displays[i]);
        screen.model = MacDisplayName(displays[i]);
        screen.builtIn = CGDisplayIsBuiltin(displays[i]) != 0;
        const CGSize millimetres = CGDisplayScreenSize(displays[i]);
        constexpr double kInventedDpi = 72.0;
        SetMonitorSize(screen, Whole(millimetres.width), Whole(millimetres.height), kInventedDpi);
        if (screen.width > 0 && screen.height > 0) screens.push_back(screen);
    }
    return screens;
}

bool GetPointerPosition(int& x, int& y) {
    x = y = 0;
    // An embedded host's screen is its own: where the pointer is on the
    // Mac's says nothing there
    if (GetEmbeddedHost()) return false;
    // An event that is posted nowhere: it carries where the pointer is now
    CGEventRef event = CGEventCreate(nullptr);
    if (!event) return false;
    const CGPoint at = CGEventGetLocation(event);
    CFRelease(event);
    x = static_cast<int>(std::floor(at.x));
    y = static_cast<int>(std::floor(at.y));
    return true;
}

} // namespace DesktopShellBackend
} // namespace UltraCanvas

#endif // ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS

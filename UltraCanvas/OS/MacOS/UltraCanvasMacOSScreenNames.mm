// OS/MacOS/UltraCanvasMacOSScreenNames.mm
// What a display is called - "DELL U2720Q", "Built-in Retina Display" in the
// person's language - for DesktopScreenInfo::model
// (OS/MacOS/UltraCanvasMacOSScreens.cpp). The name is AppKit's
// (NSScreen.localizedName), the one System Settings shows; Quartz Display
// Services, where the rest of the list comes from, gives numbers alone.
//
// AppKit's screens are the main thread's to read, while a list of the screens
// may be asked for on any: another thread gets the name the main thread last
// read, "" for a display it has not seen.
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasDesktopShellBackend.h"

#ifdef ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS

#import <AppKit/AppKit.h>

#include <cstdint>
#include <map>
#include <mutex>
#include <string>

namespace UltraCanvas {
namespace DesktopShellBackend {

std::string MacDisplayName(uint32_t display) {
    static std::mutex namesMutex;
    static std::map<uint32_t, std::string> names;
    if ([NSThread isMainThread]) {
        @autoreleasepool {
            for (NSScreen* screen in [NSScreen screens]) {
                NSNumber* number = screen.deviceDescription[@"NSScreenNumber"];
                if (number.unsignedIntValue != display) continue;
                const char* text = screen.localizedName.UTF8String;
                std::lock_guard<std::mutex> lock(namesMutex);
                names[display] = text ? text : "";
                break;
            }
        }
    }
    std::lock_guard<std::mutex> lock(namesMutex);
    const auto name = names.find(display);
    return name == names.end() ? std::string() : name->second;
}

} // namespace DesktopShellBackend
} // namespace UltraCanvas

#endif // ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS

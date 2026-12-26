// OS/MacOS/UltraCanvasMacOSSystemPower.cpp
// UltraCanvasSystemPower on macOS: how long nobody has touched the computer
// (HIDIdleTime, the registry's own count of nanoseconds since the last
// input), whether a program keeps the screen on (the power assertions: a
// film playing, a presentation), and whether it runs on its battery (the
// power sources). macOS dims the screen and suspends by its own power
// settings, so the calls that would do either stay "not available", as
// HasSystemPowerManager says.
// Version: 1.0.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework
#include "UltraCanvasSystemPowerBackend.h"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/ps/IOPSKeys.h>
#include <IOKit/pwr_mgt/IOPMLib.h>

#include <cstdint>

namespace UltraCanvas {
namespace SystemPowerBackend {

std::string BackendName() { return "macos"; }

bool HasSystemPowerManager(std::string& name) {
    name = "macOS";
    return true;
}

int IdleSeconds() {
    // MACH_PORT_NULL: the default port, under its old and its new name.
    const io_service_t hid = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("IOHIDSystem"));
    if (!hid) return -1;
    int seconds = -1;
    if (CFTypeRef value = IORegistryEntryCreateCFProperty(hid, CFSTR("HIDIdleTime"), kCFAllocatorDefault, 0)) {
        int64_t nanoseconds = 0;
        if (CFGetTypeID(value) == CFNumberGetTypeID() &&
            CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberSInt64Type, &nanoseconds) &&
            nanoseconds >= 0) {
            seconds = static_cast<int>(nanoseconds / 1000000000LL);
        }
        CFRelease(value);
    }
    IOObjectRelease(hid);
    return seconds;
}

bool IsIdleInhibited(std::string& who) {
    who.clear();
    CFDictionaryRef assertions = nullptr;
    if (IOPMCopyAssertionsStatus(&assertions) != kIOReturnSuccess || !assertions) return false;
    int level = 0;
    if (CFTypeRef value = CFDictionaryGetValue(assertions, kIOPMAssertionTypePreventUserIdleDisplaySleep)) {
        if (CFGetTypeID(value) == CFNumberGetTypeID()) {
            CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberIntType, &level);
        }
    }
    CFRelease(assertions);
    return level != 0;
}

bool ServeIdleInhibition(std::string& error) {
    error = "org.freedesktop.ScreenSaver is not served on this platform.";   // a log's words
    return false;
}
void StopServingIdleInhibition() {}

int  ScreenBrightness() { return -1; }
bool SetScreenBrightness(int, std::string&) { return false; }   // the core says it could not

bool IsOnBattery() {
    CFTypeRef sources = IOPSCopyPowerSourcesInfo();
    if (!sources) return false;
    const CFStringRef providing = IOPSGetProvidingPowerSourceType(sources);
    const bool battery = providing && CFStringCompare(providing, CFSTR(kIOPSBatteryPowerValue), 0) == kCFCompareEqualTo;
    CFRelease(sources);
    return battery;
}

bool CanSuspend() { return false; }
bool Suspend(std::string&) { return false; }

} // namespace SystemPowerBackend
} // namespace UltraCanvas

// core/UltraCanvasSystemPower.cpp
// The shared half of UltraCanvasSystemPower: the argument checks, a missing
// reason filled in, and the fallback backend for the platforms with none.
// The platform halves are OS/Linux/UltraCanvasLinuxSystemPower.cpp,
// OS/MSWindows/UltraCanvasWindowsSystemPower.cpp and
// OS/MacOS/UltraCanvasMacOSSystemPower.cpp.
// Version: 1.1.0 - Windows and macOS have a backend of their own
// Version: 1.0.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "UltraCanvasSystemPowerBackend.h"
#include "UltraLocalisation/UltraLocalisation.h"

namespace UltraCanvas {

std::string UltraCanvasSystemPower::GetBackendName() {
    return SystemPowerBackend::BackendName();
}

bool UltraCanvasSystemPower::HasSystemPowerManager(std::string* name) {
    std::string which;
    const bool has = SystemPowerBackend::HasSystemPowerManager(which);
    if (name) *name = which;
    return has;
}

int UltraCanvasSystemPower::GetIdleSeconds() {
    const int seconds = SystemPowerBackend::IdleSeconds();
    return seconds < 0 ? -1 : seconds;
}

bool UltraCanvasSystemPower::IsIdleInhibited(std::string* who) {
    std::string program;
    const bool inhibited = SystemPowerBackend::IsIdleInhibited(program);
    if (who) *who = program;
    return inhibited;
}

bool UltraCanvasSystemPower::ServeIdleInhibition(std::string* error) {
    std::string reason;
    if (SystemPowerBackend::ServeIdleInhibition(reason)) return true;
    if (error) *error = reason;
    return false;
}

void UltraCanvasSystemPower::StopServingIdleInhibition() {
    SystemPowerBackend::StopServingIdleInhibition();
}

int UltraCanvasSystemPower::GetScreenBrightness() {
    const int percent = SystemPowerBackend::ScreenBrightness();
    return percent < 0 ? -1 : (percent > 100 ? 100 : percent);
}

bool UltraCanvasSystemPower::SetScreenBrightness(int percent, std::string* error) {
    if (percent < 1 || percent > 100) {
        if (error) *error = "The brightness is a value from 1 to 100.";
        return false;
    }
    std::string reason;
    if (SystemPowerBackend::SetScreenBrightness(percent, reason)) return true;
    if (error) *error = reason.empty() ? Tr("The screen's brightness could not be changed.") : reason;
    return false;
}

bool UltraCanvasSystemPower::IsOnBattery() {
    return SystemPowerBackend::IsOnBattery();
}

bool UltraCanvasSystemPower::CanSuspend() {
    return SystemPowerBackend::CanSuspend();
}

bool UltraCanvasSystemPower::Suspend(std::string* error) {
    std::string reason;
    if (SystemPowerBackend::Suspend(reason)) return true;
    if (error) *error = reason.empty() ? Tr("The computer could not be suspended.") : reason;
    return false;
}

// ===== FALLBACK BACKEND =====

#ifndef ULTRACANVAS_SYSTEMPOWER_NATIVE
namespace SystemPowerBackend {
    std::string BackendName() { return "null"; }
    bool HasSystemPowerManager(std::string& name) {
        name.clear();
        return false;
    }
    int  IdleSeconds() { return -1; }
    bool IsIdleInhibited(std::string& who) { who.clear(); return false; }
    bool ServeIdleInhibition(std::string& error) {
        error = "org.freedesktop.ScreenSaver is not served on this platform.";   // a log's words
        return false;
    }
    void StopServingIdleInhibition() {}
    int  ScreenBrightness() { return -1; }
    bool SetScreenBrightness(int, std::string&) { return false; }   // the core says it could not
    bool IsOnBattery() { return false; }
    bool CanSuspend() { return false; }
    bool Suspend(std::string&) { return false; }
} // namespace SystemPowerBackend
#endif

} // namespace UltraCanvas

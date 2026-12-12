// core/UltraCanvasSystemPower.cpp
// The shared half of UltraCanvasSystemPower: the argument checks, a missing
// reason filled in, and the fallback backend for the platforms with none -
// which on Windows and macOS says that the system manages power itself. The
// platform half is OS/Linux/UltraCanvasLinuxSystemPower.cpp.
// Version: 1.0.0
// Last Modified: 2026-12-12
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
        // Windows and macOS dim the screen and suspend by their own power
        // settings, whichever program draws the desktop.
#if defined(_WIN32)
        name = "Windows";
        return true;
#elif defined(__APPLE__)
        name = "macOS";
        return true;
#else
        name.clear();
        return false;
#endif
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

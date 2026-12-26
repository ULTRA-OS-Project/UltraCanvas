// OS/MSWindows/UltraCanvasWindowsSystemPower.cpp
// UltraCanvasSystemPower on Windows: how long nobody has touched the
// computer (GetLastInputInfo), whether a program keeps the screen on (the
// system's execution state: a film playing, a presentation), and whether it
// runs on its battery (GetSystemPowerStatus). Windows dims the screen and
// suspends by its own power settings, so the calls that would do either stay
// "not available", as HasSystemPowerManager says.
// Version: 1.0.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework
#include "UltraCanvasSystemPowerBackend.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace UltraCanvas {
namespace SystemPowerBackend {

namespace {

// CallNtPowerInformation(SystemExecutionState) tells what every program
// together has asked for with SetThreadExecutionState. Looked up in
// powrprof.dll rather than linked: nothing else here needs the library.
ULONG ExecutionState() {
    using PowerInformationFn = LONG(WINAPI*)(int, void*, ULONG, void*, ULONG);
    constexpr int kSystemExecutionState = 16;   // POWER_INFORMATION_LEVEL, winnt.h
    static const PowerInformationFn ask = [] {
        HMODULE library = LoadLibraryExW(L"powrprof.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return library ? reinterpret_cast<PowerInformationFn>(
                             reinterpret_cast<void*>(GetProcAddress(library, "CallNtPowerInformation")))
                       : nullptr;
    }();
    ULONG state = 0;
    if (!ask || ask(kSystemExecutionState, nullptr, 0, &state, sizeof(state)) != 0) return 0;
    return state;
}

} // namespace

std::string BackendName() { return "windows"; }

bool HasSystemPowerManager(std::string& name) {
    name = "Windows";
    return true;
}

int IdleSeconds() {
    LASTINPUTINFO last = {};
    last.cbSize = sizeof(last);
    if (!GetLastInputInfo(&last)) return -1;
    // Both are the 32-bit tick count; the difference is right across its wrap.
    const DWORD milliseconds = GetTickCount() - last.dwTime;
    return static_cast<int>(milliseconds / 1000);
}

bool IsIdleInhibited(std::string& who) {
    who.clear();                                // the system does not say which program
    return (ExecutionState() & ES_DISPLAY_REQUIRED) != 0;
}

bool ServeIdleInhibition(std::string& error) {
    error = "org.freedesktop.ScreenSaver is not served on this platform.";   // a log's words
    return false;
}
void StopServingIdleInhibition() {}

int  ScreenBrightness() { return -1; }
bool SetScreenBrightness(int, std::string&) { return false; }   // the core says it could not

bool IsOnBattery() {
    SYSTEM_POWER_STATUS power = {};
    // ACLineStatus: 0 on the battery, 1 on the mains, 255 unknown.
    return GetSystemPowerStatus(&power) && power.ACLineStatus == 0;
}

bool CanSuspend() { return false; }
bool Suspend(std::string&) { return false; }

} // namespace SystemPowerBackend
} // namespace UltraCanvas

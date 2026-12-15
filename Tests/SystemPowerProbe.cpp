// Tests/SystemPowerProbe.cpp
// What UltraCanvasSystemPower and the battery reading answer on this
// computer - a probe to run by hand on real hardware, where the automated
// tests cannot go: a laptop's backlight, its battery's time estimate, the
// suspend. It changes nothing unless asked to:
//
//   SystemPowerProbe                the readings, and the idle time over 3 s
//   SystemPowerProbe --dim          the screen to 30 % of its brightness for
//                                   3 s, then back (the desktop's dimming)
//   SystemPowerProbe --watch 60     idle time and inhibition once a second
//                                   for 60 s, serving the inhibition as a
//                                   desktop does: start a film in a browser
//                                   or a player meanwhile and it must show
//   SystemPowerProbe --suspend      suspend the computer now
//
// Exit code 0 when what was asked for worked (the readings always do).
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasSystemPower.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

using namespace UltraCanvas;

namespace {

    void Wait(int milliseconds) {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }

    std::string Time(int seconds) {
        if (seconds < 0) return "not reported";
        return std::to_string(seconds / 3600) + " h " + std::to_string(seconds % 3600 / 60) + " min";
    }

    void PrintReadings() {
        std::string name;
        const bool managed = UltraCanvasSystemPower::HasSystemPowerManager(&name);
        std::printf("backend:              %s\n", UltraCanvasSystemPower::GetBackendName().c_str());
        std::printf("system power manager: %s\n", managed ? name.c_str() : "none - a desktop dims and suspends itself");
        std::string who;
        const bool inhibited = UltraCanvasSystemPower::IsIdleInhibited(&who);
        std::printf("idle inhibited:       %s\n", inhibited ? ("yes, by " + who).c_str() : "no");
        const int brightness = UltraCanvasSystemPower::GetScreenBrightness();
        std::printf("screen brightness:    %s\n",
                    brightness < 0 ? "no backlight to set" : (std::to_string(brightness) + " %").c_str());
        std::printf("on battery:           %s\n", UltraCanvasSystemPower::IsOnBattery() ? "yes" : "no");
        const DesktopDeviceActivity activity = UltraCanvasDesktopShell::ReadDeviceActivity();
        if (activity.batteryPercent < 0) {
            std::printf("battery:              none\n");
        } else {
            std::printf("battery:              %d %%, %s\n", activity.batteryPercent,
                        activity.batteryCharging ? "charging" : "not charging");
            std::printf("  time to empty:      %s\n", Time(activity.batterySecondsToEmpty).c_str());
            std::printf("  time to full:       %s\n", Time(activity.batterySecondsToFull).c_str());
        }
        std::printf("can suspend:          %s\n", UltraCanvasSystemPower::CanSuspend() ? "yes" : "no");
        std::printf("idle time:            ");
        for (int i = 0; i < 4; ++i) {
            if (i) Wait(1000);
            std::printf("%s%d s", i ? ", " : "", UltraCanvasSystemPower::GetIdleSeconds());
            std::fflush(stdout);
        }
        std::printf("   (-1: not available; hands off the keyboard and it counts)\n");
    }

    int Dim() {
        const int before = UltraCanvasSystemPower::GetScreenBrightness();
        if (before < 0) {
            std::printf("dim: this screen has no backlight to set\n");
            return 1;
        }
        const int dimmed = std::max(1, before * 30 / 100);
        std::string error;
        if (!UltraCanvasSystemPower::SetScreenBrightness(dimmed, &error)) {
            std::printf("dim: %d %% -> %d %% failed: %s\n", before, dimmed, error.c_str());
            return 1;
        }
        std::printf("dim: %d %% -> %d %% (reads %d %%), back in 3 s\n", before, dimmed,
                    UltraCanvasSystemPower::GetScreenBrightness());
        Wait(3000);
        if (!UltraCanvasSystemPower::SetScreenBrightness(before, &error)) {
            std::printf("dim: back to %d %% failed: %s\n", before, error.c_str());
            return 1;
        }
        std::printf("dim: back at %d %%\n", UltraCanvasSystemPower::GetScreenBrightness());
        return 0;
    }

    int Watch(int seconds) {
        std::string error;
        if (!UltraCanvasSystemPower::ServeIdleInhibition(&error)) {
            std::printf("watch: org.freedesktop.ScreenSaver is not served here (%s); logind's inhibitors and the X "
                        "screen saver are still read\n", error.c_str());
        }
        for (int i = 0; i < seconds; ++i) {
            std::string who;
            const bool inhibited = UltraCanvasSystemPower::IsIdleInhibited(&who);
            std::printf("  idle %4d s   %s\n", UltraCanvasSystemPower::GetIdleSeconds(),
                        inhibited ? ("kept awake by " + who).c_str() : "nobody keeps the screen on");
            std::fflush(stdout);
            Wait(1000);
        }
        UltraCanvasSystemPower::StopServingIdleInhibition();
        return 0;
    }

    int SuspendNow() {
        std::string error;
        if (!UltraCanvasSystemPower::Suspend(&error)) {
            std::printf("suspend: refused: %s\n", error.c_str());
            return 1;
        }
        std::printf("suspend: accepted - the computer goes to sleep now\n");
        return 0;
    }

} // namespace

int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "--dim") return Dim();
    if (what == "--watch") return Watch(argc > 2 ? std::max(1, std::atoi(argv[2])) : 60);
    if (what == "--suspend") return SuspendNow();
    if (!what.empty()) {
        std::printf("usage: SystemPowerProbe [--dim | --watch <seconds> | --suspend]\n");
        return 2;
    }
    PrintReadings();
    return 0;
}

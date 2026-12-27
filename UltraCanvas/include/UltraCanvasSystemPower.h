// include/UltraCanvasSystemPower.h
// What a desktop needs to save power while nobody is at the computer: how
// long the person has been away, whether a program asked that the screen
// stay on (a film playing), the screen's backlight, and suspending the
// computer.
//
// doc-check: std::string error;
// doc-check: example
//   if (!UltraCanvasSystemPower::HasSystemPowerManager()) {
//       const int idle = UltraCanvasSystemPower::GetIdleSeconds();
//       if (idle >= 300 && !UltraCanvasSystemPower::IsIdleInhibited()) {
//           UltraCanvasSystemPower::SetScreenBrightness(20, &error);
//       }
//   }
//
// Who needs it: a desktop that is the only one in its session. The CPU's
// frequency and sleep states, the fans, and the shutdown when the battery is
// empty stay with the operating system whatever draws the desktop; dimming
// the screen and suspending on idle are, on Linux, the desktop
// environment's job - a session with no GNOME, Plasma or Xfce power manager
// has nobody doing it. HasSystemPowerManager() says which case this is:
// true on Windows and macOS (the system does it, and its own settings
// decide when), true on Linux when a desktop environment's power manager is
// on the session bus, false when the desktop has to do it itself.
//
// Every call is synchronous and quick (a query to the X server, a file under
// /sys, one call on the system bus); Suspend returns when the system has
// accepted the request, not when the computer wakes again.
//
// Backends: Linux (the X server's IDLETIME counter for the idle time, or
// the compositor's ext-idle-notify in a Wayland build; logind on the system
// bus for the inhibitors, the backlight where its file is not writable, and
// the suspend; /sys/class/backlight and /sys/class/power_supply).
// Windows and macOS dim the screen and suspend themselves
// (HasSystemPowerManager() is true); the idle time, whether a program keeps
// the screen on and whether the computer runs on its battery are read there
// too, the brightness and suspending say "not available". Everywhere else
// nothing is read (-1, false).
// Version: 1.1.0 - GetIdleSeconds, IsIdleInhibited and IsOnBattery on
//                  Windows and macOS
// Version: 1.0.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASSYSTEMPOWER_H
#define ULTRACANVASSYSTEMPOWER_H

#include <string>

namespace UltraCanvas {

    class UltraCanvasSystemPower {
    public:
        // "logind+x11", "logind", "windows", "macos", or "null" where nothing
        // is read.
        static std::string GetBackendName();

        // ===== WHO DIMS AND SUSPENDS =====
        // Whether something else already dims the screen and suspends the
        // computer when the person is away: the operating system (Windows,
        // macOS), or a desktop environment's power manager running in this
        // session (Linux; `name` receives which, "GNOME", "Plasma", ...). A
        // desktop does neither itself while this is true - two programs
        // restoring the backlight after each other end at the wrong level.
        static bool HasSystemPowerManager(std::string* name = nullptr);

        // ===== HOW LONG THE PERSON HAS BEEN AWAY =====
        // Seconds since the last key press or pointer movement anywhere in
        // the session; -1 where the backend cannot tell. On Wayland the
        // compositor says "idle" and "back", not a number: the time reads 0
        // for the first seconds and while a window keeps the screen on, and
        // counts from when a call noticed - ask about once a second.
        static int GetIdleSeconds();
        // Whether a program asked that the session not be treated as idle -
        // a film playing, a presentation. Both ways a program asks are
        // honoured: logind's idle inhibitors (`systemd-inhibit --what=idle`)
        // and, once ServeIdleInhibition runs, org.freedesktop.ScreenSaver's
        // Inhibit, which browsers and players call. `who` receives the
        // program's own name for itself. On X11 a suspended X screen saver
        // (XScreenSaverSuspend) counts too, as "X screen saver".
        static bool IsIdleInhibited(std::string* who = nullptr);
        // Serve org.freedesktop.ScreenSaver (Inhibit, UnInhibit) on the
        // session bus, so that the programs that ask there have somebody to
        // ask: without it a browser's film is dimmed like an idle screen.
        // False with the reason when the name is taken (a screensaver
        // already serves it - its inhibitions are its own business) or there
        // is no session bus. A program that quits without UnInhibit loses
        // its inhibition. Safe to call twice.
        // On X11 the caller also becomes the X screen saver until
        // StopServingIdleInhibition (a window nobody sees in place of the
        // blanking, a timeout of 20 seconds), which is what lets
        // IsIdleInhibited see a suspended saver; the user's own timeout is
        // put back at the end. See the module's documentation.
        static bool ServeIdleInhibition(std::string* error = nullptr);
        static void StopServingIdleInhibition();

        // ===== THE SCREEN'S BACKLIGHT =====
        // The built-in screen's brightness, 0..100 of what the panel can
        // do; -1 where there is no backlight to set (a desktop computer's
        // monitor, a virtual machine).
        static int GetScreenBrightness();
        // 1..100; 0 is refused, since on many panels it switches the light
        // off altogether. False with the reason in `error`.
        static bool SetScreenBrightness(int percent, std::string* error = nullptr);

        // ===== BATTERY OR MAINS, AND SUSPEND =====
        // Whether the computer is running down its battery right now: a
        // battery that reports "discharging". False on mains power, with a
        // battery held at a charge limit, and with no battery.
        static bool IsOnBattery();
        // Suspend to RAM, as a desktop's "Suspend" does. CanSuspend() is
        // false where the system would refuse (or there is no call for
        // it); Suspend returns false with the reason.
        static bool CanSuspend();
        static bool Suspend(std::string* error = nullptr);
    };

} // namespace UltraCanvas

#endif // ULTRACANVASSYSTEMPOWER_H

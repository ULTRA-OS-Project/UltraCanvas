# UltraCanvasSystemPower

<!-- doc-check: std::string error; -->

What a desktop needs to save power while nobody is at the computer: how long
the person has been away, whether a program asked that the screen stay on (a
film playing), the screen's backlight, and suspending the computer.

```cpp
#include "UltraCanvasSystemPower.h"

if (!UltraCanvasSystemPower::HasSystemPowerManager()) {
    const int idle = UltraCanvasSystemPower::GetIdleSeconds();      // -1: not reported
    if (idle >= 300 && !UltraCanvasSystemPower::IsIdleInhibited()) {
        UltraCanvasSystemPower::SetScreenBrightness(20, &error);    // dim
    }
}
```

**Who needs it.** A desktop that is the only one in its session. The CPU's
frequency and sleep states, the fans, and the shutdown when the battery is
empty stay with the operating system whatever draws the desktop. Dimming the
screen and suspending on idle are different: on Windows and macOS the system
does them by its own power settings, but on Linux they are the desktop
environment's job, and a session with no GNOME, Plasma or Xfce power manager
has nobody doing it. `HasSystemPowerManager()` says which case this is, and
the ULTRA OS desktop ([UltraDesktop](../UltraDesktop/README.md)) dims and
suspends only where it answers false.

Headers: `UltraCanvasSystemPower.h`; `UltraCanvasSystemPowerBackend.h` is the
internal contract with the platform backend.

## Calls

Every call is static, synchronous and quick: a query to the X server, a file
under `/sys`, one call on the system bus.

| Call | What it answers |
|---|---|
| `HasSystemPowerManager(std::string* name = nullptr)` | Whether something else already dims the screen and suspends on idle: Windows or macOS itself, or on Linux a desktop environment's power manager on the session bus (`name`: "GNOME", "Plasma", "Xfce", "MATE", "Cinnamon"). A desktop does neither itself while this is true - two programs restoring the backlight after each other end at the wrong level. |
| `GetIdleSeconds()` | Seconds since the last key press or pointer movement anywhere in the session; `-1` where the backend cannot tell. On Wayland the compositor says "idle" and "back", not a number: the time reads 0 for the first 5 seconds and while a window keeps the screen on, and counts from when the call noticed - so ask about once a second. |
| `IsIdleInhibited(std::string* who = nullptr)` | Whether a program asked that the session not be treated as idle: a logind idle inhibitor (`systemd-inhibit --what=idle`), or - once `ServeIdleInhibition` runs - `org.freedesktop.ScreenSaver.Inhibit`, or on X11 a suspended X screen saver (`XScreenSaverSuspend`; `who` is "X screen saver", the server does not say which program). `who` is otherwise the program's own name for itself. |
| `ServeIdleInhibition(std::string* error = nullptr)`, `StopServingIdleInhibition()` | Serve `org.freedesktop.ScreenSaver` (`Inhibit`, `UnInhibit`, on `/org/freedesktop/ScreenSaver` and `/ScreenSaver`) on the session bus, so that the programs that ask there - browsers, players - have somebody to ask. False when the name is taken (a screensaver serves it) or there is no session bus. A program that quits without `UnInhibit` loses its inhibition. On X11 the caller also becomes the X screen saver for as long (see *Notes*): with a bus or without. |
| `GetScreenBrightness()` | The built-in screen's backlight, 0..100 of what the panel can do; `-1` where there is none to set (a desktop computer's monitor, a virtual machine). |
| `SetScreenBrightness(int percent, std::string* error = nullptr)` | 1..100; 0 is refused, since on many panels it switches the light off altogether. False with the reason. |
| `IsOnBattery()` | Whether the computer is running down its battery right now. False on mains power, with a battery held at a charge limit, and with no battery. |
| `CanSuspend()`, `Suspend(std::string* error = nullptr)` | Suspend to RAM, as a desktop's "Suspend" does. `Suspend` returns when the system has accepted the request, not when the computer wakes again; false with the reason. |
| `GetBackendName()` | `"logind+x11"`, `"logind+wayland"` (a Wayland build), `"windows"`, `"macos"`, or `"null"`. |

## Backends

| Platform | What answers |
|---|---|
| Linux | **Idle time:** the X server's `IDLETIME` counter (the SYNC extension), read on a connection of the module's own; a Wayland build asks the compositor (`ext-idle-notify-v1`, one notification of 5 seconds on a connection of the module's own) and reports `-1` where the compositor lacks the protocol. **Inhibitors:** logind's `ListInhibitors` ("idle" locks in "block" mode), the `org.freedesktop.ScreenSaver` service above, and on X11 the X screen saver's state (MIT-SCREEN-SAVER through `libXss`, loaded at run time where installed); on Wayland a window's `zwp_idle_inhibit` holds the compositor's notification back, so the idle time itself stays 0. **Backlight:** the firmware's or platform's device under `/sys/class/backlight` (else the first), written directly where the file is writable, else through logind's `Session.SetBrightness`. **On battery:** a power supply of type `Battery` - not a mouse's or keyboard's - that reports `Discharging`. **Suspend:** logind's `Manager.CanSuspend` and `Suspend`. **Power manager:** `org.gnome.SettingsDaemon.Power`, `org.kde.Solid.PowerManagement`, `org.xfce.PowerManager`, `org.mate.PowerManager`, `org.cinnamon.SettingsDaemon.Power` or `org.freedesktop.PowerManagement` owned on the session bus. |
| Windows | `HasSystemPowerManager()` is true ("Windows"): the system dims and suspends itself, so the brightness and suspending say "not available" (`-1`, false). **Idle time:** `GetLastInputInfo`, the whole session's keyboard, mouse and touch. **Inhibitors:** the system's execution state - a program that asked for the screen to stay on; Windows does not say which, so `who` is empty. **On battery:** `GetSystemPowerStatus`. |
| macOS | `HasSystemPowerManager()` is true ("macOS"), as on Windows. **Idle time:** the registry's `HIDIdleTime`. **Inhibitors:** the `PreventUserIdleDisplaySleep` power assertion; `who` is empty. **On battery:** the power source macOS says is providing. |
| Elsewhere | Nothing is read: `-1` and false throughout. |

## Trying it on a computer

`SystemPowerProbe` (built with the tests, `Tests/SystemPowerProbe.cpp`) prints
what the module and the battery reading answer on the computer it runs on -
the place to look first on a laptop, since no automated test has a backlight
or may suspend its runner:

```
SystemPowerProbe               # the readings, and the idle time over 3 s
SystemPowerProbe --dim         # the screen to 30 % for 3 s, then back
SystemPowerProbe --watch 60    # idle time and inhibition once a second
SystemPowerProbe --suspend     # suspend the computer now
```

With `--watch` running, a film in a browser or a player must show as
"kept awake by ...".

## Notes

- **Programs that keep the screen on through the X server alone.** One
  that *resets* the screen saver every few seconds (`XResetScreenSaver`:
  mpv, `xdg-screensaver reset`) sets the idle counter back to 0 with each
  call, so `GetIdleSeconds` never grows for it. One that *suspends* the
  saver (`XScreenSaverSuspend`: SDL games, older players) is told to nobody
  by the server, but it shows: the saver's timeout passes and the saver is
  still off. `IsIdleInhibited` reads that. For it to be readable before a
  screen would dim, `ServeIdleInhibition` sets the X screen saver to a
  timeout of 20 seconds and to show nothing (no blanking, no exposures) - so
  the X server no longer blanks the screen by itself while the caller runs.
  There is no saver window: while one is up, wherever it is, the server does
  not bring the windows it keeps a copy of itself (32-bit ones, and those with
  a backing store) to the screen, and they stand still until the next input.
  `StopServingIdleInhibition` puts the user's settings back - a timeout above
  32767 seconds, which no request can carry, by asking for the server's
  default, the only place one that long comes from; they are kept in a
  property on the root window meanwhile
  (`_ULTRACANVAS_SCREEN_SAVER_BEFORE`), so a caller that dies leaves the next
  one able to. Where another program is the saver already (a locker such as
  xss-lock) nothing is taken, and its timeout is read the same way; one that
  becomes the saver later gets the user's settings back at the next
  `GetIdleSeconds`. Without `libXss.so.1`, or with the saver switched off
  (`xset s off`) and not taken, a suspension is not seen. A program that
  suspends the saver while the person is already away is seen with the
  next input, not before.
- The reasons `SetScreenBrightness` and `Suspend` give go through `Tr`; what
  the system itself answered stays inside them as the system gave it.
- The battery's level and how long it lasts are part of
  [UltraCanvasDesktopShell](UltraCanvasDesktopShell.md)'s device activity
  (`batteryPercent`, `batterySecondsToEmpty`, `batterySecondsToFull`).

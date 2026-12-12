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
| `GetIdleSeconds()` | Seconds since the last key press or pointer movement anywhere in the session; `-1` where the backend cannot tell. |
| `IsIdleInhibited(std::string* who = nullptr)` | Whether a program asked that the session not be treated as idle: a logind idle inhibitor (`systemd-inhibit --what=idle`), or - once `ServeIdleInhibition` runs - `org.freedesktop.ScreenSaver.Inhibit`. `who` is the program's own name for itself. |
| `ServeIdleInhibition(std::string* error = nullptr)`, `StopServingIdleInhibition()` | Serve `org.freedesktop.ScreenSaver` (`Inhibit`, `UnInhibit`, on `/org/freedesktop/ScreenSaver` and `/ScreenSaver`) on the session bus, so that the programs that ask there - browsers, players - have somebody to ask. False when the name is taken (a screensaver serves it) or there is no session bus. A program that quits without `UnInhibit` loses its inhibition. |
| `GetScreenBrightness()` | The built-in screen's backlight, 0..100 of what the panel can do; `-1` where there is none to set (a desktop computer's monitor, a virtual machine). |
| `SetScreenBrightness(int percent, std::string* error = nullptr)` | 1..100; 0 is refused, since on many panels it switches the light off altogether. False with the reason. |
| `IsOnBattery()` | Whether the computer is running down its battery right now. False on mains power, with a battery held at a charge limit, and with no battery. |
| `CanSuspend()`, `Suspend(std::string* error = nullptr)` | Suspend to RAM, as a desktop's "Suspend" does. `Suspend` returns when the system has accepted the request, not when the computer wakes again; false with the reason. |
| `GetBackendName()` | `"logind+x11"`, `"logind"` (a Wayland build), or `"null"`. |

## Backends

| Platform | What answers |
|---|---|
| Linux | **Idle time:** the X server's `IDLETIME` counter (the SYNC extension), read on a connection of the module's own; a Wayland build reports `-1` (ext-idle-notify is not used yet). **Inhibitors:** logind's `ListInhibitors` ("idle" locks in "block" mode) and the `org.freedesktop.ScreenSaver` service above. **Backlight:** the firmware's or platform's device under `/sys/class/backlight` (else the first), written directly where the file is writable, else through logind's `Session.SetBrightness`. **On battery:** a power supply of type `Battery` - not a mouse's or keyboard's - that reports `Discharging`. **Suspend:** logind's `Manager.CanSuspend` and `Suspend`. **Power manager:** `org.gnome.SettingsDaemon.Power`, `org.kde.Solid.PowerManagement`, `org.xfce.PowerManager`, `org.mate.PowerManager`, `org.cinnamon.SettingsDaemon.Power` or `org.freedesktop.PowerManagement` owned on the session bus. |
| Windows, macOS | `HasSystemPowerManager()` is true ("Windows", "macOS"): the system dims and suspends itself. The other calls say "not available" (`-1`, false). |
| Elsewhere | Nothing is read: `-1` and false throughout. |

## Notes

- A program that keeps the screen on through the X server alone
  (`XScreenSaverSuspend`) is not seen: the idle counter keeps running for it.
- The reasons `SetScreenBrightness` and `Suspend` give go through `Tr`; what
  the system itself answered stays inside them as the system gave it.
- The battery's level and how long it lasts are part of
  [UltraCanvasDesktopShell](UltraCanvasDesktopShell.md)'s device activity
  (`batteryPercent`, `batterySecondsToEmpty`, `batterySecondsToFull`).

# UltraCanvasTrayIcon

<!-- doc-check: UltraCanvas::UltraCanvasApplication app; void ShowMainWindow(); void SetRecording(bool on); -->

A program's own icon in the notification area: the system tray on Windows,
the StatusNotifierItem area of a Linux desktop's panel, the menu bar on macOS.
A click on it brings the program forward; its menu holds what the program
offers without its window: open it, switch something on or off, quit.

It is what a program that keeps running without a window shows, so the
person can find it again: UltraClipboard, whose window closes after a copy
or starts hidden with the desktop, is the first user.

```cpp
#include "UltraCanvasTrayIcon.h"

UltraCanvasTrayIcon tray;
tray.onActivate = []() { ShowMainWindow(); };
tray.SetMenu({TrayMenuEntry::Item("Open", []() { ShowMainWindow(); }),
              TrayMenuEntry::Separator(),
              TrayMenuEntry::Check("Recording", true, []() { SetRecording(false); }),
              TrayMenuEntry::Item("Quit", [&app]() { app.RequestExit(); })});
std::string why;
if (!tray.Show("MyProgram", "media/appicon/MyProgram.png", "MyProgram", &why)) {
    // No notification area here (GNOME without the AppIndicator extension):
    // the program is reached some other way.
}
```

The other side — a desktop that *shows* other programs' icons — is
`UltraCanvasTrayHost` in [UltraCanvasDesktopShell](UltraCanvasDesktopShell.md).

## Calls

| Call | Meaning |
|---|---|
| `Show(id, iconFile, tooltip, &error)` | Puts the icon there; `id` is the program's name (what a desktop groups and remembers it by), `iconFile` any picture the framework reads (PNG, SVG ...), UTF-8. Called again while shown, it changes the picture and the tooltip. False, with the reason in `error`, where there is no notification area. |
| `Hide()` | Takes it away. The destructor does too. No callback runs once it returns. |
| `IsShown()` | Whether `Show` succeeded and `Hide` has not been called since. |
| `SetTooltip(text)` | The text shown when the pointer rests on it. |
| `SetMenu(entries)` | The menu, replacing the one before; shown or not. A check mark's state is part of the entry, so a program calls `SetMenu` again when it changes. |
| `onActivate` | A click on the icon (the left button; Enter on it on Windows). Set before `Show` or `SetMenu`. |
| `IsAvailable(&reason)` | Whether this desktop shows such icons at all — for a setting that would otherwise do nothing. |

A menu entry is a `TrayMenuEntry`: `Item(label, onSelect, enabled)`,
`Check(label, checked, onSelect)` or `Separator()`. Labels are plain text: an
underscore or an ampersand is shown as a character, never taken as a
mnemonic. A disabled entry calls nothing.

Callbacks run on the UI thread (`PostToUIThread`), whichever thread the
platform reports on; without an application (a test) they run on the
thread that reports.

## Where it shows

| Platform | How |
|---|---|
| Linux, the BSDs | A StatusNotifierItem on the D-Bus session bus, its menu a `com.canonical.dbusmenu` — what KDE Plasma, Xfce, Cinnamon, MATE, LXQt, UltraDesktop and GNOME with the AppIndicator extension show. The picture goes as pixmaps (16 to 64 px), so no icon theme is needed. It runs on a thread and a private connection of its own: the UI thread never waits on the desktop. `Show` fails when nothing owns `org.kde.StatusNotifierWatcher`; a panel that starts later (or again) gets the icon by itself. |
| Windows | `Shell_NotifyIcon` on a hidden window of the UI thread: a left click is `onActivate`, a right click opens the menu as a pop-up menu. The picture is drawn at the small icon size of the display (`SM_CXSMICON`), the program's own icon when the file cannot be read. Explorer starting again (`TaskbarCreated`) gets the icon back. |
| macOS | An `NSStatusItem` in the menu bar, 18 points high in its own colours. A click opens the menu there, as every menu bar item's does, so `onActivate` is never called: put the "Open" entry first. Must be shown from the main thread, the UI thread. |

Android, iOS and WebAssembly have none: `Show` and `IsAvailable` say so.

## Testing it

`Tests/TrayIconTest.cpp` shows an icon to the framework's own notification
area (`UltraCanvasTrayHost`) in the same process, on a session bus of the
test's own (`dbus-run-session`): the icon, tooltip, picture and menu arrive;
a click and the menu's entries reach their callbacks, a disabled one does
not; changes arrive; `Hide`, the destructor, and a panel that starts again.

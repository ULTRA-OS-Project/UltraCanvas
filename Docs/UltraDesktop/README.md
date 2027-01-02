# UltraDesktop

## Overview

UltraDesktop is the ULTRA OS desktop: the taskbar with the running
applications, the desktop organiser with the virtual desktops, the
Sticker board, the notes, the clipboard and the screenshot, and the info panel with the
devices and services — on one screen-sized window under everything else. It
is built from UltraCanvas elements on the
[UltraCanvasDesktopShell](../UltraCanvas/UltraCanvasDesktopShell.md) module,
which is where every question about windows, desktops, devices and installed
applications is answered, so the desktop itself never touches the window
system.

- User manual: [`Manual.md`](Manual.md) — the desktop task by task, using it
  as the Windows desktop and getting the Windows desktop back, and
  troubleshooting. This README is the reference.
- Source: [`Apps/UltraDesktop`](../../Apps/UltraDesktop/README.md)
- Version: its own, from the first line of [`CHANGELOG.md`](CHANGELOG.md).
  `cmake/UltraCanvasVersion.cmake` reads it into `ULTRADESKTOP_VERSION`,
  which the window title and `--version` print. The app does not move when
  the framework releases.
- Build option: `BUILD_ULTRADESKTOP` (on by default); target and binary
  `UltraDesktop`. It runs straight from the build tree: configuring links
  `build/share/media` to the repository's `media/`, where the bar icons and
  the default wallpaper are found.

## Layout

```
┌────┬──────────────────────────────────────────────────────────────┬────┐
│ ⚙  │                                                              │ 🕒 │  clock
│ ⋮⋮ │                                                              │30Oct│  and date
│╲   │                                                              │ 1  │  desktop
│ ╲  │                                                              │ 2  │  organiser
│ ▣  │                     wallpaper                                │ 3  │
│ ▣  │            (application windows float above)                 │ 📌 │  Sticker board
│ ▣  │                                                              │ 🗒 │  notes
│  ╲ │                                                              │ 📋 │  clipboard
│   ╲│                                                              │ 📷 │  screenshot
│ ▤  │                                                              │╱   │
│ 📁 │                                                              │ ✉14│  info panel
│ 🎨 │                                                              │ ⇧⇩ │  (devices and
│    │                                                              │ 🔊 │   services)
└────┴──────────────────────────────────────────────────────────────┴────┘
 taskbar                                                               right bar
```

The picture is the **Taskbar and toolbar** layout, the default. The
setting `layout` chooses between it and two others built from the same
groups (`UltraDesktopWindow::BuildBarsLayout`, `BuildDockLayout`,
`BuildPanelLayout`); see [The other layouts](#the-other-layouts).

### Taskbar

On the left by default; the settings move it to any other edge, or take it
off a screen, and `--edge top` moves it for one run. Three groups, joined by the S-curve wave
separators. The two waves mirror each other, so the dark band of running
applications narrows the same way at both ends, and each wave starts 4 px
from the icon next to it - as the right bar's wave does below the
organiser.

1. **System** — *ULTRA OS settings*, shown as the ULTRA OS logo with its
   lettering under the emblem, and the
   *app starter*. *ULTRA OS settings* starts **UOS-Settings**, the system's settings application
   (`Docs/UOSSettings/README.md`), which opens on its *Desktop* page.
2. **Running applications** — one button per application with open
   windows on the current desktop, with the application's own icon
   (resolved from its desktop entry, on Windows a Store application's tile
   icon from the shell; the first letter of its class when it has none).
   An application's windows share its button - by their class on X11, on
   Windows by the application identity the shell gives them
   (`appUserModelId`: every Explorer window is Explorer's), else by their
   program - and a grey count on the button says how many there are. A
   number the program puts on its icon - ChatCube's or Telegram's unread
   messages, sent on Linux as the Unity launcher API's
   `com.canonical.Unity.LauncherEntry` signal that KDE's and GNOME's panels
   show, or published as a desktop notice (*How the mail count gets there*
   below: ChatCube and UltraMail, on every system) - takes that place in red
   while it is above 0. The button
   is highlighted while one of its windows is active.
   - **One window:** a click activates it, or minimizes it if it already is
     active; a right-click offers *Activate*, *Minimize*, *Move to desktop
     …*, *Pin to taskbar* and *Close window*.
   - **Several windows:** rest the pointer on the button and their pictures
     open beside it (above it with the taskbar at the bottom, below it at
     the top) - one tile per window with its icon, title and a picture of
     the window, the active one framed, a minimized one showing its icon.
     A click on a tile brings that window forward, its **×** asks it to
     close. The pictures follow the pointer along the bar to the next
     application and close shortly after it leaves both. A click on the
     button opens or closes them at once. A right-click lists the windows,
     with *Minimize all*, *Pin to taskbar* and *Close all windows*. On
     Windows each window draws its own picture and on Wayland the
     compositor copies it, so a covered window shows its own content; on
     X11 the picture is the window's place on the screen, which shows
     whatever lies on top of it there. A Wayland compositor without window
     capture (`ext-image-copy-capture-v1`) gives no picture: the tile shows
     the application's icon.

   Drag a button to reorder. When the buttons no longer fit, they first
   move closer together, then get a smaller highlight around the same
   icon; when the group is full even so it scrolls with the mouse wheel. New applications join at the end.
3. **Pinned** — the *RAM disc* (UltraFiler shows its RAM disc, or opens the
   *New RAM disc* dialog when there is none - `UltraFiler --ram-disc`; a
   folder set in the settings opens instead), *UltraFiler*, and the applications the
   user pinned. UltraFiler shows its own icon in its colours, and its
   windows are on this button, not among the running applications: with
   none open a click starts UltraFiler, with one it raises or minimises it
   as a running button does, with several it opens the menu of them; the
   button is pressed while one has the focus and counts them when there are
   several, and its right-click menu has *New window*, the open windows,
   *Minimize all* and *Close*. A file manager other than UltraFiler
   (`filerProgram`) keeps the folder glyph, and its windows stay on the
   running bar. The applications the
   user pinned - from a running window's menu or a tile's in the
   Applications window - each with its own icon, one click to start, and
   *Unpin from taskbar* on its right-click menu. While a pinned program has
   no running button - ChatCube with only its tray icon left - its own
   number (as on a running button) is on the pin, in red. The pins are kept in the
   settings by the program's path (on Windows the shortcut or the Store
   application's id), so a renamed application stays pinned, and one that is
   uninstalled shows again when it is back.

The settings button's right-click menu also offers *Lock screen* (Super+L)
and - on Linux, and on Windows as the shell - *Sign out*, *Restart* and
*Shut down*, each asked first, through
[UltraCanvasDesktopShell](../UltraCanvas/UltraCanvasDesktopShell.md)
(logind on Linux, `ExitWindowsEx` and `LockWorkStation` on Windows).

The taskbar's edge and the right bar are reserved with the window manager
(`ReserveScreenEdges` in the module), so maximised and tiled application
windows stop short of the bars instead of covering them.

With several monitors the desktop window covers the **primary** monitor (the
one the session marks, else the one at the origin), and every other monitor
gets a window of its own with the wallpaper and, where the settings say so,
[bars of its own](#bars-on-every-screen); a monitor plugged in later is
covered within seconds, and when the primary moves (`xrandr --output <name> --primary`, the display settings) the desktop
follows within seconds - its window is made anew on the new primary, the
bars with it, and the old one closes. On X11 an
edge is reserved only where the primary lies on that edge of the whole
screen: with the primary on the left of a second monitor the taskbar on its
left edge is reserved, the right bar between the two is not (a strut is
measured from the screen's edge, and one across the other monitor would push
its windows aside), so a maximised window on the primary may cover the right
bar there - put the toolbar on the left, the top or the bottom edge in that
arrangement, or make the right-hand monitor the primary. The same goes for a
bar on another screen's inner edge. On Windows every edge can be reserved.

### Bars on every screen

Each screen (monitor) has its own choice of layout, whether the taskbar and
the toolbar show there, and on which edge each lies (`ScreenBars` in
`UltraDesktopSettings.h`). The primary monitor's is in the settings' own
fields - `layout`, `taskbarEdge`, `taskbarShown`, `toolbarEdge`,
`toolbarShown` - and every other screen's in `screens`, by the monitor's
name (`HDMI-1`, `DISPLAY2`), so the choice follows a monitor that is moved or
plugged in again. A screen `screens` does not name shows the wallpaper alone.

- The **taskbar** is the ULTRA OS settings, the Applications button, the
  running applications and the pins; the **toolbar** the clock, the weather,
  the organiser and the info panel (the *right bar* of this page: the right
  edge is its default). In the `bars` layout each goes on any of the four
  edges: a lying toolbar is the strip of the `dock` layout; lying bars run
  the screen's whole width, upright ones between them; on the same edge the
  taskbar is the outer one. In `dock` the edges are fixed and either bar can
  be left out - without the dock the strip has the Applications button. The
  `panel` is on the left, or on the right with `taskbarEdge` `right`.
- Every screen's bars show the same badges, tray icons and device states, and
  all running applications, or with `appsShown` `screen` those of their own
  screen (below). A click acts on its own screen - the
  panels, the window pictures, the menus and the boards open there, and so do
  the programs started: UltraDesktop names the monitor last clicked on
  (`SetLaunchScreenProvider`), and a program that runs already brings its
  window over. A board, the clipboard, the Apps window, the Task Manager or
  the clock's settings open on another monitor come over with the click.
- The desktop icons and the sticky notes are the primary monitor's; files
  dropped on another screen's wallpaper join them. Notifications show on the
  primary monitor. Alt+Tab, the Super key and Super+V open on the monitor the
  mouse pointer is on (on Wayland, which does not say where that is, the
  primary one).
- **Desktop layout** and the edge under **Taskbar** on the right-click menus of
  a bar or the wallpaper change the screen they were opened on; whether the
  taskbar hides is the same on all.
- Beside Explorer (Windows) a screen without bars keeps Explorer's desktop;
  one that is given bars is covered by UltraDesktop.

In the code a screen is a `DeskScreen` (its window, bars and the elements on
them); `at_` is the one being built, refreshed or clicked, `ForEachScreen`
does one thing on all of them.

### The order of the running applications

`appOrder` - UOS-Settings, *Desktop > Taskbar > App order*:

- `automatic` (the default): by last use. The application used last is on
  top of an upright bar (`appOrderVertical`: `top`, or `bottom`) and on the
  right of a lying one (`appOrderHorizontal`: `right`, or `left`); the one
  used before it is next to it, and so on. The dock follows the horizontal
  rule, the panel the vertical one. The buttons keep their places while the
  pointer is on them or a window picture is open, and for 0.8 seconds after,
  so nothing moves away under a click. A bar with more buttons than fit
  scrolls to the end the last used one is at.
- `manual`: new applications join at the end and a button is dragged where
  it should be. The order is one for all screens. Switching to `manual`
  keeps the order shown at that moment.

### The applications of each screen

`appsShown` - UOS-Settings, *Desktop > Taskbar > Apps shown* - matters where
more than one screen has a taskbar:

- `all` (the default): every taskbar shows all running applications.
- `screen`: each taskbar shows the applications with a window on its own
  screen, and only those windows in their pictures, menus and count. An
  application with windows on two screens has a button on both. A window
  across two screens is on the one with the most of it
  (`TaskbarOfWindow`, `UltraDesktopAppOrder.h`); one on a screen without a
  taskbar is on the main screen's, or on the first taskbar there is. A window
  moved to another screen takes its button along within a second. A Wayland
  compositor tells nobody where another program's window is
  (`GetWindowBounds`): there every taskbar goes on showing them all.

The pins are the same on every taskbar, and so is UltraFiler's button, which
stands for all UltraFiler windows.

### Right bar

- **Clock**, at the top of the bar, white on black (black on white in the
  light theme): the framework's gauge element in its clock mode
  ([UltraCanvasGaugeDiagramElement](../UltraCanvas/UltraCanvasGaugeExamples.md#clock-designs)),
  which keeps time on its own, by default the classic dial over the date
  ("30 Oct"); the tooltip has the whole date and time. A click opens the
  clock panel beside the bar: the time large, in the bar's design and in
  figures (the gauge's digital clock), today in words, the month on the
  calendar view with today marked, and **Clock settings...**.
- **Clock settings** (`UltraDesktopClockSettings`), which a right click on the
  clock opens: on the left the clock as the bar shows it, larger, on the bar's
  ground; on the right the gauge's twelve designs as small clocks that run
  (`UltraCanvasGalleryPicker`), **Seconds** on or off (the Roman dial has
  none), **Hours** as the regional format writes them, 24 or 12, the **Name of
  the day** (off, *Mo*, *Monday*) and the **Date** (off, *28 Dec*, *28/12*,
  *28/12/2026*), each choice written as it reads today. A change shows on every
  screen's bar at once; **Restore defaults** is the dial over the date. Kept as
  `clock` in the settings.
- **Weather**, under the clock: the picture for the weather now
  (`media/icons/weather/*.svg`, from the WMO code Open-Meteo answers) over
  the temperature; the tooltip names the place and the weather. A click
  opens the weather panel (`UltraDesktopWeatherPanel`): the place with
  **Change** (Open-Meteo's geocoding, in the desktop's language), the reading
  now, seven days, °C / °F, **On the bar** and **Widget board**; a right
  click offers the units, the panel, the board and hiding it. In the dock
  layout it sits before the clock on the top strip, in the panel layout
  before the clock in the panel's head. `widgets.weatherOnBar` in the
  settings, *Weather beside the clock* on the wallpaper's menu.
- **Desktop organiser**: the virtual desktops as numbered toggles — the
  settings' count, or more where the window manager has more (read at
  start-up and followed when it changes); choosing a count in the settings
  asks the window manager for that many, and a button past the manager's
  count asks for it when clicked. Desktop 1 is the wallpaper's: a click on
  it while on it minimises its windows. Then the tool group: the
  *Sticker board* (the pinboard), the *widget board* (four tiles) and the
  *notes* toggles, the *clipboard*,
  *screenshot* and *UltraToDo* ([UltraToDo](../UltraToDo/README.md) as a board),
  each with the application's own icon in its colours
  (`media/appicon/UltraStickerboard.svg`, `UltraWidgets.svg`,
  `UltraNotes.svg`, `UltraClipboard.svg`, `UltraSnip.svg`, `UltraToDo.svg`);
  the clipboard button turns to the bar's crossed-out glyph while recording
  is paused.
  Those three toggles and UltraToDo show one at a time: opening one closes the one that was
  open, also when it opens from a menu, the weather panel or a file dropped on
  the wallpaper (`PutAwayOtherBoards`), and a click on the open one closes it.
  The clipboard and the screenshot are applications with windows of their own
  and leave the boards as they are.
  UltraToDo's board is a window of UltraToDo, which alone keeps the tasks and
  their reminders: the button starts `UltraToDo --board <place>` with the work
  area of its monitor, and the running copy takes it (`ToggleToDoBoard`). The
  desktop knows the board among the windows by its title, *UltraToDo* without
  a version (`DesktopSettings::IsToDoBoard`), so the button also follows when
  the board is closed from its own cross; the board is not on the taskbar or
  among the windows of Alt+Tab, nor minimised with a desktop's windows. When
  the bars move, `--move-board` moves it once they have settled. It is not
  opened again when the desktop starts.
  The tools are ordered by how often they are used (`toolOrder` `"use"`, the
  default): a click on one counts as a use (a toggle when it opens its
  board, not when it closes it), and a tool moves up past the one above it
  once it has been used clearly more often - more than that one's count and
  a tenth of it, at least one more - so two tools used about as often do not
  swap at every click. The new order is applied once the pointer has been
  off the tools for 1.5 s, so a button never moves from under it, and when
  the bars are built. The counts, in the order shown, are `toolUses` in the
  settings; they all halve once they add up past 1,000, so the order follows
  recent habits. `"fixed"` keeps the usual order (UOS-Settings → Desktop → Toolbar →
  *Tool order*, or *Tools ordered by use* on the wallpaper's right-click
  menu); the uses are counted either way.
  The windows of UltraClipboard, UltraSnip and UltraToDo stay off the
  taskbar's running applications, since their buttons are here, unless
  `toolAppsOnTaskbar` is set (UOS-Settings → Desktop → Taskbar → *Tool applications*,
  or the wallpaper's right-click menu). A click
  on the screenshot button opens [UltraSnip](../UltraSnip/README.md) to snip
  an area; its right-click menu offers a window, the whole screen, a video
  recording of each, *Screenshot now, to Pictures* (the whole screen to
  `~/Pictures/Screenshots/Screenshot <date> <time>.png` without UltraSnip; the
  button shows a green dot for three seconds and its tooltip names the file)
  and *Open UltraSnip*; `Super+Shift+S` from any window snips an area. Where
  UltraSnip is not installed beside the desktop, the click takes the plain
  screenshot.
- **Clipboard**: the desktop records every copy into the clipboard history
  ([UltraCanvasClipboardHistory](../UltraCanvas/UltraCanvasClipboardHistory.md)),
  on disk and encrypted, leaving out copies a password manager marks as
  secret. The clipboard button opens [UltraClipboard](../UltraClipboard/README.md),
  the whole history in a window of its own (a copy running in the background
  comes forward). `Super+V` from any window opens the quick panel, for
  picking what to paste: a search field, the pinned entries and the ten latest (typing
  searches the whole history), each with a thumbnail and Copy, Edit and
  Delete. What the program being pasted into takes comes first, under "For
  <program>" and chosen - the newest images for a paint program, files for
  a file manager, code and text for an editor - from its desktop entry's
  categories and file types; the bar's button uses the window that had the
  focus before it was clicked. Up / Down choose, Enter copies, Delete deletes (with Undo), F2
  edits in [UltraClipboard](../UltraClipboard/README.md), Escape closes; the
  *Recording* switch pauses the history and *Open UltraClipboard* shows all
  of it. Right-click the button for *Pause recording*, *Quick panel*
  and *Clear history*; while recording is paused the button is crossed out.
  Where UltraClipboard is not installed beside the desktop, the button opens
  the quick panel instead.
  When a program that made a copy quits, the desktop puts that copy back on
  the clipboard, so it can still be pasted. Without a history (a build
  without SQLite) the button shows a menu of this session's last fifteen
  copies, as before.
- **Info panel**, anchored to the bottom: Email, Chat (where ChatCube is
  installed: its unread messages; a click opens it), Notifications,
  Internet/LAN, VPN, Bluetooth, Wi-Fi, USB, Keyboard, Webcam, Microphone,
  Loudspeaker, Battery and Task Manager, then the tray icons. Each can be
  switched off: the icon's right-click menu is titled with its name (*USB*,
  *Wi-Fi*, *Loudspeaker*) and has an on/off switch in that title - green on,
  red off; the menu stays open after a switch, so the icon can be switched
  back on at once - or
  UOS-Settings > Desktop > Toolbar, which *Info bar icons...* on the same
  menu opens (`hiddenInfoItems` in `desktop.json`). On a screen less than 960 pixels
  high the icons are smaller, and those that still do not fit fold into a
  chevron menu at the bar's foot, least used first - keyboard, VPN, USB,
  Task Manager, LAN, email, chat, notifications - so the webcam's and
  microphone's in-use dots stay in sight. The markers:

  | Marker | Meaning | On |
  |---|---|---|
  | red dot | a device is on, or a link is down | webcam in use, microphone recording, Bluetooth powered; Internet/LAN with no link, Wi-Fi present but not joined |
  | green dot | a link is up | Wi-Fi joined |
  | yellow dot | activity | loudspeaker playing, VPN up |
  | struck-through symbol | switched off | all microphones, all cameras |
  | grey pill | a count or a value | Email unread (from UltraMail), chat messages unread (from ChatCube, while it runs), notifications unread (from UltraNotifications, while it runs), USB devices attached, battery percentage (green while charging, red from the first warning level down - 25 % unless changed), keyboard layout - a wide pill grows inward, so "100" stays on the screen |

  The battery's icon itself shows the charge, read every 2 seconds: its
  fill is as long as the battery is full, to the pixel (10 pixels, one per
  10 %; complete only at 100 %, at least one while any charge is left),
  drawn on the icon's own pixel grid so it stays sharp. Full: green inside
  the white outline. Charging: green with a white bolt. At the first
  warning level or below (25 % unless changed) on battery: red.
  The percentage badge can be switched off - *Show the percentage* on the
  battery's right-click menu, or UOS-Settings > Desktop > Toolbar > *Battery*
  (`batteryPercent` in `desktop.json`); the tooltip still says it.

  **Battery warnings.** When the battery, not charging, has fallen to the
  first level (25 %) the desktop shows a notification with the amber stripe
  of a warning - "Battery low: 25%", how long the battery still lasts
  ("About 40 min left."), what to do, and *Battery details...*. At the
  second level (5 %) it shows "Battery almost empty: 5%" in the first one's
  place, with the red stripe of a critical notification. Neither goes by
  itself: each stays until it is closed or the battery charges, so a
  warning is not missed by whoever was not looking. A click on the text or
  the button opens the battery panel, which then says the same; the panel
  also says how long the battery lasts, or how long until it is full while
  it charges ("Full in about 1 h 10 min."). The time is the system's
  estimate from the rate of the moment and is left out while there is none
  (just after the plug is pulled; no time to full on Windows). Each warning
  comes once in a discharge: again only
  after the battery has charged, or risen three percent above the level;
  a battery already under both levels at the start gets the second only.
  The two levels are UOS-Settings' *First battery warning* and *Second
  battery warning* (Desktop; *Battery warnings...* on the battery's
  right-click menu opens the page), each at one of a few levels or *Off* -
  `batteryLowPercent` and `batteryCriticalPercent` in `desktop.json`, 0 for
  off, else 1 to 99 with the second below the first. A running desktop
  follows a change at once; the battery's icon is red from the first level
  down (from 25 % while that warning is off). A hidden battery icon still
  warns. Where the build has no notification toasts the warning is a
  dialog. The warnings only say it: what the computer does when the
  battery is empty - sleep, hibernate, shut down - and how the processor
  saves power stay with the operating system (Windows' power plan, UPower
  and systemd-logind on Linux), also where UltraDesktop is the shell.

  **While nobody is at the computer.** Dimming the screen and suspending
  on idle are the one part of power saving that, on Linux, is the desktop's
  job. Where UltraDesktop is the only desktop in the session it does both:
  after 5 minutes without a key press or a pointer movement the screen is
  dimmed to 30 % of its brightness, and lit again the moment the person is
  back; after 15 minutes on the battery the computer is suspended (on mains
  power: never, unless chosen). The three times are UOS-Settings' *Dim the
  screen after*, *Suspend on battery after* and *Suspend on mains power
  after* (Desktop), each one of a few times or *Never* - `idleDimMinutes`,
  `idleSuspendBatteryMinutes` and `idleSuspendMainsMinutes` in
  `desktop.json`, 0 for never, else 1 to 1440 minutes; a running desktop
  follows a change at once. Details:
  - **A film keeps the screen on.** The desktop serves
    `org.freedesktop.ScreenSaver`, which browsers and players ask for the
    screen to stay on, and honours logind's idle inhibitors
    (`systemd-inhibit --what=idle`). While a program asks, the screen is
    neither dimmed nor the computer suspended; a program that quits loses
    its say. On X11 a player that only tells the X server counts as well:
    one that resets the X screen saver every few seconds never lets the
    idle time grow, and one that suspends it is seen - for that the desktop
    is the session's X screen saver while it runs (nothing is blanked by
    the X server meanwhile; the X saver's own timeout is put back when the
    desktop ends). On Wayland a window's idle inhibition is the
    compositor's to honour: it reports no idle time while one is shown.
  - **Not beside another power manager.** With GNOME's, Plasma's, Xfce's,
    MATE's or Cinnamon's power manager in the session, and on Windows and
    macOS, the system does this by its own settings and UltraDesktop leaves
    it alone (`UltraCanvasSystemPower::HasSystemPowerManager`); UOS-Settings
    says so on the three fields.
  - **What it needs.** The idle time comes from the X server, or in a
    Wayland session from the compositor (`ext-idle-notify`: sway, labwc,
    KWin, Hyprland and the other wlroots compositors; with one that lacks
    it nothing is dimmed or suspended); the
    backlight is a laptop panel's - a monitor of its own has none, and is
    left to the X server's display power management (DPMS, `xset dpms`); the suspend is logind's. A
    brightness key pressed while the screen is dim is the person's choice
    and is kept.
  - **Once per stretch.** A computer that wakes without anybody touching
    it is not sent back to sleep at once: the next suspend comes only
    after somebody has used it again.

  The tooltip of every icon says it in words ("Wi-Fi: HomeNet",
  "Battery: 84%, charging", "Loudspeaker: 63%, playing"). Clicking
  opens what the icon is about: Email starts UltraMail, the bell
  UltraNotifications (every notification after its pop-up has gone), the LAN and
  VPN icons UltraNetMonitor, Wi-Fi and Bluetooth their panels (below), USB,
  keyboard, webcam, microphone and battery a panel saying what is attached
  or in use with a button on to Device Explorer or the Task Manager, the
  loudspeaker its volume panel, and the last icon the Task Manager.
- **Microphone and webcam, switched off**: their panels begin with *All
  microphones* / *All cameras* and a *Switch off* button (*Switch on* once they
  are off). It is for every program and every device at once, and the icon is
  struck through for as long as it lasts. While a panel is open it follows what
  happens: a program that starts or stops listening shows within three seconds.
  - *Microphones* are muted in the sound server - PulseAudio or PipeWire on
    Linux, every capture endpoint on Windows. A program that is listening goes
    on and hears silence. What the loudspeaker plays is no microphone and is
    left alone, so a recording of the computer's sound still has it.
  - *Cameras* on Linux are taken from the system through the USB device's
    `authorized` switch: gone for every program, one that is filming included,
    until they are switched on, plugged in again or the computer restarts. The
    switch belongs to the administrator, so the panel says that it *asks for
    the administrator's password* (`pkexec`) unless the distribution has made
    it writable. ULTRA OS has, for the group `video`: the udev rule
    `70-ultraos-camera-switch.rules` of its package `ultraos-session`
    ([Distro](../../Distro/README.md#the-session)). A camera's built-in microphone goes with it, and a camera that is
    not connected by USB cannot be switched: the panel says so.
  - On Windows the cameras' switch is the person's own privacy setting
    (Settings > Privacy & security > Camera); a program that is already filming
    may keep its picture until it is restarted. Where an administrator has
    switched the cameras off for the whole computer, or UltraDesktop runs from
    the Microsoft Store, the panel says why it cannot switch them.
  - Not on macOS, where UltraDesktop is no shell.
- **USB**: the USB panel lists the drives plugged in (USB sticks, external
  disks, memory cards - never the system's own) with their size and where
  they are mounted, each with *Safely remove*: its volumes are unmounted once
  everything is written out and the drive is powered off, after which the
  panel says it can be pulled out - or that a program still has a file open
  on it, which it also says in a warning dialog (over the panel, or over the
  desktop when the panel has closed meanwhile), so that a drive that is not
  ready is not pulled out unnoticed. While one drive is being removed the
  other *Safely remove* buttons are grey. A drive's size and mount point
  stand on a line of their own under its name and button. Below them, the
  other USB devices. The list follows what is
  plugged in while the panel is open. Through UDisks2 on Linux,
  Windows' "Safely Remove Hardware", and Finder's Eject on macOS.
- **Wi-Fi**: the Wi-Fi panel beside the bar - Wi-Fi on a switch, the network
  joined, and the networks in reach, each with its signal, security and
  state on a line of its own under its name and buttons ("connecting..."
  while it is being joined), and the signal again as a bar of five
  sections under its *Connect* / *Disconnect* button: one section lit for
  each fifth of the signal's strength, to be read at a glance. *Connect*
  joins a saved or open network at once; on a new one that needs a password
  it opens the password field in the list, directly under that network's
  name, with *Join* and *Cancel* beside it (the password is kept only once
  the network has been joined, so a mistyped one is not saved). *Disconnect*
  leaves the network, *Forget* deletes its saved password, *Scan* looks
  again, *Traffic* opens UltraNetMonitor. Whatever fails - a wrong password,
  a network out of reach, a switch that does not move - says why in a
  warning dialog over the panel, which stays open under it; after a wrong
  password the field is back under the network for another try, and a
  failure that comes after the panel was closed still shows its dialog. The
  list is read again every five seconds while the panel is open (it stands
  still while a password is typed). The status line at the panel's foot is
  as tall as its text, up to five lines. Through
  NetworkManager on Linux, Windows' Wi-Fi service, and CoreWLAN on macOS,
  which shows network names only once Location Services allows UltraDesktop
  (the panel says so until then). On Windows and macOS *System settings*
  opens the system's own page.
- **Bluetooth**: the Bluetooth panel - Bluetooth on a switch, *My devices*
  with *Connect* / *Disconnect* and *Remove* (unpair), the device's kind and,
  where it reports it, its battery on a line of their own under its name and
  buttons, and *Add device*, which looks for devices in pairing mode for a
  minute and lists them with *Pair* (pair, trust, connect). Where the
  system reports how strongly a device is received (BlueZ on Linux, while
  it looks for devices), the device's first button has the same bar of five
  sections under it as a Wi-Fi network's, and every row is as tall while
  any has one. The row of a
  device being paired, connected, disconnected or removed says so in that
  line ("Keyboard · connecting..."). Whatever fails -
  a pairing, a connection, the switch - says why in a warning dialog over the
  panel, as in the Wi-Fi panel; a pairing refused in the panel's own prompt
  does not. Through BlueZ on Linux, the Bluetooth API on Windows, IOBluetooth
  on macOS. Windows switches Bluetooth on and off only in its own settings,
  which *System settings* opens, and shows its own prompt when a device wants
  a code. On Linux and macOS the panel shows the code itself: the six digits
  to type on a keyboard (then Enter), *Yes, pair* / *No* when a phone shows a
  number to compare, or a field for a PIN. On Linux UltraDesktop is the
  system's pairing agent from the start, so when a phone starts pairing
  with the computer, or a device that is not trusted asks to connect, the
  panel opens by itself and asks.
- **Loudspeaker**: the volume panel beside the bar - the output's name, its
  volume on a slider, its mute on a switch - through the sound server
  (PulseAudio or PipeWire on Linux, Core Audio on Windows; the panel says so
  when none answers). The icon shows a red dot while muted and reads the
  output again every two seconds, so a change made with the keyboard's
  volume keys shows. It is a headset instead of a loudspeaker while the sound
  goes to headphones, a headset or earphones, and blue while the output -
  either kind - is connected by Bluetooth; the tooltip says both in words.
- **Tray icons**: where the desktop hosts the notification area - as the
  shell on Windows, and on Linux, where it is the StatusNotifierWatcher the
  tray programs register with - the programs' icons are reached from the
  info panel. A program's icon is not on the bar by itself: a dozen programs
  would fill it. They wait behind the **Other** button, the first of the
  panel's icons, which opens a small panel with a row for each program: a
  click on the row is a click on the icon, a right click opens the
  program's menu, and the switch *On the bar* gives the icon a place of its
  own on the info panel, above the services (`trayOnBar` in `desktop.json`),
  or takes it back. The button shows only while an icon waits behind it. A
  click on an icon on the bar opens the program; a right click opens its
  menu, which on Linux the program hands over as data and the desktop draws
  itself, submenus and check marks included.

  When the organiser leaves the panel short of room — five or more desktops
  on a 900 px screen — the panel scrolls rather than losing its last items:
  a chevron over the edge marks where the icons continue, a click on it
  scrolls a page, and so does the wheel over the panel.

### Theme and context menus

The bars come in two themes, and which one shows is the **system look**
that every ULTRA OS application follows (`look` in Appearance.conf,
UOS-Settings > Appearance > Look, or the host's when it says *system*): **dark**
(light icons on dark grey, the running applications and the organiser
carved in near black, the clock white on black - the default) and
**light** (dark icons on light grey, the carved-in groups near white, the
clock black on white, the ULTRA OS logo in its variant for a light ground).
The panels the bars open follow the theme - the clock, loudspeaker, Wi-Fi,
Bluetooth, device and clipboard panels and the window pictures
(`UltraDesktopPanelTheme`): dark grey with light text, or near white with
dark text. A panel open when the theme changes closes, and opens in the new
colours. The *Theme* menus offer *Dark*, *Light* and *As the system* and
write that look, so every application turns with the bars; a look changed
in UOS-Settings or by the host turns the bars within a second. A desktop
set up before this keeps its colours: its own earlier choice was written to
Appearance.conf once (`lookMigrated`), unless a look was chosen there
already.

- **The wallpaper** (right click): *Change wallpaper...* (an Open dialog
  with every bitmap, layered image, drawing and 3D type this build reads,
  through FileLoader's `AddPictureLoadTypes`), *Default
  wallpaper* (when another or the live Earth is set), *Live Earth* and *Wallpaper
  size* (below), *Theme* (*Dark*, *Light*, *As the system*), *Taskbar
  position* (*on the left*, *at the top*, *at the bottom*), *Drop files*
  (*Drop on sticker board*, *Drop on desktop*; below), *Arrange icons* (with
  the desktop icons), *Notes on the wallpaper*, *Display settings...* and *Desktop settings...* (UOS-Settings).
  *Display settings...* opens the system's own
  (`UltraCanvasDesktopShell::OpenDisplaySettings`): Settings > Display on
  Windows, System Settings > Displays on macOS, and on Linux the first
  display tool installed - the session's own desktop's first
  (`XDG_CURRENT_DESKTOP`): GNOME's, Plasma's, Xfce's, Cinnamon's, MATE's,
  LXQt's or Budgie's settings, then wdisplays, nwg-displays, and on X11
  arandr and lxrandr. Where there is none the entry is left out.
- **The bars** (right click on a group, where the button under the pointer
  has no menu of its own - between buttons, the Applications button, a
  virtual desktop, a service icon): the taskbar's edge, when it is seen
  ([A taskbar that hides](#a-taskbar-that-hides)), the theme and *Desktop
  settings...*. The ⚙ button's menu has *Taskbar* and *Theme* as submenus.

**The background** is a picture file (`wallpaper`) or the *live Earth*
(`liveEarth`): the newest picture of one of the Earth widget's ten views,
fetched again at an interval (*New picture*: every 10 or 30 minutes, every
hour, every 3 - the default - or 6 hours, once a day).
`UltraDesktopLiveWallpaper` does it on a worker thread.

- *High resolution* (the default) asks for as many pixels as the largest screen
  shows of it, at most those of a 4K screen: a few hundred kilobytes on a Full HD
  screen, up to a few megabytes on a 4K one, for which EUMETSAT's servers take
  about a minute, so a smaller one comes first. Without it the picture has half as many pixels each way.
- Two views are the round Earth in space (`EarthView::globe`), Europe and Africa
  and Asia and Australia each as a globe: shown whole whatever *Wallpaper size* says, in the
  middle of the screen, with black around it. The space in the picture itself,
  in Himawari's a very dark gray, is made black too (`EarthImage`), so it has no
  edge. Europe and Africa is asked for as high as the screen, 2160 x 2160 pixels
  on a 4K one (EUMETView's picture seen from straight above 0° N 0° E,
  `EarthView::srs` `AUTO:42003`); the globe of Asia and Australia comes in one size,
  601 x 601 pixels, and is soft on a large screen. The map of it is as sharp as a Full HD
  screen; on a 4K one it is a little soft (23 pixels a degree is all the web map has).
- The last picture is kept in the cache folder (`UltraDesktop/live-earth.jpg`
  and its facts beside it): it shows at once when the desktop starts, with or
  without a network, and a new one is looked for only when it is due. A failed
  try keeps it and is repeated after five minutes. Before the first picture is
  there, the picture file shows.
- A line in the bottom right corner names the moment the picture shows and its
  source; *About the picture...* on the menu has the credit in full. *Look for a
  new one now* does not wait for the interval.
- *Change wallpaper...* and *Default wallpaper* end it.

The picture file is any FileLoader makes a picture of:

- a **photo** or other bitmap is scaled to the screen as it is decoded, and an
  animated GIF or WebP plays;
- a **drawing** (SVG, DXF, DWG, CorelDRAW, Xara, Illustrator, EPS, EMF, WMF,
  ODG), a PDF's first page, a **layered image** (`.ucd`, `.ucraster`) and a
  **3D model** (STL, OBJ, STEP, 3DS, COLLADA, ...) are converted for each
  screen: `UltraDesktopWallpaperPictures` has `UltraCanvasFileLoader::LoadPicture`
  draw them on a worker thread in the screen's own pixels and by *Wallpaper
  size*, on white paper for a drawing and before a dark backdrop for a model.
  What the screen showed stays until the picture is there. It is made again when
  the screen's size changes, and kept in the thumbnail cache, so it is there at
  once at the next start.

Which types those are depends on the format plugins, all of which the desktop
links (`UltraCanvasAllFormats`); inside MobilePC, which links none, it is
bitmaps, layered images, SVG, STL and what else the framework itself reads. A
file nothing reads shows the framework's landscape; `ULTRACANVAS_DEBUG_LOG=1`
says why.

*Wallpaper size* (`wallpaperFit`) is for both kinds: *Fill the screen, edges cut
off* (the default), *Show the whole picture* (bars where the proportions differ,
black beside the Earth) and *Stretch to the screen*. To fill a screen the live
Earth is asked for a landscape of its region (`EarthView::landscape`), so nothing
is cut off at the top and the bottom. While a round Earth is shown there is
nothing to choose, and the menu and UOS-Settings gray the choice out.

**Files dropped on the wallpaper** go where `dropFilesOn` says:

- `board` (the default): onto the Sticker board, into its **Unsorted**
  category (added at the end when the board has none; a file already on the
  board moves there), and the board shows.
- `desktop`: into the Desktop folder (the platform's own - the known folder
  on Windows, xdg-user-dirs on Linux - else `~/Desktop`, made when missing),
  moved, or copied when it is on another drive; a name already taken becomes
  `name (2).ext`. The wallpaper then shows the Desktop folder's entries
  (hidden ones left out) as icons - the file's picture (a photo's or
  document's thumbnail, else the system's icon for its type) over its name -
  in an `UltraDesktopDesktopIcons` layer under the notes. A dropped file lies
  where it was dropped; others fill a grid column by column from the top
  left. A click selects; Ctrl+click adds or removes an icon, Shift+click adds
  one, and a rubber band drawn on the wallpaper selects the icons it touches
  (Ctrl adds them; a plain click on the wallpaper clears the selection). A
  double click opens the selection with the default applications. A drag
  moves the selected icons together (kept in `desktopIcons` by the entries'
  names) until the pointer is over another program's window (the windows
  the Task Manager lists, read when the drag starts): the icons go back and
  the files continue as a native file drag (XDND on X11, OLE on Windows, an
  AppKit dragging session on macOS),
  which that program takes; one that moved them makes their icons go. A
  right click offers, for the whole selection, *Open*, *Show in the file
  manager*, *Rename* (one icon), *Delete* (into the trash, after one
  question), *Select all* and *Arrange icons*. After a click on an icon or the wallpaper between them the
  layer has the keyboard: Delete deletes the selection (after the question),
  Ctrl+A selects every icon, Enter opens the selection, F2 renames the
  selected icon (also *Rename* on its menu: a text field over its name with
  the name before the extension chosen; Enter or a click elsewhere renames
  the file and the icon keeps its place, Escape keeps the name; a name
  already on the desktop, or one with a slash, is refused), Escape ends a
  drag or a rubber band where it started, else clears the selection. The folder is looked at every two seconds,
  so a file another program saves there appears too.

A change is saved at once and the bars are rebuilt in place; one made in
UOS-Settings is followed within a second.

### Windows the desktop opens

- **Applications** (app starter): every installed application from its
  desktop entry, one click to start; a right click pins it to the taskbar
  or unpins it. What the application menu of any other desktop shows, so an
  application installed by its package appears without being told about
  ULTRA OS. A tap of the Super key opens it from any window - on Linux, and
  on Windows as the shell (beside Explorer the key is the Start menu's).
  With another key or a mouse button pressed while Super is held - Super+Space
  for the next keyboard layout - it does not.
  - **Categories.** *Recent* (the last applications started - from this
    window or a taskbar pin - eight by default; the suite's own
    applications are not repeated here while the suite's group stands
    right below), then the *ULTRA OS app
    suite*, then *Office*, *Internet*,
    *Graphics*, *Video*, *Audio*, *CAD*, *Games*, *Tools* and *System*;
    an empty one is left out. The category is the one the application's
    desktop entry declares (`Categories=Network;WebBrowser` is Internet). A
    Windows Start-menu shortcut declares none, so its name, its program and
    its Start-menu folder are matched against well-known applications and
    words in English and German (Excel, Outlook, *Datenträgerbereinigung*,
    a shortcut under *Windows Tools*); what matches nothing is in Tools.
    The names come from a catalogue of about 2,400 well-known Windows,
    macOS and Linux applications (`UltraDesktopAppCatalogue.cpp`); on macOS
    a bundle's `LSApplicationCategoryType` is read as its category.
  - **The ULTRA OS app suite.** The suite's own applications that are
    installed - UltraFiler, UltraOffice, UltraPaint, ArtCreator, UltraVideo,
    UltraClipboard, UltraToDo, UltraSnip, UltraStore, UltraAI, UltraMail,
    ChatCube, UltraViewer, UltraAuthenticator, UltraNotifications,
    UltraPassword, SmartHome Center, UltraTexter, UltraAccount,
    UltraFeedback and the UltraCanvas demo, in that order - as a group of
    their own. An application is recognised by its name ("Ultra Store" too)
    or its program (`UltraStore`, `UltraAIApp.exe`, `Texter.exe` for
    UltraTexter), not by one of its actions (*Snip an area*) and not by a
    name that merely begins the same (UltraStoreAdmin); it stays in its
    own category as well. *Recent* leaves the suite's applications out
    while this group is shown - they would stand twice, one row apart - and
    fills their places with the applications started before them. Like
    Recent the suite is no category to move an application to.
  - **Folders.** On Windows a Start-menu folder holding five or more
    applications - a maker's folder such as MAGIX, Lenovo or LAV Filters - is
    a category of its own, after the others, named after the folder; on
    macOS so is such a folder under `/Applications` (not `/Applications` or
    `Utilities` themselves).
    Windows' own folders (Windows Tools, Accessories, System Tools) are not:
    their applications are in System.
  - **Moving an application.** Drag a tile onto another category's card, or
    choose *Move to* on its right-click menu. It stays there (`appMoves` in the
    desktop's settings); *Back to …* - or dragging it back - returns it to
    the category its own name gives it.
  - **Sub-categories.** A category with more than eight applications (UOS-
    Settings > Apps > Apps window > *Sub-categories*) is split into its kinds - Web
    browsers, Email, Painting, Photos, Text editors; for Games 3D, Retro,
    Board games, Adventure, Strategy and Simulation - with *Other* last.
  - **A card per category.** Each category is a card: a coloured bar at its
    left edge (teal for Recent, Office, Graphics and CAD, red for Internet,
    Video and Audio, amber for Games, Tools, System and the folders), the
    category's name over the number of applications in it, and its
    applications to the right as tiles - the icon, the name under
    it on two lines (then "…"; the tooltip has the whole name). A split
    category shows each sub-category's heading over its own tiles, inside
    the card.
  - **One grid.** Every tile of a display stands in one grid of columns. A
    sub-category takes the columns its tiles stand in and the next one
    beside it starts on a column again, so the tiles of one line stand under
    those of the line above whatever the headings' lengths. A heading has
    its tiles' columns and the gap after them; a longer one ends in "…" and
    its tooltip has it whole. The group boxes share their
    columns across the window: a box across it holds twice the columns of
    one of two side by side, at the same places, and between two tiles is
    what lies between the last tile of the left box and the first of the
    right one. The tiles of the group boxes take the width that leaves
    (104 px at least); the cards' are 104 px wide.
  - **Icons with or without a plate.** An icon stands alone, or on a plate -
    a light rounded square behind it, white in the light look: UOS-Settings
    > Apps > Apps window > *App icons* (`appsIconPlate` in the desktop's
    settings, off unless chosen). The icon is in the same place either way.
  - **Three displays.** The switch at the window's top left - *Group
    boxes*, *Cards*, *Tree* - chooses how the groups are shown (also
    UOS-Settings > Apps > Apps window > *Layout*; kept as `appsDisplay` in the
    desktop's settings, the cards unless chosen otherwise; a settings
    file from before 0.18.0 whose `appsView` was the tree opens on the tree).
    *Cards* is the card per category above. *Tree* shows the groups as a
    tree, a split category's sub-categories under it, beside a list of the
    chosen one's applications (icon, name, what it is for); the group
    chosen, the rows opened and the scroll position are kept while the
    filter is typed in. An application is dragged from the list onto a
    category's row. *Group boxes* shows each group as a titled
    box (`UltraCanvasGroupBox`, the caption over its tiles): *Pinned apps* -
    the taskbar's pins, in its order, only when there are any - beside
    *Recently used apps*, then the *ULTRA OS app suite* across the window,
    then the categories two side by side, the two of a row as high as each
    other. Either of the first two alone, and the last category of an odd
    number, takes the whole row. Dragging a tile onto a category's box moves
    the application, as on the cards; pinning or unpinning one from its menu
    updates *Pinned apps* at once.
  - **Names and lines.** A name too long for its tile goes on two lines
    after a space, `-`, `.` or `_`, or where a small letter meets a capital
    (*Ultra / Clipboard*, *SmartHome / Center*). A resize that changes how
    many tiles a line holds - for the group boxes, whose tiles follow the
    window's width, any change of that width - lays the tiles out again, so
    a group that no longer fits on one line - the suite's, in a narrow
    window - takes another.
  - **Sized to its content.** The window opens centred on the screen and as
    high as its cards need, staying at least one taskbar's thickness away
    from every edge of the screen; with more applications than that holds,
    the cards scroll.
  - **Opens at once.** The window opens first and says it is loading; the
    applications come after it, read on a thread of their own. The desktop
    reads them once ahead of time, five seconds after it starts, so the
    window usually shows them straight away and reads them again behind
    them.
- **Task Manager**: the open windows on the first tab, under a header -
  each with its application's icon, its state as an icon and a word (open,
  maximized or minimized; blue for the window in front), the display
  (monitor) it is on as a number in a bordered box - on Windows the number
  its display settings show, elsewhere 1 for the primary and the others left
  to right; "?" for a window on no display - and, where there
  is more than one virtual desktop, its desktop the same way. *Show* brings
  the window to the front and, when it is off every display, centres it on
  one; *Close* brings it to the front first, so a program that asks "Save
  the changes?" asks where it is seen; *Kill task* ends the program at once
  after asking, for one that does not close. The desktop's own windows (the
  Task Manager itself, its dialogs, the Sticker board) are not listed. The
  second tab, *Memory*, lists every application by the memory it holds, the
  largest first - services and programs without a window too, all processes of
  one together - with its share of the computer's memory, under how much of
  that is in use; it is read on a worker thread every two seconds, while the
  tab is in front. A click on a column's title sorts by it, a second one turns
  the order round (`SortApplicationMemory`), and the order holds from reading
  to reading. The third is the machine — CPU load and temperature,
  memory, storage, the interfaces — on the framework's hardware panel.
- **Settings**: the desktop's settings - each screen's bars, the taskbar's and
  the toolbar's order, the wallpaper, the RAM disc path, the file manager
  program, the battery warnings - are pages of UOS-Settings
  ([where each is](../UOSSettings/README.md#pages)). They live in the
  desktop's settings file; the desktop checks it once a second and rebuilds
  the bars in place when UOS-Settings changed one of them.
- **Widget board** (the four-tile button, or *Widget board* on the
  wallpaper's menu): `UltraDesktopWidgetBoard` in a borderless window of its
  own over the work area, like the Sticker board - cards for ULTRA OS News
  (the project's own posts from the store's server,
  `https://store.ultraos.eu/news/v1/posts`, each with its category and
  day, pinned ones first, a pinned post's cover small beside its title -
  written by the team on the store portal's operator pages or in ULTRA OS
  News Admin, `Server/UltraStorePortal`, *ULTRA OS News*), the weather (a map
  pin opens a search for the place on the card; the round plus adds a weather
  card for a place of its own, `DesktopWidget::ownPlace`, beside it), a
  news feed (RSS or Atom; the headlines open in the browser; under the logo of
  its website, found the way UltraMail finds a sender's, `UltraNetSiteIcon.h`,
  and kept two weeks in the cache folder `site-icons`; the headlines short, whole
  or whole with their text, chosen with three icons beside the card's buttons;
  the feed chosen on a menu of over 850, of every country, by country or by
  language, `UltraDesktopNewsSources.h`, or by its address; the round plus puts another
  news card beside it), stocks (price
  and the day's change from Yahoo Finance's chart API, delayed), stock
  indexes (S&P 500, DAX, Nikkei 225, ...: the level and the day's change as
  *Values*, or with the last month's closes under each as *Graphs*, on the
  chart engine's line chart; **Indexes** ticks them on a menu by region or
  takes any symbol; side by side on a card wide enough), commodities (the
  same card for gold, silver, platinum, copper, oil, gas and crops: futures
  prices from Yahoo Finance, each with the unit it is for), exchange rates (the
  same card for currencies, *Values* or *Graphs*, with a converter at its top: an
  amount and its currency, and what it is in each of the others, reckoned as it
  is typed; the first card's currency is the region's, `CurrencyOfLocale`;
  **Currencies** ticks them by region or takes any code. Each currency is read
  against the US dollar and the rate between two others reckoned from both,
  `RateBetween`: Yahoo Finance lacks some pairs, has others without their past
  days or with wrong ones, and rounds a small one to nothing. A graph's past days
  are the European Central Bank's reference rates for the currencies it sets one
  for (about thirty) and for the others the rates of other central banks, which
  frankfurter.dev puts together (`OfficialRates`; no key, an open project).
  Where neither answers they are Yahoo's: there a day that does not fit the days
  around it is left out, and a currency whose past does not fit today's rate has
  no graph, `StockQuote::closesDoubtful`. Twenty cryptocurrencies are on the same
  list, `IsCryptocurrency`, read by their price in dollars, `BTC-USD`; over a
  weekend the other currency's last rate stands), the Earth (one of
  ten pictures, no key: from NASA's Global Imagery Browse Services the sea's
  temperature against normal, in which El Nino shows, a day's rain and snow,
  the whole Earth and the Americas; from EUMETSAT's EUMETView Europe and Africa, as
  a map and as a globe,
  Europe alone with its coastlines, which show under winter's clouds too, and, by
  daylight, India and the Middle East; from the Japan Meteorological Agency, by
  daylight, Asia and Australia, as a map - put together from the square tiles of the
  agency's web map, `UltraDesktopEarthTiles` - and as a globe; the satellites' ones
  every ten or fifteen minutes;
  `EarthViews`; every one is kept, see *The Earth's past pictures* below), the CO2 in
  the air (NOAA's worldwide daily figure, its change over one and ten years
  and since 1880, and a graph of every year since 1880 - `Co2History`: from ice
  cores up to 1958, measured in the air after it, the newest years from NOAA's
  daily file - or of the last ten years with and without the seasons), an
  internet radio (the stations of a country, of a country in one language, or of a
  language, or found by name, in
  the Radio Browser directory - radio-browser.info, open, no key - the most
  listened to first; a click plays one, with the title of what is on under its
  name; an MP3 stream, a stream's address typed in too; it goes on playing while
  the board is hidden, stops with its card, and never starts by itself,
  `UltraDesktopRadio.h`), a clock
  (the gauge element's eleven designs on the palette's menu, with or without
  the seconds), a
  system monitor (processor, memory and disk as `UltraCanvasGaugeDiagramElement`
  rings, the processor's load over two minutes as a graph, the network's
  rates between the desktop's last two device readings; read every three seconds on a
  worker thread through `UltraCanvasHardwareInfo` - `utilizationPercent` -
  and `std::filesystem::space`, and updated in place), the memory (what it is
  used for - applications, the system, the file cache - as a line each over
  two minutes, with each one's amount and share and what is unused, from
  `MemoryInfo::usage` of the same reading) and air quality at the
  weather's place (Open-Meteo's air quality API: the European or, with
  imperial units, the US index, PM2.5, PM10, ozone, NO2, UV, pollen).
  **Add widget** (a round green plus), **Refresh**, **Arrange** and **Close** in its
  bar, pictures with their words in the tooltip; on each card a
  wastebasket that removes it and, where there is something to choose, a button
  for it. A board nobody has opened (`firstBoard`) is laid out for the screen when
  it first is: ten cards in columns, each at the foot of the shortest, the news
  down to the bottom edge, and stock indexes, commodities and the system monitor
  where there is room (`LayOutFirstBoard`), with the news feed of the reader's
  language and country (`FirstNewsSource`) and the region's currency. A card is dragged by its surface (a press no
  button, headline or field takes bubbles to the board, which moves the
  card after four pixels) and sized at a grip in its bottom-right corner;
  the first drag gives every card a place of its own (`position: absolute`
  in the board's padding box), a card added after that gets the first free
  place (`WidgetSettings::FindPlace`) at its kind's `UsualHeight` - for a list, when that is not in sight, the
  tallest place that is, down to `LeastHeight` - and is scrolled to, and **Arrange** puts them back in the flex
  rows. Added to a board in rows whose end is out of sight while there is room among the cards, it has the
  others keep their places too (`MakeRoomFor`). A card follows the
  pointer and settles on a 16 px grid, the board's gap, on the release
  (Shift held then: where it was let go); the standard card is
  336 px, 21 steps, so the rows already sit on it. A card given a
  height scrolls its contents and is built for its width once it is
  released. All cards share one cache (`UltraDesktopWidgetHub`)
  that the desktop's timer refreshes every `refreshMinutes` on worker
  threads, so the board, the weather panel and the bar item never fetch the
  same thing twice. Open-Meteo needs no key. Share prices come from Yahoo
  Finance's chart API (no key, undocumented, so it may change or refuse) or
  Finnhub's quote API (documented, with a free key kept in a vault), each
  the other's fallback (`StockSourceOrder`, `FetchStockQuote`); stock
  indexes, commodities and exchange rates are asked of Yahoo Finance first whatever
  the setting says, as Finnhub's free quotes have none of them, and no past closes;
  the card's foot names the source. NASA's daily pictures, NOAA's figure and the
  central banks' rates (read only while a card shows graphs of exchange rates)
  are new once a day and asked for every three hours at most; a picture is fetched only
  when its time is newer than the one on the card. *Widget settings...* under **Add widget** opens
  UOS-Settings on *Desktop > Widgets*.
- **Sticker board** (the pinboard button): files and notes sorted into
  categories on a Kanban board that fills the whole space between the bars.
  It shows only when the pinboard button is clicked, and then just below the
  application that was in front - that application stays visible on top of
  it; *✕* in the board's bar (or the button again) hides it. A file's card
  shows a small thumbnail as UltraFiler's tiles do: the picture itself for a
  photo or a drawing, a PDF's first page, a book's cover, a small page of a
  text document's first lines (Word, LibreOffice, Markdown, a spreadsheet),
  and the system's icon for anything else (a folder, an archive). It starts with *Docs*,
  *Work* and *Home*. Drop files from the file manager onto a category and
  they are added to it straight away, without a question; a file already on
  the board moves to the category it was dropped on. **Paste on the board**
  (Ctrl+V, Cmd+V on macOS, Shift+Insert) asks for the category: a dialog
  shows small previews of what is on the clipboard - files, a picture or a
  text - and the categories as buttons that look like their headers on the
  board, with *+ Add category* for a new one. *Paste here* on a category's
  right-click menu needs no question. A pasted picture has no file of its
  own, so the board keeps it as one in its data folder (`stickerboard`);
  that file goes with its card, into the trash. A text becomes a note, its
  first line the title; one longer than 16 KB becomes a text file.
  *+ Add card* opens a dialog for a new card: a title and a text, an area to
  drag files into with *Add file* and *Paste* in it, a priority, a due date,
  a person and tags. The paste key works anywhere in it: files and pictures
  join the card's files, text the field that is typed in. Several files
  become a card each. A double-click opens a file with its default
  application and a note in the same dialog; *Edit* on the right-click menu
  opens it for a file's card too, to give it another title or a text. Cards
  are dragged from one category to another. *+ Add category* adds a category,
  scrolls to it when the board is too wide to show them all, and lets you
  type its name (double-click a category's title to rename it later). The
  picker in the bar switches the display style: *Sticky notes*, *Poster*,
  *Schematic* or *Dark*. A right click on a card offers *Open*, *Copy* (the
  file onto the clipboard, as the file manager copies it), *Delete* (into the
  trash, after a question), *Remove from the board* and *Move to* another
  category; on a note, *Edit*, *Copy* its text and *Delete* it (after a
  question). The Delete key does what *Delete* does, after the same question,
  as on the desktop icons; *Remove from the board* takes a card off without
  touching its file. *Display*,
  in the same menu (anywhere on the board), shows the cards as *Text only*,
  *Thumbnail and text* (the picture with the name centred under it - the
  default) or *Thumbnail and text in a row*, and sets the size of the *Mouse
  hover preview* (*Small*, *Medium*, *Large*): when the pointer stops on a
  file's card, a larger picture of it opens beside the card.
  UOS-Settings' *Desktop > Sticker board* has the same two choices. The board,
  its style and its display are kept.
- **Notes** (the note button below it): free sticky notes over the
  wallpaper. *+* in the corner adds one; each note is edited in place,
  dragged by its top bar, cycled through six paper colours and closed with
  ×. Notes come back where they were. Between the notes the wallpaper is as
  it is without them: its right-click menu, files dropped on it, the desktop
  icons (`UltraDesktopStickerboard::Contains`).

### The Earth's past pictures

The Earth card keeps every picture it is given (`EarthArchive`): the hub writes
it on the worker thread that fetched it, in
`<local data folder>/UltraDesktop/Earth/<view>/2026-12-24T160000Z.jpg` - so also
while the board is hidden, as long as an Earth card is on it. All of a week's are
kept, and one in three hours of a month's (`EarthTimesToDrop`; a view with one
picture a day keeps each). "Now" is the newest picture's own time, so a computer
with a wrong clock loses nothing. When the desktop starts, the newest kept one is
shown until the service has answered.

Under the picture (`UltraDesktopEarthPlayer`) are a play button, a slider over
the pictures of `period` - the card's menu, *Past pictures* - and a film button.
The slider follows the newest picture while it is at its end; the line under the
card names the time of the picture shown. Playing takes about a quarter of a
minute for a week (`EarthMovieRate`: 8 to 24 pictures a second, 3 for a month or
less of daily ones), and stops when the board is put away. It
draws the kept pictures themselves, so it needs no video decoder and works on
every platform.

The film button writes the same pictures as a file (`EarthMovie`) through
VideoFX's frame recorder: WebM by default, or another type `UltraCanvasFileLoader`
offers for a video, by the name's ending, with a line under each picture for its time and its
source. A desktop built without VideoFX has no such button. The file appears
only when it is complete; one that is cancelled leaves nothing.

### Notifications

The desktop is also where notifications appear. On ULTRA OS no other
notification server runs: UltraMessage serves `org.freedesktop.Notifications`
itself (the desktop usually hosts the UltraMessage broker, being the first
program of the session), so every application's notification - Telegram,
the browser, a download, UltraMail's new mail - arrives on the UltraMessage
bus. The desktop draws each one as a toast in the primary monitor's top-right
corner, clear of the bars there: the
application's icon and name, the summary, the body, the notification's own
buttons and a close button, newest on top, four at most.

- A click on the text does what the notification offers by default (UltraMail
  opens the mail); a button does what it says; × dismisses it. The
  application is told either way.
- A toast goes by itself after 8 seconds (5 for a low-priority one) - not
  while the pointer rests on it - and a critical one stays until closed, as
  do both battery warnings. Gone from the screen is not gone: the message
  feed keeps it.
- The toasts wear the bars' theme - dark beside dark bars, light beside
  light ones, in the colours of the panels the bars open - and follow a
  change of theme, also the ones on screen. The stripe on the left says
  what kind of news it is: grey for a low-priority one, the accent colour
  for an ordinary one, amber for a warning, red for a critical one or an
  error (`UltraCanvasNotificationToast`).
- On a desktop with its own notification server (GNOME, Plasma, dunst, ...)
  that server draws them and the desktop draws nothing, so nothing appears
  twice.

The toasts are the framework's
[UltraCanvasNotificationToast](../UltraCanvas/UltraCanvasNotificationToast.md)
element and host, in windows that stay above everything and never take the
keyboard focus.

### The other layouts

Chosen in UOS-Settings (*Desktop > Screens and layout*, three pictures) or under
**Desktop layout** on the wallpaper's and the bars' right-click menus; the
desktop rebuilds itself in place. The groups, their buttons, menus, badges
and panels are the ones described above - only where they sit differs.

| `layout` | What is where |
|---|---|
| `bars` | The taskbar on its edge and the right bar, as above. |
| `dock` | **Top strip and dock.** A strip along the top, as thick as a horizontal taskbar: the ULTRA OS settings, the desktop organiser, the info panel (anchored to the right, folding into its chevron when the strip is too short) and the clock. The Applications button, the running applications and the pins are a dock with rounded corners floating above the screen's foot - see [The dock](#the-dock). Window pictures open above the dock, the bars' panels under the icon that opens them. |
| `panel` | **One panel with labels.** One panel 264 px wide on the left: the ULTRA OS settings and the clock; an **Applications** row; **Desktops** - the desktops as wide buttons over the organiser's tools; **Running** - a row per application with its icon and its window's title (the application's name and a count for several), taking the room left and scrolling; **Pinned**; Wi-Fi, Bluetooth, the loudspeaker and the battery as rows that say their state (the words of their tooltips, `SyncInfoRows`); the other services as small icons, the least used in the chevron's menu. Window pictures and the panels open to the right of the panel. |

In `dock` and `panel`, and on a toolbar along the top or the bottom, the clock
lies: a dial has the name of the day and the date beside it, figures have them
in one line under the time (`ClockPlace`). **Taskbar** is
there in `bars` only; `dock` keeps `taskbarEdge` for the return, and `panel`
reads *right* from it. `RoomOfBars` says how much room each layout's bars
take - the strip's 52 px at the top and the dock's own height at the bottom
(`DockSettings::Reserves`: 44 px with small icons, nothing where the dock
hides), nothing for a taskbar that hides, the panel's 264 px - which `ReserveBarEdges` reserves, so maximised windows stop short of them, and
`PlaceNotifications` keeps the toasts clear of.

### The dock

`UltraDesktopDock` (`ui/UltraDesktopDock.h`) is the dock of the `dock` layout,
in a window of its own above the programs' windows: a standing popup of the
desktop's window (`PopupElementSettings::standing`). It is as long as what it
holds and stays centred.

**Many programs.** A dock that would be wider than the screen takes less for
each icon, in this order: the icons stand closer together (6 px apart, down to
2), then the room around each goes, then the icons themselves get smaller, down
to 16 px. The dock keeps its height, and an icon under the pointer grows to the
size it always grows to. On a screen 1000 px wide small icons keep their 24 px
with 22 programs, and are 18 px with 30 and 16 px with 34. Only where that is not enough
does the running band take what is left and scroll; its icons grow under the
pointer then too. The room the icons need to grow in is part of the sum, so the
outermost ones never leave the screen.

What a person can choose is `DesktopSettings::dock` (`DockSettings`), the same
on every screen with a dock - in *UOS-Settings > Desktop > Dock*, and under
**Dock** in the right-click menu of the dock and of the wallpaper:

| `dock` | What it does |
|---|---|
| `size` | `small` (the default): 24 px icons, the dock 44 px high. `medium`: 32 px icons, 56 px. `large`: 48 px icons, 80 px. `DockMeasures` has the numbers. |
| `magnify` | How large the icon under the pointer grows, in percent of its size, the ones beside it less: 100 (they keep their size) to 250; the menus offer 100, 150 and 200 (the default). They begin to grow as the pointer comes near on the wallpaper, and grow upwards, out of the dock - over the windows, which lose nothing for it. |
| `names` | The application's name over the icon pointed at (`true`, the default); else the tooltip says it after the usual wait. |
| `show` | `always` (the default): the windows end above the dock. `dodge`: it goes below the edge while a window is where it would be. `hide`: it is seen while the pointer is on it, called by the pointer at the screen's foot where the dock is. In the last two the windows have the whole height. |

**What it takes from the windows.** With `always` the windows leave the dock
its own height and nothing for the gap under it. While no window reaches down
to it, it floats (6 px above the edge with small icons); one that does - a
maximised one - has it lie down on the edge as a bar across the whole width,
until none is there. Up to version 0.4.71 the dock was part of the desktop's
window and both gaps were kept free of windows as well: 88 px of the screen.

**What takes the pointer.** The dock's window is as wide as the screen, with
room above the dock for grown icons and the name. Only what is seen of it
takes the pointer (`UltraCanvasWindowBase::SetPopupInputRegion`); a click
beside or above it goes to the window there. A hidden dock keeps a 3 px strip
at the screen's edge: the pointer resting there for 0.12 s calls it, and it
goes 0.45 s after the pointer left. Without a compositing manager on X11 the
window is cut to the dock's outline instead, and a hidden dock leaves a 2 px
line in sight to be called by. Where popups have no window of their own
(Android) the dock is drawn on the desktop, under the windows, and never hides.

A program with the whole screen (a film, a game) has the dock hidden. The
icons stay as they are while a menu or the window pictures opened from the
dock are open. With the system's *reduce motion* on, everything changes at
once rather than gradually.

### A taskbar that hides

`taskbarShow` - UOS-Settings, *Desktop > Taskbar > Visibility*, and under
**Taskbar** in the right-click menu of the bars, of the wallpaper and of the ⚙
button - gives the taskbar of the `bars` layout the choices the dock has, the
same on every screen with a taskbar and on each of the four edges:

| `taskbarShow` | What it does |
|---|---|
| `always` (the default) | The windows end at the taskbar. It is part of the desktop's window. |
| `dodge` | It goes out of sight while a window is where it would be. |
| `hide` | It is seen while the pointer is on it or something it opened is open. |

In the last two the windows have the whole screen but for the toolbar, and the
taskbar is a window of its own above them (`UltraDesktopHidingBar`,
`ui/UltraDesktopHidingBar.h`), a standing popup as the dock is. What the two
have in common - the window, the strip at the screen's edge that calls it, what
is in front of it, sliding out and in - is their base `UltraDesktopEdgeBar`
(`ui/UltraDesktopEdgeBar.h`); `DeskScreen::EdgeBar` is the one a screen has.

- **Calling it.** The pointer resting at the taskbar's edge of the screen for
  0.12 s, anywhere along the edge; it goes 0.45 s after the pointer left.
- **Toolbar on the same edge.** The taskbar lies beside the toolbar, never over
  it, and comes out from behind it. The pointer at the edge calls it there too.
- **While a menu, a panel or the window pictures it opened are open** it stays.
- **Desktop icons, notes and boards** keep clear of the place with `dodge`,
  where the bar lies over the wallpaper whenever no window is there
  (`RoomOverWorkArea`, `FreeWorkArea`).
- A program with the whole screen has it hidden, and the pointer at the edge
  does not call it there.
- Without a compositing manager on X11 a hidden taskbar leaves a 2 px line in
  sight. Where popups have no window of their own (Android) it does not hide.

**On Windows** the dock's and the hiding taskbar's window is a layered one
(`WS_EX_LAYERED`): its pixels have their own transparency, so the dock's corners
and the names over its icons have soft edges over whatever is behind them. Only
if Windows refuses that is the window cut to an outline.

The pictures UOS-Settings shows are `media/images/desktop/layout-bars.svg`,
`layout-dock.svg` and `layout-panel.svg`, named by
the `Layouts` table in `UltraDesktopSettings.cpp`. The Windows installer's
*Desktop Layout* page shows the same three (`Windows/Installer/UltraCanvasSetup.nsi`)
and has UltraDesktop keep the choice with `--set-layout`: a layout added to the
table is added there too.

## Command line

```
UltraDesktop                    open the desktop
UltraDesktop --edge bottom      taskbar on the bottom edge for this run
UltraDesktop --set-layout dock  keep a layout (bars, dock, panel) in the settings and exit
UltraDesktop --settings <file>  another settings file
UltraDesktop --windows          print the open windows and exit
UltraDesktop --apps             print the installed applications and exit
UltraDesktop --devices          print the device activity and exit
UltraDesktop --screenshot [f]   capture the screen (default: the Pictures folder)
UltraDesktop --command <name>   ask the running desktop for one thing and exit
UltraDesktop --use-as-desktop   Windows: in place of the Windows desktop from now on
UltraDesktop --restore-desktop  Windows: back to the Windows desktop, and exit
UltraDesktop --session          started by the sign-in: close when switched back
UltraDesktop --version | --help
```

The headless modes print what the module sees, which makes it checkable over
ssh (`--windows` needs a display; `--apps` and `--devices` do not).

`--command` is for a compositor's key bindings. A Wayland client may not take
a key for itself, and the portal that would do it (`GlobalShortcuts`) is not in
the wlroots backend, so under labwc or sway the binding runs this command,
which hands the name to the running desktop (`UltraCanvasSingleInstance`) and
quits; it never opens a desktop itself. The names, as
`UltraDesktopWindow::RunCommand` knows them:

| Name | What it does |
|---|---|
| `applications` | opens the Apps window; closes it when it has the keyboard |
| `clipboard` | the clipboard panel, as Super+V |
| `snip` | a screenshot of a rectangle (UltraSnip) |
| `lock` | locks the screen |
| `tasks` | the running programs |
| `settings` | UOS-Settings |

ULTRA OS's own session binds them in
`Distro/packages/ultraos/session/labwc/rc.xml`.

On Windows `UltraDesktop.exe` is a GUI program, so no console window flashes
up when the sign-in, the Start menu or UOS-Settings starts it. Beside it,
`UltraDesktop.com` is its console companion. Typed at a prompt without an
extension, `UltraDesktop --windows` runs the companion: it starts the `.exe`,
waits for it and returns its exit code, so the listings print and the prompt
waits as for any console program. Typed as `UltraDesktop.exe --windows`, the
prompt does not wait.

## Settings file

`~/.config/ultraos/desktop.json` (`$XDG_CONFIG_HOME` when set;
`%APPDATA%\ultraos\desktop.json` on Windows;
`~/Library/Application Support/ultraos/desktop.json` on macOS, where a file
earlier versions kept under `~/.config` is moved on the first start):

```json
{
  "taskbarEdge": "left",
  "taskbarShown": true,
  "taskbarShow": "always",
  "toolbarEdge": "right",
  "toolbarShown": true,
  "layout": "bars",
  "screens": [ { "screen": "HDMI-1", "layout": "bars", "taskbar": true, "taskbarEdge": "bottom",
                 "toolbar": false, "toolbarEdge": "right" } ],
  "appsShown": "all",
  "dock": { "size": "small", "magnify": 200, "names": true, "show": "always" },
  "appOrder": "automatic",
  "appOrderVertical": "top",
  "appOrderHorizontal": "right",
  "wallpaper": "",
  "wallpaperFit": "fill",
  "liveEarth": "",
  "liveEarthMinutes": 180,
  "liveEarthHighResolution": true,
  "ramDiscPath": "ultrafiler",
  "filerProgram": "UltraFiler",
  "virtualDesktops": 3,
  "clock": { "design": "classic", "seconds": true, "hours": "region", "date": "short", "weekday": "none" },
  "theme": "dark",
  "dropFilesOn": "board",
  "batteryPercent": true,
  "batteryLowPercent": 25,
  "batteryCriticalPercent": 5,
  "idleDimMinutes": 5,
  "idleSuspendBatteryMinutes": 15,
  "idleSuspendMainsMinutes": 0,
  "toolOrder": "use",
  "toolUses": [ { "id": "clipboard", "uses": 41 }, { "id": "screenshot", "uses": 17 }, { "id": "categoryboard", "uses": 3 },
                { "id": "stickerboard", "uses": 0 }, { "id": "widgets", "uses": 0 }, { "id": "todo", "uses": 0 } ],
  "hiddenInfoItems": [ "vpn" ],
  "desktopIcons": { "report.pdf": { "x": 16, "y": 56 } },
  "stickerboardVisible": false,
  "stickers": [ { "id": "note1", "text": "…", "x": 60, "y": 60, "width": 220, "height": 160, "color": "#FFF59D" } ],
  "categoryBoard": { "visible": false, "design": "stickynotes", "display": "thumbnail", "hoverPreview": "medium",
                     "x": 320, "y": 60, "width": 780, "height": 460,
                     "board": { "type": "kanban-board", "version": 1, "columns": [ … ], "cards": [ … ] } },
  "widgets": { "weatherOnBar": true, "placeName": "Berlin, Germany", "latitude": 52.52, "longitude": 13.41,
               "units": "metric", "refreshMinutes": 30, "boardVisible": false,
               "stocksSource": "yahoo", "stocksKeyStamp": 0,
               "board": [ { "id": "w1", "kind": "clock" }, { "id": "w2", "kind": "weather" },
                          { "id": "w3", "kind": "news", "feed": "https://feeds.bbci.co.uk/news/world/rss.xml" },
                          { "id": "w4", "kind": "stocks", "symbols": [ "AAPL", "MSFT", "^GSPC" ] },
                          { "id": "w5", "kind": "indexes", "symbols": [ "^GSPC", "^GDAXI" ], "display": "graphs" },
                          { "id": "w6", "kind": "commodities", "symbols": [ "GC=F", "BZ=F" ], "display": "values" },
                          { "id": "w7", "kind": "earth", "display": "sea", "period": "week" }, { "id": "w8", "kind": "co2", "display": "history" },
                          { "id": "w9", "kind": "currencies", "base": "EUR", "amount": 250, "symbols": [ "USD", "CHF" ], "display": "values" } ] },
  "pinnedApps": [ "/usr/bin/gimp", "/usr/bin/kate" ],
  "startWithDesktop": [ "ChatCube", "UltraMail" ],
  "shortcuts": { "apps": "Ctrl+Alt+A", "lock": "" }
}
```

`shortcuts` are the key combinations that work from any program, chosen in
UOS-Settings under *Desktop > Keyboard shortcuts*. Only what differs from the
desktop's own is in the file; an empty text is no shortcut. The spelling is
that of [KeyShortcut](../UltraCanvas/UltraCanvasShortcutInput.md).

| Action | What it does | As the desktop comes |
|---|---|---|
| `apps` | opens Applications | `Super`, by itself (none beside Explorer) |
| `switch-windows` | the overview of the open windows; with Shift added, backwards | `Alt+Tab` (none beside Explorer) |
| `clipboard` | the clipboard's quick panel | `Super+V` |
| `snip` | UltraSnip snips an area | `Super+Shift+S` |
| `lock` | locks the screen | `Super+L` (none beside Explorer) |

A running desktop takes a change over within a second, and lets its shortcuts
go while a field of that page waits for a new combination
(`desktop.json.shortcuts-held` beside the settings file, for a minute at most),
so the combination it has itself can be pressed there. One that another
program holds is written to the log at the start. The tooltips and menus name
the combination that works.

An empty wallpaper shows ULTRA OS's own picture, `media/images/desktop/ULTRA OS A.avif`.
Each of ULTRA OS's pictures there has a JPEG beside it (`ULTRA OS A.jpg`):
a build that cannot read AVIF (no libheif - Android's, whose APK carries only
the JPEGs) shows that, and the framework's `media/images/landscape.jpg` only
where neither can be read. `wallpaperFit` is `fill` (the default), `whole` or
`stretch`. `liveEarth` names a view of the Earth widget (`display` of an `earth`
card, below) to show in the wallpaper's place, empty for none;
`liveEarthMinutes`, 10 to 10080, is how often a new picture is looked for, and
`liveEarthHighResolution` whether it has the screen's own pixels. An
empty `ramDiscPath` leaves the RAM disc button out; `"ultrafiler"`, the
default, asks UltraFiler for its RAM disc (with another `filerProgram` the
button just opens it), and a folder opens that folder. A file holding the
earlier default, `/dev/shm`, is read as `"ultrafiler"`.
`categoryBoard.board` is the Kanban element's own JSON document
([UltraCanvasKanbanBoard](../UltraCanvas/UltraCanvasKanbanBoard.md)); without
it the Sticker board starts with Docs, Work and Home. `design` is one of
`stickynotes`, `poster`, `schematic`, `dark`; `display` one of `text`,
`thumbnail` (the default) and `row`; `hoverPreview` one of `small`, `medium`
(the default) and `large`. `visible`, `x`, `y`, `width`
and `height` are kept for older versions and no longer used: the board fills
the work area and starts hidden. `pinnedApps` are the pinned
applications' keys in the order they were pinned: the program's path, or on
Windows the shortcut's path or `store:<AppUserModelID>`.
`dropFilesOn` is `board` (the default) or `desktop`; `desktopIcons` keeps the
desktop icons' places in the work area by name, and forgets one whose entry
has gone. `theme` records what the bars show, `dark` or `light` - the look
itself is Appearance.conf's, and `lookMigrated` says the desktop's earlier
choice was handed to it; `clock` is the toolbar's clock: its `design`
(`classic`, `station`, `minimal`, `roman`, `pilot`, `bauhaus`, `daynight`,
`rings`, `digital`, `segments`, `lcd` or `figures`), whether it shows the `seconds`,
its `hours` (`region`, `24` or `12`), the `date` (`none`, `short`, `numbers`
or `year`) and the `weekday` (`none`, `short` or `long`). A file from before
it has `clockStyle` instead (`analog-date`, `analog`, `digital-date`,
`digital` or `digital-seconds`), which is taken over.
`widgets` is the weather and the widget board: the place (its name as the
search gave it and its coordinates; none until one is chosen), `units`
`metric` or `imperial`, how often each reading is fetched again
(`refreshMinutes`, 10 to 240), whether the weather shows beside the clock and
whether the board was open; `board` lists its cards in order, each `kind`
one of `weather` (the desktop's place, or with `ownPlace` true its own `placeName`,
`latitude` and `longitude`), `news` (with its `feed`, and `display` `summary`, the
default, `short` or `full`), `stocks` (with its `symbols`, as
Yahoo Finance writes them), `indexes` (stock indexes: their `symbols`, and
`display` `values`, the default, or `graphs`), `commodities` (the same two),
`currencies` (exchange rates: the `base` currency and the `amount` of it that is
converted, the others in `symbols`, all by their three-letter codes, and the same
`display`),
`earth` (`display` `sea`, the default, `rain`, `earth`, `americas`, `europe`
(with Africa), `europe-globe`, `europe-closeup`, `india`, `asia` (with Australia) or `asia-globe`, and `period`,
how far back its slider goes, `week`, the default, `day` or `month`), `co2`
(`display` `history`, the default, every year since 1880, or `recent`),
`radio` (the `station` last played, by its stream's address, with its `stationName`
and `stationId` in the directory; which stations are listed, by `country`, `language`,
both or `search`; and the `volume`, 0 to 1),
`clock` (`display` one of the designs of the toolbar's clock, `classic` by
default, and `seconds`), `system` (the system monitor), `memory`
(what the memory is used for), `ultranews` (ULTRA OS News) and `air` (air
quality at the weather's place). A card dragged to a place of its own has `x` and `y` (pixels from
the board's top left; without them it follows the others in rows), and one
sized at its corner `width` and `height` (without them the standard 336 px
wide, as tall as what it shows). Without `board`, or with `firstBoard` true, it is a board nobody has opened yet:
the first opening lays it out for the screen, chooses its news feed and
currencies, and takes `firstBoard` away.
`stocksSource` is `yahoo` (the default) or `finnhub`: which source a price
is asked from first, the other standing in when it fails - Finnhub only with
a key. The key is not in this file: it is kept in an encrypted
`UltraVault::DeviceKeyVault` in `Widgets/` beside it (`LoadStocksKey`,
`SaveStocksKey`), and `stocksKeyStamp` is raised each time UOS-Settings
stores or removes it, so the running desktop reads it again. UOS-Settings'
*Desktop > Widgets* page writes these and the place, units and refresh.
`startWithDesktop` names the programs started with the desktop - `ChatCube`
and `UltraMail` are the ones it offers; empty (the default), none.

## Programs that start with the desktop

Some programs can start with the desktop, unseen, so they are at work or
ready before they are asked for. Tick them in UOS-Settings > Apps >
Startup > *Start with the desktop*, or on the settings button's right-click menu
(*Start with the desktop*). Three seconds after the desktop starts - so it
shows first - each ticked one that is not running yet is started:

| Program | Started with | What it does in the background |
|---|---|---|
| ChatCube | `--minimized` | messages arrive; its window is on the taskbar |
| UltraMail | `--minimized` | new mail is fetched and counted on the mail icon |
| UltraClipboard | `--background` | no window; opens at once from the clipboard panel |
| UltraNotifications (ticked by default) | `--background` | no window; counts the unread on the bell, opens at once |
| UltraSnip (ticked by default) | `--background` | no window; the Print Screen key snips (taken from the system, so not the Windows Snipping Tool), the screenshot button and Super+Shift+S open at once |
| Sticker board | - | the desktop's own board: its window and file thumbnails are made, not shown, so the first click shows it at once |

A minimized program that is running already is left alone, since a second
start of these single-copy programs would only bring their window forward; a
second `--background` start reaches the running copy, which takes it as
nothing to do. Ticking one in the menu starts it at once as well.

UltraNotifications and UltraSnip are ticked from the start, so the bell
counts and the Print Screen key snips from the first sign-in; the others are
off until ticked. A settings file from before a default gets that program
added once (`startupDefaults` in the file records how many defaults it has
had: 1 UltraNotifications, 2 UltraSnip), and unticking it afterwards holds.

## How the mail count gets there

UltraMail publishes its unread total through
`UltraCanvasDesktopShell::PublishNotice("UltraMail", count, text)` whenever
its account bar refreshes; the desktop reads that notice every five seconds.
ChatCube publishes its unread messages as `"ChatCube"` whenever the count
changes, and takes the notice back when it closes. Any application can
publish a count the same way: the desktop shows the ones it has an icon for
on the info panel, and every one on the application's taskbar button (and
on its pin, while it has no window) - matched by the name it published
under against the window's class, the desktop entry's file name, its
`StartupWMClass=` or its program, in any case and without `.exe`
(`UltraDesktopProgramNumbers`). A notice published as a total of other
programs' counts (`DesktopNoticeKind::TotalOfOthers`) never shows on its
publisher's button: those programs show their own numbers on their own
buttons. UltraNotifications publishes its count that way, so it stays on the
bell and never shows on UltraNotifications' button; a program that adds up
other programs' counts later only has to publish with the same kind.

## Platform

The window list, the virtual desktops, the screenshot, the device markers,
the tray, the lock, the end of the session and the loudspeaker come from the
module's backends: X11 (with logind, the session bus and the sound server)
on Linux and the BSDs, Win32 on Windows. Elsewhere (macOS) the desktop still
runs — application list, launcher, pins, clock, settings, the Sticker board
and the notes work — but the running-apps group stays empty, the Task
Manager says so, and the lock, session and volume calls answer with a
reason. It is an ordinary window on the system's own desktop there, so a
second display gets no wallpaper window of UltraDesktop's.

## On Windows

UltraDesktop runs on Windows too, from the same suite folder as the other
applications, and can take the place of the Windows desktop for one account
— beside Explorer, or on Windows 11 instead of it — with the way back always
one click away.

### Trying it

Start `UltraDesktop.exe`. It covers the main screen below every window, its
bars keep their room (maximised windows stop beside them), and Explorer goes
on running underneath with its own taskbar along the bottom, over the foot of
the right bar. *Close UltraDesktop* on the settings button's right-click menu
ends the trial.

### Beside Explorer

Any one of these switches over, for this account only, without administrator
rights:

- **UOS-Settings → Apps → Startup → At sign-in**: *UltraDesktop beside
  Explorer*;
- the settings button's right-click menu: *Use as the Windows desktop (beside
  Explorer)*;
- `UltraDesktop --use-as-desktop` (what the installer's finish page runs).

From then on the sign-in starts UltraDesktop (an entry *UltraCanvas Desktop*
in Task Manager's startup apps) and Explorer's taskbar hides itself; it slides
in when the pointer touches the bottom edge. Explorer keeps running, so its
notification area, its notifications, its Start menu and the programs that
rely on it work as before. This is the gentle way, and takes effect at once.

### Instead of Explorer

Offered on Windows 11 only. Windows' own Settings, Windows Security, the
Store and the other Microsoft Store apps are drawn by a part of Windows that
Explorer brings up; without Explorer Windows has a stand-in for it only where
it ships `ShellAppRuntime.exe` - Windows 11. On Windows 10 a desktop instead
of Explorer would leave the user without those apps, so
`CanReplaceSystemDesktop(DesktopReplacement::Instead)` is false there and each
of the three ways below says why instead of switching (the note under the
list in UOS-Settings, *Use instead of Explorer...* on the menu, the command's
output). Beside Explorer is the Windows 10 mode.

- **UOS-Settings → Apps → Startup → At sign-in**: *UltraDesktop instead of
  Explorer*;
- the settings button's right-click menu: *Use instead of Explorer (from the
  next sign-in)*;
- `UltraDesktop --use-instead-of-explorer`.

From the next sign-in UltraDesktop is the whole desktop and Explorer does not
start. UltraDesktop then also

- shows the programs' **tray icons** (OneDrive, a VPN client, a chat program)
  on the info panel, above its services: a click opens the program, a right
  click its menu, and their balloons appear as notifications;
- offers **Sign out, Restart and Shut down** on the settings button's
  right-click menu, which the Start menu would otherwise;
- opens its **Applications** window when the Win key is pressed and let go
  on its own, where the Start menu would open (Win with another key is that
  combination, not a tap);
- puts the **wallpaper on every other monitor**, which would otherwise stay
  black — a monitor plugged in or taken away is followed within a few
  seconds, and so is one whose wallpaper was closed (Alt+F4).

The sign-in actually starts *UltraCanvasShellGuard*, which starts
UltraDesktop — and keeps the screen from ever staying empty:

- it starts UltraDesktop again when it crashes; after the third crash within a
  minute, or when UltraDesktop cannot start at all, it starts Explorer for
  that session and says why (UltraDesktop is tried again at the next sign-in);
- on Windows 11 it starts Windows' own *ShellAppRuntime* before UltraDesktop,
  the host a session without Explorer needs for the **Microsoft Store apps**
  — Settings, Calculator, Photos — to open (see below);
- the programs that start with Windows start as with Explorer — where
  ShellAppRuntime runs it starts them, elsewhere the guard does; the ones
  switched off in Task Manager stay off;
- it writes what it did to `%LOCALAPPDATA%\UltraCanvas\ShellGuard.log`.

Without Explorer there is nothing for the parts of Windows that Explorer
hosts: the Start menu, the quick settings (Wi-Fi, volume), the notification
centre and Explorer's own keyboard shortcuts (Win+E, Win+R, Win+X). File
Explorer windows still open — UltraDesktop opens *This PC* for the Start
menu's *File Explorer*, which would otherwise start a second desktop.

**Microsoft Store apps, Windows Settings among them**, are drawn by a part of
Windows that Explorer brings up, so without Explorer they are activated into a
window that never shows (error `0x80040900`, or a splash screen that stays):

- **Windows 11** has `%SystemRoot%\System32\ShellAppRuntime.exe` for a
  session whose shell is another program. The guard starts it before
  UltraDesktop and waits up to five seconds for it to take the session's shell
  window; with it, Settings (also the pages UltraDesktop opens itself:
  display, Wi-Fi, Bluetooth), Calculator and the other Store apps open. They
  draw a plain background in place of their translucent one, and Settings'
  wallpaper previews can stay empty: both come from Explorer. Before the guard
  starts Explorer (the way back, or after three crashes) it ends
  ShellAppRuntime, because Explorer takes the desktop only while nobody holds
  the shell window.
- **Windows 10** has no such host, which is why the switch is not offered
  there. An account that an earlier version switched keeps running instead of
  Explorer until it is changed - UOS-Settings keeps that choice in its list,
  with beside Explorer and the Windows desktop as the ways out - and in that
  state Store apps, Settings among them, do not open. UltraDesktop does not
  offer what would open nothing: the wallpaper menu has no *Display
  settings...*, and the Wi-Fi and Bluetooth panels no *System settings*
  button. A Store app chosen in the Applications window is not started
  into nothing either: the window says why it could not start. Packaged
  desktop programs (Windows Terminal) are no Store apps in this sense and
  start as ever.

The log says which it was (*started ShellAppRuntime, which holds the shell
window after … ms* or *this Windows has no ShellAppRuntime.exe*). Two `DWORD`
values under `HKEY_CURRENT_USER\Software\UltraCanvas\DesktopShell`, read at
sign-in, are there for a Windows on which the host misbehaves:
`StartShellAppRuntime` = 0 does not start it, and `StartupProgramsByGuard` = 1
has the guard start the programs that start with Windows also beside it.

### Back to the Windows desktop

- UOS-Settings → Apps → Startup → At sign-in: *The Windows desktop*;
- the settings button's right-click menu: *Switch back to the Windows
  desktop*;
- `UltraDesktop --restore-desktop` — also from Task Manager when nothing else
  is at hand: Ctrl+Shift+Esc, *Run new task*, `UltraDesktop --restore-desktop`
  (the installer registers the name, so no path is needed);
- uninstalling the suite does the same.

Each of them removes the start at sign-in, beside or instead, and gives the
taskbar back the state it had before the switch — auto-hide or not, as you had
it. A desktop the sign-in started closes within a second; instead of Explorer,
Explorer then starts in its place at once, and should UltraDesktop not respond
any more, the guard ends it after five seconds and starts Explorer all the
same.

### What works, and what differs from Linux

| | On Windows |
|---|---|
| Running applications | every window Explorer's taskbar would show, with its program's icon; Microsoft Store apps by the program inside their frame |
| Applications window | the Start menu's programs, named as the Start menu names them, and the Microsoft Store apps (Calculator, Photos, Settings …) with their tile icons; instead of Explorer (Windows 11) the Win key opens it |
| Virtual desktops | the organiser shows at least the settings' count of Windows' desktops and switches between them while Explorer runs; a button for a desktop Task View lacks adds it (Explorer's Ctrl+Win+D), removing one is done in Task View, and *Move to* moves only UltraDesktop's own windows |
| Super+V | taken by Windows' own clipboard history while Explorer runs, so the clipboard panel opens from its bar button instead; free instead of Explorer |
| Other monitors | beside Explorer, Explorer's desktop shows there; instead of Explorer, UltraDesktop's wallpaper; either way UltraDesktop's bars on the monitors that are given some |
| RAM disc | UltraFiler's RAM disc - an ImDisk drive, or a folder in `%TEMP%` without ImDisk, which UltraFiler's dialog says |
| Info panel | webcam from Windows' privacy indicator, microphone and speaker from the audio sessions, switching the microphones off through their endpoints' mute and the cameras through the account's privacy setting, the volume from the default endpoint, battery, keyboard layout, network, USB and Bluetooth; instead of Explorer also the tray icons |
| Lock screen | `LockWorkStation`, from the ⚙ menu; Win+L is Windows' own |
| Notifications | beside Explorer other programs' notifications are drawn by Windows, as before; instead of Explorer the tray icons' balloons are drawn by UltraDesktop |

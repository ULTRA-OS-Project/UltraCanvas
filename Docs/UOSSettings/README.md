# UOS-Settings

## Overview

UOS-Settings is the ULTRA OS settings application: it holds the settings
that belong to the system rather than to one application. It ships as
`Apps/UOSSettings` and builds the program `UOS-Settings`
(`-DBUILD_UOS_SETTINGS=ON`, the default). Its version is the first line of
`Docs/UOSSettings/CHANGELOG.md` and shows in the window title.

The window is laid out like UltraFiler's settings - a tree of pages on the
left, the selected page on the right and Close at the foot - and built on the
same framework kit, `UltraCanvasSettingsPageKit`
([doc](../UltraCanvas/UltraCanvasSettingsPageKit.md)), as a main window with
the ULTRA OS logo - the emblem with its lettering, as on the taskbar - above
its tree. There is no Apply - every change is written at once and is picked
up the next time an application opens the setting.

## Pages

Eight sections by subject, each with its icon, the one settings are most
often looked for in first; one subject to a page. A click on a section opens
its first page; *Power*, *Language* and *Notifications* are one page each.
UOS-Settings opens on *Desktop > Screens and layout*.

| Section | Pages (`--page`) |
|---|---|
| **Appearance** | Look (`appearance/look`), Wallpaper (`appearance/wallpaper`), Emoji (`appearance/emoji`) |
| **Desktop** | Screens and layout (`desktop/screens`), Taskbar (`desktop/taskbar`), Dock (`desktop/dock`), Toolbar (`desktop/toolbar`), Widgets (`desktop/widgets`), Sticker board (`desktop/sticker-board`), Keyboard shortcuts (`desktop/shortcuts`) |
| **Apps** | Apps window (`apps/window`), Startup (`apps/startup`) |
| **Files** | File manager (`files/file-manager`), File dialogs (`files/file-dialogs`) |
| **Power** | (`power`) |
| **Language** | (`language`) |
| **Notifications** | (`notifications`) |
| **Network** | Proxy (`network/proxy`), Trusted certificates (`network/certificates`) |

`UOS-Settings --page <page>` opens the window on a page, and a running
UOS-Settings shows the page when it is started so. A section's own id
(`appearance`) is its first page. Earlier versions had other pages; their ids
still work:

| Before | Now |
|---|---|
| Desktop (`desktop`) | *Desktop > Screens and layout*; its other fields are under *Appearance > Wallpaper*, *Desktop > Taskbar*, *Toolbar* and *Sticker board*, *Apps > Startup*, *Files > File manager* and *Power* |
| Desktop > Theme | *Appearance > Look*, which it was a second way to |
| Desktop > Info bar (`desktop/info-bar`) | *Desktop > Toolbar* |
| Handling > Taskbar (`handling/taskbar`) | *Desktop > Taskbar* |
| Launcher > Display (`launcher/display`) | *Apps > Apps window* |
| File dialogs > Last used folder (`file-dialogs/last-folder`) | *Files > File dialogs* |
| Notifications > Registrations (`notifications/registrations`) | *Notifications* |
| Devices > Trusted certificates (`devices/certificates`) | *Network > Trusted certificates* |

### Choices as pictures

What a choice looks like can be shown, so it is chosen by its picture, not
from a list of words: a row of tiles, the chosen one framed in the accent
colour. They are the framework's gallery (`UltraCanvasGalleryPicker`) holding
one choice, `PictureChoice` in `ui/UOSSettingsPictureChoice.*`; the arrow
keys, Home and End move the choice, and a choice that has no use as the
others are set is grayed out. The drawings (`ui/UOSSettingsPictures.*`) are
made in the colours of the look and the accent, and made again when those
change.

A choice is saved when it is made, a text field when it is left or Return is
pressed. Whatever is about the desktop goes to UltraDesktop's settings file -
`<config dir>/ultraos/desktop.json` (`$XDG_CONFIG_HOME`, else `~/.config`;
`%APPDATA%` on Windows; `~/Library/Application Support` on macOS). A choice
reads the file, changes its own setting in it and writes it back, so nothing
else in it - the sticky notes UltraDesktop keeps there, a setting the desktop
changed meanwhile - is touched. A running UltraDesktop checks the file once a
second and follows. The file is read and written by UltraDesktop's own
settings code (`Apps/UltraDesktop/ui/UltraDesktopSettings.*`, compiled into
UOS-Settings too), so the two programs agree on it.

### Appearance > Look

The look every UltraCanvas application takes, over what the computer says:

| Row | Choices |
|---|---|
| **System / Light / Dark** | Three pictures of a window in that look |
| **Accent** | A row of round swatches: *System* (half light, half dark) and eight colours, the chosen one named beside them; the `#rrggbb` field takes any other |
| **Font** | *System* or an installed family, each shown in itself; beside it the size, *System* or 8 to 24 pt |
| **Text scale** | 100 % to 200 %, over the computer's own text scale |
| **Contrast** | *System*, *High*, *Normal* |
| **Light text** | *Firm* (light text on a dark ground drawn a little stronger, the default) or *Plain* |
| **Scrollbars** | *Slim* (6 px), *Normal* (8 px, the default), *Wide* (12 px: for a touch screen, or a hand that is not steady) |
| **Show scrollbars** | *Always* (the default), *While pointing at the view* (and for a second after it scrolled), *System*: as the computer does - hidden on a Mac with a trackpad, on Windows 11 unless *Always show scrollbars* is on, and where GNOME's overlay scrolling is |
| **Corners** | *Square*, *Soft* (the default) or *Round*: buttons, fields, lists, menus, dialogs, and the ends of the scrollbars |

*System* follows the computer - Windows' and macOS' light or dark mode and
accent, the desktop's theme and fonts on Linux; a choice here comes before
it for every application. Under the rows a preview strip - a label, a
button, a field, a dropdown and a list that scrolls, on the panel colour - is
styled from the theme the choices give, so the page shows the result. Every
change is written at once to `Appearance.conf` in the settings folder below,
through `UltraCanvas::AppearanceSettings` (`UltraCanvasAppearanceSettings.h`;
the file and the watcher are *The setting* in
[`UltraCanvasTheme.md`](../UltraCanvas/UltraCanvasTheme.md)), and a running
application follows it within a moment, as it follows a change of the
desktop. `ULTRACANVAS_HOST_APPEARANCE` still overrules it for one run.

```
look=dark
accent=#e95420
font=system
fontsize=system
scale=1.25
contrast=system
lighttext=firm
scrollbar=wide
```

The three lines of the shape (`scrollbar`, `scrollbarshow`, `corners`) are
written once they differ from the default. Lines this version does not know
are kept.

### Appearance > Wallpaper

| Field | What it does |
|---|---|
| **The picture** | What the desktop shows now, on a 16:9 screen, with its name. Under it the pictures ULTRA OS brings - *ULTRA OS A* (the default), *H* and *K* - and, once chosen, the person's own: a click shows it (`wallpaper`: empty for the default, the name of one of ULTRA OS's, or a path). The field takes a path, *Browse...* opens the file dialog with every bitmap, layered image, drawing and 3D type this build reads (FileLoader's `AddPictureLoadTypes`); a drawing or a 3D model is shown here as the desktop makes it into a picture. Choosing a picture ends *Live Earth*. |
| **Wallpaper size** | How the picture meets the screen: *Fill the screen, edges cut off* (the default), *Show the whole picture* or *Stretch to the screen* (`wallpaperFit`: `fill`, `whole`, `stretch`). Also on the wallpaper's right-click menu. Grayed out while *Live Earth* is *Europe and Africa as a globe* or *Asia and Australia as a globe*: the round Earth is always shown whole, on black. |
| **Live Earth** | The newest picture of the Earth from space in the wallpaper's place: one of the ten pictures of UltraDesktop's Earth widget, or *Off* (the default) (`liveEarth`). This row and the next two are there only in a build with network support. |
| **New picture** | How often the desktop looks for a new picture of the Earth: every 10 or 30 minutes, every hour, every 3 (the default) or 6 hours, or once a day (`liveEarthMinutes`). |
| **Picture quality** | *High resolution* (the default) loads the picture in the screen's own pixels, up to a few megabytes; *Standard* a quarter of that (`liveEarthHighResolution`). |

### Appearance > Emoji

How every application draws emoji - in a mail's subject, a chat message, a
file name. ULTRA OS brings two emoji fonts of its own (`media/emoji/`), so
emoji show on every computer, whatever fonts it has.

| Choice (a picture each) | What the applications draw |
|---|---|
| **Colour** (the default) | Noto Color Emoji, the same pictures on every computer. |
| **Black and white** | Noto Emoji, drawn in the colour of the text around them. |
| **System** | The computer's own emoji font (Segoe UI Emoji on Windows, the one fontconfig prefers on Linux); Noto Color Emoji fills in where it has none. |

The choice is written to `Emoji.conf` (`style=colour`, `style=monochrome` or
`style=system`) in the settings folder below, through
`UltraCanvas::EmojiSettings` (`UltraCanvasEmojiSettings.h`). An application
reads it when it starts, so a change shows in the applications started after
it - UOS-Settings' own sample line included. On macOS the applications draw
Apple's emoji whatever the setting says.

### Desktop > Screens and layout

| Field | What it does |
|---|---|
| **Screens** | With more than one monitor, a picture of them all on top of the page, where they stand beside each other and to scale, each drawn as what it is - a monitor on its stand, a laptop with its keyboard, a tablet without either; an all-in-one's own screen is a monitor - with its bars, its number and its name: the monitor's own, the one on its case (`DELL U2720Q`), and for a laptop's panel the laptop's (`XPS 13 9310`; *Built-in screen of XPS 13 9310* over the settings below and in the tooltip). Two monitors of the same model also show the connection they hang on, and a monitor that does not say what it is goes by that alone (`HDMI-1`, `DISPLAY2`). Over the settings below and in the tooltip its size, its resolution and its real pixels per inch follow the name (*Screen 2 - DELL U2720Q, 27″, 3840 × 2160, 163 DPI*), the size as the monitor reports it; one that reports none - a projector, some televisions - shows its resolution alone. A click chooses one; *Layout*, *Taskbar* and *Toolbar* below are that screen's own (the main screen's `layout`, `taskbarEdge`, `taskbarShown`, `toolbarEdge` and `toolbarShown`, any other's entry in `screens`, by the monitor's name). With a single screen the page starts with its picture, its bars in it, its name and its size (*Built-in screen of XPS 13 9310, 13.4″, 1920 × 1200, 169 DPI*). |
| **Layout** | The desktop's layout, as three pictures above the other fields: *Taskbar and toolbar* (the default), *Top strip and dock*, *One panel with labels*. A click chooses another and writes it (`layout`: `bars`, `dock`, `panel`). The ids, names and pictures (`media/images/desktop/layout-*.svg`) come from the `Layouts` table in `UltraDesktopSettings.cpp`; see [the layouts](../UltraDesktop/README.md#the-other-layouts). |
| **Taskbar** | A picture for each place: the screen edge the taskbar sits on - Left, Right, Top or Bottom - or *Not shown*. Only the places the layout has are offered: the dock is at the bottom, the panel on the left or the right. |
| **Toolbar** | The same for the bar with the clock, the weather, the virtual desktops, the tools and the info icons. In *One panel with labels* it is part of the panel and follows the taskbar, and this choice is not there. |

### Desktop > Taskbar

When the desktop's taskbars are in sight, which running applications they show,
and in which order.

- **Visibility** (`taskbarShow`), for the layout *Taskbar and toolbar*: *Always
  visible* (`always`, the default), *Hide when a window needs the space*
  (`dodge`) or *Hide until the pointer is at the edge* (`hide`) - the dock's
  three, from `kBarShows` in `UltraDesktopSettings.h`, for the taskbar on any
  edge of any screen. See
  [A taskbar that hides](../UltraDesktop/README.md#a-taskbar-that-hides).
- **App order** (`appOrder`): *Automatic* (the default) - the application
  used last comes first - or *Manual* - the order the icons are dragged into.
- Where the one used last goes, for *Automatic*, in two groups beside each
  other. **Horizontal bar** (`appOrderHorizontal`): *Last on the right* (the
  default) or *Last on the left*. **Vertical bar** (`appOrderVertical`):
  *Last on top* (the default) or *Last on bottom*. The pictures show the bar
  and the way an icon goes; both are grayed out under *Manual*.
- **Apps shown** (`appsShown`): *All apps* (the default) on every taskbar, or
  *Only apps on the same screen* - with more than one taskbar, each shows the
  applications whose windows are on its screen.
- **Tool applications** (`toolAppsOnTaskbar`): whether the windows of
  UltraClipboard, UltraSnip and UltraToDo - which have buttons of their own on
  the toolbar's tool group - are listed on the taskbar as well: *Only on the
  tool group* (the default) or *On the taskbar too*. A running desktop
  re-reads its window list at once.

### Desktop > Dock

The dock of the layout *Top strip and dock* (`dock` in the desktop's settings
file), the same on every screen that has one. Each choice is a picture; the
choices themselves come from `kBarShows`, `kDockSizes` and `kDockMagnify` in
`UltraDesktopSettings.h`, so the page and the desktop's **Dock** menu offer
the same. See [The dock](../UltraDesktop/README.md#the-dock).

- **Visibility** (`dock.show`): *Always visible* (`always`, the default),
  *Hide when a window needs the space* (`dodge`) or *Hide until the pointer
  is at the edge* (`hide`).
- **Icon size** (`dock.size`): *Small icons* (the default), *Medium icons* or
  *Large icons*.
- **Icons under the pointer** (`dock.magnify`): *Icons keep their size*
  (100), or they grow to 150 % or 200 % (the default). A file with another
  percentage shows none of the three as chosen and keeps it until one is.
- **Names** (`dock.names`): *Name over the icon* (the default) or *No names*.

### Desktop > Toolbar

| Field | What it does |
|---|---|
| **Tool order** | The order of the right bar's tools (the Sticker board, the notes, the widgets, the clipboard, Snip, UltraToDo): *Most used first* (the default) - a tool moves up once it has been used clearly more often than the one above it - or *Fixed*, their usual order (`toolOrder`: `use`, `fixed`). The desktop keeps the counts (`toolUses`) and follows the change at once. |
| **Battery** | The battery on the right bar: *Icon and percentage* (the default, the percentage as a badge on the icon) or *Icon only* (`batteryPercent`) - the icon's fill shows the level either way, and its tooltip the percentage. Also on the battery's right-click menu in UltraDesktop. |
| **Virtual desktops** | How many the organiser offers (1-9); asked of the window manager, which may offer another number. |

**Info bar**: a tick box, beside its icon, for each icon of the desktop's info
panel at the foot of the toolbar: Email, Chat (shown where ChatCube is
installed), Notifications, Internet / LAN, VPN, Bluetooth, Wi-Fi, USB,
Keyboard, Webcam, Microphone, Loudspeaker, Battery, Task Manager and the tray
icons of other programs (which of those have a place of their own on the bar
is chosen on the desktop, behind the info panel's *Other* button). Unticked,
the icon leaves the bar within a second (`hiddenInfoItems` in
`desktop.json`); what it watches keeps running. The desktop opens this page
from *Info bar icons...* on the info panel's right-click menu, which also
offers *Hide this icon* for the icon under the pointer.

### Desktop > Widgets

The desktop's weather and widget board (`widgets` in `desktop.json`):

- **Show the weather beside the clock** (`weatherOnBar`).
- **Place**: the place the weather is for. Type a town into **Find a
  place**, **Search** (or Enter) asks Open-Meteo's geocoding - in the
  language UOS-Settings shows - and **Matches** offers what it found;
  choosing one writes it at once (`placeName`, `latitude`, `longitude`). The
  search runs on a thread of its own, so a slow network never freezes the
  window.
- **Units**: Celsius and km/h, or Fahrenheit and mph (`units`).
- **Read again**: every 10, 15 or 30 minutes, every hour, or every 2 or 4
  hours - how often the weather, the news and the share prices are fetched
  (`refreshMinutes`).
- **Share prices > Source**: **Yahoo Finance** (no key; an address Yahoo
  does not document, so it may change or turn requests away) or
  **Finnhub** (a documented API, free for US shares with a key from
  finnhub.io) - `stocksSource`. With a key stored, each source stands in
  when the other fails.
- **Finnhub key**: pasted into a password field and stored with **Save
  key** (or Enter), removed with **Remove**. The key goes into an encrypted
  vault (UltraVault's `DeviceKeyVault`, `Widgets/` beside `desktop.json`),
  never into the settings file; the field is emptied once it is stored and
  the page only says whether a key is there. Storing or removing it raises
  `stocksKeyStamp` in `desktop.json`, which tells the running desktop to
  read the vault again.

The desktop takes every change over within a second. It opens this page
from *Widget settings...* on the weather's right-click menu and under the
widget board's *Add widget*. The cards themselves - the feeds, the symbols -
are chosen on the board.

### Desktop > Sticker board

| Field | What it does |
|---|---|
| **Cards** | How a card of the Sticker board shows its file: *Text only*, *Thumbnail and text* (the default) or *Thumbnail and text in a row* (`categoryBoard.display`: `text`, `thumbnail`, `row`). Also on a card's right-click menu, under *Display*; an open board follows the change at once. |
| **Hover preview** | The size of the larger picture that opens beside a Sticker board card when the pointer rests on it: *Small*, *Medium* (the default) or *Large* (`categoryBoard.hoverPreview`). Also on a card's right-click menu. |
| **Dropped files** | Where files dropped on the wallpaper go: the Sticker board's Unsorted category (the default) or the Desktop folder, shown as icons. |

### Desktop > Keyboard shortcuts

The key combinations that open something of the desktop from any program: a
row each for *Applications*, *Switch between open windows*, *Clipboard
history*, *Snip an area* and *Lock screen* (`shortcuts`; the actions and what
they come with are in [UltraDesktop's README](../UltraDesktop/README.md)).

A click on a combination makes the field wait - *Press the keys…* - for the
new one ([UltraCanvasShortcutInput](../UltraCanvas/UltraCanvasShortcutInput.md)):
Backspace takes the shortcut away (*None*), Escape keeps it, *Reset* goes
back to the one the desktop comes with. While a field waits, a running
UltraDesktop lets its own shortcuts go, so Super+V can be pressed there
without opening the clipboard panel.

Under the rows the page says when a combination is used by another action
already (it is refused) and when another program holds it at the moment (it is
saved, and works once that program lets go of it). The notes at the foot say
whose combinations come first: the window manager's, Explorer's beside
Explorer, the compositor's in a Wayland session. Under labwc - ULTRA OS's own
session - and sway the keys are in the compositor's configuration and run
`UltraDesktop --command`; the page does not change those.

### Apps > Apps window

How the launcher - the desktop's Apps window, which lists every installed
application - shows them. An open Apps window follows a change too.

| Field | What it does |
|---|---|
| **Layout** | The applications as *Cards* (the default), *Group boxes* or *Tree and list* (`appsDisplay`: `cards`, `groups`, `tree`). The switch at the Apps window's top left sets the same. |
| **Card style** | The cards' sub-categories: *Classic*, side by side under their names, or *Sub-categories in boxes* (`appsCardStyle`: `classic`, `boxed`). Grayed out unless the layout is *Cards*. |
| **App icons** | *Icon only* (the default), or *On a background plate*: each application's icon on a light rounded square - white in the light look (`appsIconPlate`). The icons are in the same places either way. |
| **Card headings** | How large the category's name is on its card (`appsCardHeadingSize`). Grayed out unless the layout is *Cards*. |
| **Sub-categories** | Above how many applications a category is split into its kinds - Web browsers, Painting, Board games - or *Never* (`appsSplitAbove`, 8 by default). |
| **Recent shows** | How many of the applications started last *Recently used apps* shows (`recentAppsShown`, 8 by default). |
| **Removed apps** | How many applications were removed from the Apps window with its right-click menu; *Show them again* lists them all again (`hiddenApps`). |

### Apps > Startup

| Field | What it does |
|---|---|
| **Start with the desktop** | A checkbox for each of ChatCube, UltraMail, UltraClipboard, UltraNotifications, UltraSnip and the Sticker board, started a few seconds after the desktop unless running already (`startWithDesktop` in the file). ChatCube and UltraMail start minimized, so messages and mail arrive in the background; UltraClipboard, UltraNotifications and UltraSnip start without a window, so they open at once when asked for; the Sticker board is made ready unseen, its thumbnails made. |
| **At sign-in** (Windows only) | What this account's sign-in starts. *The Windows desktop*: Explorer, as Windows has it - the way back from either of the others, at once: the taskbar as it was, and a desktop the sign-in started closes (instead of Explorer, Explorer then starts in its place). *UltraDesktop beside Explorer*: UltraDesktop starts at every sign-in - and now, if it is not running - and Explorer's taskbar hides itself. *UltraDesktop instead of Explorer* (Windows 11; on Windows 10 the choice is not in the list, and a note under it says why - Windows' Settings and the other Microsoft Store apps would not open without Explorer there - unless the account already runs that way, which it keeps until changed): from the next sign-in UltraDesktop is the whole desktop, with the programs' tray icons and sign out, restart and shut down; Explorer does not start, unless UltraDesktop fails. Not a setting in the file: it is the account's start at sign-in, through `UltraCanvasDesktopShell::ReplaceSystemDesktop` / `RestoreSystemDesktop`, so the choice always shows what is true. See [UltraDesktop on Windows](../UltraDesktop/README.md#on-windows). |

### Files > File manager

| Field | What it does |
|---|---|
| **File manager** | The program the desktop's folder buttons start (`filerProgram`); there is always one. |
| **RAM disc** | What the desktop's RAM disc button opens (`ramDiscPath`). `ultrafiler`: UltraFiler shows its RAM disc, or offers to make one. A folder: that folder. Empty: no button. |

### Files > File dialogs

Where the framework's file dialog (`UltraCanvasFileDialog`) opens when the
application does not name a folder itself - UltraMail's *Attach file*, for
one.

| Control | What it does |
|---|---|
| **Last used folder: One common folder** | Every application shares one last used folder: whichever used a file dialog last, the next opens there. |
| **Last used folder: Their own folders** | Each application decides, in the table below. |
| Table: **Application** | The applications that use the framework's file dialog (`KnownFileDialogApplications()`), plus any other that has opened one. |
| Table: **Opens in** | The folder that application's next file dialog opens in. |
| Table: **Global \| Individual** | Global: the application shares the common folder. Individual: it keeps its own, starting from the common one until it has used a folder of its own. Only active under *Their own folders*. |

The table has a header and scrolls vertically when there are more
applications than fit.

### Power

A drawing of the battery shows the two levels on it.

| Field | What it does |
|---|---|
| **First battery warning**, **Second battery warning** | When the desktop warns that the battery runs low: the first notification when the battery, not charging, has fallen to this level (*At 25%* by default; 15, 20, 30, 40 or 50 %), the second at the lower one (*At 5%* by default; 3, 8 or 10 %). Both stay until closed or until the battery charges. *Off* switches a warning off. A running desktop follows the change at once (`batteryLowPercent`, `batteryCriticalPercent`); the battery's icon is red from the first level down. |
| **Dim the screen after**, **Suspend on battery after**, **Suspend on mains power after** | What the desktop does while nobody is at the computer: after this long without a key press or a pointer movement the screen is dimmed (*5 min* by default; 1, 2, 10, 15 or 30), and the computer suspended - on the battery (*15 min* by default; 5, 10, 30, 60 or 120) and on mains power (*Never* by default). *Never* switches one off. A running desktop follows the change at once (`idleDimMinutes`, `idleSuspendBatteryMinutes`, `idleSuspendMainsMinutes`). Used where UltraDesktop is the only desktop in the session: beside another desktop's power manager, and on Windows and macOS, the system does this by its own settings, and the page names what does it. |

### Language

The language every application shows its menus, buttons and messages in:
*System* follows the computer's own language setting, and a language is
offered when a translation of the standard set ships for it (a folder
under `media/locale/` or under `locale/` in the UltraCanvas settings
folder with a `Standard.json`). The choice is written to `Language.conf`
in the UltraCanvas settings folder and read by every application when it
starts; the command line (`--lang`) and the `ULTRACANVAS_LANG` variable
override it for one start. The *Translator* field is the name the
translation editor writes into the catalogues it saves. **Translate
applications...** starts that editor, UOS-Localisation
([`Docs/UOSLocalisation/README.md`](../UOSLocalisation/README.md)), in the
language chosen here; until 0.28 it was this program's *Language >
Translations* page. See `Docs/Modules/UltraLocalisation/README.md`.

### Notifications

What Windows keeps for each application whose notifications were shown as
toasts: its name and icon, and the program a click on one of them starts
(`UltraCanvasNotificationActivation.h`). The table lists each application's
ID and its click handler; **Remove all** takes them out, as the installer's
uninstaller does - for a folder unpacked from the ZIP package, which has no
uninstaller, before it is deleted. An application registers again the next
time it starts or shows a notification. Elsewhere than Windows the page says
there is nothing to remove.

The same from a command prompt or a script, with no window:

```
UOS-Settings --remove-notification-registrations
```

which the ZIP package's `uc-remove-registrations.cmd` runs.

### Network > Proxy

The proxy every ULTRA OS application uses from its next connection on; while
none is chosen, the system's own proxy settings apply.

### Network > Trusted certificates

The network scanners and printers whose self-signed HTTPS certificate was
trusted the first time they were reached (IODeviceManager's trust on first
use - see `Docs/Modules/IODeviceManager/Architecture.md`). From then on each
is reached only while it presents the same key; a device that was reset or
replaced presents a new one and is refused until its old key is forgotten.

| Column | What it shows |
|---|---|
| **Device** | The name the device was discovered under - its DNS-SD instance name, or, for a device named by its address in configuration, the name a printer gives itself or the make and model a scanner reports - kept beside its key. *(name not known)* for a key learned before any name was, until the device is listed again. |
| **Address** | The address the key is kept under, `host:port`. |
| **Key** | The SHA-256 of the device's public key, base64; the tooltip has it in full. |
| **Forget** | Removes the key. The device's new key is learned the next time it is reached - on the same terms as the first time, so forget one only when you know it was reset or replaced. |

A device whose certificate a certificate authority vouches for is never
listed: it is checked the ordinary way. With nothing trusted yet, the page
says when a device will appear. The keys are kept in
`DeviceCertificates.conf` in the same settings folder as `FileDialog.conf`
(below), read and written through `UltraCanvasIODeviceTlsTrust.h`, so
UOS-Settings and the applications that reach the devices agree on it.

## The look and the language

The window is light or dark as the desktop is - or as its own Appearance >
Look page says - in the desktop's font and size: its colours and sizes are
the settings page kit's ([`UltraCanvasSettingsPageKit.md`](../UltraCanvas/UltraCanvasSettingsPageKit.md)),
which are the framework theme's roles. Every text the pages show goes
through `Tr` (UltraLocalisation); the English set is
`media/locale/en/UOS-Settings.json`, and UOS-Localisation, the translation
editor, edits every application's sets, this one's included.

## Where the settings live

`Appearance.conf` (Appearance > Look, six lines), `Emoji.conf` (Appearance >
Emoji, one `style=` line) and `FileDialog.conf` in
the UltraCanvas settings folder - `%APPDATA%\UltraCanvas`
on Windows, `~/Library/Application Support/UltraCanvas` on macOS,
`$XDG_CONFIG_HOME/UltraCanvas` (or `~/.config/UltraCanvas`) elsewhere. Both
the file dialog and UOS-Settings use `UltraCanvas::FileDialogSettings`
(`UltraCanvasFileDialogSettings.h`); every write re-reads the file first, so
one program never throws away what another wrote meanwhile.

```
lastfolder.mode=individual        # global | individual
folder=/home/me/Documents         # the common folder
app.UltraMail.scope=individual    # global | individual
app.UltraMail.folder=/home/me/Mail attachments
```

## Files

| File | What it is |
|---|---|
| `main.cpp` | Starts the application and the window |
| `ui/UOSSettingsWindow.*` | The window: the tree of sections and pages, and every page |
| `ui/UOSSettingsPictureChoice.*` | `PictureChoice`: one choice of a few, each with its picture |
| `ui/UOSSettingsPictures.*` | The pictures, drawn as SVG in the colours of the theme |
| `media/icons/settings/*.svg` | The sections' icons |
| `../UltraDesktop/ui/UltraDesktopSettings.cpp`, `UltraDesktopWidgetFeeds.cpp` | Compiled in from UltraDesktop: the desktop's settings file and the Finnhub key's vault, and the place search (through UltraNet where the build has it) |
| `UOS-Settings.desktop` | The freedesktop entry |
| `media/appicon/UOS-Settings.{svg,png}` | The application icon |

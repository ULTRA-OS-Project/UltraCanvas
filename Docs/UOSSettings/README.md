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
the ULTRA OS logo above its tree. There is no Apply - every change is
written at once and is picked up the next time an application opens the
setting.

## Pages

### Desktop

UltraDesktop's settings, which used to be a window of the desktop's own.
UOS-Settings opens on this page.

| Field | What it does |
|---|---|
| **Screens** | With more than one monitor, a picture of them all on top of the page, where they stand beside each other and to scale, each drawn as what it is - a monitor on its stand, a laptop with its keyboard, a tablet without either; an all-in-one's own screen is a monitor - with its bars, its number and its name: the monitor's own, the one on its case (`DELL U2720Q`), and for a laptop's panel the laptop's (`XPS 13 9310`; *Built-in screen of XPS 13 9310* over the settings below and in the tooltip). Two monitors of the same model also show the connection they hang on, and a monitor that does not say what it is goes by that alone (`HDMI-1`, `DISPLAY2`). Over the settings below and in the tooltip its size, its resolution and its real pixels per inch follow the name (*Screen 2 - DELL U2720Q, 27″, 3840 × 2160, 163 DPI*), the size as the monitor reports it; one that reports none - a projector, some televisions - shows its resolution alone. A click chooses one; *Layout*, *Taskbar* and *Toolbar* below are that screen's own (the main screen's `layout`, `taskbarEdge`, `taskbarShown`, `toolbarEdge` and `toolbarShown`, any other's entry in `screens`, by the monitor's name). The rows under *All screens* are for all of them. With a single screen a line at the top of the page shows its picture, its name and its size (*Built-in screen of XPS 13 9310, 13.4″, 1920 × 1200, 169 DPI*). |
| **Layout** | The desktop's layout, as three pictures above the other fields: *Taskbar and toolbar* (the default), *Top strip and dock*, *One panel with labels*. The one in use is pressed; a click chooses another and writes it (`layout`: `bars`, `dock`, `panel`). The ids, names and pictures (`media/images/desktop/layout-*.svg`) come from the `Layouts` table in `UltraDesktopSettings.cpp`; see [the layouts](../UltraDesktop/README.md#the-other-layouts). |
| **Taskbar** | The screen edge the taskbar sits on - Left, Right, Top or Bottom - or *Not shown*. Only the places the layout has are offered: the dock is at the bottom, the panel on the left or the right. |
| **Toolbar** | The same for the bar with the clock, the weather, the virtual desktops, the tools and the info icons. In *One panel with labels* it is part of the panel and follows the row above. |
| **Theme** | The look of every application, the desktop's bars included: Dark, Light or As the system. The same setting as *Appearance > Look* (`look` in Appearance.conf). |
| **Dropped files** | Where files dropped on the wallpaper go: the Sticker board's Unsorted category (the default) or the Desktop folder, shown as icons. |
| **Battery** | The battery on the right bar: *Icon and percentage* (the default, the percentage as a badge on the icon) or *Icon only* - the icon's fill shows the level either way, and its tooltip the percentage. Also on the battery's right-click menu in UltraDesktop. |
| **First battery warning**, **Second battery warning** | When the desktop warns that the battery runs low: the first notification when the battery, not charging, has fallen to this level (*At 25%* by default; 15, 20, 30, 40 or 50 %), the second at the lower one (*At 5%* by default; 3, 8 or 10 %). Both stay until closed or until the battery charges. *Off* switches a warning off. A running desktop follows the change at once (`batteryLowPercent`, `batteryCriticalPercent`); the battery's icon is red from the first level down. |
| **Dim the screen after**, **Suspend on battery after**, **Suspend on mains power after** | What the desktop does while nobody is at the computer: after this long without a key press or a pointer movement the screen is dimmed (*5 min* by default; 1, 2, 10, 15 or 30), and the computer suspended - on the battery (*15 min* by default; 5, 10, 30, 60 or 120) and on mains power (*Never* by default). *Never* switches one off. A running desktop follows the change at once (`idleDimMinutes`, `idleSuspendBatteryMinutes`, `idleSuspendMainsMinutes`). Used where UltraDesktop is the only desktop in the session: beside another desktop's power manager, and on Windows and macOS, the system does this by its own settings, and the three fields say so in their tooltip. |
| **Wallpaper** | The picture behind the desktop; empty is the framework's picture. *Browse...* opens the file dialog and ends *Live Earth*. |
| **Wallpaper size** | How the picture meets the screen: *Fill the screen, edges cut off* (the default), *Show the whole picture* or *Stretch to the screen* (`wallpaperFit`: `fill`, `whole`, `stretch`). Also on the wallpaper's right-click menu. Grayed out while *Live Earth* is *Europe and Africa as a globe* or *Asia and Australia*: the round Earth is always shown whole, on black. |
| **Live Earth** | The newest picture of the Earth from space in the wallpaper's place: one of the nine pictures of UltraDesktop's Earth widget, or *Off* (the default) (`liveEarth`). This row and the next two are there only in a build with network support. |
| **New picture** | How often the desktop looks for a new picture of the Earth: every 10 or 30 minutes, every hour, every 3 (the default) or 6 hours, or once a day (`liveEarthMinutes`). |
| **Picture quality** | *High resolution* (the default) loads the picture in the screen's own pixels, up to a few megabytes; *Standard* a quarter of that (`liveEarthHighResolution`). |
| **RAM disc** | The folder the desktop's drive button opens; empty, no button (the default on Windows). |
| **File manager** | The program the desktop's folder buttons start. |
| **Virtual desktops** | How many the organiser offers (1-9); asked of the window manager, which may offer another number. |
| **Tool applications** | Whether the windows of UltraClipboard, UltraSnip and UltraToDo - which have buttons of their own on the right bar's tool group - are listed on the taskbar as well: *Only on the tool group* (the default) or *On the taskbar too* (`toolAppsOnTaskbar`). A running desktop re-reads its window list at once. |
| **Tool order** | The order of the right bar's tools (the Sticker board, the notes, the widgets, the clipboard, Snip, UltraToDo): *Most used first* (the default) - a tool moves up once it has been used clearly more often than the one above it - or *Fixed*, their usual order (`toolOrder`: `use`, `fixed`). The desktop keeps the counts (`toolUses`) and follows the change at once. |
| **Sticker board cards** | How a card of the Sticker board shows its file: *Text only*, *Thumbnail and text* (the default) or *Thumbnail and text in a row* (`categoryBoard.display`: `text`, `thumbnail`, `row`). Also on a card's right-click menu, under *Display*; an open board follows the change at once. |
| **Hover preview** | The size of the larger picture that opens beside a Sticker board card when the pointer rests on it: *Small*, *Medium* (the default) or *Large* (`categoryBoard.hoverPreview`). Also on a card's right-click menu. |
| **Start with the desktop** | A checkbox for each of ChatCube, UltraMail, UltraClipboard, UltraNotifications, UltraSnip and the Sticker board, started a few seconds after the desktop unless running already (`startWithDesktop` in the file). ChatCube and UltraMail start minimized, so messages and mail arrive in the background; UltraClipboard, UltraNotifications and UltraSnip start without a window, so they open at once when asked for; the Sticker board is made ready unseen, its thumbnails made. |
| **At sign-in** (Windows only) | What this account's sign-in starts. *The Windows desktop*: Explorer, as Windows has it - the way back from either of the others, at once: the taskbar as it was, and a desktop the sign-in started closes (instead of Explorer, Explorer then starts in its place). *UltraDesktop beside Explorer*: UltraDesktop starts at every sign-in - and now, if it is not running - and Explorer's taskbar hides itself. *UltraDesktop instead of Explorer* (Windows 11; on Windows 10 the choice is not in the list, and a note under it says why - Windows' Settings and the other Microsoft Store apps would not open without Explorer there - unless the account already runs that way, which it keeps until changed): from the next sign-in UltraDesktop is the whole desktop, with the programs' tray icons and sign out, restart and shut down; Explorer does not start, unless UltraDesktop fails. Not a setting in the file: it is the account's start at sign-in, through `UltraCanvasDesktopShell::ReplaceSystemDesktop` / `RestoreSystemDesktop`, so the choice always shows what is true. See [UltraDesktop on Windows](../UltraDesktop/README.md#on-windows). |

The Apps window's fields - how it shows its groups, *Sub-categories*,
*Recent shows* and *App icons* - are not on this page: see
[Launcher > Display](#launcher--display).

A dropdown is saved when it changes, a text field when it is left or Return
is pressed. The fields go to UltraDesktop's settings file -
`<config dir>/ultraos/desktop.json` (`$XDG_CONFIG_HOME`, else `~/.config`;
`%APPDATA%` on Windows; `~/Library/Application Support` on macOS) - read,
changed and written back, so the sticky notes
UltraDesktop keeps in the same file are not touched. A running UltraDesktop
checks the file once a second and rebuilds its bars when one of these fields
changed. The file is read and written by UltraDesktop's own settings code
(`Apps/UltraDesktop/ui/UltraDesktopSettings.*`, compiled into UOS-Settings
too), so the two programs agree on it.

### Desktop > Info bar

A tick box for each icon of the desktop's info panel, the icons at the foot
of its right bar: Email, Chat (shown where ChatCube is installed), Notifications,
Internet / LAN,
VPN, Bluetooth, Wi-Fi, USB, Keyboard, Webcam, Microphone, Loudspeaker,
Battery, Task Manager and the tray icons of other programs (which of those
have a place of their own on the bar is chosen on the desktop, behind the
info panel's *Other* button). Unticked, the
icon leaves the bar within a second (`hiddenInfoItems` in `desktop.json`);
what it watches keeps running. The desktop opens this page from *Info bar
icons...* on the info panel's right-click menu, which also offers *Hide this
icon* for the icon under the pointer.

`UOS-Settings --page <page>` opens the window on a page - `desktop/info-bar`
here - and a running UOS-Settings shows the page when it is started so.

### Handling > Taskbar

**App icons**: which running applications the desktop's taskbars show, and in
which order.

- **Apps shown** (`appsShown`): *All apps* (the default) on every taskbar, or
  *Only apps on the same screen* - with more than one taskbar, each shows the
  applications whose windows are on its screen.
- **App order** (`appOrder`): *Automatic* (the default) - the application
  used last comes first - or *Manual* - the order the icons are dragged into.
- **Placing rule**, for *Automatic*: where the one used last goes. **Vertical
  bar** (`appOrderVertical`): *Last on top* (the default) or *Last on
  bottom*. **Horizontal bar** (`appOrderHorizontal`): *Last on the right*
  (the default) or *Last on the left*.

`UOS-Settings --page handling/taskbar` opens it.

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

### Launcher > Display

How the launcher - the desktop's Apps window, which lists every installed
application - shows them. In `desktop.json` like the Desktop page's fields;
a running desktop takes a change over within a second, an open Apps window
included.

| Field | What it does |
|---|---|
| **Apps window** | The groups as *Group boxes* (the default), *Cards* or *Tree and list* (`appsDisplay`: `groups`, `cards`, `tree`). The switch at the Apps window's top left sets the same. |
| **Sub-categories** | Above how many applications a category is split into its kinds - Web browsers, Painting, Board games - or *Never* (`appsSplitAbove`, 8 by default). |
| **Recent shows** | How many of the applications started last *Recently used apps* shows (`recentAppsShown`, 8 by default). |
| **App icons** | *On a background plate*, a tick box: ticked, each application's icon stands on a light rounded square - white in the light look; unticked, the default, the icon stands alone (`appsIconPlate`). The icons are in the same places either way. |

The first three were on the Desktop page before this one existed.
`UOS-Settings --page launcher/display` opens the window here.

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

### File dialogs > Last used folder

Where the framework's file dialog (`UltraCanvasFileDialog`) opens when the
application does not name a folder itself - UltraMail's *Attach file*, for
one.

| Control | What it does |
|---|---|
| **Applications use: One common folder** | Every application shares one last used folder: whichever used a file dialog last, the next opens there. |
| **Applications use: Their own folders** | Each application decides, in the table below. |
| Table: **Application** | The applications that use the framework's file dialog (`KnownFileDialogApplications()`), plus any other that has opened one. |
| Table: **Opens in** | The folder that application's next file dialog opens in. |
| Table: **Global \| Individual** | Global: the application shares the common folder. Individual: it keeps its own, starting from the common one until it has used a folder of its own. Only active under *Their own folders*. |

The table has a header and scrolls vertically when there are more
applications than fit.

### Appearance > Look

The look every UltraCanvas application takes, over what the computer says:

| Row | Choices |
|---|---|
| **Look** | *System*, *Light*, *Dark* |
| **Accent** | *System*, eight named colours, or *Other...* with a `#rrggbb` field |
| **Font** | *System* or an installed family, each shown in itself; beside it the size, *System* or 8 to 24 pt |
| **Text scale** | 100 % to 200 %, over the computer's own text scale |
| **Contrast** | *System*, *High*, *Normal* |
| **Light text** | *Firm* (light text on a dark ground drawn a little stronger, the default) or *Plain* |

*System* follows the computer - Windows' and macOS' light or dark mode and
accent, the desktop's theme and fonts on Linux; a choice here comes before
it for every application. Under the rows a preview strip - a label, a
button, a field and a dropdown on the panel colour - is styled from the
theme the choices give, so the page shows the result. Every change is
written at once to `Appearance.conf` in the settings folder below, through
`UltraCanvas::AppearanceSettings` (`UltraCanvasAppearanceSettings.h`; the
file and the watcher are *The setting* in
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
```

### Appearance > Emoji

How every application draws emoji - in a mail's subject, a chat message, a
file name. ULTRA OS brings two emoji fonts of its own (`media/emoji/`), so
emoji show on every computer, whatever fonts it has.

| Choice | What the applications draw |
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

### Notifications > Registrations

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

### Devices > Trusted certificates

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
| `ui/UOSSettingsWindow.*` | The window: page tree, the Desktop page, the Last used folder and Trusted certificates tables |
| `../UltraDesktop/ui/UltraDesktopSettings.cpp`, `UltraDesktopWidgetFeeds.cpp` | Compiled in from UltraDesktop: the desktop's settings file and the Finnhub key's vault, and the place search (through UltraNet where the build has it) |
| `UOS-Settings.desktop` | The freedesktop entry |
| `media/appicon/UOS-Settings.{svg,png}` | The application icon |

# UltraCanvasHostAppearance

<!-- doc-check: UltraCanvasApplication* app; -->

**What the desktop looks like, read from the host.** A desktop is light or
dark, has an accent colour, an interface font at a size, a monospace font,
a text scale, and may ask for high contrast or less motion. `HostAppearance`
is that value; `UltraCanvasApplication::GetHostAppearance()` reads it from
the platform once, keeps it, and reads it again when the host says it
changed, so an application that asks hears about a switch to dark while it
runs. It is phase T1 of
[`UltraCanvasHostThemeProposal.md`](UltraCanvasHostThemeProposal.md): the
reading, with T2 the Linux, BSD and WebAssembly backends; T3 builds the
theme from it (`UltraCanvasTheme::FromHost`, the application's theme
policy - [`UltraCanvasTheme.md`](UltraCanvasTheme.md)). The system fonts
come from it too.

- Header: `UltraCanvas/include/UltraCanvasHostAppearance.h` (header-only, pure)
- The settings file: `UltraCanvas/include/UltraCanvasAppearanceSettings.h` (`Appearance.conf`, applied over the host on every read)
- Application: `GetHostAppearance`, `RefreshHostAppearance`, `ScheduleHostAppearanceRefresh`, `AddHostAppearanceHandler` / `RemoveHostAppearanceHandler` (`UltraCanvasApplication.h`)
- Platform code: `OS/MSWindows/UltraCanvasWindowsHostAppearance.cpp`, `OS/MacOS/UltraCanvasMacOSHostAppearance.mm`, `OS/Linux/UltraCanvasLinuxHostAppearance.cpp` with `UltraCanvasLinuxHostAppearanceWatch.cpp` (X11 and Wayland, the BSDs with them), `OS/WASM/UltraCanvasWASMApplication.cpp`; `OS/Android/UltraCanvasAndroidApplication.cpp`; `OS/iOS/UltraCanvasiOSApplication.mm`
- Tests: `Tests/HostAppearanceTest.cpp` (target `HostAppearanceTest`, no display), `Tests/LinuxHostAppearanceTest.cpp` (`LinuxHostAppearanceTest`, the Linux detector against a made-up config home, no display, no session)

## Contents

- [The value](#the-value)
- [Reading it](#reading-it)
- [Hearing a change](#hearing-a-change)
- [What each platform reads](#what-each-platform-reads)
- [The override](#the-override)
- [The pure half](#the-pure-half)
- [Related](#related)

## The value

```cpp
const HostAppearance& host = app->GetHostAppearance();
bool dark = host.dark;                         // the desktop prefers a dark look
bool contrast = host.highContrast;             // Windows High Contrast, macOS Increase Contrast
bool calm = host.reduceMotion;                 // the animation preference
bool firm = host.firmLightText;                // light text drawn firmer on a dark ground: true unless the file or the override says plain
std::optional<Color> accent = host.accent;     // the desktop's accent, when it has one
FontStyle ui = host.uiFont;                    // Segoe UI 9, Helvetica Neue 13, Ubuntu 12 ...
FontStyle mono = host.monoFont;                // Consolas, Menlo, Ubuntu Mono ...
double scale = host.textScale;                 // Windows "Text size": 1.0 to 2.25
bool overlay = host.overlayScrollbars;         // the desktop hides scrollbars that are not in use
ScrollbarWidth bars = host.scrollbarWidth;     // Slim, Normal, Wide: Appearance.conf or the override, never the host
ScrollbarShow shown = host.scrollbarShow;      // Shown, WhilePointing, AsDesktop (overlayScrollbars)
CornerStyle corners = host.corners;            // Square, Soft, Round
std::string source = host.source;              // "windows-registry", "macos-appkit", "default", "+override"
```

Font sizes are in points, as the text engine takes them; the text scale is
a factor over them that the theme (T3) will apply. `source` names where
the value came from, for the start-up report (`UltraCanvas: host
appearance dark, accent #0078d4, font Segoe UI 9, mono Consolas 9, from
windows-registry` in the debug log).

`GetSystemFontStyle()` and `GetDefaultMonospacedFontStyle()` are `uiFont`
and `monoFont`, unless `SetSystemFontStyle` / `SetDefaultMonospacedFontStyle`
pinned them ([`UltraCanvasSystemFont.md`](UltraCanvasSystemFont.md)); a pin
outlives a host change.

## Reading it

The first `GetHostAppearance()` asks the platform (`DetectHostAppearanceNative`)
and applies the override; later calls return the kept value. It is read on
the UI thread. `RefreshHostAppearance()` reads it again now and, when the
value differs, runs the handlers. The platforms call
`ScheduleHostAppearanceRefresh()` from their change events, from any
thread: it posts one refresh to the UI thread per burst of events, so the
several `WM_SETTINGCHANGE` a switch to dark sends become one read, and the
handlers run once.

```cpp
app->RefreshHostAppearance();            // read the host again now; handlers when it changed
app->ScheduleHostAppearanceRefresh();    // the same, posted to the UI thread, bursts coalesced
```

## Hearing a change

```cpp
int handler = app->AddHostAppearanceHandler([](const HostAppearance& host) {
    // re-style a hand-painted panel, pick a dark or light image, ...
    (void)host.dark;
});
app->RemoveHostAppearanceHandler(handler);
```

A handler runs on the UI thread after the value changed, with the new
value - after the theme policy has applied the change
([`UltraCanvasTheme.md`](UltraCanvasTheme.md), *The policy*): under the
default `FollowHost` the theme is `FromHost(host)` again, so an element
that follows the theme has re-styled by the time the handler runs, and a
hand-painted panel reads the new roles from `UltraCanvasTheme::Current()`.

## What each platform reads

| Platform | Dark, contrast, motion | Accent | Fonts and scale | Change event |
|---|---|---|---|---|
| Windows | `HKCU\...\Themes\Personalize\AppsUseLightTheme` (0 is dark; missing is light); `SPI_GETHIGHCONTRAST`; `SPI_GETCLIENTAREAANIMATION` off is "reduce" | `HKCU\...\Explorer\Accent\AccentColorMenu` (the colour Settings shows), else `DwmGetColorizationColor` | the message font and Consolas ([`UltraCanvasSystemFont.md`](UltraCanvasSystemFont.md)); `HKCU\Software\Microsoft\Accessibility\TextScaleFactor` (100 to 225) | `WM_SETTINGCHANGE`, `WM_THEMECHANGED`, `WM_DWMCOLORIZATIONCOLORCHANGED` in the window procedure, every top-level window getting the broadcast and the application reading once |
| macOS | `NSApp.effectiveAppearance` best match of Aqua / DarkAqua (10.14); `NSWorkspace` `accessibilityDisplayShouldIncreaseContrast`, `...ShouldReduceMotion` | `NSColor.controlAccentColor` in sRGB (10.14) | the system font and the system monospace; scale 1.0, macOS scales the display | KVO on `effectiveAppearance`, `NSSystemColorsDidChangeNotification`, `NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification`, installed once `NSApp` exists |
| Linux, BSD (X11 and Wayland) | the portal's `org.freedesktop.appearance color-scheme` over the session bus first (every modern desktop answers it); then GSettings `color-scheme` (`prefer-dark`) and `gtk-theme`, the XSETTINGS manager's `Net/ThemeName` (X11), `settings.ini`'s `gtk-application-prefer-dark-theme` and `gtk-theme-name`, `kdeglobals`' `ColorScheme` and `[Colors:Window] BackgroundNormal` (dark under half luminance) - the KDE file first in a KDE session; high contrast from GSettings `org.gnome.desktop.a11y.interface high-contrast` or a theme named HighContrast; motion from GSettings `enable-animations`, XSETTINGS `Gtk/EnableAnimations` or `kdeglobals`' `AnimationDurationFactor` | GSettings `accent-color` (GNOME 47's names) or `kdeglobals`' `AccentColor` | the font detectors ([`UltraCanvasSystemFont.md`](UltraCanvasSystemFont.md)); GSettings `text-scaling-factor` | `PropertyNotify` on the XSETTINGS manager's window (X11); `UltraCanvasFolderWatcher` on `~/.config`, `~/.config/dconf` (GSettings' database, the portal on GNOME), `gtk-4.0/` and `gtk-3.0/` |
| WebAssembly | `prefers-color-scheme: dark`, `prefers-contrast: more`, `prefers-reduced-motion: reduce` | none | the bundled fonts | the media queries' `change` events |
| Android | the configuration's night mode; contrast and motion are not read | none | Roboto 12 (the 16 sp of Android's own texts) and Droid Sans Mono 12; `Configuration.fontScale` (Settings, Display, Font size) | `APP_CMD_CONFIG_CHANGED`, where the manifest's `configChanges` names `uiMode` and `fontScale` - otherwise Android starts the activity anew |
| iOS | `UITraitCollection` `userInterfaceStyle`, `accessibilityContrast` or Darken Colors, Reduce Motion | the app's tint colour | the bundled Ubuntu 12 and Ubuntu Mono 12; Dynamic Type: the body font's size over its 17 pt default | the root view's trait changes |
| Everywhere | The `default`: light, no accent, the bundled Ubuntu 12 and Ubuntu Mono 12, when nothing answers | | | |

Whether the desktop hides scrollbars that are not in use
(`overlayScrollbars`) is read on three of them: GSettings
`org.gnome.desktop.interface overlay-scrolling` on Linux,
`NSScroller.preferredScrollerStyle` on macOS (and its change notification),
`HKCU\Control Panel\Accessibility\DynamicScrollbars` on Windows. It counts
only where the person chose `scrollbarshow=system`; the default is to show
them always.

## The override

`ULTRACANVAS_HOST_APPEARANCE` is applied over what the host said, on every
read - for a dark, light or 14 pt run of an application on any desktop,
and for CI screenshots. Comma-separated, every part optional, in any order;
a part it does not understand is ignored; the source gains `+override`.

```
ULTRACANVAS_HOST_APPEARANCE="dark,font=Noto Sans 14,mono=Fira Code 13,accent=#e95420,scale=1.25,contrast=high,motion=reduce"
```

| Part | Meaning |
|---|---|
| `dark`, `light`, `look=dark`, `look=light` | the look |
| `contrast=high`, `contrast=normal`, `high-contrast` | high contrast |
| `motion=reduce`, `motion=full`, `reduce-motion` | reduced motion |
| `accent=#rrggbb`, `accent=none` | the accent, or none |
| `font=<family> <points>`, `mono=<family> <points>` | the fonts, in the GTK form (`Noto Sans Bold 10.5`: style words dropped) |
| `scale=<factor>` | the text scale, 0.5 to 4 |
| `lighttext=firm`, `lighttext=plain` | light text drawn firmer on a dark ground, or every text once |
| `scrollbar=slim`, `scrollbar=normal`, `scrollbar=wide` | the scrollbars, 6, 8 or 12 px |
| `scrollbarshow=always`, `scrollbarshow=pointing`, `scrollbarshow=system` | always, while the pointer is over the view, or as the desktop does |
| `corners=square`, `corners=soft`, `corners=round` | the corners; the scrollbars' ends follow them |

The portal and GSettings are asked only inside a desktop session
(`XDG_CURRENT_DESKTOP` or `DESKTOP_SESSION` set): with no desktop running -
a bare window manager, an SSH session, a test under Xvfb - the portal is not
there and the schemas answer only their compiled defaults, which nobody
chose, so only XSETTINGS and the files are read. The source then says where
the look came from: `linux:portal`, `linux:gsettings`, `linux:xsettings`,
`linux:gtk-settings-ini`, `linux:kdeglobals`, or `linux:default`.

## The settings file over the host

`Appearance.conf` in the UltraCanvas settings folder is a person's choice
over the desktop for every UltraCanvas application at once - the look, the
accent, the font and its size, the text scale, the contrast, each `system`
when the host decides, and `lighttext` (`firm` or `plain`), which no host
has a word for: the application hands it to the render context
(`RenderContextCairo::SetLightTextBoost`) when it changes and redraws its
windows, unless `ULTRACANVAS_LIGHT_TEXT_BOOST` set the strength for the run. `AppearanceSettings::Load().ApplyTo(host)`
(`UltraCanvasAppearanceSettings.h`) is applied over what the platform said
on every read, before the override above, so the order is the host, then
the file, then `ULTRACANVAS_HOST_APPEARANCE`; the source gains `+settings`
(`linux:gsettings+settings`, `default+settings+override`). The application
watches the folder (`UltraCanvasSettingsWatcher`, *The setting* in
[`UltraCanvasTheme.md`](UltraCanvasTheme.md)), so a save on UOS-Settings'
Look page is a change of the host to a running application: the handlers
above run and the theme follows. On ULTRA OS, where no host sits above the
desktop, the file is the host.

```cpp
HostAppearance host = DefaultHostAppearance();
AppearanceSettings settings = AppearanceSettings::Parse("look=dark\nscale=1.25\n");
bool applied = settings.ApplyTo(host);                 // dark, scale 1.25, source "default+settings"
```

### One application's own file

`Appearance.<App>.conf` beside it holds the same choices for one application
alone - in practice its `look` (`UltraCanvasApplication::SetAppLook`, the
control of [`UltraCanvasAppLookChoice.md`](UltraCanvasAppLookChoice.md)).
The application applies it after `Appearance.conf` and before the override,
so the order is the host, `Appearance.conf`, `Appearance.<App>.conf`,
`ULTRACANVAS_HOST_APPEARANCE`; the source gains `+app`
(`linux:gsettings+app`, `default+settings+app+override`). `<App>` is the name
given to `Initialize`; a path (`argv[0]`) counts by its last part, without
`.exe`. The file is watched like `Appearance.conf`.

```cpp
HostAppearance host = DefaultHostAppearance();
AppearanceSettings own = AppearanceSettings::LoadFor("UltraMail");   // Appearance.UltraMail.conf, or the defaults
own.look = "dark";
bool applied = own.ApplyTo(host, "+app");                            // dark, source "default+app"
std::string name = AppearanceSettings::FileNameFor("UltraMail");     // "Appearance.UltraMail.conf"
```

## The pure half

The header holds what a test can hold without a desktop: the value, the
default, the conversions of the raw values the Windows backend fetches,
the Linux readers and their composer, the colour-as-text helpers, the
override and the report line.

```cpp
HostAppearance host = DefaultHostAppearance();                                // light, no accent, Ubuntu 12, Ubuntu Mono 12
bool applied = ApplyHostAppearanceOverride(host, "dark,font=Noto Sans 14");   // true; host.dark, host.uiFont Noto Sans 14
std::string line = HostAppearanceReport(host);                                // "dark, no accent, font Noto Sans 14, mono Ubuntu Mono 12, from default+override"
Color accent;
bool ok = ColorFromHex("#0078d4", accent);                                   // true
std::string hex = HexOfColor(accent);                                         // "#0078d4"
bool dark = HostAppearanceWindows::DarkFromAppsUseLightTheme(0);              // true
Color menu = HostAppearanceWindows::AccentFromAbgr(0xFFD47800u);              // #0078d4: the registry's 0xAABBGGRR
Color dwm = HostAppearanceWindows::AccentFromArgb(0xC40078D4u);               // #0078d4: DWM's 0xAARRGGBB
double factor = HostAppearanceWindows::TextScaleFromPercent(125);             // 1.25; outside 100-225 gives 1.0
```

The Linux readers, in `HostAppearanceLinux`: `DecodeXSettings` reads the
manager's property as the XSETTINGS specification lays it out, in either
byte order; `DarkFromThemeName`, `DarkFromColorScheme` and
`DarkFromPortalColorScheme` are the three ways a desktop says dark;
`ParseKdeColor` and `IsDarkColor` read `kdeglobals`' colours;
`AccentFromGnomeName` knows GNOME 47's nine names. `Sources` holds what
the platform fetched, each part absent when its source is not there, and
`HostAppearanceFromSources` composes them with the precedence above.

```cpp
HostAppearanceLinux::XSettingsMap settings;
std::vector<uint8_t> property;                                                // the _XSETTINGS_SETTINGS bytes
bool decoded = HostAppearanceLinux::DecodeXSettings(property.data(), property.size(), settings);
bool darkName = HostAppearanceLinux::DarkFromThemeName("Adwaita-dark");       // true
std::optional<bool> scheme = HostAppearanceLinux::DarkFromColorScheme("prefer-dark");   // true; "default" gives nothing
Color window;
bool kde = HostAppearanceLinux::ParseKdeColor("35,38,41", window);            // true
bool darkWindow = HostAppearanceLinux::IsDarkColor(window);                   // true
std::optional<Color> accent = HostAppearanceLinux::AccentFromGnomeName("blue");   // #3584e4
HostAppearanceLinux::Sources sources;
sources.gsColorScheme = "prefer-dark";
HostAppearance composed = HostAppearanceLinux::HostAppearanceFromSources(sources);   // dark, from "gsettings"
```

## Related

- [`UltraCanvasHostThemeProposal.md`](UltraCanvasHostThemeProposal.md) - the whole: the theme from the host (T3), every element following (T4), the setting and UOS-Settings (T5)
- [`UltraCanvasSystemFont.md`](UltraCanvasSystemFont.md) - the font detectors the value's fonts come from, and the pins
- [`UltraCanvasTheme.md`](UltraCanvasTheme.md) - the colour roles a handler sets today

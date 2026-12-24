# UltraDesktop

The ULTRA OS desktop: one screen-sized window at the bottom of the stack
holding the wallpaper, the taskbar with the running applications on the left
(or the top or bottom edge), and the right bar with the desktop organiser and
the info panel. Every control on the bars is an UltraCanvas element and
everything they show or do goes through the
[`UltraCanvasDesktopShell`](../../Docs/UltraCanvas/UltraCanvasDesktopShell.md)
module.

User manual: [`Docs/UltraDesktop/Manual.md`](../../Docs/UltraDesktop/Manual.md).
Reference: [`Docs/UltraDesktop/README.md`](../../Docs/UltraDesktop/README.md).
Changelog and version: [`Docs/UltraDesktop/CHANGELOG.md`](../../Docs/UltraDesktop/CHANGELOG.md).

## Layout

| Path | What is in it |
|---|---|
| `ui/UltraDesktopSettings.*` | No UI: the settings (the layout - `bars`, `dock` or `panel`, with the names and pictures UOS-Settings offers them by - taskbar edge, wallpaper, RAM disc, file manager, virtual desktops, the sticky notes, the Sticker board, the widgets, the pinned applications) as JSON in `~/.config/ultraos/desktop.json`, through `UltraCanvasJSON`; the stocks widget's Finnhub key in an `UltraVault::DeviceKeyVault` in `Widgets/` beside it (`LoadStocksKey`, `SaveStocksKey`, also used by UOS-Settings, which compiles this file in) |
| `ui/UltraDesktopWindow.*` | The desktop window in its three layouts (`BuildBarsLayout`, `BuildDockLayout`, `BuildPanelLayout`, put together from the same groups): the bars (`UltraCanvasToolbar` groups joined by `UltraCanvasWaveSeparator`), the clock (`UltraCanvasGaugeDiagramElement` in `AnalogClock` mode over a date label), the wallpaper (`UltraCanvasImageElement`), the running-apps list fed by the shell monitor, the pinned applications, the info panel fed by the device poll thread (the loudspeaker's volume every fifth poll) and the notices, the window, pin, tray and settings menus (lock, sign out, restart, shut down), the clipboard history's recorder and `Super+V`, the screenshot button and `Super+Shift+S` (UltraSnip; the plain whole-screen capture as the fallback), the Super tap and `Super+L`, the notification toasts (`UltraCanvasNotificationToastHost`, top right beside the right bar), the tray icons where the desktop hosts the notification area, and on Windows as the shell a wallpaper window for each other monitor |
| `ui/UltraDesktopPopupPanel.*` | What the small panels beside the bars share: an undecorated window placed by its top-right corner, closed on blur and Escape - not on blur while a dialog of the panel's own is up (`HoldOpen`; `Warn` is that dialog for something that failed); the clock and volume panels derive from it |
| `ui/UltraDesktopClockPanel.*` | The clock panel: the gauge element's analog and digital clocks, today in words, the month on `UltraCanvasCalendarView` with today marked; also the date and time words the bar shows |
| `ui/UltraDesktopVolumePanel.*` | The volume panel: the output's name, an `UltraCanvasSlider` for the volume (written a moment after the hand stops) and an `UltraCanvasSwitch` for the mute, through `UltraCanvasDesktopShell::ReadAudioOutput` and the setters |
| `ui/UltraDesktopIdleWatch.h` | No UI and no system call: what the desktop does while nobody is at the computer - `IdleWatch::Update` takes each reading of the idle time and answers `Dim`, `Restore` or `Suspend` (dimmed once the dimming time is reached and lit again when the person is back; suspended once per stretch of idleness; neither while a program keeps the screen on), `IdleDimmedBrightness`, `SanitizeIdleMinutes`, and the times UOS-Settings offers. `UltraDesktopWindow::WatchIdle` reads the idle time and the inhibitors, sets the backlight and asks for the suspend through `UltraCanvasSystemPower`, where `StartIdleWatch` found that no other power manager does |
| `ui/UltraDesktopBatteryWatch.h` | No UI: when the desktop warns that the battery runs low - `BatteryWatch::Update` takes each reading and answers with the warning to show (`Low` at the first level, `Critical` at the second; once in a discharge, re-armed by charging or three percent above the level), `SanitizeBatteryLevels`, and the levels UOS-Settings offers. `UltraDesktopWindow::WatchBattery` shows it as a notification toast (`ShowBatteryWarning`) and takes it away when the battery charges |
| `ui/UltraDesktopTraffic.h` | `TrafficSample`: the network's rates between the last two device polls, which the widget board's system monitor shows |
| `ui/UltraDesktopClipboardPanel.*` | The clipboard quick panel: an undecorated window beside the bar (centred for `Super+V`) with the history's search, list and recording switch, closed on blur, Escape and after a copy |
| `ui/UltraDesktopStickerboard.*` | The free notes over the wallpaper (the note button; the pinboard opens the Sticker board): an `UltraCanvasTextArea` on a coloured card, dragged by its bar, persisted in the settings |
| `ui/UltraDesktopCategoryBoard.*` | The Sticker board: an `UltraCanvasKanbanBoardElement` whose columns are categories (Docs, Work, Home by default), filling a borderless window of its own over the work area (`UltraDesktopWindow::ShowCategoryBoard`, which brings the application that was in front back above it); files dropped on a category become cards in it (`onFilesDropped`), each with a thumbnail made on a worker thread (`cardImageProvider`: the picture, else the host's file-type icon, else the framework's); a bar with an `UltraCanvasDropdown` for the display style, an "Add category" button and a close button; board and style persisted in the settings. The pinboard button shows it |
| `ui/UltraDesktopWidgetFeeds.*` | No UI: what the widgets read and how. The weather (`WeatherReport`, Open-Meteo's forecast and geocoding: `WeatherForecastUrl`, `ParseWeatherReport`, `WeatherSearchUrl`, `ParseWeatherPlaces`, the WMO code's picture and words), a news feed (`ParseNewsFeed`: RSS 0.9x/2.0, RSS 1.0 and Atom through `HTML::Parser` with `cdataAsText`) and a share price (`StockChartUrl`, `ParseStockChart`: Yahoo Finance's chart API, undocumented; `FinnhubQuoteUrl`, `ParseFinnhubQuote`: Finnhub's documented quote API with a key sent as `X-Finnhub-Token`; `StockSourceOrder` - each the other's fallback); `FetchWeather` / `FetchNewsFeed` / `FetchStockQuote` fetch through UltraNet where the build has it (`ULTRADESKTOP_HAVE_NET`) and answer "not available" where it has not. Tested by `Tests/UltraDesktopWidgetFeedsTest.cpp` |
| `ui/UltraDesktopWidgetFeeds.*`, the markets, the Earth and the air | The month's closes with their days (`StockQuote::closes` / `closeDays`, from Yahoo Finance's chart API); the stock indexes the board offers by name (`StockIndexes`, `FindStockIndex`); the commodities with their units (`Commodities`, `CommodityName`, `CommodityUnitWords`); the pictures of the Earth (`EarthViews`, each from its `EarthView::Service`: NASA's GIBS, EUMETSAT's EUMETView or the Japan Meteorological Agency, whose pictures are taken by daylight only; `EarthTimesUrl` and `ParseEarthTimes` for the newest moments, `EarthPictureUrl`; `FetchEarthPicture` steps back over a moment that is listed before its picture is there); the CO2 level (`ParseCo2`: NOAA's daily file, `FetchCo2`; `Co2History`: each year since 1880, kept in the program) |
| `ui/UltraDesktopWidgetHub.*` | The widgets' one cache: the weather of each place, each feed, each symbol, fetched on a worker thread (`UltraDesktopPanelWork::Run`) when missing or older than `refreshMinutes`, a failure kept two minutes before the next try and never in place of a good answer; the bar item, the weather panel and the board listen to it (`AddListener`) and `Tick` (the desktop's timer) drives it; the Finnhub key is read from its vault on a quote's worker thread once per `stocksKeyStamp`, and a new source or key has every price asked for again; a symbol an indexes or a commodities card shows is asked of Yahoo Finance first, whose answer has the past closes; the pictures of the Earth by view (`Earth`) and the CO2 level (`Co2`) are asked for every three hours at most, the weather satellites' pictures every ten minutes at most |
| `ui/UltraDesktopWidgetViews.*` | The weather's pieces both the panel and the board show (`BuildWeatherNow`, `BuildWeatherDays`), the pictures' path (`media/icons/weather/*.svg`), the forecast's day names and the price formats; `UsageGraph`, a graph of loads of 0 to 100: the system monitor's one line with the area under it tinted (the processor), the memory card's three lines; `BuildDayGraph`, one or more lines over the same days on `UltraCanvasEngineLineChart` with three days named under them and a tooltip for each day anywhere over the plot (`BuildIndexGraph`, a stock index's month; the CO2 card's years); `BuildColourScale`, what a map's colours mean |
| `ui/UltraDesktopSystemReading.*` | The system monitor's and the memory card's readings, no UI: `SystemSampler` keeps an `UltraCanvasHardwareInfo` snapshot and re-reads its live values (the processor's `utilizationPercent`, the memory in use and - `MemoryInfo::usage`, as shares through `SharesOfMemory` - what it is used for) and measures the home folder's volume; for a worker thread. Tested by `Tests/UltraDesktopWidgetFeedsTest.cpp` |
| `ui/UltraDesktopWeatherPanel.*` | The weather panel (`UltraDesktopPopupPanel`, a click on the weather beside the clock): the place with **Change** (search, then the matches as buttons), the reading now and seven days, °C / °F on an `UltraCanvasSegmentedControl`, **On the bar** on an `UltraCanvasSwitch`, **Widget board**; what it changes goes back through `WeatherPanelHooks` |
| `ui/UltraDesktopWidgetBoard.*` | The widget board: a borderless window of its own over the work area (`UltraDesktopWindow::ShowWidgetBoard`, as the Sticker board) holding a bar (**Add widget**, **Arrange**, **Refresh**, **Close**) over `UltraCanvasCard`s in a wrapping flex container - until a card is dragged by its surface, after which each sits where it was put (`DesktopWidget::x`/`y`, absolutely positioned) and a grip in its corner sizes it (`width`/`height`, a card given a height scrolling its contents) - weather, news, stocks, stock indexes (values or graphs on an `UltraCanvasSegmentedControl`, `DesktopWidget::display`; ticked on a menu by region), commodities (the same card, with units), the Earth (`FillEarth`: a picture chosen on a menu, decoded once per moment, `DesktopWidget::display`), the CO2 level (`FillCo2`), a clock (`UltraCanvasGaugeDiagramElement` in `AnalogClock` mode), the system monitor (three `CircularRing` gauges, a `UsageGraph`, built once and given new values every three seconds), the memory (a `UsageGraph` with a line each for applications, the system and the cache, and a row for each that is its legend and gives its amount and share; updated the same way) and air quality; each card is rebuilt only when what it shows changed, and the cards are put back on the board only when their order changed, edited in place (feed or symbols) and saved through `WidgetBoardHooks`; the board's cards are `WidgetSettings::board` |
| `ui/UltraDesktopWifiPanel.*` | The Wi-Fi panel (`UltraDesktopPopupPanel`): the radio on an `UltraCanvasSwitch`, the networks as rows with Connect / Disconnect / Forget and the signal as a bar under the first of them (`AddButtonOverSignal`), the password field (`CreatePasswordInput`) under the row of a new secured network, a failure in a warning dialog (`UltraDesktopPopupPanel::Warn`), Scan; every `UltraCanvasWireless` call on a worker thread |
| `ui/UltraDesktopBluetoothPanel.*` | The Bluetooth panel: the radio, the paired devices with Connect / Disconnect / Remove and - where the backend reports a strength (`rssiDbm`) - the signal bar under the first of them (`AddButtonOverSignal`), Add device (a minute's discovery) and the found devices with Pair; the same worker-thread arrangement, rows (`MakePanelRow`) and warning dialog (`UltraDesktopPopupPanel::Warn`) as the Wi-Fi panel; the row of the device a change runs for says what is being done (`acting_`) |
| `ui/UltraDesktopTrayPanel.*` | The panel behind the info bar's "Other" button (`UltraDesktopPopupPanel`): a row for each of the other programs' tray icons - a click, a right click, and an `UltraCanvasSwitch` *On the bar* (`DesktopSettings::trayOnBar`); what the icons are and do comes through `TrayPanelHooks` |
| `ui/UltraDesktopPanelRow.*` | What the Wi-Fi and Bluetooth panels build from: `MakePanelRow` (a name with the row's buttons, and under both a full-width line for signal / kind / state), `MakeRoomForSignal` / `AddButtonOverSignal` (a signal's strength as a 4 px bar of five sections under a button of the row, `SignalSections`) and `MakePanelMessage` / `SetPanelMessage` (the status line at the foot, two lines to five as its text needs) |
| `ui/UltraDesktopDevicePanel.*` | The USB, keyboard, webcam, microphone and battery panels: one class that shows entries read on a worker thread by a function the window hands it (`UltraDesktopWindow::OpenDevicePanel`), an entry's own button run off the UI thread (the USB drives' *Safely remove*, `UltraCanvasRemovableDrives`) with its failure in a warning dialog (`Warn`), rows with a button and the status line from `UltraDesktopPanelRow`, and buttons on to Device Explorer or the Task Manager |
| `ui/UltraDesktopPanelWork.h` | `UltraDesktopPanelWork::Run`: a call on a thread of its own, its answer handed to the UI thread with `PostToUIThread` unless the panel has gone meanwhile |
| `ui/UltraDesktopAppStarter.*` | The Apps window: the applications from `UltraCanvasDesktopShell::ListApplications`, read on a worker thread after the window is open (and ahead of time by `Preload`), shown as one card per category (an `UltraCanvasContainer`: a coloured bar, the category's name over its count, then the tiles - an `UltraCanvasButton` with `ButtonStyle::wrap`, over the plate its icon stands on where `appsIconPlate` asks for one, every tile in one grid of columns) or, by the `UltraCanvasSegmentedControl` at its top left (Group boxes, Cards, Tree), as group boxes (`UltraCanvasGroupBox` in the `Header` style: Pinned beside Recent, the ULTRA OS app suite, the categories in pairs) or as an `UltraCanvasTreeView` of the groups beside an `UltraCanvasListView` of the chosen one's applications; the window opens centred, a bar's thickness from the screen's edges, and takes the height its cards need (`FitWindow`); the categories' icons, for the *Move to* menu, in `media/icons/appstarter/`; a filter box; a right click pins to the taskbar or moves to another category (*Move to*), and a window event filter drags a tile onto another category's card through the desktop's hooks |
| `ui/UltraDesktopAppCatalogue.*` | About 2,400 well-known Windows, macOS and Linux applications by name (whole words; `=` for the whole name only) with the freedesktop categories each belongs to, for the entries that declare none; and macOS' `LSApplicationCategoryType` values as freedesktop categories |
| `ui/UltraDesktopAppCategories.*` | Where an application goes: the main category and sub-category from its freedesktop `Categories=`, or for a Windows shortcut from its name, program and Start-menu folder; `GroupApplications` builds Recent, splits a category above the threshold, makes a big Start-menu folder a category of its own (`AppFolderOf`) and applies the moves the person made. No UI, tested by `Tests/UltraDesktopAppCategoriesTest.cpp` |
| `ui/UltraDesktopWindowPreviews.*` | The pictures of an application's windows beside its taskbar button (a strip of tiles: icon, title, picture, close mark): live compositor thumbnails where the platform draws them (`UltraCanvasDesktopShell::ShowWindowThumbnail`, Windows' DWM, minimized windows included), else captures on a worker thread (`CaptureWindowImage`), a minimized window showing the last one taken |
| `ui/UltraDesktopWindowSwitcher.*` | Alt+Tab's overview of the open windows (`UltraDesktopWindow::SwitchWindows`, from the exclusive `Alt+Tab` / `Alt+Shift+Tab` shortcuts where the desktop owns the session): a borderless window that takes the focus, centred on the monitor, one tile per window - a live compositor thumbnail (`ShowWindowThumbnail`) or a capture on a worker thread, the icon, the title - the most recently used first (`recentWindows_`, kept by `RefreshWindows`); Tab / Shift+Tab / the arrows move, Alt's release, Enter or a click chooses, Escape or the focus going elsewhere cancels |
| `ui/UltraDesktopTasksWindow.*` | The Task Manager: the open windows under a column header (icon, window, state as an icon from `media/icons/desktop/window-*.svg`, display and - with several - virtual desktop in bordered boxes) with Show (`BringWindowOnScreen`), Close and Kill task (`KillWindowProcess`, after a confirmation), and the machine on `UltraCanvasHardwareInfoPanel` |
| `main.cpp` | Bootstrap, one desktop per user (`UltraCanvasSingleInstance`: a second start quits, a newer build takes over from an older one), and the command line: `--edge`, `--settings`, `--windows`, `--apps`, `--devices`, `--screenshot`, `--version`, `--help` |
| `UltraDesktop.desktop` | The freedesktop entry (NoDisplay: the session starts the desktop, not the menu); `make install` places it with the app icon (`media/appicon/UltraDesktop.png` / `.svg`) in the `hicolor` theme |

Bar icons are in `media/icons/desktop/` — monochrome SVGs the toolbar tints
through the icon mask. The organiser's tools (Sticker board, notes, widgets,
clipboard, Snip, UltraToDo) and the pinned UltraFiler are not: they show the
applications' own icons from `media/appicon/` in their colours (`AppIconPath`;
`clipboard-paused.svg` stays a glyph, for the paused history). The settings
button is the other exception: the ULTRA OS
logo in its own colours with the "ULTRA OS" lettering under the emblem,
`ultraos-logo-text-dark.png` (drawn for a dark ground: white "ULTRA", red
"OS") and `ultraos-logo-text-light.png` (for a light ground), each 384 x 234.
The lettering's strokes are drawn heavier than in the full-size logo
(`media/images/UOS_logo_white.png`), because the bar shows it about 5 px
high. The button is larger than the others so that it can be read: the
whole width of a vertical bar (48 px), an item's height on a horizontal one
(62 x 38), the bar's thickness in the panel layout's header (78 x 48). The
emblem alone stays beside them as `ultraos-logo-dark.png` /
`ultraos-logo-light.png` (384 x 200; UOS-Settings shows the light one over
its page tree).

## Data flow

- **Windows.** `UltraCanvasDesktopShellMonitor` sets a flag on its thread
  when a window opens or closes or the active window or desktop changes; the
  250 ms UI timer re-reads `ListWindows()` and updates the running-apps
  group: a toggle per window, pressed for the active one, new windows placed
  next to their application's other windows, gone ones removed. The user's
  drag order is kept for the session.
- **Devices.** A worker thread calls `ReadDeviceActivity()` every two
  seconds and parks the reading; the UI timer turns it into badges: red dots
  for webcam, microphone, Bluetooth on and a link that is down; yellow for
  download, upload, speaker and VPN; pills for the USB count, the battery
  percentage and the keyboard layout; the tooltips carry the words.
- **Notices.** Every five seconds the mail notice is read; a count becomes
  the badge on the mail icon.
- **The loudspeaker.** Every fifth device poll (ten seconds) reads
  `ReadAudioOutput()` on the poll thread; the UI timer puts the volume into
  the speaker icon's tooltip and a red dot on it while muted. The volume
  panel reads it again when it opens and after each change it writes.
- **The clock.** The gauge element redraws its face every second on its own
  timer; the UI timer changes the date label and the tooltip once a minute.
- **Pins.** `settings_.pinnedApps` holds keys (`PinKey`: the program's path,
  or the shortcut / Store id on Windows); `BuildLayout` resolves them against
  `ListApplications()` (cached five minutes) into the pinned group's buttons.
  Pinning saves the settings and rebuilds the bars.
- **Notifications.** An `UltraCanvasNotificationToastHost` connected to the
  UltraMessage bus at start (hosting the broker when the desktop is the
  first program of the session) draws every `system.notification` that
  nothing else draws - on ULTRA OS, where UltraMessage serves
  `org.freedesktop.Notifications`, that is all of them - and answers clicks
  and closes on the bus. Its margins follow the bars when the taskbar
  moves (`PlaceNotifications`). Linked when `UltraMessageCenter` is built
  (`ULTRADESKTOP_HAVE_NOTIFICATIONS`).
- **Settings.** Apply in the settings window writes the file and rebuilds
  the bars in place.

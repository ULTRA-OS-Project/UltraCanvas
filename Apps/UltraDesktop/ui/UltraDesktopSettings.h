// Apps/UltraDesktop/ui/UltraDesktopSettings.h
// What the desktop remembers between sessions: which edge the taskbar sits
// on, the wallpaper, the RAM disc the pinned drive button opens, how many
// virtual desktops the organiser offers, the sticky notes on the
// Stickerboard and the Sticker board's categories. One JSON file, read at
// start-up and written on every change. No UI in here, which is what lets
// the test read and write it.
// Version: 0.50.0 - taskbarShow: the taskbar hides as the dock does (kBarShows, IsBarShow, BarShowLabel)
// Version: 0.49.0 - dock (DockSettings): the dock's size, how far its icons grow under the pointer, their
//                  names, and when it is seen
// Version: 0.48.0 - WidgetSettings::FindPlace, LeastHeight, BoardBottom: where a new card goes among the others
// Version: 0.47.0 - ChooseLayoutIn: a layout put into a settings file without opening the desktop
// Version: 0.46.0 - shortcuts: the key combinations that work from any program (ShortcutActions), and
//                  HoldShortcuts, which lets them go while UOS-Settings waits for a new one
// Version: 0.45.0 - DesktopWidget::period: how far back an Earth card looks
// Version: 0.44.0 - ShippedWallpapers, WallpaperFile: a picture that came with ULTRA OS is kept by its name
// Version: 0.43.0 - IsToDoBoard
// Version: 0.42.0 - ClockSettings: the toolbar clock's design, seconds, 12 or 24 hours, the date and the
//                  name of the day, in place of clockStyle (an older file's is taken over); a clock
//                  card has the framework's designs (GaugeClockDesign), with or without the seconds
// Version: 0.41.0 - widget kind "radio" (DesktopWidget::station, stationName, stationId, country, language,
//                  search, volume)
// Version: 0.40.0 - WidgetSettings::firstBoard, LayOutFirstBoard, UsualHeight, kCardGrid, kCardWidth; a weather card's
//                  own place (DesktopWidget::ownPlace); DesktopWidget::display of a clock
// Version: 0.39.0 - widget kind "currencies" (DesktopWidget::base, amount)
// Version: 0.38.0 - DesktopWidget::display of a news card, and the Earth card's "europe-globe"
// Version: 0.37.0 - wallpaperFit; the live Earth as the background: liveEarth, liveEarthMinutes,
//                  liveEarthHighResolution
// Version: 0.36.0 - widget kinds "commodities", "earth" and "co2"; what a card shows by its kind (DefaultDisplay)
// Version: 0.35.0 - widget kind "indexes": stock indexes as values or as graphs (DesktopWidget::display)
// Version: 0.34.0 - trafficMinutes, trafficIconColors removed with the upload and download icons
// Version: 0.33.0 - appsShown: every running application on every taskbar, or on each its own screen's
// Version: 0.32.0 - appOrder, appOrderVertical, appOrderHorizontal: the running applications ordered
//                  by last use; ScreenBars, screens: each screen's own layout, taskbar and toolbar,
//                  shown or not and on which edge (toolbarEdge, TaskbarEdge::Right)
// Version: 0.31.0 - widget kind "memory": what the memory is used for
// Version: 0.30.0 - widget kind "ultranews": ULTRA OS News, on the first board
// Version: 0.29.0 - toolOrder, toolUses: the organiser's tools ordered by how often they are used
// Version: 0.28.0 - DesktopWidget::x, y, width, height: a widget card moved and sized by hand
// Version: 0.27.0 - the Apps window: hiddenApps, addedApps, appStartOptions
// Version: 0.26.0 - appsCardStyle, appsCardHeadingSize: the cards' look
// Version: 0.25.0 - appsDisplay: cards is the default
// Version: 0.24.0 - trayOnBar: the other programs' tray icons that have a place of their own on the info bar
// Version: 0.23.0 - appsIconPlate: the Apps window's icons on a plate, or (the default) without one
// Version: 0.22.0 - appsDisplay: the Apps window as group boxes (the default), cards or a tree
// Version: 0.21.0 - widget kinds "system" (processor, memory, disk, network) and "air" (air quality
//                  at the weather's place)
// Version: 0.20.1 - InfoItemTitle: an info-bar icon's short name, the title of its menu
// Version: 0.20.0 - widgets: stocksSource, stocksKeyStamp, the Finnhub key in a
//                  device-key vault (LoadStocksKey / SaveStocksKey), kWidgetRefreshChoices
// Version: 0.19.0 - widgets: the weather on the bars and the widget board
// Version: 0.18.0 - appsView is gone: the Apps window has one view
// Version: 0.17.0 - trafficIconColors
// Version: 0.16.0 - trafficMinutes: the span of the traffic panel's graph
// Version: 0.15.0 - layout: the desktop's arrangement ("bars", "dock" or "panel")
// Version: 0.14.0 - theme follows the system look (Appearance.conf); lookMigrated:
//                  the desktop's earlier choice handed to it once
// Version: 0.13.0 - hiddenInfoItems, InfoItems: each icon of the info bar on or off
// Version: 0.14.0 - idleDimMinutes, idleSuspendBatteryMinutes, idleSuspendMainsMinutes: what the
//                  desktop does while nobody is at the computer
// Version: 0.13.0 - batteryLowPercent, batteryCriticalPercent: the two battery warnings
// Version: 0.12.0 - batteryPercent: the battery's percentage badge, on or off
// Version: 0.11.0 - ramDiscPath "ultrafiler" (kRamDiscFromFiler, the default
//                  everywhere): the button asks UltraFiler for its RAM disc
// Version: 0.10.0 - UltraSnip starts with the desktop by default (startupDefaults 2)
// Version: 0.9.0 - UltraNotifications starts with the desktop by default
//                  (startupDefaults: added once to a settings file older
//                  than that, so unticking it afterwards holds)
// Version: 0.8.0 - where files dropped on the wallpaper go (dropFilesOn) and
//                  the desktop icons' places (desktopIcons)
// Version: 0.7.0 - the bars' theme (theme: "dark" or "light")
// Version: 0.6.0 - the Sticker board's card display and hover preview size
// Version: 0.5.0 - StartupProgram::arguments and ::builtIn: UltraClipboard
//                  and UltraNotifications start in the background
//                  (--background), the Sticker board is made ready unseen
// Version: 0.4.0 - the Apps window's view, split threshold, Recent count and
//                  history (appsView, appsSplitAbove, recentAppsShown, recentApps);
//                  the applications dragged to another category (appMoves)
// Version: 0.3.0 - the programs that start with the desktop (startWithDesktop,
//                  StartupPrograms)
// Version: 0.2.0 - the pinned applications (pinnedApps)
// Version: 0.1.1 - no RAM disc by default on Windows
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <map>
#include <string>
#include <vector>

namespace UltraDesktop {

// The screen edge a bar lies on: the taskbar, and the toolbar (the bar with
// the clock, the organiser and the info panel).
enum class TaskbarEdge { Left, Top, Bottom, Right };

const char* TaskbarEdgeName(TaskbarEdge edge);          // "left", "top", "bottom", "right"
bool ParseTaskbarEdge(const std::string& text, TaskbarEdge& out);
inline bool IsVerticalEdge(TaskbarEdge edge) { return edge == TaskbarEdge::Left || edge == TaskbarEdge::Right; }

// The bars on one screen (a monitor): which layout they are in, whether the
// taskbar (ULTRA OS settings, Applications, running and pinned applications)
// and the toolbar (clock, weather, organiser, info panel) show there, and on
// which edge each lies.
//   "bars"  - each on its edge; on the same edge the taskbar is the outer one;
//   "dock"  - the dock at the foot is the taskbar, the strip along the top
//             the toolbar; their edges are fixed;
//   "panel" - one panel with both, on the right when taskbarEdge is Right,
//             else on the left; it shows while either of the two is on.
struct ScreenBars {
    std::string screen;                          // DesktopScreenKey; "" = the main screen
    std::string layout = "bars";                 // DesktopSettings::IsLayout
    bool taskbar = true;
    TaskbarEdge taskbarEdge = TaskbarEdge::Left;
    bool toolbar = true;
    TaskbarEdge toolbarEdge = TaskbarEdge::Right;

    // Nothing but the wallpaper on this screen.
    bool Empty() const { return !taskbar && !toolbar; }
    // Choosing a layout for a screen without bars is asking for its bars.
    void ChooseLayout(const std::string& chosen) {
        if (Empty()) taskbar = toolbar = true;
        layout = chosen;
    }
    bool operator==(const ScreenBars& o) const {
        return screen == o.screen && layout == o.layout && taskbar == o.taskbar && taskbarEdge == o.taskbarEdge &&
               toolbar == o.toolbar && toolbarEdge == o.toolbarEdge;
    }
    bool operator!=(const ScreenBars& o) const { return !(*this == o); }
};

// What a screen's settings are kept by: the monitor's name where the system
// gives one ("HDMI-1", "DISPLAY2"), so they follow it when it is moved, else
// its size and place ("1920x1080+1920+0").
std::string DesktopScreenKey(const std::string& name, int x, int y, int width, int height);

// One note on the Stickerboard, in work-area coordinates.
struct Sticker {
    std::string id;         // stable across sessions; the element id derives from it
    std::string text;
    float x = 40;
    float y = 40;
    float width = 220;
    float height = 160;
    std::string color = "#FFF59D";   // the note's paper, as CSS hex
};

// One card on the widget board. `kind` is "weather", "news", "stocks",
// "indexes" (stock indexes), "commodities" (metals, energy, crops),
// "currencies" (exchange rates, with a converter), "earth"
// (a picture of the Earth from space), "co2" (carbon dioxide in the air),
// "clock", "system" (the system monitor), "memory" (what the memory is used
// for), "air" (air quality at the weather's place), "radio" (internet radio)
// or "ultranews" (ULTRA OS News, the project's own posts from the store's server); a news card reads
// `feed`, a stocks, an indexes and a commodities card show `symbols`, an
// ULTRA OS News card reads `feed` when it names one and
// kUltraNewsUrl when it does not.
struct DesktopWidget {
    std::string id;                    // stable across sessions; the card's element id derives from it
    std::string kind;
    std::string feed;                  // news: the RSS or Atom address; ultranews: another server's, or ""
    std::vector<std::string> symbols;  // stocks: "AAPL", "SAP.DE"; indexes: "^GSPC"; commodities: "GC=F"; currencies: "USD"
    // currencies: the one the others are worth, "EUR", and how much of it (the converter).
    std::string base;
    double amount = 1;
    // Where the card was dragged to on the board, from the board's top-left;
    // negative = not placed by hand: the card follows the others in rows.
    float x = -1;
    float y = -1;
    // The card's size as it was dragged at its corner; 0 = the standard
    // width, and as tall as what it shows.
    float width = 0;
    float height = 0;
    // weather: whether the card has a place of its own rather than the
    // desktop's (WidgetSettings::placeName), and which; placeName is empty
    // until one is chosen.
    bool ownPlace = false;
    std::string placeName;
    double latitude = 0;
    double longitude = 0;
    // radio: the station last played - its stream's address, its name and the
    // directory's id of it ("" for an address typed in) -, which stations the
    // card lists - a country's ("DE"), a language's ("de"), a country's in
    // one language with both, those with `search` in their name, or with none
    // of the three the most popular of all -, and how loud it is, 0 to 1.
    std::string station;
    std::string stationName;
    std::string stationId;
    std::string country;
    std::string language;
    std::string search;
    float volume = 0.7f;
    // indexes, commodities and currencies: "values" (the level and the day's change) or
    // "graphs" (the last month as a line under each); earth: which picture,
    // "sea", "rain", "earth", "americas", "europe" (with Africa),
    // "europe-globe", "europe-closeup", "india", "asia" (with Australia) or
    // "asia-globe"; co2: "history" (every year since 1880) or "recent" (the
    // last years with the seasons); news: "short" (headlines of at most two
    // lines), "full" (the whole headline) or "summary" (with the text under
    // it); clock: the design, one
    // of the framework's (GetGaugeClockDesignId: "classic", "station" ...);
    // "" for every other kind.
    std::string display;
    // clock: whether it shows the seconds.
    bool seconds = true;
    // earth: how far back its slider goes and its movie begins: "day" (the
    // last 24 hours; a week for a picture that comes once a day), "week" or
    // "month".
    std::string period = "week";

    bool IsPlaced() const { return x >= 0 && y >= 0; }
};

// The toolbar's clock, set up in its window (UltraDesktopClockSettings.h).
struct ClockSettings {
    // The framework's design by its id (GetGaugeClockDesignId): "classic",
    // "station", "daynight", "figures" ...
    std::string design = "classic";
    bool seconds = true;
    std::string hours = "region";      // "region" (as it writes a time), "24" or "12"
    // The date under or beside the clock: "none", "short" (28 Dec), "numbers"
    // (28/12) or "year" (28/12/2026), each as the region writes it; and the
    // name of the day over it: "none", "short" (Mo) or "long" (Monday).
    std::string date = "short";
    std::string weekday = "none";

    static bool IsDesign(const std::string& design);
    static bool IsHours(const std::string& hours);
    static bool IsDate(const std::string& date);
    static bool IsWeekday(const std::string& weekday);
    // What the five types a settings file before 0.42.0 names (clockStyle:
    // "analog-date", "analog", "digital-date", "digital", "digital-seconds")
    // are here; the defaults for anything else.
    static ClockSettings FromStyle(const std::string& style);
    bool operator==(const ClockSettings& other) const = default;
};

// The widgets: the weather beside the clock on the bars, and the widget
// board - a page of cards over the work area, shown and hidden like the
// Sticker board. The place is the weather's for both; with no place chosen
// (placeName empty) the bar's item asks for one.
struct WidgetSettings {
    bool weatherOnBar = true;
    std::string placeName;             // "Berlin, Land Berlin, Germany"; "" = none chosen
    double latitude = 0;
    double longitude = 0;
    std::string units = "metric";      // "metric" (°C, km/h) | "imperial" (°F, mph)
    int refreshMinutes = 30;           // 10..240: how often the weather, news and prices are read
    bool boardVisible = false;
    // Where share prices come from: "yahoo" (Yahoo Finance's chart API, no
    // key - unofficial, so it may change or refuse) or "finnhub" (Finnhub's
    // documented quote API, with a free key). Each is tried after the other
    // fails, Finnhub only when a key is stored.
    std::string stocksSource = "yahoo";
    // Raised whenever the key is stored or removed: the key itself is in a
    // vault (SaveStocksKey), not in this file, so this is how a running
    // desktop learns to read it again.
    int stocksKeyStamp = 0;
    std::vector<DesktopWidget> board = DefaultBoard();
    // Nobody has seen the board yet: it is laid out for the screen, and its
    // cards read nothing, until it is first opened (LayOutFirstBoard).
    bool firstBoard = true;

    static bool IsWidgetKind(const std::string& kind);
    static bool IsStocksSource(const std::string& source);
    // Whether a card of `kind` can show `display`, and what it shows at first
    // ("" for a kind that has no choice).
    static bool IsWidgetDisplay(const std::string& kind, const std::string& display);
    static bool IsEarthPeriod(const std::string& period);   // DesktopWidget::period
    // Three capital letters, as every currency's code is, or four, as some
    // cryptocurrencies' are (not that there is one); and the largest amount the
    // converter takes.
    static bool IsCurrencyCode(const std::string& code);
    static constexpr double kMaxAmount = 1e12;
    static std::string DefaultDisplay(const std::string& kind);
    static std::vector<DesktopWidget> DefaultBoard();
    // How tall a card is that shows all of what a new one has in it.
    static float UsualHeight(const std::string& kind);
    // How low a new one may be made to fit between others: a card that holds a
    // list scrolls it; for every other kind it is the usual height.
    static float LeastHeight(const std::string& kind);
    // The grid a card is moved and sized on, which is also the gap between two
    // and the board's padding, and a card's standard width: 21 steps of it.
    static constexpr float kCardGrid = 16;
    static constexpr float kCardWidth = 336;
    // Gives the first board's cards places that fill `width` x `height`, the
    // board below its bar: columns side by side, each card at the foot of the
    // shortest, the news down to the bottom edge. A screen with room left gets
    // stock indexes, commodities and the system monitor too; one with too
    // little scrolls. The board is no first one afterwards.
    void LayOutFirstBoard(float width, float height);
    // Where the lowest card in sight ends on a board `height` tall.
    static float BoardBottom(float height);
    // A card's place on the board, from its top left.
    struct CardRect {
        float x = 0, y = 0, width = 0, height = 0;
    };
    // Where a new card goes among the `taken` places of a board `width` x
    // `height`: the first free one from the top left, row by row, for a card
    // `usual` tall. When that is not in sight, the tallest free place that is,
    // of at least `least`; without one of those either, the first after all -
    // on a full board under the others.
    static CardRect FindPlace(const std::vector<CardRect>& taken, float cardWidth, float usual, float least,
                              float width, float height);
    bool HasPlace() const { return !placeName.empty(); }
    DesktopWidget* FindWidget(const std::string& id);
    // Adds a card of `kind` at the end with a new id, and returns it.
    DesktopWidget& AddWidget(const std::string& kind);
    void RemoveWidget(const std::string& id);
};

// How often the widgets may read their sources again, in minutes: the
// choices UOS-Settings offers (the file takes any value from 10 to 240).
inline constexpr int kWidgetRefreshChoices[] = {10, 15, 30, 60, 120, 240};

// How often the live Earth behind the desktop looks for a new picture, in
// minutes: the choices the desktop's menu and UOS-Settings offer.
inline constexpr int kLiveEarthMinutes[] = {10, 30, 60, 180, 360, 1440};
// One of them in words, translated: "Every 3 hours"; any other number: "Every
// 45 minutes".
std::string LiveEarthEveryWords(int minutes);

// The Finnhub key for the stocks widget, kept encrypted in a device-key
// vault (UltraVault::DeviceKeyVault) in "Widgets" beside the settings file,
// never in the file itself. Both are slow (the vault derives its key with
// Argon2id): call them off the UI thread. LoadStocksKey answers true with an
// empty key when none is stored; SaveStocksKey with "" removes it.
bool LoadStocksKey(std::string& key, std::string* error = nullptr);
bool SaveStocksKey(const std::string& key, std::string* error = nullptr);

// The Sticker board: files and notes sorted into categories on a Kanban
// board over the wallpaper. The board itself is kept as the Kanban
// element's own JSON document, so this file needs no UI to read it.
struct CategoryBoardSettings {
    bool visible = false;
    std::string design = "stickynotes";   // stickynotes | poster | schematic | dark
    // How a card shows its file: "text" (the name only), "thumbnail" (the
    // picture with the name centred under it) or "row" (a small picture
    // and the name beside it).
    std::string display = "thumbnail";
    // The larger preview once the pointer rests on a card:
    // "small", "medium" or "large".
    std::string hoverPreview = "medium";
    float x = 320;
    float y = 60;
    float width = 780;
    float height = 460;
    std::string board;      // KanbanDataSource::ToJSON; "" = the default categories
};

// A program the desktop can start with itself, in the background: one that
// keeps working while nobody looks at it (messages arrive, mail is counted).
struct StartupProgram {
    const char* program;        // LaunchProgram's name: "ChatCube"; the key in startWithDesktop
    const char* appId;          // its single-instance id: running already, it is left alone
    const char* label;          // what the settings show
    const char* name;           // the menu's entry: "ChatCube", "Sticker board"
    const char* arguments;      // how it starts unseen: "--minimized", "--background"
    bool builtIn;               // part of the desktop itself (the Sticker board), not a program
};
// StartupProgram::label and ::name in the person's language, for showing.
std::string StartupProgramLabel(const StartupProgram& program);
std::string StartupProgramName(const StartupProgram& program);

// DesktopSettings::ramDiscPath's value for "UltraFiler's own RAM disc".
inline constexpr const char* kRamDiscFromFiler = "ultrafiler";

// One icon of the right bar's info panel, which can be switched off
// (DesktopSettings::hiddenInfoItems).
struct InfoItem {
    const char* id;             // the button's item id in the info panel: "wifi"; the key in hiddenInfoItems
    const char* label;          // what the settings show
};
// InfoItem::label in the person's language, for showing.
std::string InfoItemLabel(const InfoItem& item);
// The icon's short name in the person's language - "USB", "Wi-Fi",
// "Loudspeaker" - the title of its right-click menu; empty for an id that
// names no InfoItem.
std::string InfoItemTitle(const std::string& id);

// One arrangement of the desktop the person can choose
// (DesktopSettings::layout), with the picture the settings show for it.
struct DesktopLayoutChoice {
    const char* id;             // "bars"; the value of DesktopSettings::layout
    const char* label;          // what the settings and the menus show
    const char* thumbnail;      // its picture under the resources' media/, for the settings' preview
};
// DesktopLayoutChoice::label in the person's language, for showing.
std::string DesktopLayoutLabel(const DesktopLayoutChoice& choice);

// A wallpaper that ships with ULTRA OS (DesktopSettings::ShippedWallpapers).
struct ShippedWallpaper {
    const char* name;       // "ULTRA OS A": shown as it is, and the value of DesktopSettings::wallpaper
    const char* thumbnail;  // a JPEG of it under the resources, which every build can read
};

// One thing of the desktop that a key combination opens from any program
// (DesktopSettings::shortcuts).
struct ShortcutAction {
    const char* id;             // "clipboard"; the key in DesktopSettings::shortcuts
    const char* label;          // what the settings show
    const char* shortcut;       // what it has as the desktop comes: "Super+V"
    // The session's own keys (the Start menu's, the switching of windows, the
    // lock): where the desktop runs beside Explorer they are Explorer's, and
    // the action has none until the person gives it one.
    bool sessionKey;
};
// ShortcutAction::label in the person's language, for showing.
std::string ShortcutActionLabel(const ShortcutAction& action);

// How large the dock of the "dock" layout is, in logical px, by
// DockSettings::size.
struct DockMeasures {
    int icon = 24;
    int button = 36;            // an item: the icon and the ground around it
    int pad = 4;                // the dock's ground above, below and beside its items
    int gap = 6;                // from the dock to the screen's edge, while it floats
    int radius = 12;
    int Thickness() const { return button + 2 * pad; }
    static DockMeasures Of(const std::string& size);   // "small" | "medium" | "large"
};

// When a bar at the screen's edge is seen - the dock (DockSettings::show), and
// the taskbar of the "bars" layout (DesktopSettings::taskbarShow):
//   "always" - the windows end at it
//   "dodge"  - it goes out of the way of a window that would be under it
//   "hide"   - it shows while the pointer is at the edge
// The windows have the whole screen with the last two, and the pointer at the
// edge brings back a bar that is out of sight.
inline constexpr const char* kBarShows[] = {"always", "dodge", "hide"};
bool IsBarShow(const std::string& show);
std::string BarShowLabel(const std::string& show);   // in the person's language

// The dock of the "dock" layout, the same on every screen that has one.
// Chosen in UOS-Settings > Desktop > Dock, and under Dock in the menu of the
// dock and of the desktop.
struct DockSettings {
    std::string size = "small";          // DockMeasures::Of
    // How large an icon grows under the pointer, in percent, the ones beside
    // it less; 100: they keep their size.
    int magnify = 200;
    // The name of the application over the icon the pointer is on; else its
    // tooltip says it, after the usual wait.
    bool names = true;
    // When the dock is seen (kBarShows). Always: a window that comes down to
    // it has it lie down as a bar along the edge, and it floats again when
    // none does.
    std::string show = "always";

    DockMeasures Measures() const { return DockMeasures::Of(size); }
    // The height the windows leave free for it.
    int Reserves() const { return show == "always" ? Measures().Thickness() : 0; }

    static bool IsSize(const std::string& size);
    static bool IsMagnify(int percent);
    bool operator==(const DockSettings& o) const {
        return size == o.size && magnify == o.magnify && names == o.names && show == o.show;
    }
    bool operator!=(const DockSettings& o) const { return !(*this == o); }
};

// The choices the menus and UOS-Settings offer for DockSettings, in their
// order, and one in the person's language.
inline constexpr const char* kDockSizes[] = {"small", "medium", "large"};
inline constexpr int kDockMagnify[] = {100, 150, 200};
std::string DockSizeLabel(const std::string& size);
std::string DockMagnifyLabel(int percent);

struct DesktopSettings {
    // How the desktop is arranged:
    //   "bars"  - the taskbar on an edge (taskbarEdge) and the right bar with
    //             the clock, the organiser and the info panel (the default);
    //   "dock"  - a strip along the top (ULTRA OS settings, organiser, info
    //             panel, clock) and a dock floating at the bottom
    //             (Applications, running, pinned);
    //   "panel" - everything in one panel on the left, with words: the
    //             running applications as rows with their titles, the main
    //             services with their values.
    // Chosen in UOS-Settings (Desktop) and on the desktop's right-click menu.
    std::string layout = "bars";
    static bool IsLayout(const std::string& layout);
    // The layouts in the order the settings show them.
    static const std::vector<DesktopLayoutChoice>& Layouts();
    // Where the taskbar sits in the "bars" layout, and which side the panel
    // of the "panel" layout is on (Right, else left).
    TaskbarEdge taskbarEdge = TaskbarEdge::Left;
    // The same for the toolbar - the bar with the clock, the organiser and
    // the info panel - and whether each of the two shows at all. `layout`,
    // `taskbarEdge` and these three are the main screen's (MainBars).
    TaskbarEdge toolbarEdge = TaskbarEdge::Right;
    bool taskbarShown = true;
    bool toolbarShown = true;
    // When the taskbar of the "bars" layout is seen (kBarShows), the same on
    // every screen that has one. Chosen in UOS-Settings > Desktop > Taskbar,
    // and under Taskbar in the menu of the bar and of the desktop.
    std::string taskbarShow = "always";
    // The other screens' bars, one entry per screen that was given any; a
    // screen without an entry shows the wallpaper alone. An entry of a
    // screen that is not connected is kept for when it is again. Chosen in
    // UOS-Settings > Desktop, under the picture of the screens.
    std::vector<ScreenBars> screens;
    ScreenBars MainBars() const;
    // The bars of a screen by its key; "" is the main screen.
    ScreenBars BarsOn(const std::string& screen) const;
    // Kept under bars.screen, "" being the main screen.
    void SetBarsOn(const ScreenBars& bars);
    // The order of the running applications on the taskbar: "automatic" (the
    // default) by last use, "manual" as the person drags them. Automatic
    // puts the application used last at one end of the bar - the top of an
    // upright bar or its bottom (appOrderVertical), the right end of a lying
    // one or its left (appOrderHorizontal) - and the others after it, the
    // one used longest ago last. Chosen in UOS-Settings > Desktop > Taskbar.
    std::string appOrder = "automatic";
    std::string appOrderVertical = "top";
    std::string appOrderHorizontal = "right";
    // Which running applications a taskbar shows where several screens have
    // one: "all" (the default), or "screen" - those with a window on its own
    // screen. Chosen on the same page.
    std::string appsShown = "all";
    DockSettings dock;
    static bool IsAppsShown(const std::string& which);
    static bool IsAppOrder(const std::string& order);
    static bool IsAppOrderVertical(const std::string& place);
    static bool IsAppOrderHorizontal(const std::string& place);
    // Whether the application used last comes first on a bar - its top or
    // left end - lying upright (`vertical`) or not.
    bool LastUsedFirst(bool vertical) const;
    // "" = the default picture; the name of one that ships with ULTRA OS -
    // kept as its name, as the folder it is in moves with the installation (an
    // AppImage's at every start); else the path of a picture.
    std::string wallpaper;
    static const std::vector<ShippedWallpaper>& ShippedWallpapers();   // the default one first
    // The file to show for a `wallpaper`: a shipped one's in this
    // installation (its AVIF, or the JPEG where that is missing), else the path as it is.
    static std::string WallpaperFile(const std::string& wallpaper);
    // How the background's picture meets the screen: "fill" (it covers the
    // screen, what is too much is cut off - the default), "whole" (all of it,
    // with bars where the proportions differ) or "stretch" (all of it, pulled
    // to the screen's proportions).
    std::string wallpaperFit = "fill";
    static bool IsWallpaperFit(const std::string& fit);
    // A picture of the Earth from space in place of `wallpaper`: which one, as
    // the Earth card's DesktopWidget::display; "" for none. `wallpaper` shows
    // until the first is there. liveEarthMinutes: how often a new one is
    // looked for (kLiveEarthMinutes are the choices offered, the file takes 10
    // to 10080, a week). In high resolution it has the screen's own pixels,
    // else half as many each way, a quarter of the download.
    std::string liveEarth;
    int liveEarthMinutes = 180;
    bool liveEarthHighResolution = true;
    static bool IsLiveEarth(const std::string& view);
    // kRamDiscFromFiler (the default): the button has UltraFiler show its RAM
    // disc, or offer to make one when there is none (`UltraFiler --ram-disc`).
    // A folder: the button opens that folder. "" = no RAM disc button.
    std::string ramDiscPath = kRamDiscFromFiler;
    std::string filerProgram = "UltraFiler";
    // The toolbar's clock; set up in the window a right click on it opens.
    ClockSettings clock;
    // The bars' colours: "dark" (light icons on dark grey, the default) or
    // "light" (dark icons on light grey); chosen on the desktop's
    // right-click menu or in UOS-Settings.
    std::string theme = "dark";
    static bool IsTheme(const std::string& theme);
    // Since 0.14.0 the look of every ULTRA OS application - the bars
    // included - is the one in Appearance.conf (UOS-Settings > Appearance >
    // Look); `theme` above only records what the bars show. Set once the
    // desktop's own earlier choice was written there, so an existing
    // desktop keeps its look when the system's takes over.
    bool lookMigrated = false;
    // Files dropped on the wallpaper: "board" (onto the Sticker board, in
    // its "Unsorted" category - the default) or "desktop" (moved into the
    // Desktop folder, whose contents the wallpaper then shows as icons).
    std::string dropFilesOn = "board";
    static bool IsDropTarget(const std::string& target);
    // The battery's percentage as a badge on its icon (the default), or
    // the icon alone - the level is in the icon's fill either way, and in
    // its tooltip. Chosen on the battery's right-click menu or in UOS-Settings.
    bool batteryPercent = true;
    // The battery warnings: the desktop says so when the battery, not
    // charging, has fallen to batteryLowPercent (the first warning) and
    // again at batteryCriticalPercent (the second, which stays until
    // closed). 0 switches a warning off; else 1..99, the second below the
    // first (UltraDesktopBatteryWatch.h). The battery's icon is red from
    // the first level down. Chosen in UOS-Settings (Power).
    int batteryLowPercent = 25;
    int batteryCriticalPercent = 5;
    // While nobody is at the computer: the screen is dimmed after
    // idleDimMinutes without a key press or a pointer movement, and the
    // computer suspended after idleSuspendBatteryMinutes on the battery or
    // idleSuspendMainsMinutes on mains power. 0 is "never"; else minutes,
    // 1..1440 (UltraDesktopIdleWatch.h). Only where the desktop is the one
    // that has to - not beside another desktop's power manager, and not on
    // Windows or macOS, which do it themselves. Chosen in UOS-Settings
    // (Power).
    int idleDimMinutes = 5;
    int idleSuspendBatteryMinutes = 15;
    int idleSuspendMainsMinutes = 0;
    // The tool applications that have a button of their own on the right
    // bar's tool group (UltraClipboard, UltraSnip, UltraToDo): false (the
    // default) keeps their windows off the taskbar's running applications,
    // so they show only on that group; true lists them on the taskbar as
    // well. Chosen in UOS-Settings and on the desktop's right-click menu.
    bool toolAppsOnTaskbar = false;
    // The board UltraToDo shows for the desktop (Apps/UltraToDo/core/
    // ToDoBoard.h), told from its window by the title: "UltraToDo" and no
    // version, with the overdue tasks' count in front ("(2) UltraToDo").
    static bool IsToDoBoard(const std::string& appClass, const std::string& title);
    // Whether a window of `appClass` (WM_CLASS, or the program's name on
    // Windows) belongs to one of those tool applications.
    static bool IsToolApplication(const std::string& appClass);
    // How the organiser's tools (the Sticker board, the notes, the widgets,
    // the clipboard, Snip, UltraToDo) are ordered: "use" (the default) the
    // most used first, as toolUses keeps them; "fixed" in their usual order.
    // Chosen in UOS-Settings and on the desktop's right-click menu.
    std::string toolOrder = "use";
    static bool IsToolOrder(const std::string& order);
    // How often each tool's button was used, by the button's id
    // ("clipboard", "todo"), in the order the organiser shows them when
    // toolOrder is "use". Counted in either order, so switching to "use"
    // has something to go by. An id this desktop does not know is kept,
    // for a newer desktop.
    struct ToolUse {
        std::string id;
        int uses = 0;
    };
    std::vector<ToolUse> toolUses;
    // Every count is halved once they add up to more than this, so the
    // order follows what is used now more than what was used months ago.
    static constexpr int kToolUsesHalved = 1000;
    // One use of the tool `id`, one of `tools` (the organiser's tools in
    // their usual order; those toolUses does not have yet join it first, at
    // no uses, in that order). It moves up past the tool above it only once
    // it has been used clearly more often: more than that tool's count plus
    // a tenth of it (at least one more), so two tools used about as often
    // do not change places at every click.
    void NoteToolUsed(const std::string& id, const std::vector<std::string>& tools);
    // The organiser's order of `tools` (their ids in the usual order):
    // as given when toolOrder is "fixed"; else the ones toolUses has in its
    // order, then the others in the usual order.
    std::vector<std::string> OrderTools(const std::vector<std::string>& tools) const;
    // The info panel's icons switched off, by InfoItem::id; the others show.
    // An id the desktop does not know is kept, for a newer desktop.
    std::vector<std::string> hiddenInfoItems;
    // The other programs' tray icons that have a place of their own on the
    // info panel, by program (TrayProgram). Empty to begin with: a
    // program's icon is not on the bar by itself - it waits behind the
    // panel's "Other" button, where a switch puts it on the bar.
    std::vector<std::string> trayOnBar;
    bool TrayIconOnBar(const std::string& program) const;
    void SetTrayIconOnBar(const std::string& program, bool onBar);
    // What a tray icon's place is kept by: the program's name, or - for a
    // program that gives none - its tooltip, so the choice outlasts the
    // session (the icon's own id does not).
    static std::string TrayProgram(const std::string& appClass, const std::string& tooltip);
    // Where the desktop icons lie, in work-area coordinates, by the entry's
    // name in the Desktop folder. An entry not listed is placed in the
    // first free cell of the grid.
    struct IconPlace {
        float x = 0;
        float y = 0;
    };
    std::map<std::string, IconPlace> desktopIcons;
    int virtualDesktops = 3;            // 1..9, what the organiser offers
    bool stickerboardVisible = false;
    std::vector<Sticker> stickers;
    CategoryBoardSettings categoryBoard;
    // The weather on the bars and the widget board.
    WidgetSettings widgets;
    // The applications pinned to the taskbar, after the RAM disc and the
    // file manager, in the order they were pinned: each the key
    // UltraDesktopWindow::PinKey gives its desktop entry (the program's
    // path; on Windows the shortcut or the Store application's id), which
    // is stable across sessions and survives the entry's name changing.
    std::vector<std::string> pinnedApps;
    // The programs started with the desktop (their StartupProgram::program),
    // unseen, unless a copy runs already. UltraNotifications by default, so
    // the bell counts from the first sign-in, and UltraSnip, so the Print
    // Screen key snips from the first sign-in; the others are off.
    std::vector<std::string> startWithDesktop = {"UltraNotifications", "UltraSnip"};
    // Which defaults of startWithDesktop a settings file has had applied
    // (kStartupDefaults): a file from before one is given it once, at the
    // next start, and what the person changes after that is kept.
    static constexpr int kStartupDefaults = 2;   // 1: UltraNotifications, 2: UltraSnip
    int startupDefaults = kStartupDefaults;

    // The Apps window: how many applications a category may hold before it
    // is split into its sub-categories (0: never, else 2..50); how many of
    // the recently started ones Recent shows (1..24); and the history
    // itself: the started applications' PinKeys, the latest first, at most
    // kRecentAppsKept. appsDisplay is how the window shows the groups:
    // "cards" (a card per category; the default), "groups" (a group box
    // per group: Pinned, Recent, the ULTRA OS app suite, the categories two
    // side by side) or "tree" (the groups as a tree beside a list). A file
    // from before 0.18.0 carries "appsView" instead; its "tree" is read as
    // the tree display, anything else as the default, the cards.
    // appsIconPlate: each application's icon on a plate - a light rounded
    // square, white in the light look - or, the default, the icon alone.
    std::string appsDisplay = "cards";
    // The cards' look: "classic" (a category's sub-categories side by side
    // under their headings; the default) or "boxed" (each sub-category in a
    // box of its own, a little lighter than the window, its name small on
    // top); and the size of a card's heading, the category's name, in px
    // (kAppsCardHeadingMin..kAppsCardHeadingMax).
    std::string appsCardStyle = "classic";
    int appsCardHeadingSize = 13;
    static constexpr int kAppsCardHeadingMin = 10;
    static constexpr int kAppsCardHeadingMax = 24;
    bool appsIconPlate = false;
    int appsSplitAbove = 8;
    int recentAppsShown = 8;
    std::vector<std::string> recentApps;
    static constexpr size_t kRecentAppsKept = 24;
    // Applications the person dragged to another category of the Apps
    // window: PinKey -> the category's key ("office", "games", or
    // "folder:<Start-menu folder>").
    std::map<std::string, std::string> appMoves;
    // Applications the person removed from the Apps window (PinKeys): not
    // listed until they are shown again (UOS-Settings > Apps > Apps window).
    // The application itself stays installed.
    std::vector<std::string> hiddenApps;
    // Programs, shortcuts and desktop entries the person dropped on the Apps
    // window, by their path (UltraCanvasDesktopShell::ApplicationEntryFromFile
    // makes their entries); listed beside the installed ones until removed.
    std::vector<std::string> addedApps;
    // How an application starts, from its Properties (PinKey -> options): as
    // administrator, and on Windows in a compatibility mode ("WIN7RTM" ...).
    struct AppStartOptions {
        bool asAdministrator = false;
        std::string compatibilityMode;
        bool Any() const { return asAdministrator || !compatibilityMode.empty(); }
        bool operator==(const AppStartOptions& o) const {
            return asAdministrator == o.asAdministrator && compatibilityMode == o.compatibilityMode;
        }
        bool operator!=(const AppStartOptions& o) const { return !(*this == o); }
    };
    std::map<std::string, AppStartOptions> appStartOptions;

    // The key combinations that work from any program: a ShortcutAction's id
    // -> "Super+V", as UltraCanvas::KeyShortcut writes it, or "" for none.
    // Only what the person chose is here; an action that is not listed has
    // the one it comes with, so a default that changes reaches them. Edited
    // in UOS-Settings (Desktop > Keyboard shortcuts).
    std::map<std::string, std::string> shortcuts;
    // In the order the settings show them.
    static const std::vector<ShortcutAction>& ShortcutActions();
    // What `action` comes with; `ownsSession`: the desktop is the session's
    // own, not one beside Explorer (ShortcutAction::sessionKey).
    static std::string DefaultShortcut(const std::string& action, bool ownsSession);
    // What it has: the chosen one, else the one it comes with.
    std::string Shortcut(const std::string& action, bool ownsSession) const;
    // Keeps `shortcut` for `action` - "" for none - and forgets the choice
    // where it is what the action comes with.
    void SetShortcut(const std::string& action, const std::string& shortcut, bool ownsSession);
    // The action other than `except` that has `shortcut` already, "" for
    // none. The switching of windows has two: its own, and that with Shift.
    std::string ShortcutUsedBy(const std::string& shortcut, const std::string& except, bool ownsSession) const;
    // "Alt+Tab" -> "Alt+Shift+Tab", the way back through the open windows;
    // "" where there is none (Shift is in it already, or it is Super alone).
    static std::string BackwardShortcut(const std::string& shortcut);

    // While UOS-Settings waits for a new combination to be pressed, the
    // running desktop lets go of its own, or Super+V would open the clipboard
    // instead of arriving there. A file beside the settings file says so; one
    // older than a minute counts for nothing, so a UOS-Settings that ended
    // meanwhile leaves the desktop its shortcuts.
    static void HoldShortcuts(const std::string& settingsPath, bool hold);
    static bool ShortcutsHeld(const std::string& settingsPath);

    // "<config dir>/ultraos/desktop.json": $XDG_CONFIG_HOME, else ~/.config
    // (%APPDATA% on Windows, ~/Library/Application Support on macOS - the
    // framework's UltraCanvasDesktopSettingsFolder). "" when there is no home
    // to keep it in.
    static std::string DefaultPath();

    // Missing file = defaults, and true; a file that cannot be parsed keeps
    // the defaults and returns false with the reason in `error`.
    bool Load(const std::string& path, std::string* error = nullptr);
    bool Save(const std::string& path, std::string* error = nullptr) const;

    // Puts the main screen's bars into `layout` in the settings file at
    // `path`, everything else in it kept; a missing file is made, with the
    // defaults. What the Windows installer's choice of a layout runs
    // (`UltraDesktop --set-layout`), before the desktop first opens. False
    // with the reason in `error` for an unknown layout, and for a file that
    // cannot be read, which is left as it is.
    static bool ChooseLayoutIn(const std::string& path, const std::string& layout, std::string* error = nullptr);

    std::string ToJson() const;
    bool FromJson(const std::string& json, std::string* error = nullptr);

    // The programs that may be in startWithDesktop: ChatCube and UltraMail
    // (minimized), UltraClipboard and UltraNotifications (no window), and
    // the desktop's own Sticker board (made ready, not shown).
    static const std::vector<StartupProgram>& StartupPrograms();
    bool StartsWithDesktop(const std::string& program) const;
    void SetStartsWithDesktop(const std::string& program, bool start);

    // The info panel's icons, top to bottom, as the settings list them; the
    // tray icons of other programs are the last ("tray").
    static const std::vector<InfoItem>& InfoItems();
    bool ShowsInfoItem(const std::string& id) const;
    void SetShowsInfoItem(const std::string& id, bool shown);

    // `key` was started: first in recentApps, once, the oldest dropped.
    void NoteAppStarted(const std::string& key);

    bool IsPinned(const std::string& key) const;
    // Pins at the end, or unpins; a key is pinned once.
    void SetPinned(const std::string& key, bool pinned);

    Sticker* FindSticker(const std::string& id);
    void RemoveSticker(const std::string& id);
    // A fresh id no existing sticker has.
    std::string NewStickerId() const;
};

} // namespace UltraDesktop

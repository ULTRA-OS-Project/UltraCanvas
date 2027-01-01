// Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
// The desktop's settings file, through the framework's JSON (UltraCanvasJSON).
// Numbers in the file are dot-decimal by construction: the JSON writer and
// reader never consult the locale.
// Version: 0.53.0 - taskbarShow (kBarShows, the dock's too)
// Version: 0.52.0 - dock (DockSettings)
// Version: 0.51.0 - WidgetSettings::FindPlace, LeastHeight, BoardBottom
// Version: 0.49.2 - the first board leaves room for the widest scrollbar
// Version: 0.49.1 - the Earth card's "asia-globe"
// Version: 0.50.0 - ChooseLayoutIn
// Version: 0.49.0 - shortcuts (ShortcutActions), HoldShortcuts
// Version: 0.48.0 - an Earth card's period (DesktopWidget::period), and room for its slider on the first board
// Version: 0.47.0 - ShippedWallpapers, WallpaperFile
// Version: 0.46.0 - IsToDoBoard
// Version: 0.45.0 - clock (ClockSettings) in place of clockStyle, taken over from an older file
// Version: 0.44.0 - a widget kind "radio": the station, the stations listed and the volume
// Version: 0.43.0 - a first board that fills the screen (DefaultBoard, LayOutFirstBoard, firstBoard); a
//                  weather card's own place; the clock card's designs; news with their text at first
// Version: 0.42.0 - a widget kind "currencies": the currency the others are worth and an amount of it
// Version: 0.41.0 - how a news card shows its headlines ("short", "full", "summary"); the Earth
//                  card's "europe-globe"
// Version: 0.40.0 - wallpaperFit, liveEarth and its interval and resolution; the Earth card's
//                  "europe-closeup" and "india"
// Version: 0.39.0 - the Earth card's "europe" and "asia"
// Version: 0.38.0 - widget kinds "commodities", "earth" and "co2"; display checked against its kind
// Version: 0.37.0 - a widget kind "indexes" (stock indexes) and how it shows them (display)
// Version: 0.36.0 - the info bar has no upload and download icons; trafficMinutes, trafficIconColors gone
// Version: 0.35.0 - appsShown; the "bars" layout is called "Taskbar and toolbar"
// Version: 0.34.0 - appOrder and its two places; the bars of each screen (screens, toolbarEdge,
//                  taskbarShown, toolbarShown), DesktopScreenKey
// Version: 0.33.0 - a widget kind "memory" (what the memory is used for)
// Version: 0.32.0 - an info item "chat": ChatCube's unread messages
// Version: 0.31.0 - a widget kind "ultranews" (ULTRA OS News), on the first board
// Version: 0.30.0 - toolOrder, toolUses, NoteToolUsed, OrderTools
// Version: 0.29.0 - a widget card's place and size (x, y, width, height)
// Version: 0.28.0 - hiddenApps, addedApps, appStartOptions
// Version: 0.27.0 - appsCardStyle ("classic" or "boxed"), appsCardHeadingSize
// Version: 0.26.0 - idleDimMinutes, idleSuspendBatteryMinutes, idleSuspendMainsMinutes
// Version: 0.25.0 - batteryLowPercent, batteryCriticalPercent
// Version: 0.23.0 - appsIconPlate
// Version: 0.22.0 - appsDisplay ("groups", "cards" or "tree"; an old appsView "tree" is the tree)
// Version: 0.21.0 - two more widget kinds: "system" (the system monitor) and "air" (air quality)
// Version: 0.24.0 - trayOnBar
// Version: 0.20.1 - InfoItemTitle
// Version: 0.20.0 - widgets.stocksSource and stocksKeyStamp; the Finnhub key in a vault
// Version: 0.19.0 - widgets (the weather on the bars, the widget board)
// Version: 0.18.0 - appsView neither written nor read
// Version: 0.16.0 - trafficMinutes
// Version: 0.15.0 - layout, Layouts
// Version: 0.14.0 - toolAppsOnTaskbar, IsToolApplication
// Version: 0.13.0 - lookMigrated
// Version: 0.12.0 - hiddenInfoItems, InfoItems
// Version: 0.11.0 - batteryPercent
// Version: 0.10.0 - ramDiscPath: "/dev/shm", the earlier default, read as
//                  kRamDiscFromFiler
// Version: 0.9.0 - UltraSnip among the StartupPrograms, on once by default (startupDefaults 2)
// Version: 0.8.0 - startupDefaults: UltraNotifications added once to
//                  startWithDesktop
// Version: 0.7.0 - dropFilesOn, desktopIcons
// Version: 0.6.0 - theme ("dark" | "light")
// Version: 0.5.0 - categoryBoard.display and hoverPreview (the Sticker board's cards)
// Version: 0.4.0 - appsView, appsSplitAbove, recentAppsShown, recentApps (NoteAppStarted), appMoves
// Version: 0.4.0 - UltraClipboard, UltraNotifications and the Sticker board
//                  among the StartupPrograms
// Version: 0.3.0 - startWithDesktop, StartupPrograms
// Version: 0.2.0 - the pinned applications
// Version: 0.1.1 - the file lives in the framework's desktop settings folder
//                  (UltraCanvasDesktopSettingsFolder): Application Support on macOS,
//                  moved there from ~/.config once; every variable read as UTF-8
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopSettings.h"
#include "UltraDesktopBatteryWatch.h"
#include "UltraDesktopIdleWatch.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "Plugins/Diagrams/UltraCanvasGaugeClockDesigns.h"   // the clock designs' ids
#include "UltraCanvasConfig.h"   // GetResourcesDir
#include "UltraCanvasKeyShortcut.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSettingsFolder.h"   // UltraCanvasDesktopSettingsFolder
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraVault/UltraVaultDeviceKeyVault.h"   // the Finnhub key

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <utility>

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace UltraDesktop {

const char* TaskbarEdgeName(TaskbarEdge edge) {
    switch (edge) {
        case TaskbarEdge::Top:    return "top";
        case TaskbarEdge::Bottom: return "bottom";
        case TaskbarEdge::Right:  return "right";
        case TaskbarEdge::Left:
        default:                  return "left";
    }
}

bool ParseTaskbarEdge(const std::string& text, TaskbarEdge& out) {
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (lower == "left")   { out = TaskbarEdge::Left;   return true; }
    if (lower == "top")    { out = TaskbarEdge::Top;    return true; }
    if (lower == "bottom") { out = TaskbarEdge::Bottom; return true; }
    if (lower == "right")  { out = TaskbarEdge::Right;  return true; }
    return false;
}

std::string DesktopScreenKey(const std::string& name, int x, int y, int width, int height) {
    if (!name.empty()) return name;
    const auto place = [](int at) { return (at < 0 ? "" : "+") + std::to_string(at); };
    return std::to_string(width) + "x" + std::to_string(height) + place(x) + place(y);   // locale-ok: whole pixels
}

// The desktop's settings folder (UltraCanvasSettingsFolder.h): %APPDATA%\ultraos
// on Windows, Application Support/ultraos on macOS, $XDG_CONFIG_HOME or
// ~/.config/ultraos elsewhere, every variable read as UTF-8. On macOS a folder
// an earlier version kept under ~/.config is moved there once.
std::string DesktopSettings::DefaultPath() {
    const fs::path folder = UltraCanvas::UltraCanvasDesktopSettingsFolder();
    if (folder.empty()) return std::string();
    return PathToUtf8(folder / "desktop.json");
}

bool DesktopSettings::Load(const std::string& path, std::string* error) {
    if (path.empty()) return true;
    std::error_code ec;
    if (!fs::is_regular_file(PathFromUtf8(path), ec)) return true;   // first run: defaults
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    if (!in) {
        if (error) *error = TrF("Could not read \"{0}\".", path);
        return false;
    }
    std::stringstream buffer;
    buffer << in.rdbuf();
    return FromJson(buffer.str(), error);
}

bool DesktopSettings::Save(const std::string& path, std::string* error) const {
    if (path.empty()) {
        if (error) *error = Tr("There is no home directory to keep the settings in.");
        return false;
    }
    std::error_code ec;
    const fs::path target = PathFromUtf8(path);
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    if (ec) {
        if (error) *error = TrF("Could not create \"{0}\": {1}", PathToUtf8(target.parent_path()), ec.message());
        return false;
    }
    // Written beside the target and renamed over it, so a crash mid-write
    // never leaves half a settings file behind.
    const fs::path temp = target.parent_path() / PathFromUtf8(PathToUtf8(target.filename()) + ".tmp");
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) *error = TrF("Could not write \"{0}\".", PathToUtf8(temp));
            return false;
        }
        out << ToJson();
    }
    fs::rename(temp, target, ec);
    if (ec) {
        fs::remove(temp, ec);
        if (error) *error = TrF("Could not replace \"{0}\": {1}", path, ec.message());
        return false;
    }
    return true;
}

bool DesktopSettings::ChooseLayoutIn(const std::string& path, const std::string& layout, std::string* error) {
    if (!IsLayout(layout)) {
        if (error) *error = "\"" + layout + "\" is not a layout";   // a command line's mistake, printed in English as its usage is
        return false;
    }
    DesktopSettings settings;
    if (!settings.Load(path, error)) return false;
    ScreenBars bars = settings.MainBars();
    bars.ChooseLayout(layout);
    settings.SetBarsOn(bars);
    return settings.Save(path, error);
}

std::string DesktopSettings::ToJson() const {
    JSONValue root = JSONValue::MakeObject();
    root.Set("layout", layout);
    root.Set("taskbarEdge", TaskbarEdgeName(taskbarEdge));
    root.Set("taskbarShown", taskbarShown);
    root.Set("taskbarShow", taskbarShow);
    root.Set("toolbarEdge", TaskbarEdgeName(toolbarEdge));
    root.Set("toolbarShown", toolbarShown);
    JSONValue otherScreens = JSONValue::MakeArray();
    for (const ScreenBars& bars : screens) {
        JSONValue one = JSONValue::MakeObject();
        one.Set("screen", bars.screen);
        one.Set("layout", bars.layout);
        one.Set("taskbar", bars.taskbar);
        one.Set("taskbarEdge", TaskbarEdgeName(bars.taskbarEdge));
        one.Set("toolbar", bars.toolbar);
        one.Set("toolbarEdge", TaskbarEdgeName(bars.toolbarEdge));
        otherScreens.Append(std::move(one));
    }
    root.Set("screens", std::move(otherScreens));
    root.Set("appsShown", appsShown);
    JSONValue dockJson = JSONValue::MakeObject();
    dockJson.Set("size", dock.size);
    dockJson.Set("magnify", dock.magnify);
    dockJson.Set("names", dock.names);
    dockJson.Set("show", dock.show);
    root.Set("dock", std::move(dockJson));
    root.Set("appOrder", appOrder);
    root.Set("appOrderVertical", appOrderVertical);
    root.Set("appOrderHorizontal", appOrderHorizontal);
    root.Set("wallpaper", wallpaper);
    root.Set("wallpaperFit", wallpaperFit);
    root.Set("liveEarth", liveEarth);
    root.Set("liveEarthMinutes", liveEarthMinutes);
    root.Set("liveEarthHighResolution", liveEarthHighResolution);
    root.Set("ramDiscPath", ramDiscPath);
    root.Set("filerProgram", filerProgram);
    JSONValue clockJson = JSONValue::MakeObject();
    clockJson.Set("design", clock.design);
    clockJson.Set("seconds", clock.seconds);
    clockJson.Set("hours", clock.hours);
    clockJson.Set("date", clock.date);
    clockJson.Set("weekday", clock.weekday);
    root.Set("clock", std::move(clockJson));
    root.Set("theme", theme);
    root.Set("dropFilesOn", dropFilesOn);
    root.Set("batteryPercent", batteryPercent);
    root.Set("batteryLowPercent", batteryLowPercent);
    root.Set("batteryCriticalPercent", batteryCriticalPercent);
    root.Set("idleDimMinutes", idleDimMinutes);
    root.Set("idleSuspendBatteryMinutes", idleSuspendBatteryMinutes);
    root.Set("idleSuspendMainsMinutes", idleSuspendMainsMinutes);
    root.Set("toolAppsOnTaskbar", toolAppsOnTaskbar);
    root.Set("toolOrder", toolOrder);
    JSONValue uses = JSONValue::MakeArray();
    for (const ToolUse& tool : toolUses) {
        JSONValue entry = JSONValue::MakeObject();
        entry.Set("id", tool.id);
        entry.Set("uses", tool.uses);
        uses.Append(std::move(entry));
    }
    root.Set("toolUses", std::move(uses));
    root.Set("lookMigrated", lookMigrated);
    JSONValue hidden = JSONValue::MakeArray();
    for (const std::string& id : hiddenInfoItems) hidden.Append(JSONValue(id));
    root.Set("hiddenInfoItems", std::move(hidden));
    JSONValue onBar = JSONValue::MakeArray();
    for (const std::string& program : trayOnBar) onBar.Append(JSONValue(program));
    root.Set("trayOnBar", std::move(onBar));
    JSONValue icons = JSONValue::MakeObject();
    for (const auto& [name, place] : desktopIcons) {
        JSONValue at = JSONValue::MakeObject();
        at.Set("x", static_cast<double>(place.x));
        at.Set("y", static_cast<double>(place.y));
        icons.Set(name, std::move(at));
    }
    root.Set("desktopIcons", std::move(icons));
    root.Set("virtualDesktops", virtualDesktops);
    root.Set("stickerboardVisible", stickerboardVisible);
    JSONValue notes = JSONValue::MakeArray();
    for (const Sticker& s : stickers) {
        JSONValue note = JSONValue::MakeObject();
        note.Set("id", s.id);
        note.Set("text", s.text);
        note.Set("x", static_cast<double>(s.x));
        note.Set("y", static_cast<double>(s.y));
        note.Set("width", static_cast<double>(s.width));
        note.Set("height", static_cast<double>(s.height));
        note.Set("color", s.color);
        notes.Append(std::move(note));
    }
    root.Set("stickers", std::move(notes));
    JSONValue board = JSONValue::MakeObject();
    board.Set("visible", categoryBoard.visible);
    board.Set("design", categoryBoard.design);
    board.Set("display", categoryBoard.display);
    board.Set("hoverPreview", categoryBoard.hoverPreview);
    board.Set("x", static_cast<double>(categoryBoard.x));
    board.Set("y", static_cast<double>(categoryBoard.y));
    board.Set("width", static_cast<double>(categoryBoard.width));
    board.Set("height", static_cast<double>(categoryBoard.height));
    if (!categoryBoard.board.empty()) {
        // Kept as a nested object, not a string, so the file stays readable.
        JSONParseResult parsed;
        JSONValue kanban = JSON::Parse(categoryBoard.board, &parsed);
        if (parsed.success && kanban.IsObject()) board.Set("board", std::move(kanban));
    }
    root.Set("categoryBoard", std::move(board));
    JSONValue widgetsJson = JSONValue::MakeObject();
    widgetsJson.Set("weatherOnBar", widgets.weatherOnBar);
    widgetsJson.Set("placeName", widgets.placeName);
    widgetsJson.Set("latitude", widgets.latitude);
    widgetsJson.Set("longitude", widgets.longitude);
    widgetsJson.Set("units", widgets.units);
    widgetsJson.Set("refreshMinutes", widgets.refreshMinutes);
    widgetsJson.Set("boardVisible", widgets.boardVisible);
    widgetsJson.Set("stocksSource", widgets.stocksSource);
    if (widgets.stocksKeyStamp != 0) widgetsJson.Set("stocksKeyStamp", widgets.stocksKeyStamp);
    JSONValue cards = JSONValue::MakeArray();
    for (const DesktopWidget& w : widgets.board) {
        JSONValue card = JSONValue::MakeObject();
        card.Set("id", w.id);
        card.Set("kind", w.kind);
        if (!w.feed.empty()) card.Set("feed", w.feed);
        if (!w.symbols.empty()) {
            JSONValue symbols = JSONValue::MakeArray();
            for (const std::string& symbol : w.symbols) symbols.Append(JSONValue(symbol));
            card.Set("symbols", std::move(symbols));
        }
        if (!w.display.empty()) card.Set("display", w.display);
        if (w.kind == "clock") card.Set("seconds", w.seconds);
        if (w.kind == "earth") card.Set("period", w.period);
        if (!w.base.empty()) card.Set("base", w.base);
        if (w.kind == "currencies") card.Set("amount", w.amount);
        if (w.IsPlaced()) {
            card.Set("x", static_cast<double>(w.x));
            card.Set("y", static_cast<double>(w.y));
        }
        if (w.width > 0) card.Set("width", static_cast<double>(w.width));
        if (w.height > 0) card.Set("height", static_cast<double>(w.height));
        if (w.ownPlace) {
            card.Set("ownPlace", true);
            card.Set("placeName", w.placeName);
            card.Set("latitude", w.latitude);
            card.Set("longitude", w.longitude);
        }
        if (w.kind == "radio") {
            if (!w.station.empty()) card.Set("station", w.station);
            if (!w.stationName.empty()) card.Set("stationName", w.stationName);
            if (!w.stationId.empty()) card.Set("stationId", w.stationId);
            if (!w.country.empty()) card.Set("country", w.country);
            if (!w.language.empty()) card.Set("language", w.language);
            if (!w.search.empty()) card.Set("search", w.search);
            card.Set("volume", std::round(static_cast<double>(w.volume) * 100) / 100);
        }
        cards.Append(std::move(card));
    }
    widgetsJson.Set("board", std::move(cards));
    if (widgets.firstBoard) widgetsJson.Set("firstBoard", true);
    root.Set("widgets", std::move(widgetsJson));
    JSONValue pinned = JSONValue::MakeArray();
    for (const std::string& key : pinnedApps) pinned.Append(JSONValue(key));
    root.Set("pinnedApps", std::move(pinned));
    JSONValue startup = JSONValue::MakeArray();
    for (const std::string& program : startWithDesktop) startup.Append(JSONValue(program));
    root.Set("startWithDesktop", std::move(startup));
    root.Set("startupDefaults", startupDefaults);
    root.Set("appsDisplay", appsDisplay);
    root.Set("appsIconPlate", appsIconPlate);
    root.Set("appsCardStyle", appsCardStyle);
    root.Set("appsCardHeadingSize", appsCardHeadingSize);
    root.Set("appsSplitAbove", appsSplitAbove);
    root.Set("recentAppsShown", recentAppsShown);
    JSONValue recent = JSONValue::MakeArray();
    for (const std::string& key : recentApps) recent.Append(JSONValue(key));
    root.Set("recentApps", std::move(recent));
    JSONValue moves = JSONValue::MakeObject();
    for (const auto& [key, group] : appMoves) moves.Set(key, group);
    root.Set("appMoves", std::move(moves));
    JSONValue hiddenList = JSONValue::MakeArray();
    for (const std::string& key : hiddenApps) hiddenList.Append(JSONValue(key));
    root.Set("hiddenApps", std::move(hiddenList));
    JSONValue added = JSONValue::MakeArray();
    for (const std::string& path : addedApps) added.Append(JSONValue(path));
    root.Set("addedApps", std::move(added));
    JSONValue starts = JSONValue::MakeObject();
    for (const auto& [key, options] : appStartOptions) {
        if (!options.Any()) continue;
        JSONValue one = JSONValue::MakeObject();
        one.Set("asAdministrator", options.asAdministrator);
        one.Set("compatibilityMode", options.compatibilityMode);
        starts.Set(key, std::move(one));
    }
    root.Set("appStartOptions", std::move(starts));
    JSONValue shortcutsJson = JSONValue::MakeObject();
    for (const auto& [action, shortcut] : shortcuts) shortcutsJson.Set(action, shortcut);
    root.Set("shortcuts", std::move(shortcutsJson));
    JSONSerializeOptions options;
    options.pretty = true;
    return JSON::Serialize(root, options);
}

bool DesktopSettings::FromJson(const std::string& json, std::string* error) {
    JSONParseResult result;
    JSONValue root = JSON::Parse(json, &result);
    if (!result.success || !root.IsObject()) {
        if (error) *error = result.errorMessage.empty() ? Tr("The settings file is not a JSON object.")
                                                        : result.errorMessage;
        return false;
    }
    DesktopSettings loaded;
    TaskbarEdge edge;
    if (ParseTaskbarEdge(root.Get("taskbarEdge").GetString(), edge)) loaded.taskbarEdge = edge;
    // A layout this desktop does not know (a newer one's) falls back to the bars.
    const std::string layoutName = root.Get("layout").GetString(loaded.layout);
    if (IsLayout(layoutName)) loaded.layout = layoutName;
    if (ParseTaskbarEdge(root.Get("toolbarEdge").GetString(), edge)) loaded.toolbarEdge = edge;
    loaded.taskbarShown = root.Get("taskbarShown").GetBoolean(true);
    loaded.toolbarShown = root.Get("toolbarShown").GetBoolean(true);
    const std::string taskbarSeen = root.Get("taskbarShow").GetString(loaded.taskbarShow);
    if (IsBarShow(taskbarSeen)) loaded.taskbarShow = taskbarSeen;
    const JSONValue& screenList = root.Get("screens");
    for (size_t i = 0; i < screenList.GetSize(); ++i) {
        const JSONValue& one = screenList.At(i);
        if (!one.IsObject()) continue;
        ScreenBars bars;
        bars.screen = one.Get("screen").GetString();
        if (bars.screen.empty()) continue;   // "" is the main screen, which is not listed here
        const std::string theirs = one.Get("layout").GetString(bars.layout);
        if (IsLayout(theirs)) bars.layout = theirs;
        bars.taskbar = one.Get("taskbar").GetBoolean(false);
        bars.toolbar = one.Get("toolbar").GetBoolean(false);
        if (ParseTaskbarEdge(one.Get("taskbarEdge").GetString(), edge)) bars.taskbarEdge = edge;
        if (ParseTaskbarEdge(one.Get("toolbarEdge").GetString(), edge)) bars.toolbarEdge = edge;
        loaded.SetBarsOn(bars);   // once each
    }
    const std::string which = root.Get("appsShown").GetString(loaded.appsShown);
    if (IsAppsShown(which)) loaded.appsShown = which;
    if (const JSONValue& dockJson = root.Get("dock"); dockJson.IsObject()) {
        const std::string size = dockJson.Get("size").GetString(loaded.dock.size);
        if (DockSettings::IsSize(size)) loaded.dock.size = size;
        const int magnify = static_cast<int>(dockJson.Get("magnify").GetInteger(loaded.dock.magnify));
        if (DockSettings::IsMagnify(magnify)) loaded.dock.magnify = magnify;
        loaded.dock.names = dockJson.Get("names").GetBoolean(loaded.dock.names);
        const std::string show = dockJson.Get("show").GetString(loaded.dock.show);
        if (IsBarShow(show)) loaded.dock.show = show;
    }
    const std::string order = root.Get("appOrder").GetString(loaded.appOrder);
    if (IsAppOrder(order)) loaded.appOrder = order;
    const std::string upright = root.Get("appOrderVertical").GetString(loaded.appOrderVertical);
    if (IsAppOrderVertical(upright)) loaded.appOrderVertical = upright;
    const std::string lying = root.Get("appOrderHorizontal").GetString(loaded.appOrderHorizontal);
    if (IsAppOrderHorizontal(lying)) loaded.appOrderHorizontal = lying;
    loaded.wallpaper = root.Get("wallpaper").GetString();
    const std::string fit = root.Get("wallpaperFit").GetString(loaded.wallpaperFit);
    if (IsWallpaperFit(fit)) loaded.wallpaperFit = fit;
    const std::string earth = root.Get("liveEarth").GetString();
    if (IsLiveEarth(earth)) loaded.liveEarth = earth;
    loaded.liveEarthMinutes = std::clamp(
            static_cast<int>(root.Get("liveEarthMinutes").GetInteger(loaded.liveEarthMinutes)), 10, 7 * 24 * 60);
    loaded.liveEarthHighResolution = root.Get("liveEarthHighResolution").GetBoolean(loaded.liveEarthHighResolution);
    loaded.ramDiscPath = root.Get("ramDiscPath").GetString(loaded.ramDiscPath);
    // The earlier default opened the tmpfs itself, where UltraFiler's discs
    // are folders: the button now asks UltraFiler for the disc instead.
    if (loaded.ramDiscPath == "/dev/shm") loaded.ramDiscPath = kRamDiscFromFiler;
    loaded.filerProgram = root.Get("filerProgram").GetString(loaded.filerProgram);
    loaded.batteryPercent = root.Get("batteryPercent").GetBoolean(loaded.batteryPercent);
    loaded.batteryLowPercent = static_cast<int>(root.Get("batteryLowPercent").GetInteger(loaded.batteryLowPercent));
    loaded.batteryCriticalPercent =
            static_cast<int>(root.Get("batteryCriticalPercent").GetInteger(loaded.batteryCriticalPercent));
    SanitizeBatteryLevels(loaded.batteryLowPercent, loaded.batteryCriticalPercent);
    loaded.idleDimMinutes = static_cast<int>(root.Get("idleDimMinutes").GetInteger(loaded.idleDimMinutes));
    loaded.idleSuspendBatteryMinutes =
            static_cast<int>(root.Get("idleSuspendBatteryMinutes").GetInteger(loaded.idleSuspendBatteryMinutes));
    loaded.idleSuspendMainsMinutes =
            static_cast<int>(root.Get("idleSuspendMainsMinutes").GetInteger(loaded.idleSuspendMainsMinutes));
    SanitizeIdleMinutes(loaded.idleDimMinutes, loaded.idleSuspendBatteryMinutes, loaded.idleSuspendMainsMinutes);
    loaded.toolAppsOnTaskbar = root.Get("toolAppsOnTaskbar").GetBoolean(loaded.toolAppsOnTaskbar);
    const std::string toolOrder = root.Get("toolOrder").GetString(loaded.toolOrder);
    if (IsToolOrder(toolOrder)) loaded.toolOrder = toolOrder;
    const JSONValue& uses = root.Get("toolUses");
    for (size_t i = 0; i < uses.GetSize(); ++i) {
        const JSONValue& entry = uses.At(i);
        if (!entry.IsObject()) continue;
        ToolUse tool;
        tool.id = entry.Get("id").GetString();
        tool.uses = std::max(0, static_cast<int>(entry.Get("uses").GetInteger(0)));
        const bool known = std::any_of(loaded.toolUses.begin(), loaded.toolUses.end(),
                                       [&tool](const ToolUse& t) { return t.id == tool.id; });
        if (!tool.id.empty() && !known) loaded.toolUses.push_back(std::move(tool));   // once each
    }
    loaded.lookMigrated = root.Get("lookMigrated").GetBoolean(false);
    const JSONValue& hidden = root.Get("hiddenInfoItems");
    for (size_t i = 0; i < hidden.GetSize(); ++i) {
        loaded.SetShowsInfoItem(hidden.At(i).GetString(), false);   // once each
    }
    const JSONValue& onBar = root.Get("trayOnBar");
    for (size_t i = 0; i < onBar.GetSize(); ++i) {
        loaded.SetTrayIconOnBar(onBar.At(i).GetString(), true);   // once each
    }
    const JSONValue& clockJson = root.Get("clock");
    if (clockJson.IsObject()) {
        ClockSettings& clock = loaded.clock;
        const std::string design = clockJson.Get("design").GetString(clock.design);
        if (ClockSettings::IsDesign(design)) clock.design = design;
        clock.seconds = clockJson.Get("seconds").GetBoolean(clock.seconds);
        const std::string hours = clockJson.Get("hours").GetString(clock.hours);
        if (ClockSettings::IsHours(hours)) clock.hours = hours;
        const std::string date = clockJson.Get("date").GetString(clock.date);
        if (ClockSettings::IsDate(date)) clock.date = date;
        const std::string weekday = clockJson.Get("weekday").GetString(clock.weekday);
        if (ClockSettings::IsWeekday(weekday)) clock.weekday = weekday;
    } else {
        // A file from before the clock had settings of its own.
        loaded.clock = ClockSettings::FromStyle(root.Get("clockStyle").GetString());
    }
    const std::string theme = root.Get("theme").GetString(loaded.theme);
    if (IsTheme(theme)) loaded.theme = theme;
    const std::string drop = root.Get("dropFilesOn").GetString(loaded.dropFilesOn);
    if (IsDropTarget(drop)) loaded.dropFilesOn = drop;
    const JSONValue& icons = root.Get("desktopIcons");
    if (icons.IsObject()) {
        for (const auto& [name, at] : icons.GetMembers()) {
            if (!at.IsObject() || name.empty()) continue;
            IconPlace place;
            place.x = std::max(0.0f, static_cast<float>(at.Get("x").GetNumber(0)));
            place.y = std::max(0.0f, static_cast<float>(at.Get("y").GetNumber(0)));
            loaded.desktopIcons[name] = place;
        }
    }
    const int desktops = static_cast<int>(root.Get("virtualDesktops").GetInteger(loaded.virtualDesktops));
    loaded.virtualDesktops = std::clamp(desktops, 1, 9);
    loaded.stickerboardVisible = root.Get("stickerboardVisible").GetBoolean(false);
    const JSONValue& notes = root.Get("stickers");
    if (notes.IsArray()) {
        for (size_t i = 0; i < notes.GetSize(); ++i) {
            const JSONValue& note = notes.At(i);
            if (!note.IsObject()) continue;
            Sticker s;
            s.id = note.Get("id").GetString();
            if (s.id.empty()) s.id = loaded.NewStickerId();
            s.text = note.Get("text").GetString();
            s.x = static_cast<float>(note.Get("x").GetNumber(s.x));
            s.y = static_cast<float>(note.Get("y").GetNumber(s.y));
            s.width = static_cast<float>(note.Get("width").GetNumber(s.width));
            s.height = static_cast<float>(note.Get("height").GetNumber(s.height));
            s.color = note.Get("color").GetString(s.color);
            loaded.stickers.push_back(std::move(s));
        }
    }
    const JSONValue& board = root.Get("categoryBoard");
    if (board.IsObject()) {
        CategoryBoardSettings& cb = loaded.categoryBoard;
        cb.visible = board.Get("visible").GetBoolean(false);
        cb.design = board.Get("design").GetString(cb.design);
        const std::string display = board.Get("display").GetString(cb.display);
        if (display == "text" || display == "thumbnail" || display == "row") cb.display = display;
        const std::string preview = board.Get("hoverPreview").GetString(cb.hoverPreview);
        if (preview == "small" || preview == "medium" || preview == "large") cb.hoverPreview = preview;
        cb.x = static_cast<float>(board.Get("x").GetNumber(cb.x));
        cb.y = static_cast<float>(board.Get("y").GetNumber(cb.y));
        cb.width = static_cast<float>(board.Get("width").GetNumber(cb.width));
        cb.height = static_cast<float>(board.Get("height").GetNumber(cb.height));
        const JSONValue& kanban = board.Get("board");
        if (kanban.IsObject()) cb.board = JSON::Serialize(kanban);
    }
    const JSONValue& widgetsJson = root.Get("widgets");
    if (widgetsJson.IsObject()) {
        WidgetSettings& ws = loaded.widgets;
        ws.weatherOnBar = widgetsJson.Get("weatherOnBar").GetBoolean(ws.weatherOnBar);
        ws.placeName = widgetsJson.Get("placeName").GetString();
        const double latitude = widgetsJson.Get("latitude").GetNumber(0);
        const double longitude = widgetsJson.Get("longitude").GetNumber(0);
        if (latitude < -90 || latitude > 90 || longitude < -180 || longitude > 180) ws.placeName.clear();
        else {
            ws.latitude = latitude;
            ws.longitude = longitude;
        }
        const std::string units = widgetsJson.Get("units").GetString(ws.units);
        if (units == "metric" || units == "imperial") ws.units = units;
        const int refresh = static_cast<int>(widgetsJson.Get("refreshMinutes").GetInteger(ws.refreshMinutes));
        ws.refreshMinutes = std::clamp(refresh, 10, 240);
        ws.boardVisible = widgetsJson.Get("boardVisible").GetBoolean(false);
        const std::string source = widgetsJson.Get("stocksSource").GetString(ws.stocksSource);
        if (WidgetSettings::IsStocksSource(source)) ws.stocksSource = source;
        ws.stocksKeyStamp = static_cast<int>(widgetsJson.Get("stocksKeyStamp").GetInteger(0));
        const JSONValue& cards = widgetsJson.Get("board");
        if (cards.IsArray()) {
            // The file's cards, not the defaults: an empty board stays empty.
            ws.board.clear();
            ws.firstBoard = widgetsJson.Get("firstBoard").GetBoolean(false);
            for (const JSONValue& card : cards.GetElements()) {
                const std::string kind = card.Get("kind").GetString();
                if (!WidgetSettings::IsWidgetKind(kind)) continue;   // a newer desktop's kind
                DesktopWidget& w = ws.AddWidget(kind);
                const std::string id = card.Get("id").GetString();
                if (!id.empty() && !ws.FindWidget(id)) w.id = id;
                w.feed = card.Get("feed").GetString();
                for (const JSONValue& symbol : card.Get("symbols").GetElements()) {
                    const std::string text = symbol.GetString();
                    if (!text.empty()) w.symbols.push_back(text);
                }
                const std::string display = card.Get("display").GetString();
                if (WidgetSettings::IsWidgetDisplay(kind, display)) w.display = display;
                w.seconds = card.Get("seconds").GetBoolean(true);
                const std::string period = card.Get("period").GetString();
                if (WidgetSettings::IsEarthPeriod(period)) w.period = period;
                if (kind == "currencies") {
                    const std::string base = card.Get("base").GetString();
                    if (WidgetSettings::IsCurrencyCode(base)) w.base = base;
                    w.symbols.erase(std::remove_if(w.symbols.begin(), w.symbols.end(),
                                                   [](const std::string& code) {
                                                       return !WidgetSettings::IsCurrencyCode(code);
                                                   }),
                                    w.symbols.end());
                    const double amount = card.Get("amount").GetNumber(1);
                    if (amount >= 0 && amount <= WidgetSettings::kMaxAmount) w.amount = amount;
                }
                if (kind == "radio") {
                    w.station = card.Get("station").GetString();
                    w.stationName = card.Get("stationName").GetString();
                    w.stationId = card.Get("stationId").GetString();
                    w.country = card.Get("country").GetString();
                    w.language = card.Get("language").GetString();
                    w.search = card.Get("search").GetString();
                    const double volume = card.Get("volume").GetNumber(w.volume);
                    if (volume >= 0 && volume <= 1) w.volume = static_cast<float>(volume);
                }
                // A place or size out of reason (a hand-edited file) is dropped.
                const float x = static_cast<float>(card.Get("x").GetNumber(-1));
                const float y = static_cast<float>(card.Get("y").GetNumber(-1));
                if (x >= 0 && y >= 0 && x < 100000 && y < 100000) {
                    w.x = x;
                    w.y = y;
                }
                const float width = static_cast<float>(card.Get("width").GetNumber(0));
                const float height = static_cast<float>(card.Get("height").GetNumber(0));
                if (width > 0 && width < 10000) w.width = width;
                if (height > 0 && height < 10000) w.height = height;
                if (kind == "weather" && card.Get("ownPlace").GetBoolean(false)) {
                    w.ownPlace = true;
                    const double north = card.Get("latitude").GetNumber(0);
                    const double east = card.Get("longitude").GetNumber(0);
                    if (north >= -90 && north <= 90 && east >= -180 && east <= 180) {
                        w.placeName = card.Get("placeName").GetString();
                        w.latitude = north;
                        w.longitude = east;
                    }
                }
            }
        }
    }
    const JSONValue& startup = root.Get("startWithDesktop");
    if (startup.IsArray()) {
        // The file's list, not the defaults: an empty one means none.
        loaded.startWithDesktop.clear();
        for (size_t i = 0; i < startup.GetSize(); ++i) loaded.SetStartsWithDesktop(startup.At(i).GetString(), true);
    }
    // A file written before a default was introduced gets it once; the file
    // then records that, and unticking it holds.
    const int applied = static_cast<int>(root.Get("startupDefaults").GetInteger(0));
    if (applied < 1) loaded.SetStartsWithDesktop("UltraNotifications", true);
    if (applied < 2) loaded.SetStartsWithDesktop("UltraSnip", true);
    loaded.startupDefaults = std::max(applied, kStartupDefaults);
    const JSONValue& pinned = root.Get("pinnedApps");
    if (pinned.IsArray()) {
        for (size_t i = 0; i < pinned.GetSize(); ++i) {
            const std::string key = pinned.At(i).GetString();
            if (!key.empty()) loaded.SetPinned(key, true);
        }
    }
    // A file from before 0.18.0 has the window's view then as "appsView":
    // its tree is the tree display now.
    if (!root.Contains("appsDisplay") && root.Get("appsView").GetString("") == "tree") loaded.appsDisplay = "tree";
    const std::string display = root.Get("appsDisplay").GetString(loaded.appsDisplay);
    if (display == "cards" || display == "groups" || display == "tree") loaded.appsDisplay = display;
    loaded.appsIconPlate = root.Get("appsIconPlate").GetBoolean(loaded.appsIconPlate);
    const std::string cardStyle = root.Get("appsCardStyle").GetString(loaded.appsCardStyle);
    if (cardStyle == "classic" || cardStyle == "boxed") loaded.appsCardStyle = cardStyle;
    const int heading = static_cast<int>(root.Get("appsCardHeadingSize").GetInteger(loaded.appsCardHeadingSize));
    loaded.appsCardHeadingSize = std::clamp(heading, kAppsCardHeadingMin, kAppsCardHeadingMax);
    const int split = static_cast<int>(root.Get("appsSplitAbove").GetInteger(loaded.appsSplitAbove));
    loaded.appsSplitAbove = split <= 0 ? 0 : std::clamp(split, 2, 50);
    const int shown = static_cast<int>(root.Get("recentAppsShown").GetInteger(loaded.recentAppsShown));
    loaded.recentAppsShown = std::clamp(shown, 1, 24);
    const JSONValue& recent = root.Get("recentApps");
    if (recent.IsArray()) {
        for (size_t i = 0; i < recent.GetSize() && loaded.recentApps.size() < kRecentAppsKept; ++i) {
            const std::string key = recent.At(i).GetString();
            if (!key.empty() && std::find(loaded.recentApps.begin(), loaded.recentApps.end(), key) ==
                                    loaded.recentApps.end()) {
                loaded.recentApps.push_back(key);
            }
        }
    }
    const JSONValue& moves = root.Get("appMoves");
    if (moves.IsObject()) {
        for (const auto& [key, value] : moves.GetMembers()) {
            const std::string group = value.GetString();
            if (!key.empty() && !group.empty()) loaded.appMoves[key] = group;
        }
    }
    // A list of unique, non-empty strings.
    auto readList = [&root](const char* name, std::vector<std::string>& into) {
        const JSONValue& list = root.Get(name);
        if (!list.IsArray()) return;
        for (size_t i = 0; i < list.GetSize(); ++i) {
            const std::string value = list.At(i).GetString();
            if (!value.empty() && std::find(into.begin(), into.end(), value) == into.end()) into.push_back(value);
        }
    };
    readList("hiddenApps", loaded.hiddenApps);
    readList("addedApps", loaded.addedApps);
    const JSONValue& starts = root.Get("appStartOptions");
    if (starts.IsObject()) {
        for (const auto& [key, value] : starts.GetMembers()) {
            if (key.empty() || !value.IsObject()) continue;
            AppStartOptions options;
            options.asAdministrator = value.Get("asAdministrator").GetBoolean(false);
            options.compatibilityMode = value.Get("compatibilityMode").GetString("");
            if (options.Any()) loaded.appStartOptions[key] = options;
        }
    }
    const JSONValue& shortcutsJson = root.Get("shortcuts");
    if (shortcutsJson.IsObject()) {
        for (const auto& [action, value] : shortcutsJson.GetMembers()) {
            if (!value.IsString()) continue;
            const std::string text = value.GetString();
            // "" is a choice, none; a text that is no usable combination is
            // not one, and the action keeps what it comes with.
            const KeyShortcut shortcut = KeyShortcut::Parse(text);
            if (text.empty() || shortcut.IsUsableGlobally()) loaded.shortcuts[action] = shortcut.ToString();
        }
    }
    *this = std::move(loaded);
    return true;
}

const std::vector<ShippedWallpaper>& DesktopSettings::ShippedWallpapers() {
    static const std::vector<ShippedWallpaper> kWallpapers = {
        {"ULTRA OS A", "media/images/desktop/ULTRA OS A.jpg"},
        {"ULTRA OS H", "media/images/desktop/ULTRA OS H.jpg"},
        {"ULTRA OS K", "media/images/desktop/ULTRA OS K.jpg"},
    };
    return kWallpapers;
}

std::string DesktopSettings::WallpaperFile(const std::string& wallpaper) {
    for (const ShippedWallpaper& shipped : ShippedWallpapers()) {
        if (wallpaper != shipped.name && !(wallpaper.empty() && &shipped == &ShippedWallpapers().front())) continue;
        const std::filesystem::path jpeg = PathFromUtf8(GetResourcesDir() + shipped.thumbnail);
        std::filesystem::path avif = jpeg;
        avif.replace_extension(".avif");
        std::error_code ec;
        return PathToUtf8(std::filesystem::is_regular_file(avif, ec) ? avif : jpeg);
    }
    return wallpaper;
}

const std::vector<DesktopLayoutChoice>& DesktopSettings::Layouts() {
    // The labels stay English here; DesktopLayoutLabel translates them.
    static const std::vector<DesktopLayoutChoice> kLayouts = {
        {"bars", "Taskbar and toolbar", "media/images/desktop/layout-bars.svg"},
        {"dock", "Top strip and dock", "media/images/desktop/layout-dock.svg"},
        {"panel", "One panel with labels", "media/images/desktop/layout-panel.svg"},
    };
    return kLayouts;
}

// One Tr literal per text, for the extractor.
std::string DesktopLayoutLabel(const DesktopLayoutChoice& choice) {
    const std::string id = choice.id;
    if (id == "bars") return Tr("Taskbar and toolbar");
    if (id == "dock") return Tr("Top strip and dock");
    if (id == "panel") return Tr("One panel with labels");
    return choice.label;
}

// ===== THE DOCK =====

DockMeasures DockMeasures::Of(const std::string& size) {
    if (size == "large") return {48, 64, 8, 10, 18};
    if (size == "medium") return {32, 46, 5, 8, 14};
    return {};
}

bool DockSettings::IsSize(const std::string& size) {
    return std::any_of(std::begin(kDockSizes), std::end(kDockSizes), [&size](const char* s) { return size == s; });
}

bool DockSettings::IsMagnify(int percent) {
    return percent >= 100 && percent <= 250;
}

bool IsBarShow(const std::string& show) {
    return std::any_of(std::begin(kBarShows), std::end(kBarShows), [&show](const char* s) { return show == s; });
}

std::string DockSizeLabel(const std::string& size) {
    if (size == "large") return Tr("Large icons");
    if (size == "medium") return Tr("Medium icons");
    return Tr("Small icons");
}

std::string DockMagnifyLabel(int percent) {
    if (percent <= 100) return Tr("Icons keep their size");
    return TrF("Icons grow to {0}% under the pointer", percent);
}

std::string BarShowLabel(const std::string& show) {
    if (show == "hide") return Tr("Hide until the pointer is at the edge");
    if (show == "dodge") return Tr("Hide when a window needs the space");
    return Tr("Always visible");
}

// ===== KEYBOARD SHORTCUTS =====

const std::vector<ShortcutAction>& DesktopSettings::ShortcutActions() {
    // The labels stay English here; ShortcutActionLabel translates them.
    static const std::vector<ShortcutAction> kActions = {
        {"apps", "Applications", "Super", true},
        {"switch-windows", "Switch between open windows", "Alt+Tab", true},
        {"clipboard", "Clipboard history", "Super+V", false},
        {"snip", "Snip an area", "Super+Shift+S", false},
        {"lock", "Lock screen", "Super+L", true},
    };
    return kActions;
}

// One Tr literal per text, for the extractor.
std::string ShortcutActionLabel(const ShortcutAction& action) {
    const std::string id = action.id;
    if (id == "apps") return Tr("Applications");
    if (id == "switch-windows") return Tr("Switch between open windows");
    if (id == "clipboard") return Tr("Clipboard history");
    if (id == "snip") return Tr("Snip an area");
    if (id == "lock") return Tr("Lock screen");
    return action.label;
}

std::string DesktopSettings::DefaultShortcut(const std::string& action, bool ownsSession) {
    for (const ShortcutAction& known : ShortcutActions()) {
        if (action == known.id) return known.sessionKey && !ownsSession ? "" : known.shortcut;
    }
    return "";
}

std::string DesktopSettings::Shortcut(const std::string& action, bool ownsSession) const {
    const auto chosen = shortcuts.find(action);
    return chosen != shortcuts.end() ? chosen->second : DefaultShortcut(action, ownsSession);
}

void DesktopSettings::SetShortcut(const std::string& action, const std::string& shortcut, bool ownsSession) {
    if (shortcut == DefaultShortcut(action, ownsSession)) shortcuts.erase(action);
    else shortcuts[action] = shortcut;
}

std::string DesktopSettings::BackwardShortcut(const std::string& shortcut) {
    KeyShortcut back = KeyShortcut::Parse(shortcut);
    if (back.key.empty() || back.shift) return "";
    back.shift = true;
    return back.ToString();
}

std::string DesktopSettings::ShortcutUsedBy(const std::string& shortcut, const std::string& except,
                                            bool ownsSession) const {
    if (shortcut.empty()) return "";
    const std::string back = except == "switch-windows" ? BackwardShortcut(shortcut) : "";
    for (const ShortcutAction& action : ShortcutActions()) {
        if (except == action.id) continue;
        const std::string has = Shortcut(action.id, ownsSession);
        if (has.empty()) continue;
        if (has == shortcut || has == back) return action.id;
        if (std::string(action.id) == "switch-windows" && BackwardShortcut(has) == shortcut) return action.id;
    }
    return "";
}

namespace {

constexpr auto kShortcutsHeldFor = std::chrono::seconds(60);

std::filesystem::path HoldFile(const std::string& settingsPath) {
    return PathFromUtf8(settingsPath + ".shortcuts-held");
}

} // namespace

void DesktopSettings::HoldShortcuts(const std::string& settingsPath, bool hold) {
    if (settingsPath.empty()) return;
    const std::filesystem::path file = HoldFile(settingsPath);
    std::error_code ec;
    if (!hold) {
        std::filesystem::remove(file, ec);
        return;
    }
    std::filesystem::create_directories(file.parent_path(), ec);
    std::ofstream(file, std::ios::trunc) << "UOS-Settings waits for a key combination\n";
}

bool DesktopSettings::ShortcutsHeld(const std::string& settingsPath) {
    if (settingsPath.empty()) return false;
    std::error_code ec;
    const auto stamp = std::filesystem::last_write_time(HoldFile(settingsPath), ec);
    if (ec) return false;
    const auto age = std::filesystem::file_time_type::clock::now() - stamp;
    return age < kShortcutsHeldFor && age > -kShortcutsHeldFor;
}

bool DesktopSettings::IsLayout(const std::string& layout) {
    for (const DesktopLayoutChoice& choice : Layouts()) {
        if (layout == choice.id) return true;
    }
    return false;
}

ScreenBars DesktopSettings::MainBars() const {
    ScreenBars bars;
    bars.layout = layout;
    bars.taskbar = taskbarShown;
    bars.taskbarEdge = taskbarEdge;
    bars.toolbar = toolbarShown;
    bars.toolbarEdge = toolbarEdge;
    return bars;
}

ScreenBars DesktopSettings::BarsOn(const std::string& screen) const {
    if (screen.empty()) return MainBars();
    for (const ScreenBars& bars : screens) {
        if (bars.screen == screen) return bars;
    }
    ScreenBars none;   // a screen nobody gave bars shows the wallpaper alone
    none.screen = screen;
    none.taskbar = false;
    none.toolbar = false;
    return none;
}

void DesktopSettings::SetBarsOn(const ScreenBars& bars) {
    if (bars.screen.empty()) {
        layout = bars.layout;
        taskbarShown = bars.taskbar;
        taskbarEdge = bars.taskbarEdge;
        toolbarShown = bars.toolbar;
        toolbarEdge = bars.toolbarEdge;
        return;
    }
    for (ScreenBars& known : screens) {
        if (known.screen == bars.screen) {
            known = bars;
            return;
        }
    }
    screens.push_back(bars);
}

bool DesktopSettings::IsAppsShown(const std::string& which) {
    return which == "all" || which == "screen";
}

bool DesktopSettings::IsAppOrder(const std::string& order) {
    return order == "automatic" || order == "manual";
}

bool DesktopSettings::IsAppOrderVertical(const std::string& place) {
    return place == "top" || place == "bottom";
}

bool DesktopSettings::IsAppOrderHorizontal(const std::string& place) {
    return place == "right" || place == "left";
}

bool DesktopSettings::LastUsedFirst(bool vertical) const {
    return vertical ? appOrderVertical == "top" : appOrderHorizontal == "left";
}

bool ClockSettings::IsDesign(const std::string& design) {
    UltraCanvas::GaugeClockDesign known;
    return UltraCanvas::GetGaugeClockDesignById(design, known);
}

bool ClockSettings::IsHours(const std::string& hours) {
    return hours == "region" || hours == "24" || hours == "12";
}

bool ClockSettings::IsDate(const std::string& date) {
    return date == "none" || date == "short" || date == "numbers" || date == "year";
}

bool ClockSettings::IsWeekday(const std::string& weekday) {
    return weekday == "none" || weekday == "short" || weekday == "long";
}

ClockSettings ClockSettings::FromStyle(const std::string& style) {
    ClockSettings clock;
    if (style.rfind("digital", 0) == 0) {
        clock.design = "figures";
        clock.seconds = style == "digital-seconds";
    }
    if (style == "analog" || style == "digital" || style == "digital-seconds") clock.date = "none";
    return clock;
}

bool DesktopSettings::IsTheme(const std::string& theme) {
    return theme == "dark" || theme == "light";
}

bool DesktopSettings::IsWallpaperFit(const std::string& fit) {
    return fit == "fill" || fit == "whole" || fit == "stretch";
}

bool DesktopSettings::IsLiveEarth(const std::string& view) {
    return view.empty() || WidgetSettings::IsWidgetDisplay("earth", view);
}

std::string LiveEarthEveryWords(int minutes) {
    switch (minutes) {
        case 10: return Tr("Every 10 minutes");
        case 30: return Tr("Every 30 minutes");
        case 60: return Tr("Every hour");
        case 180: return Tr("Every 3 hours");
        case 360: return Tr("Every 6 hours");
        case 1440: return Tr("Once a day");
        default: return TrF("Every {0} minutes", minutes);
    }
}

bool DesktopSettings::IsDropTarget(const std::string& target) {
    return target == "board" || target == "desktop";
}

bool DesktopSettings::IsToolOrder(const std::string& order) {
    return order == "use" || order == "fixed";
}

void DesktopSettings::NoteToolUsed(const std::string& id, const std::vector<std::string>& tools) {
    if (id.empty()) return;
    for (const std::string& tool : tools) {
        const bool listed = std::any_of(toolUses.begin(), toolUses.end(),
                                        [&tool](const ToolUse& t) { return t.id == tool; });
        if (!listed) toolUses.push_back(ToolUse{tool, 0});
    }
    auto it = std::find_if(toolUses.begin(), toolUses.end(), [&id](const ToolUse& t) { return t.id == id; });
    if (it == toolUses.end()) it = toolUses.insert(toolUses.end(), ToolUse{id, 0});
    ++it->uses;
    long long total = 0;
    for (const ToolUse& tool : toolUses) total += tool.uses;
    if (total > kToolUsesHalved) {
        for (ToolUse& tool : toolUses) tool.uses /= 2;
    }
    // Up past each tool it has clearly overtaken.
    size_t at = static_cast<size_t>(it - toolUses.begin());
    while (at > 0) {
        const int above = toolUses[at - 1].uses;
        if (toolUses[at].uses <= above + std::max(1, above / 10)) break;
        std::swap(toolUses[at - 1], toolUses[at]);
        --at;
    }
}

std::vector<std::string> DesktopSettings::OrderTools(const std::vector<std::string>& tools) const {
    if (toolOrder != "use") return tools;
    std::vector<std::string> order;
    for (const ToolUse& tool : toolUses) {
        if (std::find(tools.begin(), tools.end(), tool.id) != tools.end()) order.push_back(tool.id);
    }
    for (const std::string& id : tools) {
        if (std::find(order.begin(), order.end(), id) == order.end()) order.push_back(id);
    }
    return order;
}

namespace {
// "UltraToDo", "UltraToDo.exe" -> "ultratodo"
std::string BareClass(const std::string& appClass) {
    std::string name;
    for (const char c : appClass) name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (name.size() > 4 && name.compare(name.size() - 4, 4, ".exe") == 0) name.resize(name.size() - 4);
    return name;
}
} // namespace

bool DesktopSettings::IsToolApplication(const std::string& appClass) {
    const std::string name = BareClass(appClass);
    return name == "ultraclipboard" || name == "ultrasnip" || name == "ultratodo";
}

bool DesktopSettings::IsToDoBoard(const std::string& appClass, const std::string& title) {
    static const std::string board = "UltraToDo";
    if (BareClass(appClass) != "ultratodo" || title.size() < board.size()) return false;
    if (title.compare(title.size() - board.size(), board.size(), board) != 0) return false;
    // Nothing in front of it, or the count.
    return title.size() == board.size() || (title.front() == '(' && title.find(") " + board) != std::string::npos);
}

void DesktopSettings::NoteAppStarted(const std::string& key) {
    if (key.empty()) return;
    recentApps.erase(std::remove(recentApps.begin(), recentApps.end(), key), recentApps.end());
    recentApps.insert(recentApps.begin(), key);
    if (recentApps.size() > kRecentAppsKept) recentApps.resize(kRecentAppsKept);
}

bool DesktopSettings::IsPinned(const std::string& key) const {
    return std::find(pinnedApps.begin(), pinnedApps.end(), key) != pinnedApps.end();
}

const std::vector<StartupProgram>& DesktopSettings::StartupPrograms() {
    static const std::vector<StartupProgram> programs = {
        {"ChatCube", "org.ultraos.chatcube", "ChatCube - messages arrive while its window is closed",
         "ChatCube", "--minimized", false},
        {"UltraMail", "org.ultraos.ultramail", "UltraMail - new mail is fetched and counted on the mail icon",
         "UltraMail", "--minimized", false},
        {"UltraClipboard", "org.ultraos.ultraclipboard",
         "UltraClipboard - no window: opens at once from the clipboard panel",
         "UltraClipboard", "--background", false},
        {"UltraNotifications", "org.ultraos.ultranotifications",
         "UltraNotifications - no window: counts the unread on the bell, opens at once",
         "UltraNotifications", "--background", false},
        {"UltraSnip", "org.ultraos.ultrasnip",
         "UltraSnip - no window: the Print Screen key snips, the screenshot button opens at once",
         "UltraSnip", "--background", false},
        {"StickerBoard", "", "Sticker board - made ready unseen: shows at once, the thumbnails made",
         "Sticker board", "", true},
    };
    return programs;
}

// The tables above stay English (keys, defaults); the translation is looked
// up here, one Tr literal per text for the extractor.
std::string StartupProgramLabel(const StartupProgram& program) {
    const std::string key = program.program;
    if (key == "ChatCube") return Tr("ChatCube - messages arrive while its window is closed");
    if (key == "UltraMail") return Tr("UltraMail - new mail is fetched and counted on the mail icon");
    if (key == "UltraClipboard") return Tr("UltraClipboard - no window: opens at once from the clipboard panel");
    if (key == "UltraNotifications") {
        return Tr("UltraNotifications - no window: counts the unread on the bell, opens at once");
    }
    if (key == "UltraSnip") {
        return Tr("UltraSnip - no window: the Print Screen key snips, the screenshot button opens at once");
    }
    if (key == "StickerBoard") return Tr("Sticker board - made ready unseen: shows at once, the thumbnails made");
    return program.label;
}

std::string StartupProgramName(const StartupProgram& program) {
    if (std::string(program.program) == "StickerBoard") return Tr("Sticker board");
    return program.name;
}

std::string InfoItemLabel(const InfoItem& item) {
    const std::string id = item.id;
    if (id == "mail") return Tr("Email - the unread count from UltraMail");
    if (id == "chat") return Tr("Chat - the unread messages from ChatCube");
    if (id == "notifications") return Tr("Notifications - the unread count from UltraNotifications");
    if (id == "lan") return Tr("Internet / LAN - the link");
    if (id == "usb") return Tr("USB - the devices attached");
    if (id == "keyboard") return Tr("Keyboard - the layout");
    if (id == "webcam") return Tr("Webcam - lit while it is in use");
    if (id == "mic") return Tr("Microphone - lit while it is in use");
    if (id == "speaker") return Tr("Loudspeaker - the volume");
    if (id == "battery") return Tr("Battery");
    if (id == "tasks") return Tr("Task Manager");
    if (id == "tray") return Tr("Other programs' tray icons");
    return item.label;
}

std::string InfoItemTitle(const std::string& id) {
    if (id == "mail") return Tr("Email");
    if (id == "chat") return Tr("Chat");
    if (id == "notifications") return Tr("Notifications");
    if (id == "lan") return Tr("Internet / LAN");
    if (id == "vpn") return Tr("VPN");
    if (id == "bluetooth") return Tr("Bluetooth");
    if (id == "wifi") return Tr("Wi-Fi");
    if (id == "usb") return Tr("USB");
    if (id == "keyboard") return Tr("Keyboard");
    if (id == "webcam") return Tr("Webcam");
    if (id == "mic") return Tr("Microphone");
    if (id == "speaker") return Tr("Loudspeaker");
    if (id == "battery") return Tr("Battery");
    if (id == "tasks") return Tr("Task Manager");
    if (id == "tray") return Tr("Other programs' tray icons");
    return std::string();
}

bool DesktopSettings::StartsWithDesktop(const std::string& program) const {
    return std::find(startWithDesktop.begin(), startWithDesktop.end(), program) != startWithDesktop.end();
}

void DesktopSettings::SetStartsWithDesktop(const std::string& program, bool start) {
    // Only the programs that can be started this way.
    bool known = false;
    for (const StartupProgram& candidate : StartupPrograms()) known = known || program == candidate.program;
    if (!known) return;
    const bool already = StartsWithDesktop(program);
    if (start && !already) startWithDesktop.push_back(program);
    if (!start && already) {
        startWithDesktop.erase(std::remove(startWithDesktop.begin(), startWithDesktop.end(), program),
                               startWithDesktop.end());
    }
}

const std::vector<InfoItem>& DesktopSettings::InfoItems() {
    static const std::vector<InfoItem> items = {
        {"mail", "Email - the unread count from UltraMail"},
        {"chat", "Chat - the unread messages from ChatCube"},
        {"notifications", "Notifications - the unread count from UltraNotifications"},
        {"lan", "Internet / LAN - the link"},
        {"vpn", "VPN"},
        {"bluetooth", "Bluetooth"},
        {"wifi", "Wi-Fi"},
        {"usb", "USB - the devices attached"},
        {"keyboard", "Keyboard - the layout"},
        {"webcam", "Webcam - lit while it is in use"},
        {"mic", "Microphone - lit while it is in use"},
        {"speaker", "Loudspeaker - the volume"},
        {"battery", "Battery"},
        {"tasks", "Task Manager"},
        {"tray", "Other programs' tray icons"},
    };
    return items;
}

bool DesktopSettings::ShowsInfoItem(const std::string& id) const {
    return std::find(hiddenInfoItems.begin(), hiddenInfoItems.end(), id) == hiddenInfoItems.end();
}

void DesktopSettings::SetShowsInfoItem(const std::string& id, bool shown) {
    const bool showing = ShowsInfoItem(id);
    if (shown && !showing) {
        hiddenInfoItems.erase(std::remove(hiddenInfoItems.begin(), hiddenInfoItems.end(), id),
                              hiddenInfoItems.end());
    }
    if (!shown && showing && !id.empty()) hiddenInfoItems.push_back(id);
}

bool DesktopSettings::TrayIconOnBar(const std::string& program) const {
    return std::find(trayOnBar.begin(), trayOnBar.end(), program) != trayOnBar.end();
}

void DesktopSettings::SetTrayIconOnBar(const std::string& program, bool onBar) {
    if (program.empty()) return;
    const bool already = TrayIconOnBar(program);
    if (onBar && !already) trayOnBar.push_back(program);
    if (!onBar && already) trayOnBar.erase(std::remove(trayOnBar.begin(), trayOnBar.end(), program), trayOnBar.end());
}

std::string DesktopSettings::TrayProgram(const std::string& appClass, const std::string& tooltip) {
    return !appClass.empty() ? appClass : tooltip;
}

void DesktopSettings::SetPinned(const std::string& key, bool pinned) {
    if (key.empty()) return;
    const bool already = IsPinned(key);
    if (pinned && !already) pinnedApps.push_back(key);
    if (!pinned && already) {
        pinnedApps.erase(std::remove(pinnedApps.begin(), pinnedApps.end(), key), pinnedApps.end());
    }
}

Sticker* DesktopSettings::FindSticker(const std::string& id) {
    for (Sticker& s : stickers) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

void DesktopSettings::RemoveSticker(const std::string& id) {
    stickers.erase(std::remove_if(stickers.begin(), stickers.end(),
                                  [&id](const Sticker& s) { return s.id == id; }),
                   stickers.end());
}

std::string DesktopSettings::NewStickerId() const {
    int next = 1;
    for (;;) {
        const std::string candidate = "note" + std::to_string(next);
        bool taken = false;
        for (const Sticker& s : stickers) {
            if (s.id == candidate) { taken = true; break; }
        }
        if (!taken) return candidate;
        ++next;
    }
}

// ===== THE WIDGETS =====

bool WidgetSettings::IsWidgetKind(const std::string& kind) {
    return kind == "weather" || kind == "news" || kind == "stocks" || kind == "clock" || kind == "system" ||
           kind == "memory" || kind == "air" || kind == "ultranews" || kind == "indexes" ||
           kind == "commodities" || kind == "currencies" || kind == "earth" || kind == "co2" || kind == "radio";
}

bool WidgetSettings::IsCurrencyCode(const std::string& code) {
    return (code.size() == 3 || code.size() == 4) && std::all_of(code.begin(), code.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
}

bool WidgetSettings::IsWidgetDisplay(const std::string& kind, const std::string& display) {
    if (kind == "indexes" || kind == "commodities" || kind == "currencies") {
        return display == "values" || display == "graphs";
    }
    if (kind == "earth") {
        return display == "sea" || display == "rain" || display == "earth" || display == "americas" ||
               display == "europe" || display == "europe-globe" || display == "europe-closeup" ||
               display == "india" || display == "asia" || display == "asia-globe";
    }
    if (kind == "co2") return display == "history" || display == "recent";
    if (kind == "news") return display == "short" || display == "full" || display == "summary";
    if (kind == "clock") return ClockSettings::IsDesign(display);
    return false;
}

bool WidgetSettings::IsEarthPeriod(const std::string& period) {
    return period == "day" || period == "week" || period == "month";
}

std::string WidgetSettings::DefaultDisplay(const std::string& kind) {
    if (kind == "indexes" || kind == "commodities" || kind == "currencies") return "values";
    if (kind == "earth") return "sea";
    if (kind == "co2") return "history";
    if (kind == "news") return "summary";
    if (kind == "clock") return "classic";
    return {};
}

bool WidgetSettings::IsStocksSource(const std::string& source) {
    return source == "yahoo" || source == "finnhub";
}

namespace {

constexpr const char* kStocksKeyAccount = "finnhub";

// <the desktop's settings folder>/Widgets: the vault file and its device key.
UltraVault::DeviceKeyVault WidgetVault() {
    const fs::path folder = UltraCanvas::UltraCanvasDesktopSettingsFolder();
    if (folder.empty()) return {};
    return UltraVault::DeviceKeyVault(PathToUtf8(folder / "Widgets"),
                                      UltraVault::DeviceKeyVaultProfile{"widgets.vault", "ultraos.desktop.widgets."});
}

std::string VaultError(const UltraVault::DeviceKeyVault& vault) {
    return TrF("The key vault could not be opened: {0}",
               UltraVault::DeviceKeyVault::DescribeUnlockStatus(vault.GetLastUnlockStatus()));
}

} // namespace

bool LoadStocksKey(std::string& key, std::string* error) {
    key.clear();
    UltraVault::DeviceKeyVault vault = WidgetVault();
    // No vault yet: no key, and nothing to create just to say so.
    if (vault.GetDirectory().empty() || !vault.Exists()) return true;
    bool found = false;
    if (!vault.Use([&](UltraVault::DeviceKeyVault& v) { found = v.Retrieve(kStocksKeyAccount, key); })) {
        if (error) *error = VaultError(vault);
        return false;
    }
    if (!found) key.clear();
    return true;
}

bool SaveStocksKey(const std::string& key, std::string* error) {
    UltraVault::DeviceKeyVault vault = WidgetVault();
    if (vault.GetDirectory().empty()) {
        if (error) *error = Tr("There is no settings folder to keep the key in.");
        return false;
    }
    if (key.empty() && !vault.Exists()) return true;   // nothing stored, nothing to remove
    bool stored = true;
    if (!vault.Use([&](UltraVault::DeviceKeyVault& v) {
            if (key.empty()) v.Remove(kStocksKeyAccount);
            else stored = v.Store(kStocksKeyAccount, key);
        })) {
        if (error) *error = VaultError(vault);
        return false;
    }
    if (!stored && error) *error = Tr("The key could not be written to the vault.");
    return stored;
}

float WidgetSettings::UsualHeight(const std::string& kind) {
    constexpr std::pair<const char*, float> kHeights[] = {
            {"clock", 320},  {"weather", 432}, {"news", 480},       {"co2", 480},   {"memory", 352},
            {"air", 400},    {"earth", 512},   {"currencies", 464}, {"stocks", 384}, {"ultranews", 240},
            {"indexes", 464}, {"commodities", 512}, {"system", 400}, {"radio", 464}};
    for (const auto& [name, height] : kHeights) {
        if (kind == name) return height;
    }
    return 304;
}

float WidgetSettings::LeastHeight(const std::string& kind) {
    for (const char* list : {"news", "ultranews", "radio", "stocks", "indexes", "commodities", "currencies"}) {
        if (kind == list) return std::min(UsualHeight(kind), 304.0f);   // three prices, five stations
    }
    return UsualHeight(kind);
}

std::vector<DesktopWidget> WidgetSettings::DefaultBoard() {
    // A first board to show what there is, in the order LayOutFirstBoard puts
    // the cards down: on a full-HD screen the clock over the air, the weather
    // over the Earth, the news, the CO2 over the shares and the memory over the
    // exchange rates, with ULTRA OS News in the room that is left. The news feed
    // and the currencies are the reader's own, so they are chosen when the board
    // is first opened.
    std::vector<DesktopWidget> board;
    const auto add = [&board](const char* kind) -> DesktopWidget& {
        DesktopWidget widget;
        widget.id = "widget" + std::to_string(board.size() + 1);
        widget.kind = kind;
        widget.display = DefaultDisplay(kind);
        widget.height = UsualHeight(kind);
        board.push_back(std::move(widget));
        return board.back();
    };
    for (const char* kind : {"clock", "weather", "news", "co2", "memory", "air", "currencies"}) add(kind);
    add("earth").display = "asia";
    add("stocks").symbols = {"AAPL", "MSFT", "NVDA", "SAP.DE", "^GSPC"};
    add("ultranews");
    return board;
}

void WidgetSettings::LayOutFirstBoard(float width, float height) {
    firstBoard = false;
    constexpr float kScrollbar = 16;   // a board longer than the screen shows one
    const float step = kCardWidth + kCardGrid;
    const int columns = std::max(1, static_cast<int>(std::floor((width - kCardGrid - kScrollbar) / step)));
    const float bottom = BoardBottom(height);
    std::vector<float> ends(static_cast<size_t>(columns), kCardGrid);   // where each column's next card goes
    const auto shortest = [&ends]() { return std::min_element(ends.begin(), ends.end()); };
    const auto put = [&](DesktopWidget& w, float tall) {
        const auto column = shortest();
        w.x = kCardGrid + static_cast<float>(column - ends.begin()) * step;
        w.y = *column;
        w.height = tall;
        *column += tall + kCardGrid;
    };
    const auto isLast = [](const DesktopWidget& w) { return w.kind == "ultranews"; };
    // The news and ULTRA OS News scroll, so they take what is left of a column.
    const auto toBottom = [&](const DesktopWidget& w) { return std::max(w.height, bottom - *shortest()); };
    for (DesktopWidget& w : board) {
        if (!isLast(w)) put(w, w.kind == "news" ? toBottom(w) : w.height);
    }
    for (const char* kind : {"indexes", "commodities", "system"}) {
        if (const float tall = UsualHeight(kind); *shortest() + tall <= bottom) put(AddWidget(kind), tall);
    }
    for (DesktopWidget& w : board) {
        if (isLast(w)) put(w, toBottom(w));
    }
}

float WidgetSettings::BoardBottom(float height) { return std::floor((height - kCardGrid) / kCardGrid) * kCardGrid; }

WidgetSettings::CardRect WidgetSettings::FindPlace(const std::vector<CardRect>& taken, float cardWidth, float usual,
                                                   float least, float width, float height) {
    const float bottom = BoardBottom(height);
    // How much is free downwards from a point for a card this wide, the gap round each card left.
    const auto room = [&](float x, float y) {
        float free = std::numeric_limits<float>::max();
        for (const CardRect& r : taken) {
            if (x >= r.x + r.width + kCardGrid || r.x >= x + cardWidth + kCardGrid) continue;   // beside it
            if (y >= r.y + r.height + kCardGrid) continue;                                      // under it
            free = std::min(free, std::max(0.0f, r.y - kCardGrid - y));
        }
        return free;
    };
    float lowest = kCardGrid;   // nothing is taken from here down
    for (const CardRect& r : taken) {
        lowest = std::max(lowest, std::ceil((r.y + r.height + kCardGrid) / kCardGrid) * kCardGrid);
    }
    CardRect first{kCardGrid, lowest, cardWidth, usual};
    CardRect lower{0, 0, cardWidth, 0};
    bool found = false;
    for (float y = kCardGrid; y <= lowest && !found; y += kCardGrid) {
        for (float x = kCardGrid; x + cardWidth + kCardGrid <= width && !found; x += kCardGrid) {
            const float free = room(x, y);
            if (free >= usual) {
                first = {x, y, cardWidth, usual};
                found = true;
            }
            const float inSight = std::floor(std::min({free, bottom - y, usual}) / kCardGrid) * kCardGrid;
            if (inSight > lower.height) lower = {x, y, cardWidth, inSight};
        }
    }
    if (first.y + usual <= bottom) return first;
    return lower.height >= least ? lower : first;
}

DesktopWidget* WidgetSettings::FindWidget(const std::string& id) {
    for (DesktopWidget& w : board) {
        if (w.id == id) return &w;
    }
    return nullptr;
}

DesktopWidget& WidgetSettings::AddWidget(const std::string& kind) {
    int n = static_cast<int>(board.size()) + 1;
    while (FindWidget("widget" + std::to_string(n))) ++n;
    DesktopWidget w;
    w.id = "widget" + std::to_string(n);
    w.kind = kind;
    w.display = DefaultDisplay(kind);
    board.push_back(std::move(w));
    return board.back();
}

void WidgetSettings::RemoveWidget(const std::string& id) {
    board.erase(std::remove_if(board.begin(), board.end(), [&](const DesktopWidget& w) { return w.id == id; }),
                board.end());
}

} // namespace UltraDesktop

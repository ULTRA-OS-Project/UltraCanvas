// Apps/UltraDesktop/ui/UltraDesktopWindow.h
// The ULTRA OS desktop: one screen-sized window per screen at the bottom of
// the stack, holding the wallpaper and that screen's bars - the taskbar and
// the toolbar with the clock, the desktop organiser and the info panel - each
// shown or not and on the edge the settings name (DesktopSettings::BarsOn).
// The main screen (the primary monitor) has the notes and the desktop icons.
//
// What belongs to one screen is in a DeskScreen; `at_` is the one in use: the
// one being built or refreshed (ForEachScreen), else the one the person last
// did something on (AttachScreen), so a click, a menu and the panel it opens
// are all of the same screen. A function whose name ends in "Here" does its
// work on `at_` alone, its namesake on every screen.
//
// Everything on the bars is an UltraCanvasToolbar item; the groups on one
// bar are joined by UltraCanvasWaveSeparator; what the items show comes from
// UltraCanvasDesktopShell (windows, desktops, device activity, notices) and
// what they do goes back through it (activate, minimize, switch desktop,
// screenshot, launch). The window itself never touches the window system.
//
// Two background sources feed the bars, both hand over through flags and a
// mutex and are applied on the UI timer: the shell monitor (a window opened
// or closed, the active window or the current desktop changed) and the
// device poll (every two seconds, since a USB and network listing is not
// free).
//
// The clipboard: the desktop records every copy into the persistent history
// (UltraCanvasClipboardHistory) while it runs, and its clipboard button -
// or Super+V anywhere - opens the quick panel on that history. The
// UltraClipboard application edits the same history. Without a database in
// the build the button shows the framework's in-memory list instead.
//
// It is also the screen for notifications: an UltraCanvasNotificationToastHost
// on the UltraMessage bus draws, in the top-right corner beside the right bar,
// every notification that nothing else draws - on ULTRA OS UltraMessage
// itself is the notification server, so every application's notifications
// (and UltraMail's new mail) would otherwise reach the message feed only.
//
// As the session's shell on Windows (--shell: instead of Explorer) it also
// hosts the notification area - the programs' tray icons sit on the info
// panel, above its services, and their balloons become toasts - its
// settings button offers sign out, restart and shut down, which Explorer's
// Start menu would otherwise, and a tap of the Win key opens the
// Applications window.
// Version: 0.31.0 - the taskbar hides as the dock does (DeskScreen::hidingTaskbar, UltraDesktopHidingBar), chosen
//                  in the Taskbar menu (TaskbarItems); EdgeBar, CheckEdgeBar: the one or the other;
//                  RoomOverWorkArea, FreeWorkArea
// Version: 0.30.0 - the dock is a window of its own (DeskScreen::dock, UltraDesktopDock), its look and when it
//                  is seen in the Dock menu (DockItems); CheckDock: what is in front of it
// Version: 0.29.0 - a drawing or a 3D model as the wallpaper (wallpaperPictures_, TickWallpaperPictures,
//                  DeskScreen::wallpaperSize)
// Version: 0.28.0 - DeskScreen::speakerSymbol: the loudspeaker's item shows a headset while the sound goes to one
// Version: 0.27.0 - ApplyShortcuts, RunShortcut, ShortcutText in place of a member per shortcut
// Version: 0.26.0 - the monitor in use (usedArea_, UseScreenAt, UsePointerScreen, FollowWindow)
// Version: 0.25.0 - ToggleToDoBoard in place of OpenToDo
// Version: 0.24.0 - BuildClock(place), OpenClockSettings, SetClock: the toolbar's clock and its window
// Version: 0.23.1 - the network rates over the time between two readings (pendingAt_, lastActivityAt_)
// Version: 0.23.0 - the live Earth as the background (liveWallpaper_), how a background fits the screen
// Version: 0.20.0 - OpenTrafficPanel, ApplyTrafficIcons removed with the upload and download icons;
//                  traffic_ is the newest rates
// Version: 0.19.0 - a taskbar shows every running application or its own screen's (appsShown):
//                  TaskbarScreens, windowScreens_, CheckWindowScreens
// Version: 0.18.0 - bars on every screen, each screen's own (DeskScreen, ForEachScreen, OpenScreen); the
//                  toolbar on any edge (BuildToolbar, BuildStrip); the running applications ordered by
//                  last use (ArrangeRunning)
// Version: 0.17.0 - a program's number from its desktop notice too (PublishNotice: ChatCube, UltraMail
//                  on every system), on a pinned button while the program has no running one
//                  (UpdatePinnedBadges); the info panel's Chat item (ChatCube's notice)
// Version: 0.16.0 - the running buttons show the number a program puts on its icon (unread messages:
//                  UltraCanvasLauncherCounts, launcherCounts_), in red; the count of windows in grey
// Version: 0.15.0 - SwitchWindows: Alt+Tab's overview of the open windows (UltraDesktopWindowSwitcher),
//                  the most recently used first (recentWindows_), where the desktop owns the session
// Version: 0.14.0 - WatchIdle: the screen dimmed and the computer suspended while nobody is at it,
//                  where the desktop is the one that has to (UltraDesktopIdleWatch.h)
// Version: 0.13.0 - WatchBattery: the battery warnings at two levels
// Version: 0.12.0 - OpenTrayPanel: the other programs' tray icons behind the info bar's "Other" button
// Version: 0.11.1 - InfoItemHeader: an info-bar icon's menu titled with its name, with an on/off switch
// Version: 0.11.0 - the widgets: the weather beside the clock (BuildWeatherItem), the weather
//                  panel, the widget board (ToggleWidgetBoard), widgetHub_ feeding all three
// Version: 0.10.1 - OpenTrafficPanel, traffic_: the download and upload icons open the traffic panel
// Version: 0.10.0 - the layouts: BuildBarsLayout / BuildDockLayout / BuildPanelLayout from shared group builders, PlaceDock, OpenBeside
// Version: 0.9.1 - OpenToDo, SetToolAppsOnTaskbar, OnDesktopButton
// Version: 0.9.0 - files dropped on the wallpaper go to the Sticker board's
//                  "Unsorted" category or into the Desktop folder, shown as
//                  icons (DropFiles, SetDropTarget, UltraDesktopDesktopIcons)
// Version: 0.8.0 - context menus on the wallpaper (wallpaper, theme, the
//                  taskbar's edge, display settings) and on the bars (the
//                  taskbar's edge); a light theme (BarPalette, Bars); the
//                  clock back at the top of the right bar
// Version: 0.7.0 - an application's windows share one taskbar button with a
//                  count; resting the pointer on it shows the windows'
//                  pictures to choose from (UltraDesktopWindowPreviews)
// Version: 0.5.2 - the screenshot button opens UltraSnip (OpenSnip, its menu of
//                  shapes and the recording, Super+Shift+S), the plain capture as the fallback
// Version: 0.6.0 - the Wi-Fi and Bluetooth panels (join, pair, connect),
//                  and the USB, keyboard, webcam, microphone and battery
//                  panels behind the info panel's icons; the USB drives'
//                  "Safely remove"; on a short screen the info panel's items
//                  shrink and the least used fold into a menu (FitInfoPanel);
//                  programs that start with the desktop (StartStartupPrograms)
// Version: 0.5.1 - on X11 the desktop covers the primary monitor and puts
//                  wallpaper windows on the others, as it does as the
//                  Windows shell; panels and toasts follow it, and so does
//                  the desktop itself when the primary moves
// Version: 0.5.0 - the clock and the date, the clock panel; pinned
//                  applications; the volume panel; the lock; sign out,
//                  restart and shut down wherever the platform can; the
//                  Super tap and Super+L on Linux; tray icons' menus
// Version: 0.4.0 - Windows: instead of Explorer - the tray icons, sign out,
//                  restart and shut down, the Win key, every screen
// Version: 0.3.0 - Windows: in place of the Windows desktop and back
// Version: 0.2.0 - the notification toasts
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopBatteryWatch.h"
#include "UltraDesktopIdleWatch.h"
#include "UltraDesktopAppOrder.h"
#include "UltraDesktopSettings.h"
#include "UltraDesktopToolbarClock.h"
#include "UltraDesktopTraffic.h"

#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasTimer.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include "UltraCanvasWindow.h"

#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasNotificationToastHost;
    class UltraCanvasClipboardHistory;
    class UltraCanvasClipboardRecorder;
    class UltraCanvasContainer;
    class UltraCanvasToolbar;
    class UltraCanvasWaveSeparator;
    class UltraCanvasImageElement;
    class UltraCanvasMenu;
    struct MenuItemData;
    class UltraCanvasButton;
    class UltraCanvasLabel;
}

namespace UltraDesktop {

class UltraDesktopAppStarter;
class UltraDesktopClipboardPanel;
class UltraDesktopClockPanel;
class UltraDesktopClockSettings;
class UltraDesktopVolumePanel;
class UltraDesktopTrayPanel;
class UltraDesktopWifiPanel;
class UltraDesktopBluetoothPanel;
class UltraDesktopDevicePanel;
class UltraDesktopStickerboard;
class UltraDesktopDesktopIcons;
class UltraDesktopCategoryBoard;
class UltraDesktopTasksWindow;
class UltraDesktopDock;
class UltraDesktopEdgeBar;
class UltraDesktopHidingBar;
class UltraDesktopPopupPanel;
class UltraDesktopWindowPreviews;
class UltraDesktopWindowSwitcher;
class UltraDesktopWeatherPanel;
class UltraDesktopWidgetBoard;
class UltraDesktopWidgetHub;
class UltraDesktopLiveWallpaper;
class UltraDesktopWallpaperPictures;
class UltraDesktopWallpaper;
struct WeatherPlace;
struct BarPalette;

class UltraDesktopWindow {
public:
    UltraDesktopWindow();
    ~UltraDesktopWindow();

    // `settingsPath` is where the settings are read from and written to; ""
    // keeps them for this session only. `edgeOverride` (from --edge) wins
    // over the file for this run without being written back.
    bool Initialize(const std::string& settingsPath, const TaskbarEdge* edgeOverride);
    void Show();

    // ===== IN PLACE OF THE SYSTEM'S DESKTOP (Windows) =====
    // Started by the sign-in (--session, or just switched over): the desktop
    // closes when the switch is turned off elsewhere - UOS-Settings, the
    // uninstaller, --restore-desktop - so the Windows desktop is back at once.
    void SetSessionDesktop(bool session) { sessionDesktop_ = session; }
    // Started as the session's shell (--shell): Explorer does not run, so
    // the desktop hosts the tray icons and ends the session itself.
    void SetShellSession(bool shell) { shellSession_ = shell; }
    // The settings button's menu: switch over - beside Explorer now, or
    // instead of it from the next sign-in - or back. Back closes the desktop;
    // Explorer's taskbar returns as it was, or Explorer itself starts.
    void UseAsSystemDesktop(UltraCanvas::DesktopReplacement how = UltraCanvas::DesktopReplacement::Beside);
    void SwitchBackToSystemDesktop();

    // ===== WHAT THE BARS DO (also reachable from the windows this opens) =====
    // The ULTRA OS settings button: starts UOS-Settings, the system's settings
    // application, where the desktop has its page (taskbar edge, wallpaper,
    // RAM disc, file manager, virtual desktops).
    // `page`: the UOS-Settings page to open on ("desktop/toolbar").
    void OpenSystemSettings(const std::string& page = std::string());
    // `UltraDesktop --command <name>`: a second start asks the running
    // desktop for one of the things its shortcuts do. How a Wayland
    // compositor's key bindings reach the desktop: no client may take a key
    // there, and wlroots' portal has no GlobalShortcuts, so the binding runs
    // the command (ULTRA OS's session does, Distro/). False for a name
    // IsCommand does not know. UI thread.
    bool RunCommand(const std::string& name);
    // "applications", "clipboard", "snip", "lock", "tasks" or "settings".
    static bool IsCommand(const std::string& name);
    void OpenAppStarter();
    // An application was started from the Apps window or a taskbar pin:
    // first in the Apps window's Recent (DesktopSettings::recentApps).
    void NoteAppStarted(const UltraCanvas::UCDesktopEntry& entry);
    void OpenTasks();
    // The RAM disc button: UltraFiler shows its RAM disc, or opens the New
    // RAM disc dialog when there is none (DesktopSettings::ramDiscPath is
    // kRamDiscFromFiler); a folder set in the settings is opened instead.
    void OpenRamDisc();
    void OpenFiler(const std::string& path = "");
    void TakeScreenshot();
    // UltraSnip with these arguments (--rectangle, --window, --screen,
    // --video); the plain whole-screen capture (TakeScreenshot) when the
    // program is not installed
    void OpenSnip(const std::vector<std::string>& arguments);
    // UltraToDo, from the tool group's button: a board over the work area as
    // the Sticker board and the widgets are, but UltraToDo's own window
    // (UltraToDo --board), which alone keeps the tasks and their reminders.
    void ToggleToDoBoard(bool visible);
    // DesktopSettings::toolAppsOnTaskbar, from the desktop's menu: saved,
    // and the running list re-read.
    void SetToolAppsOnTaskbar(bool shown);
    // The organiser's tools ordered by use (DesktopSettings::toolOrder,
    // toolUses). NoteToolUsed counts a click on a tool's button; the order
    // changes once the pointer has been off the tools for kToolsSettleMs,
    // so a button never moves away from under it (ArrangeTools, from
    // OnTimer), and at once when the organiser is built.
    void NoteToolUsed(const std::string& id);
    void ArrangeTools();
    void WatchToolHover(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& button);
    void SetToolOrder(const std::string& order);
    void ShowScreenshotMenu(int windowX, int windowY);
    // Alt+Tab (+1) and Alt+Shift+Tab (-1): the overview of the open windows
    // opens on the next one (the last one), or an open one moves on.
    void SwitchWindows(int step);
    // The organiser's boards - the notes, the Sticker board, the widget board
    // (ToggleWidgetBoard) - show one at a time: opening one puts the others
    // away (PutAwayOtherBoards), whatever opened it.
    void ToggleStickerboard(bool visible);
    void ToggleCategoryBoard(bool visible);
    void CloseCategoryBoard();   // its own close button's: on whichever screen it is
    // The Sticker board's window: over the work area, below the application
    // that was in front.
    void ShowCategoryBoard();
    // Its window and cards made, not shown ("Start with the desktop").
    void PrepareCategoryBoard();
    // settings_.startWithDesktop: each started unseen (minimized, or with no
    // window) unless running already; the Sticker board made ready.
    void StartStartupPrograms();
    void PlaceCategoryBoard();
    void SwitchToDesktop(int index);
    // A desktop button of the organiser: desktop 1, clicked while on it,
    // shows the wallpaper; any other click switches.
    void OnDesktopButton(int index);
    // The clock's panel (a click on the clock) and the loudspeaker's (a
    // click on the speaker icon).
    void OpenClockPanel();
    // The weather panel beside the bar's weather item (or, from the board,
    // beside the clock).
    void OpenWeatherPanel();
    // The widget board: a page of weather, news, share-price and clock cards
    // over the work area, in a window of its own as the Sticker board is.
    void ToggleWidgetBoard(bool visible);
    void OpenVolumePanel();
    // The info panel's radios: Wi-Fi and Bluetooth, operated from a panel
    // (UltraCanvasWireless).
    void OpenWifiPanel();
    void OpenBluetoothPanel();
    // Opens it (never closes it) - for a pairing a device starts.
    void ShowBluetoothPanel();
    void EnsureBluetoothPanel();
    // The info panel's devices: "usb", "keyboard", "webcam", "mic",
    // "battery" - what is attached or in use, with a way on to
    // DeviceExplorer or the Task Manager.
    void OpenDevicePanel(const std::string& device);
    // Lock the screen - the settings menu's "Lock screen" and Super+L.
    void LockScreen();
    // The taskbar's pinned applications, kept in the settings by key: the
    // program's path, or on Windows the shortcut or the Store application's
    // id - what stays the same across sessions.
    static std::string PinKey(const UltraCanvas::UCDesktopEntry& entry);
    bool IsPinned(const UltraCanvas::UCDesktopEntry& entry) const;
    void SetPinned(const UltraCanvas::UCDesktopEntry& entry, bool pinned);
    // Save the settings object and rebuild the bars from it.
    void ApplySettings();
    // UOS-Settings writes the desktop's settings file from its own process:
    // when the file changed under us, take the settings it owns (edge,
    // wallpaper, RAM disc, file manager, desktops) and rebuild. The sticky
    // notes stay the ones in memory - they are this process's.
    void CheckSettingsFile();

    DesktopSettings& Settings() { return settings_; }
    // The desktop's right-click menu, on the wallpaper and the notes'
    // ground: the wallpaper, the theme, the taskbar's edge, the display
    // settings and the desktop's settings. Window coordinates.
    void ShowDesktopMenu(int windowX, int windowY);
    // Files dropped on the wallpaper (or a desktop icon), at `at` in the
    // work area: onto the Sticker board's "Unsorted" category, which
    // shows, or into the Desktop folder (DesktopSettings::dropFilesOn).
    void DropFiles(const std::vector<std::string>& files, const UltraCanvas::Point2Df& at);
    // "board" or "desktop": where dropped files go; the desktop icons show
    // with "desktop".
    void SetDropTarget(const std::string& target);
    // Dragging desktop icons: the other programs' windows on this desktop
    // are read once when a drag starts, and the drag leaves the desktop as
    // a native file drag when the pointer (window coordinates) is over one.
    void NoteIconDragStart();
    bool PointOverOtherWindow(const UltraCanvas::Point2Di& windowPoint);
    // How many desktops the organiser shows right now: the window manager's
    // count where there is one, the settings' where there is none.
    int DesktopCount() const { return desktopCount_; }
    void SaveSettings();

private:
    // ===== THE SCREENS =====
    struct DeskScreen;
    class ScreenScope;   // `at_` is another screen for the length of a block
    // `work` once on each screen that has a window, with `at_` that screen.
    void ForEachScreen(const std::function<void()>& work);
    // `work` with `at_` the screen in use now, whenever it is called: for a
    // menu's entries, chosen after the pointer may have crossed another
    // screen.
    std::function<void()> OnThisScreen(std::function<void()> work);
    // The screen while it is there, else the main one.
    std::shared_ptr<DeskScreen> ScreenOf(const std::weak_ptr<DeskScreen>& screen) const;
    // Makes a screen with a toolbar the one in use, the current one first:
    // what opens without a click on the toolbar (a toast's action, a phone
    // that starts pairing) opens beside its icon wherever that is.
    void UseToolbarScreen();
    // Changes a screen's bars ("" the main screen's) and applies them.
    void ChangeBars(const std::string& screen, const std::function<void(ScreenBars&)>& change);

    // Starts the file manager (DesktopSettings::filerProgram) with these arguments.
    void LaunchFiler(const std::vector<std::string>& arguments);
    // ===== CONSTRUCTION =====
    // The bars of every screen, anew; BuildScreen: of the one in use.
    void BuildLayout();
    void BuildScreen();
    // The panels the bars open; `all` also those that stay open while the
    // bars are only built anew (a pairing, a device, the clipboard).
    void ClosePanels(bool all);
    void LayoutForSize(float width, float height);
    // Tell the window manager where the bars are, so maximised windows stop short of them.
    void ReserveBarEdges();
    // How far a screen's bars reach in from its edges, in logical px.
    struct EdgeRoom {
        int left = 0, top = 0, right = 0, bottom = 0;
    };
    EdgeRoom RoomOfBars(const ScreenBars& bars) const;
    // ... and what a bar in a window of its own covers of the work area while
    // it is in sight, which the windows do not leave free: the dock, a
    // taskbar that goes out of their way. Nothing for one that shows at the
    // pointer's call alone.
    EdgeRoom RoomOverWorkArea(const ScreenBars& bars) const;
    // The work area of a screen without that, in its window: where the boards
    // go, and a panel that no item of the bars opened.
    UltraCanvas::Rect2Df FreeWorkArea(const DeskScreen& screen) const;
    int  DesiredDesktopCount() const;
    // The layouts (ScreenBars::layout): "bars" - the taskbar and the
    // toolbar, each on its edge; "dock" - a strip along the top and a dock
    // at the screen's foot; "panel" - one panel with words.
    bool DockLayout() const;
    bool PanelLayout() const;
    void BuildBarsLayout();
    void BuildDockLayout();
    void BuildPanelLayout();
    void NameDockItems(const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& group);
    std::string ApplicationName(const UltraCanvas::DesktopWindowInfo& window);
    // The bar of the screen in use that has a window of its own - the dock,
    // the hiding taskbar - or none; opened at its place in the desktop's
    // window, `width` x `height`; and told what the windows do on its screen:
    // one in its place, a program that has the whole screen.
    UltraDesktopEdgeBar* EdgeBar() const;
    void PlaceEdgeBar(int width, int height);
    void CheckEdgeBar();
    // Whether something the running applications' buttons opened is open on
    // the screen in use: its bar stays then (UltraDesktopEdgeBar::staysOpen).
    std::function<bool()> PreviewsOpenHere();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTaskbar(bool vertical);
    // The toolbar: upright, the clock at its head; or lying (BuildStrip),
    // the clock at its right end. `withSystem`: the ULTRA OS settings lead
    // the strip - and Applications, `withApps`.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildToolbar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildStrip(bool withSystem, bool withApps);
    // The groups the layouts are put together from. `clearGround`: the
    // group lies on a ground of its own shape, which shows through.
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> BuildSystemGroup(bool vertical, bool withApps,
                                                                       bool clearGround = false);
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> BuildRunningGroup(bool vertical);
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> BuildPinnedGroup(bool vertical, bool clearGround = false);
    // Sets organiser_ and desktopBar_ (`desktopsApart`: the desktops on a
    // toolbar of their own), info_ and infoRows_ (`rowsApart`: Wi-Fi,
    // Bluetooth, loudspeaker and battery as rows with words).
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> BuildOrganiserGroup(bool vertical, bool desktopsApart);
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> BuildInfoGroup(bool vertical, bool rowsApart);
    // A row of the panel layout: icon, then words, from the left.
    void StyleRowButton(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& button, float width);
    void SizeGroupItems(const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& group, int box, int icon);
    // The info rows' words follow their tooltips ("Wi-Fi: HomeNet").
    void SyncInfoRows();
    // The toolbar an info item is on (info_ or infoRows_), and the item.
    UltraCanvas::UltraCanvasToolbar* InfoBar(const std::string& id) const;
    std::shared_ptr<UltraCanvas::UltraCanvasUIElement> InfoWidget(const std::string& id) const;
    // Opens a bar's panel beside `anchor` (in the window), on the side the
    // layout has room on.
    void OpenBeside(UltraDesktopPopupPanel& panel, const UltraCanvas::Rect2Df& anchor, float lift);
    // The top-right corner, in screen pixels, of a `width` x `height` panel
    // (logical px) beside `anchor`; an empty anchor: the work area's corner.
    UltraCanvas::Point2Di CornerBeside(const UltraCanvas::Rect2Df& anchor, float lift, int width, int height) const;
    // The edge the toolbar's items lie along, which their panels and menus
    // open away from.
    TaskbarEdge ToolbarSide() const;
    // Where a menu of the toolbar opens for a click at `windowX`: to the
    // left of a toolbar on the right, `width` the menu's.
    int ToolbarMenuX(int windowX, int width) const;
    std::vector<UltraCanvas::MenuItemData> LayoutItems();
    std::vector<UltraCanvas::MenuItemData> DockItems();
    void SetLayout(const std::string& screen, const std::string& layout);
    // The bars' colours in the settings' theme (dark or light).
    const BarPalette& Bars() const;
    // The menu entries that move the taskbar to another edge and say when it
    // is seen, and the theme's; shared by the desktop's menu and the bars'.
    std::vector<UltraCanvas::MenuItemData> TaskbarItems();
    std::vector<UltraCanvas::MenuItemData> ThemeItems();
    // A right click on the bars' ground (not on a button): the taskbar's
    // edge, the theme and the desktop's settings.
    void ShowBarMenu(int windowX, int windowY);
    void InstallBarMenu(const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& group);
    void SetTaskbarEdge(const std::string& screen, TaskbarEdge edge);
    void SetTaskbarShow(const std::string& show);   // kBarShows
    // The look of every application ("dark", "light", "system"), written to
    // Appearance.conf; FollowLook rebuilds the bars when the look in force
    // changes, wherever it was changed.
    void SetTheme(const std::string& look);
    void FollowLook();
    // A picture for the wallpaper, through FileLoader's Open dialog.
    void ChooseWallpaper();
    void SetWallpaper(const std::string& path);   // "" = the default picture; ends the live Earth
    // The settings' background on every screen, as it is now.
    void ShowWallpaper();
    std::vector<UltraCanvas::MenuItemData> WallpaperFitItems();
    // The live Earth: which picture, how often a new one, how large.
    std::vector<UltraCanvas::MenuItemData> LiveEarthItems();
    void TickLiveWallpaper();
    void OpenDisplaySettings();
    // The toolbar's clock, white on black (UltraDesktopToolbarClock, as
    // DesktopSettings::clock says), the whole date and time in the tooltip; a
    // left click opens the clock panel, a right click the clock's settings.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildClock(ClockPlace place);
    ClockPlace ClockPlaceHere() const;
    ClockColors BarClockColors() const;
    void UpdateClock();
    void OpenClockSettings();
    // Saves it and shows it on every screen's bar.
    void SetClock(const ClockSettings& clock);
    // The weather beside the clock: its picture over the temperature on the
    // right bar, side by side on the strip and in the panel's head.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildWeatherItem(bool flat);
    void UpdateWeatherItem();
    void UpdateWeatherItemHere();
    void ShowWeatherMenu(int windowX, int windowY);
    void SetWeatherPlace(const WeatherPlace& place);
    void SetWeatherUnits(const std::string& units);
    void SetWeatherOnBar(bool shown);
    void ShowWidgetBoard();
    void PlaceWidgetBoard();
    // A toggle of the organiser ("widgets", "categoryboard", "stickerboard")
    // on every screen.
    void SetToolPressed(const std::string& id, bool pressed);
    // The boards other than `shown` (its toggle's id) hidden, their toggles up.
    void PutAwayOtherBoards(const std::string& shown);
    // The work area of the screen the board of UltraToDo is on, as its
    // command line takes it; "" while the bars have no size.
    std::string ToDoBoardPlace();
    // Starts UltraToDo with `arguments`: a running copy takes them. An alert
    // when it cannot be started and `tell`.
    bool AskToDo(const std::vector<std::string>& arguments, bool tell);
    // The toggle and the other boards, as UltraToDo's board is among the
    // windows (RefreshWindows); and the board again where the bars leave
    // room, from the timer.
    void FollowToDoBoard(const std::vector<UltraCanvas::DesktopWindowInfo>& windows);
    void PlaceToDoBoard();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildWorkArea();
    // The installed applications, read once and again every five minutes:
    // the pins, the running apps' entries and the clipboard panel's targets.
    const std::vector<UltraCanvas::UCDesktopEntry>& Applications();
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> MakeGroup(const std::string& id, bool vertical,
                                                                bool inset, bool clearGround = false);
    std::shared_ptr<UltraCanvas::UltraCanvasButton> AddBarButton(
            const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& group, const std::string& id,
            const std::string& tooltip, const std::string& icon, std::function<void()> onClick);
    std::shared_ptr<UltraCanvas::UltraCanvasButton> AddBarToggle(
            const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& group, const std::string& id,
            const std::string& tooltip, const std::string& icon, const std::string& text,
            std::function<void(bool)> onToggle);
    void StyleBarButton(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& button);
    // Brings a bar's wave to kWaveGap from the icon of `group` next to it:
    // no padding on that side of the group, the wave over the button's margin.
    void TuckAgainstWave(const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& group,
                         const std::shared_ptr<UltraCanvas::UltraCanvasWaveSeparator>& wave,
                         bool vertical, bool waveAfterGroup);
    // The same for buttons of another size: `reach` over the button, the
    // group's padding `pad` across the bar's ends and `side` along it.
    void TuckAgainstWave(const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& group,
                         const std::shared_ptr<UltraCanvas::UltraCanvasWaveSeparator>& wave,
                         bool vertical, bool waveAfterGroup, float reach, float pad, float side);
    std::string IconPath(const std::string& name) const;
    // An application's own icon (media/appicon/<name>), for a button that
    // shows it in its own colours rather than tinted like the bar's glyphs.
    std::string AppIconPath(const std::string& name) const;
    // The settings' wallpaper, else DefaultWallpaperPath.
    std::string WallpaperPath() const;
    // ULTRA OS's own picture (media/images/desktop/ULTRA OS A.avif), else
    // the framework's landscape.
    static std::string DefaultWallpaperPath();
    // The live Earth when it is chosen and there, else WallpaperPath, into
    // `wallpaper`; the landscape when that cannot be read.
    void LoadWallpaper(UltraDesktopWallpaper& wallpaper) const;
    // From the timer: a wallpaper that is a picture made for the screen's size
    // (UltraDesktopWallpaperPictures) is made again for another one.
    void TickWallpaperPictures();

    // ===== LIVE DATA =====
    void OnTimer();
    // The window list applied: RefreshWindows reads it, ShowRunning puts it
    // on the taskbar of the screen in use.
    using WindowsByApplication = std::map<std::string, std::vector<const UltraCanvas::DesktopWindowInfo*>>;
    void RefreshWindows();
    void ShowRunning(const WindowsByApplication& wanted);
    // DesktopSettings::appsShown "screen": the screens as TaskbarOfWindow
    // takes them, the main one first; empty while one taskbar shows every
    // application - by the setting, or because there is only one.
    std::vector<TaskbarScreen> TaskbarScreens() const;
    // A window moved to another screen (nothing tells): its button follows.
    void CheckWindowScreens();
    // The running applications in their order (DesktopSettings::appOrder):
    // by last use, or as they were dragged (runningOrder_). By last use they
    // move only while nobody is on them - the pointer has been off the
    // buttons for kRunningSettleMs and no pictures are open - so a button
    // never leaves from under a click; until then runningPending_.
    void ArrangeRunning();
    void ArrangeRunningHere();
    bool RunningInUse() const;
    // Dragged on one screen: the same order on the others.
    void NoteRunningDragged();
    // The order the bar in use shows, into runningOrder_.
    void KeepShownOrder();
    // The settings' appOrder, its two places and appsShown, taken from
    // UOS-Settings.
    void TakeAppOrder(const DesktopSettings& written);
    // The end of a full, scrolling bar where the application used last is.
    void ShowLastUsed();
    // Running applications that do not fit the bar at the usual spacing move
    // closer together, and when that is not enough get a smaller highlight
    // around their icons; back to normal once they fit again.
    void FitRunningButtons();
    void RefreshDesktops();
    // The battery's icon: its level as a fill, a bolt while charging, green
    // while charging and red from the first warning level down
    // (BatteryLowLevel); only redrawn when that changes.
    void UpdateBatteryIcon(const UltraCanvas::DesktopDeviceActivity& now);
    // The same on the screen in use, for the ones above and below it.
    void RefreshDesktopsHere();
    void ArrangeToolsHere();
    void ApplySpeakerHere();
    void ApplyBatteryHere(const UltraCanvas::DesktopDeviceActivity& now);
    void ApplyNoticesHere(const UltraCanvas::DesktopNotice& mail, const UltraCanvas::DesktopNotice& chat,
                          const UltraCanvas::DesktopNotice& notifications);
    void UpdateFilerButtonHere();
    void UpdatePinnedBadgesHere();
    void UpdateClipboardButtonHere();
    void UpdateSnipTooltipHere();
    void RefreshTrayHere(const std::vector<UltraCanvas::DesktopTrayIcon>& icons, bool others);
    // DesktopSettings::batteryLowPercent, or 25 while that warning is off.
    int BatteryLowLevel() const;
    // The battery warnings (UltraDesktopBatteryWatch.h): every reading goes
    // through WatchBattery, which shows the warning a level calls for - a
    // toast with the level, how long the battery still lasts, what to do
    // and "Battery details...", staying until it is closed; a warning
    // dialog where the build has no toasts - and takes it away once the
    // battery charges. Also with the battery's icon hidden.
    void WatchBattery(const UltraCanvas::DesktopDeviceActivity& now);
    void ShowBatteryWarning(BatteryWarning warning, const UltraCanvas::DesktopDeviceActivity& now);
    void HideBatteryWarnings();
    // While nobody is at the computer (UltraDesktopIdleWatch.h): the
    // screen dimmed after DesktopSettings::idleDimMinutes, the computer
    // suspended after idleSuspendBatteryMinutes / idleSuspendMainsMinutes.
    // StartIdleWatch decides once whether that is the desktop's to do -
    // not beside another desktop's power manager, nor on Windows or macOS
    // (UltraCanvasSystemPower::HasSystemPowerManager), nor where the idle
    // time is not reported - and then serves org.freedesktop.ScreenSaver,
    // so a browser's film keeps the screen on. WatchIdle is the timer's
    // part; DimScreen keeps the brightness it found for RestoreScreen.
    void StartIdleWatch();
    void WatchIdle();
    void DimScreen();
    void RestoreScreen();
    // The battery's icon, badge (unless switched off) and tooltip.
    void ApplyBattery(const UltraCanvas::DesktopDeviceActivity& now);
    // The battery's right-click menu: the percentage badge on or off, the
    // battery panel and "Battery warnings..." (UOS-Settings' Power page). SetBatteryPercentShown saves the choice and shows
    // it at once (DesktopSettings::batteryPercent).
    void ShowBatteryMenu(int windowX, int windowY);
    // A right click on the info panel: "Hide this icon" over a service's
    // icon, "Info bar icons..." (UOS-Settings' page), the theme.
    void ShowInfoBarMenu(int windowX, int windowY, const std::string& itemId);
    void AddInfoBarItems(UltraCanvas::UltraCanvasMenu& menu);
    // The title of an info-bar icon's menu: its name with a switch that
    // shows or hides it; "Info bar" for the space between the icons.
    UltraCanvas::MenuItemData InfoItemHeader(const std::string& itemId);
    // Switches one of the info panel's icons on or off, saves, rebuilds the bars.
    void SetInfoItemShown(const std::string& id, bool shown);
    void SetBatteryPercentShown(bool shown);
    // Keeps the network's rates of a reading (traffic_) and puts the devices
    // on every screen's info panel (ShowDeviceActivity). `before` was read
    // `secondsBetween` earlier.
    void ApplyDeviceActivity(const UltraCanvas::DesktopDeviceActivity& now,
                             const UltraCanvas::DesktopDeviceActivity& before, bool haveBefore,
                             double secondsBetween);
    void ShowDeviceActivity(const UltraCanvas::DesktopDeviceActivity& now);
    void ApplyNotices();
    // The toasts: connected at start, kept clear of the bars wherever the
    // taskbar is.
    void StartNotifications();
    void PlaceNotifications();
    void StartDevicePoll();
    void StopDevicePoll();

    // ===== RUNNING APPS =====
    // One button per application (RunningGroupKey): a click on the button of
    // a single window raises or minimizes it; with several the previews
    // open, and the person picks the window there.
    void OnRunningToggled(const std::string& key, bool on);
    void HoverRunning(const std::string& key);
    void UnhoverRunning(const std::string& key);
    void ShowPreviews(const std::string& key);
    void HidePreviews();
    void SchedulePreviewsClose();
    void StopPreviewTimers();
    void ShowWindowMenu(uint64_t windowId, int windowX, int windowY);
    // An application's button with several windows: its windows, minimize
    // all, close all, pin.
    void ShowGroupMenu(const std::string& key, int windowX, int windowY);
    void ShowPinnedMenu(const UltraCanvas::UCDesktopEntry& entry, int windowX, int windowY);
    // UltraFiler's pinned button stands for its windows, which the running
    // bar leaves out: with none open a click starts UltraFiler, with one it
    // raises or minimizes it, with several the menu of them opens. The menu
    // (also the right click) has a new window, the open ones and close all.
    bool FilerIsUltraFiler() const;
    void OnFilerToggled(bool on);
    void ShowFilerMenu(int windowX, int windowY);
    // The pressed look while an UltraFiler window has the focus, and the
    // count when several are open.
    void UpdateFilerButton();
    void ShowClipboardMenu(int windowX, int windowY);
    void ShowSettingsButtonMenu(int windowX, int windowY);
    // This desktop is the session's own: the shell on Windows, and always
    // on Linux, where there is no other to run beside. Beside Explorer the
    // Win key, Alt+Tab and Win+L are Explorer's.
    bool OwnsSession() const;
    // The shortcuts that reach the desktop from any window
    // (DesktopSettings::shortcuts): starts and stops what has to change so
    // that they are the ones the settings say - at the start, when the
    // settings change, and while UOS-Settings holds them.
    void ApplyShortcuts();
    void RunShortcut(const std::string& action);
    // The combination that works for `action` now, "Super+V"; "" for none:
    // taken away in the settings, or held by another program.
    std::string ShortcutText(const std::string& action) const;
    // The shortcuts named in tooltips and in the clipboard panel.
    void ShowShortcutTexts();
    // UOS-Settings asks for a new combination: the desktop's own go until it
    // has one (DesktopSettings::ShortcutsHeld).
    void CheckShortcutsHeld();
    // The loudspeaker's volume and mute, for the speaker icon's words and
    // marker: read on the device poll's thread now and then, and here after
    // the volume panel changed it.
    void ReadSpeaker();
    // The info panel on a short screen: smaller items, and the least-used
    // services folded into the chevron's menu (kInfoFoldOrder).
    bool CompactInfoPanel() const;
    int InfoButtonSize() const;
    int InfoIconSize() const;
    void FitInfoPanel();
    void ApplySpeaker();
    // Once a second: a session desktop whose switch was turned off closes.
    void CheckDesktopSwitch();
    // Sign out, restart, shut down - asked first.
    void ConfirmEndSession(UltraCanvas::SessionEnd how);

    // ===== EVERY SCREEN =====
    // The main screen's window covers the primary monitor, or the whole
    // screen where the platform tells no monitors apart. Every other monitor
    // has a desktop window of its own with the wallpaper and the bars its
    // settings give it (DesktopSettings::screens, none at first) - beside
    // Explorer only while it is given any, as Explorer's own desktop is
    // there. Followed as monitors come and go, and a window closed (Alt+F4)
    // opens again at the next check. A primary that moves is followed too:
    // the main window is made anew on the new one.
    static UltraCanvas::DesktopScreenInfo DesktopAreaNow(bool& oneOfSeveral);
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> CreateDesktopWindow(const UltraCanvas::DesktopScreenInfo& area,
                                                                        bool oneOfSeveral);
    // From here on what happens in the screen's window makes it the one in
    // use (`at_`).
    void AttachScreen(const std::shared_ptr<DeskScreen>& screen);
    // The monitor at a point of the screen is the one in use: `at_` where the
    // desktop has a window on it, else the main screen, and usedArea_ always.
    void UseScreenAt(int x, int y);
    // The one the mouse pointer is on, for a key pressed in any window; the
    // main screen where the system does not say where the pointer is.
    void UsePointerScreen();
    // A window that was opened over `at_`, onto the monitor in use: beside
    // Explorer that can be one without a window of the desktop's. True when
    // it moved.
    bool BringToUsedScreen(UltraCanvas::UltraCanvasWindowBase* window);
    // A press or a key in another window of the desktop's (the Apps window, a
    // board) makes the monitor that window is on the one in use.
    void FollowWindow(UltraCanvas::UltraCanvasWindowBase* window);
    void FollowPrimaryScreen();
    void CoverOtherScreens();
    // The window and the bars of another screen; `report` says a failure once.
    void OpenScreen(const std::shared_ptr<DeskScreen>& screen, bool report);
    void CloseScreen(const std::shared_ptr<DeskScreen>& screen);
    // A point of the desktop window in use, in logical px, as a screen
    // position in physical px: what the panels beside the bars are placed by.
    int ScreenX(float logicalX) const;
    int ScreenY(float logicalY) const;

    // ===== THE NUMBERS PROGRAMS PUT ON THEIR ICONS =====
    // ChatCube's unread messages, Telegram's: heard on the
    // listener's thread, applied to the running buttons on the UI timer.
    void StartLauncherCounts();
    struct RunningGroup;
    // A running button's badge: the program's own number (red) when it
    // shows one, else how many windows it has when more than one (grey).
    void UpdateRunningBadge(RunningGroup& group);
    // The pinned buttons' badges: the program's number, red, while it has
    // no running button to show it (a program minimised to its tray icon).
    void UpdatePinnedBadges();
    // A program's own number, 0 for none: what it puts on its icon
    // (launcherCounts_) or publishes as a desktop notice (programNotices_),
    // the larger. By its window, its desktop entry, or both; the matching is
    // UltraDesktopProgramNumbers.h.
    int ProgramNumber(const UltraCanvas::DesktopWindowInfo* window, const UltraCanvas::UCDesktopEntry* entry) const;

    // ===== THE NOTIFICATION AREA (the shell session) =====
    void StartTray();
    // The tray icons on the info panel follow the host's list.
    void RefreshTray();
    void ShowTrayBalloon(const UltraCanvas::DesktopTrayIcon& icon);
    // The panel behind the info bar's "Other" button: every tray icon, the
    // ones on the bar and the ones that wait there, each with its switch.
    void OpenTrayPanel();
    // An icon whose program hands its menu over as data (Linux): drawn here.
    void ShowTrayMenu(const std::string& iconId, const std::string& itemId, int windowX, int windowY);

    // ===== CLIPBOARD HISTORY =====
    void StartClipboardHistory();
    // From the bar (beside the button) or Super+V (centred).
    void ToggleClipboardPanel(bool besideButton);
    void ShowClipboardButtonMenu(int windowX, int windowY);
    void CopyHistoryEntry(int64_t entryId);
    void OpenClipboardApplication(const std::vector<std::string>& arguments);
    void SetClipboardRecording(bool on);
    void UpdateClipboardButton();
    void CheckClipboardHistory();

    // ===== STATE =====
    std::string settingsPath_;
    DesktopSettings settings_;
    // The settings file's time stamp as of our own last read or write; a
    // different one means another program wrote it.
    std::filesystem::file_time_type settingsFileTime_{};
    std::chrono::steady_clock::time_point nextSettingsCheck_{};
    // A tool's use changed the order the organiser should show (ArrangeTools
    // is due); the pointer is on a tool's button; when it last left one.
    bool toolsPending_ = false;
    bool toolHovered_ = false;
    std::chrono::steady_clock::time_point toolLeft_{};
    bool sessionDesktop_ = false;
    bool shellSession_ = false;
    std::chrono::steady_clock::time_point nextSwitchCheck_{};
    std::string iconsDir_;

    // The main screen, the others (CoverOtherScreens) and the one in use -
    // never null, though its window may be.
    std::shared_ptr<DeskScreen> main_;
    std::vector<std::shared_ptr<DeskScreen>> others_;
    std::shared_ptr<DeskScreen> at_;
    // The monitor the person last did something on: what is started opens
    // there (SetLaunchScreenProvider). Width 0 until then: the main one.
    UltraCanvas::DesktopScreenInfo usedArea_;
    UltraCanvas::DesktopScreenInfo clipboardScreen_;   // the clipboard panel's
    std::chrono::steady_clock::time_point nextScreenCheck_{};
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> popupMenu_;
    std::shared_ptr<UltraDesktopStickerboard> stickerboard_;
    std::shared_ptr<UltraDesktopDesktopIcons> desktopIcons_;
    int desktopIconTicks_ = 0;
    std::vector<UltraCanvas::Rect2Di> otherWindowRects_;   // NoteIconDragStart
    std::shared_ptr<UltraDesktopCategoryBoard> categoryBoard_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> boardWindow_;
    UltraCanvas::Rect2Di boardRect_;    // where PlaceCategoryBoard last put it
    std::weak_ptr<DeskScreen> boardScreen_;    // the screen it was opened on; the main one until then
    std::shared_ptr<UltraDesktopAppStarter> appStarter_;
    std::shared_ptr<UltraDesktopTasksWindow> tasks_;
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
    // Only with the message centre: without it the host's type is never
    // complete here (a build for Android, MobilePC's).
    std::unique_ptr<UltraCanvas::UltraCanvasNotificationToastHost> toasts_;
#endif

    std::shared_ptr<UltraDesktopClockPanel> clockPanel_;
    std::unique_ptr<UltraDesktopClockSettings> clockSettings_;
    // The widgets: one hub of data for the bar's weather, the weather panel
    // and the board.
    std::unique_ptr<UltraDesktopWidgetHub> widgetHub_;
    std::unique_ptr<UltraDesktopLiveWallpaper> liveWallpaper_;
    std::unique_ptr<UltraDesktopWallpaperPictures> wallpaperPictures_;   // a drawing or a 3D model as the wallpaper
    int widgetListener_ = 0;
    std::shared_ptr<UltraDesktopWeatherPanel> weatherPanel_;
    std::shared_ptr<UltraDesktopWidgetBoard> widgetBoard_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> widgetWindow_;
    UltraCanvas::Rect2Di widgetRect_;   // where PlaceWidgetBoard last put it
    std::weak_ptr<DeskScreen> widgetScreen_;   // the screen it was opened on; the main one until then
    // UltraToDo's board: whether it is open, on which virtual desktop (-1:
    // every one), and while it is being opened or hidden, what was asked and
    // for how many rounds of the timer that is waited for.
    bool todoShown_ = false;
    uint64_t todoWindow_ = 0;     // its id among the windows
    int todoDesktop_ = -1;
    bool todoWanted_ = false;
    int todoWaitTicks_ = 0;
    std::string todoPlace_;       // where it was last told to lie ...
    std::string todoNextPlace_;   // ... and where it goes once the bars stay so
    std::weak_ptr<DeskScreen> todoScreen_;   // the screen it was opened on; the main one until then
    std::shared_ptr<UltraDesktopVolumePanel> volumePanel_;
    TrafficSample traffic_;   // the network's rates between the last two device polls
    std::shared_ptr<UltraDesktopWifiPanel> wifiPanel_;
    std::shared_ptr<UltraDesktopBluetoothPanel> bluetoothPanel_;
    // One per device icon, by its item id; made on the first click.
    std::map<std::string, std::shared_ptr<UltraDesktopDevicePanel>> devicePanels_;
    // The shortcuts by ShortcutAction::id, and "switch-windows-back", the
    // way back through the open windows: the same with Shift.
    struct ActionShortcut {
        std::string keys;   // what was asked for; "" for none
        UltraCanvas::UltraCanvasGlobalShortcut shortcut;
    };
    std::map<std::string, ActionShortcut> shortcuts_;
    bool shortcutsHeld_ = false;
    // The pinned applications as resolved against the installed ones at the
    // last rebuild; a pin whose application is gone is kept, and shows again
    // when it is back.
    std::vector<UltraCanvas::UCDesktopEntry> pinnedEntries_;
    // The loudspeaker as last read; `haveSpeaker_` false until the first reading.
    UltraCanvas::DesktopAudioOutput speaker_;
    bool haveSpeaker_ = false;

    // The clipboard history; null when the build has no database.
    std::unique_ptr<UltraCanvas::UltraCanvasClipboardHistory> history_;
    std::unique_ptr<UltraCanvas::UltraCanvasClipboardRecorder> recorder_;
    std::shared_ptr<UltraDesktopClipboardPanel> clipboardPanel_;
    uint64_t historyGeneration_ = 0;
    bool clipboardPaused_ = false;
    int ticksSinceHistoryCheck_ = 0;
    int ticksSincePrune_ = 0;
    // What the quick panel is opened for: the last window of another program
    // to have had the focus (the bar's button takes it from that window), and
    // the installed applications, to know what that program takes.
    uint64_t lastPasteWindow_ = 0;
    std::vector<UltraCanvas::UCDesktopEntry> applications_;
    std::chrono::steady_clock::time_point applicationsRead_{};

    // An application's windows on the bar: the group key (RunningGroupKey)
    // -> its toolbar item and its windows in ListWindows' order.
    struct RunningWindow {
        uint64_t id = 0;
        std::string title;
        std::string iconFile;
        bool active = false;
        bool minimized = false;
    };
    struct RunningGroup {
        std::string itemId;
        std::string name;        // the application, for the tooltip
        std::string letter;      // the button's text when there is no icon
        std::string iconFile;    // the picture the button shows, "" for the letter
        std::vector<RunningWindow> windows;
        int badge = 0;           // the count the button shows, 0 for none
        bool badgeIsProgram = false;   // `badge` is the program's own number, not its windows
        UltraCanvas::DesktopWindowInfo identity;   // the first window: its class, for CountFor
        bool active = false;     // one of them has the focus
    };
    // One screen's desktop window and everything on it. `bars` is what it was
    // last built from; BuildScreen starts the rest over.
    struct DeskScreen {
        std::string key;                         // ScreenBars::screen; "" for the main one
        std::shared_ptr<UltraCanvas::UltraCanvasWindow> window;
        // What the window covers, in the screen's physical pixels.
        UltraCanvas::DesktopScreenInfo area;
        ScreenBars bars;
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> root;
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> workArea;
        std::shared_ptr<UltraDesktopWallpaper> wallpaper;
        // What the wallpaper was last laid out at (logical pixels, and the
        // device pixels to each): the size of a picture made for it.
        UltraCanvas::Size2Di wallpaperSize;
        float wallpaperScale = 1.0f;
        std::shared_ptr<UltraCanvas::UltraCanvasToolbar> running;
        std::shared_ptr<UltraCanvas::UltraCanvasToolbar> organiser;
        std::shared_ptr<UltraCanvas::UltraCanvasToolbar> info;
        // The toolbar the desktop toggles are on: organiser, or a row of
        // their own in the panel layout.
        std::shared_ptr<UltraCanvas::UltraCanvasToolbar> desktopBar;
        // The panel layout's services with words (Wi-Fi, Bluetooth, ...).
        std::shared_ptr<UltraCanvas::UltraCanvasToolbar> infoRows;
        std::string speakerSymbol;   // the icon the loudspeaker's item shows: "speaker.svg" or "headset.svg"
        // The dock layout's dock; the bars layout's taskbar while it hides
        std::shared_ptr<UltraDesktopDock> dock;
        std::shared_ptr<UltraDesktopHidingBar> hidingTaskbar;
        // The clock with the day and the date, as DesktopSettings::clock says.
        std::unique_ptr<UltraDesktopToolbarClock> clock;
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> weatherItem;
        std::shared_ptr<UltraCanvas::UltraCanvasImageElement> weatherIcon;
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> weatherTemperature;
        std::string weatherStamp;   // what the item shows, to change it only when it changes
        // The services FitInfoPanel last moved to the end of the info panel.
        std::set<std::string> infoFolded;
        // The overflow chevron last given the bar's look (it is the toolbar's).
        const UltraCanvas::UltraCanvasButton* styledChevron = nullptr;
        UltraCanvas::UltraCanvasButton* clipboardButton = nullptr;   // owned by the organiser
        std::map<std::string, RunningGroup> runningGroups;
        // How tightly the running applications are packed (FitRunningButtons):
        // 0 as usual, 1 closer together, 2 also in a smaller highlight.
        int runningDensity = 0;
        bool showLastUsed = false;   // ShowLastUsed is due, once the bar is laid out
        // The bar UltraFiler's button is on; the pins' toolbar, and the
        // number each pin's badge shows by item id.
        std::weak_ptr<UltraCanvas::UltraCanvasToolbar> pinnedBar;
        std::weak_ptr<UltraCanvas::UltraCanvasToolbar> pinsBar;
        std::map<std::string, int> pinBadges;
        // What the battery's icon was last made for (UpdateBatteryIcon).
        std::string batteryIconKey;
        // Tray item id -> the icon file and the tooltip it shows.
        std::map<std::string, std::string> trayIcons;
        std::map<std::string, std::string> trayTooltips;
    };
    // The running applications' keys in the order the bars have them when
    // nobody orders them by use: as they came, or as they were dragged.
    std::vector<std::string> runningOrder_;
    // appsShown "screen": the place in TaskbarScreens of the taskbar each
    // window is on; and when they are looked at again.
    std::map<uint64_t, size_t> windowScreens_;
    std::chrono::steady_clock::time_point nextWindowCheck_{};
    bool runningPending_ = false;    // ArrangeRunning waits for the pointer to leave
    bool arrangingRunning_ = false;  // it is moving them: no drag to note
    std::chrono::steady_clock::time_point runningLeft_{};   // the pointer last left a running button
    // UltraFiler's windows on this desktop, in ListWindows' order: on its
    // pinned button (OnFilerToggled), not on the running bar.
    std::vector<RunningWindow> filerWindows_;
    int lookHandler_ = 0;   // UltraCanvasTheme::AddChangeHandler's id (FollowLook)
    BatteryWatch batteryWatch_;
    IdleWatch idleWatch_;
    bool managesPower_ = false;        // StartIdleWatch: dimming and suspending are the desktop's
    int idleTicks_ = 0;                // UI timer ticks since the idle time was last read
    int brightnessBeforeDim_ = -1;     // what RestoreScreen puts back; -1: nothing was dimmed
    int brightnessDimmed_ = -1;        // what DimScreen set
    // Battery or mains, and whether a program keeps the screen on: read
    // again every few seconds while the idle time is past its first minute.
    std::chrono::steady_clock::time_point idleFactsAt_{};
    bool idleOnBattery_ = false;
    bool idleInhibited_ = false;
    std::map<uint64_t, std::string> runningTitles_;
    // The windows on the screens now, of this desktop (CheckEdgeBar)
    struct FrontWindow {
        uint64_t id = 0;
        bool active = false, maximized = false;
    };
    std::vector<FrontWindow> frontWindows_;
    uint64_t nextRunningItem_ = 0;
    std::shared_ptr<UltraDesktopWindowPreviews> previews_;
    std::unique_ptr<UltraDesktopWindowSwitcher> switcher_;
    // The windows of the other programs, the one that had the focus last
    // first: Alt+Tab's order and the taskbar's. Kept by RefreshWindows.
    std::vector<uint64_t> recentWindows_;
    std::string hoveredGroup_;
    std::weak_ptr<DeskScreen> previewScreen_;   // whose bar the open pictures are beside
    UltraCanvas::TimerId previewOpenTimer_ = 0;
    UltraCanvas::TimerId previewCloseTimer_ = 0;
    int currentDesktop_ = -1;
    int desktopCount_ = 0;
    int requestedDesktops_ = 0;   // the settings' choice, for the rebuild that applies it

    UltraCanvas::UltraCanvasDesktopShellMonitor shellMonitor_;
    std::atomic<bool> windowsDirty_{true};

    // The tray: the host's thread raises the flag, the UI timer applies it.
    // Icon id -> the last balloon shown (trayBalloons_).
    UltraCanvas::UltraCanvasTrayHost trayHost_;
    std::atomic<bool> trayDirty_{false};
    // The numbers programs put on their icons: the listener's thread raises
    // the flag, the UI timer applies it.
    UltraCanvas::UltraCanvasLauncherCounts launcherCounts_;
    std::atomic<bool> countsDirty_{false};
    // The desktop notices that are programs' numbers, above 0, by the bare
    // publisher's name ("chatcube", "ultramail"; ProgramNotices); read in
    // ApplyNotices.
    std::map<std::string, int> programNotices_;

    // The host's last list: every icon, on the bar or behind the button.
    std::vector<UltraCanvas::DesktopTrayIcon> trayList_;
    std::shared_ptr<UltraDesktopTrayPanel> trayPanel_;
    std::map<std::string, uint64_t> trayBalloons_;
    // Item id -> the icon's menu as data, for the right click.
    std::map<std::string, std::vector<UltraCanvas::DesktopTrayMenuItem>> trayMenus_;
    UltraCanvas::TimerId uiTimer_ = 0;
    int ticksSinceNotices_ = 0;
    int ticksSinceMinimized_ = 0;   // KeepMinimizedWindowsHidden, every kMinimizedTicks
    static constexpr int kMinimizedTicks = 8;   // two seconds of the 250 ms timer
    int screenshotBadgeTicks_ = 0;

    // The device poll: a worker fills `pending_`, the UI timer takes it.
    std::thread devicePoll_;
    std::mutex deviceMutex_;
    std::condition_variable deviceWake_;
    bool devicePollRunning_ = false;
    bool devicePending_ = false;
    UltraCanvas::DesktopDeviceActivity pending_;
    std::chrono::steady_clock::time_point pendingAt_;        // when pending_ was read
    // The speaker is read on the same thread every fifth poll (a sound
    // server round trip is dearer than a sysfs read).
    bool speakerPending_ = false;
    UltraCanvas::DesktopAudioOutput pendingSpeaker_;
    int pollsSinceSpeaker_ = 0;
    UltraCanvas::DesktopDeviceActivity lastActivity_;
    bool haveLastActivity_ = false;
    std::chrono::steady_clock::time_point lastActivityAt_;   // when lastActivity_ was read
};

} // namespace UltraDesktop

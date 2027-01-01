// Apps/UltraDesktop/ui/UltraDesktopWindow.cpp
// The desktop window: bars, wallpaper, and the live data behind the items.
// See the header for the shape; the comments here say why each piece is
// wired the way it is.
// Version: 0.33.0 - the taskbar hides as the dock does (DesktopSettings::taskbarShow, UltraDesktopHidingBar); the
//                  desktop icons, the notes and the boards keep clear of a dock and of such a taskbar
// Version: 0.32.0 - the dock is a window of its own (UltraDesktopDock): the windows leave it its own height or
//                  nothing, and its icons grow under the pointer
// Version: 0.31.0 - the wallpaper is any file FileLoader makes a picture of: every bitmap type, layered images,
//                  drawings and 3D models, drawn in the screen's size (ChooseWallpaper, LoadWallpaper,
//                  TickWallpaperPictures)
// Version: 0.30.0 - the loudspeaker's symbol is a headset while the sound goes to one, and blue over Bluetooth;
//                  the output is read with every device poll
// Version: 0.29.0 - the shortcuts are the settings' (ApplyShortcuts; DesktopSettings::shortcuts), taken over
//                  as they change; tooltips and menus name the ones that work
// Version: 0.28.0 - programs open on the monitor clicked on; what is open on another comes over
// Version: 0.27.0 - a wallpaper that ships with ULTRA OS is found by its name (WallpaperPath); the menus open
//                  the settings' pages by what they are about
// Version: 0.26.0 - UltraToDo's button shows it as a board, between the bars (ToggleToDoBoard)
// Version: 0.25.0 - the toolbar's clock is UltraDesktopToolbarClock in every place; a right click on it
//                  opens its settings window (OpenClockSettings, SetClock)
// Version: 0.24.0 - the first widget board laid out for the screen (ShowWidgetBoard); a place chosen on
//                  a widget card is the desktop's (WidgetBoardHooks::setPlace)
// Version: 0.23.2 - the network rates over the time that really passed between two device polls
// Version: 0.23.1 - a globe as the background is shown whole on black (LoadWallpaper, WallpaperFitItems)
// Version: 0.23.0 - the Earth from space as the background (liveWallpaper_), kept up to date; the
//                  background whole, filling the screen or stretched to it (wallpaperFit)
// Version: 0.22.2 - the Sticker board, the notes and the widget board show one at a time (PutAwayOtherBoards);
//                  a press on the wallpaper between the desktop icons gives the icons the keys
// Version: 0.22.1 - the paste key on the Sticker board's window is the board's (HandlePasteKey)
// Version: 0.22.0 - no upload and download icons, panel-layout traffic row or traffic panel
// Version: 0.21.0 - each taskbar with its own screen's applications (DesktopSettings::appsShown);
//                  a window dragged to another screen takes its button along
// Version: 0.20.0 - bars on every screen: each screen's own layout, its taskbar and toolbar shown or not
//                  and on any edge (DesktopSettings::BarsOn); what the bars show is put on every
//                  screen's, what a click opens opens on that screen; the running applications
//                  ordered by last use (DesktopSettings::appOrder)
// Version: 0.19.1 - ProgramNumber's matching in UltraDesktopProgramNumbers (tested); UltraNotifications'
//                  notice is not a button's number - the bell has it
// Version: 0.19.0 - a program's desktop notice counts as its number too (ChatCube, UltraMail: on every
//                  system); a pinned button shows it while the program has no running button; the
//                  info panel's Chat item, ChatCube's unread count
// Version: 0.18.0 - a running button shows the number its program puts on its icon (ChatCube's unread
//                  messages; the Unity launcher API on Linux) in red; the count of windows in grey
// Version: 0.17.2 - the Task Manager and Applications open on the desktop's monitor
// Version: 0.17.1 - the settings button's menu: where Windows cannot run a desktop instead of
//                  Explorer (Windows 10), "Use instead of Explorer..." says why
// Version: 0.17.0 - the organiser's tools ordered by how often they are used (NoteToolUsed,
//                  ArrangeTools; DesktopSettings::toolOrder, toolUses), rearranged once the pointer
//                  has left them; "Tools ordered by use" on the wallpaper's menu
// Version: 0.16.0 - the organiser's tools (Sticker board, notes, widgets, UltraClipboard, Snip,
//                  UltraToDo) and the pinned UltraFiler show the applications' own icons in their
//                  colours (AppIconPath); UltraFiler's windows are off the running bar, its pinned
//                  button stands for them (OnFilerToggled, ShowFilerMenu, UpdateFilerButton)
// Version: 0.15.2 - the Apps window: applications dropped on it, removed from it, and how each
//                  starts (hiddenApps, addedApps, appStartOptions); removed ones shown again
//                  from UOS-Settings
// Version: 0.15.1 - the Apps window: its settings button opens UOS-Settings on Launcher > Display;
//                  the cards' style and heading size taken over from there
// Version: 0.15.0 - a taskbar window button acts on the release (SetToggleOnRelease); Alt+Tab opens an overview of the open windows, the most recently used first
//                  (SwitchWindows, UltraDesktopWindowSwitcher), where the desktop owns the session
// Version: 0.14.1 - the other monitors get wallpaper windows only where the desktop shell has a
//                  backend: macOS lists its displays now and has no desktop window to cover them
//                  with; there a display whose size changes leaves the desktop's window as it is
//                  (FollowPrimaryScreen made a new one)
// Version: 0.14.0 - while nobody is at the computer the screen is dimmed and the computer suspended,
//                  where no other power manager does it (StartIdleWatch, WatchIdle;
//                  DesktopSettings::idleDimMinutes / idleSuspendBatteryMinutes /
//                  idleSuspendMainsMinutes); the toasts in the bars' theme (ToastStyle); the battery
//                  warnings both stay until closed, the first with an amber stripe, and say how
//                  long the battery lasts, as does the battery panel
// Version: 0.13.0 - the battery warnings: a toast when the battery, not charging, falls to the first
//                  level (25 %) and again, until closed, at the second (5 %) - WatchBattery,
//                  DesktopSettings::batteryLowPercent / batteryCriticalPercent; the battery's icon
//                  red from the first level down; "Battery warnings..." on its menu
// Version: 0.12.0 - the settings button shows the ULTRA OS logo with its lettering under the emblem
//                  (ultraos-logo-text-dark.png / -light.png, 384 x 234) instead of the emblem
//                  alone, as large as the bar lets it be (BuildSystemGroup)
// Version: 0.11.0 - the other programs' tray icons wait behind an "Other" button of the info bar
//                  (OpenTrayPanel) and only those switched on there have a place on the bar
//                  (DesktopSettings::trayOnBar); they stand above the services also when the
//                  Email icon is hidden; the organiser's icons 2 px apart, as the info bar's
// Version: 0.10.5 - the Apps window's settings from UOS-Settings (Launcher > Display) taken over
//                  live: its display, sub-categories, Recent count and the icons' plate
// Version: 0.10.4 - the widget board's system monitor shows the network's rates (WidgetBoardHooks::traffic)
// Version: 0.10.3 - an info-bar icon's menu is titled with its name ("USB", "Wi-Fi") and has a switch
//                  in the title that hides or shows the icon, the menu staying open; "Hide this icon" is gone
// Version: 0.10.2 - the widgets' settings from UOS-Settings (Desktop > Widgets) taken over
//                  live; "Widget settings..." on the weather's menu and the board's
// Version: 0.10.1 - the virtual desktops' numbers shorter along the bar (40 x 26, smaller figures), leaving room for the tools
// Version: 0.10.0 - the widgets: the weather beside the clock and its panel, the widget
//                  board over the work area (the organiser's widgets button), widgetHub_
// Version: 0.9.2 - ApplyTrafficIcons: the download and upload icons in colour while data moves; the panel layout's traffic row
// Version: 0.9.1 - the download and upload icons open the traffic panel; a rate sample per device poll
// Version: 0.9.0 - the "dock" (top strip and dock) and "panel" (one panel with labels) layouts beside the bars
// Version: 0.8.5 - the Sticker board open on another virtual desktop comes to this one on a
//                  click on its button (it was hidden there instead), and when files are dropped
// Version: 0.8.4 - the wallpaper's JPEG beside an AVIF where the AVIF cannot be read (Android); builds without the message centre
// Version: 0.8.3 - the settings button's menu has a title, "UltraDesktop"
// Version: 0.8.2 - the tool group gains UltraToDo; the tool applications'
//                  windows stay off the taskbar unless toolAppsOnTaskbar; the
//                  organiser offers at least the desktops the settings ask
//                  for (Windows' Task View may have fewer); a click on the
//                  current desktop 1 shows the wallpaper
// Version: 0.8.1 - the clipboard button opens UltraClipboard (a running one, even
//                  in the background, comes forward); Super+V and the button's
//                  right-click menu keep the quick panel; without UltraClipboard
//                  beside the desktop the button opens the quick panel as before
// Version: 0.8.0 - one look for everything: the bars follow the system look
//                  (Appearance.conf, UltraCanvasTheme), the Theme menu sets it
//                  for every application (Dark, Light, As the system), and the
//                  desktop's earlier choice is handed to it once (FollowLook)
// Version: 0.7.6 - each icon of the info panel can be switched off
//                  (hiddenInfoItems): "Hide this icon" on its right-click
//                  menu, "Info bar icons..." opening UOS-Settings' page for them
// Version: 0.7.5 - the battery's percentage badge can be switched off: the
//                  battery's right-click menu, UOS-Settings (batteryPercent)
// Version: 0.7.4 - the battery's icon shows its level to the pixel, drawn
//                  on the icon's own pixel grid; green inside a white outline
//                  when full, green with a white bolt while charging,
//                  red below 25 % (UpdateBatteryIcon); its badge and the
//                  keyboard's grow inward, so "100" is not cut off
// Version: 0.7.3 - running applications that do not fit the bar draw closer
//                  together, then in a smaller highlight, before they scroll
//                  (FitRunningButtons)
// Version: 0.7.2 - the RAM disc button has UltraFiler show its RAM disc, or
//                  open the New RAM disc dialog when there is none (--ram-disc)
// Version: 0.7.1 - the panels get the desktop window as their parent (placed on Wayland)
// Version: 0.7.0 - the running apps grouped: one button per application with
//                  the count of its windows, their pictures on a short rest
//                  of the pointer (ShowPreviews), the group's own menu
// Version: 0.5.2 - the screenshot button opens UltraSnip: a click snips an area, the
//                  right click offers a window, the screen and a recording;
//                  Super+Shift+S from any window; TakeScreenshot stays the fallback
// Version: 0.5.1 - the desktop on the primary monitor (area), the others
//                  covered on X11 too; panels and toasts placed from it; a
//                  primary that moves is followed (FollowPrimaryScreen)
// Version: 0.5.0 - the clock (BuildClock, UpdateClock, the clock panel);
//                  pinned applications (PinKey, ShowPinnedMenu); the volume
//                  panel and the speaker's words (ReadSpeaker); the lock
//                  (LockScreen); sign out, restart and shut down wherever
//                  the platform can; the Super tap and Super+L on Linux
//                  (StartDesktopShortcuts); tray icons' menus (ShowTrayMenu)
// Version: 0.4.1 - from an MSIX package: the desktop switch says why it is not
//                  there, and "Close UltraDesktop" stays
// Version: 0.4.0 - Windows: instead of Explorer - the tray icons (StartTray,
//                  RefreshTray), sign out / restart / shut down, the Win key
//                  (appsShortcut_); the other screens' wallpaper
//                  (CoverOtherScreens, a closed one opened again)
// Version: 0.3.0 - Windows: in place of the Windows desktop and back (the
//                  settings button's menu, --session), no RAM disc button
//                  without a RAM disc
// Version: 0.2.0 - the notification toasts (StartNotifications, PlaceNotifications)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWindow.h"
#include "UltraDesktopProgramNumbers.h"
#include "UltraDesktopAppOrder.h"
#include "UltraDesktopAppStarter.h"
#include "UltraDesktopCategoryBoard.h"
#include "UltraDesktopClipboardPanel.h"
#include "UltraDesktopClockPanel.h"
#include "UltraDesktopClockSettings.h"
#include "UltraDesktopDesktopIcons.h"
#include "UltraDesktopPanelTheme.h"
#include "UltraDesktopStickerboard.h"
#include "UltraDesktopTasksWindow.h"
#include "UltraDesktopVolumePanel.h"
#include "UltraDesktopTrayPanel.h"
#include "UltraDesktopWifiPanel.h"
#include "UltraDesktopBluetoothPanel.h"
#include "UltraDesktopDevicePanel.h"
#include "UltraDesktopDock.h"
#include "UltraDesktopHidingBar.h"
#include "UltraDesktopLiveWallpaper.h"
#include "UltraDesktopWallpaperPictures.h"
#include "UltraDesktopWindowPreviews.h"
#include "UltraDesktopWindowSwitcher.h"
#include "UltraDesktopWeatherPanel.h"
#include "UltraDesktopWidgetBoard.h"
#include "UltraDesktopWidgetHub.h"
#include "UltraDesktopWidgetViews.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasAppearanceSettings.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasAudioDevices.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasHardwareInfo.h"
#include "UltraCanvasRemovableDrives.h"
#include "UltraCanvasVideoDevices.h"
#include "UltraCanvasWireless.h"
#include "UltraCanvasSystemPower.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasClipboardHistory.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasWaveSeparator.h"
#include "UltraCanvasWindow.h"
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
#include "Plugins/UltraMessage/UltraCanvasNotificationToast.h"
#include "UltraMessage/UltraMessage.h"
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <set>
#include <cstring>
#include <sstream>
#include <type_traits>

#ifndef ULTRADESKTOP_VERSION
#error "ULTRADESKTOP_VERSION is not defined: build through CMake, which reads it from Docs/UltraDesktop/CHANGELOG.md"
#endif

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDesktop {
namespace {

// ===== THE LOOK =====
constexpr int   kBarThickness   = 52;   // the taskbar's width (height when horizontal)
constexpr int   kInfoPanelWidth = 48;   // the upright toolbar: icons only, labels are tooltips
constexpr int   kBarButton      = 40;   // one item's box
constexpr int   kBarIcon        = 24;
// A virtual desktop's number: as wide as an item across the bar, shorter
// along it, so the organiser leaves room for the tools and applications.
constexpr int   kDesktopButtonShort = 26;
constexpr float kDesktopNumberSize  = 12;
constexpr float kBarSpacing     = 6;    // between two items of a group (MakeGroup)
// The organiser's items (the desktops, the boards, the clipboard, Snip, the
// to-do list) stand as close as the info panel's under them.
constexpr float kOrganiserSpacing = 2;
// The running applications when they do not all fit (FitRunningButtons):
// first the gap shrinks, then the highlight around the icon - the icon
// itself keeps its size.
constexpr float kRunningSpacingTight = 2;
constexpr int   kRunningButtonTight  = 32;
// The settings button shows the ULTRA OS logo with its lettering under it
// (ultraos-logo-text-*.png, 384 x 234), larger than an icon: as wide as an
// upright bar lets it be, as high as a lying one does.
constexpr int   kLogoWidth      = 384;
constexpr int   kLogoHeight     = 234;
constexpr int   kLogoMargin     = 1;    // around the logo, inside its button
constexpr int   kInfoButton     = 36;   // the info panel's items, fourteen of them
constexpr int   kInfoIcon       = 20;
// Below this height the info panel's items are smaller, and what still does
// not fit folds into the chevron's menu at the bar's foot - least used first.
constexpr int   kCompactScreenHeight = 960;
constexpr int   kInfoButtonCompact = 30;
constexpr int   kInfoIconCompact   = 18;
// The services that fold first, least used first. Webcam and microphone
// come late: their red dot says a device is on, and that must stay seen.
const char* const kInfoFoldOrder[] = {"keyboard", "vpn", "usb", "tasks", "lan",
                                      "mail", "chat", "notifications", "battery", "bluetooth", "webcam", "mic", "speaker", "wifi"};
constexpr int   kPollsPerSpeakerRead = 1;   // the loudspeaker every 2 s: a headset plugged in is seen at once
// The desktop's own picture, and the framework's for a package without it.
const char* const kDefaultWallpaper  = "media/images/desktop/ULTRA OS A.avif";
const char* const kFallbackWallpaper = "media/images/landscape.jpg";
// The "dock" layout (DesktopSettings::layout): a strip along the top, as
// thick as a horizontal taskbar, and the dock (UltraDesktopDock, in the size
// DesktopSettings::dock says) at the screen's foot.
constexpr int   kStripHeight    = kBarThickness;   // a lying toolbar's in the "bars" layout too
// The "panel" layout: everything in one panel on the left, with words.
constexpr int   kPanelWidth     = 264;
constexpr int   kPanelPadding   = 10;
constexpr int   kPanelBlockPad  = 6;    // inside a carved-in block
constexpr int   kPanelRowHeight = 34;   // a row with an icon and words
constexpr int   kPanelInner     = kPanelWidth - 2 * kPanelPadding;
constexpr int   kPanelRowWidth  = kPanelInner - 2 * kPanelBlockPad;
constexpr size_t kPanelLabelBytes = 30; // a service row's words, shortened past this
constexpr size_t kPanelTitleBytes = 24; // a running row's, beside its larger icon
constexpr float kWaveLength     = 36;
constexpr float kWaveGap        = 4;    // from the icon next to a bar's wave to the wave
constexpr unsigned kUiTimerMs   = 250;
constexpr int      kToDoBoardTicks = 40;   // UltraToDo has ten seconds to show its board
constexpr int   kNoticeTicks    = 20;   // notices re-read every 5 s
constexpr int   kScreenshotTicks = 12;  // the "saved" marker stays 3 s
constexpr int   kDevicePollSeconds = 2;
constexpr unsigned kStartupProgramsDelayMs = 3000;   // "start with the desktop", after the desktop
constexpr unsigned kAppListPreloadDelayMs = 5000;    // the Apps window's list, read ahead

const Color kMarkerOn      (220, 30, 30, 255);   // red: a device is on
const Color kMarkerActive  (240, 200, 0, 255);   // yellow: activity
const Color kMarkerCount   (90, 90, 90, 255);    // grey pill for counts
const Color kMarkerSaved   (60, 170, 90, 255);   // green: the screenshot landed
const Color kMarkerLinkUp  (60, 170, 90, 255);   // green: Wi-Fi joined

const char* const kRunningPrefix = "win:";
// The Sticker board's category for files dropped on the wallpaper.
const char* const kUnsortedCategory = "Unsorted";
constexpr int   kDesktopIconTicks = 8;   // the Desktop folder looked at every 2 s
// The pointer rests this long on an application's button before its
// windows' pictures open, and the pictures stay this long after it left
// both the button and them (time to cross the gap between the two).
constexpr unsigned kPreviewOpenMs = 400;
constexpr unsigned kPreviewCloseMs = 450;
// The running applications ordered by last use change places once the
// pointer has been off their buttons this long.
constexpr int   kRunningSettleMs = 800;
// Each taskbar with its own screen's applications: how often the windows'
// places are looked at, as a window being moved tells nobody.
constexpr int   kWindowCheckMs = 1000;

std::string LowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// The windows of one application share a button: Windows' AppUserModelID
// when the window carries one (every Explorer window, a Store application's
// frames), else the application's class (WM_CLASS on X11, the program on
// Windows), else the window alone.
std::string RunningGroupKey(const DesktopWindowInfo& w) {
    if (!w.appUserModelId.empty()) return "aumid:" + LowerAscii(w.appUserModelId);
    if (!w.appClass.empty()) return "class:" + LowerAscii(w.appClass);
    return "window:" + std::to_string(w.id);
}

// The organiser's tools by their buttons' ids, in their usual order
// (DesktopSettings::toolOrder "fixed", and the start of "use").
const std::vector<std::string>& OrganiserTools() {
    static const std::vector<std::string> tools = {"categoryboard", "stickerboard", "widgets",
                                                   "clipboard",     "screenshot",   "todo"};
    return tools;
}
// How long the pointer stays off the tools before they change places.
constexpr int kToolsSettleMs = 1500;

// A window of UltraFiler: its class is the program's name (WM_CLASS on X11,
// the program on Windows, with or without ".exe").
bool IsUltraFilerWindow(const DesktopWindowInfo& w) {
    std::string name = LowerAscii(w.appClass);
    if (name.size() > 4 && name.compare(name.size() - 4, 4, ".exe") == 0) name.resize(name.size() - 4);
    return name == "ultrafiler";
}
const char* const kTrayPrefix = "tray:";
// The info panel's button to the tray icons that have no place on the bar.
const char* const kTrayOther = "trayother";

// The window's native handle as the id the desktop shell module takes: an
// X11 Window is an integer, a HWND or NSWindow a pointer. A template, so the
// branch for the other kind is discarded rather than compiled: a static_cast
// from HWND to an integer is an error, not merely dead code.
template <typename Handle>
uint64_t NativeHandleId(Handle handle) {
    if constexpr (std::is_pointer_v<Handle>) {
        return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(handle));
    } else {
        return static_cast<uint64_t>(handle);
    }
}

// UOS-Settings' page with a switch for each icon of the info panel.
constexpr const char* kInfoBarSettingsPage = "desktop/toolbar";
constexpr const char* kWidgetSettingsPage = "desktop/widgets";

#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
// The battery warnings' toasts: one at a time, the second in the first one's place.
const char* const kBatteryLowToast = "ultradesktop-battery-low";
const char* const kBatteryCriticalToast = "ultradesktop-battery-critical";
const char* const kBatteryDetailsAction = "details";

// The toasts in the colours of the panels the bars open: dark beside dark
// bars, light beside light ones.
NotificationToastStyle ToastStyle() {
    const UltraDesktop::PanelPalette& colors = UltraDesktop::PanelColors();
    NotificationToastStyle style = colors.light ? NotificationToastStyle::Light() : NotificationToastStyle::Dark();
    style.background = colors.panel;
    style.border = colors.edge;
    style.textPrimary = colors.text;
    style.textSecondary = colors.muted;
    style.buttonColor = colors.raised;
    style.buttonHoverColor = colors.raisedHover;
    style.buttonBorderColor = colors.edge;
    return style;
}
#endif

// The idle time is read once a second (every tick while the screen is
// dimmed, so that it lights the moment the person is back); battery or
// mains and the inhibitors every few seconds.
constexpr int kIdleTicks = 4;
constexpr std::chrono::seconds kIdleFactsEvery{5};

// "About 40 min left." / "About 2 h 10 min left.", or for a charging
// battery "Full in about 40 min."; "" when the system gives no time. Under
// ten minutes to the minute, else to five: the figure is an estimate.
std::string BatteryTime(const DesktopDeviceActivity& activity) {
    const bool charging = activity.batteryCharging;
    const int seconds = charging ? activity.batterySecondsToFull : activity.batterySecondsToEmpty;
    if (seconds < 0) return {};
    int minutes = std::max(1, (seconds + 30) / 60);
    if (minutes >= 10) minutes = (minutes + 2) / 5 * 5;
    if (minutes < 60) {
        return charging ? TrF("Full in about {0} min.", minutes) : TrF("About {0} min left.", minutes);
    }
    return charging ? TrF("Full in about {0} h {1} min.", minutes / 60, minutes % 60)
                    : TrF("About {0} h {1} min left.", minutes / 60, minutes % 60);
}

// What to do about a battery at a warning level: the warning's second
// line, and the battery panel's summary.
std::string BatteryAdvice(UltraDesktop::BatteryWarning warning) {
    return warning == UltraDesktop::BatteryWarning::Critical
                   ? Tr("Connect the power supply now and save your work: the computer may switch off.")
                   : Tr("Connect the power supply soon.");
}

// The battery button's icon, drawn on its own pixel grid (`size` x `size`,
// the size the bar shows it at) so every edge is a whole pixel: a 2 px
// outline, the cap, and inside it, 1 px clear of the outline, a fill of
// `pixels` - at most size - 10, which is 10 at the usual 20 px. Charging
// adds a bolt over the battery in `bolt`. Two colours at once, so the button
// draws it as it is, not through its one-colour mask.
std::string BatteryIconSvg(int size, int pixels, const std::string& outline, const std::string& inside,
                           const std::string& bolt = std::string()) {
    const double h = size / 2.0;   // the middle, top to bottom
    const int right = size - 3;    // the body's right edge; the cap is beyond
    std::ostringstream svg;
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " << size << ' ' << size
        << "\" width=\"" << size << "\" height=\"" << size << "\">"
        << "<rect x=\"2\" y=\"" << h - 4 << "\" width=\"" << right - 3 << "\" height=\"8\" rx=\"1.5\""
        << " fill=\"none\" stroke=\"" << outline << "\" stroke-width=\"2\"/>"
        << "<rect x=\"" << right << "\" y=\"" << h - 2 << "\" width=\"2\" height=\"4\" fill=\"" << outline << "\"/>";
    if (pixels > 0) {
        svg << "<rect x=\"4\" y=\"" << h - 2 << "\" width=\"" << pixels << "\" height=\"4\" fill=\""
            << inside << "\"/>";
    }
    if (!bolt.empty()) {
        const double x = h - 1;    // the bolt's middle, left to right
        svg << "<path fill=\"" << bolt << "\" d=\"M" << x + 1.5 << ' ' << h - 4.5 << 'L' << x - 2.5 << ' ' << h + 0.5
            << 'H' << x - 0.5 << 'L' << x - 1.5 << ' ' << h + 4.5 << 'L' << x + 2.5 << ' ' << h - 0.5
            << 'H' << x + 0.5 << "Z\"/>";
    }
    svg << "</svg>";
    return svg.str();
}

std::string HexOf(const Color& c) {
    char text[8];
    std::snprintf(text, sizeof text, "#%02x%02x%02x", c.r, c.g, c.b);
    return text;
}

std::string Shorten(const std::string& text, size_t max) {
    if (text.size() <= max) return text;
    return text.substr(0, max - 1) + "…";
}

// The same for words of any language: cut between two characters, never
// inside one (a window's title on a panel row).
std::string ShortenWords(const std::string& text, size_t maxBytes) {
    if (text.size() <= maxBytes) return text;
    size_t cut = maxBytes > 1 ? maxBytes - 1 : 0;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
    return text.substr(0, cut) + "…";
}

} // namespace

// ===== THE THEME =====

// The bars' colours. Dark: light icons on dark grey, the running
// applications and the organiser carved in near black, the clock white on
// black. Light: dark icons on light grey, the carved-in groups a shade
// lighter still, the clock black on white.
struct BarPalette {
    Color bar;          // the bars' ground
    Color inset;        // the carved-in groups (running applications, organiser)
    Color hover;
    Color active;       // the active application / the current desktop
    Color ink;          // the icons (drawn as masks) and the text
    Color separator;
    Color clockBack;
    Color clockInk;
    Color clockTicks;
    Color bluetooth;    // the loudspeaker's symbol while the sound goes out by Bluetooth
    const char* logo;   // the ULTRA OS logo drawn for this ground
};

namespace {
const BarPalette kDarkBars{
    Color(74, 74, 74, 255),    Color(20, 20, 20, 255),    Color(110, 110, 110, 255),
    Color(150, 150, 150, 255), Color(255, 255, 255, 255), Color(120, 120, 120, 255),
    Color(0, 0, 0, 255),       Color(255, 255, 255, 255), Color(255, 255, 255, 140),
    Color(90, 180, 255, 255),
    "ultraos-logo-text-dark.png"};
const BarPalette kLightBars{
    Color(218, 218, 222, 255), Color(244, 244, 246, 255), Color(196, 196, 202, 255),
    Color(170, 176, 190, 255), Color(32, 32, 36, 255),    Color(160, 160, 166, 255),
    Color(250, 250, 250, 255), Color(20, 20, 20, 255),    Color(20, 20, 20, 140),
    Color(0, 90, 200, 255),
    "ultraos-logo-text-light.png"};
} // namespace

const BarPalette& UltraDesktopWindow::Bars() const {
    return settings_.theme == "light" ? kLightBars : kDarkBars;
}

// ===== LIFETIME =====

UltraDesktopWindow::UltraDesktopWindow() : main_(std::make_shared<DeskScreen>()), at_(main_) {
    // What is started from here opens on the monitor it was clicked on, and
    // a program that runs already brings its window there.
    SetLaunchScreenProvider([this](LaunchScreen& screen) {
        const DesktopScreenInfo& area = usedArea_.width > 0 ? usedArea_ : main_->area;
        screen.x = area.x;
        screen.y = area.y;
        screen.width = area.width;
        screen.height = area.height;
        screen.moveOpenWindow = true;
        return screen.IsValid();
    });
}

UltraDesktopWindow::~UltraDesktopWindow() {
    if (lookHandler_ != 0) UltraCanvasTheme::RemoveChangeHandler(lookHandler_);
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
    toasts_.reset();   // its windows, its bus connection
#endif
    // A screen this desktop dimmed is not left dim, and nobody answers
    // org.freedesktop.ScreenSaver for it any more.
    RestoreScreen();
    if (managesPower_) UltraCanvasSystemPower::StopServingIdleInhibition();
    // The poll thread, the shell monitor and the shortcut's thread all hand
    // over through members of this object: stop them before anything else goes.
    StopDevicePoll();
    shellMonitor_.Stop();
    trayHost_.Stop();
    launcherCounts_.Stop();
    shortcuts_.clear();   // each stops its thread
    StopPreviewTimers();
    previews_.reset();
    switcher_.reset();
    clipboardPanel_.reset();
    clockPanel_.reset();
    clockSettings_.reset();
    weatherPanel_.reset();
    if (widgetWindow_) {
        widgetWindow_->onWindowClosed = nullptr;
        widgetWindow_->Close();
    }
    widgetBoard_.reset();
    widgetWindow_.reset();
    liveWallpaper_.reset();
    wallpaperPictures_.reset();
    if (widgetHub_ && widgetListener_) widgetHub_->RemoveListener(widgetListener_);
    widgetHub_.reset();
    volumePanel_.reset();
    wifiPanel_.reset();
    if (boardWindow_) {
        boardWindow_->onWindowClosed = nullptr;
        boardWindow_->Close();
    }
    categoryBoard_.reset();
    boardWindow_.reset();
    // UltraToDo's board has no bars to lie between any more; the program goes on.
    if (todoShown_) AskToDo({"--hide-board"}, false);
    SetLaunchScreenProvider(nullptr);   // it reads this object
    bluetoothPanel_.reset();
    devicePanels_.clear();
    if (recorder_) recorder_->Detach();
    if (uiTimer_ != 0) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(uiTimer_);
    }
}

// ===== THE SCREENS =====

// `at_` is another screen until the scope ends.
class UltraDesktopWindow::ScreenScope {
public:
    ScreenScope(UltraDesktopWindow& desktop, std::shared_ptr<DeskScreen> screen)
        : desktop_(desktop), before_(std::move(desktop.at_)) {
        desktop_.at_ = std::move(screen);
    }
    ~ScreenScope() { desktop_.at_ = std::move(before_); }
    ScreenScope(const ScreenScope&) = delete;
    ScreenScope& operator=(const ScreenScope&) = delete;

private:
    UltraDesktopWindow& desktop_;
    std::shared_ptr<DeskScreen> before_;
};

void UltraDesktopWindow::ForEachScreen(const std::function<void()>& work) {
    // A copy: the work may be what makes a screen go.
    std::vector<std::shared_ptr<DeskScreen>> screens = others_;
    screens.insert(screens.begin(), main_);
    for (const auto& screen : screens) {
        if (!screen->window) continue;
        const ScreenScope here(*this, screen);
        work();
    }
}

std::function<void()> UltraDesktopWindow::OnThisScreen(std::function<void()> work) {
    return [this, screen = std::weak_ptr<DeskScreen>(at_), work = std::move(work)]() {
        at_ = ScreenOf(screen);
        usedArea_ = at_->area;
        work();
    };
}

std::shared_ptr<UltraDesktopWindow::DeskScreen> UltraDesktopWindow::ScreenOf(
        const std::weak_ptr<DeskScreen>& screen) const {
    const std::shared_ptr<DeskScreen> there = screen.lock();
    return there && there->window ? there : main_;
}

void UltraDesktopWindow::UseToolbarScreen() {
    if (at_->info) return;
    if (main_->info) {
        at_ = main_;
        return;
    }
    for (const auto& screen : others_) {
        if (screen->info) {
            at_ = screen;
            return;
        }
    }
}

void UltraDesktopWindow::ChangeBars(const std::string& screen, const std::function<void(ScreenBars&)>& change) {
    ScreenBars bars = settings_.BarsOn(screen);
    const ScreenBars before = bars;
    change(bars);
    if (bars == before) return;
    settings_.SetBarsOn(bars);
    ApplySettings();
}

bool UltraDesktopWindow::Initialize(const std::string& settingsPath, const TaskbarEdge* edgeOverride) {
    settingsPath_ = settingsPath;
    std::string error;
    if (!settings_.Load(settingsPath_, &error)) {
        debugOutput << "UltraDesktop: settings not read (" << error << "), using the defaults" << std::endl;
    }
    if (edgeOverride) settings_.taskbarEdge = *edgeOverride;
    // One look for every application: the system's (Appearance.conf). The
    // desktop chose its own before; that choice becomes the system's once,
    // so an existing desktop does not change colour when the system's look
    // takes over - unless a look was chosen there already.
    if (!settings_.lookMigrated) {
        AppearanceSettings appearance = AppearanceSettings::Load();
        if (appearance.look == "system") {
            appearance.look = settings_.theme == "light" ? "light" : "dark";
            if (appearance.Save()) {
                if (auto* app = UltraCanvasApplication::GetInstance()) app->RefreshHostAppearance();
            }
        }
        settings_.lookMigrated = true;
        SaveSettings();
    }
    settings_.theme = UltraCanvasTheme::Current().dark ? "dark" : "light";
    // The look changed - from the Theme menu here, UOS-Settings or the
    // host: the bars follow.
    lookHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { FollowLook(); });
    {
        std::error_code ec;
        settingsFileTime_ = std::filesystem::last_write_time(PathFromUtf8(settingsPath_), ec);
    }
    iconsDir_ = NormalizePath(GetResourcesDir() + "media/icons/desktop/");

    // Several monitors: this window is the primary's, and the others get
    // windows of their own (CoverOtherScreens). One window across the whole
    // X11 root put the bars on the far edges of the two monitors, and into
    // the dead area where the shorter one ended. One monitor, or a platform
    // that tells none apart: the screen as it is.
    bool oneOfSeveral = false;
    main_->area = DesktopAreaNow(oneOfSeveral);
    main_->window = CreateDesktopWindow(main_->area, oneOfSeveral);
    if (!main_->window) return false;
    AttachScreen(main_);

    // The Earth behind the icons, for the wallpapers the bars are built around.
    liveWallpaper_ = std::make_unique<UltraDesktopLiveWallpaper>(settings_, [this]() { ShowWallpaper(); });
    wallpaperPictures_ = std::make_unique<UltraDesktopWallpaperPictures>([this]() { ShowWallpaper(); });

    // The widgets' data, before the bars that show the weather.
    widgetHub_ = std::make_unique<UltraDesktopWidgetHub>(settings_);
    widgetListener_ = widgetHub_->AddListener([this]() { UpdateWeatherItem(); });

    BuildLayout();
    CoverOtherScreens();
    StartNotifications();

    // The clipboard history the button shows: recorded here, kept on disk.
    StartClipboardHistory();

    // Window and desktop changes arrive on the monitor's thread as a flag;
    // the device poll on its own thread as a pending reading. The UI timer
    // applies both.
    shellMonitor_.Start([this]() { windowsDirty_.store(true); });
    if (shellSession_) StartTray();
    StartLauncherCounts();
    ApplyShortcuts();
    StartDevicePoll();
    StartIdleWatch();
    // The pairing handler, from the start (see EnsureBluetoothPanel).
    EnsureBluetoothPanel();
    // The programs that start with the desktop: once the desktop is up, so
    // they do not slow the first picture.
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        app->StartTimer(kStartupProgramsDelayMs, false, [this](TimerId) { StartStartupPrograms(); });
        // The Apps window's list, read ahead on a thread of its own, so the
        // window has it to show the first time it opens.
        app->StartTimer(kAppListPreloadDelayMs, false, [](TimerId) { UltraDesktopAppStarter::Preload(); });
    }
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        uiTimer_ = app->StartTimer(kUiTimerMs, /*periodic=*/true, [this](TimerId) { OnTimer(); });
        // The widget board as it was left, once the bars have their size.
        if (settings_.widgets.boardVisible) {
            app->StartTimer(kStartupProgramsDelayMs, false, [this](TimerId) {
                if (settings_.widgets.boardVisible) ToggleWidgetBoard(true);
            });
        }
    }
    return true;
}

void UltraDesktopWindow::Show() {
    if (main_->window) main_->window->Show();
}

// ===== CONSTRUCTION =====

std::string UltraDesktopWindow::IconPath(const std::string& name) const {
    return iconsDir_ + name;
}

std::string UltraDesktopWindow::AppIconPath(const std::string& name) const {
    return NormalizePath(GetResourcesDir() + "media/appicon/" + name);
}

std::string UltraDesktopWindow::WallpaperPath() const {
    if (!settings_.wallpaper.empty()) {
        std::error_code ec;
        const std::string file = NormalizePath(DesktopSettings::WallpaperFile(settings_.wallpaper));
        if (fs::is_regular_file(PathFromUtf8(file), ec)) return file;
        debugOutput << "UltraDesktop: wallpaper \"" << settings_.wallpaper
                    << "\" is not there, showing the default" << std::endl;
    }
    return DefaultWallpaperPath();
}

namespace {
// The JPEG beside an AVIF of ULTRA OS's own pictures (media/images/desktop
// ships both): what a build without libheif shows - Android's, whose APK
// carries only the JPEGs. "" for any other file.
std::string JpegTwin(const std::string& path) {
    const fs::path p = PathFromUtf8(path);
    std::string ext = PathToUtf8(p.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    if (ext != ".avif") return std::string();
    fs::path twin = p;
    twin.replace_extension(".jpg");
    std::error_code ec;
    return fs::is_regular_file(twin, ec) ? PathToUtf8(twin) : std::string();
}
} // namespace

std::string UltraDesktopWindow::DefaultWallpaperPath() {
    // ULTRA OS's own picture - as AVIF, else its JPEG - and the framework's
    // landscape where both are missing.
    const std::string own = NormalizePath(GetResourcesDir() + kDefaultWallpaper);
    std::error_code ec;
    if (fs::is_regular_file(PathFromUtf8(own), ec)) return own;
    fs::path jpeg = PathFromUtf8(own);
    jpeg.replace_extension(".jpg");
    if (fs::is_regular_file(jpeg, ec)) return PathToUtf8(jpeg);
    return NormalizePath(GetResourcesDir() + kFallbackWallpaper);
}

void UltraDesktopWindow::LoadWallpaper(UltraDesktopWallpaper& wallpaper) const {
    const std::string fit = liveWallpaper_ ? liveWallpaper_->Fit() : settings_.wallpaperFit;
    wallpaper.SetFitMode(fit == "whole"     ? ImageFitMode::Contain
                         : fit == "stretch" ? ImageFitMode::Fill
                                            : ImageFitMode::Cover);
    if (const auto earth = liveWallpaper_ ? liveWallpaper_->Image() : nullptr; earth && wallpaper.LoadFromImage(earth)) {
        wallpaper.SetBackgroundColor(Colors::Black);   // space, beside a whole picture
        wallpaper.SetCaption(liveWallpaper_->Caption());
        return;
    }
    wallpaper.SetBackgroundColor(Colors::Transparent);
    wallpaper.SetCaption({});
    const std::string path = WallpaperPath();
    if (wallpaperPictures_ && UltraDesktopWallpaperPictures::Makes(path)) {
        // A drawing, a 3D model, a layered image: a picture of it in this
        // screen's size. Until it is there, what is shown stays; until the
        // screen's size is known, TickWallpaperPictures waits for it.
        const Size2Di& size = at_->wallpaperSize;
        const auto made = wallpaperPictures_->Picture(path, size.width, size.height, at_->window->GetDeviceScale(),
                                                      wallpaper.GetFitMode());
        if (made.picture && wallpaper.LoadFromPixmap(made.picture)) return;
        if (made.making || size.width <= 0 || size.height <= 0) return;
    } else if (wallpaper.LoadFromFile(path)) {
        return;
    }
    // An AVIF this build cannot read (no libheif): the same picture as JPEG.
    const std::string twin = JpegTwin(path);
    if (!twin.empty() && wallpaper.LoadFromFile(twin)) return;
    // Anything else unreadable: the framework's landscape rather than an
    // empty desktop.
    const std::string fallback = NormalizePath(GetResourcesDir() + kFallbackWallpaper);
    debugOutput << "UltraDesktop: the wallpaper \"" << path << "\" could not be read, showing " << fallback
                << std::endl;
    if (path != fallback) wallpaper.LoadFromFile(fallback);
}

// The bars of every screen, from the settings as they are now.
void UltraDesktopWindow::BuildLayout() {
    HidePreviews();
    hoveredGroup_.clear();   // its button goes
    trayMenus_.clear();
    ClosePanels(false);
    if (trayHost_.IsRunning()) trayDirty_.store(true);
    windowsDirty_.store(true);
    haveLastActivity_ = false;
    desktopCount_ = std::clamp(DesiredDesktopCount(), 1, 9);

    // The pins, against what is installed now.
    pinnedEntries_.clear();
    for (const std::string& key : settings_.pinnedApps) {
        for (const UCDesktopEntry& entry : Applications()) {
            if (PinKey(entry) == key) {
                pinnedEntries_.push_back(entry);
                break;
            }
        }
    }

    // The panels the bars open follow the bars' theme from their next opening.
    SetPanelTheme(settings_.theme);
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
    if (toasts_) toasts_->SetStyle(ToastStyle());   // the toasts with them, also the ones on screen
#endif
    // The board takes the theme of the bars, the place and the units.
    if (widgetBoard_) widgetBoard_->Sync();

    ForEachScreen([this]() { BuildScreen(); });
    PlaceNotifications();
}

// The panels that hang on an item of the bars close when the bars are built
// anew. A pairing, a device's panel and the clipboard stay then, and close
// only when the screen they are on goes.
void UltraDesktopWindow::ClosePanels(bool all) {
    if (trayPanel_ && trayPanel_->IsOpen()) trayPanel_->Close();
    if (clockPanel_ && clockPanel_->IsOpen()) clockPanel_->Close();
    if (volumePanel_ && volumePanel_->IsOpen()) volumePanel_->Close();
    if (wifiPanel_ && wifiPanel_->IsOpen()) wifiPanel_->Close();
    if (weatherPanel_ && weatherPanel_->IsOpen()) weatherPanel_->Close();
    if (!all) return;
    if (bluetoothPanel_ && bluetoothPanel_->IsOpen()) bluetoothPanel_->Close();
    if (clipboardPanel_ && clipboardPanel_->IsOpen()) clipboardPanel_->Close();
    for (const auto& [device, panel] : devicePanels_) {
        if (panel && panel->IsOpen()) panel->Close();
    }
}

// The bars and the wallpaper of the screen in use.
void UltraDesktopWindow::BuildScreen() {
    if (at_->root) at_->window->RemoveChild(at_->root);
    {
        // Everything of the last build goes; the screen itself stays.
        DeskScreen fresh;
        fresh.key = at_->key;
        fresh.window = at_->window;
        fresh.area = at_->area;
        fresh.bars = settings_.BarsOn(at_->key);
        // A bar with a window of its own stays open while it is filled anew,
        // or closes: the window does not go and come back at every change.
        fresh.dock = std::move(at_->dock);
        if (fresh.dock && (fresh.bars.layout != "dock" || !fresh.bars.taskbar)) {
            fresh.dock->CloseBar();
            fresh.dock.reset();
        }
        fresh.hidingTaskbar = std::move(at_->hidingTaskbar);
        if (fresh.hidingTaskbar && (fresh.bars.layout != "bars" || !fresh.bars.taskbar ||
                                    settings_.taskbarShow == "always")) {
            fresh.hidingTaskbar->CloseBar();
            fresh.hidingTaskbar.reset();
        }
        *at_ = std::move(fresh);
    }

    at_->root = CreateContainer("Desktop", 0, 0, 0, 0);
    at_->root->SetBackgroundColor(Bars().inset);

    if (DockLayout()) BuildDockLayout();
    else if (PanelLayout()) BuildPanelLayout();
    else BuildBarsLayout();

    // The root is sized to the window explicitly (a percentage would resolve
    // against nothing: the window's children are laid out from their own
    // size) and follows every resize.
    at_->window->AddChild(at_->root);
    int width = 0, height = 0;
    at_->window->GetWindowSize(width, height);
    LayoutForSize(static_cast<float>(width), static_cast<float>(height));
    PlaceEdgeBar(width, height);
    at_->window->onWindowResize = [this, screen = std::weak_ptr<DeskScreen>(at_)](int w, int h) {
        const std::shared_ptr<DeskScreen> resized = screen.lock();
        if (!resized) return;
        const ScreenScope here(*this, resized);
        LayoutForSize(static_cast<float>(w), static_cast<float>(h));
        PlaceEdgeBar(w, h);
    };
    ReserveBarEdges();
}

// ===== THE LAYOUTS =====

bool UltraDesktopWindow::DockLayout() const {
    return at_->bars.layout == "dock";
}

bool UltraDesktopWindow::PanelLayout() const {
    return at_->bars.layout == "panel";
}

// "bars": the taskbar and the toolbar, each on its edge. A lying bar runs
// the screen's whole width, an upright one between the lying ones; on the
// same edge the taskbar is the outer one.
//   [lying bars at the top]
//   [upright bars | work area | upright bars]
//   [lying bars at the bottom]
// A taskbar that hides is none of these: it lies over the work area, in a
// window of its own (UltraDesktopHidingBar).
void UltraDesktopWindow::BuildBarsLayout() {
    const ScreenBars& bars = at_->bars;
    std::shared_ptr<UltraCanvasContainer> taskbar, toolbar;
    if (bars.taskbar) taskbar = BuildTaskbar(IsVerticalEdge(bars.taskbarEdge));
    if (bars.toolbar) toolbar = IsVerticalEdge(bars.toolbarEdge) ? BuildToolbar() : BuildStrip(false, false);
    at_->workArea = BuildWorkArea();
    at_->workArea->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    if (taskbar && settings_.taskbarShow != "always") {
        if (!at_->hidingTaskbar) {
            at_->hidingTaskbar = std::make_shared<UltraDesktopHidingBar>("HidingTaskbar");
            at_->hidingTaskbar->staysOpen = PreviewsOpenHere();
        }
        at_->hidingTaskbar->Fill(settings_.taskbarShow, bars.taskbarEdge, Bars().separator, taskbar);
        taskbar.reset();
    }

    const auto add = [](const std::shared_ptr<UltraCanvasContainer>& to,
                        const std::shared_ptr<UltraCanvasContainer>& bar, TaskbarEdge lies, TaskbarEdge edge) {
        if (bar && lies == edge) to->AddChild(bar);
    };
    auto middle = CreateContainer("Middle", 0, 0, 0, 0);
    middle->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    middle->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    add(middle, taskbar, bars.taskbarEdge, TaskbarEdge::Left);
    add(middle, toolbar, bars.toolbarEdge, TaskbarEdge::Left);
    middle->AddChild(at_->workArea);
    add(middle, toolbar, bars.toolbarEdge, TaskbarEdge::Right);
    add(middle, taskbar, bars.taskbarEdge, TaskbarEdge::Right);

    at_->root->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    add(at_->root, taskbar, bars.taskbarEdge, TaskbarEdge::Top);
    add(at_->root, toolbar, bars.toolbarEdge, TaskbarEdge::Top);
    at_->root->AddChild(middle);
    add(at_->root, toolbar, bars.toolbarEdge, TaskbarEdge::Bottom);
    add(at_->root, taskbar, bars.taskbarEdge, TaskbarEdge::Bottom);
}

// "dock": a strip along the top (the toolbar) with the ULTRA OS settings, the
// organiser, the info panel and the clock; the Applications button, the
// running applications and the pins on a dock (the taskbar) at the screen's
// foot (UltraDesktopDock). Without it the strip has the Applications button.
void UltraDesktopWindow::BuildDockLayout() {
    at_->root->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    if (at_->bars.toolbar) at_->root->AddChild(BuildStrip(true, !at_->bars.taskbar));
    at_->workArea = BuildWorkArea();
    at_->workArea->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    at_->root->AddChild(at_->workArea);
    if (!at_->bars.taskbar) return;

    // The dock: the Applications button, the running applications, the pins.
    const DockMeasures size = settings_.dock.Measures();
    auto apps = MakeGroup("Dock.Apps", false, false, true);
    AddBarButton(apps, "apps", Tr("Applications"), IconPath("apps.svg"), [this]() { OpenAppStarter(); });
    SizeGroupItems(apps, size.button, size.icon);
    NameDockItems(apps);
    at_->running = BuildRunningGroup(false);
    auto pinned = BuildPinnedGroup(false, true);
    SizeGroupItems(pinned, size.button, size.icon);
    NameDockItems(pinned);

    if (!at_->dock) {
        at_->dock = std::make_shared<UltraDesktopDock>("Dock");
        at_->dock->staysOpen = PreviewsOpenHere();
        at_->dock->onMenu = [this](int x, int y) { ShowBarMenu(x, y); };
    }
    at_->dock->Fill(settings_.dock, {Bars().bar, Bars().inset, Bars().ink, Bars().hover, Bars().active, Bars().separator},
                    kBarSpacing, apps, at_->running, pinned);
}

// An item's name is over it while the pointer is on the dock
// (DockSettings::names) - what its tooltip says elsewhere, and would say a
// second time beside it.
void UltraDesktopWindow::NameDockItems(const std::shared_ptr<UltraCanvasToolbar>& group) {
    if (!settings_.dock.names) return;
    for (const auto& item : group->GetItems()) {
        item->SetAccessibleName(item->GetTooltip());
        item->SetTooltip("");
    }
}

// What a button of the running applications is called on the dock: the
// application's name, not its class.
std::string UltraDesktopWindow::ApplicationName(const DesktopWindowInfo& window) {
    const UCDesktopEntry* entry = UltraCanvasDesktopShell::MatchApplication(window, Applications());
    if (entry && !entry->name.empty()) return entry->name;
    return !window.appClass.empty() ? window.appClass : window.title;
}

std::function<bool()> UltraDesktopWindow::PreviewsOpenHere() {
    return [this, screen = std::weak_ptr<DeskScreen>(at_)]() {
        return previews_ && previews_->IsOpen() && previewScreen_.lock() == screen.lock();
    };
}

UltraDesktopEdgeBar* UltraDesktopWindow::EdgeBar() const {
    if (at_->dock) return at_->dock.get();
    return at_->hidingTaskbar.get();
}

void UltraDesktopWindow::PlaceEdgeBar(int width, int height) {
    if (!at_->window) return;
    if (at_->dock) at_->dock->OpenOn(*at_->window, width, height);
    if (!at_->hidingTaskbar) return;
    // Along its edge, over what the toolbar leaves of the screen.
    const EdgeRoom room = RoomOfBars(at_->bars);
    const float right = static_cast<float>(width - room.right), bottom = static_cast<float>(height - room.bottom);
    Rect2Df place(static_cast<float>(room.left), static_cast<float>(room.top), right - static_cast<float>(room.left),
                  bottom - static_cast<float>(room.top));
    const TaskbarEdge edge = at_->bars.taskbarEdge;
    constexpr float kThick = static_cast<float>(kBarThickness);
    if (edge == TaskbarEdge::Right) place.x = right - kThick;
    if (edge == TaskbarEdge::Bottom) place.y = bottom - kThick;
    (IsVerticalEdge(edge) ? place.width : place.height) = kThick;
    at_->hidingTaskbar->OpenOn(*at_->window, place, width, height);
}

void UltraDesktopWindow::CheckEdgeBar() {
    UltraDesktopEdgeBar* bar = EdgeBar();
    if (!bar || !bar->IsOpen() || !at_->window) return;
    // The bar's place on the screen, in the pixels the windows are measured in
    const Rect2Df place = bar->PlaceInSight();
    const int left = ScreenX(place.x), right = ScreenX(place.x + place.width);
    const int top = ScreenY(place.y), bottom = ScreenY(place.y + place.height);
    bool covered = false, fullscreen = false;
    for (const FrontWindow& w : frontWindows_) {
        int x = 0, y = 0, width = 0, height = 0;
        if (!UltraCanvasDesktopShell::GetWindowBounds(w.id, x, y, width, height)) {
            // Nobody tells a window's place on Wayland; a maximized one's is known.
            covered = covered || w.maximized;
            continue;
        }
        if (width <= 0 || height <= 0) continue;
        covered = covered || (x < right && x + width > left && y < bottom && y + height > top);
        // All of the screen, and not for being maximized: a film, a game. The
        // window system keeps the bar below it where docks are known.
        fullscreen = fullscreen || (w.active && !w.maximized && x <= at_->area.x && y <= at_->area.y &&
                                    x + width >= at_->area.x + at_->area.width &&
                                    y + height >= at_->area.y + at_->area.height);
    }
    bar->SetSurroundings(covered, fullscreen);
}

// The toolbar lying along the top or the bottom edge: the organiser, the info
// panel, the weather and the clock at its right end.
std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildStrip(bool withSystem, bool withApps) {
    auto strip = CreateContainer("Strip", 0, 0, 0, 0);
    strip->SetBackgroundColor(Bars().bar);
    strip->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kStripHeight));
    strip->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    strip->layoutItem.SetFlexShrink(0.0f);

    if (withSystem) {
        auto system = BuildSystemGroup(false, withApps);
        strip->AddChild(system);
        auto wave1 = CreateWaveSeparator("Strip.Wave1", false, Bars().bar, Bars().inset, kWaveLength);
        wave1->SetFlipped(true);
        // The logo fills its button, so the wave after it keeps its distance:
        // no tuck on this side. After the Applications button there is one.
        if (withApps) TuckAgainstWave(system, wave1, false, true);
        strip->AddChild(wave1);
    }

    at_->organiser = BuildOrganiserGroup(false, false);
    strip->AddChild(at_->organiser);
    auto wave2 = CreateWaveSeparator("Strip.Wave2", false, Bars().inset, Bars().bar, kWaveLength);
    TuckAgainstWave(at_->organiser, wave2, false, true);
    strip->AddChild(wave2);

    // The info panel takes what is left and keeps to the right, beside the
    // clock; what does not fit folds into its chevron's menu.
    at_->info = BuildInfoGroup(false, false);
    at_->info->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    strip->AddChild(at_->info);
    if (settings_.widgets.weatherOnBar) strip->AddChild(BuildWeatherItem(true));
    strip->AddChild(BuildClock(ClockPlace::Lying));
    ApplySpeakerHere();
    return strip;
}

// "panel": one panel on the side that says what the bars' icons only show -
// the running applications as rows with their windows' titles, the main
// services (Wi-Fi, Bluetooth, loudspeaker, battery) with their values.
void UltraDesktopWindow::BuildPanelLayout() {
    at_->root->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    // One panel with both: there while either of the two is on.
    if (at_->bars.Empty()) {
        at_->workArea = BuildWorkArea();
        at_->workArea->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        at_->root->AddChild(at_->workArea);
        return;
    }

    auto panel = CreateContainer("Panel", 0, 0, 0, 0);
    panel->SetBackgroundColor(Bars().bar);
    panel->SetElementSize(CSSLayout::Dimension::Px(kPanelWidth), CSSLayout::Dimension::Auto());
    panel->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    panel->SetPadding(kPanelPadding);
    panel->layoutItem.SetFlexShrink(0.0f);

    const auto caption = [this](const std::string& id, const std::string& text) {
        auto label = CreateLabel(id, 0, 0, static_cast<float>(kPanelRowWidth), 16, text);
        label->SetFontSize(10.0f);
        label->SetFontWeight(FontWeight::Bold);
        label->SetPadding(0);
        label->SetMargin(0, 0, 0, 4);
        label->SetTextColor(Bars().ink);
        label->layoutItem.SetFlexShrink(0.0f);
        return label;
    };
    // A carved-in block, as the bars' running applications and organiser are.
    const auto block = [this, &caption](const std::string& id, const std::string& text) {
        auto box = CreateContainer(id, 0, 0, 0, 0);
        box->SetBackgroundColor(Bars().inset);
        box->SetBorderRadius(10);
        box->SetPadding(kPanelBlockPad);
        box->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        box->layoutItem.SetFlexShrink(0.0f);
        box->AddChild(caption(id + ".Caption", text));
        return box;
    };

    // The ULTRA OS settings and the clock.
    auto header = CreateContainer("Panel.Header", 0, 0, 0, 0);
    header->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    header->layoutItem.SetFlexShrink(0.0f);
    auto system = BuildSystemGroup(false, false, true);
    system->SetPadding(0);
    system->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    header->AddChild(system);
    if (settings_.widgets.weatherOnBar) header->AddChild(BuildWeatherItem(true));
    header->AddChild(BuildClock(ClockPlace::Panel));
    panel->AddChild(header);

    // Applications: the Apps window, which has the search.
    auto apps = MakeGroup("Panel.Apps", true, false, true);
    apps->SetPadding(0);
    auto appsButton = AddBarButton(apps, "apps", Tr("Applications"), IconPath("apps.svg"),
                                   [this]() { OpenAppStarter(); });
    appsButton->SetText(Tr("Applications"));
    StyleRowButton(appsButton, static_cast<float>(kPanelInner));
    {
        ButtonStyle style = appsButton->GetStyle();
        style.normalColor = Bars().inset;
        appsButton->SetStyle(style);
    }
    panel->AddChild(apps);

    // The organiser: the desktops in a row of their own, the tools under them.
    auto desktops = block("Panel.Desktops", Tr("Desktops"));
    at_->organiser = BuildOrganiserGroup(false, true);
    at_->organiser->SetPadding(0);
    if (at_->desktopBar) {
        at_->desktopBar->SetPadding(0);
        const int count = std::max(1, desktopCount_);
        const float width = std::floor((kPanelRowWidth - (count - 1) * kBarSpacing) / count);
        for (const auto& item : at_->desktopBar->GetItems()) {
            if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item)) {
                button->SetElementSize(Size2Df(width, static_cast<float>(kPanelRowHeight)));
            }
        }
        desktops->AddChild(at_->desktopBar);
    }
    desktops->AddChild(at_->organiser);
    panel->AddChild(desktops);

    // The running applications: rows, taking what the panel has left.
    auto runningBlock = block("Panel.Running", Tr("Running"));
    runningBlock->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    at_->running = BuildRunningGroup(true);
    at_->running->SetPadding(0);
    {
        ToolbarAppearance look = at_->running->GetAppearance();
        look.itemSpacing = 2.0f;
        look.centerIcons = false;
        at_->running->SetAppearance(look);
    }
    at_->running->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    runningBlock->AddChild(at_->running);
    panel->AddChild(runningBlock);

    // The pins.
    auto pins = CreateContainer("Panel.Pinned", 0, 0, 0, 0);
    pins->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pins->layoutItem.SetFlexShrink(0.0f);
    // The applications pinned to the bar - several, so the caption is plural
    // where a language marks it; the standard set's "Pinned" is the state of
    // one item (a pinned place in the file dialog) and reads singular there.
    pins->AddChild(caption("Panel.Pinned.Caption", TrC("applications", "Pinned")));
    auto pinned = BuildPinnedGroup(false, true);
    pinned->SetPadding(0);
    pinned->SetOverflowMode(ToolbarOverflowMode::Scroll);
    pins->AddChild(pinned);
    panel->AddChild(pins);

    // The services: the main ones as rows that say their value, the others
    // as icons, the least used folded into the chevron's menu.
    at_->info = BuildInfoGroup(false, true);
    at_->info->SetPadding(0);
    at_->info->layoutItem.SetFlexShrink(0.0f);
    if (at_->infoRows) {
        at_->infoRows->SetPadding(0);
        at_->infoRows->layoutItem.SetFlexShrink(0.0f);
        panel->AddChild(at_->infoRows);
    }
    panel->AddChild(at_->info);
    ApplySpeakerHere();

    at_->workArea = BuildWorkArea();
    at_->workArea->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    const bool onTheRight = at_->bars.taskbarEdge == TaskbarEdge::Right;
    if (!onTheRight) at_->root->AddChild(panel);
    at_->root->AddChild(at_->workArea);
    if (onTheRight) at_->root->AddChild(panel);
}

// A row of the panel layout: the icon, then the words, from the left.
void UltraDesktopWindow::StyleRowButton(const std::shared_ptr<UltraCanvasButton>& button, float width) {
    if (!button) return;
    ButtonStyle style = button->GetStyle();
    style.fontSize = 12;
    style.textAlign = TextAlignment::Left;
    button->SetStyle(style);
    button->SetIconPosition(ButtonIconPosition::Left);
    button->SetIconSpacing(10);
    button->SetElementSize(Size2Df(width, static_cast<float>(kPanelRowHeight)));
    button->SetPadding(0, 8);
}

void UltraDesktopWindow::SizeGroupItems(const std::shared_ptr<UltraCanvasToolbar>& group, int box, int icon) {
    if (!group) return;
    for (const auto& item : group->GetItems()) {
        if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item)) {
            button->SetElementSize(Size2Df(static_cast<float>(box), static_cast<float>(box)));
            button->SetIconSize(icon, icon);
        }
    }
}

// The info panel's rows say what the bars' tooltips say: "Wi-Fi: HomeNet".
void UltraDesktopWindow::SyncInfoRows() {
    if (!at_->infoRows) return;
    for (const auto& item : at_->infoRows->GetItems()) {
        auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item);
        if (!button) continue;
        // Of several lines the first: a row has one.
        const std::string tooltip = button->GetTooltip();
        const std::string words = ShortenWords(tooltip.substr(0, tooltip.find('\n')), kPanelLabelBytes);
        if (button->GetText() != words) button->SetText(words);
    }
}

// The toolbar an info item is on: the rows of the panel layout for the
// services it spells out, else the info panel itself.
UltraCanvasToolbar* UltraDesktopWindow::InfoBar(const std::string& id) const {
    if (at_->infoRows && at_->infoRows->GetItemIndex(id) >= 0) return at_->infoRows.get();
    return at_->info.get();
}

std::shared_ptr<UltraCanvasUIElement> UltraDesktopWindow::InfoWidget(const std::string& id) const {
    UltraCanvasToolbar* bar = InfoBar(id);
    return bar ? bar->GetWidget(id) : nullptr;
}

TaskbarEdge UltraDesktopWindow::ToolbarSide() const {
    if (DockLayout()) return TaskbarEdge::Top;
    if (PanelLayout()) return at_->bars.taskbarEdge == TaskbarEdge::Right ? TaskbarEdge::Right : TaskbarEdge::Left;
    return at_->bars.toolbarEdge;
}

int UltraDesktopWindow::ToolbarMenuX(int windowX, int width) const {
    return ToolbarSide() == TaskbarEdge::Left ? windowX : windowX - width;
}

// A panel of the bars opens beside the item it belongs to, on the side the
// bar has room on: beside an upright bar, under one along the top, above one
// along the bottom. `lift`: how far above the item its top goes, beside a
// bar. With no item to go by, in the work area's upper right corner.
Point2Di UltraDesktopWindow::CornerBeside(const Rect2Df& anchor, float lift, int width, int height) const {
    constexpr float kGap = 10;
    if (anchor.width <= 0 || anchor.height <= 0) {
        const Rect2Df room = FreeWorkArea(*at_);
        return Point2Di(ScreenX(room.x + room.width - kGap), ScreenY(room.y + kGap));
    }
    const auto physical = [this](int logical) { return at_->window->LogicalToPhysical(logical); };
    switch (ToolbarSide()) {
        case TaskbarEdge::Top:
            return Point2Di(ScreenX(anchor.x + anchor.width), ScreenY(anchor.y + anchor.height + 8));
        case TaskbarEdge::Bottom:
            return Point2Di(ScreenX(anchor.x + anchor.width), ScreenY(anchor.y - 8) - physical(height));
        case TaskbarEdge::Left: {
            // The panel layout's items lie in rows: right of the panel.
            const float edge = PanelLayout() ? static_cast<float>(kPanelWidth) : anchor.x + anchor.width;
            return Point2Di(ScreenX(edge + kGap) + physical(width), ScreenY(anchor.y - lift));
        }
        case TaskbarEdge::Right:
        default: {
            const float edge = PanelLayout() && at_->root ? at_->root->GetWidth() - kPanelWidth : anchor.x;
            return Point2Di(ScreenX(edge - kGap), ScreenY(anchor.y - lift));
        }
    }
}

void UltraDesktopWindow::OpenBeside(UltraDesktopPopupPanel& panel, const Rect2Df& anchor, float lift) {
    if (!at_->window) return;
    panel.SetScreenArea(at_->area.x, at_->area.y, at_->area.width, at_->area.height);
    panel.SetParentWindow(at_->window.get());
    const Point2Di corner = CornerBeside(anchor, lift, panel.Width(), panel.Height());
    panel.Open(corner.x, corner.y);
}

UltraDesktopWindow::EdgeRoom UltraDesktopWindow::RoomOfBars(const ScreenBars& bars) const {
    EdgeRoom room;
    if (bars.layout == "dock") {
        // The strip above, and below the dock alone: a window that comes
        // down to it has it lie on the edge, without the gap it floats over -
        // or nothing, for one that hides.
        if (bars.toolbar) room.top = kStripHeight;
        if (bars.taskbar) room.bottom = settings_.dock.Reserves();
        return room;
    }
    const auto lies = [&room](TaskbarEdge edge, int upright, int lying) {
        switch (edge) {
            case TaskbarEdge::Left:   room.left += upright; break;
            case TaskbarEdge::Right:  room.right += upright; break;
            case TaskbarEdge::Top:    room.top += lying; break;
            case TaskbarEdge::Bottom: room.bottom += lying; break;
        }
    };
    if (bars.layout == "panel") {
        if (!bars.Empty()) {
            lies(bars.taskbarEdge == TaskbarEdge::Right ? TaskbarEdge::Right : TaskbarEdge::Left, kPanelWidth, 0);
        }
        return room;
    }
    if (bars.taskbar && settings_.taskbarShow == "always") lies(bars.taskbarEdge, kBarThickness, kBarThickness);
    if (bars.toolbar) lies(bars.toolbarEdge, kInfoPanelWidth, kStripHeight);
    return room;
}

UltraDesktopWindow::EdgeRoom UltraDesktopWindow::RoomOverWorkArea(const ScreenBars& bars) const {
    EdgeRoom room;
    if (!bars.taskbar) return room;
    if (bars.layout == "dock") {
        const DockMeasures size = settings_.dock.Measures();
        if (settings_.dock.show != "hide") room.bottom = size.Thickness() + size.gap;
    } else if (bars.layout == "bars" && settings_.taskbarShow == "dodge") {
        switch (bars.taskbarEdge) {
            case TaskbarEdge::Left:   room.left = kBarThickness; break;
            case TaskbarEdge::Right:  room.right = kBarThickness; break;
            case TaskbarEdge::Top:    room.top = kBarThickness; break;
            case TaskbarEdge::Bottom: room.bottom = kBarThickness; break;
        }
    }
    return room;
}

Rect2Df UltraDesktopWindow::FreeWorkArea(const DeskScreen& screen) const {
    if (!screen.workArea) return Rect2Df(0, 0, 0, 0);
    Rect2Df area = screen.workArea->GetBoundsInWindow();
    const EdgeRoom room = RoomOverWorkArea(screen.bars);
    area.x += static_cast<float>(room.left);
    area.y += static_cast<float>(room.top);
    area.width = std::max(0.0f, area.width - static_cast<float>(room.left + room.right));
    area.height = std::max(0.0f, area.height - static_cast<float>(room.top + room.bottom));
    return area;
}

void UltraDesktopWindow::ReserveBarEdges() {
    if (!at_->window) return;
    // The bars' room in the physical pixels the window manager measures in.
    // Through the module, so the desktop never touches the window system
    // itself.
    const auto physical = [this](int logical) { return at_->window->LogicalToPhysical(logical); };
    const EdgeRoom room = RoomOfBars(at_->bars);
    UltraCanvasDesktopShell::ReserveScreenEdges(NativeHandleId(at_->window->GetNativeHandle()), physical(room.left),
                                                physical(room.right), physical(room.top), physical(room.bottom));
}

void UltraDesktopWindow::LayoutForSize(float width, float height) {
    if (!at_->root || !at_->window) return;
    at_->root->SetElementAbsolutePosition(Point2Df(0, 0));
    at_->root->SetElementSize(Size2Df(std::max(1.0f, width), std::max(1.0f, height)));
    at_->root->InvalidateLayout();
    at_->window->AddDirtyRectangle(Rect2Di(0, 0, static_cast<int>(width), static_cast<int>(height)));
}

std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::MakeGroup(const std::string& id, bool vertical,
                                                                  bool inset, bool clearGround) {
    auto group = std::make_shared<UltraCanvasToolbar>(id, 0, 0, 0, 0);
    group->SetOrientation(vertical ? ToolbarOrientation::Vertical : ToolbarOrientation::Horizontal);
    ToolbarAppearance look = ToolbarAppearance::Flat();
    // `clearGround`: the group lies on a ground of its own shape (the dock's
    // rounded ends, the panel), which shows through.
    look.backgroundColor = clearGround ? Colors::Transparent : inset ? Bars().inset : Bars().bar;
    look.foregroundColor = Bars().ink;
    look.hoverBackgroundColor = Bars().hover;
    look.activeBackgroundColor = Bars().active;
    look.separatorColor = Bars().separator;
    look.iconSize = ToolbarIconSize::Large;
    look.showIconLabels = false;
    look.centerIcons = true;
    look.itemSpacing = kBarSpacing;
    group->SetAppearance(look);
    group->SetPadding(6, 4);
    // A bar lies along an edge of the screen: a count wider than a round
    // badge ("99+" unread, "12" windows) widens towards its icon's middle,
    // or its outer part would lie past the bar and be cut off.
    group->SetItemBadgeGrowInward(true);
    group->layoutItem.SetFlexShrink(0.0f);
    group->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    InstallBarMenu(group);
    return group;
}

void UltraDesktopWindow::TuckAgainstWave(const std::shared_ptr<UltraCanvasToolbar>& group,
                                         const std::shared_ptr<UltraCanvasWaveSeparator>& wave,
                                         bool vertical, bool waveAfterGroup) {
    // The wave reaches over the inner margin of the group's nearest button
    // (half the box less the icon, for the kBarButton / kBarIcon items
    // StyleBarButton makes) to kWaveGap from its icon. MakeGroup's padding:
    // 6 across the bar's ends, 4 along its sides.
    TuckAgainstWave(group, wave, vertical, waveAfterGroup,
                    static_cast<float>(kBarButton - kBarIcon) / 2.0f - kWaveGap, 6.0f, 4.0f);
}

void UltraDesktopWindow::TuckAgainstWave(const std::shared_ptr<UltraCanvasToolbar>& group,
                                         const std::shared_ptr<UltraCanvasWaveSeparator>& wave,
                                         bool vertical, bool waveAfterGroup, float reach, float pad,
                                         float side) {
    // The group loses its padding on the wave's side, and the wave reaches
    // `reach` over the group's nearest button.
    if (vertical) {
        if (waveAfterGroup) {
            group->SetPadding(pad, side, 0, side);
            wave->SetMargin(-reach, 0, 0, 0);
        } else {
            group->SetPadding(0, side, pad, side);
            wave->SetMargin(0, 0, -reach, 0);
        }
    } else {
        if (waveAfterGroup) {
            group->SetPadding(pad, 0, pad, side);
            wave->SetMargin(0, 0, 0, -reach);
        } else {
            group->SetPadding(pad, side, pad, 0);
            wave->SetMargin(0, -reach, 0, 0);
        }
    }
}

void UltraDesktopWindow::StyleBarButton(const std::shared_ptr<UltraCanvasButton>& button) {
    if (!button) return;
    ButtonStyle style = button->GetStyle();
    style.normalColor = Colors::Transparent;
    style.hoverColor = Bars().hover;
    style.pressedColor = Bars().active;
    style.normalTextColor = Bars().ink;
    style.hoverTextColor = Bars().ink;
    style.pressedTextColor = Bars().ink;
    style.borderWidth = 0;
    style.cornerRadius = 8;
    style.fontSize = 15;
    style.useIconAsMask = true;
    button->SetStyle(style);
    button->SetIconSize(kBarIcon, kBarIcon);
    button->SetElementSize(Size2Df(static_cast<float>(kBarButton), static_cast<float>(kBarButton)));
    button->SetPadding(0);
}

std::shared_ptr<UltraCanvasButton> UltraDesktopWindow::AddBarButton(
        const std::shared_ptr<UltraCanvasToolbar>& group, const std::string& id,
        const std::string& tooltip, const std::string& icon, std::function<void()> onClick) {
    auto button = group->AddButton(id, "", icon, std::move(onClick));
    StyleBarButton(button);
    button->SetTooltip(tooltip);
    return button;
}

std::shared_ptr<UltraCanvasButton> UltraDesktopWindow::AddBarToggle(
        const std::shared_ptr<UltraCanvasToolbar>& group, const std::string& id,
        const std::string& tooltip, const std::string& icon, const std::string& text,
        std::function<void(bool)> onToggle) {
    auto button = group->AddToggleButton(id, text, icon, std::move(onToggle));
    StyleBarButton(button);
    button->SetTooltip(tooltip);
    return button;
}

// The groups the bars are made of, one builder each, so every layout
// (DesktopSettings::layout) puts the same groups together its own way.

std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::BuildSystemGroup(bool vertical, bool withApps,
                                                                         bool clearGround) {
    // 1. System: ULTRA OS settings and the app starter.
    auto system = MakeGroup("Taskbar.System", vertical, false, clearGround);
    // The ULTRA OS logo in its own colours, the lettering under the emblem,
    // larger than the other items so that the lettering can be read: across
    // the whole of an upright bar, as high as a lying one. The variant drawn
    // for the theme's ground.
    auto settingsButton = AddBarButton(system, "settings", Tr("ULTRA OS settings"), IconPath(Bars().logo),
                                       [this]() { OpenSystemSettings(); });
    settingsButton->SetUseIconAsMask(false);
    // An upright bar gives the logo its whole width. A lying one (the
    // taskbar on the top or bottom edge, the dock layout's strip) has an
    // item's height for it; the panel layout's header, with no bar around
    // it (clearGround), the bar's thickness.
    const int room = vertical || clearGround ? kBarThickness - 2 * kLogoMargin : kBarButton;
    const int logoWidth = vertical ? room - 2 * kLogoMargin
                                   : (room - 2 * kLogoMargin) * kLogoWidth / kLogoHeight;
    const int logoHeight = logoWidth * kLogoHeight / kLogoWidth;
    settingsButton->SetElementSize(Size2Df(static_cast<float>(logoWidth + 2 * kLogoMargin),
                                           static_cast<float>(logoHeight + 2 * kLogoMargin)));
    settingsButton->SetIconSize(logoWidth, logoHeight);
    settingsButton->onContextMenu = [this](int x, int y) { ShowSettingsButtonMenu(x, y); };
    if (withApps) {
        AddBarButton(system, "apps", Tr("Applications"), IconPath("apps.svg"),
                     [this]() { OpenAppStarter(); });
    }
    return system;
}

// Fills the bar it is in, scrolls when full; dragged into another order
// where the order is the person's (DesktopSettings::appOrder).
std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::BuildRunningGroup(bool vertical) {
    auto running = MakeGroup("Taskbar.Running", vertical, true);
    running->SetOverflowMode(ToolbarOverflowMode::Scroll);
    running->EnableItemReordering(settings_.appOrder == "manual");
    running->onItemReordered = [this](int, int) { NoteRunningDragged(); };
    return running;
}

// The RAM disc (unless switched off in the settings), UltraFiler and the
// person's own pins.
std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::BuildPinnedGroup(bool vertical, bool clearGround) {
    auto pinned = MakeGroup("Taskbar.Pinned", vertical, false, clearGround);
    if (!settings_.ramDiscPath.empty()) {
        const std::string tip = settings_.ramDiscPath == kRamDiscFromFiler
                ? Tr("RAM disc")
                : TrF("RAM disc ({0})", settings_.ramDiscPath);
        AddBarButton(pinned, "ramdisc", tip, IconPath("ramdisc.svg"),
                     [this]() { OpenRamDisc(); });
    }
    // UltraFiler in its own colours, and the button its windows are on
    // (OnFilerToggled); another file manager keeps the bar's folder glyph
    // and its windows stay on the running bar.
    if (FilerIsUltraFiler()) {
        auto filer = AddBarToggle(pinned, "filer", "UltraFiler", AppIconPath("UltraFiler.svg"), "",
                                  [this](bool on) { OnFilerToggled(on); });
        filer->SetUseIconAsMask(false);
        // On the release, as a running application's button.
        filer->SetToggleOnRelease(true);
        filer->onContextMenu = [this](int x, int y) { ShowFilerMenu(x, y); };
        at_->pinnedBar = pinned;
    } else {
        AddBarButton(pinned, "filer", "UltraFiler", IconPath("ultrafiler.svg"),
                     [this]() { OpenFiler(); });
        at_->pinnedBar.reset();
    }
    // The user's own pins, in the order they were pinned, with the
    // applications' icons in their own colours.
    for (const UCDesktopEntry& entry : pinnedEntries_) {
        std::string text;
        if (entry.iconFile.empty() && !entry.name.empty()) {
            text = entry.name.substr(0, 1);
            std::transform(text.begin(), text.end(), text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        }
        const UCDesktopEntry launched = entry;
        auto button = pinned->AddButton("pin:" + PinKey(entry), text, entry.iconFile, [this, launched]() {
            std::string error;
            if (!UltraCanvasDesktopShell::LaunchApplication(launched, {}, &error)) {
                debugOutput << "UltraDesktop: could not start " << launched.name << ": " << error << std::endl;
                UltraCanvasAlert::Error(TrF("Could not start {0}: {1}", launched.name, error), "UltraDesktop", nullptr,
                                        at_->window.get());
                return;
            }
            NoteAppStarted(launched);
        });
        StyleBarButton(button);
        ButtonStyle style = button->GetStyle();
        style.useIconAsMask = entry.iconFile.empty();
        button->SetStyle(style);
        button->SetTooltip(entry.name);
        button->onContextMenu = [this, launched](int x, int y) { ShowPinnedMenu(launched, x, y); };
    }
    // Their badges come with the next look at the windows (UpdatePinnedBadges).
    at_->pinsBar = pinned;
    at_->pinBadges.clear();
    return pinned;
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildTaskbar(bool vertical) {
    auto bar = CreateContainer("Taskbar", 0, 0, 0, 0);
    bar->SetBackgroundColor(Bars().bar);
    if (vertical) {
        bar->SetElementSize(CSSLayout::Dimension::Px(kBarThickness), CSSLayout::Dimension::Auto());
        bar->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    } else {
        bar->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kBarThickness));
        bar->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    }
    bar->layoutItem.SetFlexShrink(0.0f);

    // 1. System: ULTRA OS settings and the app starter.
    auto system = BuildSystemGroup(vertical, true);
    bar->AddChild(system);

    // The two waves mirror each other, so the running apps sit in a band
    // that narrows the same way at both ends; each wave starts 4 px past
    // the icon before it (TuckAgainstWave).
    auto wave1 = CreateWaveSeparator("Taskbar.Wave1", vertical, Bars().bar, Bars().inset, kWaveLength);
    wave1->SetFlipped(true);
    TuckAgainstWave(system, wave1, vertical, true);
    bar->AddChild(wave1);

    // 2. Running apps.
    at_->running = BuildRunningGroup(vertical);
    at_->running->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    bar->AddChild(at_->running);

    auto wave2 = CreateWaveSeparator("Taskbar.Wave2", vertical, Bars().inset, Bars().bar, kWaveLength);
    bar->AddChild(wave2);

    // 3. Pinned.
    auto pinned = BuildPinnedGroup(vertical);
    TuckAgainstWave(pinned, wave2, vertical, false);
    bar->AddChild(pinned);
    return bar;
}

// ===== THE CLOCK =====

ClockColors UltraDesktopWindow::BarClockColors() const {
    // White on black, black on white in the light theme; the seconds in the
    // look's accent.
    return {Bars().clockBack, Bars().clockInk, Bars().clockTicks, PanelColors().link};
}

ClockPlace UltraDesktopWindow::ClockPlaceHere() const {
    if (PanelLayout()) return ClockPlace::Panel;
    return DockLayout() || !IsVerticalEdge(ToolbarSide()) ? ClockPlace::Lying : ClockPlace::Upright;
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildClock(ClockPlace place) {
    at_->clock = std::make_unique<UltraDesktopToolbarClock>("Clock", place, BarClockColors());
    // A left click opens the clock panel; a right click the clock's settings.
    at_->clock->onPress = [this](const UCEvent& event) {
        if (event.type != UCEventType::MouseDown) return false;
        if (event.button == UCMouseButton::Left) {
            OpenClockPanel();
            return true;
        }
        if (event.button == UCMouseButton::Right) {
            OpenClockSettings();
            return true;
        }
        return false;
    };
    at_->clock->Show(settings_.clock);
    return at_->clock->Element();
}

// The words change once a minute; the clock itself keeps time on its own.
void UltraDesktopWindow::UpdateClock() {
    ForEachScreen([this]() {
        if (at_->clock) at_->clock->Update();
    });
}

void UltraDesktopWindow::OpenClockSettings() {
    if (clockSettings_ && clockSettings_->IsOpen()) {
        clockSettings_->Raise(at_->window.get());
        return;
    }
    clockSettings_ = std::make_unique<UltraDesktopClockSettings>();
    clockSettings_->Open(at_->window.get(), settings_.clock, ClockPlaceHere(), BarClockColors(),
                         [this](const ClockSettings& clock) { SetClock(clock); });
}

void UltraDesktopWindow::SetClock(const ClockSettings& clock) {
    if (settings_.clock == clock) return;
    settings_.clock = clock;
    SaveSettings();
    // In place: the bars stay as they are, only the clock is another one.
    ForEachScreen([this]() {
        if (at_->clock) at_->clock->Show(settings_.clock);
    });
}

void UltraDesktopWindow::ShowBatteryMenu(int windowX, int windowY) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("BatteryMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(InfoItemHeader("battery"));
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Show the percentage"), settings_.batteryPercent, [this](bool on) {
        SetBatteryPercentShown(on);
    }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Battery details..."),
                                             OnThisScreen([this]() { OpenDevicePanel("battery"); })));
    // The two warning levels are UOS-Settings' (Power).
    popupMenu_->AddItem(MenuItemData::Action(Tr("Battery warnings..."), [this]() { OpenSystemSettings("power"); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    AddInfoBarItems(*popupMenu_);
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(ToolbarMenuX(windowX, 250), windowY), *at_->window, settings);
}

void UltraDesktopWindow::SetBatteryPercentShown(bool shown) {
    if (settings_.batteryPercent == shown) return;
    settings_.batteryPercent = shown;
    SaveSettings();
    // At once, from the level last read, rather than at the next reading.
    if (haveLastActivity_) {
        ApplyBattery(lastActivity_);
    } else if (!shown) {
        ForEachScreen([this]() {
            if (at_->info) InfoBar("battery")->ClearItemBadge("battery");
        });
    }
}

void UltraDesktopWindow::OpenClockPanel() {
    if (!at_->window) return;
    if (!clockPanel_) clockPanel_ = std::make_shared<UltraDesktopClockPanel>();
    if (clockPanel_->IsOpen()) {
        clockPanel_->Close();
        return;
    }
    clockPanel_->SetClock(settings_.clock);
    clockPanel_->onSettings = [this]() { OpenClockSettings(); };
    // Beside an upright toolbar, level with the clock at its top; under or
    // above the strip's clock; beside the panel's.
    const Rect2Df bounds = at_->clock ? at_->clock->Element()->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*clockPanel_, bounds, 0);
}

// ===== THE WIDGETS =====

// The weather beside the clock: on an upright toolbar under the clock, its
// picture over the temperature in the clock's colours; on a strip and in the
// panel's head before the clock, side by side.
std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildWeatherItem(bool flat) {
    const bool inPanel = flat && PanelLayout();
    const float width = flat ? (inPanel ? 58.0f : 70.0f) : static_cast<float>(kInfoPanelWidth);
    const float height = flat ? (inPanel ? 44.0f : static_cast<float>(kStripHeight)) : 46.0f;
    auto item = CreateContainer("Weather", 0, 0, 0, 0);
    item->SetBackgroundColor(Bars().clockBack);
    if (inPanel) item->SetBorderRadius(8);
    item->SetElementSize(CSSLayout::Dimension::Px(width), CSSLayout::Dimension::Px(height));
    if (flat) item->layout.SetFlexRow().SetFlexGap(2);
    else item->layout.SetFlexColumn().SetFlexGap(0);
    item->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center)
            .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    item->layoutItem.SetFlexShrink(0.0f);

    // A left click opens the weather panel; a right click offers the rest.
    const auto onClick = [this](const UCEvent& event) {
        if (event.type != UCEventType::MouseDown) return false;
        if (event.button == UCMouseButton::Left) {
            OpenWeatherPanel();
            return true;
        }
        if (event.button == UCMouseButton::Right) {
            ShowWeatherMenu(event.pointerWindow.x, event.pointerWindow.y);
            return true;
        }
        return false;
    };
    const float iconSize = flat ? 26.0f : 24.0f;
    at_->weatherIcon = CreateImageElement("WeatherIcon", iconSize, iconSize);
    at_->weatherIcon->SetElementSize(Size2Df(iconSize, iconSize));
    at_->weatherIcon->SetFitMode(ImageFitMode::Contain);
    at_->weatherIcon->layoutItem.SetFlexShrink(0.0f);
    at_->weatherIcon->SetEventCallback(onClick);
    item->AddChild(at_->weatherIcon);
    const float textWidth = flat ? width - iconSize - 4 : static_cast<float>(kInfoPanelWidth);
    at_->weatherTemperature = CreateLabel("WeatherTemperature", 0, 0, textWidth, 16, "");
    at_->weatherTemperature->SetFontSize(flat ? 11.0f : 10.0f);
    at_->weatherTemperature->SetFontWeight(FontWeight::Bold);
    at_->weatherTemperature->SetPadding(0);
    at_->weatherTemperature->SetTextColor(Bars().clockInk);
    at_->weatherTemperature->SetAlignment(TextAlignment::Center);
    at_->weatherTemperature->layoutItem.SetFlexShrink(0.0f);
    at_->weatherTemperature->SetEventCallback(onClick);
    item->AddChild(at_->weatherTemperature);
    item->SetEventCallback(onClick);
    at_->weatherItem = item;
    at_->weatherStamp.clear();
    UpdateWeatherItemHere();
    return item;
}

// The picture, the temperature and the tooltip from the hub's last answer;
// changed only when one of them changes.
void UltraDesktopWindow::UpdateWeatherItem() {
    ForEachScreen([this]() { UpdateWeatherItemHere(); });
}

void UltraDesktopWindow::UpdateWeatherItemHere() {
    if (!at_->weatherItem || !at_->weatherIcon || !at_->weatherTemperature) return;
    const WidgetSettings& widgets = settings_.widgets;
    const WeatherReport* report = widgetHub_ ? widgetHub_->Weather() : nullptr;
    std::string icon = WeatherIconPath(-1, true);
    std::string text = "--";
    std::string tip;
    if (!widgets.HasPlace()) {
        tip = Tr("Weather: a click chooses the place");
    } else if (!report) {
        text = "...";
        tip = TrF("Weather in {0}: reading...", widgets.placeName);
    } else if (!report->ok) {
        tip = TrF("The weather in {0} could not be read: {1}", widgets.placeName, report->error);
    } else {
        icon = WeatherIconPath(report->code, report->day);
        text = FormatTemperature(report->temperature);
        tip = widgets.placeName + ": " + WeatherWords(report->code) + ", " + FormatTemperature(report->temperature) +
              (report->temperatureUnit.size() > 2 ? report->temperatureUnit.substr(2) : std::string());
    }
    const std::string stamp = icon + "|" + text + "|" + tip;
    if (stamp == at_->weatherStamp) return;
    at_->weatherStamp = stamp;
    at_->weatherIcon->LoadFromFile(icon);
    at_->weatherTemperature->SetText(text);
    at_->weatherItem->SetTooltip(tip);
    at_->weatherIcon->SetTooltip(tip);
    at_->weatherTemperature->SetTooltip(tip);
    if (at_->window) at_->window->RequestRedraw();
}

void UltraDesktopWindow::ShowWeatherMenu(int windowX, int windowY) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("WeatherMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Tr("Weather")));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Weather and forecast..."),
                                             OnThisScreen([this]() { OpenWeatherPanel(); })));
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Widget board"), widgetWindow_ && settings_.widgets.boardVisible,
                                               [this](bool on) { ToggleWidgetBoard(on); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Radio(Tr("Degrees Celsius"), 1, settings_.widgets.units != "imperial",
                                            [this]() { SetWeatherUnits("metric"); }));
    popupMenu_->AddItem(MenuItemData::Radio(Tr("Degrees Fahrenheit"), 1, settings_.widgets.units == "imperial",
                                            [this]() { SetWeatherUnits("imperial"); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Weather beside the clock"), settings_.widgets.weatherOnBar,
                                               [this](bool on) { SetWeatherOnBar(on); }));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Widget settings..."),
                                             [this]() { OpenSystemSettings(kWidgetSettingsPage); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

void UltraDesktopWindow::OpenWeatherPanel() {
    if (!at_->window || !widgetHub_) return;
    if (!weatherPanel_) {
        WeatherPanelHooks hooks;
        hooks.setPlace = [this](const WeatherPlace& place) { SetWeatherPlace(place); };
        hooks.setUnits = [this](const std::string& units) { SetWeatherUnits(units); };
        hooks.showOnBar = [this](bool shown) { SetWeatherOnBar(shown); };
        hooks.openBoard = [this]() { ToggleWidgetBoard(true); };
        weatherPanel_ = std::make_shared<UltraDesktopWeatherPanel>(settings_, *widgetHub_, std::move(hooks));
    }
    if (weatherPanel_->IsOpen()) {
        weatherPanel_->Close();
        return;
    }
    // Beside the weather item; without one (taken off the bar), beside the
    // clock. The widget board asks for it too, on a screen with neither.
    UseToolbarScreen();
    UltraCanvasUIElement* anchor = at_->weatherItem.get();
    if (!anchor && at_->clock) anchor = at_->clock->Element().get();
    const Rect2Df bounds = anchor ? anchor->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*weatherPanel_, bounds, 0);
}

void UltraDesktopWindow::SetWeatherPlace(const WeatherPlace& place) {
    settings_.widgets.placeName = DescribePlace(place);
    settings_.widgets.latitude = place.latitude;
    settings_.widgets.longitude = place.longitude;
    SaveSettings();
    UpdateWeatherItem();
    if (widgetBoard_) widgetBoard_->Sync();
    if (widgetHub_) widgetHub_->Tick();
}

void UltraDesktopWindow::SetWeatherUnits(const std::string& units) {
    if (!IsWeatherUnits(units) || settings_.widgets.units == units) return;
    settings_.widgets.units = units;
    SaveSettings();
    UpdateWeatherItem();
    if (widgetBoard_) widgetBoard_->Sync();
    if (widgetHub_) widgetHub_->Tick();
}

void UltraDesktopWindow::SetWeatherOnBar(bool shown) {
    if (settings_.widgets.weatherOnBar == shown) return;
    settings_.widgets.weatherOnBar = shown;
    SaveSettings();
    // The bars again, with or without the item - not from inside the
    // panel's or the menu's own event.
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        app->PostToUIThread([this]() {
            BuildLayout();
            RefreshDesktops();
        });
    }
}

void UltraDesktopWindow::SetToolPressed(const std::string& id, bool pressed) {
    ForEachScreen([this, &id, pressed]() {
        if (!at_->organiser) return;
        if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(at_->organiser->GetWidget(id))) {
            toggle->SetPressed(pressed);
        }
    });
}

void UltraDesktopWindow::ToggleWidgetBoard(bool visible) {
    // Open on another virtual desktop: the click brings it here, as the
    // Sticker board's does.
    // Or open on another screen: here in one click.
    if (!visible && widgetWindow_ && widgetWindow_->IsWindowVisible() &&
        (!widgetWindow_->IsOnCurrentDesktop() || ScreenOf(widgetScreen_) != at_)) {
        visible = true;
    }
    settings_.widgets.boardVisible = visible;
    if (visible) {
        widgetScreen_ = at_;   // on the screen it was asked for on
        ShowWidgetBoard();
        PutAwayOtherBoards("widgets");
    } else if (widgetWindow_) {
        widgetWindow_->Hide();
    }
    SetToolPressed("widgets", visible);
    SaveSettings();
}

// The board fills the work area - the space between the bars - in a
// borderless window of its own, over the applications until it is closed.
void UltraDesktopWindow::ShowWidgetBoard() {
    const std::shared_ptr<DeskScreen> screen = ScreenOf(widgetScreen_);
    if (!screen->workArea || !widgetHub_) return;
    const Rect2Df room = FreeWorkArea(*screen);
    if (settings_.widgets.firstBoard && room.width >= 10 && room.height >= 10) {
        UltraDesktopWidgetBoard::SetUpFirstBoard(settings_.widgets, room.width, room.height);
        if (widgetBoard_) widgetBoard_->Sync();
    }
    if (!widgetWindow_) {
        WindowConfig config;
        config.title = Tr("Widgets");
        config.type = WindowType::Borderless;
        const Rect2Df bounds = room;
        config.width = std::max(400, static_cast<int>(bounds.width));
        config.height = std::max(300, static_cast<int>(bounds.height));
        config.resizable = false;
        config.minimizable = false;
        config.maximizable = false;
        config.minWidth = 200;
        config.minHeight = 150;
        config.backgroundColor = PanelColors().panel;
        widgetWindow_ = CreateWindow(config);
        if (!widgetWindow_) return;
        widgetRect_ = Rect2Di(0, 0, 0, 0);
        FollowWindow(widgetWindow_.get());
        WidgetBoardHooks hooks;
        hooks.save = [this]() { SaveSettings(); };
        hooks.close = [this]() {
            at_ = ScreenOf(widgetScreen_);   // closed where it is
            ToggleWidgetBoard(false);
        };
        hooks.setPlace = [this](const WeatherPlace& place) { SetWeatherPlace(place); };
        hooks.openSettings = [this]() { OpenSystemSettings(kWidgetSettingsPage); };
        hooks.traffic = [this]() { return traffic_; };
        widgetBoard_ = std::make_shared<UltraDesktopWidgetBoard>("WidgetBoard", settings_, *widgetHub_, std::move(hooks));
        widgetWindow_->AddChild(widgetBoard_);
        auto fit = [board = widgetBoard_.get(), win = widgetWindow_.get()](int w, int h) {
            board->SetElementAbsolutePosition(Point2Df(0, 0));
            board->SetElementSize(Size2Df(static_cast<float>(std::max(1, w)), static_cast<float>(std::max(1, h))));
            board->InvalidateLayout();
            win->AddDirtyRectangle(Rect2Di(0, 0, w, h));
        };
        int w = 0, h = 0;
        widgetWindow_->GetWindowSize(w, h);
        fit(w, h);
        widgetWindow_->onWindowResize = fit;
        // Closed from outside: gone, and the button says so.
        widgetWindow_->onWindowClosed = [this]() {
            widgetBoard_.reset();
            widgetWindow_.reset();
            settings_.widgets.boardVisible = false;
            SetToolPressed("widgets", false);
        };
    }
    PlaceWidgetBoard();
    widgetWindow_->Show();
    widgetWindow_->RaiseAndFocus();
    widgetHub_->Tick();
}

// Over the work area, in screen pixels; again whenever the bars move.
void UltraDesktopWindow::PlaceWidgetBoard() {
    const ScreenScope here(*this, ScreenOf(widgetScreen_));
    if (!widgetWindow_ || !at_->workArea) return;
    const Rect2Df bounds = FreeWorkArea(*at_);
    if (bounds.width < 10 || bounds.height < 10) return;
    const Rect2Di wanted(ScreenX(bounds.x), ScreenY(bounds.y), static_cast<int>(bounds.width),
                         static_cast<int>(bounds.height));
    if (wanted.x == widgetRect_.x && wanted.y == widgetRect_.y && wanted.width == widgetRect_.width &&
        wanted.height == widgetRect_.height) {
        return;
    }
    widgetRect_ = wanted;
    widgetWindow_->SetWindowSize(wanted.width, wanted.height);
    widgetWindow_->SetWindowPosition(wanted.x, wanted.y);
}

// ===== THE LOUDSPEAKER =====

void UltraDesktopWindow::OpenVolumePanel() {
    if (!at_->window || !at_->info) return;
    if (!volumePanel_) {
        volumePanel_ = std::make_shared<UltraDesktopVolumePanel>([this]() { ReadSpeaker(); });
    }
    if (volumePanel_->IsOpen()) {
        volumePanel_->Close();
        return;
    }
    auto speaker = InfoWidget("speaker");
    const Rect2Df bounds = speaker ? speaker->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*volumePanel_, bounds, 60);
}

// ===== THE PROGRAMS THAT START WITH THE DESKTOP =====

// Each one listed in settings_.startWithDesktop, minimized, unless it runs
// already: both keep a window while they run (UltraMail's password prompt
// too), and a second start would only bring that window forward.
void UltraDesktopWindow::StartStartupPrograms() {
    const std::vector<DesktopWindowInfo> windows = UltraCanvasDesktopShell::ListWindows();
    const auto lower = [](std::string text) {
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    };
    for (const StartupProgram& program : DesktopSettings::StartupPrograms()) {
        if (!settings_.StartsWithDesktop(program.program)) continue;
        if (program.builtIn) {
            // The desktop's own Sticker board: its window made and its
            // thumbnails drawn now, shown on the first click.
            if (std::string(program.program) == "StickerBoard") PrepareCategoryBoard();
            continue;
        }
        const std::string name = lower(program.program);
        bool running = false;
        for (const DesktopWindowInfo& w : windows) {
            if (lower(w.appClass) == name || lower(w.appName) == name) running = true;
        }
        if (running) continue;
        std::string error;
        // A program started without a window (--background) has none to
        // find above: starting it again only reaches the running copy, which
        // takes a background start as nothing to do.
        if (!UltraCanvasDesktopShell::LaunchProgram(program.program, {program.arguments}, &error)) {
            debugOutput << "UltraDesktop: " << program.program << " did not start with the desktop: " << error
                        << std::endl;
        }
    }
}

// ===== THE RADIOS AND THE DEVICES =====

namespace {

std::string Lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string JoinParts(const std::vector<std::string>& parts) {
    std::string out;
    for (const std::string& part : parts) {
        if (part.empty()) continue;
        if (!out.empty()) out += " · ";
        out += part;
    }
    return out;
}

std::string UsbTitle(const USBDeviceInfo& device) {
    if (!device.productName.empty()) return device.productName;
    char ids[24];
    std::snprintf(ids, sizeof(ids), "%04x:%04x", device.vendorId, device.productId);
    return TrF("USB device {0}", ids);
}

// "15.6 GB", "512 MB" - whole numbers and a tenth, without the locale's
// decimal point standing in for a dot it never needed.
std::string SizeText(uint64_t bytes) {
    if (bytes == 0) return "";
    const char* units[] = {"KB", "MB", "GB", "TB"};
    uint64_t scaled = bytes / 100;   // tenths of a kilobyte
    int unit = 0;
    while (scaled >= 10000 && unit < 3) {
        scaled /= 1000;
        ++unit;
    }
    const uint64_t whole = scaled / 10;
    const uint64_t tenth = scaled % 10;
    return std::to_string(whole) + (whole < 100 && tenth ? "." + std::to_string(tenth) : "") + " " + units[unit];
}

DevicePanelContent ReadUsbPanel() {
    DevicePanelContent content;
    std::string driveError;
    const std::vector<RemovableDrive> drives = UltraCanvasRemovableDrives::List(&driveError);
    if (!drives.empty()) {
        DevicePanelEntry heading;
        heading.title = Tr("Drives");
        heading.heading = true;
        content.entries.push_back(heading);
    }
    for (const RemovableDrive& drive : drives) {
        DevicePanelEntry entry;
        entry.title = drive.name;
        std::vector<std::string> where;
        for (size_t i = 0; i < drive.mountPoints.size(); ++i) {
            where.push_back(drive.labels[i].empty() ? drive.mountPoints[i]
                                                    : drive.labels[i] + " (" + drive.mountPoints[i] + ")");
        }
        entry.detail = JoinParts({drive.bus, SizeText(drive.sizeBytes),
                                  where.empty() ? Tr("nothing mounted") : JoinParts(where)});
        entry.highlighted = !drive.mountPoints.empty();
        entry.actionLabel = Tr("Safely remove");
        entry.busyText = TrF("Writing out what is left and unmounting {0}...", drive.name);
        entry.doneText = TrF("{0} can be pulled out now.", drive.name);
        const std::string id = drive.id;
        entry.action = [id]() {
            std::string error;
            UltraCanvasRemovableDrives::SafelyRemove(id, &error);
            return error;
        };
        content.entries.push_back(entry);
    }
    size_t devices = 0;
    for (const USBDeviceInfo& device : UltraCanvasHardwareInfo::ListUSBDevices()) {
        if (device.isHub) continue;
        if (devices++ == 0 && !drives.empty()) {
            DevicePanelEntry heading;
            heading.title = Tr("Devices");
            heading.heading = true;
            content.entries.push_back(heading);
        }
        DevicePanelEntry entry;
        entry.title = UsbTitle(device);
        entry.detail = JoinParts({device.vendorName, device.deviceClass, device.speed});
        content.entries.push_back(entry);
    }
    content.summary = devices == 0 ? std::string()
                                   : TrN("{n} device attached", "{n} devices attached", static_cast<long long>(devices));
    if (!drives.empty()) {
        content.summary += std::string(content.summary.empty() ? "" : ", ") +
                           TrN("{n} drive", "{n} drives", static_cast<long long>(drives.size()));
    }
    content.empty = Tr("No USB devices are attached (hubs are not counted).");
    return content;
}

DevicePanelContent ReadKeyboardPanel(const std::string& layout) {
    DevicePanelContent content;
    content.summary = layout.empty() ? Tr("The keyboard layout in use is not known.")
                                     : TrF("Keyboard layout in use: {0}", layout);
    for (const USBDeviceInfo& device : UltraCanvasHardwareInfo::ListUSBDevices()) {
        if (device.isHub) continue;
        const std::string words = Lowered(device.productName + " " + device.deviceClass);
        if (words.find("keyboard") == std::string::npos && words.find("keyb") == std::string::npos) continue;
        DevicePanelEntry entry;
        entry.title = UsbTitle(device);
        entry.detail = JoinParts({"USB", device.vendorName});
        content.entries.push_back(entry);
    }
    for (const WirelessBluetoothDevice& device : UltraCanvasWireless::ReadBluetooth().devices) {
        if (device.kind != "Keyboard" || !device.paired) continue;
        DevicePanelEntry entry;
        entry.title = device.name;
        entry.detail = JoinParts({"Bluetooth", device.connected ? Tr("connected") : Tr("not connected"),
                                  device.batteryPercent ? TrF("battery {0}%", *device.batteryPercent)
                                                        : std::string()});
        entry.highlighted = device.connected;
        content.entries.push_back(entry);
    }
    content.empty = Tr("No separate keyboard was recognised. A laptop's built-in keyboard, and a wireless "
                       "receiver that does not name itself a keyboard, are not listed.");
    return content;
}

DevicePanelContent ReadWebcamPanel(bool inUse) {
    DevicePanelContent content;
    content.summary = inUse ? Tr("A program is using a camera now.") : Tr("No program is using a camera.");
    for (const VideoDeviceInfo& camera : UltraCanvasVideoDevices::ListCameras()) {
        DevicePanelEntry entry;
        entry.title = camera.name.empty() ? camera.id : camera.name;
        int best = 0, bestW = 0, bestH = 0;
        for (const CameraMode& mode : camera.supportedModes) {
            if (mode.width * mode.height > best) {
                best = mode.width * mode.height;
                bestW = mode.width;
                bestH = mode.height;
            }
        }
        entry.detail = JoinParts({camera.isDefault ? Tr("default") : std::string(),
                                  best > 0 ? TrF("up to {0} x {1}", bestW, bestH) : std::string()});
        entry.highlighted = camera.isDefault;
        content.entries.push_back(entry);
    }
    // Without a video backend in this build the cameras still show as USB
    // video devices.
    if (content.entries.empty()) {
        for (const USBDeviceInfo& device : UltraCanvasHardwareInfo::ListUSBDevices()) {
            const std::string words = Lowered(device.productName + " " + device.deviceClass);
            if (words.find("video") == std::string::npos && words.find("camera") == std::string::npos &&
                words.find("webcam") == std::string::npos) {
                continue;
            }
            DevicePanelEntry entry;
            entry.title = UsbTitle(device);
            entry.detail = JoinParts({"USB", device.vendorName});
            content.entries.push_back(entry);
        }
    }
    content.empty = UltraCanvasVideoDevices::IsAvailable()
                        ? Tr("No camera was found.")
                        : Tr("No camera was found. (This build lists cameras through USB only.)");
    return content;
}

DevicePanelContent ReadMicrophonePanel(bool inUse) {
    DevicePanelContent content;
    content.summary = inUse ? Tr("A program is recording from a microphone now.") : Tr("No program is recording.");
    for (const AudioDeviceInfo& input : UltraCanvasAudioDevices::ListInputDevices()) {
        DevicePanelEntry entry;
        entry.title = input.name.empty() ? input.id : input.name;
        entry.detail = JoinParts({input.isDefault ? Tr("default input") : std::string(),
                                  input.maxChannels == 1 ? Tr("mono") : input.maxChannels == 2 ? Tr("stereo") : std::string()});
        entry.highlighted = input.isDefault;
        content.entries.push_back(entry);
    }
    content.empty = UltraCanvasAudioDevices::IsAvailable() ? Tr("No microphone was found.")
                                                           : Tr("This build has no audio support to list microphones.");
    return content;
}

DevicePanelContent ReadBatteryPanel(const DesktopDeviceActivity& activity, UltraDesktop::BatteryWarning level) {
    DevicePanelContent content;
    if (!activity.batteryPresent) {
        content.summary = Tr("This computer runs on mains power: it has no battery.");
        return content;
    }
    DevicePanelEntry entry;
    entry.title = activity.batteryPercent >= 0 ? std::to_string(activity.batteryPercent) + "%" : Tr("Battery");
    entry.detail = activity.batteryCharging ? Tr("charging") : Tr("on battery");
    entry.highlighted = activity.batteryCharging;
    content.entries.push_back(entry);
    // At a warning level: what the warning said. Then how long it lasts
    // (or charges), where the system says.
    content.summary = activity.batteryCharging ? Tr("Plugged in and charging.")
                      : level != UltraDesktop::BatteryWarning::NoWarning ? BatteryAdvice(level)
                                                                    : Tr("Running on the battery.");
    const std::string time = BatteryTime(activity);
    if (!time.empty()) content.summary += " " + time;
    return content;
}

} // namespace

void UltraDesktopWindow::OpenWifiPanel() {
    if (!at_->window || !at_->info) return;
    if (!wifiPanel_) {
        wifiPanel_ = std::make_shared<UltraDesktopWifiPanel>(
            nullptr, []() { UltraCanvasDesktopShell::LaunchProgram("UltraNetMonitor"); });
    }
    if (wifiPanel_->IsOpen()) {
        wifiPanel_->Close();
        return;
    }
    const Rect2Df bounds = InfoWidget("wifi") ? InfoWidget("wifi")->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*wifiPanel_, bounds, 200);
}

void UltraDesktopWindow::EnsureBluetoothPanel() {
    if (bluetoothPanel_) return;
    // Made at start, not on the first click: it is the process's pairing
    // handler, so a phone that starts pairing finds someone to ask - the
    // panel then opens itself (ShowBluetoothPanel).
    bluetoothPanel_ = std::make_shared<UltraDesktopBluetoothPanel>(nullptr, [this]() { ShowBluetoothPanel(); });
}

void UltraDesktopWindow::OpenBluetoothPanel() {
    if (!at_->window || !at_->info) return;
    EnsureBluetoothPanel();
    if (bluetoothPanel_->IsOpen()) {
        bluetoothPanel_->Close();
        return;
    }
    ShowBluetoothPanel();
}

void UltraDesktopWindow::ShowBluetoothPanel() {
    // A phone that starts pairing asks without a click on the bars.
    UseToolbarScreen();
    if (!at_->window || !bluetoothPanel_ || bluetoothPanel_->IsOpen()) return;
    const Rect2Df bounds =
        InfoWidget("bluetooth") ? InfoWidget("bluetooth")->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*bluetoothPanel_, bounds, 200);
}

void UltraDesktopWindow::OpenDevicePanel(const std::string& device) {
    // Also a battery warning's button, which is on no bar.
    UseToolbarScreen();
    if (!at_->window) return;
    auto& panel = devicePanels_[device];
    if (panel && panel->IsOpen()) {
        panel->Close();
        return;
    }
    // Read afresh each time: the panel is made again with what the device
    // poll saw last.
    const DesktopDeviceActivity activity = lastActivity_;
    const DevicePanelAction explorer{Tr("Device Explorer"), Tr("Printers, scanners and cameras in detail"),
                                     []() { UltraCanvasDesktopShell::LaunchProgram("DeviceExplorer"); }};
    const DevicePanelAction tasks{Tr("Task Manager"), Tr("The hardware page lists every device"),
                                  [this]() { OpenTasks(); }};
    if (device == "usb") {
        panel = std::make_shared<UltraDesktopDevicePanel>("USB", ReadUsbPanel,
                                                          std::vector<DevicePanelAction>{explorer, tasks});
        // A stick plugged in or pulled out shows at once; a mouse, which
        // mounts nothing, within three seconds.
        panel->SetLiveRefresh(3000, true);
    } else if (device == "keyboard") {
        const std::string layout = activity.keyboardLayout;
        panel = std::make_shared<UltraDesktopDevicePanel>(
            Tr("Keyboard"), [layout]() { return ReadKeyboardPanel(layout); },
            std::vector<DevicePanelAction>{
                {"Bluetooth", Tr("Pair a wireless keyboard"), [this]() { OpenBluetoothPanel(); }}, tasks});
    } else if (device == "webcam") {
        const bool inUse = activity.webcamInUse;
        panel = std::make_shared<UltraDesktopDevicePanel>(
            Tr("Webcam"), [inUse]() { return ReadWebcamPanel(inUse); }, std::vector<DevicePanelAction>{explorer, tasks});
    } else if (device == "mic") {
        const bool inUse = activity.microphoneInUse;
        panel = std::make_shared<UltraDesktopDevicePanel>(
            Tr("Microphone"), [inUse]() { return ReadMicrophonePanel(inUse); },
            std::vector<DevicePanelAction>{{Tr("Loudspeaker"), Tr("The output's volume"), [this]() { OpenVolumePanel(); }},
                                           tasks});
    } else if (device == "battery") {
        panel = std::make_shared<UltraDesktopDevicePanel>(
            Tr("Battery"),
            [activity, level = BatteryLevelOf(activity.batteryPercent, settings_.batteryLowPercent,
                                              settings_.batteryCriticalPercent)]() {
                return ReadBatteryPanel(activity, level);
            },
            std::vector<DevicePanelAction>{tasks});
    } else {
        return;
    }
    const Rect2Df bounds =
        InfoWidget(device) ? InfoWidget(device)->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*panel, bounds, 120);
}

void UltraDesktopWindow::ReadSpeaker() {
    speaker_ = UltraCanvasDesktopShell::ReadAudioOutput();
    haveSpeaker_ = true;
    ApplySpeaker();
}

// The speaker icon: red while muted (on top of the yellow for playing), the
// volume in the words. Playing or not is the device poll's. Headphones, a
// headset or earphones turn the loudspeaker into a headset; what is connected
// by Bluetooth is blue.
void UltraDesktopWindow::ApplySpeaker() {
    ForEachScreen([this]() { ApplySpeakerHere(); });
}

void UltraDesktopWindow::ApplySpeakerHere() {
    if (!at_->info) return;
    const bool playing = haveLastActivity_ && lastActivity_.speakerPlaying;
    const bool known = haveSpeaker_ && speaker_.available;
    const bool headphones = known && speaker_.headphones;
    const bool bluetooth = known && speaker_.bluetooth;
    std::string words;
    if (!known) {
        words = playing ? Tr("Loudspeaker, playing") : Tr("Loudspeaker");
    } else if (headphones && speaker_.muted) {
        words = playing ? Tr("Headphones: muted, playing") : Tr("Headphones: muted");
    } else if (headphones) {
        words = playing ? TrF("Headphones: {0}%, playing", speaker_.volumePercent)
                        : TrF("Headphones: {0}%", speaker_.volumePercent);
    } else if (speaker_.muted) {
        words = playing ? Tr("Loudspeaker: muted, playing") : Tr("Loudspeaker: muted");
    } else {
        words = playing ? TrF("Loudspeaker: {0}%, playing", speaker_.volumePercent)
                        : TrF("Loudspeaker: {0}%", speaker_.volumePercent);
    }
    // The blue in words, for a reader who does not see it: a line of its own
    // (the panel layout's row has room for the first one only). A product
    // name, the same in every language, and the device's own.
    if (bluetooth) words += speaker_.device.empty() ? "\nBluetooth" : "\nBluetooth: " + speaker_.device;
    if (known && speaker_.muted) {
        InfoBar("speaker")->SetItemBadgeDot("speaker", kMarkerOn);
    } else if (haveLastActivity_ && lastActivity_.speakerPlaying) {
        InfoBar("speaker")->SetItemBadgeDot("speaker", kMarkerActive);
    } else {
        InfoBar("speaker")->ClearItemBadge("speaker");
    }
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(InfoWidget("speaker"))) {
        button->SetTooltip(words);
        // Only on a change: this runs every two seconds, and both redraw.
        const std::string symbol = headphones ? "headset.svg" : "speaker.svg";
        if (at_->speakerSymbol != symbol) {
            at_->speakerSymbol = symbol;
            button->SetIcon(IconPath(symbol));
        }
        const Color tint = bluetooth ? Bars().bluetooth : Colors::Transparent;   // transparent: the bar's ink
        if (button->GetStyle().iconMaskColor != tint) button->SetIconMaskColor(tint);
    }
}

// ===== THE LOCK =====

void UltraDesktopWindow::LockScreen() {
    std::string error;
    if (UltraCanvasDesktopShell::LockSession(&error)) return;
    debugOutput << "UltraDesktop: the screen was not locked: " << error << std::endl;
    UltraCanvasDialogManager::ShowWarning(Tr("The screen could not be locked.") + "\n\n" + error, "UltraDesktop", nullptr,
                                          at_->window.get());
}

// ===== PINNED APPLICATIONS =====

std::string UltraDesktopWindow::PinKey(const UCDesktopEntry& entry) {
    if (!entry.shortcutPath.empty()) return entry.shortcutPath;
    if (!entry.appUserModelId.empty()) return "store:" + entry.appUserModelId;
    if (!entry.program.empty()) return entry.program;
    return entry.exec;
}

bool UltraDesktopWindow::IsPinned(const UCDesktopEntry& entry) const {
    return settings_.IsPinned(PinKey(entry));
}

void UltraDesktopWindow::SetPinned(const UCDesktopEntry& entry, bool pinned) {
    const std::string key = PinKey(entry);
    if (key.empty() || settings_.IsPinned(key) == pinned) return;
    settings_.SetPinned(key, pinned);
    SaveSettings();
    BuildLayout();
    RefreshDesktops();
}

const std::vector<UCDesktopEntry>& UltraDesktopWindow::Applications() {
    const auto now = std::chrono::steady_clock::now();
    if (applications_.empty() || now - applicationsRead_ > std::chrono::minutes(5)) {
        applications_ = UltraCanvasDesktopShell::ListApplications(kBarIcon);
        applicationsRead_ = now;
    }
    return applications_;
}

void UltraDesktopWindow::ShowPinnedMenu(const UCDesktopEntry& entry, int windowX, int windowY) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("PinnedMenu", 0, 0, 220, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Shorten(entry.name, 40)));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Open"), [entry]() { UltraCanvasDesktopShell::LaunchApplication(entry); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Unpin from taskbar"), [this, entry]() { SetPinned(entry, false); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

// The desktop organiser: the virtual desktops, then the board, the notes,
// the clipboard, the screenshot and the task list.
std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::BuildOrganiserGroup(bool vertical, bool desktopsApart) {
    // The desktop organiser: virtual desktops, then the board, clipboard, screenshot.
    at_->organiser = MakeGroup("Organiser", vertical, true);
    {
        ToolbarAppearance close = at_->organiser->GetAppearance();
        close.itemSpacing = kOrganiserSpacing;
        at_->organiser->SetAppearance(close);
    }
    // The desktops lead the organiser, or have a row of their own (the
    // panel layout): RefreshDesktops looks for them on desktopBar.
    at_->desktopBar = desktopsApart ? MakeGroup("Organiser.Desktops", false, true) : at_->organiser;
    for (int i = 0; i < desktopCount_; ++i) {
        const std::string id = "desktop" + std::to_string(i + 1);
        auto button = AddBarToggle(at_->desktopBar, id,
                                   i == 0 ? Tr("Desktop 1: the wallpaper (a click while on it shows the wallpaper)")
                                          : TrF("Desktop {0}", i + 1),
                                   "", std::to_string(i + 1), [this, i](bool) { OnDesktopButton(i); });
        // On a bar the numbers are short along it; the panel layout sizes
        // its row of them itself (BuildPanelLayout).
        if (!desktopsApart) {
            ButtonStyle style = button->GetStyle();
            style.fontSize = kDesktopNumberSize;
            style.cornerRadius = 6;
            button->SetStyle(style);
            const float across = static_cast<float>(kBarButton);
            const float along = static_cast<float>(kDesktopButtonShort);
            button->SetElementSize(vertical ? Size2Df(across, along) : Size2Df(along, across));
        }
    }
    if (!desktopsApart) at_->organiser->AddSeparator();
    // The tools show the applications' own icons in their colours, as the
    // pins and the running applications do (media/appicon/).
    // The pinboard is the Sticker board; the free-form notes keep a note
    // of their own.
    // A toggle counts as a use when it opens its board, not when it closes it.
    AddBarToggle(at_->organiser, "categoryboard", Tr("Sticker board: drop files into categories"),
                 AppIconPath("UltraStickerboard.svg"), "", [this](bool on) {
                     if (on) NoteToolUsed("categoryboard");
                     ToggleCategoryBoard(on);
                 })
            ->SetUseIconAsMask(false);
    AddBarToggle(at_->organiser, "stickerboard", Tr("Notes on the wallpaper"), AppIconPath("UltraNotes.svg"), "",
                 [this](bool on) {
                     if (on) NoteToolUsed("stickerboard");
                     ToggleStickerboard(on);
                 })
            ->SetUseIconAsMask(false);
    AddBarToggle(at_->organiser, "widgets", Tr("Widgets: the weather, news and share prices on a page of their own"),
                 AppIconPath("UltraWidgets.svg"), "", [this](bool on) {
                     if (on) NoteToolUsed("widgets");
                     ToggleWidgetBoard(on);
                 })
            ->SetUseIconAsMask(false);
    auto clipboard = AddBarButton(at_->organiser, "clipboard", "",   // UpdateClipboardButtonHere, below
                                  AppIconPath("UltraClipboard.svg"), nullptr);
    at_->clipboardButton = clipboard.get();
    clipboard->onClick = [this, button = clipboard.get()]() {
        NoteToolUsed("clipboard");
        // The whole history is UltraClipboard's: the button opens it. The
        // quick panel stays on its shortcut and the right-click menu, and is
        // what the button opens where UltraClipboard is not installed.
        if (!UltraCanvasDesktopShell::FindProgram("UltraClipboard").empty()) {
            OpenClipboardApplication({});
            return;
        }
        if (history_) {
            ToggleClipboardPanel(true);
            return;
        }
        const Rect2Df bounds = button->GetBoundsInWindow();
        ShowClipboardMenu(static_cast<int>(bounds.x), static_cast<int>(bounds.y + bounds.height));
    };
    clipboard->onContextMenu = [this](int windowX, int windowY) {
        if (history_) ShowClipboardButtonMenu(windowX, windowY);
    };
    UpdateClipboardButtonHere();
    // A click snips an area in UltraSnip; the right click offers the other
    // shapes, a recording and the plain whole-screen capture.
    auto screenshot = AddBarButton(at_->organiser, "screenshot", "",   // UpdateSnipTooltipHere, below
                                   AppIconPath("UltraSnip.svg"), [this]() {
                                       NoteToolUsed("screenshot");
                                       OpenSnip({"--rectangle"});
                                   });
    screenshot->SetUseIconAsMask(false);
    screenshot->onContextMenu = [this](int windowX, int windowY) { ShowScreenshotMenu(windowX, windowY); };
    UpdateSnipTooltipHere();
    AddBarToggle(at_->organiser, "todo", Tr("UltraToDo: the task list, with reminders and alarms"),
                 AppIconPath("UltraToDo.svg"), "", [this](bool on) {
                     if (on) NoteToolUsed("todo");
                     ToggleToDoBoard(on);
                 })
            ->SetUseIconAsMask(false);
    toolHovered_ = false;
    for (const std::string& id : OrganiserTools()) {
        WatchToolHover(std::dynamic_pointer_cast<UltraCanvasButton>(at_->organiser->GetWidget(id)));
    }
    ArrangeToolsHere();
    return at_->organiser;
}

std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::BuildInfoGroup(bool vertical, bool rowsApart) {
    // The info panel, anchored to the bottom by the stretch at its top.
    at_->info = MakeGroup("InfoPanel", vertical, false, rowsApart);
    // The panel layout spells the main services out on rows of their own.
    if (rowsApart) {
        at_->infoRows = MakeGroup("InfoPanel.Rows", true, false, true);
        ToolbarAppearance rows = at_->infoRows->GetAppearance();
        rows.itemSpacing = 2.0f;
        rows.centerIcons = false;
        at_->infoRows->SetAppearance(rows);
    }
    // Fourteen services and the tray icons do not fit under the organiser
    // on a short screen even at the compact size: what is left over goes
    // into the chevron's menu at the foot of the bar, and FitInfoPanel
    // sees to it that the least-used services are the ones that go.
    at_->info->SetOverflowMode(ToolbarOverflowMode::Menu);
    at_->infoFolded.clear();
    at_->styledChevron = nullptr;
    // Tighter than the taskbar's items, still a 36 px target (30 px on a
    // short screen).
    ToolbarAppearance tight = at_->info->GetAppearance();
    tight.itemSpacing = 2.0f;
    at_->info->SetAppearance(tight);
    at_->info->SetPadding(4, 4);
    if (!rowsApart) at_->info->AddStretch(1.0f);   // anchored to the bar's end
    // Only the icons not switched off (UOS-Settings > Desktop > Toolbar).
    const auto add = [this](const char* id, const std::string& tooltip, const char* icon,
                            std::function<void()> onClick) -> std::shared_ptr<UltraCanvasButton> {
        if (!settings_.ShowsInfoItem(id)) return nullptr;
        const std::string name = id;
        const bool row = at_->infoRows && (name == "wifi" || name == "bluetooth" || name == "speaker" || name == "battery");
        return AddBarButton(row ? at_->infoRows : at_->info, id, tooltip, IconPath(icon), std::move(onClick));
    };
    add("mail", Tr("Email"), "mail.svg", [this]() { UltraCanvasDesktopShell::LaunchProgram("UltraMail"); });
    // Only where ChatCube is installed; a second start brings the running
    // one forward (UltraCanvasSingleInstance).
    if (!UltraCanvasDesktopShell::FindProgram("ChatCube").empty()) {
        add("chat", Tr("Chat"), "chat.svg", [this]() { UltraCanvasDesktopShell::LaunchProgram("ChatCube"); });
    }
    add("notifications", Tr("Notifications"), "notifications.svg",
        [this]() { UltraCanvasDesktopShell::LaunchProgram("UltraNotifications"); });
    add("lan", Tr("Internet / LAN"), "lan.svg", [this]() { UltraCanvasDesktopShell::LaunchProgram("UltraNetMonitor"); });
    add("vpn", "VPN", "vpn.svg", [this]() { UltraCanvasDesktopShell::LaunchProgram("UltraNetMonitor"); });
    add("bluetooth", "Bluetooth", "bluetooth.svg", [this]() { OpenBluetoothPanel(); });
    add("wifi", "Wi-Fi", "wifi.svg", [this]() { OpenWifiPanel(); });
    add("usb", "USB", "usb.svg", [this]() { OpenDevicePanel("usb"); });
    add("keyboard", Tr("Keyboard"), "keyboard.svg", [this]() { OpenDevicePanel("keyboard"); });
    add("webcam", Tr("Webcam"), "webcam.svg", [this]() { OpenDevicePanel("webcam"); });
    add("mic", Tr("Microphone"), "mic.svg", [this]() { OpenDevicePanel("mic"); });
    add("speaker", Tr("Loudspeaker"), "speaker.svg", [this]() { OpenVolumePanel(); });
    at_->speakerSymbol = "speaker.svg";   // ApplySpeakerHere puts the headset there
    if (auto battery = add("battery", Tr("Battery"), "battery.svg", [this]() { OpenDevicePanel("battery"); })) {
        battery->onContextMenu = [this](int windowX, int windowY) { ShowBatteryMenu(windowX, windowY); };
    }
    add("tasks", Tr("Task Manager"), "tasks.svg", [this]() { OpenTasks(); });
    for (const auto& item : at_->info->GetItems()) {
        if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item)) {
            button->SetElementSize(Size2Df(static_cast<float>(InfoButtonSize()), static_cast<float>(InfoButtonSize())));
            button->SetIconSize(InfoIconSize(), InfoIconSize());
        }
    }
    if (at_->infoRows) {
        for (const auto& item : at_->infoRows->GetItems()) {
            if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item)) {
                button->SetIconSize(kInfoIcon, kInfoIcon);
                StyleRowButton(button, static_cast<float>(kPanelInner));
            }
        }
        SyncInfoRows();
    }
    return at_->info;
}

// The toolbar upright, on the right or the left edge.
std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildToolbar() {
    auto bar = CreateContainer("RightBar", 0, 0, 0, 0);
    bar->SetBackgroundColor(Bars().bar);
    bar->SetElementSize(CSSLayout::Dimension::Px(kInfoPanelWidth), CSSLayout::Dimension::Auto());
    bar->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    bar->layoutItem.SetFlexShrink(0.0f);

    // The clock at the top of the bar, above the organiser.
    bar->AddChild(BuildClock(ClockPlace::Upright));
    // The weather under it, in the clock's colours.
    if (settings_.widgets.weatherOnBar) bar->AddChild(BuildWeatherItem(false));

    bar->AddChild(BuildOrganiserGroup(true, false));

    // As on the taskbar, the wave starts 4 px past the organiser's last
    // icon; the info panel below is anchored to the bar's foot, so the
    // space on that side is its own stretch.
    auto wave = CreateWaveSeparator("RightBar.Wave", true, Bars().inset, Bars().bar, kWaveLength);
    TuckAgainstWave(at_->organiser, wave, true, true);
    bar->AddChild(wave);

    // The info panel, anchored to the bottom by the stretch at its top.
    BuildInfoGroup(true, false);
    at_->info->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    bar->AddChild(at_->info);
    ApplySpeakerHere();
    return bar;
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildWorkArea() {
    auto area = CreateContainer("WorkArea", 0, 0, 0, 0);
    area->SetBackgroundColor(Bars().inset);
    area->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // The wallpaper fills the area; application windows float above the
    // desktop window itself, so nothing else lives here but the board.
    at_->wallpaper = std::make_shared<UltraDesktopWallpaper>("Wallpaper", 0, 0, 0, 0);
    LoadWallpaper(*at_->wallpaper);
    // A right click on the wallpaper: the desktop's menu, on the release, so
    // the menu does not take that release as a pick.
    at_->wallpaper->SetEventCallback([this, pending = false](const UCEvent& event) mutable {
        // Files dropped on the wallpaper: the Sticker board or the Desktop
        // folder, as the desktop's menu says (DropFiles).
        if (event.type == UCEventType::DragEnter || event.type == UCEventType::DragOver) return true;
        if (event.type == UCEventType::Drop) {
            if (event.droppedFiles.empty()) return false;
            Point2Df at = event.pointer;
            const EdgeRoom over = RoomOverWorkArea(main_->bars);   // the icons' place begins beside it
            at.x = std::max(0.0f, at.x - static_cast<float>(over.left));
            at.y = std::max(0.0f, at.y - static_cast<float>(over.top));
            if (at_ != main_ && main_->workArea) {
                // The desktop icons are the main screen's, which may be the
                // smaller one: no icon beyond its edge.
                at.x = std::min(at.x, std::max(0.0f, main_->workArea->GetWidth() - 120.0f));
                at.y = std::min(at.y, std::max(0.0f, main_->workArea->GetHeight() - 120.0f));
            }
            DropFiles(event.droppedFiles, at);
            return true;
        }
        // A press between the desktop icons: the keys are the icons' from here
        // on (and a name being changed is done). A left one starts a rubber
        // band that selects them (with Ctrl, adds to the selection); a plain
        // click clears it.
        if (event.type == UCEventType::MouseDown && desktopIcons_ && at_ == main_ && desktopIcons_->IsVisible()) {
            if (!desktopIcons_->IsFocused()) desktopIcons_->SetFocus(true);
            if (event.button == UCMouseButton::Left) {
                const EdgeRoom over = RoomOverWorkArea(main_->bars);
                desktopIcons_->BeginRubberBand(Point2Df(event.pointer.x - static_cast<float>(over.left),
                                                        event.pointer.y - static_cast<float>(over.top)), event.ctrl);
                return true;
            }
        }
        if (event.button != UCMouseButton::Right) return false;
        if (event.type == UCEventType::MouseDown) {
            pending = true;
            return true;
        }
        if (event.type == UCEventType::MouseUp && pending) {
            pending = false;
            ShowDesktopMenu(event.pointerWindow.x, event.pointerWindow.y);
            return true;
        }
        return false;
    });
    at_->wallpaper->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    at_->wallpaper->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    area->AddChild(at_->wallpaper);

    // The boards' toggles, as they are now.
    if (at_->organiser) {
        const auto press = [this](const char* id, bool pressed) {
            if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(at_->organiser->GetWidget(id))) {
                toggle->SetPressed(pressed);
            }
        };
        press("stickerboard", settings_.stickerboardVisible);
        press("categoryboard", boardWindow_ && settings_.categoryBoard.visible);
        press("widgets", widgetWindow_ && settings_.widgets.boardVisible && widgetWindow_->IsWindowVisible());
        press("todo", todoWaitTicks_ > 0 ? todoWanted_ : todoShown_);
    }
    // The desktop icons and the notes are the main screen's; the others show
    // the wallpaper alone.
    if (at_ != main_) return area;

    // What lies over the wallpaper is pinned to every edge of the area, clear
    // of a bar that is in front of it.
    const auto pin = [room = RoomOverWorkArea(at_->bars)](UltraCanvasUIElement& element) {
        if (!element.layoutItem.position) element.layoutItem.position = CSSLayout::Position();
        element.layoutItem.position->left = CSSLayout::Dimension::Px(static_cast<float>(room.left));
        element.layoutItem.position->top = CSSLayout::Dimension::Px(static_cast<float>(room.top));
        element.layoutItem.position->right = CSSLayout::Dimension::Px(static_cast<float>(room.right));
        element.layoutItem.position->bottom = CSSLayout::Dimension::Px(static_cast<float>(room.bottom));
        element.layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
    };
    // The desktop icons, under the notes; they show while dropped files go to
    // the Desktop folder.
    desktopIcons_ = std::make_shared<UltraDesktopDesktopIcons>("DesktopIcons", this);
    pin(*desktopIcons_);
    desktopIcons_->SetVisible(settings_.dropFilesOn == "desktop");
    area->AddChild(desktopIcons_);
    if (settings_.dropFilesOn == "desktop") desktopIcons_->Refresh(true);

    stickerboard_ = std::make_shared<UltraDesktopStickerboard>("Stickerboard", this);
    pin(*stickerboard_);
    stickerboard_->SetVisible(settings_.stickerboardVisible);
    stickerboard_->LoadFrom(settings_);
    area->AddChild(stickerboard_);

    // The Sticker board is a window of its own over this area (see
    // ShowCategoryBoard): only the pinboard button shows it.
    return area;
}

// ===== THE DESKTOP'S MENUS =====

std::vector<MenuItemData> UltraDesktopWindow::TaskbarItems() {
    struct Choice {
        TaskbarEdge edge;
        std::string label;
    };
    // Built on each call: Tr needs literal keys and the language in use now.
    const Choice kChoices[] = {
        {TaskbarEdge::Left, Tr("Taskbar on the left")},
        {TaskbarEdge::Top, Tr("Taskbar at the top")},
        {TaskbarEdge::Bottom, Tr("Taskbar at the bottom")},
        {TaskbarEdge::Right, Tr("Taskbar on the right")},
    };
    const std::string screen = at_->key;
    std::vector<MenuItemData> items;
    for (const Choice& choice : kChoices) {
        const TaskbarEdge edge = choice.edge;
        items.push_back(MenuItemData::Radio(choice.label, 2, at_->bars.taskbarEdge == edge,
                                            [this, screen, edge]() { SetTaskbarEdge(screen, edge); }));
    }
    items.push_back(MenuItemData::Separator());
    for (const char* choice : kBarShows) {
        const std::string show = choice;
        items.push_back(MenuItemData::Radio(BarShowLabel(show), 6, settings_.taskbarShow == show,
                                            [this, show]() { SetTaskbarShow(show); }));
    }
    return items;
}

// The desktop's layouts (DesktopSettings::Layouts), as UOS-Settings offers
// them with their pictures: the choice is this screen's. None is marked on a
// screen that shows no bars.
std::vector<MenuItemData> UltraDesktopWindow::LayoutItems() {
    std::vector<MenuItemData> items;
    const std::string screen = at_->key;
    for (const DesktopLayoutChoice& choice : DesktopSettings::Layouts()) {
        const std::string id = choice.id;
        items.push_back(MenuItemData::Radio(DesktopLayoutLabel(choice), 5,
                                            !at_->bars.Empty() && at_->bars.layout == id,
                                            [this, screen, id]() { SetLayout(screen, id); }));
    }
    return items;
}

// The dock's size, its icons under the pointer, the names, and when it is
// seen (DesktopSettings::dock), as UOS-Settings has them too.
std::vector<MenuItemData> UltraDesktopWindow::DockItems() {
    const auto set = [this](const std::function<void(DockSettings&)>& change) {
        DockSettings dock = settings_.dock;
        change(dock);
        if (dock == settings_.dock) return;
        settings_.dock = dock;
        ApplySettings();
    };
    std::vector<MenuItemData> items;
    for (const char* choice : kBarShows) {
        const std::string show = choice;
        items.push_back(MenuItemData::Radio(BarShowLabel(show), 6, settings_.dock.show == show,
                                            [set, show]() { set([&show](DockSettings& d) { d.show = show; }); }));
    }
    items.push_back(MenuItemData::Separator());
    for (const char* choice : kDockSizes) {
        const std::string size = choice;
        items.push_back(MenuItemData::Radio(DockSizeLabel(size), 7, settings_.dock.size == size,
                                            [set, size]() { set([&size](DockSettings& d) { d.size = size; }); }));
    }
    items.push_back(MenuItemData::Separator());
    for (const int percent : kDockMagnify) {
        items.push_back(MenuItemData::Radio(DockMagnifyLabel(percent), 8, settings_.dock.magnify == percent,
                                            [set, percent]() { set([percent](DockSettings& d) { d.magnify = percent; }); }));
    }
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Checkbox(Tr("Names over the icons"), settings_.dock.names,
                                           [set](bool on) { set([on](DockSettings& d) { d.names = on; }); }));
    return items;
}

void UltraDesktopWindow::SetLayout(const std::string& screen, const std::string& layout) {
    if (!DesktopSettings::IsLayout(layout)) return;
    ChangeBars(screen, [&layout](ScreenBars& bars) { bars.ChooseLayout(layout); });
}

std::vector<MenuItemData> UltraDesktopWindow::ThemeItems() {
    // The look of every ULTRA OS application, not only the bars'.
    const std::string look = AppearanceSettings::Load().look;
    std::vector<MenuItemData> items;
    items.push_back(MenuItemData::Radio(Tr("Dark"), 3, look == "dark", [this]() { SetTheme("dark"); }));
    items.push_back(MenuItemData::Radio(Tr("Light"), 3, look == "light", [this]() { SetTheme("light"); }));
    items.push_back(MenuItemData::Radio(Tr("As the system"), 3, look != "dark" && look != "light",
                                        [this]() { SetTheme("system"); }));
    return items;
}

void UltraDesktopWindow::ShowDesktopMenu(int windowX, int windowY) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("DesktopMenu", 0, 0, 260, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Action(Tr("Change wallpaper..."), [this]() { ChooseWallpaper(); }));
    if (!settings_.wallpaper.empty() || !settings_.liveEarth.empty()) {
        popupMenu_->AddItem(MenuItemData::Action(Tr("Default wallpaper"), [this]() { SetWallpaper(""); }));
    }
    if (WidgetNetworkAvailable()) {
        popupMenu_->AddItem(MenuItemData::Submenu(Tr("Live Earth"), LiveEarthItems()));
    }
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Wallpaper size"), WallpaperFitItems()));
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Theme"), ThemeItems()));
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Desktop layout"), LayoutItems()));
    if (at_->dock) popupMenu_->AddItem(MenuItemData::Submenu(Tr("Dock"), DockItems()));
    // The taskbar has something to choose only in the layout that has one.
    if (!DockLayout() && !PanelLayout() && at_->bars.taskbar) {
        popupMenu_->AddItem(MenuItemData::Submenu(Tr("Taskbar"), TaskbarItems()));
    }
    {
        std::vector<MenuItemData> drop;
        drop.push_back(MenuItemData::Radio(Tr("Drop on sticker board"), 4, settings_.dropFilesOn != "desktop",
                                           [this]() { SetDropTarget("board"); }));
        drop.push_back(MenuItemData::Radio(Tr("Drop on desktop"), 4, settings_.dropFilesOn == "desktop",
                                           [this]() { SetDropTarget("desktop"); }));
        popupMenu_->AddItem(MenuItemData::Submenu(Tr("Drop files"), drop));
    }
    if (settings_.dropFilesOn == "desktop" && desktopIcons_) {
        popupMenu_->AddItem(MenuItemData::Action(Tr("Arrange icons"), [this]() {
            if (desktopIcons_) desktopIcons_->ArrangeIcons();
        }));
    }
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Notes on the wallpaper"), settings_.stickerboardVisible,
                                               [this](bool on) { ToggleStickerboard(on); }));
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Widget board"), widgetWindow_ && settings_.widgets.boardVisible,
                                               [this](bool on) { ToggleWidgetBoard(on); }));
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Weather beside the clock"), settings_.widgets.weatherOnBar,
                                               [this](bool on) { SetWeatherOnBar(on); }));
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Tool applications on the taskbar too"),
                                               settings_.toolAppsOnTaskbar,
                                               [this](bool on) { SetToolAppsOnTaskbar(on); }));
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Tools ordered by use"), settings_.toolOrder == "use",
                                               [this](bool on) { SetToolOrder(on ? "use" : "fixed"); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    if (UltraCanvasDesktopShell::CanOpenDisplaySettings()) {
        popupMenu_->AddItem(MenuItemData::Action(Tr("Display settings..."), [this]() { OpenDisplaySettings(); }));
    }
    popupMenu_->AddItem(MenuItemData::Action(Tr("Desktop settings..."), [this]() { OpenSystemSettings(); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

void UltraDesktopWindow::ShowBarMenu(int windowX, int windowY) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("BarMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    if (!DockLayout() && !PanelLayout() && at_->bars.taskbar) {
        popupMenu_->AddItem(MenuItemData::Header(Tr("Taskbar")));
        for (MenuItemData& item : TaskbarItems()) popupMenu_->AddItem(item);
        popupMenu_->AddItem(MenuItemData::Separator());
    }
    if (at_->dock) popupMenu_->AddItem(MenuItemData::Submenu(Tr("Dock"), DockItems()));
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Desktop layout"), LayoutItems()));
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Theme"), ThemeItems()));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Desktop settings..."), [this]() { OpenSystemSettings(); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

// A right click on a bar's group: the item's own menu when it has one (a
// running or pinned application, the screenshot, the clipboard, a tray
// icon), else the bar's.
void UltraDesktopWindow::InstallBarMenu(const std::shared_ptr<UltraCanvasToolbar>& group) {
    if (!group) return;
    group->SetOnContextMenu([this, bar = group.get()](const Point2Di& at, const std::string& itemId) {
        if (!itemId.empty()) {
            auto button = std::dynamic_pointer_cast<UltraCanvasButton>(bar->GetWidget(itemId));
            if (button && button->onContextMenu) {
                // A copy: the menu may rebuild the bar, and the button with it.
                auto handler = button->onContextMenu;
                handler(at.x, at.y);
                return;
            }
        }
        if (bar == at_->info.get() || bar == at_->infoRows.get()) ShowInfoBarMenu(at.x, at.y, itemId);
        else ShowBarMenu(at.x, at.y);
    });
}

void UltraDesktopWindow::ShowInfoBarMenu(int windowX, int windowY, const std::string& itemId) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("InfoBarMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(InfoItemHeader(itemId));
    AddInfoBarItems(*popupMenu_);
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Theme"), ThemeItems()));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Desktop settings..."), [this]() { OpenSystemSettings(); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(ToolbarMenuX(windowX, 250), windowY), *at_->window, settings);
}

MenuItemData UltraDesktopWindow::InfoItemHeader(const std::string& itemId) {
    // A service's own icon (not a tray icon, not the space between): its
    // name, and a switch that hides it - or shows it again, as the menu
    // stays open after the switch.
    const std::string title = InfoItemTitle(itemId);
    if (title.empty()) return MenuItemData::Header(Tr("Info bar"));
    return MenuItemData::HeaderSwitch(title, settings_.ShowsInfoItem(itemId),
                                      [this, itemId](bool on) { SetInfoItemShown(itemId, on); },
                                      Tr("On"), Tr("Off"));
}

// The icon's own switch is in the menu's title (InfoItemHeader).
void UltraDesktopWindow::AddInfoBarItems(UltraCanvasMenu& menu) {
    menu.AddItem(MenuItemData::Action(Tr("Info bar icons..."), [this]() { OpenSystemSettings(kInfoBarSettingsPage); }));
}

void UltraDesktopWindow::SetInfoItemShown(const std::string& id, bool shown) {
    if (settings_.ShowsInfoItem(id) == shown) return;
    settings_.SetShowsInfoItem(id, shown);
    ApplySettings();   // saved, and the bars built again with or without the icon
}

void UltraDesktopWindow::SetDropTarget(const std::string& target) {
    if (!DesktopSettings::IsDropTarget(target) || settings_.dropFilesOn == target) return;
    settings_.dropFilesOn = target;
    SaveSettings();
    if (desktopIcons_) {
        desktopIcons_->SetVisible(target == "desktop");
        if (target == "desktop") desktopIcons_->Refresh(true);
        if (main_->workArea) main_->workArea->InvalidateLayout();
    }
    if (main_->window) main_->window->RequestRedraw();
}

void UltraDesktopWindow::NoteIconDragStart() {
    otherWindowRects_.clear();
    const int current = UltraCanvasDesktopShell::GetCurrentVirtualDesktop();
    for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
        if (!UltraDesktopTasksWindow::Listed(w) || w.minimized) continue;
        if (w.virtualDesktop >= 0 && current >= 0 && w.virtualDesktop != current) continue;
        int x = 0, y = 0, width = 0, height = 0;
        if (!UltraCanvasDesktopShell::GetWindowBounds(w.id, x, y, width, height)) continue;
        if (width > 0 && height > 0) otherWindowRects_.emplace_back(x, y, width, height);
    }
}

bool UltraDesktopWindow::PointOverOtherWindow(const Point2Di& windowPoint) {
    if (otherWindowRects_.empty()) return false;
    const ScreenScope here(*this, main_);   // the icons are the main screen's
    const int x = ScreenX(static_cast<float>(windowPoint.x));
    const int y = ScreenY(static_cast<float>(windowPoint.y));
    for (const Rect2Di& rect : otherWindowRects_) {
        if (rect.Contains(x, y)) return true;
    }
    return false;
}

void UltraDesktopWindow::DropFiles(const std::vector<std::string>& files, const Point2Df& at) {
    if (files.empty()) return;
    if (settings_.dropFilesOn == "desktop" && desktopIcons_) {
        std::string error;
        if (!desktopIcons_->TakeFiles(files, at, error)) {
            UltraCanvasAlert::Error(TrF("Not every file could be put on the desktop: {0}", error), "UltraDesktop",
                                    nullptr, at_->window.get());
        }
        return;
    }
    // The Sticker board, in its "Unsorted" category; it shows, so the files
    // are seen to have landed.
    PrepareCategoryBoard();
    if (!categoryBoard_) return;
    categoryBoard_->AddFilesToCategory(files, kUnsortedCategory);
    if (!settings_.categoryBoard.visible || (boardWindow_ && !boardWindow_->IsOnCurrentDesktop())) {
        ToggleCategoryBoard(true);
    }
}

void UltraDesktopWindow::SetTaskbarEdge(const std::string& screen, TaskbarEdge edge) {
    ChangeBars(screen, [edge](ScreenBars& bars) { bars.taskbarEdge = edge; });
}

void UltraDesktopWindow::SetTaskbarShow(const std::string& show) {
    if (!IsBarShow(show) || settings_.taskbarShow == show) return;
    settings_.taskbarShow = show;
    ApplySettings();
}

void UltraDesktopWindow::SetTheme(const std::string& look) {
    // The system's look, for every application: "dark", "light" or
    // "system" (the host's). Written to Appearance.conf; this application
    // reads it again now, the others when their settings watcher sees the
    // file change - and FollowLook rebuilds the bars.
    if (look != "dark" && look != "light" && look != "system") return;
    AppearanceSettings appearance = AppearanceSettings::Load();
    if (appearance.look == look) return;
    appearance.look = look;
    if (!appearance.Save()) {
        debugOutput << "UltraDesktop: the look could not be saved" << std::endl;
        return;
    }
    if (auto* app = UltraCanvasApplication::GetInstance()) app->RefreshHostAppearance();
    FollowLook();
}

void UltraDesktopWindow::FollowLook() {
    const std::string theme = UltraCanvasTheme::Current().dark ? "dark" : "light";
    if (theme == settings_.theme) return;
    settings_.theme = theme;
    SaveSettings();
    if (!main_->window) return;
    BuildLayout();
    RefreshDesktops();
}

void UltraDesktopWindow::ChooseWallpaper() {
    FileDialogOptions options;
    options.title = Tr("Choose a wallpaper");
    options.parentWindow = at_->window.get();
    const std::string current = WallpaperPath();
    if (!current.empty()) options.initialDirectory = PathToUtf8(PathFromUtf8(current).parent_path());
    UltraCanvasFileLoader::AddPictureLoadTypes(options);
    UltraCanvasFileLoader::OpenFileDialog(options, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        SetWallpaper(path);
    });
}

void UltraDesktopWindow::SetWallpaper(const std::string& path) {
    settings_.wallpaper = path;
    settings_.liveEarth.clear();
    SaveSettings();
    ShowWallpaper();
}

void UltraDesktopWindow::ShowWallpaper() {
    ForEachScreen([this]() {
        if (at_->wallpaper) LoadWallpaper(*at_->wallpaper);
        if (at_->window) at_->window->RequestRedraw();
    });
}

void UltraDesktopWindow::TickWallpaperPictures() {
    ForEachScreen([this]() {
        if (!at_->wallpaper || !at_->window) return;
        const Size2Di now(static_cast<int>(std::lround(at_->wallpaper->GetWidth())),
                          static_cast<int>(std::lround(at_->wallpaper->GetHeight())));
        const float scale = at_->window->GetDeviceScale();
        if (now.width <= 0 || now.height <= 0 || (now == at_->wallpaperSize && scale == at_->wallpaperScale)) return;
        at_->wallpaperSize = now;
        at_->wallpaperScale = scale;
        // Any other wallpaper fits itself to its new size.
        if (!(liveWallpaper_ && liveWallpaper_->Image()) && UltraDesktopWallpaperPictures::Makes(WallpaperPath())) {
            LoadWallpaper(*at_->wallpaper);
        }
    });
}

std::vector<MenuItemData> UltraDesktopWindow::WallpaperFitItems() {
    // A round Earth is always shown whole: nothing to choose while it is there.
    const EarthView* earth = FindEarthView(settings_.liveEarth);
    const bool globe = earth && earth->globe;
    const std::string shown = globe ? "whole" : settings_.wallpaperFit;
    const auto choice = [this, globe, shown](const std::string& label, const char* fit) {
        MenuItemData item = MenuItemData::Radio(label, 5, shown == fit, [this, fit]() {
            settings_.wallpaperFit = fit;
            SaveSettings();
            ShowWallpaper();
        });
        item.enabled = !globe;
        return item;
    };
    return {choice(Tr("Fill the screen, edges cut off"), "fill"), choice(Tr("Show the whole picture"), "whole"),
            choice(Tr("Stretch to the screen"), "stretch")};
}

std::vector<MenuItemData> UltraDesktopWindow::LiveEarthItems() {
    const auto set = [this](const std::string& view) {
        settings_.liveEarth = view;
        SaveSettings();
        ShowWallpaper();
        TickLiveWallpaper();
    };
    std::vector<MenuItemData> items;
    items.push_back(MenuItemData::Radio(Tr("Off"), 6, settings_.liveEarth.empty(), [set]() { set(""); }));
    for (const EarthView& view : EarthViews()) {
        items.push_back(MenuItemData::Radio(EarthViewName(view.id), 6, settings_.liveEarth == view.id,
                                            [set, id = view.id]() { set(id); }));
    }
    items.push_back(MenuItemData::Separator());
    std::vector<MenuItemData> often;
    for (const int minutes : kLiveEarthMinutes) {
        often.push_back(MenuItemData::Radio(LiveEarthEveryWords(minutes), 7, settings_.liveEarthMinutes == minutes,
                                            [this, minutes]() {
                                                settings_.liveEarthMinutes = minutes;
                                                SaveSettings();
                                                TickLiveWallpaper();
                                            }));
    }
    items.push_back(MenuItemData::Submenu(Tr("New picture"), often));
    items.push_back(MenuItemData::Checkbox(Tr("High resolution"), settings_.liveEarthHighResolution, [this](bool on) {
        settings_.liveEarthHighResolution = on;
        SaveSettings();
        TickLiveWallpaper();
    }));
    if (settings_.liveEarth.empty() || !liveWallpaper_) return items;
    items.push_back(MenuItemData::Action(Tr("Look for a new one now"), [this]() {
        liveWallpaper_->Refresh();
        TickLiveWallpaper();
    }));
    // What is shown, or why nothing newer is.
    const std::string state = liveWallpaper_->Loading()   ? Tr("Reading...")
                              : liveWallpaper_->Failed() ? Tr("No new picture could be fetched")
                                                         : std::string();
    const std::string caption = liveWallpaper_->Caption();
    if (!state.empty() || !caption.empty()) items.push_back(MenuItemData::Separator());
    if (!state.empty()) items.push_back(MenuItemData::Header(state));
    if (!caption.empty()) {
        items.push_back(MenuItemData::Header(caption));
        // The credit in full: the line on the wallpaper has room for the name.
        items.push_back(MenuItemData::Action(Tr("About the picture..."), [this]() {
            if (!liveWallpaper_ || !at_->window) return;
            UltraCanvasAlert::Info(liveWallpaper_->Caption() + "\n\n" + liveWallpaper_->Credit(), Tr("Live Earth"),
                                   nullptr, at_->window.get());
        }));
    }
    return items;
}

// The picture is as large as the largest screen shows it; the others scale it.
void UltraDesktopWindow::TickLiveWallpaper() {
    if (!liveWallpaper_) return;
    int width = 0;
    int height = 0;
    ForEachScreen([&]() {
        if (!at_->window) return;
        const int across = at_->window->LogicalToPhysical(at_->window->GetWidth());
        const int down = at_->window->LogicalToPhysical(at_->window->GetHeight());
        if (static_cast<double>(across) * down <= static_cast<double>(width) * height) return;
        width = across;
        height = down;
    });
    if (width > 0) liveWallpaper_->Tick(width, height);
}

void UltraDesktopWindow::OpenDisplaySettings() {
    std::string error;
    if (UltraCanvasDesktopShell::OpenDisplaySettings(&error)) return;
    debugOutput << "UltraDesktop: display settings: " << error << std::endl;
    UltraCanvasAlert::Error(TrF("The display settings could not be opened: {0}", error), "UltraDesktop", nullptr,
                            at_->window.get());
}

// ===== WHAT THE BARS DO =====

void UltraDesktopWindow::OpenSystemSettings(const std::string& page) {
    std::string error;
    std::vector<std::string> arguments;
    if (!page.empty()) arguments = {"--page", page};
    if (UltraCanvasDesktopShell::LaunchProgram("UOS-Settings", arguments, &error)) return;
    debugOutput << "UltraDesktop: UOS-Settings: " << error << std::endl;
    UltraCanvasDialogManager::ShowWarning(
            Tr("UOS-Settings, the ULTRA OS settings application, could not be started. "
               "It holds the desktop's settings too: install it beside UltraDesktop or "
               "on the PATH.") + "\n\n" + error,
            Tr("ULTRA OS settings"), nullptr, at_->window.get());
}

void UltraDesktopWindow::OpenAppStarter() {
    if (appStarter_ && appStarter_->IsOpen()) {
        appStarter_->Raise(at_->window.get());
        BringToUsedScreen(appStarter_->Window().get());
        return;
    }
    UltraDesktopAppStarter::Hooks hooks;
    hooks.isPinned = [this](const UCDesktopEntry& entry) { return IsPinned(entry); };
    hooks.setPinned = [this](const UCDesktopEntry& entry, bool pinned) { SetPinned(entry, pinned); };
    hooks.keyOf = [](const UCDesktopEntry& entry) { return PinKey(entry); };
    hooks.started = [this](const UCDesktopEntry& entry) { NoteAppStarted(entry); };
    hooks.recent = [this]() { return settings_.recentApps; };
    hooks.recentShown = static_cast<size_t>(settings_.recentAppsShown);
    hooks.splitAbove = static_cast<size_t>(settings_.appsSplitAbove);
    hooks.display = settings_.appsDisplay;
    hooks.iconPlate = settings_.appsIconPlate;
    hooks.cardStyle = settings_.appsCardStyle;
    hooks.headingSize = settings_.appsCardHeadingSize;
    hooks.openSettings = [this]() { OpenSystemSettings("apps/window"); };
    hooks.setDisplay = [this](const std::string& display) {
        settings_.appsDisplay = display;
        SaveSettings();
    };
    hooks.pinned = [this]() { return settings_.pinnedApps; };
    hooks.screenMargin = kBarThickness;   // clear of the bars, on every side
    hooks.moved = [this]() { return settings_.appMoves; };
    hooks.setMoved = [this](const std::string& key, const std::string& groupKey) {
        if (key.empty()) return;
        if (groupKey.empty()) {
            settings_.appMoves.erase(key);
        } else {
            settings_.appMoves[key] = groupKey;
        }
        SaveSettings();
    };
    // Removed from the window, dropped on it, and how each starts.
    hooks.hidden = [this]() { return settings_.hiddenApps; };
    hooks.hide = [this](const std::string& key) {
        if (key.empty()) return;
        auto& hidden = settings_.hiddenApps;
        if (std::find(hidden.begin(), hidden.end(), key) == hidden.end()) hidden.push_back(key);
        SaveSettings();
    };
    hooks.added = [this]() { return settings_.addedApps; };
    hooks.add = [this](const std::string& path) {
        auto& added = settings_.addedApps;
        if (path.empty() || std::find(added.begin(), added.end(), path) != added.end()) return;
        added.push_back(path);
        SaveSettings();
    };
    hooks.removeAdded = [this](const std::string& path) {
        auto& added = settings_.addedApps;
        added.erase(std::remove(added.begin(), added.end(), path), added.end());
        SaveSettings();
    };
    hooks.startOptions = [this](const std::string& key) {
        DesktopLaunchOptions options;
        const auto found = settings_.appStartOptions.find(key);
        if (found != settings_.appStartOptions.end()) {
            options.asAdministrator = found->second.asAdministrator;
            options.compatibilityMode = found->second.compatibilityMode;
        }
        return options;
    };
    hooks.setStartOptions = [this](const std::string& key, const DesktopLaunchOptions& options) {
        if (key.empty()) return;
        if (options.Any()) {
            DesktopSettings::AppStartOptions kept;
            kept.asAdministrator = options.asAdministrator;
            kept.compatibilityMode = options.compatibilityMode;
            settings_.appStartOptions[key] = kept;
        } else {
            settings_.appStartOptions.erase(key);
        }
        SaveSettings();
    };
    appStarter_ = std::make_shared<UltraDesktopAppStarter>(std::move(hooks));
    appStarter_->Open(at_->window.get());
    FollowWindow(appStarter_->Window().get());
    BringToUsedScreen(appStarter_->Window().get());
}

void UltraDesktopWindow::NoteAppStarted(const UCDesktopEntry& entry) {
    settings_.NoteAppStarted(PinKey(entry));
    SaveSettings();
}

void UltraDesktopWindow::OpenTasks() {
    if (tasks_ && tasks_->IsOpen()) {
        tasks_->Raise(at_->window.get());
        return;
    }
    tasks_ = std::make_shared<UltraDesktopTasksWindow>();
    tasks_->Open(at_->window.get());
}

void UltraDesktopWindow::OpenRamDisc() {
    if (settings_.ramDiscPath != kRamDiscFromFiler) {
        OpenFiler(settings_.ramDiscPath);   // a folder of the user's choosing
        return;
    }
    // UltraFiler knows its RAM discs: it shows the disc, or opens the New
    // RAM disc dialog when there is none. Another file manager does not
    // know --ram-disc, and is opened as it is.
    if (!FilerIsUltraFiler()) {
        OpenFiler();
        return;
    }
    LaunchFiler({"--ram-disc"});
}

bool UltraDesktopWindow::FilerIsUltraFiler() const {
    return PathToUtf8(PathFromUtf8(settings_.filerProgram).stem()) == "UltraFiler";
}

void UltraDesktopWindow::OnFilerToggled(bool on) {
    HidePreviews();
    if (filerWindows_.empty()) {
        UpdateFilerButton();   // pressed only once a window of it has the focus
        OpenFiler();
        return;
    }
    if (filerWindows_.size() == 1) {
        const uint64_t id = filerWindows_.front().id;
        if (on) UltraCanvasDesktopShell::ActivateWindow(id);
        else UltraCanvasDesktopShell::MinimizeWindow(id);
        return;
    }
    // Several windows: the click does not pick one, the menu does. The
    // button keeps showing whether one of them has the focus.
    UpdateFilerButton();
    auto bar = at_->pinnedBar.lock();
    auto button = bar ? bar->GetWidget("filer") : nullptr;
    if (!button) return;
    const Rect2Df bounds = button->GetBoundsInWindow();
    ShowFilerMenu(static_cast<int>(bounds.x), static_cast<int>(bounds.y + bounds.height));
}

void UltraDesktopWindow::UpdateFilerButton() {
    ForEachScreen([this]() { UpdateFilerButtonHere(); });
}

void UltraDesktopWindow::UpdateFilerButtonHere() {
    auto bar = at_->pinnedBar.lock();
    if (!bar) return;
    auto button = std::dynamic_pointer_cast<UltraCanvasButton>(bar->GetWidget("filer"));
    if (!button) return;
    bool active = false;
    for (const RunningWindow& w : filerWindows_) {
        if (w.active && !w.minimized) active = true;
    }
    if (button->IsPressed() != active) button->SetPressed(active);
    const int count = static_cast<int>(filerWindows_.size());
    const auto badge = bar->GetItemBadge("filer");
    if (count > 1) {
        if (!badge || badge->GetText() != std::to_string(count)) bar->SetItemBadgeCount("filer", count);
    } else if (badge) {
        bar->ClearItemBadge("filer");
    }
    if (DockLayout() && settings_.dock.names) return;   // the dock says the name itself (NameDockItems)
    // One window: its folder, as a running application's button says it.
    const std::string tooltip = count == 1 && !filerWindows_.front().title.empty()
                                        ? filerWindows_.front().title
                                        : std::string("UltraFiler");
    if (button->GetTooltip() != tooltip) button->SetTooltip(tooltip);
}

void UltraDesktopWindow::ShowFilerMenu(int windowX, int windowY) {
    if (!at_->window) return;
    HidePreviews();
    std::vector<uint64_t> ids;
    for (const RunningWindow& w : filerWindows_) ids.push_back(w.id);
    popupMenu_ = std::make_shared<UltraCanvasMenu>("FilerMenu", 0, 0, 260, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header("UltraFiler"));
    popupMenu_->AddItem(MenuItemData::Action(Tr("New window"), [this]() { OpenFiler(); }));
    if (!ids.empty()) {
        popupMenu_->AddItem(MenuItemData::Separator());
        for (const RunningWindow& w : filerWindows_) {
            const uint64_t id = w.id;
            popupMenu_->AddItem(MenuItemData::Action(Shorten(w.title.empty() ? std::string("UltraFiler") : w.title, 40),
                                                     [id]() { UltraCanvasDesktopShell::ActivateWindow(id); }));
        }
        popupMenu_->AddItem(MenuItemData::Separator());
        popupMenu_->AddItem(MenuItemData::Action(Tr("Minimize all"), [ids]() {
            for (const uint64_t id : ids) UltraCanvasDesktopShell::MinimizeWindow(id);
        }));
        popupMenu_->AddItem(MenuItemData::Action(
                ids.size() == 1 ? Tr("Close window") : TrF("Close all {0} windows", ids.size()), [this, ids]() {
                    for (const uint64_t id : ids) UltraCanvasDesktopShell::CloseWindow(id);
                    windowsDirty_.store(true);
                }));
    }
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

void UltraDesktopWindow::OpenFiler(const std::string& path) {
    std::vector<std::string> arguments;
    if (!path.empty()) arguments.push_back(path);
    LaunchFiler(arguments);
}

void UltraDesktopWindow::LaunchFiler(const std::vector<std::string>& arguments) {
    std::string error;
    if (!UltraCanvasDesktopShell::LaunchProgram(settings_.filerProgram, arguments, &error)) {
        debugOutput << "UltraDesktop: " << error << std::endl;
    }
}

void UltraDesktopWindow::OpenSnip(const std::vector<std::string>& arguments) {
    std::string error;
    if (UltraCanvasDesktopShell::FindProgram("UltraSnip").empty()) {
        // No UltraSnip beside the desktop: the whole screen to Pictures, as before
        TakeScreenshot();
        return;
    }
    if (UltraCanvasDesktopShell::LaunchProgram("UltraSnip", arguments, &error)) return;
    debugOutput << "UltraDesktop: UltraSnip could not be started: " << error << std::endl;
    UltraCanvasAlert::Error(TrF("UltraSnip could not be started: {0}", error), Tr("Screenshot"), nullptr, at_->window.get());
}

// ===== ULTRATODO'S BOARD =====

bool UltraDesktopWindow::AskToDo(const std::vector<std::string>& arguments, bool tell) {
    std::string error;
    if (UltraCanvasDesktopShell::LaunchProgram("UltraToDo", arguments, &error)) return true;
    debugOutput << "UltraDesktop: UltraToDo could not be started: " << error << std::endl;
    if (tell) {
        UltraCanvasAlert::Error(TrF("UltraToDo could not be started: {0}", error), Tr("Tasks"), nullptr,
                                at_->window.get());
    }
    return false;
}

std::string UltraDesktopWindow::ToDoBoardPlace() {
    const ScreenScope here(*this, ScreenOf(todoScreen_));
    if (!at_->workArea) return "";
    const Rect2Df bounds = FreeWorkArea(*at_);
    if (bounds.width < 10 || bounds.height < 10) return "";
    return std::to_string(ScreenX(bounds.x)) + "," + std::to_string(ScreenY(bounds.y)) + "," +
           std::to_string(static_cast<int>(bounds.width)) + "," + std::to_string(static_cast<int>(bounds.height));
}

void UltraDesktopWindow::ToggleToDoBoard(bool visible) {
    // Open on another virtual desktop: the click brings it here, as the
    // Sticker board's does.
    // Or open on another screen.
    const bool otherDesktop = todoDesktop_ >= 0 && currentDesktop_ >= 0 && todoDesktop_ != currentDesktop_;
    if (!visible && todoShown_ && (otherDesktop || ScreenOf(todoScreen_) != at_)) {
        visible = true;
    }
    bool asked = false;
    if (visible) {
        todoScreen_ = at_;   // on the screen it was asked for on
        todoPlace_ = todoNextPlace_ = ToDoBoardPlace();
        asked = !todoPlace_.empty() && AskToDo({"--board", todoPlace_}, true);
    } else {
        asked = AskToDo({"--hide-board"}, false);
    }
    todoWanted_ = visible;
    todoWaitTicks_ = asked ? kToDoBoardTicks : 0;
    SetToolPressed("todo", asked ? visible : todoShown_);
}

void UltraDesktopWindow::FollowToDoBoard(const std::vector<DesktopWindowInfo>& windows) {
    const DesktopWindowInfo* board = nullptr;
    for (const DesktopWindowInfo& w : windows) {
        if (w.minimized) continue;
        // A system that tells no titles: the window that came when asked for.
        const bool nameless = w.title.empty() && todoWanted_ && DesktopSettings::IsToDoBoard(w.appClass, "UltraToDo");
        if (nameless || DesktopSettings::IsToDoBoard(w.appClass, w.title)) board = &w;
    }
    const bool shown = board != nullptr;
    todoDesktop_ = board ? board->virtualDesktop : -1;
    todoWindow_ = board ? board->id : 0;
    if (todoWaitTicks_ > 0) {
        if (shown != todoWanted_) return;   // still on its way
        todoWaitTicks_ = 0;
        // The desktop had the click, so on Windows only it may bring another
        // program's window forward.
        if (shown) UltraCanvasDesktopShell::ActivateWindow(board->id);
    }
    if (shown && !todoShown_) PutAwayOtherBoards("todo");
    todoShown_ = shown;
    SetToolPressed("todo", shown);
}

void UltraDesktopWindow::PlaceToDoBoard() {
    if (todoWaitTicks_ > 0 && --todoWaitTicks_ == 0) windowsDirty_.store(true);   // it did not come: as it is
    if (!todoShown_ || todoWaitTicks_ > 0) return;
    const std::string place = ToDoBoardPlace();
    if (place.empty() || place == todoPlace_) return;
    // Each move is a program started: only once the bars have settled.
    if (place != todoNextPlace_) {
        todoNextPlace_ = place;
        return;
    }
    todoPlace_ = place;
    AskToDo({"--move-board", place}, false);
}

void UltraDesktopWindow::SetToolAppsOnTaskbar(bool shown) {
    if (settings_.toolAppsOnTaskbar == shown) return;
    settings_.toolAppsOnTaskbar = shown;
    SaveSettings();
    windowsDirty_.store(true);
}

void UltraDesktopWindow::NoteToolUsed(const std::string& id) {
    const std::vector<std::string> before = settings_.OrderTools(OrganiserTools());
    settings_.NoteToolUsed(id, OrganiserTools());
    SaveSettings();
    if (settings_.OrderTools(OrganiserTools()) != before) toolsPending_ = true;
}

// The tools follow the desktops and the separator in organiser: they are
// put in DesktopSettings::OrderTools' order in the places they hold.
void UltraDesktopWindow::ArrangeTools() {
    toolsPending_ = false;
    ForEachScreen([this]() { ArrangeToolsHere(); });
}

void UltraDesktopWindow::ArrangeToolsHere() {
    if (!at_->organiser) return;
    int first = -1;
    for (const std::string& id : OrganiserTools()) {
        const int at = at_->organiser->GetItemIndex(id);
        if (at >= 0 && (first < 0 || at < first)) first = at;
    }
    if (first < 0) return;
    int to = first;
    for (const std::string& id : settings_.OrderTools(OrganiserTools())) {
        const int from = at_->organiser->GetItemIndex(id);
        if (from < 0) continue;
        if (from != to) at_->organiser->MoveItem(from, to);
        ++to;
    }
}

void UltraDesktopWindow::WatchToolHover(const std::shared_ptr<UltraCanvasButton>& button) {
    if (!button) return;
    button->onHoverEnter = [this]() { toolHovered_ = true; };
    button->onHoverLeave = [this]() {
        toolHovered_ = false;
        toolLeft_ = std::chrono::steady_clock::now();
    };
}

void UltraDesktopWindow::SetToolOrder(const std::string& order) {
    if (!DesktopSettings::IsToolOrder(order) || settings_.toolOrder == order) return;
    settings_.toolOrder = order;
    SaveSettings();
    ArrangeTools();
}

void UltraDesktopWindow::ShowScreenshotMenu(int windowX, int windowY) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("ScreenshotButtonMenu", 0, 0, 260, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Tr("Snip")));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Snip an area"), [this]() { OpenSnip({"--rectangle"}); }));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Snip a window"), [this]() { OpenSnip({"--window"}); }));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Snip the whole screen"), [this]() { OpenSnip({"--screen"}); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Record an area"), [this]() { OpenSnip({"--rectangle", "--video"}); }));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Record a window"), [this]() { OpenSnip({"--window", "--video"}); }));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Record the whole screen"), [this]() { OpenSnip({"--screen", "--video"}); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Screenshot now, to Pictures"), [this]() { TakeScreenshot(); }));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Open UltraSnip"), [this]() { OpenSnip({}); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(ToolbarMenuX(windowX, 270), windowY), *at_->window, settings);
}

void UltraDesktopWindow::TakeScreenshot() {
    const std::string path = UltraCanvasDesktopShell::DefaultScreenshotPath();
    std::string error;
    const bool taken = UltraCanvasDesktopShell::CaptureScreen(path, &error);
    if (!taken) debugOutput << "UltraDesktop: screenshot failed: " << error << std::endl;
    ForEachScreen([this, taken, &path, &error]() {
        if (!at_->organiser) return;
        at_->organiser->SetItemBadgeDot("screenshot", taken ? kMarkerSaved : kMarkerOn);
        if (auto button = at_->organiser->GetWidget("screenshot")) {
            button->SetTooltip(taken ? TrF("Saved {0}", path) : TrF("Screenshot failed: {0}", error));
        }
    });
    screenshotBadgeTicks_ = kScreenshotTicks;
}

void UltraDesktopWindow::ToggleStickerboard(bool visible) {
    settings_.stickerboardVisible = visible;
    if (stickerboard_) {
        stickerboard_->SetVisible(visible);
        if (main_->workArea) main_->workArea->InvalidateLayout();
        if (main_->window) main_->window->RequestRedraw();
    }
    if (visible) PutAwayOtherBoards("stickerboard");
    SetToolPressed("stickerboard", visible);
    SaveSettings();
}

// Asked once the board `shown` is up: the wallpaper does not show through in
// between, and hiding the board that had the focus moves it nowhere else. The
// two with a window are hidden here and not through their Toggle..., which
// would bring one that is open on another virtual desktop to this one instead.
void UltraDesktopWindow::PutAwayOtherBoards(const std::string& shown) {
    if (shown != "categoryboard" && settings_.categoryBoard.visible) {
        settings_.categoryBoard.visible = false;
        if (boardWindow_) boardWindow_->Hide();
        SetToolPressed("categoryboard", false);
    }
    if (shown != "widgets" && settings_.widgets.boardVisible) {
        settings_.widgets.boardVisible = false;
        if (widgetWindow_) widgetWindow_->Hide();
        SetToolPressed("widgets", false);
    }
    if (shown != "stickerboard" && settings_.stickerboardVisible) ToggleStickerboard(false);
    if (shown != "todo" && (todoWaitTicks_ > 0 ? todoWanted_ : todoShown_)) {
        // Not through ToggleToDoBoard, as the two above.
        todoWanted_ = false;
        todoWaitTicks_ = AskToDo({"--hide-board"}, false) ? kToDoBoardTicks : 0;
        SetToolPressed("todo", todoWaitTicks_ == 0 && todoShown_);
    }
}

void UltraDesktopWindow::CloseCategoryBoard() {
    at_ = ScreenOf(boardScreen_);
    ToggleCategoryBoard(false);
}

void UltraDesktopWindow::ToggleCategoryBoard(bool visible) {
    // Open, but on another virtual desktop: the click asks for the board and
    // gets it here (ShowCategoryBoard brings it over). Hiding it where
    // nobody is looking would look like a click that did nothing, and take
    // a second one to show it.
    // The same for one that is open on another screen.
    if (!visible && boardWindow_ && boardWindow_->IsWindowVisible() &&
        (!boardWindow_->IsOnCurrentDesktop() || ScreenOf(boardScreen_) != at_)) {
        visible = true;
    }
    settings_.categoryBoard.visible = visible;
    if (visible) {
        boardScreen_ = at_;   // on the screen it was asked for on
        ShowCategoryBoard();
        PutAwayOtherBoards("categoryboard");
    } else if (boardWindow_) {
        boardWindow_->Hide();
    }
    SetToolPressed("categoryboard", visible);
    SaveSettings();
}

// The Sticker board fills the work area - the space between the bars - in a
// window of its own, so it can sit in the stack of windows rather than under
// all of them: shown, then the application that was in front is brought
// back above it, so the board is second from the top and the application
// stays where the person was working.
void UltraDesktopWindow::ShowCategoryBoard() {
    PrepareCategoryBoard();
    if (!boardWindow_) return;
    PlaceCategoryBoard();
    boardWindow_->Show();
    boardWindow_->RaiseAndFocus();
    // The application in front before the click goes back above the board -
    // not UltraToDo's own board, which goes away (PutAwayOtherBoards).
    if (lastPasteWindow_ != 0 && lastPasteWindow_ != todoWindow_) UltraCanvasDesktopShell::ActivateWindow(lastPasteWindow_);
}

// The board's window and its cards, not shown: on the first click, or
// beforehand when "Start with the desktop" names the Sticker board, so the
// click shows it with its thumbnails already made.
void UltraDesktopWindow::PrepareCategoryBoard() {
    const std::shared_ptr<DeskScreen> screen = ScreenOf(boardScreen_);
    if (!screen->workArea) return;
    if (!boardWindow_) {
        WindowConfig config;
        config.title = Tr("Sticker board");
        config.type = WindowType::Borderless;
        const Rect2Df bounds = FreeWorkArea(*screen);
        config.width = std::max(400, static_cast<int>(bounds.width));
        config.height = std::max(300, static_cast<int>(bounds.height));
        config.resizable = false;
        config.minimizable = false;
        config.maximizable = false;
        config.minWidth = 200;
        config.minHeight = 150;
        config.backgroundColor = Color(250, 250, 250, 255);
        boardWindow_ = CreateWindow(config);
        if (!boardWindow_) return;
        boardRect_ = Rect2Di(0, 0, 0, 0);
        FollowWindow(boardWindow_.get());
        categoryBoard_ = std::make_shared<UltraDesktopCategoryBoard>("CategoryBoard", this);
        categoryBoard_->LoadFrom(settings_);
        boardWindow_->AddChild(categoryBoard_);
        // Ctrl+V anywhere on the board's window is the board's, whatever in
        // it has the focus (its display-style list, say).
        boardWindow_->InstallEventFilter("CategoryBoard.Paste",
                                         [board = categoryBoard_.get()](const UCEvent& event) {
                                             return board->HandlePasteKey(event);
                                         },
                                         {UCEventType::KeyDown});
        auto fit = [board = categoryBoard_.get(), win = boardWindow_.get()](int w, int h) {
            board->SetElementAbsolutePosition(Point2Df(0, 0));
            board->SetElementSize(Size2Df(static_cast<float>(std::max(1, w)), static_cast<float>(std::max(1, h))));
            board->InvalidateLayout();
            win->AddDirtyRectangle(Rect2Di(0, 0, w, h));
        };
        int w = 0, h = 0;
        boardWindow_->GetWindowSize(w, h);
        fit(w, h);
        boardWindow_->onWindowResize = fit;
        // Closed from outside (the window manager, a task manager): gone,
        // and the button says so.
        boardWindow_->onWindowClosed = [this]() {
            categoryBoard_.reset();
            boardWindow_.reset();
            settings_.categoryBoard.visible = false;
            SetToolPressed("categoryboard", false);
        };
        PlaceCategoryBoard();
    }
}

// Over the work area, in screen pixels; again whenever the bars move (a
// monitor change, the taskbar's edge) - the UI timer asks.
void UltraDesktopWindow::PlaceCategoryBoard() {
    const ScreenScope here(*this, ScreenOf(boardScreen_));
    if (!boardWindow_ || !at_->workArea) return;
    const Rect2Df bounds = FreeWorkArea(*at_);
    if (bounds.width < 10 || bounds.height < 10) return;
    const Rect2Di wanted(ScreenX(bounds.x), ScreenY(bounds.y), static_cast<int>(bounds.width),
                         static_cast<int>(bounds.height));
    if (wanted.x == boardRect_.x && wanted.y == boardRect_.y && wanted.width == boardRect_.width &&
        wanted.height == boardRect_.height) {
        return;
    }
    boardRect_ = wanted;
    boardWindow_->SetWindowSize(wanted.width, wanted.height);
    boardWindow_->SetWindowPosition(wanted.x, wanted.y);
}

int UltraDesktopWindow::DesiredDesktopCount() const {
    // What the user just chose in the settings wins for the rebuild that
    // follows it (the manager answers the request asynchronously); otherwise
    // the window manager's own count, since it is the one that has the
    // desktops; the settings value only where there is no manager to ask.
    // The organiser never offers fewer than the settings ask for: Windows'
    // Task View starts with one desktop, and a button past the manager's
    // count asks it for more when it is clicked (SwitchToDesktop).
    if (requestedDesktops_ > 0) return requestedDesktops_;
    const int managed = UltraCanvasDesktopShell::GetVirtualDesktopCount();
    return std::max(managed, settings_.virtualDesktops);
}

void UltraDesktopWindow::OnDesktopButton(int index) {
    // Desktop 1 is the wallpaper's: a click on it while on it shows the
    // wallpaper, the way Show desktop does, by minimising what is open there.
    if (index == 0 && UltraCanvasDesktopShell::GetCurrentVirtualDesktop() <= 0) {
        for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
            if (w.skipTaskbar || w.minimized || w.appClass == "UltraDesktop") continue;
            if (w.virtualDesktop > 0) continue;
            if (DesktopSettings::IsToDoBoard(w.appClass, w.title)) continue;   // a board, as the desktop's own
            UltraCanvasDesktopShell::MinimizeWindow(w.id);
        }
        currentDesktop_ = 0;
        RefreshDesktops();
        windowsDirty_.store(true);
        return;
    }
    SwitchToDesktop(index);
}

void UltraDesktopWindow::SwitchToDesktop(int index) {
    if (index < 0) return;
    // The window manager may offer fewer desktops than the organiser shows:
    // ask it for as many first, then switch.
    if (UltraCanvasDesktopShell::GetVirtualDesktopCount() <= index) {
        UltraCanvasDesktopShell::SetVirtualDesktopCount(desktopCount_);
    }
    UltraCanvasDesktopShell::SetCurrentVirtualDesktop(index);
    currentDesktop_ = index;
    RefreshDesktops();
    windowsDirty_.store(true);
}

void UltraDesktopWindow::ApplySettings() {
    SaveSettings();
    // The chosen number of desktops goes to the window manager, which owns
    // them; the organiser is rebuilt with that number now and follows the
    // manager afterwards, should it answer with another.
    if (settings_.virtualDesktops != desktopCount_) {
        UltraCanvasDesktopShell::SetVirtualDesktopCount(settings_.virtualDesktops);
        requestedDesktops_ = settings_.virtualDesktops;
    }
    BuildLayout();
    requestedDesktops_ = 0;
    RefreshDesktops();
    // Beside Explorer, a screen has a window of its own only while it has bars.
    CoverOtherScreens();
}

// ===== NOTIFICATIONS =====

void UltraDesktopWindow::StartNotifications() {
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
    // The desktop is the first to start in an ULTRA OS session, so it usually
    // hosts the UltraMessage broker too - and with it the adapter that serves
    // org.freedesktop.Notifications for every application.
    toasts_ = std::make_unique<UltraCanvasNotificationToastHost>();
    toasts_->SetStyle(ToastStyle());
    // A battery warning's text or its button: the battery panel.
    toasts_->onAction = [this](const NotificationToastContent& content, const std::string&) {
        if (content.notificationId == kBatteryLowToast || content.notificationId == kBatteryCriticalToast) {
            OpenDevicePanel("battery");
        }
    };
    PlaceNotifications();
    if (!toasts_->Connect()) {
        debugOutput << "UltraDesktop: notifications are not shown: " << toasts_->LastError() << std::endl;
    }
#endif
}

void UltraDesktopWindow::PlaceNotifications() {
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
    if (!toasts_) return;
    // Top right of the main screen, clear of its bars. The toasts measure
    // from the whole screen's edges, so the monitors beyond the desktop's
    // are part of the margins.
    int screenW = 0, screenH = 0;
    UltraCanvasDesktopShell::GetScreenSize(screenW, screenH);
    const DesktopScreenInfo& area = main_->area;
    const auto logical = [this](int physical) {
        return main_->window ? main_->window->PhysicalToLogical(physical) : physical;
    };
    const int beyondLeft = logical(std::max(0, area.x));
    const int beyondTop = logical(std::max(0, area.y));
    const int beyondRight = logical(std::max(0, screenW - (area.x + area.width)));
    const int beyondBottom = logical(std::max(0, screenH - (area.y + area.height)));
    const ScreenBars bars = settings_.MainBars();
    const EdgeRoom fixed = RoomOfBars(bars), over = RoomOverWorkArea(bars);
    const EdgeRoom room{fixed.left + over.left, fixed.top + over.top, fixed.right + over.right,
                        fixed.bottom + over.bottom};
    toasts_->SetCorner(NotificationToastCorner::TopRight);
    toasts_->SetScreenMargins(beyondLeft + room.left, beyondTop + room.top, beyondRight + room.right,
                              beyondBottom + room.bottom);
#endif
}

void UltraDesktopWindow::SaveSettings() {
    if (settingsPath_.empty()) return;
    std::string error;
    if (!settings_.Save(settingsPath_, &error)) {
        debugOutput << "UltraDesktop: settings not saved: " << error << std::endl;
    }
    std::error_code ec;
    settingsFileTime_ = std::filesystem::last_write_time(PathFromUtf8(settingsPath_), ec);
}

void UltraDesktopWindow::CheckSettingsFile() {
    if (settingsPath_.empty()) return;
    // Once a second is plenty for a setting the user just changed elsewhere.
    const auto now = std::chrono::steady_clock::now();
    if (now < nextSettingsCheck_) return;
    nextSettingsCheck_ = now + std::chrono::seconds(1);

    std::error_code ec;
    const auto stamp = std::filesystem::last_write_time(PathFromUtf8(settingsPath_), ec);
    if (ec || stamp == settingsFileTime_) return;
    settingsFileTime_ = stamp;

    DesktopSettings written;
    std::string error;
    if (!written.Load(settingsPath_, &error)) {
        debugOutput << "UltraDesktop: changed settings not read: " << error << std::endl;
        return;
    }
    // Only what UOS-Settings edits; the notes and the Stickerboard switch are
    // this process's and the copy in memory is the current one.
    // The Sticker board's card display and hover preview: the board takes
    // them as they are, nothing else needs to be rebuilt.
    if (written.categoryBoard.display != settings_.categoryBoard.display ||
        written.categoryBoard.hoverPreview != settings_.categoryBoard.hoverPreview) {
        settings_.categoryBoard.display = written.categoryBoard.display;
        settings_.categoryBoard.hoverPreview = written.categoryBoard.hoverPreview;
        if (categoryBoard_) categoryBoard_->ApplyDisplaySettings(settings_.categoryBoard);
    }
    // The widgets' settings UOS-Settings edits (Desktop > Widgets): the place,
    // the units, how often, the stocks source and key. The board's cards and
    // whether it is open are this process's.
    {
        WidgetSettings& mine = settings_.widgets;
        const WidgetSettings& theirs = written.widgets;
        if (mine.placeName != theirs.placeName || mine.latitude != theirs.latitude ||
            mine.longitude != theirs.longitude || mine.units != theirs.units ||
            mine.refreshMinutes != theirs.refreshMinutes || mine.stocksSource != theirs.stocksSource ||
            mine.stocksKeyStamp != theirs.stocksKeyStamp) {
            mine.placeName = theirs.placeName;
            mine.latitude = theirs.latitude;
            mine.longitude = theirs.longitude;
            mine.units = theirs.units;
            mine.refreshMinutes = theirs.refreshMinutes;
            mine.stocksSource = theirs.stocksSource;
            mine.stocksKeyStamp = theirs.stocksKeyStamp;
            UpdateWeatherItem();
            if (widgetBoard_) widgetBoard_->Sync();
            if (widgetHub_) widgetHub_->Tick();
        }
    }
    // The weather on the bar: the bars again, with or without it (below).
    const bool weatherOnBarChanged = written.widgets.weatherOnBar != settings_.widgets.weatherOnBar;
    settings_.widgets.weatherOnBar = written.widgets.weatherOnBar;
    const bool changed = weatherOnBarChanged ||
                         written.MainBars() != settings_.MainBars() ||
                         written.screens != settings_.screens ||
                         written.dock != settings_.dock ||
                         written.taskbarShow != settings_.taskbarShow ||
                         written.ramDiscPath != settings_.ramDiscPath ||
                         written.filerProgram != settings_.filerProgram ||
                         written.virtualDesktops != settings_.virtualDesktops ||
                         written.dropFilesOn != settings_.dropFilesOn ||
                         written.hiddenInfoItems != settings_.hiddenInfoItems;
    // The background: shown at once, nothing to rebuild.
    if (written.wallpaper != settings_.wallpaper || written.wallpaperFit != settings_.wallpaperFit ||
        written.liveEarth != settings_.liveEarth || written.liveEarthMinutes != settings_.liveEarthMinutes ||
        written.liveEarthHighResolution != settings_.liveEarthHighResolution) {
        settings_.wallpaper = written.wallpaper;
        settings_.wallpaperFit = written.wallpaperFit;
        settings_.liveEarth = written.liveEarth;
        settings_.liveEarthMinutes = written.liveEarthMinutes;
        settings_.liveEarthHighResolution = written.liveEarthHighResolution;
        ShowWallpaper();
        TickLiveWallpaper();
    }
    // The tool applications on the taskbar: the running list is re-read.
    if (written.toolAppsOnTaskbar != settings_.toolAppsOnTaskbar) {
        settings_.toolAppsOnTaskbar = written.toolAppsOnTaskbar;
        windowsDirty_.store(true);
    }
    TakeAppOrder(written);
    // The tools' order: by use or fixed. The counts are this process's.
    if (written.toolOrder != settings_.toolOrder) {
        settings_.toolOrder = written.toolOrder;
        ArrangeTools();
    }
    // The battery's badge: shown or taken away, nothing to rebuild.
    if (written.batteryPercent != settings_.batteryPercent) SetBatteryPercentShown(written.batteryPercent);
    // The warning levels: judged at once against the level last read (a
    // level raised above it warns now), and the icon's red follows.
    if (written.batteryLowPercent != settings_.batteryLowPercent ||
        written.batteryCriticalPercent != settings_.batteryCriticalPercent) {
        settings_.batteryLowPercent = written.batteryLowPercent;
        settings_.batteryCriticalPercent = written.batteryCriticalPercent;
        if (haveLastActivity_) {
            WatchBattery(lastActivity_);
            ApplyBattery(lastActivity_);
        }
    }
    // The idle times: the next reading of the idle time goes by them.
    settings_.idleDimMinutes = written.idleDimMinutes;
    settings_.idleSuspendBatteryMinutes = written.idleSuspendBatteryMinutes;
    settings_.idleSuspendMainsMinutes = written.idleSuspendMainsMinutes;
    // The Apps window (UOS-Settings > Apps > Apps window): how it shows the
    // groups, when a category is split, how many applications Recent shows
    // and whether the icons stand on a plate. An open window is built again
    // with them; a closed one opens with them. (Until 0.9.0 of the window
    // none of these was taken from the file: the desktop kept its own and
    // wrote them back over the choice with its next save.)
    if (written.appsDisplay != settings_.appsDisplay || written.appsSplitAbove != settings_.appsSplitAbove ||
        written.recentAppsShown != settings_.recentAppsShown || written.appsIconPlate != settings_.appsIconPlate) {
        settings_.appsDisplay = written.appsDisplay;
        settings_.appsSplitAbove = written.appsSplitAbove;
        settings_.recentAppsShown = written.recentAppsShown;
        settings_.appsIconPlate = written.appsIconPlate;
        if (appStarter_) {
            appStarter_->SetOptions(settings_.appsDisplay, static_cast<size_t>(settings_.appsSplitAbove),
                                    static_cast<size_t>(settings_.recentAppsShown), settings_.appsIconPlate);
        }
    }
    // The keyboard shortcuts (UOS-Settings > Desktop > Keyboard shortcuts).
    if (written.shortcuts != settings_.shortcuts) {
        settings_.shortcuts = written.shortcuts;
        ApplyShortcuts();
    }
    // The applications shown again there ("Show removed applications"): an
    // open window lists them at its next opening.
    if (written.hiddenApps != settings_.hiddenApps) settings_.hiddenApps = written.hiddenApps;
    // The cards' style and heading size (the same page).
    if (written.appsCardStyle != settings_.appsCardStyle ||
        written.appsCardHeadingSize != settings_.appsCardHeadingSize) {
        settings_.appsCardStyle = written.appsCardStyle;
        settings_.appsCardHeadingSize = written.appsCardHeadingSize;
        if (appStarter_) appStarter_->SetCardLook(settings_.appsCardStyle, settings_.appsCardHeadingSize);
    }
    if (!changed) return;
    settings_.SetBarsOn(written.MainBars());
    settings_.screens = written.screens;
    settings_.dock = written.dock;
    settings_.taskbarShow = written.taskbarShow;
    settings_.ramDiscPath = written.ramDiscPath;
    settings_.filerProgram = written.filerProgram;
    settings_.virtualDesktops = written.virtualDesktops;
    settings_.dropFilesOn = written.dropFilesOn;
    settings_.hiddenInfoItems = written.hiddenInfoItems;
    // Written back with the notes as they are now, should a note have
    // changed between UOS-Settings reading the file and writing it.
    ApplySettings();
}

// ===== LIVE DATA =====

// ===== THE INFO PANEL ON A SHORT SCREEN =====

bool UltraDesktopWindow::CompactInfoPanel() const {
    return at_->area.height > 0 && at_->area.height < kCompactScreenHeight;
}

int UltraDesktopWindow::InfoButtonSize() const {
    return CompactInfoPanel() ? kInfoButtonCompact : kInfoButton;
}

int UltraDesktopWindow::InfoIconSize() const {
    return CompactInfoPanel() ? kInfoIconCompact : kInfoIcon;
}

// The toolbar's Menu mode takes the items off the end of the bar; this
// makes those the least-used services. It moves the `n` least-used ones to
// the end - in their usual order - where `n` is how many the menu holds,
// and is done once the menu holds exactly them. A bar that no longer
// overflows (a taller screen) keeps the order until the bars are built again.
void UltraDesktopWindow::FitInfoPanel() {
    if (!at_->info) return;
    // The chevron is the toolbar's own button: dress it like the bar's.
    if (auto chevron = at_->info->GetOverflowButton(); chevron && chevron.get() != at_->styledChevron) {
        at_->styledChevron = chevron.get();
        StyleBarButton(chevron);
        chevron->SetElementSize(Size2Df(static_cast<float>(InfoButtonSize()), static_cast<float>(InfoButtonSize())));
        chevron->SetIconSize(InfoIconSize(), InfoIconSize());
        chevron->SetTooltip(Tr("More"));
    }
    const std::vector<std::string> overflow = at_->info->GetOverflowItemIds();
    if (overflow.empty()) return;
    std::set<std::string> wanted;
    for (const char* id : kInfoFoldOrder) {
        if (wanted.size() >= overflow.size()) break;
        if (at_->info->GetItemIndex(id) >= 0) wanted.insert(id);
    }
    if (std::set<std::string>(overflow.begin(), overflow.end()) == wanted || wanted == at_->infoFolded) return;
    at_->infoFolded = wanted;
    const std::vector<std::string> order = at_->info->GetItemOrder();
    const int last = static_cast<int>(order.size()) - 1;
    for (const std::string& id : order) {
        if (wanted.count(id) == 0) continue;
        const int from = at_->info->GetItemIndex(id);
        if (from >= 0 && from != last) at_->info->MoveItem(from, last);
    }
    at_->info->InvalidateLayout();
    at_->info->RequestRedraw();
}

void UltraDesktopWindow::OnTimer() {
    WatchIdle();
    CheckSettingsFile();
    CheckShortcutsHeld();
    CheckDesktopSwitch();
    // Applications used since the pointer went onto their buttons.
    if (runningPending_) ArrangeRunning();
    // A tool that has moved up in the order changes place once the pointer
    // has been off the tools for a moment, never under it.
    if (toolsPending_ && !toolHovered_ &&
        std::chrono::steady_clock::now() - toolLeft_ >= std::chrono::milliseconds(kToolsSettleMs)) {
        ArrangeTools();
    }
    {
        // A monitor plugged in or out: every few seconds is soon enough.
        const auto now = std::chrono::steady_clock::now();
        if (now >= nextScreenCheck_) {
            nextScreenCheck_ = now + std::chrono::seconds(3);
            FollowPrimaryScreen();
            CoverOtherScreens();
        }
    }
    CheckWindowScreens();
    if (windowsDirty_.exchange(false)) {
        RefreshDesktops();
        RefreshWindows();
    }
    if (trayDirty_.exchange(false)) RefreshTray();
    if (countsDirty_.exchange(false)) {
        ForEachScreen([this]() {
            for (auto& [key, group] : at_->runningGroups) UpdateRunningBadge(group);
        });
        UpdatePinnedBadges();
    }
    ForEachScreen([this]() {
        FitRunningButtons();   // also after a resize, or the pins taking more room
        if (at_->showLastUsed) ShowLastUsed();
        FitInfoPanel();
        if (at_->dock) at_->dock->Fit();
        CheckEdgeBar();
        SyncInfoRows();
    });
    if (boardWindow_ && settings_.categoryBoard.visible) PlaceCategoryBoard();
    if (widgetWindow_ && settings_.widgets.boardVisible) PlaceWidgetBoard();
    PlaceToDoBoard();
    if (widgetHub_) widgetHub_->Tick();
    TickLiveWallpaper();
    TickWallpaperPictures();
    if (desktopIcons_ && settings_.dropFilesOn == "desktop" && ++desktopIconTicks_ >= kDesktopIconTicks) {
        desktopIconTicks_ = 0;
        desktopIcons_->Refresh();
    }
    UpdateClock();

    bool apply = false;
    bool applySpeaker = false;
    DesktopDeviceActivity now;
    std::chrono::steady_clock::time_point nowAt;
    {
        std::lock_guard<std::mutex> lock(deviceMutex_);
        if (devicePending_) {
            now = pending_;
            nowAt = pendingAt_;
            devicePending_ = false;
            apply = true;
        }
        if (speakerPending_) {
            speaker_ = pendingSpeaker_;
            haveSpeaker_ = true;
            speakerPending_ = false;
            applySpeaker = true;
        }
    }
    if (apply) {
        WatchBattery(now);   // also with no info bar to show it on
        // The time that really passed: a reading takes a while of its own
        // on top of the wait between two.
        ApplyDeviceActivity(now, lastActivity_, haveLastActivity_,
                            std::chrono::duration<double>(nowAt - lastActivityAt_).count());
        lastActivity_ = now;
        lastActivityAt_ = nowAt;
        haveLastActivity_ = true;
        applySpeaker = true;
    }
    if (applySpeaker) ApplySpeaker();

    if (++ticksSinceNotices_ >= kNoticeTicks) {
        ticksSinceNotices_ = 0;
        ApplyNotices();
    }
    // As the session's shell on Windows, minimized windows stay out of
    // sight - not parked as title bars along the bottom of the screen.
    if (++ticksSinceMinimized_ >= kMinimizedTicks) {
        ticksSinceMinimized_ = 0;
        UltraCanvasDesktopShell::KeepMinimizedWindowsHidden();
    }

    if (screenshotBadgeTicks_ > 0 && --screenshotBadgeTicks_ == 0) {
        ForEachScreen([this]() {
            if (at_->organiser) at_->organiser->ClearItemBadge("screenshot");
        });
    }

    CheckClipboardHistory();
}

void UltraDesktopWindow::RefreshDesktops() {
    // The window manager added or removed a desktop (a keyboard shortcut,
    // another pager, its own settings): the organiser follows it.
    if (std::clamp(DesiredDesktopCount(), 1, 9) != desktopCount_ && main_->window) {
        BuildLayout();
    }
    const int current = UltraCanvasDesktopShell::GetCurrentVirtualDesktop();
    if (current >= 0) currentDesktop_ = current;
    ForEachScreen([this]() { RefreshDesktopsHere(); });
}

void UltraDesktopWindow::RefreshDesktopsHere() {
    if (!at_->desktopBar) return;
    for (int i = 0; i < desktopCount_; ++i) {
        auto button = std::dynamic_pointer_cast<UltraCanvasButton>(
                at_->desktopBar->GetWidget("desktop" + std::to_string(i + 1)));
        if (button) button->SetPressed(i == currentDesktop_);
    }
}

void UltraDesktopWindow::RefreshWindows() {
    const std::vector<DesktopWindowInfo> windows = UltraCanvasDesktopShell::ListWindows();
    FollowToDoBoard(windows);

    // The windows the bar shows, by application, in ListWindows' order.
    std::vector<std::string> order;
    WindowsByApplication wanted;
    std::vector<RunningWindow> filer;
    const bool filerPinned = FilerIsUltraFiler();
    runningTitles_.clear();
    frontWindows_.clear();
    for (const DesktopWindowInfo& w : windows) {
        // Where a paste from the clipboard panel goes when it is opened from
        // the bar: clicking the bar does not change it.
        if (w.active && w.appClass != "UltraDesktop") {
            lastPasteWindow_ = w.id;
            // Alt+Tab's order: the window with the focus goes first.
            if (recentWindows_.empty() || recentWindows_.front() != w.id) {
                recentWindows_.erase(std::remove(recentWindows_.begin(), recentWindows_.end(), w.id),
                                     recentWindows_.end());
                recentWindows_.insert(recentWindows_.begin(), w.id);
            }
        }
        // What may reach into the place of the dock or of a taskbar that hides (CheckEdgeBar)
        if (!w.minimized && !w.skipTaskbar && w.appClass != "UltraDesktop" &&
            (currentDesktop_ < 0 || w.virtualDesktop < 0 || w.virtualDesktop == currentDesktop_)) {
            frontWindows_.push_back({w.id, w.active, w.maximized});
        }
        if (w.skipTaskbar) continue;
        if (w.appClass == "UltraDesktop") continue;   // ourselves, whatever the manager says
        if (DesktopSettings::IsToDoBoard(w.appClass, w.title)) continue;   // its toggle on the tool group shows it
        // UltraClipboard, UltraSnip and UltraToDo have their buttons on the
        // tool group; the taskbar lists them only when asked to.
        if (!settings_.toolAppsOnTaskbar && DesktopSettings::IsToolApplication(w.appClass)) continue;
        if (currentDesktop_ >= 0 && w.virtualDesktop >= 0 && w.virtualDesktop != currentDesktop_) continue;
        runningTitles_[w.id] = w.title;
        // UltraFiler's windows are on its pinned button, not here.
        if (filerPinned && IsUltraFilerWindow(w)) {
            filer.push_back({w.id, w.title, w.iconFile, w.active, w.minimized});
            continue;
        }
        const std::string key = RunningGroupKey(w);
        auto& members = wanted[key];
        if (members.empty()) order.push_back(key);
        members.push_back(&w);
    }
    filerWindows_ = std::move(filer);
    UpdateFilerButton();
    // Windows that are gone leave the order of use.
    recentWindows_.erase(std::remove_if(recentWindows_.begin(), recentWindows_.end(),
                                        [&windows](uint64_t id) {
                                            return std::none_of(windows.begin(), windows.end(),
                                                                [id](const DesktopWindowInfo& w) { return w.id == id; });
                                        }),
                         recentWindows_.end());
    // The bars' own order: the applications that are gone leave it, new ones
    // join at its end.
    runningOrder_.erase(std::remove_if(runningOrder_.begin(), runningOrder_.end(),
                                       [&wanted](const std::string& key) { return wanted.count(key) == 0; }),
                        runningOrder_.end());
    for (const std::string& key : order) {
        if (std::find(runningOrder_.begin(), runningOrder_.end(), key) == runningOrder_.end())
            runningOrder_.push_back(key);
    }
    if (!hoveredGroup_.empty() && wanted.count(hoveredGroup_) == 0) hoveredGroup_.clear();

    const std::map<uint64_t, size_t> before = std::move(windowScreens_);
    windowScreens_.clear();
    const std::vector<TaskbarScreen> screens = TaskbarScreens();
    if (screens.empty()) {
        ForEachScreen([this, &wanted]() { ShowRunning(wanted); });
    } else {
        // Each taskbar with the windows on its own screen; an application
        // with windows on two screens has a button on both. A window whose
        // place nobody tells (every one of them on Wayland) is on all the
        // taskbars; one that is just closing stays where it was.
        std::vector<WindowsByApplication> onScreen(screens.size());
        for (const auto& [key, members] : wanted) {
            for (const DesktopWindowInfo* w : members) {
                int x = 0, y = 0, width = 0, height = 0;
                size_t screen = 0;
                if (UltraCanvasDesktopShell::GetWindowBounds(w->id, x, y, width, height)) {
                    screen = TaskbarOfWindow(x, y, width, height, screens);
                } else if (const auto was = before.find(w->id); was != before.end() && was->second < screens.size()) {
                    screen = was->second;
                } else {
                    for (WindowsByApplication& shown : onScreen) shown[key].push_back(w);
                    continue;
                }
                windowScreens_[w->id] = screen;
                onScreen[screen][key].push_back(w);
            }
        }
        size_t next = 0;
        ForEachScreen([this, &onScreen, &next]() {
            if (next < onScreen.size()) ShowRunning(onScreen[next]);
            ++next;
        });
    }
    // By last use, or - an application that came to this screen from another
    // has joined at the end - as it was dragged.
    ArrangeRunning();
    // A program that came or went changes which button carries its number.
    UpdatePinnedBadges();
}

std::vector<TaskbarScreen> UltraDesktopWindow::TaskbarScreens() const {
    std::vector<TaskbarScreen> screens;
    if (settings_.appsShown != "screen") return screens;
    // As ForEachScreen goes through them.
    const auto add = [&screens](const DeskScreen& screen) {
        if (!screen.window) return;
        screens.push_back({screen.area.x, screen.area.y, screen.area.width, screen.area.height,
                           screen.running != nullptr});
    };
    add(*main_);
    for (const auto& screen : others_) add(*screen);
    const auto bars = std::count_if(screens.begin(), screens.end(), [](const TaskbarScreen& s) { return s.taskbar; });
    if (bars < 2) screens.clear();
    return screens;
}

void UltraDesktopWindow::CheckWindowScreens() {
    if (windowScreens_.empty()) return;
    const auto now = std::chrono::steady_clock::now();
    if (now < nextWindowCheck_) return;
    nextWindowCheck_ = now + std::chrono::milliseconds(kWindowCheckMs);
    const std::vector<TaskbarScreen> screens = TaskbarScreens();
    for (const auto& [id, screen] : windowScreens_) {
        int x = 0, y = 0, width = 0, height = 0;
        if (!UltraCanvasDesktopShell::GetWindowBounds(id, x, y, width, height)) continue;
        if (!screens.empty() && TaskbarOfWindow(x, y, width, height, screens) == screen) continue;
        windowsDirty_.store(true);
        return;
    }
}

// The windows by application, on the taskbar of the screen in use.
void UltraDesktopWindow::ShowRunning(const WindowsByApplication& wanted) {
    if (!at_->running) return;
    // Applications whose last window went leave the bar.
    for (auto it = at_->runningGroups.begin(); it != at_->runningGroups.end();) {
        if (wanted.count(it->first) == 0) {
            // Gone, or gone to another screen: the pointer is on it no more.
            if (previews_ && previews_->IsOpenFor(it->first) && previewScreen_.lock() == at_) HidePreviews();
            if (hoveredGroup_ == it->first) hoveredGroup_.clear();
            at_->running->RemoveItem(it->second.itemId);
            it = at_->runningGroups.erase(it);
        } else {
            ++it;
        }
    }

    // New applications join at the end; the others keep their place and
    // only update. (ArrangeRunning orders them by use.)
    for (const std::string& key : runningOrder_) {
        const auto found = wanted.find(key);
        if (found == wanted.end()) continue;   // on another screen's taskbar
        const std::vector<const DesktopWindowInfo*>& members = found->second;
        const DesktopWindowInfo& first = *members.front();
        auto existing = at_->runningGroups.find(key);
        const bool added = existing == at_->runningGroups.end();
        RunningGroup& group = at_->runningGroups[key];
        std::vector<RunningWindow> now;
        bool active = false;
        for (const DesktopWindowInfo* w : members) {
            now.push_back({w->id, w->title, w->iconFile, w->active, w->minimized});
            if (w->active && !w->minimized) active = true;
        }
        std::string iconFile;
        for (const DesktopWindowInfo* w : members) {
            if (!w->iconFile.empty()) {
                iconFile = w->iconFile;
                break;
            }
        }
        std::shared_ptr<UltraCanvasButton> button;
        if (added) {
            group.itemId = kRunningPrefix + std::to_string(++nextRunningItem_);
            group.name = !first.appClass.empty() ? first.appClass : first.title;
            if (!group.name.empty()) {
                group.letter = group.name.substr(0, 1);
                std::transform(group.letter.begin(), group.letter.end(), group.letter.begin(),
                               [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            }
            button = AddBarToggle(at_->running, group.itemId, first.title, iconFile,
                                  iconFile.empty() ? group.letter : std::string(),
                                  [this, key](bool on) { OnRunningToggled(key, on); });
            // On the release, as Windows' own taskbar does: the window it
            // brings up comes after the click is over, and a drag to put the
            // button elsewhere switches nothing.
            button->SetToggleOnRelease(true);
            // The application's own icon in its own colours, as the pins
            // and the tray show it; only the bar's glyphs and the letter
            // fallback are tinted through the mask.
            button->SetUseIconAsMask(iconFile.empty());
            button->onContextMenu = [this, key](int x, int y) {
                HidePreviews();
                auto it = at_->runningGroups.find(key);
                if (it == at_->runningGroups.end()) return;
                if (it->second.windows.size() == 1) ShowWindowMenu(it->second.windows.front().id, x, y);
                else ShowGroupMenu(key, x, y);
            };
            button->onHoverEnter = [this, key]() { HoverRunning(key); };
            button->onHoverLeave = [this, key]() { UnhoverRunning(key); };
            group.iconFile = iconFile;
            if (PanelLayout()) {
                StyleRowButton(button, static_cast<float>(kPanelRowWidth));
            } else if (DockLayout()) {
                const DockMeasures size = settings_.dock.Measures();
                button->SetElementSize(Size2Df(static_cast<float>(size.button), static_cast<float>(size.button)));
                button->SetIconSize(size.icon, size.icon);
                if (settings_.dock.names) button->SetAccessibleName(ApplicationName(first));
            }
        } else {
            button = std::dynamic_pointer_cast<UltraCanvasButton>(at_->running->GetWidget(group.itemId));
            // An icon that is found after the button was made (a Store
            // application's, resolved a moment later) replaces the letter,
            // and the letter comes back if it goes.
            if (button && iconFile != group.iconFile) {
                group.iconFile = iconFile;
                button->SetIcon(iconFile);
                if (!PanelLayout()) button->SetText(iconFile.empty() ? group.letter : std::string());
                button->SetUseIconAsMask(iconFile.empty());
            }
        }

        // The windows keep the order they came in, not the stacking order,
        // so the pictures do not change places each time one is raised.
        if (!added) {
            std::map<uint64_t, size_t> before;
            for (size_t i = 0; i < group.windows.size(); ++i) before[group.windows[i].id] = i;
            std::stable_sort(now.begin(), now.end(), [&before](const RunningWindow& a, const RunningWindow& b) {
                const auto ia = before.find(a.id);
                const auto ib = before.find(b.id);
                const size_t pa = ia == before.end() ? SIZE_MAX : ia->second;
                const size_t pb = ib == before.end() ? SIZE_MAX : ib->second;
                return pa < pb;
            });
        }
        // An open strip of pictures whose windows changed is out of date.
        if (previews_ && previews_->IsOpenFor(key) && previewScreen_.lock() == at_) {
            std::vector<uint64_t> ids;
            for (const RunningWindow& w : now) ids.push_back(w.id);
            if (ids != previews_->WindowIds()) HidePreviews();
        }
        group.windows = std::move(now);
        group.active = active;
        if (!button) continue;

        const int count = static_cast<int>(group.windows.size());
        // Several windows: the pictures say which; a tooltip would only sit
        // under them.
        // And not on a dock that says the names itself.
        const bool named = DockLayout() && settings_.dock.names;
        const std::string tooltip = count == 1 && !named ? (first.title.empty() ? group.name : first.title)
                                                         : std::string();
        if (added || button->GetTooltip() != tooltip) button->SetTooltip(tooltip);
        group.identity = first;
        UpdateRunningBadge(group);
        // A row of the panel says which window: its title, or the
        // application's name for several.
        if (PanelLayout()) {
            const std::string words = ShortenWords(
                    count == 1 && !first.title.empty() ? first.title : group.name, kPanelTitleBytes);
            if (button->GetText() != words) button->SetText(words);
        }
        button->SetPressed(active);
    }
    if (at_->dock) at_->dock->Fit();
    FitRunningButtons();
    at_->running->InvalidateLayout();
    at_->running->RequestRedraw();
}

// ===== THE RUNNING APPLICATIONS' ORDER =====

bool UltraDesktopWindow::RunningInUse() const {
    return !hoveredGroup_.empty() || (previews_ && previews_->IsOpen()) ||
           std::chrono::steady_clock::now() - runningLeft_ < std::chrono::milliseconds(kRunningSettleMs);
}

void UltraDesktopWindow::ArrangeRunning() {
    runningPending_ = settings_.appOrder == "automatic" && RunningInUse();
    if (runningPending_) return;
    ForEachScreen([this]() { ArrangeRunningHere(); });
}

void UltraDesktopWindow::ArrangeRunningHere() {
    if (!at_->running) return;
    std::vector<std::string> keys = runningOrder_;
    if (settings_.appOrder == "automatic") {
        std::vector<RunningApp> apps;
        for (const std::string& key : runningOrder_) {
            const auto group = at_->runningGroups.find(key);
            if (group == at_->runningGroups.end()) continue;
            RunningApp app;
            app.key = key;
            for (const RunningWindow& w : group->second.windows) app.windows.push_back(w.id);
            apps.push_back(std::move(app));
        }
        const bool vertical = at_->running->GetOrientation() == ToolbarOrientation::Vertical;
        keys = OrderByLastUse(apps, recentWindows_, settings_.LastUsedFirst(vertical));
    }
    arrangingRunning_ = true;
    int to = 0;
    bool moved = false;
    for (const std::string& key : keys) {
        const auto group = at_->runningGroups.find(key);
        const int from = group == at_->runningGroups.end() ? -1 : at_->running->GetItemIndex(group->second.itemId);
        if (from < 0) continue;
        if (from != to) moved = at_->running->MoveItem(from, to) || moved;
        ++to;
    }
    arrangingRunning_ = false;
    if (moved && settings_.appOrder == "automatic") at_->showLastUsed = true;
}

// On the timer after the move, when the bar has been laid out with it.
void UltraDesktopWindow::ShowLastUsed() {
    at_->showLastUsed = false;
    if (!at_->running) return;
    const bool vertical = at_->running->GetOrientation() == ToolbarOrientation::Vertical;
    const int to = settings_.LastUsedFirst(vertical) ? 0 : std::numeric_limits<int>::max() / 2;   // the far end
    if (vertical) at_->running->ScrollToVertical(to);
    else at_->running->ScrollToHorizontal(to);
}

void UltraDesktopWindow::NoteRunningDragged() {
    if (arrangingRunning_) return;
    KeepShownOrder();
    ArrangeRunning();
}

void UltraDesktopWindow::KeepShownOrder() {
    if (!at_->running) return;
    std::map<std::string, std::string> keyOf;
    for (const auto& [key, group] : at_->runningGroups) keyOf[group.itemId] = key;
    std::vector<std::string> shown;
    for (const std::string& itemId : at_->running->GetItemOrder()) {
        const auto key = keyOf.find(itemId);
        if (key != keyOf.end()) shown.push_back(key->second);
    }
    runningOrder_ = MergeShownOrder(std::move(runningOrder_), shown);
}

void UltraDesktopWindow::TakeAppOrder(const DesktopSettings& written) {
    if (written.appsShown != settings_.appsShown) {
        settings_.appsShown = written.appsShown;
        windowsDirty_.store(true);   // the buttons, at this round of the timer
    }
    if (written.appOrder == settings_.appOrder && written.appOrderVertical == settings_.appOrderVertical &&
        written.appOrderHorizontal == settings_.appOrderHorizontal) {
        return;
    }
    const bool manual = written.appOrder == "manual";
    if (manual && settings_.appOrder != "manual") {
        // From here on the person's own: it starts as the bars show it now.
        // Every bar shows the same applications: the main one's order. Each
        // its own: every bar's.
        if (windowScreens_.empty()) {
            const ScreenScope here(*this, main_);
            KeepShownOrder();
        } else {
            ForEachScreen([this]() { KeepShownOrder(); });
        }
    }
    settings_.appOrder = written.appOrder;
    settings_.appOrderVertical = written.appOrderVertical;
    settings_.appOrderHorizontal = written.appOrderHorizontal;
    ForEachScreen([this, manual]() {
        if (at_->running) at_->running->EnableItemReordering(manual);
    });
    ArrangeRunning();
}

void UltraDesktopWindow::FitRunningButtons() {
    // The panel's rows keep their size and scroll; the dock's buttons keep
    // theirs, UltraDesktopDock::Fit giving the band what the screen has.
    if (!at_->running || PanelLayout() || DockLayout()) return;
    const bool vertical = at_->running->GetOrientation() == ToolbarOrientation::Vertical;
    // The group's own length does not follow its items (it grows into what
    // the bar leaves over and scrolls past that), so there is no see-saw
    // between the two densities. MakeGroup's padding: 6 at each end of a
    // vertical group, 4 of a horizontal one.
    const float room = (vertical ? at_->running->GetHeight() : at_->running->GetWidth()) - (vertical ? 12.0f : 8.0f);
    if (room <= 0) return;   // not laid out yet
    const std::vector<std::shared_ptr<UltraCanvasUIElement>> items = at_->running->GetItems();
    const float count = static_cast<float>(items.size());
    const auto length = [count](float box, float gap) {
        return count > 0 ? count * box + (count - 1) * gap : 0.0f;
    };
    // Normal when everything fits; closer together when that is enough;
    // otherwise also the smaller highlight (and the group scrolls when even
    // that is too long).
    int density = 0;
    if (length(kBarButton, kBarSpacing) > room)
        density = length(kBarButton, kRunningSpacingTight) > room ? 2 : 1;
    const int box = density == 2 ? kRunningButtonTight : kBarButton;
    bool changed = false;
    if (density != at_->runningDensity) {
        at_->runningDensity = density;
        ToolbarAppearance look = at_->running->GetAppearance();
        look.itemSpacing = density == 0 ? kBarSpacing : kRunningSpacingTight;
        at_->running->SetAppearance(look);
        changed = true;
    }
    // Every button, not only on a change: one just added comes at the
    // normal size (StyleBarButton).
    for (const auto& item : items) {
        auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item);
        if (!button) continue;
        const Size2Df size = button->GetOriginalSize();   // as set, not as last laid out
        if (static_cast<int>(size.width) == box && static_cast<int>(size.height) == box) continue;
        button->SetElementSize(Size2Df(static_cast<float>(box), static_cast<float>(box)));
        changed = true;
    }
    if (!changed) return;
    at_->running->InvalidateLayout();
    at_->running->RequestRedraw();
}

void UltraDesktopWindow::OnRunningToggled(const std::string& key, bool on) {
    auto it = at_->runningGroups.find(key);
    if (it == at_->runningGroups.end()) return;
    const RunningGroup& group = it->second;
    if (group.windows.size() == 1) {
        HidePreviews();
        const uint64_t id = group.windows.front().id;
        if (on) UltraCanvasDesktopShell::ActivateWindow(id);
        else UltraCanvasDesktopShell::MinimizeWindow(id);
        return;
    }
    // Several windows: the click does not pick one, the pictures do. The
    // button keeps showing whether one of them has the focus.
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(at_->running->GetWidget(group.itemId))) {
        button->SetPressed(group.active);
    }
    if (previews_ && previews_->IsOpenFor(key)) {
        HidePreviews();
    } else {
        StopPreviewTimers();
        ShowPreviews(key);
    }
}

void UltraDesktopWindow::HoverRunning(const std::string& key) {
    hoveredGroup_ = key;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    if (previewCloseTimer_) {
        app->StopTimer(previewCloseTimer_);
        previewCloseTimer_ = 0;
    }
    // The pictures beside another screen's bar are not this button's.
    if (previews_ && previews_->IsOpen() && previewScreen_.lock() != at_) HidePreviews();
    auto it = at_->runningGroups.find(key);
    const bool several = it != at_->runningGroups.end() && it->second.windows.size() > 1;
    if (previews_ && previews_->IsOpen()) {
        // Along the bar from one application to the next: the pictures
        // follow at once.
        if (previews_->IsOpenFor(key)) return;
        if (several) ShowPreviews(key);
        else HidePreviews();
        return;
    }
    if (!several) return;
    if (previewOpenTimer_) app->StopTimer(previewOpenTimer_);
    previewOpenTimer_ = app->StartTimer(kPreviewOpenMs, false, [this, key, screen = std::weak_ptr<DeskScreen>(at_)](TimerId) {
        previewOpenTimer_ = 0;
        const ScreenScope here(*this, ScreenOf(screen));
        if (hoveredGroup_ == key) ShowPreviews(key);
    });
}

void UltraDesktopWindow::UnhoverRunning(const std::string& key) {
    if (hoveredGroup_ == key) hoveredGroup_.clear();
    runningLeft_ = std::chrono::steady_clock::now();
    auto* app = UltraCanvasApplication::GetInstance();
    if (app && previewOpenTimer_) {
        app->StopTimer(previewOpenTimer_);
        previewOpenTimer_ = 0;
    }
    if (previews_ && previews_->IsOpen()) SchedulePreviewsClose();
}

void UltraDesktopWindow::SchedulePreviewsClose() {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    if (previewCloseTimer_) app->StopTimer(previewCloseTimer_);
    previewCloseTimer_ = app->StartTimer(kPreviewCloseMs, false, [this](TimerId) {
        previewCloseTimer_ = 0;
        // Back on the button in the meantime: it stays.
        if (previews_ && !hoveredGroup_.empty() && previews_->IsOpenFor(hoveredGroup_)) return;
        HidePreviews();
    });
}

void UltraDesktopWindow::StopPreviewTimers() {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    if (previewOpenTimer_) app->StopTimer(previewOpenTimer_);
    if (previewCloseTimer_) app->StopTimer(previewCloseTimer_);
    previewOpenTimer_ = 0;
    previewCloseTimer_ = 0;
}

void UltraDesktopWindow::HidePreviews() {
    StopPreviewTimers();
    if (previews_) previews_->Close();
}

void UltraDesktopWindow::ShowPreviews(const std::string& key) {
    if (!at_->window || !at_->running) return;
    auto it = at_->runningGroups.find(key);
    if (it == at_->runningGroups.end()) return;
    const RunningGroup& group = it->second;
    auto button = at_->running->GetWidget(group.itemId);
    if (!button) return;
    if (!previews_) {
        previews_ = std::make_shared<UltraDesktopWindowPreviews>();
        previews_->onChoose = [](uint64_t id) { UltraCanvasDesktopShell::ActivateWindow(id); };
        previews_->onCloseWindow = [this](uint64_t id) {
            UltraCanvasDesktopShell::CloseWindow(id);
            windowsDirty_.store(true);
        };
        previews_->onPointerInside = [this]() {
            auto* app = UltraCanvasApplication::GetInstance();
            if (app && previewCloseTimer_) {
                app->StopTimer(previewCloseTimer_);
                previewCloseTimer_ = 0;
            }
        };
        previews_->onPointerOutside = [this]() { SchedulePreviewsClose(); };
    }
    std::vector<WindowPreviewItem> items;
    for (const RunningWindow& w : group.windows) {
        WindowPreviewItem item;
        item.id = w.id;
        item.title = w.title;
        item.iconFile = w.iconFile;
        item.letter = group.letter;
        item.active = w.active;
        item.minimized = w.minimized;
        items.push_back(std::move(item));
    }
    // Beside the bar's button, on the side away from the screen's edge.
    const Rect2Df bounds = button->GetBoundsInWindow();
    const int left = ScreenX(bounds.x);
    const int top = ScreenY(bounds.y);
    const int right = ScreenX(bounds.x + bounds.width);
    const int bottom = ScreenY(bounds.y + bounds.height);
    PreviewSide side = PreviewSide::Up;   // the dock's
    if (!DockLayout()) {
        switch (at_->bars.taskbarEdge) {
            case TaskbarEdge::Right:  side = PreviewSide::Left; break;
            case TaskbarEdge::Top:    side = PanelLayout() ? PreviewSide::Right : PreviewSide::Down; break;
            case TaskbarEdge::Bottom: side = PanelLayout() ? PreviewSide::Right : PreviewSide::Up; break;
            case TaskbarEdge::Left:
            default:                  side = PreviewSide::Right; break;
        }
    }
    previewScreen_ = at_;
    const float scale = at_->window->LogicalToPhysical(1000) / 1000.0f;
    previews_->Show(key, items, left, top, right - left, bottom - top, side, at_->area.x, at_->area.y, at_->area.width,
                    at_->area.height, scale);
}

void UltraDesktopWindow::ShowGroupMenu(const std::string& key, int windowX, int windowY) {
    if (!at_->window) return;
    auto it = at_->runningGroups.find(key);
    if (it == at_->runningGroups.end()) return;
    const RunningGroup& group = it->second;
    std::vector<uint64_t> ids;
    for (const RunningWindow& w : group.windows) ids.push_back(w.id);
    popupMenu_ = std::make_shared<UltraCanvasMenu>("GroupMenu", 0, 0, 260, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    if (!group.name.empty()) popupMenu_->AddItem(MenuItemData::Header(Shorten(group.name, 40)));
    for (const RunningWindow& w : group.windows) {
        const uint64_t id = w.id;
        const std::string title = w.title.empty() ? group.name : w.title;
        popupMenu_->AddItem(MenuItemData::Action(Shorten(title, 40),
                                                 [id]() { UltraCanvasDesktopShell::ActivateWindow(id); }));
    }
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Minimize all"), [ids]() {
        for (const uint64_t id : ids) UltraCanvasDesktopShell::MinimizeWindow(id);
    }));
    // Its application, when one is installed under its class: pinned from here.
    for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
        if (w.id != ids.front()) continue;
        if (const UCDesktopEntry* entry = UltraCanvasDesktopShell::MatchApplication(w, Applications())) {
            const UCDesktopEntry application = *entry;
            const bool pinned = IsPinned(application);
            popupMenu_->AddItem(MenuItemData::Action(pinned ? Tr("Unpin from taskbar") : Tr("Pin to taskbar"),
                                                     [this, application, pinned]() { SetPinned(application, !pinned); }));
        }
        break;
    }
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(TrF("Close all {0} windows", ids.size()), [this, ids]() {
        for (const uint64_t id : ids) UltraCanvasDesktopShell::CloseWindow(id);
        windowsDirty_.store(true);
    }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

void UltraDesktopWindow::UpdateBatteryIcon(const DesktopDeviceActivity& now) {
    auto button = at_->info ? std::dynamic_pointer_cast<UltraCanvasButton>(InfoWidget("battery")) : nullptr;
    if (!button) return;
    const bool known = now.batteryPresent && now.batteryPercent >= 0;
    const int percent = known ? std::clamp(now.batteryPercent, 0, 100) : 0;
    // As fine as the screen allows: one pixel of fill per 10 % at the usual
    // 20 px icon (10 pixels), per 12.5 % at the 18 px of a short screen.
    // Rounded down, so the fill is complete only at 100 %; a battery with
    // any charge left shows at least one pixel.
    const int size = InfoIconSize();
    const int fillPixels = std::max(1, size - 10);
    int pixels = known ? percent * fillPixels / 100 : 0;
    if (known && percent > 0) pixels = std::max(pixels, 1);
    const bool full = known && percent >= 100;
    const bool charging = known && now.batteryCharging && !full;
    const bool low = known && !charging && percent <= BatteryLowLevel();
    // The fill, the state, the colours and the button: a bar built again
    // (another theme, edge or screen) has a new button to dress.
    const std::string ink = HexOf(Bars().ink);
    std::ostringstream key;
    key << static_cast<const void*>(button.get()) << ':' << known << ':' << size << ':' << pixels
        << ':' << charging << ':' << low << ':' << full << ':' << ink;
    if (key.str() == at_->batteryIconKey) return;
    at_->batteryIconKey = key.str();
    if (!known) {
        // No battery, or its level unread: the bar's own glyph, as before.
        button->SetIcon(IconPath("battery.svg"));
        button->SetIconMaskColor(Color(0, 0, 0, 0));
        return;
    }
    // Full: the outline in the bar's ink, green inside. Charging: green,
    // with the bolt in the ink over it. Low: red. Otherwise the bar's ink.
    const std::string green = HexOf(kMarkerSaved);
    const std::string red = HexOf(kMarkerOn);
    const std::string svg = full     ? BatteryIconSvg(size, pixels, ink, green)
                          : charging ? BatteryIconSvg(size, pixels, green, green, ink)
                          : low      ? BatteryIconSvg(size, pixels, red, red)
                                     : BatteryIconSvg(size, pixels, ink, ink);
    auto image = UCImage::LoadFromMemory(reinterpret_cast<const uint8_t*>(svg.data()), svg.size());
    if (image && image->GetWidth() > 0) {
        button->SetIcon(image);
        button->SetUseIconAsMask(false);
    } else {
        button->SetIcon(IconPath("battery.svg"));
        button->SetIconMaskColor(Color(0, 0, 0, 0));
    }
}

int UltraDesktopWindow::BatteryLowLevel() const {
    return settings_.batteryLowPercent > 0 ? settings_.batteryLowPercent : kBatteryLowDefault;
}

void UltraDesktopWindow::WatchBattery(const DesktopDeviceActivity& now) {
    const BatteryWarning before = batteryWatch_.Raised();
    const BatteryWarning warning =
            batteryWatch_.Update(now.batteryPresent, now.batteryPercent, now.batteryCharging,
                                 settings_.batteryLowPercent, settings_.batteryCriticalPercent);
    if (warning != BatteryWarning::NoWarning) {
        ShowBatteryWarning(warning, now);
    } else if (batteryWatch_.Raised() < before) {
        // Charging, or clearly above the level again: no longer true.
        HideBatteryWarnings();
    }
}

void UltraDesktopWindow::ShowBatteryWarning(BatteryWarning warning, const DesktopDeviceActivity& now) {
    const bool critical = warning == BatteryWarning::Critical;
    const int percent = now.batteryPercent;
    const std::string summary = critical ? TrF("Battery almost empty: {0}%", percent) : TrF("Battery low: {0}%", percent);
    // How long it still lasts, where the system says, then what to do.
    const std::string time = BatteryTime(now);
    const std::string advice = time.empty() ? BatteryAdvice(warning) : time + " " + BatteryAdvice(warning);
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
    if (toasts_) {
        HideBatteryWarnings();   // the second warning takes the first one's place
        UltraMessage::SystemNotification notification;
        notification.appId = "org.ultraos.ultradesktop.battery";
        notification.appName = Tr("Battery");
        // A warning: the first one's stripe is amber, the second one's -
        // critical - red.
        notification.category = "device.warning";
        notification.summary = summary;
        notification.body = advice;
        notification.icon = IconPath(critical ? "battery-critical.svg" : "battery-low.svg");
        notification.urgency = critical ? "critical" : "normal";
        notification.actions = {{"default", ""}, {kBatteryDetailsAction, Tr("Battery details...")}};
        UltraMsgMessage message;
        message.envelope.id = critical ? kBatteryCriticalToast : kBatteryLowToast;
        message.envelope.topic = UltraMsgTopics::SystemNotification;
        message.envelope.from.appId = notification.appId;
        message.body = UltraMessage::MakeSystemNotification(notification);
        if (toasts_->Ingest(message)) {
            // Neither goes by itself: a warning that left after a few
            // seconds was missed by whoever was not looking. Until it is
            // closed, or the battery charges (HideBatteryWarnings).
            toasts_->Keep(message.envelope.id);
            return;
        }
    }
#endif
    // No toasts in this build, or none shown: a dialog says it.
    UltraCanvasAlert::Warning(summary + "\n\n" + advice, Tr("Battery"), nullptr, at_->window.get());
}

void UltraDesktopWindow::HideBatteryWarnings() {
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
    if (!toasts_) return;
    toasts_->Withdraw(kBatteryLowToast);
    toasts_->Withdraw(kBatteryCriticalToast);
#endif
}

// ===== WHILE NOBODY IS AT THE COMPUTER =====

void UltraDesktopWindow::StartIdleWatch() {
    std::string manager;
    if (UltraCanvasSystemPower::HasSystemPowerManager(&manager)) {
        debugOutput << "UltraDesktop: " << manager << " dims the screen and suspends on idle here" << std::endl;
        return;
    }
    if (UltraCanvasSystemPower::GetIdleSeconds() < 0) {
        debugOutput << "UltraDesktop: the idle time is not reported here: no dimming, no suspend on idle" << std::endl;
        return;
    }
    managesPower_ = true;
    // Browsers and players ask org.freedesktop.ScreenSaver for the screen
    // to stay on; with no desktop environment nobody else answers there.
    std::string error;
    if (!UltraCanvasSystemPower::ServeIdleInhibition(&error)) {
        debugOutput << "UltraDesktop: org.freedesktop.ScreenSaver is not served: " << error << std::endl;
    }
}

void UltraDesktopWindow::WatchIdle() {
    if (!managesPower_) return;
    if (!idleWatch_.Dimmed() && ++idleTicks_ < kIdleTicks) return;
    idleTicks_ = 0;
    const int idle = UltraCanvasSystemPower::GetIdleSeconds();
    const int dim = settings_.idleDimMinutes;
    const int battery = settings_.idleSuspendBatteryMinutes;
    const int mains = settings_.idleSuspendMainsMinutes;
    // Nothing happens in the first minute, so nothing needs reading in it.
    if (idle >= 60) {
        const auto now = std::chrono::steady_clock::now();
        if (now - idleFactsAt_ >= kIdleFactsEvery) {
            idleFactsAt_ = now;
            idleOnBattery_ = UltraCanvasSystemPower::IsOnBattery();
            // A call on the system bus: only when its answer decides something.
            idleInhibited_ = idleWatch_.AboutToAct(idle, idleOnBattery_, dim, battery, mains) &&
                             UltraCanvasSystemPower::IsIdleInhibited();
        }
    } else {
        idleInhibited_ = false;
        idleFactsAt_ = {};
    }
    switch (idleWatch_.Update(idle, idleOnBattery_, idleInhibited_, dim, battery, mains)) {
        case IdleAction::Dim:
            DimScreen();
            break;
        case IdleAction::Restore:
            RestoreScreen();
            break;
        case IdleAction::Suspend: {
            std::string error;
            if (!UltraCanvasSystemPower::Suspend(&error)) {
                debugOutput << "UltraDesktop: not suspended after " << idle << " s without input: " << error
                            << std::endl;
            }
            break;
        }
        case IdleAction::NoAction:
            break;
    }
}

void UltraDesktopWindow::DimScreen() {
    const int now = UltraCanvasSystemPower::GetScreenBrightness();
    const int dimmed = IdleDimmedBrightness(now);
    if (dimmed < 0) return;   // no backlight (a monitor of its own), or as dark as it gets
    std::string error;
    if (!UltraCanvasSystemPower::SetScreenBrightness(dimmed, &error)) {
        debugOutput << "UltraDesktop: the screen is not dimmed: " << error << std::endl;
        return;
    }
    brightnessBeforeDim_ = now;
    // As the backlight took it: its steps are coarser than percent.
    brightnessDimmed_ = UltraCanvasSystemPower::GetScreenBrightness();
}

void UltraDesktopWindow::RestoreScreen() {
    if (brightnessBeforeDim_ < 0) return;
    const int before = brightnessBeforeDim_;
    brightnessBeforeDim_ = -1;
    // Only from where the dimming left it: a brightness key pressed since
    // is the person's own choice.
    if (UltraCanvasSystemPower::GetScreenBrightness() != brightnessDimmed_) return;
    std::string error;
    if (!UltraCanvasSystemPower::SetScreenBrightness(before, &error)) {
        debugOutput << "UltraDesktop: the screen's brightness is not restored: " << error << std::endl;
    }
}

void UltraDesktopWindow::ApplyBattery(const DesktopDeviceActivity& now) {
    ForEachScreen([this, &now]() { ApplyBatteryHere(now); });
}

void UltraDesktopWindow::ApplyBatteryHere(const DesktopDeviceActivity& now) {
    if (!at_->info) return;
    UpdateBatteryIcon(now);
    auto button = std::dynamic_pointer_cast<UltraCanvasButton>(InfoWidget("battery"));
    if (now.batteryPresent && now.batteryPercent >= 0) {
        const Color color = now.batteryCharging ? kMarkerSaved
                          : now.batteryPercent <= BatteryLowLevel() ? kMarkerOn : kMarkerCount;
        // Switched off, the icon's fill and the tooltip still say it. ("100"
        // stays on the screen: every bar's badges grow inward, MakeGroup.)
        if (!settings_.batteryPercent) {
            InfoBar("battery")->ClearItemBadge("battery");
        } else {
            InfoBar("battery")->SetItemBadge("battery", std::to_string(now.batteryPercent), color);
        }
        if (button) button->SetTooltip(now.batteryCharging ? TrF("Battery: {0}%, charging", now.batteryPercent)
                                                           : TrF("Battery: {0}%", now.batteryPercent));
    } else {
        InfoBar("battery")->ClearItemBadge("battery");
        if (button) button->SetTooltip(Tr("Battery: none (mains power)"));
    }
}

void UltraDesktopWindow::ApplyDeviceActivity(const DesktopDeviceActivity& now,
                                             const DesktopDeviceActivity& before, bool haveBefore,
                                             double secondsBetween) {
    if (haveBefore) {
        // The widget board's system monitor reads it.
        traffic_ = TrafficBetween(before.bytesReceived, now.bytesReceived, before.bytesSent, now.bytesSent,
                                  secondsBetween);
    }
    ForEachScreen([this, &now]() { ShowDeviceActivity(now); });
}

void UltraDesktopWindow::ShowDeviceActivity(const DesktopDeviceActivity& now) {
    if (!at_->info) return;
    const auto marker = [this](const char* id, bool on, const Color& color) {
        if (on) InfoBar(id)->SetItemBadgeDot(id, color);
        else InfoBar(id)->ClearItemBadge(id);
    };
    const auto tooltip = [this](const char* id, const std::string& text) {
        if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(InfoWidget(id))) {
            button->SetTooltip(text);
        }
    };

    // Red: a device is on.
    marker("webcam", now.webcamInUse, kMarkerOn);
    tooltip("webcam", now.webcamInUse ? Tr("Webcam: in use") : Tr("Webcam"));
    marker("mic", now.microphoneInUse, kMarkerOn);
    tooltip("mic", now.microphoneInUse ? Tr("Microphone: recording") : Tr("Microphone"));
    marker("bluetooth", now.bluetoothPowered, kMarkerOn);
    tooltip("bluetooth", !now.bluetoothPresent ? Tr("Bluetooth: no adapter")
            : now.bluetoothPowered ? TrF("Bluetooth: on, {0} connected", now.bluetoothConnectedDevices)
                                   : Tr("Bluetooth: off"));

    // Links: a red marker means the link is down, none means fine; Wi-Fi
    // shows green while it is joined, so a glance tells it from "off".
    marker("lan", !now.lanConnected && !now.wifiConnected && !now.internetInterfaceUp, kMarkerOn);
    tooltip("lan", now.lanConnected ? Tr("LAN: connected") : now.internetInterfaceUp ? Tr("Internet: connected") : Tr("Internet / LAN: no link"));
    if (now.wifiPresent && now.wifiConnected) {
        InfoBar("wifi")->SetItemBadgeDot("wifi", kMarkerLinkUp);
    } else {
        marker("wifi", now.wifiPresent, kMarkerOn);
    }
    tooltip("wifi", !now.wifiPresent ? Tr("Wi-Fi: no adapter")
            : now.wifiConnected ? (now.wifiSsid.empty() ? Tr("Wi-Fi: connected") : TrF("Wi-Fi: {0}", now.wifiSsid))
                                : Tr("Wi-Fi: not connected"));
    marker("vpn", now.vpnConnected, kMarkerActive);
    tooltip("vpn", now.vpnConnected ? Tr("VPN: connected") : Tr("VPN: off"));

    // Counts.
    if (now.usbDeviceCount > 0) at_->info->SetItemBadgeCount("usb", now.usbDeviceCount, kMarkerCount);
    else at_->info->ClearItemBadge("usb");
    tooltip("usb", TrN("USB: {n} device", "USB: {n} devices", static_cast<long long>(now.usbDeviceCount)));

    ApplyBatteryHere(now);

    if (!now.keyboardLayout.empty()) {
        std::string layout = now.keyboardLayout;
        std::transform(layout.begin(), layout.end(), layout.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        at_->info->SetItemBadge("keyboard", Shorten(layout, 3), kMarkerCount);   // "DEU" grows inward (MakeGroup)
        tooltip("keyboard", TrF("Keyboard layout: {0}", layout));
    }
}

void UltraDesktopWindow::ApplyNotices() {
    // Every program's published count, for its taskbar buttons
    // (ProgramNumber) - also with no info panel to show any on.
    // UltraNotifications' is not one (NoticeIsProgramNumber): the bell has it.
    std::map<std::string, int> notices = ProgramNotices(UltraCanvasDesktopShell::ReadNotices());
    if (notices != programNotices_) {
        programNotices_ = std::move(notices);
        ForEachScreen([this]() {
            for (auto& [key, group] : at_->runningGroups) UpdateRunningBadge(group);
        });
        UpdatePinnedBadges();
    }
    const DesktopNotice mail = UltraCanvasDesktopShell::ReadNotice("UltraMail");
    const DesktopNotice chat = UltraCanvasDesktopShell::ReadNotice("ChatCube");
    const DesktopNotice notifications = UltraCanvasDesktopShell::ReadNotice("UltraNotifications");
    ForEachScreen([this, &mail, &chat, &notifications]() { ApplyNoticesHere(mail, chat, notifications); });
}

void UltraDesktopWindow::ApplyNoticesHere(const DesktopNotice& mail, const DesktopNotice& chat,
                                          const DesktopNotice& notifications) {
    if (!at_->info) return;
    if (mail.updatedUnixSeconds > 0 && mail.count > 0) {
        at_->info->SetItemBadgeCount("mail", mail.count, kMarkerCount);
    } else {
        at_->info->ClearItemBadge("mail");
    }
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(at_->info->GetWidget("mail"))) {
        if (mail.updatedUnixSeconds == 0) button->SetTooltip(Tr("Email"));
        else if (!mail.text.empty()) button->SetTooltip(TrF("Email: {0}", mail.text));
        else button->SetTooltip(TrN("Email: {n} unread", "Email: {n} unread", static_cast<long long>(mail.count)));
    }
    // ChatCube publishes its unread messages while it runs (also when only
    // its tray icon is left), and takes the count back when it closes.
    if (chat.updatedUnixSeconds > 0 && chat.count > 0) {
        at_->info->SetItemBadgeCount("chat", chat.count, kMarkerCount);
    } else {
        at_->info->ClearItemBadge("chat");
    }
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(at_->info->GetWidget("chat"))) {
        button->SetTooltip(chat.updatedUnixSeconds > 0 && chat.count > 0 ? TrF("Chat - unread: {0}", chat.count)
                                                                        : Tr("Chat"));
    }
    // UltraNotifications publishes its unread count while it runs (in the
    // background when "Start with the desktop" names it).
    if (notifications.updatedUnixSeconds > 0 && notifications.count > 0) {
        at_->info->SetItemBadgeCount("notifications", notifications.count, kMarkerCount);
    } else {
        at_->info->ClearItemBadge("notifications");
    }
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(at_->info->GetWidget("notifications"))) {
        button->SetTooltip(notifications.updatedUnixSeconds > 0 && !notifications.text.empty()
                               ? TrF("Notifications: {0}", notifications.text)
                               : Tr("Notifications"));
    }
}

void UltraDesktopWindow::StartDevicePoll() {
    {
        std::lock_guard<std::mutex> lock(deviceMutex_);
        if (devicePollRunning_) return;
        devicePollRunning_ = true;
    }
    devicePoll_ = std::thread([this]() {
        std::unique_lock<std::mutex> lock(deviceMutex_);
        while (devicePollRunning_) {
            lock.unlock();
            const auto readAt = std::chrono::steady_clock::now();   // the network's totals are read first
            DesktopDeviceActivity reading = UltraCanvasDesktopShell::ReadDeviceActivity();
            // The loudspeaker now and then: a change made elsewhere (a
            // keyboard's volume keys, another program) shows within seconds.
            const bool readSpeaker = pollsSinceSpeaker_ == 0;
            DesktopAudioOutput speaker;
            if (readSpeaker) speaker = UltraCanvasDesktopShell::ReadAudioOutput();
            lock.lock();
            if (!devicePollRunning_) break;
            pending_ = std::move(reading);
            pendingAt_ = readAt;
            devicePending_ = true;
            if (readSpeaker) {
                pendingSpeaker_ = std::move(speaker);
                speakerPending_ = true;
            }
            pollsSinceSpeaker_ = (pollsSinceSpeaker_ + 1) % kPollsPerSpeakerRead;
            deviceWake_.wait_for(lock, std::chrono::seconds(kDevicePollSeconds),
                                 [this]() { return !devicePollRunning_; });
        }
    });
}

void UltraDesktopWindow::StopDevicePoll() {
    {
        std::lock_guard<std::mutex> lock(deviceMutex_);
        if (!devicePollRunning_) return;
        devicePollRunning_ = false;
    }
    deviceWake_.notify_all();
    if (devicePoll_.joinable()) devicePoll_.join();
}

// ===== MENUS =====

void UltraDesktopWindow::ShowWindowMenu(uint64_t windowId, int windowX, int windowY) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("WindowMenu", 0, 0, 220, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    auto title = runningTitles_.find(windowId);
    if (title != runningTitles_.end() && !title->second.empty()) {
        popupMenu_->AddItem(MenuItemData::Header(Shorten(title->second, 40)));
    }
    popupMenu_->AddItem(MenuItemData::Action(Tr("Activate"), [windowId]() { UltraCanvasDesktopShell::ActivateWindow(windowId); }));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Minimize"), [windowId]() { UltraCanvasDesktopShell::MinimizeWindow(windowId); }));
    if (desktopCount_ > 1) {
        std::vector<MenuItemData> desktops;
        for (int i = 0; i < desktopCount_; ++i) {
            desktops.push_back(MenuItemData::Action(TrF("Desktop {0}", i + 1), [this, windowId, i]() {
                UltraCanvasDesktopShell::MoveWindowToVirtualDesktop(windowId, i);
                windowsDirty_.store(true);
            }));
        }
        desktops.push_back(MenuItemData::Action(Tr("Every desktop"), [this, windowId]() {
            UltraCanvasDesktopShell::MoveWindowToVirtualDesktop(windowId, -1);
            windowsDirty_.store(true);
        }));
        popupMenu_->AddItem(MenuItemData::Submenu(Tr("Move to"), desktops));
    }
    // Its application, when one is installed under its class: pinned from here.
    for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
        if (w.id != windowId) continue;
        if (const UCDesktopEntry* entry = UltraCanvasDesktopShell::MatchApplication(w, Applications())) {
            const UCDesktopEntry application = *entry;
            const bool pinned = IsPinned(application);
            popupMenu_->AddItem(MenuItemData::Separator());
            popupMenu_->AddItem(MenuItemData::Action(pinned ? Tr("Unpin from taskbar") : Tr("Pin to taskbar"),
                                                     [this, application, pinned]() { SetPinned(application, !pinned); }));
        }
        break;
    }
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Close window"), [windowId]() { UltraCanvasDesktopShell::CloseWindow(windowId); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

void UltraDesktopWindow::ShowSettingsButtonMenu(int windowX, int windowY) {
    if (!at_->window) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("SettingsButtonMenu", 0, 0, 300, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header("UltraDesktop"));
    popupMenu_->AddItem(MenuItemData::Action(Tr("ULTRA OS settings"), [this]() { OpenSystemSettings(); }));
    if (!DockLayout() && !PanelLayout() && at_->bars.taskbar) {
        popupMenu_->AddItem(MenuItemData::Submenu(Tr("Taskbar"), TaskbarItems()));
    }
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Theme"), ThemeItems()));
    // The programs that start with the desktop, in the background.
    std::vector<MenuItemData> startup;
    for (const StartupProgram& program : DesktopSettings::StartupPrograms()) {
        const std::string name = program.program;
        startup.push_back(MenuItemData::Checkbox(StartupProgramName(program), settings_.StartsWithDesktop(name), [this, name](bool on) {
            settings_.SetStartsWithDesktop(name, on);
            SaveSettings();
            // Now as well, not only from the next start.
            if (on) StartStartupPrograms();
        }));
    }
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Start with the desktop"), startup));
    // Only Windows has a desktop of its own to switch from, and back to.
    if (UltraCanvasDesktopShell::CanReplaceSystemDesktop()) {
        popupMenu_->AddItem(MenuItemData::Separator());
        const DesktopReplacement mode = UltraCanvasDesktopShell::GetSystemDesktopReplacement();
        if (mode == DesktopReplacement::Off) {
            popupMenu_->AddItem(MenuItemData::Action(Tr("Use as the Windows desktop (beside Explorer)"),
                                                     [this]() { UseAsSystemDesktop(DesktopReplacement::Beside); }));
        }
        if (mode != DesktopReplacement::Instead &&
            UltraCanvasDesktopShell::CanReplaceSystemDesktop(DesktopReplacement::Instead)) {
            popupMenu_->AddItem(MenuItemData::Action(Tr("Use instead of Explorer (from the next sign-in)"),
                                                     [this]() { UseAsSystemDesktop(DesktopReplacement::Instead); }));
        } else if (const std::string why = UltraCanvasDesktopShell::GetSystemDesktopSwitchUnavailableReason(
                           DesktopReplacement::Instead);
                   mode != DesktopReplacement::Instead && !why.empty()) {
            // A Windows on which only "beside Explorer" is offered (Windows
            // 10, where Settings and the other Store apps need Explorer):
            // said where the switch would be, not left out without a word.
            popupMenu_->AddItem(MenuItemData::Action(Tr("Use instead of Explorer..."), [this, why]() {
                UltraCanvasDialogManager::ShowInformation(why, "UltraDesktop", nullptr, at_->window.get());
            }));
        }
        if (mode == DesktopReplacement::Instead) {
            popupMenu_->AddItem(MenuItemData::Action(Tr("Keep Explorer running beside UltraDesktop"),
                                                     [this]() { UseAsSystemDesktop(DesktopReplacement::Beside); }));
        }
        if (mode != DesktopReplacement::Off) {
            popupMenu_->AddItem(MenuItemData::Action(Tr("Switch back to the Windows desktop"),
                                                     [this]() { SwitchBackToSystemDesktop(); }));
        } else if (!sessionDesktop_) {
            // A trial run beside the Windows desktop has no title bar to close.
            popupMenu_->AddItem(MenuItemData::Action(Tr("Close UltraDesktop"), []() {
                if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->RequestExit();
            }));
        }
    } else if (const std::string why = UltraCanvasDesktopShell::GetSystemDesktopSwitchUnavailableReason();
               !why.empty()) {
        // Windows, but a copy that cannot switch - the Microsoft Store one,
        // whose registry changes sign-in never sees. Say so where the switch
        // would be, rather than leave it out without a word; and this is
        // always a trial run, with no title bar to close.
        popupMenu_->AddItem(MenuItemData::Separator());
        popupMenu_->AddItem(MenuItemData::Action(Tr("Use as the Windows desktop..."), [this, why]() {
            UltraCanvasDialogManager::ShowInformation(why, "UltraDesktop", nullptr, at_->window.get());
        }));
        popupMenu_->AddItem(MenuItemData::Action(Tr("Close UltraDesktop"), []() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->RequestExit();
        }));
    }
    // The lock and the end of the session: wherever this desktop is the
    // one that offers them - as the shell on Windows, and on Linux, where
    // the session has no other desktop to switch to.
    const bool ownsSession = OwnsSession();
    if (ownsSession && UltraCanvasDesktopShell::CanLockSession()) {
        popupMenu_->AddItem(MenuItemData::Separator());
        popupMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Lock screen"), ShortcutText("lock"),
                                                             [this]() { LockScreen(); }));
    }
    if (ownsSession && UltraCanvasDesktopShell::CanEndSession()) {
        popupMenu_->AddItem(MenuItemData::Separator());
        popupMenu_->AddItem(MenuItemData::Action(Tr("Sign out..."), [this]() { ConfirmEndSession(SessionEnd::SignOut); }));
        popupMenu_->AddItem(MenuItemData::Action(Tr("Restart..."), [this]() { ConfirmEndSession(SessionEnd::Restart); }));
        popupMenu_->AddItem(MenuItemData::Action(Tr("Shut down..."), [this]() { ConfirmEndSession(SessionEnd::ShutDown); }));
    }
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

// ===== EVERY SCREEN =====

// The monitor the desktop belongs on right now: the primary of several (the
// one the session marks, else the one listed first - at the origin), the
// whole screen of one or where the platform tells none apart.
DesktopScreenInfo UltraDesktopWindow::DesktopAreaNow(bool& oneOfSeveral) {
    const std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
    const DesktopScreenInfo* primary = nullptr;
    for (const DesktopScreenInfo& screen : screens) {
        if (screen.primary && !primary) primary = &screen;
    }
    if (!primary && !screens.empty()) primary = &screens.front();
    oneOfSeveral = primary && screens.size() > 1;
    DesktopScreenInfo area;
    if (oneOfSeveral) {
        area = *primary;
    } else {
        UltraCanvasDesktopShell::GetScreenSize(area.width, area.height);
    }
    area.primary = true;
    return area;
}

std::shared_ptr<UltraCanvasWindow> UltraDesktopWindow::CreateDesktopWindow(const DesktopScreenInfo& area,
                                                                           bool oneOfSeveral) {
    WindowConfig config;
    config.title = std::string("UltraDesktop ") + ULTRADESKTOP_VERSION;
    config.type = WindowType::Desktop;
    config.width = 1280;    // replaced by the screen size for a desktop window
    config.height = 800;
    config.backgroundColor = Bars().inset;
    if (oneOfSeveral) config.desktopArea = Rect2Di(area.x, area.y, area.width, area.height);
    return CreateWindow(config);
}

// The primary moved (xrandr --output ... --primary, the display settings),
// or the monitors changed so that the desktop's own is no longer the
// primary's place: a desktop window cannot be moved to another monitor in
// place, so a new one is made there, the bars built into it, and the old one
// closed - the new one first, so the application never sees itself without
// a window. The panels and the toasts follow through area.
void UltraDesktopWindow::FollowPrimaryScreen() {
    const ScreenScope here(*this, main_);
    bool oneOfSeveral = false;
    const DesktopScreenInfo area = DesktopAreaNow(oneOfSeveral);
    if (area.width <= 0 || area.height <= 0) return;
    if (area.x == at_->area.x && area.y == at_->area.y && area.width == at_->area.width && area.height == at_->area.height) return;
    if (!UltraCanvasDesktopShell::IsAvailable()) {
        // Without a backend (macOS) the desktop is an ordinary window on
        // the system's own desktop: it stays where the person put it, and a
        // new one would open somewhere else, the old one closing under
        // their hands. What is measured from the screen follows - the
        // panels' and previews' bounds, the toasts' corner - and the bars
        // are built anew only when the info panel changes its form.
        const bool wasCompact = CompactInfoPanel();
        at_->area = area;
        if (CompactInfoPanel() != wasCompact) {
            BuildLayout();
            RefreshDesktops();
        }
        PlaceNotifications();
        return;
    }
    auto fresh = CreateDesktopWindow(area, oneOfSeveral);
    if (!fresh) {
        debugOutput << "UltraDesktop: no window for the primary monitor at " << area.x << "," << area.y << std::endl;
        return;
    }
    debugOutput << "UltraDesktop: the primary monitor is now " << area.width << "x" << area.height << " at "
                << area.x << "," << area.y << "; moving the desktop there" << std::endl;
    auto old = at_->window;
    // The old window's tree goes with it; the bars are built anew for the
    // new one (BuildLayout removes root from window, which is the new one
    // by then, so it is taken off the old one here).
    if (old && at_->root) old->RemoveChild(at_->root);
    at_->root.reset();
    at_->window = fresh;
    at_->area = area;
    AttachScreen(main_);
    BuildLayout();
    RefreshDesktops();
    at_->window->Show();
    PlaceNotifications();
    if (old) {
        old->onWindowResize = nullptr;
        old->Close();
    }
}

int UltraDesktopWindow::ScreenX(float logicalX) const {
    return at_->area.x + (at_->window ? at_->window->LogicalToPhysical(static_cast<int>(logicalX)) : static_cast<int>(logicalX));
}

int UltraDesktopWindow::ScreenY(float logicalY) const {
    return at_->area.y + (at_->window ? at_->window->LogicalToPhysical(static_cast<int>(logicalY)) : static_cast<int>(logicalY));
}

void UltraDesktopWindow::AttachScreen(const std::shared_ptr<DeskScreen>& screen) {
    // Seen before the element under the pointer gets the event, and passed on.
    screen->window->InstallEventFilter("desktop-screen", [this, noted = std::weak_ptr<DeskScreen>(screen)](const UCEvent&) {
        const std::shared_ptr<DeskScreen> there = noted.lock();
        if (there && there->window) {
            at_ = there;
            usedArea_ = there->area;
        }
        return false;
    }, {UCEventType::MouseDown, UCEventType::MouseUp, UCEventType::MouseDoubleClick, UCEventType::MouseEnter,
        UCEventType::MouseLeave, UCEventType::MouseWheel, UCEventType::TouchStart, UCEventType::TouchEnd,
        UCEventType::DragEnter, UCEventType::DragOver, UCEventType::Drop, UCEventType::KeyDown});
}

void UltraDesktopWindow::UseScreenAt(int x, int y) {
    // The monitor first: beside Explorer one can be without a window of the
    // desktop's, and what is started from it still opens on it.
    const auto holds = [x, y](const DesktopScreenInfo& area) {
        return x >= area.x && x < area.x + area.width && y >= area.y && y < area.y + area.height;
    };
    bool known = false;
    for (const DesktopScreenInfo& area : UltraCanvasDesktopShell::ListScreens()) {
        if (!holds(area)) continue;
        usedArea_ = area;
        known = true;
        break;
    }
    at_ = main_;
    if (!known) {
        usedArea_ = main_->area;
        return;
    }
    if (holds(main_->area)) return;
    for (const auto& screen : others_) {
        if (screen->window && holds(screen->area)) {
            at_ = screen;
            return;
        }
    }
}

void UltraDesktopWindow::UsePointerScreen() {
    int x = 0, y = 0;
    if (UltraCanvasDesktopShell::GetPointerPosition(x, y)) {
        UseScreenAt(x, y);
        return;
    }
    // Not told where the pointer is (Wayland): the main screen, as before.
    at_ = main_;
    usedArea_ = main_->area;
}

bool UltraDesktopWindow::BringToUsedScreen(UltraCanvasWindowBase* window) {
    if (!window || usedArea_.width <= 0) return false;
    for (const DesktopScreenInfo& area : UltraCanvasDesktopShell::ListScreens()) {
        if (area.x != usedArea_.x || area.y != usedArea_.y) continue;
        return window->MoveToScreenArea(Rect2Di(area.x, area.y, area.width, area.height));
    }
    return false;
}

void UltraDesktopWindow::FollowWindow(UltraCanvasWindowBase* window) {
    if (!window) return;
    window->InstallEventFilter("desktop-screen", [this, window](const UCEvent&) {
        int x = 0, y = 0, width = 0, height = 0;
        window->GetScreenBounds(x, y, width, height);
        UseScreenAt(x + width / 2, y + height / 2);
        return false;
    }, {UCEventType::MouseDown, UCEventType::MouseDoubleClick, UCEventType::TouchStart, UCEventType::Drop,
        UCEventType::KeyDown});
}

void UltraDesktopWindow::CoverOtherScreens() {
    // The monitors outside what the main screen's window covers. Beside
    // Explorer, Explorer's desktop shows on them, with its icons, unless
    // they are given bars; as the shell on Windows, and on X11, where the
    // session has no other desktop, each gets a window with the wallpaper.
    const bool systemCovers = UltraCanvasDesktopShell::CanReplaceSystemDesktop() &&
                              UltraCanvasDesktopShell::IsSystemDesktopRunning();
    // Without a backend (macOS) the desktop is an ordinary window on the
    // system's own desktop, which has the other monitors: a window of
    // WindowType::Desktop is an ordinary window there too, and would open
    // as one more window, not as a monitor's wallpaper.
    const bool ownDesktop = UltraCanvasDesktopShell::IsAvailable();
    const DesktopScreenInfo& main = main_->area;
    std::vector<std::shared_ptr<DeskScreen>> wanted;
    std::vector<std::shared_ptr<DeskScreen>> added;
    if (ownDesktop) {
        for (const DesktopScreenInfo& area : UltraCanvasDesktopShell::ListScreens()) {
            const bool inside = area.x >= main.x && area.y >= main.y && area.x + area.width <= main.x + main.width &&
                                area.y + area.height <= main.y + main.height;
            if (inside) continue;
            const std::string key = DesktopScreenKey(area.name, area.x, area.y, area.width, area.height);
            if (systemCovers && settings_.BarsOn(key).Empty()) continue;
            const auto known = std::find_if(others_.begin(), others_.end(), [&](const auto& screen) {
                return screen->key == key && screen->area == area;
            });
            if (known != others_.end()) {
                wanted.push_back(*known);
                continue;
            }
            auto screen = std::make_shared<DeskScreen>();
            screen->key = key;
            screen->area = area;
            wanted.push_back(screen);
            added.push_back(screen);
        }
    }
    std::vector<std::shared_ptr<DeskScreen>> gone;
    for (const auto& screen : others_) {
        if (std::find(wanted.begin(), wanted.end(), screen) == wanted.end()) gone.push_back(screen);
    }
    others_ = wanted;
    for (const auto& screen : gone) CloseScreen(screen);
    // A window closed since (Alt+F4) opens again, as does one that would not
    // open the last time - the others stay as they are.
    for (const auto& screen : others_) {
        if (screen->window && screen->window->IsCreated()) continue;
        OpenScreen(screen, std::find(added.begin(), added.end(), screen) != added.end());
    }
}

void UltraDesktopWindow::CloseScreen(const std::shared_ptr<DeskScreen>& screen) {
    if (at_ == screen) {
        at_ = main_;
        usedArea_ = main_->area;
    }
    HidePreviews();
    ClosePanels(true);   // one of them may be this window's
    const std::shared_ptr<UltraCanvasWindow> window = std::move(screen->window);
    screen->window.reset();
    if (!window) return;
    window->onWindowResize = nullptr;
    if (window->IsCreated()) window->Close();
}

void UltraDesktopWindow::OpenScreen(const std::shared_ptr<DeskScreen>& screen, bool report) {
    screen->root.reset();   // a window that was closed took it along
    screen->window = CreateDesktopWindow(screen->area, true);
    if (!screen->window) {
        // Tried again at every check; said once.
        if (report) {
            debugOutput << "UltraDesktop: no window for the screen at " << screen->area.x << "," << screen->area.y
                        << std::endl;
        }
        return;
    }
    AttachScreen(screen);
    const ScreenScope here(*this, screen);
    BuildScreen();
    RefreshDesktopsHere();
    at_->window->Show();
    // What its bars show, at the timer's next round.
    windowsDirty_.store(true);
    if (trayHost_.IsRunning()) trayDirty_.store(true);
    if (haveLastActivity_) ShowDeviceActivity(lastActivity_);
}

// ===== IN PLACE OF THE SYSTEM'S DESKTOP =====

void UltraDesktopWindow::UseAsSystemDesktop(DesktopReplacement how) {
    std::string error;
    const bool instead = how == DesktopReplacement::Instead;
    if (UltraCanvasDesktopShell::ReplaceSystemDesktop(UltraCanvasDesktopShell::FindProgram("UltraDesktop"),
                                                      {instead ? "--shell" : "--session"}, &error, how)) {
        sessionDesktop_ = true;
        if (instead && !shellSession_) {
            UltraCanvasDialogManager::ShowInformation(
                    Tr("From the next sign-in UltraDesktop is the desktop, and Explorer does not start: sign out and "
                       "in again to see it.\n\nShould UltraDesktop ever fail to start, Explorer starts in its place "
                       "for that session. \"Switch back to the Windows desktop\", here or in UOS-Settings, undoes it."),
                    "UltraDesktop", nullptr, at_->window.get());
        }
        return;
    }
    debugOutput << "UltraDesktop: not the desktop at sign-in: " << error << std::endl;
    UltraCanvasDialogManager::ShowWarning(Tr("UltraDesktop could not take the place of the Windows desktop.") + "\n\n" + error,
                                          "UltraDesktop", nullptr, at_->window.get());
}

void UltraDesktopWindow::SwitchBackToSystemDesktop() {
    std::string error;
    if (!UltraCanvasDesktopShell::RestoreSystemDesktop(&error)) {
        debugOutput << "UltraDesktop: the Windows desktop not restored: " << error << std::endl;
        UltraCanvasDialogManager::ShowWarning(Tr("The Windows desktop could not be restored.") + "\n\n" + error,
                                              "UltraDesktop", nullptr, at_->window.get());
        return;
    }
    // Explorer's taskbar is back - or, as the shell, the guard starts
    // Explorer the moment this desktop has closed.
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->RequestExit();
}

void UltraDesktopWindow::ConfirmEndSession(SessionEnd how) {
    const std::string question =
            how == SessionEnd::SignOut ? Tr("Sign out now? Programs that are open are asked to close.")
            : how == SessionEnd::Restart ? Tr("Restart the computer now? Programs that are open are asked to close.")
                                         : Tr("Shut down the computer now? Programs that are open are asked to close.");
    UltraCanvasDialogManager::ShowConfirmation(question, "UltraDesktop", [this, how](bool confirmed) {
        if (!confirmed) return;
        std::string error;
        if (UltraCanvasDesktopShell::EndSession(how, &error)) return;
        UltraCanvasDialogManager::ShowWarning(Tr("The session did not end.") + "\n\n" + error, "UltraDesktop", nullptr,
                                              at_->window.get());
    }, at_->window.get());
}

// ===== THE NUMBERS PROGRAMS PUT ON THEIR ICONS =====

void UltraDesktopWindow::StartLauncherCounts() {
    std::string error;
    if (!launcherCounts_.Start([this]() { countsDirty_.store(true); }, &error)) {
        debugOutput << "UltraDesktop: the programs' numbers are not shown on their buttons: " << error << std::endl;
    }
}

void UltraDesktopWindow::UpdateRunningBadge(RunningGroup& group) {
    if (!at_->running) return;
    const int fromProgram = ProgramNumber(&group.identity, nullptr);
    const int windows = static_cast<int>(group.windows.size());
    const bool isProgram = fromProgram > 0;
    const int badge = isProgram ? fromProgram : (windows > 1 ? windows : 0);
    if (badge == group.badge && isProgram == group.badgeIsProgram) return;
    group.badge = badge;
    group.badgeIsProgram = isProgram;
    if (badge <= 0) {
        at_->running->ClearItemBadge(group.itemId);
        return;
    }
    // Red asks to be read (a message waits); grey only counts windows.
    if (auto b = at_->running->SetItemBadgeCount(group.itemId, badge)) {
        b->SetVariant(isProgram ? BadgeVariant::Danger : BadgeVariant::Neutral);
    }
}

void UltraDesktopWindow::UpdatePinnedBadges() {
    ForEachScreen([this]() { UpdatePinnedBadgesHere(); });
}

void UltraDesktopWindow::UpdatePinnedBadgesHere() {
    auto bar = at_->pinsBar.lock();
    if (!bar) return;
    // A pinned program that runs has its number on the running button.
    std::set<std::string> running;
    for (const auto& [key, group] : at_->runningGroups) {
        if (const UCDesktopEntry* entry = UltraCanvasDesktopShell::MatchApplication(group.identity, Applications())) {
            running.insert(PinKey(*entry));
        }
    }
    for (const UCDesktopEntry& entry : pinnedEntries_) {
        const std::string key = PinKey(entry);
        const std::string itemId = "pin:" + key;
        const int number = running.count(key) ? 0 : ProgramNumber(nullptr, &entry);
        auto shown = at_->pinBadges.find(itemId);
        if (shown != at_->pinBadges.end() && shown->second == number) continue;
        at_->pinBadges[itemId] = number;
        if (number <= 0) {
            bar->ClearItemBadge(itemId);
        } else if (auto b = bar->SetItemBadgeCount(itemId, number)) {
            b->SetVariant(BadgeVariant::Danger);
        }
    }
}

int UltraDesktopWindow::ProgramNumber(const DesktopWindowInfo* window, const UCDesktopEntry* entry) const {
    // The matching is UltraDesktopProgramNumbers' (tested without a desktop).
    std::map<std::string, int> launcher;
    int fromWindow = 0;
    if (launcherCounts_.IsRunning()) {
        launcher = launcherCounts_.Counts();
        if (window) fromWindow = launcherCounts_.CountFor(*window);
    }
    return UltraDesktop::ProgramNumber(ProgramNames(window, entry), launcher, fromWindow, programNotices_);
}

// ===== THE NOTIFICATION AREA =====

void UltraDesktopWindow::StartTray() {
    std::string error;
    if (!trayHost_.Start([this]() { trayDirty_.store(true); }, &error)) {
        debugOutput << "UltraDesktop: the tray icons are not shown: " << error << std::endl;
    }
}

bool UltraDesktopWindow::OwnsSession() const {
    return shellSession_ || !UltraCanvasDesktopShell::CanReplaceSystemDesktop();
}

bool UltraDesktopWindow::IsCommand(const std::string& name) {
    static const char* const kCommands[] = {"applications", "clipboard", "snip", "lock", "tasks", "settings"};
    return std::any_of(std::begin(kCommands), std::end(kCommands),
                       [&name](const char* command) { return name == command; });
}

bool UltraDesktopWindow::RunCommand(const std::string& name) {
    if (!IsCommand(name)) return false;
    UsePointerScreen();   // as the shortcuts do
    if (name == "applications") {
        // The key that opened it puts it away again (Super alone, in ULTRA
        // OS's session); one that is behind other windows comes to the front,
        // and one on another monitor than the pointer's comes over.
        if (appStarter_ && appStarter_->IsFocused() && !BringToUsedScreen(appStarter_->Window().get())) {
            appStarter_->Close();
        } else {
            OpenAppStarter();
        }
    } else if (name == "clipboard") {
        ToggleClipboardPanel(false);
    } else if (name == "snip") {
        OpenSnip({"--rectangle"});
    } else if (name == "lock") {
        LockScreen();
    } else if (name == "tasks") {
        OpenTasks();
    } else {
        OpenSystemSettings();
    }
    return true;
}

void UltraDesktopWindow::ApplyShortcuts() {
    static const std::string kBack = "switch-windows-back";
    std::map<std::string, std::string> wanted;
    if (!shortcutsHeld_) {
        for (const ShortcutAction& action : DesktopSettings::ShortcutActions()) {
            const std::string id = action.id;
            if (id == "clipboard" && !history_) continue;
            if (id == "lock" && !UltraCanvasDesktopShell::CanLockSession()) continue;
            wanted[id] = settings_.Shortcut(id, OwnsSession());
        }
        wanted[kBack] = DesktopSettings::BackwardShortcut(wanted["switch-windows"]);
    }
    // What changes goes first, all of it: a combination may have moved from
    // one action to another, and is free for that one only then.
    for (auto& [action, running] : shortcuts_) {
        if (running.keys == wanted[action]) continue;
        running.shortcut.Stop();
        running.keys.clear();
    }
    const auto start = [this, &wanted](const std::string& action) {
        const std::string& keys = wanted[action];
        ActionShortcut& entry = shortcuts_[action];
        if (keys.empty() || entry.shortcut.IsRunning()) return;
        entry.keys = keys;
        // The shortcut's thread hands the press to the UI thread.
        const auto pressed = [this, action]() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([this, action]() { RunShortcut(action); });
            }
        };
        // The overview's is taken from the system: a low-level hook on
        // Windows, where the shell's own Alt+Tab is a bare row of icons
        // without Explorer; a grab on X11, which fails where the window
        // manager keeps Alt+Tab - that one stays.
        const bool exclusive = action == "switch-windows" || action == kBack;
        std::string error;
        const bool started = exclusive ? entry.shortcut.StartExclusive(keys, pressed, &error)
                                       : entry.shortcut.Start(keys, pressed, &error);
        if (!started) {
            debugOutput << "UltraDesktop: " << keys << " does nothing here (" << action << "): " << error << std::endl;
        }
    };
    for (const ShortcutAction& action : DesktopSettings::ShortcutActions()) start(action.id);
    if (shortcuts_["switch-windows"].shortcut.IsRunning()) start(kBack);
    ShowShortcutTexts();
}

void UltraDesktopWindow::RunShortcut(const std::string& action) {
    if (action == "apps") {
        UsePointerScreen();
        OpenAppStarter();
    } else if (action == "switch-windows") {
        SwitchWindows(1);
    } else if (action == "switch-windows-back") {
        SwitchWindows(-1);
    } else if (action == "clipboard") {
        UsePointerScreen();
        ToggleClipboardPanel(false);
    } else if (action == "snip") {
        UsePointerScreen();
        OpenSnip({"--rectangle"});   // an area, as the Windows snipping tool
    } else if (action == "lock") {
        LockScreen();
    }
}

std::string UltraDesktopWindow::ShortcutText(const std::string& action) const {
    const auto found = shortcuts_.find(action);
    return found != shortcuts_.end() && found->second.shortcut.IsRunning() ? found->second.keys : "";
}

void UltraDesktopWindow::ShowShortcutTexts() {
    if (shortcutsHeld_) return;   // back in a moment
    UpdateClipboardButton();
    ForEachScreen([this]() { UpdateSnipTooltipHere(); });
    if (clipboardPanel_) clipboardPanel_->SetShortcutText(ShortcutText("clipboard"));
}

void UltraDesktopWindow::CheckShortcutsHeld() {
    // Not where every start is a question of the compositor's to the person.
    if (UltraCanvasGlobalShortcut::IsSessionManaged()) return;
    const bool held = DesktopSettings::ShortcutsHeld(settingsPath_);
    if (held == shortcutsHeld_) return;
    shortcutsHeld_ = held;
    ApplyShortcuts();
}

void UltraDesktopWindow::SwitchWindows(int step) {
    if (switcher_ && switcher_->IsOpen()) {
        switcher_->Step(step);
        return;
    }
    UsePointerScreen();   // the overview opens where the person is working
    if (!at_->window) return;
    // The windows the taskbar would show, the tool applications included,
    // of the virtual desktop in view: the most recently used first, then the
    // others in the window list's order.
    const std::vector<DesktopWindowInfo> windows = UltraCanvasDesktopShell::ListWindows();
    std::vector<const DesktopWindowInfo*> shown;
    for (const DesktopWindowInfo& w : windows) {
        if (w.skipTaskbar || w.appClass == "UltraDesktop") continue;
        if (DesktopSettings::IsToDoBoard(w.appClass, w.title)) continue;   // a board, as the desktop's own
        if (currentDesktop_ >= 0 && w.virtualDesktop >= 0 && w.virtualDesktop != currentDesktop_) continue;
        shown.push_back(&w);
    }
    const auto rank = [this](uint64_t id) {
        const auto it = std::find(recentWindows_.begin(), recentWindows_.end(), id);
        return it == recentWindows_.end() ? recentWindows_.size() : static_cast<size_t>(it - recentWindows_.begin());
    };
    std::stable_sort(shown.begin(), shown.end(), [&rank](const DesktopWindowInfo* a, const DesktopWindowInfo* b) {
        return rank(a->id) < rank(b->id);
    });
    // The window with the focus is first whatever the order says.
    const auto active = std::find_if(shown.begin(), shown.end(), [](const DesktopWindowInfo* w) { return w->active; });
    if (active != shown.end()) std::rotate(shown.begin(), active, active + 1);
    if (shown.empty()) return;

    std::vector<SwitcherItem> items;
    for (const DesktopWindowInfo* w : shown) {
        SwitcherItem item;
        item.id = w->id;
        item.title = w->title.empty() ? w->appClass : w->title;
        item.iconFile = w->iconFile;
        const std::string name = !w->appClass.empty() ? w->appClass : w->title;
        if (!name.empty()) {
            item.letter = name.substr(0, 1);
            std::transform(item.letter.begin(), item.letter.end(), item.letter.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        }
        item.minimized = w->minimized;
        items.push_back(std::move(item));
    }
    if (!switcher_) {
        switcher_ = std::make_unique<UltraDesktopWindowSwitcher>();
        switcher_->onChoose = [](uint64_t id) { UltraCanvasDesktopShell::ActivateWindow(id); };
    }
    HidePreviews();
    // Its key steps on and its modifiers hold it open (Alt+Tab, or what the
    // person has for it).
    switcher_->SetShortcut(KeyShortcut::Parse(ShortcutText("switch-windows")));
    // Alt+Tab opens on the window before the one in front, Alt+Shift+Tab on
    // the one used longest ago.
    const int count = static_cast<int>(items.size());
    const int selected = count < 2 ? 0 : (step > 0 ? 1 : count - 1);
    const float scale = at_->window->LogicalToPhysical(1000) / 1000.0f;
    switcher_->Show(items, selected, usedArea_.x, usedArea_.y, usedArea_.width, usedArea_.height, scale);
}

void UltraDesktopWindow::RefreshTray() {
    if (!trayHost_.IsRunning()) return;
    // Switched off in the settings: none, and any shown go.
    trayList_ = settings_.ShowsInfoItem("tray") ? trayHost_.ListIcons() : std::vector<DesktopTrayIcon>();
    // On the bar: only the programs the person put there (the tray panel's
    // switch). The others wait behind the "Other" button - every program
    // that has an icon used to get a place by itself, and filled the bar.
    std::vector<DesktopTrayIcon> icons;
    for (const DesktopTrayIcon& icon : trayList_) {
        if (settings_.TrayIconOnBar(DesktopSettings::TrayProgram(icon.appClass, icon.tooltip))) icons.push_back(icon);
    }
    const bool others = icons.size() < trayList_.size();
    // Every icon's menu, also of those behind the button.
    trayMenus_.clear();
    for (const DesktopTrayIcon& icon : trayList_) trayMenus_[kTrayPrefix + icon.id] = icon.menu;
    ForEachScreen([this, &icons, others]() { RefreshTrayHere(icons, others); });
    // A balloon, also of a program whose icon is behind the button.
    for (const DesktopTrayIcon& icon : trayList_) {
        if (icon.balloonSerial != 0 && trayBalloons_[icon.id] != icon.balloonSerial) {
            trayBalloons_[icon.id] = icon.balloonSerial;
            ShowTrayBalloon(icon);
        }
    }
    if (trayPanel_ && trayPanel_->IsOpen()) trayPanel_->Refresh();
}

// `icons` are the ones with a place on the bar; `others`: there are more.
void UltraDesktopWindow::RefreshTrayHere(const std::vector<DesktopTrayIcon>& icons, bool others) {
    if (!at_->info) return;
    std::set<std::string> wanted;
    for (const DesktopTrayIcon& icon : icons) wanted.insert(kTrayPrefix + icon.id);

    // Gone icons leave the panel.
    for (auto it = at_->trayIcons.begin(); it != at_->trayIcons.end();) {
        if (wanted.count(it->first) == 0) {
            at_->info->RemoveItem(it->first);
            at_->trayTooltips.erase(it->first);
            it = at_->trayIcons.erase(it);
        } else {
            ++it;
        }
    }

    // Where the tray's part of the panel ends: before the first service. (It
    // was "before Email", so with that icon hidden a program's icon landed
    // under the services, at the bar's foot.)
    const auto firstService = [this]() {
        int first = -1;
        for (const InfoItem& item : DesktopSettings::InfoItems()) {
            const int at = at_->info->GetItemIndex(item.id);
            if (at >= 0 && (first < 0 || at < first)) first = at;
        }
        return first;
    };

    // The button to the others: there while there are any, and the first of
    // the tray's part.
    if (others && at_->info->GetItemIndex(kTrayOther) < 0) {
        auto other = at_->info->AddButton(kTrayOther, "", IconPath("other.svg"), [this]() { OpenTrayPanel(); });
        StyleBarButton(other);
        other->SetElementSize(Size2Df(static_cast<float>(InfoButtonSize()), static_cast<float>(InfoButtonSize())));
        other->SetIconSize(InfoIconSize(), InfoIconSize());
        other->SetTooltip(Tr("Other programs' tray icons"));
        int to = firstService();
        for (const auto& [shownId, file] : at_->trayIcons) {
            const int at = at_->info->GetItemIndex(shownId);
            if (at >= 0 && (to < 0 || at < to)) to = at;
        }
        const int from = at_->info->GetItemIndex(kTrayOther);
        if (to >= 0 && from > to) at_->info->MoveItem(from, to);
    } else if (!others && at_->info->GetItemIndex(kTrayOther) >= 0) {
        at_->info->RemoveItem(kTrayOther);
    }

    for (const DesktopTrayIcon& icon : icons) {
        const std::string itemId = kTrayPrefix + icon.id;
        std::shared_ptr<UltraCanvasButton> button;
        auto known = at_->trayIcons.find(itemId);
        if (known == at_->trayIcons.end()) {
            // A program without a picture still gets a button: its initial.
            std::string text;
            if (icon.iconFile.empty() && !icon.appClass.empty()) {
                text = icon.appClass.substr(0, 1);
                std::transform(text.begin(), text.end(), text.begin(),
                               [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            }
            const std::string id = icon.id;
            button = at_->info->AddButton(itemId, text, icon.iconFile, [this, id, itemId]() {
                ForEachScreen([this, &itemId]() {
                    if (at_->info) at_->info->ClearItemBadge(itemId);   // the balloon was seen
                });
                trayHost_.Click(id, TrayClick::Left);
            });
            StyleBarButton(button);
            // In their own colours: a tray icon's colour often is its state.
            ButtonStyle style = button->GetStyle();
            style.useIconAsMask = false;
            button->SetStyle(style);
            button->SetElementSize(Size2Df(static_cast<float>(InfoButtonSize()), static_cast<float>(InfoButtonSize())));
            button->SetIconSize(InfoIconSize(), InfoIconSize());
            // A program that hands its menu over as data gets it drawn here;
            // the others open their own on the click.
            button->onContextMenu = [this, id, itemId](int x, int y) {
                const auto menu = trayMenus_.find(itemId);
                if (menu != trayMenus_.end() && !menu->second.empty()) ShowTrayMenu(id, itemId, x, y);
                else trayHost_.Click(id, TrayClick::Right);
            };
            // Above the services, in the order the programs added them.
            const int from = at_->info->GetItemIndex(itemId);
            const int to = firstService();
            if (to >= 0 && from > to) at_->info->MoveItem(from, to);
            at_->trayIcons[itemId] = icon.iconFile;
        } else {
            button = std::dynamic_pointer_cast<UltraCanvasButton>(at_->info->GetWidget(itemId));
            if (button && known->second != icon.iconFile) {
                // The picture came (or went) after the button was made: the
                // initial stands in only while there is none. It used to stay
                // beside the picture ("W" beside WhatsApp's icon).
                std::string text;
                if (icon.iconFile.empty() && !icon.appClass.empty()) {
                    text = icon.appClass.substr(0, 1);
                    std::transform(text.begin(), text.end(), text.begin(),
                                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
                }
                button->SetIcon(icon.iconFile);
                button->SetText(text);
                known->second = icon.iconFile;
            }
        }
        if (!button) continue;
        const std::string tooltip = icon.tooltip.empty() ? icon.appClass : icon.tooltip;
        if (at_->trayTooltips[itemId] != tooltip) {
            at_->trayTooltips[itemId] = tooltip;
            button->SetTooltip(tooltip);
        }
    }
    at_->info->InvalidateLayout();
    at_->info->RequestRedraw();
}

void UltraDesktopWindow::OpenTrayPanel() {
    if (!at_->window || !at_->info) return;
    if (!trayPanel_) {
        TrayPanelHooks hooks;
        hooks.list = [this]() {
            std::vector<TrayPanelEntry> entries;
            for (const DesktopTrayIcon& icon : trayList_) {
                TrayPanelEntry entry;
                entry.id = icon.id;
                entry.program = DesktopSettings::TrayProgram(icon.appClass, icon.tooltip);
                entry.name = !icon.appClass.empty() ? icon.appClass : icon.tooltip;
                entry.detail = icon.tooltip;
                entry.iconFile = icon.iconFile;
                entry.onBar = settings_.TrayIconOnBar(entry.program);
                entries.push_back(std::move(entry));
            }
            return entries;
        };
        hooks.click = [this](const std::string& id) { trayHost_.Click(id, TrayClick::Left); };
        hooks.menu = [this](const std::string& id) {
            // A program that hands its menu over as data gets it drawn
            // beside the button; the others open their own at the pointer.
            const std::string itemId = kTrayPrefix + id;
            const auto menu = trayMenus_.find(itemId);
            if (menu != trayMenus_.end() && !menu->second.empty()) {
                const Rect2Df at = InfoWidget(kTrayOther) ? InfoWidget(kTrayOther)->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
                ShowTrayMenu(id, itemId, static_cast<int>(at.x), static_cast<int>(at.y));
            } else {
                trayHost_.Click(id, TrayClick::Right);
            }
        };
        hooks.setOnBar = [this](const std::string& program, bool onBar) {
            if (settings_.TrayIconOnBar(program) == onBar) return;
            settings_.SetTrayIconOnBar(program, onBar);
            SaveSettings();
            RefreshTray();
        };
        trayPanel_ = std::make_shared<UltraDesktopTrayPanel>(std::move(hooks));
    }
    if (trayPanel_->IsOpen()) {
        trayPanel_->Close();
        return;
    }
    at_->info->ClearItemBadge(kTrayOther);   // a balloon's marker: the icons are looked at now
    const Rect2Df bounds = InfoWidget(kTrayOther) ? InfoWidget(kTrayOther)->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*trayPanel_, bounds, 160);
}

namespace {

// A tray icon's menu as the framework's menu items, submenus and all: a
// choice goes back to the program by the entry's id.
std::vector<MenuItemData> TrayMenuItems(const std::vector<DesktopTrayMenuItem>& items,
                                        const std::function<void(int32_t)>& activate) {
    std::vector<MenuItemData> out;
    for (const DesktopTrayMenuItem& item : items) {
        if (item.separator) {
            out.push_back(MenuItemData::Separator());
            continue;
        }
        const int32_t id = item.id;
        MenuItemData data;
        if (!item.children.empty()) {
            data = MenuItemData::Submenu(item.label, item.iconFile, TrayMenuItems(item.children, activate));
        } else if (item.checkable) {
            data = MenuItemData::Checkbox(item.label, item.checked, [activate, id](bool) { activate(id); });
        } else {
            data = MenuItemData::Action(item.label, item.iconFile, [activate, id]() { activate(id); });
        }
        data.enabled = item.enabled;
        out.push_back(std::move(data));
    }
    return out;
}

} // namespace

void UltraDesktopWindow::ShowTrayMenu(const std::string& iconId, const std::string& itemId, int windowX, int windowY) {
    if (!at_->window) return;
    const auto menu = trayMenus_.find(itemId);
    if (menu == trayMenus_.end() || menu->second.empty()) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("TrayMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    const std::string id = iconId;
    for (MenuItemData& item : TrayMenuItems(menu->second, [this, id](int32_t entry) {
             trayHost_.ActivateMenuItem(id, entry);
         })) {
        popupMenu_->AddItem(std::move(item));
    }
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(ToolbarMenuX(windowX, 250), windowY), *at_->window, settings);
}

void UltraDesktopWindow::ShowTrayBalloon(const DesktopTrayIcon& icon) {
    const std::string title = icon.balloonTitle.empty() ? icon.appClass : icon.balloonTitle;
#ifdef ULTRADESKTOP_HAVE_NOTIFICATIONS
    // A balloon is a notification: the toasts draw it.
    if (toasts_) {
        UltraMessage::SystemNotification notification;
        notification.appId = icon.appClass;
        notification.appName = icon.appClass;
        notification.summary = title;
        notification.body = icon.balloonText;
        notification.icon = icon.iconFile;   // the tray icon's own picture, else the application's
        UltraMsgMessage message;
        message.envelope.id = "tray-" + icon.id + "-" + std::to_string(icon.balloonSerial);
        message.envelope.topic = UltraMsgTopics::SystemNotification;
        message.envelope.from.appId = "org.ultraos.ultradesktop.tray";
        message.body = UltraMessage::MakeSystemNotification(notification);
        if (toasts_->Ingest(message)) return;
    }
#endif
    // No toasts: a yellow marker on the icon, the words in its tooltip
    // until it is clicked.
    const std::string itemId = kTrayPrefix + icon.id;
    const std::string text = title + (icon.balloonText.empty() ? "" : ": " + icon.balloonText);
    ForEachScreen([this, &itemId, &text]() {
        if (!at_->info) return;
        if (at_->info->GetItemIndex(itemId) < 0) {
            // Its icon is behind the "Other" button: the marker is on that.
            if (at_->info->GetItemIndex(kTrayOther) >= 0) at_->info->SetItemBadgeDot(kTrayOther, kMarkerActive);
            return;
        }
        at_->info->SetItemBadgeDot(itemId, kMarkerActive);
        if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(at_->info->GetWidget(itemId))) {
            at_->trayTooltips[itemId] = text;
            button->SetTooltip(text);
        }
    });
}

void UltraDesktopWindow::CheckDesktopSwitch() {
    if (!sessionDesktop_) return;
    const auto now = std::chrono::steady_clock::now();
    if (now < nextSwitchCheck_) return;
    nextSwitchCheck_ = now + std::chrono::seconds(1);
    if (!UltraCanvasDesktopShell::CanReplaceSystemDesktop() || UltraCanvasDesktopShell::IsSystemDesktopReplaced())
        return;
    debugOutput << "UltraDesktop: switched back to the Windows desktop elsewhere; closing" << std::endl;
    sessionDesktop_ = false;
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->RequestExit();
}

void UltraDesktopWindow::ShowClipboardMenu(int windowX, int windowY) {
    if (!at_->window) return;
    auto* clipboard = GetClipboard();
    popupMenu_ = std::make_shared<UltraCanvasMenu>("ClipboardMenu", 0, 0, 320, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Tr("Clipboard history")));
    size_t shown = 0;
    if (clipboard) {
        const auto& entries = clipboard->GetEntries();
        // The store keeps the newest first (AddEntry inserts at the front),
        // which is the order a menu reads best in.
        for (auto it = entries.begin(); it != entries.end() && shown < 15; ++it) {
            const ClipboardData entry = *it;
            std::string label = entry.type == ClipboardDataType::Text
                    ? entry.preview : (entry.GetTypeString() + ": " + entry.preview);
            if (label.empty()) label = entry.GetTypeString();
            popupMenu_->AddItem(MenuItemData::Action(Shorten(label, 48), [entry]() {
                if (auto* cb = GetClipboard()) {
                    if (entry.type == ClipboardDataType::Text) cb->SetText(entry.content);
                    else if (entry.type == ClipboardDataType::FilePath) cb->SetFiles({entry.content});
                    else if (!entry.rawData.empty()) cb->SetImage(entry.rawData, entry.mimeType);
                }
            }));
            ++shown;
        }
    }
    if (shown == 0) {
        MenuItemData empty = MenuItemData::Action(Tr("Nothing copied yet"), []() {});
        empty.enabled = false;
        popupMenu_->AddItem(empty);
    } else {
        popupMenu_->AddItem(MenuItemData::Separator());
        popupMenu_->AddItem(MenuItemData::Action(Tr("Clear history"), []() {
            if (auto* cb = GetClipboard()) cb->ClearHistory();
        }));
    }
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *at_->window, settings);
}

// ===== CLIPBOARD HISTORY =====

namespace {

// The program a copy came from: the window that has the focus when the copy
// is noticed - the one the person copied in. The desktop's own panel is not
// a source.
std::string ActiveApplicationName() {
    const uint64_t active = UltraCanvasDesktopShell::GetActiveWindow();
    if (active == 0) return "";
    for (const auto& window : UltraCanvasDesktopShell::ListWindows()) {
        if (window.id != active) continue;
        std::string name = !window.appName.empty() ? window.appName : window.appClass;
        // The clipboard panel's own window, by the title it was given
        // (UltraDesktopClipboardPanel), which is translated.
        if (name == "UltraDesktop" || window.title == "Clipboard" || window.title == Tr("Clipboard")) return "";
        return name;
    }
    return "";
}

// What a paste into `window` takes, from its application's desktop entry.
UltraDesktopClipboardPanel::Target PasteTargetFor(const DesktopWindowInfo& window,
                                                  const std::vector<UCDesktopEntry>& applications) {
    UltraDesktopClipboardPanel::Target target;
    const UCDesktopEntry* entry = UltraCanvasDesktopShell::MatchApplication(window, applications);
    if (!entry) return target;
    target.kinds = PreferredClipboardKinds(entry->categories, entry->mimeTypes);
    // "GNU Image Manipulation Program" does not fit a section header.
    target.name = entry->name.size() <= 18 || window.appClass.empty() ? entry->name : window.appClass;
    return target;
}

} // namespace

void UltraDesktopWindow::StartClipboardHistory() {
    history_ = std::make_unique<UltraCanvasClipboardHistory>();
    if (!history_->Open()) {
        debugOutput << "UltraDesktop: no clipboard history (" << history_->GetLastError()
                    << "); the clipboard button shows this session's copies" << std::endl;
        history_.reset();
    }
    if (!history_) {
        if (auto* clipboard = GetClipboard()) clipboard->StartMonitoring();
        return;
    }
    historyGeneration_ = history_->GetGeneration();
    clipboardPaused_ = history_->GetPolicy().recordingPaused;
    recorder_ = std::make_unique<UltraCanvasClipboardRecorder>();
    recorder_->sourceProvider = []() { return ActiveApplicationName(); };
    recorder_->onRecorded = [this](int64_t, ClipboardRecordResult) {
        if (clipboardPanel_) clipboardPanel_->Refresh();
    };
    if (auto* clipboard = GetClipboard()) recorder_->Attach(history_.get(), clipboard, "desktop", 10);

    UltraDesktopClipboardPanel::Actions actions;
    actions.copy = [this](int64_t id) { CopyHistoryEntry(id); };
    actions.edit = [this](int64_t id) { OpenClipboardApplication({"--edit", std::to_string(id)}); };
    actions.openApplication = [this](const std::string& text) {
        if (text.empty()) OpenClipboardApplication({});
        else OpenClipboardApplication({"--search", text});
    };
    clipboardPanel_ = std::make_shared<UltraDesktopClipboardPanel>(history_.get(), std::move(actions));
}

void UltraDesktopWindow::CheckClipboardHistory() {
    if (!history_) return;
    if (recorder_) recorder_->Tick();
    // Changes from another process (UltraClipboard): once a second.
    if (++ticksSinceHistoryCheck_ >= 4) {
        ticksSinceHistoryCheck_ = 0;
        const uint64_t generation = history_->GetGeneration();
        if (generation != historyGeneration_) {
            historyGeneration_ = generation;
            const bool paused = history_->GetPolicy().recordingPaused;
            if (paused != clipboardPaused_) {
                clipboardPaused_ = paused;
                UpdateClipboardButton();
            }
            if (clipboardPanel_) clipboardPanel_->Refresh();
        }
    }
    // Removals past their undo window are finished once a minute.
    if (++ticksSincePrune_ >= 240) {
        ticksSincePrune_ = 0;
        history_->Prune();
    }
}

void UltraDesktopWindow::ToggleClipboardPanel(bool besideButton) {
    if (!clipboardPanel_ || !at_->window) return;
    if (clipboardPanel_->IsOpen()) {
        const bool elsewhere = clipboardScreen_.x != usedArea_.x || clipboardScreen_.y != usedArea_.y;
        clipboardPanel_->Close();
        // Asked for on another screen than it is open on: there it goes,
        // once its window has.
        if (elsewhere) {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([this, besideButton, area = usedArea_, screen = std::weak_ptr<DeskScreen>(at_)]() {
                    if (!clipboardPanel_ || clipboardPanel_->IsOpen()) return;
                    at_ = ScreenOf(screen);
                    usedArea_ = area;
                    ToggleClipboardPanel(besideButton);
                });
            }
        }
        return;
    }
    // The window the paste goes to: the focused one for the shortcut, the last
    // focused one of another program when the bar was clicked.
    UltraDesktopClipboardPanel::Target target;
    const uint64_t active = UltraCanvasDesktopShell::GetActiveWindow();
    const DesktopWindowInfo* pasteWindow = nullptr;
    const std::vector<DesktopWindowInfo> windows = UltraCanvasDesktopShell::ListWindows();
    for (const DesktopWindowInfo& w : windows) {
        if (w.id == active && w.appClass != "UltraDesktop") pasteWindow = &w;
    }
    for (const DesktopWindowInfo& w : windows) {
        if (!pasteWindow && w.id == lastPasteWindow_) pasteWindow = &w;
    }
    if (pasteWindow) {
        lastPasteWindow_ = pasteWindow->id;
        target = PasteTargetFor(*pasteWindow, Applications());
    }
    // On the desktop's own monitor: beside the button, or centred for the shortcut.
    clipboardScreen_ = besideButton ? at_->area : usedArea_;
    clipboardPanel_->SetScreenArea(clipboardScreen_.x, clipboardScreen_.y, clipboardScreen_.width,
                                   clipboardScreen_.height);
    clipboardPanel_->SetParentWindow(at_->window.get());
    if (besideButton && at_->clipboardButton) {
        const Point2Di corner = CornerBeside(at_->clipboardButton->GetBoundsInWindow(), 8, clipboardPanel_->Width(),
                                             clipboardPanel_->Height());
        clipboardPanel_->Open(corner.x, corner.y, std::move(target));
    } else {
        clipboardPanel_->Open(-1, -1, std::move(target));
    }
}

void UltraDesktopWindow::CopyHistoryEntry(int64_t entryId) {
    auto* clipboard = GetClipboard();
    if (!history_ || !clipboard) return;
    std::vector<ClipboardFormat> formats;
    if (!history_->ReadFormats(entryId, formats) || !RestoreToClipboard(*clipboard, formats)) {
        UltraCanvasAlert::Error(Tr("This copy can no longer be read from the clipboard history."), Tr("Clipboard"),
                                nullptr, at_->window.get());
        return;
    }
    history_->MarkUsed(entryId);
}

void UltraDesktopWindow::OpenClipboardApplication(const std::vector<std::string>& arguments) {
    std::string error;
    if (UltraCanvasDesktopShell::LaunchProgram("UltraClipboard", arguments, &error)) return;
    UltraCanvasAlert::Error(TrF("UltraClipboard could not be started: {0}", error), Tr("Clipboard"), nullptr, at_->window.get());
}

void UltraDesktopWindow::SetClipboardRecording(bool on) {
    if (!history_) return;
    ClipboardHistoryPolicy policy = history_->GetPolicy();
    policy.recordingPaused = !on;
    history_->SetPolicy(policy);
    clipboardPaused_ = !on;
    historyGeneration_ = history_->GetGeneration();
    UpdateClipboardButton();
    if (clipboardPanel_) clipboardPanel_->Refresh();
}

// UltraClipboard's own icon in its colours while the history records; while
// recording is paused the bar's crossed-out glyph, in the bar's ink, says it.
void UltraDesktopWindow::UpdateClipboardButton() {
    ForEachScreen([this]() { UpdateClipboardButtonHere(); });
}

void UltraDesktopWindow::UpdateClipboardButtonHere() {
    if (!at_->clipboardButton) return;
    at_->clipboardButton->SetIcon(clipboardPaused_ ? IconPath("clipboard-paused.svg")
                                               : AppIconPath("UltraClipboard.svg"));
    at_->clipboardButton->SetUseIconAsMask(clipboardPaused_);
    const std::string keys = ShortcutText("clipboard");
    if (keys.empty()) {
        at_->clipboardButton->SetTooltip(clipboardPaused_
                ? Tr("UltraClipboard: the clipboard history - recording is paused")
                : Tr("UltraClipboard: the clipboard history"));
    } else {
        at_->clipboardButton->SetTooltip(clipboardPaused_
                ? TrF("UltraClipboard: the clipboard history - recording is paused ({0}: the quick panel)", keys)
                : TrF("UltraClipboard: the clipboard history ({0}: the quick panel)", keys));
    }
}

void UltraDesktopWindow::UpdateSnipTooltipHere() {
    if (!at_->organiser) return;
    auto button = std::dynamic_pointer_cast<UltraCanvasButton>(at_->organiser->GetWidget("screenshot"));
    if (!button) return;
    const std::string keys = ShortcutText("snip");
    button->SetTooltip(keys.empty() ? Tr("Snip: a picture or a video of the screen")
                                    : TrF("Snip: a picture or a video of the screen ({0})", keys));
}

void UltraDesktopWindow::ShowClipboardButtonMenu(int windowX, int windowY) {
    if (!at_->window || !history_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("ClipboardButtonMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Tr("Clipboard history")));
    popupMenu_->AddItem(MenuItemData::Action(clipboardPaused_ ? Tr("Resume recording") : Tr("Pause recording"),
                                             [this]() { SetClipboardRecording(clipboardPaused_); }));
    popupMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Quick panel"), ShortcutText("clipboard"),
                                                         OnThisScreen([this]() { ToggleClipboardPanel(true); })));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Clear history\xE2\x80\xA6"), [this]() {
        UltraCanvasAlert::Confirm(Tr("Remove every entry from the clipboard history? Pinned entries stay."),
                                  Tr("Clear clipboard history"), [this](bool yes) {
                                      if (!yes || !history_) return;
                                      history_->Clear(false);
                                      if (clipboardPanel_) clipboardPanel_->Refresh();
                                  }, at_->window.get());
    }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(ToolbarMenuX(windowX, 250), windowY), *at_->window, settings);
}

} // namespace UltraDesktop

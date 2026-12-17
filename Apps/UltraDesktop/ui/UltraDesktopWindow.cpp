// Apps/UltraDesktop/ui/UltraDesktopWindow.cpp
// The desktop window: bars, wallpaper, and the live data behind the items.
// See the header for the shape; the comments here say why each piece is
// wired the way it is.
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
// Version: 0.5.1 - the desktop on the primary monitor (area_), the others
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
#include "UltraDesktopAppStarter.h"
#include "UltraDesktopCategoryBoard.h"
#include "UltraDesktopClipboardPanel.h"
#include "UltraDesktopClockPanel.h"
#include "UltraDesktopDesktopIcons.h"
#include "UltraDesktopPanelTheme.h"
#include "UltraDesktopStickerboard.h"
#include "UltraDesktopTasksWindow.h"
#include "UltraDesktopVolumePanel.h"
#include "UltraDesktopTrafficPanel.h"
#include "UltraDesktopTrayPanel.h"
#include "UltraDesktopWifiPanel.h"
#include "UltraDesktopBluetoothPanel.h"
#include "UltraDesktopDevicePanel.h"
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
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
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
constexpr int   kInfoPanelWidth = 48;   // the right bar: icons only, labels are tooltips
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
const char* const kInfoFoldOrder[] = {"keyboard", "vpn", "usb", "upload", "tasks", "download", "lan",
                                      "mail", "chat", "notifications", "battery", "bluetooth", "webcam", "mic", "speaker", "wifi"};
constexpr int   kClockHeight    = 68;   // the face (48) over the date line
constexpr int   kClockFaceBox   = 66;   // the gauge's box: its face lands at the top, 48 px across
constexpr int   kDigitalClockHeight = 30;   // the digital clock's time line
constexpr int   kPollsPerSpeakerRead = 5;   // the loudspeaker every 10 s
// The desktop's own picture, and the framework's for a package without it.
const char* const kDefaultWallpaper  = "media/images/desktop/ULTRA OS A.avif";
const char* const kFallbackWallpaper = "media/images/landscape.jpg";
// The "dock" layout (DesktopSettings::layout): a strip along the top, as
// thick as a horizontal taskbar, and a dock floating over the wallpaper's foot.
constexpr int   kStripHeight    = kBarThickness;
constexpr int   kDockHeight     = 64;
constexpr int   kDockButton     = 48;
constexpr int   kDockIcon       = 32;
constexpr int   kDockMargin     = 12;   // from the dock to the screen's bottom edge
constexpr float kDockRadius     = 16;
constexpr float kDockPadEnds    = 8;    // above and below the dock's items
constexpr float kDockPadSides   = 6;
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
constexpr int   kNoticeTicks    = 20;   // notices re-read every 5 s
constexpr int   kScreenshotTicks = 12;  // the "saved" marker stays 3 s
constexpr int   kDevicePollSeconds = 2;
constexpr unsigned kStartupProgramsDelayMs = 3000;   // "start with the desktop", after the desktop
constexpr unsigned kAppListPreloadDelayMs = 5000;    // the Apps window's list, read ahead
constexpr uint64_t kActivityBytesPerPoll = 4096;   // below this a link is idle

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
constexpr const char* kInfoBarSettingsPage = "desktop/info-bar";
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
    const char* logo;   // the ULTRA OS logo drawn for this ground
};

namespace {
const BarPalette kDarkBars{
    Color(74, 74, 74, 255),    Color(20, 20, 20, 255),    Color(110, 110, 110, 255),
    Color(150, 150, 150, 255), Color(255, 255, 255, 255), Color(120, 120, 120, 255),
    Color(0, 0, 0, 255),       Color(255, 255, 255, 255), Color(255, 255, 255, 140),
    "ultraos-logo-text-dark.png"};
const BarPalette kLightBars{
    Color(218, 218, 222, 255), Color(244, 244, 246, 255), Color(196, 196, 202, 255),
    Color(170, 176, 190, 255), Color(32, 32, 36, 255),    Color(160, 160, 166, 255),
    Color(250, 250, 250, 255), Color(20, 20, 20, 255),    Color(20, 20, 20, 140),
    "ultraos-logo-text-light.png"};
} // namespace

const BarPalette& UltraDesktopWindow::Bars() const {
    return settings_.theme == "light" ? kLightBars : kDarkBars;
}

// ===== LIFETIME =====

UltraDesktopWindow::UltraDesktopWindow() = default;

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
    appsShortcut_.Stop();
    lockShortcut_.Stop();
    snipShortcut_.Stop();
    switchShortcut_.Stop();
    switchBackShortcut_.Stop();
    clipboardShortcut_.Stop();
    StopPreviewTimers();
    previews_.reset();
    switcher_.reset();
    clipboardPanel_.reset();
    clockPanel_.reset();
    weatherPanel_.reset();
    if (widgetWindow_) {
        widgetWindow_->onWindowClosed = nullptr;
        widgetWindow_->Close();
    }
    widgetBoard_.reset();
    widgetWindow_.reset();
    if (widgetHub_ && widgetListener_) widgetHub_->RemoveListener(widgetListener_);
    widgetHub_.reset();
    volumePanel_.reset();
    trafficPanel_.reset();
    wifiPanel_.reset();
    if (boardWindow_) {
        boardWindow_->onWindowClosed = nullptr;
        boardWindow_->Close();
    }
    categoryBoard_.reset();
    boardWindow_.reset();
    bluetoothPanel_.reset();
    devicePanels_.clear();
    if (recorder_) recorder_->Detach();
    if (uiTimer_ != 0) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(uiTimer_);
    }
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

    // Several monitors: the primary carries the bars, and the others get
    // wallpaper windows (CoverOtherScreens). One window across the whole
    // X11 root put the bars on the far edges of the two monitors, and into
    // the dead area where the shorter one ended. One monitor, or a platform
    // that tells none apart: the screen as it is.
    bool oneOfSeveral = false;
    area_ = DesktopAreaNow(oneOfSeveral);
    window_ = CreateDesktopWindow(area_, oneOfSeveral);
    if (!window_) return false;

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
    StartDesktopShortcuts();
    StartSnipShortcut();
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
    if (window_) window_->Show();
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
        if (fs::is_regular_file(PathFromUtf8(settings_.wallpaper), ec)) return settings_.wallpaper;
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

void UltraDesktopWindow::LoadWallpaper(UltraCanvasImageElement& wallpaper) const {
    const std::string path = WallpaperPath();
    if (wallpaper.LoadFromFile(path)) return;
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

void UltraDesktopWindow::BuildLayout() {
    if (root_) {
        window_->RemoveChild(root_);
        root_.reset();
    }
    HidePreviews();
    runningGroups_.clear();
    runningTitles_.clear();
    // The tray icons live on the info panel, which is built anew.
    trayIcons_.clear();
    trayTooltips_.clear();
    trayMenus_.clear();
    if (trayPanel_ && trayPanel_->IsOpen()) trayPanel_->Close();   // its button goes with the panel
    if (trayHost_.IsRunning()) trayDirty_.store(true);
    running_.reset();
    organiser_.reset();
    desktopBar_.reset();
    info_.reset();
    infoRows_.reset();
    dock_.reset();
    dockLeft_ = -1.0f;
    dockRunningWidth_ = -1.0f;
    clock_.reset();
    clockTime_.reset();
    clockDate_.reset();
    clockStamp_.clear();
    weatherItem_.reset();
    weatherIcon_.reset();
    weatherTemperature_.reset();
    weatherStamp_.clear();
    windowsDirty_.store(true);
    haveLastActivity_ = false;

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
    if (clockPanel_ && clockPanel_->IsOpen()) clockPanel_->Close();
    if (volumePanel_ && volumePanel_->IsOpen()) volumePanel_->Close();
    if (trafficPanel_ && trafficPanel_->IsOpen()) trafficPanel_->Close();
    if (wifiPanel_ && wifiPanel_->IsOpen()) wifiPanel_->Close();
    if (weatherPanel_ && weatherPanel_->IsOpen()) weatherPanel_->Close();
    // The board takes the theme of the bars, the place and the units.
    if (widgetBoard_) widgetBoard_->Sync();

    root_ = CreateContainer("Desktop", 0, 0, 0, 0);
    root_->SetBackgroundColor(Bars().inset);

    if (DockLayout()) BuildDockLayout();
    else if (PanelLayout()) BuildPanelLayout();
    else BuildBarsLayout();

    // The root is sized to the window explicitly (a percentage would resolve
    // against nothing: the window's children are laid out from their own
    // size) and follows every resize.
    window_->AddChild(root_);
    int width = 0, height = 0;
    window_->GetWindowSize(width, height);
    LayoutForSize(static_cast<float>(width), static_cast<float>(height));
    window_->onWindowResize = [this](int w, int h) {
        LayoutForSize(static_cast<float>(w), static_cast<float>(h));
    };
    ReserveBarEdges();
    PlaceNotifications();
}

// ===== THE LAYOUTS =====

bool UltraDesktopWindow::DockLayout() const {
    return settings_.layout == "dock";
}

bool UltraDesktopWindow::PanelLayout() const {
    return settings_.layout == "panel";
}

// "bars": the taskbar on its edge and the right bar.
void UltraDesktopWindow::BuildBarsLayout() {
    const TaskbarEdge edge = settings_.taskbarEdge;
    auto taskbar  = BuildTaskbar(edge == TaskbarEdge::Left);
    auto rightBar = BuildRightBar();
    workArea_ = BuildWorkArea();

    if (edge == TaskbarEdge::Left) {
        // [taskbar] [work area] [right bar]
        root_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        workArea_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f)
                             .SetFlexBasis(CSSLayout::Dimension::Px(0));
        root_->AddChild(taskbar);
        root_->AddChild(workArea_);
        root_->AddChild(rightBar);
    } else {
        // [top taskbar] / [work area | right bar] / [bottom taskbar]
        root_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        auto middle = CreateContainer("Middle", 0, 0, 0, 0);
        middle->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        middle->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f)
                          .SetFlexBasis(CSSLayout::Dimension::Px(0));
        workArea_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f)
                             .SetFlexBasis(CSSLayout::Dimension::Px(0));
        middle->AddChild(workArea_);
        middle->AddChild(rightBar);
        if (edge == TaskbarEdge::Top) root_->AddChild(taskbar);
        root_->AddChild(middle);
        if (edge == TaskbarEdge::Bottom) root_->AddChild(taskbar);
    }
}

// "dock": a strip along the top with the ULTRA OS settings, the organiser,
// the info panel and the clock; the Applications button, the running
// applications and the pins on a dock floating over the wallpaper's foot.
void UltraDesktopWindow::BuildDockLayout() {
    root_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    auto strip = CreateContainer("Strip", 0, 0, 0, 0);
    strip->SetBackgroundColor(Bars().bar);
    strip->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kStripHeight));
    strip->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    strip->layoutItem.SetFlexShrink(0.0f);

    // The logo fills its button, so the wave after it keeps its distance:
    // no tuck on this side.
    strip->AddChild(BuildSystemGroup(false, false));
    auto wave1 = CreateWaveSeparator("Strip.Wave1", false, Bars().bar, Bars().inset, kWaveLength);
    wave1->SetFlipped(true);
    strip->AddChild(wave1);

    organiser_ = BuildOrganiserGroup(false, false);
    strip->AddChild(organiser_);
    auto wave2 = CreateWaveSeparator("Strip.Wave2", false, Bars().inset, Bars().bar, kWaveLength);
    TuckAgainstWave(organiser_, wave2, false, true);
    strip->AddChild(wave2);

    // The info panel takes what is left and keeps to the right, beside the
    // clock; what does not fit folds into its chevron's menu.
    info_ = BuildInfoGroup(false, false);
    info_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    strip->AddChild(info_);
    if (settings_.widgets.weatherOnBar) strip->AddChild(BuildWeatherItem(true));
    strip->AddChild(BuildFlatClock(false));
    ApplySpeaker();

    workArea_ = BuildWorkArea();
    workArea_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    root_->AddChild(strip);
    root_->AddChild(workArea_);

    // The dock: out of the work area's flow, over the wallpaper and the
    // notes, kDockMargin above the foot; PlaceDock centres it. Its two ends
    // are the dock's own rounded ground, the running applications the band
    // carved in between the waves.
    dock_ = CreateContainer("Dock", 0, 0, 0, 0);
    dock_->SetBackgroundColor(Bars().bar);
    dock_->SetBorderRadius(kDockRadius);
    dock_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kDockHeight));
    dock_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    if (!dock_->layoutItem.position) dock_->layoutItem.position = CSSLayout::Position();
    dock_->layoutItem.position->left = CSSLayout::Dimension::Px(0);
    dock_->layoutItem.position->bottom = CSSLayout::Dimension::Px(kDockMargin);
    dock_->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);

    const float reach = static_cast<float>(kDockButton - kDockIcon) / 2.0f - kWaveGap;
    auto apps = MakeGroup("Dock.Apps", false, false, true);
    AddBarButton(apps, "apps", Tr("Applications"), IconPath("apps.svg"), [this]() { OpenAppStarter(); });
    SizeGroupItems(apps, kDockButton, kDockIcon);
    dock_->AddChild(apps);
    auto wave3 = CreateWaveSeparator("Dock.Wave1", false, Bars().bar, Bars().inset, kWaveLength);
    wave3->SetFlipped(true);
    TuckAgainstWave(apps, wave3, false, true, reach, kDockPadEnds, kDockPadSides);
    dock_->AddChild(wave3);

    running_ = BuildRunningGroup(false);
    running_->SetPadding(kDockPadEnds, kDockPadSides);
    running_->layoutItem.SetFlexShrink(0.0f);
    dock_->AddChild(running_);
    auto wave4 = CreateWaveSeparator("Dock.Wave2", false, Bars().inset, Bars().bar, kWaveLength);
    dock_->AddChild(wave4);

    auto pinned = BuildPinnedGroup(false, true);
    SizeGroupItems(pinned, kDockButton, kDockIcon);
    TuckAgainstWave(pinned, wave4, false, false, reach, kDockPadEnds, kDockPadSides);
    dock_->AddChild(pinned);
    dockPinnedCount_ = pinned->GetItemCount();
    workArea_->AddChild(dock_);
    PlaceDock();
}

// The dock's length follows its running applications. Its place is worked
// out from what it holds, not read back after a layout pass, so it is
// centred in the same frame an application joins or leaves it. A dock that
// would be wider than the screen gives its running band what is left, and
// the band scrolls (FitRunningButtons moves the buttons together first).
void UltraDesktopWindow::PlaceDock() {
    if (!dock_ || !workArea_ || !running_) return;
    const float room = workArea_->GetWidth();
    if (room <= 0) return;   // not laid out yet
    const float reach = static_cast<float>(kDockButton - kDockIcon) / 2.0f - kWaveGap;
    const auto items = [](int count) {
        return count > 0 ? count * static_cast<float>(kDockButton) + (count - 1) * kBarSpacing : 0.0f;
    };
    // [side|Applications] wave [side|running|side] wave [pins|side], each
    // wave tucked `reach` over the button next to it.
    const float ends = kDockPadSides + items(1) + items(dockPinnedCount_) + kDockPadSides;
    const float waves = 2.0f * (kWaveLength - reach);
    float running = 2.0f * kDockPadSides + items(running_->GetItemCount());
    const float most = room - 2.0f * kDockMargin - ends - waves;
    const bool capped = running > most;
    if (capped) running = std::max(most, static_cast<float>(kDockButton));
    const float wanted = capped ? running : -1.0f;
    if (wanted != dockRunningWidth_) {
        dockRunningWidth_ = wanted;
        if (capped) running_->SetElementSize(CSSLayout::Dimension::Px(running), CSSLayout::Dimension::Auto());
        else running_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    }
    const float left = std::max(0.0f, std::floor((room - (ends + waves + running)) / 2.0f));
    if (left == dockLeft_ && wanted == dockRunningWidth_) return;
    dockLeft_ = left;
    dock_->layoutItem.position->left = CSSLayout::Dimension::Px(left);
    workArea_->InvalidateLayout();
    workArea_->RequestRedraw();
}

// "panel": one panel on the left that says what the bars' icons only show -
// the running applications as rows with their windows' titles, the main
// services (Wi-Fi, Bluetooth, loudspeaker, battery) with their values.
void UltraDesktopWindow::BuildPanelLayout() {
    root_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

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
    header->AddChild(BuildFlatClock(true));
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
    organiser_ = BuildOrganiserGroup(false, true);
    organiser_->SetPadding(0);
    if (desktopBar_) {
        desktopBar_->SetPadding(0);
        const int count = std::max(1, desktopCount_);
        const float width = std::floor((kPanelRowWidth - (count - 1) * kBarSpacing) / count);
        for (const auto& item : desktopBar_->GetItems()) {
            if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item)) {
                button->SetElementSize(Size2Df(width, static_cast<float>(kPanelRowHeight)));
            }
        }
        desktops->AddChild(desktopBar_);
    }
    desktops->AddChild(organiser_);
    panel->AddChild(desktops);

    // The running applications: rows, taking what the panel has left.
    auto runningBlock = block("Panel.Running", Tr("Running"));
    runningBlock->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    running_ = BuildRunningGroup(true);
    running_->SetPadding(0);
    {
        ToolbarAppearance look = running_->GetAppearance();
        look.itemSpacing = 2.0f;
        look.centerIcons = false;
        running_->SetAppearance(look);
    }
    running_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    runningBlock->AddChild(running_);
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
    info_ = BuildInfoGroup(false, true);
    info_->SetPadding(0);
    info_->layoutItem.SetFlexShrink(0.0f);
    if (infoRows_) {
        infoRows_->SetPadding(0);
        infoRows_->layoutItem.SetFlexShrink(0.0f);
        panel->AddChild(infoRows_);
    }
    panel->AddChild(info_);
    ApplySpeaker();

    workArea_ = BuildWorkArea();
    workArea_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    root_->AddChild(panel);
    root_->AddChild(workArea_);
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
    if (!infoRows_) return;
    for (const auto& item : infoRows_->GetItems()) {
        auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item);
        if (!button) continue;
        const std::string words = ShortenWords(button->GetTooltip(), kPanelLabelBytes);
        if (button->GetText() != words) button->SetText(words);
    }
}

// The toolbar an info item is on: the rows of the panel layout for the
// services it spells out, else the info panel itself.
UltraCanvasToolbar* UltraDesktopWindow::InfoBar(const std::string& id) const {
    if (infoRows_ && infoRows_->GetItemIndex(id) >= 0) return infoRows_.get();
    return info_.get();
}

std::shared_ptr<UltraCanvasUIElement> UltraDesktopWindow::InfoWidget(const std::string& id) const {
    UltraCanvasToolbar* bar = InfoBar(id);
    return bar ? bar->GetWidget(id) : nullptr;
}

// A panel of the bars opens beside the item it belongs to, on the side the
// layout has room on: left of the right bar, under the top strip, right of
// the panel. `lift`: how far above the item its top goes, beside a bar.
void UltraDesktopWindow::OpenBeside(UltraDesktopPopupPanel& panel, const Rect2Df& anchor, float lift) {
    if (!window_) return;
    panel.SetScreenArea(area_.x, area_.y, area_.width, area_.height);
    panel.SetParentWindow(window_.get());
    if (DockLayout()) {
        panel.Open(ScreenX(anchor.x + anchor.width), ScreenY(anchor.y + anchor.height + 8));
    } else if (PanelLayout()) {
        panel.Open(ScreenX(static_cast<float>(kPanelWidth) + 10) + window_->LogicalToPhysical(panel.Width()),
                   ScreenY(anchor.y - lift));
    } else {
        panel.Open(ScreenX(anchor.x - 10), ScreenY(anchor.y - lift));
    }
}

void UltraDesktopWindow::ReserveBarEdges() {
    if (!window_) return;
    // The taskbar's edge and the right bar, in the physical pixels the window
    // manager measures in. Through the module, so the desktop never touches
    // the window system itself.
    const auto physical = [this](int logical) { return window_->LogicalToPhysical(logical); };
    const uint64_t id = NativeHandleId(window_->GetNativeHandle());
    if (DockLayout()) {
        // The strip above, the dock and its margins below.
        UltraCanvasDesktopShell::ReserveScreenEdges(id, 0, 0, physical(kStripHeight),
                                                    physical(kDockHeight + 2 * kDockMargin));
        return;
    }
    if (PanelLayout()) {
        UltraCanvasDesktopShell::ReserveScreenEdges(id, physical(kPanelWidth), 0, 0, 0);
        return;
    }
    const int taskbar = physical(kBarThickness);
    const int right = physical(kInfoPanelWidth);
    const TaskbarEdge edge = settings_.taskbarEdge;
    UltraCanvasDesktopShell::ReserveScreenEdges(
            id,
            edge == TaskbarEdge::Left ? taskbar : 0,
            right,
            edge == TaskbarEdge::Top ? taskbar : 0,
            edge == TaskbarEdge::Bottom ? taskbar : 0);
}

void UltraDesktopWindow::LayoutForSize(float width, float height) {
    if (!root_ || !window_) return;
    root_->SetElementAbsolutePosition(Point2Df(0, 0));
    root_->SetElementSize(Size2Df(std::max(1.0f, width), std::max(1.0f, height)));
    root_->InvalidateLayout();
    window_->AddDirtyRectangle(Rect2Di(0, 0, static_cast<int>(width), static_cast<int>(height)));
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

// Fills the bar it is in, scrolls when full, drag to reorder.
std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::BuildRunningGroup(bool vertical) {
    auto running = MakeGroup("Taskbar.Running", vertical, true);
    running->SetOverflowMode(ToolbarOverflowMode::Scroll);
    running->EnableItemReordering(true);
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
        pinnedBar_ = pinned;
    } else {
        AddBarButton(pinned, "filer", "UltraFiler", IconPath("ultrafiler.svg"),
                     [this]() { OpenFiler(); });
        pinnedBar_.reset();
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
                                        window_.get());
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
    pinsBar_ = pinned;
    pinBadges_.clear();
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
    running_ = BuildRunningGroup(vertical);
    running_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    bar->AddChild(running_);

    auto wave2 = CreateWaveSeparator("Taskbar.Wave2", vertical, Bars().inset, Bars().bar, kWaveLength);
    bar->AddChild(wave2);

    // 3. Pinned.
    auto pinned = BuildPinnedGroup(vertical);
    TuckAgainstWave(pinned, wave2, vertical, false);
    bar->AddChild(pinned);
    return bar;
}

// ===== THE CLOCK =====

std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildClock() {
    // White on black (black on white in the light theme), at the top of the
    // right bar, in the display type the person chose on its right-click
    // menu (DesktopSettings::clockStyle).
    const std::string& style = settings_.clockStyle;
    const bool analog = style == "analog" || style == "analog-date";
    const bool withDate = style == "analog-date" || style == "digital-date";
    const int height = analog ? (withDate ? kClockHeight : kClockFaceBox - 14)
                              : (withDate ? kDigitalClockHeight + 14 : kDigitalClockHeight);

    auto clock = CreateContainer("Clock", 0, 0, 0, 0);
    clock->SetBackgroundColor(Bars().clockBack);
    clock->SetElementSize(CSSLayout::Dimension::Px(kInfoPanelWidth), CSSLayout::Dimension::Px(height));
    clock->layoutItem.SetFlexShrink(0.0f);
    clock->SetTooltip(TodayInWords());

    // A left click opens the clock panel; a right click offers the display
    // types.
    const auto onClick = [this](const UCEvent& event) {
        if (event.type != UCEventType::MouseDown) return false;
        if (event.button == UCMouseButton::Left) {
            OpenClockPanel();
            return true;
        }
        if (event.button == UCMouseButton::Right) {
            ShowClockMenu(event.pointerWindow.x, event.pointerWindow.y);
            return true;
        }
        return false;
    };
    const auto place = [](UltraCanvasUIElement& element, float top, float elementHeight) {
        if (!element.layoutItem.position) element.layoutItem.position = CSSLayout::Position();
        element.layoutItem.position->left = CSSLayout::Dimension::Px(0);
        element.layoutItem.position->top = CSSLayout::Dimension::Px(top);
        element.layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
        element.SetElementSize(Size2Df(static_cast<float>(kInfoPanelWidth), elementHeight));
    };

    float dateTop = 0;
    if (analog) {
        // The gauge element's analog clock, which ticks on a timer of its
        // own: its face at the top of its box, the value zone below empty -
        // the date goes there.
        clock_ = CreateGaugeDiagramElement("ClockFace", 0, 0, static_cast<float>(kInfoPanelWidth),
                                           static_cast<float>(kClockFaceBox));
        clock_->SetMode(GaugeMode::AnalogClock);
        clock_->SetShowLabels(false);
        clock_->SetBackgroundColor(Bars().clockBack);
        clock_->SetClockHandColor(Bars().clockInk);
        clock_->SetClockTickColor(Bars().clockTicks);
        place(*clock_, 0, static_cast<float>(kClockFaceBox));
        clock_->SetEventCallback(onClick);
        clock->AddChild(clock_);
        dateTop = 50;
    } else {
        const bool seconds = style == "digital-seconds";
        clockTime_ = CreateLabel("ClockTime", 0, 0, static_cast<float>(kInfoPanelWidth),
                                 static_cast<float>(kDigitalClockHeight), TimeNow(seconds));
        // As large as fits the bar's 48 px: "21:50" at 13 px bold,
        // "21:50:33" at 9.5.
        clockTime_->SetFontSize(seconds ? 9.5f : 13.0f);
        clockTime_->SetFontWeight(FontWeight::Bold);
        clockTime_->SetPadding(0);
        clockTime_->SetTextColor(Bars().clockInk);
        clockTime_->SetAlignment(TextAlignment::Center);
        place(*clockTime_, 0, static_cast<float>(kDigitalClockHeight));
        clockTime_->SetEventCallback(onClick);
        clock->AddChild(clockTime_);
        dateTop = static_cast<float>(kDigitalClockHeight) - 4;
    }

    if (withDate) {
        clockDate_ = CreateLabel("ClockDate", 0, 0, static_cast<float>(kInfoPanelWidth), 16, TodayShort());
        clockDate_->SetFontSize(9.0f);
        clockDate_->SetPadding(0);
        clockDate_->SetTextColor(Bars().clockInk);
        clockDate_->SetAlignment(TextAlignment::Center);
        place(*clockDate_, dateTop, 16);
        clockDate_->SetEventCallback(onClick);
        clock->AddChild(clockDate_);
    }
    clockStamp_.clear();
    UpdateClock();
    return clock;
}

// The words change once a minute (the digital clock with seconds once a
// second); the analog face redraws itself every second.
// The clock of the dock and panel layouts: the time over the date, white on
// black, in a box at the strip's end or in the panel's head. The analog
// styles show here as the digital ones (the face needs the right bar's box).
std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildFlatClock(bool inPanel) {
    const std::string& style = settings_.clockStyle;
    const bool seconds = style == "digital-seconds";
    const bool withDate = style == "analog-date" || style == "digital-date";
    const float width = inPanel ? 92.0f : 84.0f;
    const float height = inPanel ? 44.0f : static_cast<float>(kStripHeight);

    auto clock = CreateContainer("Clock", 0, 0, 0, 0);
    clock->SetBackgroundColor(Bars().clockBack);
    if (inPanel) clock->SetBorderRadius(8);
    clock->SetElementSize(CSSLayout::Dimension::Px(width), CSSLayout::Dimension::Px(height));
    clock->layout.SetFlexColumn()
            .SetFlexAlignItems(CSSLayout::AlignItems::Stretch)
            .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    clock->layoutItem.SetFlexShrink(0.0f);
    clock->SetTooltip(TodayInWords());

    const auto onClick = [this](const UCEvent& event) {
        if (event.type != UCEventType::MouseDown) return false;
        if (event.button == UCMouseButton::Left) {
            OpenClockPanel();
            return true;
        }
        if (event.button == UCMouseButton::Right) {
            ShowClockMenu(event.pointerWindow.x, event.pointerWindow.y);
            return true;
        }
        return false;
    };
    clockTime_ = CreateLabel("ClockTime", 0, 0, width, 20, TimeNow(seconds));
    clockTime_->SetFontSize(seconds ? 13.0f : 15.0f);
    clockTime_->SetFontWeight(FontWeight::Bold);
    clockTime_->SetPadding(0);
    clockTime_->SetTextColor(Bars().clockInk);
    clockTime_->SetAlignment(TextAlignment::Center);
    clockTime_->SetEventCallback(onClick);
    clockTime_->layoutItem.SetFlexShrink(0.0f);
    clock->AddChild(clockTime_);
    if (withDate) {
        clockDate_ = CreateLabel("ClockDate", 0, 0, width, 14, TodayShort());
        clockDate_->SetFontSize(9.5f);
        clockDate_->SetPadding(0);
        clockDate_->SetTextColor(Bars().clockInk);
        clockDate_->SetAlignment(TextAlignment::Center);
        clockDate_->SetEventCallback(onClick);
        clockDate_->layoutItem.SetFlexShrink(0.0f);
        clock->AddChild(clockDate_);
    }
    clockStamp_.clear();
    UpdateClock();
    return clock;
}

void UltraDesktopWindow::UpdateClock() {
    if (!clock_ && !clockTime_) return;
    const bool seconds = settings_.clockStyle == "digital-seconds";
    const std::string stamp = TimeNow(seconds);
    if (stamp == clockStamp_) return;
    clockStamp_ = stamp;
    const std::string words = TodayInWords() + ", " + TimeNow();
    if (clock_) clock_->SetTooltip(words);
    if (clockTime_) {
        clockTime_->SetText(stamp);
        clockTime_->SetTooltip(words);
    }
    if (clockDate_) {
        clockDate_->SetTooltip(words);
        clockDate_->SetText(TodayShort());
    }
}

void UltraDesktopWindow::ShowClockMenu(int windowX, int windowY) {
    if (!window_) return;
    struct Choice {
        const char* style;
        std::string label;
    };
    // Built on each call: Tr needs literal keys and the language in use now.
    const Choice kChoices[] = {
        {"analog-date", Tr("Analog clock with the date")},
        {"analog", Tr("Analog clock")},
        {"digital-date", Tr("Digital clock with the date")},
        {"digital", Tr("Digital clock")},
        {"digital-seconds", Tr("Digital clock with seconds")},
    };
    popupMenu_ = std::make_shared<UltraCanvasMenu>("ClockMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Tr("Clock")));
    for (const Choice& choice : kChoices) {
        const std::string style = choice.style;
        popupMenu_->AddItem(MenuItemData::Radio(choice.label, 1, settings_.clockStyle == style, [this, style]() {
            if (settings_.clockStyle == style) return;
            settings_.clockStyle = style;
            SaveSettings();
            BuildLayout();
            RefreshDesktops();
        }));
    }
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Calendar and clock..."), [this]() { OpenClockPanel(); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

void UltraDesktopWindow::ShowBatteryMenu(int windowX, int windowY) {
    if (!window_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("BatteryMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(InfoItemHeader("battery"));
    popupMenu_->AddItem(MenuItemData::Checkbox(Tr("Show the percentage"), settings_.batteryPercent, [this](bool on) {
        SetBatteryPercentShown(on);
    }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Battery details..."), [this]() { OpenDevicePanel("battery"); }));
    // The two warning levels are UOS-Settings' (Desktop).
    popupMenu_->AddItem(MenuItemData::Action(Tr("Battery warnings..."), [this]() { OpenSystemSettings("desktop"); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    AddInfoBarItems(*popupMenu_);
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX - 250, windowY), *window_, settings);
}

void UltraDesktopWindow::SetBatteryPercentShown(bool shown) {
    if (settings_.batteryPercent == shown) return;
    settings_.batteryPercent = shown;
    SaveSettings();
    // At once, from the level last read, rather than at the next reading.
    if (haveLastActivity_) ApplyBattery(lastActivity_);
    else if (info_ && !shown) InfoBar("battery")->ClearItemBadge("battery");
}

void UltraDesktopWindow::OpenClockPanel() {
    if (!window_) return;
    if (!clockPanel_) clockPanel_ = std::make_shared<UltraDesktopClockPanel>();
    if (clockPanel_->IsOpen()) {
        clockPanel_->Close();
        return;
    }
    // Beside the right bar, level with the clock at its top; under the
    // strip's clock; beside the panel's.
    UltraCanvasUIElement* face = clock_ ? static_cast<UltraCanvasUIElement*>(clock_.get())
                                        : static_cast<UltraCanvasUIElement*>(clockTime_.get());
    if (face && !clock_ && face->GetParentContainer() && (DockLayout() || PanelLayout())) {
        face = face->GetParentContainer();   // the whole box, not the time's line
    }
    const Rect2Df bounds = face ? face->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*clockPanel_, bounds, 0);
}

// ===== THE WIDGETS =====

// The weather beside the clock: on the right bar under the clock, its
// picture over the temperature in the clock's colours; on the dock's strip
// and in the panel's head before the clock, side by side.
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
    weatherIcon_ = CreateImageElement("WeatherIcon", iconSize, iconSize);
    weatherIcon_->SetElementSize(Size2Df(iconSize, iconSize));
    weatherIcon_->SetFitMode(ImageFitMode::Contain);
    weatherIcon_->layoutItem.SetFlexShrink(0.0f);
    weatherIcon_->SetEventCallback(onClick);
    item->AddChild(weatherIcon_);
    const float textWidth = flat ? width - iconSize - 4 : static_cast<float>(kInfoPanelWidth);
    weatherTemperature_ = CreateLabel("WeatherTemperature", 0, 0, textWidth, 16, "");
    weatherTemperature_->SetFontSize(flat ? 11.0f : 10.0f);
    weatherTemperature_->SetFontWeight(FontWeight::Bold);
    weatherTemperature_->SetPadding(0);
    weatherTemperature_->SetTextColor(Bars().clockInk);
    weatherTemperature_->SetAlignment(TextAlignment::Center);
    weatherTemperature_->layoutItem.SetFlexShrink(0.0f);
    weatherTemperature_->SetEventCallback(onClick);
    item->AddChild(weatherTemperature_);
    item->SetEventCallback(onClick);
    weatherItem_ = item;
    weatherStamp_.clear();
    UpdateWeatherItem();
    return item;
}

// The picture, the temperature and the tooltip from the hub's last answer;
// changed only when one of them changes.
void UltraDesktopWindow::UpdateWeatherItem() {
    if (!weatherItem_ || !weatherIcon_ || !weatherTemperature_) return;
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
    if (stamp == weatherStamp_) return;
    weatherStamp_ = stamp;
    weatherIcon_->LoadFromFile(icon);
    weatherTemperature_->SetText(text);
    weatherItem_->SetTooltip(tip);
    weatherIcon_->SetTooltip(tip);
    weatherTemperature_->SetTooltip(tip);
    if (window_) window_->RequestRedraw();
}

void UltraDesktopWindow::ShowWeatherMenu(int windowX, int windowY) {
    if (!window_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("WeatherMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Tr("Weather")));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Weather and forecast..."), [this]() { OpenWeatherPanel(); }));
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
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

void UltraDesktopWindow::OpenWeatherPanel() {
    if (!window_ || !widgetHub_) return;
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
    // Beside the weather item; without one (taken off the bar), beside the clock.
    UltraCanvasUIElement* anchor = weatherItem_.get();
    if (!anchor) {
        anchor = clock_ ? static_cast<UltraCanvasUIElement*>(clock_.get())
                        : static_cast<UltraCanvasUIElement*>(clockTime_.get());
    }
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

void UltraDesktopWindow::SetWidgetsButtonPressed(bool pressed) {
    if (!organiser_) return;
    if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget("widgets"))) {
        toggle->SetPressed(pressed);
    }
}

void UltraDesktopWindow::ToggleWidgetBoard(bool visible) {
    // Open on another virtual desktop: the click brings it here, as the
    // Sticker board's does.
    if (!visible && widgetWindow_ && widgetWindow_->IsWindowVisible() && !widgetWindow_->IsOnCurrentDesktop()) {
        visible = true;
    }
    settings_.widgets.boardVisible = visible;
    if (visible) ShowWidgetBoard();
    else if (widgetWindow_) widgetWindow_->Hide();
    SetWidgetsButtonPressed(visible);
    SaveSettings();
}

// The board fills the work area - the space between the bars - in a
// borderless window of its own, over the applications until it is closed.
void UltraDesktopWindow::ShowWidgetBoard() {
    if (!window_ || !workArea_ || !widgetHub_) return;
    if (!widgetWindow_) {
        WindowConfig config;
        config.title = Tr("Widgets");
        config.type = WindowType::Borderless;
        const Rect2Df bounds = workArea_->GetBoundsInWindow();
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
        WidgetBoardHooks hooks;
        hooks.save = [this]() { SaveSettings(); };
        hooks.close = [this]() { ToggleWidgetBoard(false); };
        hooks.choosePlace = [this]() { OpenWeatherPanel(); };
        hooks.openSettings = [this]() { OpenSystemSettings(kWidgetSettingsPage); };
        hooks.traffic = [this]() { return traffic_.Latest(); };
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
            SetWidgetsButtonPressed(false);
        };
    }
    PlaceWidgetBoard();
    widgetWindow_->Show();
    widgetWindow_->RaiseAndFocus();
    widgetHub_->Tick();
}

// Over the work area, in screen pixels; again whenever the bars move.
void UltraDesktopWindow::PlaceWidgetBoard() {
    if (!widgetWindow_ || !workArea_) return;
    const Rect2Df bounds = workArea_->GetBoundsInWindow();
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
    if (!window_ || !info_) return;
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

// ===== THE NETWORK TRAFFIC =====

void UltraDesktopWindow::ApplyTrafficIcons() {
    if (!info_) return;
    const bool colours = settings_.trafficIconColors;
    const Color down(kTrafficDownRgb[0], kTrafficDownRgb[1], kTrafficDownRgb[2]);
    const Color up(kTrafficUpRgb[0], kTrafficUpRgb[1], kTrafficUpRgb[2]);
    // `tint`: the icon's colour (the mask's), the bars' own when idle.
    const auto show = [this, colours](const char* id, bool active, const Color& tint) {
        UltraCanvasToolbar* bar = InfoBar(id);
        if (!bar) return;
        if (active && !colours) bar->SetItemBadgeDot(id, kMarkerActive);
        else bar->ClearItemBadge(id);
        auto button = std::dynamic_pointer_cast<UltraCanvasButton>(bar->GetWidget(id));
        if (!button) return;
        const Color ink = active && colours ? tint : Bars().ink;
        ButtonStyle style = button->GetStyle();
        if (style.normalTextColor == ink) return;
        style.normalTextColor = ink;
        style.hoverTextColor = ink;
        style.pressedTextColor = ink;
        button->SetStyle(style);
        button->RequestRedraw();
    };
    show("download", downloading_, down);
    show("upload", uploading_, up);
    // The panel layout's one row: blue while anything comes in, else orange
    // while something goes out.
    if (infoRows_) show("traffic", downloading_ || uploading_, downloading_ ? down : up);
}

void UltraDesktopWindow::OpenTrafficPanel(const std::string& item) {
    if (!window_ || !info_) return;
    if (!trafficPanel_) {
        trafficPanel_ = std::make_shared<UltraDesktopTrafficPanel>(
            [this]() -> const TrafficHistory& { return traffic_; }, settings_.trafficMinutes,
            [this](int minutes) {
                // Kept for the next opening; nothing on the bars changes.
                if (settings_.trafficMinutes == minutes) return;
                settings_.trafficMinutes = minutes;
                SaveSettings();
            },
            []() { UltraCanvasDesktopShell::LaunchProgram("UltraNetMonitor"); });
    }
    if (trafficPanel_->IsOpen()) {
        trafficPanel_->Close();
        return;
    }
    auto icon = InfoWidget(item);
    const Rect2Df bounds = icon ? icon->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*trafficPanel_, bounds, 150);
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
    if (!window_ || !info_) return;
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
    if (!window_ || !info_) return;
    EnsureBluetoothPanel();
    if (bluetoothPanel_->IsOpen()) {
        bluetoothPanel_->Close();
        return;
    }
    ShowBluetoothPanel();
}

void UltraDesktopWindow::ShowBluetoothPanel() {
    if (!window_ || !info_ || !bluetoothPanel_ || bluetoothPanel_->IsOpen()) return;
    const Rect2Df bounds =
        InfoWidget("bluetooth") ? InfoWidget("bluetooth")->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
    OpenBeside(*bluetoothPanel_, bounds, 200);
}

void UltraDesktopWindow::OpenDevicePanel(const std::string& device) {
    if (!window_ || !info_) return;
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
// volume in the words. Playing or not is the device poll's.
void UltraDesktopWindow::ApplySpeaker() {
    if (!info_) return;
    const bool playing = haveLastActivity_ && lastActivity_.speakerPlaying;
    std::string words;
    if (!(haveSpeaker_ && speaker_.available)) {
        words = playing ? Tr("Loudspeaker, playing") : Tr("Loudspeaker");
    } else if (speaker_.muted) {
        words = playing ? Tr("Loudspeaker: muted, playing") : Tr("Loudspeaker: muted");
    } else {
        words = playing ? TrF("Loudspeaker: {0}%, playing", speaker_.volumePercent)
                        : TrF("Loudspeaker: {0}%", speaker_.volumePercent);
    }
    if (haveSpeaker_ && speaker_.available && speaker_.muted) {
        InfoBar("speaker")->SetItemBadgeDot("speaker", kMarkerOn);
    } else if (haveLastActivity_ && lastActivity_.speakerPlaying) {
        InfoBar("speaker")->SetItemBadgeDot("speaker", kMarkerActive);
    } else {
        InfoBar("speaker")->ClearItemBadge("speaker");
    }
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(InfoWidget("speaker"))) {
        button->SetTooltip(words);
    }
}

// ===== THE LOCK =====

void UltraDesktopWindow::LockScreen() {
    std::string error;
    if (UltraCanvasDesktopShell::LockSession(&error)) return;
    debugOutput << "UltraDesktop: the screen was not locked: " << error << std::endl;
    UltraCanvasDialogManager::ShowWarning(Tr("The screen could not be locked.") + "\n\n" + error, "UltraDesktop", nullptr,
                                          window_.get());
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
    if (!window_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("PinnedMenu", 0, 0, 220, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Shorten(entry.name, 40)));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Open"), [entry]() { UltraCanvasDesktopShell::LaunchApplication(entry); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Unpin from taskbar"), [this, entry]() { SetPinned(entry, false); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

// The desktop organiser: the virtual desktops, then the board, the notes,
// the clipboard, the screenshot and the task list.
std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::BuildOrganiserGroup(bool vertical, bool desktopsApart) {
    // The desktop organiser: virtual desktops, then the board, clipboard, screenshot.
    organiser_ = MakeGroup("Organiser", vertical, true);
    {
        ToolbarAppearance close = organiser_->GetAppearance();
        close.itemSpacing = kOrganiserSpacing;
        organiser_->SetAppearance(close);
    }
    // The desktops lead the organiser, or have a row of their own (the
    // panel layout): RefreshDesktops looks for them on desktopBar_.
    desktopBar_ = desktopsApart ? MakeGroup("Organiser.Desktops", false, true) : organiser_;
    desktopCount_ = std::clamp(DesiredDesktopCount(), 1, 9);
    for (int i = 0; i < desktopCount_; ++i) {
        const std::string id = "desktop" + std::to_string(i + 1);
        auto button = AddBarToggle(desktopBar_, id,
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
    if (!desktopsApart) organiser_->AddSeparator();
    // The tools show the applications' own icons in their colours, as the
    // pins and the running applications do (media/appicon/).
    // The pinboard is the Sticker board; the free-form notes keep a note
    // of their own.
    // A toggle counts as a use when it opens its board, not when it closes it.
    AddBarToggle(organiser_, "categoryboard", Tr("Sticker board: drop files into categories"),
                 AppIconPath("UltraStickerboard.svg"), "", [this](bool on) {
                     if (on) NoteToolUsed("categoryboard");
                     ToggleCategoryBoard(on);
                 })
            ->SetUseIconAsMask(false);
    AddBarToggle(organiser_, "stickerboard", Tr("Notes on the wallpaper"), AppIconPath("UltraNotes.svg"), "",
                 [this](bool on) {
                     if (on) NoteToolUsed("stickerboard");
                     ToggleStickerboard(on);
                 })
            ->SetUseIconAsMask(false);
    AddBarToggle(organiser_, "widgets", Tr("Widgets: the weather, news and share prices on a page of their own"),
                 AppIconPath("UltraWidgets.svg"), "", [this](bool on) {
                     if (on) NoteToolUsed("widgets");
                     ToggleWidgetBoard(on);
                 })
            ->SetUseIconAsMask(false);
    auto clipboard = AddBarButton(organiser_, "clipboard", Tr("UltraClipboard: the clipboard history (Super+V: the quick panel)"),
                                  AppIconPath("UltraClipboard.svg"), nullptr);
    clipboardButton_ = clipboard.get();
    clipboard->onClick = [this, button = clipboard.get()]() {
        NoteToolUsed("clipboard");
        // The whole history is UltraClipboard's: the button opens it. The
        // quick panel stays on Super+V and the right-click menu, and is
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
    UpdateClipboardButton();
    // A click snips an area in UltraSnip; the right click offers the other
    // shapes, a recording and the plain whole-screen capture.
    auto screenshot = AddBarButton(organiser_, "screenshot",
                                   Tr("Snip: a picture or a video of the screen (Super+Shift+S)"),
                                   AppIconPath("UltraSnip.svg"), [this]() {
                                       NoteToolUsed("screenshot");
                                       OpenSnip({"--rectangle"});
                                   });
    screenshot->SetUseIconAsMask(false);
    screenshot->onContextMenu = [this](int windowX, int windowY) { ShowScreenshotMenu(windowX, windowY); };
    AddBarButton(organiser_, "todo", Tr("UltraToDo: the task list, with reminders and alarms"),
                 AppIconPath("UltraToDo.svg"), [this]() {
                     NoteToolUsed("todo");
                     OpenToDo();
                 })
            ->SetUseIconAsMask(false);
    toolHovered_ = false;
    for (const std::string& id : OrganiserTools()) {
        WatchToolHover(std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget(id)));
    }
    ArrangeTools();
    return organiser_;
}

std::shared_ptr<UltraCanvasToolbar> UltraDesktopWindow::BuildInfoGroup(bool vertical, bool rowsApart) {
    // The info panel, anchored to the bottom by the stretch at its top.
    info_ = MakeGroup("InfoPanel", vertical, false, rowsApart);
    // The panel layout spells the main services out on rows of their own.
    if (rowsApart) {
        infoRows_ = MakeGroup("InfoPanel.Rows", true, false, true);
        ToolbarAppearance rows = infoRows_->GetAppearance();
        rows.itemSpacing = 2.0f;
        rows.centerIcons = false;
        infoRows_->SetAppearance(rows);
    }
    // Fourteen services and the tray icons do not fit under the organiser
    // on a short screen even at the compact size: what is left over goes
    // into the chevron's menu at the foot of the bar, and FitInfoPanel
    // sees to it that the least-used services are the ones that go.
    info_->SetOverflowMode(ToolbarOverflowMode::Menu);
    infoFolded_.clear();
    styledChevron_ = nullptr;
    // Tighter than the taskbar's items, still a 36 px target (30 px on a
    // short screen).
    ToolbarAppearance tight = info_->GetAppearance();
    tight.itemSpacing = 2.0f;
    info_->SetAppearance(tight);
    info_->SetPadding(4, 4);
    if (!rowsApart) info_->AddStretch(1.0f);   // anchored to the bar's end
    // Only the icons not switched off (UOS-Settings > Desktop > Info bar).
    const auto add = [this](const char* id, const std::string& tooltip, const char* icon,
                            std::function<void()> onClick) -> std::shared_ptr<UltraCanvasButton> {
        if (!settings_.ShowsInfoItem(id)) return nullptr;
        const std::string name = id;
        const bool row = infoRows_ && (name == "wifi" || name == "bluetooth" || name == "speaker" || name == "battery");
        return AddBarButton(row ? infoRows_ : info_, id, tooltip, IconPath(icon), std::move(onClick));
    };
    add("mail", Tr("Email"), "mail.svg", [this]() { UltraCanvasDesktopShell::LaunchProgram("UltraMail"); });
    // Only where ChatCube is installed; a second start brings the running
    // one forward (UltraCanvasSingleInstance).
    if (!UltraCanvasDesktopShell::FindProgram("ChatCube").empty()) {
        add("chat", Tr("Chat"), "chat.svg", [this]() { UltraCanvasDesktopShell::LaunchProgram("ChatCube"); });
    }
    add("notifications", Tr("Notifications"), "notifications.svg",
        [this]() { UltraCanvasDesktopShell::LaunchProgram("UltraNotifications"); });
    if (infoRows_) {
        // The panel layout says the two rates on one row ("traffic"), in
        // place of the two icons; hidden only when both of them are.
        if (settings_.ShowsInfoItem("upload") || settings_.ShowsInfoItem("download")) {
            AddBarButton(infoRows_, "traffic", Tr("Network traffic"), IconPath("download.svg"),
                         [this]() { OpenTrafficPanel("traffic"); });
        }
    } else {
        add("upload", Tr("Upload"), "upload.svg", [this]() { OpenTrafficPanel("upload"); });
        add("download", Tr("Download"), "download.svg", [this]() { OpenTrafficPanel("download"); });
    }
    add("lan", Tr("Internet / LAN"), "lan.svg", [this]() { UltraCanvasDesktopShell::LaunchProgram("UltraNetMonitor"); });
    add("vpn", "VPN", "vpn.svg", [this]() { UltraCanvasDesktopShell::LaunchProgram("UltraNetMonitor"); });
    add("bluetooth", "Bluetooth", "bluetooth.svg", [this]() { OpenBluetoothPanel(); });
    add("wifi", "Wi-Fi", "wifi.svg", [this]() { OpenWifiPanel(); });
    add("usb", "USB", "usb.svg", [this]() { OpenDevicePanel("usb"); });
    add("keyboard", Tr("Keyboard"), "keyboard.svg", [this]() { OpenDevicePanel("keyboard"); });
    add("webcam", Tr("Webcam"), "webcam.svg", [this]() { OpenDevicePanel("webcam"); });
    add("mic", Tr("Microphone"), "mic.svg", [this]() { OpenDevicePanel("mic"); });
    add("speaker", Tr("Loudspeaker"), "speaker.svg", [this]() { OpenVolumePanel(); });
    if (auto battery = add("battery", Tr("Battery"), "battery.svg", [this]() { OpenDevicePanel("battery"); })) {
        battery->onContextMenu = [this](int windowX, int windowY) { ShowBatteryMenu(windowX, windowY); };
    }
    add("tasks", Tr("Task Manager"), "tasks.svg", [this]() { OpenTasks(); });
    for (const auto& item : info_->GetItems()) {
        if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item)) {
            button->SetElementSize(Size2Df(static_cast<float>(InfoButtonSize()), static_cast<float>(InfoButtonSize())));
            button->SetIconSize(InfoIconSize(), InfoIconSize());
        }
    }
    if (infoRows_) {
        for (const auto& item : infoRows_->GetItems()) {
            if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item)) {
                button->SetIconSize(kInfoIcon, kInfoIcon);
                StyleRowButton(button, static_cast<float>(kPanelInner));
            }
        }
        SyncInfoRows();
    }
    return info_;
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildRightBar() {
    auto bar = CreateContainer("RightBar", 0, 0, 0, 0);
    bar->SetBackgroundColor(Bars().bar);
    bar->SetElementSize(CSSLayout::Dimension::Px(kInfoPanelWidth), CSSLayout::Dimension::Auto());
    bar->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    bar->layoutItem.SetFlexShrink(0.0f);

    // The clock at the top of the bar, above the organiser.
    bar->AddChild(BuildClock());
    // The weather under it, in the clock's colours.
    if (settings_.widgets.weatherOnBar) bar->AddChild(BuildWeatherItem(false));

    bar->AddChild(BuildOrganiserGroup(true, false));

    // As on the taskbar, the wave starts 4 px past the organiser's last
    // icon; the info panel below is anchored to the bar's foot, so the
    // space on that side is its own stretch.
    auto wave = CreateWaveSeparator("RightBar.Wave", true, Bars().inset, Bars().bar, kWaveLength);
    TuckAgainstWave(organiser_, wave, true, true);
    bar->AddChild(wave);

    // The info panel, anchored to the bottom by the stretch at its top.
    BuildInfoGroup(true, false);
    info_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    bar->AddChild(info_);
    ApplySpeaker();
    return bar;
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopWindow::BuildWorkArea() {
    auto area = CreateContainer("WorkArea", 0, 0, 0, 0);
    area->SetBackgroundColor(Bars().inset);
    area->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // The wallpaper fills the area; application windows float above the
    // desktop window itself, so nothing else lives here but the board.
    wallpaper_ = std::make_shared<UltraCanvasImageElement>("Wallpaper", 0, 0, 0, 0);
    wallpaper_->SetFitMode(ImageFitMode::Cover);
    LoadWallpaper(*wallpaper_);
    // A right click on the wallpaper: the desktop's menu, on the release, so
    // the menu does not take that release as a pick.
    wallpaper_->SetEventCallback([this, pending = false](const UCEvent& event) mutable {
        // Files dropped on the wallpaper: the Sticker board or the Desktop
        // folder, as the desktop's menu says (DropFiles).
        if (event.type == UCEventType::DragEnter || event.type == UCEventType::DragOver) return true;
        if (event.type == UCEventType::Drop) {
            if (event.droppedFiles.empty()) return false;
            DropFiles(event.droppedFiles, event.pointer);
            return true;
        }
        // A left press between the desktop icons: a rubber band selects them
        // (with Ctrl, adds to the selection); a plain click clears it.
        if (event.button == UCMouseButton::Left && event.type == UCEventType::MouseDown && desktopIcons_ &&
            desktopIcons_->IsVisible()) {
            desktopIcons_->BeginRubberBand(event.pointer, event.ctrl);
            return true;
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
    wallpaper_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    wallpaper_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    area->AddChild(wallpaper_);

    // The desktop icons lie over the wallpaper, under the notes, pinned to
    // every edge of the area; they show while dropped files go to the
    // Desktop folder.
    desktopIcons_ = std::make_shared<UltraDesktopDesktopIcons>("DesktopIcons", this);
    if (!desktopIcons_->layoutItem.position) desktopIcons_->layoutItem.position = CSSLayout::Position();
    desktopIcons_->layoutItem.position->left = CSSLayout::Dimension::Px(0);
    desktopIcons_->layoutItem.position->top = CSSLayout::Dimension::Px(0);
    desktopIcons_->layoutItem.position->right = CSSLayout::Dimension::Px(0);
    desktopIcons_->layoutItem.position->bottom = CSSLayout::Dimension::Px(0);
    desktopIcons_->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
    desktopIcons_->SetVisible(settings_.dropFilesOn == "desktop");
    area->AddChild(desktopIcons_);
    if (settings_.dropFilesOn == "desktop") desktopIcons_->Refresh(true);

    // The Stickerboard lies over the wallpaper, out of the flow, pinned to
    // every edge of the area.
    stickerboard_ = std::make_shared<UltraDesktopStickerboard>("Stickerboard", this);
    if (!stickerboard_->layoutItem.position) stickerboard_->layoutItem.position = CSSLayout::Position();
    stickerboard_->layoutItem.position->left = CSSLayout::Dimension::Px(0);
    stickerboard_->layoutItem.position->top = CSSLayout::Dimension::Px(0);
    stickerboard_->layoutItem.position->right = CSSLayout::Dimension::Px(0);
    stickerboard_->layoutItem.position->bottom = CSSLayout::Dimension::Px(0);
    stickerboard_->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
    stickerboard_->SetVisible(settings_.stickerboardVisible);
    stickerboard_->LoadFrom(settings_);
    area->AddChild(stickerboard_);

    // The Sticker board is a window of its own over this area (see
    // ShowCategoryBoard): only the pinboard button shows it.
    if (organiser_) {
        if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget("stickerboard"))) {
            toggle->SetPressed(settings_.stickerboardVisible);
        }
        if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget("categoryboard"))) {
            toggle->SetPressed(boardWindow_ && settings_.categoryBoard.visible);
        }
        if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget("widgets"))) {
            toggle->SetPressed(widgetWindow_ && settings_.widgets.boardVisible && widgetWindow_->IsWindowVisible());
        }
    }
    return area;
}

// ===== THE DESKTOP'S MENUS =====

std::vector<MenuItemData> UltraDesktopWindow::TaskbarEdgeItems() {
    struct Choice {
        TaskbarEdge edge;
        std::string label;
    };
    // Built on each call: Tr needs literal keys and the language in use now.
    const Choice kChoices[] = {
        {TaskbarEdge::Left, Tr("Taskbar on the left")},
        {TaskbarEdge::Top, Tr("Taskbar at the top")},
        {TaskbarEdge::Bottom, Tr("Taskbar at the bottom")},
    };
    std::vector<MenuItemData> items;
    for (const Choice& choice : kChoices) {
        const TaskbarEdge edge = choice.edge;
        items.push_back(MenuItemData::Radio(choice.label, 2, settings_.taskbarEdge == edge,
                                            [this, edge]() { SetTaskbarEdge(edge); }));
    }
    return items;
}

// The desktop's layouts (DesktopSettings::Layouts), as UOS-Settings offers
// them with their pictures.
std::vector<MenuItemData> UltraDesktopWindow::LayoutItems() {
    std::vector<MenuItemData> items;
    for (const DesktopLayoutChoice& choice : DesktopSettings::Layouts()) {
        const std::string id = choice.id;
        items.push_back(MenuItemData::Radio(DesktopLayoutLabel(choice), 5, settings_.layout == id,
                                            [this, id]() { SetLayout(id); }));
    }
    return items;
}

void UltraDesktopWindow::SetLayout(const std::string& layout) {
    if (!DesktopSettings::IsLayout(layout) || settings_.layout == layout) return;
    settings_.layout = layout;
    ApplySettings();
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
    if (!window_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("DesktopMenu", 0, 0, 260, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Action(Tr("Change wallpaper..."), [this]() { ChooseWallpaper(); }));
    if (!settings_.wallpaper.empty()) {
        popupMenu_->AddItem(MenuItemData::Action(Tr("Default wallpaper"), [this]() { SetWallpaper(""); }));
    }
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Theme"), ThemeItems()));
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Desktop layout"), LayoutItems()));
    // The taskbar has an edge to choose only in the layout that has one.
    if (!DockLayout() && !PanelLayout()) {
        popupMenu_->AddItem(MenuItemData::Submenu(Tr("Taskbar position"), TaskbarEdgeItems()));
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
                                               [this](bool on) {
        ToggleStickerboard(on);
        if (organiser_) {
            if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget("stickerboard"))) {
                toggle->SetPressed(on);
            }
        }
    }));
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
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

void UltraDesktopWindow::ShowBarMenu(int windowX, int windowY) {
    if (!window_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("BarMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    if (!DockLayout() && !PanelLayout()) {
        popupMenu_->AddItem(MenuItemData::Header(Tr("Taskbar")));
        for (MenuItemData& item : TaskbarEdgeItems()) popupMenu_->AddItem(item);
        popupMenu_->AddItem(MenuItemData::Separator());
    }
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Desktop layout"), LayoutItems()));
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Theme"), ThemeItems()));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Desktop settings..."), [this]() { OpenSystemSettings(); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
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
        if (bar == info_.get() || bar == infoRows_.get()) ShowInfoBarMenu(at.x, at.y, itemId);
        else ShowBarMenu(at.x, at.y);
    });
}

void UltraDesktopWindow::ShowInfoBarMenu(int windowX, int windowY, const std::string& itemId) {
    if (!window_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("InfoBarMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(InfoItemHeader(itemId));
    AddInfoBarItems(*popupMenu_);
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Theme"), ThemeItems()));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Desktop settings..."), [this]() { OpenSystemSettings(); }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX - 250, windowY), *window_, settings);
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
        if (workArea_) workArea_->InvalidateLayout();
    }
    if (window_) window_->RequestRedraw();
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

bool UltraDesktopWindow::PointOverOtherWindow(const Point2Di& windowPoint) const {
    if (otherWindowRects_.empty()) return false;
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
                                    nullptr, window_.get());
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

void UltraDesktopWindow::SetTaskbarEdge(TaskbarEdge edge) {
    if (settings_.taskbarEdge == edge) return;
    settings_.taskbarEdge = edge;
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
    if (!window_) return;
    BuildLayout();
    RefreshDesktops();
}

void UltraDesktopWindow::ChooseWallpaper() {
    FileDialogOptions options;
    options.title = Tr("Choose a wallpaper");
    options.parentWindow = window_.get();
    const std::string current = WallpaperPath();
    if (!current.empty()) options.initialDirectory = PathToUtf8(PathFromUtf8(current).parent_path());
    UltraCanvasFileLoader::AddLoadTypes(options, Tr("Pictures"), {MediaFormatCategory::Bitmap});
    UltraCanvasFileLoader::OpenFileDialog(options, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        SetWallpaper(path);
    });
}

void UltraDesktopWindow::SetWallpaper(const std::string& path) {
    settings_.wallpaper = path;
    SaveSettings();
    if (wallpaper_) LoadWallpaper(*wallpaper_);
    for (const auto& wallpaper : screenWallpapers_) {
        if (wallpaper) LoadWallpaper(*wallpaper);
    }
    if (window_) window_->RequestRedraw();
}

void UltraDesktopWindow::OpenDisplaySettings() {
    std::string error;
    if (UltraCanvasDesktopShell::OpenDisplaySettings(&error)) return;
    debugOutput << "UltraDesktop: display settings: " << error << std::endl;
    UltraCanvasAlert::Error(TrF("The display settings could not be opened: {0}", error), "UltraDesktop", nullptr,
                            window_.get());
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
            Tr("ULTRA OS settings"), nullptr, window_.get());
}

void UltraDesktopWindow::OpenAppStarter() {
    if (appStarter_ && appStarter_->IsOpen()) {
        appStarter_->Raise();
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
    hooks.openSettings = [this]() { OpenSystemSettings("launcher/display"); };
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
    appStarter_->Open(window_.get());
}

void UltraDesktopWindow::NoteAppStarted(const UCDesktopEntry& entry) {
    settings_.NoteAppStarted(PinKey(entry));
    SaveSettings();
}

void UltraDesktopWindow::OpenTasks() {
    if (tasks_ && tasks_->IsOpen()) {
        tasks_->Raise();
        return;
    }
    tasks_ = std::make_shared<UltraDesktopTasksWindow>();
    tasks_->Open(window_.get());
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
    auto bar = pinnedBar_.lock();
    auto button = bar ? bar->GetWidget("filer") : nullptr;
    if (!button) return;
    const Rect2Df bounds = button->GetBoundsInWindow();
    ShowFilerMenu(static_cast<int>(bounds.x), static_cast<int>(bounds.y + bounds.height));
}

void UltraDesktopWindow::UpdateFilerButton() {
    auto bar = pinnedBar_.lock();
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
    // One window: its folder, as a running application's button says it.
    const std::string tooltip = count == 1 && !filerWindows_.front().title.empty()
                                        ? filerWindows_.front().title
                                        : std::string("UltraFiler");
    if (button->GetTooltip() != tooltip) button->SetTooltip(tooltip);
}

void UltraDesktopWindow::ShowFilerMenu(int windowX, int windowY) {
    if (!window_) return;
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
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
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
    UltraCanvasAlert::Error(TrF("UltraSnip could not be started: {0}", error), Tr("Screenshot"), nullptr, window_.get());
}

void UltraDesktopWindow::OpenToDo() {
    std::string error;
    if (UltraCanvasDesktopShell::LaunchProgram("UltraToDo", {}, &error)) return;
    debugOutput << "UltraDesktop: UltraToDo could not be started: " << error << std::endl;
    UltraCanvasAlert::Error(TrF("UltraToDo could not be started: {0}", error), Tr("Tasks"), nullptr, window_.get());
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

// The tools follow the desktops and the separator in organiser_: they are
// put in DesktopSettings::OrderTools' order in the places they hold.
void UltraDesktopWindow::ArrangeTools() {
    toolsPending_ = false;
    if (!organiser_) return;
    int first = -1;
    for (const std::string& id : OrganiserTools()) {
        const int at = organiser_->GetItemIndex(id);
        if (at >= 0 && (first < 0 || at < first)) first = at;
    }
    if (first < 0) return;
    int to = first;
    for (const std::string& id : settings_.OrderTools(OrganiserTools())) {
        const int from = organiser_->GetItemIndex(id);
        if (from < 0) continue;
        if (from != to) organiser_->MoveItem(from, to);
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
    if (!window_) return;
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
    popupMenu_->OpenMenu(Point2Di(windowX - 270, windowY), *window_, settings);
}

void UltraDesktopWindow::TakeScreenshot() {
    const std::string path = UltraCanvasDesktopShell::DefaultScreenshotPath();
    std::string error;
    auto screenshot = organiser_ ? std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget("screenshot")) : nullptr;
    if (UltraCanvasDesktopShell::CaptureScreen(path, &error)) {
        if (organiser_) organiser_->SetItemBadgeDot("screenshot", kMarkerSaved);
        if (screenshot) screenshot->SetTooltip(TrF("Saved {0}", path));
        screenshotBadgeTicks_ = kScreenshotTicks;
    } else {
        debugOutput << "UltraDesktop: screenshot failed: " << error << std::endl;
        if (organiser_) organiser_->SetItemBadgeDot("screenshot", kMarkerOn);
        if (screenshot) screenshot->SetTooltip(TrF("Screenshot failed: {0}", error));
        screenshotBadgeTicks_ = kScreenshotTicks;
    }
}

void UltraDesktopWindow::ToggleStickerboard(bool visible) {
    settings_.stickerboardVisible = visible;
    if (stickerboard_) {
        stickerboard_->SetVisible(visible);
        if (workArea_) workArea_->InvalidateLayout();
        window_->RequestRedraw();
    }
    SaveSettings();
}

void UltraDesktopWindow::ToggleCategoryBoard(bool visible) {
    // Open, but on another virtual desktop: the click asks for the board and
    // gets it here (ShowCategoryBoard brings it over). Hiding it where
    // nobody is looking would look like a click that did nothing, and take
    // a second one to show it.
    if (!visible && boardWindow_ && boardWindow_->IsWindowVisible() && !boardWindow_->IsOnCurrentDesktop()) {
        visible = true;
    }
    settings_.categoryBoard.visible = visible;
    if (visible) ShowCategoryBoard();
    else if (boardWindow_) boardWindow_->Hide();
    if (organiser_) {
        if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget("categoryboard"))) {
            toggle->SetPressed(visible);
        }
    }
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
    // The application in front before the click goes back above the board.
    if (lastPasteWindow_ != 0) UltraCanvasDesktopShell::ActivateWindow(lastPasteWindow_);
}

// The board's window and its cards, not shown: on the first click, or
// beforehand when "Start with the desktop" names the Sticker board, so the
// click shows it with its thumbnails already made.
void UltraDesktopWindow::PrepareCategoryBoard() {
    if (!window_ || !workArea_) return;
    if (!boardWindow_) {
        WindowConfig config;
        config.title = Tr("Sticker board");
        config.type = WindowType::Borderless;
        const Rect2Df bounds = workArea_->GetBoundsInWindow();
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
        categoryBoard_ = std::make_shared<UltraDesktopCategoryBoard>("CategoryBoard", this);
        categoryBoard_->LoadFrom(settings_);
        boardWindow_->AddChild(categoryBoard_);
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
            if (organiser_) {
                if (auto toggle = std::dynamic_pointer_cast<UltraCanvasButton>(organiser_->GetWidget("categoryboard"))) {
                    toggle->SetPressed(false);
                }
            }
        };
        PlaceCategoryBoard();
    }
}

// Over the work area, in screen pixels; again whenever the bars move (a
// monitor change, the taskbar's edge) - the UI timer asks.
void UltraDesktopWindow::PlaceCategoryBoard() {
    if (!boardWindow_ || !workArea_) return;
    const Rect2Df bounds = workArea_->GetBoundsInWindow();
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
    PlaceNotifications();   // the taskbar may have moved
    // The other screens show the same picture.
    for (const auto& wallpaper : screenWallpapers_) {
        if (wallpaper) LoadWallpaper(*wallpaper);
    }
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
    // Top right of the desktop's own monitor, beside the right bar, and
    // below the taskbar when it runs along the top. The toasts measure from
    // the whole screen's edges, so the monitors beyond the desktop's are
    // part of the margins.
    const TaskbarEdge edge = settings_.taskbarEdge;
    int screenW = 0, screenH = 0;
    UltraCanvasDesktopShell::GetScreenSize(screenW, screenH);
    const auto logical = [this](int physical) { return window_ ? window_->PhysicalToLogical(physical) : physical; };
    const int beyondLeft = logical(std::max(0, area_.x));
    const int beyondTop = logical(std::max(0, area_.y));
    const int beyondRight = logical(std::max(0, screenW - (area_.x + area_.width)));
    const int beyondBottom = logical(std::max(0, screenH - (area_.y + area_.height)));
    toasts_->SetCorner(NotificationToastCorner::TopRight);
    if (DockLayout()) {
        toasts_->SetScreenMargins(beyondLeft, beyondTop + kStripHeight, beyondRight,
                                  beyondBottom + kDockHeight + 2 * kDockMargin);
        return;
    }
    if (PanelLayout()) {
        toasts_->SetScreenMargins(beyondLeft + kPanelWidth, beyondTop, beyondRight, beyondBottom);
        return;
    }
    toasts_->SetScreenMargins(beyondLeft + (edge == TaskbarEdge::Left ? kBarThickness : 0),
                              beyondTop + (edge == TaskbarEdge::Top ? kBarThickness : 0),
                              beyondRight + kInfoPanelWidth,
                              beyondBottom + (edge == TaskbarEdge::Bottom ? kBarThickness : 0));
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
                         written.taskbarEdge != settings_.taskbarEdge ||
                         written.layout != settings_.layout ||
                         written.wallpaper != settings_.wallpaper ||
                         written.ramDiscPath != settings_.ramDiscPath ||
                         written.filerProgram != settings_.filerProgram ||
                         written.virtualDesktops != settings_.virtualDesktops ||
                         written.dropFilesOn != settings_.dropFilesOn ||
                         written.hiddenInfoItems != settings_.hiddenInfoItems;
    // The tool applications on the taskbar: the running list is re-read.
    if (written.toolAppsOnTaskbar != settings_.toolAppsOnTaskbar) {
        settings_.toolAppsOnTaskbar = written.toolAppsOnTaskbar;
        windowsDirty_.store(true);
    }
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
    if (written.trafficIconColors != settings_.trafficIconColors) {
        settings_.trafficIconColors = written.trafficIconColors;
        ApplyTrafficIcons();
    }
    // The Apps window (UOS-Settings > Launcher > Display): how it shows the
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
    // The traffic graph's span: the panel takes it, open or at its next opening.
    if (written.trafficMinutes != settings_.trafficMinutes) {
        settings_.trafficMinutes = written.trafficMinutes;
        if (trafficPanel_) trafficPanel_->SetSpan(written.trafficMinutes);
    }
    if (!changed) return;
    settings_.taskbarEdge = written.taskbarEdge;
    settings_.layout = written.layout;
    settings_.wallpaper = written.wallpaper;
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
    return area_.height > 0 && area_.height < kCompactScreenHeight;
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
    if (!info_) return;
    // The chevron is the toolbar's own button: dress it like the bar's.
    if (auto chevron = info_->GetOverflowButton(); chevron && chevron.get() != styledChevron_) {
        styledChevron_ = chevron.get();
        StyleBarButton(chevron);
        chevron->SetElementSize(Size2Df(static_cast<float>(InfoButtonSize()), static_cast<float>(InfoButtonSize())));
        chevron->SetIconSize(InfoIconSize(), InfoIconSize());
        chevron->SetTooltip(Tr("More"));
    }
    const std::vector<std::string> overflow = info_->GetOverflowItemIds();
    if (overflow.empty()) return;
    std::set<std::string> wanted;
    for (const char* id : kInfoFoldOrder) {
        if (wanted.size() >= overflow.size()) break;
        if (info_->GetItemIndex(id) >= 0) wanted.insert(id);
    }
    if (std::set<std::string>(overflow.begin(), overflow.end()) == wanted || wanted == infoFolded_) return;
    infoFolded_ = wanted;
    const std::vector<std::string> order = info_->GetItemOrder();
    const int last = static_cast<int>(order.size()) - 1;
    for (const std::string& id : order) {
        if (wanted.count(id) == 0) continue;
        const int from = info_->GetItemIndex(id);
        if (from >= 0 && from != last) info_->MoveItem(from, last);
    }
    info_->InvalidateLayout();
    info_->RequestRedraw();
}

void UltraDesktopWindow::OnTimer() {
    WatchIdle();
    CheckSettingsFile();
    CheckDesktopSwitch();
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
    if (windowsDirty_.exchange(false)) {
        RefreshDesktops();
        RefreshWindows();
    }
    if (trayDirty_.exchange(false)) RefreshTray();
    if (countsDirty_.exchange(false)) {
        for (auto& [key, group] : runningGroups_) UpdateRunningBadge(group);
        UpdatePinnedBadges();
    }
    FitRunningButtons();   // also after a resize, or the pins taking more room
    FitInfoPanel();
    PlaceDock();
    SyncInfoRows();
    if (boardWindow_ && settings_.categoryBoard.visible) PlaceCategoryBoard();
    if (widgetWindow_ && settings_.widgets.boardVisible) PlaceWidgetBoard();
    if (widgetHub_) widgetHub_->Tick();
    if (desktopIcons_ && settings_.dropFilesOn == "desktop" && ++desktopIconTicks_ >= kDesktopIconTicks) {
        desktopIconTicks_ = 0;
        desktopIcons_->Refresh();
    }
    UpdateClock();

    bool apply = false;
    bool applySpeaker = false;
    DesktopDeviceActivity now;
    {
        std::lock_guard<std::mutex> lock(deviceMutex_);
        if (devicePending_) {
            now = pending_;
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
        ApplyDeviceActivity(now, lastActivity_, haveLastActivity_);
        lastActivity_ = now;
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

    if (screenshotBadgeTicks_ > 0 && --screenshotBadgeTicks_ == 0 && organiser_) {
        organiser_->ClearItemBadge("screenshot");
    }

    CheckClipboardHistory();
}

void UltraDesktopWindow::RefreshDesktops() {
    // The window manager added or removed a desktop (a keyboard shortcut,
    // another pager, its own settings): the organiser follows it.
    if (std::clamp(DesiredDesktopCount(), 1, 9) != desktopCount_ && organiser_) {
        BuildLayout();
    }
    const int current = UltraCanvasDesktopShell::GetCurrentVirtualDesktop();
    if (current >= 0) currentDesktop_ = current;
    if (!desktopBar_) return;
    for (int i = 0; i < desktopCount_; ++i) {
        auto button = std::dynamic_pointer_cast<UltraCanvasButton>(
                desktopBar_->GetWidget("desktop" + std::to_string(i + 1)));
        if (button) button->SetPressed(i == currentDesktop_);
    }
}

void UltraDesktopWindow::RefreshWindows() {
    if (!running_) return;
    const std::vector<DesktopWindowInfo> windows = UltraCanvasDesktopShell::ListWindows();

    // The windows the bar shows, by application, in ListWindows' order.
    std::vector<std::string> order;
    std::map<std::string, std::vector<const DesktopWindowInfo*>> wanted;
    std::vector<RunningWindow> filer;
    const bool filerPinned = FilerIsUltraFiler();
    runningTitles_.clear();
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
        if (w.skipTaskbar) continue;
        if (w.appClass == "UltraDesktop") continue;   // ourselves, whatever the manager says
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

    // Applications whose last window went leave the bar.
    for (auto it = runningGroups_.begin(); it != runningGroups_.end();) {
        if (wanted.count(it->first) == 0) {
            running_->RemoveItem(it->second.itemId);
            if (hoveredGroup_ == it->first) hoveredGroup_.clear();
            it = runningGroups_.erase(it);
        } else {
            ++it;
        }
    }

    // New applications join at the end; the others keep their place (the
    // person may have dragged them) and only update.
    for (const std::string& key : order) {
        const std::vector<const DesktopWindowInfo*>& members = wanted[key];
        const DesktopWindowInfo& first = *members.front();
        auto existing = runningGroups_.find(key);
        const bool added = existing == runningGroups_.end();
        RunningGroup& group = runningGroups_[key];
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
            button = AddBarToggle(running_, group.itemId, first.title, iconFile,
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
                auto it = runningGroups_.find(key);
                if (it == runningGroups_.end()) return;
                if (it->second.windows.size() == 1) ShowWindowMenu(it->second.windows.front().id, x, y);
                else ShowGroupMenu(key, x, y);
            };
            button->onHoverEnter = [this, key]() { HoverRunning(key); };
            button->onHoverLeave = [this, key]() { UnhoverRunning(key); };
            group.iconFile = iconFile;
            if (PanelLayout()) {
                StyleRowButton(button, static_cast<float>(kPanelRowWidth));
            } else if (DockLayout()) {
                button->SetElementSize(Size2Df(static_cast<float>(kDockButton), static_cast<float>(kDockButton)));
                button->SetIconSize(kDockIcon, kDockIcon);
            }
        } else {
            button = std::dynamic_pointer_cast<UltraCanvasButton>(running_->GetWidget(group.itemId));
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
        if (previews_ && previews_->IsOpenFor(key)) {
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
        const std::string tooltip = count == 1 ? (first.title.empty() ? group.name : first.title) : std::string();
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
    // A program that came or went changes which button carries its number.
    UpdatePinnedBadges();
    PlaceDock();
    FitRunningButtons();
    running_->InvalidateLayout();
    running_->RequestRedraw();
}

void UltraDesktopWindow::FitRunningButtons() {
    // The panel's rows keep their size and scroll; the dock's buttons keep
    // theirs, PlaceDock giving the band what the screen has.
    if (!running_ || PanelLayout() || DockLayout()) return;
    const bool vertical = running_->GetOrientation() == ToolbarOrientation::Vertical;
    // The group's own length does not follow its items (it grows into what
    // the bar leaves over and scrolls past that), so there is no see-saw
    // between the two densities. MakeGroup's padding: 6 at each end of a
    // vertical group, 4 of a horizontal one.
    const float room = (vertical ? running_->GetHeight() : running_->GetWidth()) - (vertical ? 12.0f : 8.0f);
    if (room <= 0) return;   // not laid out yet
    const std::vector<std::shared_ptr<UltraCanvasUIElement>> items = running_->GetItems();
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
    if (density != runningDensity_) {
        runningDensity_ = density;
        ToolbarAppearance look = running_->GetAppearance();
        look.itemSpacing = density == 0 ? kBarSpacing : kRunningSpacingTight;
        running_->SetAppearance(look);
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
    running_->InvalidateLayout();
    running_->RequestRedraw();
}

void UltraDesktopWindow::OnRunningToggled(const std::string& key, bool on) {
    auto it = runningGroups_.find(key);
    if (it == runningGroups_.end()) return;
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
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(running_->GetWidget(group.itemId))) {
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
    auto it = runningGroups_.find(key);
    const bool several = it != runningGroups_.end() && it->second.windows.size() > 1;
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
    previewOpenTimer_ = app->StartTimer(kPreviewOpenMs, false, [this, key](TimerId) {
        previewOpenTimer_ = 0;
        if (hoveredGroup_ == key) ShowPreviews(key);
    });
}

void UltraDesktopWindow::UnhoverRunning(const std::string& key) {
    if (hoveredGroup_ == key) hoveredGroup_.clear();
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
    if (!window_ || !running_) return;
    auto it = runningGroups_.find(key);
    if (it == runningGroups_.end()) return;
    const RunningGroup& group = it->second;
    auto button = running_->GetWidget(group.itemId);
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
    PreviewSide side = PreviewSide::Right;
    if (DockLayout()) side = PreviewSide::Up;
    else if (PanelLayout()) side = PreviewSide::Right;
    else if (settings_.taskbarEdge == TaskbarEdge::Top) side = PreviewSide::Down;
    else if (settings_.taskbarEdge == TaskbarEdge::Bottom) side = PreviewSide::Up;
    const float scale = window_->LogicalToPhysical(1000) / 1000.0f;
    previews_->Show(key, items, left, top, right - left, bottom - top, side, area_.x, area_.y, area_.width,
                    area_.height, scale);
}

void UltraDesktopWindow::ShowGroupMenu(const std::string& key, int windowX, int windowY) {
    if (!window_) return;
    auto it = runningGroups_.find(key);
    if (it == runningGroups_.end()) return;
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
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

void UltraDesktopWindow::UpdateBatteryIcon(const DesktopDeviceActivity& now) {
    auto button = info_ ? std::dynamic_pointer_cast<UltraCanvasButton>(InfoWidget("battery")) : nullptr;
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
    if (key.str() == batteryIconKey_) return;
    batteryIconKey_ = key.str();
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
    UltraCanvasAlert::Warning(summary + "\n\n" + advice, Tr("Battery"), nullptr, window_.get());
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
    if (!info_) return;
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
                                             const DesktopDeviceActivity& before, bool haveBefore) {
    if (!info_) return;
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

    // Yellow: activity. (The speaker's marker and words are ApplySpeaker's,
    // which adds the volume.)
    const bool downloading = haveBefore && now.bytesReceived > before.bytesReceived + kActivityBytesPerPoll;
    const bool uploading = haveBefore && now.bytesSent > before.bytesSent + kActivityBytesPerPoll;
    downloading_ = downloading;
    uploading_ = uploading;
    ApplyTrafficIcons();
    if (haveBefore) {
        const uint64_t down = (now.bytesReceived - std::min(now.bytesReceived, before.bytesReceived)) / kDevicePollSeconds;
        const uint64_t up = (now.bytesSent - std::min(now.bytesSent, before.bytesSent)) / kDevicePollSeconds;
        tooltip("download", TrF("Download: {0}/s", FormatFileSize(static_cast<size_t>(down))));
        tooltip("upload", TrF("Upload: {0}/s", FormatFileSize(static_cast<size_t>(up))));
        // The panel layout's row: both rates, which SyncInfoRows writes on it.
        tooltip("traffic", TrF("↓ {0}/s   ↑ {1}/s", FormatFileSize(static_cast<size_t>(down)),
                               FormatFileSize(static_cast<size_t>(up))));
        traffic_.Add({std::chrono::steady_clock::now(), static_cast<double>(down), static_cast<double>(up),
                      now.bytesReceived - std::min(now.bytesReceived, before.bytesReceived),
                      now.bytesSent - std::min(now.bytesSent, before.bytesSent)});
        if (trafficPanel_) trafficPanel_->Refresh();
    }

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
    if (now.usbDeviceCount > 0) info_->SetItemBadgeCount("usb", now.usbDeviceCount, kMarkerCount);
    else info_->ClearItemBadge("usb");
    tooltip("usb", TrN("USB: {n} device", "USB: {n} devices", static_cast<long long>(now.usbDeviceCount)));

    ApplyBattery(now);

    if (!now.keyboardLayout.empty()) {
        std::string layout = now.keyboardLayout;
        std::transform(layout.begin(), layout.end(), layout.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        info_->SetItemBadge("keyboard", Shorten(layout, 3), kMarkerCount);   // "DEU" grows inward (MakeGroup)
        tooltip("keyboard", TrF("Keyboard layout: {0}", layout));
    }
}

void UltraDesktopWindow::ApplyNotices() {
    // Every program's published count, for its taskbar buttons
    // (ProgramNumber) - also with no info panel to show any on.
    std::map<std::string, int> notices;
    for (const DesktopNotice& notice : UltraCanvasDesktopShell::ReadNotices()) {
        if (notice.updatedUnixSeconds > 0 && notice.count > 0) notices[LowerAscii(notice.application)] = notice.count;
    }
    if (notices != programNotices_) {
        programNotices_ = std::move(notices);
        for (auto& [key, group] : runningGroups_) UpdateRunningBadge(group);
        UpdatePinnedBadges();
    }
    if (!info_) return;
    const DesktopNotice mail = UltraCanvasDesktopShell::ReadNotice("UltraMail");
    if (mail.updatedUnixSeconds > 0 && mail.count > 0) {
        info_->SetItemBadgeCount("mail", mail.count, kMarkerCount);
    } else {
        info_->ClearItemBadge("mail");
    }
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(info_->GetWidget("mail"))) {
        if (mail.updatedUnixSeconds == 0) button->SetTooltip(Tr("Email"));
        else if (!mail.text.empty()) button->SetTooltip(TrF("Email: {0}", mail.text));
        else button->SetTooltip(TrN("Email: {n} unread", "Email: {n} unread", static_cast<long long>(mail.count)));
    }
    // ChatCube publishes its unread messages while it runs (also when only
    // its tray icon is left), and takes the count back when it closes.
    const DesktopNotice chat = UltraCanvasDesktopShell::ReadNotice("ChatCube");
    if (chat.updatedUnixSeconds > 0 && chat.count > 0) {
        info_->SetItemBadgeCount("chat", chat.count, kMarkerCount);
    } else {
        info_->ClearItemBadge("chat");
    }
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(info_->GetWidget("chat"))) {
        button->SetTooltip(chat.updatedUnixSeconds > 0 && chat.count > 0 ? TrF("Chat - unread: {0}", chat.count)
                                                                        : Tr("Chat"));
    }
    // UltraNotifications publishes its unread count while it runs (in the
    // background when "Start with the desktop" names it).
    const DesktopNotice notifications = UltraCanvasDesktopShell::ReadNotice("UltraNotifications");
    if (notifications.updatedUnixSeconds > 0 && notifications.count > 0) {
        info_->SetItemBadgeCount("notifications", notifications.count, kMarkerCount);
    } else {
        info_->ClearItemBadge("notifications");
    }
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(info_->GetWidget("notifications"))) {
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
            DesktopDeviceActivity reading = UltraCanvasDesktopShell::ReadDeviceActivity();
            // The loudspeaker now and then: a change made elsewhere (a
            // keyboard's volume keys, another program) shows within seconds.
            const bool readSpeaker = pollsSinceSpeaker_ == 0;
            DesktopAudioOutput speaker;
            if (readSpeaker) speaker = UltraCanvasDesktopShell::ReadAudioOutput();
            lock.lock();
            if (!devicePollRunning_) break;
            pending_ = std::move(reading);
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
    if (!window_) return;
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
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

void UltraDesktopWindow::ShowSettingsButtonMenu(int windowX, int windowY) {
    if (!window_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("SettingsButtonMenu", 0, 0, 300, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header("UltraDesktop"));
    popupMenu_->AddItem(MenuItemData::Action(Tr("ULTRA OS settings"), [this]() { OpenSystemSettings(); }));
    popupMenu_->AddItem(MenuItemData::Submenu(Tr("Taskbar position"), TaskbarEdgeItems()));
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
                UltraCanvasDialogManager::ShowInformation(why, "UltraDesktop", nullptr, window_.get());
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
            UltraCanvasDialogManager::ShowInformation(why, "UltraDesktop", nullptr, window_.get());
        }));
        popupMenu_->AddItem(MenuItemData::Action(Tr("Close UltraDesktop"), []() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->RequestExit();
        }));
    }
    // The lock and the end of the session: wherever this desktop is the
    // one that offers them - as the shell on Windows, and on Linux, where
    // the session has no other desktop to switch to.
    const bool ownsSession = shellSession_ || !UltraCanvasDesktopShell::CanReplaceSystemDesktop();
    if (ownsSession && UltraCanvasDesktopShell::CanLockSession()) {
        popupMenu_->AddItem(MenuItemData::Separator());
        popupMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Lock screen"), "Super+L", [this]() { LockScreen(); }));
    }
    if (ownsSession && UltraCanvasDesktopShell::CanEndSession()) {
        popupMenu_->AddItem(MenuItemData::Separator());
        popupMenu_->AddItem(MenuItemData::Action(Tr("Sign out..."), [this]() { ConfirmEndSession(SessionEnd::SignOut); }));
        popupMenu_->AddItem(MenuItemData::Action(Tr("Restart..."), [this]() { ConfirmEndSession(SessionEnd::Restart); }));
        popupMenu_->AddItem(MenuItemData::Action(Tr("Shut down..."), [this]() { ConfirmEndSession(SessionEnd::ShutDown); }));
    }
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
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
// a window. The panels and the toasts follow through area_.
void UltraDesktopWindow::FollowPrimaryScreen() {
    bool oneOfSeveral = false;
    const DesktopScreenInfo area = DesktopAreaNow(oneOfSeveral);
    if (area.width <= 0 || area.height <= 0) return;
    if (area.x == area_.x && area.y == area_.y && area.width == area_.width && area.height == area_.height) return;
    if (!UltraCanvasDesktopShell::IsAvailable()) {
        // Without a backend (macOS) the desktop is an ordinary window on
        // the system's own desktop: it stays where the person put it, and a
        // new one would open somewhere else, the old one closing under
        // their hands. What is measured from the screen follows - the
        // panels' and previews' bounds, the toasts' corner - and the bars
        // are built anew only when the info panel changes its form.
        const bool wasCompact = CompactInfoPanel();
        area_ = area;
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
    auto old = window_;
    // The old window's tree goes with it; the bars are built anew for the
    // new one (BuildLayout removes root_ from window_, which is the new one
    // by then, so it is taken off the old one here).
    if (old && root_) old->RemoveChild(root_);
    root_.reset();
    window_ = fresh;
    area_ = area;
    BuildLayout();
    RefreshDesktops();
    window_->Show();
    PlaceNotifications();
    if (old) {
        old->onWindowResize = nullptr;
        old->Close();
    }
}

int UltraDesktopWindow::ScreenX(float logicalX) const {
    return area_.x + (window_ ? window_->LogicalToPhysical(static_cast<int>(logicalX)) : static_cast<int>(logicalX));
}

int UltraDesktopWindow::ScreenY(float logicalY) const {
    return area_.y + (window_ ? window_->LogicalToPhysical(static_cast<int>(logicalY)) : static_cast<int>(logicalY));
}

void UltraDesktopWindow::CoverOtherScreens() {
    // The monitors outside what the desktop window covers (area_). Beside
    // Explorer, Explorer's desktop shows on them, with its icons; as the
    // shell on Windows, and on X11, where the session has no other desktop,
    // each gets a wallpaper window.
    const bool systemCovers = UltraCanvasDesktopShell::CanReplaceSystemDesktop() &&
                              UltraCanvasDesktopShell::IsSystemDesktopRunning();
    // Without a backend (macOS) the desktop is an ordinary window on the
    // system's own desktop, which has the other monitors: a window of
    // WindowType::Desktop is an ordinary window there too, and would open
    // as one more window, not as a monitor's wallpaper.
    const bool ownDesktop = UltraCanvasDesktopShell::IsAvailable();
    std::vector<DesktopScreenInfo> others;
    if (!systemCovers && ownDesktop) {
        for (const DesktopScreenInfo& screen : UltraCanvasDesktopShell::ListScreens()) {
            const bool inside = screen.x >= area_.x && screen.y >= area_.y &&
                                screen.x + screen.width <= area_.x + area_.width &&
                                screen.y + screen.height <= area_.y + area_.height;
            if (!inside) others.push_back(screen);
        }
    }
    const bool changed = others != otherScreens_;
    if (changed) {
        for (const auto& window : screenWindows_) {
            if (window && window->IsCreated()) window->Close();
        }
        otherScreens_ = others;
        screenWindows_.assign(others.size(), nullptr);
        screenWallpapers_.assign(others.size(), nullptr);
    }
    // A window closed since (Alt+F4) opens again, as does one that would not
    // open the last time - the others stay as they are.
    for (size_t i = 0; i < otherScreens_.size(); ++i) {
        if (screenWindows_[i] && screenWindows_[i]->IsCreated()) continue;
        OpenScreenWindow(i, changed);
    }
}

void UltraDesktopWindow::OpenScreenWindow(size_t index, bool report) {
    const DesktopScreenInfo& screen = otherScreens_[index];
    WindowConfig config;
    config.title = std::string("UltraDesktop ") + ULTRADESKTOP_VERSION;
    config.type = WindowType::Desktop;
    config.desktopArea = Rect2Di(screen.x, screen.y, screen.width, screen.height);
    config.backgroundColor = Bars().inset;
    auto window = CreateWindow(config);
    if (!window) {
        // Tried again at every check; said once.
        if (report) {
            debugOutput << "UltraDesktop: no window for the screen at " << screen.x << "," << screen.y << std::endl;
        }
        return;
    }
    auto wallpaper = std::make_shared<UltraCanvasImageElement>("ScreenWallpaper" + std::to_string(index), 0, 0, 0, 0);
    wallpaper->SetFitMode(ImageFitMode::Cover);
    LoadWallpaper(*wallpaper);
    int width = 0, height = 0;
    window->GetWindowSize(width, height);
    wallpaper->SetElementAbsolutePosition(Point2Df(0, 0));
    wallpaper->SetElementSize(Size2Df(static_cast<float>(std::max(1, width)), static_cast<float>(std::max(1, height))));
    window->AddChild(wallpaper);
    UltraCanvasImageElement* picture = wallpaper.get();
    window->onWindowResize = [picture](int w, int h) {
        picture->SetElementSize(Size2Df(static_cast<float>(std::max(1, w)), static_cast<float>(std::max(1, h))));
    };
    window->Show();
    screenWindows_[index] = window;
    screenWallpapers_[index] = wallpaper;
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
                    "UltraDesktop", nullptr, window_.get());
        }
        return;
    }
    debugOutput << "UltraDesktop: not the desktop at sign-in: " << error << std::endl;
    UltraCanvasDialogManager::ShowWarning(Tr("UltraDesktop could not take the place of the Windows desktop.") + "\n\n" + error,
                                          "UltraDesktop", nullptr, window_.get());
}

void UltraDesktopWindow::SwitchBackToSystemDesktop() {
    std::string error;
    if (!UltraCanvasDesktopShell::RestoreSystemDesktop(&error)) {
        debugOutput << "UltraDesktop: the Windows desktop not restored: " << error << std::endl;
        UltraCanvasDialogManager::ShowWarning(Tr("The Windows desktop could not be restored.") + "\n\n" + error,
                                              "UltraDesktop", nullptr, window_.get());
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
                                              window_.get());
    }, window_.get());
}

// ===== THE NUMBERS PROGRAMS PUT ON THEIR ICONS =====

void UltraDesktopWindow::StartLauncherCounts() {
    std::string error;
    if (!launcherCounts_.Start([this]() { countsDirty_.store(true); }, &error)) {
        debugOutput << "UltraDesktop: the programs' numbers are not shown on their buttons: " << error << std::endl;
    }
}

void UltraDesktopWindow::UpdateRunningBadge(RunningGroup& group) {
    if (!running_) return;
    const int fromProgram = ProgramNumber(&group.identity, nullptr);
    const int windows = static_cast<int>(group.windows.size());
    const bool isProgram = fromProgram > 0;
    const int badge = isProgram ? fromProgram : (windows > 1 ? windows : 0);
    if (badge == group.badge && isProgram == group.badgeIsProgram) return;
    group.badge = badge;
    group.badgeIsProgram = isProgram;
    if (badge <= 0) {
        running_->ClearItemBadge(group.itemId);
        return;
    }
    // Red asks to be read (a message waits); grey only counts windows.
    if (auto b = running_->SetItemBadgeCount(group.itemId, badge)) {
        b->SetVariant(isProgram ? BadgeVariant::Danger : BadgeVariant::Neutral);
    }
}

void UltraDesktopWindow::UpdatePinnedBadges() {
    auto bar = pinsBar_.lock();
    if (!bar) return;
    // A pinned program that runs has its number on the running button.
    std::set<std::string> running;
    for (const auto& [key, group] : runningGroups_) {
        if (const UCDesktopEntry* entry = UltraCanvasDesktopShell::MatchApplication(group.identity, Applications())) {
            running.insert(PinKey(*entry));
        }
    }
    for (const UCDesktopEntry& entry : pinnedEntries_) {
        const std::string key = PinKey(entry);
        const std::string itemId = "pin:" + key;
        const int number = running.count(key) ? 0 : ProgramNumber(nullptr, &entry);
        auto shown = pinBadges_.find(itemId);
        if (shown != pinBadges_.end() && shown->second == number) continue;
        pinBadges_[itemId] = number;
        if (number <= 0) {
            bar->ClearItemBadge(itemId);
        } else if (auto b = bar->SetItemBadgeCount(itemId, number)) {
            b->SetVariant(BadgeVariant::Danger);
        }
    }
}

int UltraDesktopWindow::ProgramNumber(const DesktopWindowInfo* window, const UCDesktopEntry* entry) const {
    // The names the program goes by, in lower case and bare: its class and
    // instance, its entry's StartupWMClass=, the entry's file and its
    // program without ".desktop" / ".exe".
    std::vector<std::string> names;
    const auto add = [&names](const std::string& raw, bool isPath) {
        std::string name = isPath ? PathToUtf8(PathFromUtf8(raw).filename()) : raw;
        name = LowerAscii(name);
        for (const char* suffix : {".desktop", ".exe"}) {
            const size_t n = std::strlen(suffix);
            if (name.size() > n && name.compare(name.size() - n, n, suffix) == 0) name.resize(name.size() - n);
        }
        if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    };
    if (window) {
        add(window->appClass, false);
        add(window->appName, false);
    }
    if (entry) {
        add(entry->startupWMClass, false);
        add(entry->entryFile, true);
        add(entry->program, true);
    }
    int number = 0;
    if (launcherCounts_.IsRunning()) {
        if (window) number = launcherCounts_.CountFor(*window);
        if (number == 0 && entry) {
            for (const auto& [id, count] : launcherCounts_.Counts()) {
                std::string stem = LowerAscii(id);
                if (stem.size() > 8 && stem.compare(stem.size() - 8, 8, ".desktop") == 0) stem.resize(stem.size() - 8);
                if (std::find(names.begin(), names.end(), stem) != names.end()) number = std::max(number, count);
            }
        }
    }
    for (const std::string& name : names) {
        auto notice = programNotices_.find(name);
        if (notice != programNotices_.end()) number = std::max(number, notice->second);
    }
    return number;
}

// ===== THE NOTIFICATION AREA =====

void UltraDesktopWindow::StartTray() {
    std::string error;
    if (!trayHost_.Start([this]() { trayDirty_.store(true); }, &error)) {
        debugOutput << "UltraDesktop: the tray icons are not shown: " << error << std::endl;
    }
}

void UltraDesktopWindow::StartDesktopShortcuts() {
    // Beside Explorer the Win key is the Start menu's and Win+L is Windows'
    // own; as the shell, and on Linux, they are this desktop's.
    const bool ownsSession = shellSession_ || !UltraCanvasDesktopShell::CanReplaceSystemDesktop();
    if (!ownsSession) return;
    std::string error;
    const bool apps = appsShortcut_.Start("Super", [this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([this]() { OpenAppStarter(); });
        }
    }, &error);
    if (!apps) debugOutput << "UltraDesktop: the Super key does not open the applications: " << error << std::endl;
    // Alt+Tab: the overview of the open windows. Taken from the system (a
    // low-level hook on Windows, where the shell's own switcher is a bare
    // row of icons without Explorer; a grab on X11, which fails where the
    // window manager keeps Alt+Tab - that one stays).
    error.clear();
    const bool switching = switchShortcut_.StartExclusive("Alt+Tab", [this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([this]() { SwitchWindows(1); });
        }
    }, &error);
    if (switching) {
        error.clear();
        if (!switchBackShortcut_.StartExclusive("Alt+Shift+Tab", [this]() {
                if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                    app->PostToUIThread([this]() { SwitchWindows(-1); });
                }
            }, &error)) {
            debugOutput << "UltraDesktop: Alt+Shift+Tab does not go back in the overview: " << error << std::endl;
        }
    } else {
        debugOutput << "UltraDesktop: Alt+Tab does not open the window overview: " << error << std::endl;
    }
    if (!UltraCanvasDesktopShell::CanLockSession()) return;
    error.clear();
    const bool lock = lockShortcut_.Start("Super+L", [this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([this]() { LockScreen(); });
        }
    }, &error);
    if (!lock) debugOutput << "UltraDesktop: Super+L does not lock the screen: " << error << std::endl;
}

void UltraDesktopWindow::StartSnipShortcut() {
    // Super+Shift+S from any window, as the Windows snipping tool: an area
    // in UltraSnip. The shortcut's thread hands the press to the UI thread.
    std::string error;
    const bool started = snipShortcut_.Start("Super+Shift+S", [this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([this]() { OpenSnip({"--rectangle"}); });
        }
    }, &error);
    if (!started) debugOutput << "UltraDesktop: Super+Shift+S does not open UltraSnip: " << error << std::endl;
}

void UltraDesktopWindow::SwitchWindows(int step) {
    if (!window_) return;
    if (switcher_ && switcher_->IsOpen()) {
        switcher_->Step(step);
        return;
    }
    // The windows the taskbar would show, the tool applications included,
    // of the virtual desktop in view: the most recently used first, then the
    // others in the window list's order.
    const std::vector<DesktopWindowInfo> windows = UltraCanvasDesktopShell::ListWindows();
    std::vector<const DesktopWindowInfo*> shown;
    for (const DesktopWindowInfo& w : windows) {
        if (w.skipTaskbar || w.appClass == "UltraDesktop") continue;
        if (currentDesktop_ >= 0 && w.virtualDesktop >= 0 && w.virtualDesktop != currentDesktop_) continue;
        shown.push_back(&w);
    }
    // Windows that are gone leave the order.
    recentWindows_.erase(std::remove_if(recentWindows_.begin(), recentWindows_.end(),
                                        [&windows](uint64_t id) {
                                            return std::none_of(windows.begin(), windows.end(),
                                                                [id](const DesktopWindowInfo& w) { return w.id == id; });
                                        }),
                         recentWindows_.end());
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
    // Alt+Tab opens on the window before the one in front, Alt+Shift+Tab on
    // the one used longest ago.
    const int count = static_cast<int>(items.size());
    const int selected = count < 2 ? 0 : (step > 0 ? 1 : count - 1);
    const float scale = window_->LogicalToPhysical(1000) / 1000.0f;
    switcher_->Show(items, selected, area_.x, area_.y, area_.width, area_.height, scale);
}

void UltraDesktopWindow::RefreshTray() {
    if (!info_ || !trayHost_.IsRunning()) return;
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
    std::set<std::string> wanted;
    for (const DesktopTrayIcon& icon : icons) wanted.insert(kTrayPrefix + icon.id);
    // Every icon's menu, also of those behind the button.
    trayMenus_.clear();
    for (const DesktopTrayIcon& icon : trayList_) trayMenus_[kTrayPrefix + icon.id] = icon.menu;

    // Gone icons leave the panel.
    for (auto it = trayIcons_.begin(); it != trayIcons_.end();) {
        if (wanted.count(it->first) == 0) {
            info_->RemoveItem(it->first);
            trayTooltips_.erase(it->first);
            it = trayIcons_.erase(it);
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
            const int at = info_->GetItemIndex(item.id);
            if (at >= 0 && (first < 0 || at < first)) first = at;
        }
        return first;
    };

    // The button to the others: there while there are any, and the first of
    // the tray's part.
    if (others && info_->GetItemIndex(kTrayOther) < 0) {
        auto other = info_->AddButton(kTrayOther, "", IconPath("other.svg"), [this]() { OpenTrayPanel(); });
        StyleBarButton(other);
        other->SetElementSize(Size2Df(static_cast<float>(InfoButtonSize()), static_cast<float>(InfoButtonSize())));
        other->SetIconSize(InfoIconSize(), InfoIconSize());
        other->SetTooltip(Tr("Other programs' tray icons"));
        int to = firstService();
        for (const auto& [shownId, file] : trayIcons_) {
            const int at = info_->GetItemIndex(shownId);
            if (at >= 0 && (to < 0 || at < to)) to = at;
        }
        const int from = info_->GetItemIndex(kTrayOther);
        if (to >= 0 && from > to) info_->MoveItem(from, to);
    } else if (!others && info_->GetItemIndex(kTrayOther) >= 0) {
        info_->RemoveItem(kTrayOther);
    }

    for (const DesktopTrayIcon& icon : icons) {
        const std::string itemId = kTrayPrefix + icon.id;
        std::shared_ptr<UltraCanvasButton> button;
        auto known = trayIcons_.find(itemId);
        if (known == trayIcons_.end()) {
            // A program without a picture still gets a button: its initial.
            std::string text;
            if (icon.iconFile.empty() && !icon.appClass.empty()) {
                text = icon.appClass.substr(0, 1);
                std::transform(text.begin(), text.end(), text.begin(),
                               [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            }
            const std::string id = icon.id;
            button = info_->AddButton(itemId, text, icon.iconFile, [this, id, itemId]() {
                if (info_) info_->ClearItemBadge(itemId);   // the balloon was seen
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
            const int from = info_->GetItemIndex(itemId);
            const int to = firstService();
            if (to >= 0 && from > to) info_->MoveItem(from, to);
            trayIcons_[itemId] = icon.iconFile;
        } else {
            button = std::dynamic_pointer_cast<UltraCanvasButton>(info_->GetWidget(itemId));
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
        if (trayTooltips_[itemId] != tooltip) {
            trayTooltips_[itemId] = tooltip;
            button->SetTooltip(tooltip);
        }
    }
    // A balloon, also of a program whose icon is behind the button.
    for (const DesktopTrayIcon& icon : trayList_) {
        if (icon.balloonSerial != 0 && trayBalloons_[icon.id] != icon.balloonSerial) {
            trayBalloons_[icon.id] = icon.balloonSerial;
            ShowTrayBalloon(icon);
        }
    }
    info_->InvalidateLayout();
    info_->RequestRedraw();
    if (trayPanel_ && trayPanel_->IsOpen()) trayPanel_->Refresh();
}

void UltraDesktopWindow::OpenTrayPanel() {
    if (!window_ || !info_) return;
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
    info_->ClearItemBadge(kTrayOther);   // a balloon's marker: the icons are looked at now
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
    if (!window_) return;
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
    popupMenu_->OpenMenu(Point2Di(windowX - 250, windowY), *window_, settings);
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
    if (!info_) return;
    const std::string itemId = kTrayPrefix + icon.id;
    if (info_->GetItemIndex(itemId) < 0) {
        // Its icon is behind the "Other" button: the marker is on that.
        if (info_->GetItemIndex(kTrayOther) >= 0) info_->SetItemBadgeDot(kTrayOther, kMarkerActive);
        return;
    }
    info_->SetItemBadgeDot(itemId, kMarkerActive);
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(info_->GetWidget(itemId))) {
        const std::string text = title + (icon.balloonText.empty() ? "" : ": " + icon.balloonText);
        trayTooltips_[itemId] = text;
        button->SetTooltip(text);
    }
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
    if (!window_) return;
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
    popupMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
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

    // Super+V from any window. The shortcut's thread hands the press to the UI thread.
    std::string error;
    const bool started = clipboardShortcut_.Start("Super+V", [this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([this]() { ToggleClipboardPanel(false); });
        }
    }, &error);
    if (!started) debugOutput << "UltraDesktop: Super+V does not open the clipboard: " << error << std::endl;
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
    if (!clipboardPanel_ || !window_) return;
    if (clipboardPanel_->IsOpen()) {
        clipboardPanel_->Close();
        return;
    }
    // The window the paste goes to: the focused one for Super+V, the last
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
    // On the desktop's own monitor: beside the button, or centred for Super+V.
    clipboardPanel_->SetScreenArea(area_.x, area_.y, area_.width, area_.height);
    clipboardPanel_->SetParentWindow(window_.get());
    if (besideButton && clipboardButton_) {
        const Rect2Df bounds = clipboardButton_->GetBoundsInWindow();
        if (DockLayout()) {
            clipboardPanel_->Open(ScreenX(bounds.x + bounds.width), ScreenY(bounds.y + bounds.height + 8),
                                  std::move(target));
        } else if (PanelLayout()) {
            // Right of the panel: Open takes the top-right corner.
            clipboardPanel_->Open(ScreenX(static_cast<float>(kPanelWidth) + 10) +
                                          window_->LogicalToPhysical(clipboardPanel_->Width()),
                                  ScreenY(bounds.y - 8), std::move(target));
        } else {
            clipboardPanel_->Open(ScreenX(bounds.x - 10), ScreenY(bounds.y - 8), std::move(target));
        }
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
                                nullptr, window_.get());
        return;
    }
    history_->MarkUsed(entryId);
}

void UltraDesktopWindow::OpenClipboardApplication(const std::vector<std::string>& arguments) {
    std::string error;
    if (UltraCanvasDesktopShell::LaunchProgram("UltraClipboard", arguments, &error)) return;
    UltraCanvasAlert::Error(TrF("UltraClipboard could not be started: {0}", error), Tr("Clipboard"), nullptr, window_.get());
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
    if (!clipboardButton_) return;
    clipboardButton_->SetIcon(clipboardPaused_ ? IconPath("clipboard-paused.svg")
                                               : AppIconPath("UltraClipboard.svg"));
    clipboardButton_->SetUseIconAsMask(clipboardPaused_);
    clipboardButton_->SetTooltip(clipboardPaused_
            ? Tr("UltraClipboard: the clipboard history - recording is paused (Super+V: the quick panel)")
            : Tr("UltraClipboard: the clipboard history (Super+V: the quick panel)"));
}

void UltraDesktopWindow::ShowClipboardButtonMenu(int windowX, int windowY) {
    if (!window_ || !history_) return;
    popupMenu_ = std::make_shared<UltraCanvasMenu>("ClipboardButtonMenu", 0, 0, 240, 0);
    popupMenu_->SetMenuType(MenuType::PopupMenu);
    popupMenu_->AddItem(MenuItemData::Header(Tr("Clipboard history")));
    popupMenu_->AddItem(MenuItemData::Action(clipboardPaused_ ? Tr("Resume recording") : Tr("Pause recording"),
                                             [this]() { SetClipboardRecording(clipboardPaused_); }));
    popupMenu_->AddItem(MenuItemData::Action(Tr("Quick panel (Super+V)"), [this]() { ToggleClipboardPanel(true); }));
    popupMenu_->AddItem(MenuItemData::Separator());
    popupMenu_->AddItem(MenuItemData::Action(Tr("Clear history\xE2\x80\xA6"), [this]() {
        UltraCanvasAlert::Confirm(Tr("Remove every entry from the clipboard history? Pinned entries stay."),
                                  Tr("Clear clipboard history"), [this](bool yes) {
                                      if (!yes || !history_) return;
                                      history_->Clear(false);
                                      if (clipboardPanel_) clipboardPanel_->Refresh();
                                  }, window_.get());
    }));
    PopupElementSettings settings;
    popupMenu_->OpenMenu(Point2Di(windowX - 250, windowY), *window_, settings);
}

} // namespace UltraDesktop

// Apps/UOSSettings/ui/UOSSettingsWindow.cpp
// The UOS-Settings window: page tree | page, Close at the foot - the layout
// of UltraFiler's settings window. See UOSSettingsWindow.h.
// Version: 0.38.0 - Desktop: the picture of the screens shows what each is: a monitor on its stand, a
//                  laptop with its keyboard, a tablet
// Version: 0.37.0 - Desktop: a screen's size in inches and its DPI beside its resolution, which is the
//                  monitor's own also where the system enlarges everything
// Version: 0.36.0 - Desktop: a screen is called by the monitor's name ("DELL U2720Q"), a laptop's own
//                  by the laptop's, in the picture of the screens and over the chosen one's settings
// Version: 0.35.1 - Desktop: no wallpaper size to choose while a round Earth is shown, always whole
// Version: 0.35.0 - Desktop: how the wallpaper fits the screen, and the live Earth in its place -
//                  which picture, how often a new one, in high resolution or not
// Version: 0.34.0 - Desktop: "Traffic graph" and "Traffic icons" removed, as the desktop's upload and
//                  download icons are
// Version: 0.33.0 - Handling > Taskbar: Apps shown - all on every taskbar, or on each its screen's
//                  (appsShown_); the texts call the bar with the clock the toolbar, as the pages do
// Version: 0.32.0 - Desktop: with more than one screen a picture of them on top, and under it the
//                  chosen screen's own layout, taskbar and toolbar, each at an edge or not shown;
//                  Handling > Taskbar: the running applications' order - last used first or manual
// Version: 0.31.3 - Desktop: the note for a copy that cannot switch desktops (the MSIX one) is
//                  translated, its "At sign-in" heading with it
// Version: 0.31.2 - Desktop > At sign-in: "UltraDesktop instead of Explorer" only where Windows
//                  can make that switch (not Windows 10), with the reason where it cannot; an
//                  account that already runs instead keeps its choice in the list
// Version: 0.31.1 - Desktop: the note under "At sign-in" says that Windows' Settings and the
//                  other Store apps open instead of Explorer on Windows 11 only
// Version: 0.31.0 - Desktop: "Tool order" - the right bar's tools most used first, or in a fixed
//                  order (toolOrder_)
// Version: 0.30.0 - Launcher > Display: Removed apps, and a button that shows them again
// Version: 0.29.0 - Launcher > Display: Card style (classic, or the sub-categories in boxes) and
//                  Card headings (the category names' size)
// Version: 0.28.1 - Launcher > Display: Cards first in the Apps window's choices (the default)
// Version: 0.28.0 - Desktop: "Dim the screen after", "Suspend on battery after", "Suspend on mains
//                  power after", each a time or never (idleDim_, idleSuspendBattery_, idleSuspendMains_)
// Version: 0.27.0 - Desktop: the two battery warnings, each at a level or off (batteryLow_, batteryCritical_)
// Version: 0.26.0 - Launcher > Display: the Apps window's rows moved here from Desktop, and
//                  App icons - each icon alone or on a background plate (appsIconPlate_)
// Version: 0.25.0 - Desktop: the Apps window as group boxes, cards or a tree (appsDisplay_)
// Version: 0.24.1 - Desktop > Info bar: the note names the switch in an icon's menu, not "Hide this icon"
// Version: 0.24.0 - Desktop > Widgets: the weather's place, units and refresh, the stocks source and the Finnhub key
// Version: 0.23.0 - Desktop: the span of the traffic panel's graph
// Version: 0.22.0 - Desktop: the desktop's layout, chosen from three pictures
// Version: 0.21.0 - Language > Formats: numbers, dates and times from the system's regional settings or the
//                   language (Language.conf's formats=), with an example of each
// Version: 0.20.0 - Language > Translations is gone: the localisation editor is
//                  UOS-Localisation, a program of its own, which the Language
//                  page's "Translate applications..." button starts
// Version: 0.18.1 - the scrolled pages and tables take the theme's scrollbars
//                  (ContainerStyle::FromTheme), not the light default
// Version: 0.18.0 - Desktop > Theme is the system look (Appearance.conf), the
//                  same as Appearance > Look: one look for every application
// Version: 0.19.0 - the Desktop page's captions and the Global / Individual, folder and emoji switches go through Tr;
//                  the caption column is as wide as its widest caption
// Version: 0.18.0 - Appearance > Look: Light text, Firm or Plain (Appearance.conf's lighttext)
// Version: 0.17.0 - Desktop > Info bar: a switch for each icon of the desktop's
//                  info panel; --page opens the window on a page (ShowSettingsPage)
// Version: 0.16.0 - Desktop: the battery's percentage badge, on or off
// Version: 0.15.0 - every text through Tr / TrF / TrN; the window's colours and sizes are the theme's (the kit's functions)
// Version: 0.14.0 - Appearance > Look: Appearance.conf (the look, accent, font, size, scale, contrast)
//                  with a preview strip styled from the theme the choices give
// Version: 0.13.0 - Network > Proxy: the proxy every ULTRA OS application connects
//                  through (Proxy.conf, the shared proxy settings dialog)
// Version: 0.12.0 - Desktop: where files dropped on the wallpaper go
// Version: 0.11.0 - Desktop: the bars' theme (dark or light)
// Version: 0.10.0 - on UltraCanvasSettingsPageKit (the window, the tree, the bottom bar,
//                   the page switching, MakeLabel); the logo as the kit's sidebar header
// Version: 0.9.0 - Desktop: the Sticker board's card display and hover preview size
// Version: 0.8.1 - the Language and Translations pages, the page tree and the window's buttons go through Tr
// Version: 0.8.0 - Language > Translations: the localisation editor (UltraCanvasLocalisationEditor)
// Version: 0.7.0 - the Language page: the language every application shows, Language.conf
// Version: 0.6.1 - the ULTRA OS logo over the page tree
// Version: 0.6.0 - Desktop: "Start with the desktop" (ChatCube, UltraMail)
// Version: 0.5.1 - Desktop: from an MSIX package, why "At sign-in" is missing
// Version: 0.5.0 - Notifications > Registrations: listed, and removed with one button
// Version: 0.4.0 - Appearance > Emoji: colour, black and white, or the system's
// Version: 0.3.0 - Desktop: the Windows desktop, beside Explorer, or instead of it
// Version: 0.2.0 - Desktop: UltraDesktop in place of the Windows desktop
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS

#include "UOSSettingsWindow.h"

#include "UltraCanvasCheckbox.h"
#include "UltraDesktopSettings.h"   // Apps/UltraDesktop: the desktop's settings file
#include "UltraDesktopBatteryWatch.h"   // the battery warnings' levels
#include "UltraDesktopIdleWatch.h"      // the times offered for dimming and suspending
#include "UltraCanvasSystemPower.h"     // whether something else dims and suspends here
#include "UltraDesktopWidgetFeeds.h"   // the place search, WeatherPlace

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasEmojiSettings.h"
#include "UltraCanvasAppearanceSettings.h"
#include "UltraCanvasApplication.h"   // GetInstalledFontFamilies, the host appearance
#include "UltraCanvasTheme.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasFileDialogSettings.h"
#include "UltraCanvasHardwareInfo.h"   // the laptop's model
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasUtils.h"   // NormalizePath
#include "UltraCanvasConfig.h"  // GetResourcesDir
#include "UltraLocalisation/UltraLocalisation.h"
#include "IODeviceManager/UltraCanvasIODeviceTlsTrust.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"   // PathToUtf8
#include "UltraCanvasProxySettingsDialog.h"   // the shared Proxy page
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTextWrapping.h"   // Ellipsize
#include "UltraCanvasTreeView.h"
#include "UltraCanvasWindow.h"

#include <ctime>
#include <optional>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <cstdlib>
#include <set>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace UOSSettings {

namespace {
    // The look of UltraFiler's settings window, so the two read as one
    // family: the framework's settings page kit.
    using SettingsPageKit::TitleFontSize;
    // The Apps window's choices: when a category is split (0 = never) and
    // how many applications Recent shows.
    constexpr int kAppsSplitChoices[] = {0, 4, 6, 8, 10, 12, 16, 20};
    constexpr int kRecentShownChoices[] = {4, 6, 8, 10, 12, 16, 24};
    // The size of a card's heading, the category's name, in px.
    constexpr int kCardHeadingChoices[] = {10, 11, 12, 13, 14, 16, 18, 20, 24};

    template <size_t N>
    int NearestChoice(const int (&choices)[N], int value) {
        int best = 0;
        for (size_t i = 0; i < N; ++i) {
            if (std::abs(choices[i] - value) < std::abs(choices[best] - value)) best = static_cast<int>(i);
        }
        return best;
    }

    template <size_t N>
    int ChoiceAt(const int (&choices)[N], int index, int fallback) {
        return index >= 0 && static_cast<size_t>(index) < N ? choices[index] : fallback;
    }
    // The type scale and the colours are the kit's; the widths are this
    // window's own (its pages are wider than a dialog's).
    using SettingsPageKit::TextFontSize;
    using SettingsPageKit::NoteFontSize;
    using SettingsPageKit::TextColor;
    using SettingsPageKit::NoteTextColor;
    using SettingsPageKit::PageBackground;
    // The window's own colours are the theme's roles, as the kit's are.
    inline Color MutedTextColor()   { return UltraCanvasTheme::Current().roles.inkMuted; }
    inline Color RuleColor()        { return UltraCanvasTheme::Current().roles.line; }
    inline Color HeaderBackground() { return UltraCanvasTheme::Current().roles.well; }
    constexpr int kSidebarWidth = 180;
    // The ULTRA OS logo over the page tree: ultraos-logo-light.png, 384 x 200.
    constexpr int kLogoWidth = 132;
    constexpr int kLogoHeight = 132 * 200 / 384;
    using SettingsPageKit::kPagePadding;
    constexpr int kTextWidth   = 520;
    constexpr int kNoteWidth   = 510;

    // Table geometry: the application column and the switch column are
    // fixed, the folder column takes the rest.
    constexpr int kAppColumnWidth    = 170;
    constexpr int kScopeColumnWidth  = 180;
    constexpr int kRowHeight         = 34;
    constexpr int kScopeSwitchHeight = 24;
    // Room at the right of every row for the rows' vertical scrollbar, which
    // is drawn over them; the header keeps the same so the columns line up.
    constexpr int kScrollbarRoom = 22;

    constexpr const char* kPageDesktop        = "desktop";
    constexpr const char* kPageInfoBar        = "desktop/info-bar";
    constexpr const char* kPageWidgets        = "desktop/widgets";
    constexpr const char* kSectionHandling    = "handling";
    constexpr const char* kPageHandlingTaskbar = "handling/taskbar";
    constexpr const char* kSectionLauncher    = "launcher";
    constexpr const char* kPageLauncherDisplay = "launcher/display";
    constexpr const char* kSectionFileDialogs = "file-dialogs";
    constexpr const char* kPageLastFolder     = "file-dialogs/last-folder";
    constexpr const char* kSectionAppearance  = "appearance";
    constexpr const char* kPageEmoji          = "appearance/emoji";
    constexpr const char* kPageLook           = "appearance/look";
    constexpr const char* kPageLanguage       = "language";
    constexpr const char* kSectionNotifications = "notifications";
    constexpr const char* kPageRegistrations  = "notifications/registrations";
    constexpr const char* kSectionDevices     = "devices";
    constexpr const char* kPageCertificates   = "devices/certificates";
    constexpr const char* kSectionNetwork     = "network";
    constexpr const char* kPageProxy          = "network/proxy";

    // Notification registrations table: the application column is fixed, the
    // click handler takes the rest.
    constexpr int kRegistrationAppColumnWidth = 230;

    // Trusted certificates table: the name, address and button columns are
    // fixed, the key takes the rest.
    constexpr int kDeviceColumnWidth  = 150;
    constexpr int kAddressColumnWidth = 170;
    constexpr int kForgetColumnWidth  = 90;

    // Segment order of the emoji switch.
    constexpr int kSegmentEmojiColour     = 0;
    constexpr int kSegmentEmojiMonochrome = 1;
    constexpr int kSegmentEmojiSystem     = 2;

    // One width for a column of captions: the widest caption's, measured in
    // the font it is drawn in, so a translated caption is never cut short
    // ("Anzahl zuletzt verwendeter" was, at the 130 px the English ones
    // need) - between 130 px and 320 px at 12 pt, past which a caption is
    // shortened rather than the fields squeezed away.
    void FitCaptionColumn(const std::vector<std::shared_ptr<UltraCanvasLabel>>& captions) {
        const float scale = TextFontSize() / 12.0f;
        float widest = 130.0f * scale;
        if (auto ctx = CreateRenderContext(Size2Di(4, 4), nullptr)) {
            for (const auto& caption : captions) {
                ctx->SetFontStyle(caption->GetStyle().fontStyle);
                const float width = static_cast<float>(ctx->GetTextDimensions(caption->GetText(), Size2Di(0, 0)).width) + 8.0f;
                widest = std::max(widest, width);
            }
        } else {
            widest = 180.0f * scale;   // no measuring: room for most captions
        }
        widest = std::min(widest, 320.0f * scale);
        for (const auto& caption : captions) caption->size.width = CSSLayout::Dimension::Px(static_cast<int>(std::ceil(widest)));
    }

    // The desktop's screens: how high their picture may be, and the frame
    // of the button around each.
    constexpr int kScreensHeight = 150;
    constexpr int kScreenFrame = 5;
    constexpr int kChosenBorder = 2;   // of it, the line in the accent colour
    // The taskbar and toolbar rows' value beside the edges' names.
    constexpr const char* kBarNotShown = "off";

    // A picture that is a choice (a screen, a layout): the chosen one in a
    // frame of the accent colour, which the pressed look alone hardly shows
    // around a picture. Again after every theme change.
    void ShowChosen(UltraCanvasUIElement& element) {
        auto& button = static_cast<UltraCanvasButton&>(element);
        const auto& roles = UltraCanvasTheme::Current().roles;
        button.SetBorder(kChosenBorder, button.IsPressed() ? roles.accent : roles.line);
    }

    // Read once: neither its model nor its build changes.
    const SystemInfo& ThisComputer() {
        static const SystemInfo system = UltraCanvasHardwareInfo::GetSystem();
        return system;
    }

    // What a person calls a screen: `shown` in its picture, `full` in words
    // beside its number.
    struct ScreenTitle {
        std::string shown;
        std::string full;
    };

    // The monitor's own name, the one on its case: "DELL U2720Q". A laptop's
    // panel has none, so it goes by the laptop's: "XPS 13 9310", "Built-in
    // screen of XPS 13 9310". Where the monitor does not say, the name of
    // its connection ("HDMI-1", "DISPLAY2") is all there is.
    ScreenTitle TitleOfScreen(const DesktopScreenInfo& screen) {
        if (screen.builtIn) {
            static const std::string computer = UltraCanvasHardwareInfo::GetComputerModelName(ThisComputer());
            if (!computer.empty()) return {computer, TrF("Built-in screen of {0}", computer)};
            // macOS has a name for the panel: "Built-in Retina Display".
            const std::string panel = screen.model.empty() ? Tr("Built-in screen") : screen.model;
            return {panel, panel};
        }
        const std::string& name = screen.model.empty() ? screen.name : screen.model;
        return {name, name};
    }

    // "27″, 3840 × 2160, 163 DPI"; the resolution alone where the monitor
    // does not say how large it is.
    std::string MeasuresOfScreen(const DesktopScreenInfo& screen) {
        std::string text;
        const double inches = screen.DiagonalInches();
        if (inches > 0) {
            // As monitors are sold: with a decimal (15.6, 23.8), but a 27-inch
            // one whose rounded measures come to 27.15 is no 27.2.
            constexpr double kNearWhole = 0.18;
            const double whole = std::round(inches);
            const bool isWhole = std::abs(inches - whole) < kNearWhole;
            text = UltraLocalisation::FormatNumber(isWhole ? whole : inches, isWhole ? 0 : 1) + "″, ";
        }
        text += std::to_string(screen.pixelWidth) + " × " + std::to_string(screen.pixelHeight);
        if (inches > 0) text += ", " + TrF("{0} DPI", std::to_string(std::lround(screen.Dpi())));
        return text;
    }

    std::string EscapedForSvg(const std::string& text) {
        std::string escaped;
        for (const char c : text) {
            switch (c) {
                case '&': escaped += "&amp;"; break;
                case '<': escaped += "&lt;"; break;
                case '>': escaped += "&gt;"; break;
                default:  escaped += c; break;
            }
        }
        return escaped;
    }

    // What a screen is drawn as.
    enum class ScreenShape { Monitor, Laptop, Tablet };

    ScreenShape ShapeOfScreen(const DesktopScreenInfo& screen) {
        if (!screen.builtIn) return ScreenShape::Monitor;
        switch (UltraCanvasHardwareInfo::GetComputerForm(ThisComputer())) {
            case ComputerForm::AllInOne: return ScreenShape::Monitor;
            case ComputerForm::Tablet:   return ScreenShape::Tablet;
            // Also where the firmware does not say, or says "Desktop": a
            // panel inside the computer is a laptop's nearly always.
            default:                     return ScreenShape::Laptop;
        }
    }

    // What stands under a screen drawn that high: a monitor's stand, a
    // laptop's keyboard seen from its edge.
    constexpr int kTallestStand = 18;
    int StandHeight(ScreenShape shape, int screenHeight) {
        switch (shape) {
            case ScreenShape::Monitor: return std::clamp(screenHeight / 7, 8, kTallestStand);
            case ScreenShape::Laptop:  return std::clamp(screenHeight / 12, 5, 9);
            default:                   return 0;
        }
    }

    // One screen in the picture of the screens, as what it is - a monitor, a
    // laptop, a tablet - and on it a wallpaper, the bars the desktop has
    // there, the screen's number and what it is called. `fullHeight` is the
    // screen's; the picture is StandHeight higher. Schematic, as the layouts'
    // pictures: the bars are a little thicker than to scale, dark in either
    // look, as they are on those.
    std::string ScreenPicture(ScreenShape shape, int fullWidth, int fullHeight, const UltraDesktop::ScreenBars& bars,
                              int number, const std::string& name) {
        using Edge = UltraDesktop::TaskbarEdge;
        const int stand = StandHeight(shape, fullHeight);
        std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + std::to_string(fullWidth) +
                          "\" height=\"" + std::to_string(fullHeight + stand) + "\" viewBox=\"0 0 " +
                          std::to_string(fullWidth) + " " + std::to_string(fullHeight + stand) + "\"><defs><linearGradient id=\"w\" x1=\"0\" y1=\"0\" x2=\"0\" y2=\"1\">"
                          "<stop offset=\"0\" stop-color=\"#16324a\"/><stop offset=\"1\" stop-color=\"#2f8aa3\"/>"
                          "</linearGradient></defs>";
        const auto box = [&svg](int x, int y, int w, int h, const char* fill, int round) {
            svg += "<rect x=\"" + std::to_string(x) + "\" y=\"" + std::to_string(y) + "\" width=\"" + std::to_string(w) +
                   "\" height=\"" + std::to_string(h) + "\" rx=\"" + std::to_string(round) + "\" fill=\"" + fill + "\"/>";
        };
        // The case; the line around it sets it off from a dark page.
        constexpr const char* kCase = "#26282c";
        constexpr const char* kStand = "#8d939b";
        constexpr const char* kStandShade = "#6c727a";
        // A laptop's keyboard is seen a little from above, so it is wider
        // than the lid; the lid keeps the screen's proportions.
        const int inset = shape == ScreenShape::Laptop ? std::clamp(fullWidth / 24, 3, 8) : 0;
        const int caseWidth = fullWidth - 2 * inset;
        const int caseHeight = fullHeight * caseWidth / std::max(1, fullWidth);
        const int caseTop = fullHeight - caseHeight;
        const int rim = shape == ScreenShape::Tablet ? std::clamp(fullHeight / 20, 4, 6) : std::clamp(fullHeight / 40, 3, 4);
        if (shape == ScreenShape::Monitor) {
            const int neck = std::clamp(fullWidth / 9, 6, 26);
            const int foot = std::min(fullWidth, std::max(3 * neck, 18));
            constexpr int kFoot = 4;
            box((fullWidth - neck) / 2, fullHeight - 1, neck, stand - 1, kStandShade, 0);
            box((fullWidth - foot) / 2, fullHeight + stand - kFoot, foot, kFoot, kStand, 2);
        } else if (shape == ScreenShape::Laptop) {
            const int round = stand / 2;
            svg += "<path d=\"M0 " + std::to_string(fullHeight) + "H" + std::to_string(fullWidth) + "V" +
                   std::to_string(fullHeight + stand - round) + "q0 " + std::to_string(round) + " -" +
                   std::to_string(2 * round) + " " + std::to_string(round) + "H" + std::to_string(2 * round) + "q-" +
                   std::to_string(2 * round) + " 0 -" + std::to_string(2 * round) + " -" + std::to_string(round) +
                   "z\" fill=\"" + kStand + "\"/>";
            // The hollow a finger opens the lid in.
            const int hollow = std::max(10, fullWidth / 7);
            box((fullWidth - hollow) / 2, fullHeight, hollow, std::max(2, stand / 3), kStandShade, 1);
        }
        const int corner = shape == ScreenShape::Tablet ? 7 : 4;
        box(inset, caseTop, caseWidth, caseHeight, kStandShade, corner);
        box(inset + 1, caseTop + 1, caseWidth - 2, caseHeight - 2, kCase, corner - 1);
        // From here on in the screen's own measures.
        const int width = caseWidth - 2 * rim;
        const int height = caseHeight - 2 * rim;
        const int thick = std::clamp(height / 13, 4, 10);
        svg += "<g transform=\"translate(" + std::to_string(inset + rim) + " " + std::to_string(caseTop + rim) + ")\">";
        box(0, 0, width, height, "url(#w)", 2);
        // A bar with a few of its icons: big and close for the taskbar's
        // applications, small ones at the far end for the toolbar.
        const auto bar = [&](int x, int y, int w, int h, bool taskbar, int round) {
            box(x, y, w, h, taskbar ? "#1b1c1f" : "#4b4d52", round);
            const bool upright = h > w;
            const int across = upright ? w : h;
            const int along = upright ? h : w;
            // The panel layout's bar is wide, its icons are not.
            const int size = std::clamp(across - (taskbar ? 4 : 5), 2, thick);
            const int step = size + 2;
            for (int i = 0; i < 4 && (i + 1) * step + 4 < along; ++i) {
                const int at = taskbar ? 3 + i * step : along - 3 - size - i * step;
                const int side = (across - size) / 2;
                box(upright ? x + side : x + at, upright ? y + at : y + side, size, size, "#e9ebee", 1);
            }
        };
        int left = 0, top = 0, right = width, bottom = height;   // what the bars leave
        const auto lay = [&](Edge edge, int size, bool taskbar) {
            switch (edge) {
                case Edge::Left:   bar(left, top, size, bottom - top, taskbar, 0); left += size; break;
                case Edge::Right:  bar(right - size, top, size, bottom - top, taskbar, 0); right -= size; break;
                case Edge::Top:    bar(left, top, right - left, size, taskbar, 0); top += size; break;
                case Edge::Bottom: bar(left, bottom - size, right - left, size, taskbar, 0); bottom -= size; break;
            }
        };
        if (bars.layout == "panel") {
            if (!bars.Empty()) lay(bars.taskbarEdge == Edge::Right ? Edge::Right : Edge::Left, std::max(thick, width / 7), true);
        } else if (bars.layout == "dock") {
            if (bars.toolbar) lay(Edge::Top, thick, false);
            if (bars.taskbar) {
                const int dock = std::max(5 * thick, width / 3);
                bar((width - dock) / 2, bottom - thick - 3, dock, thick, true, 2);
                bottom -= thick + 3;
            }
        } else {
            // The lying ones run the whole width, the upright ones between
            // them; on the same edge the taskbar is the outer one.
            for (const bool lying : {true, false}) {
                if (bars.taskbar && UltraDesktop::IsVerticalEdge(bars.taskbarEdge) != lying) lay(bars.taskbarEdge, thick, true);
                if (bars.toolbar && UltraDesktop::IsVerticalEdge(bars.toolbarEdge) != lying) lay(bars.toolbarEdge, thick, false);
            }
        }
        const auto write = [&svg, middle = (left + right) / 2](const std::string& text, int baseline, int size, bool bold) {
            svg += "<text x=\"" + std::to_string(middle) + "\" y=\"" + std::to_string(baseline) +
                   "\" font-family=\"sans-serif\" font-weight=\"" + (bold ? "bold" : "normal") + "\" font-size=\"" +
                   std::to_string(size) + "\" fill=\"#ffffff\" text-anchor=\"middle\">" + EscapedForSvg(text) + "</text>";
        };
        const int size = std::max(10, height / 3);
        // The name under the number, cut to the room between the bars; none
        // on a screen drawn too small to read it on.
        constexpr int kNameSize = 12;
        std::string caption;
        if (height >= 4 * kNameSize) {
            if (auto ctx = CreateRenderContext(Size2Di(4, 4), nullptr)) {
                FontStyle font;
                font.fontFamily = "sans-serif";
                font.fontSize = static_cast<double>(kNameSize);
                ctx->SetFontStyle(font);
                caption = TextWrapping::Ellipsize([&ctx](const std::string& text) {
                    return static_cast<int>(std::ceil(ctx->GetTextDimensions(text, Size2Di(0, 0)).width));
                }, name, right - left - 12);
            }
        }
        const int middle = (top + bottom) / 2 - (caption.empty() ? 0 : kNameSize * 3 / 4);
        write(std::to_string(number), middle + size * 36 / 100, size, true);
        if (!caption.empty()) write(caption, middle + size / 2 + kNameSize + 2, kNameSize, false);
        return svg + "</g></svg>";
    }

    // Segment order of every Global | Individual switch.
    constexpr int kSegmentGlobal = 0;
    constexpr int kSegmentIndividual = 1;

    using SettingsPageKit::MakeLabel;

    // A paragraph wrapped at this window's text width (the kit's is a
    // dialog's, narrower)
    std::shared_ptr<UltraCanvasLabel> MakeText(const std::string& id,
                                               const std::string& text,
                                               int width = kTextWidth,
                                               float fontSize = TextFontSize(),
                                               const Color& color = TextColor()) {
        return SettingsPageKit::MakeText(id, text, width, fontSize, color);
    }

    std::shared_ptr<UltraCanvasSegmentedControl> MakeScopeSwitch(const std::string& id,
                                                                 int width, int height) {
        auto sw = std::make_shared<UltraCanvasSegmentedControl>(id, 0, 0, width, height);
        SegmentedControlStyle style = sw->GetStyle();
        style.fontSize = TextFontSize();
        style.paddingVertical = 2;
        style.paddingHorizontal = 8;
        sw->SetStyle(style);
        sw->AddSegment(Tr("Global"));
        sw->AddSegment(Tr("Individual"));
        sw->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return sw;
    }

    // A column of a settings table: its header text and its width, 0 for the
    // one column that takes what the others leave.
    struct TableColumn {
        std::string id;
        std::string title;
        int width = 0;
    };

    // A bordered table: a header row over a container that holds the rows and
    // scrolls vertically, handed back in `rows`. The table grows to the room
    // the page leaves it.
    std::shared_ptr<UltraCanvasContainer> MakeTable(const std::string& id,
                                                    const std::vector<TableColumn>& columns,
                                                    std::shared_ptr<UltraCanvasContainer>& rows) {
        auto table = std::make_shared<UltraCanvasContainer>(id);
        table->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        table->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        table->size.height = CSSLayout::Dimension::Px(120);   // basis; it grows
        table->SetBorders(1.0f, RuleColor());
        table->SetBackgroundColor(PageBackground());
        // The colours are read again after every theme change, as the labels
        // in the table read theirs: kept from the theme the page was built in,
        // a dark table stayed in a light window with its text turned dark.
        SettingsPageKit::FollowKitLook(table, [](UltraCanvasUIElement& e) {
            e.SetBorders(1.0f, RuleColor());
            e.SetBackgroundColor(PageBackground());
        });

        auto header = std::make_shared<UltraCanvasContainer>(id + "-header");
        header->layout.SetFlexRow().SetFlexGap(12)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        header->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        header->size.height = CSSLayout::Dimension::Px(28);
        header->SetPadding(0, kScrollbarRoom, 0, 10);
        header->SetBackgroundColor(HeaderBackground());
        header->SetBorderBottom(1, RuleColor());
        SettingsPageKit::FollowKitLook(header, [](UltraCanvasUIElement& e) {
            e.SetBackgroundColor(HeaderBackground());
            e.SetBorderBottom(1, RuleColor());
        });
        for (const TableColumn& column : columns) {
            auto l = MakeLabel(id + "-h-" + column.id, column.title);
            l->SetFontWeight(FontWeight::Bold);
            if (column.width > 0) {
                l->size.width = CSSLayout::Dimension::Px(static_cast<float>(column.width));
            } else {
                l->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
                l->size.width = CSSLayout::Dimension::Px(0);
            }
            header->AddChild(l);
        }
        table->AddChild(header);

        rows = std::make_shared<UltraCanvasContainer>(id + "-rows");
        rows->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        rows->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        rows->size.height = CSSLayout::Dimension::Px(60);   // basis; it grows
        // Opaque, like the table around it: a scroll repaints only these
        // containers, and without backgrounds of their own the strip under the
        // last row kept the pixels of the rows that were there before.
        rows->SetBackgroundColor(PageBackground());
        {
            // Vertically only: a vertical bar narrows the rows, which must not
            // turn into a horizontal overflow of its own width.
            ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
            cs.autoShowScrollbars = true;
            cs.autoShowHorizontalScrollbar = false;
            rows->SetContainerStyle(cs);
        }
        SettingsPageKit::FollowKitLook(rows, [](UltraCanvasUIElement& e) {
            auto& c = static_cast<UltraCanvasContainer&>(e);
            c.SetBackgroundColor(PageBackground());
            ContainerStyle cs = ContainerStyle::FromTheme();
            cs.autoShowScrollbars = true;
            cs.autoShowHorizontalScrollbar = false;
            c.SetContainerStyle(cs);
        });
        // A scroll repaints the rows' own box; the strip of the table just
        // below it kept the pixels of the row that was there before the
        // scroll. The whole table is repainted instead.
        rows->SetScrollChangedCallback([t = table.get()](int, int) { t->RequestRedraw(); });
        table->AddChild(rows);
        return table;
    }

    // One row of a settings table, its cells added by the caller.
    std::shared_ptr<UltraCanvasContainer> MakeTableRow(const std::string& id) {
        auto row = std::make_shared<UltraCanvasContainer>(id);
        row->layout.SetFlexRow().SetFlexGap(12)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.height = CSSLayout::Dimension::Px(kRowHeight);
        row->SetPadding(0, kScrollbarRoom, 0, 10);
        row->SetBorderBottom(1, RuleColor());
        SettingsPageKit::FollowKitLook(row, [](UltraCanvasUIElement& e) { e.SetBorderBottom(1, RuleColor()); });
        return row;
    }

    // The shaded box of notes at the foot of a page.
    std::shared_ptr<UltraCanvasContainer> MakeNotes(const std::string& id,
                                                    const std::vector<std::string>& texts) {
        auto notes = SettingsPageKit::MakeNotesBlock(id);
        for (size_t i = 0; i < texts.size(); ++i) {
            notes->AddChild(MakeText(id + "-" + std::to_string(i + 1), texts[i],
                                     kNoteWidth, NoteFontSize(), NoteTextColor()));
        }
        return notes;
    }
} // namespace

UOSSettingsWindow::UOSSettingsWindow(std::string version) : version_(std::move(version)) {}

UOSSettingsWindow::~UOSSettingsWindow() = default;

bool UOSSettingsWindow::Create() {
    // The ULTRA OS logo over the page tree - the version drawn for a light
    // ground, as the desktop's taskbar shows the one for a dark ground.
    auto logo = std::make_shared<UltraCanvasImageElement>("uos-logo", 0, 0, kLogoWidth, kLogoHeight);
    logo->SetFitMode(ImageFitMode::Contain);
    logo->LoadFromFile(GetResourcesDir() + "media/icons/desktop/ultraos-logo-light.png");
    logo->SetElementSize(Size2Df(static_cast<float>(kLogoWidth), static_cast<float>(kLogoHeight)));
    logo->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    logo->SetMargin(14, 0, 10, 0);
    logo->SetTooltip(Tr("ULTRA OS"));

    SettingsPageKit::SettingsWindowOptions options;
    options.width = 860;
    options.height = 580;
    options.treeWidth = kSidebarWidth;
    options.sidebarHeader = logo;
    options.dialog = false;              // the settings are the application: its main window
    options.closeLabel = Tr("Close");
    // Every app shows its version in its main window title (AGENTS.md).
    if (!UltraCanvasSettingsWindow::Create(nullptr, "UOS-Settings " + version_, options)) return false;

    AddTreeNode("settings", kPageDesktop, Tr("Desktop"));
    AddTreeNode(kPageDesktop, kPageInfoBar, Tr("Info bar"));
    AddTreeNode(kPageDesktop, kPageWidgets, Tr("Widgets"));
    AddTreeNode("settings", kSectionHandling, Tr("Handling"));
    AddTreeNode(kSectionHandling, kPageHandlingTaskbar, Tr("Taskbar"));
    AddTreeNode("settings", kSectionLauncher, Tr("Launcher"));
    AddTreeNode(kSectionLauncher, kPageLauncherDisplay, Tr("Display"));
    AddTreeNode("settings", kPageLanguage, Tr("Language"));
    AddTreeNode("settings", kSectionFileDialogs, Tr("File dialogs"));
    AddTreeNode(kSectionFileDialogs, kPageLastFolder, Tr("Last used folder"));
    AddTreeNode("settings", kSectionAppearance, Tr("Appearance"));
    AddTreeNode(kSectionAppearance, kPageLook, Tr("Look"));
    AddTreeNode(kSectionAppearance, kPageEmoji, Tr("Emoji"));
    AddTreeNode("settings", kSectionNotifications, Tr("Notifications"));
    AddTreeNode(kSectionNotifications, kPageRegistrations, Tr("Registrations"));
    AddTreeNode("settings", kSectionDevices, Tr("Devices"));
    AddTreeNode(kSectionDevices, kPageCertificates, Tr("Trusted certificates"));
    AddTreeNode("settings", kSectionNetwork, Tr("Network"));
    AddTreeNode(kSectionNetwork, kPageProxy, Tr("Proxy"));

    BuildDesktopPage();
    BuildInfoBarPage();
    BuildWidgetsPage();
    BuildHandlingPage();
    BuildLauncherPage();
    BuildLastFolderPage();
    BuildLanguagePage();
    BuildLookPage();
    BuildEmojiPage();
    BuildNotificationsPage();
    BuildCertificatesPage();
    AddPage(kPageProxy, MakeProxySettingsPage("uos-proxy", window.get()));

    // Another application may have written a page's file since it was
    // built: a page is re-read on the way in, shown as it is now.
    onPageShown = [this](const std::string& pageId) {
        if (pageId == kPageLastFolder) RefreshLastFolderPage();
        if (pageId == kPageDesktop) RefreshDesktopPage();
        if (pageId == kPageInfoBar) RefreshInfoBarPage();
        if (pageId == kPageWidgets) RefreshWidgetsPage();
        if (pageId == kPageHandlingTaskbar) RefreshHandlingPage();
        if (pageId == kPageLauncherDisplay) RefreshLauncherPage();
        if (pageId == kPageCertificates) RefreshCertificatesPage();
        if (pageId == kPageLook) RefreshLookPage();
        if (pageId == kPageEmoji) RefreshEmojiPage();
        if (pageId == kPageLanguage) RefreshLanguagePage();
        if (pageId == kPageRegistrations) RefreshNotificationsPage();
    };
    // Opens on the desktop's page - what the desktop's settings button is
    // usually pressed for - with the Handling, Launcher and File dialogs
    // sections open below it. Show() shows the window.
    Finish(kPageDesktop, /*show=*/false);
    if (TreeNode* section = tree->FindNode(kSectionHandling)) tree->ExpandNode(section);
    if (TreeNode* section = tree->FindNode(kSectionLauncher)) tree->ExpandNode(section);
    if (TreeNode* section = tree->FindNode(kSectionFileDialogs)) tree->ExpandNode(section);
    SelectPage(kPageDesktop);
    return true;
}

void UOSSettingsWindow::Show() {
    if (window) window->Show();
}

void UOSSettingsWindow::ShowSettingsPage(const std::string& pageId) {
    if (pageId.empty() || pages.find(pageId) == pages.end()) return;
    SelectPage(pageId);
}

// ===== DESKTOP > INFO BAR =====

void UOSSettingsWindow::BuildInfoBarPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-infobar");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    {
        ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
        cs.autoShowScrollbars = true;
        cs.autoShowHorizontalScrollbar = false;
        page->SetContainerStyle(cs);
    }

    auto title = MakeLabel("uos-ib-title", Tr("Info bar"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-ib-caption",
            Tr("The info icons on the desktop's toolbar. Untick one and it "
               "leaves the bar; the desktop takes the change over within a second."));
    caption->SetMargin(6, 0, 10, 0);
    page->AddChild(caption);

    infoItems_.clear();
    for (const UltraDesktop::InfoItem& item : UltraDesktop::DesktopSettings::InfoItems()) {
        const std::string id = std::string("uos-ib-") + item.id;
        auto box = std::make_shared<UltraCanvasCheckbox>(id, 0, 0, 520, 26, UltraDesktop::InfoItemLabel(item));
        box->layoutItem.SetFlexShrink(0);
        box->onStateChanged = [this](CheckedState, CheckedState) {
            if (!refreshing_) SaveInfoBarPage();
        };
        infoItems_.emplace_back(item.id, box);
        page->AddChild(box);
    }

    infoBarStatus_ = MakeLabel("uos-ib-status", "", TextFontSize(), MutedTextColor());
    infoBarStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(infoBarStatus_);

    auto spacer = std::make_shared<UltraCanvasContainer>("uos-ib-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    spacer->size.height = CSSLayout::Dimension::Px(24);
    page->AddChild(spacer);
    page->AddChild(MakeNotes("uos-ib-note", {
            Tr("The same is on the desktop: the right-click menu of an icon of the info "
               "bar has the icon's name at its top, with a switch that hides or shows the "
               "icon, and \"Info bar icons...\", which opens this page. The battery's "
               "right-click menu also switches its percentage badge (Desktop > Battery)."),
            Tr("A hidden icon's service keeps running: a hidden battery still warns "
               "when it runs low, and a hidden mail icon still lets UltraMail fetch "
               "mail.")}));

    pages[kPageInfoBar] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::RefreshInfoBarPage() {
    UltraDesktop::DesktopSettings settings;
    std::string error;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    const bool read = settings.Load(path, &error);
    refreshing_ = true;
    for (auto& [id, box] : infoItems_) box->SetChecked(settings.ShowsInfoItem(id));
    refreshing_ = false;
    if (infoBarStatus_) {
        infoBarStatus_->SetText(read ? TrF("Settings file: {0}", path)
                                     : TrF("The settings file could not be read: {0}", error));
    }
}

void UOSSettingsWindow::SaveInfoBarPage() {
    if (refreshing_) return;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    if (path.empty()) return;
    // Read, change, write: only the icons are this page's.
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(path, &error);
    for (const auto& [id, box] : infoItems_) settings.SetShowsInfoItem(id, box->IsChecked());
    if (!settings.Save(path, &error)) {
        if (infoBarStatus_) infoBarStatus_->SetText(TrF("Not saved: {0}", error));
        return;
    }
    if (infoBarStatus_) infoBarStatus_->SetText(TrF("Saved to {0}", path));
}

// ===== HANDLING > TASKBAR =====

void UOSSettingsWindow::BuildHandlingPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-handling");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    {
        ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
        cs.autoShowScrollbars = true;
        cs.autoShowHorizontalScrollbar = false;
        page->SetContainerStyle(cs);
    }

    auto title = MakeLabel("uos-hd-title", Tr("Taskbar"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);

    auto body = std::make_shared<UltraCanvasContainer>("uos-hd-body");
    body->layout.SetFlexColumn().SetFlexGap(8)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    body->SetMargin(14, 0, 0, 0);

    // caption | field, the captions in one column (FitCaptionColumn).
    std::vector<std::shared_ptr<UltraCanvasLabel>> captions;
    const auto addRow = [&](const std::string& id, const std::string& captionText,
                            std::shared_ptr<UltraCanvasDropdown>& list,
                            const std::vector<std::pair<std::string, std::string>>& items) {
        auto row = std::make_shared<UltraCanvasContainer>(id + "-row");
        row->layout.SetFlexRow().SetFlexGap(8)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.height = CSSLayout::Dimension::Px(30);
        auto label = MakeLabel(id + "-label", captionText);
        captions.push_back(label);
        row->AddChild(label);
        list = std::make_shared<UltraCanvasDropdown>(id, 0, 0, 220, 28);
        for (const auto& [text, value] : items) list->AddItem(text, value);
        list->onSelectionChanged = [this](int, const DropdownItem&) {
            if (!refreshing_) SaveHandlingPage();
        };
        list->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        list->size.width = CSSLayout::Dimension::Px(0);
        row->AddChild(list);
        body->AddChild(row);
    };
    const auto addHeading = [&body](const std::string& id, const std::string& text) {
        auto heading = MakeLabel(id, text);
        heading->SetFontWeight(FontWeight::Bold);
        body->AddChild(heading);
    };

    addHeading("uos-hd-icons", Tr("App icons"));
    addRow("uos-hd-shown", Tr("Apps shown"), appsShown_,
           {{Tr("All apps"), "all"}, {Tr("Only apps on the same screen"), "screen"}});
    addRow("uos-hd-order", Tr("App order"), appOrder_,
           {{Tr("Automatic"), "automatic"}, {Tr("Manual"), "manual"}});
    addHeading("uos-hd-placing", Tr("Placing rule"));
    addRow("uos-hd-vertical", Tr("Vertical bar"), appOrderVertical_,
           {{Tr("Last on top"), "top"}, {Tr("Last on bottom"), "bottom"}});
    addRow("uos-hd-horizontal", Tr("Horizontal bar"), appOrderHorizontal_,
           {{Tr("Last on the right"), "right"}, {Tr("Last on the left"), "left"}});
    FitCaptionColumn(captions);
    page->AddChild(body);

    handlingStatus_ = MakeLabel("uos-hd-status", "", TextFontSize(), MutedTextColor());
    handlingStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(handlingStatus_);

    auto spacer = std::make_shared<UltraCanvasContainer>("uos-hd-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    spacer->size.height = CSSLayout::Dimension::Px(24);
    page->AddChild(spacer);
    page->AddChild(MakeNotes("uos-hd-note", {
            Tr("Only apps on the same screen: with more than one taskbar, each shows the "
               "applications whose windows are on its screen. Those on a screen without a "
               "taskbar are on the main screen's."),
            Tr("Automatic: the application you used last moves to the end of the bar chosen "
               "here. The icons keep their places while the pointer is on them. Manual: an "
               "icon stays where you drag it, and new applications join at the end.")}));

    pages[kPageHandlingTaskbar] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::RefreshHandlingPage() {
    UltraDesktop::DesktopSettings settings;
    std::string error;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    const bool read = settings.Load(path, &error);
    refreshing_ = true;
    const bool manual = settings.appOrder == "manual";
    if (appsShown_) appsShown_->SetSelectedIndex(settings.appsShown == "screen" ? 1 : 0, false);
    if (appOrder_) appOrder_->SetSelectedIndex(manual ? 1 : 0, false);
    if (appOrderVertical_) {
        appOrderVertical_->SetSelectedIndex(settings.appOrderVertical == "bottom" ? 1 : 0, false);
        appOrderVertical_->SetDisabled(manual);
    }
    if (appOrderHorizontal_) {
        appOrderHorizontal_->SetSelectedIndex(settings.appOrderHorizontal == "left" ? 1 : 0, false);
        appOrderHorizontal_->SetDisabled(manual);
    }
    refreshing_ = false;
    if (handlingStatus_) {
        handlingStatus_->SetText(read ? TrF("Settings file: {0}", path)
                                      : TrF("The settings file could not be read: {0}", error));
    }
}

void UOSSettingsWindow::SaveHandlingPage() {
    if (refreshing_ || !appsShown_ || !appOrder_ || !appOrderVertical_ || !appOrderHorizontal_) return;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    if (path.empty()) return;
    // Read, change, write: only the order is this page's.
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(path, &error);
    settings.appsShown = appsShown_->GetSelectedIndex() == 1 ? "screen" : "all";
    settings.appOrder = appOrder_->GetSelectedIndex() == 1 ? "manual" : "automatic";
    settings.appOrderVertical = appOrderVertical_->GetSelectedIndex() == 1 ? "bottom" : "top";
    settings.appOrderHorizontal = appOrderHorizontal_->GetSelectedIndex() == 1 ? "left" : "right";
    appOrderVertical_->SetDisabled(settings.appOrder == "manual");
    appOrderHorizontal_->SetDisabled(settings.appOrder == "manual");
    if (!handlingStatus_) return;
    handlingStatus_->SetText(settings.Save(path, &error) ? TrF("Saved to {0}", path) : TrF("Not saved: {0}", error));
}

// ===== LAUNCHER > DISPLAY =====

void UOSSettingsWindow::BuildLauncherPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-launcher");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    {
        ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
        cs.autoShowScrollbars = true;
        cs.autoShowHorizontalScrollbar = false;
        page->SetContainerStyle(cs);
    }

    auto title = MakeLabel("uos-la-title", Tr("Display"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-la-caption",
            Tr("The launcher - the desktop's Apps window, which lists every installed "
               "application: how it shows them."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto body = std::make_shared<UltraCanvasContainer>("uos-la-body");
    body->layout.SetFlexColumn().SetFlexGap(8)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    body->SetMargin(14, 0, 0, 0);

    // caption | field, the captions in one column (FitCaptionColumn).
    std::vector<std::shared_ptr<UltraCanvasLabel>> captions;
    auto addRow = [&](const std::string& id, const std::string& captionText,
                      const std::shared_ptr<UltraCanvasUIElement>& field) {
        auto row = std::make_shared<UltraCanvasContainer>(id);
        row->layout.SetFlexRow().SetFlexGap(8)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.height = CSSLayout::Dimension::Px(30);
        auto label = MakeLabel(id + "-label", captionText);
        captions.push_back(label);
        row->AddChild(label);
        field->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        field->size.width = CSSLayout::Dimension::Px(0);
        row->AddChild(field);
        body->AddChild(row);
    };

    // How the window shows the groups, when a category is split into its
    // sub-categories, and how many applications Recent shows. (On the
    // Desktop page until 0.26.0; the identifiers are the ones they had.)
    appsDisplay_ = std::make_shared<UltraCanvasDropdown>("uos-dt-appsdisplay", 0, 0, 200, 28);
    appsDisplay_->AddItem(Tr("Cards"), "cards");
    appsDisplay_->AddItem(Tr("Group boxes"), "groups");
    appsDisplay_->AddItem(Tr("Tree and list"), "tree");
    appsDisplay_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveLauncherPage();
    };
    addRow("uos-dt-appsdisplay-row", Tr("Apps window"), appsDisplay_);

    appsSplit_ = std::make_shared<UltraCanvasDropdown>("uos-dt-appssplit", 0, 0, 200, 28);
    for (int above : kAppsSplitChoices) {
        appsSplit_->AddItem(above == 0 ? Tr("Never") : TrF("Above {0} applications", std::to_string(above)),
                            std::to_string(above));
    }
    appsSplit_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveLauncherPage();
    };
    addRow("uos-dt-appssplit-row", Tr("Sub-categories"), appsSplit_);

    recentShown_ = std::make_shared<UltraCanvasDropdown>("uos-dt-recent", 0, 0, 120, 28);
    for (int shown : kRecentShownChoices) recentShown_->AddItem(std::to_string(shown), std::to_string(shown));
    recentShown_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveLauncherPage();
    };
    addRow("uos-dt-recent-row", Tr("Recent shows"), recentShown_);

    // Each application's icon alone - the default - or on a plate: a light
    // rounded square behind it, white in the light look.
    appsIconPlate_ = std::make_shared<UltraCanvasCheckbox>("uos-la-iconplate", 0, 0, 420, 26,
                                                           Tr("On a background plate"));
    appsIconPlate_->SetTooltip(Tr("A light rounded square behind each application's icon - white in the light look. Off: the icon alone."));
    appsIconPlate_->onStateChanged = [this](CheckedState, CheckedState) {
        if (!refreshing_) SaveLauncherPage();
    };
    addRow("uos-la-iconplate-row", Tr("App icons"), appsIconPlate_);

    // The cards' look: the sub-categories side by side under their headings
    // (classic), or each in a box of its own with its name small on top; and
    // how large a card's heading - the category's name - is.
    appsCardStyle_ = std::make_shared<UltraCanvasDropdown>("uos-la-cardstyle", 0, 0, 200, 28);
    appsCardStyle_->AddItem(Tr("Classic"), "classic");
    appsCardStyle_->AddItem(Tr("Sub-categories in boxes"), "boxed");
    appsCardStyle_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveLauncherPage();
    };
    addRow("uos-la-cardstyle-row", Tr("Card style"), appsCardStyle_);

    appsCardHeading_ = std::make_shared<UltraCanvasDropdown>("uos-la-cardheading", 0, 0, 120, 28);
    for (int size : kCardHeadingChoices) {
        appsCardHeading_->AddItem(TrF("{0} px", std::to_string(size)), std::to_string(size));
    }
    appsCardHeading_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveLauncherPage();
    };
    addRow("uos-la-cardheading-row", Tr("Card headings"), appsCardHeading_);

    // The applications removed from the Apps window (its right-click menu):
    // how many, and a button that lists them all again.
    {
        auto field = std::make_shared<UltraCanvasContainer>("uos-la-removed");
        field->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        removedApps_ = MakeLabel("uos-la-removed-count", "", TextFontSize());
        removedApps_->layoutItem.SetFlexShrink(0);
        field->AddChild(removedApps_);
        showRemovedApps_ = std::make_shared<UltraCanvasButton>("uos-la-removed-show", 0, 0, 150, 28,
                                                                Tr("Show them again"));
        showRemovedApps_->SetFontSize(TextFontSize());
        showRemovedApps_->layoutItem.SetFlexShrink(0);
        showRemovedApps_->SetOnClick([this]() {
            const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
            if (path.empty()) return;
            UltraDesktop::DesktopSettings settings;
            std::string error;
            settings.Load(path, &error);
            settings.hiddenApps.clear();
            if (!settings.Save(path, &error) && launcherStatus_) {
                launcherStatus_->SetText(TrF("Not saved: {0}", error));
                return;
            }
            RefreshLauncherPage();
        });
        field->AddChild(showRemovedApps_);
        addRow("uos-la-removed-row", Tr("Removed apps"), field);
    }

    FitCaptionColumn(captions);
    page->AddChild(body);

    launcherStatus_ = MakeLabel("uos-la-status", "", TextFontSize(), MutedTextColor());
    launcherStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(launcherStatus_);

    auto spacer = std::make_shared<UltraCanvasContainer>("uos-la-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    spacer->size.height = CSSLayout::Dimension::Px(24);
    page->AddChild(spacer);
    page->AddChild(MakeNotes("uos-la-note", {
            Tr("The Apps window sorts the applications into Office, Internet, "
               "Graphics, Video, Audio, CAD, Games, Tools and System, after the "
               "ones started last (Recent) and the ULTRA OS app suite. A category "
               "with more applications than the Sub-categories choice is split into "
               "its kinds - Web browsers, Painting, Board games. Apps window shows "
               "them as group boxes, with your taskbar's pins first, as a card per "
               "category, or as a tree beside a list; the switch at the window's top "
               "left changes it too."),
            Tr("Removed apps: the applications you removed from the Apps window with its "
               "right-click menu - they stay installed. Show them again lists them all "
               "again. An application you dropped on the Apps window is added to it; "
               "removing it lets it go."),
            Tr("Card style and Card headings: how the cards show a split category - its "
               "sub-categories side by side under their names, or each in a box of its "
               "own - and how large the category's name is on its card. The settings "
               "button at the Apps window's top right opens this page."),
            Tr("App icons: each application's icon alone, or on a background plate - a "
               "light rounded square, white in the light look. The icons stand in the "
               "same columns either way."),
            Tr("Changes are saved at once, and a running desktop takes them over "
               "within a second - an open Apps window too.")}));

    pages[kPageLauncherDisplay] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::RefreshLauncherPage() {
    UltraDesktop::DesktopSettings settings;
    std::string error;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    const bool read = settings.Load(path, &error);
    refreshing_ = true;
    if (appsDisplay_) {
        appsDisplay_->SetSelectedIndex(settings.appsDisplay == "groups" ? 1 : settings.appsDisplay == "tree" ? 2 : 0,
                                       false);
    }
    if (appsSplit_) appsSplit_->SetSelectedIndex(NearestChoice(kAppsSplitChoices, settings.appsSplitAbove), false);
    if (recentShown_) recentShown_->SetSelectedIndex(NearestChoice(kRecentShownChoices, settings.recentAppsShown), false);
    if (appsIconPlate_) appsIconPlate_->SetChecked(settings.appsIconPlate);
    if (appsCardStyle_) appsCardStyle_->SetSelectedIndex(settings.appsCardStyle == "boxed" ? 1 : 0, false);
    if (removedApps_) {
        removedApps_->SetText(settings.hiddenApps.empty()
                ? Tr("None")
                : TrN("1 application", "{n} applications", static_cast<long long>(settings.hiddenApps.size())));
    }
    if (showRemovedApps_) showRemovedApps_->SetDisabled(settings.hiddenApps.empty());
    if (appsCardHeading_) {
        appsCardHeading_->SetSelectedIndex(NearestChoice(kCardHeadingChoices, settings.appsCardHeadingSize), false);
    }
    refreshing_ = false;
    if (launcherStatus_) {
        launcherStatus_->SetText(read ? TrF("Settings file: {0}", path)
                                      : TrF("The settings file could not be read: {0}", error));
    }
}

void UOSSettingsWindow::SaveLauncherPage() {
    if (refreshing_) return;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    if (path.empty()) return;
    // Read, change, write: only the Apps window's choices are this page's.
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(path, &error);
    if (appsDisplay_) {
        const int chosen = appsDisplay_->GetSelectedIndex();
        settings.appsDisplay = chosen == 1 ? "groups" : chosen == 2 ? "tree" : "cards";
    }
    if (appsSplit_) settings.appsSplitAbove = ChoiceAt(kAppsSplitChoices, appsSplit_->GetSelectedIndex(), 8);
    if (recentShown_) settings.recentAppsShown = ChoiceAt(kRecentShownChoices, recentShown_->GetSelectedIndex(), 8);
    if (appsIconPlate_) settings.appsIconPlate = appsIconPlate_->IsChecked();
    if (appsCardStyle_) settings.appsCardStyle = appsCardStyle_->GetSelectedIndex() == 1 ? "boxed" : "classic";
    if (appsCardHeading_) {
        settings.appsCardHeadingSize = ChoiceAt(kCardHeadingChoices, appsCardHeading_->GetSelectedIndex(), 13);
    }
    if (!settings.Save(path, &error)) {
        if (launcherStatus_) launcherStatus_->SetText(TrF("Not saved: {0}", error));
        return;
    }
    if (launcherStatus_) launcherStatus_->SetText(TrF("Saved to {0}", path));
}

// ===== DESKTOP > WIDGETS =====

void UOSSettingsWindow::BuildWidgetsPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-widgets");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    {
        ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
        cs.autoShowScrollbars = true;
        cs.autoShowHorizontalScrollbar = false;
        page->SetContainerStyle(cs);
    }

    auto title = MakeLabel("uos-wg-title", Tr("Widgets"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-wg-caption",
            Tr("The weather beside the desktop's clock and the widget board: where the weather is "
               "for, how often the widgets read their sources, and where share prices come from. "
               "The desktop takes a change over within a second."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto body = std::make_shared<UltraCanvasContainer>("uos-wg-body");
    body->layout.SetFlexColumn().SetFlexGap(8)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    body->SetMargin(14, 0, 0, 0);

    // caption | field [| extra], the captions in one column (FitCaptionColumn).
    std::vector<std::shared_ptr<UltraCanvasLabel>> captions;
    auto addRow = [&](const std::string& id, const std::string& captionText,
                      const std::shared_ptr<UltraCanvasUIElement>& field,
                      const std::shared_ptr<UltraCanvasUIElement>& extra = nullptr,
                      const std::shared_ptr<UltraCanvasUIElement>& extra2 = nullptr) {
        auto row = std::make_shared<UltraCanvasContainer>(id);
        row->layout.SetFlexRow().SetFlexGap(8)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.height = CSSLayout::Dimension::Px(30);
        auto label = MakeLabel(id + "-label", captionText);
        captions.push_back(label);
        row->AddChild(label);
        field->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        field->size.width = CSSLayout::Dimension::Px(0);
        row->AddChild(field);
        for (const auto& more : {extra, extra2}) {
            if (!more) continue;
            more->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            row->AddChild(more);
        }
        body->AddChild(row);
    };
    auto heading = [&](const std::string& id, const std::string& text) {
        auto label = MakeLabel(id, text);
        label->SetFontWeight(FontWeight::Bold);
        label->SetMargin(8, 0, 0, 0);
        body->AddChild(label);
    };

    // ----- The weather -----
    heading("uos-wg-weather-heading", Tr("Weather"));
    weatherOnBar_ = std::make_shared<UltraCanvasCheckbox>("uos-wg-onbar", 0, 0, 520, 26,
                                                          Tr("Show the weather beside the clock"));
    weatherOnBar_->layoutItem.SetFlexShrink(0);
    weatherOnBar_->onStateChanged = [this](CheckedState, CheckedState) {
        if (!refreshing_) SaveWidgetsPage();
    };
    body->AddChild(weatherOnBar_);

    widgetPlace_ = MakeLabel("uos-wg-place", "");
    addRow("uos-wg-place-row", Tr("Place"), widgetPlace_);

    placeSearch_ = std::make_shared<UltraCanvasTextInput>("uos-wg-search", 0, 0, 260, 28);
    placeSearch_->SetPlaceholder(Tr("A town or city, e.g. Berlin"));
    placeSearch_->onEnterPressed = [this](const std::string&) {
        SearchWidgetPlace();
        return true;
    };
    placeSearchButton_ = std::make_shared<UltraCanvasButton>("uos-wg-search-button", 0, 0, 90, 28, Tr("Search"));
    placeSearchButton_->SetFontSize(TextFontSize());
    placeSearchButton_->SetOnClick([this]() { SearchWidgetPlace(); });
    addRow("uos-wg-search-row", Tr("Find a place"), placeSearch_, placeSearchButton_);

    placeMatches_ = std::make_shared<UltraCanvasDropdown>("uos-wg-matches", 0, 0, 260, 28);
    placeMatches_->SetPlaceholderText(Tr("Search first, then choose the place here"));
    placeMatches_->SetDisabled(true);
    placeMatches_->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (!refreshing_) ChooseWidgetPlace(index);
    };
    addRow("uos-wg-matches-row", Tr("Matches"), placeMatches_);

    weatherUnits_ = std::make_shared<UltraCanvasDropdown>("uos-wg-units", 0, 0, 220, 28);
    weatherUnits_->AddItem(Tr("Celsius, km/h"), "metric");
    weatherUnits_->AddItem(Tr("Fahrenheit, mph"), "imperial");
    weatherUnits_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveWidgetsPage();
    };
    addRow("uos-wg-units-row", Tr("Units"), weatherUnits_);

    widgetRefresh_ = std::make_shared<UltraCanvasDropdown>("uos-wg-refresh", 0, 0, 220, 28);
    for (int minutes : UltraDesktop::kWidgetRefreshChoices) {
        widgetRefresh_->AddItem(minutes < 60 ? TrF("Every {0} minutes", static_cast<long>(minutes))
                                : minutes == 60 ? Tr("Every hour")
                                                : TrF("Every {0} hours", static_cast<long>(minutes / 60)),
                                std::to_string(minutes));
    }
    widgetRefresh_->SetTooltip(Tr("How often the weather, the news and the share prices are read again"));
    widgetRefresh_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveWidgetsPage();
    };
    addRow("uos-wg-refresh-row", Tr("Read again"), widgetRefresh_);

    // ----- Share prices -----
    heading("uos-wg-stocks-heading", Tr("Share prices"));
    stocksSource_ = std::make_shared<UltraCanvasDropdown>("uos-wg-source", 0, 0, 260, 28);
    stocksSource_->AddItem(Tr("Yahoo Finance (no key needed)"), "yahoo");
    stocksSource_->AddItem(Tr("Finnhub (free key)"), "finnhub");
    stocksSource_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveWidgetsPage();
    };
    addRow("uos-wg-source-row", Tr("Source"), stocksSource_);

    stocksKey_ = CreatePasswordInput("uos-wg-key", 0, 0, 220, 28);
    stocksKey_->SetPlaceholder(Tr("Paste the Finnhub key here"));
    stocksKey_->onEnterPressed = [this](const std::string& text) {
        if (!text.empty()) StoreStocksKey(text);
        return true;
    };
    stocksKeySave_ = std::make_shared<UltraCanvasButton>("uos-wg-key-save", 0, 0, 90, 28, Tr("Save key"));
    stocksKeySave_->SetFontSize(TextFontSize());
    stocksKeySave_->SetOnClick([this]() {
        if (stocksKey_ && !stocksKey_->GetText().empty()) StoreStocksKey(stocksKey_->GetText());
    });
    stocksKeyRemove_ = std::make_shared<UltraCanvasButton>("uos-wg-key-remove", 0, 0, 90, 28, Tr("Remove"));
    stocksKeyRemove_->SetFontSize(TextFontSize());
    stocksKeyRemove_->SetOnClick([this]() { StoreStocksKey(""); });
    addRow("uos-wg-key-row", Tr("Finnhub key"), stocksKey_, stocksKeySave_, stocksKeyRemove_);

    stocksKeyState_ = MakeLabel("uos-wg-key-state", "", TextFontSize(), MutedTextColor());
    addRow("uos-wg-key-state-row", "", stocksKeyState_);

    FitCaptionColumn(captions);
    page->AddChild(body);

    widgetsStatus_ = MakeLabel("uos-wg-status", "", TextFontSize(), MutedTextColor());
    widgetsStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(widgetsStatus_);

    auto spacer = std::make_shared<UltraCanvasContainer>("uos-wg-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(0);   // a gap above the notes when the page scrolls
    spacer->size.height = CSSLayout::Dimension::Px(24);
    page->AddChild(spacer);
    page->AddChild(MakeNotes("uos-wg-note", {
            Tr("The weather comes from Open-Meteo (open-meteo.com), which needs no account or key."),
            Tr("Yahoo Finance's prices come through an address Yahoo does not document, so it may "
               "change or turn requests away. Finnhub's quote API is documented and free for US "
               "shares with a key from finnhub.io (sign up, then copy the API key). With a key "
               "stored, each source stands in when the other fails."),
            Tr("The key is kept encrypted in a vault beside the desktop's settings, never in the "
               "settings file, and it is sent only to Finnhub."),
            Tr("The cards on the board - the news feeds and the share symbols - are chosen on the "
               "board itself: Add widget, then Feed or Symbols on the card.")}));

    pages[kPageWidgets] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::RefreshWidgetsPage() {
    UltraDesktop::DesktopSettings settings;
    std::string error;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    const bool read = settings.Load(path, &error);
    const UltraDesktop::WidgetSettings& w = settings.widgets;
    refreshing_ = true;
    if (weatherOnBar_) weatherOnBar_->SetChecked(w.weatherOnBar);
    if (widgetPlace_) widgetPlace_->SetText(w.HasPlace() ? w.placeName : Tr("None chosen yet: find one below"));
    if (weatherUnits_) weatherUnits_->SetSelectedIndex(w.units == "imperial" ? 1 : 0, false);
    if (widgetRefresh_) widgetRefresh_->SetSelectedIndex(NearestChoice(UltraDesktop::kWidgetRefreshChoices,
                                                                       w.refreshMinutes), false);
    if (stocksSource_) stocksSource_->SetSelectedIndex(w.stocksSource == "finnhub" ? 1 : 0, false);
    refreshing_ = false;
    if (widgetsStatus_) {
        widgetsStatus_->SetText(read ? TrF("Settings file: {0}", path)
                                     : TrF("The settings file could not be read: {0}", error));
    }
    // Whether a key is stored: the vault is slow to open, so not here.
    if (stocksKeyState_) stocksKeyState_->SetText(Tr("Looking for a stored key..."));
    struct KeyState {
        bool ok = false;
        bool stored = false;
        std::string error;
    };
    widgetWork_.Run<KeyState>([]() {
        KeyState state;
        std::string key;
        state.ok = UltraDesktop::LoadStocksKey(key, &state.error);
        state.stored = !key.empty();
        return state;
    }, [this](KeyState state) {
        if (!stocksKeyState_) return;
        stocksKeyState_->SetText(!state.ok    ? state.error
                                 : state.stored ? Tr("A key is stored.")
                                                : Tr("No key stored: share prices come from Yahoo Finance alone."));
        if (stocksKeyRemove_) stocksKeyRemove_->SetDisabled(!state.ok || !state.stored);
    });
}

void UOSSettingsWindow::SaveWidgetsPage() {
    if (refreshing_) return;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    if (path.empty()) return;
    // Read, change, write: the board's cards are the desktop's.
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(path, &error);
    UltraDesktop::WidgetSettings& w = settings.widgets;
    if (weatherOnBar_) w.weatherOnBar = weatherOnBar_->IsChecked();
    if (weatherUnits_) w.units = weatherUnits_->GetSelectedIndex() == 1 ? "imperial" : "metric";
    if (widgetRefresh_) {
        w.refreshMinutes = ChoiceAt(UltraDesktop::kWidgetRefreshChoices, widgetRefresh_->GetSelectedIndex(), 30);
    }
    if (stocksSource_) w.stocksSource = stocksSource_->GetSelectedIndex() == 1 ? "finnhub" : "yahoo";
    if (!settings.Save(path, &error)) {
        if (widgetsStatus_) widgetsStatus_->SetText(TrF("Not saved: {0}", error));
        return;
    }
    if (widgetsStatus_) widgetsStatus_->SetText(TrF("Saved to {0}", path));
}

void UOSSettingsWindow::SearchWidgetPlace() {
    if (!placeSearch_ || !placeMatches_) return;
    const std::string name = placeSearch_->GetText();
    if (name.find_first_not_of(" \t") == std::string::npos) return;
    placeSearchButton_->SetDisabled(true);
    placeMatches_->SetDisabled(true);
    placeMatches_->ClearItems();
    placesFound_.clear();
    placeMatches_->SetPlaceholderText(Tr("Searching..."));
    struct Found {
        std::vector<UltraDesktop::WeatherPlace> places;
        std::string error;
    };
    const std::string language = UltraLocalisation::CurrentLanguage();
    widgetWork_.Run<Found>([name, language]() {
        Found found;
        found.places = UltraDesktop::SearchWeatherPlaces(name, language, &found.error);
        return found;
    }, [this, name](Found found) {
        if (placeSearchButton_) placeSearchButton_->SetDisabled(false);
        if (!placeMatches_) return;
        placesFound_ = std::move(found.places);
        if (!found.error.empty()) {
            placeMatches_->SetPlaceholderText(TrF("The search failed: {0}", found.error));
            return;
        }
        if (placesFound_.empty()) {
            placeMatches_->SetPlaceholderText(TrF("Nothing is called \"{0}\"", name));
            return;
        }
        refreshing_ = true;
        for (const UltraDesktop::WeatherPlace& place : placesFound_) {
            placeMatches_->AddItem(UltraDesktop::DescribePlace(place));
        }
        placeMatches_->SetSelectedIndex(-1, false);
        refreshing_ = false;
        placeMatches_->SetPlaceholderText(TrF("{0} found: choose one", static_cast<long>(placesFound_.size())));
        placeMatches_->SetDisabled(false);
    });
}

void UOSSettingsWindow::ChooseWidgetPlace(int index) {
    if (index < 0 || static_cast<size_t>(index) >= placesFound_.size()) return;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    if (path.empty()) return;
    const UltraDesktop::WeatherPlace& place = placesFound_[static_cast<size_t>(index)];
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(path, &error);
    settings.widgets.placeName = UltraDesktop::DescribePlace(place);
    settings.widgets.latitude = place.latitude;
    settings.widgets.longitude = place.longitude;
    if (!settings.Save(path, &error)) {
        if (widgetsStatus_) widgetsStatus_->SetText(TrF("Not saved: {0}", error));
        return;
    }
    if (widgetPlace_) widgetPlace_->SetText(settings.widgets.placeName);
    if (widgetsStatus_) widgetsStatus_->SetText(TrF("Saved to {0}", path));
}

void UOSSettingsWindow::StoreStocksKey(const std::string& key) {
    if (stocksKeySave_) stocksKeySave_->SetDisabled(true);
    if (stocksKeyRemove_) stocksKeyRemove_->SetDisabled(true);
    if (stocksKeyState_) stocksKeyState_->SetText(key.empty() ? Tr("Removing the key...") : Tr("Saving the key..."));
    struct Stored {
        bool ok = false;
        std::string error;
    };
    widgetWork_.Run<Stored>([key]() {
        Stored stored;
        stored.ok = UltraDesktop::SaveStocksKey(key, &stored.error);
        return stored;
    }, [this, removed = key.empty()](Stored stored) {
        if (stocksKeySave_) stocksKeySave_->SetDisabled(false);
        if (!stored.ok) {
            if (stocksKeyState_) stocksKeyState_->SetText(TrF("The key was not saved: {0}", stored.error));
            if (stocksKeyRemove_) stocksKeyRemove_->SetDisabled(false);
            return;
        }
        if (stocksKey_) stocksKey_->SetText("");   // typed once, never shown again
        if (stocksKeyState_) {
            stocksKeyState_->SetText(removed ? Tr("No key stored: share prices come from Yahoo Finance alone.")
                                             : Tr("A key is stored."));
        }
        if (stocksKeyRemove_) stocksKeyRemove_->SetDisabled(removed);
        // The running desktop reads the key again when the stamp moves.
        const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
        if (path.empty()) return;
        UltraDesktop::DesktopSettings settings;
        std::string error;
        settings.Load(path, &error);
        ++settings.widgets.stocksKeyStamp;
        if (!settings.Save(path, &error) && widgetsStatus_) widgetsStatus_->SetText(TrF("Not saved: {0}", error));
    });
}

// ===== DESKTOP =====

void UOSSettingsWindow::BuildDesktopPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-desktop");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    {
        // The longest page: in a large desktop font its rows outgrow the
        // window, so it scrolls rather than losing its last rows under the bar.
        ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
        cs.autoShowScrollbars = true;
        cs.autoShowHorizontalScrollbar = false;
        page->SetContainerStyle(cs);
    }

    auto title = MakeLabel("uos-dt-title", Tr("Desktop"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-dt-caption",
            Tr("The ULTRA OS desktop (UltraDesktop): where its taskbar sits, the "
            "picture behind it, and what its buttons open."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto body = std::make_shared<UltraCanvasContainer>("uos-dt-body");
    body->layout.SetFlexColumn().SetFlexGap(8)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    body->SetMargin(14, 0, 0, 0);

    // caption | field [| extra], the captions in one column.
    std::vector<std::shared_ptr<UltraCanvasLabel>> captions;
    auto addRow = [&](const std::string& id, const std::string& captionText,
                      const std::shared_ptr<UltraCanvasUIElement>& field,
                      const std::shared_ptr<UltraCanvasUIElement>& extra = nullptr) {
        auto row = std::make_shared<UltraCanvasContainer>(id);
        row->layout.SetFlexRow().SetFlexGap(8)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.height = CSSLayout::Dimension::Px(30);
        auto label = MakeLabel(id + "-label", captionText);
        // The column's width is set once every row is in (FitCaptionColumn).
        captions.push_back(label);
        row->AddChild(label);
        field->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        field->size.width = CSSLayout::Dimension::Px(0);
        row->AddChild(field);
        if (extra) {
            extra->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            row->AddChild(extra);
        }
        body->AddChild(row);
    };
    // A text field is written when it is left or Return is pressed - not per
    // keystroke, which would rebuild the desktop for every letter.
    auto wireText = [this](const std::shared_ptr<UltraCanvasTextInput>& input) {
        input->onEnterPressed = [this](const std::string&) {
            SaveDesktopPage();
            return true;
        };
        input->onFocusLost = [this]() { SaveDesktopPage(); };
    };

    // Several screens: a picture of them, as they stand beside each other,
    // each with its bars. The layout and the two rows below it are the chosen
    // screen's own. Filled in RefreshScreens.
    {
        screensBox_ = std::make_shared<UltraCanvasContainer>("uos-dt-screens");
        screensBox_->layout.SetFlexColumn().SetFlexGap(8)
                           .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        screensBox_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        auto heading = MakeLabel("uos-dt-screens-label", Tr("Screens"));
        heading->SetFontWeight(FontWeight::Bold);
        screensBox_->AddChild(heading);
        screensPicture_ = std::make_shared<UltraCanvasContainer>("uos-dt-screens-picture");
        screensPicture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        screensBox_->AddChild(screensPicture_);
        screensBox_->AddChild(MakeText("uos-dt-screens-hint",
                Tr("Click a screen: its layout, its taskbar and its toolbar are chosen below."),
                kTextWidth, TextFontSize(), MutedTextColor()));
        // Wrapped: a main screen that is a laptop's own has a long title.
        screenName_ = MakeText("uos-dt-screen-name", "");
        screenName_->SetFontWeight(FontWeight::Bold);
        screenName_->SetMargin(6, 0, 0, 0);
        screensBox_->AddChild(screenName_);
        body->AddChild(screensBox_);
    }

    // The desktop's layouts, each with its picture; the chosen one stays
    // pressed. One click chooses and writes.
    {
        auto heading = MakeLabel("uos-dt-layout-label", Tr("Layout"));
        heading->SetFontWeight(FontWeight::Bold);
        body->AddChild(heading);
        auto tiles = std::make_shared<UltraCanvasContainer>("uos-dt-layouts");
        tiles->layout.SetFlexRow().SetFlexGap(12).SetFlexWrap(CSSLayout::FlexWrap::Wrap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Start);
        tiles->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        tiles->SetMargin(0, 0, 6, 0);
        layoutTiles_.clear();
        for (const UltraDesktop::DesktopLayoutChoice& choice : UltraDesktop::DesktopSettings::Layouts()) {
            const std::string id = choice.id;
            auto tile = std::make_shared<UltraCanvasButton>("uos-dt-layout-" + id, 0, 0, 184, 150,
                                                            UltraDesktop::DesktopLayoutLabel(choice));
            tile->SetIcon(GetResourcesDir() + choice.thumbnail);
            tile->SetIconSize(160, 100);
            tile->SetIconPosition(ButtonIconPosition::Top);
            tile->SetIconSpacing(8);
            tile->SetCanToggled(true);
            tile->SetTooltip(UltraDesktop::DesktopLayoutLabel(choice));
            tile->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            // A tile is a radio button: a click on the chosen one keeps it.
            tile->onToggle = [this, id](bool) {
                if (refreshing_) return;
                ChangeScreenBars([&id](UltraDesktop::ScreenBars& bars) { bars.ChooseLayout(id); });
            };
            SettingsPageKit::FollowKitLook(tile, ShowChosen);
            layoutTiles_.emplace_back(id, tile);
            tiles->AddChild(tile);
        }
        body->AddChild(tiles);
    }

    // The two bars, each at an edge or not shown. The items are the places
    // the layout has for it (ShowScreenBars).
    barEdge_ = std::make_shared<UltraCanvasDropdown>("uos-dt-edge", 0, 0, 200, 28);
    barEdge_->SetTooltip(Tr("The ULTRA OS button, the Applications button, the running and the pinned applications."));
    barEdge_->onSelectionChanged = [this](int, const DropdownItem& item) {
        if (refreshing_) return;
        ChangeScreenBars([where = item.value](UltraDesktop::ScreenBars& bars) {
            bars.taskbar = where != kBarNotShown;
            // The panel layout has both bars in one.
            if (bars.layout == "panel") bars.toolbar = bars.taskbar;
            // The dock's place is fixed: the edge kept is the other layouts'.
            if (bars.taskbar && bars.layout != "dock") UltraDesktop::ParseTaskbarEdge(where, bars.taskbarEdge);
        });
    };
    addRow("uos-dt-edge-row", Tr("Taskbar"), barEdge_);

    toolbarEdge_ = std::make_shared<UltraCanvasDropdown>("uos-dt-toolbar-edge", 0, 0, 200, 28);
    toolbarEdge_->SetTooltip(Tr("The clock, the weather, the virtual desktops, the tools and the info icons."));
    toolbarEdge_->onSelectionChanged = [this](int, const DropdownItem& item) {
        if (refreshing_) return;
        ChangeScreenBars([where = item.value](UltraDesktop::ScreenBars& bars) {
            bars.toolbar = where != kBarNotShown;
            if (bars.toolbar && bars.layout == "bars") UltraDesktop::ParseTaskbarEdge(where, bars.toolbarEdge);
        });
    };
    addRow("uos-dt-toolbar-edge-row", Tr("Toolbar"), toolbarEdge_);

    allScreens_ = MakeLabel("uos-dt-all-screens", Tr("All screens"));
    allScreens_->SetFontWeight(FontWeight::Bold);
    allScreens_->SetMargin(8, 0, 0, 0);
    body->AddChild(allScreens_);

    theme_ = std::make_shared<UltraCanvasDropdown>("uos-dt-theme", 0, 0, 200, 28);
    // The look of every application, the desktop's bars included - the
    // same setting as Appearance > Look, written to Appearance.conf.
    theme_->AddItem(Tr("Dark"), "dark");
    theme_->AddItem(Tr("Light"), "light");
    theme_->AddItem(Tr("As the system"), "system");
    theme_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-theme-row", Tr("Theme"), theme_);

    dropFiles_ = std::make_shared<UltraCanvasDropdown>("uos-dt-drop", 0, 0, 200, 28);
    dropFiles_->AddItem(Tr("Sticker board (Unsorted)"), "board");
    dropFiles_->AddItem(Tr("Desktop (as icons)"), "desktop");
    dropFiles_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-drop-row", Tr("Dropped files"), dropFiles_);

    // The battery on the right bar: its percentage as a badge, or the icon
    // alone (whose fill shows the level either way).
    battery_ = std::make_shared<UltraCanvasDropdown>("uos-dt-battery", 0, 0, 220, 28);
    battery_->AddItem(Tr("Icon and percentage"), "percent");
    battery_->AddItem(Tr("Icon only"), "icon");
    battery_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-battery-row", Tr("Battery"), battery_);

    // The battery warnings: the desktop says so when the battery, not
    // charging, has fallen to the first level, and again - until closed -
    // at the second. Each at one of a few levels, or off; the items are
    // filled in RefreshDesktopPage, with the level the settings hold.
    batteryLow_ = std::make_shared<UltraCanvasDropdown>("uos-dt-battery-low", 0, 0, 220, 28);
    batteryLow_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-battery-low-row", Tr("First battery warning"), batteryLow_);
    batteryCritical_ = std::make_shared<UltraCanvasDropdown>("uos-dt-battery-critical", 0, 0, 220, 28);
    batteryCritical_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-battery-critical-row", Tr("Second battery warning"), batteryCritical_);

    // While nobody is at the computer: when the desktop dims the screen and
    // when it suspends the computer, on the battery and on mains power.
    // Each after one of a few times, or never; the items are filled in
    // RefreshDesktopPage. Where something else does this already - another
    // desktop's power manager, Windows, macOS - the desktop leaves it alone,
    // and the fields say so.
    std::string powerManager;
    const bool managed = UltraCanvasSystemPower::HasSystemPowerManager(&powerManager);
    const auto addIdle = [&](std::shared_ptr<UltraCanvasDropdown>& list, const std::string& id,
                             const std::string& caption) {
        list = std::make_shared<UltraCanvasDropdown>(id, 0, 0, 220, 28);
        list->onSelectionChanged = [this](int, const DropdownItem&) {
            if (!refreshing_) SaveDesktopPage();
        };
        if (managed) {
            list->SetTooltip(TrF("Not used in this session: {0} dims the screen and suspends the computer itself.",
                                 powerManager));
        }
        addRow(id + "-row", caption, list);
    };
    addIdle(idleDim_, "uos-dt-idle-dim", Tr("Dim the screen after"));
    addIdle(idleSuspendBattery_, "uos-dt-idle-suspend-battery", Tr("Suspend on battery after"));
    addIdle(idleSuspendMains_, "uos-dt-idle-suspend-mains", Tr("Suspend on mains power after"));

    wallpaper_ = std::make_shared<UltraCanvasTextInput>("uos-dt-wallpaper", 0, 0, 260, 28);
    wallpaper_->SetPlaceholder(Tr("ULTRA OS A (the default picture)"));
    wireText(wallpaper_);
    auto browse = std::make_shared<UltraCanvasButton>("uos-dt-browse", 0, 0, 90, 28, Tr("Browse..."));
    browse->SetFontSize(TextFontSize());
    browse->SetOnClick([this]() { BrowseWallpaper(); });
    addRow("uos-dt-wallpaper-row", Tr("Wallpaper"), wallpaper_, browse);

    const auto addChoice = [&](std::shared_ptr<UltraCanvasDropdown>& list, const std::string& id,
                               const std::string& caption) {
        list = std::make_shared<UltraCanvasDropdown>(id, 0, 0, 260, 28);
        list->onSelectionChanged = [this](int, const DropdownItem&) {
            if (!refreshing_) SaveDesktopPage();
        };
        addRow(id + "-row", caption, list);
    };
    addChoice(wallpaperFit_, "uos-dt-wallpaper-fit", Tr("Wallpaper size"));
    wallpaperFit_->AddItem(Tr("Fill the screen, edges cut off"), "fill");
    wallpaperFit_->AddItem(Tr("Show the whole picture"), "whole");
    wallpaperFit_->AddItem(Tr("Stretch to the screen"), "stretch");

    // A picture of the Earth from space in the wallpaper's place, where the
    // desktop can fetch one.
    if (UltraDesktop::WidgetNetworkAvailable()) {
        addChoice(liveEarth_, "uos-dt-live-earth", Tr("Live Earth"));
        liveEarth_->SetTooltip(Tr("The newest picture of the Earth from space in place of the wallpaper."));
        liveEarth_->AddItem(Tr("Off"), "");
        for (const UltraDesktop::EarthView& view : UltraDesktop::EarthViews()) {
            liveEarth_->AddItem(UltraDesktop::EarthViewName(view.id), view.id);
        }
        addChoice(liveEarthEvery_, "uos-dt-live-earth-every", Tr("New picture"));
        addChoice(liveEarthSize_, "uos-dt-live-earth-size", Tr("Picture quality"));
        liveEarthSize_->SetTooltip(Tr("High resolution downloads up to a few megabytes for each picture, standard a quarter of that."));
        liveEarthSize_->AddItem(Tr("High resolution"), "high");
        liveEarthSize_->AddItem(Tr("Standard"), "standard");
    }

    ramDisc_ = std::make_shared<UltraCanvasTextInput>("uos-dt-ramdisc", 0, 0, 260, 28);
    ramDisc_->SetPlaceholder(Tr("None: no RAM disc button"));
    ramDisc_->SetTooltip(Tr("\"ultrafiler\": UltraFiler shows its RAM disc, or offers to make one. A folder: that folder opens. Empty: no RAM disc button."));
    wireText(ramDisc_);
    addRow("uos-dt-ramdisc-row", Tr("RAM disc"), ramDisc_);

    filer_ = std::make_shared<UltraCanvasTextInput>("uos-dt-filer", 0, 0, 260, 28);
    wireText(filer_);
    addRow("uos-dt-filer-row", Tr("File manager"), filer_);

    desktops_ = std::make_shared<UltraCanvasDropdown>("uos-dt-desktops", 0, 0, 120, 28);
    for (int i = 1; i <= 9; ++i) desktops_->AddItem(std::to_string(i), std::to_string(i));
    desktops_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-desktops-row", Tr("Virtual desktops"), desktops_);

    // UltraClipboard, UltraSnip and UltraToDo: only on the right bar's tool
    // group, or listed on the taskbar as well.
    toolApps_ = std::make_shared<UltraCanvasDropdown>("uos-dt-toolapps", 0, 0, 220, 28);
    toolApps_->AddItem(Tr("Only on the tool group"), "group");
    toolApps_->AddItem(Tr("On the taskbar too"), "taskbar");
    toolApps_->SetTooltip(Tr("UltraClipboard, UltraSnip and UltraToDo have buttons on the toolbar; their windows show on the taskbar only when chosen here."));
    toolApps_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-toolapps-row", Tr("Tool applications"), toolApps_);

    // The order of those tools: the ones used most first, or always the same.
    toolOrder_ = std::make_shared<UltraCanvasDropdown>("uos-dt-toolorder", 0, 0, 220, 28);
    toolOrder_->AddItem(Tr("Most used first"), "use");
    toolOrder_->AddItem(Tr("Fixed"), "fixed");
    toolOrder_->SetTooltip(Tr("The tools used more often come first, or all keep their usual order."));
    toolOrder_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-toolorder-row", Tr("Tool order"), toolOrder_);

    // The Sticker board: how a card shows its file, and the size of the
    // preview that opens when the pointer rests on one.
    boardDisplay_ = std::make_shared<UltraCanvasDropdown>("uos-dt-boarddisplay", 0, 0, 220, 28);
    boardDisplay_->AddItem(Tr("Text only"), "text");
    boardDisplay_->AddItem(Tr("Thumbnail and text"), "thumbnail");
    boardDisplay_->AddItem(Tr("Thumbnail and text in a row"), "row");
    boardDisplay_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-boarddisplay-row", Tr("Sticker board cards"), boardDisplay_);

    boardPreview_ = std::make_shared<UltraCanvasDropdown>("uos-dt-boardpreview", 0, 0, 120, 28);
    boardPreview_->AddItem(Tr("Small"), "small");
    boardPreview_->AddItem(Tr("Medium"), "medium");
    boardPreview_->AddItem(Tr("Large"), "large");
    boardPreview_->onSelectionChanged = [this](int, const DropdownItem&) {
        if (!refreshing_) SaveDesktopPage();
    };
    addRow("uos-dt-boardpreview-row", Tr("Hover preview"), boardPreview_);

    // Only where there is a system desktop to take the place of (Windows).
    if (UltraCanvasDesktopShell::CanReplaceSystemDesktop()) {
        systemDesktop_ = std::make_shared<UltraCanvasDropdown>("uos-dt-replace", 0, 0, 300, 28);
        systemDesktop_->AddItem(Tr("The Windows desktop"), "none");
        systemDesktop_->AddItem(Tr("UltraDesktop beside Explorer"), "beside");
        // Instead of Explorer where Windows can make that switch - and for
        // an account that already runs so on a Windows that cannot (Windows
        // 10, switched by an earlier version): the list shows what is true,
        // and the other two are its ways out.
        if (UltraCanvasDesktopShell::CanReplaceSystemDesktop(DesktopReplacement::Instead) ||
            UltraCanvasDesktopShell::GetSystemDesktopReplacement() == DesktopReplacement::Instead) {
            systemDesktop_->AddItem(Tr("UltraDesktop instead of Explorer"), "instead");
        }
        systemDesktop_->onSelectionChanged = [this](int index, const DropdownItem&) {
            if (refreshing_) return;
            SetSystemDesktop(index == 2 ? DesktopReplacement::Instead
                             : index == 1 ? DesktopReplacement::Beside
                                          : DesktopReplacement::Off);
        };
        addRow("uos-dt-replace-row", Tr("At sign-in"), systemDesktop_);
    }
    FitCaptionColumn(captions);
    page->AddChild(body);

    // What starts with the desktop, unseen (UltraDesktop's own list):
    // ChatCube and UltraMail minimized, UltraClipboard and
    // UltraNotifications with no window, the Sticker board made ready.
    auto startupTitle = MakeLabel("uos-dt-startup-title", Tr("Start with the desktop"), TextFontSize());
    startupTitle->SetFontWeight(FontWeight::Bold);
    startupTitle->SetMargin(16, 0, 4, 0);
    page->AddChild(startupTitle);
    startup_.clear();
    for (const UltraDesktop::StartupProgram& program : UltraDesktop::DesktopSettings::StartupPrograms()) {
        const std::string id = std::string("uos-dt-startup-") + program.program;
        auto box = std::make_shared<UltraCanvasCheckbox>(id, 0, 0, 520, 26, UltraDesktop::StartupProgramLabel(program));
        box->layoutItem.SetFlexShrink(0);
        box->onStateChanged = [this](CheckedState, CheckedState) {
            if (!refreshing_) SaveDesktopPage();
        };
        startup_.emplace_back(program.program, box);
        page->AddChild(box);
    }

    // Windows, but a copy that cannot switch (the Microsoft Store one, whose
    // registry changes sign-in never sees): say why the choice is missing.
    if (const std::string why = UltraCanvasDesktopShell::GetSystemDesktopSwitchUnavailableReason();
        !why.empty()) {
        auto note = MakeText("uos-dt-replace-note", Tr("At sign-in") + ": " + why, kTextWidth, TextFontSize(),
                             MutedTextColor());
        note->SetMargin(10, 0, 0, 0);
        page->AddChild(note);
    } else if (const std::string whyNotInstead = UltraCanvasDesktopShell::GetSystemDesktopSwitchUnavailableReason(
                       DesktopReplacement::Instead);
               !whyNotInstead.empty()) {
        // A Windows on which only "beside Explorer" is offered (Windows 10):
        // say why the third choice is missing - or, for an account that
        // still runs instead of Explorer, why it cannot be chosen again.
        auto note = MakeText("uos-dt-instead-note", whyNotInstead, kTextWidth, TextFontSize(), MutedTextColor());
        note->SetMargin(10, 0, 0, 0);
        page->AddChild(note);
    }

    desktopStatus_ = MakeLabel("uos-dt-status", "", TextFontSize(), MutedTextColor());
    desktopStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(desktopStatus_);

    auto spacer = std::make_shared<UltraCanvasContainer>("uos-dt-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    spacer->size.height = CSSLayout::Dimension::Px(24);
    page->AddChild(spacer);

    std::vector<std::string> noteTexts = {
            Tr("Changes are saved at once - a text field when you leave it or press "
               "Return - and a running desktop takes them over within a second."),
            Tr("The RAM disc button: \"ultrafiler\" has UltraFiler show its RAM disc, "
               "or offer to make one when there is none; a folder opens that folder; "
               "empty, no button. The file manager is the program its folder buttons start. "
               "Virtual desktops are asked of the window manager, which may offer a "
               "different number."),
            Tr("A program that starts with the desktop opens minimized a few seconds "
               "after it - unless it is running already - and keeps working in the "
               "background: ChatCube receives messages, UltraMail fetches mail and "
               "shows the unread count on the desktop's mail icon. The desktop's "
               "settings button offers the same choice on its right-click menu.")};
    // What "instead of Explorer" means - where that choice is in the list.
    const bool insteadListed =
        systemDesktop_ && (UltraCanvasDesktopShell::CanReplaceSystemDesktop(DesktopReplacement::Instead) ||
                           UltraCanvasDesktopShell::GetSystemDesktopReplacement() == DesktopReplacement::Instead);
    if (systemDesktop_ && !insteadListed) {
        noteTexts.push_back(
            Tr("At sign-in, for this account: beside Explorer, UltraDesktop starts "
               "with the session and Explorer's taskbar hides itself, while "
               "Explorer's tray, notifications and Start menu keep working - from "
               "now on."));
    }
    if (insteadListed) {
        noteTexts.push_back(
            Tr("At sign-in, for this account: beside Explorer, UltraDesktop starts "
               "with the session and Explorer's taskbar hides itself, while "
               "Explorer's tray, notifications and Start menu keep working - from "
               "now on. Instead of Explorer, UltraDesktop is the whole desktop from "
               "the next sign-in: it shows the programs' tray icons and offers "
               "sign out, restart and shut down; Explorer does not start, and with "
               "it go the parts of Windows it hosts (the Start menu, the quick "
               "settings, the notification centre). Should UltraDesktop fail, "
               "Explorer starts in its place for that session."));
        noteTexts.push_back(
            Tr("Windows' own Settings and the other Microsoft Store apps need a part "
               "of Windows that Explorer brings up. Instead of Explorer they open on "
               "Windows 11, which has a stand-in for it that UltraDesktop starts; on "
               "Windows 10 they do not open - use the Control Panel there, or "
               "UltraDesktop beside Explorer."));
    }
    if (systemDesktop_) {
        noteTexts.push_back(
            Tr("\"The Windows desktop\", or \"Switch back to the Windows desktop\" on "
               "the desktop's settings button, brings Explorer back at once. If the "
               "desktop ever does not respond: Ctrl+Shift+Esc, \"Run new task\", "
               "UltraDesktop --restore-desktop."));
    }
    auto notes = MakeNotes("uos-dt-note", noteTexts);
    page->AddChild(notes);

    pages[kPageDesktop] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::RefreshScreens(const UltraDesktop::DesktopSettings& settings) {
    if (!screensPicture_) return;
    // As the desktop does: its main screen is the primary monitor, and one
    // that shows the same area (mirrored) has no bars of its own.
    const std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
    std::vector<ScreenTile> found;
    if (!screens.empty()) {
        const auto primary = std::find_if(screens.begin(), screens.end(),
                                          [](const DesktopScreenInfo& screen) { return screen.primary; });
        const DesktopScreenInfo main = primary == screens.end() ? screens.front() : *primary;
        found.push_back({"", main, nullptr});
        for (const DesktopScreenInfo& area : screens) {
            const bool inside = area.x >= main.x && area.y >= main.y && area.x + area.width <= main.x + main.width &&
                                area.y + area.height <= main.y + main.height;
            if (inside || area.width <= 0 || area.height <= 0) continue;
            found.push_back({UltraDesktop::DesktopScreenKey(area.name, area.x, area.y, area.width, area.height), area,
                             nullptr});
        }
    }
    const bool same = std::equal(found.begin(), found.end(), screenTiles_.begin(), screenTiles_.end(),
                                 [](const ScreenTile& a, const ScreenTile& b) {
                                     // Another monitor on the same connection is another screen to name.
                                     return a.key == b.key && a.area == b.area && a.area.model == b.area.model &&
                                            a.area.pixelWidth == b.area.pixelWidth &&
                                            a.area.pixelHeight == b.area.pixelHeight &&
                                            a.area.widthMillimetres == b.area.widthMillimetres &&
                                            a.area.heightMillimetres == b.area.heightMillimetres;
                                 });
    if (!same || screenTiles_.empty()) {
        for (const ScreenTile& tile : screenTiles_) {
            if (tile.button) screensPicture_->RemoveChild(tile.button);
        }
        screenTiles_ = std::move(found);
        if (screenTiles_.size() > 1) {
            // All of them in one scale, where they stand, with a little air
            // between two that touch.
            int left = screenTiles_[0].area.x, top = screenTiles_[0].area.y;
            int right = left + screenTiles_[0].area.width, bottom = top + screenTiles_[0].area.height;
            for (const ScreenTile& tile : screenTiles_) {
                left = std::min(left, tile.area.x);
                top = std::min(top, tile.area.y);
                right = std::max(right, tile.area.x + tile.area.width);
                bottom = std::max(bottom, tile.area.y + tile.area.height);
            }
            const float scale = std::min(static_cast<float>(kTextWidth) / static_cast<float>(right - left),
                                         static_cast<float>(kScreensHeight) / static_cast<float>(bottom - top));
            // A screen under another one stands lower by what is under that
            // one: its stand has to fit between the two.
            const auto standsAbove = [this](const ScreenTile& tile) {
                int above = 0;
                const DesktopScreenInfo* under = &tile.area;
                // Bounded by the number of screens: each step goes up by one.
                for (size_t step = 0; under && step < screenTiles_.size(); ++step) {
                    const DesktopScreenInfo* next = nullptr;
                    for (const ScreenTile& other : screenTiles_) {
                        if (other.area.y + other.area.height > under->y) continue;
                        // The lowest top edge leaves room for the most above.
                        if (!next || other.area.y > next->y) next = &other.area;
                    }
                    if (next) ++above;
                    under = next;
                }
                return above;
            };
            int pictureBottom = 0;
            for (ScreenTile& tile : screenTiles_) {
                const int x = static_cast<int>(std::lround(static_cast<float>(tile.area.x - left) * scale)) + 2;
                const int y = static_cast<int>(std::lround(static_cast<float>(tile.area.y - top) * scale)) + 2 +
                              standsAbove(tile) * kTallestStand;
                const int width = std::max(24, static_cast<int>(static_cast<float>(tile.area.width) * scale) - 4);
                tile.screenHeight = std::max(24, static_cast<int>(static_cast<float>(tile.area.height) * scale) - 4) -
                                    2 * kScreenFrame;
                const int height = tile.screenHeight + StandHeight(ShapeOfScreen(tile.area), tile.screenHeight) +
                                   2 * kScreenFrame;
                pictureBottom = std::max(pictureBottom, y + height + 2);
                tile.button = std::make_shared<UltraCanvasButton>(
                        "uos-dt-screen-" + std::to_string(&tile - screenTiles_.data() + 1), x, y, width, height, "");
                tile.button->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
                constexpr int kPadding = kScreenFrame - kChosenBorder;
                tile.button->SetPadding(kPadding, kPadding, kPadding, kPadding);
                tile.button->SetIconPosition(ButtonIconPosition::Center);
                tile.button->SetIconSize(width - 2 * kScreenFrame, height - 2 * kScreenFrame);
                tile.button->SetCanToggled(true);
                // A radio button, as the layout tiles.
                tile.button->onToggle = [this, key = tile.key](bool) {
                    if (!refreshing_) ChooseScreen(key);
                };
                SettingsPageKit::FollowKitLook(tile.button, ShowChosen);
                screensPicture_->AddChild(tile.button);
            }
            screensPicture_->size.height = CSSLayout::Dimension::Px(pictureBottom);
        }
        screensPicture_->InvalidateLayout();
    }
    if (std::none_of(screenTiles_.begin(), screenTiles_.end(),
                     [this](const ScreenTile& tile) { return tile.key == screen_; })) {
        screen_.clear();   // unplugged: back to the main one
    }
    const bool several = screenTiles_.size() > 1;
    if (screensBox_) screensBox_->SetVisible(several);
    if (allScreens_) allScreens_->SetVisible(several);
}

void UOSSettingsWindow::ShowScreenBars(const UltraDesktop::DesktopSettings& settings) {
    const bool was = refreshing_;
    refreshing_ = true;   // showing what is chosen must not write the file
    for (size_t i = 0; i < screenTiles_.size(); ++i) {
        const ScreenTile& tile = screenTiles_[i];
        // Two monitors of one model: which connection each hangs on.
        ScreenTitle title = TitleOfScreen(tile.area);
        const auto alike = std::count_if(screenTiles_.begin(), screenTiles_.end(), [&title](const ScreenTile& other) {
            return TitleOfScreen(other.area).full == title.full;
        });
        if (alike > 1 && !tile.area.name.empty() && tile.area.name != title.full) {
            title.shown += " (" + tile.area.name + ")";
            title.full += " (" + tile.area.name + ")";
        }
        // "Screen 2 - DELL U2720Q, 27″, 3840 × 2160, 163 DPI"
        std::string name = tile.key.empty() ? TrF("Screen {0} (main screen)", std::to_string(i + 1))
                                            : TrF("Screen {0}", std::to_string(i + 1));
        name += " - ";
        if (!title.full.empty()) name += title.full + ", ";
        name += MeasuresOfScreen(tile.area);
        if (tile.key == screen_ && screenName_) screenName_->SetText(name);
        if (!tile.button) continue;
        const std::string svg = ScreenPicture(ShapeOfScreen(tile.area), tile.button->GetWidth() - 2 * kScreenFrame,
                                              tile.screenHeight, settings.BarsOn(tile.key), static_cast<int>(i) + 1,
                                              title.shown);
        tile.button->SetIcon(UCImage::LoadFromMemory(reinterpret_cast<const uint8_t*>(svg.data()), svg.size()));
        tile.button->SetTooltip(name);
        tile.button->SetPressed(tile.key == screen_);
        ShowChosen(*tile.button);
    }

    const UltraDesktop::ScreenBars bars = settings.BarsOn(screen_);
    // None is the chosen one on a screen that shows neither bar.
    for (const auto& [id, tile] : layoutTiles_) {
        if (!tile) continue;
        tile->SetPressed(!bars.Empty() && id == bars.layout);
        ShowChosen(*tile);
    }
    const auto fill = [](UltraCanvasDropdown& list, const std::vector<UltraDesktop::TaskbarEdge>& places, bool shown,
                         UltraDesktop::TaskbarEdge edge) {
        list.ClearItems();
        int index = static_cast<int>(places.size());   // the last item: not shown
        for (size_t i = 0; i < places.size(); ++i) {
            const char* value = UltraDesktop::TaskbarEdgeName(places[i]);
            switch (places[i]) {
                case UltraDesktop::TaskbarEdge::Left:   list.AddItem(Tr("Left"), value); break;
                case UltraDesktop::TaskbarEdge::Right:  list.AddItem(Tr("Right"), value); break;
                case UltraDesktop::TaskbarEdge::Top:    list.AddItem(Tr("Top"), value); break;
                case UltraDesktop::TaskbarEdge::Bottom: list.AddItem(Tr("Bottom"), value); break;
            }
            if (shown && (places[i] == edge || i == 0)) index = static_cast<int>(i);
        }
        list.AddItem(Tr("Not shown"), kBarNotShown);
        list.SetSelectedIndex(index, false);
    };
    using Edge = UltraDesktop::TaskbarEdge;
    if (barEdge_ && toolbarEdge_) {
        if (bars.layout == "dock") {
            fill(*barEdge_, {Edge::Bottom}, bars.taskbar, Edge::Bottom);
            fill(*toolbarEdge_, {Edge::Top}, bars.toolbar, Edge::Top);
        } else if (bars.layout == "panel") {
            fill(*barEdge_, {Edge::Left, Edge::Right}, !bars.Empty(), bars.taskbarEdge);
            fill(*toolbarEdge_, {Edge::Left, Edge::Right}, !bars.Empty(), bars.taskbarEdge);
        } else {
            const std::vector<Edge> edges = {Edge::Left, Edge::Right, Edge::Top, Edge::Bottom};
            fill(*barEdge_, edges, bars.taskbar, bars.taskbarEdge);
            fill(*toolbarEdge_, edges, bars.toolbar, bars.toolbarEdge);
        }
        // One panel holds both: it is where the taskbar row says.
        toolbarEdge_->SetDisabled(bars.layout == "panel");
    }
    refreshing_ = was;
}

void UOSSettingsWindow::ChooseScreen(const std::string& screen) {
    screen_ = screen;
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(UltraDesktop::DesktopSettings::DefaultPath(), &error);
    ShowScreenBars(settings);
}

void UOSSettingsWindow::ChangeScreenBars(const std::function<void(UltraDesktop::ScreenBars&)>& change) {
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    if (path.empty()) return;
    // Read, change, write: only this screen's bars.
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(path, &error);
    UltraDesktop::ScreenBars bars = settings.BarsOn(screen_);
    change(bars);
    settings.SetBarsOn(bars);
    const bool saved = settings.Save(path, &error);
    ShowScreenBars(settings);
    if (desktopStatus_) desktopStatus_->SetText(saved ? TrF("Saved to {0}", path) : TrF("Not saved: {0}", error));
}

void UOSSettingsWindow::RefreshDesktopPage() {
    UltraDesktop::DesktopSettings settings;
    std::string error;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    const bool read = settings.Load(path, &error);

    refreshing_ = true;
    RefreshScreens(settings);
    ShowScreenBars(settings);
    if (theme_) {
        const std::string look = AppearanceSettings::Load().look;
        theme_->SetSelectedIndex(look == "dark" ? 0 : look == "light" ? 1 : 2, false);
    }
    if (dropFiles_) dropFiles_->SetSelectedIndex(settings.dropFilesOn == "desktop" ? 1 : 0, false);
    if (battery_) battery_->SetSelectedIndex(settings.batteryPercent ? 0 : 1, false);
    // "Off", the levels offered and - between them, where it belongs - a
    // level written into the file by hand.
    const auto fillLevels = [](UltraCanvasDropdown& list, const int* offered, size_t count, int current) {
        std::vector<int> levels(offered, offered + count);
        if (current > 0 && std::find(levels.begin(), levels.end(), current) == levels.end()) levels.push_back(current);
        std::sort(levels.begin(), levels.end());
        list.ClearItems();
        list.AddItem(Tr("Off"), "0");
        int index = 0;
        for (size_t i = 0; i < levels.size(); ++i) {
            list.AddItem(TrF("At {0}%", levels[i]), std::to_string(levels[i]));
            if (levels[i] == current) index = static_cast<int>(i) + 1;
        }
        list.SetSelectedIndex(index, false);
    };
    if (batteryLow_) {
        fillLevels(*batteryLow_, UltraDesktop::kBatteryLowLevels, std::size(UltraDesktop::kBatteryLowLevels),
                   settings.batteryLowPercent);
    }
    if (batteryCritical_) {
        fillLevels(*batteryCritical_, UltraDesktop::kBatteryCriticalLevels,
                   std::size(UltraDesktop::kBatteryCriticalLevels), settings.batteryCriticalPercent);
    }
    // "Never", then the times offered and the one the settings hold.
    const auto fillMinutes = [](UltraCanvasDropdown& list, const int* offered, size_t count, int current) {
        std::vector<int> times(offered, offered + count);
        if (current > 0 && std::find(times.begin(), times.end(), current) == times.end()) times.push_back(current);
        std::sort(times.begin(), times.end());
        list.ClearItems();
        list.AddItem(Tr("Never"), "0");
        int index = 0;
        for (size_t i = 0; i < times.size(); ++i) {
            list.AddItem(TrF("{0} min", times[i]), std::to_string(times[i]));
            if (times[i] == current) index = static_cast<int>(i) + 1;
        }
        list.SetSelectedIndex(index, false);
    };
    if (idleDim_) {
        fillMinutes(*idleDim_, UltraDesktop::kIdleDimMinutes, std::size(UltraDesktop::kIdleDimMinutes),
                    settings.idleDimMinutes);
    }
    if (idleSuspendBattery_) {
        fillMinutes(*idleSuspendBattery_, UltraDesktop::kIdleSuspendMinutes,
                    std::size(UltraDesktop::kIdleSuspendMinutes), settings.idleSuspendBatteryMinutes);
    }
    if (idleSuspendMains_) {
        fillMinutes(*idleSuspendMains_, UltraDesktop::kIdleSuspendMinutes,
                    std::size(UltraDesktop::kIdleSuspendMinutes), settings.idleSuspendMainsMinutes);
    }
    if (wallpaper_) wallpaper_->SetText(settings.wallpaper);
    if (liveEarth_) {
        int index = 0;
        const auto& views = UltraDesktop::EarthViews();
        for (size_t i = 0; i < views.size(); ++i) {
            if (views[i].id == settings.liveEarth) index = static_cast<int>(i) + 1;
        }
        liveEarth_->SetSelectedIndex(index, false);
    }
    if (liveEarthEvery_) {
        // With the file's own interval when it is none of those offered.
        std::vector<int> times(std::begin(UltraDesktop::kLiveEarthMinutes), std::end(UltraDesktop::kLiveEarthMinutes));
        const auto known = std::find(times.begin(), times.end(), settings.liveEarthMinutes);
        if (known == times.end()) times.push_back(settings.liveEarthMinutes);
        std::sort(times.begin(), times.end());
        liveEarthEvery_->ClearItems();
        for (const int minutes : times) {
            liveEarthEvery_->AddItem(UltraDesktop::LiveEarthEveryWords(minutes), std::to_string(minutes));
        }
        const auto at = std::find(times.begin(), times.end(), settings.liveEarthMinutes);
        liveEarthEvery_->SetSelectedIndex(static_cast<int>(at - times.begin()), false);
    }
    if (liveEarthSize_) liveEarthSize_->SetSelectedIndex(settings.liveEarthHighResolution ? 0 : 1, false);
    ShowLiveEarthUse(settings);
    if (ramDisc_) ramDisc_->SetText(settings.ramDiscPath);
    if (filer_) filer_->SetText(settings.filerProgram);
    if (desktops_) desktops_->SetSelectedIndex(std::clamp(settings.virtualDesktops, 1, 9) - 1, false);
    if (toolApps_) toolApps_->SetSelectedIndex(settings.toolAppsOnTaskbar ? 1 : 0, false);
    if (toolOrder_) toolOrder_->SetSelectedIndex(settings.toolOrder == "fixed" ? 1 : 0, false);
    if (boardDisplay_) {
        const std::string& display = settings.categoryBoard.display;
        boardDisplay_->SetSelectedIndex(display == "text" ? 0 : display == "row" ? 2 : 1, false);
    }
    if (boardPreview_) {
        const std::string& preview = settings.categoryBoard.hoverPreview;
        boardPreview_->SetSelectedIndex(preview == "small" ? 0 : preview == "large" ? 2 : 1, false);
    }
    for (auto& [program, box] : startup_) box->SetChecked(settings.StartsWithDesktop(program));
    if (systemDesktop_) {
        const DesktopReplacement mode = UltraCanvasDesktopShell::GetSystemDesktopReplacement();
        systemDesktop_->SetSelectedIndex(mode == DesktopReplacement::Instead ? 2
                                         : mode == DesktopReplacement::Beside ? 1 : 0,
                                         false);
    }
    refreshing_ = false;
    if (desktopStatus_) {
        desktopStatus_->SetText(read ? TrF("Settings file: {0}", path)
                                     : TrF("The settings file could not be read: {0}", error));
    }
}

void UOSSettingsWindow::SaveDesktopPage() {
    if (refreshing_) return;
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    if (path.empty()) return;
    // Read, change, write: the sticky notes in the same file are the
    // desktop's, and whatever it wrote last is kept.
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(path, &error);
    // The screens' bars are written on their own (ChangeScreenBars).
    std::string appearanceError;   // Appearance.conf refused, said after the desktop's file
    if (theme_) {
        // Appearance.conf, not the desktop's file: every application's look.
        AppearanceSettings appearance = AppearanceSettings::Load();
        const int index = theme_->GetSelectedIndex();
        const std::string look = index == 0 ? "dark" : index == 1 ? "light" : "system";
        if (appearance.look != look) {
            appearance.look = look;
            if (!appearance.Save(&appearanceError) && appearanceError.empty())
                appearanceError = "?";
        }
    }
    if (dropFiles_) settings.dropFilesOn = dropFiles_->GetSelectedIndex() == 1 ? "desktop" : "board";
    if (battery_) settings.batteryPercent = battery_->GetSelectedIndex() != 1;
    // The item's value is its level, "0" for off.
    const auto level = [](const UltraCanvasDropdown& list, int otherwise) {
        const DropdownItem* item = list.GetSelectedItem();
        return item && !item->value.empty() ? std::atoi(item->value.c_str()) : otherwise;
    };
    if (batteryLow_) settings.batteryLowPercent = level(*batteryLow_, settings.batteryLowPercent);
    if (batteryCritical_) settings.batteryCriticalPercent = level(*batteryCritical_, settings.batteryCriticalPercent);
    UltraDesktop::SanitizeBatteryLevels(settings.batteryLowPercent, settings.batteryCriticalPercent);
    // The item's value is its time in minutes, "0" for never.
    if (idleDim_) settings.idleDimMinutes = level(*idleDim_, settings.idleDimMinutes);
    if (idleSuspendBattery_) {
        settings.idleSuspendBatteryMinutes = level(*idleSuspendBattery_, settings.idleSuspendBatteryMinutes);
    }
    if (idleSuspendMains_) {
        settings.idleSuspendMainsMinutes = level(*idleSuspendMains_, settings.idleSuspendMainsMinutes);
    }
    UltraDesktop::SanitizeIdleMinutes(settings.idleDimMinutes, settings.idleSuspendBatteryMinutes,
                                      settings.idleSuspendMainsMinutes);
    if (wallpaper_) settings.wallpaper = wallpaper_->GetText();
    if (wallpaperFit_ && !wallpaperFit_->IsDisabled()) {
        const int index = wallpaperFit_->GetSelectedIndex();
        settings.wallpaperFit = index == 1 ? "whole" : index == 2 ? "stretch" : "fill";
    }
    if (liveEarth_) {
        const DropdownItem* item = liveEarth_->GetSelectedItem();
        settings.liveEarth = item ? item->value : std::string();
    }
    if (liveEarthEvery_) settings.liveEarthMinutes = level(*liveEarthEvery_, settings.liveEarthMinutes);
    if (liveEarthSize_) settings.liveEarthHighResolution = liveEarthSize_->GetSelectedIndex() != 1;
    ShowLiveEarthUse(settings);
    if (ramDisc_) settings.ramDiscPath = ramDisc_->GetText();   // "" = no RAM disc button
    if (filer_ && !filer_->GetText().empty()) settings.filerProgram = filer_->GetText();
    if (desktops_) settings.virtualDesktops = std::clamp(desktops_->GetSelectedIndex() + 1, 1, 9);
    if (toolApps_) settings.toolAppsOnTaskbar = toolApps_->GetSelectedIndex() == 1;
    if (toolOrder_) settings.toolOrder = toolOrder_->GetSelectedIndex() == 1 ? "fixed" : "use";
    if (boardDisplay_) {
        const int index = boardDisplay_->GetSelectedIndex();
        settings.categoryBoard.display = index == 0 ? "text" : index == 2 ? "row" : "thumbnail";
    }
    if (boardPreview_) {
        const int index = boardPreview_->GetSelectedIndex();
        settings.categoryBoard.hoverPreview = index == 0 ? "small" : index == 2 ? "large" : "medium";
    }
    for (const auto& [program, box] : startup_) settings.SetStartsWithDesktop(program, box->IsChecked());
    if (!settings.Save(path, &error)) {
        if (desktopStatus_) desktopStatus_->SetText(TrF("Not saved: {0}", error));
        return;
    }
    if (desktopStatus_) {
        // The desktop's file was saved; the look, which lives in
        // Appearance.conf, may not have been - said with the system's reason.
        desktopStatus_->SetText(appearanceError.empty()
                ? TrF("Saved to {0}", path)
                : TrF("Saved to {0}. The look could not be saved to {1}: {2}", path,
                      PathToUtf8(AppearanceSettings::FilePath()), appearanceError));
    }
}

void UOSSettingsWindow::SetSystemDesktop(DesktopReplacement how) {
    std::string error;
    std::string status;
    const std::string program = UltraCanvasDesktopShell::FindProgram("UltraDesktop");
    if (how == DesktopReplacement::Beside) {
        if (UltraCanvasDesktopShell::ReplaceSystemDesktop(program, {"--session"}, &error, how)) {
            status = "UltraDesktop is the desktop now and at every sign-in; Explorer's taskbar hides itself.";
            // Now, not only from the next sign-in - unless it is open already.
            bool running = false;
            for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
                if (w.appClass == "UltraDesktop") running = true;
            }
            if (!running && !UltraCanvasDesktopShell::LaunchProgram("UltraDesktop", {"--session"}, &error)) {
                status = TrF("UltraDesktop is the desktop from the next sign-in; it could not be started now: {0}", error);
            }
        }
    } else if (how == DesktopReplacement::Instead) {
        if (UltraCanvasDesktopShell::ReplaceSystemDesktop(program, {"--shell"}, &error, how)) {
            status = Tr("From the next sign-in UltraDesktop is the desktop and Explorer does not start. Sign out "
                        "and in again to switch now.");
        }
    } else if (UltraCanvasDesktopShell::RestoreSystemDesktop(&error)) {
        status = UltraCanvasDesktopShell::IsSystemDesktopRunning()
                     ? Tr("The Windows desktop is back. A desktop started at sign-in closes within a second.")
                     : Tr("The Windows desktop is back: UltraDesktop closes, and Explorer starts in its place.");
    }
    if (status.empty()) {
        status = TrF("Not changed: {0}", error);
        // The choice shows what is true, not what was asked for.
        refreshing_ = true;
        if (systemDesktop_) {
            const DesktopReplacement mode = UltraCanvasDesktopShell::GetSystemDesktopReplacement();
            systemDesktop_->SetSelectedIndex(mode == DesktopReplacement::Instead ? 2
                                             : mode == DesktopReplacement::Beside ? 1 : 0,
                                             false);
        }
        refreshing_ = false;
    }
    if (desktopStatus_) desktopStatus_->SetText(status);
}

void UOSSettingsWindow::ShowLiveEarthUse(const UltraDesktop::DesktopSettings& settings) {
    if (liveEarthEvery_) liveEarthEvery_->SetDisabled(settings.liveEarth.empty());
    if (liveEarthSize_) liveEarthSize_->SetDisabled(settings.liveEarth.empty());
    if (!wallpaperFit_) return;
    // A round Earth is always shown whole; the choice for the other pictures
    // stays in the settings and is back with them.
    const UltraDesktop::EarthView* earth = UltraDesktop::FindEarthView(settings.liveEarth);
    const std::string fit = earth ? UltraDesktop::EarthWallpaperFit(*earth, settings.wallpaperFit)
                                  : settings.wallpaperFit;
    wallpaperFit_->SetSelectedIndex(fit == "whole" ? 1 : fit == "stretch" ? 2 : 0, false);
    wallpaperFit_->SetDisabled(earth && earth->globe);
}

void UOSSettingsWindow::BrowseWallpaper() {
    FileDialogOptions options;
    options.title = Tr("Choose a wallpaper");
    options.parentWindow = window.get();
    options.AddFilter(Tr("Pictures"), std::vector<std::string>{"jpg", "jpeg", "png", "webp",
                                                           "avif", "heic", "bmp"});
    UltraCanvasFileLoader::OpenFileDialog(options, [this](DialogResult result,
                                                          const std::string& path) {
        if (result != DialogResult::OK || path.empty() || !wallpaper_) return;
        wallpaper_->SetText(path);
        if (liveEarth_) liveEarth_->SetSelectedIndex(0, false);   // else it would stay hidden behind it
        SaveDesktopPage();
    });
}

// ===== FILE DIALOGS > LAST USED FOLDER =====

void UOSSettingsWindow::BuildLastFolderPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-last-folder");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto title = MakeLabel("uos-lf-title", Tr("Last used folder"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-lf-caption",
            Tr("Where the file dialog of an application opens when the application "
            "does not ask for a folder itself - \"Attach file\" in UltraMail, for "
            "one."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    // ----- the switch -----
    auto modeRow = std::make_shared<UltraCanvasContainer>("uos-lf-mode-row");
    modeRow->layout.SetFlexRow().SetFlexGap(12)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    modeRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    modeRow->size.height = CSSLayout::Dimension::Px(32);
    modeRow->SetMargin(14, 0, 0, 0);
    modeRow->AddChild(MakeLabel("uos-lf-mode-label", Tr("Applications use:")));
    modeSwitch_ = MakeScopeSwitch("uos-lf-mode", 320, 28);
    modeSwitch_->SetSegmentText(kSegmentGlobal, Tr("One common folder"));
    modeSwitch_->SetSegmentText(kSegmentIndividual, Tr("Their own folders"));
    modeSwitch_->onSegmentSelected = [this](int index) {
        if (refreshing_) return;
        SetMode(index == kSegmentIndividual);
    };
    modeRow->AddChild(modeSwitch_);
    page->AddChild(modeRow);

    // ----- the table: header + scrolling rows -----
    tableNote_ = MakeText("uos-lf-table-note", "", kTextWidth, TextFontSize(), NoteTextColor());
    tableNote_->SetMargin(14, 0, 6, 0);
    page->AddChild(tableNote_);

    auto table = MakeTable("uos-lf-table",
                           {{"app", Tr("Application"), kAppColumnWidth},
                            {"folder", Tr("Opens in"), 0},
                            {"scope", Tr("Last used folder"), kScopeColumnWidth}},
                           tableRows_);
    page->AddChild(table);

    // ----- notes -----
    auto notes = MakeNotes("uos-lf-note", {
            Tr("One common folder: whichever application last used a file dialog, "
               "the next one opens there."),
            Tr("Their own folders: each application set to Individual keeps its own "
               "last folder, starting from the common one until it has used a folder "
               "of its own; one set to Global still shares the common folder. "
               "Changes are saved at once and apply the next time a file dialog opens.")});
    notes->SetMargin(14, 0, 0, 0);
    page->AddChild(notes);

    // The applications that use the framework's file dialog, listed before
    // any of them has opened one.
    for (const std::string& app : KnownFileDialogApplications()) AddAppRow(app);

    pages[kPageLastFolder] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::AddAppRow(const std::string& appName) {
    if (rows_.count(appName) || !tableRows_) return;
    const std::string id = "uos-lf-row-" + std::to_string(rows_.size());

    auto row = MakeTableRow(id);

    auto name = MakeLabel(id + "-app", appName);
    name->size.width = CSSLayout::Dimension::Px(kAppColumnWidth);
    row->AddChild(name);

    AppRow entry;
    entry.folder = MakeLabel(id + "-folder", "");
    entry.folder->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    entry.folder->size.width = CSSLayout::Dimension::Px(0);
    row->AddChild(entry.folder);

    entry.scope = MakeScopeSwitch(id + "-scope", kScopeColumnWidth, kScopeSwitchHeight);
    entry.scope->onSegmentSelected = [this, appName](int index) {
        if (refreshing_) return;
        SetAppScope(appName, index == kSegmentIndividual);
    };
    row->AddChild(entry.scope);

    rows_[appName] = entry;
    tableRows_->AddChild(row);
}

void UOSSettingsWindow::RefreshLastFolderPage() {
    const FileDialogSettings settings = FileDialogSettings::Load();
    // An application that used a file dialog but is not in the known list
    // (a newer one) gets its row too.
    for (const auto& [name, app] : settings.apps) AddAppRow(name);

    refreshing_ = true;
    const bool individual = settings.lastFolderMode == LastFolderScope::Individual;
    if (modeSwitch_)
        modeSwitch_->SetSelectedIndex(individual ? kSegmentIndividual : kSegmentGlobal);
    if (tableNote_) {
        tableNote_->SetText(individual
                ? Tr("Choose for each application whether it shares the common folder "
                     "(Global) or keeps its own (Individual):")
                : Tr("Every application shares the common folder. Choose \"Their own "
                     "folders\" above to set this per application."));
    }
    for (auto& [name, row] : rows_) {
        const std::string folder = settings.LastFolderFor(name);
        row.folder->SetText(folder.empty() ? "(not used yet)" : folder);
        row.folder->SetTextColor(folder.empty() ? MutedTextColor() : TextColor());
        row.folder->SetTooltip(folder);
        // Under one common folder the per-application choice does not apply:
        // both halves greyed out (the control draws "disabled" per segment).
        // Enabled before the selection is set - a disabled segment cannot be
        // selected.
        row.scope->SetSegmentEnabled(kSegmentGlobal, true);
        row.scope->SetSegmentEnabled(kSegmentIndividual, true);
        const LastFolderScope own = settings.apps.count(name)
                ? settings.apps.at(name).scope : LastFolderScope::Individual;
        row.scope->SetSelectedIndex(own == LastFolderScope::Individual
                                    ? kSegmentIndividual : kSegmentGlobal);
        row.scope->SetSegmentEnabled(kSegmentGlobal, individual);
        row.scope->SetSegmentEnabled(kSegmentIndividual, individual);
        row.scope->SetDisabled(!individual);
    }
    refreshing_ = false;
    if (window) window->RequestRedraw();
}

void UOSSettingsWindow::SetMode(bool individual) {
    FileDialogSettings::Update([individual](FileDialogSettings& s) {
        s.lastFolderMode = individual ? LastFolderScope::Individual : LastFolderScope::Global;
    });
    RefreshLastFolderPage();
}

void UOSSettingsWindow::SetAppScope(const std::string& appName, bool individual) {
    FileDialogSettings::Update([&appName, individual](FileDialogSettings& s) {
        s.apps[appName].scope = individual ? LastFolderScope::Individual
                                           : LastFolderScope::Global;
    });
    RefreshLastFolderPage();
}

// ===== APPEARANCE > EMOJI =====

void UOSSettingsWindow::BuildEmojiPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-emoji");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto title = MakeLabel("uos-em-title", Tr("Emoji"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-em-caption",
            Tr("How the applications draw emoji - in a mail's subject, a chat, a file "
            "name. ULTRA OS brings two emoji fonts of its own, so they show on "
            "every computer, whatever fonts it has."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto styleRow = std::make_shared<UltraCanvasContainer>("uos-em-style-row");
    styleRow->layout.SetFlexRow().SetFlexGap(12)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    styleRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    styleRow->size.height = CSSLayout::Dimension::Px(32);
    styleRow->SetMargin(14, 0, 0, 0);
    styleRow->AddChild(MakeLabel("uos-em-style-label", Tr("Emoji:")));
    emojiStyle_ = std::make_shared<UltraCanvasSegmentedControl>("uos-em-style", 0, 0, 380, 28);
    {
        SegmentedControlStyle style = emojiStyle_->GetStyle();
        style.fontSize = TextFontSize();
        style.paddingVertical = 2;
        style.paddingHorizontal = 8;
        emojiStyle_->SetStyle(style);
    }
    emojiStyle_->AddSegment(Tr("Colour"));            // kSegmentEmojiColour
    emojiStyle_->AddSegment(Tr("Black and white"));   // kSegmentEmojiMonochrome
    emojiStyle_->AddSegment(Tr("System"));            // kSegmentEmojiSystem
    emojiStyle_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    emojiStyle_->onSegmentSelected = [this](int index) {
        if (refreshing_) return;
        EmojiSettings settings;
        settings.style = index == kSegmentEmojiMonochrome ? EmojiStyle::Monochrome
                       : index == kSegmentEmojiSystem     ? EmojiStyle::System
                                                          : EmojiStyle::Colour;
        if (emojiStatus_) {
            emojiStatus_->SetText(settings.Save()
                    ? Tr("Saved. Applications started from now on draw emoji this way.")
                    : TrF("Could not write {0}.", PathToUtf8(EmojiSettings::FilePath())));
        }
    };
    styleRow->AddChild(emojiStyle_);
    page->AddChild(styleRow);

    // In the style this window started with: the setting takes effect when
    // an application starts, this one included.
    auto sample = MakeLabel("uos-em-sample",
            "\xF0\x9F\x91\xA4 \xF0\x9F\x98\x80 \xF0\x9F\x8E\x89 \xE2\x9D\xA4\xEF\xB8\x8F "
            "\xF0\x9F\x91\x8D \xF0\x9F\x93\xA7 \xF0\x9F\x8C\x8D",
            18.0f);
    sample->SetMargin(14, 0, 0, 0);
    page->AddChild(sample);

    emojiStatus_ = MakeLabel("uos-em-status", "", TextFontSize(), MutedTextColor());
    emojiStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(emojiStatus_);

    auto spacer = std::make_shared<UltraCanvasContainer>("uos-em-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    page->AddChild(spacer);

    auto notes = MakeNotes("uos-em-note", {
            Tr("Colour: Noto Color Emoji, the same pictures on every computer."),
            Tr("Black and white: Noto Emoji, drawn in the colour of the text around "
            "them - quieter, and the smaller font of the two."),
            Tr("System: the computer's own emoji font (Segoe UI Emoji on Windows); "
            "Noto Color Emoji fills in where it has none."),
            Tr("The sample above shows the setting this window started with. An "
            "application uses a change the next time it starts. On macOS the "
            "applications always draw Apple's own emoji.")});
    notes->SetMargin(14, 0, 0, 0);
    page->AddChild(notes);

    pages[kPageEmoji] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::RefreshEmojiPage() {
    if (!emojiStyle_) return;
    const EmojiStyle style = EmojiSettings::Load().style;
    refreshing_ = true;
    emojiStyle_->SetSelectedIndex(style == EmojiStyle::Monochrome ? kSegmentEmojiMonochrome
                                : style == EmojiStyle::System     ? kSegmentEmojiSystem
                                                                  : kSegmentEmojiColour);
    refreshing_ = false;
}

// ===== APPEARANCE > LOOK =====

namespace {
    // The accent choices beside "System": a name and its colour.
    struct AccentChoice { const char* name; const char* hex; };
    const AccentChoice kAccents[] = {
        {"Blue", "#0078d4"}, {"Orange", "#e95420"}, {"Green", "#2e7d32"}, {"Red", "#c62828"},
        {"Purple", "#6a1b9a"}, {"Teal", "#00796b"}, {"Pink", "#ad1457"}, {"Slate", "#546e7a"},
    };
    const double kFontSizes[] = {8, 9, 10, 11, 12, 13, 14, 16, 18, 20, 24};
    const int kScales[] = {100, 110, 125, 150, 175, 200};
    constexpr int kSegmentSystem = 0;
}

void UOSSettingsWindow::BuildLookPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-look");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    {
        // Its rows, preview and notes outgrow the window at a large font,
        // so it scrolls rather than cutting the notes off at the bottom.
        ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
        cs.autoShowScrollbars = true;
        cs.autoShowHorizontalScrollbar = false;
        page->SetContainerStyle(cs);
    }

    auto title = MakeLabel("uos-look-title", Tr("Look"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-look-caption",
            Tr("The look every application takes: light or dark, the accent colour, the "
               "font and its size, the text scale and high contrast. System follows the "
               "computer's own setting; a choice here overrules it for every application "
               "at once, and a running application follows within a moment."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    // Every row's caption in one column, as wide as the widest caption
    // (FitCaptionColumn, below): the controls all start at one x, in every
    // language, instead of each just after its own caption.
    std::vector<std::shared_ptr<UltraCanvasLabel>> captions;
    auto row = [&](const std::string& id, const std::string& label, int topMargin) {
        auto r = std::make_shared<UltraCanvasContainer>(id);
        r->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        r->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        r->size.height = CSSLayout::Dimension::Px(32);
        r->SetMargin(static_cast<float>(topMargin), 0, 0, 0);
        auto l = MakeLabel(id + "-label", label);
        captions.push_back(l);
        r->AddChild(l);
        page->AddChild(r);
        return r;
    };
    auto segmented = [&](const std::string& id, const std::vector<std::string>& segments, int width) {
        auto control = std::make_shared<UltraCanvasSegmentedControl>(id, 0, 0, static_cast<float>(width), 28);
        SegmentedControlStyle style = control->GetStyle();
        style.fontSize = TextFontSize();
        style.paddingVertical = 2;
        style.paddingHorizontal = 8;
        control->SetStyle(style);
        for (const std::string& segment : segments) control->AddSegment(segment);
        control->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        control->onSegmentSelected = [this](int) { if (!refreshing_) SaveLook(); };
        return control;
    };
    auto dropdown = [&](const std::string& id, int width) {
        auto d = std::make_shared<UltraCanvasDropdown>(id, 0, 0, static_cast<float>(width), 28);
        d->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        d->onSelectionChanged = [this](int, const DropdownItem&) { if (!refreshing_) SaveLook(); };
        return d;
    };

    look_ = segmented("uos-look-look", {Tr("System"), Tr("Light"), Tr("Dark")}, 300);
    row("uos-look-look-row", Tr("Look:"), 14)->AddChild(look_);

    auto accentRow = row("uos-look-accent-row", Tr("Accent:"), 10);
    accent_ = dropdown("uos-look-accent", 160);
    accent_->AddItem(DropdownItem(Tr("System")));
    for (const AccentChoice& choice : kAccents) accent_->AddItem(DropdownItem(Tr(choice.name)));
    accent_->AddItem(DropdownItem(Tr("Other...")));
    accentRow->AddChild(accent_);
    accentHex_ = std::make_shared<UltraCanvasTextInput>("uos-look-accent-hex", 0, 0, 110, 28);
    accentHex_->SetPlaceholder("#rrggbb");
    accentHex_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    accentHex_->onEnterPressed = [this](const std::string&) { if (!refreshing_) SaveLook(); return true; };
    accentHex_->onFocusLost = [this]() { if (!refreshing_) SaveLook(); };
    accentRow->AddChild(accentHex_);

    auto fontRow = row("uos-look-font-row", Tr("Font:"), 10);
    font_ = dropdown("uos-look-font", 260);
    font_->AddItem(DropdownItem(Tr("System")));
    fontFamilies_ = GetInstalledFontFamilies();
    std::sort(fontFamilies_.begin(), fontFamilies_.end());
    for (const std::string& family : fontFamilies_) {
        DropdownItem item(family);
        item.fontFamily = family;   // each family shown in itself
        font_->AddItem(item);
    }
    fontRow->AddChild(font_);
    fontSize_ = dropdown("uos-look-size", 110);
    fontSize_->AddItem(DropdownItem(Tr("System")));
    for (double size : kFontSizes) {
        char text[16];
        std::snprintf(text, sizeof(text), "%g pt", size);
        fontSize_->AddItem(DropdownItem(text));
    }
    fontRow->AddChild(fontSize_);

    auto scaleRow = row("uos-look-scale-row", Tr("Text scale:"), 10);
    scale_ = dropdown("uos-look-scale", 110);
    for (int percent : kScales) scale_->AddItem(DropdownItem(std::to_string(percent) + " %"));
    scaleRow->AddChild(scale_);

    contrast_ = segmented("uos-look-contrast", {Tr("System"), Tr("High"), Tr("Normal")}, 300);
    row("uos-look-contrast-row", Tr("Contrast:"), 10)->AddChild(contrast_);

    lightText_ = segmented("uos-look-lighttext", {Tr("Firm"), Tr("Plain")}, 200);
    row("uos-look-lighttext-row", Tr("Light text:"), 10)->AddChild(lightText_);
    FitCaptionColumn(captions);

    // The preview: a few elements styled from the theme the choices give,
    // on that theme's panel - the page shows the result by being it.
    lookPreview_ = std::make_shared<UltraCanvasContainer>("uos-look-preview");
    // The label on a line of its own, the controls in a row below it: on one
    // line a long translated label pushed the dropdown past the panel's edge.
    lookPreview_->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    lookPreview_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    lookPreview_->SetPadding(12, 12, 12, 12);
    lookPreview_->SetMargin(16, 0, 0, 0);
    previewLabel_ = std::make_shared<UltraCanvasLabel>("uos-look-preview-label", 0, 0, 160, 28, Tr("A label in the look"));
    previewLabel_->size.width = CSSLayout::Dimension::Auto();   // as wide as its text
    previewLabel_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    lookPreview_->AddChild(previewLabel_);
    auto previewControls = std::make_shared<UltraCanvasContainer>("uos-look-preview-controls");
    previewControls->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    previewControls->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    previewControls->size.height = CSSLayout::Dimension::Px(28);
    previewButton_ = std::make_shared<UltraCanvasButton>("uos-look-preview-button", 0, 0, 110, 28, Tr("Button"));
    previewInput_ = std::make_shared<UltraCanvasTextInput>("uos-look-preview-input", 0, 0, 160, 28);
    previewInput_->SetText(Tr("A field"));
    previewPick_ = std::make_shared<UltraCanvasDropdown>("uos-look-preview-pick", 0, 0, 140, 28);
    previewPick_->AddItem(DropdownItem(Tr("A choice")));
    previewPick_->SetSelectedIndex(0);
    for (const std::shared_ptr<UltraCanvasUIElement>& e :
         std::initializer_list<std::shared_ptr<UltraCanvasUIElement>>{previewButton_, previewInput_, previewPick_}) {
        e->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        previewControls->AddChild(e);
    }
    lookPreview_->AddChild(previewControls);
    page->AddChild(lookPreview_);

    lookStatus_ = MakeLabel("uos-look-status", "", TextFontSize(), MutedTextColor());
    lookStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(lookStatus_);

    auto spacer = std::make_shared<UltraCanvasContainer>("uos-look-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    page->AddChild(spacer);

    auto notes = MakeNotes("uos-look-note", {
            Tr("System follows the computer: Windows' and macOS' light or dark mode and accent, "
               "the desktop's theme and fonts on Linux. A choice here is for every UltraCanvas "
               "application and comes before the computer's."),
            Tr("The text scale multiplies the computer's own: 125 % makes every text a quarter larger."),
            Tr("Firm light text is drawn a little stronger on a dark ground, so it reads as "
               "clearly as dark text on a light one; Plain draws every text once."),
            Tr("Written to Appearance.conf in the UltraCanvas settings folder; a running "
               "application follows it within a moment, as it follows a change of the desktop."),
            Tr("ULTRACANVAS_HOST_APPEARANCE still overrules it for one run.")});
    notes->SetMargin(14, 0, 0, 0);
    page->AddChild(notes);

    pages[kPageLook] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::RefreshLookPage() {
    if (!look_) return;
    const AppearanceSettings s = AppearanceSettings::Load();
    refreshing_ = true;
    look_->SetSelectedIndex(s.look == "light" ? 1 : s.look == "dark" ? 2 : kSegmentSystem);
    int accentIndex = 0;
    if (s.accent != "system") {
        accentIndex = 1 + static_cast<int>(std::size(kAccents));   // Other...
        for (size_t i = 0; i < std::size(kAccents); ++i) {
            if (s.accent == kAccents[i].hex) accentIndex = static_cast<int>(i) + 1;
        }
    }
    accent_->SetSelectedIndex(accentIndex);
    accentHex_->SetText(s.accent == "system" ? std::string() : s.accent);
    int fontIndex = 0;
    for (size_t i = 0; i < fontFamilies_.size(); ++i) {
        if (fontFamilies_[i] == s.font) fontIndex = static_cast<int>(i) + 1;
    }
    font_->SetSelectedIndex(fontIndex);
    int sizeIndex = 0;
    for (size_t i = 0; i < std::size(kFontSizes); ++i) {
        if (s.fontSize > 0.0 && std::fabs(kFontSizes[i] - s.fontSize) < 0.01) sizeIndex = static_cast<int>(i) + 1;
    }
    fontSize_->SetSelectedIndex(sizeIndex);
    int scaleIndex = 0;
    for (size_t i = 0; i < std::size(kScales); ++i) {
        if (std::fabs(kScales[i] / 100.0 - s.scale) < 0.001) scaleIndex = static_cast<int>(i);
    }
    scale_->SetSelectedIndex(scaleIndex);
    contrast_->SetSelectedIndex(s.contrast == "high" ? 1 : s.contrast == "normal" ? 2 : kSegmentSystem);
    lightText_->SetSelectedIndex(s.lightText == "plain" ? 1 : 0);
    refreshing_ = false;
    RefreshLookPreview();
}

void UOSSettingsWindow::SaveLook() {
    if (!look_) return;
    AppearanceSettings s;
    const int look = look_->GetSelectedIndex();
    s.look = look == 1 ? "light" : look == 2 ? "dark" : "system";
    const int accent = accent_->GetSelectedIndex();
    if (accent >= 1 && accent <= static_cast<int>(std::size(kAccents))) {
        s.accent = kAccents[accent - 1].hex;
    } else if (accent > static_cast<int>(std::size(kAccents))) {
        Color color;
        s.accent = ColorFromHex(accentHex_->GetText(), color) ? HexOfColor(color) : "system";
    }
    const int font = font_->GetSelectedIndex();
    if (font >= 1 && font <= static_cast<int>(fontFamilies_.size())) s.font = fontFamilies_[static_cast<size_t>(font - 1)];
    const int size = fontSize_->GetSelectedIndex();
    if (size >= 1 && size <= static_cast<int>(std::size(kFontSizes))) s.fontSize = kFontSizes[size - 1];
    const int scale = scale_->GetSelectedIndex();
    if (scale >= 0 && scale < static_cast<int>(std::size(kScales))) s.scale = kScales[scale] / 100.0;
    const int contrast = contrast_->GetSelectedIndex();
    s.contrast = contrast == 1 ? "high" : contrast == 2 ? "normal" : "system";
    s.lightText = lightText_->GetSelectedIndex() == 1 ? "plain" : "firm";
    // The system's reason goes with the path: "could not be written" alone
    // left a report with nothing to go on (in use? access denied?).
    std::string why;
    const bool saved = s.Save(&why);
    if (lookStatus_) {
        lookStatus_->SetText(saved
                ? Tr("Saved. Every application follows it now.")
                : TrF("Could not write {0}: {1}", PathToUtf8(AppearanceSettings::FilePath()), why));
    }
    refreshing_ = true;
    accentHex_->SetText(s.accent == "system" ? std::string() : s.accent);
    refreshing_ = false;
    RefreshLookPreview();
}

void UOSSettingsWindow::RefreshLookPreview() {
    if (!lookPreview_) return;
    // The theme the choices give over what this computer says.
    auto* app = UltraCanvasApplication::GetInstance();
    HostAppearance host = app ? app->GetHostAppearance() : DefaultHostAppearance();
    AppearanceSettings::Load().ApplyTo(host);
    const UltraCanvasTheme theme = UltraCanvasTheme::FromHost(host);
    lookPreview_->SetBackgroundColor(theme.roles.panel);
    lookPreview_->SetBorders(1, theme.roles.line, 6);
    previewLabel_->SetStyle(LabelStyle::FromTheme(theme, previewLabel_->GetStyle()));
    previewButton_->SetStyle(ButtonStyle::FromTheme(theme, previewButton_->GetStyle(), ButtonVariant::Primary));
    previewInput_->SetStyle(TextInputStyle::FromTheme(theme, previewInput_->GetStyle()));
    previewPick_->SetStyle(DropdownStyle::FromTheme(theme, previewPick_->GetStyle()));
    lookPreview_->RequestRedraw();
}

// ===== NOTIFICATIONS > REGISTRATIONS =====

void UOSSettingsWindow::BuildNotificationsPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-registrations");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto title = MakeLabel("uos-nr-title", Tr("Notification registrations"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-nr-caption",
            Tr("What Windows keeps for each application whose notifications were shown: "
            "its name and icon, and the program a click on one of its notifications "
            "starts. The uninstaller removes it; a folder unpacked from the ZIP "
            "package has no uninstaller, so remove it here before deleting the folder."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    registrationNote_ = MakeText("uos-nr-table-note", "", kTextWidth, TextFontSize(), NoteTextColor());
    registrationNote_->SetMargin(14, 0, 6, 0);
    page->AddChild(registrationNote_);

    page->AddChild(MakeTable("uos-nr-table",
                             {{"app", Tr("Application"), kRegistrationAppColumnWidth},
                              {"activator", Tr("Click starts"), 0}},
                             registrationRows_));

    auto actions = std::make_shared<UltraCanvasContainer>("uos-nr-actions");
    actions->layout.SetFlexRow().SetFlexGap(12)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    actions->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    actions->size.height = CSSLayout::Dimension::Px(36);
    actions->SetMargin(10, 0, 0, 0);
    removeRegistrations_ = std::make_shared<UltraCanvasButton>("uos-nr-remove", 0, 0, 120, 28, Tr("Remove all"));
    removeRegistrations_->SetFontSize(TextFontSize());
    removeRegistrations_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    removeRegistrations_->SetOnClick([this]() { RemoveNotificationRegistrations(); });
    actions->AddChild(removeRegistrations_);
    registrationStatus_ = MakeLabel("uos-nr-status", "", TextFontSize(), MutedTextColor());
    actions->AddChild(registrationStatus_);
    page->AddChild(actions);

    auto notes = MakeNotes("uos-nr-note", {
            Tr("An application registers again the next time it starts or shows a "
               "notification, so removing does no harm to one you keep."),
            Tr("From a command prompt or a script: UOS-Settings "
               "--remove-notification-registrations - which the ZIP package's "
               "uc-remove-registrations.cmd runs.")});
    notes->SetMargin(14, 0, 0, 0);
    page->AddChild(notes);

    pages[kPageRegistrations] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::RefreshNotificationsPage() {
    if (!registrationRows_) return;
    const std::vector<NotificationRegistration> listed = ListNotificationRegistrations();
    registrationRows_->ClearChildren();
    for (size_t i = 0; i < listed.size(); ++i) {
        const std::string id = "uos-nr-row-" + std::to_string(i);
        auto row = MakeTableRow(id);
        auto app = MakeLabel(id + "-app", listed[i].appId);
        app->size.width = CSSLayout::Dimension::Px(kRegistrationAppColumnWidth);
        app->SetTooltip(listed[i].appId);
        row->AddChild(app);
        auto activator = MakeLabel(id + "-activator",
                listed[i].activatorClassId.empty() ? Tr("Nothing: a click reaches it only while the bus runs")
                                                   : Tr("The application itself"),
                TextFontSize(), listed[i].activatorClassId.empty() ? MutedTextColor() : TextColor());
        activator->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        activator->size.width = CSSLayout::Dimension::Px(0);
        activator->SetTooltip(listed[i].activatorClassId);
        row->AddChild(activator);
        registrationRows_->AddChild(row);
    }
#if defined(_WIN32) || defined(_WIN64)
    const bool windows = true;
#else
    const bool windows = false;
#endif
    if (registrationNote_) {
        registrationNote_->SetText(!windows ? Tr("Only Windows keeps notification registrations; there is nothing here to remove.")
                                   : listed.empty() ? Tr("Nothing is registered: no application has shown a notification yet, "
                                                         "or the registrations were removed.")
                                                    : Tr("Registered for this Windows account:"));
    }
    if (removeRegistrations_) removeRegistrations_->SetDisabled(listed.empty());
    if (pageArea) pageArea->InvalidateLayout();
}

void UOSSettingsWindow::RemoveNotificationRegistrations() {
    const size_t removed = UltraCanvas::RemoveNotificationRegistrations();
    RefreshNotificationsPage();
    if (registrationStatus_) {
        registrationStatus_->SetText(removed == 0 ? Tr("Nothing to remove.")
                                                  : TrN("Removed {n} registration.", "Removed {n} registrations.",
                                                        static_cast<long long>(removed)));
    }
}

// ===== LANGUAGE =====

void UOSSettingsWindow::BuildLanguagePage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-language");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto title = MakeLabel("uos-lang-title", Tr("Language"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-lang-caption",
            Tr("The language every application shows its menus, buttons and messages "
               "in. \"System\" follows the computer's own language setting; a language "
               "is offered here when a translation of the standard set ships for it."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto row = std::make_shared<UltraCanvasContainer>("uos-lang-row");
    row->layout.SetFlexRow().SetFlexGap(12)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->size.height = CSSLayout::Dimension::Px(32);
    row->SetMargin(14, 0, 0, 0);
    // The two captions in one column, so the two fields start at one x.
    auto languageCaption = MakeLabel("uos-lang-label", Tr("Language:"));
    row->AddChild(languageCaption);
    language_ = std::make_shared<UltraCanvasDropdown>("uos-lang-dropdown", 0, 0, 300, 28);
    language_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    language_->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (refreshing_ || index < 0 || index >= static_cast<int>(languageTags_.size())) return;
        LanguageSettings settings = LanguageSettings::Load(PathToUtf8(UltraCanvasSettingsFolder()));
        settings.language = languageTags_[static_cast<size_t>(index)];
        if (languageStatus_) {
            languageStatus_->SetText(settings.Save(PathToUtf8(UltraCanvasSettingsFolder()))
                    ? Tr("Saved. Applications started from now on use this language.")
                    : TrF("Could not write {0}.", LanguageSettings::FilePath(PathToUtf8(UltraCanvasSettingsFolder()))));
        }
    };
    row->AddChild(language_);
    page->AddChild(row);

    auto translatorRow = std::make_shared<UltraCanvasContainer>("uos-lang-translator-row");
    translatorRow->layout.SetFlexRow().SetFlexGap(12)
                         .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    translatorRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    translatorRow->size.height = CSSLayout::Dimension::Px(32);
    translatorRow->SetMargin(10, 0, 0, 0);
    auto translatorCaption = MakeLabel("uos-lang-translator-label", Tr("Translator:"));
    translatorRow->AddChild(translatorCaption);
    translator_ = std::make_shared<UltraCanvasTextInput>("uos-lang-translator", 0, 0, 300, 28);
    translator_->SetPlaceholder(Tr("Your name, for the catalogues you edit"));
    translator_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    translator_->onFocusLost = [this]() {
        if (refreshing_ || !translator_) return;
        LanguageSettings settings = LanguageSettings::Load(PathToUtf8(UltraCanvasSettingsFolder()));
        if (settings.translator == translator_->GetText()) return;
        settings.translator = translator_->GetText();
        if (languageStatus_) {
            languageStatus_->SetText(settings.Save(PathToUtf8(UltraCanvasSettingsFolder()))
                    ? Tr("Saved.")
                    : TrF("Could not write {0}.", LanguageSettings::FilePath(PathToUtf8(UltraCanvasSettingsFolder()))));
        }
    };
    translatorRow->AddChild(translator_);
    page->AddChild(translatorRow);

    // Numbers, dates and times: the operating system's regional settings, or
    // the chosen language's (Language.conf's formats=).
    auto formatsRow = std::make_shared<UltraCanvasContainer>("uos-lang-formats-row");
    formatsRow->layout.SetFlexRow().SetFlexGap(12)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    formatsRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    formatsRow->size.height = CSSLayout::Dimension::Px(32);
    formatsRow->SetMargin(10, 0, 0, 0);
    auto formatsCaption = MakeLabel("uos-lang-formats-label", Tr("Formats:"));
    formatsRow->AddChild(formatsCaption);
    formats_ = std::make_shared<UltraCanvasDropdown>("uos-lang-formats", 0, 0, 360, 28);
    formats_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    formats_->AddItem(Tr("The system's regional settings"), "system");
    formats_->AddItem(Tr("The language's"), "language");
    formats_->SetTooltip(Tr("How numbers, dates and times are written: 1,234.5 or 1.234,5, 11/28/2026 or 28.11.2026"));
    formats_->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (refreshing_ || index < 0) return;
        LanguageSettings settings = LanguageSettings::Load(PathToUtf8(UltraCanvasSettingsFolder()));
        settings.formats = index == 1 ? "language" : "system";
        if (languageStatus_) {
            languageStatus_->SetText(settings.Save(PathToUtf8(UltraCanvasSettingsFolder()))
                    ? Tr("Saved. Applications started from now on use these formats.")
                    : TrF("Could not write {0}.", LanguageSettings::FilePath(PathToUtf8(UltraCanvasSettingsFolder()))));
        }
        ShowFormatsExample();
    };
    formatsRow->AddChild(formats_);
    page->AddChild(formatsRow);
    // The example on a line of its own, under the field.
    auto exampleRow = std::make_shared<UltraCanvasContainer>("uos-lang-formats-example-row");
    exampleRow->layout.SetFlexRow().SetFlexGap(12)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    exampleRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    exampleRow->size.height = CSSLayout::Dimension::Px(20);
    auto exampleCaption = MakeLabel("uos-lang-formats-example-caption", "");
    exampleRow->AddChild(exampleCaption);
    formatsExample_ = MakeLabel("uos-lang-formats-example", "", TextFontSize(), MutedTextColor());
    formatsExample_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    exampleRow->AddChild(formatsExample_);
    page->AddChild(exampleRow);
    FitCaptionColumn({languageCaption, translatorCaption, formatsCaption, exampleCaption});

    // The translations themselves are edited in UOS-Localisation, a program
    // of its own (until 0.20 the Translations page here): started in the
    // language chosen above.
    auto translateRow = std::make_shared<UltraCanvasContainer>("uos-lang-translate-row");
    translateRow->layout.SetFlexRow().SetFlexGap(12)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    translateRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    translateRow->size.height = CSSLayout::Dimension::Px(36);
    translateRow->SetMargin(6, 0, 0, 0);
    auto translate = std::make_shared<UltraCanvasButton>("uos-lang-translate", 0, 0, 220, 28,
                                                         Tr("Translate applications..."));
    translate->SetFontSize(TextFontSize());
    translate->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    translate->SetTooltip(Tr("Opens UOS-Localisation, the translation editor"));
    translate->SetOnClick([this]() { OpenTranslationEditor(); });
    translateRow->AddChild(translate);
    page->AddChild(translateRow);

    languageStatus_ = MakeLabel("uos-lang-status", "", TextFontSize(), MutedTextColor());
    languageStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(languageStatus_);

    auto spacer = std::make_shared<UltraCanvasContainer>("uos-lang-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    page->AddChild(spacer);

    auto notes = MakeNotes("uos-lang-note", {
            Tr("The languages come from media/locale/ in the applications' resources "
               "and from locale/ in the UltraCanvas settings folder, where a translator "
               "puts a draft to see it in the real window."),
            Tr("An application uses a change the next time it starts. The command line "
               "(--lang) and the ULTRACANVAS_LANG variable override this setting for "
               "one start."),
            Tr("The translator's name goes into the catalogues UOS-Localisation, the "
               "translation editor, saves, so a draft says who reviewed it.")});
    notes->SetMargin(8, 0, 0, 0);
    page->AddChild(notes);

    pages[kPageLanguage] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::OpenTranslationEditor() {
    // The language chosen here, unless that is "System": then the editor's own choice.
    std::vector<std::string> arguments;
    const LanguageSettings settings = LanguageSettings::Load(PathToUtf8(UltraCanvasSettingsFolder()));
    if (!settings.language.empty() && settings.language != "system") arguments = {"--lang", settings.language};
    std::string error;
    if (UltraCanvasDesktopShell::LaunchProgram("UOS-Localisation", arguments, &error)) {
        if (languageStatus_) languageStatus_->SetText(Tr("UOS-Localisation is starting."));
        return;
    }
    if (languageStatus_) {
        languageStatus_->SetText(TrF("UOS-Localisation, the translation editor, could not be started: {0}", error));
    }
}

void UOSSettingsWindow::RefreshLanguagePage() {
    if (!language_) return;
    const std::string settingsFolder = PathToUtf8(UltraCanvasSettingsFolder());
    const LanguageSettings settings = LanguageSettings::Load(settingsFolder);
    refreshing_ = true;
    language_->ClearItems();
    languageTags_.clear();
    language_->AddItem(Tr("System"), "system");
    languageTags_.push_back("system");
    int selected = 0;
    for (const std::string& tag : UltraLocalisation::AvailableLanguages()) {
        const std::string name = UltraLocalisation::NativeName(tag);
        language_->AddItem(name == tag ? tag : name + "  (" + tag + ")", tag);
        languageTags_.push_back(tag);
        if (tag == settings.language) selected = static_cast<int>(languageTags_.size()) - 1;
    }
    language_->SetSelectedIndex(selected, false);
    if (translator_) translator_->SetText(settings.translator);
    if (formats_) formats_->SetSelectedIndex(settings.formats == "language" ? 1 : 0, false);
    refreshing_ = false;
    ShowFormatsExample();
}

// What the chosen formats make of a number, today's date and the time now.
void UOSSettingsWindow::ShowFormatsExample() {
    if (!formatsExample_) return;
    const LanguageSettings settings = LanguageSettings::Load(PathToUtf8(UltraCanvasSettingsFolder()));
    const std::string language = settings.language.empty() || settings.language == "system"
                                     ? UltraLocalisation::CurrentLanguage() : settings.language;
    std::optional<UltraLocalisation::LocaleFormats> formats;
    if (settings.formats != "language") formats = UltraLocalisation::SystemFormats();
    if (!formats) formats = UltraLocalisation::LanguageFormats(language);
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    formatsExample_->SetText(TrF("For example {0}, {1}, {2}",
            UltraLocalisation::FormatNumber(1234.5, 1, true, *formats),
            UltraLocalisation::FormatDatePattern(local, formats->shortDate, *formats),
            UltraLocalisation::FormatDatePattern(local, formats->shortTime, *formats)));
}

// ===== DEVICES > TRUSTED CERTIFICATES =====

void UOSSettingsWindow::BuildCertificatesPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-certificates");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto title = MakeLabel("uos-tc-title", Tr("Trusted certificates"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-tc-caption",
            Tr("Network scanners and printers that are reached over HTTPS with a "
            "certificate they signed themselves. Each was trusted the first time "
            "it was reached; from then on it is reached only while it presents "
            "the same key - shown here as the SHA-256 of its public key."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    certificateNote_ = MakeText("uos-tc-table-note", "", kTextWidth, TextFontSize(),
                                NoteTextColor());
    certificateNote_->SetMargin(14, 0, 6, 0);
    page->AddChild(certificateNote_);

    page->AddChild(MakeTable("uos-tc-table",
                             {{"device", Tr("Device"), kDeviceColumnWidth},
                              {"address", Tr("Address"), kAddressColumnWidth},
                              {"key", Tr("Key"), 0},
                              {"forget", "", kForgetColumnWidth}},
                             certificateRows_));

    certificateStatus_ = MakeLabel("uos-tc-status", "", TextFontSize(), MutedTextColor());
    certificateStatus_->SetMargin(10, 0, 0, 0);
    page->AddChild(certificateStatus_);

    auto notes = MakeNotes("uos-tc-note", {
            Tr("Forget a device only when you know it was reset or replaced and so "
               "presents a new certificate - the connection to it is refused until "
               "then. Its new key is trusted the next time it is reached, on the same "
               "terms as the first time: whatever answers at that address then."),
            Tr("A device with a certificate a certificate authority vouches for is "
               "never listed: it is checked the ordinary way.")});
    notes->SetMargin(14, 0, 0, 0);
    page->AddChild(notes);

    pages[kPageCertificates] = page;
    pageArea->AddChild(page);
}

void UOSSettingsWindow::AddCertificateRow(const std::string& address) {
    if (certificates_.count(address) || !certificateRows_) return;
    const std::string id = "uos-tc-row-" + std::to_string(certificates_.size());

    CertificateRow entry;
    entry.row = MakeTableRow(id);

    entry.name = MakeLabel(id + "-device", "");
    entry.name->size.width = CSSLayout::Dimension::Px(kDeviceColumnWidth);
    entry.row->AddChild(entry.name);

    auto where = MakeLabel(id + "-address", address);
    where->size.width = CSSLayout::Dimension::Px(kAddressColumnWidth);
    where->SetTooltip(address);
    entry.row->AddChild(where);

    entry.key = MakeLabel(id + "-key", "", TextFontSize(), MutedTextColor());
    entry.key->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    entry.key->size.width = CSSLayout::Dimension::Px(0);
    entry.row->AddChild(entry.key);

    auto forget = std::make_shared<UltraCanvasButton>(id + "-forget", 0, 0,
                                                      kForgetColumnWidth, 24, Tr("Forget"));
    forget->SetFontSize(TextFontSize());
    forget->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    forget->SetOnClick([this, address]() { ForgetCertificate(address); });
    entry.row->AddChild(forget);

    certificates_[address] = entry;
    certificateRows_->AddChild(entry.row);
}

void UOSSettingsWindow::RefreshCertificatesPage() {
    const std::vector<IODeviceTrustedCertificate> trusted = IODeviceTrustedCertificates();
    std::map<std::string, IODeviceTrustedCertificate> byAddress;
    for (const IODeviceTrustedCertificate& certificate : trusted) {
        byAddress[certificate.address] = certificate;
        AddCertificateRow(certificate.address);
    }
    // A forgotten device's row stays, hidden, so it can come back in place
    // when the device is trusted again.
    for (auto& [address, row] : certificates_) {
        auto found = byAddress.find(address);
        row.row->SetVisible(found != byAddress.end());
        if (found == byAddress.end()) continue;
        const IODeviceTrustedCertificate& certificate = found->second;
        // A key learned before the device's name was known, or for one only
        // ever named by its address, has none to show.
        row.name->SetText(certificate.name.empty() ? "(name not known)" : certificate.name);
        row.name->SetTextColor(certificate.name.empty() ? MutedTextColor() : TextColor());
        row.name->SetTooltip(certificate.name);
        // "sha256//" is the form the pin is stored in, not part of the key.
        std::string shown = certificate.pin;
        if (shown.rfind("sha256//", 0) == 0) shown.erase(0, 8);
        row.key->SetText(shown);
        row.key->SetTooltip(certificate.pin);
    }
    if (certificateNote_) {
        certificateNote_->SetText(trusted.empty()
                ? Tr("No device's certificate has been trusted yet. A scanner or printer "
                     "is listed here once it has been reached over HTTPS with a "
                     "certificate it signed itself.")
                : Tr("Forget a device to have its key learned again the next time it is "
                     "reached:"));
    }
    if (certificateStatus_) {
        const std::string file = PathToUtf8(IODeviceTrustedCertificatesFile());
        certificateStatus_->SetText(file.empty() ? Tr("There is no settings folder to keep keys in.")
                                                 : TrF("Kept in {0}", file));
    }
    if (window) window->RequestRedraw();
}

void UOSSettingsWindow::ForgetCertificate(const std::string& address) {
    // "Office Scanner (192.168.1.20:443)" when its name is known.
    std::string device = address;
    for (const IODeviceTrustedCertificate& certificate : IODeviceTrustedCertificates()) {
        if (certificate.address == address && !certificate.name.empty())
            device = certificate.name + " (" + address + ")";
    }
    const bool forgotten = IODeviceForgetCertificate(address);
    RefreshCertificatesPage();
    // After the refresh, which shows where the keys are kept: what was done
    // matters more just now.
    if (certificateStatus_) {
        certificateStatus_->SetText(forgotten
                ? "Forgot the key of " + device + "; it is learned again the next "
                  "time the device is reached."
                : "Could not forget the key of " + device + " - " +
                  PathToUtf8(IODeviceTrustedCertificatesFile()) + " could not be written.");
    }
}

} // namespace UOSSettings

// Apps/UOSSettings/ui/UOSSettingsWindow.cpp
// The UOS-Settings window: page tree | page, Close at the foot - the layout
// of UltraFiler's settings window. See UOSSettingsWindow.h.
// Version: 0.44.0 - Desktop > Dock: when it is seen, its icons' size, how far they grow under the pointer,
//                  the names over them
// Version: 0.43.0 - Appearance > Wallpaper: any file FileLoader makes a picture of - every bitmap type,
//                  layered images, drawings, 3D models - in the dialog and the preview
// Version: 0.42.0 - Look > Shape: the scrollbars' width, when they show, the corners; a list in the preview;
//                  lines of Appearance.conf this version does not know are kept
// Version: 0.41.0 - Desktop > Keyboard shortcuts: the desktop's key combinations, each taken by pressing it
// Version: 0.40.1 - the logo over the page tree with its lettering, the version for the look in force;
//                  no frame around the tree
// Version: 0.40.0 - eight sections by subject, each with its icon, in place of ten: Appearance, Desktop, Apps,
//                  Files, Power, Language, Notifications, Network; one subject to a page - the long
//                  Desktop page is seven now - and the old page ids still open theirs (PageFor). What
//                  can be shown is chosen by its picture (UOSSettingsPictureChoice); the settings
//                  stand in cards. A choice writes itself alone (ChangeDesktop)
// Version: 0.39.0 - Desktop: with a single screen its picture, name and size, too; the pictures and the names
//                   are the framework's (UltraCanvasScreenPicture)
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
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS

#include "UOSSettingsWindow.h"

#include "UOSSettingsPictureChoice.h"
#include "UOSSettingsPictures.h"

#include "UltraCanvasCheckbox.h"
#include "UltraDesktopSettings.h"   // Apps/UltraDesktop: the desktop's settings file
#include "UltraDesktopBatteryWatch.h"   // the battery warnings' levels
#include "UltraDesktopIdleWatch.h"      // the times offered for dimming and suspending
#include "UltraCanvasSystemPower.h"     // whether something else dims and suspends here
#include "UltraDesktopWidgetFeeds.h"   // the place search, WeatherPlace

#include "UltraCanvasButton.h"
#include "UltraCanvasColorSwatchBar.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasEmojiSettings.h"
#include "UltraCanvasAppearanceSettings.h"
#include "UltraCanvasApplication.h"   // GetInstalledFontFamilies, the host appearance
#include "UltraCanvasTheme.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasFileDialogSettings.h"
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasUtils.h"   // NormalizePath
#include "UltraCanvasConfig.h"  // GetResourcesDir
#include "UltraLocalisation/UltraLocalisation.h"
#include "IODeviceManager/UltraCanvasIODeviceTlsTrust.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"   // PathToUtf8
#include "UltraCanvasProxySettingsDialog.h"   // the shared Proxy page
#include "UltraCanvasScreenPicture.h"   // a screen as a monitor, a laptop, a tablet
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasShortcutInput.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasWindow.h"

#include <ctime>
#include <optional>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <cstdlib>
#include <cstring>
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
    // As wide as the longest name of a page in any language needs, a scroll
    // bar beside it ("Vertrauenswürdige Zertifikate", "Caixas de diálogo de ficheiros").
    constexpr int kSidebarWidth = 264;
    constexpr int kSidebarRow = 28;
    constexpr int kSidebarIndent = 26;   // a page's name under its section's, past the icon
    // The ULTRA OS logo over the page tree, with its lettering under the
    // emblem as the desktop's taskbar shows it: ultraos-logo-text-*.png,
    // 384 x 234.
    constexpr int kLogoWidth = 132;
    constexpr int kLogoHeight = 132 * 234 / 384;
    // The version drawn for the ground it stands on: the lettering is black
    // in the one for a light look, white in the one for a dark look.
    std::string LogoFile() {
        return GetResourcesDir() + (UltraCanvasTheme::Current().dark ? "media/icons/desktop/ultraos-logo-text-dark.png"
                                                                     : "media/icons/desktop/ultraos-logo-text-light.png");
    }
    using SettingsPageKit::kPagePadding;
    constexpr int kWindowWidth  = 978;
    constexpr int kWindowHeight = 660;
    constexpr int kTextWidth   = 630;
    constexpr int kNoteWidth   = 610;
    // A card of settings: what is wrapped in it, the space over its heading
    // and between two of them side by side, and the fields of its rows.
    constexpr int kCardWidth   = 604;
    constexpr int kGroupGap    = 16;
    constexpr int kColumnGap   = 14;
    constexpr int kFieldWidth  = 260;
    constexpr int kNumberWidth = 120;
    constexpr int kShortcutWidth = 210;   // "Super+Ctrl+Alt+Shift+Backspace" is the longest there is
    // The pictures: three to a card, and a bar's five places.
    constexpr int kThirdTile   = 192;
    constexpr int kPlaceTile   = 112;
    constexpr int kPlacePicture = 62;
    constexpr int kPreviewWidth  = 304;   // the wallpaper on a 16:9 screen
    constexpr int kPreviewHeight = 171;

    // Table geometry: the application column and the switch column are
    // fixed, the folder column takes the rest.
    constexpr int kAppColumnWidth    = 170;
    constexpr int kScopeColumnWidth  = 220;
    constexpr int kRowHeight         = 34;
    constexpr int kScopeSwitchHeight = 24;
    // Room at the right of every row for the rows' vertical scrollbar, which
    // is drawn over them; the header keeps the same so the columns line up.
    constexpr int kScrollbarRoom = 22;

    constexpr const char* kSectionAppearance = "appearance";
    constexpr const char* kPageLook          = "appearance/look";
    constexpr const char* kPageWallpaper     = "appearance/wallpaper";
    constexpr const char* kPageEmoji         = "appearance/emoji";
    constexpr const char* kSectionDesktop    = "desktop";
    constexpr const char* kPageScreens       = "desktop/screens";
    constexpr const char* kPageTaskbar       = "desktop/taskbar";
    constexpr const char* kPageDock          = "desktop/dock";
    constexpr const char* kPageToolbar       = "desktop/toolbar";
    constexpr const char* kPageWidgets       = "desktop/widgets";
    constexpr const char* kPageBoard         = "desktop/sticker-board";
    constexpr const char* kPageShortcuts     = "desktop/shortcuts";
    constexpr const char* kSectionApps       = "apps";
    constexpr const char* kPageAppsWindow    = "apps/window";
    constexpr const char* kPageStartup       = "apps/startup";
    constexpr const char* kSectionFiles      = "files";
    constexpr const char* kPageFiler         = "files/file-manager";
    constexpr const char* kPageLastFolder    = "files/file-dialogs";
    constexpr const char* kPagePower         = "power";
    constexpr const char* kPageLanguage      = "language";
    constexpr const char* kPageRegistrations = "notifications";
    constexpr const char* kSectionNetwork    = "network";
    constexpr const char* kPageProxy         = "network/proxy";
    constexpr const char* kPageCertificates  = "network/certificates";

    // The pages' ids until 0.39, which a desktop of an earlier version, a
    // script or a shortcut still asks for; and a section's own id, for its
    // first page.
    struct PageAlias { const char* id; const char* page; };
    constexpr PageAlias kPageAliases[] = {
        {"desktop", kPageScreens},
        {"desktop/info-bar", kPageToolbar},
        {"handling", kPageTaskbar},
        {"handling/taskbar", kPageTaskbar},
        {"launcher", kPageAppsWindow},
        {"launcher/display", kPageAppsWindow},
        {"file-dialogs", kPageLastFolder},
        {"file-dialogs/last-folder", kPageLastFolder},
        {"notifications/registrations", kPageRegistrations},
        {"devices", kPageCertificates},
        {"devices/certificates", kPageCertificates},
        {"appearance", kPageLook},
        {"apps", kPageAppsWindow},
        {"files", kPageFiler},
        {"network", kPageProxy},
    };
    std::string PageFor(const std::string& id) {
        for (const PageAlias& alias : kPageAliases) {
            if (id == alias.id) return alias.page;
        }
        return id;
    }

    // Notification registrations table: the application column is fixed, the
    // click handler takes the rest.
    constexpr int kRegistrationAppColumnWidth = 230;

    // Trusted certificates table: the name, address and button columns are
    // fixed, the key takes the rest.
    constexpr int kDeviceColumnWidth  = 150;
    constexpr int kAddressColumnWidth = 170;
    constexpr int kForgetColumnWidth  = 90;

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
    constexpr int kOnlyScreenHeight = 96;   // a single screen's, beside its name
    // The taskbar's and the toolbar's value beside the edges' names.
    constexpr const char* kBarNotShown = "off";
    // The default wallpaper among the pictures; the settings have "" for it.
    constexpr const char* kDefaultWallpaper = "default";

    // The places a bar can have, each drawn, and none.
    std::vector<PictureOption> BarPlaces(const std::vector<UltraDesktop::TaskbarEdge>& edges) {
        using Edge = UltraDesktop::TaskbarEdge;
        std::vector<PictureOption> places;
        for (const Edge edge : edges) {
            const std::string name = edge == Edge::Left ? Tr("Left") : edge == Edge::Right ? Tr("Right")
                                   : edge == Edge::Top  ? Tr("Top")  : Tr("Bottom");
            places.push_back({UltraDesktop::TaskbarEdgeName(edge), name, [edge] { return Pictures::BarAt(edge, true); }, ""});
        }
        places.push_back({kBarNotShown, Tr("Not shown"), [] { return Pictures::BarAt(Edge::Left, false); }, ""});
        return places;
    }

    // A picture that is a choice (a screen): the chosen one in a
    // frame of the accent colour, which the pressed look alone hardly shows
    // around a picture. Again after every theme change.
    void ShowChosen(UltraCanvasUIElement& element) {
        auto& button = static_cast<UltraCanvasButton&>(element);
        const auto& roles = UltraCanvasTheme::Current().roles;
        button.SetBorder(kChosenBorder, button.IsPressed() ? roles.accent : roles.line);
    }

    // What a screen shows in its picture: the bars the desktop has there on a
    // wallpaper, its number (0: none) and what it is called. Schematic, as the
    // layouts' pictures: the bars are a little thicker than to scale, dark in
    // either look, as they are on those.
    std::string ScreenWithBars(const Size2Di& screen, const UltraDesktop::ScreenBars& bars, int number,
                               const std::string& name) {
        using Edge = UltraDesktop::TaskbarEdge;
        const int width = screen.width;
        const int height = screen.height;
        const int thick = std::clamp(height / 13, 4, 10);
        std::string svg = ScreenPicture::Wallpaper(screen);
        const auto box = [&svg](int x, int y, int w, int h, const char* fill, int round) {
            svg += "<rect x=\"" + std::to_string(x) + "\" y=\"" + std::to_string(y) + "\" width=\"" + std::to_string(w) +
                   "\" height=\"" + std::to_string(h) + "\" rx=\"" + std::to_string(round) + "\" fill=\"" + fill + "\"/>";
        };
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
        if (number == 0) return svg;
        return svg + ScreenPicture::Caption(Rect2Di(left, top, right - left, bottom - top), std::to_string(number), name);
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

    // ----- A page of cards -----
    // The one look of the pages that hold choices: the title, what the page is
    // for, groups of settings in cards - each under its heading, with the
    // choices as pictures or, name left and field right, in rows - and the
    // notes at the foot. It scrolls when it is longer than the window.
    std::shared_ptr<UltraCanvasContainer> MakeScrollPage(const std::string& id, const std::string& titleText,
                                                         const std::string& captionText) {
        auto page = std::make_shared<UltraCanvasContainer>(id);
        page->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
        const auto scrolls = [](UltraCanvasUIElement& e) {
            ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
            cs.autoShowScrollbars = true;
            cs.autoShowHorizontalScrollbar = false;
            static_cast<UltraCanvasContainer&>(e).SetContainerStyle(cs);
        };
        scrolls(*page);
        SettingsPageKit::FollowKitLook(page, scrolls);
        auto title = MakeLabel(id + "-title", titleText, TitleFontSize());
        title->SetFontWeight(FontWeight::Bold);
        page->AddChild(title);
        auto caption = MakeText(id + "-caption", captionText);
        caption->SetMargin(6, 0, 0, 0);
        page->AddChild(caption);
        return page;
    }

    // Several things of a page that are shown and hidden together.
    std::shared_ptr<UltraCanvasContainer> MakePart(const std::string& id) {
        auto part = std::make_shared<UltraCanvasContainer>(id);
        part->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        part->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return part;
    }

    // A group of settings: its heading, unless that is empty, and the card
    // that holds it.
    std::shared_ptr<UltraCanvasContainer> AddGroup(UltraCanvasContainer& parent, const std::string& id,
                                                   const std::string& heading) {
        auto card = SettingsPageKit::MakeCard(id);
        if (heading.empty()) {
            card->SetMargin(kGroupGap, 0, 0, 0);
        } else {
            auto label = MakeLabel(id + "-heading", heading);
            label->SetFontWeight(FontWeight::Bold);
            label->SetMargin(kGroupGap, 0, 0, 0);
            parent.AddChild(label);
            card->SetMargin(6, 0, 0, 0);
        }
        parent.AddChild(card);
        return card;
    }

    // Two groups side by side, each as wide as the other.
    std::shared_ptr<UltraCanvasContainer> AddColumns(UltraCanvasContainer& page, const std::string& id) {
        auto row = std::make_shared<UltraCanvasContainer>(id);
        row->layout.SetFlexRow().SetFlexGap(kColumnGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        page.AddChild(row);
        return row;
    }
    std::shared_ptr<UltraCanvasContainer> AddColumnGroup(UltraCanvasContainer& columns, const std::string& id,
                                                         const std::string& heading) {
        auto column = MakePart(id + "-column");
        column->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        column->size.width = CSSLayout::Dimension::Px(0);
        auto card = AddGroup(*column, id, heading);
        card->layoutItem.SetFlexGrow(1);   // two cards beside each other end at one height
        columns.AddChild(column);
        return card;
    }

    // "caption                    [field] [extra]" in a card. `width` 0: the
    // field as wide as it is.
    void AddRow(UltraCanvasContainer& card, const std::string& id, const std::string& caption,
                const std::shared_ptr<UltraCanvasUIElement>& field, int width = kFieldWidth,
                const std::shared_ptr<UltraCanvasUIElement>& extra = nullptr) {
        auto row = std::make_shared<UltraCanvasContainer>(id);
        row->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.height = CSSLayout::Dimension::Px(30);
        auto label = MakeLabel(id + "-label", caption);
        label->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        label->size.width = CSSLayout::Dimension::Px(0);
        row->AddChild(label);
        if (width > 0) field->size.width = CSSLayout::Dimension::Px(static_cast<float>(width));
        for (const auto& element : {field, extra}) {
            if (!element) continue;
            element->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            row->AddChild(element);
        }
        card.AddChild(row);
    }

    // A picture before a checkbox: `line`, a one-colour icon, drawn in the
    // colour of the text.
    std::shared_ptr<UltraCanvasContainer> MakeIconRow(const std::string& id, const std::string& file, bool line,
                                                      const std::shared_ptr<UltraCanvasUIElement>& box,
                                                      const std::string& use = "") {
        auto row = std::make_shared<UltraCanvasContainer>(id);
        row->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        const float side = line ? 18.0f : 28.0f;
        auto icon = std::make_shared<UltraCanvasImageElement>(id + "-icon", 0.0f, 0.0f, side, side);
        icon->SetFitMode(ImageFitMode::Contain);
        icon->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        if (line) {
            const auto inked = [](UltraCanvasUIElement& e) { static_cast<UltraCanvasImageElement&>(e).SetMaskColor(TextColor()); };
            inked(*icon);
            SettingsPageKit::FollowKitLook(icon, inked);
        }
        icon->LoadFromFile(file);
        row->AddChild(icon);
        box->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        if (use.empty()) {
            row->AddChild(box);
            return row;
        }
        // What the box is for, under its name.
        auto lines = MakePart(id + "-lines");
        lines->AddChild(box);
        auto text = MakeText(id + "-use", use, kCardWidth - 70, NoteFontSize(), NoteTextColor());
        text->SetMargin(0, 0, 0, 24);
        lines->AddChild(text);
        row->AddChild(lines);
        return row;
    }

    // "UltraMail - new mail is fetched ...": what follows the name.
    std::string UseOf(const UltraDesktop::StartupProgram& program) {
        std::string text = UltraDesktop::StartupProgramLabel(program);
        const std::string name = UltraDesktop::StartupProgramName(program);
        if (text.compare(0, name.size(), name) != 0) return text;
        text.erase(0, name.size());
        // Past the dash - each language has its own.
        for (bool more = true; more;) {
            more = false;
            for (const char* mark : {" ", "-", "\xE2\x80\x93", "\xE2\x80\x94"}) {
                if (text.rfind(mark, 0) != 0) continue;
                text.erase(0, std::strlen(mark));
                more = true;
            }
        }
        return text;
    }

    // The notes at the foot of a page of cards, clear of the last card.
    void AddNotes(const std::shared_ptr<UltraCanvasContainer>& page, const std::string& id,
                  const std::vector<std::string>& texts) {
        auto spacer = std::make_shared<UltraCanvasContainer>(id + "-spacer");
        spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(0);
        spacer->size.height = CSSLayout::Dimension::Px(20);
        page->AddChild(spacer);
        page->AddChild(MakeNotes(id, texts));
    }
    std::string SettingsFileNote() { return TrF("Settings file: {0}", UltraDesktop::DesktopSettings::DefaultPath()); }
    std::string SavedAtOnceNote() {
        return Tr("Changes are saved at once - a text field when you leave it or press "
                  "Return - and a running desktop takes them over within a second.");
    }
} // namespace

UOSSettingsWindow::UOSSettingsWindow(std::string version) : version_(std::move(version)) {}

UOSSettingsWindow::~UOSSettingsWindow() {
    HoldDesktopShortcuts(false);   // closed while a field was listening
}

bool UOSSettingsWindow::Create() {
    // The ULTRA OS logo over the page tree, the other version of it when the
    // look changes between light and dark.
    auto logo = std::make_shared<UltraCanvasImageElement>("uos-logo", 0, 0, kLogoWidth, kLogoHeight);
    logo->SetFitMode(ImageFitMode::Contain);
    logo->LoadFromFile(LogoFile());
    SettingsPageKit::FollowKitLook(logo, [](UltraCanvasUIElement& e) {
        static_cast<UltraCanvasImageElement&>(e).LoadFromFile(LogoFile());
    });
    logo->SetElementSize(Size2Df(static_cast<float>(kLogoWidth), static_cast<float>(kLogoHeight)));
    logo->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    logo->SetMargin(14, 0, 10, 0);
    logo->SetTooltip(Tr("ULTRA OS"));

    SettingsPageKit::SettingsWindowOptions options;
    options.width = kWindowWidth;
    options.height = kWindowHeight;
    options.treeWidth = kSidebarWidth;
    options.sidebarHeader = logo;
    options.dialog = false;              // the settings are the application: its main window
    options.closeLabel = Tr("Close");
    // Every app shows its version in its main window title (AGENTS.md).
    if (!UltraCanvasSettingsWindow::Create(nullptr, "UOS-Settings " + version_, options)) return false;
    // No frame around the page tree: with the logo above it, it is one sidebar.
    tree->SetBorders(0);

    // By subject, the most often changed first, as the settings of other
    // systems are. A section with its icon; a page under it by name.
    tree->SetRowHeight(kSidebarRow);
    tree->SetIndentSize(kSidebarIndent);
    tree->SetExpanderStyle(TreeExpanderStyle::Chevron);
    AddSection(kSectionAppearance, Tr("Appearance"), "settings/appearance.svg");
    AddTreeNode(kSectionAppearance, kPageLook, Tr("Look"));
    AddTreeNode(kSectionAppearance, kPageWallpaper, Tr("Wallpaper"));
    AddTreeNode(kSectionAppearance, kPageEmoji, Tr("Emoji"));
    AddSection(kSectionDesktop, Tr("Desktop"), "settings/desktop.svg");
    AddTreeNode(kSectionDesktop, kPageScreens, Tr("Screens and layout"));
    AddTreeNode(kSectionDesktop, kPageTaskbar, Tr("Taskbar"));
    AddTreeNode(kSectionDesktop, kPageDock, Tr("Dock"));
    AddTreeNode(kSectionDesktop, kPageToolbar, Tr("Toolbar"));
    AddTreeNode(kSectionDesktop, kPageWidgets, Tr("Widgets"));
    AddTreeNode(kSectionDesktop, kPageBoard, Tr("Sticker board"));
    AddTreeNode(kSectionDesktop, kPageShortcuts, Tr("Keyboard shortcuts"));
    AddSection(kSectionApps, Tr("Apps"), "settings/apps.svg");
    AddTreeNode(kSectionApps, kPageAppsWindow, Tr("Apps window"));
    AddTreeNode(kSectionApps, kPageStartup, Tr("Startup"));
    AddSection(kSectionFiles, Tr("Files"), "settings/files.svg");
    AddTreeNode(kSectionFiles, kPageFiler, Tr("File manager"));
    AddTreeNode(kSectionFiles, kPageLastFolder, Tr("File dialogs"));
    AddSection(kPagePower, Tr("Power"), "settings/power.svg");
    AddSection(kPageLanguage, Tr("Language"), "settings/language.svg");
    AddSection(kPageRegistrations, Tr("Notifications"), "settings/notifications.svg");
    AddSection(kSectionNetwork, Tr("Network"), "settings/network.svg");
    AddTreeNode(kSectionNetwork, kPageProxy, Tr("Proxy"));
    AddTreeNode(kSectionNetwork, kPageCertificates, Tr("Trusted certificates"));

    BuildLookPage();
    BuildWallpaperPage();
    BuildEmojiPage();
    BuildScreensPage();
    BuildTaskbarPage();
    BuildDockPage();
    BuildToolbarPage();
    BuildWidgetsPage();
    BuildBoardPage();
    BuildShortcutsPage();
    BuildAppsWindowPage();
    BuildStartupPage();
    BuildFilerPage();
    BuildLastFolderPage();
    BuildPowerPage();
    BuildLanguagePage();
    BuildNotificationsPage();
    BuildCertificatesPage();
    AddPage(kPageProxy, MakeProxySettingsPage("uos-proxy", window.get()));

    // Another application may have written a page's file since it was
    // built: a page is re-read on the way in, shown as it is now.
    onPageShown = [this](const std::string& pageId) {
        if (pageId == kPageLook) RefreshLookPage();
        if (pageId == kPageWallpaper) RefreshWallpaperPage();
        if (pageId == kPageEmoji) RefreshEmojiPage();
        if (pageId == kPageScreens) RefreshScreensPage();
        if (pageId == kPageTaskbar) RefreshTaskbarPage();
        if (pageId == kPageDock) RefreshDockPage();
        if (pageId == kPageToolbar) RefreshToolbarPage();
        if (pageId == kPageWidgets) RefreshWidgetsPage();
        if (pageId == kPageBoard) RefreshBoardPage();
        if (pageId == kPageShortcuts) RefreshShortcutsPage();
        if (pageId == kPageAppsWindow) RefreshAppsWindowPage();
        if (pageId == kPageStartup) RefreshStartupPage();
        if (pageId == kPageFiler) RefreshFilerPage();
        if (pageId == kPageLastFolder) RefreshLastFolderPage();
        if (pageId == kPagePower) RefreshPowerPage();
        if (pageId == kPageLanguage) RefreshLanguagePage();
        if (pageId == kPageRegistrations) RefreshNotificationsPage();
        if (pageId == kPageCertificates) RefreshCertificatesPage();
    };
    // Opens on the desktop's screens and layout - what the desktop's settings
    // button is usually pressed for - with that section open and the others
    // as one line each. Show() shows the window.
    Finish(kPageScreens, /*show=*/false);
    SelectPage(kPageScreens);
    return true;
}

void UOSSettingsWindow::Show() {
    if (window) window->Show();
}

void UOSSettingsWindow::ShowSettingsPage(const std::string& pageId) {
    const std::string page = PageFor(pageId);
    if (page.empty() || pages.find(page) == pages.end()) return;
    SelectPage(page);
}

// ===== WHAT THE PAGES SHARE =====

void UOSSettingsWindow::AddStatus(const std::shared_ptr<UltraCanvasContainer>& page, const std::string& pageId) {
    auto line = MakeText("uos-status-" + pageId, "", kTextWidth, TextFontSize(), MutedTextColor());
    line->SetMargin(10, 0, 0, 0);
    line->SetVisible(false);
    page->AddChild(line);
    status_[pageId] = line;
}

void UOSSettingsWindow::ShowStatus(const std::string& pageId, const std::string& text) {
    const auto at = status_.find(pageId);
    if (at == status_.end()) return;
    at->second->SetText(text);
    at->second->SetVisible(!text.empty());
}

UltraDesktop::DesktopSettings UOSSettingsWindow::ReadDesktop(const std::string& pageId) {
    UltraDesktop::DesktopSettings settings;
    std::string error;
    const bool read = settings.Load(UltraDesktop::DesktopSettings::DefaultPath(), &error);
    ShowStatus(pageId, read ? "" : TrF("The settings file could not be read: {0}", error));
    return settings;
}

bool UOSSettingsWindow::ChangeDesktop(const std::string& pageId,
                                      const std::function<void(UltraDesktop::DesktopSettings&)>& change) {
    if (refreshing_) return false;   // a page being filled, not a person choosing
    const std::string path = UltraDesktop::DesktopSettings::DefaultPath();
    if (path.empty()) return false;
    // Read, change, write: only what was chosen. The rest of the file - the
    // sticky notes, the widgets, another page's settings - is as the desktop
    // or another window wrote it last.
    UltraDesktop::DesktopSettings settings;
    std::string error;
    settings.Load(path, &error);
    change(settings);
    const bool saved = settings.Save(path, &error);
    ShowStatus(pageId, saved ? "" : TrF("Not saved: {0}", error));
    return saved;
}

std::shared_ptr<UltraCanvasDropdown> UOSSettingsWindow::MakeList(const std::string& id,
        const std::vector<std::pair<std::string, std::string>>& items,
        std::function<void(const std::string& value)> onChosen) {
    auto list = std::make_shared<UltraCanvasDropdown>(id, 0, 0, kFieldWidth, 28);
    for (const auto& [text, value] : items) list->AddItem(text, value);
    // A copy of the value: what is written may fill the list again.
    list->onSelectionChanged = [this, onChosen = std::move(onChosen)](int, const DropdownItem& item) {
        const std::string value = item.value;
        if (!refreshing_) onChosen(value);
    };
    return list;
}

// ===== DESKTOP > SCREENS AND LAYOUT =====

void UOSSettingsWindow::BuildScreensPage() {
    auto page = MakeScrollPage("uos-page-desktop", Tr("Screens and layout"),
            Tr("How the ULTRA OS desktop is arranged: its layout, and where the taskbar and the "
               "toolbar are - on each screen as you like it there."));

    // Several screens: a picture of them, as they stand beside each other,
    // each with its bars. What is under it is the chosen screen's own.
    // Filled in RefreshScreens.
    screensBox_ = MakePart("uos-dt-screens");
    {
        auto card = AddGroup(*screensBox_, "uos-dt-screens-group", Tr("Screens"));
        screensPicture_ = std::make_shared<UltraCanvasContainer>("uos-dt-screens-picture");
        screensPicture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        card->AddChild(screensPicture_);
        // Wrapped: a main screen that is a laptop's own has a long title.
        screenName_ = MakeText("uos-dt-screen-name", "", kCardWidth);
        screenName_->SetFontWeight(FontWeight::Bold);
        card->AddChild(screenName_);
        card->AddChild(MakeText("uos-dt-screens-hint",
                Tr("Click a screen: its layout, its taskbar and its toolbar are chosen below."),
                kCardWidth, NoteFontSize(), NoteTextColor()));
    }
    page->AddChild(screensBox_);

    // A single one: nothing to choose, so its picture with what it is.
    onlyScreen_ = MakePart("uos-dt-only-screen");
    {
        auto card = AddGroup(*onlyScreen_, "uos-dt-only-screen-group", "");
        card->layout.SetFlexRow().SetFlexGap(16).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        onlyScreenPicture_ = std::make_shared<UltraCanvasImageElement>("uos-dt-only-screen-picture", 0, 0,
                                                                       2 * kOnlyScreenHeight, kOnlyScreenHeight);
        onlyScreenPicture_->SetFitMode(ImageFitMode::Contain);
        onlyScreenPicture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        card->AddChild(onlyScreenPicture_);
        onlyScreenName_ = MakeText("uos-dt-only-screen-name", "", kCardWidth - 16 - 2 * kOnlyScreenHeight);
        onlyScreenName_->SetFontWeight(FontWeight::Bold);
        card->AddChild(onlyScreenName_);
    }
    page->AddChild(onlyScreen_);

    // The desktop's layouts. One click chooses and writes.
    {
        auto card = AddGroup(*page, "uos-dt-layout", Tr("Layout"));
        layouts_ = std::make_shared<PictureChoice>("uos-dt-layouts", 192, 112);
        std::vector<PictureOption> options;
        for (const UltraDesktop::DesktopLayoutChoice& choice : UltraDesktop::DesktopSettings::Layouts()) {
            options.push_back({choice.id, UltraDesktop::DesktopLayoutLabel(choice), nullptr,
                               GetResourcesDir() + choice.thumbnail});
        }
        layouts_->SetOptions(std::move(options));
        layouts_->onChosen = [this](const std::string& id) {
            ChangeScreenBars([&id](UltraDesktop::ScreenBars& bars) { bars.ChooseLayout(id); });
        };
        card->AddChild(layouts_);
    }

    // The two bars, each at an edge or not shown. The pictures are the places
    // the layout has for it (ShowScreenBars).
    {
        auto card = AddGroup(*page, "uos-dt-edge-group", Tr("Taskbar"));
        card->AddChild(MakeText("uos-dt-edge-about",
                Tr("The ULTRA OS button, the Applications button, the running and the pinned applications."),
                kCardWidth, NoteFontSize(), NoteTextColor()));
        barEdge_ = std::make_shared<PictureChoice>("uos-dt-edge", kPlaceTile, kPlacePicture);
        barEdge_->onChosen = [this](const std::string& where) {
            ChangeScreenBars([&where](UltraDesktop::ScreenBars& bars) {
                bars.taskbar = where != kBarNotShown;
                // The panel layout has both bars in one.
                if (bars.layout == "panel") bars.toolbar = bars.taskbar;
                // The dock's place is fixed: the edge kept is the other layouts'.
                if (bars.taskbar && bars.layout != "dock") UltraDesktop::ParseTaskbarEdge(where, bars.taskbarEdge);
            });
        };
        card->AddChild(barEdge_);
    }
    toolbarPart_ = MakePart("uos-dt-toolbar-part");
    {
        auto card = AddGroup(*toolbarPart_, "uos-dt-toolbar-edge-group", Tr("Toolbar"));
        card->AddChild(MakeText("uos-dt-toolbar-edge-about",
                Tr("The clock, the weather, the virtual desktops, the tools and the info icons."),
                kCardWidth, NoteFontSize(), NoteTextColor()));
        toolbarEdge_ = std::make_shared<PictureChoice>("uos-dt-toolbar-edge", kPlaceTile, kPlacePicture);
        toolbarEdge_->onChosen = [this](const std::string& where) {
            ChangeScreenBars([&where](UltraDesktop::ScreenBars& bars) {
                bars.toolbar = where != kBarNotShown;
                if (bars.toolbar && bars.layout == "bars") UltraDesktop::ParseTaskbarEdge(where, bars.toolbarEdge);
            });
        };
        card->AddChild(toolbarEdge_);
    }
    page->AddChild(toolbarPart_);

    AddStatus(page, kPageScreens);
    AddNotes(page, "uos-dt-note", {SavedAtOnceNote(), SettingsFileNote()});
    AddPage(kPageScreens, page);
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
            const float scale = std::min(static_cast<float>(kCardWidth) / static_cast<float>(right - left),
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
                              standsAbove(tile) * ScreenPicture::kTallestStand;
                const int width = std::max(24, static_cast<int>(static_cast<float>(tile.area.width) * scale) - 4);
                tile.screenHeight = std::max(24, static_cast<int>(static_cast<float>(tile.area.height) * scale) - 4) -
                                    2 * kScreenFrame;
                const int height = tile.screenHeight + 2 * kScreenFrame +
                                   ScreenPicture::StandHeight(ScreenPicture::ShapeOf(tile.area), tile.screenHeight);
                pictureBottom = std::max(pictureBottom, y + height + 2);
                tile.button = std::make_shared<UltraCanvasButton>(
                        "uos-dt-screen-" + std::to_string(&tile - screenTiles_.data() + 1), x, y, width, height, "");
                tile.button->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
                constexpr int kPadding = kScreenFrame - kChosenBorder;
                tile.button->SetPadding(kPadding, kPadding, kPadding, kPadding);
                tile.button->SetIconPosition(ButtonIconPosition::Center);
                tile.button->SetIconSize(width - 2 * kScreenFrame, height - 2 * kScreenFrame);
                tile.button->SetCanToggled(true);
                // A radio button: a click on the chosen one keeps it.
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
    if (onlyScreen_) onlyScreen_->SetVisible(screenTiles_.size() == 1);
}

void UOSSettingsWindow::ShowScreenBars(const UltraDesktop::DesktopSettings& settings) {
    const bool was = refreshing_;
    refreshing_ = true;   // showing what is chosen must not write the file
    std::vector<DesktopScreenInfo> screens;
    for (const ScreenTile& tile : screenTiles_) screens.push_back(tile.area);
    if (screens.size() == 1 && onlyScreenPicture_ && onlyScreenName_) {
        // "Built-in screen of XPS 13 9310, 13.4″, 1920 × 1200, 169 DPI"
        const DesktopScreenInfo& only = screens[0];
        const std::string name = ScreenPicture::TitleOf(only).full;
        onlyScreenName_->SetText((name.empty() ? "" : name + ", ") + ScreenPicture::MeasuresOf(only));
        const ScreenShape shape = ScreenPicture::ShapeOf(only);
        // An ultrawide one is drawn lower, so the name keeps its room.
        const int width = std::min(2 * kOnlyScreenHeight, kOnlyScreenHeight * only.width / std::max(1, only.height));
        const int height = width * only.height / std::max(1, only.width);
        onlyScreenPicture_->SetElementSize(Size2Df(static_cast<float>(width),
                static_cast<float>(height + ScreenPicture::StandHeight(shape, height))));
        onlyScreenPicture_->LoadFromImage(ScreenPicture::Make(shape, width, height, [&settings](const Size2Di& screen) {
            return ScreenWithBars(screen, settings.BarsOn(""), 0, "");
        }));
    }
    for (size_t i = 0; i < screenTiles_.size(); ++i) {
        const ScreenTile& tile = screenTiles_[i];
        const int number = static_cast<int>(i) + 1;
        const std::string name = ScreenPicture::LineOf(screens, i, number);
        if (tile.key == screen_ && screenName_) screenName_->SetText(name);
        if (!tile.button) continue;
        tile.button->SetIcon(ScreenPicture::Make(
                ScreenPicture::ShapeOf(tile.area), tile.button->GetWidth() - 2 * kScreenFrame, tile.screenHeight,
                [&](const Size2Di& screen) {
                    return ScreenWithBars(screen, settings.BarsOn(tile.key), number,
                                          ScreenPicture::TitleOf(screens, i).shown);
                }));
        tile.button->SetTooltip(name);
        tile.button->SetPressed(tile.key == screen_);
        ShowChosen(*tile.button);
    }

    const UltraDesktop::ScreenBars bars = settings.BarsOn(screen_);
    // None is the chosen one on a screen that shows neither bar.
    layouts_->SetValue(bars.Empty() ? "" : bars.layout);
    using Edge = UltraDesktop::TaskbarEdge;
    const auto show = [](PictureChoice& choice, const std::vector<Edge>& places, bool shown, Edge edge) {
        choice.SetOptions(BarPlaces(places));
        const bool there = std::find(places.begin(), places.end(), edge) != places.end();
        choice.SetValue(shown ? UltraDesktop::TaskbarEdgeName(there ? edge : places.front()) : kBarNotShown);
    };
    if (bars.layout == "dock") {
        show(*barEdge_, {Edge::Bottom}, bars.taskbar, Edge::Bottom);
        show(*toolbarEdge_, {Edge::Top}, bars.toolbar, Edge::Top);
    } else if (bars.layout == "panel") {
        show(*barEdge_, {Edge::Left, Edge::Right}, !bars.Empty(), bars.taskbarEdge);
    } else {
        const std::vector<Edge> edges = {Edge::Left, Edge::Right, Edge::Top, Edge::Bottom};
        show(*barEdge_, edges, bars.taskbar, bars.taskbarEdge);
        show(*toolbarEdge_, edges, bars.toolbar, bars.toolbarEdge);
    }
    // One panel holds both bars: it is where the taskbar is.
    toolbarPart_->SetVisible(bars.layout != "panel");
    refreshing_ = was;
}

void UOSSettingsWindow::ChooseScreen(const std::string& screen) {
    screen_ = screen;
    ShowScreenBars(ReadDesktop(kPageScreens));
}

void UOSSettingsWindow::ChangeScreenBars(const std::function<void(UltraDesktop::ScreenBars&)>& change) {
    if (refreshing_) return;
    UltraDesktop::DesktopSettings changed;
    ChangeDesktop(kPageScreens, [&](UltraDesktop::DesktopSettings& settings) {
        UltraDesktop::ScreenBars bars = settings.BarsOn(screen_);
        change(bars);
        settings.SetBarsOn(bars);
        changed = settings;
    });
    ShowScreenBars(changed);
}

void UOSSettingsWindow::RefreshScreensPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageScreens);
    refreshing_ = true;
    RefreshScreens(settings);
    ShowScreenBars(settings);
    refreshing_ = false;
}

// ===== DESKTOP > TASKBAR =====

void UOSSettingsWindow::BuildTaskbarPage() {
    auto page = MakeScrollPage("uos-page-handling", Tr("Taskbar"),
            Tr("The icons of the running applications: in what order they stand, and which ones a taskbar shows."));

    {
        auto card = AddGroup(*page, "uos-hd-order-group", Tr("App order"));
        appOrder_ = std::make_shared<PictureChoice>("uos-hd-order");
        appOrder_->SetOptions({{"automatic", Tr("Automatic"), [] { return Pictures::AppOrder(false); }, ""},
                               {"manual", Tr("Manual"), [] { return Pictures::AppOrder(true); }, ""}});
        appOrder_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageTaskbar, [&value](UltraDesktop::DesktopSettings& s) { s.appOrder = value; });
            ShowPlacingUse(value);
        };
        card->AddChild(appOrder_);
    }

    // Where the application used last goes: a lying bar's end and an upright
    // one's, side by side.
    auto placing = AddColumns(*page, "uos-hd-placing");
    {
        auto card = AddColumnGroup(*placing, "uos-hd-horizontal-group", Tr("Horizontal bar"));
        appOrderHorizontal_ = std::make_shared<PictureChoice>("uos-hd-horizontal");
        appOrderHorizontal_->SetOptions(
                {{"left", Tr("Last on the left"), [] { return Pictures::PlacingHorizontal(true); }, ""},
                 {"right", Tr("Last on the right"), [] { return Pictures::PlacingHorizontal(false); }, ""}});
        appOrderHorizontal_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageTaskbar, [&value](UltraDesktop::DesktopSettings& s) { s.appOrderHorizontal = value; });
        };
        card->AddChild(appOrderHorizontal_);
    }
    {
        auto card = AddColumnGroup(*placing, "uos-hd-vertical-group", Tr("Vertical bar"));
        appOrderVertical_ = std::make_shared<PictureChoice>("uos-hd-vertical");
        appOrderVertical_->SetOptions(
                {{"top", Tr("Last on top"), [] { return Pictures::PlacingVertical(false); }, ""},
                 {"bottom", Tr("Last on bottom"), [] { return Pictures::PlacingVertical(true); }, ""}});
        appOrderVertical_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageTaskbar, [&value](UltraDesktop::DesktopSettings& s) { s.appOrderVertical = value; });
        };
        card->AddChild(appOrderVertical_);
    }

    auto which = AddColumns(*page, "uos-hd-which");
    {
        auto card = AddColumnGroup(*which, "uos-hd-shown-group", Tr("Apps shown"));
        appsShown_ = std::make_shared<PictureChoice>("uos-hd-shown");
        appsShown_->SetOptions({{"all", Tr("All apps"), [] { return Pictures::AppsShown(false); }, ""},
                                {"screen", Tr("Only apps on the same screen"), [] { return Pictures::AppsShown(true); }, ""}});
        appsShown_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageTaskbar, [&value](UltraDesktop::DesktopSettings& s) { s.appsShown = value; });
        };
        card->AddChild(appsShown_);
    }
    {
        // UltraClipboard, UltraSnip and UltraToDo: only on the toolbar's tool
        // group, or listed on the taskbar as well.
        auto card = AddColumnGroup(*which, "uos-dt-toolapps-group", Tr("Tool applications"));
        toolApps_ = std::make_shared<PictureChoice>("uos-dt-toolapps");
        toolApps_->SetOptions({{"group", Tr("Only on the tool group"), [] { return Pictures::ToolApps(false); }, ""},
                               {"taskbar", Tr("On the taskbar too"), [] { return Pictures::ToolApps(true); }, ""}});
        toolApps_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageTaskbar, [&value](UltraDesktop::DesktopSettings& s) {
                s.toolAppsOnTaskbar = value == "taskbar";
            });
        };
        card->AddChild(toolApps_);
    }

    AddStatus(page, kPageTaskbar);
    AddNotes(page, "uos-hd-note", {
            Tr("Automatic: the application you used last moves to the end of the bar chosen "
               "here. The icons keep their places while the pointer is on them. Manual: an "
               "icon stays where you drag it, and new applications join at the end."),
            Tr("Only apps on the same screen: with more than one taskbar, each shows the "
               "applications whose windows are on its screen. Those on a screen without a "
               "taskbar are on the main screen's."),
            Tr("UltraClipboard, UltraSnip and UltraToDo have buttons on the toolbar; their windows show on the taskbar only when chosen here."),
            SettingsFileNote()});
    AddPage(kPageTaskbar, page);
}

void UOSSettingsWindow::ShowPlacingUse(const std::string& order) {
    appOrderVertical_->SetDisabled(order == "manual");
    appOrderHorizontal_->SetDisabled(order == "manual");
}

void UOSSettingsWindow::RefreshTaskbarPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageTaskbar);
    appsShown_->SetValue(settings.appsShown);
    toolApps_->SetValue(settings.toolAppsOnTaskbar ? "taskbar" : "group");
    appOrder_->SetValue(settings.appOrder);
    appOrderVertical_->SetValue(settings.appOrderVertical);
    appOrderHorizontal_->SetValue(settings.appOrderHorizontal);
    ShowPlacingUse(settings.appOrder);
}

// ===== DESKTOP > DOCK =====

void UOSSettingsWindow::BuildDockPage() {
    auto page = MakeScrollPage("uos-page-dock", Tr("Dock"),
            Tr("The dock at the foot of a screen in the layout Top strip and dock: how much room it takes, and "
               "what its icons do under the pointer."));
    {
        auto card = AddGroup(*page, "uos-dk-show-group", Tr("Visibility"));
        dockShow_ = std::make_shared<PictureChoice>("uos-dk-show", kThirdTile);
        std::vector<PictureOption> options;
        for (const char* show : UltraDesktop::kDockShows) {
            options.push_back({show, UltraDesktop::DockShowLabel(show), [show] { return Pictures::DockShown(show); }, ""});
        }
        dockShow_->SetOptions(std::move(options));
        dockShow_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageDock, [&value](UltraDesktop::DesktopSettings& s) { s.dock.show = value; });
        };
        card->AddChild(dockShow_);
    }
    {
        auto card = AddGroup(*page, "uos-dk-size-group", Tr("Icon size"));
        dockSize_ = std::make_shared<PictureChoice>("uos-dk-size", kThirdTile);
        std::vector<PictureOption> options;
        for (const char* size : UltraDesktop::kDockSizes) {
            options.push_back({size, UltraDesktop::DockSizeLabel(size), [size] { return Pictures::DockSize(size); }, ""});
        }
        dockSize_->SetOptions(std::move(options));
        dockSize_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageDock, [&value](UltraDesktop::DesktopSettings& s) { s.dock.size = value; });
        };
        card->AddChild(dockSize_);
    }
    {
        auto card = AddGroup(*page, "uos-dk-magnify-group", Tr("Icons under the pointer"));
        dockMagnify_ = std::make_shared<PictureChoice>("uos-dk-magnify", kThirdTile);
        std::vector<PictureOption> options;
        for (const int percent : UltraDesktop::kDockMagnify) {
            options.push_back({std::to_string(percent), UltraDesktop::DockMagnifyLabel(percent),
                               [percent] { return Pictures::DockMagnified(percent); }, ""});
        }
        dockMagnify_->SetOptions(std::move(options));
        dockMagnify_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageDock, [&value](UltraDesktop::DesktopSettings& s) { s.dock.magnify = std::atoi(value.c_str()); });
        };
        card->AddChild(dockMagnify_);
    }
    {
        auto card = AddGroup(*page, "uos-dk-names-group", Tr("Names"));
        dockNames_ = std::make_shared<PictureChoice>("uos-dk-names", kThirdTile);
        dockNames_->SetOptions({{"shown", Tr("Name over the icon"), [] { return Pictures::DockNames(true); }, ""},
                                {"none", Tr("No names"), [] { return Pictures::DockNames(false); }, ""}});
        dockNames_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageDock, [&value](UltraDesktop::DesktopSettings& s) { s.dock.names = value == "shown"; });
        };
        card->AddChild(dockNames_);
    }
    AddStatus(page, kPageDock);
    AddNotes(page, "uos-dk-note", {
            Tr("Always visible: windows end above the dock, and the gap under it closes while a window touches it. "
               "With the other two, windows have the whole height of the screen; the pointer at the foot of the "
               "screen brings the dock back."),
            SavedAtOnceNote(), SettingsFileNote()});
    AddPage(kPageDock, page);
}

void UOSSettingsWindow::RefreshDockPage() {
    const UltraDesktop::DockSettings dock = ReadDesktop(kPageDock).dock;
    dockShow_->SetValue(dock.show);
    dockSize_->SetValue(dock.size);
    // A file may hold another percentage: no picture is the chosen one then.
    dockMagnify_->SetValue(std::to_string(dock.magnify));
    dockNames_->SetValue(dock.names ? "shown" : "none");
}

// ===== DESKTOP > TOOLBAR =====

void UOSSettingsWindow::BuildToolbarPage() {
    auto page = MakeScrollPage("uos-page-infobar", Tr("Toolbar"),
            Tr("The bar with the clock, the virtual desktops, the tools and the info icons."));

    auto pictures = AddColumns(*page, "uos-ib-pictures");
    {
        // The order of the tools: the ones used most first, or always the same.
        auto card = AddColumnGroup(*pictures, "uos-dt-toolorder-group", Tr("Tool order"));
        toolOrder_ = std::make_shared<PictureChoice>("uos-dt-toolorder");
        toolOrder_->SetOptions({{"use", Tr("Most used first"), [] { return Pictures::ToolOrder(false); }, ""},
                                {"fixed", Tr("Fixed"), [] { return Pictures::ToolOrder(true); }, ""}});
        toolOrder_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageToolbar, [&value](UltraDesktop::DesktopSettings& s) { s.toolOrder = value; });
        };
        card->AddChild(toolOrder_);
    }
    {
        // The battery: its percentage as a badge, or the icon alone (whose
        // fill shows the level either way).
        auto card = AddColumnGroup(*pictures, "uos-dt-battery-group", Tr("Battery"));
        battery_ = std::make_shared<PictureChoice>("uos-dt-battery");
        battery_->SetOptions({{"percent", Tr("Icon and percentage"), [] { return Pictures::BatteryIcon(true); }, ""},
                              {"icon", Tr("Icon only"), [] { return Pictures::BatteryIcon(false); }, ""}});
        battery_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageToolbar, [&value](UltraDesktop::DesktopSettings& s) {
                s.batteryPercent = value == "percent";
            });
        };
        card->AddChild(battery_);
    }

    {
        auto card = AddGroup(*page, "uos-dt-desktops-group", "");
        std::vector<std::pair<std::string, std::string>> counts;
        for (int i = 1; i <= 9; ++i) counts.emplace_back(std::to_string(i), std::to_string(i));
        desktops_ = MakeList("uos-dt-desktops", counts, [this](const std::string& value) {
            ChangeDesktop(kPageToolbar, [&value](UltraDesktop::DesktopSettings& s) {
                s.virtualDesktops = std::clamp(std::atoi(value.c_str()), 1, 9);
            });
        });
        AddRow(*card, "uos-dt-desktops-row", Tr("Virtual desktops"), desktops_, kNumberWidth);
    }

    {
        auto card = AddGroup(*page, "uos-ib-group", Tr("Info bar"));
        card->layout.SetFlexGap(2);
        auto about = MakeText("uos-ib-about",
                Tr("The info icons on the desktop's toolbar. Untick one and it "
                   "leaves the bar; the desktop takes the change over within a second."),
                kCardWidth, NoteFontSize(), NoteTextColor());
        about->SetMargin(0, 0, 6, 0);
        card->AddChild(about);
        infoItems_.clear();
        for (const UltraDesktop::InfoItem& item : UltraDesktop::DesktopSettings::InfoItems()) {
            const std::string id = item.id;
            auto box = std::make_shared<UltraCanvasCheckbox>("uos-ib-" + id, 0, 0, kCardWidth - 32, 26,
                                                             UltraDesktop::InfoItemLabel(item));
            box->onStateChanged = [this, id](CheckedState, CheckedState now) {
                ChangeDesktop(kPageToolbar, [&](UltraDesktop::DesktopSettings& s) {
                    s.SetShowsInfoItem(id, now == CheckedState::Checked);
                });
            };
            infoItems_.emplace_back(id, box);
            // The icon it is on the bar, in the text's colour.
            const std::string picture = id == "tray" ? "other" : id;
            card->AddChild(MakeIconRow("uos-ib-row-" + id, GetResourcesDir() + "media/icons/desktop/" + picture + ".svg",
                                       /*line=*/true, box));
        }
    }

    AddStatus(page, kPageToolbar);
    AddNotes(page, "uos-ib-note", {
            Tr("The same is on the desktop: the right-click menu of an icon of the info "
               "bar has the icon's name at its top, with a switch that hides or shows the "
               "icon, and \"Info bar icons...\", which opens this page. The battery's "
               "right-click menu also switches its percentage badge."),
            Tr("A hidden icon's service keeps running: a hidden battery still warns "
               "when it runs low, and a hidden mail icon still lets UltraMail fetch "
               "mail."),
            Tr("Virtual desktops are asked of the window manager, which may offer a different number."),
            SettingsFileNote()});
    AddPage(kPageToolbar, page);
}

void UOSSettingsWindow::RefreshToolbarPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageToolbar);
    refreshing_ = true;
    toolOrder_->SetValue(settings.toolOrder);
    battery_->SetValue(settings.batteryPercent ? "percent" : "icon");
    desktops_->SetSelectedIndex(std::clamp(settings.virtualDesktops, 1, 9) - 1, false);
    for (auto& [id, box] : infoItems_) box->SetChecked(settings.ShowsInfoItem(id));
    refreshing_ = false;
}

// ===== DESKTOP > STICKER BOARD =====

void UOSSettingsWindow::BuildBoardPage() {
    auto page = MakeScrollPage("uos-page-board", Tr("Sticker board"),
            Tr("The board of notes and files over the desktop: how its cards look, and whether "
               "files dropped on the wallpaper go there."));
    {
        auto card = AddGroup(*page, "uos-dt-boarddisplay-group", Tr("Cards"));
        boardDisplay_ = std::make_shared<PictureChoice>("uos-dt-boarddisplay", kThirdTile);
        boardDisplay_->SetOptions(
                {{"text", Tr("Text only"), [] { return Pictures::StickerCard(Pictures::Card::Text); }, ""},
                 {"thumbnail", Tr("Thumbnail and text"), [] { return Pictures::StickerCard(Pictures::Card::Thumbnail); }, ""},
                 {"row", Tr("Thumbnail and text in a row"), [] { return Pictures::StickerCard(Pictures::Card::Row); }, ""}});
        boardDisplay_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageBoard, [&value](UltraDesktop::DesktopSettings& s) { s.categoryBoard.display = value; });
        };
        card->AddChild(boardDisplay_);
    }
    {
        // The preview that opens when the pointer rests on a card.
        auto card = AddGroup(*page, "uos-dt-boardpreview-group", Tr("Hover preview"));
        boardPreview_ = std::make_shared<PictureChoice>("uos-dt-boardpreview", kThirdTile);
        boardPreview_->SetOptions({{"small", Tr("Small"), [] { return Pictures::HoverPreview(0); }, ""},
                                   {"medium", Tr("Medium"), [] { return Pictures::HoverPreview(1); }, ""},
                                   {"large", Tr("Large"), [] { return Pictures::HoverPreview(2); }, ""}});
        boardPreview_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageBoard, [&value](UltraDesktop::DesktopSettings& s) { s.categoryBoard.hoverPreview = value; });
        };
        card->AddChild(boardPreview_);
    }
    {
        auto card = AddGroup(*page, "uos-dt-drop-group", Tr("Dropped files"));
        dropFiles_ = std::make_shared<PictureChoice>("uos-dt-drop", kThirdTile);
        dropFiles_->SetOptions(
                {{"board", Tr("Sticker board (Unsorted)"), [] { return Pictures::DroppedFiles(false); }, ""},
                 {"desktop", Tr("Desktop (as icons)"), [] { return Pictures::DroppedFiles(true); }, ""}});
        dropFiles_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageBoard, [&value](UltraDesktop::DesktopSettings& s) { s.dropFilesOn = value; });
        };
        card->AddChild(dropFiles_);
    }
    AddStatus(page, kPageBoard);
    AddNotes(page, "uos-board-note", {SavedAtOnceNote(), SettingsFileNote()});
    AddPage(kPageBoard, page);
}

void UOSSettingsWindow::RefreshBoardPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageBoard);
    const std::string& display = settings.categoryBoard.display;
    boardDisplay_->SetValue(display == "text" || display == "row" ? display : "thumbnail");
    const std::string& preview = settings.categoryBoard.hoverPreview;
    boardPreview_->SetValue(preview == "small" || preview == "large" ? preview : "medium");
    dropFiles_->SetValue(settings.dropFilesOn == "desktop" ? "desktop" : "board");
}

// ===== DESKTOP > KEYBOARD SHORTCUTS =====

namespace {
    // Whether the desktop is the session's own - always on Linux, on Windows
    // where it takes Explorer's place - and with it the Super key, Alt+Tab
    // and Super+L (ShortcutAction::sessionKey).
    bool DesktopOwnsSession() {
        return !UltraCanvasDesktopShell::CanReplaceSystemDesktop() ||
               UltraCanvasDesktopShell::GetSystemDesktopReplacement() == DesktopReplacement::Instead;
    }

    // Whether a program other than the desktop holds `keys`: asked by taking
    // the combination for a moment, which the desktop itself has not got yet.
    bool HeldByAnotherProgram(const std::string& action, const std::string& keys) {
        if (keys.empty() || UltraCanvasGlobalShortcut::IsSessionManaged()) return false;
        UltraCanvasGlobalShortcut probe;
        const auto nothing = [] {};
        // As the desktop asks for it (UltraDesktopWindow::ApplyShortcuts).
        return action == "switch-windows" ? !probe.StartExclusive(keys, nothing) : !probe.Start(keys, nothing);
    }
} // namespace

void UOSSettingsWindow::BuildShortcutsPage() {
    auto page = MakeScrollPage("uos-page-shortcuts", Tr("Keyboard shortcuts"),
            Tr("The key combinations that open something of the desktop from any program. "
               "Click one, then press the new combination."));
    auto card = AddGroup(*page, "uos-sc-group", "");
    shortcutRows_.clear();
    for (const UltraDesktop::ShortcutAction& action : UltraDesktop::DesktopSettings::ShortcutActions()) {
        const std::string id = action.id;
        if (id == "lock" && !UltraCanvasDesktopShell::CanLockSession()) continue;
        ShortcutRow row;
        row.action = id;
        const std::string label = UltraDesktop::ShortcutActionLabel(action);
        row.field = CreateShortcutInput("uos-sc-" + id, 0, 0, kShortcutWidth, 28);
        row.field->SetAccessibleName(label);
        row.field->onAccept = [this, id](const KeyShortcut& shortcut) { return AcceptShortcut(id, shortcut); };
        row.field->onChanged = [this, id](const KeyShortcut& shortcut) { SaveShortcut(id, shortcut.ToString()); };
        row.field->onListening = [this](bool listening) {
            if (listening) ShowStatus(kPageShortcuts, "");
            HoldDesktopShortcuts(listening);
        };
        row.reset = CreateButton("uos-sc-reset-" + id, 0, 0, 100, 28, Tr("Reset"));
        row.reset->onClick = [this, id]() {
            const std::string usual = UltraDesktop::DesktopSettings::DefaultShortcut(id, DesktopOwnsSession());
            if (AcceptShortcut(id, KeyShortcut::Parse(usual))) SaveShortcut(id, usual);
        };
        AddRow(*card, "uos-sc-row-" + id, label, row.field, kShortcutWidth, row.reset);
        shortcutRows_.push_back(std::move(row));
    }
    AddStatus(page, kPageShortcuts);

    std::vector<std::string> notes = {
            Tr("A shortcut has the Super key (the one with the Windows logo), Ctrl or Alt in it, or is a "
               "function key, Print or Pause by itself; the Super key alone counts too. While a field "
               "waits, Backspace takes its shortcut away and Escape keeps it."),
            Tr("Switching between windows: with Shift added the combination goes backwards, and the chosen "
               "window comes to the front when the keys are let go.")};
    // Whose keys come first: Explorer's, the compositor's or the window manager's.
    if (!DesktopOwnsSession()) {
        notes.push_back(Tr("Beside Explorer the Windows key by itself, Alt+Tab and Windows+L stay Windows' own: "
                           "what they open here has no shortcut until one is chosen."));
    }
    if (UltraCanvasGlobalShortcut::IsSessionManaged()) {
        notes.push_back(Tr("In a Wayland session the compositor gives out the shortcuts: it may ask before a "
                           "change works, and it keeps the combinations it uses itself."));
    } else if (!UltraCanvasDesktopShell::CanReplaceSystemDesktop()) {
        notes.push_back(Tr("A combination that the window manager or another program has already - Alt+Tab, with "
                           "many window managers - stays theirs, and does not arrive here to be chosen."));
    }
    notes.push_back(SettingsFileNote());
    AddNotes(page, "uos-sc-note", notes);
    AddPage(kPageShortcuts, page);
}

void UOSSettingsWindow::RefreshShortcutsPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageShortcuts);
    const bool owns = DesktopOwnsSession();
    for (ShortcutRow& row : shortcutRows_) {
        const std::string usual = UltraDesktop::DesktopSettings::DefaultShortcut(row.action, owns);
        const std::string now = settings.Shortcut(row.action, owns);
        row.field->SetShortcut(KeyShortcut::Parse(now));
        row.reset->SetDisabled(now == usual);
        row.reset->SetTooltip(TrF("Back to {0}", usual.empty() ? Tr("None") : usual));
    }
}

bool UOSSettingsWindow::AcceptShortcut(const std::string& action, const KeyShortcut& shortcut) {
    const std::string keys = shortcut.ToString();
    const std::string user = ReadDesktop(kPageShortcuts).ShortcutUsedBy(keys, action, DesktopOwnsSession());
    for (const UltraDesktop::ShortcutAction& other : UltraDesktop::DesktopSettings::ShortcutActions()) {
        if (user != other.id) continue;
        ShowStatus(kPageShortcuts, TrF("{0} is used already: {1}", keys, UltraDesktop::ShortcutActionLabel(other)));
        return false;
    }
    return true;
}

void UOSSettingsWindow::SaveShortcut(const std::string& action, const std::string& shortcut) {
    const bool held = HeldByAnotherProgram(action, shortcut);
    const bool saved = ChangeDesktop(kPageShortcuts, [&](UltraDesktop::DesktopSettings& s) {
        s.SetShortcut(action, shortcut, DesktopOwnsSession());
    });
    if (!saved) return;
    RefreshShortcutsPage();
    if (held) {
        ShowStatus(kPageShortcuts, TrF("{0} belongs to another program at the moment, and does nothing here until "
                                       "that program lets go of it.", shortcut));
    }
}

void UOSSettingsWindow::HoldDesktopShortcuts(bool hold) {
    if (hold == holdsShortcuts_) return;
    holdsShortcuts_ = hold;
    UltraDesktop::DesktopSettings::HoldShortcuts(UltraDesktop::DesktopSettings::DefaultPath(), hold);
}

// ===== APPEARANCE > WALLPAPER =====

void UOSSettingsWindow::BuildWallpaperPage() {
    auto page = MakeScrollPage("uos-page-wallpaper", Tr("Wallpaper"),
            Tr("The picture behind the desktop, or in its place the newest one of the Earth from space."));
    {
        auto card = AddGroup(*page, "uos-dt-wallpaper-group", "");
        // The wallpaper as the screen shows it, and beside it where it is from.
        auto row = std::make_shared<UltraCanvasContainer>("uos-dt-wallpaper-row");
        row->layout.SetFlexRow().SetFlexGap(16).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        wallpaperPreview_ = std::make_shared<UltraCanvasImageElement>("uos-dt-wallpaper-preview", 0, 0,
                                                                      kPreviewWidth, kPreviewHeight);
        wallpaperPreview_->SetBackgroundColor(Colors::Black);   // beside a whole picture, as on the desktop
        wallpaperPreview_->SetBorders(1.0f, RuleColor(), 6.0f);
        SettingsPageKit::FollowKitLook(wallpaperPreview_, [](UltraCanvasUIElement& e) { e.SetBorders(1.0f, RuleColor(), 6.0f); });
        wallpaperPreview_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->AddChild(wallpaperPreview_);
        auto from = std::make_shared<UltraCanvasContainer>("uos-dt-wallpaper-from");
        from->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
        from->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        wallpaperName_ = MakeText("uos-dt-wallpaper-name", "", kCardWidth - kPreviewWidth - 16);
        wallpaperName_->SetFontWeight(FontWeight::Bold);
        from->AddChild(wallpaperName_);
        wallpaper_ = std::make_shared<UltraCanvasTextInput>("uos-dt-wallpaper", 0, 0, kCardWidth - kPreviewWidth - 16, 28);
        wallpaper_->SetPlaceholder(Tr("ULTRA OS A (the default picture)"));
        wallpaper_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        // Written when it is left or Return is pressed - not per keystroke,
        // which would give the desktop a new background for every letter.
        const auto typed = [this]() {
            if (refreshing_ || wallpaper_->GetText() == ReadDesktop(kPageWallpaper).wallpaper) return;
            ChooseWallpaper(wallpaper_->GetText());
        };
        wallpaper_->onEnterPressed = [typed](const std::string&) {
            typed();
            return true;
        };
        wallpaper_->onFocusLost = typed;
        from->AddChild(wallpaper_);
        auto browse = std::make_shared<UltraCanvasButton>("uos-dt-browse", 0, 0, 110, 28, Tr("Browse..."));
        browse->SetFontSize(TextFontSize());
        browse->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        browse->SetOnClick([this]() { BrowseWallpaper(); });
        from->AddChild(browse);
        row->AddChild(from);
        card->AddChild(row);
        // The pictures that ship with ULTRA OS, and the person's own when it is one.
        wallpapers_ = std::make_shared<PictureChoice>("uos-dt-wallpapers");
        wallpapers_->onChosen = [this](const std::string& value) { ChooseWallpaper(value); };
        card->AddChild(wallpapers_);
    }
    {
        auto card = AddGroup(*page, "uos-dt-wallpaper-fit-group", Tr("Wallpaper size"));
        wallpaperFit_ = std::make_shared<PictureChoice>("uos-dt-wallpaper-fit", kThirdTile);
        wallpaperFit_->SetOptions(
                {{"fill", Tr("Fill the screen, edges cut off"), [] { return Pictures::WallpaperFit(Pictures::Fit::Fill); }, ""},
                 {"whole", Tr("Show the whole picture"), [] { return Pictures::WallpaperFit(Pictures::Fit::Whole); }, ""},
                 {"stretch", Tr("Stretch to the screen"), [] { return Pictures::WallpaperFit(Pictures::Fit::Stretch); }, ""}});
        wallpaperFit_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageWallpaper, [&value](UltraDesktop::DesktopSettings& s) { s.wallpaperFit = value; });
            RefreshWallpaperPage();
        };
        card->AddChild(wallpaperFit_);
    }

    // A picture of the Earth from space in the wallpaper's place, where the
    // desktop can fetch one.
    if (UltraDesktop::WidgetNetworkAvailable()) {
        auto card = AddGroup(*page, "uos-dt-live-earth-group", Tr("Live Earth"));
        card->AddChild(MakeText("uos-dt-live-earth-about",
                Tr("The newest picture of the Earth from space in place of the wallpaper."), kCardWidth,
                NoteFontSize(), NoteTextColor()));
        std::vector<std::pair<std::string, std::string>> views = {{Tr("Off"), ""}};
        for (const UltraDesktop::EarthView& view : UltraDesktop::EarthViews()) {
            views.emplace_back(UltraDesktop::EarthViewName(view.id), view.id);
        }
        liveEarth_ = MakeList("uos-dt-live-earth", views, [this](const std::string& value) {
            ChangeDesktop(kPageWallpaper, [&value](UltraDesktop::DesktopSettings& s) { s.liveEarth = value; });
            RefreshWallpaperPage();
        });
        AddRow(*card, "uos-dt-live-earth-row", Tr("Live Earth"), liveEarth_);
        liveEarthEvery_ = MakeList("uos-dt-live-earth-every", {}, [this](const std::string& value) {
            ChangeDesktop(kPageWallpaper, [&value](UltraDesktop::DesktopSettings& s) {
                s.liveEarthMinutes = std::atoi(value.c_str());
            });
        });
        AddRow(*card, "uos-dt-live-earth-every-row", Tr("New picture"), liveEarthEvery_);
        liveEarthSize_ = MakeList("uos-dt-live-earth-size",
                                  {{Tr("High resolution"), "high"}, {Tr("Standard"), "standard"}},
                                  [this](const std::string& value) {
            ChangeDesktop(kPageWallpaper, [&value](UltraDesktop::DesktopSettings& s) {
                s.liveEarthHighResolution = value == "high";
            });
        });
        liveEarthSize_->SetTooltip(Tr("High resolution downloads up to a few megabytes for each picture, standard a quarter of that."));
        AddRow(*card, "uos-dt-live-earth-size-row", Tr("Picture quality"), liveEarthSize_);
    }
    AddStatus(page, kPageWallpaper);
    AddNotes(page, "uos-wp-note", {SavedAtOnceNote(), SettingsFileNote()});
    AddPage(kPageWallpaper, page);
}

void UOSSettingsWindow::RefreshWallpaperPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageWallpaper);
    const auto& shipped = UltraDesktop::DesktopSettings::ShippedWallpapers();
    const UltraDesktop::EarthView* earth = liveEarth_ ? UltraDesktop::FindEarthView(settings.liveEarth) : nullptr;
    // A round Earth is always shown whole; the choice for the other pictures
    // stays in the settings and is back with them.
    const std::string fit = earth ? UltraDesktop::EarthWallpaperFit(*earth, settings.wallpaperFit) : settings.wallpaperFit;
    const bool own = !settings.wallpaper.empty() &&
                     std::none_of(shipped.begin(), shipped.end(), [&settings](const UltraDesktop::ShippedWallpaper& picture) {
                         return settings.wallpaper == picture.name;
                     });

    refreshing_ = true;
    if (!wallpaper_->IsFocused()) wallpaper_->SetText(settings.wallpaper);
    std::vector<PictureOption> pictures;
    for (const UltraDesktop::ShippedWallpaper& picture : shipped) {
        // The default one is stored as "", whatever it is in a later version.
        pictures.push_back({pictures.empty() ? kDefaultWallpaper : picture.name, picture.name, nullptr,
                            GetResourcesDir() + picture.thumbnail});
    }
    const ImageFitMode shownAs = fit == "whole"     ? ImageFitMode::Contain
                                 : fit == "stretch" ? ImageFitMode::Fill
                                                    : ImageFitMode::Cover;
    // An own picture may have been moved, or its path mistyped. A drawing or
    // a 3D model is made into one, as the desktop does; the page is
    // refreshed when it is there.
    const bool made = own && UltraDesktop::UltraDesktopWallpaperPictures::Makes(settings.wallpaper);
    UltraDesktop::UltraDesktopWallpaperPictures::Answer picture;
    if (made) {
        if (!wallpaperPictures_) {
            wallpaperPictures_ = std::make_unique<UltraDesktop::UltraDesktopWallpaperPictures>(
                    [this]() { RefreshWallpaperPage(); });
        }
        picture = wallpaperPictures_->Picture(settings.wallpaper, kPreviewWidth, kPreviewHeight,
                                              window ? window->GetDeviceScale() : 1.0f, shownAs);
    }
    const bool readable = !own || (made ? picture.picture || picture.making
                                        : wallpaperPreview_->LoadFromFile(settings.wallpaper));
    if (own) {
        pictures.push_back({settings.wallpaper, Tr("Own picture"),
                            readable ? std::function<std::string()>() : [] { return Pictures::NoPicture(); },
                            readable && !made ? settings.wallpaper : std::string(), picture.picture});
    }
    wallpapers_->SetOptions(std::move(pictures));
    wallpapers_->SetValue(earth ? "" : settings.wallpaper.empty() || settings.wallpaper == shipped.front().name
                                               ? kDefaultWallpaper : settings.wallpaper);
    wallpaperFit_->SetValue(fit);
    wallpaperFit_->SetDisabled(earth && earth->globe);
    if (liveEarth_) {
        int index = 0;
        const auto& views = UltraDesktop::EarthViews();
        for (size_t i = 0; i < views.size(); ++i) {
            if (views[i].id == settings.liveEarth) index = static_cast<int>(i) + 1;
        }
        liveEarth_->SetSelectedIndex(index, false);
        // With the file's own interval when it is none of those offered.
        std::vector<int> times(std::begin(UltraDesktop::kLiveEarthMinutes), std::end(UltraDesktop::kLiveEarthMinutes));
        if (std::find(times.begin(), times.end(), settings.liveEarthMinutes) == times.end()) {
            times.push_back(settings.liveEarthMinutes);
        }
        std::sort(times.begin(), times.end());
        liveEarthEvery_->ClearItems();
        for (const int minutes : times) {
            liveEarthEvery_->AddItem(UltraDesktop::LiveEarthEveryWords(minutes), std::to_string(minutes));
        }
        const auto at = std::find(times.begin(), times.end(), settings.liveEarthMinutes);
        liveEarthEvery_->SetSelectedIndex(static_cast<int>(at - times.begin()), false);
        liveEarthSize_->SetSelectedIndex(settings.liveEarthHighResolution ? 0 : 1, false);
        liveEarthEvery_->SetDisabled(!earth);
        liveEarthSize_->SetDisabled(!earth);
    }
    refreshing_ = false;

    // What the screen shows: the picture in its size, or a drawing of the
    // Earth for the live one, which the desktop fetches.
    wallpaperPreview_->SetFitMode(shownAs);
    const std::string fileName = own ? PathToUtf8(PathFromUtf8(settings.wallpaper).filename()) : std::string();
    if (earth || !readable) {
        const std::string svg = earth ? Pictures::Earth() : Pictures::NoPicture();
        wallpaperPreview_->LoadFromImage(UCImage::LoadFromMemory(reinterpret_cast<const uint8_t*>(svg.data()), svg.size()));
        wallpaperName_->SetText(earth ? UltraDesktop::EarthViewName(earth->id)
                                      : fileName + "\n" + Tr("The picture could not be read."));
        return;
    }
    if (made) {
        wallpaperPreview_->LoadFromPixmap(picture.picture);   // empty while it is made
        wallpaperName_->SetText(fileName);
        return;
    }
    // A shipped one from its JPEG, which every build can read.
    std::string file = settings.wallpaper;
    for (const UltraDesktop::ShippedWallpaper& picture : shipped) {
        if (settings.wallpaper == picture.name || (settings.wallpaper.empty() && &picture == &shipped.front())) {
            file = GetResourcesDir() + picture.thumbnail;
        }
    }
    wallpaperPreview_->LoadFromFile(file);
    wallpaperName_->SetText(own ? fileName
                                : settings.wallpaper.empty() ? std::string(shipped.front().name) : settings.wallpaper);
}

void UOSSettingsWindow::ChooseWallpaper(const std::string& picture) {
    const std::string wanted = picture == kDefaultWallpaper ? std::string() : picture;
    if (!ChangeDesktop(kPageWallpaper, [&wanted](UltraDesktop::DesktopSettings& s) {
            s.wallpaper = wanted;
            s.liveEarth.clear();   // else the picture would stay hidden behind it
        })) {
        return;
    }
    refreshing_ = true;
    wallpaper_->SetText(wanted);
    refreshing_ = false;
    RefreshWallpaperPage();
}

void UOSSettingsWindow::BrowseWallpaper() {
    FileDialogOptions options;
    options.title = Tr("Choose a wallpaper");
    options.parentWindow = window.get();
    UltraCanvasFileLoader::AddPictureLoadTypes(options);
    UltraCanvasFileLoader::OpenFileDialog(options, [this](DialogResult result,
                                                          const std::string& path) {
        if (result == DialogResult::OK && !path.empty() && wallpaper_) ChooseWallpaper(path);
    });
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

// ===== APPS > APPS WINDOW =====

void UOSSettingsWindow::BuildAppsWindowPage() {
    auto page = MakeScrollPage("uos-page-launcher", Tr("Apps window"),
            Tr("The launcher - the desktop's Apps window, which lists every installed "
               "application: how it shows them."));
    {
        auto card = AddGroup(*page, "uos-dt-appsdisplay-group", Tr("Layout"));
        appsDisplay_ = std::make_shared<PictureChoice>("uos-dt-appsdisplay", kThirdTile);
        appsDisplay_->SetOptions(
                {{"cards", Tr("Cards"), [] { return Pictures::AppsWindowAs(Pictures::AppsWindow::Cards); }, ""},
                 {"groups", Tr("Group boxes"), [] { return Pictures::AppsWindowAs(Pictures::AppsWindow::Groups); }, ""},
                 {"tree", Tr("Tree and list"), [] { return Pictures::AppsWindowAs(Pictures::AppsWindow::Tree); }, ""}});
        appsDisplay_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageAppsWindow, [&value](UltraDesktop::DesktopSettings& s) { s.appsDisplay = value; });
            ShowCardsUse(value);
        };
        card->AddChild(appsDisplay_);
    }
    auto pictures = AddColumns(*page, "uos-la-pictures");
    {
        // The cards' look: the sub-categories side by side under their
        // headings (classic), or each in a box of its own with its name small
        // on top.
        auto card = AddColumnGroup(*pictures, "uos-la-cardstyle-group", Tr("Card style"));
        appsCardStyle_ = std::make_shared<PictureChoice>("uos-la-cardstyle");
        appsCardStyle_->SetOptions({{"classic", Tr("Classic"), [] { return Pictures::CardStyle(false); }, ""},
                                    {"boxed", Tr("Sub-categories in boxes"), [] { return Pictures::CardStyle(true); }, ""}});
        appsCardStyle_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageAppsWindow, [&value](UltraDesktop::DesktopSettings& s) { s.appsCardStyle = value; });
        };
        card->AddChild(appsCardStyle_);
    }
    {
        // Each application's icon alone - the default - or on a plate: a
        // light rounded square behind it, white in the light look.
        auto card = AddColumnGroup(*pictures, "uos-la-iconplate-group", Tr("App icons"));
        appsIconPlate_ = std::make_shared<PictureChoice>("uos-la-iconplate");
        appsIconPlate_->SetOptions({{"alone", Tr("Icon only"), [] { return Pictures::AppIcons(false); }, ""},
                                    {"plate", Tr("On a background plate"), [] { return Pictures::AppIcons(true); }, ""}});
        appsIconPlate_->onChosen = [this](const std::string& value) {
            ChangeDesktop(kPageAppsWindow, [&value](UltraDesktop::DesktopSettings& s) { s.appsIconPlate = value == "plate"; });
        };
        card->AddChild(appsIconPlate_);
    }
    {
        // How large a card's heading - the category's name - is, when a
        // category is split into its sub-categories, and how many
        // applications Recent shows.
        auto card = AddGroup(*page, "uos-la-rows", "");
        std::vector<std::pair<std::string, std::string>> items;
        for (int size : kCardHeadingChoices) items.emplace_back(TrF("{0} px", std::to_string(size)), std::to_string(size));
        appsCardHeading_ = MakeList("uos-la-cardheading", items, [this](const std::string& value) {
            ChangeDesktop(kPageAppsWindow, [&value](UltraDesktop::DesktopSettings& s) {
                s.appsCardHeadingSize = std::atoi(value.c_str());
            });
        });
        AddRow(*card, "uos-la-cardheading-row", Tr("Card headings"), appsCardHeading_);
        items.clear();
        for (int above : kAppsSplitChoices) {
            items.emplace_back(above == 0 ? Tr("Never") : TrF("Above {0} applications", std::to_string(above)),
                               std::to_string(above));
        }
        appsSplit_ = MakeList("uos-dt-appssplit", items, [this](const std::string& value) {
            ChangeDesktop(kPageAppsWindow, [&value](UltraDesktop::DesktopSettings& s) {
                s.appsSplitAbove = std::atoi(value.c_str());
            });
        });
        AddRow(*card, "uos-dt-appssplit-row", Tr("Sub-categories"), appsSplit_);
        items.clear();
        for (int shown : kRecentShownChoices) items.emplace_back(std::to_string(shown), std::to_string(shown));
        recentShown_ = MakeList("uos-dt-recent", items, [this](const std::string& value) {
            ChangeDesktop(kPageAppsWindow, [&value](UltraDesktop::DesktopSettings& s) {
                s.recentAppsShown = std::atoi(value.c_str());
            });
        });
        AddRow(*card, "uos-dt-recent-row", Tr("Recent shows"), recentShown_);

        // The applications removed from the Apps window (its right-click
        // menu): how many, and a button that lists them all again.
        removedApps_ = MakeLabel("uos-la-removed-count", "", TextFontSize(), MutedTextColor());
        showRemovedApps_ = std::make_shared<UltraCanvasButton>("uos-la-removed-show", 0, 0, 170, 28,
                                                                Tr("Show them again"));
        showRemovedApps_->SetFontSize(TextFontSize());
        showRemovedApps_->SetOnClick([this]() {
            ChangeDesktop(kPageAppsWindow, [](UltraDesktop::DesktopSettings& s) { s.hiddenApps.clear(); });
            RefreshAppsWindowPage();
        });
        AddRow(*card, "uos-la-removed-row", Tr("Removed apps"), removedApps_, 0, showRemovedApps_);
    }

    AddStatus(page, kPageAppsWindow);
    AddNotes(page, "uos-la-note", {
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
               "within a second - an open Apps window too."),
            SettingsFileNote()});
    AddPage(kPageAppsWindow, page);
}

// The two choices about the cards are for the window that shows cards.
void UOSSettingsWindow::ShowCardsUse(const std::string& display) {
    appsCardStyle_->SetDisabled(display != "cards");
    appsCardHeading_->SetDisabled(display != "cards");
}

void UOSSettingsWindow::RefreshAppsWindowPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageAppsWindow);
    const std::string display = settings.appsDisplay == "groups" || settings.appsDisplay == "tree" ? settings.appsDisplay
                                                                                                   : "cards";
    refreshing_ = true;
    appsDisplay_->SetValue(display);
    appsCardStyle_->SetValue(settings.appsCardStyle == "boxed" ? "boxed" : "classic");
    appsIconPlate_->SetValue(settings.appsIconPlate ? "plate" : "alone");
    appsSplit_->SetSelectedIndex(NearestChoice(kAppsSplitChoices, settings.appsSplitAbove), false);
    recentShown_->SetSelectedIndex(NearestChoice(kRecentShownChoices, settings.recentAppsShown), false);
    appsCardHeading_->SetSelectedIndex(NearestChoice(kCardHeadingChoices, settings.appsCardHeadingSize), false);
    ShowCardsUse(display);
    removedApps_->SetText(settings.hiddenApps.empty()
            ? Tr("None")
            : TrN("1 application", "{n} applications", static_cast<long long>(settings.hiddenApps.size())));
    showRemovedApps_->SetDisabled(settings.hiddenApps.empty());
    refreshing_ = false;
}

// ===== APPS > STARTUP =====

void UOSSettingsWindow::BuildStartupPage() {
    auto page = MakeScrollPage("uos-page-startup", Tr("Startup"),
            Tr("What starts by itself, so that it is ready when you need it."));
    {
        // What starts with the desktop, unseen (UltraDesktop's own list):
        // ChatCube and UltraMail minimized, UltraClipboard and
        // UltraNotifications with no window, the Sticker board made ready.
        auto card = AddGroup(*page, "uos-dt-startup-group", Tr("Start with the desktop"));
        startup_.clear();
        for (const UltraDesktop::StartupProgram& program : UltraDesktop::DesktopSettings::StartupPrograms()) {
            const std::string name = program.program;
            auto box = std::make_shared<UltraCanvasCheckbox>("uos-dt-startup-" + name, 0, 0, kCardWidth - 40, 22,
                                                             UltraDesktop::StartupProgramName(program));
            box->onStateChanged = [this, name](CheckedState, CheckedState now) {
                ChangeDesktop(kPageStartup, [&](UltraDesktop::DesktopSettings& s) {
                    s.SetStartsWithDesktop(name, now == CheckedState::Checked);
                });
            };
            startup_.emplace_back(name, box);
            card->AddChild(MakeIconRow("uos-dt-startup-row-" + name,
                                       GetResourcesDir() + "media/appicon/" +
                                               (name == "StickerBoard" ? "UltraStickerboard.svg" : name + ".png"),
                                       /*line=*/false, box, UseOf(program)));
        }
    }

    std::vector<std::string> notes = {
            Tr("A program that starts with the desktop opens minimized a few seconds "
               "after it - unless it is running already - and keeps working in the "
               "background: ChatCube receives messages, UltraMail fetches mail and "
               "shows the unread count on the desktop's mail icon. The desktop's "
               "settings button offers the same choice on its right-click menu.")};

    // Only where there is a system desktop to take the place of (Windows).
    if (UltraCanvasDesktopShell::CanReplaceSystemDesktop()) {
        // Instead of Explorer where Windows can make that switch - and for
        // an account that already runs so on a Windows that cannot (Windows
        // 10, switched by an earlier version): the list shows what is true,
        // and the other two are its ways out.
        const bool instead = UltraCanvasDesktopShell::CanReplaceSystemDesktop(DesktopReplacement::Instead) ||
                             UltraCanvasDesktopShell::GetSystemDesktopReplacement() == DesktopReplacement::Instead;
        std::vector<std::pair<std::string, std::string>> items = {{Tr("The Windows desktop"), "none"},
                                                                  {Tr("UltraDesktop beside Explorer"), "beside"}};
        if (instead) items.emplace_back(Tr("UltraDesktop instead of Explorer"), "instead");
        auto card = AddGroup(*page, "uos-dt-replace-group", "");
        systemDesktop_ = MakeList("uos-dt-replace", items, [this](const std::string& value) {
            SetSystemDesktop(value == "instead" ? DesktopReplacement::Instead
                             : value == "beside" ? DesktopReplacement::Beside
                                                 : DesktopReplacement::Off);
        });
        AddRow(*card, "uos-dt-replace-row", Tr("At sign-in"), systemDesktop_, 300);
        if (!instead) {
            notes.push_back(
                Tr("At sign-in, for this account: beside Explorer, UltraDesktop starts "
                   "with the session and Explorer's taskbar hides itself, while "
                   "Explorer's tray, notifications and Start menu keep working - from "
                   "now on."));
        } else {
            notes.push_back(
                Tr("At sign-in, for this account: beside Explorer, UltraDesktop starts "
                   "with the session and Explorer's taskbar hides itself, while "
                   "Explorer's tray, notifications and Start menu keep working - from "
                   "now on. Instead of Explorer, UltraDesktop is the whole desktop from "
                   "the next sign-in: it shows the programs' tray icons and offers "
                   "sign out, restart and shut down; Explorer does not start, and with "
                   "it go the parts of Windows it hosts (the Start menu, the quick "
                   "settings, the notification centre). Should UltraDesktop fail, "
                   "Explorer starts in its place for that session."));
            notes.push_back(
                Tr("Windows' own Settings and the other Microsoft Store apps need a part "
                   "of Windows that Explorer brings up. Instead of Explorer they open on "
                   "Windows 11, which has a stand-in for it that UltraDesktop starts; on "
                   "Windows 10 they do not open - use the Control Panel there, or "
                   "UltraDesktop beside Explorer."));
        }
        notes.push_back(
            Tr("\"The Windows desktop\", or \"Switch back to the Windows desktop\" on "
               "the desktop's settings button, brings Explorer back at once. If the "
               "desktop ever does not respond: Ctrl+Shift+Esc, \"Run new task\", "
               "UltraDesktop --restore-desktop."));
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

    AddStatus(page, kPageStartup);
    notes.push_back(SettingsFileNote());
    AddNotes(page, "uos-startup-note", notes);
    AddPage(kPageStartup, page);
}

void UOSSettingsWindow::RefreshStartupPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageStartup);
    refreshing_ = true;
    for (auto& [program, box] : startup_) box->SetChecked(settings.StartsWithDesktop(program));
    refreshing_ = false;
    ShowSystemDesktop();
}

// The choice shows what is true, not what was asked for.
void UOSSettingsWindow::ShowSystemDesktop() {
    if (!systemDesktop_) return;
    const DesktopReplacement mode = UltraCanvasDesktopShell::GetSystemDesktopReplacement();
    refreshing_ = true;
    systemDesktop_->SetSelectedIndex(mode == DesktopReplacement::Instead ? 2
                                     : mode == DesktopReplacement::Beside ? 1 : 0,
                                     false);
    refreshing_ = false;
}

void UOSSettingsWindow::SetSystemDesktop(DesktopReplacement how) {
    std::string error;
    std::string status;
    const std::string program = UltraCanvasDesktopShell::FindProgram("UltraDesktop");
    if (how == DesktopReplacement::Beside) {
        if (UltraCanvasDesktopShell::ReplaceSystemDesktop(program, {"--session"}, &error, how)) {
            status = Tr("UltraDesktop is the desktop now and at every sign-in; Explorer's taskbar hides itself.");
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
        ShowSystemDesktop();
    }
    ShowStatus(kPageStartup, status);
}

// ===== FILES > FILE MANAGER =====

void UOSSettingsWindow::BuildFilerPage() {
    auto page = MakeScrollPage("uos-page-filer", Tr("File manager"),
            Tr("What the folder buttons and the RAM disc button of the desktop open."));
    auto card = AddGroup(*page, "uos-dt-filer-group", "");
    // A text field is written when it is left or Return is pressed - not per
    // keystroke, which would rebuild the desktop for every letter.
    const auto field = [&](std::shared_ptr<UltraCanvasTextInput>& input, const std::string& id,
                           const std::string& caption, std::function<void(const std::string&)> write) {
        input = std::make_shared<UltraCanvasTextInput>(id, 0, 0, kFieldWidth, 28);
        input->onEnterPressed = [write](const std::string& text) {
            write(text);
            return true;
        };
        input->onFocusLost = [write, raw = input.get()]() { write(raw->GetText()); };
        AddRow(*card, id + "-row", caption, input, 340);
    };
    field(filer_, "uos-dt-filer", Tr("File manager"), [this](const std::string& text) {
        if (text.empty()) return;   // there is always one
        ChangeDesktop(kPageFiler, [&text](UltraDesktop::DesktopSettings& s) { s.filerProgram = text; });
    });
    field(ramDisc_, "uos-dt-ramdisc", Tr("RAM disc"), [this](const std::string& text) {
        ChangeDesktop(kPageFiler, [&text](UltraDesktop::DesktopSettings& s) { s.ramDiscPath = text; });
    });
    ramDisc_->SetPlaceholder(Tr("None: no RAM disc button"));
    AddStatus(page, kPageFiler);
    AddNotes(page, "uos-filer-note", {
            Tr("\"ultrafiler\": UltraFiler shows its RAM disc, or offers to make one. A folder: that folder opens. Empty: no RAM disc button."),
            SavedAtOnceNote(), SettingsFileNote()});
    AddPage(kPageFiler, page);
}

void UOSSettingsWindow::RefreshFilerPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPageFiler);
    refreshing_ = true;
    filer_->SetText(settings.filerProgram);
    ramDisc_->SetText(settings.ramDiscPath);
    refreshing_ = false;
}

// ===== POWER =====

void UOSSettingsWindow::BuildPowerPage() {
    auto page = MakeScrollPage("uos-page-power", Tr("Power"),
            Tr("When the desktop warns that the battery runs low, and what it does while nobody is "
               "at the computer."));
    {
        // The desktop says so when the battery, not charging, has fallen to
        // the first level, and again - until closed - at the second. Each at
        // one of a few levels, or off; the items are filled in
        // RefreshPowerPage, with the level the settings hold.
        auto card = AddGroup(*page, "uos-dt-battery-warnings", Tr("Battery warnings"));
        batteryGauge_ = std::make_shared<UltraCanvasImageElement>("uos-dt-battery-gauge", 0, 0, 300, 74);
        batteryGauge_->SetFitMode(ImageFitMode::Contain);
        batteryGauge_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
        card->AddChild(batteryGauge_);
        SettingsPageKit::FollowKitLook(batteryGauge_, [this](UltraCanvasUIElement&) { ShowBatteryGauge(); });
        batteryLow_ = MakeList("uos-dt-battery-low", {}, [this](const std::string& value) {
            ChangePower([&value](UltraDesktop::DesktopSettings& s) { s.batteryLowPercent = std::atoi(value.c_str()); });
        });
        AddRow(*card, "uos-dt-battery-low-row", Tr("First battery warning"), batteryLow_, kNumberWidth);
        batteryCritical_ = MakeList("uos-dt-battery-critical", {}, [this](const std::string& value) {
            ChangePower([&value](UltraDesktop::DesktopSettings& s) { s.batteryCriticalPercent = std::atoi(value.c_str()); });
        });
        AddRow(*card, "uos-dt-battery-critical-row", Tr("Second battery warning"), batteryCritical_, kNumberWidth);
    }
    {
        // When the desktop dims the screen and when it suspends the computer,
        // on the battery and on mains power. Each after one of a few times, or
        // never. Where something else does this already - another desktop's
        // power manager, Windows, macOS - the desktop leaves it alone, and the
        // page says so.
        auto card = AddGroup(*page, "uos-dt-idle", Tr("While nobody is at the computer"));
        std::string powerManager;
        if (UltraCanvasSystemPower::HasSystemPowerManager(&powerManager)) {
            card->AddChild(MakeText("uos-dt-idle-managed",
                    TrF("Not used in this session: {0} dims the screen and suspends the computer itself.", powerManager),
                    kCardWidth, NoteFontSize(), NoteTextColor()));
        }
        idleDim_ = MakeList("uos-dt-idle-dim", {}, [this](const std::string& value) {
            ChangePower([&value](UltraDesktop::DesktopSettings& s) { s.idleDimMinutes = std::atoi(value.c_str()); });
        });
        AddRow(*card, "uos-dt-idle-dim-row", Tr("Dim the screen after"), idleDim_, kNumberWidth);
        idleSuspendBattery_ = MakeList("uos-dt-idle-suspend-battery", {}, [this](const std::string& value) {
            ChangePower([&value](UltraDesktop::DesktopSettings& s) { s.idleSuspendBatteryMinutes = std::atoi(value.c_str()); });
        });
        AddRow(*card, "uos-dt-idle-suspend-battery-row", Tr("Suspend on battery after"), idleSuspendBattery_, kNumberWidth);
        idleSuspendMains_ = MakeList("uos-dt-idle-suspend-mains", {}, [this](const std::string& value) {
            ChangePower([&value](UltraDesktop::DesktopSettings& s) { s.idleSuspendMainsMinutes = std::atoi(value.c_str()); });
        });
        AddRow(*card, "uos-dt-idle-suspend-mains-row", Tr("Suspend on mains power after"), idleSuspendMains_, kNumberWidth);
    }
    AddStatus(page, kPagePower);
    AddNotes(page, "uos-power-note", {SavedAtOnceNote(), SettingsFileNote()});
    AddPage(kPagePower, page);
}

void UOSSettingsWindow::ChangePower(const std::function<void(UltraDesktop::DesktopSettings&)>& change) {
    const bool saved = ChangeDesktop(kPagePower, [&change](UltraDesktop::DesktopSettings& s) {
        change(s);
        // The second level is below the first, the screen dims before it suspends.
        UltraDesktop::SanitizeBatteryLevels(s.batteryLowPercent, s.batteryCriticalPercent);
        UltraDesktop::SanitizeIdleMinutes(s.idleDimMinutes, s.idleSuspendBatteryMinutes, s.idleSuspendMainsMinutes);
    });
    if (saved) RefreshPowerPage();   // which may have moved the other one
}

void UOSSettingsWindow::ShowBatteryGauge() {
    const std::string svg = Pictures::BatteryLevels(batteryLowShown_, batteryCriticalShown_);
    batteryGauge_->LoadFromImage(UCImage::LoadFromMemory(reinterpret_cast<const uint8_t*>(svg.data()), svg.size()));
}

void UOSSettingsWindow::RefreshPowerPage() {
    const UltraDesktop::DesktopSettings settings = ReadDesktop(kPagePower);
    // "Off" or "Never", the values offered and - between them, where it
    // belongs - one written into the file by hand.
    const auto fill = [](UltraCanvasDropdown& list, const int* offered, size_t count, int current, bool percent) {
        std::vector<int> values(offered, offered + count);
        if (current > 0 && std::find(values.begin(), values.end(), current) == values.end()) values.push_back(current);
        std::sort(values.begin(), values.end());
        list.ClearItems();
        list.AddItem(percent ? Tr("Off") : Tr("Never"), "0");
        int index = 0;
        for (size_t i = 0; i < values.size(); ++i) {
            list.AddItem(percent ? TrF("At {0}%", values[i]) : TrF("{0} min", values[i]), std::to_string(values[i]));
            if (values[i] == current) index = static_cast<int>(i) + 1;
        }
        list.SetSelectedIndex(index, false);
    };
    refreshing_ = true;
    fill(*batteryLow_, UltraDesktop::kBatteryLowLevels, std::size(UltraDesktop::kBatteryLowLevels),
         settings.batteryLowPercent, true);
    fill(*batteryCritical_, UltraDesktop::kBatteryCriticalLevels, std::size(UltraDesktop::kBatteryCriticalLevels),
         settings.batteryCriticalPercent, true);
    fill(*idleDim_, UltraDesktop::kIdleDimMinutes, std::size(UltraDesktop::kIdleDimMinutes), settings.idleDimMinutes, false);
    fill(*idleSuspendBattery_, UltraDesktop::kIdleSuspendMinutes, std::size(UltraDesktop::kIdleSuspendMinutes),
         settings.idleSuspendBatteryMinutes, false);
    fill(*idleSuspendMains_, UltraDesktop::kIdleSuspendMinutes, std::size(UltraDesktop::kIdleSuspendMinutes),
         settings.idleSuspendMainsMinutes, false);
    refreshing_ = false;
    batteryLowShown_ = settings.batteryLowPercent;
    batteryCriticalShown_ = settings.batteryCriticalPercent;
    ShowBatteryGauge();
}

// ===== FILES > FILE DIALOGS =====

void UOSSettingsWindow::BuildLastFolderPage() {
    auto page = std::make_shared<UltraCanvasContainer>("uos-page-last-folder");
    page->layout.SetFlexColumn().SetFlexGap(0)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto title = MakeLabel("uos-lf-title", Tr("File dialogs"), TitleFontSize());
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText("uos-lf-caption",
            Tr("Where the file dialog of an application opens when the application "
            "does not ask for a folder itself - \"Attach file\" in UltraMail, for "
            "one."));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    // ----- the choice -----
    auto card = AddGroup(*page, "uos-lf-mode-group", Tr("Last used folder"));
    lastFolderMode_ = std::make_shared<PictureChoice>("uos-lf-mode", kThirdTile);
    lastFolderMode_->SetOptions({{"global", Tr("One common folder"), [] { return Pictures::LastFolder(false); }, ""},
                                 {"individual", Tr("Their own folders"), [] { return Pictures::LastFolder(true); }, ""}});
    lastFolderMode_->onChosen = [this](const std::string& value) { SetMode(value == "individual"); };
    card->AddChild(lastFolderMode_);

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
    lastFolderMode_->SetValue(individual ? "individual" : "global");
    if (tableNote_) {
        tableNote_->SetText(individual
                ? Tr("Choose for each application whether it shares the common folder "
                     "(Global) or keeps its own (Individual):")
                : Tr("Every application shares the common folder. Choose \"Their own "
                     "folders\" above to set this per application."));
    }
    for (auto& [name, row] : rows_) {
        const std::string folder = settings.LastFolderFor(name);
        row.folder->SetText(folder.empty() ? Tr("(not used yet)") : folder);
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

    auto card = AddGroup(*page, "uos-em-style-group", "");
    emojiStyle_ = std::make_shared<PictureChoice>("uos-em-style", kThirdTile);
    emojiStyle_->SetOptions(
            {{"colour", Tr("Colour"), [] { return Pictures::Emoji(Pictures::EmojiAs::Colour); }, ""},
             {"monochrome", Tr("Black and white"), [] { return Pictures::Emoji(Pictures::EmojiAs::Monochrome); }, ""},
             {"system", Tr("System"), [] { return Pictures::Emoji(Pictures::EmojiAs::System); }, ""}});
    emojiStyle_->onChosen = [this](const std::string& value) {
        EmojiSettings settings;
        settings.style = value == "monochrome" ? EmojiStyle::Monochrome
                       : value == "system"     ? EmojiStyle::System
                                               : EmojiStyle::Colour;
        if (emojiStatus_) {
            emojiStatus_->SetText(settings.Save()
                    ? Tr("Saved. Applications started from now on draw emoji this way.")
                    : TrF("Could not write {0}.", PathToUtf8(EmojiSettings::FilePath())));
        }
    };
    card->AddChild(emojiStyle_);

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
    emojiStyle_->SetValue(style == EmojiStyle::Monochrome ? "monochrome" : style == EmojiStyle::System ? "system" : "colour");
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
    // The words in the file, in the order the page offers them.
    const char* const kBarWidths[3] = {"slim", "normal", "wide"};
    const char* const kBarShows[3] = {"always", "pointing", "system"};
    const char* const kCorners[3] = {"square", "soft", "round"};

    // The name of a colour in the person's language; "" for one of their own.
    std::string AccentName(const std::string& accent) {
        if (accent == "system") return Tr("System");
        for (const AccentChoice& choice : kAccents) {
            if (accent == choice.hex) return Tr(choice.name);
        }
        return "";
    }
}

void UOSSettingsWindow::BuildLookPage() {
    auto page = MakeScrollPage("uos-page-look", Tr("Look"),
            Tr("The look every application takes: light or dark, the accent colour, the "
               "font and its size, the text scale, high contrast and the scrollbars. System follows the "
               "computer's own setting; a choice here overrules it for every application "
               "at once, and a running application follows within a moment."));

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

    {
        auto card = AddGroup(*page, "uos-look-look-group", "");
        look_ = std::make_shared<PictureChoice>("uos-look-look", kThirdTile);
        look_->SetOptions({{"system", Tr("System"), [] { return Pictures::Look(Pictures::LookOf::System); }, ""},
                           {"light", Tr("Light"), [] { return Pictures::Look(Pictures::LookOf::Light); }, ""},
                           {"dark", Tr("Dark"), [] { return Pictures::Look(Pictures::LookOf::Dark); }, ""}});
        look_->onChosen = [this](const std::string&) { SaveLook(); };
        card->AddChild(look_);
    }
    {
        // The accent: the computer's own (the swatch half light, half dark),
        // one of ours, or any colour by its number. The field is what is
        // written, empty for the computer's.
        auto card = AddGroup(*page, "uos-look-accent-group", Tr("Accent"));
        auto row = std::make_shared<UltraCanvasContainer>("uos-look-accent-row");
        row->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        accent_ = std::make_shared<UltraCanvasColorSwatchBar>("uos-look-accent", 0, 0, 0, 0);
        {
            ColorSwatchBarStyle& style = accent_->GetStyle();
            style.swatchSize = style.minSwatchSize = 28.0f;
            style.cornerRadius = 14.0f;
            style.spacing = 8.0f;
            style.padding = 2.0f;
            style.selectedBorderWidth = 3.0f;
        }
        // The chosen one's ring in the colour of the text: in the accent's, as
        // elsewhere, it could not be seen around that very colour.
        const auto ringed = [](UltraCanvasUIElement& e) {
            static_cast<UltraCanvasColorSwatchBar&>(e).GetStyle().selectedBorder = TextColor();
        };
        ringed(*accent_);
        SettingsPageKit::FollowKitLook(accent_, ringed);
        std::vector<Color> colors;
        for (const AccentChoice& choice : kAccents) {
            Color color;
            ColorFromHex(choice.hex, color);
            colors.push_back(color);
        }
        accent_->SetColors(colors);
        accent_->SetShowAutoEntry(true);
        accent_->SetElementSize(Size2Df(accent_->GetPreferredWidth(), 32.0f));
        accent_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        accent_->onAutoSelected = [this]() {
            accentHex_->SetText("");
            SaveLook();
        };
        accent_->onColorSelected = [this](const Color& color) {
            accentHex_->SetText(HexOfColor(color));
            SaveLook();
        };
        row->AddChild(accent_);
        accentName_ = MakeLabel("uos-look-accent-name", "");
        accentName_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        accentName_->size.width = CSSLayout::Dimension::Px(0);
        row->AddChild(accentName_);
        accentHex_ = std::make_shared<UltraCanvasTextInput>("uos-look-accent-hex", 0, 0, 110, 28);
        accentHex_->SetPlaceholder("#rrggbb");
        accentHex_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        accentHex_->onEnterPressed = [this](const std::string&) { if (!refreshing_) SaveLook(); return true; };
        accentHex_->onFocusLost = [this]() { if (!refreshing_) SaveLook(); };
        row->AddChild(accentHex_);
        card->AddChild(row);
    }

    auto text = AddGroup(*page, "uos-look-text-group", Tr("Text"));
    font_ = dropdown("uos-look-font", kFieldWidth);
    font_->AddItem(DropdownItem(Tr("System")));
    fontFamilies_ = GetInstalledFontFamilies();
    std::sort(fontFamilies_.begin(), fontFamilies_.end());
    for (const std::string& family : fontFamilies_) {
        DropdownItem item(family);
        item.fontFamily = family;   // each family shown in itself
        font_->AddItem(item);
    }
    fontSize_ = dropdown("uos-look-size", kNumberWidth);
    fontSize_->AddItem(DropdownItem(Tr("System")));
    for (double size : kFontSizes) {
        char points[16];
        std::snprintf(points, sizeof(points), "%g pt", size);
        fontSize_->AddItem(DropdownItem(points));
    }
    AddRow(*text, "uos-look-font-row", Tr("Font"), font_, kFieldWidth, fontSize_);
    scale_ = dropdown("uos-look-scale", kNumberWidth);
    for (int percent : kScales) scale_->AddItem(DropdownItem(std::to_string(percent) + " %"));
    AddRow(*text, "uos-look-scale-row", Tr("Text scale"), scale_, kNumberWidth);
    contrast_ = segmented("uos-look-contrast", {Tr("System"), Tr("High"), Tr("Normal")}, 300);
    AddRow(*text, "uos-look-contrast-row", Tr("Contrast"), contrast_, 300);
    lightText_ = segmented("uos-look-lighttext", {Tr("Firm"), Tr("Plain")}, 200);
    AddRow(*text, "uos-look-lighttext-row", Tr("Light text"), lightText_, 200);

    auto shape = AddGroup(*page, "uos-look-shape-group", Tr("Shape"));
    barWidth_ = segmented("uos-look-bar-width", {Tr("Slim"), Tr("Normal"), Tr("Wide")}, 300);
    AddRow(*shape, "uos-look-bar-width-row", Tr("Scrollbars"), barWidth_, 300);
    barShow_ = dropdown("uos-look-bar-show", 300);
    barShow_->AddItem(DropdownItem(Tr("Always")));
    barShow_->AddItem(DropdownItem(Tr("While pointing at the view")));
    barShow_->AddItem(DropdownItem(Tr("System")));
    AddRow(*shape, "uos-look-bar-show-row", Tr("Show scrollbars"), barShow_, 300);
    corners_ = segmented("uos-look-corners", {Tr("Square"), Tr("Soft"), Tr("Round")}, 300);
    AddRow(*shape, "uos-look-corners-row", Tr("Corners"), corners_, 300);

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
    // The names of the accent colours: a list too long for its four rows.
    previewList_ = std::make_shared<UltraCanvasListView>("uos-look-preview-list", 0, 0, 240, 100);
    auto names = std::make_shared<UltraCanvasSimpleListModel>();
    for (const AccentChoice& choice : kAccents) names->AddItem(Tr(choice.name));
    previewList_->SetModel(names);
    previewList_->SetRowHeight(24);
    previewList_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    lookPreview_->AddChild(previewList_);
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
            Tr("Scrollbars shown only while pointing appear when the pointer is over a view and "
               "while it scrolls; System does as this computer does. The corners shape the "
               "scrollbars' ends for now; buttons and fields keep theirs."),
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
    look_->SetValue(s.look == "light" || s.look == "dark" ? s.look : "system");
    ShowAccent(s.accent);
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
    const auto place = [](const char* const (&words)[3], const std::string& word, int standard) {
        for (int i = 0; i < 3; ++i) {
            if (word == words[i]) return i;
        }
        return standard;
    };
    barWidth_->SetSelectedIndex(place(kBarWidths, s.scrollbar, 1));
    barShow_->SetSelectedIndex(place(kBarShows, s.scrollbarShow, 0));
    corners_->SetSelectedIndex(place(kCorners, s.corners, 1));
    refreshing_ = false;
    RefreshLookPreview();
}

void UOSSettingsWindow::ShowAccent(const std::string& accent) {
    Color color;
    if (accent == "system") {
        accent_->SelectAuto();
    } else if (ColorFromHex(accent, color)) {
        accent_->SelectColor(color);   // none of them for one of the person's own
    } else {
        accent_->ClearSelection();
    }
    accentName_->SetText(AccentName(accent));
    accentHex_->SetText(accent == "system" ? std::string() : accent);
}

void UOSSettingsWindow::SaveLook() {
    if (!look_) return;
    // Over what the file says: lines of a later version stay in it.
    AppearanceSettings s = AppearanceSettings::Load();
    s.look = look_->GetValue();
    Color accent;
    s.accent = ColorFromHex(accentHex_->GetText(), accent) ? HexOfColor(accent) : "system";
    const int font = font_->GetSelectedIndex();
    s.font = font >= 1 && font <= static_cast<int>(fontFamilies_.size()) ? fontFamilies_[static_cast<size_t>(font - 1)] : "system";
    const int size = fontSize_->GetSelectedIndex();
    s.fontSize = size >= 1 && size <= static_cast<int>(std::size(kFontSizes)) ? kFontSizes[size - 1] : 0.0;
    const int scale = scale_->GetSelectedIndex();
    s.scale = scale >= 0 && scale < static_cast<int>(std::size(kScales)) ? kScales[scale] / 100.0 : 1.0;
    const int contrast = contrast_->GetSelectedIndex();
    s.contrast = contrast == 1 ? "high" : contrast == 2 ? "normal" : "system";
    s.lightText = lightText_->GetSelectedIndex() == 1 ? "plain" : "firm";
    // A line the file does not have is written when it says something else
    // than what holds without it.
    const auto take = [](std::string& line, const char* const (&words)[3], int chosen, int standard) {
        if (chosen < 0 || chosen > 2 || (line.empty() && chosen == standard)) return;
        line = words[chosen];
    };
    take(s.scrollbar, kBarWidths, barWidth_->GetSelectedIndex(), 1);
    take(s.scrollbarShow, kBarShows, barShow_->GetSelectedIndex(), 0);
    take(s.corners, kCorners, corners_->GetSelectedIndex(), 1);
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
    ShowAccent(s.accent);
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
    ListViewStyle list = ListViewStyle::FromTheme(theme, previewList_->GetStyle());
    list.scrollbarStyle = list.scrollbarStyle.WithShape(theme.shape.scrollbar);
    previewList_->SetStyle(list);
    previewList_->SetBackgroundColor(list.backgroundColor);
    previewList_->SetBorders(1, theme.roles.lineStrong);
    lookPreview_->RequestRedraw();
}

// ===== NOTIFICATIONS =====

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

// ===== NETWORK > TRUSTED CERTIFICATES =====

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
        row.name->SetText(certificate.name.empty() ? Tr("(name not known)") : certificate.name);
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
                ? TrF("Forgot the key of {0}; it is learned again the next time the device is reached.", device)
                : TrF("Could not forget the key of {0}: {1} could not be written.", device,
                      PathToUtf8(IODeviceTrustedCertificatesFile())));
    }
}

} // namespace UOSSettings

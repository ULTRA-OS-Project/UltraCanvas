// Apps/UOSSettings/ui/UOSSettingsWindow.h
// The UOS-Settings window, laid out like UltraFiler's settings: a tree of
// settings pages on the left, the selected page on the right, a Close button
// in the bar at the foot. Every change is written at once - there is no
// Apply - and takes effect the next time an application opens the setting.
//
// Pages:
//   Desktop
//       UltraDesktop's settings: each screen's layout and where its taskbar
//       and toolbar are - with more than one screen, for the one chosen in a
//       picture of them all - the wallpaper, the RAM disc, the file manager,
//       the number of virtual desktops. Written to UltraDesktop's own
//       settings file, which the running desktop watches and follows within
//       a second.
//   Desktop > Widgets
//       The desktop's weather and widget board: the weather beside the clock,
//       its place (found by name through Open-Meteo), °C or °F, how often the
//       widgets read their sources, and where share prices come from - Yahoo
//       Finance (no key) or Finnhub, whose key is kept in an encrypted vault.
//   Handling > Taskbar
//       The running applications' icons: all on every taskbar, or on each its
//       own screen's; and their order - the one used last first (on top or at
//       the bottom of an upright bar, on the right or the left of a lying
//       one), or as they are dragged.
//   Launcher > Display
//       The desktop's Apps window, which lists every installed application:
//       as group boxes, cards or a tree beside a list; when a category is
//       split into its sub-categories; how many applications Recent shows;
//       and whether each icon stands alone (the default) or on a background
//       plate. In UltraDesktop's settings file, as the Desktop page's.
//   File dialogs > Last used folder
//       One folder for every application (Global) or one per application
//       (Individual); under Individual a table lists the applications, each
//       with its own Global | Individual switch and the folder it opens in.
//   Appearance > Emoji
//       Which emoji every application draws: the bundled colour font (Noto
//       Color Emoji), the bundled black-and-white one (Noto Emoji), or the
//       system's own. Written to Emoji.conf (UltraCanvasEmojiSettings.h);
//       applications started after the change use it.
//   Notifications > Registrations
//       What Windows keeps for each application whose notifications were
//       shown as toasts: its name and icon, and the program a click starts
//       (UltraCanvasNotificationActivation.h). Remove all takes it out - what
//       the installer's uninstaller does, for a folder unpacked from the ZIP,
//       which has none. Also `UOS-Settings --remove-notification-registrations`.
//   Devices > Trusted certificates
//       The network scanners and printers whose self-signed certificate was
//       trusted on first use (UltraCanvasIODeviceTlsTrust.h), each with a
//       Forget button for a device that was reset or replaced and now
//       presents a new certificate.
//
// Version: 0.28.1 - ShowLiveEarthUse
// Version: 0.28.0 - Desktop: the wallpaper's size, a live picture of the Earth, how often and how large
// Version: 0.27.0 - traffic_, trafficIcons_ removed
// Version: 0.26.0 - Handling > Taskbar: which applications each taskbar shows (appsShown_)
// Version: 0.25.0 - Desktop: the screens' picture and each screen's own layout, taskbar and toolbar
//                  (screenTiles_, screen_, barEdge_, toolbarEdge_); Handling > Taskbar
//                  (BuildHandlingPage, appOrder_)
// Version: 0.24.0 - Launcher > Display: Removed apps - how many, and Show them again
//                  (removedApps_, showRemovedApps_)
// Version: 0.23.0 - Launcher > Display: the cards' style and heading size (appsCardStyle_,
//                  appsCardHeading_)
// Version: 0.22.0 - Desktop: when the screen is dimmed and the computer suspended while nobody
//                  is at it (idleDim_, idleSuspendBattery_, idleSuspendMains_)
// Version: 0.21.0 - Desktop: the battery warnings' levels (batteryLow_, batteryCritical_)
// Version: 0.20.0 - Launcher > Display (BuildLauncherPage): the Apps window's rows, moved
//                  from Desktop, and App icons (appsIconPlate_)
// Version: 0.19.0 - Desktop > Widgets (BuildWidgetsPage): the weather's place, units and
//                  refresh, the stocks source and the Finnhub key
// Version: 0.18.0 - Desktop > Traffic graph (traffic_)
// Version: 0.17.0 - Desktop > Layout (layoutTiles_, layout_, ShowChosenLayout)
// Version: 0.16.0 - Language > Formats (formats_, formatsExample_, ShowFormatsExample)
// Version: 0.15.0 - Language > Translations moved out: the localisation editor is
//                  UOS-Localisation, started from the Language page
// Version: 0.14.0 - Appearance > Look: the look, accent, font, size, scale and contrast every application
//                  takes (Appearance.conf), with a preview strip that is the theme
// Version: 0.10.0 - built on the framework's UltraCanvasSettingsPageKit: the window, the
//                  tree, the bottom bar and the page switching are the kit's; nothing
//                  changes on screen
// Version: 0.9.0 - Language > Translations: the localisation editor (UltraCanvasLocalisationEditor)
// Version: 0.8.0 - the Language page
// Version: 0.7.0 - Desktop: the Apps window (view, sub-categories, Recent)
// Version: 0.6.0 - Desktop: the programs that start with the desktop
// Version: 0.5.0 - Notifications > Registrations: the applications' Windows
//                  notification registrations, listed and removed
// Version: 0.4.0 - Appearance > Emoji: colour, black and white, or the system's
// Version: 0.3.0 - Desktop: at sign-in the Windows desktop, UltraDesktop
//                  beside Explorer, or UltraDesktop instead of Explorer
// Version: 0.2.0 - Desktop: UltraDesktop in place of the Windows desktop
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasSettingsPageKit.h"   // the window, the tree of pages, the page look
#include "UltraCanvasWindow.h"   // UltraCanvasWindow is a per-platform typedef
#include "UltraDesktopPanelWork.h"     // Apps/UltraDesktop: the place search and the key, off the UI thread
#include "UltraDesktopSettings.h"      // Apps/UltraDesktop: ScreenBars
#include "UltraDesktopWidgetFeeds.h"   // Apps/UltraDesktop: WeatherPlace
#include "UltraCanvasDesktopShell.h"   // DesktopScreenInfo, DesktopReplacement

#include <functional>
#include <map>
#include <vector>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasContainer;
    class UltraCanvasTreeView;
    class UltraCanvasSegmentedControl;
    class UltraCanvasImageElement;
    class UltraCanvasLabel;
    class UltraCanvasDropdown;
    class UltraCanvasCheckbox;
    class UltraCanvasTextInput;
    class UltraCanvasButton;
}

namespace UOSSettings {

// The framework's settings window (UltraCanvasSettingsPageKit): the tree
// of pages, the page area, the bottom bar and the page switching are its;
// this class adds the ULTRA OS logo over the tree and the pages.
class UOSSettingsWindow : public UltraCanvas::SettingsPageKit::UltraCanvasSettingsWindow {
public:
    explicit UOSSettingsWindow(std::string version);
    ~UOSSettingsWindow();

    bool Create();
    void Show();
    // Shows the page `pageId` ("desktop/info-bar") - `UOS-Settings --page`,
    // also when a later start hands it over. An unknown id is ignored.
    void ShowSettingsPage(const std::string& pageId);

    // The window was closed.

private:
    void BuildDesktopPage();
    // Re-reads the desktop's settings file into the page's fields.
    void RefreshDesktopPage();
    // Writes the page's fields to the desktop's settings file (only those -
    // the sticky notes in it are UltraDesktop's).
    void SaveDesktopPage();
    void BrowseWallpaper();
    // The wallpaper's size as the background is really shown, and the rows
    // without a use while it is what it is (the live Earth, or none) greyed.
    void ShowLiveEarthUse(const UltraDesktop::DesktopSettings& settings);
    // The desktop's screens as they are now: the picture of them, made anew
    // only when a screen came, went or moved.
    void RefreshScreens(const UltraDesktop::DesktopSettings& settings);
    // The bars in the picture, and the chosen screen's in the rows under it.
    void ShowScreenBars(const UltraDesktop::DesktopSettings& settings);
    void ChooseScreen(const std::string& screen);
    // Changes the chosen screen's bars in the desktop's settings file.
    void ChangeScreenBars(const std::function<void(UltraDesktop::ScreenBars&)>& change);
    // Handling > Taskbar: the order of the running applications' icons,
    // written to the desktop's settings file.
    void BuildHandlingPage();
    void RefreshHandlingPage();
    void SaveHandlingPage();
    // Desktop > Info bar: a tick box per icon of the desktop's info panel
    // (DesktopSettings::InfoItems), written to the desktop's settings file.
    void BuildInfoBarPage();
    void RefreshInfoBarPage();
    void SaveInfoBarPage();
    // Launcher > Display: the Apps window's display, sub-categories, Recent
    // count and icon plate, written to the desktop's settings file.
    void BuildLauncherPage();
    void RefreshLauncherPage();
    void SaveLauncherPage();
    // Desktop > Widgets: the desktop's weather and widget board, written to
    // its settings file; the Finnhub key to the widgets' vault
    // (UltraDesktop::SaveStocksKey), on a worker thread.
    void BuildWidgetsPage();
    void RefreshWidgetsPage();
    void SaveWidgetsPage();
    void SearchWidgetPlace();
    void ChooseWidgetPlace(int index);
    void StoreStocksKey(const std::string& key);
    // On Windows, what the sign-in starts: the Windows desktop (the way
    // back: a desktop the sign-in started closes), UltraDesktop beside
    // Explorer (switched over and started now), or UltraDesktop instead of
    // Explorer (from the next sign-in).
    void SetSystemDesktop(UltraCanvas::DesktopReplacement how);
    void BuildLastFolderPage();
    // Re-reads FileDialog.conf and fills the switch and the table from it.
    void RefreshLastFolderPage();
    void SetMode(bool individual);
    void SetAppScope(const std::string& appName, bool individual);
    void BuildLanguagePage();
    // Re-reads the folders into the editor's pickers and the translator's name.
    void OpenTranslationEditor();   // starts UOS-Localisation
    void BuildEmojiPage();
    // Re-reads Emoji.conf into the page's switch.
    void RefreshLanguagePage();
    void RefreshEmojiPage();
    // Appearance > Look: Appearance.conf, the look every application takes.
    void BuildLookPage();
    // Re-reads Appearance.conf into the page's controls and the preview.
    void RefreshLookPage();
    // Writes the controls to Appearance.conf and restyles the preview.
    void SaveLook();
    void RefreshLookPreview();
    void BuildNotificationsPage();
    // Re-reads the registrations into the page's table.
    void RefreshNotificationsPage();
    void RemoveNotificationRegistrations();
    void BuildCertificatesPage();
    // Re-reads DeviceCertificates.conf and shows a row per device in it.
    void RefreshCertificatesPage();
    void ForgetCertificate(const std::string& address);

    std::string version_;

    // ----- Desktop -----
    // The screens of the desktop, the main one first. Only with more than one
    // there is a picture of them, a button for each.
    struct ScreenTile {
        std::string key;   // ScreenBars::screen, "" for the main one
        UltraCanvas::DesktopScreenInfo area;
        std::shared_ptr<UltraCanvas::UltraCanvasButton> button;
        int screenHeight = 0;   // of its picture, without the stand or the keyboard under it
    };
    std::vector<ScreenTile> screenTiles_;
    std::string screen_;   // the chosen one's key: whose bars the tiles and rows below show
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> screensBox_;       // hidden with a single screen
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> screensPicture_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> screenName_;           // the chosen one's
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> allScreens_;           // over the rows that are for every screen
    // With a single screen, in place of the picture of them all: what it is.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> onlyScreen_;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> onlyScreenPicture_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> onlyScreenName_;
    // The layout tiles (id, button).
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvas::UltraCanvasButton>>> layoutTiles_;
    // Where the taskbar and the toolbar are, or "off": the places the
    // chosen screen's layout has.
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> barEdge_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> toolbarEdge_;
    // Handling > Taskbar.
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appsShown_;            // all / the taskbar's own screen's
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appOrder_;             // automatic / manual
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appOrderVertical_;     // last on top / on bottom
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appOrderHorizontal_;   // last on the right / the left
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> handlingStatus_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> theme_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> dropFiles_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> battery_;   // the percentage badge or the icon only
    // The battery warnings' levels, or off (DesktopSettings::batteryLowPercent / batteryCriticalPercent).
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> batteryLow_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> batteryCritical_;
    // After how many minutes without input the screen is dimmed and the computer suspended, or never
    // (DesktopSettings::idleDimMinutes / idleSuspendBatteryMinutes / idleSuspendMainsMinutes).
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> idleDim_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> idleSuspendBattery_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> idleSuspendMains_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> wallpaper_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> wallpaperFit_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> liveEarth_;        // these three only with a network
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> liveEarthEvery_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> liveEarthSize_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> ramDisc_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> filer_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> desktops_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> toolApps_;   // toolAppsOnTaskbar
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> toolOrder_;  // toolOrder: by use / fixed
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> boardDisplay_;  // Sticker board: text / thumbnail / row
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> boardPreview_;  // Sticker board: hover preview size
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> systemDesktop_;   // only where the platform has the switch
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> desktopStatus_;
    // "Start with the desktop": one per DesktopSettings::StartupPrograms(),
    // with the program's name.
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>>> startup_;
    // Desktop > Info bar: one per DesktopSettings::InfoItems(), by its id.
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>>> infoItems_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> infoBarStatus_;
    // Launcher > Display.
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appsDisplay_;  // the Apps window: group boxes, cards or a tree
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appsSplit_;    // split a category above N
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> recentShown_;  // Recent's count
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> appsIconPlate_; // each icon on a background plate
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appsCardStyle_;   // the cards: classic or boxed sub-categories
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appsCardHeading_; // the cards' heading size, px
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> removedApps_;         // how many are removed from the Apps window
    std::shared_ptr<UltraCanvas::UltraCanvasButton> showRemovedApps_;    // shows them all again
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> launcherStatus_;
    // Desktop > Widgets.
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> weatherOnBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> widgetPlace_;            // the place chosen
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> placeSearch_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> placeSearchButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> placeMatches_;        // what the search found
    std::vector<UltraDesktop::WeatherPlace> placesFound_;                  // placeMatches_' rows
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> weatherUnits_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> widgetRefresh_;       // kWidgetRefreshChoices
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> stocksSource_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> stocksKey_;          // typed, never read back
    std::shared_ptr<UltraCanvas::UltraCanvasButton> stocksKeySave_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> stocksKeyRemove_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> stocksKeyState_;         // whether a key is stored
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> widgetsStatus_;
    UltraDesktop::UltraDesktopPanelWork widgetWork_;

    // ----- Last used folder -----
    // One table row per application. Rows are made once and then updated in
    // place: a row's switch must not be destroyed by its own callback.
    struct AppRow {
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> folder;
        std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> scope;
    };
    void AddAppRow(const std::string& appName);

    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> modeSwitch_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> tableRows_;   // scrolls
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> tableNote_;
    std::map<std::string, AppRow> rows_;

    // ----- Emoji -----
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> language_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> translator_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> languageStatus_;
    std::vector<std::string> languageTags_;   // the dropdown's rows: "system", then the tags
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> formats_;     // numbers, dates and times: the system's or the language's
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> formatsExample_;
    void ShowFormatsExample();
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> emojiStyle_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> emojiStatus_;

    // ----- Appearance > Look -----
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> look_;        // System / Light / Dark
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> accent_;              // System or a colour
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> accentHex_;          // or #rrggbb
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> font_;                // System or an installed family
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> fontSize_;            // System or points
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> scale_;               // 100 % ...
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> contrast_;    // System / High / Normal
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> lightText_;   // Firm / Plain
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> lookStatus_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> lookPreview_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> previewLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> previewButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> previewInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> previewPick_;
    std::vector<std::string> fontFamilies_;    // the font dropdown's rows after "System"

    // ----- Notification registrations -----
    // The rows are rebuilt on every refresh: nothing in a row has a callback.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> registrationRows_;   // scrolls
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> registrationNote_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> registrationStatus_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> removeRegistrations_;

    // ----- Trusted certificates -----
    // One row per device, made once and hidden when its key is forgotten: the
    // row's Forget button must not be destroyed by its own callback.
    struct CertificateRow {
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> row;
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> name;
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> key;
    };
    void AddCertificateRow(const std::string& address);

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> certificateRows_;   // scrolls
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> certificateNote_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> certificateStatus_;
    std::map<std::string, CertificateRow> certificates_;
    bool refreshing_ = false;   // filling the controls, not the user changing them
};

} // namespace UOSSettings

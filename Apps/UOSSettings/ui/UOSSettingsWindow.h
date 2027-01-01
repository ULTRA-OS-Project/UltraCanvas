// Apps/UOSSettings/ui/UOSSettingsWindow.h
// The UOS-Settings window, laid out like UltraFiler's settings: a tree of
// settings pages on the left, the selected page on the right, a Close button
// in the bar at the foot. Every change is written at once - there is no
// Apply - and takes effect the next time an application opens the setting.
//
// The sections are by subject, the settings one is after most often first; a
// setting that can be shown is chosen by its picture (UOSSettingsPictures).
//
//   Appearance > Look
//       Appearance.conf, for every application: light, dark or the system's,
//       the accent colour, the font and its size, the text scale, contrast.
//   Appearance > Wallpaper
//       The picture behind the desktop - one of ULTRA OS's or one's own - how
//       it fits the screen, and the live Earth in its place.
//   Appearance > Emoji
//       Colour, black and white, or the system's (Emoji.conf).
//   Desktop > Screens and layout
//       Each screen's layout and where its taskbar and toolbar are - with more
//       than one screen, for the one chosen in a picture of them all.
//   Desktop > Taskbar
//       The running applications' icons: all on every taskbar, or on each its
//       own screen's; the tools' windows among them or not; their order - the
//       one used last first (on the left or the right of a lying bar, on top
//       or at the bottom of an upright one), or as they are dragged.
//   Desktop > Dock
//       The dock of the layout "Top strip and dock": when it is seen, its
//       icons' size, how far they grow under the pointer, and their names.
//   Desktop > Toolbar
//       The tools' order, the battery's percentage, the number of virtual
//       desktops, and which info icons the bar has.
//   Desktop > Widgets
//       The desktop's weather and widget board: the weather beside the clock,
//       its place (found by name through Open-Meteo), °C or °F, how often the
//       widgets read their sources, and where share prices come from - Yahoo
//       Finance (no key) or Finnhub, whose key is kept in an encrypted vault.
//   Desktop > Sticker board
//       How a card shows its file, the hover preview's size, and where files
//       dropped on the wallpaper go.
//   Desktop > Keyboard shortcuts
//       The key combinations that open something of the desktop from any
//       program, each taken by pressing it, taken away, or set back.
//   Apps > Apps window
//       The desktop's Apps window, which lists every installed application:
//       as cards, group boxes or a tree beside a list; the cards' look; when a
//       category is split into its sub-categories; how many applications
//       Recent shows; and whether each icon stands alone or on a plate.
//   Apps > Startup
//       What starts with the desktop, unseen; on Windows, what the sign-in
//       starts.
//   Files > File manager
//       What the desktop's folder buttons and its RAM disc button open.
//   Files > File dialogs
//       One folder for every application (Global) or one per application
//       (Individual); under Individual a table lists the applications, each
//       with its own Global/Individual switch and the folder it opens in.
//       Written to FileDialog.conf (UltraCanvasFileDialogSettings.h).
//   Power
//       The battery warnings' two levels; when the screen is dimmed and the
//       computer suspended while nobody is at it.
//   Language
//       The language every application shows, and the formats (Language.conf).
//   Notifications
//       What Windows keeps for each application whose notifications were
//       shown as toasts: its name and icon, and the program a click starts
//       (UltraCanvasNotificationActivation.h). Remove all takes it out - what
//       the installer's uninstaller does, for a folder unpacked from the ZIP,
//       which has none. Also `UOS-Settings --remove-notification-registrations`.
//   Network > Proxy
//       The shared proxy settings (Proxy.conf).
//   Network > Trusted certificates
//       The network scanners and printers whose self-signed certificate was
//       trusted on first use (UltraCanvasIODeviceTlsTrust.h), each with a
//       Forget button for a device that was reset or replaced and now
//       presents a new certificate.
//
// Everything about the desktop is in UltraDesktop's own settings file, which
// the running desktop watches and follows within a second.
//
// Version: 0.33.0 - Desktop > Dock (BuildDockPage)
// Version: 0.32.0 - a drawing or a 3D model as the wallpaper (wallpaperPictures_)
// Version: 0.31.0 - the Shape group of the Look page
// Version: 0.30.0 - Desktop > Keyboard shortcuts (BuildShortcutsPage, shortcutRows_)
// Version: 0.29.0 - the pages by subject; the choices as pictures (PictureChoice); ReadDesktop and
//                  ChangeDesktop, MakeList, AddStatus / ShowStatus in place of a Save and a status
//                  label per page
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
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasSettingsPageKit.h"   // the window, the tree of pages, the page look
#include "UltraCanvasListView.h"
#include "UltraCanvasWindow.h"   // UltraCanvasWindow is a per-platform typedef
#include "UltraDesktopPanelWork.h"     // Apps/UltraDesktop: the place search and the key, off the UI thread
#include "UltraDesktopWallpaperPictures.h"   // Apps/UltraDesktop: a drawing or a 3D model as the wallpaper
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
    class UltraCanvasShortcutInput;
    struct KeyShortcut;
    class UltraCanvasColorSwatchBar;
}

namespace UOSSettings {

class PictureChoice;

// The framework's settings window (UltraCanvasSettingsPageKit): the tree
// of pages, the page area, the bottom bar and the page switching are its;
// this class adds the ULTRA OS logo over the tree and the pages.
class UOSSettingsWindow : public UltraCanvas::SettingsPageKit::UltraCanvasSettingsWindow {
public:
    explicit UOSSettingsWindow(std::string version);
    ~UOSSettingsWindow();

    bool Create();
    void Show();
    // Shows the page `pageId` ("desktop/toolbar", or an id of an earlier
    // version: "desktop/info-bar") - `UOS-Settings --page`, also when a later
    // start hands it over. An unknown id is ignored.
    void ShowSettingsPage(const std::string& pageId);

    // The window was closed.

private:
    // ----- What the pages share -----
    // The desktop's settings as they are in its file; a file that cannot be
    // read is said on the page.
    UltraDesktop::DesktopSettings ReadDesktop(const std::string& pageId);
    // Reads the file, changes in it what was chosen, writes it: whatever else
    // is in it stays as the desktop or another window left it. What went
    // wrong is said on the page. False also while a page is being filled.
    bool ChangeDesktop(const std::string& pageId, const std::function<void(UltraDesktop::DesktopSettings&)>& change);
    // A page's line for what went wrong or happens next, hidden while empty.
    void AddStatus(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& page, const std::string& pageId);
    void ShowStatus(const std::string& pageId, const std::string& text);
    // A list of (text, value) rows; `onChosen` when a person chose one.
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> MakeList(
            const std::string& id, const std::vector<std::pair<std::string, std::string>>& items,
            std::function<void(const std::string& value)> onChosen);
    std::map<std::string, std::shared_ptr<UltraCanvas::UltraCanvasLabel>> status_;

    // ----- The pages: each built once, and re-read whenever it is shown -----
    void BuildScreensPage();
    void RefreshScreensPage();
    // The desktop's screens as they are now: the picture of them, made anew
    // only when a screen came, went or moved.
    void RefreshScreens(const UltraDesktop::DesktopSettings& settings);
    // The bars in the picture, and the chosen screen's in the pictures under it.
    void ShowScreenBars(const UltraDesktop::DesktopSettings& settings);
    void ChooseScreen(const std::string& screen);
    // Changes the chosen screen's bars in the desktop's settings file.
    void ChangeScreenBars(const std::function<void(UltraDesktop::ScreenBars&)>& change);
    void BuildTaskbarPage();
    void RefreshTaskbarPage();
    // Where the last used application goes has a use only in the automatic order.
    void ShowPlacingUse(const std::string& order);
    void BuildDockPage();
    void RefreshDockPage();
    void BuildToolbarPage();
    void RefreshToolbarPage();
    void BuildBoardPage();
    void RefreshBoardPage();
    void BuildShortcutsPage();
    void RefreshShortcutsPage();
    // Whether `action` may have the combination just pressed; false, with the
    // reason on the page, when another action has it.
    bool AcceptShortcut(const std::string& action, const UltraCanvas::KeyShortcut& shortcut);
    void SaveShortcut(const std::string& action, const std::string& shortcut);
    // The running desktop lets go of its shortcuts while a field waits for a
    // new one, or the ones it has would never arrive here.
    void HoldDesktopShortcuts(bool hold);
    void BuildWallpaperPage();
    void RefreshWallpaperPage();
    // Shows `picture` - a path, the name of one of ULTRA OS's, or the default
    // one - in place of what is there, the live Earth too.
    void ChooseWallpaper(const std::string& picture);
    void BrowseWallpaper();
    void BuildAppsWindowPage();
    void RefreshAppsWindowPage();
    void ShowCardsUse(const std::string& display);
    void BuildStartupPage();
    void RefreshStartupPage();
    void ShowSystemDesktop();
    void BuildFilerPage();
    void RefreshFilerPage();
    void BuildPowerPage();
    void RefreshPowerPage();
    void ChangePower(const std::function<void(UltraDesktop::DesktopSettings&)>& change);
    void ShowBatteryGauge();
    // The desktop's weather and widget board, written to its settings file;
    // the Finnhub key to the widgets' vault (UltraDesktop::SaveStocksKey), on
    // a worker thread.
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
    // Re-reads FileDialog.conf and fills the choice and the table from it.
    void RefreshLastFolderPage();
    void SetMode(bool individual);
    void SetAppScope(const std::string& appName, bool individual);
    void BuildLanguagePage();
    // Re-reads the folders into the editor's pickers and the translator's name.
    void OpenTranslationEditor();   // starts UOS-Localisation
    void BuildEmojiPage();
    // Re-reads Emoji.conf into the page's choice.
    void RefreshLanguagePage();
    void RefreshEmojiPage();
    // Appearance > Look: Appearance.conf, the look every application takes.
    void BuildLookPage();
    // Re-reads Appearance.conf into the page's controls and the preview.
    void RefreshLookPage();
    // Writes the controls to Appearance.conf and restyles the preview.
    void SaveLook();
    void ShowAccent(const std::string& accent);   // "system" or "#rrggbb"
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

    // ----- Desktop > Screens and layout -----
    // The screens of the desktop, the main one first. Only with more than one
    // there is a picture of them, a button for each.
    struct ScreenTile {
        std::string key;   // ScreenBars::screen, "" for the main one
        UltraCanvas::DesktopScreenInfo area;
        std::shared_ptr<UltraCanvas::UltraCanvasButton> button;
        int screenHeight = 0;   // of its picture, without the stand or the keyboard under it
    };
    std::vector<ScreenTile> screenTiles_;
    std::string screen_;   // the chosen one's key: whose layout and bars are below
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> screensBox_;       // hidden with a single screen
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> screensPicture_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> screenName_;           // the chosen one's
    // With a single screen, in place of the picture of them all: what it is.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> onlyScreen_;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> onlyScreenPicture_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> onlyScreenName_;
    std::shared_ptr<PictureChoice> layouts_;
    // Where the taskbar and the toolbar are, or "off": the places the
    // chosen screen's layout has.
    std::shared_ptr<PictureChoice> barEdge_;
    std::shared_ptr<PictureChoice> toolbarEdge_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> toolbarPart_;      // hidden where one panel holds both bars

    // ----- Desktop > Taskbar -----
    std::shared_ptr<PictureChoice> appsShown_;            // all / the taskbar's own screen's
    std::shared_ptr<PictureChoice> toolApps_;             // toolAppsOnTaskbar
    std::shared_ptr<PictureChoice> appOrder_;             // automatic / manual
    std::shared_ptr<PictureChoice> appOrderHorizontal_;   // last on the left / the right
    std::shared_ptr<PictureChoice> appOrderVertical_;     // last on top / on the bottom

    // ----- Desktop > Dock (DesktopSettings::dock) -----
    std::shared_ptr<PictureChoice> dockShow_;             // always / dodge / hide
    std::shared_ptr<PictureChoice> dockSize_;             // small / medium / large
    std::shared_ptr<PictureChoice> dockMagnify_;          // percent
    std::shared_ptr<PictureChoice> dockNames_;            // shown / none

    // ----- Desktop > Toolbar -----
    std::shared_ptr<PictureChoice> toolOrder_;            // by use / fixed
    std::shared_ptr<PictureChoice> battery_;              // the percentage badge or the icon only
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> desktops_;
    // One per DesktopSettings::InfoItems(), by its id.
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>>> infoItems_;

    // ----- Desktop > Sticker board -----
    std::shared_ptr<PictureChoice> boardDisplay_;         // text / thumbnail / row
    std::shared_ptr<PictureChoice> boardPreview_;         // the hover preview's size
    std::shared_ptr<PictureChoice> dropFiles_;            // the board or the desktop

    // ----- Desktop > Keyboard shortcuts -----
    // One per DesktopSettings::ShortcutActions() this computer has.
    struct ShortcutRow {
        std::string action;
        std::shared_ptr<UltraCanvas::UltraCanvasShortcutInput> field;
        std::shared_ptr<UltraCanvas::UltraCanvasButton> reset;   // back to what it comes with
    };
    std::vector<ShortcutRow> shortcutRows_;
    bool holdsShortcuts_ = false;

    // ----- Appearance > Wallpaper -----
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> wallpaperPreview_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> wallpaperName_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> wallpaper_;
    std::shared_ptr<PictureChoice> wallpapers_;           // ULTRA OS's, and the person's own
    std::shared_ptr<PictureChoice> wallpaperFit_;
    // The person's own one, when it is a drawing or a 3D model; made when needed.
    std::unique_ptr<UltraDesktop::UltraDesktopWallpaperPictures> wallpaperPictures_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> liveEarth_;        // these three only with a network
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> liveEarthEvery_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> liveEarthSize_;

    // ----- Apps > Apps window -----
    std::shared_ptr<PictureChoice> appsDisplay_;          // cards, group boxes or a tree
    std::shared_ptr<PictureChoice> appsCardStyle_;        // the cards: classic or boxed sub-categories
    std::shared_ptr<PictureChoice> appsIconPlate_;        // each icon alone or on a background plate
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appsCardHeading_;  // the cards' heading size, px
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> appsSplit_;        // split a category above N
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> recentShown_;      // Recent's count
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> removedApps_;         // how many are removed from the Apps window
    std::shared_ptr<UltraCanvas::UltraCanvasButton> showRemovedApps_;    // shows them all again

    // ----- Apps > Startup -----
    // One per DesktopSettings::StartupPrograms(), with the program's name.
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>>> startup_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> systemDesktop_;    // only where the platform has the switch

    // ----- Files > File manager -----
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> filer_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> ramDisc_;

    // ----- Power -----
    // The battery warnings' levels, or off (DesktopSettings::batteryLowPercent
    // / batteryCriticalPercent), and the drawing of them.
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> batteryGauge_;
    int batteryLowShown_ = 0;
    int batteryCriticalShown_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> batteryLow_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> batteryCritical_;
    // After how many minutes without input the screen is dimmed and the computer suspended, or never
    // (DesktopSettings::idleDimMinutes / idleSuspendBatteryMinutes / idleSuspendMainsMinutes).
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> idleDim_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> idleSuspendBattery_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> idleSuspendMains_;

    // ----- Desktop > Widgets -----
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

    // ----- Files > File dialogs -----
    // One table row per application. Rows are made once and then updated in
    // place: a row's switch must not be destroyed by its own callback.
    struct AppRow {
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> folder;
        std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> scope;
    };
    void AddAppRow(const std::string& appName);

    std::shared_ptr<PictureChoice> lastFolderMode_;   // one common folder / their own
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> tableRows_;   // scrolls
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> tableNote_;
    std::map<std::string, AppRow> rows_;

    // ----- Language -----
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> language_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> translator_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> languageStatus_;
    std::vector<std::string> languageTags_;   // the dropdown's rows: "system", then the tags
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> formats_;     // numbers, dates and times: the system's or the language's
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> formatsExample_;
    void ShowFormatsExample();

    // ----- Appearance > Emoji -----
    std::shared_ptr<PictureChoice> emojiStyle_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> emojiStatus_;

    // ----- Appearance > Look -----
    std::shared_ptr<PictureChoice> look_;                                   // System / Light / Dark
    std::shared_ptr<UltraCanvas::UltraCanvasColorSwatchBar> accent_;        // the system's or a colour
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> accentName_;             // which one that is
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> accentHex_;          // #rrggbb, empty for the system's
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> font_;                // System or an installed family
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> fontSize_;            // System or points
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> scale_;               // 100 % ...
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> contrast_;    // System / High / Normal
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> lightText_;   // Firm / Plain
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> barWidth_;    // Slim / Normal / Wide
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> barShow_;             // Always / While pointing / System
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> corners_;     // Square / Soft / Round
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> lookStatus_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> lookPreview_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> previewLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> previewButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> previewInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> previewPick_;
    std::shared_ptr<UltraCanvas::UltraCanvasListView> previewList_;   // longer than it is tall: the scrollbar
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

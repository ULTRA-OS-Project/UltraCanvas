// Tests/UltraDesktopAppCategoriesTest.cpp
// Where UltraDesktop's Apps window puts an application, and what the desktop
// keeps of its history.
//
// An application with freedesktop Categories= goes to the category and the
// sub-category they name (Network;WebBrowser -> Internet, Web browsers; the
// game kinds -> Games' 3D, Retro, Board games, Adventure, Strategy,
// Simulation). A Windows Start-menu shortcut, which names none, is placed by
// its name and its folder, in English and German. GroupApplications splits a
// category only above the threshold, puts "Other" last, and fills Recent
// from the history in its order, at most recentShown. The settings keep the
// history (latest first, once each), the display and the threshold across a
// save. The Pinned group follows the taskbar's order and the ULTRA OS app
// suite's the suite's, each application once.
// The names of a German Windows 11 Start menu are each checked against the
// category a person would look for them in.
// Version: 1.13.0 - the dock's settings (DockSettings) across a save, and the height it is left
// Version: 1.12.0 - a layout put into a settings file (ChooseLayoutIn)
// Version: 1.11.0 - UltraToDo's board told from its window (IsToDoBoard)
// Version: 1.10.0 - no upload and download items on the info bar; the traffic panel's checks went with it
// Version: 1.9.0 - the applications of each screen (TaskbarOfWindow, MergeShownOrder, appsShown)
// Version: 1.8.0 - the running applications by last use (UltraDesktopAppOrder); the bars of each
//                  screen (ScreenBars, DesktopScreenKey)
// Version: 1.7.0 - the info bar's Chat item; a program's number on its taskbar button
//                  (UltraDesktopProgramNumbers: names, notices by their kind, both sources)
// Version: 1.6.0 - the organiser's tools ordered by use: toolOrder, toolUses, NoteToolUsed, OrderTools
// Version: 1.5.1 - the Apps window's default display is the cards
// Version: 1.5.0 - dimming and suspending on idle: the three times and IdleWatch
// Version: 1.4.0 - the battery warnings: the two levels and BatteryWatch
// Version: 1.3.0 - trayOnBar: the tray icons with a place on the info bar
// Version: 1.2.0 - appsIconPlate: off by default, kept across a save
// Version: 1.1.0 - the Pinned and ULTRA OS app suite groups; appsDisplay
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraDesktopAppCategories.h"
#include "UltraDesktopAppOrder.h"
#include "UltraDesktopBatteryWatch.h"
#include "UltraDesktopIdleWatch.h"
#include "UltraDesktopProgramNumbers.h"
#include "UltraDesktopSettings.h"

#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using namespace UltraCanvas;
using namespace UltraDesktop;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

UCDesktopEntry Entry(const std::string& name, std::vector<std::string> categories, const std::string& program = "",
                     const std::string& shortcut = "") {
    UCDesktopEntry entry;
    entry.kind = UCDesktopEntry::Kind::Application;
    entry.name = name;
    entry.categories = std::move(categories);
    entry.program = program.empty() ? "/usr/bin/" + name : program;
    entry.exec = entry.program;
    entry.shortcutPath = shortcut;
    return entry;
}

bool Placed(const UCDesktopEntry& entry, AppCategory category, const std::string& sub) {
    const AppPlace place = PlaceApplication(entry);
    return place.category == category && place.subcategory == sub;
}

void TestFreedesktopCategories() {
    std::cout << "Freedesktop categories\n";
    Check(Placed(Entry("Firefox", {"Network", "WebBrowser"}), AppCategory::Internet, "Web browsers"),
          "Network;WebBrowser is Internet, Web browsers");
    Check(Placed(Entry("GIMP", {"Graphics", "2DGraphics", "RasterGraphics"}), AppCategory::Graphics, "Painting"),
          "Graphics;RasterGraphics is Graphics, Painting");
    Check(Placed(Entry("VLC", {"AudioVideo", "Player", "Video"}), AppCategory::Video, "Players"),
          "AudioVideo;Video;Player is Video, Players");
    Check(Placed(Entry("Audacity", {"AudioVideo", "Audio", "AudioVideoEditing"}), AppCategory::Audio, "Editing"),
          "AudioVideo;Audio is Audio");
    Check(Placed(Entry("FreeCAD", {"Graphics", "Science", "Engineering"}), AppCategory::CAD, ""),
          "Engineering is CAD, before Graphics");
    Check(PlaceApplication(Entry("LibreCAD", {"Graphics"})).category == AppCategory::CAD, "a name with CAD is CAD");
    Check(PlaceApplication(Entry("Writer", {"Office", "WordProcessor"})).category == AppCategory::Office, "Office");
    Check(PlaceApplication(Entry("Terminal", {"System", "TerminalEmulator"})).category == AppCategory::System,
          "System");
    Check(Placed(Entry("Calculator", {"Utility", "Calculator"}), AppCategory::Tools, "Calculators"),
          "Utility;Calculator is Tools, Calculators");
    Check(Placed(Entry("Mystery", {}, "/opt/mystery/bin/x"), AppCategory::Tools, ""),
          "nothing known: Tools");
}

void TestGames() {
    std::cout << "Games\n";
    Check(Placed(Entry("SuperTuxKart", {"Game", "ActionGame"}), AppCategory::Games, "3D"), "ActionGame is 3D");
    Check(Placed(Entry("RetroArch", {"Game", "Emulator"}), AppCategory::Games, "Retro"), "Emulator is Retro");
    Check(Placed(Entry("GNU Chess", {"Game", "BoardGame"}), AppCategory::Games, "Board games"),
          "BoardGame is Board games");
    Check(Placed(Entry("Minetest", {"Game", "AdventureGame"}), AppCategory::Games, "Adventure"),
          "AdventureGame is Adventure");
    Check(Placed(Entry("Wesnoth", {"Game", "StrategyGame"}), AppCategory::Games, "Strategy"),
          "StrategyGame is Strategy");
    Check(Placed(Entry("FlightGear", {"Game", "Simulation"}), AppCategory::Games, "Simulation"),
          "Simulation is Simulation");
}

void TestWindowsShortcuts() {
    std::cout << "Windows Start-menu shortcuts (no categories)\n";
    const std::string menu = "C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\";
    Check(Placed(Entry("Excel", {}, "", menu + "Excel.lnk"), AppCategory::Office, "Spreadsheets"),
          "Excel is Office, Spreadsheets");
    Check(Placed(Entry("Outlook", {}, "", menu + "Outlook.lnk"), AppCategory::Internet, "Email"),
          "Outlook is Internet, Email");
    Check(PlaceApplication(Entry("Windows Media Player Legacy", {}, "", menu + "Windows Media Player Legacy.lnk"))
                  .category == AppCategory::Video,
          "Windows Media Player is Video");
    Check(PlaceApplication(Entry("Windows Defender Firewall mit erweiterter Sicherheit", {}, "",
                                 menu + "Windows Tools\\WF.lnk"))
                  .category == AppCategory::System,
          "the Defender firewall console is System");
    Check(PlaceApplication(Entry("Datentr\xC3\xA4gerbereinigung", {}, "", menu + "x.lnk")).category ==
              AppCategory::System,
          "a German name with an umlaut (Datentr\xC3\xA4gerbereinigung) is System");
    Check(PlaceApplication(Entry("Some Tool", {}, "", menu + "Windows Tools\\Some Tool.lnk")).category ==
              AppCategory::System,
          "a shortcut in Windows Tools is System");
    Check(PlaceApplication(Entry("Add to archive", {}, "", menu + "7-Zip\\Add.lnk")).category == AppCategory::Tools,
          "Add to archive is Tools");
    Check(PlaceApplication(Entry("Command Line", {}, "", menu + "cl.lnk")).category == AppCategory::System,
          "\"Command Line\" is a terminal, not the LINE messenger");
    Check(PlaceApplication(Entry("Password Manager", {}, "", menu + "pm.lnk")).subcategory == "Security",
          "a whole word only: \"password\" is not \"word\"");
}

// The Start menu of a German Windows 11 machine, as the Apps window listed
// it: every name must land in the category a person would look in.
void TestWindowsStartMenu() {
    std::cout << "A German Windows Start menu\n";
    struct Expected {
        const char* name;
        AppCategory category;
    };
    using C = AppCategory;
    const Expected expected[] = {
        {"4K Stogram", C::Internet}, {"4K Video Downloader+", C::Internet}, {"Access", C::Office},
        {"Add to archive", C::Tools}, {"AMD Software", C::System}, {"Animation Shop 3", C::Graphics},
        {"Aufgabenplanung", C::System}, {"Ausf\xC3\xBChren", C::System}, {"AVG Internet Security", C::Tools},
        {"AVG Secure Browser", C::Internet}, {"balenaEtcher", C::Tools}, {"Bildschirmlupe", C::Tools},
        {"Bildschirmtastatur", C::Tools}, {"Brother Utilities", C::System}, {"Calculator", C::Tools},
        {"Calendar", C::Office}, {"Camera", C::Video}, {"Claude", C::Tools}, {"Clock", C::Tools},
        {"Codec Tweak Tool", C::Video}, {"Command Center", C::System}, {"Command Palette", C::Tools},
        {"Computerverwaltung", C::System}, {"Copilot", C::Tools}, {"Datentr\xC3\xA4gerbereinigung", C::System},
        {"Dienste", C::System}, {"DirectVobSub", C::Video}, {"Dolby Audio", C::Audio}, {"Dropbox", C::Internet},
        {"DuckDuckGo", C::Internet}, {"Eingabeaufforderung", C::System}, {"Einstellungen", C::System},
        {"Ereignisanzeige", C::System}, {"Erste Schritte", C::System}, {"Excel", C::Office}, {"Exodus", C::Office},
        {"Explorer", C::System}, {"Extract\xE2\x80\xA6", C::Tools}, {"Family", C::System},
        {"Feedback Hub", C::System}, {"FileZilla", C::Internet}, {"Firefox", C::Internet},
        {"Firefox Privater Modus", C::Internet}, {"Game Bar", C::Games}, {"Get Help", C::System},
        {"GitHub", C::Tools}, {"GitHub Desktop", C::Tools}, {"Google Chrome", C::Internet},
        {"Google Earth Pro", C::Tools}, {"IJ Scan Utility", C::Graphics}, {"iSCSI-Initiator", C::System},
        {"Jasc Tube Converter", C::Graphics}, {"KeePass 2", C::Tools}, {"Klick-und-Los", C::System},
        {"Komponentendienste", C::System}, {"Laufwerke defragmentieren und optimieren", C::System},
        {"LAV Audio", C::Audio}, {"LAV Audio (MPC-HC internal)", C::Audio}, {"LAV Splitter", C::Video},
        {"LAV Splitter (MPC-HC internal)", C::Video}, {"LAV Video", C::Video}, {"LAV Video (MPC-HC internal)", C::Video},
        {"Leistungs\xC3\xBC" "berwachung", C::System}, {"Lenovo Hotkeys", C::System},
        {"Lenovo Smart Noise Cancellation", C::System}, {"Lenovo Vantage", C::System}, {"Lenovo Voice", C::System},
        {"LINE", C::Internet}, {"LINE Uninstall", C::System}, {"Live-Untertitel", C::Tools},
        {"Macrorit Partition Extender Free", C::System}, {"Macrorit Partition Expert Free", C::System},
        {"madVR", C::Video}, {"MAGIX Capture", C::Video}, {"MAGIX Connect", C::Video},
        {"MAGIX Movie Edit Pro Plus", C::Video}, {"MAGIX Movie Studio 2025 Suite", C::Video},
        {"MAGIX Travel Maps", C::Tools}, {"Mail", C::Internet}, {"Maps", C::Tools}, {"Media Player", C::Video},
        {"Media Player Classic", C::Video}, {"MediaInfo", C::Video}, {"Microsoft Defender", C::Tools},
        {"Microsoft Edge", C::Internet}, {"Microsoft Store", C::System}, {"Microsoft Teams", C::Internet},
        {"Microsoft To Do", C::Office}, {"Mixed Reality Portal", C::System}, {"Mozilla Thunderbird", C::Internet},
        {"MPC Video Renderer", C::Video}, {"Music Maker (64-Bit)", C::Audio}, {"News", C::Internet},
        {"Notepad", C::Tools}, {"OBS Studio (64bit)", C::Video}, {"ODBC-Datenquellen (32-Bit)", C::System},
        {"ODBC-Datenquellen (64-Bit)", C::System}, {"Office-Spracheinstellungen", C::Office},
        {"OneDrive", C::Internet}, {"OneNote", C::Office}, {"OneNote for Windows 10", C::Office},
        {"Open as archive", C::Tools}, {"OpenOffice", C::Office}, {"OpenOffice Calc", C::Office},
        {"OpenOffice Writer", C::Office}, {"Opera-Browser", C::Internet}, {"Outlook (classic)", C::Internet},
        {"Outlook (new)", C::Internet}, {"Paint", C::Graphics}, {"Paint Shop Pro 7", C::Graphics},
        {"PC Health Check", C::System}, {"PDF24", C::Office}, {"PeaZip", C::Tools}, {"Phone Link", C::Internet},
        {"Photos", C::Graphics}, {"Power Automate", C::Tools}, {"PowerPoint", C::Office},
        {"PowerToys (Preview)", C::Tools}, {"Publisher", C::Office}, {"Qt Creator 16.0.0 (Enterprise)", C::Tools},
        {"Qt Design Studio", C::Tools}, {"Qt Maintenance Tool", C::Tools}, {"Quick Assist", C::Internet},
        {"Realtek Audio Console", C::Audio}, {"Registrierungs-Editor", C::System},
        {"Remotedesktopverbindung", C::Internet}, {"Ressourcenmonitor", C::System},
        {"RPCEmu-Recompiler", C::Games}, {"RPCEmuCL", C::Games}, {"Schrittaufzeichnung", C::System},
        {"SelectLine Warenwirtschaft", C::Office}, {"Smart Microphone Settings", C::Audio},
        {"Snipping Tool", C::Graphics}, {"Solitaire & Casual Games", C::Games}, {"Sound Recorder", C::Audio},
        {"Sprachausgabe", C::Tools}, {"Sprachzugriff", C::Tools}, {"Sticky Notes", C::Office},
        {"Sticky Notes (new)", C::Office}, {"Systeminformationen", C::System}, {"Systemkonfiguration", C::System},
        {"Systemsteuerung", C::System}, {"Task-Manager", C::System}, {"Telegram", C::Internet},
        {"Terminal", C::System}, {"Thunderbird", C::Internet}, {"TikTok LIVE Studio", C::Video},
        {"TunnelBear", C::Internet}, {"UltraCanvasTexter", C::Office}, {"Uninstall Qt", C::System},
        {"USB Image Tool", C::Tools}, {"Virtual Moon Atlas", C::Office}, {"Virtual teleprompter Free", C::Video},
        {"Weather", C::Tools}, {"WhatsApp", C::Internet}, {"Wiederherstellungslaufwerk", C::System},
        {"Windows Defender Firewall mit erweiterter Sicherheit", C::System},
        {"Windows Media Player Legacy", C::Video}, {"Windows PowerShell", C::System},
        {"Windows PowerShell (x86)", C::System}, {"Windows PowerShell ISE", C::System},
        {"Windows Security", C::System}, {"Windows-Fax und -Scan", C::Office}, {"Windows-Sicherung", C::System},
        {"Windows-Speicherdiagnose", C::System}, {"Windows-Tools", C::System}, {"WireGuard", C::Internet},
        {"Word", C::Office}, {"Xara Designer Pro X", C::Graphics}, {"Xara Designer Pro X (19)", C::Graphics},
        {"XBOX", C::Games}, {"Xbox Console Companion", C::Games}, {"XING", C::Internet},
        {"Zeichentabelle", C::Tools}, {"Zoom Workplace", C::Internet},
    };
    int wrong = 0;
    for (const Expected& e : expected) {
        const UCDesktopEntry entry =
            Entry(e.name, {}, "", "C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\" +
                                      std::string(e.name) + ".lnk");
        const AppPlace place = PlaceApplication(entry);
        if (place.category != e.category) {
            ++wrong;
            std::cout << "         " << e.name << ": " << AppCategoryInfoOf(place.category).title << ", not "
                      << AppCategoryInfoOf(e.category).title << "\n";
        }
    }
    Check(wrong == 0, std::to_string(std::size(expected)) + " Start-menu names, each in its category");
}

void CheckNames(const char* what, const std::vector<std::pair<const char*, AppCategory>>& expected,
                const std::string& folder) {
    int wrong = 0;
    for (const auto& [name, category] : expected) {
        const UCDesktopEntry entry =
            Entry(name, {}, "", folder.empty() ? "" : folder + std::string(name) + ".lnk");
        const AppPlace place = PlaceApplication(entry);
        if (place.category != category) {
            ++wrong;
            std::cout << "         " << name << ": " << AppCategoryInfoOf(place.category).title << ", not "
                      << AppCategoryInfoOf(category).title << "\n";
        }
    }
    Check(wrong == 0, std::to_string(expected.size()) + " " + what + ", each in its category");
}

// macOS' own applications, by name (a macOS listing reports no categories
// for most of them), and the type a bundle declares.
void TestMacOS() {
    std::cout << "macOS\n";
    using C = AppCategory;
    CheckNames("macOS applications",
               {{"Pages", C::Office}, {"Numbers", C::Office}, {"Keynote", C::Office}, {"Safari", C::Internet},
                {"Finder", C::System}, {"Xcode", C::Tools}, {"GarageBand", C::Audio}, {"iMovie", C::Video},
                {"Final Cut Pro", C::Video}, {"Logic Pro", C::Audio}, {"Preview", C::Graphics},
                {"TextEdit", C::Tools}, {"Activity Monitor", C::System}, {"Disk Utility", C::System},
                {"System Settings", C::System}, {"App Store", C::System}, {"Messages", C::Internet},
                {"FaceTime", C::Internet}, {"Music", C::Audio}, {"TV", C::Video}, {"Podcasts", C::Audio},
                {"Photo Booth", C::Graphics}, {"QuickTime Player", C::Video}, {"Keychain Access", C::Tools},
                {"Console", C::System}, {"Notes", C::Office}, {"Reminders", C::Office}, {"Books", C::Office},
                {"Stocks", C::Office}, {"Home", C::Tools}, {"Find My", C::Tools}, {"Freeform", C::Office},
                {"Chess", C::Games}, {"Font Book", C::Graphics}, {"Screenshot", C::Graphics},
                {"Migration Assistant", C::System}, {"Time Machine", C::System}, {"VoiceOver Utility", C::Tools},
                {"Grapher", C::Office}, {"Audio MIDI Setup", C::Audio}, {"Image Capture", C::Graphics},
                {"Stickies", C::Office}, {"Dictionary", C::Office}, {"Calculator", C::Tools},
                {"Weather", C::Tools}, {"Passwords", C::Tools}, {"Shortcuts", C::Tools}, {"Automator", C::Tools}},
               "");
    UCDesktopEntry bundle = Entry("Some Game", {"public.app-category.strategy-games"});
    Check(Placed(bundle, AppCategory::Games, "Strategy"), "LSApplicationCategoryType strategy-games is Games, Strategy");
    bundle = Entry("Some Editor", {"public.app-category.developer-tools"});
    Check(PlaceApplication(bundle).category == AppCategory::Tools, "developer-tools is Tools");
}

// Applications people install on every system, by name.
void TestPopularApplications() {
    std::cout << "Popular applications\n";
    using C = AppCategory;
    CheckNames("popular applications",
               {{"Spotify", C::Audio}, {"Slack", C::Internet}, {"Discord", C::Internet}, {"Steam", C::Games},
                {"Visual Studio Code", C::Tools}, {"IntelliJ IDEA Community Edition", C::Tools},
                {"Blender", C::Graphics}, {"OBS Studio", C::Video}, {"VLC media player", C::Video},
                {"Zoom", C::Internet}, {"Notion", C::Office}, {"Obsidian", C::Office}, {"1Password", C::Tools},
                {"Bitwarden", C::Tools}, {"DaVinci Resolve", C::Video}, {"Audacity", C::Audio}, {"GIMP", C::Graphics},
                {"Inkscape", C::Graphics}, {"Krita", C::Graphics}, {"LibreOffice Writer", C::Office},
                {"Docker Desktop", C::Tools}, {"Postman", C::Tools}, {"Oracle VM VirtualBox", C::System},
                {"qBittorrent", C::Internet}, {"Minecraft Launcher", C::Games}, {"Epic Games Launcher", C::Games},
                {"Cities: Skylines", C::Games}, {"Sid Meier's Civilization VI", C::Games},
                {"Stardew Valley", C::Games}, {"Counter-Strike 2", C::Games}, {"RetroArch", C::Games},
                {"Microsoft Solitaire Collection", C::Games}, {"PrusaSlicer", C::CAD}, {"KiCad", C::CAD},
                {"FreeCAD", C::CAD}, {"SketchUp", C::CAD}, {"Signal", C::Internet}, {"Brave", C::Internet},
                {"Adobe Photoshop 2025", C::Graphics}, {"Adobe Premiere Pro 2025", C::Video},
                {"Adobe Acrobat", C::Office}, {"Microsoft Outlook", C::Internet}, {"Thunderbird", C::Internet},
                {"Calibre", C::Office}, {"Zotero", C::Office}, {"Anki", C::Office}, {"GnuCash", C::Office},
                {"FileZilla", C::Internet}, {"WinSCP", C::Internet}, {"PuTTY", C::Internet},
                {"Wireshark", C::Internet}, {"7-Zip File Manager", C::Tools}, {"WinRAR", C::Tools},
                {"Notepad++", C::Tools}, {"Sublime Text", C::Tools}, {"CCleaner", C::System},
                {"HWiNFO64", C::System}, {"CPU-Z", C::System}, {"CrystalDiskInfo", C::System},
                {"Logitech G HUB", C::System}, {"NVIDIA App", C::System}, {"Rufus", C::Tools},
                {"Ventoy", C::Tools}, {"Kodi", C::Video}, {"Plex", C::Video}, {"foobar2000", C::Audio},
                {"MusicBee", C::Audio}, {"Ableton Live 12 Suite", C::Audio}, {"FL Studio 2024", C::Audio},
                {"REAPER", C::Audio}, {"Everything", C::Tools}, {"PowerToys (Preview)", C::Tools},
                {"Total Commander", C::System}, {"WinDirStat", C::System}, {"Macrium Reflect", C::System},
                {"VMware Workstation Pro", C::System}, {"ShareX", C::Graphics}, {"Greenshot", C::Graphics},
                {"Paint.NET", C::Graphics}, {"IrfanView", C::Graphics}, {"Affinity Designer 2", C::Graphics},
                {"Figma", C::Graphics}, {"Canva", C::Graphics}, {"Mixed Reality Portal", C::System}},
               "");
}

void TestGrouping() {
    std::cout << "GroupApplications\n";
    std::vector<UCDesktopEntry> apps;
    for (int i = 0; i < 6; ++i) apps.push_back(Entry("Browser" + std::to_string(i), {"Network", "WebBrowser"}));
    for (int i = 0; i < 4; ++i) apps.push_back(Entry("Mail" + std::to_string(i), {"Network", "Email"}));
    apps.push_back(Entry("NetThing", {"Network"}));
    apps.push_back(Entry("Paint", {"Graphics", "RasterGraphics"}));

    AppGroupingOptions options;
    options.keyOf = [](const UCDesktopEntry& e) { return e.program; };
    options.splitAbove = 8;
    options.recentShown = 2;
    options.recent = {"/usr/bin/Paint", "/usr/bin/gone", "/usr/bin/Mail2", "/usr/bin/Browser1"};
    std::vector<AppGroup> groups = GroupApplications(apps, options);

    Check(!groups.empty() && groups[0].category == AppCategory::Recent, "Recent comes first");
    if (!groups.empty()) {
        const AppSection& recent = groups[0].sections.front();
        Check(recent.apps.size() == 2, "Recent holds recentShown applications");
        Check(recent.apps.size() == 2 && apps[recent.apps[0]].name == "Paint" && apps[recent.apps[1]].name == "Mail2",
              "in the history's order, an application no longer installed left out");
    }
    const AppGroup* internet = nullptr;
    for (const AppGroup& g : groups) {
        if (g.category == AppCategory::Internet) internet = &g;
    }
    Check(internet && internet->count == 11, "Internet holds its 11 applications");
    Check(internet && internet->sections.size() == 3, "above 8 it is split: Email, Web browsers, Other");
    if (internet && internet->sections.size() == 3) {
        Check(internet->sections[0].title == "Email" && internet->sections[1].title == "Web browsers",
              "the headings sorted by title");
        Check(internet->sections[2].title == kOtherSubcategory && internet->sections[2].apps.size() == 1,
              "Other last, with the application that named no kind");
    }

    options.splitAbove = 20;
    groups = GroupApplications(apps, options);
    for (const AppGroup& g : groups) {
        if (g.category == AppCategory::Internet) {
            Check(g.sections.size() == 1 && g.sections[0].title.empty(), "below the threshold it is not split");
        }
    }

    options.filter = "mail";
    groups = GroupApplications(apps, options);
    size_t listed = 0;
    for (const AppGroup& g : groups) {
        if (g.category != AppCategory::Recent) listed += g.count;
    }
    Check(listed == 4, "the filter lists only the matching applications");
    UCDesktopEntry translator;
    translator.name = "Übersetzer";
    translator.genericName = "Переводчик";
    Check(MatchesAppFilter(translator, "über") && MatchesAppFilter(translator, "ÜBER") &&
          MatchesAppFilter(translator, "uber") && MatchesAppFilter(translator, "ПЕРЕ") && MatchesAppFilter(translator, ""),
          "typed in capitals or not, with the accent or without");
    Check(!MatchesAppFilter(translator, "zoom"), "and nothing else");

    options.filter = "";
    options.recent.clear();
    groups = GroupApplications(apps, options);
    Check(!groups.empty() && groups[0].category != AppCategory::Recent, "no history: no Recent");
}

void TestFoldersAndMoves() {
    std::cout << "Folders and moves\n";
    const std::string menu = "C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\";
    std::vector<UCDesktopEntry> apps;
    const char* magix[] = {"MAGIX Capture", "MAGIX Connect", "MAGIX Movie Edit Pro Plus", "MAGIX Movie Studio",
                           "MAGIX Travel Maps"};
    for (const char* name : magix) apps.push_back(Entry(name, {}, "", menu + "MAGIX\\" + name + ".lnk"));
    const char* tools[] = {"Dienste", "Ereignisanzeige", "Computerverwaltung", "Aufgabenplanung", "Ressourcenmonitor",
                           "Komponentendienste"};
    for (const char* name : tools) apps.push_back(Entry(name, {}, "", menu + "Windows Tools\\" + name + ".lnk"));
    apps.push_back(Entry("Qt Creator", {}, "", menu + "Qt\\Qt Creator.lnk"));
    apps.push_back(Entry("Qt Maintenance Tool", {}, "", menu + "Qt\\Qt Maintenance Tool.lnk"));
    apps.push_back(Entry("Excel", {}, "", menu + "Excel.lnk"));

    Check(AppFolderOf(apps[0]) == "MAGIX", "a shortcut's folder is its Start-menu folder");
    Check(AppFolderOf(apps[5]).empty(), "Windows Tools is Windows' own folder, not a category");
    Check(AppFolderOf(apps.back()).empty(), "a shortcut at the top of the Start menu has none");

    AppGroupingOptions options;
    options.keyOf = [](const UCDesktopEntry& e) { return e.program; };
    std::vector<AppGroup> groups = GroupApplications(apps, options);
    const AppGroup* folder = nullptr;
    bool qt = false;
    for (const AppGroup& g : groups) {
        if (g.key == std::string(kFolderGroupPrefix) + "MAGIX") folder = &g;
        if (g.key == std::string(kFolderGroupPrefix) + "Qt") qt = true;
    }
    Check(folder && folder->count == 5 && folder->title == "MAGIX" && folder->category == AppCategory::Folder,
          "five applications in one folder are a category of their own, named after it");
    Check(!groups.empty() && groups.back().category == AppCategory::Folder, "after the other categories");
    Check(!qt, "two in a folder stay where their names put them");
    size_t system = 0;
    for (const AppGroup& g : groups) {
        if (g.category == AppCategory::System) system = g.count;
    }
    Check(system == 6, "Windows Tools' applications stay in System");

    options.moved["/usr/bin/Excel"] = "games";
    options.moved["/usr/bin/MAGIX Travel Maps"] = "tools";
    options.moved["/usr/bin/Dienste"] = "folder:MAGIX";
    options.moved["/usr/bin/Qt Creator"] = "folder:Gone";
    groups = GroupApplications(apps, options);
    auto countOf = [&groups](const std::string& key) {
        for (const AppGroup& g : groups) {
            if (g.key == key) return g.count;
        }
        return size_t(0);
    };
    Check(countOf("games") == 1, "an application dragged to Games is in Games");
    Check(countOf("folder:MAGIX") == 5, "one dragged out of a folder category and one into it");
    Check(countOf("tools") >= 2, "the one dragged out is where it was dragged (Tools)");
    Check(countOf("tools") + countOf("games") + countOf("system") + countOf("office") + countOf("folder:MAGIX") ==
              apps.size(),
          "a move to a folder category that is not there is ignored");
}

// macOS: the shortcut is the bundle (UltraCanvasMacOSApplications.mm), so a
// maker's folder under /Applications is a category and /Applications is not.
void TestMacOSFolders() {
    std::cout << "macOS folders\n";
    std::vector<UCDesktopEntry> apps;
    const char* adobe[] = {"Adobe Photoshop 2025", "Adobe Illustrator 2025", "Adobe InDesign 2025",
                           "Adobe Bridge 2025", "Adobe Acrobat"};
    for (const char* name : adobe) {
        apps.push_back(Entry(name, {}, "", std::string("/Applications/Adobe Creative Cloud/") + name + ".app"));
    }
    const char* top[] = {"Safari", "Mail", "Pages", "Numbers", "Keynote", "Xcode", "GarageBand"};
    for (const char* name : top) apps.push_back(Entry(name, {}, "", std::string("/Applications/") + name + ".app"));
    const char* utilities[] = {"Terminal", "Activity Monitor", "Disk Utility", "Console", "Script Editor"};
    for (const char* name : utilities) {
        apps.push_back(Entry(name, {}, "", std::string("/System/Applications/Utilities/") + name + ".app"));
    }
    Check(AppFolderOf(apps[0]) == "Adobe Creative Cloud", "a maker's folder under /Applications is a folder");
    Check(AppFolderOf(apps[5]).empty() && AppFolderOf(apps[12]).empty(),
          "/Applications and Utilities are not folders of their own");
    AppGroupingOptions options;
    options.keyOf = [](const UCDesktopEntry& e) { return e.program; };
    const std::vector<AppGroup> groups = GroupApplications(apps, options);
    bool adobeGroup = false, applicationsGroup = false, utilitiesGroup = false;
    for (const AppGroup& g : groups) {
        adobeGroup = adobeGroup || g.key == std::string(kFolderGroupPrefix) + "Adobe Creative Cloud";
        applicationsGroup = applicationsGroup || g.title == "Applications";
        utilitiesGroup = utilitiesGroup || g.title == "Utilities";
    }
    Check(adobeGroup && !applicationsGroup && !utilitiesGroup,
          "five in a maker's folder are a category; the system's folders are none");
}

// The organiser's tools by use: a tool moves up only past one it was used
// clearly more often than, the counts halve once they add up past
// kToolUsesHalved, "fixed" keeps the usual order, and the counts and their
// order survive a save.
void TestToolOrder() {
    std::cout << "Tool order\n";
    const std::vector<std::string> tools = {"categoryboard", "stickerboard", "widgets",
                                            "clipboard",     "screenshot",   "todo"};
    const auto uses = [](const DesktopSettings& s, const std::string& id) {
        for (const DesktopSettings::ToolUse& tool : s.toolUses) {
            if (tool.id == id) return tool.uses;
        }
        return -1;
    };
    DesktopSettings settings;
    Check(settings.toolOrder == "use", "the tools are ordered by use by default");
    Check(settings.OrderTools(tools) == tools, "with nothing used, the usual order");

    settings.NoteToolUsed("clipboard", tools);
    Check(settings.toolUses.size() == tools.size(), "the first use lists every tool, the others at no uses");
    Check(settings.OrderTools(tools) == tools, "one use is not clearly more than none");
    settings.NoteToolUsed("clipboard", tools);
    Check(settings.OrderTools(tools).front() == "clipboard", "two uses pass the tools never used");
    settings.NoteToolUsed("todo", tools);
    settings.NoteToolUsed("todo", tools);
    std::vector<std::string> order = settings.OrderTools(tools);
    Check(order[0] == "clipboard" && order[1] == "todo" && order[2] == "categoryboard",
          "used as often as the first, the next one stops under it");
    settings.NoteToolUsed("todo", tools);
    Check(settings.OrderTools(tools)[0] == "clipboard", "one use more is not enough to pass it");
    settings.NoteToolUsed("todo", tools);
    Check(settings.OrderTools(tools)[0] == "todo", "two more uses pass it");

    // Two tools used about as often do not change places at every click.
    DesktopSettings even;
    for (int i = 0; i < 20; ++i) even.NoteToolUsed("widgets", tools);
    for (int i = 0; i < 20; ++i) even.NoteToolUsed("screenshot", tools);
    order = even.OrderTools(tools);
    Check(order[0] == "widgets" && order[1] == "screenshot", "a tie keeps the one that got there first");
    even.NoteToolUsed("screenshot", tools);
    even.NoteToolUsed("screenshot", tools);
    Check(even.OrderTools(tools)[0] == "widgets", "22 against 20 is not clearly more (a tenth, at least one)");
    even.NoteToolUsed("screenshot", tools);
    Check(even.OrderTools(tools)[0] == "screenshot", "23 against 20 is");
    even.NoteToolUsed("widgets", tools);
    Check(even.OrderTools(tools)[0] == "screenshot", "and the other does not take it back with one click");

    DesktopSettings aged;
    for (int i = 0; i < DesktopSettings::kToolUsesHalved; ++i) aged.NoteToolUsed("todo", tools);
    aged.NoteToolUsed("clipboard", tools);
    int total = 0;
    for (const DesktopSettings::ToolUse& tool : aged.toolUses) total += tool.uses;
    Check(total <= DesktopSettings::kToolUsesHalved / 2 + 1, "the counts halve once they add up past the limit");
    Check(aged.OrderTools(tools)[0] == "todo", "halving keeps the order");

    DesktopSettings fixed = settings;
    fixed.toolOrder = "fixed";
    Check(fixed.OrderTools(tools) == tools, "\"fixed\" keeps the usual order");
    fixed.NoteToolUsed("screenshot", tools);
    Check(uses(fixed, "screenshot") == uses(settings, "screenshot") + 1, "uses are counted in the fixed order too");

    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()), "the settings with tool uses read back");
    Check(loaded.OrderTools(tools) == settings.OrderTools(tools), "the tools' order survives a save");
    bool same = loaded.toolUses.size() == settings.toolUses.size();
    for (size_t i = 0; same && i < loaded.toolUses.size(); ++i) {
        same = loaded.toolUses[i].id == settings.toolUses[i].id &&
               loaded.toolUses[i].uses == settings.toolUses[i].uses;
    }
    Check(same, "the counts survive a save");
    DesktopSettings odd;
    Check(odd.FromJson(R"({"toolOrder":"random","toolUses":[{"id":"todo","uses":-4},{"id":"todo","uses":9},)"
                       R"({"uses":3},{"id":"future-tool","uses":7},5]})"),
          "odd tool values read");
    Check(odd.toolOrder == "use", "an unknown order is the default");
    Check(odd.toolUses.size() == 2 && odd.toolUses[0].id == "todo" && odd.toolUses[0].uses == 0,
          "a tool is kept once, its count not below zero, an entry without an id dropped");
    Check(odd.toolUses[1].id == "future-tool", "a tool this desktop does not know is kept, for a newer one");
    order = odd.OrderTools(tools);
    Check(order.size() == tools.size() &&
              std::find(order.begin(), order.end(), "future-tool") == order.end(),
          "an unknown tool is not shown on the organiser");
    odd.NoteToolUsed("todo", tools);
    Check(odd.toolUses.size() == tools.size() + 1 && odd.toolUses[1].id == "future-tool",
          "a use lists the missing tools after the ones the file had");
    DesktopSettings fixedFile;
    Check(fixedFile.FromJson(R"({"toolOrder":"fixed"})") && fixedFile.toolOrder == "fixed",
          "the fixed order reads back");
}

void TestSettings() {
    std::cout << "Settings\n";
    DesktopSettings settings;
    settings.NoteAppStarted("a");
    settings.NoteAppStarted("b");
    settings.NoteAppStarted("a");
    Check(settings.recentApps == std::vector<std::string>({"a", "b"}), "the latest first, once each");
    for (int i = 0; i < 40; ++i) settings.NoteAppStarted("k" + std::to_string(i));
    Check(settings.recentApps.size() == DesktopSettings::kRecentAppsKept, "at most kRecentAppsKept kept");
    settings.appMoves["/usr/bin/firefox"] = "games";
    settings.appMoves["C:\\x.lnk"] = "folder:MAGIX";
    settings.appsSplitAbove = 12;
    settings.recentAppsShown = 6;
    settings.appsDisplay = "groups";
    settings.appsIconPlate = true;

    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()), "the settings read back");
    Check(loaded.recentApps == settings.recentApps, "the history survives a save");
    Check(loaded.appMoves == settings.appMoves, "the applications moved to another category survive a save");
    Check(loaded.appsSplitAbove == 12 && loaded.recentAppsShown == 6,
          "the threshold and Recent's count survive a save");
    Check(loaded.appsDisplay == "groups", "the Apps window's display survives a save");
    Check(DesktopSettings().appsDisplay == "cards", "the Apps window shows cards by default");
    Check(loaded.appsIconPlate, "the icons' plate survives a save");
    Check(!DesktopSettings().appsIconPlate, "the Apps window's icons stand on no plate by default");
    DesktopSettings before;
    Check(before.FromJson(R"({"appsDisplay":"cards"})") && !before.appsIconPlate,
          "a settings file from before the choice has no plate either");

    DesktopSettings odd;
    Check(odd.FromJson(R"({"appsView":"cards","appsSplitAbove":1,"recentAppsShown":99})"), "odd values read");
    Check(odd.appsSplitAbove == 2 && odd.recentAppsShown == 24,
          "a view from an older file is ignored; the numbers are kept in range");
    Check(odd.appsDisplay == "cards", "an old appsView other than the tree is the default, the cards");
    DesktopSettings oldTree;
    Check(oldTree.FromJson(R"({"appsView":"tree"})") && oldTree.appsDisplay == "tree",
          "an old file's tree view is the tree display");
    DesktopSettings both;
    Check(both.FromJson(R"({"appsView":"tree","appsDisplay":"groups"})") && both.appsDisplay == "groups",
          "appsDisplay wins over an old appsView");
    DesktopSettings treeSaved;
    treeSaved.appsDisplay = "tree";
    DesktopSettings treeLoaded;
    Check(treeLoaded.FromJson(treeSaved.ToJson()) && treeLoaded.appsDisplay == "tree", "the tree survives a save");
    DesktopSettings unknown;
    Check(unknown.FromJson(R"({"appsDisplay":"carousel"})") && unknown.appsDisplay == "cards",
          "a display this version does not know is the default, the cards");
}

void TestPinnedAndSuite() {
    std::cout << "Pinned and the ULTRA OS app suite\n";
    std::vector<UCDesktopEntry> apps = {
        Entry("Firefox", {"Network", "WebBrowser"}),
        Entry("UltraSnip", {"Graphics"}),
        Entry("UltraFiler", {"System", "FileManager"}),
        Entry("Ultra Store", {"System"}, "/usr/bin/ultrastore"),
        Entry("KI-Zentrale", {"Utility"}, "C:\\Programs\\UltraAIApp.exe"),
        Entry("Snip an area", {"Graphics"}, "/usr/bin/UltraSnip"),
        Entry("UltraToDo", {"Office"}),
        Entry("UltraFiler", {"System"}, "/opt/other/UltraFiler"),
        Entry("Texter", {"Office", "TextEditor"}),
        Entry("SmartHome Center", {"Utility"}),
        Entry("UltraFeedback Admin", {"Utility"}),
        Entry("UltraCanvas Demo", {"Development"}, "C:\\Programs\\UltraCanvasDemo.exe"),
        Entry("Thunderbird", {"Network", "Email"}),
    };
    apps[5].exec = "/usr/bin/UltraSnip --rectangle";

    Check(UltraOSSuite().size() == 21, "the suite has twenty-one applications");
    for (const char* name : {"UltraMail", "ChatCube", "UltraViewer", "UltraAuthenticator", "UltraToDo",
                             "UltraNotifications", "UltraPassword", "UltraAccount", "UltraFeedback"}) {
        Check(UltraOSSuiteIndex(Entry(name, {"Utility"})) >= 0, std::string(name) + " is one of the suite");
    }
    Check(UltraOSSuiteIndex(apps[8]) >= 0 && UltraOSSuite()[static_cast<size_t>(UltraOSSuiteIndex(apps[8]))] == "UltraTexter",
          "Texter is UltraTexter");
    Check(UltraOSSuiteIndex(apps[9]) >= 0, "SmartHome Center is, by its name with a space");
    Check(UltraOSSuiteIndex(apps[10]) < 0, "UltraFeedback Admin is not UltraFeedback");
    Check(UltraOSSuiteIndex(apps[11]) == 20, "the UltraCanvas demo is, by its program, last");
    Check(UltraOSSuiteIndex(apps[0]) < 0, "Firefox is not one of the suite");
    Check(UltraOSSuiteIndex(apps[2]) == 0, "UltraFiler is, first");
    Check(UltraOSSuiteIndex(apps[3]) == 8, "a name with a space matches (Ultra Store)");
    Check(UltraOSSuiteIndex(apps[4]) == 9, "UltraAI is found by its program, UltraAIApp.exe");
    Check(UltraOSSuiteIndex(apps[5]) < 0, "an action of UltraSnip is not UltraSnip");

    AppGroupingOptions options;
    options.keyOf = [](const UCDesktopEntry& entry) { return entry.program; };
    options.splitAbove = 0;
    options.recent = {"/usr/bin/Firefox"};
    std::vector<AppGroup> groups = GroupApplications(apps, options);
    bool any = false;
    for (const AppGroup& group : groups) {
        any = any || group.category == AppCategory::Pinned || group.category == AppCategory::Suite;
    }
    Check(!any, "neither group unless asked for");

    options.suite = true;
    options.pinned = {"/usr/bin/UltraToDo", "/usr/bin/gone", "/usr/bin/Firefox"};
    groups = GroupApplications(apps, options);
    Check(groups.size() >= 3 && groups[0].category == AppCategory::Pinned, "Pinned comes first");
    Check(groups.size() >= 3 && groups[1].category == AppCategory::Recent, "then Recent");
    Check(groups.size() >= 3 && groups[2].category == AppCategory::Suite, "then the suite");
    if (groups.size() >= 3) {
        const std::vector<size_t>& pinned = groups[0].sections.at(0).apps;
        Check(pinned == std::vector<size_t>({6, 0}), "the pins in the taskbar's order, an uninstalled one left out");
        const std::vector<size_t>& suite = groups[2].sections.at(0).apps;
        Check(suite == std::vector<size_t>({2, 6, 1, 3, 4, 9, 8, 11}),
              "the suite in its own order, each application once, its actions left out");
        Check(groups[2].count == 8, "the suite's count");
    }

    // Recent beside the suite: the suite's applications are in the group
    // right below, so Recent leaves them out and shows who came before.
    options.recent = {"/usr/bin/UltraFiler", "/usr/bin/Thunderbird", "/usr/bin/Texter", "/usr/bin/Firefox",
                      "/usr/bin/UltraFeedback Admin"};
    options.recentShown = 2;
    groups = GroupApplications(apps, options);
    Check(groups.size() >= 2 && groups[1].category == AppCategory::Recent &&
              groups[1].sections.at(0).apps == std::vector<size_t>({12, 0}),
          "with the suite shown, Recent holds the last two that are not of the suite");
    options.suite = false;
    groups = GroupApplications(apps, options);
    Check(groups.size() >= 2 && groups[1].category == AppCategory::Recent &&
              groups[1].sections.at(0).apps == std::vector<size_t>({2, 12}),
          "without the suite's group, Recent shows the suite's applications as any other");
    options.suite = true;
    options.recent = {"/usr/bin/UltraFiler", "/usr/bin/Texter"};
    groups = GroupApplications(apps, options);
    Check(groups.size() >= 2 && groups[1].category == AppCategory::Suite,
          "only suite applications started lately: no Recent group, the suite follows Pinned");
    options.recent = {"/usr/bin/Firefox"};
    options.recentShown = 8;
    Check(!IsCategoryGroup(AppCategory::Pinned) && !IsCategoryGroup(AppCategory::Suite) &&
              !IsCategoryGroup(AppCategory::Recent) && IsCategoryGroup(AppCategory::Office),
          "Pinned, Recent and the suite are no category to move an application to");
    bool office = false;
    for (const AppGroup& group : groups) {
        if (group.key != "office") continue;
        for (size_t index : group.sections.at(0).apps) office = office || index == 6;
    }
    Check(office, "a suite application stays in its own category too");

    options.pinned = {"/usr/bin/gone"};
    options.suite = true;
    options.filter = "firefox";
    groups = GroupApplications(apps, options);
    any = false;
    for (const AppGroup& group : groups) {
        any = any || group.category == AppCategory::Pinned || group.category == AppCategory::Suite;
    }
    Check(!any, "no Pinned group without a pin installed, no suite group when the filter leaves none of it");
}

} // namespace

// The desktop's layout: kept across a save, "bars" when the file has none or
// names one this version does not know, and each layout with its picture.
// The dock of the "dock" layout: what it has as the desktop comes, kept
// across a save, and nothing but what it can be taken from a file. What the
// windows leave free for it is its own height - the gap around it was taken
// from them as well - and nothing where it hides.
void TestDockSettings() {
    std::cout << "The dock's settings" << std::endl;
    const DesktopSettings fresh;
    Check(fresh.dock == DockSettings() && fresh.dock.size == "small" && fresh.dock.magnify == 200 && fresh.dock.names &&
          fresh.dock.show == "always", "a new desktop: small icons that grow and say their names, always visible");
    Check(fresh.dock.Reserves() == 44, "the windows leave it 44 px");
    int before = 0;
    bool larger = true;
    for (const char* size : kDockSizes) {
        DockSettings dock;
        dock.size = size;
        const DockMeasures measures = dock.Measures();
        larger = larger && measures.icon > before && measures.button > measures.icon &&
                 dock.Reserves() == measures.button + 2 * measures.pad;
        before = measures.icon;
        for (const char* show : {"dodge", "hide"}) {
            dock.show = show;
            larger = larger && dock.Reserves() == 0;
        }
    }
    Check(larger, "each size larger than the one before, each its own height, and nothing where it hides");

    DesktopSettings settings, loaded;
    settings.dock.size = "large";
    settings.dock.magnify = 150;
    settings.dock.names = false;
    settings.dock.show = "dodge";
    Check(loaded.FromJson(settings.ToJson()) && loaded.dock == settings.dock, "a choice survives a save");
    DesktopSettings odd;
    Check(odd.FromJson(R"({"dock":{"size":"huge","magnify":900,"names":false,"show":"never"}})") &&
          odd.dock.size == "small" && odd.dock.magnify == 200 && !odd.dock.names && odd.dock.show == "always",
          "what a dock cannot be is left out, the rest taken");
    DesktopSettings older;
    Check(older.FromJson(R"({"layout":"dock"})") && older.dock == DockSettings(), "an older file has the dock as it comes");
}

void TestLayout() {
    std::cout << "\nThe desktop's layout\n";
    DesktopSettings settings;
    Check(settings.layout == "bars", "a new settings file has the taskbar and the right bar");
    settings.layout = "dock";
    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()) && loaded.layout == "dock", "the layout is kept across a save");
    DesktopSettings old;
    Check(old.FromJson(R"({"taskbarEdge":"top"})") && old.layout == "bars", "a file without a layout has the bars");
    DesktopSettings odd;
    Check(odd.FromJson(R"({"layout":"cube"})") && odd.layout == "bars", "an unknown layout reads as the bars");
    Check(DesktopSettings::IsLayout("bars") && DesktopSettings::IsLayout("dock") &&
          DesktopSettings::IsLayout("panel") && !DesktopSettings::IsLayout(""), "the three layouts are known");
    bool whole = DesktopSettings::Layouts().size() == 3;
    for (const DesktopLayoutChoice& choice : DesktopSettings::Layouts()) {
        whole = whole && DesktopSettings::IsLayout(choice.id) && !DesktopLayoutLabel(choice).empty() &&
                std::string(choice.thumbnail).find("layout-" + std::string(choice.id) + ".svg") != std::string::npos;
    }
    Check(whole, "each layout has a name and its own picture");
}

// `UltraDesktop --set-layout`, which the Windows installer runs: a missing
// file is made, another choice in an existing one stays, and a file that
// cannot be read is not replaced.
void TestChooseLayoutIn() {
    std::cout << "\nA layout put into the settings file\n";
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path folder = fs::temp_directory_path(ec) / "UltraDesktopChooseLayoutTest";
    fs::remove_all(folder, ec);
    const std::string file = UltraCanvas::PathToUtf8(folder / "new" / "desktop.json");

    std::string error;
    DesktopSettings made;
    Check(DesktopSettings::ChooseLayoutIn(file, "dock", &error) && made.Load(file) && made.layout == "dock",
          "a missing file is made with the layout");
    DesktopSettings expected;
    expected.layout = "dock";
    Check(made.ToJson() == expected.ToJson(), "and is the defaults otherwise");

    made.wallpaper = "ULTRA OS B";
    made.taskbarEdge = TaskbarEdge::Top;
    made.taskbarShown = made.toolbarShown = false;
    DesktopSettings changed;
    Check(made.Save(file) && DesktopSettings::ChooseLayoutIn(file, "panel", &error) && changed.Load(file) &&
              changed.layout == "panel" && changed.wallpaper == "ULTRA OS B" &&
              changed.taskbarEdge == TaskbarEdge::Top,
          "another layout leaves the other choices");
    Check(changed.taskbarShown && changed.toolbarShown, "and shows the bars, where there were none");

    error.clear();
    DesktopSettings after;
    Check(!DesktopSettings::ChooseLayoutIn(file, "cube", &error) && !error.empty() && after.Load(file) &&
              after.layout == "panel",
          "an unknown layout changes nothing, and says so");

    const std::string damaged = "{ this is not JSON";
    {
        std::ofstream out(folder / "new" / "desktop.json", std::ios::binary | std::ios::trunc);
        out << damaged;
    }
    std::string kept;
    const bool refused = !DesktopSettings::ChooseLayoutIn(file, "bars", &error);
    {
        std::ifstream in(folder / "new" / "desktop.json", std::ios::binary);
        std::getline(in, kept);
    }
    Check(refused && kept == damaged, "a file that cannot be read is left as it is");
    fs::remove_all(folder, ec);
}

// The running applications by last use: at the end the settings name, those
// never used beyond the oldest one, and the choice kept across a save.
void TestAppOrder() {
    std::cout << "\nThe order of the running applications\n";
    using Keys = std::vector<std::string>;
    const std::vector<RunningApp> bar = {{"mail", {1}}, {"web", {2, 3}}, {"text", {4}}, {"music", {5}}};
    Check(OrderByLastUse(bar, {}, true) == Keys({"mail", "web", "text", "music"}) &&
              OrderByLastUse(bar, {}, false) == Keys({"mail", "web", "text", "music"}),
          "nothing used yet: as they are, whichever end is the last one's");
    Check(OrderByLastUse(bar, {4}, true) == Keys({"text", "mail", "web", "music"}), "the one used last comes first");
    Check(OrderByLastUse(bar, {4}, false) == Keys({"mail", "web", "music", "text"}), "or last, at the other end");
    Check(OrderByLastUse(bar, {3, 4, 2, 1}, true) == Keys({"web", "text", "mail", "music"}),
          "the latest of an application's windows counts, the one never used is at the far end");
    Check(OrderByLastUse(bar, {3, 4, 2, 1}, false) == Keys({"music", "mail", "text", "web"}),
          "the other end is the same order turned around");
    Check(OrderByLastUse(bar, {99, 5}, true).front() == "music", "a window that is not on the bar changes nothing");
    Check(OrderByLastUse({}, {1, 2}, true).empty(), "an empty bar stays empty");

    using UltraDesktop::MergeShownOrder;
    Check(MergeShownOrder({"a", "b", "c", "d"}, {"d", "b"}) == Keys({"a", "d", "c", "b"}),
          "a drag on a bar with some of the applications leaves the others where they are");
    Check(MergeShownOrder({"a", "b", "c"}, {"c", "a", "b"}) == Keys({"c", "a", "b"}), "one with all of them is the order");
    Check(MergeShownOrder({"a", "b"}, {"x", "b", "a"}) == Keys({"b", "a"}), "an application that is gone is left out");

    // Two screens beside each other, the main one on the left, and a third
    // above them that has no taskbar.
    using UltraDesktop::TaskbarOfWindow;
    using UltraDesktop::TaskbarScreen;
    const std::vector<TaskbarScreen> screens = {
            {0, 0, 1920, 1080, true}, {1920, 0, 1280, 1024, true}, {0, -1080, 1920, 1080, false}};
    Check(TaskbarOfWindow(100, 100, 800, 600, screens) == 0, "a window is on its own screen's taskbar");
    Check(TaskbarOfWindow(2000, 100, 800, 600, screens) == 1, "also on the second screen");
    Check(TaskbarOfWindow(1700, 100, 800, 600, screens) == 1, "one across two screens on the one with the most of it");
    Check(TaskbarOfWindow(100, -900, 800, 600, screens) == 0, "one on a screen without a taskbar on the main one's");
    Check(TaskbarOfWindow(9000, 9000, 800, 600, screens) == 0 && TaskbarOfWindow(0, 0, 0, 0, screens) == 0,
          "one on no screen on the main one's");
    Check(TaskbarOfWindow(100, 100, 800, 600, {{0, 0, 1920, 1080, false}, {1920, 0, 1280, 1024, true}}) == 1,
          "with no taskbar on the main screen, on the first there is");
    Check(TaskbarOfWindow(100, 100, 800, 600, {}) == 0, "no screens, no other taskbar");

    DesktopSettings settings;
    Check(settings.appsShown == "all", "every taskbar shows every application by default");
    settings.appsShown = "screen";
    {
        DesktopSettings kept, wrong;
        Check(kept.FromJson(settings.ToJson()) && kept.appsShown == "screen", "its own screen's is kept across a save");
        Check(wrong.FromJson(R"({"appsShown":"some"})") && wrong.appsShown == "all", "an unknown value reads as all");
    }
    Check(settings.appOrder == "automatic", "the applications are ordered by last use by default");
    Check(settings.LastUsedFirst(true) && !settings.LastUsedFirst(false),
          "the last used one is at the top of an upright bar, on the right of a lying one");
    settings.appOrder = "manual";
    settings.appOrderVertical = "bottom";
    settings.appOrderHorizontal = "left";
    Check(!settings.LastUsedFirst(true) && settings.LastUsedFirst(false), "each place can be the other end");
    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()) && loaded.appOrder == "manual" && loaded.appOrderVertical == "bottom" &&
              loaded.appOrderHorizontal == "left",
          "the order and the two places are kept across a save");
    DesktopSettings odd;
    Check(odd.FromJson(R"({"appOrder":"random","appOrderVertical":"left","appOrderHorizontal":"top"})") &&
              odd.appOrder == "automatic" && odd.appOrderVertical == "top" && odd.appOrderHorizontal == "right",
          "unknown values read as the defaults");
}

// Each screen's bars: the main screen's are the settings a file has always
// had, the others' an entry each, by the monitor's name or its place.
void TestScreenBars() {
    std::cout << "\nThe bars of each screen\n";
    DesktopSettings settings;
    ScreenBars main = settings.MainBars();
    Check(main.layout == "bars" && main.taskbar && main.toolbar && main.taskbarEdge == TaskbarEdge::Left &&
              main.toolbarEdge == TaskbarEdge::Right,
          "the main screen has the taskbar on the left and the toolbar on the right");
    Check(settings.BarsOn("HDMI-1").Empty(), "another screen shows the wallpaper alone until it is given bars");

    main.toolbar = false;
    main.taskbarEdge = TaskbarEdge::Right;
    settings.SetBarsOn(main);
    Check(!settings.toolbarShown && settings.taskbarEdge == TaskbarEdge::Right && settings.screens.empty(),
          "the main screen's bars are the settings of their own, not an entry");
    ScreenBars other;
    other.screen = "HDMI-1";
    other.layout = "dock";
    other.toolbarEdge = TaskbarEdge::Bottom;
    settings.SetBarsOn(other);
    other.layout = "panel";
    settings.SetBarsOn(other);
    Check(settings.screens.size() == 1 && settings.BarsOn("HDMI-1") == other, "one entry a screen, the latest");

    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()) && loaded.MainBars() == settings.MainBars() &&
              loaded.screens == settings.screens,
          "every screen's bars are kept across a save");
    DesktopSettings old;
    Check(old.FromJson(R"({"layout":"dock","taskbarEdge":"top"})") && old.MainBars().layout == "dock" &&
              old.MainBars().taskbarEdge == TaskbarEdge::Top && old.taskbarShown && old.toolbarShown &&
              old.screens.empty(),
          "a file from before has its bars on the main screen, both shown");
    DesktopSettings odd;
    Check(odd.FromJson(R"({"toolbarEdge":"middle","screens":[{"layout":"dock"},7,)"
                       R"({"screen":"DP-1","layout":"cube","taskbar":true,"taskbarEdge":"up"}]})") &&
              odd.toolbarEdge == TaskbarEdge::Right && odd.screens.size() == 1 && odd.screens[0].layout == "bars" &&
              odd.screens[0].taskbar && !odd.screens[0].toolbar && odd.screens[0].taskbarEdge == TaskbarEdge::Left,
          "an entry without a screen is dropped, unknown values read as the defaults");

    Check(DesktopScreenKey("DP-2", 0, 0, 2560, 1440) == "DP-2", "a screen is kept by its name");
    Check(DesktopScreenKey("", 1920, 0, 1920, 1080) == "1920x1080+1920+0" &&
              DesktopScreenKey("", -1280, 40, 1280, 1024) == "1280x1024-1280+40",
          "without a name, by its size and place");
    bool edges = true;
    for (const TaskbarEdge edge : {TaskbarEdge::Left, TaskbarEdge::Top, TaskbarEdge::Bottom, TaskbarEdge::Right}) {
        TaskbarEdge read = TaskbarEdge::Left;
        edges = edges && ParseTaskbarEdge(TaskbarEdgeName(edge), read) && read == edge;
    }
    Check(edges, "the four edges read back by their names");
}

void TestStartupDefaults() {
    std::cout << "\nWhat starts with the desktop by default\n";
    DesktopSettings fresh;
    Check(fresh.StartsWithDesktop("UltraNotifications"), "a new desktop starts UltraNotifications (the bell counts)");
    Check(!fresh.StartsWithDesktop("UltraClipboard") && !fresh.StartsWithDesktop("ChatCube"),
          "and nothing else");

    // A settings file from before the default: given it once.
    DesktopSettings old;
    std::string error;
    Check(old.FromJson(R"({"taskbarEdge":"left","startWithDesktop":["UltraMail"]})", &error),
          "a settings file from before the default reads" + (error.empty() ? "" : ": " + error));
    Check(old.StartsWithDesktop("UltraMail") && old.StartsWithDesktop("UltraNotifications"),
          "it keeps what it had, and gains UltraNotifications once");

    // Unticked afterwards: the choice holds through a save.
    old.SetStartsWithDesktop("UltraNotifications", false);
    DesktopSettings reread;
    Check(reread.FromJson(old.ToJson(), &error), "the settings read back");
    Check(!reread.StartsWithDesktop("UltraNotifications") && reread.StartsWithDesktop("UltraMail"),
          "UltraNotifications unticked stays unticked");

    // A file from after UltraNotifications' default but before UltraSnip's
    // gains UltraSnip once, and keeps it unticked after that.
    DesktopSettings level1;
    Check(level1.FromJson(R"({"startWithDesktop":["UltraMail"],"startupDefaults":1})", &error) &&
              level1.StartsWithDesktop("UltraSnip") && level1.StartsWithDesktop("UltraMail") &&
              !level1.StartsWithDesktop("UltraNotifications"),
          "a file at the first default gains UltraSnip once, and nothing else");
    level1.SetStartsWithDesktop("UltraSnip", false);
    DesktopSettings level1Again;
    Check(level1Again.FromJson(level1.ToJson(), &error) && !level1Again.StartsWithDesktop("UltraSnip"),
          "UltraSnip unticked stays unticked");

    // An empty list written with the defaults applied means none.
    DesktopSettings none;
    Check(none.FromJson(R"({"startWithDesktop":[],"startupDefaults":2})", &error) &&
              none.startWithDesktop.empty(),
          "an empty list, the defaults applied, starts nothing");
}

void TestBatteryAndRamDisc() {
    std::cout << "\nThe battery's badge and the RAM disc button\n";
    DesktopSettings fresh;
    Check(fresh.batteryPercent, "the battery shows its percentage by default");
    Check(fresh.ramDiscPath == kRamDiscFromFiler, "the RAM disc button asks UltraFiler by default");
    fresh.batteryPercent = false;
    DesktopSettings reread;
    std::string error;
    Check(reread.FromJson(fresh.ToJson(), &error) && !reread.batteryPercent,
          "the percentage switched off survives a save");
    DesktopSettings old;
    Check(old.FromJson(R"({"ramDiscPath":"/dev/shm"})", &error) && old.ramDiscPath == kRamDiscFromFiler &&
              old.batteryPercent,
          "the earlier /dev/shm default reads as UltraFiler's RAM disc; no batteryPercent means on");
    DesktopSettings custom;
    Check(custom.FromJson(R"({"ramDiscPath":"/mnt/fast","batteryPercent":false})", &error) &&
              custom.ramDiscPath == "/mnt/fast" && !custom.batteryPercent,
          "a folder of the user's own and the percentage off are kept");

    std::cout << "\nThe info bar's icons\n";
    DesktopSettings bar;
    bool allShown = true;
    for (const InfoItem& item : DesktopSettings::InfoItems()) allShown = allShown && bar.ShowsInfoItem(item.id);
    Check(allShown && bar.hiddenInfoItems.empty(), "every icon shows by default");
    bar.SetShowsInfoItem("vpn", false);
    bar.SetShowsInfoItem("vpn", false);
    bar.SetShowsInfoItem("tray", false);
    Check(bar.hiddenInfoItems == std::vector<std::string>({"vpn", "tray"}), "hidden once each");
    DesktopSettings barAgain;
    Check(barAgain.FromJson(bar.ToJson(), &error) && !barAgain.ShowsInfoItem("vpn") &&
              !barAgain.ShowsInfoItem("tray") && barAgain.ShowsInfoItem("wifi"),
          "the hidden icons survive a save");
    barAgain.SetShowsInfoItem("vpn", true);
    Check(barAgain.ShowsInfoItem("vpn") && barAgain.hiddenInfoItems.size() == 1, "an icon shown again");
    DesktopSettings doubled;
    Check(doubled.FromJson(R"({"hiddenInfoItems":["mail","mail","future-thing"]})", &error) &&
              doubled.hiddenInfoItems == std::vector<std::string>({"mail", "future-thing"}),
          "a repeated id is read once; an id this desktop does not know is kept");

    // ChatCube's unread messages: an item of its own, after Email.
    const std::vector<InfoItem>& items = DesktopSettings::InfoItems();
    // A file from before the upload and download icons were removed.
    Check(std::none_of(items.begin(), items.end(),
                       [](const InfoItem& item) {
                           const std::string id = item.id;
                           return id == "upload" || id == "download";
                       }),
          "there are no upload and download icons");
    DesktopSettings older;
    Check(older.FromJson(R"({"hiddenInfoItems":["upload","vpn"],"trafficMinutes":60,"trafficIconColors":false})",
                         &error) &&
              !older.ShowsInfoItem("vpn") && older.ShowsInfoItem("lan") &&
              older.ToJson().find("traffic") == std::string::npos,
          "a file that still has them, and their settings, is read; the settings are not written again");
    const auto chat = std::find_if(items.begin(), items.end(),
                                   [](const InfoItem& item) { return std::string(item.id) == "chat"; });
    Check(chat != items.end() && chat != items.begin() && std::string(std::prev(chat)->id) == "mail",
          "the Chat item is listed, right after Email");
    Check(chat != items.end() && InfoItemTitle("chat") == "Chat" &&
              InfoItemLabel(*chat) == "Chat - the unread messages from ChatCube",
          "the Chat item has its title and its label for UOS-Settings");
    DesktopSettings noChat;
    noChat.SetShowsInfoItem("chat", false);
    DesktopSettings noChatAgain;
    Check(noChatAgain.FromJson(noChat.ToJson(), &error) && !noChatAgain.ShowsInfoItem("chat") &&
              noChatAgain.ShowsInfoItem("mail"),
          "the Chat item switched off survives a save");

    std::cout << "\nThe tray icons with a place on the info bar\n";
    DesktopSettings tray;
    Check(tray.trayOnBar.empty() && !tray.TrayIconOnBar("ChatCube"),
          "no program's tray icon is on the bar by itself");
    tray.SetTrayIconOnBar("ChatCube", true);
    tray.SetTrayIconOnBar("ChatCube", true);
    tray.SetTrayIconOnBar("Teams", true);
    tray.SetTrayIconOnBar("", true);
    Check(tray.trayOnBar == std::vector<std::string>({"ChatCube", "Teams"}), "put there once each, never a nameless one");
    DesktopSettings trayAgain;
    Check(trayAgain.FromJson(tray.ToJson(), &error) && trayAgain.TrayIconOnBar("ChatCube") &&
              trayAgain.TrayIconOnBar("Teams") && !trayAgain.TrayIconOnBar("OneDrive"),
          "the choice survives a save");
    trayAgain.SetTrayIconOnBar("ChatCube", false);
    Check(!trayAgain.TrayIconOnBar("ChatCube") && trayAgain.trayOnBar.size() == 1, "and an icon is taken off again");
    Check(DesktopSettings::TrayProgram("ChatCube", "ChatCube: 2 unread") == "ChatCube" &&
              DesktopSettings::TrayProgram("", "Backup") == "Backup",
          "kept by the program's name, or by the tooltip of a program that gives none");
}

// The battery warnings: the two levels kept across a save, and when a
// reading calls for a warning.
void TestBatteryWarnings() {
    std::cout << "\nThe battery warnings\n";
    DesktopSettings settings;
    Check(settings.batteryLowPercent == 25 && settings.batteryCriticalPercent == 5,
          "a new settings file warns at 25 % and at 5 %");
    settings.batteryLowPercent = 40;
    settings.batteryCriticalPercent = 0;
    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()) && loaded.batteryLowPercent == 40 && loaded.batteryCriticalPercent == 0,
          "the levels, and a warning switched off, are kept across a save");
    DesktopSettings odd;
    Check(odd.FromJson(R"({"batteryLowPercent":10,"batteryCriticalPercent":30})") && odd.batteryLowPercent == 10 &&
                  odd.batteryCriticalPercent == 9,
          "a second level above the first reads as just below it");
    Check(odd.FromJson(R"({"batteryLowPercent":250,"batteryCriticalPercent":-4})") && odd.batteryLowPercent == 99 &&
                  odd.batteryCriticalPercent == 0,
          "a level out of range is brought into it");

    const BatteryWarning none = BatteryWarning::NoWarning;
    BatteryWatch watch;
    Check(watch.Update(true, 60, false, 25, 5) == none, "a battery above both levels warns of nothing");
    Check(watch.Update(true, 26, false, 25, 5) == none, "nor one percent above the first");
    Check(watch.Update(true, 25, false, 25, 5) == BatteryWarning::Low, "reaching the first level is the first warning");
    Check(watch.Update(true, 24, false, 25, 5) == none && watch.Update(true, 12, false, 25, 5) == none,
          "given once, not at every reading below it");
    Check(watch.Update(true, 26, false, 25, 5) == none && watch.Update(true, 25, false, 25, 5) == none,
          "a reading wavering around the level does not warn again");
    Check(watch.Update(true, 5, false, 25, 5) == BatteryWarning::Critical, "reaching the second level is the second warning");
    Check(watch.Update(true, 4, false, 25, 5) == none && watch.Raised() == BatteryWarning::Critical,
          "given once too, and still standing");
    Check(watch.Update(true, 4, true, 25, 5) == none && watch.Raised() == none, "charging takes the warning away");
    Check(watch.Update(true, 6, true, 25, 5) == none, "and nothing warns while charging");
    Check(watch.Update(true, 6, false, 25, 5) == BatteryWarning::Low, "the plug pulled under the first level warns again");
    Check(watch.Update(true, 28, false, 25, 5) == none && watch.Raised() == none &&
                  watch.Update(true, 25, false, 25, 5) == BatteryWarning::Low,
          "three percent above the level it is armed again");

    BatteryWatch start;
    Check(start.Update(true, 3, false, 25, 5) == BatteryWarning::Critical,
          "a battery already under both levels gets the second warning only");
    BatteryWatch firstOff;
    Check(firstOff.Update(true, 20, false, 0, 5) == none && firstOff.Update(true, 5, false, 0, 5) == BatteryWarning::Critical,
          "the first warning switched off leaves the second");
    BatteryWatch secondOff;
    Check(secondOff.Update(true, 20, false, 25, 0) == BatteryWarning::Low && secondOff.Update(true, 1, false, 25, 0) == none,
          "the second switched off leaves the first");
    BatteryWatch raisedLevel;
    Check(raisedLevel.Update(true, 35, false, 25, 5) == none && raisedLevel.Update(true, 35, false, 40, 5) == BatteryWarning::Low,
          "a level raised above the battery's warns at once");
    BatteryWatch mains;
    Check(mains.Update(false, -1, false, 25, 5) == none && mains.Update(true, -1, false, 25, 5) == none,
          "no battery, or a level not read, warns of nothing");
}

// While nobody is at the computer: the three times kept across a save, and
// what a reading of the idle time calls for.
void TestIdleWatch() {
    std::cout << "\nDimming and suspending on idle\n";
    DesktopSettings settings;
    Check(settings.idleDimMinutes == 5 && settings.idleSuspendBatteryMinutes == 15 &&
                  settings.idleSuspendMainsMinutes == 0,
          "a new settings file dims after 5 minutes, suspends after 15 on the battery, never on mains power");
    settings.idleDimMinutes = 0;
    settings.idleSuspendBatteryMinutes = 30;
    settings.idleSuspendMainsMinutes = 120;
    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()) && loaded.idleDimMinutes == 0 && loaded.idleSuspendBatteryMinutes == 30 &&
                  loaded.idleSuspendMainsMinutes == 120,
          "the times, and \"never\", are kept across a save");
    Check(loaded.FromJson(R"({"idleDimMinutes":-3,"idleSuspendBatteryMinutes":99999})") && loaded.idleDimMinutes == 0 &&
                  loaded.idleSuspendBatteryMinutes == kIdleLongestMinutes,
          "a time out of range is brought into it");

    Check(IdleDimmedBrightness(100) == 30 && IdleDimmedBrightness(50) == 15, "a dimmed screen keeps 30 % of its brightness");
    Check(IdleDimmedBrightness(2) == 1 && IdleDimmedBrightness(1) == -1 && IdleDimmedBrightness(-1) == -1,
          "never down to nothing, and not at all with no backlight");

    const IdleAction none = IdleAction::NoAction;
    {
        IdleWatch watch;   // dim after 5, suspend after 15 on the battery, never on mains
        Check(watch.Update(10, true, false, 5, 15, 0) == none && watch.Update(299, true, false, 5, 15, 0) == none,
              "nothing happens before the dimming time");
        Check(!watch.AboutToAct(299, true, 5, 15, 0) && watch.AboutToAct(300, true, 5, 15, 0),
              "the inhibitors are only asked for once a time is reached");
        Check(watch.Update(300, true, false, 5, 15, 0) == IdleAction::Dim && watch.Dimmed(), "the screen is dimmed at it");
        Check(watch.Update(301, true, false, 5, 15, 0) == none && !watch.AboutToAct(600, true, 5, 15, 0),
              "once, not at every reading after it");
        Check(watch.Update(899, true, false, 5, 15, 0) == none, "nothing more before the suspend time");
        Check(watch.Update(900, true, false, 5, 15, 0) == IdleAction::Suspend, "the computer is suspended at it");
        Check(watch.Update(905, true, false, 5, 15, 0) == none && watch.Update(4000, true, false, 5, 15, 0) == none,
              "a computer that woke untouched is not suspended again");
        Check(watch.Update(2, true, false, 5, 15, 0) == IdleAction::Restore && !watch.Dimmed(),
              "the person's return lights the screen again");
        Check(watch.Update(3, true, false, 5, 15, 0) == none, "once");
        Check(watch.Update(300, true, false, 5, 15, 0) == IdleAction::Dim &&
                      watch.Update(900, true, false, 5, 15, 0) == IdleAction::Suspend,
              "and the next stretch of idleness dims and suspends again");
    }
    {
        IdleWatch watch;
        Check(watch.Update(3600, false, false, 5, 15, 0) == IdleAction::Dim &&
                      watch.Update(7200, false, false, 5, 15, 0) == none,
              "on mains power, with \"never\" there, the screen is dimmed and the computer stays on");
        Check(watch.Update(7201, true, false, 5, 15, 0) == IdleAction::Suspend,
              "pulling the plug brings the battery's time into force");
    }
    {
        IdleWatch watch;
        Check(watch.Update(3600, false, false, 5, 15, 60) == IdleAction::Suspend, "mains power has its own time");
        Check(watch.Update(3601, false, false, 5, 15, 60) == IdleAction::Dim,
              "a first reading past both times suspends, then dims");
    }
    {
        IdleWatch watch;
        Check(watch.Update(1000, true, true, 5, 15, 0) == none && !watch.Dimmed(),
              "a film playing: neither dimmed nor suspended");
        Check(watch.Update(1001, true, false, 5, 15, 0) == IdleAction::Suspend, "until the film has ended");
        watch = IdleWatch();
        Check(watch.Update(300, true, false, 5, 15, 0) == IdleAction::Dim &&
                      watch.Update(400, true, true, 5, 15, 0) == none && watch.Dimmed(),
              "a screen already dimmed is not lit by a program's wish");
        Check(watch.Update(1, true, true, 5, 15, 0) == IdleAction::Restore, "only by the person");
    }
    {
        IdleWatch watch;
        Check(watch.Update(5000, true, false, 0, 0, 0) == none && !watch.AboutToAct(5000, true, 0, 0, 0),
              "everything set to \"never\": nothing is done");
        Check(watch.Update(-1, true, false, 5, 15, 0) == none, "nor while the idle time is unknown");
        Check(watch.Update(300, true, false, 5, 15, 0) == IdleAction::Dim &&
                      watch.Update(301, true, false, 0, 15, 0) == IdleAction::Restore,
              "dimming switched off while the screen is dim lights it again");
        Check(watch.Update(300, true, false, 5, 15, 0) == IdleAction::Dim &&
                      watch.Update(-1, true, false, 5, 15, 0) == IdleAction::Restore,
              "as does an idle time that can no longer be read");
        Check(watch.Update(200, true, false, 10, 3, 0) == IdleAction::Suspend && !watch.Dimmed(),
              "a suspend time shorter than the dimming time suspends an undimmed screen");
    }
}

void TestProgramNumbers() {
    std::cout << "\nA program's number on its taskbar button\n";
    Check(BareProgramName("/usr/share/applications/ChatCube.desktop", true) == "chatcube" &&
              BareProgramName("ChatCube.exe", false) == "chatcube" && BareProgramName("ChatCube", false) == "chatcube" &&
              BareProgramName("", true).empty(),
          "a name is compared bare: no folder, .desktop or .exe, lower case");

    DesktopWindowInfo window;
    window.appClass = "ChatCube";
    window.appName = "chatcube";
    UCDesktopEntry entry;
    entry.entryFile = "/usr/share/applications/org.ultraos.ChatCube.desktop";
    entry.startupWMClass = "ChatCube";
    entry.program = "/usr/bin/chatcube";
    Check(ProgramNames(&window, nullptr) == std::vector<std::string>({"chatcube"}),
          "a window's class and instance, once each");
    Check(ProgramNames(nullptr, &entry) == std::vector<std::string>({"chatcube", "org.ultraos.chatcube"}),
          "an entry's StartupWMClass=, file and program, once each");
    Check(ProgramNames(nullptr, nullptr).empty(), "nothing to go by, no names");

    // The desktop notices: the programs' own counts, not the bell's.
    DesktopNotice chatNotice{"ChatCube", 4, "", 1700000000};
    DesktopNotice mailNotice{"UltraMail", 12, "12 unread", 1700000000};
    DesktopNotice bell{"UltraNotifications", 9, "9 unread notifications", 1700000000,
                       DesktopNoticeKind::TotalOfOthers};
    DesktopNotice otherTotal{"SomeHub", 5, "", 1700000000, DesktopNoticeKind::TotalOfOthers};
    DesktopNotice zero{"UltraClipboard", 0, "", 1700000000};
    DesktopNotice never{"Other", 3, "", 0};
    const std::map<std::string, int> notices =
            ProgramNotices({chatNotice, mailNotice, bell, otherTotal, zero, never});
    Check(notices == std::map<std::string, int>({{"chatcube", 4}, {"ultramail", 12}}),
          "ChatCube's and UltraMail's notices are their numbers; a total of others', a 0 and an unpublished one are not");
    Check(!NoticeIsProgramNumber(bell) && !NoticeIsProgramNumber(otherTotal) && NoticeIsProgramNumber(chatNotice),
          "a notice that totals other programs' counts says so itself - any publisher, no list of names");

    const std::vector<std::string> chatNames = ProgramNames(&window, &entry);
    Check(ProgramNumber(chatNames, {}, 0, notices) == 4, "a running ChatCube's number from its notice");
    Check(ProgramNumber(chatNames, {{"ChatCube.desktop", 6}}, 0, notices) == 6,
          "the larger of the two sources: its icon's 6 over the notice's 4");
    Check(ProgramNumber(chatNames, {}, 7, notices) == 7, "the window's own number (CountFor) counts");
    Check(ProgramNumber(ProgramNames(nullptr, &entry), {{"org.ultraos.ChatCube.desktop", 2}}, 0, {}) == 2,
          "a pin's number by its entry's file name");
    DesktopWindowInfo windowsWindow;
    windowsWindow.appClass = "UltraMail.exe";
    Check(ProgramNumber(ProgramNames(&windowsWindow, nullptr), {}, 0, notices) == 12,
          "on Windows a window's program, with .exe, finds UltraMail's notice");
    DesktopWindowInfo bellWindow;
    bellWindow.appClass = "UltraNotifications";
    Check(ProgramNumber(ProgramNames(&bellWindow, nullptr), {}, 0, notices) == 0,
          "UltraNotifications' own button shows no number");
    DesktopWindowInfo other;
    other.appClass = "Firefox";
    Check(ProgramNumber(ProgramNames(&other, nullptr), {{"ChatCube.desktop", 6}}, 0, notices) == 0,
          "another program's numbers are not this one's");
}

// UltraToDo's board is a window of another program: known by its title.
void TestToDoBoard() {
    std::cout << "UltraToDo's board\n";
    Check(DesktopSettings::IsToDoBoard("UltraToDo", "UltraToDo"), "the board");
    Check(DesktopSettings::IsToDoBoard("UltraToDo", "(12) UltraToDo"), "the board with overdue tasks");
    Check(DesktopSettings::IsToDoBoard("ultratodo.exe", "UltraToDo"), "the board on Windows");
    Check(!DesktopSettings::IsToDoBoard("UltraToDo", "UltraToDo 0.1.5"), "its normal window has the version");
    Check(!DesktopSettings::IsToDoBoard("UltraToDo", "(2) UltraToDo 0.1.5"), "also with overdue tasks");
    Check(!DesktopSettings::IsToDoBoard("UltraToDo", "About UltraToDo"), "nor is a dialog of its the board");
    Check(!DesktopSettings::IsToDoBoard("UltraToDo", ""), "a window without a title is not taken for it");
    Check(!DesktopSettings::IsToDoBoard("Firefox", "UltraToDo"), "a web page of that name is not the board");
}

int main() {
    std::cout << "UltraDesktopAppCategoriesTest\n";
    TestFreedesktopCategories();
    TestGames();
    TestWindowsShortcuts();
    TestWindowsStartMenu();
    TestMacOS();
    TestPopularApplications();
    TestGrouping();
    TestFoldersAndMoves();
    TestMacOSFolders();
    TestSettings();
    TestToolOrder();
    TestToDoBoard();
    TestPinnedAndSuite();
    TestStartupDefaults();
    TestLayout();
    TestDockSettings();
    TestChooseLayoutIn();
    TestAppOrder();
    TestScreenBars();
    TestBatteryAndRamDisc();
    TestBatteryWarnings();
    TestIdleWatch();
    TestProgramNumbers();
    std::cout << (g_failures == 0 ? "All passed\n" : std::to_string(g_failures) + " failed\n");
    return g_failures == 0 ? 0 : 1;
}

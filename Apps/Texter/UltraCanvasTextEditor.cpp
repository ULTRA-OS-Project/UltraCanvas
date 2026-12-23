// Apps/Texter/UltraCanvasTextEditor.cpp
// Complete text editor implementation with multi-file tabs and autosave
// Version: 2.17.0 - View > Tab List Order: the tab bar's drop-down list with the tab used last
//                   first (the default), in the bar's order or alphabetical; kept in config.ini.
//                   It and Dark Mode: Document Background reach every open window at once
//                   (onSharedSettingsChanged, ApplySharedSettings)
// Version: 2.16.1 - a window after the first (New Window) opens over the editor it came from, on
//                   its monitor
// Version: 2.16.0 - LineCountOf (a host asks whether a file it handed over was read)
// Version: 2.15.1 - a tab dragged out and let go over its own window stays in that window instead
//                  of opening a new one; ScreenPointFromEvent, ContentContainsScreenPoint
// Version: 2.15.0 - the theme is this program's own choice: View > Theme (System, Light, Dark) and Toggle Theme set the
//                  application's look (SetAppLook) instead of writing Appearance.conf, which changed every application
// Version: 2.14.1 - Go to Line brings the status bar's Line / Col up to date
// Version: 2.14.0 - View > Navigator (F5): the document navigator at the left of a word-processing tab
// Version: 2.13.0 - a document saved as .odp / .otp / .fodp is laid out as a deck too
// Version: 2.12.0 - a document saved as .pptx is laid out as a deck (a slide per first-level heading);
//                   the deck a tab was opened from is not written over with its outline
// Version: 2.11.0 - a password-protected document or deck (.docx, .odt, .pptx, .odp) asks for its
//                   password - the framework's prompt, asked again after a wrong one - and opens;
//                   saved again as .docx it keeps the password, and an .odt with one is not saved
//                   unprotected
// Version: 2.10.1 - a password-protected .odt says so instead of opening as a hex dump
// Version: 2.10.0 - a PowerPoint deck (.pptx and kin) or an OpenDocument presentation (.odp,
//                   .otp, .fodp) opens as the outline of its slides, as the Open dialog's
//                   "Documents" promised, not as a hex dump; saving one back to a deck type
//                   is refused rather than writing plain text over the deck
// Version: 2.10.0 - the setting for correcting misspelled words while typing ("spellAutoCorrect")
// Version: 2.9.0 - closing with unsaved files lists them (name, folder) in the question, as the file
//                  display lists the files of a delete; saving them shows each file's tab before its
//                  Save dialog (painted before the dialog opens), and a save that fails shows its tab
//                  before saying so; closing one tab with unsaved changes shows that tab before asking
//                  (the close stays in progress until the question is answered)
// Version: 2.8.0 - a window started dark has dark chrome (the theme was only laid over it on a change);
//                  View > Dark Mode: Document Background (dark / light grey / white text tabs under a dark look)
// Version: 2.7.0 - the status bar shows which dictionary the active document is spell checked against; a click opens the Spelling menu
// Version: 2.6.0 - the look is the framework theme's: taken at construction and on every theme change; ToggleTheme writes
//                  Appearance.conf's look (or flips the Light / Dark policy of a --dark run); darkTheme no longer saved
// Version: 2.5.1 - a failed save says why in a whole translated sentence (SaveFailureReason no longer puts an English phrase into "The file {0}.")
// Version: 2.5.0 - every text a person reads goes through Tr / TrF / TrN (the menus,
//                  the toolbars' tooltips, the dialogs, the status line, the About box);
//                  Help > Translate UltraTexter... opens the localisation editor
// Version: 2.4.1 - HasOpenFile / FindDocumentIndexByPath: the already-open check
//                  of OpenFile, also asked across windows for a file a second
//                  start hands over
// Version: 2.4.0 - Word documents are read and written through FileLoader
//                  (LoadTextDocument, SaveTextDocument), and the dialogs offer its
//                  text document and picture types
// Version: 2.3.6 - the autosave folder comes from the framework's data folder rule
//                  (UltraCanvasDataFolder), every variable read as UTF-8
// Version: 2.3.5 - the Recent files menu opens anchored to its toolbar button
// Version: 2.3.4 - Dark-theme menus take the dark menu style's separators, outline
//                  and shortcut colours
// Version: 2.3.3 - The profile folder and comment author read as UTF-8
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCanvasContainer.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasSpacer.h"
#include "CSSLayout/CSSLayout.h"
#include "UltraCanvasTextEditor.h"
#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasLanguageDetect.h"
#include "UltraCanvasDataFolder.h"   // UltraCanvasDataFolder
#include "UltraCanvasMenu.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListDelegate.h"
#include "UltraCanvasTextEditorHelpers.h"
#include "UltraCanvasGoToLineDialog.h"
#include "UltraCanvasEncoding.h"
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasRichTextPrint.h"
#include "IODeviceManager/UltraCanvasIODevicePrintDialog.h"
#include "UltraCanvasFileLoader.h"
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasUtils.h"
//#include "UltraCanvasDialogManager.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <algorithm>
#include <filesystem>
#include <ctime>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <cmath>
#include <unordered_set>
#include <map>
#include <fmt/os.h>
#include "UltraCanvasDebug.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasFileError.h"   // FileWriteFailureReason
#include "UltraCanvasPresentationPptx.h"   // IsPptxExtension
#include "UltraCanvasPresentationOdp.h"    // IsOdpExtension
#include "UltraCanvasOdfEncryption.h"      // IsEncryptedOdfPackage
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasLocalisationEditor.h"

// ULTRATEXTER_VERSION comes from the build alone: CMake reads the first line
// of Docs/Texter/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and passes it
// as a compile definition. No fallback here, so a build that lost it
// fails instead of reporting a wrong number.
#ifndef ULTRATEXTER_VERSION
#error "ULTRATEXTER_VERSION is not defined: build through CMake, which reads it from Docs/Texter/CHANGELOG.md"
#endif

namespace UltraCanvas {
    // How long after a protected file is asked for the native password
    // prompt comes up: long enough for the window to be on screen first.
    constexpr unsigned int kPasswordPromptDelayMs = 300;
    std::string UltraCanvasTextEditor::version = ULTRATEXTER_VERSION;
    
namespace {
    // The theme's colours for the menus' outline, separators, shortcuts,
    // disabled entries and shadow. The editor colours its menubar's
    // background, text and hover itself; the rest come from the matching
    // MenuStyle, whose hairlines are tinted for its own background (a dark
    // separator on the dark theme would vanish), and reach the submenus,
    // which take the menubar's style.
    void ApplyMenuLineColors(MenuStyle& ms, const MenuStyle& theme) {
        ms.borderColor       = theme.borderColor;
        ms.separatorColor    = theme.separatorColor;
        ms.shortcutColor     = theme.shortcutColor;
        ms.disabledTextColor = theme.disabledTextColor;
        ms.headerTextColor   = theme.headerTextColor;
        ms.shadowColor       = theme.shadowColor;
    }

    // The autosave folder: UltraTexter under the framework's data folder rule
    // (UltraCanvasDataFolder.h - %APPDATA%, Application Support, $XDG_DATA_HOME
    // or ~/.local/share), every variable read as UTF-8 since the folder is
    // opened through PathFromUtf8. The temp folder when the environment names
    // no home. With a trailing separator, as every caller appends a name.
    std::string GetAppDataDirectory() {
        std::filesystem::path dir = UltraCanvasDataFolder("UltraTexter");
        if (dir.empty()) {
            std::error_code ec;
            dir = std::filesystem::temp_directory_path(ec) / "UltraTexter";
        }
        return PathToUtf8(dir) + "/";
    }

    // Build a Flat-style ToolbarAppearance tinted for either light or dark mode.
    // Icons in media/icons/texter/*.svg are recoloured to foregroundColor via the
    // icon-mask path (ButtonStyle::useIconAsMask -> IRenderContext::DrawMask), so a
    // single dark-ink icon set renders correctly in both light and dark themes.
    ToolbarAppearance BuildToolbarAppearance(bool dark) {
        if (!dark) {
            ToolbarAppearance app = ToolbarAppearance::Flat();
            app.foregroundColor = Color(40, 40, 40, 255);     // dark ink on light bar
            app.disabledForegroundColor = Color(170, 170, 170, 255); // greyed icons
            return app;
        }
        ToolbarAppearance app;
        app.style = ToolbarStyle::Flat;
        app.hasShadow = false;
        app.foregroundColor = Colors::White; // matches toolbarContainer dark fg
        app.backgroundColor = Color(40,  40,  40,  255); // matches toolbarContainer dark bg
        app.separatorColor  = Color(60,  60,  60,  255); // aligns with dropdown borderColor
        app.hoverBackgroundColor      = Color(65, 65, 65, 255);
        app.activeBackgroundColor     = Color(80, 80, 80, 255);
        app.disabledBackgroundColor   = Color(55, 55, 55, 255);
        app.disabledForegroundColor   = Color(110, 110, 110, 255); // greyed icons on dark bar
        return app;
    }
} // anonymous namespace

// ===== AUTOSAVE MANAGER IMPLEMENTATION =====

    std::string AutosaveManager::GetDirectory() const {
        if (!autosaveDirectory.empty()) {
            return autosaveDirectory;
        }
        return GetAppDataDirectory() + "Autosave/";
    }

    bool AutosaveManager::ShouldAutosave() const {
        if (!enabled) return false;

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastAutosaveTime);
        return elapsed.count() >= intervalSeconds;
    }

    std::string AutosaveManager::CreateBackupPath(const std::string& originalPath, int tabIndex) {
        std::string dir = GetDirectory();

        // Create directory if it doesn't exist
        try {
            std::filesystem::create_directories(UltraCanvas::PathFromUtf8(dir));
        } catch (...) {
            debugOutput << "Failed to create autosave directory: " << dir << std::endl;
            return "";
        }

        // Generate backup filename
        std::string filename;
        if (originalPath.empty()) {
            // New unsaved file
            filename = "Untitled_" + std::to_string(tabIndex) + ".autosave";
        } else {
            // Extract filename from path
            std::filesystem::path p(UltraCanvas::PathFromUtf8(originalPath));
            filename = PathToUtf8(p.filename()) + ".autosave";
        }

        // Add timestamp to make it unique
        auto now = std::chrono::system_clock::now();
        auto timestamp = std::chrono::system_clock::to_time_t(now);
        filename += "." + std::to_string(timestamp);

        return dir + filename;
    }

    bool AutosaveManager::SaveBackup(const std::string& backupPath, const std::string& content,
                                      const std::string& originalPath,
                                      const std::string& encoding,
                                      const std::string& language) {
        try {
            std::ofstream file(UltraCanvas::PathFromUtf8(backupPath), std::ios::binary);
            if (!file.is_open()) {
                return false;
            }

            // Write metadata header
            file << "ULTRATEXTER_AUTOSAVE_V1\n";
            file << "TIMESTAMP=" << std::time(nullptr) << "\n";
            if (!originalPath.empty()) {
                file << "ORIGINAL_PATH=" << originalPath << "\n";
            }
            if (!encoding.empty()) {
                file << "ENCODING=" << encoding << "\n";
            }
            if (!language.empty()) {
                file << "LANGUAGE=" << language << "\n";
            }
            file << "---CONTENT---\n";
            file << content;
            file.close();

            return true;
        } catch (const std::exception& e) {
            debugOutput << "Autosave error: " << e.what() << std::endl;
            return false;
        }
    }

    bool AutosaveManager::LoadBackup(const std::string& backupPath, std::string& content,
                                      std::string& originalPath, std::string& encoding,
                                      std::string& language) {
        try {
            std::ifstream file(UltraCanvas::PathFromUtf8(backupPath), std::ios::binary);
            if (!file.is_open()) {
                return false;
            }

            std::string line;
            // Read header
            std::getline(file, line);
            if (line != "ULTRATEXTER_AUTOSAVE_V1") {
                return false;
            }

            // Parse metadata
            originalPath.clear();
            encoding.clear();
            language.clear();
            while (std::getline(file, line)) {
                if (line == "---CONTENT---") {
                    break;
                }
                if (line.rfind("ORIGINAL_PATH=", 0) == 0) {
                    originalPath = line.substr(14);
                } else if (line.rfind("ENCODING=", 0) == 0) {
                    encoding = line.substr(9);
                } else if (line.rfind("LANGUAGE=", 0) == 0) {
                    language = line.substr(9);
                }
            }

            // Read content
            std::stringstream buffer;
            buffer << file.rdbuf();
            content = buffer.str();

            file.close();
            return true;
        } catch (const std::exception& e) {
            debugOutput << "Backup load error: " << e.what() << std::endl;
            return false;
        }
    }

    void AutosaveManager::DeleteBackup(const std::string& backupPath) {
        try {
            std::filesystem::remove(UltraCanvas::PathFromUtf8(backupPath));
        } catch (...) {
            // Ignore errors
        }
    }

    std::vector<std::string> AutosaveManager::FindExistingBackups() {
        std::vector<std::string> backups;

        try {
            std::string dir = GetDirectory();
            if (!std::filesystem::exists(UltraCanvas::PathFromUtf8(dir))) {
                return backups;
            }

            for (const auto& entry : std::filesystem::directory_iterator(UltraCanvas::PathFromUtf8(dir))) {
                if (entry.is_regular_file()) {
                    std::string filename = PathToUtf8(entry.path().filename());
                    if (filename.find(".autosave") != std::string::npos) {
                        backups.push_back(PathToUtf8(entry.path()));
                    }
                }
            }
        } catch (...) {
            // Ignore errors
        }

        return backups;
    }

    void AutosaveManager::CleanupOldBackups(int maxAgeHours) {
        try {
            std::string dir = GetDirectory();
            if (!std::filesystem::exists(UltraCanvas::PathFromUtf8(dir))) {
                return;
            }

            auto now = std::time(nullptr);
            int maxAgeSeconds = maxAgeHours * 3600;

            for (const auto& entry : std::filesystem::directory_iterator(UltraCanvas::PathFromUtf8(dir))) {
                if (entry.is_regular_file()) {
                    std::string filename = PathToUtf8(entry.path().filename());
                    if (filename.find(".autosave") != std::string::npos) {
                        auto lastWrite = std::filesystem::last_write_time(entry);
                        auto fileTime = std::chrono::system_clock::to_time_t(
                                std::chrono::time_point_cast<std::chrono::system_clock::duration>(
                                        lastWrite - std::filesystem::file_time_type::clock::now() +
                                        std::chrono::system_clock::now()
                                )
                        );

                        if (now - fileTime > maxAgeSeconds) {
                            std::filesystem::remove(entry.path());
                        }
                    }
                }
            }
        } catch (...) {
            // Ignore errors
        }
    }

// ===== DESTRUCTOR =====
    UltraCanvasTextEditor::~UltraCanvasTextEditor() {
        if (themeChangeHandler) UltraCanvasTheme::RemoveChangeHandler(themeChangeHandler);
        CancelAsyncMatchCount();
        ShutdownSpellChecker();
    }

// ===== ASYNC MATCH COUNTING =====

    void UltraCanvasTextEditor::CancelAsyncMatchCount() {
        matchCountCancel.store(true);
        if (matchCountThread.joinable()) {
            matchCountThread.join();
        }
        matchCountReady.store(false);
    }

    void UltraCanvasTextEditor::StartAsyncMatchCount(
            const std::string& searchText, bool caseSensitive, int selectionPos) {
        CancelAsyncMatchCount();

        if (searchText.empty()) {
            if (searchBar) searchBar->UpdateMatchCount(0, 0);
            return;
        }

        // Show "..." while counting
        if (searchBar) searchBar->UpdateMatchCount(0, -1);

        // Snapshot the document text for the background thread
        auto doc = GetActiveDocument();
        if (!doc || !doc->textArea) return;
        bool isHexMode = doc->textArea->GetEditingMode() == TextAreaEditingMode::Hex;
        std::string textSnapshot;
        if (isHexMode) {
            auto bytes = doc->textArea->GetRawBytes();
            textSnapshot.assign(bytes.begin(), bytes.end());
        } else {
            textSnapshot = doc->textArea->GetText();
        }

        matchCountCancel.store(false);
        matchCountReady.store(false);

        matchCountThread = std::thread(
            [this, textSnapshot = std::move(textSnapshot), searchText, caseSensitive, selectionPos, isHexMode]() {
                int count = 0;
                int currentIndex = 0;
                debugOutput << "Count matches thread started" << std::endl;
                if (isHexMode) {
                    std::string haystack = textSnapshot;
                    std::string needle = searchText;
                    if (!caseSensitive) {
                        std::transform(haystack.begin(), haystack.end(), haystack.begin(), ::tolower);
                        std::transform(needle.begin(), needle.end(), needle.begin(), ::tolower);
                    }
                    size_t pos = 0;
                    while ((pos = haystack.find(needle, pos)) != std::string::npos) {
                        if (matchCountCancel.load()) return;
                        count++;
                        if (static_cast<int>(pos) == selectionPos) {
                            currentIndex = count;
                        }
                        pos += needle.size();
                    }
                } else {
                    const std::vector<int> matches = utf8_find_all(textSnapshot, searchText, caseSensitive);
                    count = static_cast<int>(matches.size());
                    for (int i = 0; i < count; i++) {
                        if (matches[i] == selectionPos) {
                            currentIndex = i + 1;
                            break;
                        }
                    }
                }

                if (matchCountCancel.load()) return;

                {
                    std::lock_guard<std::mutex> lock(matchCountMutex);
                    pendingMatchTotal = count;
                    pendingMatchCurrent = currentIndex;
                }
                matchCountReady.store(true);

                UCEvent ev;
                ev.targetElement = this;
                ev.type = UCEventType::Redraw;
                UltraCanvasApplication::GetInstance()->PushEvent(ev);
                debugOutput << "Count matches thread finished, matches=" << pendingMatchTotal << std::endl;
            }
        );
    }

// ===== CONSTRUCTOR =====
    UltraCanvasTextEditor::UltraCanvasTextEditor(
            const TextEditorConfig& cfg)
            : UltraCanvasWindow()
            , config(cfg)
            , isDarkTheme(UltraCanvasTheme::Current().dark)
            , isDocumentClosing(false)
            , nextDocumentId(0)
            , activeDocumentIndex(-1)
            , hasCheckedForBackups(false)
            , menuBarHeight(24)
            , markdownToolbarWidth(40)
            , toolbarHeight(40)
            , statusBarHeight(22)
            , tabBarHeight(26)
    {
        configFile.EnsureConfigDirectory();
        LoadConfig();


        // Configure autosave
        autosaveManager.SetEnabled(config.enableAutosave);
        autosaveManager.SetInterval(config.autosaveIntervalSeconds);
        if (!config.autosaveDirectory.empty()) {
            autosaveManager.SetDirectory(config.autosaveDirectory);
        }

        configFile.LoadSearchHistory(searchHistory, replaceHistory);

        // Before the first document is created, so CreateNewDocument can turn
        // checking on for it straight away.
        SetupSpellChecker();

        // Setup UI components in order
        if (config.showMenuBar) {
            SetupMenuBar();
        }

        SetupTabContainer();

        SetupToolbar();
        if (!config.showToolbar && toolbarContainer) {
            toolbarContainer->SetVisible(false);
        }

        if (config.showStatusBar) {
            SetupStatusBar();
        }
        SetupSearchBar();

        SetupLayout();

        // Create initial empty document
        CreateNewDocument();

        // The chrome (menu bar, toolbars, tabs, status bar) is built in light
        // colours; the theme's look is laid over it here. Only a theme change
        // did this before, so a window that started dark kept a light menu
        // bar, toolbar and status bar. A light start keeps what it was built with.
        if (isDarkTheme) ApplyThemeToAllDocuments();

        // Handle close request internally (prompt for unsaved changes)
        onWindowClosing = [this]() -> bool {
            if (HasAnyUnsavedChanges()) {
                ConfirmCloseWithUnsavedChanges([this](bool shouldClose) {
                    // Always persist autosave + session, even if the user
                    // cancelled a Save As dialog mid-chain. If the process
                    // is force-killed later, the next launch will still
                    // restore every open tab.
                    PerformAutosave(true);
                    SaveSession();
                    if (shouldClose) {
                        PerformClose();
                    }
                });
                return false;  // Don't close yet — the callback handles it
            }
            PerformAutosave(true);
            SaveSession();
            return true;  // Allow close
        };

        UpdateTitle();
    }

// ===== SETUP METHODS =====

    void UltraCanvasTextEditor::SetupMenuBar() {
        int yPos = 0;

        // Create menu bar using MenuBuilder
        menuBar = MenuBuilder("EditorMenuBar", 0, yPos, GetWidth(), menuBarHeight)
                .SetType(MenuType::Menubar)

                        // ===== FILE MENU =====
                .AddSubmenu(Tr("File"), {
                        MenuItemData::ActionWithShortcut(Tr("New"), "Ctrl+N", NormalizePath(GetResourcesDir() + "media/icons/texter/add-document.svg"), [this]() {
                            OnFileNew();
                        }),
                        MenuItemData::ActionWithShortcut(Tr("New Window"), "Ctrl+Shift+N", NormalizePath(GetResourcesDir() + "media/icons/texter/add-document.svg"), [this]() {
                            if (onNewWindowRequest) onNewWindowRequest();
                        }),
                        MenuItemData::Submenu(Tr("New from Template"), NormalizePath(GetResourcesDir() + "media/icons/texter/add-document.svg"),
                            [this]() -> std::vector<MenuItemData> {
                                std::vector<MenuItemData> items;
                                if (config.documentTemplates.empty()) {
                                    MenuItemData emptyItem;
                                    emptyItem.type = MenuItemType::Action;
                                    emptyItem.label = Tr("(No templates configured)");
                                    emptyItem.enabled = false;
                                    items.push_back(emptyItem);
                                } else {
                                    for (const auto& tpl : config.documentTemplates) {
                                        DocumentTemplate tplCopy = tpl;
                                        items.push_back(MenuItemData::Action(tpl.name, "-",
                                            [this, tplCopy]() {
                                                CreateDocumentFromTemplate(tplCopy);
                                            }));
                                    }
                                }
                                return items;
                            }),
                        MenuItemData::ActionWithShortcut(Tr("Open..."), "Ctrl+O", NormalizePath(GetResourcesDir() + "media/icons/texter/folder-open.svg"), [this]() {
                            OnFileOpen();
                        }),
                        [this]() {
                            auto recentFolders = MenuItemData::Submenu(Tr("Open recent folder"), NormalizePath(GetResourcesDir() + "media/icons/texter/folder-open.svg"),
                            [this]() -> std::vector<MenuItemData> {
                                std::vector<MenuItemData> items;

                                // Walk recentFiles (newest-first), collect up to 20 unique
                                // parent folders preserving recency, then sort alphabetically.
                                constexpr int kMaxRecentFolders = 20;
                                RefreshRecentFiles();
                                std::vector<std::string> folders;
                                std::unordered_set<std::string> seen;
                                for (const auto& filePath : recentFiles) {
                                    std::filesystem::path p(UltraCanvas::PathFromUtf8(filePath));
                                    std::string folder = PathToUtf8(p.parent_path());
                                    if (folder.empty()) continue;
                                    if (seen.insert(folder).second) {
                                        folders.push_back(folder);
                                        if (static_cast<int>(folders.size()) >= kMaxRecentFolders) break;
                                    }
                                }
                                std::sort(folders.begin(), folders.end());

                                if (folders.empty()) {
                                    MenuItemData emptyItem;
                                    emptyItem.type = MenuItemType::Action;
                                    emptyItem.label = Tr("(No recent folders)");
                                    emptyItem.enabled = false;
                                    items.push_back(emptyItem);
                                } else {
                                    for (const auto& folder : folders) {
                                        std::string folderCopy = folder;
                                        auto entry = MenuItemData::Action(folder, "-", [this, folderCopy]() {
                                            if (!std::filesystem::exists(UltraCanvas::PathFromUtf8(folderCopy))) {
                                                debugOutput << "Recent folder no longer exists: " << folderCopy << std::endl;
                                                return;
                                            }
                                            FileDialogOptions opts;
                                            opts.title = Tr("Open File(s)");
                                            opts.filters = DialogFileFilters(false);
                                            opts.initialDirectory = folderCopy;
                                            opts.parentWindow = GetWindow();

                                            UltraCanvasFileLoader::OpenMultipleFilesDialog(
                                                opts,
                                                [this](DialogResult result, const std::vector<std::string>& filePaths) {
                                                    if (result == DialogResult::OK) {
                                                        for (const auto& filePath : filePaths) {
                                                            if (!filePath.empty()) {
                                                                OpenDocumentFromPath(filePath);
                                                            }
                                                        }
                                                    }
                                                }
                                            );
                                        });
                                        entry.tooltip = folder;
                                        items.push_back(std::move(entry));
                                    }
                                }
                                return items;
                            });
                            recentFolders.submenuMaxWidth = 500;
                            return recentFolders;
                        }(),
                        [this]() {
                            auto recent = MenuItemData::Submenu(Tr("Recent Files"), NormalizePath(GetResourcesDir() + "media/icons/texter/clock-five.svg"),
                            [this]() -> std::vector<MenuItemData> {
                                std::vector<MenuItemData> recentItems;
                                RefreshRecentFiles();
                                if (recentFiles.empty()) {
                                    MenuItemData emptyItem;
                                    emptyItem.type = MenuItemType::Action;
                                    emptyItem.label = Tr("(No recent files)");
                                    emptyItem.enabled = false;
                                    recentItems.push_back(emptyItem);
                                } else {
                                    int displayCount = std::min(static_cast<int>(recentFiles.size()),
                                                                config.maxRecentFiles);
                                    std::vector<std::string> labels = BuildRecentFileLabels(displayCount);
                                    for (int i = 0; i < displayCount; i++) {
                                        const std::string& fullPath = recentFiles[i];
                                        const std::string& label = labels[i];
                                        std::string iconPath = IsFileCurrentlyOpen(fullPath)
                                            ? NormalizePath(GetResourcesDir() + "media/icons/texter/circle-empty.svg")
                                            : std::string("-");
                                        std::string pathCopy = fullPath;
                                        auto entry = MenuItemData::Action(label, iconPath, [this, pathCopy]() {
                                            if (std::filesystem::exists(UltraCanvas::PathFromUtf8(pathCopy))) {
                                                OpenDocumentFromPath(pathCopy);
                                            } else {
                                                RemoveFromRecentFiles(pathCopy);
                                                debugOutput << "Recent file no longer exists: " << pathCopy << std::endl;
                                            }
                                        });
                                        entry.tooltip = fullPath;
                                        recentItems.push_back(std::move(entry));
                                    }
                                    recentItems.push_back(MenuItemData::Separator());
                                    recentItems.push_back(
                                        MenuItemData::Action(Tr("Clear Recent Files"), NormalizePath(GetResourcesDir()+"media/icons/texter/square-minus.svg"), [this]() {
                                            ClearRecentFiles();
                                        })
                                    );
                                }
                                return recentItems;
                            });
                            recent.submenuMaxWidth = 500;
                            return recent;
                        }(),
                        MenuItemData::Separator(),
                        MenuItemData::ActionWithShortcut(Tr("Save"), "Ctrl+S", NormalizePath(GetResourcesDir() + "media/icons/texter/save.svg"), [this]() {
                            OnFileSave();
                        }),
                        MenuItemData::ActionWithShortcut(Tr("Save As..."), "Ctrl+Shift+S", NormalizePath(GetResourcesDir() + "media/icons/texter/save.svg"), [this]() {
                            OnFileSaveAs();
                        }),
                        MenuItemData::Action(Tr("Save All"), NormalizePath(GetResourcesDir() + "media/icons/texter/save.svg"), [this]() {
                            OnFileSaveAll();
                        }),
                        MenuItemData::Separator(),
                        // ── ADD THESE TWO LINES ──
                        MenuItemData::ActionWithShortcut(Tr("Print..."), "Ctrl+P", [this]() {
                            OnFilePrint();
                        }),
                        MenuItemData::Action(Tr("Export as PDF..."), [this]() {
                            OnFileExportPdf();
                        }),                        MenuItemData::Separator(),
                        MenuItemData::ActionWithShortcut(Tr("Close Tab"), "Ctrl+W", NormalizePath(GetResourcesDir() + "media/icons/texter/close_tab.svg"), [this]() {
                            OnFileClose();
                        }),
                        MenuItemData::Action(Tr("Close All"), NormalizePath(GetResourcesDir() + "media/icons/texter/close_tab.svg"), [this]() {
                            OnFileCloseAll();
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::ActionWithShortcut(Tr("Quit"), "Alt+F4", NormalizePath(GetResourcesDir() + "media/icons/texter/exit.svg"), [this]() {
                            OnFileQuit();
                        })
                })

                        // ===== EDIT MENU =====
                .AddSubmenu(Tr("Edit"), {
                        // "↶ Undo"
                        MenuItemData::ActionWithShortcut(Tr("Undo"), "Ctrl+Z", NormalizePath(GetResourcesDir() + "media/icons/texter/undo.svg"), [this]() {
                            OnEditUndo();
                        }),
                        // "↷ Redo"
                        MenuItemData::ActionWithShortcut(Tr("Redo"), "Ctrl+Y", NormalizePath(GetResourcesDir() + "media/icons/texter/redo.svg"), [this]() {
                            OnEditRedo();
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::ActionWithShortcut(Tr("Cut"), "Ctrl+X", NormalizePath(GetResourcesDir() + "media/icons/texter/scissors.svg"), [this]() {
                            OnEditCut();
                        }),
                        MenuItemData::ActionWithShortcut(Tr("Copy"), "Ctrl+C", NormalizePath(GetResourcesDir() + "media/icons/texter/copy.svg"), [this]() {
                            OnEditCopy();
                        }),
                        MenuItemData::ActionWithShortcut(Tr("Paste"), "Ctrl+V", NormalizePath(GetResourcesDir() + "media/icons/texter/paste.svg"), [this]() {
                            OnEditPaste();
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::ActionWithShortcut(Tr("Find..."), "Ctrl+F", NormalizePath(GetResourcesDir() + "media/icons/texter/search.svg"), [this]() {
                            OnEditSearch();
                        }),
                        MenuItemData::ActionWithShortcut(Tr("Replace..."), "Ctrl+H",  NormalizePath(GetResourcesDir() + "media/icons/texter/replace.svg"), [this]() {
                            OnEditReplace();
                        }),
                        MenuItemData::ActionWithShortcut(Tr("Go to Line..."), "Ctrl+G", NormalizePath(GetResourcesDir() + "media/icons/texter/gotoline.svg"), [this]() {
                            OnEditGoToLine();
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::Action(Tr("Translate Selection..."), [this]() {
                            OnEditTranslateSelection();
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::ActionWithShortcut(Tr("Select All"), "Ctrl+A", [this]() {
                            OnEditSelectAll();
                        }),
                        MenuItemData::Separator(),
                        // Lambda-provided so the enable check mark and the
                        // active dictionary are live every time it opens.
                        MenuItemData::Submenu(Tr("Spelling"),
                                              NormalizePath(GetResourcesDir() + "media/icons/texter/spellcheck.svg"),
                                              [this]() { return BuildSpellingMenuItems(); })
                })

                        // ===== VIEW MENU =====
                .AddSubmenu(Tr("View"), {
                        MenuItemData::ActionWithShortcut(Tr("Increase Font Size"), "Ctrl++", NormalizePath(GetResourcesDir() + "media/icons/texter/zoom-in.svg"), [this]() {
                            OnViewIncreaseFontSize();
                        }),
                        MenuItemData::ActionWithShortcut(Tr("Decrease Font Size"), "Ctrl+-", NormalizePath(GetResourcesDir() + "media/icons/texter/zoom-out.svg"), [this]() {
                            OnViewDecreaseFontSize();
                        }),
                        MenuItemData::ActionWithShortcut(Tr("Reset Font Size"), "Ctrl+0", [this]() {
                            OnViewResetFontSize();
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::ActionWithShortcut(Tr("Toggle Theme"), "Ctrl+T", NormalizePath(GetResourcesDir() + "media/icons/texter/theme_mode.svg"), [this]() {
                            OnViewToggleTheme();
                        }),
                        // System, Light or Dark for this program alone
                        // (UltraCanvasAppLookChoice.h).
                        AppLookMenuItem(),
                        // A provider, so the radio mark follows the setting
                        // although the menu bar is built once.
                        MenuItemData::Submenu(Tr("Dark Mode: Document Background"), [this]() {
                            return BuildDarkDocumentBackgroundMenuItems();
                        }),
                        // The order of the tab bar's drop-down list.
                        MenuItemData::Submenu(Tr("Tab List Order"), [this]() {
                            return BuildTabListOrderMenuItems();
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::Checkbox(Tr("Line Numbers"), config.showLineNumbers, [this](bool checked) {
                            OnViewToggleLineNumbers(checked);
                        }),
                        MenuItemData::Checkbox(Tr("Word Wrap"), config.wordWrap, [this](bool checked) {
                            OnViewToggleWordWrap(checked);
                        }),
                        MenuItemData::Checkbox(Tr("Hidden Characters"), config.showHiddenCharacters, [this](bool checked) {
                            OnViewToggleHiddenCharacters(checked);
                        }),
                        MenuItemData::Checkbox(Tr("Page Layout (documents)"), config.documentPageLayout, [this](bool checked) {
                            OnViewTogglePageLayout(checked);
                        }),
                        MenuItemData::Checkbox(Tr("Navigator (documents)"), config.documentNavigator, [this](bool checked) {
                            OnViewToggleNavigator(checked);
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::Submenu(Tr("Toolbars"), {
                            MenuItemData::Checkbox(Tr("Main Toolbar"), config.showToolbar, [this](bool checked) {
                                OnViewToggleToolbar(checked);
                            }),
                            MenuItemData::Checkbox(Tr("Markdown Toolbar"), config.showMarkdownToolbar, [this](bool checked) {
                                OnViewToggleMarkdownToolbar(checked);
                            })
                        })
                })

                        // ===== INFO MENU =====
                .AddSubmenu(Tr("Info"), {
                        MenuItemData::Action(Tr("File Statistics"), [this]() {
                         OnInfoFileStatistics();
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::Action(Tr("Changes"), [this]() {
#if defined(_WIN32) || defined(_WIN64)
                            auto path = NormalizePath(GetResourcesDir() + "Docs\\Texter\\CHANGELOG.md");
#else
                            auto path = NormalizePath(GetResourcesDir() + "Docs/Texter/CHANGELOG.md");
#endif
                            OpenDocumentFromPath(path);
                        }),
                        // UltraFeedback's form, with this application and its version filled in.
                        MenuItemData::Action(Tr("Report a problem"), [this]() {
                            if (!UltraCanvasDesktopShell::LaunchProgram("UltraFeedback", {"--kind", "error", "--product", "app.texter", "--app-version", ULTRATEXTER_VERSION}))
                                UltraCanvasDialogManager::ShowError(Tr("UltraFeedback could not be started."), Tr("Report a problem"),
                                                                    nullptr, this);
                        }),
                        MenuItemData::Action(Tr("Feedback"), [this]() {
                            OpenURL("https://ultraos.eu/feedback?app=texter&purpose=bugreport");
                        }),
                        MenuItemData::Separator(),
                        MenuItemData::Action(Tr("Translate UltraTexter..."), [this]() {
                            ShowLocalisationEditorDialog(GetWindow(), UltraLocalisation::CurrentApplication(),
                                                         UltraLocalisation::CurrentLanguage());
                        }),
                        MenuItemData::Action(Tr("About UltraTexter"), [this]() {
                            OnInfoAbout();
                        })
                })

                .Build();

        // Load recent files — the "Recent Files" submenu regenerates its items
        // via a lambda each time it is opened (see AddSubmenu above) and
        // re-reads the list then, so this is only the initial fill.
        RefreshRecentFiles();

        MenuStyle menuStyle = MenuStyle::Default();
        menuStyle.font.fontSize = 11.0f;
        menuStyle.itemHeight     = 24;
        menuBar->SetStyle(menuStyle);

        AddChild(menuBar);
    }
  
    void UltraCanvasTextEditor::SetupToolbar() {
        int toolbarY = config.showMenuBar ? menuBarHeight : 0;

        toolbar = UltraCanvasToolbarBuilder("EditorToolbar")
                .SetOrientation(ToolbarOrientation::Horizontal)
                .SetAppearance(ToolbarAppearance::Flat())
                .SetDimensions(0, 0, GetWidth(), 40)
                .AddButton("new", "", NormalizePath(GetResourcesDir() + "media/icons/texter/add-document.svg"), [this]() { OnFileNew(); })
                .AddButton("open", "", NormalizePath(GetResourcesDir() + "media/icons/texter/folder-open.svg"), [this]() { OnFileOpen(); })
                .AddButton("save", "", NormalizePath(GetResourcesDir() + "media/icons/texter/save.svg"), [this]() { OnFileSave(); })
                .AddButton("recent", "", NormalizePath(GetResourcesDir() + "media/icons/texter/clock-five.svg"), [this]() { ShowRecentFilesPopup(); })
                .AddSeparator()
                .AddButton("copy", "", NormalizePath(GetResourcesDir() + "media/icons/texter/copy.svg"), [this]() { OnEditCopy(); })
                .AddButton("cut", "", NormalizePath(GetResourcesDir() + "media/icons/texter/scissors.svg"), [this]() { OnEditCut(); })
                .AddButton("paste", "", NormalizePath(GetResourcesDir() + "media/icons/texter/paste.svg"), [this]() { OnEditPaste(); })
                .AddSeparator()
                .AddButton("undo", "", NormalizePath(GetResourcesDir() + "media/icons/texter/undo.svg"), [this]() { OnEditUndo(); })
                .AddButton("redo", "", NormalizePath(GetResourcesDir() + "media/icons/texter/redo.svg"), [this]() { OnEditRedo(); })
                .AddSeparator()
                .AddButton("search", "", NormalizePath(GetResourcesDir() + "media/icons/texter/search.svg"), [this]() { OnEditSearch(); })
                .AddButton("replace", "", NormalizePath(GetResourcesDir() + "media/icons/texter/replace.svg"), [this]() { OnEditReplace(); })
                .AddSeparator()
                .AddButton("zoom-in", "", NormalizePath(GetResourcesDir() + "media/icons/texter/zoom-in.svg"), [this]() { OnViewIncreaseFontSize(); })
                .AddButton("zoom-out", "", NormalizePath(GetResourcesDir() + "media/icons/texter/zoom-out.svg"), [this]() { OnViewDecreaseFontSize(); })
                .Build();

        struct { const char* id; std::string tip; } toolbarTooltips[] = {
                { "new",     Tr("New File (Ctrl+N)")          },
                { "open",    Tr("Open File... (Ctrl+O)")       },
                { "save",    Tr("Save (Ctrl+S)")               },
                { "recent",  Tr("Recent Files")                },
                { "cut",     Tr("Cut (Ctrl+X)")                },
                { "copy",    Tr("Copy (Ctrl+C)")               },
                { "paste",   Tr("Paste (Ctrl+V)")              },
                { "undo",    Tr("Undo (Ctrl+Z)")               },
                { "redo",    Tr("Redo (Ctrl+Y)")               },
                { "search",  Tr("Find... (Ctrl+F)")           },
                { "replace", Tr("Replace... (Ctrl+H)")         },
                { "zoom-in", Tr("Increase Font Size (Ctrl++)") },
                { "zoom-out",Tr("Decrease Font Size (Ctrl+-)") },
        };

        for (auto& entry : toolbarTooltips) {
            auto btn = std::dynamic_pointer_cast<UltraCanvasButton>(toolbar->GetWidget(entry.id));
            if (btn) {
                btn->SetTooltip(entry.tip);
                btn->SetAcceptsFocus(false);
            }
        }

        // Disable focus on toolbar buttons so they don't steal focus from the text area
//        for (int i = 0; i < toolbar->GetItemCount(); i++) {
//            auto btn = std::dynamic_pointer_cast<UltraCanvasButton>(toolbar->GetWidgetAt(i));
//            if (btn) btn->SetAcceptsFocus(false);
//        }

        // Wrap toolbar(s) in an HBox container. Origin (0,0): in-flow flex child of the
        // window column (a non-zero origin would make it AbsoluteUI).
        toolbarContainer = std::make_shared<UltraCanvasContainer>(
                "ToolbarContainer",  0, 0, GetWidth(), toolbarHeight);
        {
            // Fixed-height bar: never scroll (avoids a spurious scrollbar when the toolbar
            // content is a hair taller than the 40px bar).
            ContainerStyle cs = toolbarContainer->GetContainerStyle();
            cs.autoShowScrollbars = false;
            cs.forceShowVerticalScrollbar = false;
            cs.forceShowHorizontalScrollbar = false;
            toolbarContainer->SetContainerStyle(cs);
        }
        toolbarContainer->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        toolbarContainer->layout.SetFlexGap(0);
        toolbarContainer->AddChild(toolbar); toolbar->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        // Build and add the markdown toolbar (initially hidden)
        SetupMarkdownToolbar();

        AddChild(toolbarContainer);
    }

    void UltraCanvasTextEditor::SetupMarkdownToolbar() {
        struct { const char* id; std::string tip; } mdTooltips[] = {
            { "md-bold",       Tr("Bold (**text**)")                    },
            { "md-italic",     Tr("Italic (*text*)")                    },
            { "md-superscript",Tr("Superscript (^text^)")               },
            { "md-subscript",  Tr("Subscript (~text~)")                 },
            { "md-heading",    Tr("Heading (## Heading)")               },
            { "md-ul",         Tr("Unordered List (- item)")            },
            { "md-ol",         Tr("Ordered List (1. item)")             },
            { "md-checklist",  Tr("Checklist (- [ ] item)")             },
            { "md-quote",      Tr("Blockquote (> text)")                },
            { "md-code",       Tr("Code Block (```code```)")            },
            { "md-table",      Tr("Insert Table")                       },
            { "md-link",       Tr("Hyperlink ([title](url))")           },
            { "md-image",      Tr("Image (![title](path))")             },
        };

        markdownToolbar = UltraCanvasToolbarBuilder("MarkdownToolbar")
                .SetOrientation(ToolbarOrientation::Vertical)
                .SetAppearance(ToolbarAppearance::Flat())
                .SetDimensions(0, 0, markdownToolbarWidth, 400)
                .AddButton("md-bold", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-bold.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Bold); })
                .AddButton("md-italic", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-italic.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Italic); })
                .AddButton("md-superscript", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-superscript.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Superscript); })
                .AddButton("md-subscript", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-subscript.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Subscript); })
                .AddSeparator()
                .AddButton("md-heading", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-heading.svg"),
                    [this]() {
                        if (!headingSubToolbar) return;
                        if (headingSubToolbar->IsVisible()) {
                            headingSubToolbar->SetVisible(false);
                            GetWindow()->RemoveChild(headingSubToolbar);
                        } else {
                            if (headingSubToolbar && markdownToolbar && markdownToolbar->IsVisible()) {
                                auto btn = markdownToolbar->GetWidget("md-heading");
                                if (btn) {
                                    auto pos = btn->MapFromLocal({btn->GetWidth(),0});
                                    // Absolute overlay: anchor via insets (window-local), not SetBounds.
                                    headingSubToolbar->size.width  = CSSLayout::Dimension::Px(200);
                                    headingSubToolbar->size.height = CSSLayout::Dimension::Px(36);
                                    headingSubToolbar->layoutItem.SetPositionInsets(CSSLayout::Position{
                                        CSSLayout::Dimension::Px((float)pos.y),    // top
                                        CSSLayout::Dimension::Auto(),               // right
                                        CSSLayout::Dimension::Auto(),               // bottom
                                        CSSLayout::Dimension::Px((float)pos.x)});  // left
                                }
                            }
                            headingSubToolbar->SetVisible(true);
                            GetWindow()->AddChild(headingSubToolbar);
                        }
                        InvalidateLayout();
                        RequestRedraw();
                    })
                .AddSeparator()
                .AddButton("md-ul", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-list-unordered.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::BulletList); })
                .AddButton("md-ol", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-list-ordered.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::NumberedList); })
                .AddButton("md-checklist", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-list-check.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Checklist); })
                .AddSeparator()
                .AddButton("md-quote", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-quote.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Quote); })
                .AddButton("md-code", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-code.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::CodeBlock); })
                .AddButton("md-table", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-table.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Table); })
                .AddSeparator()
                .AddButton("md-link", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-link.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Link); })
                .AddButton("md-image", "", NormalizePath(GetResourcesDir() + "media/icons/texter/md-image.svg"),
                    [this]() { ApplyFormatCommand(FormatCommand::Image); })
                .Build();

        for (auto& entry : mdTooltips) {
            auto btn = std::dynamic_pointer_cast<UltraCanvasButton>(markdownToolbar->GetWidget(entry.id));
            if (btn) {
                btn->SetTooltip(entry.tip);
                btn->SetAcceptsFocus(false);
            }
        }

        // Create heading sub-toolbar (horizontal strip shown when clicking the heading button)
        headingSubToolbar = UltraCanvasToolbarBuilder("HeadingSubToolbar")
            .SetOrientation(ToolbarOrientation::Horizontal)
            .SetAppearance(ToolbarAppearance::Flat())
            .SetDimensions(0, 0, 200, 36)
            .AddButton("md-h1", "H1", "", [this]() { ApplyFormatCommand(FormatCommand::Heading1); headingSubToolbar->SetVisible(false); })
            .AddButton("md-h2", "H2", "", [this]() { ApplyFormatCommand(FormatCommand::Heading2); headingSubToolbar->SetVisible(false); })
            .AddButton("md-h3", "H3", "", [this]() { ApplyFormatCommand(FormatCommand::Heading3); headingSubToolbar->SetVisible(false); })
            .AddButton("md-h4", "H4", "", [this]() { ApplyFormatCommand(FormatCommand::Heading4); headingSubToolbar->SetVisible(false); })
            .AddButton("md-h5", "H5", "", [this]() { ApplyFormatCommand(FormatCommand::Heading5); headingSubToolbar->SetVisible(false); })
            .Build();

        // Style buttons with decreasing font sizes to reflect heading hierarchy.
        // Shared helper is reused by ApplyThemeToAllDocuments() so theme toggles
        // can reassert these fonts (UltraCanvasToolbar::ApplyButtonAppearance()
        // clobbers fontSize on every SetAppearance call).
        ApplyHeadingButtonStyles(isDarkTheme);
        headingSubToolbar->SetVisible(false);
        // The heading flyout is added to the window on demand; keep it out of the window's
        // flex column by positioning it absolutely (insets set at show time).
        headingSubToolbar->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);

        markdownToolbar->SetVisible(false);
        // The markdown toolbar is NOT a window child: it is re-parented into the active tab's
        // editorArea as an in-flow flex-row item (order 0, left). Cross-axis stretch gives it
        // the full editor height so every button is visible.
        markdownToolbar->size.width = CSSLayout::Dimension::Px(markdownToolbarWidth);
        markdownToolbar->layoutItem.SetPositionType(CSSLayout::PositionType::Static)
                .SetFlexGrow(0).SetFlexShrink(0).SetFlexOrder(0)
                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    }

    void UltraCanvasTextEditor::SetupTabContainer() {
        // Create tabbed container
        // Origin (0,0): in-flow flex child of the window column (a non-zero origin would
        // make it AbsoluteUI). The window's flex layout positions it.
        tabContainer = std::make_shared<UltraCanvasTabbedContainer>(
                "EditorTabs"
        );

        // Configure tab container
        tabContainer->SetTabStyle(TabStyle::Flat);
        tabContainer->SetTabPosition(TabPosition::Top);
        tabContainer->SetOverflowDropdownPosition(OverflowDropdownPosition::Left);
        tabContainer->SetDropdownSearchEnabled(true);
        tabContainer->SetDropdownSearchThreshold(5);
        ApplyTabListOrder();
        tabContainer->SetCloseMode(TabCloseMode::Closable);
        tabContainer->SetShowNewTabButton(true);
        tabContainer->SetNewTabButtonPosition(NewTabButtonPosition::AfterTabs);
        tabContainer->SetTabHeight(tabBarHeight);
        tabContainer->SetActiveTabBackgroundColor(Colors::White);
        // Setup callbacks
        tabContainer->onTabChange = [this](int oldIndex, int newIndex) {
            SwitchToDocument(newIndex);
        };

        tabContainer->onTabClose = [this](int index) {            
            if (isDocumentClosing) {
                return true;
            }
            CloseDocument(index);
            return false;
        };

        tabContainer->onNewTabRequest = [this]() {
            OnFileNew();
        };

        // ===== V2.0.0: Enable tab reordering by drag =====
        tabContainer->allowTabReordering = true;

        // Sync documents[] vector when tabs are reordered so that
        // documents[i] always corresponds to tabContainer->tabs[i].
        tabContainer->onTabReorder = [this](int fromIndex, int toIndex) {
            if (fromIndex < 0 || fromIndex >= static_cast<int>(documents.size()) ||
                toIndex < 0 || toIndex >= static_cast<int>(documents.size())) {
                return;
            }

            // Move the document entry to match the new tab order
            auto doc = std::move(documents[fromIndex]);
            documents.erase(documents.begin() + fromIndex);
            documents.insert(documents.begin() + toIndex, std::move(doc));

            // Update activeDocumentIndex to follow the active tab
            // (TabbedContainer already updated its activeTabIndex internally
            // via ReorderTabs, so we just read it back)
            activeDocumentIndex = tabContainer->GetActiveTab();

            // Update status bar to reflect potential index change
            UpdateStatusBar();
        };

        // ===== Enable tab drag-out for multi-window support =====
        tabContainer->allowTabDragOut = true;

        tabContainer->onTabDragOut = [this](int tabIndex, int screenX, int screenY) -> bool {
            if (tabIndex < 0 || tabIndex >= static_cast<int>(documents.size())) {
                return false;
            }

            // Let go over this window itself: there is nowhere to move it to,
            // the tab stays where it was
            const Point2Di drop = ScreenPointFromEvent(screenX, screenY);
            if (ContentContainsScreenPoint(drop.x, drop.y)) {
                return false;
            }

            // Extract the document without save prompts
            auto doc = ExtractDocument(tabIndex);
            if (!doc) {
                return false;
            }

            // Ask the window manager to handle the document.
            // The manager will either drop it into a target window or create a new one.
            // If this editor is now empty, the manager will close this window.
            if (onTabDraggedOut) {
                onTabDraggedOut(doc, screenX, screenY);
            }

            return true;  // Tab already removed by ExtractDocument
        };

        SetupTabContextMenu();

        AddChild(tabContainer);
    }

    void UltraCanvasTextEditor::SetupTabContextMenu() {
        tabContextMenu = std::make_shared<UltraCanvasMenu>("TabContextMenu", 0, 0, 200, 200);
        tabContextMenu->SetMenuType(MenuType::PopupMenu);

        tabContainer->SetTabContextMenu(tabContextMenu);

        tabContainer->onTabContextMenu = [this](int tabIndex, int windowX, int windowY) {
            tabContextMenu->Clear();

            // 1. Tab title — disabled display item, font reduced by 20% (9.6pt vs default 12pt)
            std::string title = (tabIndex >= 0 && tabIndex < static_cast<int>(documents.size()))
                                ? documents[tabIndex]->fileName : Tr("Tab");
            FontStyle titleFont;
            titleFont.fontSize = 9.0f;                        // ← 20% smaller than default 12pt
            auto titleItem = MenuItemData::Action(title, titleFont, []() {});
            titleItem.enabled = false;
            tabContextMenu->AddItem(titleItem);

            // 2. Separator
            tabContextMenu->AddItem(MenuItemData::Separator());

            // 3. Open in new window
            tabContextMenu->AddItem(MenuItemData::Action(Tr("Open in New Window"), [this, tabIndex]() {
                if (tabIndex >= 0 && tabIndex < static_cast<int>(documents.size())) {
                    auto doc = ExtractDocument(tabIndex);
                    if (doc && onTabDraggedOut) {
                        onTabDraggedOut(doc, 0, 0);
                    }
                }
            }));

            // 4. Separator between "Open in New Window" and "Close"  ← NEW
            tabContextMenu->AddItem(MenuItemData::Separator());

            // 5. Close
            tabContextMenu->AddItem(MenuItemData::Action(Tr("Close"), [this, tabIndex]() {
                if (tabIndex >= 0 && tabIndex < static_cast<int>(documents.size())) {
                    CloseDocument(tabIndex);
                }
            }));

            // 6. Close other tabs
            tabContextMenu->AddItem(MenuItemData::Action(Tr("Close Other Tabs"), [this, tabIndex]() {
                isDocumentClosing = true;
                for (int i = static_cast<int>(documents.size()) - 1; i >= 0; i--) {
                    if (i != tabIndex) {
                        if (!documents[i]->autosaveBackupPath.empty()) {
                            autosaveManager.DeleteBackup(documents[i]->autosaveBackupPath);
                        }
                        documents.erase(documents.begin() + i);
                        tabContainer->RemoveTab(i);
                    }
                }
                activeDocumentIndex = 0;
                tabContainer->SetActiveTab(0);
                isDocumentClosing = false;
                UpdateStatusBar();
            }));

            // 7. Close all tabs
            tabContextMenu->AddItem(MenuItemData::Action(Tr("Close All Tabs"), [this]() {
                OnFileCloseAll();
            }));

            UltraCanvas::PopupElementSettings settings;
            settings.closeByEscapeKey = true;
            settings.closeByClickOutside = true;
            tabContextMenu->OpenMenu(UltraCanvas::Point2Di(windowX, windowY), *window, settings);
        };
    }

    void UltraCanvasTextEditor::SetupStatusBar() {
        if (!config.showStatusBar) return;

        int yPos = GetHeight() - statusBarHeight;
        int languageDropdownWidth = 140;
        int encodingDropdownWidth = 160;
        int eolDropdownWidth = 80;
        int zoomDropdownWidth = 104;     // "Page width" / "Whole page" as well as "150%"
        int gap = 4;

        // Flex-row container holding the status controls; the window column places it at
        // the bottom (fixed height). Controls are built at origin (0,0) so they stay in-flow.
        statusBarContainer = std::make_shared<UltraCanvasContainer>(
                "StatusBarContainer", -1, -1, -1, statusBarHeight);
        statusBarContainer->layout.SetFlexRow().SetFlexGap(gap)
                .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        statusBarContainer->SetBackgroundColor(Color(240, 240, 240, 255));

        // Create language dropdown (leftmost)
        languageDropdown = std::make_shared<UltraCanvasDropdown>(
                "LanguageDropdown",
                -1, -1,
                languageDropdownWidth, statusBarHeight - 4
        );

        languageDropdown->AddItem(Tr("Plain Text"), "Plain Text");
        languageDropdown->AddItem(Tr("Markdown"), "Markdown");
        languageDropdown->AddSeparator();
 
        {
            UltraCanvasTextArea tempArea("_tmp", 0, 0, 0, 0);
            auto languages = tempArea.GetSupportedLanguages();
            std::sort(languages.begin(), languages.end());
 
            const std::vector<std::pair<std::string, std::string>> assemblerMap = {
                    {"68000 Assembly", Tr("Assembler (68000)")},
                    {"ARM Assembly",   Tr("Assembler (ARM)")},
                    {"x86 Assembly",   Tr("Assembler (x86)")},
                    {"Z80 Assembly",   Tr("Assembler (Z80)")},
            };
 
            auto isAssembler = [&](const std::string& lang) -> bool {
                for (const auto& [tokenName, displayName] : assemblerMap) {
                    if (lang == tokenName) return true;
                }
                return false;
            };
 
            // All non-assembler programming languages (Markdown already added above)
            for (const auto& lang : languages) {
                if (lang == "Markdown" || isAssembler(lang)) continue;
                languageDropdown->AddItem(lang, lang);
            }
 
            // Assembler group
            languageDropdown->AddSeparator();
            for (const auto& [tokenName, displayName] : assemblerMap) {
                languageDropdown->AddItem(displayName, tokenName);
            }
        }
 
        // Hex/Binary at the very bottom in its own block —
        // binary files are a fundamentally different category from text modes
        languageDropdown->AddSeparator();
        languageDropdown->AddItem(Tr("Hex/Binary"), "Hex/Binary");
        languageDropdown->SetSelectedIndex(0); // Plain Text
        languageDropdown->SetTooltip(Tr("File Type / Syntax Mode"));

        DropdownStyle langStyle = languageDropdown->GetStyle();
        langStyle.fontSize = 10;
        langStyle.maxVisibleItems = -1;
        languageDropdown->SetStyle(langStyle);

        languageDropdown->onSelectionChanged = [this](int index, const DropdownItem& item) {
            OnLanguageChanged(index, item);
        };

        statusBarContainer->AddChild(languageDropdown);

        // Create encoding dropdown
        encodingDropdown = std::make_shared<UltraCanvasDropdown>(
                "EncodingDropdown",
                -1, -1,
                encodingDropdownWidth, statusBarHeight - 4
        );

        // Populate encoding dropdown with grouped charsets and separators
        auto encodings = GetSupportedEncodings();

        // Group boundaries (indices into GetSupportedEncodings())
        // Unicode: 0..4, Legacy: 5..12, East Asian: 13..19, Other: 20..22
        const int unicodeEnd = 5;    // first 5 entries (UTF-8, UTF-16 LE/BE, UTF-32 LE/BE)
        const int legacyEnd = 13;    // next 8 entries (ASCII through Windows-1251)
        const int eastAsianEnd = 20; // next 7 entries (Shift-JIS through EUC-KR)
        // remaining entries are "Other Notable"

        for (int i = 0; i < static_cast<int>(encodings.size()); i++) {
            // Insert separator between groups
            if (i == unicodeEnd || i == legacyEnd || i == eastAsianEnd) {
                encodingDropdown->AddSeparator();
            }
            encodingDropdown->AddItem(encodings[i].displayName, encodings[i].iconvName);
        }

        encodingDropdown->SetSelectedIndex(0); // Default: UTF-8
        encodingDropdown->SetTooltip(Tr("Character Encoding"));

        DropdownStyle encStyle = encodingDropdown->GetStyle();
        encStyle.fontSize = 10;
        encStyle.maxVisibleItems = -1;
        encodingDropdown->SetStyle(encStyle);

        encodingDropdown->onSelectionChanged = [this](int index, const DropdownItem& item) {
            OnEncodingChanged(index, item);
        };

        statusBarContainer->AddChild(encodingDropdown);

        // Create EOL dropdown
        eolDropdown = std::make_shared<UltraCanvasDropdown>(
                "EOLDropdown",
                eolDropdownWidth, statusBarHeight - 4
        );

        eolDropdown->AddItem("LF", "LF");
        eolDropdown->AddItem("CRLF", "CRLF");
        eolDropdown->AddItem("CR", "CR");

        // Default to system default
        auto defaultEOL = UltraCanvasTextArea::GetSystemDefaultLineEnding();
        eolDropdown->SetSelectedIndex(static_cast<int>(defaultEOL));
        eolDropdown->SetTooltip(Tr("Line Ending Style (LF / CRLF / CR)"));

        DropdownStyle eolStyle = eolDropdown->GetStyle();
        eolStyle.fontSize = 10;
        eolDropdown->SetStyle(eolStyle);

        eolDropdown->onSelectionChanged = [this](int index, const DropdownItem& item) {
            OnEOLChanged(index, item);
        };

        statusBarContainer->AddChild(eolDropdown);

        // Create zoom dropdown
        zoomDropdown = std::make_shared<UltraCanvasDropdown>(
                "ZoomDropdown",
                zoomDropdownWidth, statusBarHeight - 4
        );

        for(size_t i = 0; i < config.fontZoomPercents.size(); i++) {
            auto zoomLabel = fmt::format("{}%", config.fontZoomPercents[i]);
            auto zoomValue = fmt::format("{}", config.fontZoomPercents[i]);
            zoomDropdown->AddItem(zoomLabel, zoomValue);
        }
        // Word-processing tabs can follow the window instead.
        zoomDropdown->AddItem(Tr("Page width"), "fit:width");
        zoomDropdown->AddItem(Tr("Whole page"), "fit:page");
        UpdateZoomDropdownSelection();

        DropdownStyle zoomStyle = zoomDropdown->GetStyle();
        zoomStyle.fontSize = 10;
        zoomStyle.maxVisibleItems = -1;
        zoomDropdown->SetStyle(zoomStyle);

        zoomDropdown->onSelectionChanged = [this](int index, const DropdownItem& item) {
            if (item.value.rfind("fit:", 0) == 0) SetPageZoomFit(item.value.substr(4));
            else SetFontZoomPercent(std::stoi(item.value));
        };
        zoomDropdown->SetTooltip(Tr("Zoom Level"));

        statusBarContainer->AddChild(zoomDropdown);

        // Spell check language of the active document. A button rather than a
        // dropdown: the dictionary list needs the spell backend, which is only
        // loaded once the user asks for it - the menu builds it on opening.
        spellLanguageButton = std::make_shared<UltraCanvasButton>(
                "SpellLanguageButton", -1, statusBarHeight - 4, Tr("Spelling: off"));
        spellLanguageButton->SetFontSize(10);
        spellLanguageButton->SetPadding(0, 6);
        spellLanguageButton->SetCornerRadius(2);
        spellLanguageButton->SetAcceptsFocus(false);
        spellLanguageButton->SetTooltip(Tr("Spell Check Language"));
        spellLanguageButton->SetOnClick([this]() { ShowSpellLanguageMenu(); });
        ApplySpellLanguageIndicatorTheme();
        statusBarContainer->AddChild(spellLanguageButton);

        // Status label fills remaining space to the right (flex-grow in the row)
        statusLabel = std::make_shared<UltraCanvasLabel>(
                "StatusBar"
        );
        statusLabel->SetText(Tr("Ready"));
        statusLabel->SetFontSize(10);
        statusLabel->SetTextColor(Color(80, 80, 80, 255));
        statusLabel->SetBackgroundColor(Color(240, 240, 240, 255));
        statusLabel->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
        statusLabel->SetPadding(0,5,0,0);
        statusLabel->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Center);

        statusBarContainer->AddChild(statusLabel);
        AddChild(statusBarContainer);
    }

    void UltraCanvasTextEditor::SetupLayout() {
        // Window root is a CSS flex column: menu / toolbar / tab area (grows) / status bar.
        // The engine arranges the children; explicit per-control coordinates are gone.
        layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        if (menuBar) {
            menuBar->size.height = CSSLayout::Dimension::Px(menuBarHeight);
            menuBar->layoutItem.SetFlexShrink(0).SetFlexOrder(0)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        }
        if (toolbarContainer) {
            toolbarContainer->size.height = CSSLayout::Dimension::Px(toolbarHeight);
            toolbarContainer->layoutItem.SetFlexShrink(0).SetFlexOrder(1)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            if (!config.showToolbar) {
                toolbarContainer->SetVisible(false);
            }
        }
        if (tabContainer) {
            tabContainer->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexOrder(2)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        }
        if (statusBarContainer) {
            statusBarContainer->size.height = CSSLayout::Dimension::Px(statusBarHeight);
            statusBarContainer->layoutItem.SetFlexShrink(0).SetFlexOrder(3)
                    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        }
        InvalidateLayout();
    }
    void UltraCanvasTextEditor::SetBounds(const Rect2Df& b) {
        UltraCanvasWindow::SetBounds(b);
        // The CSS flex engine re-arranges the window's children on the next layout pass.
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasTextEditor::BuildDocumentContentBox(const std::shared_ptr<DocumentTab>& doc) {
        if (!doc || !doc->textArea) return;
        const std::string base = "doc_" + std::to_string(doc->documentId);

        // editorArea: flex ROW [markdownToolbar (left, fixed width), textArea (grows)].
        // The markdown toolbar is re-parented in (order 0) when this tab is active and
        // stretches to full height via the row's cross-axis stretch. The container never
        // scrolls (the text area scrolls internally).
        doc->editorArea = std::make_shared<UltraCanvasContainer>(base + "_editor");
        doc->editorArea->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        {
            ContainerStyle cs = doc->editorArea->GetContainerStyle();
            cs.autoShowScrollbars = false;
            cs.forceShowVerticalScrollbar = false;
            cs.forceShowHorizontalScrollbar = false;
            doc->editorArea->SetContainerStyle(cs);
        }
        doc->textArea->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexOrder(1)
                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        doc->editorArea->AddChild(doc->textArea);

        // contentBox: flex column [searchBar (top, when active) , editorArea (grows)].
        doc->contentBox = std::make_shared<UltraCanvasContainer>(base + "_pane");
        doc->contentBox->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        {
            ContainerStyle cs = doc->contentBox->GetContainerStyle();
            cs.autoShowScrollbars = false;
            cs.forceShowVerticalScrollbar = false;
            cs.forceShowHorizontalScrollbar = false;
            doc->contentBox->SetContainerStyle(cs);
        }
        doc->editorArea->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexOrder(1)
                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        doc->contentBox->AddChild(doc->editorArea);
    }

    void UltraCanvasTextEditor::AttachSharedBarsToActiveTab() {
        auto* doc = GetActiveDocument();
        if (!doc) return;
        // Re-parent the shared singletons into the active tab's boxes (AddChild detaches
        // them from the previously-active tab). Order/position were configured at setup.
        if (searchBar && doc->contentBox) {
            doc->contentBox->AddChild(searchBar);
        }
        if (markdownToolbar && doc->editorArea) {
            doc->editorArea->AddChild(markdownToolbar);
        }
    }

    void UltraCanvasTextEditor::UpdateChildLayout() {
        // Layout is driven by the CSS flex engine now (window column + per-tab content
        // boxes); just invalidate so it re-runs, and refresh text-area wrap caches.
        InvalidateLayout();
        RequestRedraw();
        for (const auto& doc : documents) {
            if (doc && doc->textArea) {
                doc->textArea->InvalidateAllLineLayouts();
            }
        }
    }

// ===== DOCUMENT MANAGEMENT =====

    std::string UltraCanvasTextEditor::SuggestFileNameFromFirstLine(const std::string& firstLine) const {
        // Max length of the returned stem (excluding any extension the caller appends).
        constexpr size_t kMaxLen = 40;

        auto isSpace = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };

        // Step 1: trim leading/trailing whitespace.
        size_t begin = 0;
        size_t end = firstLine.size();
        while (begin < end && isSpace(static_cast<unsigned char>(firstLine[begin]))) ++begin;
        while (end > begin && isSpace(static_cast<unsigned char>(firstLine[end - 1]))) --end;
        std::string s = firstLine.substr(begin, end - begin);
        if (s.empty()) return "";

        // Step 2: strip a single leading comment marker, then re-trim.
        // Order matters: check the longer markers before their prefixes.
        static const char* const kMarkers[] = {
            "<!--", "/*", "//", "--", "##", "#", ";;", ";", "*"
        };
        for (const char* marker : kMarkers) {
            size_t mlen = std::strlen(marker);
            if (s.size() >= mlen && s.compare(0, mlen, marker) == 0) {
                s.erase(0, mlen);
                break;
            }
        }
        // Re-trim after marker strip.
        begin = 0;
        end = s.size();
        while (begin < end && isSpace(static_cast<unsigned char>(s[begin]))) ++begin;
        while (end > begin && isSpace(static_cast<unsigned char>(s[end - 1]))) --end;
        s = s.substr(begin, end - begin);
        if (s.empty()) return "";

        // Step 3: walk characters — replace unsafe/control chars with '_',
        // keep printable ASCII and high-bit bytes (UTF-8 continuation) intact.
        // Also convert whitespace to '_' so Step 4 can collapse them.
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            if (c < 0x20 || c == 0x7F) {
                out.push_back('_');
            } else if (c == '<' || c == '>' || c == ':' || c == '"' ||
                       c == '/' || c == '\\' || c == '|' || c == '?' || c == '*') {
                out.push_back('_');
            } else if (c == ' ' || c == '\t') {
                out.push_back(' ');
            } else {
                out.push_back(static_cast<char>(c));
            }
        }

        // Avoid hidden-file leading dot on Unix.
        if (!out.empty() && out.front() == '.') {
            out.front() = '_';
        }

        // Step 4: collapse runs of '_' into a single '_'.
        {
            std::string collapsed;
            collapsed.reserve(out.size());
            bool prevUnderscore = false;
            for (char c : out) {
                if (c == '_') {
                    if (!prevUnderscore) collapsed.push_back('_');
                    prevUnderscore = true;
                } else {
                    collapsed.push_back(c);
                    prevUnderscore = false;
                }
            }
            out.swap(collapsed);
        }

        // Step 5: trim trailing '_', '.' and whitespace (Windows disallows trailing '.' / space).
        while (!out.empty()) {
            char c = out.back();
            if (c == '_' || c == '.' || c == ' ' || c == '\t') {
                out.pop_back();
            } else {
                break;
            }
        }
        // Also trim a leading underscore left over from the collapse step.
        if (!out.empty() && out.front() == '_') {
            out.erase(0, 1);
        }
        if (out.empty()) return "";

        // Step 6: truncate to kMaxLen, preferring a word boundary in the last 10 bytes.
        if (out.size() > kMaxLen) {
            out.resize(kMaxLen);
            size_t lastUnderscore = out.find_last_of('_');
            if (lastUnderscore != std::string::npos && lastUnderscore + 10 >= kMaxLen && lastUnderscore > 0) {
                out.resize(lastUnderscore);
            }
            // Re-trim trailing separators after truncation.
            while (!out.empty() && (out.back() == '_' || out.back() == '.')) {
                out.pop_back();
            }
        }

        return out;
    }

    std::string UltraCanvasTextEditor::GenerateUniqueDocumentName(const std::string& base) const {
        std::unordered_set<std::string> taken;
        taken.reserve(documents.size());
        for (const auto& d : documents) {
            if (d) taken.insert(d->fileName);
        }
        std::string stem = base;
        std::string ext;
        const std::size_t dotPos = base.find_last_of('.');
        const std::size_t slashPos = base.find_last_of("/\\");
        if (dotPos != std::string::npos && dotPos != 0 &&
            (slashPos == std::string::npos || dotPos > slashPos + 1)) {
            stem = base.substr(0, dotPos);
            ext = base.substr(dotPos);
        }
        for (int i = 1; ; ++i) {
            std::string candidate = stem + std::to_string(i) + ext;
            if (taken.find(candidate) == taken.end()) {
                return candidate;
            }
        }
    }

    void UltraCanvasTextEditor::RefreshAutoDisplayName(int docIndex) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) return;
        auto d = documents[docIndex];
        if (!d || !d->textArea) return;
        // Only auto-name unsaved tabs; saved files keep their on-disk filename.
        if (!(d->isNewFile && d->filePath.empty())) return;
        if (d->textArea->GetLineCount() <= 0) return;

        std::string suggestion = SuggestFileNameFromFirstLine(d->textArea->GetLine(0));
        // Sticky: keep the existing name if the first line yields nothing usable
        // (preserves the "RecoveredN"/"UntitledN" fallback for blank first lines).
        if (suggestion.empty() || suggestion == d->fileName) return;

        d->fileName = suggestion;
        UpdateTabTitle(docIndex);
        if (docIndex == activeDocumentIndex) {
            UpdateTitle();
        }
    }

    int UltraCanvasTextEditor::CreateNewDocument(const std::string& fileName) {
        // Create new document tab
        auto doc = std::make_shared<DocumentTab>();
        doc->documentId = nextDocumentId++;
        doc->fileName = fileName.empty() ? GenerateUniqueDocumentName(Tr("Untitled")) : fileName;
        doc->filePath = "";
        doc->language = config.defaultLanguage;
        doc->isModified = false;
        doc->isSaved = false;
        doc->isNewFile = true;
        
        // New files are always plain text — never inherit hex mode from the
        // currently active binary document. Hex/Binary is a file property,
        // not an editor preference that carries over to new documents.
        if (doc->language == "Hex/Binary") {
            doc->language = "Plain Text";
        }

        // New files use system default line ending
        doc->eolType = UltraCanvasTextArea::GetSystemDefaultLineEnding();

        // Calculate text area bounds
        int contentY = 0;
        if (config.showMenuBar) contentY += menuBarHeight;
        if (config.showToolbar) contentY += toolbarHeight;
        contentY += tabBarHeight; // Tab bar height

        int contentHeight = GetHeight() - contentY - (config.showStatusBar ? statusBarHeight : 0);

        // Create text area
        doc->textArea = std::make_shared<UltraCanvasTextArea>(
                "TextArea_" + std::to_string(documents.size()));
        doc->textArea->size.height = CSSLayout::Dimension::Px(contentHeight);
        // Configure text area
        doc->textArea->SetHighlightSyntax(false); // Plain text by default
        doc->textArea->ApplyPlainTextStyle();

        // Apply current theme
        if (isDarkTheme) {
            ApplyDocumentLook(*doc->textArea);
        }

        // Apply current View settings to new document
        doc->textArea->SetFontSize(GetFontSize());
        doc->textArea->SetShowLineNumbers(config.showLineNumbers);
        doc->textArea->SetWordWrap(config.wordWrap);
        doc->textArea->SetShowHiddenCharacters(config.showHiddenCharacters);

        // Add document to list
        documents.push_back(doc);
        int docIndex = static_cast<int>(documents.size()) - 1;

        // After the push_back: the spell wiring is addressed by document index.
        ApplySpellCheckToDocument(docIndex);

        // Setup callbacks for this document
        SetupDocumentCallbacks(docIndex);

        // Build the per-tab flex content (contentBox > editorArea > textArea) and use it
        // as the tab's content element.
        BuildDocumentContentBox(doc);

        // Add tab
        int tabIndex = tabContainer->AddTab(doc->fileName, doc->contentBox);

        // Switch to new document
        activeDocumentIndex = docIndex;
        tabContainer->SetActiveTab(tabIndex);

        UpdateTabTitle(docIndex);

        tabContainer->EnsureTabVisible(tabIndex);
        tabContainer->InvalidateTabbar();

        AttachSharedBarsToActiveTab();
        UpdateStatusBar();
        UpdateMarkdownToolbarVisibility();

        doc->textArea->SetFocus(true);
        doc->textArea->SetCursorPosition({0,0});

        // Empty new document is its own clean baseline (so typing then undoing
        // back to empty restores the saved status).
        CaptureSavedContentBaseline(doc.get());
        return docIndex;
    }

    std::vector<DocumentTemplate> DefaultDocumentTemplates() {
        return {
            {
                "SVG (vector graphics)", "SVG", "svg",
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<svg xmlns=\"http://www.w3.org/2000/svg\"\n"
                "     xmlns:xlink=\"http://www.w3.org/1999/xlink\"\n"
                "     width=\"100\" height=\"100\" viewBox=\"0 0 100 100\">\n"
                "  \n"
                "</svg>\n"
            },
            {
                "POM (Maven project)", "POM", "xml",
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<project xmlns=\"http://maven.apache.org/POM/4.0.0\"\n"
                "         xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n"
                "         xsi:schemaLocation=\"http://maven.apache.org/POM/4.0.0 http://maven.apache.org/xsd/maven-4.0.0.xsd\">\n"
                "    <modelVersion>4.0.0</modelVersion>\n"
                "\n"
                "    <groupId>com.example</groupId>\n"
                "    <artifactId>my-app</artifactId>\n"
                "    <version>1.0.0-SNAPSHOT</version>\n"
                "    <packaging>jar</packaging>\n"
                "\n"
                "    <properties>\n"
                "        <maven.compiler.source>17</maven.compiler.source>\n"
                "        <maven.compiler.target>17</maven.compiler.target>\n"
                "        <project.build.sourceEncoding>UTF-8</project.build.sourceEncoding>\n"
                "    </properties>\n"
                "\n"
                "    <dependencies>\n"
                "    </dependencies>\n"
                "</project>\n"
            },
            {
                "RSS 2.0 feed", "RSS/Atom", "rss",
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<rss version=\"2.0\">\n"
                "    <channel>\n"
                "        <title>Example Feed</title>\n"
                "        <link>https://example.com/</link>\n"
                "        <description>An example RSS feed.</description>\n"
                "        <language>en-us</language>\n"
                "        <item>\n"
                "            <title>First post</title>\n"
                "            <link>https://example.com/first</link>\n"
                "            <description>Summary of the first post.</description>\n"
                "            <pubDate>Mon, 01 Jan 2024 00:00:00 GMT</pubDate>\n"
                "            <guid>https://example.com/first</guid>\n"
                "        </item>\n"
                "    </channel>\n"
                "</rss>\n"
            },
            {
                "Atom feed", "RSS/Atom", "atom",
                "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
                "<feed xmlns=\"http://www.w3.org/2005/Atom\">\n"
                "    <title>Example Feed</title>\n"
                "    <link href=\"https://example.com/\"/>\n"
                "    <id>urn:uuid:00000000-0000-0000-0000-000000000000</id>\n"
                "    <updated>2024-01-01T00:00:00Z</updated>\n"
                "    <author>\n"
                "        <name>Author Name</name>\n"
                "    </author>\n"
                "    <entry>\n"
                "        <title>First entry</title>\n"
                "        <link href=\"https://example.com/first\"/>\n"
                "        <id>urn:uuid:00000000-0000-0000-0000-000000000001</id>\n"
                "        <updated>2024-01-01T00:00:00Z</updated>\n"
                "        <summary>Summary of the first entry.</summary>\n"
                "    </entry>\n"
                "</feed>\n"
            },
            {
                "KML (Google Earth)", "KML", "kml",
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<kml xmlns=\"http://www.opengis.net/kml/2.2\">\n"
                "    <Document>\n"
                "        <name>Example KML</name>\n"
                "        <description>A sample KML document.</description>\n"
                "        <Placemark>\n"
                "            <name>Sample Point</name>\n"
                "            <description>A single point placemark.</description>\n"
                "            <Point>\n"
                "                <coordinates>-122.0822035,37.4222899,0</coordinates>\n"
                "            </Point>\n"
                "        </Placemark>\n"
                "    </Document>\n"
                "</kml>\n"
            }
        };
    }

    int UltraCanvasTextEditor::CreateDocumentFromTemplate(const DocumentTemplate& tpl) {
        std::string base = Tr("Untitled");
        if (!tpl.extension.empty()) {
            base += "." + tpl.extension;
        }
        int docIndex = CreateNewDocument(GenerateUniqueDocumentName(base));
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return docIndex;
        }

        auto doc = documents[docIndex];
        if (!tpl.language.empty()) {
            doc->languageChosen = true;
            doc->textArea->SetHighlightSyntax(true);
            doc->textArea->SetProgrammingLanguage(tpl.language);
            doc->language = doc->textArea->GetCurrentProgrammingLanguage();
        }
        if (!tpl.content.empty()) {
            doc->textArea->SetText(tpl.content, false);
            doc->isModified = false;
            doc->isSaved = false;
            // Template content is the clean baseline for this new document.
            CaptureSavedContentBaseline(doc.get());
        }

        ApplySpellCheckToDocument(docIndex);
        UpdateTabTitle(docIndex);
        UpdateLanguageDropdown();
        return docIndex;
    }

    int UltraCanvasTextEditor::OpenDocumentFromPath(const std::string& filePath, const std::string& password) {
        // Already open: switch to that tab instead of opening a second one.
        const int openIndex = FindDocumentIndexByPath(filePath);
        if (openIndex >= 0) {
            SwitchToDocument(openIndex);
            return openIndex;
        }

        std::filesystem::path p(UltraCanvas::PathFromUtf8(filePath));
        std::string ext = PathToUtf8(p.extension());
        if (!ext.empty() && ext[0] == '.') ext = ext.substr(1);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        const bool wordOrDeck = ext == "odt" || ext == "docx" || ext == "doc" || IsPptxExtension(ext) ||
                                IsOdpExtension(ext);

        // A password-protected document or deck (a .docx or .pptx saved with
        // a password, an .odt or .odp LibreOffice saved with one) asks for it
        // first - the framework's prompt, which checks it and asks again
        // after a wrong one - and its tab opens once it is given.
        if (wordOrDeck && password.empty()) {
            std::string unused;
            if (CheckOfficePassword(filePath, std::string(), unused) == OfficeDecryptStatus::PasswordRequired) {
                // Asked from the event loop a moment later, not here: a file
                // named on the command line or restored from the last
                // session is opened before the window is on screen, and the
                // native prompt blocks the loop - asked at once, it stood in
                // front of an empty screen until it was answered.
                std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
                auto ask = [this, self, filePath]() {
                    if (self.expired()) return;
                    UltraCanvasFileLoader::RequestDocumentPassword(filePath, this,
                        [this, self, filePath](bool proceed, const std::string& typed) {
                            if (self.expired() || !proceed || typed.empty()) return;
                            OpenDocumentFromPath(filePath, typed);
                        });
                };
                if (auto* app = UltraCanvasApplication::GetInstance()) {
                    app->StartTimer(kPasswordPromptDelayMs, false, [ask](TimerId) { ask(); });
                } else {
                    ask();
                }
                return -1;
            }
        }

        // Create new document
        int docIndex = CreateNewDocument(PathToUtf8(p.filename()));

        // PDFs take a separate codepath: the tab's textArea is swapped out
        // for a UltraCanvasPDFView. Word-processing documents (.odt/.docx/.doc)
        // open in the rich document editor, and so does a presentation
        // (.pptx and kin, .odp / .otp / .fodp) as the outline of its slides.
        // Detect by extension (case-insensitive).
        bool ok;
        if (ext == "pdf") {
            ok = LoadPDFIntoDocument(docIndex, filePath);
        } else if (wordOrDeck) {
            ok = LoadWordIntoDocument(docIndex, filePath, password);
        } else {
            ok = LoadFileIntoDocument(docIndex, filePath);
        }

        if (!ok) {
            CloseDocument(docIndex);
            return -1;
        }

        // Loading settles the document's kind and language (hex for a binary
        // file, markdown for .md and for word documents), which is what decides
        // whether it is spell checked and how.
        ApplySpellCheckToDocument(docIndex);
        return docIndex;
    }

    int UltraCanvasTextEditor::FindDocumentIndexByPath(const std::string& filePath) const {
        // Compare normalized so the same file reached through a relative path,
        // a symlink or a resource path with ".." in it does not end up in two
        // tabs.
        const std::string normalizedPath = TextEditorConfigFile::NormalizeRecentPath(filePath);
        for (size_t i = 0; i < documents.size(); i++) {
            if (documents[i]->filePath.empty()) continue;
            if (documents[i]->filePath == filePath ||
                TextEditorConfigFile::NormalizeRecentPath(documents[i]->filePath) == normalizedPath) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    bool UltraCanvasTextEditor::HasOpenFile(const std::string& filePath) const {
        return FindDocumentIndexByPath(filePath) >= 0;
    }

    int UltraCanvasTextEditor::LineCountOf(const std::string& filePath) const {
        const int index = FindDocumentIndexByPath(filePath);
        if (index < 0 || index >= static_cast<int>(documents.size())) return -1;
        const auto& doc = documents[index];
        return doc && doc->textArea ? doc->textArea->GetLineCount() : -1;
    }

    void UltraCanvasTextEditor::CloseDocument(int index) {
        if (isDocumentClosing || index < 0 || index >= static_cast<int>(documents.size())) {
            return;
        }
        isDocumentClosing = true;
        auto doc = documents[index];

        // Check for unsaved changes
        if (doc->isModified) {
            ConfirmSaveChanges(index, [this, doc, index](bool shouldContinue) {
                if (shouldContinue) {
                    // Delete autosave backup
                    if (!doc->autosaveBackupPath.empty()) {
                        autosaveManager.DeleteBackup(doc->autosaveBackupPath);
                    }

                    // Remove from documents list
                    documents.erase(documents.begin() + index);

                    // Remove tab
                    tabContainer->RemoveTab(index);

                    // Update active document index
                    if (documents.empty()) {
                        if (canCloseEmptyWindow && canCloseEmptyWindow()) {
                            PerformClose();
                            return;
                        }
                        CreateNewDocument();
                    } else if (activeDocumentIndex >= static_cast<int>(documents.size())) {
                        activeDocumentIndex = static_cast<int>(documents.size()) - 1;
                    }

                    // Notify callback
                    if (onTabClosed) {
                        onTabClosed(index);
                    }
                    UpdateStatusBar();
                }
                isDocumentClosing = false;
            });
            // The answer clears isDocumentClosing, not this: the question may
            // still be open (it waits for a paint when the tab was not the
            // current one), and RemoveTab must not find the flag down and
            // close a second document - the one that took the closed tab's
            // place - leaving its tab on screen with no document behind it.
            return;
        } else {
            // No unsaved changes - close directly
            if (!doc->autosaveBackupPath.empty()) {
                autosaveManager.DeleteBackup(doc->autosaveBackupPath);
            }

            documents.erase(documents.begin() + index);
            tabContainer->RemoveTab(index);

            if (documents.empty()) {
                if (canCloseEmptyWindow && canCloseEmptyWindow()) {
                    if (onTabClosed) {
                        onTabClosed(index);
                    }
                    isDocumentClosing = false;
                    PerformClose();
                    return;
                }
                CreateNewDocument();
            } else if (activeDocumentIndex >= static_cast<int>(documents.size())) {
                activeDocumentIndex = static_cast<int>(documents.size()) - 1;
            }

            if (onTabClosed) {
                onTabClosed(index);
            }

            UpdateStatusBar();
        }
        isDocumentClosing = false;
    }

    std::shared_ptr<DocumentTab> UltraCanvasTextEditor::ExtractDocument(int index) {
        if (index < 0 || index >= static_cast<int>(documents.size())) {
            return nullptr;
        }

        auto doc = documents[index];

        // Remove from documents vector
        documents.erase(documents.begin() + index);

        // Remove the tab from TabbedContainer (bypass onTabClose callback)
        isDocumentClosing = true;
        tabContainer->RemoveTab(index);
        isDocumentClosing = false;

        // Update active index without auto-creating a new document
        if (documents.empty()) {
            activeDocumentIndex = -1;
        } else if (activeDocumentIndex >= static_cast<int>(documents.size())) {
            activeDocumentIndex = static_cast<int>(documents.size()) - 1;
        }

        UpdateStatusBar();
        return doc;
    }

    Point2Di UltraCanvasTextEditor::ScreenPointFromEvent(int x, int y) const {
        // The window's native size over its logical one is the step between
        // the two units: the display scale on X11 and Windows, 1 on macOS
        int logicalWidth = 0, logicalHeight = 0, nativeWidth = 0, nativeHeight = 0;
        GetWindowSize(logicalWidth, logicalHeight);
        GetNativeWindowSize(nativeWidth, nativeHeight);
        if (logicalWidth <= 0 || logicalHeight <= 0 || nativeWidth <= 0 || nativeHeight <= 0) {
            return Point2Di(x, y);
        }
        return Point2Di(
            static_cast<int>(std::lround(static_cast<double>(x) * nativeWidth / logicalWidth)),
            static_cast<int>(std::lround(static_cast<double>(y) * nativeHeight / logicalHeight)));
    }

    bool UltraCanvasTextEditor::ContentContainsScreenPoint(int screenX, int screenY) const {
        // The content's corner and the content's size, both in the screen's
        // units: the window's position is its frame's corner
        int left = 0, top = 0, width = 0, height = 0;
        GetContentScreenOrigin(left, top);
        GetNativeWindowSize(width, height);
        return screenX >= left && screenX < left + width &&
               screenY >= top && screenY < top + height;
    }

    int UltraCanvasTextEditor::AcceptDocument(std::shared_ptr<DocumentTab> doc) {
        if (!doc || !doc->textArea) return -1;

        // Assign new document ID to avoid conflicts
        doc->documentId = nextDocumentId++;

        // Add to documents vector
        documents.push_back(doc);
        int docIndex = static_cast<int>(documents.size()) - 1;

        // Rebind callbacks for this editor context
        SetupDocumentCallbacks(docIndex);

        // Apply this editor's current theme and view settings
        ApplyThemeToDocument(docIndex);
        doc->textArea->SetFontSize(GetFontSize());
        doc->textArea->SetShowLineNumbers(config.showLineNumbers);
        doc->textArea->SetWordWrap(config.wordWrap);
        doc->textArea->SetShowHiddenCharacters(config.showHiddenCharacters);
        ApplySpellCheckToDocument(docIndex);

        // Build the per-tab flex content and add it as the tab's content element.
        BuildDocumentContentBox(doc);

        // Add tab to TabbedContainer
        int tabIndex = tabContainer->AddTab(doc->fileName, doc->contentBox);

        // Activate the new tab
        activeDocumentIndex = docIndex;
        tabContainer->SetActiveTab(tabIndex);

        AttachSharedBarsToActiveTab();
        UpdateTabBadge(docIndex);
        UpdateTabTitle(docIndex);
        UpdateStatusBar();
        UpdateEncodingDropdown();
        UpdateLanguageDropdown();
        UpdateMarkdownToolbarVisibility();

        return docIndex;
    }

    void UltraCanvasTextEditor::SwitchToDocument(int index) {
        if (index < 0 || index >= static_cast<int>(documents.size())) {
            return;
        }

        // Avoid recursive callback: if already at this index, skip SetActiveTab
        // (SetActiveTab triggers onTabChange which calls SwitchToDocument again)
        bool needsTabSwitch = (activeDocumentIndex != index);
        
        activeDocumentIndex = index;

        // Update tab selection only if needed (prevents recursive callback)
        if (needsTabSwitch) {
            tabContainer->SetActiveTab(index);
        }

        auto doc = GetActiveDocument();
        if (doc && doc->IsRichDocument() && doc->richEdit) {
            // The text area of a word-processing tab is detached; focusing it
            // would take the caret out of the document the user can see.
            doc->richEdit->SetFocus(true);
            AttachSharedBarsToActiveTab();
            UpdateStatusBar();
            UpdateEncodingDropdown();
            UpdateEOLDropdown();
            UpdateLanguageDropdown();
            UpdateMarkdownToolbarVisibility();
            UpdateMarkdownToolbarState();
            UpdateMenuStates();
            UpdateTitle();
            return;
        }
        bool doSetFocus = true;
        if (doc && doc->textArea && doc->textArea->IsMarkdownHybridMode()) {
            auto cursorPos = doc->textArea->GetCursorPosition();
            if (cursorPos.columnIndex <= 0 && cursorPos.lineIndex <= 0) {
                doc->textArea->SetCursorPosition(LineColumnIndex::INVALID);
                doSetFocus = false;
            }
        }
        doc->textArea->SetFocus(doSetFocus);

        // Move the shared search bar / markdown toolbar into this tab's content boxes.
        AttachSharedBarsToActiveTab();

        // Update status bar and dropdowns
        UpdateStatusBar();
        UpdateEncodingDropdown();
        UpdateEOLDropdown();
        UpdateLanguageDropdown();
        UpdateMarkdownToolbarVisibility();
        UpdateMenuStates();
        UpdateTitle();
    }

    DocumentTab* UltraCanvasTextEditor::GetActiveDocument() {
        if (activeDocumentIndex >= 0 && activeDocumentIndex < static_cast<int>(documents.size())) {
            return documents[activeDocumentIndex].get();
        }
        return nullptr;
    }

    const DocumentTab* UltraCanvasTextEditor::GetActiveDocument() const {
        if (activeDocumentIndex >= 0 && activeDocumentIndex < static_cast<int>(documents.size())) {
            return documents[activeDocumentIndex].get();
        }
        return nullptr;
    }

void UltraCanvasTextEditor::SetDocumentModified(int index, bool modified) {
        if (index < 0 || index >= static_cast<int>(documents.size())) {
            return;
        }
 
        auto doc = documents[index];
        if (doc->isModified != modified) {
            doc->isModified = modified;
            doc->lastModifiedTime = std::chrono::steady_clock::now();
 
            UpdateTabTitle(index);
            UpdateTabBadge(index);
            UpdateTitle();
        }
        // Refresh toolbar state when the active document's modified flag changes
        if (index == activeDocumentIndex) {
            UpdateMenuStates();
        }
    }

    UltraCanvasRichTextEdit* UltraCanvasTextEditor::GetActiveRichEdit() const {
        const DocumentTab* doc = GetActiveDocument();
        if (!doc || !doc->IsRichDocument()) return nullptr;
        return doc->richEdit.get();
    }

    void UltraCanvasTextEditor::CaptureSavedContentBaseline(DocumentTab* doc) {
        if (!doc) return;
        // A rich document carries its own dirty flag (the element sets it on
        // every edit), so there is no text to hash.
        if (doc->IsRichDocument()) {
            if (doc->richEdit) doc->richEdit->SetModified(false);
            return;
        }
        const std::string content = doc->textArea ? doc->textArea->GetText() : std::string();
        doc->savedContentHash = std::hash<std::string>{}(content);
    }

    void UltraCanvasTextEditor::RefreshModifiedStateFromContent(int index, const std::string& currentContent) {
        if (index < 0 || index >= static_cast<int>(documents.size())) {
            return;
        }
        auto doc = documents[index];
        if (!doc) return;

        // Compare current content against the saved baseline so that undo/redo
        // back to the saved state clears the modified flag (and editing away
        // from it sets it). SetDocumentModified updates the tab marker and,
        // for the active document, the toolbar save icon.
        size_t currentHash = std::hash<std::string>{}(currentContent);
        SetDocumentModified(index, currentHash != doc->savedContentHash);
    }

    std::string UltraCanvasTextEditor::FormatFullTabTooltip(int index) {
        auto& doc = documents[index];
        std::string tooltipText;
        if (doc->isModified) {
            tooltipText = "<span weight=\"900\">" + Tr("Unsaved") + "</span>";  // ● red
        } else if (doc->isNewFile) {
            tooltipText = "<span weight=\"900\">" + Tr("Never saved") + "</span>";   // ● orange (colour is visual only — text says it)
        } else if (doc->isSaved) {
            tooltipText = "<span>" + Tr("Saved") + "</span>";            // ● green
        }
        if (!doc->filePath.empty()) {
            std::string srcPath;
            const std::string& fp = utf8_strreplace(doc->filePath, " ", "\u00A0");
#if defined(_WIN32) || defined(_WIN64)
            {
                const std::string& p = fp;
                size_t lastSep = p.find_last_of('\\');
                if (lastSep == std::string::npos) {
                    srcPath = p;
                } else {
                    std::string dirPart = p.substr(0, lastSep);
                    std::string fileName = p.substr(lastSep + 1);
                    std::vector<std::string> segments = utf8_split(dirPart, '\\');
                    for (const std::string& seg : segments) {
                        srcPath += seg + "\\\xe2\x80\x8b";
                    }
                    srcPath += fileName;
                }
            }
#else
            srcPath = fp;
#endif
            if (!tooltipText.empty()) {
                tooltipText += "\n" + srcPath;
            } else {
                tooltipText = srcPath;
            }
        } else {
            tooltipText = doc->fileName;
        }
        return tooltipText;
    }

    void UltraCanvasTextEditor::UpdateTabTitle(int index) {
        if (index < 0 || index >= static_cast<int>(documents.size())) {
            return;
        }

        auto doc = documents[index];
        std::string title = doc->fileName;

        tabContainer->SetTabTitle(index, title);

        tabContainer->SetTabTooltip(index, FormatFullTabTooltip(index));
        //tabContainer->SetTabTooltip(index, doc->filePath);
    }

    void UltraCanvasTextEditor::UpdateTabBadge(int index) {
        if (index < 0 || index >= static_cast<int>(documents.size())) {
            return;
        }

        auto doc = documents[index];
        // For PDFs the engine owns the dirty bit; sync it before deciding
        // which marker colour to show.
        if (doc->IsPdf() && doc->pdfView && doc->pdfView->GetDocument()) {
            doc->isModified = doc->pdfView->GetDocument()->IsDirty();
        } else if (doc->IsRichDocument() && doc->richEdit) {
            doc->isModified = doc->richEdit->IsModified();
        }
        bool showMarker = true;
        if (doc->isModified) {
            // Has unsaved edits — red marker. Checked before isNewFile so that a
            // brand-new file that has been typed into switches from the orange
            // "never saved" marker to the red "unsaved" marker (matches the
            // toolbar save icon, which keys off isModified).
            tabContainer->SetTabMarkerColor(index, Color(195, 30, 3, 255));
        } else if (doc->isNewFile) {
            // Never been saved and not yet edited — orange marker
            tabContainer->SetTabMarkerColor(index, Color(255, 165, 0, 255));
        } else if (doc->isSaved){
            // Saved and clean — green marker
            tabContainer->SetTabMarkerColor(index, Color(40, 167, 69, 255));
        } else {
            showMarker = false;
        }
        tabContainer->SetTabShowMarker(index, showMarker);
    }

// ===== FILE OPERATIONS =====

    bool UltraCanvasTextEditor::LoadPDFIntoDocument(int docIndex,
                                                    const std::string& filePath) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return false;
        }
        auto doc = documents[docIndex];

#if !defined(ULTRACANVAS_PLUGIN_PDF)
        // The PDF view is compiled only when MuPDF was found at configure
        // time (ULTRACANVAS_PLUGIN_PDF). Without it this build cannot show a
        // PDF, so say so instead of failing to link.
        UltraCanvasDialogManager::ShowMessage(
                TrF("This build of Texter has no PDF support (MuPDF was not found "
                    "when it was built), so {0} cannot be opened.",
                    PathToUtf8(PathFromUtf8(filePath).filename())),
                Tr("Open PDF"), DialogType::Warning, DialogButtons::OK, nullptr);
        (void)doc;
        return false;
#else
        // Build the PDF view at the same logical size as the textArea slot.
        // The container will resize it on layout passes.
        auto view = UltraCanvas::CreatePDFView(
            "PDFView_" + std::to_string(doc->documentId),
            0, 0,
            doc->textArea ? doc->textArea->GetWidth()  : GetWidth(),
            doc->textArea ? doc->textArea->GetHeight() : GetHeight());

        if (!view->LoadFromPath(filePath)) {
            debugOutput << "Failed to load PDF: " << filePath << std::endl;
            return false;
        }

        // Wire status-bar updates on page change.
        view->onPageChanged = [this, docIndex](int cur, int total) {
            if (docIndex == activeDocumentIndex) {
                UpdateStatusBar();
            }
            (void)cur; (void)total;
        };
        view->onError = [this](const std::string& msg) {
            debugOutput << "[PDF] " << msg << std::endl;
        };

        std::filesystem::path p(UltraCanvas::PathFromUtf8(filePath));
        doc->fileName     = PathToUtf8(p.filename());
        doc->filePath     = filePath;
        doc->isNewFile    = false;
        doc->isModified   = false;
        doc->isSaved      = true;
        doc->kind         = DocumentKind::Pdf;
        doc->language     = "PDF";
        doc->encoding     = "BINARY";
        doc->hasBOM       = false;
        doc->originalRawBytes.clear();
        doc->pdfView      = view;
        doc->lastSaveTime = std::chrono::steady_clock::now();

        // Swap the tab's content from the placeholder textArea to the PDF view.
        // The textArea stays alive (still referenced via doc->textArea) so the
        // existing null-checked textArea accesses elsewhere keep working, but
        // it's no longer in the tab's child tree.
        if (tabContainer) {
            tabContainer->SetTabContent(docIndex, view);
        }

        UpdateTabTitle(docIndex);
        UpdateTabBadge(docIndex);
        UpdateTitle();
        UpdateLanguageDropdown();
        UpdateEncodingDropdown();
        UpdateMarkdownToolbarVisibility();

        lastOpenedDirectory = PathToUtf8(p.parent_path());
        AddToRecentFiles(filePath);
        return true;
#endif
    }

    bool UltraCanvasTextEditor::LoadFileIntoDocument(int docIndex, const std::string& filePath) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return false;
        }

        try {
            // Read raw bytes from file in binary mode
            std::ifstream file(UltraCanvas::PathFromUtf8(filePath), std::ios::binary | std::ios::ate);
            if (!file.is_open()) {
                debugOutput << "Failed to open file: " << filePath << std::endl;
                return false;
            }

            std::streamsize fileSize = file.tellg();
            file.seekg(0, std::ios::beg);

            std::vector<uint8_t> rawBytes(static_cast<size_t>(fileSize));
            if (fileSize > 0) {
                file.read(reinterpret_cast<char*>(rawBytes.data()), fileSize);
            }
            file.close();

            auto doc = documents[docIndex];

            // Update filename from path
            std::filesystem::path p(UltraCanvas::PathFromUtf8(filePath));
            doc->fileName = PathToUtf8(p.filename());
            doc->filePath = filePath;
            doc->textArea->SetDocumentFilePath(filePath);
            doc->isNewFile = false;
            doc->isModified = false;
            doc->lastSaveTime = std::chrono::steady_clock::now();

            // Get file extension
            std::string ext = PathToUtf8(p.extension());
            if (!ext.empty() && ext[0] == '.') {
                ext = ext.substr(1);
            }

            // Check if this is a binary (non-text) file
            if (IsBinaryFile(rawBytes, ext)) {
                // Load in hex mode directly with raw bytes
                doc->encoding = "BINARY";
                doc->hasBOM = false;
                if (rawBytes.size() <= MAX_RAW_BYTES_CACHE) {
                    doc->originalRawBytes = rawBytes;
                } else {
                    doc->originalRawBytes.clear();
                }

                doc->textArea->SetEditingMode(TextAreaEditingMode::Hex);
                doc->textArea->SetRawBytes(rawBytes);
                doc->textArea->SetHighlightSyntax(false);
                doc->language = "Hex/Binary";
            } else {
                // Text file: detect encoding and convert
                DetectionResult detection = DetectEncoding(rawBytes);
                doc->encoding = detection.encoding;

                // Handle BOM
                size_t bomLength = 0;
                std::string bomEncoding = DetectBOM(rawBytes, bomLength);
                doc->hasBOM = !bomEncoding.empty();

                // Store raw bytes for potential re-encoding (if not too large)
                if (rawBytes.size() <= MAX_RAW_BYTES_CACHE) {
                    doc->originalRawBytes = rawBytes;
                } else {
                    doc->originalRawBytes.clear();
                }

                // Prepare content bytes (strip BOM if present)
                std::vector<uint8_t> contentBytes;
                if (bomLength > 0 && bomLength < rawBytes.size()) {
                    contentBytes.assign(rawBytes.begin() + bomLength, rawBytes.end());
                } else if (bomLength == 0) {
                    contentBytes = std::move(rawBytes);
                }
                // else: file is only BOM bytes, contentBytes stays empty

                // Convert to UTF-8
                std::string utf8Text;
                if (!ConvertToUtf8(contentBytes, doc->encoding, utf8Text)) {
                    // Conversion failed; fallback to ISO-8859-1 (always succeeds)
                    debugOutput << "Encoding conversion failed for " << doc->encoding
                              << ", falling back to ISO-8859-1" << std::endl;
                    doc->encoding = "ISO-8859-1";
                    ConvertToUtf8(contentBytes, "ISO-8859-1", utf8Text);
                }

                // Set text in editor (auto-detects line ending type)
                doc->textArea->SetText(utf8Text, false);
                doc->eolType = doc->textArea->GetLineEnding();

                if (ext == "md") {
                    doc->textArea->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
                } else if (doc->textArea->SetProgrammingLanguageForFile(doc->fileName, utf8Text)) {
                    // Full-filename match wins over extension (e.g. pom.xml -> POM,
                    // manifest.json -> WebManifest). Falls through to extension otherwise;
                    // a shared extension (.cls, .m) is settled by the text.
                    doc->textArea->SetHighlightSyntax(true);
                } else {
                    doc->textArea->SetHighlightSyntax(false);
                }
                doc->language = doc->textArea->GetCurrentProgrammingLanguage();
            }

            // Freshly loaded file content is the clean baseline.
            CaptureSavedContentBaseline(doc.get());

            UpdateTabTitle(docIndex);
            UpdateTabBadge(docIndex);
            UpdateTitle();
            UpdateEncodingDropdown();
            UpdateLanguageDropdown();
            UpdateMarkdownToolbarVisibility();

            // Track directory and recent files
            lastOpenedDirectory = PathToUtf8(p.parent_path());
            AddToRecentFiles(filePath);

            if (doc->textArea && doc->textArea->IsMarkdownHybridMode()) {
                doc->textArea->SetCursorPosition(LineColumnIndex::INVALID);
            }
            return true;

        } catch (const std::exception& e) {
            debugOutput << "Error loading file: " << e.what() << std::endl;
            return false;
        }
    }

    bool UltraCanvasTextEditor::LoadWordIntoDocument(int docIndex, const std::string& filePath,
                                                     const std::string& password) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return false;
        }
        try {
            auto doc = documents[docIndex];

            // The element shares ownership of the document, so the tab can
            // hand the very same blocks back to the writer on save.
            // Read through FileLoader - only a real word-processing file, so
            // a damaged one still falls back to the plain view below. A
            // presentation, by its extension, reads as the outline of its
            // slides.
            const bool presentation = IsPptxExtension(filePath) || IsOdpExtension(filePath);
            std::string loadError = "not a word-processing document";
            std::shared_ptr<UCRichDocument> document;
            if (presentation || DetectWordDocumentFormat(filePath) != WordDocumentFormat::Unknown)
                document = UltraCanvasFileLoader::LoadTextDocument(filePath, loadError, password);
            if (!document) {
                // A deck that cannot be read - protected or damaged - says
                // why: its bytes would tell nobody anything. So does a .doc,
                // a protected .docx, which is a compound file as a .doc is,
                // and a protected .odt, whose content is encrypted.
                if (presentation || DetectWordDocumentFormat(filePath) == WordDocumentFormat::LegacyDoc ||
                    IsEncryptedOdfPackage(filePath)) {
                    UltraCanvasDialogManager::ShowError(loadError, Tr("Unsupported Format"),
                                                        nullptr, this);
                    return false;
                }
                // Unreadable package (corrupt or mislabeled): fall back to the
                // ordinary loader so the user can still inspect the bytes.
                debugOutput << "Word document load failed (" << loadError
                            << "), falling back to raw view" << std::endl;
                return LoadFileIntoDocument(docIndex, filePath);
            }

            std::filesystem::path p(UltraCanvas::PathFromUtf8(filePath));
            doc->fileName = PathToUtf8(p.filename());
            doc->filePath = filePath;
            doc->textArea->SetDocumentFilePath(filePath);
            doc->isNewFile = false;
            doc->isModified = false;
            doc->isSaved = true;
            doc->lastSaveTime = std::chrono::steady_clock::now();

            // Build the WYSIWYG editor at the textArea's logical size; the
            // container resizes it on the next layout pass.
            auto view = UltraCanvas::CreateRichTextEdit(
                "RichEdit_" + std::to_string(doc->documentId),
                0, 0,
                doc->textArea ? doc->textArea->GetWidth()  : GetWidth(),
                doc->textArea ? doc->textArea->GetHeight() : GetHeight());
            view->SetDocument(std::move(document));
            view->SetModified(false);

            doc->encoding = "UTF-8";
            doc->hasBOM = false;
            doc->originalRawBytes.clear();
            doc->isWordDocument = true;
            doc->kind = DocumentKind::RichDocument;
            // Kept to save it protected again (as .docx); never written out.
            doc->password = password.empty()
                ? nullptr
                : std::make_shared<UltraCryptSecureBuffer>(password.data(), password.size());
            // Whatever currently fills the editor slot leaves it: the text area
            // on first load, an earlier rich editor when the tab is reloaded.
            std::shared_ptr<UltraCanvasUIElement> previousContent = doc->richEdit
                ? std::static_pointer_cast<UltraCanvasUIElement>(doc->richEdit)
                : std::static_pointer_cast<UltraCanvasUIElement>(doc->textArea);
            doc->richEdit = view;
            doc->language = "Rich Text";
            // The zoom the other tabs are shown at, on pages unless the user
            // turned that off.
            view->SetZoom(static_cast<float>(config.fontZoomPercent) / 100.0f);
            view->SetPageView(config.documentPageLayout);
            ApplyPageZoomFit(*view);

            // Swap the editor slot inside the tab rather than the whole tab
            // content: editorArea is the flex row that also holds the
            // formatting toolbar, and contentBox above it holds the search bar,
            // so both keep working. textArea stays allocated (and referenced by
            // doc->textArea) so the editor's null-checked textArea accesses
            // elsewhere keep working, but it leaves the tab's child tree.
            if (doc->editorArea) {
                if (previousContent) doc->editorArea->RemoveChild(previousContent);
                view->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexOrder(1)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
                doc->editorArea->AddChild(view);
            }
            SetupRichDocumentCallbacks(docIndex);
            ApplyNavigator(*doc);

            UpdateTabTitle(docIndex);
            UpdateTabBadge(docIndex);
            UpdateTitle();
            UpdateEncodingDropdown();
            UpdateLanguageDropdown();
            UpdateMarkdownToolbarVisibility();

            lastOpenedDirectory = PathToUtf8(p.parent_path());
            AddToRecentFiles(filePath);

            if (docIndex == activeDocumentIndex) {
                view->SetFocus(true);
                UpdateMarkdownToolbarState();
            }
            return true;

        } catch (const std::exception& e) {
            debugOutput << "Error loading word document: " << e.what() << std::endl;
            return false;
        }
    }

    bool UltraCanvasTextEditor::IsBinaryFile(const std::vector<uint8_t>& rawBytes, const std::string& extension) const {
        // Known binary file extensions
        static const std::vector<std::string> binaryExtensions = {
                // Executables and libraries (Windows)
                "exe", "dll", "obj", "lib", "pdb", "cab", "msi",
                // Executables and libraries (Linux)
                "so", "o", "a", "elf", "ko", "deb", "rpm",
                // Executables and libraries (macOS)
                "dylib", "pkg",
                // Executables and libraries (cross-platform)
                "bin", "wasm",
                // Mobile packages
                "apk", "ipa",
                // Images (binary raster/raw — NOT svg which is XML text)
                "png", "jpg", "jpeg", "gif", "bmp", "ico", "tiff", "tif", "webp",
                "psd", "raw", "cr2", "nef", "arw", "dng", "heic", "heif", "jxl", "avif",
                "hdr", "exr", "tga",
                // Audio
                "mp3", "wav", "flac", "aac", "ogg", "wma", "m4a", "opus", "aiff",
                // Video
                "mp4", "avi", "mkv", "mov", "wmv", "flv", "webm", "m4v", "mpg", "mpeg",
                // Archives
                "zip", "tar", "gz", "bz2", "xz", "7z", "rar", "zst", "lz4",
                // Documents. PDF is intentionally excluded: PDFs route to
                // UltraCanvasPDFView via LoadPDFIntoDocument before IsBinaryFile
                // is consulted. Likewise doc/docx/odt normally route to
                // LoadWordIntoDocument first — their entries here are only the
                // fallback for corrupt/mislabeled packages (hex view).
                "doc", "xls", "ppt",
                // Office Open XML / OpenDocument (ZIP-based binary containers)
                "docx", "xlsx", "pptx", "odt", "ods", "odp",
                // Fonts
                "ttf", "otf", "woff", "woff2", "eot",
                // Database
                "db", "sqlite", "sqlite3",
                // Disk images
                "iso", "img", "dmg",
                // Compiled/bytecode
                "class", "pyc", "pyo",
                // Network capture
                "pcap", "pcapng"
        };

        // Check extension first
        std::string extLower = extension;
        std::transform(extLower.begin(), extLower.end(), extLower.begin(), ::tolower);
        for (const auto& bext : binaryExtensions) {
            if (extLower == bext) return true;
        }

        // Content-based detection: check for null bytes and high ratio of non-text bytes
        if (rawBytes.empty()) return false;

        size_t sampleSize = std::min(rawBytes.size(), size_t(8192));
        int nullCount = 0;
        int controlCount = 0;

        for (size_t i = 0; i < sampleSize; i++) {
            uint8_t b = rawBytes[i];
            if (b == 0x00) {
                nullCount++;
            } else if (b < 0x08 || (b > 0x0D && b < 0x20 && b != 0x1B)) {
                // Control chars excluding tab, newline, carriage return, escape
                controlCount++;
            }
        }

        // Null bytes are a strong indicator of binary content
        if (nullCount > 0) return true;

        // High ratio of control characters suggests binary
        double controlRatio = static_cast<double>(controlCount) / static_cast<double>(sampleSize);
        if (controlRatio > 0.10) return true;

        return false;
    }

    namespace {
        // Why a file stream failed, in enough detail to act on: the step that
        // failed (opening or writing), then the framework's reading of the
        // destination - missing folder, read-only file, locked by another
        // program, disk full - or the system's own error (errno, which the C
        // runtime sets when it cannot open or write the file).
        // The step is a whole translated sentence per case - an English
        // phrase passed into a translated one would stay English in every
        // language. errno is read first, before Tr does anything.
        enum class SaveStep { Open, Write };
        std::string SaveFailureReason(const std::string& filePath, SaveStep step) {
            const int err = errno;
            std::string reason = (step == SaveStep::Open
                                      ? Tr("The file could not be opened for writing.")
                                      : Tr("The file could not be written completely.")) + "\n" +
                                 FileWriteFailureReason(filePath, err);
            if (err != 0) {
                reason += "\n" + TrF("(System error {0}: {1})", err, std::strerror(err));
            }
            return reason;
        }
    }

    bool UltraCanvasTextEditor::SaveDocument(int docIndex) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return false;
        }

        auto doc = documents[docIndex];

        if (doc->filePath.empty()) {
            lastSaveError = Tr("The document has no file name yet.");
            return false; // No file path set, use SaveDocumentAs
        }

        return SaveDocumentAs(docIndex, doc->filePath);
    }

    bool UltraCanvasTextEditor::SaveRichDocumentAs(int docIndex,
                                                   const std::string& filePath,
                                                   const std::string& targetExtension) {
        auto doc = documents[docIndex];
        const auto& document = doc->richEdit->GetDocument();
        if (!document) return false;

        if (targetExtension == "doc") {
            UltraCanvasDialogManager::ShowError(
                Tr("Saving to the legacy Word 97-2003 (.doc) format is not "
                "supported. Save as .docx instead."),
                Tr("Unsupported Format"), nullptr, this);
            lastSaveError = Tr("Texter cannot save the Word 97-2003 (.doc) format.");
            return false;
        }

        // A presentation (.pptx, .odp and their kin) is the document laid out
        // as a deck, a slide per first-level heading - but never over the deck
        // this tab was opened from, whose slides the outline would replace.
        if (IsPptxExtension(targetExtension) || IsOdpExtension(targetExtension)) {
            const bool fromDeck = IsPptxExtension(doc->filePath) || IsOdpExtension(doc->filePath);
            std::error_code ec;
            const bool samePath = !doc->filePath.empty() &&
                                  (doc->filePath == filePath ||
                                   std::filesystem::equivalent(PathFromUtf8(doc->filePath), PathFromUtf8(filePath), ec));
            if (fromDeck && samePath) {
                const std::string reason =
                    Tr("This tab shows the outline of the presentation's slides. Saving it under the "
                       "presentation's own name would replace the slides with the outline; save it under a new name.");
                UltraCanvasDialogManager::ShowError(reason, Tr("Save Failed"), nullptr, this);
                lastSaveError = reason;
                return false;
            }
        }

        if (targetExtension == "odt" || targetExtension == "docx" || IsPptxExtension(targetExtension) ||
            IsOdpExtension(targetExtension)) {
            // A document opened with a password stays protected: a .docx is
            // saved with it. An .odt cannot carry one here, so it is not
            // saved - unprotected - under the protected file's name or any
            // other; .docx keeps the password.
            std::string password;
            if (doc->password) password.assign(reinterpret_cast<const char*>(doc->password->Data()),
                                               doc->password->GetSize());
            if (!password.empty() && (targetExtension == "odt" || IsOdpExtension(targetExtension))) {
                const std::string reason =
                    Tr("This document was opened with a password. Texter cannot save an OpenDocument file "
                       "with a password; save it as .docx or .pptx to keep it protected.");
                UltraCanvasDialogManager::ShowError(reason, Tr("Save Failed"), nullptr, this);
                lastSaveError = reason;
                return false;
            }
            if (document->metadata.title.empty()) {
                document->metadata.title =
                    PathToUtf8(PathFromUtf8(filePath).stem());
            }
            std::string saveError;
            const bool saved = UltraCanvasFileLoader::SaveTextDocument(*document, filePath, saveError, password);
            UltraCrypt_SecureZero(password.data(), password.size());
            if (!saved) {
                debugOutput << "Failed to save document: " << saveError << std::endl;
                lastSaveError = saveError;
                UltraCanvasDialogManager::ShowError(saveError, Tr("Save Failed"),
                                                    nullptr, this);
                return false;
            }
            return true;
        }

        // Saving a word-processing document to a text target: serialise it.
        // Markdown and HTML keep the structure they can express; anything else
        // gets the plain text, which is the honest result for a .txt target.
        std::string text;
        if (targetExtension == "md" || targetExtension == "markdown") {
            RichDocumentMarkdownOptions options;
            options.imageDirectory =
                PathToUtf8(PathFromUtf8(filePath).parent_path());
            text = document->ToMarkdown(options);
        } else if (targetExtension == "html" || targetExtension == "htm") {
            text = document->ToHTML();
        } else {
            text = document->ToPlainText();
        }

        errno = 0;
        std::ofstream file(UltraCanvas::PathFromUtf8(filePath), std::ios::binary);
        if (!file.is_open()) {
            lastSaveError = SaveFailureReason(filePath, SaveStep::Open);
            debugOutput << "Failed to save file: " << filePath << ": " << lastSaveError << std::endl;
            return false;
        }
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        file.close();
        if (!file) {
            lastSaveError = SaveFailureReason(filePath, SaveStep::Write);
            return false;
        }
        return true;
    }

    bool UltraCanvasTextEditor::SaveDocumentAs(int docIndex, const std::string& filePath) {
        lastSaveError.clear();
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return false;
        }

        try {
            auto doc = documents[docIndex];

            // PDF documents save via the MuPDF engine, not the text encoder.
#if defined(ULTRACANVAS_PLUGIN_PDF)
            if (doc->IsPdf() && doc->pdfView) {
                if (!doc->pdfView->SaveAs(filePath)) {
                    debugOutput << "Failed to save PDF: " << filePath << std::endl;
                    lastSaveError = Tr("The PDF could not be written.");
                    return false;
                }
                doc->filePath     = filePath;
                std::filesystem::path p(UltraCanvas::PathFromUtf8(filePath));
                doc->fileName     = PathToUtf8(p.filename());
                doc->isModified   = false;
                doc->isSaved      = true;
                doc->isNewFile    = false;
                doc->lastSaveTime = std::chrono::steady_clock::now();
                UpdateTabTitle(docIndex);
                UpdateTabBadge(docIndex);
                UpdateTitle();
                AddToRecentFiles(filePath);
                return true;
            }
#endif

            std::string targetExt = PathToUtf8(PathFromUtf8(filePath).extension());
            if (!targetExt.empty() && targetExt[0] == '.') targetExt = targetExt.substr(1);
            std::transform(targetExt.begin(), targetExt.end(), targetExt.begin(), ::tolower);

            // A word-processing tab saves the document it is editing, with no
            // conversion in either direction — the runs the reader produced are
            // the runs the writer receives.
            if (doc->IsRichDocument() && doc->richEdit) {
                if (!SaveRichDocumentAs(docIndex, filePath, targetExt)) {
                    if (lastSaveError.empty()) lastSaveError = Tr("The document could not be written.");
                    return false;
                }
                doc->filePath = filePath;
                std::filesystem::path p(UltraCanvas::PathFromUtf8(filePath));
                doc->fileName = PathToUtf8(p.filename());
                doc->isNewFile = false;
                doc->isSaved = true;
                doc->isModified = false;
                doc->lastSaveTime = std::chrono::steady_clock::now();
                doc->richEdit->SetModified(false);
                if (!doc->autosaveBackupPath.empty()) {
                    autosaveManager.DeleteBackup(doc->autosaveBackupPath);
                    doc->autosaveBackupPath = "";
                }
                SetDocumentModified(docIndex, false);
                UpdateTabTitle(docIndex);
                UpdateTitle();
                UpdateStatusBar();
                AddToRecentFiles(filePath);
                if (onFileSaved) {
                    onFileSaved(filePath, docIndex);
                }
                return true;
            }

            // Word-processing targets (.odt/.docx) reached from a text tab are
            // written as document packages: the editor's markdown converts back
            // through UCRichDocument. Hex-mode tabs skip this and save raw bytes.
            bool isWordTarget = (targetExt == "odt" || targetExt == "docx" || targetExt == "doc")
                                && !doc->textArea->IsHexMode();

            // In hex mode, save raw bytes directly — no encoding conversion, no BOM
            if (doc->textArea->IsHexMode()) {
                std::vector<uint8_t> rawBytes = doc->textArea->GetRawBytes();
                errno = 0;
                std::ofstream file(UltraCanvas::PathFromUtf8(filePath), std::ios::binary);
                if (!file.is_open()) {
                    lastSaveError = SaveFailureReason(filePath, SaveStep::Open);
                    debugOutput << "Failed to save file: " << filePath << ": " << lastSaveError << std::endl;
                    return false;
                }
                file.write(reinterpret_cast<const char*>(rawBytes.data()),
                           static_cast<std::streamsize>(rawBytes.size()));
                file.close();
                if (!file) {
                    lastSaveError = SaveFailureReason(filePath, SaveStep::Write);
                    debugOutput << "Failed to save file: " << filePath << ": " << lastSaveError << std::endl;
                    return false;
                }
            } else if (isWordTarget) {
                if (targetExt == "doc") {
                    UltraCanvasDialogManager::ShowError(
                        Tr("Saving to the legacy Word 97-2003 (.doc) format is not "
                        "supported. Save as .docx instead."),
                        Tr("Unsupported Format"), nullptr, this);
                    return false;
                }
                // Relative image paths in the markdown resolve against the
                // document's directory; extracted embedded images use absolute
                // paths and re-embed on their own.
                std::string baseDir =
                    PathToUtf8(PathFromUtf8(filePath).parent_path());
                UCRichDocument rich =
                    UCRichDocument::FromMarkdown(doc->textArea->GetText(), baseDir);
                rich.metadata.title = PathToUtf8(PathFromUtf8(filePath).stem());
                std::string saveError;
                if (!UltraCanvasFileLoader::SaveTextDocument(rich, filePath, saveError)) {
                    debugOutput << "Failed to save document: " << saveError << std::endl;
                    lastSaveError = saveError;
                    UltraCanvasDialogManager::ShowError(saveError, Tr("Save Failed"),
                                                        nullptr, this);
                    return false;
                }
                doc->isWordDocument = true;
                doc->encoding = "UTF-8";
                doc->hasBOM = false;
                if (!doc->textArea->IsMarkdownHybridMode()) {
                    doc->textArea->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
                    doc->language = doc->textArea->GetCurrentProgrammingLanguage();
                    UpdateLanguageDropdown();
                    UpdateMarkdownToolbarVisibility();
                }
            } else {
                std::string utf8Text = doc->textArea->GetTextForSave();

                // Convert from UTF-8 to document encoding
                std::vector<uint8_t> outputBytes;

                if (doc->encoding == "UTF-8") {
                    outputBytes.assign(utf8Text.begin(), utf8Text.end());
                } else {
                    if (!ConvertFromUtf8(utf8Text, doc->encoding, outputBytes)) {
                        debugOutput << "Failed to convert to encoding " << doc->encoding
                                  << " while saving " << filePath
                                  << ", falling back to UTF-8" << std::endl;
                        outputBytes.assign(utf8Text.begin(), utf8Text.end());
                        doc->encoding = "UTF-8";
                        UpdateEncodingDropdown();
                    }
                }

                errno = 0;
                std::ofstream file(UltraCanvas::PathFromUtf8(filePath), std::ios::binary);
                if (!file.is_open()) {
                    lastSaveError = SaveFailureReason(filePath, SaveStep::Open);
                    debugOutput << "Failed to save file: " << filePath << ": " << lastSaveError << std::endl;
                    return false;
                }

                // Write BOM if the original file had one
                if (doc->hasBOM) {
                    if (doc->encoding == "UTF-8") {
                        const uint8_t bom[] = {0xEF, 0xBB, 0xBF};
                        file.write(reinterpret_cast<const char*>(bom), 3);
                    } else if (doc->encoding == "UTF-16LE") {
                        const uint8_t bom[] = {0xFF, 0xFE};
                        file.write(reinterpret_cast<const char*>(bom), 2);
                    } else if (doc->encoding == "UTF-16BE") {
                        const uint8_t bom[] = {0xFE, 0xFF};
                        file.write(reinterpret_cast<const char*>(bom), 2);
                    }
                }

                file.write(reinterpret_cast<const char*>(outputBytes.data()),
                           static_cast<std::streamsize>(outputBytes.size()));
                file.close();
                if (!file) {
                    lastSaveError = SaveFailureReason(filePath, SaveStep::Write);
                    debugOutput << "Failed to save file: " << filePath << ": " << lastSaveError << std::endl;
                    return false;
                }
            }

            doc->filePath = filePath;
            doc->textArea->SetDocumentFilePath(filePath);
            bool wasNewFile = doc->isNewFile;
            doc->isNewFile = false;
            doc->isSaved = true;
            doc->lastSaveTime = std::chrono::steady_clock::now();

            // Update filename
            std::filesystem::path p(UltraCanvas::PathFromUtf8(filePath));
            doc->fileName = PathToUtf8(p.filename());

            // Detect language from file extension on first save
            if (wasNewFile) {
                std::string ext = PathToUtf8(p.extension());
                if (!ext.empty() && ext[0] == '.') {
                    ext = ext.substr(1);
                }

                if (ext == "md" || ext == "odt" || ext == "docx") {
                    doc->textArea->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
                } else if (doc->textArea->SetProgrammingLanguageForFile(
                               doc->fileName, doc->textArea->GetText())) {
                    // Full-filename match wins over extension (e.g. pom.xml -> POM,
                    // manifest.json -> WebManifest). Falls through to extension otherwise;
                    // a shared extension (.cls, .m) is settled by the text.
                    doc->textArea->SetHighlightSyntax(true);
                } else {
                    doc->textArea->SetHighlightSyntax(false);
                }
                doc->language = doc->textArea->GetCurrentProgrammingLanguage();
                UpdateLanguageDropdown();
                UpdateMarkdownToolbarVisibility();
            }

            // Clear raw bytes cache since we just saved a fresh version
            doc->originalRawBytes.clear();

            // Content just written to disk becomes the new clean baseline, so a
            // subsequent edit-then-undo correctly returns to the saved status.
            CaptureSavedContentBaseline(doc.get());
            SetDocumentModified(docIndex, false);

            // Delete autosave backup
            if (!doc->autosaveBackupPath.empty()) {
                autosaveManager.DeleteBackup(doc->autosaveBackupPath);
                doc->autosaveBackupPath = "";
            }

            UpdateTabTitle(docIndex);
            UpdateTitle();
            UpdateStatusBar();

            // Track in recent files
//            recentFilesManager.AddFile(filePath);
//            UpdateRecentFilesMenu();
            AddToRecentFiles(filePath);

            if (onFileSaved) {
                onFileSaved(filePath, docIndex);
            }

            return true;

        } catch (const std::exception& e) {
            debugOutput << "Error saving file: " << e.what() << std::endl;
            lastSaveError = std::string("Saving stopped with an error: ") + e.what();
            return false;
        }
    }

// ===== AUTOSAVE =====

    void UltraCanvasTextEditor::PerformAutosave(bool force) {
        if (!force && !autosaveManager.ShouldAutosave()) {
            return;
        }

        for (size_t i = 0; i < documents.size(); i++) {
            if (documents[i]->isModified) {
                AutosaveDocument(static_cast<int>(i));
            }
        }
        autosaveManager.ResetTimer();
    }

    void UltraCanvasTextEditor::AutosaveDocument(int docIndex) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return;
        }

        auto doc = documents[docIndex];

        // A backup is a text file that recovery reopens as a text tab, so a PDF
        // or word-processing tab has nothing it could usefully write there —
        // its content does not live in the text area at all.
        if (doc->IsPdf() || doc->IsRichDocument()) {
            return;
        }

        // Create backup path if not exists
        if (doc->autosaveBackupPath.empty()) {
            doc->autosaveBackupPath = autosaveManager.CreateBackupPath(doc->filePath, docIndex);
        }

        if (doc->autosaveBackupPath.empty()) {
            return; // Failed to create backup path
        }

        // Save backup
        std::string content = doc->textArea->GetText();
        if (autosaveManager.SaveBackup(doc->autosaveBackupPath, content,
                                       doc->filePath, doc->encoding, doc->language)) {
            debugOutput << "Autosaved: " << doc->fileName << std::endl;
        }
    }

    // Phase 1: synchronous session restore + orphan-backup scan.
    // Runs while the splash screen is visible — no UI prompts here.
    // Stores any orphan backups in pendingOrphanBackups for PromptCrashRecovery().
    void UltraCanvasTextEditor::RestoreSessionDocuments() {
        int savedActiveIndex = 0;
        auto sessionDocs = configFile.LoadSession(savedActiveIndex);

        int sessionOpened = 0;
        std::unordered_set<std::string> referencedBackups;

        for (const auto& sd : sessionDocs) {
            int docIndex = -1;

            if (!sd.filePath.empty()) {
                // Saved file — reopen from disk
                if (!std::filesystem::exists(UltraCanvas::PathFromUtf8(sd.filePath))) {
                    debugOutput << "UltraTexter: session file no longer exists: "
                                << sd.filePath << std::endl;
                    continue;
                }
                docIndex = OpenDocumentFromPath(sd.filePath);
                if (docIndex < 0) continue;

                // If the user had unsaved edits on top of this file, overlay them
                if (sd.wasModified && !sd.backupPath.empty()
                    && std::filesystem::exists(UltraCanvas::PathFromUtf8(sd.backupPath))) {
                    std::string content, origPath, enc, lang;
                    if (autosaveManager.LoadBackup(sd.backupPath, content, origPath, enc, lang)) {
                        RecoverBackupIntoDocument(docIndex, sd.backupPath, content, enc, lang);
                        referencedBackups.insert(sd.backupPath);
                    }
                }
            } else {
                // Unsaved tab — must have a backup to carry any content forward
                if (sd.backupPath.empty() || !std::filesystem::exists(UltraCanvas::PathFromUtf8(sd.backupPath))) {
                    continue;
                }
                std::string content, origPath, enc, lang;
                if (!autosaveManager.LoadBackup(sd.backupPath, content, origPath, enc, lang)) {
                    continue;
                }
                // Start from a fresh "RecoveredN" placeholder; the persisted
                // displayName may be a stale "RecoveredN" itself, and
                // RecoverBackupIntoDocument re-derives the real name from the
                // recovered content below.
                std::string name = GenerateUniqueDocumentName(Tr("Recovered"));
                docIndex = CreateNewDocument(name);
                RecoverBackupIntoDocument(docIndex, sd.backupPath,
                                          content,
                                          !enc.empty() ? enc : sd.encoding,
                                          !lang.empty() ? lang : sd.language);
                referencedBackups.insert(sd.backupPath);
            }

            if (docIndex >= 0) sessionOpened++;
        }

        // Close the initial empty Untitled document if session restored anything
        if (sessionOpened > 0 && !documents.empty()
            && documents[0]->isNewFile && !documents[0]->isModified
            && documents[0]->filePath.empty()
            && documents[0]->autosaveBackupPath.empty()) {
            CloseDocument(0);
        }

        // Restore active tab from session
        if (sessionOpened > 0 && savedActiveIndex >= 0
            && savedActiveIndex < static_cast<int>(documents.size())) {
            SwitchToDocument(savedActiveIndex);
            // Force tab bar to scroll the active tab into view —
            // SwitchToDocument may have run while tabbarLayoutDirty was true,
            // which causes SetActiveTab to skip EnsureTabVisible.
            tabContainer->EnsureTabVisible(savedActiveIndex);
            tabContainer->InvalidateTabbar();
        }

        // Scan for orphan autosave backups now (filesystem I/O behind the splash).
        // PromptCrashRecovery() reads pendingOrphanBackups and reopens whatever
        // remains, without asking.
        pendingOrphanBackups.clear();
        std::vector<std::string> allBackups = autosaveManager.FindExistingBackups();
        for (const auto& b : allBackups) {
            if (referencedBackups.find(b) == referencedBackups.end()) {
                pendingOrphanBackups.push_back(b);
            }
        }
    }

    // Phase 2: recover orphan crash backups. Runs after the splash has closed.
    // Every autosaved file from the previous session is reopened straight away
    // (marked modified, so nothing is lost) - no question is asked.
    void UltraCanvasTextEditor::PromptCrashRecovery() {
        hasCheckedForBackups = true;

        if (pendingOrphanBackups.empty()) return;

        // Take the list so a second call cannot recover the same files twice.
        std::vector<std::string> backups;
        backups.swap(pendingOrphanBackups);

        for (const auto& backupPath : backups) {
            OfferRecoveryForBackup(backupPath);
        }
    }

    void UltraCanvasTextEditor::RecoverBackupIntoDocument(
            int docIndex, const std::string& backupPath,
            const std::string& content, const std::string& encoding,
            const std::string& language) {
        auto doc = documents[docIndex];
        doc->textArea->SetText(content, false);
        doc->isModified = true;
        doc->autosaveBackupPath = backupPath;

        if (!encoding.empty()) {
            doc->encoding = encoding;
        }
        if (!language.empty()) {
            doc->language = language;
            doc->languageChosen = true;
            if (language == "Markdown") {
                doc->textArea->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
            } else if (language != "Plain Text") {
                doc->textArea->SetHighlightSyntax(true);
                doc->textArea->SetProgrammingLanguage(language);
            }
        }

        // Recovery never fires onTextChanged (SetText was called with
        // runNotifications=false), so re-derive the tab name from the recovered
        // content here — fixes stale "RecoveredN" names on unsaved tabs.
        RefreshAutoDisplayName(docIndex);

        ApplySpellCheckToDocument(docIndex);
        UpdateTabTitle(docIndex);
        UpdateTabBadge(docIndex);
        UpdateEncodingDropdown();
        UpdateLanguageDropdown();
        UpdateMarkdownToolbarVisibility();
    }

    void UltraCanvasTextEditor::OfferRecoveryForBackup(const std::string& backupPath) {
        std::string content, originalPath, encoding, language;
        if (!autosaveManager.LoadBackup(backupPath, content, originalPath, encoding, language)) {
            return;
        }

        // If this file is already open from session restore, replace its content
        if (!originalPath.empty()) {
            for (size_t i = 0; i < documents.size(); i++) {
                if (documents[i]->filePath == originalPath) {
                    RecoverBackupIntoDocument(static_cast<int>(i), backupPath,
                                              content, encoding, language);
                    return;
                }
            }
        }

        // No matching session tab — create a new document
        std::string displayName;
        if (!originalPath.empty()) {
            std::filesystem::path p(UltraCanvas::PathFromUtf8(originalPath));
            displayName = PathToUtf8(p.filename());
        } else {
            displayName = GenerateUniqueDocumentName(Tr("Recovered"));
        }

        int docIndex = CreateNewDocument(displayName);
        auto doc = documents[docIndex];

        if (!originalPath.empty()) {
            doc->filePath = originalPath;
            doc->isNewFile = false;
        }

        RecoverBackupIntoDocument(docIndex, backupPath, content, encoding, language);
    }

// ===== MARKDOWN TOOLBAR =====

    bool UltraCanvasTextEditor::IsMarkdownMode() const {
        auto doc = GetActiveDocument();
        return doc && doc->language == "Markdown";
    }

    void UltraCanvasTextEditor::UpdateMarkdownToolbarVisibility() {
        if (!markdownToolbar) return;
        // A word-processing tab gets the same bar: the buttons mean the format
        // rather than the markup, which ApplyFormatCommand sorts out.
        const bool isRich = GetActiveRichEdit() != nullptr;
        bool show = (IsMarkdownMode() || isRich) && config.showMarkdownToolbar;
        markdownToolbar->SetVisible(show);

        // Every button has a rich-document counterpart now; a tab switched
        // from an older state keeps whatever it was left with, so clear it.
        if (auto btn = markdownToolbar->GetWidget("md-checklist")) {
            btn->SetDisabled(false);
        }
        // Insert Table works in both modes now, so it is never disabled here;
        // clearing it matters because a tab switched from Markdown to a word
        // processing document keeps whatever state it was left in.
        if (auto btn = markdownToolbar->GetWidget("md-table")) {
            btn->SetDisabled(false);
        }
        // Shown means Flex, not Block: the toolbar lays its buttons out as a
        // centred flex column, and Block put the separators at the left edge.
        markdownToolbar->layout.display =
                show ? CSSLayout::DisplayType::Flex : CSSLayout::DisplayType::NoDisplay;
        if (!show && headingSubToolbar) {
            headingSubToolbar->SetVisible(false);
        }
        // No TextArea margin needed: the markdown toolbar is an in-flow flex-row sibling that
        // naturally sits left of the text area (and collapses out when display:NoDisplay).
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasTextEditor::ApplyFormatCommand(FormatCommand command) {
        UltraCanvasRichTextEdit* rich = GetActiveRichEdit();

        // In a Markdown tab the button writes markup; in a word-processing tab
        // it applies the format to the document itself. Everything else about
        // the button — icon, tooltip, pressed state — is the same.
        switch (command) {
            case FormatCommand::Bold:
                if (rich) rich->ToggleBold();
                else InsertMarkdownSnippet("**", "**", Tr("bold text"));
                break;
            case FormatCommand::Italic:
                if (rich) rich->ToggleItalic();
                else InsertMarkdownSnippet("*", "*", Tr("emphasized text"));
                break;
            case FormatCommand::Superscript:
                if (rich) rich->ToggleSuperscript();
                else InsertMarkdownSnippet("^", "^", "sup");
                break;
            case FormatCommand::Subscript:
                if (rich) rich->ToggleSubscript();
                else InsertMarkdownSnippet("~", "~", "sub");
                break;
            case FormatCommand::BulletList:
                if (rich) rich->ToggleBulletList();
                else InsertMarkdownLinePrefix("- ", Tr("list item"));
                break;
            case FormatCommand::NumberedList:
                if (rich) rich->ToggleNumberedList();
                else InsertMarkdownLinePrefix("1. ", Tr("list item"));
                break;
            case FormatCommand::Checklist:
                if (rich) rich->ToggleCheckList();
                else InsertMarkdownLinePrefix("- [ ] ", Tr("list item"));
                break;
            case FormatCommand::Quote:
                if (rich) rich->ToggleBlockQuote();
                else InsertMarkdownLinePrefix("> ", "quote");
                break;
            case FormatCommand::CodeBlock:
                if (rich) rich->ToggleCodeBlock();
                else InsertMarkdownSnippet("```\n", "\n```", "code");
                break;
            case FormatCommand::Table:
                // The Markdown tab writes a pipe table; a word-processing tab
                // gets a real one, sized the same 2x2 so the button means the
                // same thing in both. The caret lands in its first cell.
                if (rich) rich->InsertTable(2, 2, /*headerRow=*/true);
                else {
                    InsertMarkdownSnippet(
                        "| ", " | Column 2 |\n|----------|----------|\n|          |          |",
                        Tr("Column 1"));
                }
                break;
            case FormatCommand::Link:
                if (rich) {
                    UltraCanvasDialogManager::ShowInputDialog(
                        Tr("Link address:"), Tr("Insert Hyperlink"), "https://",
                        InputType::URL,
                        [this](DialogResult result, const std::string& target) {
                            if (result != DialogResult::OK || target.empty()) return;
                            if (auto* edit = GetActiveRichEdit()) edit->SetLink(target);
                        },
                        GetWindow());
                } else {
                    InsertMarkdownSnippet("[", "](http://example.com/)", Tr("Link title"));
                }
                break;
            case FormatCommand::Image:
                if (rich) {
                    FileDialogOptions opts;
                    opts.title = Tr("Insert Image");
                    opts.initialDirectory = lastOpenedDirectory;
                    opts.parentWindow = GetWindow();
                    // Every picture type this build reads (FileLoader's
                    // list), and SVG, which the image reader draws too
                    UltraCanvasFileLoader::AddLoadTypes(opts, Tr("Images"), {MediaFormatCategory::Bitmap});
                    if (!opts.filters.empty()) opts.filters.back().extensions.push_back("svg");
                    opts.AddFilter(Tr("All Files"), "*");
                    UltraCanvasFileLoader::OpenFileDialog(
                        opts,
                        [this](DialogResult result, const std::string& path) {
                            if (result != DialogResult::OK || path.empty()) return;
                            auto* edit = GetActiveRichEdit();
                            // The bytes are copied into the document's media
                            // store, so the picture survives the save.
                            if (edit && !edit->InsertImageFromFile(path)) {
                                UltraCanvasDialogManager::ShowError(
                                    Tr("Could not read the image file."),
                                    Tr("Insert Image"), nullptr, this);
                            }
                        });
                } else {
                    InsertMarkdownSnippet("![", "](image path)", Tr("Image title"));
                }
                break;
            case FormatCommand::Heading1:
            case FormatCommand::Heading2:
            case FormatCommand::Heading3:
            case FormatCommand::Heading4:
            case FormatCommand::Heading5: {
                int level = 1 + static_cast<int>(command)
                              - static_cast<int>(FormatCommand::Heading1);
                if (rich) {
                    // Clicking the level a paragraph already has turns it back
                    // into body text, which is what the pressed state promises.
                    rich->SetHeadingLevel(
                        rich->GetCurrentHeadingLevel() == level ? 0 : level);
                } else {
                    InsertMarkdownLinePrefix(std::string(level, '#') + " ", Tr("Heading"));
                }
                break;
            }
        }

        UpdateMarkdownToolbarState();
    }

    void UltraCanvasTextEditor::InsertMarkdownSnippet(
            const std::string& prefix, const std::string& suffix,
            const std::string& sampleText) {
        auto doc = GetActiveDocument();
        if (!doc || !doc->textArea) return;

        if (doc->textArea->HasSelection()) {
            std::string selectedText = doc->textArea->GetSelectedText();

            // --- LINE-PREFIX MODE (suffix empty): list, quote, heading ---
            if (suffix.empty()) {
                // Split selection into lines
                std::vector<std::string> selLines;
                std::istringstream stream(selectedText);
                std::string line;
                while (std::getline(stream, line)) {
                    selLines.push_back(line);
                }

                // Detect: are ALL selected lines already prefixed?
                bool allHavePrefix = !selLines.empty();
                // For heading format-switch: detect if all lines have a DIFFERENT heading level
                bool allHaveDifferentHeading = false;
                std::string existingHeadingPrefix;

                for (const auto& sl : selLines) {
                    // Strip leading whitespace for prefix comparison
                    int ws = 0;
                    while (ws < static_cast<int>(sl.size()) &&
                           (sl[ws] == ' ' || sl[ws] == '\t')) ws++;
                    std::string trimmedLine = sl.substr(ws);

                    if (trimmedLine.rfind(prefix, 0) != 0) {
                        allHavePrefix = false;
                    }
                }

                // Check for heading format-switch: prefix starts with '#'
                if (!allHavePrefix && !prefix.empty() && prefix[0] == '#') {
                    allHaveDifferentHeading = true;
                    for (const auto& sl : selLines) {
                        int ws = 0;
                        while (ws < static_cast<int>(sl.size()) &&
                               (sl[ws] == ' ' || sl[ws] == '\t')) ws++;
                        std::string trimmedLine = sl.substr(ws);
                        if (!trimmedLine.empty() && trimmedLine[0] == '#') {
                            // Has some heading — record it for stripping
                            int hEnd = 0;
                            while (hEnd < static_cast<int>(trimmedLine.size()) &&
                                   trimmedLine[hEnd] == '#') hEnd++;
                            if (hEnd < static_cast<int>(trimmedLine.size()) &&
                                trimmedLine[hEnd] == ' ') {
                                // It's a valid heading — will be replaced
                            } else {
                                allHaveDifferentHeading = false;
                            }
                        } else {
                            allHaveDifferentHeading = false;
                        }
                    }
                }

                // Check for list format-switch: switching between "- ", "1. ", "- [ ] "
                bool listFormatSwitch = false;
                std::string existingListPrefix;
                if (!allHavePrefix && !prefix.empty() &&
                    (prefix == "- " || prefix == "1. " || prefix == "- [ ] " ||
                     prefix == "* " || prefix == "+ ")) {
                    listFormatSwitch = true;
                    for (const auto& sl : selLines) {
                        int ws = 0;
                        while (ws < static_cast<int>(sl.size()) &&
                               (sl[ws] == ' ' || sl[ws] == '\t')) ws++;
                        std::string trimmedLine = sl.substr(ws);
                        bool hasListPrefix =
                                (trimmedLine.rfind("- [ ] ", 0) == 0) ||
                                (trimmedLine.rfind("- [x] ", 0) == 0) ||
                                (trimmedLine.rfind("- [X] ", 0) == 0) ||
                                (trimmedLine.rfind("- ", 0) == 0) ||
                                (trimmedLine.rfind("* ", 0) == 0) ||
                                (trimmedLine.rfind("+ ", 0) == 0);
                        // Check ordered list
                        if (!hasListPrefix) {
                            int p = 0;
                            while (p < static_cast<int>(trimmedLine.size()) &&
                                   std::isdigit(static_cast<unsigned char>(trimmedLine[p]))) p++;
                            if (p > 0 && p < static_cast<int>(trimmedLine.size()) &&
                                (trimmedLine[p] == '.' || trimmedLine[p] == ')') &&
                                p + 1 < static_cast<int>(trimmedLine.size()) &&
                                trimmedLine[p + 1] == ' ') {
                                hasListPrefix = true;
                            }
                        }
                        if (!hasListPrefix) {
                            listFormatSwitch = false;
                            break;
                        }
                    }
                }

                doc->textArea->DeleteSelection();

                if (allHavePrefix) {
                    // TOGGLE OFF: remove the prefix from each line
                    std::string result;
                    for (size_t i = 0; i < selLines.size(); i++) {
                        if (i > 0) result += '\n';
                        int ws = 0;
                        while (ws < static_cast<int>(selLines[i].size()) &&
                               (selLines[i][ws] == ' ' || selLines[i][ws] == '\t')) ws++;
                        std::string leading = selLines[i].substr(0, ws);
                        std::string trimmedLine = selLines[i].substr(ws);
                        if (trimmedLine.rfind(prefix, 0) == 0) {
                            result += leading + trimmedLine.substr(prefix.size());
                        } else {
                            result += selLines[i];
                        }
                    }
                    doc->textArea->InsertText(result);
                } else if (allHaveDifferentHeading) {
                    // FORMAT SWITCH: replace existing heading prefix with new one
                    std::string result;
                    for (size_t i = 0; i < selLines.size(); i++) {
                        if (i > 0) result += '\n';
                        int ws = 0;
                        while (ws < static_cast<int>(selLines[i].size()) &&
                               (selLines[i][ws] == ' ' || selLines[i][ws] == '\t')) ws++;
                        std::string leading = selLines[i].substr(0, ws);
                        std::string trimmedLine = selLines[i].substr(ws);
                        // Strip existing heading
                        int hEnd = 0;
                        while (hEnd < static_cast<int>(trimmedLine.size()) &&
                               trimmedLine[hEnd] == '#') hEnd++;
                        if (hEnd < static_cast<int>(trimmedLine.size()) &&
                            trimmedLine[hEnd] == ' ') {
                            result += leading + prefix + trimmedLine.substr(hEnd + 1);
                        } else {
                            result += leading + prefix + trimmedLine;
                        }
                    }
                    doc->textArea->InsertText(result);
                } else if (listFormatSwitch) {
                    // FORMAT SWITCH: replace existing list prefix with new one
                    std::string result;
                    int orderedNumber = 1;
                    for (size_t i = 0; i < selLines.size(); i++) {
                        if (i > 0) result += '\n';
                        int ws = 0;
                        while (ws < static_cast<int>(selLines[i].size()) &&
                               (selLines[i][ws] == ' ' || selLines[i][ws] == '\t')) ws++;
                        std::string leading = selLines[i].substr(0, ws);
                        std::string trimmedLine = selLines[i].substr(ws);
                        // Strip existing list prefix
                        std::string content = trimmedLine;
                        if (trimmedLine.rfind("- [ ] ", 0) == 0 ||
                            trimmedLine.rfind("- [x] ", 0) == 0 ||
                            trimmedLine.rfind("- [X] ", 0) == 0) {
                            content = trimmedLine.substr(6);
                        } else if (trimmedLine.rfind("- ", 0) == 0 ||
                                   trimmedLine.rfind("* ", 0) == 0 ||
                                   trimmedLine.rfind("+ ", 0) == 0) {
                            content = trimmedLine.substr(2);
                        } else {
                            // Ordered list
                            int p = 0;
                            while (p < static_cast<int>(trimmedLine.size()) &&
                                   std::isdigit(static_cast<unsigned char>(trimmedLine[p]))) p++;
                            if (p > 0 && p + 1 < static_cast<int>(trimmedLine.size()) &&
                                (trimmedLine[p] == '.' || trimmedLine[p] == ')') &&
                                trimmedLine[p + 1] == ' ') {
                                content = trimmedLine.substr(p + 2);
                            }
                        }
                        // Apply new prefix
                        if (prefix == "1. ") {
                            result += leading + std::to_string(orderedNumber++) + ". " + content;
                        } else {
                            result += leading + prefix + content;
                        }
                    }
                    doc->textArea->InsertText(result);
                } else {
                    // APPLY: prepend prefix to each line (multi-line or single)
                    if (selLines.size() > 1) {
                        std::string result;
                        int orderedNumber = 1;
                        for (size_t i = 0; i < selLines.size(); i++) {
                            if (i > 0) result += '\n';
                            if (prefix == "1. ") {
                                result += std::to_string(orderedNumber++) + ". " + selLines[i];
                            } else {
                                result += prefix + selLines[i];
                            }
                        }
                        doc->textArea->InsertText(result);
                    } else {
                        doc->textArea->InsertText(prefix + selectedText);
                    }
                }
            } else {
                // --- WRAP-STYLE MODE (suffix non-empty): bold, italic, code, etc. ---

                // Check for toggle-off: does selected text start with prefix and end with suffix?
                bool isAlreadyWrapped = false;
                if (selectedText.size() >= prefix.size() + suffix.size()) {
                    isAlreadyWrapped =
                            (selectedText.rfind(prefix, 0) == 0) &&
                            (selectedText.compare(selectedText.size() - suffix.size(),
                                                  suffix.size(), suffix) == 0);
                }

                // Also check context: is the text AROUND the selection wrapped?
                // (e.g. user selects "bold" inside "**bold**")
                bool contextWrapped = false;
                if (!isAlreadyWrapped) {
                    auto selStart = doc->textArea->GetSelectionStart();
                    auto selEnd = doc->textArea->GetSelectionEnd();
                    if (selStart.lineIndex > selEnd.lineIndex ||
                        (selStart.lineIndex == selEnd.lineIndex &&
                         selStart.columnIndex > selEnd.columnIndex)) {
                        std::swap(selStart, selEnd);
                    }
                    // Only check single-line context wrapping
                    if (selStart.lineIndex == selEnd.lineIndex) {
                        std::string lineContent = doc->textArea->GetLine(selStart.lineIndex);
                        int prefixLen = static_cast<int>(prefix.size());
                        int suffixLen = static_cast<int>(suffix.size());
                        int beforeStart = selStart.columnIndex - prefixLen;
                        int afterEnd = selEnd.columnIndex;
                        if (beforeStart >= 0 &&
                            afterEnd + suffixLen <= doc->textArea->GetLineVisibleLength(selStart.lineIndex)) {
                            std::string before = doc->textArea->GetLine(selStart.lineIndex);
                            // Extract surrounding markers using utf8_substr if available
                            // For simplicity, check byte-level on the raw line
                            std::string rawLine = doc->textArea->GetLine(selStart.lineIndex);
                            // We need to compare codepoint positions, so expand selection
                            // to include prefix before and suffix after
                            LineColumnIndex expandedStart = {selStart.lineIndex,
                                                             selStart.columnIndex - prefixLen};
                            LineColumnIndex expandedEnd = {selEnd.lineIndex,
                                                           selEnd.columnIndex + suffixLen};
                            doc->textArea->SetSelection(expandedStart, expandedEnd);
                            std::string expandedText = doc->textArea->GetSelectedText();
                            if (expandedText.rfind(prefix, 0) == 0 &&
                                expandedText.compare(expandedText.size() - suffix.size(),
                                                     suffix.size(), suffix) == 0) {
                                contextWrapped = true;
                                // Selection is now expanded — delete and insert stripped content
                                doc->textArea->DeleteSelection();
                                doc->textArea->InsertText(selectedText);
                                UpdateMarkdownToolbarState();
                                return;
                            } else {
                                // Restore original selection
                                doc->textArea->SetSelection(selStart, selEnd);
                            }
                        }
                    }
                }

                doc->textArea->DeleteSelection();
                if (isAlreadyWrapped) {
                    // TOGGLE OFF: strip prefix and suffix
                    std::string stripped = selectedText.substr(
                            prefix.size(),
                            selectedText.size() - prefix.size() - suffix.size());
                    doc->textArea->InsertText(stripped);
                } else {
                    // APPLY: wrap with prefix and suffix
                    doc->textArea->InsertText(prefix + selectedText + suffix);
                }
            }
        } else {
            // No selection: insert snippet with sample text
            doc->textArea->InsertText(prefix + sampleText + suffix);

            // For wrap-style snippets, select the sample text for easy replacement
            if (!suffix.empty()) {
                auto cursorPos = doc->textArea->GetCursorPosition();
                LineColumnIndex selStart = cursorPos;
                selStart.columnIndex -= static_cast<int>(suffix.size() + sampleText.size());
                LineColumnIndex selEnd = cursorPos;
                selEnd.columnIndex -= static_cast<int>(suffix.size());
                doc->textArea->SetSelection(selStart, selEnd);
            }
        }
        UpdateMarkdownToolbarState();
    }

    void UltraCanvasTextEditor::InsertMarkdownLinePrefix(
            const std::string& prefix, const std::string& sampleText) {
        auto doc = GetActiveDocument();
        if (!doc || !doc->textArea) return;

        if (doc->textArea->HasSelection()) {
            // Per-line prefix: each selected line becomes its own list item /
            // quote / heading. Selection bounds are adjusted inside the TextArea.
            doc->textArea->ApplyMarkdownLinePrefix(prefix);
        } else {
            // No selection: insert sample with the prefix and select the sample.
            auto cursorPos = doc->textArea->GetCursorPosition();
            doc->textArea->InsertText(prefix + sampleText);

            auto selStart = cursorPos;
            auto selEnd   = cursorPos;
            selStart.columnIndex += static_cast<int>(prefix.size());
            selEnd.columnIndex   += static_cast<int>(prefix.size() + sampleText.size());
            doc->textArea->SetSelection(selStart, selEnd);
            doc->textArea->SetCursorPosition(selStart);
        }
    }

// ===== MENU HANDLERS =====

    void UltraCanvasTextEditor::OnFileNew() {
        CreateNewDocument();
    }

    // The configured filters' names are English - "Word Processing" is
    // compared below - and a dialog shows them in the person's language.
    static std::string TranslatedFilterName(const std::string& name) {
        if (name == "All Files") return Tr("All Files");
        if (name == "Text Files") return Tr("Text Files");
        if (name == "Source Code") return Tr("Source Code");
        if (name == "Web Files") return Tr("Web Files");
        if (name == "Data / Config") return Tr("Data / Config");
        if (name == "Vector Graphics (Text)") return Tr("Vector Graphics (Text)");
        if (name == "PDF Documents") return Tr("PDF Documents");
        if (name == "Script Files") return Tr("Script Files");
        return name;
    }

    std::vector<FileFilter> UltraCanvasTextEditor::DialogFileFilters(bool forSave) const {
        std::vector<FileFilter> out;
        for (const FileFilter& filter : config.fileFilters) {
            if (filter.description != "Word Processing") {
                out.push_back(filter);
                out.back().description = TranslatedFilterName(filter.description);
                continue;
            }
            FileDialogOptions types;
            if (forSave) {
                UltraCanvasFileLoader::AddTextDocumentSaveTypes(types);     // ODT, DOCX - one each
                out.insert(out.end(), types.filters.begin(), types.filters.end());
            } else {
                UltraCanvasFileLoader::AddTextDocumentLoadTypes(types);     // "Documents": all it reads
                if (!types.filters.empty()) out.push_back(types.filters.front());
            }
        }
        return out;
    }

    void UltraCanvasTextEditor::OnFileOpen() {
        FileDialogOptions opts;
        opts.title = Tr("Open File(s)");
        opts.filters = DialogFileFilters(false);
        opts.initialDirectory = lastOpenedDirectory;
        opts.parentWindow = GetWindow();

        UltraCanvasFileLoader::OpenMultipleFilesDialog(
                opts,
                [this](DialogResult result, const std::vector<std::string>& filePaths) {
                    if (result == DialogResult::OK) {
                        for (const auto& filePath : filePaths) {
                            if (!filePath.empty()) {
                                OpenDocumentFromPath(filePath);
                            }
                        }
                    }
                }
        );
    }

    void UltraCanvasTextEditor::OnFileSave() {
        auto doc = GetActiveDocument();
        if (!doc) return;

        if (doc->filePath.empty()) {
            OnFileSaveAs();
        } else {
            // A file that cannot be written says why and offers the Save
            // dialog; it used to fail without a word, the tab still unsaved.
            SaveOrOfferSaveAs(activeDocumentIndex, [this](bool) { UpdateMenuStates(); });
        }
        UpdateMenuStates();
    }

    void UltraCanvasTextEditor::OnFileSaveAs() {
        auto doc = GetActiveDocument();
        if (!doc) return;

        std::string defaultName = doc->fileName;

        if (doc->isNewFile) {

            // Map language name → canonical first extension
            // Ordered by most common use; matches the extensions in fileFilters.
            static const std::vector<std::pair<std::string, std::string>> langToExt = {
                    { "Markdown",       "md"   },
                    { "C++",            "cpp"  },
                    { "C",              "c"    },
                    { "Python",         "py"   },
                    { "JavaScript",     "js"   },
                    { "TypeScript",     "ts"   },
                    { "Java",           "java" },
                    { "C#",             "cs"   },
                    { "Go",             "go"   },
                    { "Rust",           "rs"   },
                    { "Pascal",         "pas"  },
                    { "PHP",            "php"  },
                    { "Ruby",           "rb"   },
                    { "Swift",          "swift"},
                    { "Kotlin",         "kt"   },
                    { "HTML",           "html" },
                    { "CSS",            "css"  },
                    { "XML",            "xml"  },
                    { "SVG",            "svg"  },
                    { "POM",            "xml"  },
                    { "RSS/Atom",       "xml"  },
                    { "KML",            "kml"  },
                    { "JSON",           "json" },
                    { "JSONC",          "jsonc"},
                    { "GeoJSON",        "geojson" },
                    { "WebManifest",    "webmanifest" },
                    { "YAML",           "yaml" },
                    { "Shell",          "sh"   },
                    { "Bash",           "sh"   },
                    { "SQL",            "sql"  },
                    { "Lua",            "lua"  },
                    { "x86 Assembly",   "asm"  },
                    { "ARM Assembly",   "asm"  },
                    { "68000 Assembly", "asm"  },
                    { "Z80 Assembly",   "asm"  },
                    { "Plain Text",     "txt"  },
            };

            std::string ext = "txt"; // fallback
            for (const auto& [lang, langExt] : langToExt) {
                if (doc->language == lang) {
                    ext = langExt;
                    break;
                }
            }

            // Prefer a fresh suggestion derived from the current first line;
            // fall back to whatever the tab is currently showing; finally to
            // the literal "untitled" when nothing useful exists yet.
            std::string stem;
            if (doc->textArea && doc->textArea->GetLineCount() > 0) {
                stem = SuggestFileNameFromFirstLine(doc->textArea->GetLine(0));
            }
            if (stem.empty()) {
                // doc->fileName is still "UntitledN" when the user hasn't
                // typed anything worth suggesting; strip the number so we
                // don't end up with "Untitled3.cpp". The name is in the
                // person's language; English keeps its lower-case stem.
                const std::string untitled = Tr("Untitled");
                if (doc->fileName.rfind(untitled, 0) == 0) {
                    stem = untitled == "Untitled" ? std::string("untitled") : untitled;
                } else {
                    stem = doc->fileName;
                }
            }

            defaultName = stem + "." + ext;
        }

        FileDialogOptions opts;
        opts.title = Tr("Save File As");
        opts.filters = DialogFileFilters(true);
        opts.initialDirectory = lastOpenedDirectory;
        opts.defaultFileName = defaultName;
        opts.parentWindow = GetWindow();

        UltraCanvasFileLoader::SaveFileDialog(
                opts,
                [this, doc](DialogResult result, const std::string& filePath) {
                    if (result == DialogResult::OK && !filePath.empty()) {
                        if (!SaveDocumentAs(activeDocumentIndex, filePath)) {
                            OfferSaveAsAfterFailure(documents[activeDocumentIndex], filePath,
                                                    [this](bool) { UpdateMenuStates(); });
                        }
                    }
                }
        );
    }

    void UltraCanvasTextEditor::OnFileSaveAll() {
        for (size_t i = 0; i < documents.size(); i++) {
            if (documents[i]->isModified) {
                if (!documents[i]->filePath.empty()) {
                    SaveDocument(static_cast<int>(i));
                }
            }
        }
    }

    // A word-processing tab as a PDF of its pages (what Print sends to the
    // printer). Other tabs have no page layout to export.
    void UltraCanvasTextEditor::OnFileExportPdf() {
        auto doc = GetActiveDocument();
        if (!doc) return;
        if (!doc->IsRichDocument() || !doc->richEdit) {
            UltraCanvasDialogManager::ShowError(
                Tr("Export as PDF works on word-processing documents (.docx, .odt, .doc, .md opened as a document)."),
                Tr("Export as PDF"), nullptr, GetWindow());
            return;
        }
        std::string stem = doc->fileName.empty() ? Tr("Untitled") : doc->fileName;
        const size_t dot = stem.find_last_of('.');
        if (dot != std::string::npos && dot > 0) stem = stem.substr(0, dot);

        FileDialogOptions opts;
        opts.title = Tr("Export as PDF");
        opts.filters = {FileFilter(Tr("PDF document"), std::vector<std::string>{"pdf"})};
        opts.initialDirectory = lastOpenedDirectory;
        opts.defaultFileName = stem + ".pdf";
        opts.parentWindow = GetWindow();
        const int documentId = doc->documentId;
        UltraCanvasFileLoader::SaveFileDialog(
                opts,
                [this, documentId](DialogResult result, const std::string& filePath) {
                    if (result != DialogResult::OK || filePath.empty()) return;
                    const int index = FindDocumentIndexById(documentId);
                    if (index < 0 || !documents[static_cast<size_t>(index)]->richEdit) return;
                    std::string error;
                    if (!documents[static_cast<size_t>(index)]->richEdit->ExportToPdf(filePath, error)) {
                        UltraCanvasDialogManager::ShowError(error, Tr("Export as PDF"), nullptr, GetWindow());
                    }
                });
    }

    void UltraCanvasTextEditor::OnFilePrint() {
        auto doc = GetActiveDocument();
        if (!doc) return;

        std::string docName = doc->fileName.empty() ? Tr("Untitled") : doc->fileName;
        // A word-processing tab prints as what it looks like: its pages as a
        // PDF, fonts, pictures, tables, headers and page numbers included.
        // (Its text area is detached and empty, which is why reading that
        // once printed a blank page.) The same pages go along to be drawn by
        // a printer that cannot take a PDF - Windows, GutenPrint, an IPP
        // printer without PDF - which otherwise refused the job.
        if (doc->IsRichDocument() && doc->richEdit) {
            std::vector<uint8_t> pdf;
            std::string error;
            if (!doc->richEdit->ExportToPdf(pdf, error)) {
                UltraCanvasDialogManager::ShowError(error, Tr("Print Failed"), nullptr, GetWindow());
                return;
            }
            const IODeviceResult printed =
                PrintDocumentWithDialog(docName, pdf, "application/pdf", GetWindow(),
                                        CreateRichDocumentPrintPages(*doc->richEdit));
            if (!printed.success && printed.code != IODeviceResultCode::Cancelled) {
                UltraCanvasDialogManager::ShowError(printed.message, Tr("Print Failed"), nullptr, GetWindow());
            }
            return;
        }
        std::string content = doc->textArea ? doc->textArea->GetText() : "";

        // Retrieve the native window handle for modal parenting
        UltraCanvasNativeDialogs::ShowPrintDialog(docName, content, GetWindow());
    }

    void UltraCanvasTextEditor::OnFileClose() {
        CloseDocument(activeDocumentIndex);
    }

    void UltraCanvasTextEditor::OnFileCloseAll() {
        ConfirmCloseWithUnsavedChanges([this](bool shouldContinue) {
            if (shouldContinue) {
                // Prevent onTabClose callback from intercepting RemoveTab
                isDocumentClosing = true;

                // Close all tabs
                while (!documents.empty()) {
                    // Remove autosave backups
                    if (!documents[0]->autosaveBackupPath.empty()) {
                        autosaveManager.DeleteBackup(documents[0]->autosaveBackupPath);
                    }
                    documents.erase(documents.begin());
                    tabContainer->RemoveTab(0);

                    if (onTabClosed) {
                        onTabClosed(0);
                    }
                }

                activeDocumentIndex = -1;
                isDocumentClosing = false;

                if (canCloseEmptyWindow && canCloseEmptyWindow()) {
                    PerformClose();
                    return;
                }
                CreateNewDocument();
                UpdateStatusBar();
            }
        });
    }

    void UltraCanvasTextEditor::OnFileQuit() {
        Close();
    }

    void UltraCanvasTextEditor::OnEditUndo() {
        if (auto* rich = GetActiveRichEdit()) {
            rich->Undo();
            UpdateMenuStates();
            return;
        }
        auto doc = GetActiveDocument();
        if (doc && doc->textArea) {
            doc->textArea->Undo();
        }
        UpdateMenuStates();
    }

    void UltraCanvasTextEditor::OnEditRedo() {
        if (auto* rich = GetActiveRichEdit()) {
            rich->Redo();
            UpdateMenuStates();
            return;
        }
        auto doc = GetActiveDocument();
        if (doc && doc->textArea) {
            doc->textArea->Redo();
        }
        UpdateMenuStates();
    }

    void UltraCanvasTextEditor::OnEditCut() {
        if (auto* rich = GetActiveRichEdit()) {
            rich->Cut();
            UpdateMenuStates();
            return;
        }
        auto doc = GetActiveDocument();
        if (doc && doc->textArea) {
            doc->textArea->CutSelection();
        }
         UpdateMenuStates();
    }

    void UltraCanvasTextEditor::OnEditCopy() {
        if (auto* rich = GetActiveRichEdit()) {
            rich->Copy();
            return;
        }
        auto doc = GetActiveDocument();
        if (doc && doc->textArea) {
            doc->textArea->CopySelection();
        }
    }

    void UltraCanvasTextEditor::OnEditPaste() {
        if (auto* rich = GetActiveRichEdit()) {
            rich->Paste();
            UpdateMenuStates();
            return;
        }
        PasteIntoDocument(activeDocumentIndex);
        UpdateMenuStates();
    }

    void UltraCanvasTextEditor::PasteIntoDocument(int docIndex) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) return;
        auto doc = documents[docIndex];
        if (!doc->textArea) return;

        // Only a tab that has never held anything: no file to name the
        // language, nobody chose one, and nothing typed that would say it.
        const bool guessLanguage = doc->kind == DocumentKind::Text && doc->isNewFile &&
                                   doc->filePath.empty() && !doc->languageChosen &&
                                   !doc->textArea->IsHexMode() && !doc->textArea->IsReadOnly() &&
                                   doc->textArea->GetText().empty();
        doc->textArea->PasteClipboard();
        if (!guessLanguage) return;

        const std::string lang = DetectLanguageFromContent(doc->textArea->GetText());
        if (lang.empty() || lang == doc->language) return;
        ApplyDocumentLanguage(docIndex, lang);
        if (docIndex == activeDocumentIndex) UpdateLanguageDropdown();
    }

    void UltraCanvasTextEditor::OnEditSelectAll() {
        if (auto* rich = GetActiveRichEdit()) {
            rich->SelectAll();
            return;
        }
        auto doc = GetActiveDocument();
        if (doc && doc->textArea) {
            doc->textArea->SelectAll();
        }
    }

    void UltraCanvasTextEditor::OnEditSearch() {
        auto doc = GetActiveDocument();
        if (!doc || !doc->textArea) return;
        ShowSearchBar(SearchBarMode::Find);
    }

    void UltraCanvasTextEditor::OnEditReplace() {
        auto doc = GetActiveDocument();
        if (!doc || !doc->textArea) return;
        ShowSearchBar(SearchBarMode::Replace);
    }

    void UltraCanvasTextEditor::OnEditGoToLine() {
        auto doc = GetActiveDocument();
        // A rich document has blocks, not lines, to go to.
        if (!doc || !doc->textArea || doc->IsRichDocument()) return;

        // Create go to line dialog
        goToLineDialog = CreateGoToLineDialog();

        int currentLine = doc->textArea->GetCurrentLine();
        int totalLines = doc->textArea->GetLineCount();

        goToLineDialog->Initialize(currentLine + 1, totalLines); // +1 for 1-based line numbers

        // Wire up callback
        goToLineDialog->onGoToLine = [this](int lineNumber) {
            auto doc = GetActiveDocument();
            if (doc && doc->textArea) {
                doc->textArea->GoToLine(lineNumber - 1); // -1 for 0-based index
                // A caret moved from code reports to no one: the status bar's
                // Line / Col are brought up to date here.
                UpdateStatusBar();
            }
        };

        goToLineDialog->onCancel = [this]() {
            goToLineDialog.reset();
        };

        // Show dialog
        goToLineDialog->ShowModal();
    }

    void UltraCanvasTextEditor::OnViewIncreaseFontSize() {
        IncreaseFontZoom();
    }

    void UltraCanvasTextEditor::OnViewDecreaseFontSize() {
        DecreaseFontZoom();
    }

    void UltraCanvasTextEditor::OnViewResetFontSize() {
        ResetFontZoom();
    }

    void UltraCanvasTextEditor::OnViewToggleTheme() {
        ToggleTheme();
    }

    void UltraCanvasTextEditor::OnViewToggleLineNumbers(bool checked) {
        config.showLineNumbers = checked;
        // Apply to all open document TextAreas
        for (auto& doc : documents) {
            if (doc->textArea) {
                doc->textArea->SetShowLineNumbers(config.showLineNumbers);
            }
        }
        UpdateViewMenuChecks();
        SaveConfig();
    }

    void UltraCanvasTextEditor::OnViewToggleWordWrap(bool checked) {
        config.wordWrap = checked;
        // Apply to all open document TextAreas
        for (auto& doc : documents) {
            if (doc->textArea) {
                doc->textArea->SetWordWrap(config.wordWrap);
            }
        }
        UpdateViewMenuChecks();
        SaveConfig();
    }

    void UltraCanvasTextEditor::OnViewToggleHiddenCharacters(bool checked) {
        config.showHiddenCharacters = checked;
        for (auto& doc : documents) {
            if (doc->textArea) {
                doc->textArea->SetShowHiddenCharacters(config.showHiddenCharacters);
            }
        }
        UpdateViewMenuChecks();
        SaveConfig();
    }

    void UltraCanvasTextEditor::UpdateViewMenuChecks() {
        if (!menuBar) return;
        // View menu is at index 2 (File=0, Edit=1, View=2)
        auto* viewItem = menuBar->GetItem(2);
        if (!viewItem) return;
        for (auto& sub : viewItem->subItems) {
            if (sub.label == Tr("Line Numbers")) {
                sub.checked = config.showLineNumbers;
            } else if (sub.label == Tr("Word Wrap")) {
                sub.checked = config.wordWrap;
            } else if (sub.label == Tr("Hidden Characters")) {
                sub.checked = config.showHiddenCharacters;
            } else if (sub.label == Tr("Navigator (documents)")) {
                sub.checked = config.documentNavigator;
            }
        }
    }

    void UltraCanvasTextEditor::OnViewToggleNavigator(bool checked) {
        config.documentNavigator = checked;
        for (auto& doc : documents) ApplyNavigator(*doc);
        UpdateViewMenuChecks();
        SaveConfig();
    }

    void UltraCanvasTextEditor::ApplyNavigator(DocumentTab& doc) {
        if (!doc.editorArea) return;
        const bool show = config.documentNavigator && doc.IsRichDocument() && doc.richEdit;
        if (!show) {
            if (doc.navigator) {
                doc.editorArea->RemoveChild(doc.navigator);
                doc.navigator.reset();
            }
            return;
        }
        if (!doc.navigator) {
            doc.navigator = std::make_shared<UltraCanvasDocumentNavigator>(
                "Navigator_" + std::to_string(doc.documentId), 0, 0, 240, doc.richEdit->GetHeight());
            doc.navigator->SetElementSize(CSSLayout::Dimension::Px(240), CSSLayout::Dimension::Auto());
            doc.navigator->layoutItem.SetFlexShrink(0).SetFlexOrder(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            doc.editorArea->AddChild(doc.navigator);
        }
        // A reloaded tab has a new editor; the navigator follows it.
        if (doc.navigator->GetEdit() != doc.richEdit) doc.navigator->SetEdit(doc.richEdit);
    }

    void UltraCanvasTextEditor::OnViewTogglePageLayout(bool checked) {
        config.documentPageLayout = checked;
        for (auto& doc : documents) {
            if (doc->richEdit) doc->richEdit->SetPageView(checked);
        }
        SaveConfig();
    }

    void UltraCanvasTextEditor::OnViewToggleToolbar(bool checked) {
        config.showToolbar = checked;
        toolbarHeight = checked ? 40 : 0;
        if (toolbarContainer) {
            toolbarContainer->SetVisible(checked);
        }
        //InvalidateLayout();
        UpdateToolbarsSubmenu();
        UpdateChildLayout();
        SaveConfig();
    }

    void UltraCanvasTextEditor::OnViewToggleMarkdownToolbar(bool checked) {
        config.showMarkdownToolbar = checked;
        UpdateMarkdownToolbarVisibility();
        UpdateToolbarsSubmenu();
        SaveConfig();
    }

    void UltraCanvasTextEditor::UpdateToolbarsSubmenu() {
        if (!menuBar) return;
        // View menu is at index 2 (File=0, Edit=1, View=2)
        auto* viewItem = menuBar->GetItem(2);
        if (!viewItem) return;
        // "Toolbars" submenu is the last item in View's subItems
        auto& viewSubs = viewItem->subItems;
        for (auto& sub : viewSubs) {
            if (sub.type == MenuItemType::Submenu && sub.label == Tr("Toolbars")) {
                for (auto& tbItem : sub.subItems) {
                    if (tbItem.label == Tr("Main Toolbar")) {
                        tbItem.checked = config.showToolbar;
                    } else if (tbItem.label == Tr("Markdown Toolbar")) {
                        tbItem.checked = config.showMarkdownToolbar;
                    }
                }
                break;
            }
        }
    }

    void UltraCanvasTextEditor::OnInfoAbout() {
        if (aboutDialog) return;

        DialogConfig config;
        config.title = Tr("About UltraTexter");
        config.dialogType = DialogType::Custom;
        config.buttons = DialogButtons::NoButtons;
        config.width = 430;
        config.height = 476;


        aboutDialog = UltraCanvasDialogManager::CreateDialog(config);

        // Replace default layout with custom vertical layout
        aboutDialog->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        aboutDialog->layout.SetFlexGap(4);
        aboutDialog->SetPadding(20);

        // Logo image
        auto logo = std::make_shared<UltraCanvasImageElement>("AboutLogo", 74, 74);
        logo->LoadFromFile(NormalizePath(GetResourcesDir() + "media/docs/Logo_Texter.png"));
        logo->SetFitMode(ImageFitMode::Contain);
        logo->SetMargin(0, 0, 8, 0);
        aboutDialog->AddChild(logo);
        logo->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);

        // Title
        auto titleLabel = std::make_shared<UltraCanvasLabel>("AboutTitle", 300, 25, "UltraTexter");
        titleLabel->SetFontSize(20);
        titleLabel->SetFontWeight(FontWeight::Bold);
        titleLabel->SetAlignment(TextAlignment::Center);
        titleLabel->SetMargin(0, 0, 4, 0);
        aboutDialog->AddChild(titleLabel);
        titleLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        // Version
        auto versionLabel = std::make_shared<UltraCanvasLabel>("AboutVersion", 300, 40, TrF("Version {0}\nUltraCanvas version {1}", version, versionString));
        versionLabel->SetFontSize(11);
        versionLabel->SetTextColor(Color(100, 100, 100));
        versionLabel->SetAlignment(TextAlignment::Center);
        versionLabel->SetMargin(0, 0, 10, 0);
        aboutDialog->AddChild(versionLabel);
        versionLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        // Description
        auto descLabel = std::make_shared<UltraCanvasLabel>("AboutDesc", 350, 120,
                Tr("A full-featured text editor built with UltraCanvas\nFramework\n\n"
                "Features:\n"
                "\u2022 Multi-file editing with tabs\n"
                "\u2022 Syntax highlighting\n"
                "\u2022 Autosave and crash recovery\n"
                "\u2022 Dark/Light themes\n"
                "\u2022 Full Markdown text editing"));
        descLabel->SetFontSize(11);
        descLabel->SetTextColor(Color(60, 60, 60));
        descLabel->SetAlignment(TextAlignment::Left);
        descLabel->SetWrap(TextWrap::WrapWord);
        descLabel->SetMargin(0, 20, 0, 20);
        // As tall as its text at the dialog's width, in a box that takes the
        // dialog's spare height and scrolls (vertically) what does not fit:
        // a translation runs longer than the English ("Automatisches
        // Speichern und Wiederherstellung nach Absturz" wraps), and a fixed
        // height cut off the list's end.
        descLabel->size.height = CSSLayout::Dimension::Auto();
        auto descBox = std::make_shared<UltraCanvasContainer>("AboutDescBox", 0, 0, 350, 120);
        {
            ContainerStyle cs = ContainerStyle::FromTheme();   // the theme's scrollbars
            cs.autoShowScrollbars = true;
            cs.autoShowHorizontalScrollbar = false;
            descBox->SetContainerStyle(cs);
        }
        descBox->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        descBox->AddChild(descLabel);
        descLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch).SetFlexShrink(0);
        aboutDialog->AddChild(descBox);
        descBox->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch)
                           .SetFlexGrow(1).SetFlexShrink(1);
        descBox->size.height = CSSLayout::Dimension::Px(60);   // basis; it grows
        descBox->SetMargin(0, 0, 8, 0);

        aboutDialog->AddSpacer(10);

        // Copyright
        auto copyrightLabel = std::make_shared<UltraCanvasLabel>("AboutCopyright", 350, 20,
                "2026 UltraCanvas GUI API of ULTRA OS");
        copyrightLabel->SetFontSize(10);
        copyrightLabel->SetTextColor(Color(120, 120, 120));
        copyrightLabel->SetAlignment(TextAlignment::Center);
        aboutDialog->AddChild(copyrightLabel); copyrightLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch).SetAlignSelf(CSSLayout::AlignSelf::Center);

        // Clickable URL label
        auto urlLabel = std::make_shared<UltraCanvasLabel>("AboutURL", "");
        urlLabel->SetText("<span color=\"blue\">www.ultraos.eu</span>");
        urlLabel->SetTextIsMarkup(true);
        urlLabel->SetFontSize(11);
        urlLabel->SetAlignment(TextAlignment::Center);
        urlLabel->SetMouseCursor(UCMouseCursor::Hand);
        urlLabel->onClick = []() {
            OpenURL("https://www.ultraos.eu/");
        };
        urlLabel->SetMargin(0, 0, 10, 20);
        aboutDialog->AddChild(urlLabel);
        urlLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch).SetAlignSelf(CSSLayout::AlignSelf::Center);

        // OK button
        auto okButton = std::make_shared<UltraCanvasButton>("AboutOK",  80, 28);
        okButton->SetText(Tr("OK"));
        okButton->onClick = [this]() {
            aboutDialog->CloseDialog(DialogResult::OK);
        };
        aboutDialog->AddChild(okButton);
        okButton->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);

        aboutDialog->onResult = [this](DialogResult) {
            aboutDialog.reset();
        };

        UltraCanvasDialogManager::ShowDialog(aboutDialog, nullptr);
    }


// ===== UI UPDATES =====

    void UltraCanvasTextEditor::UpdateStatusBar() {
        if (!statusLabel) return;

        auto doc = GetActiveDocument();
        if (doc && doc->IsRichDocument() && doc->richEdit) {
            // A rich document has no lines and columns: the caret lives at a
            // byte offset inside a block, so that is what gets reported.
            const RichDocPosition caret = doc->richEdit->GetEditor().GetCaret();
            std::stringstream richStatus;
            richStatus << TrF("Block: {0} of {1}, Offset: {2}", caret.blockIndex + 1,
                              doc->richEdit->GetEditor().GetBlockCount(), caret.byteOffset);
            if (doc->isModified) {
                richStatus << " | " << Tr("Modified");
            }
            statusLabel->SetText(richStatus.str());
            return;
        }
        if (!doc || !doc->textArea) {
            statusLabel->SetText(Tr("Ready"));
            return;
        }
        // const auto& text = doc->textArea->GetText();
        // int graphemesCount = Grapheme::CountGraphemes(text);
        // int wordCount = Grapheme::CountWords(text);

        // Build status text
        std::stringstream status;

        if (doc->textArea->IsHexMode()) {
            int byteOffset = doc->textArea->GetHexCursorByteOffset();
            std::ostringstream hexOffset;
            hexOffset << std::hex << std::uppercase << std::setfill('0') << std::setw(8) << byteOffset;
            status << TrF("Offset: 0x{0} ({1})", hexOffset.str(), byteOffset)
                   << " | " << TrN("Size: {n} byte", "Size: {n} bytes",
                                   static_cast<long long>(doc->textArea->GetRawBytes().size()))
                   << " | HEX";
        } else {
            // Get cursor position
            int line = doc->textArea->GetCurrentLine();
            int col = doc->textArea->GetCurrentColumn();
            status << TrF("Line: {0}, Col: {1}", line + 1, col + 1);
        }

        // Add modified indicator
        if (doc->isModified) {
            status << " | " << Tr("Modified");
        }

        statusLabel->SetText(status.str());
    }

    void UltraCanvasTextEditor::UpdateZoomDropdownSelection() {
        if (!zoomDropdown) return;

        int fontZoomPercentIdx = 4;
        for(size_t i = 0; i < config.fontZoomPercents.size(); i++) {
            if (config.fontZoomPercents[i] == config.fontZoomPercent) {
                fontZoomPercentIdx = static_cast<int>(i);
            }
        }
        // The two fitting entries follow the percentages.
        if (config.pageZoomFit == "width") fontZoomPercentIdx = static_cast<int>(config.fontZoomPercents.size());
        if (config.pageZoomFit == "page") fontZoomPercentIdx = static_cast<int>(config.fontZoomPercents.size()) + 1;

        zoomDropdown->SetSelectedIndex(fontZoomPercentIdx, false);
    }

    void UltraCanvasTextEditor::UpdateLanguageDropdown() {
        // Every change of tab or of a tab's mode passes here, and the mode
        // (hex, PDF) decides whether the document is spell checked at all.
        UpdateSpellLanguageIndicator();
        if (!languageDropdown) return;

        auto doc = GetActiveDocument();
        if (!doc) return;

        // If in hex mode, select "Hex/Binary"
        std::string langToMatch = doc->language;
        if (doc->textArea && doc->textArea->IsHexMode()) {
            langToMatch = "Hex/Binary";
        }

        const auto& items = languageDropdown->GetItems();
        for (int i = 0; i < static_cast<int>(items.size()); i++) {
            if (items[i].value == langToMatch) {
                languageDropdown->SetSelectedIndex(i, false);
                return;
            }
        }
        // Fallback to "Plain Text" (index 0)
        languageDropdown->SetSelectedIndex(0, false);
    }

 void UltraCanvasTextEditor::OnLanguageChanged(int /*index*/, const DropdownItem& item) {
        auto doc = GetActiveDocument();
        if (!doc || !doc->textArea) return;

        // A language picked by hand is never second-guessed by a paste.
        doc->languageChosen = true;
        if (item.value == doc->language) return;
        ApplyDocumentLanguage(activeDocumentIndex, item.value);
    }

    void UltraCanvasTextEditor::ApplyDocumentLanguage(int docIndex, const std::string& lang) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) return;
        auto doc = documents[docIndex];
        if (!doc->textArea) return;

        if (lang == "Hex/Binary") {
            doc->textArea->SetEditingMode(TextAreaEditingMode::Hex);
        } else if (lang == "Markdown") {
            doc->textArea->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        } else if (lang == "Plain Text") {
            doc->textArea->SetEditingMode(TextAreaEditingMode::PlainText);
            doc->textArea->SetHighlightSyntax(false);
        } else {
            doc->textArea->SetEditingMode(TextAreaEditingMode::PlainText);
            doc->textArea->SetHighlightSyntax(true);
            doc->textArea->SetProgrammingLanguage(lang);
        }
        doc->language = lang;
        // Hex has no words, and only Markdown gets the markup skip hook, so the
        // spell wiring has to follow the new language.
        ApplySpellCheckToDocument(docIndex);
        UpdateStatusBar();
        UpdateMarkdownToolbarVisibility();
    }

    void UltraCanvasTextEditor::UpdateEncodingDropdown() {
        if (!encodingDropdown) return;

        auto doc = GetActiveDocument();
        if (!doc) return;

        int idx = FindEncodingIndex(doc->encoding);
        if (idx >= 0) {
            encodingDropdown->SetSelectedIndex(idx, false);
        }
    }

    void UltraCanvasTextEditor::OnEncodingChanged(int /*index*/, const DropdownItem& item) {
        auto doc = GetActiveDocument();
        if (!doc) return;

        std::string newEncoding = item.value;
        if (newEncoding == doc->encoding) return;

        // Case 1: Document has unmodified raw bytes — re-interpret
        if (!doc->originalRawBytes.empty()) {
            std::string utf8Text;

            // Strip BOM if present
            size_t bomLength = 0;
            DetectBOM(doc->originalRawBytes, bomLength);

            std::vector<uint8_t> contentBytes;
            if (bomLength > 0 && bomLength < doc->originalRawBytes.size()) {
                contentBytes.assign(doc->originalRawBytes.begin() + bomLength,
                                    doc->originalRawBytes.end());
            } else {
                contentBytes = doc->originalRawBytes;
            }

            if (ConvertToUtf8(contentBytes, newEncoding, utf8Text)) {
                doc->encoding = newEncoding;
                doc->textArea->SetText(utf8Text, false);
                doc->isModified = false;
                // Re-interpreted content is unmodified; reset the clean baseline.
                CaptureSavedContentBaseline(doc);
                UpdateTabBadge(activeDocumentIndex);
            } else {
                // Conversion failed: revert dropdown selection
                debugOutput << "Failed to re-interpret file as " << newEncoding << std::endl;
                UpdateEncodingDropdown();
                return;
            }
        }
        // Case 2: Document has been modified or raw bytes not available
        //         Just change the save encoding (no re-interpretation)
        else {
            doc->encoding = newEncoding;
            SetDocumentModified(activeDocumentIndex, true);
        }

        UpdateStatusBar();
    }

    void UltraCanvasTextEditor::UpdateEOLDropdown() {
        if (!eolDropdown) return;

        auto doc = GetActiveDocument();
        if (!doc) return;

        eolDropdown->SetSelectedIndex(static_cast<int>(doc->eolType), false);
    }

    void UltraCanvasTextEditor::OnEOLChanged(int index, const DropdownItem& item) {
        auto doc = GetActiveDocument();
        if (!doc || !doc->textArea) return;

        LineEndingType newType;
        if (item.value == "CRLF") newType = LineEndingType::CRLF;
        else if (item.value == "CR") newType = LineEndingType::CR;
        else newType = LineEndingType::LF;

        if (newType == doc->eolType) return;

        doc->eolType = newType;
        doc->textArea->SetLineEnding(newType);
        SetDocumentModified(activeDocumentIndex, true);
        UpdateStatusBar();
    }

    void UltraCanvasTextEditor::UpdateMenuStates() {
        if (!toolbar) return;
 
        // ── Save: disabled when document has no unsaved changes ──
        //bool canSave = HasUnsavedChanges();
        auto activeDoc = GetActiveDocument();
        bool canSave = (activeDoc && activeDoc->isNewFile) || HasUnsavedChanges();
        if (auto w = toolbar->GetWidget("save")) {
            w->SetDisabled(!canSave);
            if (auto saveBtn = std::dynamic_pointer_cast<UltraCanvasButton>(w)) {
                ButtonStyle s = saveBtn->GetStyle();
                if (HasUnsavedChanges()) {
                    // Unsaved indicator: red shading on the button background,
                    // strong red at the bottom fading quickly to a faint (~10%)
                    // red toward the top.
                    s.backgroundGradient = {
                        GradientStop(0.0, Color(210, 40, 40,  20)),  // top: ~8% red
                        GradientStop(0.55, Color(208, 36, 36, 70)),  // fades in slowly
                        GradientStop(1.0, Color(205, 30, 30, 235)),  // bottom: strong red
                    };
                } else {
                    s.backgroundGradient.clear();
                }
                saveBtn->SetStyle(s);
            }
        }

        // ── Undo / Redo ──
        bool canUndo = CanUndo();
        bool canRedo = CanRedo();
        if (auto w = toolbar->GetWidget("undo")) {
            w->SetDisabled(!canUndo);
        }
        if (auto w = toolbar->GetWidget("redo")) {
            w->SetDisabled(!canRedo);
        }

        // ── Paste: disabled when clipboard has no text ──
        std::string clipboardText;
        bool canPaste = GetClipboardText(clipboardText) && !clipboardText.empty();
        if (auto w = toolbar->GetWidget("paste")) {
            w->SetDisabled(!canPaste);
        }
    }

    void UltraCanvasTextEditor::UpdateTitle() {
        std::string title = config.title;
        std::string filePath = GetActiveFilePath();
        if (!filePath.empty()) {
            title += " - " + filePath;
        }
        if (HasUnsavedChanges()) {
            title += " *";
        }
        SetWindowTitle(title);
    }

// ===== THEME MANAGEMENT =====

    void UltraCanvasTextEditor::ApplyHeadingButtonStyles(bool dark) {
        if (!headingSubToolbar) return;
        struct { const char* id; float fontSize; FontWeight weight; } headingStyles[] = {
            {"md-h1", 16.0f, FontWeight::Bold},
            {"md-h2", 14.0f, FontWeight::Bold},
            {"md-h3", 12.0f, FontWeight::Normal},
            {"md-h4", 11.0f, FontWeight::Normal},
            {"md-h5", 10.0f, FontWeight::Normal},
        };
        Color textColor     = dark ? Color(220, 220, 220, 255) : Color( 40,  40,  40, 255);
        Color disabledColor = dark ? Color(110, 110, 110, 255) : Color(150, 150, 150, 255);
        for (auto& s : headingStyles) {
            auto btn = std::dynamic_pointer_cast<UltraCanvasButton>(headingSubToolbar->GetWidget(s.id));
            if (!btn) continue;
            btn->SetFont("", s.fontSize, s.weight);
            btn->SetTextColors(textColor, textColor, textColor, disabledColor);
            btn->SetAcceptsFocus(false);
        }
    }

    void UltraCanvasTextEditor::ApplyDocumentLook(UltraCanvasTextArea& textArea) {
        // A text area follows the theme by itself (under a theme policy), so
        // a light page under a dark look would turn dark again at the next
        // theme change; it stops following while it shows the user's choice,
        // and goes back to the default once it shows the theme's look again.
        const bool ownBackground = isDarkTheme && config.darkDocumentBackground != "dark";
        const bool follow = !ownBackground && UltraCanvasUIElement::FollowThemeByDefault();
        if (textArea.GetFollowTheme() != follow) textArea.SetFollowTheme(follow);

        if (!isDarkTheme || config.darkDocumentBackground == "white") {
            textArea.ApplyLightTheme();
            return;
        }
        if (config.darkDocumentBackground == "lightgray") {
            // The light look on a grey page: dark text, less glare than white.
            textArea.ApplyLightTheme();
            textArea.SetBackgroundColor(Color(224, 224, 224, 255));
            TextAreaStyle& style = textArea.GetStyle();
            style.currentLineColor = Color(210, 210, 210, 255);
            style.lineNumbersBackgroundColor = Color(212, 212, 212, 255);
            style.scrollbarTrackColor = Color(212, 212, 212, 255);
            textArea.RequestRedraw();
            return;
        }
        textArea.ApplyDarkTheme();
    }

    std::vector<MenuItemData> UltraCanvasTextEditor::BuildDarkDocumentBackgroundMenuItems() {
        const int group = 7301;   // this submenu's radio group
        const std::string& current = config.darkDocumentBackground;
        return {
            MenuItemData::Radio(Tr("Dark"), group, current == "dark",
                                [this]() { SetDarkDocumentBackground("dark"); }),
            MenuItemData::Radio(Tr("Light Grey"), group, current == "lightgray",
                                [this]() { SetDarkDocumentBackground("lightgray"); }),
            MenuItemData::Radio(Tr("White"), group, current == "white",
                                [this]() { SetDarkDocumentBackground("white"); }),
        };
    }

    std::vector<MenuItemData> UltraCanvasTextEditor::BuildTabListOrderMenuItems() {
        const int group = 7302;   // this submenu's radio group
        const std::string& current = config.tabListOrder;
        return {
            MenuItemData::Radio(Tr("Most Recently Used First"), group, current == "recent",
                                [this]() { SetTabListOrder("recent"); }),
            MenuItemData::Radio(Tr("As in the Tab Bar"), group, current == "tabs",
                                [this]() { SetTabListOrder("tabs"); }),
            MenuItemData::Radio(Tr("Alphabetical"), group, current == "alphabetical",
                                [this]() { SetTabListOrder("alphabetical"); }),
        };
    }

    void UltraCanvasTextEditor::SetTabListOrder(const std::string& order) {
        if (order != "recent" && order != "tabs" && order != "alphabetical") return;
        if (config.tabListOrder == order) return;
        config.tabListOrder = order;
        SaveConfig();
        ApplyTabListOrder();
        if (onSharedSettingsChanged) onSharedSettingsChanged();
    }

    void UltraCanvasTextEditor::ApplySharedSettings(const TextEditorConfig& from) {
        if (config.tabListOrder != from.tabListOrder) {
            config.tabListOrder = from.tabListOrder;
            ApplyTabListOrder();
        }
        if (config.darkDocumentBackground != from.darkDocumentBackground) {
            config.darkDocumentBackground = from.darkDocumentBackground;
            for (size_t i = 0; i < documents.size(); i++) {
                ApplyThemeToDocument(static_cast<int>(i));
            }
            RequestRedraw();
        }
    }

    void UltraCanvasTextEditor::ApplyTabListOrder() {
        if (!tabContainer) return;
        OverflowListOrder order = OverflowListOrder::RecentFirst;
        if (config.tabListOrder == "tabs") order = OverflowListOrder::TabOrder;
        else if (config.tabListOrder == "alphabetical") order = OverflowListOrder::Alphabetical;
        tabContainer->SetOverflowListOrder(order);
    }

    void UltraCanvasTextEditor::SetDarkDocumentBackground(const std::string& background) {
        if (background != "dark" && background != "lightgray" && background != "white") return;
        if (config.darkDocumentBackground == background) return;
        config.darkDocumentBackground = background;
        SaveConfig();
        // Under a light look the setting waits for the next dark one.
        for (size_t i = 0; i < documents.size(); i++) {
            ApplyThemeToDocument(static_cast<int>(i));
        }
        RequestRedraw();
        if (onSharedSettingsChanged) onSharedSettingsChanged();
    }

    void UltraCanvasTextEditor::ApplyThemeToDocument(int docIndex) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return;
        }

        auto doc = documents[docIndex];
        if (!doc->textArea) return;

        ApplyDocumentLook(*doc->textArea);

        // Reapply syntax highlighting if needed
        if (doc->textArea->GetHighlightSyntax()) {
            doc->textArea->SetProgrammingLanguage(doc->language);
        }

        // Reapply current View settings (theme methods may reset these)
        doc->textArea->SetFontSize(GetFontSize());
        doc->textArea->SetShowLineNumbers(config.showLineNumbers);
        doc->textArea->SetWordWrap(config.wordWrap);
        doc->textArea->SetShowHiddenCharacters(config.showHiddenCharacters);
    }

    void UltraCanvasTextEditor::ApplyThemeToAllDocuments() {
        for (size_t i = 0; i < documents.size(); i++) {
            ApplyThemeToDocument(static_cast<int>(i));
        }

        // Update UI component colors
        if (isDarkTheme) {
            SetBackgroundColor(Color(30, 30, 30, 255));
            if (statusBarContainer) statusBarContainer->SetBackgroundColor(Color(40, 40, 40, 255));
            if (statusLabel) {
                statusLabel->SetBackgroundColor(Color(40, 40, 40, 255));
                statusLabel->SetTextColor(Color(200, 200, 200, 255));
            }
            auto applyDarkDropdownStyle = [](std::shared_ptr<UltraCanvasDropdown>& dd) {
                if (!dd) return;
                DropdownStyle s = dd->GetStyle();
                s.normalColor = Color(40, 40, 40, 255);
                s.hoverColor = Color(55, 55, 55, 255);
                s.pressedColor = Color(50, 50, 50, 255);
                s.normalTextColor = Color(200, 200, 200, 255);
                s.borderColor = Color(60, 60, 60, 255);
                s.listBackgroundColor = Color(45, 45, 45, 255);
                s.listBorderColor = Color(60, 60, 60, 255);
                s.itemHoverColor = Color(65, 65, 65, 255);
                s.itemSelectedColor = Color(55, 55, 55, 255);
                dd->SetStyle(s);
            };
            applyDarkDropdownStyle(zoomDropdown);
            applyDarkDropdownStyle(eolDropdown);
            applyDarkDropdownStyle(encodingDropdown);
            applyDarkDropdownStyle(languageDropdown);
            ApplySpellLanguageIndicatorTheme();
            if (toolbarContainer) {
                toolbarContainer->SetBackgroundColor(Color(40, 40, 40, 255));
            }
            {
                ToolbarAppearance app = BuildToolbarAppearance(true);
                if (toolbar)           toolbar->SetAppearance(app);
                if (markdownToolbar)   markdownToolbar->SetAppearance(app);
                if (headingSubToolbar) headingSubToolbar->SetAppearance(app);
                // Re-assert heading font sizes/colors AFTER SetAppearance, which
                // otherwise clobbers fontSize via UltraCanvasToolbar::ApplyButtonAppearance.
                ApplyHeadingButtonStyles(true);
            }
            if (tabContainer) {
                tabContainer->tabBarColor = Color(40, 40, 40, 255);
                tabContainer->activeTabColor = Color(60, 60, 60, 255);
                tabContainer->inactiveTabColor = Color(45, 45, 45, 255);
                tabContainer->activeTabTextColor = Colors::White;
                tabContainer->inactiveTabTextColor = Color(160, 160, 160, 255); // readable mid-grey
                tabContainer->newTabButtonColor = Color(45, 45, 45, 255);
                tabContainer->navButtonBackgroundColor = Color(55, 55, 55, 255);
                tabContainer->navButtonIconColor = Color(200, 200, 200, 255);
                tabContainer->hoveredTabColor = Color(65, 65, 65, 255);
                tabContainer->closeButtonColor = Color(160, 160, 160, 255);
                tabContainer->closeButtonHoverColor = Color(220, 80, 80, 255);
                tabContainer->contentAreaColor = Color(30, 30, 30, 255);
                tabContainer->tabBorderColor = Color(60, 60, 60, 255);
                tabContainer->tabContentBorderColor = Color(60, 60, 60, 255);
                tabContainer->tabSeparatorColor = Color(60, 60, 60, 255);
                tabContainer->newTabButtonHoverColor = Color(65, 65, 65, 255);
                tabContainer->newTabButtonIconColor = Color(200, 200, 200, 255);
            }
            if (menuBar) {
                MenuStyle ms = menuBar->GetStyle();
                ms.backgroundColor = Color(40, 40, 40, 255);
                ms.textColor       = Color(200, 200, 200, 255);
                ms.hoverColor      = Color(65, 65, 65, 255);
                ms.hoverTextColor  = Colors::White;
                ApplyMenuLineColors(ms, MenuStyle::Dark());
                menuBar->SetStyle(ms);
            }
        } else {
            SetBackgroundColor(Color(240, 240, 240, 255));
            if (statusBarContainer) statusBarContainer->SetBackgroundColor(Color(240, 240, 240, 255));
            if (statusLabel) {
                statusLabel->SetBackgroundColor(Color(240, 240, 240, 255));
                statusLabel->SetTextColor(Color(80, 80, 80, 255));
            }
            auto applyLightDropdownStyle = [](std::shared_ptr<UltraCanvasDropdown>& dd) {
                if (!dd) return;
                DropdownStyle s = dd->GetStyle();
                s.normalColor = Color(240, 240, 240, 255);
                s.hoverColor = Color(225, 225, 225, 255);
                s.pressedColor = Color(225, 235, 255, 255);
                s.normalTextColor = Color(80, 80, 80, 255);
                s.borderColor = Color(200, 200, 200, 255);
                s.listBackgroundColor = Color(255, 255, 255, 255);
                s.listBorderColor = Color(200, 200, 200, 255);
                s.itemHoverColor = Color(230, 230, 230, 255);
                s.itemSelectedColor = Color(220, 220, 220, 255);
                dd->SetStyle(s);
            };
            applyLightDropdownStyle(zoomDropdown);
            applyLightDropdownStyle(eolDropdown);
            applyLightDropdownStyle(encodingDropdown);
            applyLightDropdownStyle(languageDropdown);
            ApplySpellLanguageIndicatorTheme();
            if (toolbarContainer) {
                toolbarContainer->SetBackgroundColor(Color(240, 240, 240, 255));
            }
            {
                ToolbarAppearance app = BuildToolbarAppearance(false);
                if (toolbar)           toolbar->SetAppearance(app);
                if (markdownToolbar)   markdownToolbar->SetAppearance(app);
                if (headingSubToolbar) headingSubToolbar->SetAppearance(app);
                // Re-assert heading font sizes/colors AFTER SetAppearance (see dark branch).
                ApplyHeadingButtonStyles(false);
            }
            if (tabContainer) {
                tabContainer->tabBarColor = Color(240, 240, 240, 255);
                tabContainer->activeTabColor = Color(255, 255, 255, 255);
                tabContainer->inactiveTabColor = Color(220, 220, 220, 255);
                tabContainer->activeTabTextColor = Colors::Black;
                tabContainer->newTabButtonColor = Color(240, 240, 240);

                tabContainer->navButtonBackgroundColor = Color(220, 220, 220, 255);
                tabContainer->navButtonIconColor       = Colors::Black;
                tabContainer->hoveredTabColor          = Color(240, 240, 255, 255);
                tabContainer->closeButtonColor         = Color(120, 120, 120, 255);
                tabContainer->closeButtonHoverColor    = Color(200, 50, 50, 255);
                tabContainer->contentAreaColor         = Color(255, 255, 255, 255);
                tabContainer->tabBorderColor           = Colors::Gray;
                tabContainer->tabContentBorderColor    = Colors::Gray;
                tabContainer->tabSeparatorColor        = Color(200, 200, 200, 255);
                tabContainer->newTabButtonHoverColor   = Color(220, 220, 255, 255);
                tabContainer->newTabButtonIconColor    = Color(100, 100, 100, 255);
            }
            if (menuBar) {
                MenuStyle ms = menuBar->GetStyle();
                ms.backgroundColor = Color(240, 240, 240, 255);
                ms.textColor       = Color(30, 30, 30, 255);
                ms.hoverColor      = Color(210, 210, 210, 255);
                ms.hoverTextColor  = Colors::Black;
                ApplyMenuLineColors(ms, MenuStyle::Default());
                menuBar->SetStyle(ms);
            }
        }
        if (searchBar) {
            if (isDarkTheme) searchBar->ApplyDarkTheme();
            else             searchBar->ApplyLightTheme();
        }
        RequestRedraw();
    }

// ===== CALLBACKS =====

    int UltraCanvasTextEditor::FindDocumentIndexById(int documentId) const {
        for (int i = 0; i < static_cast<int>(documents.size()); i++) {
            if (documents[i]->documentId == documentId) {
                return i;
            }
        }
        return -1;
    }

    void UltraCanvasTextEditor::SetupRichDocumentCallbacks(int docIndex) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return;
        }
        auto doc = documents[docIndex];
        if (!doc->richEdit) return;

        // Capture the stable documentId rather than the index: indices shift
        // when an earlier tab closes.
        int docId = doc->documentId;

        doc->richEdit->onDocumentChanged = [this, docId]() {
            int currentIndex = FindDocumentIndexById(docId);
            if (currentIndex >= 0) {
                auto& tab = documents[currentIndex];
                // The element owns the dirty flag here; unlike a text tab there
                // is no content hash to compare against, so undoing back to the
                // saved state leaves the document marked modified.
                SetDocumentModified(currentIndex,
                                    tab->richEdit && tab->richEdit->IsModified());
            }
            UpdateStatusBar();
        };

        doc->richEdit->onSelectionChanged = [this]() {
            UpdateStatusBar();
            UpdateMarkdownToolbarState();
        };

        // Right-click gets the editor's own menu, with the spell suggestions
        // inside it rather than in a competing popup.
        doc->richEdit->onContextMenu = [this, docId](const UCEvent& event) -> bool {
            int currentIndex = FindDocumentIndexById(docId);
            if (currentIndex < 0) return false;
            return ShowEditorContextMenu(currentIndex, event);
        };

        doc->richEdit->onLinkClicked = [](const std::string& target) {
            // "#name" is a bookmark in the document: the element goes there.
            if (target.empty() || target[0] == '#') return false;
            OpenURL(target);
            return true;
        };

        // Comments are signed with the login name; a double-click on one in
        // the comment pane edits it.
        // In UTF-8, as the document stores it: on Windows a narrow getenv
        // would hand over the name in the ANSI code page.
        std::string user = GetEnvUtf8("USER");
        if (user.empty()) user = GetEnvUtf8("USERNAME");
        doc->richEdit->SetCommentAuthor(user);
        doc->richEdit->onCommentActivated = [this](int index) { EditRichComment(index); };
    }

    void UltraCanvasTextEditor::SetupDocumentCallbacks(int docIndex) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            return;
        }

        auto doc = documents[docIndex];
        if (!doc->textArea) return;

        // Capture stable documentId instead of index, because indices
        // shift when earlier tabs are closed (stale-index bug fix).
        int docId = doc->documentId;

        // Text changed callback
        doc->textArea->onTextChanged = [this, docId](const std::string& text) {
             int currentIndex = FindDocumentIndexById(docId);
            if (currentIndex >= 0) {
                // // Clear raw bytes on first edit (no longer useful for re-interpretation)
                // if (!documents[currentIndex]->originalRawBytes.empty()) {
                //     documents[currentIndex]->originalRawBytes.clear();
                //     documents[currentIndex]->originalRawBytes.shrink_to_fit();
                // }
                // Derive modified flag by comparing against the saved baseline so
                // that undo/redo back to the saved content marks the document as
                // saved again (updates save icon + tab status marker). Uses the
                // text already delivered to the callback to avoid re-copying it.
                RefreshModifiedStateFromContent(currentIndex, text);

                // For brand-new unsaved documents, keep the tab title in sync with
                // the first line of content so the user can see a meaningful name
                // before they ever hit Save As. Intentionally sticky: if the first
                // line later becomes empty we keep the last suggestion to avoid
                // jitter.
                RefreshAutoDisplayName(currentIndex);
            }
            UpdateStatusBar();
        };

        // Ctrl+V and Shift+Insert paste inside the text area, past the Edit
        // menu, so the area's own paste keys are taken here (the same
        // modifiers it checks) and routed through PasteIntoDocument - which
        // lets a paste into a new, empty tab pick the tab's language.
        doc->textArea->onBeforeKeyDown = [this, docId](const UCEvent& event) -> bool {
            const bool pasteKey =
                    (event.virtualKey == UCKeys::V && event.ctrl && !event.shift && !event.alt) ||
                    (event.virtualKey == UCKeys::Insert && event.shift && !event.ctrl && !event.alt);
            if (!pasteKey) return false;
            int currentIndex = FindDocumentIndexById(docId);
            if (currentIndex < 0 || documents[currentIndex]->textArea->IsHexMode()) return false;
            PasteIntoDocument(currentIndex);
            UpdateMenuStates();
            return true;
        };

        // Cursor position changed callback
        doc->textArea->onCursorPositionChanged = [this](const LineColumnIndex& pos) {
            UpdateStatusBar();
            UpdateMarkdownToolbarState();
        };

        // Selection changed callback
        doc->textArea->onSelectionChanged = [this]() {
            UpdateStatusBar();
        };

        // Right-click context menu. The text area calls this before its own
        // spell popup, so the suggestions appear inside this menu rather than
        // in a competing one.
        doc->textArea->onContextMenu = [this, docId](const UCEvent& event) -> bool {
            int currentIndex = FindDocumentIndexById(docId);
            if (currentIndex < 0) return false;
            return ShowEditorContextMenu(currentIndex, event);
        };

        // Markdown link click — open URL in browser
        doc->textArea->onMarkdownLinkClick = [](const std::string& url) {
#if defined(_WIN32)
            std::string command = "start \"\" \"" + url + "\"";
#elif defined(__APPLE__)
            std::string command = "open \"" + url + "\"";
#else
            std::string command = "xdg-open \"" + url + "\" &";
#endif
            system(command.c_str());
        };
    }

    void UltraCanvasTextEditor::ConfirmSaveChanges(int docIndex, std::function<void(bool)> onComplete) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            if (onComplete) onComplete(false);
            return;
        }

        auto doc = documents[docIndex];

        if (!doc->isModified) {
            if (onComplete) {
                onComplete(true);
            }
            return;
        }

        // The tab asked about is the one on show - closing a tab that is not
        // the current one (its x) asked about a file behind another. Painted
        // before the question opens: a native message box holds the event
        // loop, and the window behind it would still show the old tab.
        if (docIndex != activeDocumentIndex) {
            SwitchToDocument(docIndex);
            AfterRepaint([this, doc, onComplete]() {
                auto it = std::find(documents.begin(), documents.end(), doc);
                if (it == documents.end()) {
                    if (onComplete) onComplete(false);
                    return;
                }
                ConfirmSaveChanges(static_cast<int>(it - documents.begin()), onComplete);
            });
            return;
        }

        std::string message = TrF("Save changes to \"{0}\"?", doc->fileName);

        UltraCanvasDialogManager::ShowMessage(
                message,
                Tr("Save Changes?"),
                DialogType::Question,
                DialogButtons::YesNoCancel,
                [this, docIndex, onComplete](DialogResult result) {
                    if (result == DialogResult::Yes) {
                        auto doc = documents[docIndex];
                        if (doc->filePath.empty()) {
                            FileDialogOptions opts;
                            opts.title = Tr("Save File");
                            opts.filters = DialogFileFilters(true);
                            opts.defaultFileName = doc->fileName;
                            opts.parentWindow = GetWindow();

                            UltraCanvasFileLoader::SaveFileDialog(
                                    opts,
                                    [this, docIndex, onComplete](DialogResult saveResult, const std::string& filePath) {
                                        if (saveResult == DialogResult::OK && !filePath.empty()) {
                                            bool saved = SaveDocumentAs(docIndex, filePath);
                                            if (onComplete) {
                                                onComplete(saved);
                                            }
                                        } else {
                                            if (onComplete) {
                                                onComplete(false);
                                            }
                                        }
                                    }
                            );
                        } else {
                            SaveOrOfferSaveAs(docIndex, onComplete);
                        }
                    } else if (result == DialogResult::No) {
                        if (onComplete) {
                            onComplete(true);
                        }
                    } else {
                        if (onComplete) {
                            onComplete(false);
                        }
                    }
                },
                GetWindow()
        );
    }

    void UltraCanvasTextEditor::SaveOrOfferSaveAs(int docIndex, std::function<void(bool)> onDone) {
        if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) {
            if (onDone) onDone(false);
            return;
        }
        if (SaveDocument(docIndex)) {
            if (onDone) onDone(true);
            return;
        }
        auto doc = documents[docIndex];
        OfferSaveAsAfterFailure(doc, doc->filePath, onDone);
    }

    void UltraCanvasTextEditor::OfferSaveAsAfterFailure(std::shared_ptr<DocumentTab> doc,
                                                        const std::string& failedPath,
                                                        std::function<void(bool)> onDone) {
        // The file that failed is the one on show while it is asked about.
        if (auto it = std::find(documents.begin(), documents.end(), doc); it != documents.end()) {
            const int index = static_cast<int>(it - documents.begin());
            if (index != activeDocumentIndex) {
                SwitchToDocument(index);
                AfterRepaint([this, doc, failedPath, onDone]() { OfferSaveAsAfterFailure(doc, failedPath, onDone); });
                return;
            }
        }
        const std::string reason = lastSaveError.empty() ? Tr("The file could not be written.") : lastSaveError;
        const std::string message = TrF("\"{0}\" could not be saved.\n\n{1}\n\nChoose another name or folder to save it.",
                                        failedPath, reason);

        UltraCanvasDialogManager::ShowMessage(
                message,
                Tr("Save Failed"),
                DialogType::Error,
                DialogButtons::OK,
                [this, doc, failedPath, onDone](DialogResult) {
                    FileDialogOptions opts;
                    opts.title = Tr("Save File");
                    opts.filters = DialogFileFilters(true);
                    opts.defaultFileName = PathToUtf8(PathFromUtf8(failedPath).filename());
                    opts.initialDirectory = PathToUtf8(PathFromUtf8(failedPath).parent_path());
                    opts.parentWindow = GetWindow();

                    UltraCanvasFileLoader::SaveFileDialog(
                            opts,
                            [this, doc, onDone](DialogResult saveResult, const std::string& filePath) {
                                if (saveResult != DialogResult::OK || filePath.empty()) {
                                    if (onDone) onDone(false);
                                    return;
                                }
                                // Found again by the tab, not by an index taken
                                // before the dialogs: they may have run a while.
                                auto it = std::find(documents.begin(), documents.end(), doc);
                                if (it == documents.end()) {
                                    if (onDone) onDone(false);
                                    return;
                                }
                                const int idx = static_cast<int>(it - documents.begin());
                                if (SaveDocumentAs(idx, filePath)) {
                                    if (onDone) onDone(true);
                                    return;
                                }
                                OfferSaveAsAfterFailure(doc, filePath, onDone);
                            }
                    );
                },
                GetWindow()
        );
    }

    void UltraCanvasTextEditor::ConfirmCloseWithUnsavedChanges(std::function<void(bool)> onComplete) {
        std::vector<int> modifiedDocs;
        for (size_t i = 0; i < documents.size(); i++) {
            if (documents[i]->isModified) {
                modifiedDocs.push_back(static_cast<int>(i));
            }
        }

        if (modifiedDocs.empty()) {
            if (onComplete) {
                onComplete(true);
            }
            return;
        }

        // The question names the files: a list under it, in the shape of the
        // file display's delete / copy / move questions - a header, striped
        // rows, the caption size - with each file's folder beside its name
        // (or that it was never saved) and the whole path as its tooltip.
        std::vector<std::shared_ptr<DocumentTab>> listed;
        for (int idx : modifiedDocs) listed.push_back(documents[idx]);
        int listHeight = 0;
        auto list = BuildUnsavedFileList(listed, listHeight);

        DialogConfig cfg;
        cfg.title = Tr("Unsaved Changes");
        cfg.dialogType = DialogType::Question;
        cfg.message = TrN("{n} file has unsaved changes. Save it before closing?",
                          "{n} files have unsaved changes. Save them before closing?",
                          static_cast<long long>(modifiedDocs.size()));
        cfg.buttons = DialogButtons::YesNoCancel;
        cfg.defaultButton = DialogButton::Yes;
        cfg.width = 580;
        // A starting height; the dialog fits itself to the message and to the
        // list (which carries its own height).
        cfg.height = 190 + (list ? listHeight + 8 : 0);

        auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
        if (!dialog) {
            if (onComplete) onComplete(false);
            return;
        }
        if (list) dialog->AddDialogElement(list);

        UltraCanvasDialogManager::ShowDialog(
                dialog,
                [this, modifiedDocs, onComplete](DialogResult result) {
                    if (result == DialogResult::Yes) {
                        // Documents with a file path first, then the new ones.
                        // A file that cannot be written is not passed over in
                        // silence: SaveOrOfferSaveAs says why and offers the
                        // Save dialog, and the window stays open unless it
                        // ends up saved.
                        std::vector<int> ordered;
                        for (int idx : modifiedDocs) {
                            if (!documents[idx]->filePath.empty()) ordered.push_back(idx);
                        }
                        for (int idx : modifiedDocs) {
                            if (documents[idx]->filePath.empty()) ordered.push_back(idx);
                        }

                        // Chain the saves one at a time, since each may open a
                        // dialog. saveNext lives in a shared_ptr so the async dialog
                        // callback can recurse into it after the enclosing scope has
                        // returned.
                        auto remaining = std::make_shared<std::vector<int>>(ordered);
                        auto savedFlag = std::make_shared<bool>(true);
                        auto saveNext = std::make_shared<std::function<void()>>();
                        *saveNext = [this, remaining, savedFlag, onComplete, saveNext]() {
                            if (remaining->empty()) {
                                if (onComplete) {
                                    onComplete(*savedFlag);
                                }
                                return;
                            }
                            int idx = remaining->front();
                            remaining->erase(remaining->begin());
                            auto doc = documents[idx];
                            // The file being saved is the one on show, so the
                            // Save dialog (or a failure's) is plainly about it.
                            SwitchToDocument(idx);

                            if (!doc->filePath.empty()) {
                                SaveOrOfferSaveAs(idx, [savedFlag, saveNext](bool saved) {
                                    if (!saved) *savedFlag = false;
                                    (*saveNext)();
                                });
                                return;
                            }

                            AfterRepaint([this, idx, savedFlag, saveNext]() {
                                if (idx >= static_cast<int>(documents.size())) {
                                    (*saveNext)();
                                    return;
                                }
                                FileDialogOptions opts;
                                opts.title = Tr("Save File");
                                opts.filters = DialogFileFilters(true);
                                opts.defaultFileName = documents[idx]->fileName;
                                opts.parentWindow = GetWindow();

                                UltraCanvasFileLoader::SaveFileDialog(
                                        opts,
                                        [this, idx, savedFlag, saveNext](DialogResult saveResult, const std::string& filePath) {
                                            if (saveResult == DialogResult::OK && !filePath.empty()) {
                                                if (!SaveDocumentAs(idx, filePath)) {
                                                    *savedFlag = false;
                                                }
                                            }
                                            // Continue to next unsaved document (skip if user cancelled this one)
                                            (*saveNext)();
                                        }
                                );
                            });
                        };
                        (*saveNext)();
                    } else if (result == DialogResult::No) {
                        if (onComplete) {
                            onComplete(true);
                        }
                    } else {
                        if (onComplete) {
                            onComplete(false);
                        }
                    }
                },
                GetWindow()
        );
    }

    void UltraCanvasTextEditor::AfterRepaint(std::function<void()> task) {
        // The event loop runs posted tasks before it paints its windows, so a
        // task posted from a posted task runs after one paint: the window
        // shows the tab just switched to before a dialog covers it. Opened at
        // once, a native file dialog held the loop with the old tab on screen.
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) {
            task();
            return;
        }
        RequestRedraw();
        app->PostToUIThread([app, task = std::move(task)]() mutable {
            app->PostToUIThread(std::move(task));
        });
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasTextEditor::BuildUnsavedFileList(
            const std::vector<std::shared_ptr<DocumentTab>>& listed, int& outHeight) {
        outHeight = 0;
        if (listed.empty()) return nullptr;
        // The file display's operation lists (UltraCanvasFilerWidget::
        // BuildOperationEntryList): a header, rows of 22 px, at most eight
        // rows on show and the rest scrolled to.
        constexpr int kRowHeight = 22;
        constexpr int kHeaderHeight = 24;
        const int rows = static_cast<int>(std::min<size_t>(listed.size(), 8));
        outHeight = kHeaderHeight + rows * kRowHeight + 2;

        // The two columns fit the dialog's width (cfg.width in
        // ConfirmCloseWithUnsavedChanges): wider, and a horizontal scroll bar
        // covered the last row. A folder too long for its column keeps its
        // end - the folders nearest the file - after a "…"; the row's tooltip
        // has the whole path.
        constexpr int kFolderChars = 34;
        auto model = std::make_shared<UltraCanvasMultiColumnListModel>();
        model->AddColumn(ListColumnDef(Tr("Name"), 160));
        model->AddColumn(ListColumnDef(Tr("Folder"), 300));
        for (const auto& doc : listed) {
            const bool onDisk = !doc->filePath.empty();
            std::string folder = onDisk
                    ? PathToUtf8(PathFromUtf8(doc->filePath).parent_path())
                    : Tr("Not saved yet");
            if (const int length = utf8_length(folder); onDisk && length > kFolderChars)
                folder = "\xE2\x80\xA6" + folder.substr(utf8_cp_to_byte(folder, length - kFolderChars + 1));
            MultiColumnListItem item({doc->fileName, folder});
            item.tooltip = onDisk ? doc->filePath : doc->fileName;
            model->AddItem(item);
        }

        auto list = std::make_shared<UltraCanvasListView>("TexterUnsavedList", 0, 0, 0, outHeight);
        // Its shape over the theme's colours: a style set by hand stops a list
        // following the theme, so one that was following takes it up again
        // once its delegate is in (white rows in a dark dialog otherwise).
        const bool followTheme = list->GetFollowTheme();
        ListViewStyle listStyle = list->GetStyle();
        listStyle.showHeader = true;
        listStyle.headerHeight = kHeaderHeight;
        listStyle.headerFontSize = 10;
        listStyle.rowHeight = kRowHeight;
        listStyle.alternateRowColors = true;
        list->SetStyle(listStyle);
        auto delegate = std::make_shared<UltraCanvasDefaultListDelegate>();
        delegate->SetFontSize(static_cast<float>(
                UltraCanvasTheme::Current().FontSize(ThemeTextRole::Caption)));
        delegate->SetRowHeight(kRowHeight);
        list->SetModel(model);
        list->SetDelegate(delegate);
        if (followTheme) list->SetFollowTheme(true);
        list->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return list;
    }

// ===== PUBLIC API =====

    void UltraCanvasTextEditor::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // Poll for async match count results
        //debugOutput << "UltraCanvasTextEditor::Render" << std::endl;
        if (matchCountReady.load()) {
            debugOutput << "UltraCanvasTextEditor::Render Update Matches" << std::endl;
            matchCountReady.store(false);
            int total, current;
            {
                std::lock_guard<std::mutex> lock(matchCountMutex);
                total = pendingMatchTotal;
                current = pendingMatchCurrent;
            }
            if (searchBar && searchBar->IsVisible()) {
                searchBar->UpdateMatchCount(current, total);
            }
        }

        if (autosaveManager.IsEnabled() && autosaveManager.ShouldAutosave()) {
            PerformAutosave();
        }

        UltraCanvasWindow::Render(ctx, dirtyRect);

        if (isDragOverActive) {
            RenderDropOverlay(ctx);
        }
    }

    bool UltraCanvasTextEditor::OnEvent(const UCEvent& event) {
        switch(event.type) {
            case UCEventType::KeyDown:
                if (event.ctrl && event.virtualKey == UCKeys::N) {
                    OnFileNew();
                    return true;
                }
                if (event.ctrl && event.virtualKey == UCKeys::O) {
                    OnFileOpen();
                    return true;
                }
                if (event.ctrl && !event.shift && event.virtualKey == UCKeys::S) {
                    OnFileSave();
                    return true;
                }
                if (event.ctrl && event.shift && event.virtualKey == UCKeys::S) {
                    OnFileSaveAs();
                    return true;
                }
                if (event.ctrl && event.virtualKey == UCKeys::W) {
                    OnFileClose();
                    return true;
                }
                if (event.ctrl && event.virtualKey == UCKeys::T) {
                    OnViewToggleTheme();
                    return true;
                }
                // F5: the navigator beside word-processing documents, as in LibreOffice Writer.
                if (!event.ctrl && !event.alt && !event.shift && event.virtualKey == UCKeys::F5) {
                    OnViewToggleNavigator(!config.documentNavigator);
                    return true;
                }
                if (event.ctrl && event.virtualKey == UCKeys::F) {
                    OnEditSearch();
                    return true;
                }
                if (event.ctrl && event.virtualKey == UCKeys::H) {
                    OnEditReplace();
                    return true;
                }
                if (event.ctrl && event.virtualKey == UCKeys::G) {
                    OnEditGoToLine();
                    return true;
                }
                if (event.virtualKey == UCKeys::Escape) {
                    if (searchBar && searchBar->IsVisible()) {
                        HideSearchBar();
                        return true;
                    }
                }
                if (event.ctrl && (event.virtualKey == UCKeys::Equal || event.virtualKey == UCKeys::Plus || event.virtualKey == UCKeys::NumPadPlus)) {
                    OnViewIncreaseFontSize();
                    return true;
                }
                if (event.ctrl && (event.virtualKey == UCKeys::Minus || event.virtualKey == UCKeys::NumPadMinus)) {
                    OnViewDecreaseFontSize();
                    return true;
                }
                if (event.ctrl && (event.virtualKey == UCKeys::Key0 || event.virtualKey == UCKeys::NumPad0)) {
                    OnViewResetFontSize();
                    return true;
                }
                break;
            case UCEventType::DragEnter:
                HandleDragEnter(event);
                return true;

            case UCEventType::DragOver:
                HandleDragOver(event);
                return true;

            case UCEventType::DragLeave:
                HandleDragLeave(event);
                return true;

            case UCEventType::Drop:
                HandleFileDrop(event);
                return true;
            default:
                break;
        }

        return UltraCanvasWindow::OnEvent(event);
    }

    int UltraCanvasTextEditor::OpenFile(const std::string& filePath) {
        return OpenDocumentFromPath(filePath);
    }

    int UltraCanvasTextEditor::NewFile() {
        return CreateNewDocument();
    }

    bool UltraCanvasTextEditor::SaveActiveFile() {
        return SaveDocument(activeDocumentIndex);
    }

    bool UltraCanvasTextEditor::SaveActiveFileAs(const std::string& filePath) {
        return SaveDocumentAs(activeDocumentIndex, filePath);
    }

    bool UltraCanvasTextEditor::SaveAllFiles() {
        bool allSaved = true;
        for (size_t i = 0; i < documents.size(); i++) {
            if (documents[i]->isModified && !documents[i]->filePath.empty()) {
                if (!SaveDocument(static_cast<int>(i))) {
                    allSaved = false;
                }
            }
        }
        return allSaved;
    }

    void UltraCanvasTextEditor::CloseActiveTab() {
        CloseDocument(activeDocumentIndex);
    }

    void UltraCanvasTextEditor::CloseAllTabs() {
        OnFileCloseAll();
    }

    std::string UltraCanvasTextEditor::GetActiveFilePath() const {
        auto doc = GetActiveDocument();
        return doc ? doc->filePath : "";
    }

    bool UltraCanvasTextEditor::HasUnsavedChanges() const {
        auto doc = GetActiveDocument();
        return doc ? doc->isModified : false;
    }

    bool UltraCanvasTextEditor::HasAnyUnsavedChanges() const {
        for (const auto& doc : documents) {
            if (doc->isModified) {
                return true;
            }
        }
        return false;
    }

    std::string UltraCanvasTextEditor::GetText() const {
        auto doc = GetActiveDocument();
        return doc && doc->textArea ? doc->textArea->GetText() : "";
    }

    void UltraCanvasTextEditor::SetText(const std::string& text) {
        auto doc = GetActiveDocument();
        if (doc && doc->textArea) {
            doc->textArea->SetText(text);
        }
    }

    void UltraCanvasTextEditor::Undo() {
        OnEditUndo();
    }

    void UltraCanvasTextEditor::Redo() {
        OnEditRedo();
    }

    bool UltraCanvasTextEditor::CanUndo() const {
        if (auto* rich = GetActiveRichEdit()) return rich->CanUndo();
        auto doc = GetActiveDocument();
        return doc && doc->textArea ? doc->textArea->CanUndo() : false;
    }

    bool UltraCanvasTextEditor::CanRedo() const {
        if (auto* rich = GetActiveRichEdit()) return rich->CanRedo();
        auto doc = GetActiveDocument();
        return doc && doc->textArea ? doc->textArea->CanRedo() : false;
    }

    void UltraCanvasTextEditor::SetLanguage(const std::string& language) {
        auto doc = GetActiveDocument();
        if (doc) {
            doc->language = language;
            if (doc->textArea) {
                if (language != "Plain Text") {
                    doc->textArea->SetHighlightSyntax(true);
                    doc->textArea->SetProgrammingLanguage(language);
                } else {
                    doc->textArea->SetHighlightSyntax(false);
                }
            }
        }
    }

    std::string UltraCanvasTextEditor::GetLanguage() const {
        auto doc = GetActiveDocument();
        return doc ? doc->language : "Plain Text";
    }

    void UltraCanvasTextEditor::FollowTheme() {
        if (themeChangeHandler) return;
        themeChangeHandler = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme& theme) {
            if (isDarkTheme == theme.dark) return;
            isDarkTheme = theme.dark;
            ApplyThemeToAllDocuments();
            RequestRedraw();
        });
    }

    void UltraCanvasTextEditor::ToggleTheme() {
        // The look is the theme's: the other one is asked of the policy,
        // which every window of this program follows. Under the Light or
        // Dark policy (--dark) the policy itself flips for this run; under
        // FollowHost the choice is this program's own look
        // (UltraCanvasApplication::SetAppLook, kept in its own appearance
        // file), so it holds here and at the next start and leaves every
        // other application as the desktop shows it. View > Theme offers
        // the same choice with the way back to the system's look.
        UltraCanvasApplication* app = UltraCanvasApplication::GetInstance();
        const bool wantDark = !isDarkTheme;
        if (app && (app->GetThemePolicy() == ThemePolicy::Light || app->GetThemePolicy() == ThemePolicy::Dark)) {
            app->SetThemePolicy(wantDark ? ThemePolicy::Dark : ThemePolicy::Light);
            return;
        }
        if (app) {
            // Not saved (no settings folder to write): it still holds for
            // this run.
            app->SetAppLook(wantDark ? "dark" : "light");
        } else {
            UltraCanvasTheme::SetCurrent(wantDark ? UltraCanvasTheme::Dark() : UltraCanvasTheme::Light());
        }
    }

    void UltraCanvasTextEditor::SetDefaultFontSize(float size) {
        config.defaultFontSize = std::max(4.0f, std::min(72.0f, size));
        const std::string fit = config.pageZoomFit;      // a new font size keeps a fitting zoom
        SetFontZoomPercent(config.fontZoomPercent);
        if (!fit.empty()) SetPageZoomFit(fit);
    }

    void UltraCanvasTextEditor::SetPageZoomFit(const std::string& fit) {
        config.pageZoomFit = (fit == "width" || fit == "page") ? fit : std::string();
        for (auto& doc : documents) {
            if (doc->richEdit) ApplyPageZoomFit(*doc->richEdit);
        }
        UpdateZoomDropdownSelection();
        UpdateStatusBar();
        SaveConfig();
    }

    void UltraCanvasTextEditor::ApplyPageZoomFit(UltraCanvasRichTextEdit& view) const {
        using Fit = UltraCanvasRichTextEdit::ZoomFit;
        if (config.pageZoomFit == "width") view.SetZoomFit(Fit::PageWidth);
        else if (config.pageZoomFit == "page") view.SetZoomFit(Fit::WholePage);
    }

    void UltraCanvasTextEditor::SetFontZoomPercent(int percent) {
        config.pageZoomFit.clear();           // a percentage replaces a fitting zoom
        config.fontZoomPercent = percent;
        float fontSize = config.defaultFontSize * percent / 100.0;
        fontSize = std::max(4.0f, std::min(72.0f, fontSize));

        // Apply to all open document TextAreas; a word-processing tab keeps
        // its document's own sizes and zooms instead.
        for (auto& doc : documents) {
            if (doc->textArea) {
                doc->textArea->SetFontSize(fontSize);
            }
            if (doc->richEdit) {
                doc->richEdit->SetZoom(static_cast<float>(percent) / 100.0f);
            }
        }

        UpdateZoomDropdownSelection();
        UpdateStatusBar();
        SaveConfig();
    }

    void UltraCanvasTextEditor::IncreaseFontZoom() {
        for(int i = 0; i + 1 < static_cast<int>(config.fontZoomPercents.size()); i++) {
            if (config.fontZoomPercents[i] == config.fontZoomPercent) {
                SetFontZoomPercent(config.fontZoomPercents[i+1]);
                break;
            }
        }
    }

    void UltraCanvasTextEditor::DecreaseFontZoom() {
        for(int i = static_cast<int>(config.fontZoomPercents.size()) - 1; i > 0; i--) {
            if (config.fontZoomPercents[i] == config.fontZoomPercent) {
                SetFontZoomPercent(config.fontZoomPercents[i-1]);
                break;
            }
        }
    }

    void UltraCanvasTextEditor::ResetFontZoom() {
        SetFontZoomPercent(100);
    }

    void UltraCanvasTextEditor::SetAutosaveEnabled(bool enable) {
        autosaveManager.SetEnabled(enable);
    }

    bool UltraCanvasTextEditor::IsAutosaveEnabled() const {
        return autosaveManager.IsEnabled();
    }

    void UltraCanvasTextEditor::SetAutosaveInterval(int seconds) {
        autosaveManager.SetInterval(seconds);
    }

    void UltraCanvasTextEditor::AutosaveNow() {
        PerformAutosave();
    }


    // The search bar speaks (text, caseSensitive, wholeWord); a word-processing
    // tab keeps those on the element, which owns its own search state.
    UltraCanvasRichTextEdit* UltraCanvasTextEditor::RichSearchTarget(bool caseSensitive,
                                                                     bool wholeWord) {
        UltraCanvasRichTextEdit* rich = GetActiveRichEdit();
        if (!rich) return nullptr;
        RichFindOptions options = rich->GetFindOptions();
        options.caseSensitive = caseSensitive;
        options.wholeWord = wholeWord;
        rich->SetFindOptions(options);
        return rich;
    }

    // "3 of 12" for a word-processing tab. The document is already in memory as
    // blocks, so this is a scan rather than the background job the text area
    // needs for a large flat buffer.
    void UltraCanvasTextEditor::UpdateRichMatchCount(UltraCanvasRichTextEdit* rich,
                                                     const std::string& text) {
        if (!searchBar || !rich) return;
        if (text.empty()) {
            searchBar->UpdateMatchCount(0, 0);
            return;
        }
        const std::vector<RichDocRange> matches =
            rich->GetEditor().FindAll(text, rich->GetFindOptions());
        int current = 0;
        if (rich->HasSelection()) {
            const RichDocRange selection = rich->GetEditor().GetSelectionRange();
            for (size_t i = 0; i < matches.size(); i++) {
                if (matches[i].start == selection.start) {
                    current = static_cast<int>(i) + 1;
                    break;
                }
            }
        }
        searchBar->UpdateMatchCount(current, static_cast<int>(matches.size()));
    }

    void UltraCanvasTextEditor::SetupSearchBar() {
        searchBar = std::make_shared<UltraCanvasSearchBar>(
                "SearchBar"
        );
        searchBar->Initialize();

        // ── Find Next ──
        searchBar->onFindNext = [this](const std::string& text, bool cs, bool ww) {
            if (auto* rich = RichSearchTarget(cs, ww)) {
                rich->FindNext(text);
                UpdateRichMatchCount(rich, text);
                return;
            }
            auto doc = GetActiveDocument();
            if (!doc || !doc->textArea) return;
            doc->textArea->SetTextToFind(text, cs);
            doc->textArea->HighlightMatches(text, cs);
            doc->textArea->FindNext();
            bool hex = doc->textArea->GetEditingMode() == TextAreaEditingMode::Hex;
            int selPos = hex ? doc->textArea->GetHexCursorByteOffset() : doc->textArea->GetSelectionMinGrapheme();
            StartAsyncMatchCount(text, cs, selPos);
        };

        // ── Find First ──
        searchBar->onFindFirst = [this](const std::string& text, bool cs, bool ww) {
            if (auto* rich = RichSearchTarget(cs, ww)) {
                rich->GetEditor().SetCaret(rich->GetEditor().DocumentStart());
                                rich->FindNext(text);
                UpdateRichMatchCount(rich, text);
                return;
            }
            auto doc = GetActiveDocument();
            if (!doc || !doc->textArea) return;
            doc->textArea->SetTextToFind(text, cs);
            doc->textArea->HighlightMatches(text, cs);
            doc->textArea->FindFirst();
            bool hex = doc->textArea->GetEditingMode() == TextAreaEditingMode::Hex;
            int selPos = hex ? doc->textArea->GetHexCursorByteOffset() : doc->textArea->GetSelectionMinGrapheme();
            StartAsyncMatchCount(text, cs, selPos);
        };

        // ── Incremental (live) find: first match at/after the caret anchor, no advance ──
        searchBar->onIncrementalFind = [this](const std::string& text, bool cs, bool ww) {
            if (auto* rich = RichSearchTarget(cs, ww)) {
                // Live search must not advance past the match the user is looking
                                // at, so it restarts from the block the caret sits in.
                                rich->GetEditor().SetCaret(
                                    RichDocPosition(rich->GetEditor().GetCaret().blockIndex, 0));
                                rich->FindNext(text);
                UpdateRichMatchCount(rich, text);
                return;
            }
            auto doc = GetActiveDocument();
            if (!doc || !doc->textArea) return;
            doc->textArea->HighlightMatches(text, cs);
            doc->textArea->IncrementalFind(text, cs);
            bool hex = doc->textArea->GetEditingMode() == TextAreaEditingMode::Hex;
            int selPos = hex ? doc->textArea->GetHexCursorByteOffset() : doc->textArea->GetSelectionMinGrapheme();
            StartAsyncMatchCount(text, cs, selPos);
        };

        // ── Re-anchor incremental search when the search input regains focus ──
        searchBar->onSearchInputFocused = [this]() {
            auto doc = GetActiveDocument();
            if (doc && doc->textArea) doc->textArea->BeginIncrementalSearch();
        };

        // ── Find Previous ──
        searchBar->onFindPrevious = [this](const std::string& text, bool cs, bool ww) {
            if (auto* rich = RichSearchTarget(cs, ww)) {
                rich->FindPrevious(text);
                UpdateRichMatchCount(rich, text);
                return;
            }
            auto doc = GetActiveDocument();
            if (!doc || !doc->textArea) return;
            doc->textArea->SetTextToFind(text, cs);
            doc->textArea->HighlightMatches(text, cs);
            doc->textArea->FindPrevious();
            bool hex = doc->textArea->GetEditingMode() == TextAreaEditingMode::Hex;
            int selPos = hex ? doc->textArea->GetHexCursorByteOffset() : doc->textArea->GetSelectionMinGrapheme();
            StartAsyncMatchCount(text, cs, selPos);
        };

        // ── Replace ──
        searchBar->onReplace = [this](const std::string& find, const std::string& replace, bool cs, bool ww) {
            if (auto* rich = RichSearchTarget(cs, ww)) {
                rich->ReplaceCurrent(find, replace);
                UpdateRichMatchCount(rich, find);
                return;
            }
            auto doc = GetActiveDocument();
            if (!doc || !doc->textArea) return;
            doc->textArea->SetTextToFind(find, cs);
            doc->textArea->ReplaceText(find, replace, false);
            doc->textArea->HighlightMatches(find, cs);
            bool hex = doc->textArea->GetEditingMode() == TextAreaEditingMode::Hex;
            int selPos = hex ? doc->textArea->GetHexCursorByteOffset() : doc->textArea->GetSelectionMinGrapheme();
            StartAsyncMatchCount(find, cs, selPos);
        };

        // ── Replace All ──
        searchBar->onReplaceAll = [this](const std::string& find, const std::string& replace, bool cs, bool ww) {
            if (auto* rich = RichSearchTarget(cs, ww)) {
                rich->ReplaceAll(find, replace);
                UpdateRichMatchCount(rich, find);
                return;
            }
            auto doc = GetActiveDocument();
            if (!doc || !doc->textArea) return;
            doc->textArea->SetTextToFind(find, cs);
            doc->textArea->ReplaceText(find, replace, true);
            doc->textArea->HighlightMatches(find, cs);
            StartAsyncMatchCount(find, cs, -1);
        };

        // ── Search text changed (handles clearing) ──
        // Below MinLiveSearchChars no live search runs, so the highlights of the
        // longer term the user is deleting back from must not stay up.
        searchBar->onSearchTextChanged = [this](const std::string& text) {
            if (!UltraCanvasSearchBar::IsLiveSearchText(text)) {
                CancelAsyncMatchCount();
                auto doc = GetActiveDocument();
                if (doc && !doc->IsRichDocument() && doc->textArea) {
                    doc->textArea->ClearHighlights();
                }
                if (searchBar) searchBar->ClearMatchCount();
            }
        };

        // ── Persist history on every change ──
        searchBar->onHistoryChanged = [this]() {
            searchHistory  = searchBar->GetSearchHistory();
            replaceHistory = searchBar->GetReplaceHistory();
            configFile.SaveSearchHistory(searchHistory, replaceHistory);
        };

        // ── Save histories on close ──
        searchBar->onClose = [this]() {
            CancelAsyncMatchCount();
            searchHistory  = searchBar->GetSearchHistory();
            replaceHistory = searchBar->GetReplaceHistory();
            configFile.SaveSearchHistory(searchHistory, replaceHistory);
            HideSearchBar();
        };

        // The search bar is NOT a window child: it is re-parented into the active tab's
        // content box as the first (top) flex item.
        searchBar->layoutItem.SetFlexOrder(0).SetFlexShrink(0)
                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        searchBar->SetVisible(false);
        searchBar->layout.display = CSSLayout::DisplayType::NoDisplay;
    }


// ── CHANGE 3: ShowSearchBar() / HideSearchBar() ──────────────

    void UltraCanvasTextEditor::ShowSearchBar(SearchBarMode mode) {
        if (!searchBar) return;

        // Restore histories
        searchBar->SetSearchHistory(searchHistory);
        searchBar->SetReplaceHistory(replaceHistory);

        searchBar->SetMode(mode);
        // Give the flex column a definite height for the bar, and make it occupy space.
        searchBar->size.height = CSSLayout::Dimension::Px(searchBar->GetBarHeight());
        searchBar->layout.display = CSSLayout::DisplayType::Block;
        searchBar->SetVisible(true);

        // Apply current theme
        if (isDarkTheme) searchBar->ApplyDarkTheme();
        else             searchBar->ApplyLightTheme();

        // Capture the caret as the incremental-search anchor (before the pre-fill
        // SetSearchText triggers a live search), then pre-fill with selected text.
        auto doc = GetActiveDocument();
        if (doc && doc->IsRichDocument() && doc->richEdit) {
            const std::string sel = doc->richEdit->GetSelectedText();
            if (!sel.empty() && sel.find('\n') == std::string::npos) {
                searchBar->SetSearchText(sel);
            }
        } else if (doc && doc->textArea) {
            doc->textArea->BeginIncrementalSearch();
            if (doc->textArea->HasSelection()) {
                std::string sel = doc->textArea->GetSelectedText();
                // Only pre-fill if single-line selection
                if (sel.find('\n') == std::string::npos && !sel.empty()) {
                    searchBar->SetSearchText(sel);
                }
            }
        }

        searchBar->FocusSearchInput();
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasTextEditor::HideSearchBar() {
        if (!searchBar) return;
        CancelAsyncMatchCount();
        // Collapse out of the flex column so the text area reclaims the space.
        searchBar->SetVisible(false);
        searchBar->layout.display = CSSLayout::DisplayType::NoDisplay;

        // Return focus to the tab's editor
        auto doc = GetActiveDocument();
        if (doc && doc->IsRichDocument() && doc->richEdit) {
            doc->richEdit->SetFocus(true);
        } else if (doc && doc->textArea) {
            doc->textArea->SetFocus(true);
            // Clear search highlights
            doc->textArea->ClearHighlights();
        }

        InvalidateLayout();
        RequestRedraw();
    }

// ===== FACTORY FUNCTIONS =====

    static bool InitTextEditorWindow(std::shared_ptr<UltraCanvasTextEditor>& editor, const TextEditorConfig& cfg) {
        WindowConfig windowConfig;
        windowConfig.title = cfg.title;
        windowConfig.width = cfg.width;
        windowConfig.height = cfg.height;
        windowConfig.backgroundColor = UltraCanvasTheme::Current().dark ? Color(30, 30, 30) : Color(240, 240, 240);
        windowConfig.deleteOnClose = true;
        if (!editor->Create(windowConfig)) {
            return false;
        }
        editor->SetBackgroundColor(UltraCanvasTheme::Current().dark ? Color(30, 30, 30, 255) : Color(240, 240, 240, 255));
        editor->FollowTheme();
        // A window after the first (New Window, a tab dragged out) opens over
        // the editor it came from, on that editor's monitor - not where the
        // platform puts a new window. The first has none and is left alone.
        editor->CenterOnActiveWindow();
        editor->Show();
        return true;
    }

    std::shared_ptr<UltraCanvasTextEditor> CreateTextEditor(
            const TextEditorConfig& config)
    {
        auto editor = std::make_shared<UltraCanvasTextEditor>(config);
        if (!InitTextEditorWindow(editor, config)) {
            return nullptr;
        }
        return editor;
    }


    void UltraCanvasTextEditor::HandleDragEnter(const UCEvent& event) {
        isDragOverActive = true;
        RequestRedraw();
    }

    void UltraCanvasTextEditor::HandleDragOver(const UCEvent& event) {
        dragOverX = event.pointer.x;
        dragOverY = event.pointer.y;
        // Redraw to update the overlay position (drop indicator follows cursor)
        RequestRedraw();
    }

    void UltraCanvasTextEditor::HandleDragLeave(const UCEvent& event) {
        isDragOverActive = false;
        RequestRedraw();
    }

    void UltraCanvasTextEditor::HandleFileDrop(const UCEvent& event) {
        isDragOverActive = false;

        const auto& files = event.droppedFiles;
        if (files.empty()) {
            // Fallback: try parsing dragData as newline-separated paths
            if (!event.dragData.empty()) {
                std::istringstream stream(event.dragData);
                std::string line;
                while (std::getline(stream, line)) {
                    if (!line.empty() && line.back() == '\r') {
                        line.pop_back();
                    }
                    if (!line.empty()) {
                        OpenFile(line);
                    }
                }
            }
        } else {
            // Open each dropped file in a new tab
            for (const auto& filePath : files) {
                debugOutput << "Opening dropped file: " << filePath << std::endl;
                OpenFile(filePath);
            }
        }

        // Notify via callback
        if (onFileDrop) {
            onFileDrop(files.empty() ? std::vector<std::string>{event.dragData} : files);
        }

        RequestRedraw();
    }

    void UltraCanvasTextEditor::RenderDropOverlay(IRenderContext* ctx) {
        // Semi-transparent overlay covering the entire editor        
        int w = GetWidth();
        int h = GetHeight();
        ctx->PushState();
        // Dark translucent background
        ctx->SetFillPaint(Color(0, 0, 0, 100));
        ctx->FillRectangle(Rect2Dd(0, 0, w, h));

        // Central drop zone indicator
        int zoneMargin = 40;
        int zoneX = zoneMargin;
        int zoneY = zoneMargin;
        int zoneW = w - zoneMargin * 2;
        int zoneH = h - zoneMargin * 2;

        // Dashed border effect — draw corner brackets instead of full border
        // This gives a clean, modern "drop here" visual
        Color accentColor = isDarkTheme ? Color(100, 180, 255, 200) : Color(0, 120, 215, 200);
        ctx->SetStrokePaint(accentColor);
        ctx->SetStrokeWidth(3.0f);

        int bracketLen = 40; // Length of each corner bracket arm

        // Top-left corner
        ctx->DrawLine({zoneX, zoneY}, { zoneX + bracketLen, zoneY});
        ctx->DrawLine({zoneX, zoneY}, { zoneX, zoneY + bracketLen});

        // Top-right corner
        ctx->DrawLine({zoneX + zoneW, zoneY}, {zoneX + zoneW - bracketLen, zoneY});
        ctx->DrawLine({zoneX + zoneW, zoneY}, {zoneX + zoneW, zoneY + bracketLen});

        // Bottom-left corner
        ctx->DrawLine({zoneX, zoneY + zoneH}, {zoneX + bracketLen, zoneY + zoneH});
        ctx->DrawLine({zoneX, zoneY + zoneH}, {zoneX, zoneY + zoneH - bracketLen});

        // Bottom-right corner
        ctx->DrawLine({zoneX + zoneW, zoneY + zoneH}, {zoneX + zoneW - bracketLen, zoneY + zoneH});
        ctx->DrawLine({zoneX + zoneW, zoneY + zoneH}, {zoneX + zoneW, zoneY + zoneH - bracketLen});

        // Central icon — document/file icon using simple drawing
        int iconCenterX = w / 2;
        int iconCenterY = h / 2 - 20;
        int iconW = 40;
        int iconH = 50;

        // Document body
        ctx->SetFillPaint(accentColor);
        ctx->FillRectangle(Rect2Dd(iconCenterX - iconW / 2, iconCenterY - iconH / 2,
                        iconW, iconH));

        // Document fold corner (top-right triangle overlay)
        int foldSize = 12;
        Color bgColor = isDarkTheme ? Color(0, 0, 0, 100) : Color(0, 0, 0, 100);
        ctx->SetFillPaint(bgColor);
        // Approximate triangle with a small rectangle overlay at top-right
        ctx->FillRectangle(Rect2Dd(iconCenterX + iconW / 2 - foldSize,
                        iconCenterY - iconH / 2,
                        foldSize, foldSize));

        // Lines on document (simulate text)
        Color lineColor = isDarkTheme ? Color(30, 30, 30, 180) : Color(255, 255, 255, 180);
        ctx->SetFillPaint(lineColor);
        int lineY = iconCenterY - iconH / 2 + 18;
        for (int i = 0; i < 4; i++) {
            int lineW = (i == 3) ? iconW - 20 : iconW - 12;
            ctx->FillRectangle(Rect2Dd(iconCenterX - iconW / 2 + 6, lineY, lineW, 2));
            lineY += 8;
        }

        // "Drop files here" text
        Color textColor = isDarkTheme ? Color(200, 220, 255, 230) : Color(0, 80, 180, 230);
        ctx->SetTextPaint(textColor);
        ctx->SetFontWeight(FontWeight::Bold);
        ctx->SetFontSize(18.0f);

        std::string dropText = Tr("Drop files to open in new tabs");
        int textWidth = ctx->GetTextLineWidth(dropText);
        ctx->DrawText(dropText, {iconCenterX - textWidth / 2, iconCenterY + iconH / 2 + 16});

        // restore state
        ctx->PopState();
    }

    //  Recent Files Management Methods
    void UltraCanvasTextEditor::AddToRecentFiles(const std::string& filePath) {
        if (filePath.empty()) return;

        // Merge into the persisted list rather than overwriting it with this
        // window's snapshot: other windows and other UltraTexter processes share
        // recent_files.txt, and their entries (for example the file this
        // document was loaded from before a Save As) must survive.
        // The menubar submenu regenerates on next open via its lambda.
        recentFiles = configFile.AddRecentFile(filePath, config.maxRecentFiles);
    }

    void UltraCanvasTextEditor::RemoveFromRecentFiles(const std::string& filePath) {
        if (filePath.empty()) return;
        recentFiles = configFile.RemoveRecentFile(filePath);
    }

    void UltraCanvasTextEditor::ClearRecentFiles() {
        recentFiles.clear();
        configFile.ClearRecentFiles();
    }

    // Recent files are shown by file name only, which is ambiguous when the same
    // name exists in several folders — exactly what "Save As" into another
    // directory produces. Suffix the parent folder in that case so the original
    // file stays recognisable next to its copy.
    std::vector<std::string> UltraCanvasTextEditor::BuildRecentFileLabels(int count) const {
        count = std::min(count, static_cast<int>(recentFiles.size()));
        std::vector<std::string> labels;
        labels.reserve(static_cast<size_t>(std::max(count, 0)));

        std::map<std::string, int> nameCounts;
        for (int i = 0; i < count; i++) {
            nameCounts[PathToUtf8(PathFromUtf8(recentFiles[i]).filename())]++;
        }

        for (int i = 0; i < count; i++) {
            std::filesystem::path p(recentFiles[i]);
            std::string label = std::to_string(i + 1) + ". " + PathToUtf8(p.filename());
            if (nameCounts[PathToUtf8(p.filename())] > 1) {
                std::string folder = PathToUtf8(p.parent_path());
                if (!folder.empty()) {
                    label += "   [" + folder + "]";
                }
            }
            labels.push_back(std::move(label));
        }
        return labels;
    }

    void UltraCanvasTextEditor::ShowRecentFilesPopup() {
        auto* win = GetWindow();
        if (!win) return;

        // Lazy-create the popup menu (allocated once, reused)
        if (!recentFilesPopupMenu) {
            recentFilesPopupMenu = std::make_shared<UltraCanvasMenu>(
                "RecentFilesPopup", 0, 0, 300, 100);
            recentFilesPopupMenu->SetMenuType(MenuType::PopupMenu);
            MenuStyle popupStyle = recentFilesPopupMenu->GetStyle();
            popupStyle.maxWidth = 500;
            recentFilesPopupMenu->SetStyle(popupStyle);
        }

        // Clear and rebuild with current recent files
        RefreshRecentFiles();
        recentFilesPopupMenu->Clear();

        if (recentFiles.empty()) {
            MenuItemData emptyItem;
            emptyItem.type = MenuItemType::Action;
            emptyItem.label = Tr("(No recent files)");
            emptyItem.enabled = false;
            recentFilesPopupMenu->AddItem(emptyItem);
        } else {
            int displayCount = std::min(static_cast<int>(recentFiles.size()),
                                        config.maxRecentFiles);
            std::vector<std::string> labels = BuildRecentFileLabels(displayCount);
            for (int i = 0; i < displayCount; i++) {
                const std::string& fullPath = recentFiles[i];
                const std::string& label = labels[i];

                std::string iconPath = IsFileCurrentlyOpen(fullPath)
                    ? NormalizePath(GetResourcesDir() + "media/icons/texter/circle-empty.svg")
                    : std::string("-"); // "-" means empty icon (just reserve space)

                std::string pathCopy = fullPath;
                auto entry = MenuItemData::Action(label, iconPath, [this, pathCopy]() {
                    if (std::filesystem::exists(UltraCanvas::PathFromUtf8(pathCopy))) {
                        OpenDocumentFromPath(pathCopy);
                    } else {
                        RemoveFromRecentFiles(pathCopy);
                        debugOutput << "Recent file no longer exists: "
                                    << pathCopy << std::endl;
                    }
                });
                entry.tooltip = fullPath;
                recentFilesPopupMenu->AddItem(entry);
            }

            recentFilesPopupMenu->AddItem(MenuItemData::Separator());
            recentFilesPopupMenu->AddItem(
                MenuItemData::Action(Tr("Clear Recent Files"),
                    NormalizePath(GetResourcesDir() + "media/icons/texter/square-minus.svg"),
                    [this]() {
                        ClearRecentFiles();
                    }
                )
            );
        }

        // Below the toolbar button, or above it when there is no room below
        auto btn = toolbar->GetWidget("recent");
        if (!btn) return;

        recentFilesPopupMenu->OpenMenuAnchored(btn->GetBoundsInWindow(), *win,
                                               PopupElementSettings(), 1);
    }

    // (Re-)read the list shared with the other windows and UltraTexter
    // processes, so a menu about to be shown reflects what they opened since
    // this window started.
    void UltraCanvasTextEditor::RefreshRecentFiles() {
        recentFiles = configFile.LoadRecentFiles();

        // Trim to configured max
        if (static_cast<int>(recentFiles.size()) > config.maxRecentFiles) {
            recentFiles.resize(config.maxRecentFiles);
        }
    }

    bool UltraCanvasTextEditor::IsFileCurrentlyOpen(const std::string& filePath) const {
        // Recent-file entries are stored normalized while doc->filePath keeps the
        // spelling the dialog/command line handed over, so compare normalized.
        std::string normalized = TextEditorConfigFile::NormalizeRecentPath(filePath);
        for (const auto& doc : documents) {
            if (!doc || doc->filePath.empty()) continue;
            if (doc->filePath == filePath) return true;
            if (TextEditorConfigFile::NormalizeRecentPath(doc->filePath) == normalized) return true;
        }
        return false;
    }

// -------------------------------------------------------------------------
// 4c: Config File Load/Save
// -------------------------------------------------------------------------


    void UltraCanvasTextEditor::LoadConfig() {
        configFile.Load();

        // Apply loaded settings to TextEditorConfig
        config.showLineNumbers = configFile.GetBool("showLineNumbers", config.showLineNumbers);
        config.wordWrap = configFile.GetBool("wordWrap", config.wordWrap);
        config.showHiddenCharacters = configFile.GetBool("showHiddenCharacters", config.showHiddenCharacters);
        config.documentPageLayout = configFile.GetBool("documentPageLayout", config.documentPageLayout);
        config.documentNavigator = configFile.GetBool("documentNavigator", config.documentNavigator);
        config.defaultFontSize = configFile.GetInt("defaultFontSize", config.defaultFontSize);
        config.fontZoomPercent = configFile.GetInt("fontZoomPercent", 100);
        config.pageZoomFit = configFile.GetString("pageZoomFit", "");
        // config.maxRecentFiles = configFile.GetInt("maxRecentFiles", config.maxRecentFiles);
        config.enableAutosave = configFile.GetBool("enableAutosave", config.enableAutosave);
        config.autosaveIntervalSeconds = configFile.GetInt("autosaveInterval", config.autosaveIntervalSeconds);
        config.defaultLanguage = configFile.GetString("defaultLanguage", config.defaultLanguage);
        config.showToolbar = configFile.GetBool("showToolbar", config.showToolbar);
        config.showMarkdownToolbar = configFile.GetBool("showMarkdownToolbar", config.showMarkdownToolbar);
        config.spellCheckEnabled = configFile.GetBool("spellCheck", config.spellCheckEnabled);
        config.spellCheckLanguage = configFile.GetString("spellCheckLanguage", config.spellCheckLanguage);
        config.spellCheckAutoLanguage = configFile.GetBool("spellCheckAutoLanguage", config.spellCheckAutoLanguage);
        config.spellAutoCorrect = configFile.GetBool("spellAutoCorrect", config.spellAutoCorrect);
        config.darkDocumentBackground = configFile.GetString("darkDocumentBackground", config.darkDocumentBackground);
        config.tabListOrder = configFile.GetString("tabListOrder", config.tabListOrder);
    }

    void UltraCanvasTextEditor::SaveConfig() {
        configFile.SetBool("showLineNumbers", config.showLineNumbers);
        configFile.SetBool("wordWrap", config.wordWrap);
        configFile.SetBool("showHiddenCharacters", config.showHiddenCharacters);
        configFile.SetBool("documentPageLayout", config.documentPageLayout);
        configFile.SetBool("documentNavigator", config.documentNavigator);
        configFile.SetInt("defaultFontSize", config.defaultFontSize);
        configFile.SetInt("fontZoomPercent", config.fontZoomPercent);
        configFile.SetString("pageZoomFit", config.pageZoomFit);
        // configFile.SetInt("maxRecentFiles", config.maxRecentFiles);
        configFile.SetBool("enableAutosave", config.enableAutosave);
        configFile.SetInt("autosaveInterval", config.autosaveIntervalSeconds);
        configFile.SetString("defaultLanguage", config.defaultLanguage);
        configFile.SetBool("showToolbar", config.showToolbar);
        configFile.SetBool("showMarkdownToolbar", config.showMarkdownToolbar);
        configFile.SetBool("spellCheck", config.spellCheckEnabled);
        configFile.SetString("spellCheckLanguage", config.spellCheckLanguage);
        configFile.SetBool("spellCheckAutoLanguage", config.spellCheckAutoLanguage);
        configFile.SetBool("spellAutoCorrect", config.spellAutoCorrect);
        configFile.SetString("darkDocumentBackground", config.darkDocumentBackground);
        configFile.SetString("tabListOrder", config.tabListOrder);
        configFile.Save();
    }

// -------------------------------------------------------------------------
// 4d: Session Save/Restore
// -------------------------------------------------------------------------

    void UltraCanvasTextEditor::SaveSession() {
        std::vector<TextEditorConfigFile::SessionDocument> entries;
        int activeAmongSaved = 0;

        for (size_t i = 0; i < documents.size(); i++) {
            const auto& doc = documents[i];
            if (!doc) continue;

            // Skip untouched empty unsaved tabs — nothing to restore
            if (doc->filePath.empty() && doc->autosaveBackupPath.empty()) {
                continue;
            }

            TextEditorConfigFile::SessionDocument entry;
            entry.filePath    = doc->filePath;
            entry.displayName = doc->filePath.empty() ? doc->fileName : std::string();
            // Only persist a backup reference when it will actually be meaningful
            // on restore (i.e. the document has content the user hasn't saved to disk).
            if (doc->isModified && !doc->autosaveBackupPath.empty()) {
                entry.backupPath = doc->autosaveBackupPath;
            } else if (doc->filePath.empty() && !doc->autosaveBackupPath.empty()) {
                // Unsaved tab with a backup (e.g. recovered) — always carry it forward
                entry.backupPath = doc->autosaveBackupPath;
            }
            entry.language    = doc->language;
            entry.encoding    = doc->encoding;
            entry.eolType     = static_cast<int>(doc->eolType);
            entry.isNewFile   = doc->isNewFile;
            entry.wasModified = doc->isModified;

            if (static_cast<int>(i) == activeDocumentIndex) {
                activeAmongSaved = static_cast<int>(entries.size());
            }
            entries.push_back(std::move(entry));
        }

        configFile.SaveSession(entries, activeAmongSaved);
    }

    void UltraCanvasTextEditor::UpdateMarkdownToolbarState() {
        if (!markdownToolbar || !markdownToolbar->IsVisible()) return;

        auto setChecked = [&](const std::string& id, bool checked) {
            auto btn = std::dynamic_pointer_cast<UltraCanvasButton>(markdownToolbar->GetWidget(id));
            if (btn) btn->SetPressed(checked);
        };
        auto setHeadingChecked = [&](const std::string& id, bool checked) {
            if (!headingSubToolbar) return;
            auto btn = std::dynamic_pointer_cast<UltraCanvasButton>(headingSubToolbar->GetWidget(id));
            if (btn) btn->SetPressed(checked);
        };

        // A word-processing tab reads its state off the document instead of
        // re-detecting markup, and reports Mixed as not-pressed: a selection
        // spanning bold and plain text is neither.
        if (auto* rich = GetActiveRichEdit()) {
            const RichCharFormatState format = rich->GetFormatState();
            setChecked("md-bold", RichCharFormatState::IsOn(format.bold));
            setChecked("md-italic", RichCharFormatState::IsOn(format.italic));
            setChecked("md-superscript", RichCharFormatState::IsOn(format.superscript));
            setChecked("md-subscript", RichCharFormatState::IsOn(format.subscript));

            const RichBlockType blockType = rich->GetCurrentBlockType();
            const RichDocPosition caret = rich->GetEditor().GetCaret();
            bool ordered = false, checklist = false;
            if (blockType == RichBlockType::ListItem
                && caret.blockIndex >= 0
                && caret.blockIndex < rich->GetEditor().GetBlockCount()) {
                ordered = rich->GetEditor().GetBlock(caret.blockIndex).orderedList;
                checklist = rich->GetEditor().GetBlock(caret.blockIndex).checkbox;
            }
            setChecked("md-ul", blockType == RichBlockType::ListItem && !ordered && !checklist);
            setChecked("md-ol", blockType == RichBlockType::ListItem && ordered);
            setChecked("md-checklist", checklist);
            setChecked("md-quote", blockType == RichBlockType::BlockQuote);

            const int level = rich->GetCurrentHeadingLevel();
            setHeadingChecked("md-h1", level == 1);
            setHeadingChecked("md-h2", level == 2);
            setHeadingChecked("md-h3", level == 3);
            setHeadingChecked("md-h4", level == 4);
            setHeadingChecked("md-h5", level == 5);
            return;
        }

        auto doc = GetActiveDocument();
        if (!doc || !doc->textArea) return;

        int lineIdx = doc->textArea->GetCursorPosition().lineIndex;
        if (lineIdx < 0 || lineIdx >= doc->textArea->GetLineCount()) return;

        std::string rawLine = doc->textArea->GetLine(lineIdx);

        // Strip leading whitespace
        int pos = 0;
        while (pos < static_cast<int>(rawLine.size()) &&
               (rawLine[pos] == ' ' || rawLine[pos] == '\t')) pos++;
        std::string trimmed = rawLine.substr(pos);

        // Detect line-level formatting
        bool isUnorderedList = false;
        bool isOrderedList = false;
        bool isChecklist = false;
        bool isBlockquote = false;
        bool isH1 = false, isH2 = false, isH3 = false, isH4 = false, isH5 = false;

        // Blockquote
        if (!trimmed.empty() && trimmed[0] == '>') {
            isBlockquote = true;
        }
            // Checklist: "- [ ] " or "- [x] " or "- [X] "
        else if (trimmed.size() >= 6 &&
                 (trimmed[0] == '-' || trimmed[0] == '*' || trimmed[0] == '+') &&
                 trimmed[1] == ' ' && trimmed[2] == '[' &&
                 (trimmed[3] == ' ' || trimmed[3] == 'x' || trimmed[3] == 'X') &&
                 trimmed[4] == ']' && trimmed[5] == ' ') {
            isChecklist = true;
        }
            // Unordered list
        else if (trimmed.size() >= 2 &&
                 (trimmed[0] == '-' || trimmed[0] == '*' || trimmed[0] == '+') &&
                 trimmed[1] == ' ') {
            isUnorderedList = true;
        }
            // Ordered list
        else {
            int p = 0;
            while (p < static_cast<int>(trimmed.size()) &&
                   std::isdigit(static_cast<unsigned char>(trimmed[p]))) p++;
            if (p > 0 && p < static_cast<int>(trimmed.size()) &&
                (trimmed[p] == '.' || trimmed[p] == ')') &&
                p + 1 < static_cast<int>(trimmed.size()) && trimmed[p + 1] == ' ') {
                isOrderedList = true;
            }
        }

        // Heading detection
        if (!trimmed.empty() && trimmed[0] == '#') {
            int level = 0;
            while (level < static_cast<int>(trimmed.size()) && trimmed[level] == '#') level++;
            if (level <= 5 && level < static_cast<int>(trimmed.size()) && trimmed[level] == ' ') {
                switch (level) {
                    case 1: isH1 = true; break;
                    case 2: isH2 = true; break;
                    case 3: isH3 = true; break;
                    case 4: isH4 = true; break;
                    case 5: isH5 = true; break;
                }
            }
        }

        // Detect inline formatting around cursor (single-line check)
        // Check if cursor is inside **bold**, *italic*, ~~strike~~, ^sup^, ~sub~
        bool isBold = false, isItalic = false, isSuperscript = false, isSubscript = false;
        {
            int col = doc->textArea->GetCursorPosition().columnIndex;
            // Simple heuristic: scan from line start for paired markers
            // that enclose the cursor column
            auto checkWrap = [&](const std::string& marker, int& mPos, bool& flag) {
                mPos = 0;
                std::string content = rawLine;
                size_t searchFrom = 0;
                while (true) {
                    size_t openPos = content.find(marker, searchFrom);
                    if (openPos == std::string::npos) break;
                    size_t closePos = content.find(marker, openPos + marker.size());
                    if (closePos == std::string::npos) break;
                    // Convert byte positions to approximate codepoint positions
                    // (for ASCII markers this is 1:1)
                    int openCol = static_cast<int>(openPos);
                    int closeCol = static_cast<int>(closePos + marker.size());
                    if (col > openCol && col < closeCol) {
                        flag = true;
                        return;
                    }
                    searchFrom = closePos + marker.size();
                }
            };
            int dummy = 0;
            checkWrap("**", dummy, isBold);
            if (!isBold) checkWrap("__", dummy, isBold);
            // Only check single * if not already bold
            if (!isBold) {
                // Check *italic* but skip **bold**
                size_t searchFrom = 0;
                while (true) {
                    size_t p = rawLine.find('*', searchFrom);
                    if (p == std::string::npos) break;
                    // Skip ** pairs
                    if (p + 1 < rawLine.size() && rawLine[p + 1] == '*') {
                        // Find closing **
                        size_t cl = rawLine.find("**", p + 2);
                        searchFrom = (cl != std::string::npos) ? cl + 2 : p + 2;
                        continue;
                    }
                    // Single * — find closing
                    size_t cl = rawLine.find('*', p + 1);
                    if (cl == std::string::npos) break;
                    if (cl + 1 < rawLine.size() && rawLine[cl + 1] == '*') {
                        searchFrom = cl + 1;
                        continue;
                    }
                    if (col > static_cast<int>(p) && col < static_cast<int>(cl + 1)) {
                        isItalic = true;
                        break;
                    }
                    searchFrom = cl + 1;
                }
            }
            checkWrap("^", dummy, isSuperscript);
            checkWrap("~", dummy, isSubscript);
        }

        // Update toolbar button states
        setChecked("md-bold", isBold);
        setChecked("md-italic", isItalic);
        setChecked("md-superscript", isSuperscript);
        setChecked("md-subscript", isSubscript);
        setChecked("md-ul", isUnorderedList);
        setChecked("md-ol", isOrderedList);
        setChecked("md-checklist", isChecklist);
        setChecked("md-quote", isBlockquote);

        // Update heading sub-toolbar
        setHeadingChecked("md-h1", isH1);
        setHeadingChecked("md-h2", isH2);
        setHeadingChecked("md-h3", isH3);
        setHeadingChecked("md-h4", isH4);
        setHeadingChecked("md-h5", isH5);
    }
} // namespace UltraCanvas
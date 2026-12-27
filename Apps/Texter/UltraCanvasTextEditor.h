// Apps/Texter/UltraCanvasTextEditor.h
// Complete text editor application with multi-file tabs, autosave, and enhanced features
// Version: 2.12.0 - TextEditorConfig::spellAutoCorrect: misspelled words corrected while typing;
//                   Spelling Suggestions (F7)
// Version: 2.11.0 - TextEditorConfig::tabListOrder, SetTabListOrder, BuildTabListOrderMenuItems
//                   (View > Tab List Order: the order of the tab bar's drop-down list);
//                   onSharedSettingsChanged and ApplySharedSettings, so the tab list order and
//                   the dark document background reach every open window at once
// Version: 2.10.0 - LineCountOf: how many lines the tab holding a file has (a host that handed
//                   Texter a file asks it - MobilePC's emulator test)
// Version: 2.9.3 - ScreenPointFromEvent and ContentContainsScreenPoint: where a dragged-out tab
//                  was let go, in the screen's own units, and whether that is over this window
// Version: 2.9.2 - ToggleTheme sets the application's own look, not Appearance.conf
// Version: 2.9.1 - Go to Line is the library's UltraCanvasGoToLineDialog (Texter's dialogs file is gone)
// Version: 2.9.0 - the navigator beside a word-processing document (View > Navigator, F5):
//                  TextEditorConfig::documentNavigator, DocumentTab::navigator, ApplyNavigator
// Version: 2.8.0 - OpenDocumentFromPath asks for a protected document's password; DocumentTab::password
// Version: 2.7.0 - darkDocumentBackground, SetDarkDocumentBackground, ApplyDocumentLook
// Version: 2.6.0 - the status bar's spelling indicator: UpdateSpellLanguageIndicator, ShowSpellLanguageMenu
// Version: 2.5.0 - the look is the framework theme's (the desktop's, Appearance.conf over it): ApplyDarkTheme / ApplyLightTheme,
//                  TextEditorConfig::darkTheme, onThemeChanged and CreateDarkTextEditor retired; ToggleTheme writes Appearance.conf
// Version: 2.4.0 - HasOpenFile: whether a file is open in one of this window's
//                  tabs, so a file handed over by a second start is not
//                  opened twice across windows
// Version: 2.3.0 - DialogFileFilters: the Word Processing filter is FileLoader's text document types
// Version: 2.2.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#pragma once

#include "UltraCanvasWindow.h"
#include "UltraCrypt/UltraCryptCore.h"   // UltraCryptSecureBuffer: a protected document's password
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasTextEditorHelpers.h"
#include "UltraCanvasGoToLineDialog.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasTextEditorConfig.h"
#include "UltraCanvasEncoding.h"
#include "UltraCanvasSearchBar.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasDocumentNavigator.h"
#include "Plugins/Documents/UltraCanvasPDFView.h"
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <chrono>
#include <map>
#include <cstdint>
#include <thread>
#include <atomic>
#include <mutex>

namespace UltraCanvas {

// Forward declarations
    class UltraCanvasTextEditor;

/**
 * @brief A New-from-Template entry shown in File > New from Template.
 * Creates a new document pre-filled with boilerplate in the right language.
 */
    struct DocumentTemplate {
        std::string name;       // Label shown in the menu, e.g. "SVG (vector graphics)"
        std::string language;   // Syntax highlighter language name, e.g. "SVG"
        std::string extension;  // Default extension used for the tab name, e.g. "svg"
        std::string content;    // Template body
    };

    std::vector<DocumentTemplate> DefaultDocumentTemplates();

/**
 * @brief Configuration options for the text editor application
 */
    struct TextEditorConfig {
        // Window settings
        std::string title = "Ultra Text Editor";
        int width = 1024;
        int height = 768;

        // Feature toggles
        bool showMenuBar = true;
        bool showToolbar = true;
        bool showStatusBar = true;
        bool showLineNumbers = true;
        bool showMarkdownToolbar = true;
        bool enableAutosave = true;

        bool showRecentFiles = true;       // Show Recent Files submenu in File menu
        int maxRecentFiles = 30;           // Max files shown in Recent Files submenu (configurable)


        // Editor settings
        std::string defaultLanguage = "Plain Text";
        bool wordWrap = true;
        // Spaces, tabs and line ends drawn as faint marks in text tabs.
        bool showHiddenCharacters = false;
        // Word-processing documents shown on their pages (headers, footers,
        // page breaks) rather than as one column.
        bool documentPageLayout = true;
        // The navigator (headings, tables, pictures, comments) at the left of
        // a word-processing document (View > Navigator, F5).
        bool documentNavigator = false;
        // The text tabs' background while the look is dark (View > Dark Mode:
        // Document Background): "dark", "white" or "lightgray". Light text on
        // black is not for everyone, and the window around it can still be dark.
        std::string darkDocumentBackground = "dark";
        // The order of the tabs in the drop-down list left of the tab bar
        // (View > Tab List Order): "recent" (the tab used last first),
        // "tabs" (as they stand in the bar) or "alphabetical".
        std::string tabListOrder = "recent";
        std::string defaultEncoding = "UTF-8";

        // Spell checking. Off until the user asks for it, so a launch without
        // it never pays for loading a backend and a dictionary.
        bool spellCheckEnabled = false;
        std::string spellCheckLanguage = "";   // empty = detect from the locale
        // Switch the dictionary when most words of the document being edited
        // are flagged and another installed language fits it (fewer than 15%
        // flagged) - the text is evidently in that language.
        bool spellCheckAutoLanguage = true;
        // Replace a misspelled word once it has been typed when there is no
        // doubt what was meant (SpellAutoCorrectOptions). In prose only -
        // plain text, Markdown, word-processing documents - and while checking
        // is on.
        bool spellAutoCorrect = false;

        const std::vector<int> fontZoomPercents = {50,65,80,90,100,110,125,150,175,200};
        int fontZoomPercent = 100;
        // A word-processing tab's zoom following the window in page view:
        // "width" (the page fills the width), "page" (the whole page in
        // view), or empty for fontZoomPercent.
        std::string pageZoomFit;
        float defaultFontSize = 10.0;

        // Autosave settings
        int autosaveIntervalSeconds = 60;  // Autosave every 60 seconds
        std::string autosaveDirectory = "";  // Empty = use system temp directory

        // File filters for Open/Save dialogs. The "Word Processing" entry is
        // a place: a dialog shows FileLoader's text document types there -
        // what LoadTextDocument reads when opening, ODT and DOCX
        // (SaveTextDocument) when saving.
        std::vector<FileFilter> fileFilters = {
                FileFilter("All Files", "*"),
                FileFilter("Text Files", {"txt", "log", "md", "ini", "cfg"}),
                FileFilter("Source Code", {"cpp", "c", "h", "hpp", "cc", "cxx", "py", "js", "ts", "java", "cs", "go", "rs", "pas", "pp"}),
                FileFilter("Web Files", {"html", "htm", "css", "xml", "json"}),
                FileFilter("Data / Config", {"json", "jsonc", "json5", "geojson", "webmanifest", "xml", "xsd", "xsl", "xslt", "yaml", "yml", "toml", "ini", "cfg", "pom", "rss", "atom", "kml"}),
                FileFilter("Vector Graphics (Text)", std::vector<std::string>{"svg", "svgz"}),
                FileFilter("PDF Documents", std::vector<std::string>{"pdf"}),
                FileFilter("Word Processing", std::vector<std::string>{"odt", "docx", "doc"}),
                FileFilter("Script Files", {"sh", "bash", "bat", "cmd", "ps1"})
        };

        // Templates available from File > New from Template
        std::vector<DocumentTemplate> documentTemplates = DefaultDocumentTemplates();
    };

/**
 * @brief Data structure for each open file/document
 */
    enum class DocumentKind {
        Text,         // Backed by textArea (normal editor flow)
        Pdf,          // Backed by pdfView (read-only display + page ops + save)
        RichDocument, // Backed by richEdit (WYSIWYG word processing: .odt/.docx/.doc)
    };

/**
 * @brief A formatting action a toolbar button asks for.
 *
 * The same button means two different things depending on the tab it acts on:
 * in a Markdown tab it inserts markup into the text, in a word-processing tab
 * it applies the format to the rich document. UltraCanvasTextEditor::ApplyFormatCommand
 * is the one place that decides which.
 */
    enum class FormatCommand {
        Bold, Italic, Superscript, Subscript,
        BulletList, NumberedList, Checklist,
        Quote, CodeBlock, Table, Link, Image,
        Heading1, Heading2, Heading3, Heading4, Heading5,
    };

    struct DocumentTab {
        int documentId;                    // Stable unique ID (survives index shifts)
        std::string filePath;              // Full file path (empty for new/unsaved files)
        std::string fileName;              // Display name
        std::shared_ptr<UltraCanvasTextArea> textArea;  // Text editor component
        // CSS-flex tab content: contentBox (column) holds [searchBar(when active), editorArea];
        // editorArea (column) holds the textArea (flex-grow) with the markdown toolbar overlaid
        // at its left. searchBar/markdownToolbar are shared singletons re-parented on tab switch.
        std::shared_ptr<UltraCanvasContainer> contentBox;
        std::shared_ptr<UltraCanvasContainer> editorArea;
        // For Pdf documents the tab swaps in this widget in place of textArea
        // via tabContainer->SetTabContent. textArea is left allocated but
        // detached from the tab so the rest of the editor's null-checked
        // textArea accesses still work without changes.
        std::shared_ptr<UltraCanvas::UltraCanvasPDFView> pdfView;
        // Word-processing documents (.odt/.docx/.doc) swap in this element the
        // same way, and are edited as themselves rather than as Markdown: the
        // UCRichDocument the reader produced is handed straight to the editor
        // and handed straight back to the writer on save, so a run's font,
        // size and colour survive a round trip instead of being flattened to
        // whatever Markdown can spell.
        std::shared_ptr<UltraCanvasRichTextEdit> richEdit;
        // Its navigator, at the editor area's left while View > Navigator is on.
        std::shared_ptr<UltraCanvas::UltraCanvasDocumentNavigator> navigator;
        DocumentKind kind = DocumentKind::Text;
        std::string language;              // Syntax highlighting language
        // Set once the language is settled by more than a guess - picked from
        // the status bar, or given by a template or a recovered backup. Until
        // then, text pasted into the still-empty tab picks the language.
        bool languageChosen = false;
        bool isSaved;                      // Has unsaved changes
        bool isModified;                   // Has unsaved changes
        bool isNewFile;                    // Never been saved
        std::string autosaveBackupPath;    // Path to autosave backup
        std::chrono::steady_clock::time_point lastSaveTime;  // Last save timestamp
        std::chrono::steady_clock::time_point lastModifiedTime;  // Last edit timestamp

        std::string encoding;                  // iconv encoding name (e.g. "UTF-8", "CP1251")
        std::vector<uint8_t> originalRawBytes; // Raw file bytes for re-encoding on manual change
        bool hasBOM;                           // Whether the file had a BOM

        // Set when the tab's content is written out as a word-processing
        // package. A tab opened from .odt/.docx/.doc is a RichDocument tab and
        // saves losslessly; a Markdown tab saved to one of those extensions
        // keeps its text and converts on every save.
        bool isWordDocument = false;
        // The password a protected document was opened with (a .docx, .odt or
        // deck), kept while the tab is open so that saving it again as .docx
        // keeps it protected - never written anywhere. Empty when it has none.
        std::shared_ptr<UltraCryptSecureBuffer> password;
        LineEndingType eolType = UltraCanvasTextArea::GetSystemDefaultLineEnding(); // Line ending type

        // Hash of the in-memory content (UltraCanvasTextArea::GetText) at the last
        // saved/loaded clean state. Used to re-derive the modified flag on every
        // edit, so that undoing/redoing back to the saved content clears the
        // "unsaved" status (and vice-versa).
        size_t savedContentHash = 0;

        DocumentTab()
                : documentId(-1)
                , isModified(false)
                , isSaved(false)
                , isNewFile(true)
                , encoding("UTF-8")
                , hasBOM(false)
                , lastSaveTime(std::chrono::steady_clock::now())
                , lastModifiedTime(std::chrono::steady_clock::now())
        {}

        bool IsPdf() const { return kind == DocumentKind::Pdf; }
        bool IsRichDocument() const { return kind == DocumentKind::RichDocument; }
    };

/**
 * @brief Autosave manager for crash recovery
 */
    class AutosaveManager {
    private:
        std::string autosaveDirectory;
        bool enabled;
        int intervalSeconds;
        std::chrono::steady_clock::time_point lastAutosaveTime;

    public:
        AutosaveManager()
                : enabled(true)
                , intervalSeconds(60)
                , lastAutosaveTime(std::chrono::steady_clock::now())
        {}

        void SetEnabled(bool enable) { enabled = enable; }
        bool IsEnabled() const { return enabled; }

        void SetInterval(int seconds) { intervalSeconds = seconds; }
        int GetInterval() const { return intervalSeconds; }

        void SetDirectory(const std::string& dir) { autosaveDirectory = dir; }
        std::string GetDirectory() const;

        bool ShouldAutosave() const;
        void ResetTimer() { lastAutosaveTime = std::chrono::steady_clock::now(); }
        std::string CreateBackupPath(const std::string& originalPath, int tabIndex);
        bool SaveBackup(const std::string& backupPath, const std::string& content,
                        const std::string& originalPath = "",
                        const std::string& encoding = "",
                        const std::string& language = "");
        bool LoadBackup(const std::string& backupPath, std::string& content,
                        std::string& originalPath, std::string& encoding,
                        std::string& language);
        void DeleteBackup(const std::string& backupPath);
        std::vector<std::string> FindExistingBackups();
        void CleanupOldBackups(int maxAgeHours = 24);
    };

/**
 * @brief Complete multi-file text editor application component
 *
 * This component provides a full-featured text editor with:
 * - Multi-file tabs with "+" button for new files
 * - Tab badges showing modified state
 * - Menu bar (File, Edit, View, Info)
 * - Optional toolbar
 * - Syntax-highlighted text area
 * - Status bar (line:col, encoding, syntax, selection)
 * - Full undo/redo support
 * - Autosave and crash recovery
 * - Theme switching (dark/light)
 * - Font size adjustment
 *
 * @example
 * auto editor = CreateTextEditor("MyEditor", 0, 0, 1024, 768);
 * editor->OpenFile("/path/to/file.cpp");
 * window->AddChild(editor);
 */
    class UltraCanvasTextEditor : public UltraCanvasWindow {
    private:
        // ===== CONFIGURATION =====
        TextEditorConfig config;
        bool isDarkTheme;                 // the current theme's flag
        int themeChangeHandler = 0;       // UltraCanvasTheme change handler: the look follows the theme

        // ===== UI COMPONENTS =====
        std::shared_ptr<UltraCanvasMenu> menuBar;
        std::shared_ptr<UltraCanvasContainer> toolbarContainer;  // HBox wrapper for both toolbars
        std::shared_ptr<UltraCanvasToolbar> toolbar;
        std::shared_ptr<UltraCanvasToolbar> markdownToolbar;
        std::shared_ptr<UltraCanvasTabbedContainer> tabContainer;
        std::shared_ptr<UltraCanvasContainer> statusBarContainer;  // flex-row wrapper for status controls
        std::shared_ptr<UltraCanvasLabel> statusLabel;
        std::shared_ptr<UltraCanvasDropdown> languageDropdown;
        std::shared_ptr<UltraCanvasDropdown> encodingDropdown;
        std::shared_ptr<UltraCanvasDropdown> eolDropdown;
        std::shared_ptr<UltraCanvasDropdown> zoomDropdown;
        // Which dictionary the active document is spell checked against
        // ("Spelling: English (United States)", or "off"); a click opens the
        // Spelling menu. Hidden for a tab that is never checked (hex, PDF).
        std::shared_ptr<UltraCanvasButton> spellLanguageButton;
        std::shared_ptr<UltraCanvasMenu> spellLanguageMenu;

        // ===== TAB CONTEXT MENU =====
        std::shared_ptr<UltraCanvasMenu> tabContextMenu;

        // ===== EDITOR CONTEXT MENU =====
        // Right-click inside the text: spell suggestions when the click landed
        // on a flagged word, then the usual edit commands.
        std::shared_ptr<UltraCanvasMenu> editorContextMenu;

        // ===== RECENT FILES TOOLBAR POPUP =====
        std::shared_ptr<UltraCanvasMenu> recentFilesPopupMenu;

        // ===== HEADING SUB-TOOLBAR =====
        std::shared_ptr<UltraCanvasToolbar> headingSubToolbar;

        // ===== DIALOGS =====
        // ===== INLINE SEARCH/REPLACE BAR =====
        std::shared_ptr<UltraCanvasSearchBar> searchBar;
        static constexpr int searchBarHeight = 32; // single-row height; doubles for replace mode

        void SetupSearchBar();
        void ShowSearchBar(SearchBarMode mode);
        void HideSearchBar();

        std::shared_ptr<UltraCanvasGoToLineDialog> goToLineDialog;
        std::shared_ptr<UltraCanvasModalDialog> aboutDialog;
        std::shared_ptr<UltraCanvasModalDialog> fileStatsDialog;

        // ===== DOCUMENT MANAGEMENT =====
        std::vector<std::shared_ptr<DocumentTab>> documents;
        int activeDocumentIndex;
        int nextDocumentId;             // Auto-incremented stable ID counter
        bool isDocumentClosing;

        // ===== AUTOSAVE SYSTEM =====
        AutosaveManager autosaveManager;
        bool hasCheckedForBackups;
        std::vector<std::string> pendingOrphanBackups;  // Phase-1 → Phase-2 handoff

        // ===== RECENT FILES =====
        std::vector<std::string> recentFiles;      // Ordered list (newest first)
        TextEditorConfigFile configFile;           // Persistent config file manager

        // Recent files methods
        void AddToRecentFiles(const std::string& filePath);
        void RemoveFromRecentFiles(const std::string& filePath);
        void ClearRecentFiles();
        void RefreshRecentFiles();     // re-read the list shared with other windows
        void ShowRecentFilesPopup();
        // Menu labels for the first `count` entries, disambiguated by folder
        // when several entries share the same file name.
        std::vector<std::string> BuildRecentFileLabels(int count) const;
        bool IsFileCurrentlyOpen(const std::string& filePath) const;

        // Config file methods
        void LoadConfig();
        void SaveConfig();

        // Shared search history across Find/Replace dialog instances
        std::vector<std::string> searchHistory;
        std::vector<std::string> replaceHistory;

//        RecentFilesManager recentFilesManager;
        std::string lastOpenedDirectory;

        // ===== LAYOUT =====
        int menuBarHeight;
        int toolbarHeight;
        int markdownToolbarWidth;
        int statusBarHeight;
        int tabBarHeight;

        // ===== SETUP METHODS =====
        void SetupMenuBar();
        void SetupToolbar();
        void SetupMarkdownToolbar();
        void SetupTabContainer();
        void SetupTabContextMenu();
        void SetupStatusBar();
        void SetupLayout();

        // ===== MARKDOWN TOOLBAR =====
        void UpdateMarkdownToolbarVisibility();
        // Bold, italic and the like: for the selected text or the word at the
        // caret, or off again. Only an empty line gets the sample text.
        void ToggleMarkdownInline(MarkdownInlineFormat format, const std::string& sampleText);
        // The selected text or the word at the caret becomes the title.
        void InsertMarkdownLink();
        void InsertMarkdownTable();
        // Lists, quote and headings are formats of whole lines: switched on, or
        // off again, for every selected line or the caret's. Only an empty line
        // gets the sample text, selected to be typed over.
        void ToggleMarkdownLine(MarkdownLineFormat format, const std::string& sampleText);
        bool IsMarkdownMode() const;
        // Routes a toolbar button to the markdown text of a Markdown tab or to
        // the rich document of a word-processing tab.
        void ApplyFormatCommand(FormatCommand command);

        // ===== DOCUMENT MANAGEMENT =====
        int CreateNewDocument(const std::string& fileName = "");
        int CreateDocumentFromTemplate(const DocumentTemplate& tpl);
        // A password-protected document or deck asks for its password first
        // (UltraCanvasFileLoader::RequestDocumentPassword) and opens once it
        // is given: -1 is returned meanwhile. `password` opens it directly.
        int OpenDocumentFromPath(const std::string& filePath, const std::string& password = std::string());
        void CloseDocument(int index);
        void SwitchToDocument(int index);
        DocumentTab* GetActiveDocument();
        const DocumentTab* GetActiveDocument() const;
        // The WYSIWYG editor of the active tab, or null when the active tab is
        // not a word-processing document.
        UltraCanvasRichTextEdit* GetActiveRichEdit() const;
        // The active tab's rich editor with the search bar's case/whole-word
        // options applied, or null when the tab is not a word-processing one.
        UltraCanvasRichTextEdit* RichSearchTarget(bool caseSensitive, bool wholeWord);
        void UpdateRichMatchCount(UltraCanvasRichTextEdit* rich, const std::string& text);
        int FindDocumentIndexById(int documentId) const;
        // The tab showing `filePath` (compared normalized), or -1.
        int FindDocumentIndexByPath(const std::string& filePath) const;
        void SetDocumentModified(int index, bool modified);
        // Record the current content as the clean baseline (call after load/save).
        void CaptureSavedContentBaseline(DocumentTab* doc);
        // Re-derive the modified flag by comparing the given content to the saved
        // baseline; updates the toolbar save icon and tab status marker.
        void RefreshModifiedStateFromContent(int index, const std::string& currentContent);
        void UpdateTabTitle(int index);
        void UpdateTabBadge(int index);

        // ===== FILE OPERATIONS =====
        // Writes the active rich document to filePath. Word-processing targets
        // save the document itself; text targets serialise it first.
        bool SaveRichDocumentAs(int docIndex, const std::string& filePath,
                                const std::string& targetExtension);
        bool LoadFileIntoDocument(int docIndex, const std::string& filePath);
        // Convert the tab at docIndex into a PDF tab and load the file.
        // Swaps in a UltraCanvasPDFView via tabContainer->SetTabContent.
        bool LoadPDFIntoDocument(int docIndex, const std::string& filePath);
        // Load a word-processing document (.odt/.docx) as editable Markdown.
        // Legacy .doc shows a convert-to-.docx message; a corrupt package
        // falls back to LoadFileIntoDocument (hex view).
        bool LoadWordIntoDocument(int docIndex, const std::string& filePath,
                                  const std::string& password = std::string());
        bool SaveDocument(int docIndex);
        bool SaveDocumentAs(int docIndex, const std::string& filePath);
        // Why the last SaveDocument / SaveDocumentAs returned false (the
        // system's reason when the file could not be opened or written);
        // empty after a save that worked.
        std::string lastSaveError;
        // Saves a document that has a file path. When that fails it says why
        // and offers the Save dialog for the document, again after each
        // failed attempt; onDone(true) once it is saved, false when the user
        // cancels.
        void SaveOrOfferSaveAs(int docIndex, std::function<void(bool)> onDone);
        void OfferSaveAsAfterFailure(std::shared_ptr<DocumentTab> doc, const std::string& failedPath,
                                     std::function<void(bool)> onDone);
        bool IsBinaryFile(const std::vector<uint8_t>& rawBytes, const std::string& extension) const;

        std::string FormatFullTabTooltip(int docIndex);

        // ===== AUTOSAVE =====
        void AutosaveDocument(int docIndex);
        void RecoverBackupIntoDocument(int docIndex, const std::string& backupPath,
                                       const std::string& content, const std::string& encoding,
                                       const std::string& language);
        void OfferRecoveryForBackup(const std::string& backupPath);

        // config.fileFilters, its "Word Processing" place filled with
        // FileLoader's text document types for an Open or a Save dialog
        std::vector<FileFilter> DialogFileFilters(bool forSave) const;

        // ===== MENU HANDLERS =====
        void OnFileNew();
        void OnFileOpen();
        void OnFileSave();
        void OnFileSaveAs();
        void OnFileSaveAll();
        void OnFileClose();
        void OnFileCloseAll();
        void OnFileQuit();
        void OnFilePrint();
        void OnFileExportPdf();

        void OnEditUndo();
        void OnEditRedo();
        void OnEditCut();
        void OnEditCopy();
        void OnEditPaste();
        // Paste into a text tab. A new, empty tab whose language nobody chose
        // takes the language the pasted text is written in.
        void PasteIntoDocument(int docIndex);
        void OnEditSelectAll();
        void OnEditSearch();
        void OnEditReplace();
        void OnEditGoToLine();
        // Edit > Translate Selection...: through UltraAI, a model on this
        // computer first (UltraCanvasTextEditorTranslate.cpp).
        void OnEditTranslateSelection();
        void TranslateSelection(const std::string& text, const std::string& language);
        std::string lastTranslateLanguage = "en";
        bool translating = false;

        void OnViewIncreaseFontSize();
        void OnViewDecreaseFontSize();
        void OnViewResetFontSize();
        void OnViewToggleTheme();
        // View > Dark Mode: Document Background - "dark", "white" or "lightgray".
        void SetDarkDocumentBackground(const std::string& background);
        std::vector<MenuItemData> BuildDarkDocumentBackgroundMenuItems();
        // View > Tab List Order - "recent", "tabs" or "alphabetical".
        void SetTabListOrder(const std::string& order);
        std::vector<MenuItemData> BuildTabListOrderMenuItems();
        void ApplyTabListOrder();
        // The look a text area takes: the theme's, or under a dark theme the
        // document background the user picked.
        void ApplyDocumentLook(UltraCanvasTextArea& textArea);
        void OnViewToggleLineNumbers(bool checked);
        void OnViewToggleWordWrap(bool checked);
        void OnViewToggleHiddenCharacters(bool checked);
        // Ticks the View menu's Line Numbers, Word Wrap and Hidden Characters
        // to match the config after the editor's context menu changed one.
        void UpdateViewMenuChecks();
        void OnViewTogglePageLayout(bool checked);
        void OnViewToggleNavigator(bool checked);
        // Shows or hides a word-processing tab's navigator as the setting says.
        void ApplyNavigator(DocumentTab& doc);
        void OnViewToggleToolbar(bool checked);
        void OnViewToggleMarkdownToolbar(bool checked);
        void UpdateToolbarsSubmenu();

        void OnInfoAbout();
        void OnInfoFileStatistics();

        // ===== SPELL CHECKING =====
        // See UltraCanvasTextEditorSpellCheck.cpp.
        void SetupSpellChecker();
        void ShutdownSpellChecker();
        // Loads the backend and restores the configured dictionary WITHOUT
        // turning checking on, so the Dictionary list can be shown before the
        // user enables it. False when the platform has no backend or no
        // dictionary is installed.
        bool EnsureSpellDictionariesAvailable();
        // The same, and then puts the service into as-you-type mode.
        bool EnsureSpellServiceReady();
        bool DocumentWantsSpellCheck(const DocumentTab* doc) const;
        // Its text is prose, so correcting while typing suits it; source code
        // and data are left as typed.
        bool DocumentWantsAutoCorrect(const DocumentTab* doc) const;
        void ApplySpellCheckToDocument(int docIndex);
        void ApplySpellCheckToAllDocuments();
        void RecheckAllDocuments();
        void OnEditToggleSpellCheck(bool checked);
        void OnSpellLanguageChanged(const std::string& languageCode);
        void OnSpellAutoCorrectChanged(bool enabled);
        // The corrections of the misspelled word at the caret, as F7 opens
        // them in the document itself.
        void OnEditSpellingSuggestions();
        // Menu handler: switches dictionary, and switches checking on with it.
        void OnSpellDictionarySelected(const std::string& languageCode);
        // Automatic language detection: the service setting follows the config,
        // and a suggestion from the document being edited switches dictionary.
        void ApplySpellLanguageDetection();
        void OnSpellLanguageSuggested(const DocumentTab* doc, const std::string& languageCode);
        std::vector<MenuItemData> BuildSpellingMenuItems();
        // The status bar's spelling indicator: its text follows the active
        // document, the on/off switch and the dictionary in use.
        void UpdateSpellLanguageIndicator();
        void ShowSpellLanguageMenu();
        void ApplySpellLanguageIndicatorTheme();
        // Rows, columns, merge and split for the table the caret is in.
        std::vector<MenuItemData> BuildTableMenuItems();
        std::vector<MenuItemData> BuildStyleMenuItems(int kind);   // RichStyle::Kind
        std::vector<MenuItemData> BuildReferenceMenuItems();
        void EditRichComment(int index);
        std::vector<MenuItemData> BuildDictionaryMenuItems();

        // Every open editor window, so the singleton spell service can reach
        // all of them rather than only the one that registered last.
        static std::vector<UltraCanvasTextEditor*>& LiveEditors();
        static void InstallSpellServiceCallbacks();

        // ===== EDITOR CONTEXT MENU =====
        bool ShowEditorContextMenu(int docIndex, const UCEvent& event);
        std::vector<MenuItemData> BuildEditorContextMenuItems(DocumentTab* doc,
                                                              const UCEvent& event);


        // ===== UI UPDATES =====
        void UpdateStatusBar();
        void UpdateZoomDropdownSelection();
        void UpdateMarkdownToolbarState();
        void UpdateLanguageDropdown();
        void OnLanguageChanged(int index, const DropdownItem& item);
        // Switch a text tab's highlighting / editing mode to `lang` (a language
        // dropdown value) and re-wire what depends on it.
        void ApplyDocumentLanguage(int docIndex, const std::string& lang);
        void UpdateEncodingDropdown();
        void OnEncodingChanged(int index, const DropdownItem& item);
        void UpdateEOLDropdown();
        void OnEOLChanged(int index, const DropdownItem& item);
        void UpdateMenuStates();
        void UpdateTitle();

        // ===== THEME =====
        void ApplyThemeToDocument(int docIndex);
        void ApplyThemeToAllDocuments();
        void ApplyHeadingButtonStyles(bool dark);

        // ===== CALLBACKS =====
        void SetupDocumentCallbacks(int docIndex);
        // Modified tracking, caret reporting and link handling for a tab whose
        // content is a UltraCanvasRichTextEdit.
        void SetupRichDocumentCallbacks(int docIndex);
        void ConfirmSaveChanges(int docIndex, std::function<void(bool)> onComplete);
        void ConfirmCloseWithUnsavedChanges(std::function<void(bool)> onComplete);
        // The list of files under that question: name and folder (or "Not
        // saved yet"), in the shape of the file display's operation lists.
        // Null for no files; outHeight is the list's height.
        // Runs `task` once the window has painted what changed (a tab just
        // switched to), so a dialog opened from it does not cover a stale one.
        void AfterRepaint(std::function<void()> task);
        std::shared_ptr<UltraCanvasUIElement> BuildUnsavedFileList(
                const std::vector<std::shared_ptr<DocumentTab>>& listed, int& outHeight);

        // Layout
        void UpdateChildLayout();
        // Builds the per-tab flex content (contentBox > editorArea > textArea) for a document.
        void BuildDocumentContentBox(const std::shared_ptr<DocumentTab>& doc);
        // Re-parents the shared searchBar + markdownToolbar into the active tab's content boxes.
        void AttachSharedBarsToActiveTab();

        // ===== ASYNC MATCH COUNTING =====
        std::thread              matchCountThread;
        std::atomic<bool>        matchCountCancel{false};
        std::atomic<bool>        matchCountReady{false};
        std::mutex               matchCountMutex;
        int                      pendingMatchTotal   = 0;
        int                      pendingMatchCurrent = 0;

        void StartAsyncMatchCount(const std::string& searchText, bool caseSensitive,
                                  int selectionPos);
        void CancelAsyncMatchCount();

        // ===== DRAG-AND-DROP STATE =====
        bool isDragOverActive = false;        // true while external drag is hovering
        int dragOverX = 0;                    // Current drag position X
        int dragOverY = 0;                    // Current drag position Y

        // ===== DRAG-AND-DROP METHODS =====
        void HandleDragEnter(const UCEvent& event);
        void HandleDragOver(const UCEvent& event);
        void HandleDragLeave(const UCEvent& event);
        void HandleFileDrop(const UCEvent& event);
        void RenderDropOverlay(IRenderContext* ctx);

    public:
        static std::string version;

        // ===== CONSTRUCTOR =====
        UltraCanvasTextEditor(const TextEditorConfig& config = TextEditorConfig());

        virtual ~UltraCanvasTextEditor();

        // Post-construction initialization (called after window is shown).
        // Split into two phases around the splash screen:
        //   - RestoreSessionDocuments() runs synchronously while the splash is up.
        //   - PromptCrashRecovery() runs after the splash closes and reopens
        //     every orphan autosave backup as a modified tab - no dialog.
        void RestoreSessionDocuments();
        void PromptCrashRecovery();

        // ===== RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

        // ===== EVENT HANDLING =====
        bool OnEvent(const UCEvent& event) override;
        void SetBounds(const Rect2Df& b) override;
        // ===== FILE OPERATIONS (PUBLIC API) =====

        /**
         * @brief Open a file in a new tab
         * @param filePath Path to the file to open
         * @return Tab index, or -1 on failure
         */
        int OpenFile(const std::string& filePath);

        /**
         * @brief Create a new empty document
         * @return Tab index of the new document
         */
        int NewFile();

        /**
         * @brief Save the active document
         * @return true if save was successful
         */
        bool SaveActiveFile();

        /**
         * @brief Save the active document with a new path
         * @param filePath Path to save to
         * @return true if save was successful
         */
        bool SaveActiveFileAs(const std::string& filePath);

        /**
         * @brief Save all open documents
         * @return true if all saves were successful
         */
        bool SaveAllFiles();

        /**
         * @brief Close the active tab
         */
        void CloseActiveTab();

        /**
         * @brief Close all tabs
         */
        void CloseAllTabs();

        /**
         * @brief Save open file paths to session file for restore on next launch
         */
        void SaveSession();

        /**
         * @brief Generate a display name that does not collide with any existing document's fileName.
         * Returns base + N, where N is the smallest positive integer for which the name is unused.
         */
        std::string GenerateUniqueDocumentName(const std::string& base) const;

        /**
         * @brief Build a sanitized filename stem (no extension) from a single line of text.
         * Strips common comment markers, replaces filesystem-unsafe characters, collapses
         * whitespace, and truncates to a reasonable length. Returns an empty string if the
         * line has no usable content; callers treat that as "no suggestion".
         */
        std::string SuggestFileNameFromFirstLine(const std::string& firstLine) const;

        // Re-derive the auto-proposed display name of an unsaved tab from the first
        // line of its current content and refresh the tab + window title. No-op for
        // saved documents. Shared by the live-rename (onTextChanged) and recovery paths.
        void RefreshAutoDisplayName(int docIndex);


        void PerformAutosave(bool force = false);

        /**
         * @brief Get the current file path of active document
         * @return Current file path, empty if new/unsaved
         */
        std::string GetActiveFilePath() const;

        /**
         * @brief Check if active document has unsaved changes
         * @return true if there are unsaved changes
         */
        bool HasUnsavedChanges() const;

        /**
         * @brief Check if any document has unsaved changes
         * @return true if any document is modified
         */
        bool HasAnyUnsavedChanges() const;

        // ===== TEXT OPERATIONS =====

        /**
         * @brief Get the text content of active document
         * @return Text content
         */
        std::string GetText() const;

        /**
         * @brief Set the text content of active document
         * @param text New text content
         */
        void SetText(const std::string& text);

        // ===== UNDO/REDO =====

        /**
         * @brief Undo last action in active document
         */
        void Undo();

        /**
         * @brief Redo last undone action in active document
         */
        void Redo();

        /**
         * @brief Check if undo is available
         * @return true if can undo
         */
        bool CanUndo() const;

        /**
         * @brief Check if redo is available
         * @return true if can redo
         */
        bool CanRedo() const;

        // ===== SYNTAX HIGHLIGHTING =====

        /**
         * @brief Set the programming language for syntax highlighting
         * @param language Language name (e.g., "C++", "Python", "JavaScript")
         */
        void SetLanguage(const std::string& language);

        /**
         * @brief Get the current language of active document
         * @return Current language name
         */
        std::string GetLanguage() const;

        // ===== THEME =====

        /**
         * @brief View > Toggle Theme: the other look, for this program
         * alone. The look is the framework theme's; the toggle sets the
         * application's own look (UltraCanvasApplication::SetAppLook, kept
         * in its appearance file), so this window and the program's other
         * windows follow now and at the next start, and every other
         * application stays as the desktop shows it. View > Theme
         * (UltraCanvasAppLookChoice.h) is the same choice with the way back
         * to the system's look; a run started with --dark
         * (ThemePolicy::Dark) toggles the policy instead.
         */
        void ToggleTheme();

        /**
         * @brief Whether the window paints its dark look: the current
         * theme's flag, taken again on every theme change
         */
        bool IsDarkTheme() const { return isDarkTheme; }

        /**
         * @brief The look follows the theme from here: a change of the
         * desktop, of Appearance.conf, or View > Theme in any window
         * repaints this one. Called once by the factory after the window
         * is created; the handler goes with the window.
         */
        void FollowTheme();

        // ===== FONT SIZE =====

        /**
         * @brief Set font size for all documents
         * @param size Font size in points
         */
        void SetDefaultFontSize(float fontSize);
        void SetFontZoomPercent(int percent);
        // "width" or "page": word-processing tabs zoom to the page's width or
        // the whole page (see config.pageZoomFit); text tabs keep their zoom.
        void SetPageZoomFit(const std::string& fit);
        void ApplyPageZoomFit(UltraCanvasRichTextEdit& view) const;

        /**
         * @brief Get current font size
         * @return Font size in points
         */
        float GetFontSize() const { return config.defaultFontSize * config.fontZoomPercent / 100.0; }
        int GetFontZoomPercent() const { return config.fontZoomPercent; }

        /**
         * @brief Increase font size
         */
        void IncreaseFontZoom();

        /**
         * @brief Decrease font size
         */
        void DecreaseFontZoom();

        /**
         * @brief Reset font size to default
         */
        void ResetFontZoom();

        // ===== AUTOSAVE =====

        /**
         * @brief Enable or disable autosave
         * @param enable true to enable autosave
         */
        void SetAutosaveEnabled(bool enable);

        /**
         * @brief Check if autosave is enabled
         * @return true if autosave is enabled
         */
        bool IsAutosaveEnabled() const;

        /**
         * @brief Set autosave interval
         * @param seconds Interval in seconds
         */
        void SetAutosaveInterval(int seconds);

        /**
         * @brief Perform autosave now (if needed)
         */
        void AutosaveNow();

        // ===== CALLBACKS =====

        /**
         * @brief Callback when file is saved
         * @param filePath Path where file was saved
         * @param tabIndex Tab index of saved file
         */
        std::function<void(const std::string& filePath, int tabIndex)> onFileSaved;

        /**
         * @brief Callback when tab is closed
         * @param tabIndex Tab index that was closed
         */
        std::function<void(int tabIndex)> onTabClosed;

        /// Callback when files are dropped onto the editor
        /// @param filePaths Vector of dropped file paths
        std::function<void(const std::vector<std::string>& filePaths)> onFileDrop;

        // ===== MULTI-WINDOW SUPPORT =====

        /// Callback when "New Window" is selected from File menu
        std::function<void()> onNewWindowRequest;

        /// Callback when a tab is dragged out of the tab bar
        /// @param doc The DocumentTab being transferred
        /// @param screenX Screen X where the drag ended
        /// @param screenY Screen Y where the drag ended
        std::function<void(std::shared_ptr<DocumentTab> doc, int screenX, int screenY)> onTabDraggedOut;

        /// Called after View > Tab List Order or View > Dark Mode: Document
        /// Background changed in this window (and was saved), so that the
        /// program's other windows follow at once (TexterWindowManager).
        std::function<void()> onSharedSettingsChanged;

        /// Takes those two settings from another window's configuration and
        /// shows them, without saving: the window that changed them saved them,
        /// and this one's later saves now write the same values, not stale ones.
        void ApplySharedSettings(const TextEditorConfig& from);
        const TextEditorConfig& GetConfig() const { return config; }

        /// A point of the screen as an event gives it (UCEvent::pointerGlobal,
        /// the screenX / screenY of onTabDraggedOut: this window's logical
        /// units) in the units windows are placed and found in - physical
        /// pixels on X11 and Windows, points on macOS.
        Point2Di ScreenPointFromEvent(int x, int y) const;

        /// Whether this window's content - not its title bar or borders - is
        /// at a point of the screen, in the units ScreenPointFromEvent gives.
        bool ContentContainsScreenPoint(int screenX, int screenY) const;

        /// Callback to check if this window can close when empty (i.e. other windows exist)
        /// Return true to allow auto-close, false to keep window open with a new document
        std::function<bool()> canCloseEmptyWindow;

        /// Accept a DocumentTab from another window
        /// @param doc The document to insert
        /// @return Tab index, or -1 on failure
        int AcceptDocument(std::shared_ptr<DocumentTab> doc);

        /// Extract a DocumentTab without save prompts or auto-creating empty tab
        /// @param index Document index to extract
        /// @return The extracted document, or nullptr if invalid
        std::shared_ptr<DocumentTab> ExtractDocument(int index);

        /// Get number of open documents
        int GetDocumentCount() const { return static_cast<int>(documents.size()); }

        /// Whether `filePath` is open in one of this window's tabs - compared
        /// the way OpenFile compares it before it switches to that tab instead
        /// of opening a second one.
        bool HasOpenFile(const std::string& filePath) const;

        /// How many lines the tab holding `filePath` has (compared as
        /// HasOpenFile compares it); -1 when no tab holds it. What a host that
        /// handed Texter a file asks to know it was read.
        int LineCountOf(const std::string& filePath) const;
    };

// ===== FACTORY FUNCTIONS =====

    std::shared_ptr<UltraCanvasTextEditor> CreateTextEditor(
            const TextEditorConfig& config = TextEditorConfig());


} // namespace UltraCanvas
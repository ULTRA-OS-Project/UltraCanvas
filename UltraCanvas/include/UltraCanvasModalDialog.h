// include/UltraCanvasModalDialog.h
// Cross-platform modal dialog system - Window-based implementation with layout managers
// Supports switching between native OS dialogs and internal UltraCanvas dialogs
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasDialogTypes.h"   // DialogType, DialogButton(s), DialogResult, FileFilter, ...
#include "UltraCanvasWindow.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasImageElement.h"   // the input dialog's icon above its field
#include "UltraCanvasContainer.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasFileSaveSettings.h"   // FileSaveImageSize
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <set>

namespace UltraCanvas {

// Forward declarations
    class UltraCanvasWindowBase;
    class UltraCanvasComputerPage;

// ===== SAVE NAMES =====
    // The name a Save dialog hands back when `type` is the file type chosen
    // from `offered`. Applications pick the format to write from the name's
    // extension, so the name has to carry the chosen type's:
    //  - a name ending in one of `type`'s extensions (any case) is kept, and
    //    so is every name when `type` takes all files ("*") or names none;
    //  - the extension of another offered type is swapped for `type`'s first
    //    ("photo.jpg" -> "photo.png" with PNG chosen);
    //  - any other name gets `type`'s first extension added ("photo" ->
    //    "photo.png", "Report v1.2" -> "Report v1.2.png").
    // Trailing dots are dropped first. Takes a bare name or a path - only its
    // last component is looked at.
    std::string ApplySaveExtension(const std::string& name, const FileFilter& type,
                                   const std::vector<FileFilter>& offered);

    // The index of the first filter in `filters` whose extension `name` ends
    // in, passing over "*" filters; -1 when there is none. A Save dialog
    // opens on the type of the name it suggests.
    int FindFilterForName(const std::string& name, const std::vector<FileFilter>& filters);

    // `name` with `extension` ("png", undotted) added when its last component
    // has no extension of its own: the default for a Save under a type that
    // names none (All files). Trailing dots are dropped first; a leading dot
    // (".profile") is part of the name. An empty `extension` changes nothing.
    std::string ApplyDefaultExtension(const std::string& name, const std::string& extension);

    // Whose rules a file name is held to: the system this runs on, or one
    // named outright (for a name meant for another system, and for tests).
    enum class FileNameRules { Host, Windows, Posix };

    // Why `name` (one path component, UTF-8) cannot name a file, or "" when
    // it can. Everywhere: empty, "." or "..", a control character, or longer
    // than 255 (bytes on POSIX, UTF-16 units on Windows). Windows also
    // refuses < > : " / \ | ? *, a trailing space or dot, and the device
    // names CON, PRN, AUX, NUL, COM1-9 and LPT1-9 (with any extension).
    // POSIX also refuses "/". The reason reads after the name: "\"a:b\" "
    // + "contains \":\"".
    std::string InvalidFileNameReason(const std::string& name,
                                      FileNameRules rules = FileNameRules::Host);

// ===== DIALOG STYLE =====
    struct ModalDialogStyle {
        // Spacing
        float padding = 20.0f;
        float sectionSpacing = 12.0f;
        float buttonSpacing = 8.0f;
        float iconMessageSpacing = 16.0f;

        // Icon: a round badge iconSize across, filled with a tint of the type
        // colour, the type's glyph (media/icons/dialog/<type>.svg) drawn
        // iconGlyphSize across in the type colour. iconFontSize is the letter
        // shown instead when the glyph's file is missing.
        float iconSize = 40.0f;
        float iconGlyphSize = 22.0f;
        float iconFontSize = 18.0f;

        // Typography
        // The heading (DialogConfig::heading) above the message, semibold.
        float headingFontSize = 15.0f;
        float messageFontSize = 12.0f;
        float detailsFontSize = 11.0f;
        // The footer buttons' label size; 0 keeps UltraCanvasButton's own
        // default. An application that runs its UI at one size (the Filer at
        // 9) sets all three so a dialog reads like the window under it.
        float buttonFontSize = 0.0f;

        // Buttons
        float buttonWidth = 84.0f;
        float buttonHeight = 32.0f;
        float buttonAreaHeight = 56.0f;
        float buttonCornerRadius = ThemeRadius::Control;   // or a number of pixels

        // Colors
        Color headingTextColor = Color(27, 31, 36);
        Color messageTextColor = Colors::Black;
        Color detailsTextColor = Colors::DarkGray;
        // The button band: its fill and the hairline above it
        Color footerColor = Color(247, 248, 250);
        Color footerLineColor = Color(227, 230, 235);

        static ModalDialogStyle Default() { return ModalDialogStyle(); }
        // The theme's ink for the heading and the message, muted ink for the
        // details, the ground and hairline for the button band; the heading
        // at the theme's Heading size; over a base's own sizes (or the default)
        static ModalDialogStyle FromTheme(const UltraCanvasTheme& theme, const ModalDialogStyle& base);
        static ModalDialogStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, ModalDialogStyle()); }
        static ModalDialogStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// ===== DIALOG CONFIGURATION =====
// DialogConfig extends WindowConfig with dialog-specific properties
    struct DialogConfig : public WindowConfig {
        // Dialog content
        // A short line in bold above the message ("Save changes to
        // “Chapter 3.md”?"), the message then says the rest. Empty: no
        // heading, the message stands alone. The window's title stays the
        // title bar's.
        std::string heading;
        std::string message;
        std::string details;
        DialogType dialogType = DialogType::Information;

        // Buttons
        DialogButtons buttons = DialogButtons::OK;
        DialogButton defaultButton = DialogButton::OK;
        DialogButton cancelButton = DialogButton::Cancel;

        // Dialog-specific positioning
        DialogPosition position = DialogPosition::CenterParent;

        // ===== SEVERITY ICON =====
        // The coloured square with the type letter (i / ! / X / ?) on the left
        // of the message. Turn it off for a dialog whose content carries its own
        // graphic — a progress ring, a chart, a preview — so that content is
        // centred in the full width of the window instead of being pushed to the
        // right of a badge that adds nothing.
        bool showIcon = true;

        // Dialog behavior
        bool closeOnEscape = true;
//        bool closeOnClickOutside = false;
        float autoCloseTime = 0.0f; // 0 = no auto close

        // ===== KEYBOARD BEHAVIOUR =====
        // Return/Enter activates defaultButton when the focused element does not
        // consume the key itself (a focused button, a multiline text field).
        bool activateDefaultOnEnter = true;
        // Give every button a mnemonic letter, drawn underlined in its label.
        // Alt+letter always activates it; a bare letter does too, but only while
        // the dialog holds no editable text field that would swallow it.
        bool useButtonMnemonics = true;
        // Discard keys that were already held down when the dialog opened, and
        // forget the keyboard state again when it closes. Without this a key
        // still down from the action that opened the dialog dismisses it
        // immediately, and the key that dismissed it leaks to the parent window.
        bool clearPendingInput = true;

        DialogConfig() {
            // Set window defaults for dialogs
            title = "Dialog";
            width = 500;
            height = 300;
            type = WindowType::Dialog;
            resizable = false;
            minimizable = false;
            maximizable = false;
            closable = true;
            // Not alwaysOnTop: that keeps a window above every application's
            // windows (_NET_WM_STATE_ABOVE, WS_EX_TOPMOST, the floating
            // level), and a dialog belongs above its own window only. That
            // is the transient parent ShowModal gives it (WM_TRANSIENT_FOR on
            // X11, the owner window on Windows, a child window of the
            // parent's NSWindow on macOS), and a click on another of the
            // application's windows raises the modal again.
            modal = true;
            deleteOnClose = true;
            backgroundColor = Colors::White;
        }

        // Helper to access size as Point2Di (for compatibility)
        Point2Di GetSize() const { return Point2Di(width, height); }
        void SetSize(const Point2Di& size) { width = size.x; height = size.y; }
    };

// ===== INPUT DIALOG CONFIGURATION =====
    // The dialog is `height` tall at least and grows with its prompt: a long
    // one wraps at the dialog's width and the window is made as tall as the
    // lines and the field need (up to most of the monitor, then it scrolls).
    struct InputDialogConfig : public DialogConfig {
        // Input properties
        InputType inputType = InputType::Text;
        // The prompt. With `message` set as well, `message` is the prompt and
        // this is the caption directly above the field.
        std::string inputLabel = "Input:";
        std::string inputPlaceholder;
        std::string defaultValue;
        std::string validationPattern; // Regex pattern
        std::string validationMessage = "Invalid input";

        // A picture centred above the field (its caption included), e.g. the
        // lock of an Unlock dialog: a file path (SVG or bitmap), drawn as a
        // mask in the dialog's text colour so it follows the theme. Empty:
        // none. `iconAboveInputSize` is its width and height.
        std::string iconAboveInput;
        float iconAboveInputSize = 48.0f;

        // Input constraints
        int minLength = 0;
        int maxLength = 1000;
        int minLines = 1;  // For multiline text
        int maxLines = 10; // For multiline text
        bool required = false;

        // Input validation callback
        std::function<bool(const std::string&)> validator;
        std::function<void(const std::string&)> onInputChanged;

        InputDialogConfig() : DialogConfig() {
            buttons = DialogButtons::OKCancel;
            width = 400;
            // a one-line prompt, its field and the button band
            height = 160;
        }
    };

// ===== FILE DIALOG CONFIGURATION =====
    struct FileDialogConfig : public DialogConfig {
        FileDialogType dialogType = FileDialogType::Open;
        std::string initialDirectory;
        std::string defaultFileName;
        // Save: the extension ("png", undotted) a name gets when it still
        // has none after the chosen type's (ApplySaveExtension) - under All
        // files, or with no filters. Empty: such a name stays bare.
        std::string defaultExtension;
        std::vector<FileFilter> filters;
        int selectedFilterIndex = 0;
        bool allowMultipleSelection = false;
        bool showHiddenFiles = false;
        // Show the filters as a row of toggle buttons ("Show: Images | Audio |
        // Video ...") instead of the "Files of type" dropdown. Any number can
        // be on, the listing shows the files any of them matches, and the last
        // one on cannot be switched off. All start on except an "All files"
        // ("*") filter, unless that is the only kind there is. For an Open
        // dialog whose filters are kinds of file rather than one format each.
        bool filterToggles = false;
        // Save: ask "Replace it?" before accepting a name that is already a
        // file, as the platforms' own save dialogs do. Off for a caller that
        // asks itself (or appends to the file).
        bool confirmOverwrite = true;
        // The listing's hover icon menu (Copy / Cut / Rename / Delete on the
        // file under the pointer), as UltraFiler has it. Off: a picker chooses
        // files, it does not manage them.
        bool hoverIconMenu = false;
        // Save: refuse a name the file system cannot hold
        // (InvalidFileNameReason) with a message, and stay open on it.
        bool validateNames = true;
        // Open, Open multiple and Save add what they accept to the system's
        // recent files (UltraCanvasFileLoader::NotifyRecentFile).
        // UltraCanvasFileLoader sets it from FileDialogOptions::registerAsRecent.
        bool addToRecent = true;
        // Save: a Settings button at the end of the type row, for the save
        // settings of the type being saved (UltraCanvasFileLoader::
        // ShowSaveSettingsDialog); it is greyed out while that type has none.
        // Off for a caller whose writer does not read the settings.
        bool saveSettingsButton = true;
        // Save: the size of the picture being saved, in pixels (0: not a
        // picture, or not said). With it, the Settings of a bitmap type start
        // with a Size row, to write the picture at another size this once;
        // the size chosen is GetSaveImageSize().
        int imageWidth = 0;
        int imageHeight = 0;
        // ... and it is a drawing (a vector picture): it has no pixel size of
        // its own, imageWidth x imageHeight is the size it is drawn at unless
        // another is chosen, and the Size row says it is drawn sharp at any.
        bool imageIsDrawing = false;
        // ... and the picture itself: with it, those Settings show what the
        // file will look like (UltraCanvasExportPreview).
        FileSavePixelSource picturePixels;

        FileDialogConfig();

        // Add a filter
        void AddFilter(const FileFilter& filter) {
            filters.push_back(filter);
        }

        // Add filter with description and single extension
        void AddFilter(const std::string& description, const std::string& extension) {
            filters.emplace_back(description, extension);
        }

        // Add filter with description and multiple extensions
        void AddFilter(const std::string& description, const std::vector<std::string>& extensions) {
            filters.emplace_back(description, extensions);
        }

        // Clear all filters
        void ClearFilters() {
            filters.clear();
            selectedFilterIndex = 0;
        }

        // Set filters from pipe-separated string: "Text files (*.txt)|*.txt|All files (*.*)|*.*"
        void SetFiltersFromString(const std::string& filterString);
    };

// ===== MODAL DIALOG CLASS =====
// UltraCanvasModalDialog is a top-level window with dialog behavior.
// It inherits from UltraCanvasWindow to get full window functionality
// including proper event handling, coordinate conversion, focus management,
// mouse capture, and platform-native window creation.
//
// Modal behavior is implemented at the application level by blocking
// input events to non-modal windows when a modal dialog is active.
//
// VERSION 3.2.0: Refactored to use layout managers and UI components
// instead of manual coordinate calculations and low-level drawing.
    class UltraCanvasModalDialog : public UltraCanvasWindow {
        friend class UltraCanvasDialogManager;
    protected:
        DialogConfig dialogConfig;
        ModalDialogStyle style;
        // Type sizes a host set (SetStyle): ApplyTheme keeps them.
        bool messageFontSizeByHand = false;
        bool detailsFontSizeByHand = false;
        DialogResult result = DialogResult::NoResult;

        // ===== SECTION CONTAINERS =====
        std::shared_ptr<UltraCanvasContainer> contentSection;
        std::shared_ptr<UltraCanvasContainer> footerSection;

        // ===== CONTENT COMPONENTS =====
        std::shared_ptr<UltraCanvasContainer> iconContainer;
        // The type's glyph; the letter in iconLabel when its file is missing
        std::shared_ptr<UltraCanvasImageElement> iconImage;
        std::string iconImagePath;   // the file iconImage holds
        std::shared_ptr<UltraCanvasLabel> iconLabel;
        std::shared_ptr<UltraCanvasContainer> messageContainer;
        // DialogConfig::heading above the message; hidden while it is empty
        std::shared_ptr<UltraCanvasLabel> headingLabel;
        // The message (and optional details) are rendered by a read-only,
        // word-wrapping Markdown text area. It supplies its own vertical
        // scrollbar when the text is taller than the (capped) dialog.
        std::shared_ptr<UltraCanvasTextArea> messageArea;

        // When true, ShowModal() grows/shrinks the dialog height to fit the
        // message text (clamped to the monitor); beyond the cap the message
        // area scrolls. Input/file dialogs disable this and keep a fixed size.
        bool autoSizeHeight = true;

        // ===== FOOTER COMPONENTS =====
        // A footer button plus everything the keyboard path needs to activate
        // it: which result it produces and which letter selects it.
        struct DialogButtonEntry {
            std::shared_ptr<UltraCanvasButton> button;
            DialogButton type = DialogButton::NoneButton;
            DialogResult result = DialogResult::NoResult;
            char mnemonic = 0;   // uppercase ASCII, 0 = no mnemonic
            DialogButtonRole role = DialogButtonRole::Normal;   // custom buttons
        };
        std::vector<DialogButtonEntry> dialogButtons;
        // Elements AddFooterElement() put at the left of the button bar (an
        // "Apply to all" checkbox), and the spacer that pushes the buttons to
        // the right once there is one.
        std::vector<std::shared_ptr<UltraCanvasUIElement>> footerElements;
        std::shared_ptr<UltraCanvasContainer> footerSpacer;

        // ===== KEYBOARD STATE =====
        // Keys that were already held when the dialog was shown. Their KeyDown /
        // KeyUp / TextInput events are dropped until the key is released, so a
        // leftover keystroke cannot act on a dialog that was not on screen when
        // it was pressed. Empty once the keyboard is fully "armed".
        std::vector<UCKeys> pendingHeldKeys;
        // Identifier of the window event filter that implements the keyboard
        // handling. Set on the first ShowModal() and kept for the window's
        // lifetime; empty means no filter has been installed yet.
        std::string keyboardFilterId;

    public:
        // ===== DIALOG OPERATIONS =====
        // ShowModal shows the dialog and returns immediately (non-blocking).
        virtual void ShowModal(UltraCanvasWindowBase* parent = nullptr);
        // Close the dialog with specified result
        void CloseDialog(DialogResult result = DialogResult::Cancel);
        // Create dialog and window with config
        void CreateDialog(const DialogConfig& config = DialogConfig());

        // ===== PROPERTIES =====
        void SetDialogTitle(const std::string& title);
        void SetHeading(const std::string& heading);
        std::string GetHeading() const;
        void SetMessage(const std::string& message);
        void SetDetails(const std::string& details);
        void SetDialogType(DialogType type);
        // Show or hide the severity icon. Hiding it gives the message column
        // (and anything AddDialogElement() put in it) the whole content width.
        void SetIconVisible(bool visible);
        bool IsIconVisible() const;
        // Show or hide the message area. A dialog whose own elements
        // (AddDialogElement) present the message - beside a picture, as
        // cards - hides it: GetMessage() and GetDetails() still answer with
        // the text, and the area takes no room.
        void SetMessageVisible(bool visible);
        bool IsMessageVisible() const;
        void SetDialogButtons(DialogButtons buttons);
        // The answer Return gives; it is drawn in the accent colour.
        void SetDefaultButton(DialogButton button);
        // The dialog's sizes and colours. A style that changes the colours
        // stops the dialog following the theme, as any element's SetStyle
        // does; one that changes only sizes (the type sizes an application
        // runs its UI at) keeps it following, and the message and details
        // sizes it sets are kept through every theme change.
        void SetStyle(const ModalDialogStyle& dialogStyle);
        // The theme over the dialog: the panel role behind its sections, the
        // message in ink, the footer buttons by their role (the default
        // answer Primary, the others Standard, a destructive one beside it
        // DestructiveOutlineStyle; a destructive default keeps its red
        // fill). SetFollowTheme(true) after the buttons are added applies it
        // and keeps the dialog with the theme while it is open; the
        // elements the host added follow on their own.
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        // The theme over the dialog and then its children: the message area
        // re-themes itself to the theme's well after the dialog, so it is put
        // back on the dialog's panel last.
        void OnThemeChanged(const UltraCanvasTheme& theme) override;
        // A destructive answer beside the default one: the theme's ordinary
        // button outlined and lettered in its danger colour.
        static ButtonStyle DestructiveOutlineStyle(const UltraCanvasTheme& theme,
                                                   const ButtonStyle& base);

        std::string GetDialogTitle() const;
        std::string GetMessage() const;
        std::string GetDetails() const;
        DialogType GetDialogType() const;
        DialogButtons GetDialogButtons() const;
        DialogButton GetDefaultButton() const;
        ModalDialogStyle GetStyle() const;

        // ===== STATE QUERIES =====
        bool IsModalDialog() const;
        DialogResult GetResult() const;

        // ===== BUTTON MANAGEMENT =====
        void AddCustomButton(const std::string& text, DialogResult result, std::function<void()> callback = nullptr);
        // The same with a role: which button Return activates and wears the
        // accent colour (Default), which is drawn red (Destructive), which
        // Escape maps to (Cancel). Buttons are laid out in the order they are
        // added and each is as wide as its label needs. `callback` runs before
        // the dialog closes with `result`.
        void AddCustomButton(const std::string& text, DialogResult result,
                             DialogButtonRole role,
                             std::function<void()> callback = nullptr);
        // Puts `element` at the left end of the button bar; the buttons move
        // to the right end. For the scope choice of a question that is asked
        // once per entry - "Apply to all 7 remaining conflicts" - which
        // belongs beside the answers, not among the facts above them. Give
        // the element an explicit size: the bar is laid out before the
        // dialog has a render context to measure text with.
        void AddFooterElement(std::shared_ptr<UltraCanvasUIElement> element);
        void SetButtonDisabled(DialogButton button, bool disabled);
        void SetButtonVisible(DialogButton button, bool visible);

        // ===== KEYBOARD =====
        // Override the letter that activates a button. The letter must occur in
        // the button's label; returns false (leaving the assignment untouched)
        // when it does not, or when no such button exists.
        bool SetButtonMnemonic(DialogButton button, char letter);
        // Uppercase mnemonic of a button, or 0 when it has none.
        char GetButtonMnemonic(DialogButton button) const;
        // Activate a button from code exactly as the keyboard would, by running
        // its own click handler. Returns false without doing anything for a
        // button that is absent, hidden or disabled.
        bool ActivateButton(DialogButton button);

        // ===== CONTENT MANAGEMENT =====
        // Add custom UI elements to the dialog's content area
        void AddDialogElement(std::shared_ptr<UltraCanvasUIElement> element);
        void RemoveDialogElement(std::shared_ptr<UltraCanvasUIElement> element);
        void ClearDialogElements();

        void PerformClose() override;

        // ===== RENDERING OVERRIDE =====
        // NOTE: With layout-based architecture, RenderCustomContent delegates
        // to child components which render themselves
        void RenderCustomContent(IRenderContext* ctx, const Rect2Di& dirtyRect) override;

        bool OnEvent(const UCEvent& event) override;

        // Callbacks
        std::function<void(DialogResult)> onResult;
        std::function<bool(DialogResult)> onClosing; // Return false to prevent closing

        protected:
        // ===== LAYOUT BUILDING =====
        void BuildDialogLayout();
        void CreateContentSection();
        void CreateFooterSection();
        void CreateDialogButtons();
        // Width follows the label (never below style.buttonWidth), so a longer
        // caption is not ellipsized away.
        void SizeButtonToLabel(const std::shared_ptr<UltraCanvasButton>& button);
        // style.buttonFontSize on one button, when it is set; after the role
        // style, which carries a font size of its own.
        void ApplyButtonFont(const std::shared_ptr<UltraCanvasButton>& button);
        void WireButtonCallbacks();

        // ===== TYPE-SPECIFIC =====
        void UpdateIconAppearance();
        void UpdateMessageContent();
        // The type's colour: the theme's accent (Information) and danger
        // (Error), and a green, violet and amber for Successful, Question and
        // Warning, lighter in a dark theme. A theme overrides any with the
        // roles "dialog.information", "dialog.success", "dialog.question",
        // "dialog.warning", "dialog.error". Light values while the dialog
        // does not follow the theme.
        Color GetTypeColor() const;
        // The badge's fill: the type colour, 12 % over the panel (16 % dark)
        Color GetTypeTint() const;
        std::string GetTypeIcon() const;
        // media/icons/dialog/<type>.svg, "" for Custom
        std::string GetTypeIconPath() const;
        // The footer's band and its buttons' looks: the default answer
        // Primary, the others Standard, a destructive one red; rounded by
        // style.buttonCornerRadius. From `theme` (none: the current one)
        // while following the theme, the style's own colours otherwise.
        void UpdateFooterLook(const UltraCanvasTheme* theme = nullptr);
        void UpdateHeading();
        void ApplyTypeDefaults();

        // ===== AUTO-SIZING =====
        // Combined Markdown source fed to the message area (message + details).
        std::string ComposeMessageMarkdown() const;
        // Grow/shrink the window height so the message fits, clamped to the
        // monitor, after widening it when the footer row (the checkbox and
        // the buttons) needs more than the configured width - up to 90 % of
        // the screen and maxWidth when set; the message wraps at the new
        // width. One SetWindowSize() for both. Called from ShowModal()
        // before the dialog is positioned.
        void AutoSizeToContent();
        // The width the footer's row asks for at the current layout: its
        // padding, every visible element and button, and the gaps between.
        float FooterContentWidth() const;

        // ===== EVENT HELPERS =====
        void OnDialogButtonClick(DialogButton button);

        // ===== KEYBOARD HANDLING =====
        // Runs as a window event filter installed by ShowModal(), i.e. before
        // the focused element sees the key. Only the two cases that need to
        // pre-empt the focused element live here: dropping keystrokes left over
        // from before the dialog opened, and mnemonics. Return and Escape are
        // handled in OnEvent() instead, so a focused button or a multiline
        // field keeps first claim on them.
        bool HandleDialogKeyEvent(const UCEvent& event);
        void InstallKeyboardHandling();
        // Clears the per-showing keyboard state when the dialog closes. The
        // filter itself stays installed on purpose: a mnemonic closes the dialog
        // from inside the filter callback, and uninstalling there would destroy
        // the std::function that is still running. It belongs to the window and
        // dies with it, and re-showing the dialog reuses it.
        void ResetKeyboardState();
        // Drop events belonging to a key that was already down when the dialog
        // opened; returns true when the event must not be delivered.
        bool ShouldSwallowStaleInput(const UCEvent& event);
        // Give each button a distinct underlined letter, preferring the first
        // character of the label and falling back to later ones on collision.
        void AssignButtonMnemonics();
        // Entry whose mnemonic matches `letter`, or nullptr.
        DialogButtonEntry* FindButtonByMnemonic(char letter);
        DialogButtonEntry* FindButtonEntry(DialogButton button);
        const DialogButtonEntry* FindButtonEntry(DialogButton button) const;
        // The button Return activates: the configured default, else the first
        // affirmative button the dialog carries (OK, Yes, Retry, Apply, Close),
        // else its first usable button.
        DialogButtonEntry* FindDefaultButtonEntry();
        // Run a button's own click handler, so every path — mouse, Return,
        // mnemonic — produces exactly the same behaviour. Falls back to closing
        // with the button's result for a button that has no handler.
        void ActivateButtonEntry(DialogButtonEntry& entry);
        // The button Escape maps to: the configured cancelButton when the dialog
        // has it, else the first of Cancel / No / Close / Abort / Ignore that it
        // does have.
        DialogButtonEntry* FindCancelButtonEntry();
        // True while the dialog holds a focusable, editable text field — bare
        // letters are then typing, not mnemonics. Dialogs that render their own
        // text entry (the file dialog's file-name field) override this.
        virtual bool HasEditableTextField() const;
        // Focus the element the user is most likely to act on first: the input
        // field of an input dialog, otherwise the default button.
        virtual void FocusInitialElement();

        // ===== UTILITY =====
        std::string GetButtonText(DialogButton button) const;
        // Result a button produces when activated.
        static DialogResult ButtonToResult(DialogButton button);
    };

// ===== DIALOG MANAGER =====
    class UltraCanvasInputDialog;
    class UltraCanvasFileDialog;
    class UltraCanvasFilerWidget;
    class UltraCanvasSegmentedControl;
    class UltraCanvasFileDragIcon;
    class UltraCanvasBreadcrumb;
    class UltraCanvasMenu;
    struct FilerEntry;
    class UltraCanvasDialogManager {
        friend class UltraCanvasModalDialog;
    private:
        // Static member declarations only - definitions in .cpp
        static std::vector<std::shared_ptr<UltraCanvasModalDialog>> activeDialogs;
        static bool enabled;
        static bool useNativeDialogs;  // When true, use native OS dialogs instead of internal
        static DialogConfig defaultConfig;
        static InputDialogConfig defaultInputConfig;
        static FileDialogConfig defaultFileConfig;

    public:
        // ===== ASYNC CALLBACK-BASED DIALOGS (RECOMMENDED) =====
        // These methods show dialogs non-blocking and deliver results via callbacks.

        static void ShowMessage(const std::string& message, const std::string& title,
                                DialogType type, DialogButtons buttons,
                                std::function<void(DialogResult)> onResult = nullptr,
                                UltraCanvasWindowBase* parent = nullptr);

        static void ShowInformation(const std::string& message, const std::string& title,
                                    std::function<void(DialogResult)> onResult = nullptr,
                                    UltraCanvasWindowBase* parent = nullptr);

        static void ShowQuestion(const std::string& message, const std::string& title,
                                 std::function<void(DialogResult)> onResult,
                                 UltraCanvasWindowBase* parent = nullptr);

        static void ShowWarning(const std::string& message, const std::string& title,
                                std::function<void(DialogResult)> onResult = nullptr,
                                UltraCanvasWindowBase* parent = nullptr);

        static void ShowError(const std::string& message, const std::string& title,
                              std::function<void(DialogResult)> onResult = nullptr,
                              UltraCanvasWindowBase* parent = nullptr);

        static void ShowConfirmation(const std::string& message, const std::string& title,
                                     std::function<void(bool confirmed)> onResult,
                                     UltraCanvasWindowBase* parent = nullptr);

        static void ShowInputDialog(const std::string& prompt, const std::string& title,
                                    const std::string& defaultValue, InputType type,
                                    std::function<void(DialogResult, const std::string&)> onResult,
                                    UltraCanvasWindowBase* parent = nullptr);
        // The same from a whole config (the prompt is its inputLabel) - for
        // what the short form cannot say, such as iconAboveInput. With native
        // dialogs on, the native one is shown (title, prompt, default value,
        // type) and the rest of the config is not.
        static void ShowInputDialog(const InputDialogConfig& config,
                                    std::function<void(DialogResult, const std::string&)> onResult,
                                    UltraCanvasWindowBase* parent = nullptr);

        // File-selection dialogs (Open/Save/SelectFolder/OpenMultiple) live on
        // UltraCanvasFileLoader — see include/UltraCanvasFileLoader.h.

        // ===== CUSTOM DIALOGS =====
        static std::shared_ptr<UltraCanvasModalDialog> CreateDialog(const DialogConfig& config);
        // The framework's own file browser (open / save / select folder), for
        // a caller that wants it whatever the native-dialogs setting says.
        static std::shared_ptr<UltraCanvasFileDialog> CreateFileDialog(const FileDialogConfig& config);
        static void ShowDialog(std::shared_ptr<UltraCanvasModalDialog> dialog,
                               std::function<void(DialogResult)> onResult = nullptr,
                               UltraCanvasWindowBase* parent = nullptr);

        // ===== DIALOG MANAGEMENT =====
        // Cancels every open dialog (each result callback runs with Cancel).
        // A dialog that one of those callbacks opens stays open.
        static void CloseAllDialogs();
        static std::shared_ptr<UltraCanvasModalDialog> GetCurrentModalDialog();
        static std::vector<std::shared_ptr<UltraCanvasModalDialog>> GetActiveDialogs();
        static int GetActiveDialogCount();

        // ===== CONFIGURATION =====
        static void SetDefaultConfig(const DialogConfig& config);
        static void SetDefaultInputConfig(const InputDialogConfig& config);
        static void SetDefaultFileConfig(const FileDialogConfig& config);
        static DialogConfig GetDefaultConfig();
        static InputDialogConfig GetDefaultInputConfig();
        static FileDialogConfig GetDefaultFileConfig();

        // ===== ENABLE/DISABLE =====
        static void SetEnabled(bool enable);
        static bool IsEnabled();

        // ===== NATIVE DIALOGS MODE =====
        // When enabled, ShowMessage, ShowQuestion, etc. use native OS dialogs
        // (GTK on Linux, Win32 MessageBox on Windows, NSAlert on macOS)
        // instead of the internal UltraCanvas modal dialog system.
        // Native dialogs are BLOCKING - callbacks are invoked immediately before return.
        // UltraCanvasFileLoader's file dialogs (open, open multiple, save,
        // select folder) follow the same setting: native when it is on, the
        // UltraCanvasFileDialog below when it is off - and native in the
        // macOS App Sandbox either way (RunsInMacAppSandbox), where only the
        // system's panels reach the person's files.
        static void SetUseNativeDialogs(bool useNative);
        static bool GetUseNativeDialogs();

        // ===== UPDATE =====
        // Call from application main loop to update dialog state
        static void Update(float deltaTime);

        // ===== UTILITY FUNCTIONS =====
        static std::string DialogResultToString(DialogResult result);
        static DialogResult StringToDialogResult(const std::string& str);
        static std::string DialogButtonToString(DialogButton button);
        static DialogButton StringToDialogButton(const std::string& str);

    private:
        // ===== INTERNAL HELPERS =====
        static void RegisterDialog(std::shared_ptr<UltraCanvasModalDialog> dialog);
        static void UnregisterDialog(std::shared_ptr<UltraCanvasModalDialog> dialog);
        static std::shared_ptr<UltraCanvasModalDialog> CreateMessageDialog(const std::string& message, const std::string& title,
                                                                           DialogType type, DialogButtons buttons);
        static std::shared_ptr<UltraCanvasInputDialog> CreateInputDialog(const InputDialogConfig& config);
    };

// ===== INPUT DIALOG CLASS =====
    class UltraCanvasInputDialog : public UltraCanvasModalDialog {
    private:
        InputDialogConfig inputConfig;
        std::shared_ptr<UltraCanvasTextInput> textInput;
        std::shared_ptr<UltraCanvasLabel> inputLabel;
        std::shared_ptr<UltraCanvasImageElement> inputIcon;   // InputDialogConfig::iconAboveInput
        std::string inputValue;
        bool isValid;

    public:
        // Create dialog and window with config
        void CreateInputDialog(const InputDialogConfig& config);

        // Input-specific methods
        std::string GetInputValue() const;
        void SetInputValue(const std::string& value);
        bool IsInputValid() const;
        void ValidateInput();

    protected:
        void SetupInputField();
        // Whether the config carries a message besides the input label.
        bool HasOwnMessage() const;
        void OnInputChanged(const std::string& text);
        void OnInputValidation();
        // The field is what the user came to type into, so it takes the focus
        // instead of the default button.
        void FocusInitialElement() override;
    public:
        // The base's theme, and the icon above the field in the new text colour.
        void ApplyTheme(const UltraCanvasTheme& theme) override;
    };

// ===== FILE DIALOG CLASS =====
    // The framework's own open / save / select-folder dialog, used whenever
    // native dialogs are off (UltraCanvasFileLoader's file dialogs, Cloud
    // pickers). It is assembled from elements: a toolbar with the buttons of
    // UltraFiler's navigation row (Home, Computer, Back, Forward, History,
    // Favorites, Up), the path as a breadcrumb, Sort and the views; a folder
    // tree (the user's places and every mounted drive, loaded as it is
    // expanded) beside the listing of the current folder, and
    // the file-name field and file-type dropdown below them. Typing a name
    // narrows the listing to the files whose name has it in. A Save dialog
    // puts the big icon of the type being saved left of the name and type -
    // drop it on a folder of the listing or the tree and that folder is where
    // the file goes - and a Settings button for that type's save settings at
    // the end of the type row.
    //
    // It is laid out like the platforms' current dialogs (the Windows 11
    // print dialog): a plain panel, each field's name written above it, the
    // folder tree and the listing in rounded frames, and the Open / Save /
    // Select Folder and Cancel buttons at the right of a footer band of their
    // own. Its colours come from the theme (UltraCanvasTheme::Current(), or
    // the one ApplyTheme gives).
    class UltraCanvasFileDialog : public UltraCanvasModalDialog {
    private:
        FileDialogConfig fileConfig;
        // The rounded frames around the folder tree and the listing, and the
        // names written above the fields: coloured by ApplyFileDialogLook.
        std::vector<std::shared_ptr<UltraCanvasContainer>> paneFrames;
        std::vector<std::shared_ptr<UltraCanvasLabel>> fieldLabels;
        std::shared_ptr<UltraCanvasLabel> fileIconCaption;
        // Save, with the picture's size given: under the type, the pixels it
        // is written at and its proportions for a bitmap type ("1920 x 1080
        // pixels (16:9)"), the proportions alone for a vector type ("(16:9)").
        std::shared_ptr<UltraCanvasLabel> pictureSizeLabel;
        std::vector<std::string> selectedFiles;
        std::string currentDirectory;

        bool showHiddenFiles = false;

        // ===== ELEMENTS =====
        // The folder shown, as UltraFiler shows it: a breadcrumb whose
        // segments open their folder and whose drop-downs list the folders
        // inside. A path is typed in the name field.
        std::shared_ptr<UltraCanvasBreadcrumb> pathBreadcrumb;
        // The toolbar's buttons, as UltraFiler's navigation row has them: Home
        // opens the user's home folder, Computer the page of this machine's
        // folders and drives, Back and Forward step through what was shown,
        // the clock and the heart list what was used lately and what is
        // pinned in UltraFiler, Up opens the folder above.
        std::shared_ptr<UltraCanvasButton> homeButton;
        std::shared_ptr<UltraCanvasButton> computerButton;
        std::shared_ptr<UltraCanvasButton> backButton;
        std::shared_ptr<UltraCanvasButton> forwardButton;
        std::shared_ptr<UltraCanvasButton> historyButton;
        std::shared_ptr<UltraCanvasButton> favoritesButton;
        std::shared_ptr<UltraCanvasButton> upButton;
        // What the listing is ordered by, and which way: an arrow that shows
        // the way, and the menu it drops down.
        std::shared_ptr<UltraCanvasButton> sortButton;
        std::shared_ptr<UltraCanvasMenu> sortMenu;
        std::shared_ptr<UltraCanvasTreeView> folderTree;
        // The listing of the current folder: the framework's file display.
        std::shared_ptr<UltraCanvasFilerWidget> filerView;
        // In the listing's place: the Computer page, and the History and
        // Favorites lists with their choice of files or folders above them.
        // Made the first time they are asked for.
        std::shared_ptr<UltraCanvasContainer> listingFrame;
        std::shared_ptr<UltraCanvasComputerPage> computerPage;
        std::shared_ptr<UltraCanvasContainer> placesPane;
        std::shared_ptr<UltraCanvasSegmentedControl> placesKind;
        std::shared_ptr<UltraCanvasFilerWidget> placesView;
        // What the pane right of the tree shows.
        enum class ListingPage { Folder, Computer, History, Favorites };
        ListingPage shownPage = ListingPage::Folder;
        // The page History and Favorites lie over - a folder or the Computer
        // page - which comes back when they are switched off.
        ListingPage pageUnderPlaces = ListingPage::Folder;
        // The History and the Favorites as last read.
        struct PlacesLists;
        std::shared_ptr<PlacesLists> historyLists;
        std::shared_ptr<PlacesLists> favoritesLists;
        bool readingHistory = false;
        bool readingFavorites = false;
        // What Back and Forward step through: the folders shown, the newest
        // last, and the one that is up. "" stands for the Computer page.
        std::vector<std::string> visited;
        size_t visitedIndex = 0;
        bool steppingVisited = false;
        // Details / list / icon sizes for the listing.
        std::shared_ptr<UltraCanvasSegmentedControl> viewSelector;
        int viewIndex = 0;   // the view button chosen (remembered across dialogs)
        // Details column widths (remembered across dialogs).
        int sizeColumnWidth = 80;
        int typeColumnWidth = 105;
        int modifiedColumnWidth = 145;
        // The size the dialog opened at, once it is laid out: another one when
        // it closes is the user's, and is remembered.
        int openedWidth = 0;
        int openedHeight = 0;
        // ... which was a share of the screen (FileDialogSizing::PercentOfScreen).
        bool sizeFollowsScreen = false;
        std::shared_ptr<UltraCanvasTextInput> fileNameInput;
        // Save: the big icon of the type being saved, left of the name and
        // type rows with "Drag to Folder" under it, which is dragged onto a
        // folder to save there; and the Settings button at the end of the
        // type row (FileDialogConfig::saveSettingsButton).
        std::shared_ptr<UltraCanvasFileDragIcon> fileIcon;
        std::shared_ptr<UltraCanvasButton> saveSettingsButton;
        // The size chosen in the Settings for this save (GetSaveImageSize).
        FileSaveImageSize saveImageSize;
        std::shared_ptr<UltraCanvasDropdown> filterDropdown;
        // The filters as toggle buttons, in place of the dropdown, when
        // fileConfig.filterToggles is set; activeFilters holds the ones on.
        std::shared_ptr<UltraCanvasSegmentedControl> filterToggleBar;
        std::set<int> activeFilters;
        // What the user typed into the name field (its last path part,
        // trimmed): the listing shows only the entries whose name has it in,
        // in every folder the dialog goes to. Empty: no narrowing.
        std::string nameFilter;
        // A "Replace it?" question is showing: OK and activation wait for it.
        bool overwritePromptOpen = false;

        // Folder-tree nodes whose sub-folders have been read.
        std::set<std::string> loadedTreeNodes;
        // The drive roots shown in the tree, used to find the row of a folder.
        std::vector<std::string> treeDriveRoots;
        // Set while the dialog itself selects a tree row, so that selection is
        // not taken for the user navigating there.
        bool syncingTree = false;
        // The name the dialog put into the name field for the listing's
        // selection; while the field still holds it, OK takes the selection.
        std::string autoFileName;
        // A file of the listing was activated (double click, Enter) and is
        // accepted on the next loop pass, outside the widget's own handler;
        // OK in between must not accept a second time.
        bool activationPending = false;
        // Set while the dialog itself points the listing at a folder, so the
        // listing's path notification is not taken for the user's navigation.
        bool settingListingPath = false;
        // The tree row of the current folder is to be scrolled into view at
        // the next layout: before the first one the tree has no height.
        bool revealTreeSelectionPending = false;

    public:
        // Callbacks
        std::function<void(const std::string&)> onFileSelected;
        std::function<void(const std::vector<std::string>&)> onFilesSelected;
        std::function<void(const std::string&)> onDirectoryChanged;


        // Create dialog and window with config
        void CreateFileDialog(const FileDialogConfig& config);
        // Opens it at the size ULTRA OS settings has for file dialogs: the
        // user's own, or a percentage of the screen `parent` is on
        // (FileDialogSettings::SizeOn).
        void ShowModal(UltraCanvasWindowBase* parent = nullptr) override;

        // File-specific methods
        std::vector<std::string> GetSelectedFiles() const;
        std::string GetSelectedFile() const;
        std::string GetCurrentDirectory() const;
        void SetCurrentDirectory(const std::string& directory);
        void RefreshFileList();

        // Filter methods
        void SetFileFilters(const std::vector<FileFilter>& filters);
        void AddFileFilter(const FileFilter& filter);
        void AddFileFilter(const std::string& description, const std::vector<std::string>& extensions);
        void AddFileFilter(const std::string& description, const std::string& extension);
        int GetSelectedFilterIndex() const;
        void SetSelectedFilterIndex(int index);
        const std::vector<FileFilter>& GetFileFilters() const;

        // Options
        void SetShowHiddenFiles(bool show);
        bool GetShowHiddenFiles() const;
        void SetDefaultFileName(const std::string& fileName);
        std::string GetDefaultFileName() const;

        // Path helpers
        std::string GetSelectedFilePath() const;
        std::vector<std::string> GetSelectedFilePaths() const;

        // Save: the name of the file the dialog would write as things stand -
        // the name field's text with the chosen type's extension (and the
        // default extension), or "untitled" with them while the field is
        // empty. Its extension is the type the big icon beside the name and
        // type shows and the Settings button on the type row edits.
        std::string GetSaveTypeName() const;
        // Save: the pixel size chosen for this save in the Settings (the Size
        // row of a bitmap type), or IsOriginal() - none chosen, no picture
        // size given (FileDialogConfig::imageWidth), or a type that is not a
        // bitmap format.
        FileSaveImageSize GetSaveImageSize() const;

        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;
        // Remembers the view and the window size for the next file dialog.
        void PerformClose() override;
        // Escape while the Save icon is being dragged ends the drag, not the
        // dialog.
        bool OnEvent(const UCEvent& event) override;
        // The dialog's own look over the base dialog's: the footer band, the
        // frames, the field names and the accented Open / Save button.
        void ApplyTheme(const UltraCanvasTheme& theme) override;

    protected:
        // The name field takes the focus (the listing for a folder picker),
        // so typing a name works at once.
        void FocusInitialElement() override;
        // Colours the panel, the footer band and its divider, the frames, the
        // field names, the fields and the buttons from `theme`.
        void ApplyFileDialogLook(const UltraCanvasTheme& theme);
        // The toolbar's part of it, again when a button's page comes up, in
        // the theme the dialog was last given.
        void ApplyToolbarLook();
        std::shared_ptr<const UltraCanvasTheme> lookTheme;

        // ===== CONSTRUCTION =====
        void BuildFileInterface();
        void RebuildFilterDropdown();
        // Rebuilds the toggle buttons from fileConfig.filters and switches on
        // the default set (see FileDialogConfig::filterToggles).
        void RebuildFilterToggles();
        // Closes the dialog with `files` as the result, once Accept has
        // settled any overwrite question.
        void FinishAccept(const std::vector<std::string>& files);
        // True when the file name passes the type filter: the selected
        // dropdown entry, or any toggle that is on.
        bool MatchesTypeFilter(const std::string& fileName) const;
        // A Save name with the chosen type's extension (ApplySaveExtension):
        // the selected dropdown entry, or the first toggle that is on.
        std::string WithSaveExtension(const std::string& name) const;

        // ===== SAVE: ICON AND SETTINGS =====
        // Puts `text` into the name field - the dialog's own changes to the
        // name, which are not edits and so fire no onTextChanged - and brings
        // the icon and the Settings button along.
        void SetNameText(const std::string& text);
        // Points the icon and the Settings button at the type being saved,
        // after the name or the chosen type changed.
        void UpdateSaveTypeDecorations();
        // The icon was dropped on `target` at `windowPoint`: a folder of the
        // listing or the tree under it becomes the current folder.
        void OnFileIconDropped(UltraCanvasUIElement* target, const Point2Di& windowPoint);
        // The folder the icon was dropped on - here, or in another window or
        // program - becomes the one the file is saved in.
        void SaveIntoDroppedFolder(const std::string& folder);
        // Points the breadcrumb at currentDirectory, or at "Computer" alone
        // while that page is up.
        void ShowPathInBreadcrumb();
        // Puts the size and proportions of what is saved, in the type chosen,
        // under the type (pictureSizeLabel).
        void UpdatePictureSizeLabel();
        // The Settings button: the save settings of the type being saved,
        // and the picture's size for this save when the caller gave it.
        void ShowSaveTypeSettings();
        // The caller said how big the picture being saved is.
        bool HasPictureSize() const;

        // ===== FOLDER TREE =====
        void PopulateFolderTree();
        void AddFolderTreeNode(const std::string& parentId, const std::string& nodeId,
                               const std::string& label, const std::string& iconFile,
                               bool probeSubFolders);
        void LoadFolderTreeChildren(TreeNode* node);
        // Selects the tree row of the current folder, opening its ancestors.
        void SyncFolderTree();

        // ===== LISTING =====
        void OnListingSelectionChanged(const std::vector<FilerEntry>& selected);
        // The listing entered a folder of its own accord (double click, Enter).
        void OnListingPathChanged(const std::string& path);
        // Applies the file-type filter (and folders-only for a folder
        // picker) to the listing.
        void ApplyListingFilter();
        // The user edited the name field: the listing is narrowed to the
        // entries whose name has the typed name in (the listing's own
        // UltraCanvasFilerWidget::SetNameFilter), and a Save's icon and
        // Settings follow the name's type.
        void OnNameTyped(const std::string& text);
        void SetNameFilter(const std::string& typed);

        // The listing that has the selection: the folder's, the History's or
        // Favorites' list, or the Computer page's folder tiles.
        UltraCanvasFilerWidget* ActiveListing() const;
        // The sort button: a menu of what the listing is ordered by and which
        // way.
        void ShowSortMenu();
        // The listing's order changed - there, by a column header or the
        // context menu, or here: the button's arrow shows it.
        void OnListingSortChanged();
        // A file of the listing or of the History / Favorites list was
        // double-clicked: it is the answer.
        void AcceptActivatedFile(const std::string& path);

        // ===== COMPUTER, HISTORY, FAVORITES =====
        void ShowListingPage(ListingPage page);
        // The Computer page, as a step of Back and Forward.
        void ShowComputerPage();
        // The clock and the heart: shows the list, or what it lies over when
        // it is up already.
        void TogglePlaces(ListingPage page);
        void BuildComputerPage();
        void BuildPlacesPane();
        // Fills the list from what was last read, and reads it again off the
        // UI thread.
        void RefreshPlaces();
        void ShowPlacesEntries();
        void ReadPlaces(ListingPage page);
        // Whether a folder is shown that a name typed is a name in: not while
        // the Computer page is up.
        bool HasCurrentFolder() const;
        // Greys out what does nothing on the page shown - and OK while there
        // is no folder to open or save in.
        void UpdateToolbar();
        void UpdateOkButton();
        // A selection the listing put into the name field goes with it.
        void DropListingSelection();
        // In the home folder the listing says how much it leaves out.
        void UpdateHiddenNotice();

        // ===== NAVIGATION =====
        // Notes `place` (a folder, "" for the Computer page) as shown.
        void RecordVisited(const std::string& place);
        // Back (-1) or Forward (+1).
        void StepVisited(int by);
        // Makes `directory` the current folder. syncTree: select its row in
        // the folder tree (false when the tree is where the user chose it).
        bool GoToDirectory(const std::string& directory, bool syncTree);
        void NavigateToDirectory(const std::string& dirName);
        void NavigateToParentDirectory();
        void HandleOkButton();
        // Closes the dialog with `files` (names in the current folder, or
        // absolute paths) as the result.
        void Accept(const std::vector<std::string>& files);

        // File helpers
        bool IsFileMatchingFilter(const std::string& fileName) const;
        std::string GetFileExtension(const std::string& fileName) const;
        std::string CombinePath(const std::string& dir, const std::string& file) const;
    };
} // namespace UltraCanvas
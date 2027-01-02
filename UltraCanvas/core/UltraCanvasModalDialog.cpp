// core/UltraCanvasModalDialog.cpp
// Implementation of cross-platform modal dialog system - Window-based
// Supports switching between native OS dialogs and internal UltraCanvas dialogs
// Author: UltraCanvas Framework

#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"          // GetResourcesDir
#include "UltraCanvasUtils.h"           // NormalizePath, GetWellKnownUserFolders
#include "UltraCanvasVolumeMonitor.h"   // ListMountedVolumes
#include "UltraCanvasFilerWidget.h"     // the file dialog's listing
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasFileDialogSettings.h"
#include "UltraCanvasFilerPins.h"         // UltraFiler's pinned folders, atop the tree
#include "UltraCanvasFilerHistory.h"      // ... what was used lately, behind the clock
#include "UltraCanvasFilerHome.h"         // ... and how it shows the home folder
#include "UltraCanvasComputerPage.h"      // behind the Computer button
#include "UltraCanvasFileLoader.h"       // NotifyRecentFile, save settings
#include "UltraCanvasBreadcrumb.h"       // the path, as UltraFiler shows it
#include "UltraCanvasFileDragIcon.h"     // the Save dialog's file icon
#include "UltraCanvasMenu.h"             // the sort button's menu
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <fmt/os.h>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <exception>
#include <map>
#include <numeric>
#include <thread>
#include <utility>
#include "UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"

namespace UltraCanvas {

// ===== STATIC MEMBER DEFINITIONS =====
    std::vector<std::shared_ptr<UltraCanvasModalDialog>> UltraCanvasDialogManager::activeDialogs;
    bool UltraCanvasDialogManager::enabled = true;
    bool UltraCanvasDialogManager::useNativeDialogs = false;  // Default to internal dialogs
    DialogConfig UltraCanvasDialogManager::defaultConfig;
    InputDialogConfig UltraCanvasDialogManager::defaultInputConfig;
    FileDialogConfig UltraCanvasDialogManager::defaultFileConfig;

    namespace {
        // The type badge's mark: its letter, or for a success dialog a drawn
        // check, shown as an inline image. The bundled UI font has no "✓",
        // and where no fallback font has one either it showed as a hex box.
        void SetTypeIconMark(UltraCanvasLabel& label, const std::string& mark, float fontSize) {
            if (mark != "\xE2\x9C\x93") {   // ✓
                label.SetInlineImages({});
                label.SetAccessibleName("");
                label.SetText(mark);
                return;
            }
            LabelInlineImage check;
            check.byteOffset = 0;
            check.width = check.height = fontSize * 1.4f;
            check.image = UCImage::Get(NormalizePath(GetResourcesDir() + "media/icons/clipboard/check.svg"));
            check.align = LabelInlineImageAlign::Middle;
            label.SetText("\xEF\xBF\xBC");   // U+FFFC, the image's place
            label.SetInlineImages({ check });
            label.SetAccessibleName(Tr("Success"));
        }
    }

// ===== MODAL DIALOG IMPLEMENTATION =====

    void UltraCanvasModalDialog::CreateDialog(const DialogConfig& config) {
        dialogConfig = config;
        UltraCanvasWindow::Create(dialogConfig);
        ApplyTypeDefaults();

        // Build layout-based UI structure
        if (dialogConfig.dialogType != DialogType::Custom) {
            BuildDialogLayout();
        }
        // A dialog that follows by default takes the theme once its
        // sections and buttons exist (a file dialog again after its browser)
        ApplyThemeIfFollowing();
    }

    void UltraCanvasModalDialog::BuildDialogLayout() {
        // Window: vertical flex; content stretches, footer is fixed height.
        this->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        CreateContentSection();
        CreateFooterSection();

        // Content grows to fill; footer is fixed.
        contentSection->layoutItem.SetFlexGrow(1);

        WireButtonCallbacks();
    }

    void UltraCanvasModalDialog::CreateContentSection() {
        contentSection = std::make_shared<UltraCanvasContainer>(
                "ContentSection");
        contentSection->SetBackgroundColor(dialogConfig.backgroundColor);
        contentSection->SetPadding(static_cast<int>(style.padding));

        // Row flex for icon + message.
        contentSection->layout.SetFlexRow()
                              .SetFlexGap(style.iconMessageSpacing)
                              .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        // ===== ICON BADGE =====
        // A disc of the type colour's tint with the type's glyph drawn in the
        // type colour on it (UpdateIconAppearance).
        iconContainer = std::make_shared<UltraCanvasContainer>(
                "IconContainer", 0, 0,
                style.iconSize, style.iconSize);
        {
            ContainerStyle badgeStyle = iconContainer->GetContainerStyle();
            badgeStyle.autoShowScrollbars = false;
            badgeStyle.forceShowVerticalScrollbar = false;
            badgeStyle.forceShowHorizontalScrollbar = false;
            iconContainer->SetContainerStyle(badgeStyle);
        }
        iconContainer->layoutItem.SetFlexShrink(0);

        // Center the glyph inside.
        iconContainer->layout.SetFlexColumn()
                .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
                             .SetFlexAlignItems(CSSLayout::AlignItems::Center);

        iconImage = std::make_shared<UltraCanvasImageElement>(
                "IconGlyph", 0, 0, style.iconGlyphSize, style.iconGlyphSize);
        iconImage->size.width = CSSLayout::Dimension::Px(style.iconGlyphSize);
        iconImage->size.height = CSSLayout::Dimension::Px(style.iconGlyphSize);
        iconImage->layoutItem.SetFlexShrink(0);
        iconImage->SetFitMode(ImageFitMode::Contain);

        // The letter, for a glyph whose file is missing
        iconLabel = std::make_shared<UltraCanvasLabel>("IconLabel");
        iconLabel->SetFontSize(style.iconFontSize);
        iconLabel->SetFontWeight(FontWeight::Bold);
        iconLabel->SetAlignment(TextAlignment::Center);
        iconLabel->SetSize(style.iconSize, style.iconSize);

        iconContainer->AddChild(iconImage);
        iconContainer->AddChild(iconLabel);
        contentSection->AddChild(iconContainer);
        iconContainer->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        // Apply the configured icon visibility. Hiding is display:none, not
        // merely invisible, so the icon reserves neither a column nor the flex
        // gap after it: the message — and anything AddDialogElement() puts in
        // it — gets the full content width and centres in the window.
        UpdateIconAppearance();

        // ===== MESSAGE CONTAINER =====
        messageContainer = std::make_shared<UltraCanvasContainer>(
                "MessageContainer");
        // The message area supplies its own scrollbar, so the container that
        // holds it must never raise a second one of its own.
        {
            ContainerStyle mcStyle = messageContainer->GetContainerStyle();
            mcStyle.autoShowScrollbars = false;
            mcStyle.forceShowVerticalScrollbar = false;
            mcStyle.forceShowHorizontalScrollbar = false;
            messageContainer->SetContainerStyle(mcStyle);
        }

        messageContainer->layout.SetFlexColumn()
                                .SetFlexGap(style.sectionSpacing / 2)
                                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        // The heading over the message: one short line in bold, wrapped when
        // it is longer than the column. Hidden (no room, no gap) while empty.
        headingLabel = std::make_shared<UltraCanvasLabel>("DialogHeading");
        headingLabel->SetFontWeight(FontWeight::Bold);
        headingLabel->SetWrap(TextWrap::WrapWord);
        headingLabel->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
        headingLabel->layoutItem.SetFlexShrink(0);
        messageContainer->AddChild(headingLabel);
        UpdateHeading();

        // Read-only, word-wrapping Markdown message area. It fills the content
        // box (flex-grow) so that when the dialog is capped to the monitor the
        // text taller than the box scrolls inside the area itself.
        messageArea = std::make_shared<UltraCanvasTextArea>("MessageArea");
        messageArea->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        messageArea->SetReadOnly(true);
        messageArea->SetWordWrap(true);
        messageArea->SetShowLineNumbers(false);
        messageArea->SetHighlightCurrentLine(false);
        messageArea->SetBackgroundColor(dialogConfig.backgroundColor);
        messageArea->SetFontSize(style.messageFontSize);
        messageArea->SetTextColor(style.messageTextColor);
        messageArea->SetText(ComposeMessageMarkdown(), false);
        messageContainer->AddChild(messageArea);
        messageArea->layoutItem.SetFlexGrow(1);
        // The heading's text starts where the message's does: the area keeps
        // its text a padding in from its edge.
        {
            const float inset = messageArea->GetStyle().textPadding;
            headingLabel->SetPadding(0.0f, inset, 0.0f, inset);
        }

        contentSection->AddChild(messageContainer);
        messageContainer->layoutItem.SetFlexGrow(1);

        AddChild(contentSection);
    }

    // Combine the plain message and the optional details line into a single
    // Markdown source. Both are already rendered as Markdown, so existing
    // plain-text callers are unaffected; details are separated by a blank line.
    std::string UltraCanvasModalDialog::ComposeMessageMarkdown() const {
        std::string md = dialogConfig.message;
        if (!dialogConfig.details.empty()) {
            if (!md.empty()) md += "\n\n";
            md += dialogConfig.details;
        }
        return md;
    }

    void UltraCanvasModalDialog::CreateFooterSection() {
        footerSection = std::make_shared<UltraCanvasContainer>(
                "FooterSection", 0, 0, 0, style.buttonAreaHeight);
        // A band of its own under a hairline (UpdateFooterLook colours it)
        footerSection->SetBackgroundColor(style.footerColor);
        footerSection->SetBorderTop(1.0f, style.footerLineColor);
        // SetPadding(vertical, horizontal): the button row is only
        // buttonAreaHeight (50px) tall, so vertical padding must be the SMALL
        // value — the taller value belongs on the horizontal axis. Passing the
        // large value as vertical padding left <buttonHeight of content height,
        // pushing the button out of the footer's content box and triggering a
        // spurious vertical scrollbar in the button area.
        footerSection->SetPadding(static_cast<int>(std::max(4.0f, (style.buttonAreaHeight - style.buttonHeight) / 2.0f)),
                                  static_cast<int>(style.padding));

        // The footer is a fixed button bar, never a scroll region: keep its
        // scrollbars off so no residual overflow can raise one (same convention
        // as UltraCanvasToolbar).
        ContainerStyle footerStyle = footerSection->GetContainerStyle();
        footerStyle.autoShowScrollbars = false;
        footerStyle.forceShowVerticalScrollbar = false;
        footerStyle.forceShowHorizontalScrollbar = false;
        footerSection->SetContainerStyle(footerStyle);

        // The buttons at the trailing edge, the default answer last
        footerSection->layout.SetFlexRow()
                .SetFlexGap(style.buttonSpacing)
                .SetFlexJustifyContent(CSSLayout::JustifyContent::FlexEnd)
                             .SetFlexAlignItems(CSSLayout::AlignItems::Center);

        CreateDialogButtons();
        for (auto& entry : dialogButtons) {
            footerSection->AddChild(entry.button);
        }
        AddChild(footerSection);
        UpdateFooterLook();
    }

    // A footer button is as wide as its label needs, never narrower than the
    // configured button width. The fixed width alone ellipsized every label
    // longer than "Cancel" — "Continue" reached the user as "Conti…".
    void UltraCanvasModalDialog::SizeButtonToLabel(
            const std::shared_ptr<UltraCanvasButton>& button) {
        if (!button) return;
        button->size.width = CSSLayout::Dimension::Auto();
        CSSLayout::BoxConstraints limits =
                button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(style.buttonWidth);
        button->boxConstraints = limits;
        button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    }

    void UltraCanvasModalDialog::ApplyButtonFont(
            const std::shared_ptr<UltraCanvasButton>& button) {
        if (!button || style.buttonFontSize <= 0.0f) return;
        button->SetFontSize(style.buttonFontSize);
    }

    void UltraCanvasModalDialog::CreateDialogButtons() {
        // Clear existing buttons
        dialogButtons.clear();

        int buttonMask = static_cast<int>(dialogConfig.buttons);

        auto addButton = [this](DialogButton btn, const std::string& text) {
            auto button = std::make_shared<UltraCanvasButton>(
                    fmt::format("DialogBtn_{}", static_cast<int>(btn)), 0, 0,
                    static_cast<long>(style.buttonWidth), static_cast<long>(style.buttonHeight));
            button->SetText(text);
            SizeButtonToLabel(button);
            ApplyButtonFont(button);
            dialogButtons.push_back(DialogButtonEntry{button, btn, ButtonToResult(btn)});
        };

        // Left to right: the answers that back out, then the ones that go
        // ahead, the affirmative one last at the trailing edge, where the
        // eye ends and the default answer sits ("No  Cancel  Yes",
        // "Cancel  OK").
        if (buttonMask & static_cast<int>(DialogButton::No)) {
            addButton(DialogButton::No, Tr("No"));
        }
        if (buttonMask & static_cast<int>(DialogButton::Abort)) {
            addButton(DialogButton::Abort, Tr("Abort"));
        }
        if (buttonMask & static_cast<int>(DialogButton::Ignore)) {
            addButton(DialogButton::Ignore, Tr("Ignore"));
        }
        if (buttonMask & static_cast<int>(DialogButton::Cancel)) {
            addButton(DialogButton::Cancel, Tr("Cancel"));
        }
        if (buttonMask & static_cast<int>(DialogButton::Retry)) {
            addButton(DialogButton::Retry, Tr("Retry"));
        }
        if (buttonMask & static_cast<int>(DialogButton::Yes)) {
            addButton(DialogButton::Yes, Tr("Yes"));
        }
        if (buttonMask & static_cast<int>(DialogButton::OK)) {
            addButton(DialogButton::OK, Tr("OK"));
        }

        AssignButtonMnemonics();
    }

    void UltraCanvasModalDialog::WireButtonCallbacks() {
        for (auto& entry : dialogButtons) {
            DialogButton btnType = entry.type;
            entry.button->onClick = [this, btnType]() {
                OnDialogButtonClick(btnType);
            };
        }
    }

// ===== MNEMONICS =====
    void UltraCanvasModalDialog::AssignButtonMnemonics() {
        for (auto& entry : dialogButtons) {
            entry.mnemonic = 0;
            entry.button->SetMnemonicIndex(-1);
        }
        if (!dialogConfig.useButtonMnemonics) return;

        std::vector<char> taken;
        auto isTaken = [&taken](char c) {
            return std::find(taken.begin(), taken.end(), c) != taken.end();
        };

        for (auto& entry : dialogButtons) {
            const std::string& label = entry.button->GetText();

            // Prefer the label's own initial ("OK" -> O, "Cancel" -> C), then
            // the initial of any later word, then any remaining letter. The
            // standard button sets never collide on the first pass; the later
            // passes only matter for custom labels ("Cancel" + "Close").
            std::vector<size_t> candidates;
            for (size_t i = 0; i < label.size(); ++i) {
                unsigned char ch = static_cast<unsigned char>(label[i]);
                if (ch >= 0x80 || !std::isalnum(ch)) continue;
                bool wordStart = (i == 0) || !std::isalnum(static_cast<unsigned char>(label[i - 1]));
                if (wordStart) candidates.push_back(i);
            }
            for (size_t i = 0; i < label.size(); ++i) {
                unsigned char ch = static_cast<unsigned char>(label[i]);
                if (ch >= 0x80 || !std::isalnum(ch)) continue;
                if (std::find(candidates.begin(), candidates.end(), i) == candidates.end()) {
                    candidates.push_back(i);
                }
            }

            for (size_t index : candidates) {
                char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(label[index])));
                if (isTaken(letter)) continue;
                entry.button->SetMnemonicIndex(static_cast<int>(index));
                entry.mnemonic = entry.button->GetMnemonicChar();
                if (entry.mnemonic) taken.push_back(entry.mnemonic);
                break;
            }
        }
    }

    UltraCanvasModalDialog::DialogButtonEntry* UltraCanvasModalDialog::FindButtonByMnemonic(char letter) {
        unsigned char wanted = static_cast<unsigned char>(letter);
        if (wanted >= 0x80 || !std::isalnum(wanted)) return nullptr;
        char upper = static_cast<char>(std::toupper(wanted));

        for (auto& entry : dialogButtons) {
            if (entry.mnemonic && entry.mnemonic == upper) return &entry;
        }
        return nullptr;
    }

    UltraCanvasModalDialog::DialogButtonEntry* UltraCanvasModalDialog::FindButtonEntry(DialogButton button) {
        // NoneButton is what custom buttons carry, so it must never match.
        if (button == DialogButton::NoneButton) return nullptr;
        for (auto& entry : dialogButtons) {
            if (entry.type == button) return &entry;
        }
        return nullptr;
    }

    const UltraCanvasModalDialog::DialogButtonEntry* UltraCanvasModalDialog::FindButtonEntry(DialogButton button) const {
        if (button == DialogButton::NoneButton) return nullptr;
        for (const auto& entry : dialogButtons) {
            if (entry.type == button) return &entry;
        }
        return nullptr;
    }

    UltraCanvasModalDialog::DialogButtonEntry* UltraCanvasModalDialog::FindDefaultButtonEntry() {
        auto usable = [](DialogButtonEntry* entry) {
            return entry && entry->button->IsVisible() && !entry->button->IsDisabled();
        };

        // A custom button given the Default role is the answer Return means,
        // whatever the configured default says (which cannot name it).
        for (auto& candidate : dialogButtons) {
            if ((candidate.role == DialogButtonRole::Default ||
                 candidate.role == DialogButtonRole::DestructiveDefault) &&
                usable(&candidate))
                return &candidate;
        }

        auto* entry = FindButtonEntry(dialogConfig.defaultButton);
        if (usable(entry)) return entry;

        // The configured default (OK by default) is not on this dialog, so fall
        // back to whichever affirmative button it does carry — Enter on a
        // Yes/No/Cancel question should mean Yes, not the first button in the
        // row, which is Cancel.
        for (DialogButton candidate : {DialogButton::OK, DialogButton::Yes,
                                       DialogButton::Retry, DialogButton::Apply,
                                       DialogButton::Close}) {
            auto* fallback = FindButtonEntry(candidate);
            if (usable(fallback)) return fallback;
        }

        for (auto& candidate : dialogButtons) {
            if (usable(&candidate)) return &candidate;
        }
        return nullptr;
    }

    void UltraCanvasModalDialog::ActivateButtonEntry(DialogButtonEntry& entry) {
        if (entry.button->onClick) {
            entry.button->onClick();
        } else {
            CloseDialog(entry.result);
        }
    }

    UltraCanvasModalDialog::DialogButtonEntry* UltraCanvasModalDialog::FindCancelButtonEntry() {
        if (auto* configured = FindButtonEntry(dialogConfig.cancelButton)) return configured;
        // A custom button given the Cancel role ("Stop", "Cancel").
        for (auto& candidate : dialogButtons)
            if (candidate.role == DialogButtonRole::Cancel) return &candidate;

        // No explicit cancel button in this dialog; fall back to whichever
        // dismissive button it does carry so Escape maps to a real action.
        for (DialogButton candidate : {DialogButton::Cancel, DialogButton::No,
                                       DialogButton::Close, DialogButton::Abort,
                                       DialogButton::Ignore}) {
            if (auto* entry = FindButtonEntry(candidate)) return entry;
        }
        return nullptr;
    }

    bool UltraCanvasModalDialog::SetButtonMnemonic(DialogButton button, char letter) {
        auto* entry = FindButtonEntry(button);
        if (!entry || !entry->button->SetMnemonicChar(letter)) return false;
        entry->mnemonic = entry->button->GetMnemonicChar();
        return entry->mnemonic != 0;
    }

    char UltraCanvasModalDialog::GetButtonMnemonic(DialogButton button) const {
        const auto* entry = FindButtonEntry(button);
        return entry ? entry->mnemonic : 0;
    }

    bool UltraCanvasModalDialog::ActivateButton(DialogButton button) {
        auto* entry = FindButtonEntry(button);
        if (!entry || !entry->button->IsVisible() || entry->button->IsDisabled()) return false;

        ActivateButtonEntry(*entry);
        return true;
    }

    void UltraCanvasModalDialog::SetDialogTitle(const std::string& title) {
        dialogConfig.title = title;
        SetWindowTitle(title);
    }

    void UltraCanvasModalDialog::SetHeading(const std::string& heading) {
        dialogConfig.heading = heading;
        UpdateHeading();
        InvalidateLayout();
    }

    std::string UltraCanvasModalDialog::GetHeading() const {
        return dialogConfig.heading;
    }

    void UltraCanvasModalDialog::UpdateHeading() {
        if (!headingLabel) return;
        headingLabel->SetText(dialogConfig.heading);
        headingLabel->SetFontSize(style.headingFontSize);
        headingLabel->SetTextColor(style.headingTextColor);
        headingLabel->SetVisible(!dialogConfig.heading.empty());
    }

    void UltraCanvasModalDialog::SetMessage(const std::string& message) {
        dialogConfig.message = message;
        if (messageArea) {
            messageArea->SetText(ComposeMessageMarkdown(), false);
        }
    }

    void UltraCanvasModalDialog::SetDetails(const std::string& details) {
        dialogConfig.details = details;
        if (messageArea) {
            messageArea->SetText(ComposeMessageMarkdown(), false);
        }
    }

    void UltraCanvasModalDialog::SetDialogType(DialogType type) {
        dialogConfig.dialogType = type;
        UpdateIconAppearance();
        ApplyTypeDefaults();
    }

    void UltraCanvasModalDialog::SetIconVisible(bool visible) {
        if (dialogConfig.showIcon == visible) return;
        dialogConfig.showIcon = visible;
        UpdateIconAppearance();
        InvalidateLayout();
    }

    bool UltraCanvasModalDialog::IsIconVisible() const {
        return dialogConfig.showIcon &&
               dialogConfig.dialogType != DialogType::Custom;
    }

    void UltraCanvasModalDialog::SetMessageVisible(bool visible) {
        if (!messageArea || messageArea->IsVisible() == visible) return;
        messageArea->SetVisible(visible);
        InvalidateLayout();
    }

    bool UltraCanvasModalDialog::IsMessageVisible() const {
        return messageArea && messageArea->IsVisible();
    }

    void UltraCanvasModalDialog::SetDialogButtons(DialogButtons buttons) {
        dialogConfig.buttons = buttons;

        // Remove old buttons from footer
        if (footerSection) {
            for (auto& entry : dialogButtons) {
                footerSection->RemoveChild(entry.button);
            }
        }

        // Recreate buttons
        CreateDialogButtons();

        if (footerSection) {
            footerSection->ClearChildren();
            footerSection->layout.SetFlexRow()
                                 .SetFlexGap(style.buttonSpacing)
                                 .SetFlexAlignItems(CSSLayout::AlignItems::Center);
            footerSection->AddStretchSpacer(1);
            for (auto& entry : dialogButtons) {
                footerSection->AddChild(entry.button);
            }
        }

        WireButtonCallbacks();
        UpdateFooterLook();
    }

    void UltraCanvasModalDialog::SetDefaultButton(DialogButton button) {
        dialogConfig.defaultButton = button;
        UpdateFooterLook();
    }

    void UltraCanvasModalDialog::SetStyle(const ModalDialogStyle& dialogStyle) {
        if (!IsApplyingTheme()) {
            // A host that sets the dialog's type sizes (the Filer's 9, the
            // Save settings at the Save dialog's size) keeps the theme's
            // colours: only a style that changes the colours stops the
            // following, as every element's SetStyle does. The sizes given
            // are kept through every theme change after (ApplyTheme), as a
            // label keeps the size set with SetFontSize.
            if (dialogStyle.messageTextColor != style.messageTextColor ||
                dialogStyle.detailsTextColor != style.detailsTextColor) {
                StyleSetByHand();
            }
            if (dialogStyle.messageFontSize != style.messageFontSize) messageFontSizeByHand = true;
            if (dialogStyle.detailsFontSize != style.detailsFontSize) detailsFontSizeByHand = true;
        }
        style = dialogStyle;

        // Apply style to components
        if (messageArea) {
            messageArea->SetFontSize(style.messageFontSize);
            messageArea->SetTextColor(style.messageTextColor);
        }
        for (auto& entry : dialogButtons) ApplyButtonFont(entry.button);

        UpdateHeading();
        UpdateIconAppearance();
    }

    std::string UltraCanvasModalDialog::GetDialogTitle() const {
        return dialogConfig.title;
    }

    std::string UltraCanvasModalDialog::GetMessage() const {
        return dialogConfig.message;
    }

    std::string UltraCanvasModalDialog::GetDetails() const {
        return dialogConfig.details;
    }

    DialogType UltraCanvasModalDialog::GetDialogType() const {
        return dialogConfig.dialogType;
    }

    DialogButtons UltraCanvasModalDialog::GetDialogButtons() const {
        return dialogConfig.buttons;
    }

    DialogButton UltraCanvasModalDialog::GetDefaultButton() const {
        return dialogConfig.defaultButton;
    }

    ModalDialogStyle UltraCanvasModalDialog::GetStyle() const {
        return style;
    }

    void UltraCanvasModalDialog::ShowModal(UltraCanvasWindowBase* parent) {
        // Resolve the window the dialog belongs to. When the caller passes no
        // parent, fall back to the application's focused window, then to any
        // visible non-dialog window, so the dialog always opens on the monitor
        // the application is running on instead of wherever the window manager
        // decides to place it.
        UltraCanvasWindowBase* reference = parent ? parent : FindActiveWindow(this);
        auto* app = UltraCanvasApplication::GetInstance();
        if (reference == this) reference = nullptr;

        if (reference) {
            // Lets the window manager keep the dialog above its parent and
            // treat it as belonging to the parent's monitor.
            SetTransientParent(reference);
        }

        // Fit the dialog height to the message before we position it, so the
        // centering below uses the final size.
        AutoSizeToContent();

        switch (dialogConfig.position) {
            case DialogPosition::CenterParent:
                // Centered over the reference window, clamped to its monitor;
                // falls back to centering on the screen when there is none.
                CenterOnParent(reference);
                break;
            case DialogPosition::Center:
                // Centered on the monitor the reference window resides on.
                CenterOnScreenOfWindow(reference);
                break;
            default:
                break;
        }

        // Register with dialog manager
        UltraCanvasDialogManager::RegisterDialog(
                std::dynamic_pointer_cast<UltraCanvasModalDialog>(shared_from_this()));

        // Whatever was still held down belongs to the action that opened the
        // dialog, not to the dialog. Remember those keys so their remaining
        // events (including the KeyUp that would otherwise click the freshly
        // focused default button) are dropped instead of delivered.
        pendingHeldKeys.clear();
        if (dialogConfig.clearPendingInput && app) {
            pendingHeldKeys = app->GetPressedKeys();
        }
        InstallKeyboardHandling();

        // Show the window
        Show();

        FocusInitialElement();
    }

    void UltraCanvasModalDialog::AutoSizeToContent() {
        if (!autoSizeHeight || !messageArea || !messageContainer) return;
        auto* ctx = GetRenderContext();
        if (!ctx) return;  // headless / creation failed — keep the configured size

        // The size the dialog is going to get. GetWidth()/GetHeight() read the
        // root element's bounds, which follow a SetWindowSize() only at the
        // next render (DoResize), so they cannot carry a width chosen here:
        // the final resize below once read the old width back from them and
        // narrowed the dialog again.
        int width  = static_cast<int>(GetWidth());
        int height = static_cast<int>(GetHeight());

        // Run a layout pass at a given size so the message area receives a
        // definite content width; its wrapped/Markdown height is meaningless
        // until then. Nothing is drawn here. The window's own bounds are put
        // back afterwards: DoResize() resizes the surface only when they
        // differ from the requested size.
        const Rect2Df shownBounds = finalBounds;
        auto layoutPass = [this, &shownBounds](int w, int h) {
            CSSLayout::LayoutContext lctx;
            lctx.viewportWidth  = static_cast<float>(w);
            lctx.viewportHeight = static_cast<float>(h);
            CSSLayout::MeasureConstraints mc{
                    { CSSLayout::ConstraintMode::Exact, static_cast<float>(w) },
                    { CSSLayout::ConstraintMode::Exact, static_cast<float>(h) }
            };
            Measure(mc, lctx);
            Arrange(Rect2Df{shownBounds.x, shownBounds.y,
                            static_cast<float>(w), static_cast<float>(h)}, lctx);
        };
        layoutPass(width, height);

        // The footer first: its elements do not shrink, so a checkbox and
        // four labelled buttons that together need more than the configured
        // width run off the right edge, and the last button is simply gone -
        // in German or Finnish already with three or four buttons. Widen the
        // dialog to what the row needs (up to most of the monitor) and lay
        // out again, since the message wraps at the new width. A caller
        // therefore gives the width the message reads well at, never a width
        // worked out from its button labels.
        int screenW = 0, screenH = 0;
        GetScreenSize(screenW, screenH);
        {
            int desiredWidth = static_cast<int>(std::ceil(FooterContentWidth()));
            if (screenW > 0) desiredWidth = std::min(desiredWidth,
                                                     static_cast<int>(screenW * 0.9f));
            if (dialogConfig.maxWidth > 0) desiredWidth = std::min(desiredWidth,
                                                                   dialogConfig.maxWidth);
            if (desiredWidth > width) {
                width = desiredWidth;
                InvalidateLayout();
                layoutPass(width, height);
            }
        }

        // A hidden message area - a dialog of controls only - takes no room:
        // measured, its one empty line and the slack under it left a gap
        // above the buttons.
        const bool showsMessage = messageArea->IsVisible();
        float textHeight = showsMessage ? messageArea->MeasureContentHeight() : 0.0f;

        // Everything AddDialogElement() put below the message — switches, radio
        // rows, an input label — sits in the same column and needs its own room.
        // Without counting it the dialog is sized for the text alone and the
        // message area, being the one flexible child, is squeezed to a sliver:
        // the caller's message and details then simply are not readable.
        float extrasHeight = 0.0f;
        int   extrasCount  = 0;
        for (const auto& child : messageContainer->GetChildren()) {
            if (!child || child.get() == messageArea.get()) continue;
            if (!child->IsVisible()) continue;
            extrasHeight += child->GetHeight();
            ++extrasCount;
        }
        if (extrasCount > 0)
            extrasHeight += 0.5f * style.sectionSpacing * static_cast<float>(extrasCount);

        // Desired client height = content padding + the taller of the icon and
        // the text (plus the extra elements) + the button bar. textPadding (5px)
        // is baked into the area's own content box, so add a little slack so the
        // last line clears it.
        // The icon only sets a floor for the content block while it is shown;
        // an icon-less dialog is as tall as its own content needs.
        const float iconBlock = IsIconVisible() ? style.iconSize : 0.0f;
        float contentBlock = std::max(iconBlock,
                                      (showsMessage ? textHeight + 10.0f : 0.0f) + extrasHeight);
        int desired = static_cast<int>(std::ceil(
                2.0f * style.padding + contentBlock + style.buttonAreaHeight));

        // Clamp between the configured minimum and (most of) the monitor. Past
        // the cap the message area scrolls instead of the window growing.
        int minH = std::max(dialogConfig.minHeight,
                            static_cast<int>(2.0f * style.padding + iconBlock + style.buttonAreaHeight));
        int capH = desired;
        if (screenH > 0) capH = static_cast<int>(screenH * 0.85f);
        if (dialogConfig.maxHeight > 0) capH = std::min(capH, dialogConfig.maxHeight);
        capH = std::max(capH, minH);

        int newHeight = std::clamp(desired, minH, capH);

        // The probe passes above arranged the root at the size they tried;
        // give it back the bounds it is shown at, so DoResize() still sees the
        // change and resizes the surface.
        finalBounds = shownBounds;
        if (width != static_cast<int>(GetWidth()) || newHeight != static_cast<int>(GetHeight())) {
            // Updates config_ + native size + flags a resize; the next render
            // re-arranges everything (and the area scrolls if it was capped).
            SetWindowSize(width, newHeight);
        }
        // The manual Measure/Arrange above validated layout at a trial size;
        // force a fresh pass so the final size propagates to the sections.
        InvalidateLayout();
    }

    float UltraCanvasModalDialog::FooterContentWidth() const {
        if (!footerSection) return 0.0f;
        // The row as laid out: each element at the width it measured itself
        // to (a label-sized button, an explicitly sized checkbox), the
        // spacer at whatever it got - zero once the row overflows - and the
        // footer's own horizontal padding on both sides.
        float width = 2.0f * style.padding;
        int visible = 0;
        for (const auto& child : footerSection->GetChildren()) {
            if (!child || !child->IsVisible()) continue;
            if (child.get() == footerSpacer.get()) continue;
            width += child->GetWidth();
            ++visible;
        }
        if (visible > 1) width += style.buttonSpacing * static_cast<float>(visible - 1);
        if (footerSpacer && footerSpacer->IsVisible()) width += style.buttonSpacing;
        return width;
    }

    void UltraCanvasModalDialog::PerformClose() {
        // Unregister from dialog manager
        UltraCanvasDialogManager::UnregisterDialog(
                std::dynamic_pointer_cast<UltraCanvasModalDialog>(shared_from_this()));

        ResetKeyboardState();

        // The dialog was usually dismissed by a key that is still physically
        // down. Forgetting the keyboard state stops the window that regains
        // focus from treating that key as held, and stops its release from
        // being read as a keystroke aimed at it.
        if (dialogConfig.clearPendingInput) {
            if (auto* app = UltraCanvasApplication::GetInstance()) {
                app->ClearKeyboardState();
            }
        }

        UltraCanvasWindow::PerformClose();

        if (onResult) {
            onResult(result);
        }
    }

    void UltraCanvasModalDialog::CloseDialog(DialogResult dialogResult) {
        result = dialogResult;
        Close();
    }

    bool UltraCanvasModalDialog::OnEvent(const UCEvent& event) {
        // Reached only after the focused element declined the key, so a focused
        // button still owns Return/Space and a multiline field still owns Return.
        if (event.type == UCEventType::KeyDown) {
            if (dialogConfig.closeOnEscape && event.virtualKey == UCKeys::Escape) {
                // Go through the dialog's own cancel button when it has one, so
                // the result and any handler match what clicking it would do.
                if (auto* entry = FindCancelButtonEntry()) {
                    ActivateButtonEntry(*entry);
                } else {
                    CloseDialog(DialogResult::Cancel);
                }
                return true;
            }

            if (dialogConfig.activateDefaultOnEnter &&
                (event.virtualKey == UCKeys::Return || event.virtualKey == UCKeys::Enter) &&
                !event.ctrl && !event.alt && !event.meta) {
                if (auto* entry = FindDefaultButtonEntry()) {
                    ActivateButtonEntry(*entry);
                    return true;
                }
            }
        }
        return UltraCanvasWindow::OnEvent(event);
    }

// ===== KEYBOARD HANDLING =====
    void UltraCanvasModalDialog::InstallKeyboardHandling() {
        if (!keyboardFilterId.empty()) return;

        keyboardFilterId = fmt::format("UltraCanvasModalDialogKeys_{}", static_cast<const void*>(this));
        InstallEventFilter(keyboardFilterId,
                           [this](const UCEvent& event) { return HandleDialogKeyEvent(event); },
                           {UCEventType::KeyDown, UCEventType::KeyUp, UCEventType::TextInput});
    }

    void UltraCanvasModalDialog::ResetKeyboardState() {
        pendingHeldKeys.clear();
    }

    bool UltraCanvasModalDialog::ShouldSwallowStaleInput(const UCEvent& event) {
        if (pendingHeldKeys.empty()) return false;

        auto it = std::find(pendingHeldKeys.begin(), pendingHeldKeys.end(), event.virtualKey);
        if (it == pendingHeldKeys.end()) {
            // A key the user pressed after the dialog appeared: real input, and
            // proof that the earlier keys are no longer part of this gesture.
            if (event.type == UCEventType::KeyDown) pendingHeldKeys.clear();
            return false;
        }

        // Releasing the key ends the gesture that was in flight; the next press
        // of it is genuine input for this dialog.
        if (event.type == UCEventType::KeyUp) pendingHeldKeys.erase(it);
        return true;
    }

    bool UltraCanvasModalDialog::HandleDialogKeyEvent(const UCEvent& event) {
        if (!event.IsKeyboardEvent()) return false;
        // The filter outlives each showing of the dialog (see ResetKeyboardState),
        // so ignore anything that arrives while it is not on screen.
        if (!IsVisible()) return false;

        if (dialogConfig.clearPendingInput && ShouldSwallowStaleInput(event)) {
            return true;
        }

        if (!dialogConfig.useButtonMnemonics || event.type != UCEventType::KeyDown) {
            return false;
        }
        if (event.ctrl || event.meta) return false;

        // Alt+letter is the mnemonic everywhere. A bare letter is one too, but
        // only while nothing in the dialog is waiting to have text typed into it.
        if (!event.alt && HasEditableTextField()) return false;

        unsigned char key = static_cast<unsigned char>(event.virtualKey);
        if (key >= 0x80 || !std::isalnum(key)) return false;

        auto* entry = FindButtonByMnemonic(static_cast<char>(key));
        if (!entry || !entry->button->IsVisible() || entry->button->IsDisabled()) return false;

        ActivateButtonEntry(*entry);
        return true;
    }

    bool UltraCanvasModalDialog::HasEditableTextField() const {
        // The message area is a read-only Markdown view, so it does not count;
        // an input dialog's field does.
        std::function<bool(const UltraCanvasContainer*)> scan =
                [&scan](const UltraCanvasContainer* container) -> bool {
            for (const auto& child : container->GetChildren()) {
                auto* element = child.get();
                if (!element || !element->IsVisible() || element->IsDisabled()) continue;

                if (auto* input = dynamic_cast<UltraCanvasTextInput*>(element)) {
                    if (!input->IsReadOnly()) return true;
                }
                if (auto* area = dynamic_cast<UltraCanvasTextArea*>(element)) {
                    if (!area->IsReadOnly()) return true;
                }
                if (auto* childContainer = dynamic_cast<UltraCanvasContainer*>(element)) {
                    if (scan(childContainer)) return true;
                }
            }
            return false;
        };
        return scan(this);
    }

    void UltraCanvasModalDialog::FocusInitialElement() {
        // Focusing the default button gives it a focus ring and makes Space and
        // Return act on it directly, without going through the dialog.
        if (auto* entry = FindDefaultButtonEntry()) {
            SetFocusedElement(entry->button.get());
        }
    }

    bool UltraCanvasModalDialog::IsModalDialog() const {
        return dialogConfig.modal;
    }

    DialogResult UltraCanvasModalDialog::GetResult() const {
        return result;
    }

    void UltraCanvasModalDialog::AddDialogElement(std::shared_ptr<UltraCanvasUIElement> element) {
        if (element && messageContainer) {
            messageContainer->AddChild(element);
        }
    }

    void UltraCanvasModalDialog::RemoveDialogElement(std::shared_ptr<UltraCanvasUIElement> element) {
        if (element && messageContainer) {
            messageContainer->RemoveChild(element);
        }
    }

    void UltraCanvasModalDialog::ClearDialogElements() {
        if (messageContainer) {
            messageContainer->ClearChildren();
            messageContainer->layout.SetFlexColumn()
                                    .SetFlexGap(style.sectionSpacing / 2)
                                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            if (headingLabel) messageContainer->AddChild(headingLabel);
            messageContainer->AddChild(messageArea);
            messageArea->layoutItem.SetFlexGrow(1);
        }
    }

    void UltraCanvasModalDialog::RenderCustomContent(IRenderContext* ctx, const Rect2Di& dirtyRect) {
        // With layout-based architecture, child components render themselves
        // via the container's Render() call. No manual drawing needed here.
        // The contentSection and footerSection are already children of the window.
    }

    DialogResult UltraCanvasModalDialog::ButtonToResult(DialogButton button) {
        switch (button) {
            case DialogButton::OK:     return DialogResult::OK;
            case DialogButton::Cancel: return DialogResult::Cancel;
            case DialogButton::Yes:    return DialogResult::Yes;
            case DialogButton::No:     return DialogResult::No;
            case DialogButton::Retry:  return DialogResult::Retry;
            case DialogButton::Abort:  return DialogResult::Abort;
            case DialogButton::Ignore: return DialogResult::Ignore;
            case DialogButton::Apply:  return DialogResult::Apply;
            case DialogButton::Close:  return DialogResult::Close;
            case DialogButton::Help:   return DialogResult::Help;
            default:                   return DialogResult::NoResult;
        }
    }

    void UltraCanvasModalDialog::OnDialogButtonClick(DialogButton button) {
        CloseDialog(ButtonToResult(button));
    }

    void UltraCanvasModalDialog::UpdateIconAppearance() {
        const Color ink = GetTypeColor();
        if (iconContainer) {
            iconContainer->SetBackgroundColor(GetTypeTint());
            iconContainer->SetBorderRadius(style.iconSize / 2.0f);
            iconContainer->SetVisible(dialogConfig.showIcon &&
                                      dialogConfig.dialogType != DialogType::Custom);
        }
        // The glyph, drawn as a mask in the type colour; the letter instead
        // while its file cannot be read (an application that ships only
        // some of media/icons).
        bool glyphShown = false;
        if (iconImage) {
            const std::string path = GetTypeIconPath();
            if (path != iconImagePath) {
                iconImagePath = path;
                iconImage->SetVisible(!path.empty() && iconImage->LoadFromFile(path));
            }
            glyphShown = iconImage->IsVisible();
            iconImage->SetMaskColor(ink);
            iconImage->SetAccessibleName(dialogConfig.title);
        }
        if (iconLabel) {
            SetTypeIconMark(*iconLabel, GetTypeIcon(), style.iconFontSize);
            iconLabel->SetFontSize(style.iconFontSize);
            iconLabel->SetTextColor(ink);
            iconLabel->SetVisible(!glyphShown);
        }
    }

    void UltraCanvasModalDialog::UpdateMessageContent() {
        if (messageArea) {
            messageArea->SetText(ComposeMessageMarkdown(), false);
        }
    }

    std::string UltraCanvasModalDialog::GetButtonText(DialogButton button) const {
        switch (button) {
            case DialogButton::OK:     return Tr("OK");
            case DialogButton::Cancel: return Tr("Cancel");
            case DialogButton::Yes:    return Tr("Yes");
            case DialogButton::No:     return Tr("No");
            case DialogButton::Apply:  return Tr("Apply");
            case DialogButton::Close:  return Tr("Close");
            case DialogButton::Help:   return Tr("Help");
            case DialogButton::Retry:  return Tr("Retry");
            case DialogButton::Ignore: return Tr("Ignore");
            case DialogButton::Abort:  return Tr("Abort");
            default:                   return "";
        }
    }

    Color UltraCanvasModalDialog::GetTypeColor() const {
        // Each pair is the light look's and the dark look's: the dark one
        // lighter, so the glyph reads on a dark tint. Light values for a
        // dialog that does not follow the theme.
        const UltraCanvasTheme* theme = GetFollowTheme() ? &UltraCanvasTheme::Current() : nullptr;
        const bool dark = theme && theme->dark;
        const char* role = nullptr;
        Color fallback = Colors::Gray;
        switch (dialogConfig.dialogType) {
            case DialogType::Information:
                role = "dialog.information";
                fallback = theme ? theme->roles.accent : Color(47, 111, 235);
                break;
            case DialogType::Successful:
                role = "dialog.success";
                fallback = dark ? Color(76, 195, 138) : Color(31, 138, 76);
                break;
            case DialogType::Question:
                role = "dialog.question";
                fallback = dark ? Color(160, 140, 240) : Color(91, 68, 201);
                break;
            case DialogType::Warning:
                role = "dialog.warning";
                fallback = dark ? Color(240, 179, 87) : Color(168, 98, 0);
                break;
            case DialogType::Error:
                role = "dialog.error";
                fallback = theme ? theme->roles.danger : Color(201, 48, 59);
                break;
            default:
                if (theme) fallback = theme->roles.inkMuted;
                break;
        }
        return (theme && role) ? theme->Role(role, fallback) : fallback;
    }

    Color UltraCanvasModalDialog::GetTypeTint() const {
        const bool dark = GetFollowTheme() && UltraCanvasTheme::Current().dark;
        const Color ink = GetTypeColor();
        const Color panel = dialogConfig.backgroundColor;
        const float amount = dark ? 0.16f : 0.12f;
        auto mix = [amount](uint8_t over, uint8_t under) {
            return static_cast<uint8_t>(std::lround(under + (over - under) * amount));
        };
        return Color(mix(ink.r, panel.r), mix(ink.g, panel.g), mix(ink.b, panel.b), 255);
    }

    std::string UltraCanvasModalDialog::GetTypeIconPath() const {
        const char* name = nullptr;
        switch (dialogConfig.dialogType) {
            case DialogType::Information: name = "information"; break;
            case DialogType::Successful:  name = "success"; break;
            case DialogType::Question:    name = "question"; break;
            case DialogType::Warning:     name = "warning"; break;
            case DialogType::Error:       name = "error"; break;
            default:                      return "";
        }
        return NormalizePath(GetResourcesDir() + "media/icons/dialog/" + name + ".svg");
    }

    void UltraCanvasModalDialog::UpdateFooterLook(const UltraCanvasTheme* applied) {
        const bool themed = applied || GetFollowTheme();
        const UltraCanvasTheme& theme = applied ? *applied : UltraCanvasTheme::Current();
        if (footerSection) {
            footerSection->SetBackgroundColor(themed ? theme.roles.ground : style.footerColor);
            footerSection->SetBorderTop(1.0f, themed ? theme.roles.line : style.footerLineColor);
        }

        // The answer Return gives, whether or not it can be pressed now: an
        // OK greyed out until the input is valid stays the accented one.
        const DialogButtonEntry* defaultEntry = nullptr;
        for (const auto& entry : dialogButtons) {
            if (entry.role == DialogButtonRole::Default ||
                entry.role == DialogButtonRole::DestructiveDefault) { defaultEntry = &entry; break; }
        }
        if (!defaultEntry) defaultEntry = FindButtonEntry(dialogConfig.defaultButton);
        if (!defaultEntry) {
            for (DialogButton candidate : {DialogButton::OK, DialogButton::Yes,
                                           DialogButton::Retry, DialogButton::Apply,
                                           DialogButton::Close}) {
                if ((defaultEntry = FindButtonEntry(candidate))) break;
            }
        }

        for (auto& entry : dialogButtons) {
            if (!entry.button) continue;
            ButtonStyle look;
            if (entry.role == DialogButtonRole::DestructiveDefault) {
                look = ButtonStyles::DangerStyle();
            } else if (entry.role == DialogButtonRole::Destructive) {
                if (themed) {
                    look = DestructiveOutlineStyle(theme, ButtonStyles::Default());
                } else {
                    look.borderColor      = Color(201, 48, 59, 255);
                    look.borderWidth      = 1.5f;
                    look.normalTextColor  = Color(180, 38, 47, 255);
                    look.hoverTextColor   = Color(180, 38, 47, 255);
                    look.pressedTextColor = Colors::White;
                    look.hoverColor       = Color(251, 229, 230, 255);
                    look.pressedColor     = Color(201, 48, 59, 255);
                }
            } else {
                const bool primary = &entry == defaultEntry;
                if (themed) {
                    look = ButtonStyle::FromTheme(theme, ButtonStyles::Default(),
                                                  primary ? ButtonVariant::Primary : ButtonVariant::Standard);
                } else {
                    look = primary ? ButtonStyles::PrimaryStyle() : ButtonStyles::Default();
                }
            }
            look.cornerRadius = style.buttonCornerRadius;
            entry.button->SetStyle(look);
            // ButtonStyle::FromTheme and the presets carry a size of their
            // own: the dialog's button size (buttonFontSize) goes back on.
            ApplyButtonFont(entry.button);
        }
    }

    std::string UltraCanvasModalDialog::GetTypeIcon() const {
        switch (dialogConfig.dialogType) {
            case DialogType::Information: return "i";
            case DialogType::Successful:     return "\xE2\x9C\x93";  // check mark (U+2713)
            case DialogType::Question:    return "?";
            case DialogType::Warning:     return "!";
            case DialogType::Error:       return "X";
            case DialogType::Custom:
            default:                      return "*";
        }
    }

    void UltraCanvasModalDialog::ApplyTypeDefaults() {
        switch (dialogConfig.dialogType) {
            case DialogType::Information:
                if (dialogConfig.title == "Dialog") dialogConfig.title = Tr("Information");
                break;
            case DialogType::Successful:
                if (dialogConfig.title == "Dialog") dialogConfig.title = Tr("Success");
                break;
            case DialogType::Question:
                if (dialogConfig.title == "Dialog") dialogConfig.title = Tr("Question");
                break;
            case DialogType::Warning:
                if (dialogConfig.title == "Dialog") dialogConfig.title = Tr("Warning");
                break;
            case DialogType::Error:
                if (dialogConfig.title == "Dialog") dialogConfig.title = Tr("Error");
                break;
            default:
                break;
        }
    }

    void UltraCanvasModalDialog::AddCustomButton(const std::string& text, DialogResult buttonResult,
                                                 std::function<void()> callback) {
        AddCustomButton(text, buttonResult, DialogButtonRole::Normal, std::move(callback));
    }

    void UltraCanvasModalDialog::AddCustomButton(const std::string& text, DialogResult buttonResult,
                                                 DialogButtonRole role,
                                                 std::function<void()> callback) {
        auto button = std::make_shared<UltraCanvasButton>(
                "DialogBtn_Custom_" + text, 0, 0,
                static_cast<long>(style.buttonWidth), static_cast<long>(style.buttonHeight));
        button->SetText(text);
        SizeButtonToLabel(button);
        button->onClick = [this, buttonResult, callback]() {
            if (callback) callback();
            CloseDialog(buttonResult);
        };
        DialogButtonEntry entry{button, DialogButton::NoneButton, buttonResult};
        entry.role = role;
        dialogButtons.push_back(std::move(entry));

        // The new label needs a letter that none of the existing buttons uses,
        // which can only be decided across the whole set.
        AssignButtonMnemonics();

        if (footerSection) {
            footerSection->AddChild(button);
        }
        // The role's look - the default answer in the accent colour, a
        // destructive one in red, filled when it is also the default, an
        // outline beside the default - and the default moves to this button
        // when it is one.
        UpdateFooterLook();
    }

    void UltraCanvasModalDialog::AddFooterElement(std::shared_ptr<UltraCanvasUIElement> element) {
        if (!element || !footerSection) return;
        element->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        footerElements.push_back(element);
        // The bar was a centred row of buttons. With something at its left it
        // becomes: the elements, a spacer that takes the slack, the buttons -
        // rebuilt in that order, since the buttons are already in it.
        if (!footerSpacer) {
            footerSpacer = std::make_shared<UltraCanvasContainer>("FooterSpacer");
            footerSpacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            footerSpacer->size.height = CSSLayout::Dimension::Px(1);
            footerSection->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::FlexStart);
        }
        footerSection->ClearChildren();
        for (const auto& e : footerElements) footerSection->AddChild(e);
        footerSection->AddChild(footerSpacer);
        for (auto& entry : dialogButtons) footerSection->AddChild(entry.button);
    }

    void UltraCanvasModalDialog::SetButtonDisabled(DialogButton button, bool disabled) {
        if (auto* entry = FindButtonEntry(button)) {
            entry->button->SetDisabled(disabled);
        }
    }

    void UltraCanvasModalDialog::SetButtonVisible(DialogButton button, bool buttonVisible) {
        if (auto* entry = FindButtonEntry(button)) {
            entry->button->SetVisible(buttonVisible);
        }
    }
    void UltraCanvasInputDialog::CreateInputDialog(const InputDialogConfig &config) {
        inputConfig = config;
        // The configured height is the floor AutoSizeToContent grows from
        DialogConfig sized = config;
        sized.minHeight = std::max(sized.minHeight, sized.height);
        CreateDialog(sized);

        // The prompt is the message area's: it wraps, and the dialog is as
        // tall as the prompt and the field under it need (AutoSizeToContent
        // counts both), never shorter than the configured height, which is
        // also the window's minimum. Until 2026-11 the height was fixed and
        // the prompt was shown by a one-line label instead, so a prompt
        // longer than the window was wide ended in an ellipsis and squeezed
        // the icon to a sliver beside it.
        // A config with a message of its own keeps it; the input label is
        // then the field's caption (SetupInputField).
        if (!HasOwnMessage()) SetMessage(inputConfig.inputLabel);
        SetDialogButtons(DialogButtons::OKCancel);

        SetupInputField();
    }

    bool UltraCanvasInputDialog::HasOwnMessage() const {
        return !inputConfig.message.empty() && inputConfig.message != inputConfig.inputLabel;
    }

    std::string UltraCanvasInputDialog::GetInputValue() const {
        return inputValue;
    }

    void UltraCanvasInputDialog::SetInputValue(const std::string& value) {
        inputValue = value;
        if (textInput) {
            textInput->SetText(value);
        }
        ValidateInput();
    }

    bool UltraCanvasInputDialog::IsInputValid() const {
        return isValid;
    }

    void UltraCanvasInputDialog::ValidateInput() {
        isValid = true;

        if (static_cast<int>(inputValue.length()) < inputConfig.minLength ||
            static_cast<int>(inputValue.length()) > inputConfig.maxLength) {
            isValid = false;
        }

        if (isValid && inputConfig.validator) {
            isValid = inputConfig.validator(inputValue);
        }
    }

    void UltraCanvasInputDialog::SetupInputField() {
        // The field's caption, only where the dialog has a message of its
        // own above it; otherwise the input label is that message already.
        // It wraps like the message does.
        if (HasOwnMessage() && !inputConfig.inputLabel.empty()) {
            inputLabel = std::make_shared<UltraCanvasLabel>("InputLabel", inputConfig.inputLabel);
            inputLabel->SetFontSize(style.messageFontSize);
            inputLabel->SetWrap(TextWrap::WrapWord);
            inputLabel->size.height = CSSLayout::Dimension::Auto();
            inputLabel->layoutItem.SetFlexShrink(0);
        }

        // Create text input. It keeps its height whatever the prompt needs:
        // the message area is the part that gives way, and scrolls.
        textInput = std::make_shared<UltraCanvasTextInput>("InputField", 0, 0, 300, 25);
        textInput->size.height = CSSLayout::Dimension::Px(25);
        textInput->layoutItem.SetFlexShrink(0);
        textInput->SetText(inputConfig.defaultValue);
        textInput->SetPlaceholder(inputConfig.inputPlaceholder);
        inputValue = inputConfig.defaultValue;

        switch (inputConfig.inputType) {
            case InputType::Password:
                textInput->SetInputType(TextInputType::Password);
                break;
            case InputType::Number:
                textInput->SetInputType(TextInputType::Number);
                break;
            case InputType::Email:
                textInput->SetInputType(TextInputType::Email);
                break;
            default:
                textInput->SetInputType(TextInputType::Text);
                break;
        }

        textInput->onTextChanged = [this](const std::string& newText) {
            OnInputChanged(newText);
        };

        // A picture centred above the field and its caption - the lock of an
        // Unlock dialog - in the message's colour, so it follows the theme.
        if (!inputConfig.iconAboveInput.empty()) {
            const float side = std::max(8.0f, inputConfig.iconAboveInputSize);
            inputIcon = std::make_shared<UltraCanvasImageElement>("InputIcon", 0, 0, side, side);
            if (inputIcon->LoadFromFile(inputConfig.iconAboveInput)) {
                inputIcon->size.width = CSSLayout::Dimension::Px(side);
                inputIcon->size.height = CSSLayout::Dimension::Px(side);
                inputIcon->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
                inputIcon->SetFitMode(ImageFitMode::Contain);
                inputIcon->SetMaskColor(style.messageTextColor);
            } else {
                inputIcon.reset();   // a missing picture leaves no empty gap
            }
        }

        // Add to content via layout
        if (inputIcon) AddDialogElement(inputIcon);
        if (inputLabel) AddDialogElement(inputLabel);
        AddDialogElement(textInput);

        ValidateInput();
    }

    void UltraCanvasInputDialog::ApplyTheme(const UltraCanvasTheme& theme) {
        UltraCanvasModalDialog::ApplyTheme(theme);
        if (inputIcon) inputIcon->SetMaskColor(style.messageTextColor);
    }

    void UltraCanvasInputDialog::FocusInitialElement() {
        if (textInput && textInput->IsVisible() && !textInput->IsDisabled()) {
            SetFocusedElement(textInput.get());
            return;
        }
        UltraCanvasModalDialog::FocusInitialElement();
    }

    void UltraCanvasInputDialog::OnInputChanged(const std::string& text) {
        inputValue = text;
        ValidateInput();

        if (inputConfig.onInputChanged) {
            inputConfig.onInputChanged(text);
        }
    }

    void UltraCanvasInputDialog::OnInputValidation() {
    }

// ===== SAVE NAMES =====
    namespace {
        // An extension as a filter lists it, lower case and without a dot.
        std::string BareLowerExtension(const std::string& ext) {
            size_t start = 0;
            while (start < ext.size() && ext[start] == '.') ++start;
            std::string bare = ext.substr(start);
            for (char& c : bare) {
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            }
            return bare;
        }

        bool TakesAllFiles(const FileFilter& filter) {
            for (const std::string& ext : filter.extensions) {
                if (BareLowerExtension(ext) == "*") return true;
            }
            return false;
        }

        // The length of ".ext" at the end of `leaf` (lower case), or 0 when
        // the leaf does not end in it. A leaf that is nothing but the
        // extension (".png") is a name, not a name with an extension.
        size_t ExtensionSuffixLength(const std::string& leaf, const std::string& ext) {
            const std::string bare = BareLowerExtension(ext);
            if (bare.empty() || bare == "*") return 0;
            const std::string suffix = "." + bare;
            if (leaf.size() <= suffix.size()) return 0;
            return leaf.compare(leaf.size() - suffix.size(), suffix.size(), suffix) == 0
                   ? suffix.size() : 0;
        }

        // The last path component of `name`, in lower case.
        std::string LowerLeaf(const std::string& name) {
            const size_t sep = name.find_last_of("/\\");
            std::string leaf = sep == std::string::npos ? name : name.substr(sep + 1);
            for (char& c : leaf) {
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            }
            return leaf;
        }

        bool EndsInExtensionOf(const std::string& leaf, const FileFilter& filter) {
            for (const std::string& ext : filter.extensions) {
                if (ExtensionSuffixLength(leaf, ext) > 0) return true;
            }
            return false;
        }

    }

    std::string ApplySaveExtension(const std::string& name, const FileFilter& type,
                                   const std::vector<FileFilter>& offered) {
        if (TakesAllFiles(type)) return name;
        std::string first;
        for (const std::string& ext : type.extensions) {
            size_t start = 0;
            while (start < ext.size() && ext[start] == '.') ++start;
            if (start < ext.size()) { first = ext.substr(start); break; }
        }
        if (first.empty()) return name;

        // "photo." is "photo": Windows drops trailing dots from a file name.
        const size_t sep = name.find_last_of("/\\");
        const size_t leafStart = sep == std::string::npos ? 0 : sep + 1;
        std::string result = name;
        while (result.size() > leafStart && result.back() == '.') result.pop_back();
        if (result.size() == leafStart) return name;   // no file name to extend

        const std::string leaf = LowerLeaf(result);
        if (EndsInExtensionOf(leaf, type)) return result;

        // The extension of another type on offer gives way to the chosen
        // one's; the longest that matches, so ".tar.gz" goes whole.
        size_t swap = 0;
        for (const FileFilter& other : offered) {
            for (const std::string& ext : other.extensions) {
                swap = std::max(swap, ExtensionSuffixLength(leaf, ext));
            }
        }
        result.erase(result.size() - swap);
        return result + "." + first;
    }

    int FindFilterForName(const std::string& name, const std::vector<FileFilter>& filters) {
        const std::string leaf = LowerLeaf(name);
        for (size_t i = 0; i < filters.size(); ++i) {
            if (!TakesAllFiles(filters[i]) && EndsInExtensionOf(leaf, filters[i])) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    std::string ApplyDefaultExtension(const std::string& name, const std::string& extension) {
        size_t start = 0;
        while (start < extension.size() && extension[start] == '.') ++start;
        if (start == extension.size()) return name;
        const size_t sep = name.find_last_of("/\\");
        const size_t leafStart = sep == std::string::npos ? 0 : sep + 1;
        std::string result = name;
        while (result.size() > leafStart && result.back() == '.') result.pop_back();
        if (result.size() == leafStart) return name;   // no file name to extend
        const size_t dot = result.find_last_of('.');
        if (dot != std::string::npos && dot > leafStart) return result;
        return result + "." + extension.substr(start);
    }

    std::string InvalidFileNameReason(const std::string& name, FileNameRules rules) {
        if (rules == FileNameRules::Host) {
#if defined(_WIN32) || defined(_WIN64)
            rules = FileNameRules::Windows;
#else
            rules = FileNameRules::Posix;
#endif
        }
        const bool windows = rules == FileNameRules::Windows;
        if (name.empty()) return "is empty";
        if (name == "." || name == "..") return "names a folder, not a file";

        // NAME_MAX is 255 bytes on POSIX; Windows counts 255 UTF-16 units,
        // which is 255 characters outside the supplementary planes.
        size_t length = 0;
        for (size_t i = 0; i < name.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(name[i]);
            if (!windows) { ++length; continue; }
            if ((c & 0xC0) == 0x80) continue;      // continuation byte
            length += c >= 0xF0 ? 2 : 1;           // 4-byte sequence: a surrogate pair
        }
        if (length > 255) return "is longer than a file name can be";

        for (const char ch : name) {
            const unsigned char c = static_cast<unsigned char>(ch);
            if (c < 0x20 || c == 0x7F) return "contains a control character";
            if (ch == '/') return "contains \"/\"";
            if (windows && std::strchr("<>:\"\\|?*", ch)) {
                return std::string("contains \"") + ch + "\"";
            }
        }
        if (windows) {
            if (name.back() == '.' || name.back() == ' ') {
                return name.back() == '.' ? "ends in a dot" : "ends in a space";
            }
            // The device names are reserved whatever follows the first dot.
            std::string stem = name.substr(0, name.find('.'));
            while (!stem.empty() && stem.back() == ' ') stem.pop_back();
            for (char& c : stem) {
                if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            }
            static const char* const kDevices[] = {"CON", "PRN", "AUX", "NUL"};
            bool device = false;
            for (const char* d : kDevices) device = device || stem == d;
            if (stem.size() == 4 && (stem.compare(0, 3, "COM") == 0 || stem.compare(0, 3, "LPT") == 0) &&
                stem[3] >= '1' && stem[3] <= '9') {
                device = true;
            }
            if (device) return "is a name Windows keeps for a device";
        }
        return std::string();
    }

// ===== FILE DIALOG IMPLEMENTATION =====
    namespace {
        // Folder-tree node ids. The same folder can be reached from a pin,
        // from a place ("Documents") and from its drive, so an id is a tag
        // naming the branch plus the folder's path; a placeholder child (the
        // expander of a folder whose sub-folders have not been read yet) gets
        // its own tag. The "Pinned" header is no folder and has no tag.
        constexpr const char* kTreeRootId = "fd-root";
        constexpr const char* kPinnedSectionId = "fd-pinned";
        constexpr char kPinTag = 'n';
        constexpr char kPlaceTag = 'p';
        constexpr char kDriveTag = 'd';
        constexpr char kPlaceholderTag = '~';

        std::string TreeNodeId(char tag, const std::string& path) {
            return std::string(1, tag) + "|" + path;
        }
        char TreeNodeTag(const std::string& id) {
            return id.size() > 1 && id[1] == '|' ? id[0] : '\0';
        }
        std::string TreeNodePath(const std::string& id) {
            return id.size() > 1 && id[1] == '|' ? id.substr(2) : std::string();
        }
        // A row that is a folder: a pin, a place, a drive or a folder in one.
        bool IsFolderNode(const std::string& id) {
            const char tag = TreeNodeTag(id);
            return tag == kPinTag || tag == kPlaceTag || tag == kDriveTag;
        }
        // The same folder however the path was written: "/home/me/" is
        // "/home/me".
        bool SameFolder(const std::string& a, const std::string& b) {
            auto normal = [](const std::string& utf8) {
                std::filesystem::path p = PathFromUtf8(utf8).lexically_normal();
                if (!p.has_filename() && p.has_relative_path()) p = p.parent_path();
                return p;
            };
            return normal(a) == normal(b);
        }

        std::string FileDialogIconPath(const std::string& file) {
            return NormalizePath(GetResourcesDir() + "media/icons/" + file);
        }

        // UTF-8, as the dialog's paths are - on Windows from the wide
        // environment, where getenv would answer in the ANSI code page.
        std::string UserHomeDirectory() {
#if defined(_WIN32) || defined(_WIN64)
            return GetEnvUtf8("USERPROFILE");
#else
            return GetEnvUtf8("HOME");
#endif
        }

        // Is `folder` (absolute) a place no user keeps files, so a dialog with
        // nothing remembered should not open there? The working directory is
        // a good first folder - for a program started from a terminal it is
        // where the user was asked to work - but not the root of the file
        // system, where Finder starts a macOS application, nor the Windows
        // folder, where a packaged Windows application (MSIX) starts
        // (System32), as does one started by a service.
        bool IsSystemStartFolder(const std::filesystem::path& folder) {
            if (folder.empty() || folder == folder.root_path()) return true;
#if defined(_WIN32) || defined(_WIN64)
            std::string windowsFolder = GetEnvUtf8("SystemRoot");
            if (windowsFolder.empty()) windowsFolder = GetEnvUtf8("windir");
            if (windowsFolder.empty()) return false;
            auto lowerAscii = [](std::string text) {
                for (char& c : text)
                    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                return text;
            };
            const std::string inside = lowerAscii(PathToUtf8(folder.lexically_normal()));
            std::string windows = lowerAscii(PathToUtf8(PathFromUtf8(windowsFolder).lexically_normal()));
            while (!windows.empty() && (windows.back() == '\\' || windows.back() == '/')) windows.pop_back();
            if (windows.empty()) return false;
            return inside == windows ||
                   (inside.size() > windows.size() && inside.compare(0, windows.size(), windows) == 0 &&
                    (inside[windows.size()] == '\\' || inside[windows.size()] == '/'));
#else
            return false;
#endif
        }

        bool IsHiddenName(const std::string& name) {
            return !name.empty() && name[0] == '.';
        }

        // The sub-folders of `folder`, sorted as the user reads them.
        std::vector<std::string> SubFolderNames(const std::string& folder, bool showHidden) {
            std::vector<std::string> names;
            std::error_code ec;
            for (std::filesystem::directory_iterator it(PathFromUtf8(folder), ec), end;
                 it != end && !ec; it.increment(ec)) {
                std::error_code dec;
                if (!it->is_directory(dec) || dec) continue;
                std::string name = PathToUtf8(it->path().filename());
                if (!showHidden && IsHiddenName(name)) continue;
                names.push_back(std::move(name));
            }
            std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
                return UltraLocalisation::CompareText(a, b) < 0;
            });
            return names;
        }

        // Stops at the first sub-folder: whether a row needs an expander.
        bool HasSubFolders(const std::string& folder, bool showHidden) {
            std::error_code ec;
            for (std::filesystem::directory_iterator it(PathFromUtf8(folder), ec), end;
                 it != end && !ec; it.increment(ec)) {
                std::error_code dec;
                if (!it->is_directory(dec) || dec) continue;
                if (!showHidden && IsHiddenName(PathToUtf8(it->path().filename()))) continue;
                return true;
            }
            return false;
        }

        // `path` relative to `root`, or empty when it is not inside it.
        std::filesystem::path RelativeInside(const std::filesystem::path& path,
                                             const std::filesystem::path& root) {
            std::filesystem::path rel = path.lexically_relative(root);
            if (rel.empty() || *rel.begin() == "..") return {};
            return rel;
        }

        // The listing's layouts, in the order of the view buttons.
        const FilerViewType kFileDialogViews[] = {
                FilerViewType::Details, FilerViewType::List,
                FilerViewType::ThumbnailsSmall, FilerViewType::ThumbnailsMedium,
                FilerViewType::ThumbnailsBig, FilerViewType::ThumbnailsMaximized};
        constexpr int kFileDialogViewCount = 6;

        // How many entries the History and Favorites lists show: UltraFiler's
        // own default for a list ("Limit of entries").
        constexpr size_t kPlacesLimit = 300;

        // The folder tree's share of it: what is left shows the Details
        // columns whole, and two drives of the Computer page side by side.
        constexpr float kFolderTreeWidth = 260.0f;

        // Bounds for what is written back (FileDialogSettings ignores values
        // outside them when it reads the file).
        constexpr int kFileDialogMinColumn = 44;     // the widget's own minimum
        // The Save dialog's file icon, and the block it sits in with its
        // "Drag to Folder" caption, left of the name and type rows.
        constexpr int kSaveIconSize = 64;
        constexpr int kSaveIconBlockWidth = 96;
        // The fields and buttons, the names written above the fields, and the
        // space round the browser.
        constexpr int kFileDialogFieldHeight = 32;
        constexpr int kFileDialogLabelHeight = 18;
        constexpr int kFileDialogLabelGap = 4;
        constexpr int kFileDialogPadding = 20;
        constexpr float kFileDialogCornerRadius = ThemeRadius::Control;
        constexpr float kFileDialogFrameRadius = ThemeRadius::Surface;
        constexpr int kFileDialogMaxColumn = 2000;

        // The icons of the well-known folders (Documents, Pictures ...), as
        // UltraFiler shows them. Asked for every folder the listing draws, so
        // where the platform puts them - a registry read per folder on
        // Windows, xdg-user-dirs on Linux - is looked up once: they do not
        // move while the application runs.
        std::string WellKnownFolderIcon(const std::string& path) {
            static const std::map<std::string, std::string> byFolder = [] {
                std::map<std::string, std::string> icons;
                for (const UserFolderInfo& folder : GetWellKnownUserFolders()) {
                    if (!IsFilerHomeMainFolder(folder.kind)) continue;
                    const std::string icon = FileDialogIconPath(UserFolderIconFile(folder.kind));
                    icons.emplace(FilerHistoryPathKey(folder.path), icon);
                    // The listing names a folder by its real path.
                    std::error_code ec;
                    const std::filesystem::path real =
                            std::filesystem::canonical(PathFromUtf8(folder.path), ec);
                    if (!ec) icons.emplace(FilerHistoryPathKey(PathToUtf8(real)), icon);
                }
                return icons;
            }();
            const auto it = byFolder.find(FilerHistoryPathKey(path));
            return it == byFolder.end() ? std::string() : it->second;
        }

        // The entries of `paths` that are there, folders or files, in their
        // order. Asks the disk: worker threads only.
        std::vector<FilerEntry> EntriesThatAreThere(const std::vector<std::string>& paths,
                                                    bool folders, FilerDiskProbe& disk) {
            std::vector<FilerEntry> entries;
            for (const std::string& path : paths) {
                if (entries.size() >= kPlacesLimit) break;
                // The probe first: it asks a drive that is gone only once.
                std::filesystem::file_status status;
                if (!disk.StatusOf(PathFromUtf8(path), status)) continue;
                FilerEntry entry;
                if ((status.type() == std::filesystem::file_type::directory) != folders ||
                    !UltraCanvasFilerWidget::StatEntryForPath(path, entry)) continue;
                entries.push_back(std::move(entry));
            }
            return entries;
        }

        // The name the running application registered with
        // UltraCanvasApplication::Initialize: the key of its own last folder.
        std::string CurrentApplicationName() {
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            return app ? app->GetAppName() : std::string();
        }
    } // namespace

    // What the History and Favorites pages list, as read off the UI thread.
    struct UltraCanvasFileDialog::PlacesLists {
        std::vector<FilerEntry> files;
        std::vector<FilerEntry> folders;
    };

    namespace {
        // The monitor `window` is on, in the units of a window's size. Its
        // bounds come in those of a window's position - physical pixels on
        // X11 and Windows, points on macOS - which the window's own size in
        // both tells apart.
        Size2Di LogicalScreenSize(const UltraCanvasWindowBase& window) {
            int x = 0, y = 0, width = 0, height = 0;
            window.GetScreenBounds(x, y, width, height);
            int nativeWidth = 0, nativeHeight = 0, ownWidth = 0, ownHeight = 0;
            window.GetNativeWindowSize(nativeWidth, nativeHeight);
            window.GetWindowSize(ownWidth, ownHeight);
            if (nativeWidth <= 0 || ownWidth <= 0) return Size2Di(width, height);
            const double scale = static_cast<double>(ownWidth) / nativeWidth;
            return Size2Di(static_cast<int>(std::lround(width * scale)),
                           static_cast<int>(std::lround(height * scale)));
        }
    }

    void UltraCanvasFileDialog::ShowModal(UltraCanvasWindowBase* parent) {
        // The monitor is the one of the window the dialog opens over, as the
        // base class places it.
        const UltraCanvasWindowBase* over = parent ? parent : FindActiveWindow(this);
        const FileDialogSettings settings = FileDialogSettings::Load();
        const Size2Di size = settings.SizeOn(LogicalScreenSize(over ? *over : *this),
                                             Size2Di(openedWidth, openedHeight));
        sizeFollowsScreen = settings.sizing == FileDialogSizing::PercentOfScreen;
        if (size.width != openedWidth || size.height != openedHeight) {
            SetWindowSize(size.width, size.height);
            openedWidth = size.width;
            openedHeight = size.height;
        }
        UltraCanvasModalDialog::ShowModal(parent);
    }

    void UltraCanvasFileDialog::CreateFileDialog(const FileDialogConfig &config) {
        fileConfig = config;
        // A file dialog without filters lists every file; a folder picker
        // filters nothing.
        if (fileConfig.filters.empty() && fileConfig.dialogType != FileDialogType::SelectFolder) {
            fileConfig.filters = { FileFilter(Tr("All Files"), "*") };
            fileConfig.selectedFilterIndex = 0;
        }
        // Save opens on the type of the name it suggests: "photo.jpg" with
        // PNG first in the list would otherwise be saved as "photo.png".
        if (fileConfig.dialogType == FileDialogType::Save && !fileConfig.defaultFileName.empty()) {
            const int count = static_cast<int>(fileConfig.filters.size());
            const int chosen = fileConfig.selectedFilterIndex;
            const bool fits = chosen >= 0 && chosen < count &&
                    ApplySaveExtension(fileConfig.defaultFileName, fileConfig.filters[chosen],
                                       fileConfig.filters) == fileConfig.defaultFileName;
            const int named = FindFilterForName(fileConfig.defaultFileName, fileConfig.filters);
            if (!fits && named >= 0) fileConfig.selectedFilterIndex = named;
        }
        // Opens the way the user left it last time: same view, same size
        // (UltraCanvasFileDialogSettings.h, FileDialog.conf).
        const FileDialogSettings remembered = FileDialogSettings::Load();
        viewIndex = remembered.view;
        sizeColumnWidth = remembered.sizeColumn;
        typeColumnWidth = remembered.typeColumn;
        modifiedColumnWidth = remembered.modifiedColumn;
        // The screen it opens on is known once it is shown (ShowModal), and
        // with it the size where the settings say a share of that.
        if (remembered.HasCustomSize()) {
            fileConfig.width = remembered.width;
            fileConfig.height = remembered.height;
        }
        openedWidth = static_cast<int>(fileConfig.width);
        openedHeight = static_cast<int>(fileConfig.height);
        // The last used folder - the one all applications share, or this
        // application's own, as ULTRA OS settings has it - when the caller
        // names none; a folder the caller does name is the one it means.
        if (fileConfig.initialDirectory.empty()) {
            const std::string last = remembered.LastFolderFor(CurrentApplicationName());
            std::error_code fec;
            if (!last.empty() && std::filesystem::is_directory(PathFromUtf8(last), fec) && !fec)
                fileConfig.initialDirectory = last;
        }
        // Nothing given and nothing remembered (the first file dialog ever,
        // or the last folder is gone): the home folder, where the user's
        // files are - not the working directory, which for a program started
        // from the desktop or a shortcut is its install folder.
        if (fileConfig.initialDirectory.empty()) {
            const std::string home = UserHomeDirectory();
            std::error_code hec;
            if (!home.empty() && std::filesystem::is_directory(PathFromUtf8(home), hec) && !hec)
                fileConfig.initialDirectory = home;
        }
        // The footer band of today's platform dialogs: taller, with wider
        // buttons of one size, and more air round the browser.
        style.padding = static_cast<float>(kFileDialogPadding);
        style.buttonWidth = 120.0f;
        style.buttonHeight = static_cast<float>(kFileDialogFieldHeight);
        style.buttonAreaHeight = 64.0f;
        style.buttonSpacing = 8.0f;
        UltraCanvasModalDialog::CreateDialog(fileConfig);

        // The browser fills the dialog at the configured size; there is no
        // message text to fit the height to.
        autoSizeHeight = false;

        currentDirectory = fileConfig.initialDirectory;
        showHiddenFiles = fileConfig.showHiddenFiles;

        SetDialogButtons(DialogButtons::OKCancel);

        // OK must go through HandleOkButton so the selection is resolved and
        // onFileSelected fires; the inherited handler would only close the
        // dialog. Wiring it here keeps the click, Enter and mnemonic paths
        // identical, because they all run this same callback.
        if (auto* okEntry = FindButtonEntry(DialogButton::OK)) {
            okEntry->button->onClick = [this]() { HandleOkButton(); };
            // The button says what it does, as the platforms' own do.
            okEntry->button->SetText(
                    fileConfig.dialogType == FileDialogType::Save ? Tr("Save") :
                    fileConfig.dialogType == FileDialogType::SelectFolder ? Tr("Select Folder") : Tr("Open"));
            SizeButtonToLabel(okEntry->button);
            AssignButtonMnemonics();
        }

        {
            // No folder given, one that is gone, or a relative one (UltraMail
            // passes "." when it finds no home): the working directory decides
            // - unless that is a system folder (IsSystemStartFolder), where
            // the home folder is the better start.
            std::error_code ec;
            const std::filesystem::path given = PathFromUtf8(currentDirectory);
            const bool exists = !currentDirectory.empty() && std::filesystem::is_directory(given, ec);
            if (!exists || given.is_relative()) {
                const std::filesystem::path start =
                        exists ? std::filesystem::absolute(given, ec) : std::filesystem::current_path(ec);
                const std::string home = UserHomeDirectory();
                if ((ec || IsSystemStartFolder(start.lexically_normal())) && !home.empty() &&
                    std::filesystem::is_directory(PathFromUtf8(home), ec))
                    currentDirectory = home;
                else
                    currentDirectory = start.empty() ? std::string(".") : PathToUtf8(start);
            }
            std::filesystem::path canonical =
                    std::filesystem::canonical(PathFromUtf8(currentDirectory), ec);
            if (!ec) currentDirectory = PathToUtf8(canonical);
        }

        BuildFileInterface();
        filerView->SetSort(static_cast<FilerSortField>(remembered.sortField), remembered.sortAscending);
        OnListingSortChanged();
        PopulateFolderTree();
        RefreshFileList();
        SyncFolderTree();
        RecordVisited(currentDirectory);
        SetNameText(fileConfig.defaultFileName);
        ApplyFileDialogLook(UltraCanvasTheme::Current());
        ApplyThemeIfFollowing();
    }

    void UltraCanvasFileDialog::BuildFileInterface() {
        // The browser takes the whole content box: no type icon, no message.
        SetIconVisible(false);
        if (messageArea) messageArea->SetVisible(false);

        const float fontSize = style.messageFontSize;
        const long fieldHeight = kFileDialogFieldHeight;

        auto browser = std::make_shared<UltraCanvasContainer>("FileDialogBrowser");
        browser->layout.SetFlexColumn().SetFlexGap(12)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        // Its height is what the window leaves, not what it holds: a page
        // longer than that scrolls, and would push the buttons out of the
        // window if it counted.
        browser->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                .SetFlexBasis(CSSLayout::Dimension::Px(0));

        // ----- the toolbar: where to, the path, how it is shown -----
        auto pathRow = std::make_shared<UltraCanvasContainer>("FileDialogPathRow");
        pathRow->size.height = CSSLayout::Dimension::Px(static_cast<float>(fieldHeight));
        pathRow->layout.SetFlexRow().SetFlexGap(2)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        pathRow->layoutItem.SetFlexShrink(0);

        // The buttons of UltraFiler's navigation row, in its words.
        const auto addButton = [&](const std::string& id, const char* icon,
                                   const std::string& tooltip, std::function<void()> onClick) {
            auto button = std::make_shared<UltraCanvasButton>(id, 0, 0, fieldHeight, fieldHeight);
            button->SetIcon(FileDialogIconPath(icon));
            button->SetTooltip(tooltip);
            button->SetAccessibleName(tooltip);
            button->layoutItem.SetFlexShrink(0);
            button->onClick = std::move(onClick);
            pathRow->AddChild(button);
            return button;
        };
        homeButton = addButton("FileDialogHome", "home.svg", Tr("Home folder"), [this]() {
            const std::string home = UserHomeDirectory();
            if (!home.empty()) GoToDirectory(home, true);
        });
        computerButton = addButton("FileDialogComputer", "computer.svg",
                                   Tr("Computer: drives and main folders"),
                                   [this]() { ShowComputerPage(); });
        backButton = addButton("FileDialogBack", "arrow-left.svg", Tr("Back"),
                               [this]() { StepVisited(-1); });
        forwardButton = addButton("FileDialogForward", "arrow-right.svg", Tr("Forward"),
                                  [this]() { StepVisited(1); });
        historyButton = addButton("FileDialogHistory", "clock-five-bold.svg", Tr("History"),
                                  [this]() { TogglePlaces(ListingPage::History); });
        favoritesButton = addButton("FileDialogFavorites", "rating-heart-on.svg", Tr("Favorites"),
                                    [this]() { TogglePlaces(ListingPage::Favorites); });
        upButton = addButton("FileDialogUp", "arrow-up.svg", Tr("Up one level"),
                             [this]() { NavigateToParentDirectory(); });

        // The folder as a breadcrumb, as in UltraFiler: a segment opens its
        // folder, its drop-down the folders inside, and the leading Computer
        // the drives. A path is typed in the name field, which opens a
        // folder typed there.
        pathBreadcrumb = std::make_shared<UltraCanvasBreadcrumb>("FileDialogPath", 0, 0, 300, fieldHeight);
        {
            BreadcrumbStyle look = BreadcrumbStyle::Arrow();
            look.overflowMode = BreadcrumbOverflowMode::Collapse;
            look.keepFirstItemOnCollapse = true;
            look.minVisibleAfterCollapse = 2;
            look.arrowSize = 8;
            look.itemPaddingHorizontal = 9;
            look.itemPaddingVertical = 4;
            look.fontStyle.fontSize = fontSize;
            pathBreadcrumb->SetStyle(look);
        }
        pathBreadcrumb->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                .SetAlignSelf(CSSLayout::AlignSelf::Center);
        pathBreadcrumb->SetMargin(0, 4);
        pathRow->AddChild(pathBreadcrumb);

        sortButton = addButton("FileDialogSort", "sort-up.svg", Tr("Sort"),
                               [this]() { ShowSortMenu(); });

        // How the listing is drawn, as in UltraFiler: one glyph per layout,
        // the current one marked. Created before the listing it drives, which
        // is assigned below - the callback only runs on a click.
        viewSelector = std::make_shared<UltraCanvasSegmentedControl>(
                "FileDialogView", 0, 0, 6 * 30, fieldHeight);
        viewSelector->layoutItem.SetFlexShrink(0);
        viewSelector->SetTooltip(Tr("Display: details, list, small / medium / large / "
                                    "extra large icons"));
        for (const char* icon : {"view-details.svg", "view-list.svg",
                                 "view-icons-small.svg", "view-icons-medium.svg",
                                 "view-icons-large.svg", "view-icons-xlarge.svg"}) {
            viewSelector->AddSegment("", FileDialogIconPath(icon));
        }
        viewSelector->SetSelectedIndex(viewIndex);
        viewSelector->onSegmentSelected = [this](int index) {
            if (index < 0 || index >= kFileDialogViewCount) return;
            viewIndex = index;
            if (filerView) filerView->SetViewType(kFileDialogViews[index]);
            if (placesView) placesView->SetViewType(kFileDialogViews[index]);
        };
        pathRow->AddChild(viewSelector);
        browser->AddChild(pathRow);

        // ----- folder tree | listing -----
        auto panes = std::make_shared<UltraCanvasContainer>("FileDialogPanes");
        panes->layout.SetFlexRow().SetFlexGap(12)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        panes->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                .SetFlexBasis(CSSLayout::Dimension::Px(0));

        // Each pane sits in a rounded frame, inset far enough that its own
        // square corners stay inside the rounding.
        auto makeFrame = [this](const std::string& id) {
            auto frame = std::make_shared<UltraCanvasContainer>(id);
            frame->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            frame->SetPadding(4);
            ContainerStyle frameStyle = frame->GetContainerStyle();
            frameStyle.autoShowScrollbars = false;
            frame->SetContainerStyle(frameStyle);
            paneFrames.push_back(frame);
            return frame;
        };
        auto treeFrame = makeFrame("FileDialogFoldersFrame");
        treeFrame->size.width = CSSLayout::Dimension::Px(kFolderTreeWidth);
        treeFrame->layoutItem.SetFlexShrink(0);
        listingFrame = makeFrame("FileDialogListingFrame");
        listingFrame->layoutItem.SetFlexGrow(1).SetFlexShrink(1);

        folderTree = std::make_shared<UltraCanvasTreeView>("FileDialogFolders");
        folderTree->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        folderTree->SetFontSize(fontSize);
        folderTree->SetRowHeight(22);
        folderTree->SetSelectionMode(TreeSelectionMode::Single);
        folderTree->SetLineStyle(TreeLineStyle::Dotted);
        folderTree->SetShowFirstChildOnExpand(false);
        folderTree->SetShowScrollToTopButton(false);
        folderTree->SetRootVisible(false);
        folderTree->onNodeExpanded = [this](TreeNode* node) { LoadFolderTreeChildren(node); };
        folderTree->onNodeSelected = [this](TreeNode* node) {
            if (syncingTree || !node) return;
            const std::string& id = node->data.nodeId;
            if (!IsFolderNode(id)) return;
            GoToDirectory(TreeNodePath(id), false);
        };
        // The Save icon dragged over the tree: every folder row is a place it
        // can be dropped (OnFileIconDropped). Files dragged from the listing
        // are not taken here - the dialog chooses files, it does not move
        // them.
        folderTree->onFilesDragAccept = [this](TreeNode* node) {
            if (!node || !fileIcon || !fileIcon->IsDragging()) return false;
            return IsFolderNode(node->data.nodeId);
        };
        treeFrame->AddChild(folderTree);
        panes->AddChild(treeFrame);

        // The listing is the framework's file display, as in UltraFiler: its
        // icons, columns, sorting, thumbnails and keyboard. Opening a folder
        // there navigates the dialog; opening a file chooses it.
        filerView = std::make_shared<UltraCanvasFilerWidget>("FileDialogListing");
        filerView->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        filerView->SetViewType(kFileDialogViews[viewIndex]);
        // A picker needs the name above all: Details shows Name, Size, Type
        // and Modified, the others narrowed, so the name column gets the rest.
        filerView->SetDetailsColumnVisible(FilerDetailsColumn::CreatedDate, false);
        filerView->SetDetailsColumnVisible(FilerDetailsColumn::Attributes, false);
        filerView->SetDetailsColumnVisible(FilerDetailsColumn::Info, false);
        filerView->SetDetailsColumnWidth(FilerDetailsColumn::Size, sizeColumnWidth);
        filerView->SetDetailsColumnWidth(FilerDetailsColumn::Type, typeColumnWidth);
        filerView->SetDetailsColumnWidth(FilerDetailsColumn::ModifiedDate, modifiedColumnWidth);
        filerView->SetShowHiddenFiles(showHiddenFiles);
        filerView->SetSelectionInfoVisible(false);
        filerView->SetHoverIconMenuEnabled(fileConfig.hoverIconMenu);
        filerView->SetActivateOpensWithDefaultApp(false);
        filerView->onSelectionChanged = [this](const std::vector<FilerEntry>& selected) {
            OnListingSelectionChanged(selected);
        };
        filerView->onPathChanged = [this](const std::string& path) {
            OnListingPathChanged(path);
        };
        filerView->onFileActivated = [this](const FilerEntry& entry) {
            if (fileConfig.dialogType == FileDialogType::SelectFolder) return;
            AcceptActivatedFile(entry.path);
        };
        filerView->onSortChanged = [this](FilerSortField, bool) { OnListingSortChanged(); };
        // The home folder as UltraFiler shows it: its main folders alone where
        // UltraFiler's settings say so, each with its own picture, and a line
        // under the listing that says what is left out.
        filerView->folderIconProvider = [](const FilerEntry& entry) {
            return WellKnownFolderIcon(entry.path);
        };
        {
            const std::string home = UserHomeDirectory();
            if (!home.empty() && FilerHomeShowsMainFoldersOnly())
                filerView->SetCuratedHomeFolder(home, FilerHomeMainFolders(home));
        }
        ApplyListingFilter();
        listingFrame->AddChild(filerView);
        panes->AddChild(listingFrame);
        browser->AddChild(panes);

        // ----- name and type -----
        // Each field with its name written above it: the name and the type
        // side by side (a Save's big icon at their left, level with the
        // fields), or, with the type toggles, the name over the "Show" row.
        auto fields = std::make_shared<UltraCanvasContainer>("FileDialogFields");
        fields->layout.SetFlexRow().SetFlexGap(16)
                .SetFlexAlignItems(CSSLayout::AlignItems::Start);
        fields->layoutItem.SetFlexShrink(0);

        // A field's name over the field (or row of fields) it names.
        // The picture's pixels and proportions, under the type.
        if (fileConfig.dialogType == FileDialogType::Save && HasPictureSize()) {
            pictureSizeLabel = std::make_shared<UltraCanvasLabel>("FileDialogPictureSize", "");
            pictureSizeLabel->SetFontSize(std::max(8.0f, fontSize - 1.0f));
            pictureSizeLabel->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
            pictureSizeLabel->size.height = CSSLayout::Dimension::Px(static_cast<float>(kFileDialogLabelHeight));
            pictureSizeLabel->layoutItem.SetFlexShrink(0);
        }
        auto makeGroup = [&](const std::string& id, const std::string& labelId,
                             const std::string& text,
                             const std::shared_ptr<UltraCanvasUIElement>& field) {
            auto group = std::make_shared<UltraCanvasContainer>(id);
            group->layout.SetFlexColumn().SetFlexGap(kFileDialogLabelGap)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            auto label = std::make_shared<UltraCanvasLabel>(labelId, text);
            label->SetFontSize(fontSize);
            label->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
            label->size.height = CSSLayout::Dimension::Px(static_cast<float>(kFileDialogLabelHeight));
            label->layoutItem.SetFlexShrink(0);
            fieldLabels.push_back(label);
            group->AddChild(label);
            // As wide as its name's column: the width it was made with is
            // only a starting size.
            field->size.width = CSSLayout::Dimension::Auto();
            field->size.height = CSSLayout::Dimension::Px(static_cast<float>(fieldHeight));
            field->layoutItem.SetFlexShrink(0);
            group->AddChild(field);
            return group;
        };
        // A row holding a field and the Settings button after it.
        auto withSettings = [&](const std::string& id,
                                const std::shared_ptr<UltraCanvasUIElement>& field) {
            if (!saveSettingsButton) return field;
            auto row = std::make_shared<UltraCanvasContainer>(id);
            row->layout.SetFlexRow().SetFlexGap(6)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            field->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            row->AddChild(field);
            row->AddChild(saveSettingsButton);
            return std::static_pointer_cast<UltraCanvasUIElement>(row);
        };

        if (fileConfig.dialogType != FileDialogType::SelectFolder) {
            fileNameInput = std::make_shared<UltraCanvasTextInput>(
                    "FileDialogName", 0, 0, 300, fieldHeight);
            fileNameInput->SetFontSize(fontSize);
            fileNameInput->onEnterPressed = [this](const std::string&) {
                HandleOkButton();
                return true;
            };
            if (fileConfig.dialogType == FileDialogType::Save) {
                // The save box: the big icon of the type being saved at the
                // left of the name and type ("Drag to Folder" under it), the
                // name, and that type's settings after the type. The icon is
                // the one the listing draws for the type, and dropping it on a
                // folder of the listing or the tree opens that folder - where
                // the file goes.
                auto iconBlock = std::make_shared<UltraCanvasContainer>("FileDialogFileIconBlock");
                iconBlock->size.width = CSSLayout::Dimension::Px(static_cast<float>(kSaveIconBlockWidth));
                iconBlock->layout.SetFlexColumn().SetFlexGap(2)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Center);
                iconBlock->layoutItem.SetFlexShrink(0);
                // Level with the fields, under the line of their names.
                iconBlock->SetMargin(static_cast<float>(kFileDialogLabelHeight + kFileDialogLabelGap), 0, 0, 0);

                fileIcon = std::make_shared<UltraCanvasFileDragIcon>(
                        "FileDialogFileIcon", 0, 0, kSaveIconSize, kSaveIconSize);
                fileIcon->size.width = CSSLayout::Dimension::Px(static_cast<float>(kSaveIconSize));
                fileIcon->size.height = CSSLayout::Dimension::Px(static_cast<float>(kSaveIconSize));
                fileIcon->layoutItem.SetFlexShrink(0);
                fileIcon->SetTooltip(Tr("Drag onto a folder to save the file there"));
                // The type's logo in the colour the listing gives the type, or
                // this desktop's icon for it when the listing shows those.
                fileIcon->SetIconPainter([listing = filerView.get()](
                        IRenderContext* ctx, const std::string& name, bool isFolder,
                        const Rect2Di& rect) {
                    if (!listing) return;
                    if (isFolder || (listing->GetFileIconStyle() == FilerFileIconStyle::HostOperatingSystem &&
                                     UltraCanvasFilerWidget::AreHostFileIconsAvailable())) {
                        listing->DrawTypeIcon(ctx, name, isFolder, rect);
                        return;
                    }
                    Color band, ink;
                    listing->GetTypeColors(name, isFolder, band, ink);
                    UltraCanvasFileDragIcon::DrawDocumentGlyph(ctx, rect, name, band, ink);
                });
                fileIcon->onDropped = [this](UltraCanvasUIElement* target, const Point2Di& point) {
                    OnFileIconDropped(target, point);
                };
                // Out of the dialog, onto a folder of UltraFiler (or another
                // file manager that names it): the same as a folder here.
                fileIcon->onDroppedOnFolder = [this](const std::string& folder) {
                    SaveIntoDroppedFolder(folder);
                };
                iconBlock->AddChild(fileIcon);

                fileIconCaption = std::make_shared<UltraCanvasLabel>(
                        "FileDialogFileIconCaption", 0, 0, kSaveIconBlockWidth, 14, Tr("Drag to Folder"));
                fileIconCaption->SetFontSize(std::max(8.0f, fontSize - 2.0f));
                fileIconCaption->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
                // Two lines where the translation needs them: one line of
                // 96 px cut "Drag to Folder" in sixteen languages (139 px in
                // Ukrainian). The fields beside it are taller than both.
                fileIconCaption->SetWrap(TextWrap::WrapWord);
                fileIconCaption->size.width = CSSLayout::Dimension::Px(static_cast<float>(kSaveIconBlockWidth));
                fileIconCaption->size.height = CSSLayout::Dimension::Auto();
                fileIconCaption->layoutItem.SetFlexShrink(0);
                iconBlock->AddChild(fileIconCaption);
                fields->AddChild(iconBlock);

                // The type's settings: a button after the type, added there
                // below.
                if (fileConfig.saveSettingsButton) {
                    saveSettingsButton = std::make_shared<UltraCanvasButton>(
                            "FileDialogSaveSettings", 0, 0, fieldHeight, fieldHeight);
                    saveSettingsButton->SetIcon(FileDialogIconPath("settings.svg"));
                    saveSettingsButton->SetTooltip(Tr("Settings for this type"));
                    saveSettingsButton->size.width = CSSLayout::Dimension::Px(static_cast<float>(fieldHeight));
                    saveSettingsButton->layoutItem.SetFlexShrink(0);
                    saveSettingsButton->onClick = [this]() { ShowSaveTypeSettings(); };
                }
            }
            // Typing a name narrows the listing to the files whose name has
            // it in; and in a Save the type follows the name: "photo.jpg"
            // under All files is a JPEG, and its icon and settings are JPEG's.
            fileNameInput->onTextChanged = [this](const std::string& text) {
                OnNameTyped(text);
            };
            auto nameGroup = makeGroup("FileDialogNameGroup", "FileDialogNameLabel",
                                       Tr("File name"), fileNameInput);

            if (fileConfig.filterToggles) {
                // One button per kind of file, any number on, sized to their
                // names and left-aligned: no extension lists to read through.
                filterToggleBar = std::make_shared<UltraCanvasSegmentedControl>(
                        "FileDialogTypeToggles", 0, 0, 300, fieldHeight);
                filterToggleBar->SetSelectionMode(SegmentSelectionMode::Toggle);
                filterToggleBar->SetWidthMode(SegmentWidthMode::FitContent);
                filterToggleBar->layoutItem.SetFlexShrink(1);
                auto toggleRow = std::make_shared<UltraCanvasContainer>("FileDialogTypeRow");
                toggleRow->layout.SetFlexRow().SetFlexGap(6)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
                toggleRow->AddChild(filterToggleBar);
                if (saveSettingsButton) toggleRow->AddChild(saveSettingsButton);

                // The name over the kinds of file: the toggles want the width.
                auto stack = std::make_shared<UltraCanvasContainer>("FileDialogFieldStack");
                stack->layout.SetFlexColumn().SetFlexGap(10)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
                stack->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
                stack->AddChild(nameGroup);
                stack->AddChild(makeGroup("FileDialogTypeGroup", "FileDialogTypeLabel",
                                          Tr("Show"), toggleRow));
                fields->AddChild(stack);
                if (pictureSizeLabel) stack->AddChild(pictureSizeLabel);

                RebuildFilterToggles();
                ApplyListingFilter();   // the listing was set up before the toggles
                filterToggleBar->onSelectionChanged = [this](const std::vector<int>& on) {
                    activeFilters = std::set<int>(on.begin(), on.end());
                    ApplyListingFilter();
                    UpdateSaveTypeDecorations();
                };
            } else {
                filterDropdown = std::make_shared<UltraCanvasDropdown>(
                        "FileDialogType", 0, 0, 300, fieldHeight);
                filterDropdown->onSelectionChanged = [this](int index, const DropdownItem&) {
                    if (index < 0 || index >= static_cast<int>(fileConfig.filters.size())) return;
                    if (index == fileConfig.selectedFilterIndex) return;
                    fileConfig.selectedFilterIndex = index;
                    ApplyListingFilter();
                    // The name follows the type, as in the platforms' own
                    // save dialogs: "photo.png" becomes "photo.jpg".
                    if (fileConfig.dialogType == FileDialogType::Save && fileNameInput) {
                        const std::string name = fileNameInput->GetText();
                        const std::string renamed = WithSaveExtension(name);
                        if (!name.empty() && renamed != name) SetNameText(renamed);
                    }
                    UpdateSaveTypeDecorations();
                };
                // The name and the type side by side, the name the wider.
                nameGroup->layoutItem.SetFlexGrow(3).SetFlexShrink(1).SetFlexBasis(
                        CSSLayout::Dimension::Px(0));
                fields->AddChild(nameGroup);
                auto typeGroup = makeGroup("FileDialogTypeGroup", "FileDialogTypeLabel", Tr("File type"),
                                           withSettings("FileDialogTypeRow", filterDropdown));
                typeGroup->layoutItem.SetFlexGrow(2).SetFlexShrink(1).SetFlexBasis(
                        CSSLayout::Dimension::Px(0));
                if (pictureSizeLabel) typeGroup->AddChild(pictureSizeLabel);
                fields->AddChild(typeGroup);
                RebuildFilterDropdown();
            }

            browser->AddChild(fields);
            UpdateSaveTypeDecorations();
        }

        AddDialogElement(browser);
    }

    void UltraCanvasFileDialog::RebuildFilterDropdown() {
        if (!filterDropdown) return;
        filterDropdown->ClearItems();
        for (const FileFilter& filter : fileConfig.filters) {
            filterDropdown->AddItem(filter.ToDisplayString());
        }
        if (fileConfig.selectedFilterIndex >= 0 &&
            fileConfig.selectedFilterIndex < static_cast<int>(fileConfig.filters.size())) {
            filterDropdown->SetSelectedIndex(fileConfig.selectedFilterIndex, false);
        }
        filterDropdown->SetDisabled(fileConfig.filters.size() < 2);
    }

    void UltraCanvasFileDialog::RebuildFilterToggles() {
        activeFilters.clear();
        const int count = static_cast<int>(fileConfig.filters.size());
        auto isAllFiles = [this](int i) {
            const auto& exts = fileConfig.filters[i].extensions;
            return std::find(exts.begin(), exts.end(), "*") != exts.end();
        };
        // Every kind of file on, "All files" off: it would match everything
        // and make the others pointless. Only an all-"*" list starts with it.
        for (int i = 0; i < count; ++i) {
            if (!isAllFiles(i)) activeFilters.insert(i);
        }
        if (activeFilters.empty()) {
            for (int i = 0; i < count; ++i) activeFilters.insert(i);
        }
        if (!filterToggleBar) return;
        filterToggleBar->ClearSegments();
        std::string tooltip;
        for (int i = 0; i < count; ++i) {
            const FileFilter& filter = fileConfig.filters[i];
            filterToggleBar->AddSegment(filter.description);
            // The extensions stay one hover away, shortened for a long list.
            if (isAllFiles(i)) continue;
            std::string exts;
            const size_t shown = std::min<size_t>(filter.extensions.size(), 24);
            for (size_t k = 0; k < shown; ++k) {
                if (k > 0) exts += " ";
                exts += filter.extensions[k];
            }
            if (filter.extensions.size() > shown) {
                exts += " ... (" + std::to_string(filter.extensions.size()) + " types)";
            }
            if (!tooltip.empty()) tooltip += "\n";
            tooltip += filter.description + ": " + exts;
        }
        filterToggleBar->SetTooltip(tooltip);
        // Set before the callback is wired (or while it is unset by a rebuild
        // the caller follows with ApplyListingFilter).
        auto callback = std::move(filterToggleBar->onSelectionChanged);
        filterToggleBar->onSelectionChanged = nullptr;
        filterToggleBar->SetSelectedIndices(std::vector<int>(activeFilters.begin(), activeFilters.end()));
        filterToggleBar->onSelectionChanged = std::move(callback);
    }

    bool UltraCanvasFileDialog::MatchesTypeFilter(const std::string& fileName) const {
        const int count = static_cast<int>(fileConfig.filters.size());
        if (fileConfig.filterToggles) {
            for (int i : activeFilters) {
                if (i >= 0 && i < count && fileConfig.filters[i].Matches(fileName)) return true;
            }
            return activeFilters.empty();
        }
        if (fileConfig.selectedFilterIndex < 0 || fileConfig.selectedFilterIndex >= count) {
            return true;
        }
        return fileConfig.filters[fileConfig.selectedFilterIndex].Matches(fileName);
    }

    void UltraCanvasFileDialog::FocusInitialElement() {
        if (fileNameInput && fileNameInput->IsVisible()) {
            SetFocusedElement(fileNameInput.get());
            return;
        }
        if (filerView) {
            SetFocusedElement(filerView.get());
            return;
        }
        UltraCanvasModalDialog::FocusInitialElement();
    }

// ----- folder tree -----
    void UltraCanvasFileDialog::ApplyTheme(const UltraCanvasTheme& theme) {
        UltraCanvasModalDialog::ApplyTheme(theme);
        ApplyFileDialogLook(theme);
    }

    void UltraCanvasFileDialog::ApplyToolbarLook() {
        if (!lookTheme) return;
        const UltraCanvasTheme& theme = *lookTheme;
        const ThemeRoles& r = theme.roles;
        // The toolbar's buttons are bare glyphs until the pointer is on them.
        // Their glyphs are line drawings in one colour: drawn as masks in the
        // button's text colour, so they read on the dark panel as on the light.
        // The monitor, the clock and the heart carry the soft accent while
        // what they open is up, as in UltraFiler.
        for (const auto& toolButton : {homeButton, computerButton, backButton, forwardButton,
                                       historyButton, favoritesButton, upButton, sortButton}) {
            if (!toolButton) continue;
            ButtonStyle look = ButtonStyle::FromTheme(theme, toolButton->GetStyle(), ButtonVariant::Ghost);
            look.cornerRadius = kFileDialogCornerRadius;
            look.useIconAsMask = true;
            const bool on = (toolButton == computerButton && shownPage == ListingPage::Computer) ||
                            (toolButton == historyButton && shownPage == ListingPage::History) ||
                            (toolButton == favoritesButton && shownPage == ListingPage::Favorites);
            if (on) {
                look.normalColor = look.focusedColor = r.accentSoft;
                look.hoverColor = r.pressed;
                look.borderWidth = 1.0f;
                look.borderColor = r.accent;
            }
            toolButton->SetStyle(look);
        }
    }

    void UltraCanvasFileDialog::ApplyFileDialogLook(const UltraCanvasTheme& theme) {
        const ThemeRoles& r = theme.roles;

        // The panel the browser sits on.
        dialogConfig.backgroundColor = r.panel;
        SetBackgroundColor(r.panel);
        for (auto& section : {contentSection, messageContainer})
            if (section) section->SetBackgroundColor(r.panel);

        // The buttons on a band of their own, a hairline above it.
        if (footerSection) {
            footerSection->SetBackgroundColor(r.ground);
            footerSection->SetBorderTop(1.0f, r.line);
        }
        for (auto& entry : dialogButtons) {
            if (!entry.button) continue;
            const bool accept = entry.type == DialogButton::OK;
            ButtonStyle look = ButtonStyle::FromTheme(theme, entry.button->GetStyle(),
                                                      accept ? ButtonVariant::Primary : ButtonVariant::Standard);
            look.cornerRadius = kFileDialogCornerRadius;
            entry.button->SetStyle(look);
        }

        // The tree and the listing in rounded frames of the hairline colour.
        for (auto& frame : paneFrames) {
            frame->SetBackgroundColor(r.panel);
            frame->SetBorders(1.0f, r.line, kFileDialogFrameRadius);
        }

        for (auto& label : fieldLabels) label->SetTextColor(r.ink);
        if (fileIconCaption) fileIconCaption->SetTextColor(r.inkMuted);
        if (pictureSizeLabel) pictureSizeLabel->SetTextColor(r.inkMuted);

        // The fields: the theme's own, with the corners the buttons have.
        for (auto& input : {fileNameInput}) {
            if (!input) continue;
            TextInputStyle look = TextInputStyle::FromTheme(theme, input->GetStyle());
            look.borderRadius = static_cast<int>(kFileDialogCornerRadius);
            input->SetStyle(look);
        }
        if (filterDropdown) {
            DropdownStyle look = DropdownStyle::FromTheme(theme, filterDropdown->GetStyle());
            look.cornerRadius = kFileDialogCornerRadius;
            filterDropdown->SetStyle(look);
        }
        lookTheme = std::make_shared<const UltraCanvasTheme>(theme);
        ApplyToolbarLook();
        // Settings stands beside the type as a control of its own.
        if (saveSettingsButton) {
            ButtonStyle look = ButtonStyle::FromTheme(theme, saveSettingsButton->GetStyle(),
                                                      ButtonVariant::Standard);
            look.cornerRadius = kFileDialogCornerRadius;
            look.useIconAsMask = true;
            saveSettingsButton->SetStyle(look);
        }
        if (viewSelector) {
            SegmentedControlStyle look = SegmentedControlStyle::FromTheme(theme, viewSelector->GetStyle());
            look.iconAsMask = true;
            viewSelector->SetStyle(look);
        }
        // The path keeps the arrow shape and sizes set when it was made, in the
        // theme's colours (BreadcrumbStyle::Arrow is a light look of its own).
        if (pathBreadcrumb)
            pathBreadcrumb->SetStyle(BreadcrumbStyle::FromTheme(theme, pathBreadcrumb->GetStyle()));
        RequestRedraw();
    }

    void UltraCanvasFileDialog::PopulateFolderTree() {
        if (!folderTree) return;
        loadedTreeNodes.clear();
        treeDriveRoots.clear();

        TreeNodeData rootData(kTreeRootId, "");
        folderTree->SetRootNode(rootData);
        const std::string home = UserHomeDirectory();
        const std::vector<UserFolderInfo> userFolders = GetWellKnownUserFolders();

        // First, as at the top of UltraFiler's tree, the folders pinned there
        // (Pin > Treeview): a section of their own, open, and none at all
        // while nothing is pinned. Each is a folder like a place - opened
        // with a click, expanded to its sub-folders, a target for the Save
        // icon - named as UltraFiler's own rows name it.
        const std::vector<std::string> pins = ReadFilerTreePins();
        if (!pins.empty()) {
            TreeNodeData section(kPinnedSectionId, Tr("Pinned"));
            section.leftIcon = TreeNodeIcon(FileDialogIconPath("rating-heart-on.svg"), 16, 16);
            if (folderTree->AddNode(kTreeRootId, section)) {
                for (const std::string& pin : pins) {
                    std::string label;
                    std::string icon = "folder.png";
                    if (!home.empty() && SameFolder(pin, home)) {
                        label = Tr("Home");
                        icon = "home-user.svg";
                    } else {
                        for (const UserFolderInfo& folder : userFolders)
                            if (SameFolder(pin, folder.path)) label = folder.label;
                    }
                    if (label.empty()) label = PathToUtf8(PathFromUtf8(pin).filename());
                    if (label.empty()) label = pin;           // a filesystem root
                    AddFolderTreeNode(kPinnedSectionId, TreeNodeId(kPinTag, pin), label, icon, false);
                }
                if (TreeNode* node = folderTree->FindNode(kPinnedSectionId))
                    folderTree->ExpandNode(node);
            }
        }

        // Then the user's places: home and the well-known folders in it.
        std::error_code ec;
        if (!home.empty() && std::filesystem::is_directory(PathFromUtf8(home), ec)) {
            AddFolderTreeNode(kTreeRootId, TreeNodeId(kPlaceTag, home), Tr("Home"),
                              "home-user.svg", false);
        }
        for (const UserFolderInfo& folder : userFolders) {
            if (folder.kind != UserFolderKind::Desktop &&
                folder.kind != UserFolderKind::Documents &&
                folder.kind != UserFolderKind::Downloads) continue;
            AddFolderTreeNode(kTreeRootId, TreeNodeId(kPlaceTag, folder.path), folder.label,
                              "folder.png", false);
        }

        // Then every mounted drive. Drives are not probed for sub-folders
        // here: that would spin up an empty optical drive or wait out a
        // disconnected network share just to open the dialog.
        for (const MountedVolume& volume : ListMountedVolumes()) {
            treeDriveRoots.push_back(volume.path);
            AddFolderTreeNode(kTreeRootId, TreeNodeId(kDriveTag, volume.path),
                              volume.label.empty() ? volume.path : volume.label,
                              "drive.png", false);
        }
    }

    void UltraCanvasFileDialog::AddFolderTreeNode(const std::string& parentId,
                                                  const std::string& nodeId,
                                                  const std::string& label,
                                                  const std::string& iconFile,
                                                  bool probeSubFolders) {
        if (!folderTree || folderTree->FindNode(nodeId)) return;
        TreeNodeData data(nodeId, label);
        data.leftIcon = TreeNodeIcon(FileDialogIconPath(iconFile), 16, 16);
        data.tooltip = TreeNodePath(nodeId);
        if (!folderTree->AddNode(parentId, data)) return;
        // An expander for a folder that (may) hold folders; its children are
        // read when it is opened.
        if (!probeSubFolders || HasSubFolders(TreeNodePath(nodeId), showHiddenFiles)) {
            TreeNodeData placeholder(std::string(1, kPlaceholderTag) + "|" + nodeId, "...");
            placeholder.enabled = false;
            folderTree->AddNode(nodeId, placeholder);
        }
    }

    void UltraCanvasFileDialog::LoadFolderTreeChildren(TreeNode* node) {
        if (!folderTree || !node) return;
        const std::string id = node->data.nodeId;
        const char tag = TreeNodeTag(id);
        if (!IsFolderNode(id)) return;
        if (!loadedTreeNodes.insert(id).second) return;

        const std::string folder = TreeNodePath(id);
        // The real children go in before the placeholder comes out: a node
        // whose last child is removed becomes a leaf and loses its expansion.
        for (const std::string& name : SubFolderNames(folder, showHiddenFiles)) {
            AddFolderTreeNode(id, TreeNodeId(tag, CombinePath(folder, name)), name,
                              "folder.png", true);
        }
        folderTree->RemoveNode(std::string(1, kPlaceholderTag) + "|" + id);
    }

    void UltraCanvasFileDialog::SyncFolderTree() {
        if (!folderTree) return;
        const std::filesystem::path current = PathFromUtf8(currentDirectory);

        // The drive holding the folder: the longest root it lies inside.
        std::string bestRoot;
        std::filesystem::path bestRel;
        for (const std::string& root : treeDriveRoots) {
            const std::filesystem::path rootPath = PathFromUtf8(root);
            std::filesystem::path rel;
            if (current.lexically_normal() == rootPath.lexically_normal()) {
                rel = ".";
            } else {
                rel = RelativeInside(current, rootPath);
                if (rel.empty()) continue;
            }
            if (bestRoot.empty() || root.size() > bestRoot.size()) {
                bestRoot = root;
                bestRel = rel;
            }
        }
        if (bestRoot.empty()) return;

        TreeNode* node = folderTree->FindNode(TreeNodeId(kDriveTag, bestRoot));
        std::filesystem::path walked = PathFromUtf8(bestRoot);
        if (bestRel != ".") {
            for (const auto& part : bestRel) {
                if (!node || part.empty() || part == ".") continue;
                folderTree->ExpandNode(node);   // reads its sub-folders
                walked /= part;
                TreeNode* child = folderTree->FindNode(TreeNodeId(kDriveTag, PathToUtf8(walked)));
                if (!child) break;              // e.g. a hidden folder the tree leaves out
                node = child;
            }
        }
        if (!node) return;

        syncingTree = true;
        folderTree->SelectNode(node);
        syncingTree = false;
        if (folderTree->GetHeight() > 0) {
            folderTree->ScrollTo(node);
        } else {
            revealTreeSelectionPending = true;
        }
    }

    void UltraCanvasFileDialog::PerformClose() {
        // However it closes - OK, Cancel, Escape, the title bar - the view,
        // the size, the column widths and the folder it had are what the next
        // file dialog opens with.
        // Written through Update(): the file is re-read first, so what other
        // applications (and ULTRA OS settings) wrote since this dialog opened
        // is kept.
        int sizeColumn = sizeColumnWidth, typeColumn = typeColumnWidth,
            modifiedColumn = modifiedColumnWidth;
        if (filerView) {
            auto column = [this](FilerDetailsColumn c) {
                return std::clamp(filerView->GetDetailsColumnWidth(c),
                                  kFileDialogMinColumn, kFileDialogMaxColumn);
            };
            sizeColumn = column(FilerDetailsColumn::Size);
            typeColumn = column(FilerDetailsColumn::Type);
            modifiedColumn = column(FilerDetailsColumn::ModifiedDate);
        }
        std::string folder;
        {
            std::error_code fec;
            if (std::filesystem::is_directory(PathFromUtf8(currentDirectory), fec) && !fec)
                folder = currentDirectory;
        }
        const int width = std::clamp(static_cast<int>(std::lround(GetWidth())),
                                     FileDialogSettings::kMinWidth, FileDialogSettings::kMaxSide);
        const int height = std::clamp(static_cast<int>(std::lround(GetHeight())),
                                      FileDialogSettings::kMinHeight, FileDialogSettings::kMaxSide);
        // A size is remembered once the user gave it one: the size the dialog
        // opened at says nothing, and remembering it would hold every later
        // dialog to what the default was that day. Maximized, the size is the
        // screen's: the next dialog opens at the size it had before, not
        // filling the screen with no way back. Nor is one remembered where the
        // settings say a share of the screen: that is what the next one gets.
        const bool resized = std::abs(width - openedWidth) > 1 || std::abs(height - openedHeight) > 1;
        const bool keepSize = IsMaximized() || !resized || sizeFollowsScreen;
        const int sortField = filerView ? static_cast<int>(filerView->GetSortField()) : 0;
        const bool sortAscending = !filerView || filerView->IsSortAscending();
        const int view = viewIndex;
        const std::string appName = CurrentApplicationName();
        const bool written = FileDialogSettings::Update([&](FileDialogSettings& s) {
            s.view = view;
            s.sortField = sortField;
            s.sortAscending = sortAscending;
            if (!keepSize) {
                s.width = width;
                s.height = height;
            }
            s.sizeColumn = sizeColumn;
            s.typeColumn = typeColumn;
            s.modifiedColumn = modifiedColumn;
            if (!folder.empty()) s.SetLastFolderFor(appName, folder);
        });
        if (!written) {
            // A settings folder that cannot be written (read-only, full, a
            // locked-down profile) used to fail without a trace, and the
            // dialog forgot its view, size and folder every time with no
            // hint why. Said once per run: every close would say the same.
            static bool reported = false;
            if (!reported) {
                reported = true;
                debugOutput << "UltraCanvasFileDialog: could not write "
                            << PathToUtf8(FileDialogSettings::FilePath())
                            << "; the file dialog's view, size and last folder are not remembered"
                            << std::endl;
            }
        }
        UltraCanvasModalDialog::PerformClose();
    }

    void UltraCanvasFileDialog::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
        UltraCanvasModalDialog::Arrange(finalRect, ctx);
        if (revealTreeSelectionPending && folderTree && folderTree->GetHeight() > 0) {
            revealTreeSelectionPending = false;
            folderTree->ScrollTo(folderTree->GetFirstSelectedNode());
        }
    }

// ----- listing -----
    std::vector<std::string> UltraCanvasFileDialog::GetSelectedFiles() const {
        return selectedFiles;
    }

    std::string UltraCanvasFileDialog::GetSelectedFile() const {
        return selectedFiles.empty() ? "" : selectedFiles[0];
    }

    void UltraCanvasFileDialog::SetCurrentDirectory(const std::string& directory) {
        GoToDirectory(directory, true);
    }

    bool UltraCanvasFileDialog::GoToDirectory(const std::string& directory, bool syncTree) {
        std::error_code ec;
        const std::filesystem::path path = PathFromUtf8(directory);
        if (!std::filesystem::is_directory(UltraCanvas::PathFromUtf8(path), ec) || ec) {
            debugOutput << "Invalid path: " << directory << std::endl;
            ShowPathInBreadcrumb();
            return false;
        }
        std::filesystem::path canonical = std::filesystem::canonical(UltraCanvas::PathFromUtf8(path), ec);
        currentDirectory = ec ? directory : PathToUtf8(canonical);
        ShowListingPage(ListingPage::Folder);
        RefreshFileList();
        if (syncTree) SyncFolderTree();
        RecordVisited(currentDirectory);
        if (onDirectoryChanged) onDirectoryChanged(currentDirectory);
        return true;
    }

    std::string UltraCanvasFileDialog::GetCurrentDirectory() const {
        return currentDirectory;
    }

    void UltraCanvasFileDialog::RefreshFileList() {
        selectedFiles.clear();
        autoFileName.clear();
        ShowPathInBreadcrumb();
        if (!filerView) return;
        if (filerView->GetPath() == currentDirectory) {
            filerView->Refresh();
            return;
        }
        UpdateHiddenNotice();
        settingListingPath = true;
        filerView->SetPath(currentDirectory);
        settingListingPath = false;
        // A new folder ends the listing's name filter; the name typed still
        // stands, so it narrows this folder too.
        if (!nameFilter.empty()) filerView->SetNameFilter(nameFilter);
    }

    void UltraCanvasFileDialog::ApplyListingFilter() {
        // The filters in force, copied: the listing may run the predicate off
        // the UI thread, and a toggle change sets a new one through here.
        std::function<bool(const FilerEntry&)> shows;
        std::vector<FileFilter> inForce;
        const int count = static_cast<int>(fileConfig.filters.size());
        if (fileConfig.dialogType == FileDialogType::SelectFolder) {
            shows = [](const FilerEntry& e) { return e.isDirectory; };
        } else if (fileConfig.filterToggles) {
            for (int i : activeFilters)
                if (i >= 0 && i < count) inForce.push_back(fileConfig.filters[i]);
        } else if (fileConfig.selectedFilterIndex >= 0 && fileConfig.selectedFilterIndex < count) {
            inForce.push_back(fileConfig.filters[fileConfig.selectedFilterIndex]);
        }
        if (!inForce.empty()) {
            shows = [inForce](const FilerEntry& e) {
                if (e.isDirectory || e.isArchive) return true;
                for (const FileFilter& filter : inForce) {
                    if (filter.Matches(e.name)) return true;
                }
                return false;
            };
        }
        for (const auto& listing : {filerView, placesView})
            if (listing) listing->SetEntryFilter(shows);
    }

    void UltraCanvasFileDialog::OnNameTyped(const std::string& text) {
        // The name part of what was typed, without the spaces round it: a
        // path typed into the field narrows the listing by its last part.
        std::string typed = text;
        while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.back()))) typed.pop_back();
        while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.front()))) typed.erase(0, 1);
        const size_t slash = typed.find_last_of("/\\");
        if (slash != std::string::npos) typed = typed.substr(slash + 1);
        SetNameFilter(typed);
        UpdateSaveTypeDecorations();
        UpdateOkButton();
    }

    void UltraCanvasFileDialog::SetNameFilter(const std::string& typed) {
        nameFilter = typed;
        // The listing's own filter-as-you-type: it narrows what was already
        // read, so no keystroke reads the folder again.
        for (const auto& listing : {filerView, placesView})
            if (listing) listing->SetNameFilter(nameFilter);
    }

    void UltraCanvasFileDialog::DropListingSelection() {
        selectedFiles.clear();
        if (fileNameInput && !autoFileName.empty() && fileNameInput->GetText() == autoFileName) {
            SetNameText("");
        }
        autoFileName.clear();
    }

    void UltraCanvasFileDialog::UpdateHiddenNotice() {
        // UltraFiler says so in the home folder, the one that leaves out what
        // is not hidden: everywhere else a listing without the hidden files is
        // what anyone expects.
        const std::string home = UserHomeDirectory();
        if (filerView)
            filerView->SetHiddenItemsNotice(!home.empty() && SameFolder(currentDirectory, home)
                                                    ? FilerHiddenNotice::WhenAnyHidden
                                                    : FilerHiddenNotice::NoNotice);
    }

    void UltraCanvasFileDialog::OnListingPathChanged(const std::string& path) {
        if (settingListingPath) return;
        // The user opened a folder in the listing: the dialog follows it.
        currentDirectory = path;
        DropListingSelection();
        UpdateHiddenNotice();
        // Opening the folder ended the listing's name filter (SetPath); the
        // name typed still stands, so it narrows this folder too.
        if (filerView && !nameFilter.empty()) filerView->SetNameFilter(nameFilter);
        ShowPathInBreadcrumb();
        SyncFolderTree();
        RecordVisited(currentDirectory);
        if (onDirectoryChanged) onDirectoryChanged(currentDirectory);
    }

    void UltraCanvasFileDialog::OnListingSelectionChanged(const std::vector<FilerEntry>& selected) {
        UpdateOkButton();
        std::vector<std::string> files;
        for (const FilerEntry& e : selected) {
            if (!e.isDirectory) files.push_back(e.name);
        }
        if (files.empty() || !fileNameInput) return;
        // One file: its name. Several: each quoted, the way the name field
        // of a multi-select dialog shows them.
        std::string text;
        if (files.size() == 1) {
            text = files.front();
        } else {
            for (const std::string& f : files) {
                if (!text.empty()) text += " ";
                text += "\"" + f + "\"";
            }
        }
        autoFileName = text;
        SetNameText(text);
    }

// ----- filters and options -----
    void UltraCanvasFileDialog::SetFileFilters(const std::vector<FileFilter>& filters) {
        fileConfig.filters = filters;
        fileConfig.selectedFilterIndex = 0;
        RebuildFilterDropdown();
        if (fileConfig.filterToggles) RebuildFilterToggles();
        ApplyListingFilter();
    }

    void UltraCanvasFileDialog::AddFileFilter(const FileFilter& filter) {
        fileConfig.filters.push_back(filter);
        RebuildFilterDropdown();
        if (fileConfig.filterToggles) {
            RebuildFilterToggles();
            ApplyListingFilter();
        }
    }

    void UltraCanvasFileDialog::AddFileFilter(const std::string& description, const std::vector<std::string>& extensions) {
        AddFileFilter(FileFilter(description, extensions));
    }

    void UltraCanvasFileDialog::AddFileFilter(const std::string& description, const std::string& extension) {
        AddFileFilter(FileFilter(description, extension));
    }

    int UltraCanvasFileDialog::GetSelectedFilterIndex() const {
        return fileConfig.selectedFilterIndex;
    }

    void UltraCanvasFileDialog::SetSelectedFilterIndex(int index) {
        if (index >= 0 && index < static_cast<int>(fileConfig.filters.size())) {
            fileConfig.selectedFilterIndex = index;
            if (filterDropdown) filterDropdown->SetSelectedIndex(index, false);
            ApplyListingFilter();
        }
    }

    const std::vector<FileFilter>& UltraCanvasFileDialog::GetFileFilters() const {
        return fileConfig.filters;
    }

    void UltraCanvasFileDialog::SetShowHiddenFiles(bool show) {
        if (showHiddenFiles == show) return;
        showHiddenFiles = show;
        fileConfig.showHiddenFiles = show;
        if (filerView) filerView->SetShowHiddenFiles(show);
        PopulateFolderTree();
        RefreshFileList();
        SyncFolderTree();
    }

    bool UltraCanvasFileDialog::GetShowHiddenFiles() const {
        return showHiddenFiles;
    }

    void UltraCanvasFileDialog::SetDefaultFileName(const std::string& fileName) {
        fileConfig.defaultFileName = fileName;
        SetNameText(fileName);
    }

    std::string UltraCanvasFileDialog::GetDefaultFileName() const {
        return fileConfig.defaultFileName;
    }

    std::string UltraCanvasFileDialog::GetSelectedFilePath() const {
        if (selectedFiles.empty()) return "";
        return CombinePath(currentDirectory, selectedFiles[0]);
    }

    std::vector<std::string> UltraCanvasFileDialog::GetSelectedFilePaths() const {
        std::vector<std::string> paths;
        for (const auto& file : selectedFiles) {
            paths.push_back(CombinePath(currentDirectory, file));
        }
        return paths;
    }

// ----- accepting -----
    void UltraCanvasFileDialog::HandleOkButton() {
        // Return on a row of the listing has already been taken as opening it.
        if (activationPending) return;
        UltraCanvasFilerWidget* listing = ActiveListing();

        if (fileConfig.dialogType == FileDialogType::SelectFolder) {
            // A folder highlighted in the listing is the answer; otherwise the
            // folder being shown - the Computer page is none.
            std::string chosen = HasCurrentFolder() ? currentDirectory : std::string();
            if (listing) {
                for (const FilerEntry& e : listing->GetSelectedEntries()) {
                    if (e.isDirectory) { chosen = e.path; break; }
                }
            }
            if (!chosen.empty()) Accept({chosen});
            return;
        }

        std::string typed = fileNameInput ? fileNameInput->GetText() : std::string();
        while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.back()))) typed.pop_back();
        while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.front()))) typed.erase(0, 1);

        // The name field still shows what the listing's selection put there:
        // take the selection itself (several files for a multi-select).
        if (!typed.empty() && typed == autoFileName && listing) {
            std::vector<std::string> files;
            for (const FilerEntry& e : listing->GetSelectedEntries()) {
                if (!e.isDirectory) files.push_back(e.path);
            }
            if (!files.empty()) {
                if (!fileConfig.allowMultipleSelection) files.resize(1);
                Accept(files);
                return;
            }
        }

        if (typed.empty()) {
            // Nothing typed: OK opens a folder highlighted in the listing.
            if (listing) {
                for (const FilerEntry& e : listing->GetSelectedEntries()) {
                    if (e.isDirectory) { GoToDirectory(e.path, true); break; }
                }
            }
            return;
        }
        // On the Computer page a bare name is a name in no folder (OK is
        // greyed out); a whole path says where it is.
        if (!HasCurrentFolder() && !PathFromUtf8(typed).is_absolute()) return;

        // A typed name or path, relative to the folder being shown.
        const std::string full = CombinePath(currentDirectory, typed);
        std::error_code ec;
        if (std::filesystem::is_directory(PathFromUtf8(full), ec)) {
            SetNameText("");
            GoToDirectory(full, true);
            return;
        }
        if (fileConfig.dialogType == FileDialogType::Save) {
            // The chosen type's extension goes on before anything else, so
            // the "Replace it?" question is asked about the file that will
            // be written. The field shows the name as it will be saved.
            const std::string named = WithSaveExtension(typed);
            if (named != typed) SetNameText(named);
            // A name the file system cannot hold is refused here, with the
            // reason, rather than failing later in the caller's write.
            if (fileConfig.validateNames) {
                const std::string leaf = PathToUtf8(PathFromUtf8(named).filename());
                const std::string reason = InvalidFileNameReason(leaf);
                if (!reason.empty()) {
                    UltraCanvasDialogManager::ShowError(
                            "\"" + leaf + "\" cannot be used as a file name: it " + reason + ".",
                            Tr("Save"), nullptr, this);
                    return;
                }
            }
            const std::string target = CombinePath(currentDirectory, named);
            std::filesystem::path parent = PathFromUtf8(target).parent_path();
            if (!parent.empty() && !std::filesystem::is_directory(parent, ec)) {
                // A name typed with a folder in front of it that is not
                // there: say so, as the platforms' save dialogs do, rather
                // than leave OK doing nothing.
                UltraCanvasDialogManager::ShowInformation(
                        TrF("The folder \"{0}\" does not exist.\n"
                            "Check the path, or choose a folder from the tree.", PathToUtf8(parent)),
                        Tr("Folder Not Found"), nullptr, this);
                return;
            }
            Accept({target});
            return;
        }
        // Open: only a file that is there.
        if (std::filesystem::is_regular_file(PathFromUtf8(full), ec)) {
            Accept({full});
            return;
        }
        // Nothing of that name here. Before this a click on OK was simply
        // swallowed, which read as a dead button; the platforms' open dialogs
        // all say what was wrong. The dialog stays open on the name typed.
        UltraCanvasDialogManager::ShowInformation(
                TrF("\"{0}\" was not found in\n{1}.\n\n"
                    "Check the name, or choose a file from the list.", typed, currentDirectory),
                Tr("File Not Found"), nullptr, this);
    }

    void UltraCanvasFileDialog::Accept(const std::vector<std::string>& files) {
        if (files.empty() || overwritePromptOpen) return;
        // Save over a file that is there: ask first, as the platforms' own
        // save dialogs do. No answers leaves the dialog open on the name.
        if (fileConfig.dialogType == FileDialogType::Save && fileConfig.confirmOverwrite) {
            const std::filesystem::path target =
                    PathFromUtf8(CombinePath(currentDirectory, files.front()));
            std::error_code ec;
            if (std::filesystem::exists(target, ec) && !ec) {
                overwritePromptOpen = true;
                std::weak_ptr<UltraCanvasUIElement> weak = weak_from_this();
                const std::string name = PathToUtf8(target.filename());
                UltraCanvasDialogManager::ShowConfirmation(
                        "\"" + name + "\" already exists.\nDo you want to replace it?",
                        Tr("Replace File"),
                        [weak, this, files](bool replace) {
                            if (weak.expired()) return;
                            overwritePromptOpen = false;
                            if (replace) FinishAccept(files);
                        },
                        this);
                return;
            }
        }
        FinishAccept(files);
    }

    void UltraCanvasFileDialog::FinishAccept(const std::vector<std::string>& files) {
        selectedFiles = files;
        // A file opened or saved goes on the system's recent list; a folder
        // picked is not a file worked on.
        if (fileConfig.addToRecent && fileConfig.dialogType != FileDialogType::SelectFolder) {
            for (const std::string& path : GetSelectedFilePaths()) {
                UltraCanvasFileLoader::NotifyRecentFile(path);
            }
        }
        if (fileConfig.allowMultipleSelection) {
            if (onFilesSelected) onFilesSelected(GetSelectedFilePaths());
        } else if (onFileSelected) {
            onFileSelected(GetSelectedFilePath());
        }
        CloseDialog(DialogResult::OK);
    }

// ----- navigation -----
    void UltraCanvasFileDialog::NavigateToDirectory(const std::string& dirName) {
        if (dirName == "..") {
            NavigateToParentDirectory();
            return;
        }
        GoToDirectory(CombinePath(currentDirectory, dirName), true);
    }

    void UltraCanvasFileDialog::NavigateToParentDirectory() {
        const std::filesystem::path current = PathFromUtf8(currentDirectory);
        const std::filesystem::path parentPath = current.parent_path();
        if (!HasCurrentFolder()) return;   // nothing is above the Computer page
        if (!parentPath.empty() && parentPath != current) {
            GoToDirectory(PathToUtf8(parentPath), true);
        } else {
            // Above a drive's root are the drives, as in UltraFiler.
            ShowComputerPage();
        }
    }

    std::string UltraCanvasFileDialog::WithSaveExtension(const std::string& name) const {
        const auto& filters = fileConfig.filters;
        const int count = static_cast<int>(filters.size());
        std::string named = name;
        if (fileConfig.filterToggles) {
            // Several types can be on: a name of any of them stands, any
            // other takes the first one's extension.
            int first = -1;
            bool fits = false;
            for (int i : activeFilters) {
                if (i < 0 || i >= count) continue;
                if (ApplySaveExtension(name, filters[i], filters) == name) { fits = true; break; }
                if (first < 0) first = i;
            }
            if (!fits && first >= 0) named = ApplySaveExtension(name, filters[first], filters);
        } else {
            const int chosen = fileConfig.selectedFilterIndex;
            if (chosen >= 0 && chosen < count) named = ApplySaveExtension(name, filters[chosen], filters);
        }
        // A type that names no extension (All files) leaves a bare name
        // bare: the caller's default extension, if it gave one, goes on.
        if (!fileConfig.defaultExtension.empty()) {
            named = ApplyDefaultExtension(named, fileConfig.defaultExtension);
        }
        return named;
    }

// ----- save: the file icon and the type's settings -----
    std::string UltraCanvasFileDialog::GetSaveTypeName() const {
        std::string typed = fileNameInput ? fileNameInput->GetText() : std::string();
        while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.back()))) typed.pop_back();
        while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.front()))) typed.erase(0, 1);
        // Nothing typed yet is still a file of the chosen type.
        return WithSaveExtension(typed.empty() ? std::string("untitled") : typed);
    }

    void UltraCanvasFileDialog::SetNameText(const std::string& text) {
        if (!fileNameInput) return;
        // SetText is not an edit, so the field's onTextChanged does not run:
        // what follows the name is brought along here. The listing stays
        // narrowed by what the user typed - a name the dialog puts in (the
        // file clicked, the type's extension) is no search - until the field
        // is emptied.
        fileNameInput->SetText(text);
        if (text.empty()) SetNameFilter(std::string());
        UpdateSaveTypeDecorations();
        UpdateOkButton();
    }

    void UltraCanvasFileDialog::UpdateSaveTypeDecorations() {
        if (fileConfig.dialogType != FileDialogType::Save) return;
        const std::string name = GetSaveTypeName();
        // The last component: a name typed with a folder in front of it is
        // still that file.
        const size_t slash = name.find_last_of("/\\");
        const std::string leaf = slash == std::string::npos ? name : name.substr(slash + 1);
        if (fileIcon) fileIcon->SetFileName(leaf);
        UpdatePictureSizeLabel();
        if (!saveSettingsButton) return;

        const size_t dot = leaf.find_last_of('.');
        const std::string type = (dot == std::string::npos || dot == 0 || dot + 1 >= leaf.size())
                                         ? std::string() : leaf.substr(dot + 1);
        FileSaveFormat format;
        const bool known = !type.empty() && UltraCanvasFileLoader::FindSaveFormat(type, format);
        // A picture of known size in a pixel format can at least be given
        // another size, settings of its own or not (BMP).
        const bool offersSize = known && format.bitmap && HasPictureSize();
        const bool hasSettings = known && (!format.settings.empty() || offersSize);
        saveSettingsButton->SetDisabled(!hasSettings);
        if (hasSettings) {
            saveSettingsButton->SetTooltip(format.settings.empty()
                    ? TrF("{0} settings: the size it is written at", format.name)
                    : TrF("{0} settings: how the file is written", format.name));
        } else if (type.empty()) {
            saveSettingsButton->SetTooltip(Tr("Settings: the name has no type to choose settings for"));
        } else {
            saveSettingsButton->SetTooltip(TrF("Settings: .{0} files have none to choose", type));
        }
    }

    void UltraCanvasFileDialog::ShowSaveTypeSettings() {
        if (fileConfig.dialogType != FileDialogType::Save) return;
        std::weak_ptr<UltraCanvasUIElement> weak = weak_from_this();
        FileSavePicture picture;
        picture.width = fileConfig.imageWidth;
        picture.height = fileConfig.imageHeight;
        picture.drawing = fileConfig.imageIsDrawing;
        picture.pixels = fileConfig.picturePixels;
        UltraCanvasFileLoader::ShowSaveSettingsDialog(
                GetSaveTypeName(), picture, saveImageSize, this,
                [weak, this](DialogResult result, const FileSaveImageSize& size) {
                    if (weak.expired() || result != DialogResult::OK) return;
                    saveImageSize = size;
                    UpdatePictureSizeLabel();
                },
                // At this dialog's type size, so the settings read as part of it.
                GetStyle().messageFontSize);
    }

    namespace {
        // "16:9" - the proportions in the smallest whole numbers, or, when
        // those are too long to read (1366 x 768 is 683:384), as "1.78:1".
        std::string AspectRatioText(int width, int height) {
            if (width <= 0 || height <= 0) return std::string();
            const int divisor = std::gcd(width, height);
            const int a = width / divisor, b = height / divisor;
            if (a <= 32 && b <= 32) return std::to_string(a) + ":" + std::to_string(b);
            // Two decimals of the longer side over the shorter.
            const bool wide = width >= height;
            const long hundredths = std::lround(100.0 * (wide ? width : height) / (wide ? height : width));
            std::string decimal = std::to_string(hundredths / 100) + ".";
            const long fraction = hundredths % 100;
            if (fraction < 10) decimal += "0";
            decimal += std::to_string(fraction);
            return wide ? decimal + ":1" : "1:" + decimal;
        }
    } // namespace

    void UltraCanvasFileDialog::UpdatePictureSizeLabel() {
        if (!pictureSizeLabel) return;
        const std::string name = GetSaveTypeName();
        const size_t dot = name.find_last_of('.');
        std::string type = (dot == std::string::npos || dot + 1 >= name.size())
                                   ? std::string() : name.substr(dot + 1);
        std::transform(type.begin(), type.end(), type.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        // A pixel type this build writes, or a drawing type: the inventory's
        // answer, never a list of the dialog's own.
        FileSaveFormat format;
        const bool bitmap = !type.empty() &&
                ((UltraCanvasFileLoader::FindSaveFormat(type, format) && format.bitmap) ||
                 UltraCanvasFileLoader::CanSaveImage(type));
        bool vector = false;
        if (!bitmap && !type.empty()) {
            const std::vector<std::string> drawings = UltraCanvasFileLoader::GetVectorSaveExtensions();
            vector = std::find(drawings.begin(), drawings.end(), type) != drawings.end();
        }
        std::string text;
        if (bitmap || vector) {
            // The size chosen in the Settings this once, else the picture's.
            const FileSaveImageSize chosen = GetSaveImageSize();
            const int w = chosen.IsOriginal() ? fileConfig.imageWidth : chosen.width;
            const int h = chosen.IsOriginal() ? fileConfig.imageHeight : chosen.height;
            const std::string ratio = "(" + AspectRatioText(w, h) + ")";
            text = bitmap ? std::to_string(w) + " \xC3\x97 " + std::to_string(h) + " pixels " + ratio
                          : ratio;
        }
        pictureSizeLabel->SetText(text);
    }

    bool UltraCanvasFileDialog::HasPictureSize() const {
        return fileConfig.imageWidth > 0 && fileConfig.imageHeight > 0;
    }

    FileSaveImageSize UltraCanvasFileDialog::GetSaveImageSize() const {
        if (fileConfig.dialogType != FileDialogType::Save || !HasPictureSize() ||
            saveImageSize.IsOriginal())
            return FileSaveImageSize();
        // Only a pixel format is written at a size: the type may have been
        // switched to another since the size was chosen.
        FileSaveFormat format;
        if (!UltraCanvasFileLoader::FindSaveFormat(GetSaveTypeName(), format) || !format.bitmap)
            return FileSaveImageSize();
        return saveImageSize;
    }

    void UltraCanvasFileDialog::OnFileIconDropped(UltraCanvasUIElement* target,
                                                  const Point2Di& windowPoint) {
        (void)windowPoint;   // the targets already know where the pointer is
        // The folder the target showed as the drop's destination: the folder
        // framed in the listing (or, over its empty space, the folder it
        // shows), or the highlighted row of the tree.
        std::string folder;
        for (UltraCanvasUIElement* e = target; e; e = e->GetParentContainer()) {
            if (UltraCanvasFilerWidget* listing = ActiveListing(); listing && e == listing) {
                folder = listing->GetIncomingDropFolder();
                break;
            }
            if (folderTree && e == folderTree.get()) {
                if (TreeNode* node = folderTree->GetDropTargetNode()) {
                    const std::string& id = node->data.nodeId;
                    if (IsFolderNode(id)) folder = TreeNodePath(id);
                }
                break;
            }
        }
        SaveIntoDroppedFolder(folder);
    }

    void UltraCanvasFileDialog::ShowPathInBreadcrumb() {
        if (!pathBreadcrumb) return;
        if (!HasCurrentFolder()) {
            // The Computer page is above every path; the drives stay one click
            // away, as they are on every other path.
            BreadcrumbItem computer("__computer__", Tr("Computer"));
            computer.tooltip = Tr("Computer");
            computer.hasDropdown = true;
            computer.sortDropdownItems = true;
            computer.dropdownAvailableProvider = []() { return !ListDriveRoots().empty(); };
            computer.dropdownItemsProvider = [this]() {
                std::vector<MenuItemData> drives;
                for (const std::string& root : ListDriveRoots())
                    drives.emplace_back(root, [this, root]() { GoToDirectory(root, true); });
                return drives;
            };
            pathBreadcrumb->SetTooltip(Tr("Computer"));
            pathBreadcrumb->SetItems({computer});
            return;
        }
        // The whole path on hover, which a collapsed strip does not show.
        pathBreadcrumb->SetTooltip(currentDirectory);
        if (currentDirectory.empty()) return;
        FolderBreadcrumbOptions options;
        options.folderMenu = [strip = pathBreadcrumb.get()](const std::string& folder) {
            return FolderPathMenu(folder, strip);
        };
        options.onComputerClick = [this]() { ShowComputerPage(); };
        BuildFolderBreadcrumb(pathBreadcrumb.get(), currentDirectory,
                              [this](const std::string& folder) { GoToDirectory(folder, true); }, options);
    }

// ----- computer, history, favorites -----
    bool UltraCanvasFileDialog::HasCurrentFolder() const {
        if (shownPage == ListingPage::Computer) return false;
        return shownPage == ListingPage::Folder || pageUnderPlaces == ListingPage::Folder;
    }

    UltraCanvasFilerWidget* UltraCanvasFileDialog::ActiveListing() const {
        switch (shownPage) {
            case ListingPage::Folder:    return filerView.get();
            case ListingPage::Computer:  return computerPage ? computerPage->GetFolderTiles().get() : nullptr;
            case ListingPage::History:
            case ListingPage::Favorites: return placesView.get();
        }
        return nullptr;
    }

    void UltraCanvasFileDialog::ShowListingPage(ListingPage page) {
        if (page == shownPage) return;
        DropListingSelection();
        UltraCanvasFilerWidget* left = ActiveListing();
        const bool hadFocus = left && GetFocusedElement() == left;
        shownPage = page;
        const bool places = page == ListingPage::History || page == ListingPage::Favorites;
        if (!places) pageUnderPlaces = page;
        if (filerView) filerView->SetVisible(page == ListingPage::Folder);
        if (computerPage) computerPage->SetVisible(page == ListingPage::Computer);
        if (placesPane) placesPane->SetVisible(places);
        // The keyboard goes on in the listing that took the place of the one
        // it was in.
        if (hadFocus) SetFocusedElement(ActiveListing());
        // The monitor, the clock and the heart show what is up.
        ApplyToolbarLook();
        UpdateToolbar();
        if (listingFrame) listingFrame->InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasFileDialog::BuildComputerPage() {
        if (computerPage || !listingFrame) return;
        computerPage = std::make_shared<UltraCanvasComputerPage>("FileDialogComputerPage");
        computerPage->SetFontSize(style.messageFontSize);
        computerPage->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        computerPage->SetVisible(false);
        computerPage->onFolderOpened = [this](const std::string& folder) { GoToDirectory(folder, true); };
        computerPage->onSelectionChanged = [this](const std::string&) { UpdateOkButton(); };
        listingFrame->AddChild(computerPage);
    }

    void UltraCanvasFileDialog::ShowComputerPage() {
        if (shownPage == ListingPage::Computer) return;
        BuildComputerPage();
        ShowListingPage(ListingPage::Computer);
        // Listed each time it is shown: a stick plugged in since is on it.
        computerPage->ClearSelection();
        computerPage->Refresh();
        ShowPathInBreadcrumb();
        // No folder is shown, so the tree marks none.
        if (folderTree) folderTree->ClearSelection();
        RecordVisited(std::string());
    }

    void UltraCanvasFileDialog::BuildPlacesPane() {
        if (placesPane || !listingFrame) return;
        placesPane = std::make_shared<UltraCanvasContainer>("FileDialogPlaces");
        placesPane->layout.SetFlexColumn().SetFlexGap(4)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        placesPane->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        {
            ContainerStyle still = placesPane->GetContainerStyle();
            still.autoShowScrollbars = false;
            placesPane->SetContainerStyle(still);
        }
        placesPane->SetVisible(false);

        // Files or folders, as the two pages of UltraFiler's view. A Save and
        // a folder picker choose a place, and list folders alone.
        if (fileConfig.dialogType == FileDialogType::Open ||
            fileConfig.dialogType == FileDialogType::OpenMultiple) {
            placesKind = std::make_shared<UltraCanvasSegmentedControl>(
                    "FileDialogPlacesKind", 0, 0, 200, kFileDialogFieldHeight - 4);
            placesKind->SetWidthMode(SegmentWidthMode::FitContent);
            placesKind->AddSegment(Tr("Files"));
            placesKind->AddSegment(Tr("Folders"));
            placesKind->SetSelectedIndex(0);
            placesKind->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Start);
            placesKind->onSegmentSelected = [this](int) {
                DropListingSelection();
                ShowPlacesEntries();
            };
            placesPane->AddChild(placesKind);
        }

        placesView = std::make_shared<UltraCanvasFilerWidget>("FileDialogPlacesList");
        placesView->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        placesView->SetViewType(kFileDialogViews[viewIndex]);
        placesView->SetDetailsColumnVisible(FilerDetailsColumn::CreatedDate, false);
        placesView->SetDetailsColumnVisible(FilerDetailsColumn::Attributes, false);
        placesView->SetDetailsColumnVisible(FilerDetailsColumn::Info, false);
        placesView->SetDetailsColumnVisible(FilerDetailsColumn::Type, false);
        // A file list has the Path column, which says here what the size says
        // in a folder: which one of two it is. Both do not fit.
        placesView->SetDetailsColumnVisible(FilerDetailsColumn::Size, false);
        placesView->SetDetailsColumnWidth(FilerDetailsColumn::ModifiedDate, modifiedColumnWidth);
        // Used lately first, or in the order they were pinned: the order is
        // what these lists say. What is on them was put there on purpose,
        // hidden or not.
        placesView->SetFileListOrderPreserved(true);
        placesView->SetShowHiddenFiles(true);
        placesView->SetSelectionInfoVisible(false);
        placesView->SetHoverIconMenuEnabled(fileConfig.hoverIconMenu);
        placesView->SetActivateOpensWithDefaultApp(false);
        placesView->folderIconProvider = [](const FilerEntry& entry) {
            return WellKnownFolderIcon(entry.path);
        };
        placesView->onSelectionChanged = [this](const std::vector<FilerEntry>& selected) {
            OnListingSelectionChanged(selected);
        };
        placesView->onFileActivated = [this](const FilerEntry& entry) {
            AcceptActivatedFile(entry.path);
        };
        // The widget goes into a folder that is opened in it; the dialog goes
        // there instead. What is no folder is an archive, which the folder
        // listing opens like one.
        placesView->onPathChanged = [this](const std::string& path) {
            if (path.empty()) return;
            std::error_code ec;
            if (std::filesystem::is_directory(PathFromUtf8(path), ec)) {
                GoToDirectory(path, true);
            } else if (filerView) {
                ShowListingPage(ListingPage::Folder);
                filerView->SetPath(path);
            }
        };
        placesPane->AddChild(placesView);
        listingFrame->AddChild(placesPane);
        ApplyListingFilter();
        placesView->SetNameFilter(nameFilter);
    }

    void UltraCanvasFileDialog::TogglePlaces(ListingPage page) {
        if (shownPage == page) {
            ShowListingPage(pageUnderPlaces);
            return;
        }
        BuildPlacesPane();
        ShowListingPage(page);
        RefreshPlaces();
    }

    void UltraCanvasFileDialog::RefreshPlaces() {
        ShowPlacesEntries();
        ReadPlaces(shownPage);
    }

    void UltraCanvasFileDialog::ShowPlacesEntries() {
        if (!placesView || (shownPage != ListingPage::History && shownPage != ListingPage::Favorites)) return;
        const std::shared_ptr<PlacesLists>& lists =
                shownPage == ListingPage::History ? historyLists : favoritesLists;
        const bool folders = !placesKind || placesKind->GetSelectedIndex() == 1;
        std::vector<FilerEntry> entries;
        if (lists) entries = folders ? lists->folders : lists->files;
        placesView->UpdateFileList(std::move(entries), true);
        // Not read yet: what comes is on its way.
        placesView->SetFileListEmptyMessage(lists ? std::string() : Tr("Loading"));
        if (!nameFilter.empty()) placesView->SetNameFilter(nameFilter);
        UpdateOkButton();
    }

    void UltraCanvasFileDialog::ReadPlaces(ListingPage page) {
        const bool history = page == ListingPage::History;
        bool& busy = history ? readingHistory : readingFavorites;
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (busy || !app) return;
        busy = true;
        std::weak_ptr<UltraCanvasUIElement> weak = weak_from_this();
        // Detached, not joined: an entry on a share that is gone can hold the
        // system up for many seconds, and closing the dialog must not wait for
        // that. The thread reaches the dialog only through PostToUIThread,
        // guarded by the weak pointer.
        auto read = [weak, this, history]() {
            auto lists = std::make_shared<PlacesLists>();
            try {
                FilerDiskProbe disk;
                if (history) {
                    FilerHistoryLists recorded;
                    ReadFilerHistory(recorded);
                    // More than one list's worth is asked for: entries whose
                    // file is gone fall out.
                    const FilerSystemRecents system = SortSystemRecents(
                            UltraCanvasFileLoader::ListSystemRecentFiles(kPlacesLimit * 3),
                            kPlacesLimit * 2, nullptr, disk);
                    const auto merged = [&](FilerHistoryKind kind) {
                        return MergeFilerHistory(recorded.Of(kind), system.lists[FilerHistoryKindIndex(kind)],
                                                 recorded.ClearedAt(kind), kPlacesLimit * 2);
                    };
                    lists->files = EntriesThatAreThere(merged(FilerHistoryKind::File), false, disk);
                    lists->folders = EntriesThatAreThere(merged(FilerHistoryKind::Folder), true, disk);
                } else {
                    lists->files = EntriesThatAreThere(ReadFilerPins("file"), false, disk);
                    lists->folders = EntriesThatAreThere(ReadFilerPins("folder"), true, disk);
                }
            } catch (const std::exception&) {
                // An exception leaving a std::thread ends the process; what was
                // read up to here is shown.
            }
            auto* running = UltraCanvasApplicationBase::GetCurrent();
            if (!running) return;
            running->PostToUIThread([weak, this, history, lists]() {
                if (weak.expired()) return;
                (history ? readingHistory : readingFavorites) = false;
                std::shared_ptr<PlacesLists>& shown = history ? historyLists : favoritesLists;
                const auto same = [](const std::vector<FilerEntry>& a, const std::vector<FilerEntry>& b) {
                    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                                      [](const FilerEntry& x, const FilerEntry& y) {
                                          return x.path == y.path && x.size == y.size &&
                                                 x.modifiedTime == y.modifiedTime;
                                      });
                };
                const bool nothingNew = shown && same(shown->files, lists->files) &&
                                        same(shown->folders, lists->folders);
                shown = lists;
                const bool up = shownPage == (history ? ListingPage::History : ListingPage::Favorites);
                if (up && !nothingNew) ShowPlacesEntries();
            });
        };
#ifdef __EMSCRIPTEN__
        read();   // a page's own files: nothing to wait for, and no threads
#else
        std::thread(std::move(read)).detach();
#endif
    }

    void UltraCanvasFileDialog::AcceptActivatedFile(const std::string& path) {
        // Closing the dialog from inside the widget's own event handler
        // would free the widget under it: accept on the next loop pass.
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        activationPending = true;
        std::weak_ptr<UltraCanvasUIElement> weak = weak_from_this();
        app->PostToUIThread([weak, this, path]() {
            if (weak.expired()) return;
            activationPending = false;
            Accept({path});
        });
    }

// ----- back and forward -----
    void UltraCanvasFileDialog::RecordVisited(const std::string& place) {
        if (!steppingVisited && (visited.empty() || visited[visitedIndex] != place)) {
            // A new place ends what Forward led to.
            if (!visited.empty()) visited.resize(visitedIndex + 1);
            visited.push_back(place);
            visitedIndex = visited.size() - 1;
        }
        UpdateToolbar();
    }

    void UltraCanvasFileDialog::StepVisited(int by) {
        while (true) {
            const long next = static_cast<long>(visitedIndex) + by;
            if (next < 0 || next >= static_cast<long>(visited.size())) break;
            const std::string place = visited[static_cast<size_t>(next)];
            std::error_code ec;
            const bool folder = place.empty() || std::filesystem::is_directory(PathFromUtf8(place), ec);
            bool archive = false;
            if (!folder) {
                // A folder inside an archive the listing was opened on: the
                // nearest part of the path that is there is the archive.
                std::filesystem::path outer = PathFromUtf8(place);
                while (outer.has_relative_path() && !std::filesystem::exists(outer, ec))
                    outer = outer.parent_path();
                archive = std::filesystem::is_regular_file(outer, ec);
            }
            if (!folder && !archive) {
                // Gone since: the step leads on to the place before it.
                visited.erase(visited.begin() + next);
                if (by < 0) --visitedIndex;
                continue;
            }
            visitedIndex = static_cast<size_t>(next);
            steppingVisited = true;
            if (place.empty()) {
                ShowComputerPage();
            } else if (folder) {
                GoToDirectory(place, true);
            } else if (filerView) {
                ShowListingPage(ListingPage::Folder);
                filerView->SetPath(place);
            }
            steppingVisited = false;
            break;
        }
        UpdateToolbar();
    }

    void UltraCanvasFileDialog::UpdateToolbar() {
        if (!upButton) return;
        const bool folder = shownPage == ListingPage::Folder;
        backButton->SetDisabled(visitedIndex == 0);
        forwardButton->SetDisabled(visitedIndex + 1 >= visited.size());
        upButton->SetDisabled(!HasCurrentFolder());
        // History and Favorites have an order of their own, and the Computer
        // page a look of its own.
        if (sortButton) sortButton->SetDisabled(!folder);
        if (viewSelector) viewSelector->SetDisabled(shownPage == ListingPage::Computer);
        UpdateOkButton();
    }

    void UltraCanvasFileDialog::UpdateOkButton() {
        bool usable = HasCurrentFolder();
        if (!usable) {
            std::string typed = fileNameInput ? fileNameInput->GetText() : std::string();
            usable = !typed.empty() && PathFromUtf8(typed).is_absolute();
            if (const UltraCanvasFilerWidget* listing = ActiveListing())
                usable = usable || !listing->GetSelectedEntries().empty();
        }
        SetButtonDisabled(DialogButton::OK, !usable);
    }

// ----- sorting -----
    void UltraCanvasFileDialog::OnListingSortChanged() {
        if (!sortButton || !filerView) return;
        sortButton->SetIcon(FileDialogIconPath(filerView->IsSortAscending() ? "sort-up.svg" : "sort-down.svg"));
        sortButton->RequestRedraw();
    }

    void UltraCanvasFileDialog::ShowSortMenu() {
        auto* win = GetWindow();
        if (!win || !sortButton || !filerView) return;
        // A second click on the button closes the menu it opened.
        if (sortMenu && sortMenu->IsVisible()) {
            win->ClosePopup(*sortMenu, ClosePopupReason::Manual);
            sortMenu.reset();
            return;
        }
        sortMenu = std::make_shared<UltraCanvasMenu>("FileDialogSortMenu", 0, 0, 180, 0);
        sortMenu->SetMenuType(MenuType::PopupMenu);
        const std::pair<FilerSortField, std::string> fields[] = {
                {FilerSortField::Name, Tr("Name")},
                {FilerSortField::Size, Tr("Size")},
                {FilerSortField::Type, Tr("Type")},
                {FilerSortField::ModifiedDate, Tr("Date modified")},
                {FilerSortField::CreatedDate, Tr("Date created")}};
        for (const auto& [field, name] : fields) {
            sortMenu->AddItem(MenuItemData::Radio(name, 1, filerView->GetSortField() == field,
                                                  [this, field = field]() { filerView->SetSortField(field); }));
        }
        sortMenu->AddItem(MenuItemData::Separator());
        sortMenu->AddItem(MenuItemData::Radio(Tr("Ascending"), 2, filerView->IsSortAscending(),
                                              [this]() { filerView->SetSortAscending(true); }));
        sortMenu->AddItem(MenuItemData::Radio(Tr("Descending"), 2, !filerView->IsSortAscending(),
                                              [this]() { filerView->SetSortAscending(false); }));
        const Point2Df origin = sortButton->GetPositionInWindow();
        const Rect2Df local = sortButton->GetLocalBounds();
        const Rect2Di anchor(static_cast<int>(origin.x), static_cast<int>(origin.y),
                             static_cast<int>(local.width), static_cast<int>(local.height));
        PopupElementSettings settings;
        settings.popupOwner = sortButton;
        settings.closeByEscapeKey = true;
        settings.closeByClickOutside = true;
        sortMenu->OpenMenuAnchored(anchor, *win, settings, 2);
    }

    void UltraCanvasFileDialog::SaveIntoDroppedFolder(const std::string& folder) {
        if (folder.empty()) return;
        if (folder == currentDirectory && shownPage == ListingPage::Folder) return;
        // A folder of an archive the listing is browsing is not a place a
        // file can be written to.
        std::error_code ec;
        if (!std::filesystem::is_directory(PathFromUtf8(folder), ec) || ec) return;
        // The folder field, the listing and the tree all follow.
        GoToDirectory(folder, true);
    }

    bool UltraCanvasFileDialog::OnEvent(const UCEvent& event) {
        if (event.type == UCEventType::KeyDown && event.virtualKey == UCKeys::Escape &&
            fileIcon && fileIcon->IsDragging()) {
            fileIcon->CancelDrag();
            return true;
        }
        return UltraCanvasModalDialog::OnEvent(event);
    }

    bool UltraCanvasFileDialog::IsFileMatchingFilter(const std::string& fileName) const {
        return MatchesTypeFilter(fileName);
    }

    std::string UltraCanvasFileDialog::GetFileExtension(const std::string& fileName) const {
        size_t dotPos = fileName.find_last_of('.');
        if (dotPos != std::string::npos && dotPos < fileName.length() - 1) {
            return fileName.substr(dotPos + 1);
        }
        return "";
    }

    std::string UltraCanvasFileDialog::CombinePath(const std::string& dir, const std::string& file) const {
        std::filesystem::path path = PathFromUtf8(dir);
        path /= PathFromUtf8(file);
        return PathToUtf8(path);
    }

// ===== DIALOG MANAGER IMPLEMENTATION =====

// ===== ASYNC CALLBACK-BASED DIALOGS =====
    void UltraCanvasDialogManager::ShowMessage(const std::string& message, const std::string& title,
                                               DialogType type, DialogButtons buttons,
                                               std::function<void(DialogResult)> onResult,
                                               UltraCanvasWindowBase* parent) {
        if (!enabled) {
            if (onResult) onResult(DialogResult::Cancel);
            return;
        }

        // If native dialogs are enabled, use them (blocking call)
        if (useNativeDialogs) {
            DialogResult result = UltraCanvasNativeDialogs::ShowMessage(message, title, type, buttons, parent);
            if (onResult) onResult(result);
            return;
        }

        // Otherwise, use internal UltraCanvas dialogs (non-blocking)
        auto dialog = CreateMessageDialog(message, title, type, buttons);
        ShowDialog(dialog, onResult, parent);
    }

    void UltraCanvasDialogManager::ShowInformation(const std::string& message, const std::string& title,
                                                   std::function<void(DialogResult)> onResult,
                                                   UltraCanvasWindowBase* parent) {
        if (useNativeDialogs && enabled) {
            DialogResult result = UltraCanvasNativeDialogs::ShowInfo(message, title, parent);
            if (onResult) onResult(result);
            return;
        }
        ShowMessage(message, title, DialogType::Information, DialogButtons::OK, onResult, parent);
    }

    void UltraCanvasDialogManager::ShowQuestion(const std::string& message, const std::string& title,
                                                std::function<void(DialogResult)> onResult,
                                                UltraCanvasWindowBase* parent) {
        if (useNativeDialogs && enabled) {
            DialogResult result = UltraCanvasNativeDialogs::ShowQuestion(message, title, DialogButtons::YesNo, parent);
            if (onResult) onResult(result);
            return;
        }
        ShowMessage(message, title, DialogType::Question, DialogButtons::YesNo, onResult, parent);
    }

    void UltraCanvasDialogManager::ShowWarning(const std::string& message, const std::string& title,
                                               std::function<void(DialogResult)> onResult,
                                               UltraCanvasWindowBase* parent) {
        if (useNativeDialogs && enabled) {
            DialogResult result = UltraCanvasNativeDialogs::ShowWarning(message, title, parent);
            if (onResult) onResult(result);
            return;
        }
        ShowMessage(message, title, DialogType::Warning, DialogButtons::OKCancel, onResult, parent);
    }

    void UltraCanvasDialogManager::ShowError(const std::string& message, const std::string& title,
                                             std::function<void(DialogResult)> onResult,
                                             UltraCanvasWindowBase* parent) {
        if (useNativeDialogs && enabled) {
            DialogResult result = UltraCanvasNativeDialogs::ShowError(message, title, parent);
            if (onResult) onResult(result);
            return;
        }
        ShowMessage(message, title, DialogType::Error, DialogButtons::OK, onResult, parent);
    }

    void UltraCanvasDialogManager::ShowConfirmation(const std::string& message, const std::string& title,
                                                    std::function<void(bool confirmed)> onResult,
                                                    UltraCanvasWindowBase* parent) {
        if (useNativeDialogs && enabled) {
            bool confirmed = UltraCanvasNativeDialogs::ConfirmYesNo(message, title, parent);
            if (onResult) onResult(confirmed);
            return;
        }
        ShowMessage(message, title, DialogType::Question, DialogButtons::YesNo,
                    [onResult](DialogResult r) {
                        if (onResult) onResult(r == DialogResult::Yes);
                    }, parent);
    }

// ===== CUSTOM DIALOGS =====
    std::shared_ptr<UltraCanvasModalDialog> UltraCanvasDialogManager::CreateDialog(const DialogConfig& config) {
        auto dialog = std::make_shared<UltraCanvasModalDialog>();
        dialog->CreateDialog(config);
        return dialog;
    }

    void UltraCanvasDialogManager::ShowDialog(std::shared_ptr<UltraCanvasModalDialog> dialog,
                                              std::function<void(DialogResult)> onResult,
                                              UltraCanvasWindowBase* parent) {
        if (!enabled || !dialog) {
            if (onResult) onResult(DialogResult::Cancel);
            return;
        }

        if (onResult) {
            dialog->onResult = onResult;
        }
        dialog->ShowModal(parent);
    }

    void UltraCanvasDialogManager::ShowInputDialog(const std::string& prompt, const std::string& title,
                                                   const std::string& defaultValue, InputType type,
                                                   std::function<void(DialogResult, const std::string&)> onResult,
                                                   UltraCanvasWindowBase* parent) {
        if (!enabled) {
            if (onResult) onResult(DialogResult::Cancel, "");
            return;
        }

        // If native dialogs are enabled, use them (blocking call)
        if (useNativeDialogs) {
            NativeInputResult result;
            if (type == InputType::Password) {
                result = UltraCanvasNativeDialogs::InputPassword(prompt, title, parent);
            } else {
                result = UltraCanvasNativeDialogs::InputText(prompt, title, defaultValue, parent);
            }
            if (onResult) onResult(result.result, result.value);
            return;
        }

        // Otherwise, use internal UltraCanvas dialogs (non-blocking)
        InputDialogConfig config;
        config.title = title;
        config.inputLabel = prompt;
        config.defaultValue = defaultValue;
        config.inputType = type;

        auto dialog = CreateInputDialog(config);
        ShowDialog(dialog, [onResult, dialog](DialogResult result) {
            if (onResult) {
                onResult(result, dialog->GetInputValue());
            }
        }, parent);
    }

    void UltraCanvasDialogManager::ShowInputDialog(const InputDialogConfig& config,
                                                   std::function<void(DialogResult, const std::string&)> onResult,
                                                   UltraCanvasWindowBase* parent) {
        if (!enabled) {
            if (onResult) onResult(DialogResult::Cancel, "");
            return;
        }
        if (useNativeDialogs) {
            ShowInputDialog(config.inputLabel, config.title, config.defaultValue, config.inputType,
                            std::move(onResult), parent);
            return;
        }
        auto dialog = CreateInputDialog(config);
        ShowDialog(dialog, [onResult, dialog](DialogResult result) {
            if (onResult) onResult(result, dialog->GetInputValue());
        }, parent);
    }

    void UltraCanvasDialogManager::CloseAllDialogs() {
        // Close from a copy. Closing a dialog unregisters it - erases it from
        // activeDialogs - and runs its result callback, which may open or close
        // dialogs itself. Walking activeDialogs itself skipped every second
        // dialog (each erase moved the next one under the loop's iterator) and
        // went on to read the vacated slots past its end; and the clear()
        // after it unregistered a dialog a callback had just opened, which
        // stayed on screen out of the manager's reach.
        const std::vector<std::shared_ptr<UltraCanvasModalDialog>> closing = activeDialogs;
        for (const auto& dialog : closing) {
            if (dialog) {
                dialog->CloseDialog(DialogResult::Cancel);
            }
        }
        // Drop whatever of those is still registered (a dialog that was never
        // shown cannot close), but keep a dialog a result callback opened.
        std::erase_if(activeDialogs, [&closing](const std::shared_ptr<UltraCanvasModalDialog>& dialog) {
            return std::find(closing.begin(), closing.end(), dialog) != closing.end();
        });
    }

    std::shared_ptr<UltraCanvasModalDialog> UltraCanvasDialogManager::GetCurrentModalDialog() {
        auto* app = UltraCanvasApplication::GetInstance();
        auto* modalWin = app ? app->GetCurrentModalWindow() : nullptr;
        if (modalWin) {
            for (auto& dialog : activeDialogs) {
                if (dialog.get() == modalWin) return dialog;
            }
        }
        return nullptr;
    }

    std::vector<std::shared_ptr<UltraCanvasModalDialog>> UltraCanvasDialogManager::GetActiveDialogs() {
        return activeDialogs;
    }

    int UltraCanvasDialogManager::GetActiveDialogCount() {
        return static_cast<int>(activeDialogs.size());
    }

    void UltraCanvasDialogManager::SetDefaultConfig(const DialogConfig& config) {
        defaultConfig = config;
    }

    void UltraCanvasDialogManager::SetDefaultInputConfig(const InputDialogConfig& config) {
        defaultInputConfig = config;
    }

    void UltraCanvasDialogManager::SetDefaultFileConfig(const FileDialogConfig& config) {
        defaultFileConfig = config;
    }

    DialogConfig UltraCanvasDialogManager::GetDefaultConfig() {
        return defaultConfig;
    }

    InputDialogConfig UltraCanvasDialogManager::GetDefaultInputConfig() {
        return defaultInputConfig;
    }

    FileDialogConfig UltraCanvasDialogManager::GetDefaultFileConfig() {
        return defaultFileConfig;
    }

    void UltraCanvasDialogManager::SetEnabled(bool enable) {
        enabled = enable;
        if (!enabled) {
            CloseAllDialogs();
        }
    }

    bool UltraCanvasDialogManager::IsEnabled() {
        return enabled;
    }

    void UltraCanvasDialogManager::SetUseNativeDialogs(bool useNative) {
        useNativeDialogs = useNative;
    }

    bool UltraCanvasDialogManager::GetUseNativeDialogs() {
        return useNativeDialogs;
    }

    void UltraCanvasDialogManager::Update(float deltaTime) {
        if (!enabled) return;

        // Clean up closed dialogs
        activeDialogs.erase(
                std::remove_if(activeDialogs.begin(), activeDialogs.end(),
                               [](const std::shared_ptr<UltraCanvasModalDialog>& dialog) {
                                   return !dialog || !dialog->IsVisible();
                               }),
                activeDialogs.end()
        );
    }

    std::string UltraCanvasDialogManager::DialogResultToString(DialogResult result) {
        switch (result) {
            case DialogResult::OK:       return "OK";
            case DialogResult::Cancel:   return "Cancel";
            case DialogResult::Yes:      return "Yes";
            case DialogResult::No:       return "No";
            case DialogResult::Apply:    return "Apply";
            case DialogResult::Close:    return "Close";
            case DialogResult::Help:     return "Help";
            case DialogResult::Retry:    return "Retry";
            case DialogResult::Ignore:   return "Ignore";
            case DialogResult::Abort:    return "Abort";
            case DialogResult::NoResult:
            default:                     return "NoResult";
        }
    }

    DialogResult UltraCanvasDialogManager::StringToDialogResult(const std::string& str) {
        if (str == "OK") return DialogResult::OK;
        if (str == "Cancel") return DialogResult::Cancel;
        if (str == "Yes") return DialogResult::Yes;
        if (str == "No") return DialogResult::No;
        if (str == "Apply") return DialogResult::Apply;
        if (str == "Close") return DialogResult::Close;
        if (str == "Help") return DialogResult::Help;
        if (str == "Retry") return DialogResult::Retry;
        if (str == "Ignore") return DialogResult::Ignore;
        if (str == "Abort") return DialogResult::Abort;
        return DialogResult::NoResult;
    }

    std::string UltraCanvasDialogManager::DialogButtonToString(DialogButton button) {
        switch (button) {
            case DialogButton::OK:         return Tr("OK");
            case DialogButton::Cancel:     return Tr("Cancel");
            case DialogButton::Yes:        return Tr("Yes");
            case DialogButton::No:         return Tr("No");
            case DialogButton::Apply:      return Tr("Apply");
            case DialogButton::Close:      return Tr("Close");
            case DialogButton::Help:       return Tr("Help");
            case DialogButton::Retry:      return Tr("Retry");
            case DialogButton::Ignore:     return Tr("Ignore");
            case DialogButton::Abort:      return Tr("Abort");
            case DialogButton::NoneButton:
            default:                       return "None";
        }
    }

    DialogButton UltraCanvasDialogManager::StringToDialogButton(const std::string& str) {
        if (str == "OK") return DialogButton::OK;
        if (str == "Cancel") return DialogButton::Cancel;
        if (str == "Yes") return DialogButton::Yes;
        if (str == "No") return DialogButton::No;
        if (str == "Apply") return DialogButton::Apply;
        if (str == "Close") return DialogButton::Close;
        if (str == "Help") return DialogButton::Help;
        if (str == "Retry") return DialogButton::Retry;
        if (str == "Ignore") return DialogButton::Ignore;
        if (str == "Abort") return DialogButton::Abort;
        return DialogButton::NoneButton;
    }

    void UltraCanvasDialogManager::RegisterDialog(std::shared_ptr<UltraCanvasModalDialog> dialog) {
        if (dialog) {
            activeDialogs.push_back(dialog);
        }
    }

    void UltraCanvasDialogManager::UnregisterDialog(std::shared_ptr<UltraCanvasModalDialog> dialog) {
        auto it = std::find(activeDialogs.begin(), activeDialogs.end(), dialog);
        if (it != activeDialogs.end()) {
            activeDialogs.erase(it);
        }
    }

    std::shared_ptr<UltraCanvasModalDialog> UltraCanvasDialogManager::CreateMessageDialog(
            const std::string& message, const std::string& title,
            DialogType type, DialogButtons buttons) {

        DialogConfig config = defaultConfig;
        config.message = message;
        config.title = title;
        config.dialogType = type;
        config.buttons = buttons;

        return CreateDialog(config);
    }

    std::shared_ptr<UltraCanvasInputDialog> UltraCanvasDialogManager::CreateInputDialog(
            const InputDialogConfig& config) {
        auto dialog = std::make_shared<UltraCanvasInputDialog>();
        dialog->CreateInputDialog(config);
        return dialog;
    }

    std::shared_ptr<UltraCanvasFileDialog> UltraCanvasDialogManager::CreateFileDialog(
            const FileDialogConfig& config) {
        auto dialog =  std::make_shared<UltraCanvasFileDialog>();
        dialog->CreateFileDialog(config);
        return dialog;
    }

    void FileDialogConfig::SetFiltersFromString(const std::string &filterString) {
        filters.clear();
        selectedFilterIndex = 0;

        if (filterString.empty()) return;

        std::vector<std::string> parts;
        std::stringstream ss(filterString);
        std::string part;
        while (std::getline(ss, part, '|')) {
            parts.push_back(part);
        }

        for (size_t i = 0; i + 1 < parts.size(); i += 2) {
            std::string desc = parts[i];
            std::string extPattern = parts[i + 1];

            std::vector<std::string> extensions;
            std::stringstream extSs(extPattern);
            std::string ext;
            while (std::getline(extSs, ext, ';')) {
                // Remove "*." prefix if present
                if (ext.substr(0, 2) == "*.") {
                    ext = ext.substr(2);
                }
                if (!ext.empty()) {
                    extensions.push_back(ext);
                }
            }

            if (!extensions.empty()) {
                filters.emplace_back(desc, extensions);
            }
        }
    }

    FileDialogConfig::FileDialogConfig() : DialogConfig() {
        buttons = DialogButtons::OKCancel;
        width = FileDialogSettings::kDefaultWidth;
        height = FileDialogSettings::kDefaultHeight;
        // A browser wants room: the frame can be dragged larger, and the
        // title bar has minimize and maximize buttons. Minimized, it is
        // restored from the taskbar (Windows) or the Dock (macOS); the
        // window it belongs to stays disabled until it closes.
        resizable = true;
        minimizable = true;
        maximizable = true;
        minWidth = FileDialogSettings::kMinWidth;
        minHeight = FileDialogSettings::kMinHeight;
        // No filters: the caller names the files it wants, and a file dialog
        // left without any lists everything (CreateFileDialog adds "All
        // Files"). A sample list here showed types the caller never asked for.
    }

    ModalDialogStyle ModalDialogStyle::FromTheme(const UltraCanvasTheme& theme, const ModalDialogStyle& base) {
        ModalDialogStyle s = base;
        s.headingTextColor = theme.roles.ink;
        s.messageTextColor = theme.roles.ink;
        s.detailsTextColor = theme.roles.inkMuted;
        s.footerColor = theme.roles.ground;
        s.footerLineColor = theme.roles.line;
        s.headingFontSize = static_cast<float>(theme.FontSize(ThemeTextRole::Heading));
        // the message at the body size, the details at the caption size;
        // the buttons' size stays the style's (0: the button's own)
        s.messageFontSize = static_cast<float>(theme.FontSize(ThemeTextRole::Body));
        s.detailsFontSize = static_cast<float>(theme.FontSize(ThemeTextRole::Caption));
        return s;
    }

    void UltraCanvasModalDialog::ApplyTheme(const UltraCanvasTheme& theme) {
        const Color panel = theme.roles.panel;
        dialogConfig.backgroundColor = panel;
        SetBackgroundColor(panel);
        for (auto& section : {contentSection, messageContainer}) if (section) section->SetBackgroundColor(panel);
        if (messageArea) messageArea->SetBackgroundColor(panel);
        ModalDialogStyle themed = ModalDialogStyle::FromTheme(theme, style);
        if (messageFontSizeByHand) themed.messageFontSize = style.messageFontSize;
        if (detailsFontSizeByHand) themed.detailsFontSize = style.detailsFontSize;
        SetStyle(themed);
        // The button band on the ground under a hairline, the default answer
        // Primary, the others Standard, a destructive one red
        UpdateFooterLook(&theme);
        RequestRedraw();
    }

    void UltraCanvasModalDialog::OnThemeChanged(const UltraCanvasTheme& theme) {
        UltraCanvasWindow::OnThemeChanged(theme);
        // The message area follows the theme too, and as a text field its
        // ground is the theme's well: re-themed after the dialog, it stood
        // out as a lighter box behind the message once the theme changed
        // with the dialog open. The message sits on the dialog's panel.
        if (GetFollowTheme() && messageArea) messageArea->SetBackgroundColor(dialogConfig.backgroundColor);
    }

    // A destructive answer beside the default one: the theme's ordinary
    // button - its surface, hover and font - outlined and lettered in the
    // theme's danger colour, filled with it while pressed. The danger colour
    // is a dark red in a light look and a light one in a dark look, so the
    // label reads on either surface.
    ButtonStyle UltraCanvasModalDialog::DestructiveOutlineStyle(const UltraCanvasTheme& theme,
                                                                const ButtonStyle& base) {
        ButtonStyle s = ButtonStyle::FromTheme(theme, base, ButtonVariant::Standard);
        const Color danger = theme.roles.danger;
        s.borderColor = danger;
        s.borderWidth = 1.5f;
        s.normalTextColor = danger;
        s.hoverTextColor = danger;
        s.pressedColor = danger;
        s.pressedTextColor = theme.dark ? theme.roles.ground : Colors::White;
        return s;
    }
} // namespace UltraCanvas
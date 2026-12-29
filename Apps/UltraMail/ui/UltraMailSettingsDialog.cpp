// Apps/UltraMail/ui/UltraMailSettingsDialog.cpp
// UltraMail settings window - the same window as UltraFiler's settings: the
// settings-page tree on the left, its sections (Mail, Reading, Privacy, Display,
// Handling, Warnings)
// closed when the window opens, so it opens on the start page that says what
// they hold.
// Pages: Mail > New mail (how often every account is checked for new mail),
// Mail > Connection (how long alerts about failed mail checks wait after the
// computer was switched on),
// Reading > Layout (the message beside the list or in its place, and
// the folder tree's width - fitted to its names or a fixed number of pixels),
// Reading > Messages (HTML mail formatted or as plain text, and the size of
// the message text), Reading > Waiting for reply (which unanswered mail
// counts: how old it may be, and whether only people written to), Reading >
// Attachments (under the message or at its right, reading and writing), Privacy > Images (when pictures on the web are loaded:
// always, only from trusted senders / websites / the address book, or never
// by themselves - plus the lists of trusted websites and senders) and
// Privacy > Sender icons (whether the known senders' icons are downloaded),
// Display > Links (a link's address in the status bar or in a tooltip) and
// Display > Notifications (a notification on screen when new mail arrives),
// Display > Treeview (the folder tree lists the current account or all),
// Display > Email warnings (which kinds of warning the strip above a
// message shows),
// Handling > Email send notification (a sent message reported in a popup
// window or in the status bar) and
// Warnings > Spam/scam warnings (which kinds of warning the content scan gives)
// and Warnings > Trusted & blocked (the sender menu's lists).
//
// Every page is built the same way (MakePage): a bold title, the one-line
// caption that says what the choice is about, the controls, and - set apart
// at the foot of the page in its own tinted block - the notes that explain
// the setting. A page's "Restore default ..." button sits at the left end of
// the bottom bar, opposite Close. Changes apply live and are saved at once.
// Version: 1.24.0 - every text goes through Tr
// Version: 1.23.0 - Spam/scam warnings: "Re:" or "Fw:" from a sender never written to
//                   (strangerReplies)
// Version: 1.23.0 - Display > Theme: System, Light or Dark for UltraMail alone (MakeAppLookPage)
// Version: 1.22.0 - Spam/scam warnings: fake designer goods (counterfeits), SEO offers
//                   from strangers (seoOffers); that page's switches and every page's
//                   "Restore default" button go through Tr
// Version: 1.21.0 - the window's colours are the look's and follow a change of it (UltraMailTheme.h
//                   Follow): a dark desktop gives a dark settings window, the light look
//                   keeps its colours; the gear button too
// Version: 1.20.0 - Display > Email warnings: which kinds of warning the strip above
//                   a message shows (phishing, scam, love scam, loan, crypto, other)
// Version: 1.19.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation)
// Version: 1.18.0 - Mail > Proxy: the proxy the mail servers are reached through,
//                  shared by every ULTRA OS application (MakeProxySettingsPage)
// Version: 1.17.0 - Handling > Email send notification: a popup window or the
//                   status bar
// Version: 1.16.0 - Privacy > Primary Password: set, change and remove it
// Version: 1.15.0 - Reading > Attachments: at the bottom or on the right side
// Version: 1.14.0 - the sections in the tree carry icons (media/icons/ultramail/
//                   section-*)
// Version: 1.13.0 - Spam/scam warnings: a switch of its own for loan and credit offers
// Version: 1.12.0 - Mail > Connection: how long alerts about failed mail checks
//                   wait after the computer was switched on (a dropdown, off
//                   to 10 minutes)
// Version: 1.11.0 - Privacy > Sender icons: both downloads are off by default,
//                   and "Restore default" turns them off
// Version: 1.10.0 - Display > Treeview: the current account or all accounts
// Version: 1.9.1 - the tree names the page "Trusted & blocked": the whole title
//                  did not fit the tree; a page taller than the window scrolls
// Version: 1.9.0 - Warnings > Trusted and blocked senders
// Version: 1.8.0 - Warnings > Spam/scam warnings: one switch per kind of warning
// Version: 1.7.0 - Display > Notifications: new mail on screen, or not
// Version: 1.6.0 - Privacy > Sender icons: the website icons of other senders
// Version: 1.5.0 - Mail > New mail: how often new mail is checked (a dropdown,
//                  20 seconds to 10 minutes)
// Version: 1.4.0 - Reading > Waiting for reply: which unanswered mail counts
//                  (its age, only people written to)
// Version: 1.3.0 - Display > Links: a link's address in the status bar or a tooltip
// Version: 1.2.0 - Reading > Layout: the folder tree's width (fit to the names,
//                  or fixed pixels)
// Version: 1.1.0 - MakeGearButton: the one gear, for the toolbar and the start page
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraMailSettingsDialog.h"
#include "UltraMailTheme.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasLocalisationEditor.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasChip.h"   // UltraCanvasTagInput
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasProxySettingsDialog.h"   // the shared Proxy page
#include "UltraCanvasAppLookChoice.h"         // the shared Theme page
#include "UltraCanvasRadio.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace UltraMail {

namespace {

    // ----- one type scale for the whole window (as UltraFiler's) -----
    constexpr float kTitleFontSize = 15.0f;   // page title (bold)
    constexpr float kTextFontSize  = 10.0f;   // captions, choices, buttons, fields
    constexpr float kNoteFontSize  = 9.0f;    // the notes under the controls
    constexpr float kTreeFontSize  = 9.0f;

    // ----- the colours: the light look's own, the theme's roles on a dark
    // one (Theme::Role functions, read again when the look changes) -----
    Color TextColor()      { return Theme::Dark() ? Theme::TextPrimary()   : Color(40, 40, 44, 255); }
    Color NoteTextColor()  { return Theme::Dark() ? Theme::TextSecondary() : Color(96, 96, 104, 255); }
    Color NoteBackground() { return Theme::Dark() ? Theme::Sidebar()       : Color(244, 245, 248, 255); }
    Color NoteAccent()     { return Theme::Dark() ? Theme::Roles().lineStrong : Color(160, 176, 200, 255); }
    Color WindowFace()     { return Theme::Dark() ? Theme::PageBackground() : Color(249, 249, 251, 255); }
    Color TreeFace()       { return Theme::Dark() ? Theme::Sidebar()       : Color(243, 243, 246, 255); }
    Color PageFace()       { return Theme::CardBackground(); }
    Color BarLine()        { return Theme::Dark() ? Theme::CardBorder()    : Color(225, 225, 230, 255); }
    Color ButtonFace()     { return Theme::CardBackground(); }
    Color ButtonHover()    { return Theme::Dark() ? Theme::RowHover()      : Color(233, 238, 244, 255); }
    Color ButtonBorder()   { return Theme::Dark() ? Theme::Roles().lineStrong : Color(0, 0, 0, 60); }
    Color GearInk()        { return Theme::Dark() ? Theme::TextPrimary()   : Color(55, 55, 60, 255); }

    // A plain button of this window: the face, its hover, the ink, a frame -
    // and the window's text size, which the theme's pass would set back to
    // the body size.
    void StyleQuietButton(const std::shared_ptr<UltraCanvasButton>& b, bool withText) {
        Theme::Follow(b, "colors", [withText](UltraCanvasButton& x) {
            x.SetColors(ButtonFace(), ButtonHover());
            if (withText) {
                x.SetTextColors(TextColor());
                x.SetFontSize(kTextFontSize);
            }
            x.SetBorder(1.0f, ButtonBorder());
        });
    }

    // Page geometry: the window is 700 wide, the tree takes 180, so a page has
    // 520; with its padding that leaves ~480 for content. Texts wrap at a
    // fixed width: content measuring needs a render context, which the window
    // does not have while it is first laid out.
    constexpr int kPagePadding   = 20;
    constexpr int kTextWidth     = 440;
    constexpr int kNoteWidth     = 430;
    constexpr int kControlHeight = 22;

    // Page ids double as tree node ids.
    constexpr const char* kPageMail        = "mail";
    constexpr const char* kPageNewMail     = "mail/new-mail";
    constexpr const char* kPageConnection  = "mail/connection";
    constexpr const char* kPageProxy       = "mail/proxy";
    constexpr const char* kPageReading     = "reading";
    constexpr const char* kPageLayout      = "reading/layout";
    constexpr const char* kPageMessages    = "reading/messages";
    constexpr const char* kPageWaiting     = "reading/waiting";
    constexpr const char* kPageAttachments = "reading/attachments";
    constexpr const char* kPagePrivacy     = "privacy";
    constexpr const char* kPageImages      = "privacy/images";
    constexpr const char* kPageSenderIcons = "privacy/sender-icons";
    constexpr const char* kPagePrimaryPassword = "privacy/primary-password";
    constexpr const char* kPageDisplay     = "display";
    constexpr const char* kPageTheme       = "display/theme";
    constexpr const char* kPageLinks       = "display/links";
    constexpr const char* kPageNotify      = "display/notifications";
    constexpr const char* kPageTreeview    = "display/treeview";
    constexpr const char* kPageEmailWarnings = "display/email-warnings";
    constexpr const char* kPageHandling    = "handling";
    constexpr const char* kPageSendNotify  = "handling/send-notification";
    constexpr const char* kPageWarnings    = "warnings";
    constexpr const char* kPageScamWarnings = "warnings/spam-scam";
    constexpr const char* kPageSenderLists  = "warnings/senders";
    constexpr const char* kPageStart       = "start";

    // The text sizes offered on Reading > Messages, in CSS px.
    struct TextSizeChoice { int px; std::string label; };
    std::vector<TextSizeChoice> TextSizes() {
        return { { 11, TrC("text size", "Small ({0} px)") }, { 12, TrC("text size", "Normal ({0} px)") },
                 { 14, TrC("text size", "Large ({0} px)") }, { 16, TrC("text size", "Extra large ({0} px)") } };
    }

    // The ages offered on Reading > Waiting for reply, in days (0 = any age).
    struct AgeChoice { int days; std::string label; };
    std::vector<AgeChoice> WaitingAges() {
        return { { 7, Tr("From the last 7 days") }, { 14, Tr("From the last 14 days") },
                 { 30, Tr("From the last 30 days") }, { 0, Tr("Of any age") } };
    }

    struct PageReset {
        std::string           label;
        int                   width = 170;
        std::function<void()> action;
    };

    struct DialogState {
        std::shared_ptr<UltraCanvasWindow>    window;
        bool                                  closed = false;
        // Set while controls are pushed from the preferences: the change
        // handlers that fires must not save and re-apply once more.
        bool                                  syncing = false;
        std::shared_ptr<UltraCanvasTreeView>  tree;
        std::shared_ptr<UltraCanvasContainer> pageArea;
        std::map<std::string, std::shared_ptr<UltraCanvasContainer>> pages;
        std::map<std::string, PageReset>      resets;
        std::shared_ptr<UltraCanvasButton>    restoreButton;
        std::string                           shownPage;

        // Mail > New mail
        std::shared_ptr<UltraCanvasDropdown> checkMailDropdown;

        // Mail > Connection
        std::shared_ptr<UltraCanvasDropdown> switchOnQuietDropdown;

        // Reading > Layout
        std::shared_ptr<UltraCanvasRadio> paneBesideRadio;
        std::shared_ptr<UltraCanvasRadio> paneInPlaceRadio;
        UltraCanvasRadioGroup             paneGroup;
        // Reading > Attachments
        std::shared_ptr<UltraCanvasRadio> attachBottomRadio;
        std::shared_ptr<UltraCanvasRadio> attachRightRadio;
        UltraCanvasRadioGroup             attachGroup;
        std::shared_ptr<UltraCanvasRadio>   treeFitRadio;
        std::shared_ptr<UltraCanvasRadio>   treeFixedRadio;
        UltraCanvasRadioGroup               treeWidthGroup;
        std::shared_ptr<UltraCanvasSpinner> treeWidthSpinner;

        // Reading > Messages
        std::shared_ptr<UltraCanvasRadio> htmlRadio;
        std::shared_ptr<UltraCanvasRadio> plainRadio;
        UltraCanvasRadioGroup             viewGroup;
        std::vector<std::pair<int, std::shared_ptr<UltraCanvasRadio>>> sizeRadios;
        UltraCanvasRadioGroup             sizeGroup;

        // Reading > Waiting for reply
        std::vector<std::pair<int, std::shared_ptr<UltraCanvasRadio>>> ageRadios;
        UltraCanvasRadioGroup                ageGroup;
        std::shared_ptr<UltraCanvasCheckbox> writtenToBox;

        // Privacy > Images
        std::shared_ptr<UltraCanvasRadio>    imagesAlwaysRadio;
        std::shared_ptr<UltraCanvasRadio>    imagesTrustedRadio;
        std::shared_ptr<UltraCanvasRadio>    imagesNeverRadio;
        UltraCanvasRadioGroup                imagesGroup;
        std::shared_ptr<UltraCanvasTagInput> domainsInput;
        std::shared_ptr<UltraCanvasTagInput> sendersInput;

        // Privacy > Sender icons
        std::shared_ptr<UltraCanvasCheckbox> senderIconsBox;
        std::shared_ptr<UltraCanvasCheckbox> siteIconsBox;

        // Privacy > Primary Password
        std::shared_ptr<UltraCanvasLabel>  primaryStateLabel;
        std::shared_ptr<UltraCanvasButton> primarySetButton;
        std::shared_ptr<UltraCanvasButton> primaryChangeButton;
        std::shared_ptr<UltraCanvasButton> primaryRemoveButton;

        // Display > Links
        std::shared_ptr<UltraCanvasRadio> linksStatusRadio;
        std::shared_ptr<UltraCanvasRadio> linksTooltipRadio;
        UltraCanvasRadioGroup             linksGroup;

        // Display > Notifications
        std::shared_ptr<UltraCanvasCheckbox> notifyBox;

        // Display > Treeview
        std::shared_ptr<UltraCanvasRadio> treeCurrentRadio;
        std::shared_ptr<UltraCanvasRadio> treeAllRadio;
        UltraCanvasRadioGroup             treeContentGroup;

        // Display > Email warnings: one box per kind of warning strip
        std::vector<std::pair<bool WarningStripOptions::*,
                              std::shared_ptr<UltraCanvasCheckbox>>> stripBoxes;

        // Handling > Email send notification
        std::shared_ptr<UltraCanvasRadio> sendPopupRadio;
        std::shared_ptr<UltraCanvasRadio> sendStatusRadio;
        UltraCanvasRadioGroup             sendNotifyGroup;

        // Warnings > Spam/scam warnings: one box per kind, with the option it sets
        std::vector<std::pair<bool ThreatScanOptions::*,
                              std::shared_ptr<UltraCanvasCheckbox>>> warningBoxes;

        // Warnings > Trusted & blocked
        std::shared_ptr<UltraCanvasTagInput> trustedSendersInput;
        std::shared_ptr<UltraCanvasTagInput> blockedSendersInput;

        Preferences*          prefs = nullptr;
        std::function<void()> onChanged;
    };

    std::shared_ptr<DialogState> g_dialog;
    SettingsDialog::SecurityHooks g_security;

    void ApplyAndSave(DialogState* d) {
        if (d->syncing) return;
        if (d->onChanged) d->onChanged();
    }

    // ===== TEXT =====

    std::shared_ptr<UltraCanvasLabel> MakeLabel(const std::string& id,
                                                const std::string& text,
                                                float fontSize = kTextFontSize,
                                                Theme::Role color = TextColor) {
        auto l = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 20);
        l->SetText(text);
        l->SetFontSize(fontSize);
        Theme::SetInk(l, color);
        l->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        l->size.width  = CSSLayout::Dimension::Auto();
        l->size.height = CSSLayout::Dimension::Auto();
        return l;
    }

    std::shared_ptr<UltraCanvasLabel> MakeText(const std::string& id,
                                               const std::string& text,
                                               int width = kTextWidth,
                                               float fontSize = kTextFontSize,
                                               Theme::Role color = TextColor) {
        auto l = MakeLabel(id, text, fontSize, color);
        l->SetWrap(TextWrap::WrapWord);
        l->size.width = CSSLayout::Dimension::Px(width);
        return l;
    }

    // ===== PAGE SKELETON =====
    // Title, caption, the controls, and the notes block at the foot - the
    // same order and spacing on every page.
    struct PageParts {
        std::shared_ptr<UltraCanvasContainer> page;
        std::shared_ptr<UltraCanvasContainer> body;
        std::shared_ptr<UltraCanvasContainer> notes;
    };

    PageParts MakePage(const std::string& id, const std::string& title,
                       const std::string& caption) {
        PageParts parts;
        parts.page = std::make_shared<UltraCanvasContainer>(id);
        parts.page->layout.SetFlexColumn().SetFlexGap(0)
                          .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        parts.page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);
        // A page taller than the window scrolls: the lists of trusted
        // websites and senders grow a row at a time, and without this the
        // notes were pushed off the foot of the page with no way to reach
        // them. Containers scroll only when asked; a page that fits shows no
        // scrollbar. Vertically only - the vertical bar narrows the viewport,
        // which would otherwise make a horizontal overflow of its own width.
        {
            ContainerStyle cs;
            cs.autoShowScrollbars = true;
            cs.autoShowHorizontalScrollbar = false;
            parts.page->SetContainerStyle(cs);
        }
        auto titleLabel = MakeLabel(id + "-title", title, kTitleFontSize);
        titleLabel->SetFontWeight(FontWeight::Bold);
        parts.page->AddChild(titleLabel);

        auto captionLabel = MakeText(id + "-caption", caption);
        captionLabel->SetMargin(6, 0, 0, 0);
        parts.page->AddChild(captionLabel);

        parts.body = std::make_shared<UltraCanvasContainer>(id + "-body");
        parts.body->layout.SetFlexColumn().SetFlexGap(8)
                          .SetFlexAlignItems(CSSLayout::AlignItems::Start);
        parts.body->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        parts.body->SetMargin(14, 0, 0, 0);
        parts.page->AddChild(parts.body);

        // The spacer pushes the notes to the foot of the page, away from the
        // controls, and gives way when the window is made small.
        auto spacer = std::make_shared<UltraCanvasContainer>(id + "-spacer");
        spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        spacer->size.height = CSSLayout::Dimension::Px(24);
        parts.page->AddChild(spacer);

        parts.notes = std::make_shared<UltraCanvasContainer>(id + "-notes");
        parts.notes->layout.SetFlexColumn().SetFlexGap(6)
                           .SetFlexAlignItems(CSSLayout::AlignItems::Start);
        parts.notes->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                               .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        Theme::SetFill(parts.notes, NoteBackground);
        Theme::Follow(parts.notes, "frame", [](UltraCanvasContainer& n) { n.SetBorderLeft(3, NoteAccent()); });
        parts.notes->SetPadding(10, 12, 10, 12);
        parts.page->AddChild(parts.notes);
        return parts;
    }

    void AddNote(PageParts& parts, const std::string& id, const std::string& text) {
        parts.notes->AddChild(MakeText(id, text, kNoteWidth, kNoteFontSize, NoteTextColor));
    }

    // A caption inside the body, introducing a further group of controls.
    void AddBodyCaption(PageParts& parts, const std::string& id, const std::string& text) {
        auto l = MakeText(id, text);
        l->SetMargin(10, 0, 0, 0);
        parts.body->AddChild(l);
    }

    // ===== CONTROLS =====

    std::shared_ptr<UltraCanvasButton> MakeButton(const std::string& id,
                                                  const std::string& label, int width,
                                                  std::function<void()> onClick) {
        auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, width, 28, label);
        b->SetFontSize(kTextFontSize);
        b->SetCornerRadius(4.0f);
        StyleQuietButton(b, /*withText=*/true);
        if (onClick) b->SetOnClick(std::move(onClick));
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return b;
    }

    std::shared_ptr<UltraCanvasRadio> MakeChoice(const std::string& id,
                                                 const std::string& text, bool checked,
                                                 int width = kTextWidth) {
        auto radio = UltraCanvasRadio::Create(id, -1, -1, text, checked);
        Theme::Follow(radio, "style", [](UltraCanvasRadio& r) {
            RadioVisualStyle style = RadioVisualStyle::FromTheme(UltraCanvasTheme::Current(), r.GetVisualStyle());
            style.base.fontSize       = kTextFontSize;
            style.base.textColor      = TextColor();
            style.base.textHoverColor = TextColor();
            r.SetVisualStyle(style);
        });
        radio->size.width  = CSSLayout::Dimension::Px(width);
        radio->size.height = CSSLayout::Dimension::Px(kControlHeight);
        radio->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return radio;
    }

    std::shared_ptr<UltraCanvasCheckbox> MakeCheckbox(const std::string& id,
                                                      const std::string& text, bool checked,
                                                      std::function<void(bool)> onChange) {
        auto box = std::make_shared<UltraCanvasCheckbox>(id, 0, 0,
                static_cast<float>(kTextWidth), static_cast<float>(kControlHeight), text);
        box->SetFontSize(kTextFontSize);
        Theme::Follow(box, "style", [](UltraCanvasCheckbox& c) {
            CheckboxVisualStyle style = CheckboxVisualStyle::FromTheme(UltraCanvasTheme::Current(), c.GetVisualStyle());
            style.base.fontSize       = kTextFontSize;
            style.base.textColor      = TextColor();
            style.base.textHoverColor = TextColor();
            c.SetVisualStyle(style);
        });
        box->SetChecked(checked);
        box->size.width  = CSSLayout::Dimension::Px(kTextWidth);
        box->size.height = CSSLayout::Dimension::Px(kControlHeight);
        box->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        box->onStateChanged = [onChange](CheckedState, CheckedState now) {
            if (onChange) onChange(now == CheckedState::Checked);
        };
        return box;
    }

    std::shared_ptr<UltraCanvasTagInput> MakeTagField(const std::string& id,
                                                      const std::string& placeholder) {
        auto input = CreateTagInput(id, -1, -1, static_cast<float>(kTextWidth));
        input->SetPlaceholder(placeholder);
        input->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        input->size.width = CSSLayout::Dimension::Px(kTextWidth);
        return input;
    }

    // ===== PUSHING THE PREFERENCES ONTO THE CONTROLS =====

    std::vector<std::string> DomainTags(const Preferences& p) {
        return { p.trustedImageDomains.begin(), p.trustedImageDomains.end() };
    }
    std::vector<std::string> SenderTags(const Preferences& p) {
        return { p.remoteImageSenders.begin(), p.remoteImageSenders.end() };
    }
    std::vector<std::string> ListTags(const std::set<std::string>& list) {
        return { list.begin(), list.end() };
    }

    void SyncControls(DialogState* d) {
        if (!d || !d->prefs) return;
        const Preferences& p = *d->prefs;
        d->syncing = true;
        if (d->checkMailDropdown) {
            const auto& choices = Preferences::CheckMailChoices();
            for (std::size_t i = 0; i < choices.size(); ++i)
                if (choices[i] == p.checkMailEverySec)
                    d->checkMailDropdown->SetSelectedIndex(static_cast<int>(i),
                                                           /*runNotifications=*/false);
        }
        if (d->switchOnQuietDropdown) {
            const auto& choices = Preferences::SwitchOnQuietChoices();
            for (std::size_t i = 0; i < choices.size(); ++i)
                if (choices[i] == p.switchOnQuietSec)
                    d->switchOnQuietDropdown->SetSelectedIndex(static_cast<int>(i),
                                                               /*runNotifications=*/false);
        }
        if (d->paneBesideRadio)
            d->paneGroup.SelectButton(p.showReadingPane ? d->paneBesideRadio : d->paneInPlaceRadio);
        if (d->attachBottomRadio)
            d->attachGroup.SelectButton(p.AttachmentsRight() ? d->attachRightRadio
                                                             : d->attachBottomRadio);
        if (d->treeFitRadio)
            d->treeWidthGroup.SelectButton(p.folderTreeWidthMode == FolderTreeWidthMode::FitToText
                                           ? d->treeFitRadio : d->treeFixedRadio);
        if (d->treeWidthSpinner) d->treeWidthSpinner->SetValue(p.folderTreeWidth);
        if (d->htmlRadio)
            d->viewGroup.SelectButton(p.showHtml ? d->htmlRadio : d->plainRadio);
        for (const auto& [px, radio] : d->sizeRadios)
            if (px == p.messageTextSize) d->sizeGroup.SelectButton(radio);
        for (const auto& [days, radio] : d->ageRadios)
            if (days == p.needsAnswerMaxAgeDays) d->ageGroup.SelectButton(radio);
        if (d->writtenToBox) d->writtenToBox->SetChecked(p.needsAnswerOnlyWrittenTo);
        if (d->imagesAlwaysRadio) {
            d->imagesGroup.SelectButton(
                p.remoteImages == RemoteImagePolicy::LoadAlways ? d->imagesAlwaysRadio
                : p.remoteImages == RemoteImagePolicy::LoadNever ? d->imagesNeverRadio
                                                             : d->imagesTrustedRadio);
        }
        if (d->domainsInput) d->domainsInput->SetTags(DomainTags(p));
        if (d->sendersInput) d->sendersInput->SetTags(SenderTags(p));
        if (d->senderIconsBox) d->senderIconsBox->SetChecked(p.fetchSenderIcons);
        if (d->siteIconsBox)   d->siteIconsBox->SetChecked(p.fetchSiteIcons);
        if (d->linksStatusRadio)
            d->linksGroup.SelectButton(p.linkDisplay == LinkDisplay::Tooltip
                                       ? d->linksTooltipRadio : d->linksStatusRadio);
        if (d->notifyBox) d->notifyBox->SetChecked(p.notifyNewMail);
        if (d->treeAllRadio)
            d->treeContentGroup.SelectButton(
                p.folderTreeContent == FolderTreeContent::CurrentAccount ? d->treeCurrentRadio
                                                                         : d->treeAllRadio);
        if (d->sendPopupRadio)
            d->sendNotifyGroup.SelectButton(p.sendNotification == SendNotification::StatusBar
                                            ? d->sendStatusRadio : d->sendPopupRadio);
        for (const auto& [option, box] : d->warningBoxes)
            if (box) box->SetChecked(p.scamWarnings.*option);
        for (const auto& [option, box] : d->stripBoxes)
            if (box) box->SetChecked(p.warningStrip.*option);
        if (d->trustedSendersInput)
            d->trustedSendersInput->SetTags(ListTags(p.senderLists.trusted));
        if (d->blockedSendersInput)
            d->blockedSendersInput->SetTags(ListTags(p.senderLists.blocked));
        d->syncing = false;
        if (d->window) d->window->RequestRedraw();
    }

    // ===== MAIL > NEW MAIL =====
    std::shared_ptr<UltraCanvasContainer> BuildNewMailPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-new-mail", Tr("New mail"),
                Tr("How often every account is checked for new mail:"));

        auto dropdown = CreateDropdown("um-set-check-mail", 0, 0, 160, kControlHeight + 4);
        const auto& choices = Preferences::CheckMailChoices();
        for (int seconds : choices)
            dropdown->AddItem(Preferences::CheckMailEveryLabel(seconds),
                              std::to_string(seconds));
        {
            DropdownStyle style = dropdown->GetStyle();
            style.fontSize = kTextFontSize;
            // All ten choices at once: the shortest and the longest are the
            // ones a scrolled list would hide.
            style.maxVisibleItems = static_cast<int>(choices.size());
            dropdown->SetStyle(style);
        }
        for (std::size_t i = 0; i < choices.size(); ++i)
            if (choices[i] == d->prefs->checkMailEverySec)
                dropdown->SetSelectedIndex(static_cast<int>(i), /*runNotifications=*/false);
        dropdown->onSelectionChanged = [d](int index, const DropdownItem&) {
            const auto& offered = Preferences::CheckMailChoices();
            if (!d->prefs || index < 0 || index >= static_cast<int>(offered.size())) return;
            d->prefs->checkMailEverySec = offered[static_cast<std::size_t>(index)];
            ApplyAndSave(d);
        };
        dropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        d->checkMailDropdown = dropdown;
        parts.body->AddChild(dropdown);

        d->resets[kPageNewMail] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->checkMailEverySec = Preferences::kDefaultCheckMailSec;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-new-mail-note1",
                Tr("Every account is checked in the background at this interval, and "
                "right after UltraMail starts and the computer wakes up. Update in "
                "the toolbar checks the account on screen straight away, whatever "
                "is set here."));
        AddNote(parts, "um-set-new-mail-note2",
                Tr("A check that is still running when the next one is due is left "
                "to finish - an account is never checked twice at once."));
        AddNote(parts, "um-set-new-mail-note3",
                Tr("A short interval signs in to the server more often. Some "
                "providers limit how often that may happen; if an account starts "
                "to report sign-in errors, choose a longer interval."));
        return parts.page;
    }

    // ===== MAIL > CONNECTION =====
    std::shared_ptr<UltraCanvasContainer> BuildConnectionPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-connection", Tr("Connection"),
                Tr("After the computer was switched on, alerts about mail checks that "
                "fail wait:"));

        auto dropdown = CreateDropdown("um-set-switch-on-quiet", 0, 0, 160, kControlHeight + 4);
        const auto& choices = Preferences::SwitchOnQuietChoices();
        for (int seconds : choices)
            dropdown->AddItem(seconds <= 0 ? Tr("Not at all")
                                           : Preferences::SwitchOnQuietLabel(seconds),
                              std::to_string(seconds));
        {
            DropdownStyle style = dropdown->GetStyle();
            style.fontSize = kTextFontSize;
            style.maxVisibleItems = static_cast<int>(choices.size());
            dropdown->SetStyle(style);
        }
        for (std::size_t i = 0; i < choices.size(); ++i)
            if (choices[i] == d->prefs->switchOnQuietSec)
                dropdown->SetSelectedIndex(static_cast<int>(i), /*runNotifications=*/false);
        dropdown->onSelectionChanged = [d](int index, const DropdownItem&) {
            const auto& offered = Preferences::SwitchOnQuietChoices();
            if (!d->prefs || index < 0 || index >= static_cast<int>(offered.size())) return;
            d->prefs->switchOnQuietSec = offered[static_cast<std::size_t>(index)];
            ApplyAndSave(d);
        };
        dropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        d->switchOnQuietDropdown = dropdown;
        parts.body->AddChild(dropdown);

        d->resets[kPageConnection] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->switchOnQuietSec = Preferences::kDefaultSwitchOnQuietSec;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-connection-note1",
                Tr("UltraMail remembers when it last reached a mail server. When it "
                "starts, or the computer wakes up, and that was more than ten minutes "
                "ago, the computer was most likely switched off - and right after it "
                "is switched on, the network is often not up yet."));
        AddNote(parts, "um-set-connection-note2",
                Tr("For the time chosen here, a mail check that fails in the background "
                "says so on the status line and in the connection indicator only, not "
                "in an alert. When the time is up, UltraMail checks those accounts "
                "again and reports what still fails."));
        AddNote(parts, "um-set-connection-note3",
                Tr("Update in the toolbar always reports at once. A server that cannot "
                "be reached at all is tried again every minute and reported after ten "
                "minutes, whatever is set here."));
        return parts.page;
    }

    // ===== READING > LAYOUT =====
    std::shared_ptr<UltraCanvasContainer> BuildLayoutPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-layout", Tr("Layout"),
                Tr("Where a message opens when it is clicked in the list:"));

        const bool beside = d->prefs->showReadingPane;
        d->paneBesideRadio = MakeChoice("um-set-pane-beside",
                Tr("Beside the list, in the preview pane"), beside);
        d->paneInPlaceRadio = MakeChoice("um-set-pane-inplace",
                Tr("In place of the list, with \"Back to list\" to return"), !beside);
        d->paneGroup.AddRadioButton(d->paneBesideRadio);
        d->paneGroup.AddRadioButton(d->paneInPlaceRadio);
        d->paneGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            d->prefs->showReadingPane = (selected == d->paneBesideRadio);
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->paneBesideRadio);
        parts.body->AddChild(d->paneInPlaceRadio);

        // ----- folder tree width: fitted, or [ 200 px ] -----
        AddBodyCaption(parts, "um-set-tree-width-caption", Tr("Width of the folder list:"));
        const bool fit = d->prefs->folderTreeWidthMode == FolderTreeWidthMode::FitToText;
        d->treeFitRadio = MakeChoice("um-set-tree-fit",
                Tr("Auto - 10 px wider than the longest folder or account name"), fit);
        d->treeFixedRadio = MakeChoice("um-set-tree-fixed", Tr("Fixed width:"), !fit, 110);
        d->treeWidthGroup.AddRadioButton(d->treeFitRadio);
        d->treeWidthGroup.AddRadioButton(d->treeFixedRadio);
        d->treeWidthGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            d->prefs->folderTreeWidthMode = selected == d->treeFitRadio
                    ? FolderTreeWidthMode::FitToText : FolderTreeWidthMode::FixedWidth;
            ApplyAndSave(d);
        };

        d->treeWidthSpinner = CreateIntSpinner("um-set-tree-width", 0, 0, 90,
                static_cast<float>(kControlHeight), Preferences::kFolderTreeMinWidth,
                Preferences::kFolderTreeMaxWidth, d->prefs->folderTreeWidth, 10);
        d->treeWidthSpinner->SetSuffix(" px");
        d->treeWidthSpinner->GetStyle().fontStyle.fontSize = kTextFontSize;
        d->treeWidthSpinner->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        // Setting a width is choosing a fixed one.
        d->treeWidthSpinner->onValueChanged = [d](double value) {
            if (d->syncing || !d->prefs) return;
            d->prefs->folderTreeWidth = static_cast<int>(std::lround(value));
            if (d->prefs->folderTreeWidthMode != FolderTreeWidthMode::FixedWidth) {
                d->prefs->folderTreeWidthMode = FolderTreeWidthMode::FixedWidth;
                d->syncing = true;
                d->treeWidthGroup.SelectButton(d->treeFixedRadio);
                d->syncing = false;
            }
            ApplyAndSave(d);
        };

        auto fixedRow = std::make_shared<UltraCanvasContainer>("um-set-tree-fixed-row");
        fixedRow->layout.SetFlexRow().SetFlexGap(6)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        fixedRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        fixedRow->AddChild(d->treeFixedRadio);
        fixedRow->AddChild(d->treeWidthSpinner);
        parts.body->AddChild(d->treeFitRadio);
        parts.body->AddChild(fixedRow);

        d->resets[kPageLayout] = PageReset{ Tr("Restore default layout"), 170, [d]() {
            if (!d->prefs) return;
            d->prefs->showReadingPane = true;
            d->prefs->folderTreeWidthMode = FolderTreeWidthMode::FitToText;
            d->prefs->folderTreeWidth = Preferences::kFolderTreeDefaultWidth;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-layout-note1",
                Tr("Beside the list, the list stays in view while you read, and the "
                "arrow keys move from message to message."));
        AddNote(parts, "um-set-layout-note2",
                Tr("In place of the list, a message gets the whole width of the "
                "window - better on a small screen - and the list comes back with "
                "\"Back to list\"."));
        AddNote(parts, "um-set-layout-note3",
                Tr("Auto fits the folder list to the account and folder names it "
                "shows, and fits it again as folders arrive. Dragging the divider "
                "still resizes the list for the moment."));
        return parts.page;
    }

    // ===== READING > ATTACHMENTS =====
    std::shared_ptr<UltraCanvasContainer> BuildAttachmentsPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-attachments", Tr("Attachments"),
                Tr("Where the attachments of a message are shown:"));

        const bool right = d->prefs->AttachmentsRight();
        d->attachBottomRadio = MakeChoice("um-set-attach-bottom",
                Tr("At the bottom, in a row under the message"), !right);
        d->attachRightRadio = MakeChoice("um-set-attach-right",
                Tr("On the right side, in a column beside the message"), right);
        d->attachGroup.AddRadioButton(d->attachBottomRadio);
        d->attachGroup.AddRadioButton(d->attachRightRadio);
        d->attachGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            d->prefs->attachmentPlacement = selected == d->attachRightRadio
                    ? AttachmentPlacement::Right : AttachmentPlacement::Bottom;
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->attachBottomRadio);
        parts.body->AddChild(d->attachRightRadio);

        d->resets[kPageAttachments] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->attachmentPlacement = AttachmentPlacement::Bottom;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-attach-note1",
                Tr("This is for reading a message and for writing one: the compose "
                "window puts the files you attach in the same place."));
        AddNote(parts, "um-set-attach-note2",
                Tr("On the right side, the message keeps its whole height, and a "
                "message with many attachments lists them all one under the "
                "other; at the bottom, the message keeps its whole width."));
        return parts.page;
    }

    // ===== READING > MESSAGES =====
    std::shared_ptr<UltraCanvasContainer> BuildMessagesPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-messages", Tr("Messages"),
                Tr("How the text of a message is shown:"));

        const bool html = d->prefs->showHtml;
        d->htmlRadio = MakeChoice("um-set-view-html",
                Tr("Formatted, as the sender designed it (HTML)"), html);
        d->plainRadio = MakeChoice("um-set-view-plain",
                Tr("As plain text - no layout, no pictures"), !html);
        d->viewGroup.AddRadioButton(d->htmlRadio);
        d->viewGroup.AddRadioButton(d->plainRadio);
        d->viewGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            d->prefs->showHtml = (selected == d->htmlRadio);
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->htmlRadio);
        parts.body->AddChild(d->plainRadio);

        AddBodyCaption(parts, "um-set-size-caption", Tr("Text size:"));
        for (const auto& choice : TextSizes()) {
            auto radio = MakeChoice("um-set-size-" + std::to_string(choice.px),
                    LocalisationDetail::Substitute(choice.label, { std::to_string(choice.px) }),
                    d->prefs->messageTextSize == choice.px);
            d->sizeRadios.emplace_back(choice.px, radio);
            d->sizeGroup.AddRadioButton(radio);
            parts.body->AddChild(radio);
        }
        d->sizeGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            for (const auto& [px, radio] : d->sizeRadios)
                if (radio == selected) d->prefs->messageTextSize = px;
            ApplyAndSave(d);
        };

        d->resets[kPageMessages] = PageReset{ Tr("Restore default view"), 170, [d]() {
            if (!d->prefs) return;
            d->prefs->showHtml = true;
            d->prefs->messageTextSize = 12;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-messages-note1",
                Tr("Plain text shows the words of an HTML message without its "
                "layout. Nothing it links to is downloaded, so it is also the "
                "most private way to read mail."));
        AddNote(parts, "um-set-messages-note2",
                Tr("The text size is where a message's text starts from: text, "
                "headings and small print that the message does not size itself "
                "follow it. Sizes a message sets in pixels stay as they are."));
        return parts.page;
    }

    // ===== READING > WAITING FOR REPLY =====
    std::shared_ptr<UltraCanvasContainer> BuildWaitingPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-waiting", Tr("Waiting for reply"),
                Tr("Which unanswered mail sent to you counts as waiting for your reply:"));

        for (const auto& choice : WaitingAges()) {
            auto radio = MakeChoice("um-set-age-" + std::to_string(choice.days), choice.label,
                                    d->prefs->needsAnswerMaxAgeDays == choice.days);
            d->ageRadios.emplace_back(choice.days, radio);
            d->ageGroup.AddRadioButton(radio);
            parts.body->AddChild(radio);
        }
        d->ageGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            for (const auto& [days, radio] : d->ageRadios)
                if (radio == selected) d->prefs->needsAnswerMaxAgeDays = days;
            ApplyAndSave(d);
        };

        AddBodyCaption(parts, "um-set-waiting-who-caption", Tr("From whom:"));
        d->writtenToBox = MakeCheckbox("um-set-waiting-written-to",
                Tr("Only from people I have written to"), d->prefs->needsAnswerOnlyWrittenTo,
                [d](bool on) {
            if (!d->prefs) return;
            d->prefs->needsAnswerOnlyWrittenTo = on;
            ApplyAndSave(d);
        });
        parts.body->AddChild(d->writtenToBox);

        d->resets[kPageWaiting] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->needsAnswerMaxAgeDays = 14;
            d->prefs->needsAnswerOnlyWrittenTo = true;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-waiting-note1",
                Tr("Only mail in the inbox that was sent to you by name, is not a "
                "newsletter or an automatic message, and has not been answered "
                "can wait for a reply. These choices narrow that down: the count "
                "on the account and the \xE2\x86\xA9 in the list follow them."));
        AddNote(parts, "um-set-waiting-note2",
                Tr("\"People I have written to\" are the addresses in your Sent "
                "mail. Until the Sent folder has been fetched, this choice "
                "leaves every sender in."));
        AddNote(parts, "um-set-waiting-note3",
                Tr("A message you mark \"Needs an answer\" yourself always counts, "
                "whatever its age or sender."));
        return parts.page;
    }

    // ===== PRIVACY > IMAGES =====
    std::shared_ptr<UltraCanvasContainer> BuildImagesPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-images", Tr("Images"),
                Tr("When the pictures a message links to on the web are downloaded:"));

        const RemoteImagePolicy policy = d->prefs->remoteImages;
        d->imagesAlwaysRadio = MakeChoice("um-set-img-always", Tr("Load always"),
                policy == RemoteImagePolicy::LoadAlways);
        d->imagesTrustedRadio = MakeChoice("um-set-img-trusted",
                Tr("Load only from trusted websites, trusted senders and my contacts"),
                policy == RemoteImagePolicy::LoadTrusted);
        d->imagesNeverRadio = MakeChoice("um-set-img-never",
                Tr("Never load them by themselves - ask each time"),
                policy == RemoteImagePolicy::LoadNever);
        d->imagesGroup.AddRadioButton(d->imagesAlwaysRadio);
        d->imagesGroup.AddRadioButton(d->imagesTrustedRadio);
        d->imagesGroup.AddRadioButton(d->imagesNeverRadio);
        d->imagesGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            d->prefs->remoteImages =
                selected == d->imagesAlwaysRadio ? RemoteImagePolicy::LoadAlways
                : selected == d->imagesNeverRadio ? RemoteImagePolicy::LoadNever
                                                  : RemoteImagePolicy::LoadTrusted;
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->imagesAlwaysRadio);
        parts.body->AddChild(d->imagesTrustedRadio);
        parts.body->AddChild(d->imagesNeverRadio);

        // ----- trusted websites -----
        AddBodyCaption(parts, "um-set-img-domains-caption",
                Tr("Trusted websites - type a domain and press Enter:"));
        d->domainsInput = MakeTagField("um-set-img-domains", TrF("e.g. {0}", "example.com"));
        d->domainsInput->SetTags(DomainTags(*d->prefs));
        d->domainsInput->onTagsChanged = [d](const std::vector<std::string>& tags) {
            if (d->syncing || !d->prefs) return;
            // Kept as bare domains: "https://www.Example.com/x" is example.com,
            // and something that is no domain at all is dropped.
            std::set<std::string> domains;
            for (const auto& tag : tags) {
                std::string domain = Preferences::NormalizeDomain(tag);
                if (!domain.empty()) domains.insert(domain);
            }
            d->prefs->trustedImageDomains = domains;
            if (std::vector<std::string>(domains.begin(), domains.end()) != tags) {
                d->syncing = true;
                d->domainsInput->SetTags(DomainTags(*d->prefs));
                d->syncing = false;
            }
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->domainsInput);

        // ----- trusted senders -----
        AddBodyCaption(parts, "um-set-img-senders-caption",
                Tr("Trusted senders - type an address and press Enter:"));
        d->sendersInput = MakeTagField("um-set-img-senders", TrF("e.g. {0}", "news@example.com"));
        d->sendersInput->SetTags(SenderTags(*d->prefs));
        d->sendersInput->onTagsChanged = [d](const std::vector<std::string>& tags) {
            if (d->syncing || !d->prefs) return;
            std::set<std::string> senders;
            for (std::string tag : tags) {
                std::string addr;
                for (char c : tag)
                    if (!std::isspace(static_cast<unsigned char>(c)))
                        addr += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (addr.size() >= 3 && addr.find('@') != std::string::npos) senders.insert(addr);
            }
            d->prefs->remoteImageSenders = senders;
            if (std::vector<std::string>(senders.begin(), senders.end()) != tags) {
                d->syncing = true;
                d->sendersInput->SetTags(SenderTags(*d->prefs));
                d->syncing = false;
            }
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->sendersInput);

        d->resets[kPageImages] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            // The choice only - the websites and senders listed are the
            // reader's own, to remove one by one.
            d->prefs->remoteImages = RemoteImagePolicy::LoadTrusted;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-img-note1",
                Tr("Loading a picture from the web tells its sender that, and when, "
                "you opened the message. Pictures inside the message itself are "
                "always shown."));
        AddNote(parts, "um-set-img-note2",
                Tr("Trusted: mail from a trusted sender, a trusted website's domain "
                "(example.com covers news.example.com too) or a contact shows its "
                "pictures; other mail loads only those hosted on a trusted website. "
                "\"Always from <sender>\" above a message adds the sender here."));
        AddNote(parts, "um-set-img-note3",
                Tr("Junk and suspicious mail never load pictures by themselves; "
                "\"Show images\" above it still can, for that one message."));
        return parts.page;
    }

    // ===== PRIVACY > SENDER ICONS =====
    std::shared_ptr<UltraCanvasContainer> BuildSenderIconsPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-senders", Tr("Sender icons"),
                Tr("The badge beside a message shows who sent it:"));

        d->senderIconsBox = MakeCheckbox("um-set-sender-icons",
                Tr("Download the icons of known senders"), d->prefs->fetchSenderIcons,
                [d](bool on) {
            if (!d->prefs) return;
            d->prefs->fetchSenderIcons = on;
            ApplyAndSave(d);
        });
        parts.body->AddChild(d->senderIconsBox);

        d->siteIconsBox = MakeCheckbox("um-set-site-icons",
                Tr("Show other senders' website icons"), d->prefs->fetchSiteIcons,
                [d](bool on) {
            if (!d->prefs) return;
            d->prefs->fetchSiteIcons = on;
            ApplyAndSave(d);
        });
        parts.body->AddChild(d->siteIconsBox);

        d->resets[kPageSenderIcons] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->fetchSenderIcons = false;
            d->prefs->fetchSiteIcons   = false;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-senders-note1",
                Tr("Known senders: the services on UltraMail's own list (banks, "
                "shops, social networks, ...) are asked for their icon once each, "
                "from the address on that list."));
        AddNote(parts, "um-set-senders-note2",
                Tr("Website icons: for any other sender whose mail passed the scam "
                "check, the home page of the domain it writes from is read for "
                "its icon - once, and again after a week if there was none. "
                "That tells the sender's web server that someone looked, though "
                "not which message; never asked for spam, scams, the junk folder "
                "or a mailbox provider such as gmail.com."));
        AddNote(parts, "um-set-senders-note3",
                Tr("Icons are fetched in the background, only for the senders shown "
                "in the list, so they never slow down getting mail. Switched "
                "off, the badge shows the sender's initial instead; icons "
                "already fetched stay. Downloading off turns both off."));
        return parts.page;
    }

    // ===== PRIVACY > PRIMARY PASSWORD =====
    void SyncPrimaryPassword(DialogState* d) {
        if (!d->primaryStateLabel) return;
        const bool available = static_cast<bool>(g_security.hasPrimaryPassword);
        const bool set = available && g_security.hasPrimaryPassword();
        d->primaryStateLabel->SetText(!available ? Tr("This build has no credential vault to protect.")
                                      : set     ? Tr("A Primary Password is set: UltraMail asks for it at every start.")
                                                : Tr("No Primary Password is set: UltraMail starts without asking."));
        if (d->primarySetButton)    d->primarySetButton->SetVisible(available && !set);
        if (d->primaryChangeButton) d->primaryChangeButton->SetVisible(set);
        if (d->primaryRemoveButton) d->primaryRemoveButton->SetVisible(set);
    }

    std::shared_ptr<UltraCanvasContainer> BuildPrimaryPasswordPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-primary", Tr("Primary Password"),
                Tr("A password only you know, asked for when UltraMail starts:"));

        d->primaryStateLabel = MakeText("um-set-primary-state", "");
        d->primaryStateLabel->SetFontWeight(FontWeight::Bold);
        parts.body->AddChild(d->primaryStateLabel);

        auto row = std::make_shared<UltraCanvasContainer>("um-set-primary-buttons");
        row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.height = CSSLayout::Dimension::Px(28);
        // The flows ask in dialogs of their own over this window, and the page
        // shows the state again when they are over.
        auto run = [d](const std::function<void(UltraCanvasWindowBase*, std::function<void()>)>& flow) {
            if (!flow) return;
            flow(d->window.get(), [d]() {
                if (g_dialog.get() == d && !d->closed) SyncPrimaryPassword(d);
            });
        };
        d->primarySetButton = MakeButton("um-set-primary-set", Tr("Set a Primary Password..."), 200,
                                         [run]() { run(g_security.setPrimaryPassword); });
        d->primaryChangeButton = MakeButton("um-set-primary-change", Tr("Change..."), 110,
                                            [run]() { run(g_security.changePrimaryPassword); });
        d->primaryRemoveButton = MakeButton("um-set-primary-remove", Tr("Remove..."), 110,
                                            [run]() { run(g_security.removePrimaryPassword); });
        row->AddChild(d->primarySetButton);
        row->AddChild(d->primaryChangeButton);
        row->AddChild(d->primaryRemoveButton);
        parts.body->AddChild(row);
        SyncPrimaryPassword(d);

        AddNote(parts, "um-set-primary-note1",
                Tr("What it protects: the passwords of your mail accounts, and the key the "
                "mail stored on this computer is encrypted with - the mailbox, the address "
                "book, the outbox and every downloaded message. Without it nobody can read "
                "them, not even someone who copies the whole data folder."));
        AddNote(parts, "um-set-primary-note2",
                Tr("Without a Primary Password that key is kept beside the vault, so UltraMail "
                "starts without asking: the encryption then protects copies of the mail "
                "files - a backup, a disk taken out - but not this computer account, whose "
                "programs can open the key as UltraMail does."));
        AddNote(parts, "um-set-primary-note3",
                Tr("It is not stored anywhere. Forgotten, it cannot be recovered: the mail kept "
                "on this computer has to be downloaded again from the mail servers, and the "
                "mail passwords entered again. Mail that is only on this computer - the "
                "outbox - is lost."));
        return parts.page;
    }

    // ===== DISPLAY > LINKS =====
    std::shared_ptr<UltraCanvasContainer> BuildLinksPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-links", Tr("Links"),
                Tr("Where the address behind a link in a message is shown:"));

        const bool tooltip = d->prefs->linkDisplay == LinkDisplay::Tooltip;
        d->linksStatusRadio = MakeChoice("um-set-links-status",
                Tr("Show in status bar"), !tooltip);
        d->linksTooltipRadio = MakeChoice("um-set-links-tooltip",
                Tr("Show as tooltip"), tooltip);
        d->linksGroup.AddRadioButton(d->linksStatusRadio);
        d->linksGroup.AddRadioButton(d->linksTooltipRadio);
        d->linksGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            d->prefs->linkDisplay = selected == d->linksTooltipRadio ? LinkDisplay::Tooltip
                                                                     : LinkDisplay::StatusBar;
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->linksStatusRadio);
        parts.body->AddChild(d->linksTooltipRadio);

        d->resets[kPageLinks] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->linkDisplay = LinkDisplay::StatusBar;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-links-note1",
                Tr("In the status bar, the bottom of the window counts a message's "
                "links and names the websites they lead to - its tooltip lists "
                "every link - and shows the full address of the link under the "
                "pointer."));
        AddNote(parts, "um-set-links-note2",
                Tr("As a tooltip, the address appears beside the pointer while it "
                "rests on a link, and the status bar stays free for the mail "
                "itself."));
        AddNote(parts, "um-set-links-note3",
                Tr("Either way, check where a link really goes before you click it: "
                "the words of a link can name one website and lead to another."));
        return parts.page;
    }

    // ===== DISPLAY > TREEVIEW =====
    std::shared_ptr<UltraCanvasContainer> BuildTreeviewPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-treeview", Tr("Treeview"),
                Tr("Treeview content:"));

        const bool current = d->prefs->folderTreeContent == FolderTreeContent::CurrentAccount;
        d->treeCurrentRadio = MakeChoice("um-set-tree-current",
                Tr("Show current email account"), current);
        d->treeAllRadio = MakeChoice("um-set-tree-all",
                Tr("Show all email accounts"), !current);
        d->treeContentGroup.AddRadioButton(d->treeCurrentRadio);
        d->treeContentGroup.AddRadioButton(d->treeAllRadio);
        d->treeContentGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            d->prefs->folderTreeContent = selected == d->treeCurrentRadio
                                          ? FolderTreeContent::CurrentAccount
                                          : FolderTreeContent::AllAccounts;
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->treeCurrentRadio);
        parts.body->AddChild(d->treeAllRadio);

        d->resets[kPageTreeview] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->folderTreeContent = FolderTreeContent::AllAccounts;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-treeview-note1",
                Tr("With the current account only, the folder tree on the left lists "
                "the folders of the account chosen in the account bar, and a click "
                "on another account there shows that one's folders instead."));
        AddNote(parts, "um-set-treeview-note2",
                Tr("With all accounts, every account is listed with its folders, one "
                "below the other, in the order of the account bar - drag an "
                "account there to move it."));
        AddNote(parts, "um-set-treeview-note3",
                Tr("A right-click on a folder in the tree adds a folder inside it or "
                "deletes it; on an account or its inbox, it adds a folder at the "
                "top of the account."));
        return parts.page;
    }

    // ===== DISPLAY > EMAIL WARNINGS =====
    std::shared_ptr<UltraCanvasContainer> BuildEmailWarningsPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-email-warnings", Tr("Email warnings"),
                Tr("Show the warning above a message:"));

        struct Kind { const char* id; std::string text; bool WarningStripOptions::* option; };
        const Kind kinds[] = {
            { "um-set-strip-phishing", Tr("Show phishing warning"),
              &WarningStripOptions::phishing },
            { "um-set-strip-scam", Tr("Show scam warning (advance-fee letters, letters in an "
                                      "agency's name)"),
              &WarningStripOptions::scam },
            { "um-set-strip-romance", Tr("Show love-scam (romance scam) warning"),
              &WarningStripOptions::romance },
            { "um-set-strip-loan", Tr("Show loan-scam warning"),
              &WarningStripOptions::loan },
            { "um-set-strip-crypto-scam", Tr("Show cryptocurrency-scam warning"),
              &WarningStripOptions::cryptoScam },
            { "um-set-strip-crypto-caution", Tr("Show the caution on mail about cryptocurrency"),
              &WarningStripOptions::cryptoCaution },
            { "um-set-strip-suspicious", Tr("Show other warnings (blocked sender, suspicious "
                                            "message)"),
              &WarningStripOptions::suspicious },
        };
        d->stripBoxes.clear();
        for (const Kind& kind : kinds) {
            bool WarningStripOptions::* option = kind.option;
            auto box = MakeCheckbox(kind.id, kind.text, d->prefs->warningStrip.*option,
                    [d, option](bool on) {
                if (!d->prefs) return;
                d->prefs->warningStrip.*option = on;
                ApplyAndSave(d);
            });
            d->stripBoxes.emplace_back(option, box);
            parts.body->AddChild(box);
        }

        d->resets[kPageEmailWarnings] = PageReset{ Tr("Show all"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->warningStrip = WarningStripOptions{};
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-email-warnings-note1",
                Tr("This only hides the strip above the message. The message is still "
                "checked, and its badge beside the sender still turns red or orange - "
                "to stop looking for a kind altogether, use Warnings > Spam/scam "
                "warnings."));
        return parts.page;
    }

    // ===== DISPLAY > NOTIFICATIONS =====
    std::shared_ptr<UltraCanvasContainer> BuildNotificationsPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-notify", Tr("Notifications"),
                Tr("When new mail arrives while UltraMail runs:"));

        d->notifyBox = MakeCheckbox("um-set-notify-new-mail",
                Tr("Show a notification on the screen"), d->prefs->notifyNewMail,
                [d](bool on) {
            if (!d->prefs) return;
            d->prefs->notifyNewMail = on;
            ApplyAndSave(d);
        });
        parts.body->AddChild(d->notifyBox);

        d->resets[kPageNotify] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->notifyNewMail = true;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-notify-note1",
                Tr("The notification names the sender and the subject - or counts "
                "the messages when several came at once - and a click on it "
                "brings UltraMail to the front with the mail open."));
        AddNote(parts, "um-set-notify-note2",
                Tr("It goes out through UltraMessage, the desktop's message "
                "channel, and the desktop's own notification service shows it "
                "like any other program's: its look, its sound and do-not-disturb "
                "are set there."));
        AddNote(parts, "um-set-notify-note3",
                Tr("Mail you have already read elsewhere, and the first download of "
                "a new account, raise no notification."));
        return parts.page;
    }

    // ===== HANDLING > EMAIL SEND NOTIFICATION =====
    std::shared_ptr<UltraCanvasContainer> BuildSendNotificationPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-send-notify", Tr("Email send notification"),
                Tr("When a message has been sent successfully:"));

        const bool statusBar = d->prefs->sendNotification == SendNotification::StatusBar;
        d->sendPopupRadio = MakeChoice("um-set-send-popup",
                Tr("Show in popup window"), !statusBar);
        d->sendStatusRadio = MakeChoice("um-set-send-status",
                Tr("Display success in status bar"), statusBar);
        d->sendNotifyGroup.AddRadioButton(d->sendPopupRadio);
        d->sendNotifyGroup.AddRadioButton(d->sendStatusRadio);
        d->sendNotifyGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
            if (!selected || !d->prefs) return;
            d->prefs->sendNotification = selected == d->sendStatusRadio
                                         ? SendNotification::StatusBar
                                         : SendNotification::Popup;
            ApplyAndSave(d);
        };
        parts.body->AddChild(d->sendPopupRadio);
        parts.body->AddChild(d->sendStatusRadio);

        d->resets[kPageSendNotify] = PageReset{ Tr("Restore default"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->sendNotification = SendNotification::Popup;
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-send-notify-note1",
                Tr("In a popup window, \"Message sent to ...\" names the recipients "
                "and stays on the screen until you choose OK."));
        AddNote(parts, "um-set-send-notify-note2",
                Tr("In the status bar, the same words appear at the bottom of the "
                "main window and nothing has to be closed - the next thing "
                "UltraMail does, such as checking for new mail, replaces them."));
        AddNote(parts, "um-set-send-notify-note3",
                Tr("A message that could not be sent is always reported in a "
                "window, whatever is set here: it stays in the outbox, and the "
                "window offers to try again."));
        return parts.page;
    }

    // ===== WARNINGS > SPAM/SCAM WARNINGS =====
    std::shared_ptr<UltraCanvasContainer> BuildScamWarningsPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-scams", Tr("Spam/scam warnings"),
                Tr("Warn about a message when it looks like:"));

        struct Kind { const char* id; std::string text; bool ThreatScanOptions::* option; };
        const Kind kinds[] = {
            { "um-set-warn-phishing",
              Tr("Phishing - links or a sender that pretend to be someone else"),
              &ThreatScanOptions::phishing },
            { "um-set-warn-romance",
              Tr("A romance scam - a love letter from a stranger"),
              &ThreatScanOptions::romance },
            { "um-set-warn-advance-fee",
              Tr("An advance-fee letter - millions waiting for a small fee"),
              &ThreatScanOptions::advanceFee },
            { "um-set-warn-loan-offers",
              Tr("A loan or credit offered by anyone but your bank"),
              &ThreatScanOptions::loanOffers },
            { "um-set-warn-government",
              Tr("A letter in the name of the FBI, Interpol, the IMF ..."),
              &ThreatScanOptions::government },
            { "um-set-warn-crypto-scams",
              Tr("A cryptocurrency scam - a recovery phrase, a wallet to pay into"),
              &ThreatScanOptions::cryptoScams },
            { "um-set-warn-crypto-caution",
              Tr("Any mail about cryptocurrency (a word of caution)"),
              &ThreatScanOptions::cryptoCaution },
            { "um-set-warn-counterfeits",
              Tr("Fake designer goods - a Rolex for $250, \"replica\" bags"),
              &ThreatScanOptions::counterfeits },
            { "um-set-warn-seo-offers",
              Tr("SEO offers from strangers - \"an issue on your website\""),
              &ThreatScanOptions::seoOffers },
            { "um-set-warn-stranger-replies",
              Tr("\"Re:\" or \"Fw:\" from a sender you never wrote to"),
              &ThreatScanOptions::strangerReplies },
            { "um-set-warn-attachments",
              Tr("A dangerous attachment - a program, or one dressed as a document"),
              &ThreatScanOptions::attachments },
            { "um-set-warn-spam-flag",
              Tr("Spam, as the mail server marked it"),
              &ThreatScanOptions::spamFlag },
        };
        d->warningBoxes.clear();
        for (const Kind& kind : kinds) {
            bool ThreatScanOptions::* option = kind.option;
            auto box = MakeCheckbox(kind.id, kind.text, d->prefs->scamWarnings.*option,
                    [d, option](bool on) {
                if (!d->prefs) return;
                d->prefs->scamWarnings.*option = on;
                ApplyAndSave(d);
            });
            d->warningBoxes.emplace_back(option, box);
            parts.body->AddChild(box);
        }

        d->resets[kPageScamWarnings] = PageReset{ Tr("Warn about all"), 140, [d]() {
            if (!d->prefs) return;
            d->prefs->scamWarnings = ThreatScanOptions{};
            SyncControls(d);
            ApplyAndSave(d);
        } };

        AddNote(parts, "um-set-scams-note1",
                Tr("A warning is the badge's red or orange frame beside the subject, "
                "the reasons in its tooltip and the strip above the message. A kind "
                "switched off is not looked for: its messages are labelled as if "
                "the check did not exist."));
        AddNote(parts, "um-set-scams-note2",
                Tr("Mail already checked is checked again with the new choice - the "
                "open message at once, the others in the background with each "
                "mail check."));
        AddNote(parts, "um-set-scams-note3",
                Tr("Nothing is ever hidden, moved or deleted either way: UltraMail "
                "only labels mail, and you decide."));
        return parts.page;
    }

    // ===== WARNINGS > TRUSTED AND BLOCKED SENDERS =====
    std::shared_ptr<UltraCanvasContainer> BuildSenderListsPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-senders", Tr("Trusted and blocked senders"),
                Tr("The senders you trust, and those whose mail is spam to you:"));

        // One field per list. What is typed is kept as an address (or, on the
        // blocked list, a domain) and shown that way; an address put on one
        // list leaves the other.
        auto field = [d, &parts](const std::string& id, const std::string& caption,
                                 const std::string& placeholder, bool blockList) {
            AddBodyCaption(parts, id + "-caption", caption);
            auto input = MakeTagField(id, placeholder);
            SenderLists& lists = d->prefs->senderLists;
            input->SetTags(ListTags(blockList ? lists.blocked : lists.trusted));
            input->onTagsChanged = [d, blockList](const std::vector<std::string>& tags) {
                if (d->syncing || !d->prefs) return;
                SenderLists& lists = d->prefs->senderLists;
                std::set<std::string>& list  = blockList ? lists.blocked : lists.trusted;
                std::set<std::string>& other = blockList ? lists.trusted : lists.blocked;
                std::set<std::string> entries;
                bool otherChanged = false;
                for (const auto& tag : tags) {
                    const std::string entry = SenderLists::Entry(tag, blockList);
                    if (entry.empty()) continue;
                    entries.insert(entry);
                    if (!list.count(entry) && other.erase(entry)) otherChanged = true;
                }
                list = entries;
                // Both fields shown as kept: this one's tags tidied, the other
                // without an address that moved over.
                if (otherChanged || ListTags(entries) != tags) SyncControls(d);
                ApplyAndSave(d);
            };
            parts.body->AddChild(input);
            return input;
        };
        d->trustedSendersInput = field("um-set-trusted-senders",
                Tr("Always trust - type an address and press Enter:"),
                TrF("e.g. {0}", "friend@example.com"), false);
        d->blockedSendersInput = field("um-set-blocked-senders",
                Tr("Blocked - an address, or a domain for everyone there:"),
                TrF("e.g. {0} or {1}", "offers@example.com", "example.com"), true);

        AddNote(parts, "um-set-senders-note1",
                Tr("A trusted sender's mail gets no guessed warnings - no romance or "
                "advance-fee letter, no crypto caution, no spam markers - and its "
                "pictures load like a contact's. What catches a lie still counts: a "
                "link that hides where it goes, a forged sender address, a program "
                "dressed as a document."));
        AddNote(parts, "um-set-senders-note2",
                Tr("A blocked sender's mail is marked as spam: the orange frame and the "
                "strip above the message. A blocked domain blocks its subdomains too. "
                "Nothing is moved or deleted - \"Mark as spam\" moves a message to "
                "the junk folder."));
        AddNote(parts, "um-set-senders-note3",
                Tr("Right-click a sender - in the list or above the message - to trust "
                "or block them, or the whole domain; the same menu undoes it. Their "
                "mail is checked again at once."));
        return parts.page;
    }

    // ===== START PAGE =====
    std::shared_ptr<UltraCanvasContainer> BuildStartPage(DialogState* d) {
        PageParts parts = MakePage("um-set-page-start", Tr("Settings"),
                Tr("Open a section on the left and choose the page to set:"));
        AddNote(parts, "um-set-start-note0",
                Tr("Mail - how often every account is checked for new mail, and how "
                "long alerts about failed checks wait after the computer was "
                "switched on."));
        AddNote(parts, "um-set-start-note1",
                Tr("Reading - where a message opens, how wide the folder list is, "
                "whether HTML mail is shown formatted or as plain text, the size "
                "of its text, which mail counts as waiting for your reply, and "
                "where a message's attachments are shown."));
        AddNote(parts, "um-set-start-note2",
                Tr("Privacy - when pictures on the web are downloaded (always, only "
                "from websites and senders you trust and your contacts, or never "
                "by themselves), whether the known senders' icons are fetched, and "
                "a Primary Password asked for at every start."));
        AddNote(parts, "um-set-start-note3",
                Tr("Display - whether a link's address is shown in the status bar or "
                "as a tooltip, whether new mail shows a notification on the "
                "screen, and whether the folder tree lists the current account "
                "or all of them."));
        AddNote(parts, "um-set-start-note6",
                Tr("Handling - whether a message that has been sent is reported in a "
                "popup window or in the status bar."));
        AddNote(parts, "um-set-start-note5",
                Tr("Warnings - which kinds of spam and scam UltraMail warns about: "
                "phishing, romance scams, advance-fee letters, letters in an "
                "agency's name, cryptocurrency, dangerous attachments - and the "
                "senders you trust or block."));
        AddNote(parts, "um-set-start-note4",
                Tr("An account's servers, sign-in and name are in its own Account "
                "Settings. Every change here applies straight away and is saved; "
                "there is nothing to confirm."));
        // The localisation editor on UltraMail's own set, in the language it
        // runs in: the "Translate this application..." entry of the
        // localisation proposal (§5), here because UltraMail has no menu bar.
        auto translateRow = std::make_shared<UltraCanvasContainer>("um-set-start-translate-row");
        translateRow->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        translateRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        translateRow->size.height = CSSLayout::Dimension::Px(32);
        translateRow->AddChild(MakeButton("um-set-start-translate", Tr("Translate UltraMail..."), 200,
                [d]() {
                    ShowLocalisationEditorDialog(d->window.get(), UltraLocalisation::CurrentApplication(),
                                                 UltraLocalisation::CurrentLanguage());
                }));
        parts.body->AddChild(translateRow);
        AddNote(parts, "um-set-start-note-translate",
                Tr("Every text UltraMail shows, in one grid with the sets it comes from: "
                   "its own set, the Communication base set and the standard set. A change is "
                   "saved into the settings folder and shows the next time UltraMail starts."));
        return parts.page;
    }

    // ===== PAGE SWITCHING =====

    void UpdateRestoreButton(DialogState* d) {
        if (!d->restoreButton) return;
        auto it = d->resets.find(d->shownPage);
        if (it == d->resets.end()) {
            d->restoreButton->SetVisible(false);
            d->restoreButton->RequestRedraw();
            return;
        }
        d->restoreButton->SetText(it->second.label);
        d->restoreButton->size.width = CSSLayout::Dimension::Px(it->second.width);
        d->restoreButton->SetVisible(true);
        d->restoreButton->RequestRedraw();
    }

    void ShowPage(DialogState* d, const std::string& pageId) {
        if (!d->pages.count(pageId)) return;
        d->shownPage = pageId;
        for (auto& [id, page] : d->pages) page->SetVisible(id == pageId);
        UpdateRestoreButton(d);
    }

    void AddPage(DialogState* d, const char* pageId,
                 const std::shared_ptr<UltraCanvasContainer>& page) {
        page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        d->pages[pageId] = page;
        d->pageArea->AddChild(page);
    }

    // `icon`: a section's mark, a name in media/icons/ultramail/ (the pages
    // under a section have none).
    void AddTreeNode(DialogState* d, const char* parentId, const char* id, const std::string& text,
                     const char* icon = nullptr) {
        TreeNodeData data;
        data.nodeId = id;
        data.text = text;
        if (icon)
            data.leftIcon = TreeNodeIcon(NormalizePath(GetResourcesDir() + "media/icons/ultramail/"
                                                       + icon + ".svg"), 16, 16);
        d->tree->AddNode(parentId, data);
    }

    void BuildDialog(DialogState* d, UltraCanvasWindowBase* parent) {
        WindowConfig wc;
        wc.title = Tr("UltraMail - Settings");
        wc.width = 700;
        wc.height = 560;
        wc.resizable = true;
        wc.type = WindowType::Dialog;
        wc.parentWindow = parent;
        d->window = CreateWindow(wc);
        if (!d->window || !d->window->IsCreated()) { d->window.reset(); return; }

        d->window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        Theme::SetFill(d->window, WindowFace);

        // ----- settings-page tree | page area -----
        auto content = std::make_shared<UltraCanvasContainer>("um-set-content");
        content->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        content->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        d->tree = std::make_shared<UltraCanvasTreeView>("um-set-tree");
        // The tree's own size, again after the theme's pass on a change of the look.
        Theme::Follow(d->tree, "font", [](UltraCanvasTreeView& t) { t.SetFontSize(kTreeFontSize); });
        d->tree->SetRowHeight(24);
        d->tree->SetSelectionMode(TreeSelectionMode::Single);
        d->tree->SetLineStyle(TreeLineStyle::NoLine);
        Theme::SetFill(d->tree, TreeFace);
        Theme::StyleTreeRows(d->tree);
        // A section has no page of its own: selecting one moves on to its
        // first page.
        d->tree->SetShowFirstChildOnExpand(true);
        d->tree->SetAutoExpandSelectedNode(true);
        d->tree->size.width = CSSLayout::Dimension::Px(180);
        d->tree->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        TreeNodeData rootData;
        rootData.nodeId = "settings";
        rootData.text = Tr("Settings");
        d->tree->SetRootNode(rootData);
        AddTreeNode(d, "settings", kPageMail, Tr("Mail"), "section-mail");
        AddTreeNode(d, kPageMail, kPageNewMail, Tr("New mail"));
        AddTreeNode(d, kPageMail, kPageConnection, Tr("Connection"));
        AddTreeNode(d, kPageMail, kPageProxy, Tr("Proxy"));
        AddTreeNode(d, "settings", kPageReading, Tr("Reading"), "section-reading");
        AddTreeNode(d, kPageReading, kPageLayout, Tr("Layout"));
        AddTreeNode(d, kPageReading, kPageMessages, Tr("Messages"));
        AddTreeNode(d, kPageReading, kPageWaiting, Tr("Waiting for reply"));
        AddTreeNode(d, kPageReading, kPageAttachments, Tr("Attachments"));
        AddTreeNode(d, "settings", kPagePrivacy, Tr("Privacy"), "section-privacy");
        AddTreeNode(d, kPagePrivacy, kPageImages, Tr("Images"));
        AddTreeNode(d, kPagePrivacy, kPageSenderIcons, Tr("Sender icons"));
        AddTreeNode(d, kPagePrivacy, kPagePrimaryPassword, Tr("Primary Password"));
        AddTreeNode(d, "settings", kPageDisplay, Tr("Display"), "section-display");
        // Display > Theme: System, Light or Dark for UltraMail alone - the
        // application's own look, which the framework keeps and applies.
        AddTreeNode(d, kPageDisplay, kPageTheme, AppLookCaption());
        AddTreeNode(d, kPageDisplay, kPageLinks, Tr("Links"));
        AddTreeNode(d, kPageDisplay, kPageNotify, Tr("Notifications"));
        AddTreeNode(d, kPageDisplay, kPageTreeview, Tr("Treeview"));
        AddTreeNode(d, kPageDisplay, kPageEmailWarnings, Tr("Email warnings"));
        AddTreeNode(d, "settings", kPageHandling, Tr("Handling"), "section-handling");
        AddTreeNode(d, kPageHandling, kPageSendNotify, Tr("Email send notification"));
        AddTreeNode(d, "settings", kPageWarnings, Tr("Warnings"), "section-warnings");
        AddTreeNode(d, kPageWarnings, kPageScamWarnings, Tr("Spam/scam warnings"));
        // The page's title is "Trusted and blocked senders"; the tree has
        // room for less.
        AddTreeNode(d, kPageWarnings, kPageSenderLists, Tr("Trusted & blocked"));
        // After the nodes: hiding the root promotes the sections to the top.
        d->tree->SetRootVisible(false);
        content->AddChild(d->tree);

        d->pageArea = std::make_shared<UltraCanvasContainer>("um-set-pages");
        d->pageArea->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        d->pageArea->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                               .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        Theme::SetFill(d->pageArea, PageFace);
        content->AddChild(d->pageArea);

        AddPage(d, kPageNewMail, BuildNewMailPage(d));
        AddPage(d, kPageConnection, BuildConnectionPage(d));
        // IMAP, SMTP, JMAP and the sign-in go through it; an HTTP proxy
        // carries the mail connections as a CONNECT tunnel.
        AddPage(d, kPageProxy, MakeProxySettingsPage("um-set-proxy", d->window.get()));
        AddPage(d, kPageTheme, MakeAppLookPage("um-set-theme"));
        AddPage(d, kPageLayout, BuildLayoutPage(d));
        AddPage(d, kPageMessages, BuildMessagesPage(d));
        AddPage(d, kPageWaiting, BuildWaitingPage(d));
        AddPage(d, kPageAttachments, BuildAttachmentsPage(d));
        AddPage(d, kPageImages, BuildImagesPage(d));
        AddPage(d, kPageSenderIcons, BuildSenderIconsPage(d));
        AddPage(d, kPagePrimaryPassword, BuildPrimaryPasswordPage(d));
        AddPage(d, kPageLinks, BuildLinksPage(d));
        AddPage(d, kPageNotify, BuildNotificationsPage(d));
        AddPage(d, kPageTreeview, BuildTreeviewPage(d));
        AddPage(d, kPageEmailWarnings, BuildEmailWarningsPage(d));
        AddPage(d, kPageSendNotify, BuildSendNotificationPage(d));
        AddPage(d, kPageScamWarnings, BuildScamWarningsPage(d));
        AddPage(d, kPageSenderLists, BuildSenderListsPage(d));
        AddPage(d, kPageStart, BuildStartPage(d));
        d->window->AddChild(content);

        // ----- bottom bar: [Restore default ...]            [Close] -----
        auto bottom = std::make_shared<UltraCanvasContainer>("um-set-bottom");
        bottom->layout.SetFlexRow().SetFlexGap(8)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        bottom->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        bottom->SetPadding(8, 12, 8, 12);
        Theme::Follow(bottom, "frame", [](UltraCanvasContainer& b) { b.SetBorderTop(1, BarLine()); });

        auto bottomLeft = std::make_shared<UltraCanvasContainer>("um-set-bottom-left");
        bottomLeft->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center);
        bottomLeft->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        d->restoreButton = MakeButton("um-set-restore", Tr("Restore defaults"), 170, [d]() {
            auto it = d->resets.find(d->shownPage);
            if (it != d->resets.end() && it->second.action) it->second.action();
        });
        d->restoreButton->SetVisible(false);
        bottomLeft->AddChild(d->restoreButton);
        bottom->AddChild(bottomLeft);
        bottom->AddChild(MakeButton("um-set-close", Tr("Close"), 90,
                [d]() { if (d->window) d->window->Close(); }));
        d->window->AddChild(bottom);

        d->tree->onNodeSelected = [d](TreeNode* node) {
            if (!node) return;
            TreeNode* leaf = node;
            while (leaf && leaf->HasChildren()) leaf = leaf->FirstChild();
            if (leaf && leaf != node) {
                d->tree->SelectNode(leaf);
                return;
            }
            ShowPage(d, node->data.nodeId);
        };
        ShowPage(d, kPageStart);

        // Escape closes, matching the framework's dialog convention.
        d->window->SetEventCallback([](const UCEvent& event) {
            if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) {
                if (auto tw = event.targetWindow.lock())
                    static_cast<UltraCanvasWindow*>(tw.get())->Close();
                return true;
            }
            return false;
        });
        d->window->onWindowClosed = [d]() { d->closed = true; };
        d->window->Show();
    }

} // namespace

void SettingsDialog::SetSecurityHooks(SecurityHooks hooks) { g_security = std::move(hooks); }

void SettingsDialog::Show(UltraCanvasWindowBase* parent, Preferences* prefs,
                          std::function<void()> onChanged) {
    if (g_dialog && g_dialog->window && !g_dialog->closed) {
        SyncControls(g_dialog.get());
        SyncPrimaryPassword(g_dialog.get());
        g_dialog->window->Show();
        return;
    }
    if (!prefs) return;
    auto state = std::make_shared<DialogState>();
    state->prefs = prefs;
    state->onChanged = std::move(onChanged);
    BuildDialog(state.get(), parent);
    if (!state->window) return;
    g_dialog = state;   // keeps the widgets alive
}

std::shared_ptr<UltraCanvasButton> SettingsDialog::MakeGearButton(
        const std::string& id, float height, std::function<void()> onClick) {
    auto gear = std::make_shared<UltraCanvasButton>(id, 0, 0, 30, height, "");
    gear->SetCornerRadius(4.0f);
    StyleQuietButton(gear, /*withText=*/false);
    gear->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/settings.svg"));
    gear->SetIconSize(15, 15);
    gear->SetIconPosition(ButtonIconPosition::Left);
    gear->SetIconSpacing(0);
    gear->SetUseIconAsMask(true);
    Theme::Follow(gear, "mask", [](UltraCanvasButton& g) { g.SetIconMaskColor(GearInk()); });
    gear->SetTooltip(Tr("Settings"));
    if (onClick) gear->onClick = std::move(onClick);
    gear->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    return gear;
}

void SettingsDialog::SyncWithPreferences() {
    if (g_dialog && g_dialog->window && !g_dialog->closed) SyncControls(g_dialog.get());
}

void SettingsDialog::Shutdown() {
    g_dialog.reset();
    g_security = SecurityHooks{};   // they hold the application
}

} // namespace UltraMail

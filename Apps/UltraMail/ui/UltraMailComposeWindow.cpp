// Apps/UltraMail/ui/UltraMailComposeWindow.cpp
// Version: 0.19.0 - a cloud link that ends says until when it works
// Version: 0.18.0 - every text goes through Tr; captions as wide as their widest word
// Version: 0.17.0 - the subject line is spell checked too
// Version: 0.16.0 - spell checking: the Spelling button, suggestions on a right
//                   click; AllowClose asks whether to keep an unsent message
// Version: 0.15.0 - the formatted body is a white page in either look (Theme::StyleMessagePaper);
//                   the attachments column follows a change of the look
// Version: 0.14.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.13.0 - Send, the attach buttons and Cancel on top; every
//                   formatting tool in one row; Font and Size show the text
//                   at the cursor; the attachments under the body or in a
//                   column at its right (SetAttachmentsRight)
// Version: 0.12.0 - the formatting tools and the body share one framed card
//                   (the tools on a tinted strip on top); Send, Attach file and
//                   Cloud link carry icons, Plain text | Formatted too
// Version: 0.11.1 - the body editor shows no missing-fonts notice
// Version: 0.11.0 - a recipient suggestion's right-click menu: Edit contact,
//                   Delete address, Set as SPAM
// Version: 0.10.1 - the cloud link picker gets the shared cloud service
// Version: 0.10.0 - To / Cc / Bcc complete names and addresses from the address book
// Version: 0.9.0 - a Bcc toggle beside Cc shows the Bcc row; a draft with blind
//                  copies (a mailto: link's bcc) opens with it shown, so none is
//                  sent without being seen
// Version: 0.8.0 - Quote + / Quote − in the formatting toolbar
// Version: 0.7.0 - one view per compose window: what answers after the window
//                  closed holds the view weakly
// Version: 0.6.0 - the full formatting toolbar (UltraMailFormatBar) and the
//                  Plain text | Formatted switch
// Version: 0.5.0 - a formatted draft is edited in a rich text editor with a B /
//                  I / U / list row
// Version: 0.4.0 - flex layout that follows the window: label · input rows,
//                  a body that takes the remaining height, an attachment row
//                  shown only while there are attachments, and a bottom
//                  toolbar (Send primary, Attach…, Cancel on the right).
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailComposeWindow.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"

#include "UltraCloudPickerDialog.h"
#include "UltraMailRichComposer.h"
#include "UltraMailSignature.h"   // PlainBodyToRichDocument
#include "UltraMailTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <ctime>
#include <sstream>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace UltraMail {

namespace {

std::string Join(const std::vector<std::string>& v) {
    std::string out;
    for (std::size_t i = 0; i < v.size(); ++i) { if (i) out += ", "; out += v[i]; }
    return out;
}

// A small media-type guess for attachments by extension; the MIME builder
// falls back to application/octet-stream for anything else.
std::string GuessMediaType(const std::string& filename) {
    std::string ext;
    if (auto dot = filename.find_last_of('.'); dot != std::string::npos)
        ext = UltraCanvas::ToLowerCase(filename.substr(dot + 1));
    static const std::map<std::string, std::string> kTypes = {
        {"pdf", "application/pdf"},   {"png", "image/png"},   {"jpg", "image/jpeg"},
        {"jpeg", "image/jpeg"},       {"gif", "image/gif"},   {"webp", "image/webp"},
        {"svg", "image/svg+xml"},     {"txt", "text/plain"},  {"md", "text/markdown"},
        {"csv", "text/csv"},          {"html", "text/html"},  {"json", "application/json"},
        {"zip", "application/zip"},   {"mp3", "audio/mpeg"},  {"mp4", "video/mp4"},
        {"docx", "application/vnd.openxmlformats-officedocument.wordprocessingml.document"},
        {"xlsx", "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"},
        {"pptx", "application/vnd.openxmlformats-officedocument.presentationml.presentation"},
    };
    auto it = kTypes.find(ext);
    return it == kTypes.end() ? "application/octet-stream" : it->second;
}

std::vector<std::string> Split(const std::string& s) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        std::string t = UltraCanvas::Trim(item);
        if (!t.empty()) out.push_back(t);
    }
    return out;
}

constexpr float kLabelWidth      = 56.0f;
constexpr float kAttachRowHeight = 44.0f;   // chip height + strip padding

} // namespace

std::shared_ptr<UltraCanvasContainer> ComposeView::Build() {
    root_ = CreateContainer("composeView", 0, 0, 0, 0);
    root_->SetPadding(Theme::kPagePadding);
    root_->layout.SetFlexColumn()
                 .SetFlexGap(Theme::kInnerGap)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // The action row, on top: Send first, the attach actions beside it, Cancel
    // apart on the right so it cannot be hit by accident.
    auto toolbar = CreateContainer("cToolbar", 0, 0, 0, Theme::kToolbarHeight);
    toolbar->layout.SetFlexRow()
                   .SetFlexGap(Theme::kInnerGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);

    auto sendBtn = CreateButton("cSend", 0, 0, 100, Theme::kControlHeight, Tr("Send"));
    Theme::FitToLabel(sendBtn, 100);
    Theme::StylePrimary(sendBtn);
    Theme::SetButtonIcon(sendBtn, "send");
    sendBtn->SetTooltip(Tr("Send the message now"));
    sendBtn->onClick = [this]() { if (onSend) onSend(CollectDraft()); };
    toolbar->AddChild(sendBtn);

    auto attachBtn = CreateButton("cAttach", 0, 0, 120, Theme::kControlHeight, Tr("Attach file…"));
    Theme::FitToLabel(attachBtn, 120);
    Theme::StyleSecondary(attachBtn);
    Theme::SetButtonIcon(attachBtn, "attach");
    attachBtn->SetTooltip(Tr("Attach a file from this computer"));
    attachBtn->onClick = [this]() { ChooseFileToAttach(); };
    toolbar->AddChild(attachBtn);

    auto cloudBtn = CreateButton("cCloud", 0, 0, 120, Theme::kControlHeight, Tr("Cloud link…"));
    Theme::FitToLabel(cloudBtn, 120);
    Theme::StyleSecondary(cloudBtn);
    Theme::SetButtonIcon(cloudBtn, "cloud");
    cloudBtn->SetTooltip(cloud_ ? Tr("Upload a file to cloud storage, or pick one, and put its share link into the message")
                                : Tr("Cloud storage is not set up in this application"));
    cloudBtn->onClick = [this]() { ChooseCloudLink(); };
    toolbar->AddChild(cloudBtn);

    // The language messages are checked in; its text comes with Attach below.
    auto spellBtn = CreateButton("cSpelling", 0, 0, 120, Theme::kControlHeight, "");
    Theme::FitToLabel(spellBtn, 120);
    Theme::StyleSecondary(spellBtn);
    Theme::SetButtonIcon(spellBtn, "spellcheck");
    spellBtn->SetAcceptsFocus(false);   // the caret stays in the text
    toolbar->AddChild(spellBtn);

    toolbar->AddStretchSpacer(1);

    auto cancelBtn = CreateButton("cCancel", 0, 0, 90, Theme::kControlHeight, Tr("Cancel"));
    Theme::FitToLabel(cancelBtn, 90);
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [this]() { if (onCancel) onCancel(); };
    toolbar->AddChild(cancelBtn);

    root_->AddChild(toolbar);
    toolbar->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    root_->AddChild(Theme::MakeDivider("cTopRule"));

    // Header fields: a quiet label beside a full-width input.
    captions_.clear();
    auto addField = [this](const std::string& id, const std::string& caption,
                           const std::shared_ptr<UltraCanvasTextInput>& input)
                           -> std::shared_ptr<UltraCanvasContainer> {
        auto row = CreateContainer(id + "Row", 0, 0, 0, Theme::kControlHeight);
        row->layout.SetFlexRow()
                   .SetFlexGap(Theme::kInnerGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        auto label = Theme::MakeLine(id + "Lbl", caption, Theme::kControlHeight,
                                     Theme::SizeBody(), Theme::TextSecondary);
        row->AddChild(label);
        captions_.push_back(label);
        Theme::StyleInput(input);
        row->AddChild(input);
        input->layoutItem.SetFlexGrow(1);
        root_->AddChild(row);
        row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return row;
    };

    // A recipient field: a comma-separated list whose last entry, while it is
    // typed, pops up the address book's matches; picking one puts in
    // "Name <address>, " and keeps the recipients before it.
    auto makeRecipientField = [this](const std::string& id) {
        auto field = std::make_shared<UltraCanvasAutoComplete>(id, 0, 0, 0, Theme::kControlHeight);
        field->SetMinCharsToTrigger(1);
        std::weak_ptr<UltraCanvasAutoComplete> weak = field;
        field->onRequestSuggestions = [this](const std::string& text) {
            std::vector<AutoCompleteItem> items;
            if (!suggestRecipients) return items;
            const std::string query = RecipientQuery(text);
            if (query.empty()) return items;
            for (const auto& s : suggestRecipients(query, text))
                items.emplace_back(s.recipient, CompleteRecipient(text, s.recipient));
            return items;
        };
        // A right click on a suggestion: what to do with that address, without
        // writing to it.
        field->onItemContextMenu = [this, weak](int, const AutoCompleteItem& item,
                                                const UCEvent& event) {
            if (auto f = weak.lock()) ShowRecipientMenu(f, RecipientAddress(item.text), event);
        };
        field->onItemSelected = [weak](int, const AutoCompleteItem& item) {
            auto f = weak.lock();
            if (!f) return;
            f->SetText(item.value);   // the whole list, the pick in place of the typed part
            f->SetCaretPosition(item.value.size());
        };
        return field;
    };

    to_ = makeRecipientField("cTo");
    to_->SetText(Join(draft_.to));
    to_->SetPlaceholder(Tr("recipient@example.com, …"));
    addField("cTo", Tr("To"), to_);

    cc_ = makeRecipientField("cCc");
    cc_->SetText(Join(draft_.cc));
    cc_->SetPlaceholder(Tr("Optional"));
    auto ccRow = addField("cCc", Tr("Cc"), cc_);

    // Blind copies: the Bcc toggle at the end of the Cc row shows their row.
    // A draft that has some (a mailto: link's bcc, a reopened draft) opens
    // with it shown, so the writer sees every recipient. Hiding the row
    // empties it - nothing is sent to an address that is out of sight.
    bcc_ = makeRecipientField("cBcc");
    bcc_->SetText(Join(draft_.bcc));
    bcc_->SetPlaceholder(Tr("Hidden from the other recipients"));
    bccRow_ = addField("cBcc", Tr("Bcc"), bcc_);
    const bool showBcc = !draft_.bcc.empty();
    bccRow_->SetVisible(showBcc);

    bccToggle_ = CreateButton("cBccToggle", 0, 0, 48, Theme::kControlHeight, Tr("Bcc"));
    Theme::FitToLabel(bccToggle_, 48);
    Theme::StyleSecondary(bccToggle_);
    bccToggle_->SetCanToggled(true);
    bccToggle_->SetPressed(showBcc);
    bccToggle_->SetTooltip(Tr("Show or hide the Bcc row: blind copies the other recipients don't see"));
    bccToggle_->onToggle = [this](bool shown) {
        if (!shown && bcc_) bcc_->SetText("");
        if (bccRow_) bccRow_->SetVisible(shown);
        if (shown && bcc_) bcc_->SetFocus(true);
        if (root_) root_->RequestRedraw();
    };
    ccRow->AddChild(bccToggle_);

    subject_ = CreateTextInput("cSubj", 0, 0, 0, Theme::kControlHeight);
    subject_->SetText(draft_.subject);
    subject_->SetPlaceholder(Tr("Subject"));
    addField("cSubj", Tr("Subject"), subject_);

    // Security: off, or a method to sign and/or encrypt with. A reply to
    // encrypted mail comes here encrypted (Composer::Reply).
    std::vector<std::string> methods = secureMethods_;
    if (!draft_.secureMethod.empty() &&
        std::find(methods.begin(), methods.end(), draft_.secureMethod) == methods.end())
        methods.push_back(draft_.secureMethod);
    if (!methods.empty()) {
        auto row = CreateContainer("cSecureRow", 0, 0, 0, Theme::kControlHeight);
        row->layout.SetFlexRow()
                   .SetFlexGap(Theme::kInnerGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        auto label = Theme::MakeLine("cSecureLbl", Tr("Security"), Theme::kControlHeight,
                                     Theme::SizeBody(), Theme::TextSecondary);
        row->AddChild(label);
        captions_.push_back(label);
        secureMethod_ = CreateSegmentedControl("cSecure", 0, 0, 90.0f * (methods.size() + 1),
                                               Theme::kControlHeight);
        Theme::StyleSegmented(secureMethod_);
        secureMethod_->AddSegment(Tr("Off"));
        for (const std::string& m : methods) secureMethod_->AddSegment(m);
        Theme::FitToLabel(secureMethod_, 90.0f * (methods.size() + 1));
        secureMethod_->SetTooltip(Tr("Sign and encrypt the message with S/MIME (a certificate) or "
                                  "OpenPGP (a key in GnuPG)"));
        int chosen = 0;
        for (size_t i = 0; i < methods.size(); ++i)
            if (methods[i] == draft_.secureMethod) chosen = static_cast<int>(i) + 1;
        if (!draft_.sign && !draft_.encrypt) chosen = 0;
        secureMethod_->SetSelectedIndex(chosen);
        row->AddChild(secureMethod_);
        auto makeBox = [&row](const std::string& id, const std::string& text, bool checked,
                              const std::string& tip) {
            auto box = std::make_shared<UltraCanvasCheckbox>(id, 0, 0, 90.0f, Theme::kControlHeight, text);
            box->SetFontSize(Theme::SizeBody());
            Theme::FitToLabel(box, 90);
            box->SetChecked(checked);
            box->SetTooltip(tip);
            row->AddChild(box);
            return box;
        };
        signBox_ = makeBox("cSign", Tr("Sign"), chosen > 0 ? draft_.sign : true,
                           Tr("Signed: the recipient can check that it is from you and unchanged"));
        encryptBox_ = makeBox("cEncrypt", Tr("Encrypt"), chosen > 0 && draft_.encrypt,
                              Tr("Encrypted: only the recipients (and you) can read it; every "
                                 "recipient needs a certificate or key"));
        auto sync = [this]() {
            const bool on = secureMethod_ && secureMethod_->GetSelectedIndex() > 0;
            if (signBox_) signBox_->SetDisabled(!on);
            if (encryptBox_) encryptBox_->SetDisabled(!on);
        };
        secureMethod_->onSegmentSelected = [sync](int) { sync(); };
        sync();
        root_->AddChild(row);
        row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    }

    // The editor card: the formatting strip on top, the body below, in one
    // frame - the toolbar reads as the editor's own, and the body is a clear
    // place to write instead of an unbounded white area.
    auto editorCard = CreateContainer("cEditorCard", 0, 0, 0, 0);
    Theme::ApplyCard(editorCard, Theme::kControlRadius);
    editorCard->SetPadding(1.0f);   // the strip's fill stays inside the frame
    editorCard->layout.SetFlexColumn()
                      .SetFlexGap(0)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    {
        ContainerStyle style;
        style.autoShowScrollbars = false;
        editorCard->SetContainerStyle(style);
    }
    root_->AddChild(editorCard);
    editorCard->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // Under the strip: the text and, when the attachments are shown at the
    // right, their column beside it - inside the frame, so the toolbar keeps
    // the whole width.
    bodyRow_ = CreateContainer("cBodyRow", 0, 0, 0, 0);
    bodyRow_->layout.SetFlexRow()
                    .SetFlexGap(0)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    {
        ContainerStyle style;
        style.autoShowScrollbars = false;
        bodyRow_->SetContainerStyle(style);
    }

    // The formatting toolbar, with Plain text | Formatted at its right end.
    // The tools act on the rich editor, and only while the body is formatted.
    FormatBar::Options barOptions;
    barOptions.idPrefix = "c";
    barOptions.dialogParent = parent_;
    barOptions.quoteTools = true;
    barOptions.singleRow = true;   // the window is opened wide enough (kPreferredWidth)
    // Asked on every click, and again when a Link… or Picture… dialog
    // answers - by then the window may be closed and this view gone.
    barOptions.editor = [weak = weak_from_this()]() -> UltraCanvasRichTextEdit* {
        auto self = weak.lock();
        return self && self->formatted_ ? self->rich_.get() : nullptr;
    };
    formatBar_ = FormatBar::Build(barOptions);
    mode_ = CreateSegmentedControl("cMode", 0, 0, 200, Theme::kControlHeight);
    Theme::StyleSegmented(mode_);
    {
        auto style = mode_->GetStyle();
        style.iconAsMask = true;
        style.iconSize = Theme::kButtonIcon;
        mode_->SetStyle(style);
    }
    mode_->AddSegment(Tr("Plain text"), Theme::MailIcon("plain-text"));
    mode_->AddSegment(Tr("Formatted"), Theme::MailIcon("formatted"));
    Theme::FitToLabel(mode_, 200);
    mode_->SetTooltip(Tr("Plain text, or formatted text (sent as HTML with a plain-text version)"));
    mode_->onSegmentSelected = [this](int segment) {
        if (!switchingMode_) SetFormatted(segment == 1);
    };
    formatBar_.paragraphRow->AddChild(mode_);
    editorCard->AddChild(formatBar_.root);
    formatBar_.root->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    editorCard->AddChild(Theme::MakeDivider("cRule"));
    editorCard->AddChild(bodyRow_);
    bodyRow_->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // The body takes whatever height the fields and the toolbars leave. Both
    // editors exist; the mode decides which one shows and holds the message.
    body_ = std::make_shared<UltraCanvasTextArea>("cBody", 0, 0, 0, 0);
    body_->SetEditingMode(TextAreaEditingMode::PlainText);
    body_->SetWordWrap(true);
    Theme::StyleTextArea(body_, /*bordered=*/false);
    body_->SetText(draft_.body);
    bodyRow_->AddChild(body_);
    body_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    rich_ = CreateRichTextEdit("cRich", 0, 0, 0, 0);
    // The formatted body is the message's white page in either look (as the
    // reading pane shows it), at the plain body's size, framed by the card.
    Theme::StyleMessagePaper<RichTextEditStyle>(rich_, Theme::SizeBody() + 1.0f, /*drawBorder=*/false);
    // A mail names fonts the sender has (Calibri, Arial ...) and draws fine
    // in a substitute: no notice over the text being written.
    rich_->SetShowFontNotice(false);
    rich_->SetDocument(draft_.richBody ? draft_.richBody : PlainBodyToRichDocument(""));
    rich_->GetEditor().SetCaret(RichDocPosition(0, 0));  // the empty line above the quote
    // Font and Size follow the text at the cursor.
    auto syncBar = [weak = weak_from_this()]() {
        if (auto self = weak.lock(); self && self->rich_)
            self->formatBar_.Sync(self->rich_->GetFormatState());
    };
    rich_->onSelectionChanged = syncBar;
    rich_->onDocumentChanged  = syncBar;
    formatBar_.Sync(rich_->GetFormatState());
    bodyRow_->AddChild(rich_);
    rich_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    formatted_ = draft_.richBody != nullptr;
    spelling_ = std::make_shared<ComposeSpelling>();
    spelling_->SetFormatted(formatted_);
    spelling_->Attach(body_, rich_, spellBtn, parent_);
    spelling_->CheckSubject(subject_);
    ShowMode();

    // Attachment chips under the body, or in a column at its right
    // (Settings > Reading > Attachments); shown only while there is something
    // to show (forwards carry the original's attachments).
    attachWrap_ = CreateContainer("cAttachWrap", 0, 0, 0, kAttachRowHeight);
    attachWrap_->AddChild(attachments_.Build());
    PlaceAttachments();
    RefreshAttachments();

    MarkSaved();   // what is written from here on is a change
    return root_;
}

void ComposeView::SetAttachmentsRight(bool right) {
    if (right == attachmentsRight_) return;
    attachmentsRight_ = right;
    PlaceAttachments();
}

void ComposeView::PlaceAttachments() {
    if (!attachWrap_ || !root_ || !bodyRow_) return;
    if (UltraCanvasContainer* holder = attachWrap_->GetParentContainer())
        holder->RemoveChild(attachWrap_);
    attachments_.SetVertical(attachmentsRight_);
    ContainerStyle style;
    style.autoShowScrollbars = attachmentsRight_;   // a long column scrolls
    style.autoShowHorizontalScrollbar = false;
    attachWrap_->SetContainerStyle(style);
    if (attachmentsRight_) {
        // A tinted column, set off from the text by a line.
        Theme::SetFill(attachWrap_, Theme::Sidebar);
        Theme::Follow(attachWrap_, "frame", [](UltraCanvasContainer& w) {
            w.SetBorderLeft(1.0f, Theme::Divider());
        });
        attachWrap_->size.width  = CSSLayout::Dimension::Px(AttachmentStrip::ColumnWidth() + 1.0f);
        attachWrap_->size.height = CSSLayout::Dimension::Auto();
        attachWrap_->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                               .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        bodyRow_->AddChild(attachWrap_);
    } else {
        Theme::Follow(attachWrap_, "fill", [](UltraCanvasContainer& w) {
            w.SetBackgroundColor(Colors::Transparent);
        });
        Theme::Follow(attachWrap_, "frame", [](UltraCanvasContainer& w) {
            w.SetBorderLeft(0.0f, Colors::Transparent);
        });
        attachWrap_->size.width  = CSSLayout::Dimension::Auto();
        attachWrap_->size.height = CSSLayout::Dimension::Px(kAttachRowHeight);
        attachWrap_->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                               .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        root_->AddChild(attachWrap_);   // under the editor card, the last row
    }
    attachWrap_->SetVisible(!draft_.attachments.empty());
    root_->InvalidateLayout();
    root_->RequestRedraw();
}

void ComposeView::Resize(float width, float height) {
    if (!root_) return;
    root_->SetElementSize(Size2Df(width, height));
    Theme::FitCaptions(captions_, kLabelWidth);   // in its window now, so its texts can be measured
}

void ComposeView::RefreshAttachments() {
    attachments_.SetAttachments(draft_.attachments);
    if (attachWrap_) attachWrap_->SetVisible(!draft_.attachments.empty());
}

bool ComposeView::AttachFile(const std::string& path) {
    std::ifstream is(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    if (!is) return false;
    Attachment a;
    a.filename  = PathToUtf8(PathFromUtf8(path).filename());
    a.mediaType = GuessMediaType(a.filename);
    a.data.assign(std::istreambuf_iterator<char>(is), std::istreambuf_iterator<char>());
    draft_.attachments.push_back(std::move(a));
    RefreshAttachments();
    return true;
}

void ComposeView::ShowMode() {
    if (body_) body_->SetVisible(!formatted_);
    if (rich_) rich_->SetVisible(formatted_);
    formatBar_.SetToolsVisible(formatted_);
    if (spelling_) spelling_->SetFormatted(formatted_);
    if (mode_) {
        switchingMode_ = true;
        mode_->SetSelectedIndex(formatted_ ? 1 : 0);
        switchingMode_ = false;
    }
}

void ComposeView::SwitchToPlain() {
    if (!body_ || !rich_) return;
    body_->SetText(rich_->GetPlainText());
    formatted_ = false;
    ShowMode();
    body_->SetFocus(true);
}

void ComposeView::SetFormatted(bool formatted, bool ask) {
    if (!body_ || !rich_) return;
    if (formatted == formatted_) { ShowMode(); return; }

    if (formatted) {
        // Another way to write the same message is no change to it. What is
        // formatted from here on is one.
        const bool untouched = !HasUnsavedChanges();
        // The text as it is, "> " quotes as quote bars; written on at the top.
        rich_->SetDocument(PlainBodyToRichDocument(body_->GetText()));
        rich_->GetEditor().SetCaret(RichDocPosition(0, 0));
        formatted_ = true;
        if (untouched) MarkSaved();
        ShowMode();
        rich_->SetFocus(true);
        return;
    }

    const auto& doc = rich_->GetDocument();
    const std::string text = rich_->GetPlainText();
    const bool something = (doc && !doc->media.empty())
                        || text.find_first_not_of(" \t\r\n") != std::string::npos;
    if (!ask || !something) { SwitchToPlain(); return; }
    UltraCanvasDialogManager::ShowConfirmation(
        Tr("Send this message as plain text? Its formatting, links and pictures are removed."),
        Tr("Plain text"),
        [weak = weak_from_this()](bool confirmed) {
            auto self = weak.lock();
            if (!self) return;   // the window closed while the question was open
            if (confirmed) self->SwitchToPlain();
            else self->ShowMode();   // stays formatted: the switch goes back
        },
        parent_);
}

void ComposeView::InsertLink(const std::string& name, const std::string& url, int64_t expiresAt) {
    // In front of the address, which can be some hundred characters long. The
    // month as a word: whoever reads this may write their dates another way.
    const std::string label = expiresAt <= 0 ? name
        : TrF("{0} (link works until {1})", name,
              UltraLocalisation::FormatDateTime(static_cast<std::time_t>(expiresAt),
                                                UltraLocalisation::DateStyle::Long));
    if (formatted_ && rich_) {
        // At the caret, the address as a link.
        rich_->InsertText(label + ": ");
        UCRichDocumentEditor& editor = rich_->GetEditor();
        const RichDocPosition start = editor.GetCaret();
        rich_->InsertText(url);
        editor.SetSelection(start, editor.GetCaret());
        rich_->SetLink(url);
        editor.SetCaret(editor.GetSelectionRange().end);
        rich_->InvalidateDocument();
        return;
    }
    if (!body_) return;
    std::string text = body_->GetText();
    if (!text.empty() && text.back() != '\n') text += "\n";
    text += "\n" + label + ": " + url + "\n";
    body_->SetText(text);
}

void ComposeView::ChooseFileToAttach() {
    FileDialogOptions options;
    options.title = Tr("Attach file");
    options.parentWindow = parent_;
    UltraCanvasFileLoader::OpenFileDialog(
        options, [weak = weak_from_this()](DialogResult result, const std::string& path) {
            auto self = weak.lock();
            if (!self || result != DialogResult::OK || path.empty()) return;
            if (!self->AttachFile(path))
                UltraCanvasDialogManager::ShowError(TrF("Could not read {0}", path), Tr("Attach file"),
                                                    nullptr, self->parent_);
        });
}

void ComposeView::ChooseCloudLink() {
    if (!cloud_) {
        UltraCanvasDialogManager::ShowInformation(
            Tr("Cloud storage is not set up in this application."), Tr("Attach cloud link"),
            nullptr, parent_);
        return;
    }
    // The shared form: an upload or a sign-in the picker starts holds the
    // service until it ends, even after this window has closed.
    UltraCloud::ShowCloudLinkPicker(parent_, cloud_,
        [weak = weak_from_this()](const UltraCloud::CloudLinkPick& pick) {
            if (auto self = weak.lock())
                self->InsertLink(pick.entry.name, pick.link.url, pick.link.expiresAt);
        });
}

void ComposeView::ShowRecipientMenu(const std::shared_ptr<UltraCanvasAutoComplete>& field,
                                    const std::string& address, const UCEvent& event) {
    if (!parent_ || address.empty()) return;
    if (!editRecipientContact && !deleteRecipientAddress && !markRecipientSpam) return;
    // Once the address book or the blocked list changed: the field takes the
    // keyboard back and shows what it now suggests. Weak: the answer can come
    // after the window closed.
    std::weak_ptr<UltraCanvasAutoComplete> weakField = field;
    auto done = [weakField]() {
        if (auto f = weakField.lock()) {
            f->SetFocus(true);
            f->RefreshSuggestions();
        }
    };
    recipientMenu_ = std::make_shared<UltraCanvasMenu>("cRecipientMenu", 0, 0, 190, 0);
    recipientMenu_->SetMenuType(MenuType::PopupMenu);
    if (editRecipientContact) {
        recipientMenu_->AddItem(MenuItemData::Action(Tr("Edit contact…"), [this, address, done]() {
            editRecipientContact(address, done);
        }));
    }
    if (deleteRecipientAddress) {
        recipientMenu_->AddItem(MenuItemData::Action(Tr("Delete address"), [this, address, done]() {
            deleteRecipientAddress(address, done);
        }));
    }
    if (markRecipientSpam) {
        recipientMenu_->AddItem(MenuItemData::Separator());
        recipientMenu_->AddItem(MenuItemData::Action(Tr("Set as SPAM"), [this, address, done]() {
            markRecipientSpam(address, done);
        }));
    }
    PopupElementSettings settings;
    recipientMenu_->OpenMenu(event.pointerWindow, *parent_, settings);
}

ComposeView::State ComposeView::CurrentState() const {
    const Draft d = CollectDraft();
    State state;
    for (const auto* list : { &d.to, &d.cc, &d.bcc }) state.fields += Join(*list) + "\n";
    state.fields += d.subject + "\n" + d.secureMethod + (d.sign ? "s" : "") + (d.encrypt ? "e" : "") + "\n";
    for (const Attachment& a : d.attachments)
        state.fields += a.filename + ":" + std::to_string(a.data.size()) + "\n";
    state.formatted = d.bodyIsHtml;
    state.body = d.body;
    state.plainBody = d.bodyIsHtml ? d.textBody : d.body;
    return state;
}

bool ComposeView::HasUnsavedChanges() const {
    return root_ && !(CurrentState() == saved_);
}

void ComposeView::CloseWithoutAsking() {
    if (!parent_) return;
    closeConfirmed_ = true;
    // Kept open by something else: the next close asks again.
    if (!parent_->Close()) closeConfirmed_ = false;
}

bool ComposeView::AllowClose() {
    if (closeConfirmed_ || !onSaveDraft) return true;
    if (closeQuestionOpen_) return false;   // asked already, not answered yet
    if (!HasUnsavedChanges()) return true;

    DialogConfig cfg;
    cfg.title = Tr("Save draft");
    cfg.dialogType = DialogType::Question;
    cfg.message = Tr("Save this email into the Draft folder?");
    cfg.details = !closeHint_.empty() ? closeHint_
                                      : Tr("It is kept on this computer. Open it in the Drafts folder to "
                                           "go on writing.");
    cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
    cfg.width = 460;
    cfg.height = 180;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) return true;
    dialog->AddCustomButton(Tr("Yes"), DialogResult::Yes, DialogButtonRole::Default);
    dialog->AddCustomButton(Tr("No"), DialogResult::No, DialogButtonRole::Normal);
    dialog->onResult = [weak = weak_from_this()](DialogResult result) {
        auto self = weak.lock();
        if (!self) return;
        self->closeQuestionOpen_ = false;
        // Escape, or the question's own close box: back to writing.
        if (result != DialogResult::Yes && result != DialogResult::No) return;
        if (result == DialogResult::Yes) {
            if (!self->onSaveDraft || !self->onSaveDraft(self->CollectDraft())) return;
            self->MarkSaved();
        }
        // Once the question has finished closing - not from inside it.
        auto close = [weak]() { if (auto view = weak.lock()) view->CloseWithoutAsking(); };
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(close);
        else close();
    };
    closeQuestionOpen_ = true;
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, parent_);
    return false;
}

Draft ComposeView::CollectDraft() const {
    Draft d = draft_;   // keep from/identity, in-reply-to, references, attachments
    if (to_)      d.to = Split(to_->GetText());
    if (cc_)      d.cc = Split(cc_->GetText());
    if (bcc_)     d.bcc = bccRow_ && bccRow_->IsVisible() ? Split(bcc_->GetText())
                                                       : std::vector<std::string>();
    if (subject_) d.subject = subject_->GetText();
    d.secureMethod.clear();
    d.sign = d.encrypt = false;
    if (secureMethod_ && secureMethod_->GetSelectedIndex() > 0) {
        d.sign = signBox_ && signBox_->IsChecked();
        d.encrypt = encryptBox_ && encryptBox_->IsChecked();
        if (d.sign || d.encrypt) d.secureMethod = secureMethod_->GetSegmentText(secureMethod_->GetSelectedIndex());
    }
    if (formatted_ && rich_) {
        // The edited document goes out as HTML with a plain-text version.
        d.richBody = rich_->GetDocument();
        RenderRichBody(d);
    } else {
        // Plain text - also a formatted draft switched to plain text.
        d.body = body_ ? body_->GetText() : std::string();
        d.richBody.reset();
        d.bodyIsHtml = false;
        d.textBody.clear();
        d.inlineParts.clear();
    }
    return d;
}

} // namespace UltraMail

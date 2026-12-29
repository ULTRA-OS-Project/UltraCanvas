// Apps/UltraMail/ui/UltraMailSignatureDialog.cpp
// Version: 0.6.0 - every text goes through Tr; captions as wide as their widest word
// Version: 0.5.0 - the HTML editor is the message's white page in either look (Theme::StyleMessagePaper)
// Version: 0.4.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.3.0 - a header with the signature icon; the HTML editor's tools
//                  and page share one framed card; HTML source / Design and
//                  Save carry icons
// Version: 0.2.1 - the editor shows no missing-fonts notice, as in the composer
// Version: 0.2.0 - the formatting tools moved to UltraMailFormatBar (shared with
//                  the compose window)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailSignatureDialog.h"

#include "UltraMailFormatBar.h"
#include "UltraMailTheme.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTextArea.h"

#include "UltraCanvasRichDocument.h"
#include "UltraMailSignature.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace UltraMail {

namespace {

constexpr float kLabelWidth  = 70.0f;

// Segment order of the kind switch.
constexpr int kSegmentNone = 0;
constexpr int kSegmentText = 1;
constexpr int kSegmentHtml = 2;

int SegmentFor(SignatureKind kind) {
    switch (kind) {
        case SignatureKind::Text: return kSegmentText;
        case SignatureKind::Html: return kSegmentHtml;
        case SignatureKind::Off: break;
    }
    return kSegmentNone;
}

SignatureKind KindAt(int segment) {
    return segment == kSegmentText ? SignatureKind::Text
         : segment == kSegmentHtml ? SignatureKind::Html
                                   : SignatureKind::Off;
}

// The controls the callbacks work on. Raw pointers: the dialog owns every
// element, and a callback stored on an element must not own it back (or a
// container above it) - see AGENTS.md. Every callback runs while the dialog,
// and so every element, is alive.
struct EditorState {
    UltraCanvasSegmentedControl* kind      = nullptr;
    UltraCanvasLabel*            noneNote  = nullptr;
    UltraCanvasTextArea*         text      = nullptr;
    UltraCanvasContainer*        htmlPane  = nullptr;
    UltraCanvasContainer*        formatRows = nullptr;
    UltraCanvasContainer*        formatRule = nullptr;   // under the tools
    UltraCanvasRichTextEdit*     rich      = nullptr;
    UltraCanvasTextArea*         source    = nullptr;
    UltraCanvasButton*           sourceBtn = nullptr;
    UltraCanvasCheckbox*         onReplies = nullptr;
    UltraCanvasLabel*            hint      = nullptr;
    bool                         sourceMode = false;
};

void ShowKind(EditorState& s, int segment) {
    s.noneNote->SetVisible(segment == kSegmentNone);
    s.text->SetVisible(segment == kSegmentText);
    s.htmlPane->SetVisible(segment == kSegmentHtml);
    s.onReplies->SetVisible(segment != kSegmentNone);
    s.hint->SetText(segment == kSegmentHtml
        ? Tr("An HTML signature makes the messages it is added to formatted (HTML) "
             "messages, with a plain-text version for programs that show no HTML.")
        : segment == kSegmentText
        ? Tr("The signature is put below a \"-- \" line, which mail programs "
             "recognise as the start of a signature.")
        : std::string());
    // Switching to HTML with nothing designed yet starts from the plain text.
    if (segment == kSegmentHtml && !s.sourceMode
        && SignatureHtmlFrom(*s.rich->GetDocument()).empty()) {
        const std::string plain = s.text->GetText();
        if (plain.find_first_not_of(" \t\r\n") != std::string::npos) {
            auto doc = PlainBodyToRichDocument(plain);
            // PlainBodyToRichDocument keeps the first line on its own; a
            // signature has no line to write on, so none is left empty.
            if (!doc->blocks.empty() && doc->blocks.front().runs.empty())
                doc->blocks.erase(doc->blocks.begin());
            if (doc->blocks.empty()) doc->blocks.push_back(RichDocBlock{});
            s.rich->SetDocument(doc);
        }
    }
    if (segment == kSegmentText) s.text->SetFocus(true);
    if (segment == kSegmentHtml) (s.sourceMode ? static_cast<UltraCanvasUIElement*>(s.source)
                                               : s.rich)->SetFocus(true);
}

// WYSIWYG <-> HTML source. The source is what the editor would store; going
// back reads it into the editor (what the model cannot hold is dropped).
void SetSourceMode(EditorState& s, bool on) {
    if (on == s.sourceMode) return;
    if (on) {
        s.source->SetText(SignatureHtmlFrom(*s.rich->GetDocument()));
    } else {
        s.rich->SetDocument(SignatureDocument(s.source->GetText()));
    }
    s.sourceMode = on;
    s.rich->SetVisible(!on);
    s.source->SetVisible(on);
    s.formatRows->SetVisible(!on);
    s.formatRule->SetVisible(!on);
    s.sourceBtn->SetText(on ? TrC("signature", "Design") : Tr("HTML source"));
    s.sourceBtn->SetIcon(Theme::MailIcon(on ? "edit" : "code"));
    s.sourceBtn->SetTooltip(on ? Tr("Back to the editor")
                               : Tr("Write or paste the signature as HTML"));
    (on ? static_cast<UltraCanvasUIElement*>(s.source) : s.rich)->SetFocus(true);
}

Signature Collect(const EditorState& s) {
    Signature out;
    out.kind = KindAt(s.kind->GetSelectedIndex());
    out.text = s.text->GetText();
    out.html = s.sourceMode ? SignatureHtmlFrom(*SignatureDocument(s.source->GetText()))
                            : SignatureHtmlFrom(*s.rich->GetDocument());
    out.onReplies = s.onReplies->IsChecked();
    return out;
}

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, float gap = 4.0f) {
    auto row = CreateContainer(id, 0, 0, 0, Theme::kControlHeight);
    row->layout.SetFlexRow()
               .SetFlexGap(gap)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    ContainerStyle style;
    style.autoShowScrollbars = false;
    row->SetContainerStyle(style);
    return row;
}

} // namespace

void SignatureDialog::Show(UltraCanvasWindowBase* parent, const std::string& email,
                           const Signature& current,
                           std::function<void(const Signature&)> onSave) {
    DialogConfig config;
    config.title      = TrF("Signature for {0}", email);
    config.width      = 720;
    config.height     = 600;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    UltraCanvasModalDialog* dlg = dialog.get();   // no shared_ptr in element callbacks
    dialog->layout.SetFlexColumn()
                  .SetFlexGap(Theme::kGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(20);
    Theme::SetFill(dialog, Theme::CardBackground);

    auto state = std::make_shared<EditorState>();

    auto header = Theme::MakeDialogHeader("sigHeader", "signature", Tr("Signature"),
        TrF("Added below what you write in new messages from {0}.", email), 18.0f);
    dialog->AddChild(header);
    Theme::FitDialogHeader(header, config.width - 40.0f);   // the editor below gives the room

    // ----- Kind: None | Plain text | HTML -----
    auto kindRow = MakeRow("sigKindRow", Theme::kInnerGap);
    auto kindLabel = Theme::MakeLine("sigKindLbl", Tr("Signature"), Theme::kControlHeight,
                                     Theme::SizeBody(), Theme::TextSecondary);
    kindRow->AddChild(kindLabel);
    auto kind = CreateSegmentedControl("sigKind", 0, 0, 270, Theme::kControlHeight);
    Theme::StyleSegmented(kind);
    kind->AddSegment(TrC("signature", "None"));
    kind->AddSegment(Tr("Plain text"));
    kind->AddSegment("HTML");
    Theme::FitToLabel(kind, 270);
    kindRow->AddChild(kind);
    dialog->AddChild(kindRow);
    Theme::FitCaptions({ kindLabel }, kLabelWidth);
    state->kind = kind.get();

    // ----- The editors: one visible at a time, taking the spare height -----
    auto noneNote = Theme::MakeLine("sigNone",
        Tr("No signature is added to messages from this account."),
        Theme::kControlHeight, Theme::SizeBody(), Theme::TextMuted);
    dialog->AddChild(noneNote);
    state->noneNote = noneNote.get();

    auto text = std::make_shared<UltraCanvasTextArea>("sigText", 0, 0, 0, 0);
    text->SetEditingMode(TextAreaEditingMode::PlainText);
    text->SetWordWrap(true);
    Theme::StyleTextArea(text);
    Theme::SetFrame(text, 1.0f, Theme::CardBorder);   // framed like the HTML editor
    text->SetPlaceholder(Tr("Erika Example\nSales, ACME Ltd.\n+49 30 1234567"));
    text->SetText(current.text);
    dialog->AddChild(text);
    text->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    state->text = text.get();

    // The HTML editor: the formatting strip on top of the page, in one frame
    // (as in the compose window).
    auto htmlPane = CreateContainer("sigHtmlPane", 0, 0, 0, 0);
    Theme::ApplyCard(htmlPane, Theme::kControlRadius);
    htmlPane->SetPadding(1.0f);
    htmlPane->layout.SetFlexColumn()
                    .SetFlexGap(0)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    {
        ContainerStyle style;
        style.autoShowScrollbars = false;
        htmlPane->SetContainerStyle(style);
    }
    state->htmlPane = htmlPane.get();

    // The formatting tools (shared with the compose window). The editor is
    // looked up through the dialog: once it has closed, a Link… or Picture…
    // answer that arrives late finds nothing to change.
    std::weak_ptr<UltraCanvasModalDialog> weak = dialog;
    FormatBar::Options barOptions;
    barOptions.idPrefix = "sig";
    barOptions.dialogParent = dlg;
    barOptions.editor = [state, weak]() -> UltraCanvasRichTextEdit* {
        return weak.lock() ? state->rich : nullptr;
    };
    FormatBar bar = FormatBar::Build(barOptions);
    htmlPane->AddChild(bar.root);
    bar.root->layoutItem.SetFlexShrink(0);
    auto barRule = Theme::MakeDivider("sigBarRule");
    htmlPane->AddChild(barRule);
    state->formatRows = bar.root.get();
    state->formatRule = barRule.get();

    auto rich = CreateRichTextEdit("sigRich", 0, 0, 0, 0);
    // As the composer: the message's white page, the card is the frame.
    Theme::StyleMessagePaper<RichTextEditStyle>(rich, Theme::SizeBody() + 1.0f, /*drawBorder=*/false);
    rich->SetShowFontNotice(false);   // as the composer
    rich->SetDocument(SignatureDocument(current.html));
    htmlPane->AddChild(rich);
    rich->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    state->rich = rich.get();

    auto source = std::make_shared<UltraCanvasTextArea>("sigSource", 0, 0, 0, 0);
    source->SetEditingMode(TextAreaEditingMode::PlainText);
    source->SetWordWrap(true);
    Theme::StyleTextArea(source, /*bordered=*/false);   // the card is the frame
    // Coloured as HTML, as the mail source viewer is.
    source->SetHighlightSyntax(true);
    source->SetProgrammingLanguage("HTML");
    source->SetPlaceholder("<p><b>Erika Example</b><br>Sales, ACME Ltd.</p>");
    source->SetVisible(false);
    htmlPane->AddChild(source);
    source->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    state->source = source.get();

    dialog->AddChild(htmlPane);
    htmlPane->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // ----- Where it goes -----
    auto onReplies = std::make_shared<UltraCanvasCheckbox>(
        "sigOnReplies", 0, 0, 400, Theme::kControlHeight,
        Tr("Add the signature to replies and forwards too"));
    onReplies->SetFontSize(Theme::SizeBody());
    Theme::FitToLabel(onReplies, 400);
    onReplies->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    onReplies->SetChecked(current.onReplies);
    dialog->AddChild(onReplies);
    state->onReplies = onReplies.get();

    auto hint = Theme::MakeLine("sigHint", "", 2 * Theme::kControlHeight,
                                Theme::SizeBody(), Theme::TextSecondary);
    hint->SetWrap(TextWrap::WrapWord);
    dialog->AddChild(hint);
    state->hint = hint.get();

    // ----- Buttons: the source switch on the left, Cancel / Save right -----
    auto buttonRow = MakeRow("sigButtons", Theme::kInnerGap);
    buttonRow->SetElementSize(Size2Df(0, Theme::kToolbarHeight));
    auto sourceBtn = CreateButton("sigSourceBtn", 0, 0, 110, Theme::kControlHeight, Tr("HTML source"));
    Theme::FitToLabel(sourceBtn, 110);
    Theme::StyleSecondary(sourceBtn);
    Theme::SetButtonIcon(sourceBtn, "code");
    sourceBtn->SetTooltip(Tr("Write or paste the signature as HTML"));
    sourceBtn->onClick = [state]() { SetSourceMode(*state, !state->sourceMode); };
    buttonRow->AddChild(sourceBtn);
    state->sourceBtn = sourceBtn.get();

    buttonRow->AddStretchSpacer(1);
    auto cancelBtn = CreateButton("sigCancel", 0, 0, 90, Theme::kControlHeight, Tr("Cancel"));
    Theme::FitToLabel(cancelBtn, 90);
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttonRow->AddChild(cancelBtn);

    auto result = std::make_shared<Signature>(current);
    auto saveBtn = CreateButton("sigSave", 0, 0, 90, Theme::kControlHeight, Tr("Save"));
    Theme::FitToLabel(saveBtn, 90);
    Theme::StylePrimary(saveBtn);
    Theme::SetButtonIcon(saveBtn, "check");
    saveBtn->onClick = [dlg, state, result]() {
        *result = Collect(*state);
        dlg->CloseDialog(DialogResult::OK);
    };
    buttonRow->AddChild(saveBtn);
    dialog->AddChild(buttonRow);
    // Stretched by name: the row was sized (0 x toolbar height) above, and an
    // explicit width keeps the column from stretching it - at width 0 its
    // buttons, Save among them, were never drawn.
    buttonRow->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // The source switch belongs to the HTML editor only.
    kind->onSegmentSelected = [state](int segment) {
        state->sourceBtn->SetVisible(segment == kSegmentHtml);
        ShowKind(*state, segment);
    };
    const int initial = SegmentFor(current.kind);
    kind->SetSelectedIndex(initial);
    state->sourceBtn->SetVisible(initial == kSegmentHtml);
    ShowKind(*state, initial);

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [result, onSave](DialogResult res) {
            if (res == DialogResult::OK && onSave) onSave(*result);
        },
        parent);
}

} // namespace UltraMail

// dialogs/UltraCanvasCSVExportDialog.cpp
// Implementation of the CSV/TSV "Text Export" options dialog.
// Version: 1.1.0 - its texts go through Tr (the separators Tab and Space as TrC("separator", ...):
//                  the characters, not a document tab or a coordinate space); captions and
//                  checkboxes as wide as their text, their rows wrapping where they do not fit
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasCSVExportDialog.h"
#include "CSSLayout/CSSLayout.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <utility>

namespace UltraCanvas {

// ---------------------------------------------------------------------------
// Initialisation
// ---------------------------------------------------------------------------

void UltraCanvasCSVExportDialog::Initialize(UltraCanvasSpreadsheet* source,
                                            const CSVExportOptions& initial) {
    source_ = source;

    DialogConfig config;
    config.title = Tr("Text Export");
    config.width = 620;
    config.height = 560;
    config.resizable = true;
    config.buttons = DialogButtons::NoButtons;  // custom Export/Cancel below
    // Custom type: skip the built-in icon/message/footer layout so its
    // grow-section can't compete with our own flex content.
    config.dialogType = DialogType::Custom;

    CreateDialog(config);
    BuildLayout();
    WireCallbacks();

    ApplyOptionsToControls(initial);
    RefreshPreview();
}

void UltraCanvasCSVExportDialog::BuildLayout() {
    layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    layout.SetFlexGap(10);
    SetPadding(16);

    contentSection = std::make_shared<UltraCanvasContainer>("CSVExportContent", 0, 0, 588, 460);
    contentSection->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    contentSection->layout.SetFlexGap(8);

    auto makeLabel = [](const std::string& id, const std::string& text, int w, bool bold) {
        auto l = std::make_shared<UltraCanvasLabel>(id, 0, 0, (float)w, 22);
        l->SetText(text);
        l->SetFontSize(11);
        if (bold) l->SetFontWeight(FontWeight::Bold);
        // As wide as its text, never narrower than the caption column it was
        // laid out at, so a translated caption is not clipped
        l->size.width = CSSLayout::Dimension::Auto();
        CSSLayout::BoxConstraints limits = l->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(static_cast<float>(w));
        l->boxConstraints = limits;
        l->layoutItem.SetFlexShrink(0);
        return l;
    };

    // ===== Export (charset) =====
    contentSection->AddChild(makeLabel("lblExport", Tr("Export"), 200, true));

    auto charsetRow = std::make_shared<UltraCanvasContainer>("ExpCharsetRow", 0, 0, 588, 28);
    charsetRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    charsetRow->layout.SetFlexGap(8);
    charsetRow->AddChild(makeLabel("lblExpCharset", Tr("Character set:"), 110, false));
    encodingDropdown_ = std::make_shared<UltraCanvasDropdown>("ExpEncodingDD", 0, 0, 240, 24);
    encodingDropdown_->AddItem(Tr("Unicode (UTF-8)"), "utf8");
    encodingDropdown_->AddItem(Tr("Western Europe (ISO-8859-1)"), "latin1");
    encodingDropdown_->AddItem(Tr("Western Europe (Windows-1252)"), "cp1252");
    encodingDropdown_->AddItem(Tr("Unicode (UTF-16)"), "utf16");
    charsetRow->AddChild(encodingDropdown_);
    contentSection->AddChild(charsetRow);

    // ===== Field options =====
    contentSection->AddChild(makeLabel("lblExpField", Tr("Field options"), 300, true));

    auto sepRow = std::make_shared<UltraCanvasContainer>("ExpSepRow", 0, 0, 588, 28);
    sepRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    sepRow->layout.SetFlexGap(8);
    sepRow->AddChild(makeLabel("lblExpSep", Tr("Field separator:"), 110, false));
    separatorDropdown_ = std::make_shared<UltraCanvasDropdown>("ExpSepDD", 0, 0, 160, 24);
    separatorDropdown_->AddItem(Tr("Comma  ,"), ",");
    separatorDropdown_->AddItem(Tr("Semicolon  ;"), ";");
    separatorDropdown_->AddItem(TrC("separator", "Tab"), "\t");
    separatorDropdown_->AddItem(TrC("separator", "Space"), " ");
    separatorDropdown_->AddItem(TrC("separator", "Other"), "other");
    sepRow->AddChild(separatorDropdown_);
    otherSepInput_ = std::make_shared<UltraCanvasTextInput>("ExpOtherSep", 0, 0, 40, 24);
    otherSepInput_->SetShowValidationState(false);
    sepRow->AddChild(otherSepInput_);
    contentSection->AddChild(sepRow);

    auto delimRow = std::make_shared<UltraCanvasContainer>("ExpDelimRow", 0, 0, 588, 28);
    delimRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    delimRow->layout.SetFlexGap(8);
    delimRow->AddChild(makeLabel("lblExpDelim", Tr("Text delimiter:"), 110, false));
    textDelimDropdown_ = std::make_shared<UltraCanvasDropdown>("ExpTextDelimDD", 0, 0, 90, 24);
    textDelimDropdown_->AddItem("\"", "\"");
    textDelimDropdown_->AddItem("'", "'");
    textDelimDropdown_->AddItem(Tr("(none)"), "");
    delimRow->AddChild(textDelimDropdown_);
    contentSection->AddChild(delimRow);

    auto endRow = std::make_shared<UltraCanvasContainer>("ExpEndRow", 0, 0, 588, 28);
    endRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    endRow->layout.SetFlexGap(8);
    endRow->AddChild(makeLabel("lblExpEnd", Tr("Line ending:"), 110, false));
    lineEndingDropdown_ = std::make_shared<UltraCanvasDropdown>("ExpEndDD", 0, 0, 200, 24);
    lineEndingDropdown_->AddItem(Tr("Unix (LF)"), "lf");
    lineEndingDropdown_->AddItem(Tr("Windows (CRLF)"), "crlf");
    endRow->AddChild(lineEndingDropdown_);
    contentSection->AddChild(endRow);

    // ===== Other options =====
    contentSection->AddChild(makeLabel("lblExpOther", Tr("Other options"), 300, true));

    auto optRow = std::make_shared<UltraCanvasContainer>("ExpOptRow", 0, 0, 588, 24);
    // Wraps: two translated captions can need more than the row's width.
    optRow->size.height = CSSLayout::Dimension::Auto();
    optRow->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    optRow->layout.SetFlexGap(4, 16);
    optRow->layoutItem.SetFlexShrink(0);        // its second line, where it has one, stays
    quoteAllCheck_ = std::make_shared<UltraCanvasCheckbox>("ExpQuoteAll", 0, 0, 220, 20,
                                                           Tr("Quote all text cells"));
    quoteAllCheck_->SetFontSize(11);
    bomCheck_ = std::make_shared<UltraCanvasCheckbox>("ExpBom", 0, 0, 200, 20,
                                                      Tr("Write byte-order mark"));
    bomCheck_->SetFontSize(11);
    // As wide as their text, never narrower than laid out at, so a
    // translated label is not clipped
    const std::pair<std::shared_ptr<UltraCanvasCheckbox>, float> checks[] = {{quoteAllCheck_, 220.0f},
                                                                             {bomCheck_, 200.0f}};
    for (const auto& [check, laidOut] : checks) {
        check->size.width = CSSLayout::Dimension::Auto();
        CSSLayout::BoxConstraints limits = check->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(laidOut);
        check->boxConstraints = limits;
        check->layoutItem.SetFlexShrink(0);
    }
    optRow->AddChild(quoteAllCheck_);
    optRow->AddChild(bomCheck_);
    contentSection->AddChild(optRow);

    // ===== Preview =====
    contentSection->AddChild(makeLabel("lblExpPreview", Tr("Preview"), 300, true));
    previewText_ = std::make_shared<UltraCanvasTextArea>("ExpPreview", 0, 0, 588, 200);
    previewText_->SetReadOnly(true);
    previewText_->SetFontSize(11);
    previewText_->SetWordWrap(false);
    contentSection->AddChild(previewText_);

    AddChild(contentSection);

    // ===== Buttons =====
    buttonSection = std::make_shared<UltraCanvasContainer>("CSVExportButtons", 0, 0, 588, 36);
    buttonSection->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    buttonSection->layout.SetFlexGap(8);
    buttonSection->AddStretchSpacer(1);

    okButton_ = std::make_shared<UltraCanvasButton>("CSVExportOK", 0, 0, 110, 28);
    okButton_->SetText(Tr("Export"));
    cancelButton_ = std::make_shared<UltraCanvasButton>("CSVExportCancel", 0, 0, 110, 28);
    cancelButton_->SetText(Tr("Cancel"));

    buttonSection->AddChild(cancelButton_);
    buttonSection->AddChild(okButton_);
    AddChild(buttonSection);
}

void UltraCanvasCSVExportDialog::WireCallbacks() {
    auto refresh = [this]() { if (!building_) RefreshPreview(); };

    encodingDropdown_->onSelectionChanged   = [refresh](int, const DropdownItem&) { refresh(); };
    separatorDropdown_->onSelectionChanged  = [refresh](int, const DropdownItem&) { refresh(); };
    textDelimDropdown_->onSelectionChanged  = [refresh](int, const DropdownItem&) { refresh(); };
    lineEndingDropdown_->onSelectionChanged = [refresh](int, const DropdownItem&) { refresh(); };

    otherSepInput_->onTextChanged = [refresh](const std::string&) { refresh(); };

    auto onToggle = [refresh](CheckedState, CheckedState) { refresh(); };
    quoteAllCheck_->onStateChanged = onToggle;
    bomCheck_->onStateChanged      = onToggle;

    okButton_->onClick = [this]() {
        CSVExportOptions opt = BuildOptions();
        if (onAccept) onAccept(opt);
        CloseDialog(DialogResult::OK);
    };
    cancelButton_->onClick = [this]() {
        CloseDialog(DialogResult::Cancel);
    };
}

// ---------------------------------------------------------------------------
// Options <-> controls
// ---------------------------------------------------------------------------

void UltraCanvasCSVExportDialog::ApplyOptionsToControls(const CSVExportOptions& opt) {
    building_ = true;

    int encIndex = 0;
    switch (opt.encoding) {
        case CSVImportOptions::Encoding::Latin1:      encIndex = 1; break;
        case CSVImportOptions::Encoding::Windows1252: encIndex = 2; break;
        case CSVImportOptions::Encoding::UTF16LE:
        case CSVImportOptions::Encoding::UTF16BE:     encIndex = 3; break;
        default:                                      encIndex = 0; break;
    }
    encodingDropdown_->SetSelectedIndex(encIndex, false);

    int sepIndex;
    switch (opt.fieldSeparator) {
        case ',':  sepIndex = 0; break;
        case ';':  sepIndex = 1; break;
        case '\t': sepIndex = 2; break;
        case ' ':  sepIndex = 3; break;
        default:   sepIndex = 4; break;  // Other
    }
    separatorDropdown_->SetSelectedIndex(sepIndex, false);
    otherSepInput_->SetText(sepIndex == 4 ? std::string(1, opt.fieldSeparator) : std::string());

    int delimIndex = 2;  // (none)
    if (opt.textDelimiter == '"') delimIndex = 0;
    else if (opt.textDelimiter == '\'') delimIndex = 1;
    textDelimDropdown_->SetSelectedIndex(delimIndex, false);

    lineEndingDropdown_->SetSelectedIndex(
        opt.lineEnding == CSVExportOptions::LineEnding::CRLF ? 1 : 0, false);

    quoteAllCheck_->SetChecked(opt.quoteAllFields);
    bomCheck_->SetChecked(opt.writeBOM);

    building_ = false;
}

CSVExportOptions UltraCanvasCSVExportDialog::BuildOptions() const {
    CSVExportOptions opt;

    int enc = encodingDropdown_ ? encodingDropdown_->GetSelectedIndex() : 0;
    switch (enc) {
        case 1:  opt.encoding = CSVImportOptions::Encoding::Latin1; break;
        case 2:  opt.encoding = CSVImportOptions::Encoding::Windows1252; break;
        case 3:  opt.encoding = CSVImportOptions::Encoding::UTF16LE; break;
        default: opt.encoding = CSVImportOptions::Encoding::UTF8; break;
    }

    opt.fieldSeparator = ',';
    if (separatorDropdown_) {
        const DropdownItem* it = separatorDropdown_->GetSelectedItem();
        if (it) {
            if (it->value == "other") {
                std::string s = otherSepInput_ ? otherSepInput_->GetText() : std::string();
                opt.fieldSeparator = s.empty() ? ',' : s[0];
            } else if (!it->value.empty()) {
                opt.fieldSeparator = it->value[0];
            }
        }
    }

    opt.textDelimiter = '"';
    if (textDelimDropdown_) {
        const DropdownItem* it = textDelimDropdown_->GetSelectedItem();
        if (it) opt.textDelimiter = it->value.empty() ? 0 : it->value[0];
    }

    opt.lineEnding = (lineEndingDropdown_ && lineEndingDropdown_->GetSelectedIndex() == 1)
        ? CSVExportOptions::LineEnding::CRLF
        : CSVExportOptions::LineEnding::LF;

    opt.quoteAllFields = quoteAllCheck_ && quoteAllCheck_->IsChecked();
    opt.writeBOM       = bomCheck_ && bomCheck_->IsChecked();

    return opt;
}

void UltraCanvasCSVExportDialog::RefreshPreview() {
    if (!previewText_ || !source_) return;

    // Build the UTF-8 text (charset/BOM only affect the bytes on disk, not what
    // the user reads here). Cap it so a huge sheet stays responsive.
    std::string text = source_->ExportCSVToString(BuildOptions());
    const size_t kMaxPreview = 16 * 1024;
    if (text.size() > kMaxPreview) {
        text.resize(kMaxPreview);
        text += "\n";
        text += Tr("… (preview truncated)");
    }
    previewText_->SetText(text);
    previewText_->RequestRedraw();
}

// ---------------------------------------------------------------------------
// Factory
// ---------------------------------------------------------------------------

std::shared_ptr<UltraCanvasCSVExportDialog>
ShowCSVExportDialog(UltraCanvasSpreadsheet* source,
                    const CSVExportOptions& initial,
                    std::function<void(const CSVExportOptions&)> onAccept,
                    UltraCanvasWindowBase* parent) {
    auto dialog = std::make_shared<UltraCanvasCSVExportDialog>();
    dialog->Initialize(source, initial);
    dialog->onAccept = std::move(onAccept);
    dialog->ShowModal(parent);
    return dialog;
}

} // namespace UltraCanvas

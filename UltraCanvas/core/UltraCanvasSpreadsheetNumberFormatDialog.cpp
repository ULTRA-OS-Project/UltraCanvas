// core/UltraCanvasSpreadsheetNumberFormatDialog.cpp
// UltraCanvasSpreadsheet::ShowNumberFormatDialog: a number format of the
// person's own, as a format code (UltraCanvasSpreadsheetNumberFormat.h), with
// examples to start from and a preview that follows the typing.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSpreadsheetNumberFormat.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace {

constexpr int kRowHeight = 28;

// Codes to start from, each with a value that shows what it does.
struct ExampleCode { const char* code; double value; };
const std::vector<ExampleCode>& ExampleCodes() {
    static const std::vector<ExampleCode> codes = {
        {"0", 1234.5},
        {"0.000", 1234.5},
        {"#,##0.00", 1234.5},
        {"#,##0;[Red]-#,##0", -1234.0},
        {"#,##0.00 \"€\";[Red]-#,##0.00 \"€\"", -1234.5},
        {"0.0 \"kg\"", 12.5},
        {"00000", 42.0},
        {"0.0%", 0.125},
        {"# ?/?", 1.75},
        {"0.00E+00", 1234.5},
        {"#,##0.0,,\" M\"", 12500000.0},
        {"+0;-0;0", 5.0},
        {"DD.MM.YYYY", 46377.0},
        {"D MMMM YYYY", 46377.0},
        {"DDDD, HH:MM", 46377.625},
        {"[H]:MM", 1.5}};
    return codes;
}

struct NumberFormatDialogState {
    std::string code;
    bool negativeRed = false;
    double value = 1234.5678;      // what the preview shows
    bool ownValue = false;         // it is the active cell's
};

// The format the dialog stands for.
NumberFormat FormatOf(const NumberFormatDialogState& state) {
    NumberFormat format = NumberFormatFromCode(state.code);
    format.negativeRed = format.negativeRed || state.negativeRed;
    return format;
}

} // namespace

void UltraCanvasSpreadsheet::ShowNumberFormatDialog() {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet) return;
    if (IsEditing()) StopEditing(true);

    auto state = std::make_shared<NumberFormatDialogState>();
    const NumberFormat current = GetActiveCellNumberFormat();
    state->negativeRed = current.negativeRed;
    // The checkbox says the red, so the code is written without it.
    NumberFormat plain = current;
    plain.negativeRed = false;
    state->code = NumberFormatToCode(plain);
    const CellAddress active = GetActiveCell();
    if (const SpreadsheetCell* cell = sheet->GetCellIfExists(active.row, active.col)) {
        if (const auto number = cell->TryGetNumber()) {
            state->value = *number;
            state->ownValue = true;
        }
    }

    DialogConfig config;
    config.title = Tr("Custom number format");
    config.dialogType = DialogType::Information;
    config.buttons = DialogButtons::OKCancel;
    config.defaultButton = DialogButton::OK;
    config.showIcon = false;
    config.width = 560;
    config.height = 310;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    if (!dialog) return;
    dialog->SetMessageVisible(false);
    auto form = CreateFormGrid("NumberFormatForm", 8.0f, 12.0f);
    form->size.height = CSSLayout::Dimension::Px(200.0f);

    auto code = std::make_shared<UltraCanvasTextInput>("NumberFormatCode", 0, 0, 0, kRowHeight);
    code->SetText(state->code);
    AddFormRow(form, "NumberFormatCode", Tr("Format code") + ":", code);

    auto examples = std::make_shared<UltraCanvasDropdown>("NumberFormatExamples", 0, 0, 0, kRowHeight);
    for (const ExampleCode& example : ExampleCodes()) {
        examples->AddItem(std::string(example.code) + "     " + FormatValueWithCode(example.value, example.code).text);
    }
    AddFormRow(form, "NumberFormatExamples", Tr("Examples") + ":", examples);

    auto red = UltraCanvasCheckbox::CreateCheckbox("NumberFormatRed", 0, 0, -1, kRowHeight, Tr("Highlight negative numbers"),
                                                   state->negativeRed);
    AddFormWideRow(form, red);

    red->layoutItem.SetJustifySelf(CSSLayout::JustifySelf::Start);
    // The value as it will show; what is wrong with the code, when it cannot
    // be used.
    auto preview = CreateLabel("NumberFormatPreview", 0, 0, 0, kRowHeight, "");
    AddFormRow(form, "NumberFormatPreview", Tr("Preview") + ":", preview);
    auto help = CreateLabel("NumberFormatHelp", 0, 0, 0, 2 * kRowHeight,
                            Tr("0 and # stand for digits, \"kg\" for text as it is, [Red] for a colour. "
                               "Up to four parts: positive;negative;zero;text."));
    help->SetWrap(TextWrap::WrapWord);
    AddFormWideRow(form, help);

    // The labels belong to the dialog, which the callbacks do not keep alive.
    std::weak_ptr<UltraCanvasLabel> weakPreview = preview;
    auto refresh = [state, weakPreview]() {
        auto shown = weakPreview.lock();
        if (!shown) return;
        const ThemeRoles& roles = UltraCanvasTheme::Current().roles;
        std::string error;
        if (!CheckNumberFormatCode(state->code, error)) {
            shown->SetTextColor(roles.danger);
            shown->SetText(error);
            return;
        }
        const NumberFormat format = FormatOf(*state);
        SpreadsheetCell sample;
        sample.SetNumberFormat(format);
        sample.SetNumber(state->value);
        const std::optional<Color> color = sample.GetFormatColor();
        std::string text = sample.GetDisplayValue();
        if (!state->ownValue && !IsDateFormatCode(state->code)) {
            // No number of the cell's own: one of each sign.
            sample.SetNumber(-state->value);
            text += "     " + sample.GetDisplayValue();
        }
        shown->SetTextColor(color ? *color : roles.ink);
        shown->SetText(text);
    };
    code->onTextChanged = [state, refresh](const std::string& now) {
        state->code = now;
        refresh();
    };
    std::weak_ptr<UltraCanvasTextInput> weakCode = code;
    examples->onSelectionChanged = [weakCode, state, refresh](int index, const DropdownItem&) {
        auto field = weakCode.lock();
        if (!field || index < 0 || index >= static_cast<int>(ExampleCodes().size())) return;
        state->code = ExampleCodes()[static_cast<size_t>(index)].code;
        field->SetText(state->code);
        refresh();
    };
    red->onStateChanged = [state, refresh](CheckedState, CheckedState now) {
        state->negativeRed = now == CheckedState::Checked;
        refresh();
    };
    refresh();

    dialog->AddDialogElement(form);
    // OK with a code that cannot be used leaves the dialog open, the reason in
    // the preview line.
    dialog->onClosing = [state](DialogResult result) {
        std::string error;
        return result != DialogResult::OK || CheckNumberFormatCode(state->code, error);
    };
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    UltraCanvasDialogManager::ShowDialog(dialog, [weakSelf, state](DialogResult result) {
        auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
        std::string error;
        if (!self || result != DialogResult::OK || !CheckNumberFormatCode(state->code, error)) return;
        self->SetSelectionNumberFormat(FormatOf(*state));
    }, GetWindow());
}

} // namespace UltraCanvas

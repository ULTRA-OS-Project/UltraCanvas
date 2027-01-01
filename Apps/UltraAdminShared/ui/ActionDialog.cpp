// Apps/UltraAdminShared/ui/ActionDialog.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "ActionDialog.h"

#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdio>

using namespace UltraCanvas;
namespace Ui = UltraFeedback::Ui;

namespace UltraAdmin {

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

Field CodeField() {
    Field field;
    field.name = "code";
    field.caption = Tr("Your two-factor code");
    field.hint = Tr("What your authenticator app shows now");
    field.missing = Tr("Enter the code your authenticator app shows now.");
    return field;
}

namespace {

constexpr int kWidth = 560;

// How tall a text is in the dialog, in lines: about, for the dialog's height.
int LinesOf(const std::string& text) { return text.empty() ? 0 : 1 + static_cast<int>(text.size()) / 72; }

// The fields as they stand in the dialog, each with the way to read it.
struct Filled {
    std::string name, missing;
    std::function<std::string()> read;
};

} // namespace

void Ask(UltraCanvasWindowBase* parent, Async& async, const Action& action, std::function<Error(const Values&)> work, std::function<void()> done) {
    DialogConfig config;
    config.title = action.title;
    config.width = kWidth;
    int height = 128 + LinesOf(action.intro) * 20;
    for (const Field& field : action.fields) height += field.kind == FieldKind::Area ? 104 : 38;
    config.height = height + 44;   // two lines for a refusal
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(18);
    dialog->SetFollowTheme(true);
    auto* dlg = dialog.get();
    const std::string id = action.id;
    if (!action.intro.empty()) dialog->AddChild(Ui::MakeWrapped(id + "Intro", action.intro, Ui::SizeBody(), LabelVariant::Muted));

    auto fields = std::make_shared<std::vector<Filled>>();
    auto attempt = std::make_shared<std::function<void()>>();
    UltraCanvasUIElement* first = nullptr;
    auto grid = CreateFormGrid(id + "Grid");
    for (const Field& field : action.fields) {
        const std::string name = id + "-" + field.name;
        std::shared_ptr<UltraCanvasUIElement> element;
        std::function<std::string()> read;
        if (field.kind == FieldKind::Area) {
            auto area = std::make_shared<UltraCanvasTextArea>(name, 0, 0, 0, 92);
            area->SetWordWrap(true);
            area->SetShowLineNumbers(false);
            area->SetHighlightSyntax(false);
            area->SetPlaceholder(field.hint);
            area->SetBorders(1, Ui::Roles().line, 4);
            area->SetText(field.text, false);
            read = [in = area.get()]() { return Trimmed(in->GetText()); };
            element = area;
        } else if (field.kind == FieldKind::Check) {
            auto check = UltraCanvasCheckbox::CreateCheckbox(name, 0, 0, 0, Ui::kControlHeight, field.hint, field.text == "1");
            read = [in = check.get()]() { return in->IsChecked() ? std::string("1") : std::string(); };
            element = check;
        } else if (field.kind == FieldKind::Choice) {
            auto choice = CreateDropdown(name, 0, 0, 0, Ui::kControlHeight);
            int index = 0;
            for (const auto& option : field.choices) {
                if (option.first == field.text) index = choice->GetItemCount();
                choice->AddItem(option.second, option.first);
            }
            choice->SetSelectedIndex(index, false);
            read = [in = choice.get()]() {
                const DropdownItem* item = in->GetSelectedItem();
                return item ? item->value : std::string();
            };
            element = choice;
        } else if (field.kind == FieldKind::Day) {
            auto day = CreateDatePicker(name, 0, 0, 180, Ui::kControlHeight);
            day->SetPlaceholder(field.hint);
            read = [in = day.get()]() {
                const auto chosen = in->GetSelectedDate();
                if (!chosen.IsValid()) return std::string();
                char text[16];
                std::snprintf(text, sizeof text, "%04d-%02d-%02d", chosen.year, chosen.month, chosen.day);
                return std::string(text);
            };
            element = day;
        } else {
            auto line = CreateTextInput(name, 0, 0, 0, Ui::kControlHeight);
            if (field.kind == FieldKind::Email) line->SetInputType(TextInputType::Email);
            if (field.kind == FieldKind::Password) line->SetInputType(TextInputType::Password);
            line->SetText(field.text);
            line->SetPlaceholder(field.hint);
            line->onEnterPressed = [attempt](const std::string&) {
                (*attempt)();
                return true;
            };
            // A password keeps its blanks.
            read = [in = line.get(), whole = field.kind == FieldKind::Password]() { return whole ? in->GetText() : Trimmed(in->GetText()); };
            element = line;
        }
        // The cursor starts in the first field there is something to type into.
        if (!first && field.text.empty() && field.kind != FieldKind::Check && field.kind != FieldKind::Choice && field.kind != FieldKind::Day) first = element.get();
        if (field.caption.empty()) AddFormWideRow(grid, element);
        else AddFormRow(grid, name + "Row", field.caption, element);
        fields->push_back({field.name, field.missing, std::move(read)});
    }
    if (!action.fields.empty()) dialog->AddChild(grid);

    auto error = Ui::MakeWrapped(id + "Error", "", Ui::SizeBody());
    error->SetTextColor(Ui::Roles().danger);
    dialog->AddChild(error);
    auto spacer = CreateContainer(id + "Space", 0, 0, 0, 0);
    spacer->layoutItem.SetFlexGrow(1);
    dialog->AddChild(spacer);

    auto buttons = Ui::MakeRow(id + "Buttons", Ui::kControlHeight + 4);
    if (!action.helpUrl.empty()) {
        auto help = Ui::MakePill(id + "Help", action.helpText, 120, ButtonVariant::Ghost);
        help->SetTextColors(Ui::Roles().accent, Ui::Roles().accentHover);   // the accent: it reads as a link
        help->onClick = [url = action.helpUrl]() { OpenURL(url); };
        buttons->AddChild(help);
    }
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill(id + "Cancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto go = Ui::MakePill(id + "Go", action.button, 110, action.dangerous ? ButtonVariant::Standard : ButtonVariant::Primary);
    if (action.dangerous) go->SetStyle(UltraCanvasModalDialog::DestructiveOutlineStyle(UltraCanvasTheme::Current(), go->GetStyle()));
    buttons->AddChild(go);
    dialog->AddChild(buttons);

    auto open = std::make_shared<bool>(true);   // off when the dialog is gone: an answer still on its way is dropped
    auto running = std::make_shared<bool>(false);
    dialog->onWindowClosing = [running, errorOut = error.get()]() {
        if (*running) errorOut->SetText(Tr("It is on its way: wait a moment, and you read what became of it."));
        return !*running;
    };
    UltraCanvasLabel* errorOut = error.get();
    UltraCanvasButton* goIn = go.get();
    UltraCanvasButton* cancelIn = cancel.get();
    // The dialog's own elements hold `attempt`, so it holds nothing that holds them.
    *attempt = [dlg, fields, open, running, &async, work = std::move(work), errorOut, goIn, cancelIn]() {
        if (goIn->IsDisabled()) return;   // asked already
        Values values;
        for (const Filled& field : *fields) {
            values[field.name] = field.read();
            if (values[field.name].empty() && !field.missing.empty()) {
                errorOut->SetText(field.missing);
                return;
            }
        }
        errorOut->SetText("");
        *running = true;
        goIn->SetDisabled(true);
        cancelIn->SetDisabled(true);
        async.Run([work, values]() { return work(values); },
                  [dlg, running, errorOut, goIn, cancelIn](const Error& refused) {
                      *running = false;
                      goIn->SetDisabled(false);
                      cancelIn->SetDisabled(false);
                      if (!refused.code.empty()) errorOut->SetText(refused.message);
                      else dlg->CloseDialog(DialogResult::OK);
                  },
                  open);
    };
    go->onClick = [attempt]() { (*attempt)(); };
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [open, done = std::move(done)](DialogResult answer) {
            *open = false;
            if (answer == DialogResult::OK && done) done();
        },
        parent);
    dlg->SetFocusedElement(first ? first : go.get());
}

} // namespace UltraAdmin

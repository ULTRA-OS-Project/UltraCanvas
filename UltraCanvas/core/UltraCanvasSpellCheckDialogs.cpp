// core/UltraCanvasSpellCheckDialogs.cpp
// The spell checker's windows. See UltraCanvasSpellCheckDialogs.h.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCanvasSpellCheckDialogs.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"   // Tr

#include <algorithm>
#include <cctype>

namespace UltraCanvas {

    namespace {

        constexpr int   kRowHeight  = 28;
        constexpr int   kNoteHeight = 58;    // three lines: what the longest translations take
        constexpr int   kListHeight = 220;
        constexpr float kRowGap     = 8.0f;

        std::string TrimSpace(const std::string& s) {
            std::size_t b = 0, e = s.size();
            while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
            while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
            return s.substr(b, e - b);
        }

        // The widgets the callbacks reach, as plain pointers: the dialog owns
        // them, and outlives every callback stored on one of them.
        struct ReplacementForm {
            UltraCanvasTextInput* typed = nullptr;
            UltraCanvasTextInput* replacement = nullptr;
            UltraCanvasButton* add = nullptr;
            UltraCanvasButton* remove = nullptr;
            UltraCanvasListView* list = nullptr;
            std::shared_ptr<UltraCanvasMultiColumnListModel> model;
            std::vector<SpellReplacement> pairs;   // the rows
            bool filling = false;                  // the fields and the list follow each other, not themselves

            int RowOf(const std::string& word) const {
                for (size_t i = 0; i < pairs.size(); ++i) {
                    if (pairs[i].typed == word) return static_cast<int>(i);
                }
                return -1;
            }

            void Reload() {
                pairs = UltraCanvasSpellChecker::Instance().GetReplacements();
                std::vector<MultiColumnListItem> rows;
                rows.reserve(pairs.size());
                for (const SpellReplacement& pair : pairs) {
                    MultiColumnListItem row({pair.typed, pair.replacement});
                    row.tooltip = pair.replacement;   // which may be longer than its column
                    rows.push_back(std::move(row));
                }
                model->SetItems(std::move(rows));
            }

            // The buttons say what they would do with what the fields hold,
            // and the row of the word typed is the selected one.
            void Follow() {
                const std::string word = TrimSpace(typed->GetText());
                const std::string text = TrimSpace(replacement->GetText());
                const int row = RowOf(word);
                add->SetText(row >= 0 ? Tr("Change") : Tr("Add"));
                add->SetDisabled(!UltraCanvasSpellChecker::CanBeReplaced(word) || text.empty() || text == word ||
                                 (row >= 0 && pairs[static_cast<size_t>(row)].replacement == text));
                remove->SetDisabled(row < 0);
                if (filling) return;
                filling = true;
                if (row >= 0) list->SetFocusedRow(row);
                else list->ResetSelection();
                filling = false;
            }

            void Fill(const std::string& word, const std::string& text) {
                filling = true;
                typed->SetText(word);
                replacement->SetText(text);
                filling = false;
                Follow();
            }

            void Add() {
                if (add->IsDisabled()) return;
                const std::string word = TrimSpace(typed->GetText());
                if (!UltraCanvasSpellChecker::Instance().SetReplacement(word, TrimSpace(replacement->GetText()))) return;
                Reload();
                Fill(std::string(), std::string());
                // Where the new pair is, ready for the next one.
                const int row = RowOf(word);
                if (row >= 0) list->EnsureRowVisible(row);
                typed->SetFocus(true);
            }

            void Remove() {
                if (remove->IsDisabled()) return;
                if (!UltraCanvasSpellChecker::Instance().RemoveReplacement(TrimSpace(typed->GetText()))) return;
                Reload();
                Fill(std::string(), std::string());
                typed->SetFocus(true);
            }
        };

    } // namespace

    std::shared_ptr<UltraCanvasModalDialog> ShowSpellReplacementsDialog(UltraCanvasWindowBase* parent,
                                                                        const std::string& typed,
                                                                        const std::string& replacement) {
        UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
        service.LoadReplacementList();   // as another application left it

        DialogConfig config;
        config.title = Tr("Replacement List");
        // Information builds the message column the form goes into; the
        // severity icon is left off and the message area hidden.
        config.dialogType = DialogType::Information;
        config.buttons = DialogButtons::NoButtons;   // Close, below
        config.showIcon = false;
        config.width = 560;
        constexpr int kContentHeight = 3 * kRowHeight + kNoteHeight + kListHeight + 4 * static_cast<int>(kRowGap);
        config.height = kContentHeight + 110;
        auto dialog = UltraCanvasDialogManager::CreateDialog(config);
        if (!dialog) return nullptr;
        dialog->SetMessageVisible(false);

        auto form = std::make_shared<ReplacementForm>();
        auto grid = CreateFormGrid("SpellReplacements", kRowGap, 12.0f);
        grid->size.height = CSSLayout::Dimension::Px(static_cast<float>(kContentHeight));

        auto typedInput = CreateTextInput("SpellReplacementTyped", 0, 0, 0, kRowHeight);
        typedInput->SetPlaceholder("mfg");
        AddFormRow(grid, "SpellReplacementTyped", Tr("What you type:"), typedInput);
        auto replacementInput = CreateTextInput("SpellReplacementText", 0, 0, 0, kRowHeight);
        replacementInput->SetPlaceholder("Mit freundlichen Gr\u00FC\u00DFen");
        AddFormRow(grid, "SpellReplacementText", Tr("Replaced by:"), replacementInput);

        auto note = std::make_shared<UltraCanvasLabel>(
            "SpellReplacementNote", -1, -1, -1, kNoteHeight,
            Tr("One word without spaces, such as mfg, co2 or (c). It is replaced as you type, "
               "while spelling is checked and corrected as you type."));
        note->SetWrap(TextWrap::WrapWord);
        note->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
        note->SetTextColor(UltraCanvasTheme::Current().roles.inkMuted);
        AddFormWideRow(grid, note);

        auto buttons = CreateFormCellRow("SpellReplacementButtons", 8.0f, kRowHeight);
        buttons->AddStretchSpacer(1);
        auto addButton = CreateButton("SpellReplacementAdd", 0, 0, 100, kRowHeight, Tr("Add"));
        auto removeButton = CreateButton("SpellReplacementRemove", 0, 0, 100, kRowHeight, Tr("Remove"));
        for (const auto& button : {addButton, removeButton}) {
            button->size.width = CSSLayout::Dimension::Auto();   // the translations differ in length
            CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
            limits.minWidth = CSSLayout::Dimension::Px(90);
            button->boxConstraints = limits;
            button->layoutItem.SetFlexShrink(0);
            buttons->AddChild(button);
        }
        AddFormWideRow(grid, buttons);

        form->model = std::make_shared<UltraCanvasMultiColumnListModel>();
        form->model->SetColumns({ListColumnDef(Tr("What you type"), 150), ListColumnDef(Tr("Replaced by"), 340)});
        auto list = std::make_shared<UltraCanvasListView>("SpellReplacementList", 0, 0, 0, kListHeight);
        list->SetAccessibleName(Tr("Replacement List"));
        list->SetShowHeader(true);
        list->SetModel(form->model);
        list->SetSelection(std::make_shared<UltraCanvasSingleSelection>());
        AddFormWideRow(grid, list);
        dialog->AddDialogElement(grid);
        HoldFormCaptionColumn(grid);

        form->typed = typedInput.get();
        form->replacement = replacementInput.get();
        form->add = addButton.get();
        form->remove = removeButton.get();
        form->list = list.get();

        ReplacementForm* raw = form.get();
        typedInput->onTextChanged = [raw](const std::string&) {
            if (!raw->filling) raw->Follow();
        };
        replacementInput->onTextChanged = [raw](const std::string&) {
            if (!raw->filling) raw->Follow();
        };
        // Enter goes from the word to its replacement, and from there to the
        // next pair; it does not close the dialog on a half-typed one.
        typedInput->onEnterPressed = [raw](const std::string&) {
            raw->replacement->SetFocus(true);
            raw->replacement->SelectAll();
            return true;
        };
        replacementInput->onEnterPressed = [raw](const std::string&) {
            raw->Add();
            return true;
        };
        addButton->onClick = [raw]() { raw->Add(); };
        removeButton->onClick = [raw]() { raw->Remove(); };
        list->onSelectionChanged = [raw](const std::vector<int>& rows) {
            if (raw->filling || rows.empty()) return;
            const size_t row = static_cast<size_t>(rows.front());
            if (row < raw->pairs.size()) {
                const SpellReplacement pair = raw->pairs[row];
                raw->Fill(pair.typed, pair.replacement);
            }
        };
        list->onKeyDown = [raw](const UCEvent& event) {
            if (event.virtualKey != UCKeys::Delete) return false;
            raw->Remove();
            return true;
        };

        dialog->AddCustomButton(Tr("Close"), DialogResult::Cancel, DialogButtonRole::Cancel);

        form->Reload();
        std::string text = replacement;
        const std::string now = service.GetReplacement(typed);
        if (!now.empty()) text = now;
        form->Fill(typed, text);

        // The form lives as long as the dialog shows it.
        UltraCanvasDialogManager::ShowDialog(dialog, [form](DialogResult) {}, parent);
        UltraCanvasTextInput* first = typed.empty() ? raw->typed : raw->replacement;
        first->SetFocus(true);
        first->SelectAll();
        return dialog;
    }

    void ShowSpellCheckUnavailable(UltraCanvasWindowBase* parent) {
        UltraCanvasDialogManager::ShowInformation(
            Tr("No spell check dictionaries were found on this system.\n\n"
               "Install a dictionary for your language (for example the "
               "hunspell or myspell package for it) and try again."),
            Tr("Spell Check Unavailable"), nullptr, parent);
    }

} // namespace UltraCanvas

// core/UltraCanvasSpreadsheetSpellCheck.cpp
// Spelling in UltraCanvasSpreadsheet: the text cells in view and the text
// being typed are checked by the shared service (UltraCanvasSpellChecker) on
// its own thread; the results are kept by the cell's text, so scrolling,
// sorting and pasting check nothing twice.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace UltraCanvas {

// ============================================================================
// THE STATE
// ============================================================================

struct UltraCanvasSpreadsheet::SpellState {
    std::unordered_map<std::string, std::vector<SpellError>> byText;   // empty: checked, all correct
    uint64_t generation = 0;                 // the service's, the results are of

    // The check under way: the texts it holds, a line each, and where in the
    // whole each of them starts.
    uint64_t pendingJob = 0;
    std::vector<std::string> pendingTexts;
    std::vector<size_t> pendingStarts;

    // The text being typed is a context of its own.
    uint64_t editorJob = 0;
    std::string editorText;                  // what editorErrors is about
    std::vector<SpellError> editorErrors;

    // Where the last paint drew the marks, by cell.
    std::map<std::pair<int, int>, std::vector<Rect2Df>> marks;

    // The notifier runs on the checker's thread and may outlive the grid.
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);

    // A context is an address: the state's for the cells, the next one for
    // the editor (both inside this object, so no other element has them).
    uint64_t CellContext() const { return reinterpret_cast<uint64_t>(this); }
    uint64_t EditorContext() const { return reinterpret_cast<uint64_t>(this) + 1; }

    ~SpellState() {
        alive->store(false);
        UltraCanvasSpellChecker::Instance().CancelContext(CellContext());
        UltraCanvasSpellChecker::Instance().CancelContext(EditorContext());
    }
};

namespace {

// Is it a text whose words can be checked? The value of a formula is not: its
// text is corrected where it comes from.
bool IsCheckedCell(const SpreadsheetCell* cell) {
    return cell && !cell->HasFormula() && cell->GetValueType() == CellValueType::Text && !cell->IsSpilledValue();
}

// One line: a line break inside a cell's text would read as the next cell's.
std::string AsOneLine(std::string text) {
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

} // namespace

// ============================================================================
// ON AND OFF
// ============================================================================

bool UltraCanvasSpreadsheet::IsSpellCheckEnabled() const { return spell_ != nullptr; }

bool UltraCanvasSpreadsheet::SetSpellCheckEnabled(bool enabled) {
    if (enabled == IsSpellCheckEnabled()) return true;
    if (!enabled) {
        spell_.reset();
        if (cellEditor) cellEditor->SetTextMarks({});
        Invalidate();
        return true;
    }
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (!service.IsInitialized() && !service.Initialize()) return false;
    if (service.GetAvailableLanguages().empty()) return false;
    if (!service.IsEnabled()) service.SetMode(SpellCheckMode::AsYouType);

    spell_ = std::make_shared<SpellState>();
    // A finished check asks for the frame that draws it.
    std::shared_ptr<std::atomic<bool>> alive = spell_->alive;
    auto redraw = [this, alive]() {
        if (!alive->load()) return;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        app->PostToUIThread([this, alive]() {
            if (alive->load()) Invalidate();
        });
    };
    service.SetContextNotifier(spell_->CellContext(), redraw);
    service.SetContextNotifier(spell_->EditorContext(), redraw);
    CheckEditorSpelling();
    Invalidate();
    return true;
}

void UltraCanvasSpreadsheet::RequestSpellCheck(bool enabled) {
    if (SetSpellCheckEnabled(enabled)) {
        if (onSpellCheckChange) onSpellCheckChange(enabled);
        return;
    }
    UltraCanvasDialogManager::ShowInformation(
        Tr("No spell check dictionaries were found on this system.\n\n"
           "Install a dictionary for your language (for example the "
           "hunspell or myspell package for it) and try again."),
        Tr("Spell Check Unavailable"), nullptr, GetWindow());
}

void UltraCanvasSpreadsheet::RunSpellCheck() {
    if (!spell_) return;
    spell_->byText.clear();
    spell_->pendingJob = 0;
    CheckEditorSpelling();
    Invalidate();
}

// ============================================================================
// THE CELLS
// ============================================================================

void UltraCanvasSpreadsheet::QueueVisibleSpellChecks() {
    if (!spell_) return;
    SpellState& state = *spell_;
    state.marks.clear();   // this paint draws them anew
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (!service.IsEnabled()) return;

    SpellCheckResult result;
    if (service.TryTakeResult(state.CellContext(), result) && result.jobId == state.pendingJob) {
        state.pendingJob = 0;
        for (const std::string& text : state.pendingTexts) state.byText[text].clear();
        for (SpellError& error : result.errors) {
            // The last text that starts at or before the error holds it.
            const auto after = std::upper_bound(state.pendingStarts.begin(), state.pendingStarts.end(), error.startByte);
            if (after == state.pendingStarts.begin()) continue;
            const size_t index = static_cast<size_t>(after - state.pendingStarts.begin()) - 1;
            const std::string& text = state.pendingTexts[index];
            error.startByte -= state.pendingStarts[index];
            if (error.startByte + error.byteLength > text.size()) continue;
            state.byText[text].push_back(error);
        }
        if (!result.suggestedLanguage.empty()) {
            // Not from inside the paint: the change reaches every element.
            if (auto* app = UltraCanvasApplication::GetInstance()) {
                app->PostToUIThread([this, alive = state.alive, language = result.suggestedLanguage]() {
                    if (!alive->load()) return;
                    if (onSpellLanguageSuggested) onSpellLanguageSuggested(language);
                    else UltraCanvasSpellChecker::Instance().SetLanguage(language);
                });
            }
        }
    }

    // Another language, a word added or ignored: nothing kept holds any more.
    const uint64_t generation = service.GetDictionaryGeneration();
    if (generation != state.generation) {
        state.generation = generation;
        state.byText.clear();
        state.pendingJob = 0;
        CheckEditorSpelling();
    }
    if (state.pendingJob != 0) return;   // the paint after its result goes on

    // The texts in view. When one is new they are all sent, not that one
    // alone: the language is told from many words, not from a few.
    const auto* sheet = GetActiveSheet();
    if (!sheet) return;
    const CellRange visible = GetVisibleRange();
    std::vector<std::string> texts;
    std::unordered_set<std::string> seen;
    bool unchecked = false;
    for (int row = visible.start.row; row <= visible.end.row; ++row) {
        for (int col = visible.start.col; col <= visible.end.col; ++col) {
            const SpreadsheetCell* cell = sheet->GetCellIfExists(row, col);
            if (!IsCheckedCell(cell)) continue;
            std::string text = AsOneLine(cell->GetText());
            if (text.empty() || !seen.insert(text).second) continue;
            unchecked = unchecked || state.byText.count(text) == 0;
            texts.push_back(std::move(text));
        }
    }
    if (!unchecked) return;
    std::string whole;
    std::vector<size_t> starts;
    for (const std::string& text : texts) {
        starts.push_back(whole.size());
        whole += text;
        whole += '\n';
    }
    state.pendingTexts = std::move(texts);
    state.pendingStarts = std::move(starts);
    state.pendingJob = service.QueueCheckText(state.CellContext(), whole);
}

std::vector<SpellError> UltraCanvasSpreadsheet::GetCellSpellErrors(int row, int col) const {
    if (!spell_) return {};
    const auto* sheet = GetActiveSheet();
    const SpreadsheetCell* cell = sheet ? sheet->GetCellIfExists(row, col) : nullptr;
    if (!IsCheckedCell(cell)) return {};
    const auto found = spell_->byText.find(AsOneLine(cell->GetText()));
    return found == spell_->byText.end() ? std::vector<SpellError>() : found->second;
}

std::vector<std::pair<size_t, size_t>> UltraCanvasSpreadsheet::MisspelledWords(int row, int col) const {
    std::vector<std::pair<size_t, size_t>> words;
    if (!spell_) return words;
    for (const SpellError& error : GetCellSpellErrors(row, col)) words.push_back({ error.startByte, error.byteLength });
    return words;
}

void UltraCanvasSpreadsheet::NoteSpellMarks(int row, int col, std::vector<Rect2Df> marks) {
    if (spell_) spell_->marks[{ row, col }] = std::move(marks);
}

bool UltraCanvasSpreadsheet::ApplySpellSuggestion(int row, int col, const SpellError& error,
                                                  const std::string& replacement) {
    const auto* sheet = GetActiveSheet();
    const SpreadsheetCell* cell = sheet ? sheet->GetCellIfExists(row, col) : nullptr;
    if (!IsCheckedCell(cell)) return false;
    std::string text = cell->GetText();
    // The cell may have been changed since the menu opened.
    if (text.compare(error.startByte, error.byteLength, error.word) != 0) return false;
    if (error.startByte + error.byteLength > text.size()) return false;
    text.replace(error.startByte, error.byteLength, replacement);
    SetCellValue(row, col, text);
    UpdateFormulaBar();
    Invalidate();
    return true;
}

// ============================================================================
// THE TEXT BEING TYPED
// ============================================================================

void UltraCanvasSpreadsheet::CheckEditorSpelling() {
    if (!spell_ || !cellEditor) return;
    SpellState& state = *spell_;
    const std::string& text = cellEditor->GetText();
    if (text.empty() || text[0] == '=') {
        state.editorErrors.clear();
        state.editorText = text;
        state.editorJob = 0;
        cellEditor->SetTextMarks({});
        return;
    }
    // Until the result is there the marks move with the text.
    SpellCheckText::RebaseErrors(state.editorErrors, state.editorText, text);
    state.editorText = text;
    state.editorJob = UltraCanvasSpellChecker::Instance().QueueCheckText(state.EditorContext(), text);
}

void UltraCanvasSpreadsheet::UpdateEditorSpellMarks() {
    if (!spell_ || !cellEditor) return;
    SpellState& state = *spell_;
    SpellCheckResult result;
    if (UltraCanvasSpellChecker::Instance().TryTakeResult(state.EditorContext(), result) &&
        result.jobId == state.editorJob) {
        state.editorErrors = std::move(result.errors);
    }
    const SpellCheckStyle style = UltraCanvasSpellChecker::Instance().GetStyle();
    const size_t caret = cellEditor->GetCaretPosition();
    std::vector<TextInputMark> marks;
    for (const SpellError& error : state.editorErrors) {
        // The word at whose end the caret stands is still being typed.
        if (caret == error.startByte + error.byteLength && caret == state.editorText.size()) continue;
        marks.push_back({ error.startByte, error.byteLength, style.ColorForKind(error.kind) });
    }
    cellEditor->SetTextMarks(std::move(marks));
}

// ============================================================================
// THE MENUS
// ============================================================================

std::vector<MenuItemData> UltraCanvasSpreadsheet::BuildSpellSuggestionItems(int row, int col, const Point2Di& at) {
    std::vector<MenuItemData> items;
    const std::vector<SpellError> errors = GetCellSpellErrors(row, col);
    if (errors.empty()) return items;
    size_t picked = 0;
    const auto drawn = spell_->marks.find({ row, col });
    if (drawn != spell_->marks.end() && drawn->second.size() == errors.size()) {
        for (size_t i = 0; i < errors.size(); ++i) {
            const Rect2Df& word = drawn->second[i];
            if (at.x >= word.x && at.x <= word.x + word.width) picked = i;
        }
    }
    const SpellError error = errors[picked];
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    items = UltraCanvasSpellChecker::BuildSuggestionMenuItems(
        error, [weakSelf, row, col, error](const std::string& replacement) {
            if (auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock())) {
                self->ApplySpellSuggestion(row, col, error, replacement);
            }
        });
    // Which word they are for: a cell may have several.
    items.insert(items.begin(), MenuItemData::Header(error.word));
    return items;
}

bool UltraCanvasSpreadsheet::ShowEditorSpellMenu(const UCEvent& event) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!spell_ || !cellEditor || !window) return false;
    const size_t at = cellEditor->GetTextPositionAt(Point2Di(event.pointer.x, event.pointer.y));
    const SpellError* hit = SpellCheckText::FindErrorAtByteOffset(spell_->editorErrors, at);
    if (!hit) return false;
    const SpellError error = *hit;   // a new result replaces the list
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    spellMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_SpellMenu", 0, 0, 220, 0);
    spellMenu_->SetMenuType(MenuType::PopupMenu);
    for (const MenuItemData& item : UltraCanvasSpellChecker::BuildSuggestionMenuItems(
             error, [weakSelf, error](const std::string& replacement) {
                 auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
                 if (!self || !self->cellEditor) return;
                 std::string text = self->cellEditor->GetText();
                 if (error.startByte + error.byteLength > text.size() ||
                     text.compare(error.startByte, error.byteLength, error.word) != 0) {
                     return;
                 }
                 text.replace(error.startByte, error.byteLength, replacement);
                 const size_t caret = error.startByte + replacement.size();
                 self->cellEditor->SetText(text);
                 self->cellEditor->SetSelection(caret, caret);
                 self->cellEditor->SetFocus(true);
                 self->editBuffer_ = text;
                 self->CheckEditorSpelling();
                 if (self->onFormulaBarChange) self->onFormulaBarChange();
                 self->Invalidate();
             })) {
        spellMenu_->AddItem(item);
    }
    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    spellMenu_->OpenMenu(event.pointerWindow, *window, settings);
    return true;
}

std::vector<MenuItemData> UltraCanvasSpreadsheet::BuildSpellingMenuItems() {
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    auto withGrid = [weakSelf](const std::function<void(UltraCanvasSpreadsheet&)>& act) {
        if (auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock())) act(*self);
    };
    std::vector<MenuItemData> items;
    items.push_back(MenuItemData::Checkbox(Tr("Check spelling"), IsSpellCheckEnabled(), [withGrid](bool on) {
        withGrid([on](UltraCanvasSpreadsheet& self) { self.RequestSpellCheck(on); });
    }));
    items.push_back(MenuItemData::Separator());
    // Asked for when it opens: until then no dictionary is looked for.
    items.push_back(MenuItemData::Submenu(Tr("Dictionary"), [withGrid]() {
        std::vector<MenuItemData> languages;
        UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
        if (service.IsInitialized() || service.Initialize()) {
            // Picking a dictionary is how a person says "check my spelling, in
            // this language": it turns checking on.
            languages = UltraCanvasSpellChecker::BuildLanguageMenuItems(true, [withGrid](const std::string& language) {
                if (!UltraCanvasSpellChecker::Instance().SetLanguage(language)) return;
                withGrid([](UltraCanvasSpreadsheet& self) {
                    if (!self.IsSpellCheckEnabled()) self.RequestSpellCheck(true);
                });
            });
        }
        if (languages.empty()) {
            MenuItemData none = MenuItemData::Action(Tr("(no dictionaries installed)"), []() {});
            none.enabled = false;
            languages.push_back(none);
        }
        return languages;
    }));
    items.push_back(MenuItemData::Checkbox(
        Tr("Detect Language Automatically"),
        UltraCanvasSpellChecker::Instance().GetLanguageDetectionOptions().enabled, [withGrid](bool on) {
            UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
            SpellLanguageDetectionOptions options = service.GetLanguageDetectionOptions();
            options.enabled = on;
            service.SetLanguageDetectionOptions(options);
            withGrid([](UltraCanvasSpreadsheet& self) {
                self.RunSpellCheck();
                if (self.onSpellCheckChange) self.onSpellCheckChange(self.IsSpellCheckEnabled());
            });
        }));
    MenuItemData recheck = MenuItemData::Action(Tr("Recheck Document"),
                                                []() { UltraCanvasSpellChecker::Instance().RequestRecheck(); });
    recheck.enabled = IsSpellCheckEnabled();
    items.push_back(recheck);
    return items;
}

} // namespace UltraCanvas

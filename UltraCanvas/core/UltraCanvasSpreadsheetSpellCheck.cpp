// core/UltraCanvasSpreadsheetSpellCheck.cpp
// Spelling in UltraCanvasSpreadsheet: the text cells in view and the text
// being typed are checked by the shared service (UltraCanvasSpellChecker) on
// its own thread; the results are kept by the cell's text, so scrolling,
// sorting and pasting check nothing twice.
// Version: 1.1.0 - words corrected as they are entered; the corrections opened from the keyboard; the
//                  Spelling menu's "Correct Spelling as You Type"; a correction in the text being
//                  typed leaves the caret where it was
// Version: 1.0.0
// Last Modified: 2026-12-23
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
#include <cmath>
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

    // The words corrected in the text being typed: what it was before and
    // after each, to know the undo of one when it comes.
    struct EditorCorrection { std::string before, after, word; };
    std::vector<EditorCorrection> editorCorrections;

    // The cell of the last entry, and where OpenSpellSuggestions opened the
    // menu last, for the next press to go on from: in a cell, in the editor
    // (with the caret then). npos for none.
    CellAddress lastEntry{ -1, -1 };
    CellAddress lastCell{ -1, -1 };
    size_t lastByte = std::string::npos;
    size_t lastEditorByte = std::string::npos;
    size_t lastEditorCaret = std::string::npos;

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
    if (!(GetActiveCell() == state.lastCell)) state.lastByte = std::string::npos;   // moved on by other means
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
    if (error.startByte + error.byteLength > text.size()) return false;
    if (text.compare(error.startByte, error.byteLength, error.word) != 0) return false;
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
    state.lastEditorByte = std::string::npos;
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

bool UltraCanvasSpreadsheet::ReplaceEditorWord(const SpellError& error, const std::string& replacement) {
    if (!cellEditor) return false;
    std::string text = cellEditor->GetText();
    if (error.startByte + error.byteLength > text.size() ||
        text.compare(error.startByte, error.byteLength, error.word) != 0) {
        return false;
    }
    // The caret keeps its place in the text; one in the word goes behind it.
    size_t caret = cellEditor->GetCaretPosition();
    if (caret >= error.startByte + error.byteLength) caret = caret - error.byteLength + replacement.size();
    else if (caret > error.startByte) caret = error.startByte + replacement.size();
    text.replace(error.startByte, error.byteLength, replacement);
    cellEditor->SetText(text);
    cellEditor->SetSelection(caret, caret);
    editBuffer_ = text;
    CheckEditorSpelling();
    if (onFormulaBarChange) onFormulaBarChange();
    Invalidate();
    return true;
}

// ============================================================================
// WORDS CORRECTED AS THEY ARE ENTERED
// ============================================================================

void UltraCanvasSpreadsheet::CorrectEditorTyping(const std::string& before) {
    if (!spell_ || !cellEditor) return;
    const std::string& now = cellEditor->GetText();
    // An undo leads from the text after a correction back to the one before.
    for (const SpellState::EditorCorrection& correction : spell_->editorCorrections) {
        const bool undone = before == correction.after && now == correction.before;
        if (undone || (before == correction.before && now == correction.after)) {
            NoteCorrectionUndone(correction.word, undone);
            return;
        }
    }
    // One character more, in front of the caret: typed. A paste is not.
    const size_t caret = cellEditor->GetCaretPosition();
    if (now.size() <= before.size() || now.size() - before.size() > 4) return;
    const size_t length = now.size() - before.size();
    if (caret < length || caret > now.size() || now.compare(0, caret - length, before, 0, caret - length) != 0 ||
        now.compare(caret, std::string::npos, before, caret - length, std::string::npos) != 0) {
        return;
    }
    RequestAutoCorrection(editingCell_.row, editingCell_.col, now, caret);
}

void UltraCanvasSpreadsheet::CorrectCellEntry(int row, int col, const std::string& entered) {
    if (!spell_) return;
    spell_->lastEntry = CellAddress(row, col);
    spell_->editorCorrections.clear();
    // The end of the entry completes its last word, as the line break in front
    // of a caret would.
    RequestAutoCorrection(row, col, entered + "\n", entered.size() + 1);
}

void UltraCanvasSpreadsheet::RequestAutoCorrection(int row, int col, const std::string& text, size_t caretByte) {
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (!spell_ || !autoCorrectEnabled_ || !service.IsAutoCorrectEnabled()) return;
    const auto* sheet = GetActiveSheet();
    if (!sheet || text.empty() || text[0] == '=') return;
    // What a rule allows - an entry of a list, say - is not for the dictionary.
    if (sheet->GetEffectiveValidation(row, col)) return;

    // The cells' context: whether the dictionary is that of the text shows in
    // all the cells in view, not in the few words of one.
    const uint64_t sheetId = sheet->GetId();
    std::shared_ptr<std::atomic<bool>> alive = spell_->alive;
    service.QueueAutoCorrection(spell_->CellContext(), text, caretByte, SpellCheckOptions(),
        [this, alive, sheetId, row, col](const SpellAutoCorrection& correction) {
            if (!alive->load()) return;
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            app->PostToUIThread([this, alive, sheetId, row, col, correction]() {
                if (alive->load()) ApplyAutoCorrection(sheetId, row, col, correction);
            });
        });
}

void UltraCanvasSpreadsheet::ApplyAutoCorrection(uint64_t sheetId, int row, int col,
                                                 const SpellAutoCorrection& correction) {
    if (!spell_ || !autoCorrectEnabled_ || !UltraCanvasSpellChecker::Instance().IsAutoCorrectEnabled()) return;
    const auto* sheet = GetActiveSheet();
    if (!sheet || sheet->GetId() != sheetId) return;
    // The line break that stood for the end of the entry is not in the cell.
    std::string queued = correction.text;
    if (!queued.empty() && queued.back() == '\n') queued.pop_back();
    SpellError word = correction.error;

    if (cellEditor && IsEditing() && editingCell_ == CellAddress(row, col)) {
        // Typing went on meanwhile, and the user may be back in the word.
        if (cellEditor->HasSelection() || !cellEditor->GetCompositionText().empty()) return;
        const std::string before = cellEditor->GetText();
        if (!SpellCheckText::RelocateError(word, queued, before)) return;
        const size_t caret = cellEditor->GetCaretPosition();
        if (caret >= word.startByte && caret <= word.startByte + word.byteLength) return;
        if (ReplaceEditorWord(word, correction.correction)) {
            spell_->editorCorrections.push_back({ before, cellEditor->GetText(), word.word });
        }
        return;
    }

    // The entry has ended: the cell is corrected.
    const SpreadsheetCell* cell = sheet->GetCellIfExists(row, col);
    if (!IsCheckedCell(cell) || !SpellCheckText::RelocateError(word, queued, cell->GetText())) return;
    const uint64_t serial = undoPushSerial_;
    if (ApplySpellSuggestion(row, col, word, correction.correction) && undoPushSerial_ == serial + 1 &&
        !undoStack_.empty()) {
        undoStack_.top().correctedWord = word.word;
    }
}

void UltraCanvasSpreadsheet::NoteCorrectionUndone(const std::string& word, bool undone) {
    // Taken back: the word was meant as it was entered.
    UltraCanvasSpellChecker::Instance().RejectAutoCorrection(word, undone);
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
    if (!spell_ || !cellEditor) return false;
    const size_t at = cellEditor->GetTextPositionAt(Point2Di(event.pointer.x, event.pointer.y));
    const SpellError* hit = SpellCheckText::FindErrorAtByteOffset(spell_->editorErrors, at);
    return hit && OpenEditorSpellMenu(*hit, event.pointerWindow);
}

bool UltraCanvasSpreadsheet::OpenEditorSpellMenu(const SpellError& misspelled, const Point2Di& windowPosition) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!spell_ || !cellEditor || !window) return false;
    const SpellError error = misspelled;   // a new result replaces the list
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    spellMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_SpellMenu", 0, 0, 220, 0);
    spellMenu_->SetMenuType(MenuType::PopupMenu);
    for (const MenuItemData& item : UltraCanvasSpellChecker::BuildSuggestionMenuItems(
             error, [weakSelf, error](const std::string& replacement) {
                 auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
                 if (self && self->ReplaceEditorWord(error, replacement)) self->cellEditor->SetFocus(true);
             })) {
        spellMenu_->AddItem(item);
    }
    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    spellMenu_->OpenMenu(windowPosition, *window, settings);
    return true;
}

// ----- From the keyboard -----

bool UltraCanvasSpreadsheet::HandleContextMenuKey(const UCEvent& event) {
    if (spell_ && UltraCanvasSpellChecker::Instance().IsSuggestionShortcut(event)) return OpenSpellSuggestions();
    return UltraCanvasMenu::IsContextMenuKey(event) && OpenContextMenuAtActiveCell();
}

bool UltraCanvasSpreadsheet::OpenEditorSuggestions() {
    UltraCanvasWindowBase* window = GetWindow();
    if (!spell_ || !cellEditor || !window || spell_->editorErrors.empty()) return false;
    SpellState& state = *spell_;
    const size_t caret = cellEditor->GetCaretPosition();
    const bool again = state.lastEditorByte != std::string::npos && state.lastEditorCaret == caret;
    const SpellError* found = again ? SpellCheckText::FindPreviousError(state.editorErrors, state.lastEditorByte)
                                    : SpellCheckText::FindErrorNearCaret(state.editorErrors, caret);
    if (!found) return false;
    state.lastEditorByte = found->startByte;
    state.lastEditorCaret = caret;
    // Below the word, or at the field's edge when it is scrolled away.
    const Rect2Df word = cellEditor->GetTextPositionBounds(found->startByte);
    const Rect2Df field = cellEditor->GetLocalBounds();
    const Point2Df origin = cellEditor->GetPositionInWindow();
    const Point2Di at(static_cast<int>(origin.x + std::clamp(word.x, 0.0f, std::max(0.0f, field.width - 1.0f))),
                      static_cast<int>(origin.y + word.y + word.height));
    const Rect2Di wordInWindow(at.x, static_cast<int>(origin.y + word.y), static_cast<int>(word.width),
                               static_cast<int>(std::ceil(word.height)));
    return OpenEditorSpellMenu(*found, at) && UltraCanvasMenu::HighlightFirstItemOf(*window, wordInWindow);
}

bool UltraCanvasSpreadsheet::OpenSpellSuggestions() {
    if (!spell_) return false;
    if (IsEditing()) return OpenEditorSuggestions();
    SpellState& state = *spell_;

    // The misspelled words in view, in reading order.
    struct Place { int row; int col; size_t index; size_t byte; };
    const auto before = [](const Place& place, const CellAddress& cell, size_t byte) {
        if (place.row != cell.row) return place.row < cell.row;
        return place.col != cell.col ? place.col < cell.col : place.byte < byte;
    };
    std::vector<Place> places;
    const CellRange visible = GetVisibleRange();
    for (int row = visible.start.row; row <= visible.end.row; ++row) {
        for (int col = visible.start.col; col <= visible.end.col; ++col) {
            const std::vector<SpellError> errors = GetCellSpellErrors(row, col);
            for (size_t i = 0; i < errors.size(); ++i) places.push_back({ row, col, i, errors[i].startByte });
        }
    }
    if (places.empty()) return false;

    const CellAddress active = GetActiveCell();
    const auto firstOf = [&places](const CellAddress& cell) {
        return std::find_if(places.begin(), places.end(),
                            [&cell](const Place& place) { return place.row == cell.row && place.col == cell.col; });
    };
    // The last place before (cell, byte): the last of all in front of the first.
    const auto lastBefore = [&](const CellAddress& cell, size_t byte) {
        auto after = std::find_if(places.begin(), places.end(),
                                  [&](const Place& place) { return !before(place, cell, byte); });
        return after == places.begin() ? places.end() - 1 : after - 1;
    };
    auto chosen = places.end();
    if (active == state.lastCell && state.lastByte != std::string::npos) {
        chosen = lastBefore(state.lastCell, state.lastByte);
    } else {
        chosen = firstOf(active);
        if (chosen == places.end()) chosen = firstOf(state.lastEntry);
        if (chosen == places.end()) {
            chosen = before(places.front(), active, 0) ? lastBefore(active, 0) : places.begin();
        }
    }

    // At the word's mark, by which the menu knows which one is meant.
    const Rect2Di cell = GetCellBounds(chosen->row, chosen->col);
    Point2Di at(cell.x + 1, cell.y + cell.height);
    const auto drawn = state.marks.find({ chosen->row, chosen->col });
    if (drawn != state.marks.end() && chosen->index < drawn->second.size()) {
        at.x = static_cast<int>(drawn->second[chosen->index].x) + 1;
    }
    if (!(active == CellAddress(chosen->row, chosen->col))) SelectCell(chosen->row, chosen->col);
    state.lastCell = CellAddress(chosen->row, chosen->col);
    state.lastByte = chosen->byte;
    Invalidate();
    return OpenCellMenuAt(chosen->row, chosen->col, at);
}

bool UltraCanvasSpreadsheet::OpenContextMenuAtActiveCell() {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return false;
    if (IsEditing()) {
        if (!cellEditor) return false;
        // A right-click at the caret: the word's corrections or the edit menu.
        const Rect2Df caret = cellEditor->GetTextPositionBounds(cellEditor->GetCaretPosition());
        const Point2Di at(static_cast<int>(caret.x), static_cast<int>(caret.y + caret.height) - 1);
        const UCEvent click = UltraCanvasMenu::ContextMenuEventAt(*cellEditor, at);
        const Rect2Di caretInWindow(click.pointerWindow.x, click.pointerWindow.y - at.y + static_cast<int>(caret.y),
                                    static_cast<int>(caret.width), static_cast<int>(caret.height));
        return cellEditor->OnEvent(click) && UltraCanvasMenu::HighlightFirstItemOf(*window, caretInWindow);
    }
    const CellAddress active = GetActiveCell();
    const Rect2Di cell = GetCellBounds(active.row, active.col);
    return OpenCellMenuAt(active.row, active.col, Point2Di(cell.x + 1, cell.y + cell.height));
}

bool UltraCanvasSpreadsheet::OpenCellMenuAt(int row, int col, const Point2Di& at) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return false;
    const Point2Df origin = GetPositionInWindow();
    const Point2Di place(static_cast<int>(origin.x) + at.x, static_cast<int>(origin.y) + at.y);
    if (onCellContextMenu) {
        onCellContextMenu(row, col, place.x, place.y);
    } else if (formatMenuEnabled_) {
        ShowFormatMenuAt(place.x, place.y);
    } else {
        // The grid has no menu of its own here, but the corrections need one.
        const std::vector<MenuItemData> items = BuildSpellSuggestionItems(row, col, at);
        if (items.empty()) return false;
        spellMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_SpellMenu", 0, 0, 220, 0);
        spellMenu_->SetMenuType(MenuType::PopupMenu);
        for (const MenuItemData& item : items) spellMenu_->AddItem(item);
        PopupElementSettings settings;
        settings.closeByEscapeKey = true;
        settings.closeByClickOutside = true;
        spellMenu_->OpenMenu(place, *window, settings);
    }
    const Rect2Di cell = GetCellBounds(row, col);
    return UltraCanvasMenu::HighlightFirstItemOf(
        *window, Rect2Di(place.x, static_cast<int>(origin.y) + cell.y, cell.width, cell.height));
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
    MenuItemData correct = MenuItemData::Checkbox(
        Tr("Correct Spelling as You Type"), UltraCanvasSpellChecker::Instance().GetAutoCorrectOptions().enabled,
        [withGrid](bool on) {
            UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(on);
            withGrid([](UltraCanvasSpreadsheet& self) {
                if (self.onSpellCheckChange) self.onSpellCheckChange(self.IsSpellCheckEnabled());
            });
        });
    correct.enabled = IsSpellCheckEnabled();
    items.push_back(correct);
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

// core/UltraCanvasSpreadsheetFormulaEntry.cpp
// Help while a formula is typed into UltraCanvasSpreadsheet: the function
// names that start with what was typed, the arguments and brackets still
// missing (greyed behind the text, the brackets added when the entry ends),
// the box naming and explaining the argument at the caret, the cells the
// formula reads outlined in the sheet, and the range a new SUM is given.
// Version: 1.2.0 - the hint and the outlines in the grid's colours, which follow the theme
// Version: 1.1.0 - the arguments of OFFSET, INDIRECT, ROW and COLUMN explained
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasSpreadsheetNumberFormat.h"
#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <string>
#include <vector>

namespace UltraCanvas {

// ============================================================================
// THE TEXT OF A FORMULA BEING TYPED
// ============================================================================

namespace {

std::string Upper(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

bool IsNameChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '_';
}

// A bracket opened and not closed yet.
struct OpenBracket {
    std::string function;       // upper case; empty for a group or an array
    int argument = 0;
    bool argumentEmpty = true;
    char close = ')';
};

// The brackets open at the end of `formula`, outermost first; `quote` is the
// quotation mark still open there, or 0.
std::vector<OpenBracket> OpenBrackets(const std::string& formula, char& quote) {
    std::vector<OpenBracket> open;
    quote = 0;
    for (size_t i = 1; i < formula.size(); ++i) {
        const char c = formula[i];
        if (quote) {
            if (c == quote) quote = 0;   // a doubled quote reopens at once
            continue;
        }
        if (c == '(' || c == '{') {
            if (!open.empty()) open.back().argumentEmpty = false;
            OpenBracket bracket;
            bracket.close = c == '(' ? ')' : '}';
            if (c == '(') {
                size_t start = i;
                while (start > 1 && IsNameChar(formula[start - 1])) --start;
                const std::string name = Upper(formula.substr(start, i - start));
                if (!name.empty() && std::isalpha(static_cast<unsigned char>(name[0]))) bracket.function = name;
            }
            open.push_back(bracket);
        } else if (c == ')' || c == '}') {
            if (!open.empty()) open.pop_back();
        } else if ((c == ',' || c == ';') && !open.empty() && open.back().close == ')') {
            ++open.back().argument;
            open.back().argumentEmpty = true;
        } else if (!std::isspace(static_cast<unsigned char>(c))) {
            if (c == '"' || c == '\'') quote = c;
            if (!open.empty()) open.back().argumentEmpty = false;
        }
    }
    return open;
}

// The functions whose arguments come in pairs after the named ones:
// SUMIFS(sum_range, criteria_range1, criteria1, criteria_range2, criteria2).
bool RepeatsInPairs(const std::string& function) {
    static const std::set<std::string> names = {"SUMIFS", "AVERAGEIFS", "MAXIFS", "MINIFS", "COUNTIFS",
                                                "IFS",    "SWITCH",     "SORTBY"};
    return names.count(function) > 0;
}

// The definition of argument `index`, following "..." back to what repeats;
// nullptr when the function takes no such argument.
const FunctionArgDef* ArgumentAt(const FunctionDefinition& def, int index) {
    const int named = static_cast<int>(def.args.size());
    if (index < 0 || named == 0) return nullptr;
    if (index < named) return &def.args[static_cast<size_t>(index)];
    if (def.maxArgs >= 0 && index >= def.maxArgs) return nullptr;
    if (RepeatsInPairs(def.name) && named >= 2) {
        return &def.args[static_cast<size_t>(named - 2 + (index - named) % 2)];
    }
    return &def.args.back();
}

// "sum_range" as a reader reads it: "sum range"; the cells of an aggregate
// function, which Excel names number1, as what they are.
std::string ArgumentLabel(const std::string& function, const std::string& argument) {
    static const std::set<std::string> cells = {"range", "array", "array1", "ref", "ref1", "values", "reference"};
    if (cells.count(argument) || (FormulaAggregatesRange(function) && argument != "k" && argument != "quart")) {
        return Tr("cell range");
    }
    std::string label = argument;
    while (!label.empty() && std::isdigit(static_cast<unsigned char>(label.back()))) label.pop_back();
    std::replace(label.begin(), label.end(), '_', ' ');
    return label;
}

} // namespace

bool FormulaAggregatesRange(const std::string& functionName) {
    static const std::set<std::string> names = {
        "SUM", "AVERAGE", "MIN", "MAX", "COUNT", "COUNTA", "COUNTBLANK", "PRODUCT", "MEDIAN", "MODE", "MODE.SNGL",
        "STDEV", "STDEV.S", "STDEV.P", "STDEVP", "VAR", "VAR.S", "VAR.P", "VARP", "SUMSQ", "GCD", "LCM",
        "LARGE", "SMALL", "PERCENTILE", "QUARTILE", "IRR"};
    return names.count(Upper(functionName)) > 0;
}

bool FormulaNameAtCaret(const std::string& formula, size_t caret, size_t& start, size_t& end) {
    if (formula.empty() || formula[0] != '=') return false;
    caret = std::min(caret, formula.size());
    char quote = 0;
    OpenBrackets(formula.substr(0, caret), quote);
    if (quote) return false;
    end = caret;
    if (end < formula.size() && (IsNameChar(formula[end]) || formula[end] == '(')) return false;
    start = end;
    while (start > 1 && IsNameChar(formula[start - 1])) --start;
    if (start == end || !std::isalpha(static_cast<unsigned char>(formula[start]))) return false;
    // Behind these the letters are a column or a sheet's cell, not a name.
    const char before = formula[start - 1];
    return before != '$' && before != '!' && before != ':' && before != '\'' && before != '#' &&
           static_cast<unsigned char>(before) < 0x80;
}

std::string CompleteFormulaText(const std::string& formula) {
    if (formula.size() < 2 || formula[0] != '=') return formula;
    char quote = 0;
    const std::vector<OpenBracket> open = OpenBrackets(formula, quote);
    if (quote == '\'') return formula;   // the rest of a sheet's name is not to be guessed
    std::string text = formula;
    if (quote == '"') text += '"';
    if (open.empty()) return text;
    if (!quote) {
        while (text.back() == ' ') text.pop_back();
    }
    for (auto it = open.rbegin(); it != open.rend(); ++it) text += it->close;
    return text;
}

std::string FormulaCompletionHint(const std::string& formula, const FormulaFunctionLibrary& library,
                                  const std::string& proposed) {
    if (formula.size() < 2 || formula[0] != '=') return std::string();
    char quote = 0;
    const std::vector<OpenBracket> open = OpenBrackets(formula, quote);
    std::string hint;
    if (quote == '"') hint += '"';
    else if (quote) return hint;
    for (auto it = open.rbegin(); it != open.rend(); ++it) {
        const FunctionDefinition* def = it->function.empty() ? nullptr : library.GetFunction(it->function);
        if (def) {
            const auto label = [&](const FunctionArgDef& arg) { return "{" + ArgumentLabel(def->name, arg.name) + "}"; };
            // The argument at the caret, when nothing of it is typed.
            const FunctionArgDef* current = ArgumentAt(*def, it->argument);
            if (it == open.rbegin() && !quote && it->argumentEmpty && current) {
                hint += proposed.empty() ? label(*current) : proposed;
            }
            // The others that cannot be left out.
            for (size_t i = static_cast<size_t>(it->argument) + 1; i < def->args.size(); ++i) {
                if (!def->args[i].optional) hint += ", " + label(def->args[i]);
            }
        }
        hint += it->close;
    }
    return hint;
}

std::string FormulaArgumentHelp(const std::string& functionName, const std::string& argumentName) {
    const std::string function = Upper(functionName);
    std::string name = argumentName;
    while (!name.empty() && std::isdigit(static_cast<unsigned char>(name.back()))) name.pop_back();
    auto has = [&name](const char* part) { return name.find(part) != std::string::npos; };

    if (name == "k" || name == "quart") return Tr("A number, or the cell that holds it");
    if (FormulaAggregatesRange(function)) return Tr("Numbers or cells: a range as A1:A10, or several, a comma between them");
    if (name == "criteria") return Tr("The condition the cells must meet: a value, or a comparison in quotes such as \">10\"");
    if (name == "num_digits") return Tr("How many decimal places to keep");
    if (has("logical") || name == "ignore_empty" || name == "range_lookup" || name == "by_col" ||
        name == "exactly_once" || name == "no_switch" || name == "whole_number" || name == "include" || name == "a") {   // INDIRECT's a1
        return Tr("True or false: a comparison such as A1>5, or TRUE or FALSE");
    }
    if (has("range") || has("array") || has("vector") || name == "ref" || name == "reference" || name == "values" || name == "dates") {
        return Tr("The cells to read: a range as A1:A10");
    }
    if (name == "serial_number" || name == "start_date" || name == "end_date" || name == "date_text") {
        return Tr("A date, or the cell that holds it");
    }
    if (has("text") || name == "delimiter" || name == "unit") {
        return Tr("Text in quotes, or the cell that holds it");
    }
    if (has("value") || name == "expression" || name == "result" || name == "if_empty" || name == "if_not_found" ||
        name == "calculation_or_name" || name == "parameter_or_calculation" || has("lambda") || name == "name") {
        return Tr("A value, a cell or a calculation");
    }
    return Tr("A number, or the cell that holds it");
}

// ============================================================================
// THE RANGE A NEW FUNCTION IS GIVEN
// ============================================================================

namespace {

// What a cell is to a sum over its neighbours.
enum class RunCell { Blank, Value, Other, Total };

// `down`: the run goes up from the formula's cell, so a total is a formula
// over cells of the same column; else over cells of the same row.
RunCell ClassifyRunCell(const SpreadsheetSheet& sheet, int row, int col, bool column, bool textCounts) {
    const SpreadsheetCell* cell = sheet.GetCellIfExists(row, col);
    if (!cell || cell->IsEmpty()) return RunCell::Blank;
    if (cell->HasFormula()) {
        const std::string text = cell->GetFormulaText();
        size_t end = 1;
        while (end < text.size() && IsNameChar(text[end])) ++end;
        if (end < text.size() && text[end] == '(' && FormulaAggregatesRange(text.substr(1, end - 1))) {
            for (const FormulaToken& token : FormulaTokenizer(text).Tokenize()) {
                if (token.type != FormulaTokenType::RangeRef || !token.rangeRef.start.sheetName.empty()) continue;
                const CellRange& read = token.rangeRef;
                if (column ? (col >= read.start.col && col <= read.end.col && read.RowCount() > 1)
                           : (row >= read.start.row && row <= read.end.row && read.ColCount() > 1)) {
                    return RunCell::Total;
                }
            }
        }
    }
    if (cell->TryGetNumber()) return RunCell::Value;
    // An amount kept as text by an older version or another program.
    SpreadsheetNumberEntry entry;
    if (textCounts || ParseSpreadsheetNumberEntry(cell->GetDisplayValue(), entry)) return RunCell::Value;
    return RunCell::Other;
}

} // namespace

CellRange UltraCanvasSpreadsheet::ProposeFunctionRange(const std::string& functionName, int row, int col) const {
    const CellRange none(-1, -1, -1, -1);
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || !FormulaAggregatesRange(functionName)) return none;
    const std::string function = Upper(functionName);
    const bool textCounts = function == "COUNTA" || function == "COUNTBLANK";

    // From the cell up (or left): the nearest run of values. One blank cell
    // is bridged - an empty line above the total, a month without an entry -
    // two end it, as a heading or an earlier total does.
    auto run = [&](bool column, int& first, int& last) {
        first = last = -1;
        int blanks = 0;
        for (int at = (column ? row : col) - 1; at >= 0; --at) {
            if (column ? sheet->IsRowHidden(at) : sheet->IsColumnHidden(at)) continue;
            const RunCell kind = ClassifyRunCell(*sheet, column ? at : row, column ? col : at, column, textCounts);
            if (kind == RunCell::Blank) {
                if (++blanks > 1) return;
                continue;
            }
            if (kind == RunCell::Other) return;
            if (kind == RunCell::Total && last >= 0) return;
            blanks = 0;
            first = at;
            if (last < 0) last = at;
            if (kind == RunCell::Total) return;   // directly above: the total alone
        }
    };
    int top = -1, bottom = -1, left = -1, right = -1;
    run(true, top, bottom);
    run(false, left, right);
    if (bottom >= 0 && (right < 0 || row - bottom <= col - right)) return CellRange(top, col, bottom, col);
    if (right >= 0) return CellRange(row, left, row, right);
    return none;
}

bool UltraCanvasSpreadsheet::InsertFunctionForSelection(const std::string& name) {
    SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || !FormulaAggregatesRange(name)) return false;
    CellRange data = GetFormattingRange();
    if (data.IsSingleCell()) return false;
    const bool down = data.RowCount() > 1;   // a total under each column; of a single row, behind it
    auto blankLine = [&](int at) {
        for (int i = down ? data.start.col : data.start.row; i <= (down ? data.end.col : data.end.row); ++i) {
            const SpreadsheetCell* cell = sheet->GetCellIfExists(down ? at : i, down ? i : at);
            if (cell && !cell->IsEmpty()) return false;
        }
        return true;
    };
    int& first = down ? data.start.row : data.start.col;
    int& last = down ? data.end.row : data.end.col;
    // The totals go into the selection's own last line when it is empty, else
    // into the next free one.
    int target = last + 1;
    if (blankLine(last)) {
        target = last;
        while (last > first && blankLine(last)) --last;
        if (last == first && blankLine(last)) return false;   // nothing to add up
    } else {
        const int limit = std::min(target + 100, (down ? SpreadsheetLimits::MaxRows : SpreadsheetLimits::MaxColumns) - 1);
        while (target < limit && !blankLine(target)) ++target;
        if (!blankLine(target)) return false;
    }

    std::vector<std::pair<CellAddress, std::string>> formulas;
    for (int i = down ? data.start.col : data.start.row; i <= (down ? data.end.col : data.end.row); ++i) {
        const CellRange line = down ? CellRange(first, i, last, i) : CellRange(i, first, i, last);
        bool any = false;
        for (int at = first; at <= last && !any; ++at) {
            const SpreadsheetCell* cell = sheet->GetCellIfExists(down ? at : i, down ? i : at);
            any = cell && cell->TryGetNumber().has_value();
        }
        if (any) formulas.push_back({ down ? CellAddress(target, i) : CellAddress(i, target),
                                      "=" + Upper(name) + "(" + line.ToString() + ")" });
    }
    if (formulas.empty()) return false;
    const CellRange written(formulas.front().first, formulas.back().first);
    if (RefusePivotEdit(written)) return true;
    if (recordingUndo_) RecordRangeChange(written);
    {
        UndoRecordingPause pause(*this);   // one step for all of them
        for (const auto& [at, formula] : formulas) SetCellFormula(at.row, at.col, formula);
    }
    Recalculate();
    Select(written);
    EnsureCellVisible(written.start.row, written.start.col);
    UpdateFormulaBar();
    Invalidate();
    return true;
}

void UltraCanvasSpreadsheet::InsertFunction(const std::string& name) {
    if (name.empty()) return;
    if (!IsEditing()) {
        // Values selected: their totals beside them.
        if (InsertFunctionForSelection(name)) return;
        StartEditing();   // in the formula bar
        if (!cellEditor) return;
        if (Upper(editBuffer_).rfind("=" + Upper(name) + "(", 0) == 0) {
            // It is one already: its arguments are what is to be changed.
            const size_t inside = editBuffer_.back() == ')' ? editBuffer_.size() - 1 : editBuffer_.size();
            cellEditor->SetSelection(inside, inside);
            Invalidate();
            return;
        }
        if (editBuffer_.size() > 1 && editBuffer_[0] == '=') {
            // A formula is wrapped: =A1+B1 becomes =ROUND(A1+B1), the caret
            // before the closing parenthesis for the remaining arguments.
            const std::string text = "=" + name + "(" + editBuffer_.substr(1) + ")";
            cellEditor->SetText(text);
            cellEditor->SetSelection(text.size() - 1, text.size() - 1);
            editBuffer_ = text;
            cellEditor->SetFocus(true);
            if (onFormulaBarChange) onFormulaBarChange();
            Invalidate();
            return;
        }
        // Anything else: the cell becomes a call of the function.
        cellEditor->SetText("=");
        cellEditor->SetSelection(1, 1);
    }
    if (!cellEditor) return;
    std::string text = cellEditor->GetText();
    size_t caret = std::min(cellEditor->GetCaretPosition(), text.size());
    if (text.empty()) { text = "="; caret = 1; }
    const bool alone = text == "=";
    text.insert(caret, name + "()");
    // The caret between the parentheses, ready for the arguments.
    caret += name.size() + 1;
    cellEditor->SetText(text);
    cellEditor->SetSelection(caret, caret);
    editBuffer_ = text;
    cellEditor->SetFocus(true);
    if (alone) {
        // The values beside the cell as its argument, as if they had been
        // dragged over: another drag replaces them, Enter takes them.
        const CellRange range = ProposeFunctionRange(name, editingCell_.row, editingCell_.col);
        if (range.start.IsValid()) PointReference(range.start, range.end, caret, caret);
    }
    if (onFormulaBarChange) onFormulaBarChange();
    Invalidate();
}

// ============================================================================
// THE EDITOR'S HELP
// ============================================================================

std::string UltraCanvasSpreadsheet::CompleteEnteredFormula(const std::string& entered) const {
    if (entered.empty() || entered[0] != '=') return entered;
    const std::string formula = CompleteFormulaText(entered);
    // "=SUM(" ended as it is: over the range the editor proposed behind it.
    const size_t open = formula.find('(');
    if (formulaHelpEnabled_ && open != std::string::npos && formula.substr(open) == "()") {
        const std::string name = formula.substr(1, open - 1);
        const CellRange range = ProposeFunctionRange(name, editingCell_.row, editingCell_.col);
        if (range.start.IsValid()) return "=" + Upper(name) + "(" + range.ToString() + ")";
    }
    return formula;
}

void UltraCanvasSpreadsheet::UpdateFormulaHelp() {
    if (!cellEditor) return;
    proposedArgument_.clear();
    std::string hint;
    const std::string& text = cellEditor->GetText();
    if (formulaHelpEnabled_ && formulaEngine_ && text.size() > 1 && text[0] == '=' &&
        cellEditor->GetCaretPosition() == text.size() && !cellEditor->HasSelection()) {
        if (text.back() == '(') {
            const std::string name = text.substr(1, text.size() - 2);
            if (!name.empty() && std::all_of(name.begin(), name.end(), IsNameChar)) {
                const CellRange range = ProposeFunctionRange(name, editingCell_.row, editingCell_.col);
                if (range.start.IsValid()) proposedArgument_ = range.ToString();
            }
        }
        hint = FormulaCompletionHint(text, formulaEngine_->GetFunctionLibrary(), proposedArgument_);
    }
    cellEditor->SetCompletionHint(hint);
}

bool UltraCanvasSpreadsheet::AcceptProposedArgument() {
    UpdateFormulaHelp();
    if (!cellEditor || proposedArgument_.empty()) return false;
    const std::string text = cellEditor->GetText() + proposedArgument_;
    cellEditor->SetText(text);
    cellEditor->SetSelection(text.size(), text.size());
    editBuffer_ = text;
    if (onFormulaBarChange) onFormulaBarChange();
    Invalidate();
    return true;
}

namespace {

// Where a function stands among those used every day; one behind them all for
// any other.
int EverydayRank(const std::string& name) {
    static const std::vector<std::string> everyday = {
        "SUM", "AVERAGE", "COUNT", "MIN", "MAX", "IF", "ROUND", "SUMIF", "COUNTIF", "COUNTA", "VLOOKUP", "XLOOKUP",
        "TODAY", "NOW", "DATE", "LEFT", "RIGHT", "MID", "LEN", "TEXT", "ABS", "AND", "OR", "NOT", "INDEX", "MATCH"};
    return static_cast<int>(std::find(everyday.begin(), everyday.end(), name) - everyday.begin());
}

} // namespace

std::vector<AutoCompleteItem> UltraCanvasSpreadsheet::FormulaNameSuggestions() const {
    std::vector<AutoCompleteItem> items;
    if (!cellEditor || !formulaHelpEnabled_ || !formulaEngine_) return items;
    const std::string& text = cellEditor->GetText();
    size_t start = 0, end = 0;
    if (!FormulaNameAtCaret(text, cellEditor->GetCaretPosition(), start, end)) return items;
    const std::string typed = Upper(text.substr(start, end - start));

    // The workbook's own names first: there are few, and they were given.
    const SpreadsheetSheet* sheet = GetActiveSheet();
    for (const NamedRange& named : GetNamedRangeList()) {
        if (named.hidden || Upper(named.name).rfind(typed, 0) != 0) continue;
        if (!named.sheetScope.empty() && (!sheet || named.sheetScope != sheet->GetName())) continue;
        if (Upper(named.name) == typed) return {};   // typed in full
        items.push_back(AutoCompleteItem(named.name + "  -  " + named.range.ToString(), named.name));
    }
    const FormulaFunctionLibrary& library = formulaEngine_->GetFunctionLibrary();
    std::vector<std::string> names = library.GetFunctionNames();
    // The ones used every day before the rest, so that "=su" and Tab is SUM
    // and not SUBSTITUTE.
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
        const int everydayA = EverydayRank(a), everydayB = EverydayRank(b);
        return everydayA != everydayB ? everydayA < everydayB : a < b;
    });
    for (const std::string& name : names) {
        if (name.rfind(typed, 0) != 0) continue;
        const FunctionDefinition* def = library.GetFunction(name);
        if (!def) continue;
        items.push_back(AutoCompleteItem(def->description.empty() ? name : name + "  -  " + def->description, name + "("));
    }
    return items;
}

bool UltraCanvasSpreadsheet::ApplyFormulaName(const std::string& name) {
    if (!cellEditor) return false;
    std::string text = cellEditor->GetText();
    size_t start = 0, end = 0;
    if (!FormulaNameAtCaret(text, cellEditor->GetCaretPosition(), start, end)) return false;
    std::string inserted = name;
    if (name.back() == '(' && formulaEngine_) {
        // A function without arguments is complete with its brackets.
        const FunctionDefinition* def = formulaEngine_->GetFunctionLibrary().GetFunction(name.substr(0, name.size() - 1));
        if (def && def->args.empty() && def->maxArgs == 0) inserted += ')';
    }
    text.replace(start, end - start, inserted);
    cellEditor->SetText(text);
    cellEditor->SetSelection(start + inserted.size(), start + inserted.size());
    editBuffer_ = text;
    if (onFormulaBarChange) onFormulaBarChange();
    Invalidate();
    return true;
}

void UltraCanvasSpreadsheet::SetFormulaHelpEnabled(bool enabled) {
    formulaHelpEnabled_ = enabled;
    if (cellEditor && !enabled) cellEditor->CloseAutocompletePopup();
    UpdateFormulaHelp();
    Invalidate();
}

void UltraCanvasSpreadsheet::RenderFunctionHint(IRenderContext* ctx) {
    if (!cellEditor || !formulaEngine_) return;
    // A caret moved inside the editor repainted only the editor; the hint
    // beside it needs the whole grid repainted once.
    const size_t caret = cellEditor->GetCaretPosition();
    if (caret != functionHintCaret_) {
        functionHintCaret_ = caret;
        Invalidate();
    }
    if (cellEditor->IsPopupOpen()) return;   // the list of names has the place
    const std::string& text = cellEditor->GetText();
    if (text.empty() || text[0] != '=') return;
    std::string name;
    int argIndex = 0;
    if (!FindFormulaCallAtCaret(text, caret, name, argIndex)) return;
    const FormulaFunctionLibrary& library = formulaEngine_->GetFunctionLibrary();
    const FunctionDefinition* def = library.GetFunction(name);
    if (!def) return;
    const std::vector<std::string> args = library.GetSignatureArguments(name);
    // Past the named arguments of a function that takes more, "..." is the
    // argument being typed.
    const int current = args.empty() ? -1 : std::min(argIndex, static_cast<int>(args.size()) - 1);

    // The signature as pieces: plain, the current argument bold, plain.
    struct Piece { std::string text; bool bold; };
    std::vector<Piece> pieces;
    pieces.push_back({ def->name + "(", false });
    for (int i = 0; i < static_cast<int>(args.size()); ++i) {
        if (i) pieces.push_back({ ", ", false });
        pieces.push_back({ args[static_cast<size_t>(i)], i == current });
    }
    pieces.push_back({ ")", false });

    // Under it: what the function does, what the argument at the caret is, and
    // the range Tab takes.
    struct Line { std::string text; Color color; };
    std::vector<Line> lines;
    if (!def->description.empty()) lines.push_back({ def->description, style_.hintMutedColor });
    if (const FunctionArgDef* arg = ArgumentAt(*def, argIndex)) {
        std::string help = arg->name + ": " + FormulaArgumentHelp(def->name, arg->name);
        if (arg->optional || argIndex >= static_cast<int>(def->args.size())) help += " " + Tr("(may be left out)");
        lines.push_back({ help, style_.hintArgumentColor });
    }
    if (!proposedArgument_.empty()) lines.push_back({ TrF("Tab or Enter: {0}", proposedArgument_), style_.hintMutedColor });

    ctx->PushState();
    ctx->SetFontSize(11);
    auto widthOf = [&](const Piece& p) {
        ctx->SetFontFace("Arial", p.bold ? FontWeight::Bold : FontWeight::Normal, FontSlant::Normal);
        return ctx->GetTextLineWidth(p.text);
    };
    int widest = 0;
    for (const auto& p : pieces) widest += widthOf(p);
    ctx->SetFontFace("Arial", FontWeight::Normal, FontSlant::Normal);
    for (const auto& line : lines) widest = std::max(widest, static_cast<int>(ctx->GetTextLineWidth(line.text)));
    const int lineH = std::max(14, static_cast<int>(ctx->GetTextLineHeight("Ag")));
    const int pad = 5;
    int boxW = widest + 2 * pad;
    const int boxH = (1 + static_cast<int>(lines.size())) * lineH + 2 * pad;

    // Under the editor, kept inside the grid; above it where the grid ends.
    const Rect2Df editor = EditorRect();
    boxW = std::min(boxW, static_cast<int>(GetWidth()) - 4);
    const int x = std::max(2, std::min(static_cast<int>(editor.x) - 3, static_cast<int>(GetWidth()) - boxW - 2));
    int y = static_cast<int>(editor.y + editor.height) + 4;
    if (y + boxH > static_cast<int>(GetHeight()) && editor.y - 4 - boxH >= 0) y = static_cast<int>(editor.y) - 4 - boxH;

    ctx->SetFillPaint(style_.hintBackgroundColor);
    ctx->FillRectangle(Rect2Df(x, y, boxW, boxH));
    ctx->SetStrokePaint(style_.controlBorderColor);
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawRectangle(Rect2Df(x, y, boxW, boxH));
    ctx->ClipRect(Rect2Df(x + 1, y + 1, boxW - 2, boxH - 2));

    int tx = x + pad;
    ctx->SetTextPaint(style_.textColor);
    for (const auto& p : pieces) {
        const int w = widthOf(p);
        ctx->DrawText(p.text, Point2Df(tx, y + pad));
        tx += w;
    }
    ctx->SetFontFace("Arial", FontWeight::Normal, FontSlant::Normal);
    int ty = y + pad;
    for (const auto& line : lines) {
        ty += lineH;
        ctx->SetTextPaint(line.color);
        ctx->DrawText(line.text, Point2Df(x + pad, ty));
    }
    ctx->PopState();
}

// ============================================================================
// THE CELLS A FORMULA READS
// ============================================================================

void UltraCanvasSpreadsheet::RenderFormulaRangeHighlights(IRenderContext* ctx) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;

    // The cells and ranges of the formula being typed (in the cell or the
    // formula bar), or, when not editing, of the one in the active cell. They
    // are read off the text, piece by piece: a formula still being typed -
    // "=SUM(E2:E6" while the range is dragged - is not a whole one yet, and
    // the reference must show from the first cell on.
    std::string text;
    const bool editing = IsEditing();
    if (editing) {
        text = editBuffer_;
    } else {
        const CellAddress active = sheet->GetSelection().activeCell;
        const SpreadsheetCell* cell = sheet->GetCellIfExists(active.row, active.col);
        if (cell && cell->HasFormula()) text = cell->GetFormulaText();
    }
    if (text.size() < 2 || text[0] != '=') return;

    struct Read { CellRange range; bool pointed; };
    std::vector<Read> reads;
    const bool pointing = editing && IsPointedReferenceLive();
    auto add = [&](CellRange range, const std::string& sheetName, int position) {
        if (!sheetName.empty() && sheetName != sheet->GetName()) return;   // on another sheet
        range.Normalize();
        if (!range.start.IsValid()) return;
        reads.push_back({ range, pointing && static_cast<size_t>(position) == pointRefStart_ });
    };
    for (const FormulaToken& token : FormulaTokenizer(text).Tokenize()) {
        if (token.type == FormulaTokenType::RangeRef) {
            add(token.rangeRef, token.rangeRef.start.sheetName, token.position);
        } else if (token.type == FormulaTokenType::CellRef) {
            add(CellRange(token.cellRef), token.cellRef.sheetName, token.position);
        }
    }
    if (reads.empty()) return;

    // Clip to the cell area so highlights never spill over the headers.
    ctx->PushState();
    ctx->ClipRect(CellAreaRect());

    // A small palette so several ranges read as distinct, as the coloured
    // precedents desktop spreadsheets draw while a formula is edited.
    static const Color palette[] = {
        Color(0, 120, 215), Color(216, 80, 0), Color(16, 124, 16),
        Color(136, 23, 152), Color(193, 0, 90)
    };
    size_t colorIndex = 0;
    for (const Read& read : reads) {
        const Color base = AdaptDocumentColorToPage(palette[colorIndex++ % (sizeof(palette) / sizeof(palette[0]))],
                                                    style_.pageColor, style_.textColor);
        const Point2Di topLeft = CellToScreen(read.range.start.row, read.range.start.col);
        const Point2Di bottomRight = CellToScreen(read.range.end.row + 1, read.range.end.col + 1);
        const Rect2Df rect(topLeft.x, topLeft.y, bottomRight.x - topLeft.x, bottomRight.y - topLeft.y);

        Color fill = base;
        fill.a = 36;   // translucent tint over the covered cells
        ctx->SetFillPaint(fill);
        ctx->FillRectangle(rect);
        ctx->SetStrokePaint(base);
        // The one being pointed at with the mouse stands out.
        ctx->SetStrokeWidth(read.pointed ? 2.5f : 1.5f);
        ctx->DrawRectangle(rect);
    }
    ctx->PopState();
}

} // namespace UltraCanvas

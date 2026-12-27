// core/UltraCanvasSpreadsheetFormula.cpp
// Formula engine implementation - parser, evaluator, and function library.
// The functions live in UltraCanvasSpreadsheetFormulaFunctions.cpp, the
// conversion and comparison rules in UltraCanvasSpreadsheetFormulaValues.cpp.
// Version: 1.5.0 - ROW, COLUMN, OFFSET, INDIRECT: an expression's cells as a result (EvaluateReference),
//                  of which OFFSET(A1,{0;1},0) gives several; A1:INDEX(A:A,9)
// Version: 1.4.0 - every operator checked against LibreOffice and Excel: 2^3^2 is 64; a text that is
//                  no number is #VALUE! in a calculation; comparison across types and to 15 digits;
//                  a result too large is #NUM!; =A1 of an empty cell is 0; IF, IFERROR, IFS, SWITCH
//                  and CHOOSE evaluate only what they give; an old file's formula intersects a
//                  range inside a function's argument too; whole columns and rows, read as far as
//                  cells are in use
// Version: 1.3.0 - arrays and spills: array constants, element-wise operators and functions, A1#,
//                  @, LET / LAMBDA, omitted arguments; spills (#SPILL!) and fixed array formulas
// Version: 1.2.0 - Recalculate follows changes to every formula that reads them, through chains and
//                  across sheets (it recalculated only formulas already marked dirty)
// Version: 1.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
//
// NOTE: The tokenizer, FormulaNode factories, FormulaValue/FormulaToken
// factories, SpreadsheetFormula::Parse/CollectDependencies/DependsOn, and
// several SpreadsheetFormulaEngine methods are defined INLINE in the header.
// This file implements only the remaining (non-inline) declarations.

#include "UltraCanvasSpreadsheetFormula.h"
#include "UltraCanvasSpreadsheetFormulaValues.h"
#include <stdexcept>
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetSheet.h"
#include "UltraCanvasSpreadsheetCell.h"
#include <cctype>
#include <cmath>
#include <optional>
#include <utility>
#include <unordered_map>
#include <algorithm>

namespace UltraCanvas {

// ============================================================================
// REFERENCES IN A FORMULA'S TEXT
// ============================================================================

bool FormulaTokenizer::ReadReference(FormulaToken& token) {
    const std::string& f = formula_;
    const size_t n = f.size();

    // The index behind a sheet's name and its '.' or '!' at i; i itself when
    // there is no sheet.
    auto behindSheet = [&](size_t i, std::string& name) -> size_t {
        name.clear();
        size_t k = i;
        if (k < n && f[k] == '$') ++k;   // $Sheet1.A1, as LibreOffice writes it
        if (k < n && f[k] == '\'') {
            bool closed = false;
            for (++k; k < n && !closed; ++k) {
                if (f[k] != '\'') name += f[k];
                else if (k + 1 < n && f[k + 1] == '\'') { name += '\''; ++k; }
                else closed = true;
            }
            if (!closed) { name.clear(); return i; }
        } else {
            bool letter = false;
            while (k < n && IsAlphaNum(f[k]) && !IsNoBreakSpace(k)) { letter = letter || IsAlpha(f[k]); name += f[k++]; }
            // 2016.5 is a number, not a cell of the sheet 2016.
            if (!letter && (k >= n || f[k] != '!')) { name.clear(); return i; }
        }
        if (k < n && (f[k] == '.' || f[k] == '!')) return k + 1;
        name.clear();
        return i;
    };

    enum class Part { Nothing, Cell, Column, Row };
    auto readPart = [&](size_t i, CellAddress& at, size_t& end) -> Part {
        size_t k = i;
        const bool firstAbsolute = k < n && f[k] == '$';
        if (firstAbsolute) ++k;
        std::string letters, digits;
        while (k < n && std::isalpha(static_cast<unsigned char>(f[k])) && letters.size() < 4) letters += f[k++];
        bool rowAbsolute = firstAbsolute && letters.empty();
        if (!letters.empty() && k < n && f[k] == '$') { rowAbsolute = true; ++k; }
        while (k < n && IsDigit(f[k]) && digits.size() < 8) digits += f[k++];
        if (letters.empty() && digits.empty()) return Part::Nothing;
        if (rowAbsolute && digits.empty()) return Part::Nothing;              // A$
        // Part of a longer name, or a function: LOG10(.
        if (k < n && (IsAlphaNum(f[k]) || f[k] == '$' || f[k] == '.' || f[k] == '!') && !IsNoBreakSpace(k)) return Part::Nothing;
        size_t next = k;
        while (next < n && (f[next] == ' ' || f[next] == '\t')) ++next;
        if (next < n && f[next] == '(' && !letters.empty()) return Part::Nothing;
        if (letters.size() > 3 || digits.size() > 7) return Part::Nothing;
        at = CellAddress();
        if (!letters.empty()) {
            at.col = CellAddress::LetterToColumn(letters);
            if (firstAbsolute) at.colRef = ReferenceType::Absolute;
            if (at.col < 0 || at.col >= SpreadsheetLimits::MaxColumns) return Part::Nothing;
        }
        if (!digits.empty()) {
            at.row = std::stoi(digits) - 1;
            if (rowAbsolute) at.rowRef = ReferenceType::Absolute;
            if (at.row < 0 || at.row >= SpreadsheetLimits::MaxRows) return Part::Nothing;
        }
        end = k;
        return letters.empty() ? Part::Row : digits.empty() ? Part::Column : Part::Cell;
    };

    std::string sheet;
    CellAddress first, last;
    size_t end = 0;
    Part part = readPart(behindSheet(pos_, sheet), first, end);
    if (part == Part::Nothing && !sheet.empty()) {   // STDEV.S( is no sheet
        sheet.clear();
        part = readPart(pos_, first, end);
    }
    if (part == Part::Nothing) return false;

    const int start = static_cast<int>(pos_);
    first.sheetName = sheet;
    if (end < n && f[end] == ':') {
        std::string farSheet;
        size_t at = behindSheet(end + 1, farSheet), farEnd = 0;
        if (farSheet.empty() && at < n && f[at] == '.') ++at;   // OpenDocument's [Sheet1.A1:.B2]
        if (readPart(at, last, farEnd) == part) {
            pos_ = farEnd;
            auto same = [](std::string a, std::string b) { return FormulaLowerText(a) == FormulaLowerText(b); };
            if (!farSheet.empty() && !same(farSheet, sheet)) {   // cells of several sheets
                token = FormulaToken::Error(CellErrorType::ReferenceError, start);
                return true;
            }
            last.sheetName = sheet;
            if (part == Part::Column) {
                last.row = SpreadsheetLimits::MaxRows - 1;
                first.rowRef = last.rowRef = ReferenceType::Absolute;
            } else if (part == Part::Row) {
                last.col = SpreadsheetLimits::MaxColumns - 1;
                first.colRef = last.colRef = ReferenceType::Absolute;
            }
            token = FormulaToken::RangeReference(CellRange(first, last), start);
            return true;
        }
    }
    if (part != Part::Cell) return false;
    pos_ = end;
    token = FormulaToken::CellReference(first, start);
    if (Peek() == '#') {   // A1#: the array spilled from A1
        Advance();
        token.type = FormulaTokenType::SpillRef;
    }
    return true;
}

// ============================================================================
// FORMULA PARSER
//
// FormulaParser::Parse takes the token vector as an argument (there is no
// token-taking constructor). It stores into tokens_/pos_ and returns the AST.
// ============================================================================

std::unique_ptr<FormulaNode> FormulaParser::Parse(const std::vector<FormulaToken>& tokens) {
    tokens_ = tokens;
    pos_ = 0;
    errorMessage_.clear();

    if (tokens_.empty()) {
        Error("Empty formula");
        return nullptr;
    }

    try {
        auto result = ParseExpression();
        if (!result) return nullptr;
        if (!IsAtEnd()) {
            Error("Unexpected token at end of formula");
            return nullptr;
        }
        return result;
    } catch (const std::exception& e) {
        errorMessage_ = e.what();
        return nullptr;
    } catch (...) {
        errorMessage_ = "Parse error";
        return nullptr;
    }
}

const FormulaToken& FormulaParser::Current() const {
    return tokens_[pos_];
}

const FormulaToken& FormulaParser::Peek() const {
    if (pos_ + 1 < tokens_.size()) return tokens_[pos_ + 1];
    return tokens_.back();
}

bool FormulaParser::IsAtEnd() const {
    return Current().type == FormulaTokenType::EndOfFormula;
}

bool FormulaParser::Check(FormulaTokenType type) const {
    return Current().type == type;
}

bool FormulaParser::Match(FormulaTokenType type) {
    if (Check(type)) {
        Advance();
        return true;
    }
    return false;
}

void FormulaParser::Advance() {
    if (pos_ + 1 < tokens_.size()) ++pos_;
}

void FormulaParser::Error(const std::string& message) {
    if (errorMessage_.empty()) errorMessage_ = message;
}

std::unique_ptr<FormulaNode> FormulaParser::ParseExpression() {
    return ParseComparison();
}

std::unique_ptr<FormulaNode> FormulaParser::ParseComparison() {
    auto left = ParseConcatenation();
    if (!left) return nullptr;

    while (Check(FormulaTokenType::Operator)) {
        const std::string& op = Current().text;
        if (op == "=" || op == "<>" || op == "<" || op == ">" || op == "<=" || op == ">=") {
            Advance();
            auto right = ParseConcatenation();
            if (!right) return nullptr;
            left = FormulaNode::BinaryOperation(op, std::move(left), std::move(right));
        } else {
            break;
        }
    }
    return left;
}

std::unique_ptr<FormulaNode> FormulaParser::ParseConcatenation() {
    auto left = ParseAddition();
    if (!left) return nullptr;

    while (Check(FormulaTokenType::Operator) && Current().text == "&") {
        Advance();
        auto right = ParseAddition();
        if (!right) return nullptr;
        left = FormulaNode::BinaryOperation("&", std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<FormulaNode> FormulaParser::ParseAddition() {
    auto left = ParseMultiplication();
    if (!left) return nullptr;

    while (Check(FormulaTokenType::Operator)) {
        const std::string& op = Current().text;
        if (op == "+" || op == "-") {
            Advance();
            auto right = ParseMultiplication();
            if (!right) return nullptr;
            left = FormulaNode::BinaryOperation(op, std::move(left), std::move(right));
        } else {
            break;
        }
    }
    return left;
}

std::unique_ptr<FormulaNode> FormulaParser::ParseMultiplication() {
    auto left = ParsePower();
    if (!left) return nullptr;

    while (Check(FormulaTokenType::Operator)) {
        const std::string& op = Current().text;
        if (op == "*" || op == "/") {
            Advance();
            auto right = ParsePower();
            if (!right) return nullptr;
            left = FormulaNode::BinaryOperation(op, std::move(left), std::move(right));
        } else {
            break;
        }
    }
    return left;
}

std::unique_ptr<FormulaNode> FormulaParser::ParsePower() {
    auto left = ParseUnary();
    if (!left) return nullptr;

    // From left to right, as every spreadsheet reads it: 2^3^2 is (2^3)^2.
    while (Check(FormulaTokenType::Operator) && Current().text == "^") {
        Advance();
        auto right = ParseUnary();
        if (!right) return nullptr;
        left = FormulaNode::BinaryOperation("^", std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<FormulaNode> FormulaParser::ParseUnary() {
    if (Check(FormulaTokenType::Operator)) {
        const std::string& op = Current().text;
        if (op == "+" || op == "-" || op == "@") {   // @: implicit intersection
            Advance();
            auto operand = ParseUnary();
            if (!operand) return nullptr;
            return FormulaNode::UnaryOperation(op, std::move(operand));
        }
    }
    return ParsePercent();
}

std::unique_ptr<FormulaNode> FormulaParser::ParsePercent() {
    auto operand = ParseRange();
    if (!operand) return nullptr;

    while (Check(FormulaTokenType::Operator) && Current().text == "%") {
        Advance();
        operand = FormulaNode::UnaryOperation("%", std::move(operand));
    }
    return operand;
}

std::unique_ptr<FormulaNode> FormulaParser::ParseRange() {
    auto left = ParsePrimary();
    while (left && Check(FormulaTokenType::Colon)) {
        Advance();
        auto right = ParsePrimary();
        if (!right) return nullptr;
        left = FormulaNode::BinaryOperation(":", std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<FormulaNode> FormulaParser::ParsePrimary() {
    const FormulaToken& token = Current();

    switch (token.type) {
        case FormulaTokenType::Number:
            Advance();
            return FormulaNode::Literal(FormulaValue::Number(token.numValue));

        case FormulaTokenType::String:
            Advance();
            return FormulaNode::Literal(FormulaValue::Text(token.text));

        case FormulaTokenType::Boolean:
            Advance();
            return FormulaNode::Literal(FormulaValue::Boolean(token.boolValue));

        case FormulaTokenType::Error:
            Advance();
            return FormulaNode::Literal(FormulaValue::Error(token.errorValue));

        case FormulaTokenType::CellRef:
            Advance();
            return FormulaNode::CellReference(token.cellRef);

        case FormulaTokenType::RangeRef:
            Advance();
            return FormulaNode::RangeReference(token.rangeRef);

        case FormulaTokenType::NamedRef:
            Advance();
            return FormulaNode::NamedReference(token.text);

        case FormulaTokenType::Function: {
            std::string name = token.text;
            Advance();  // consume function name token
            // The inline tokenizer decides function vs. cell-ref based on a
            // trailing '('. Because identifiers that contain digits but are
            // ALSO valid cell references (e.g. LOG10 -> column LOG row 10) are
            // emitted as CellRef tokens, we cannot fully fix function names
            // with digits here. Where the tokenizer DOES hand us a Function
            // token (followed by '('), names with digits such as ATAN2 / LOG10
            // are handled correctly as function calls.
            auto call = ParseFunctionCall(name);
            // LAMBDA(x, x*2)(5): the LAMBDA called on the spot.
            while (call && Check(FormulaTokenType::LeftParen)) {
                Advance();
                std::vector<std::unique_ptr<FormulaNode>> args;
                args.push_back(std::move(call));
                if (!ParseArguments(args)) return nullptr;
                call = std::make_unique<FormulaNode>(FormulaNodeType::Invoke);
                call->children = std::move(args);
            }
            return call;
        }

        case FormulaTokenType::SpillRef: {
            Advance();
            auto node = FormulaNode::CellReference(token.cellRef);
            node->nodeType = FormulaNodeType::SpillRef;
            return node;
        }

        case FormulaTokenType::LeftBrace:
            return ParseArrayLiteral();

        case FormulaTokenType::LeftParen: {
            Advance();
            auto expr = ParseExpression();
            if (!expr) return nullptr;
            if (!Check(FormulaTokenType::RightParen)) {
                Error("Expected ')'");
                return nullptr;
            }
            Advance();
            return expr;
        }

        default:
            Error("Unexpected token");
            return nullptr;
    }
}

bool FormulaParser::ParseArguments(std::vector<std::unique_ptr<FormulaNode>>& args) {
    auto isSeparator = [this]() {
        return Check(FormulaTokenType::Comma) || Check(FormulaTokenType::Semicolon);
    };
    if (!Check(FormulaTokenType::RightParen)) {
        while (true) {
            // An argument left out - (3,,10), (1,) - is empty: the function
            // takes its default for it.
            if (isSeparator() || Check(FormulaTokenType::RightParen)) {
                args.push_back(FormulaNode::Literal(FormulaValue::Empty()));
            } else {
                auto arg = ParseExpression();
                if (!arg) return false;
                args.push_back(std::move(arg));
            }
            if (!isSeparator()) break;
            Advance();
        }
    }
    if (!Check(FormulaTokenType::RightParen)) {
        Error("Expected ')' to close function call");
        return false;
    }
    Advance();  // consume ')'
    return true;
}

std::unique_ptr<FormulaNode> FormulaParser::ParseFunctionCall(const std::string& name) {
    if (!Check(FormulaTokenType::LeftParen)) {
        Error("Expected '(' after function name");
        return nullptr;
    }
    Advance();  // consume '('

    std::vector<std::unique_ptr<FormulaNode>> args;
    if (!ParseArguments(args)) return nullptr;

    // Function names are matched case-insensitively by the library; the inline
    // tokenizer preserves the original case, so leave the name as-is.
    return FormulaNode::Function(name, std::move(args));
}

std::unique_ptr<FormulaNode> FormulaParser::ParseArrayLiteral() {
    Advance();  // consume '{'
    auto node = std::make_unique<FormulaNode>(FormulaNodeType::Array);
    int rows = 0, cols = -1, inRow = 0;
    while (true) {
        // One constant: a number (with a sign), text, TRUE / FALSE, an error.
        bool negative = false;
        while (Check(FormulaTokenType::Operator) && (Current().text == "-" || Current().text == "+")) {
            if (Current().text == "-") negative = !negative;
            Advance();
        }
        const FormulaToken& t = Current();
        FormulaValue v;
        switch (t.type) {
            case FormulaTokenType::Number: v = FormulaValue::Number(negative ? -t.numValue : t.numValue); break;
            case FormulaTokenType::String: v = FormulaValue::Text(t.text); break;
            case FormulaTokenType::Boolean: v = FormulaValue::Boolean(t.boolValue); break;
            case FormulaTokenType::Error: v = FormulaValue::Error(t.errorValue); break;
            default:
                Error("An array constant holds numbers, text, TRUE / FALSE or errors only");
                return nullptr;
        }
        Advance();
        node->children.push_back(FormulaNode::Literal(v));
        ++inRow;
        if (Check(FormulaTokenType::Comma)) {           // next column
            Advance();
            continue;
        }
        if (Check(FormulaTokenType::Semicolon) || Check(FormulaTokenType::RightBrace)) {
            if (cols >= 0 && inRow != cols) {
                Error("Every row of an array constant has the same number of values");
                return nullptr;
            }
            cols = inRow;
            inRow = 0;
            ++rows;
            const bool end = Check(FormulaTokenType::RightBrace);
            Advance();
            if (end) break;
            continue;
        }
        Error("Expected ',', ';' or '}' in an array constant");
        return nullptr;
    }
    node->arrayRows = rows;
    node->arrayCols = cols;
    return node;
}

// ============================================================================
// FORMULA FUNCTION LIBRARY
// ============================================================================

FormulaFunctionLibrary::FormulaFunctionLibrary() {
    RegisterBuiltInFunctions();
    ApplyArgumentNames();
    ApplyArrayBehaviour();
}

std::vector<std::string> FormulaFunctionLibrary::GetSignatureArguments(const std::string& name) const {
    std::vector<std::string> parts;
    const FunctionDefinition* def = GetFunction(name);
    if (!def) return parts;
    for (const auto& arg : def->args) {
        parts.push_back(arg.optional ? "[" + arg.name + "]" : arg.name);
    }
    if (def->maxArgs < 0 || def->maxArgs > static_cast<int>(def->args.size())) parts.push_back("...");
    return parts;
}

std::string FormulaFunctionLibrary::GetSignature(const std::string& name) const {
    const FunctionDefinition* def = GetFunction(name);
    if (!def) return std::string();
    std::string text = def->name + "(";
    const auto parts = GetSignatureArguments(name);
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) text += ", ";
        text += parts[i];
    }
    return text + ")";
}

bool FindFormulaCallAtCaret(const std::string& formula, size_t caret,
                            std::string& functionName, int& argumentIndex) {
    struct Frame { std::string name; int arg = 0; bool array = false; };
    std::vector<Frame> stack;
    caret = std::min(caret, formula.size());
    char quote = 0;   // inside "text" or 'sheet name'
    for (size_t i = 0; i < caret; ++i) {
        const char c = formula[i];
        if (quote) {
            if (c == quote) quote = 0;   // a doubled quote reopens at once
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '(') {
            size_t start = i;
            while (start > 0 && (std::isalnum(static_cast<unsigned char>(formula[start - 1])) ||
                                 formula[start - 1] == '.' || formula[start - 1] == '_')) {
                --start;
            }
            std::string name = formula.substr(start, i - start);
            if (!name.empty() && !std::isalpha(static_cast<unsigned char>(name[0]))) name.clear();
            std::transform(name.begin(), name.end(), name.begin(), ::toupper);
            stack.push_back({ name, 0, false });
        } else if (c == '{') {
            stack.push_back({ std::string(), 0, true });
        } else if (c == ')' || c == '}') {
            if (!stack.empty()) stack.pop_back();
        } else if ((c == ',' || c == ';') && !stack.empty() && !stack.back().array) {
            ++stack.back().arg;
        }
    }
    // The innermost named call; a group in it is part of its argument.
    for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
        if (!it->name.empty()) {
            functionName = it->name;
            argumentIndex = it->arg;
            return true;
        }
    }
    return false;
}

void FormulaFunctionLibrary::RegisterFunction(const FunctionDefinition& def) {
    std::string name = def.name;
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    functions_[name] = def;
}

const FunctionDefinition* FormulaFunctionLibrary::GetFunction(const std::string& name) const {
    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    auto it = functions_.find(upper);
    return it != functions_.end() ? &it->second : nullptr;
}

bool FormulaFunctionLibrary::HasFunction(const std::string& name) const {
    return GetFunction(name) != nullptr;
}

std::vector<std::string> FormulaFunctionLibrary::GetFunctionNames() const {
    std::vector<std::string> names;
    names.reserve(functions_.size());
    for (const auto& [name, def] : functions_) {
        names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<std::string> FormulaFunctionLibrary::GetFunctionsByCategory(const std::string& category) const {
    std::vector<std::string> names;
    for (const auto& [name, def] : functions_) {
        if (def.category == category) names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

// ============================================================================
// FORMULA EVALUATOR
// ============================================================================

FormulaEvaluator::FormulaEvaluator(FormulaFunctionLibrary& library)
    : functionLibrary_(library)
{
}

namespace {

std::string UpperName(const std::string& name) {
    std::string upper = name;
    for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return upper;
}

// A calculated number; one too large for a number is #NUM!.
FormulaValue NumberResult(double v) {
    return std::isfinite(v) ? FormulaValue::Number(v) : FormulaValue::Error(CellErrorType::NumError);
}

// Restores a value when the scope ends - also when an implementation throws.
template <typename T>
struct ScopedValue {
    T& slot;
    T saved;
    ScopedValue(T& s, T value) : slot(s), saved(std::move(s)) { slot = std::move(value); }
    ~ScopedValue() { slot = std::move(saved); }
    ScopedValue(const ScopedValue&) = delete;
    ScopedValue& operator=(const ScopedValue&) = delete;
};

} // namespace

FormulaValue FormulaEvaluator::Evaluate(const SpreadsheetFormula& formula) {
    if (!formula.IsValid()) return FormulaValue::Error(CellErrorType::NameError);
    ScopedValue<CellAddress> cellScope(formulaCell_, formula.GetOwnerCell());   // =MOD(ROW(),2)=0
    FormulaValue v = Evaluate(formula.GetAST());
    return v.TopLeft();
}

FormulaValue FormulaEvaluator::EvaluateArrayFormula(const SpreadsheetFormula& formula, const CellAddress& at,
                                                    bool implicitIntersection, int fillsRows, int fillsCols) {
    if (!formula.IsValid()) return FormulaValue::Error(CellErrorType::NameError);
    // A cell calculated while another is (a reference to a dirty formula)
    // has its own context; the other's is restored afterwards.
    ScopedValue<CellAddress> cellScope(formulaCell_, at);
    ScopedValue<int> rowsScope(formulaRows_, fillsRows);
    ScopedValue<int> colsScope(formulaCols_, fillsCols);
    ScopedValue<bool> intersectScope(implicitIntersection_, implicitIntersection);
    ScopedValue<bool> contextScope(arrayContext_, false);
    ScopedValue<bool> keepScope(keepRange_, false);
    ScopedValue<std::vector<std::pair<std::string, FormulaValue>>> namesScope(localNames_, {});
    FormulaValue v = Evaluate(formula.GetAST());
    if (v.IsLambda()) return FormulaValue::Error(CellErrorType::Calc);   // a LAMBDA never called
    if (implicitIntersection && v.IsArray()) return v.TopLeft();
    return v;
}

FormulaValue FormulaEvaluator::Evaluate(const FormulaNode* node) {
    if (!node) return FormulaValue::Empty();
    // Said about this node only, not about what it is made of.
    const bool keepRange = std::exchange(keepRange_, false);

    switch (node->nodeType) {
        case FormulaNodeType::Literal:
            return EvaluateLiteral(node);
        case FormulaNodeType::CellRef:
            return EvaluateCellRef(node);
        case FormulaNodeType::RangeRef:
            return RangeValue(node->rangeRef, keepRange);
        case FormulaNodeType::BinaryOp:
            if (node->op == ":") return ReferenceValue(EvaluateReference(node), keepRange);
            return EvaluateBinaryOp(node);
        case FormulaNodeType::UnaryOp:
            return EvaluateUnaryOp(node);
        case FormulaNodeType::FunctionCall: {
            FormulaValue chosen;
            if (EvaluateChoice(node, UpperName(node->functionName), keepRange, chosen)) return chosen;
            if (CalculatesReference(node)) return ReferenceValue(EvaluateReference(node), keepRange);
            return EvaluateFunction(node);
        }
        case FormulaNodeType::Array:
            return EvaluateArrayLiteral(node);
        case FormulaNodeType::Invoke:
            return EvaluateInvoke(node);
        case FormulaNodeType::SpillRef: {
            const CellRange range = ResolveSpillRange(node->cellRef);
            if (!range.IsValid()) return FormulaValue::Error(CellErrorType::ReferenceError);
            return RangeValue(range, keepRange);
        }
        case FormulaNodeType::NamedRef: {
            if (const FormulaValue* local = FindLocalName(UpperName(node->namedRef))) return *local;
            CellRange range = GetNamedRange(node->namedRef);
            if (!range.IsValid()) return FormulaValue::Error(NamedRangeError(node->namedRef));
            return RangeValue(range, keepRange);
        }
        default:
            return FormulaValue::Error(CellErrorType::ValueError);
    }
}

const FormulaValue* FormulaEvaluator::FindLocalName(const std::string& name) const {
    for (auto it = localNames_.rbegin(); it != localNames_.rend(); ++it) {
        if (it->first == name) return &it->second;
    }
    return nullptr;
}

CellRange FormulaEvaluator::UsedPart(const CellRange& range) const {
    const bool toLastRow = range.end.row >= SpreadsheetLimits::MaxRows - 1;
    const bool toLastCol = range.end.col >= SpreadsheetLimits::MaxColumns - 1;
    if (!toLastRow && !toLastCol) return range;
    int lastRow = 0, lastCol = 0;
    auto widen = [&](const SpreadsheetSheet* sheet) {
        if (!sheet) return;
        const CellRange used = sheet->GetUsedRange();
        lastRow = std::max(lastRow, used.end.row);
        lastCol = std::max(lastCol, used.end.col);
    };
    widen(currentSheet_);
    for (int s = 0; spreadsheet_ && s < spreadsheet_->GetSheetCount(); ++s) widen(spreadsheet_->GetSheet(s));
    CellRange part = range;
    if (toLastRow) part.end.row = std::max(range.start.row, std::min(range.end.row, lastRow));
    if (toLastCol) part.end.col = std::max(range.start.col, std::min(range.end.col, lastCol));
    return part;
}

bool FormulaEvaluator::FillsWholeSheet(const FormulaNode* node, bool rows) const {
    if (!node) return false;
    bool byElement = false;
    switch (node->nodeType) {
        case FormulaNodeType::RangeRef:
            return rows ? node->rangeRef.RowCount() >= SpreadsheetLimits::MaxRows
                        : node->rangeRef.ColCount() >= SpreadsheetLimits::MaxColumns;
        case FormulaNodeType::BinaryOp:
            byElement = node->op != ":";
            break;
        case FormulaNodeType::UnaryOp:
            byElement = node->op != "@";
            break;
        case FormulaNodeType::FunctionCall: {
            const std::string name = UpperName(node->functionName);
            const FunctionDefinition* func = functionLibrary_.GetFunction(name);
            byElement = name == (rows ? "ROW" : "COLUMN") || (func && func->elementWise);
            break;
        }
        default:
            break;
    }
    return byElement && std::any_of(node->children.begin(), node->children.end(),
                                    [&](const auto& child) { return FillsWholeSheet(child.get(), rows); });
}

FormulaValue FormulaEvaluator::RangeValue(const CellRange& range, bool keepRange) {
    if (implicitIntersection_ && !arrayContext_ && !keepRange && !range.IsSingleCell()) {
        // Where one value is expected: the cell on the formula's own row (a
        // column of cells) or column (a row of cells); none is #VALUE!.
        const int r = formulaCell_.row, c = formulaCell_.col;
        CellAddress at = range.start;
        if (range.ColCount() == 1 && r >= range.start.row && r <= range.end.row) at.row = r;
        else if (range.RowCount() == 1 && c >= range.start.col && c <= range.end.col) at.col = c;
        else return FormulaValue::Error(CellErrorType::ValueError);
        return GetCellValue(at);
    }
    auto rows = GetRangeValues(UsedPart(range));
    if (rows.empty() || rows.front().empty()) return FormulaValue::Empty();
    if (rows.size() == 1 && rows.front().size() == 1) return rows.front().front();
    const int rowCount = static_cast<int>(rows.size());
    const int colCount = static_cast<int>(rows.front().size());
    std::vector<FormulaValue> cells;
    cells.reserve(static_cast<size_t>(rowCount) * static_cast<size_t>(colCount));
    for (auto& row : rows) {
        for (auto& v : row) cells.push_back(std::move(v));
    }
    return FormulaValue::Array(rowCount, colCount, std::move(cells));
}

FormulaValue FormulaEvaluator::EvaluateArrayLiteral(const FormulaNode* node) {
    std::vector<FormulaValue> cells;
    cells.reserve(node->children.size());
    for (const auto& child : node->children) cells.push_back(Evaluate(child.get()));
    return FormulaValue::Array(node->arrayRows, node->arrayCols, std::move(cells));
}

FormulaValue FormulaEvaluator::ElementWise(
    const std::vector<FormulaValue>& operands,
    const std::function<FormulaValue(const std::vector<FormulaValue>&)>& fn)
{
    int rows = 1, cols = 1;
    for (const FormulaValue& v : operands) {
        rows = std::max(rows, v.ArrayRows());
        cols = std::max(cols, v.ArrayCols());
    }
    std::vector<FormulaValue> cells;
    cells.reserve(static_cast<size_t>(rows) * static_cast<size_t>(cols));
    std::vector<FormulaValue> at(operands.size());
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            bool outside = false;
            for (size_t i = 0; i < operands.size(); ++i) {
                const FormulaValue& v = operands[i];
                if (!v.IsArray()) { at[i] = v; continue; }
                // A single row or column stretches over the other's size.
                const int rr = v.ArrayRows() == 1 ? 0 : r;
                const int cc = v.ArrayCols() == 1 ? 0 : c;
                if (rr >= v.ArrayRows() || cc >= v.ArrayCols()) { outside = true; break; }
                at[i] = v.ArrayAt(rr, cc);
            }
            cells.push_back(outside ? FormulaValue::Error(CellErrorType::NAError) : fn(at));
        }
    }
    return FormulaValue::Array(rows, cols, std::move(cells));
}

FormulaValue FormulaEvaluator::EvaluateLiteral(const FormulaNode* node) {
    return node->literalValue;
}

FormulaValue FormulaEvaluator::EvaluateCellRef(const FormulaNode* node) {
    return GetCellValue(node->cellRef);
}

FormulaValue FormulaEvaluator::EvaluateBinaryOp(const FormulaNode* node) {
    if (node->children.size() < 2) return FormulaValue::Error(CellErrorType::ValueError);
    FormulaValue left = Evaluate(node->children[0].get());
    FormulaValue right = Evaluate(node->children[1].get());
    if (left.IsLambda() || right.IsLambda()) return FormulaValue::Error(CellErrorType::ValueError);

    // An array on either side: the operation element by element.
    if (left.IsArray() || right.IsArray()) {
        const std::string op = node->op;
        return ElementWise({left, right}, [this, &op](const std::vector<FormulaValue>& v) {
            return ApplyBinary(op, v[0], v[1]);
        });
    }
    return ApplyBinary(node->op, left, right);
}

FormulaValue FormulaEvaluator::ApplyBinary(const std::string& op, const FormulaValue& left,
                                           const FormulaValue& right) {
    if (left.IsError()) return left;
    if (right.IsError()) return right;

    if (op == "+") return Add(left, right);
    if (op == "-") return Subtract(left, right);
    if (op == "*") return Multiply(left, right);
    if (op == "/") return Divide(left, right);
    if (op == "^") return Power(left, right);
    if (op == "&") return Concatenate(left, right);
    if (op == "=" || op == "<>" || op == "<" || op == ">" || op == "<=" || op == ">=") {
        return Compare(left, right, op);
    }
    return FormulaValue::Error(CellErrorType::ValueError);
}

FormulaValue FormulaEvaluator::EvaluateUnaryOp(const FormulaNode* node) {
    if (node->children.empty()) return FormulaValue::Error(CellErrorType::ValueError);
    const std::string& op = node->op;
    if (op == "@") {
        // Implicit intersection: a range gives the cell on the formula's row
        // or column, any other array its top-left value.
        ScopedValue<bool> intersect(implicitIntersection_, true);
        ScopedValue<bool> context(arrayContext_, false);
        return Evaluate(node->children[0].get()).TopLeft();
    }
    FormulaValue operand = Evaluate(node->children[0].get());
    if (operand.IsLambda()) return FormulaValue::Error(CellErrorType::ValueError);
    auto apply = [&op](const FormulaValue& v) -> FormulaValue {
        if (v.IsError() || op == "+") return v;   // a plus changes nothing, not even a text
        double n = 0.0;
        const CellErrorType error = FormulaValueToNumber(v, n);
        if (error != CellErrorType::NoError) return FormulaValue::Error(error);
        if (op == "-") return NumberResult(-n);
        if (op == "%") return NumberResult(n / 100.0);
        return FormulaValue::Error(CellErrorType::ValueError);
    };
    if (operand.IsArray()) {
        return ElementWise({operand}, [&apply](const std::vector<FormulaValue>& v) { return apply(v[0]); });
    }
    return apply(operand);
}

FormulaValue FormulaEvaluator::EvaluateLet(const FormulaNode* node) {
    // LET(name1, value1, [name2, value2, ...], calculation)
    const size_t n = node->children.size();
    if (n < 3 || n % 2 == 0) return FormulaValue::Error(CellErrorType::ValueError);
    ScopedValue<std::vector<std::pair<std::string, FormulaValue>>> scope(localNames_, localNames_);
    // LET came with dynamic arrays: a range is an array to it in any file.
    ScopedValue<bool> context(arrayContext_, true);
    for (size_t i = 0; i + 1 < n; i += 2) {
        const FormulaNode* name = node->children[i].get();
        if (name->nodeType != FormulaNodeType::NamedRef) return FormulaValue::Error(CellErrorType::NameError);
        FormulaValue value = EvaluateForName(node->children[i + 1].get());
        localNames_.emplace_back(UpperName(name->namedRef), std::move(value));
    }
    return Evaluate(node->children.back().get());
}

FormulaValue FormulaEvaluator::EvaluateLambda(const FormulaNode* node) {
    // LAMBDA([parameter1, ...], calculation): a value until it is called.
    if (node->children.empty()) return FormulaValue::Error(CellErrorType::ValueError);
    auto lambda = std::make_shared<FormulaLambda>();
    for (size_t i = 0; i + 1 < node->children.size(); ++i) {
        const FormulaNode* name = node->children[i].get();
        if (name->nodeType != FormulaNodeType::NamedRef) return FormulaValue::Error(CellErrorType::ValueError);
        lambda->parameters.push_back(UpperName(name->namedRef));
    }
    lambda->body = node->children.back().get();
    lambda->captured = localNames_;
    FormulaValue v;
    v.lambda = std::move(lambda);
    return v;
}

FormulaValue FormulaEvaluator::CallLambda(const FormulaValue& lambda, const std::vector<FormulaValue>& arguments) {
    if (!lambda.IsLambda()) return FormulaValue::Error(CellErrorType::ValueError);
    const FormulaLambda& l = *lambda.lambda;
    if (arguments.size() != l.parameters.size()) return FormulaValue::Error(CellErrorType::ValueError);
    if (currentDepth_ >= maxRecursionDepth_) return FormulaValue::Error(CellErrorType::NumError);
    ScopedValue<int> depth(currentDepth_, currentDepth_ + 1);
    ScopedValue<std::vector<std::pair<std::string, FormulaValue>>> scope(localNames_, l.captured);
    for (size_t i = 0; i < arguments.size(); ++i) localNames_.emplace_back(l.parameters[i], arguments[i]);
    return Evaluate(l.body);
}

FormulaValue FormulaEvaluator::EvaluateInvoke(const FormulaNode* node) {
    if (node->children.empty()) return FormulaValue::Error(CellErrorType::ValueError);
    const FormulaValue callee = Evaluate(node->children[0].get());
    if (!callee.IsLambda()) return callee.IsError() ? callee : FormulaValue::Error(CellErrorType::ValueError);
    std::vector<FormulaValue> arguments;
    for (size_t i = 1; i < node->children.size(); ++i) arguments.push_back(EvaluateForName(node->children[i].get()));
    return CallLambda(callee, arguments);
}

FormulaValue FormulaEvaluator::EvaluateFunction(const FormulaNode* node) {
    const std::string upper = UpperName(node->functionName);
    if (upper == "LET") return EvaluateLet(node);
    if (upper == "LAMBDA") return EvaluateLambda(node);

    const FunctionDefinition* func = functionLibrary_.GetFunction(node->functionName);
    if (!func) {
        // A LET name (or LAMBDA parameter) holding a LAMBDA: f(2).
        if (const FormulaValue* local = FindLocalName(upper); local && local->IsLambda()) {
            const FormulaValue callee = *local;
            std::vector<FormulaValue> arguments;
            for (const auto& child : node->children) arguments.push_back(EvaluateForName(child.get()));
            return CallLambda(callee, arguments);
        }
        return FormulaValue::Error(CellErrorType::NameError);
    }
    // Where a reference is, not what is in it.
    if (upper == "ROW" || upper == "COLUMN") return EvaluateRowOrColumn(node, upper == "ROW");

    // A function of single values called with arrays: once per element.
    if (func->elementWise) {
        // Where one value is expected a range intersects (a formula from a
        // file without dynamic arrays); otherwise it is an array.
        std::vector<FormulaValue> operands;
        for (const auto& child : node->children) operands.push_back(Evaluate(child.get()));
        return CallPerElement(*func, std::move(operands));
    }

    std::vector<FormulaValue> args;
    std::vector<std::vector<FormulaValue>> rangeArgs;
    std::vector<FunctionCallArgument> order;
    std::vector<std::pair<size_t, FormulaValue>> perElement;   // arrays given for single values
    std::vector<std::pair<size_t, FormulaReference>> perArea;  // arguments that are several areas each

    ScopedValue<bool> context(arrayContext_, arrayContext_ || func->forcesArrays);
    auto asRange = [&](FunctionCallArgument& a, const CellRange& range) {
        a.isRange = a.isReference = true;
        a.index = rangeArgs.size();
        a.range = UsedPart(range);
        a.named = range;
        rangeArgs.push_back(FlattenRange(a.range));
    };
    for (size_t i = 0; i < node->children.size(); ++i) {
        const FormulaNode* child = node->children[i].get();
        FunctionCallArgument a;
        const bool single = func->singleValue && func->singleValue(i);
        const bool local = child->nodeType == FormulaNodeType::NamedRef &&
                           FindLocalName(UpperName(child->namedRef)) != nullptr;
        if (!single && child->nodeType == FormulaNodeType::RangeRef) {
            asRange(a, child->rangeRef);
        } else if (!single && child->nodeType == FormulaNodeType::SpillRef &&
                   ResolveSpillRange(child->cellRef).IsValid()) {
            asRange(a, ResolveSpillRange(child->cellRef));
        } else if (!single && !local && child->nodeType == FormulaNodeType::NamedRef &&
                   GetNamedRange(child->namedRef).IsValid()) {
            asRange(a, GetNamedRange(child->namedRef));
        } else {
            FormulaReference cells;
            if (!single && CalculatesReference(child)) {
                cells = EvaluateReference(child);
                if (cells.IsReference() && !cells.IsOneArea()) {
                    // SUBTOTAL(3, OFFSET(B2, ROW(B2:B9)-2, 0)): each area by itself.
                    a.isRange = a.isReference = true;
                    a.index = rangeArgs.size();
                    rangeArgs.emplace_back();
                    perArea.emplace_back(order.size(), std::move(cells));
                    order.push_back(std::move(a));
                    continue;
                }
                if (cells.IsReference() && !cells.areas.front().range.IsSingleCell()) {
                    asRange(a, cells.areas.front().range);
                    order.push_back(std::move(a));
                    continue;
                }
                if (cells.IsReference()) cells.value = GetCellValue(cells.areas.front().range.start);
            }
            keepRange_ = !single;
            FormulaValue v = cells.IsReference() || !cells.value.IsEmpty() ? cells.value : Evaluate(child);
            keepRange_ = false;
            if (v.IsArray() && !single) {
                // An array is handed on as a range of its shape, so the
                // functions that take ranges (SUM, INDEX, SUMPRODUCT ...)
                // read every value and its rows and columns.
                a.isRange = true;
                a.index = rangeArgs.size();
                a.range = a.named = CellRange(0, 0, v.ArrayRows() - 1, v.ArrayCols() - 1);
                rangeArgs.push_back(v.array->cells);
            } else {
                a.index = args.size();
                if (child->nodeType == FormulaNodeType::CellRef) {
                    a.isReference = true;
                    a.range.start = a.range.end = child->cellRef;
                } else if (cells.IsReference()) {
                    a.isReference = true;
                    a.range = cells.areas.front().range;
                } else if (v.IsEmpty() && child->nodeType != FormulaNodeType::Literal) {
                    a.isReference = true;   // an empty cell a function gave
                    a.range = CellRange(-1, -1, -1, -1);
                }
                if (v.IsArray()) perElement.emplace_back(a.index, v);
                args.push_back(v.IsArray() ? v.TopLeft() : std::move(v));
            }
        }
        order.push_back(std::move(a));
    }

    // The arguments are evaluated (nested calls included) before this call's
    // order is published, and the outer call's is restored afterwards - also
    // when the implementation throws.
    struct Publish {
        std::vector<FunctionCallArgument>& slot;
        std::vector<FunctionCallArgument>& saved;
        Publish(std::vector<FunctionCallArgument>& s, std::vector<FunctionCallArgument>& o)
            : slot(s), saved(o) { std::swap(slot, saved); }
        ~Publish() { std::swap(slot, saved); }
    } publish(callArguments_, order);
    if (perElement.empty() && perArea.empty()) return func->implementation(args, rangeArgs, this);

    std::vector<FormulaValue> operands;
    for (const auto& [index, value] : perElement) operands.push_back(value);
    for (const auto& [position, cells] : perArea) {   // the areas by their numbers
        std::vector<FormulaValue> numbers;
        for (size_t k = 0; k < cells.areas.size(); ++k) numbers.push_back(FormulaValue::Number(static_cast<double>(k)));
        operands.push_back(FormulaValue::Array(cells.rows, cells.cols, std::move(numbers)));
    }
    return ElementWise(operands, [&](const std::vector<FormulaValue>& values) {
        for (size_t k = 0; k < perElement.size(); ++k) args[perElement[k].first] = values[k];
        for (size_t k = 0; k < perArea.size(); ++k) {
            const auto& [position, cells] = perArea[k];
            const auto& area = cells.areas[static_cast<size_t>(values[perElement.size() + k].GetNumber())];
            FunctionCallArgument& a = callArguments_[position];
            a.named = area.range;
            a.range = UsedPart(area.range);
            a.isReference = area.error == CellErrorType::NoError;
            if (!a.isReference) a.range = a.named = CellRange(0, 0, 0, 0);
            rangeArgs[a.index] = a.isReference ? FlattenRange(a.range)
                                               : std::vector<FormulaValue>{FormulaValue::Error(area.error)};
        }
        return func->implementation(args, rangeArgs, this).TopLeft();
    });
}

// ============================================================================
// REFERENCES AS RESULTS (OFFSET, INDIRECT, ROW ...)
// ============================================================================

bool FormulaEvaluator::CalculatesReference(const FormulaNode* node) const {
    if (node->nodeType == FormulaNodeType::BinaryOp) return node->op == ":";
    if (node->nodeType != FormulaNodeType::FunctionCall) return false;
    const std::string name = UpperName(node->functionName);
    return (name == "OFFSET" || name == "INDIRECT") && !FindLocalName(name);
}

FormulaReference FormulaEvaluator::EvaluateReference(const FormulaNode* node) {
    auto to = [this](const CellRange& range) {
        if (!range.start.sheetName.empty() && spreadsheet_ && !spreadsheet_->GetSheetByName(range.start.sheetName)) {
            return FormulaReference::NoCells(FormulaValue::Error(CellErrorType::ReferenceError));
        }
        return FormulaReference::To(range);
    };
    if (!node) return {};
    switch (node->nodeType) {
        case FormulaNodeType::CellRef:
            return to(CellRange(node->cellRef));
        case FormulaNodeType::RangeRef:
            return to(node->rangeRef);
        case FormulaNodeType::SpillRef: {
            const CellRange range = ResolveSpillRange(node->cellRef);
            return range.IsValid() ? to(range)
                                   : FormulaReference::NoCells(FormulaValue::Error(CellErrorType::ReferenceError));
        }
        case FormulaNodeType::NamedRef: {
            if (const FormulaValue* local = FindLocalName(UpperName(node->namedRef))) {
                return local->reference ? to(*local->reference) : FormulaReference::NoCells(*local);
            }
            const CellRange range = GetNamedRange(node->namedRef);
            return range.IsValid() ? to(range)
                                   : FormulaReference::NoCells(FormulaValue::Error(NamedRangeError(node->namedRef)));
        }
        case FormulaNodeType::BinaryOp:
            if (node->op == ":") return ReferenceOfRange(node);
            break;
        case FormulaNodeType::FunctionCall: {
            const std::string name = UpperName(node->functionName);
            if (FindLocalName(name)) break;
            if (name == "OFFSET") return ReferenceOfOffset(node);
            if (name == "INDIRECT") return ReferenceOfIndirect(node);
            if (name == "INDEX") return ReferenceOfIndex(node);
            if (name == "IF" || name == "IFS" || name == "SWITCH" || name == "CHOOSE") {
                FormulaReference given;
                FormulaValue value;
                if (!EvaluateChoice(node, name, true, value, &given)) break;
                if (!given.IsReference()) given.value = std::move(value);
                return given;
            }
            break;
        }
        default:
            break;
    }
    return FormulaReference::NoCells(Evaluate(node));
}

FormulaReference FormulaEvaluator::ReferencePerElement(const std::vector<FormulaValue>& operands,
                                                       const AreaFunction& area) {
    // The elements are worked out like any other array's, each by the number
    // of the area made for it.
    std::vector<CellRange> made;
    const FormulaValue numbers = ElementWise(operands, [&](const std::vector<FormulaValue>& v) {
        CellRange range(CellAddress(-1, -1));
        const CellErrorType error = area(v, range);
        if (error != CellErrorType::NoError) return FormulaValue::Error(error);
        made.push_back(range);
        return FormulaValue::Number(static_cast<double>(made.size() - 1));
    });
    if (numbers.IsError()) return FormulaReference::NoCells(numbers);
    FormulaReference result;
    result.rows = numbers.ArrayRows();
    result.cols = numbers.ArrayCols();
    for (int r = 0; r < result.rows; ++r) {
        for (int c = 0; c < result.cols; ++c) {
            const FormulaValue& number = numbers.ArrayAt(r, c);
            FormulaReference::Area one;
            if (number.IsError()) one.error = number.GetError();
            else one.range = made[static_cast<size_t>(number.GetNumber())];
            result.areas.push_back(std::move(one));
        }
    }
    return result;
}

namespace {

// Was an argument left out - not given, or nothing between its commas?
bool IsLeftOut(const FormulaNode* node, size_t i) {
    return i >= node->children.size() || (node->children[i]->nodeType == FormulaNodeType::Literal &&
                                          node->children[i]->literalValue.IsEmpty());
}

} // namespace

FormulaReference FormulaEvaluator::ReferenceOfOffset(const FormulaNode* node) {
    // OFFSET(reference, rows, cols, [height], [width])
    const size_t n = node->children.size();
    if (n < 3 || n > 5) return FormulaReference::NoCells(FormulaValue::Error(CellErrorType::ValueError));
    const FormulaReference base = EvaluateReference(node->children[0].get());
    if (!base.IsReference()) {
        return FormulaReference::NoCells(base.value.IsError() ? base.value
                                                              : FormulaValue::Error(CellErrorType::ValueError));
    }
    std::vector<FormulaValue> numbers;
    for (size_t k = 0; k < base.areas.size(); ++k) numbers.push_back(FormulaValue::Number(static_cast<double>(k)));
    std::vector<FormulaValue> operands{FormulaValue::Array(base.rows, base.cols, std::move(numbers))};
    for (size_t i = 1; i < 5; ++i) {
        operands.push_back(IsLeftOut(node, i) ? FormulaValue::Empty() : Evaluate(node->children[i].get()));
    }
    const bool ownHeight = IsLeftOut(node, 3), ownWidth = IsLeftOut(node, 4);

    return ReferencePerElement(operands, [&](const std::vector<FormulaValue>& v, CellRange& range) {
        const FormulaReference::Area& from = base.areas[static_cast<size_t>(v[0].GetNumber())];
        if (from.error != CellErrorType::NoError) return from.error;
        double by[4] = {0, 0, 0, 0};
        for (size_t i = 0; i < 4; ++i) {
            const CellErrorType error = FormulaValueToNumber(v[i + 1], by[i]);
            if (error != CellErrorType::NoError) return error;
            by[i] = std::trunc(by[i]);
        }
        // From the first cell moved on, as many as asked for - to the left
        // and upwards when the number is negative.
        auto line = [](int start, int size, double offset, double count, bool own, int limit, int& first, int& last) {
            if (own) count = size;
            if (count == 0) return false;
            double a = start + offset, b = a + count - (count > 0 ? 1 : -1);
            if (a > b) std::swap(a, b);
            if (a < 0 || b >= limit) return false;
            first = static_cast<int>(a);
            last = static_cast<int>(b);
            return true;
        };
        int top = 0, bottom = 0, left = 0, right = 0;
        const CellRange& r = from.range;
        if (!line(r.start.row, r.RowCount(), by[0], by[2], ownHeight, SpreadsheetLimits::MaxRows, top, bottom) ||
            !line(r.start.col, r.ColCount(), by[1], by[3], ownWidth, SpreadsheetLimits::MaxColumns, left, right)) {
            return CellErrorType::ReferenceError;
        }
        range = CellRange(top, left, bottom, right);
        range.start.sheetName = range.end.sheetName = r.start.sheetName;
        return CellErrorType::NoError;
    });
}

namespace {

// "R3C2", "R[-1]C", "R2C1:R5C1", "R3" (a whole row), "C[1]" (a whole column),
// with a sheet's name before it: the cells it means in a formula in `from`.
// False when the text is no such reference; one off the sheet is an invalid
// range.
bool ReadR1C1Reference(const std::string& text, const CellAddress& from, CellRange& range) {
    std::string sheet;
    size_t at = 0;
    if (const size_t mark = text.rfind('!'); mark != std::string::npos) {
        sheet = text.substr(0, mark);
        at = mark + 1;
        if (sheet.size() > 1 && sheet.front() == '\'' && sheet.back() == '\'') {
            std::string plain;
            for (size_t i = 1; i + 1 < sheet.size(); ++i) {
                plain += sheet[i];
                if (sheet[i] == '\'' && sheet[i + 1] == '\'' && i + 2 < sheet.size()) ++i;
            }
            sheet = std::move(plain);
        }
        if (sheet.empty()) return false;
    }
    // R or C with its number: -1 when it is off the sheet.
    auto axis = [&](char letter, int here, int limit, bool& given, int& line) {
        given = at < text.size() && std::toupper(static_cast<unsigned char>(text[at])) == letter;
        if (!given) return true;
        ++at;
        const bool relative = at < text.size() && text[at] == '[';
        if (relative) ++at;
        const bool minus = relative && at < text.size() && text[at] == '-';
        if (relative && at < text.size() && (text[at] == '-' || text[at] == '+')) ++at;
        const size_t digits = at;
        long long number = 0;
        while (at < text.size() && std::isdigit(static_cast<unsigned char>(text[at])) && at - digits < 9) {
            number = number * 10 + (text[at++] - '0');
        }
        const bool none = at == digits;
        if (relative && (none || at >= text.size() || text[at++] != ']')) return false;
        const long long result = relative || none ? here + (minus ? -number : number) : number - 1;
        line = result >= 0 && result < limit && (here >= 0 || !(relative || none)) ? static_cast<int>(result) : -1;
        return true;
    };
    auto part = [&](CellRange& cells) {
        bool hasRow = false, hasCol = false;
        int row = 0, col = 0;
        if (!axis('R', from.row, SpreadsheetLimits::MaxRows, hasRow, row) ||
            !axis('C', from.col, SpreadsheetLimits::MaxColumns, hasCol, col) || (!hasRow && !hasCol)) {
            return false;
        }
        cells = CellRange(CellAddress(-1, -1));
        if (row >= 0 && col >= 0) {
            cells = CellRange(row, col, hasRow ? row : SpreadsheetLimits::MaxRows - 1,
                              hasCol ? col : SpreadsheetLimits::MaxColumns - 1);
        }
        return true;
    };
    CellRange first, last;
    if (!part(first)) return false;
    last = first;
    if (at < text.size() && text[at] == ':') {
        ++at;
        if (!part(last)) return false;
    }
    if (at != text.size()) return false;
    range = CellRange(CellAddress(-1, -1));
    if (first.IsValid() && last.IsValid()) {
        range = CellRange(std::min(first.start.row, last.start.row), std::min(first.start.col, last.start.col),
                          std::max(first.end.row, last.end.row), std::max(first.end.col, last.end.col));
        range.start.sheetName = range.end.sheetName = sheet;
    }
    return true;
}

} // namespace

CellErrorType FormulaEvaluator::CellsNamedBy(const std::string& text, bool a1Style, CellRange& range) const {
    constexpr CellErrorType kNone = CellErrorType::ReferenceError;
    const size_t from = text.find_first_not_of(" \t");
    if (from == std::string::npos || text[from] == '=') return kNone;
    const std::string name = text.substr(from, text.find_last_not_of(" \t") - from + 1);

    auto found = [&]() {
        if (!range.IsValid()) return kNone;
        const std::string& sheet = range.start.sheetName;
        return !sheet.empty() && spreadsheet_ && !spreadsheet_->GetSheetByName(sheet) ? kNone : CellErrorType::NoError;
    };
    if (!a1Style && ReadR1C1Reference(name, formulaCell_, range)) return found();

    const std::vector<FormulaToken> tokens = FormulaTokenizer(name).Tokenize();
    if (tokens.size() != 2 || tokens.back().type != FormulaTokenType::EndOfFormula) return kNone;
    const FormulaToken& token = tokens.front();
    range = CellRange(CellAddress(-1, -1));
    if (token.type == FormulaTokenType::NamedRef) range = GetNamedRange(token.text);
    else if (!a1Style) return kNone;
    else if (token.type == FormulaTokenType::CellRef) range = CellRange(token.cellRef);
    else if (token.type == FormulaTokenType::RangeRef) range = token.rangeRef;
    else if (token.type == FormulaTokenType::SpillRef) range = ResolveSpillRange(token.cellRef);
    return found();
}

FormulaReference FormulaEvaluator::ReferenceOfIndirect(const FormulaNode* node) {
    // INDIRECT(ref_text, [a1]); INDIRECT("R1C1",) reads R1C1, as in Excel.
    const size_t n = node->children.size();
    if (n < 1 || n > 2) return FormulaReference::NoCells(FormulaValue::Error(CellErrorType::ValueError));
    std::vector<FormulaValue> operands{Evaluate(node->children[0].get())};
    operands.push_back(n > 1 ? Evaluate(node->children[1].get()) : FormulaValue::Boolean(true));
    return ReferencePerElement(operands, [this](const std::vector<FormulaValue>& v, CellRange& range) {
        if (v[0].IsError()) return v[0].GetError();
        bool a1Style = true;
        const CellErrorType error = FormulaValueToTruth(v[1], a1Style);
        if (error != CellErrorType::NoError) return error;
        return v[0].IsText() ? CellsNamedBy(v[0].GetText(), a1Style, range) : CellErrorType::ReferenceError;
    });
}

FormulaReference FormulaEvaluator::ReferenceOfIndex(const FormulaNode* node) {
    // INDEX(reference, row_num, [column_num]) - 0 is all of them.
    const size_t n = node->children.size();
    auto asValue = [&]() { return FormulaReference::NoCells(EvaluateFunction(node)); };
    if (n < 2 || n > 3) return asValue();
    const FormulaReference base = EvaluateReference(node->children[0].get());
    if (!base.IsOneArea()) return asValue();
    double number[2] = {0, 0};
    for (size_t i = 1; i < n; ++i) {
        const FormulaValue v = Evaluate(node->children[i].get());
        if (v.IsArray()) return asValue();
        const CellErrorType error = FormulaValueToNumber(v, number[i - 1]);
        if (error != CellErrorType::NoError) return FormulaReference::NoCells(FormulaValue::Error(error));
        number[i - 1] = std::trunc(number[i - 1]);
    }
    CellRange range = base.areas.front().range;
    if (n == 2 && range.RowCount() == 1) { number[1] = number[0]; number[0] = 1; }
    if (number[0] < 0 || number[1] < 0) return FormulaReference::NoCells(FormulaValue::Error(CellErrorType::ValueError));
    if (number[0] > range.RowCount() || number[1] > range.ColCount()) {
        return FormulaReference::NoCells(FormulaValue::Error(CellErrorType::ReferenceError));
    }
    if (number[0] > 0) range.start.row = range.end.row = range.start.row + static_cast<int>(number[0]) - 1;
    if (number[1] > 0) range.start.col = range.end.col = range.start.col + static_cast<int>(number[1]) - 1;
    return FormulaReference::To(range);
}

FormulaReference FormulaEvaluator::ReferenceOfRange(const FormulaNode* node) {
    // From the first corner of the two references to the last.
    CellRange ends[2];
    for (size_t i = 0; i < 2; ++i) {
        const FormulaReference side = EvaluateReference(node->children[i].get());
        if (!side.IsOneArea()) {
            return FormulaReference::NoCells(side.value.IsError() ? side.value
                                                                  : FormulaValue::Error(CellErrorType::ValueError));
        }
        ends[i] = side.areas.front().range;
    }
    auto sheetOf = [this](const CellRange& r) -> const SpreadsheetSheet* {
        return r.start.sheetName.empty() || !spreadsheet_ ? currentSheet_ : spreadsheet_->GetSheetByName(r.start.sheetName);
    };
    if (sheetOf(ends[0]) != sheetOf(ends[1])) {
        return FormulaReference::NoCells(FormulaValue::Error(CellErrorType::ValueError));
    }
    CellRange all(std::min(ends[0].start.row, ends[1].start.row), std::min(ends[0].start.col, ends[1].start.col),
                  std::max(ends[0].end.row, ends[1].end.row), std::max(ends[0].end.col, ends[1].end.col));
    all.start.sheetName = all.end.sheetName = ends[0].start.sheetName;
    return FormulaReference::To(all);
}

FormulaValue FormulaEvaluator::ReferenceValue(const FormulaReference& reference, bool keepRange) {
    if (!reference.IsReference()) return reference.value;
    if (reference.IsOneArea()) return RangeValue(reference.areas.front().range, keepRange);
    // Several areas where values are expected: what is in the cell each is.
    std::vector<FormulaValue> cells;
    for (const FormulaReference::Area& area : reference.areas) {
        if (area.error != CellErrorType::NoError) cells.push_back(FormulaValue::Error(area.error));
        else if (area.range.IsSingleCell()) cells.push_back(GetCellValue(area.range.start));
        else cells.push_back(FormulaValue::Error(CellErrorType::ValueError));
    }
    return FormulaValue::Array(reference.rows, reference.cols, std::move(cells));
}

FormulaValue FormulaEvaluator::EvaluateRowOrColumn(const FormulaNode* node, bool row) {
    if (node->children.size() > 1) return FormulaValue::Error(CellErrorType::ValueError);
    FormulaReference reference;
    if (node->children.empty()) {
        if (!formulaCell_.IsValid()) return FormulaValue::Error(CellErrorType::ValueError);
        reference = FormulaReference::To(CellRange(formulaCell_.row, formulaCell_.col, formulaCell_.row + formulaRows_ - 1,
                                                   formulaCell_.col + formulaCols_ - 1));
    } else {
        reference = EvaluateReference(node->children[0].get());
    }
    if (!reference.IsReference()) {
        return reference.value.IsError() ? reference.value : FormulaValue::Error(CellErrorType::ValueError);
    }
    auto first = [row](const CellRange& r) {
        return FormulaValue::Number((row ? r.start.row : r.start.col) + 1.0);
    };
    std::vector<FormulaValue> numbers;
    if (!reference.IsOneArea()) {   // ROW(OFFSET(A1, {0;1}, 0)): each area's first
        for (const FormulaReference::Area& area : reference.areas) {
            numbers.push_back(area.error == CellErrorType::NoError ? first(area.range) : FormulaValue::Error(area.error));
        }
        return FormulaValue::Array(reference.rows, reference.cols, std::move(numbers));
    }
    // One number for every row (one below the other) or column (side by side);
    // of A:A as many as are read of it anywhere else. Where a file without
    // dynamic arrays expects one value, the first.
    const CellRange range = UsedPart(reference.areas.front().range);
    const int count = row ? range.RowCount() : range.ColCount();
    if (count == 1 || (implicitIntersection_ && !arrayContext_)) return first(range);
    for (int i = 0; i < count; ++i) {
        numbers.push_back(FormulaValue::Number((row ? range.start.row : range.start.col) + 1.0 + i));
    }
    return FormulaValue::Array(row ? count : 1, row ? 1 : count, std::move(numbers));
}

FormulaValue FormulaEvaluator::EvaluateForName(const FormulaNode* node) {
    const FormulaReference reference = EvaluateReference(node);
    FormulaValue v = ReferenceValue(reference, false);
    v.reference = reference.IsOneArea() ? std::make_shared<const CellRange>(reference.areas.front().range) : nullptr;
    return v;
}

FormulaValue FormulaEvaluator::CallPerElement(const FunctionDefinition& func, std::vector<FormulaValue> operands) {
    bool anyArray = false;
    for (FormulaValue& v : operands) {
        if (v.IsLambda()) v = FormulaValue::Error(CellErrorType::ValueError);
        anyArray = anyArray || v.IsArray();
    }
    auto call = [this, &func](const std::vector<FormulaValue>& values) -> FormulaValue {
        std::vector<FunctionCallArgument> order;
        for (size_t i = 0; i < values.size(); ++i) order.push_back({false, i, CellRange()});
        ScopedValue<std::vector<FunctionCallArgument>> publish(callArguments_, std::move(order));
        return func.implementation(values, {}, this);
    };
    return anyArray ? ElementWise(operands, call) : call(operands);
}

bool FormulaEvaluator::EvaluateChoice(const FormulaNode* node, const std::string& name, bool keepRange,
                                      FormulaValue& result, FormulaReference* reference) {
    enum class Kind { If, IfError, IfNa, Ifs, Switch, Choose };
    static const std::unordered_map<std::string, Kind> kinds = {
        {"IF", Kind::If}, {"IFERROR", Kind::IfError}, {"IFNA", Kind::IfNa},
        {"IFS", Kind::Ifs}, {"SWITCH", Kind::Switch}, {"CHOOSE", Kind::Choose}};
    const auto kind = kinds.find(name);
    if (kind == kinds.end() || FindLocalName(name)) return false;
    const FunctionDefinition* func = functionLibrary_.GetFunction(name);
    const size_t n = node->children.size();
    if (!func || static_cast<int>(n) < func->minArgs || (func->maxArgs >= 0 && static_cast<int>(n) > func->maxArgs)) {
        return false;   // the function itself says what is wrong
    }

    std::vector<std::optional<FormulaValue>> done(n);   // the arguments evaluated so far
    auto take = [&](size_t i) -> const FormulaValue& {
        done[i] = Evaluate(node->children[i].get());
        return *done[i];
    };
    // The argument that is the result; one left out is 0.
    auto give = [&](size_t i) {
        const FormulaNode* child = node->children[i].get();
        if (child->nodeType == FormulaNodeType::Literal && child->literalValue.IsEmpty()) {
            result = FormulaValue::Number(0);
            return true;
        }
        if (reference) {
            *reference = EvaluateReference(child);
            result = reference->value;
            return true;
        }
        keepRange_ = keepRange;
        result = Evaluate(child);
        keepRange_ = false;
        return true;
    };
    auto say = [&result](const FormulaValue& v) { result = v; return true; };
    // An array where one value decides: every argument, element by element.
    auto perElement = [&]() {
        std::vector<FormulaValue> operands;
        for (size_t i = 0; i < n; ++i) {
            if (!done[i]) {
                keepRange_ = keepRange;
                take(i);
                keepRange_ = false;
            }
            operands.push_back(std::move(*done[i]));
        }
        result = CallPerElement(*func, std::move(operands));
        return true;
    };

    switch (kind->second) {
        case Kind::If: {
            const FormulaValue test = take(0);
            if (test.IsArray()) return perElement();
            bool truth = false;
            const CellErrorType error = FormulaValueToTruth(test, truth);
            if (error != CellErrorType::NoError) return say(FormulaValue::Error(error));
            if (truth) return give(1);
            return n > 2 ? give(2) : say(FormulaValue::Boolean(false));
        }
        case Kind::IfError:
        case Kind::IfNa: {
            keepRange_ = keepRange;
            const FormulaValue value = take(0);
            keepRange_ = false;
            if (value.IsArray()) return perElement();
            const bool replace = value.IsError() && (kind->second == Kind::IfError ||
                                                     value.GetError() == CellErrorType::NAError);
            return replace ? give(1) : say(value);
        }
        case Kind::Ifs: {
            if (n % 2 != 0) return false;
            for (size_t i = 0; i + 1 < n; i += 2) {
                const FormulaValue test = take(i);
                if (test.IsArray()) return perElement();
                bool truth = false;
                const CellErrorType error = FormulaValueToTruth(test, truth);
                if (error != CellErrorType::NoError) return say(FormulaValue::Error(error));
                if (truth) return give(i + 1);
            }
            return say(FormulaValue::Error(CellErrorType::NAError));
        }
        case Kind::Switch: {
            const FormulaValue value = take(0);
            if (value.IsArray()) return perElement();
            if (value.IsError()) return say(value);
            size_t i = 1;
            for (; i + 1 < n; i += 2) {
                const FormulaValue candidate = take(i);
                if (candidate.IsArray()) return perElement();
                if (candidate.IsError()) return say(candidate);
                if (CompareFormulaValues(value, candidate) == 0) return give(i + 1);
            }
            return i < n ? give(i) : say(FormulaValue::Error(CellErrorType::NAError));
        }
        case Kind::Choose: {
            const FormulaValue index = take(0);
            if (index.IsArray()) return perElement();
            double k = 0.0;
            const CellErrorType error = FormulaValueToNumber(index, k);
            if (error != CellErrorType::NoError) return say(FormulaValue::Error(error));
            k = std::trunc(k);
            if (k < 1 || k >= static_cast<double>(n)) return say(FormulaValue::Error(CellErrorType::ValueError));
            return give(static_cast<size_t>(k));
        }
    }
    return false;
}

namespace {

// Both operands as numbers, then the calculation; the left one's error first.
template <typename Fn>
FormulaValue Calculate(const FormulaValue& left, const FormulaValue& right, Fn calculate) {
    double a = 0.0, b = 0.0;
    CellErrorType error = FormulaValueToNumber(left, a);
    if (error == CellErrorType::NoError) error = FormulaValueToNumber(right, b);
    if (error != CellErrorType::NoError) return FormulaValue::Error(error);
    return calculate(a, b);
}

} // namespace

FormulaValue FormulaEvaluator::Add(const FormulaValue& left, const FormulaValue& right) {
    return Calculate(left, right, [](double a, double b) { return NumberResult(FormulaAddNumbers(a, b)); });
}

FormulaValue FormulaEvaluator::Subtract(const FormulaValue& left, const FormulaValue& right) {
    return Calculate(left, right, [](double a, double b) { return NumberResult(FormulaAddNumbers(a, -b)); });
}

FormulaValue FormulaEvaluator::Multiply(const FormulaValue& left, const FormulaValue& right) {
    return Calculate(left, right, [](double a, double b) { return NumberResult(a * b); });
}

FormulaValue FormulaEvaluator::Divide(const FormulaValue& left, const FormulaValue& right) {
    return Calculate(left, right, [](double a, double b) {
        return b == 0.0 ? FormulaValue::Error(CellErrorType::DivisionByZero) : NumberResult(a / b);
    });
}

FormulaValue FormulaEvaluator::Power(const FormulaValue& left, const FormulaValue& right) {
    return Calculate(left, right, [](double a, double b) {
        if (a == 0.0 && b < 0.0) return FormulaValue::Error(CellErrorType::DivisionByZero);
        if (a == 0.0 && b == 0.0) return FormulaValue::Error(CellErrorType::NumError);   // as Excel; not defined
        return NumberResult(std::pow(a, b));
    });
}

FormulaValue FormulaEvaluator::Concatenate(const FormulaValue& left, const FormulaValue& right) {
    return FormulaValue::Text(left.GetText() + right.GetText());
}

FormulaValue FormulaEvaluator::Compare(const FormulaValue& left, const FormulaValue& right, const std::string& op) {
    const int cmp = CompareFormulaValues(left, right);
    if (op == "=") return FormulaValue::Boolean(cmp == 0);
    if (op == "<>") return FormulaValue::Boolean(cmp != 0);
    if (op == "<") return FormulaValue::Boolean(cmp < 0);
    if (op == ">") return FormulaValue::Boolean(cmp > 0);
    if (op == "<=") return FormulaValue::Boolean(cmp <= 0);
    if (op == ">=") return FormulaValue::Boolean(cmp >= 0);
    return FormulaValue::Error(CellErrorType::ValueError);
}

bool FormulaEvaluator::IsLeftOutOfSubtotal(const CellAddress& at, bool hiddenToo) const {
    const SpreadsheetSheet* sheet = currentSheet_;
    if (!at.sheetName.empty() && spreadsheet_) sheet = spreadsheet_->GetSheetByName(at.sheetName);
    if (!sheet) return false;
    if (hiddenToo ? sheet->IsRowHidden(at.row) : sheet->IsRowFiltered(at.row)) return true;
    const SpreadsheetCell* cell = sheet->GetCellIfExists(at.row, at.col);
    if (!cell || !cell->HasFormula() || !cell->GetFormula()) return false;
    for (const std::string& name : cell->GetFormula()->GetFunctionNames()) {
        if (UpperName(name) == "SUBTOTAL") return true;
    }
    return false;
}

FormulaValue FormulaEvaluator::GetCellValue(const CellAddress& addr) const {
    // Resolve the sheet: an explicit sheet name on the address takes priority,
    // otherwise use the current sheet context.
    // A sheet that does not exist is #REF!, as in Excel - not the current
    // sheet's cell of the same address.
    SpreadsheetSheet* sheet = currentSheet_;
    if (!addr.sheetName.empty() && spreadsheet_) {
        SpreadsheetSheet* named = spreadsheet_->GetSheetByName(addr.sheetName);
        if (!named) return FormulaValue::Error(CellErrorType::ReferenceError);
        sheet = named;
    }
    if (!sheet) return FormulaValue::Empty();

    SpreadsheetCell* cell = sheet->GetCellIfExists(addr.row, addr.col);
    // A formula cell not calculated yet in this pass is calculated now, so
    // a reference to a later cell (a total above its rows, an earlier sheet
    // reading a later one) does not read a stale or empty result.
    if (cell && cell->GetValueType() == CellValueType::Formula && cell->IsFormulaDirty() &&
        resolveFormulaCell_) {
        resolveFormulaCell_(cell, sheet);
    }
    // A value spilled from a formula not calculated yet: that formula first.
    if (cell && cell->IsSpilledValue() && resolveFormulaCell_) {
        const CellAddress at = cell->GetSpillAnchor();
        SpreadsheetCell* anchor = sheet->GetCellIfExists(at.row, at.col);
        if (anchor && anchor->HasFormula() && anchor->IsFormulaDirty()) resolveFormulaCell_(anchor, sheet);
    }
    if (!cell || cell->IsEmpty()) return FormulaValue::Empty();
    // A formula cell is worth its result, with the result's own type: a
    // number stays a number - it was handed on as its display text, so =B5
    // of a formula cell held "1008.75" and SUM over formula cells left them
    // out.
    if (cell->GetValueType() == CellValueType::Formula) {
        const CellValueVariant& result = cell->GetRawValue();
        if (auto* n = std::get_if<double>(&result)) return FormulaValue::Number(*n);
        if (auto* b = std::get_if<bool>(&result)) return FormulaValue::Boolean(*b);
        if (auto* e = std::get_if<CellErrorType>(&result)) return FormulaValue::Error(*e);
        if (auto* c = std::get_if<CurrencyValue>(&result)) return FormulaValue::Number(c->amount);
        if (auto* t = std::get_if<std::string>(&result)) return FormulaValue::Text(*t);
        return FormulaValue::Empty();
    }
    if (cell->HasError()) return FormulaValue::Error(cell->GetError());
    if (cell->IsNumeric()) return FormulaValue::Number(cell->GetNumber());
    if (cell->GetValueType() == CellValueType::Boolean) return FormulaValue::Boolean(cell->GetBoolean());
    return FormulaValue::Text(cell->GetText());
}

std::vector<std::vector<FormulaValue>> FormulaEvaluator::GetRangeValues(const CellRange& range) const {
    std::vector<std::vector<FormulaValue>> result;

    const SpreadsheetSheet* sheet = currentSheet_;
    if (!range.start.sheetName.empty() && spreadsheet_) {
        const SpreadsheetSheet* named = spreadsheet_->GetSheetByName(range.start.sheetName);
        if (!named) return {{FormulaValue::Error(CellErrorType::ReferenceError)}};
        sheet = named;
    }
    if (!sheet) return result;

    for (int row = range.start.row; row <= range.end.row; ++row) {
        std::vector<FormulaValue> rowValues;
        for (int col = range.start.col; col <= range.end.col; ++col) {
            CellAddress addr(row, col);
            addr.sheetName = range.start.sheetName;
            rowValues.push_back(GetCellValue(addr));
        }
        result.push_back(std::move(rowValues));
    }
    return result;
}

std::vector<FormulaValue> FormulaEvaluator::FlattenRange(const CellRange& range) const {
    std::vector<FormulaValue> result;
    auto rows = GetRangeValues(range);
    for (auto& row : rows) {
        for (auto& v : row) {
            result.push_back(std::move(v));
        }
    }
    return result;
}

CellRange FormulaEvaluator::ResolveSpillRange(const CellAddress& anchor) const {
    const CellRange none(CellAddress(-1, -1));
    SpreadsheetSheet* sheet = currentSheet_;
    if (!anchor.sheetName.empty() && spreadsheet_) sheet = spreadsheet_->GetSheetByName(anchor.sheetName);
    if (!sheet) return none;
    SpreadsheetCell* cell = sheet->GetCellIfExists(anchor.row, anchor.col);
    if (!cell || !cell->HasFormula()) return none;
    if (cell->IsFormulaDirty() && resolveFormulaCell_) resolveFormulaCell_(cell, sheet);
    // A dynamic array formula (even one giving a single value) or a fixed
    // array formula; a blocked spill or an ordinary formula has none.
    const bool spills = cell->GetFormulaArrayMode() == FormulaArrayMode::Spilling &&
                        cell->HasArrayResult() && !cell->IsSpillBlocked();
    if (!spills && cell->GetFormulaArrayMode() != FormulaArrayMode::FixedRange) return none;
    CellRange range(anchor.row, anchor.col, anchor.row + cell->GetArrayRows() - 1,
                    anchor.col + cell->GetArrayCols() - 1);
    range.start.sheetName = range.end.sheetName = anchor.sheetName;
    return range;
}

CellErrorType FormulaEvaluator::NamedRangeError(const std::string& name) const {
    // A name the formula sees whose sheet was deleted: #REF!; no such name: #NAME?.
    if (spreadsheet_ &&
        spreadsheet_->IsNamedRangeVisible(name, currentSheet_ ? currentSheet_->GetName() : std::string())) {
        return CellErrorType::ReferenceError;
    }
    return CellErrorType::NameError;
}

CellRange FormulaEvaluator::GetNamedRange(const std::string& name) const {
    if (currentSheet_) {
        if (const NamedRange* nr = currentSheet_->GetNamedRange(name)) {
            return nr->range;
        }
    }
    // The workbook's names: the one scoped to the formula's sheet, else the
    // workbook-wide one - never one scoped to another sheet.
    if (spreadsheet_) {
        return spreadsheet_->ResolveNamedRange(name, currentSheet_ ? currentSheet_->GetName() : std::string());
    }
    return CellRange(CellAddress(-1, -1));   // no such name: #NAME?
}

// ============================================================================
// SPREADSHEET FORMULA ENGINE - non-inline methods
// ============================================================================

FormulaValue SpreadsheetFormulaEngine::EvaluateCell(SpreadsheetCell* cell, SpreadsheetSheet* sheet) {
    if (!cell || !cell->HasFormula()) return FormulaValue::Empty();

    // A cell reached again while it is being calculated is circular; and a
    // chain of references deeper than this is calculated by the outer pass
    // rather than by an ever deeper stack.
    constexpr size_t kMaxNestedCells = 200;
    if (evaluating_.count(cell)) return FormulaValue::Empty();
    if (evaluating_.size() >= kMaxNestedCells) {
        nestingLimitReached_ = true;
        return FormulaValue::Empty();
    }
    evaluating_.insert(cell);
    struct Leave {
        std::unordered_set<const SpreadsheetCell*>& set;
        const SpreadsheetCell* cell;
        ~Leave() { set.erase(cell); }
    } leave{evaluating_, cell};

    evaluator_->SetSpreadsheet(spreadsheet_);
    evaluator_->SetCurrentSheet(sheet);

    // Parse the formula lazily if it hasn't been parsed yet.
    if (!cell->GetFormula()) {
        auto formula = ParseFormula(cell->GetFormulaText(), cell->GetAddress());
        cell->SetParsedFormula(formula);
    }

    FormulaValue result;
    auto formula = cell->GetFormula();
    if (formula && formula->IsValid()) {
        const bool intersect = cell->GetFormulaArrayMode() == FormulaArrayMode::SingleValue;
        const bool fixed = cell->GetFormulaArrayMode() == FormulaArrayMode::FixedRange;
        result = evaluator_->EvaluateArrayFormula(*formula, cell->GetAddress(), intersect,
                                                  fixed ? cell->GetArrayRows() : 1, fixed ? cell->GetArrayCols() : 1);
        // =A:A anywhere but in row 1 has no room, however few rows are in use;
        // spilling those would make them more, and more again.
        if (result.IsArray() && cell->GetFormulaArrayMode() == FormulaArrayMode::Spilling &&
            ((cell->GetRow() > 0 && evaluator_->FillsWholeSheet(formula->GetAST(), true)) ||
             (cell->GetColumn() > 0 && evaluator_->FillsWholeSheet(formula->GetAST(), false)))) {
            result = FormulaValue::Error(CellErrorType::Spill);
        }
    } else {
        result = FormulaValue::Error(CellErrorType::NameError);
    }

    StoreResult(cell, sheet, result);
    cell->MarkFormulaClean();
    return result.TopLeft();
}

namespace {

// A value as a cell holds it. An empty one - =A1 of an empty cell, an empty
// element of an array - shows 0, as in every spreadsheet.
void ValueForCell(const FormulaValue& v, CellValueVariant& out, CellValueType& type) {
    switch (v.type) {
        case CellValueType::Number:
            out = v.GetNumber(); type = CellValueType::Number; return;
        case CellValueType::Text:
            out = v.GetText(); type = CellValueType::Text; return;
        case CellValueType::Boolean:
            out = v.GetBoolean(); type = CellValueType::Boolean; return;
        case CellValueType::Error:
            out = v.GetError(); type = CellValueType::Error; return;
        default:
            if (v.IsArray() || v.IsLambda()) {
                out = CellErrorType::Calc; type = CellValueType::Error; return;
            }
            out = 0.0; type = CellValueType::Number; return;
    }
}

// Element (r, c) of `v` in a fixed array formula's range: an array smaller
// than the range repeats a single row or column, and is #N/A beyond that.
FormulaValue FitElement(const FormulaValue& v, int r, int c) {
    if (!v.IsArray()) return v;
    const int rr = v.ArrayRows() == 1 ? 0 : r;
    const int cc = v.ArrayCols() == 1 ? 0 : c;
    if (rr >= v.ArrayRows() || cc >= v.ArrayCols()) return FormulaValue::Error(CellErrorType::NAError);
    return v.ArrayAt(rr, cc);
}

bool OwnSpill(const SpreadsheetCell* c, int anchorRow, int anchorCol) {
    if (!c || !c->IsSpilledValue()) return false;
    const CellAddress a = c->GetSpillAnchor();
    return a.row == anchorRow && a.col == anchorCol;
}

} // namespace

void SpreadsheetFormulaEngine::ClearSpill(SpreadsheetSheet* sheet, SpreadsheetCell* anchor, const CellRange& keep) {
    if (!sheet || !anchor) return;
    const int row = anchor->GetRow(), col = anchor->GetColumn();
    const CellRange old = anchor->GetArrayRange();
    for (int r = old.start.row; r <= old.end.row; ++r) {
        for (int c = old.start.col; c <= old.end.col; ++c) {
            if ((r == row && c == col) || keep.Contains(r, c)) continue;
            SpreadsheetCell* child = sheet->GetCellIfExists(r, c);
            if (OwnSpill(child, row, col)) child->ClearContents();
        }
    }
}

void SpreadsheetFormulaEngine::StoreResult(SpreadsheetCell* cell, SpreadsheetSheet* sheet, const FormulaValue& result) {
    const int row = cell->GetRow(), col = cell->GetColumn();
    const FormulaArrayMode mode = cell->GetFormulaArrayMode();
    const CellRange before = cell->CoversArray() ? cell->GetArrayRange() : CellRange(row, col, row, col);
    const bool blockedBefore = cell->IsSpillBlocked();
    FormulaValue top = result.TopLeft();
    CellRange covered(row, col, row, col);

    if (mode == FormulaArrayMode::FixedRange && sheet) {
        // A legacy array formula fills its own range, whatever is there.
        const int rows = cell->GetArrayRows(), cols = cell->GetArrayCols();
        covered = CellRange(row, col, row + rows - 1, col + cols - 1);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                if (r == 0 && c == 0) continue;
                if (row + r >= SpreadsheetLimits::MaxRows || col + c >= SpreadsheetLimits::MaxColumns) continue;
                CellValueVariant v;
                CellValueType type;
                ValueForCell(FitElement(result, r, c), v, type);
                sheet->GetCell(row + r, col + c)->SetSpilledValue(v, type, r, c);
            }
        }
        top = FitElement(result, 0, 0);
        cell->SetArrayExtent(rows, cols, false, result.IsArray());
    } else if (mode == FormulaArrayMode::Spilling && result.IsArray() && sheet) {
        const int rows = result.ArrayRows(), cols = result.ArrayCols();
        // Blocked by any cell in the way that holds something other than this
        // formula's own spill, by a merge, or by the sheet's edge.
        bool blocked = row + rows > SpreadsheetLimits::MaxRows || col + cols > SpreadsheetLimits::MaxColumns;
        for (int r = 0; r < rows && !blocked; ++r) {
            for (int c = 0; c < cols && !blocked; ++c) {
                if (r == 0 && c == 0) continue;
                const SpreadsheetCell* other = sheet->GetCellIfExists(row + r, col + c);
                if (other && !other->IsEmpty() && !OwnSpill(other, row, col)) blocked = true;
                if (sheet->GetMergedCell(row + r, col + c)) blocked = true;
            }
        }
        if (blocked) {
            ClearSpill(sheet, cell, CellRange(row, col, row, col));
            cell->SetArrayExtent(rows, cols, true, true);
            top = FormulaValue::Error(CellErrorType::Spill);
        } else {
            covered = CellRange(row, col, row + rows - 1, col + cols - 1);
            ClearSpill(sheet, cell, covered);
            for (int r = 0; r < rows; ++r) {
                for (int c = 0; c < cols; ++c) {
                    if (r == 0 && c == 0) continue;
                    CellValueVariant v;
                    CellValueType type;
                    ValueForCell(result.ArrayAt(r, c), v, type);
                    sheet->GetCell(row + r, col + c)->SetSpilledValue(v, type, r, c);
                }
            }
            cell->SetArrayExtent(rows, cols, false, true);
        }
    } else {
        // One value: whatever it spilled before goes.
        ClearSpill(sheet, cell, CellRange(row, col, row, col));
        cell->SetArrayExtent(1, 1, false, result.IsArray());
    }

    const CellRange after = cell->CoversArray() ? cell->GetArrayRange() : CellRange(row, col, row, col);
    if (!(after.start == before.start && after.end == before.end) || blockedBefore != cell->IsSpillBlocked()) {
        ++spillLayoutChanges_;
    }

    CellValueVariant v;
    CellValueType type;
    ValueForCell(top, v, type);
    cell->SetFormulaResult(v, type);
}

std::vector<std::pair<const SpreadsheetSheet*, CellRange>> SpreadsheetFormulaEngine::ClearOrphanedSpills() {
    std::vector<std::pair<const SpreadsheetSheet*, CellRange>> cleared;
    if (!spreadsheet_) return cleared;
    for (int s = 0; s < spreadsheet_->GetSheetCount(); ++s) {
        SpreadsheetSheet* sheet = spreadsheet_->GetSheet(s);
        if (!sheet) continue;
        std::vector<SpreadsheetCell*> orphans;
        sheet->ForEachCell([&](int row, int col, SpreadsheetCell& cell) {
            if (!cell.IsSpilledValue()) return;
            const CellAddress at = cell.GetSpillAnchor();
            const SpreadsheetCell* anchor = sheet->GetCellIfExists(at.row, at.col);
            const bool claimed = anchor && anchor->CoversArray() && anchor->GetArrayRange().Contains(row, col);
            if (!claimed) orphans.push_back(&cell);
        });
        for (SpreadsheetCell* cell : orphans) {
            cell->ClearContents();
            cleared.emplace_back(sheet, CellRange(cell->GetRow(), cell->GetColumn(), cell->GetRow(), cell->GetColumn()));
        }
    }
    if (!cleared.empty()) ++spillLayoutChanges_;
    return cleared;
}

namespace {

// A cell or a block of cells on one sheet.
struct SheetArea {
    const SpreadsheetSheet* sheet = nullptr;
    CellRange range;
    long long CellCount() const {
        return static_cast<long long>(range.RowCount()) * static_cast<long long>(range.ColCount());
    }
};

struct SheetCellKey {
    const SpreadsheetSheet* sheet;
    int row;
    int col;
    bool operator==(const SheetCellKey& o) const { return sheet == o.sheet && row == o.row && col == o.col; }
};

struct SheetCellKeyHash {
    size_t operator()(const SheetCellKey& k) const {
        size_t h = std::hash<const void*>()(k.sheet);
        h ^= std::hash<long long>()((static_cast<long long>(k.row) << 20) ^ k.col) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        return h;
    }
};

} // namespace

void SpreadsheetFormulaEngine::MarkFunctionDirty(const std::string& function) {
    if (!spreadsheet_ || recalculateAllPending_) return;
    for (int s = 0; s < spreadsheet_->GetSheetCount(); ++s) {
        SpreadsheetSheet* sheet = spreadsheet_->GetSheet(s);
        if (!sheet) continue;
        sheet->ForEachCell([&](int row, int col, SpreadsheetCell& cell) {
            if (!cell.HasFormula()) return;
            if (!cell.GetFormula()) cell.SetParsedFormula(ParseFormula(cell.GetFormulaText(), CellAddress(row, col)));
            const auto formula = cell.GetFormula();
            if (!formula) return;
            for (const std::string& name : formula->GetFunctionNames()) {
                if (UpperName(name) == function) { cell.MarkFormulaDirty(); return; }
            }
        });
    }
}

void SpreadsheetFormulaEngine::Recalculate() {
    if (!spreadsheet_ || !autoCalculate_) return;
    if (recalculateAllPending_) {
        RecalculateAll();
        return;
    }

    // Where each formula is, and what it reads. A reference without a sheet
    // name reads the formula's own sheet; one naming a sheet that does not
    // exist reads nothing that can change.
    // A formula's area is the cells it fills: itself, or its array's range
    // (also a blocked spill's, which a cleared cell may free).
    struct Watched {
        const SpreadsheetSheet* sheet;
        CellAddress at;
        bool dirty;
        CellRange area;
    };
    std::vector<Watched> formulas;
    std::unordered_map<SheetCellKey, int, SheetCellKeyHash> formulaAt;
    std::unordered_map<SheetCellKey, std::vector<int>, SheetCellKeyHash> readersOfCell;
    std::vector<std::pair<int, SheetArea>> rangeReaders;
    std::vector<int> nameReaders;
    std::vector<std::pair<int, SheetArea>> arrayAreas;   // formulas filling more than their cell

    // Spilled values whose formula went or shrank are emptied first, and
    // count as changed for whatever reads them.
    for (const auto& [sheet, range] : ClearOrphanedSpills()) changedRanges_.emplace_back(sheet->GetName(), range);

    for (int s = 0; s < spreadsheet_->GetSheetCount(); ++s) {
        SpreadsheetSheet* sheet = spreadsheet_->GetSheet(s);
        if (!sheet) continue;
        auto sheetOf = [this, sheet](const std::string& name) -> const SpreadsheetSheet* {
            return name.empty() ? sheet : spreadsheet_->GetSheetByName(name);
        };
        sheet->ForEachCell([&](int row, int col, SpreadsheetCell& cell) {
            if (!cell.HasFormula()) return;
            if (!cell.GetFormula()) cell.SetParsedFormula(ParseFormula(cell.GetFormulaText(), CellAddress(row, col)));
            const int index = static_cast<int>(formulas.size());
            bool dirty = cell.IsFormulaDirty();
            if (auto formula = cell.GetFormula(); formula && formula->IsValid()) {
                for (const auto& dep : formula->GetDependencies()) {
                    if (const auto* from = sheetOf(dep.sheetName)) {
                        readersOfCell[SheetCellKey{from, dep.row, dep.col}].push_back(index);
                    }
                }
                for (const auto& range : formula->GetRangeDependencies()) {
                    if (const auto* from = sheetOf(range.start.sheetName)) {
                        rangeReaders.push_back({index, SheetArea{from, CellRange(range.start.row, range.start.col,
                                                                                  range.end.row, range.end.col)}});
                    }
                }
                if (formula->ReadsNamedRanges()) nameReaders.push_back(index);
                for (const auto& name : formula->GetFunctionNames()) {
                    const FunctionDefinition* def = functionLibrary_.GetFunction(name);
                    if (def && def->isVolatile) dirty = true;   // NOW, TODAY, RAND ...
                }
            }
            CellRange area(row, col, row, col);
            if (cell.CoversArray() || cell.IsSpillBlocked()) {
                area = CellRange(row, col, row + cell.GetArrayRows() - 1, col + cell.GetArrayCols() - 1);
                arrayAreas.push_back({index, SheetArea{sheet, area}});
            }
            formulas.push_back({sheet, CellAddress(row, col), dirty, area});
            formulaAt[SheetCellKey{sheet, row, col}] = index;
        });
    }

    // From the changed cells to everything that reads them: a formula that
    // becomes dirty is itself a change - of every cell it fills - for the
    // formulas that read it.
    std::vector<SheetArea> pending;
    for (const auto& [name, range] : changedRanges_) {
        if (const auto* sheet = spreadsheet_->GetSheetByName(name)) pending.push_back({sheet, range});
    }
    changedRanges_.clear();
    for (const auto& f : formulas) {
        if (f.dirty) pending.push_back({f.sheet, f.area});
    }
    const bool anyChange = !pending.empty();

    auto mark = [&](int index) {
        Watched& f = formulas[static_cast<size_t>(index)];
        if (f.dirty) return;
        f.dirty = true;
        pending.push_back({f.sheet, f.area});
    };
    if (anyChange) {
        for (int index : nameReaders) mark(index);   // a name may cover any cell
    }
    while (!pending.empty()) {
        const SheetArea area = pending.back();
        pending.pop_back();
        const long long cells = area.CellCount();

        // Formulas standing in the area (pasted, filled, restored by undo),
        // and formulas reading one of its cells: through the cell indexes
        // when the area is small, by walking the indexes when it is large.
        if (cells <= static_cast<long long>(formulaAt.size() + readersOfCell.size())) {
            for (int row = area.range.start.row; row <= area.range.end.row; ++row) {
                for (int col = area.range.start.col; col <= area.range.end.col; ++col) {
                    const SheetCellKey key{area.sheet, row, col};
                    if (auto it = formulaAt.find(key); it != formulaAt.end()) mark(it->second);
                    if (auto it = readersOfCell.find(key); it != readersOfCell.end()) {
                        for (int index : it->second) mark(index);
                    }
                }
            }
        } else {
            for (const auto& [key, index] : formulaAt) {
                if (key.sheet == area.sheet && area.range.Contains(key.row, key.col)) mark(index);
            }
            for (const auto& [key, readers] : readersOfCell) {
                if (key.sheet == area.sheet && area.range.Contains(key.row, key.col)) {
                    for (int index : readers) mark(index);
                }
            }
        }
        for (const auto& [index, read] : rangeReaders) {
            if (read.sheet == area.sheet && read.range.Intersects(area.range)) mark(index);
        }
        // An array whose cells were written into (its spill is blocked now)
        // or emptied (it may spill again).
        for (const auto& [index, filled] : arrayAreas) {
            if (filled.sheet == area.sheet && filled.range.Intersects(area.range)) mark(index);
        }
    }

    auto markCells = [&formulas]() {
        for (const auto& f : formulas) {
            if (!f.dirty) continue;
            auto* sheet = const_cast<SpreadsheetSheet*>(f.sheet);
            if (SpreadsheetCell* cell = sheet->GetCellIfExists(f.at.row, f.at.col)) cell->MarkFormulaDirty();
        }
    };

    // Calculate them. A reference to a dirty formula calculates it first
    // (FormulaEvaluator's resolver), so the order of the walk does not
    // matter. A chain deeper than one nested calculation follows leaves the
    // cells above the limit calculated from a value not yet current, so
    // another pass marks the same set again and reaches further, as
    // RecalculateAll does. The cells are listed before any is calculated:
    // a spill creates cells, which the sheet's cell map must not see while
    // it is walked.
    const int layoutBefore = spillLayoutChanges_;
    constexpr int kMaxPasses = 16;
    for (int pass = 0; pass < kMaxPasses; ++pass) {
        markCells();
        nestingLimitReached_ = false;
        for (const auto& f : formulas) {
            if (!f.dirty) continue;
            auto* sheet = const_cast<SpreadsheetSheet*>(f.sheet);
            SpreadsheetCell* cell = sheet->GetCellIfExists(f.at.row, f.at.col);
            if (cell && cell->HasFormula() && cell->IsFormulaDirty()) EvaluateCell(cell, sheet);
        }
        if (!nestingLimitReached_) break;
    }

    dirtyCells_.clear();

    // A spill that grew, moved or was blocked or freed changed cells nobody
    // was marked for: what reads them is calculated once more.
    if (spillLayoutChanges_ != layoutBefore && recalculateDepth_ < 4) {
        for (const auto& f : formulas) {
            if (!f.dirty) continue;
            auto* sheet = const_cast<SpreadsheetSheet*>(f.sheet);
            const SpreadsheetCell* cell = sheet->GetCellIfExists(f.at.row, f.at.col);
            if (!cell) continue;
            const CellRange now = (cell->CoversArray() || cell->IsSpillBlocked()) ? cell->GetArrayRange()
                                                                                   : CellRange(f.at.row, f.at.col, f.at.row, f.at.col);
            if (now.start == f.area.start && now.end == f.area.end) continue;
            const CellRange both(std::min(now.start.row, f.area.start.row), std::min(now.start.col, f.area.start.col),
                                 std::max(now.end.row, f.area.end.row), std::max(now.end.col, f.area.end.col));
            changedRanges_.emplace_back(f.sheet->GetName(), both);
        }
        if (!changedRanges_.empty()) {
            ++recalculateDepth_;
            Recalculate();
            --recalculateDepth_;
        }
    }
}

void SpreadsheetFormulaEngine::RecalculateAll() {
    if (!spreadsheet_) return;

    // Every formula is marked first, so a reference to one further on finds it
    // dirty and calculates it on the spot (FormulaEvaluator::GetCellValue);
    // the cells it reached are clean by the time the walk gets to them. A
    // chain deeper than one nested calculation follows (EvaluateCell) gets
    // another pass, each reaching further, rather than an ever deeper stack.
    //
    // Spills: values whose formula no longer covers them are emptied first;
    // a value spilled from a dirty formula calculates that formula before it
    // is read. A formula that read a cell a spill reached only later in the
    // pass read it empty, so the pass is repeated while spills still move
    // (a few times at most). The cells are listed before any is calculated:
    // a spill creates cells, which the cell map must not see while walked.
    ClearOrphanedSpills();
    constexpr int kMaxPasses = 16;
    constexpr int kMaxSpillPasses = 4;
    int spillPasses = 0;
    for (int pass = 0; pass < kMaxPasses; ++pass) {
        nestingLimitReached_ = false;
        const int layoutBefore = spillLayoutChanges_;
        std::vector<std::pair<SpreadsheetCell*, SpreadsheetSheet*>> cells;
        for (int s = 0; s < spreadsheet_->GetSheetCount(); ++s) {
            auto* sheet = spreadsheet_->GetSheet(s);
            if (!sheet) continue;
            sheet->ForEachCell([&cells, sheet](int /*row*/, int /*col*/, SpreadsheetCell& cell) {
                if (!cell.HasFormula()) return;
                cell.MarkFormulaDirty();
                cells.emplace_back(&cell, sheet);
            });
        }
        for (const auto& [cell, sheet] : cells) {
            if (cell->HasFormula() && cell->IsFormulaDirty()) EvaluateCell(cell, sheet);
        }
        const bool spillsMoved = spillLayoutChanges_ != layoutBefore && ++spillPasses < kMaxSpillPasses;
        if (spillsMoved) ClearOrphanedSpills();
        if (!nestingLimitReached_ && !spillsMoved) break;
    }

    dirtyCells_.clear();
    changedRanges_.clear();
    recalculateAllPending_ = false;
}

void SpreadsheetFormulaEngine::UpdateDependencies(SpreadsheetCell* cell, const std::string& sheetName) {
    if (!cell) return;

    CellAddress addr = cell->GetAddress();
    std::string cellKey = MakeCellKey(addr, sheetName);

    // Remove this cell from any dependents lists it currently participates in.
    for (auto& [key, deps] : dependents_) {
        deps.erase(cellKey);
    }

    if (!cell->HasFormula()) return;

    // Ensure the formula is parsed so we can read its dependencies.
    if (!cell->GetFormula()) {
        auto formula = ParseFormula(cell->GetFormulaText(), addr);
        cell->SetParsedFormula(formula);
    }

    auto formula = cell->GetFormula();
    if (!formula || !formula->IsValid()) return;

    // Register this cell as a dependent of each cell/range it references.
    for (const auto& dep : formula->GetDependencies()) {
        std::string depName = dep.sheetName.empty() ? sheetName : dep.sheetName;
        std::string depKey = MakeCellKey(dep, depName);
        dependents_[depKey].insert(cellKey);
    }
    for (const auto& range : formula->GetRangeDependencies()) {
        std::string depName = range.start.sheetName.empty() ? sheetName : range.start.sheetName;
        int lastRow = range.end.row, lastCol = range.end.col;
        if (const SpreadsheetSheet* from = spreadsheet_ ? spreadsheet_->GetSheetByName(depName) : nullptr) {
            const CellRange used = from->GetUsedRange();   // A:A has a million cells
            lastRow = std::min(lastRow, used.end.row);
            lastCol = std::min(lastCol, used.end.col);
        }
        for (int row = range.start.row; row <= lastRow; ++row) {
            for (int col = range.start.col; col <= lastCol; ++col) {
                CellAddress da(row, col);
                std::string depKey = MakeCellKey(da, depName);
                dependents_[depKey].insert(cellKey);
            }
        }
    }
}

bool SpreadsheetFormulaEngine::HasCircularReference(const CellAddress& cell, const std::string& sheetName) const {
    std::string startKey = MakeCellKey(cell, sheetName);

    // Walk the dependents graph; if we can reach the starting cell from itself,
    // there is a cycle.
    std::unordered_set<std::string> visited;
    std::vector<std::string> stack;
    stack.push_back(startKey);

    bool first = true;
    while (!stack.empty()) {
        std::string current = stack.back();
        stack.pop_back();

        if (!first && current == startKey) return true;
        first = false;

        if (visited.count(current)) continue;
        visited.insert(current);

        auto it = dependents_.find(current);
        if (it != dependents_.end()) {
            for (const auto& dep : it->second) {
                if (dep == startKey) return true;
                stack.push_back(dep);
            }
        }
    }
    return false;
}

std::vector<std::string> SpreadsheetFormulaEngine::GetCalculationOrder() const {
    // Topological sort of the dependency graph (Kahn's algorithm).
    // dependents_[A] = set of cells that depend on A, i.e. edges A -> dependent.
    std::unordered_map<std::string, int> inDegree;
    std::unordered_map<std::string, std::vector<std::string>> adj;

    for (const auto& [source, deps] : dependents_) {
        if (inDegree.find(source) == inDegree.end()) inDegree[source] = 0;
        for (const auto& dep : deps) {
            adj[source].push_back(dep);
            inDegree[dep]++;
        }
    }

    std::vector<std::string> queue;
    for (const auto& [key, deg] : inDegree) {
        if (deg == 0) queue.push_back(key);
    }
    std::sort(queue.begin(), queue.end());

    std::vector<std::string> order;
    size_t head = 0;
    while (head < queue.size()) {
        std::string current = queue[head++];
        order.push_back(current);

        auto it = adj.find(current);
        if (it != adj.end()) {
            for (const auto& next : it->second) {
                if (--inDegree[next] == 0) {
                    queue.push_back(next);
                }
            }
        }
    }

    // If a cycle exists, remaining nodes are appended in sorted order so the
    // caller still receives every cell.
    if (order.size() < inDegree.size()) {
        for (const auto& [key, deg] : inDegree) {
            if (std::find(order.begin(), order.end(), key) == order.end()) {
                order.push_back(key);
            }
        }
    }

    return order;
}

} // namespace UltraCanvas

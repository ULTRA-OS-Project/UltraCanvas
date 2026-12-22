// include/UltraCanvasSpreadsheetCell.h
// Spreadsheet cell data structure with value, formatting, and formula support
// Version: 1.8.0 - TryGetNumber gives an amount of money too; CompareValue as formulas compare: numbers, texts,
//                  TRUE and FALSE, errors, empty cells last in either direction; HasError also for the
//                  result of a formula
// Version: 1.7.0 - a typed amount of money ("-1481.11 €", "$1,234.50", "CHF 1'250.-") is a number in a
//                  currency format, not text (SetValueFromString; SetTypedNumber); custom format codes
//                  (UltraCanvasSpreadsheetNumberFormat.h, GetFormatColor); GetEditText: a number in full
//                  for the editor, so editing a rounded cell does not round its value
// Version: 1.6.0 - array formulas: FormulaArrayMode (Spilling / SingleValue / FixedRange), the
//                  anchor's extent and #SPILL! state, spilled values (SetSpilledValue,
//                  IsSpilledValue, GetSpillAnchor); every setter makes a spilled cell ordinary again
// Version: 1.5.0 - ReadDataValidationBound (the .xlsx / .ods writers); Custom rules are evaluated by
//                  SpreadsheetSheet::ValidateCell
// Version: 1.4.0 - a typed "nan", "inf" or "0x10" is text, not a number
// Version: 1.3.0 - a typed "45%" is the percentage 0.45 (it was text); a percentage under General shows as one
// Version: 1.2.0 - DataValidationListItems
// Version: 1.1.0 - ValidateValue checks the cell's rule (it accepted everything); CheckDataValidation
// Version: 1.0.1 - default bodies mark unused parameters (void): no -Wunused-parameter
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasSpreadsheetTypes.h"
#include "UltraCanvasSpreadsheetNumberFormat.h"
#include "UltraCanvasSpreadsheetFormulaValues.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include <memory>
#include <optional>
#include <functional>
#include <cstring>
#include <cstdio>
#include <cctype>
#include <cmath>

namespace UltraCanvas {

// Forward declarations
class SpreadsheetSheet;
class SpreadsheetFormula;

// How a formula's array result is put on the sheet.
enum class FormulaArrayMode : uint8_t {
    Spilling,       // a dynamic array: spills right and down, #SPILL! when blocked (what is typed)
    SingleValue,    // one value only - a range where one value is expected gives the cell on
                    // the formula's row or column (a formula read from a file without
                    // dynamic arrays)
    FixedRange      // a legacy array formula (Ctrl+Shift+Enter) filling a fixed range
};

// ============================================================================
// SPREADSHEET CELL
// ============================================================================

class SpreadsheetCell {
private:
    // Cell position
    int row_ = 0;
    int col_ = 0;
    
    // Value storage
    CellValueType valueType_ = CellValueType::Empty;
    CellValueVariant value_;
    
    // Formula (if cell contains formula)
    std::string formulaText_;                       // Original formula text (e.g., "=SUM(A1:A10)")
    std::shared_ptr<SpreadsheetFormula> formula_;   // Parsed formula (lazy evaluated)
    bool formulaDirty_ = false;                     // Needs recalculation

    // Array formulas (see GetFormulaArrayMode): the anchor's mode and extent,
    // and a spilled value's offset from its anchor.
    FormulaArrayMode arrayMode_ = FormulaArrayMode::Spilling;
    int arrayRows_ = 1;
    int arrayCols_ = 1;
    bool spillBlocked_ = false;
    bool arrayResult_ = false;
    bool spilledValue_ = false;
    int spillRowOffset_ = 0;
    int spillColOffset_ = 0;
    void ResetArrayState() {
        arrayMode_ = FormulaArrayMode::Spilling;
        arrayRows_ = arrayCols_ = 1;
        spillBlocked_ = arrayResult_ = spilledValue_ = false;
        spillRowOffset_ = spillColOffset_ = 0;
    }

    // Cached display value
    mutable std::string displayValue_;
    mutable bool displayDirty_ = true;
    
    // Formatting
    std::shared_ptr<CellStyle> style_;              // nullptr = default style
    
    // Additional data
    std::unique_ptr<CellComment> comment_;
    std::unique_ptr<CellHyperlink> hyperlink_;
    std::unique_ptr<DataValidation> validation_;
    
    // Metadata
    bool isPartOfMerge_ = false;                    // True if part of merged region (not top-left)
    CellAddress mergeOrigin_;                       // Top-left cell of merge region
    
public:
    // ===== CONSTRUCTORS =====
    SpreadsheetCell() = default;
    SpreadsheetCell(int row, int col) : row_(row), col_(col) {}
    
    // Copy and move
    SpreadsheetCell(const SpreadsheetCell& other);
    SpreadsheetCell& operator=(const SpreadsheetCell& other);
    SpreadsheetCell(SpreadsheetCell&& other) noexcept = default;
    SpreadsheetCell& operator=(SpreadsheetCell&& other) noexcept = default;
    
    // ===== POSITION =====
    int GetRow() const { return row_; }
    int GetColumn() const { return col_; }
    CellAddress GetAddress() const { return CellAddress(row_, col_); }
    std::string GetAddressString() const { return GetAddress().ToString(); }
    
    void SetPosition(int row, int col) { row_ = row; col_ = col; }
    
    // ===== VALUE TYPE =====
    CellValueType GetValueType() const { return valueType_; }
    bool IsEmpty() const { return valueType_ == CellValueType::Empty; }
    bool HasFormula() const { return valueType_ == CellValueType::Formula || !formulaText_.empty(); }
    // An error typed in or read, or the result of the cell's formula.
    bool HasError() const { return std::holds_alternative<CellErrorType>(value_); }
    bool IsNumeric() const {
        return valueType_ == CellValueType::Number ||
               valueType_ == CellValueType::Date ||
               valueType_ == CellValueType::Time ||
               valueType_ == CellValueType::DateTime ||
               valueType_ == CellValueType::Currency ||
               valueType_ == CellValueType::Percentage;
    }
    
    // ===== VALUE GETTERS =====
    
    // Get raw variant value
    const CellValueVariant& GetRawValue() const { return value_; }
    
    // Get as specific types (returns default/nullopt if wrong type)
    std::string GetText() const;
    double GetNumber() const;
    bool GetBoolean() const;
    CellErrorType GetError() const;
    DateTimeValue GetDateTime() const;
    CurrencyValue GetCurrency() const;
    
    // Get as optional (returns nullopt if wrong type)
    std::optional<std::string> TryGetText() const;
    std::optional<double> TryGetNumber() const;
    std::optional<bool> TryGetBoolean() const;
    std::optional<CellErrorType> TryGetError() const;
    
    // Get formatted display value
    std::string GetDisplayValue() const;

    // What an editor opens with: the formula, the text, or the number with all
    // its digits - "2397.3599" where the cell shows "2,397.36 €" - so that
    // editing a cell and leaving it as it is changes nothing.
    std::string GetEditText() const;
    // The colour the cell's format gives this value - red for a negative one
    // with NumberFormat::negativeRed, a code's [Blue] - or nothing.
    std::optional<Color> GetFormatColor() const;
    
    // Get formula text (empty if no formula)
    const std::string& GetFormulaText() const { return formulaText_; }
    
    // ===== VALUE SETTERS =====
    
    // Clear cell
    void Clear();
    void ClearContents();       // Clear value only, keep formatting
    void ClearFormats();        // Clear formatting only, keep value
    void ClearComments();
    void ClearHyperlinks();
    void ClearValidation();
    void ClearAll();
    
    // Set text value
    void SetText(const std::string& text);
    
    // Set numeric value
    void SetNumber(double value);
    
    // Set boolean value
    void SetBoolean(bool value);
    
    // Set error value
    void SetError(CellErrorType error);
    
    // Set date/time value
    void SetDate(int year, int month, int day);
    void SetTime(int hour, int minute, int second);
    void SetDateTime(int year, int month, int day, int hour, int minute, int second);
    void SetDateTime(const DateTimeValue& value);
    
    // Set a date, time or both (`kind`: Date, Time, DateTime) as the number it
    // is stored as: 1.5 is 36 hours, and a date keeps the time a format hides.
    void SetDateSerial(double serial, CellValueType kind);
    
    // Set currency value
    void SetCurrency(double amount, const std::string& currencyCode = "USD");
    
    // Set percentage (0.5 = 50%)
    void SetPercentage(double value);
    
    // Set formula
    void SetFormula(const std::string& formula);
    
    // Set from variant
    void SetValue(const CellValueVariant& value, CellValueType type);
    
    // Parse and set value from string (auto-detect type)
    // `decimalComma`: the person writes the decimal point as a comma ("1,5").
    void SetValueFromString(const std::string& input, bool decimalComma = LocaleUsesDecimalComma());
    // A number read by ParseSpreadsheetNumberEntry. An amount of money brings
    // its currency format, unless the cell has a format that is not one for
    // plain numbers (a percentage, a date, a custom code).
    void SetTypedNumber(const SpreadsheetNumberEntry& entry);
    
    // ===== FORMULA =====
    
    bool IsFormulaDirty() const { return formulaDirty_; }
    void MarkFormulaDirty() { formulaDirty_ = true; displayDirty_ = true; }
    void MarkFormulaClean() { formulaDirty_ = false; }
    
    // Get parsed formula (may be nullptr)
    std::shared_ptr<SpreadsheetFormula> GetFormula() const { return formula_; }
    void SetParsedFormula(std::shared_ptr<SpreadsheetFormula> formula) { formula_ = formula; }
    
    // Set formula result (called by formula engine)
    void SetFormulaResult(const CellValueVariant& result, CellValueType resultType);

    // ===== ARRAY FORMULAS =====
    // A formula whose result is an array covers more cells than its own
    // (UltraCanvasSpreadsheetFormula.h). The anchor holds the formula and the
    // top-left value; every other cell it covers holds a spilled value - a
    // plain value marked with where its formula is, never a formula itself.
    // Typing into a spilled cell makes it an ordinary cell again (and blocks
    // a dynamic spill: #SPILL!).

    FormulaArrayMode GetFormulaArrayMode() const { return arrayMode_; }
    // Spilling and SingleValue keep a 1 x 1 extent until calculated; a
    // FixedRange covers rows x cols from this cell. Set after SetFormula,
    // which resets it to Spilling.
    void SetFormulaArrayMode(FormulaArrayMode mode, int rows = 1, int cols = 1) {
        arrayMode_ = mode;
        arrayRows_ = std::max(1, rows);
        arrayCols_ = std::max(1, cols);
        spillBlocked_ = false;
    }
    // The size of the array the formula gives (a FixedRange's own size);
    // for a blocked spill the size it would cover.
    int GetArrayRows() const { return arrayRows_; }
    int GetArrayCols() const { return arrayCols_; }
    bool IsSpillBlocked() const { return spillBlocked_; }
    // Whether the last result was an array (even a 1 x 1 one): a dynamic
    // array formula, which .xlsx marks as one.
    bool HasArrayResult() const { return arrayResult_; }
    // Set by the engine after a calculation.
    void SetArrayExtent(int rows, int cols, bool blocked, bool arrayResult) {
        arrayRows_ = std::max(1, rows);
        arrayCols_ = std::max(1, cols);
        spillBlocked_ = blocked;
        arrayResult_ = arrayResult;
    }
    // The cells this formula fills now: more than itself for a fixed array
    // formula and for a dynamic one that spills.
    bool CoversArray() const {
        if (!HasFormula()) return false;
        if (arrayMode_ == FormulaArrayMode::FixedRange) return true;
        return arrayMode_ == FormulaArrayMode::Spilling && !spillBlocked_ &&
               (arrayRows_ > 1 || arrayCols_ > 1);
    }
    CellRange GetArrayRange() const {
        return CellRange(row_, col_, row_ + arrayRows_ - 1, col_ + arrayCols_ - 1);
    }

    // A value a formula elsewhere put here; anchorRowOffset / anchorColOffset
    // are how far up and left its formula is.
    void SetSpilledValue(const CellValueVariant& value, CellValueType type, int anchorRowOffset,
                         int anchorColOffset) {
        valueType_ = type;
        value_ = value;
        formulaText_.clear();
        formula_.reset();
        formulaDirty_ = false;
        displayDirty_ = true;
        ResetArrayState();
        spilledValue_ = true;
        spillRowOffset_ = anchorRowOffset;
        spillColOffset_ = anchorColOffset;
    }
    // Marks the value already here as spilled (a file read gives the values
    // of an array's cells as plain values).
    void MarkSpilledFrom(int anchorRowOffset, int anchorColOffset) {
        spilledValue_ = true;
        spillRowOffset_ = anchorRowOffset;
        spillColOffset_ = anchorColOffset;
    }
    bool IsSpilledValue() const { return spilledValue_; }
    // The cell whose formula spilled this value.
    CellAddress GetSpillAnchor() const { return CellAddress(row_ - spillRowOffset_, col_ - spillColOffset_); }

    // ===== STYLING =====
    
    // Get style (returns default if nullptr)
    const CellStyle& GetStyle() const;
    CellStyle* GetStyleMutable();
    
    // Check if has custom style
    bool HasCustomStyle() const { return style_ != nullptr; }
    
    // Set style (copies)
    void SetStyle(const CellStyle& style);
    
    // Set style (shared pointer)
    void SetStyleShared(std::shared_ptr<CellStyle> style) { style_ = style; displayDirty_ = true; }
    
    // Clear custom style (use default)
    void ClearStyle() { style_.reset(); displayDirty_ = true; }
    
    // Style convenience methods
    void SetFont(const CellFont& font);
    void SetFontFamily(const std::string& family);
    void SetFontSize(float size);
    void SetFontColor(const Color& color);
    void SetBold(bool bold = true);
    void SetItalic(bool italic = true);
    void SetUnderline(UnderlineStyle style = UnderlineStyle::Single);
    void SetStrikethrough(bool strike = true);
    
    void SetBackgroundColor(const Color& color);
    void SetFill(const CellFill& fill);
    
    void SetBorders(const CellBorders& borders);
    void SetBorder(const CellBorder& border);  // All sides
    void SetBorderLeft(const CellBorder& border);
    void SetBorderRight(const CellBorder& border);
    void SetBorderTop(const CellBorder& border);
    void SetBorderBottom(const CellBorder& border);
    
    void SetHorizontalAlignment(HorizontalAlignment align);
    void SetVerticalAlignment(VerticalAlignment align);
    void SetAlignment(HorizontalAlignment h, VerticalAlignment v);
    
    void SetNumberFormat(const NumberFormat& format);
    void SetTextWrap(bool wrap = true);
    void SetTextRotation(int degrees);  // -90 to 90
    void SetIndent(int level);
    void SetShrinkToFit(bool shrink = true);
    
    void SetLocked(bool locked = true);
    void SetHidden(bool hidden = true);
    
    // ===== COMMENT =====
    
    bool HasComment() const { return comment_ != nullptr; }
    const CellComment* GetComment() const { return comment_.get(); }
    CellComment* GetCommentMutable() { return comment_.get(); }
    
    void SetComment(const std::string& text, const std::string& author = "");
    void SetComment(const CellComment& comment);
    void RemoveComment() { comment_.reset(); }
    
    // ===== HYPERLINK =====
    
    bool HasHyperlink() const { return hyperlink_ != nullptr; }
    const CellHyperlink* GetHyperlink() const { return hyperlink_.get(); }
    
    void SetHyperlink(const std::string& target, HyperlinkType type = HyperlinkType::URL);
    void SetHyperlink(const CellHyperlink& link);
    void RemoveHyperlink() { hyperlink_.reset(); }
    
    // ===== DATA VALIDATION =====
    
    bool HasValidation() const { return validation_ != nullptr; }
    const DataValidation* GetValidation() const { return validation_.get(); }
    
    void SetValidation(const DataValidation& validation);
    void RemoveValidation() { validation_.reset(); }
    
    // True when the cell's value passes its own validation rule (always,
    // when it has none). On false, `errorMessage` gets the rule's error
    // message, or a default one. See CheckDataValidation below.
    bool ValidateValue(std::string* errorMessage = nullptr) const;
    
    // ===== MERGE =====
    
    bool IsPartOfMerge() const { return isPartOfMerge_; }
    const CellAddress& GetMergeOrigin() const { return mergeOrigin_; }
    
    void SetMergeInfo(bool isPartOfMerge, const CellAddress& origin = CellAddress()) {
        isPartOfMerge_ = isPartOfMerge;
        mergeOrigin_ = origin;
    }
    
    void ClearMergeInfo() {
        isPartOfMerge_ = false;
        mergeOrigin_ = CellAddress();
    }
    
    // ===== COMPARISON =====
    
    // Compare values for sorting
    int CompareValue(const SpreadsheetCell& other, bool ascending = true, bool caseSensitive = false) const;
    
    // ===== SERIALIZATION =====
    
    // Clone cell (deep copy)
    SpreadsheetCell Clone() const;
    
    // Get cell data size (approximate memory usage)
    size_t GetMemorySize() const;
    
private:
    // Ensure style exists (create default if needed)
    void EnsureStyle();
    
    // Update display value cache
    void UpdateDisplayValue() const;
    
    // Format number according to number format
    std::string FormatNumber(double value) const;
    
    // Format date according to date format
    std::string FormatDate(const DateTimeValue& value) const;
    
    // Default style singleton
    static const CellStyle& GetDefaultStyle();
};

// Checks `cell` (null: an empty cell) against `validation`, as a spreadsheet
// application does when a value is entered:
// - an empty cell passes when the rule allows blanks;
// - WholeNumber, Decimal, Date and Time need a number (a date or time is its
//   serial number) compared with formula1 / formula2 by the rule's operator;
//   WholeNumber also needs it whole. The bounds are dot-decimal numbers; a
//   Date bound may also be "YYYY-MM-DD" and a Time bound "HH:MM[:SS]";
// - TextLength compares the number of characters (not bytes) of the shown text;
// - List needs the shown text to be one of formula1's comma- or
//   semicolon-separated items (surrounding spaces and quotes ignored);
// - Custom (a formula) passes here, as does Any: it is evaluated on the sheet
//   (SpreadsheetSheet::ValidateCell), as are a list taken from cells and a
//   bound that is a formula ("=$B$1").
// A bound that cannot be read fails the check rather than passing it.
// On false, `errorMessage` gets the rule's errorMessage, or a default one.
bool CheckDataValidation(const DataValidation& validation, const SpreadsheetCell* cell,
                         std::string* errorMessage = nullptr);

// The items of a List rule's formula1, in order, as CheckDataValidation reads
// them (empty items dropped); empty for any other rule.
std::vector<std::string> DataValidationListItems(const DataValidation& validation);

// A Whole number / Decimal / Date / Time / Text length bound as the number
// CheckDataValidation compares with: a dot-decimal number, and for Date and
// Time also "YYYY-MM-DD" / "HH:MM[:SS]" as their serial number. Nothing for
// text that is none of these (a formula).
std::optional<double> ReadDataValidationBound(const std::string& text, ValidationType type);

// ============================================================================
// IMPLEMENTATION
// ============================================================================

inline SpreadsheetCell::SpreadsheetCell(const SpreadsheetCell& other)
    : row_(other.row_)
    , col_(other.col_)
    , valueType_(other.valueType_)
    , value_(other.value_)
    , formulaText_(other.formulaText_)
    , formula_(other.formula_)
    , formulaDirty_(other.formulaDirty_)
    , arrayMode_(other.arrayMode_)
    , arrayRows_(other.arrayRows_)
    , arrayCols_(other.arrayCols_)
    , spillBlocked_(other.spillBlocked_)
    , arrayResult_(other.arrayResult_)
    , spilledValue_(other.spilledValue_)
    , spillRowOffset_(other.spillRowOffset_)
    , spillColOffset_(other.spillColOffset_)
    , displayValue_(other.displayValue_)
    , displayDirty_(other.displayDirty_)
    , isPartOfMerge_(other.isPartOfMerge_)
    , mergeOrigin_(other.mergeOrigin_)
{
    if (other.style_) {
        style_ = std::make_shared<CellStyle>(*other.style_);
    }
    if (other.comment_) {
        comment_ = std::make_unique<CellComment>(*other.comment_);
    }
    if (other.hyperlink_) {
        hyperlink_ = std::make_unique<CellHyperlink>(*other.hyperlink_);
    }
    if (other.validation_) {
        validation_ = std::make_unique<DataValidation>(*other.validation_);
    }
}

inline SpreadsheetCell& SpreadsheetCell::operator=(const SpreadsheetCell& other) {
    if (this != &other) {
        row_ = other.row_;
        col_ = other.col_;
        valueType_ = other.valueType_;
        value_ = other.value_;
        formulaText_ = other.formulaText_;
        formula_ = other.formula_;
        formulaDirty_ = other.formulaDirty_;
        arrayMode_ = other.arrayMode_;
        arrayRows_ = other.arrayRows_;
        arrayCols_ = other.arrayCols_;
        spillBlocked_ = other.spillBlocked_;
        arrayResult_ = other.arrayResult_;
        spilledValue_ = other.spilledValue_;
        spillRowOffset_ = other.spillRowOffset_;
        spillColOffset_ = other.spillColOffset_;
        displayValue_ = other.displayValue_;
        displayDirty_ = other.displayDirty_;
        isPartOfMerge_ = other.isPartOfMerge_;
        mergeOrigin_ = other.mergeOrigin_;
        
        style_ = other.style_ ? std::make_shared<CellStyle>(*other.style_) : nullptr;
        comment_ = other.comment_ ? std::make_unique<CellComment>(*other.comment_) : nullptr;
        hyperlink_ = other.hyperlink_ ? std::make_unique<CellHyperlink>(*other.hyperlink_) : nullptr;
        validation_ = other.validation_ ? std::make_unique<DataValidation>(*other.validation_) : nullptr;
    }
    return *this;
}

// ===== VALUE GETTERS =====

inline std::string SpreadsheetCell::GetText() const {
    if (auto* str = std::get_if<std::string>(&value_)) {
        return *str;
    }
    return GetDisplayValue();
}

inline double SpreadsheetCell::GetNumber() const {
    if (auto* num = std::get_if<double>(&value_)) {
        return *num;
    }
    if (auto* curr = std::get_if<CurrencyValue>(&value_)) {
        return curr->amount;
    }
    return 0.0;
}

inline bool SpreadsheetCell::GetBoolean() const {
    if (auto* b = std::get_if<bool>(&value_)) {
        return *b;
    }
    return false;
}

inline CellErrorType SpreadsheetCell::GetError() const {
    if (auto* err = std::get_if<CellErrorType>(&value_)) {
        return *err;
    }
    return CellErrorType::NoError;
}

inline DateTimeValue SpreadsheetCell::GetDateTime() const {
    if (auto* num = std::get_if<double>(&value_)) {
        return DateTimeValue(*num);
    }
    return DateTimeValue();
}

inline CurrencyValue SpreadsheetCell::GetCurrency() const {
    if (auto* curr = std::get_if<CurrencyValue>(&value_)) {
        return *curr;
    }
    return CurrencyValue(GetNumber());
}

inline std::optional<std::string> SpreadsheetCell::TryGetText() const {
    if (auto* str = std::get_if<std::string>(&value_)) {
        return *str;
    }
    return std::nullopt;
}

inline std::optional<double> SpreadsheetCell::TryGetNumber() const {
    if (auto* num = std::get_if<double>(&value_)) {
        return *num;
    }
    // An amount of money is a number too: it counts in every sum.
    if (auto* money = std::get_if<CurrencyValue>(&value_)) {
        return money->amount;
    }
    return std::nullopt;
}

inline std::optional<bool> SpreadsheetCell::TryGetBoolean() const {
    if (auto* b = std::get_if<bool>(&value_)) {
        return *b;
    }
    return std::nullopt;
}

inline std::optional<CellErrorType> SpreadsheetCell::TryGetError() const {
    if (auto* err = std::get_if<CellErrorType>(&value_)) {
        return *err;
    }
    return std::nullopt;
}

inline std::string SpreadsheetCell::GetDisplayValue() const {
    if (displayDirty_) {
        UpdateDisplayValue();
    }
    return displayValue_;
}

// ===== VALUE SETTERS =====

inline void SpreadsheetCell::Clear() {
    ClearAll();
}

inline void SpreadsheetCell::ClearContents() {
    valueType_ = CellValueType::Empty;
    value_ = std::monostate{};
    formulaText_.clear();
    formula_.reset();
    formulaDirty_ = false;
    ResetArrayState();
    displayDirty_ = true;
}

inline void SpreadsheetCell::ClearFormats() {
    style_.reset();
    displayDirty_ = true;
}

inline void SpreadsheetCell::ClearComments() {
    comment_.reset();
}

inline void SpreadsheetCell::ClearHyperlinks() {
    hyperlink_.reset();
}

inline void SpreadsheetCell::ClearValidation() {
    validation_.reset();
}

inline void SpreadsheetCell::ClearAll() {
    ClearContents();
    ClearFormats();
    ClearComments();
    ClearHyperlinks();
    ClearValidation();
    ClearMergeInfo();
}

inline void SpreadsheetCell::SetText(const std::string& text) {
    valueType_ = CellValueType::Text;
    value_ = text;
    formulaText_.clear();
    formula_.reset();
    ResetArrayState();
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetNumber(double value) {
    valueType_ = CellValueType::Number;
    value_ = value;
    formulaText_.clear();
    formula_.reset();
    ResetArrayState();
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetBoolean(bool value) {
    valueType_ = CellValueType::Boolean;
    value_ = value;
    formulaText_.clear();
    formula_.reset();
    ResetArrayState();
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetError(CellErrorType error) {
    valueType_ = CellValueType::Error;
    value_ = error;
    formulaText_.clear();
    formula_.reset();
    ResetArrayState();
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetDate(int year, int month, int day) {
    SetDateTime(DateTimeValue::FromDate(year, month, day));
    valueType_ = CellValueType::Date;
}

inline void SpreadsheetCell::SetTime(int hour, int minute, int second) {
    SetDateTime(DateTimeValue::FromTime(hour, minute, second));
    valueType_ = CellValueType::Time;
}

inline void SpreadsheetCell::SetDateTime(int year, int month, int day, int hour, int minute, int second) {
    SetDateTime(DateTimeValue::FromDateTime(year, month, day, hour, minute, second));
}

inline void SpreadsheetCell::SetDateTime(const DateTimeValue& value) {
    valueType_ = CellValueType::DateTime;
    value_ = value.serialNumber;
    formulaText_.clear();
    formula_.reset();
    ResetArrayState();
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetDateSerial(double serial, CellValueType kind) {
    SetDateTime(DateTimeValue(serial));
    valueType_ = kind;
}

inline void SpreadsheetCell::SetCurrency(double amount, const std::string& currencyCode) {
    valueType_ = CellValueType::Currency;
    value_ = CurrencyValue(amount, currencyCode);
    formulaText_.clear();
    formula_.reset();
    ResetArrayState();
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetPercentage(double value) {
    valueType_ = CellValueType::Percentage;
    value_ = value;
    formulaText_.clear();
    formula_.reset();
    ResetArrayState();
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetFormula(const std::string& formula) {
    formulaText_ = formula;
    valueType_ = CellValueType::Formula;
    formulaDirty_ = true;
    displayDirty_ = true;
    formula_.reset();  // Will be parsed by formula engine
    ResetArrayState();   // a dynamic formula until said otherwise
}

inline void SpreadsheetCell::SetValue(const CellValueVariant& value, CellValueType type) {
    value_ = value;
    valueType_ = type;
    spilledValue_ = false;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetValueFromString(const std::string& input, bool decimalComma) {
    if (input.empty()) {
        ClearContents();
        return;
    }
    
    // Check for formula
    if (input[0] == '=') {
        SetFormula(input);
        return;
    }
    
    // Check for boolean
    std::string upper = input;
    for (auto& c : upper) c = toupper(c);
    if (upper == "TRUE" || upper == "FALSE") {
        SetBoolean(upper == "TRUE");
        return;
    }
    
    // A number: "45%" is the percentage 0.45, "-1481.11 €" the amount in a
    // currency format. Until 2026-12 an amount with its currency was kept as
    // text, and a SUM over it left it out. Words std::stod reads as numbers
    // ("nan", "0x10") stay text (ParseSpreadsheetNumberEntry).
    SpreadsheetNumberEntry entry;
    if (ParseSpreadsheetNumberEntry(input, entry, decimalComma)) {
        SetTypedNumber(entry);
        return;
    }
    
    // Default to text
    SetText(input);
}

inline void SpreadsheetCell::SetTypedNumber(const SpreadsheetNumberEntry& entry) {
    if (entry.percent) {
        SetPercentage(entry.value);
        return;
    }
    SetNumber(entry.value);
    if (!entry.currency) return;
    const NumberFormat& current = GetStyle().numberFormat;
    if (current.useFormatCode) return;
    if (current.category == NumberFormatCategory::General || current.category == NumberFormatCategory::Number ||
        current.category == NumberFormatCategory::Text || current.category == NumberFormatCategory::Currency) {
        std::string held = current.currencySymbol;
        while (!held.empty() && held.back() == ' ') held.pop_back();
        // A cell already in this currency keeps its decimals and grouping.
        if (current.category == NumberFormatCategory::Currency && held == entry.currencySymbol) return;
        NumberFormat format = CurrencyFormatOfEntry(entry);
        format.negativeRed = current.negativeRed;
        SetNumberFormat(format);
    }
}

inline void SpreadsheetCell::SetFormulaResult(const CellValueVariant& result, CellValueType resultType) {
    (void)resultType;
    value_ = result;
    // Keep valueType_ as Formula, but store result
    formulaDirty_ = false;
    displayDirty_ = true;
}

// ===== STYLING =====

inline const CellStyle& SpreadsheetCell::GetDefaultStyle() {
    static CellStyle defaultStyle;
    return defaultStyle;
}

inline const CellStyle& SpreadsheetCell::GetStyle() const {
    return style_ ? *style_ : GetDefaultStyle();
}

inline CellStyle* SpreadsheetCell::GetStyleMutable() {
    EnsureStyle();
    return style_.get();
}

inline void SpreadsheetCell::SetStyle(const CellStyle& style) {
    style_ = std::make_shared<CellStyle>(style);
    displayDirty_ = true;
}

inline void SpreadsheetCell::EnsureStyle() {
    if (!style_) {
        style_ = std::make_shared<CellStyle>(GetDefaultStyle());
    }
}

inline void SpreadsheetCell::SetFont(const CellFont& font) {
    EnsureStyle();
    style_->font = font;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetFontFamily(const std::string& family) {
    EnsureStyle();
    style_->font.family = family;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetFontSize(float size) {
    EnsureStyle();
    style_->font.size = size;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetFontColor(const Color& color) {
    EnsureStyle();
    style_->font.color = color;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetBold(bool bold) {
    EnsureStyle();
    style_->font.bold = bold;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetItalic(bool italic) {
    EnsureStyle();
    style_->font.italic = italic;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetUnderline(UnderlineStyle style) {
    EnsureStyle();
    style_->font.underline = style;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetStrikethrough(bool strike) {
    EnsureStyle();
    style_->font.strikethrough = strike;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetBackgroundColor(const Color& color) {
    EnsureStyle();
    style_->fill = CellFill::Solid(color);
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetFill(const CellFill& fill) {
    EnsureStyle();
    style_->fill = fill;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetBorders(const CellBorders& borders) {
    EnsureStyle();
    style_->borders = borders;
}

inline void SpreadsheetCell::SetBorder(const CellBorder& border) {
    EnsureStyle();
    style_->borders.SetAll(border);
}

inline void SpreadsheetCell::SetBorderLeft(const CellBorder& border) {
    EnsureStyle();
    style_->borders.left = border;
}

inline void SpreadsheetCell::SetBorderRight(const CellBorder& border) {
    EnsureStyle();
    style_->borders.right = border;
}

inline void SpreadsheetCell::SetBorderTop(const CellBorder& border) {
    EnsureStyle();
    style_->borders.top = border;
}

inline void SpreadsheetCell::SetBorderBottom(const CellBorder& border) {
    EnsureStyle();
    style_->borders.bottom = border;
}

inline void SpreadsheetCell::SetHorizontalAlignment(HorizontalAlignment align) {
    EnsureStyle();
    style_->hAlign = align;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetVerticalAlignment(VerticalAlignment align) {
    EnsureStyle();
    style_->vAlign = align;
}

inline void SpreadsheetCell::SetAlignment(HorizontalAlignment h, VerticalAlignment v) {
    EnsureStyle();
    style_->hAlign = h;
    style_->vAlign = v;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetNumberFormat(const NumberFormat& format) {
    EnsureStyle();
    style_->numberFormat = format;
    displayDirty_ = true;
}

inline void SpreadsheetCell::SetTextWrap(bool wrap) {
    EnsureStyle();
    style_->wrapText = wrap;
}

inline void SpreadsheetCell::SetTextRotation(int degrees) {
    EnsureStyle();
    style_->textRotation = std::max(-90, std::min(90, degrees));
}

inline void SpreadsheetCell::SetIndent(int level) {
    EnsureStyle();
    style_->indent = std::max(0, level);
}

inline void SpreadsheetCell::SetShrinkToFit(bool shrink) {
    EnsureStyle();
    style_->shrinkToFit = shrink;
}

inline void SpreadsheetCell::SetLocked(bool locked) {
    EnsureStyle();
    style_->locked = locked;
}

inline void SpreadsheetCell::SetHidden(bool hidden) {
    EnsureStyle();
    style_->hidden = hidden;
}

// ===== COMMENT =====

inline void SpreadsheetCell::SetComment(const std::string& text, const std::string& author) {
    comment_ = std::make_unique<CellComment>(text, author);
}

inline void SpreadsheetCell::SetComment(const CellComment& comment) {
    comment_ = std::make_unique<CellComment>(comment);
}

// ===== HYPERLINK =====

inline void SpreadsheetCell::SetHyperlink(const std::string& target, HyperlinkType type) {
    hyperlink_ = std::make_unique<CellHyperlink>(target, type);
}

inline void SpreadsheetCell::SetHyperlink(const CellHyperlink& link) {
    hyperlink_ = std::make_unique<CellHyperlink>(link);
}

// ===== VALIDATION =====

inline void SpreadsheetCell::SetValidation(const DataValidation& validation) {
    validation_ = std::make_unique<DataValidation>(validation);
}

// ValidateValue is defined in core/UltraCanvasSpreadsheetSheet.cpp, beside
// CheckDataValidation, which does the work for it and for
// SpreadsheetSheet::ValidateCell.

// ===== EDITING =====

inline std::string SpreadsheetCell::GetEditText() const {
    if (HasFormula()) return GetFormulaText();
    switch (valueType_) {
        case CellValueType::Number:
        case CellValueType::Currency:
        case CellValueType::Percentage: {
            const double value = valueType_ == CellValueType::Percentage ? GetNumber() * 100.0 : GetNumber();
            char buffer[64];
            // Whole numbers as such, not "1e+15"; else every digit that counts.
            if (value == std::floor(value) && std::fabs(value) < 1e15) snprintf(buffer, sizeof(buffer), "%.0f", value);
            else snprintf(buffer, sizeof(buffer), "%.15g", value);   // locale-ok: typed back by a person
            std::string text = buffer;
            if (valueType_ == CellValueType::Percentage) text += "%";
            return text;
        }
        default:
            return GetText();
    }
}

inline std::optional<Color> SpreadsheetCell::GetFormatColor() const {
    const NumberFormat& format = GetStyle().numberFormat;
    const bool number = IsNumeric() || (HasFormula() && std::holds_alternative<double>(value_));
    if (format.UsesFormatCode()) {
        if (number) return FormatValueWithCode(GetNumber(), format.formatCode).color;
        if (valueType_ == CellValueType::Text) return FormatTextWithCode(GetText(), format.formatCode).color;
        return std::nullopt;
    }
    if (format.negativeRed && number && GetNumber() < 0.0) return Color(255, 0, 0);
    return std::nullopt;
}

// ===== COMPARISON =====

inline int SpreadsheetCell::CompareValue(const SpreadsheetCell& other, bool ascending, bool caseSensitive) const {
    int result = 0;
    
    // Empty cells sort last, in either direction
    if (IsEmpty() && other.IsEmpty()) return 0;
    if (IsEmpty()) return 1;
    if (other.IsEmpty()) return -1;
    
    // Errors sort after empty
    if (HasError() && other.HasError()) return 0;
    if (HasError()) return ascending ? 1 : -1;
    if (other.HasError()) return ascending ? -1 : 1;
    
    // Numbers (a formula's too) before texts before TRUE and FALSE, as in a
    // formula's comparison
    auto rank = [](const SpreadsheetCell& cell) { return cell.TryGetNumber() ? 0 : cell.TryGetBoolean() ? 2 : 1; };
    const int rankA = rank(*this), rankB = rank(other);
    if (rankA != rankB) {
        result = rankA < rankB ? -1 : 1;
    } else if (rankA == 0) {
        const double a = GetNumber(), b = other.GetNumber();
        result = (a < b) ? -1 : (a > b) ? 1 : 0;
    } else if (rankA == 2) {
        result = static_cast<int>(GetBoolean()) - static_cast<int>(other.GetBoolean());
    } else {
        const std::string a = GetDisplayValue(), b = other.GetDisplayValue();
        result = CompareFormulaTexts(a, b);
        if (result == 0 && caseSensitive) result = b.compare(a);   // "a" before "A"
        result = result < 0 ? -1 : result > 0 ? 1 : 0;
    }
    
    return ascending ? result : -result;
}

// ===== CLONE =====

inline SpreadsheetCell SpreadsheetCell::Clone() const {
    return SpreadsheetCell(*this);
}

// ===== MEMORY SIZE =====

inline size_t SpreadsheetCell::GetMemorySize() const {
    size_t size = sizeof(SpreadsheetCell);
    
    if (auto* str = std::get_if<std::string>(&value_)) {
        size += str->capacity();
    }
    size += formulaText_.capacity();
    size += displayValue_.capacity();
    
    if (style_) size += sizeof(CellStyle);
    if (comment_) size += sizeof(CellComment) + comment_->text.capacity();
    if (hyperlink_) size += sizeof(CellHyperlink) + hyperlink_->target.capacity();
    if (validation_) size += sizeof(DataValidation);
    
    return size;
}

// ===== DISPLAY VALUE =====

inline void SpreadsheetCell::UpdateDisplayValue() const {
    displayDirty_ = false;
    
    switch (valueType_) {
        case CellValueType::Empty:
            displayValue_.clear();
            break;
            
        case CellValueType::Text:
            if (auto* str = std::get_if<std::string>(&value_)) {
                const NumberFormat& format = GetStyle().numberFormat;
                displayValue_ = format.UsesFormatCode() ? FormatTextWithCode(*str, format.formatCode).text : *str;
            }
            break;
            
        case CellValueType::Number:
            if (auto* num = std::get_if<double>(&value_)) {
                displayValue_ = FormatNumber(*num);
            }
            break;

        case CellValueType::Percentage:
            // Under General a percentage shows as one ("45%", "12.5%");
            // a format the cell was given decides otherwise.
            if (auto* num = std::get_if<double>(&value_)) {
                displayValue_ = GetStyle().numberFormat.category == NumberFormatCategory::General
                                    ? FormatNumber(*num * 100.0) + "%"
                                    : FormatNumber(*num);
            }
            break;
            
        case CellValueType::Boolean:
            if (auto* b = std::get_if<bool>(&value_)) {
                displayValue_ = *b ? "TRUE" : "FALSE";
            }
            break;
            
        case CellValueType::Error:
            if (auto* err = std::get_if<CellErrorType>(&value_)) {
                displayValue_ = CellErrorToString(*err);
            }
            break;
            
        case CellValueType::Date:
        case CellValueType::Time:
        case CellValueType::DateTime:
            if (auto* num = std::get_if<double>(&value_)) {
                displayValue_ = FormatDate(DateTimeValue(*num));
            }
            break;
            
        case CellValueType::Currency:
            if (auto* curr = std::get_if<CurrencyValue>(&value_)) {
                // When the cell carries a currency/accounting number format
                // (e.g. loaded from an ODS number:currency-style), let
                // FormatNumber render the symbol, position, grouping and sign
                // exactly as authored ("2,397.36 €"). Otherwise fall back to a
                // neutral "CODE amount" form ("EUR 2397.36").
                NumberFormatCategory cat = GetStyle().numberFormat.category;
                if (cat == NumberFormatCategory::Currency ||
                    cat == NumberFormatCategory::Accounting || GetStyle().numberFormat.UsesFormatCode()) {
                    displayValue_ = FormatNumber(curr->amount);
                } else {
                    displayValue_ = curr->currencyCode + " " + FormatNumber(curr->amount);
                }
            }
            break;
            
        case CellValueType::Formula:
            // Display the calculated result
            if (formulaDirty_) {
                displayValue_ = formulaText_;  // Show formula if not calculated
            } else if (auto* str = std::get_if<std::string>(&value_)) {
                displayValue_ = *str;
            } else if (auto* num = std::get_if<double>(&value_)) {
                displayValue_ = FormatNumber(*num);
            } else if (auto* b = std::get_if<bool>(&value_)) {
                displayValue_ = *b ? "TRUE" : "FALSE";
            } else if (auto* err = std::get_if<CellErrorType>(&value_)) {
                displayValue_ = CellErrorToString(*err);
            } else {
                displayValue_.clear();
            }
            break;
    }
}

inline std::string SpreadsheetCell::FormatNumber(double value) const {
    const NumberFormat& fmt = GetStyle().numberFormat;
    if (fmt.UsesFormatCode()) return FormatValueWithCode(value, fmt.formatCode).text;

    switch (fmt.category) {
        case NumberFormatCategory::Percentage:
            return FormatFixedNumber(value * 100.0, fmt.decimalPlaces, fmt.useThousandsSeparator) + "%";

        case NumberFormatCategory::Scientific: {
            char buffer[64];
            snprintf(buffer, sizeof(buffer), "%.*e", fmt.decimalPlaces, value);
            return std::string(buffer);
        }

        case NumberFormatCategory::Currency:
        case NumberFormatCategory::Accounting: {
            const std::string num = FormatFixedNumber(std::fabs(value), fmt.decimalPlaces, fmt.useThousandsSeparator);
            std::string body = fmt.currencySymbolAfter
                ? num + " " + fmt.currencySymbol
                : fmt.currencySymbol + num;
            if (value >= 0.0) return body;
            // Accounting wraps negatives in parentheses; currency uses a sign.
            return (fmt.category == NumberFormatCategory::Accounting)
                ? "(" + body + ")"
                : "-" + body;
        }

        case NumberFormatCategory::General:
            return FormatGeneralNumber(value);

        case NumberFormatCategory::Number:
        default: {
            const std::string num = FormatFixedNumber(std::fabs(value), fmt.decimalPlaces, fmt.useThousandsSeparator);
            return value < 0.0 ? "-" + num : num;
        }
    }
}

inline std::string SpreadsheetCell::FormatDate(const DateTimeValue& value) const {
    int year, month, day, hour, minute, second;
    value.ToDate(year, month, day);
    value.ToTime(hour, minute, second);

    const NumberFormat& fmt = GetStyle().numberFormat;
    if (fmt.UsesFormatCode()) return FormatValueWithCode(value.serialNumber, fmt.formatCode).text;

    // Honour an explicit format code (e.g. "DD/MM/YY", "MM / YYYY") when the
    // loader has supplied one from the document's number:date-style. Tokens:
    //   YYYY/YY year, MM/M month, DD/D day, HH/H hour, NN minute, SS second.
    // Anything else is copied literally. Falls back to ISO defaults when no
    // usable code is present.
    const std::string& code = fmt.formatCode;
    bool hasCode = !code.empty() && code != "General" &&
                   (code.find('Y') != std::string::npos ||
                    code.find('M') != std::string::npos ||
                    code.find('D') != std::string::npos ||
                    code.find('H') != std::string::npos ||
                    code.find('N') != std::string::npos ||
                    code.find('S') != std::string::npos);
    if (hasCode) {
        std::string out;
        char buf[16];
        // "HH:MM:SS" - MM behind the hours is the minutes.
        bool afterHours = false;
        for (size_t i = 0; i < code.size();) {
            auto starts = [&](const char* tok) {
                return code.compare(i, std::strlen(tok), tok) == 0;
            };
            if (starts("YYYY")) { snprintf(buf, sizeof(buf), "%04d", year); out += buf; i += 4; }
            else if (starts("YY")) { snprintf(buf, sizeof(buf), "%02d", year % 100); out += buf; i += 2; }
            else if (starts("MM")) {
                snprintf(buf, sizeof(buf), "%02d", afterHours ? minute : month);
                out += buf; i += 2; afterHours = false;
            }
            else if (starts("M"))  { snprintf(buf, sizeof(buf), "%d", month); out += buf; i += 1; }
            else if (starts("DD")) { snprintf(buf, sizeof(buf), "%02d", day); out += buf; i += 2; }
            else if (starts("D"))  { snprintf(buf, sizeof(buf), "%d", day); out += buf; i += 1; }
            else if (starts("HH")) { snprintf(buf, sizeof(buf), "%02d", hour); out += buf; i += 2; afterHours = true; }
            else if (starts("H"))  { snprintf(buf, sizeof(buf), "%d", hour); out += buf; i += 1; afterHours = true; }
            else if (starts("NN")) { snprintf(buf, sizeof(buf), "%02d", minute); out += buf; i += 2; }
            else if (starts("SS")) { snprintf(buf, sizeof(buf), "%02d", second); out += buf; i += 2; }
            else { out += code[i]; i += 1; }
        }
        return out;
    }

    char buffer[64];

    switch (fmt.category) {
        case NumberFormatCategory::Date:
            snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", year, month, day);
            break;

        case NumberFormatCategory::Time:
            snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", hour, minute, second);
            break;

        case NumberFormatCategory::DateTime:
        default:
            snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d",
                     year, month, day, hour, minute, second);
            break;
    }

    return std::string(buffer);
}

} // namespace UltraCanvas

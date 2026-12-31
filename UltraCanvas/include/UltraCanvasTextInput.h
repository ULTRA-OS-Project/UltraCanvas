// include/UltraCanvasTextInput.h
// Advanced text input component with validation, formatting, and feedback systems
// Version: 1.21.0 - TextInputStyle::borderRadius is drawn, the theme's while the style states none
// Version: 1.20.0 - spell checking: SetSpellCheckEnabled marks misspelled words, the right-click menu
//                  and F7 offer what was meant, SetAutoCorrectEnabled corrects them as they are typed
// Version: 1.19.0 - GetTextPositionBounds
// Version: 1.18.0 - SetCompletionHint: text the field proposes after the user's own, in the
//                  placeholder colour (a formula's missing arguments); SetTextMarks: wavy marks
//                  under parts of the text (misspelled words); GetTextPositionAt, onRightClick
// Version: 1.17.0 - an edit menu (Cut, Copy, Paste, Select All) at a right-click or where a finger
//                  rests (SetEditContextMenu); a finger on the selection keeps it until it lifts
// Version: 1.16.0 - SetLeadingIcon: an icon inside the field before the text (a search
//                  field's magnifier), in the placeholder colour
// Version: 1.15.0 - IAccessibleText: a screen reader gets the text, caret, selection and
//                  character boxes (never in password mode), and hears the text, caret
//                  and selection change
// Version: 1.14.0 - FromTheme sets the body font; the SetStyle rule and the constructor tail
// Version: 1.13.0 - the text and the placeholder are shaped once and kept (UltraCanvasTextLayoutCache)
// Version: 1.12.0 - SetClearButtonText: the clear button can carry a word
//                  ("Reset") instead of the cross; TextInputType::Search shows
//                  the clear button, as its description always said
// Version: 1.11.0 - TextInputStyle::FromTheme, ApplyTheme
// Version: 1.10.0
// Last Modified: 2026-12-26
// V1.10.0: An input method's composition (pre-edit text) is drawn in the field,
//   underlined at the caret, instead of in the input method's own window
//   (DrawsTextComposition, GetCompositionText). It is never part of the text.
// V1.8.0: SetFormatter fills the placeholder only when the field has none
//   (it used to overwrite the caller's and leave an empty one empty); the rules
//   SetInputType adds are replaced when the type changes instead of stacking,
//   while rules added with AddValidationRule stay; the Currency formatter's
//   unformat no longer reads front() of an empty string; the builder keeps
//   float geometry (it stored long) and CreateTextInput, CreatePasswordInput
//   and CreateRevealablePasswordInput take float x/y/w/h like the others.
//   A new input type also replaces the formatter (and its placeholder) the
//   previous type chose - Phone -> Text no longer stays phone-formatted - and
//   the builder applies a placeholder or formatter only when it was given one,
//   so a built Phone, Currency or Date field keeps its type's formatting. The
//   format rules (Email, Phone, Numeric, Range, Pattern) accept an empty field:
//   only Required says a field must be filled, as in HTML forms.
// V1.7.1: SetFontSize and SetStyle show the new font: they re-clamp the
//   horizontal scroll (every character, and the caret, moves with the font),
//   invalidate the layout and redraw. Before, the field went on drawing the
//   old size until something else made it repaint.
// V1.7.0: Describes itself to screen readers as a text field, and in password
//   mode as a password field (IsAccessiblePassword), so assistive technology
//   treats the content as private instead of as an unnamed, unknown element.
// V1.6.0: The password eye button is on by default. A masked field with no way
//   to read it back made every typo a blind retry; SetShowPasswordToggle(false)
//   still turns it off for a field that must never show its text.
// V1.5.0: Caret movement, Backspace/Delete, hit testing, masking and the length
//   limit all count characters instead of bytes, so a name like "Fröhling"
//   edits normally instead of being split into invalid UTF-8.
// V1.4.0: Password fields can show an in-field reveal ("eye") button and/or be
//   toggled programmatically between masked and plain text.
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextLayoutCache.h"
#include "UltraCanvasEvent.h"
#include <optional>
#include <string>
#include <vector>
#include <functional>
#include <regex>
#include <memory>
#include <chrono>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <algorithm>

namespace UltraCanvas {

class UltraCanvasMenu;
struct SpellError;           // UltraCanvasSpellChecker.h
struct SpellCheckOptions;
struct SpellAutoCorrection;

// ===== TEXT INPUT TYPE DEFINITIONS =====
enum class TextInputType {
    Text,           // Plain text input
    Password,       // Password field with masking
    Email,          // Email validation
    Phone,          // Phone number formatting
    Number,         // Numeric input only
    Integer,        // Integer numbers only
    Decimal,        // Decimal numbers
    Currency,       // Currency formatting
    Date,           // Date input
    Time,           // Time input
    DateTime,       // Date and time
    URL,            // URL validation
    Search,         // Search field: shows the clear button (SetShowClearButton)
    Custom          // Custom validation rules
};

enum class ValidationState {
    NoValidation,           // No validation performed
    Valid,          // Input is valid
    Invalid,        // Input is invalid
    Warning,        // Input has warnings
    Processing,     // Validation in progress
    Required        // Required field indicator
};

// *** REMOVED DUPLICATE ENUM - Using TextAlignment from UltraCanvasRenderInterface.h ***

enum class AutoComplete {
    Off, On, Name, Email, Username, CurrentPassword, NewPassword, 
    OneTimeCode, Organization, StreetAddress, Country, PostalCode
};

// ===== VALIDATION SYSTEM =====
struct ValidationRule {
    std::string name;
    std::string errorMessage;
    std::function<bool(const std::string&)> validator;
    bool isRequired = false;
    int priority = 0;  // Higher priority rules checked first
    
    ValidationRule() = default;
    ValidationRule(const std::string& ruleName, const std::string& message, 
                  std::function<bool(const std::string&)> validatorFunc, bool required = false)
        : name(ruleName), errorMessage(message), validator(validatorFunc), isRequired(required) {}
    
    // Predefined validation rules
    static ValidationRule Required(const std::string& message = "This field is required");
    static ValidationRule MinLength(int minLen, const std::string& message = "");
    static ValidationRule MaxLength(int maxLen, const std::string& message = "");
    static ValidationRule Email(const std::string& message = "Invalid email format");
    static ValidationRule Phone(const std::string& message = "Invalid phone format");
    static ValidationRule Numeric(const std::string& message = "Must be a number");
    static ValidationRule Range(double min, double max, const std::string& message = "");
    static ValidationRule Pattern(const std::string& pattern, const std::string& message = "Invalid format");
    static ValidationRule RequireUppercase(int minCount = 1, const std::string& message = "");
    static ValidationRule RequireLowercase(int minCount = 1, const std::string& message = "");
    static ValidationRule RequireDigit(int minCount = 1, const std::string& message = "");
    static ValidationRule RequireSpecialChar(int minCount = 1, const std::string& message = "");
    static ValidationRule NoRepeatingChars(int maxRepeat = 3, const std::string& message = "");
    static ValidationRule NoSequentialChars(int maxSequence = 3, const std::string& message = "");
    static ValidationRule NoCommonPasswords(const std::string& message = "This password is too common");
    static ValidationRule NoUserInfo(const std::string& username, const std::string& email = "", const std::string& message = "");

// ===== PASSWORD STRENGTH CALCULATION HELPER =====
// This is a STATIC HELPER function, not a ValidationRule
// Add this as a static method in ValidationRule struct
    static float CalculatePasswordStrength(const std::string& password);
// ===== PASSWORD STRENGTH LEVEL HELPER =====
    static std::string GetPasswordStrengthLevel(float strength);
    static Color GetPasswordStrengthColor(float strength);
};


struct ValidationResult {
    ValidationState state = ValidationState::NoValidation;
    std::string message;
    std::string ruleName;
    bool isValid = true;
    
    ValidationResult() = default;
    ValidationResult(ValidationState validationState, const std::string& msg = "", const std::string& rule = "")
        : state(validationState), message(msg), ruleName(rule), isValid(validationState == ValidationState::Valid || validationState == ValidationState::NoValidation) {}
    
    static ValidationResult Valid() {
        return ValidationResult(ValidationState::Valid);
    }
    static ValidationResult Invalid(const std::string& message, const std::string& rule = "") {
        return ValidationResult(ValidationState::Invalid, message, rule);
    }
    static ValidationResult Warning(const std::string& message, const std::string& rule = "") {
        return ValidationResult(ValidationState::Warning, message, rule);
    }
};

// ===== TEXT FORMATTING SYSTEM =====
struct TextFormatter {
    std::string name;
    std::function<std::string(const std::string&)> formatFunction;
    std::function<std::string(const std::string&)> unformatFunction;
    std::string inputMask;
    std::string placeholder;
    
    TextFormatter() = default;
    TextFormatter(const std::string& formatterName, 
                 std::function<std::string(const std::string&)> formatFunc,
                 std::function<std::string(const std::string&)> unformatFunc,
                 const std::string& mask = "",
                 const std::string& placeholderText = "")
        : name(formatterName), formatFunction(formatFunc), unformatFunction(unformatFunc), inputMask(mask), placeholder(placeholderText) {}
    
    static TextFormatter NoFormat() {
        return TextFormatter("NoneFill",
            [](const std::string& value) { return value; },
            [](const std::string& value) { return value; });
    }
    
    static TextFormatter Phone() {
        return TextFormatter("Phone",
            [](const std::string& value) {
                std::string digits;
                for (char c : value) {
                    if (std::isdigit(c)) digits += c;
                }
                if (digits.length() >= 10) {
                    return "(" + digits.substr(0, 3) + ") " + digits.substr(3, 3) + "-" + digits.substr(6);
                }
                return value;
            },
            [](const std::string& value) {
                std::string digits;
                for (char c : value) {
                    if (std::isdigit(c)) digits += c;
                }
                return digits;
            },
            "(000) 000-0000",
            "(555) 123-4567");
    }
    
    static TextFormatter Currency() {
        return TextFormatter("Currency",
            [](const std::string& value) {
                try {
                    double val = std::stod(value);   // locale-ok: the user typed this into the field
                    return "$" + std::to_string(val);
                } catch (...) {
                    return value;
                }
            },
            [](const std::string& value) {
                // An empty field unformats to empty: front() of an empty
                // string is undefined behaviour.
                std::string result = value;
                if (!result.empty() && result.front() == '$') result = result.substr(1);
                return result;
            },
            "$0.00",
            "$0.00");
    }
    
    static TextFormatter Date() {
        return TextFormatter("Date",
            [](const std::string& value) {
                // Simple date formatting MM/DD/YYYY
                std::string digits;
                for (char c : value) {
                    if (std::isdigit(c)) digits += c;
                }
                if (digits.length() >= 8) {
                    return digits.substr(0, 2) + "/" + digits.substr(2, 2) + "/" + digits.substr(4, 4);
                }
                return value;
            },
            [](const std::string& value) {
                std::string digits;
                for (char c : value) {
                    if (std::isdigit(c)) digits += c;
                }
                return digits;
            },
            "00/00/0000",
            "MM/DD/YYYY");
    }
    
    static TextFormatter Custom(const std::string& name,
                               std::function<std::string(const std::string&)> formatFunc,
                               std::function<std::string(const std::string&)> unformatFunc) {
        return TextFormatter(name, formatFunc, unformatFunc, "", "");
    }
};

// ===== TEXT INPUT STYLING =====
struct TextInputStyle {
    // Colors
    Color backgroundColor = Colors::White;
    Color borderColor = Color(200, 200, 200, 255);
    Color focusBorderColor = Color(0, 120, 215, 255);
    Color textColor = Colors::Black;
    Color placeholderColor = Color(150, 150, 150, 255);
    Color selectionColor = Color(0, 120, 215, 100);
    Color caretColor = Colors::Black;

    // Disabled (SetDisabled(true)): the field recedes - a lighter face, a
    // lighter border and grey text - so a field that cannot be typed into
    // does not look like one that can. The framework's disabled colours.
    Color disabledBackgroundColor = Colors::ControlDisabled;
    Color disabledBorderColor = Colors::ControlDisabledBorder;
    Color disabledTextColor = Colors::TextDisabled;
    
    // Validation colors
    //Color validBorderColor = Color(76, 175, 80, 255);
    Color validBorderColor = Color(200, 200, 200, 255);
    Color invalidBorderColor = Color(244, 67, 54, 255);
    Color warningBorderColor = Color(255, 152, 0, 255);
    
    // Dimensions
    int borderWidth = 1;
    int borderRadius = static_cast<int>(ThemeRadius::Control);   // or a number of pixels
    int paddingLeft = 8;
    int paddingRight = 8;
    int paddingTop = 2;
    int paddingBottom = 2;
    
    // Typography (inherits from TextStyle in RenderInterface)
    FontStyle fontStyle;
    TextAlignment textAlignment = TextAlignment::Left;
    
    // Caret
    int caretWidth = 1;
    int caretBlinkRate = 1;  // Blinks per second
    
    // Effects
    bool showShadow = false;
    Color shadowColor = Color(0, 0, 0, 50);
    Point2Di shadowOffset = Point2Di(1, 1);
    int shadowBlur = 2;
    
    // Animations
    bool enableFocusAnimation = false;
    float animationDuration = 0.2f;
    
    // Predefined styles
    static TextInputStyle Default();
    // The theme's roles: the well behind the text, ink, faint ink for the
    // placeholder, the control border, the focus ring, the accent behind a
    // selection, the panel and hairline when disabled, danger when invalid
    // over a base's own shape (radius, padding, font), or Default()
    static TextInputStyle FromTheme(const UltraCanvasTheme& theme, const TextInputStyle& base);
    static TextInputStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, Default()); }
    static TextInputStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    static TextInputStyle Material();
    static TextInputStyle Flat();
    static TextInputStyle Outlined();
    static TextInputStyle Underlined();
};

// ===== UNDO/REDO SYSTEM =====
struct TextInputState {
    std::string text;
    size_t caretPosition;
    size_t selectionStart;
    size_t selectionEnd;
    std::chrono::steady_clock::time_point timestamp;
    // The edit that followed this state was the spell checker's: the word it
    // replaced, for undoing it to say that the word was meant. Else empty.
    std::string autoCorrected;
    
    TextInputState(const std::string& inputText, size_t caret, size_t selStart, size_t selEnd)
        : text(inputText), caretPosition(caret), selectionStart(selStart), selectionEnd(selEnd), timestamp(std::chrono::steady_clock::now()) {}
};

// A wavy mark under part of the field's text: a misspelled word. Byte offsets
// into GetText().
struct TextInputMark {
    size_t startByte = 0;
    size_t byteLength = 0;
    Color color = Color(220, 38, 38, 255);
};

// ===== MAIN TEXT INPUT COMPONENT =====
class UltraCanvasTextInput : public UltraCanvasUIElement {
private:
    // ===== CORE PROPERTIES =====
    std::string text;
    std::string placeholderText;
    std::string leadingIconPath;             // SetLeadingIcon
    std::shared_ptr<UCImage> leadingIcon;
    int leadingIconSize = 14;
    // The text's left edge: the padding, and the leading icon with its gap.
    int TextLeft() const;
    bool placeholderFromFormatter = false;   // placeholderText is the formatter's, not the caller's
    bool formatterFromInputType = false;     // SetInputType chose the formatter, so a new type replaces it
    TextInputType inputType;
    bool readOnly;
    bool passwordMode;
    int maxLength;
    
    // ===== VALIDATION =====
    // Each rule remembers whether SetInputType added it: those are replaced
    // when the type changes, the caller's own (AddValidationRule) stay.
    struct RuleEntry {
        ValidationRule rule;
        bool addedByInputType = false;
    };
    std::vector<RuleEntry> validationRules;
    ValidationResult lastValidationResult;
    bool showValidationState;
    bool validateOnChange;
    bool validateOnBlur;

    mutable std::unordered_map<std::string, float> textWidthCache;
    mutable std::string lastMeasuredFont;
    mutable float lastMeasuredSize;

    // ===== FORMATTING =====
    TextFormatter formatter;
    std::string displayText;  // Formatted version of text
    
    // ===== STYLING =====
    TextInputStyle style;
    
    // ===== CURSOR AND SELECTION =====
    size_t caretPosition;
    size_t selectionStart;
    size_t selectionEnd;
    bool hasSelection;
    
    // ===== SCROLLING (for long text) =====
    int scrollOffset;
    int maxScrollOffset;

    // The painted text's layout and the placeholder's, kept from draw to
    // draw and rebuilt when the text, the font, the alignment or the room
    // changes (UltraCanvasTextLayoutCache); the caret moves and the field
    // scrolls without reshaping the text.
    UltraCanvasTextLayoutCache textLayout_;
    UltraCanvasTextLayoutCache placeholderLayout_;
    
    // ===== UNDO/REDO =====
    std::vector<TextInputState> undoStack;
    std::vector<TextInputState> redoStack;
    int maxUndoStates;
    
    // ===== INTERACTION STATE =====
    bool isDragging;
    Point2Di dragStartPosition;   // kept for compatibility / debugging
    size_t dragAnchorPosition = 0; // character index the drag-selection is anchored to
    // A finger's press that has not moved past the slop yet: its tremor
    // selects nothing. Measured in the window, as the field itself can move
    // under the finger (the keyboard its press raised).
    bool fingerPress = false;
    Point2Di fingerPressAt;
    // ... and landed on the selection, which stays until the finger lifts
    // there (a tap) or drags: resting opens the menu that copies it.
    bool fingerOnSelection = false;

    // ===== EDIT MENU =====
    bool editContextMenu = true;
    std::shared_ptr<UltraCanvasMenu> editMenu;   // outlives the press that opened it

    // ===== SPELL CHECK =====
    bool spellCheckEnabled = false;
    bool autoCorrectEnabled = true;
    struct Spelling;                             // what is known about the text; none while it is not checked
    std::shared_ptr<Spelling> spelling;
    
    // ===== PLACEHOLDER =====
    bool showPlaceholderAlways = false;  // Show placeholder even when focused (if text is empty)

    // ===== COMPLETION HINT AND MARKS =====
    float scrolledForWidth = -1.0f;      // the width scrollOffset was worked out for
    std::string completionHint;          // SetCompletionHint
    std::vector<TextInputMark> textMarks; // SetTextMarks

    // ===== CLEAR BUTTON =====
    bool showClearButton = false;
    bool isClearButtonHovered = false;
    int clearButtonSize = 14;
    Color clearButtonColor = Color(150, 150, 150);
    Color clearButtonHoverColor = Color(200, 50, 50);
    std::string clearButtonText;   // empty: the cross; else a small button with this word
    // The clear button is on because the type is Search, not because the
    // caller asked: leaving Search takes it away again.
    bool clearButtonFromInputType = false;
    static constexpr int kClearButtonLabelPadding = 7;   // each side of the word

    // ===== PASSWORD REVEAL ("EYE") BUTTON =====
    // Only ever shown for password fields; clicking it flips the mask off so the
    // user can check what they typed. The reveal state is separate from the
    // button so an external control ("Show password" checkbox) can drive it too.
    // On by default: it is only painted in password mode, so plain fields are
    // unaffected.
    bool showPasswordToggle = true;
    bool passwordRevealed = false;
    bool isPasswordToggleHovered = false;
    int passwordToggleSize = 18;
    Color passwordToggleColor = Color(130, 130, 130);
    Color passwordToggleHoverColor = Color(0, 120, 215);

    // ===== INPUT METHOD COMPOSITION =====
    // The text an input method is composing (TextComposition events) and its
    // caret, a byte offset into it. Painted at the caret, never in `text`.
    std::string preeditText;
    size_t preeditCursor = 0;
    
public:
    // ===== CONSTRUCTORS =====
    UltraCanvasTextInput(const std::string& id, float x, float y, float w, float h);

    UltraCanvasTextInput(const std::string& id, float w, float h)
        : UltraCanvasTextInput(id, -1, -1, w, h) {}

    explicit UltraCanvasTextInput(const std::string& id)
        : UltraCanvasTextInput(id, -1, -1, -1, -1) {}

    virtual ~UltraCanvasTextInput();
    
    // ===== TEXT MANAGEMENT =====
    void SetText(const std::string& newText);
    
    const std::string& GetText() const { return text; }
    const std::string& GetDisplayText() const { return displayText; }

    // The text exactly as painted: masked with one '*' per character in password
    // mode, otherwise the formatted display text. ALL width/caret/hit-test/scroll
    // geometry must measure this (never GetDisplayText) so the computed positions
    // match what the user sees - and must convert its offsets with
    // ToRenderOffset()/FromRenderOffset(), which a mask shifts.
    std::string GetRenderText() const;
    
    void SetPlaceholder(const std::string& placeholder) {
        placeholderText = placeholder;
        placeholderFromFormatter = false;   // the caller's: no formatter replaces it
    }
    
    const std::string& GetPlaceholder() const { return placeholderText; }

    // An icon inside the field, before the text - a search field's
    // magnifier, as a Mac draws one: `size` px square, tinted in the
    // placeholder colour, the text starting after it. "" removes it.
    void SetLeadingIcon(const std::string& iconPath, int size = 14);
    const std::string& GetLeadingIcon() const { return leadingIconPath; }

    bool AcceptsFocus() const override { return true; }

    // ===== INPUT METHOD COMPOSITION =====
    // An input method's composition is shown in the field, underlined, at the
    // caret (TextComposition events), not in a window of its own. It is not
    // part of GetText(), fires no onTextChanged and leaves no undo step; the
    // committed text then arrives as typing. A password field leaves the
    // composing to the input method's own window: a mask would hide what is
    // being converted, and showing it in the field would show the secret.
    bool DrawsTextComposition() const override { return !readOnly && !passwordMode && !IsDisabled(); }
    // The text being composed ("" when nothing is).
    const std::string& GetCompositionText() const { return preeditText; }

    // ===== ACCESSIBILITY =====
    // A one-line text field to a screen reader, and in password mode a
    // password field - revealed or not, the content is a secret.
    AccessibleRole GetAccessibleRole() const override { return AccessibleRole::TextField; }
    bool IsAccessiblePassword() const override { return passwordMode; }
    // Named by SetAccessibleName(), else its placeholder; its value is the
    // text - never in password mode.
    std::string GetAccessibleName() const override;
    std::string GetAccessibleValueText() const override;
    bool SetAccessibleValueText(const std::string& newText) override;
    // The text, caret, selection and character boxes, in characters; null in
    // password mode, whose text is not to be read out.
    IAccessibleText* GetAccessibleTextInterface() override;

    // ===== INPUT TYPE AND BEHAVIOR =====
    void SetInputType(TextInputType type);
    
    TextInputType GetInputType() const { return inputType; }
    
    void SetReadOnly(bool readonly);
    
    bool IsReadOnly() const { return readOnly; }
    
    void SetMaxLength(int length);
    
    int GetMaxLength() const { return maxLength; }
    
    // ===== VALIDATION =====
    // A rule added here stays when SetInputType changes the type; only the
    // rules a type brought with it are replaced.
    void AddValidationRule(const ValidationRule& rule) {
        validationRules.push_back({ rule, false });
    }
    
    // Removes every rule, the caller's and the input type's.
    void ClearValidationRules() {
        validationRules.clear();
    }
    
    ValidationResult Validate();
    
    bool IsValid() const {
        return lastValidationResult.isValid;
    }
    
    const ValidationResult& GetLastValidationResult() const {
        return lastValidationResult;
    }
    
    void SetShowValidationState(bool show) {
        showValidationState = show;
    }

    // ===== PLACEHOLDER =====
    void SetShowPlaceholderAlways(bool show) { showPlaceholderAlways = show; RequestRedraw(); }
    bool IsShowPlaceholderAlways() const { return showPlaceholderAlways; }

    // ===== COMPLETION HINT =====
    // What the field proposes after the user's own text - the arguments and the
    // closing bracket a formula still lacks - painted right behind the text in
    // the placeholder colour. Never part of GetText(), and the caret never
    // enters it: typing goes on in front of it. Nothing in password mode.
    // Set it again as the text changes; "" removes it.
    void SetCompletionHint(const std::string& hint);
    const std::string& GetCompletionHint() const { return completionHint; }

    // ===== TEXT MARKS =====
    // Wavy marks under parts of the text, for whoever checks it: the spelling
    // of a cell being edited. The offsets are those of the text at the moment
    // of the call; the caller sets them again when the text changes. Not
    // painted in password mode.
    void SetTextMarks(std::vector<TextInputMark> marks);
    const std::vector<TextInputMark>& GetTextMarks() const { return textMarks; }

    // ===== SPELL CHECK =====
    // Off by default. On, misspelled words are marked as the user types, a
    // right-click on one offers what was meant above Cut, Copy and Paste, and
    // so does F7 (UltraCanvasSpellChecker::SetSuggestionShortcut) without the
    // mouse. It starts the checker when no one has yet; the dictionary and the
    // user's words are the program's, as for every other text element.
    //
    // Only a field of words is checked: Text, Search and Custom, not Password,
    // Email, URL, numbers and dates, nor one whose formatter writes the text
    // differently, nor one the user cannot change.
    void SetSpellCheckEnabled(bool enabled);
    bool IsSpellCheckEnabled() const { return spellCheckEnabled; }
    // Whether a misspelled word is corrected here once it has been typed. On by
    // default, and in force while the field is spell checked and the user has
    // correcting switched on: UltraCanvasSpellChecker::SetAutoCorrectEnabled,
    // one switch for the program. Undo takes a correction back.
    void SetAutoCorrectEnabled(bool enabled) { autoCorrectEnabled = enabled; }
    bool IsAutoCorrectEnabled() const { return autoCorrectEnabled; }
    // Checks the text again, for when onPrepareSpellCheck would answer differently.
    void RunSpellCheck();
    // The misspelled words, in text order; the offsets are into GetText().
    const std::vector<SpellError>& GetSpellErrors() const;
    // The one at a point of the field, or nullptr.
    const SpellError* GetSpellErrorAtPosition(int x, int y);
    // Replaces the error's text, as one undo step. False when it is no longer
    // there, or the replacement would be longer than the field allows.
    bool ApplySpellSuggestion(const SpellError& error, const std::string& replacement);
    // Opens the menu at the misspelled word nearest to the caret with its first
    // entry highlighted; called again, at the one before. False without one.
    bool OpenSpellSuggestions();

    // The byte offset in GetText() nearest to a point of the field (element-
    // local coordinates), as a click there would place the caret.
    size_t GetTextPositionAt(const Point2Di& point) { return GetTextPositionFromPoint(point); }
    // The other way round: the box of the character at a byte offset of
    // GetText(), as it is drawn, in element-local coordinates - no width behind
    // the last one. Outside the field when the text is scrolled away. Empty
    // while the field is on no window.
    Rect2Df GetTextPositionBounds(size_t bytePosition) const;

    // ===== CLEAR BUTTON =====
    // TextInputType::Search turns it on; a call here is the caller's own
    // choice, which a later change of type leaves alone.
    void SetShowClearButton(bool show) {
        showClearButton = show;
        clearButtonFromInputType = false;
        UpdateScrollOffset();
        RequestRedraw();
    }
    bool IsShowClearButton() const { return showClearButton; }
    // A word on the clear button ("Reset", "Clear") instead of the cross: it
    // becomes a small button inside the right end of the field, as wide as
    // the word. It behaves exactly as the cross does - shown while there is
    // text, and a click empties the field and calls onTextChanged and
    // onCleared. An empty text puts the cross back.
    void SetClearButtonText(const std::string& text);
    const std::string& GetClearButtonText() const { return clearButtonText; }

    // ===== PASSWORD REVEAL =====
    // In-field eye button, on by default. Ignored unless the input is in
    // password mode, so it is safe to switch on before SetInputType().
    void SetShowPasswordToggle(bool show) { showPasswordToggle = show; UpdateScrollOffset(); RequestRedraw(); }
    bool IsShowPasswordToggle() const { return showPasswordToggle; }

    // Reveal state, also settable from an external "Show password" control.
    void SetPasswordRevealed(bool revealed);
    bool IsPasswordRevealed() const { return passwordRevealed; }
    void TogglePasswordVisibility() { SetPasswordRevealed(!passwordRevealed); }

    void SetPasswordToggleColors(const Color& normal, const Color& hovered) {
        passwordToggleColor = normal;
        passwordToggleHoverColor = hovered;
        RequestRedraw();
    }
    
    // ===== FORMATTING =====
    // The formatter's placeholder ("(555) 123-4567", "$0.00", "MM/DD/YYYY")
    // is used only while the field has none; a placeholder already set stays.
    void SetFormatter(const TextFormatter& textFormatter);
    
    const TextFormatter& GetFormatter() const { return formatter; }
   
    // ===== SELECTION AND CARET =====
    void SetSelection(size_t start, size_t end);
    
    void SelectAll() {
        SetSelection(0, text.length());
    }
    
    void ClearSelection() {
        SetSelection(caretPosition, caretPosition);
    }
    
    bool HasSelection() const { return hasSelection; }

    std::string GetSelectedText() const;

    // ===== CLIPBOARD =====
    // Copy the current selection (non-destructive, works even when read-only).
    void Copy();
    // Copy then delete the current selection (no-op when read-only or empty).
    void Cut();
    // Insert clipboard contents at the caret (no-op when read-only); single-line
    // inputs flatten line breaks to spaces.
    void Paste();

    // Whether a right-click, or a finger resting on the field, opens the menu
    // with Cut, Copy, Paste and Select All (on by default; the platform's own
    // where it has one, UltraCanvasEditMenu.h). Off, a right-click is a click.
    void SetEditContextMenu(bool enabled) { editContextMenu = enabled; }
    bool GetEditContextMenu() const { return editContextMenu; }

    void SetCaretPosition(size_t position);
    
    size_t GetCaretPosition() const { return caretPosition; }
    
    // ===== UNDO/REDO =====
    void Undo();
    
    void Redo();
    
    bool CanUndo() const { return !undoStack.empty(); }
    bool CanRedo() const { return !redoStack.empty(); }
    
    // ===== STYLING =====
    void SetStyle(const TextInputStyle& inputStyle);
    const TextInputStyle& GetStyle() const { return style; }
    void SetFontSize(float size);
    
    // ===== RENDERING (REQUIRED OVERRIDE) =====
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    
    // ===== LAYOUT (CSS Measure/Arrange) =====
    // TextInput is externally sized (explicit size or parent stretch); it has no
    // intrinsic size, so the base block measure is sufficient. We only hook
    // Arrange to re-clamp the horizontal scroll offset when our width changes.
    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

    // ===== EVENT HANDLING (REQUIRED OVERRIDE) =====
    bool OnEvent(const UCEvent& event) override;
    void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(TextInputStyle::FromTheme(theme, GetStyle())); }
    
    // ===== EVENT CALLBACKS =====
    std::function<void(const std::string&)> onTextChanged;
    std::function<void(size_t, size_t)> onSelectionChanged;
    std::function<void(const ValidationResult&)> onValidationChanged;
    std::function<bool(const std::string&)> onEnterPressed;
    std::function<bool()> onEscapePressed;
    std::function<void()> onFocusGained;
    std::function<void()> onFocusLost;
    std::function<void()> onCleared;
    // A right press in the field, before the field acts on it: true when the
    // caller took it (opened a menu at event.pointerWindow), and then neither
    // the caret nor the selection moves. Unset, it is a press like any other.
    std::function<bool(const UCEvent&)> onRightClick;
    // Before each spell check, with a copy of the default options and the text:
    // what to leave out of it (SpellCheckOptions::shouldSkipRange).
    std::function<void(SpellCheckOptions&, const std::string&)> onPrepareSpellCheck;
    // Fired whenever the password mask is toggled (by the eye button or code).
    std::function<void(bool)> onPasswordVisibilityChanged;

protected:
    virtual void TextChanged();

private:
    // ===== PRIVATE HELPER METHODS =====
    
    void SaveState();
    
    // Keeps the caret in view. Every caret move and selection change ends
    // here, so it also tells assistive technology (AnnounceAccessibility).
    void UpdateScrollOffset();
    // Tells assistive technology what changed since it last heard: the text
    // first, then the selection or the caret - the order a screen reader
    // expects after a keystroke. Nothing in password mode.
    void AnnounceAccessibility();
    class AccessibleText;
    std::shared_ptr<AccessibleText> accessibleText;
    std::string announcedText;
    size_t announcedCaret = 0;
    size_t announcedSelectionStart = 0;
    size_t announcedSelectionEnd = 0;
    bool announcedSelection = false;
    // A new font: the scroll is clamped again, the layout invalidated, a redraw.
    void FontChanged();

    float GetCaretXPosition();
    float GetCaretYPosition();
    // The single text line's box inside `area`: its top puts the font's
    // capitals on the area's centre line (the line a button or checkbox
    // beside the field centres on), its height is the font's line height.
    // Text, selection highlight and caret all take their vertical position
    // from here, so they move together.
    Rect2Dd GetTextLineBox(const Rect2Dd& area, IRenderContext* ctx) const;

    Rect2Di GetTextArea() const;
    
    Color GetBackgroundColor() const {
        return IsDisabled() ? style.disabledBackgroundColor : style.backgroundColor;
    }
    
    Color GetTextColor() const {
        return IsDisabled() ? style.disabledTextColor : style.textColor;
    }
    
    void RenderText(const Rect2Dd& area, const Color& color, IRenderContext* ctx);
    
    void RenderPlaceholder(const Rect2Dd& area, IRenderContext* ctx);
    void RenderCompletionHint(const Rect2Dd& area, IRenderContext* ctx);
    void RenderTextMarks(const Rect2Dd& area, IRenderContext* ctx);
    
    void RenderSelection(const Rect2Dd& area, IRenderContext* ctx);
    
    // Computes the caret rect and reports it to the application-wide
    // UltraCanvasCaret, which paints and blinks it as a compositor overlay
    // (the widget itself no longer draws the caret).
    void UpdateCaret(const Rect2Dd& area, IRenderContext* ctx);

    void RenderValidationFeedback(const Rect2Di& bounds, IRenderContext* ctx) const;

    void DrawShadow(const Rect2Di& bounds, IRenderContext* ctx);

    bool IsClearButtonVisible() const;
    Rect2Di GetClearButtonBounds() const;
    // The word's font (a little smaller than the field's) and the button's
    // width: the cross's square, or the word plus its padding.
    FontStyle GetClearButtonFont() const;
    int GetClearButtonWidth() const;
    void RenderClearButton(IRenderContext* ctx);

    bool IsPasswordToggleVisible() const;
    Rect2Di GetPasswordToggleBounds() const;
    void RenderPasswordToggle(IRenderContext* ctx);

    size_t GetTextPositionFromPoint(const Point2Di& point);

    // Is the text painted as a row of stars right now?
    bool IsMasked() const;

    // Byte offsets into the field's text and byte offsets into the string that
    // is actually painted (GetRenderText()) are not the same thing once a mask
    // replaces each character - of any byte length - with a single '*'. Every
    // measurement crosses between the two through these, and both snap to a
    // character boundary, so no prefix handed to the renderer ends inside a
    // multi-byte character.
    size_t ToRenderOffset(size_t textOffset) const;
    size_t FromRenderOffset(size_t renderOffset) const;
    
    bool HandleMouseDown(const UCEvent& event);
    bool HandleEditMenuPress(const UCEvent& event);
    bool HandleMouseMove(const UCEvent& event);
    bool HandleMouseUp(const UCEvent& event);
    bool HandleKeyDown(const UCEvent& event);
    bool HandleFocusGained(const UCEvent& event);
    bool HandleFocusLost(const UCEvent& event);
    bool HandleComposition(const UCEvent& event);
    // Drops a composition without committing it (focus lost, read-only).
    void ClearComposition();

    // GetRenderText() with the composition spliced in at the caret - what the
    // line shows - and the caret's byte offset in it (inside the composition
    // while composing). Caret x and the scroll clamp measure these.
    std::string GetPaintedText() const;
    size_t GetPaintedCaretOffset() const;
    size_t GetCompositionRenderOffset() const { return ToRenderOffset(caretPosition); }

    // Inserted text is repaired to valid UTF-8 first (utf8_make_valid): a paste,
    // or a keyboard backend without an input method, can deliver bytes that are
    // not, and a field must never come to hold text it cannot draw.
    void InsertText(const std::string& insertText);

    void DeleteSelection();

    // Selection bounds normalized so first <= second, regardless of selection
    // direction (the anchor may sit before or after the caret, e.g. after
    // Shift+Left / Shift+Home). Consumers must use this instead of raw
    // selectionStart/selectionEnd to avoid size_t underflow on backward spans.
    std::pair<size_t, size_t> GetSelectionRange() const {
        return { std::min(selectionStart, selectionEnd),
                 std::max(selectionStart, selectionEnd) };
    }

    // Word-boundary navigation for Ctrl+Left/Ctrl+Right. Both take and return a
    // byte offset into `text` (caretPosition is a byte offset), operating on
    // UTF-8 codepoints internally so multi-byte glyphs are never split. A "word"
    // char is alphanumeric or '_' (mirrors UltraCanvasTextArea); the caret lands
    // at the start of the previous / next word.
    size_t FindPrevWordBoundary(size_t bytePos) const;
    size_t FindNextWordBoundary(size_t bytePos) const;

    void UpdateDisplayText();
    void CharacterErased();   // after Backspace/Delete took one character
    
    // ----- Spell check (UltraCanvasTextInput_SpellCheck.cpp) -----
    bool HoldsWords() const;
    bool IsSpellChecked() const { return spellCheckEnabled && !readOnly && !IsDisabled() && HoldsWords(); }
    // Before each paint: has the text checked when it is another than last
    // time, and takes over what the checker found.
    void RefreshSpelling();
    void DropSpelling();
    void MoveSpellErrors();     // onto the text as it is now
    void CorrectCompletedWord();   // after a character was typed
    void ApplyAutoCorrection(const SpellAutoCorrection& correction);
    bool ReplaceSpelledText(size_t startByte, size_t byteLength, const std::string& replacement,
                            const std::string& autoCorrected);
    bool ShowSpellingMenu(const SpellError& error, const UCEvent& event);

    // Placeholder clipboard functions - would need platform-specific implementation
    void CopyToClipboard(const std::string& text);
    
    std::string GetFromClipboard();
};

// ===== STYLE IMPLEMENTATIONS =====
inline TextInputStyle TextInputStyle::Default() {
    return TextInputStyle{};
}

inline TextInputStyle TextInputStyle::Material() {
    TextInputStyle style;
    style.focusBorderColor = Color(25, 118, 210);
    style.paddingLeft = 12;
    style.paddingRight = 12;
    style.enableFocusAnimation = true;
    return style;
}

inline TextInputStyle TextInputStyle::Flat() {
    TextInputStyle style;
    style.borderWidth = 0;
    style.backgroundColor = Color(248, 248, 248);
    style.borderRadius = 8;
    return style;
}

inline TextInputStyle TextInputStyle::Outlined() {
    TextInputStyle style;
    style.backgroundColor = Colors::Transparent;
    style.disabledBackgroundColor = Colors::Transparent;   // no face to grey
    style.borderWidth = 2;
    return style;
}

inline TextInputStyle TextInputStyle::Underlined() {
    TextInputStyle style;
    style.backgroundColor = Colors::Transparent;
    style.disabledBackgroundColor = Colors::Transparent;
    style.borderWidth = 0;
    style.borderRadius = 0;
    // Would need special underline rendering
    return style;
}

// ===== FACTORY FUNCTIONS =====
// All take the identifier first and float geometry, as the constructor does.
inline std::shared_ptr<UltraCanvasTextInput> CreateTextInput(
    const std::string& identifier, float x, float y, float w, float h) {
    return std::make_shared<UltraCanvasTextInput>(identifier, x, y, w, h);
}

inline std::shared_ptr<UltraCanvasTextInput> CreatePasswordInput(
    const std::string& identifier, float x, float y, float w, float h) {
    auto input = CreateTextInput(identifier, x, y, w, h);
    input->SetInputType(TextInputType::Password);
    return input;
}

// Password input that carries the in-field eye button for showing the typed text.
// Every password input does now; kept so existing callers still read clearly.
inline std::shared_ptr<UltraCanvasTextInput> CreateRevealablePasswordInput(
    const std::string& identifier, float x, float y, float w, float h) {
    auto input = CreatePasswordInput(identifier, x, y, w, h);
    input->SetShowPasswordToggle(true);
    return input;
}

inline std::shared_ptr<UltraCanvasTextInput> CreateEmailInput(
    const std::string& identifier, float x, float y, float w, float h) {
    auto input = CreateTextInput(identifier, x, y, w, h);
    input->SetInputType(TextInputType::Email);
    return input;
}

inline std::shared_ptr<UltraCanvasTextInput> CreatePhoneInput(
    const std::string& identifier, float x, float y, float w, float h) {
    auto input = CreateTextInput(identifier, x, y, w, h);
    input->SetInputType(TextInputType::Phone);
    return input;
}

inline std::shared_ptr<UltraCanvasTextInput> CreateNumberInput(
    const std::string& identifier, float x, float y, float w, float h) {
    auto input = CreateTextInput(identifier, x, y, w, h);
    input->SetInputType(TextInputType::Number);
    return input;
}

// ===== BUILDER PATTERN =====
class TextInputBuilder {
private:
    std::string identifier = "TextInput";
    // Float like the element: a long here cut 150.5 down to 150.
    float x = 0, y = 0, w = 200, h = 32;
    TextInputType type = TextInputType::Text;
    std::optional<std::string> placeholder;   // unset: the type's formatter may give one
    std::string initialText;
    TextInputStyle style = TextInputStyle::Default();
    std::vector<ValidationRule> rules;
    std::optional<TextFormatter> formatter;   // unset: the one the type chose stays
    bool readOnly = false;
    int maxLength = -1;
    bool showPasswordToggle = true;
    bool spellCheck = false;
    bool autoCorrect = true;
    
public:
    TextInputBuilder& SetIdentifier(const std::string& inputId) { identifier = inputId; return *this; }
    TextInputBuilder& SetPosition(float px, float py) { x = px; y = py; return *this; }
    TextInputBuilder& SetSize(float width, float height) { w = width; h = height; return *this; }
    TextInputBuilder& SetType(TextInputType inputType) { type = inputType; return *this; }
    TextInputBuilder& SetPlaceholder(const std::string& text) { placeholder = text; return *this; }
    TextInputBuilder& SetText(const std::string& text) { initialText = text; return *this; }
    TextInputBuilder& SetStyle(const TextInputStyle& inputStyle) { style = inputStyle; return *this; }
    TextInputBuilder& SetFormatter(const TextFormatter& textFormatter) { formatter = textFormatter; return *this; }
    TextInputBuilder& SetReadOnly(bool readonly) { readOnly = readonly; return *this; }
    TextInputBuilder& SetMaxLength(int length) { maxLength = length; return *this; }
    TextInputBuilder& ShowPasswordToggle(bool show = true) { showPasswordToggle = show; return *this; }
    // SetSpellCheckEnabled and SetAutoCorrectEnabled of the field.
    TextInputBuilder& SpellCheck(bool enabled = true) { spellCheck = enabled; return *this; }
    TextInputBuilder& AutoCorrect(bool enabled = true) { autoCorrect = enabled; return *this; }
    TextInputBuilder& AddValidationRule(const ValidationRule& rule) { rules.push_back(rule); return *this; }
    TextInputBuilder& Required(const std::string& message = "") { 
        rules.push_back(ValidationRule::Required(message)); return *this; 
    }
    TextInputBuilder& MinLength(int length, const std::string& message = "") { 
        rules.push_back(ValidationRule::MinLength(length, message)); return *this; 
    }
    TextInputBuilder& MaxLength(int length, const std::string& message = "") { 
        rules.push_back(ValidationRule::MaxLength(length, message)); return *this; 
    }
    TextInputBuilder& Email(const std::string& message = "") { 
        rules.push_back(ValidationRule::Email(message)); return *this; 
    }
    TextInputBuilder& Phone(const std::string& message = "") { 
        rules.push_back(ValidationRule::Phone(message)); return *this; 
    }
    TextInputBuilder& Numeric(const std::string& message = "") { 
        rules.push_back(ValidationRule::Numeric(message)); return *this; 
    }
    
    std::shared_ptr<UltraCanvasTextInput> Build() {
        auto input = std::make_shared<UltraCanvasTextInput>(identifier, x, y, w, h);
        
        input->SetInputType(type);
        if (placeholder) input->SetPlaceholder(*placeholder);
        input->SetText(initialText);
        input->SetStyle(style);
        // Only a formatter the builder was given: SetFormatter(NoFormat) here
        // took the Phone, Currency or Date formatting away from a typed field.
        if (formatter) input->SetFormatter(*formatter);
        input->SetReadOnly(readOnly);
        input->SetMaxLength(maxLength);
        input->SetShowPasswordToggle(showPasswordToggle);
        input->SetAutoCorrectEnabled(autoCorrect);
        input->SetSpellCheckEnabled(spellCheck);
        
        for (const auto& rule : rules) {
            input->AddValidationRule(rule);
        }
        
        return input;
    }
};

} // namespace UltraCanvas

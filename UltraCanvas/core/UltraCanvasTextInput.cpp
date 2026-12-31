// UltraCanvasTextInput.cpp
// Advanced text input component with validation, formatting, and feedback systems
// Version: 1.18.0 - the field's corners are drawn, the theme's (TextInputStyle::borderRadius was never
//                  read), and the focus is the one focus line (UltraCanvasControlFrame.h)
// Version: 1.17.1 - a key with Super, Ctrl or Alt held types nothing (Super+Space typed a space)
// Version: 1.17.0 - spell checking (UltraCanvasTextInput_SpellCheck.cpp): its marks, the
//                  completed word, the menu and its key, an undone correction
// Version: 1.16.0 - GetTextPositionBounds
// Version: 1.15.0 - SetCompletionHint, SetTextMarks, onRightClick
// Version: 1.14.0 - a right press opens the edit menu (HandleEditMenuPress) and no longer acts as a
//                  click; a finger's press on the selection keeps it, its tremor selects nothing
// Version: 1.13.0 - IAccessibleText (AccessibleText): the text, caret, selection and character
//                  boxes in characters; AnnounceAccessibility from UpdateScrollOffset tells the
//                  bridges of a text change, then of the caret or selection moving
// Version: 1.12.0 - the text and the placeholder are shaped once and kept
// Version: 1.11.1 - OnEvent's switch says the events it ignores (default; -Wswitch)
// Version: 1.11.0 - SetClearButtonText: a clear button with a word on it;
//                  SetInputType(Search) shows the clear button
// Version: 1.10.0 - TextInputStyle::FromTheme
// Version: 1.9.0
// Last Modified: 2026-12-31
// V1.9.0: An input method's composition is drawn in the line at the caret,
//   underlined, with the caret inside it; the scroll keeps that caret in view.
//   Composing over a selection replaces the selection; committed text, an
//   empty composition or losing the focus ends it. The composition never
//   enters the text, the change callbacks or the undo stack.
// V1.8.1: The caret and the selection cover the glyphs' last row. The line
//   box was GetTextLineHeight("H") tall - whole pixels, the fraction cut off -
//   so it ended up to a pixel above the descenders and the bottoms of
//   parentheses; it is the font's line height in fractional pixels now
//   (GetLineBoxHeight), and the caret covers every pixel row the box touches.
// V1.8.0: A double-click selects the word under the pointer (all of a password
//   field) and is taken, as a release over the field is: neither climbs to the
//   elements around the input.
// V1.7.0: The field describes itself to screen readers: its placeholder names
//   it, its text is its value (never in password mode) and can be replaced.
// V1.6.0: One key press is one undo step: typed characters, Space, typing over
//   a selection, Backspace/Delete on a selection and a paste each saved two or
//   three states, and a key press the length limit refused saved one with no
//   change. Losing the focus validates (validateOnBlur was never read), so a
//   required field tabbed through shows its error. SetInputType replaces the
//   rules the previous type added instead of stacking them; SetFormatter fills
//   an empty placeholder and keeps one the caller set (it did the reverse).
//   A new input type also drops the formatter (and its placeholder) the old
//   one chose. Backspace/Delete of one character validate like every other
//   edit and report the change once; on a selection they reported it twice,
//   and at the start or end of the field they reported a change that was
//   not one. Email, Phone, Numeric, Range and Pattern accept an empty field.
// V1.5.1: SetFontSize / SetStyle re-clamp the scroll, invalidate the layout
//   and redraw (FontChanged), as the Label and Button font setters do.
// V1.5.0: Every byte offset the field keeps is now a character boundary. Caret
//   movement, Backspace and Delete step a whole character, hit testing snaps to
//   one, the password mask draws one '*' per character, the length limit counts
//   characters, and text arriving from outside is repaired to valid UTF-8 -
//   typing "Fröhling" used to leave half an "ö" in the buffer, which the text
//   renderer rejects as invalid UTF-8.
// V1.4.0: Password fields gained an optional in-field reveal ("eye") button that
//   flips the mask off, plus SetPasswordRevealed() so an external
//   "Show password" control can drive the same state.
// V1.3.3: Typed UTF-8 input is inserted instead of dropped — the printable
//   filter on event.text kept only ASCII 32..126, so any multi-byte character
//   (umlauts, accents, CJK, ...) typed into a text field vanished.
// Author: UltraCanvas Framework

#include "UltraCanvasTextInput.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasCaret.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasControlFrame.h"
#include "UltraCanvasEditMenu.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasSpellChecker.h"
#include <string>
#include <vector>
#include <functional>
#include <cmath>
#include <regex>
#include <memory>
#include <chrono>

namespace UltraCanvas {

    UltraCanvasTextInput::UltraCanvasTextInput(const std::string &id, float x, float y, float w, float h)
            : UltraCanvasUIElement(id, x, y, w, h)
            , text("")
            , placeholderText("")
            , inputType(TextInputType::Text)
            , readOnly(false)
            , passwordMode(false)
            , maxLength(-1)
            // NoValidation until rules exist and run - a fresh input must not
            // start out showing the "valid" checkmark.
            , lastValidationResult(ValidationResult())
            , showValidationState(true)
            , validateOnChange(true)
            , validateOnBlur(true)
            , formatter(TextFormatter::NoFormat())
            , displayText("")
            , style(TextInputStyle::Default())
            , caretPosition(0)
            , selectionStart(0)
            , selectionEnd(0)
            , hasSelection(false)
            , scrollOffset(0.0f)
            , maxScrollOffset(0.0f)
            , lastMeasuredSize(0.0f)
            , maxUndoStates(50)
            , isDragging(false)  {
        textWidthCache.clear();
        lastMeasuredFont.clear();
        SetMouseCursor(UCMouseCursor::Text);
        ApplyThemeIfFollowing();
    }

    UltraCanvasTextInput::~UltraCanvasTextInput() {
        DropSpelling();
        UltraCanvasCaret::GetInstance().Hide(this);
    }

    void UltraCanvasTextInput::TextChanged() {
        if (onTextChanged) onTextChanged(text);
        NotifyAccessibility(AccessibilityEventType::ValueChanged);
        AnnounceAccessibility();
    }

    std::string UltraCanvasTextInput::GetAccessibleName() const {
        // The placeholder says what belongs in the field when nothing else does.
        return GetAccessibleNameOverride().empty() ? placeholderText : GetAccessibleNameOverride();
    }

    std::string UltraCanvasTextInput::GetAccessibleValueText() const {
        return passwordMode ? std::string() : text;
    }

    bool UltraCanvasTextInput::SetAccessibleValueText(const std::string& newText) {
        if (readOnly || IsDisabled()) return false;
        SetText(newText);
        TextChanged();   // as typing would: the owner hears of it
        return true;
    }

    // ===== ACCESSIBLE TEXT =====
    // The field's text as a screen reader moves through it. IAccessibleText
    // counts characters (code points); the field keeps byte offsets.
    class UltraCanvasTextInput::AccessibleText : public IAccessibleText {
    public:
        explicit AccessibleText(UltraCanvasTextInput& owner) : input(owner) {}

        std::string GetAccessibleText() const override { return input.text; }
        int GetCharacterCount() const override { return UltraCanvasAccessibility::CharacterCount(input.text); }
        int GetCaretOffset() const override { return CharacterAt(input.caretPosition); }
        bool SetCaretOffset(int offset) override {
            input.SetCaretPosition(ByteAt(offset));
            return true;
        }
        bool GetSelection(int& start, int& end) const override {
            if (!input.hasSelection) {
                start = end = GetCaretOffset();
                return false;
            }
            const auto [from, to] = input.GetSelectionRange();
            start = CharacterAt(from);
            end = CharacterAt(to);
            return true;
        }
        bool SetSelection(int start, int end) override {
            input.SetSelection(ByteAt(start), ByteAt(end));
            input.RequestRedraw();
            return true;
        }
        bool IsReadOnly() const override { return input.readOnly || input.IsDisabled(); }

        Rect2Df GetCharacterBounds(int offset) const override {
            if (!input.GetRenderContext() || offset < 0 || offset > GetCharacterCount()) return Rect2Df(0, 0, 0, 0);
            Rect2Df bounds = input.GetTextPositionBounds(ByteAt(offset));
            const Point2Df origin = input.GetPositionInWindow();
            bounds.x += origin.x;
            bounds.y += origin.y;
            return bounds;
        }
        int GetOffsetAtPoint(const Point2Df& windowPoint) const override {
            const Point2Df origin = input.GetPositionInWindow();
            const Point2Df local(windowPoint.x - origin.x, windowPoint.y - origin.y);
            if (!input.GetRenderContext() || !input.GetLocalBounds().Contains(local)) return -1;
            return CharacterAt(input.GetTextPositionFromPoint(
                    Point2Di(static_cast<int>(local.x), static_cast<int>(local.y))));
        }
        AccessibleTextAttributes GetAttributesAt(int offset, int& runStart, int& runEnd) const override {
            // One font and colour for the whole line; a misspelled word is a run of its own.
            AccessibleTextAttributes attributes;
            runStart = 0;
            runEnd = GetCharacterCount();
            input.MoveSpellErrors();
            for (const SpellError& error : input.GetSpellErrors()) {
                const int from = CharacterAt(error.startByte), to = CharacterAt(error.startByte + error.byteLength);
                if (to <= offset) {
                    runStart = std::max(runStart, to);
                } else if (from > offset) {
                    runEnd = std::min(runEnd, from);
                } else {
                    attributes.misspelled = true;
                    runStart = from;
                    runEnd = to;
                    break;
                }
            }
            return attributes;
        }

    private:
        int CharacterAt(size_t byte) const { return UltraCanvasAccessibility::CharacterOffsetOfByte(input.text, byte); }
        size_t ByteAt(int character) const { return UltraCanvasAccessibility::ByteOffsetOfCharacter(input.text, character); }

        UltraCanvasTextInput& input;
    };

    Rect2Df UltraCanvasTextInput::GetTextPositionBounds(size_t bytePosition) const {
        IRenderContext* ctx = GetRenderContext();
        if (!ctx) return Rect2Df(0, 0, 0, 0);
        // Measured on the text as drawn, where the caret is drawn: the offset
        // past the last character is the caret's box at the end.
        const std::string shown = GetRenderText();
        ctx->SetFontStyle(style.fontStyle);
        auto widthTo = [&](size_t byte) {
            const size_t rendered = ToRenderOffset(byte);
            return rendered == 0 ? 0.0f : static_cast<float>(ctx->GetTextLineWidth(shown.substr(0, rendered)));
        };
        const size_t from = utf8_align_boundary(text, std::min(bytePosition, text.size()));
        const float left = widthTo(from);
        const float right = from < text.size() ? widthTo(utf8_next_boundary(text, from)) : left;
        const Rect2Dd area = GetTextArea();
        const Rect2Dd line = GetTextLineBox(area, ctx);
        return Rect2Df(static_cast<float>(area.x) + left - static_cast<float>(scrollOffset), static_cast<float>(line.y),
                       right - left, static_cast<float>(line.height));
    }

    IAccessibleText* UltraCanvasTextInput::GetAccessibleTextInterface() {
        if (passwordMode) return nullptr;
        if (!accessibleText) accessibleText = std::make_shared<AccessibleText>(*this);
        return accessibleText.get();
    }

    void UltraCanvasTextInput::AnnounceAccessibility() {
        // A password field's text is not handed out, so neither is news of it,
        // and no copy of the secret is kept for comparing.
        if (passwordMode) {
            announcedText.clear();
            return;
        }
        if (!UltraCanvasAccessibility::HasListeners()) return;
        // The bridges work out what was inserted or deleted themselves.
        if (text != announcedText) {
            announcedText = text;
            NotifyAccessibility(AccessibilityEventType::TextChanged);
        }
        const auto [from, to] = GetSelectionRange();
        const bool selectionMoved = hasSelection != announcedSelection ||
                                    (hasSelection && (from != announcedSelectionStart || to != announcedSelectionEnd));
        const bool caretMoved = caretPosition != announcedCaret;
        announcedSelection = hasSelection;
        announcedSelectionStart = from;
        announcedSelectionEnd = to;
        announcedCaret = caretPosition;
        // The bridges report a selection change with the caret's place in it.
        if (selectionMoved) NotifyAccessibility(AccessibilityEventType::SelectionChanged);
        else if (caretMoved) NotifyAccessibility(AccessibilityEventType::CaretMoved);
    }

    std::string UltraCanvasTextInput::GetRenderText() const {
        // One '*' per character, not per byte: a passphrase with an umlaut in
        // it used to show more stars than the user had typed, and lose one
        // star per keystroke of Backspace out of step with the text.
        if (passwordMode && !passwordRevealed)
            return std::string(static_cast<size_t>(utf8_length(displayText)), '*');
        return displayText;
    }

    std::string UltraCanvasTextInput::GetPaintedText() const {
        std::string painted = GetRenderText();
        if (!preeditText.empty()) {
            painted.insert(std::min(GetCompositionRenderOffset(), painted.length()), preeditText);
        }
        return painted;
    }

    size_t UltraCanvasTextInput::GetPaintedCaretOffset() const {
        const size_t caret = ToRenderOffset(caretPosition);
        return preeditText.empty() ? caret : caret + preeditCursor;
    }

    bool UltraCanvasTextInput::IsMasked() const {
        return passwordMode && !passwordRevealed;
    }

    size_t UltraCanvasTextInput::ToRenderOffset(size_t textOffset) const {
        const size_t clamped = utf8_align_boundary(displayText,
                                                   std::min(textOffset, displayText.length()));
        // Masked: one star per character, so a byte offset into the text is a
        // character index into the painted stars.
        if (IsMasked()) return static_cast<size_t>(utf8_byte_to_cp(displayText, clamped));
        return clamped;
    }

    size_t UltraCanvasTextInput::FromRenderOffset(size_t renderOffset) const {
        if (IsMasked()) {
            const int stars = utf8_length(displayText);
            const int index = static_cast<int>(std::min(renderOffset, static_cast<size_t>(stars)));
            return utf8_cp_to_byte(displayText, index);
        }
        return utf8_align_boundary(displayText, std::min(renderOffset, displayText.length()));
    }

    void UltraCanvasTextInput::SetText(const std::string &newText) {
        if (readOnly) return;

        SaveState();  // For undo

        // Whatever the caller had (a file, a database column, a network
        // header) may not be UTF-8; one malformed byte would make the whole
        // field unrenderable, so repair it on the way in.
        text = utf8_make_valid(newText);
        displayText = formatter.formatFunction ? formatter.formatFunction(text) : text;

        // Clamp caret position, onto a character boundary
        caretPosition = utf8_align_boundary(text, std::min(caretPosition, text.length()));

        // Clear selection if it's now invalid
        if (selectionEnd > text.length()) {
            ClearSelection();
        }

        // Validate if needed
        if (validateOnChange) {
            Validate();
        }

        UpdateScrollOffset();
        NotifyAccessibility(AccessibilityEventType::ValueChanged);
    }

    void UltraCanvasTextInput::SetInputType(TextInputType type) {
        inputType = type;

        // Masking follows the type, so switching a field away from Password also
        // drops the mask (it used to stick once set).
        passwordMode = (type == TextInputType::Password);
        if (!passwordMode) passwordRevealed = false;
        if (passwordMode) ClearComposition();   // a password field does not compose in place
        if (!HoldsWords()) DropSpelling();

        // The rules the previous type brought go: switching Email -> Text must
        // not leave the email check behind, and setting a type twice must not
        // run its check twice. The caller's own rules stay where they are.
        validationRules.erase(
                std::remove_if(validationRules.begin(), validationRules.end(),
                               [](const RuleEntry& entry) { return entry.addedByInputType; }),
                validationRules.end());
        // So does a formatter it chose, with the placeholder that came with
        // it (Phone -> Text must not stay phone-formatted); a formatter the
        // caller set stays.
        if (formatterFromInputType) SetFormatter(TextFormatter::NoFormat());
        // And the clear button Search showed (Search -> Text has none); one
        // the caller turned on stays.
        if (clearButtonFromInputType) {
            showClearButton = false;
            clearButtonFromInputType = false;
        }
        auto setTypeFormatter = [this](const TextFormatter& typeFormatter) {
            SetFormatter(typeFormatter);
            formatterFromInputType = true;
        };
        auto addTypeRule = [this](const ValidationRule& rule) {
            validationRules.push_back({ rule, true });
        };

        // Configure based on type
        switch (type) {
            case TextInputType::Password:
                break;
            case TextInputType::Email:
                addTypeRule(ValidationRule::Email());
                break;
            case TextInputType::Phone:
                setTypeFormatter(TextFormatter::Phone());
                addTypeRule(ValidationRule::Phone());
                break;
            case TextInputType::Number:
            case TextInputType::Integer:
            case TextInputType::Decimal:
                addTypeRule(ValidationRule::Numeric());
                break;
            case TextInputType::Currency:
                setTypeFormatter(TextFormatter::Currency());
                addTypeRule(ValidationRule::Numeric());
                break;
            case TextInputType::Date:
                setTypeFormatter(TextFormatter::Date());
                break;
            case TextInputType::Search:
                // A search field is emptied often: it gets the clear button.
                if (!showClearButton) {
                    showClearButton = true;
                    clearButtonFromInputType = true;
                }
                break;
            default:
                break;
        }
        // The clear button, when it came or went, changes the text area.
        UpdateScrollOffset();
        RequestRedraw();
    }

    void UltraCanvasTextInput::SetReadOnly(bool readonly) {
        readOnly = readonly;
        if (readonly) {
            ClearSelection();
            ClearComposition();
        }
    }

    void UltraCanvasTextInput::SetMaxLength(int length) {
        maxLength = length;
        // Counted in characters, not bytes: "Fröhling" is eight characters in
        // nine bytes, and truncating to a byte count can cut one in half.
        if (maxLength > 0 && utf8_length(text) > maxLength) {
            SetText(text.substr(0, utf8_bytes_for_chars(text, maxLength)));
        }
    }

    ValidationResult UltraCanvasTextInput::Validate() {
        // No rules configured: there is nothing to judge, so the state stays
        // NoValidation and no feedback (green border / checkmark) is drawn.
        // Reporting Valid here put an "OK" checkmark on every plain input.
        if (validationRules.empty()) {
            lastValidationResult = ValidationResult();
            if (onValidationChanged) onValidationChanged(lastValidationResult);
            return lastValidationResult;
        }

        ValidationResult result = ValidationResult::Valid();

        // Check all rules in priority order; equal priorities keep the order
        // the rules were added in.
        std::stable_sort(validationRules.begin(), validationRules.end(),
                         [](const RuleEntry& a, const RuleEntry& b) {
                             return a.rule.priority > b.rule.priority;
                         });

        for (const auto& entry : validationRules) {
            const ValidationRule& rule = entry.rule;
            if (!rule.validator(text)) {
                result = ValidationResult::Invalid(rule.errorMessage, rule.name);
                break;
            }
        }

        lastValidationResult = result;

        if (onValidationChanged) onValidationChanged(result);

        return result;
    }

    void UltraCanvasTextInput::SetFormatter(const TextFormatter &textFormatter) {
        formatter = textFormatter;
        formatterFromInputType = false;
        // The formatter's placeholder is a default: it fills an empty one, and
        // replaces one an earlier formatter brought, but never a placeholder
        // the caller chose.
        if (placeholderText.empty() || placeholderFromFormatter) {
            placeholderText = formatter.placeholder;
            placeholderFromFormatter = !formatter.placeholder.empty();
        }

        // Reformat current text
        displayText = formatter.formatFunction ? formatter.formatFunction(text) : text;
    }

    void UltraCanvasTextInput::SetSelection(size_t start, size_t end) {
        // Both ends snap to a character start, so the selected span - which is
        // measured, copied and cut as a string - is always whole characters.
        selectionStart = utf8_align_boundary(text, std::min(start, text.length()));
        selectionEnd = utf8_align_boundary(text, std::min(end, text.length()));

        if (selectionStart > selectionEnd) {
            std::swap(selectionStart, selectionEnd);
        }

        hasSelection = (selectionStart != selectionEnd);
        caretPosition = selectionEnd;

        UpdateScrollOffset();

        if (onSelectionChanged) onSelectionChanged(selectionStart, selectionEnd);
    }

    std::string UltraCanvasTextInput::GetSelectedText() const {
        if (!hasSelection) return "";
        auto [begin, end] = GetSelectionRange();
        return text.substr(begin, end - begin);
    }

    size_t UltraCanvasTextInput::FindPrevWordBoundary(size_t bytePos) const {
        int cp = utf8_byte_to_cp(text, bytePos);
        // Skip any non-word chars immediately to the left (spaces, punctuation).
        while (cp > 0) {
            gunichar c = utf8_get_cp(text, cp - 1);
            if (g_unichar_isalnum(c) || c == '_') break;
            cp--;
        }
        // Then skip the word itself, landing at its start.
        while (cp > 0) {
            gunichar c = utf8_get_cp(text, cp - 1);
            if (!g_unichar_isalnum(c) && c != '_') break;
            cp--;
        }
        return utf8_cp_to_byte(text, cp);
    }

    size_t UltraCanvasTextInput::FindNextWordBoundary(size_t bytePos) const {
        int len = utf8_length(text);
        int cp = utf8_byte_to_cp(text, bytePos);
        // Skip any non-word chars immediately to the right (spaces, punctuation).
        while (cp < len) {
            gunichar c = utf8_get_cp(text, cp);
            if (g_unichar_isalnum(c) || c == '_') break;
            cp++;
        }
        // Then skip the word itself, landing at the start of the following gap/word.
        while (cp < len) {
            gunichar c = utf8_get_cp(text, cp);
            if (!g_unichar_isalnum(c) && c != '_') break;
            cp++;
        }
        return utf8_cp_to_byte(text, cp);
    }

    void UltraCanvasTextInput::SetCaretPosition(size_t position) {
        // A byte offset from a caller need not land on a character start.
        caretPosition = utf8_align_boundary(text, std::min(position, text.length()));
        ClearSelection();
        UpdateScrollOffset();
        // The render pass reports the new caret rect to UltraCanvasCaret
        RequestRedraw();
    }

    void UltraCanvasTextInput::Undo() {
        if (undoStack.empty()) return;

        // Save current state to redo stack
        redoStack.emplace_back(text, caretPosition, selectionStart, selectionEnd);

        // Restore previous state
        const auto& state = undoStack.back();
        // A correction taken back: the word was meant as it was typed.
        redoStack.back().autoCorrected = state.autoCorrected;
        if (!state.autoCorrected.empty()) UltraCanvasSpellChecker::Instance().RejectAutoCorrection(state.autoCorrected);
        text = state.text;
        caretPosition = state.caretPosition;
        selectionStart = state.selectionStart;
        selectionEnd = state.selectionEnd;
        hasSelection = (selectionStart != selectionEnd);

        undoStack.pop_back();

        // Reformat text
        displayText = formatter.formatFunction ? formatter.formatFunction(text) : text;

        UpdateScrollOffset();

        TextChanged();
    }

    void UltraCanvasTextInput::Redo() {
        if (redoStack.empty()) return;

        // Save current state to undo stack
        undoStack.emplace_back(text, caretPosition, selectionStart, selectionEnd);

        // Restore next state
        const auto& state = redoStack.back();
        undoStack.back().autoCorrected = state.autoCorrected;
        if (!state.autoCorrected.empty()) UltraCanvasSpellChecker::Instance().RejectAutoCorrection(state.autoCorrected, false);
        text = state.text;
        caretPosition = state.caretPosition;
        selectionStart = state.selectionStart;
        selectionEnd = state.selectionEnd;
        hasSelection = (selectionStart != selectionEnd);

        redoStack.pop_back();

        // Reformat text
        displayText = formatter.formatFunction ? formatter.formatFunction(text) : text;

        UpdateScrollOffset();

        TextChanged();
    }

    void UltraCanvasTextInput::SetLeadingIcon(const std::string& iconPath, int size) {
        leadingIconPath = iconPath;
        leadingIconSize = std::max(1, size);
        leadingIcon = iconPath.empty() ? nullptr : UCImage::Get(iconPath);
        InvalidateLayout();
        RequestRedraw();
    }

    int UltraCanvasTextInput::TextLeft() const {
        return style.paddingLeft + (leadingIcon ? leadingIconSize + 6 : 0);
    }

    void UltraCanvasTextInput::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        if (finalBounds.width != scrolledForWidth) UpdateScrollOffset();
        // Get colors based on state
        Color backgroundColor = GetBackgroundColor();
        Color textColor = GetTextColor();

        Rect2Di bounds = GetLocalBounds();

        // Draw background and frame. The frame shows the state: the lighter
        // disabled border, the focus line while the field has the keyboard,
        // else the normal border. A field without a border has none to show
        // the focus with: the element it sits in draws it. Validation draws
        // its own coloured border over this one (RenderValidationFeedback).
        ControlFrame frame;
        frame.face = backgroundColor;
        frame.border = IsDisabled() ? style.disabledBorderColor : style.borderColor;
        frame.borderWidth = static_cast<float>(style.borderWidth);
        frame.radius = static_cast<float>(style.borderRadius);
        frame.focused = IsFocused() && !IsDisabled() && style.borderWidth > 0;
        frame.focusColor = style.focusBorderColor;
        DrawControlFrame(ctx, bounds, frame);

        // Get text area (excluding padding)
        Rect2Dd textArea = GetTextArea();
        ctx->PushState();
        // Set clipping for text area ONLY
        ctx->ClipRect(textArea);

        // The selection band goes *under* the text: it is a translucent fill,
        // so painting it afterwards washed the selected characters out (the
        // Filer's rename editor opens with the base name selected, and that
        // name came up a pale gray instead of the field's text color).
        if (HasSelection() && IsFocused()) {
            RenderSelection(textArea, ctx);
        }

        // Draw text content (a composition alone is text to draw too)
        if (!text.empty() || !preeditText.empty()) {
            RenderText(textArea, textColor, ctx);
        } else if (!placeholderText.empty() && (showPlaceholderAlways || !IsFocused())) {
            RenderPlaceholder(textArea, ctx);
        }
        RenderCompletionHint(textArea, ctx);
        RefreshSpelling();
        RenderTextMarks(textArea, ctx);
        ctx->PopState();

        // The caret is not drawn here: its rect is reported to the shared
        // UltraCanvasCaret, which blinks and composites it over the window.
        if (IsFocused() && !HasSelection()) {
            UpdateCaret(textArea, ctx);
        } else {
            UltraCanvasCaret::GetInstance().Hide(this);
        }

        // Draw validation feedback
        if (showValidationState && lastValidationResult.state != ValidationState::NoValidation) {
            RenderValidationFeedback(bounds, ctx);
        }

        // The leading icon (a search field's magnifier), in the placeholder
        // colour, centred in the height
        if (leadingIcon) {
            const double side = leadingIconSize;
            const Rect2Dd iconRect(style.paddingLeft, (bounds.height - side) / 2.0, side, side);
            ctx->PushState();
            if (IsDisabled()) ctx->SetAlpha(0.35f);
            ctx->DrawMask(style.placeholderColor, *leadingIcon, iconRect, ImageFitMode::Contain);
            ctx->PopState();
        }

        // Draw clear button
        RenderClearButton(ctx);

        // Draw the password reveal ("eye") button
        RenderPasswordToggle(ctx);
    }

    void UltraCanvasTextInput::Arrange(const Rect2Df &finalRect, const CSSLayout::LayoutContext &ctx) {
        float oldWidth = finalBounds.width;
        // The engine has resolved our final bounds (explicit size or parent stretch).
        UltraCanvasUIElement::Arrange(finalRect, ctx);

        // Re-clamp horizontal scroll only when our width changed (manual resize or
        // parent stretch); the text area width feeds UpdateScrollOffset()'s clamp.
        // Guarding on width avoids a redraw loop (UpdateScrollOffset calls RequestRedraw).
        // A parent that sizes the field while it paints (the spreadsheet's cell
        // editor, wider with its text) has set the bounds already.
        if (finalBounds.width != oldWidth || finalBounds.width != scrolledForWidth) {
            UpdateScrollOffset();
        }
    }

    bool UltraCanvasTextInput::OnEvent(const UCEvent &event) {
        // FocusLost always gets through: it releases the shared caret, and an
        // input loses the focus precisely when it is hidden (SetVisible(false)
        // hides first, then drops the focus) or disabled - swallowing it left
        // the caret blinking where the field had been.
        if ((IsDisabled() || !IsVisible()) && event.type != UCEventType::FocusLost) return false;

        switch (event.type) {
            case UCEventType::MouseDown:
                return HandleMouseDown(event);

            // A rapid second click arrives as a double-click instead of a
            // MouseDown. The input used to drop it, and a press an element
            // does not take now climbs to the elements around it - a
            // spreadsheet took it as a double-click on the cell and restarted
            // the edit from the stored text, losing what had been typed. It
            // is a press like the first (the clear and reveal buttons get
            // their second click), and on the text it selects the word under
            // the pointer - all of it in a password field, whose words are
            // not to be told apart.
            case UCEventType::MouseDoubleClick: {
                if (!HandleMouseDown(event)) return false;
                const bool onButton =
                    (IsClearButtonVisible() && GetClearButtonBounds().Contains(event.pointer)) ||
                    (IsPasswordToggleVisible() && GetPasswordToggleBounds().Contains(event.pointer));
                if (onButton || event.shift || event.button != UCMouseButton::Left) return true;
                if (passwordMode) {
                    SelectAll();
                } else {
                    auto isWordChar = [](gunichar c) { return g_unichar_isalnum(c) || c == '_'; };
                    const int length = utf8_length(text);
                    int first = utf8_byte_to_cp(text, caretPosition);
                    int last = first;
                    while (first > 0 && isWordChar(utf8_get_cp(text, first - 1))) --first;
                    while (last < length && isWordChar(utf8_get_cp(text, last))) ++last;
                    if (first != last) {
                        SetSelection(utf8_cp_to_byte(text, first), utf8_cp_to_byte(text, last));
                    }
                }
                // A selected word stays selected: the press's drag ends here,
                // or the slightest move would shrink it to the pointer.
                if (hasSelection) isDragging = false;
                RequestRedraw();
                return true;
            }

            case UCEventType::MouseMove:
                 return HandleMouseMove(event);

            case UCEventType::MouseUp:
                return HandleMouseUp(event);

            case UCEventType::KeyDown:
                // Typed (committed) text ends any composition: it is what the
                // input method composed, and is inserted as typing.
                if (!preeditText.empty() && !event.text.empty()) ClearComposition();
                return HandleKeyDown(event);

            case UCEventType::TextComposition:
                return HandleComposition(event);

            case UCEventType::FocusGained:
                return HandleFocusGained(event);

            case UCEventType::FocusLost:
                return HandleFocusLost(event);

            default:
                break;
        }
        return false;
    }

    void UltraCanvasTextInput::SaveState() {
        undoStack.emplace_back(text, caretPosition, selectionStart, selectionEnd);

        // Limit undo stack size
        if (static_cast<int>(undoStack.size()) > maxUndoStates) {
            undoStack.erase(undoStack.begin());
        }

        // Clear redo stack when new state is saved
        redoStack.clear();
    }

    void UltraCanvasTextInput::SetStyle(const TextInputStyle& inputStyle) {
        StyleSetByHand();
        style = inputStyle;
        FontChanged();
    }

    void UltraCanvasTextInput::SetFontSize(float size) {
        style.fontStyle.fontSize = size;
        FontChanged();
    }

    // Every character, and with them the caret, moves with the font: the
    // horizontal scroll is clamped again, the layout told (for a parent that
    // sizes from it) and the field redrawn.
    void UltraCanvasTextInput::FontChanged() {
        UpdateScrollOffset();
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasTextInput::UpdateScrollOffset() {
        // Every caret move and selection change comes through here, laid out
        // or not.
        AnnounceAccessibility();
        auto ctx = GetRenderContext();
        if (!ctx) return;

        scrolledForWidth = finalBounds.width;
        Rect2Di textArea = GetTextArea();
        float caretX = GetCaretXPosition();

        // Add some padding around caret for better UX
        float caretPadding = 10.0f;

        // Horizontal scrolling for both single-line and multiline
        if (caretX < scrollOffset + caretPadding) {
            scrollOffset = std::max(0.0f, caretX - caretPadding);
        } else if (caretX > scrollOffset + textArea.width - caretPadding) {
            scrollOffset = caretX - textArea.width + caretPadding;
        }

        // Ensure we don't scroll past the beginning
        scrollOffset = std::max(0, scrollOffset);

        // Clamp against total text width (with any composition in it).
        std::string displayText = GetPaintedText();

        // Set text style for measurement
        ctx->SetFontStyle(style.fontStyle);

        int totalTextWidth = ctx->GetTextLineWidth(displayText);
        int maxScroll = std::max(0, totalTextWidth - textArea.width + style.paddingRight);
        scrollOffset = std::min(scrollOffset, maxScroll);
        RequestRedraw();
    }

    bool UltraCanvasTextInput::IsClearButtonVisible() const {
        // Not on a disabled field: it would not answer the click.
        return showClearButton && !text.empty() && !readOnly && !IsDisabled();
    }

    Rect2Di UltraCanvasTextInput::GetClearButtonBounds() const {
        if (!IsClearButtonVisible()) return Rect2Di(0, 0, 0, 0);

        // Returns element-local coordinates
        Rect2Di bounds = GetLocalBounds();

        int rightOffset = style.paddingRight;
        // Space for the validation icon only while validation feedback is
        // actually shown (the old condition was also true for NoValidation).
        if (showValidationState &&
            lastValidationResult.state != ValidationState::NoValidation) {
            rightOffset += 20;
        }
        // The eye button sits between the validation icon and the clear button.
        if (IsPasswordToggleVisible()) {
            rightOffset += passwordToggleSize + 4;
        }

        const int btnWidth = GetClearButtonWidth();
        int btnHeight = clearButtonSize;
        if (!clearButtonText.empty()) {
            // As tall as the word needs, inside the field's frame.
            const int inner = static_cast<int>(finalBounds.height) - 2 * style.borderWidth - 4;
            btnHeight = std::max(clearButtonSize,
                                 std::min(inner, static_cast<int>(std::ceil(GetClearButtonFont().fontSize * 1.9))));
        }
        int btnX = finalBounds.width - rightOffset - btnWidth - 2;
        int btnY = (finalBounds.height - btnHeight) / 2;

        return Rect2Di(btnX, btnY, btnWidth, btnHeight);
    }

    FontStyle UltraCanvasTextInput::GetClearButtonFont() const {
        FontStyle font = style.fontStyle;
        font.fontSize = std::max(8.0, font.fontSize * 0.85);
        return font;
    }

    int UltraCanvasTextInput::GetClearButtonWidth() const {
        if (clearButtonText.empty()) return clearButtonSize;
        const FontStyle font = GetClearButtonFont();
        int labelWidth = 0;
        if (IRenderContext* ctx = GetRenderContext()) {
            ctx->PushState();
            ctx->SetFontStyle(font);
            labelWidth = ctx->GetTextLineWidth(clearButtonText);
            ctx->PopState();
        } else {
            // Not on a window yet: a fair guess, replaced at the first paint.
            labelWidth = static_cast<int>(utf8_length(clearButtonText) * font.fontSize * 0.6f);
        }
        return labelWidth + 2 * kClearButtonLabelPadding;
    }

    void UltraCanvasTextInput::SetClearButtonText(const std::string& text) {
        if (clearButtonText == text) return;
        clearButtonText = text;
        // The text area ends where the button begins.
        UpdateScrollOffset();
        RequestRedraw();
    }

    bool UltraCanvasTextInput::IsPasswordToggleVisible() const {
        // Only meaningful for masked fields; shown even when empty so the control
        // is discoverable before the user starts typing.
        return showPasswordToggle && passwordMode;
    }

    Rect2Di UltraCanvasTextInput::GetPasswordToggleBounds() const {
        if (!IsPasswordToggleVisible()) return Rect2Di(0, 0, 0, 0);

        // Returns element-local coordinates
        int rightOffset = style.paddingRight;
        if (showValidationState &&
            lastValidationResult.state != ValidationState::NoValidation) {
            rightOffset += 20;
        }

        int btnX = finalBounds.width - rightOffset - passwordToggleSize - 2;
        int btnY = (finalBounds.height - passwordToggleSize) / 2;

        return Rect2Di(btnX, btnY, passwordToggleSize, passwordToggleSize);
    }

    void UltraCanvasTextInput::SetPasswordRevealed(bool revealed) {
        if (passwordRevealed == revealed) return;

        passwordRevealed = revealed;
        // The painted glyphs change width when the mask comes off, so the caret
        // and scroll geometry (which measure GetRenderText()) must be recomputed.
        UpdateScrollOffset();
        RequestRedraw();

        if (onPasswordVisibilityChanged) onPasswordVisibilityChanged(passwordRevealed);
    }

    Rect2Di UltraCanvasTextInput::GetTextArea() const {
        // Returns element-local coordinates
        Rect2Di bounds = GetLocalBounds();
        int rightReduction = style.paddingRight;

        // Space for the validation icon only while validation feedback is
        // actually shown (the old condition was also true for NoValidation).
        if (showValidationState &&
            lastValidationResult.state != ValidationState::NoValidation) {
            rightReduction += 20;
        }

        if (IsClearButtonVisible()) {
            rightReduction += GetClearButtonWidth() + 4;
        }

        if (IsPasswordToggleVisible()) {
            rightReduction += passwordToggleSize + 4;
        }

        return Rect2Di(
                TextLeft(),
                style.paddingTop,
                finalBounds.width - TextLeft() - rightReduction,
                finalBounds.height - style.paddingTop - style.paddingBottom
        );
    }

    void UltraCanvasTextInput::RenderText(const Rect2Dd &area, const Color &color, IRenderContext* ctx) {
        std::string renderText = GetPaintedText();

        if (renderText.empty()) return;

        // Set text style
        TextStyle textStyle;
        ctx->SetFontStyle(style.fontStyle);
        textStyle.alignment = style.textAlignment;
        textStyle.verticalAlignment = VerticalAlignment::Middle;
        ctx->SetTextStyle(textStyle);
        ctx->SetTextPaint(color);

        Rect2Dd lineBox = GetTextLineBox(area, ctx);
        Point2Dd textPos(area.x - scrollOffset, lineBox.y);
        // The text is shaped once and kept while it, the font and the
        // alignment stay; a caret blink or a scroll only moves it.
        TextLayoutKey key;
        key.text = renderText;
        key.font = style.fontStyle;
        key.align = style.textAlignment;
        if (ITextLayout* layout = textLayout_.Get(ctx, key)) ctx->DrawTextLayout(*layout, textPos);

        // The composition is drawn as part of the line (so it shapes with the
        // text around it) and underlined, the way input methods mark text
        // that is not committed yet.
        if (!preeditText.empty()) {
            const size_t at = std::min(GetCompositionRenderOffset(), renderText.length());
            const double startX = textPos.x + ctx->GetTextLineWidth(renderText.substr(0, at));
            const double endX = textPos.x + ctx->GetTextLineWidth(renderText.substr(0, at + preeditText.length()));
            const double underlineY = std::floor(lineBox.y + lineBox.height) - 0.5;
            ctx->SetStrokePaint(color);
            ctx->SetStrokeWidth(1.0f);
            ctx->DrawLine(Point2Dd(startX, underlineY), Point2Dd(endX, underlineY));
        }
    }

    void UltraCanvasTextInput::RenderPlaceholder(const Rect2Dd &area, IRenderContext* ctx) {
        ctx->SetTextAlignment(style.textAlignment);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->SetFontStyle(style.fontStyle);
        ctx->SetTextPaint(style.placeholderColor);

        // As DrawTextInRect lays it out - in the area, centred, cut at the
        // end - but kept between draws.
        TextLayoutKey key;
        key.text = placeholderText;
        key.font = style.fontStyle;
        key.align = style.textAlignment;
        key.valign = VerticalAlignment::Middle;
        key.ellipsize = EllipsizeMode::EllipsizeEnd;
        key.width = area.width;
        key.height = area.height;
        if (ITextLayout* layout = placeholderLayout_.Get(ctx, key)) ctx->DrawTextLayout(*layout, area.TopLeft());
    }

    void UltraCanvasTextInput::SetCompletionHint(const std::string& hint) {
        std::string valid = utf8_make_valid(hint);
        if (valid == completionHint) return;
        completionHint = std::move(valid);
        RequestRedraw();
    }

    void UltraCanvasTextInput::SetTextMarks(std::vector<TextInputMark> marks) {
        if (marks.empty() && textMarks.empty()) return;
        textMarks = std::move(marks);
        RequestRedraw();
    }

    void UltraCanvasTextInput::RenderCompletionHint(const Rect2Dd &area, IRenderContext* ctx) {
        // Only behind text that ends at its left-aligned end; a composition is
        // part of the painted text, so the hint moves along with it.
        if (completionHint.empty() || IsMasked() || style.textAlignment != TextAlignment::Left) return;
        ctx->SetFontStyle(style.fontStyle);
        const double x = area.x - scrollOffset + ctx->GetTextLineWidth(GetPaintedText());
        if (x >= area.x + area.width) return;
        TextStyle textStyle;
        textStyle.alignment = TextAlignment::Left;
        ctx->SetTextStyle(textStyle);
        ctx->SetFontStyle(style.fontStyle);
        ctx->SetTextPaint(style.placeholderColor);
        ctx->DrawText(completionHint, Point2Dd(x, GetTextLineBox(area, ctx).y));
    }

    void UltraCanvasTextInput::RenderTextMarks(const Rect2Dd &area, IRenderContext* ctx) {
        // While composing the painted text is not the one the marks are for.
        const std::vector<SpellError>& errors = GetSpellErrors();
        if ((textMarks.empty() && errors.empty()) || IsMasked() || !preeditText.empty()) return;
        const std::string painted = GetRenderText();
        const Rect2Dd line = GetTextLineBox(area, ctx);   // sets the font it measures with
        SpellCheckStyle markStyle = UltraCanvasSpellChecker::Instance().GetStyle();
        const auto draw = [&](size_t startByte, size_t byteLength, SpellErrorKind kind) {
            const size_t from = ToRenderOffset(startByte);
            const size_t to = ToRenderOffset(startByte + byteLength);
            if (to <= from || to > painted.size()) return;
            const double left = area.x - scrollOffset + ctx->GetTextLineWidth(painted.substr(0, from));
            const double right = area.x - scrollOffset + ctx->GetTextLineWidth(painted.substr(0, to));
            if (right < area.x || left > area.x + area.width) return;
            // The mark hangs below the word; a field as low as a cell keeps it
            // inside, or the clip would cut it off.
            const double room = markStyle.verticalOffset + markStyle.waveAmplitude + markStyle.strokeWidth;
            const double bottom = std::min(line.y + line.height, area.y + area.height - room);
            SpellCheckRendering::DrawSpellErrorMark(
                ctx, Rect2Df(static_cast<float>(left), static_cast<float>(line.y),
                             static_cast<float>(right - left), static_cast<float>(bottom - line.y)),
                markStyle, kind);
        };
        for (const SpellError& error : errors) draw(error.startByte, error.byteLength, error.kind);
        for (const TextInputMark& mark : textMarks) {
            markStyle.markColor = mark.color;
            draw(mark.startByte, mark.byteLength, SpellErrorKind::Misspelled);
        }
    }

    void UltraCanvasTextInput::RenderSelection(const Rect2Dd &area, IRenderContext* ctx) {
        if (!HasSelection()) return;

        std::string displayText = GetRenderText();

        // Set proper text style for measurement
        ctx->SetFontStyle(style.fontStyle);

        // Normalize so a backward selection (Shift+Left / Shift+Home) measures correctly.
        auto [selBegin, selEnd] = GetSelectionRange();
        // ...then express both ends in the painted string's own offsets.
        selBegin = ToRenderOffset(selBegin);
        selEnd   = ToRenderOffset(selEnd);

        // Get text segments for accurate measurement
        std::string textBeforeSelection = displayText.substr(0, selBegin);
        std::string selectedText = displayText.substr(selBegin, selEnd - selBegin);

        double selStartX = area.x + ctx->GetTextLineWidth(textBeforeSelection);
        double selWidth = ctx->GetTextLineWidth(selectedText);

        // Cover the full text line box (font ascent + descent) so tall and deep glyphs
        // are fully highlighted, then pad by 2px above and below. The box is the
        // one RenderText draws into, so the highlight stays aligned with the text.
        const double selectionPadding = 2.0;
        Rect2Dd lineBox = GetTextLineBox(area, ctx);
        double selectionHeight = lineBox.height + 2.0 * selectionPadding;
        double selectionY = lineBox.y - selectionPadding;

        // Ensure selection is within visible area
        double visibleStartX = std::max(selStartX, area.x);
        double visibleEndX = std::min(selStartX + selWidth, area.x + area.width);

        if (visibleEndX > visibleStartX) {
            Rect2Dd selectionRect(visibleStartX, selectionY, visibleEndX - visibleStartX, selectionHeight);
            ctx->SetFillPaint(style.selectionColor);
            ctx->FillRectangle(selectionRect);
        }
    }

    void UltraCanvasTextInput::UpdateCaret(const Rect2Dd &area, IRenderContext* ctx) {
        if (!IsFocused()) return;

        // FIXED: Calculate X position to match text rendering exactly
        Rect2Dd textArea = GetTextArea();
        float caretX;

        // While composing, the caret is in the composition.
        const size_t caretOffset = GetPaintedCaretOffset();
        if (caretOffset == 0) {
            // When no text, caret should be at text start position
            caretX = textArea.x - scrollOffset;
        } else {
            // Calculate width of text up to caret position
            std::string displayText = GetPaintedText();
            std::string textUpToCaret = displayText.substr(0, caretOffset);

            // Set text style for accurate measurement
            ctx->SetFontStyle(style.fontStyle);

            float textWidth = ctx->GetTextLineWidth(textUpToCaret);
            // FIXED: Match text rendering position exactly
            caretX = textArea.x + textWidth - scrollOffset;
        }

        // The caret spans the text's line box, the same one the glyphs and
        // the selection highlight use.
        Rect2Dd lineBox = GetTextLineBox(textArea, ctx);
        float lineHeight = static_cast<float>(lineBox.height);
        float caretStartY = static_cast<float>(lineBox.y);

        // Only hide if completely outside control bounds (element-local)
        Rect2Di controlBounds = GetLocalBounds();
        if (caretX < controlBounds.x - 10 || caretX > controlBounds.x + controlBounds.width + 10) {
            UltraCanvasCaret::GetInstance().Hide(this);
            return;
        }

        // Report the caret rect (window coordinates) to the shared caret,
        // which owns blinking and painting from here on.
        // The glyphs are drawn from the line box's exact (fractional) top, so
        // the caret covers every pixel row the box touches: its top rounded
        // down, its bottom up - never top and height rounded apart, which
        // dropped the last row whenever both rounded down.
        int caretWidth = std::max(1, style.caretWidth);
        Point2Df winPos = GetPositionInWindow();
        const int caretTop = static_cast<int>(std::floor(winPos.y + caretStartY));
        const int caretBottom = static_cast<int>(std::ceil(winPos.y + caretStartY + lineHeight));
        Rect2Di caretRect(
                static_cast<int>(std::lround(winPos.x + caretX - caretWidth * 0.5f)),
                caretTop,
                caretWidth,
                std::max(1, caretBottom - caretTop));
        UltraCanvasCaret::GetInstance().Show(this, caretRect, style.caretColor, style.caretBlinkRate);
    }

    void UltraCanvasTextInput::RenderValidationFeedback(const Rect2Di &bounds, IRenderContext* ctx) const {
        Color feedbackColor;

        switch (lastValidationResult.state) {
            case ValidationState::Valid:
                feedbackColor = style.validBorderColor;
                break;
            case ValidationState::Invalid:
                feedbackColor = style.invalidBorderColor;
                break;
            case ValidationState::Warning:
                feedbackColor = style.warningBorderColor;
                break;
            default:
                return;
        }

        // The validation border, as wide as the focus line and along the
        // same corners. A valid field in the border's own colour has nothing
        // to say: the focus line under it would be painted over.
        if (lastValidationResult.state != ValidationState::Valid || (!IsFocused() && feedbackColor != style.borderColor))
            DrawFocusLine(ctx, bounds, feedbackColor, static_cast<float>(style.borderRadius));

        // Draw validation icon (simplified) — element-local coordinates (the ctx is
        // already translated to our origin, so use bounds, not finalBounds.x/y).
        if (lastValidationResult.state == ValidationState::Valid) {
            // Draw checkmark
            Point2Di iconPos(bounds.width - 20, bounds.height / 2);
            ctx->SetStrokePaint(style.validBorderColor);
            ctx->SetStrokeWidth(2.0f);
            ctx->DrawLine(iconPos, Point2Di(iconPos.x + 4, iconPos.y + 4));
            ctx->DrawLine(Point2Di(iconPos.x + 4, iconPos.y + 4), Point2Di(iconPos.x + 12, iconPos.y - 4));
        } else if (lastValidationResult.state == ValidationState::Invalid) {
            // Draw X
            Point2Di iconPos(bounds.width - 20, bounds.height / 2 - 6);
            ctx->SetStrokePaint(style.invalidBorderColor);
            ctx->SetStrokeWidth(2.0f);
            ctx->DrawLine(iconPos, Point2Di(iconPos.x + 12, iconPos.y + 12));
            ctx->DrawLine(Point2Di(iconPos.x, iconPos.y + 12), Point2Di(iconPos.x + 12, iconPos.y));
        }
    }

    void UltraCanvasTextInput::RenderClearButton(IRenderContext* ctx) {
        if (!IsClearButtonVisible()) return;

        Rect2Di btnBounds = GetClearButtonBounds();
        if (btnBounds.width <= 0) return;

        if (!clearButtonText.empty()) {
            // A small button: a tint of the border colour behind the word,
            // deeper while the pointer is on it.
            Color face = style.borderColor;
            face.a = isClearButtonHovered ? 150 : 80;
            ctx->PushState();
            ctx->SetFillPaint(face);
            ctx->FillRoundedRectangle(Rect2Dd(btnBounds.x, btnBounds.y, btnBounds.width, btnBounds.height),
                                      std::min(4.0, btnBounds.height / 2.0));
            ctx->SetFontStyle(GetClearButtonFont());
            ctx->SetTextAlignment(TextAlignment::Center);
            ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
            ctx->SetTextPaint(IsDisabled() ? style.disabledTextColor : style.textColor);
            ctx->DrawTextInRect(clearButtonText, Rect2Dd(btnBounds.x, btnBounds.y, btnBounds.width, btnBounds.height));
            ctx->PopState();
            return;
        }

        Color buttonColor = isClearButtonHovered ? clearButtonHoverColor : clearButtonColor;

        Point2Di center(btnBounds.x + btnBounds.width / 2,
                        btnBounds.y + btnBounds.height / 2);
        int halfSize = clearButtonSize / 4;

        ctx->SetStrokeWidth(1.5f);
        ctx->SetLineCap(LineCap::Round);
        ctx->SetStrokePaint(buttonColor);
        ctx->DrawLine(Point2Di(center.x - halfSize, center.y - halfSize),
                      Point2Di(center.x + halfSize, center.y + halfSize));
        ctx->DrawLine(Point2Di(center.x + halfSize, center.y - halfSize),
                      Point2Di(center.x - halfSize, center.y + halfSize));
        ctx->SetStrokeWidth(1.0f);
    }

    void UltraCanvasTextInput::RenderPasswordToggle(IRenderContext* ctx) {
        if (!IsPasswordToggleVisible()) return;

        Rect2Di btnBounds = GetPasswordToggleBounds();
        if (btnBounds.width <= 0) return;

        Color iconColor = isPasswordToggleHovered ? passwordToggleHoverColor : passwordToggleColor;

        double cx = btnBounds.x + btnBounds.width / 2.0;
        double cy = btnBounds.y + btnBounds.height / 2.0;
        double halfW = btnBounds.width / 2.0 - 1.0;   // eye half-width
        double lidH = btnBounds.height / 3.0;         // lid bulge

        ctx->SetStrokePaint(iconColor);
        ctx->SetStrokeWidth(1.4f);
        ctx->SetLineCap(LineCap::Round);

        // Almond outline: two mirrored quadratic-ish beziers (upper and lower lid).
        Point2Dd left(cx - halfW, cy);
        Point2Dd right(cx + halfW, cy);
        ctx->DrawBezierCurve(left, Point2Dd(cx - halfW * 0.45, cy - lidH),
                             Point2Dd(cx + halfW * 0.45, cy - lidH), right);
        ctx->DrawBezierCurve(left, Point2Dd(cx - halfW * 0.45, cy + lidH),
                             Point2Dd(cx + halfW * 0.45, cy + lidH), right);

        // Pupil
        ctx->DrawCircle(Point2Dd(cx, cy), std::max(1.5, lidH * 0.55));

        // Revealed state: strike the eye through, the familiar "click to hide" cue.
        if (passwordRevealed) {
            // A background-coloured backing line keeps the slash readable where it
            // crosses the outline.
            ctx->SetStrokePaint(GetBackgroundColor());
            ctx->SetStrokeWidth(3.0f);
            ctx->DrawLine(Point2Dd(cx - halfW, cy + lidH + 1.5),
                          Point2Dd(cx + halfW, cy - lidH - 1.5));
            ctx->SetStrokePaint(iconColor);
            ctx->SetStrokeWidth(1.4f);
            ctx->DrawLine(Point2Dd(cx - halfW, cy + lidH + 1.5),
                          Point2Dd(cx + halfW, cy - lidH - 1.5));
        }

        ctx->SetStrokeWidth(1.0f);
    }

    void UltraCanvasTextInput::DrawShadow(const Rect2Di &bounds, IRenderContext* ctx) {
        if (!style.showShadow) return;

        // Element-local coordinates: the ctx is translated to our origin, so the
        // shadow offset is applied from (0,0), not from finalBounds.x/y.
        Rect2Di shadowRect(
                bounds.x + style.shadowOffset.x,
                bounds.y + style.shadowOffset.y,
                bounds.width,
                bounds.height
        );

        ctx->SetStrokePaint(style.shadowColor);
        ctx->DrawRectangle(shadowRect);
    }

    size_t UltraCanvasTextInput::GetTextPositionFromPoint(const Point2Di& point) {
        IRenderContext *ctx = GetRenderContext();

        Rect2Dd textArea = GetTextArea();

        // There is only one line, so the caret position depends solely on X.
        // Ignore Y entirely — a drag above or below the field must keep resolving
        // by horizontal position (so backward selections don't jump to
        // end-of-line when the pointer leaves vertically during a captured drag).

        // CRITICAL: account for scroll offset
        float relativeX = point.x - textArea.x + scrollOffset;

        if (relativeX <= 0) return 0;

        std::string displayText = GetRenderText();

        // Set text style for measurement
        ctx->SetFontStyle(style.fontStyle);

        // Binary search over character boundaries, never raw bytes: a caret can
        // only sit between characters, and a prefix cut inside a multi-byte one
        // is not UTF-8 for the measurement call either.
        const std::vector<size_t> boundaries = utf8_boundaries(displayText);

        size_t left = 0, right = boundaries.size() - 1;
        while (left < right) {
            size_t mid = (left + right) / 2;
            float widthToMid = ctx->GetTextLineWidth(displayText.substr(0, boundaries[mid]));

            if (widthToMid < relativeX) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }

        // Land on whichever side of the clicked character is nearer, the way a
        // click in the left half of a wide glyph expects.
        if (left > 0) {
            float after  = ctx->GetTextLineWidth(displayText.substr(0, boundaries[left]));
            float before = ctx->GetTextLineWidth(displayText.substr(0, boundaries[left - 1]));
            if (relativeX - before < after - relativeX) --left;
        }

        return FromRenderOffset(boundaries[left]);
    }

    // A right-click, or a finger that rested on the field: the edit menu, with
    // what a misspelled word there was meant to be above it.
    // On the selected text it acts on the selection; elsewhere the caret goes
    // there first, so Paste lands where the press was.
    bool UltraCanvasTextInput::HandleEditMenuPress(const UCEvent &event) {
        // The in-field buttons have no menu, and a press resting on one has
        // already done what the button does.
        if ((IsPasswordToggleVisible() && GetPasswordToggleBounds().Contains(event.pointer)) ||
            (IsClearButtonVisible() && GetClearButtonBounds().Contains(event.pointer))) {
            return true;
        }
        SetFocus(true);
        const size_t position = GetTextPositionFromPoint(Point2Di(event.pointer.x, event.pointer.y));
        const auto [from, to] = GetSelectionRange();
        if (!hasSelection || position < from || position > to) SetCaretPosition(position);
        fingerOnSelection = false;   // the release that ends the press is no tap
        RequestRedraw();
        if (const SpellError* error = GetSpellErrorAtPosition(event.pointer.x, event.pointer.y)) {
            if (ShowSpellingMenu(SpellError(*error), event)) return true;
        }
        return editContextMenu && ShowEditMenu(*this, event, editMenu);
    }

    bool UltraCanvasTextInput::HandleMouseDown(const UCEvent &event) {
        if (!Contains(event.pointer)) return false;
        if (event.button == UCMouseButton::Right && onRightClick && onRightClick(event)) return true;

        if (event.button == UCMouseButton::Right &&
            (editContextMenu || GetSpellErrorAtPosition(event.pointer.x, event.pointer.y))) return HandleEditMenuPress(event);

        // Check the password reveal button first - it overlaps no text area
        if (IsPasswordToggleVisible()) {
            Rect2Di toggleBounds = GetPasswordToggleBounds();
            if (toggleBounds.Contains(event.pointer)) {
                TogglePasswordVisibility();
                return true;
            }
        }

        // Check clear button click first
        if (IsClearButtonVisible()) {
            Rect2Di clearBounds = GetClearButtonBounds();
            if (clearBounds.Contains(event.pointer)) {
                SaveState();
                text.clear();
                caretPosition = 0;
                ClearSelection();
                UpdateDisplayText();
                UpdateScrollOffset();
                isClearButtonHovered = false;
                TextChanged();
                if (onCleared) onCleared();
                RequestRedraw();
                return true;
            }
        }

        SetFocus(true);

        Point2Di clickPoint(event.pointer.x, event.pointer.y);
        size_t clickPosition = GetTextPositionFromPoint(clickPoint);

        const auto [selectedFrom, selectedTo] = GetSelectionRange();
        fingerPress = event.fromTouch;
        fingerPressAt = event.pointerWindow;
        fingerOnSelection = event.fromTouch && event.type == UCEventType::MouseDown && !event.shift &&
                            hasSelection && clickPosition >= selectedFrom && clickPosition <= selectedTo;
        if (event.shift) {
            // Extend selection: anchor at the existing selection start (or caret).
            dragAnchorPosition = hasSelection ? selectionStart : caretPosition;
            SetSelection(dragAnchorPosition, clickPosition);
        } else if (fingerOnSelection) {
            dragAnchorPosition = clickPosition;
        } else {
            // Start a new selection anchored at the click.
            SetCaretPosition(clickPosition);
            dragAnchorPosition = clickPosition;
        }
        isDragging = true;
        dragStartPosition = clickPoint;
        // Capture the mouse so drag-selection continues even when the pointer
        // leaves our bounds (MouseMove/MouseUp are routed to the captured element,
        // auto-released by the framework on the matching button-up).
        if (auto* app = UltraCanvasApplication::GetInstance()) {
            app->CaptureMouse(this);
        }
        return true;
    }

    bool UltraCanvasTextInput::HandleMouseMove(const UCEvent &event) {
        // Track in-field button hover state (clear button and password reveal button).
        // Both are resolved before the cursor is set: they sit side by side, so
        // deciding the cursor per button would let the one being left overwrite the
        // arrow the one being entered just asked for.
        bool wasClearHovered = isClearButtonHovered;
        bool wasToggleHovered = isPasswordToggleHovered;

        isClearButtonHovered = IsClearButtonVisible() &&
                               GetClearButtonBounds().Contains(event.pointer);
        isPasswordToggleHovered = IsPasswordToggleVisible() &&
                                  GetPasswordToggleBounds().Contains(event.pointer);

        if (wasClearHovered != isClearButtonHovered ||
            wasToggleHovered != isPasswordToggleHovered) {
            SetMouseCursor((isClearButtonHovered || isPasswordToggleHovered)
                           ? UCMouseCursor::Arrow : UCMouseCursor::Text);
            RequestRedraw();
        }

        if (!isDragging) return false;

        Point2Di currentPoint(event.pointer.x, event.pointer.y);
        if (fingerPress) {
            const int dx = event.pointerWindow.x - fingerPressAt.x;
            const int dy = event.pointerWindow.y - fingerPressAt.y;
            constexpr int slop = UltraCanvasApplicationBase::TouchDragSlop;
            if (dx * dx + dy * dy < slop * slop) return true;
            fingerPress = fingerOnSelection = false;
        }
        size_t currentPosition = GetTextPositionFromPoint(currentPoint);

        // Anchor stays fixed as a character index, so the selection is correct even
        // while the view scrolls horizontally during the drag.
        SetSelection(dragAnchorPosition, currentPosition);
        return true;
    }

    bool UltraCanvasTextInput::HandleMouseUp(const UCEvent &event) {
        if (isDragging) {
            isDragging = false;
            // A tap on the selection puts the caret there, as elsewhere.
            if (fingerOnSelection && Contains(event.pointer)) SetCaretPosition(dragAnchorPosition);
            fingerPress = fingerOnSelection = false;
            return true;
        }
        // A release over the field is the field's, whether or not it was
        // dragging - after a double-click it is not - so it does not climb to
        // the elements around the input.
        return Contains(event.pointer);
    }

    bool UltraCanvasTextInput::HandleKeyDown(const UCEvent &event) {
        // Keep the caret solid while the user is typing or navigating, and
        // re-render so the caret rect reported to the shared caret stays fresh
        UltraCanvasCaret::GetInstance().ResetBlink(this);
        RequestRedraw();

        // ===== Non-destructive keys: navigation, selection and copy work even in
        // read-only inputs (only text mutation is blocked for read-only). =====
        switch (event.virtualKey) {
            case UCKeys::Left: {
                // Ctrl jumps by word; otherwise step one whole character. Both
                // are UTF-8 aware: stepping by a byte would leave the caret
                // inside a multi-byte character, and every prefix measured from
                // there (caret x, selection width) would be invalid UTF-8.
                size_t newPos = event.ctrl
                        ? FindPrevWordBoundary(caretPosition)
                        : utf8_prev_boundary(text, caretPosition);
                if (event.shift) {
                    if (!hasSelection) selectionStart = caretPosition;
                    caretPosition = newPos;
                    selectionEnd = caretPosition;
                    hasSelection = true;
                } else {
                    caretPosition = newPos;
                    ClearSelection();
                }
                UpdateScrollOffset();
                return true;
            }

            case UCKeys::Right: {
                // Ctrl jumps by word; otherwise step one whole character (see Left).
                size_t newPos = event.ctrl
                        ? FindNextWordBoundary(caretPosition)
                        : utf8_next_boundary(text, caretPosition);
                if (event.shift) {
                    if (!hasSelection) selectionStart = caretPosition;
                    caretPosition = newPos;
                    selectionEnd = caretPosition;
                    hasSelection = true;
                } else {
                    caretPosition = newPos;
                    ClearSelection();
                }
                UpdateScrollOffset();
                return true;
            }

            case UCKeys::Home:
                if (event.shift) {
                    if (!hasSelection) selectionStart = caretPosition;
                    caretPosition = 0;
                    selectionEnd = caretPosition;
                    hasSelection = true;
                } else {
                    caretPosition = 0;
                    ClearSelection();
                }
                UpdateScrollOffset();
                return true;

            case UCKeys::End:
                if (event.shift) {
                    if (!hasSelection) selectionStart = caretPosition;
                    caretPosition = text.length();
                    selectionEnd = caretPosition;
                    hasSelection = true;
                } else {
                    caretPosition = text.length();
                    ClearSelection();
                }
                UpdateScrollOffset();
                return true;

            case UCKeys::A:
                if (event.ctrl) {
                    SelectAll();
                    return true;
                }
                break;

            case UCKeys::C:
                if (event.ctrl && hasSelection) {
                    Copy();
                    return true;
                }
                break;

            case UCKeys::Insert:
                // Ctrl+Insert = copy (non-destructive). Shift+Insert (paste) is
                // handled in the editable phase below.
                if (event.ctrl && hasSelection) {
                    Copy();
                    return true;
                }
                break;

            default:
                break;
        }

        // ===== Everything below mutates text: editable inputs only. =====
        if (readOnly) return false;

        // F7, or what the user has set for it: what was meant by a misspelled word.
        if (IsSpellChecked() && UltraCanvasSpellChecker::Instance().IsSuggestionShortcut(event) &&
            OpenSpellSuggestions()) return true;

        // Handle printable characters from KeyDown events
        // UCEvent already has 'character' and 'text' fields populated by X11 -
        // with Super, Ctrl or Alt held as well, where the key is a shortcut.
        const bool types = event.MayTypeText();
        if (types && event.character != 0 && event.character >= 32 && event.character < 127) {
            // One key press, one undo step: InsertText() replaces the
            // selection and saves the state itself, so nothing is saved here.
            std::string charStr(1, event.character);
            InsertText(charStr);
            CorrectCompletedWord();
            return true;
        }

        // Handle special keys
        switch (event.virtualKey) {
            // The numeric keypad's Enter is a separate key code (the platform
            // layers report it as NumPadEnter) but means exactly what the main
            // Return key means: finish the entry. Without this case it fell
            // through unhandled and every field that ends on Enter — the
            // Filer's inline rename above all — simply ignored it: the typed
            // text stayed in the field and nothing was committed.
            case UCKeys::NumPadEnter:
            case UCKeys::Return:
                if (onEnterPressed) return onEnterPressed(text);
                break;

            case UCKeys::Escape:
                if (onEscapePressed) return onEscapePressed();
                break;

            case UCKeys::Backspace:
                if (hasSelection) {
                    DeleteSelection();   // saves the undo state, validates, reports the change
                } else if (caretPosition > 0) {
                    SaveState();
                    // Erase the whole character before the caret, not its last
                    // byte: "Fröhling" backspaced a byte at a time leaves a
                    // half "ö" behind, which is no longer UTF-8.
                    const size_t from = utf8_prev_boundary(text, caretPosition);
                    text.erase(from, caretPosition - from);
                    caretPosition = from;
                    CharacterErased();
                }
                return true;

            case UCKeys::Delete:
                // Ctrl+Del = cut (acts only when there is a selection).
                if (event.ctrl) {
                    if (hasSelection) Cut();
                    return true;
                }
                if (hasSelection) {
                    DeleteSelection();   // saves the undo state, validates, reports the change
                } else if (caretPosition < text.length()) {
                    SaveState();
                    // The whole character after the caret (see Backspace).
                    const size_t to = utf8_next_boundary(text, caretPosition);
                    text.erase(caretPosition, to - caretPosition);
                    CharacterErased();
                }
                return true;

            case UCKeys::X:
                if (event.ctrl && hasSelection) {
                    Cut();
                    return true;
                }
                break;

            case UCKeys::V:
                if (event.ctrl) {
                    Paste();
                    return true;
                }
                break;

            case UCKeys::Insert:
                // Shift+Insert = paste (Ctrl+Insert copy handled in the phase above).
                if (event.shift) {
                    Paste();
                    return true;
                }
                break;

            case UCKeys::Z:
                if (event.ctrl) {
                    if (event.shift) {
                        Redo();
                        return true;
                    } else {
                        Undo();
                        return true;
                    }
                }
                break;

            case UCKeys::Y:
                if (event.ctrl) {
                    Redo();
                    return true;
                }
                break;

            case UCKeys::Tab:
                // Let Tab navigate to next control.
                break;

            case UCKeys::Space:
                if (!types) break;
                // A regular character: InsertText() saves the one undo step.
                InsertText(" ");
                CorrectCompletedWord();
                return true;

            default:
                // Check if it's a printable character using event.text field
                if (types && !event.text.empty()) {
                    // Strip ASCII control characters; keep everything else,
                    // including multi-byte UTF-8 sequences (bytes >= 128).
                    std::string filteredText;
                    for (char c : event.text) {
                        unsigned char uc = static_cast<unsigned char>(c);
                        if (uc >= 32 && uc != 127) {
                            filteredText += c;
                        }
                    }

                    if (!filteredText.empty()) {
                        InsertText(filteredText);   // one undo step
                        CorrectCompletedWord();
                        return true;
                    }
                }
                break;
        }

        return false;
    }

    bool UltraCanvasTextInput::HandleFocusGained(const UCEvent &event) {
        SetFocus(true);
        // The render pass claims the shared caret with the current rect
        RequestRedraw();

        if (onFocusGained) onFocusGained();
        return true;
    }

    bool UltraCanvasTextInput::HandleFocusLost(const UCEvent &event) {
        UltraCanvasCaret::GetInstance().Hide(this);
        // A composition belongs to the focused field; leaving drops it (the
        // input method commits or abandons it on its own side).
        ClearComposition();
        isDragging = false;
        isClearButtonHovered = false;
        isPasswordToggleHovered = false;

        // The user has left the field: judge what is in it. Typing validates
        // as it goes, but a required field tabbed through without a keystroke
        // was never checked. A field that loses the focus because it is being
        // hidden or disabled was not left by the user, and is not judged.
        // Before onFocusLost, so the callback reads the fresh result.
        if (validateOnBlur && IsVisible() && !IsDisabled()) {
            Validate();
        }
        RequestRedraw();

        if (onFocusLost) onFocusLost();
        return true;
    }

    bool UltraCanvasTextInput::HandleComposition(const UCEvent &event) {
        if (!DrawsTextComposition()) return false;

        // One line: a line break or other control character in a composition
        // shows as a space. Byte for byte, so the caret offset still fits.
        std::string composing = utf8_make_valid(event.text);
        for (char& c : composing) {
            const unsigned char uc = static_cast<unsigned char>(c);
            if (uc < 32 || uc == 127) c = ' ';
        }

        // Composing over a selection replaces it, as typing would. That is a
        // real edit (an undo step, a change report); the composition is not.
        const bool starting = preeditText.empty() && !composing.empty();
        if (starting && hasSelection) {
            DeleteSelection();
        }

        preeditText = composing;
        const size_t cursor = event.compositionCursor < 0
                ? preeditText.length()
                : std::min(static_cast<size_t>(event.compositionCursor), preeditText.length());
        preeditCursor = utf8_align_boundary(preeditText, cursor);

        UltraCanvasCaret::GetInstance().ResetBlink(this);
        UpdateScrollOffset();   // keep the composition's caret in view
        RequestRedraw();
        return true;
    }

    void UltraCanvasTextInput::ClearComposition() {
        if (preeditText.empty()) return;
        preeditText.clear();
        preeditCursor = 0;
        UpdateScrollOffset();
        RequestRedraw();
    }

    void UltraCanvasTextInput::InsertText(const std::string &rawInsertText) {
        if (readOnly) return;

        // Typed characters arrive as UTF-8 from every backend's input method,
        // but a paste - or a keyboard backend falling back to a byte lookup -
        // can carry bytes that are not: repair them rather than storing text
        // the renderer will refuse.
        const std::string insertText = utf8_make_valid(rawInsertText);

        // Check max length (in characters - see SetMaxLength). The selection
        // is replaced, so its characters do not count: typing over a
        // selection in a full field still works.
        if (maxLength > 0) {
            int selectedChars = 0;
            if (hasSelection) {
                auto [begin, end] = GetSelectionRange();
                selectedChars = utf8_length(text.substr(begin, end - begin));
            }
            if (utf8_length(text) - selectedChars + utf8_length(insertText) > maxLength) {
                return;
            }
        }

        // The one undo step for this edit - selection replaced and text
        // inserted together - saved only now that the edit will happen, so a
        // refused key press leaves no empty step (and keeps the redo stack).
        SaveState();

        // Delete selection if any (normalized so a backward span erases correctly)
        if (hasSelection) {
            auto [begin, end] = GetSelectionRange();
            text.erase(begin, end - begin);
            caretPosition = begin;
            ClearSelection();
        }

        // Insert new text
        text.insert(caretPosition, insertText);
        caretPosition += insertText.length();

        UpdateDisplayText();
        UpdateScrollOffset();

        if (validateOnChange) {
            Validate();
        }

        TextChanged();
    }

    void UltraCanvasTextInput::DeleteSelection() {
        if (!hasSelection) return;

        SaveState();

        // Normalize so a backward selection erases the correct span.
        auto [begin, end] = GetSelectionRange();
        text.erase(begin, end - begin);
        caretPosition = begin;
        ClearSelection();

        UpdateDisplayText();
        UpdateScrollOffset();

        if (validateOnChange) {
            Validate();
        }

        TextChanged();
    }

    // After Backspace / Delete took one character: what DeleteSelection does
    // after it erased a selection - the display, the scroll, validation, and
    // one change notification.
    void UltraCanvasTextInput::CharacterErased() {
        UpdateDisplayText();
        UpdateScrollOffset();
        if (validateOnChange) {
            Validate();
        }
        TextChanged();
    }

    void UltraCanvasTextInput::UpdateDisplayText() {
        displayText = formatter.formatFunction ? formatter.formatFunction(text) : text;
        RequestRedraw();
    }

    void UltraCanvasTextInput::Copy() {
        // Non-destructive: allowed even for read-only inputs.
        if (!hasSelection) return;
        CopyToClipboard(GetSelectedText());
    }

    void UltraCanvasTextInput::Cut() {
        if (readOnly || !hasSelection) return;
        CopyToClipboard(GetSelectedText());
        // DeleteSelection() saves undo state, updates display/scroll and fires TextChanged.
        DeleteSelection();
    }

    void UltraCanvasTextInput::Paste() {
        if (readOnly) return;

        std::string clipboardText = GetFromClipboard();

        // Single-line inputs must never ingest line breaks: drop carriage returns
        // and flatten newlines to spaces.
        {
            std::string sanitized;
            sanitized.reserve(clipboardText.size());
            for (char c : clipboardText) {
                if (c == '\r') continue;
                sanitized += (c == '\n') ? ' ' : c;
            }
            clipboardText = std::move(sanitized);
        }

        if (clipboardText.empty()) return;

        // InsertText() replaces the selection and saves the undo state: one
        // paste, one undo step.
        InsertText(clipboardText);
    }

    void UltraCanvasTextInput::CopyToClipboard(const std::string &textToCopy) {
        // Route to the framework's cross-platform clipboard (X11/Win32/macOS backends).
        SetClipboardText(textToCopy);
    }

    std::string UltraCanvasTextInput::GetFromClipboard() {
        // Route to the framework's cross-platform clipboard (X11/Win32/macOS backends).
        std::string clipboardText;
        GetClipboardText(clipboardText);  // leaves string empty on failure
        return clipboardText;
    }

    float UltraCanvasTextInput::GetCaretXPosition() {
        auto ctx = GetRenderContext();
        // While composing, the caret is in the composition, and that is the
        // caret the scroll keeps in view.
        const size_t caretOffset = GetPaintedCaretOffset();
        if (caretOffset == 0) {
            return static_cast<float>(TextLeft());
        }

        std::string displayText = GetPaintedText();

        // Measure text up to caret (a whole number of characters - measuring a
        // prefix that ends inside a multi-byte character hands the renderer a
        // string that is not UTF-8).
        std::string textUpToCaret = displayText.substr(0, caretOffset);

        // Set text style for measurement
        ctx->SetFontStyle(style.fontStyle);

        float textWidth = ctx->GetTextLineWidth(textUpToCaret);
        return static_cast<float>(TextLeft()) + textWidth;
    }

    float UltraCanvasTextInput::GetCaretYPosition() {
        return static_cast<float>(GetTextLineBox(GetTextArea(), GetRenderContext()).y);
    }

    Rect2Dd UltraCanvasTextInput::GetTextLineBox(const Rect2Dd& area, IRenderContext* ctx) const {
        if (!ctx) {
            // No context to measure with: approximate the font's line box.
            double lineHeight = style.fontStyle.fontSize * 1.2;
            return Rect2Dd(area.x, area.y + (area.height - lineHeight) / 2.0, area.width, lineHeight);
        }
        // Centre the capitals rather than the line box, which holds the
        // ascender and descender space too and so hung the text a shade below
        // the elements beside the field. The height is the font's, not the
        // current text's, so an empty or all-lowercase field measures the same.
        // GetLineBoxHeight, not GetTextLineHeight: the latter is whole pixels,
        // the fraction cut off, and the glyphs are drawn at the full height.
        ctx->SetFontStyle(style.fontStyle);
        double lineHeight = ctx->GetLineBoxHeight(style.fontStyle);
        double top = ctx->TextTopCentredOnCaps(area, style.fontStyle);
        return Rect2Dd(area.x, top, area.width, lineHeight);
    }

    ValidationRule ValidationRule::Required(const std::string &message) {
        return ValidationRule("Required", message, [](const std::string& value) {
            return !value.empty();
        }, true);
    }

    ValidationRule ValidationRule::MinLength(int minLen, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must be at least " + std::to_string(minLen) + " characters" : message;
        // The message says characters, so count characters.
        return ValidationRule("MinLength", msg, [minLen](const std::string& value) {
            return utf8_length(value) >= minLen;
        });
    }

    ValidationRule ValidationRule::MaxLength(int maxLen, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must be no more than " + std::to_string(maxLen) + " characters" : message;
        return ValidationRule("MaxLength", msg, [maxLen](const std::string& value) {
            return utf8_length(value) <= maxLen;
        });
    }

    ValidationRule ValidationRule::Email(const std::string &message) {
        return ValidationRule("Email", message, [](const std::string& value) {
            if (value.empty()) return true;   // only Required says a field must be filled
            std::regex emailRegex(R"([a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,})");
            return std::regex_match(value, emailRegex);
        });
    }

    ValidationRule ValidationRule::Phone(const std::string &message) {
        return ValidationRule("Phone", message, [](const std::string& value) {
            if (value.empty()) return true;   // only Required says a field must be filled
            std::regex phoneRegex(R"(\+?[\d\s\-\(\)\.]{10,})");
            return std::regex_match(value, phoneRegex);
        });
    }

    ValidationRule ValidationRule::Numeric(const std::string &message) {
        return ValidationRule("Numeric", message, [](const std::string& value) {
            if (value.empty()) return true;   // only Required says a field must be filled
            try {
                std::stod(value);   // locale-ok: the user typed this into the field
                return true;
            } catch (...) {
                return false;
            }
        });
    }

    ValidationRule ValidationRule::Range(double min, double max, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must be between " + std::to_string(min) + " and " + std::to_string(max) : message;
        return ValidationRule("Range", msg, [min, max](const std::string& value) {
            if (value.empty()) return true;   // only Required says a field must be filled
            try {
                double val = std::stod(value);   // locale-ok: the user typed this into the field
                return val >= min && val <= max;
            } catch (...) {
                return false;
            }
        });
    }

    ValidationRule ValidationRule::Pattern(const std::string &pattern, const std::string &message) {
        return ValidationRule("Pattern", message, [pattern](const std::string& value) {
            if (value.empty()) return true;   // only Required says a field must be filled
            try {
                std::regex regex(pattern);
                return std::regex_match(value, regex);
            } catch (...) {
                return false;
            }
        });
    }

    ValidationRule ValidationRule::RequireUppercase(int minCount, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must contain at least " + std::to_string(minCount) + " uppercase letter" + (minCount > 1 ? "s" : "") : message;
        return ValidationRule("RequireUppercase", msg, [minCount](const std::string& value) {
            int count = 0;
            for (char c : value) {
                if (c >= 'A' && c <= 'Z') count++;
                if (count >= minCount) return true;
            }
            return false;
        });
    }

    ValidationRule ValidationRule::RequireLowercase(int minCount, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must contain at least " + std::to_string(minCount) + " lowercase letter" + (minCount > 1 ? "s" : "") : message;
        return ValidationRule("RequireLowercase", msg, [minCount](const std::string& value) {
            int count = 0;
            for (char c : value) {
                if (c >= 'a' && c <= 'z') count++;
                if (count >= minCount) return true;
            }
            return false;
        });
    }

    ValidationRule ValidationRule::RequireDigit(int minCount, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must contain at least " + std::to_string(minCount) + " digit" + (minCount > 1 ? "s" : "") : message;
        return ValidationRule("RequireDigit", msg, [minCount](const std::string& value) {
            int count = 0;
            for (char c : value) {
                if (c >= '0' && c <= '9') count++;
                if (count >= minCount) return true;
            }
            return false;
        });
    }

    ValidationRule ValidationRule::RequireSpecialChar(int minCount, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must contain at least " + std::to_string(minCount) + " special character" + (minCount > 1 ? "s" : "") : message;
        return ValidationRule("RequireSpecialChar", msg, [minCount](const std::string& value) {
            const std::string specialChars = "!@#$%^&*()_+-=[]{}|;:,.<>?/~`'\"\\";
            int count = 0;
            for (char c : value) {
                if (specialChars.find(c) != std::string::npos) count++;
                if (count >= minCount) return true;
            }
            return false;
        });
    }

    ValidationRule ValidationRule::NoRepeatingChars(int maxRepeat, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must not contain more than " + std::to_string(maxRepeat) + " repeating characters" : message;
        return ValidationRule("NoRepeatingChars", msg, [maxRepeat](const std::string& value) {
            if (value.empty()) return true;

            int count = 1;
            char prevChar = value[0];
            for (size_t i = 1; i < value.length(); i++) {
                if (value[i] == prevChar) {
                    count++;
                    if (count > maxRepeat) return false;
                } else {
                    count = 1;
                    prevChar = value[i];
                }
            }
            return true;
        });
    }

    ValidationRule ValidationRule::NoSequentialChars(int maxSequence, const std::string &message) {
        std::string msg = message.empty() ?
                          "Must not contain more than " + std::to_string(maxSequence) + " sequential characters" : message;
        return ValidationRule("NoSequentialChars", msg, [maxSequence](const std::string& value) {
            if (value.length() < 2) return true;

            int ascCount = 1;
            int descCount = 1;

            for (size_t i = 1; i < value.length(); i++) {
                // Check ascending sequence
                if (value[i] == value[i-1] + 1) {
                    ascCount++;
                    if (ascCount > maxSequence) return false;
                    descCount = 1;
                }
                    // Check descending sequence
                else if (value[i] == value[i-1] - 1) {
                    descCount++;
                    if (descCount > maxSequence) return false;
                    ascCount = 1;
                }
                else {
                    ascCount = 1;
                    descCount = 1;
                }
            }
            return true;
        });
    }

    ValidationRule ValidationRule::NoCommonPasswords(const std::string &message) {
        return ValidationRule("NoCommonPasswords", message, [](const std::string& value) {
            // List of most common passwords (expandable)
            static const std::vector<std::string> commonPasswords = {
                    "password", "123456", "123456789", "12345678", "12345", "1234567",
                    "password1", "qwerty", "abc123", "111111", "123123", "admin",
                    "letmein", "welcome", "monkey", "dragon", "master", "sunshine",
                    "princess", "football", "iloveyou", "123321", "starwars", "654321"
            };

            // Convert to lowercase for comparison
            std::string lowerValue = value;
            std::transform(lowerValue.begin(), lowerValue.end(), lowerValue.begin(), ::tolower);

            for (const auto& common : commonPasswords) {
                if (lowerValue == common) return false;
            }
            return true;
        });
    }

    ValidationRule
    ValidationRule::NoUserInfo(const std::string &username, const std::string &email, const std::string &message) {
        std::string msg = message.empty() ?
                          "Password must not contain username or email" : message;
        return ValidationRule("NoUserInfo", msg, [username, email](const std::string& value) {
            // Convert all to lowercase for comparison
            std::string lowerValue = value;
            std::string lowerUsername = username;
            std::string lowerEmail = email;

            std::transform(lowerValue.begin(), lowerValue.end(), lowerValue.begin(), ::tolower);
            std::transform(lowerUsername.begin(), lowerUsername.end(), lowerUsername.begin(), ::tolower);
            std::transform(lowerEmail.begin(), lowerEmail.end(), lowerEmail.begin(), ::tolower);

            // Check if password contains username
            if (!lowerUsername.empty() && lowerValue.find(lowerUsername) != std::string::npos) {
                return false;
            }

            // Check if password contains email (or email prefix)
            if (!lowerEmail.empty()) {
                size_t atPos = lowerEmail.find('@');
                std::string emailPrefix = (atPos != std::string::npos) ? lowerEmail.substr(0, atPos) : lowerEmail;
                if (lowerValue.find(emailPrefix) != std::string::npos) {
                    return false;
                }
            }

            return true;
        });
    }

    float ValidationRule::CalculatePasswordStrength(const std::string &password) {
        if (password.empty()) return 0.0f;

        float strength = 0.0f;

        // Length score (0-30 points)
        int length = password.length();
        if (length >= 6) strength += 10.0f;
        if (length >= 8) strength += 10.0f;
        if (length >= 12) strength += 10.0f;
        if (length >= 16) strength += 10.0f;

        // Character variety (0-40 points)
        bool hasUpper = false, hasLower = false, hasDigit = false, hasSpecial = false;
        for (char c : password) {
            if (c >= 'A' && c <= 'Z') hasUpper = true;
            if (c >= 'a' && c <= 'z') hasLower = true;
            if (c >= '0' && c <= '9') hasDigit = true;
            if (!isalnum(c)) hasSpecial = true;
        }
        if (hasUpper) strength += 15.0f;
        if (hasLower) strength += 10.0f;
        if (hasDigit) strength += 10.0f;
        if (hasSpecial) strength += 15.0f;

        // Pattern complexity (0-30 points)
        // Check for repeating characters
        bool hasRepeats = false;
        for (size_t i = 1; i < password.length(); i++) {
            if (password[i] == password[i-1]) {
                hasRepeats = true;
                break;
            }
        }
        if (!hasRepeats) strength += 10.0f;

        // Check for sequential characters
        bool hasSequential = false;
        for (size_t i = 1; i < password.length(); i++) {
            if (password[i] == password[i-1] + 1 || password[i] == password[i-1] - 1) {
                hasSequential = true;
                break;
            }
        }
        if (!hasSequential) strength += 10.0f;

        // Unique character ratio
//        std::unordered_set<char> uniqueChars(password.begin(), password.end());
//        float uniqueRatio = static_cast<float>(uniqueChars.size()) / password.length();
//        if (uniqueRatio > 0.7f) strength += 10.0f;

        // Clamp to 0-100
        return std::min(100.0f, std::max(0.0f, strength));
    }

    std::string ValidationRule::GetPasswordStrengthLevel(float strength) {
        if (strength < 20.0f) return "Very Weak";
        if (strength < 40.0f) return "Weak";
        if (strength < 60.0f) return "Fair";
        if (strength < 80.0f) return "Good";
        if (strength < 95.0f) return "Strong";
        return "Very Strong";
    }

    Color ValidationRule::GetPasswordStrengthColor(float strength) {
        if (strength < 20.0f) return Color(220, 53, 69);   // Red
        if (strength < 40.0f) return Color(255, 107, 0);   // Dark Orange
        if (strength < 60.0f) return Color(255, 193, 7);   // Yellow
        if (strength < 80.0f) return Color(163, 203, 56);  // Lime
        if (strength < 95.0f) return Color(40, 167, 69);   // Green
        return Color(25, 135, 84);                          // Dark Green
    }

    TextInputStyle TextInputStyle::FromTheme(const UltraCanvasTheme& theme, const TextInputStyle& base) {
        TextInputStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontStyle.fontFamily = body.fontFamily;
        s.fontStyle.fontSize = body.fontSize;
        s.backgroundColor = r.well;
        s.borderColor = r.lineStrong;
        s.focusBorderColor = r.focus;
        s.textColor = r.ink;
        s.placeholderColor = r.inkFaint;
        s.selectionColor = r.accent.WithAlpha(100);
        s.caretColor = r.ink;
        s.disabledBackgroundColor = r.panel;
        s.disabledBorderColor = r.line;
        s.disabledTextColor = r.inkFaint;
        s.validBorderColor = r.lineStrong;
        s.invalidBorderColor = r.danger;
        return s;
    }
}

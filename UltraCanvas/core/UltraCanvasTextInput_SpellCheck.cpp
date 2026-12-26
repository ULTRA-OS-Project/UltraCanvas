// core/UltraCanvasTextInput_SpellCheck.cpp
// Spelling in UltraCanvasTextInput: the marks, the menu of a misspelled word
// and the word corrected as it is typed. The checking itself is the shared
// service's (UltraCanvasSpellChecker), on its own thread.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
//
// The text is handed to the checker when the field is painted, not where it is
// changed: every change ends in a repaint, and a field that is not on screen
// costs nothing.

#include "UltraCanvasTextInput.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasEditMenu.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasUtilsUtf8.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

    struct UltraCanvasTextInput::Spelling {
        std::vector<SpellError> errors;
        std::string errorsText;              // the text their offsets are of
        std::string queuedText;              // the text of the check last asked for
        uint64_t pendingJob = 0;
        uint64_t generation = 0;             // the dictionary's, at that check
        // Where OpenSpellSuggestions opened the menu last, and with the caret
        // where: pressed again there, it goes on to the word before.
        size_t lastErrorByte = std::string::npos;
        size_t lastCaret = std::string::npos;
    };

    namespace {
        uint64_t ContextOf(const UltraCanvasTextInput* input) { return reinterpret_cast<uint64_t>(input); }
    }

    // ===== THE CHECK =====

    bool UltraCanvasTextInput::HoldsWords() const {
        if (passwordMode || displayText != text) return false;
        return inputType == TextInputType::Text || inputType == TextInputType::Search || inputType == TextInputType::Custom;
    }

    void UltraCanvasTextInput::SetSpellCheckEnabled(bool enabled) {
        if (spellCheckEnabled == enabled) return;
        spellCheckEnabled = enabled;
        UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
        // Only where it has never run: one the user has switched off stays off.
        if (enabled && !service.IsInitialized()) service.MakeReady();
        if (!enabled) DropSpelling();
        RequestRedraw();
    }

    void UltraCanvasTextInput::RunSpellCheck() {
        if (spelling) spelling->pendingJob = 0;
        RequestRedraw();
    }

    void UltraCanvasTextInput::DropSpelling() {
        if (!spelling) return;
        UltraCanvasSpellChecker::Instance().CancelContext(ContextOf(this));
        spelling.reset();
    }

    const std::vector<SpellError>& UltraCanvasTextInput::GetSpellErrors() const {
        static const std::vector<SpellError> none;
        return spelling ? spelling->errors : none;
    }

    // Until the next result is there the marks are carried across the edit, so
    // they do not blink off at each key.
    void UltraCanvasTextInput::MoveSpellErrors() {
        if (!spelling || spelling->errorsText == text) return;
        SpellCheckText::RebaseErrors(spelling->errors, spelling->errorsText, text);
        spelling->errorsText = text;
        spelling->lastErrorByte = std::string::npos;   // other text, other words to go through
    }

    void UltraCanvasTextInput::RefreshSpelling() {
        UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
        if (!IsSpellChecked() || !service.IsEnabled()) {
            DropSpelling();
            return;
        }
        if (!spelling) {
            spelling = std::make_shared<Spelling>();
            // A result is taken over while painting, so one that arrives asks
            // for that. The notifier runs on the checker's thread and may
            // outlive the field, which is looked at on the UI thread only.
            service.SetContextNotifier(ContextOf(this), [this, state = std::weak_ptr<Spelling>(spelling)]() {
                auto* app = UltraCanvasApplication::GetInstance();
                if (!app) return;
                app->PostToUIThread([this, state]() {
                    if (!state.expired()) RequestRedraw();
                });
            });
        }
        MoveSpellErrors();

        const uint64_t generation = service.GetDictionaryGeneration();
        if (spelling->pendingJob == 0 || spelling->queuedText != text || spelling->generation != generation) {
            SpellCheckOptions options;
            if (onPrepareSpellCheck) onPrepareSpellCheck(options, text);
            spelling->queuedText = text;
            spelling->generation = generation;
            spelling->pendingJob = service.QueueCheckText(ContextOf(this), text, options);
        }

        // An older check's result is about a text that is gone.
        SpellCheckResult fresh;
        if (service.TryTakeResult(ContextOf(this), fresh) && fresh.jobId == spelling->pendingJob) {
            spelling->errors = std::move(fresh.errors);
        }
    }

    // ===== REPLACING A WORD =====

    bool UltraCanvasTextInput::ReplaceSpelledText(size_t startByte, size_t byteLength, const std::string& replacement,
                                                  const std::string& autoCorrected) {
        if (maxLength > 0 && utf8_length(text) - utf8_length(text.substr(startByte, byteLength)) +
                                 utf8_length(replacement) > maxLength) return false;
        SaveState();
        undoStack.back().autoCorrected = autoCorrected;
        text.replace(startByte, byteLength, replacement);
        // The caret stays where it was in the text, or goes behind the word it was in.
        if (caretPosition >= startByte + byteLength) caretPosition = caretPosition - byteLength + replacement.size();
        else if (caretPosition > startByte) caretPosition = startByte + replacement.size();
        ClearSelection();
        UpdateDisplayText();
        UpdateScrollOffset();
        if (validateOnChange) Validate();
        TextChanged();
        return true;
    }

    bool UltraCanvasTextInput::ApplySpellSuggestion(const SpellError& error, const std::string& replacement) {
        if (readOnly || error.byteLength == 0 || error.startByte > text.size() ||
            text.compare(error.startByte, error.byteLength, error.word) != 0) return false;
        return ReplaceSpelledText(error.startByte, error.byteLength, replacement, std::string());
    }

    void UltraCanvasTextInput::CorrectCompletedWord() {
        if (!autoCorrectEnabled || hasSelection || !IsSpellChecked()) return;
        UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
        SpellCheckText::WordSpan word;
        if (!service.IsAutoCorrectEnabled() || !service.FindWordToCorrect(text, caretPosition, word)) return;
        if (!spelling) RefreshSpelling();   // typed before the first paint
        if (!spelling) return;

        SpellCheckOptions options;
        if (onPrepareSpellCheck) onPrepareSpellCheck(options, text);
        service.QueueAutoCorrection(ContextOf(this), text, caretPosition, options,
            [this, state = std::weak_ptr<Spelling>(spelling)](const SpellAutoCorrection& correction) {
                auto* app = UltraCanvasApplication::GetInstance();
                if (!app) return;
                app->PostToUIThread([this, state, correction]() {
                    if (!state.expired()) ApplyAutoCorrection(correction);
                });
            });
    }

    void UltraCanvasTextInput::ApplyAutoCorrection(const SpellAutoCorrection& correction) {
        if (!autoCorrectEnabled || !IsSpellChecked() || !UltraCanvasSpellChecker::Instance().IsAutoCorrectEnabled()) return;
        // Typing went on meanwhile. A selection would be lost with the edit, a
        // composition stands in the text, and a field that was left has been read.
        if (hasSelection || !preeditText.empty() || !IsFocused()) return;
        SpellError word = correction.error;
        if (!SpellCheckText::RelocateError(word, correction.text, text)) return;
        // The user has gone back to the word: it is theirs to finish.
        if (caretPosition >= word.startByte && caretPosition <= word.startByte + word.byteLength) return;
        ReplaceSpelledText(word.startByte, word.byteLength, correction.correction, word.word);
    }

    // ===== THE MENU =====

    const SpellError* UltraCanvasTextInput::GetSpellErrorAtPosition(int x, int y) {
        if (!spelling || !IsSpellChecked() || !GetLocalBounds().Contains(Point2Di(x, y))) return nullptr;
        MoveSpellErrors();
        for (const SpellError& error : spelling->errors) {
            // By the word's place, not the character nearest to the point: a
            // press behind the text is not one on its last word.
            if (x >= GetTextPositionBounds(error.startByte).x &&
                x < GetTextPositionBounds(error.startByte + error.byteLength).x) return &error;
        }
        return nullptr;
    }

    bool UltraCanvasTextInput::ShowSpellingMenu(const SpellError& error, const UCEvent& event) {
        // The field owns the menu, which may outlive it.
        const std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
        return ShowEditMenu(*this, event, editMenu, UltraCanvasSpellChecker::BuildCorrectionMenuItems(
            error,
            [weakSelf](const SpellError& replaced, const std::string& replacement) {
                if (auto self = weakSelf.lock()) {
                    static_cast<UltraCanvasTextInput&>(*self).ApplySpellSuggestion(replaced, replacement);
                }
            },
            [weakSelf]() {
                if (auto self = weakSelf.lock()) static_cast<UltraCanvasTextInput&>(*self).RunSpellCheck();
            }));
    }

    bool UltraCanvasTextInput::OpenSpellSuggestions() {
        UltraCanvasWindowBase* window = GetWindow();
        if (!window || !spelling || !IsSpellChecked()) return false;
        MoveSpellErrors();
        const bool again = spelling->lastErrorByte != std::string::npos && spelling->lastCaret == caretPosition;
        const SpellError* found = again ? SpellCheckText::FindPreviousError(spelling->errors, spelling->lastErrorByte)
                                        : SpellCheckText::FindErrorNearCaret(spelling->errors, caretPosition);
        if (!found) return false;
        const SpellError error = *found;
        spelling->lastErrorByte = error.startByte;
        spelling->lastCaret = caretPosition;

        // A word scrolled out of the field is brought into view; the caret stays.
        const Rect2Di area = GetTextArea();
        Rect2Df word = GetTextPositionBounds(error.startByte);
        word.width = GetTextPositionBounds(error.startByte + error.byteLength).x - word.x;
        float shift = std::max(0.0f, word.x + word.width - static_cast<float>(area.x + area.width));
        if (word.x - shift < static_cast<float>(area.x)) shift = word.x - static_cast<float>(area.x);
        scrollOffset += static_cast<int>(shift);
        word.x -= static_cast<float>(static_cast<int>(shift));
        RequestRedraw();

        // Low on the word: the menu opens below that point.
        const Rect2Di subject(static_cast<int>(word.x) + 1, static_cast<int>(word.y),
                              static_cast<int>(word.width), static_cast<int>(word.height));
        const Point2Di position(subject.x, subject.y + subject.height - 1);
        const UCEvent click = UltraCanvasMenu::ContextMenuEventAt(*this, position);
        if (!(onRightClick && onRightClick(click)) && !ShowSpellingMenu(error, click)) return false;
        UltraCanvasMenu::HighlightFirstItemOf(
            *window, Rect2Di(click.pointerWindow.x, click.pointerWindow.y - position.y + subject.y,
                             subject.width, subject.height));
        return true;
    }

} // namespace UltraCanvas

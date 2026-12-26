// core/UltraCanvasTextArea_SpellCheck.cpp
// Spell check integration and character-range geometry for UltraCanvasTextArea
// Version: 1.4.1 - the menu offers the word together with its neighbour (BuildCorrectionMenuItems)
// Version: 1.4.0 - the words of the user's replacement list (FindWordToCorrect)
// Version: 1.3.0 - the word just typed is corrected (RequestAutoCorrection); the suggestions
//                  and the context menu opened by a key (OpenSpellSuggestions,
//                  OpenContextMenuAtCaret); a correction keeps the caret and the view
// Version: 1.2.0 - marks are moved across an edit instead of dropped (no more
//                  flicker below the caret); stale results are discarded by job
//                  id; onSpellLanguageSuggested relays automatic detection
// Version: 1.1.1
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
//
// Split out of UltraCanvasTextArea.cpp for the same reason as the _Markdown and
// _Hex units: the component is large and these concerns are self-contained.
//
// COORDINATE SYSTEMS IN PLAY
//   document byte   - offset into textContent, which is the verbatim
//                     concatenation of every entry of `lines`
//   line / column   - LineColumnIndex: index into `lines`, plus a codepoint
//                     column within that entry (source coordinates)
//   visible cp      - codepoint index into a line layout's rendered text, with
//                     markdown block prefixes and inline markup stripped
//   screen pixels   - what GetCharacterRangeBounds returns
//
// `lines` is sharded: a very long logical line is split across several entries
// (see utf8_split_lines_sharded), so SpellError::lineIndex - which simply
// counts newlines in the checked text - is NOT an index into `lines`. Every
// mapping here starts from the byte offset, which is always exact.

#include "UltraCanvasTextArea.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraCanvasDebug.h"

#include <algorithm>

namespace UltraCanvas {

// ===================================================================
// DOCUMENT BYTE OFFSET <-> LINE/COLUMN
// ===================================================================

bool UltraCanvasTextArea::ByteOffsetToLineColumn(size_t byteOffset, LineColumnIndex& out) const {
    size_t consumed = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        const size_t lineBytes = lines[i].size();
        // The final line is inclusive of its end so an offset pointing just
        // past the last character still resolves.
        const bool isLastLine = (i + 1 == lines.size());
        if (byteOffset < consumed + lineBytes || (isLastLine && byteOffset <= consumed + lineBytes)) {
            out.lineIndex = static_cast<int>(i);
            out.columnIndex = utf8_byte_to_cp(lines[i], byteOffset - consumed);
            return true;
        }
        consumed += lineBytes;
    }
    return false;
}

bool UltraCanvasTextArea::LineColumnToByteOffset(const LineColumnIndex& idx, size_t& out) const {
    if (idx.lineIndex < 0 || idx.lineIndex >= static_cast<int>(lines.size())) return false;

    size_t consumed = 0;
    for (int i = 0; i < idx.lineIndex; ++i) {
        consumed += lines[i].size();
    }
    out = consumed + utf8_cp_to_byte(lines[idx.lineIndex], idx.columnIndex);
    return true;
}

// ===================================================================
// CHARACTER RANGE -> SCREEN RECTANGLES
// ===================================================================

std::vector<Rect2Df> UltraCanvasTextArea::GetCharacterRangeBounds(size_t startByte,
                                                                  size_t byteLength) {
    std::vector<Rect2Df> bounds;
    if (byteLength == 0 || lines.empty()) return bounds;
    if (editingMode == TextAreaEditingMode::Hex) return bounds;

    LineColumnIndex startPos;
    LineColumnIndex endPos;
    if (!ByteOffsetToLineColumn(startByte, startPos)) return bounds;
    if (!ByteOffsetToLineColumn(startByte + byteLength, endPos)) return bounds;

    const int viewportTop = static_cast<int>(verticalScrollOffset);
    const int viewportBottom = viewportTop + static_cast<int>(visibleTextArea.height);

    for (int lineIndex = startPos.lineIndex; lineIndex <= endPos.lineIndex; ++lineIndex) {
        if (lineIndex < 0 || lineIndex >= static_cast<int>(lines.size())) break;

        LineLayoutBase* line = GetActualLineLayout(lineIndex);
        if (!line || !line->layout) continue;

        // Skip lines outside the viewport rather than measuring them.
        const int lineTop = static_cast<int>(line->bounds.y);
        const int lineBottom = lineTop + static_cast<int>(line->bounds.height);
        if (lineBottom < viewportTop || lineTop > viewportBottom) continue;

        const int lineCpCount = GetLineVisibleLength(lineIndex);
        const int sourceStartCp = (lineIndex == startPos.lineIndex) ? startPos.columnIndex : 0;
        const int sourceEndCp   = (lineIndex == endPos.lineIndex) ? endPos.columnIndex : lineCpCount;
        if (sourceEndCp <= sourceStartCp) continue;

        AppendLineRangeBounds(line, sourceStartCp, sourceEndCp, bounds);
    }

    return bounds;
}

// Emits one rectangle per visual line the [startCp, endCp) source range covers
// within a single line layout. Split on the layout's own line ranges so a soft
// wrap produces two rectangles rather than one spanning backwards.
void UltraCanvasTextArea::AppendLineRangeBounds(LineLayoutBase* line,
                                                int sourceStartCp,
                                                int sourceEndCp,
                                                std::vector<Rect2Df>& outBounds) {
    if (!line || !line->layout) return;

    const std::string layoutText = line->layout->GetText();
    const int layoutCpCount = utf8_length(layoutText);

    // Markdown lines render markup-stripped text, so the source columns must be
    // translated through the line's cpMap before they mean anything to the
    // layout. Snapping outward keeps a partially-hidden word fully covered.
    int visibleStartCp = SourceCpToVisibleCp(line->cpMap, sourceStartCp, /*snapForward=*/true);
    int visibleEndCp   = SourceCpToVisibleCp(line->cpMap, sourceEndCp,   /*snapForward=*/false);
    visibleStartCp = std::max(0, std::min(visibleStartCp, layoutCpCount));
    visibleEndCp   = std::max(0, std::min(visibleEndCp, layoutCpCount));
    if (visibleEndCp <= visibleStartCp) return;

    const int rangeStartByte = static_cast<int>(utf8_cp_to_byte(layoutText, visibleStartCp));
    const int rangeEndByte   = static_cast<int>(utf8_cp_to_byte(layoutText, visibleEndCp));

    // Element-space origin of this layout, scroll already applied - the same
    // expression LineColumnToCursorPos uses, so marks land on the glyphs.
    const float originX = visibleTextArea.x + line->bounds.x + line->layoutShift.x
                          - horizontalScrollOffset;
    const float originY = visibleTextArea.y + line->bounds.y + line->layoutShift.y
                          - verticalScrollOffset;

    auto emit = [&](int fromByte, int toByte) {
        if (toByte <= fromByte) return;
        const Rect2Di from = line->layout->GetCursorPos(fromByte).strongPos;
        const Rect2Di to   = line->layout->GetCursorPos(toByte).strongPos;

        Rect2Df rect;
        rect.x = originX + static_cast<float>(std::min(from.x, to.x));
        rect.y = originY + static_cast<float>(from.y);
        rect.width = static_cast<float>(std::abs(to.x - from.x));
        rect.height = static_cast<float>(from.height > 0 ? from.height : to.height);
        if (rect.width > 0.0f && rect.height > 0.0f) outBounds.push_back(rect);
    };

    const std::vector<LayoutLineRange> visualLines = line->layout->GetLineByteRanges();
    if (visualLines.size() <= 1) {
        emit(rangeStartByte, rangeEndByte);
        return;
    }

    for (const LayoutLineRange& visual : visualLines) {
        const int visualStart = visual.startByte;
        const int visualEnd = visual.startByte + visual.lengthBytes;
        const int clippedStart = std::max(rangeStartByte, visualStart);
        const int clippedEnd = std::min(rangeEndByte, visualEnd);
        if (clippedEnd > clippedStart) emit(clippedStart, clippedEnd);
    }
}

// ===================================================================
// RANGE REPLACEMENT
// ===================================================================

bool UltraCanvasTextArea::ReplaceTextRange(size_t startByte, size_t byteLength,
                                           const std::string& replacement) {
    if (isReadOnly) return false;
    if (byteLength == 0 && replacement.empty()) return false;

    LineColumnIndex from;
    LineColumnIndex to;
    if (!ByteOffsetToLineColumn(startByte, from)) return false;
    if (!ByteOffsetToLineColumn(startByte + byteLength, to)) return false;

    // One undo step, the deletion and the insertion together.
    EditStep step(*this, TextEditKind::Replace,
                  startByte < textContent.size() ? textContent.substr(startByte, byteLength) : std::string(),
                  replacement);
    // Before the range is selected: undoing gives back the text as it was, not
    // with the word selected for the next key to replace.
    SaveState();

    // Reuse the selection path so the edit is undoable, reshards correctly and
    // raises onTextChanged exactly like a typed edit.
    //
    // A zero-length range is a pure insertion: HasSelection() is false for an
    // empty span, so DeleteSelection() would return without moving the caret
    // and InsertText would put the text wherever the caret happened to be.
    if (byteLength == 0) {
        selectionStart = LineColumnIndex::INVALID;
        selectionEnd = LineColumnIndex::INVALID;
        SetCursorPosition(from);
    } else {
        selectionStart = from;
        selectionEnd = to;
        DeleteSelection();
    }

    if (!replacement.empty()) {
        InsertText(replacement);
    }
    return true;
}

// ===================================================================
// SPELL CHECK
// ===================================================================

void UltraCanvasTextArea::SetSpellCheckEnabled(bool enabled) {
    if (spellCheckEnabled == enabled) return;
    spellCheckEnabled = enabled;

    if (spellContextId == 0) {
        spellContextId = reinterpret_cast<uint64_t>(this);
    }

    if (enabled) {
        RegisterSpellResultNotifier();
        QueueSpellCheck();
    } else {
        UltraCanvasSpellChecker::Instance().CancelContext(spellContextId);
        spellErrors.clear();
        std::string().swap(spellErrorsText);
        spellPendingJobId = 0;
        RequestRedraw();
    }
}

// Results are drained while rendering, so a check that finishes after the
// edit's repaint would sit undelivered until something else redrew the element.
// This asks for that frame.
//
// The notifier runs on the worker thread and can outlive this element, so it
// marshals to the UI thread and both hops are guarded by a liveness flag the
// destructor clears - the same pattern UltraCanvasAlbum uses for its poster
// worker.
void UltraCanvasTextArea::RegisterSpellResultNotifier() {
    if (spellContextId == 0) {
        spellContextId = reinterpret_cast<uint64_t>(this);
    }

    std::shared_ptr<std::atomic<bool>> alive = spellAlive;
    UltraCanvasTextArea* self = this;

    UltraCanvasSpellChecker::Instance().SetContextNotifier(spellContextId,
        [self, alive]() {
            if (!alive->load()) return;
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            app->PostToUIThread([self, alive]() {
                if (!alive->load()) return;   // element destroyed meanwhile
                self->RequestRedraw();
            });
        });
}

void UltraCanvasTextArea::SetSpellCheckOptions(const SpellCheckOptions& options) {
    spellOptions = options;
    QueueSpellCheck();
}

void UltraCanvasTextArea::RunSpellCheck() {
    QueueSpellCheck();
}

void UltraCanvasTextArea::QueueSpellCheck() {
    if (!spellCheckEnabled) return;
    lastSuggestionByte = std::string::npos;   // other text, other words to go through

    // First, whether or not a check can be queued: the marks on hand are drawn
    // against the current text either way.
    RebaseSpellErrors();

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (!service.IsEnabled()) {
        spellPendingJobId = 0;
        return;
    }

    if (spellContextId == 0) {
        spellContextId = reinterpret_cast<uint64_t>(this);
    }

    // Options that depend on the text itself - shouldSkipRange above all - have
    // to be rebuilt from the text this check will actually run on, so the host
    // gets a copy to fill in rather than the stored options being mutated.
    SpellCheckOptions options = spellOptions;
    if (onPrepareSpellCheck) {
        onPrepareSpellCheck(options, textContent);
    }

    // Queuing replaces any job still pending for this element, so holding a key
    // down builds no backlog.
    spellPendingJobId = service.QueueCheckText(spellContextId, textContent, options);
}

// The errors on hand describe spellErrorsText. Until the next result arrives
// they are painted against textContent, so they are carried across the edit
// that separates the two (SpellCheckText::RebaseErrors: the marks after it
// move, the ones it touched go).
//
// Dropping every mark whose bytes no longer matched, as this did up to 1.1.1,
// removed all of them below the caret at each keystroke: the squiggles in the
// rest of the document blinked off and back on with every letter typed.
void UltraCanvasTextArea::RebaseSpellErrors() {
    if (spellErrors.empty()) {
        std::string().swap(spellErrorsText);
        return;
    }
    if (spellErrorsText == textContent) return;

    const bool dropped = SpellCheckText::RebaseErrors(spellErrors, spellErrorsText, textContent);
    if (spellErrors.empty()) {
        std::string().swap(spellErrorsText);
    } else {
        spellErrorsText = textContent;
    }
    if (dropped) RequestRedraw();
}

const SpellError* UltraCanvasTextArea::GetSpellErrorAtPosition(int x, int y) {
    if (!spellCheckEnabled || spellErrors.empty()) return nullptr;

    const LineColumnIndex hit = PosToLineColumn({x, y});
    if (!hit.IsValid()) return nullptr;

    size_t byteOffset = 0;
    if (!LineColumnToByteOffset(hit, byteOffset)) return nullptr;

    return SpellCheckText::FindErrorAtByteOffset(spellErrors, byteOffset);
}

bool UltraCanvasTextArea::ApplySpellSuggestion(const SpellError& error,
                                               const std::string& replacement) {
    // The error refers to the text as it was when the check ran. Copy the span
    // out before replacing: `error` may point into spellErrors, which
    // ReplaceTextRange invalidates by way of the text-changed path.
    const size_t startByte = error.startByte;
    const size_t byteLength = error.byteLength;

    if (!ReplaceKeepingCaret(startByte, byteLength, replacement)) return false;
    QueueSpellCheck();
    return true;
}

size_t UltraCanvasTextArea::CaretByteOffset() const {
    size_t byteOffset = 0;
    return LineColumnToByteOffset(cursorPosition, byteOffset) ? byteOffset : std::string::npos;
}

bool UltraCanvasTextArea::ReplaceKeepingCaret(size_t startByte, size_t byteLength,
                                              const std::string& replacement) {
    const size_t caret = CaretByteOffset();
    const float scrollY = verticalScrollOffset;
    const float scrollX = horizontalScrollOffset;
    if (!ReplaceTextRange(startByte, byteLength, replacement)) return false;

    // It leaves the caret behind the replacement, and the view there with it:
    // right for a caret that was in the word, not for one further on.
    if (caret == std::string::npos || (caret > startByte && caret < startByte + byteLength)) return true;
    const size_t back = caret <= startByte ? caret : caret - byteLength + replacement.size();
    LineColumnIndex position;
    if (ByteOffsetToLineColumn(back, position)) {
        SetCursorPosition(position);
        verticalScrollOffset = scrollY;
        horizontalScrollOffset = scrollX;
        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
    }
    return true;
}

// ----- Correcting the word just typed -----

void UltraCanvasTextArea::RequestAutoCorrection(size_t caretByte) {
    if (!spellCheckEnabled || !autoCorrectEnabled || isReadOnly) return;
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (!service.IsAutoCorrectEnabled()) return;

    // Asked here as well as by the service: most keys complete no word, and
    // the host's options may take a pass over the whole text.
    SpellCheckText::WordSpan word;
    if (!service.FindWordToCorrect(textContent, caretByte, word)) return;

    if (spellContextId == 0) spellContextId = reinterpret_cast<uint64_t>(this);
    SpellCheckOptions options = spellOptions;
    if (onPrepareSpellCheck) onPrepareSpellCheck(options, textContent);

    // The answer comes on the worker thread and may outlive this element: the
    // same two guarded hops as RegisterSpellResultNotifier.
    std::shared_ptr<std::atomic<bool>> alive = spellAlive;
    service.QueueAutoCorrection(spellContextId, textContent, caretByte, options,
        [this, alive](const SpellAutoCorrection& correction) {
            if (!alive->load()) return;
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            app->PostToUIThread([this, alive, correction]() {
                if (alive->load()) ApplyAutoCorrection(correction);
            });
        });
}

void UltraCanvasTextArea::ApplyAutoCorrection(const SpellAutoCorrection& correction) {
    if (!spellCheckEnabled || !autoCorrectEnabled || isReadOnly || displayOnly ||
        editingMode == TextAreaEditingMode::Hex) return;
    if (!UltraCanvasSpellChecker::Instance().IsAutoCorrectEnabled()) return;
    // Typing went on meanwhile. A selection would be lost with the edit, and
    // an input method's composition with the caret's line.
    if (HasSelection() || !preeditText.empty() || editStepDepth > 0) return;

    SpellError word = correction.error;
    if (!SpellCheckText::RelocateError(word, correction.text, textContent)) return;
    // The user has gone back to the word: it is theirs to finish.
    const size_t caret = CaretByteOffset();
    if (caret == std::string::npos ||
        (caret >= word.startByte && caret <= word.startByte + word.byteLength)) return;

    const size_t steps = undoStack.size();
    if (!ReplaceKeepingCaret(word.startByte, word.byteLength, correction.correction)) return;
    if (!undoStack.empty() && (undoStack.size() > steps || steps == maxUndoStackSize)) {
        undoStack.back().autoCorrected = true;   // so that undoing it is understood
    }
    EnsureCursorVisible();   // a longer word may have pushed it over the edge
}

// ----- The context menu from the keyboard -----

bool UltraCanvasTextArea::ShowSpellError(const SpellError& error, Rect2Di& outWord) {
    LineColumnIndex position;
    if (!ByteOffsetToLineColumn(error.startByte, position)) return false;

    // The view moves to the word as it would to the caret; the caret stays.
    const LineColumnIndex caret = cursorPosition;
    cursorPosition = position;
    EnsureCursorVisible();
    cursorPosition = caret;

    const std::vector<Rect2Df> bounds = GetCharacterRangeBounds(error.startByte, error.byteLength);
    if (bounds.empty()) return false;
    const Rect2Df& word = bounds.front();
    outWord = Rect2Di(static_cast<int>(word.x) + 1, static_cast<int>(word.y),
                      static_cast<int>(word.width), static_cast<int>(word.height));
    return true;
}

bool UltraCanvasTextArea::OpenContextMenuFor(const Rect2Di& subject) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return false;
    // Still on it, for the hit test, and as low as that allows: the menu opens
    // below.
    const Point2Di position(subject.x, subject.y + subject.height - 1);
    const UCEvent click = UltraCanvasMenu::ContextMenuEventAt(*this, position);
    const bool opened = (onContextMenu && onContextMenu(click)) ||
                        ShowSpellSuggestionMenu(click) ||
                        ShowReadOnlyContextMenu(click) ||
                        ShowEditContextMenu(click);
    if (opened) {
        UltraCanvasMenu::HighlightFirstItemOf(
            *window, Rect2Di(click.pointerWindow.x, click.pointerWindow.y - position.y + subject.y,
                             subject.width, subject.height));
    }
    return opened;
}

bool UltraCanvasTextArea::OpenSpellSuggestions() {
    if (!spellCheckEnabled || isReadOnly || spellErrors.empty()) return false;
    const size_t caret = CaretByteOffset();
    if (caret == std::string::npos) return false;

    const bool again = lastSuggestionByte != std::string::npos && lastSuggestionCaret == caret;
    const SpellError* found = again ? SpellCheckText::FindPreviousError(spellErrors, lastSuggestionByte)
                                    : SpellCheckText::FindErrorNearCaret(spellErrors, caret);
    Rect2Di word;
    if (!found || !ShowSpellError(*found, word)) return false;
    lastSuggestionByte = found->startByte;
    lastSuggestionCaret = caret;
    RequestRedraw();
    return OpenContextMenuFor(word);
}

bool UltraCanvasTextArea::OpenContextMenuAtCaret() {
    if (editingMode == TextAreaEditingMode::Hex) return false;
    const size_t caret = CaretByteOffset();
    if (spellCheckEnabled && !isReadOnly && caret != std::string::npos) {
        const SpellError* error = SpellCheckText::FindErrorNearCaret(spellErrors, caret);
        Rect2Di word;
        if (error && caret >= error->startByte && caret <= error->startByte + error->byteLength &&
            ShowSpellError(*error, word)) return OpenContextMenuFor(word);
    }
    EnsureCursorVisible();
    Rect2Di caretRect = LineColumnToCursorPos(cursorPosition);
    if (!caretRect.IsValid()) return false;
    return OpenContextMenuFor(caretRect);
}

bool UltraCanvasTextArea::ShowSpellSuggestionMenu(const UCEvent& event) {
    if (!spellCheckEnabled) return false;

    const SpellError* hit = GetSpellErrorAtPosition(event.pointer.x, event.pointer.y);
    if (!hit) return false;

    auto window = GetWindow();
    if (!window) return false;

    // The menu outlives this call, and applying a suggestion re-runs the check
    // and rebuilds spellErrors - which `hit` points into. Copy the error so the
    // callbacks below never dereference a freed element.
    const SpellError error = *hit;

    spellSuggestionMenu = std::make_shared<UltraCanvasMenu>(
        "TextAreaSpellSuggestions", 0, 0, 220, 0);
    spellSuggestionMenu->SetMenuType(MenuType::PopupMenu);

    // The element owns the menu, so a raw `this` would outlive a destroyed area
    // if the popup were still open. Weak capture keeps the callbacks safe.
    std::weak_ptr<UltraCanvasTextArea> weakSelf =
        std::static_pointer_cast<UltraCanvasTextArea>(shared_from_this());

    for (MenuItemData& item : UltraCanvasSpellChecker::BuildCorrectionMenuItems(
             error,
             [weakSelf](const SpellError& replaced, const std::string& replacement) {
                 if (auto self = weakSelf.lock()) {
                     self->ApplySpellSuggestion(replaced, replacement);
                 }
             },
             [weakSelf]() {
                 if (auto self = weakSelf.lock()) self->RunSpellCheck();
             })) {
        spellSuggestionMenu->AddItem(std::move(item));
    }

    spellSuggestionMenu->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
    return true;
}

void UltraCanvasTextArea::DrawSpellErrorMarks(IRenderContext* ctx) {
    if (!ctx || !spellCheckEnabled) return;

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();

    // Drain anything the worker finished since the last frame. Stale results are
    // already dropped service-side, so whatever arrives matches current text.
    SpellCheckResult fresh;
    if (service.TryTakeResult(spellContextId, fresh) && fresh.jobId == spellPendingJobId) {
        // Every edit queues a job of its own, so the latest job's result
        // describes textContent exactly. An older one - published just before
        // the next keystroke queued its job - is ignored: its offsets belong to
        // text that no longer exists, and the marks already on hand have been
        // moved onto the current text.
        spellErrors = std::move(fresh.errors);
        if (spellErrors.empty()) {
            std::string().swap(spellErrorsText);
        } else {
            spellErrorsText = textContent;
        }
        // One line per completed check, not per frame. "0 errors" against a
        // document full of typos is the signature of a backend that loaded no
        // dictionary and is answering "correct" to everything.
        debugOutput << "TextArea: spell check of " << textContent.size()
                    << " bytes returned " << spellErrors.size()
                    << " error(s), language '" << fresh.languageCode << "'" << std::endl;

        // Switching the language re-checks every element, this one included,
        // so it is not done from inside the render pass.
        if (!fresh.suggestedLanguage.empty() && onSpellLanguageSuggested) {
            auto* app = UltraCanvasApplication::GetInstance();
            if (app) {
                std::shared_ptr<std::atomic<bool>> alive = spellAlive;
                const std::string languageCode = fresh.suggestedLanguage;
                app->PostToUIThread([this, alive, languageCode]() {
                    if (!alive->load()) return;   // element destroyed meanwhile
                    if (onSpellLanguageSuggested) onSpellLanguageSuggested(languageCode);
                });
            }
        }
    }
    if (spellErrors.empty()) return;

    const SpellCheckStyle markStyle = service.GetStyle();

    ctx->PushState();
    for (const SpellError& error : spellErrors) {
        for (const Rect2Df& wordBounds :
             GetCharacterRangeBounds(error.startByte, error.byteLength)) {
            SpellCheckRendering::DrawSpellErrorMark(ctx, wordBounds, markStyle, error.kind);
        }
    }
    ctx->PopState();
}

} // namespace UltraCanvas

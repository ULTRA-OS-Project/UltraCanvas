# UltraCanvas/core/UltraCanvasTextInput.cpp

- **1.17.0** (2026-12-26) spell checking (UltraCanvasTextInput_SpellCheck.cpp): its marks, the completed word, the menu and its key, an undone correction
- **1.16.0** GetTextPositionBounds
- **1.15.0** SetCompletionHint, SetTextMarks, onRightClick
- **1.14.0** a right press opens the edit menu (HandleEditMenuPress) and no longer acts as a click; a finger's press on the selection keeps it, its tremor selects nothing
- **1.13.0** IAccessibleText (AccessibleText): the text, caret, selection and character boxes in characters; AnnounceAccessibility from UpdateScrollOffset tells the bridges of a text change, then of the caret or selection moving
- **1.12.0** the text and the placeholder are shaped once and kept
- **1.11.1** OnEvent's switch says the events it ignores (default; -Wswitch)
- **1.11.0** SetClearButtonText: a clear button with a word on it; SetInputType(Search) shows the clear button
- **1.10.0** TextInputStyle::FromTheme
- **1.9.0** An input method's composition is drawn in the line at the caret, underlined, with the caret inside it; the scroll keeps that caret in view. Composing over a selection replaces the selection; committed text, an empty composition or losing the focus ends it. The composition never enters the text, the change callbacks or the undo stack.
- **1.8.1** The caret and the selection cover the glyphs' last row. The line box was GetTextLineHeight("H") tall - whole pixels, the fraction cut off - so it ended up to a pixel above the descenders and the bottoms of parentheses; it is the font's line height in fractional pixels now (GetLineBoxHeight), and the caret covers every pixel row the box touches.
- **1.8.0** A double-click selects the word under the pointer (all of a password field) and is taken, as a release over the field is: neither climbs to the elements around the input.
- **1.7.0** The field describes itself to screen readers: its placeholder names it, its text is its value (never in password mode) and can be replaced.
- **1.6.0** One key press is one undo step: typed characters, Space, typing over a selection, Backspace/Delete on a selection and a paste each saved two or three states, and a key press the length limit refused saved one with no change. Losing the focus validates (validateOnBlur was never read), so a required field tabbed through shows its error. SetInputType replaces the rules the previous type added instead of stacking them; SetFormatter fills an empty placeholder and keeps one the caller set (it did the reverse). A new input type also drops the formatter (and its placeholder) the old one chose. Backspace/Delete of one character validate like every other edit and report the change once; on a selection they reported it twice, and at the start or end of the field they reported a change that was not one. Email, Phone, Numeric, Range and Pattern accept an empty field.
- **1.5.1** SetFontSize / SetStyle re-clamp the scroll, invalidate the layout and redraw (FontChanged), as the Label and Button font setters do.
- **1.5.0** Every byte offset the field keeps is now a character boundary. Caret movement, Backspace and Delete step a whole character, hit testing snaps to one, the password mask draws one '*' per character, the length limit counts characters, and text arriving from outside is repaired to valid UTF-8 - typing "Fröhling" used to leave half an "ö" in the buffer, which the text renderer rejects as invalid UTF-8.
- **1.4.0** Password fields gained an optional in-field reveal ("eye") button that flips the mask off, plus SetPasswordRevealed() so an external "Show password" control can drive the same state.
- **1.3.3** Typed UTF-8 input is inserted instead of dropped — the printable filter on event.text kept only ASCII 32..126, so any multi-byte character (umlauts, accents, CJK, ...) typed into a text field vanished.

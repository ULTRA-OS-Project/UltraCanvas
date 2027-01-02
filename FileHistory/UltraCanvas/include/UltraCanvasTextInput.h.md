# UltraCanvas/include/UltraCanvasTextInput.h

- **1.20.1** (2027-01-01) TextInputStyle::borderRadius is drawn, the theme's while the style states none
- **1.20.0** (2026-12-26) spell checking: SetSpellCheckEnabled marks misspelled words, the right-click menu and F7 offer what was meant, SetAutoCorrectEnabled corrects them as they are typed
- **1.19.0** GetTextPositionBounds
- **1.18.0** SetCompletionHint: text the field proposes after the user's own, in the placeholder colour (a formula's missing arguments); SetTextMarks: wavy marks under parts of the text (misspelled words); GetTextPositionAt, onRightClick
- **1.17.0** an edit menu (Cut, Copy, Paste, Select All) at a right-click or where a finger rests (SetEditContextMenu); a finger on the selection keeps it until it lifts
- **1.16.0** SetLeadingIcon: an icon inside the field before the text (a search field's magnifier), in the placeholder colour
- **1.15.0** IAccessibleText: a screen reader gets the text, caret, selection and character boxes (never in password mode), and hears the text, caret and selection change
- **1.14.0** FromTheme sets the body font; the SetStyle rule and the constructor tail
- **1.13.0** the text and the placeholder are shaped once and kept (UltraCanvasTextLayoutCache)
- **1.12.0** SetClearButtonText: the clear button can carry a word ("Reset") instead of the cross; TextInputType::Search shows the clear button, as its description always said
- **1.11.0** TextInputStyle::FromTheme, ApplyTheme
- **1.10.0** An input method's composition (pre-edit text) is drawn in the field, underlined at the caret, instead of in the input method's own window (DrawsTextComposition, GetCompositionText). It is never part of the text.
- **1.8.0** SetFormatter fills the placeholder only when the field has none (it used to overwrite the caller's and leave an empty one empty); the rules SetInputType adds are replaced when the type changes instead of stacking, while rules added with AddValidationRule stay; the Currency formatter's unformat no longer reads front() of an empty string; the builder keeps float geometry (it stored long) and CreateTextInput, CreatePasswordInput and CreateRevealablePasswordInput take float x/y/w/h like the others. A new input type also replaces the formatter (and its placeholder) the previous type chose - Phone -> Text no longer stays phone-formatted - and the builder applies a placeholder or formatter only when it was given one, so a built Phone, Currency or Date field keeps its type's formatting. The format rules (Email, Phone, Numeric, Range, Pattern) accept an empty field: only Required says a field must be filled, as in HTML forms.
- **1.7.1** SetFontSize and SetStyle show the new font: they re-clamp the horizontal scroll (every character, and the caret, moves with the font), invalidate the layout and redraw. Before, the field went on drawing the old size until something else made it repaint.
- **1.7.0** Describes itself to screen readers as a text field, and in password mode as a password field (IsAccessiblePassword), so assistive technology treats the content as private instead of as an unnamed, unknown element.
- **1.6.0** The password eye button is on by default. A masked field with no way to read it back made every typo a blind retry; SetShowPasswordToggle(false) still turns it off for a field that must never show its text.
- **1.5.0** Caret movement, Backspace/Delete, hit testing, masking and the length limit all count characters instead of bytes, so a name like "Fröhling" edits normally instead of being split into invalid UTF-8.
- **1.4.0** Password fields can show an in-field reveal ("eye") button and/or be toggled programmatically between masked and plain text.

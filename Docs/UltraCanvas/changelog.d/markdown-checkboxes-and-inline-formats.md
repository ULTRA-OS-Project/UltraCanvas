- **`UltraCanvasTextArea` shows checkboxes in Markdown task lists.** A click
  ticks the item in the text (one undo step, `onTextChanged` as for typing);
  a read-only area shows them only. `ToggleMarkdownCheckbox(line)` does it from a
  program. `ApplyTheme` sets the `checkbox...` colours of `MarkdownHybridStyle`,
  and `DrawCheckboxMark` in `UltraCanvasDrawnMarks.h` draws the box for any
  element.
- **`UltraCanvasTextArea::ToggleMarkdownInlineFormat` and
  `HasMarkdownInlineFormat`**: what a Bold, Italic, Strike-through, Superscript
  or Subscript button does to the selection or the word at the caret, and
  whether it is shown pressed. With them `ToggleMarkdownCodeBlock` and
  `InsertTextAroundSelection`. The rules are in
  `UltraCanvasMarkdownInlineFormat.h`, which needs no text area.
- **Markdown formats inside one another are shown** (`***both***`, italic in
  bold, formats in a link's text). Underscores inside a word and stars with
  spaces around them are no longer read as italic, and lists with `*`, `+` or a
  number go on with a checkbox at Enter as `-` lists do.
- **Links in a text area scrolled sideways** are found where they are shown.

- **`UltraCanvasTextArea::ToggleMarkdownLineFormat` and
  `HasMarkdownLineFormat`**: what a list, quote or heading button does to the
  selected Markdown lines, and whether it is shown pressed. The markers are
  switched on, off or for one another; `ApplyMarkdownLinePrefix`, which the
  buttons of UltraTexter used, adds one at every call. The rules are in
  `UltraCanvasMarkdownLineFormat.h`, which needs no text area.
- **In Markdown mode, a selection over several lines shows the caret's line
  rendered like the others.** It was the one line shown as source, so of two
  selected list items one had a bullet and the other its `-`.

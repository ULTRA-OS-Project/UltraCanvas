- **Misspelled words can be corrected as they are typed.** At the space, line
  break or punctuation after it a word is replaced when there is no doubt what
  was meant: "teh" becomes "the", "dont" "don't". A word with several likely
  corrections, a name, code and words from another language stay as typed, and
  marked. Ctrl+Z right after it brings the word back, which is then left alone.
  Off by default: `UltraCanvasSpellChecker::SetAutoCorrectEnabled(true)`, or
  *Correct Spelling as You Type* in the menus the checker builds; the text area,
  the rich text editor and the spreadsheet each have a `SetAutoCorrectEnabled`
  to stay out of it. An element of your own calls `QueueAutoCorrection`.
- **The suggestions of a misspelled word open by keyboard: F7.** The menu a
  right-click opens appears at the word at or before the caret with its first
  suggestion highlighted, so the arrow keys and Enter choose one; it opens below
  the word or above it, never over it. F7 again goes to the misspelled word
  before. Works in the text area, the rich text editor
  and the spreadsheet, also with an application's own menu. Another key:
  `SetSuggestionShortcut`.
- **The context-menu key and Shift+F10 open the context menu** at the caret of a
  text area or rich text editor and at the active cell of a spreadsheet, its
  first entry highlighted. On Linux the context-menu key did not reach
  applications at all. `UltraCanvasMenu::HighlightFirstItemOf`,
  `IsContextMenuKey` and `ContextMenuEventAt` do it for other elements.
- **Applying a spelling suggestion leaves the caret and the view where they
  were**; the caret used to jump behind the corrected word, and a long document
  scrolled with it.
- A rich text editor given another document while spell checking is on checks it
  at once; the marks of the document before stayed until something was typed.
  Text deleted with changes tracked is no longer checked.

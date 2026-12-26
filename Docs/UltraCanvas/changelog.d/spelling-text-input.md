- **One-line input fields can check spelling.** `UltraCanvasTextInput` has the
  text area's two switches: `SetSpellCheckEnabled(true)` marks misspelled words
  and offers what was meant on a right-click and on F7, and
  `SetAutoCorrectEnabled()` says whether they are corrected as they are typed,
  where the user has that on. `TextInputBuilder` has `SpellCheck()` and
  `AutoCorrect()`. Off by default.
  - Passwords never reach the checker; email, URL, number and date fields,
    formatted, read-only and disabled ones are left alone.
  - New: `onPrepareSpellCheck`, `GetSpellErrors()`, `ApplySpellSuggestion()`,
    `OpenSpellSuggestions()`, `RunSpellCheck()`, and a `ShowEditMenu()` with
    entries of the element's own above Cut, Copy and Paste.

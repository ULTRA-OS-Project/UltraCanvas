- **`UltraCanvasTextArea`: one action is one undo step, and each step says
  what it did.** Typing over a selection took two Undos to put back (the
  deletion and the typing were steps of their own), a Replace three and a
  spelling correction two; each is one step now. Typing joins into a step
  per word (a new line goes with the word before it) and a run of Backspace
  or Delete into one step, where every keystroke was a step before. Each
  step carries its kind and text: `GetUndoSteps()` (the most recent first) and
  `GetRedoSteps()` list them as `TextEditStep { kind, text, replacement }`
  (`TextEditKind::Typing`, `Delete`, `Paste`, `Cut`, `Replace`, `ReplaceAll`,
  `Indent`, `Outdent`, `Edit`), and `Undo(n)` / `Redo(n)` take several at
  once, setting the text once - what an Undo / Redo history list needs.
  Tested by `Tests/TextAreaUndoStepsTest.cpp`.
- **`UltraCanvasTextArea`: Undo and Redo report the caret where they put it.**
  `onCursorPositionChanged` last heard of the caret from the text being set
  back, at the start of a line, so a status bar's Line / Col were wrong after
  every Undo and Redo.

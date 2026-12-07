- **Go to Line is the library's dialog.** It looks and works as before, with
  one difference: an answer that is not a line number (letters, or nothing)
  leaves the dialog open with the text selected, where it used to go to line
  1. Texter's own dialogs file (`UltraCanvasTextEditorDialogs`) is gone; the
  dialog is `UltraCanvasGoToLineDialog` in the framework.
- **Go to Line brings the status bar up to date.** The caret moved to the
  line asked for, but the status bar kept showing the line it came from.

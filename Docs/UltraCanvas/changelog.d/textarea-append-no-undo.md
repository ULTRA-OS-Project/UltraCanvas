- **`UltraCanvasTextArea::AppendText` records no undo step.** It went through
  `InsertText`, which saved a full copy of the text for every piece appended,
  up to 100 copies: a long build log in an output panel copied and kept
  megabytes for an undo the read-only panel had no use for - and Ctrl+Z took
  the log's last lines away. The program's text is no edit of the person's:
  nothing is saved for it, and the undo / redo history from before the append
  goes, since an earlier step would take the appended text away with it.
  Tested by `Tests/TextAreaAppendUndoTest.cpp` (in the CI's list of display
  tests).

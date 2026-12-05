- **A word set regular in a heading came out bold.** A heading is bold
  whatever its runs say, so a `<span style="font-weight:normal">` in an
  `<h2>` was drawn bold by the editor and written back bold by `ToHTML`.
  `RichTextRun::notBold` now marks such a word: the HTML importer sets it,
  `UltraCanvasRichTextEdit` draws it regular, `ToHTML` writes it as
  `font-weight:normal`, and bold on (or clearing the formatting) clears it
  (`RichCharFormatDelta::setNotBold`).

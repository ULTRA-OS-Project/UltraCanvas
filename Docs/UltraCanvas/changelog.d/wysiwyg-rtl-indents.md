- **WYSIWYG: right-to-left paragraphs indent from the right.** A right-to-left
  paragraph's indents are now the mirror image of a left-to-right one's: its
  left indent is on the right, its right indent on the left, a first-line
  indent moves the first line in from the right and a hanging first line
  reaches out to the right. The limit is gone from *What is not implemented
  yet* in `UltraCanvasRichTextEdit.md`.
- **WYSIWYG: right-to-left tab stops from the right.** In a paragraph whose
  first letter is right-to-left, tab stops (and the default ones after them)
  are measured from the column's right edge instead of from the paragraph's
  indented right edge. A paragraph marked right-to-left that starts with a
  left-to-right letter still measures them from where each line starts; that
  is listed under *What is not implemented yet*.
- **WYSIWYG: a paragraph marked right-to-left runs right to left whatever its
  first letter.** `RichDocBlock::rightToLeft` is now the paragraph's base
  direction (`ITextLayout::SetBaseDirection`), not only its alignment: a line
  of mixed text is ordered as a right-to-left paragraph orders it, its tab
  stops are measured from the right edge even when it starts with a Latin
  letter, a justified paragraph's last line ends on the right, and Left and
  Right off its ends go the way the arrow points. That removes the last
  right-to-left tab limit.

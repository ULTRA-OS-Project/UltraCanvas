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

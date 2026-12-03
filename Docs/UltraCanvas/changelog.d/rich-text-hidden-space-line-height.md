- **UltraCanvasRichTextEdit: a line of a set height no longer grows by the
  spaces it ends with.** Spaces at the end of a line are hidden as a box of no
  size, and a line of *exactly* or *at least* height stretched that box to the
  whole height around the baseline. Lines ending in a space were taller than
  set, and grew or shrank as the caret came to the end of the line or left
  it. The hidden spaces are now left out of the line's height.

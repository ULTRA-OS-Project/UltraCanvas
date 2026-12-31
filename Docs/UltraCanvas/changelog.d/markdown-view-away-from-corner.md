- **The Markdown view was blank unless it stood in its parent's top left
  corner, and its paragraphs lay on top of each other.** `UltraCanvasMarkdownDisplay`
  placed its blocks in the parent's coordinates and drew them in its own.
  Blocks, links, hit testing and the scrollbar are now all in the view's own
  coordinates, one block under the other; a new width wraps the text again,
  and a shorter text no longer stays scrolled past its end.
  - `Tests/MarkdownDisplayTest.cpp` draws it at the corner and away from it.

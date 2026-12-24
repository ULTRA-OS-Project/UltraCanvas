- **Script > Record Script writes a script of what you do**
  (`Docs/ArtCreator/Scripting.md`, *Recording a script*). Draw, move, colour,
  align, group, add layers and pages; *Stop Recording* opens the script in the
  Script Editor. What was selected at the start is `selected` in it, so it
  works on other shapes too; an undone step is not in it; what scripts have no
  word for is noted in a comment. A red *Recording* and a *Stop Recording*
  button stand in the status bar meanwhile.
- **Scripts can say more**: gradients (`linearGradient`, `radialGradient`),
  `shadow`, `feather`, `dash`, arrowheads, line profiles and brushes, a path's
  `data`, a text's `underline`, `align`, `letterSpacing` and `lineSpacing`,
  `scale` about a point, and `document.plainStyle` to draw the same whatever
  the panels show. A line break in a text begins a new line of it.
- **Fixed: Undo after dragging in the colour picker or on the gradient ramp**
  went back to a colour passed on the way, not to the one before.
- *Align > Centre on Page* is one undo step instead of two.
- **A script is one undo step whatever it did**: the shapes on every page and
  the pages it added or moved go together, and a script that fails leaves
  nothing in the undo list and what could be redone before it still can.
- **Fixed: what was done on a page could be lost to Undo and Redo.** A new
  page undone and redone came back without what had been drawn on it, and
  after bringing back a deleted page the steps made on it could no longer be
  undone.
- The Script Editor's text and output go from edge to edge of its window.

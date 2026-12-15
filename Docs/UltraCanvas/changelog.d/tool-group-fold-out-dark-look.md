- **A tool group's fold-out bar was white under a dark look.** The bar that
  folds out beside a slot of a tool palette (`UltraCanvasToolGroupButton`)
  had a fixed light grey ground, while its buttons take the slot's style -
  and a dark palette's slots draw their icons in the light ink. Under a dark
  look the bar was therefore a white box of white icons, as in ArtCreator's
  tool palette. It is a raised surface of the current theme now, as a menu is
  (`roles.raised`, a faint hairline of the ink or the strong line in a
  high-contrast look, a deeper shadow on a dark ground), taken each time it
  folds out and again when the look changes while it is out. A light look
  draws it as before. `ToolGroupButtonTest` checks the bar under a dark look,
  a light one and a change between them.

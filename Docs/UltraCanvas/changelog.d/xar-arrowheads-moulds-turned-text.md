- **Xara drawings: arrowheads at Xara's size, moulds mapped by corner order,
  turned text in place.** A 3D Filer sketch drew its arrowheads three times
  too big, and its turned axis labels upright in the page's bottom-left
  corner. A cube logo drew its "$" and "€" mirrored, its stripes turned a
  quarter and its "IOI OII" upright across two faces, and showed no preview
  at all in the Filer's details pane on `main`.
  - Xara's stock arrowheads were drawn three times their size. Measured
    against Xara's PDF export, a straight arrow at Xara's default size 3 is
    3.5 line widths long and 3 across; the model's `ArrowheadData::Scale` 1
    is that size, and every size grows with the line width
    (`XaraStockArrowhead`).
  - The plugin's own renderer (`UltraCanvasXARElement`) now draws arrowheads
    (`TAG_ARROWHEAD` for the start, `TAG_ARROWTAIL` for the end) with the
    model's geometry, `ArrowheadOutline`. It drew none before.
  - A mould maps by the order of its path's corners, not by where they lie:
    the first corner takes the source's bottom-left, the second its top-left.
    The importer and the plugin matched corners by position, which mirrored or
    turned whatever the mould held. `VectorMould::ShapeStartingAt` rebuilds a
    four-sided shape from a given corner; the XAR writer stores the shape in Xara's order.
  - In the vector renderer, a moulded shape's gradient, pattern or bitmap
    fill is not bent: as Xara does, its handles (a picture's bottom-left,
    bottom-right and top-left corners, a gradient's start, end and a point
    square to them) go where the mould takes them, and the fill follows them
    straight. The cube's smiley bitmap was drawn twice.
  - Text and pictures inside a mould are drawn through the straight map
    nearest the mould, `VectorMould::AffineAt` (new): their start where the
    mould takes it, slanted and scaled as the mould slants its source as a
    whole. The cube's "IOI OII" lies on its left face as in Xara; the model
    only moved it there upright, and the plugin left it out.
  - Turned, scaled or skewed text stories (`TAG_TEXT_STORY_COMPLEX` and its
    start / end variants) start with the story's matrix, not a position. The
    reader took the first eight bytes as a position, so such text lost its
    turn and landed near the page's corner, and Midget.xar's tax disc came out
    blank. The model reads the matrix as the text's `Transform`. The XAR
    writer writes turned text as a complex story; it wrote it upright before.
  - The cube logo's missing preview was the mould-path misreading fixed in the
    previous entry: the three-bytes-off outline stretched the drawing's bounds
    to about 69 by 50 metres, and the preview shrank it to nothing.

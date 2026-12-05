- **A document table's lines have a line style you can set: solid, dashed,
  dotted or double.** The model, the drawing and the DOCX, ODT and HTML
  files already kept a style per cell side (`RichBorder::style`), but the
  table's properties had no say in it. `RichTableProperties::borderStyle`
  (`UltraCanvasRichDocumentEditor.h`) now carries it: `GetTableProperties`
  reads it from the first line a cell draws, with `borderStyleMixed` set
  when the lines are not all of it, and `SetTableProperties` gives it to
  every line in the same undo step as the rest. Set back with the mixed flag
  and the style as read - a header row turned on, the padding changed - each
  line keeps its own style, so a Word table's double frame is no longer
  flattened into one style by an unrelated change; a style given to a table
  on the view's own grid changes nothing.
- **The Table properties dialog has a Line style row** beside the line width
  and colour (Solid, Dashed, Dotted, Double; *As they are* for a table whose
  lines differ, which leaves each line its own).
- **A web page's double cell border is kept.** The HTML reader's
  `BorderLineStyle` has `Double` (border-style `double` read as solid
  before; the element builder still draws it solid), and the rich document
  importer (`ImportHTMLToRichDocument`, which a paste goes through) gives a
  cell's border its dashed, dotted or double style instead of solid - the
  HTML a document writes reads back with its lines' style.

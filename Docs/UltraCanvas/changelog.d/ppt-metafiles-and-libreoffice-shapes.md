- **Slides draw Windows metafile pictures.** `RenderPptxSlide` / `DrawPptxSlide`
  draw an EMF or WMF picture - what a `.ppt` keeps of an OLE object or a
  chart - as vectors through the vector readers
  (`RegisterVectorFormatsPlugin()`), in thumbnails, the slide editor, the show
  and PDF export alike; before, the slide showed an empty grey box. The
  demo's sample `.ppt` shows its chart.
- **.ppt / .doc: shapes LibreOffice wrote with outlines of their own.** A
  shape of type 0xFFF is read from its vertices; vertices that refer to the
  shape's formulas (`pGuides`, [MS-ODRAW] SG) are worked out; a geometry
  space of 0 x 0 is the outline's own extent; LibreOffice's `arcTo`s (two
  vertices in a run of lines) are drawn as arcs. An oval a `.pptx` gave
  LibreOffice comes back an ellipse. An outline that leaves its box or has no
  area - LibreOffice writes DrawingML's 100000 as 32767, which breaks the
  formulas of most presets with adjust values - is left a rectangle (in a
  `.doc`, its shape type's outline) instead of drawn wrong or not at all.

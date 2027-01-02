- **Slides: every preset shape as the standard draws it, with its own adjust values.**
  New `UltraCanvasDrawingMLPresets.h`: DrawingML's 187 preset shapes worked
  out from ECMA-376's definitions (`presetShapeDefinitions.xml`, compiled in
  by `scripts/generate_drawingml_presets.py`) for a shape's size and adjust
  values - its paths (filled, shaded darker or lighter, stroked) and its text
  rectangle. `RenderPptxSlide` / `DrawPptxSlide` draw every preset shape with
  it - stars, callouts, ribbons, action buttons, curved arrows, gears,
  clouds, brackets and the rest now have their real outlines instead of
  rough ones or a box, a can's top and a cube's sides are shaded - and lay
  out every preset's text in its text rectangle (a star's, a callout's box,
  a chevron's, not only the dozen listed before).
- **Decks keep a shape's adjust values** (`PptxShape::adjustValues`): a
  rounded rectangle's corner, an arrow's head and shaft, a callout's tail, a
  connector's bend are drawn where the file puts them, not at the preset's
  defaults. The `.pptx` reader and writer read and write `a:avLst`; the
  `.odp` reader takes LibreOffice's `draw:modifiers` of an `ooxml-<preset>`
  shape; the `.odp` writer writes a preset as LibreOffice does - its name,
  its adjust values, its exact outline, shaded parts and text area, its mirroring - so a deck saved as
  `.odp` keeps its presets (before, they became freeforms of their rough
  outline); the `.ppt` reader turns MS-ODRAW's adjust values of the shape
  types whose features match (rounded rectangles, triangles,
  parallelograms, hexagons, octagons, crosses, pentagon arrows, chevrons,
  block arrows, wedge callouts) into DrawingML's.

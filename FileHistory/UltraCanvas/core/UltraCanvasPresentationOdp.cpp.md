# UltraCanvas/core/UltraCanvasPresentationOdp.cpp

- **1.5.2** (2027-01-02) an enhanced path's shading commands (H, I, J, K) read, drawn as the fill
- **1.5.1** (2027-01-02) an ooxml-<preset> shape's draw:modifiers read as its adjust values; every DrawingML preset known
- **1.5.0** (2026-11-25) draw:g kept as a group (PptxShape::groupPath, PptxSlide::groupNames); a picture's crop from its style's fo:clip
- **1.4.0** the master pages (name, background, placeholder frames) into PptxPresentation::masters, the presentation page layouts (each with the master its slides use; one per master page when the deck has none) into layouts, each slide's layoutIndex; transitions from the drawing-page style and its anim:transitionFilter into PptxSlide::transition; an empty title, subtitle or outline placeholder kept (one empty paragraph in its look)
- **1.3.0** the look as drawn: styles resolved through their parents and defaults (fills, gradients, outlines, dashes, arrowheads, text areas, fonts, sizes, colours, spacing, bullets and numbering), outlines (ODF and Office shape types, enhanced paths, rectangles, ellipses, polygons, paths, lines, connectors), turns and mirroring, table cells' looks, slide backgrounds, the theme's colours, and (withPictures) the pictures' bytes
- **1.2.0** charts (chart objects, UltraCanvasOdfChart): a package's "Object N" and a flat file's inline one
- **1.1.0** a password-protected deck opened with its password (UltraCanvasOdfEncryption.h)
- **1.0.0**

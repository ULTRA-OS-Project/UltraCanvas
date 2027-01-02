# UltraCanvas/include/UltraCanvasPresentationPptx.h

- **1.7.1** (2027-01-02) PptxShape::adjustValues: a preset's a:avLst
- **1.7.0** (2026-11-25) group shapes kept (PptxShape::groupPath, PptxSlide::groupNames): p:grpSp read and written with its chOff / chExt, a turned group's children turned with it; ODP's draw:g; PptxGroupIds, PptxNewGroupId; PptxPictureNaturalSize (an .odp's crop)
- **1.6.0** masters, layouts and transitions read and written (.pptx here, .odp in UltraCanvasPresentationOdp.h); PptxLayout::type is p:sldLayout/@type
- **1.6.0** PptxParagraphsToRichDocument / PptxParagraphsFromRichDocument: a shape's text for the rich in-place editor and back
- **1.5.0** masters, layouts (PptxLayout, PptxSlide::layoutIndex, PptxSlideFromLayout), transitions; UCPresentation / UCSlide / UCSlideShape
- **1.4.0** WritePptxPresentation / WritePptxPresentationToPackage (the writer, .pptx and kin, with a password too) and PptxPresentationFromRichDocument
- **1.3.0** what a slide looks like: fonts, spacing, indents, bullet characters and numbering schemes, insets, rotation and mirroring, preset and custom outlines, gradients, dashes and arrowheads, connectors, merged and styled table cells, picture crops, hyperlinks, charts (UltraCanvasDrawingML) and SmartArt drawings
- **1.2.0** mc:AlternateContent (Choice, else Fallback) around shapes and runs; equations (a14:m) read as their text
- **1.1.0** what a slide is drawn with: places inherited from the layout and master, text sizes, colours and alignment, anchors, fills, outlines, the background, the theme's colours, and (withPictures) the pictures' bytes
- **1.0.0**

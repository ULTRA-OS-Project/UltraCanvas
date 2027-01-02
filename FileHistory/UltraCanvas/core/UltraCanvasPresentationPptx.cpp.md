# UltraCanvas/core/UltraCanvasPresentationPptx.cpp

- **1.6.1** (2027-01-02) a preset's adjust values read and written (a:avLst)
- **1.6.0** (2026-11-25) an SVG picture read as its SVG (the blip's asvg:svgBlip extension), not its PNG copy
- **1.5.0** group shapes kept: each shape's groupPath and the slide's groupNames, a turned group's shapes turned with it; PptxGroupIds, PptxNewGroupId; the speaker notes not bulleted unless they say so
- **1.4.0** the masters and layouts (names, types, backgrounds, placeholders with their prompt text) into PptxPresentation::masters / layouts, each slide's layoutIndex; p:transition (also p14 in mc:AlternateContent) into PptxSlide::transition; an empty placeholder kept (one empty paragraph, its run sized from a:endParaRPr)
- **1.3.0** fonts (the theme's too), spacing, indents, bullet characters and numbering schemes, insets, wrap and vertical text, strike / baseline / caps / highlight, hyperlinks; rotation, mirroring, custom outlines, gradients, dashes, arrowheads, connectors; table styles, merged cells, cell fills and borders; picture crops; charts (UltraCanvasDrawingML) and SmartArt (its drawing part)
- **1.2.0** mc:AlternateContent read: its first Choice that gives anything, else its Fallback - around shapes and around runs; an equation (a14:m) gives its text
- **1.1.0** the layout's and master's places, text styles and backgrounds, the theme's colours, fills and outlines, a group's shapes placed on the slide, the pictures
- **1.0.0**

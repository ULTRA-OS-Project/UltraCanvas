# UltraCanvas/Plugins/Vector/UltraCanvasXARConverter.cpp

- **2.5.0** (2026-12-16) pages: ImportPages reads every spread as a page of its own (on its own page format), ExportPages writes each page as a spread; Import still reads the first
- **2.4.5** line spacing both ways: written as the story's TAG_TEXT_LINESPACE_RATIO and each line's TAG_TEXT_LINE_INFO baseline step, read back as the text's LineHeight, so a text's lines come back as far apart as they were
- **2.4.4** text broken into lines in ArtCreator keeps its lines: a span placed on a lower baseline starts a new TAG_TEXT_LINE, as a '\n' does, instead of running on the line before
- **2.4.3** a picture's bytes and pixels through UltraCanvasVectorPictures (shared with the PDF, EPS, EMF and WMF writers)
- **2.4.2** a numbered or bulleted list set on its tab ruler: the number ends on its right tab and the item's text starts on the next stop, instead of following the number with no gap ("1.short"), by the layout the XAR plugin's renderer uses (XARLayoutTabbedLine); ordinary text with tabs set on its tab stops too
- **2.4.1** a mould maps its source by the order of its shape's corners, as Xara does (VectorMould::ShapeStartingAt), not by which corner lies nearest the top-left: a mould on a cube's top drew its dollar sign mirrored Turned text reads as a text with its Transform and is written as a complex story (TAG_TEXT_STORY_COMPLEX) with its matrix. Diamond fills read and written as such (MakeDiamondFill); a non-repeating bitmap fill drawn once
- **2.4.0** rounded QuickShapes read as rounded (XARPolygonNode::GenerateOutline), not as their sharp polygon; Xara Designer's 3D extrude read as its shape turned and shaded (a group whose Transform is the turn), not the flat source
- **2.3.0** fractal fills (TAG_FRACTALFILL) and fractal, noise and bitmap transparencies both ways: fractal clouds (VectorFractal) and Picture transparencies
- **2.2.0** pictures and bitmap fills written (TAG_DEFINEBITMAP_JPEG / _PNG, TAG_NODE_BITMAP, TAG_BITMAPFILL) instead of dropped or filled black; bitmap and contone fills read as bitmap fills (a pattern of the picture on the fill's parallelogram), not flat grey; turned or skewed bitmaps keep their turn as a Transform; contone bitmaps tinted, PNG transparency the right way round
- **2.1.0** the winding rule both ways: read into ShapeFillRule; a non-zero shape written by the subpaths that bound its fill (Xara fills even-odd)
- **2.0.0**

# UltraCanvas/core/DataFormats/UltraCanvasVectorStorage.cpp

- **1.4.0** (2026-12-31) VectorText::GetBoundingBox is as tall as the lines of the text's fonts, their capitals in its middle (TextRunExtent)
- **1.3.0** VectorText::GetBoundingBox is as wide as the text is drawn (TextRunMeasurer); the 0.6 of the size a character is left for a program without a font engine
- **1.2.0** VectorMould::ShapeStartingAt: a mould shape turned to start at another corner (the XAR converter's and the XAR plugin's renderer's); Xara's stock arrowheads a third of the size they were, as Xara draws them; VectorMould::AffineAt, the straight map nearest a mould; MakeDiamondFill, Xara's diamond fill as a padded picture
- **1.1.3** VectorText::GetBoundingBox counts every line of a text set over several (a span with a Position of its own starts one), anchored each on its own, in characters, not bytes, with their letter spacing

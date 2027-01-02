# Tests/RasterEditingTest.cpp

- **1.14.1** (2027-01-02) TestTakeUCDCopy: an image taken for another thread to write
- **1.14.0** (2026-12-29) TestTint: PixelFX's Tint keeps the lightness and the alpha of every pixel
- **1.13.0** TestLoupeCrosshair: the loupe's diagonals meet the corners of the pixel at its centre and leave that pixel as it is
- **1.12.0** TestFlipSelection: the selected pixels mirrored in place, the selection with them
- **1.11.0** TestExportIsACopy: ExportToFile leaves the document its file and its unsaved changes
- **1.10.0** TestTextLineEndingInSpace: a line of a set spacing that ends in a space is drawn as without it, and the editor with the caret at its end draws the layer's pixels
- **1.9.0** TestFontListFollowsTheFonts: the text bar's Font list takes a font that arrives while it exists
- **1.8.0** TestRunLetterSpacing: a word's own letter spacing is drawn on it alone, kept by *.ucd, and converted by the text bar
- **1.7.0** TestTextLetterSpacing: a text layer's letter spacing is drawn and kept by *.ucd
- **1.6.0** TestProtectedUCD: a password-protected *.ucd, saved, refused, opened, kept
- **1.5.0** TestLayeredUCD: *.ucd keeps layers, blend modes and text layers as text
- **1.4.1** TestSurfaceFollowsResize: a document change after a resize reports the move
- **1.4.0** TestSurfaceFollowsResize: the view re-centres when the element is resized
- **1.3.0** TestTextLayers, TestTextLayerProject: text layers stay text until their pixels change, and survive a project
- **1.2.0** TestLinesCurvesArrows: polylines in one pass, curves, arrows
- **1.1.0** TestListeners: several observers of one document

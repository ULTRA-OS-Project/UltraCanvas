# UltraCanvas/core/UltraCanvasRasterDocument.cpp

- **1.8.1** (2027-01-02) TakeUCDCopy: a *.ucd of the image as it is now, for another thread to write
- **1.8.0** (2026-12-27) FlipSelection
- **1.7.0** ExportToFile: the file SaveToFile writes, as a copy - the document keeps its own file and its unsaved changes
- **1.6.2** SaveToFile keeps a BMP's transparency when the options or the save settings ask for it; every Netpbm type and Radiance HDR are written on white, as PPM and PGM were
- **1.6.1** LoadFromFile turns a picture upright as the file loader reads pictures (UltraCanvasFileLoader::OrientDecodedImage), not always
- **1.6.0** a text layer's letter spacing: "letterSpacingPx" in a project, a version 2 UCTF frame in a *.ucd (version 1 when it has none)
- **1.5.0** password-protected *.ucd: the document keeps its password (secure buffer) and saves with it; LoadUCD opens one with its password
- **1.4.0** *.ucd: the UCD 2.1 layered image (SaveUCD / LoadUCD) - layers, blend modes and text layers as text frames, with a PNG thumbnail
- **1.3.0** text layers (RasterizeLayer, ReplaceLayer, in-place edit, the text kept in .ucraster projects)
- **1.2.0** SaveToFile without options writes with the user's save settings for the format (UltraCanvasFileLoader), once set

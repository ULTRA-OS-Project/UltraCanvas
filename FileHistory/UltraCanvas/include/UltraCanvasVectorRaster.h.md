# UltraCanvas/include/UltraCanvasVectorRaster.h

- **1.4.0** (2026-12-31) LockVectorDrawing: one worker thread draws at a time, whoever started it
- **1.3.1** RasterizeVectorElements keeps every line and effect: the area is measured from PaintBounds plus the effects' reach
- **1.3.0** password-protected PDFs: VectorRasterOptions::password, InspectVectorFile(path, password), VectorSourceInfo::passwordRequired / passwordWrong
- **1.2.0** RasterizeVectorDocument: a whole page at any size
- **1.1.0** RasterizeVectorElements

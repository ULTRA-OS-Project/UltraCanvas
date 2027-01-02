# UltraCanvas/core/UltraCanvasVectorRaster.cpp

- **1.5.1** (2027-01-02) A drawing that may hold text is drawn under TextEngineLock
- **1.5.0** (2026-12-31) LockVectorDrawing: one worker thread draws at a time, whoever started it
- **1.4.0** a drawing a reader turns into a document (EMF, WMF, DXF, ODG...) reports its page as its natural size and is drawn scaled to the pixels asked for; the plugin's element left it 0 x 0, so a square canvas, drawing unscaled
- **1.3.1** RasterizeVectorElements: the area holds every line (PaintBounds) and reaches as far as the shadows, glows, feathers, contours and outer bevels do
- **1.3.0** password-protected PDFs: a password to open them with, and a report of one needed or wrong (an /Encrypt dictionary behind a refusal)
- **1.2.0** RasterizeVectorDocument: a whole page at any size
- **1.1.0** RasterizeVectorElements

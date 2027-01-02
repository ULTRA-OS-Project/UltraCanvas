# UltraCanvas/Plugins/Vector/CDR/UltraCanvasCDRPlugin.cpp

- **1.2.4** (2026-10-11) ExportToSVG writes each page staged (WriteFileAtomically), so a failed write keeps the file that was there, and says why
- **1.2.3** an object's opacity is applied once, by SetAlpha, now that the context fades fills and strokes with it: the colours carry only their fill / stroke opacity (they carried both and were faded twice)
- **1.2.2** the recorded draw commands reach the document, not the painter: the painter is a local of ParseCDRFile and was gone when a page was drawn (a gradient fill read freed memory)
- **1.2.1** ExportToXAR names the way to XAR (the Vector plugin's CDRConverter + XARConverter) instead of a reason that stopped being true
- **1.2.0**

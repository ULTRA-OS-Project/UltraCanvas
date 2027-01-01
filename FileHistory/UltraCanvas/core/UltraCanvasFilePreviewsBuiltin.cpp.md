# UltraCanvas/core/UltraCanvasFilePreviewsBuiltin.cpp

- **1.6.0** (2026-11-25) a PowerPoint 97-2003 deck (.ppt, .pps, .pot) previews its first slide and its text; decks are read through UltraCanvasFileLoader::LoadPresentation
- **1.5.0** templates preview as their documents (.ott, .dotx, .dotm); a workbook (.ods, .xlsx, .ots, .xltx) draws its first printed page as its thumbnail
- **1.4.1** an .odp deck's first slide is drawn with its pictures
- **1.4.0** a deck's thumbnail is its first slide as drawn (RenderPptxSlide), not a page of its outline
- **1.3.0** an OpenDocument presentation (.odp, .otp, .fodp) previews its slides' text, like a PowerPoint deck
- **1.2.0** a word-processing document (.odt, .docx, .doc) draws its first page as the document lays it out - its fonts, pictures, colours, header and footer - not a page of its text lines: the "word-processing" provider renders thumbnails
- **1.1.0** a PDF's first page on white paper: the page the engine left transparent showed the tile under it (a dark page with white patches on a dark tile)
- **1.0.0**

- **A drawing with pages: XAR, PDF and word-processing documents open and
  save every page.** `UltraCanvasFileLoader::LoadVectorPages` gives every page
  of a file as its own `VectorDocument` - a XAR spread each, a PDF page each
  (MuPDF builds), and a DOCX, ODT or DOC laid out as it prints with each
  printed page read back as a drawing - and `SaveVectorPages` writes them all
  to XAR (one spread a page, each with its own size) or PDF (one page a page,
  fonts and pictures shared). A format without pages takes a single page;
  more is refused with a reason. `GetVectorPagesLoadExtensions`,
  `CanLoadVectorPages`, `GetVectorPagesSaveExtensions` and
  `CanSaveVectorPages` say what this build offers. Underneath,
  `IVectorFormatConverter` gains `ImportPages` / `ExportPages` (a converter
  without pages reads one and writes the first), `ImportPDFAsVectorPages` reads
  every page of a PDF, and the vector preview seam carries the page calls.
  Checked by the new `VectorPagesTest`.
- **XAR: text cut into lines keeps its line breaks and its line spacing.** The
  writer put every line of a text in one Xara line, so a reopened text ran
  together; it now writes a text line per line (empty ones too) and Xara's
  line-info record with each line's baseline step, plus the story's line
  spacing ratio, so ArtCreator's 1.2 (or any spacing set) comes back exactly
  in place of the reader's 1.15.

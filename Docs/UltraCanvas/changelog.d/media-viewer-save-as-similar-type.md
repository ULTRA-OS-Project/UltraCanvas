- **The media viewer saves every kind of file, and converts it.** *Save as*
  existed only for pictures, drawings, sounds and videos, as an icon at the far
  end of the toolbar that a narrow window scrolled out of sight. A document, a
  web page, a text file, a presentation, a PDF, a spreadsheet, an e-book, a 3D
  model or a `.ucd` had no way to be saved at all.
  - It now sits beside *Open* and *Print* for every file (greyed where there is
    nothing to save), in the right-click menu and the phone menu, and on Ctrl+S.
  - Its dialog offers the file's own type and the similar ones: a document, web
    page, text or e-book as ODT, DOCX, PDF, HTML, Markdown or text; a
    presentation as PPTX, ODP or PDF; a spreadsheet as ODS, XLSX, CSV, TSV or
    PDF; a PDF as its text; a 3D model or a layered image as any other of its
    kind.
  - The same type is the file copied as it is; a sheet changed in the viewer is
    saved with its changes; a protected file is not saved open without asking.
  - `UltraCanvasMediaViewer::ShowSaveDialog()` is public.
- **`UltraCanvasFileLoader` converts files.** `AddConversionSaveTypes(opts,
  source)` gives a Save dialog the types a file can be saved as, and
  `ConvertFile(source, target, error, password)` writes the one chosen, whatever
  kind of file it is; also `GetConversionExtensions`, `CanConvertFile`,
  `SaveSpreadsheet` and `CanSaveWithPassword`. 3D models go through
  `ConvertModelFile` and `WritableModelExtensions` (`UltraCanvasModelPreview.h`),
  which the Models plugin fills in.

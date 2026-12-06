- **Print prints more than text.** The context menu's *Print* now prints a
  picture, a drawing (SVG, DXF, EMF and the other kinds the framework reads),
  a PDF, a Word / OpenDocument text document and a presentation (PPTX, ODP,
  PPT) the way UltraViewer prints them: the print dialog, then the PDF and its
  pages for printers that cannot read PDF. A picture fills the page it prints
  on, turned to suit it. Plain text prints as before. A password-protected PDF
  is refused with a note to unlock it in UltraViewer and print it there; other
  kinds are still skipped, and the status bar counts them (framework:
  `PrintFileWithDialog`, `UltraCanvasMediaPrint.h`).

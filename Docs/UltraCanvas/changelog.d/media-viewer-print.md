- **The Media Viewer prints.** A *Print* button next to *Open* on its
  toolbar, and **Ctrl+P** (Cmd+P) while it shows its toolbar, open the OS
  print dialog: a picture prints as it is shown - its adjustments, curves,
  turn and mirror applied - a drawing as vectors, a PDF as it is and a
  word-processing document as the pages the viewer shows. A picture goes on
  the page that fits it: the paper chosen, turned so its long side lies along
  the picture's, the picture as large as the margins allow. The button is
  greyed for a video, a sound, a 3D model and every other kind it cannot
  print yet (`MediaViewerTools::print`, `UltraCanvasMediaViewer::Print`).
- **`UltraCanvasMediaPrint.h`: a picture or a PDF for any printer.**
  `MakePicturePrintPdf` puts a picture or a drawing on that page as a PDF;
  `CreatePicturePrintPages` and `CreatePdfPrintPages` are the same as pages
  to draw for the printers that cannot read a PDF (the Windows GDI renderer,
  GutenPrint, an IPP printer without PDF), at up to 300 dpi and turned a
  quarter where they fit larger. Tested by `MediaPrintTest`.

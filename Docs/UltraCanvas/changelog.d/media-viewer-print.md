- **The Media Viewer prints.** A *Print* button next to *Open* on its
  toolbar, and **Ctrl+P** (Cmd+P) while it shows its toolbar, open the OS
  print dialog. A picture prints as it is shown, with its adjustments, curves,
  turn and mirror applied. A drawing prints as vectors, a PDF as it is, and a
  word-processing document as the pages the viewer shows. A deck prints
  through `PresentationPrintPages` (one slide per page, hidden slides left
  out). A PDF opened with its password prints from its unlocked pages, drawn
  into a new PDF without a password (see `MakeDrawnPagesPdf` below). A picture
  goes on the page that fits it: the paper chosen, turned so its long side
  lies along the picture's, and as large as the margins allow. The button is
  greyed for a video, a sound, a 3D model and every other kind it cannot
  print yet (`MediaViewerTools::print`, `UltraCanvasMediaViewer::Print`).
- **`UltraCanvasMediaPrint.h`: a picture or a PDF for any printer.**
  `MakePicturePrintPdf` puts a picture or a drawing on that page as a PDF.
  `CreatePicturePrintPages` and `CreatePdfPrintPages` give the same thing as
  pages to draw, for printers that cannot read a PDF (the Windows GDI
  renderer, GutenPrint, an IPP printer without PDF). They draw at up to
  300 dpi and turn a quarter where the page fits larger that way.
  `MakeDrawnPagesPdf` draws an open `IPDFDocument`'s pages into a new PDF
  that has no password. The CUPS / native path refuses a job that holds only
  pages to draw, so the unlocked pages travel as such a PDF.
  `PrintPictureWithDialog` and `LoadPrintablePicture` print a picture in one
  call. `ClassifyPrintableFile` and `PrintFileWithDialog` print a file by its
  type, as the viewer would show it. A protected PDF takes its password there
  too (`PrintFileWithDialog(path, parent, password)`, `PrintNeedsPassword`),
  and `PrintFileAskingForPassword` asks for it in the Unlock dialog, again
  while it is wrong. UltraFiler's *Print* uses them. Tested by
  `MediaPrintTest`.

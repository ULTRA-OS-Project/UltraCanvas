- **Print prints more than text.** The context menu's *Print* now prints a
  picture, a drawing (SVG, DXF, EMF and the other kinds the framework reads),
  a PDF, a Word / OpenDocument text document and a presentation (PPTX, ODP,
  PPT) the way UltraViewer prints them: the print dialog, then the PDF and its
  pages for printers that cannot read PDF. A picture fills the page it prints
  on, turned to suit it. Plain text prints as before. Other kinds are still
  skipped, and the status bar counts them (framework: `PrintFileWithDialog`,
  `UltraCanvasMediaPrint.h`).
- **A password-protected PDF prints from the filer.** *Print* asks for its
  password, asking again if it is wrong, after the other selected files are
  sent. It then prints the unlocked pages. The pages go to the printer as a
  new PDF without a password, so no printer needs one. The password is used
  for that print only and is not kept.

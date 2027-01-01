- **An SVG picture in a .docx, .xlsx or .pptx file showed nothing in Excel,
  Word or PowerPoint before 2016, or in other programs that draw no SVG.**
  The writers kept only the SVG, which the picture named directly. Now they
  keep it as Office does: a PNG copy, which the picture names and every
  program draws, and the SVG in the picture's extension (`asvg:svgBlip`),
  which Office 2016 and later draw instead.
  - In a sheet or a slide the copy is drawn as large as the picture is shown,
    at 192 pixels an inch; in a document, at its own size at that density
    and at least 1,024 pixels on its longer side.
  - The readers take the SVG where a picture's extension names one, so a
    file read and saved again keeps one SVG and one copy; where the SVG's part
    is missing, they read the PNG.
  - `OfficeSvgPngCopy` (`UltraCanvasOfficeClipboard.h`) draws the copy;
    `DrawingMLSvgBlipExtension` and `DrawingMLSvgBlipRelId`
    (`UltraCanvasDrawingML.h`) write and read the extension.

- **Thin lines round artwork no longer draw as heavy black frames.** The
  vector renderer draws no stroke thinner than one device pixel
  (`VectorRenderOptions::MinStrokePixels`), and drew such a stroke solid: the
  0.25 pt frames round the icons of a Xara Christmas sheet, seen at 58 %, came
  out as black pixel lines where Xara and Acrobat show a faint grey.
  - In artwork with fills, a stroke thinner than the minimum is still drawn
    one pixel wide, but with the ink of its own width - a 0.15 px line at
    15 % - and never fainter than `VectorRenderOptions::MinStrokeOpacity`
    (0.3 by default; 1 draws it solid as before).
  - Line art - a drawing in which nine in ten of the drawn elements only
    stroke, such as a DXF plan or an Illustrator cutting outline - keeps its
    hairlines solid, as does a stroke of width 0 and an element drawn without
    a document. The DXF and AI samples draw exactly as before.
  - Midget.xar's windscreen outlines and signature now come out as light as in
    the XAR plugin's own renderer, which draws exact widths.

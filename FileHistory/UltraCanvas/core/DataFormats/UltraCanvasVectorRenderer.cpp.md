# UltraCanvas/core/DataFormats/UltraCanvasVectorRenderer.cpp

- **2.9.0** (2026-12-31) MeasureTextRun: a text's height too - its font's line with the capitals in the middle, and a letter that reaches past it (TextRunExtent)
- **2.8.0** RenderText: every letter stands where its font puts it (the document layouts), in a drawing in metres or millimetres too, where letters set on whole units lay on top of each other; a text's box is measured the same way (LayOutTextRun, the model's TextRunMeasurer)
- **2.7.0** RenderImage: a picture is drawn from pixels made for the size it has on the device (DrawPicture) - a halving of its own - not from a copy the size of its box in the drawing's units, which a zoom stretched
- **2.6.0** ApplyStroke: in artwork with fills a stroke thinner than the hairline keeps the ink of its own width (VectorRenderOptions::MinStrokeOpacity); line art keeps solid hairlines; a moulded element's gradient or picture fill follows its handles through the warp (FillHandles), text and pictures in a mould through VectorMould::AffineAt (RenderMoulded); a pattern drawn once (PatternData::Extend)
- **2.5.0** gradients honour their Transform (SVG gradientTransform, elliptical radials) and their spread method (pad / reflect / repeat)
- **2.4.0** a shape's fill honours VectorStyle::ShapeFillRule (even-odd)
- **2.3.0** RenderText: a span with a colour of its own (VectorTextStyle::FillColor) is painted in it
- **2.2.0** RenderText: the anchor places each text chunk (a span with a Position of its own starts one - a line of a text set over several) on its own start, and draws underline, strikethrough and letter spacing
- **2.1.2**

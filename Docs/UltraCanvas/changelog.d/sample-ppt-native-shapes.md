- **The demo's sample .ppt keeps its shapes.** `media/docs/presentation.ppt`
  is written from LibreOffice's own shapes (rounded rectangle, ellipse, right
  arrow, hexagon), which its `.ppt` export gives their shape types, instead of
  the DrawingML presets it read from the `.pptx`, whose formulas it damages:
  slide 6 now shows all four (in LibreOffice too), and the file is 93 KB
  without LibreOffice's 400 KB thumbnail. `scripts/make_presentation_samples.py`
  rebuilds the three samples (or, with `--ppt-only`, the `.ppt` from the
  checked-in `.pptx`). The damaged outlines are kept as a fixture,
  `Tests/fixtures/ppt-libreoffice-shapes.ppt`: PresentationPptTest reads its
  oval as an ellipse and leaves the arrow and the hexagon rectangles.

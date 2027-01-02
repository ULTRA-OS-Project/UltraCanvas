# UltraCanvas/Plugins/Vector/XAR/UltraCanvasXARPlugin.h

- **2.7.1** (2026-12-05) the binary readers are bounds-checked: ReadSpan, UseStream, RecordScope, Readable / ReadableBytes
- **2.7.0** a text's tab ruler (TAG_TEXT_RULER: XARTabStop), story-level left indent and the tabs before each span (XARTextStringNode::tabsBefore) kept, so a numbered list sets its number and its text on their tab stops; XARLayoutTabbedLine - the layout of tabbed text and lists the renderer and the converter share
- **2.6.0** Xara Designer's 3D extrude (TAG_EXTRUDE, the rotation records) read and drawn as the turned shape; rounded QuickShapes keep their rounded corners (XARPolygonNode::GenerateOutline); TAG_ATOMICTAGS honoured - the subtree of an unknown record the file lists as atomic is read but not drawn (a Skipped node), and the children of any other unknown record stay in their parent; absolute paths read without the 4-byte padding Xara never writes; a mould stored without its moulded result draws its sources warped into the shape (XARMouldNode::warped, through VectorMould::Warp)
- **2.5.0** fractal and noise fills and transparencies keep their seed, graininess, gravity, squash, resolution and tileable flag
- **2.4.0** XARBitmapToPng: an embedded bitmap as a plain PNG (alpha the right way round, a contone tint applied) for readers that hand it on
- **2.3.1** the element draws at its own origin, not at its position in the parent
- **2.3.0**

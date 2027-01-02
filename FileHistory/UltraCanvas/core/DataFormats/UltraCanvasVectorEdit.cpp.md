# UltraCanvas/core/DataFormats/UltraCanvasVectorEdit.cpp

- **1.5.0** (2026-12-23) EndEdit reports whether the edit was joined to the step before (LastEditJoined) - coalesced, or made in a group
- **1.4.1** GenerateId keeps clear of the Ids a loaded document holds (EnsureIds, ReserveId)
- **1.4.0** VectorHistory groups: many edits as one undo step
- **1.3.0** VectorHistory says what each change it reports was (LastChange): an edit, an undo, a redo, a cancelled edit or a clear
- **1.2.2** ConvertToPath keeps the element's effects (shadow, feather, contour, bevel)
- **1.2.1** ElementsIn measures the elements' lines (PaintBounds)
- **1.2.0** PaintBounds / OwnPaintBounds
- **1.1.0** SnapToPixels / SnapToPixel
- **1.0.0**

# UltraCanvas/include/DataFormats/UltraCanvasVectorEdit.h

- **1.6.0** (2026-12-23) VectorHistory::BeforeLastStep / AfterLastStep: what the last step changed
- **1.5.0** VectorHistory::LastEditJoined: whether the edit reported was joined to the step before it (coalesced, or made in a group) rather than a step of its own
- **1.4.1** ReserveId; GenerateId repeats no Id of a document EnsureIds has seen
- **1.4.0** VectorHistory::BeginGroup / EndGroup / CancelGroup: many edits as one undo step
- **1.3.0** VectorHistory::LastChange: what the change just reported was - an edit, an undo, a redo, a cancelled edit (the document as it was) or a clear
- **1.2.1** ConvertToPath keeps the element's effects
- **1.2.0** PaintBounds / OwnPaintBounds: the box an element paints, its line included; the selection's bounds, align, distribute and ElementsIn use it
- **1.1.0** SnapToPixels / SnapToPixel: shapes onto the pixel grid of the size an icon is shown at
- **1.0.0**

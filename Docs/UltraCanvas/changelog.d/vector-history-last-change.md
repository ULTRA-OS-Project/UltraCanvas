- **`VectorHistory::LastChange`: what the change `onChanged` reports was** -
  `Edit`, `Undo`, `Redo`, `Cancel` or `Clear`. A cancelled edit (a press that
  moved nothing, a drag given up) puts the document back as it was; it still
  fires `onChanged`, as the content was replaced, and a host keeping an
  "unsaved changes" flag now leaves it alone for a `Cancel`. Checked in
  `VectorEditTest`; documented in `UltraCanvasVectorCanvas.md`, *History*.

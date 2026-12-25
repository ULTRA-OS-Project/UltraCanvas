- **A press where an element does not answer goes to what lies under it.** An
  element says with `Contains` where in its rectangle it answers, but the hit
  test (`FindElementAtPoint`) looked at the rectangle alone: a transparent
  layer took every press over the elements it lay on, and UltraDesktop's notes
  kept the right click from the wallpaper. It now asks `Contains` too, in the
  element's own coordinates.
  - `UltraCanvasSeparator`, `UltraCanvasSpacer`, `UltraCanvasWaveSeparator` and
    `UltraCanvasStrokePreview`, which answer nowhere, are now passed over as
    their headers say: a press on one is handed straight to what it lies on.
  - Every other element answers in its whole rectangle, as before.

- **Ctrl+wheel zooms a PDF page whatever the plain wheel does.**
  `UltraCanvasPDFView` gave the plain wheel one of zoom and scroll
  (`SetWheelAction`) and Ctrl+wheel the other, so in the media viewer - where
  the plain wheel zooms - Ctrl+wheel scrolled, and on a page that fits its
  view did nothing: the gesture every document viewer and browser zooms with
  looked dead. Ctrl+wheel (Cmd+wheel) now always zooms; under
  `WheelAction::Zoom` the scrolling and page turning moved to **Shift+wheel**.
  `WheelAction::Scroll`, the view's own default, is unchanged.
- **A touchpad's scroll zooms by a third of a notch per event:
  `UltraCanvasWheelZoomStep`** (`UltraCanvasSmoothScroll.h`). Every platform
  delivers a two-finger scroll as a dense stream of wheel events, each
  counted as a whole notch, and nothing in the event tells it from a wheel;
  a swipe zoomed several times further than intended. The helper weighs a
  wheel event by the time since the one before (`UCEvent::timestamp`): a
  notch's interval (60 ms) or more apart counts in full, closer counts for
  its share of that interval, a third at the least. `Factor(notchFactor,
  when)` raises a zoom factor to that weight. The media viewer's image
  surface and the PDF view zoom through it; a mouse wheel zooms as before.
- **`UltraCanvasMediaViewer::ZoomIn` / `ZoomOut` / `ZoomToFit` are public**
  (they were the toolbar's private actions): a host that hides the toolbar
  and keeps the keyboard focus itself gives the zoom its own keys and calls
  them. They act on whichever view is showing; `GetAvailableTools().zoom`
  says whether the shown file zooms. UltraFiler's preview pane uses them for
  Ctrl++ / Ctrl+- / Ctrl+0.
- **PDF zoom steps that arrive between two frames add up.** `ZoomIn`,
  `ZoomOut` and the wheel started each step from the scale of the last frame
  drawn, so several steps before the next frame - a key held down, a
  touchpad's events - came out as one. They start from the scale asked for
  last now, which `UltraCanvasPDFView::GetPendingZoom` returns.
- **A PDF page is drawn on whole pixels.** Centring the rendered page left
  half a pixel over whenever the page and the view differed by an odd number
  of pixels, and drawn there every line of text was smeared over two rows -
  at about every other zoom step.
- New test: `PDFViewWheelZoomTest`.

- **A wheel event says how far the wheel or the touchpad really moved:
  `UCEvent::wheelNotches`.** `wheelDelta` is whole steps, so a precision
  touchpad's or a free-spinning wheel's small step was rounded up to a whole
  notch on every platform. The Windows layer now also passes
  `WM_MOUSEWHEEL` / `WM_MOUSEHWHEEL`'s delta over `WHEEL_DELTA` and the macOS
  layer a trackpad's points (40 to a notch) as a fraction of a notch;
  `wheelDelta` is unchanged. The field is 0 where the platform reports whole
  steps only or counts them itself (X11, Wayland, the web, Android, iOS, a
  classic wheel on macOS).
  - `UltraCanvasWheelZoomStep::Factor(notchFactor, event)` /
    `Weight(event)` zoom by that travel where the event has it and by the
    timing between events where it has not; `ZoomsIn(event)` is the
    direction. `UltraCanvasPDFView` and the media viewer's picture zoom this
    way, so a two-finger swipe on Windows and macOS zooms by the distance the
    fingers moved and not by a guess from the event rate.
- **Media viewer: the info bar could not be read under a light theme, and a
  narrow pane cut the zoom off.** The bar is dark in either theme, but its
  text followed the application's theme and took a light theme's dark ink -
  dark grey on near-black in UltraFiler's preview pane. The info text, the
  bar's buttons (Details, Unlock, Repair, Settings), the adjustment sliders'
  captions and the Details panel's palette caption now keep the dark look.
  - The zoom is a label of its own at the right of the info text
    (`MV_InfoZoom`) that does not shrink: a narrow pane shortens the info
    text, and the zoom stays readable. The info text no longer ends in it.

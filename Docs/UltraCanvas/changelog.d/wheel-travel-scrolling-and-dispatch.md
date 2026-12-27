- **A touchpad scrolls by how far the fingers moved, and no longer steps
  every widget once per event.** Where the platform measures the wheel's
  travel (`UCEvent::wheelNotches`), a touchpad sends dozens of small events a
  second. Each was a whole notch to every element: on Windows a short swipe
  scrolled a list by pages, stepped a spinner many times and zoomed a diagram
  out of sight. The application now sorts a measured event out before an
  element sees it (`UltraCanvasApplicationBase::DispatchMeasuredWheel`):
  - An element that moves by an amount overrides the new
    `UltraCanvasUIElement::OnWheelTravel` and takes the travel as it comes.
    `UltraCanvasContainer` (through `UltraCanvasScrollbar::ScrollByTravel`),
    `UltraCanvasListView`, `UltraCanvasTreeView`, `UltraCanvasTextArea`,
    `UltraCanvasFilerWidget`, `UltraCanvasAlbum`, `UltraCanvasFontViewer`,
    `UltraCanvasPDFView` and the media viewer's picture do: a fraction of a
    notch moves its share at once, a whole notch glides the distance it
    always did.
  - Every other element gets a `MouseWheel` event with whole steps in
    `wheelDelta` - and `wheelNotches` 0 - each time the travel adds up to
    one. `OnEvent` never sees a fraction, so code that counts steps is right
    as it stands, in the framework, the plug-ins and the applications.
  - The wheel climbs from the element under the pointer as before. Once an
    element has taken a step event, the scroll view around it is no longer
    offered the travel in between, so a chart that zooms by the notch does
    not have its page scroll under it.
  - A sideways wheel's travel goes on as whole steps.
  - A window event filter for `MouseWheel` sees the travel as it comes
    (`wheelNotches` not 0) and then the whole steps; one that counts steps
    acts on the latter.
  - New helpers in `UltraCanvasSmoothScroll.h`: `UltraCanvasWheelSteps` (the
    whole steps in a stream of travel), `UltraCanvasSmoothScroll::MoveByTravel`,
    and `UCEvent::WheelTravel()`. A class derived from `UltraCanvasContainer`
    opts in with `ScrollByWheelTravel`.
  - **Behaviour changes:** on Windows and macOS a touchpad swipe moves
    step-counting elements once per notch of travel, not once per event; on
    macOS a trackpad scrolls a container about 1.5 px per point (each point
    was taken for a notch). A mouse wheel behaves as before everywhere.
- **Wayland and the web pass the measured travel through.** Both added
  smooth scrolling up into whole notches themselves, so a zoom there could
  only go by the timing of the events. The Wayland layer now sends a frame's
  axis value as `wheelNotches` (10 to a notch, as before; a wheel's discrete
  step is one notch) and the web layer each wheel event's delta (100 px or 3
  lines to a notch); the application does the adding up for the elements
  that count steps, so they get the same notches as before.
  - `UCEvent::wheelTouchpad` marks travel that came from fingers on a touch
    surface, where the compositor says so (Wayland's axis source). Scrolling
    keeps its notches; `UltraCanvasWheelZoomStep` takes a third of them
    (`kTouchpadShare`), which is what the timing rule gave a dense stream.
  - The PDF page and the picture now zoom by the travel on Wayland and the
    web as on Windows and macOS. X11 reports wheel buttons and stays on the
    timing rule.
- **Media viewer: the Details panel and the note view stay dark under a
  light theme.** Their text areas followed the application's theme, and a
  light one coming round again showed the facts black on white inside the
  dark frame.

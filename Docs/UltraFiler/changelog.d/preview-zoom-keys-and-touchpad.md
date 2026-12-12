- **The previewed PDF zooms from the keyboard and with Ctrl+wheel.**
  **Ctrl++** and **Ctrl+-** zoom the file in the preview pane in and out, and
  **Ctrl+0** goes back to the fit (Cmd on a Mac), wherever the keyboard focus
  is. Until now only the bare `+` / `-` / `0` did, and only after a click into
  the page: the focus stays in the file display after the click that selects
  a file, so the keys never reached the preview. The same keys zoom a
  previewed picture, drawing, word-processing document or deck.
  - **Ctrl+wheel** over the page zooms, as the plain wheel does. It used to
    scroll, which on a page that fits the pane did nothing at all - the
    gesture every PDF reader zooms with looked dead. **Shift+wheel** now
    scrolls the page and turns pages at its edges.
  - Once the preview has been clicked into, `+` / `-` / `0` / `1` are its
    own: the file display's type-ahead no longer takes a `1` to jump to a
    file called `1.pdf`.
- **A touchpad zooms the preview in steps down to a third the size.** A
  two-finger scroll arrives as dozens of wheel events a second, each of which
  zoomed as far as a whole wheel notch, so a short swipe threw the page far
  past what was wanted. Wheel events that follow each other closer than a
  wheel's notches do (under 60 ms) now count for their share of a notch, a
  third in the middle of a swipe; a mouse wheel turned notch by notch zooms
  as before. Pictures and PDF pages alike.
- **A zoomed PDF page is sharp at every step.** At about every other zoom
  step the page was drawn half a pixel off and its text came out blurred.
- The framework side - `UltraCanvasPDFView`'s wheel, `UltraCanvasWheelZoomStep`
  and the media viewer's `ZoomIn` / `ZoomOut` / `ZoomToFit` - is in the
  framework changelog.

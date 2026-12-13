- **Preview pane: the info bar under the preview can be read in the light
  look, and always shows the zoom.** Its text was dark grey on the bar's
  near-black; it is light now, and the Details button matches the bar. The
  zoom percentage stands at the right, beside Details, and is no longer the
  part a narrow pane cuts off.
- **Zooming the preview with a touchpad on Windows and macOS goes by how far
  the fingers moved**, not by an estimate from how fast the scroll events
  arrive (the framework's `UCEvent::wheelNotches`).

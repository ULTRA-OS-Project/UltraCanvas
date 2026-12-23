- **`UltraCanvasTextArea` shows its error and warning markers.**
  `AddErrorMarker` and `AddWarningMarker` kept a line and a message, and
  nothing ever drew them. The line's text now has a wavy line under it, its
  number a bar beside it, and the message is a tooltip on both;
  `GetMarkerMessageAt(x, y)` returns it, and
  `TextAreaStyle::errorMarkerColor` / `warningMarkerColor` are the colours.

- **UltraCanvasLabel: text that shrinks to fit.** `LabelStyle::minFontSize` /
  `SetMinFontSize`: a single line too wide for its box is drawn smaller, down
  to this size, before it is cut with an ellipsis; `GetShownFontSize` says the
  size drawn.
- **UltraCanvasLabel: a size set by hand re-wraps the text.** After `SetSize`,
  `SetWidth` or `SetBounds` a label kept the line breaks of its old width until
  something else about it changed.

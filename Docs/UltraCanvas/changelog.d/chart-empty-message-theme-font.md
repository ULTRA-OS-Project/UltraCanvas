- **A chart's empty-state message is the size of the text around it.** The
  message and its detail (`SetEmptyMessage`) were drawn at a fixed 14 pt and
  12 pt in whatever font the render context had: half as large again as a
  window's own text under a 9 pt desktop font, and blind to the text scale.
  They are now in the theme's interface font, the message at its `Body`
  size and the detail at its `Caption` size, each on a line of that text's
  height (`UltraCanvasChartElementBase::DrawEmptyState`).

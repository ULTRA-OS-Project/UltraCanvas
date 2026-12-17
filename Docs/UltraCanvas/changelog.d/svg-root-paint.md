- **Icons drawn without librsvg lost their lines.** The Vector plugin's SVG
  reader, which draws every SVG in the browser build and wherever libvips has
  no SVG loader, ignored paint set on the `<svg>` element itself
  (`fill="none" stroke="#2b2b2b" stroke-width="2"`, the way icons are
  written). Their shapes were filled black instead of stroked. A line made
  of one straight segment has nothing to fill, so it vanished. That emptied
  UltraPaint's Line, Arrow and Magic Wand tools and the Move tool's cross,
  and turned its Polyline icon into black triangles. The `<svg>` element's
  paint now reaches every shape and every layer below it. Each stroke
  property is also inherited on its own: a shape that sets only
  `stroke-width` keeps the stroke it inherits, and one that sets only
  `stroke` keeps the inherited width and caps. 827 of the 1,079 SVG icons in
  `media/icons` now draw like librsvg draws them, and none draws worse.

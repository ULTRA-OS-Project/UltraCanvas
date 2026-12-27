- **Tab designs, and a gallery to pick one from.** `UltraCanvasTabDesign.h` has
  six looks for a tab strip - filled capsule, outlined capsule, boxes, a line
  below or above the open tab, rounded tabs - in the theme's colours, in every
  one of which the open tab can be told at a glance, in a light, a dark and a
  high contrast look. `ApplyTabDesign` puts one on a strip;
  `CreateTabDesignPicker` is the control for a settings page, each design shown
  by an example strip, and `MakeTabDesignPage` the whole page for a settings
  window.
- **`UltraCanvasTabbedContainer`:** the Modern style's line can sit at the
  strip's outer edge (`SetActiveTabIndicatorEdge`), and the open tab's unsaved
  dot can have a colour of its own (`SetActiveTabMarkerColor`) and its icon a
  plate behind it (`SetActiveTabIconPlateColor`).
- **`UltraCanvasGalleryPicker`:** screen readers read the picked tile and can
  pick one; a gallery deeper in a scrolling page keeps the tile picked with the
  keys in view.

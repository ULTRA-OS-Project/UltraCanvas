- **`UltraCanvasCollapsiblePanel::SetResizable` did nothing.** It assigned
  its parameter to itself, so the top edge of every panel stayed a resize
  grip however it was called - in a list of foldable sections, a drag near a
  header resized the section above it. It sets the panel's flag now.
  `CollapsiblePanelTest` (new) covers the panel's switches.

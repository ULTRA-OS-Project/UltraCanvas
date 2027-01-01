# UltraCanvas/core/CSSLayout/GridLayout.cpp

- **1.6.0** (2026-12-31) a grid measured at "at most this wide" sizes its rows at the fr columns that width gives, as it is arranged: a wrapping note in a form in a dialog's column was counted as one line, and the form's last field was cut off
- **1.5.2** the cached tracks belong to the padding and border they were computed with (a change of either sizes them again)
- **1.5.1** rows are sized after the columns, each item measured at the width of the columns it spans (text in a grid cell wraps and its row grows with it, CSS Grid §12.1); an auto-placed item spanning more tracks than the grid has adds implicit tracks instead of hanging auto-placement
- **1.5.0** widthSetByParent: an Exact width is the grid's used width
- **1.4.0** justify-self / align-self Auto take the container's justify-items / align-items (Start by default, so nothing stretches unless asked); the container's stretch keeps a set width or height (CSS Box Alignment 6.1), the item's own does not
- **1.3.4** a percentage height resolves against a block parent's set height (percentHeightBase) when no definite height comes down
- **1.3.3** position:fixed children go through ArrangeFixedChild so their finalBounds stay parent-relative (no double ancestor offset).
- **1.3.2** A fully-constrained (both-axes Exact) grid container now derives its content extent from the constraint rather than its own explicit size, so a grown/stretched grid lays out its tracks against its USED size, not its specified size.

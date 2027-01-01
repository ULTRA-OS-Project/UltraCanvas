# UltraCanvas/core/CSSLayout/FlexLayout.cpp

- **1.7.0** (2026-12-16) a line's free space is shared out from the items' flex base sizes (CSS Flexbox 9.7), not from their hypothetical sizes: two buttons with flex: 1 1 0 are half the line each, and one whose minimum is more keeps it; a round freezes only the items held by the kind of limit the line came out wrong for
- **1.6.5** the cached lines and sizes belong to the padding and border they were computed with: a scrolling container that keeps a strip free for its scrollbar arranges at the same rectangle with a wider padding, and a wrapping row in it was laid out in three lines at the height of the two the wider content had
- **1.6.4** an item's cross margins come off the cross extent it is measured at: a wrapping label with side margins in a column was measured at the column's full width, reported one line, and was then arranged its margins narrower, where it needed two (the Group Box page in German)
- **1.6.3** a row narrower than an AtMost main extent grows toward it by the content of the items that grow from a set basis (flex: 1 1 0), so a wrapping text among them is not measured zero wide
- **1.6.2** a line wider than an AtMost main extent is shrunk to it when measured, as it is when arranged (a row of a column came out a wrapped line too short) - no item below its min-content width, so a row of counters still overflows whole
- **1.6.1** a wrapping row breaks its lines at an AtMost main extent too, so a column measuring it gets every line's height.
- **1.6.0** widthSetByParent: an Exact width is the container's used width (a table cell measured for its row's height)
- **1.5.0** an item stretches only when the container or the item asks for it (align-items now starts at Start); the container's stretch leaves a set width in a column, or height in a row, as it is (CSS Flexbox 9.4 step 11), the item's own align-self: stretch does not
- **1.4.0** merged with main's 1.3.7 (a stretched item is clamped by its min / max cross size)
- **1.3.9** a flex container's own min / max-height percentages use percentHeightBase too
- **1.3.8** a percentage height resolves against a block parent's set height (percentHeightBase) when no definite height comes down
- **1.3.7** an item's own main size (width / height) is its content box when it is box-sizing: content-box: the flex base size adds its padding and border, as the block path already did.
- **1.3.7** (main) - a stretched item is clamped by its min / max cross size (a max-width block in a wider stretch column keeps its width)
- **1.3.6** align-items / align-self are SAFE: an item that does not fit its line aligns to the line's start instead of being placed at a negative offset, so the leading part of oversized content (which a clipping/scrolling container can never reach) stays visible and the overflow falls where the scrollbar reaches it.
- **1.3.5** position:fixed children go through ArrangeFixedChild so their finalBounds stay parent-relative (no double ancestor offset).
- **1.3.4** NoWrap lines are clamped to the container's definite cross extent in ArrangeFlex, so a child whose max-content cross exceeds the container (e.g. a long unwrapped label in a stretch column) overflows/wraps inside the item instead of stretching the item — and its container — past the available cross size.
- **1.3.3** A fully-constrained (both-axes Exact) container now derives its content extent from the constraint rather than its own explicit size, so a grown/stretched flex container lays out its children against its USED size, not its flex-basis.

# UltraCanvas/include/CSSLayout/CSSLayout.h

- **4.16.0** (2026-12-16) LayoutComputed keeps the padding and border it was computed with (TakeBox / BoxMatches): a change of either is a cache miss
- **4.15.0** Element::measureCache: the last measurements under other constraints (ForgetMeasurements clears them with `measured`)
- **4.14.0** Element::widthSetByParent: an Exact width from a parent that decides the width (a table, for its cells) is the used width
- **4.13.0** nothing stretches unless the layout asks for it: flex align-items and grid justify-items / align-items start at Start, grid items at Auto (their container decides); a container's stretch keeps a child's set width or height, a child's own stretch does not (Layout::SetGridJustifyItems)
- **4.12.0** merged with main's 4.10.0 (LayoutItem::floatSide)
- **4.11.0** Element::percentHeightBase: a block parent's set height for percentage min-height / max-height
- **4.10.0** Dimension::offsetPx: a length plus pixels (calc(50% - 20px))
- **4.10.0** (main) - LayoutItem::floatSide (float: left / right in block layout)
- **4.9.0** DisplayType::Table (HTML automatic table layout)

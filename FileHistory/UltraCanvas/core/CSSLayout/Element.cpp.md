# UltraCanvas/core/CSSLayout/Element.cpp

- **1.13.0** (2026-10-12) Measure answers from the element's last measurements under other constraints too (measureCache), and every invalidation clears them
- **1.12.0** widthSetByParent: an Exact width is the used width (table cells)
- **1.11.0** min / max limits apply to the box its box-sizing names (border box for widgets), as in the flex path and the docs
- **1.10.0** merged with main's floats (1.8.0 there)
- **1.9.0** a percentage height resolves against percentHeightBase too
- **1.8.0** percentage min-height / max-height resolve against a block parent's set height (percentHeightBase)
- **1.8.0** (main) - floats: a float: left / right child sits at that edge and the blocks beside it are narrowed (flow-around, per block).
- **1.7.0** dispatch display: table to MeasureTable / ArrangeTable.
- **1.6.0** block layout honours in-flow children's margins: offset, added to the stack and the auto height, horizontal margins narrow the offered width. No collapsing.
- **1.5.2** position:fixed children in ArrangeBlock go through ArrangeFixedChild so their finalBounds stay parent-relative (no double ancestor offset for a fixed element below the root).
- **1.5.1** resolveOwnContentSize: when the parent fixes BOTH axes, the constraint (the used size) overrides the element's explicit size, so a stretched/grown container reports and lays out its children against its used size. Single-axis Exact (block fill hint) still lets an explicit size win.

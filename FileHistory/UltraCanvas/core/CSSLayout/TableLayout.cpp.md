# UltraCanvas/core/CSSLayout/TableLayout.cpp

- **1.5.2** (2026-12-16) the cached widths and states belong to the padding and border they were computed with (a change of either computes them again)
- **1.5.1** a cell's changed percentage base clears all its cached measurements
- **1.5.0** the cells' width is the column width while their row's height is measured (widthSetByParent): a width="50%" cell no longer measured its content at half its column
- **1.4.0** merged with main's 1.2.0 (MinContentWidth shared with block layout for floats)
- **1.3.0** a table's extra height goes to rows without a set height; a cell's percentage height / min-height / max-height resolves against the table's set height (the cells' percentHeightBase)
- **1.2.0** a percentage height resolves against a block parent's set height
- **1.2.0** (main) - MinContentWidth shared with block layout (floats)
- **1.1.0** max-width caps the table's width

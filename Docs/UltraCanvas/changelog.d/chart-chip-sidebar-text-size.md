- **Charts: the title, the axis labels and the value labels follow the
  theme's text size.** `UltraCanvasChartElementBase` drew its title at a
  fixed 16 pt and its axis and value labels at 10 pt whatever the desktop's
  font size or text scale - larger than the window's own text under a 9 pt
  desktop font, and unmoved by a text scale. The sizes are written for the
  bundled 12 pt interface font; `ThemeTextScale()` is the theme's `Body`
  over that and `ThemedTextSize()` a size at it, and the margins round the
  plot (the default `CalculatePlotArea`, and a horizontal bar chart's)
  grow and shrink with the labels they hold. At the default font nothing
  moves, but the title, which is now centred by its measured width (it was
  placed by its length in characters, off centre in most fonts and
  scripts). The chart types that carry their own font sizes (pie, funnel,
  timeline, Kanban and the rest) are as they were.
- **A chip is as tall as its text needs.** `ChipStyle::height` was the
  height at any font size, so a larger desktop font or text scale - which
  the theme puts into the chip's font - clipped the label. It is now the
  least: `ChipStyle::RowHeight()` is a line of the font and 3 px over and
  under it when that is more, for a chip, a chip group's chips and the rows
  of a tag input, and a pill stays a pill at the new height
  (`CornerRadiusFor`). At the default font nothing moves.
- **A sidebar's rows are as tall as their text needs**, the same way:
  `SidebarStyle::ItemHeight()`, `SectionHeight()` and `BadgeHeight()` over
  `itemHeight`, `sectionHeight` and `badgeHeight`, which are now the least.

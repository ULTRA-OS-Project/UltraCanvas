- **Charts write their numbers in the person's regional format.** Axis
  labels, value labels, legends and tooltips read `100,00` where the decimal
  mark is a comma; they had a point in every language. All chart types, the
  chart engine's and the older ones. Whole numbers stay ungrouped, but for the
  histogram's pixel counts, which take the region's group mark as well.
  - A legend interval in brackets is `[0,5; 1,5]` where the comma is the
    decimal mark, so its two numbers stay apart.
  - New: `Plugins/Charts/UltraCanvasChartNumber.h` - `ChartNumber`,
    `ChartNumberShort`, `ChartNumberText` - for a chart's own formatter.

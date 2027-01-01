# UltraCanvas/include/Plugins/Charts/UltraCanvasChartElementBase.h

- **1.9.0** (2026-11-25) ThemeTextScale, ThemedTextSize: the title, the axis labels, the value labels and the margins round the plot follow the theme's text size (they were fixed sizes of the bundled 12 pt)
- **1.8.0** SetAxisColor, SetPlotBorderColor, SetValueLabelColor: the axes, their labels, the title, the plot's outline and the value labels in a colour of the application's (a chart on a dark surface)
- **1.7.0** SetEntranceAnimation: a chart shown as it is, with no growing in (a page, a thumbnail)
- **1.6.0** SetMinimumValueSpan: a floor under the value axis's span
- **1.5.0** an optional icon over the empty-state message (SetEmptyIcon)
- **1.4.0** a settable empty-state message (SetEmptyMessage), centred on the chart's own background
- **1.3.0** axis ticks at whole steps (1, 2, 2.5 or 5 x 10^n) with the grid on them; ComputeChartAxisTicks; CalculateRawDataBounds
- **1.2.1** a left press is taken only when it starts a pan
- **1.2.0** x-axis zoom and pan that work (charts opt in); the wheel and drags are left to the parent when nothing zooms; plot area recomputed on every resize; the element's own background
- **1.1.0**

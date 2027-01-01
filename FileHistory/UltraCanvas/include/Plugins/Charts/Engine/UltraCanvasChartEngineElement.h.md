# UltraCanvas/include/Plugins/Charts/Engine/UltraCanvasChartEngineElement.h

- **1.8.1** (2026-11-25) a left/right axis reserves the overhang of its end labels above and below the plot: with no title the top label ("60.0") was cut off
- **1.8.0** axis distributions (AddAxisDistribution, slot 550): histogram, density, box, strip and violin along an axis, in a band outside the plot or inside it
- **1.7.0** SetExtraGridAxes: further value axes ruled like the grid axis (stacked panes); GetLimiters, GetHighlights, HitRegionAt; ChartLimiter::captionPlacement
- **1.6.1** under the ternary projection the plot area drawn is the triangle
- **1.6.0** draws ChartHighlightShape::Polygon (densified along the rings under Polar)
- **1.5.0** OnThemeChanged() renamed OnChartThemeChanged(): it hid the element's OnThemeChanged(const UltraCanvasTheme&); value-axis tick labels inside the plot are label-plan obstacles
- **1.4.1** same-side edge axes with overlapping bands stack outward
- **1.4.0** polar furniture (rim labels, radial value rule, ring and polygon grids), polar angles / inner radius, domain gridlines, axis sub-bands on the edge rule, DrawChartMarker, domain-axis limiters with a partial extent, span annotations
- **1.3.1** default bodies mark unused parameters (void): no -Wunused-parameter
- **1.3.0**

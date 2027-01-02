# UltraCanvas/include/Plugins/Charts/UltraCanvasChartLegend.h

- **1.2.1** (2026-10-24) ChartLegendStyle::fontFamily defaults to the default face (empty), the chart's own, instead of "Arial" and whatever the system put for it.
- **1.2.0** LegendSizeScale::areaScaled and explicit sample values, so the size key of an area-proportional bubble chart matches its bubbles.
- **1.1.0** Paint-mirroring swatches (Outline, Hatched, Image + a real Gradient ramp) lifted from the chart engine's private legend, which now delegates to this component.

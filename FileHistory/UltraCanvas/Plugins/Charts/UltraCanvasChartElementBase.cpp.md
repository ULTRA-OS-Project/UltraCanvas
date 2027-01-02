# UltraCanvas/Plugins/Charts/UltraCanvasChartElementBase.cpp

- **1.3.3** (2026-10-07) the empty state's detail wraps onto up to three lines instead of being cut off
- **1.3.2** the title, the axis labels and the value labels at the theme's text size (ThemeTextScale): they were a fixed 16 pt and 10 pt whatever the desktop's font size or text scale; the title centred by its measured width (it was placed by its length in characters)
- **1.3.1** the empty-state message in the theme's interface font at its Body size, the detail at its Caption size, each on a line of that text's height: they were a fixed 14 pt and 12 pt in whatever font the context had, larger than every text around a chart under a 9 pt desktop font and blind to the text scale
- **1.3.0** the axes, their labels, the title and the plot's outline in axisColor / plotBorderColor
- **1.2.2** a left press or release is taken only when it starts or ends a pan; any other goes on to the parent
- **1.2.1** the hover ring sits on the point in DataLabel mode
- **1.2.0** x-axis zoom and pan that work (charts opt in); the wheel and drags are left to the parent when nothing zooms; plot area recomputed on every resize
- **1.1.0**

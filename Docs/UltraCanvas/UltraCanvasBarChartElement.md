# UltraCanvasBarChartElement Documentation

## Overview

The `UltraCanvasBarChartElement` is a specialized chart component within the UltraCanvas framework that renders vertical bar charts for data visualization. It inherits from `UltraCanvasChartElementBase` and provides comprehensive functionality for displaying categorical data with customizable bar styling, interactive features, and animation support.

**Version:** 1.1.1  
**Last Modified:** 2026-10-07  
**Header:** `include/Plugins/Charts/UltraCanvasSpecificChartElements.h`  
**Implementation:** `Plugins/Charts/UltraCanvasSpecificChartElements.cpp`  
**Namespace:** `UltraCanvas`

## Class Hierarchy

```
UltraCanvasUIElement
    └── UltraCanvasChartElementBase
            └── UltraCanvasBarChartElement
```

## Constructor

```cpp
UltraCanvasBarChartElement(const std::string& id, int x, int y, int width, int height)
```

### Parameters

- **id** - Unique string identifier for the chart element
- **x** - X coordinate position  
- **y** - Y coordinate position
- **width** - Width of the chart area
- **height** - Height of the chart area

### Example

```cpp
auto barChart = std::make_shared<UltraCanvasBarChartElement>(
    "salesChart", 50, 100, 600, 400
);
```

## Properties

### Bar Appearance Properties

| Property | Type | Default | Description |
|----------|------|---------|-------------|
| barColor | Color | Color(0, 102, 204, 255) | Fill color for bars (blue) |
| barBorderColor | Color | Color(0, 51, 102, 255) | Border color for bars (dark blue) |
| barBorderWidth | float | 1.0f | Width of bar borders in pixels |
| barSpacing | float | 0.1f | Spacing between bars as percentage (0.0-0.9) |
| orientation | BarChartOrientation | Vertical | `Vertical`: categories along the bottom; `Horizontal`: one row per category, names on the left, values along the bottom |
| showValueLabels | bool | false | Each bar's value past its end (off by default for bars, unlike the other charts) |

A point's own `ChartDataPoint::color`, when it is not transparent, is drawn
instead of `barColor`.

### Value axis

The value axis always includes 0: bars rise from the zero line, and negative
values hang below it. The axis reaches 0 *before* it is padded, so a series
whose smallest value is 0 starts at 0. It is padded by 5 % away from zero
only, then rounded out to the next whole tick: values 0 to 142 give an axis
from 0 to 160 marked every 20. Ticks fall on whole steps (1, 2, 2.5 or
5 x 10^n), aiming for at most eight intervals, and the grid lines lie on them.

`SetValueRange(min, max)` fixes the axis instead - two charts side by side
then compare, and a live chart does not rescale whenever its biggest value
moves. A bar past the range stops at the plot's edge. `ClearValueRange()`
fits the axis to the data again.

### Inherited Properties from Base Class

| Property | Type | Default | Description |
|----------|------|---------|-------------|
| chartTitle | std::string | "" | Chart title displayed above the plot area, centred. The title, the axis labels, the value labels and the margins round the plot are sized for the bundled 12 pt interface font and follow the theme's text size from there (`ThemeTextScale()`: the theme's `Body` over 12), so a chart's text keeps its proportion to the window's under any desktop font size or text scale |
| backgroundColor | Color | Color(255, 255, 255, 255) | Background color of entire chart - the element's own (`SetBackgroundColor` / `GetBackgroundColor` of `UltraCanvasUIElement`) |
| plotAreaColor | Color | Color(250, 250, 250, 255) | Background color of plot area |
| showGrid | bool | true | Whether to display grid lines |
| gridColor | Color | Color(220, 220, 220, 255) | Color of grid lines |
| emptyMessage, emptyDetail | std::string | "No data to display", "" | What the chart says, centred, while it has no data (`SetEmptyMessage(text, detail)`), in the theme's interface font - the text at its `Body` size, the detail at its `Caption` size; an empty text draws the background alone |
| emptyMessageColor | Color | Color(128, 128, 128, 255) | Colour of that message (`SetEmptyMessageColor`) |
| emptyIconPath, emptyIconColor, emptyIconBadgeColor | std::string, Color, Color | "", transparent, transparent | An optional icon over the message, in one colour and on a rounded badge when those are set (`SetEmptyIcon(path, iconColor, badgeColor)`) |
| enableTooltips | bool | true | Enable interactive tooltips |
| enableZoom | bool | false | Kept, but the bar chart does not zoom: the wheel goes to the parent |
| enablePan | bool | false | Kept, but the bar chart does not pan |
| enableSelection | bool | false | Enable data point selection |
| animationEnabled | bool | true | Enable chart animations |
| animationDuration | float | 1.0f | Animation duration in seconds |

## Methods

### Configuration Methods

#### SetBarColor
```cpp
void SetBarColor(const Color& color)
```
Sets the fill color for all bars in the chart.

**Parameters:**
- **color** - RGB color with alpha channel

**Example:**
```cpp
barChart->SetBarColor(Color(60, 179, 113, 255)); // Medium sea green
```

#### SetBarBorderColor
```cpp
void SetBarBorderColor(const Color& color)
```
Sets the border color for all bars.

**Parameters:**
- **color** - RGB color with alpha channel

**Example:**
```cpp
barChart->SetBarBorderColor(Color(34, 139, 34, 255)); // Forest green
```

#### SetBarBorderWidth
```cpp
void SetBarBorderWidth(double width)
```
Sets the width of bar borders in pixels.

**Parameters:**
- **width** - Border width in pixels (0 to disable borders)

**Example:**
```cpp
barChart->SetBarBorderWidth(2.0f);
```

#### SetBarSpacing
```cpp
void SetBarSpacing(double spacing)
```
Sets the spacing between bars as a percentage of bar width.

**Parameters:**
- **spacing** - Spacing value from 0.0 to 0.9 (0% to 90% of bar width)

**Example:**
```cpp
barChart->SetBarSpacing(0.2f); // 20% spacing
```

#### SetOrientation
```cpp
void SetOrientation(BarChartOrientation orientation)
```
`GetOrientation()` reads it back.
`BarChartOrientation::Horizontal` runs the bars sideways: one row per data
point, first at the top, its `label` on the left, the value axis along the
bottom. The left margin is sized for the longest label (between a fifth and
two fifths of the width). Use it for named amounts whose names are longer
than a bar is wide.

**Example:**
```cpp
barChart->SetOrientation(BarChartOrientation::Horizontal);
barChart->SetXAxisLabelMode(XAxisLabelMode::DataLabel);
barChart->SetShowValueLabels(true);
```

#### SetValueRange / ClearValueRange
```cpp
void SetValueRange(double min, double max)
```
```cpp
void ClearValueRange()
```
`HasValueRange()` says whether one is set.
Fixes the value axis to `min`..`max` (either order; an empty range is
ignored), or returns to one fitted to the data.

**Example:**
```cpp
barChart->SetValueRange(0.0, 2500.0);   // watts: a kettle fits
```

#### GetBarRect
```cpp
Rect2Dd GetBarRect(size_t index)
```
Where bar `index` is drawn, in element coordinates - for a host that marks a
bar, and for tests.

### Data Management Methods (Inherited)

#### SetDataSource
```cpp
void SetDataSource(std::shared_ptr<IChartDataSource> data)
```
Sets the data source for the chart.

**Parameters:**
- **data** - Shared pointer to data source implementing IChartDataSource

**Example:**
```cpp
auto dataVector = std::make_shared<ChartDataVector>();
dataVector->LoadFromArray({
    ChartDataPoint(1, 100, 0, "Q1"),
    ChartDataPoint(2, 150, 0, "Q2"),
    ChartDataPoint(3, 120, 0, "Q3"),
    ChartDataPoint(4, 180, 0, "Q4")
});
barChart->SetDataSource(dataVector);
```

#### SetChartTitle
```cpp
void SetChartTitle(const std::string& title)
```
Sets the title displayed above the chart.

**Parameters:**
- **title** - Title text

**Example:**
```cpp
barChart->SetChartTitle("Quarterly Sales Performance");
```

### Interactive Features (Inherited)

#### SetEnableTooltips
```cpp
void SetEnableTooltips(bool enabled)
```
Enables or disables interactive tooltips on hover.

#### SetEnableZoom
```cpp
void SetEnableZoom(bool enabled)
```
Stores the flag. The bar chart has no zoom of its own (the line, area and
scatter charts zoom their x axis), so the mouse wheel over a bar chart is
always left to the parent - a scrolling container around it scrolls.

#### SetEnablePan
```cpp
void SetEnablePan(bool enabled)
```
Stores the flag; the bar chart does not pan, and drags over it are left to
the parent.

## Factory Functions

### CreateBarChartElement
```cpp
std::shared_ptr<UltraCanvasBarChartElement> CreateBarChartElement(
    const std::string& id, int x, int y, 
    int width, int height)
```
Factory function to create a new bar chart element.

**Returns:** Shared pointer to new UltraCanvasBarChartElement instance

**Example:**
```cpp
auto barChart = CreateBarChartElement("myChart", 50, 50, 600, 400);
```

A pre-styled chart is the factory plus the colour setters:

```cpp
auto themedChart = CreateBarChartElement("themedChart", 50, 50, 600, 400);
themedChart->SetBarColor(Color(60, 179, 113, 255));        // Bar color
themedChart->SetBarBorderColor(Color(34, 139, 34, 255));   // Border color
```

## Rendering Process

The bar chart rendering process follows these steps:

1. **Data Validation** - Checks if data source exists and contains points
2. **Coordinate Transform** - Creates transformation from data to screen coordinates
3. **Bar Calculation** - Calculates bar width based on number of data points
4. **Bar Rendering** - For each data point:
   - Calculates bar position and height, from the zero line to the value
   - Fills rectangle with bar color
   - Draws border if border width > 0
5. **Grid and Axes** - Renders grid lines and axis labels (inherited)
6. **Title Rendering** - Draws chart title if set (inherited)

## Event Handling

### Mouse Events

#### HandleChartMouseMove
```cpp
bool HandleChartMouseMove(const Point2Di& mousePos) override
```
Handles mouse movement for tooltip display and bar highlighting.

**Returns:** true if event was handled

### Inherited Event Handlers

- `HandleMouseDown` / `HandleMouseUp` - leave the left button to the parent
  (the bar chart does not pan), so a chart in a scrolling or draggable
  container does not swallow its clicks
- `HandleMouseWheel` - leaves the wheel to the parent (the bar chart does not zoom)

## Usage Examples

### Basic Bar Chart

```cpp
// Create bar chart
auto barChart = CreateBarChartElement("salesChart", 50, 100, 600, 400);

// Create and populate data
auto salesData = std::make_shared<ChartDataVector>();
salesData->LoadFromArray({
    ChartDataPoint(0, 45000, 0, "Jan"),
    ChartDataPoint(1, 52000, 0, "Feb"),
    ChartDataPoint(2, 48000, 0, "Mar"),
    ChartDataPoint(3, 61000, 0, "Apr")
});

// Configure chart
barChart->SetDataSource(salesData);
barChart->SetChartTitle("Monthly Sales");
barChart->SetBarColor(Color(52, 152, 219, 255));
barChart->SetBarBorderWidth(1.5f);
barChart->SetEnableTooltips(true);

// Add to container
container->AddChild(barChart);
```

### Styled Performance Chart

```cpp
// Create performance chart with custom styling
auto perfChart = CreateBarChartElement("performanceChart", 50, 100, 600, 400);

// Configure appearance
perfChart->SetBarColor(Color(46, 204, 113, 255));      // Green bars
perfChart->SetBarBorderColor(Color(39, 174, 96, 255)); // Darker green border
perfChart->SetBarBorderWidth(2.0f);
perfChart->SetBarSpacing(0.25f);                       // 25% spacing

// Set data and labels
perfChart->SetDataSource(performanceData);
perfChart->SetChartTitle("Team Performance Metrics");
perfChart->SetEnableTooltips(true);   // the bar chart's interaction; it does not zoom or pan
```

### Power by Device (horizontal)

```cpp
auto power = CreateBarChartElement("power", 0, 0, 700, 300);
power->SetOrientation(BarChartOrientation::Horizontal);
power->SetXAxisLabelMode(XAxisLabelMode::DataLabel);
power->SetBarColor(Color(245, 165, 36, 255));
power->SetBarBorderWidth(0);
power->SetShowValueLabels(true);

auto watts = std::make_shared<ChartDataVector>();
watts->LoadFromArray({
    ChartDataPoint(0, 88, 0, "TV"),
    ChartDataPoint(1, 95, 0, "Fridge"),
    ChartDataPoint(2, 142, 0, "Workstation")
});
power->SetDataSource(watts);   // axis 0..160, a tick every 20
```

### Dynamic Data Update

```cpp
// Create chart with initial data
auto dynamicChart = CreateBarChartElement("dynamicChart", 50, 100, 600, 400);
dynamicChart->SetDataSource(initialData);

// Button to switch data
auto switchButton = std::make_shared<UltraCanvasButton>("btnSwitch", 50, 520, 120, 35);
switchButton->SetText("Load Q2 Data");
switchButton->onClick = [dynamicChart, q2Data]() {
    dynamicChart->SetDataSource(q2Data);
    dynamicChart->SetChartTitle("Q2 Results");
    dynamicChart->RequestRedraw();
};
```

## Data Source Interface

Bar charts work with any data source implementing `IChartDataSource`:

```cpp
class IChartDataSource {
public:
    virtual size_t GetPointCount() const = 0;
    virtual ChartDataPoint GetPoint(size_t index) = 0;
    virtual bool SupportsStreaming() const = 0;
    virtual void LoadFromCSV(const std::string& filePath) = 0;
    virtual void LoadFromArray(const std::vector<ChartDataPoint>& data) = 0;
};
```

### ChartDataPoint Structure

```cpp
struct ChartDataPoint {
    double x;        // X position (category index for bar charts)
    double y;        // Y value (bar height)
    double z;        // Z value (unused in bar charts)
    std::string label;    // Category label
    std::string category; // Category grouping
    double value;    // Additional value storage
    Color color;     // Optional per-point color override
};
```

## Integration with UltraCanvas Framework

### Container Hierarchy

```cpp
// Create main container
auto mainContainer = CreateContainer("mainContainer", 0, 0, 800, 600);

// Add bar chart to container
auto barChart = CreateBarChartElement("chart1", 50, 50, 700, 400);
mainContainer->AddChild(barChart);

// Add controls below chart
auto refreshBtn = CreateButton("btnRefresh", 50, 470, 100, 30);
mainContainer->AddChild(refreshBtn);
```

### Tooltip Integration

The bar chart automatically integrates with UltraCanvas tooltip system:

```cpp
// Enable tooltips
barChart->SetEnableTooltips(true);

// Custom tooltip generator
barChart->SetCustomTooltipGenerator([](const ChartDataPoint& point, size_t index) {
    return "Month: " + point.label + "\nSales: $" + std::to_string(static_cast<int>(point.y));
});
```

## Performance Considerations

- **Data Points**: Optimized for up to 100 bars
- **Rendering**: Uses cached plot area calculations, worked out again when the
  data source is set or the size changes
- **Redraw**: Only triggered when properties change via `RequestRedraw()`
- **Memory**: Uses shared_ptr for data management

## Dependencies

- `UltraCanvasChartElementBase.h` - Base chart functionality
- `UltraCanvasChartDataStructures.h` - Data structures
- `UltraCanvasRenderContext.h` - Rendering interface
- `UltraCanvasCommonTypes.h` - Common type definitions
- `UltraCanvasUIElement.h` - UI element base class

## See Also

- [UltraCanvasLineChartElement](UltraCanvasLineChartElement.md) - Line chart component
- [UltraCanvasScatterPlotElement](UltraCanvasScatterPlotElement.md) - Scatter plot component
- [UltraCanvasAreaChartElement](UltraCanvasAreaChartElement.md) - Area chart component
- [UltraCanvasChartElementBase](../../UltraCanvas/include/Plugins/Charts/UltraCanvasChartElementBase.h) - Base chart class
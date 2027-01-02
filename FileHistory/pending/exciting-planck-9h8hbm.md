## UltraCanvas/include/UltraCanvasUIElement.h
PopupShadow::Opened / OpenedColor: the one shadow under every panel a control opens, the menu's

## UltraCanvas/include/UltraCanvasMenu.h
The shadow's colour, blur and drop from PopupShadow; FromTheme gives a menu the look's own shadow colour unless the style states one

## UltraCanvas/core/UltraCanvasMenu.cpp
FromTheme gives a menu the look's own shadow colour; a menu takes the current theme each time it opens, as a theme change does not reach it while it is closed

## UltraCanvas/include/UltraCanvasListView.h
## UltraCanvas/core/UltraCanvasListView.cpp
A list with the opened look asks for PopupShadow::Opened - dropdown, suggestions, font list, completions

## UltraCanvas/include/UltraCanvasDatePicker.h
The calendar asks for PopupShadow::Opened

## UltraCanvas/core/UltraCanvasTimePicker.cpp
TimePickerPanel: both panels ask for PopupShadow::Opened

## UltraCanvas/core/UltraCanvasTextArea.cpp
The completion list takes its look from the theme each time it opens, not only the first

## UltraCanvas/include/Plugins/Text/UltraCanvasMarkdown.h
## UltraCanvas/Plugins/Text/UltraCanvasMarkdown.cpp
MarkdownStyle::FromTheme and ApplyTheme: the view follows the theme; element role markdown.page

## UltraCanvas/include/UltraCanvasSpreadsheetChart.h
## UltraCanvas/core/UltraCanvasSpreadsheetChart.cpp
DrawSpreadsheetChart takes the sheet's colour and an ink (SpreadsheetChartInk): charts on a dark sheet

## UltraCanvas/core/UltraCanvasSpreadsheet.cpp
SetStyle drops the cached charts, which are drawn for the sheet's colour

## UltraCanvas/core/UltraCanvasSpreadsheetChartGallery.cpp
The pictures stand on the theme's sheet colour

## UltraCanvas/core/UltraCanvasRichDocumentChart.cpp
Charts of the older element family take a dark page's ink (OnDarkPage, InkOf); a gauge follows the page, not the application's theme; jitter points in the series' colour

## UltraCanvas/include/Plugins/Charts/UltraCanvasJitterPlotElement.h
## UltraCanvas/Plugins/Charts/UltraCanvasJitterPlotElement.cpp
customColor is transparent unless set - it was opaque black and covered SetPointColor; axes, labels and the average line in axisColor

## UltraCanvas/Plugins/Charts/UltraCanvasNestedAreaChart.cpp
Labels outside the shapes and the legend in axisColor

## UltraCanvas/include/Plugins/Charts/UltraCanvasQuadrantChart.h
## UltraCanvas/Plugins/Charts/UltraCanvasQuadrantChart.cpp
SetTextColor, SetPlotBorderColor: the chart on a ground its greys do not read on

## UltraCanvas/include/Plugins/Charts/Engine/Charts/UltraCanvasEngineDivergingBarChart.h
## UltraCanvas/Plugins/Charts/Engine/Charts/UltraCanvasEngineDivergingBarChart.cpp
Average lines lighter than the bars where the chart's words are light

## UltraCanvas/Plugins/Charts/Engine/Charts/UltraCanvasImportancePerformanceChart.cpp
The factor names' box turns dark where the chart's words are light

## UltraCanvas/include/Plugins/Diagrams/UltraCanvasSankey.h
## UltraCanvas/Plugins/Diagrams/UltraCanvasSankey.cpp
SetColors: ground, words and node outline one by one

## UltraCanvas/Plugins/Diagrams/UltraCanvasParliamentDiagram.cpp
A transparent ground stays transparent in the dark theme

## UltraCanvas/include/Plugins/Diagrams/UltraCanvasWordCloudDiagram.h
## UltraCanvas/Plugins/Diagrams/UltraCanvasWordCloudDiagram.cpp
SetTitleColor, GetColorPalette

## Tests/OpenedPanelShadowTest.cpp
New: every panel a control opens has the menu's shadow and the theme's look, in light and dark

## Tests/MarkdownDisplayTest.cpp
The style from the theme and a view that follows it

## Tests/SpreadsheetChartDrawTest.cpp
Every chart type on a dark page, a grid's chart while the theme changes, a gauge on paper

## Tests/ScrollbarShapeTest.cpp
The Markdown view's bar is the theme's like the others'

## UltraCanvas/Plugins/Text/UltraCanvasMarkdown.cpp
## UltraCanvas/include/Plugins/Text/UltraCanvasMarkdown.h
Bold, italic, strikethrough, code and links are drawn as such and wrap, in every block; links can be pointed at and clicked

## Tests/MarkdownDisplayTest.cpp
Formats inside a line against the same words laid out by hand, and links under the pointer

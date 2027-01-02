- **The Markdown view, charts on a spreadsheet and opened lists follow the
  theme.** Three places were left where a dark look showed a light patch, or
  where one control looked different from the next:
  - **The Markdown view** (`UltraCanvasMarkdownDisplay`) was a white page with
    dark text in every theme. It now takes its page, text, headings, code
    blocks, quotes, rules and links from the theme
    (`MarkdownStyle::FromTheme`) and changes with it; links and code are
    darkened or lightened until they read on the page, 4.5 : 1, or 7 : 1 in
    high contrast. A style set by hand stays, and a theme can name the page
    (`markdown.page`).
  - **A chart on a spreadsheet** stood on a white box on a dark sheet. It now
    stands on the sheet's colour, with its words, axes and lines in the
    sheet's text colour - all 50 and more types, those the chart engine draws
    and those with an element of their own (funnel, Sankey, treemap, Gantt,
    calendar, contour ...). The chart gallery's pictures do the same, and so
    does a chart of those other kinds in a Word document on a dark page. Print,
    PDF and the file are unchanged, white paper in the document's colours.
  - **An opened list had no drop shadow, a menu had one.** A dropdown's list,
    suggestions, a font list, a text area's completions, the calendar and the
    time panels now have the menu's (`PopupShadow::Opened`). It is the window
    that paints it, so it shows where popups are drawn into their window: in
    the browser, on Android and with `SetPopupsInOwnWindows(false)`; a popup in
    a window of its own has the system's, as a menu there always had.
- **A menu or completion list kept between two openings stayed in the old look
  after the theme changed.** While closed it is in no window, so the change
  passed it by: both now take the theme each time they open. A menu's shadow
  changes with the look too - the light one's could hardly be seen in the
  dark - unless its style states a colour.
- **A gauge printed from an application with a dark theme came out in the dark
  look's colours on white paper**: on a document's or a sheet's chart the page
  decides, not the theme.
- **A jitter plot drew its points black whatever colour it was given**:
  `SetPointColor` and the default blue were covered by a colour override that
  was meant to be off and was opaque black. In a document or on a spreadsheet
  the points of a jitter plot and a box plot are now in the series' colour.
- New: `UltraCanvasSankeyDiagram::SetColors`, `UltraCanvasQuadrantChart::SetTextColor`
  and `SetPlotBorderColor`, `UltraCanvasWordCloudElement::SetTitleColor` and
  `GetColorPalette` - for these charts on a ground that is not white.

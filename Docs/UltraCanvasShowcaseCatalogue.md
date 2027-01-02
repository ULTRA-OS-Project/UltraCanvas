# UltraCanvas showcase catalogue - every element, chart, diagram and format by name

Every element, format, chart, diagram, infographic, widget, tool and module
the DemoApp shows, by its name, with the variants its page demonstrates.
Use it to see at a glance what UltraCanvas and ULTRA OS can do. To find the
class and header for an element, look it up in the element catalogue,
[`UltraCanvas/UltraCanvasUIElements.md`](UltraCanvas/UltraCanvasUIElements.md),
which is the authoritative list for programming.

One entry per page of the DemoApp's component tree
(`Apps/DemoApp/UltraCanvasDemo.cpp`), with its description and then the
variants the page shows. Pages commented out there are left out; a page
registered twice, for a build with a plugin and one without, is listed
once. The tree's last category, *Dependencies & Third Party*, is not here:
it is one page showing [Dependencies.md](Dependencies.md).

**Generated** by `scripts/generate_showcase_catalogue.py` from the DemoApp's
source - do not edit it by hand. After adding, renaming or removing a demo
page, run the script and commit this file; CI runs it with `--check`.

## Contents

- [Counts](#counts)
- [Basic UI elements](#basic-ui-elements)
- [Complex UI elements](#complex-ui-elements)
- [Bitmap formats](#bitmap-formats)
- [Vector graphics](#vector-graphics)
- [Charts](#charts)
- [Diagrams](#diagrams)
- [Infographics](#infographics)
- [3D graphics](#3d-graphics)
- [Audio elements](#audio-elements)
- [Video elements](#video-elements)
- [Documents](#documents)
- [Tools](#tools)
- [Widgets](#widgets)
- [ULTRA OS modules](#ultra-os-modules)

## Counts

| Category | Pages |
|---|---|
| Basic UI elements | 32 |
| Complex UI elements | 4 |
| Bitmap formats | 11 |
| Vector graphics | 6 |
| Charts | 36 (34 chart types and the 2 chart-engine pages) |
| Diagrams | 26 |
| Infographics | 6 |
| 3D graphics | 2 |
| Audio elements | 2 |
| Video elements | 2 |
| Documents | 10 |
| Tools | 7 |
| Widgets | 13 |
| ULTRA OS modules | 18 |
| **Total** | **175** |

Diagrams and infographics together are 32 diagram types.
Many pages show several variants, so the number of distinct looks is far
higher than the number of pages.

## Basic UI elements

The everyday controls every application is built from.

1. **Menus**: Various menu types and styles. Variants: Context Menu, Main Menu Bar, Popup Menu, Submenu Navigation, Checkbox/Radio Items, Styled Menus.
2. **Toolbar**: Tool and action bars. Variants: Horizontal Toolbar, Vertical Toolbar, Ribbon Style.
3. **Tabs**: Tabbed interface containers. Variants: Top Tabs, Side Tabs, Closable Tabs.
4. **Split Pane**: Resizable horizontal/vertical pane splitter (VSCode-style). Variants: Horizontal Split, Vertical Split, Nested Splits, Splitter Handles, Split Line Action Icons.
5. **Layout System**: Box, Grid, and Flex layout examples. Variants: Vertical Box Layout, Horizontal Box Layout, Grid Layout, Flex Layout.
6. **Segmented Control**: Compact control for selecting between mutually exclusive options. Variants: Bordered Style, iOS Style, Flat Style, Bar Style, Toggle Mode, FitContent Width.
7. **Group Box**: Titled container that frames a set of child elements. Variants: Framed Style, Header Style, Flat Style, Title Alignment, Checkable Group, Collapsible Group.
8. **Tooltips**: Hover tooltips: plain text, inline markup and structured content. Variants: Plain Text, Inline Pango Markup, Title + Label/Value Table, Color Swatch Rows, Bullet List + Separator, Light/Custom Style Presets.
9. **Text Input**: Text input fields with validation and formatting. Variants: Single Line Input, Multi-line Text Area, Password Field, Numeric Input, Clear / "Reset" Button in the Field.
10. **AutoComplete**: Text input with auto-complete suggestions. Variants: Static Items, Dynamic Provider, Interactive Demo.
11. **Label**: Text display with formatting and styling. Variants: Basic Label, Header Text, Status Label.
12. **Button**: Interactive buttons with various styles and states. Variants: Standard Button, Icon Button, Toggle Button, Three-Section Button.
13. **Dropdown / ComboBox**: Dropdown selection controls. Variants: Simple Dropdown, Editable ComboBox, Multi-Select.
14. **Checkbox / Radio / Switch**: Interactive checkbox controls with multiple states and styles. Variants: Standard Checkbox, Tri-State Checkbox, Switch Toggle, Radio Button.
15. **Slider**: Range and value selection sliders. Variants: Horizontal Slider, Vertical Slider, Range Slider.
16. **Spinner / SpinBox**: Select a value with up/down (or left/right) arrow buttons, arrow keys, the mouse wheel, or by typing. Variants: Integer Spinner, Decimal Spinner, List / Value Cycle, Horizontal Stepper.
17. **Scrollbars**: Standalone scrollbars: preset styles, colour options, corner-radius / end-shape control and a custom SVG handle. Variants: Preset Styles, Colour Options, Corner Radius / End Shape, Custom SVG Handle, Horizontal Orientation.
18. **Breadcrumb**: Hierarchical path navigation with clickable segments. Variants: Default Style, Compact Style, Pills Style, File Explorer Style, Web Docs Style, Separator Styles, Dropdown Items, Icons, Live Navigation, Collapse Overflow, Ellipsize Overflow, ShrinkText Overflow, Rounded Strip.
19. **Gauges**: Mode-driven gauges: analog dials, progress/LED bars, circular rings, batteries, thermometers, clocks and digital panels. Variants: Round Gauges, Progress & Linear, Specialized, Analog, Clocks.
20. **Alert / Message Box**: Modal, always-on-top alert dialogs (info, success, warning, error, confirm). Variants: Info / Success, Warning / Error, Confirm (Yes/No), Rich (details / buttons).
21. **Notification Toast**: Non-modal notifications in a screen corner, never focused, gone by themselves - how ULTRA OS shows every application's notification. Variants: The element, On the screen (host), Updates in place, Toast or Alert?.
22. **Pagination**: Page-navigation strip with ellipsis windowing, compact and simple modes. Variants: Numbered / Ellipsis, From Item Count, Compact, Simple.
23. **Rating**: Star/shape rating with half steps and custom SVG on/off/half symbols. Variants: Stars (whole / half), Circle / Square, Read-only, Custom SVG symbols.
24. **Stepper / Wizard**: Multi-step progress indicator: numbered/icon/dot markers, horizontal & vertical, linear & non-linear. Variants: Horizontal Wizard, Descriptions / Error, Vertical, Dot / Non-linear.
25. **Chip / Tag Input**: Compact chips (filled/outlined/closable/selectable) and a wrapping tag/token input field. Variants: Filled / Outlined, Closable, Filter (selectable), Tag Input.
26. **Chip Group**: A row of chips with one selection rule: single (categories, filters) or multiple (tags). Variants: Single selection, Single, none allowed, Multiple selection.
27. **Card**: A raised surface with header, content and a row of real buttons; clickable, highlighted, selected. Variants: Header, content, actions, Clickable surface, Highlighted / Selected.
28. **Collapsible Panel**: A panel that folds to its header strip: chevron, title, detail text, header buttons, a resizable top edge. Variants: Fold / unfold, Header buttons, Bottom dock, resizable.
29. **Tool Panel Stack**: A column of tool panels beside a document: context panels, an order of the user's own, an icon rail with flyouts, editable value rows. Variants: Panels and value rows, Context panel, Icon rail and flyouts.
30. **Sidebar Navigation**: The navigation column of a window: sections of items with icon, label and badge; keyboard; compact mode. Variants: Sections and badges, Compact mode, Keyboard.
31. **Badge**: Count / status indicators: coloured pills, dots, and overlay badges anchored to icons. Variants: Status Pills, Count (99+), Status Dots, Overlay on Icon.
32. **Busy Indicator**: "Working on it" with no percentage: a turning ring, two counter-turning rings, swelling dots, a sliding bar, a pulsing circle or a ring of circling dots. Variants: Ring, Dual Ring, Dots, Bar, Pulse, Dot Ring.

## Complex UI elements

Larger elements with an engine of their own.

1. **Advanced Text Area**: Advanced text editing with syntax highlighting. Variants: C++ Syntax Highlighting, Python Syntax Highlighting, Pascal Syntax Highlighting, Line Numbers Display, Theme Support.
2. **Tree View**: Hierarchical data display with icons. Variants: File Explorer Style, Multi-Selection Tree (arrow expanders), Debugger Variables (columns), Connecting Lines (none / dotted / solid), Checkable Nodes.
3. **Spreadsheet engine**: Editable spreadsheet grid with an Open button that loads .ods/.csv files. Variants: Sample Data, Open ODS / CSV.
4. **List View**: Model-view-delegate lists: columns, styling, icons, tooltips, a custom-delegate dashboard. Variants: Simple List, Detail View (columns + header), Styled List, Icon List, Domain Dashboard (custom delegate).

## Bitmap formats

Bitmap pictures the framework reads and shows, through libvips.

1. **PNG Images**: PNG Image display and manipulation. Variants: PNG/JPEG Display.
2. **JPEG Images**: JPEG Image display and manipulation. Variants: PNG/JPEG Display.
3. **AVIF Images**: AVIF next-gen format with superior compression and HDR support. Variants: Modern Formats.
4. **WEBP Images**: Google WebP format with excellent compression and web optimization. Variants: Modern Formats.
5. **HEIF/HEIC Images**: HEIF high efficiency format with HEVC compression. Variants: Modern Formats.
6. **JPEG XL Images**: JPEG XL: lossy and lossless, HDR, and lossless JPEG recompression. Variants: Modern Formats.
7. **GIF Images**: GIF animated format with 256 color palette. Variants: Animation Support.
8. **TIFF Images**: TIFF professional format for archival and print. Variants: Professional Formats.
9. **BMP Images**: BMP Windows native bitmap format. Variants: Legacy Formats.
10. **QOI Images**: QOI Image display and manipulation.
11. **Image Performance Test**: Benchmark image loading, decompression, and rendering speed. Variants: Full Pipeline Test, Decompress + Draw Test, Draw Only Test.

## Vector graphics

Vector drawings the framework reads and draws, from SVG to CorelDRAW, Xara and AutoCAD.

1. **SVG Graphics**: Scalable vector graphics rendering. Variants: SVG File Display, Interactive SVG, SVG Animations.
2. **CDR Images**: CDR (CorelDraw) images display and manipulation.
3. **XAR Images**: XAR Image display and manipulation.
4. **EPS Images**: EPS (Encapsulated PostScript) display via the built-in PostScript interpreter.
5. **DWG / DXF Drawings**: AutoCAD drawings decoded natively (R13 to R2018) through the Vector plugin's converter matrix.
6. **AI Artwork**: Adobe Illustrator .ai artwork - the Vector plugin's AIConverter reads Illustrator's art language out of the file's private data, with the PDF engine for PDF-compatible files.

## Charts

Data charts. The *Chart Engine* pages are not chart types: one shows how to write a new chart type on the shared engine, the other compares it with the charts it replaces.

1. **Chart Engine**: The shared chart engine on one minimal bar chart: projections, axis scales (linear / log / symlog), grid, limiters, legend, label plan, tooltips and animation, all switchable live.
2. **Chart Engine Comparison**: Every chart ported to the chart engine next to the legacy chart it replaces, on the same data: line, area, cumulative flow, scatter, bubble, waterfall, diverging, population, dumbbell, Mekko, financial, heatmap, radar, radial bar, pie and polar.
3. **Line Chart**: Line chart data visualization. Variants: Control Chart (X-bar-R, I-MR).
4. **Bar Chart**: Bar chart data visualization.
5. **Scatter Plot Chart**: Scatter plot chart data visualization.
6. **Area Chart**: Area chart data visualization.
7. **Pie Chart**: Pie chart data visualization.
8. **Radar Chart**: Radar / spider chart data visualization.
9. **Parallel Coordinates**: Multi-dimensional records as polylines across parallel axes.
10. **Candlestick Chart**: Stock market OHLC and candlestick charts. Variants: OHLC Bar Chart, Heikin-Ashi Chart, Volume Analysis, Multi-Market View.
11. **Diverging Bar Charts**: Likert scale and population pyramid charts. Variants: Likert Scale, Population Pyramid, Tornado Chart.
12. **Waterfall Charts**: Cumulative flow visualization. Variants: Revenue Flow, Cash Flow with Subtotals, Performance Impact.
13. **Mekko Chart**: Marimekko / mosaic chart with variable-width stacked columns. Variants: Market Share by Sector, Product vs Region Sales Mix, Bar-Mekko Absolute Mode.
14. **Nested Chart**: Nested proportional area comparison chart. Variants: Rectangle Mode, Circle Mode, Theme Showcase.
15. **Population Chart**: Population chart data visualization.
16. **Sunburst Chart**: Hierarchical radial partition charts with drill-down zoom, depth shading, partial sweeps and auto-fitting labels. Variants: Three-Level Sales Hierarchy, Demographic Sunburst, Partial-Sweep Fan, Depth-Limited Overview.
17. **Chord Chart**: Directed flows between categories: throughput-sized arcs, proportional bezier ribbons, hover isolation and flow tooltips. Variants: Global Merchandise Trade, Asymmetric Migration Corridors, Project Phase Handovers, Cross-Team Handovers.
18. **Radial Bar Chart**: Value-driven rays around a circle: bar and line styles, cap shapes, gradient fade, ring guides and peak labels. Variants: Multi-Sensor Radial Bars, Geographic Radial Lines, Partial-Sweep Fan, Arrow Rays / Manual Range.
19. **Circular Progress Chart**: Angle-encoded progress: concentric rings, single ring and progress pie with tracks, tip callouts, centre disc and legend. Variants: Circular Infographic Rings, Stacked Start Labels, Completion Ring & Progress Pie, Donut KPI Pie.
20. **Gantt Chart**: Project schedules with task table, hierarchy, dependencies, milestones, progress, critical path and design presets. Variants: Design Studio (all options), Modern Design, Professional / Critical Path, Classic Print Style, Soft Pastel Style, Minimal Project Table, Dark Theme, Palette Gallery.
21. **Timeline Chart**: Chronological timeline: milestones and spans to scale, packed or in swimlanes. Variants: Modern, Classic, Minimal, Roadmap, Dark, Swimlanes.
22. **Polar Chart**: Angle/radius plots: scatter, line, spline, area and column series with categorical or numeric angle axes, tolerance bands, stacking and dual angle axes. Variants: Polar Scatter, Dual Angle Axis Curves, Overlapping Polar Areas, Categorical Spline Area, Radial Tolerance Bands, Stacked Polar Columns.
23. **Heat map**: Heatmap, spectrogram, calendar & hexbin variants. Variants: Interactive Heatmap, Spectrogram (STFT), Calendar Heatmap, Hexbin Density, Job Gains & Losses.
24. **Contour Chart**: Isolines, filled contour bands, kernel-density contours of a point cloud, inline labelled curves, zoom/pan with crosshair read-out, and 3D contour surfaces (software painter's algorithm and the UC OpenGL element) with isolines traced onto the terrain. Variants: Interactive Contour, Filled + Labels, Density (KDE), Line Contour, Dark Density, 3D Bands (software), 3D Terrain (software), 3D Surface (UC OpenGL).
25. **Jitter chart**
26. **Waveform Chart**: Audio amplitude min/max envelope with RMS overlay, a click-to-seek playhead, and a selectable display range (not in the browser build). Variants: Filled / Outline / Bars, RMS Overlay, Display Range, Click-to-seek Playhead.
27. **Spectrogram Chart**: STFT time x frequency analysis of audio signals with every transform and display option adjustable live (not in the browser build). Variants: Sample Track & Synthetic Signals, FFT Size & Overlap, Window Functions, Magnitude & Dynamic Range, Frequency Cap & Colour Maps.
28. **Audio Analysis Charts**: Spectrum plot, amplitude envelope and correlogram built with the generic area / bar chart elements (not in the browser build). Variants: Spectrum Plot (Averaged FFT), Amplitude Envelope (RMS), Correlogram (Autocorrelation).
29. **Dumbbell Chart**: Paired value comparison with connected dots - gender gaps, before/after studies and min/max ranges. Variants: Social Media by Age & Gender, Before / After, Min / Max Range, Gap Analysis & Sorting.
30. **Funnel Chart**: Staged process funnels - segmented bars with conversion necks, solid cones, card rows, presentation infographics and horizontal pipelines. Variants: Segmented Funnel, Continuous Cone, Card Rows, Presentation Infographic, Horizontal Funnel, Playground.
31. **Bubble Chart**: Scatter bubbles, packed bubbles, bubble matrix and an OpenGL 3D bubble chart. Variants: Bubble Matrix (Mrs. President), Scatter Bubbles (Travel Concerns), Packed Bubbles, Hierarchical Packing, Bubble Timeline, 3D Bubbles (OpenGL).
32. **Importance-Performance Chart**: Slack's importance-performance matrix: service factors over urgent action / improve / appropriate / excess zones. Variants: Slack Zones (smooth), Slack Zones (stepped).
33. **Ternary Chart**: Three-part compositions in a triangle: vote shares, soil texture, alloys - every point's three shares add up to 100%. Variants: Three-Party Votes (anticlockwise), Vote Swings (paths), USDA Soil Texture (regions), De Finetti (bubbles, Hardy-Weinberg curve), Density (2,400 points, contours, zoom).
34. **Histogram Chart**: A picture's histogram: how many pixels have each level of red, green and blue - combined or one channel at a time, linear or logarithmic. Variants: Combined (red, green, blue), Red, green or blue channel, Luminosity.
35. **Ridgeline Chart**: One curve per row on its own baseline, rising over the rows above: how a value is spread in each of many groups (a joyplot). Variants: Word ratings (densities of the answers), Times of day (curves, each to its own peak), Sleep (two series, a 24-hour axis that wraps).
36. **Spiral Chart**: A time series wound along a spiral, one turn per period, so a daily, weekly or yearly rhythm lines up from the centre outward. Variants: Temperatures (a year a turn, ribbon), Website visits (a week a turn, band).

## Diagrams

Diagrams for structure, flow and relations.

1. **Sankey Flow**: Interactive flow diagrams showing relationships and value distributions. Variants: Energy Flow, Financial Flow, Web Traffic, Custom Data, Performance Test.
2. **Flow chart**: Interactive flowchart with decision points.
3. **PERT chart**: Project network with critical path analysis, node designs and palettes.
4. **Venn Diagram**: Interactive Venn diagram for set visualization.
5. **Parliament Diagram**: Legislature seat chart: hemicycle, horseshoe, circle, Westminster benches and grid layouts with majority marker, legend and coalition building. Variants: Bundestag, European Parliament, House of Commons, Coalition Builder.
6. **Packet Diagram**: Bit-accurate protocol header and frame structure: RFC word grid with fields wrapping across rows, proportional byte strips, layer brackets, bit and byte rulers, word gutters, dimension rails, stacked flag bits, sub-fields, and a Mermaid-compatible text spec. Variants: TCP/IP Stack, Rails + Payload, RFC Monochrome, Proportional Strip, Byte Columns + Values, Text Spec (Mermaid).
7. **Word Cloud**: Frequency word cloud with shapes, masks and center image.
8. **Dendrogram**: Interactive dendrogram / phylogenetic tree visualization.
9. **TreeMap**: Hierarchical TreeMap data visualization.
10. **Block Diagram**: Interactive block diagram with shapes and connections.
11. **Node Diagram**: Network/graph visualization with nodes and edges.
12. **Force-Directed Tree**: Radial tree visualization for file systems inspired by Gource.
13. **Git Graph**: Commit graph: git-flow swimlanes, branch operations and the repository lane view.
14. **Adjacency Diagram**: Architectural Adjacency Diagram.
15. **Arc Diagram**
16. **Compositor Diagram**: Node-based compositor with subgraph, visual scripting, and feature playground. Variants: Image Compositor, Subgraph / Groups, Visual Scripting, Feature Playground, Logic Diagram, Marketing Funnel.
17. **Quadrant Chart**: Strategic 2x2 matrices: SWOT, BCG, Eisenhower, risk, priority and custom quadrants. Variants: SWOT Analysis, BCG Matrix, Eisenhower Matrix, Risk Matrix, Priority Matrix, Custom Quadrants.
18. **Mind Map**: Rooted topic tree with balanced, logic, org chart and radial structures, editing and collapse. Variants: Editable map, Logic chart, Radial, Relationships, Presentation, Themes & structures.
19. **ER Diagram**: Entity-Relationship Diagram. Variants: Internet Sales (Chen + crow's foot), Dense Schema (attribute haloes), Student / Course (annotated), Hospital (pastel, spine layout), Academic (min,max + ternary), Crow's Foot (physical schema), Relational (min,max + arrowheads), IDEF1X (key compartment, FK1/FK2).
20. **Sequence Diagram**: UML sequence diagram: lifelines, execution bars, seven message forms, combined fragments and PlantUML/Mermaid export. Variants: Card Game, User Login, Authentication, Online Shop (loop + alt), Lifecycle (create/destroy), UltraCanvas Event Flow.
21. **Class Diagram**: UML class diagram: compartment boxes, seven relationship kinds, automatic layout and C++ reverse engineering. Variants: Banking System, Interfaces, Service Metadata, Domain Model, Reverse Engineered.
22. **Requirement Diagram**: SysML requirement diagram: compartmented requirements, containment trees and traceability relationships. Variants: HybridSUV (compartments), Specification + callout, SysML taxonomy + legend, Smart Home traceability, Coverage + compartments, Mermaid import + editing, ReqIF + overlays.
23. **Matrix Diagram**: Relationships between two to four ordered lists, marked from a named scale and rolled up into weighted row and column totals. Variants: L-Shaped, T-Shaped, Weighted (QFD), X-Shaped, Y-Shaped, House of Quality, C-Shaped (Cube).
24. **Kanban Board**: Workflow boards with WIP limits, swimlanes, drag & drop, a built-in card editor, Mermaid text definitions and design presets. Variants: Interactive Editor, Sticky Notes, Poster, Schematic, Timeline / Swimlanes, Dark Theme, Text Definition, Cumulative Flow.
25. **Pyramid Diagram**: Level hierarchies - extruded 3D tiers, colour ribbon and icon callouts, outlined and flat presentation layouts, and area-proportional data pyramids with a reference shape. Variants: 3D Ribbon Pyramid, Spectrum 3D, Outline Hierarchy, Flat & Minimal, Alternating Infographic, Data Pyramid, Playground.
26. **Ticker Board**: Labels, values and changes crawling across a band: set in a font, or lit on a 5x7 LED dot grid that the text steps across. Variants: Market Quotes, LED Sign, Live Dot-Matrix Quotes, Headline Crawl.

## Infographics

Diagrams made for presenting.

1. **SWOT Diagram**: Classic four-panel SWOT analysis infographic with six design presets. Variants: Corner Badges, Classic Matrix, Cards, Center Diamond, Rows, Columns.
2. **Fishbone Diagram**: Ishikawa cause-and-effect analysis with eight design presets, category checklists and Mermaid ishikawa-beta interchange. Variants: Spine Chips, Classic, Bracket, Crossed Ribs, Chevron Spine, Columns, Vertical, Compact.
3. **Timeline Diagram**: Narrative timeline infographic with ten design presets. Variants: Bar, Line, Alternating, Cards, Vertical, Serpentine, Hanging, Chevron, Steps, Wave.
4. **Circular info graphic**: Concentric rings of styled cells with value tracks, decorative rings, group outlines and cross-ring connections. Variants: Corporate Hierarchy, Technology Ecosystem (270°), Multi-Track Genomic Style, Decorative Mandala.
5. **Circle diagram**: Hub-and-spoke nodes threaded onto a backbone ring, each with a fan of satellites on leader lines. Variants: Satellite Wheel, Banded Wheel, Node Count Sweep, Outside Labels.
6. **Performance Matrix**: 9-box, performance vs potential, performance management and talent review matrices: named categories where two rated axes cross. Variants: Calibration (move people, open and save files), 9-Box (Grid), Performance vs Potential (Tiles), Performance Management (Header Tabs), Talent Review (Cards), Skill / Will.

## 3D graphics

OpenGL surfaces and 3D models.

1. **OpenGL 3D support**: 3D models, shader playground, and a Zarch-style simulation.
2. **STL 3D Models**: Stereolithography meshes (ASCII and binary) read by the self-contained STL loader and shaded in an orbiting OpenGL view (not in the browser build).

## Audio elements

Playing and metering sound.

1. **Audio Player**: Audio playback and waveform display (not in the browser build). Variants: FLAC Support, MP3 Playback, Waveform Visualization.
2. **Level Meter / VU Strip**: Three-zone VU meter and scrolling waveform strip with themeable colours, driven by playback, synthetic or manual levels (not in the browser build). Variants: Three-zone VU Meter, Scrolling Waveform Strip, Custom Colour Themes, Live Playback Levels, Manual Control & Reset.

## Video elements

Playing and cutting video.

1. **Video Player**: Video playback and recording (not in the browser build). Variants: MP4 Playback, Camera Recording, Custom Controls.
2. **Video Timeline**: A media timeline to edit: clips on tracks under a ruler, trim, reorder, split, transitions, markers, beats, a playhead; every edit reported, never applied. Variants: Magnetic main track, free lanes, Trim, split, transitions, Light and dark palettes.

## Documents

Text, word-processing, presentation and e-book documents the framework opens, shows and edits.

1. **Markdown**: Markdown document rendering.
2. **Text Documents**: Plain text and source-code file rendering via UltraCanvasTextArea's syntax renderer.
3. **WYSIWYG Editor**: Formatted documents edited as they look — the caret sits in rendered text and bold is a state of the selection, over the same UCRichDocument the ODT/DOCX/LaTeX readers produce. Variants: Character formatting, Paragraph styles & lists, Tables, rules & pictures, Open & save .odt / .docx, Read-only preview.
4. **WYSIWYG — Chinese, Arabic & Myanmar**: The WYSIWYG editor on Chinese, Arabic and Myanmar text: Chinese lines break between any two characters, Arabic paragraphs run right to left, Myanmar syllables are shaped from stacked letters, and one line can mix both directions.
5. **eBook Reader**: EPUB/FB2/MOBI/TXT reading with chapters, TOC, themes and font scaling rendered natively through the CSSLayout engine. Variants: EPUB 2 / EPUB 3, FictionBook 2 (FB2), Kindle (MOBI / AZW), Plain Text.
6. **LaTeX Documents**: LaTeX documents typeset live from source by the UltraCanvas math engine — rendered output and source per document.
7. **PDF Documents**: PDF document viewing, navigation, zoom & search.
8. **ODS Documents**: OpenDocument Spreadsheet (.ods) viewing & editing: opens the bundled media/docs/spreadsheet.ods demo in the Spreadsheet widget with live SUM totals, and loads any .ods/.xlsx/.csv via a file dialog.
9. **Word Documents (.docx, .doc, .odt)**: Word (.docx, and Word 97-2003 .doc) and OpenDocument Text (.odt) documents shown read-only in the WYSIWYG view, in their own page size, margins, headers and footers: media/docs/document.odt on entry, any other through the file dialog. Variants: Word (.docx), Word 97-2003 (.doc), OpenDocument Text (.odt).
10. **Presentations (.pptx, .ppt, .odp)**: PowerPoint (.pptx, and PowerPoint 97-2003 .ppt) and OpenDocument (.odp) decks: the slides in the slide editor, the slide sorter, a slide show with transitions in the page or full screen, and Save As .pptx or .odp. Variants: PowerPoint (.pptx), PowerPoint 97-2003 (.ppt), OpenDocument Presentation (.odp), Slide sorter, Slide show.

## Tools

Codes, recognition and rendering tools.

1. **QR code**: QR code generator and decoder.
2. **Bar code**: 1D barcode widget — 12 symbologies. Variants: Code 39, Code 93, Code 128 / GS1-128, EAN-13 / EAN-8, UPC-A / UPC-E, ISBN-13, ITF / ITF-14, Standard 2 of 5, Codabar, MSI Plessey, Pharmacode.
3. **OCR**: Optical Character Recognition.
4. **Vectorizer**: Raster image to SVG vector tracer.
5. **Text Rendering**: Configure text antialiasing, hinting style, and hint metrics.
6. **Spell checker and auto-correction**: Misspelled words are marked, and corrected as you type. A space in the wrong place is put right too (not in the browser build).
7. **Translation**: Texts translated on this computer: no server, no account, and no text leaves it (not in the browser build).

## Widgets

Ready-made assemblies of elements for a whole task.

1. **Vector Editing**: Edit a vector drawing on an UltraCanvasVectorCanvas: select, move, scale, rotate, draw, undo, group, gradients.
2. **Menus and Toolbars**: One editor for a program's menus and toolbars: command registry, groups, live Apply.
3. **Settings Window**: A settings window from the framework's kit: the tree of pages, the page skeleton and the controls in one type scale, with Restore defaults per page.
4. **Localisation Editor**: Every set an application's texts come from in one grid: edit, take a base set, promote, demote, save.
5. **Colour Picker**: HSV colour wheel with saturation/value square, preview swatches, hex input, HSV/HSL/RGB channel sliders and alpha; hue x lightness field and colour + intensity + transparency slider styles. Variants: Full Picker (Wheel + Sliders), HSV / HSL / RGB Modes.
6. **Colour Palettes**: Palette rows under a colour picker: a gallery of colour schemes (up to 256-colour GIF palettes) behind +, - to remove a row, and a right click that edits one entry. Variants: Under a Colour Picker, Several Palettes, Indexed (GIF) Palettes.
7. **Profile Picture**: A person's picture in a circle or their initials on a colour; choose a picture, place it in the crop dialog, change or remove it. Variants: On a Profile Page, Sizes and Initials, The Cropper.
8. **Date Picker / Calendar**: Calendar widgets covering single, range, multiple and week selection. Variants: Dropdown Calendar, Inline Calendar, Date Range, Multiple Dates, Keyboard / Text Entry, Hotel Stay / Blocked Dates, Multi-Month / Scroll.
9. **Time Picker**: Time-of-day field with hour/minute/second spinners, 12/24h and AM/PM. Variants: 24-Hour, 12-Hour AM/PM, With Seconds, Minute Step / Constraints, Clock Dial (24h / 12h AM-PM).
10. **Media Viewer**: Comprehensive media viewer for images, documents (PDF), audio and video: folder browsing, next/previous (arrows or mouse, even while zoomed), slideshow with transitions, manual + automatic zoom, rotation, mirroring, gamma / brightness / colour correction, auto-optimise, sharpening, save-as and a detailed info popup. PDFs render via UltraCanvasPDFView and audio/video via the player elements. Drag a folder or files onto it.
11. **Slideshow**: Timed image slideshow with info text panel and selectable indicator styles. Variants: Bars Indicator, Dots Indicator, Progress Bar, Story Bars, Counter, Thumbnails, Labels.
12. **Album**: Photo / video / music album with selectable layout designs, crop / zoom / stretch fitting, action icons and visitor / edit / admin modes. Variants: Uniform Grid, Justified, Masonry, Mosaic, Filmstrip, Cards.
13. **Filer**: Folder-content widget with details / list / thumbnail / bar-size / treemap view types, sorting by name / size / type / dates, hover icon menu and a full file context menu (Copy, Cut, Delete, Duplicate, Rename, New, Display, Open with, Compress, Extract, Print, Extras, Settings). Variants: Details, List, Thumbnails (S/M/B/XL), Bar size, Treemap, Force-directed tree (planned), 3D (planned).

## ULTRA OS modules

The modules beside the UI framework, each shown at work on a page of its own.

1. **Audio FX**: AudioFX - volume and dynamics, filters and EQ, delay and reverb, time and pitch applied to a sound, played against the original (not in the browser build).
2. **File Loader**: FileLoader - every format a program opens and saves, by kind, with its details; a file opened and saved through the same dialogs every application uses.
3. **Localisation**: UltraLocalisation - Tr, TrC, TrN and TrF in a picked language, with the layer that answered each; the catalogue files of the three layers.
4. **Theme**: UltraCanvasTheme - the roles of the current theme, what it follows and what the host said, the fonts by role, elements following it, Appearance.conf.
5. **IODeviceManager support**: IODeviceManager - the printers, scanners and cameras on this computer, shown by the DeviceExplorer application's panel.
6. **Pixel FX**: PixelFX - colour adjustments, blur and sharpen, edge detection, morphology and blend modes applied to a picture.
7. **Smart Home module**: UltraCanvas Smart Home Module.
8. **System dialogs**: ULTRA OS system dialogs — File Open, File Save, Select Folder, Print, messages and input, as ULTRA OS or native dialogs. Variants: File Open / Open multiple, File Save, Select folder, Print settings / test page, Messages and input.
9. **Ultra AI**: Ultra AI Module.
10. **Ultra Cloud**: Ultra Cloud Module — cloud accounts, uploads and share links (Nextcloud/ownCloud, WebDAV, Dropbox, OneDrive, Google Drive).
11. **Ultra Crypt**: Ultra Crypt Module — hashing, HMAC, AEAD, key derivation and secure random for every ULTRA OS module.
12. **Ultra Database**: Ultra Database Module — named connections, parameterized queries, transactions and migrations over SQLite (Stage 1).
13. **Ultra Message**: Ultra Message Module — the message channel and its Message Centre: chats, mail and notifications with sources, filters, search and actions. Variants: All / Chats / Mail / System, Sources tree and service chips, Detail pane with actions, Live: post a sample message.
14. **Ultra Net**: Ultra Net Module — overview, documentation and a live remote-resource loader (UltraCanvasFileLoader::LoadFile + UltraNet_HttpGet + UCImageRaster::LoadFromMemory).
15. **Ultra Vault**: Ultra Vault Module — the system-level home for API keys, tokens and passphrases (memory and encrypted-file backends).
16. **Ultra Win**: Ultra Win Module — Windows applications on Linux / ULTRA OS as single native windows (Wine tier).
17. **VideoFX**: VideoFX Module.
18. **VirtualFS**: VirtualFS Module.

#### 2027-01-01 *0.21.0*
- **SVG pictures in .docx, .xlsx and .pptx files now show in older Office
  versions and in other programs.** UltraOffice saves a PNG copy beside each
  SVG picture, as Office does. Excel, Word and PowerPoint 2016 and later still
  draw the SVG.

#### 2027-01-01 *0.20.0*
- **Insert > Picture takes any picture, drawing or 3D model**, in documents,
  spreadsheets and presentations: DXF, CorelDRAW, Xara, Illustrator, a PDF's first
  page, STL, OBJ, STEP ... besides the photo types. What Word, Excel, PowerPoint
  and LibreOffice do not show is made a PNG or JPEG.
  - Such a file dropped on a document or a slide, or copied in a file manager and
    pasted, becomes a picture there; UltraOffice said it could not open it.
- A camera's raw file (NEF, DNG, ARW ...) inserted as a picture is shown by the
  other office programs: it was stored as the TIFF it starts like.
- A large HEIC photo makes a much smaller file: it is stored as JPEG, not PNG.

#### 2026-12-30 *0.19.0*
- **Another edition of UltraOffice can add to its File menu.**
  `UltraOfficeExtension.h`: a feature in a source file of its own adds entries
  that work on the open document, and the build can set the name in the
  title. UltraOffice itself has none and is unchanged.

#### 2026-12-29 *0.18.0*
- **A document's chart has its figures to edit.** The Chart panel (and the
  Layout tab) has *Chart data*: the selected chart's categories and series
  in a small spreadsheet, as a slide's chart has it. OK gives the chart the
  figures typed, as one undo step, and keeps its type, title and legend. A
  double-click on the chart and its right-click menu open it too. Before, a
  double-click on a chart opened an empty text box in its place.
- **Table properties keep a Word table's lines.** Turning on the header row
  of a table with a thick frame round thin inner lines, or changing its
  width or alignment, no longer gives every line the first cell's width and
  colour or every cell the first cell's padding. A width, colour or padding
  chosen in the dialog still goes to the whole table.
- **Pictures in spreadsheets.** Insert > Picture puts a picture file at the
  active cell, named by its file; click it to select it, drag it or its
  handles to move and resize it, and Delete removes it - or *Delete picture*
  while it is selected. Copy, cut and paste take pictures to and from other
  programs, and a workbook saved as .xlsx or .ods keeps them.

#### 2026-12-28 *0.17.0*
- **Settings > Tab style:** six looks for the tabs of the open files, each shown
  by an example - a line below the open tab (as until now, on a strip that sets
  it apart more), a line above it, a filled or an outlined capsule, boxes,
  rounded tabs. A pick shows at once; *Restore defaults* brings the line back.
- The Settings window is a little taller, so that all of them are in view.

#### 2026-12-27 *0.16.0*
- **A space in the wrong place is corrected as you type.** "mor eintelligent"
  becomes "more intelligent", "t he" "the" and "ofthe" "of the", in documents and
  spreadsheets, with *Correct Spelling as You Type* on; Ctrl+Z takes it back. The
  suggestions of a marked word (F7, right-click) offer both words put right.

#### 2026-12-23 *0.15.0*
- **Documents check spelling.** *Check spelling* on the Review tab, or in the
  Review panel, underlines the misspelled words (off until you switch it on, then
  remembered). A right-click or F7 has the corrections; *Spelling* in the same
  menu has the dictionary, the automatic language detection and *Correct Spelling
  as You Type*. A right-click in a document now opens a menu, with Cut, Copy and
  Paste.
- **A replacement list of your own**, for documents and spreadsheets: "mfg"
  becomes "Mit freundlichen Grüßen" as you type (*Spelling → Replacement
  List...*).
- **The closest correction is the first one**: "wich" offers "which" at the top.
- Switching spelling on uses the dictionary chosen last time, and leaves *Detect
  Language Automatically* as it was; both were lost before.
- **Spreadsheets: misspelled words can be corrected as they are entered**
  (*Spelling → Correct Spelling as You Type* in a cell's menu, off until you
  switch it on, remembered). Only where there is no doubt what was meant; undo
  brings the word back.
- **Spreadsheets: F7 opens the corrections of a misspelled word** in the active
  cell, or the nearest one: arrow keys and Enter choose one. The context-menu
  key and Shift+F10 open the cell's menu.

#### 2026-12-22 *0.14.0*
- **Spreadsheets: every calculation checked.** All functions and operators
  were compared with LibreOffice, 5,600 formulas in all, and wrong results
  corrected: numbers in texts, rounding noise in sums, search criteria, dates,
  errors. Where Excel's rules differ from LibreOffice, Excel's hold. Sorting keeps the formulas of a list right, and
  Excel files that share a formula between cells or count dates from 1904 open
  with the right values. See the framework's changelog.
- **The sum and average in the status line** add as `SUM` does, without
  rounding noise and with amounts of money.
- **Spreadsheets: rows and columns, functions, formats and spelling on the
  tools.** *Insert* has rows above, columns left and deleting them; *Data* has
  *Functions* beside SUM, which takes the numbers above or left of the cell by
  itself; *Home* has *Highlight negative numbers*, and the format list ends with
  *Custom format...*; *Review* has *Check spelling* and its dictionary, both
  remembered.
- **Spreadsheets: what the grid learned with it**: amounts with a currency sign
  count in a sum, Delete empties cells, long texts run over empty cells, cut
  cells are pale until pasted, function names and missing arguments are
  suggested while a formula is typed, and columns are wider. See the
  framework's changelog.
- **Settings: the *General* page is called so in every language**; Danish,
  French, German and others showed the word for the number format of that name.
- **Spreadsheet: the functions `ROW`, `COLUMN`, `OFFSET` and `INDIRECT`**, and
  ranges with a calculated end, `=SUM(B2:OFFSET(B10,-1,0))`.

#### 2026-12-22 *0.13.0*
- **A new table is a proper grid.** *Insert table* gave a table whose rows
  were drawn as separate boxes with gaps, and a header row nobody asked for.
  It is now one continuous grid of thin black lines, as wide as the text,
  like a new table in Word or LibreOffice Writer; the lines are the table's
  own, so they print and are saved.
- **Column widths by dragging.** The lines between the columns of a table can
  be dragged, and its right edge: the pointer turns into a left-right arrow
  over them, the columns follow, Escape takes the drag back, and it is one
  undo step.
- **A box for a table's borders, header row and cell background**, in the
  *Table* panel and under *Borders* on the Layout tab: eight designs to pick
  from (among them invisible lines, a frame only and a grid with a header
  row), each line of the selected cells, their rows, their columns or the
  whole table on or off, the lines' style, width and colour, and the cells'
  background. It replaces the panel's *Header row*, *Border width*, *Border
  style*, *Cell shading* and *No shading*.
- **Lists with letters and roman numerals** have buttons of their own beside
  *Bullets* and *Numbering*: a, b, c; A, B, C; i, ii, iii; I, II, III.

#### 2026-12-12 *0.12.0*
- **Pictures can be dropped on and pasted into documents and slides.**
  Picture files dragged from a file manager land where they are let go - in
  the line of a document, on the slide of a presentation - and Ctrl+V takes
  picture files copied in a file manager (they pasted as their paths) and a
  picture on the clipboard: a screenshot, *Copy image* in a browser, a
  selection in a drawing program. A document took no pasted picture, and
  by drop only the types on a fixed list; a slide took no dropped file at
  all.
- **Files dropped on the window open.** A document, spreadsheet or
  presentation dragged from a file manager onto the window - the Start tab,
  the tabs, a toolbar, an open file - opens in a tab of its kind, a template
  as a new untitled one. Nothing happened before.
- **Insert > Picture takes every picture type the build reads** in documents
  and presentations: what an office file does not keep (HEIC, AVIF, TGA, a
  camera's raw file; WebP on a slide) is stored as PNG, so Word, PowerPoint
  and LibreOffice show it. A presentation stored such a file's bytes under
  its own extension, which no other program read; a document stored any
  file chosen, a text file included.
- On X11, pasting while the clipboard held only a picture could fill the
  document with pages of garbage characters (the picture's bytes as text);
  it pastes the picture.

#### 2026-12-12 *0.11.0*
- **The Start tab shows the UltraOffice logo above the name.** The three
  fanned-out pages of the application icon (`media/appicon/UltraOffice.svg`,
  72 px) sit above "UltraOffice" in the title's column on a wide window, and
  above the title on a narrow one. The page's `SetLogo` is the framework's
  (`UltraCanvasStartPage` 1.5.0).
- **The Start tab cut a recent file's name off after two lines, the second
  one in half on Windows.** The name under each picture is now whole at any
  length, in the theme's font and size like the rest of the interface; a
  row of tiles is as tall as its longest name needs, and follows a change of
  the text size while UltraOffice runs. The fix is the framework's
  (`UltraCanvasStartPage` 1.6.0).
- **The Start tab's texts are the theme's size.** The title, the overview,
  the headings, the notes and the three "new" tiles no longer carry sizes of
  their own: they match the rest of the interface (Segoe UI 9 on Windows,
  the system's text size) and each part is as tall as its text needs, so a
  long translation of a tile or of the tools note is not cut. (Framework:
  `UltraCanvasStartPage` 1.7.1.)

#### 2026-12-05 *0.10.0*
- **A chart in a document has its Chart panel.** A click on a chart in the
  text selects it, and the Chart panel comes: *Chart type* (the kinds a
  sheet's *Insert chart* offers, by the same names), *Chart title* (asked for
  in a dialog), *Legend* on or off and *Delete chart* - each one undo step,
  the chart drawn anew. In toolbar mode the same tools are on the Layout tab.
- **Insert > Chart in a document**: a column chart of three categories of
  sample data at the caret, selected, for the Chart panel to make it the
  chart wanted.
- **Insert table picks its size on a grid.** In a document (Insert's Table)
  and a presentation (Insert table on the Table bar), on the toolbar and in
  the Insert panel alike, the tool opens a grid of squares under its button:
  moving the pointer lights the rows and columns, the label says "3 × 4
  table", and a click inserts a table of that size - in a document with a
  header row, on a slide in its middle. The grid grows as the pointer reaches
  its edge, up to 15 rows and 20 columns; the arrow keys and Enter work too,
  and Escape or a click elsewhere closes it. It replaces the document's fixed
  three-by-three table and the slides' list of six sizes. The tool table has a
  kind for it (`ToolKind::TableSize`).
- **Currency and Percent style** for spreadsheets, beside the number
  format on the Home bar and in the Number panel. Each is pressed while the
  active cell has that format; a click on a pressed one gives the selection
  the General format back.
- **Insert > Chart** for presentations puts a column chart of sample figures
  in the middle of the slide, selected, and opens its data to type over
  (Cancel keeps the sample).
- **Chart type** for a selected slide chart, on the Format bar and in the
  Chart panel: columns, bars or areas, side by side or stacked, line, pie,
  doughnut, scatter or radar. The data is kept, and the change is one undo
  step.
- **Cell fill** in a presentation's Table panel colours the table cell being
  edited, or the one edited last. *No fill* takes the colour away.
- **Border style in the document's Table panel.** A choice of Solid,
  Dashed, Dotted and Double for the lines of the table the caret is in,
  showing the table's style ("-" while its lines differ). On a table drawn
  with the editor's grid a style gives it lines of the grid's width, on one
  with no lines half-point lines; one undo step. The Table properties dialog
  (Layout) has the same as its *Line style* row.

#### 2026-12-03 *0.9.0*
- **Report a problem** in the File menu opens UltraFeedback's error report
  with UltraOffice and its version filled in.

#### 2026-12-02 *0.8.0*
- **File > Open recent, More recent files...** When more files are kept
  than the menu lists (12), the menu ends with **More recent files...**. It
  goes to the Start tab with every recent file shown, up to 50.

#### 2026-12-01 *0.7.0*
- **A new Start tab.** On a wide window "UltraOffice" and its overview sit
  at the left of the choices. The six files opened last show as pictures
  with their names under them, and the three new kinds (document,
  spreadsheet, presentation) as tiles with their signs. The page lays itself
  out again when the window is resized. **+** in the tab strip shows only
  while a file is open beside Start, since on its own it would only bring
  Start back. **Show more recent files**, beside **Open a file...**, shows
  every recent file kept (up to 50, now the default) in a box with a
  scrollbar, and **Show fewer recent files** goes back to one row. File >
  Open recent lists the first 12.

#### 2026-11-29 *0.6.0*
- **Panel values in the person's number format.** A spinner in the tool
  panels shows "1,15" for line spacing on a German, French or other
  decimal-comma desktop, and either key types the decimal point. The font
  sizes ("10,5"), the "exactly 14,5 pt" line height and the settings
  window's size follow too.
- **The Picture panel's width and height.** The document's tool table has
  the selected picture's width and height in cm (`doc-picture-width`,
  `doc-picture-height`), read from what the editor lays out
  (`GetImageDisplaySize`, so a picture the file gives no size of shows its
  own) and set through `SetSelectedImageSize`, one undo step; with *Keep
  proportions* (`doc-picture-proportions`, on by default) the other side
  follows in proportion. All three apply while a picture is selected.
  `UltraOfficeToolTableTest` sets them on a picture of no stated size.
- **The tools are in panels at the left of the document, by default.** Each
  tab's tools are a column of tool panels (`UltraCanvasToolPanelStack`)
  built from its kind's tool table (`UltraOfficePanels.h`): documents
  Clipboard, Style, Font, Paragraph, Lists, Insert, Page and Review, with
  Table and Picture while the caret is in a table or a picture is selected;
  spreadsheets Clipboard, Cell, Alignment, Number, Data, Insert and Page,
  with Chart and Pivot table for a selected chart and a pivot table's cell;
  presentations Clipboard, Slide, Insert, Transitions and Slide show, with
  Text, Arrange, Shape, Picture, Table and Chart for what is selected.
  Values are edited in place: line spacing, space before and after and the
  indents, a cell's font size, a shape's position, size, rotation and line
  width are spinners with their units, colours a row of swatches, the font
  the font picker across the panel with the size beside it, and every tool
  of an action group (the alignments, the lists) is a button of its own. A
  panel with a dialog (Paragraph, Styles, Page setup, Table properties,
  Picture, Chart properties, All comments) opens it with the "…" button in
  its header, whose help names it and the panel's keys. The panels follow
  the caret and the selection.
- **One toolbar at the top**: File, Undo, Redo and Save, and the view group
  last at its right end. The command tabs with their toolbar stay as a
  setting: Settings, General, *Tools: Panels at the left / Toolbar at the
  top*, which every open tab follows at once.
- **The panels are the user's to arrange.** A panel is dragged by its
  header to another place (or moved with its header's menu, Ctrl+Up and
  Ctrl+Down), opened and closed with a click; the order and the open panels
  are kept per kind in `settings.json` (`documentPanels`,
  `spreadsheetPanels`, `presentationPanels`) for the next start and the
  kind's other tabs, and the column's width - the splitter beside it - too
  (`documentPanelWidth` ...). Open at first: Font and Paragraph, Cell and
  Number, Slide and Text.
- **The icon rail**: in a window narrower than 1100 pixels the panels fold
  into a strip of icons, each opening its panel beside it; Settings,
  General, *Icon rail* chooses it at any width (`toolRail`).
- **The pivot table's field list is in the Pivot table panel** while the
  tools are panels (beside the grid with the toolbar).
- **F6** goes from the tab strip to the toolbar (File), the panels and the
  document, and Shift+F6 back; every shortcut works in both layouts.
- **The panels show the values in effect.** Space before and after, the
  indents and the line spacing of a paragraph that states none of its own
  show what it is laid out with - its paragraph style's (a heading's 12 pt
  before and 4 pt after), else the view's own spacing and single lines - and
  the table's Borders the grid line a table of no lines of its own is drawn
  with; "-" only for a selection of paragraphs that differ. A line spacing
  set as a height reads "exactly 14 pt" (or "at least").
- **The Page panel** has the page's orientation (Portrait, Landscape), its
  size (A3, A4, A5, Letter, Legal; Custom for one of its own), the margins
  (Narrow, Normal, Moderate, Wide; Custom opens Page setup) and the columns,
  beside Page setup as the header's "…".
- **The Lists panel** has the list style: None, bullets, dashes, check
  boxes, or numbers as 1. 2. 3., a. b. c., A. B. C., i. ii. iii. or I. II.
  III.
- **The Table panel** merges the selected cells (or a cell with the one at
  its right), merges a cell with the one below, splits a merged cell, and
  shades the cell or the selected cells (No shading takes it away).
- **The Slide panel** has the slide's background colour.
- **The Start tab says once where the tools went**: in the panels at the
  left, with Settings, where *Tools: Toolbar at the top* brings the toolbar
  back, and *Hide this note*, which `settings.json` remembers
  (`toolPanelsNoteDismissed`).
- **F6 on the tab strip shows a focus ring** round the open tab.
- **One table of tools per kind, the toolbars built from it.** Each kind of
  tab - documents, spreadsheets, presentations - describes its tools once
  (`UltraOfficeTools.h`): a stable command id, its icon, label and tooltip
  with the shortcut, its kind (button, toggle, action group, list, value,
  custom widget), the tool panel it belongs to, the command tab it is on
  today, when its panel applies (in a table, a chart selected, a shape
  selected, a pivot cell ...), and what it does and shows. The command tabs'
  bars and the view group are built from that table, with the same tools,
  order, icons, groups and widths as before, and `ToolsByPanel` gives the
  tools by panel in the default order (or a saved one) for the tool panels
  at the left (`Docs/Research/UltraOfficeToolPanelsProposal.md`, phase 1).
  The table also holds the values the panels will edit in place, each
  wired to its editor: a document's line spacing, space before and after,
  indents, text colour, highlight, superscript and subscript and its
  table's rows, columns, header row and borders; a cell's font, size, text
  and fill colour, borders, vertical alignment and merging; a slide's
  shapes' position, size, rotation, fill, outline colour and width, and a
  transition's duration. `UltraOfficeToolTableTest` checks every tool of
  the bars is in the table, each entry has a panel, the ids are unique and
  the values read back what was set.

#### 2026-11-27 *0.5.0*
- **Every installed font in the font lists, each drawn in itself.** The
  document *Home* tab's font list, the presentation *Text* tab's, the Settings
  window's font for new documents and the *Styles* dialog's font offered seven
  fixed names; they are the framework's `UltraCanvasFontPicker` now. The box
  keeps its 130 px on the bar and shows the font at the caret in itself; the
  list opens 300 px wide with *Default font*, the fonts the document (or the
  deck) uses - one this computer lacks marked *(not installed)* in grey
  italics -, the last ten fonts chosen (`recentFonts` in the settings, shared
  by every tab), and *All fonts* A to Z with an icon for each font's format
  (OpenType, TrueType, Type 1, bitmap). Symbol fonts show a few of their
  characters. A family with Light, SemiBold, Condensed or Black styles opens
  them beside the list, each drawn in itself: a style sets bold and italic as
  it is, and a weight or width they cannot say is kept by the face's own family
  name where the font has one ("Ubuntu Thin", as Word writes it). Typing jumps
  to a font by its first letters.
- **The navigator sits at the right of the document**, beside the page, where
  it no longer pushes the page away from the window's left edge.
- **The tab strip's + goes to the Start tab** - new documents of each kind,
  templates, the recent files and Open - instead of opening the File menu.
- **The view tools at the right of the toolbar, as one group, with icons.**
  Each kind's view controls stand at the toolbar's right end whichever
  command tab is chosen, and stay whole in a narrow window while the command
  tab's tools go behind their chevron: for documents the navigator, pages,
  page width, whole page, text width with its share, zoom out, the zoom level
  and zoom in; for spreadsheets freeze panes, unfreeze, gridlines and the
  zoom; for presentations normal, slide sorter, notes, fit the slide and the
  zoom. Every tool has an icon (new ones in `media/icons/office/`) and a
  tooltip with its key. The *View* command tabs, now empty, are gone.
  Ctrl++, Ctrl+- and Ctrl+0 zoom the tab that is open.
- **Text width: the page a share of the window's width.** A third fit beside
  *Page width* and *Whole page* makes the page 60 % of the window's width,
  centred, and keeps it so as the window is resized; the list beside it
  offers 40 to 90 % or a share typed in. The fit chosen last and the share
  are saved, and new tabs - the next run's too - open with them.
- **A Settings window** (File > Settings..., Ctrl+, , or the gear on the
  Start tab), on the framework's settings window: *General* - your name for
  comments and tracked changes, the language, the look (as the desktop,
  light, dark), how many recent files are kept and *Clear recent files*,
  reopening the files open at the last close; *Saving* - the format new
  files are saved as, autosave into the document's own file, recovery copies
  on or off, and how often (1 to 60 minutes; it was fixed at one); *Documents*
  - a new document's font, size and page (A4 or Letter), the navigator, the
  zoom and the text width's share; *Spreadsheets* - the gridlines;
  *Presentations* - a new deck's slide size (16:9 or 4:3), which monitor the
  show starts on and the presenter view. Each change is saved at once and
  applied at once where it can be; each page says which wait for a new
  document or the next start.
- **Every command tab fits beside the view group at 1280 px.** The style,
  font and size lists are narrower; the paragraph alignment and the lists
  (bullets, numbering, indent) of a document, and a slide's shape alignment
  and distribution, each share one slot that does the tool picked last and
  folds out the others; tools whose icon says them - Paragraph, Styles,
  table, picture, link, comments, accept, reject, sorting, filter, SUM, the
  pivot table's tools, group, ungroup - are icons, named in their tooltips,
  and an icon alone takes 34 px instead of 40.
- **Documents show a white page on a grey desk** in page view, as other word
  processors do, instead of a light grey page on white.

#### 2026-11-26 *0.4.0*
- **The navigator beside a document.** *View > Navigator*, or F5, shows a
  resizable side panel at the left of a document tab: the headings as a tree
  that follows the caret, the tables, pictures, charts, comments (with their
  authors), bookmarks, footnotes and endnotes and tracked changes, each a
  click away, and a search box that filters them and lists the places the
  document says it. Its buttons promote, demote and move a heading's chapter
  up or down, and a heading dragged onto another moves its chapter there,
  each one undo step. Whether it is shown and its width are kept in the
  settings (`documentNavigator`, `documentNavigatorWidth`). It is the
  framework's `UltraCanvasDocumentNavigator`.
- **Presentations: group, align and distribute, crop pictures, edit a
  chart's data, the slide sorter and the notes pane.** The *Arrange* tab
  groups and ungroups (Ctrl+G, Ctrl+Shift+G), aligns the left edges,
  centres, right edges, tops, middles or bottoms (to the slide when one
  shape is selected) and distributes across or down, each one undo step. A
  group is moved, resized and turned as one shape, and a double-click picks
  a shape inside it. A new *Format* tab crops the selected picture with its
  handles and resets the crop, and opens a chart's data - a chart from the
  file or one pasted from a spreadsheet - in a small spreadsheet in a
  dialog (a double-click on the chart does too); OK puts the data into the
  chart, its kind kept. A new *View* tab switches to the slide sorter, a
  grid of every slide to reorder by dragging, choose several with Ctrl and
  Shift and duplicate, hide or delete from a right-click, and shows or hides
  the notes pane under the slide, where the speaker notes are typed with
  their formatting and kept as one undo step when the pane or the slide is
  left. Groups and crops are kept in .pptx and .odp. A right-click on the
  slide offers the shape commands. Framework: `UltraCanvasSlideEdit`,
  `UCSlideDeckEditor` (the framework's changelog).
- **Pivot tables.** Insert > Pivot table summarises the selected cells: the
  field list opens in a dialog - drag nothing, pick a field and add it to
  the rows, columns, values or filters, set each value's summary (sum,
  count, average, min, max, product, count of numbers, standard deviation,
  variance) and whether it shows as a share, each field's order, items and
  grouping (dates by year, quarter or month, numbers by a step), the
  subtotals and grand totals - and puts the pivot on a new sheet or at a
  cell. Clicking into a pivot shows its field list beside the sheet, where
  every change applies at once; Data has Refresh, Change source, Field list
  and Delete pivot. A pivot's cells cannot be typed over, it follows its
  source's changes, and a double-click on a value opens a sheet of the rows
  behind it. Pivots are kept in .xlsx and .ods, and those Excel and
  LibreOffice made are read.

#### 2026-11-26 *0.3.0*
- **Every chart of the framework, in a chart gallery.** *Chart* opens a
  gallery of 52 types in nine categories - columns and bars, lines and
  areas, pies, radar and polar charts, scatter and bubbles, waterfall,
  histogram, box and whisker, stock, funnel, Sankey, chord, treemap,
  sunburst, Gantt, timeline, heatmaps, contour and surface, word cloud,
  parliament and more - each tile drawn from the selection, with what the
  type shows and the columns it reads; a type the selection does not fit
  shows a sample and says why. A click or the arrow keys pick one, Enter
  takes it; the new *Chart type* button and the properties dialog change a
  chart's type through the same gallery. A type Excel and LibreOffice have
  no form for is saved as a column chart of its numbers, which they show,
  with the real type beside it for UltraOffice to read back.
- **The document dialogs.** A document's *Home* tab opens *Paragraph*
  (indents, spacing, line spacing, alignment, tab stops) and *Styles*
  (apply, change, or make a style from the selection); *Insert* has
  *Footnote* (a footnote or an endnote, with its text), *Contents* (to a
  heading level; contents already there are rebuilt), *Caption* and
  *Cross-reference*. They are the framework's dialogs, shared with
  UltraTexter, and each OK is one undo step; Cancel changes nothing.
- **A Layout tab**: *Page setup* (paper, orientation, size, margins, header
  and footer distance), *Table* (width, alignment, header row, borders,
  padding) and *Picture* (alt text, wrapping, position, size).
- **A Review tab**: a new comment, the previous and next comment, all the
  comments in a list (go to, edit, resolve, delete), comments shown or
  hidden; track changes, the previous and next change, accept and reject
  one or all. Comments and changes are signed with the login name, and a
  double-click on a comment in the pane edits it.
- **New from template.** The Start tab shows a gallery of templates - a
  card each, with a picture of its first page, its sheet or its first slide -
  and the File menu lists them under *New from template...*, with *Other
  template...* for one anywhere else. A template opens as a new, untitled
  document ("Document 3"), whether it is picked there, opened with *Open...*,
  from the recent list or from the command line: Save asks for a name, and
  the template itself is never written over.
  - Shipped: a letter, a report with headings and a memo; a budget, an
    invoice and a simple list; a plain and a dark presentation
    (`media/templates/office/`, made by the framework's own writers through
    `Tests/OfficeTemplatesTest.cpp --write`).
  - The user's own are in `UltraOffice/templates/` in the settings folder.
- **Save as template...** (File) writes the open document as a template of
  its kind - .dotx / .ott, .xltx / .ots, .potx / .otp, in the format new files
  are saved as - into the user's templates folder. The document keeps its own
  file, name and unsaved changes, and the gallery shows the template at once.
- The Start tab scrolls when the window is shorter than it.
- A spreadsheet's *Save as* no longer offers the template types or .xls,
  which it cannot write; the templates are *Save as template*'s.
- **Copy and paste between the kinds.** Cells copied from a sheet paste
  into a document as a table and onto a slide as a table shape; a chart
  copied from a sheet (selected, then Copy) pastes into a document or onto a
  slide as a chart, and into other programs as a picture; a document's
  selection or any text pastes onto a slide as a text box, a picture as a
  picture. The presentation's Home bar has Cut, Copy and Paste. Through the
  framework's office clipboard (`UltraCanvasOfficeClipboard.h`).
- **A screen reader reads the sheet and the slides**: the grid as a table
  whose active cell is named by its address and value, the slide editor as
  the slide shown with its shapes and the slide strip.
- **Old PowerPoint decks open.** A PowerPoint 97-2003 presentation (.ppt,
  and the .pps show) opens in the slide editor with its slides, text and
  bullets, shapes, pictures, tables, notes, hidden slides and transitions;
  it is shown, printed and exported to PDF like any deck. Saving one asks
  for a name and writes .pptx or .odp. A .pot template opens as a new,
  untitled deck, like the other templates. A password-protected .ppt is
  refused with a reason.
- **Array formulas that spill.** A formula whose result is a block - FILTER,
  SORT, SORTBY, UNIQUE, SEQUENCE, RANDARRAY, TRANSPOSE, XLOOKUP returning
  rows, `{1,2;3,4}`, a range times a range - fills the cells below and to the
  right, shows #SPILL! when they are taken, and is referred to as `A1#`.
  LET, LAMBDA, MAP, REDUCE, SCAN, BYROW, BYCOL and MAKEARRAY; Ctrl+Shift+Enter
  enters a formula over the selection as a legacy array formula. Kept in
  .xlsx as dynamic arrays and in .ods as array formulas.
- **Financial functions**: NPER, RATE, IPMT, PPMT, CUMIPMT, CUMPRINC, IRR,
  XIRR, XNPV, MIRR, SLN, SYD, DB, DDB, VDB, EFFECT and NOMINAL.

#### 2026-11-25 *0.2.0*
- **Spreadsheet charts.** Charts of the selection - columns and bars (side
  by side or stacked), lines, areas, pies, doughnuts, scatter and radar
  charts - stand over the cells and follow them as they change. They are
  moved and resized with handles and deleted with Delete; a double-click
  changes their type, title and legend; every change can be undone. They
  are kept in .xlsx and .ods, and printed. A new *Insert* command tab holds
  Chart, Chart properties and Delete chart.
- **Conditional formatting and data validation** (*Data*): rules over the
  selection in the grid's own dialogs, colour scales and data bars, drawn
  on screen, on paper and in the PDF; every rule change can be undone.
- **Comments and links** (*Review*, a new command tab): a comment is marked
  by a red corner and shown on hover; Ctrl+click opens a link.
- Conditional formats, validation, comments and links are kept in .xlsx and
  .ods.
- Opening a spreadsheet from the command line no longer crashes.

#### 2026-11-25 *0.1.0*
- **UltraOffice: documents, spreadsheets and presentations in one window.**
  Every open file is a tab, marked with its kind's icon; the Start tab
  opens files, the recent ones and new documents and spreadsheets.
- **The toolbar follows the tab.** Each tab has a command row - File, Undo,
  Redo, Save and its kind's command tabs - and the toolbar of the command
  tab chosen:
  - documents: Home (styles, font, size, bold, italic, underline,
    strikethrough, lists, indent, alignment), Insert (table, picture, link,
    page break, footnote, contents), View (pages, page width, whole page,
    zoom);
  - spreadsheets: Home (clipboard, bold, italic, alignment, wrap, number
    format, decimals), Data (sort, filter, fill, SUM), Page (print area,
    landscape, fit to width, gridlines, headings), View (freeze panes);
  - presentations: Home (new slide, layouts, duplicate, delete, hide,
    present), Insert (text box, shape, picture), Text (formatting), Table,
    Arrange (order, duplicate, delete), Slide show;
- **Documents** are edited in the WYSIWYG element, in page view: .odt and
  .docx read and written, .doc, Markdown and LaTeX read. Export as PDF and
  Print.
- **Spreadsheets**: .ods and .xlsx read and written, .xls read, .csv and
  .tsv; the status line adds up the selection. Export as PDF and Print, by
  the sheet's print settings. Copy and paste reach other programs: cells go
  out as text and a table, and another program's table or text comes in.
- **Presentations** (.pptx, .odp and their kin) are edited in the slide
  editor: the slide strip, new slides from the deck's layouts, duplicate,
  move, hide and delete; text boxes, drawn shapes and pictures; shapes
  selected, moved, resized and turned with snapping, ordered, duplicated and
  deleted; a shape's text edited in place, formatted (a Text tab); tables
  inserted, their cells typed into, rows and columns added and deleted;
  every change undone. They are
  presented full screen with their transitions and timings (a presenter
  view with the next slide, the notes and the time on a second monitor),
  exported as PDF, printed and saved in place.
- New files are saved as Office Open XML (.docx, .xlsx) by default, or
  OpenDocument (*File > New files are saved as*). Protected files ask for
  their password and are saved protected again.
- **Autosave and crash recovery.** Every minute each document with
  unsaved changes is copied to the recovery folder (protected ones with
  their password); saving, closing or quitting removes the copy. When
  UltraOffice ends without closing - a crash, a power cut - the next start
  offers the documents back on the Start tab (the window does not wait on
  it), under their own files and names, with their changes still to save.
- A .docx saved again keeps its theme and font table.
- In every language UltraOffice's texts have (machine drafts, to be
  reviewed).
- One copy per user: opening a file again brings it to the window.

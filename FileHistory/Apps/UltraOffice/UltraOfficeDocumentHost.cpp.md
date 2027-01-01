# Apps/UltraOffice/UltraOfficeDocumentHost.cpp

- **0.16.0** (2026-12-31) Insert > Picture takes drawings and 3D models too, read on a worker thread
- **0.15.0** the Chart panel's Chart data: the selected chart's figures in a small sheet, as on a slide (ShowChartDataDialog); a double-click on a chart and its menu open it too
- **0.14.0** Review: Check spelling and its dictionary, both remembered; a menu at a right-click with the corrections of a misspelled word, the clipboard and Spelling
- **0.13.0** the Table panel's and the Layout tab's Borders: the framework's table box (UltraCanvasTableFormatBox) - designs, header row, the lines of the cells, rows, columns or the table, their style, width and colour, the cells' background; an inserted table is a grid of thin lines of its own; lists with letters and roman numerals beside bullets and numbers
- **0.12.0** Insert's Table opens a grid under its button (UltraCanvasTableSizePicker): the pointer lights the rows and columns, a click inserts a table of that size with a header row
- **0.11.0** the Chart panel, while a chart is selected: its type (the sheet's Insert chart kinds), its title, its legend and Delete chart, on the Layout tab too; Insert's Chart: a column chart of sample data, selected for the panel
- **0.10.0** the Table panel's border style (solid, dashed, dotted, double; "-" while the lines differ)
- **0.9.1** the font sizes and "exactly 14,5 pt" with the language's decimal separator
- **0.9.0** the panels show the values in effect (the paragraph's, its style's, the view's; the table's grid line), "-" only for a selection that differs; the Page panel's orientation, page size, margins (presets, Custom: Page setup) and columns; the Lists panel's list style; the Table panel's merge, merge down, split and cell shading
- **0.8.0** the Picture panel's width and height in cm (GetImageDisplaySize: a picture of its own size shows it) and "Keep proportions", on by default
- **0.7.0** the tools are one table (UltraOfficeTools.h) the command tabs and the view group are built from, with no change to what they show; the panels' own tools in it too: superscript, subscript, text colour, highlight, line spacing, space before and after, the indents, and the table's rows, columns, header row and borders
- **0.6.0** the font list is the framework's UltraCanvasFontPicker: every installed font, each in itself, the document's fonts and the recent ones on top, a family's styles beside it (a style sets bold and italic, a light or condensed one its face's family name)
- **0.5.0** Home fits beside the view group at 1280 px: narrower style, font and size lists, the lists and the alignment each one slot (a tool group), Paragraph and Styles as icons; Insert's table, picture and link and Review's comment tools as icons
- **0.5.0** the navigator at the document's right
- **0.4.0** the view group (navigator, pages, page width, whole page, width share with its list, zoom out, the zoom level, zoom in) replaces the View tab; the fit and the share are remembered; a new document's font, size and page from the settings; the author name
- **0.3.0** the navigator: headings, tables, pictures, charts, comments, bookmarks, notes and changes in a side panel (View > Navigator, F5), remembered in the settings
- **0.2.0** the document dialogs: paragraph and styles (Home), contents, caption, cross-reference and footnote (Insert), page setup, table and picture (Layout, a new tab), comments and tracked changes (Review, a new tab)
- **0.1.0**

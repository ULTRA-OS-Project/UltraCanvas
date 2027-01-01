# Apps/UltraOffice/UltraOfficePresentationHost.cpp

- **0.17.0** (2026-12-31) Insert > Picture takes drawings and 3D models too, read on a worker thread
- **0.16.0** Chart data is the dialog documents open too (ShowChartDataDialog, UltraOfficeHost)
- **0.15.0** Insert > Picture takes every picture type this build reads (LoadOfficePicture): a type a deck does not keep (WebP, HEIC, TGA ...) is stored as PNG, a file that is no picture is refused; pictures dropped on the slide and pasted are the slide editor's
- **0.14.0** Insert table is a button opening a grid under it (UltraCanvasTableSizePicker): the pointer lights the rows and columns, a click puts a table of that size in the middle of the slide; the list of six fixed sizes is gone
- **0.13.0** Insert > Chart (a column chart of sample figures, its data open to type over); the selected chart's type (the Chart panel, the Format bar); the Table panel's cell fill and No fill
- **0.12.0** the Slide panel's background colour (the slide's own, else the white it is drawn on)
- **0.11.0** the tools are one table (UltraOfficeTools.h) the command tabs and the view group are built from, with no change to what they show; the panels' own tools in it too: the selected shapes' position, size, rotation, fill, outline colour and width, and the transition's duration
- **0.10.0** the Text tab's font list is the framework's UltraCanvasFontPicker: every installed font, each in itself, the deck's fonts and the recent ones on top, a family's styles beside it; it shows the selected text's font
- **0.9.0** Text and Arrange fit beside the view group at 1280 px: narrower font and size lists, the shapes' alignment and distribution one slot (a tool group), group and ungroup as icons
- **0.8.0** the view group (normal, slide sorter, notes, fit the slide, zoom out, the zoom level, zoom in) replaces the View tab; a new deck's slide size and the show's monitors from the settings
- **0.7.0** an Arrange tab with group / ungroup, align and distribute; a Format tab with crop, reset crop and the chart's data (a small spreadsheet in a dialog, also on a double-click); a View tab with the slide sorter and the notes pane under the slide (rich text, a splitter, one step on leaving it); a menu on a right-click
- **0.6.0** a deck is read through UltraCanvasFileLoader::LoadPresentation: PowerPoint 97-2003 (.ppt, .pps, .pot) opens too
- **0.5.0** Cut, Copy and Paste on the Home bar: cells, charts and text from the other kinds
- **0.4.0** the show is UltraCanvasSlideShowPlayer (transitions, the presenter view); a transition picker
- **0.3.0** formatted text in place (the rich editor), a Text tab, tables (insert, cells, rows, columns)
- **0.2.0** editing: UltraCanvasSlideEdit, text in place, the show, PDF and print
- **0.1.0**

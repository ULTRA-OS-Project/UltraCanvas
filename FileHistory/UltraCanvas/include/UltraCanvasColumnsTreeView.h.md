# UltraCanvas/include/UltraCanvasColumnsTreeView.h

- **1.5.0** (2026-12-27) onHeaderClicked, SetSortIndicator, TreeColumnStyle::sortIndicatorSize: the rows sorted by a click on a column's title; a press on the header leaves the selection alone
- **1.4.0** a column's alignment is the side of the column its title and cells are on, also for a right-to-left text, which stood on the opposite one
- **1.3.0** a cell's text and a column's title are plain text unless the tree's SetTextIsMarkup(true) - they were always parsed as Pango markup, so a value that happens to be markup ("&amp;", "<b>") was shown changed
- **1.2.0** TreeViewColumn::textColor defaults to Transparent: a cell without a colour of its own takes the tree's text colour (the theme's ink), not a fixed dark grey
- **1.1.0** TreeColumnStyle::FromTheme, ApplyTheme: the view follows the theme; a SetColumnStyle by hand stops the following; the constructors are its own
- **1.0.0** the history starts here; earlier changes are in the framework changelog

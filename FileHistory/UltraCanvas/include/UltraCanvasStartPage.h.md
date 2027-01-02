# UltraCanvas/include/UltraCanvasStartPage.h

- **1.7.2** the title set smaller for its column does fit it: a quarter point less until it does (the size by proportion alone was a pixel or two wide in some fonts, and the title wrapped)
- **1.7.1** no text cut, whatever its length: a field's caption that needs more than half its row, a heading longer than the column and a title too long even at the body size go on to more lines; the hint, the notes and the status line break inside a word wider than their column
- **1.7.0** every text at the theme's size, every part as tall as its text needs: the page keeps its parts and lays them out again on a theme change (and after SetHint, Say, SetLogo, Refit); onHeightChanged; AddTiles' texts whole like the recent names
- **1.6.0** a recent tile's name in the theme's body font, whole at any length: a row of tiles is as tall as its longest name needs, and is fitted again when the theme changes (OnThemeChanged)
- **1.5.0** SetLogo: the application's logo above the title
- **1.4.0** StartPageRecentTiles: SetRecentTiles with a name of the caller's under each tile (nameFor)
- **1.3.0** AddActionBeside; SetRecentTiles' visibleRows: more rows in a box with a scrollbar
- **1.2.0** the title and hint in a column at the left (sideWidth); SetRecentTiles, AddTiles
- **1.1.1** a recent entry too long for its button loses its middle, not its end
- **1.1.0** AddField, AddNote and AddButton lay out a section's rows; a section grows with them
- **1.0.0**

# UltraCanvas/include/UltraCanvasTheme.h

- **1.9.1** (2027-01-01) ThemeShape: the corners of a control, a surface and a mark, the focus line; ThemeRadius for a style that takes them, RowHeight for the rows of an opened list
- **1.9.0** (2026-12-30) ThemeShape: the scrollbar every element draws (ThemeScrollbar) and the choice of corners; FromHost fills it, TakeHostShape for an Own provider
- **1.8.0** AdaptDocumentColorToPage (from UltraCanvasRichTextEdit.h): the spreadsheet reads it too
- **1.7.0** IsStockBlue / Accented: a style's stock blue read as the accent
- **1.6.0** DeriveAccent: under a dark look accentSoft stands out from panel
- **1.5.0** DeriveAccent: white text on any mid-tone accent, never black on Windows blue
- **1.4.0** ForDarkLook: a colour chosen for the light look, its lightness turned over
- **1.3.0** TakeHostFonts: the host's fonts and scale onto a theme, for an Own provider
- **1.2.0** ThemeFonts and ThemeTextRole; LightHighContrast / DarkHighContrast; FromHost with DeriveAccent; ThemePolicy (T3 of the host theme proposal)
- **1.1.0** change handlers (AddChangeHandler / RemoveChangeHandler), called after SetCurrent
- **1.0.0**

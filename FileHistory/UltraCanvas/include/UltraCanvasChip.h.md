# UltraCanvas/include/UltraCanvasChip.h

- **1.1.1** (2027-01-01) cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
- **1.1.0** (2026-11-10) ChipStyle::RowHeight, CornerRadiusFor: a chip is as tall as its text needs, so it grows with the desktop's font size and text scale; `height` is the least
- **1.1.0** ChipStyle::FromTheme, TagInputStyle::FromTheme, ApplyTheme: the chip and the tag input follow the theme; a SetStyle by hand stops the following
- **1.0.3** CreateTagInput: no height given, the field starts as tall as one row of chips (OneRowHeight), so it does not grow on the first frame
- **1.0.2** TagInput: autoHeight grows the field inside a layout
- **1.0.1**

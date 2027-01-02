# UltraCanvas/include/UltraCanvasColorSwatchBar.h

- **1.5.1** (2027-01-01) cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
- **1.5.0** (2026-11-10) ColorSwatchBarStyle::FromTheme, ApplyTheme: the bar follows the theme; a SetStyle by hand stops the following
- **1.4.0** SetShowAutoEntry / SelectAuto / onAutoSelected: a leading "automatic" swatch, before the checkered one
- **1.3.0** onColorHovered: the entry under the pointer, for a host that previews it; a wrapping bar picks a line length that leaves no short last line when one fits (256 = 8 x 32)
- **1.2.0** SetWrap / HeightForWidth: a palette on several lines; SetColorAt; onColorContextClicked: a right click with the entry's index and where it happened (to edit the entry)
- **1.1.0**

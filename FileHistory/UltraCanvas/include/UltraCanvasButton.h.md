# UltraCanvas/include/UltraCanvasButton.h

- **2.18.1** (2026-12-29) PrimaryStyle / DangerStyle / SuccessStyle under a dark theme: a disabled button is the panel with faint ink, not a near-white block louder than the active one
- **2.18.0** SetFocusOnClick: a button the Tab key still reaches, but that a click leaves the keyboard where it was (a file manager's toolbar, whose list keeps Ctrl+V)
- **2.17.0** SetToggleOnRelease: a toggle that changes when the press ends over it, not when it begins (a taskbar button, which a drag must not switch)
- **2.16.0** PrimaryStyle / SecondaryStyle: the theme's accent, not the fixed blue
- **2.15.0** a one-character label ("+", a check mark) is centred on its ink (DrawTextCentredOnInk)
- **2.14.0** the two- and one-colour SetColors / SetTextColors derive the other states for the look (a dark theme's disabled button sinks toward the ground, not to light grey); a font size or family set by hand (SetFontSize, SetFont) survives a theme change
- **2.13.1** a width grown while a layout pass measured the button asks for one more pass, so a row sized to its content takes the grown width too
- **2.13.0** FromTheme sets the interface font at the body size; a SetStyle by hand stops the following; a new button that follows by default takes the theme in its constructor
- **2.12.0** ButtonStyle::wrap / SetWrap: the text on several lines (a tile's name under its icon)
- **2.11.0** GetIconImage: the icon the button shows, for a menu entry standing in for it
- **2.10.2** that layout is an UltraCanvasTextLayoutCache, the label's pattern too
- **2.10.1** the shortened text's layout is kept from draw to draw and rebuilt when its inputs change
- **2.10.0** ButtonStyle::ellipsize / SetEllipsize: a text that does not fit shortened in the middle or at the start
- **2.9.0** ButtonVariant (Standard, Ghost, Primary, Selected): FromTheme maps the theme onto a button's part; SetThemeVariant on the element
- **2.8.0** ButtonStyle::FromTheme, ApplyTheme
- **2.7.1** GetIconWidth / GetIconHeight
- **2.7.0** onDoubleClick
- **2.6.0**

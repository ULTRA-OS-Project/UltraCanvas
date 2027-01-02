# UltraCanvas/include/UltraCanvasDropdown.h

- **1.11.2** (2027-01-01) 2026-12-31 - the button's corners are drawn, the theme's (ThemeRadius); one focus line instead of a second, square frame; the open list is a panel like a menu's, its rows the theme's height (DropdownStyle::RowHeight)
- **1.11.1** (2026-12-30) 2026-12-30 - Super+Space, Ctrl+Space and Alt+Space open nothing and tick nothing
- **1.11.0** 2026-12-23 - SetAccessibleValueText: assistive technology and scripts choose an item
- **1.10.0** 2026-12-22 - a text the button has no room for ends in "…" instead of being cut through a letter: a button given less than its items need (a narrow toolbar)
- **1.9.0** 2026-12-15 - an item's picture from memory (DropdownItem::picture) in a box as wide as it needs (DropdownStyle::iconWidth), and a list of pictures alone (DropdownStyle::listShowsText): a line style, an arrowhead, a colour ramp shown as itself rather than named
- **1.8.0** 2026-12-14 - ForgetDestroyedWindow reaches its popup list, which SetWindow reaches too
- **1.7.0** 2026-12-05 - SetFontSize: a size set by hand, kept when the theme changes
- **1.6.0** 2026-11-14 - an item's icon drawn as a mask in the item's text colour (DropdownItem::iconAsMask, SetIconsAsMask for all): a black line icon shows in the theme's ink on a dark dropdown
- **1.5.0** 2026-11-11 - SetFitWidthToItems: the button as wide as its widest item (a translated item shows whole), its declared width the least
- **1.4.0** 2026-11-10 - FromTheme sets the body font; the SetStyle rule and the constructor tail
- **1.3.0** 2026-11-03 - DropdownItem::fontFamily: a row's text drawn in its own font (a font list showing each font in itself), prepared in idle slices once the dropdown is on screen, the rows the list opens on first
- **1.2.0** 2026-10-27 - SetPlaceholderText: what the button reads while no item is selected (a zoom box showing a zoom that is none of its items)
- **1.1.0** 2026-10-21 - the button's text and the rows' are shaped once and kept (UltraCanvasTextLayoutCache)
- **1.0.4** 2026-10-15 - type-ahead in the dropdown and its open list; takes the keyboard focus (SetAcceptsFocus); Return in the list chooses the highlighted item (onItemActivated); DropdownItem::tooltip; DropdownStyle::buttonShowsText, the icon alone on the button
- **1.0.3** 2026-10-14 - DropdownStyle::FromTheme, ApplyTheme: the dropdown follows the theme
- **1.0.2** 2026-10-08 - describes itself to screen readers (the ComboBox role, its value)
- **1.0.1** 2026-10-06 - the context-menu cursor over the button, on Windows too
- **1.0.0** the dropdown: items with icons and values, single or multiple selection, the list in a popup (the numbers from 1.0.1 on were given afterwards, from the framework changelog)

# UltraCanvas/core/UltraCanvasDropdown.cpp

- **1.7.2** (2027-01-01) the button's corners and one focus line (UltraCanvasControlFrame.h); the open list as a menu's panel (ListView::SetOpenedLook) with rows of the theme's height
- **1.7.1** (2026-12-30) Super+Space, Ctrl+Space and Alt+Space open nothing and tick nothing
- **1.7.0** the button's text ends in "…" where it does not fit
- **1.6.0** ForgetDestroyedWindow reaches its popup list, which SetWindow reaches too
- **1.5.0** SetFontSize: a size set by hand, kept through ApplyTheme
- **1.4.2** SetSelectedIndex redraws the box: a choice set from outside showed the old one until another redraw
- **1.4.1** the open list's scroll bar follows the theme (DropdownStyle::FromTheme)
- **1.5.0** an item's picture from memory, in a box of DropdownStyle::iconWidth; a list of pictures alone (listShowsText)
- **1.4.0** icons as masks in the item's text colour (DropdownItem::iconAsMask, SetIconsAsMask)
- **1.3.0** DropdownItem::fontFamily, prepared in idle slices before the list opens
- **1.2.0** SetPlaceholderText
- **1.1.0** the button's text and the rows' are shaped once and kept
- **1.0.4** type-ahead, the keyboard focus, Return chooses, DropdownItem::tooltip, DropdownStyle::buttonShowsText
- **1.0.3** DropdownStyle::FromTheme, ApplyTheme

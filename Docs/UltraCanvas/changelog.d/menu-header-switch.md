- **A menu's header can carry an on/off switch.** `MenuItemData::HeaderSwitch`
  is a header row with a switch at its right end: green with the thumb at the
  right when on, red with the thumb at the left when off, the state's text
  (passed in translated) inside the track. A click on the row, or Enter once
  the arrow keys reach it, flips the switch and calls the callback; the menu
  stays open, so the new state shows and can be set back at once. The
  colours are `MenuStyle::switchOnColor`, `switchOffColor`,
  `switchThumbColor` and `switchTextColor`. UltraDesktop's info-bar icons use
  it to show or hide themselves from their own menu.

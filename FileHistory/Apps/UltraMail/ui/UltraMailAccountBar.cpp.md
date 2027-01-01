# Apps/UltraMail/ui/UltraMailAccountBar.cpp

- **0.10.0** (2026-12-28) every text goes through Tr
- **0.9.0** the tiles, counters and filter card follow a change of the look (Theme::Follow)
- **0.8.1** the counters keep their colours: CounterTint / CounterText return the colour, not a reference to the temporary the theme function returned
- **0.8.0** the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
- **0.7.0** the counters are click targets of their own that filter the list (onFilterAccount), the active one framed in its colour; the rest of a card shows all mail (onSelectAccount, the summary card too); the filter's card in a second row under the account's, with "Show all emails" (ShowFilter, onShowAll)
- **0.6.0** the tiles sit in a toolbar that lets them be dragged into another order (onReorderAccounts)
- **0.5.0** a click anywhere on a tile selects its account (its text and counters took the click before, and only the tile's padding answered); the counters' captions are in the tile's tooltip, beside the address.
- **0.4.0** the summary strip and the tiles are white cards on the page: initial in a tinted avatar square, local part as the name, and the three counters as tinted count · caption pills instead of saturated badges.

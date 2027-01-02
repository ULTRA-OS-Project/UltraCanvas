# UltraCanvas/include/UltraCanvasGroupBox.h

- **1.8.1** (2027-01-01) cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
- **1.8.0** (2026-12-24) a title too long for the box ends in "…" before the frame or the first button at its right (it was cut off mid-letter, or ran under the close button), and the whole of it is the tooltip under the pointer; GetShownTitle
- **1.7.0** a tool panel's header: SetMoreButton / onMoreClicked (a "…" that opens the topic's dialog), SetHeaderChip (a count or "in a table"), SetHeaderFocusable (Enter / Space fold it, Shift+F10 or Menu runs onHeaderContextMenu, a focus ring), SetHeaderDraggable (onHeaderDragStarted / Moved / Ended; a click still folds), a right-click on the header (onHeaderContextMenu); the Header style's strip is clipped to the frame's rounded corners
- **1.6.0** SectionCard(theme): the card from the theme (a dark card on a dark page), SectionCard() of the current one; SectionPageColor(theme): the page under it
- **1.5.0** GroupBoxVisualStyle::FromTheme, ApplyTheme: the group box follows the theme; a SetVisualStyle by hand stops the following
- **1.4.0** SetCloseButton / onCloseClicked: an "x" at the right end of the title bar, for a box that is a panel the user dismisses
- **1.3.0** GroupBoxVisualStyle::SectionCard(): one section of a window as a white card on the light Colors::SectionPage (UltraMail's panes, UltraPaint's side panel), shared instead of copied per app
- **1.2.0**

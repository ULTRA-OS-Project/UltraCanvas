- **Settings page kit: icons and cards.** `AddSection(id, text, iconFile)` puts
  a coloured icon before a section's name, `MakeCard` makes the framed box of a
  group of settings, and `SelectPage` scrolls the page's row into view - with
  several sections open it could stay below the tree's edge.
- **Gallery picker: small galleries as a choice.** A title that is wider than
  its tile runs over several lines where the tile has room, `SetSpacing` and
  `WidthFor(columns)` fit a gallery into a form, and a disabled gallery is
  grayed out and takes no click or key.
- **Colour swatch bar: a round "automatic" swatch.** It was drawn square
  whatever `cornerRadius` said, so its corners stuck out of a round ring.

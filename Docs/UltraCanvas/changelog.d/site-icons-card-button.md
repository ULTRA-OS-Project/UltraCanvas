- **UltraNet finds a website's icon** (`UltraNet/UltraNetSiteIcon.h`):
  `UltraNet_FetchSiteIcon` reads a site's page for the best icon it names and
  falls back to `/favicon.ico`. It was part of UltraMail's sender badges, which
  use it from here now, as UltraDesktop's news cards do.
- **UltraCanvasButton: a wrapped text and an automatic height.** With
  `SetWrap(TextWrap::WrapWord)` and `size.height` set to `Auto` a button is as
  tall as the lines its text takes; it had the height of one line and cut the
  others off.
- **UltraCanvasCard: a tile behind the icon** (`CardStyle::iconBackgroundColor`,
  `iconPadding`, `iconCornerRadius`), for a logo that would not be seen on the
  card's own colour.

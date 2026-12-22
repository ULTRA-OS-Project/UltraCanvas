- **Album: photos grouped under headers.** Items with the same
  `AlbumItem::section` (a day, a month, a year) stand under a header, and the
  current one stays at the top while its photos scroll by. `SetItemSections`
  groups anew without losing the place or the selection. In the Uniform Grid,
  Cards, Justified and Masonry layouts.
- **Album: a scroll handle for fingers.** With
  `AlbumConfig::fastScrollHandle` a large handle takes the thin scrollbar's
  place; dragged, it shows where it is ("December 2026", from
  `fastScrollLabel` or the section), and it hides when nothing scrolls.
- **Album: hold a photo, then drag, to select.** With
  `AlbumConfig::holdToSelect` a finger's hold starts selecting, its drag takes
  the photos in between and scrolls on at the edges, and a tap then checks or
  unchecks. `BeginSelecting`, `EndSelecting` and `SelectAll` do it from the
  app. The demo's Album page has all three under "Phone view".
- **Album: the scrollbar keeps a drag that leaves the album**, and its
  position no longer overflows in very long albums.

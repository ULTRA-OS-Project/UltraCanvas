- **The text was a third too large, and followed no font setting.** The shop
  design is drawn in CSS pixels - a 14 px body, 13 px captions, a 36 px
  title - and those numbers were handed to the text engine as points, so
  every text came out a third larger than drawn (14 pt is 18.7 px), half as
  large again as the fields, the dropdowns and the downloads strip in the
  same window, which take their size from the theme. The desktop's font
  size, its text scale and `Appearance.conf`'s `fontsize` and `scale`
  changed nothing. The design's body is now the theme's `Body` - the size
  of every field and menu on the machine - and each other size keeps its
  proportion to it (`Theme::Pt`, `StoreTheme.h`), so the store's text is
  the size of the text around it (9 pt on a stock Windows, where it was
  14) and grows with the text scale. The body text is in the theme's
  interface font, as the fields beside it always were (it was Inter,
  whatever the desktop's font); headings, app names and the wordmark stay
  in Manrope.
- **The window keeps the design's proportions at any text size.** Its
  lengths were fixed pixels - 40 px pills, 300 px cards, a 240 px filter
  column - whatever the size of the text in them, so a large text scale
  clipped the filter checkboxes and the sort dropdown and a small desktop
  font left the page loose. Every length is now the design's pixels at the
  same unit as the text (`Theme::Unit`, `Theme::Px`): pills, cards, icons,
  pictures, paddings and gaps grow and shrink with the text. The first
  window opens at the design's size at that unit, never larger than the
  screen; the header has one more level for a narrow window at a large
  text (the section pills as wide as their texts), and the featured app's
  picture moves under its text when the two no longer fit side by side.
- A change of the desktop's font, its size or the text scale reaches the
  open window at once: the texts are set again and the window is built
  again at the new size, on the page that was open. A form's typed,
  unsaved text does not survive that rebuild.
- Web store: its texts are the design's sizes (they were a third larger
  too), and its search field is in Inter like the rest of the page - it
  named the theme's font, which the browser runtime does not carry. The
  page is the design pixel for pixel: a browser has no desktop text size,
  its zoom is the reader's scale.

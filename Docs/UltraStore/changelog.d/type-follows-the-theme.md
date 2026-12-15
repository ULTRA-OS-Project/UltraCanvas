- **The text was a third too large, and followed no font setting.** The shop
  design is drawn in CSS pixels - a 14 px body, 13 px captions, a 36 px
  title - and those numbers were handed to the text engine as points, so
  every text came out a third larger than drawn (14 pt is 18.7 px), half as
  large again as the fields, the dropdowns and the downloads strip in the
  same window, which take their size from the theme. The desktop's font
  size, its text scale and `Appearance.conf`'s `fontsize` and `scale`
  changed nothing. A size is now the design's pixels made the theme's
  points (`Theme::Pt`, `StoreTheme.h`): the design's body is the theme's
  `Body` - the size of every field and menu on the machine - and each other
  size keeps its proportion to it, so the store's text is the size of the
  text around it (9 pt on a stock Windows, where it was 14) and grows with
  the text scale. The body text is in the theme's interface font, as the
  fields beside it always were (it was Inter, whatever the desktop's font);
  headings, app names and the wordmark stay in Manrope. A change of the
  desktop's font, its size or the text scale re-sets every text of the open
  window. The filter checkboxes, the search and code fields, the chips and
  the text areas of the settings, the profile and *Report a problem* take
  their sizes the same way.
- Web store: the same sizes, so its text is no longer a third larger than
  the design either; its body stays in Inter, the face its runtime carries
  (a browser has no desktop font to take).

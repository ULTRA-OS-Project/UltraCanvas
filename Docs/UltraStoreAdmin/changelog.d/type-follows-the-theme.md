- **The text was a third too large, and followed no font setting**, as the
  store's was (UltraStore's changelog, the same change). The design's sizes
  are CSS pixels - a 14 px body, 13 px on buttons and in tables, a 24 px
  heading - and they were handed to the text engine as points: 14 pt is
  18.7 px, larger than the fields, the lists and the sidebar in the same
  window, which take their size from the theme, and neither the desktop's
  font size nor its text scale reached it. A size is now the design's
  pixels made the theme's points (`Theme::Pt`, `AdminTheme.h`): the
  design's body is the theme's `Body` and each other size keeps its
  proportion to it. The labels and buttons are in the theme's interface
  font, as the fields beside them always were (they were Inter, whatever
  the desktop's font); the headings stay in Manrope. A change of the
  desktop's font, its size or the text scale re-sets every text of the
  open window.

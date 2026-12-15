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
- **The window keeps the design's proportions at any text size**, as the
  store's now does. Its lengths were fixed pixels - 34 px fields, 180 px
  labels, the table's columns, the dashboard's tiles - whatever the size
  of the text in them. Every length is now the design's pixels at the same
  unit as the text (`Theme::Unit`, `Theme::Px`), the window opens at the
  design's size at that unit (never larger than the screen), and a change
  of the desktop's font size or text scale builds the open window again at
  the new one: the page that was open is shown, and an app's form keeps
  its unsaved edits. A text typed into another page's fields is lost in
  that rebuild; while a job runs it waits for the job's end.

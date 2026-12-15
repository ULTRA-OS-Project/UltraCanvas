- **The line gallery is tested**: what a line's style is made of - the
  width profiles, the brushes, the dash patterns - and how a style is put
  into a line and read back from one moved out of the window's code into a
  header of its own (`ArtCreatorLineGallery.h`), where a test reaches it.
  `ArtCreatorLineGalleryTest` holds it to this: every profile, brush and
  dash style reads back as itself at any line width; the dashes keep their
  proportions when the width changes; a dash pattern an imported drawing
  brought is left alone; a line without arrowheads leaves the arrow size as
  it was. Nothing changes in what is drawn.

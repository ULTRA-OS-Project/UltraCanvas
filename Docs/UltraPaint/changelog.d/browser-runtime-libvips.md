- **UltraPaint on the threaded browser runtime has its filters and bitmap
  types.** On the UltraCanvas runtime built threaded, with libvips, Filters,
  Curves, Colour to Alpha, Export with Options and Save to PNG, JPEG and the
  other bitmap types work as on UltraPaint's own page. On the
  single-threaded runtime they still say they need libvips.
- **Save As proposes a name in a type the build writes.** It proposed the
  picture's own name, or `untitled.png`, whatever the build could write, and
  where it could not the dialog added a type it could to it
  (`untitled.png.ucd` in a browser without libvips). A name in a type not
  written (an imported drawing's `.svg`) now takes `.png`, or `.ucd` where
  PNG is not written either; layered `.ucd` and bitmap names stay.

- **A picture keeps its resolution and its colour profile.** Opened and saved
  again, it used to come out without either: a page scanned at 300 dpi printed
  several times too large, and a photo in Adobe RGB or Display P3 turned pale.
  Both are written back now, into every picture format that holds them and into
  the two files that keep layers, `*.ucd` and `*.ucraster`.
  - The pixels are not converted: an image in a wider colour space looks paler in
    the editor than it is, as before, and is right in the file.
  - *Scale Image* keeps the dots per inch, so twice the pixels are twice the size
    on paper. Turned by 90 degrees, a resolution that differs across and down is
    turned with it.
  - An older UltraPaint opens such a `*.ucd` as before and does not see the two.

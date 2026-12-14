- **The profile picture cropper showed a black square on a desktop scaled to
  120%.** `RenderContextCairo::DrawPartOfPixmap` (1.0.21) refused a source
  rectangle that reached past the pixmap's `GetWidth()` / `GetHeight()`, and
  at a fractional device scale those read one pixel short: a 4000-pixel
  picture is decoded at 4800 raw pixels and tagged 1.2, and 4800 / 1.2 is
  truncated to 3999. The cropper (ChatCube's "Place your picture") draws the
  whole picture and was always refused; its previews draw a full-height square
  and stayed empty until the slider zoomed in. It now measures the pixmap
  unrounded (raw pixels over the device scale) and draws the part of a source
  rectangle that is on the pixmap, in the matching part of the destination -
  as a canvas's `drawImage` does - rather than nothing. `ProfilePictureTest`
  renders the cropper and a preview at 120%.

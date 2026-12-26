- **A child drawn in a container's padding answers the pointer.** A container
  that does not clip its children (`style.clipChildren = false`, as
  `UltraCanvasCard`) draws one placed over its padding, but
  `FindElementAtPoint` only looked inside the content box: the pointer over it
  found the container, so neither the child's cursor nor its tooltip was shown -
  the size grip in the corner of an UltraDesktop widget card kept the arrow.
  What is drawn there is now found there; a container that clips is as before.
- **The diagonal resize pointers on Linux.** `UCMouseCursor::SizeNWSE` and
  `SizeNESW` take the theme's `nwse-resize` and `nesw-resize` (or the older
  names a theme has instead), and the X cursor font's corners where it has
  none. Both were one and the same upright shape, `XC_sizing`.

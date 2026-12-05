- **`ConvertToPath` keeps the element's effects.** The path that replaces a
  rectangle, ellipse, line or polygon now carries its shadow, feather,
  contour and bevel (`VectorElement::Effects`) as well as its style and
  transform; before, they were dropped.

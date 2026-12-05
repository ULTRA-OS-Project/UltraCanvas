- **Dropdown, Spinner and Checkbox `SetFontSize`**: a text size set by hand
  that a theme change keeps (a checkbox's `SetFont` family too), while the
  colours still follow the theme - as a label's, a button's or a tree
  view's already did. Before, a dropdown among 11 pt labels showed the
  theme's 12 pt body size, a checkbox's `SetFontSize` was undone by the next
  theme change, and a size written into a spinner's `GetStyle()` went back
  to the theme's at the next change.

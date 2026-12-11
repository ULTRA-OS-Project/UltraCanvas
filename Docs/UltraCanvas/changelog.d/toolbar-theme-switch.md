- **A toolbar's buttons kept the old theme's faces after a theme change.**
  The toolbar styles each button it holds with `SetStyle`, which stops the
  button following the theme, and its appearance sets only a button's hover,
  text and disabled colours. A bar built under the dark theme and switched to
  the light one kept its dark faces, pressed fills and borders under the
  light theme's dark text, which was hard to read. `UltraCanvasToolbar::ApplyTheme` now
  puts the theme over each button's face, pressed fill and border (by the
  button's `ButtonVariant`) before applying the appearance. A button keeps
  its shape and `useIconAsMask`; a flat bar's buttons stay flat.
  `Tests/ToolbarThemeTest.cpp` covers it.

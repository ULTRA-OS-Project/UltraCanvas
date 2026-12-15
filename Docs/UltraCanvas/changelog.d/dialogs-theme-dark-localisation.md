- **The framework's dialogs follow the theme, the dark look and the language.**
  The Metadata, 3D model view, Curves, CSV export / import and image export
  dialogs took hard-coded colours and English text: they now draw in the
  theme's roles (so they are dark in the dark look) and every label, tooltip
  and message goes through `Tr`, translated in all 30 languages. The file
  dialog's toolbar icons and view buttons are drawn as masks in the theme's
  ink, and its breadcrumb takes the theme's style. The CSV dialogs' option rows
  and the Curves buttons wrap instead of being clipped in longer languages.
  The spreadsheet's dialogs and menus, the file display's operation verbs,
  PixelFX's metadata text and the 3D model rasterizer's errors are
  translated too.

- **A menu layout's submenu titles are shown in the reader's language.**
  `MaterializeLayout` shows a submenu's title through `Tr`; the layout keeps
  it in English, as a saved arrangement finds its submenus by it, and a
  title a user typed has no translation and shows as typed. The toolbar's
  context menu (*Fold*, *Unfold*, *Hide*, *Customise Toolbars*) goes through
  `Tr` as well, translated in every language.
- **`UltraCanvasVectorCanvas` follows the theme.** The pasteboard and the
  rulers take the look (`UltraCanvasTheme::ForThisLook` of their light
  colours); the page keeps the drawing's colour. `SetPasteboardColor` sets a
  pasteboard the theme then leaves alone.

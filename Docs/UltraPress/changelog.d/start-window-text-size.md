- **The start window follows the text size.** Every text in it is the
  theme's size, and the window takes the page's height again when that
  changes - a larger text size while it is open, a message of more lines.
  A field's caption is never cut: its column widens for it ("Site name" at
  a large text size), and one too long for half the row - a longer wording
  in another language - is on two lines. (Framework:
  `UltraCanvasStartPage` 1.7.1, `onHeightChanged`.)

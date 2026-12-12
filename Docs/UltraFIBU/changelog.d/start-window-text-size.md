- **The start window follows the text size.** Every text in it is the
  theme's size, and the window takes the page's height again when that
  changes - a larger text size while it is open, a message of more lines.
  A field's caption is never cut: its column widens for it, and one too
  long for half the row ("Geschäftsjahr beginnt am" at twice the text size)
  is on two lines.
  The reason under the form has the room it needs. (Framework:
  `UltraCanvasStartPage` 1.7.1, `onHeightChanged`.)

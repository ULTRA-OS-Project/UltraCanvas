- **`UltraCanvasStartPage`: every text at the theme's size, nothing cut at a larger one.**
  The page set its sizes by hand - a 22 or 30 pt title, a 14 or 15 pt hint,
  15 pt headings, 12 and 13 pt notes and captions, 13 pt tile texts - in
  boxes of fixed pixel heights. Under a theme whose base is not the bundled
  12 pt (Segoe UI 9 on Windows), a host text scale, or a font with taller
  lines, the texts did not match the rest of the interface and the boxes cut
  them. Now:
  - the headings are the theme's heading size and the notes, captions,
    status line, buttons and tile texts its body size, by following the
    theme; the title and the hint are the body size a fixed number of times
    over (22/12 and 14/12; 30/12 and 15/12 in a column of their own), the
    title as large as fits its column where that would be wider than it;
  - each part is as tall as its text needs in that font, measured on a
    surface of the page's own, and never shorter than it was at the bundled
    font - so a page at the default look is as it was, a hint, a note or a
    message of more lines than its room has them, and a row is taller where
    the text is larger;
  - widths follow too: a field's caption wider than its column widens the
    captions of its section (the inputs stay in line), a section's button
    and the button beside the action are as wide as their text needs, and an
    input with a size of its own grows with the text;
  - the page keeps its parts and lays them out again when the theme changes,
    after `SetHint`, `Say` and `SetLogo`, and on the new `Refit()` (after an
    application changed a note's text); `onHeightChanged` tells the window
    sized to `PreferredHeight()`;
  - `AddTiles`' texts are whole like the recent names: a row of tiles is as
    tall as its longest text needs, two lines at least.
  - no text is cut, whatever its length: a field's caption that needs more
    than half its row (a long word in another language, a large text size)
    goes on as many lines as it takes, with its input in the middle of them;
    a heading longer than the column and a title too long even at the body
    size have a second line; the hint, the notes and the status line break
    inside a word wider than their column.
  The buttons' hand-set 14 pt was never applied (a style set through
  `SetStyle` follows the theme's body size) and is gone. `StartPageTest`
  runs the page at twice the text size and back, and lays every label out
  on surfaces at 1x to 3x - what a window on a scaled Windows display or a
  Retina one draws on - where each must have the room its text takes.
- **An image read before anything started the image library crashed.** In a
  process that had not called `UCImageRaster::InitializeImageSubsysterm` - a
  test, a tool, a host application reaching an image element first - libvips
  refused a file that was not there or was no picture through an error path
  that needs its init, and the process ended with a segmentation fault in
  `vips_error`. The first image read now starts the library itself (a no-op
  once an application has), so such a file is refused with its reason.

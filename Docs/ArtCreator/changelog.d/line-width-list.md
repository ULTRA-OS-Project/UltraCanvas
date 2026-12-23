- **The line width has a list of widths, and follows what is typed.** The
  *Line width* field in the option bar was a number with two small step
  arrows. Its arrow now opens a list - 0, 0.25, 0.5, 0.75, 1, 2, 4, 8, 16, 24
  and 36 pt - and any other width is typed into the field. The drawing changes
  with every key, not only on Return; Esc goes back to the width before, and
  one typed number is one undo step. The arrow keys and the wheel still step
  the width.
  - **With the drawing tools the width changes the selected object too**, as
    the line's style, arrowheads and brush did already: a rectangle just drawn
    takes a new width without a change to the Selector.
  - **0 is no line.** The object keeps the line's colour, dashes and
    arrowheads for when it has a width again. An open line drawn at 0 becomes
    a hairline, so that it can be seen.
  - Stepping a selected line's width with the Selector no longer stops after
    one step: the field was rebuilt under the key that was held.

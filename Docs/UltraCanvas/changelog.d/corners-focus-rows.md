- **One set of corners.** Buttons, fields, dropdowns, spinners, date and time
  pickers, tag inputs and segmented controls stand in a form with the same
  corners, 4 px; they had 0, 3, 4 and 5. Menus, opened lists, tooltips, dialogs
  and cards have 8 px, checkboxes, swatches and the highlight of a row 3.
  - The person's *Corners* (UOS-Settings > Appearance > Look, `corners=` in
    `Appearance.conf`) now shapes all of them: *Square* is 0, *Round* 8, 12 and
    5 px, at once, in every running application.
  - A dropdown, a text field, an auto-complete and a spinner draw the radius
    their styles declare; it was read by nobody. A spinner's field and buttons
    are one frame.
  - A list opened by a dropdown, an auto-complete or a font list is a panel
    like a menu's, with room round its rows.
- **One line round what has the keyboard.** 2 px, along the control's own
  corners, in the theme's focus colour; it was 1 px on fields and pickers, a
  second square frame inside a dropdown, half transparent on checkboxes. A
  segmented control, which took the keyboard and did not say so, shows it, a
  date and a time picker do while their field is typed in, and a dialog's main
  button keeps a pixel between the line and its face of the same colour.
- **One height for the rows of an opened list.** Dropdown, auto-complete, font
  list and menu have 28 px at 12 pt, growing with the text; they had 24, 26 and
  28, and a menu opened from a menu bar the bar's 32.
- A segmented control's border lies inside it; half of it was cut off.
- **For code:** `cornerRadius` and `borderRadius` of a style are
  `ThemeRadius::Control`, `Surface` or `Mark` unless a number is set; read them
  through `ThemeCorners`. An `itemHeight` of 0 is the theme's row; read it
  through `RowHeight()`. `UltraCanvasControlFrame.h` (`DrawControlFrame`,
  `DrawFocusLine`) draws the frame and the line, and
  `UltraCanvasListView::SetOpenedLook` an opened list's panel.
  `CheckboxStyle::Standard` follows `cornerRadius` too.
- `scripts/check_ui_reuse.py` finds a style whose corners start at a number and
  a focus line stroked by hand; `ControlShapeTest` measures both.

- **A slider takes the keyboard focus: the arrow keys, Home, End and Page Up /
  Down move it, as its documentation said all along.** `UltraCanvasSlider`
  handled the keys but never accepted the focus (`AcceptsFocus()` was the
  default, `false`), so no key ever reached it. Now a press or Tab gives it
  the focus, in every style.
  - The focus shows: a rim on the handle, on a knob's cap and a field's
    outline, or a frame around a style with no handle
    (`SliderVisualStyle::hasFocusRing`, `focusRingColor`; the theme's focus
    role).
  - `SetFocusOnClick(false)`, as on `UltraCanvasButton`: Tab reaches the
    slider, but a press leaves the focus where it was. Set where the view
    beside the slider has arrow keys of its own, which go on working after a
    drag: the options, layer opacity and Adjust panel of UltraPaint, the
    options and the display quality of ArtCreator, the inspector, zoom and
    volume of UltraVideo, the media viewer's picture adjustments, the font
    viewer's size, the audio player and recorder, and the zoom of the profile
    picture's frame. `SetAcceptsFocus(false)` makes a slider no stop at all.
  - Keys held with Ctrl, Alt or the command key pass the slider by, so
    shortcuts like Alt+Left still reach the window.
  - Two handles: Tab goes from the lower handle to the upper and then on to
    the next element (it used to go round between the two for good); the handle
    pressed last is the one the keys move; with none active both move and keep
    their distance; Home, End and Page Up / Down work there too.
    `GetActiveHandle()` says which handle is active.

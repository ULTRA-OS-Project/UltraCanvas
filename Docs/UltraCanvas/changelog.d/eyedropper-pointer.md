- **`UCMouseCursor::Eyedropper`: the pointer of a tool that picks a colour.** An
  element sets it with `SetMouseCursor` like any other shape. Windows, macOS,
  Linux (X11 and Wayland) and the browser show
  `media/lib/cursor/color-picker.png`, with the crosshair where that is missing;
  Android's desktop draws its own.
  - The colour picker's screen pick uses it in place of loading the picture
    itself, so it is an eyedropper in the browser too, where the page carries the
    picture (UltraPaint's does).
  - The picture has a white rim. Its dark tip, which is where the colour is
    taken, could not be seen on a black ground. Windows draws it from the new
    `color-picker.svg`, sharp at 125 % and 150 %.

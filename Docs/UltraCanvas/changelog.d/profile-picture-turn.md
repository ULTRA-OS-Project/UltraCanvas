- **The profile picture dialog turns the picture a quarter clockwise.** A
  button beside the zoom slider ("Rotate 90° Clockwise", the
  `rotate-right.svg` icon) and **R** on the cropper turn the picture. The
  part that was in the middle of the circle stays there, and four turns
  bring it back as it started. `ProfilePictureFrame` (1.2.0) gains
  `quarterTurns`, `TurnedSize`, `SourceSquareIn` and `TurnedClockwise`.
  `SquareIn` and `Clamped` still take the picture's own size and work in the
  turned picture. The cropper and the previews draw the picture turned, and
  `CropProfilePicture` turns its pixels before it crops.
  `UltraCanvasProfilePictureCropper::TurnClockwise` / `GetQuarterTurns`
  turn the picture from code. `ProfilePictureTest` checks the frame for each
  turn and the crop both ways (red on top after one turn, blue after three),
  and that the cropper and a preview draw the picture turned.

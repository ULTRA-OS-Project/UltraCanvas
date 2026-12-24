- **A group box's title that is too long ends in "…".** It was cut off in the
  middle of a letter at the frame, and ran under a close button at its right.
  It now stops before the frame or the first button, and pointing at it shows
  the whole title as a tooltip (unless the box has one of its own).
  `UltraCanvasGroupBox::GetShownTitle` tells what is drawn; `GetTitle` stays
  the whole title.

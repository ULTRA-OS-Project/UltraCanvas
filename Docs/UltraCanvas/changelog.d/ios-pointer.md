- **iOS: an iPad's trackpad, mouse and Pencil.** The input part of phase 5 of
  the iOS port (`Docs/UltraCanvas/iOSPortInvestigation.md`).
  - A trackpad's or mouse's presses are mouse events, not fingers: the right
    button opens context menus, and a double click is iPadOS's own click
    count. The Info.plist template opts in with
    `UIApplicationSupportsIndirectInputEvents`.
  - Moving the pointer with nothing pressed - or a Pencil above the screen -
    moves the framework's mouse, so hover highlights and tooltips work.
  - Two-finger scrolling and a mouse wheel arrive as wheel notches in the
    core's directions, at 10 points of travel each. A gesture smaller than
    that still scrolls once.
  - The pointer becomes the I-beam over text and hides for `NoCursor`
    (`UIPointerInteraction`). iPadOS has no arrows or resize cursors, so
    every other shape is its round pointer.
  - Not driven in CI: the simulator cannot press, hover or scroll with a
    pointer from the command line.

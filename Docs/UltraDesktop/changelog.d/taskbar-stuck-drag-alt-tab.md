- **A click on the taskbar brings the application forward again, and its
  button no longer follows the mouse.** A taskbar button brings its
  application forward as it is pressed. That window often came up under the
  pointer, so the button's release went to it, and the bar still held the
  press. The next time the mouse came onto the bar, the bar took that press
  for a drag. The application's button followed the pointer, and while it
  did, every later click on the taskbar and on the organiser bar was taken
  as the drag's end. Applications seemed not to come forward, except through
  Alt+Tab. The bar now ends the press as soon as the mouse moves with no
  button held, or at the next press (framework: `UltraCanvasToolbar`,
  `UCEvent::heldButtons`). A taskbar window button now acts when the mouse
  button is released, as Windows' own taskbar does, so the window comes up
  after the click is over and dragging a button switches nothing
  (`UltraCanvasButton::SetToggleOnRelease`).
- **One desktop per user.** A second start of UltraDesktop - the sign-in's
  and one from a menu or a terminal, or an old build still running after an
  update - now quits, and a newer build takes over from an older one. With
  two desktops, each kept a full-screen window at the bottom of the stack and
  ran its own taskbar. A click on one lifted the other into view, with
  slightly different bars, and the two took the foreground from each other.
- **Alt+Tab shows an overview of the open windows.** Where UltraDesktop owns
  the session (on Linux, and on Windows instead of Explorer), Alt+Tab opens
  every window of the virtual desktop in view as a tile in the middle of the
  screen: the window's picture (live on Windows), its icon and its title,
  the most recently used first. Tab moves on while Alt is held (Shift+Tab
  and the arrow keys go back), and letting go of Alt brings the chosen window
  forward. Enter and a click on a tile do the same; Escape and a click
  elsewhere change nothing. Where the window manager keeps Alt+Tab for
  itself, its own switcher stays.

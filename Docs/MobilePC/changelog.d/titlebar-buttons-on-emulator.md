- **The emulator test presses a window's title-bar buttons.** With the
  desktop on the phone's own screen a finger taps maximize (twice: there and
  back), minimize, and close on the window that then has the focus; each must
  do what it says. The framework's desktop mode logs what a window became and
  where the buttons are - see the framework's changelog.
- **Windows can be closed on the phone's own screen.** With the desktop on
  the phone, a window's title-bar buttons were squeezed to a few points under
  a long title, and windows opened on the TV lay half past the phone's right
  edge when the display was unplugged. Both are fixed in the framework: the
  buttons keep their size, and every window is brought onto the screen - one
  too big for it (UltraPaint, ArtCreator) with its title bar's buttons on it.
- **A dialog can be closed by its close button, and moved.** A modal dialog
  (a question, a message) blocked presses on its own title bar. Fixed in the
  framework.

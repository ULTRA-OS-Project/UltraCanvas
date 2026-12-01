- **The file dialog: Home and Computer buttons, the home folder first, and a
  window that resizes and maximizes.** The toolbar starts with a **Home**
  button (the user's home folder) and a **Computer** button (a drop-down of
  every drive and mounted volume) before **Up**. A dialog given no folder and
  with none remembered opens in the home folder, no longer in the working
  directory (the install folder of a program started from a shortcut). On
  Windows a `WindowType::Dialog` window now honours `resizable`,
  `maximizable` and `minimizable` (it had a fixed frame whatever its config
  said): the file dialog has a sizing frame and a maximize box, and never
  gets smaller than 520 × 380. A maximized dialog does not leave its
  screen-filling size behind for the next one.

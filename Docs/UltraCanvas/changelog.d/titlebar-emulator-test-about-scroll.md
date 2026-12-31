- **UltraCanvas Demo: the About window fits a small screen.** A phone gives
  the window its whole screen, whatever size it asked for; on one turned on
  its side (or simply short) the OK button lay below the bottom edge, with
  nothing to scroll. The text now scrolls above the OK button, which stays
  in view, and its lines wrap to the window's width instead of being cut
  (the dividers are as wide as the window, not 600 px).
  - `UltraCanvasDemo --audit-layout` audits the About window as well
    (`--audit-page about-window`): at its desktop size and at two a phone
    gives it, 640x320 and 320x640, nothing may be cut and the OK button must
    lie wholly inside the window - with texts 40% longer too (`--pseudo-loc`).
  - The emulator test (`scripts/android-emulator-smoke.sh`) starts the demo
    with its About window twice, the display on its side and upright; a
    button not wholly on the screen fails it (it pressed the back button
    instead before).
- **Android desktop mode says in logcat what a window became**:
  `desktop window '<title>': minimized | maximized | restored`,
  `desktop window '<title>' closed, N window(s)`, and where the buttons of the
  focused window's title bar are (`desktop title bar of '<title>': minimize
  at X,Y maximize at X,Y close at X,Y px`, written when they moved).
  `scripts/android-mobilepc-smoke.sh` uses them: with the desktop on the
  phone's own screen it taps maximize twice, minimize, and close on the
  window that then has the focus, and requires each to happen. The title
  bar's buttons, which did nothing on Android until 0.9.662, had only a
  Linux test.
- **A window on a small screen can be closed.** The emulator test above found
  three more faults in windows on a phone's 320-point screen, all in the
  framework:
  - **A long title squeezed the title bar's buttons.** The title asked for
    its text's width and the buttons gave way: each a few points wide, and
    past the bar's right edge. `UltraCanvasEmbeddedWindowFrame` now gives the
    title what the buttons leave; the buttons keep their size.
  - **Windows kept their place from the bigger output.** Cascaded on a TV,
    they lay half past the phone's right edge when the desktop moved there,
    their close buttons out of reach, and a window opened on the phone was
    centred with the size it had asked for, not the one it got.
    `UltraCanvasEmbeddedWindowManager` now puts a window it places wholly in
    the work area where it fits, and brings every window onto the output when
    `SetOutputSize` changes it; one too big to fit (UltraPaint's and
    ArtCreator's smallest size is 900 points wide) has its title bar at the
    top and its right end - the buttons - on the screen. A window re-maximized
    into a new work area keeps the rectangle it is restored to (it was
    replaced by the old maximized one).
  - **A modal dialog's title bar was dead.** While a modal window is open the
    application swallows every press not aimed at it - and with an embedded
    window manager its title bar is a window of its own: the dialog could
    not be closed by its close button, nor moved (MobilePC's question about
    the phone's files). `UltraCanvasApplicationBase::WindowDecoratedBy` says
    whose title bar a window is (the Android backend answers from its desktop
    mode), and a modal window's own title bar is no longer blocked.
  - `Tests/EmbeddedWindowFrameTest` and `Tests/EmbeddedWindowManagerTest`
    cover all three.
  - The emulator test closes a dialog that has the focus by its title bar's
    close button before it presses the buttons of the window behind, and its
    About step waits for the display to have turned (at 420 dpi the demo
    comes up upright and is turned a moment later).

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

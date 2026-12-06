- **Android: a second window can be used - the demo's About window closes.**
  An activity has one surface and every phone window fills it, but the first
  window made received every touch, key and back press, whatever was shown
  over it. With a modal window on top the core then discarded each tap as not
  aimed at the modal window: UltraCanvas Demo drew its About window at start
  and the OK button could not be pressed, nor could anything else.
  - `UltraCanvasAndroidApplication` now keeps the phone windows as a stack
    (`UltraCanvasScreenWindowStack`, a header in `UltraCanvas/include/` the
    iOS backend shares; `Tests/ScreenWindowStackTest` checks its order on any
    platform).
    The topmost visible one is the screen: it alone presents, and
    `GetPrimaryWindow()` returns it, so touches, keys, the IME's text and the
    back button go to it. `Show()` and `RaiseAndFocus()` put a window on top;
    hiding or closing it uncovers the one beneath, which is repainted and
    given the focus. The back button so closes a dialog before the
    application.
  - A gesture stays with the window its press went to, and the surface's
    lifecycle (created, destroyed, resized, rotated) reaches every phone
    window, so one that was beneath has the right size when it is uncovered.
  - The application's destructor destroys its windows before its own members
    go, as the base class asks of every platform.
  - `scripts/android-emulator-smoke.sh` had always started the demo with
    `--no-about`, which is why this was not seen. Its last step now starts it
    without, taps the OK button (the demo logs where it is) and requires the
    tap to land on it and the main window to come back with a frame.
  - Checked with the NDK's compiler and a dry run of the script against a
    stand-in `adb`; not yet run on a device or an emulator. See *Phone mode:
    one surface, a stack of windows* in `UltraCanvas/OS/Android/README.md`.
- **The embedded window manager's title-bar buttons click.**
  `UltraCanvasEmbeddedWindowFrame` tells a press on minimize, maximize or
  close from a press on the title by the element under the pointer, and
  looked that up at the event's `pointer` - which, by the time a window's
  event filter runs, is local to the element the press is handed to. A press
  on a button was looked up near the bar's top-left corner, found the title,
  began a window move and was consumed: the button never saw it. It is looked
  up at `pointerWindow` now. This is what kept MobilePC's windows on Android
  from being closed, minimized or maximized. `Tests/EmbeddedWindowFrameTest`
  sends presses through the application's dispatch and fails on the old code.

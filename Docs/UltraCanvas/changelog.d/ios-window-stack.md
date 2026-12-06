- **iOS: a second window can be used.** The iOS backend had the fault found
  on Android in UltraCanvas Demo's About window: the root view has one layer
  and every window fills it, but the first window made received every touch,
  key and pointer press, whatever was shown over it - and every window put
  its frames into the layer, so one beneath could replace the one on top.
  With a modal window on top the core discarded each tap as not aimed at it.
  - `UltraCanvasiOSApplication` keeps its windows in the stack the Android
    backend uses (`UltraCanvasScreenWindowStack`). The topmost visible one is
    the screen: it alone presents, and `GetPrimaryWindow()` returns it, so
    fingers, the pointer, keys and the keyboard's text go to it. `Show()` and
    `RaiseAndFocus()` (a no-op before) put a window on top; hiding or closing
    it uncovers the one beneath, which is repainted and given the focus.
  - A finger's gesture and a trackpad's press stay with the window they began
    in. The view's size changes and the background reach every window, not
    only the one on screen. The margins' colour follows the window on screen.
  - A window going away clears the layer only when no window is left to draw
    into it, and the application's destructor destroys its windows before
    its own members go, as the base class asks of every platform.
  - `Tests/iOS/UltraCanvasIosUiCheck.mm` opens a modal window over the first
    and requires the screen and the taps to follow it, and to come back when
    it closes.
  - Checked by compiling the two changed sources against stand-in UIKit
    headers on Linux; not yet built with Xcode or run on a simulator (the iOS
    workflow runs on `main` and by hand). See *One view, a stack of windows*
    in `UltraCanvas/OS/iOS/README.md`.

- **Android: the soft keyboard no longer covers the bottom of the window.**
  The activity is full screen, so the system never resized it for the
  keyboard, and whatever was at the bottom - a chat's message field, a form's
  last fields - was hidden behind it while typing. `UltraCanvasActivity`
  now measures the keyboard (the IME insets from API 30, the visible frame
  before) and passes its height to the native side
  (`nativeOnKeyboardHeight`), and a phone's window is laid out again in the
  part of the screen above it, and again at full height when it goes. The
  buffer stays the window's size, so nothing is stretched: the strip under
  the keyboard repeats the frame's last row while the keyboard slides. The
  presented-frame line in logcat gives the keyboard's height and the height
  laid out in (`keyboard 790 px, laid out in 1080x1610`), and `keyboard: N
  px` is logged at each change. The desktop on a phone keeps its own layout.
  Documented in `UltraCanvas/OS/Android/README.md`, *Room for the keyboard*;
  checked on the emulator by ChatCube's new test.

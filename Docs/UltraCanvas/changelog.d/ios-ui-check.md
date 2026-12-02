- **iOS: the simulator check drives the UI.** `UltraCanvasIosCheck` now ends
  with a window of widgets (`Tests/iOS/UltraCanvasIosUiCheck.mm`, Objective-C++)
  fed through the entry points UIKit calls, so phase 3 of
  `iOSPortInvestigation.md` is checked in CI rather than only written:
  - the window is the safe area (its size is the root view's content frame,
    inside the safe-area insets);
  - a tap (`HandleTouch`) clicks a button, and a tap on a text field makes the
    view the keyboard's first responder, correcting for plain text, secure
    and uncorrected for a password, the email keyboard for an email field;
  - text arrives as the keyboard sends it - `insertText:`, an
    autocorrection's `replaceRange:withText:`, a composition
    (`setMarkedText:` / `unmarkText`) and `deleteBackward` - and the field
    holds the result after each; the keyboard's document is the text before
    the caret;
  - the window gives way to a docked software keyboard (a skip where the
    simulator shows none);
  - a trackpad's two-finger scroll (`HandlePointerScroll`) moves a scroll
    view;
  - the document picker is presented for opening and for saving and cancelled
    as a user would; `OpenFile` answers nothing and `SaveContent` false.
  The root `CMakeLists.txt` enables Objective-C++ for iOS builds.
  The check found that a text field or text area gave the keyboard no
  document: the text before the caret was read only through `IAccessibleText`,
  which neither has, so each loop turn wiped the view's copy and a correction
  was typed after the text instead of replacing the word. `TextBeforeCaret`
  now reads their own text and caret.

- **iOS: spell checking through UITextChecker.** The iOS backend's spell
  checker was a stub; it is now `UITextChecker`, the system checker behind
  UIKit's text views. It knows the languages iOS has dictionaries for, uses
  the user's first one by default, and keeps the words they taught it. A word
  added to the dictionary is learnt for every app, as UIKit's own "Learn
  Spelling" does. `UltraCanvasIosCheck` checks a misspelling and its
  correction in the simulator.

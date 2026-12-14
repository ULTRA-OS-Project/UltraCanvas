- **Close or minimize the window after a copy.** Settings, *Display → After
  copying an entry*: *Keep the window open* (as before, the default),
  *Minimize the window* or *Close the window*. It applies to a copy from the
  list - the Copy button, Enter, a double-click, *Copy* in the row menu - so
  one click takes you back to the program you paste into. Closed, the program
  stays in the background (on Linux the one that copied serves the paste),
  and the next start shows the window at once; *Quit* in the *More* menu ends
  it. Needs the framework's `ClipboardHistoryPolicy::afterCopy`.

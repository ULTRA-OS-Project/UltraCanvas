- **Super+Space is no tap of the Super key any more (X11).** Under a window
  manager that holds the Super key for itself (GNOME, Cinnamon, Xfce)
  `UltraCanvasGlobalShortcut::Start("Super", ...)` took Super+Space - the next
  keyboard layout - for the key pressed by itself, and did not notice the key
  pressed by itself: an XInput 2.0 client gets no raw events during another
  client's grab. It asks for XInput 2.2 now. Super+click and Super+wheel are
  no tap either.
- **UltraCanvasShortcutInput: a field that takes a keyboard shortcut by its
  being pressed**, and **KeyShortcut**, a key combination as a value: read,
  written, compared, and taken from a key event
  ([doc](../UltraCanvasShortcutInput.md)).
- **A focused button is not clicked by Space or Return with Super, Ctrl or Alt
  held.** Switching the keyboard layout with Super+Space pressed whichever
  button had the focus.
- **A global shortcut can be any key a `KeyShortcut` names on Linux**
  (`Super+Space`, `Ctrl+;`, `Super+PageUp`), not only the names X11 has for
  them. `UltraCanvasGlobalShortcut::IsSessionManaged` says whether the session
  gives the shortcuts out (Wayland).
- **A letter key is its Latin letter with a layout that has none** (Linux):
  with a Cyrillic or Greek layout active its `UCEvent::virtualKey` was
  `Unknown`; it is the letter another of the person's layouts has on that key.

- **Cut, Copy, Paste and Select All where a text field is right-clicked, or a
  finger rests on it.** A single-line text field had no menu at all, and an
  editable text area only its spelling suggestions, so on a phone - which has
  no Ctrl key - nothing could be pasted into a field, and a word selected with
  a double tap could not be copied. Both now open a menu with the four
  commands; what cannot be done now is dimmed, a read-only field offers no Cut
  or Paste, a password field no Cut or Copy. A program with a menu of its own
  (`onContextMenu`) keeps it, and `SetEditContextMenu(false)` turns this one
  off.
  - **On iOS it is Apple's own edit menu**, so pasting text copied in another
    app does not ask *Allow Paste* first. On an iPad's keyboard Cmd+X, Cmd+C,
    Cmd+V and Cmd+A work in a field; they did nothing before.
  - On iOS the keyboard no longer goes down when text is selected in a
    single-line field.
  - A finger resting on the selected text no longer drops the selection; a tap
    on it still does. The tremor of a resting finger selects nothing.
  - A finger that rested on a field at the bottom of the screen got no menu
    when its press raised the keyboard, which moved the field away from it. A
    hold now goes to what was pressed, wherever it is by then.
  - A right-click on a text field no longer moves the caret as a left click
    does when it lands on the selection.
  - In a list whose text is being selected with a finger
    (`claimsTouchDragInCell`), a finger that rests before it drags goes on
    selecting instead of opening the row's menu.
  - `UltraCanvasEditMenu.h` gives a text element of your own the same menu.

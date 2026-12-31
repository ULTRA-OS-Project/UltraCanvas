- **Super+Space, Ctrl+Space and Alt+Space no longer act on the element that
  has the focus.** Switching the keyboard layout opened a dropdown or a font
  list, chose an entry of an open menu, a list, a sidebar or a calendar,
  ticked a tree's row, picked a tool, flipped a filter chip and opened the
  file dialog of an editable profile picture. Space alone does what it did,
  and Ctrl+Space still adds a row to a tree's multi-selection. Buttons,
  checkboxes, switches and radio buttons were already right.
- **A key pressed with Super held types nothing** into a text field, a text
  area and its hex view, the rich text editor, a tag input or a requirement
  diagram's node being renamed: Super+Space typed a space, and Super with a
  letter the letter. A text field, a tag input and that rename leave Ctrl and
  Alt alone now too, as the others did - but not Option on a Mac, which makes
  characters. `UCEvent::MayTypeText` is that rule, for an element of your own.

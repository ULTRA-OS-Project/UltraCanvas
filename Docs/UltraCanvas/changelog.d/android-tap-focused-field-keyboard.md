- **Android: a tap on the text field that has the caret brings the soft
  keyboard back.** The keyboard was asked for only when text editing
  started, when a field took the caret from nothing. Put away with the back
  button, it stayed away for as long as the same field kept the caret: a tap
  on that field did nothing, and the only way back was to tap something else
  and then the field again. A tap that lifts where it landed, on the field
  that has the caret (or on a part of it), now asks for the keyboard again
  while the keyboard is down, as an Android text box does. A tap anywhere
  else - a message, a button that keeps the caret where it was - leaves it
  down. ChatCube's emulator test found it: its tap on the composer after the
  back button brought no keyboard.
  - `UltraCanvasCaret::GetOwner()` names the widget that has the caret.

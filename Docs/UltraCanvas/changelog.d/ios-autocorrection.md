- **iOS: autocorrection, and a keyboard for each kind of field.**
  - The software keyboard now sees the text it types into: its document is
    the focused widget's text before the caret, in its paragraph. So it
    corrects a misspelt word, offers completions and capitalises the start
    of a sentence.
  - A correction reaches the widget as Backspaces back to the word's start,
    then the new word. After each loop turn that had input, the keyboard's
    copy of the text is compared with the widget's. When a tap moved the
    caret or a field refused a character, the keyboard is told, so it does
    not correct a word that is no longer there.
  - A text input's type picks the keyboard: email address, URL, number pad,
    decimal pad, phone pad or search. Those fields, and passwords, are
    never corrected. A password field shows the keyboard no text at all
    (secure entry).
  - Not driven in CI: no step types on the simulator's keyboard.

- **A double-click on someone else's message selects a word.** On words
  you cannot change - someone else's message, or one of yours that cannot
  be edited - a double-click selected nothing. It now selects the word under
  the pointer, as in other text: letters and digits of any script, with an
  apostrophe inside a word (*don't*, *l'été*); on a punctuation mark that one
  mark, on a space nothing. Ctrl+C (Cmd+C) or **Copy selection** then copies
  it. A double-click on one of your own messages still opens it to edit, and
  one on a link opens the link once, as its first click did.
  - On a phone a double tap on such a message's words starts **Select text**
    with that word chosen, so the bar's **Copy** is at hand.
  - A finger that slides off a link no longer selects words outside
    **Select text**; it scrolls the chat, or does nothing.
  - The Android emulator test now sends a message with a link, checks that
    a finger's drag from the link opens nothing and that a tap on it opens it
    (ChatCube writes `ChatCube: link opened <address>` to the debug log), and
    that ChatCube is still running when it comes back to the front.

- **The hover buttons no longer cover a message's words.** The small icons
  over a message (Reply, Edit, Copy, Delete, Download) stood 16 px into the
  bubble's top right corner, over the first line - a click on a link that
  started there hit the buttons. They now stand on the bubble's top edge
  from above, over its edge and padding only; when there is no room above
  (the message at the top of the chat) they stand under its foot, and the
  date's tooltip goes under them.
  - A click on a message that was not sent shows why half a second later,
    once it cannot be a double click's first any more; a double click there
    selects a word and shows no report, where it showed the report first.
  - The Android emulator test now double-taps the first word of such a
    message - two taps from one `monkey -f` script, 80 ms apart, since each
    `adb shell input tap` is too slow on Android 11 - and checks that
    *Select text* starts with that word chosen, that no report comes up, and
    that **Done** ends it.

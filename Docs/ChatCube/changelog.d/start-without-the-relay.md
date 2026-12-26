- **ChatCube no longer waits for its own network before it shows anything.**
  When the relay could not be reached, the window stayed on *Could not
  connect*, and Matrix, Telegram and the other messengers were not even
  signed in. Now they sign in as soon as your ID is open, and your chats
  show: at once when the relay refuses or another messenger is there, after
  five seconds at the latest when nothing answers. A password or a code
  still comes first, before anything is shown.
- While ChatCube's own network is not connected, a notice over the chats
  says why, with *Try again*; it also tries again by itself, after 15
  seconds and then less and less often. Your ChatCube chats can be read
  meanwhile, and what you write goes once it is connected.

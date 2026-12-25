- **Each device signs in by itself, and every message is sealed for a device.**
  The next step towards one ChatCube ID on several devices. You still see
  nothing of it - no second device can be linked yet - but underneath, your
  computer or phone now signs in with a key of its own, and a message for you
  is sealed for that device, not for your ID.
  - **ChatCube and its server are updated together.** This version needs
    relay 1.11, and relay 1.11 takes no older ChatCube: an older one is told
    to update, and this one says so when the server is older.
  - Messages still on their way when you update are asked for again by
    themselves and arrive a moment later.
  - *Recover my ChatCube ID* on another computer now makes that computer the
    ID's main device; the computer it replaces can no longer sign in.
  - A copy of your ID's key on another computer is no longer enough to sign
    in as you: that computer is told that the ID's main device is elsewhere.

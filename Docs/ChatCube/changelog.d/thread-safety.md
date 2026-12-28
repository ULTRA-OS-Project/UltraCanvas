- **Four places where ChatCube's threads could get in each other's way are
  closed.** Nobody reported a crash from any of them; they were found with a
  checker, and each was a fault that could have shown up, rarely.
  - Signing in wrote your ChatCube ID's key while the thread that delivers
    messages was looking at it.
  - Leaving the local network, when you sign out or close ChatCube, could
    finish just before a connection's thread had said its last word.
  - Changing your name in the profile, while a message was being written or
    shown with it.
  - Signing out just as the connection to the relay was starting.

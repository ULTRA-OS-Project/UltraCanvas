- **Two places where ChatCube's threads could get in each other's way are
  closed.** Nobody reported a crash from either; each could have caused one,
  rarely.
  - Signing in wrote your ChatCube ID's key while the thread that delivers
    messages was looking at it.
  - Leaving the local network, when you sign out or close ChatCube, could
    finish just before a connection's thread had said its last word.

- **Closing a video could end the application on macOS and iOS.** The player
  stopped asking for frames, but did not wait for the one being fetched on its
  own thread, which went on with a player that was gone; an end-of-clip notice
  still on its way did the same. Closing now waits for the frame and drops the
  notice. The iOS check closes a video 25 times while it plays.
- **A frame callback may ask the player for its position while the player is
  being destroyed.** On macOS, iOS, Android and Windows on ARM that ended the
  program.

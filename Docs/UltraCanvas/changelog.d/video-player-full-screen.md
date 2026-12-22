- **A full-screen button for the video player.** With
  `VideoPlayerStyle::showFullScreenButton` the controls of
  `UltraCanvasVideoPlayerElement` end in one, and a double click on the
  picture does the same: `onFullScreenRequested` asks the host for the screen,
  `SetFullScreen` tells the player that it has it. It then takes the keys
  (Escape, F11, Space, Left, Right) while it has the focus. Off by default.

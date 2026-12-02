- **MediaViewer: Auto-replay.** A repeat toggle on the viewer's toolbar
  (`SetAutoReplay` / `GetAutoReplay`, `onAutoReplayChanged`) plays the whole
  list and starts it again at the front: a video or sound that ends moves on
  to the next entry, slideshow or not; the slideshow lets a playing clip or
  sound finish; a list of one replays its file. With it off, the slideshow
  now stops on the last entry instead of going round, and starting it again
  there begins at the first. `AdvanceAfterEntryFinished` is the one place
  the players and the slideshow timer move the list on.

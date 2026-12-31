- **The media viewer goes on to the next clip on the UI thread when a video
  ends.** With Auto-replay or in a slideshow, the end of a clip was handled on
  the decoder's own thread: the viewer changed its window from there and closed
  the decoder that was still reporting, which can end the program or leave it
  hanging. What `UltraCanvasVideoPlayerElement` reports (`onEnded`) comes on the
  UI thread now, so a listener may load the next clip or destroy the player. An
  end that is no longer about the clip that is loaded does not come.

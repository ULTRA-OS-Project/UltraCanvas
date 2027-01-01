# UltraCanvas/include/UltraCanvasVideoPlayerElement.h

- **0.3.1** (2026-12-31) onEnded comes on the UI thread, from the event loop, and only for the clip that is still loaded: a listener may load the next one in it
- **0.3.0** full screen: VideoPlayerStyle::showFullScreenButton (a button in the bar, a double click on the picture), onFullScreenRequested asks the host for the screen, SetFullScreen says it has it; the keys of a player that has it (Escape, F11, Space, Left, Right)
- **0.2.0** VideoPlayerStyle::FromTheme, ApplyTheme: the player takes the theme's accent; a SetStyle by hand stops the following
- **0.1.6** VideoPlayerStyle::showSafeArea draws a dashed title-safe guide (safeAreaInset of the picture in from each edge, safeAreaColor) over it; zoomReferenceHeight makes a Pixels zoom relative to a picture of that height (a proxy file's zoom agrees with the original's).
- **0.1.5** VideoPlayerStyle::videoFit (Contain, Cover, Pixels with zoomPercent) and videoInset place the picture as a host's own frame surface does, so a player shown in its place puts the picture where the surface had it.
- **0.1.4** LoadFrom* resets the per-file frame state; HasVideoFrame() reports whether a frame of the current source has been shown yet (hosts use it to request a still frame explicitly when the load-time preroll delivered none).
- **0.1.3** The transport bar is drawn greyed out and stops responding to input when no media is loaded (VideoPlayerStyle::disabledColor).

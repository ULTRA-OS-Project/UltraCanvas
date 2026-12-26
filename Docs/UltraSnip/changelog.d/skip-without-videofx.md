- **A build with `ULTRACANVAS_USE_VIDEOFX=OFF` configures again.** UltraSnip
  stopped the whole configure step with "UltraSnip needs the VideoFX target";
  it is now skipped with a status line, as the other applications skip what
  they cannot build. A default build (VideoFX on, with or without FFmpeg) is
  unchanged.

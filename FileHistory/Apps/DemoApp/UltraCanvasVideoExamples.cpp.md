# Apps/DemoApp/UltraCanvasVideoExamples.cpp

- **0.2.0** (2026-10-23) the shared page look (UltraCanvasDemoPageKit): playback and recording as cards side by side, the status line and the buttons sized to their text
- **0.1.5** "Start camera" now fully closes any prior (stopped) session and clears the stale recording path before reopening, so it reliably returns to a clean live preview after a recording was stopped (previously it rebuilt the record pipeline and came up blank).
- **0.1.4** "Start camera" is now a real Start/Stop toggle: the camera starts off, the button opens the live feed and becomes "Stop camera", and Stop stops any recording then closes the camera (reset to initial state). The page-load still preview was dropped so the initial/after-stop states match.
- **0.1.3** Hook the recorder's onError to the status label so camera/pipeline failures are shown (red) instead of a stale "Live camera preview." message.
- **0.1.2** The camera is activated on page open and shows a frozen still frame; "Start camera" switches it to the live feed. It also reports why the camera failed to open instead of silently showing "Camera off".
- **0.1.1** Opening a video now auto-plays it (the decode backends only deliver frames while playing, so the surface previously sat on "Buffering..." forever).

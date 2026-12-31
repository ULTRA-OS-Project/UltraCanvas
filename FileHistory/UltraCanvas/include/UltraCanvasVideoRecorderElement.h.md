# UltraCanvas/include/UltraCanvasVideoRecorderElement.h

- **0.4.0** (2026-12-28) two fingers on the preview zoom a camera that can (VideoRecorderStyle::pinchZoomLimit, onZoomChanged)
- **0.3.0** VideoRecorderStyle::previewFit (the camera filling the element) and cornerRadius; no bar when nothing in it is shown
- **0.2.0** VideoRecorderStyle::FromTheme, ApplyTheme: the recorder takes the theme's danger; a SetStyle by hand stops the following
- **0.1.1** Expose onError so hosts can surface camera/pipeline failures (a silent backend error otherwise leaves a stale status message on screen).

# UltraCanvas/core/UltraCanvasVideoRecorderElement.cpp

- **0.3.4** (2027-01-02) the save dialog in the person's language, and a file type's pattern in it once
- **0.3.3** (2026-12-31) the element's callbacks come on the UI thread, whichever thread the camera reports on
- **0.3.2** the camera selector and its list in the person's language ("Default camera", "No camera found"), the selector wider on a wide bar
- **0.3.1** an element destroyed with its camera open closes it while it is still whole
- **0.3.0** two fingers on the preview zoom the camera (HandlePinch)
- **0.2.0** the preview can fill the element (previewFit) with rounded corners; "Starting camera…" and "Camera off" in the person's language, centred; no bar with nothing in it
- **0.1.5** the camera list opens anchored to the camera selector: above it when there is no room below (a recorder at the foot of a window), never over it.
- **0.1.4** CloseCamera() now clears the last preview frame so the surface shows "Camera off" after closing (instead of a frozen still). ShowSaveDialog() appends the recording format's extension when the chosen file name lacks/mismatches it (out -> out.mp4, out.ddd -> out.ddd.mp4).
- **0.1.3** Forward the engine's onError to the element's onError so hosts can show camera/pipeline failures instead of leaving a stale status message.
- **0.1.2** Add a frozen-still preview mode. OpenCamera(false) activates the camera but holds the first captured frame as a still; SetPreviewLive(true) (or starting a recording) switches to the moving feed. Lets a host show a still camera image on load and only go live on demand.

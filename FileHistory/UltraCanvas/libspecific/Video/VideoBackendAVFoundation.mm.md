# UltraCanvas/libspecific/Video/VideoBackendAVFoundation.mm

- **0.4.1** (2026-12-29) Closing the camera waits for the frame being delivered and drops what a recording still had to say: either could reach a session that was gone, and crash.
- **0.4.0** the open camera's light, and on iOS its zoom (SetTorch, SetZoom).
- **0.3.0** iOS: the camera's picture is upright however the phone is held, in the preview and in a recording (the capture connections follow the interface's orientation).
- **0.2.1** Closing a player waits for the frame being fetched and drops an end-of-clip notice still on its way: either could run on in a player that was gone, and crash.
- **0.2.0** iOS. A player with sound holds the app's audio session (Playback) from its first Play() until its teardown.
- **0.1.3** Native fast poster-frame grab. AVFBackend now implements GrabThumbnail via AVAssetImageGenerator (synchronous, no playback / audio device), so video thumbnails no longer fall back to the generic decode-session path that spins up an AVPlayer and can wait up to 8s per clip. Turns each grab into ~50-200ms (e.g. the Album demo's video posters), returning null on failure so the generic fallback still applies.
- **0.1.2** Camera capture adapts to any camera mode. The session preset is chosen from a graceful fallback chain (a tier near the requested height, else High/Medium/Low) instead of hard-pinning 1280x720, and frame conversion defensively refuses any non-BGRA pixel buffer. Resolution/stride are already read from the pixel buffer.

- **The callbacks of `UltraCanvasVideoRecorderElement` come on the UI thread.**
  `onError`, `onSaved` and the state changes came on the camera's own thread,
  so an application that changed a label there, as the demo app and
  UltraAuthenticator did, could crash when a camera failed.
- **`UltraCanvasVideoRecorder` reports a camera that fails while it opens
  once**, from `Open` on its caller's thread, not a second time from the
  camera's.

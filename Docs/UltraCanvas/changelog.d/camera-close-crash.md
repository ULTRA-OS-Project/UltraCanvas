- **Closing the camera could end the application on macOS and iOS**, as
  closing a video could: at the end of a video call, or when a window with the
  camera's picture was closed. The camera did not wait for the frame it was
  just delivering, and the notice that a recording is finished could reach a
  recorder that was gone, as for a recording broken off by closing its window.
  Closing now waits for the frame and drops the notice.

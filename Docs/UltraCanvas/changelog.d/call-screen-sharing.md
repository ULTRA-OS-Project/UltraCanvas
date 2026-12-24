- **Sharing the screen in a call (UltraIM plugin ABI 18, UltraRTC 0.2.0).**
  `UltraRtc_SetVideoConfig` changes a video track's size, frame rate and bit
  rate mid-call (a key frame at the new size; the receiver follows);
  `UltraRtcApiStatus` probes it (41 entries).
  `UltraIM_CanShareScreen`, `UltraIM_SetCallScreenShare` and
  `UltraIM_SendCallScreenFrame` share an application's pictures of the
  screen in a call, the camera paused; the other side gets `CallMediaChange`
  with `UltraIMEvent::isScreenShare`. ChatCube Direct implements it, in video
  calls and in voice calls both sides can show a screen in.

- **The mouse pointer in a screen capture.** `UltraCanvasDesktopShell::CaptureScreenArea`
  takes `withPointer`, and `CanCapturePointer()` says where that works: Windows,
  macOS, X11 with XFixes, Wayland compositors with `wlr-screencopy` (labwc, Sway,
  Hyprland). On those compositors the area is now copied from the compositor into
  memory instead of cropped out of the portal's screenshot file.
- **Recording what the computer plays.** `AudioCaptureConfig::source =
  AudioCaptureSource::SystemOutput` records the default output instead of a
  microphone, on Windows and on Linux with PulseAudio or PipeWire;
  `UltraCanvasAudioDevices::CanCaptureSystemOutput()` says whether it can.
- **All microphones, all cameras, switched off and on.** `ReadAudioInput` /
  `SetAudioInputsMuted` and `ReadCameras` / `SetCamerasOff` in
  `UltraCanvasDesktopShell`, on Linux and Windows. A camera's switch may ask for
  the administrator's password on Linux, so call it off the UI thread.
- **VideoFX: a recording with a sound track.** `VideoFXFrameRecorder::PushAudio`
  takes interleaved float samples beside the frames; AAC in MP4 and Matroska,
  Opus in WebM.

- **Opening a microphone could crash the program, now and then.**
  `UltraCanvasAudioRecorder::Start` started the device first and set up the
  packetiser, the buffer and the frame count behind it - while the device's
  own thread was already writing to them when it delivered at once. That
  ended in a segmentation fault in one of four runs of the call engine's
  test on a machine whose only sound device is ALSA's `null`, and the start
  of a recording could be lost. Everything the device's thread writes is set
  up before the device starts now, `Start` while recording begins again with
  the device stopped in between, and a device that does not start leaves the
  recording made before. `Tests/AudioRecorderStartTest.cpp` runs the recorder
  against a device that delivers before its start has returned.

- **iOS: audio and video.** The rest of phase 4 of the iOS port
  (`Docs/UltraCanvas/iOSPortInvestigation.md`).
  - Audio is miniaudio on Core Audio and video the AVFoundation backend
    macOS uses. Both are on for iOS: they need nothing from the sysroot.
    miniaudio's file is compiled as Objective-C++ there, as miniaudio
    requires on iOS.
  - The audio session is the backend's (`OS/iOS/UltraCanvasiOSAudioSession.mm`).
    Nothing is set at launch, so an app that plays nothing never stops the
    user's music. A stream or video player that plays makes it Playback,
    heard with the silent switch on; one that records makes it
    PlayAndRecord, from the speaker. The last one released deactivates it,
    and the audio it interrupted resumes. miniaudio is told to leave the
    session alone.
  - The microphone permission is iOS's (`AVAudioApplication` from iOS 17).
    The Info.plist template says why an app may use the microphone and the
    camera; without that, iOS ends an app that opens them.
  - `ios-build.yml` launches `UltraCanvasMediaIosCheck` on the simulator, an
    app that plays a video and an MP3 and quits with its verdict.

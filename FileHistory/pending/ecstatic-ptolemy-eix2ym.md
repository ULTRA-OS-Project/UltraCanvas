## Apps/UltraDesktop/ui/UltraDesktopWindow.cpp
the microphones and the cameras are switched off and on in their panels; the bar's symbol is struck through while they are off

## Apps/UltraDesktop/ui/UltraDesktopWindow.h
the microphones and the cameras switched off: DeskScreen::microphoneSymbol and webcamSymbol, deviceUse_, deviceSwitched_

## Apps/UltraSnip/CMakeLists.txt
UltraSnipSound: a recording's sound

## Apps/UltraSnip/ui/UltraSnipRecorder.cpp
the computer's sound and the microphone in the file, the mouse pointer in the picture

## Apps/UltraSnip/ui/UltraSnipRecorder.h
sound (the computer's, the microphone's) and the mouse pointer: Options

## Apps/UltraSnip/ui/UltraSnipSettings.cpp
video.computerSound, video.microphone, video.pointer

## Apps/UltraSnip/ui/UltraSnipSettings.h
a recording's sound (the computer's, the microphone's) and the mouse pointer in it

## Apps/UltraSnip/ui/UltraSnipSettingsDialog.cpp
Videos > Recording: the computer's sound, the microphone and the mouse pointer

## Apps/UltraSnip/ui/UltraSnipWindow.cpp
a recording with the computer's sound, the microphone and the mouse pointer, as the settings say; the status line says what of the sound is missing

## Tests/DesktopShellTest.cpp
the mouse pointer drawn over a capture, and in an area captured from a real X11 display; the cameras' switch, on a made-up tree of USB devices

## Tests/VideoFXTest.cpp
VideoFXFrameRecorder's sound track: samples land at their time, a gap is silent, an overlap is left out, the track is as long as the picture

## UltraCanvas/CMakeLists.txt
Wayland: wlr-screencopy and xdg-output; XFixes for the pointer in a recording

## UltraCanvas/OS/Linux/UltraCanvasLinuxDesktopShell.cpp
CaptureScreenArea with the mouse pointer (XFixesGetCursorImage), where the build and the server have XFixes

## UltraCanvas/OS/Linux/UltraCanvasLinuxDesktopShellAudio.cpp
ReadAudioInput, SetAudioInputsMuted: every microphone off and on

## UltraCanvas/OS/Linux/UltraCanvasLinuxDeviceProbes.cpp
ReadCameras, SwitchCameras: every USB camera off and on by the kernel's `authorized` switch

## UltraCanvas/OS/Linux/UltraCanvasLinuxDeviceProbes.h
ReadCameras, SwitchCameras: the USB cameras' `authorized` switch

## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandPortals.cpp
CaptureScreenArea from the compositor where it offers wlr-screencopy, with the mouse pointer if asked; the portal elsewhere, without it

## UltraCanvas/OS/MSWindows/UltraCanvasWindowsDesktopShell.cpp
CaptureScreenArea with the mouse pointer (DrawIconEx); ReadAudioInput and SetAudioInputsMuted: every microphone off and on; ReadCameras and SetCamerasOff: the person's privacy setting for cameras

## UltraCanvas/OS/MacOS/UltraCanvasMacOSScreenCapture.mm
CaptureScreenArea with the mouse pointer (showsCursor)

## UltraCanvas/core/UltraCanvasAudioDevices.cpp
CanCaptureSystemOutput

## UltraCanvas/core/UltraCanvasAudioRecorder.cpp
AudioCaptureSource::SystemOutput

## UltraCanvas/core/UltraCanvasDesktopShell.cpp
CaptureScreenArea with the mouse pointer (DrawPointerImage, CanCapturePointer); the microphones' and the cameras' switches

## UltraCanvas/include/UltraCanvasAudioDevices.h
CanCaptureSystemOutput

## UltraCanvas/include/UltraCanvasAudioRecorder.h
AudioCaptureConfig::source: what the computer plays, instead of a microphone

## UltraCanvas/include/UltraCanvasDesktopShell.h
CaptureScreenArea draws the mouse pointer where asked (CanCapturePointer); ReadAudioInput / SetAudioInputsMuted: all microphones off and on; ReadCameras / SetCamerasOff: the cameras off and on

## UltraCanvas/include/UltraCanvasDesktopShellBackend.h
CaptureScreenArea's withPointer, CanCapturePointer, DrawPointerImage; the microphones' and the cameras' switches

## UltraCanvas/libspecific/Audio/AudioBackendMiniaudio.cpp
an input stream of what the computer plays (AudioStreamConfig::systemOutput): WASAPI's loopback, the default output's monitor source on PulseAudio and PipeWire

## UltraCanvas/libspecific/Audio/IAudioBackend.h
AudioStreamConfig::systemOutput, CanCaptureSystemOutput

## VideoFX/CMakeLists.txt
the engine reports 0.20.0 (a recording's sound track, VideoFXFrameRecorder::PushAudio)

## VideoFX/core/VideoFXRecorder.cpp
PushAudio: a sound track on the same clock, gaps silent, as long as the picture

## VideoFX/core/VideoFXUnavailable.cpp
VideoFXFrameRecorder's sound: not available

## VideoFX/include/VideoFX/VideoFX.h
VideoFXFrameRecorder::PushAudio: a recording with sound

## VideoFX/include/VideoFX/VideoFXTypes.h
VideoFXRecorderSettings' audioSampleRate, audioChannels, audioCodec, audioBitRate

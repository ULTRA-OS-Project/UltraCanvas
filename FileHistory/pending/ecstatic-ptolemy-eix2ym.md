## Apps/UltraSnip/ui/UltraSnipRecordingBar.cpp
## Apps/UltraSnip/ui/UltraSnipRecordingBar.h
A button each for the computer's sound and the microphone, struck out while off; the reason at the button when one cannot be switched on

## Apps/UltraSnip/ui/UltraSnipSound.cpp
## Apps/UltraSnip/ui/UltraSnipSound.h
SwitchComputer, SwitchMicrophone: a source on or off while the recording runs; SoundMixer::Restart puts a source opened anew where it is heard

## Apps/UltraSnip/ui/UltraSnipRecorder.cpp
## Apps/UltraSnip/ui/UltraSnipRecorder.h
The sound is switched while the recording runs; the file has a sound track wherever sound can be recorded, silent while both are off

## Apps/UltraSnip/ui/UltraSnipWindow.cpp
## Apps/UltraSnip/ui/UltraSnipWindow.h
SwitchSound: the recording bar's sound buttons, kept as the setting for the next recording

## Tests/UltraSnipSoundTest.cpp
A source switched off and on in the middle, and one switched on for the first time

## Distro/tests/check-distro.py
A udev rule names a group the installer puts the user into, and is installed

## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandWindow.cpp
Hide takes the buffer off a popup's surface: shown again it was a protocol error that ended the program (the second tooltip in one window)

## Tests/DesktopShellTest.cpp
A Wayland popup hidden and shown again

## UltraCanvas/include/UltraCanvasVideo.h
## UltraCanvas/core/UltraCanvasVideo.cpp
MissingVideoDecoder, DescribeMissingVideoDecoders: a track this computer has no decoder for, and the sentence that says so

## UltraCanvas/include/UltraCanvasVideoPlayer.h
## UltraCanvas/core/UltraCanvasVideoPlayer.cpp
GetMissingDecoders; the error of a clip without a decoder for its picture names the format and what adds the decoder

## UltraCanvas/include/UltraCanvasVideoPlayerElement.h
## UltraCanvas/core/UltraCanvasVideoPlayerElement.cpp
GetStageMessage: the surface says why no picture comes instead of Buffering for good; a line over the picture when its sound cannot be decoded; a dead bar when nothing plays

## UltraCanvas/libspecific/Video/IVideoBackend.h
IVideoDecodeSession::GetMissingDecoders

## UltraCanvas/libspecific/Video/VideoBackendGStreamer.cpp
Reads GStreamer's missing-plugin messages: the format and the package that usually brings its decoder

## UltraCanvas/libspecific/Video/VideoBackendMediaFoundation.cpp
Names the picture's format and its Store extension when Windows has no decoder for it

## UltraCanvas/libspecific/Video/VideoBackendAVFoundation.mm
A video AVFoundation cannot play is reported through onError

## Tests/VideoCodecPluginTest.cpp
A video without its decoder: the words, the element's surface and bar, and GStreamer with an AVI nobody decodes

## UltraCanvas/libspecific/Video/GStreamerPackages.h
## UltraCanvas/libspecific/Video/GStreamerPackages.cpp
Which GStreamer package reads a file type or a stream; none where installing one would not help

## UltraCanvas/libspecific/Video/GStreamerStart.h
## UltraCanvas/libspecific/Video/GStreamerStart.cpp
UsesSystemPlugins: false where GStreamer runs on the codecs beside the core library alone

## UltraCanvas/libspecific/Video/VideoBackendGStreamer.cpp
Names the package for a file type that cannot be read (AVI, WMV, .ts), not libav for all

## Tests/VideoCodecPluginTest.cpp
The package for a transport stream and a Windows Media file

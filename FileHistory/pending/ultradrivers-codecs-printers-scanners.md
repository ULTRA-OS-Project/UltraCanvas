## Apps/UltraDrivers/engine/PrinterList.cpp
## Apps/UltraDrivers/engine/PrinterList.h
New: OpenPrinting's list of printers (foomatic-db) joined with the drivers CUPS has, the search in it, and how a page gets to a printer

## Apps/UltraDrivers/engine/Devices.cpp
A connected printer says its languages and its way of printing; names of OpenPrinting's and HP's files are matched without their additions; drivers whose program is gone (hpijs) are left out; CUPS and apt are asked side by side

## Apps/UltraDrivers/ui/UltraDriversWindow.cpp
## Apps/UltraDrivers/main.cpp
Page Find a driver (--find) with a search field; Sound files is now Audio (--audio)

## Apps/UltraDrivers/engine/DriverlessList.cpp
## Apps/UltraDrivers/engine/DriverlessList.h
New: OpenPrinting's list of printers that need no driver, fetched from its website once a month at most and kept in the cache

## Apps/UltraDrivers/engine/Devices.cpp
Where CUPS is installed but not running, a printer says so instead of 'no driver known'

## UltraCanvas/libspecific/Video/GStreamerPackages.cpp
## UltraCanvas/libspecific/Video/GStreamerPackages.h
Shared by the video and the audio player: what a file type needs (NeedsOf, IsHere), which decoder a pipeline missed, and decoders installed while a program runs (FindNewDecoders)

## UltraCanvas/libspecific/Video/GStreamerStart.cpp
## UltraCanvas/libspecific/Video/GStreamerStart.h
Ends a demuxer that asks for more behind the file's end for good: a .mpc held its program up for ten seconds

## UltraCanvas/libspecific/Video/VideoBackendGStreamer.cpp
The lookup of missing decoders moved to GStreamerPackages; the audio kinds come from the audio codecs' list

## UltraCanvas/libspecific/Audio/AudioCodecsExtra.cpp
## UltraCanvas/libspecific/Audio/AudioCodecsExtra.h
## UltraCanvas/core/UltraCanvasMediaCodecRegistry.cpp
## UltraCanvas/include/UltraCanvasMediaCodecRegistry.h
The rarer formats of the system's decoder (AC-3, DTS, AMR, Speex, WavPack, Monkey's Audio, Musepack, True Audio, RealAudio, .au, tracker music) in one list, PlatformFormats; .dts and .mod are told by their content

## UltraCanvas/libspecific/Audio/AudioCodecsAAC.cpp
## UltraCanvas/libspecific/Audio/AudioBackendMiniaudio.cpp
## UltraCanvas/libspecific/Audio/IAudioBackend.h
## UltraCanvas/core/UltraCanvasAudioPlayer.cpp
## UltraCanvas/include/UltraCanvasAudioPlayer.h
A failed load names the decoder GStreamer missed and its package (GetMissingPackage); WavPack 5 files open with GStreamer 1.24

## UltraCanvas/libspecific/Audio/AudioDecoderWindows.cpp
## UltraCanvas/libspecific/Audio/AudioDecoderAndroid.cpp
## UltraCanvas/libspecific/Audio/AudioDecoderApple.cpp
The rarer formats are not asked about here, only tried

## UltraCanvas/core/UltraCanvasAudioPlayerElement.cpp
## UltraCanvas/include/UltraCanvasAudioPlayerElement.h
After a failed load the reason stands in place of the controls, with an Install button that opens UltraDrivers

## UltraCanvas/core/UltraCanvasMediaViewer.cpp
The open dialog offers .dts and .mod where they decode

## Tests/AudioDecodeTest.cpp
## Tests/fixtures/make-audio-fixtures.sh
## Tests/fixtures/make-audio-by-hand.py
Sample files of the rarer formats, and that a missing decoder's package is named

## Apps/UltraDrivers/ui/UltraDriversWindow.cpp
The Audio page no longer lists the types ULTRA OS opens: it opens all of them

## scripts/gstreamer-plugins.sh
WavPack, Speex and .au (wavpack, speex, auparse, mulaw, alaw)

## UltraCanvas/core/UltraCanvasAudioPlayerElement.cpp
## UltraCanvas/include/UltraCanvasAudioPlayerElement.h
A bar too small for the reason a file does not open says it in a few words (GetFailureText), with the whole in the tooltip

## UltraCanvas/core/UltraCanvasAudioPlayer.cpp
## UltraCanvas/include/UltraCanvasAudioPlayer.h
## UltraCanvas/include/UltraCanvasAudio.h
## UltraCanvas/libspecific/Audio/IAudioBackend.h
## UltraCanvas/libspecific/Audio/AudioCodecsExtra.h
## UltraCanvas/libspecific/Audio/AudioCodecsAAC.cpp
## UltraCanvas/libspecific/Audio/AudioBackendMiniaudio.cpp
A failed load also names the format it lacked a decoder for (MissingAudioDecoder, GetMissingFormat)

## Tests/AudioPlayerFailureTextTest.cpp
New: what the audio player says after a failed load, by the size of the bar

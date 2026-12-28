- **M4A opens on Windows, macOS and iOS.** `.m4a`, `.m4b` and `.aac` - what
  iPhones and iTunes write - go through the system's own decoder: Media
  Foundation (`AudioDecoderWindows.cpp`) and AudioToolbox
  (`AudioDecoderApple.cpp`), as GStreamer does it on Linux. Apple Lossless in
  `.m4a` comes with it, and on Windows Windows Media Audio and Matroska audio.
  No library and no licence is added to a package.
- **The list of audio formats is true for the computer it is read on.** Linux
  offered `.m4a`, `.aac` and `.wma` in every open dialog and failed on each
  file when GStreamer's `gst-libav` plugins were not installed. The codec
  registry now asks the system's decoder, once; what it does not decode is not
  offered, and the message names the plugin package. AIFF was listed on Linux
  only and is read everywhere (miniaudio).
  - `AudioCodecs::PlatformDecodes`, `PlatformDecoderName` and `AacLibraryName`
    replace `HasPlatformAudioDecoder`.
  - Several threads asking the registry for the first time wait for the whole
    list; one of them could see half of it.
- **A sound file GStreamer cannot read fails at once**, not after ten seconds
  with the window standing still: a cut-off `.m4a`, a format with no plugin.
- **The Mac packages save Opus.** `libopusenc` was in them all along, but
  vcpkg's comes without a pkg-config file and the build did not find it; it is
  now looked for by its files too.
- **Android and iOS open Ogg Vorbis and Opus** and save Ogg Vorbis: libvorbis
  and opusfile are in both sysroots, and both builds fail without them.
- `Tests/AudioDecodeTest.cpp` holds the list to a sample file of every format,
  on Linux, Windows and macOS (`ULTRACANVAS_BUILD_AUDIO_FORMAT_TESTS`,
  `UC_AUDIO_EXPECT`); the iOS check opens them in the simulator.

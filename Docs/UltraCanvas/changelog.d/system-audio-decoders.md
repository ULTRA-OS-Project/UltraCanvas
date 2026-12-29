- **M4A opens on Windows, macOS, iOS and Android.** `.m4a`, `.m4b` and `.aac` - what
  iPhones and iTunes write - go through the system's own decoder: Media
  Foundation (`AudioDecoderWindows.cpp`), AudioToolbox
  (`AudioDecoderApple.cpp`) and Android's MediaCodec
  (`AudioDecoderAndroid.cpp`), as GStreamer does it on Linux. Apple Lossless in
  `.m4a` comes with it on Windows, macOS and iOS, Windows Media Audio on Windows,
  Matroska audio on Windows and Android. No library and no licence is added to
  these packages.
- **The Linux package plays M4A and video as unpacked, on every distribution.**
  It brings the GStreamer it was built with (Ubuntu 22.04's, 1.20), and
  GStreamer's codecs are plugins that load only into their own version or a newer
  one. On a newer distribution none of the installed ones fitted, whatever was
  installed; on Fedora, Arch and openSUSE it did not look where they are.
  `package-linux.sh` now puts the matching plugins, gst-libav for AAC and H.264
  among them, into `lib/gstreamer-1.0`, and the launchers read
  `scripts/gstreamer-env.sh` to use them; `package-store-app.sh` carries them
  into the UltraStore packages. The system's own plugins are used as well where
  the version is the same.
- **The list of audio formats is true for the computer it is read on.** Linux
  offered `.m4a`, `.aac` and `.wma` in every open dialog and failed on each
  file when GStreamer's `gst-libav` plugins were not installed. The codec
  registry now asks the system's decoder, once, and only when somebody wants to
  know whether a sound can be read: asking starts GStreamer, seconds the first
  time on a computer, which a program that saves a picture or lists a folder
  does not pay. What it does not decode is not offered, and the message names the
  plugin package. AIFF was listed on Linux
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
- **Android and iOS open and save Ogg Vorbis and Opus**: libvorbis, opusfile and
  libopusenc are in both sysroots, and both builds fail without them.
- `Tests/AudioDecodeTest.cpp` holds the list to a sample file of every format,
  on Linux, Windows and macOS (`ULTRACANVAS_BUILD_AUDIO_FORMAT_TESTS`,
  `UC_AUDIO_EXPECT`), and the Linux package to its own plugins; the iOS check
  opens and saves them in the simulator, and MobilePC's emulator test opens an
  `.m4a` in UltraViewer (`UltraCanvasMediaViewer::GetSoundDuration`).

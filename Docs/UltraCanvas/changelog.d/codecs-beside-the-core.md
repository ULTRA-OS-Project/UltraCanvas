- **UltraFiler's Thumbnails and Detail view settings open at once on Linux.** The
  page lists every file type, and the list asked the system which sound files it
  decodes: that starts GStreamer, over a second the first time on a computer. The
  switches need the names only. `UltraCanvasFilerWidget::GetPreviewableFormats` now
  takes them from the codec registry (`GetKnownMediaCodecs`, new) and the rest from
  `UltraCanvasSupportedFormats::GetAllButAudio` (new); `.wma` and `.mka` have their
  switch whether or not this computer plays them, as `.m4a` always had.
- **An application built with the Linux SDK opens M4A and plays video.** The SDK
  brought GStreamer without its codecs, which are plug-ins that fit one version, so
  neither worked on a computer with a newer GStreamer or none. They are now in
  the SDK's `lib/gstreamer-1.0/`, with the libraries only they need
  (`scripts/sdk-bundle-deps.sh`), and CI opens a sound file of every format with
  them in a clean Ubuntu 22.04 (`scripts/sdk-linux-clean-consumer.sh`).
- **The core finds GStreamer's codecs beside itself** (`GStreamerStart.cpp`): a
  `gstreamer-1.0` folder next to `libUltraCanvas.so`, in a package, a store
  application or one built with the SDK, with no launcher and no variable set.
  - It replaces `scripts/gstreamer-env.sh`, whose variables stayed set for every
    program an application opened: a video player started from UltraFiler would
    have looked for its codecs in the package's folder.
  - `scripts/gstreamer-plugins.sh` holds the list of plug-ins for the packages and
    the SDK.
- **An application built with the Linux SDK no longer ends on Ubuntu 22.04 when it asks
  which pictures it can read** ("undefined symbol: heif_init"). The core is built with
  a newer libheif than that system has under the same name, and the SDK left out every
  library whose name was there. `scripts/sdk-linux-clean-consumer.sh` now looks up
  every function as well (`ldd -r`) and adds the library that has it.
- **A damaged sound file or video no longer holds a Linux application up.** On a busy
  computer GStreamer's `decodebin` loses the error now and then: opening the file then
  waited ten seconds, a video's thumbnail eight, and now and then the call never came
  back. The file is now read only once the pipeline stands (`StartReading`), and the
  wait ends when none of its threads works any more (`StillReading`), in the video
  player too, which reports the file as unreadable.
- **The Linux packages carry `gst-plugin-scanner`**, with which GStreamer looks at a
  new plug-in in a process of its own: without it one that crashes takes the
  application with it. Ubuntu 22.04's pkg-config file names a folder it is not in, so
  it was left out with a warning; now a build that does not find it stops.

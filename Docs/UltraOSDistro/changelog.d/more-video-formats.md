- **WMV, `.ts`, `.mpg` and AV1 videos play.** `ultraos-desktop` brings GStreamer's
  `plugins-ugly`, which reads Windows Media files, and `plugins-bad`, which reads
  MPEG transport and program streams and decodes AV1. Without them the player
  could open none of these.

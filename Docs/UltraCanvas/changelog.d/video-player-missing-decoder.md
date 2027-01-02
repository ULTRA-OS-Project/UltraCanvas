- **The video player says which decoder is missing.** On a computer without the
  decoder for a video it showed "Buffering..." for good. It now names the
  format, and on Linux and Windows what usually adds the decoder ("Installing
  gstreamer1.0-libav usually adds it."). On Linux it is the package for that
  format or file type - `.wmv`, `.ts` and AVI each need another one - and none
  where installing one would not help. A sound that cannot be decoded is said
  above the picture, and a video that fails for another reason says "This video
  cannot be played." with the system's reason. Where nothing plays, the bar is
  greyed.
  - `UltraCanvasVideoPlayer::GetMissingDecoders`, `DescribeMissingVideoDecoders`
    and `UltraCanvasVideoPlayerElement::GetStageMessage`. A codec's own
    `IVideoDecodeSession` may override `GetMissingDecoders`.
  - macOS and iOS: a video AVFoundation cannot play is now reported through
    `onError`; it used to be reported nowhere.

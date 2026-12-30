- **The Linux SDK carries an FFmpeg without its GPL parts.** It had Ubuntu's build,
  which is under the GPL with x264, x265 and Xvid, and so was every application that
  shipped the SDK's libraries. `scripts/ffmpeg-lgpl.sh` builds FFmpeg 4.4.9 under the
  LGPL, with the same file names, and `scripts/sdk-bundle-deps.sh` puts it into the SDK
  (`UC_SDK_FFMPEG`) with its licence and source in `licenses/FFmpeg/`. M4A, video and a
  call's VP8 picture work as before; the packages keep Ubuntu's, with which UltraVideo
  writes H.264.
  - `scripts/sdk-linux-clean-consumer.sh` stops when a GPL build of FFmpeg, or an
    encoder only that brings, is in the SDK.
  - The SDK guide names what else in the core is under the GPL or the AGPL: MuPDF,
    Poppler and Ubuntu's libvips.

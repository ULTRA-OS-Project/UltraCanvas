- **`UltraCanvasClipboardHistory::MarkCopiedBack(id)`.** An entry put back
  on the clipboard from the history's own list is counted as used but keeps
  its place; the copy the recorder then sees of it is
  `ClipboardRecordResult::CopiedBack`, not `MovedToTop`. Image thumbnails
  are 128 px on their shorter side (`<hash>-2.png`); a thumbnail made
  before is rebuilt from the stored image when its entry is listed.
- **Images load again with libvips 8.19.** libvips 8.19 has its own QOI
  coder under the type names UltraCanvas registered for its QOI plugin; the
  second registration failed, and the next look-up of the type waited for
  ever (UltraStoreAdminCore's tests hung on Windows, where MSYS2 moved to
  8.19). The plugin now registers its loader and saver only where libvips
  has none, and libvips' own serves `qoiload` / `qoisave` otherwise.
- **A 16-bit image is drawn with all its colours.** Turning a 16-bit image
  into the 8-bit picture on screen cast each channel, which clamps every
  value over 255; it now keeps each channel's top byte.

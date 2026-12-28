- **Album widget: a scroll that never waits for a picture**
  (`AlbumConfig::decodeInBackground`, off by default). Tiles are decoded on
  worker threads to the screen's own pixels, the ones a scroll reaches next
  beforehand, and copied instead of resampled. A thumbnail made for a tile far
  out of view no longer repaints the album.
- **New `UltraCanvasPictureDecodeQueue`**: that background decoding for any
  view that scrolls through pictures.
- **The photo library shares, deletes and marks favourites**
  (`UltraCanvasPhotoLibrary::Perform`, `CanPerform`), on Android.
- **Media viewer, phone layout: "Fit to screen"** in the menu, only while the
  picture is enlarged or reduced (`IsZoomedToFit()`).
- **Android: a frame reaches the screen with less work**, the copy no longer
  checking each pixel for the log.

- **A phone photo turned by its EXIF tag is reported at its upright size.**
  `UCImageRaster::GetVImage` (ImageCairo 2.14.0) applies an orientation of 2
  to 8 and drops the tag, as libvips' thumbnail already did for every pixmap.
  Before, `GetWidth()` / `GetHeight()` were the size stored in the file while
  every pixmap was drawn upright. A portrait taken on a phone read as
  landscape. The profile picture cropper mapped its frame onto the wrong
  shape and drew only part of the picture, squashed, and the crop stretched
  the upright picture into the stored shape. `Save` and the media viewer's colour
  adjustments read the picture sideways, as stored. `ProfilePictureTest` tags
  a two-colour JPEG with orientation 6 and checks its size, its pixels, a
  crop and the cropper.

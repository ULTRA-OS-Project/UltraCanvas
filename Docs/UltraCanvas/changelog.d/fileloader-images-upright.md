- **The file loader reads every picture upright.** A photo that a camera or
  phone stored on its side, with an EXIF orientation of 2 to 8, is turned
  upright by default and the tag is dropped. This now applies everywhere a
  picture is read for showing or processing:
  - `UCImage`: its size, its pixmaps and its pixels;
  - `UCRasterDocument::LoadFromFile` (UltraPaint);
  - OCR's `RecognizeFile`, the QR code reader and the vectorizer.

  Before, each reader decided for itself: `UCImage` and UltraPaint turned the
  picture, while OCR, the QR reader and the vectorizer read it sideways.
  - `UltraCanvasFileLoader` (1.25.0) holds the setting:
    `SetReadImagesUpright` / `GetReadImagesUpright`, on by default.
  - `OrientDecodedImage(image, sequential)` is the one turn every reader
    applies to what it decoded. A picture opened for sequential access, like
    OCR's, is decoded into memory first, since a turn alone fails with "out of
    order read".
  - With the setting off, pictures read afterwards keep the size and pixels
    stored in the file. Pixmaps are then made with libvips' `no_rotate`, the
    in-memory pixmap cache keys on the setting, and only upright pixmaps are
    kept on disk.
  - `PixelFX::PFXImage::FromFile` and `ExtractImageInfo` still read the file
    as stored, for its metadata.

  `ImageUprightTest` checks both settings. Two of its checks fail without the
  cache key and `no_rotate`.

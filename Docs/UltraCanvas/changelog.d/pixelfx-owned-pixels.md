- **A page of a password-protected PDF was read from freed memory** in builds with
  a libvips older than 8.13 (Ubuntu 22.04, where CI builds the Linux packages): the
  page could come out with wrong pixels, or end the program. It has pixels of its
  own now.
  - `UCRasterLayer::ToPixelFX` copies the layer, as it always said it did. The
    picture changed when the layer was painted on, and was invalid once the layer
    was gone.
  - New: `PixelFX::PFXImage::FromMemoryCopy`, for a picture that outlives the
    pixels it is made from. `FromMemory` only refers to them, and `copy_memory()`
    on its result is no copy.

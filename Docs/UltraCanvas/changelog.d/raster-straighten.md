- **`UCRasterDocument::FindSkew` and `Straighten`**: how far a scanned page lies
  askew, and every layer turned back by it in one undo step.
  `PixelFX::Page::Straighten` can leave the corners transparent.
- **UCD 2.3: a layered `*.ucd` keeps the image's resolution and ICC profile**,
  after the last layer of the `LAYR` section, where programs that read 2.1 and
  2.2 stop: they open the file as before.

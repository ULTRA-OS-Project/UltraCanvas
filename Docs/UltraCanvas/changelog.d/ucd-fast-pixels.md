- **A layered `.ucd` is written much faster.** `UCD::Writer` packs pixels
  (`BMAP`) as fast as deflate can: a 24-megapixel photo is saved in about two
  seconds instead of fourteen, to a file about a fifth larger. Every reader opens
  it as before.
  - The file is flushed to the disk before it takes its name, so a power cut
    just after saving leaves the old file or the new one, never an empty one.
- **`UCRasterDocument::TakeUCDCopy`** takes the image as it is now for another
  thread to write as a `.ucd`, while the document goes on changing.

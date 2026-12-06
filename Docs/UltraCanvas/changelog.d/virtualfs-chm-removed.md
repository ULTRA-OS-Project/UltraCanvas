- **`ReadFromCHM` is gone from the VirtualFS bridge.** Nothing ever
  defined `VIRTUALFS_HAS_LIBMSPACK`, so it was dead code on every build.
  `LZXDecompress` now says so plainly: it returns false and points to
  `ReadFromCAB`, which reads a cabinet's LZX through libarchive.

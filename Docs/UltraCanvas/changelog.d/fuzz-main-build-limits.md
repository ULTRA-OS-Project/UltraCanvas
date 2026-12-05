- **The CorelDRAW, OpenDocument Drawing, Xara, EPS and icon readers are
  fuzzed under the sanitizers in CI.** They had smoke runs only, because they
  live in the plug-ins and the core library and the standalone fuzz project
  does not build those. With `-DULTRACANVAS_BUILD_FUZZERS=ON` the main build
  now compiles each reader's own sources a second time under AddressSanitizer
  and UndefinedBehaviorSanitizer and links them in front of the libraries
  (`ultracanvas_fuzz_instrumented` in `Tests/Fuzz/CMakeLists.txt`), and
  `Tests/Fuzz/MainBuildFuzz.cmake` configures a build with nothing but what
  they need. The `Fuzz` workflow's new `fuzz-main-build` job runs the five -
  three minutes each when a reader changes, twenty-five on Sundays.
- **`UltraCanvasFileLoader::SetMaxDecompressedBytes`.** `LoadFile` unpacks a
  `.gz` / `.zst` / `.lz4` file it is handed, and a few kilobytes can hold
  gigabytes. A program that opens files it did not make sets, at start-up,
  the most it will hold; a file that unpacks beyond it is not loaded
  (`success` false, with the reason) - before, a file over VirtualFS's limit
  was handed over still compressed. Unset, VirtualFS's own limit (2 GiB)
  applies. `VirtualFS_DecompressBuffer` takes the same as a per-call
  `maxBytes`.
- **Xara: a compressed section stops at the in-memory limit.** The reader
  doubled its buffer for as long as the deflate stream went on; it now stops
  at `VirtualFS_GetMaxInMemoryBytes()` (2 GiB where VirtualFS is not built)
  with a warning.
- **VirtualFS: `-DVIRTUALFS_USE_LIBMSPACK=ON`.** Nothing defined
  `VIRTUALFS_HAS_LIBMSPACK`, so `UltraCanvasVirtualFSBridge::ReadFromCHM`
  answered "not built in" on every build. The option (off by default) finds
  libmspack and links it.

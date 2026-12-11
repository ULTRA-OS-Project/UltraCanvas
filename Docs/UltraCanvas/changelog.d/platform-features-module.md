- **An application that adds the library directory on its own gets the
  platform backends.** The `ULTRACANVAS_HAS_NATIVE_*` switches (folder watch,
  file and instance locks, trash, volume monitor, session lock, launch at
  login, file times) and `ULTRACANVAS_HAS_PORTABLE_DEVICES` /
  `ULTRACANVAS_HAS_NETWORK_PLACES` were decided in the top-level
  `CMakeLists.txt` only, so a program that did
  `add_subdirectory(UltraCanvas/UltraCanvas)` compiled every fallback: no
  trash, no folder watching, no single-instance lock. The decisions now live in
  `cmake/UltraCanvasPlatformFeatures.cmake`, which the top-level file includes
  above every subdirectory (as before, so the library and `Tests/` agree) and
  `UltraCanvas/CMakeLists.txt` includes too; under the top-level build the
  second include is a no-op.

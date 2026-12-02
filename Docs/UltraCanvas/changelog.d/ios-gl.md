- **iOS: GL surfaces through ANGLE on Metal.** Phase 5 of the iOS port
  (`Docs/UltraCanvas/iOSPortInvestigation.md` §5, option 3).
  - `-DULTRACANVAS_ENABLE_GL=ON` gives iOS GL surfaces: OpenGL ES 3 and EGL
    through ANGLE, translated to Metal - iOS's own OpenGL ES is deprecated.
    ANGLE is built static into the sysroot (`scripts/ios-bootstrap-sysroot.sh
    --with-gl`) from `UltraCanvas/OS/iOS/packaging/ports/angle`. That is an
    overlay of vcpkg's port, which had no iOS build, with an iOS platform
    file for the Metal back end.
  - The context manager is Android's EGL one, and the GL code takes Android's
    OpenGL ES branches on iOS too: the framebuffer, the read-back's channel
    order, the GL charts and model view, and the demo's GL pages.
  - `ios-build.yml` builds both sysroots with ANGLE and both apps with GL.
    `UltraCanvasIosCheck` (formerly the media check) makes a GL context in the
    simulator, clears a framebuffer to a colour and reads it back.
  - ANGLE is listed in `Docs/Dependencies.md`, `master_dependencies.yaml` and
    `THIRD_PARTY_LICENSES.md`.

- **The UltraCanvas runtime for browsers comes threaded, with libvips.**
  `ULTRACANVAS_WASM_DYNAMIC=ON` no longer requires
  `ULTRACANVAS_WASM_THREADS=OFF`: against a sysroot built
  `WASM_THREADS=1 WASM_PIC=1` the runtime is linked `-pthread` with libvips,
  and its apps with it (`ultracanvas_wasm_app`). It runs in a
  cross-origin-isolated page alone, so the single-threaded runtime stays
  for hosts that send no isolation headers (and for the UltraStore web
  store).
  - The runtime is linked `-sCROSS_ORIGIN=1`, so its workers start from the
    extension's address too, and stubs the gio functions libvips brings in
    that glib's browser build lacks (`g_app_info_*_impl`,
    `g_unix_fd_message_*`, `g_unix_input_stream_new`).
  - The loader reads `data-runtime-threads`, which the build writes into
    the pages: an app for the threaded runtime takes an extension's runtime
    only when it is the threaded one too, and on a page that is not
    cross-origin isolated it names the two headers the site must send. The
    extension says which runtime it carries
    (`data-ultracanvas-runtime-threads`).
  - The WebAssembly workflow builds it as the `dynamic-threads` variant
    (`ultracanvas-runtime-dynamic-threads`, with `serve.py`). Its runtime
    test serves the pages with the isolation headers, checks that a page
    without them says what it needs, and saves a PNG from UltraPaint.

- **A field given no height is as tall as its text.** A text input, an
  auto-complete, a dropdown, a spinner and a text area built from their
  identifier alone told the layout nothing and were laid out 0 px tall: a form
  written as in `UltraCanvasLayoutExamples.md` showed its captions and no
  fields. The single-line ones are now one row of their own text, 28 px at
  12 pt like the rows of an opened list, and follow a change of the font; a text
  area is three lines. A given height, a stretch and a grow decide as before.
  The width still comes from the layout.
  - `ThemeRowHeight(points)` and `ThemeLineHeight(points)` are for code that
    sizes a row by its text; `UltraCanvasTheme::RowHeight()` is the body text's.
  - The wiki's first program did not stretch its column, so its text field was
    0 px wide.
- **The framework's own build is a shared core with `BUILD_DEMO_APP=OFF` too.**
  It was static there, and a static core that links the vendored libcurl or
  libdatachannel installs no CMake package, so `find_package(UltraCanvas)` found
  nothing. An application that `add_subdirectory()`s the framework still gets a
  static core, `ULTRACANVAS_BUILD_SHARED` still decides, and a build folder
  configured earlier keeps the value in its cache. An install without the
  package now says so, with the reason, when it runs.
- **Linux: an installed `libUltraCanvas.so` finds the libcurl installed beside
  it.** `cmake --install` left the library without a run path: a debug build's
  `libcurl-d.so.4` was "not found", and a release build took the system's
  libcurl, without WebSockets, in place of the one it was built with.

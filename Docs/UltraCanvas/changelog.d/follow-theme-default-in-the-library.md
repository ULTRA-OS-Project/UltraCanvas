- **Windows: controls built by a program ignored the dark look.** Whether a
  new element follows the theme (`UltraCanvasUIElement::SetFollowThemeByDefault`,
  set by the application's theme policy) was kept in a static inside an
  inline function of `UltraCanvasUIElement.h`. On Linux and macOS the
  library and the program share that one variable; on Windows each module
  gets a copy of its own, so the application set the library's and the
  program's stayed `false`. Every element whose constructor is compiled into
  the program - one defined in a header, such as
  `UltraCanvasSegmentedControl` - was then built not following the theme and
  kept its light default colours: the unit and orientation switches of
  ArtCreator's page window were white on a dark window, while the dropdown
  and the buttons beside them (constructed inside the library) were dark.
  The variable now lives in the library (`UltraCanvasUIElement.cpp`), one
  for the process on every platform.
  - Not reproducible on Linux, where the two were always one; found by
    reading the code against a Windows screenshot, and to be confirmed on a
    Windows build.

- **Another edition of an application can be built from the same sources.**
  `UltraCanvasAppExtension.h` keeps the features an application's own
  interface is implemented by: a source file the application does not know
  registers itself, and is called where the application says so.
  - New CMake variable `ULTRACANVAS_EXTRA_DIRS`: folders outside this
    repository, added after everything of its own, with every target and
    variable in reach. Empty by default.
  - UltraPaint, ArtCreator, UltraOffice, UltraFiler and ChatCube have such an
    interface. None registers a feature, so they behave as before.

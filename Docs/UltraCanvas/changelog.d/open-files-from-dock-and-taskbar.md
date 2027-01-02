- **macOS: applications open files from Finder and the Dock.** A file
  double-clicked in Finder, opened with *Open With* or dropped on the
  application's icon in the Dock was ignored: nothing took AppKit's event. It now
  arrives in `UltraCanvasApplicationBase::SetOpenFilesHandler`, and in an
  application on `UltraCanvasSingleInstance` in the handler of `Listen` /
  `ListenOpen`, like a later start's files. AppKit no longer takes unknown
  command-line arguments for files to open (`NSTreatUnknownArgumentsAsOpen`).
  - `package-macos.sh`: UltraFiler, UltraCharMap and QRreader name the kinds of
    file they take; they named none, so macOS offered them no file.
  - Tests: `OpenFilesTest`, and `MacOpenFilesTest` on macOS
    (`ULTRACANVAS_BUILD_OPEN_FILES_TESTS`).
- **`DesktopEntryTakesFiles`** says how many files an application takes a start
  (none, one, many), from its `Exec=`.
  `UltraCanvasDesktopShell::LaunchApplication` starts one that takes a single file
  (`%f`, `%u`) once for each file instead of giving it all of them, and
  `DesktopEntryCommand` fills in a `%f` inside an argument (`--open=%f`).

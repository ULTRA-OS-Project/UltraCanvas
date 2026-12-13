- **"Report a problem" answered "UltraFeedback could not be started" in the
  store packages and in an IDE's debug run.** The applications start
  UltraFeedback by name, beside their own executable first - and a package of
  one application had nothing beside it, while a CMake build puts
  UltraFeedback in `build/bin/` and UltraPaint, ArtCreator, UltraOffice and
  UltraClipboard in `build/`.
  - `UltraCanvasDesktopShell::FindProgram` looks, after this executable's
    folder, in the CMake build tree's other output folders (`build/`,
    `build/bin/`, their `Debug/` ... under a multi-config generator), when it
    runs from one - recognised by its `CMakeCache.txt`, so an installed
    program never searches its parent. On Windows `LaunchProgram` from a build
    tree puts this executable's folder on the started program's `PATH`, where
    the tree keeps the DLLs.
  - Texter, UltraPaint, ArtCreator, UltraOffice and UltraClipboard depend on
    the UltraFeedback target: building one of them alone builds it too.
  - `scripts/companion_programs.txt` lists the programs a package of one
    application carries beside it - UltraFeedback. `scripts/package-store-app.sh`
    (UltraStore, Linux and Windows; `--companions` to change or `none`),
    `scripts/make_msix_layout.py --app` (the Microsoft Store) and
    `package-macos.sh --store-app` (UltraStore on macOS: in the bundle's
    `Contents/MacOS/`, sharing its `Frameworks/`) copy it with the libraries
    it loads, check them and run its `--version` from the package; a suite
    without it fails the package instead of shipping a menu entry with
    nothing to start.
- **UltraFeedback's toasts in UltraTexter's MSIX belong to UltraFeedback.**
  Started by *Report a problem* as a plain process, it ran under UltraTexter's
  AppUserModelID: its toasts were headed *UltraTexter*, and a click on one
  after it quit reached no activator, since the package declared none for it.
  - `scripts/make_msix_layout.py --app` makes each companion that is an
    application of the suite an application of the package too, hidden from
    the Start menu (`AppListEntry="none"`), with its toast activator
    (`windows.comServer`, `windows.toastNotificationActivation`).
  - `UltraCanvasDesktopShell::LaunchProgram`, from an MSIX package, starts a
    program the manifest makes an application of as that application
    (`IApplicationActivationManager::ActivateApplication`, the arguments
    passed on), under its own AppUserModelID; anything else, or a refusal,
    starts a plain process as before. `WindowsPackage::ApplicationIdOfProgram`
    finds the program's `<Application>` in the installed manifest.

- **One application gets a Windows installer of its own - UltraMail for a
  download page.** `scripts/package-store-app.sh <App> --installer` builds
  `<App>-Setup-Windows-<version>-<arch>.exe` beside the store archive, from
  the very folder that archive holds: the program with exactly the DLLs,
  plug-ins and report window (UltraFeedback) it loads, run from there before
  it is packaged. The installer (`Windows/Installer/UltraCanvasAppSetup.nsi`,
  through `scripts/build-windows-installer.sh --app <App>`) installs for the
  current account into `%LOCALAPPDATA%\Programs\<Name>` without
  administrator rights. It adds one Start-menu entry, an *Apps & features*
  entry of its own under the application's own version, a Run-box entry and
  "Start <Name>" on the finish page, all named and iconed after the app's
  desktop entry. Until now the only installer was the whole suite's, with
  UltraDesktop and every application in it.
  - Installed over an earlier version in the same folder, it runs that
    version's uninstaller first, so a file the new version no longer has
    does not stay behind.
  - A program of the installation that is still running is not ended:
    setup and the uninstaller ask for it to be closed (Retry / Cancel).
  - Its uninstaller removes exactly its own files, and only the
    notification registrations whose activator is a program in its own
    folder. The suite, or the same application installed elsewhere, keeps
    its own.
  - CI builds UltraMail's installer wherever a Windows row packages. It
    installs it, installs it again as an update, uninstalls it, and uploads
    it as the `UltraMail-Setup-Windows-<arch>` artifact.

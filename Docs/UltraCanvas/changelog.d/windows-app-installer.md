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
- **A release build of `main` publishes UltraMail's installer.** It is
  attached to the GitHub release `v<version>` beside the SDKs and
  UltraCanvasStart, and the release notes name it. The `publish-sdk-website`
  job puts it on the UltraOS server with the SDKs, under UltraMail's own
  version (`scripts/upload-sdk-website.sh --app <App>`):
  `apps/UltraMail/<version>/` with a `SHA256SUMS`, and the newest version
  under a name that never changes, the link for a download page -
  `https://start.ultraos.eu/pub/apps/UltraMail/UltraMail-Setup-Windows-x86_64.exe`.
  As with the SDKs' `LATEST`, the fixed names move only to a version that is
  not older than the one there, so a release that did not change UltraMail
  moves nothing back.
- **UltraMail's installer is signed with Azure Artifact Signing (formerly
  Trusted Signing) before it is published**, so SmartScreen does not warn
  about the download. The new `sign-ultramail` job of `build.yml` runs on
  release builds of `main`, on an x64 runner (the signing action does not
  run on Windows ARM), and signs the x86_64 and arm64 installers. It signs
  in to Azure over OpenID Connect, with no client secret, then checks that
  each signature verifies and carries a timestamp. The release and the
  website take what it hands on. It is configured with `AZURE_SIGNING_ENDPOINT`,
  `AZURE_SIGNING_ACCOUNT`, `AZURE_SIGNING_PROFILE`, `AZURE_CLIENT_ID`,
  `AZURE_TENANT_ID` and `AZURE_SUBSCRIPTION_ID` (`Docs/GettingStarted.md`).
  Until then the installer goes out unsigned, as before. A failed signing
  publishes no installer rather than an unsigned one, and holds up nothing
  else.
- **The suite's uninstaller removes the applications' notification
  activators.** It deleted `Software\Classes\CLSID\<clsid>` as the 32-bit
  program it is, so in the copy Windows keeps for 32-bit programs
  (`Wow6432Node`), where the 64-bit applications never write. Each class
  stayed behind, pointing at a program that was gone. Both installers'
  uninstallers now use the 64-bit registry view, and CI checks after
  uninstalling that the class is gone.

- **"Report a problem" works from the Linux download.** The `UltraCanvas-Linux`
  package had no UltraFeedback: `package-linux.sh` copies the programs its
  `APPS` list names, the list never got that name, and Texter, ArtCreator,
  UltraPaint and UltraClipboard - which start the report window by name from
  the folder of their own executable - answered *UltraFeedback could not be
  started*. Every CI run built it; nothing said it was left behind. The Windows
  and macOS packages carried it already.
  - `UltraFeedback` is in the package, with its launcher in the package root
    like every app.
  - The packager now reads the sources for the programs an app starts by name
    (`UltraCanvasDesktopShell::LaunchProgram` / `FindProgram`) and stops with
    an error when one of them was built and is not in the package, unless
    `STARTED_BUT_NOT_PACKAGED` names it with the reason (UltraDesktop and
    UltraSnip today).
  - CI unpacks the finished archive away from the build tree and starts
    `UltraFeedback --version` from it, beside the four apps that offer the
    entry.

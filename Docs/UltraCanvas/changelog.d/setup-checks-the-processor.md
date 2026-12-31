- **The Windows installers refuse a computer whose processor cannot run the
  programs.** The arm64 setup installed on Intel and AMD computers without a
  word, and Windows then refused every program with *This app can't run on your
  PC*. It now says so before anything is installed and names the download that
  fits; on Windows 11 with an ARM processor, the x86_64 setup points to the
  arm64 one and can still be installed. The suite's installer and those of one
  application on its own both check (`UltraCanvasCheckMachine.nsh`); a refusal
  is exit code 216.
- The suite's installer has a *Desktop Layout* page for UltraDesktop, and takes
  `/LAYOUT=bars`, `dock` or `panel` when it runs silently (`/S`).
- **The full Windows installer is on the release page**, beside the SDK and
  UltraCanvasStart: `UltraCanvas-Setup-Windows-<version>-x86_64.exe`, and
  `-arm64.exe`. Until now it was kept for seven days with its build, for people
  signed in to GitHub.
- The licence's copyright line, which setup shows, says 2027.
- The release page and UltraCanvasStart's read-me say which processor an
  archive is for.

- **The Linux package has the applications the Windows one has.** EmailCleaner,
  UltraCleaner, UltraDesktop, UltraOffice, UltraSnip, UltraSocial, UltraStore
  and UltraVideo were built by every run and left out: `package-linux.sh`
  packages a list of names, and the list did not have them.
- **The packages have one name on every platform.** `UCDemo-Windows-<version>-<arch>`
  and `UCDemo-MacOS-<version>-<arch>` are `UltraCanvas-Windows-<version>-<arch>`
  and `UltraCanvas-MacOS-<version>-<arch>` now, beside
  `UltraCanvas-Linux-<version>-<arch>`: the CI artifacts, the Windows ZIP and
  the folder in it, the macOS disk image.
- **The Linux artifact is the `.tar.gz` itself.** GitHub wrapped it in a `.zip`;
  it is uploaded as it is (`actions/upload-artifact@v7`, `archive: false`).
- **CI no longer builds UltraMail on its own.** The store packages
  (`UltraMail-store-*`, UltraMail on the runtime), the Windows installer
  (`UltraMail-Setup-*`, with its signing job, its place in the GitHub release
  and its upload to `start.ultraos.eu/pub/apps/UltraMail/`) and the macOS disk
  image (`UltraMail-MacOS-*`) are gone. UltraMail is in the suite's package on
  every platform, and `scripts/package-store-app.sh UltraMail` still cuts it out
  of that. The runtime for the store (`UltraCanvas-runtime-store-*`) is built as
  before.

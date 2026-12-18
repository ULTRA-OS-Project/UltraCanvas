- **UltraMail has a macOS disk image of its own.** Until now a Mac got
  UltraMail only inside the suite's image (twenty apps in one folder) or as
  the zipped bundle for UltraStore; Windows had a single-application
  installer, macOS had no download of the one app. `package-macos.sh --dmg`
  now also puts each app it cuts out with `--store-app` into an image of its
  own, `dist-store-macos/<App>-MacOS-<version>-<arch>.dmg` (the app's own
  version, from its changelog; `-unsigned` with `--no-sign`), signed and
  notarized like the suite's on a release build. The Build uploads
  UltraMail's from every macOS row as the `UltraMail-MacOS-<arch>` artifact:
  arm64 always, x86_64 with `ci:intel` or a dispatch with `intel` set.

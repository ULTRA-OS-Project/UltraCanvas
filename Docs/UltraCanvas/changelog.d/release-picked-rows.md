- **The macOS Intel archives can be added to a release that was made
  without them.** A Build dispatch with *Release build* and *macos-intel*
  ticked stopped at once ("the one-row inputs ... build some rows; a release
  carries every platform - set one or the other"). The only way to get them
  was a release dispatch with `intel` set, which builds all six platforms
  again. The pair is now a release of the picked rows alone. The run is
  named "Build - macos-intel (release)", and it signs and notarizes the
  macOS row. Its SDK and UltraCanvasStart archives go into the version's
  GitHub release beside the ones already there, and nothing else in the
  release is replaced. Set `sha` to the version's commit (the fold's
  "Changelog: x.y.z") once `main` has moved past it. The other one-row
  inputs work the same way with *Release build*.
  - If the picked rows finish before the full release build has made the
    release, they make it. Their notes are marked, and the full build
    writes its own notes over them. It still leaves notes written by hand
    alone.
  - On the UltraOS website (`scripts/upload-sdk-website.sh`), `SHA256SUMS`
    now keeps the lines of the version's archives that an earlier run
    uploaded. Before, every run wrote the file with only its own archives,
    so adding one platform would have made UltraCanvasStart refuse the
    other platforms' SDK downloads. The file is read again just before it
    is written. `--keep-latest`, which the picked-row release uses, adds
    archives without moving `LATEST`, so `LATEST` never names a version
    whose folder holds one platform's SDK.
  - A picked-row release without a Windows row skips signing UltraMail's
    installer and its website upload; there is no installer to send.

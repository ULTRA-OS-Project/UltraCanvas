- **The iOS build makes ChatCube too.** `scripts/ios-bootstrap-sysroot.sh`
  takes `--with-chatcube`: the iOS manifest's new `chatcube` feature (SQLite,
  libsodium, Opus, with UltraNet's libraries), which `ios-check-sysroot.sh`
  checks too. On iOS, `-DBUILD_CHATCUBE=ON` now switches on UltraDatabase,
  UltraRTC and UltraIM and turns off what has no iOS build (the TDLib download
  and Matrix's Rust end-to-end encryption). The iOS workflow builds its
  sysroots with the feature, packages `ChatCube.app` (iPhone and iPad)
  beside the demo and UltraFiler (simulator, unsigned device, signed `.ipa`,
  TestFlight), and runs it on an iPad simulator and an iPhone simulator.

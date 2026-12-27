- **Android apps built from `main` are signed with one fixed key**, so a new
  version installs over the old one instead of asking to uninstall it first.
  The key is kept in two repository secrets and never reaches a pull request;
  `scripts/android-make-signing-key.sh` makes it. Until the secrets are set
  every build is signed with a key of its own, as before.
- **Each GitHub release carries UltraAlbum, ChatCube and MobilePC for
  Android** (`<App>-Android-arm64.apk`), once the signing key is set.
- **An app can be registered with Google's developer verification**: an
  `adi-registration.properties` beside its manifest goes into the APK, where
  Google looks for it. The packaging README says what to do and what an
  account needs.

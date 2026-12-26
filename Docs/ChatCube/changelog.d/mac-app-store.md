- **ChatCube is packaged for the Mac App Store.** `package-macos.sh --mas-app
  ChatCube` makes `ChatCube-MacAppStore-<version>-arm64.pkg` in `dist-mas/`:
  the bundle identifier is `eu.ultraos.chatcube`, exactly the identifier of
  the App Store Connect record the iOS app already uses, and the bundle runs
  in the App Sandbox with what ChatCube needs (network client and server,
  files the person picks, printing, camera, microphone, location). The
  version is ChatCube's own and the build number is the CI run's. Signal is
  left out, because its signal-cli is a program the sandbox does not run, and
  so is *Edit in UltraPaint*. The macOS arm64 row of the build makes the
  package. It is signed for the store when the `MACOS_APPSTORE_*` secrets are
  there, and a dispatch with **mac-app-store** uploads it to App Store
  Connect. See `Apps/ChatCube/macos/README.md`.
- ChatCube is now also in the macOS DMG's `UltraCanvas` folder, with its
  provider modules and TDLib in `Contents/PlugIns/UltraIM`. Its Info.plist
  gives the reasons for the camera and the microphone, and lists
  `_chatcube._tcp` for finding ChatCube Direct on the local network.

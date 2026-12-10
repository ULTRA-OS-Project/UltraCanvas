- **iOS: UltraFiler is built, packed and run beside the demo.** Root
  `CMakeLists.txt`: `BUILD_ULTRAFILER_APP` is on for iOS and `UltraFiler.app`
  a bundle like the demo's - the shared Info.plist, bundle identifier
  `<prefix>.UltraFiler`, the privacy manifest, the App Store keys, its icon,
  `share/` with the fonts, icons and catalogues - whose `Documents` folder
  the Files app shows (`UIFileSharingEnabled`,
  `LSSupportsOpeningDocumentsInPlace`). `.github/workflows/ios-build.yml`
  builds, packs and signs it with the demo (`IOS_APPS`) for the simulator
  and for devices, and launches it on the simulator, where it must be
  running and drawing 30 s later. `UltraCanvas/OS/iOS/README.md` says which
  artifacts hold it and which App ID its profile needs.

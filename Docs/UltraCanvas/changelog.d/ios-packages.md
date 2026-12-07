- **The iOS build leaves apps to run, not only a screenshot.**
  `ios-build.yml` uploaded the simulator check's screenshot and logs and
  threw the apps away. Each run now keeps (`UltraCanvas/OS/iOS/README.md`,
  *The packages a CI run leaves*):
  - `UltraCanvas-ios-simulator-arm64`: DemoApp for the iOS simulator of an
    Apple-silicon Mac - `xcrun simctl install booted UltraCanvasDemo.app`,
    no Apple account needed;
  - `UltraCanvas-ios-simulator-x86_64`: the same for an Intel Mac's
    simulator, which is also what a macOS virtual machine on a PC has (a new
    triplet, `x64-ios-simulator-ultracanvas`; no GL surfaces). Built when
    asked for: the *intel_simulator* box of *Run workflow*, or the variable
    `IOS_INTEL_SIMULATOR`;
  - `UltraCanvas-ios-device-unsigned`: DemoApp for iPhone and iPad, for
    whoever signs it themselves;
  - `UltraCanvas-ios-ipa`: signed `.ipa` files, when the repository has the
    signing secrets (`IOS_CERTIFICATES_P12`, `IOS_CERTIFICATES_PASSWORD`,
    `IOS_PROFILES`, and the variable `IOS_BUNDLE_PREFIX`) - one per app and
    per kind of provisioning profile that fits it: `-development` and
    `-adhoc` install on the profile's devices, `-appstore` goes to App Store
    Connect. *Run workflow* with the *testflight* box uploads that one
    (`APPSTORE_API_KEY_ID`, `APPSTORE_API_ISSUER_ID`,
    `APPSTORE_API_PRIVATE_KEY`); a push never uploads.
- **An iOS app built here is one App Store Connect takes.** A Ninja build
  lacked what Xcode adds, and an upload would have been refused four times
  over:
  - the `Info.plist` keys naming the SDK, the Xcode and the platform, and
    `MinimumOSVersion` (`scripts/ios-bundle-keys.sh`, after each link);
  - the icon had an alpha channel - DemoApp's picture has transparent
    corners, which the home screen also shows black. It is drawn over white
    into a square with no alpha (`scripts/ios-app-icon.sh`);
  - the build number was the version, which App Store Connect takes once:
    `-DULTRACANVAS_IOS_BUILD_NUMBER`, the run's number in CI;
  - the runner's default Xcode builds with the iOS 18 SDK, and App Store
    Connect has taken only the iOS 26 SDK since 2026-04-28. The apps (not
    the sysroots, so vcpkg's cache still hits) are built with the newest
    Xcode the runner has, or the one the variable `IOS_XCODE` names.
- **Signing reads the profile itself.** `scripts/ios-profile.py` says what a
  provisioning profile is - development, ad hoc, App Store or enterprise,
  the bundle identifier it covers, its certificates, its expiry - and writes
  the entitlements to sign with. `scripts/ios-sign-app.sh` now takes `auto`
  for the identity (the one in the keychain whose certificate the profile
  carries) and a folder of profiles (the best for the app: an exact
  identifier before a wildcard, expired never), and signs with the app's own
  identifier where the profile's is a wildcard - a signature that named
  `TEAM.*` was the profile's text, not the app's.
  `scripts/ios-make-ipas.sh` makes every package a folder of profiles
  allows, from apps it leaves unsigned.

- **iOS: the app icon and the .ipa.**
  - Every iOS app gets its home screen icon after each link
    (`scripts/ios-app-icon.sh`). Its `media/appicon` picture is fitted into
    a 1024-point square and compiled into the bundle's `Assets.car` by
    `actool`, as Xcode would, and the icon keys are merged into its
    `Info.plist`. The device build in CI checks the icon is there.
  - `scripts/ios-package-ipa.sh` packs a signed app as an `.ipa`, for Apple
    Configurator, an MDM or TestFlight's Transporter.

- **Programs from the Mac App Store, in the App Sandbox
  (`RunsInMacAppSandbox()`).**
  - `UltraCanvasFileLoader`'s file dialogs are macOS's open and save panels
    there, whatever `SetUseNativeDialogs` says. The framework's own dialog
    lists the disk itself, and in the sandbox it would see only the
    program's container.
  - `OpenURL` hands the address to `NSWorkspace` instead of starting
    `/usr/bin/open`.
  - `SetLaunchAtLogin` makes the application the system's login item through
    `SMAppService` (macOS 13 and later; the ServiceManagement framework is
    linked when the SDK has it). A LaunchAgent would land in the container,
    where launchd never reads it.
- **`package-macos.sh --mas-app <App>`** cuts an app out of the suite for
  the Mac App Store:
  - the identifier of its App Store Connect record (`mas_record_id`),
    checked with its case;
  - the App Sandbox with the app's entitlements (`mas_sandbox_of` and the
    device usage lines), first signed ad hoc and run in the sandbox;
  - then the store's signature from `MAS_PROVISIONING_PROFILE`, and an
    installer package in `dist-mas/`.
  - `scripts/ios-profile.py` reads macOS profiles too: `--platform ios|macos`,
    the `platforms` field.
  - An app's own Bonjour service types go into its Info.plist
    (`app_bonjour_services`).
- **CI**: the macOS arm64 row builds ChatCube's store package. The
  `mac-app-store` dispatch input signs it (the `MACOS_APPSTORE_*` secrets)
  and uploads it to App Store Connect (`APPSTORE_API_*`).

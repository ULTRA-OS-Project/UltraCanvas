- **iOS: a device build, signing and the privacy manifest.** Phase 6 of the
  iOS port (`Docs/UltraCanvas/iOSPortInvestigation.md`), short of a run on
  a device.
  - `ios-build.yml`'s device job builds DemoApp for iPhones and iPads,
    unsigned. It checks that the binary is a device one and that the
    privacy manifest is in the bundle.
  - `scripts/ios-sign-app.sh` signs such a build for a device: it embeds a
    provisioning profile and signs with the entitlements the profile
    grants. It refuses a profile for another bundle identifier and a
    simulator binary. `ULTRACANVAS_IOS_BUNDLE_PREFIX` gives the apps' bundle
    identifiers a developer's own prefix; `OS/iOS/README.md` has the steps.
  - Every iOS app bundle carries `PrivacyInfo.xcprivacy`: no tracking, no
    data collected, and the reasons for the file-timestamp and boot-time
    APIs the binary uses.

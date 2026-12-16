# ChatCube for iPad

**Status: written, and set up to be built and run by CI (the iOS build,
`.github/workflows/ios-build.yml`), but not yet built with Xcode or run on an
iPad.** The workflow runs on `main`, and on a branch when started by hand.
Each run builds `ChatCube.app` for devices and for the simulator, then starts
it on an iPad simulator, where it must still be running and drawing 40
seconds later. Treat how it behaves on a real iPad as designed, not observed.

ChatCube for iPadOS is the desktop ChatCube's code, built as `ChatCube.app`.
**It is for iPad only.** ChatCube has no phone layout yet, so the bundle
lists only the iPad device family (`UIDeviceFamily` = 2, set over the shared
`UltraCanvas/OS/iOS/packaging/Info.plist.in`, which lists iPhone and iPad for
the demo and UltraFiler). The App Store, TestFlight and a device install
offer it to no iPhone. The framework's iOS backend
(`UltraCanvas/OS/iOS/README.md`) supplies `main()`,
the window, touch, the keyboard, an iPad's trackpad and the audio session.
Nothing in `ui/` is iOS-only except the operating system's name in the
diagnostic text.

## What is different from the desktop

| | Desktop | iPad |
|---|---|---|
| Entry point | `main()` | `ultracanvas_app_main()`, called by the framework's `main()` (`OS/iOS/UltraCanvasiOSMain.mm`) once UIKit has launched |
| Networks | modules in `Plugins/UltraIM`, loaded on demand | linked into the app, registered at start (`linked/ChatCubeLinkedProviders.cpp`, shared with Android): ChatCube Direct, Matrix, Mastodon, Mattermost, Zulip, XMPP, IRC |
| Telegram, Signal | yes | no: TDLib has no iOS build here, and Signal is a program (signal-cli) that iOS does not let an app start; their buttons are hidden |
| Matrix end-to-end encryption | yes, with cargo | no: vodozemac (Rust) has no iOS cross-build yet (`ULTRAIM_MATRIX_E2EE` is off); encrypted rooms say they cannot be read |
| Video calls | VP8 through FFmpeg | sound only: FFmpeg is not in the iOS sysroot |
| Finding people on the local network | the mDNS plug-in | not yet: it is an UltraNet module, and iOS loads none |
| A direct connection on the same network | silent | iOS asks first, once (`NSLocalNetworkUsageDescription`) |
| One copy at a time | `UltraCanvasSingleInstance` | the system keeps one |
| Microphone, camera | the system asks by itself | the same: iOS asks the first time, with the shared Info.plist's usage strings |
| Where the identity and chats are | the user's data folder | the app's container (`Library/`, which the framework's `XDG_*` folders point into) |
| Layout | side by side, one column on a narrow window | side by side, in landscape and portrait (all four orientations, so it takes part in Split View). A Split View or Slide Over window narrower than 640 logical pixels gets the narrow-window column the desktop has |
| iPhone | - | not offered: there is no phone layout yet |

## Getting it on an iPad

An iPad runs only a signed app, which needs an Apple developer account. The
three ways are the ones `UltraCanvas/OS/iOS/README.md` ("On an iPhone or
iPad") describes for the demo. For ChatCube the files are named `ChatCube`
instead, and the bundle identifier is `<prefix>.ChatCube`, where `<prefix>` is
the repository variable `IOS_BUNDLE_PREFIX` (`org.ultraos` if unset):

- **TestFlight**: start the iOS build by hand with the *testflight* box
  ticked. `ChatCube-appstore.ipa` is uploaded to App Store Connect, and the
  app appears in the TestFlight app on the testers' iPads. App Store Connect
  needs a record for the identifier `<prefix>.ChatCube` first.
- **A signed `.ipa` from CI**: `ChatCube-development.ipa` (or `-adhoc.ipa`)
  in the run's `UltraCanvas-ios-ipa` artifact, for the iPads its profile
  lists. With the iPad connected to a Mac:

  ```bash
  xcrun devicectl device install app --device <identifier> ChatCube-development.ipa
  ```

- **Sign it yourself**: `ChatCube-device-unsigned.zip` from the run's
  `UltraCanvas-ios-device-unsigned` artifact, unzipped, then on a Mac with
  your certificate and a profile for the identifier:

  ```bash
  scripts/ios-sign-app.sh ChatCube.app auto ~/Downloads/Development.mobileprovision
  ```

  ```bash
  xcrun devicectl device install app --device <identifier> ChatCube.app
  ```

To try it without an iPad, use an iPad simulator on an Apple-silicon Mac (an
iPhone simulator refuses the app, as an iPhone does):
`ChatCube-simulator-arm64.zip` from the `UltraCanvas-ios-simulator-arm64`
artifact. A simulator needs no account and no signature.

```bash
xcrun simctl install booted ChatCube.app
```

```bash
xcrun simctl launch booted org.ultraos.ChatCube
```

## Building it on a Mac

This needs Xcode, plus the build tools the vcpkg ports expect
(`brew install autoconf autoconf-archive automake libtool nasm pkg-config
ninja`). First build the libraries, for devices (or `simulator`). The last
line the script prints is the sysroot's prefix:

```bash
scripts/ios-bootstrap-sysroot.sh --with-chatcube device
```

Then configure against that prefix. Set `ULTRACANVAS_IOS_BUNDLE_PREFIX` to
the prefix your provisioning profile is for:

```bash
prefix="$HOME/.cache/ultracanvas/ios-sysroot/arm64-ios-ultracanvas"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$prefix/share/pkgconfig"
cmake -G Ninja -B build-ios-device \
    -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
    -DCMAKE_FIND_ROOT_PATH="$prefix;$(xcrun --sdk iphoneos --show-sdk-path)" \
    -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DPKG_CONFIG_ARGN=--static \
    -DULTRACANVAS_ENABLE_NET=ON -DBUILD_CHATCUBE=ON \
    -DULTRACANVAS_IOS_BUNDLE_PREFIX=com.example \
    -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build-ios-device --target ChatCube
```

The app is `build-ios-device/ChatCube.app`. Sign and install it
as described above. `-DBUILD_CHATCUBE=ON` also switches on what ChatCube is
built on: UltraDatabase, UltraRTC and UltraIM (the root `CMakeLists.txt`, in
its iOS defaults).

## Files

- `../linked/ChatCubeLinkedProviders.h/.cpp`: the providers linked in and
  registered with UltraIM (Android uses the same files).
- `../CMakeLists.txt`, its `IOS` blocks: the bundle (Info.plist narrowed to
  the iPad, identifier, privacy manifest, icon, the local-network usage
  string) and `share/` with
  the fonts, icons, logo and translations. This is the same list Android's
  `../android/assets.txt` packs.

## Known gaps

- No iPhone: ChatCube needs a phone layout first. When it has one, the
  `UIDeviceFamily` override in `../CMakeLists.txt` goes, and the bundle takes
  the shared Info.plist's iPhone and iPad.

- Messages arrive only while ChatCube is on screen. Once iOS suspends it in
  the background its connections close, and there is no push notification
  yet (that would need a push service on the relay and APNs).
- *My position* in Insert a location finds nothing: the framework has no iOS
  location backend yet (`UltraCanvasGeolocation`). Searching for a place
  works.
- The iPad pointer and keyboard are the framework's, and their status is
  the same as there (`UltraCanvas/OS/iOS/README.md`, *Known gaps*).
- Not yet run on a real iPad.

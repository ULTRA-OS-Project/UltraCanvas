# ChatCube for iPad and iPhone

**Status: written, and set up to be built and run by CI (the iOS build,
`.github/workflows/ios-build.yml`), but not yet built with Xcode or run on an
iPad.** The workflow runs on `main` when iOS-only code changes, on a pull
request labelled `ci:ios`, and on a branch when started by hand. A change to
ChatCube alone does not start it; publishing the app does, since that is this
workflow with the *testflight* box ticked (below): it uploads only what it
has just built.
Each run builds `ChatCube.app` for devices and for the simulator, then starts
it on an iPad simulator, where it must still be running and drawing 40
seconds later, and then on an iPhone simulator, where the same is checked.
Treat how it behaves on a real iPad or iPhone as designed, not observed.

ChatCube for iOS and iPadOS is the desktop ChatCube's code, built as
`ChatCube.app`, for iPhone and iPad: the bundle lists both device families,
from the shared `UltraCanvas/OS/iOS/packaging/Info.plist.in` the demo and
UltraFiler use. On an iPhone it takes the phone layout (below); on an iPad it
looks as on the desktop. The framework's iOS backend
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
| Files over 64 MB (the ULTRA OS Cloud) | sent and fetched | fetched; sending them is not yet: the sign-in in the browser is to come |
| A direct connection on the same network | silent | iOS asks first, once (`NSLocalNetworkUsageDescription`) |
| One copy at a time | `UltraCanvasSingleInstance` | the system keeps one |
| Microphone, camera | the system asks by itself | the same: iOS asks the first time, with the shared Info.plist's usage strings |
| Where the identity and chats are | the user's data folder | the app's container (`Library/`, which the framework's `XDG_*` folders point into) |
| Layout | side by side, one column on a narrow window | iPad: side by side, in landscape and portrait (all four orientations, so it takes part in Split View). A Split View or Slide Over window narrower than 640 logical pixels gets the narrow-window column the desktop has |
| iPhone | - | the phone layout: the pages and the chat take turns, menus open as sheets from the bottom (see *On an iPhone* below) |
| Press and hold | - | opens what a right click opens: a message's or a chat's menu; on a text field iOS's own menu with Cut, Copy, Paste and Select All |
| Part of a message copied | a drag across its words, Ctrl+C | press and hold the message, *Select text*, drag across the words, *Copy* |

## On an iPhone

An iPhone's window is narrower than 640 logical pixels, so ChatCube takes the
compact layout the desktop gets on a narrow window, and on top of it the
phone's:

- **Pages, one at a time.** *Chats* opens with a top bar (your picture,
  which opens *Me*, a pencil for *New chat*, and the network doors), a line
  that says when a network is not connected, and the chat list with a
  search field. *Me* shows your picture, name, ChatCube ID and networks, with
  Edit profile, Settings and *Messengers* (the networks, where one is added
  or switched off). *New chat* holds the add-by-ID row, a full-width *New
  group* row, and the ways to find people. Each page has a back arrow, and so
  has an open chat.
- **The chat.** The search is behind a button in the chat's header. The
  composer keeps the emoji, the text and a microphone, which turns into
  Send when there is something to send; the rest (a file, a location, a
  video message ...) is in the **+** sheet, shown as tiles. Bubbles may use
  more of the width.
- **Menus are sheets.** A message's menu, a chat's menu, a network's menu
  and the **+** menu rise from the bottom of the screen; a tap beside one
  closes it. Press and hold opens the menu a right click opens.
- **Settings** lists its pages full width; a page replaces the list and has
  a back arrow. *Startup* and the magnifier are not offered on a phone.
  Edit profile and the sign-in page fit the width.

Not yet: *Photo or video* and *Camera* tiles (the framework has no iOS
photo picker or camera capture for ChatCube yet), and swipe to reply.

## Getting it on an iPad

An iPad runs only a signed app, which needs an Apple developer account. The
three ways are the ones `UltraCanvas/OS/iOS/README.md` ("On an iPhone or
iPad") describes for the demo. For ChatCube the files are named `ChatCube`
instead, and the bundle identifier is `<prefix>.chatcube`, where `<prefix>` is
the repository variable `IOS_BUNDLE_PREFIX` (`org.ultraos` if unset):

- **TestFlight**: start the iOS build by hand with the *testflight* box
  ticked. `ChatCube-appstore.ipa` is uploaded to App Store Connect, and the
  app appears in the TestFlight app on the testers' iPads. App Store Connect
  needs a record for the identifier `<prefix>.chatcube` first, in that
  case: an upload whose identifier differs from the record's in case alone
  (`ChatCube` against `chatcube`) is refused with "The bundle identifier
  cannot be changed from the current value". ChatCube's iOS identifier is
  lower case since 2026-12-19 (it was `<prefix>.ChatCube`), so an iPad with
  a development build from before has the two side by side.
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
xcrun simctl launch booted org.ultraos.chatcube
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
- `../CMakeLists.txt`, its `IOS` blocks: the bundle (the shared Info.plist,
  identifier, privacy manifest, icon, the local-network usage
  string) and `share/` with
  the fonts, icons, logo and translations. This is the same list Android's
  `../android/assets.txt` packs.

## Known gaps

- On an iPhone, the **+** sheet has no *Photo or video* and no *Camera*
  tile yet: a photo goes in as a file. Swipe to reply is not there either;
  *Reply* is in the message's menu.
- Messages and calls arrive only while ChatCube is on screen. Once iOS
  suspends it in the background its connections close, and there is no push
  notification yet (that would need a push service on the relay and APNs).
  Someone calling rings and shows the call's bar while ChatCube is open. A
  call that rings a locked iPhone, as WhatsApp's or Telegram's does, is
  CallKit's: the relay sends a VoIP push through APNs (a key from ULTRA OS's
  Apple developer account), PushKit hands it to ChatCube - started for it if
  need be - and ChatCube reports the call to CallKit, which shows the
  system's own call screen. None of the three is there yet.
- Settings > Calls and sounds > Devices lists what the sound layer names on
  iOS - usually the system's choice alone; the route (receiver, speaker,
  AirPods) is the audio session's.
- *My position* in Insert a location finds nothing: the framework has no iOS
  location backend yet (`UltraCanvasGeolocation`). Searching for a place
  works.
- The iPad pointer and keyboard are the framework's, and their status is
  the same as there (`UltraCanvas/OS/iOS/README.md`, *Known gaps*).
- Not yet run on a real iPad.

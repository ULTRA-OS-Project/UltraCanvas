# OS/iOS — iOS platform backend

The investigation and the phased plan are in
[`Docs/UltraCanvas/iOSPortInvestigation.md`](../../../Docs/UltraCanvas/iOSPortInvestigation.md).
This directory holds phase 1, the dependency packaging (`packaging/`), phase
2, the UIKit backend, most of phase 3 (the keyboards and composition, host
appearance, the document picker for opening and saving) and phase 4:
UltraNet, audio and video.

**Status: DemoApp runs and draws on the simulator; nothing has run on a
device.** `.github/workflows/ios-build.yml` builds the sysroot, compiles the
core library and DemoApp for the simulator, installs `UltraCanvasDemo.app` on
a booted simulator, launches it, and fails when it is not running 45 s later
or its screenshot is one colour. It then runs UltraNet's check program in the
same simulator, and an app that plays a video and an MP3, checks spelling and
renders through GL there. The workflow runs on a push to `main` that changes
iOS-only code (this directory, `scripts/ios-*`, `Tests/iOS/`), on a pull
request labelled `ci:ios`, and by hand (Actions, iOS build, Run workflow, on a
branch). Shared code and ChatCube do not start it. What it does not
drive yet: the keyboards, composition and the document picker.

Every run leaves the apps it built as artifacts - for the simulator, for a
device unsigned, and signed `.ipa` files when the repository has the signing
secrets: [The packages a CI run leaves](#the-packages-a-ci-run-leaves) says
how to run each, [Signed packages from CI](#signed-packages-from-ci) what to
set. **DemoApp, UltraFiler, ChatCube and QRreader are the applications built
for iOS so far**;
UltraFiler is launched on the same simulator after the demo and must be
running and drawing 30 s later. The others (Texter and the rest) reach
Android inside MobilePC, which is an Android app, and have no iOS target yet.

## What is here

| File | Role |
|---|---|
| `UltraCanvasiOSMain.mm` | `main()`: `UIApplicationMain` with the backend's app delegate, on the scene lifecycle (one scene; its configuration comes from the app delegate, and Info.plist only opts in). On launch the app delegate sets `XDG_CONFIG_HOME` / `XDG_DATA_HOME` / `XDG_CACHE_HOME` under the container's `Library/`. When the scene connects, the scene delegate puts the root view controller in its window and, once, schedules the application's `extern "C" int ultracanvas_app_main(int, char**)` with `performSelector:afterDelay:0` — a run-loop timer, so the launch callback returns as iOS requires. The application's existing `main()` is renamed to that, as on Android (`Apps/DemoApp/main.cpp`). The view delivers touches (stable small finger ids) and size changes, the scene delegate the lifecycle. The first finger's mouse events are marked `fromTouch`, so its drag over a scroll view scrolls it and a quick release flings it (the core's `HandleTouchScroll`, as on Android); the trackpad's and the mouse's are not. The view is also the keyboard's editor (`UITextInput`): it is first responder only while a widget holds the caret (`SetiOSKeyboardWanted`). Typed text is committed to the widget at once, as text with no key; Return and backspace arrive as key presses. What an input method is still composing is the view's marked text, which the widget gets as `TextComposition` events when it draws compositions; the candidate window goes at the widget's caret. Lowering the keyboard keeps an open composition as typed. The keyboard's document is the focused widget's text before its caret, in its paragraph (its `IAccessibleText`, else a text field's or text area's own text and caret), then the marked text: what it reads to correct, complete and capitalise. The view keeps its own copy as it sends text and, after each loop turn with input, compares it with the widget's (`RefreshiOSTextContext`), telling the keyboard when they parted. A correction is sent as Backspaces back to the word's start, then the new word and what followed it. The field's kind picks the keyboard - email address, URL, number pad, decimal pad, phone pad, search - and those, like a password field, correct nothing; a password field shows the keyboard no text at all. A hardware keyboard's presses map from their HID usage to `UCKeys`. An iPad's trackpad or mouse presses as indirect-pointer touches (`UIApplicationSupportsIndirectInputEvents`), which become mouse events only, with their button and iPadOS's click count; a hover recognizer moves the pointer with nothing pressed (a Pencil above the screen too), a scroll-only pan recognizer turns two-finger scrolling and the wheel into wheel notches (10 points each, the core's directions), and a `UIPointerInteraction` shows the I-beam over text and hides the pointer for `NoCursor` (`SetiOSPointerCursor`). While a widget edits text, the keys that type, plus Return and backspace, go through the text system, so an input method composes from them too; every other press is a key event. A finger resting on a field, or a secondary click on it, shows Apple's edit menu (`UIEditMenuInteraction`, asked for by `ShowEditMenuNative`), pointing at the selection or the caret; it, and Command with X, C, V or A, run the standard edit actions `cut:`, `copy:`, `paste:` and `selectAll:` on the focused element. `paste:` reads the pasteboard before it returns, which is what spares the user iOS's "Allow Paste" question. A read-only text is not the keyboard's, so it keeps the framework's own menu. |
| `UltraCanvasiOSApplication.{h,mm}` | The application base's pure virtuals. `CollectAndProcessNativeEvents` runs the main run loop one turn (`CFRunLoopRunInMode`, `returnAfterSourceHandled`) with the next timer as its timeout. UIKit's callbacks fire inside that turn and queue `UCEvent`s. `WakeUpEventLoop` is a `CFRunLoopSource`, the macOS backend's. `RunInEventLoop` flushes the CoreAnimation transaction. Touches become touch events for every finger, and mouse events for the first one, with double-tap synthesis. A second finger ends the mouse interaction for the rest of the gesture: the Android rule. The application's windows are a stack, and the topmost visible one has the screen and the input (see *One view, a stack of windows* below). Fonts are fontconfig + FreeType with the bundled families (Ubuntu / Ubuntu Mono). Host appearance comes from the trait collection: dark mode, contrast or Darken Colors, Reduce Motion, the tint as the accent, and Dynamic Type as the text scale. A trait change refreshes it. The caret drives the software keyboard, and a hide waits a loop turn. Also `OpenURLiOS` (`UIApplication openURL`). |
| `UltraCanvasiOSWindow.{h,mm}` | The window base's pure virtuals. A Cairo **image** surface at physical pixels, presented as the root view layer's `contents` (`CGBitmapContextCreateImage`, which copies). This is not cairo's Quartz surface, whose header needs ApplicationServices. Points are the logical units, and the scale is `traitCollection.displayScale`. The window covers the view's content area: the view less the safe area (the status bar, the notch or Dynamic Island, the home indicator, all shown) and less a docked keyboard while it is up, so a field near the bottom stays visible. The frames go into that area's layer; touches, the pointer and the caret rectangle are shifted by its origin. The margins take the colour of the frame's top-left pixel, and the status bar's text is light or dark against it. Rotation, split view, the keyboard and the safe area changing arrive as `HandleViewResized`, and backgrounding hides the window so nothing renders unseen. |
| `UltraCanvasiOSClipboard.{h,mm}` | `UIPasteboard`: text, and images as PNG. Secret text is local-only and expires after two minutes. Changes are seen through `changeCount`, which reads nothing, so iOS shows no "pasted from" notice for it. |
| `UltraCanvasiOSNativeDialogs.mm` | Messages, questions and text input are `UIAlertController`s, answered synchronously by pumping the run loop, as on Android. Opening one or several files is the document picker. Documents are copied into the sandbox (`asCopy`), so the caller gets plain paths, and the filters become content types. Saving is `SaveContent`: the bytes go into a temporary file of the suggested name, which the picker's export mode copies to where the user chooses. The path-returning `SaveFile` stays a stub, since nothing outside the sandbox has a path the app could write to later. `SelectFolder` opens a folder with security-scoped access, kept for the run. |
| `UltraCanvasiOSSystemLanguage.mm` | `NSLocale.preferredLanguages`. |
| `UltraCanvasiOSFileLoader.mm` | `NotifyRecentFile`: a no-op. |
| `UltraCanvasSpellCheckSupport.mm` | Spell checking through `UITextChecker`, the system's checker: the languages iOS has dictionaries for, the user's first one by default, and the words they taught it; a word learnt here is learnt for every app, as UIKit's own does. |
| `UltraCanvasiOSAudioSession.{h,mm}` | The app's `AVAudioSession`. Nothing is set at launch, so an app that plays nothing never stops the user's music. The first audio stream or video player that plays makes it Playback (heard with the silent switch on) and activates it; the first that records makes it PlayAndRecord, from the speaker. The last one released deactivates it, and the audio it interrupted resumes. Also the microphone permission (`AVAudioApplication` from iOS 17, `AVAudioSession` before). Audio is miniaudio on Core Audio (`libspecific/Audio/AudioBackendMiniaudio.cpp`, Objective-C++ on iOS, told to leave the session alone), video the macOS AVFoundation backend (`libspecific/Video/VideoBackendAVFoundation.mm`) as it is. `packaging/Info.plist.in` says why the app may use the microphone and camera, without which iOS ends an app that opens them. |
| `UltraNetAppleTrust.{h,cpp}` | Part of UltraNet, not of the core (the platform glob leaves `UltraNet*` files to it). UltraNet's TLS on iOS is OpenSSL, the file Linux and Android build (`OS/Linux/UltraNetTlsImpl.cpp`). iOS has no CA file to give it, so this verifies a chain OpenSSL's own store does not vouch for through SecTrust, the system's trust store, with the connection's host name. A CA bundle the caller gives still replaces the system's roots. libcurl does the same by itself (vcpkg builds it with Apple's SecTrust), because UltraNet hands it no CA file on iOS. The proxy is CFNetwork's, through the macOS `UltraNetSupport.mm`, and DNS is c-ares. UltraNet's protocol plug-ins are off: each is a module loaded at run time. |
| GL surfaces | OpenGL ES 3 and EGL through ANGLE on Metal, static from the sysroot's gl feature; `packaging/ports/angle` is vcpkg's port with an iOS build (`PlatformiOS.cmake`, the Metal back end). The context manager is Android's, `OS/Android/GLContextManagerEGL_Android.cpp`, and the GL code takes Android's OpenGL ES branches (`ULTRACANVAS_IOS` beside `__ANDROID__`). |
| `packaging/` | Phase 1: the vcpkg manifest and triplets for `scripts/ios-bootstrap-sysroot.sh`, and `Info.plist.in`, the template an app bundle's `MACOSX_BUNDLE_INFO_PLIST` names. Its `UILaunchScreen` is what makes iOS run the app at the device's own size. Phase 6: `PrivacyInfo.xcprivacy`, the privacy manifest every app bundle gets. |

## One view, a stack of windows

The root view has one content layer and every window fills it. An application
that opens a second window - a dialog, the demo's About window over its main
window - has several windows the size of the screen, and exactly one can be
seen. `UltraCanvasiOSApplication` keeps them in an
`UltraCanvasScreenWindowStack` (`UltraCanvas/include/`, the class the Android
backend keeps its phone windows in, tested without a device by
`Tests/ScreenWindowStackTest.cpp`):

- **The topmost visible window is the screen.** It alone puts its frames into
  the layer (`PresentSurface` returns early for every other one, so a window
  beneath cannot replace the one a person sees), and it is what
  `GetPrimaryWindow()` returns: the window the fingers, the pointer, the keys
  and the keyboard's text go to.
- **`Show()` and `RaiseAndFocus()` put a window on top**; `Hide()` and closing
  uncover the one beneath, which is repainted in full and, while the
  application is active, sent `WindowFocus`.
- **A press stays with the window it began in**: a finger's moves and its
  release go where it landed, and so do a trackpad button's, even if the
  press closed the window or opened another.
- **The view's size and the background reach every window**: each keeps its
  own Cairo surface at the content area's size, so a window that was beneath
  during a rotation has the right size when it is uncovered, and none draws
  while the application is in the background.
- **The margins' colour** is that of the window on screen: it is set again
  when another window takes the screen.

Until 2026-12-06 the first window made received every touch and key, whatever
was shown over it, and every window presented into the layer. With a modal
window on top the core discarded each tap as not aimed at the modal window:
a dialog was drawn and could not be pressed - the fault found on Android in
UltraCanvas Demo's About window. `Tests/iOS/UltraCanvasIosUiCheck.mm` opens a
modal window over the first and requires the taps to follow the screen.
Written and compiled against stand-in UIKit headers on Linux; **not yet built
with Xcode or run on a simulator** - on a pull request the iOS workflow runs
only with the label `ci:ios`.

## The packages a CI run leaves

On the run's page (Actions, *iOS build*, the run, *Artifacts*). GitHub wraps
each artifact in a zip of its own, so a downloaded artifact is unzipped once
for the files below, and a `.zip` among them once more for the `.app`.
Each holds four apps: DemoApp (`UltraCanvasDemo`), UltraFiler
(`UltraFiler`), ChatCube (`ChatCube`) and QRreader (`QRreader`). The names
below are DemoApp's. The other apps' files are named the same way with their own name in front, and
their bundle identifiers end in their name - ChatCube's in lower case, as
its App Store Connect record has it (`UltraFiler-simulator-arm64.zip`,
`UltraFiler-development.ipa`, `org.ultraos.UltraFiler`; `ChatCube-development.ipa`,
`org.ultraos.chatcube`). ChatCube, too, is for iPhone and iPad, with a phone
layout on an iPhone: `Apps/ChatCube/ios/README.md`.

| Artifact | Holds | For |
|---|---|---|
| `UltraCanvas-ios-simulator-arm64` | `UltraCanvasDemo-simulator-arm64.zip` | the iOS simulator of an Apple-silicon Mac |
| `UltraCanvas-ios-simulator-x86_64` | `UltraCanvasDemo-simulator-x86_64.zip` | the iOS simulator of an Intel Mac, which is also what a macOS virtual machine on a PC has. Built only when asked for (the *intel_simulator* box of *Run workflow*, or the variable `IOS_INTEL_SIMULATOR` = `true`), and without GL surfaces |
| `UltraCanvas-ios-device-unsigned` | `UltraCanvasDemo-device-unsigned.zip` | an iPhone or iPad, once signed (`scripts/ios-sign-app.sh`, below) |
| `UltraCanvas-ios-device-symbols` | `UltraCanvasDemo`, `UltraFiler`, `ChatCube`: each device program before stripping | reading a crash report: `atos -o ChatCube -arch arm64 -l <load address> <address>...`. A release build's app ships without its symbol table, as an Xcode archive does (`ultracanvas_ios_strip` in `CMakeLists.txt`); a Debug build keeps it |
| `UltraCanvas-ios-ipa` | `UltraCanvasDemo-development.ipa`, `-adhoc.ipa`, `-appstore.ipa` - one per kind of provisioning profile the secrets hold | the devices a development or ad hoc profile lists; App Store Connect and TestFlight for `-appstore` |
| `UltraCanvasDemo-ios-simulator` | the screenshot and logs of the run's own simulator check | reading, not running |

A simulator runs only apps of its Mac's architecture: `arm64` on Apple
silicon, `x86_64` on an Intel Mac. The simulator needs iOS 16 or later, and
no Apple account: a simulator runs an unsigned app.

### On a simulator

Start the Simulator app (`open -a Simulator`) and wait for the home screen,
then install and start the app.

```bash
xcrun simctl install booted UltraCanvasDemo.app
```

```bash
xcrun simctl launch booted org.ultraos.UltraCanvasDemo
```

Dragging `UltraCanvasDemo.app` onto the simulator's window installs it too.
The app's log lines go to the unified log.

```bash
xcrun simctl spawn booted log stream --predicate 'process == "UltraCanvasDemo"'
```

### On an iPhone or iPad

An iPhone runs only a signed app, and a signature needs an Apple developer
account. There are three ways, the first needing the least on the Mac.

- **TestFlight.** With the signing and App Store Connect secrets set, *Run
  workflow* with the *testflight* box uploads the App Store package. Apple
  processes it (some minutes), and it appears in the TestFlight app on the
  phones of the testers App Store Connect names. Nothing is connected by
  cable and no device is registered.
- **A signed `.ipa` from CI.** `UltraCanvasDemo-development.ipa` (or
  `-adhoc.ipa`) installs on the devices its profile lists. The phone needs
  Developer Mode (Settings, Privacy & Security, Developer Mode), which iOS
  offers once a development app has been installed or the phone has been
  connected to Xcode. With the phone connected:

  ```bash
  xcrun devicectl list devices
  ```

  ```bash
  xcrun devicectl device install app --device <identifier> UltraCanvasDemo-development.ipa
  ```

  Xcode's *Devices and Simulators* window (drop the `.ipa` on *Installed
  Apps*) and Apple Configurator install it too.
- **Sign the unsigned app yourself.** On a Mac whose keychain has your
  certificate, with a profile for the app's bundle identifier:

  ```bash
  scripts/ios-sign-app.sh UltraCanvasDemo.app auto ~/Downloads/Development.mobileprovision
  ```

  ```bash
  xcrun devicectl device install app --device <identifier> UltraCanvasDemo.app
  ```

  The profile must cover the identifier the app was built with: CI builds
  with the variable `IOS_BUNDLE_PREFIX` (`org.ultraos` without it), so set
  that to your own prefix, or use a wildcard profile of your team (`*`).

### To the App Store

`UltraCanvasDemo-appstore.ipa` is what App Store Connect takes: signed with
an Apple Distribution certificate and an App Store profile, built with the
current SDK, with the keys, the opaque icon and the privacy manifest an
upload is checked for, and a build number of its own (the run's number). The
*testflight* box uploads it; so does Transporter (the Mac app, drop the
`.ipa` on it), or by hand:

```bash
xcrun altool --upload-app -f UltraCanvasDemo-appstore.ipa -t ios --apiKey <key id> --apiIssuer <issuer id>
```

An App Store package installs on no device directly: it comes back through
TestFlight, and from there is submitted for review. What stays the app
owner's in App Store Connect: the app's record (name, bundle identifier),
the export compliance answer (the build carries OpenSSL for TLS), the
screenshots, the description and the review itself.

## Signed packages from CI

Set in the repository's *Settings*, *Secrets and variables*, *Actions*.
Without the three signing secrets the workflow stops at the unsigned app;
nothing else changes.

| Name | Kind | What |
|---|---|---|
| `IOS_BUNDLE_PREFIX` | variable | the prefix of the apps' bundle identifiers, e.g. `com.example`: DemoApp is then `com.example.UltraCanvasDemo`. It must be the prefix your profiles are for. Default `org.ultraos` |
| `IOS_CERTIFICATES_P12` | secret | a `.p12` holding the signing certificates **with their private keys**, base64: an *Apple Development* one for development profiles, an *Apple Distribution* one for ad hoc and App Store profiles - either or both |
| `IOS_CERTIFICATES_PASSWORD` | secret | the password the `.p12` was exported with |
| `IOS_PROFILES` | secret | a provisioning profile (`.mobileprovision`), or a zip of several, base64. Each app is signed once per kind of profile that fits its bundle identifier |
| `APPSTORE_API_KEY_ID` | secret | an App Store Connect API key's Key ID (for the *testflight* box only) |
| `APPSTORE_API_ISSUER_ID` | secret | the Issuer ID shown above the keys |
| `APPSTORE_API_PRIVATE_KEY` | secret | the contents of the key's `AuthKey_<Key ID>.p8` file |
| `IOS_XCODE` | variable | optional: the Xcode the apps are built with, e.g. `26.3`. Without it, the newest the runner has. App Store Connect takes only apps built with the current SDK (iOS 26 since 2026-04-28) |
| `IOS_INTEL_SIMULATOR` | variable | optional: `true` builds the x86_64 simulator app on every run, not only when the box is ticked (one more macOS runner per run) |

Where each comes from, at [developer.apple.com/account](https://developer.apple.com/account)
(*Certificates, IDs & Profiles*) with a paid Apple Developer Program
membership:

1. **Certificates.** In Keychain Access, *Certificate Assistant*, *Request a
   Certificate From a Certificate Authority*, saved to disk. Under
   *Certificates*, add an *Apple Development* and an *Apple Distribution*
   certificate with that request, download both and open them: they join
   their private key in the keychain. In Keychain Access, *My Certificates*,
   select both, *Export 2 items* as a `.p12` with a password.

   ```bash
   base64 -i Certificates.p12 | pbcopy
   ```

   Paste as `IOS_CERTIFICATES_P12`; the password is
   `IOS_CERTIFICATES_PASSWORD`.
2. **Identifier.** Under *Identifiers*, an App ID for each app:
   `<prefix>.UltraCanvasDemo`, `<prefix>.UltraFiler`, `<prefix>.chatcube` and
   `<prefix>.QRreader` (explicit - App Store Connect wants one per app; a
   wildcard `<prefix>.*` development profile signs them all for your own
   devices). Set the variable
   `IOS_BUNDLE_PREFIX` to `<prefix>`. An app no profile fits is left
   unsigned and the run says so; the others are signed.
3. **Devices.** Under *Devices*, each iPhone and iPad a development or ad hoc
   build should install on, by its identifier (UDID: Finder shows it for a
   connected phone, or `xcrun devicectl list devices`).
4. **Profiles.** Under *Profiles*: *iOS App Development* (the App ID, the
   development certificate, the devices) for a build that runs on your own
   devices; *App Store Connect* (the App ID, the distribution certificate)
   for TestFlight and the App Store; *Ad Hoc* for testers' registered devices
   without TestFlight. Download them.

   ```bash
   zip -j profiles.zip *.mobileprovision
   ```

   ```bash
   base64 -i profiles.zip | pbcopy
   ```

   Paste as `IOS_PROFILES`. A secret holds 48 KB: three or four profiles zip
   into that; a wildcard development profile covers every app at once.
5. **App Store Connect** ([appstoreconnect.apple.com](https://appstoreconnect.apple.com)).
   *Apps*, *New App* with the bundle identifier, once. Under *Users and
   Access*, *Integrations*, *App Store Connect API*, a team key with the
   *App Manager* role: its Key ID, the Issuer ID above the list, and the
   `.p8` file it lets you download once are the three `APPSTORE_API_*`
   secrets.

What a run did with them is in its summary: the Xcode and SDK it built with,
each package made, and each profile it passed over (no profile for the
bundle identifier, or its certificate not in the `.p12`).
`scripts/ios-profile.py list <folder>` says what a profile is - its kind, the
identifier it covers, its expiry - and `scripts/ios-make-ipas.sh <profiles>
<out> <App.app>...` is the step CI runs, for a Mac with the certificates in
its keychain.

## Building

On a Mac with Xcode:

```bash
prefix=$(scripts/ios-bootstrap-sysroot.sh --with-net --with-gl simulator | tail -n 1)
```

`--with-net` adds OpenSSL, c-ares and curl, for UltraNet, and `--with-gl`
ANGLE, for GL surfaces (a cold build of it takes an hour or more). Without
them, leave `-DULTRACANVAS_ENABLE_NET=ON` and `-DULTRACANVAS_ENABLE_GL=ON` out
of the configure below: both are off on iOS unless asked for.
`--with-chatcube` adds SQLite, libsodium and Opus to `--with-net`'s set, for
ChatCube (configure with `-DBUILD_CHATCUBE=ON`; `Apps/ChatCube/ios/README.md`).

```bash
PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$prefix/share/pkgconfig" cmake -G Ninja -B build-ios -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 -DCMAKE_FIND_ROOT_PATH="$prefix;$(xcrun --sdk iphonesimulator --show-sdk-path)" -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DPKG_CONFIG_ARGN=--static -DULTRACANVAS_ENABLE_NET=ON -DULTRACANVAS_ENABLE_GL=ON -DCMAKE_BUILD_TYPE=Release
```

```bash
PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$prefix/share/pkgconfig" cmake --build build-ios --target UltraCanvasDemo
```

The iOS branch of `UltraCanvas/CMakeLists.txt` sets these:

- a static core;
- `ULTRACANVAS_IOS`, a public compile definition: what a source tests where
  `__APPLE__` alone would mean macOS;
- UltraNet's plug-ins off; audio and video on (they need nothing from the
  sysroot); UltraNet and GL surfaces off unless asked for
  (`-DULTRACANVAS_ENABLE_NET=ON`, `-DULTRACANVAS_ENABLE_GL=ON`), as they need
  the sysroot's net and gl features (`--with-net`, `--with-gl`).

With UltraNet on, `UltraNetIosCheck` is a target too: a command-line program
the workflow runs in the simulator.

```bash
xcrun simctl spawn booted build-ios/UltraNetIosCheck.app/UltraNetIosCheck
```

`UltraCanvasIosCheck` is an app that plays a video and an MP3, renders
through a GL context when the build has GL, then drives a window of widgets
(`Tests/iOS/UltraCanvasIosUiCheck.mm`): taps, the keyboard's typing,
corrections, compositions and Backspace, a field's keyboard traits, a
trackpad scroll and the document picker, opened and cancelled. It quits with
its verdict as its last line of output. It calls the view's and the
application's entry points as UIKit would; the touches and keys of UIKit's
own gesture and keyboard objects are not simulated.

```bash
xcrun simctl install booted build-ios/UltraCanvasIosCheck.app
```

```bash
xcrun simctl launch --console-pty booted org.ultraos.UltraCanvasIosCheck
```

The root `CMakeLists.txt` builds DemoApp as `UltraCanvasDemo.app` and
UltraFiler as `UltraFiler.app` (`--target UltraFiler`). The demo's `share/`
holds the fonts, icons, images and catalogues the pages read; UltraFiler's
the fonts, icons, app icons and catalogues. UltraFiler opens the app's
container; its `Documents` folder is the one the Files app shows under
*On My iPhone > UltraFiler*, so that is where files reach it. A folder
anywhere else - iCloud Drive, another app's, a server the Files app knows -
is added with *+ Drive > Folder from the Files app...* (the document
picker); it is listed under the tree's *Files app* section and comes back
at every start (`UltraCanvasFolderAccess`, a security-scoped bookmark). Open prompt and
Share by e-mail say that an iOS app cannot start another program, and the
RAM disc is not offered. With `-DBUILD_CHATCUBE=ON`, ChatCube is
`ChatCube.app` (`--target ChatCube`), for iPhone and iPad, with its networks linked in
(`Apps/ChatCube/ios/README.md`). QRreader is `QRreader.app` (`--target
QRreader`, built where the sysroot has zbar): `Apps/QRreader/ios/README.md`.

### Pictures, and files from other apps

A file dialog that names JPEG among what it opens asks first where the
picture is: *Photo library* or *Files*. The library is the system's picker
(`PHPickerViewController`), which runs outside the app: no permission, no
usage string, and the app gets copies of the chosen photos only, a HEIC one
as JPEG. `Apps/QRreader` opens its pictures with it.

An app whose `Info.plist` has `CFBundleDocumentTypes` is offered by the Files
app and others (*Open in*). The scene delegate copies the file into the app's
temporary folder, and `UltraCanvasApplicationBase::SetOpenFilesHandler` gets
its path. `OpenAppSettings` opens the app's page in the Settings app, for a
permission that was refused.

## A device

The same build against the device sysroot and the iphoneos SDK makes an app
for iPhones and iPads; `ios-build.yml` builds it unsigned on every run. To run
it on a device, give the bundle identifiers a prefix your provisioning profile
covers when configuring.

```bash
prefix=$(scripts/ios-bootstrap-sysroot.sh --with-net --with-gl device | tail -n 1)
```

```bash
PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$prefix/share/pkgconfig" cmake -G Ninja -B build-ios-device -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 -DCMAKE_FIND_ROOT_PATH="$prefix;$(xcrun --sdk iphoneos --show-sdk-path)" -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DPKG_CONFIG_ARGN=--static -DULTRACANVAS_ENABLE_NET=ON -DULTRACANVAS_ENABLE_GL=ON -DULTRACANVAS_IOS_BUNDLE_PREFIX=com.example -DCMAKE_BUILD_TYPE=Release
```

```bash
PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$prefix/share/pkgconfig" cmake --build build-ios-device --target UltraCanvasDemo
```

Ninja signs nothing; `scripts/ios-sign-app.sh` does what Xcode would. It
copies the profile in as `embedded.mobileprovision` and signs the bundle
with the entitlements the profile grants, the app's own identifier in place
of a wildcard. It refuses a profile for another bundle identifier and a
simulator binary. The identity is named, or `auto`: the one in the keychain
whose certificate the profile carries. The profile may be a folder of them,
from which the best for the app is taken.

```bash
scripts/ios-sign-app.sh build-ios-device/UltraCanvasDemo.app "Apple Development: Jane Doe (ABCDE12345)" ~/Downloads/Development.mobileprovision
```

```bash
xcrun devicectl device install app --device <device> build-ios-device/UltraCanvasDemo.app
```

For Apple Configurator, an MDM or TestFlight's Transporter, pack the signed
app as an `.ipa`.

```bash
scripts/ios-package-ipa.sh build-ios-device/UltraCanvasDemo.app UltraCanvasDemo.ipa
```

Every app gets its home screen icon after each link (`scripts/ios-app-icon.sh`):
its `media/appicon` picture, fitted into a 1024-point square over white with
no alpha channel (the App Store refuses one), compiled by `actool` into the
bundle's `Assets.car` as Xcode would, with the icon keys merged into
`Info.plist`.

Every app also gets the `Info.plist` keys Xcode writes into what it builds
(`scripts/ios-bundle-keys.sh`): the SDK and Xcode that built it, its
platform, the oldest iOS it runs on. App Store Connect refuses an upload
without them. `-DULTRACANVAS_IOS_BUILD_NUMBER=<n>` sets the build number
(`CFBundleVersion`), which App Store Connect takes once per version; without
it the build number is the version.

Every app bundle carries `packaging/PrivacyInfo.xcprivacy`, the privacy
manifest App Store Connect asks for. It explains the "required reason" APIs
in the binary: file timestamps and the boot-time clock miniaudio's timer
reads. An application that collects data, or uses further such APIs, gives
its own.

## Not yet

- **The pointer, driven:** no CI step can press, hover or scroll with a
  pointer on the simulator, so the iPad pointer has only been compiled.
- **Recording:** the microphone and the camera are wired (the permission,
  the session, the usage strings), but no check records on a simulator,
  which has no camera.
- **Saving FLAC and MP3:** libFLAC and LAME are not in the sysroot, so sound is
  saved as WAV, Ogg Vorbis and Opus only. Both open, and AAC (`.m4a`) through
  AudioToolbox.
- **A run on a device:** CI builds for devices and signs with the
  repository's secrets, but cannot run that build; nothing has been seen on
  an iPhone or iPad yet.
- **The other applications:** DemoApp, UltraFiler, ChatCube and QRreader have
  iOS targets.
  Texter, UltraViewer, UltraPaint and ArtCreator run on Android inside
  MobilePC, which stands on the Android backend's desktop mode; an iOS app
  for any of them is a bundle target and its resources, as UltraFiler's
  (root `CMakeLists.txt`), and `main()` renamed `ultracanvas_app_main`.
- **UltraFiler's folders from the Files app, driven:** *+ Drive > Folder
  from the Files app...* and the bookmarks that bring them back
  (`UltraCanvasFolderAccess`) are compiled, but no CI step can pick a folder
  in the simulator's picker, so they have not been seen working yet. Nor has
  the download of an iCloud file before it is opened, opened with another
  application, copied, moved, drawn as a thumbnail, or shown or browsed to in
  the media viewer (`FolderAccess::Download`, `DownloadNow`): the simulator
  has no iCloud account in CI.
- **The App Store:** the export compliance answer
  (`ITSAppUsesNonExemptEncryption`) is the app owner's: what an app encrypts,
  and with what, is theirs to declare. The x86_64 simulator build has only
  been compiled, never run: the runners are Apple silicon.

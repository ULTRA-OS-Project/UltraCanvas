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
renders through GL there. The workflow runs on a push to `main` and by hand (Actions,
iOS build, Run workflow, on a branch), not on pull requests: a pull request
that changes this directory or its sysroot runs it by hand. What it does not
drive yet: the keyboards, composition and the document picker.

## What is here

| File | Role |
|---|---|
| `UltraCanvasiOSMain.mm` | `main()`: `UIApplicationMain` with the backend's app delegate, on the scene lifecycle (one scene; its configuration comes from the app delegate, and Info.plist only opts in). On launch the app delegate sets `XDG_CONFIG_HOME` / `XDG_DATA_HOME` / `XDG_CACHE_HOME` under the container's `Library/`. When the scene connects, the scene delegate puts the root view controller in its window and, once, schedules the application's `extern "C" int ultracanvas_app_main(int, char**)` with `performSelector:afterDelay:0` — a run-loop timer, so the launch callback returns as iOS requires. The application's existing `main()` is renamed to that, as on Android (`Apps/DemoApp/main.cpp`). The view delivers touches (stable small finger ids) and size changes, the scene delegate the lifecycle. The first finger's mouse events are marked `fromTouch`, so its drag over a scroll view scrolls it and a quick release flings it (the core's `HandleTouchScroll`, as on Android); the trackpad's and the mouse's are not. The view is also the keyboard's editor (`UITextInput`): it is first responder only while a widget holds the caret (`SetiOSKeyboardWanted`). Typed text is committed to the widget at once, as text with no key; Return and backspace arrive as key presses. What an input method is still composing is the view's marked text, which the widget gets as `TextComposition` events when it draws compositions; the candidate window goes at the widget's caret. Lowering the keyboard keeps an open composition as typed. The keyboard's document is the focused widget's text before its caret, in its paragraph (its `IAccessibleText`, else a text field's or text area's own text and caret), then the marked text: what it reads to correct, complete and capitalise. The view keeps its own copy as it sends text and, after each loop turn with input, compares it with the widget's (`RefreshiOSTextContext`), telling the keyboard when they parted. A correction is sent as Backspaces back to the word's start, then the new word and what followed it. The field's kind picks the keyboard - email address, URL, number pad, decimal pad, phone pad, search - and those, like a password field, correct nothing; a password field shows the keyboard no text at all. A hardware keyboard's presses map from their HID usage to `UCKeys`. An iPad's trackpad or mouse presses as indirect-pointer touches (`UIApplicationSupportsIndirectInputEvents`), which become mouse events only, with their button and iPadOS's click count; a hover recognizer moves the pointer with nothing pressed (a Pencil above the screen too), a scroll-only pan recognizer turns two-finger scrolling and the wheel into wheel notches (10 points each, the core's directions), and a `UIPointerInteraction` shows the I-beam over text and hides the pointer for `NoCursor` (`SetiOSPointerCursor`). While a widget edits text, the keys that type, plus Return and backspace, go through the text system, so an input method composes from them too; every other press is a key event. |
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
with Xcode or run on a simulator** - the iOS workflow runs on `main` and by
hand, not on pull requests.

## Building

On a Mac with Xcode:

```bash
prefix=$(scripts/ios-bootstrap-sysroot.sh --with-net --with-gl simulator | tail -n 1)
```

`--with-net` adds OpenSSL, c-ares and curl, for UltraNet, and `--with-gl`
ANGLE, for GL surfaces (a cold build of it takes an hour or more). Without
them, leave `-DULTRACANVAS_ENABLE_NET=ON` and `-DULTRACANVAS_ENABLE_GL=ON` out
of the configure below: both are off on iOS unless asked for.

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

The root `CMakeLists.txt` builds DemoApp only, as `UltraCanvasDemo.app`. Its
`share/` holds the fonts, icons, images and catalogues the pages read.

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
with the entitlements the profile grants. It refuses a profile for another
bundle identifier and a simulator binary.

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
its `media/appicon` picture, fitted into a 1024-point square, compiled by
`actool` into the bundle's `Assets.car` as Xcode would, with the icon keys
merged into `Info.plist`. The App Store wants that picture opaque; an app that
ships there gives its own.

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
- **The audio codecs beyond miniaudio's own** (FLAC, Vorbis, Opus encode,
  AAC through FAAD2 / fdk-aac): not in the sysroot, so those formats are not
  offered. AVFoundation could decode AAC instead.
- **A run on a device:** CI builds for devices but cannot sign or run that
  build; nothing has been seen on an iPhone or iPad yet.
- **The App Store:** an upload (Transporter or `altool`) and the export
  compliance answer (`ITSAppUsesNonExemptEncryption`), which are the app
  owner's: what an app encrypts, and with what, is theirs to declare.

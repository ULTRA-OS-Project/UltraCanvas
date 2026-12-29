# QRreader for Android

The phone form of QRreader (`Docs/QRreader/README.md`, *On a phone*): the
desktop application's code, built as `libQRreader.so`
(`../CMakeLists.txt`), which the framework's activity loads
(`UltraCanvas/OS/Android/README.md`).

## Building

With the sysroot of `scripts/android-bootstrap-sysroot.sh arm64-v8a` (it has
zbar, which reads the codes) and the `cmake` line it prints:

```sh
cmake --build build-android --target QRreader
scripts/android-package-apk.sh --abi arm64-v8a \
    --lib "$(find build-android -name libQRreader.so)" \
    --out QRreader-arm64-v8a.apk --ndk "$ANDROID_NDK_HOME" \
    --manifest Apps/QRreader/android/AndroidManifest.xml \
    --assets Apps/QRreader/android/assets.txt \
    --icon media/appicon/QRreader.png \
    --version-name "$(head -1 Docs/QRreader/CHANGELOG.md | grep -o '\*[0-9][0-9.]*\*' | tr -d '*')"
adb install -r QRreader-arm64-v8a.apk
```

CI does all of this in the `android` job of
`.github/workflows/android-build.yml` and uploads `QRreader-arm64-v8a` (a
phone) and `QRreader-x86_64` (an emulator). Built from `main` they are signed
with the project's key and install over each other; a pull request's are
signed with one made for the run. Each GitHub release carries the phone's as
`QRreader-Android-arm64.apk` (`UltraCanvas/OS/Android/packaging/README.md`,
*Signing*).

## Permissions

`CAMERA`, asked for by *Scan with the camera* and never at start. There is
no `INTERNET` permission - the browser opens the link - so Android itself
keeps the pictures on the phone. A picture comes from the system's own picker
or from the app that hands it over, which need no permission.

## Pictures from other apps

QRreader is offered for pictures by a gallery's *Share* and *Open with*
(`ACTION_SEND`, `ACTION_VIEW`, `image/*`; the intent filters of
`AndroidManifest.xml`). The activity copies the picture into the app's cache
and hands it to `UltraCanvasApplication::SetOpenFilesHandler`.

## On the emulator

`scripts/android-emulator-qrreader.sh APK OUT_DIR` uses the app on the device
`adb` has: the start page, the poster of `Tests/QRreader` opened from the
gallery and shared, its link handed to the system, Android's camera prompt
refused and allowed. The zoom and the light it offers are held against
Android's description of the camera, and tried where the camera has them. It
leaves a screenshot of each step. CI's
`emulator-qrreader` job runs it on `main` and on a pull request labelled
`ci:emulator`, and keeps the screenshots as `android-emulator-qrreader`.

It taps where QRreader says its buttons are
(`QRreaderWindow::LogTestPlaces`, written with the debug log on:
`adb shell setprop debug.ultracanvas.log 1`).

## Known gaps

- A HEIC picture does not open: the Android libvips is built without HEIF.
  The camera of QRreader is not affected.
- The light and the zoom have not been seen working on a phone yet: the
  emulator's camera, which looks at the poster, has offered neither.

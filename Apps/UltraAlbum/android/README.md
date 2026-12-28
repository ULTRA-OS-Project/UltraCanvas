# UltraAlbum for Android

UltraAlbum is a phone's application: Android is where it is meant to run, the
desktop build is for developing it. Its code is one; `libUltraAlbum.so`
(`../CMakeLists.txt`) is what the framework's activity loads
(`UltraCanvas/OS/Android/README.md`). The gallery comes through
`UltraCanvasPhotoLibrary`
(`Docs/UltraCanvas/UltraCanvasPhotoLibrary.md`).

## Building

With the sysroot of `scripts/android-bootstrap-sysroot.sh arm64-v8a` and the
`cmake` line it prints:

```sh
cmake --build build-android --target UltraAlbum
scripts/android-package-apk.sh --abi arm64-v8a \
    --lib "$(find build-android -name libUltraAlbum.so)" \
    --out UltraAlbum-arm64-v8a.apk --ndk "$ANDROID_NDK_HOME" \
    --manifest Apps/UltraAlbum/android/AndroidManifest.xml \
    --assets Apps/UltraAlbum/android/assets.txt \
    --icon media/appicon/UltraAlbum.png \
    --version-name "$(head -1 Docs/UltraAlbum/CHANGELOG.md | grep -o '\*[0-9][0-9.]*\*' | tr -d '*')"
adb install -r UltraAlbum-arm64-v8a.apk
```

CI does all of this in the `android` job of
`.github/workflows/android-build.yml` and uploads `UltraAlbum-arm64-v8a` (a
phone) and `UltraAlbum-x86_64` (an emulator). Built from `main` they are
signed with the project's key and install over each other; a pull request's
are signed with one made for the run. Each GitHub release carries the phone's
as `UltraAlbum-Android-arm64.apk`
(`UltraCanvas/OS/Android/packaging/README.md`, *Signing*).

## Permissions

`READ_MEDIA_IMAGES` and `READ_MEDIA_VIDEO` (Android 13 on),
`READ_MEDIA_VISUAL_USER_SELECTED` (Android 14's "Select photos"; without it
the choice would last one session) and `READ_EXTERNAL_STORAGE` up to Android
12. Asked for by the first page's button, never at start. There is no
`INTERNET` permission, so Android itself keeps the photos on the phone.

## Tried on the emulator

`scripts/android-emulator-ultraalbum.sh APK OUT_DIR` puts pictures into the
gallery of the device `adb` has and goes through the first day: the page that
asks, Android's prompt, the grid and its thumbnails, a photo opened and
closed with the back key, one that arrives meanwhile, and access to chosen
photos only. It needs Android 14 and leaves a screenshot of each step. CI's
`emulator-ultraalbum` job runs it on `main` and on a pull request labelled
`ci:emulator`, and keeps the screenshots as `android-emulator-ultraalbum`.

It taps where UltraAlbum says its button and grid are
(`UltraAlbumWindow::LogTestPlaces`, written with the debug log on:
`adb shell setprop debug.ultracanvas.log 1`).

## Known gaps

- A HEIC photo has its thumbnail (Android makes it) but does not open: the
  Android libvips is built without HEIF.
- A photo opens in the framework's media viewer window; the album's own
  viewer, with swiping from photo to photo, is a later step.
- Selecting has nothing to do with the selection yet: sharing, deleting and
  albums are later steps.

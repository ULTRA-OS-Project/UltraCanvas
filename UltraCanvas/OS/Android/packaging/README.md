# Packaging an UltraCanvas app as an APK

**Status: CI builds an installable demo APK; it has not been run yet.** The
manifest is complete and every attribute in it is load-bearing (each is
annotated with what breaks without it). `vcpkg.json` and
`scripts/android-bootstrap-sysroot.sh` cross-compile cairo, pango, glib,
harfbuzz, fontconfig, freetype, tinyxml2, fmt and libvips (SVG through librsvg) for `arm64-v8a` and
`x86_64`: `.github/workflows/android-build.yml` runs them on every pull request
that touches the Android build, compiles the core library against the result,
links the demo into `libUltraCanvasDemo.so`, the library the manifest here
names (see *The app library* below), and packages it with
`scripts/android-package-apk.sh` (see *Building the APK*). Each run uploads
`UltraCanvasDemo-arm64-v8a` and `UltraCanvasDemo-x86_64`, a debug-signed APK
each, as artifacts. `build.gradle.template` has still never been run.

## Building the sysroot

`vcpkg.json` + `scripts/android-bootstrap-sysroot.sh` implement the route
[`AndroidPortInvestigation.md` §4](../../../../Docs/UltraCanvas/AndroidPortInvestigation.md)
recommends evaluating first — vcpkg's `arm64-android` triplet, chainloading the
NDK's own toolchain — chosen over hand-written meson cross-files because a
declarative dependency list fails in obvious ways (a port exists or it doesn't)
rather than in subtle ones:

```sh
export ANDROID_NDK_HOME=/path/to/android-ndk      # r25 or later
scripts/android-bootstrap-sysroot.sh --with-net   # --with-net is optional
```

Without `VCPKG_ROOT`, the script checks out vcpkg at the commit
`scripts/macos-deps.sh` pins, so Android and macOS build the same library
versions. libvips comes from the macOS overlay port
(`vcpkg-configuration.json`), which adds the GIF and Netpbm loaders vcpkg's
own port leaves out.

The sysroot goes to `~/.cache/ultracanvas/android-sysroot` unless
`UC_ANDROID_SYSROOT` names another directory. It must be outside the source
tree: the core library exports the sysroot's lib directory, and CMake refuses
to export one from inside the source tree.

The script prints the exact `cmake` invocation to use afterwards. It uses the
NDK's toolchain file, and sets the `PKG_CONFIG_LIBDIR` that stops pkg-config
falling back to the host's `/usr/lib/pkgconfig` and silently linking desktop
libraries into an Android build.

**What CI covers:** `arm64-v8a`, without `--with-net`. The other ABIs and the
`net` feature (OpenSSL, c-ares, curl) have not been run yet. The likely
failure there is a port that has no support for that triplet.

## The app library

An Android app is a shared library that `NativeActivity` loads, not a program.
DemoApp shows the shape every app takes:

- **Its `main()` becomes `ultracanvas_app_main()` on Android**
  (`Apps/DemoApp/main.cpp`, under `#ifdef __ANDROID__`). The framework's
  `android_main()` calls it once the sandbox is set up, the assets are
  unpacked and the first surface exists. Code guarded by `#ifdef __linux__`
  for X11 must say `!defined(__ANDROID__)` as well: bionic defines
  `__linux__`.
- **CMake builds it with `add_library(... SHARED)`** where the desktop uses
  `add_executable`; the root `CMakeLists.txt` does this for `UltraCanvasDemo`,
  giving `libUltraCanvasDemo.so`. The manifest's `android.app.lib_name` is that
  name without `lib` and `.so`.
- **Nothing else is needed for the entry points.** The core is a static
  archive, and the functions called into the library from outside it —
  `ANativeActivity_onCreate`, and the `Java_*` functions behind
  `UltraCanvasActivity`'s native methods — are referenced by nothing in the
  app, so a plain link would leave them out. The core's link interface carries
  a `-u` for each (`UltraCanvas/CMakeLists.txt`, read from
  `OS/Android/*.cpp` at configure time), so any app linking it gets them, and
  CI checks the demo library exports every one.

## Building the APK

`scripts/android-package-apk.sh` makes the APK from an app library with the
SDK's build tools alone, no Gradle:

```sh
scripts/android-package-apk.sh --abi x86_64 \
    --lib build-android/lib/libUltraCanvasDemo.so \
    --out UltraCanvasDemo-x86_64.apk --ndk "$ANDROID_NDK_HOME"
```

1. `UltraCanvasActivity.java` is compiled against `android.jar` and turned
   into `classes.dex` (`javac`, `d8`).
2. The launcher icon the manifest names (`@mipmap/ic_launcher`) is made from
   `media/appicon/Demo.png` (`--icon` picks another) at the five launcher
   densities, 48 to 192 px, each square with the image centred on
   transparency, so a non-square icon is not stretched (ImageMagick, then
   `aapt2 compile`).
3. `aapt2 link` writes the manifest here, with `minSdk 28` and
   `targetSdk 34`, the icon and the assets.
4. The library goes in stripped (the NDK's Release build keeps its debug
   information) and stored, under `lib/<abi>/`, with every shared library it
   needs that a device lacks: its `NEEDED` entries are read, an API 28 system
   library is left to the device, one the NDK ships (`libc++_shared.so`) is
   copied in, and anything else stops the packaging. Without
   `libc++_shared.so` the activity cannot even load the app.
5. `zipalign` puts the library on a page boundary, and `apksigner` signs: with
   the project's key where the environment has it, otherwise with one made for
   the run (*Signing*, below). The script then verifies the signature and prints what a device
   reads from the package.

The assets are the set the demo's WebAssembly page preloads (about 53 MB):
the media its pages show, without the largest 3D samples and the audio and
video ones, plus `Docs/` and the demo's own sources for its source viewer.
The script lists them; another app passes its own with `--assets LIST` (a
file of repository paths, one a line) and its own manifest with
`--manifest XML`. ChatCube is the second app packaged this way
(`Apps/ChatCube/android/`: its manifest, its asset list, and the
`chatcube` job of the workflow, on a sysroot built with
`--with-chatcube`).

Install one with `adb install UltraCanvasDemo-x86_64.apk` on an x86_64
emulator, or the `arm64-v8a` one on a phone. CI does the first on every run:
`scripts/android-emulator-smoke.sh APK OUT_DIR` installs and starts it on
whatever device `adb` sees and passes only when the app presents a first frame
with something drawn in it - run it against a local emulator for the same
check, with the screenshot and logcat left in `OUT_DIR`.

## What already works without packaging

Everything in `OS/Android/` is compiled in CI against the real NDK
(`scripts/android-syntax-check.sh`), and the Java against `android.jar`
(`scripts/android-java-check.sh`). So the code is type-checked continuously —
but **none of it has run on a device** yet: CI builds the APK, and nothing
has installed it.
Treat every runtime behaviour described in the backend README as designed and
reviewed, not as observed.

## Which ABI to build first

`build.gradle.template` says `abiFilters 'arm64-v8a'`, which is what ships —
but it is the wrong ABI to *start* with, because nothing on an x86_64 Linux
desktop can run it without a translation layer or whole-CPU emulation. Build
`x86_64` first (`scripts/android-bootstrap-sysroot.sh x86_64`, already wired to
vcpkg's `x64-android` triplet), get the APK running on an emulator, then add
arm64. See
[`AndroidOnLinuxInvestigation.md`](../../../../Docs/UltraCanvas/AndroidOnLinuxInvestigation.md).

## Layout a Gradle project needs

```
your-app/
  settings.gradle
  app/
    build.gradle              <- from build.gradle.template
    src/main/
      AndroidManifest.xml     <- from AndroidManifest.xml here
      assets/                 <- media/, Docs/, app resources (see below)
      jniLibs/arm64-v8a/      <- the cross-compiled dependency .so files
```

## Assets

The desktop builds `copy_assets` next to the executable and every loader
`fopen`s those paths. An APK has no such filesystem, so anything the app loads
at runtime goes in `src/main/assets/`, and the backend unpacks it to
`$HOME/share` on the first launch after an install or update
(`UltraCanvasAndroidAssets.cpp`) — which is exactly where `SetResourcesDir`'s
Android arm points, so path-based loading keeps working unchanged.

Keep `assets/` small: everything there is copied into the app's private storage
on first launch, so it costs install size **and** disk.

## Signing

Android installs an update only over an app signed with the same key; over any
other it refuses, and the user has to uninstall first, which deletes the app's
data. So every APK built from `main` is signed with one key, the project's.

| Repository secret | What |
|---|---|
| `ANDROID_KEYSTORE` | the key and its certificate: a PKCS#12 file with that one key, base64 |
| `ANDROID_KEYSTORE_PASSWORD` | the password of that file |

`scripts/android-make-signing-key.sh` makes the key and says how to store the
two; beside them it writes the certificate and its fingerprint, which are
public. It is run once, by whoever keeps the key, on their own computer; it needs
only `openssl` (Git Bash has it on Windows). **Keep a copy of the folder it
writes:** GitHub does not give a secret back, and without the key no installed
app can be updated again.

Who signs with what:

| Build | Key |
|---|---|
| `main` (a push, the weekly run, a release) | the project's |
| a pull request, a branch, your own computer | one made for that run: a test install |
| `main` while the secrets are not set | one made for that run, and releases carry no APK |

A pull request never gets the key: its code has not been accepted yet, and an
APK it signed would install over the real app.

### On the GitHub release

When `build.yml` has made a version's release it starts `android-build.yml`
with `release` ticked. That run builds the phone's applications from the same
commit and attaches them, some twenty minutes after the release appears:

| File | App | Package name |
|---|---|---|
| `UltraAlbum-Android-arm64.apk` | UltraAlbum | `org.ultraos.ultraalbum` |
| `ChatCube-Android-arm64.apk` | ChatCube | `org.ultraos.chatcube` |
| `MobilePC-Android-arm64.apk` | MobilePC | `org.ultraos.mobilepc` |
| `QRreader-Android-arm64.apk` | QRreader | `org.ultraos.qrreader` |

`https://github.com/ULTRA-OS-Project/UltraCanvas/releases/latest/download/<file>`
is always the newest release's. For a release that has none, use
*Run workflow* on the Android build: branch `main`, `release` ticked, `sha`
the full id of the version's commit ("Changelog: x.y.z"). A commit from before
the project had a key is refused: its packaging script would sign with a key
of its own.

### Registering an app with Google

Google ties an app's package name and signing key to a verified developer
([developer verification](https://developer.android.com/developer-verification/guides)).
As its pages stood on 2026-12-27:

- **Since 2026-09-30**, in Brazil, Indonesia, Singapore and Thailand, it is
  enforced for apps from seven app stores (Google Play, Samsung's, Xiaomi's
  and others). An APK downloaded from a website is
  [not covered yet](https://developer.android.com/developer-verification/guides/faq).
- **In 2027** it is to cover every app on Android phones with Google's
  services, worldwide; no day is given. An unregistered app then installs only
  through `adb` or after a one-time setup in the phone's developer options
  that includes a day's wait.

Two kinds of account at the
[Android Developer Console](https://android.google.com/developerconsole):

| | Full | Limited |
|---|---|---|
| Reach | any number of phones | 50 phones, each approved by its owner |
| Cost | $25 | free |
| A person needs | photo ID, proof of address | a Google account with 2-step verification and a payments profile |
| An organisation needs | also a D-U-N-S number (free, up to 28 days), a website verified in Google Search Console, its registration papers | - |

A download from a public release needs the full one. A limited account can
become a full one later, not the other way round.

Then, for each package name in the table above:

1. In the console, *Packages*, register the package name.
2. *Add key*: the SHA-256 fingerprint of the signing key, in the
   `fingerprint.txt` that `scripts/android-make-signing-key.sh` wrote. Google's
   own example has it in small letters without colons; try that form if the
   console refuses the other.
3. If Google knows the name already, it asks for proof: an APK signed with the
   key, holding a text it shows. Save that text as
   `adi-registration.properties` beside the app's `AndroidManifest.xml`
   (`Apps/<App>/android/`) and merge it. The packaging script puts it into the
   APK's `assets/`, where Google looks for it; upload the APK of the next
   build of `main`. The text is not secret: every APK carries it.

Register before an app is widely installed: while no key of a name is on 50
phones, the first one registered gets the name.

### Compared with the desktop

`apksigner` replaces the desktop `SignUltraDemo.ps1` / `package-*.sh`
machinery. Note that `package-linux.sh`'s "exclude host-provided libraries"
logic **inverts** here: on Android nothing is host-provided, so every
dependency ships inside the APK.

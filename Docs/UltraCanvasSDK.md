# The UltraCanvas SDK

**Version:** 1.5.0
**Last Modified:** 2026-12-29
**Author:** UltraCanvas Framework

The SDK is the framework **already built and installed**, zipped up: the
headers, the libraries, the file-format plug-ins and the CMake package that
`find_package(UltraCanvas)` reads. It exists so that an application outside
this repository can be built without first compiling the framework, and so
that UltraCanvasStart can set a machine up by unpacking one folder instead of
running a forty-minute build.

CI produces it on every pull request and every push to `main`, one per
platform leg built (a pull request builds macOS only with the `ci:macos`
label), as a workflow artifact, and every release build of `main`
attaches the same archives to a GitHub release. Linux x86_64 and arm64 and
Windows x86_64 are in every release; macOS arm64 is built in a run of its own
that starts when the others are out, so it joins the release some hours
later. It is built for the newest version alone: a version that a newer one
follows before its macOS build has started has none, nor has one whose macOS
build failed; Windows arm64
is in a release dispatched by the changelog fold (nearly all of them - not one
made by a plain push to `main`); macOS x86_64 (Intel) only when a release is
dispatched with the Build workflow's `intel` input, or added to a release
afterwards by a Build dispatch with `release` and `macos-intel` set (that
row alone, its archives put beside the others), so most releases do not
carry it:

| Artifact | Contents |
|---|---|
| `UltraCanvas-SDK-Linux-<version>-x86_64`, `-arm64` | shared core, Ubuntu 22.04 ABI, with the vendored `libcurl.so.4` and the run-time libraries a 22.04 machine set up by UltraCanvasStart lacks, all beside the core in `lib/`, and GStreamer's audio and video codecs in `lib/gstreamer-1.0/` |
| `UltraCanvas-SDK-MacOS-<version>-arm64`, `-x86_64` | shared core (`lib/libUltraCanvas.dylib`), built against the vcpkg libraries CI makes for the oldest supported macOS, with those libraries' development files in `deps/` |
| `UltraCanvas-SDK-Windows-<version>-x86_64`, `-arm64` | shared core (`bin/libUltraCanvas.dll`), MSYS2 CLANG64 / CLANGARM64, with the MSYS2 packages' development files and DLLs in `deps/` |

Each is the result of `cmake --install build --prefix <sdk>` for that leg,
plus a copy of this page, the licenses and the `PackageConsumer` example,
as a `.tar.xz` on Linux, a `.tar.gz` on macOS and a `.zip` on Windows. The
version in the name is the framework's, from the first line of
`Docs/UltraCanvas/CHANGELOG.md`.

**Where to get one.** Every release is on the UltraOS server, with a
`SHA256SUMS` beside the release's archives:

```
https://start.ultraos.eu/pub/<version>/<archive>
https://start.ultraos.eu/pub/<version>/SHA256SUMS
https://start.ultraos.eu/pub/LATEST
https://start.ultraos.eu/pub/LATEST-<OS>-<arch>
https://start.ultraos.eu/pub/0.9.465/UltraCanvas-SDK-Windows-0.9.465-x86_64.zip
```

`LATEST` is one line, the newest version on the server. The upload writes
it once that version's files are all in place, and never moves it back to
an older version; UltraCanvasStart reads it to offer a newer SDK
(`Apps/UltraCanvasStart/README.md`, *Updating the SDK*). `LATEST-<OS>-<arch>`
(`LATEST-MacOS-arm64`) is the same for one platform: the newest version with
an archive for it, which UltraCanvasStart offers while the newest of all has
none.

The `publish-sdk-website` job of `.github/workflows/build.yml` uploads them
there over SFTP, into `<ULTRAOS_SFTP_DIR>/<version>/`, which the web server
serves as `https://start.ultraos.eu/pub/` (`scripts/upload-sdk-website.sh`).
It runs once the GitHub release below has them. It uploads nothing until `ULTRAOS_SFTP_HOST`
is set, as a repository variable or a secret; the script's head lists the
other settings. The *SDK website check* workflow
(`.github/workflows/sdk-website-check.yml`, *Run workflow* in the Actions tab)
tests those settings without a release: it logs in, writes, renames and
removes a probe file in the directory. Run with a version in its `latest`
input, it sets `LATEST` (and that of each platform the version has an
archive for) to that version instead, after checking that the
version's `SHA256SUMS` is there. Each version of `main` also has a GitHub release tagged
`v<version>` (the `publish-sdk` job of `.github/workflows/build.yml` creates
it from the release build that `changelog-fold.yml` dispatches, with the
version's changelog section as its notes), and the archives are its assets:

```
https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/v<version>/<archive>
```

Only the newest five versions, and the newest two that begin a series
(`x.y.0`), keep their release there, and the newest that has macOS archives
when none of those does; `.github/workflows/release-prune.yml` deletes the
others every six hours. For an address that has to last, use the website's.

UltraCanvasStart's Framework step names the archive for the platform and
architecture it runs on and the version it was built from. *Download* fetches
it from `https://start.ultraos.eu/pub/` into a folder you pick, checks it
against the version's `SHA256SUMS` and unpacks it there; *Unpack...* does the
same for an archive downloaded by hand (`Apps/UltraCanvasStart/engine/StartSdk.h`,
`DownloadSdk`). UltraCanvasStart itself is on the same release, on its own, as
`UltraCanvasStart-<OS>-<version>-<arch>` (a `.tar.xz` on Linux, a `.zip` on
Windows, a signed and notarized `.dmg` on macOS): the application, the
libraries it loads and nothing else, for a computer that has neither the
toolchain nor a clone yet (`Apps/UltraCanvasStart/README.md`). The suite's
Windows installer, `UltraCanvas-Setup-Windows-<version>-<arch>.exe`, is there
as well, for people who want the applications (`Docs/GettingStarted.md`). The workflow
artifacts (seven days, a signed-in browser) remain for pull-request builds,
and for the minutes between a merge and the end of its release build.

## Layout

```
UltraCanvas-SDK-<platform>-<version>-<arch>/
  include/ultracanvas/          the headers, as a mirror of the source layout
    include/                    the public headers - this is the include path
    Plugins/                    the chart, diagram and document headers
    libspecific/  OS/           reached only through "../" from the public headers
  include/ultracanvas/plugins/  the format plug-ins' public headers
  lib/                          libUltraCanvas, the module archives, the plug-ins
  lib/gstreamer-1.0/            Linux: GStreamer's plug-ins, every audio and video codec, with their libraries
  bin/                          on Windows: libUltraCanvas.dll (the import library is in lib/)
  deps/                         Windows and macOS: the libraries the framework uses
    include/                    cairo, pango, harfbuzz, freetype, glib, libvips, tinyxml2, ... headers
    lib/                        import libraries (.dll.a) or dylibs, static archives, lib/pkgconfig/*.pc, lib/cmake/*
    bin/                        Windows: the DLLs the core and those libraries need at run time
  lib/cmake/UltraCanvas/        UltraCanvasConfig.cmake and the exported targets
  lib/cmake/VirtualFS/          VirtualFS, found through its own package
  lib/ultracanvas/              the UltraCanvasAllFormats registrar's objects
  examples/PackageConsumer/     the two-file application that uses all of it
  licenses/FFmpeg/              Linux: FFmpeg's licence, where its source is and how it was built
  README.md  LICENSE  THIRD_PARTY_LICENSES.md
```

## Using it

```bash
tar xf UltraCanvas-SDK-Linux-0.9.142-x86_64.tar.xz   # .tar.gz on macOS, unzip on Windows
cmake -S MyApp -B build -DCMAKE_PREFIX_PATH=$PWD/UltraCanvas-SDK-Linux-0.9.142-x86_64
cmake --build build
```

and in `MyApp/CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.16)
project(MyApp LANGUAGES CXX)
find_package(UltraCanvas CONFIG REQUIRED)
add_executable(MyApp main.cpp)
target_link_libraries(MyApp PRIVATE UltraCanvas::UltraCanvas
                                    ${ULTRACANVAS_PLUGIN_TARGETS}
                                    UltraCanvas::UltraCanvasAllFormats)
```

`examples/PackageConsumer` inside the SDK is exactly this, with a `main.cpp`
that opens a window and registers the formats. Copy it, rename it, start
there. The imported targets and variables the package provides are listed at
the top of `UltraCanvasConfig.cmake`.

The core is a shared library on every platform, and the modules (UltraNet,
UltraDatabase, UltraCrypt, UltraVault, UltraMessage, VirtualFS, ...) are
inside it: `UltraCanvas::UltraDatabase` and the other module targets resolve
to the core, which exports their whole API, so an application links nothing
else. On Linux the shared core sits in `lib/` with the libraries it needs
beside it. CMake gives a build-tree executable a run path to that directory,
and the core finds the rest through its own `$ORIGIN` runpath, so the
application starts without `LD_LIBRARY_PATH`. For a package, copy the `.so`
files beside the executable the way `package-linux.sh` does, and the
`gstreamer-1.0` folder with them (below, *Codecs*). On macOS it is
`lib/libUltraCanvas.dylib` with an `@rpath` install name: the application
needs a run path to that directory (CMake writes one into a build-tree
executable), or the dylib copied beside it the way `package-macos.sh` does
into the suite's `Frameworks/`. On Windows the core is
`bin/libUltraCanvas.dll`: put that directory on `PATH`, or copy the DLL beside
the executable, which is what `package-win.sh` does for a release.

## What the SDK does not replace

The SDK saves building the framework. It does not carry a compiler, CMake or
pkg-config: the host still needs, from [`GettingStarted.md`](GettingStarted.md)
step 1, a C++20 compiler, CMake ≥ 3.16 and pkg-config - on Windows that is
MSYS2's CLANG64 (or CLANGARM64) toolchain, which the SDK's headers and import
libraries are built for.

The **development files of the libraries the framework uses** are a platform
matter. The public headers include `<cairo/cairo.h>`, `<glib.h>` and
`<vips/vips8>`, and the installed package re-finds cairo, pango, freetype,
glib, tinyxml2 and libvips through pkg-config:

- **Windows and macOS SDKs carry them**, in `deps/`: `scripts/sdk-bundle-deps.sh`
  follows the pkg-config closure of those modules (plus fontconfig, fmt,
  libcurl and zlib where the build used the system ones). A package the
  closure reaches through `Requires` - one a consumer includes and links -
  comes whole: headers, import libraries or dylibs, `.pc` and CMake config
  files. A package reached only through `Requires.private` contributes its
  `.pc` files alone, because pkg-config refuses a module whose private
  requirement it cannot find, while nothing of such a package is included or
  linked by a shared build. A static archive is left out where the same
  library exists as a DLL or dylib beside it. The DLLs the core needs at run
  time are walked from its import table on Windows, private packages'
  included, so `deps/bin` runs the result. The `.pc` files are
  relocatable (`prefix=${pcfiledir}/../..`), and `UltraCanvasConfig.cmake`
  puts `deps/` first on `CMAKE_PREFIX_PATH`, which is all FindPkgConfig and
  `find_dependency()` need. A consumer therefore builds with no MSYS2 or
  Homebrew packages installed; CI proves it by building `PackageConsumer`
  with `PKG_CONFIG_LIBDIR` pointed at an empty directory. The libraries
  macOS itself provides (zlib, expat, libxml2, libarchive, libcurl) come
  as Homebrew's stub `.pc` files pointing at the system SDK. On macOS the
  bundled dylibs carry `@rpath` install names and the package links consumers
  with an rpath to `deps/lib`, so the application runs on a Mac without
  Homebrew; `package-macos.sh` still re-bundles them into the app for a
  release. On Windows put `deps/bin` on `PATH` to run, or copy the DLLs beside
  the executable as `package-win.sh` does. `ULTRACANVAS_DEPS_DIR` names the
  directory, or is empty.
- **The Linux SDK does not**: the distribution's `-dev` packages are the
  right source there (Ubuntu 22.04's for the SDK's ABI), as step 1 lists them,
  and UltraCanvasStart installs. Only the ones an application compiles
  against are needed:
  - **The link line.** The core links a long list of libraries of its own:
    FLAC, GStreamer, Vorbis, zbar, GTK, MuPDF and more. It is a shared
    library, so those are inside it or loaded with it at run time, and an
    application does not link them. `UltraCanvasConfig.cmake` keeps on the
    application's link line only the libraries the public headers include,
    which it finds through pkg-config (cairo, pango, glib, freetype,
    harfbuzz, tinyxml2, libvips). It also keeps the imported targets, and
    says in the configure output how many it left out. It also leaves out a
    build-machine path the consuming machine does not have, such as
    `/usr/lib/libmupdf.a`, which CI builds from source, and lists it.
    VirtualFS is folded into the core too, so `VirtualFS::VirtualFS` gives
    way to a target with only its headers and definitions.
  - **The static plug-ins.** The plug-ins are static archives, compiled into
    the application, so the libraries they name are the application's. The
    CDR plug-in's are librevenge, lcms2 and ICU; the OCR plug-in's are
    Tesseract, Leptonica and libarchive. UltraCanvasStart installs their
    `-dev` packages on Linux when the SDK is chosen.
  - **Run time.** The core's run-time libraries that such a machine does not
    have are in the SDK's `lib/`, beside the core: libmp3lame, the FFmpeg
    libraries, GStreamer, MuPDF's libraries and the rest. They are not
    development files, so nothing links against them. The core and each of
    them carry an `$ORIGIN` runpath, so the loader finds them beside the
    file that needs them.
  - **Codecs.** M4A, video and the other formats GStreamer reads go through its
    plug-ins, which are opened by name and load only into a GStreamer of their
    own version or a newer one. The SDK brings the ones that fit its GStreamer
    in `lib/gstreamer-1.0/`, with the libraries only they need, and the core
    finds that folder beside itself: nothing to install, no variable to set. In
    your package it stays beside `libUltraCanvas.so`. An application that plays
    nothing leaves the folder out: then `.m4a` opens only where the system has
    fitting plug-ins of its own
    ([`UltraCanvasAudio.md`](UltraCanvas/UltraCanvasAudio.md), *GStreamer in the
    Linux packages*).
  - **FFmpeg.** The SDK's FFmpeg is built by `scripts/ffmpeg-lgpl.sh` without its
    GPL parts, so it is under the LGPL. Ubuntu's build, which the UltraCanvas
    packages have, is under the GPL. This one reads the same formats; it has no
    x264, x265 or Xvid, so it writes no H.264 or H.265, which nothing in the core
    does. `licenses/FFmpeg/` has the licence, the source and the build options:
    ship that folder with the libraries.
  - **Other licences to know before you sell an application.** The core also
    contains MuPDF, for PDF files, under the AGPL 3. It loads Poppler, under the
    GPL, and Ubuntu's libvips, which links GPL libraries. So FFmpeg alone does not
    settle it: a program distributed with this core as it is has to meet those
    terms, or use a core built without them. `THIRD_PARTY_LICENSES.md`, *Libraries
    the packages carry*, has the list.
  - **How CI decides and tests this.** The `sdk-linux` job of
    `.github/workflows/build.yml` runs `scripts/sdk-linux-clean-consumer.sh`
    in a clean `ubuntu:22.04` container, which has a desktop's libraries and
    nothing else:
    1. It runs the standalone UltraCanvasStart's install command, and
       `--check` must then find nothing missing.
    2. It adds to the SDK what the core still cannot load, from
       UltraCanvasStart's own `lib/`. A library the machine has in a version
       too old for the core counts as missing. Out of `lib/gstreamer-1.0/` it
       takes the libraries the machine has. It stops when a GPL build of FFmpeg
       is in the SDK.
    3. It builds UltraCanvasStart's skeleton with the Build step's two
       commands, and builds and runs `PackageConsumer`.
    4. It builds `Tests/AudioDecodeTest.cpp` against the SDK, which opens a
       sound file of every format with the SDK's codecs.

    The SDK the release publishes is the one that job packed.

## Compatibility

An SDK is built on one platform leg and is for that platform and architecture
only. The Linux SDK is for Ubuntu 22.04 and the distributions built on it
(Linux Mint 21, Pop!_OS 22.04): it links that release's libraries by their
versions - ICU 70, fmt 8, tinyxml2 9, dav1d 5, OpenLDAP 2.5. On another
release, newer or older, an application most likely does not link or does not
start; on Ubuntu 24.04 neither works. Build the framework from a clone there.
UltraCanvasStart says so before it downloads the SDK. The Windows SDK's DLL expects the MSYS2 runtime
DLLs it was built against (`libc++.dll`, cairo, pango, vips and the rest) on
`PATH`, as any MSYS2-built program does. The macOS SDK's core is a shared
`libUltraCanvas.dylib` too: the libraries it was built against are in `deps/lib`
with `@rpath` install names, so it needs no Homebrew at run time, only the run
path to `lib/` and `deps/lib` that the package gives a build-tree executable
(see *Using it*).

The package version in `UltraCanvasConfigVersion.cmake` is the framework's,
with `SameMajorVersion` compatibility, so `find_package(UltraCanvas 0.9)`
accepts any 0.x SDK.

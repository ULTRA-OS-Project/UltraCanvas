# macOS dependency libraries

The libraries the macOS apps link and `package-macos.sh` bundles into the
suite's shared `Frameworks/` — cairo, pango, glib, libvips, tesseract, MuPDF,
the audio codecs and the rest — built from source with
[vcpkg](https://vcpkg.io) for the **oldest macOS the apps support: 14.0
(Sonoma)**, on Apple Silicon and Intel alike.

## Why not Homebrew

A Mach-O binary records the oldest macOS it runs on, and dyld refuses to load
one built for a newer macOS than the running system - the app, or any library
it pulls in. Homebrew builds each bottle for the macOS of the machine that
built it, so apps bundling Homebrew's libraries started only on the build
machine's macOS and newer: macOS 26 for the arm64 build once GitHub moved
`macos-latest` there in July 2026. Homebrew cannot do better any more: 7.0
(September 2026) builds no bottles for macOS 14 or for Intel at all, and
GitHub retires its macOS 14 runner in November 2026. vcpkg builds every
library here for the deployment target in the triplets instead.

Homebrew still provides the build tools (`cmake`, `pkg-config`, `ccache`,
autotools, `nasm`), and remains the easy way to build locally - those apps run
on the macOS they were built on and newer.

It is also where most users get **GnuPG**, which UltraMail's OpenPGP runs as
programs (`gpg`, `gpg-agent`): the bundle carries GPGME (built here, with
libassuan and libgpg-error) but no GnuPG, which stays the user's own
(`brew install gnupg pinentry-mac`, or GPG Suite). UltraMail looks for it in
`/opt/homebrew/bin`, `/usr/local/bin`, `/usr/local/MacGPG2/bin` and
`/opt/local/bin`, since an app started from the Finder has none of them on its
`PATH`.

## What is here

| Path | Contents |
|---|---|
| `vcpkg.json` | The libraries, with the features the apps rely on (libvips' file formats, harfbuzz's CoreText shaper, ...) |
| `vcpkg-configuration.json` | Points vcpkg at the overlays below; no registry, so the ports are those of the pinned vcpkg commit |
| `triplets/` | `arm64-osx-ultracanvas` and `x64-osx-ultracanvas`: shared libraries, release only, `VCPKG_OSX_DEPLOYMENT_TARGET 14.0` |
| `ports/libvips` | vcpkg's port with the features it lacks (FITS, MAT, OpenEXR, JPEG 2000, JPEG XL, HEIF / AVIF, RAW, FFTW, highway, dzsave archives, and the built-in GIF/PPM/Radiance/Analyze loaders, which vcpkg's portfile turns off unless named) |
| `ports/mupdf` | MuPDF, not in vcpkg: a shared libmupdf against vcpkg's freetype, harfbuzz and friends, as Homebrew built it, with its lcms2mt fork's `cms*` symbols kept out of the library's exports. Without libcrypto (PDF signatures, which the apps do not use), and with pkg-config confined to vcpkg's prefix, so it never links a library of the build machine's Homebrew |
| `ports/zbar` | zbar, not in vcpkg: the library only. The Android and iOS sysroots build it from here as well |
| `ports/pango` | vcpkg's port with Objective-C named among the build's languages on macOS: pango's CoreText backend needs the compiler, and in a cross build (the x86_64 libraries on Apple silicon) meson takes it only from what the port names |
| `ports/libmariadb` | vcpkg's port with every way to sign in built into the library - MySQL 8's `caching_sha2_password` and MariaDB's PARSEC among them - where vcpkg makes files of them that an app would not find. Kerberos (GSSAPI) is left out |
| `ports/librevenge` | librevenge, not in vcpkg: needed by the vendored libcdr (CorelDRAW plug-in) |

The ports that start from vcpkg's own (libvips, pango, libmariadb) and its
patches are vcpkg's, MIT License, Copyright (c) Microsoft Corporation.

The vcpkg commit is pinned in `scripts/macos-deps.sh` (`VCPKG_COMMIT`); every
library's version is the one at that commit.

## Building

```bash
brew install cmake pkg-config ccache autoconf autoconf-archive automake libtool nasm
prefix=$(scripts/macos-deps.sh)          # builds for this Mac's architecture
cmake -B build -DULTRACANVAS_MACOS_DEPS_PREFIX="$prefix" ...
cmake --build build
UC_MACOS_DEPS_PREFIX="$prefix" MACOSX_DEPLOYMENT_TARGET=14.0 ./package-macos.sh --no-sign
```

### The Intel build on an Apple silicon Mac

An Apple silicon Mac builds the x86_64 suite as well; CI's Intel row is built
this way, because GitHub's Intel runners end in 2027 and Homebrew has no
bottles for them. Apple's compilers build either architecture and Rosetta
runs the result, so the build is told the architecture and otherwise runs as
on an Intel Mac:

```bash
export UC_MACOS_ARCH=x86_64                  # macos-deps.sh: the x64 triplet; package-macos.sh: the names
prefix=$(scripts/macos-deps.sh)
export CMAKE_APPLE_SILICON_PROCESSOR=x86_64  # CMake: an Intel Mac, in every project of the build
rustup target add x86_64-apple-darwin        # the Vectorizer and Matrix crates
cmake -B build-x86_64 -DULTRACANVAS_MACOS_DEPS_PREFIX="$prefix" ...
cmake --build build-x86_64
UC_MACOS_DEPS_PREFIX="$prefix" MACOSX_DEPLOYMENT_TARGET=14.0 ./package-macos.sh --build-dir build-x86_64 --no-sign
```

`scripts/macos-deps.sh` builds the libraries with the `x64-osx-ultracanvas`
triplet and the tools some ports build for themselves for the Mac it runs on;
`cmake/UltraCanvasRust.cmake` names cargo's target; `package-macos.sh`
refuses to name an image for an architecture its binaries are not built for.
Rosetta must be installed (`softwareupdate --install-rosetta`).

The libraries install into `~/.cache/ultracanvas/vcpkg-installed/<triplet>`
(`UC_DEPS_INSTALL_ROOT` moves it), and the script prints that prefix. It must
lie outside the checkout and the build directory: the UltraCanvas package
exports the prefix's `lib` directory, and CMake refuses to export a link
directory from the source or build tree. The script refuses such a root, and so
does `cmake/UltraCanvasMacOSDeps.cmake`.

The first build compiles every library and takes an hour or more; vcpkg's
binary cache (`~/.cache/vcpkg/archives` locally, `.vcpkg/binary-cache` in CI,
restored and saved between runs) makes later ones take a minute or two.
CI also keeps every library's source in vcpkg's asset cache
(`X_VCPKG_ASSET_SOURCES`, `.vcpkg/asset-cache`): a run that has to rebuild a
library builds it from that copy, so its home site being down - as
download.gnome.org was for glib on 2026-10-08 - no longer fails the build.
`UC_VCPKG_ONLY_DOWNLOADS=1 scripts/macos-deps.sh` fetches the sources without
building anything, which is how CI fills it; it fails and names the libraries
when a source is missing, so an incomplete cache is never kept.
Three libraries have one address only, `gitlab.freedesktop.org`, which refuses
build machines from time to time: pixman, freetype and fontconfig.
`scripts/macos-deps.sh` runs `scripts/vcpkg_seed_gnu_sources.py` before vcpkg,
which fetches them from GitHub - the same file byte for byte, or it is not
used, since the port's SHA512 decides - and the GNU archives from other GNU
mirrors when their own servers fail. vcpkg asks the original address for what
is still missing.
The iOS build (`ios-build.yml`) reads the same copy: its libraries come from
the same vcpkg commit.
Fetching vcpkg itself (the pinned commit, then the tool its bootstrap
downloads) is tried up to four times, 15, 30 and 60 seconds apart
(`UC_NET_ATTEMPTS`, `UC_NET_RETRY_DELAY`), so one moment of a runner's DNS
being down does not fail the row.
`cmake/UltraCanvasMacOSDeps.cmake` is what makes CMake use the prefix instead
of `brew --prefix`; `package-macos.sh` bundles from it and checks that every
binary in the suite runs on `MACOSX_DEPLOYMENT_TARGET`.

## Changing things

- **A new library** the apps link: add it to `vcpkg.json` (with the features
  the code needs). If vcpkg has no port, add one under `ports/` and say why in
  its portfile. Record the library in `Docs/Dependencies.md`,
  `master_dependencies.yaml` and `THIRD_PARTY_LICENSES.md` as for any new
  dependency.
- **The oldest macOS**: change `VCPKG_OSX_DEPLOYMENT_TARGET` in both triplets
  and `MACOSX_DEPLOYMENT_TARGET` in `.github/workflows/build.yml` together -
  `scripts/macos-deps.sh` refuses to run when they disagree.
- **Newer library versions**: move `VCPKG_COMMIT`, and check whether vcpkg now
  has what the overlays add (drop the overlay when it does).

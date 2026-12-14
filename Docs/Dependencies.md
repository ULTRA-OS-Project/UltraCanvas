# UltraCanvas — Dependencies & Third-Party Libraries

Third-party libraries used by the **UltraCanvas** core and every additional
**ULTRA OS module** listed in the demo app, grouped per module. For each
component the libraries are listed per platform (Linux / macOS / Windows).

**Legend**

- **(bundled)** — vendored in-tree (compiled from sources shipped with UltraCanvas).
- **(optional)** — built only when the dependency / feature is present.
- **→ native** — the OS-native API/framework the cross-platform library wraps.
- **(core only)** — the module needs no extra third party beyond the UltraCanvas core.

> QOI and XAR are intentionally **not** listed: those formats are implemented by
> UltraCanvas itself and are not third-party dependencies.

Source of truth: every `CMakeLists.txt` (root, `UltraCanvas/`,
`Plugins/Vector/{CDR,XAR}`) plus the third-party `#include`s across the source
tree.

**Where the macOS libraries come from.** A local macOS build uses Homebrew's.
The macOS apps CI publishes bundle the same libraries built with vcpkg for the
oldest supported macOS (14.0) instead, because Homebrew's carry the macOS of
the machine that built them: the manifest, triplets and the ports vcpkg lacks
(MuPDF, zbar, librevenge, and libvips' extra formats) are in `MacOS/deps/`,
built by `scripts/macos-deps.sh` - see `MacOS/deps/README.md`. Mirrors the in-app table at
**Dependencies & Third Party → Dependencies & Third Party**
(`Apps/DemoApp/UltraCanvasDependenciesExamples.cpp`).

---

## Contents

- [Library links — websites & source code](#library-links--websites--source-code)
- [UltraCanvas (core)](#ultracanvas-core)
  - [Spell checking (all optional)](#spell-checking-all-optional)
- [Optional plugins](#optional-plugins)
  - [PDF plugin (optional)](#pdf-plugin-optional)
  - [CDR plugin (optional)](#cdr-plugin-optional)
- [Demo application](#demo-application)
- [Additional ULTRA OS modules](#additional-ultra-os-modules)
  - [AudioFX module](#audiofx-module)
  - [FileLoader module](#fileloader-module)
  - [IODeviceManager module](#iodevicemanager-module)
  - [PixelFX module](#pixelfx-module)
  - [Smart Home module](#smart-home-module)
  - [Ultra AI module](#ultra-ai-module)
  - [UltraCloud module](#ultracloud-module)
  - [UltraCrypt module](#ultracrypt-module)
  - [UltraMail: signed and encrypted mail](#ultramail-signed-and-encrypted-mail)
  - [UltraDatabase module](#ultradatabase-module)
  - [Ultra Net module](#ultra-net-module)
  - [UltraSite module](#ultrasite-module)
  - [UltraVault module](#ultravault-module)
  - [UltraWin module](#ultrawin-module)
  - [VideoFX module](#videofx-module)
  - [VirtualFS module](#virtualfs-module)
  - [WasmHost module](#wasmhost-module)

## Library links — websites & source code

Every third-party library used across the UltraCanvas core and the ULTRA OS
modules, with its **official homepage**, **canonical source / Git repository**
and **license** (linked to its description page on spdx.org). In the demo app's
documentation viewer these links are clickable and open in your system browser.
The in-app dependencies table is interactive too: clicking a library name opens
a small popup with the website / source-code links, and clicking the license
tag after a name — e.g. *(MIT)* — opens the license description page.
Operating-system frameworks (Cocoa, CoreText, Media Foundation, Winsock, …)
ship with the OS and have no public source repository, so their *Source code*
is marked **—** and the website points to the vendor's developer documentation;
their *License* is likewise marked **—** (OS component).

| Library | Website | Source code | License |
|---|---|---|---|
| ALSA | [alsa-project.org](https://www.alsa-project.org/) | [github.com/alsa-project/alsa-lib](https://github.com/alsa-project/alsa-lib) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| ANGLE | [angleproject.org](https://angleproject.org/) | [chromium.googlesource.com/angle/angle](https://chromium.googlesource.com/angle/angle) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| aom (libaom) | [aomedia.org](https://aomedia.org/) | [aomedia.googlesource.com/aom](https://aomedia.googlesource.com/aom) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| AVFoundation | [developer.apple.com](https://developer.apple.com/documentation/avfoundation) | — | — |
| brotli | [brotli.org](https://www.brotli.org/) | [github.com/google/brotli](https://github.com/google/brotli) | [MIT](https://spdx.org/licenses/MIT.html) |
| Cairo | [cairographics.org](https://www.cairographics.org/) | [gitlab.freedesktop.org/cairo/cairo](https://gitlab.freedesktop.org/cairo/cairo) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| cargo / rustc (Rust toolchain) | [rust-lang.org](https://www.rust-lang.org/) | [github.com/rust-lang/rust](https://github.com/rust-lang/rust) | — |
| CGL | [developer.apple.com](https://developer.apple.com/library/archive/documentation/GraphicsImaging/Conceptual/OpenGL-MacProgGuide/opengl_intro/opengl_intro.html) | — | — |
| Cocoa / AppKit | [developer.apple.com](https://developer.apple.com/documentation/appkit) | — | — |
| CoreAudio | [developer.apple.com](https://developer.apple.com/documentation/coreaudio) | — | — |
| CoreText | [developer.apple.com](https://developer.apple.com/documentation/coretext/) | — | — |
| corrosion (corrosion-rs) | [corrosion-rs.github.io](https://corrosion-rs.github.io/corrosion/) | [github.com/corrosion-rs/corrosion](https://github.com/corrosion-rs/corrosion) | [MIT](https://spdx.org/licenses/MIT.html) |
| Credential Manager (Windows) | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/api/wincred/) | — | — |
| CUPS | [openprinting.github.io/cups](https://openprinting.github.io/cups/) | [github.com/OpenPrinting/cups](https://github.com/OpenPrinting/cups) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| EGL | [khronos.org/egl](https://www.khronos.org/egl/) | [github.com/KhronosGroup/EGL-Registry](https://github.com/KhronosGroup/EGL-Registry) | — |
| FAAD2 (libfaad) | [github.com/knik0/faad2](https://github.com/knik0/faad2) | [github.com/knik0/faad2](https://github.com/knik0/faad2) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| fdk-aac | [github.com/mstorsjo/fdk-aac](https://github.com/mstorsjo/fdk-aac) | [github.com/mstorsjo/fdk-aac](https://github.com/mstorsjo/fdk-aac) | [Fraunhofer FDK AAC](https://spdx.org/licenses/FDK-AAC.html) |
| FFmpeg | [ffmpeg.org](https://ffmpeg.org/) | [git.ffmpeg.org/ffmpeg.git](https://git.ffmpeg.org/ffmpeg.git) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| FFTW3 | [fftw.org](https://www.fftw.org/) | [github.com/FFTW/fftw3](https://github.com/FFTW/fftw3) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| FLAC (libFLAC) | [xiph.org/flac](https://xiph.org/flac/) | [github.com/xiph/flac](https://github.com/xiph/flac) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| fmt | [fmt.dev](https://fmt.dev/) | [github.com/fmtlib/fmt](https://github.com/fmtlib/fmt) | [MIT](https://spdx.org/licenses/MIT.html) |
| FontConfig | [freedesktop.org/wiki/Software/fontconfig](https://www.freedesktop.org/wiki/Software/fontconfig/) | [gitlab.freedesktop.org/fontconfig/fontconfig](https://gitlab.freedesktop.org/fontconfig/fontconfig) | [MIT](https://spdx.org/licenses/MIT.html) |
| FreeRDP (optional) | [freerdp.com](https://www.freerdp.com/) | [github.com/FreeRDP/FreeRDP](https://github.com/FreeRDP/FreeRDP) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| FreeType | [freetype.org](https://freetype.org/) | [gitlab.freedesktop.org/freetype/freetype](https://gitlab.freedesktop.org/freetype/freetype) | [FTL](https://spdx.org/licenses/FTL.html) |
| giflib | [giflib.sourceforge.net](https://giflib.sourceforge.net/) | [sourceforge.net/projects/giflib](https://sourceforge.net/projects/giflib/) | [MIT](https://spdx.org/licenses/MIT.html) |
| GLEW | [glew.sourceforge.net](https://glew.sourceforge.net/) | [github.com/nigels-com/glew](https://github.com/nigels-com/glew) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| GLib | [docs.gtk.org/glib](https://docs.gtk.org/glib/) | [gitlab.gnome.org/GNOME/glib](https://gitlab.gnome.org/GNOME/glib) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| GLX | [registry.khronos.org/OpenGL](https://registry.khronos.org/OpenGL/) | [github.com/KhronosGroup/OpenGL-Registry](https://github.com/KhronosGroup/OpenGL-Registry) | — |
| GStreamer | [gstreamer.freedesktop.org](https://gstreamer.freedesktop.org/) | [gitlab.freedesktop.org/gstreamer/gstreamer](https://gitlab.freedesktop.org/gstreamer/gstreamer) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| GTK 3 | [gtk.org](https://www.gtk.org/) | [gitlab.gnome.org/GNOME/gtk](https://gitlab.gnome.org/GNOME/gtk) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| GutenPrint (runtime, not linked) | [gutenprint.sourceforge.net](http://gutenprint.sourceforge.net/) | [sourceforge.net/p/gimp-print/source](https://sourceforge.net/p/gimp-print/source/) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| gumbo | [github.com/google/gumbo-parser](https://github.com/google/gumbo-parser) | [github.com/google/gumbo-parser](https://github.com/google/gumbo-parser) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| HarfBuzz | [harfbuzz.github.io](https://harfbuzz.github.io/) | [github.com/harfbuzz/harfbuzz](https://github.com/harfbuzz/harfbuzz) | [MIT](https://spdx.org/licenses/MIT.html) |
| Highway | [google.github.io/highway](https://google.github.io/highway/) | [github.com/google/highway](https://github.com/google/highway) | [Apache 2.0](https://spdx.org/licenses/Apache-2.0.html) or [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| ICA (ImageCaptureCore) | [developer.apple.com](https://developer.apple.com/documentation/imagecapturecore) | — | — |
| ICU | [icu.unicode.org](https://icu.unicode.org/) | [github.com/unicode-org/icu](https://github.com/unicode-org/icu) | [Unicode](https://spdx.org/licenses/Unicode-3.0.html) |
| ImageMagick | [imagemagick.org](https://imagemagick.org/) | [github.com/ImageMagick/ImageMagick](https://github.com/ImageMagick/ImageMagick) | [ImageMagick](https://spdx.org/licenses/ImageMagick.html) |
| jbig2dec | [jbig2dec.com](https://jbig2dec.com/) | [github.com/ArtifexSoftware/jbig2dec](https://github.com/ArtifexSoftware/jbig2dec) | [AGPL 3](https://spdx.org/licenses/AGPL-3.0-or-later.html) |
| yyjson | [ibireme.github.io/yyjson](https://ibireme.github.io/yyjson/doc/doxygen/html/) | [github.com/ibireme/yyjson](https://github.com/ibireme/yyjson) | [MIT](https://spdx.org/licenses/MIT.html) |
| Keychain Services (macOS) | [developer.apple.com](https://developer.apple.com/documentation/security/keychain_services) | — | — |
| KissFFT | [github.com/mborgerding/kissfft](https://github.com/mborgerding/kissfft) | [github.com/mborgerding/kissfft](https://github.com/mborgerding/kissfft) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| LAME (libmp3lame) | [lame.sourceforge.io](https://lame.sourceforge.io/) | [sourceforge.net/projects/lame](https://sourceforge.net/projects/lame/) | [LGPL 2](https://spdx.org/licenses/LGPL-2.0-or-later.html) |
| Latin Modern Math | [gust.org.pl](https://www.gust.org.pl/projects/e-foundry/lm-math) | — | [LPPL](https://spdx.org/licenses/LPPL-1.3c.html) |
| LCMS2 (Little CMS) | [littlecms.com](https://www.littlecms.com/) | [github.com/mm2/Little-CMS](https://github.com/mm2/Little-CMS) | [MIT](https://spdx.org/licenses/MIT.html) |
| Leptonica | [leptonica.org](http://www.leptonica.org/) | [github.com/DanBloomberg/leptonica](https://github.com/DanBloomberg/leptonica) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| libarchive | [libarchive.org](https://www.libarchive.org/) | [github.com/libarchive/libarchive](https://github.com/libarchive/libarchive) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| libcdr | [wiki.documentfoundation.org](https://wiki.documentfoundation.org/DLP/Libraries/libcdr) | [github.com/LibreOffice/libcdr](https://github.com/LibreOffice/libcdr) | [MPL 2.0](https://spdx.org/licenses/MPL-2.0.html) |
| libdatachannel (+ libjuice, usrsctp, libsrtp, plog) | [libdatachannel.org](https://libdatachannel.org/) | [github.com/paullouisageneau/libdatachannel](https://github.com/paullouisageneau/libdatachannel) | [MPL 2.0](https://spdx.org/licenses/MPL-2.0.html) |
| rlottie | [github.com/Samsung/rlottie](https://github.com/Samsung/rlottie) | [github.com/Samsung/rlottie](https://github.com/Samsung/rlottie) | [MIT](https://spdx.org/licenses/MIT.html) |
| libcurl | [curl.se/libcurl](https://curl.se/libcurl/) | [github.com/curl/curl](https://github.com/curl/curl) | [curl](https://spdx.org/licenses/curl.html) |
| libde265 | [github.com/strukturag/libde265](https://github.com/strukturag/libde265) | [github.com/strukturag/libde265](https://github.com/strukturag/libde265) | [LGPL 3](https://spdx.org/licenses/LGPL-3.0-or-later.html) |
| libheif | [github.com/strukturag/libheif](https://github.com/strukturag/libheif) | [github.com/strukturag/libheif](https://github.com/strukturag/libheif) | [LGPL 3](https://spdx.org/licenses/LGPL-3.0-or-later.html) |
| libjpeg-turbo | [libjpeg-turbo.org](https://libjpeg-turbo.org/) | [github.com/libjpeg-turbo/libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libjxl | [jpeg.org/jpegxl](https://jpeg.org/jpegxl/) | [github.com/libjxl/libjxl](https://github.com/libjxl/libjxl) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libmspack | [cabextract.org.uk/libmspack](https://www.cabextract.org.uk/libmspack/) | [github.com/kyz/libmspack](https://github.com/kyz/libmspack) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libogg | [xiph.org/ogg](https://xiph.org/ogg/) | [github.com/xiph/ogg](https://github.com/xiph/ogg) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libopusenc | [opus-codec.org](https://opus-codec.org/) | [github.com/xiph/libopusenc](https://github.com/xiph/libopusenc) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libpng | [libpng.org](http://www.libpng.org/pub/png/libpng.html) | [github.com/pnggroup/libpng](https://github.com/pnggroup/libpng) | [libpng 2](https://spdx.org/licenses/libpng-2.0.html) |
| librevenge | [sourceforge.net/p/libwpd](https://sourceforge.net/p/libwpd/wiki/librevenge/) | [sourceforge.net/p/libwpd/librevenge](https://sourceforge.net/p/libwpd/librevenge/) | [MPL 2.0](https://spdx.org/licenses/MPL-2.0.html) |
| libsndfile | [libsndfile.github.io](https://libsndfile.github.io/libsndfile/) | [github.com/libsndfile/libsndfile](https://github.com/libsndfile/libsndfile) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libtiff | [simplesystems.org/libtiff](http://www.simplesystems.org/libtiff/) | [gitlab.com/libtiff/libtiff](https://gitlab.com/libtiff/libtiff) | [libtiff](https://spdx.org/licenses/libtiff.html) |
| libudev (systemd) | [systemd.io](https://systemd.io/) | [github.com/systemd/systemd](https://github.com/systemd/systemd) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libvips | [libvips.org](https://www.libvips.org/) | [github.com/libvips/libvips](https://github.com/libvips/libvips) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libvorbis | [xiph.org/vorbis](https://xiph.org/vorbis/) | [github.com/xiph/vorbis](https://github.com/xiph/vorbis) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libwebp | [developers.google.com/speed/webp](https://developers.google.com/speed/webp) | [chromium.googlesource.com/webm/libwebp](https://chromium.googlesource.com/webm/libwebp/) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| lz4 | [lz4.org](https://lz4.org/) | [github.com/lz4/lz4](https://github.com/lz4/lz4) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| Media Foundation | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/medfound/microsoft-media-foundation-sdk) | — | — |
| MicroTeX | [github.com/NanoMichael/MicroTeX](https://github.com/NanoMichael/MicroTeX) | [github.com/NanoMichael/MicroTeX](https://github.com/NanoMichael/MicroTeX) | [MIT](https://spdx.org/licenses/MIT.html) |
| miniaudio | [miniaud.io](https://miniaud.io/) | [github.com/mackron/miniaudio](https://github.com/mackron/miniaudio) | [MIT-0](https://spdx.org/licenses/MIT-0.html) |
| miniz | [github.com/richgel999/miniz](https://github.com/richgel999/miniz) | [github.com/richgel999/miniz](https://github.com/richgel999/miniz) | [MIT](https://spdx.org/licenses/MIT.html) |
| mujs | [mujs.com](https://mujs.com/) | [codeberg.org/ccxvii/mujs](https://codeberg.org/ccxvii/mujs) | [ISC](https://spdx.org/licenses/ISC.html) |
| MuPDF | [mupdf.com](https://mupdf.com/) | [github.com/ArtifexSoftware/mupdf](https://github.com/ArtifexSoftware/mupdf) | [AGPL 3](https://spdx.org/licenses/AGPL-3.0-or-later.html) |
| MariaDB Connector/C (libmariadb; the MySQL / MariaDB driver) | [mariadb.com](https://mariadb.com/docs/connectors/mariadb-connector-c/) | [github.com/mariadb-corporation/mariadb-connector-c](https://github.com/mariadb-corporation/mariadb-connector-c) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libsecret | [gnome.pages.gitlab.gnome.org](https://gnome.pages.gitlab.gnome.org/libsecret/) | [gitlab.gnome.org/GNOME/libsecret](https://gitlab.gnome.org/GNOME/libsecret) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| GPGME (GnuPG Made Easy; UltraMail's OpenPGP) | [gnupg.org](https://www.gnupg.org/software/gpgme/) | [dev.gnupg.org/source/gpgme](https://dev.gnupg.org/source/gpgme/) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libsodium | [libsodium.org](https://doc.libsodium.org/) | [github.com/jedisct1/libsodium](https://github.com/jedisct1/libsodium) | [ISC](https://spdx.org/licenses/ISC.html) |
| Network.framework | [developer.apple.com](https://developer.apple.com/documentation/network) | — | — |
| Noto Color Emoji / Noto Emoji (fonts, bundled) | [fonts.google.com/noto](https://fonts.google.com/noto/specimen/Noto+Color+Emoji) | [github.com/googlefonts/noto-emoji](https://github.com/googlefonts/noto-emoji) | [OFL 1.1](https://spdx.org/licenses/OFL-1.1.html) |
| nlohmann/json | [json.nlohmann.me](https://json.nlohmann.me/) | [github.com/nlohmann/json](https://github.com/nlohmann/json) | [MIT](https://spdx.org/licenses/MIT.html) |
| OpenCV frontal-face Haar cascade (data only, bundled) | [opencv.org](https://opencv.org/) | [github.com/opencv/opencv](https://github.com/opencv/opencv/tree/4.x/data/haarcascades) | Intel License Agreement (BSD 3 style) |
| OpenGL | [opengl.org](https://www.opengl.org/) | [github.com/KhronosGroup/OpenGL-Registry](https://github.com/KhronosGroup/OpenGL-Registry) | — |
| OpenJPEG (openjp2) | [openjpeg.org](https://www.openjpeg.org/) | [github.com/uclouvain/openjpeg](https://github.com/uclouvain/openjpeg) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| OpenSSL | [openssl.org](https://www.openssl.org/) | [github.com/openssl/openssl](https://github.com/openssl/openssl) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| Opus (libopus) | [opus-codec.org](https://opus-codec.org/) | [github.com/xiph/opus](https://github.com/xiph/opus) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| opusfile | [opus-codec.org](https://opus-codec.org/) | [github.com/xiph/opusfile](https://github.com/xiph/opusfile) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| Pango | [pango.gnome.org](https://pango.gnome.org/) | [gitlab.gnome.org/GNOME/pango](https://gitlab.gnome.org/GNOME/pango) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| PostgreSQL client library (libpq) | [postgresql.org](https://www.postgresql.org/) | [github.com/postgres/postgres](https://github.com/postgres/postgres) | [PostgreSQL](https://spdx.org/licenses/PostgreSQL.html) |
| PulseAudio | [freedesktop.org/wiki/Software/PulseAudio](https://www.freedesktop.org/wiki/Software/PulseAudio/) | [gitlab.freedesktop.org/pulseaudio/pulseaudio](https://gitlab.freedesktop.org/pulseaudio/pulseaudio) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| QEMU (runtime, not linked) | [qemu.org](https://www.qemu.org/) | [gitlab.com/qemu-project/qemu](https://gitlab.com/qemu-project/qemu) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| qrcodegen | [nayuki.io](https://www.nayuki.io/page/qr-code-generator-library) | [github.com/nayuki/QR-Code-generator](https://github.com/nayuki/QR-Code-generator) | [MIT](https://spdx.org/licenses/MIT.html) |
| QuartzCore | [developer.apple.com](https://developer.apple.com/documentation/quartzcore) | — | — |
| SANE | [sane-project.org](http://www.sane-project.org/) | [gitlab.com/sane-project/backends](https://gitlab.com/sane-project/backends) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| SQLite | [sqlite.org](https://www.sqlite.org/) | [github.com/sqlite/sqlite](https://github.com/sqlite/sqlite) | [public domain](https://spdx.org/licenses/blessing.html) |
| Tesseract | [tesseract-ocr.github.io](https://tesseract-ocr.github.io/) | [github.com/tesseract-ocr/tesseract](https://github.com/tesseract-ocr/tesseract) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| TDLib - Telegram Database Library (loaded at run time, not linked; the prebuilt 1.8.69 fetched at configure time by `cmake/UltraCanvasTdlib.cmake`) | [core.telegram.org/tdlib](https://core.telegram.org/tdlib) | [github.com/tdlib/td](https://github.com/tdlib/td) | [BSL 1.0](https://spdx.org/licenses/BSL-1.0.html) |
| TinyXML2 | [leethomason.github.io/tinyxml2](https://leethomason.github.io/tinyxml2/) | [github.com/leethomason/tinyxml2](https://github.com/leethomason/tinyxml2) | [zlib](https://spdx.org/licenses/Zlib.html) |
| TWAIN | [twain.org](https://www.twain.org/) | [github.com/twain](https://github.com/twain) | — |
| V4L2 (Video4Linux2) | [docs.kernel.org](https://docs.kernel.org/userspace-api/media/v4l/v4l2.html) | [git.linuxtv.org/v4l-utils.git](https://git.linuxtv.org/v4l-utils.git) | — |
| visioncortex | [visioncortex.org](https://www.visioncortex.org/) | [github.com/visioncortex/visioncortex](https://github.com/visioncortex/visioncortex) | [MIT](https://spdx.org/licenses/MIT.html) |
| vodozemac (+ dalek, RustCrypto, prost crates) | [docs.rs/vodozemac](https://docs.rs/vodozemac) | [github.com/matrix-org/vodozemac](https://github.com/matrix-org/vodozemac) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| VTracer | [visioncortex.org/vtracer-docs](https://www.visioncortex.org/vtracer-docs) | [github.com/visioncortex/vtracer](https://github.com/visioncortex/vtracer) | [MIT](https://spdx.org/licenses/MIT.html) |
| WASAPI | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi) | — | — |
| wasmtime | [wasmtime.dev](https://wasmtime.dev/) | [github.com/bytecodealliance/wasmtime](https://github.com/bytecodealliance/wasmtime) | [Apache 2 with LLVM exception](https://spdx.org/licenses/LLVM-exception.html) |
| WGL | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/opengl/wgl-and-windows-reference) | — | — |
| WIA | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/wia/-wia-startpage) | — | — |
| wimlib | [wimlib.net](https://wimlib.net/) | [wimlib.net/git/wimlib](https://wimlib.net/git/wimlib) | [LGPL 3](https://spdx.org/licenses/LGPL-3.0-or-later.html) |
| Win32 API (gdi32 / user32 / comdlg32 / winspool) | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/api/) | — | — |
| Wine (runtime, not linked) | [winehq.org](https://www.winehq.org/) | [gitlab.winehq.org/wine/wine](https://gitlab.winehq.org/wine/wine) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| winetricks (runtime, not linked) | [wiki.winehq.org/Winetricks](https://wiki.winehq.org/Winetricks) | [github.com/Winetricks/winetricks](https://github.com/Winetricks/winetricks) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| Winsock2 (ws2_32) | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/winsock/windows-sockets-start-page-2) | — | — |
| X11 (libX11) | [x.org](https://www.x.org/) | [gitlab.freedesktop.org/xorg/lib/libX11](https://gitlab.freedesktop.org/xorg/lib/libX11) | [MIT](https://spdx.org/licenses/MIT.html) |
| Xcursor | [x.org](https://www.x.org/) | [gitlab.freedesktop.org/xorg/lib/libXcursor](https://gitlab.freedesktop.org/xorg/lib/libXcursor) | [MIT](https://spdx.org/licenses/MIT.html) |
| zbar | [zbar.sourceforge.net](https://zbar.sourceforge.net/) | [github.com/mchehab/zbar](https://github.com/mchehab/zbar) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| zlib | [zlib.net](https://zlib.net/) | [github.com/madler/zlib](https://github.com/madler/zlib) | [zlib](https://spdx.org/licenses/Zlib.html) |
| zstd | [facebook.github.io/zstd](https://facebook.github.io/zstd/) | [github.com/facebook/zstd](https://github.com/facebook/zstd) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |

> qrcodegen, miniz, KissFFT, miniaudio, libdatachannel, rlottie (where the system has none) and OpenCV's frontal-face Haar cascade
> (data only, for VideoFX) are **bundled** (vendored in-tree); the
> links above point to their upstream projects for reference and updates.

---

## UltraCanvas (core)

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| 2D graphics rendering | Cairo | Cairo | Cairo |
| Text layout & shaping | Pango, HarfBuzz, FreeType | Pango, HarfBuzz, FreeType | Pango, HarfBuzz, FreeType |
| Font discovery | FontConfig | CoreText | FontConfig |
| Native windowing & cursors | X11, Xcursor | Cocoa, QuartzCore | Win32 (gdi32, user32) |
| Native dialogs & printing | GTK 3 | Cocoa (AppKit) | Win32 (comdlg32) |
| Core utilities | GLib | GLib | GLib |
| XML parsing (SVG/config/ODS) | TinyXML2 | TinyXML2 | TinyXML2 |
| String formatting | fmt | fmt | fmt |
| Image processing & resize | libvips | libvips | libvips |
| Bitmap codecs (via libvips) | libpng, libjpeg-turbo, libtiff, libwebp | libpng, libjpeg-turbo, libtiff, libwebp | libpng, libjpeg-turbo, libtiff, libwebp |
| GIF / HEIF / AVIF (via libvips) | giflib, libheif | giflib, libheif (+ libde265, aom): reads HEIC, reads and writes AVIF; no HEIC writing - its encoder, x265, is GPL and kept out of the core | giflib, libheif (+ libde265, aom, dav1d, kvazaar): reads and writes HEIC and AVIF. MSYS2's libheif links x265 and x264 (GPL), so CI rebuilds the same release without them and kvazaar (BSD) writes HEIC, 4:2:0 only |
| JPEG XL (via libvips) | libjxl, where the distribution's libvips has it (Ubuntu 24.04 does, 22.04 does not) | libjxl (+ brotli, Highway) | libjxl (+ brotli, Highway), through libvips' `vips-jxl` module |
| BMP / PCX coders (via libvips) | ImageMagick | ImageMagick | ImageMagick |
| Audio playback & capture | miniaudio (bundled) → ALSA / PulseAudio | miniaudio (bundled) → CoreAudio | miniaudio (bundled) → WASAPI |
| Audio encode FLAC / OGG / Opus / MP3, decode OGG / Opus | libFLAC, libvorbis + libogg, libopusenc + opusfile, LAME (all optional) | libFLAC, libvorbis + libogg, libopusenc + opusfile, LAME (all optional) | libFLAC, libvorbis + libogg, libopusenc + opusfile, LAME (all optional) |
| Audio decode AAC (.m4a / .aac) | FAAD2 or fdk-aac (optional), else the GStreamer plugins | FAAD2 or fdk-aac (optional) | FAAD2 or fdk-aac (optional) |
| Audio decode M4A-ALAC / WMA / AIFF | GStreamer (optional) | — | — |
| Video playback & capture | GStreamer (optional) | AVFoundation (optional) | Media Foundation (optional) |
| OpenGL 3D surface | OpenGL, EGL / GLX (optional) | OpenGL, CGL (optional) | OpenGL, GLEW / WGL (optional) |
| QR / barcode decoding | zbar (optional) | zbar (optional) | zbar (optional) |
| QR code generation | qrcodegen (bundled) | qrcodegen (bundled) | qrcodegen (bundled) |
| ZIP for ODS / XLSX I/O | miniz (bundled) | miniz (bundled) | miniz (bundled) |
| JSON parsing (UltraCanvasJSON) | yyjson (bundled) | yyjson (bundled) | yyjson (bundled) |
| FFT / spectrogram | KissFFT (bundled) | KissFFT (bundled) | KissFFT (bundled) |
| Spell checking | enchant-2 (optional) → Hunspell/Aspell/Nuspell | NSSpellChecker (system) | ISpellChecker, Windows 8+ (system) |
| Spell checking fallback | Hunspell (optional) | Hunspell (optional) | Hunspell (optional) |

On **iOS** the OpenGL 3D surface is ANGLE (optional): OpenGL ES 3 and EGL
translated to Metal, built static into the iOS sysroot from the overlay port in
`UltraCanvas/OS/iOS/packaging/ports/angle` (`scripts/ios-bootstrap-sysroot.sh
--with-gl`). iOS's own OpenGL ES is deprecated; see
[UltraCanvas/iOSPortInvestigation.md](UltraCanvas/iOSPortInvestigation.md) §5.

### Spell checking (all optional)

Every spell dependency is optional and the build never fails without them: the
service falls back native → Hunspell → a no-op that reports zero dictionaries.

| Package | Platform | Install |
|---|---|---|
| `enchant-2` ≥ 2.2 | Linux | `apt install libenchant-2-dev` / `dnf install enchant2-devel` / `pacman -S enchant` |
| Hunspell ≥ 1.7 | all | `apt install libhunspell-dev` / `dnf install hunspell-devel` / `brew install hunspell` / `vcpkg install hunspell` |
| ISpellChecker | Windows 8+ | ships with the OS (links `Ole32`) |
| NSSpellChecker | macOS | ships with the OS (AppKit, Foundation) |

Dictionaries are runtime data, not a build dependency — `apt install
hunspell-en-us`, or ship `.aff`/`.dic` pairs and point `ULTRACANVAS_DICT_PATH`
at them. See
[UltraCanvas/UltraCanvasSpellChecker.md](UltraCanvas/UltraCanvasSpellChecker.md)
for the full search order.

---

## Optional plugins

### PDF plugin (optional)

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| PDF rendering | MuPDF, mujs, gumbo, jbig2dec / openjp2 | MuPDF, mujs, gumbo | MuPDF, mujs, gumbo |

> **Building MuPDF from source (Linux):** MuPDF vendors its own copies of several
> libraries that also live in the UltraCanvas process via cairo/pango/libvips. Build it
> with the SYSTEM copies of those to avoid two instances of one library in a single
> process — i.e.
> `USE_SYSTEM_FREETYPE=yes USE_SYSTEM_HARFBUZZ=yes USE_SYSTEM_LIBJPEG=yes USE_SYSTEM_OPENJPEG=yes XCFLAGS=-fPIC`.
> In particular, MuPDF bundles **libjpeg 9** (`JPEG_LIB_VERSION=90`); without
> `USE_SYSTEM_LIBJPEG` its `jpeg_CreateDecompress` interposes libvips's system
> libjpeg 8 and every JPEG/AVIF thumbnail fails with *"Wrong JPEG library version:
> library is 90, caller expects 80"*. See `.github/workflows/build.yml` for the exact
> build invocation used by CI.

### CDR plugin (optional)

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| CorelDRAW import | libcdr, librevenge, librevenge-stream, LCMS2 + ICU (optional) | libcdr, librevenge, librevenge-stream, LCMS2 + ICU (optional) | – (not available) |

---

## Demo application

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| App icon → .exe (build tool) | – (Windows only) | – (Windows only) | ImageMagick (`magick` CLI) |

---

## Additional ULTRA OS modules

### AudioFX module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Audio effects / decode | FFmpeg, libsndfile, FFTW3 | FFmpeg, libsndfile, FFTW3 | FFmpeg, libsndfile, FFTW3 |

### FileLoader module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| No additional third party | (core only) | (core only) | (core only) |

### IODeviceManager module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Printers | CUPS (optional); IPP network printers through UltraNet | CUPS (optional); IPP network printers through UltraNet | Win32 (winspool, gdi32) — the print spooler; IPP network printers through UltraNet |
| Scanners | SANE (optional); eSCL network scanners through UltraNet | eSCL network scanners through UltraNet; ICA planned | eSCL network scanners through UltraNet; WIA, TWAIN planned |
| Cameras | V4L2 | – (AVFoundation planned) | – (Media Foundation planned) |
| Hot-plug watching | libudev (optional) | – (no watcher yet) | – (no watcher yet) |

Only the backends `UltraCanvas/core/IODeviceManager/UltraCanvasIODeviceBackends.cpp`
registers are listed; the ones marked *planned* have no code yet. eSCL
(AirScan / Mopria) and IPP (IPP Everywhere / AirPrint / Mopria) are protocols
the module speaks itself over HTTP, so they need UltraNet rather than a
third-party library, and they find only network devices: eSCL network
scanners, IPP driverless printers. On macOS and Windows a USB scanner or any camera is therefore not
found yet.

Hot-plug watching is what lets `IODeviceManager::StartMonitoring()` notice a
device being plugged in or removed without the application rescanning.
UltraCanvas' configure step looks for libudev with `pkg-config` (Debian/Ubuntu
package `libudev-dev`, Fedora `systemd-devel`) and prints either
`udev: <version> - hot-plug watching ENABLED` or
`[-] udev - not found (no hot-plug watching on this build)`. Without it the
module still builds, and `StartMonitoring()` returns `BackendUnavailable`. That
reaches DeviceExplorer too: without libudev its tree only changes when the user
presses **Rescan**. macOS and Windows have no watcher yet, so the same applies
there whatever is installed.

### PixelFX module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Image effects | libvips | libvips | libvips |

### Smart Home module

The engine, the public API and the dashboard widgets need nothing beyond the
core. Each protocol backend is a separate CMake option. **Zigbee and KNX are
ON by default** - neither needs a third party (ASH/EZSP is in-tree, KNXnet/IP
is plain sockets) - and the other three are OFF, so a default build of this
module still pulls in no third party. Turning one of those on requires its
vendor SDK to be installed; CMake fails at configure time naming what is
missing.

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Engine, public API, dashboard widgets | (core only) | (core only) | (core only) |
| Matter backend (`ULTRACANVAS_SMARTHOME_MATTER`, default OFF) | a **built** connectedhomeip (Apache 2; brings its own mbedTLS), packaged by `SmartHome/scripts/package-chip.sh` — recipe below | same | not tried (the SDK's Linux platform layer) |
| Thread backend (`ULTRACANVAS_SMARTHOME_THREAD`, default OFF) | a **built** OpenThread, `OT_PLATFORM=posix` (BSD 3-Clause; brings its own mbedTLS) — recipe below | same | not tried (OpenThread's POSIX layer) |
| Zigbee backend (`ULTRACANVAS_SMARTHOME_ZIGBEE`, default ON) | (core only) — ASH and EZSP implemented in-tree; needs a serial NCP at run time | same | same |
| Z-Wave backend (`ULTRACANVAS_SMARTHOME_ZWAVE`, default OFF) | OpenZWave 1.6 (**LGPL 2.1**, `libopenzwave1.6-dev`, **linked dynamically**) | OpenZWave 1.6 | OpenZWave 1.6 |
| KNX backend (`ULTRACANVAS_SMARTHOME_KNX`, default ON) | (core only) — KNXnet/IP over sockets; a gateway counts as there once one answers a search at start | (core only) | (core only) |

> **mbedTLS, not OpenSSL.** Matter's device attestation and OpenThread's
> commissioner both need X.509 and ECDSA on P-256. Neither asks UltraCrypt for
> it — connectedhomeip carries its own attestation credentials provider — so the
> question is only which backend those SDKs are built against. mbedTLS is what
> both default to, so they share one stack; it is ~1 MB static against OpenSSL's
> ~4–5 MB; and OpenSSL is linked only on Linux and Android today, so it would be
> a *new* dependency on Windows and macOS. libsodium was never a candidate here:
> it has no P-256 and no X.509, so UltraCrypt's 2026-08-10 backend ruling is
> untouched by this.

> **Z-Wave is LGPL, and the link is enforced.** OpenZWave is LGPL 2.1, unlike
> everything else in this table, and its packages ship `libopenzwave.a`
> *alongside* `libopenzwave.so` — so a plain `-lopenzwave` can quietly pull the
> archive in and carry the relinking obligation into the binary. CMake asks for
> the shared object by name and refuses to configure if only the static one is
> present. `SmartHome/tests/ZWaveLinkTest.cpp` is the runtime half; after any
> change to how this is linked, check:
>
> ```
> ldd  <binary> | grep openzwave           # must list libopenzwave.so
> nm -C <binary> | grep " T OpenZWave::"   # must be empty
> ```

> **Building OpenThread for the Thread backend.** OpenThread is not packaged
> and does not install (`cmake --install` yields one binary and no headers or
> archives), so a host links against its build tree. This is the build that
> the backend was verified against (checkout `f34c5e5`, 2026-09):
>
> ```
> git clone https://github.com/openthread/openthread.git
> cd openthread
> git submodule update --init third_party/mbedtls/repo     # vendored mbedTLS
> cmake -S . -B build -G Ninja -DOT_PLATFORM=posix \
>       -DOT_FTD=ON -DOT_MTD=OFF -DOT_RCP=OFF -DOT_UPTIME=ON \
>       -DOT_COMMISSIONER=ON -DOT_JOINER=ON -DOT_BORDER_ROUTER=ON \
>       -DOT_SRP_CLIENT=ON -DOT_DNS_CLIENT=ON -DOT_ECDSA=ON \
>       -DOT_PING_SENDER=ON -DOT_UDP_FORWARD=ON \
>       -DOT_DAEMON=OFF -DOT_APP_CLI=OFF -DOT_APP_NCP=OFF -DOT_APP_RCP=OFF \
>       -DOT_COMPILE_WARNING_AS_ERROR=OFF -DCMAKE_BUILD_TYPE=Release
> cmake --build build
> ```
>
> Two of those switches are not obvious: `OT_UPTIME=ON`, because the posix
> core config turns on uptime-prefixed logging and the build stops in
> `log.cpp` without it; and `OT_RCP=OFF`, because the RCP-only library does
> not compile under that same config and a host does not need it. The
> mbedTLS submodule's own `framework` sub-submodule may fail to fetch; it is
> not needed. Then point UltraCanvas at both trees:
>
> ```
> cmake -DULTRACANVAS_SMARTHOME_THREAD=ON \
>       -DOPENTHREAD_SOURCE_DIR=/path/to/openthread \
>       -DOPENTHREAD_BUILD_DIR=/path/to/openthread/build ..
> ```
>
> `SmartHome/tests/ThreadLinkTest.cpp` checks the link is real: the backend's
> `GetHardwareInfo()` must carry `otGetVersionString()`'s answer. At run time
> the backend needs a radio co-processor, named by a URL such as
> `spinel+hdlc+uart:///dev/ttyACM0`; OpenThread's `otSysInit` exits the
> process if that device is missing.

> **Building connectedhomeip for the Matter backend.** The SDK's own
> `bootstrap.sh` fetches its toolchain from CIPD (chrome-infra-packages),
> and pigweed from googlesource; neither is reachable from every network,
> so this is the route that worked without them (checkout of 2026-09-09,
> Ubuntu 24.04):
>
> ```
> sudo apt install generate-ninja ninja-build              # gn, ninja
> git clone --depth 1 https://github.com/project-chip/connectedhomeip.git chip
> cd chip
> # pigweed lives on googlesource; the GitHub mirror carries the same commits
> git config submodule.third_party/pigweed/repo.url https://github.com/google/pigweed.git
> git submodule update --init --depth 1 \
>     third_party/pigweed/repo third_party/nlassert/repo third_party/nlio/repo \
>     third_party/mbedtls/repo third_party/jsoncpp/repo third_party/perfetto/repo \
>     third_party/inipp/repo examples/common/QRCode/repo third_party/uriparser/repo \
>     third_party/editline/repo third_party/libwebsockets/repo
> python3 -m venv ../chipvenv && . ../chipvenv/bin/activate
> pip install -r scripts/setup/requirements.build.txt -c scripts/setup/constraints.txt requests
> # bootstrap would have written this; for a gcc host build it only has to exist
> touch build_overrides/pigweed_environment.gni
> # the ZAP code generator, from its GitHub release (the tag without a suffix)
> python3 scripts/tools/zap/zap_download.py --zap RELEASE --zap-version v2026.08.24 --extract-root ../zap
> export ZAP_INSTALL_PATH=../zap/zap-v2026.08.24 PW_ENVSETUP_NO_CIPD=1
> gn gen --root=examples/chip-tool out/host --args='chip_crypto="mbedtls" is_debug=false chip_build_tests=false'
> ninja -C out/host chip-tool
> # collect what chip-tool links into one archive + a link list
> /path/to/UltraCanvas/SmartHome/scripts/package-chip.sh . out/host ../chip-package
> ```
>
> If `ninja` stops on a missing `third_party/.../repo/...` source, that
> submodule is one this list does not name for your checkout; add it to the
> `git submodule update` line. A submodule whose fetch was interrupted can be
> left half-initialised — `rm -rf .git/modules/<name> third_party/<name>/repo`
> and fetch it again. Then point UltraCanvas at the three directories:
>
> ```
> cmake -DULTRACANVAS_SMARTHOME_MATTER=ON \
>       -DCHIP_SOURCE_DIR=/path/to/chip \
>       -DCHIP_BUILD_DIR=/path/to/chip/out/host \
>       -DCHIP_PACKAGE_DIR=/path/to/chip-package ..
> ```
>
> The backend is compiled with chip-tool's project configuration
> (`examples/chip-tool/include/CHIPProjectAppConfig.h`), because the packaged
> objects were, and that configuration shapes the SDK's structures.
> `SmartHome/tests/MatterLinkTest.cpp` checks the link is real. At run time
> the controller needs a writable storage directory (its fabric and
> credentials persist there), mDNS on the network, and — for Thread devices —
> a Thread border router on the same LAN; Bluetooth commissioning goes
> through BlueZ over D-Bus, which is why `gio`/`glib` appear on the link line.

### Ultra AI module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Interfaces, registry, mock + shared adapter infrastructure (uses UltraNet / UltraVault siblings) | (core only) | (core only) | (core only) |
| Anthropic adapter JSON (`ULTRAAI_ADAPTER_ANTHROPIC`, default ON) | vendored nlohmann/json | vendored nlohmann/json | vendored nlohmann/json |
| Local llama.cpp adapter (`ULTRAAI_ADAPTER_LLAMACPP`, default OFF) | llama.cpp + ggml (FetchContent, pinned commit) | llama.cpp + ggml (FetchContent, pinned commit) | llama.cpp + ggml (FetchContent, pinned commit) |
| Local runtime and `local` provider (`ULTRAAI_LOCAL_RUNTIME`, default ON, in-tree only) | llama.cpp `llama-server` (**runtime only** — a release archive downloaded on demand, hash-verified, spawned as a child process; never linked), through UltraNet, UltraCrypt and VirtualFS | same | same |

> The local runtime links nothing new: the engine it runs is a prebuilt
> llama.cpp release the user's machine downloads from the gallery index
> (`Docs/Modules/UltraAI/LocalRuntime.md`) when a model is first asked for,
> like Wine and QEMU for UltraWin. The models come from Hugging Face under
> their own licences, named in the catalogue and shown before install.

### UltraCloud module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Cloud accounts, uploads and share links (Nextcloud / ownCloud, WebDAV, Dropbox, OneDrive, Google Drive; OAuth2 + PKCE) | (core only) — HTTP through UltraNet, accounts on UltraDatabase, secrets in UltraVault | (core only) — same siblings | (core only) — same siblings |
| Provider API JSON (via UltraCanvasJSON) | yyjson (bundled) | yyjson (bundled) | yyjson (bundled) |

> UltraCloud adds no third-party library of its own: every provider is written
> in-tree against the sibling modules. Provider plug-ins loaded at runtime
> (`UltraCloud_PluginInit`) bring their own dependencies, tracked with the
> plug-in.

### UltraCrypt module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Hashing, HMAC, AEAD, key derivation, secure random | libsodium (optional) | libsodium (optional) | libsodium (optional) |
| X.509 certificates, CMS (S/MIME's signed and enveloped data), PKCS #12 (`UltraCryptX509.h`); RSA and ECDSA P-256 signature checks (`UltraCryptPublicKey.h`: JWS RS256 / ES256) | OpenSSL 3 libcrypto (`libssl-dev`, optional) | OpenSSL 3 from vcpkg (`MacOS/deps/vcpkg.json`, optional) | OpenSSL 3 (MSYS2 `openssl`, optional) |

> OpenSSL is UltraCrypt's second backend, for the public-key infrastructure
> libsodium has nothing of; libsodium stays the backend of everything
> UltraCanvas encrypts of its own (`Docs/Modules/UltraCrypt/README.md` §5.11).
> UltraCrypt links libcrypto privately, so the installed package names no
> OpenSSL target for a consumer to find. Without OpenSSL 3 (the browser
> build, a system without it) the X.509 calls answer `BackendUnavailable`.

### UltraMail: signed and encrypted mail

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| S/MIME (sign, check, encrypt, decrypt; PKCS #12 import) | UltraCrypt's X.509 and CMS (OpenSSL 3, above) | UltraCrypt's X.509 and CMS | UltraCrypt's X.509 and CMS |
| OpenPGP (the user's GnuPG keyring and gpg-agent) | GPGME (`libgpgme-dev`) and GnuPG | GPGME from vcpkg (`MacOS/deps/vcpkg.json`, bundled with libassuan and libgpg-error); GnuPG the user's, from Homebrew (`brew install gnupg pinentry-mac`) or GPG Suite | GPGME (MSYS2 `gpgme`, which brings GnuPG); x64 only - not built on Windows on Arm, where GPGME ended the process |

> Both are optional and soft-failing (`UltraCrypt_IsX509Available()`,
> `ULTRAMAIL_HAVE_OPENPGP`): without one, a message in that form is shown as
> one this build cannot check, and the compose window does not offer it.
> GPGME is LGPL-2.1 and linked as the system's shared library; it starts the
> user's GnuPG (`gpg`, `gpg-agent`) as programs, so GnuPG must be installed for
> OpenPGP to work at run time (`OpenPgpAvailable()` says whether it is). On
> macOS it is looked for where Homebrew (Apple silicon and Intel), GPG Suite
> and MacPorts install it, since a Finder-started app's `PATH` has none of
> them; Homebrew's GnuPG also needs `pinentry-mac` named in
> `~/.gnupg/gpg-agent.conf` to ask for a passphrase outside a terminal.

> libsodium is optional to the *build* only: configure succeeds without it, but
> UltraCrypt then reports `BackendUnavailable` from every operation, and the
> features layered on it (the UCD document encryption envelope, the UltraVault
> file backend) refuse to run. SHA-1 is vendored in-tree (legacy-gated, for
> HOTP/TOTP interop) and needs no library.

### UltraDatabase module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Embedded SQL engine (Stage 1) | SQLite (system libsqlite3) | SQLite (system libsqlite3) | SQLite (system libsqlite3) |
| PostgreSQL driver | libpq (`libpq-dev`) | libpq when found (not in CI's vcpkg set) | libpq when found (not in CI's MSYS2 set) |
| MySQL / MariaDB driver | MariaDB Connector/C (`libmariadb-dev`), the shared library | Connector/C when found (not in CI's vcpkg set) | Connector/C when found (not in CI's MSYS2 set) |

> The build prefers the system libsqlite3 (pkg-config, then a plain
> `find_library`); when it is missing the `UltraDatabase` target is simply not
> built and the rest of the tree configures unchanged. The two server drivers
> are optional the same way: without libpq or libmariadb a connection to that
> engine reports its driver missing. Connector/C is LGPL-2.1 and linked only as
> the shared library - CMake asks for it by name and leaves the driver out
> when only `libmariadb.a` is there (`THIRD_PARTY_LICENSES.md`).

### Ultra Net module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Core protocols (HTTP/WS/FTP/TLS/DNS) | libcurl, OpenSSL | libcurl, OpenSSL | libcurl, OpenSSL |
| Native sockets / platform glue | POSIX sockets (glibc) | BSD sockets, Network.framework | Winsock2 (ws2_32) |
| Extra protocols (SMTP/MQTT/SSH/gRPC/…) | plugin-supplied (libs tracked separately) | plugin-supplied (libs tracked separately) | plugin-supplied (libs tracked separately) |
| JMAP mail plug-in (RFC 8620/8621) | nlohmann/json (bundled) | nlohmann/json (bundled) | nlohmann/json (bundled) |

> UltraNet's core (libcurl + OpenSSL) only covers the Tier-1 protocols; the
> SMTP / IMAP / MQTT / SSH / gRPC / LDAP / RTSP / … protocols are provided by
> plugins, whose backing libraries are tracked separately and not yet named.
> The JMAP plug-in is the exception: it runs entirely over the UltraNet HTTP
> core and needs only **nlohmann/json** ([json.nlohmann.me](https://json.nlohmann.me/),
> [github.com/nlohmann/json](https://github.com/nlohmann/json), MIT), vendored
> as a single header at `UltraCanvas/third_party/nlohmann/json.hpp`.

### UltraSite module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Content hashes of the assets, the inline scripts' Content-Security-Policy hashes | libsodium through UltraCrypt (optional; FNV-1a and no policy without it) | the same | the same |
| Compressed sizes for the budgets, the `.gz` copies | zlib (a core dependency) | zlib | zlib |
| The `.br` copies (`BuildOptions::precompress`) | Brotli's encoder, `libbrotlienc` (`libbrotli-dev`, optional) | `brotli` (optional) | MSYS2 `brotli` (optional) |
| Picture variants (`Builder::Picture`: AVIF, WebP) | libvips through the core's image library; AVIF needs libheif with an AV1 encoder | the same | the same |
| The preview server (`UltraSiteServer.h`) | UltraNet's sockets | the same | the same |

> Without Brotli the `.br` copies are left out and nothing else changes;
> without an AV1 encoder the pictures get WebP variants only, and the build
> says so.

### UltraVault module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Memory + encrypted-file backends (crypto via the UltraCrypt sibling) | (core only) | (core only) | (core only) |
| Planned native backends | libsecret (planned) | Keychain (planned) | Credential Manager (planned) |

### UltraWin module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Windows-app compatibility (Wine tier) | Wine ≥ 10 (optional, **runtime only** — spawned as child processes, never linked) | — (module not built) | — (module not built) |
| Component installer (VC++ runtimes, fonts, .NET, DXVK) | winetricks (optional, **runtime only** — spawned, never linked) | — | — |
| VM tier (Windows guest, Stage 2) | QEMU (qemu-system-x86_64 + qemu-img; optional, **runtime only** — spawned, never linked; KVM via the host kernel) | — | — |
| QMP control JSON | yyjson (bundled — the same vendored engine behind UltraCanvasJSON, built once as `uc-yyjson`) | — | — |
| RemoteApp client (VM tier) | FreeRDP 3 or 2 (optional, **linked** — the only linked UltraWin engine; Apache 2) | — | — |

> UltraWin is Linux / ULTRA OS only. Nothing is linked: the module probes for
> a `wine` binary at runtime and degrades gracefully
> (`UltraWin_GetCapabilities`) when none is installed, so Wine is not a build
> dependency and appears in no package manifest as required. The Stage 2 VM
> tier will add QEMU/KVM (runtime, child process) and FreeRDP (linked,
> Apache 2) — tracked when that stage lands.

### VideoFX module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Probe, decode, effects (libavfilter), encode, mux | FFmpeg ≥ 4.4 — libavformat, libavcodec, libavfilter, libavutil, libswscale (optional) | FFmpeg (optional) | FFmpeg (optional) |
| Face detection (slideshows keeping faces in shot) | OpenCV's frontal-face Haar cascade (bundled data; VideoFX's own evaluator, no OpenCV linked) | the same | the same |
| Project files (`.vfxproj`) | nlohmann/json (bundled, header only) | the same | the same |

> Found through pkg-config and linked as shared system libraries, never
> vendored; no FFmpeg type appears in a VideoFX public header. Without it the
> module builds from a stub (`VideoFX_IsAvailable()` is false, every call
> returns `NotAvailable`). Which codecs can be *written* depends on the FFmpeg
> build: H.264 needs libx264 or a platform encoder (VideoToolbox, Media
> Foundation), H.265 libx265, VP8/VP9 libvpx, AV1 SVT-AV1 / libaom / rav1e;
> MPEG-4, MJPEG, ProRes, FFV1, GIF, AAC, FLAC and PCM are FFmpeg's own.
> FFmpeg is LGPL 2.1+, but a `--enable-gpl` build (Debian / Ubuntu packages,
> anything with libx264 / libx265) is GPL — see `THIRD_PARTY_LICENSES.md`.

### VirtualFS module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Archive formats | libarchive | libarchive | libarchive |
| Compression | zlib; optional: libzstd, liblz4 | zlib; optional: libzstd, liblz4 | zlib; optional: libzstd, liblz4 |
| Planned providers (CHM/LIT, WIM, Brotli) | libmspack, wimlib, libbrotli (not yet wired) | libmspack, wimlib, libbrotli (not yet wired) | libmspack, wimlib, libbrotli (not yet wired) |

> The build degrades gracefully: configure succeeds without libarchive or
> zlib, the affected features are just compiled out with a warning. Zstandard
> and LZ4 are opt-in via `-DVIRTUALFS_USE_ZSTD=ON` / `-DVIRTUALFS_USE_LZ4=ON`
> (both default OFF). libmspack, wimlib, and libbrotli belong to the planned
> CHM/LIT, WIM, and Brotli providers and are not detected by the build yet.

### WasmHost module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| WebAssembly engine (compile, run, WASI preview 1) | wasmtime 49.0.2 C API (prebuilt, downloaded) | wasmtime 49.0.2 C API (opt-in, not yet built in CI) | wasmtime 49.0.2 C API for MSVC / GNU MinGW (opt-in); none for MSYS2 CLANG64 |

> Not a system package: `cmake/UltraCanvasWasmtime.cmake` downloads the
> release's prebuilt C API with FetchContent and checks its SHA-256, or takes
> an unpacked one from `ULTRACANVAS_WASMTIME_DIR`; no Rust toolchain is
> needed. Linked statically and privately - no wasmtime type appears in a
> WasmHost header. On by default on Linux (`ULTRACANVAS_ENABLE_WASM_HOST`);
> without it the module builds as a stub that reports there is no engine.
> The MSYS2 CLANG64 / CLANGARM64 builds (the `gnullvm` ABI) have no prebuilt
> library; building the `c-api` crate with Corrosion, as the Vectorizer plugin
> builds VTracer, is the way there. Used by UltraWeb.

---

*Part of ULTRA OS · Generated to accompany the UltraCanvas demo app's
"Dependencies & Third Party" screen.*

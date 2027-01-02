# UltraCanvas — Dependencies & Third-Party Libraries

Third-party libraries used by the **UltraCanvas** core and every additional
**ULTRA OS module** listed in the demo app, grouped per module. For each
component the libraries are listed per platform (Linux / macOS / Windows).

**Legend**

- **(bundled)** — vendored in-tree (compiled from sources shipped with UltraCanvas).
- **(optional)** — built only when the dependency / feature is present.
- **→ native** — the OS-native API/framework the cross-platform library wraps.
- **(core only)** — the module needs no extra third party beyond the UltraCanvas core.

> The vector converters (SVG, XAR, EPS, CDR, PDF, EMF, WMF, AI, DXF, and DWG
> reading) are intentionally **not** listed: they are written in-tree and use no
> third-party library.

Source of truth: every `CMakeLists.txt`, the vendored folders
(`UltraCanvas/third_party/`, `UltraCanvas/libspecific/`, `third_party/` inside a
plug-in, `media/fonts/`, `media/emoji/`), the package lists of CI
(`.github/workflows/build.yml`, `MacOS/deps/vcpkg.json`) and the third-party
`#include`s across the source tree. What is **bundled** also has an entry with
its copyright line in [`THIRD_PARTY_LICENSES.md`](../THIRD_PARTY_LICENSES.md),
which the SDK and the Linux, Windows and macOS packages carry.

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
  - [Vector formats plugin (optional)](#vector-formats-plugin-optional)
- [Demo application](#demo-application)
- [Additional ULTRA OS modules](#additional-ultra-os-modules)
  - [AudioFX module](#audiofx-module)
  - [FileLoader module](#fileloader-module)
  - [IODeviceManager module](#iodevicemanager-module)
  - [OCR module](#ocr-module)
  - [PixelFX module](#pixelfx-module)
  - [Smart Home module](#smart-home-module)
  - [Ultra AI module](#ultra-ai-module)
  - [UltraCloud module](#ultracloud-module)
  - [UltraCrypt module](#ultracrypt-module)
  - [UltraMail: signed and encrypted mail](#ultramail-signed-and-encrypted-mail)
  - [UltraDatabase module](#ultradatabase-module)
  - [UltraIM module](#ultraim-module)
  - [UltraLocalisation module](#ultralocalisation-module)
  - [Ultra Net module](#ultra-net-module)
  - [UltraRTC module](#ultrartc-module)
  - [UltraSite module](#ultrasite-module)
  - [UltraVault module](#ultravault-module)
  - [UltraWin module](#ultrawin-module)
  - [Vectorizer module](#vectorizer-module)
  - [VideoFX module](#videofx-module)
  - [VirtualFS module](#virtualfs-module)
  - [WasmHost module](#wasmhost-module)
- [Applications](#applications)
- [Servers](#servers)
- [Online data sources](#online-data-sources)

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
| Avahi (mDNS plug-in on Linux) | [avahi.org](https://avahi.org/) | [github.com/avahi/avahi](https://github.com/avahi/avahi) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| AVFoundation | [developer.apple.com](https://developer.apple.com/documentation/avfoundation) | — | — |
| Boost (headers; the CDR plugin) | [boost.org](https://www.boost.org/) | [github.com/boostorg/boost](https://github.com/boostorg/boost) | [BSL 1.0](https://spdx.org/licenses/BSL-1.0.html) |
| Bootstrap (with Popper; UltraStore Portal, bundled) | [getbootstrap.com](https://getbootstrap.com/) | [github.com/twbs/bootstrap](https://github.com/twbs/bootstrap) | [MIT](https://spdx.org/licenses/MIT.html) |
| brotli | [brotli.org](https://www.brotli.org/) | [github.com/google/brotli](https://github.com/google/brotli) | [MIT](https://spdx.org/licenses/MIT.html) |
| c-ares | [c-ares.org](https://c-ares.org/) | [github.com/c-ares/c-ares](https://github.com/c-ares/c-ares) | [MIT](https://spdx.org/licenses/MIT.html) |
| Cairo | [cairographics.org](https://www.cairographics.org/) | [gitlab.freedesktop.org/cairo/cairo](https://gitlab.freedesktop.org/cairo/cairo) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| cargo / rustc (Rust toolchain) | [rust-lang.org](https://www.rust-lang.org/) | [github.com/rust-lang/rust](https://github.com/rust-lang/rust) | — |
| CFITSIO (through libvips) | [heasarc.gsfc.nasa.gov/fitsio](https://heasarc.gsfc.nasa.gov/fitsio/) | [github.com/HEASARC/cfitsio](https://github.com/HEASARC/cfitsio) | [CFITSIO](https://spdx.org/licenses/CFITSIO.html) |
| cgif (through libvips) | [github.com/dloebl/cgif](https://github.com/dloebl/cgif) | [github.com/dloebl/cgif](https://github.com/dloebl/cgif) | [MIT](https://spdx.org/licenses/MIT.html) |
| CGL | [developer.apple.com](https://developer.apple.com/library/archive/documentation/GraphicsImaging/Conceptual/OpenGL-MacProgGuide/opengl_intro/opengl_intro.html) | — | — |
| Cocoa / AppKit | [developer.apple.com](https://developer.apple.com/documentation/appkit) | — | — |
| connectedhomeip (Matter's root certificates only, bundled) | [csa-iot.org/all-solutions/matter](https://csa-iot.org/all-solutions/matter/) | [github.com/project-chip/connectedhomeip](https://github.com/project-chip/connectedhomeip) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| CoreAudio | [developer.apple.com](https://developer.apple.com/documentation/coreaudio) | — | — |
| CoreText | [developer.apple.com](https://developer.apple.com/documentation/coretext/) | — | — |
| corrosion (corrosion-rs) | [corrosion-rs.github.io](https://corrosion-rs.github.io/corrosion/) | [github.com/corrosion-rs/corrosion](https://github.com/corrosion-rs/corrosion) | [MIT](https://spdx.org/licenses/MIT.html) |
| Credential Manager (Windows) | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/api/wincred/) | — | — |
| cryptography (Python; the servers) | [cryptography.io](https://cryptography.io/) | [github.com/pyca/cryptography](https://github.com/pyca/cryptography) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) or [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| CUPS | [openprinting.github.io/cups](https://openprinting.github.io/cups/) | [github.com/OpenPrinting/cups](https://github.com/OpenPrinting/cups) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| dav1d (through libheif) | [videolan.org/projects/dav1d.html](https://www.videolan.org/projects/dav1d.html) | [code.videolan.org/videolan/dav1d](https://code.videolan.org/videolan/dav1d) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| dingbat-to-unicode (tables only, bundled) | [github.com/mwilliamson/dingbat-to-unicode](https://github.com/mwilliamson/dingbat-to-unicode) | [github.com/mwilliamson/dingbat-to-unicode](https://github.com/mwilliamson/dingbat-to-unicode) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| Django (UltraStore Portal) | [djangoproject.com](https://www.djangoproject.com/) | [github.com/django/django](https://github.com/django/django) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| Dropzone (UltraStore Portal, bundled) | [dropzone.dev](https://www.dropzone.dev/) | [github.com/dropzone/dropzone](https://github.com/dropzone/dropzone) | [MIT](https://spdx.org/licenses/MIT.html) |
| ECMA-376 preset shape definitions (tables only, bundled) | [ecma-international.org](https://ecma-international.org/publications-and-standards/standards/ecma-376/) | — | Ecma copyright licence (use in conformant products) |
| EFF word list (ChatCube, bundled) | [eff.org/dice](https://www.eff.org/dice) | — | [CC BY 3.0 US](https://spdx.org/licenses/CC-BY-3.0-US.html) |
| EGL | [khronos.org/egl](https://www.khronos.org/egl/) | [github.com/KhronosGroup/EGL-Registry](https://github.com/KhronosGroup/EGL-Registry) | — |
| Enchant | [rrthomas.github.io/enchant](https://rrthomas.github.io/enchant/) | [github.com/rrthomas/enchant](https://github.com/rrthomas/enchant) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| FAAD2 (libfaad) | [github.com/knik0/faad2](https://github.com/knik0/faad2) | [github.com/knik0/faad2](https://github.com/knik0/faad2) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| FastAPI (the servers) | [fastapi.tiangolo.com](https://fastapi.tiangolo.com/) | [github.com/fastapi/fastapi](https://github.com/fastapi/fastapi) | [MIT](https://spdx.org/licenses/MIT.html) |
| fdk-aac | [github.com/mstorsjo/fdk-aac](https://github.com/mstorsjo/fdk-aac) | [github.com/mstorsjo/fdk-aac](https://github.com/mstorsjo/fdk-aac) | [Fraunhofer FDK AAC](https://spdx.org/licenses/FDK-AAC.html) |
| FFmpeg | [ffmpeg.org](https://ffmpeg.org/) | [git.ffmpeg.org/ffmpeg.git](https://git.ffmpeg.org/ffmpeg.git) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| FFTW3 (through libvips) | [fftw.org](https://www.fftw.org/) | [github.com/FFTW/fftw3](https://github.com/FFTW/fftw3) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| Firefox Translations models (data, downloaded on request) | [github.com/mozilla/translations](https://github.com/mozilla/translations) | [github.com/mozilla/translations](https://github.com/mozilla/translations) | [MPL 2.0](https://spdx.org/licenses/MPL-2.0.html) |
| FLAC (libFLAC) | [xiph.org/flac](https://xiph.org/flac/) | [github.com/xiph/flac](https://github.com/xiph/flac) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| fmt | [fmt.dev](https://fmt.dev/) | [github.com/fmtlib/fmt](https://github.com/fmtlib/fmt) | [MIT](https://spdx.org/licenses/MIT.html) |
| FontConfig | [freedesktop.org/wiki/Software/fontconfig](https://www.freedesktop.org/wiki/Software/fontconfig/) | [gitlab.freedesktop.org/fontconfig/fontconfig](https://gitlab.freedesktop.org/fontconfig/fontconfig) | [MIT](https://spdx.org/licenses/MIT.html) |
| FreeRDP (optional) | [freerdp.com](https://www.freerdp.com/) | [github.com/FreeRDP/FreeRDP](https://github.com/FreeRDP/FreeRDP) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| FreeType | [freetype.org](https://freetype.org/) | [gitlab.freedesktop.org/freetype/freetype](https://gitlab.freedesktop.org/freetype/freetype) | [FTL](https://spdx.org/licenses/FTL.html) |
| giflib (through Leptonica) | [giflib.sourceforge.net](https://giflib.sourceforge.net/) | [sourceforge.net/projects/giflib](https://sourceforge.net/projects/giflib/) | [MIT](https://spdx.org/licenses/MIT.html) |
| GLEW | [glew.sourceforge.net](https://glew.sourceforge.net/) | [github.com/nigels-com/glew](https://github.com/nigels-com/glew) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| GLib | [docs.gtk.org/glib](https://docs.gtk.org/glib/) | [gitlab.gnome.org/GNOME/glib](https://gitlab.gnome.org/GNOME/glib) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| GLX | [registry.khronos.org/OpenGL](https://registry.khronos.org/OpenGL/) | [github.com/KhronosGroup/OpenGL-Registry](https://github.com/KhronosGroup/OpenGL-Registry) | — |
| GnuPG (runtime, not linked) | [gnupg.org](https://www.gnupg.org/) | [dev.gnupg.org/source/gnupg](https://dev.gnupg.org/source/gnupg/) | [GPL 3](https://spdx.org/licenses/GPL-3.0-or-later.html) |
| GPGME (GnuPG Made Easy; UltraMail's OpenPGP) | [gnupg.org](https://www.gnupg.org/software/gpgme/) | [dev.gnupg.org/source/gpgme](https://dev.gnupg.org/source/gpgme/) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| GStreamer | [gstreamer.freedesktop.org](https://gstreamer.freedesktop.org/) | [gitlab.freedesktop.org/gstreamer/gstreamer](https://gitlab.freedesktop.org/gstreamer/gstreamer) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| GTK 3 | [gtk.org](https://www.gtk.org/) | [gitlab.gnome.org/GNOME/gtk](https://gitlab.gnome.org/GNOME/gtk) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| gumbo | [github.com/google/gumbo-parser](https://github.com/google/gumbo-parser) | [github.com/google/gumbo-parser](https://github.com/google/gumbo-parser) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| GutenPrint (runtime, not linked) | [gutenprint.sourceforge.net](http://gutenprint.sourceforge.net/) | [sourceforge.net/p/gimp-print/source](https://sourceforge.net/p/gimp-print/source/) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| HarfBuzz | [harfbuzz.github.io](https://harfbuzz.github.io/) | [github.com/harfbuzz/harfbuzz](https://github.com/harfbuzz/harfbuzz) | [MIT](https://spdx.org/licenses/MIT.html) |
| Highway | [google.github.io/highway](https://google.github.io/highway/) | [github.com/google/highway](https://github.com/google/highway) | [Apache 2.0](https://spdx.org/licenses/Apache-2.0.html) or [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| Hunspell | [hunspell.github.io](https://hunspell.github.io/) | [github.com/hunspell/hunspell](https://github.com/hunspell/hunspell) | GPL 2 or LGPL 2.1 or MPL 1.1 |
| ICA (ImageCaptureCore) | [developer.apple.com](https://developer.apple.com/documentation/imagecapturecore) | — | — |
| ICU | [icu.unicode.org](https://icu.unicode.org/) | [github.com/unicode-org/icu](https://github.com/unicode-org/icu) | [Unicode](https://spdx.org/licenses/Unicode-3.0.html) |
| ImageMagick | [imagemagick.org](https://imagemagick.org/) | [github.com/ImageMagick/ImageMagick](https://github.com/ImageMagick/ImageMagick) | [ImageMagick](https://spdx.org/licenses/ImageMagick.html) |
| Inter (font, bundled) | [rsms.me/inter](https://rsms.me/inter/) | [github.com/rsms/inter](https://github.com/rsms/inter) | [OFL 1.1](https://spdx.org/licenses/OFL-1.1.html) |
| jbig2dec | [jbig2dec.com](https://jbig2dec.com/) | [github.com/ArtifexSoftware/jbig2dec](https://github.com/ArtifexSoftware/jbig2dec) | [AGPL 3](https://spdx.org/licenses/AGPL-3.0-or-later.html) |
| Keychain Services (macOS) | [developer.apple.com](https://developer.apple.com/documentation/security/keychain_services) | — | — |
| KissFFT | [github.com/mborgerding/kissfft](https://github.com/mborgerding/kissfft) | [github.com/mborgerding/kissfft](https://github.com/mborgerding/kissfft) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| kvazaar (through libheif, Windows) | [github.com/ultravideo/kvazaar](https://github.com/ultravideo/kvazaar) | [github.com/ultravideo/kvazaar](https://github.com/ultravideo/kvazaar) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| LAME (libmp3lame) | [lame.sourceforge.io](https://lame.sourceforge.io/) | [sourceforge.net/projects/lame](https://sourceforge.net/projects/lame/) | [LGPL 2](https://spdx.org/licenses/LGPL-2.0-or-later.html) |
| Latin Modern Math | [gust.org.pl](https://www.gust.org.pl/projects/e-foundry/lm-math) | — | [LPPL](https://spdx.org/licenses/LPPL-1.3c.html) |
| LCMS2 (Little CMS) | [littlecms.com](https://www.littlecms.com/) | [github.com/mm2/Little-CMS](https://github.com/mm2/Little-CMS) | [MIT](https://spdx.org/licenses/MIT.html) |
| Leptonica | [leptonica.org](http://www.leptonica.org/) | [github.com/DanBloomberg/leptonica](https://github.com/DanBloomberg/leptonica) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| libarchive | [libarchive.org](https://www.libarchive.org/) | [github.com/libarchive/libarchive](https://github.com/libarchive/libarchive) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| libcdr | [wiki.documentfoundation.org](https://wiki.documentfoundation.org/DLP/Libraries/libcdr) | [github.com/LibreOffice/libcdr](https://github.com/LibreOffice/libcdr) | [MPL 2.0](https://spdx.org/licenses/MPL-2.0.html) |
| libcoap (CoAP plug-in) | [libcoap.net](https://libcoap.net/) | [github.com/obgm/libcoap](https://github.com/obgm/libcoap) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| libcurl | [curl.se/libcurl](https://curl.se/libcurl/) | [github.com/curl/curl](https://github.com/curl/curl) | [curl](https://spdx.org/licenses/curl.html) |
| libdatachannel (bundled) | [libdatachannel.org](https://libdatachannel.org/) | [github.com/paullouisageneau/libdatachannel](https://github.com/paullouisageneau/libdatachannel) | [MPL 2.0](https://spdx.org/licenses/MPL-2.0.html) |
| libde265 | [github.com/strukturag/libde265](https://github.com/strukturag/libde265) | [github.com/strukturag/libde265](https://github.com/strukturag/libde265) | [LGPL 3](https://spdx.org/licenses/LGPL-3.0-or-later.html) |
| libduckdb (the DuckDB driver; loaded at run time, not distributed) | [duckdb.org](https://duckdb.org/) | [github.com/duckdb/duckdb](https://github.com/duckdb/duckdb) | [MIT](https://spdx.org/licenses/MIT.html) |
| libheif | [github.com/strukturag/libheif](https://github.com/strukturag/libheif) | [github.com/strukturag/libheif](https://github.com/strukturag/libheif) | [LGPL 3](https://spdx.org/licenses/LGPL-3.0-or-later.html) |
| libiconv | [gnu.org/software/libiconv](https://www.gnu.org/software/libiconv/) | [git.savannah.gnu.org/cgit/libiconv.git](https://git.savannah.gnu.org/cgit/libiconv.git) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libimagequant (through libvips) | [pngquant.org/lib](https://pngquant.org/lib/) | [github.com/ImageOptim/libimagequant](https://github.com/ImageOptim/libimagequant) | [GPL 3](https://spdx.org/licenses/GPL-3.0-or-later.html) |
| libjpeg-turbo | [libjpeg-turbo.org](https://libjpeg-turbo.org/) | [github.com/libjpeg-turbo/libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libjuice (with libdatachannel, bundled) | [github.com/paullouisageneau/libjuice](https://github.com/paullouisageneau/libjuice) | [github.com/paullouisageneau/libjuice](https://github.com/paullouisageneau/libjuice) | [MPL 2.0](https://spdx.org/licenses/MPL-2.0.html) |
| libjxl | [jpeg.org/jpegxl](https://jpeg.org/jpegxl/) | [github.com/libjxl/libjxl](https://github.com/libjxl/libjxl) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libmongoc (the MongoDB driver) | [mongodb.com/docs/languages/c/c-driver/current](https://www.mongodb.com/docs/languages/c/c-driver/current/) | [github.com/mongodb/mongo-c-driver](https://github.com/mongodb/mongo-c-driver) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| libmspack | [cabextract.org.uk/libmspack](https://www.cabextract.org.uk/libmspack/) | [github.com/kyz/libmspack](https://github.com/kyz/libmspack) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libnsgif (inside libvips) | [netsurf-browser.org/projects/libnsgif](https://www.netsurf-browser.org/projects/libnsgif/) | [source.netsurf-browser.org/libnsgif.git](https://source.netsurf-browser.org/libnsgif.git/) | [MIT](https://spdx.org/licenses/MIT.html) |
| libogg | [xiph.org/ogg](https://xiph.org/ogg/) | [github.com/xiph/ogg](https://github.com/xiph/ogg) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libopusenc | [opus-codec.org](https://opus-codec.org/) | [github.com/xiph/libopusenc](https://github.com/xiph/libopusenc) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libpng | [libpng.org](http://www.libpng.org/pub/png/libpng.html) | [github.com/pnggroup/libpng](https://github.com/pnggroup/libpng) | [libpng 2](https://spdx.org/licenses/libpng-2.0.html) |
| LibRaw (through libvips, macOS) | [libraw.org](https://www.libraw.org/) | [github.com/LibRaw/LibRaw](https://github.com/LibRaw/LibRaw) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| LibreDWG (runtime, not linked) | [gnu.org/software/libredwg](https://www.gnu.org/software/libredwg/) | [github.com/LibreDWG/libredwg](https://github.com/LibreDWG/libredwg) | [GPL 3](https://spdx.org/licenses/GPL-3.0-or-later.html) |
| librevenge | [sourceforge.net/p/libwpd](https://sourceforge.net/p/libwpd/wiki/librevenge/) | [sourceforge.net/p/libwpd/librevenge](https://sourceforge.net/p/libwpd/librevenge/) | [MPL 2.0](https://spdx.org/licenses/MPL-2.0.html) |
| librsvg | [gnome.pages.gitlab.gnome.org/librsvg](https://gnome.pages.gitlab.gnome.org/librsvg/) | [gitlab.gnome.org/GNOME/librsvg](https://gitlab.gnome.org/GNOME/librsvg) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libsecret | [gnome.pages.gitlab.gnome.org](https://gnome.pages.gitlab.gnome.org/libsecret/) | [gitlab.gnome.org/GNOME/libsecret](https://gitlab.gnome.org/GNOME/libsecret) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libsodium | [libsodium.org](https://doc.libsodium.org/) | [github.com/jedisct1/libsodium](https://github.com/jedisct1/libsodium) | [ISC](https://spdx.org/licenses/ISC.html) |
| libsrtp (with libdatachannel, bundled) | [github.com/cisco/libsrtp](https://github.com/cisco/libsrtp) | [github.com/cisco/libsrtp](https://github.com/cisco/libsrtp) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libssh (SSH plug-in) | [libssh.org](https://www.libssh.org/) | [gitlab.com/libssh/libssh-mirror](https://gitlab.com/libssh/libssh-mirror) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libssh2 (SFTP in libcurl) | [libssh2.org](https://libssh2.org/) | [github.com/libssh2/libssh2](https://github.com/libssh2/libssh2) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libtiff | [simplesystems.org/libtiff](http://www.simplesystems.org/libtiff/) | [gitlab.com/libtiff/libtiff](https://gitlab.com/libtiff/libtiff) | [libtiff](https://spdx.org/licenses/libtiff.html) |
| libudev (systemd) | [systemd.io](https://systemd.io/) | [github.com/systemd/systemd](https://github.com/systemd/systemd) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libvips | [libvips.org](https://www.libvips.org/) | [github.com/libvips/libvips](https://github.com/libvips/libvips) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| libvorbis | [xiph.org/vorbis](https://xiph.org/vorbis/) | [github.com/xiph/vorbis](https://github.com/xiph/vorbis) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| libwebp | [developers.google.com/speed/webp](https://developers.google.com/speed/webp) | [chromium.googlesource.com/webm/libwebp](https://chromium.googlesource.com/webm/libwebp/) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| llama.cpp (+ ggml) | [github.com/ggml-org/llama.cpp](https://github.com/ggml-org/llama.cpp) | [github.com/ggml-org/llama.cpp](https://github.com/ggml-org/llama.cpp) | [MIT](https://spdx.org/licenses/MIT.html) |
| lz4 | [lz4.org](https://lz4.org/) | [github.com/lz4/lz4](https://github.com/lz4/lz4) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| Manrope (font, bundled) | [fonts.google.com/specimen/Manrope](https://fonts.google.com/specimen/Manrope) | [github.com/googlefonts/manrope](https://github.com/googlefonts/manrope) | [OFL 1.1](https://spdx.org/licenses/OFL-1.1.html) |
| MariaDB Connector/C (libmariadb; the MySQL / MariaDB driver) | [mariadb.com](https://mariadb.com/docs/connectors/mariadb-connector-c/) | [github.com/mariadb-corporation/mariadb-connector-c](https://github.com/mariadb-corporation/mariadb-connector-c) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| matio (through libvips) | [github.com/tbeu/matio](https://github.com/tbeu/matio) | [github.com/tbeu/matio](https://github.com/tbeu/matio) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| Media Foundation | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/medfound/microsoft-media-foundation-sdk) | — | — |
| MicroTeX | [github.com/NanoMichael/MicroTeX](https://github.com/NanoMichael/MicroTeX) | [github.com/NanoMichael/MicroTeX](https://github.com/NanoMichael/MicroTeX) | [MIT](https://spdx.org/licenses/MIT.html) |
| miniaudio | [miniaud.io](https://miniaud.io/) | [github.com/mackron/miniaudio](https://github.com/mackron/miniaudio) | [MIT-0](https://spdx.org/licenses/MIT-0.html) |
| miniz | [github.com/richgel999/miniz](https://github.com/richgel999/miniz) | [github.com/richgel999/miniz](https://github.com/richgel999/miniz) | [MIT](https://spdx.org/licenses/MIT.html) |
| mlkem-native (bundled) | [github.com/pq-code-package/mlkem-native](https://github.com/pq-code-package/mlkem-native) | [github.com/pq-code-package/mlkem-native](https://github.com/pq-code-package/mlkem-native) | Apache 2 or ISC or MIT |
| Moonshine Voice (UltraAI local text-to-speech, optional) | [github.com/moonshine-ai/moonshine](https://github.com/moonshine-ai/moonshine) | [github.com/moonshine-ai/moonshine](https://github.com/moonshine-ai/moonshine) | [MIT](https://spdx.org/licenses/MIT.html) |
| mujs | [mujs.com](https://mujs.com/) | [codeberg.org/ccxvii/mujs](https://codeberg.org/ccxvii/mujs) | [ISC](https://spdx.org/licenses/ISC.html) |
| MuPDF | [mupdf.com](https://mupdf.com/) | [github.com/ArtifexSoftware/mupdf](https://github.com/ArtifexSoftware/mupdf) | [AGPL 3](https://spdx.org/licenses/AGPL-3.0-or-later.html) |
| Net-SNMP (SNMP plug-in) | [net-snmp.org](http://www.net-snmp.org/) | [github.com/net-snmp/net-snmp](https://github.com/net-snmp/net-snmp) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| Network.framework | [developer.apple.com](https://developer.apple.com/documentation/network) | — | — |
| nlohmann/json | [json.nlohmann.me](https://json.nlohmann.me/) | [github.com/nlohmann/json](https://github.com/nlohmann/json) | [MIT](https://spdx.org/licenses/MIT.html) |
| Noto Color Emoji, Noto Emoji (fonts, bundled) | [fonts.google.com/noto](https://fonts.google.com/noto/specimen/Noto+Color+Emoji) | [github.com/googlefonts/noto-emoji](https://github.com/googlefonts/noto-emoji) | [OFL 1.1](https://spdx.org/licenses/OFL-1.1.html) |
| Noto Sans Myanmar (font, the Demo's, bundled) | [fonts.google.com/noto/specimen/Noto+Sans+Myanmar](https://fonts.google.com/noto/specimen/Noto+Sans+Myanmar) | [github.com/notofonts/myanmar](https://github.com/notofonts/myanmar) | [OFL 1.1](https://spdx.org/licenses/OFL-1.1.html) |
| ONNX Runtime (with Moonshine Voice) | [onnxruntime.ai](https://onnxruntime.ai/) | [github.com/microsoft/onnxruntime](https://github.com/microsoft/onnxruntime) | [MIT](https://spdx.org/licenses/MIT.html) |
| OpenCV frontal-face Haar cascade (data only, bundled) | [opencv.org](https://opencv.org/) | [github.com/opencv/opencv](https://github.com/opencv/opencv/tree/4.x/data/haarcascades) | Intel License Agreement (BSD 3 style) |
| OpenEXR (through libvips) | [openexr.com](https://openexr.com/) | [github.com/AcademySoftwareFoundation/openexr](https://github.com/AcademySoftwareFoundation/openexr) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| OpenGL | [opengl.org](https://www.opengl.org/) | [github.com/KhronosGroup/OpenGL-Registry](https://github.com/KhronosGroup/OpenGL-Registry) | — |
| OpenJPEG (openjp2) | [openjpeg.org](https://www.openjpeg.org/) | [github.com/uclouvain/openjpeg](https://github.com/uclouvain/openjpeg) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| OpenSlide (through libvips, Linux) | [openslide.org](https://openslide.org/) | [github.com/openslide/openslide](https://github.com/openslide/openslide) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| OpenSSL | [openssl.org](https://www.openssl.org/) | [github.com/openssl/openssl](https://github.com/openssl/openssl) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| Opus (libopus) | [opus-codec.org](https://opus-codec.org/) | [github.com/xiph/opus](https://github.com/xiph/opus) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| opusfile | [opus-codec.org](https://opus-codec.org/) | [github.com/xiph/opusfile](https://github.com/xiph/opusfile) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| Paho MQTT C (MQTT plug-in) | [eclipse.dev/paho](https://eclipse.dev/paho/) | [github.com/eclipse-paho/paho.mqtt.c](https://github.com/eclipse-paho/paho.mqtt.c) | [EPL 2.0](https://spdx.org/licenses/EPL-2.0.html) |
| Pango | [pango.gnome.org](https://pango.gnome.org/) | [gitlab.gnome.org/GNOME/pango](https://gitlab.gnome.org/GNOME/pango) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| Pillow (UltraStore Portal, font mirror) | [python-pillow.github.io](https://python-pillow.github.io/) | [github.com/python-pillow/Pillow](https://github.com/python-pillow/Pillow) | [MIT-CMU](https://spdx.org/licenses/MIT-CMU.html) |
| plog (with libdatachannel, bundled) | [github.com/SergiusTheBest/plog](https://github.com/SergiusTheBest/plog) | [github.com/SergiusTheBest/plog](https://github.com/SergiusTheBest/plog) | [MIT](https://spdx.org/licenses/MIT.html) |
| Poppler (through libvips, Linux) | [poppler.freedesktop.org](https://poppler.freedesktop.org/) | [gitlab.freedesktop.org/poppler/poppler](https://gitlab.freedesktop.org/poppler/poppler) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| PostgreSQL client library (libpq) | [postgresql.org](https://www.postgresql.org/) | [github.com/postgres/postgres](https://github.com/postgres/postgres) | [PostgreSQL](https://spdx.org/licenses/PostgreSQL.html) |
| PulseAudio | [freedesktop.org/wiki/Software/PulseAudio](https://www.freedesktop.org/wiki/Software/PulseAudio/) | [gitlab.freedesktop.org/pulseaudio/pulseaudio](https://gitlab.freedesktop.org/pulseaudio/pulseaudio) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| QEMU (runtime, not linked) | [qemu.org](https://www.qemu.org/) | [gitlab.com/qemu-project/qemu](https://gitlab.com/qemu-project/qemu) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| QOI (bundled) | [qoiformat.org](https://qoiformat.org/) | [github.com/phoboslab/qoi](https://github.com/phoboslab/qoi) | [MIT](https://spdx.org/licenses/MIT.html) |
| qrcodegen | [nayuki.io](https://www.nayuki.io/page/qr-code-generator-library) | [github.com/nayuki/QR-Code-generator](https://github.com/nayuki/QR-Code-generator) | [MIT](https://spdx.org/licenses/MIT.html) |
| QuartzCore | [developer.apple.com](https://developer.apple.com/documentation/quartzcore) | — | — |
| rabbitmq-c (AMQP plug-in) | [github.com/alanxz/rabbitmq-c](https://github.com/alanxz/rabbitmq-c) | [github.com/alanxz/rabbitmq-c](https://github.com/alanxz/rabbitmq-c) | [MIT](https://spdx.org/licenses/MIT.html) |
| rlottie | [github.com/Samsung/rlottie](https://github.com/Samsung/rlottie) | [github.com/Samsung/rlottie](https://github.com/Samsung/rlottie) | [MIT](https://spdx.org/licenses/MIT.html) |
| SANE | [sane-project.org](http://www.sane-project.org/) | [gitlab.com/sane-project/backends](https://gitlab.com/sane-project/backends) | [GPL 2](https://spdx.org/licenses/GPL-2.0-or-later.html) |
| signal-cli (UltraIM's Signal provider; runtime, not linked) | [github.com/AsamK/signal-cli](https://github.com/AsamK/signal-cli) | [github.com/AsamK/signal-cli](https://github.com/AsamK/signal-cli) | [GPL 3](https://spdx.org/licenses/GPL-3.0-only.html) |
| Speex (package, SDK: a GStreamer plugin's) | [speex.org](https://www.speex.org/) | [github.com/xiph/speex](https://github.com/xiph/speex) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| SQLite | [sqlite.org](https://www.sqlite.org/) | [github.com/sqlite/sqlite](https://github.com/sqlite/sqlite) | [public domain](https://spdx.org/licenses/blessing.html) |
| stb_image (BMP; in the browser also JPEG and GIF; bundled) | [github.com/nothings/stb](https://github.com/nothings/stb) | [github.com/nothings/stb](https://github.com/nothings/stb) | [MIT](https://spdx.org/licenses/MIT.html) or public domain |
| TDLib - Telegram Database Library (loaded at run time, not linked; the prebuilt 1.8.69 fetched at configure time by `cmake/UltraCanvasTdlib.cmake`) | [core.telegram.org/tdlib](https://core.telegram.org/tdlib) | [github.com/tdlib/td](https://github.com/tdlib/td) | [BSL 1.0](https://spdx.org/licenses/BSL-1.0.html) |
| tessdata_fast (language data, downloaded on request) | [tesseract-ocr.github.io/tessdoc/Data-Files.html](https://tesseract-ocr.github.io/tessdoc/Data-Files.html) | [github.com/tesseract-ocr/tessdata_fast](https://github.com/tesseract-ocr/tessdata_fast) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| Tesseract | [tesseract-ocr.github.io](https://tesseract-ocr.github.io/) | [github.com/tesseract-ocr/tesseract](https://github.com/tesseract-ocr/tesseract) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| TinyXML2 | [leethomason.github.io/tinyxml2](https://leethomason.github.io/tinyxml2/) | [github.com/leethomason/tinyxml2](https://github.com/leethomason/tinyxml2) | [zlib](https://spdx.org/licenses/Zlib.html) |
| TWAIN | [twain.org](https://www.twain.org/) | [github.com/twain](https://github.com/twain) | — |
| TweetNaCl (Z-Wave S2's X25519, bundled) | [tweetnacl.cr.yp.to](https://tweetnacl.cr.yp.to/) | [tweetnacl.cr.yp.to](https://tweetnacl.cr.yp.to/software.html) | public domain |
| Ubuntu fonts (bundled) | [design.ubuntu.com/font](https://design.ubuntu.com/font) | [launchpad.net/ubuntu-font-family](https://launchpad.net/ubuntu-font-family) | [UFL 1.0](https://spdx.org/licenses/Ubuntu-font-1.0.html) |
| unixODBC | [unixodbc.org](https://www.unixodbc.org/) | [github.com/lurcher/unixODBC](https://github.com/lurcher/unixODBC) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| usrsctp (with libdatachannel, bundled) | [github.com/sctplab/usrsctp](https://github.com/sctplab/usrsctp) | [github.com/sctplab/usrsctp](https://github.com/sctplab/usrsctp) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| Uvicorn (the servers) | [uvicorn.org](https://www.uvicorn.org/) | [github.com/Kludex/uvicorn](https://github.com/Kludex/uvicorn) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| V4L2 (Video4Linux2) | [docs.kernel.org](https://docs.kernel.org/userspace-api/media/v4l/v4l2.html) | [git.linuxtv.org/v4l-utils.git](https://git.linuxtv.org/v4l-utils.git) | — |
| visioncortex | [visioncortex.org](https://www.visioncortex.org/) | [github.com/visioncortex/visioncortex](https://github.com/visioncortex/visioncortex) | [MIT](https://spdx.org/licenses/MIT.html) |
| vodozemac (+ dalek, RustCrypto, prost crates) | [docs.rs/vodozemac](https://docs.rs/vodozemac) | [github.com/matrix-org/vodozemac](https://github.com/matrix-org/vodozemac) | [Apache 2](https://spdx.org/licenses/Apache-2.0.html) |
| VTracer | [visioncortex.org/vtracer-docs](https://www.visioncortex.org/vtracer-docs) | [github.com/visioncortex/vtracer](https://github.com/visioncortex/vtracer) | [MIT](https://spdx.org/licenses/MIT.html) |
| WASAPI | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi) | — | — |
| wasmtime | [wasmtime.dev](https://wasmtime.dev/) | [github.com/bytecodealliance/wasmtime](https://github.com/bytecodealliance/wasmtime) | [Apache 2 with LLVM exception](https://spdx.org/licenses/LLVM-exception.html) |
| WavPack (package, SDK: a GStreamer plugin's) | [wavpack.com](https://www.wavpack.com/) | [github.com/dbry/WavPack](https://github.com/dbry/WavPack) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| Wayland (libwayland, wlr-protocols) | [wayland.freedesktop.org](https://wayland.freedesktop.org/) | [gitlab.freedesktop.org/wayland/wayland](https://gitlab.freedesktop.org/wayland/wayland) | [MIT](https://spdx.org/licenses/MIT.html) |
| WGL | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/opengl/wgl-and-windows-reference) | — | — |
| WIA | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/wia/-wia-startpage) | — | — |
| wimlib | [wimlib.net](https://wimlib.net/) | [wimlib.net/git/wimlib](https://wimlib.net/git/wimlib) | [LGPL 3](https://spdx.org/licenses/LGPL-3.0-or-later.html) |
| Win32 API (gdi32 / user32 / comdlg32 / winspool) | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/api/) | — | — |
| Wine (runtime, not linked) | [winehq.org](https://www.winehq.org/) | [gitlab.winehq.org/wine/wine](https://gitlab.winehq.org/wine/wine) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| winetricks (runtime, not linked) | [wiki.winehq.org/Winetricks](https://wiki.winehq.org/Winetricks) | [github.com/Winetricks/winetricks](https://github.com/Winetricks/winetricks) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| Winsock2 (ws2_32) | [learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/winsock/windows-sockets-start-page-2) | — | — |
| X11 (libX11) | [x.org](https://www.x.org/) | [gitlab.freedesktop.org/xorg/lib/libX11](https://gitlab.freedesktop.org/xorg/lib/libX11) | [MIT](https://spdx.org/licenses/MIT.html) |
| Xcursor | [x.org](https://www.x.org/) | [gitlab.freedesktop.org/xorg/lib/libXcursor](https://gitlab.freedesktop.org/xorg/lib/libXcursor) | [MIT](https://spdx.org/licenses/MIT.html) |
| xkbcommon | [xkbcommon.org](https://xkbcommon.org/) | [github.com/xkbcommon/libxkbcommon](https://github.com/xkbcommon/libxkbcommon) | [MIT](https://spdx.org/licenses/MIT.html) |
| yyjson | [ibireme.github.io/yyjson](https://ibireme.github.io/yyjson/doc/doxygen/html/) | [github.com/ibireme/yyjson](https://github.com/ibireme/yyjson) | [MIT](https://spdx.org/licenses/MIT.html) |
| zbar | [zbar.sourceforge.net](https://zbar.sourceforge.net/) | [github.com/mchehab/zbar](https://github.com/mchehab/zbar) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| zlib | [zlib.net](https://zlib.net/) | [github.com/madler/zlib](https://github.com/madler/zlib) | [zlib](https://spdx.org/licenses/Zlib.html) |
| zstd | [facebook.github.io/zstd](https://facebook.github.io/zstd/) | [github.com/facebook/zstd](https://github.com/facebook/zstd) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |

> **Bundled** (vendored in-tree): qrcodegen, miniz, KissFFT, miniaudio, yyjson,
> nlohmann/json, QOI, stb_image, mlkem-native, TweetNaCl, libcdr (patched),
> libdatachannel with libjuice, usrsctp, libsrtp and plog, curl (used where the
> system's libcurl has no WebSocket support), rlottie (used where the system has
> none), the fonts, and data: OpenCV's frontal-face Haar cascade, the EFF word
> list, Matter's root certificates, the dingbat-to-unicode tables, ECMA-376's
> preset shape definitions. The links
> above point to their upstream projects for reference and updates.
>
> A licence marked *through libvips* or *through libheif* belongs to a library
> UltraCanvas never calls itself: the packages carry it because the
> distribution's libvips or libheif was built with it.

---

## UltraCanvas (core)

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| 2D graphics rendering | Cairo | Cairo | Cairo |
| Text layout & shaping | Pango, HarfBuzz, FreeType | Pango, HarfBuzz, FreeType | Pango, HarfBuzz, FreeType |
| Font discovery | FontConfig | CoreText | FontConfig |
| Native windowing & cursors | X11, Xcursor; Wayland and xkbcommon (optional) | Cocoa, QuartzCore | Win32 (gdi32, user32) |
| Native dialogs & printing | GTK 3 | Cocoa (AppKit) | Win32 (comdlg32) |
| Core utilities | GLib | GLib | GLib |
| XML parsing (SVG/config/ODS) | TinyXML2 | TinyXML2 | TinyXML2 |
| String formatting | fmt | fmt | fmt |
| Image processing & resize | libvips | libvips | libvips |
| Bitmap codecs (via libvips) | libpng, libjpeg-turbo, libtiff, libwebp | libpng, libjpeg-turbo, libtiff, libwebp | libpng, libjpeg-turbo, libtiff, libwebp |
| GIF / HEIF / AVIF (via libvips) | libnsgif, cgif, libheif (+ libde265, aom) | libnsgif, libheif (+ libde265, aom): reads HEIC, reads and writes AVIF; no HEIC writing - its encoder, x265, is GPL and kept out of the core | libnsgif, libheif (+ libde265, aom, dav1d, kvazaar): reads and writes HEIC and AVIF. MSYS2's libheif links x265 and x264 (GPL), so CI rebuilds the same release without them and kvazaar (BSD) writes HEIC, 4:2:0 only |
| JPEG XL (via libvips) | libjxl, where the distribution's libvips has it (Ubuntu 24.04 does, 22.04 does not) | libjxl (+ brotli, Highway) | libjxl (+ brotli, Highway), through libvips' `vips-jxl` module |
| BMP / PCX coders (via libvips) | BMP: stb_image (bundled); PCX: ImageMagick | the same | the same |
| SVG rendering | librsvg (optional; libvips' own loader without it) | librsvg (optional) | librsvg (optional) |
| Other parts of the packaged libvips | FFTW3 (GPL 2), Poppler (GPL 2), libimagequant (GPL 3), OpenEXR, matio, CFITSIO, OpenSlide (Ubuntu's libvips) | FFTW3 (GPL 2), OpenEXR, matio, CFITSIO, LibRaw (`MacOS/deps/ports/libvips`) | what MSYS2 builds its libvips with |
| Password-protected PDF pages with a libvips older than 8.13 | Poppler (`poppler-glib`, Ubuntu 22.04 only) | — | — |
| QOI images | QOI (bundled, `UltraCanvas/libspecific/Cairo/qoi.h`) | QOI (bundled) | QOI (bundled) |
| Audio playback & capture | miniaudio (bundled) → ALSA / PulseAudio | miniaudio (bundled) → CoreAudio | miniaudio (bundled) → WASAPI |
| Audio encode FLAC / OGG / Opus / MP3, decode OGG / Opus | libFLAC, libvorbis + libogg, libopusenc + opusfile, LAME (all optional) | libFLAC, libvorbis + libogg, libopusenc + opusfile, LAME (all optional) | libFLAC, libvorbis + libogg, libopusenc + opusfile, LAME (all optional) |
| Audio decode AAC (.m4a / .aac) | FAAD2 or fdk-aac (optional), else GStreamer with gst-libav (LGPL 2.1, over FFmpeg; both in the package) | FAAD2 or fdk-aac (optional), else AudioToolbox (system) | FAAD2 or fdk-aac (optional), else Media Foundation (system) |
| Audio decode M4A-ALAC | GStreamer with gst-libav (in the package) | AudioToolbox (system) | Media Foundation (system) |
| Audio decode WMA / MKA | GStreamer (optional) | — | Media Foundation (system) |
| Audio decode AC-3, DTS, AMR, Speex, WavPack, Monkey's Audio, Musepack, True Audio, RealAudio, `.au`, tracker music | GStreamer (optional; the package has the plugins for all but RealAudio and tracker music) | — | — |
| Audio decode AIFF | miniaudio (bundled) | miniaudio (bundled) | miniaudio (bundled) |
| Video playback & capture | GStreamer (optional) | AVFoundation (optional) | Media Foundation (optional) |
| OpenGL 3D surface | OpenGL, EGL / GLX (optional) | OpenGL, CGL (optional) | OpenGL, GLEW / WGL (optional) |
| QR / barcode decoding (also Android and iOS) | zbar (optional) | zbar (optional) | zbar (optional) |
| QR code generation | qrcodegen (bundled) | qrcodegen (bundled) | qrcodegen (bundled) |
| ZIP for ODS / XLSX I/O | miniz (bundled) | miniz (bundled) | miniz (bundled) |
| JSON parsing (UltraCanvasJSON) | yyjson (bundled) | yyjson (bundled) | yyjson (bundled) |
| FFT / spectrogram | KissFFT (bundled) | KissFFT (bundled) | KissFFT (bundled) |
| Fonts in every package (`media/fonts/`) | Ubuntu fonts, Inter, Manrope | Ubuntu fonts, Inter, Manrope | Ubuntu fonts, Inter, Manrope |
| Emoji fonts (`media/emoji/`) | Noto Color Emoji, Noto Emoji | Apple Color Emoji (system) | Noto Color Emoji, Noto Emoji |
| Spell checking | enchant-2 (optional) → Hunspell/Aspell/Nuspell | NSSpellChecker (system) | ISpellChecker, Windows 8+ (system) |
| Spell checking fallback | Hunspell (optional) | Hunspell (optional) | Hunspell (optional) |

On **iOS** the OpenGL 3D surface is ANGLE (optional): OpenGL ES 3 and EGL
translated to Metal, built static into the iOS sysroot from the overlay port in
`UltraCanvas/OS/iOS/packaging/ports/angle` (`scripts/ios-bootstrap-sysroot.sh
--with-gl`). iOS's own OpenGL ES is deprecated; see
[UltraCanvas/iOSPortInvestigation.md](UltraCanvas/iOSPortInvestigation.md) §5.

The **browser** build (WebAssembly) compiles its libraries from source for the
page - `UltraCanvas/OS/WASM/build-wasm-sysroot.sh`: Cairo with pixman, Pango,
HarfBuzz, FriBidi, FreeType, FontConfig, GLib, libffi, expat, PCRE2, zlib-ng,
libpng, libjpeg-turbo, libwebp, libtiff, libvips, TinyXML2 and libsodium - and
decodes JPEG, BMP and GIF with the bundled stb_image where libvips is left out
(the single-threaded build).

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
| CorelDRAW import | libcdr (bundled and patched), librevenge, librevenge-stream, Boost (headers), LCMS2, ICU | the same | the same (librevenge, LCMS2, ICU and Boost from MSYS2) |

### Vector formats plugin (optional)

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Converters: SVG, XAR, EPS, CDR, PDF, EMF, WMF, AI, DXF (read & write), DWG (read, R13-R2018) | (core only) - written in-tree, over TinyXML2 and zlib | (core only) | (core only) |
| DWG write (via DXF) | LibreDWG's `dxf2dwg` (optional, **runtime only**, never linked) | the same | the same |

---

## Demo application

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| App icon → .exe (build tool) | – (Windows only) | – (Windows only) | ImageMagick (`magick` CLI) |
| Font of the Myanmar sample | Noto Sans Myanmar (bundled) | Noto Sans Myanmar (bundled) | Noto Sans Myanmar (bundled) |
| Sample music | "The Mountain" by Dmitrii Kolesnikov, from Pixabay (Pixabay Content License) | the same | the same |

---

## Additional ULTRA OS modules

### AudioFX module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Audio effects | KissFFT (bundled) | KissFFT (bundled) | KissFFT (bundled) |

> The effects (`Docs/Modules/AudioFX/`) are written in-tree; the noise reduction
> and the time stretch take their Fourier transform from KissFFT, the copy the
> spectrogram uses.
> Sound files are read and written by what decodes and encodes audio for the whole
> framework, in the core table above. For the planned spectrum analysis FFTW3 is
> GPL, so KissFFT (BSD, already bundled) is the one to use.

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

### OCR module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Text recognition | Tesseract 5 (`libtesseract-dev`) with Leptonica | Tesseract 5 with Leptonica (vcpkg) | Tesseract 5 with Leptonica (MSYS2) |
| Language data (`*.traineddata`) | tessdata_fast, downloaded when a language is first used; else the system's | the same | the same |

> Nothing of the language data is in the packages. A second engine on ONNX
> Runtime is planned and has no code yet.
> See `Docs/Modules/OCR/` for the engine choice and the language catalogue.

### PixelFX module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Image effects | libvips | libvips | libvips |

### Smart Home module

The engine, the public API and the dashboard widgets need nothing beyond the
core. Each protocol backend is a separate CMake option, and **all five are ON
by default**: none needs a third party. Matter's controller stack and its
crypto, Thread's border-router discovery over mDNS, ASH/EZSP for Zigbee, the
Z-Wave Serial API and KNXnet/IP are all implemented in-tree, so a default
build of this module links no third-party library. What it carries is one small
bundled file of code and one of data (the last row).

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Engine, public API, dashboard widgets | (core only) | (core only) | (core only) |
| Matter backend (`ULTRACANVAS_SMARTHOME_MATTER`, default ON) | (core only) — controller, PASE/CASE, Interaction Model and crypto (SHA-256, HKDF, PBKDF2, AES-CCM, P-256) in-tree under `SmartHome/protocols/Matter/stack/`; needs devices on the home's IP network at run time | (core only) | `bcrypt` (system; random numbers) |
| Thread backend (`ULTRACANVAS_SMARTHOME_THREAD`, default ON) | (core only) — finds the home's Thread border routers over mDNS (`SmartHome/protocols/Shared/`); its devices are reached as Matter devices | (core only) | (core only) |
| Zigbee backend (`ULTRACANVAS_SMARTHOME_ZIGBEE`, default ON) | (core only) — ASH and EZSP implemented in-tree; needs a serial NCP at run time | same | same |
| Z-Wave backend (`ULTRACANVAS_SMARTHOME_ZWAVE`, default ON) | (core only) — the controller's Serial API and S0/S2 security (AES, CMAC, CCM, X25519; uses the Matter stack's random numbers) implemented in-tree; needs a Z-Wave USB stick at run time | (core only) | `advapi32` (system; lists the COM ports), `bcrypt` (system; random numbers) |
| Data and code the backends carry | connectedhomeip's Matter root certificates (data), TweetNaCl (X25519 for Z-Wave S2), both bundled | the same | the same |
| KNX backend (`ULTRACANVAS_SMARTHOME_KNX`, default ON) | (core only) — KNXnet/IP over sockets; a gateway counts as there once one answers a search at start | (core only) | (core only) |

> **No connectedhomeip, OpenThread or mbedTLS any more.** The Matter backend
> used to link a built connectedhomeip and the Thread backend OpenThread, both
> with their own mbedTLS, and both were OFF by default because neither SDK is
> packaged. Matter is now a controller written from the specification on the
> framework's own sockets, and its public-key crypto (P-256 ECDSA and ECDH,
> the X.509 its device attestation needs) is in `MatterCrypto.cpp`, checked
> against published test vectors (`SmartHomeMatterCrypto`) and, end to end,
> against matter.js. UltraCrypt is not involved: it stays on libsodium, which
> has no P-256.

> **What the Matter backend reaches.** Devices already on the home's IP
> network: ones that joined it over Wi-Fi or Ethernet, Thread devices behind a
> border router, and any device shared from another Matter app (which opens a
> pairing window for exactly this). Devices that still need their Wi-Fi or
> Thread credentials over Bluetooth are not reached. Device attestation is
> checked all the way up to a Matter root (PAA) from the official list, which
> is built into the program (`MatterTrustStoreData.cpp`, generated by
> `scripts/generate_matter_trust_store.py` from connectedhomeip's mirror of
> the CSA Distributed Compliance Ledger); the certification declaration is
> checked against the CSA's signing keys the same way.
> The controller's fabric - its keys and the devices on it - is kept in
> `matter-fabric.bin` in the SmartHome data directory, readable by its owner
> only.

> **Z-Wave no longer uses OpenZWave.** It was the one LGPL component here; the
> backend now speaks the controller's Serial API itself
> (`SmartHome/protocols/ZWave/serialapi/`), so nothing is linked for it and
> there is no relinking obligation to watch.
>
> **Z-Wave security is in-tree too.** S0 (door locks from before 2017) and S2
> (Unauthenticated, Authenticated and Access Control, with the device's PIN
> asked for at inclusion) are in `SmartHome/protocols/ZWave/security/`, checked
> against RFC 4493, RFC 7748 and frames recorded from zwave-js
> (`SmartHomeZWaveSecurity`). The network keys are kept in
> `zwave-<home id>.keys` in the SmartHome data directory, readable by its
> owner only.

### Ultra AI module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Interfaces, registry, mock + shared adapter infrastructure (uses UltraNet / UltraVault siblings) | (core only) | (core only) | (core only) |
| Anthropic adapter JSON (`ULTRAAI_ADAPTER_ANTHROPIC`, default ON) | vendored nlohmann/json | vendored nlohmann/json | vendored nlohmann/json |
| Local llama.cpp adapter (`ULTRAAI_ADAPTER_LLAMACPP`, default OFF) | llama.cpp + ggml (FetchContent, pinned commit) | llama.cpp + ggml (FetchContent, pinned commit) | llama.cpp + ggml (FetchContent, pinned commit) |
| Local text-to-speech adapter (`ULTRAAI_ADAPTER_MOONSHINE`, default OFF) | Moonshine Voice with ONNX Runtime (prebuilt archive fetched at configure time, SHA-256 checked) | the same | the same |
| Offline translation adapter (`UltraAI/adapters/marian`), ChatCube's *Translate* and the demo app's *Translation* page | Firefox Translations models (data, MPL 2.0; **downloaded only when the user asks**, from a release of this repository, else from Hugging Face); the engine that runs them is in-tree | the same | the same |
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
| Post-quantum key exchange (ML-KEM-768) | mlkem-native (bundled) | mlkem-native (bundled) | mlkem-native (bundled) |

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
| ODBC driver (SQL Server and any other ODBC source) | unixODBC (`unixodbc-dev`); the database's own ODBC driver - Microsoft's or FreeTDS for SQL Server - is the user's to install | unixODBC or iODBC when found | ODBC (system, `odbc32`) |
| MongoDB driver | libmongoc 1.x with libbson (`libmongoc-dev`) | libmongoc when found | libmongoc when found |
| DuckDB driver | libduckdb 1.4 or later, loaded at run time (no Ubuntu package: [duckdb.org](https://duckdb.org/docs/installation/)) | the same (Homebrew `duckdb`) | the same, `duckdb.dll` (MSYS2 `duckdb`) |

> The build prefers the system libsqlite3 (pkg-config, then a plain
> `find_library`); when it is missing the `UltraDatabase` target is simply not
> built and the rest of the tree configures unchanged. The server drivers
> are optional the same way: without its client library a connection to that
> engine reports its driver missing. Connector/C is LGPL-2.1 and linked only as
> the shared library - CMake asks for it by name and leaves the driver out
> when only `libmariadb.a` is there (`THIRD_PARTY_LICENSES.md`). DuckDB is no
> build dependency at all: the driver declares the C functions it calls itself
> (`UltraDatabaseDuckdbApi.h`) and looks for the library when the first
> connection opens. No package brings it - it is 60 to 135 MB; CI fetches it
> for the tests (`scripts/ci-fetch-duckdb.sh`).

### UltraIM module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Telegram provider | TDLib's libtdjson (downloaded by `cmake/UltraCanvasTdlib.cmake`, loaded at run time, not linked) | the same | the same |
| Signal provider | signal-cli (**runtime only**, started as a program) | the same | the same |
| Matrix end-to-end encryption (Olm / Megolm) | vodozemac 0.11 (Rust, built with Cargo through Corrosion; `ULTRAIM_MATRIX_E2EE`, default ON) | the same | the same |
| ChatCube's sticker animations | rlottie (the system's, else the bundled copy) | the same | the same |
| ChatCube Direct's spare key | EFF word list (bundled data) | the same | the same |
| ChatCube Direct, Matrix, Mastodon, Mattermost, Zulip, XMPP, IRC | (core only) - written in-tree over UltraNet | (core only) | (core only) |

### UltraLocalisation module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Translation catalogues (JSON) | yyjson (bundled) | yyjson (bundled) | yyjson (bundled) |

### Ultra Net module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Core protocols (HTTP/WS/FTP/TLS/DNS) | libcurl (the system's, or the bundled 8.21.0 where that has no WebSocket support), OpenSSL | libcurl (the system's, with Apple's TLS) | libcurl (MSYS2 `curl-winssl`: Schannel, the system's TLS) |
| DNS without blocking | c-ares (optional) | c-ares (optional) | c-ares (optional) |
| SFTP | libssh2, inside libcurl | where the system's libcurl has it | libssh2, inside libcurl |
| Mail text in any charset | iconv (glibc) | libiconv | libiconv |
| Native sockets / platform glue | POSIX sockets (glibc) | BSD sockets, Network.framework | Winsock2 (ws2_32) |
| Extra protocols (SMTP/MQTT/SSH/gRPC/…) | plug-ins, see below | plug-ins, see below | plug-ins, see below |
| JMAP mail plug-in (RFC 8620/8621) | nlohmann/json (bundled) | nlohmann/json (bundled) | nlohmann/json (bundled) |

UltraNet's core covers the Tier-1 protocols; the others are plug-ins
(`UltraCanvas/Plugins/UltraNet/`). Most run on libcurl or are written in-tree.
Those with a library of their own, each optional - without it that one plug-in
reports that it is not available:

| Plug-in | Library | License |
|---|---|---|
| MQTT | Paho MQTT C (`libpaho-mqtt-dev`) | [EPL 2.0](https://spdx.org/licenses/EPL-2.0.html) |
| AMQP | rabbitmq-c (`librabbitmq-dev`) | [MIT](https://spdx.org/licenses/MIT.html) |
| CoAP | libcoap (`libcoap3-dev`) | [BSD 2](https://spdx.org/licenses/BSD-2-Clause.html) |
| SNMP | Net-SNMP (`libsnmp-dev`) | [BSD 3](https://spdx.org/licenses/BSD-3-Clause.html) |
| SSH | libssh (`libssh-dev`) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| mDNS | Avahi (`libavahi-client-dev`) on Linux; Bonjour on macOS and DNS-SD on Windows (system) | [LGPL 2.1](https://spdx.org/licenses/LGPL-2.1-or-later.html) |
| JMAP | nlohmann/json (bundled, `UltraCanvas/third_party/nlohmann/json.hpp`) | [MIT](https://spdx.org/licenses/MIT.html) |

### UltraRTC module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| WebRTC: ICE, DTLS, SCTP data channels, SRTP media | libdatachannel with libjuice, usrsctp, libsrtp and plog (vendored under `UltraCanvas/third_party/libdatachannel`, built statically, linked privately) | the same | the same |
| DTLS | OpenSSL (the module is built only where OpenSSL is found; elsewhere every call reports `Unsupported`) | OpenSSL | OpenSSL |
| Audio of a call | Opus (optional; no sound without it) | Opus (optional) | Opus (optional) |
| Video of a call (VP8) | FFmpeg's libavcodec with libvpx, and libswscale (optional; no picture without them) | FFmpeg (optional, in no package) | FFmpeg (optional) |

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

### Vectorizer module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| Bitmap-to-SVG tracing | VTracer (Rust, built with Cargo through Corrosion) | the same | the same |

> Building the plugin needs a Rust toolchain (`cargo`); see
> `Docs/Modules/Vectorizer/README.md` §6.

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
| Compression | zlib; optional: libzstd, liblz4, libbrotli | zlib; optional: libzstd, liblz4, libbrotli | zlib; optional: libzstd, liblz4, libbrotli |
| Planned providers (CHM/LIT, WIM) | libmspack, wimlib (not yet wired) | libmspack, wimlib (not yet wired) | libmspack, wimlib (not yet wired) |

> The build degrades gracefully: configure succeeds without libarchive or
> zlib, the affected features are just compiled out with a warning. Zstandard,
> LZ4 and Brotli are opt-in via `-DVIRTUALFS_USE_ZSTD=ON`,
> `-DVIRTUALFS_USE_LZ4=ON` and `-DVIRTUALFS_USE_BROTLI=ON` (all default OFF).
> libmspack and wimlib belong to the planned CHM/LIT and WIM providers and are
> not detected by the build yet.

### WasmHost module

| Purpose | Linux | macOS | Windows |
|---|---|---|---|
| WebAssembly engine (compile, run, WASI preview 1) | wasmtime 49.0.2 C API (prebuilt, downloaded) | wasmtime 49.0.2 C API (opt-in, not yet built in CI) | wasmtime 49.0.2 C API: built from its source release with Rust on MSYS2 CLANG64 / CLANGARM64 (on by default); prebuilt for MSVC / GNU MinGW |

> Not a system package: `cmake/UltraCanvasWasmtime.cmake` downloads the
> release's prebuilt C API with FetchContent and checks its SHA-256, or takes
> an unpacked one from `ULTRACANVAS_WASMTIME_DIR`. Linked statically and privately - no wasmtime type appears in a
> WasmHost header. On by default on Linux and with MinGW (`ULTRACANVAS_ENABLE_WASM_HOST`);
> without it the module builds as a stub that reports there is no engine.
> For the MSYS2 CLANG64 / CLANGARM64 builds (the `gnullvm` ABI) there is no
> prebuilt library, so the C API is built from wasmtime's source release, which
> needs a Rust toolchain. In a browser the engine is the browser's own. Used by
> UltraWeb.

---

## Applications

Libraries an application links or runs beyond the modules above:

| Application | Libraries and data |
|---|---|
| ChatCube | rlottie (sticker animations), EFF word list (bundled data) |
| UltraMail | GPGME (optional) with the user's GnuPG (runtime only); the mail servers of known providers from the Thunderbird ISPDB (online) |
| Texter, UltraViewer and every app that opens Word documents | dingbat-to-unicode's tables (symbol fonts; bundled data) |
| Every app that draws slides (UltraOffice, UltraViewer, the Demo) | ECMA-376's preset shape definitions (shapes' outlines and text areas; bundled data) |

## Servers

The servers in `Server/` are Python programs; their packages come from PyPI
(`requirements.txt` of each) and are in no UltraCanvas package.

| Server | Libraries |
|---|---|
| `ChatCubeRelay`, `OAuthCallback`, `UltraAIModelServer` | FastAPI, Uvicorn, cryptography; optional: opentelemetry-api (Apache 2), HTTPX (BSD 3), python-multipart (Apache 2) |
| `UltraStorePortal` | Django, Pillow, cryptography; optional: gunicorn (MIT), psycopg (LGPL 3), mysqlclient (GPL 2). In its pages: Bootstrap 5.3.9 with Popper, Dropzone 6.3.5 (bundled) |
| `FontMirror` | cryptography, Pillow; the fonts it mirrors are Google Fonts' |

## Online data sources

What an application asks for over the network. Nothing here is in a package;
each source has its own terms, and where one asks to be named, the application
names it next to the data.

| Purpose | Source | Used by | Terms |
|---|---|---|---|
| Maps, search for places | [OpenStreetMap](https://www.openstreetmap.org/copyright) tiles, [Nominatim](https://nominatim.org/) | `UltraCanvasMapView`, ChatCube's *Location* | Data ODbL 1.0, "© OpenStreetMap contributors"; the tile and Nominatim usage policies |
| Weather, places, air quality | [Open-Meteo](https://open-meteo.com/en/terms) (air quality: Copernicus CAMS) | UltraDesktop | Data CC BY 4.0; **the free service is for non-commercial use** |
| Pictures of the Earth | [NASA GIBS](https://earthdata.nasa.gov/gibs), [EUMETSAT](https://view.eumetsat.int/), [Japan Meteorological Agency](https://www.data.jma.go.jp/mscweb/data/himawari/) and [its web map](https://www.jma.go.jp/bosai/map.html#contents=himawari) | UltraDesktop's Earth card | see `THIRD_PARTY_LICENSES.md` |
| CO2 levels | [NOAA, Global Monitoring Laboratory](https://gml.noaa.gov/ccgg/trends/) | UltraDesktop's CO2 card | see `THIRD_PARTY_LICENSES.md` |
| Share prices | [Yahoo Finance](https://finance.yahoo.com/) (not an official interface), [Finnhub](https://finnhub.io/) (with the user's own key) | UltraDesktop's stocks widget | the provider's |
| News | [BBC News](https://www.bbc.co.uk/news) (the preset feed), any feed the user enters | UltraDesktop | the publisher's |
| Fonts to install | [Google Fonts](https://fonts.google.com/), directly or through the ULTRA OS font mirror | FontFinder | each font's own open licence |
| AI models | [Hugging Face](https://huggingface.co/) | UltraAI | each model's own, shown before it is installed |
| Translation models | A release of this repository, else [Hugging Face](https://huggingface.co/) | ChatCube | MPL 2.0 (Mozilla) |
| Check of a VAT number | [VIES](https://ec.europa.eu/taxation_customs/vies/) (European Commission), [BZSt](https://www.bzst.de/) | UltraFIBU | the authorities' |
| Mail servers of a provider | [Thunderbird ISPDB](https://wiki.mozilla.org/Thunderbird:Autoconfiguration) | UltraMail | the project's |

The AI services UltraAI can talk to with the user's own key are listed in
`THIRD_PARTY_LICENSES.md`.

---

*Part of ULTRA OS · Generated to accompany the UltraCanvas demo app's
"Dependencies & Third Party" screen.*

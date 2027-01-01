// Apps/DemoApp/UltraCanvasDependenciesExamples.cpp
// Dependencies & Third-Party libraries table for the UltraCanvas core and the
// additional ULTRA OS modules listed in this demo app. Rendered entirely with
// UltraCanvas GUI elements (UltraCanvasContainer / UltraCanvasLabel) and the
// UltraCanvasListView multi-column element.
//
// The list is grouped PER MODULE: a section-header row names each module
// (UltraCanvas core, the optional plugins, the modules, the applications and
// servers with libraries of their own, and the online data sources).
// Under each header the rows give the purpose and the third-party libraries
// used on Linux, macOS and Windows, one library per line. The grouping mirrors
// Docs/Dependencies.md — keep the two in step when a module gains a library.
//
// Library names are rendered as links: hovering shows a tooltip with the
// library's website / source-repository / license, clicking opens a small
// popup with "Website" and "Source code" entries (or opens the website
// directly when the project has no separate repository, e.g. OS frameworks).
// The license tag after a name — "(MIT)", "(LGPL 2.1)", … — is its own link
// and opens the license description page on spdx.org.
//
// The Vector formats plugin's converters (SVG, XAR, EPS, CDR, PDF, EMF, WMF,
// AI, DXF, DWG reading) name no library: they are written in-tree; only DWG *writing*
// involves a third party: GNU LibreDWG's dxf2dwg command-line tool, invoked
// as an external executable (never linked).
//
// "(bundled)" = vendored in-tree, "(optional)" = built only when present.
// Version: 5.6.4 - DuckDB, which UltraDatabase loads at run time
// Version: 5.6.3 - offline translation is the demo app's too
// Version: 5.6.2 - AudioFX compiles KissFFT in, for its noise reduction
// Version: 5.6.1 - AudioFX is built, on no library of its own
// Version: 5.6.0 - checked against the build: the translation models, UltraIM, UltraRTC, UltraSite,
//                  the database drivers, fonts, applications, servers and online data sources are in;
//                  AudioFX's FFmpeg, libsndfile and FFTW3 are out (no code uses them), FFTW3 is libvips';
//                  a purpose longer than its column wraps instead of ending in "..."
// Version: 5.5.0 - the shared page look (UltraCanvasDemoPageKit): the table in a
//                  card filling the page area, the description wraps
// Version: 5.4.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasUtils.h"   // OpenURL
#include <algorithm>
#include <cctype>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {

    // ===== LICENSE / LIBRARY LINK DATABASE =====
    // The license label is the short tag shown in the table after the library
    // name; it resolves to the full license name and its spdx.org info page.
    struct DepLicense {
        const char* label;      // as written in the table, e.g. "LGPL 2.1"
        const char* fullName;
        const char* url;
    };

    static const DepLicense kDepLicenses[] = {
        {"MIT",         "MIT License",                                "https://spdx.org/licenses/MIT.html"},
        {"MIT-0",       "MIT No Attribution License",                 "https://spdx.org/licenses/MIT-0.html"},
        {"BSD 2",       "BSD 2-Clause License",                       "https://spdx.org/licenses/BSD-2-Clause.html"},
        {"BSD 3",       "BSD 3-Clause License",                       "https://spdx.org/licenses/BSD-3-Clause.html"},
        {"ISC",         "ISC License",                                "https://spdx.org/licenses/ISC.html"},
        {"zlib",        "zlib License",                               "https://spdx.org/licenses/Zlib.html"},
        {"Apache 2",    "Apache License 2.0",                         "https://spdx.org/licenses/Apache-2.0.html"},
        {"LGPL 2.1",    "GNU Lesser General Public License v2.1",    "https://spdx.org/licenses/LGPL-2.1-or-later.html"},
        {"LGPL 3",      "GNU Lesser General Public License v3.0",    "https://spdx.org/licenses/LGPL-3.0-or-later.html"},
        {"GPL 2",       "GNU General Public License v2.0",           "https://spdx.org/licenses/GPL-2.0-or-later.html"},
        {"GPL 3",       "GNU General Public License v3.0",           "https://spdx.org/licenses/GPL-3.0-or-later.html"},
        {"AGPL 3",      "GNU Affero General Public License v3.0",    "https://spdx.org/licenses/AGPL-3.0-or-later.html"},
        {"MPL 2.0",     "Mozilla Public License 2.0",                 "https://spdx.org/licenses/MPL-2.0.html"},
        {"BSL 1.0",     "Boost Software License 1.0",                 "https://spdx.org/licenses/BSL-1.0.html"},
        {"FTL",         "FreeType Project License",                   "https://spdx.org/licenses/FTL.html"},
        {"libpng 2",    "PNG Reference Library License v2",           "https://spdx.org/licenses/libpng-2.0.html"},
        {"libtiff",     "libtiff License",                            "https://spdx.org/licenses/libtiff.html"},
        {"ImageMagick", "ImageMagick License",                        "https://spdx.org/licenses/ImageMagick.html"},
        {"Unicode",     "Unicode License v3",                         "https://spdx.org/licenses/Unicode-3.0.html"},
        {"curl",        "curl License",                               "https://spdx.org/licenses/curl.html"},
        {"LPPL",        "LaTeX Project Public License 1.3c (GUST Font License)", "https://spdx.org/licenses/LPPL-1.3c.html"},
        {"LGPL 2",      "GNU Library General Public License v2",     "https://spdx.org/licenses/LGPL-2.0-or-later.html"},
        {"EPL 2.0",     "Eclipse Public License 2.0",                 "https://spdx.org/licenses/EPL-2.0.html"},
        {"OFL 1.1",     "SIL Open Font License 1.1",                  "https://spdx.org/licenses/OFL-1.1.html"},
        {"UFL 1.0",     "Ubuntu Font Licence 1.0",                    "https://spdx.org/licenses/Ubuntu-font-1.0.html"},
        {"PostgreSQL",  "PostgreSQL License",                         "https://spdx.org/licenses/PostgreSQL.html"},
        {"FDK AAC",     "Fraunhofer FDK AAC Codec Library License",   "https://spdx.org/licenses/FDK-AAC.html"},
        {"CFITSIO",     "CFITSIO License",                            "https://spdx.org/licenses/CFITSIO.html"},
        {"MIT-CMU",     "CMU License (MIT-CMU)",                      "https://spdx.org/licenses/MIT-CMU.html"},
        {"CC BY 3.0 US", "Creative Commons Attribution 3.0 United States", "https://spdx.org/licenses/CC-BY-3.0-US.html"},
        {"CC BY 4.0",   "Creative Commons Attribution 4.0",           "https://spdx.org/licenses/CC-BY-4.0.html"},
        {"ODbL 1.0",    "Open Data Commons Open Database License 1.0", "https://spdx.org/licenses/ODbL-1.0.html"},
        {"public domain", "SQLite Blessing — public domain dedication",  "https://spdx.org/licenses/blessing.html"},
    };

    static const DepLicense* FindDepLicense(const std::string& label) {
        for (const auto& lic : kDepLicenses) {
            if (label == lic.label) return &lic;
        }
        return nullptr;
    }

    // Library entry: `name` exactly as it appears in the table cells. An empty
    // repo marks OS frameworks / spec registries without a public repository;
    // an empty license omits the license tag (OS components, build toolchains).
    struct DepLibrary {
        const char* name;
        const char* website;
        const char* repo;
        const char* license;    // label into kDepLicenses ("" = none)
    };

    static const DepLibrary kDepLibraries[] = {
        // --- UltraCanvas core ---
        {"Cairo",             "https://www.cairographics.org/",                                    "https://gitlab.freedesktop.org/cairo/cairo",                    "LGPL 2.1"},
        {"Pango",             "https://pango.gnome.org/",                                          "https://gitlab.gnome.org/GNOME/pango",                          "LGPL 2.1"},
        {"HarfBuzz",          "https://harfbuzz.github.io/",                                       "https://github.com/harfbuzz/harfbuzz",                          "MIT"},
        {"FreeType",          "https://freetype.org/",                                             "https://gitlab.freedesktop.org/freetype/freetype",              "FTL"},
        {"FontConfig",        "https://www.freedesktop.org/wiki/Software/fontconfig/",             "https://gitlab.freedesktop.org/fontconfig/fontconfig",          "MIT"},
        {"CoreText",          "https://developer.apple.com/documentation/coretext/",               "",                                                              ""},
        {"X11",               "https://www.x.org/",                                                "https://gitlab.freedesktop.org/xorg/lib/libX11",                "MIT"},
        {"Xcursor",           "https://www.x.org/",                                                "https://gitlab.freedesktop.org/xorg/lib/libXcursor",            "MIT"},
        {"Cocoa",             "https://developer.apple.com/documentation/appkit",                  "",                                                              ""},
        {"QuartzCore",        "https://developer.apple.com/documentation/quartzcore",              "",                                                              ""},
        {"Win32",             "https://learn.microsoft.com/en-us/windows/win32/api/",              "",                                                              ""},
        {"GTK 3",             "https://www.gtk.org/",                                              "https://gitlab.gnome.org/GNOME/gtk",                            "LGPL 2.1"},
        {"GLib",              "https://docs.gtk.org/glib/",                                        "https://gitlab.gnome.org/GNOME/glib",                           "LGPL 2.1"},
        {"TinyXML2",          "https://leethomason.github.io/tinyxml2/",                           "https://github.com/leethomason/tinyxml2",                       "zlib"},
        {"fmt",               "https://fmt.dev/",                                                  "https://github.com/fmtlib/fmt",                                 "MIT"},
        {"libvips",           "https://www.libvips.org/",                                          "https://github.com/libvips/libvips",                            "LGPL 2.1"},
        {"libpng",            "http://www.libpng.org/pub/png/libpng.html",                         "https://github.com/pnggroup/libpng",                            "libpng 2"},
        {"libjpeg-turbo",     "https://libjpeg-turbo.org/",                                        "https://github.com/libjpeg-turbo/libjpeg-turbo",                "BSD 3"},
        {"libtiff",           "http://www.simplesystems.org/libtiff/",                             "https://gitlab.com/libtiff/libtiff",                            "libtiff"},
        {"libwebp",           "https://developers.google.com/speed/webp",                          "https://chromium.googlesource.com/webm/libwebp/",               "BSD 3"},
        {"libheif",           "https://github.com/strukturag/libheif",                             "https://github.com/strukturag/libheif",                         "LGPL 3"},
        {"ImageMagick",       "https://imagemagick.org/",                                          "https://github.com/ImageMagick/ImageMagick",                    "ImageMagick"},
        {"miniaudio",         "https://miniaud.io/",                                               "https://github.com/mackron/miniaudio",                          "MIT-0"},
        {"ALSA",              "https://www.alsa-project.org/",                                     "https://github.com/alsa-project/alsa-lib",                      "LGPL 2.1"},
        {"PulseAudio",        "https://www.freedesktop.org/wiki/Software/PulseAudio/",             "https://gitlab.freedesktop.org/pulseaudio/pulseaudio",          "LGPL 2.1"},
        {"CoreAudio",         "https://developer.apple.com/documentation/coreaudio",               "",                                                              ""},
        {"WASAPI",            "https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi",  "",                                                              ""},
        {"GStreamer",         "https://gstreamer.freedesktop.org/",                                "https://gitlab.freedesktop.org/gstreamer/gstreamer",            "LGPL 2.1"},
        {"AVFoundation",      "https://developer.apple.com/documentation/avfoundation",            "",                                                              ""},
        {"Media Foundation",  "https://learn.microsoft.com/en-us/windows/win32/medfound/microsoft-media-foundation-sdk", "",                                       ""},
        {"OpenGL",            "https://www.opengl.org/",                                           "https://github.com/KhronosGroup/OpenGL-Registry",               ""},
        {"EGL",               "https://www.khronos.org/egl/",                                      "https://github.com/KhronosGroup/EGL-Registry",                  ""},
        {"GLX",               "https://registry.khronos.org/OpenGL/",                              "https://github.com/KhronosGroup/OpenGL-Registry",               ""},
        {"CGL",               "https://developer.apple.com/library/archive/documentation/GraphicsImaging/Conceptual/OpenGL-MacProgGuide/opengl_intro/opengl_intro.html", "", ""},
        {"GLEW",              "https://glew.sourceforge.net/",                                     "https://github.com/nigels-com/glew",                            "BSD 3"},
        {"WGL",               "https://learn.microsoft.com/en-us/windows/win32/opengl/wgl-and-windows-reference", "",                                              ""},
        {"zbar",              "https://zbar.sourceforge.net/",                                     "https://github.com/mchehab/zbar",                               "LGPL 2.1"},
        {"qrcodegen",         "https://www.nayuki.io/page/qr-code-generator-library",              "https://github.com/nayuki/QR-Code-generator",                   "MIT"},
        {"miniz",             "https://github.com/richgel999/miniz",                               "https://github.com/richgel999/miniz",                           "MIT"},
        {"KissFFT",           "https://github.com/mborgerding/kissfft",                            "https://github.com/mborgerding/kissfft",                        "BSD 3"},
        // --- PDF plugin ---
        {"MuPDF",             "https://mupdf.com/",                                                "https://github.com/ArtifexSoftware/mupdf",                      "AGPL 3"},
        {"mujs",              "https://mujs.com/",                                                 "https://codeberg.org/ccxvii/mujs",                              "ISC"},
        {"gumbo",             "https://github.com/google/gumbo-parser",                            "https://github.com/google/gumbo-parser",                        "Apache 2"},
        {"jbig2dec",          "https://jbig2dec.com/",                                             "https://github.com/ArtifexSoftware/jbig2dec",                   "AGPL 3"},
        {"openjp2",           "https://www.openjpeg.org/",                                         "https://github.com/uclouvain/openjpeg",                         "BSD 2"},
        // --- CDR plugin ---
        {"libcdr",            "https://wiki.documentfoundation.org/DLP/Libraries/libcdr",          "https://github.com/LibreOffice/libcdr",                         "MPL 2.0"},
        {"librevenge-stream", "https://sourceforge.net/p/libwpd/wiki/librevenge/",                 "https://sourceforge.net/p/libwpd/librevenge/",                  "MPL 2.0"},
        {"librevenge",        "https://sourceforge.net/p/libwpd/wiki/librevenge/",                 "https://sourceforge.net/p/libwpd/librevenge/",                  "MPL 2.0"},
        {"LCMS2",             "https://www.littlecms.com/",                                        "https://github.com/mm2/Little-CMS",                             "MIT"},
        {"ICU",               "https://icu.unicode.org/",                                          "https://github.com/unicode-org/icu",                            "Unicode"},
        // --- Vector formats plugin (DWG writing only; reading and every other converter are in-tree) ---
        {"LibreDWG",          "https://www.gnu.org/software/libredwg/",                            "https://github.com/LibreDWG/libredwg",                          "GPL 3"},
        // --- UltraIM ---
        {"TDLib",             "https://core.telegram.org/tdlib",                        "https://github.com/tdlib/td",                                   "BSL 1.0"},
        {"signal-cli",        "https://github.com/AsamK/signal-cli",                              "https://github.com/AsamK/signal-cli",                          "GPL 3"},
        // --- OCR plugin ---
        {"Tesseract",         "https://tesseract-ocr.github.io/",                                  "https://github.com/tesseract-ocr/tesseract",                    "Apache 2"},
        {"Leptonica",         "http://www.leptonica.org/",                                         "https://github.com/DanBloomberg/leptonica",                     "BSD 2"},
        // --- Vectorizer plugin ---
        {"VTracer",           "https://www.visioncortex.org/vtracer-docs",                         "https://github.com/visioncortex/vtracer",                       "MIT"},
        {"visioncortex",      "https://www.visioncortex.org/",                                     "https://github.com/visioncortex/visioncortex",                  "MIT"},
        {"vodozemac",         "https://docs.rs/vodozemac",                                         "https://github.com/matrix-org/vodozemac",                       "Apache 2"},
        {"cargo",             "https://doc.rust-lang.org/cargo/",                                  "https://github.com/rust-lang/cargo",                            ""},
        {"rustc",             "https://www.rust-lang.org/",                                        "https://github.com/rust-lang/rust",                             ""},
        {"corrosion-rs",      "https://corrosion-rs.github.io/corrosion/",                         "https://github.com/corrosion-rs/corrosion",                     "MIT"},
        {"corrosion",         "https://corrosion-rs.github.io/corrosion/",                         "https://github.com/corrosion-rs/corrosion",                     ""},
        // --- LaTeX plugin ---
        {"MicroTeX",          "https://github.com/NanoMichael/MicroTeX",                           "https://github.com/NanoMichael/MicroTeX",                       "MIT"},
        {"Latin Modern Math", "https://www.gust.org.pl/projects/e-foundry/lm-math",                "",                                                              "LPPL"},
        // --- WasmHost module (UltraWeb) ---
        {"wasmtime",          "https://wasmtime.dev/",                                             "https://github.com/bytecodealliance/wasmtime",                  "Apache 2"},
        // --- DataFormats (UltraCanvasJSON, vendored engine) ---
        {"yyjson",            "https://ibireme.github.io/yyjson/doc/doxygen/html/",                "https://github.com/ibireme/yyjson",                             "MIT"},
        // --- VideoFX ---
        {"FFmpeg",            "https://ffmpeg.org/",                                               "https://git.ffmpeg.org/ffmpeg.git",                             "LGPL 2.1"},
        {"FFTW3",             "https://www.fftw.org/",                                             "https://github.com/FFTW/fftw3",                                 "GPL 2"},
        // --- IODeviceManager ---
        {"SANE",              "http://www.sane-project.org/",                                      "https://gitlab.com/sane-project/backends",                      "GPL 2"},
        {"V4L2",              "https://docs.kernel.org/userspace-api/media/v4l/v4l2.html",         "https://git.linuxtv.org/v4l-utils.git",                         ""},
        {"libudev",           "https://systemd.io/",                                               "https://github.com/systemd/systemd",                            "LGPL 2.1"},
        {"CUPS",              "https://openprinting.github.io/cups/",                              "https://github.com/OpenPrinting/cups",                          "Apache 2"},
        {"ICA",               "https://developer.apple.com/documentation/imagecapturecore",        "",                                                              ""},
        {"WIA",               "https://learn.microsoft.com/en-us/windows/win32/wia/-wia-startpage","",                                                              ""},
        {"TWAIN",             "https://www.twain.org/",                                            "https://github.com/twain",                                      ""},
        // --- UltraNet ---
        {"libcurl",           "https://curl.se/libcurl/",                                          "https://github.com/curl/curl",                                  "curl"},
        {"OpenSSL",           "https://www.openssl.org/",                                          "https://github.com/openssl/openssl",                            "Apache 2"},
        {"nlohmann/json",     "https://json.nlohmann.me/",                                         "https://github.com/nlohmann/json",                              "MIT"},
        {"Winsock2",          "https://learn.microsoft.com/en-us/windows/win32/winsock/windows-sockets-start-page-2", "",                                          ""},
        {"Network.framework", "https://developer.apple.com/documentation/network",                 "",                                                              ""},
        // --- VirtualFS ---
        {"libarchive",        "https://www.libarchive.org/",                                       "https://github.com/libarchive/libarchive",                      "BSD 2"},
        {"zlib",              "https://zlib.net/",                                                 "https://github.com/madler/zlib",                                "zlib"},
        {"libzstd",           "https://facebook.github.io/zstd/",                                  "https://github.com/facebook/zstd",                              "BSD 3"},
        {"liblz4",            "https://lz4.org/",                                                  "https://github.com/lz4/lz4",                                    "BSD 2"},
        {"libmspack",         "https://www.cabextract.org.uk/libmspack/",                          "https://github.com/kyz/libmspack",                              "LGPL 2.1"},
        {"wimlib",            "https://wimlib.net/",                                               "https://wimlib.net/git/wimlib",                                 "LGPL 3"},
        {"libbrotli",         "https://www.brotli.org/",                                           "https://github.com/google/brotli",                              "MIT"},
        // --- UltraCrypt ---
        {"libsodium",         "https://doc.libsodium.org/",                                        "https://github.com/jedisct1/libsodium",                         "ISC"},
        // --- UltraVault (planned native backends) ---
        {"libsecret",         "https://gnome.pages.gitlab.gnome.org/libsecret/",                   "https://gitlab.gnome.org/GNOME/libsecret",                      "LGPL 2.1"},
        {"Keychain",          "https://developer.apple.com/documentation/security/keychain_services", "",                                                           ""},
        {"Credential Manager","https://learn.microsoft.com/en-us/windows/win32/api/wincred/",      "",                                                              ""},
        // --- UltraDatabase ---
        {"SQLite",            "https://www.sqlite.org/",                                           "https://github.com/sqlite/sqlite",                              "public domain"},
        {"PostgreSQL",        "https://www.postgresql.org/",                                       "https://github.com/postgres/postgres",                          ""},
        // --- UltraWin ---
        {"Wine",              "https://www.winehq.org/",                                           "https://gitlab.winehq.org/wine/wine",                           "LGPL 2.1"},
        {"winetricks",        "https://wiki.winehq.org/Winetricks",                                "https://github.com/Winetricks/winetricks",                      "LGPL 2.1"},
        {"QEMU",              "https://www.qemu.org/",                                             "https://gitlab.com/qemu-project/qemu",                          "GPL 2"},
        {"FreeRDP",           "https://www.freerdp.com/",                                          "https://github.com/FreeRDP/FreeRDP",                            "Apache 2"},
        // --- Core: windowing, codecs, spell checking, fonts ---
        {"Wayland",           "https://wayland.freedesktop.org/", "https://gitlab.freedesktop.org/wayland/wayland", "MIT"},
        {"xkbcommon",         "https://xkbcommon.org/", "https://github.com/xkbcommon/libxkbcommon", "MIT"},
        {"libjxl",            "https://jpeg.org/jpegxl/", "https://github.com/libjxl/libjxl", "BSD 3"},
        {"Highway",           "https://google.github.io/highway/", "https://github.com/google/highway", "Apache 2"},
        {"libnsgif",          "https://www.netsurf-browser.org/projects/libnsgif/", "https://source.netsurf-browser.org/libnsgif.git/", "MIT"},
        {"cgif",              "https://github.com/dloebl/cgif", "https://github.com/dloebl/cgif", "MIT"},
        {"libde265",          "https://github.com/strukturag/libde265", "https://github.com/strukturag/libde265", "LGPL 3"},
        {"aom",               "https://aomedia.org/", "https://aomedia.googlesource.com/aom", "BSD 2"},
        {"dav1d",             "https://www.videolan.org/projects/dav1d.html", "https://code.videolan.org/videolan/dav1d", "BSD 2"},
        {"kvazaar",           "https://github.com/ultravideo/kvazaar", "https://github.com/ultravideo/kvazaar", "BSD 3"},
        {"librsvg",           "https://gnome.pages.gitlab.gnome.org/librsvg/", "https://gitlab.gnome.org/GNOME/librsvg", "LGPL 2.1"},
        {"Poppler",           "https://poppler.freedesktop.org/", "https://gitlab.freedesktop.org/poppler/poppler", "GPL 2"},
        {"libimagequant",     "https://pngquant.org/lib/", "https://github.com/ImageOptim/libimagequant", "GPL 3"},
        {"OpenEXR",           "https://openexr.com/", "https://github.com/AcademySoftwareFoundation/openexr", "BSD 3"},
        {"CFITSIO",           "https://heasarc.gsfc.nasa.gov/fitsio/", "https://github.com/HEASARC/cfitsio", "CFITSIO"},
        {"matio",             "https://github.com/tbeu/matio", "https://github.com/tbeu/matio", "BSD 2"},
        {"OpenSlide",         "https://openslide.org/", "https://github.com/openslide/openslide", "LGPL 2.1"},
        {"LibRaw",            "https://www.libraw.org/", "https://github.com/LibRaw/LibRaw", "LGPL 2.1"},
        {"QOI",               "https://qoiformat.org/", "https://github.com/phoboslab/qoi", "MIT"},
        {"stb_image",         "https://github.com/nothings/stb", "https://github.com/nothings/stb", "MIT"},
        {"libFLAC",           "https://xiph.org/flac/", "https://github.com/xiph/flac", "BSD 3"},
        {"libvorbis",         "https://xiph.org/vorbis/", "https://github.com/xiph/vorbis", "BSD 3"},
        {"libogg",            "https://xiph.org/ogg/", "https://github.com/xiph/ogg", "BSD 3"},
        {"libopusenc",        "https://opus-codec.org/", "https://github.com/xiph/libopusenc", "BSD 3"},
        {"opusfile",          "https://opus-codec.org/", "https://github.com/xiph/opusfile", "BSD 3"},
        {"Opus",              "https://opus-codec.org/", "https://github.com/xiph/opus", "BSD 3"},
        {"LAME",              "https://lame.sourceforge.io/", "https://sourceforge.net/projects/lame/", "LGPL 2"},
        {"FAAD2",             "https://github.com/knik0/faad2", "https://github.com/knik0/faad2", "GPL 2"},
        {"fdk-aac",           "https://github.com/mstorsjo/fdk-aac", "https://github.com/mstorsjo/fdk-aac", "FDK AAC"},
        {"Enchant",           "https://rrthomas.github.io/enchant/", "https://github.com/rrthomas/enchant", "LGPL 2.1"},
        {"Hunspell",          "https://hunspell.github.io/", "https://github.com/hunspell/hunspell", "LGPL 2.1"},
        {"Ubuntu fonts",      "https://design.ubuntu.com/font", "https://launchpad.net/ubuntu-font-family", "UFL 1.0"},
        {"Inter",             "https://rsms.me/inter/", "https://github.com/rsms/inter", "OFL 1.1"},
        {"Manrope",           "https://fonts.google.com/specimen/Manrope", "https://github.com/googlefonts/manrope", "OFL 1.1"},
        {"Noto Color Emoji",  "https://fonts.google.com/noto/specimen/Noto+Color+Emoji", "https://github.com/googlefonts/noto-emoji", "OFL 1.1"},
        {"Noto Emoji",        "https://fonts.google.com/noto/specimen/Noto+Emoji", "https://github.com/googlefonts/noto-emoji", "OFL 1.1"},
        {"Noto Sans Myanmar", "https://fonts.google.com/noto/specimen/Noto+Sans+Myanmar", "https://github.com/notofonts/myanmar", "OFL 1.1"},
        {"Boost",             "https://www.boost.org/", "https://github.com/boostorg/boost", "BSL 1.0"},
        {"tessdata_fast",     "https://tesseract-ocr.github.io/tessdoc/Data-Files.html", "https://github.com/tesseract-ocr/tessdata_fast", "Apache 2"},
        {"dingbat-to-unicode", "https://github.com/mwilliamson/dingbat-to-unicode", "https://github.com/mwilliamson/dingbat-to-unicode", "BSD 2"},
        // --- UltraAI ---
        {"Firefox Translations models", "https://github.com/mozilla/translations", "https://github.com/mozilla/translations", "MPL 2.0"},
        {"llama.cpp",         "https://github.com/ggml-org/llama.cpp", "https://github.com/ggml-org/llama.cpp", "MIT"},
        {"Moonshine Voice",   "https://github.com/moonshine-ai/moonshine", "https://github.com/moonshine-ai/moonshine", "MIT"},
        {"ONNX Runtime",      "https://onnxruntime.ai/", "https://github.com/microsoft/onnxruntime", "MIT"},
        // --- UltraRTC ---
        {"libdatachannel",    "https://libdatachannel.org/", "https://github.com/paullouisageneau/libdatachannel", "MPL 2.0"},
        {"libjuice",          "https://github.com/paullouisageneau/libjuice", "https://github.com/paullouisageneau/libjuice", "MPL 2.0"},
        {"usrsctp",           "https://github.com/sctplab/usrsctp", "https://github.com/sctplab/usrsctp", "BSD 3"},
        {"libsrtp",           "https://github.com/cisco/libsrtp", "https://github.com/cisco/libsrtp", "BSD 3"},
        {"plog",              "https://github.com/SergiusTheBest/plog", "https://github.com/SergiusTheBest/plog", "MIT"},
        // --- UltraCrypt, UltraMail, ChatCube ---
        {"mlkem-native",      "https://github.com/pq-code-package/mlkem-native", "https://github.com/pq-code-package/mlkem-native", "MIT"},
        {"GPGME",             "https://www.gnupg.org/software/gpgme/", "https://dev.gnupg.org/source/gpgme/", "LGPL 2.1"},
        {"GnuPG",             "https://www.gnupg.org/", "https://dev.gnupg.org/source/gnupg/", "GPL 3"},
        {"Thunderbird ISPDB", "https://wiki.mozilla.org/Thunderbird:Autoconfiguration", "https://github.com/thunderbird/autoconfig", ""},
        {"rlottie",           "https://github.com/Samsung/rlottie", "https://github.com/Samsung/rlottie", "MIT"},
        {"EFF word list",     "https://www.eff.org/dice", "", "CC BY 3.0 US"},
        // --- IODeviceManager, SmartHome ---
        {"GutenPrint",        "http://gutenprint.sourceforge.net/", "https://sourceforge.net/p/gimp-print/source/", "GPL 2"},
        {"connectedhomeip",   "https://csa-iot.org/all-solutions/matter/", "https://github.com/project-chip/connectedhomeip", "Apache 2"},
        {"TweetNaCl",         "https://tweetnacl.cr.yp.to/", "", ""},
        {"OpenCV",            "https://opencv.org/", "https://github.com/opencv/opencv/tree/4.x/data/haarcascades", ""},
        // --- UltraNet's resolver and plug-ins ---
        {"c-ares",            "https://c-ares.org/", "https://github.com/c-ares/c-ares", "MIT"},
        {"libssh2",           "https://libssh2.org/", "https://github.com/libssh2/libssh2", "BSD 3"},
        {"libssh",            "https://www.libssh.org/", "https://gitlab.com/libssh/libssh-mirror", "LGPL 2.1"},
        {"libiconv",          "https://www.gnu.org/software/libiconv/", "https://git.savannah.gnu.org/cgit/libiconv.git", "LGPL 2.1"},
        {"Paho MQTT C",       "https://eclipse.dev/paho/", "https://github.com/eclipse-paho/paho.mqtt.c", "EPL 2.0"},
        {"rabbitmq-c",        "https://github.com/alanxz/rabbitmq-c", "https://github.com/alanxz/rabbitmq-c", "MIT"},
        {"libcoap",           "https://libcoap.net/", "https://github.com/obgm/libcoap", "BSD 2"},
        {"Net-SNMP",          "http://www.net-snmp.org/", "https://github.com/net-snmp/net-snmp", "BSD 3"},
        {"Avahi",             "https://avahi.org/", "https://github.com/avahi/avahi", "LGPL 2.1"},
        // --- UltraDatabase drivers ---
        {"libpq",             "https://www.postgresql.org/", "https://github.com/postgres/postgres", "PostgreSQL"},
        {"MariaDB Connector/C", "https://mariadb.com/docs/connectors/mariadb-connector-c/", "https://github.com/mariadb-corporation/mariadb-connector-c", "LGPL 2.1"},
        {"libmongoc",         "https://www.mongodb.com/docs/languages/c/c-driver/current/", "https://github.com/mongodb/mongo-c-driver", "Apache 2"},
        {"DuckDB",            "https://duckdb.org/", "https://github.com/duckdb/duckdb", "MIT"},
        {"unixODBC",          "https://www.unixodbc.org/", "https://github.com/lurcher/unixODBC", "LGPL 2.1"},
        // --- Servers ---
        {"FastAPI",           "https://fastapi.tiangolo.com/", "https://github.com/fastapi/fastapi", "MIT"},
        {"Uvicorn",           "https://www.uvicorn.org/", "https://github.com/Kludex/uvicorn", "BSD 3"},
        {"cryptography",      "https://cryptography.io/", "https://github.com/pyca/cryptography", "Apache 2"},
        {"Django",            "https://www.djangoproject.com/", "https://github.com/django/django", "BSD 3"},
        {"Pillow",            "https://python-pillow.github.io/", "https://github.com/python-pillow/Pillow", "MIT-CMU"},
        {"Bootstrap",         "https://getbootstrap.com/", "https://github.com/twbs/bootstrap", "MIT"},
        {"Dropzone",          "https://www.dropzone.dev/", "https://github.com/dropzone/dropzone", "MIT"},
        // --- Online data sources ---
        {"OpenStreetMap",     "https://www.openstreetmap.org/copyright", "", "ODbL 1.0"},
        {"Nominatim",         "https://nominatim.org/", "https://github.com/osm-search/Nominatim", ""},
        {"Open-Meteo",        "https://open-meteo.com/en/terms", "https://github.com/open-meteo/open-meteo", "CC BY 4.0"},
        {"NASA GIBS",         "https://earthdata.nasa.gov/gibs", "", ""},
        {"EUMETSAT",          "https://view.eumetsat.int/", "", "CC BY 4.0"},
        {"Japan Meteorological Agency", "https://www.data.jma.go.jp/mscweb/data/himawari/", "", ""},
        {"NOAA",              "https://gml.noaa.gov/ccgg/trends/", "", ""},
        {"Yahoo Finance",     "https://finance.yahoo.com/", "", ""},
        {"Finnhub",           "https://finnhub.io/", "", ""},
        {"VIES",              "https://ec.europa.eu/taxation_customs/vies/", "", ""},
        {"BZSt",              "https://www.bzst.de/", "", ""},
        {"Google Fonts",      "https://fonts.google.com/", "https://github.com/google/fonts", ""},
        {"Hugging Face",      "https://huggingface.co/", "", ""},
        {"Pixabay",           "https://pixabay.com/service/license-summary/", "", ""},
    };

    // Library names sorted longest-first so "librevenge-stream" wins over
    // "librevenge" and "corrosion-rs" over "corrosion" during line parsing.
    static const std::vector<const DepLibrary*>& DepLibrariesByLength() {
        static std::vector<const DepLibrary*> sorted = [] {
            std::vector<const DepLibrary*> v;
            for (const auto& lib : kDepLibraries) v.push_back(&lib);
            std::sort(v.begin(), v.end(), [](const DepLibrary* a, const DepLibrary* b) {
                return std::strlen(a->name) > std::strlen(b->name);
            });
            return v;
        }();
        return sorted;
    }

    // ===== CELL LINE PARSING =====
    // A cell line like "GLEW (BSD 3) / WGL (optional)" is split into segments:
    //   name "GLEW" • license "(BSD 3)" • plain " / " • name "WGL" • plain " (optional)"
    // A "(...)" group directly after a known name becomes a license segment only
    // when it matches that library's license label from the database.
    struct DepCellSegment {
        enum Kind { Plain, Name, License };
        Kind kind = Plain;
        std::string text;
        const DepLibrary* lib = nullptr;     // Name and License segments
        const DepLicense* license = nullptr; // License segments
        Rect2Di rect;                        // cell-local, filled during render
    };

    static bool IsWordChar(char c) {
        return std::isalnum(static_cast<unsigned char>(c)) != 0;
    }

    static std::vector<DepCellSegment> ParseDependencyLine(const std::string& line) {
        struct NameMatch { size_t pos, len; const DepLibrary* lib; };
        std::vector<NameMatch> matches;

        auto overlaps = [&matches](size_t pos, size_t len) {
            for (const auto& m : matches) {
                if (pos < m.pos + m.len && m.pos < pos + len) return true;
            }
            return false;
        };

        for (const DepLibrary* lib : DepLibrariesByLength()) {
            size_t nameLen = std::strlen(lib->name);
            size_t from = 0;
            while (true) {
                size_t pos = line.find(lib->name, from);
                if (pos == std::string::npos) break;
                from = pos + 1;
                bool leftOk = (pos == 0) || !IsWordChar(line[pos - 1]);
                bool rightOk = (pos + nameLen >= line.size()) || !IsWordChar(line[pos + nameLen]);
                if (leftOk && rightOk && !overlaps(pos, nameLen)) {
                    matches.push_back({pos, nameLen, lib});
                }
            }
        }
        std::sort(matches.begin(), matches.end(),
                  [](const NameMatch& a, const NameMatch& b) { return a.pos < b.pos; });

        std::vector<DepCellSegment> segments;
        auto addPlain = [&segments](const std::string& text) {
            if (text.empty()) return;
            DepCellSegment seg;
            seg.kind = DepCellSegment::Plain;
            seg.text = text;
            segments.push_back(seg);
        };

        size_t cursor = 0;
        for (const auto& m : matches) {
            // A consumed license tag may contain a library name itself, e.g.
            // "zlib (zlib)" — drop matches that fall inside consumed text.
            if (m.pos < cursor) continue;
            addPlain(line.substr(cursor, m.pos - cursor));

            DepCellSegment name;
            name.kind = DepCellSegment::Name;
            name.text = line.substr(m.pos, m.len);
            name.lib = m.lib;
            segments.push_back(name);
            cursor = m.pos + m.len;

            // "(license)" group directly after the name
            if (m.lib->license && *m.lib->license) {
                std::string tag = std::string(" (") + m.lib->license + ")";
                if (line.compare(cursor, tag.size(), tag) == 0) {
                    addPlain(" ");
                    DepCellSegment lic;
                    lic.kind = DepCellSegment::License;
                    lic.text = std::string("(") + m.lib->license + ")";
                    lic.lib = m.lib;
                    lic.license = FindDepLicense(m.lib->license);
                    segments.push_back(lic);
                    cursor += tag.size();
                }
            }
        }
        addPlain(line.substr(cursor));
        return segments;
    }

    // ===== MULTI-LINE / GROUPED CELL DELEGATE =====
    // Two row kinds:
    //  * Module section header  - all OS columns empty: drawn as a coloured band
    //                             with the module name in the first column.
    //  * Dependency row         - each newline-separated library on its own line;
    //                             library names and license tags are links.
    class DependencyCellDelegate : public IItemDelegate {
    public:
        DependencyCellDelegate(float font, int lineH, int pad)
            : fontSize(font), lineHeight(lineH), padding(pad) {}

        void RenderItem(IRenderContext* ctx, const IListModel* model,
                        int row, int column,
                        const ListItemStyleOption& option) override {
            if (!ctx || !model) return;

            // A row is a module section header when its OS columns are all empty.
            bool isHeader = true;
            for (int c = 1; c < option.columnCount; ++c) {
                if (!GetStringValue(model->GetData(ListIndex{row, c}, ListDataRole::DisplayRole)).empty()) {
                    isHeader = false;
                    break;
                }
            }

            int textX = option.columnX + padding;
            int availW = option.columnWidth - padding * 2;

            if (isHeader) {
                // Coloured band across every cell of the row.
                ctx->SetFillPaint(headerBackground);
                ctx->FillRectangle(Rect2Dd(static_cast<float>(option.columnX),
                                           static_cast<float>(option.rect.y),
                                           static_cast<float>(option.columnWidth),
                                           static_cast<float>(option.rect.height)));
                if (column == 0 && availW > 0) {
                    std::string name = GetStringValue(model->GetData(ListIndex{row, 0}, ListDataRole::DisplayRole));
                    ctx->SetFontSize(fontSize + 1.0f);
                    ctx->SetTextWrap(TextWrap::WrapWord);
                    ctx->SetTextAlignment(TextAlignment::Left);
                    ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
                    ctx->SetTextPaint(headerTextColor);
                    ctx->DrawTextInRect(name, Rect2Dd(static_cast<float>(textX),
                                                      static_cast<float>(option.rect.y),
                                                      static_cast<float>(availW),
                                                      static_cast<float>(option.rect.height)));
                }
                return;
            }

            std::string text = GetStringValue(model->GetData(ListIndex{row, column}, ListDataRole::DisplayRole));
            if (text.empty() || availW <= 0) return;

            ctx->SetFontSize(fontSize);
            ctx->SetTextWrap(TextWrap::WrapNone);
            ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);

            if (column == 0) {
                // Purpose column: plain text, no links. Wrapped, because a
                // translated purpose is often longer than the column is wide.
                ctx->SetTextWrap(TextWrap::WrapWord);
                ctx->SetTextAlignment(option.columnAlignment);
                ctx->SetTextPaint(option.isSelected ? selectedTextColor : textColor);
                ctx->DrawTextInRect(text, Rect2Dd(static_cast<float>(textX),
                                                  static_cast<float>(option.rect.y),
                                                  static_cast<float>(availW),
                                                  static_cast<float>(option.rect.height)));
                return;
            }

            // OS columns: segment-based rendering with clickable links.
            const CellCache& cache = GetCellCache(ctx, row, column, text, option.rect.height);
            ctx->SetTextAlignment(TextAlignment::Left);

            for (size_t i = 0; i < cache.segments.size(); ++i) {
                const DepCellSegment& seg = cache.segments[i];
                Color color = textColor;
                if (seg.kind == DepCellSegment::Name) color = linkColor;
                else if (seg.kind == DepCellSegment::License) color = licenseColor;

                Rect2Di r(option.columnX + seg.rect.x, option.rect.y + seg.rect.y,
                          seg.rect.width, seg.rect.height);
                ctx->SetTextPaint(color);
                ctx->DrawTextInRect(seg.text, Rect2Dd(static_cast<float>(r.x),
                                                      static_cast<float>(r.y),
                                                      static_cast<float>(r.width + 2),
                                                      static_cast<float>(r.height)));

                if (seg.kind != DepCellSegment::Plain &&
                    row == hoverRow && column == hoverColumn &&
                    static_cast<int>(i) == hoverSegment) {
                    ctx->SetStrokePaint(color);
                    ctx->SetStrokeWidth(1.0);
                    ctx->DrawLine(Point2Di(r.x, r.y + r.height - 2),
                                  Point2Di(r.x + r.width, r.y + r.height - 2));
                }
            }
        }

        int GetRowHeight(const IListModel* /*model*/, int /*row*/) const override {
            return rowHeight;
        }

        void SetRowHeight(int h) { rowHeight = h; }

        // Link segment under a cell-local position; index (for hover identity)
        // is returned through segmentIndex. Only usable after first render.
        const DepCellSegment* HitTestLink(int row, int column, const Point2Di& posInCell,
                                          int* segmentIndex = nullptr) const {
            auto it = cellCache.find(CellKey(row, column));
            if (it == cellCache.end()) return nullptr;
            for (size_t i = 0; i < it->second.segments.size(); ++i) {
                const DepCellSegment& seg = it->second.segments[i];
                if (seg.kind == DepCellSegment::Plain) continue;
                if (seg.rect.Contains(posInCell)) {
                    if (segmentIndex) *segmentIndex = static_cast<int>(i);
                    return &seg;
                }
            }
            return nullptr;
        }

        // Returns true when the hovered link changed (caller should redraw).
        bool SetHoveredLink(int row, int column, int segmentIndex) {
            if (row == hoverRow && column == hoverColumn && segmentIndex == hoverSegment) {
                return false;
            }
            hoverRow = row;
            hoverColumn = column;
            hoverSegment = segmentIndex;
            return true;
        }

    private:
        struct CellCache {
            std::vector<DepCellSegment> segments;  // rects are cell-local
        };

        static long long CellKey(int row, int column) {
            return (static_cast<long long>(row) << 8) | column;
        }

        static std::vector<std::string> SplitLines(const std::string& text) {
            std::vector<std::string> lines;
            size_t start = 0;
            while (true) {
                size_t nl = text.find('\n', start);
                lines.push_back(nl == std::string::npos ? text.substr(start)
                                                        : text.substr(start, nl - start));
                if (nl == std::string::npos) break;
                start = nl + 1;
            }
            return lines;
        }

        // Cell content is static, so segments + measured rects are built once
        // per cell on first render. Rects are cell-local and thus scroll-proof.
        const CellCache& GetCellCache(IRenderContext* ctx, int row, int column,
                                      const std::string& text, int cellHeight) {
            long long key = CellKey(row, column);
            auto it = cellCache.find(key);
            if (it != cellCache.end()) return it->second;

            CellCache cache;
            std::vector<std::string> lines = SplitLines(text);
            int blockH = static_cast<int>(lines.size()) * lineHeight;
            int lineY = (cellHeight - blockH) / 2;
            if (lineY < 0) lineY = 0;

            for (const auto& line : lines) {
                int x = padding;
                for (auto& seg : ParseDependencyLine(line)) {
                    int w = ctx->GetTextLineWidth(seg.text);
                    seg.rect = Rect2Di(x, lineY, w, lineHeight);
                    x += w;
                    cache.segments.push_back(std::move(seg));
                }
                lineY += lineHeight;
            }
            return cellCache.emplace(key, std::move(cache)).first->second;
        }

        float fontSize;
        int lineHeight;
        int padding;
        int rowHeight = 24;
        int hoverRow = -1;
        int hoverColumn = -1;
        int hoverSegment = -1;
        std::unordered_map<long long, CellCache> cellCache;
        Color textColor = Colors::TextDefault;
        Color selectedTextColor = Colors::White;
        Color headerBackground = Color(222, 228, 245);
        Color headerTextColor = Color(40, 50, 120);
        Color linkColor = Color(40, 96, 192);        // matches the demo's link blue
        Color licenseColor = Color(110, 120, 165);   // quieter than the name link
    };

    // ===== LINK HELPERS =====

    // "https://www.cairographics.org/" -> "cairographics.org" for menu labels.
    static std::string ShortenUrlForDisplay(std::string url) {
        auto strip = [&url](const char* prefix) {
            size_t len = std::strlen(prefix);
            if (url.compare(0, len, prefix) == 0) url.erase(0, len);
        };
        strip("https://");
        strip("http://");
        strip("www.");
        if (!url.empty() && url.back() == '/') url.pop_back();
        return url;
    }

    static std::string BuildLinkTooltip(const DepCellSegment& seg) {
        if (seg.kind == DepCellSegment::License && seg.license) {
            return std::string(seg.license->fullName) + "\n" + TrF("Click to open {0}", seg.license->url);
        }
        const DepLibrary* lib = seg.lib;
        if (!lib) return "";
        std::string tip = lib->name;
        tip += "\n" + TrF("Website:  {0}", lib->website);
        if (lib->repo && *lib->repo && std::strcmp(lib->repo, lib->website) != 0) {
            tip += "\n" + TrF("Source:  {0}", lib->repo);
        }
        if (lib->license && *lib->license) {
            if (const DepLicense* lic = FindDepLicense(lib->license)) {
                tip += "\n" + TrF("License:  {0}", lic->fullName);
            }
        }
        return tip;
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreateDependenciesExamples() {
        auto container = DemoKit::CreatePage("DependenciesExamples", Tr("Dependencies & Third-Party Libraries"),
                Tr("Grouped per module; (bundled) = vendored, (optional) = feature-gated.  "
                "Click a library name for its website & source-code links, "
                "click a license tag — e.g. (MIT) — for the license description."));
        // The table scrolls itself: the page is the area's height.
        container->SetFillsArea(true);

        // ============================================================
        // Build the model. A row with empty OS columns is a module section
        // header; otherwise it is a dependency row (libraries split on '\n').
        // The "(License)" tag directly after a known library name must match
        // the library's license label in kDepLibraries to become a link.
        // ============================================================
        auto model = std::make_shared<UltraCanvasMultiColumnListModel>();
        model->AddColumn(ListColumnDef(Tr("Module / Purpose"), 235, TextAlignment::Left));
        model->AddColumn(ListColumnDef("Linux", 255, TextAlignment::Left));
        model->AddColumn(ListColumnDef("macOS", 255, TextAlignment::Left));
        model->AddColumn(ListColumnDef("Windows", 255, TextAlignment::Left));

        auto header = [&](const std::string& moduleName) {
            model->AddItem(MultiColumnListItem({moduleName, "", "", ""}));
        };
        auto dep = [&](const std::string& purpose, const std::string& lnux, const std::string& mac, const std::string& win) {
            model->AddItem(MultiColumnListItem({purpose, lnux, mac, win}));
        };
        auto same = [&](const std::string& purpose, const std::string& everywhere) {
            dep(purpose, everywhere, everywhere, everywhere);
        };

        // ===== UltraCanvas (core) =====
        header(Tr("UltraCanvas (core)"));
        dep(Tr("2D graphics rendering"), "Cairo (LGPL 2.1)", "Cairo (LGPL 2.1)", "Cairo (LGPL 2.1)");
        dep(Tr("Text layout & shaping"), "Pango (LGPL 2.1)\nHarfBuzz (MIT)\nFreeType (FTL)", "Pango (LGPL 2.1)\nHarfBuzz (MIT)\nFreeType (FTL)", "Pango (LGPL 2.1)\nHarfBuzz (MIT)\nFreeType (FTL)");
        dep(Tr("Font discovery"), "FontConfig (MIT)", "CoreText", "FontConfig (MIT)");
        dep(Tr("Native windowing & cursors"), "X11 (MIT)\nXcursor (MIT)\nWayland (MIT) (optional)\nxkbcommon (MIT) (optional)", "Cocoa\nQuartzCore", "Win32 (gdi32)\nWin32 (user32)");
        dep(Tr("Native dialogs & printing"), "GTK 3 (LGPL 2.1)", "Cocoa (AppKit)", "Win32 (comdlg32)");
        dep(Tr("Core utilities"), "GLib (LGPL 2.1)", "GLib (LGPL 2.1)", "GLib (LGPL 2.1)");
        dep(Tr("XML parsing (SVG/config/ODS)"), "TinyXML2 (zlib)", "TinyXML2 (zlib)", "TinyXML2 (zlib)");
        dep(Tr("String formatting"), "fmt (MIT)", "fmt (MIT)", "fmt (MIT)");
        dep(Tr("Image processing & resize"), "libvips (LGPL 2.1)", "libvips (LGPL 2.1)", "libvips (LGPL 2.1)");
        dep(Tr("Bitmap codecs (via libvips)"), "libpng (libpng 2)\nlibjpeg-turbo (BSD 3)\nlibtiff (libtiff)\nlibwebp (BSD 3)", "libpng (libpng 2)\nlibjpeg-turbo (BSD 3)\nlibtiff (libtiff)\nlibwebp (BSD 3)", "libpng (libpng 2)\nlibjpeg-turbo (BSD 3)\nlibtiff (libtiff)\nlibwebp (BSD 3)");
        dep(Tr("GIF / HEIF / AVIF (via libvips)"),
            "libnsgif (MIT), cgif (MIT)\nlibheif (LGPL 3)\nlibde265 (LGPL 3)\naom (BSD 2)",
            "libnsgif (MIT)\nlibheif (LGPL 3)\nlibde265 (LGPL 3)\naom (BSD 2)",
            "libnsgif (MIT), libheif (LGPL 3)\nlibde265 (LGPL 3), aom (BSD 2)\ndav1d (BSD 2), kvazaar (BSD 3)");
        same("JPEG XL", "libjxl (BSD 3) (via libvips)\nHighway (Apache 2)\nlibbrotli (MIT)");
        same(Tr("SVG rendering"), "librsvg (LGPL 2.1) (optional)");
        same(Tr("BMP / PCX coders (via libvips)"), "stb_image (MIT) (bundled; BMP)\nImageMagick (ImageMagick)");
        // What the packaged libvips brings along; the GPL ones among it are in THIRD_PARTY_LICENSES.md.
        dep(Tr("Other parts of libvips"),
            "FFTW3 (GPL 2), Poppler (GPL 2)\nlibimagequant (GPL 3)\nOpenEXR (BSD 3), matio (BSD 2)\nCFITSIO, OpenSlide (LGPL 2.1)",
            "FFTW3 (GPL 2)\nOpenEXR (BSD 3), matio (BSD 2)\nCFITSIO, LibRaw (LGPL 2.1)",
            "(what MSYS2 builds\nits libvips with)");
        same(Tr("QOI images"), "QOI (MIT) (bundled)");
        dep(Tr("Audio playback & capture"), "miniaudio (MIT-0) (bundled)\nvia ALSA (LGPL 2.1)\nvia PulseAudio (LGPL 2.1)", "miniaudio (MIT-0) (bundled)\nvia CoreAudio", "miniaudio (MIT-0) (bundled)\nvia WASAPI");
        same(Tr("Audio encoding and decoding"), "libFLAC (BSD 3), LAME (LGPL 2)\nlibvorbis (BSD 3), libogg (BSD 3)\nlibopusenc (BSD 3)\nopusfile (BSD 3) (all optional)");
        dep(Tr("AAC decoding"), "FAAD2 (GPL 2) or\nfdk-aac (FDK AAC) (optional,\nin no package), else GStreamer\nwith gst-libav (LGPL 2.1)",
            "FAAD2 (GPL 2) or\nfdk-aac (FDK AAC) (optional,\nin no package), else\nAudioToolbox",
            "FAAD2 (GPL 2) or\nfdk-aac (FDK AAC) (optional,\nin no package), else\nMedia Foundation");
        dep(Tr("Video playback & capture"), "GStreamer (LGPL 2.1) (optional)", "AVFoundation (optional)", "Media Foundation (optional)");
        dep(Tr("OpenGL 3D surface"), "OpenGL\nEGL / GLX (optional)", "OpenGL\nCGL (optional)", "OpenGL\nGLEW (BSD 3) / WGL (optional)");
        dep(Tr("QR / barcode decoding"), "zbar (LGPL 2.1) (optional)", "zbar (LGPL 2.1) (optional)", "zbar (LGPL 2.1) (optional)");
        dep(Tr("QR code generation"), "qrcodegen (MIT) (bundled)", "qrcodegen (MIT) (bundled)", "qrcodegen (MIT) (bundled)");
        dep(Tr("ZIP for ODS / XLSX I/O"), "miniz (MIT) (bundled)", "miniz (MIT) (bundled)", "miniz (MIT) (bundled)");
        dep(Tr("FFT / spectrogram"), "KissFFT (BSD 3) (bundled)", "KissFFT (BSD 3) (bundled)", "KissFFT (BSD 3) (bundled)");
        same(Tr("JSON parsing (UltraCanvasJSON)"), "yyjson (MIT) (bundled)");
        dep(Tr("Spell checking"), "Enchant (LGPL 2.1) (optional)\nHunspell (LGPL 2.1) (optional)",
            "NSSpellChecker (system)\nHunspell (LGPL 2.1) (optional)", "ISpellChecker (system)\nHunspell (LGPL 2.1) (optional)");
        same(Tr("Fonts in every package"), "Ubuntu fonts (UFL 1.0)\nInter (OFL 1.1)\nManrope (OFL 1.1)");
        dep(Tr("Emoji fonts"), "Noto Color Emoji (OFL 1.1)\nNoto Emoji (OFL 1.1)", "– (the system's)", "Noto Color Emoji (OFL 1.1)\nNoto Emoji (OFL 1.1)");

        // ===== Optional plugins =====
        header(Tr("PDF plugin (optional)"));
        dep(Tr("PDF rendering"), "MuPDF (AGPL 3)\nmujs (ISC)\ngumbo (Apache 2)\njbig2dec (AGPL 3), openjp2 (BSD 2)", "MuPDF (AGPL 3)\nmujs (ISC)\ngumbo (Apache 2)", "MuPDF (AGPL 3)\nmujs (ISC)\ngumbo (Apache 2)");

        header(Tr("CDR plugin (optional)"));
        same(Tr("CorelDRAW import"), "libcdr (MPL 2.0) (bundled)\nlibrevenge (MPL 2.0)\nlibrevenge-stream (MPL 2.0)\nBoost (BSL 1.0) (headers)");
        same(Tr("Color mgmt / Unicode (optional)"), "LCMS2 (MIT)\nICU (Unicode)");

        header(Tr("Vector formats plugin (optional)"));
        dep(Tr("Vector converters: SVG, XAR, EPS,\nCDR, PDF, EMF, WMF, AI, DXF\n(read & write), DWG (read, R13-R2018)"), "(implemented in UltraCanvas)\nTinyXML2 (zlib)\nzlib (zlib)", "(implemented in UltraCanvas)\nTinyXML2 (zlib)\nzlib (zlib)", "(implemented in UltraCanvas)\nTinyXML2 (zlib)\nzlib (zlib)");
        dep(Tr("DWG write (via DXF)"), "LibreDWG (GPL 3) (optional)\ndxf2dwg CLI tool\n(external process, not linked)", "LibreDWG (GPL 3) (optional)\ndxf2dwg CLI tool\n(external process, not linked)", "LibreDWG (GPL 3) (optional)\ndxf2dwg CLI tool\n(external process, not linked)");

        header(Tr("OCR plugin (optional)"));
        dep(Tr("Optical character recognition"), "Tesseract (Apache 2)\nLeptonica (BSD 2)", "Tesseract (Apache 2)\nLeptonica (BSD 2)", "Tesseract (Apache 2)\nLeptonica (BSD 2)");
        same(Tr("Language data (tessdata)"), "tessdata_fast (Apache 2)\n(downloaded when a language\nis first used)");

        header(Tr("Vectorizer plugin (optional)"));
        dep(Tr("Raster to SVG tracing"), "VTracer (MIT)\nvisioncortex (MIT)\n(Rust, via corrosion)", "VTracer (MIT)\nvisioncortex (MIT)\n(Rust, via corrosion)", "VTracer (MIT)\nvisioncortex (MIT)\n(Rust, via corrosion)");
        dep(Tr("Build toolchain"), "cargo + rustc\ncorrosion-rs (MIT) (FetchContent)", "cargo + rustc\ncorrosion-rs (MIT) (FetchContent)", "cargo + rustc\ncorrosion-rs (MIT) (FetchContent)");

        header(Tr("LaTeX plugin (optional, on-demand module)"));
        dep(Tr("LaTeX math rendering"), "MicroTeX (MIT) (bundled)\nLatin Modern Math (LPPL) (bundled)\nvia Cairo / Pango (core)", "MicroTeX (MIT) (bundled)\nLatin Modern Math (LPPL) (bundled)\nvia Cairo / Pango (core)", "MicroTeX (MIT) (bundled)\nLatin Modern Math (LPPL) (bundled)\nvia Cairo / Pango (core)");

        // ===== Demo application =====
        header(Tr("Demo application"));
        dep(Tr("App icon to .exe (build tool)"), "– (Windows only)", "– (Windows only)", "ImageMagick (ImageMagick)\n(magick CLI)");
        same(Tr("Font of the Myanmar sample"), "Noto Sans Myanmar (OFL 1.1)");
        same(Tr("Sample music"), "\"The Mountain\"\nby Dmitrii Kolesnikov,\nfrom Pixabay");

        // ===== Additional ULTRA OS modules =====
        header(Tr("AudioFX module"));
        same(Tr("Audio effects / decode"), "KissFFT (BSD 3) (bundled)");

        header(Tr("FileLoader module"));
        dep(Tr("No additional third party"), "(core only)", "(core only)", "(core only)");

        header(Tr("IODeviceManager module"));
        dep(Tr("Printers"), "CUPS (Apache 2) (optional)\nIPP (network, via UltraNet)", "CUPS (Apache 2) (optional)\nIPP (network, via UltraNet)", "Win32 (winspool, gdi32)\n(print spooler)\nIPP (network, via UltraNet)");
        same("GutenPrint", "GutenPrint (GPL 2) (optional,\nruntime only, never linked)");
        dep(Tr("Scanners"), "SANE (GPL 2) (optional)\neSCL (network, via UltraNet)", "eSCL (network, via UltraNet)\nICA (planned)", "eSCL (network, via UltraNet)\nWIA, TWAIN (planned)");
        dep(Tr("Cameras"), "V4L2", "– (AVFoundation planned)", "– (Media Foundation planned)");
        dep(Tr("Hot-plug watching"), "libudev (LGPL 2.1) (optional)", "– (no watcher yet)", "– (no watcher yet)");

        header(Tr("PixelFX module"));
        dep(Tr("Image effects"), "libvips (LGPL 2.1)", "libvips (LGPL 2.1)", "libvips (LGPL 2.1)");

        header(Tr("Smart Home module"));
        dep(Tr("Engine, public API,\ndashboard widgets"), "(core only)", "(core only)", "(core only)");
        dep(Tr("Matter backend\n(default ON)"), "(core only)\nstack and crypto in-tree", "(core only)\nstack and crypto in-tree", "bcrypt (system)\nstack and crypto in-tree");
        dep(Tr("Thread backend\n(default ON)"), "(core only)\nmDNS in-tree", "(core only)\nmDNS in-tree", "(core only)\nmDNS in-tree");
        dep(Tr("Zigbee backend\n(default ON)"), "(core only)\nASH/EZSP in-tree", "(core only)\nASH/EZSP in-tree", "(core only)\nASH/EZSP in-tree");
        same(Tr("Z-Wave backend\n(default ON)"), "(core only)\nSerial API in-tree\nTweetNaCl (public domain)");
        same(Tr("Matter root certificates"), "connectedhomeip (Apache 2)\n(certificates only, bundled)");
        dep(Tr("KNX backend\n(default ON)"), "(core only)\nKNXnet/IP over sockets", "(core only)\nKNXnet/IP over sockets", "(core only)\nKNXnet/IP over sockets");

        header(Tr("Ultra AI module"));
        same(Tr("Provider API JSON"), "nlohmann/json (MIT) (bundled)");
        same(Tr("Offline translation"), "Firefox Translations models\n(MPL 2.0, downloaded when the user\nasks; the engine is in-tree)");
        same(Tr("Local language models"), "llama.cpp (MIT)\n(downloaded, runtime only; the\nlinked adapter is optional)");
        same(Tr("Local text to speech"), "Moonshine Voice (MIT) (optional)\nONNX Runtime (MIT)");

        header(Tr("UltraCloud module"));
        dep(Tr("Cloud accounts, uploads and\nshare links (OAuth2 + PKCE)"), "(core only)\nvia the UltraNet, UltraDatabase\nand UltraVault siblings", "(core only)\nvia the UltraNet, UltraDatabase\nand UltraVault siblings", "(core only)\nvia the UltraNet, UltraDatabase\nand UltraVault siblings");
        dep(Tr("Provider API JSON\n(via UltraCanvasJSON)"), "yyjson (MIT) (bundled)", "yyjson (MIT) (bundled)", "yyjson (MIT) (bundled)");

        header(Tr("UltraCrypt module"));
        dep(Tr("Hashing, HMAC, AEAD, key\nderivation, secure random"), "libsodium (ISC) (optional —\nUltraCrypt refuses every\noperation without it)", "libsodium (ISC) (optional —\nUltraCrypt refuses every\noperation without it)", "libsodium (ISC) (optional —\nUltraCrypt refuses every\noperation without it)");
        same(Tr("X.509 certificates, S/MIME"), "OpenSSL (Apache 2) (optional)");
        same(Tr("Post-quantum key exchange"), "mlkem-native (MIT) (bundled)");

        header(Tr("UltraDatabase module"));
        dep(Tr("Embedded SQL engine (Stage 1)"), "SQLite (public domain)", "SQLite (public domain)", "SQLite (public domain)");
        dep(Tr("Networked drivers (Stage 2)"),
            "libpq (PostgreSQL)\nMariaDB Connector/C (LGPL 2.1)\nlibmongoc (Apache 2)\nunixODBC (LGPL 2.1) (all optional)",
            "libpq (PostgreSQL)\nMariaDB Connector/C (LGPL 2.1)\nlibmongoc (Apache 2) (all optional)\nunixODBC (where installed;\nin no package)",
            "ODBC (system)\nlibpq (PostgreSQL)\nMariaDB Connector/C (LGPL 2.1)\nlibmongoc (Apache 2) (all optional)");
        same("DuckDB", "DuckDB (MIT)\n(loaded at run time;\nin no package)");

        header(TrF("{0} module", "UltraIM"));
        same("Telegram", "TDLib (BSL 1.0)\n(downloaded, loaded at run time)");
        same("Signal", "signal-cli (GPL 3) (optional,\nruntime only, never linked)");
        same(Tr("Matrix encryption"), "vodozemac (Apache 2)\n(Rust, via corrosion)");

        header(TrF("{0} module", "UltraLocalisation"));
        same(Tr("JSON parsing (UltraCanvasJSON)"), "yyjson (MIT) (bundled)");

        header(Tr("Ultra Net module"));
        dep(Tr("Core protocols (HTTP/WS/FTP/TLS/DNS)"),
            "libcurl (curl) (system or bundled)\nOpenSSL (Apache 2)\nc-ares (MIT) (optional)\nlibssh2 (BSD 3) (SFTP)",
            "libcurl (curl) (system)\nc-ares (MIT) (optional)",
            "libcurl (curl)\nSchannel (system)\nc-ares (MIT) (optional)");
        dep(Tr("Mail text in any charset"), "iconv (glibc)", "libiconv (LGPL 2.1)", "libiconv (LGPL 2.1)");
        dep(Tr("Native sockets / platform glue"), "POSIX sockets (glibc)", "BSD sockets\nNetwork.framework", "Winsock2 (ws2_32)");
        dep(Tr("Extra protocols (SMTP/MQTT/SSH/gRPC/…)"),
            "libcurl (curl)\nPaho MQTT C (EPL 2.0) (optional)\nrabbitmq-c (MIT) (optional)\nlibcoap (BSD 2) (optional)",
            "libcurl (curl) (system)\nthe others where installed", "libcurl (curl)\nthe others where installed");
        dep(Tr("SNMP, SSH and mDNS plug-ins"),
            "Net-SNMP (BSD 3) (optional)\nlibssh (LGPL 2.1) (optional)\nAvahi (LGPL 2.1) (optional)",
            "Bonjour (system)\nthe others where installed", "DNS-SD (system)\nthe others where installed");
        dep(Tr("JMAP mail plug-in (RFC 8620/8621)"), "nlohmann/json (MIT) (bundled)", "nlohmann/json (MIT) (bundled)", "nlohmann/json (MIT) (bundled)");

        header(TrF("{0} module", "UltraRTC"));
        same(Tr("Calls and data channels"), "libdatachannel (MPL 2.0), plog (MIT)\nlibjuice (MPL 2.0), usrsctp (BSD 3)\nlibsrtp (BSD 3) (all bundled)\nOpenSSL (Apache 2)");
        dep(Tr("Audio and video codecs of calls"), "Opus (BSD 3) (optional)\nFFmpeg (LGPL 2.1) (optional)\n(GPL when built --enable-gpl)",
            "Opus (BSD 3) (optional)\nFFmpeg (LGPL 2.1) (optional,\nin no package)", "Opus (BSD 3) (optional)\nFFmpeg (LGPL 2.1) (optional)\n(GPL when built --enable-gpl)");

        header(TrF("{0} module", "UltraSite"));
        same(Tr("Compressed copies of a site"), "zlib (zlib)\nlibbrotli (MIT) (optional)");

        header(Tr("UltraVault module"));
        dep(Tr("Memory + encrypted-file backends\n(crypto via the UltraCrypt sibling)"), "(core only)", "(core only)", "(core only)");
        dep(Tr("Planned native backends"), "libsecret (LGPL 2.1)\n(planned)", "Keychain\n(planned)", "Credential Manager\n(planned)");

        header(Tr("UltraWin module (Linux / ULTRA OS only)"));
        dep(Tr("Windows-app compatibility\n(Wine tier)"), "Wine (LGPL 2.1) (optional,\nruntime only — spawned as a\nchild process, never linked)", "– (module not built)", "– (module not built)");
        dep(Tr("Component installer (VC++\nruntimes, fonts, .NET, DXVK)"), "winetricks (LGPL 2.1)\n(optional, runtime only)", "– (module not built)", "– (module not built)");
        dep(Tr("VM tier: Windows guest (Stage 2)"), "QEMU (GPL 2) (optional,\nruntime only; KVM through\nthe host kernel)", "– (module not built)", "– (module not built)");
        dep(Tr("VM tier: QMP control JSON"), "yyjson (MIT) (bundled)", "– (module not built)", "– (module not built)");
        dep(Tr("VM tier: RemoteApp client"), "FreeRDP (Apache 2)\n(optional, linked)", "– (module not built)", "– (module not built)");

        header(Tr("VideoFX module"));
        dep(Tr("Probe, effects, encode, mux"), "FFmpeg (LGPL 2.1) (optional)\n(GPL when built --enable-gpl)",
            "FFmpeg (LGPL 2.1) (optional,\nin no package)", "FFmpeg (LGPL 2.1) (optional)\n(GPL when built --enable-gpl)");
        same(Tr("Project files"), "nlohmann/json (MIT) (bundled)");
        same(Tr("Face detection data"), "OpenCV's face cascade\n(data only, bundled)");

        header(Tr("VirtualFS module"));
        dep(Tr("Archive formats"), "libarchive (BSD 2)", "libarchive (BSD 2)", "libarchive (BSD 2)");
        same(Tr("Compression"), "zlib (zlib)\nlibzstd (BSD 3), liblz4 (BSD 2),\nlibbrotli (MIT) (all optional,\nVIRTUALFS_USE_*, default OFF)");
        same(Tr("Planned providers (CHM/LIT, WIM)"), "libmspack (LGPL 2.1)\nwimlib (LGPL 3)\n(not yet wired)");

        header(Tr("WasmHost module"));
        dep(Tr("WebAssembly engine"), "wasmtime (Apache 2)\n(prebuilt C API, downloaded)",
            "wasmtime (Apache 2)\n(opt-in)", "wasmtime (Apache 2)\n(built from its source release\nwith Rust)");

        // ===== Applications and servers with libraries of their own =====
        header(Tr("Applications"));
        same("ChatCube", "rlottie (MIT)\nEFF word list (CC BY 3.0 US)\n(both bundled)");
        dep("UltraMail", "GPGME (LGPL 2.1) (optional)\nGnuPG (GPL 3) (runtime only)\nThunderbird ISPDB (mail servers)",
            "GPGME (LGPL 2.1) (optional)\nGnuPG (GPL 3) (runtime only)\nThunderbird ISPDB (mail servers)",
            "GPGME (LGPL 2.1) (optional)\nGnuPG (GPL 3) (runtime only)\nThunderbird ISPDB (mail servers)");
        same(Tr("Symbol fonts in Word documents"), "dingbat-to-unicode (BSD 2)\n(tables only, bundled)");

        header(Tr("Servers"));
        dep("ChatCube Relay, OAuth,\nUltraAI Model Server", "FastAPI (MIT)\nUvicorn (BSD 3)\ncryptography (Apache 2)", "–", "–");
        dep("UltraStore Portal", "Django (BSD 3)\nPillow (MIT-CMU)\ncryptography (Apache 2)\nBootstrap (MIT), Dropzone (MIT)", "–", "–");

        // ===== What the applications ask for over the network =====
        header(Tr("Online data sources"));
        same(Tr("Maps and place search"), "OpenStreetMap (ODbL 1.0)\nNominatim");
        same(Tr("Weather and air quality"), "Open-Meteo (CC BY 4.0)\n(free service: non-commercial\nuse only), Copernicus CAMS");
        same(Tr("Pictures of the Earth"), "NASA GIBS\nEUMETSAT (CC BY 4.0)\nJapan Meteorological Agency");
        same(Tr("CO2 levels"), "NOAA, Global Monitoring\nLaboratory");
        same(Tr("Share prices"), "Yahoo Finance\nFinnhub (with an own key)");
        same(Tr("Fonts to install (FontFinder)"), "Google Fonts (each font under\nits own open licence)");
        same(Tr("AI models"), "Hugging Face (each model\nunder its own licence)");
        same(Tr("VAT number check (UltraFIBU)"), "VIES (European Commission)\nBZSt (Germany)");

        // ============================================================
        // The UltraCanvasListView table itself
        // ============================================================
        // The tallest cells carry 4 libraries, so size every row for 4 lines.
        const int lineHeight = 16;
        const int maxLines = 4;
        const int rowHeight = lineHeight * maxLines + 8;   // 72 px

        auto listView = std::make_shared<UltraCanvasListView>("DependenciesListView", 0, 0, 920, 730);
        listView->SetModel(model);
        // Rows are not selectable — the links are the interaction here.
        listView->SetSelection(nullptr);

        ListViewStyle style;
        style.showHeader = true;
        style.showGridLines = true;
        style.headerHeight = 28;
        style.headerFontSize = 11;
        style.rowHeight = rowHeight;
        style.alternateRowColors = false;   // grouping bands provide the structure
        listView->SetStyle(style);

        auto delegate = std::make_shared<DependencyCellDelegate>(11.0f, lineHeight, 8);
        delegate->SetRowHeight(rowHeight);
        listView->SetDelegate(delegate);

        // --- Link interaction wiring ---
        // Raw pointer captures are safe: the callbacks live on the listview and
        // are only invoked by it. A shared_ptr capture would create a cycle.
        UltraCanvasListView* lv = listView.get();

        // Popup shown when a library has both a website and a repository.
        auto linkMenu = std::make_shared<UltraCanvasMenu>("DepLinkMenu", 0, 0, 300, 0);
        linkMenu->SetMenuType(MenuType::PopupMenu);

        listView->onCellHovered = [lv, delegate](int row, int column, const Point2Di& posInCell) {
            int segIndex = -1;
            const DepCellSegment* seg = (row >= 0)
                ? delegate->HitTestLink(row, column, posInCell, &segIndex)
                : nullptr;
            if (!seg) { row = -1; column = -1; segIndex = -1; }
            if (!delegate->SetHoveredLink(row, column, segIndex)) return;

            lv->SetMouseCursor(seg ? UCMouseCursor::Hand : UCMouseCursor::Default);
            auto* win = lv->GetWindow();
            if (seg && win) {
                UltraCanvasTooltipManager::UpdateAndShowTooltip(
                    win, BuildLinkTooltip(*seg),
                    UltraCanvasApplication::GetInstance()->GetCurrentEvent().pointerWindow);
            } else {
                UltraCanvasTooltipManager::HideTooltip();
            }
            lv->RequestRedraw();
        };

        listView->onCellClicked = [lv, delegate, linkMenu](int row, int column, const Point2Di& posInCell) {
            const DepCellSegment* seg = delegate->HitTestLink(row, column, posInCell);
            if (!seg) return;
            UltraCanvasTooltipManager::HideTooltip();

            if (seg->kind == DepCellSegment::License && seg->license) {
                OpenURL(seg->license->url);
                return;
            }

            const DepLibrary* lib = seg->lib;
            if (!lib) return;
            bool hasRepo = lib->repo && *lib->repo && std::strcmp(lib->repo, lib->website) != 0;
            if (!hasRepo) {
                // OS frameworks and single-home projects: open directly.
                OpenURL(lib->website);
                return;
            }

            auto* win = lv->GetWindow();
            if (!win) return;
            std::string website = lib->website;
            std::string repo = lib->repo;

            linkMenu->Clear();
            linkMenu->AddItem(MenuItemData::Header(lib->name));
            linkMenu->AddItem(MenuItemData::Action(
                TrF("Website — {0}", ShortenUrlForDisplay(website)), DemoIconPath("menu/globe.svg"),
                [website]() { OpenURL(website); }));
            linkMenu->AddItem(MenuItemData::Action(
                TrF("Source code — {0}", ShortenUrlForDisplay(repo)), DemoIconPath("menu/code.svg"),
                [repo]() { OpenURL(repo); }));
            if (lib->license && *lib->license) {
                if (const DepLicense* lic = FindDepLicense(lib->license)) {
                    std::string licUrl = lic->url;
                    linkMenu->AddItem(MenuItemData::Separator());
                    linkMenu->AddItem(MenuItemData::Action(
                        TrF("License — {0}", lic->fullName), DemoIconPath("menu/file-icons.svg"),
                        [licUrl]() { OpenURL(licUrl); }));
                }
            }
            linkMenu->OpenMenu(
                UltraCanvasApplication::GetInstance()->GetCurrentEvent().pointerWindow,
                *win, PopupElementSettings());
        };

        // As wide as the card and as tall as the page leaves it.
        auto card = DemoKit::CreateCard("DependenciesCard");
        card->SetPadding(4);
        DemoKit::Add(container, card, 1);
        listView->size.width  = CSSLayout::Dimension::Auto();
        listView->size.height = CSSLayout::Dimension::Auto();
        DemoKit::Add(card, listView, 1);

        return container;
    }

} // namespace UltraCanvas

# UltraCanvas/CMakeLists.txt
# UltraCanvas Core Library - Builds as separate static library with optional plugins
# Author: UltraCanvas Framework

cmake_minimum_required(VERSION 3.16)
# CMAKE_INSTALL_LIBDIR / _BINDIR for every install() below, the plug-in
# directories' included - they are added before the INSTALLATION section.
include(GNUInstallDirs)
include(FetchContent)

# Enable the C language: third_party/miniz/miniz.c (ZIP support for ODS/XLSX File
# I/O) and third_party/yyjson/yyjson.c (JSON engine behind UltraCanvasJSON) are C
# sources. Without this, a CXX-only project silently skips compiling .c files,
# causing undefined references to mz_zip_* / yyjson_*.
enable_language(C)

# Enable Objective-C++ on Apple platforms: the macOS backend (GL context managers,
# AVFoundation video, UltraNet TLS/DNS support) ships .mm sources tagged
# LANGUAGE OBJCXX below. The root project() only declares CXX, so without this the
# generate step fails with "The language OBJCXX was requested ... but was not enabled".
if(APPLE)
    enable_language(OBJCXX)
endif()

# ===== LIBRARY DEFINITION =====
# ULTRACANVAS_VERSION is read from the first line of Docs/UltraCanvas/CHANGELOG.md.
# The root CMakeLists.txt already includes this module (include_guard makes the
# second include a no-op); the include here keeps a standalone library configure
# working.
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/UltraCanvasVersion.cmake")
# Where the macOS dependency libraries are (Homebrew's, or CI's vcpkg prefix);
# a no-op include when the root CMakeLists.txt already did it.
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/UltraCanvasMacOSDeps.cmake")
# Which platform backends this library compiles (ULTRACANVAS_HAS_NATIVE_* and
# friends); a no-op include when the root CMakeLists.txt already decided, and
# the decision for an application that adds this directory on its own.
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/UltraCanvasPlatformFeatures.cmake")
set(ULTRACANVAS_LIB_NAME "UltraCanvas")

message(STATUS "")
message(STATUS "========================================")
message(STATUS "Configuring ${ULTRACANVAS_LIB_NAME} v${ULTRACANVAS_VERSION}")
message(STATUS "========================================")

# ===== OPTIONS =====
# Whether this is the framework's own build (the repository's root project), as
# against an application that add_subdirectory()s this directory.
get_filename_component(_uc_repository_root "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
if (BUILD_DEMO_APP OR CMAKE_SOURCE_DIR STREQUAL _uc_repository_root)
    # The shipping and CI configuration is a SHARED core on every desktop
    # platform: one libUltraCanvas.so / .dylib / .dll that every application in
    # the suite loads, with the UI-free modules (UltraNet, UltraWin, UltraCrypt,
    # UltraVault, UltraDatabase, UltraMessage, NetworkMonitor, AudioFX, VirtualFS) folded
    # into it whole - see "MODULE HOMES" below. A static core gives each of the
    # ~20 applications its own copy of the framework and the modules: on macOS
    # that was every .app carrying the whole framework, and on Linux and Windows
    # an app that linked a module archive next to the shared core ended up with
    # a second copy of that module's code and global state.
    # On Linux it is also required for correctness: only a shared libUltraCanvas
    # lets -Wl,--exclude-libs (near the MuPDF link below) hide MuPDF's bundled
    # lcms2mt fork from the system Little-CMS that libvips and the CDR plugin
    # use; a static core skips that isolation, so MuPDF's ICC calls bind to the
    # standard lcms2 and the PDF viewer SIGSEGVs.
    # Default ON here so a plain `cmake ..` matches CI (which passes
    # -DULTRACANVAS_BUILD_SHARED=ON on every row); an explicit -D...=OFF still
    # wins. Without DemoApp too: that is the build of somebody who installs the
    # framework for find_package(UltraCanvas), and a static core that links the
    # vendored libcurl or libdatachannel has no package to install (see
    # "INSTALLATION AND THE CMAKE PACKAGE").
    # Android keeps a static core (no suite there), and so does
    # WebAssembly: a wasm "shared library" is a dynamic-linking side module,
    # and the page is one statically linked program (the WASM block below
    # forces it, whatever the cache holds). Windows forces it ON
    # below whenever the LaTeX plug-in is built, whatever this says. iOS is
    # static too: an app may load a dynamic library only from a signed
    # framework in its own bundle (Docs/UltraCanvas/iOSPortInvestigation.md 4.3).
    if(ANDROID OR EMSCRIPTEN OR IOS)
        option(ULTRACANVAS_BUILD_SHARED "Build shared library instead of static" OFF)
    else()
        option(ULTRACANVAS_BUILD_SHARED "Build shared library instead of static" ON)
    endif()
else()
    # Part of another project's build: one program, linked with the archive.
    option(ULTRACANVAS_BUILD_SHARED "Build shared library instead of static" OFF)
endif ()
option(ULTRACANVAS_PLUGIN_CDR "Build CorelDRAW CDR plugin" ON)
# ON like the other format plugins: it needs libvips, zlib and tinyxml2, which
# are core's own dependencies, so it costs no new one. Off by default it took
# DXF, the DWG family, EMF and WMF out of every default build - including CI's
# - so a file manager built the ordinary way could not read a drawing however
# it registered its plugins.
option(ULTRACANVAS_PLUGIN_VECTOR "Build Vector plugin" ON)
option(ULTRACANVAS_PLUGIN_XAR "Build XARA plugin" ON)
option(ULTRACANVAS_PLUGIN_EPS "Build EPS (PostScript) plugin" ON)
option(ULTRACANVAS_PLUGIN_SVG "Build SVG plugin" OFF)
option(ULTRACANVAS_PLUGIN_PDF "Build PDF plugin" ON)
option(ULTRACANVAS_PLUGIN_OCR "Build OCR plugin (requires tesseract + leptonica)" ON)
option(ULTRACANVAS_PLUGIN_VECTORIZER "Build Vectorizer plugin (raster→SVG via VTracer; requires cargo)" ON)
option(ULTRACANVAS_PLUGIN_LATEX "Build LaTeX math plugin (embedded MicroTeX)" ON)
option(ULTRACANVAS_PLUGIN_MODELS "Build 3D model formats plugin (3DS, OBJ, PLY, DXF 3D, STEP, Alembic, COLLADA, .blend)" ON)
# Which typesetter the LaTeX view uses by default: "native" (the framework's
# own UltraCanvasMathEngine on OpenType MATH fonts) or "microtex" (the vendored
# engine, kept as the oracle for the native one). The environment variable
# ULTRACANVAS_LATEX_ENGINE overrides the choice at run time.
set(ULTRACANVAS_LATEX_ENGINE "native" CACHE STRING "Default LaTeX typesetter: native or microtex")
set_property(CACHE ULTRACANVAS_LATEX_ENGINE PROPERTY STRINGS native microtex)
option(ULTRACANVAS_ENABLE_AUDIO "Enable audio playback & recording (requires backend lib)" ON)
# libvips is part of UltraCanvas on every platform: the desktops' packages,
# Android's sysroot (OS/Android/packaging/vcpkg.json) and WebAssembly's
# (OS/WASM/build-wasm-sysroot.sh) all have it, and there is no switch to build
# without it. The one build that cannot have it is a single-threaded
# WebAssembly program (ULTRACANVAS_WASM_THREADS=OFF below): libvips runs every
# image on a worker thread. That build's raster pictures take the
# HAS_LIBVIPS-guarded fallbacks: PNG through cairo's own reader, JPEG / BMP /
# GIF through the bundled stb_image, SVG through the Vector plugin, QOI
# written but not read.
# WebAssembly only. ON builds with -pthread (Web Workers; the page then needs
# the cross-origin isolation headers for SharedArrayBuffer). OFF builds a
# single-threaded program that any static host can serve; it must link
# against a sysroot built with WASM_THREADS=0 (OS/WASM/build-wasm-sysroot.sh),
# std::thread fails at run time, so Album / Filer background scans do not
# run, and libvips is left out (it runs every image on a worker thread; see
# the WASM platform block below). Measured against each other by the
# wasm-build workflow's variants.
option(ULTRACANVAS_WASM_THREADS "WebAssembly: build with -pthread (Web Workers)" ON)
option(ULTRACANVAS_ENABLE_VIDEO "Enable video playback & recording (requires platform media framework)" ON)
option(ULTRACANVAS_ENABLE_GL "Enable OpenGL 3D surface support" ON)
# Linux: the windowing backend. OFF builds the X11 backend (OS/Linux); ON
# builds the Wayland backend (OS/Linux/Wayland: wl_shm windows under
# xdg-shell, the seat's keyboard and pointer, the wl_data_device clipboard)
# in its place and defines ULTRACANVAS_DISPLAY_WAYLAND for every consumer.
# One library speaks one display protocol; the two backends are not built
# into the same binary. See Docs/UltraCanvas/WaylandDesktopShellProposal.md.
option(ULTRACANVAS_WAYLAND "Linux: build the Wayland windowing backend in place of X11" OFF)

# The LaTeX plugin is a runtime-loaded module that subclasses core UI classes.
# On Unix its undefined core symbols are resolved from the host executable at
# dlopen() time (ENABLE_EXPORTS + RTLD_GLOBAL). Windows PE has no equivalent, so
# the shared code must live in a DLL that both the apps and the plugin import.
if(WIN32 AND ULTRACANVAS_PLUGIN_LATEX AND NOT ULTRACANVAS_BUILD_SHARED)
    message(STATUS "Windows + LaTeX plugin: forcing shared core (ULTRACANVAS_BUILD_SHARED=ON)")
    set(ULTRACANVAS_BUILD_SHARED ON)
endif()

# UltraNet — networking module (HTTP/HTTPS, FTP, WebSocket, TCP/UDP, TLS, DNS).
# Stage 1 ships HTTP/HTTPS + URL utilities on libcurl. Built as a separate
# library target so apps that don't need networking pay no cost.
option(ULTRACANVAS_ENABLE_NET "Build the UltraNet networking library" ON)

# UltraWin — Windows-application compatibility module (Wine tier). Linux /
# ULTRA OS only; silently skipped on other platforms.
option(ULTRACANVAS_ENABLE_ULTRAWIN "Build the UltraWin Windows-app compatibility library" ON)
option(ULTRACANVAS_PLUGIN_SMTP   "Build the UltraNet SMTP plug-in"   ON)
option(ULTRACANVAS_PLUGIN_IMAP   "Build the UltraNet IMAP plug-in"   ON)
option(ULTRACANVAS_PLUGIN_POP3   "Build the UltraNet POP3 plug-in"   ON)
option(ULTRACANVAS_PLUGIN_JMAP   "Build the UltraNet JMAP plug-in (JSON mail over the HTTP core)" ON)
option(ULTRACANVAS_PLUGIN_WEBDAV "Build the UltraNet WebDAV plug-in" ON)
option(ULTRACANVAS_PLUGIN_LDAP   "Build the UltraNet LDAP plug-in"   ON)
option(ULTRACANVAS_PLUGIN_TELNET "Build the UltraNet Telnet plug-in" ON)
option(ULTRACANVAS_PLUGIN_RTSP   "Build the UltraNet RTSP plug-in"   ON)
option(ULTRACANVAS_PLUGIN_MQTT   "Build the UltraNet MQTT plug-in (requires paho-mqtt-c)" ON)
option(ULTRACANVAS_PLUGIN_AMQP   "Build the UltraNet AMQP plug-in (requires rabbitmq-c)" ON)
option(ULTRACANVAS_PLUGIN_COAP   "Build the UltraNet CoAP plug-in (requires libcoap3)"   ON)
option(ULTRACANVAS_PLUGIN_SNMP   "Build the UltraNet SNMP plug-in (requires net-snmp)"   ON)
option(ULTRACANVAS_PLUGIN_SSH    "Build the UltraNet SSH plug-in (requires libssh)"    ON)
option(ULTRACANVAS_PLUGIN_MDNS   "Build the UltraNet mDNS plug-in (Avahi/Bonjour/Win32 DNS-SD)" ON)
option(ULTRACANVAS_PLUGIN_RTMP   "Build the UltraNet RTMP plug-in (libcurl-native)"    ON)
option(ULTRACANVAS_PLUGIN_GRPC   "Build the UltraNet gRPC plug-in (libcurl HTTP/2)"    ON)
option(ULTRACANVAS_PLUGIN_SIP    "Build the UltraNet SIP plug-in (UDP-native)"        ON)
option(ULTRACANVAS_PLUGIN_RTP    "Build the UltraNet RTP receiver plug-in (UDP-native)" ON)

# OpenGL surface support (Linux, macOS and Windows)
# On Windows the WGL backend additionally requires GLEW to load modern GL
# entry points; if GLEW is not found below, GL support is disabled there.
#if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR APPLE OR WIN32)
#    option(ULTRACANVAS_ENABLE_GL "Enable OpenGL 3D surface support" ON)
#else()
#    set(ULTRACANVAS_ENABLE_GL OFF CACHE BOOL "Enable OpenGL 3D surface support" FORCE)
#endif()

# ===== DETECT PLATFORM =====
if(WIN32)
    set(ULTRACANVAS_PLATFORM "Windows")
    set(ULTRACANVAS_PLATFORM_DIR "OS/MSWindows")
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    # Must be tested before APPLE: an iOS toolchain sets APPLE too, and the
    # branch below would pick the AppKit backend (OS/MacOS), which needs
    # Cocoa, IOKit and CoreWLAN, none of which iOS has. The UIKit backend is
    # OS/iOS (Docs/UltraCanvas/iOSPortInvestigation.md). The core compiles
    # with ULTRACANVAS_IOS (PUBLIC, below), which is what a source tests where
    # __APPLE__ alone would mean macOS.
    set(ULTRACANVAS_PLATFORM "iOS")
    set(ULTRACANVAS_PLATFORM_DIR "OS/iOS")
    # For every target here (the core's module archives compile sources of
    # their own); the core also carries it PUBLIC to what links it.
    add_compile_definitions(ULTRACANVAS_IOS=1)
    # Static, and nothing loaded at run time: see ULTRACANVAS_BUILD_SHARED.
    # GL surfaces are OpenGL ES 3 through ANGLE on Metal
    # (iOSPortInvestigation.md 5), from the sysroot's gl feature; the root
    # CMakeLists.txt leaves them off unless asked for, and the platform
    # dependencies below turn them off when ANGLE is not there.
    # Audio (the vendored miniaudio on Core Audio) and video (AVFoundation)
    # need nothing from the sysroot, so they keep their defaults.
    set(ULTRACANVAS_BUILD_SHARED OFF CACHE BOOL "Build shared library instead of static" FORCE)
    # UltraNet builds (ULTRACANVAS_ENABLE_NET, which the root CMakeLists.txt
    # leaves off on iOS unless asked for: it needs the sysroot's net feature,
    # scripts/ios-bootstrap-sysroot.sh --with-net). Its protocol plug-ins do
    # not: each is a MODULE library loaded at run time, which an iOS app may
    # not do.
    foreach(_uc_net_plugin SMTP IMAP POP3 JMAP WEBDAV LDAP TELNET RTSP MQTT AMQP
                           COAP SNMP SSH MDNS RTMP GRPC SIP RTP)
        set(ULTRACANVAS_PLUGIN_${_uc_net_plugin} OFF CACHE BOOL
            "Build the UltraNet ${_uc_net_plugin} plug-in (not on iOS: a loadable module)" FORCE)
    endforeach()
    unset(_uc_net_plugin)
elseif(CMAKE_SYSTEM_NAME MATCHES "^(tvOS|visionOS|watchOS)$")
    # Tested before APPLE for the same reason as iOS above. No backend: the
    # iOS one (OS/iOS) is the nearest start for any of them.
    message(FATAL_ERROR
        "UltraCanvas has no ${CMAKE_SYSTEM_NAME} backend (CMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}).\n"
        "  The macOS backend (OS/MacOS) is AppKit-only and cannot be used there;\n"
        "  the iOS backend (OS/iOS) is UIKit, the nearest start for a port.\n"
        "  What an iOS port needed: Docs/UltraCanvas/iOSPortInvestigation.md")
elseif(APPLE)
    set(ULTRACANVAS_PLATFORM "MacOS")
    set(ULTRACANVAS_PLATFORM_DIR "OS/MacOS")
elseif(ANDROID)
    # Must be tested before UNIX: the Android NDK toolchain satisfies UNIX (and
    # bionic defines __linux__), so an Android build would otherwise silently
    # select the X11/Linux backend and fail on <X11/Xlib.h>.
    #
    # Requires a cross-compiled dependency sysroot (cairo/pango/glib/harfbuzz/
    # fontconfig/freetype/tinyxml2) reachable through PKG_CONFIG_LIBDIR; see
    # Docs/UltraCanvas/AndroidPortInvestigation.md §4.
    set(ULTRACANVAS_PLATFORM "Android")
    set(ULTRACANVAS_PLATFORM_DIR "OS/Android")
    # android_native_app_glue.c (compiled into the platform sources below) is C.
    enable_language(C)
    # GL surfaces run on the GLES/EGL context manager
    # (OS/Android/GLContextManagerEGL_Android.cpp); EGL and GLESv3 come from
    # the NDK sysroot, so no pkg-config probing is needed - see the
    # platform-dependency section below.
elseif(EMSCRIPTEN)
    # Checked before UNIX: the Emscripten toolchain sets UNIX=1 too.
    set(ULTRACANVAS_PLATFORM "WASM")
    set(ULTRACANVAS_PLATFORM_DIR "OS/WASM")
elseif(UNIX)
    set(ULTRACANVAS_PLATFORM "Linux")
    set(ULTRACANVAS_PLATFORM_DIR "OS/Linux")
else()
    message(FATAL_ERROR "Unsupported platform")
endif()


# WebAssembly builds run inside the browser sandbox: no OpenGL context
# managers, no native audio/video frameworks, no sockets for UltraNet, and no
# runtime-loaded plug-in modules. The remaining REQUIRED pkg-config
# dependencies (cairo, pango, fontconfig, freetype, harfbuzz, glib, tinyxml2,
# vips) must come from a wasm sysroot on PKG_CONFIG_PATH under emcmake —
# see OS/WASM/README.md.
if(ULTRACANVAS_PLATFORM STREQUAL "WASM")
    # The wasm sysroot on CMAKE_FIND_ROOT_PATH, for the find_package(ZLIB)
    # of the Models plugin (FBX, .blend) and the VirtualFS bridge; a no-op
    # when the root CMakeLists.txt included it already.
    include("${CMAKE_CURRENT_LIST_DIR}/../cmake/UltraCanvasWasmSysroot.cmake")
    # One statically linked program: see the option above.
    set(ULTRACANVAS_BUILD_SHARED OFF CACHE BOOL "Build shared library instead of static" FORCE)
    set(ULTRACANVAS_ENABLE_GL OFF CACHE BOOL "Enable OpenGL 3D surface support" FORCE)
    set(ULTRACANVAS_ENABLE_AUDIO OFF CACHE BOOL "Enable audio playback & recording (requires backend lib)" FORCE)
    set(ULTRACANVAS_ENABLE_VIDEO OFF CACHE BOOL "Enable video playback & recording (requires platform media framework)" FORCE)
    set(ULTRACANVAS_ENABLE_NET OFF CACHE BOOL "Build the UltraNet networking library" FORCE)
    set(ULTRACANVAS_PLUGIN_CDR OFF CACHE BOOL "Build CorelDRAW CDR plugin" FORCE)
    # The XAR plugin stays on: a static library on zlib alone, it is the
    # Vector plugin's .xar / .web reader - without it ArtCreator in a browser
    # saved a drawing as .xar and could not open it again.
    set(ULTRACANVAS_PLUGIN_EPS OFF CACHE BOOL "Build EPS (PostScript) plugin" FORCE)
    set(ULTRACANVAS_PLUGIN_PDF OFF CACHE BOOL "Build PDF plugin" FORCE)
    set(ULTRACANVAS_PLUGIN_OCR OFF CACHE BOOL "Build OCR plugin (requires tesseract + leptonica)" FORCE)
    set(ULTRACANVAS_PLUGIN_VECTORIZER OFF CACHE BOOL "Build Vectorizer plugin (raster→SVG via VTracer; requires cargo)" FORCE)
    set(ULTRACANVAS_PLUGIN_LATEX OFF CACHE BOOL "Build LaTeX math plugin (embedded MicroTeX)" FORCE)
    # libvips evaluates every image on worker threads (its threadset starts
    # one for the first decode), a program built without -pthread cannot
    # start any (Emscripten's pthread_create answers ENOTSUP), and GLib
    # treats that answer as a programming error: run 23 of wasm-build.yml
    # ended every page of the single-threaded variant with "GLib-ERROR
    # (g_system_thread_new): error 'Not supported' during 'pthread_create'"
    # at the first icon. wasm-vips itself requires threads. So a
    # single-threaded program is a libvips-free one: PNG through cairo's
    # reader, JPEG / BMP / GIF through stb_image, SVG through the Vector
    # plugin, QOI written but not read (ULTRACANVAS_HAS_VIPS, below).
    if(NOT ULTRACANVAS_WASM_THREADS)
        message(STATUS "WebAssembly: single-threaded build - libvips needs worker threads, so it is left out (PNG through cairo's reader, JPEG / BMP / GIF through stb_image, SVG through the Vector plugin)")
    endif()
endif()

# The switch that built without libvips is gone (see above). A build directory
# that still carries it off says so instead of configuring a framework without
# its image pipeline.
if(DEFINED ULTRACANVAS_ENABLE_VIPS AND NOT ULTRACANVAS_ENABLE_VIPS AND NOT (EMSCRIPTEN AND NOT ULTRACANVAS_WASM_THREADS))
    message(FATAL_ERROR "ULTRACANVAS_ENABLE_VIPS=OFF is gone: libvips is part of UltraCanvas on every "
                        "platform. Drop the setting (cmake -U ULTRACANVAS_ENABLE_VIPS) and give the "
                        "build libvips - Android: scripts/android-bootstrap-sysroot.sh; WebAssembly: "
                        "UltraCanvas/OS/WASM/build-wasm-sysroot.sh. Only a single-threaded WebAssembly "
                        "build (-DULTRACANVAS_WASM_THREADS=OFF) goes without it.")
endif()
unset(ULTRACANVAS_ENABLE_VIPS CACHE)


# The core library links fmt::fmt, so it must resolve the dependency itself
# rather than relying on the demo app's FetchContent. Prefer an installed fmt
# (works offline); fall back to fetching the pinned revision.
if(NOT TARGET fmt::fmt)
    find_package(fmt CONFIG QUIET)
    if(fmt_FOUND)
        # find_package makes an imported target that only this directory and
        # its children can see, and the applications are sibling scopes: Texter,
        # UltraFiler and UltraViewer are added from the top level, the others
        # from Apps/. Promote it, or a build with BUILD_DEMO_APP=OFF - the
        # demo's own FetchContent used to supply a global target by accident -
        # stops at generate time with "links to fmt::fmt but the target was
        # not found". The fetched fallback below is global on its own.
        set_target_properties(fmt::fmt PROPERTIES IMPORTED_GLOBAL TRUE)
    else()
        include(FetchContent)
        FetchContent_Declare(
                fmt
                GIT_REPOSITORY https://github.com/fmtlib/fmt
                GIT_TAG        123913715afeb8a437e6388b4473fcc4753e1c9a) # 11.1.4
        # The core's link interface names fmt::fmt, so the installed CMake
        # package (see INSTALLATION AND THE CMAKE PACKAGE below) needs fmt's
        # own package next to it: find_dependency(fmt) in UltraCanvasConfig.
        # A fetched fmt writes one only when asked.
        set(FMT_INSTALL ON CACHE BOOL "Install the fetched fmt beside UltraCanvas" FORCE)
        FetchContent_MakeAvailable(fmt)
        if(EMSCRIPTEN)
            # fmt's format.h uses malloc/free but only gets <cstdlib>
            # transitively; Emscripten's musl/libc++ headers don't leak it,
            # so force the include. PUBLIC: anything including fmt/format.h
            # hits the same hole. CXX-only — C sources cannot include it.
            target_compile_options(fmt PUBLIC
                    $<$<COMPILE_LANGUAGE:CXX>:-include>
                    $<$<COMPILE_LANGUAGE:CXX>:cstdlib>)
        endif()
    endif()
endif()

message(STATUS "Target Platform: ${ULTRACANVAS_PLATFORM}")

# ===== FIND CORE DEPENDENCIES =====
find_package(PkgConfig REQUIRED)

# Cairo - 2D Graphics
pkg_check_modules(CAIRO REQUIRED cairo)

# Pango - Text Layout
pkg_check_modules(PANGO REQUIRED pango pangocairo)

# FontConfig - bundled-font registration (Linux always; Windows when Pango is built with the FontConfig backend).
# Not macOS, whose text is CoreText; iOS is fontconfig and FreeType like Android
# (cairo is built without its Quartz backend there).
if(NOT APPLE OR IOS)
    pkg_check_modules(FONTCONFIG REQUIRED fontconfig)
    # PangoFT2 - part of Pango itself, present wherever Pango is built against
    # FontConfig (which is every platform that reaches this branch). It is
    # linked for exactly one call: pango_fc_font_map_config_changed(), which
    # is what makes a font registered after start-up visible to the Pango
    # contexts that already exist. Not REQUIRED, because a build without it
    # still works - RefreshFontConfiguration() then drops the default font
    # map instead, and the new font is picked up by surfaces created after.
    pkg_check_modules(PANGOFT2 pangoft2)
endif()

pkg_check_modules(HARFBUZZ REQUIRED harfbuzz)
pkg_check_modules(GLIB REQUIRED glib-2.0)
pkg_check_modules(TINYXML2 REQUIRED tinyxml2)

# libvips - image processing. REQUIRED wherever it can run, so a missing dev
# package is a loud configure error rather than a silently crippled build; a
# single-threaded WebAssembly program goes without it (see the WASM block).
# The decision is frozen here: plugin subdirectories (XAR, CDR, OCR,
# Vectorizer) run their own pkg_check_modules(LIBVIPS ...) later, and those
# cached results leak back into this scope after add_subdirectory. Every
# LIBVIPS_FOUND consumer in this file (and the PARENT_SCOPE export) uses this
# variable, so the single-threaded WebAssembly core stays vips-free.
if(EMSCRIPTEN AND NOT ULTRACANVAS_WASM_THREADS)
    set(ULTRACANVAS_HAS_VIPS FALSE)
else()
    pkg_check_modules(LIBVIPS REQUIRED vips vips-cpp)
    set(ULTRACANVAS_HAS_VIPS TRUE)
endif()

# librsvg - parse-once SVG documents (optional). With it, SVG files are parsed
# a single time into a retained document that every rasterization (zoom level,
# HiDPI, layout size) renders from; without it SVG falls back to libvips'
# svgload, which re-reads and re-parses the XML for every requested size.
pkg_check_modules(LIBRSVG librsvg-2.0)
if(LIBRSVG_FOUND)
    message(STATUS "  librsvg: ${LIBRSVG_VERSION} (parse-once SVG documents enabled)")
else()
    message(STATUS "  librsvg: NOT FOUND (SVG re-parses per rasterization via libvips)")
endif()

# libheif - asked which codecs it decodes (optional; only with libvips).
# libvips' HEIF loader takes .heic, .heif and .avif wherever libheif is built
# in, but libheif decodes a HEIC only with an HEVC decoder plug-in and an AVIF
# only with an AV1 one, and it loads those separately. With libheif's headers
# the format inventory asks it (VipsCanDecode) and offers HEIC or AVIF only
# where they decode; without them it goes by the loader's file endings.
if(ULTRACANVAS_HAS_VIPS)
    pkg_check_modules(LIBHEIF libheif)
endif()
if(ULTRACANVAS_HAS_VIPS AND LIBHEIF_FOUND)
    set(ULTRACANVAS_HAS_LIBHEIF TRUE)
    message(STATUS "  libheif: ${LIBHEIF_VERSION} (HEIC / AVIF offered only where they decode)")
else()
    set(ULTRACANVAS_HAS_LIBHEIF FALSE)
endif()

# libjxl - the framework's own JPEG XL loader and saver for a libvips built
# without one (Ubuntu 22.04's; CI builds libjxl from source there). Registered
# as jxlload / jxlsave only where libvips has none, so a libvips with its own
# keeps it (libspecific/Cairo/VipsJxlPlugin.cpp).
if(ULTRACANVAS_HAS_VIPS)
    pkg_check_modules(LIBJXL libjxl)
endif()
if(ULTRACANVAS_HAS_VIPS AND LIBJXL_FOUND)
    set(ULTRACANVAS_HAS_LIBJXL TRUE)
    message(STATUS "  libjxl: ${LIBJXL_VERSION} (JPEG XL through the framework's own loader where libvips lacks one)")
else()
    set(ULTRACANVAS_HAS_LIBJXL FALSE)
    message(STATUS "  libjxl: not found - JPEG XL reads only where libvips has its own loader")
endif()

# poppler-glib - a password-protected PDF on a libvips older than 8.13
# (Ubuntu 22.04 ships 8.12). libvips added pdfload's "password" in 8.13; an
# older one ignores it (GObject warns of an unknown property) and opens every
# PDF with no password, so the right password was reported as the wrong one.
# There PixelFX::FileIO::LoadPdf opens a protected PDF through poppler-glib
# itself - the library that libvips' pdfload is built on, and which libvips-dev
# depends on - and renders it the way pdfload does. A libvips of 8.13 or later
# needs none of this.
set(ULTRACANVAS_PDF_PASSWORD_POPPLER FALSE)
if(ULTRACANVAS_HAS_VIPS AND LIBVIPS_vips_VERSION AND LIBVIPS_vips_VERSION VERSION_LESS 8.13)
    pkg_check_modules(POPPLER_GLIB poppler-glib)
    if(POPPLER_GLIB_FOUND)
        set(ULTRACANVAS_PDF_PASSWORD_POPPLER TRUE)
        message(STATUS "  poppler-glib: ${POPPLER_GLIB_VERSION} (password-protected PDFs - libvips ${LIBVIPS_vips_VERSION} has no pdfload password)")
    else()
        message(WARNING "libvips ${LIBVIPS_vips_VERSION} has no pdfload \"password\" and poppler-glib was not found: "
                        "password-protected PDFs will not open. Install libpoppler-glib-dev, or libvips 8.13 or later.")
    endif()
endif()

# zbar - QR/barcode decoder (optional)
pkg_check_modules(ZBAR zbar)
if(ZBAR_FOUND)
    message(STATUS "  zbar: ${ZBAR_VERSION} (QR decoder enabled)")
else()
    message(STATUS "  zbar: NOT FOUND (QR decoder disabled)")
endif()

# libsodium - cryptographic backend for UltraCrypt (optional but strongly
# recommended). Without it UltraCrypt still builds, but every operation fails
# with BackendUnavailable: there is deliberately no fallback that would let
# data pass through unprotected while reporting success.
pkg_check_modules(SODIUM libsodium)
if(SODIUM_FOUND)
    message(STATUS "  libsodium: ${SODIUM_VERSION} (UltraCrypt enabled)")
else()
    message(STATUS "  libsodium: NOT FOUND — UltraCrypt will refuse every "
                   "operation; encryption and password features are unavailable")
endif()

# FreeType - Font Rendering
# On Windows with vcpkg, use pkg-config since FindFreetype may not locate
# vcpkg's install; under Emscripten the wasm sysroot is only exposed through
# pkg-config (FindFreetype cannot search outside the toolchain root).
if((WIN32 OR EMSCRIPTEN) AND PKG_CONFIG_FOUND)
    pkg_check_modules(FREETYPE REQUIRED freetype2)
else()
    find_package(Freetype REQUIRED)
    set(FREETYPE_INCLUDE_DIRS ${FREETYPE_INCLUDE_DIRS})
    set(FREETYPE_LIBRARIES ${FREETYPE_LIBRARIES})
endif()

# Platform-specific dependencies
if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
    # xrandr: per-monitor DPI query for HiDPI scaling (XRRGetMonitors).
    # xi: XInput2's raw key events, which the desktop shell's "Super" tap
    # watches without grabbing the key (GTK 3 depends on it, so it is
    # installed wherever the GTK dependency below is).
    # xext: the shape extension, which gives the tooltip's own window an
    # empty input region so the pointer passes through it (libxi needs
    # libxext, so it is installed wherever xi is).
    pkg_check_modules(X11 REQUIRED x11 xcursor xrandr xi xext)
    if(ULTRACANVAS_WAYLAND)
        # The Wayland backend: libwayland-client, the cursor themes, and
        # xkbcommon for the seat's keymap. The X11 libraries stay linked:
        # the keysym table is <X11/keysym.h>'s, and the applications' main()
        # calls XInitThreads() on every Linux build. The protocol bindings
        # (xdg-shell, xdg-decoration) are generated by wayland-scanner from
        # wayland-protocols' XML at build time.
        pkg_check_modules(WAYLAND REQUIRED wayland-client wayland-cursor xkbcommon)
        pkg_check_modules(WAYLAND_PROTOCOLS REQUIRED wayland-protocols>=1.18)
        pkg_get_variable(ULTRACANVAS_WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
        pkg_get_variable(ULTRACANVAS_WAYLAND_SCANNER wayland-scanner wayland_scanner)
        if(NOT ULTRACANVAS_WAYLAND_SCANNER)
            find_program(ULTRACANVAS_WAYLAND_SCANNER wayland-scanner REQUIRED)
        endif()
        message(STATUS "  Wayland backend: wayland-client ${WAYLAND_wayland-client_VERSION}, protocols in ${ULTRACANVAS_WAYLAND_PROTOCOLS_DIR}")
    endif()
    # XFixes: the clipboard backend hears of every new clipboard owner (an
    # image or a file copy as much as a text) instead of comparing the text.
    # libXcursor depends on it, so it is installed wherever xcursor is;
    # optional all the same.
    pkg_check_modules(XFIXES xfixes)
    find_package(OpenGL REQUIRED)
    pkg_check_modules(GTK3 REQUIRED gtk+-3.0 gtk+-unix-print-3.0)

    # OpenGL/EGL support for GL surfaces. The surfaces are pbuffers read
    # back into the window's picture, so the context manager needs a
    # display, not a window: EGL on the Wayland connection (or Mesa's
    # surfaceless platform) in a Wayland build, where GLX - an X11 API -
    # is left out; EGL first and GLX as the fallback on X11.
    if(ULTRACANVAS_ENABLE_GL)
        pkg_check_modules(EGL egl)
        if(EGL_FOUND)
            set(ULTRACANVAS_HAS_EGL TRUE)
            message(STATUS "  EGL: ${EGL_VERSION} (primary GL context backend)")
        elseif(ULTRACANVAS_WAYLAND)
            message(STATUS "  Wayland backend: no EGL, so no GL surfaces (ULTRACANVAS_ENABLE_GL forced OFF)")
            set(ULTRACANVAS_ENABLE_GL OFF CACHE BOOL "Enable OpenGL 3D surface support" FORCE)
        else()
            message(STATUS "  EGL: NOT FOUND (will use GLX fallback)")
        endif()
        if(NOT ULTRACANVAS_WAYLAND)
            # GLX is always available with OpenGL on X11
            set(ULTRACANVAS_HAS_GLX TRUE)
        endif()
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
    # Windows SDK provides most dependencies
    # WGL needs GLEW to load modern (GL 3.x/4.x) entry points, since
    # opengl32.dll only exports OpenGL 1.1.
    if(ULTRACANVAS_ENABLE_GL)
        pkg_check_modules(GLEW glew)
        if(GLEW_FOUND)
            set(ULTRACANVAS_HAS_WGL TRUE)
            message(STATUS "  GLEW: ${GLEW_VERSION} (WGL GL function loader)")
        else()
            message(WARNING "  GLEW NOT FOUND - disabling OpenGL surface support on Windows "
                            "(install mingw-w64-x86_64-glew)")
            # Force the cache so the parent scope (demo GL sources) sees it too.
            set(ULTRACANVAS_ENABLE_GL OFF CACHE BOOL "Enable OpenGL 3D surface support" FORCE)
        endif()
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
    find_library(COCOA_FRAMEWORK Cocoa REQUIRED)
    find_library(QUARTZ_FRAMEWORK QuartzCore REQUIRED)
    # UniformTypeIdentifiers (macOS 11+) backs the "Open with" enumeration in
    # OS/MacOS/UltraCanvasMacOSFileAssociations.mm. Not REQUIRED: an older SDK
    # has neither the framework nor its header, and the backend compiles the
    # enumeration out (__has_include) and reports no candidates there.
    find_library(UNIFORMTYPEIDENTIFIERS_FRAMEWORK UniformTypeIdentifiers)
    find_library(CORETEXT_FRAMEWORK CoreText REQUIRED)
    # IOKit + CoreFoundation back the hardware probe
    # (OS/MacOS/UltraCanvasMacOSHardwareInfo.cpp): the registry walk for GPUs,
    # storage, USB and Bluetooth, and the CF property readers around it.
    find_library(IOKIT_FRAMEWORK IOKit REQUIRED)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
    # ImageCaptureCore backs the portable devices on macOS - an iPhone's
    # photos, a camera's card (OS/MacOS/UltraCanvasMacOSPortableDevices.mm).
    find_library(IMAGECAPTURECORE_FRAMEWORK ImageCaptureCore REQUIRED)
    # CoreServices carries FSEvents, behind the folder watch
    # (OS/MacOS/UltraCanvasMacOSFolderWatcher.cpp).
    find_library(CORESERVICES_FRAMEWORK CoreServices REQUIRED)
    # CoreWLAN, IOBluetooth and CoreLocation back UltraCanvasWireless
    # (OS/MacOS/UltraCanvasMacOSWireless.mm): the Wi-Fi networks, the
    # Bluetooth devices, and the Location Services permission macOS 14 asks
    # before it names a network. Not REQUIRED: the backend compiles each part
    # out (__has_include) and says so where an SDK lacks it.
    find_library(COREWLAN_FRAMEWORK CoreWLAN)
    find_library(IOBLUETOOTH_FRAMEWORK IOBluetooth)
    find_library(CORELOCATION_FRAMEWORK CoreLocation)
    # DiskArbitration groups a removable drive's volumes by their disk
    # (OS/MacOS/UltraCanvasMacOSRemovableDrives.mm); without it each volume
    # is an entry of its own.
    find_library(DISKARBITRATION_FRAMEWORK DiskArbitration)
    # ScreenCaptureKit (macOS 12.3+, its screenshots 14+) captures the screen
    # (OS/MacOS/UltraCanvasMacOSScreenCapture.mm): UltraSnip, ChatCube's
    # screenshot button. Not REQUIRED: without it the capture is compiled
    # out (__has_include) and says why.
    find_library(SCREENCAPTUREKIT_FRAMEWORK ScreenCaptureKit)
    # ServiceManagement's SMAppService (macOS 13+) makes a program from the
    # Mac App Store its own login item (OS/MacOS/UltraCanvasMacOSLoginItem.mm):
    # in the App Sandbox no LaunchAgent can be written. Not REQUIRED: without
    # it (__has_include) a sandboxed program cannot start at sign-in.
    find_library(SERVICEMANAGEMENT_FRAMEWORK ServiceManagement)
    # A recording reads ScreenCaptureKit's stream of one area: its frames
    # are CoreMedia sample buffers holding CoreVideo pixel buffers. The
    # video backend links both as well, but only when video is enabled.
    find_library(COREMEDIA_FRAMEWORK CoreMedia)
    find_library(COREVIDEO_FRAMEWORK CoreVideo)
    # OpenGL (CGL) backs only the GL surface. Apple has deprecated it since
    # macOS 10.14, so it is looked up only when that surface is wanted, and an
    # SDK without it turns the surface off instead of failing the configure -
    # as a missing GLEW does on Windows. It was REQUIRED unconditionally, so
    # even -DULTRACANVAS_ENABLE_GL=OFF could not configure without it. CI's
    # "Verify OpenGL backend enabled" step still fails when CGL goes missing.
    if(ULTRACANVAS_ENABLE_GL)
        find_library(OPENGL_FRAMEWORK OpenGL)
        if(OPENGL_FRAMEWORK)
            set(ULTRACANVAS_HAS_CGL TRUE)
        else()
            message(WARNING "  OpenGL.framework NOT FOUND in the macOS SDK - disabling "
                            "OpenGL surface support")
            # Force the cache so the parent scope (demo GL sources) sees it too.
            set(ULTRACANVAS_ENABLE_GL OFF CACHE BOOL "Enable OpenGL 3D surface support" FORCE)
        endif()
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
    # EGL + GLES 3 headers/libraries ship in every NDK sysroot; the GLES
    # context manager binds EGL_OPENGL_ES_API (ES 3 preferred, ES 2 fallback).
    if(ULTRACANVAS_ENABLE_GL)
        set(ULTRACANVAS_HAS_EGL TRUE)
        message(STATUS "  EGL: NDK sysroot (OpenGL ES context backend)")
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "iOS")
    # iOS's own OpenGL ES (EAGL) is deprecated; GL surfaces are OpenGL ES 3
    # and EGL through ANGLE on Metal, static, from the sysroot's gl feature
    # (OS/iOS/packaging/ports/angle). The EGL context manager is Android's,
    # which is plain EGL + GLES 3.
    if(ULTRACANVAS_ENABLE_GL)
        find_package(unofficial-angle CONFIG QUIET)
        if(TARGET unofficial::angle::libEGL AND TARGET unofficial::angle::libGLESv2)
            set(ULTRACANVAS_HAS_EGL TRUE)
            # Global, so the applications that link the static core resolve
            # its link line wherever they are defined.
            foreach(_uc_angle_target libEGL libGLESv2 libANGLE)
                if(TARGET unofficial::angle::${_uc_angle_target})
                    set_target_properties(unofficial::angle::${_uc_angle_target}
                                          PROPERTIES IMPORTED_GLOBAL TRUE)
                endif()
            endforeach()
            unset(_uc_angle_target)
            message(STATUS "  EGL: ANGLE on Metal (OpenGL ES context backend)")
        else()
            message(WARNING "  ANGLE not found in the iOS sysroot - no GL surfaces "
                            "(build it with scripts/ios-bootstrap-sysroot.sh --with-gl)")
            set(ULTRACANVAS_ENABLE_GL OFF CACHE BOOL "Enable OpenGL 3D surface support" FORCE)
        endif()
    endif()
endif()

# ===== DEFINE INCLUDE DIRECTORY =====
set(ULTRACANVAS_INCLUDE_DIR ${CMAKE_CURRENT_LIST_DIR}/include)
set(ULTRACANVAS_INCLUDE_DIR ${ULTRACANVAS_INCLUDE_DIR} PARENT_SCOPE)
set(ULTRACANVAS_PLATFORM ${ULTRACANVAS_PLATFORM} PARENT_SCOPE)

# ===== COLLECT SOURCE FILES =====

# Core sources
set(ULTRACANVAS_CORE_SOURCES
        # Platform-specific sources
        #${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasString.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCommonTypes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasEvent.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasUtils.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasLaunchScreen.cpp
        # Kept out of UltraCanvasUtils.cpp so that file stays linkable on
        # its own; this one needs UltraCanvasJSON for the Dropbox
        # configuration. (The plain text helpers live in the
        # UltraCanvasTextUtils library, linked below.)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCloudStorage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasGitRepository.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasUtilsUtf8.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasApplication.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRenderInterface.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTooltipManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCaret.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasWindow.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMenu.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasEditMenu.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCommandRegistry.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMenuLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCommandConfigWidget.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasLocalisationEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasUIElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextInput.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextInput_SpellCheck.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasClipboard.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasClipboardDib.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAccessibility.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAccessibilityBridge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasElementDebug.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasContainer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasGroupBox.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSplitPane.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDirtyRectManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextArea.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextArea_Markdown.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMarkdownInlineFormat.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMarkdownLineFormat.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasInlineMath.cpp
        # Spell checking. The per-platform backend that defines
        # CreateNativeSpellCheckBackend() is picked up by the
        # ${ULTRACANVAS_PLATFORM_DIR}/*.cpp glob below - do not list it here or
        # it lands in the build twice.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextArea_SpellCheck.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpellChecker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/SpellCheckSpacing.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/SpellCheckCommonWords.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpellCheckDialogs.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSystemLanguage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/SpellCheckLanguageNames.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/SpellCheckBackendHunspell.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextArea_Hex.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDropdown.cpp
        # The installed fonts' catalogue (families, styles, formats) and the
        # font list that shows it, each name in its own font.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasInstalledFonts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFontPicker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDatePicker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAutoComplete.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasImageAnimation.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasImageElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasImageViewer.cpp
        # UltraCanvasMediaViewer.cpp: part of the selectable MediaViewer widget - see WIDGET SYSTEM below
        # UltraCanvasMediaViewerWindow.cpp: part of the selectable MediaViewer widget - see WIDGET SYSTEM below
        # Raster editing: layer / selection / document model, brush engine and
        # the editable paint surface (UltraPaint)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRasterLayer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRasterSelection.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRasterDocument.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasBrushEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPaintSurface.cpp
        # Text layers: the words drawn into a layer through the WYSIWYG element
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRasterText.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVectorRaster.cpp
        # The vector drawing viewer (VectorStorage::VectorDocument on screen,
        # zoom / pan / bounding-box selection). The model it shows is in
        # core/DataFormats below.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVectorElement.cpp
        # The editing canvas: page, rulers, guides, grid, snapping, selection
        # handles and tool hooks over a VectorDocument (the vector twin of
        # UltraCanvasPaintSurface).
        # UltraCanvasVectorCanvas.cpp: a selectable widget - see WIDGET SYSTEM below
        # The gradient ramp editor (stops on a strip).
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasGradientEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTreeView.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasColumnsTreeView.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasListModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasListSortFilterProxy.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasListView.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasListDelegate.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasListSelection.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTabbedContainer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasButton.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasKeyShortcut.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasShortcutInput.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasBreadcrumb.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasLabel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextSelection.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSyntaxTokenizer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasLanguageDetect.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasLabeledToggleBase.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCheckbox.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRadio.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSwitch.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasGraphicsPluginSystem.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSegmentedControl.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPasswordStrengthMeter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPasswordRuleLegend.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasToolbar.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasToolbarLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasToolGroupButton.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasScrollbar.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasScrollbarPainter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSmoothScroll.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSlider.cpp
        # Tone curve model + interactive curve editor (Curves dialog, image tools)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasToneCurve.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCurveEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasHistogramModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/UltraCanvasCurvesDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/UltraCanvasMetadataDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/UltraCanvasModelViewDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpinner.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTimePicker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPagination.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRating.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasReferencePointPicker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTableSizePicker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasStepper.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasChip.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasChipGroup.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCard.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCollapsiblePanel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasToolPanelStack.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasToolRows.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSidebarNavigation.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasBadge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasWaveSeparator.cpp
        # A sample of a line at a width in screen pixels (a line width field's preview)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasStrokePreview.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDesktopShell.cpp
        # A window manager inside the program, for a backend that draws one
        # output for many windows (Android's desktop mode, MobilePC), and the
        # title bar it puts above a window
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasEmbeddedWindowManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasEmbeddedWindowFrame.cpp
        # Applications that run inside their host program (MobilePC's)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasHostedApps.cpp
        # Choosing an area of the screen over a frozen capture (UltraSnip, ChatCube)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasScreenAreaPicker.cpp
        # A screen drawn as a monitor, a laptop or a tablet, and its name
        # (the choices of a screen in UOS-Settings, UltraSnip and ChatCube)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasScreenPicture.cpp
        # A slippy map from OpenStreetMap's tiles: the element, a map drawn
        # into any rectangle, a map picture (ChatCube's locations)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMapView.cpp
        # Where this device is; the backends are OS/<Platform>/UltraCanvas*Geolocation.*,
        # picked up by the platform glob, and this is the fallback
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasGeolocation.cpp
        # Wi-Fi and Bluetooth operated from a panel (join, pair, connect).
        # The backends are OS/<Platform>/UltraCanvas*Wireless.*, picked up by
        # the platform glob below; this is the shared half and the fallback.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasWireless.cpp
        # The drives a person plugs in and "Safely remove" for them; backends
        # OS/<Platform>/UltraCanvas*RemovableDrives.*, by the platform glob.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRemovableDrives.cpp
        # How long the person has been away, the backlight and suspend, for a
        # desktop that is the only one in its session; backend
        # OS/Linux/UltraCanvasLinuxSystemPower.cpp, by the platform glob.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSystemPower.cpp
        # A program's own icon in the notification area (tray, menu bar);
        # backends OS/<Platform>/UltraCanvas*TrayIcon.*, by the platform
        # glob; this is the shared half and the fallback.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTrayIcon.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasBusyIndicator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasColorPicker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasColorSwatchBar.cpp
        # UltraCanvasColorPaletteManager.cpp: a selectable widget - see WIDGET SYSTEM below
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSplashScreen.cpp
        # UltraCanvasSlideshow.cpp: a selectable widget - see WIDGET SYSTEM below
        # UltraCanvasAlbum.cpp: a selectable widget - see WIDGET SYSTEM below
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFilerWidget.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFilePreviews.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFilePreviewsBuiltin.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasNativeFileIcons.cpp
        # The icon the HOST desktop draws for a file type (Explorer / Finder /
        # the icon theme), as opposed to the one a file carries itself. The
        # lookups are per platform and live under OS/<Platform>/, picked up by
        # the platform glob below; this is the shared cache key plus the no-op
        # backend for the platforms with no desktop to ask.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasHostFileIcons.cpp
        # Windows shell links (.lnk) and the icon resources they point at,
        # both parsed from the files themselves so a Windows disk shows its
        # shortcuts and programs with their own icons on every platform.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasShellLink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasIconResource.cpp
        # Freedesktop desktop entries (.desktop): the Linux/BSD shortcut, and
        # the icon-theme lookup its Icon= names need. Shared by the file
        # display and the "Open with" service, which used to parse the format
        # privately.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDesktopEntry.cpp
        # Apple property lists (Info.plist, .webloc) in both encodings, and
        # the macOS application bundles and shortcut files built on them.
        # Read without an Apple API, so a Mac disk mounted anywhere shows its
        # applications with their real names and icons.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPropertyList.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMacBundle.cpp
        # Folders the user picked, kept reachable across launches - a
        # security-scoped bookmark on iOS (OS/iOS/UltraCanvasiOSFolderAccess.mm),
        # nothing to keep elsewhere.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFolderAccess.cpp
        # Preview bitmaps vector documents (Xara, ZIP-based CorelDRAW)
        # carry inside themselves - what the filer thumbnails them from.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasEmbeddedPreview.cpp
        # Font definition files (ttf/otf/woff/...) read as documents: name
        # records for the metadata, a line of their own glyphs for the
        # thumbnail. Pure FreeType, so it needs no installed font.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFontFile.cpp
        # ... and the glyph browser built on it: the detail view for a font.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFontViewer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileAssociations.cpp
        # Retention for everything UltraCanvas caches as files: stamp
        # what is served, sweep what has not been. Shared by the
        # "Open with" icon cache and the Filer thumbnail cache.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDiskCache.cpp
        # Thumbnails that survive the process that made them, so a
        # folder costs its decode once rather than once per launch.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasThumbnailDiskCache.cpp
        # Pictures a view keeps drawing (album, slideshow) follow a file
        # saved over: checked on a worker, never on the paint path.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasImageFileWatch.cpp
        # ... and are decoded there too, for a view that scrolls (album).
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPictureDecodeQueue.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasModalDialog.cpp
        # The page an application shows with nothing open: title, hint, the
        # entries opened last, the open action, the app's own new-thing fields.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasStartPage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAppSettings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSettingsPageKit.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSettingsFolder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileDialogSettings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasEmojiSettings.cpp
        # The proxy every application connects through (Proxy.conf, followed
        # by UltraNet), and the dialog that sets it.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasProxySettings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasProxySettingsDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAppLookChoice.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTabDesign.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasThemeFollow.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAppearanceSettings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSettingsWatcher.cpp
        # Whether the computer has a font for a text, by script.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFontCoverage.cpp
        # A notification's click outside the bus: the Windows backend under
        # OS/MSWindows/ (the platform glob), the no-ops in here elsewhere.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasNotificationActivation.cpp
        # Per-format save settings (JPEG quality, PNG compression ...) kept
        # for every application, the dialog that edits them, and the Save
        # dialog's draggable file icon.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileSaveSettings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileSaveSettingsDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasExportPreview.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileDragIcon.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasProgressDialog.cpp
        # Go to Line (a text editor's line / line:column question).
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasGoToLineDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFolderWatcher.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPortableDevices.cpp
        # The phone's gallery (Android: OS/Android/, picked up by the platform
        # glob), or a desktop's Pictures and Videos folders.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPhotoLibrary.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasNetworkPlaces.cpp
        # "Is this file in use by another program" - the question behind
        # every failed overwrite. Platform backend under OS/<Platform>/.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileLock.cpp
        # One running copy per user: the single-instance lock. Platform
        # backend under OS/<Platform>/.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasInstanceLock.cpp
        # Move to the Recycle Bin / Trash. Platform backend under
        # OS/<Platform>/; Android and WebAssembly get the fallback in here.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTrash.cpp
        # A copy keeps the original's dates (created / modified / accessed).
        # Platform backend under OS/<Platform>/UltraCanvas<Platform>FileTimes.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileTimes.cpp
        # "Delete as administrator": the UAC relaunch behind a permission
        # failure. Windows backend under OS/MSWindows/, picked up by the
        # platform glob; every other platform gets the fallbacks in here.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasElevatedFileOperations.cpp
        # Deleting for good, and why it failed: "in use" (no administrator
        # helps) told apart from "not permitted", read-only folders and
        # Windows' delete-pending entries handled. Windows backend under
        # OS/MSWindows/, picked up by the platform glob; std::filesystem
        # everywhere else, in here.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileRemoval.cpp
        # An installed Windows package whose ImageMagick coder carries a
        # system DLL's name (mpr.dll, 0.9.92 and older, or a newer package
        # extracted over it) is put right before the image subsystem starts.
        # Windows backend under OS/MSWindows/, picked up by the platform
        # glob; every other platform gets the no-op in here.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCoderModuleRepair.cpp
        # "Extract and run": a program inside an archive, unpacked to a run
        # folder, started, and its folder removed once it has ended. POSIX
        # launch in here; the Windows one (a job object) under OS/MSWindows/.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasArchiveRun.cpp
        # Mounted volumes + notification when that set changes. The platform
        # backend lives in OS/<Platform>/UltraCanvas*VolumeMonitor.* and is
        # picked up by the platform glob.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVolumeMonitor.cpp
        # The desktop session locking and unlocking. The platform backend
        # lives in OS/<Platform>/UltraCanvas*SessionLock.* and is picked up by
        # the platform glob.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSessionLock.cpp
        # Starting a program when the user signs in. The platform backend
        # lives in OS/<Platform>/UltraCanvas*LaunchAtLogin.* and is picked up
        # by the platform glob.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasLaunchAtLogin.cpp
        # Installing a font for the user (a font manager's "Install"). The
        # platform backend lives in OS/<Platform>/UltraCanvas*UserFonts.* and
        # is picked up by the platform glob.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasUserFonts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileLoader.cpp
        # ExtractText: the words in a file (documents, PDF, spreadsheets,
        # pictures through text recognition, recordings through speech to text).
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileLoaderText.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileLoaderConvert.cpp
        # LoadPicture: any file - bitmap, layered image, drawing, 3D model -
        # as a picture of the size a place needs.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasFileLoaderPicture.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSupportedFormats.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMediaCodecRegistry.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasNewDocumentDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/CSSLayout/Dimension.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/CSSLayout/Layout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/CSSLayout/LayoutUtils.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/CSSLayout/Element.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/CSSLayout/AbsoluteLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/CSSLayout/FlexLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/CSSLayout/GridLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/CSSLayout/TableLayout.cpp

        # Collision-aware placement of annotation labels around shapes.
        # Part of the layout engine, not of any chart/diagram plugin.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasLabelPlacement.cpp
        # Element plugin system: registry + DSO loader (element plugin proposal P1/P2)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPluginLoader.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasElementPlugins.cpp

        # HTMLReader: the framework's one implementation of reading HTML and
        # CSS - parser, DOM, CSS parser and selector matcher, cascade,
        # DOM→element builder on the CSSLayout engine, HTML→UCRichDocument
        # importer. Always built; the eBook engines, UltraMail and the Vector
        # plugin's SVG reader use it. Docs/UltraCanvas/UltraCanvasHTMLReader.md.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/HTMLDocument.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/HTMLParser.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/HTMLSourceText.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/CSSStyleSheet.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/HTMLStyleResolver.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/HTMLElementBuilder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/HTMLForms.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/HTMLRichDocumentImporter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/HTMLReader/HTMLPageLoader.cpp

        # UltraScript: the scripting language of the applications - values,
        # parser, executor, standard library, and the object model an
        # application describes itself with. Docs/Modules/UltraScript/README.md.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptValue.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptParser.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptEnglish.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptReading.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptWriter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptObject.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptLibrary.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptExecutor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptRecorder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptExchange.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptInterface.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraScript/UltraScriptApplications.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasScriptWindow.cpp

        # eBook foundation: chapter-oriented engine interface + ZIP/DEFLATE
        # container access (format engines register themselves here).
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasEBookTypes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/eBook/IEBookEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/eBook/EBookArchive.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/eBook/EPUBEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/eBook/FB2Engine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/eBook/MOBIEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/eBook/TXTEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasEBookViewer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasWebView.cpp

        # Hardware inventory and sensors (CPU/GPU/NPU/memory/storage/network/
        # USB/Bluetooth) plus the ready-made system-information panel. The probe
        # itself lives in OS/<Platform>/UltraCanvas*HardwareInfo.cpp and is
        # picked up by the platform glob below.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasHardwareInfo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasHardwareInfoPanel.cpp

        # IODeviceManager: peripherals the application *operates* (scanners,
        # cameras, printers), as opposed to UltraCanvasHardwareInfo above,
        # which only describes the host. Platform backends live in
        # OS/<Platform>/UltraCanvas*IODevice*.cpp and are picked up by the
        # platform glob below; they attach themselves to the manager through
        # core/IODeviceManager/UltraCanvasIODeviceBackends.cpp.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevice.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceBackends.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterTypes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterPage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrintDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrintDialogSubmit.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterRaster.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterRasterTarget.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterJobSource.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterGutenPrintModels.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterGutenPrint.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceCameraTypes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceCamera.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceScannerTypes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceScannerImage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceScanner.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceDnsSd.cpp
        # Trust on first use for devices reached over HTTPS with the
        # self-signed certificate nearly all of them have.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceTlsTrust.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceScannerESCLProtocol.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceScannerESCL.cpp
        # IPP driverless printing: the encoding and the page format are pure
        # and always built; the backend compiles to nothing without UltraNet.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterIPPProtocol.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterPwgRaster.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterIPP.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODeviceWatcherFallback.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAudio.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAudioFXBridge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAudioDevices.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAudioPlayer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAudioRecorder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraRTC/UltraRTCAudioDevices.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraRTC/UltraRTCVideoDevices.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAudioPlayerElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAudioRecorderElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasWaveformElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoTimelineModel.cpp
        # UltraCanvasVideoTimeline.cpp: a selectable widget - see WIDGET SYSTEM below
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTheme.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTimecodeField.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideo.cpp
        # A clip's technical facts from its container headers (no decoder)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoFileInfo.cpp
        # A sound file's facts and tags from its headers (no decoder)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAudioFileInfo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoDevices.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoPlayer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoThumbnail.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoRecorder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoPlayerElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoRecorderElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoTile.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoHoverPreview.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartElementBase.cpp
        # Chart engine: model layer + three-phase render driver (chart engine proposal P1)
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartAxis.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartProjection.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartLabels.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartSeries.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartTheme.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartHighlights.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartAnalysis.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartDistribution.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasControlLimits.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/UltraCanvasChartEngineElement.cpp
        # Engine ports of the legacy charts (Docs/UltraCanvas/UltraCanvasEngineCharts.md)
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineLineChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineScatterChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineWaterfallChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineDivergingBarChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineDumbbellChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineMekkoChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineFinancialChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineHeatmapChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineRadarChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineRadialBarChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEngineBarChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEnginePieChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasEnginePolarChart.cpp
        # Charts built on the engine with no legacy twin
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasImportancePerformanceModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasImportancePerformanceChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasTernaryModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasTernaryChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasHistogramChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasRidgelineModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasRidgelineChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasSpiralModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/Engine/Charts/UltraCanvasSpiralChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartLegend.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasSpecificChartElements.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartDataStructures.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasFinancialChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasDivergingBarChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasDumbbellChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasFunnelChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasPyramidChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasWaterfallChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasMekkoChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasNestedAreaChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasPopulationChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasJitterPlotElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasQuadrantChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasGanttChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasTimelineChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasKanbanBoard.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasCumulativeFlowChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasPieChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasSunburstChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasConnectionRenderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChordChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasCircularInfoGraphic.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasRadialBarChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasCircularProgressChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasPolarChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasRadarChartElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasColormap.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasHeatmapChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasCalendarHeatmap.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasHexbinChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasContourGrid.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasMarchingSquares.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasContourChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasContourSurface3D.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasScatterPlot3D.cpp
        # GL-backed variant; compiles to an empty TU when ULTRACANVAS_ENABLE_GL is off
        # (the header then aliases the class onto the software renderer above).
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasContourSurfaceGL.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasBubbleChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasSTFT.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasSpectrogram.cpp
        # (The FFT of the spectrogram, KissFFT, is compiled into uc-audiofx.)
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasArcDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasAdjacencyDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasAdjacencyMatrix.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasDiagramViewport.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasMindMapLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasMindMap.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasMindMapIO.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasSankey.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasPacketLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasPacketTemplates.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasPacketParser.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasPacketDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasVennDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasSWOTDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasPerformanceMatrixModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasPerformanceMatrix.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasParliamentDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasCircleDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasTickerBoard.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasFishboneModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasFishboneText.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasFishboneDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasMatrixModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasMatrixDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasTimelineDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasWordCloudDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasDendrogram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasDendrogramLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasBlockDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasDiagramRouting.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasClassLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasClassDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasSequenceModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasSequenceTextExport.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasSequenceDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasUMLModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasUMLNotation.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasUMLTextExport.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasCppReverseEngineer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasFlowChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasPertChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasNodeDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasERDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasGourceTree.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasGitGraphLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasGitGraphMermaid.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasGitGraph.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasTreeMapElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasFlowChartPalette.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasGaugeDiagramElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasGaugeClockDesigns.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasCompositorDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasRequirementModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasRequirementDiagram.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasRequirementDiagramLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Diagrams/UltraCanvasRequirementDiagramRender.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/UltraCanvasBarcodeElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/UltraCanvasBarcodeEncoders.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/CodabarEncoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/Code128Encoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/Code39Encoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/Code93Encoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/EANUPCEncoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/ITFEncoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/MSIEncoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/PharmacodeEncoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Barcode/Encoders/Standard25Encoder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/QRCode/UltraCanvasQRCode.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/QRCode/third_party/qrcodegen.cpp

        # The seam that lets the Filer's thumbnails and the media viewer
        # display a format core cannot itself read: core declares what it
        # wants and RegisterModelFormatsPlugin() fills it in, so the
        # dependency still runs plugin -> core. See
        # include/UltraCanvasModelPreview.h.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasModelPreview.cpp

        # The same seam for vector drawings: core owns the document model and
        # the renderer but not one reader, so RegisterVectorFormatsPlugin()
        # lends it the Vector plugin's. Without it the media viewer and the
        # Filer could only show a drawing that carried a preview bitmap.
        # See include/UltraCanvasVectorPreview.h.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVectorPreview.cpp

        # The software mesh rasterizer: a shaded three-quarter still with no
        # GL anywhere in it. Written for the Filer's thumbnails, which are
        # produced on background workers that have no current context, and
        # shared with UltraCanvasSTLElement's non-GL fallback, which used to
        # print a line of text where the model should be.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasModelRaster.cpp

        # STL 3D model loader/saver (self-contained, no external deps).
        # The GL-backed viewer in UltraCanvasSTLElement.cpp compiles to a 2D
        # fallback automatically when ULTRACANVAS_ENABLE_GL is off.
        # The loader and element stay in core because the Filer's thumbnails
        # need them and STL needs nothing to read; every other 3D format lives
        # in the Models plugin (Plugins/Models/CMakeLists.txt) along with the
        # ModelDocument <-> Mesh3D bridge, and reaches these two through the
        # seam above rather than by being linked here.
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Models/STL/UltraCanvasSTLLoader.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Models/STL/UltraCanvasSTLElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Models/STL/UltraCanvasSTLPlugin.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Text/UltraCanvasMarkdown.cpp
        #        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartElement.cpp
        #        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartCoreRendering.cpp
        #        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartBasicTypes.cpp
        #        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartRenderer.cpp
        #        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasFinancialCharts.cpp
        # Spreadsheet component (Cell + Types are header-only)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheet.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetPrint.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetChartIO.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetChartGallery.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetPicture.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetPivot.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetPivotIO.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetPivotDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasGalleryPicker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetRulesDialogs.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetComponent.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetSheet.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetFormula.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetFormulaFunctions.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetFormulaValues.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetFileIO.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetXlsxIO.cpp
        # Legacy Excel 5.0-2003 workbooks (.xls, BIFF5/BIFF8): the reader and
        # the spreadsheet's LoadXLS
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetXls.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetXlsIO.cpp
        # Cell-formatting menu (alignment, number formats, colours, sizing)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetFormatMenu.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetNumberFormat.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetNumberFormatDialog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetFormulaEntry.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetSpellCheck.cpp
        # CSV/TSV "Text Import" options dialog (depends on the spreadsheet element)
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/UltraCanvasCSVImportDialog.cpp
        # CSV/TSV "Text Export" options dialog (depends on the spreadsheet element)
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/UltraCanvasCSVExportDialog.cpp
        # Vendored miniz (ZIP support for ODS/XLSX File I/O)
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz/miniz.c

        # DataFormats section: general-purpose JSON API (UltraCanvasJSON) backed
        # by the vendored yyjson engine (built once as the uc-yyjson archive
        # below, shared with UltraWin's QMP client)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasJSON.cpp

        # DataFormats section: the universal 3D scene structure
        # (ModelStorage::ModelDocument) every 3D file format reads into and
        # writes out of - the 3D counterpart of VectorStorage::VectorDocument.
        # ModelMath holds the vectors and matrices both halves are built from;
        # BrepStorage holds the exact trimmed-surface bodies STEP, IGES, ACIS,
        # Parasolid, OpenNURBS and DWG 3DSOLID carry, and tessellates them.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasModelMath.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasPolygonTriangulation.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasBrepStorage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasModelStorage.cpp
        # The framework's universal 2D vector document structure
        # (VectorStorage::VectorDocument) and its IRenderContext renderer.
        # Core rather than plugin-owned so that UI elements, tests and
        # applications can hold and draw a drawing whether or not the
        # Vector format-converter plugin (Plugins/Vector) is built.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasVectorStorage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasVectorRenderer.cpp
        # Polygon booleans and offsetting over the model's paths (combine
        # shapes, the contour effect).
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasVectorGeometry.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasVectorFractal.cpp
        # The editing layer over it (selection, history, hit testing, the
        # transform / arrange / group / align operations) and the Bezier node
        # model a shape editor edits paths through.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasVectorEdit.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasBezierPath.cpp

        # DataFormats section: the AutoCAD Color Index palette, shared by the
        # 2D vector converters and the 3D model converters.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasCADPalette.cpp

        # Reusable ZIP package layer (ODF/OPC containers)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasZipPackage.cpp
        # The UCD v2 container (*.ucd): header, thumbnail, sections, INDX
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasUCDContainer.cpp
        # OLE2 compound files (the legacy Office containers: .doc, .xls)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasCompoundFile.cpp
        # Outlook .msg (a compound file): the media viewer shows one as a message.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasOutlookMessage.cpp
        # Password-protected .xlsx / .docx (ECMA-376 agile encryption), on
        # UltraCrypt - linked below, after the module is defined
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasOfficeEncryption.cpp
        # Password-protected OpenDocument packages (.odt / .ods / .odp): per-entry
        # AES-CBC keyed with PBKDF2, on UltraCrypt
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasOdfEncryption.cpp
        # PowerPoint (.pptx) and OpenDocument (.odp / .fodp) decks read as
        # text: slides, shapes, tables, notes
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPresentationPptx.cpp
        # ... and written (a PptxPresentation, or a document laid out as a deck)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPresentationPptxWriter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPresentationModel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPresentationPrint.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSlideDeckEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSlideEdit.cpp
        # Copy and paste between cells, documents and slides (tables, text, the office clipboard's chart)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasOfficeClipboard.cpp
        # ... played as a show (transitions, timings) and the presenter view beside it
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSlideShowPlayer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPresentationOdp.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPresentationOdpWriter.cpp
        # ... and PowerPoint 97-2003 decks (.ppt / .pps / .pot), read into the same model
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPresentationPpt.cpp
        # ... and a slide drawn as a picture from what it reads (previews)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPptxSlideRender.cpp
        # DrawingML's 187 preset shapes (ECMA-376's definitions): outlines and
        # text rectangles for a shape's size and adjust values
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDrawingMLPresets.cpp
        # ... and the slides as a document's pages, for the page views (UltraViewer)
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasPresentationPages.cpp
        # UCRichDocument: the block/run document model + its Markdown/HTML/plain
        # serializers. Lives in core (not the Word plugin) because framework
        # elements edit it - see UltraCanvasRichTextEdit / UCRichDocumentEditor.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichDocument.cpp
        # Editing core over UCRichDocument (UI-free: positions, commands, undo)
        # and the element that renders and edits it.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichDocumentEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichTextEdit.cpp
        # Its document dialogs: page setup, paragraph, styles, table, picture,
        # contents, caption, cross-reference, footnote, comments.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichTextEditDialogs.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTableFormatBox.cpp
        # Its navigator: the document's outline (UI-free) and the side panel
        # that lists it - headings, tables, pictures, comments, notes, changes.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichDocumentOutline.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDocumentNavigator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichDocumentChart.cpp
        # DrawingML charts and colours, read alike from .docx, .pptx and .xlsx
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasDrawingML.cpp
        # ... and OpenDocument's chart objects, alike from .odt and .odp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasOdfChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextFormatBar.cpp
        # Its pages, for the printers that draw rather than take its PDF.
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichTextPrint.cpp
        # A picture or a drawing on one page, and a PDF's pages, for printing
        # (the Media Viewer's Print).
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMediaPrint.cpp
        # Word-processing formats: ODT/DOCX/DOC readers and writers
        # (used by FileLoader::OpenTextDocument and Texter)
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/Word/UltraCanvasWordDocumentIO.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/Word/UltraCanvasOdtFormat.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/Word/UltraCanvasDocxFormat.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/Word/UltraCanvasDocLegacyFormat.cpp
        # OfficeArt drawings (shapes, pictures) of the binary formats, .doc and .ppt alike
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/Word/UltraCanvasOfficeArt.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/Word/UltraCanvasMathToLatex.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/Word/UltraCanvasSymbolFonts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/LaTeX/UltraCanvasLaTeXDocumentReader.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSpreadsheetFileIO.cpp
        # Add Windows/Mac sources as needed
        #        ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraCanvasWindowsDoubleBuffer.cpp
)

# ===== CHART SYSTEM (chart engine proposal §12) =====
# Selectable charts compile into the library only when named in
# ULTRACANVAS_CHARTS ("all", empty, or a ;-list of keys); every selectable
# chart NOT compiled in is built as its own runtime module
# (ultracanvas-chart-<name>) that registers through the element plugin loader.
# Legacy charts (pre-engine) stay unconditionally bundled until each is
# migrated to a descriptor - the selectable set grows as they migrate.
option(ULTRACANVAS_ENABLE_CHARTS "Build the chart engine and chart types" ON)
set(ULTRACANVAS_CHARTS "" CACHE STRING
    "Selectable charts linked into the library: 'all', empty, or a ;-list of keys")
option(ULTRACANVAS_CHART_RUNTIME_MODULES
    "Build unselected charts as runtime-loadable modules" ON)
set(ULTRACANVAS_CHART_MODULE_GRANULARITY "chart" CACHE STRING
    "Runtime module packaging: chart|family (family reserved for grouped packaging)")

# Platforms without dlopen fall back to compile-time selection (proposal §12.11).
# Android counts too: an app is a .so loaded by the VM (no host executable to
# resolve core symbols from) and dlopen outside the APK's lib/ dir is blocked.
if((EMSCRIPTEN OR ANDROID OR IOS) AND ULTRACANVAS_CHART_RUNTIME_MODULES)
    message(STATUS "Charts: no dynamic loading on this platform - runtime modules disabled")
    set(ULTRACANVAS_CHART_RUNTIME_MODULES OFF)
endif()

# --- selectable chart table (key -> kebab name, sources, plugin glue, register fn)
set(UC_CHART_KEYS ParallelCoordinate)
set(UC_CHART_ParallelCoordinate_KEBAB   "parallel-coordinate")
set(UC_CHART_ParallelCoordinate_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasParallelAxisModel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasParallelCoordinateChart.cpp)
set(UC_CHART_ParallelCoordinate_PLUGIN
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasParallelCoordinateChartPlugin.cpp)
set(UC_CHART_ParallelCoordinate_HEADER  "Plugins/Charts/UltraCanvasParallelCoordinateChart.h")
set(UC_CHART_ParallelCoordinate_REGISTER "RegisterParallelCoordinateChartElement")

set(UC_CHART_SELECTED_KEYS "")
set(UC_CHART_MODULE_KEYS "")
if(ULTRACANVAS_ENABLE_CHARTS)
    if(ULTRACANVAS_CHARTS STREQUAL "all")
        set(UC_CHART_SELECTED_KEYS ${UC_CHART_KEYS})
    elseif(NOT ULTRACANVAS_CHARTS STREQUAL "")
        foreach(key IN LISTS ULTRACANVAS_CHARTS)
            if(NOT key IN_LIST UC_CHART_KEYS)
                message(FATAL_ERROR "ULTRACANVAS_CHARTS names unknown chart '${key}' (known: ${UC_CHART_KEYS})")
            endif()
            list(APPEND UC_CHART_SELECTED_KEYS ${key})
        endforeach()
    endif()
    foreach(key IN LISTS UC_CHART_KEYS)
        if(NOT key IN_LIST UC_CHART_SELECTED_KEYS)
            list(APPEND UC_CHART_MODULE_KEYS ${key})
        endif()
    endforeach()
    # A chart left out must exist as a module, or the build would have it in
    # no form at all - and a document naming it would find out only at run
    # time. On a platform that cannot load a module (WebAssembly, Android) the
    # selection falls back to compiling it in (proposal §12.11): there is no
    # other way to have it, and the selection is empty by default, so leaving a
    # chart out there is not a choice anybody made. Where modules were turned
    # off, or a static core on Windows rules them out (a module there links the
    # core DLL), leaving a chart out loses it, and the configure stops.
    if(UC_CHART_MODULE_KEYS AND (EMSCRIPTEN OR ANDROID OR IOS))
        message(STATUS "Charts: no runtime modules on this platform - compiling in [${UC_CHART_MODULE_KEYS}]")
        list(APPEND UC_CHART_SELECTED_KEYS ${UC_CHART_MODULE_KEYS})
        set(UC_CHART_MODULE_KEYS "")
    elseif(UC_CHART_MODULE_KEYS AND (NOT ULTRACANVAS_CHART_RUNTIME_MODULES OR (WIN32 AND NOT ULTRACANVAS_BUILD_SHARED)))
        if(NOT ULTRACANVAS_CHART_RUNTIME_MODULES)
            set(uc_charts_unavailable_why "ULTRACANVAS_CHART_RUNTIME_MODULES is off")
        else()
            set(uc_charts_unavailable_why "a module on Windows needs the shared core (ULTRACANVAS_BUILD_SHARED=ON)")
        endif()
        string(REPLACE ";" ", " uc_charts_unavailable_text "${UC_CHART_MODULE_KEYS}")
        message(FATAL_ERROR "${uc_charts_unavailable_text} would be neither compiled in nor built as a "
            "module: ${uc_charts_unavailable_why}. Add ${uc_charts_unavailable_text} to "
            "ULTRACANVAS_CHARTS (or use 'all'), or turn the runtime modules on with a shared core.")
    endif()

    foreach(key IN LISTS UC_CHART_SELECTED_KEYS)
        list(APPEND ULTRACANVAS_CORE_SOURCES ${UC_CHART_${key}_SOURCES})
    endforeach()
    message(STATUS "Charts: compiled in [${UC_CHART_SELECTED_KEYS}], modules [${UC_CHART_MODULE_KEYS}]")
else()
    # Chart-free core: drop every chart, engine included - but not the part
    # of Plugins/Charts that code outside it is built on. Every diagram
    # derives from UltraCanvasChartElementBase (the Matrix and Packet
    # diagrams draw UltraCanvasChartLegend too), the progress dialog
    # (UltraCanvasFileLoader's, among others) shows a
    # UltraCanvasCircularProgressChart, and those use UltraCanvasColormap.
    # Dropped with the rest, the library still built and anything using a
    # diagram or the progress dialog failed to link.
    list(FILTER ULTRACANVAS_CORE_SOURCES EXCLUDE REGEX "Plugins/Charts/")
    list(APPEND ULTRACANVAS_CORE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartElementBase.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasChartLegend.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasCircularProgressChart.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Charts/UltraCanvasColormap.cpp)
    # The bridge that draws a word-processing document's chart with the engine
    # (core/UltraCanvasRichDocumentChart.cpp) calls the engine's charts, so no
    # program could link this core with it. Its chart-free form makes no
    # chart, and the rich text view then draws the chart's shapes.
    list(REMOVE_ITEM ULTRACANVAS_CORE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichDocumentChart.cpp)
    list(APPEND ULTRACANVAS_CORE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasRichDocumentChartNone.cpp)
    message(STATUS "Charts: DISABLED - core keeps only the chart base the diagrams and the progress dialog use")
endif()

# Generated registration TU: always present (possibly an empty body) so apps
# can call UltraCanvas_RegisterSelectedCharts() unconditionally.
set(UC_CHART_REG_INCLUDES "")
set(UC_CHART_REG_CALLS "")
set(UC_CHART_REG_ANCHOR "")
if(ULTRACANVAS_ENABLE_CHARTS)
    # In a STATIC core the linker keeps only referenced archive members, so a
    # host that never names the chart engine would strip it - and a runtime
    # chart module would then fail to resolve its base-class symbols at
    # dlopen. Calling UltraCanvas_RegisterSelectedCharts() (the documented
    # startup call) anchors the engine objects into the host (§12.11).
    string(APPEND UC_CHART_REG_INCLUDES "#include \"Plugins/Charts/Engine/UltraCanvasChartEngineElement.h\"\n#include \"Plugins/Charts/UltraCanvasColormap.h\"\n")
    string(APPEND UC_CHART_REG_ANCHOR "
// Anchors the chart engine and its shared support objects into static hosts
// so runtime chart modules can resolve them at dlopen.
const void* UltraCanvas_ChartEngineAnchor() {
    static const void* const anchors[] = {
        &typeid(UltraCanvasChartEngineElement),
        reinterpret_cast<const void*>(&SampleColormap),
    };
    return anchors;
}
")
endif()
foreach(key IN LISTS UC_CHART_SELECTED_KEYS)
    string(APPEND UC_CHART_REG_INCLUDES "#include \"${UC_CHART_${key}_HEADER}\"\n")
    string(APPEND UC_CHART_REG_CALLS "    ${UC_CHART_${key}_REGISTER}();\n")
endforeach()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/UltraCanvasChartRegistration.cpp.in
               ${CMAKE_CURRENT_BINARY_DIR}/generated/UltraCanvasChartRegistration.generated.cpp
               @ONLY)
list(APPEND ULTRACANVAS_CORE_SOURCES
     ${CMAKE_CURRENT_BINARY_DIR}/generated/UltraCanvasChartRegistration.generated.cpp)

# ===== WIDGET SYSTEM (element plugin proposal §4, widgets) =====
# The widget counterpart of the chart selection above. A selectable widget
# compiles into the library when named in ULTRACANVAS_WIDGETS ("all" - the
# default -, empty, or a ;-list of keys) and registers from the generated
# UltraCanvas_RegisterSelectedWidgets(); one NOT named there is built as its
# own runtime module (ultracanvas-widget-<name>, in <build>/Plugins/Elements)
# that registers through the element plugin loader. Widgets stay bundled by
# default (proposal goal 4, §10.4): only a lean build that leaves one out
# turns it into a module. An application that uses a widget's typed API
# needs it compiled in; the top-level CMakeLists refuses a configuration that
# leaves one out (ultracanvas_require_widgets: DemoApp, UltraVideo, UltraPaint,
# ArtCreator).
set(ULTRACANVAS_WIDGETS "all" CACHE STRING
    "Selectable widgets linked into the library: 'all', empty, or a ;-list of keys")
option(ULTRACANVAS_WIDGET_RUNTIME_MODULES
    "Build unselected widgets as runtime-loadable modules" ON)
if((EMSCRIPTEN OR ANDROID OR IOS) AND ULTRACANVAS_WIDGET_RUNTIME_MODULES)
    message(STATUS "Widgets: no dynamic loading on this platform - runtime modules disabled")
    set(ULTRACANVAS_WIDGET_RUNTIME_MODULES OFF)
endif()

# --- selectable widget table (key -> kebab name, sources, plugin glue, header,
# register fn). _ANCHORS: one expression per core object file the module needs
# that a host with a UI of its own may not otherwise link - a function, a
# member function or &typeid(Class) defined in that file - with the headers
# declaring them in _ANCHOR_INCLUDES. A static host keeps those objects when
# it calls UltraCanvas_RegisterSelectedWidgets(), so the module resolves them
# at dlopen. ElementModulesTest loads every module into a host with nothing but
# one plain element, so a missing anchor fails it with the undefined symbol.
set(UC_WIDGET_KEYS VideoTimeline Slideshow Album ColorPaletteManager VectorCanvas MediaViewer ProfilePicture)
set(UC_WIDGET_VideoTimeline_KEBAB    "video-timeline")
set(UC_WIDGET_VideoTimeline_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVideoTimeline.cpp)
set(UC_WIDGET_VideoTimeline_PLUGIN
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Widgets/UltraCanvasVideoTimelinePlugin.cpp)
set(UC_WIDGET_VideoTimeline_HEADER   "UltraCanvasVideoTimeline.h")
set(UC_WIDGET_VideoTimeline_REGISTER "RegisterVideoTimelineElement")
set(UC_WIDGET_VideoTimeline_ANCHOR_INCLUDES "UltraCanvasVideoTimelineModel.h")
set(UC_WIDGET_VideoTimeline_ANCHORS "&TimelineDeriveStarts")

set(UC_WIDGET_Slideshow_KEBAB    "slideshow")
set(UC_WIDGET_Slideshow_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSlideshow.cpp)
set(UC_WIDGET_Slideshow_PLUGIN
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Widgets/UltraCanvasSlideshowPlugin.cpp)
set(UC_WIDGET_Slideshow_HEADER   "UltraCanvasSlideshow.h")
set(UC_WIDGET_Slideshow_REGISTER "RegisterSlideshowElement")
set(UC_WIDGET_Slideshow_ANCHOR_INCLUDES "UltraCanvasImageFileWatch.h")
set(UC_WIDGET_Slideshow_ANCHORS
    "&UltraCanvasImageFileWatch::SetDrawnImages")

set(UC_WIDGET_Album_KEBAB    "album")
set(UC_WIDGET_Album_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasAlbum.cpp)
set(UC_WIDGET_Album_PLUGIN
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Widgets/UltraCanvasAlbumPlugin.cpp)
set(UC_WIDGET_Album_HEADER   "UltraCanvasAlbum.h")
set(UC_WIDGET_Album_REGISTER "RegisterAlbumElement")
set(UC_WIDGET_Album_ANCHOR_INCLUDES "UltraCanvasImageFileWatch.h" "UltraCanvasPictureDecodeQueue.h" "UltraCanvasImageAnimation.h" "UltraCanvasVideoHoverPreview.h" "UltraCanvasVideoThumbnail.h" "UltraCanvasMenu.h")
set(UC_WIDGET_Album_ANCHORS
    "&UltraCanvasImageFileWatch::SetDrawnImages"
    "&UltraCanvasPictureDecodeQueue::Find"
    "&UCImageAnimationController::GetCurrentFramePixmap"
    "&UltraCanvasVideoHoverPreview::Begin"
    "&CaptureVideoThumbnailPixmap"
    "&GetDefaultMenuCheckboxShape")

set(UC_WIDGET_ColorPaletteManager_KEBAB    "color-palette-manager")
set(UC_WIDGET_ColorPaletteManager_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasColorPaletteManager.cpp)
set(UC_WIDGET_ColorPaletteManager_PLUGIN
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Widgets/UltraCanvasColorPaletteManagerPlugin.cpp)
set(UC_WIDGET_ColorPaletteManager_HEADER   "UltraCanvasColorPaletteManager.h")
set(UC_WIDGET_ColorPaletteManager_REGISTER "RegisterColorPaletteManagerElement")
set(UC_WIDGET_ColorPaletteManager_ANCHOR_INCLUDES "UltraCanvasColorSwatchBar.h" "UltraCanvasColorPicker.h" "UltraCanvasLabel.h" "UltraCanvasButton.h" "UltraCanvasTextInput.h")
set(UC_WIDGET_ColorPaletteManager_ANCHORS
    "&typeid(UltraCanvasColorSwatchBar)"
    "&ColorPickerStyle::Light"
    "&typeid(UltraCanvasLabel)"
    "&typeid(UltraCanvasButton)"
    "&typeid(UltraCanvasTextInput)")

set(UC_WIDGET_VectorCanvas_KEBAB    "vector-canvas")
set(UC_WIDGET_VectorCanvas_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVectorCanvas.cpp)
set(UC_WIDGET_VectorCanvas_PLUGIN
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Widgets/UltraCanvasVectorCanvasPlugin.cpp)
set(UC_WIDGET_VectorCanvas_HEADER   "UltraCanvasVectorCanvas.h")
set(UC_WIDGET_VectorCanvas_REGISTER "RegisterVectorCanvasElement")
set(UC_WIDGET_VectorCanvas_ANCHOR_INCLUDES "DataFormats/UltraCanvasVectorEdit.h")
set(UC_WIDGET_VectorCanvas_ANCHORS
    "&VectorEdit::OwnPaintBounds")

set(UC_WIDGET_MediaViewer_KEBAB    "media-viewer")
set(UC_WIDGET_MediaViewer_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMediaViewer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasMediaViewerWindow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasSvgFileInfo.cpp)
set(UC_WIDGET_MediaViewer_PLUGIN
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Widgets/UltraCanvasMediaViewerPlugin.cpp)
set(UC_WIDGET_MediaViewer_HEADER   "UltraCanvasMediaViewer.h")
set(UC_WIDGET_MediaViewer_REGISTER "RegisterMediaViewerElement")
# The viewer reaches some 45 core objects (every view it shows a file in) and
# the modules folded into a shared core (UltraNet's MIME reader, UltraCrypt).
# Anchoring all of that into a static host would keep the viewer's whole
# weight in every lean application, which is what leaving it out was for; so
# its module is built against the shared core only - the shipping
# configuration on every desktop platform - and needs no anchors there.
set(UC_WIDGET_MediaViewer_SHARED_CORE_ONLY ON)

# The round profile picture, its editor row, the cropper and the crop dialog
# (ChatCube's Edit profile, DemoApp). Two type names from one module.
set(UC_WIDGET_ProfilePicture_KEBAB    "profile-picture")
set(UC_WIDGET_ProfilePicture_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasProfilePicture.cpp)
set(UC_WIDGET_ProfilePicture_PLUGIN
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Widgets/UltraCanvasProfilePicturePlugin.cpp)
set(UC_WIDGET_ProfilePicture_HEADER   "UltraCanvasProfilePicture.h")
set(UC_WIDGET_ProfilePicture_REGISTER "RegisterProfilePictureElement")
set(UC_WIDGET_ProfilePicture_ANCHOR_INCLUDES "UltraCanvasSlider.h" "UltraCanvasButton.h" "UltraCanvasLabel.h" "UltraCanvasModalDialog.h" "UltraCanvasFileLoader.h")
set(UC_WIDGET_ProfilePicture_ANCHORS
    "&typeid(UltraCanvasSlider)"
    "&typeid(UltraCanvasButton)"
    "&typeid(UltraCanvasLabel)"
    "&UltraCanvasDialogManager::CreateDialog"
    "&UltraCanvasFileLoader::OpenFileDialog")

set(UC_WIDGET_SELECTED_KEYS "")
set(UC_WIDGET_MODULE_KEYS "")
if(ULTRACANVAS_WIDGETS STREQUAL "all")
    set(UC_WIDGET_SELECTED_KEYS ${UC_WIDGET_KEYS})
elseif(NOT ULTRACANVAS_WIDGETS STREQUAL "")
    foreach(key IN LISTS ULTRACANVAS_WIDGETS)
        if(NOT key IN_LIST UC_WIDGET_KEYS)
            message(FATAL_ERROR "ULTRACANVAS_WIDGETS names unknown widget '${key}' (known: ${UC_WIDGET_KEYS})")
        endif()
        list(APPEND UC_WIDGET_SELECTED_KEYS ${key})
    endforeach()
endif()
foreach(key IN LISTS UC_WIDGET_KEYS)
    if(NOT key IN_LIST UC_WIDGET_SELECTED_KEYS)
        list(APPEND UC_WIDGET_MODULE_KEYS ${key})
    endif()
endforeach()
# A widget left out must exist as a module, or the build would have it in no
# form at all - and an application or a document asking for it by name would
# only find out at run time. Three things can rule its module out: no runtime
# modules here (WebAssembly, Android, or the option off), a static core on
# Windows (a module there links the core DLL), and a static core for a widget
# whose module is built against a shared core only (MediaViewer). Any of them
# stops the configure, naming the widgets and the ways out.
set(uc_widgets_unavailable "")
set(uc_widgets_unavailable_why "")
foreach(key IN LISTS UC_WIDGET_MODULE_KEYS)
    if(NOT ULTRACANVAS_WIDGET_RUNTIME_MODULES)
        list(APPEND uc_widgets_unavailable ${key})
        set(uc_widgets_unavailable_why "this build has no runtime modules (ULTRACANVAS_WIDGET_RUNTIME_MODULES is off, or the platform cannot load one)")
    elseif(WIN32 AND NOT ULTRACANVAS_BUILD_SHARED)
        list(APPEND uc_widgets_unavailable ${key})
        set(uc_widgets_unavailable_why "a module on Windows needs the shared core (ULTRACANVAS_BUILD_SHARED=ON)")
    elseif(UC_WIDGET_${key}_SHARED_CORE_ONLY AND NOT ULTRACANVAS_BUILD_SHARED)
        list(APPEND uc_widgets_unavailable ${key})
        set(uc_widgets_unavailable_why "its module is built against a shared core only (ULTRACANVAS_BUILD_SHARED=ON)")
    endif()
endforeach()
if(uc_widgets_unavailable)
    string(REPLACE ";" ", " uc_widgets_unavailable_text "${uc_widgets_unavailable}")
    message(FATAL_ERROR "${uc_widgets_unavailable_text} would be neither compiled in nor built as a "
        "module: ${uc_widgets_unavailable_why}. Add ${uc_widgets_unavailable_text} to "
        "ULTRACANVAS_WIDGETS (or use 'all'), or build a shared core.")
endif()
foreach(key IN LISTS UC_WIDGET_SELECTED_KEYS)
    list(APPEND ULTRACANVAS_CORE_SOURCES ${UC_WIDGET_${key}_SOURCES})
endforeach()
# The top-level CMakeLists and Tests/ check an application's widgets against these.
set_property(GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN "${UC_WIDGET_SELECTED_KEYS}")
set_property(GLOBAL PROPERTY ULTRACANVAS_WIDGET_MODULES "${UC_WIDGET_MODULE_KEYS}")
message(STATUS "Widgets: compiled in [${UC_WIDGET_SELECTED_KEYS}], modules [${UC_WIDGET_MODULE_KEYS}]")

# Generated registration TU: always present, so apps can call
# UltraCanvas_RegisterSelectedWidgets() unconditionally.
set(UC_WIDGET_REG_INCLUDES "")
set(UC_WIDGET_REG_CALLS "")
set(UC_WIDGET_REG_ANCHOR "")
foreach(key IN LISTS UC_WIDGET_SELECTED_KEYS)
    string(APPEND UC_WIDGET_REG_INCLUDES "#include \"${UC_WIDGET_${key}_HEADER}\"\n")
    string(APPEND UC_WIDGET_REG_CALLS "    ${UC_WIDGET_${key}_REGISTER}();\n")
endforeach()
set(uc_widget_anchors "")
if(ULTRACANVAS_WIDGET_RUNTIME_MODULES)
    foreach(key IN LISTS UC_WIDGET_MODULE_KEYS)
        foreach(inc IN LISTS UC_WIDGET_${key}_ANCHOR_INCLUDES)
            string(APPEND UC_WIDGET_REG_INCLUDES "#include \"${inc}\"\n")
        endforeach()
        foreach(anchor IN LISTS UC_WIDGET_${key}_ANCHORS)
            string(APPEND uc_widget_anchors "    KeepForWidgetModules(${anchor});   // ${key}\n")
        endforeach()
    endforeach()
endif()
if(uc_widget_anchors)
    string(APPEND UC_WIDGET_REG_INCLUDES "#include <typeinfo>\n")
    string(APPEND UC_WIDGET_REG_ANCHOR "
// Keeps in a static host the core objects the widget modules need: a volatile
// store cannot be optimised away, so each anchor stays a reference the linker
// resolves from the archive. Called from the registration below.
namespace {
template <typename T> void KeepForWidgetModules(T anchor) {
    static T volatile sink;
    sink = anchor;
}
} // namespace

void UltraCanvas_WidgetModuleAnchors() {
${uc_widget_anchors}}
")
    string(APPEND UC_WIDGET_REG_CALLS "    UltraCanvas_WidgetModuleAnchors();\n")
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/UltraCanvasWidgetRegistration.cpp.in
               ${CMAKE_CURRENT_BINARY_DIR}/generated/UltraCanvasWidgetRegistration.generated.cpp
               @ONLY)
list(APPEND ULTRACANVAS_CORE_SOURCES
     ${CMAKE_CURRENT_BINARY_DIR}/generated/UltraCanvasWidgetRegistration.generated.cpp)

# libvips-dependent sources
if(ULTRACANVAS_HAS_VIPS)
    list(APPEND ULTRACANVAS_CORE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/PixelFX/PixelFX.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/PixelFX/PixelFXImageInfo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/PixelFX/PixelFXMetadataDecode.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/PixelFX/PixelFXPage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/UltraCanvasImageExportDialog.cpp
    )
endif()

# ===== IODEVICEMANAGER: CUPS PRINTER BACKEND (optional) =====
# CUPS is the printing system on both Linux and macOS, with the same library
# and the same API, so the backend is one file in core/ rather than a copy
# under each platform directory that would drift apart. Without CUPS the
# module still builds and simply registers no printer backend. Not in the
# browser, which has no printing system: the toolchain finds host programs,
# so the host's cups-config answered for the wasm build and the link asked
# for a -lcups that does not exist there. Nor on iOS, for the same reason: the
# Mac's own cups-config would answer for an iOS build, and iOS has no CUPS.
if(UNIX AND NOT EMSCRIPTEN AND NOT IOS)
    pkg_check_modules(ULTRACANVAS_CUPS QUIET cups)
    if(NOT ULTRACANVAS_CUPS_FOUND)
        # Older CUPS installs ship cups-config instead of a .pc file.
        find_program(CUPS_CONFIG_EXECUTABLE cups-config)
        if(CUPS_CONFIG_EXECUTABLE)
            execute_process(COMMAND ${CUPS_CONFIG_EXECUTABLE} --libs
                            OUTPUT_VARIABLE ULTRACANVAS_CUPS_LDFLAGS
                            OUTPUT_STRIP_TRAILING_WHITESPACE)
            separate_arguments(ULTRACANVAS_CUPS_LDFLAGS)
            set(ULTRACANVAS_CUPS_FOUND TRUE)
            set(ULTRACANVAS_CUPS_VERSION "via cups-config")
        endif()
    endif()
endif()

if(ULTRACANVAS_CUPS_FOUND)
    message(STATUS "  CUPS: ${ULTRACANVAS_CUPS_VERSION} - printer backend ENABLED")
    set(ULTRACANVAS_HAS_CUPS TRUE)
    list(APPEND ULTRACANVAS_CORE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/core/IODeviceManager/UltraCanvasIODevicePrinterCUPS.cpp)
else()
    message(STATUS "  [-] CUPS - not found (no printer backend on this build)")
    set(ULTRACANVAS_HAS_CUPS FALSE)
endif()

# ===== IODEVICEMANAGER: GUTENPRINT RENDERER (optional, all platforms) =====
# GutenPrint is RUN, NOT LINKED, and that is a licensing decision rather than
# a technical one: libgutenprint is GPL-2.0-or-later and UltraCanvas is MIT,
# so linking it would make every distributed binary GPL. GutenPrint ships its
# own programs - a CUPS driver interface that lists models and emits PPDs, and
# a filter that turns a page of raster into the printer's own command language
# - and running a program creates no such obligation. This repository already
# treats QEMU and Wine the same way.
#
# So there is nothing to link and no header to find: detection only records
# whether the tools are present at BUILD time, for the status line. The
# renderer looks for them again at RUN time, because the machine that builds
# and the machine that prints are routinely not the same one, and it is simply
# not offered when they are absent.
find_program(ULTRACANVAS_GUTENPRINT_DRIVER_EXE
    NAMES gutenprint.5.3 gutenprint.5.2
    PATHS /usr/lib/cups/driver /usr/libexec/cups/driver /usr/lib64/cups/driver
          /usr/local/lib/cups/driver /opt/homebrew/lib/cups/driver
    NO_DEFAULT_PATH)
find_program(ULTRACANVAS_GUTENPRINT_FILTER_EXE
    NAMES rastertogutenprint.5.3 rastertogutenprint.5.2
    PATHS /usr/lib/cups/filter /usr/libexec/cups/filter /usr/lib64/cups/filter
          /usr/local/lib/cups/filter /opt/homebrew/lib/cups/filter
    NO_DEFAULT_PATH)

if(ULTRACANVAS_GUTENPRINT_DRIVER_EXE AND ULTRACANVAS_GUTENPRINT_FILTER_EXE)
    message(STATUS "  GutenPrint: ${ULTRACANVAS_GUTENPRINT_FILTER_EXE} - renderer will be offered")
else()
    message(STATUS "  [-] GutenPrint - tools not installed here (the renderer is "
                   "still built; it looks again at run time)")
endif()

# ===== IODEVICEMANAGER: SANE SCANNER BACKEND (optional, Linux) =====
# Without SANE the module still builds and simply registers no scanner
# backend. The backend file is guarded on both the platform and this flag, so
# it is an empty translation unit when either is absent.
if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
    pkg_check_modules(ULTRACANVAS_SANE QUIET sane-backends)
    if(NOT ULTRACANVAS_SANE_FOUND)
        # sane-backends ships no .pc file on some distributions; fall back to
        # looking for the header and library directly.
        find_path(SANE_INCLUDE_DIR sane/sane.h)
        find_library(SANE_LIBRARY NAMES sane)
        if(SANE_INCLUDE_DIR AND SANE_LIBRARY)
            set(ULTRACANVAS_SANE_FOUND TRUE)
            set(ULTRACANVAS_SANE_VERSION "found directly")
            set(ULTRACANVAS_SANE_INCLUDE_DIRS ${SANE_INCLUDE_DIR})
            set(ULTRACANVAS_SANE_LIBRARIES ${SANE_LIBRARY})
        endif()
    endif()
endif()

if(ULTRACANVAS_SANE_FOUND)
    message(STATUS "  SANE: ${ULTRACANVAS_SANE_VERSION} - scanner backend ENABLED")
    set(ULTRACANVAS_HAS_SANE TRUE)
else()
    message(STATUS "  [-] SANE - not found (no scanner backend on this build)")
    set(ULTRACANVAS_HAS_SANE FALSE)
endif()

# ===== IODEVICEMANAGER: UDEV HOT-PLUG WATCHER (optional, Linux) =====
# Without udev the module still builds; StartMonitoring() then reports
# BackendUnavailable and a caller rescans on its own schedule. The watcher
# file and the fallback that returns null are guarded on the inverse of each
# other, so exactly one definition of CreateDeviceWatcher() exists in any
# build.
if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
    pkg_check_modules(ULTRACANVAS_UDEV QUIET libudev)
endif()

if(ULTRACANVAS_UDEV_FOUND)
    message(STATUS "  udev: ${ULTRACANVAS_UDEV_VERSION} - hot-plug watching ENABLED")
    set(ULTRACANVAS_HAS_UDEV TRUE)
else()
    message(STATUS "  [-] udev - not found (no hot-plug watching on this build)")
    set(ULTRACANVAS_HAS_UDEV FALSE)
endif()

# ===== SPELL CHECKING (all dependencies optional) =====
# With none of these present the module still compiles and simply reports zero
# dictionaries, so a missing optional dependency never breaks the build.
pkg_check_modules(HUNSPELL QUIET hunspell)
if(HUNSPELL_FOUND)
    message(STATUS "  Hunspell: ${HUNSPELL_VERSION} (portable spell backend)")
else()
    message(STATUS "  Hunspell: NOT FOUND (portable spell backend reports no dictionaries)")
endif()

if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
    # enchant-2 is the broker GTK, LibreOffice and Firefox use, so it sees the
    # dictionaries the user already has installed.
    pkg_check_modules(ENCHANT QUIET enchant-2)
    if(ENCHANT_FOUND)
        message(STATUS "  enchant-2: ${ENCHANT_VERSION} (native Linux spell backend)")
    else()
        message(STATUS "  enchant-2: NOT FOUND (falling back to the Hunspell backend)")
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
    # spellcheck.h is Windows 8+. Its mere presence proves nothing: the header
    # ships on older toolchains too but gates every interface behind
    # NTDDI_VERSION >= NTDDI_WIN8, leaving forward declarations that fail to
    # compile on first use. So probe by compiling the constructs the backend
    # actually needs - a header-existence check let exactly that reach CI.
    include(CheckCXXSourceCompiles)
    set(CMAKE_REQUIRED_DEFINITIONS -D_WIN32_WINNT=0x0602 -DNTDDI_VERSION=0x06020000)
    check_cxx_source_compiles("
        #include <windows.h>
        #include <spellcheck.h>
        int main() {
            ISpellCheckerFactory* factory = nullptr;
            if (FAILED(CoCreateInstance(__uuidof(SpellCheckerFactory), nullptr,
                                        CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) return 1;
            ISpellChecker* checker = nullptr;
            factory->CreateSpellChecker(L\"en-US\", &checker);
            if (checker) checker->Release();
            factory->Release();
            return 0;
        }
    " ULTRACANVAS_HAVE_SPELLCHECK_API)
    unset(CMAKE_REQUIRED_DEFINITIONS)

    if(ULTRACANVAS_HAVE_SPELLCHECK_API)
        message(STATUS "  ISpellChecker: available (native Windows spell backend)")
    else()
        message(STATUS "  ISpellChecker: NOT USABLE (falling back to the Hunspell backend)")
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
    # NSSpellChecker ships with every macOS and needs no feature flag.
    message(STATUS "  NSSpellChecker: available (native macOS spell backend)")
endif()

# A missing Hunspell is only a STATUS line while a native backend covers for
# it. With no backend at all the library still builds, but every spell-check
# feature is silently off - the service reports zero dictionaries, the
# runtime names its backend "Hunspell (not compiled in)", and
# TextAreaSpellCheckTest skips - which has cost a reader a detour before.
# That deserves a WARNING naming the package to install.
set(_uc_spell_backend_available ${HUNSPELL_FOUND})
if(ULTRACANVAS_PLATFORM STREQUAL "Linux" AND ENCHANT_FOUND)
    set(_uc_spell_backend_available TRUE)
elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows" AND ULTRACANVAS_HAVE_SPELLCHECK_API)
    set(_uc_spell_backend_available TRUE)
elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS" OR ULTRACANVAS_PLATFORM STREQUAL "iOS")
    # NSSpellChecker on macOS, UITextChecker on iOS (OS/<Platform>/UltraCanvasSpellCheckSupport.mm).
    set(_uc_spell_backend_available TRUE)
endif()
if(NOT _uc_spell_backend_available)
    message(WARNING
        "No spell-check backend: Hunspell was not found and this platform has no "
        "native backend to fall back on. The library builds, but spell checking "
        "is off (zero dictionaries, backend \"Hunspell (not compiled in)\") and "
        "TextAreaSpellCheckTest skips. Install Hunspell and a dictionary - "
        "Debian/Ubuntu: libhunspell-dev hunspell-en-us; Fedora: hunspell-devel "
        "hunspell-en; macOS: brew install hunspell; Windows: vcpkg install hunspell "
        "- or on Linux enchant-2 (libenchant-2-dev), then re-run cmake. "
        "See Docs/Dependencies.md.")
endif()
unset(_uc_spell_backend_available)

# Include headers (for IDE support)
file(GLOB ULTRACANVAS_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/include/*.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/**/*.h
)

# Platform-specific sources
file(GLOB ULTRACANVAS_PLATFORM_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/*.cpp
)

# macOS and iOS need Objective-C++ files
if(ULTRACANVAS_PLATFORM STREQUAL "MacOS" OR ULTRACANVAS_PLATFORM STREQUAL "iOS")
    file(GLOB ULTRACANVAS_OBJCPP_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/*.mm
    )
    # The CGL context manager is added conditionally by the OpenGL section below
    # (guarded by ULTRACANVAS_HAS_CGL); remove it here to avoid a duplicate source.
    list(REMOVE_ITEM ULTRACANVAS_OBJCPP_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/GLContextManagerCGL_MacOS.mm
    )
    list(APPEND ULTRACANVAS_PLATFORM_SOURCES ${ULTRACANVAS_OBJCPP_SOURCES})
    # The iOS backend is written for ARC (strong properties, __weak, blocks
    # holding Objective-C objects). The glob-pattern property below names no
    # real file, so it sets nothing: ARC goes on the files themselves.
    if(ULTRACANVAS_PLATFORM STREQUAL "iOS")
        set_source_files_properties(${ULTRACANVAS_OBJCPP_SOURCES}
                PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    endif()

    set_source_files_properties(
            ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/*.mm
            PROPERTIES
            LANGUAGE OBJCXX
            COMPILE_FLAGS "-x objective-c++ -fobjc-arc"
    )
endif()

# Android compiles the NDK's android_native_app_glue (C source) into the
# platform sources: UltraCanvasAndroidMain.cpp provides android_main() on top
# of it, and the application/window classes consume its android_app state.
if(ULTRACANVAS_PLATFORM STREQUAL "Android")
    if(NOT CMAKE_ANDROID_NDK AND ANDROID_NDK)
        set(CMAKE_ANDROID_NDK ${ANDROID_NDK})
    endif()
    set(_uc_ndk_glue_dir "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue")
    if(NOT EXISTS "${_uc_ndk_glue_dir}/android_native_app_glue.c")
        message(FATAL_ERROR "android_native_app_glue not found under "
                            "'${_uc_ndk_glue_dir}' - is CMAKE_ANDROID_NDK set?")
    endif()
    list(APPEND ULTRACANVAS_PLATFORM_SOURCES
        ${_uc_ndk_glue_dir}/android_native_app_glue.c)
endif()

# The OS-level UltraNet back-ends (UltraNetSupport / UltraNetTlsImpl /
# UltraNetDnsImpl) live under the platform dir but belong to the UltraNet static
# library (they are listed explicitly in ULTRANET_SOURCES). The platform glob
# above also matches them, which compiled them into BOTH libultracanvas and
# libultranet. That was silently tolerated only because a plain link never
# extracted the archive's copies; once UltraNet is absorbed whole-archive into a
# shared libultracanvas the two copies collide ("multiple definition of
# ultranet_tls_platform::...", "UltraNet_DetectSystemProxy", ...). Drop them from
# the core sources so they are compiled exactly once — into libultranet — which
# the core then links.
file(GLOB _ultracanvas_ultranet_platform_srcs
    ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/UltraNet*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/UltraNet*.mm
)
if(_ultracanvas_ultranet_platform_srcs)
    list(REMOVE_ITEM ULTRACANVAS_PLATFORM_SOURCES ${_ultracanvas_ultranet_platform_srcs})
endif()

# Same for the NetworkMonitor backends (UltraCanvas<Platform>NetworkMonitor):
# they belong to the NetworkMonitor static library below and reference its
# core (NetworkMonitorAddress, NetworkMonitorProcfs). Left in the platform
# glob they were compiled into the core too, which a static libultracanvas
# tolerated and a shared one on Linux deferred to load time - and a Windows
# DLL refused outright: "undefined symbol:
# UltraCanvas::NetworkMonitorAddress::FormatIPv4". Compile them exactly once,
# into NetworkMonitor, which the applications link.
file(GLOB _ultracanvas_networkmonitor_platform_srcs
    ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/*NetworkMonitor*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/*NetworkMonitor*.mm
)
if(_ultracanvas_networkmonitor_platform_srcs)
    list(REMOVE_ITEM ULTRACANVAS_PLATFORM_SOURCES ${_ultracanvas_networkmonitor_platform_srcs})
endif()

# And the browser's WebAssembly engine (OS/WASM/UltraCanvasWASMWasmHost.cpp):
# it is the WasmHost library's engine under Emscripten, compiled into that
# library below, not into the core.
file(GLOB _ultracanvas_wasmhost_platform_srcs
    ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/*WasmHost*.cpp
)
if(_ultracanvas_wasmhost_platform_srcs)
    list(REMOVE_ITEM ULTRACANVAS_PLATFORM_SOURCES ${_ultracanvas_wasmhost_platform_srcs})
endif()

# The platform-dir glob above also matches the GL context managers
# (GLContextManager{EGL,GLX,WGL,CGL}_*). Those are compiled ONLY when
# ULTRACANVAS_ENABLE_GL is on (they are re-added explicitly, guarded, in the GL
# section below), and their headers #error out unless ULTRACANVAS_ENABLE_GL is
# defined. When GL is off the glob still pulled them in, breaking the build — so
# drop them here, mirroring the UltraNet removal above.
if(NOT ULTRACANVAS_ENABLE_GL)
    file(GLOB _ultracanvas_gl_platform_srcs
        ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/GLContextManager*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}/GLContextManager*.mm
    )
    if(_ultracanvas_gl_platform_srcs)
        list(REMOVE_ITEM ULTRACANVAS_PLATFORM_SOURCES ${_ultracanvas_gl_platform_srcs})
    endif()
endif()

# The Wayland backend takes the place of the X11 one: the X11-coupled files
# leave the platform list, OS/Linux/Wayland and the generated protocol code
# join it. Everything else under OS/Linux (fonts, keys, device probes, the
# session, the sound server, the tray host, GTK dialogs, D-Bus) is shared.
if(ULTRACANVAS_PLATFORM STREQUAL "Linux" AND ULTRACANVAS_WAYLAND)
    set(_ultracanvas_x11_only_srcs
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxApplication.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxWindow.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxClipboard.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxCursor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxDragDrop.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxDesktopShell.cpp
    )
    list(REMOVE_ITEM ULTRACANVAS_PLATFORM_SOURCES ${_ultracanvas_x11_only_srcs})
    file(GLOB _ultracanvas_wayland_srcs ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/*.cpp)
    list(APPEND ULTRACANVAS_PLATFORM_SOURCES ${_ultracanvas_wayland_srcs})

    set(ULTRACANVAS_WAYLAND_PROTOCOL_DIR ${CMAKE_CURRENT_BINARY_DIR}/wayland-protocols)
    file(MAKE_DIRECTORY ${ULTRACANVAS_WAYLAND_PROTOCOL_DIR})
    # wayland-protocols' own, by their path under its share directory
    # (xdg-activation is in it from 1.21 and ext-session-lock from 1.25,
    # so the 22.04 runners' 1.25 has both), and the ones that travel with
    # the backend under
    # OS/Linux/Wayland/protocols/: the wlroots layer shell (the desktop and
    # its bars) and foreign toplevels (the window list), which
    # wayland-protocols does not carry, and ext-workspace (the virtual
    # desktops), which it carries only from 1.39, and the window capture
    # (ext-foreign-toplevel-list, ext-image-capture-source,
    # ext-image-copy-capture: a taskbar's window pictures), from 1.37, and
    # ext-idle-notify (UltraCanvasSystemPower's idle time), from 1.27, and
    # wlr-screencopy (the screen's picture with the mouse pointer, for a
    # recording), which it does not carry. xdg-output says where a monitor
    # lies, which wlroots leaves out of wl_output.
    set(_ultracanvas_wayland_protocols
        ${ULTRACANVAS_WAYLAND_PROTOCOLS_DIR}/stable/xdg-shell/xdg-shell.xml
        ${ULTRACANVAS_WAYLAND_PROTOCOLS_DIR}/unstable/xdg-decoration/xdg-decoration-unstable-v1.xml
        ${ULTRACANVAS_WAYLAND_PROTOCOLS_DIR}/unstable/xdg-output/xdg-output-unstable-v1.xml
        ${ULTRACANVAS_WAYLAND_PROTOCOLS_DIR}/staging/xdg-activation/xdg-activation-v1.xml
        ${ULTRACANVAS_WAYLAND_PROTOCOLS_DIR}/staging/ext-session-lock/ext-session-lock-v1.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/protocols/wlr-layer-shell-unstable-v1.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/protocols/wlr-foreign-toplevel-management-unstable-v1.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/protocols/wlr-screencopy-unstable-v1.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/protocols/ext-workspace-v1.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/protocols/ext-foreign-toplevel-list-v1.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/protocols/ext-image-capture-source-v1.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/protocols/ext-image-copy-capture-v1.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/Wayland/protocols/ext-idle-notify-v1.xml
    )
    foreach(_xml IN LISTS _ultracanvas_wayland_protocols)
        get_filename_component(_name ${_xml} NAME_WE)
        set(_header ${ULTRACANVAS_WAYLAND_PROTOCOL_DIR}/${_name}-client-protocol.h)
        set(_code ${ULTRACANVAS_WAYLAND_PROTOCOL_DIR}/${_name}-protocol.c)
        add_custom_command(OUTPUT ${_header}
            COMMAND ${ULTRACANVAS_WAYLAND_SCANNER} client-header ${_xml} ${_header}
            DEPENDS ${_xml} COMMENT "wayland-scanner: ${_name} header" VERBATIM)
        add_custom_command(OUTPUT ${_code}
            COMMAND ${ULTRACANVAS_WAYLAND_SCANNER} private-code ${_xml} ${_code}
            DEPENDS ${_xml} COMMENT "wayland-scanner: ${_name} code" VERBATIM)
        list(APPEND ULTRACANVAS_PLATFORM_SOURCES ${_header} ${_code})
    endforeach()
endif()

set(ULTRACANVAS_LIBSPECIFIC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/ImageCairo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/StbRasterDecode.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/RenderContextCairo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/UCTextLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/TextEngineLock.cpp
        # UltraCanvasPdfSurface: PDF output through the render context.
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/UltraCanvasPdfSurfaceCairo.cpp
        # Standalone QOI codec — dependency free, always compiled so qoi_encode/
        # qoi_decode/qoi_read/qoi_write are available without libvips.
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/qoi.cpp
        # QOI-style compression applied natively to Cairo ARGB32 pixmaps
        # (in-memory thumbnail caches); separate from the file-format codec.
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/QoiPixmapCodec.cpp
)
if(ULTRACANVAS_HAS_VIPS)
    # vips foreign loader and saver for QOI — consumes the codec symbols
    # above — the framework's own Windows icon (.ico) loader and saver, and
    # its GIF saver for a libvips without one, and its BMP loader (stb_image;
    # libvips has none, and ImageMagick's start-up made the first BMP slow).
    list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/VipsQOILoader.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/VipsIcoPlugin.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/VipsBmpPlugin.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/VipsGifPlugin.cpp
    )
    if(ULTRACANVAS_HAS_LIBJXL)
        list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/VipsJxlPlugin.cpp
        )
    endif()
endif()
if(LIBRSVG_FOUND)
    # Parse-once SVG document cache (retained RsvgHandle).
    list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/SvgDocumentCairo.cpp
    )
endif()

# Audio sources (always-compiled API surface; backend is a stub unless
# ULTRACANVAS_ENABLE_AUDIO is ON, in which case the miniaudio backend replaces
# the null one).
list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/AudioBackendNull.cpp
)
if(ULTRACANVAS_ENABLE_AUDIO)
    # Fetch miniaudio (single-header, MIT-0 / public-domain, cross-platform).
    # Pinned to a release tag for reproducibility.
#    FetchContent_Declare(
#        miniaudio
#        GIT_REPOSITORY https://github.com/mackron/miniaudio
#        GIT_TAG        0.11.21
#        GIT_SHALLOW    TRUE
#    )
#    FetchContent_MakeAvailable(miniaudio)

    list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/AudioBackendMiniaudio.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/AudioCodecsExtra.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/AudioCodecsAAC.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/Mp4AudioDemux.cpp
    )
    # The system's own decoder, for AAC (.m4a, .aac) and whatever else no
    # library here reads: Media Foundation on Windows, AudioToolbox on macOS and
    # iOS, MediaCodec on Android. Part of the system, so nothing is added to a
    # package. Linux has GStreamer for it, further down, once the video section
    # has found it.
    if(ULTRACANVAS_PLATFORM STREQUAL "Windows")
        list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/AudioDecoderWindows.cpp)
    elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS" OR ULTRACANVAS_PLATFORM STREQUAL "iOS")
        list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/AudioDecoderApple.cpp)
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
        list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/AudioDecoderAndroid.cpp)
    endif()
    # On iOS miniaudio's Core Audio backend talks to AVAudioSession, so the
    # file that holds its implementation is Objective-C++ there (miniaudio.h,
    # "macOS and iOS"); ARC, as the rest of the iOS backend.
    if(ULTRACANVAS_PLATFORM STREQUAL "iOS")
        set_source_files_properties(
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Audio/AudioBackendMiniaudio.cpp
            PROPERTIES LANGUAGE OBJCXX COMPILE_OPTIONS "-xobjective-c++;-fobjc-arc")
    endif()
    message(STATUS "Audio backend: miniaudio (${miniaudio_SOURCE_DIR})")

    # Optional codec libraries (system packages, detected via pkg-config /
    # find_library). Each one found unlocks the matching format in
    # UCAudio::SaveToFile / LoadFromFile and in the supported-format inventory:
    #   libFLAC              -> FLAC encode  (decode already via miniaudio/dr_flac)
    #   libvorbis(enc/file)  -> Ogg Vorbis encode + decode
    #   libopusenc / opusfile-> Opus encode + decode
    #   LAME (mp3lame)       -> MP3 encode   (decode already via miniaudio/dr_mp3)
    #   FAAD2 / fdk-aac      -> AAC decode   (M4A and raw .aac; the MP4 sample
    #                           table is read by the in-tree Mp4AudioDemux, so
    #                           only the raw AAC decoder comes from outside)
    # All are optional: missing ones simply leave their formats save- (or
    # load-) disabled, exactly as reported by UltraCanvasSupportedFormats.
    #
    # NOTE on AAC licensing: FAAD2 is GPL-2.0 and fdk-aac ships under the
    # Fraunhofer FDK AAC license - neither is bundled here, and neither is
    # required. Linking one in imposes that library's terms on the resulting
    # binary, which is why this is opt-out-by-default: the libraries are used
    # only when the build host already has them. A build with neither still
    # plays M4A through the system's decoder (Windows, macOS, iOS), and on
    # Linux wherever GStreamer's AAC plugin is installed.
    find_package(PkgConfig)
    if(PkgConfig_FOUND)
        pkg_check_modules(UC_FLAC flac)
        pkg_check_modules(UC_VORBIS vorbisenc vorbisfile vorbis ogg)
        pkg_check_modules(UC_OPUSENC libopusenc)
        pkg_check_modules(UC_OPUSFILE opusfile)
        pkg_check_modules(UC_FDKAAC fdk-aac)
    endif()
    # vcpkg's libopusenc (the macOS packages) comes without a pkg-config file:
    # the library was built and bundled for nothing, and the Mac apps could not
    # save Opus. Look for the files then.
    if(NOT UC_OPUSENC_FOUND)
        find_library(UC_OPUSENC_LIBRARY opusenc)
        find_library(UC_OPUS_LIBRARY opus)
        find_path(UC_OPUSENC_INCLUDE_DIR opusenc.h PATH_SUFFIXES opus)
        if(UC_OPUSENC_LIBRARY AND UC_OPUS_LIBRARY AND UC_OPUSENC_INCLUDE_DIR)
            get_filename_component(UC_OPUSENC_LIBRARY_DIRS "${UC_OPUSENC_LIBRARY}" DIRECTORY)
            set(UC_OPUSENC_INCLUDE_DIRS "${UC_OPUSENC_INCLUDE_DIR}")
            set(UC_OPUSENC_LIBRARIES opusenc opus)
            set(UC_OPUSENC_FOUND TRUE)
        endif()
    endif()
    find_library(UC_MP3LAME_LIBRARY mp3lame)
    find_path(UC_MP3LAME_INCLUDE_DIR lame/lame.h)
    # FAAD2 ships no pkg-config file on most distributions.
    find_library(UC_FAAD_LIBRARY faad)
    find_path(UC_FAAD_INCLUDE_DIR neaacdec.h)
endif()

# Video sources (always-compiled API surface; backend is a stub unless
# ULTRACANVAS_ENABLE_VIDEO is ON and a platform media framework is found, in
# which case the platform-native backend replaces the null one).
#   Linux  : GStreamer (which dispatches to V4L2 / VA-API under the hood)
#   macOS  : AVFoundation
#   Windows: Media Foundation
#   Android: the NDK's MediaCodec / MediaExtractor / MediaMuxer, Camera2 and
#            AAudio - all in the NDK sysroot, so nothing to cross-compile
list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/VideoBackendNull.cpp
    # Always compiled: an application may register a video codec of its own on
    # a build that has no platform backend at all.
    ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/VideoCodecPlugin.cpp
)
set(ULTRACANVAS_VIDEO_BACKEND_FOUND OFF)
if(ULTRACANVAS_ENABLE_VIDEO)
    message(STATUS "Video enabled in ${ULTRACANVAS_PLATFORM}")
    if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
        find_package(PkgConfig)
        if(PkgConfig_FOUND)
            pkg_check_modules(GSTREAMER
                gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0 gstreamer-pbutils-1.0)
        endif()
        if(GSTREAMER_FOUND)
            list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/VideoBackendGStreamer.cpp
                ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/GStreamerStart.cpp
                ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/GStreamerPackages.cpp
            )
            set(ULTRACANVAS_VIDEO_BACKEND_FOUND ON)
            message(STATUS "Video backend: GStreamer (${GSTREAMER_VERSION})")
        else()
            message(STATUS "Video backend: null (GStreamer dev packages not found; "
                           "install gstreamer-1.0 + app/video/pbutils plugins for playback & capture)")
        endif()
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
        list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/VideoBackendMediaFoundation.cpp
        )
        set(ULTRACANVAS_VIDEO_BACKEND_FOUND ON)
        message(STATUS "Video backend: Media Foundation")
    elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS" OR ULTRACANVAS_PLATFORM STREQUAL "iOS")
        # The same file on iOS: every class it uses is in the iOS SDK.
        list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/VideoBackendAVFoundation.mm
        )
        set_source_files_properties(
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/VideoBackendAVFoundation.mm
            PROPERTIES COMPILE_FLAGS "-fobjc-arc")
        set(ULTRACANVAS_VIDEO_BACKEND_FOUND ON)
        message(STATUS "Video backend: AVFoundation")
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
        list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/VideoBackendAndroid.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Video/VideoBackendAndroidCapture.cpp
        )
        set(ULTRACANVAS_VIDEO_BACKEND_FOUND ON)
        message(STATUS "Video backend: Android NDK media (MediaCodec + Camera2 + AAudio)")
    endif()
endif()

# OpenGL surface sources
if(ULTRACANVAS_ENABLE_GL)
    list(APPEND ULTRACANVAS_CORE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasGLSurface.cpp
    )
    list(APPEND ULTRACANVAS_LIBSPECIFIC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/GL/GLContextManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/GL/GLFramebuffer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/GL/ICompositeStrategy.cpp
    )

    # Platform-specific GL context managers
    if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
        if(ULTRACANVAS_HAS_EGL)
            list(APPEND ULTRACANVAS_PLATFORM_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/GLContextManagerEGL_Linux.cpp
            )
        endif()
        if(ULTRACANVAS_HAS_GLX)
            list(APPEND ULTRACANVAS_PLATFORM_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/GLContextManagerGLX_Linux.cpp
            )
        endif()
    elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
        if(ULTRACANVAS_HAS_CGL)
            list(APPEND ULTRACANVAS_PLATFORM_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/GLContextManagerCGL_MacOS.mm
            )
        endif()
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
        if(ULTRACANVAS_HAS_WGL)
            list(APPEND ULTRACANVAS_PLATFORM_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/GLContextManagerWGL_MSWindows.cpp
            )
        endif()
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Android" OR ULTRACANVAS_PLATFORM STREQUAL "iOS")
        # iOS builds Android's: it is plain EGL + GLES 3, which ANGLE gives.
        if(ULTRACANVAS_HAS_EGL)
            list(APPEND ULTRACANVAS_PLATFORM_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/Android/GLContextManagerEGL_Android.cpp
            )
        endif()
    endif()
endif()

# VirtualFS bridge (only when the sibling VirtualFS module is part of the build)
if(TARGET VirtualFS)
    list(APPEND ULTRACANVAS_CORE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasVirtualFSBridge.cpp
    )
endif()

# Combine all core sources
set(ULTRACANVAS_ALL_SOURCES
    ${ULTRACANVAS_CORE_SOURCES}
    ${ULTRACANVAS_PLATFORM_SOURCES}
    ${ULTRACANVAS_LIBSPECIFIC_SOURCES}
        libspecific/Audio/miniaudio.h
        include/UltraCanvasNativeHandle.h
)

# Vendored yyjson as its own small archive so the core library
# (UltraCanvasJSON) and UltraWin (QMP client) share ONE compiled copy —
# compiling yyjson.c into both would turn the whole-archive UltraWin link
# into duplicate-definition errors in shared builds.
add_library(uc-yyjson STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/yyjson/yyjson.c)
set_target_properties(uc-yyjson PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(uc-yyjson PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/third_party/yyjson>)

# ===== BUILD CORE LIBRARY =====
# glibc declares the 64-bit file calls miniz prefers (fopen64, ftello64,
# stat64 ...) only under _LARGEFILE64_SOURCE. Without it miniz takes its
# generic stdio branch and says so with a #pragma message in every Linux
# build. The definition is set on the file here (and where VirtualFS and the
# tests compile it), never in the vendored source.
#
# Android's bionic has the same calls (from API 24; this project targets 26)
# but never defines __USE_LARGEFILE64, the macro miniz picks that branch by,
# whatever is asked of it - _LARGEFILE64_SOURCE does nothing there. So it is
# named directly. The 64-bit calls are right on every ABI, the 32-bit ones
# included, where the generic branch's off_t would stop at 2 GB.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz/miniz.c
                 APPEND PROPERTY COMPILE_DEFINITIONS _LARGEFILE64_SOURCE)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Android")
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz/miniz.c
                 APPEND PROPERTY COMPILE_DEFINITIONS __USE_LARGEFILE64)
endif()

# VirtualFS compiles the same vendored miniz.c (its ZIP delete fast path) that
# the spreadsheet, ZIP package and git code here use. A shared core absorbs
# the VirtualFS archive whole ("MODULE HOMES" below), so that copy is the
# DSO's, and compiling the file here as well would be a "multiple definition"
# of every mz_* symbol - so it is left out, and the core's callers bind to
# VirtualFS's copy. VirtualFS says whether it carries one (VIRTUALFS_HAS_MINIZ
# in its interface). A static core keeps its own: there the linker takes the
# first archive member that defines each symbol and extracts no second one.
if(ULTRACANVAS_BUILD_SHARED AND TARGET VirtualFS)
    get_target_property(_uc_vfs_defs VirtualFS INTERFACE_COMPILE_DEFINITIONS)
    if(_uc_vfs_defs AND "VIRTUALFS_HAS_MINIZ" IN_LIST _uc_vfs_defs)
        list(REMOVE_ITEM ULTRACANVAS_ALL_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz/miniz.c)
        message(STATUS "miniz: compiled once, in VirtualFS (absorbed into the shared core)")
    endif()
    unset(_uc_vfs_defs)
endif()
if(ULTRACANVAS_BUILD_SHARED)
    add_library(${ULTRACANVAS_LIB_NAME} SHARED ${ULTRACANVAS_ALL_SOURCES})
else()
    add_library(${ULTRACANVAS_LIB_NAME} STATIC ${ULTRACANVAS_ALL_SOURCES})
endif()
# ===== FRAMEWORK HEADERS ID =====
# Which framework headers this build is: a hash of every header under
# include/, libspecific/ and OS/, as the DLL build id hashes a module's
# (cmake/UltraCanvasLibraryBuildId.cmake). An element plug-in derives its
# classes from UltraCanvasUIElement and the host calls into them - every
# virtual function's place and every member's offset are fixed by these
# headers, and they have no ABI version a person bumps. So a plug-in carries
# the id of the headers it was compiled against (ULTRACANVAS_DEFINE_ELEMENT_PLUGIN
# exports it) and the loader refuses one whose id is not this build's
# (UltraCanvasElementPlugins.cpp). Generated into generated/include, which
# the library's interface carries and the install puts beside the headers.
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/UltraCanvasLibraryBuildId.cmake")
ultracanvas_hash_headers(_uc_headers_hash "${CMAKE_CURRENT_SOURCE_DIR}" include libspecific OS)
string(SUBSTRING "${_uc_headers_hash}" 0 16 _uc_headers_id)
set(ULTRACANVAS_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/include"
    CACHE INTERNAL "UltraCanvasFrameworkHeadersId.h and the other generated public headers")
set(_uc_headers_id_header "${ULTRACANVAS_GENERATED_INCLUDE_DIR}/UltraCanvasFrameworkHeadersId.h")
file(WRITE "${_uc_headers_id_header}.tmp"
     "// Written by UltraCanvas/CMakeLists.txt when CMake configures: a hash of every\n"
     "// framework header (include/, libspecific/, OS/). See UltraCanvasElementPlugins.h.\n"
     "#pragma once\n"
     "#define ULTRACANVAS_FRAMEWORK_HEADERS_ID \"${_uc_headers_id}\"\n")
# Rewritten only when the id changes, so only its few includers recompile then.
configure_file("${_uc_headers_id_header}.tmp" "${_uc_headers_id_header}" COPYONLY)
message(STATUS "  Framework headers id: ${_uc_headers_id}")

# Shared build: the engine's objects are pulled into the DSO (PRIVATE);
# static build: consumers must link the archive themselves (PUBLIC), after
# both libultracanvas and UltraWin on the line so single-pass linkers
# resolve their yyjson references forward.
if(ULTRACANVAS_BUILD_SHARED)
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE uc-yyjson)
else()
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC uc-yyjson)
endif()

# ===== MODULE HOMES =====
# The UI-free modules (UltraNet, UltraWin, UltraCrypt, UltraVault, AudioFX,
# NetworkMonitor, UltraDatabase, UltraMessage, and VirtualFS from its own
# directory) are each built as a static archive, and where that archive's
# code ends up depends on the core:
#
#   * SHARED core: the archive is pulled into libUltraCanvas WHOLE - every
#     object, not just the ones the core's own code references - and kept
#     PRIVATE, so the DSO exports the complete module API and nothing else
#     links the archive. One copy of the module's code and global state per
#     process, shared between every running application.
#   * STATIC core: the archive is linked PUBLIC, so each consumer links it.
#
# Consumers never see the difference: the module's public name (UltraCrypt,
# UltraDatabase, ...) is an INTERFACE target that resolves to the shared core
# or to the archive, carries the module's headers and feature switches either
# way, and is what applications, tests and the installed CMake package link.
# The archive itself is uc-<module>, and only this file and the other
# archives name it. A module archive must link other modules by THEIR archive
# names (uc-vault, not UltraVault): the interface name links the shared core,
# and an archive the core absorbs cannot depend on the core.
#
# Before this, an application that linked UltraDatabase or UltraVault next to
# the shared core (UltraMail, UltraSocial, UltraFIBU, ...) got the archive on
# its link line ahead of libUltraCanvas, so the linker took the module's
# objects from the archive while the core carried its own - two registries,
# two connection tables, and on Windows "multiple definition" errors.
#
# _ultracanvas_module_home(<name> <archive>) declares the home as each archive
# is defined; _ultracanvas_absorb_modules(<archive>...) does the absorbing in
# ONE call after the last module, because the order matters: CMake places a
# static archive's dependencies after it on the link line and repeats an
# archive that was already placed earlier, and a repeated archive under
# --whole-archive is a "multiple definition" error. Listed dependents first
# (uc-message before uc-database before uc-vault before uc-crypt), nothing is
# repeated.
function(_ultracanvas_module_home name archive)
    add_library(${name} INTERFACE)
    if(ULTRACANVAS_BUILD_SHARED)
        target_link_libraries(${name} INTERFACE ${ULTRACANVAS_LIB_NAME})
    else()
        target_link_libraries(${name} INTERFACE ${archive})
    endif()
    # The module's headers and its feature switches (ULTRACRYPT_HAVE_SODIUM,
    # ULTRAMESSAGE_HAVE_GIO, ...) travel with the public name in the build
    # tree. The installed package carries the headers through its INCLUDES
    # DESTINATION; a switch an installed consumer must see is set PUBLIC on the
    # core as well, next to the module.
    target_include_directories(${name} INTERFACE
        "$<BUILD_INTERFACE:$<TARGET_PROPERTY:${archive},INTERFACE_INCLUDE_DIRECTORIES>>")
    target_compile_definitions(${name} INTERFACE
        "$<BUILD_INTERFACE:$<TARGET_PROPERTY:${archive},INTERFACE_COMPILE_DEFINITIONS>>")
endfunction()

function(_ultracanvas_absorb_modules)
    if(NOT ULTRACANVAS_BUILD_SHARED)
        return()
    endif()
    foreach(archive IN LISTS ARGN)
        if(NOT TARGET ${archive})
            continue()
        endif()
        if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.24)
            target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE
                "$<LINK_LIBRARY:WHOLE_ARCHIVE,${archive}>")
            # An archive's own dependency on another archive (uc-vault ->
            # uc-crypt, uc-message -> uc-database) names that archive on the
            # core's link line a second time, without the feature, and CMake
            # refuses the mismatch unless told which one wins. Whole, always.
            set_property(TARGET ${ULTRACANVAS_LIB_NAME} PROPERTY
                "LINK_LIBRARY_OVERRIDE_${archive}" WHOLE_ARCHIVE)
        else()
            # Fallback for CMake < 3.24 (no $<LINK_LIBRARY:WHOLE_ARCHIVE>): force
            # the archive in by file, plus the target for its usage requirements.
            target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE
                -Wl,--whole-archive $<TARGET_FILE:${archive}> -Wl,--no-whole-archive
                ${archive})
        endif()
    endforeach()
endfunction()

# ===== SPELL CHECK BACKENDS =====
# Every branch is optional; the service falls back to the next backend at
# runtime and finally to a no-op that reports zero dictionaries.
find_package(Threads REQUIRED)
target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE Threads::Threads)

if(ULTRACANVAS_HAS_UDEV)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_UDEV)
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_UDEV_INCLUDE_DIRS})
    target_link_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_UDEV_LIBRARY_DIRS})
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_UDEV_LIBRARIES})
endif()

if(ULTRACANVAS_HAS_SANE)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_SANE)
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_SANE_INCLUDE_DIRS})
    target_link_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_SANE_LIBRARY_DIRS})
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_SANE_LIBRARIES})
endif()

if(ULTRACANVAS_HAS_CUPS)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_CUPS)
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_CUPS_INCLUDE_DIRS})
    target_link_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_CUPS_LIBRARY_DIRS})
    if(ULTRACANVAS_CUPS_LIBRARIES)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_CUPS_LIBRARIES})
    else()
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_CUPS_LDFLAGS})
    endif()
endif()

if(HUNSPELL_FOUND)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_HUNSPELL)
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${HUNSPELL_INCLUDE_DIRS})
    target_link_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${HUNSPELL_LIBRARY_DIRS})
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE ${HUNSPELL_LIBRARIES})
endif()

if(ULTRACANVAS_PLATFORM STREQUAL "Linux" AND ENCHANT_FOUND)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_ENCHANT)
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ENCHANT_INCLUDE_DIRS})
    target_link_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ENCHANT_LIBRARY_DIRS})
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE ${ENCHANT_LIBRARIES})
elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows" AND ULTRACANVAS_HAVE_SPELLCHECK_API)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_WINSPELLCHECK)
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE Ole32)
elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE
        "-framework AppKit"
        "-framework Foundation"
    )
endif()

# ===== CHART RUNTIME MODULES =====
# One MODULE DSO per unselected selectable chart, following the LaTeX plugin
# pattern: on Unix the module's undefined core symbols resolve from the host
# executable at dlopen() time (ENABLE_EXPORTS + RTLD_GLOBAL); on Windows the
# module links the shared core DLL (a static core there leaves no chart out:
# the selection stops the configure first).
if(ULTRACANVAS_ENABLE_CHARTS AND ULTRACANVAS_CHART_RUNTIME_MODULES)
    foreach(key IN LISTS UC_CHART_MODULE_KEYS)
        set(uc_chart_target "ultracanvas-chart-${UC_CHART_${key}_KEBAB}")
        # Every module here can be built: the selection above stops the
        # configure for a chart whose module this build cannot have.
        add_library(${uc_chart_target} MODULE
            ${UC_CHART_${key}_SOURCES}
            ${UC_CHART_${key}_PLUGIN})
        # Same include set the LaTeX MODULE uses - target-scoped, so modules
        # must name the platform dirs themselves.
        # generated/include holds UltraCanvasFrameworkHeadersId.h: without it
        # the module reports its framework headers as "unknown" and the
        # loader refuses it (UltraCanvasElementPlugins.h).
        target_include_directories(${uc_chart_target} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_BINARY_DIR}/generated/include
            ${CAIRO_INCLUDE_DIRS} ${PANGO_INCLUDE_DIRS} ${GLIB_INCLUDE_DIRS}
            ${HARFBUZZ_INCLUDE_DIRS} ${FREETYPE_INCLUDE_DIRS})
        target_compile_features(${uc_chart_target} PRIVATE cxx_std_20)
        set_target_properties(${uc_chart_target} PROPERTIES
            PREFIX ""
            POSITION_INDEPENDENT_CODE ON
            LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/Elements)
        # A shared core is linked, as the LaTeX module does: the module then
        # records where its core symbols come from instead of relying on the
        # host executable exporting them (which Windows PE cannot do at all).
        if(WIN32 OR ULTRACANVAS_BUILD_SHARED)
            target_link_libraries(${uc_chart_target} PRIVATE ${ULTRACANVAS_LIB_NAME})
        endif()
        message(STATUS "  [✓] chart module ${uc_chart_target}")
    endforeach()
endif()

# ===== WIDGET RUNTIME MODULES =====
# One MODULE DSO per unselected selectable widget, the same way as the chart
# modules above (ENABLE_EXPORTS + RTLD_GLOBAL on Unix, the shared core DLL on
# Windows).
if(ULTRACANVAS_WIDGET_RUNTIME_MODULES)
    foreach(key IN LISTS UC_WIDGET_MODULE_KEYS)
        # Every module here can be built: the selection above stops the
        # configure for a widget whose module this build cannot have.
        set(uc_widget_target "ultracanvas-widget-${UC_WIDGET_${key}_KEBAB}")
        add_library(${uc_widget_target} MODULE
            ${UC_WIDGET_${key}_SOURCES}
            ${UC_WIDGET_${key}_PLUGIN})
        # Compiled as the core's own sources are: its include paths and its
        # compile definitions (ULTRACANVAS_PLUGIN_PDF, the feature switches), so
        # a header whose classes change with a switch means the same thing on
        # both sides of the module boundary. generated/include carries
        # UltraCanvasFrameworkHeadersId.h, without which the loader refuses it.
        target_include_directories(${uc_widget_target} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_BINARY_DIR}/generated/include
            $<TARGET_PROPERTY:${ULTRACANVAS_LIB_NAME},INCLUDE_DIRECTORIES>)
        target_compile_definitions(${uc_widget_target} PRIVATE
            $<TARGET_PROPERTY:${ULTRACANVAS_LIB_NAME},COMPILE_DEFINITIONS>)
        target_compile_features(${uc_widget_target} PRIVATE cxx_std_20)
        set_target_properties(${uc_widget_target} PROPERTIES
            PREFIX ""
            POSITION_INDEPENDENT_CODE ON
            LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/Elements)
        if(WIN32 OR ULTRACANVAS_BUILD_SHARED)
            target_link_libraries(${uc_widget_target} PRIVATE ${ULTRACANVAS_LIB_NAME})
        elseif(APPLE)
            set_target_properties(${uc_widget_target} PROPERTIES LINK_FLAGS "-undefined dynamic_lookup")
        endif()
        message(STATUS "  [✓] widget module ${uc_widget_target}")
    endforeach()
endif()

# Set library properties
set_target_properties(${ULTRACANVAS_LIB_NAME} PROPERTIES
    VERSION ${ULTRACANVAS_VERSION}
    SOVERSION 1
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "UltraCanvas"
)

if(WIN32)
    # No __declspec(dllexport) in the sources: export everything (functions AND
    # data, incl. vtables/typeinfo the LaTeX plugin needs) and emit an import lib.
    set_target_properties(${ULTRACANVAS_LIB_NAME} PROPERTIES
        WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

# When built SHARED on Linux, libUltraCanvas.so carries an intentional set of
# undefined symbols that resolve at load time from its DT_NEEDED libs — notably
# the vendored libcurl's versioned WebSocket symbols (curl_ws_*@CURL_OPENSSL_4),
# which the system libcurl on an executable's link line does NOT provide.
# VendoredCurl.cmake sets --allow-shlib-undefined so ld trusts those, but a
# STATIC core propagates that flag to executables while a SHARED core boundary
# does not. Re-export it here so every consumer of the shared core inherits it.
if(ULTRACANVAS_BUILD_SHARED AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(${ULTRACANVAS_LIB_NAME} INTERFACE
        "-Wl,--allow-shlib-undefined")
endif()

# ===== INCLUDE DIRECTORIES =====
target_include_directories(${ULTRACANVAS_LIB_NAME}
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Plugins>
        # vendored header-only libs (<nlohmann/json.hpp> for Documents / JMAP)
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/third_party>
        $<INSTALL_INTERFACE:include/ultracanvas/include>
        $<INSTALL_INTERFACE:include/ultracanvas/Plugins>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/core
        ${CMAKE_CURRENT_SOURCE_DIR}/${ULTRACANVAS_PLATFORM_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/yyjson
        ${FREETYPE_INCLUDE_DIRS}
        ${HARFBUZZ_INCLUDE_DIRS}
)
# Public headers reference cairo, glib, tinyxml2 — consumers need these include paths.
# Wrap in BUILD_INTERFACE to avoid CMake errors when paths are inside the source tree (vcpkg on CI).
# The generated public headers (UltraCanvasFrameworkHeadersId.h), installed
# into the same include directory as the rest.
target_include_directories(${ULTRACANVAS_LIB_NAME} PUBLIC $<BUILD_INTERFACE:${ULTRACANVAS_GENERATED_INCLUDE_DIR}>)
foreach(_inc_dir ${CAIRO_INCLUDE_DIRS} ${PANGO_INCLUDE_DIRS} ${GLIB_INCLUDE_DIRS} ${TINYXML2_INCLUDE_DIRS})
    target_include_directories(${ULTRACANVAS_LIB_NAME} PUBLIC $<BUILD_INTERFACE:${_inc_dir}>)
endforeach()
if((NOT APPLE OR IOS) AND FONTCONFIG_FOUND)
    foreach(_inc_dir ${FONTCONFIG_INCLUDE_DIRS})
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${_inc_dir})
    endforeach()
endif()
if((NOT APPLE OR IOS) AND PANGOFT2_FOUND)
    foreach(_inc_dir ${PANGOFT2_INCLUDE_DIRS})
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${_inc_dir})
    endforeach()
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE ${PANGOFT2_LIBRARIES})
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_PANGOFT2=1)
endif()
if(ULTRACANVAS_HAS_VIPS)
    foreach(_inc_dir ${LIBVIPS_INCLUDE_DIRS})
        target_include_directories(${ULTRACANVAS_LIB_NAME} PUBLIC $<BUILD_INTERFACE:${_inc_dir}>)
    endforeach()
endif()
if(LIBRSVG_FOUND)
    # Only libspecific/Cairo internals include librsvg headers.
    foreach(_inc_dir ${LIBRSVG_INCLUDE_DIRS})
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${_inc_dir})
    endforeach()
endif()
if(ULTRACANVAS_HAS_LIBJXL)
    # The plug-in and ImageCairo.cpp (which registers it) see libjxl; the
    # define stays off the target for the same reason as libheif's below.
    set(_uc_jxl_includes ${LIBJXL_INCLUDE_DIRS})
    if(_uc_jxl_includes AND CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES)
        list(REMOVE_ITEM _uc_jxl_includes ${CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES})
    endif()
    foreach(_uc_jxl_src
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/ImageCairo.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/VipsJxlPlugin.cpp)
        set_property(SOURCE ${_uc_jxl_src} APPEND PROPERTY COMPILE_DEFINITIONS HAS_LIBJXL=1)
        if(_uc_jxl_includes)
            set_property(SOURCE ${_uc_jxl_src} APPEND PROPERTY INCLUDE_DIRECTORIES ${_uc_jxl_includes})
        endif()
    endforeach()
    # The library by its full path (no link directory: one under the
    # checkout, as a staged install's .pc would give, is refused by CMake in
    # a link interface).
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${LIBJXL_LINK_LIBRARIES})
endif()
if(ULTRACANVAS_HAS_LIBHEIF)
    # Only libspecific/Cairo/ImageCairo.cpp includes libheif's header, so the
    # define and the include path go on that one source: on the whole library
    # they would recompile every object of it whenever libheif comes or goes.
    # The compiler's own directories are left out, as CMake does for a
    # target's: Debian's libheif names /usr/include/x86_64-linux-gnu, and as
    # an -I ahead of the system paths it breaks <cstdlib>'s #include_next.
    set(_uc_heif_includes ${LIBHEIF_INCLUDE_DIRS})
    if(_uc_heif_includes AND CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES)
        list(REMOVE_ITEM _uc_heif_includes ${CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES})
    endif()
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/ImageCairo.cpp
                 APPEND PROPERTY COMPILE_DEFINITIONS HAS_LIBHEIF=1)
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/Cairo/ImageCairo.cpp
                 APPEND PROPERTY INCLUDE_DIRECTORIES ${_uc_heif_includes})
    # PUBLIC, and its -L with it, as the vips libraries below: a static core
    # never links them itself, the application does.
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${LIBHEIF_LIBRARIES})
    target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${LIBHEIF_LIBRARY_DIRS})
endif()
if(ULTRACANVAS_PDF_PASSWORD_POPPLER)
    # Only PixelFX.cpp includes poppler's header (see the poppler-glib block
    # above); the define and include path go on that one source, as libheif's.
    set(_uc_poppler_includes ${POPPLER_GLIB_INCLUDE_DIRS})
    if(_uc_poppler_includes AND CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES)
        list(REMOVE_ITEM _uc_poppler_includes ${CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES})
    endif()
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/PixelFX/PixelFX.cpp
                 APPEND PROPERTY COMPILE_DEFINITIONS ULTRACANVAS_PDF_PASSWORD_POPPLER=1)
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/PixelFX/PixelFX.cpp
                 APPEND PROPERTY INCLUDE_DIRECTORIES ${_uc_poppler_includes})
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${POPPLER_GLIB_LIBRARIES})
    target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${POPPLER_GLIB_LIBRARY_DIRS})
endif()

if(ZBAR_FOUND)
    foreach(_inc_dir ${ZBAR_INCLUDE_DIRS})
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${_inc_dir})
    endforeach()
endif()

# Platform-specific includes
if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE
        ${X11_INCLUDE_DIRS}
        ${OPENGL_INCLUDE_DIRS}
        ${GTK3_INCLUDE_DIRS}
    )
    if(ULTRACANVAS_WAYLAND)
        # PUBLIC: the window and application headers include
        # <wayland-client.h> and <xkbcommon/xkbcommon.h>; the generated
        # protocol headers are the backend's own.
        target_include_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${WAYLAND_INCLUDE_DIRS})
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ULTRACANVAS_WAYLAND_PROTOCOL_DIR})
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_DISPLAY_WAYLAND=1)
    endif()
    if(ULTRACANVAS_ENABLE_GL AND EGL_FOUND)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE
            ${EGL_INCLUDE_DIRS}
        )
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
    if(ULTRACANVAS_ENABLE_GL AND GLEW_FOUND)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE
            ${GLEW_INCLUDE_DIRS}
        )
        target_link_directories(${ULTRACANVAS_LIB_NAME} PRIVATE
            ${GLEW_LIBRARY_DIRS}
        )
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
    # <android_native_app_glue.h> for the platform sources.
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE
        ${_uc_ndk_glue_dir}
    )
endif()

# ===== LINK LIBRARIES =====
target_link_libraries(${ULTRACANVAS_LIB_NAME}
    PUBLIC
        ${CAIRO_LIBRARIES}
        ${PANGO_LIBRARIES}
        ${FREETYPE_LIBRARIES}
        ${LIBVIPS_LIBRARIES}
        ${GLIB_LIBRARIES}
        ${TINYXML2_LIBRARIES}
)

# The vips libraries above are added as bare names (-lvips-cpp -lvips), so the
# linker must know where to find them. A source-built libvips lives under
# /usr/local/lib/<triple>: GNU ld searches that via its built-in SEARCH_DIR, but
# LLD does not, so without this every app that links the core (which re-exports
# the vips libs PUBLIC) fails with "unable to find library -lvips". PUBLIC so the
# -L rides along with the libraries, matching what the Vectorizer/OCR plugins do.
# target_link_directories(<target> PUBLIC <dirs>...), build-interface only
# under Emscripten. There the directories are the wasm sysroot's lib/, which
# on CI sits inside the checkout (wasm-build.yml keeps it in the workspace),
# and CMake refuses to generate an exported target whose
# INTERFACE_LINK_DIRECTORIES holds a path under the source directory
# ("which is prefixed in the source directory"; run 14 of wasm-build.yml, the
# first to configure the repository root and so the first with the checkout
# as the source directory). The installed package has no use for a build
# machine's sysroot, so the install interface goes without them.
function(_uc_public_link_directories target)
    foreach(_uc_dir IN LISTS ARGN)
        if(EMSCRIPTEN)
            target_link_directories(${target} PUBLIC $<BUILD_INTERFACE:${_uc_dir}>)
        else()
            target_link_directories(${target} PUBLIC ${_uc_dir})
        endif()
    endforeach()
endfunction()

if(ULTRACANVAS_HAS_VIPS)
    _uc_public_link_directories(${ULTRACANVAS_LIB_NAME} ${LIBVIPS_LIBRARY_DIRS})
endif()

# Native folder watching: the define tells the core watcher that this platform
# ships a backend under OS/<Platform>/, so it must not compile its own
# null-returning fallback. PUBLIC so an app can ask whether watching is native.
if(ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH)
endif()
# File-lock probing: the same arrangement for UltraCanvasFileLock. PUBLIC so an
# app can leave the "in use" display out entirely where nothing can answer.
# Portable devices (phones, cameras over MTP / PTP): the same arrangement.
# PUBLIC so an app can leave its device rows out where nothing can list them.
if(ULTRACANVAS_HAS_PORTABLE_DEVICES)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_PORTABLE_DEVICES)
endif()
# Network places (the network's computers and shares, WSL): the same. Nothing
# to link - the Windows backend loads mpr.dll and netapi32.dll from System32 when
# first asked, never importing MPR.dll (UltraCanvasCoderModuleRepair.h says why).
if(ULTRACANVAS_HAS_NETWORK_PLACES)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_NETWORK_PLACES)
endif()
if(ULTRACANVAS_HAS_NATIVE_FILE_LOCK)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_NATIVE_FILE_LOCK)
endif()
# The single-instance lock: the same arrangement for UltraCanvasInstanceLock.
if(ULTRACANVAS_HAS_NATIVE_INSTANCE_LOCK)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_NATIVE_INSTANCE_LOCK)
endif()
# The trash: the same arrangement for UltraCanvasTrash. PUBLIC so an app can
# leave "Move to Trash" out where there is none.
if(ULTRACANVAS_HAS_NATIVE_TRASH)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_NATIVE_TRASH)
endif()
# Starting at sign-in: the same arrangement for UltraCanvasLaunchAtLogin.
# Only its core file reads the define (LaunchAtLoginAvailable() answers the
# rest), so it stays PRIVATE.
if(ULTRACANVAS_HAS_NATIVE_LAUNCH_AT_LOGIN)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_NATIVE_LAUNCH_AT_LOGIN)
endif()
# Installing fonts for the user: the same arrangement for
# UltraCanvasUserFonts. Only its core file reads the define
# (UserFontInstallAvailable() answers the rest), so it stays PRIVATE.
if(ULTRACANVAS_HAS_NATIVE_USER_FONTS)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_NATIVE_USER_FONTS)
endif()
# Copied dates: the same arrangement for UltraCanvasFileTimes. Only its core
# file reads the define, so it stays PRIVATE.
if(ULTRACANVAS_HAS_NATIVE_FILE_TIMES)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_NATIVE_FILE_TIMES)
endif()
# Native volume monitoring: the same arrangement for UltraCanvasVolumeMonitor.
# PUBLIC so an app can tell a device notification from the polling fallback.
if(ULTRACANVAS_HAS_NATIVE_VOLUME_MONITOR)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_NATIVE_VOLUME_MONITOR)
endif()
# The session lock: the same arrangement for UltraCanvasSessionLock. PUBLIC so
# an app can tell whether a lock will ever be reported.
if(ULTRACANVAS_HAS_NATIVE_SESSION_LOCK)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_NATIVE_SESSION_LOCK)
endif()
# VirtualFS module (brings VIRTUALFS_HAS_* defines and headers for the bridge;
# ULTRACANVAS_HAS_VIRTUALFS gates FileLoader's transparent decompression)
if(TARGET VirtualFS)
    if(ULTRACANVAS_BUILD_SHARED)
        # Absorbed whole, like the other modules ("MODULE HOMES" below), so
        # the DSO exports the complete VirtualFS API and no application links
        # the archive. Its headers and VIRTUALFS_HAS_* switches still reach
        # consumers: UltraCanvasVirtualFSBridge.h includes them. An installed
        # consumer gets them from the VirtualFS package the config re-finds.
        # (The absorbing itself is the _ultracanvas_absorb_modules call below.)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PUBLIC
            "$<BUILD_INTERFACE:$<TARGET_PROPERTY:VirtualFS,INTERFACE_INCLUDE_DIRECTORIES>>")
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC
            "$<BUILD_INTERFACE:$<TARGET_PROPERTY:VirtualFS,INTERFACE_COMPILE_DEFINITIONS>>")
        target_link_libraries(${ULTRACANVAS_LIB_NAME} INTERFACE
            "$<INSTALL_INTERFACE:VirtualFS::VirtualFS>")
    else()
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC VirtualFS::VirtualFS)
    endif()
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_VIRTUALFS)
    # The bridge calls zlib directly, so it needs the headers/library itself
    # (VirtualFS's find results are scoped to its own directory)
    find_package(ZLIB QUIET)
    if(ZLIB_FOUND)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${ZLIB_INCLUDE_DIRS})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PRIVATE ${ZLIB_LIBRARIES})
    endif()
endif()

# Platform-specific libraries
if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
    if(XFIXES_FOUND)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${XFIXES_INCLUDE_DIRS})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${XFIXES_LIBRARIES})
        set_property(SOURCE
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxClipboard.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxDesktopShell.cpp
            APPEND PROPERTY COMPILE_DEFINITIONS ULTRACANVAS_HAS_XFIXES=1)
        message(STATUS "  XFixes: ${XFIXES_VERSION} (clipboard change notification, the pointer in a recording)")
    else()
        message(STATUS "  XFixes: not found - clipboard changes are noticed by comparing the text, a recording has no mouse pointer on X11")
    endif()
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${X11_LIBRARIES}
            ${GTK3_LIBRARIES}
            ${FONTCONFIG_LIBRARIES}
            #        ${OPENGL_LIBRARIES}
            pthread
            dl
    )
    if(ULTRACANVAS_WAYLAND)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${WAYLAND_LINK_LIBRARIES})
    endif()
    # Link OpenGL/EGL for GL surfaces
    if(ULTRACANVAS_ENABLE_GL)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${OPENGL_LIBRARIES}
        )
        if(EGL_FOUND)
            target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
                ${EGL_LIBRARIES}
            )
        endif()
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "WASM")
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${FONTCONFIG_LIBRARIES}
    )
    # Core widgets (Album, Filer) spawn std::thread and libvips runs thread
    # pools, so the whole program is built with -pthread unless
    # ULTRACANVAS_WASM_THREADS is OFF (then against a sysroot built the same
    # way); exception handling must use the wasm EH instructions the sysroot
    # libraries were compiled with (-fwasm-exceptions), not Emscripten's
    # default abort-on-throw. PUBLIC so app executables inherit both.
    if(ULTRACANVAS_WASM_THREADS)
        set(_uc_wasm_thread_compile -pthread)
        # Growth with threads otherwise costs every JS-side heap access a
        # check that the buffer was not replaced (Emscripten warns "-pthread
        # + ALLOW_MEMORY_GROWTH may run non-wasm code slowly"). 1 uses the
        # browser's growable SharedArrayBuffer where it exists (Chromium,
        # Safari; Firefox from 154) and keeps the checked path elsewhere; 2
        # would require it. Threaded builds only: Emscripten copies through
        # a temporary buffer before handing shared memory to a Web API, but
        # hands a single-threaded program's heap over directly, and with
        # this option that heap is a resizable ArrayBuffer, which
        # crypto.getRandomValues refuses ("must not be resizable") the
        # first time anything asks for random bytes.
        set(_uc_wasm_thread_link -pthread -sPTHREAD_POOL_SIZE=8 -sGROWABLE_ARRAYBUFFERS=1)
    else()
        set(_uc_wasm_thread_compile)
        set(_uc_wasm_thread_link)
        message(STATUS "WebAssembly: single-threaded build (ULTRACANVAS_WASM_THREADS=OFF)")
    endif()
    target_compile_options(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${_uc_wasm_thread_compile}
            -fwasm-exceptions
    )
    # PUBLIC so app executables linked against the static core inherit the
    # Emscripten runtime settings the backend depends on.
    target_link_options(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${_uc_wasm_thread_link}
            -fwasm-exceptions
            -sALLOW_MEMORY_GROWTH=1
            -sSTACK_SIZE=5MB
            -sNO_EXIT_RUNTIME=1
            # The backend's EM_ASM bridges (clipboard, dialogs, downloads,
            # UltraCanvasWASMSupport) call these from JavaScript. Emscripten
            # only emits runtime helpers something references, and EM_ASM
            # bodies are not scanned for references, so name them explicitly.
            # EXPORTED_FUNCTIONS replaces the default list, hence _main.
            -sEXPORTED_FUNCTIONS=_main,_malloc,_free
            -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8,stringToNewUTF8,lengthBytesUTF8,HEAPU8,FS
    )
elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            gdi32
            user32
            ole32
            oleaut32
            uuid
            shell32
            shlwapi        # AssocQueryStringW (OS/MSWindows file associations)
            advapi32       # RegGetValueW (GetCloudStorageFolders: Google Drive mount)
            comdlg32
            comctl32
            imm32
            dwmapi
            ws2_32  # Winsock select() for host fd-watches (e.g. Ladybird IPC sockets)
            winspool  # Print spooler (OS/MSWindows/UltraCanvasWindowsIODevicePrinter.cpp):
                      # EnumPrintersW, StartDocPrinterW/WritePrinter for RAW jobs,
                      # DeviceCapabilitiesW, EnumJobsW.
            # Hardware probe (OS/MSWindows/UltraCanvasWindowsHardwareInfo.cpp):
            # network adapters, Wi-Fi association, USB enumeration and the
            # Bluetooth radios. powrprof is loaded at run time instead, so the
            # processor-clock query costs no link dependency.
            iphlpapi
            wlanapi
            setupapi
            # CM_Request_Device_Eject, CM_Locate_DevNode (the removable
            # drives' "Safely remove", OS/MSWindows/UltraCanvasWindowsRemovableDrives.cpp)
            cfgmgr32
            bthprops
            ${FONTCONFIG_LIBRARIES}
    )
    if(ULTRACANVAS_ENABLE_GL)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${GLEW_LIBRARIES}
            opengl32
        )
    endif()
elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
    # libandroid: ALooper/ANativeWindow/AConfiguration; liblog: __android_log_*.
    # Bionic bundles pthread; the NDK ships no separate libpthread to link.
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            android
            log
            dl
            ${FONTCONFIG_LIBRARIES}
    )
    if(ULTRACANVAS_HAS_EGL)
        # From the NDK sysroot; GLESv3's lib also exports the ES2 entry points.
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC EGL GLESv3)
    endif()
    # An app is a shared library that links this static core, and a static
    # archive gives the link only the objects something already references.
    # Nothing in the app references the entry points that are called from
    # outside it: ANativeActivity_onCreate (NativeActivity looks it up by name
    # and it starts android_main) and the Java_* functions UltraCanvasActivity's
    # native methods resolve to. UltraCanvasAndroidTextInput.cpp holds nothing
    # else, so without these every keystroke from the IME would throw
    # UnsatisfiedLinkError. -u makes the linker take each one, and the app
    # library exports them. The names are read from the sources here, so a new
    # native method needs nothing added.
    set(_uc_android_entry_points ANativeActivity_onCreate)
    file(GLOB _uc_android_jni_srcs ${CMAKE_CURRENT_SOURCE_DIR}/OS/Android/*.cpp)
    foreach(_uc_src IN LISTS _uc_android_jni_srcs)
        file(STRINGS "${_uc_src}" _uc_jni_lines REGEX "Java_org_ultraos_[A-Za-z0-9_]+\\(")
        foreach(_uc_line IN LISTS _uc_jni_lines)
            string(REGEX MATCH "Java_org_ultraos_[A-Za-z0-9_]+" _uc_sym "${_uc_line}")
            list(APPEND _uc_android_entry_points ${_uc_sym})
        endforeach()
    endforeach()
    list(REMOVE_DUPLICATES _uc_android_entry_points)
    foreach(_uc_sym IN LISTS _uc_android_entry_points)
        target_link_options(${ULTRACANVAS_LIB_NAME} INTERFACE "LINKER:-u,${_uc_sym}")
    endforeach()
    list(LENGTH _uc_android_entry_points _uc_count)
    message(STATUS "  Android entry points forced into the app library: ${_uc_count}")
    unset(_uc_android_entry_points)
    unset(_uc_android_jni_srcs)
    unset(_uc_jni_lines)
    unset(_uc_line)
    unset(_uc_src)
    unset(_uc_sym)
    unset(_uc_count)
elseif(ULTRACANVAS_PLATFORM STREQUAL "iOS")
    # What a source tests where __APPLE__ alone would mean macOS (fontconfig
    # instead of CoreText, no AppKit, no `open`): PUBLIC, so an application's
    # sources see it too.
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_IOS=1)
    # UIKit for the backend (OS/iOS), QuartzCore for the layer the window
    # presents into, CoreGraphics for the image it presents, Foundation and
    # CoreFoundation for the run loop, AVFoundation for the audio session
    # (OS/iOS/UltraCanvasiOSAudioSession.mm, built whether audio is or not). fontconfig is not an Apple library on
    # iOS: it comes from the sysroot (scripts/ios-bootstrap-sysroot.sh).
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            "-framework UIKit"
            "-framework Foundation"
            "-framework CoreFoundation"
            "-framework CoreGraphics"
            "-framework QuartzCore"
            "-framework CoreText"
            "-framework Security"
            "-framework UniformTypeIdentifiers"
            "-framework PhotosUI"
            "-framework AVFoundation"
            ${FONTCONFIG_LIBRARIES}
    )
    # GL surfaces: ANGLE's EGL and OpenGL ES (static; their targets bring
    # Metal, IOSurface and the rest with them).
    if(ULTRACANVAS_HAS_EGL)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
                unofficial::angle::libEGL unofficial::angle::libGLESv2)
    endif()
    # The sysroot's libraries are static archives named by pkg-config as bare
    # -l names (configure with -DPKG_CONFIG_ARGN=--static for the full list),
    # so their directories travel with the core to the application's link.
    _uc_public_link_directories(${ULTRACANVAS_LIB_NAME}
            ${CAIRO_LIBRARY_DIRS} ${PANGO_LIBRARY_DIRS} ${FREETYPE_LIBRARY_DIRS}
            ${HARFBUZZ_LIBRARY_DIRS} ${GLIB_LIBRARY_DIRS} ${TINYXML2_LIBRARY_DIRS}
            ${FONTCONFIG_LIBRARY_DIRS} ${LIBRSVG_LIBRARY_DIRS})
    # main() is the framework's (OS/iOS/UltraCanvasiOSMain.mm), in this static
    # archive: the application defines ultracanvas_app_main() instead. -u
    # makes the linker take main's object from the archive whatever the
    # order on the link line.
    target_link_options(${ULTRACANVAS_LIB_NAME} INTERFACE "LINKER:-u,_main")
elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${COCOA_FRAMEWORK}
            ${QUARTZ_FRAMEWORK}
            ${CORETEXT_FRAMEWORK}
            ${IOKIT_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK}
            ${CORESERVICES_FRAMEWORK}
            ${IMAGECAPTURECORE_FRAMEWORK}
            #        ${OPENGL_FRAMEWORK}
    )
    if(UNIFORMTYPEIDENTIFIERS_FRAMEWORK)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
                ${UNIFORMTYPEIDENTIFIERS_FRAMEWORK})
    endif()
    foreach(_uc_wireless_fw COREWLAN_FRAMEWORK IOBLUETOOTH_FRAMEWORK CORELOCATION_FRAMEWORK DISKARBITRATION_FRAMEWORK
                            SCREENCAPTUREKIT_FRAMEWORK COREMEDIA_FRAMEWORK COREVIDEO_FRAMEWORK
                            SERVICEMANAGEMENT_FRAMEWORK)
        if(${_uc_wireless_fw})
            target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${${_uc_wireless_fw}})
        endif()
    endforeach()
    if(ULTRACANVAS_ENABLE_GL)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${OPENGL_FRAMEWORK}
        )
    endif()
    # Homebrew installs each formula under a keg-specific prefix
    # (/opt/homebrew/opt/<pkg>/lib) that is NOT on the default Mach-O linker
    # search path. libultracanvas re-exports cairo/pango/vips/rsvg/zbar/... as
    # PUBLIC link deps, so every consumer inherits the -l<name> flags. As a
    # STATIC archive the core never links these itself — only the final
    # executable does — so the -L search dirs must reach those executables too.
    # The root CMakeLists' link_directories() is directory-scoped and runs after
    # add_subdirectory(Apps/...), so apps like UltraMail never saw it (linker:
    # "library 'cairo' not found"). Attach the dirs to the TARGET (PUBLIC) so
    # they propagate through usage requirements exactly like the -l flags do.
    set(_uc_hb_prefix "${ULTRACANVAS_MACOS_DEPS_PREFIX}")
    ultracanvas_macos_dep_prefix(vips _uc_vips_prefix)
    target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${CAIRO_LIBRARY_DIRS}
            ${PANGO_LIBRARY_DIRS}
            ${FREETYPE_LIBRARY_DIRS}
            ${HARFBUZZ_LIBRARY_DIRS}
            ${GLIB_LIBRARY_DIRS}
            ${TINYXML2_LIBRARY_DIRS}
            ${LIBVIPS_LIBRARY_DIRS}
            ${LIBRSVG_LIBRARY_DIRS}
            ${ZBAR_LIBRARY_DIRS}
            ${_uc_hb_prefix}/lib
            ${_uc_vips_prefix}/lib
    )
endif()

# ===== THE SHELL GUARD (Windows) =====
# UltraCanvasShellGuard.exe: what an account's sign-in starts when an
# UltraCanvas desktop runs instead of Explorer (UltraCanvasDesktopShell,
# DesktopReplacement::Instead). It starts the desktop, restarts it after a
# crash and brings Explorer back when the desktop cannot run, so it must
# start when the desktop's own DLLs cannot: it links nothing of the
# framework and takes its C++ runtime in statically, leaving only Windows'
# own DLLs. Built beside the applications (the build root), where
# ReplaceSystemDesktop looks for it and package-win.sh picks it up.
# Where this device is, on Windows (OS/MSWindows/UltraCanvasWindowsGeolocation.cpp):
# Windows.Devices.Geolocation through C++/WinRT, where its projection header
# is there (the MSYS2 cppwinrt package, the Windows SDK); without it
# UltraCanvasGeolocation says the system cannot tell where it is.
if(ULTRACANVAS_PLATFORM STREQUAL "Windows")
    include(CheckIncludeFileCXX)
    set(_uc_geo_saved_flags "${CMAKE_REQUIRED_FLAGS}")
    if(MSVC)
        set(CMAKE_REQUIRED_FLAGS "/std:c++20 /EHsc")
    else()
        set(CMAKE_REQUIRED_FLAGS "-std=c++20")
    endif()
    check_include_file_cxx("winrt/Windows.Devices.Geolocation.h" ULTRACANVAS_HAVE_WINRT_GEOLOCATION)
    set(CMAKE_REQUIRED_FLAGS "${_uc_geo_saved_flags}")
    if(ULTRACANVAS_HAVE_WINRT_GEOLOCATION)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAVE_WINRT_GEOLOCATION=1)
        if(MSVC)
            target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC windowsapp)
        else()
            # C++/WinRT under GCC/Clang: activation and strings in
            # runtimeobject, COM in ole32, BSTRs in oleaut32
            target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC runtimeobject ole32 oleaut32)
        endif()
        message(STATUS "  Geolocation: Windows.Devices.Geolocation (C++/WinRT)")
    else()
        message(STATUS "  Geolocation: none (no C++/WinRT projection headers)")
    endif()
    unset(_uc_geo_saved_flags)
endif()

if(ULTRACANVAS_PLATFORM STREQUAL "Windows")
    add_executable(UltraCanvasShellGuard WIN32
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/ShellGuard/UltraCanvasShellGuard.cpp)
    # Header-only helpers alone (UltraCanvasDataFolder.h, UltraCanvasPathUtf8.h).
    target_include_directories(UltraCanvasShellGuard PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(UltraCanvasShellGuard PRIVATE cxx_std_20)
    target_compile_definitions(UltraCanvasShellGuard PRIVATE UNICODE _UNICODE)
    target_link_libraries(UltraCanvasShellGuard PRIVATE shell32 ole32 uuid advapi32 user32)
    if(MINGW)
        target_link_options(UltraCanvasShellGuard PRIVATE -static)
    elseif(MSVC)
        set_property(TARGET UltraCanvasShellGuard PROPERTY
                     MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

# Same problem on Windows: vcpkg installs its import libraries under
# vcpkg_installed/<triplet>/lib, which is not a default linker search directory. The pkg-config
# dependencies (cairo/pango/glib/fontconfig/harfbuzz/freetype/tinyxml2/vips) are re-exported as
# bare -l<name> usage requirements, so the -L dirs must propagate (PUBLIC) to every consumer (the
# final .exe) exactly like on macOS above — otherwise lld-link reports "could not open 'cairo.lib'".
# And under Emscripten: the wasm sysroot's lib/ is no default search directory of wasm-ld either.
# With libvips on, LIBVIPS_LIBRARY_DIRS (PUBLIC, above) happened to carry it for every library;
# the single-threaded WebAssembly build (no libvips) then failed to find pango, cairo, glib and the rest
# (wasm-build.yml's no-vips variant, 2026-10-13).
# (Build-interface only under Emscripten: _uc_public_link_directories above.)
if(WIN32 OR EMSCRIPTEN)
    _uc_public_link_directories(${ULTRACANVAS_LIB_NAME}
            ${CAIRO_LIBRARY_DIRS}
            ${PANGO_LIBRARY_DIRS}
            ${FONTCONFIG_LIBRARY_DIRS}
            ${PANGOFT2_LIBRARY_DIRS}
            ${FREETYPE_LIBRARY_DIRS}
            ${HARFBUZZ_LIBRARY_DIRS}
            ${GLIB_LIBRARY_DIRS}
            ${TINYXML2_LIBRARY_DIRS}
            ${LIBVIPS_LIBRARY_DIRS}
    )
endif()

# ===== LINK LIBRARIES =====
target_link_libraries(${ULTRACANVAS_LIB_NAME}
    PUBLIC
        ${CAIRO_LIBRARIES}
        ${PANGO_LIBRARIES}
        ${FREETYPE_LIBRARIES}
        ${LIBVIPS_LIBRARIES}
        ${LIBRSVG_LIBRARIES}
        ${GLIB_LIBRARIES}
        ${TINYXML2_LIBRARIES}
        ${ZBAR_LIBRARIES}
        fmt::fmt
        UltraCanvasTextUtils
    # PRIVATE
    #     grapheme
)

# ===== COMPILER SETTINGS =====
target_compile_features(${ULTRACANVAS_LIB_NAME} PUBLIC cxx_std_20)

# The only two sources that read ULTRACANVAS_VERSION. Both have a fallback for
# when it is absent (UltraCanvasUtils.cpp defines "0.0.0-dev", and
# UltraCanvasElementPlugins.cpp guards with #ifdef), so nothing else needs it.
set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasUtils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasElementPlugins.cpp
    PROPERTIES
        COMPILE_DEFINITIONS ULTRACANVAS_VERSION="${ULTRACANVAS_VERSION}"
)

# Every Windows program that links the framework checks, before main(), that
# each framework DLL it loaded is the build it was compiled for
# (OS/MSWindows/AppEntry/UltraCanvasWindowsLibraryCheck.cpp): a folder of
# programs from different packages shares one copy of each DLL, and a program
# built for another one crashed at its first call instead of saying so. The
# libraries checked are libUltraCanvas.dll, by its version, and every DLL that
# registered with ultracanvas_library_build_id (cmake/UltraCanvasLibraryBuildId.cmake:
# libVideoFX.dll, and VirtualFS when it is built as a DLL), by a build id. Their
# names and ids go into a small wrapper written here - rewritten only when one
# changes, so a changelog edit recompiles that file in each program and nothing
# else - which every executable linking the core compiles (an INTERFACE source,
# for executables only: a DLL may not show a message box from its
# initialisers). In-tree builds only; the SDK's consumers build their own way.
if(WIN32)
    set(_uc_checks "")
    if(ULTRACANVAS_BUILD_SHARED)
        list(APPEND _uc_checks
             "${CMAKE_SHARED_LIBRARY_PREFIX}UltraCanvas${CMAKE_SHARED_LIBRARY_SUFFIX}|UltraCanvas_LibraryVersion|UltraCanvas|${ULTRACANVAS_VERSION}")
    endif()
    get_property(_uc_registered GLOBAL PROPERTY ULTRACANVAS_LIBRARY_CHECKS)
    list(APPEND _uc_checks ${_uc_registered})
    if(_uc_checks)
        set(_uc_table "")
        foreach(_uc_check IN LISTS _uc_checks)
            string(REPLACE "|" ";" _uc_fields "${_uc_check}")
            list(GET _uc_fields 0 _uc_dll)
            list(GET _uc_fields 1 _uc_function)
            list(GET _uc_fields 2 _uc_name)
            list(GET _uc_fields 3 _uc_id)
            string(APPEND _uc_table
                   "    ULTRACANVAS_LIBRARY_CHECK(L\"${_uc_dll}\", \"${_uc_function}\", L\"${_uc_name}\", \"${_uc_id}\") \\\n")
        endforeach()
        set(_uc_library_check "${CMAKE_BINARY_DIR}/generated/UltraCanvasLibraryCheck.cpp")
        file(WRITE "${_uc_library_check}.tmp"
             "// Written by UltraCanvas/CMakeLists.txt; compiled into every Windows program\n"
             "// that links the framework. See UltraCanvasWindowsLibraryCheck.cpp.\n"
             "#define ULTRACANVAS_LIBRARY_CHECKS \\\n${_uc_table}\n"
             "#include \"${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/AppEntry/UltraCanvasWindowsLibraryCheck.cpp\"\n")
        configure_file("${_uc_library_check}.tmp" "${_uc_library_check}" COPYONLY)
        target_sources(${ULTRACANVAS_LIB_NAME} INTERFACE
            "$<BUILD_INTERFACE:$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:${_uc_library_check}>>")
    endif()
endif()

# ULTRACANVAS_VERSION is deliberately NOT here. It changes every time anyone
# adds a changelog entry, and as a PUBLIC definition on this library it sat on
# the compile command line of 621 of the build's 1136 objects - every source in
# the library, every app and every test that links it, FontFileTest included.
# A changelog-only pull request therefore rebuilt almost the whole tree, and two
# such pull requests invalidated each other's build caches over a file neither
# had changed any code in. Only two sources read the macro, so it is attached to
# those two below and a changelog edit now recompiles two objects.
target_compile_definitions(${ULTRACANVAS_LIB_NAME}
    PUBLIC
        ULTRACANVAS_PLATFORM_${ULTRACANVAS_PLATFORM}=1
        $<$<BOOL:${ULTRACANVAS_HAS_VIPS}>:HAS_LIBVIPS=1>
        $<$<BOOL:${LIBRSVG_FOUND}>:HAS_LIBRSVG=1>
        $<$<BOOL:${ZBAR_FOUND}>:ULTRACANVAS_QRCODE_HAS_DECODER=1>
        $<$<CXX_COMPILER_ID:MSVC>:_USE_MATH_DEFINES>
        $<$<CXX_COMPILER_ID:MSVC>:NOMINMAX>
        $<$<BOOL:${WIN32}>:WIN32_LEAN_AND_MEAN>
        $<$<BOOL:${WIN32}>:NOMINMAX>
        $<$<BOOL:${WIN32}>:UNICODE>
        $<$<BOOL:${WIN32}>:_UNICODE>
    PRIVATE
        $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
)

# GL surface compile definitions
if(ULTRACANVAS_ENABLE_GL)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_ENABLE_GL=1)
    if(ULTRACANVAS_HAS_EGL)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_EGL=1)
    endif()
    if(ULTRACANVAS_HAS_GLX)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_GLX=1)
    endif()
    if(ULTRACANVAS_HAS_CGL)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_CGL=1)
        # macOS deprecated OpenGL in 10.14; silence the per-call warnings so the
        # GL surface code (which intentionally still uses it) builds cleanly.
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE GL_SILENCE_DEPRECATION=1)
    endif()
    if(ULTRACANVAS_HAS_WGL)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_WGL=1)
    endif()
endif()

# Audio compile definitions + include path + libs
if(ULTRACANVAS_ENABLE_AUDIO)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_ENABLE_AUDIO=1)
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE
        $<BUILD_INTERFACE:${miniaudio_SOURCE_DIR}>
    )
    # miniaudio links dl + pthread on Linux, and uses AudioToolbox/CoreFoundation
    # on macOS. On Windows it's header-only and links the SDK that's already
    # pulled in via gdi32/ole32/etc.
    if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC dl pthread m)
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
        # Nothing to add for miniaudio: bionic bundles pthread and the maths
        # functions, and it reaches AAudio and OpenSL ES through dlopen rather
        # than a link line - `dl` is already on the Android platform link list
        # above. Playback needs no manifest permission; capture needs
        # RECORD_AUDIO. mediandk is the NDK's, for the system decoder; the
        # video backend links it too, but it can be off.
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC mediandk)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_ANDROID_AUDIO_DECODE=1)
        message(STATUS "Audio codec: system decoder (MediaCodec)")
    elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
        find_library(AUDIOTOOLBOX_FRAMEWORK AudioToolbox REQUIRED)
        find_library(COREAUDIO_FRAMEWORK CoreAudio REQUIRED)
        find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${AUDIOTOOLBOX_FRAMEWORK}
            ${COREAUDIO_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK}
        )
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_AUDIOTOOLBOX_DECODE=1)
        message(STATUS "Audio codec: system decoder (AudioToolbox)")
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
        # The video backend links these too, but it can be off
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC mfplat mfreadwrite mfuuid ole32)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_MF_AUDIO_DECODE=1)
        message(STATUS "Audio codec: system decoder (Media Foundation)")
    elseif(ULTRACANVAS_PLATFORM STREQUAL "iOS")
        # No run-time linking on iOS (miniaudio links Core Audio directly
        # there); AVFoundation for the audio session. Named as the iOS link
        # arm above names its frameworks.
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            "-framework AudioToolbox"
            "-framework CoreAudio"
            "-framework AVFoundation")
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_AUDIOTOOLBOX_DECODE=1)
        message(STATUS "Audio codec: system decoder (AudioToolbox)")
    endif()

    # Optional codec libraries found above. The ULTRACANVAS_HAS_* defines are
    # PRIVATE: they only gate code inside AudioCodecsExtra.cpp and the
    # supported-format inventory, never public headers.
    if(UC_FLAC_FOUND)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_LIBFLAC=1)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${UC_FLAC_INCLUDE_DIRS})
        target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_FLAC_LIBRARY_DIRS})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_FLAC_LIBRARIES})
        message(STATUS "Audio codec: FLAC encode (libFLAC ${UC_FLAC_VERSION})")
    endif()
    if(UC_VORBIS_FOUND)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_VORBIS=1)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${UC_VORBIS_INCLUDE_DIRS})
        target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_VORBIS_LIBRARY_DIRS})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_VORBIS_LIBRARIES})
        message(STATUS "Audio codec: Ogg Vorbis encode + decode (libvorbis)")
    endif()
    if(UC_OPUSENC_FOUND)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_OPUSENC=1)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${UC_OPUSENC_INCLUDE_DIRS})
        target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_OPUSENC_LIBRARY_DIRS})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_OPUSENC_LIBRARIES})
        message(STATUS "Audio codec: Opus encode (libopusenc)")
    endif()
    if(UC_OPUSFILE_FOUND)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_OPUSFILE=1)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${UC_OPUSFILE_INCLUDE_DIRS})
        target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_OPUSFILE_LIBRARY_DIRS})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_OPUSFILE_LIBRARIES})
        message(STATUS "Audio codec: Opus decode (opusfile)")
    endif()
    if(UC_MP3LAME_LIBRARY AND UC_MP3LAME_INCLUDE_DIR)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_LAME=1)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${UC_MP3LAME_INCLUDE_DIR})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_MP3LAME_LIBRARY})
        message(STATUS "Audio codec: MP3 encode (LAME ${UC_MP3LAME_LIBRARY})")
    endif()

    # AAC decode. FAAD2 first (packaged nearly everywhere on Linux); fdk-aac is
    # the alternative. Only one is compiled in - AudioCodecsAAC.cpp tries them
    # in that order, so linking both would just be dead weight.
    if(UC_FAAD_LIBRARY AND UC_FAAD_INCLUDE_DIR)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_FAAD=1)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${UC_FAAD_INCLUDE_DIR})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_FAAD_LIBRARY})
        message(STATUS "Audio codec: AAC/M4A decode (FAAD2 ${UC_FAAD_LIBRARY})")
    elseif(UC_FDKAAC_FOUND)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PRIVATE ULTRACANVAS_HAS_FDKAAC=1)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${UC_FDKAAC_INCLUDE_DIRS})
        target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_FDKAAC_LIBRARY_DIRS})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${UC_FDKAAC_LIBRARIES})
        message(STATUS "Audio codec: AAC/M4A decode (fdk-aac ${UC_FDKAAC_VERSION})")
    endif()

    # Catch-all decode through the media framework already linked for video.
    # This is what makes M4A (AAC *and* ALAC) and WMA play on a desktop that has
    # the GStreamer plugins but no AAC development library, so it is wired up
    # whether or not one of the two above was found.
    if(GSTREAMER_FOUND AND ULTRACANVAS_ENABLE_VIDEO AND ULTRACANVAS_VIDEO_BACKEND_FOUND)
        target_compile_definitions(${ULTRACANVAS_LIB_NAME}
                                   PRIVATE ULTRACANVAS_HAS_GST_AUDIO_DECODE=1)
        message(STATUS "Audio codec: system decoder (GStreamer ${GSTREAMER_VERSION})")
    elseif(NOT (UC_FAAD_LIBRARY AND UC_FAAD_INCLUDE_DIR) AND NOT UC_FDKAAC_FOUND
           AND NOT ULTRACANVAS_PLATFORM MATCHES "^(Windows|MacOS|iOS|Android)$")
        message(STATUS "Audio codec: AAC/M4A decode unavailable (install libfaad-dev, "
                       "fdk-aac, or the GStreamer plugins)")
    endif()
endif()

# Video compile definitions + include path + libs. The API surface always
# compiles; ULTRACANVAS_ENABLE_VIDEO=1 is only defined when a real platform
# backend was found, so the null backend's GetVideoBackend() is used otherwise.
if(ULTRACANVAS_ENABLE_VIDEO AND ULTRACANVAS_VIDEO_BACKEND_FOUND)
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_ENABLE_VIDEO=1)
    if(GSTREAMER_FOUND)
        target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE ${GSTREAMER_INCLUDE_DIRS})
        target_link_directories(${ULTRACANVAS_LIB_NAME} PUBLIC ${GSTREAMER_LIBRARY_DIRS})
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${GSTREAMER_LIBRARIES})
        target_compile_options(${ULTRACANVAS_LIB_NAME} PRIVATE ${GSTREAMER_CFLAGS_OTHER})
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
        # Media Foundation playback + capture + encode
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            mf mfplat mfreadwrite mfuuid ole32 shlwapi)
    elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
        find_library(AVFOUNDATION_FRAMEWORK AVFoundation REQUIRED)
        find_library(COREMEDIA_FRAMEWORK CoreMedia REQUIRED)
        find_library(COREVIDEO_FRAMEWORK CoreVideo REQUIRED)
        find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
        find_library(FOUNDATION_FRAMEWORK Foundation REQUIRED)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            ${AVFOUNDATION_FRAMEWORK} ${COREMEDIA_FRAMEWORK} ${COREVIDEO_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK} ${FOUNDATION_FRAMEWORK})
    elseif(ULTRACANVAS_PLATFORM STREQUAL "iOS")
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
            "-framework AVFoundation"
            "-framework CoreMedia"
            "-framework CoreVideo")
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
        # All from the NDK sysroot (minSdk 28 has every one of them):
        # mediandk = MediaCodec/Extractor/Muxer + AImageReader, camera2ndk =
        # Camera2, aaudio = the audio device for playback and recording.
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC mediandk camera2ndk aaudio)
    endif()
endif()

# Warning flags
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${ULTRACANVAS_LIB_NAME} PRIVATE
        -Werror=return-type
#        -Wall -Wextra -Wpedantic -Wno-unused-parameter
    )
endif()

# ===== BUILD ULTRANET LIBRARY (Stage 1: HTTP/HTTPS + URL on libcurl) =====
# ===== ULTRACRYPT =====
# Standalone text utilities (Trim/Split/ToLowerCase..., RFC 4648
# Base32/Base64), split out of UltraCanvasUtils so that headless consumers —
# UltraCrypt above all, and the Tests targets — can link one definition of each
# helper without the platform glue in UltraCanvasUtils.cpp.
#
# This library and UltraCanvasBase32 are split by LINK-TIME HOME, not by kind.
# Everything here — the string helpers and Base64 — is linked into the
# UltraCanvas library, so a SHARED core exports it; UltraNet calls Base64 and is
# absorbed into that core, so Base64 has to stay on this side. Base32's only
# consumer is UltraCrypt, which is deliberately UI-free, so it lives apart.
# While Base32 shared an object with these symbols, linking UltraCrypt dragged
# the whole object onto the line and its copies collided with the shared core's
# exports — which PE/COFF rejects ("multiple definition of UltraCanvas::Trim").
# Both halves are declared by the same header, so callers see no difference.
add_library(UltraCanvasTextUtils STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasTextUtils.cpp)
target_include_directories(UltraCanvasTextUtils PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/ultracanvas/include>)
target_compile_features(UltraCanvasTextUtils PUBLIC cxx_std_20)
set_target_properties(UltraCanvasTextUtils PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Base32: linked by UltraCrypt (and so by UltraVault and the authenticator),
# never by the UltraCanvas library. Keeping it out of the shared core's exports
# is exactly what makes the split work — see UltraCanvasBase32.cpp.
add_library(UltraCanvasBase32 STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasBase32.cpp)
target_include_directories(UltraCanvasBase32 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/ultracanvas/include>)
target_compile_features(UltraCanvasBase32 PUBLIC cxx_std_20)
set_target_properties(UltraCanvasBase32 PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Cryptographic services (Masterfile_modules.md §7). Deliberately free of any
# UI dependency so headless consumers — UltraVault, UltraDatabase, tools — can
# link it without pulling in the widget layer.
# The archive is uc-crypt; UltraCrypt is its home (see "MODULE HOMES").
add_library(uc-crypt STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraCryptCore.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraCryptAes.cpp
    # Argon2id with more than one lane (libsodium's has one): LibreOffice's
    # ODF 1.4 encryption uses four
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraCryptArgon2.cpp
    # ML-KEM-768 (FIPS 203): the vendored mlkem-native as one C file, and what
    # wraps it. ChatCube Direct's messages are sealed with it and X25519.
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraCryptMlKem.c
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraCryptKem.cpp
    # HOTP / TOTP (RFC 4226 / 6238) and the otpauth:// URI: UltraAuthenticator
    # shows the codes, ChatCube Direct checks them at sign-in.
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraOtp.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/OtpAuthUri.cpp)
set_target_properties(uc-crypt PROPERTIES OUTPUT_NAME "UltraCrypt")
target_include_directories(uc-crypt PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/ultracanvas/include>)
target_include_directories(uc-crypt PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/mlkem-native)
target_compile_features(uc-crypt PUBLIC cxx_std_20)
set_target_properties(uc-crypt PROPERTIES POSITION_INDEPENDENT_CODE ON)
# The secure Base32 decoder delegates to the shared codec in UltraCanvasBase32.
target_link_libraries(uc-crypt PUBLIC UltraCanvasBase32)
if(SODIUM_FOUND)
    target_compile_definitions(uc-crypt PUBLIC ULTRACRYPT_HAVE_SODIUM=1)
    target_include_directories(uc-crypt PRIVATE ${SODIUM_INCLUDE_DIRS})
    # The build interface only under Emscripten: the wasm sysroot's lib/ is
    # under the source directory, which an exported link directory may not
    # be (the same rule as libvips's above).
    _uc_public_link_directories(uc-crypt ${SODIUM_LIBRARY_DIRS})
    target_link_libraries(uc-crypt PUBLIC ${SODIUM_LIBRARIES})
endif()
# X.509 and CMS (include/UltraCrypt/UltraCryptX509.h: certificates, S/MIME's
# signed and enveloped data, PKCS #12) on OpenSSL 3's libcrypto, which
# libsodium has nothing of. Optional: without it the file builds to calls
# that answer BackendUnavailable. Linked by its library file, as libsodium is
# by name, so the installed package names no OpenSSL target a consumer would
# have to find; none of its headers reach UltraCrypt's.
# The same backend checks RSA and ECDSA signatures against keys given by their
# parts (include/UltraCrypt/UltraCryptPublicKey.h: JWS RS256 / ES256).
target_sources(uc-crypt PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraCryptX509.cpp
                                ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraCryptPublicKey.cpp)
if(NOT EMSCRIPTEN)
    find_package(OpenSSL 3 QUIET COMPONENTS Crypto)
endif()
if(OpenSSL_FOUND AND OPENSSL_CRYPTO_LIBRARY)
    target_compile_definitions(uc-crypt PRIVATE ULTRACRYPT_HAVE_X509=1)
    target_include_directories(uc-crypt PRIVATE ${OPENSSL_INCLUDE_DIR})
    target_link_libraries(uc-crypt PRIVATE ${OPENSSL_CRYPTO_LIBRARY})
    # The operating system's trusted roots for the certificate check: Windows'
    # ROOT store (crypt32), macOS's anchors and trust settings (Security).
    # OpenSSL's own default store there is only what its build carried.
    target_sources(uc-crypt PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCrypt/UltraCryptSystemRoots.cpp)
    if(WIN32)
        target_link_libraries(uc-crypt PRIVATE crypt32)
    elseif(APPLE)
        target_link_libraries(uc-crypt PRIVATE "-framework Security" "-framework CoreFoundation")
    endif()
    message(STATUS "  OpenSSL: ${OPENSSL_VERSION} (UltraCrypt X.509, CMS, RSA and ECDSA)")
    set(_uc_crypt_openssl TRUE)
else()
    message(STATUS "  OpenSSL 3: NOT FOUND — UltraCrypt has no X.509, CMS, RSA or ECDSA (S/MIME, JWS)")
    set(_uc_crypt_openssl FALSE)
endif()
# For consumers that are only worth building with them (the UltraDBAdmin
# relay's sign-in): whether UltraCrypt's X.509 / RSA / ECDSA calls do anything.
set(ULTRACANVAS_CRYPT_HAS_OPENSSL ${_uc_crypt_openssl} CACHE INTERNAL
    "UltraCrypt has its OpenSSL 3 backend (UltraCryptX509.h, UltraCryptPublicKey.h)")
_ultracanvas_module_home(UltraCrypt uc-crypt)
# The core itself uses it: UltraCanvasOfficeEncryption.cpp decrypts
# password-protected Office files with UltraCrypt's AES-CBC, SHA-2 and HMAC,
# UltraCanvasOdfEncryption.cpp OpenDocument ones with its AES-CBC and PBKDF2.
# Absorbed whole into a shared core by the _ultracanvas_absorb_modules call
# below; a static core links the home, which is the archive, PUBLIC.
if(NOT ULTRACANVAS_BUILD_SHARED)
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC UltraCrypt)
endif()

# Credential & secret storage (UltraAI/Docs/UltraVault.md). Memory and
# encrypted-file backends on UltraCrypt; UI-free, so headless consumers
# (UltraAI adapters, tools) link it without the widget layer.
add_library(uc-vault STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraVault/UltraVaultCore.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraVault/UltraVaultDeviceKeyVault.cpp)
set_target_properties(uc-vault PROPERTIES OUTPUT_NAME "UltraVault")
target_include_directories(uc-vault PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/ultracanvas/include>)
target_compile_features(uc-vault PUBLIC cxx_std_20)
set_target_properties(uc-vault PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(uc-vault PUBLIC uc-crypt)
_ultracanvas_module_home(UltraVault uc-vault)
# The core itself uses it: UltraCanvasProxySettings.cpp keeps a remembered
# proxy password in a device-key vault. Absorbed whole into a shared core; a
# static core links the home PUBLIC, as it does UltraCrypt.
if(NOT ULTRACANVAS_BUILD_SHARED)
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC UltraVault)
endif()

# The text of every application in the person's language
# (Docs/Modules/UltraLocalisation/README.md): Tr() over the application's
# set, the base sets of its kind and the standard set, the catalogues as
# JSON through the vendored yyjson engine (shared with UltraCanvasJSON and
# UltraWin). UI-free and free of the core, so a headless engine links it as
# it links UltraVault; the shared core absorbs it whole below.
add_library(uc-localisation STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraLocalisation/UltraLocalisation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraLocalisation/UltraLocalisationOrder.cpp)
set_target_properties(uc-localisation PROPERTIES OUTPUT_NAME "UltraLocalisation")
target_include_directories(uc-localisation PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/ultracanvas/include>)
target_compile_features(uc-localisation PUBLIC cxx_std_20)
set_target_properties(uc-localisation PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(uc-localisation PRIVATE uc-yyjson)
if(APPLE)
    # The system's number, date and time formats (CFLocale, CFDateFormatter).
    target_link_libraries(uc-localisation PUBLIC "-framework CoreFoundation")
endif()
_ultracanvas_module_home(UltraLocalisation uc-localisation)
if(NOT ULTRACANVAS_BUILD_SHARED)
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC UltraLocalisation)
endif()

# Effects on decoded sound (Docs/Modules/AudioFX/README.md): float buffers,
# one function per effect. UI-free, links nothing and needs no installed
# library, so it is in every build on every platform; the core's
# UltraCanvasAudioFXBridge.cpp turns its buffers into UCAudio and back.
add_library(uc-audiofx STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXBuffer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXDelay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXDistortion.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXDynamics.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXFilters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXLoudness.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXModulation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXNoise.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXTempo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/AudioFX/AudioFXTime.cpp
    # Vendored KissFFT (BSD-3-Clause), a real-input FFT: for the noise
    # reduction and the time stretch here, and the core's spectrogram
    # (Plugins/Charts/UltraCanvasSTFT.cpp).
    ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/FFT/kiss_fft.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/FFT/kiss_fftr.c)
set_target_properties(uc-audiofx PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "AudioFX")
target_include_directories(uc-audiofx PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/ultracanvas/include>)
target_compile_features(uc-audiofx PUBLIC cxx_std_20)
if(WIN32)
    target_compile_definitions(uc-audiofx PRIVATE NOMINMAX)
endif()
_ultracanvas_module_home(AudioFX uc-audiofx)
if(NOT ULTRACANVAS_BUILD_SHARED)
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC AudioFX)
endif()

# System-wide network activity (Docs/Modules/NetworkMonitor/README.md): the
# operating system's socket table with process attribution. UI-free like
# UltraCrypt, so the command line and the test suite link it headless. The
# platform backend is chosen here; core/NetworkMonitor/NetworkMonitorCore.cpp
# supplies the null backend on every platform that has none yet, and the
# native define in include/NetworkMonitor/NetworkMonitorBackend.h must agree
# with this list.
set(_uc_networkmonitor_sources
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorCore.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorAddress.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorProcfs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorStore.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorDns.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorNames.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorDnsProxy.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorEvents.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorConntrack.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/NetworkMonitor/NetworkMonitorKernelNetwork.cpp)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # The socket table, and nf_conntrack's netlink events as an event source.
    list(APPEND _uc_networkmonitor_sources
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxNetworkMonitor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraCanvasLinuxNetworkMonitorEvents.cpp)
elseif(WIN32)
    # The socket tables, the DNS client's ETW events as a name source, and
    # the kernel network ETW events as an event source.
    list(APPEND _uc_networkmonitor_sources
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraCanvasWindowsNetworkMonitor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraCanvasWindowsNetworkMonitorDns.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraCanvasWindowsNetworkMonitorEvents.cpp)
elseif(APPLE AND NOT IOS)
    # libproc, which iOS does not offer: iOS gets the null factory
    # (NetworkMonitorBackend.h).
    list(APPEND _uc_networkmonitor_sources
        ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraCanvasMacOSNetworkMonitor.cpp)
endif()
add_library(uc-networkmonitor STATIC ${_uc_networkmonitor_sources})
set_target_properties(uc-networkmonitor PROPERTIES OUTPUT_NAME "NetworkMonitor")
target_include_directories(uc-networkmonitor PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/ultracanvas/include>)
target_compile_features(uc-networkmonitor PUBLIC cxx_std_20)
set_target_properties(uc-networkmonitor PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(WIN32)
    # IP Helper for the socket tables, Winsock for ntohs, advapi32 for the
    # owning user's name from the process token. Same header hygiene as the
    # core library, since this target does not inherit it.
    target_link_libraries(uc-networkmonitor PUBLIC iphlpapi ws2_32 advapi32)
    target_compile_definitions(uc-networkmonitor PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()
_ultracanvas_module_home(NetworkMonitor uc-networkmonitor)

# WebAssembly modules for applications (UltraWeb, Docs/UltraWeb/UltraWeb.md):
# compile, link host functions, run with a memory cap and a per-call time
# limit. UI-free like NetworkMonitor. The engine is wasmtime's prebuilt C
# API (cmake/UltraCanvasWasmtime.cmake), private to this library: no
# wasmtime header reaches its users. Without an engine - the option off, or
# a platform with no prebuilt library - the library still builds and every
# call reports that there is no engine, so its users link everywhere. In a
# browser (Emscripten) the engine is the browser's own, through
# OS/WASM/UltraCanvasWASMWasmHost.cpp: that is what runs UltraWeb apps in an
# ordinary browser (Docs/UltraWeb/UltraWebInTheBrowser.md).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR MINGW)
    # Windows (MSYS2 CLANG64 / CLANGARM64): wasmtime's C API is built from
    # its source release with the native Rust toolchain.
    set(_uc_wasm_host_default ON)
else()
    # Not yet built in CI on macOS; see UltraCanvasWasmtime.cmake.
    set(_uc_wasm_host_default OFF)
endif()
option(ULTRACANVAS_ENABLE_WASM_HOST "Run WebAssembly modules through wasmtime (WasmHost, UltraWeb)" ${_uc_wasm_host_default})
if(EMSCRIPTEN)
    add_library(WasmHost STATIC ${CMAKE_CURRENT_SOURCE_DIR}/OS/WASM/UltraCanvasWASMWasmHost.cpp)
else()
    add_library(WasmHost STATIC ${CMAKE_CURRENT_SOURCE_DIR}/core/WasmHost/UltraCanvasWasmHost.cpp)
endif()
target_include_directories(WasmHost PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/ultracanvas/include>)
target_compile_features(WasmHost PUBLIC cxx_std_20)
set_target_properties(WasmHost PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(ULTRACANVAS_ENABLE_WASM_HOST AND NOT EMSCRIPTEN AND NOT ANDROID)
    include("${CMAKE_CURRENT_LIST_DIR}/../cmake/UltraCanvasWasmtime.cmake")
    if(ULTRACANVAS_WASMTIME_FOUND)
        target_link_libraries(WasmHost PRIVATE ${ULTRACANVAS_WASMTIME_PRELINK} UltraCanvas::wasmtime)
        target_compile_definitions(WasmHost PRIVATE ULTRACANVAS_HAS_WASMTIME=1)
        message(STATUS "  [✓] WasmHost - ENABLED (wasmtime ${ULTRACANVAS_WASMTIME_VERSION})")
    else()
        message(STATUS "  [−] WasmHost - no engine (no wasmtime C API for this platform; set ULTRACANVAS_WASMTIME_DIR)")
    endif()
elseif(EMSCRIPTEN)
    # The core's threading and exception ABI (the WASM branch above), so the
    # library links into a page with it - and on its own into a test.
    target_compile_options(WasmHost PUBLIC ${_uc_wasm_thread_compile} -fwasm-exceptions)
    target_link_options(WasmHost PUBLIC ${_uc_wasm_thread_compile} -fwasm-exceptions)
    message(STATUS "  [✓] WasmHost - ENABLED (the browser's WebAssembly engine)")
else()
    message(STATUS "  [−] WasmHost - no engine (ULTRACANVAS_ENABLE_WASM_HOST=OFF)")
endif()

if(ULTRACANVAS_ENABLE_NET)
    find_package(Threads REQUIRED)

    # --- libcurl selection: system vs vendored (WebSockets) -------------------
    # UltraNet's WebSocket transport needs libcurl >= 7.86 built WITH WebSocket
    # support (curl_ws_*). Some machines ship a libcurl without it, or have a
    # locally built one that lacks the distro's versioned symbols (e.g.
    # CURL_OPENSSL_4) that OTHER already-installed libraries (libvips ->
    # libhdf5) reference — linking such a libcurl next to them fails with
    #   "undefined reference to curl_global_init@CURL_OPENSSL_4".
    # When the found libcurl can't satisfy both needs we fall back to building
    # the vendored copy in third_party/curl and (Linux) stamp it with the
    # distro's symbol version node, making it a drop-in superset for everything.
    # (Where a libcurl has no WebSockets UltraNet has a client of its own,
    # core/UltraNet/UltraNetWebSocketOwn.h, so nothing is without a WebSocket
    # for want of this fallback. It is kept as it is: libcurl's client is the
    # one in use wherever libcurl has one.)
    #
    # NOTE: the probe below deliberately uses find_library/find_path rather than
    # find_package(CURL) — find_package creates the imported CURL::libcurl
    # target, which would clash with the ALIAS of the same name that the
    # vendored curl's own CMake defines. find_package is called only in the
    # system branch, where no vendored target exists.
    set(_uc_use_vendored OFF)
    set(UC_CURL_HAS_WS FALSE)
    set(_uc_found_curl_versioned FALSE)
    if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
        find_library(_uc_sys_curl_lib NAMES curl)
        find_path(_uc_sys_curl_inc NAMES curl/curl.h)
        if(_uc_sys_curl_lib AND _uc_sys_curl_inc)
            include(CheckSymbolExists)
            set(CMAKE_REQUIRED_INCLUDES  ${_uc_sys_curl_inc})
            set(CMAKE_REQUIRED_LIBRARIES ${_uc_sys_curl_lib})
            # Result goes to a dedicated cache var: check_symbol_exists SKIPS the
            # test when its result variable is already set, so it must not reuse
            # a name we pre-initialised (UC_CURL_HAS_WS).
            check_symbol_exists(curl_ws_send "curl/curl.h;curl/websockets.h" UC_SYS_CURL_HAS_WS)
            # The symbol is not enough: Ubuntu 24.04's libcurl 8.5 exports
            # curl_ws_send but is built without WebSockets (the protocol list
            # has no "ws", and every connect answers "not built in"). Ask the
            # library itself which protocols it was built with.
            if(UC_SYS_CURL_HAS_WS)
                include(CheckCSourceRuns)
                check_c_source_runs("
                    #include <curl/curl.h>
                    #include <string.h>
                    int main(void) {
                        const curl_version_info_data* info = curl_version_info(CURLVERSION_NOW);
                        for (const char* const* p = info->protocols; p && *p; ++p)
                            if (strcmp(*p, \"ws\") == 0) return 0;
                        return 1;
                    }" UC_SYS_CURL_WS_BUILT_IN)
                if(NOT UC_SYS_CURL_WS_BUILT_IN)
                    set(UC_SYS_CURL_HAS_WS FALSE)
                endif()
            endif()
            unset(CMAKE_REQUIRED_INCLUDES)
            unset(CMAKE_REQUIRED_LIBRARIES)
            if(UC_SYS_CURL_HAS_WS)
                set(UC_CURL_HAS_WS TRUE)
            endif()
            # Versioned symbols (CURL_*) are required to coexist with libhdf5/libvips.
            execute_process(COMMAND objdump -T "${_uc_sys_curl_lib}"
                            OUTPUT_VARIABLE _uc_curl_dump ERROR_QUIET)
            if(_uc_curl_dump MATCHES "CURL_[A-Z0-9_]+")
                set(_uc_found_curl_versioned TRUE)
            endif()
        endif()

        set(_uc_vendored_default OFF)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/curl/CMakeLists.txt"
           AND (NOT UC_CURL_HAS_WS OR NOT _uc_found_curl_versioned))
            set(_uc_vendored_default ON)
        endif()
        option(ULTRACANVAS_USE_VENDORED_CURL
            "Build libcurl from third_party/curl (WebSockets, distro-versioned)"
            ${_uc_vendored_default})
        if(ULTRACANVAS_USE_VENDORED_CURL)
            set(_uc_use_vendored ON)
        endif()
    endif()

    if(_uc_use_vendored)
        # Builds libcurl_shared (+ curl's own CURL::libcurl alias) and, on Linux,
        # stamps it with the distro's symbol version node.
        include(${CMAKE_CURRENT_LIST_DIR}/cmake/VendoredCurl.cmake)
        set(UC_CURL_LINK libcurl_shared)
        set(CURL_VERSION_STRING "8.21.0 (vendored)")
        message(STATUS "  [i] UltraNet libcurl: VENDORED third_party/curl "
                       "(system curl unusable: WS=${UC_CURL_HAS_WS} versioned=${_uc_found_curl_versioned})")
    else()
        find_package(CURL REQUIRED)
        set(UC_CURL_LINK CURL::libcurl)
        # Whether this libcurl has WebSockets is not asked here (it is on
        # Linux, above, where the answer chooses the library): Apple's own
        # lists none through macOS 15. UltraNet connects either way - by
        # libcurl's client where it has one, by its own where it has not
        # (core/UltraNet/UltraNetWebSocketOwn.h).
        message(STATUS "  [i] UltraNet libcurl: SYSTEM ${CURL_VERSION_STRING} "
                       "(WebSocket: libcurl's where it has them, UltraNet's own otherwise)")
    endif()
    # OpenSSL is the TLS backend for UltraNet_TlsWrap on Linux, Android and
    # iOS (both of which reuse the Linux implementation). Windows and macOS
    # use Schannel / SecureTransport (no extra dependency).
    if(ULTRACANVAS_PLATFORM STREQUAL "Linux" OR ULTRACANVAS_PLATFORM STREQUAL "Android"
       OR ULTRACANVAS_PLATFORM STREQUAL "iOS")
        find_package(OpenSSL REQUIRED)
    endif()

    # c-ares: optional async DNS backend. When present, replaces the
    # system getaddrinfo + libresolv path with a fully non-blocking
    # resolver, fixes UltraNet_DnsSetServers (which was a no-op without
    # c-ares), and unifies record-type handling across platforms.
    pkg_check_modules(CARES libcares)
    if(CARES_FOUND)
        message(STATUS "  [✓] c-ares ${CARES_VERSION} - ENABLED (async DNS)")
        set(ULTRANET_HAS_CARES 1)
    else()
        message(STATUS "  [−] c-ares - not found (using thread-per-call async DNS fallback)")
    endif()

    set(ULTRANET_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetCore.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetProxy.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetHttp.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetHttpEasy.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetHttpAsync.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetCookies.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetCookieJar.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetDns.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetUrl.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetSiteIcon.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetMime.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetOAuth2.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetOAuth2Apps.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetOAuth2Service.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetWebSocket.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetWebSocketOwn.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetFtp.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetSocket.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetTls.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetPlugins.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetSse.cpp
    )
    if(ULTRANET_HAS_CARES)
        list(APPEND ULTRANET_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraNet/UltraNetDnsCares.cpp)
    endif()
    # Per-platform DNS impl supplies ultranet_dns_platform::Resolve. When
    # c-ares is enabled, UltraNetDnsCares.cpp supplies that same symbol —
    # we'd get a duplicate-definition link error if we kept both. Exclude
    # the per-platform DNS impl when c-ares wins.
    if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
        list(APPEND ULTRANET_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraNetSupport.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraNetTlsImpl.cpp)
        if(NOT ULTRANET_HAS_CARES)
            list(APPEND ULTRANET_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraNetDnsImpl.cpp)
        endif()
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
        # Proxy detection (pure getenv) and OpenSSL TLS are bionic-compatible
        # as-is: reuse the Linux sources (their #ifdef __linux__ guards are
        # satisfied - bionic defines __linux__) instead of committing copies
        # that would drift. The Linux DNS impl is NOT portable (bionic exports
        # no res_n* API and has no libresolv), so c-ares is mandatory here.
        list(APPEND ULTRANET_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraNetSupport.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraNetTlsImpl.cpp)
        if(NOT ULTRANET_HAS_CARES)
            message(FATAL_ERROR "UltraNet on Android requires c-ares (libcares "
                "in the dependency sysroot): bionic has no res_n*/libresolv "
                "for the per-platform DNS fallback. Install c-ares or configure "
                "with -DULTRACANVAS_ENABLE_NET=OFF.")
        endif()
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
        list(APPEND ULTRANET_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraNetSupport.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraNetTlsImpl.cpp)
        if(NOT ULTRANET_HAS_CARES)
            list(APPEND ULTRANET_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraNetDnsImpl.cpp)
        endif()
    elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
        list(APPEND ULTRANET_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetSupport.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetTlsImpl.mm)
        if(NOT ULTRANET_HAS_CARES)
            list(APPEND ULTRANET_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetDnsImpl.mm)
        endif()
        set_source_files_properties(
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetSupport.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetTlsImpl.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetDnsImpl.mm
            PROPERTIES LANGUAGE OBJCXX COMPILE_FLAGS "-x objective-c++ -fobjc-arc")
    elseif(ULTRACANVAS_PLATFORM STREQUAL "iOS")
        # TLS is OpenSSL, as on Android: the Linux file, which verifies peers
        # against the system's trust store through SecTrust on iOS
        # (OS/iOS/UltraNetAppleTrust.cpp) - the macOS file is SecureTransport
        # and imports SecImportExport.h, which iOS lacks. The proxy comes from
        # CFNetwork, as on macOS, whose file uses nothing iOS lacks. DNS is
        # c-ares when the sysroot has it (its net feature does), otherwise
        # the macOS file's libresolv, which the iOS SDK has too.
        list(APPEND ULTRANET_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetSupport.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraNetTlsImpl.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/iOS/UltraNetAppleTrust.cpp)
        if(NOT ULTRANET_HAS_CARES)
            list(APPEND ULTRANET_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetDnsImpl.mm)
        endif()
        set_source_files_properties(
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetSupport.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraNetDnsImpl.mm
            PROPERTIES LANGUAGE OBJCXX COMPILE_FLAGS "-x objective-c++ -fobjc-arc")
    endif()

    # The archive is uc-net; UltraNet is its home ("MODULE HOMES" above).
    add_library(uc-net STATIC ${ULTRANET_SOURCES})
    set_target_properties(uc-net PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        OUTPUT_NAME "ultranet")
    target_compile_features(uc-net PUBLIC cxx_std_20)
    target_include_directories(uc-net
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            # vendored header-only libs (nlohmann/json for the JMAP plug-in & tests)
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/third_party>
            $<INSTALL_INTERFACE:include/ultracanvas/include>)
    target_link_libraries(uc-net PUBLIC ${UC_CURL_LINK} Threads::Threads)
    # UltraNetMime calls Trim() and Base64Encode(), which live in the
    # UltraCanvasTextUtils archive. The shared core links that archive and
    # absorbs uc-net whole, so a consumer of the core never noticed the gap --
    # but a program that links uc-net WITHOUT the core (ultradbadmin-relay:
    # UltraDatabase, UltraVault, UltraNet, UltraCrypt, no window, no core) got
    # "undefined reference to UltraCanvas::Trim" at its final link. PRIVATE, so
    # consumers link the archive without inheriting its include directories;
    # the core's own link line already names it, and a plain archive repeated
    # there is harmless (unlike a whole-archive one).
    target_link_libraries(uc-net PRIVATE UltraCanvasTextUtils)
    # iconv converts mail text in any charset (ISO-2022-JP, Shift_JIS, GB18030,
    # KOI8-R, windows-125x, ...) to UTF-8. Part of the C library on glibc and
    # Android; libiconv on macOS and MSYS2 (already installed for Texter).
    # Without it uc-net still handles UTF-8 and Latin-1, as it always did.
    find_package(Iconv QUIET)
    if(Iconv_FOUND)
        message(STATUS "  [+] iconv - mail charsets beyond UTF-8 / Latin-1")
        target_link_libraries(uc-net PUBLIC Iconv::Iconv)
        target_compile_definitions(uc-net PUBLIC ULTRANET_HAS_ICONV=1)
    else()
        message(STATUS "  [−] iconv - not found (mail text limited to UTF-8 / Latin-1)")
    endif()
    if(ULTRANET_HAS_CARES)
        target_compile_definitions(uc-net PUBLIC ULTRANET_HAS_CARES=1)
        target_include_directories(uc-net PRIVATE ${CARES_INCLUDE_DIRS})
        # Put c-ares' pkg-config library dir on the link path so the transitive
        # -lcares resolves for consumers. Needed on Homebrew macOS (arm64), where
        # c-ares lives in a keg dir (/opt/homebrew/opt/c-ares/lib) that is NOT a
        # default linker search path; without this the UltraMail/demo link fails
        # with "ld: library 'cares' not found". PUBLIC so the -L propagates the
        # same way the -l does (uc-net is a STATIC archive resolved by its
        # consumers). No-op on Linux/Windows, where libcares is already on the
        # default search path. Mirrors the GStreamer pattern above.
        target_link_directories(uc-net PUBLIC ${CARES_LIBRARY_DIRS})
        target_link_libraries(uc-net PUBLIC ${CARES_LIBRARIES})
    endif()
    if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
        # ${CMAKE_DL_LIBS}: the desktop's proxy settings are read through GIO,
        # opened at run time (OS/Linux/UltraNetSupport.cpp).
        target_link_libraries(uc-net PUBLIC OpenSSL::SSL OpenSSL::Crypto resolv ${CMAKE_DL_LIBS})
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Android")
        # No -lresolv: bionic has no separate resolver library (and the c-ares
        # path is mandatory here anyway).
        target_link_libraries(uc-net PUBLIC OpenSSL::SSL OpenSSL::Crypto ${CMAKE_DL_LIBS})
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
        # winhttp: system-proxy detection; ws2_32: getaddrinfo/getnameinfo/recv/send;
        # secur32: Schannel (AcquireCredentialsHandle etc.); crypt32: cert parsing;
        # dnsapi: DnsQuery for non-A/AAAA DNS records.
        target_link_libraries(uc-net PUBLIC
            winhttp ws2_32 secur32 crypt32 dnsapi)
    elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
        find_library(CFNETWORK_FRAMEWORK CFNetwork REQUIRED)
        find_library(CORE_FOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
        find_library(SYSTEM_CONFIG_FRAMEWORK SystemConfiguration REQUIRED)
        find_library(SECURITY_FRAMEWORK Security REQUIRED)
        target_link_libraries(uc-net PUBLIC
            ${CFNETWORK_FRAMEWORK}
            ${CORE_FOUNDATION_FRAMEWORK}
            ${SYSTEM_CONFIG_FRAMEWORK}
            ${SECURITY_FRAMEWORK}
            resolv)
    elseif(ULTRACANVAS_PLATFORM STREQUAL "iOS")
        # Security for SecTrust, CFNetwork for the proxy settings; resolv for
        # the DNS file when c-ares is not there. Named as the core names its
        # frameworks (find_library looks in the sysroot only, see the iOS
        # configure in OS/iOS/README.md).
        target_link_libraries(uc-net PUBLIC
            OpenSSL::SSL OpenSSL::Crypto
            "-framework Security"
            "-framework CFNetwork"
            "-framework CoreFoundation")
        if(NOT ULTRANET_HAS_CARES)
            target_link_libraries(uc-net PUBLIC resolv)
        endif()
    endif()
    target_compile_definitions(uc-net PUBLIC ULTRACANVAS_HAS_NET=1)
    # The OAuth2 sign-in service built into this UltraNet (Server/OAuthCallback
    # is the service): the web service that holds the OAuth client
    # registrations and receives the providers' redirects, so UltraMail and
    # UltraCloud ship no client id or secret, only this address. The
    # lowest-priority source - UltraNet_OAuth2SetSignInService(),
    # ULTRANET_OAUTH_SERVICE_URL / ULTRAMAIL_OAUTH_SERVICE_URL in the
    # environment and an oauth.ini's [service] url override it at run time
    # (UltraNet/UltraNetOAuth2Apps.h). Empty = no built-in service; a
    # gitignored cmake/oauth.local.cmake may set it for a private build.
    set(ULTRANET_OAUTH_SERVICE_URL "https://oauth-callback.ultraos.eu"
        CACHE STRING "The OAuth2 sign-in service built into UltraNet (empty = none)")
    target_compile_definitions(uc-net PRIVATE
        "ULTRANET_OAUTH_SERVICE_URL=\"${ULTRANET_OAUTH_SERVICE_URL}\"")
    if(ULTRANET_OAUTH_SERVICE_URL)
        message(STATUS "  [✓] UltraNet OAuth2 sign-in service - ${ULTRANET_OAUTH_SERVICE_URL}")
    else()
        message(STATUS "  [−] UltraNet OAuth2 sign-in service - NONE (run-time configuration only)")
    endif()
    _ultracanvas_module_home(UltraNet uc-net)

    # The core carries UltraNet so that components like FileLoader can call
    # UltraNet_HttpDownloadFile when ULTRACANVAS_ENABLE_NET is on. A shared
    # core absorbs the archive whole (the _ultracanvas_absorb_modules call
    # below): libultracanvas is the single host that exports the complete
    # UltraNet API, plug-ins (SMTP/IMAP/...) and apps import every UltraNet_*
    # symbol from it, and there is exactly one copy of UltraNet and its global
    # state at runtime. A plain link would pull in only the objects the core's
    # own code references, and WINDOWS_EXPORT_ALL_SYMBOLS would re-export only
    # that arbitrary subset (UltraNet_Initialize but not UltraNet_MimeBuild).
    # A static core links the home, which is the archive, PUBLIC, so consumers
    # link it themselves.
    if(NOT ULTRACANVAS_BUILD_SHARED)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC UltraNet)
    endif()
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_NET=1)
    message(STATUS "  [✓] UltraNet - ENABLED (libcurl ${CURL_VERSION_STRING})")

    # Mail plug-ins (SMTP/IMAP/POP3) — load via dlopen/LoadLibrary on all
    # three platforms. Plug-in DSOs use the v2 host-vtable contract so
    # they don't depend on the host's import library at load time.
    if(ULTRACANVAS_PLUGIN_SMTP)
        add_subdirectory(Plugins/UltraNet/smtp)
        message(STATUS "  [✓] UltraNet SMTP plug-in - ENABLED")
    endif()
    if(ULTRACANVAS_PLUGIN_IMAP)
        add_subdirectory(Plugins/UltraNet/imap)
        message(STATUS "  [✓] UltraNet IMAP plug-in - ENABLED")
    endif()
    if(ULTRACANVAS_PLUGIN_POP3)
        add_subdirectory(Plugins/UltraNet/pop3)
        message(STATUS "  [✓] UltraNet POP3 plug-in - ENABLED")
    endif()
    if(ULTRACANVAS_PLUGIN_JMAP)
        add_subdirectory(Plugins/UltraNet/jmap)
        message(STATUS "  [✓] UltraNet JMAP plug-in - ENABLED")
    endif()

    # Quick-win plug-ins: all libcurl-native, single-method-ish, same
    # plug-in DSO shape as the mail trio. Cover four more spec
    # categories (Web Modern / Directory / Remote Access / Streaming).
    if(ULTRACANVAS_PLUGIN_WEBDAV)
        add_subdirectory(Plugins/UltraNet/webdav)
        message(STATUS "  [✓] UltraNet WebDAV plug-in - ENABLED")
    endif()
    if(ULTRACANVAS_PLUGIN_LDAP)
        add_subdirectory(Plugins/UltraNet/ldap)
        message(STATUS "  [✓] UltraNet LDAP plug-in - ENABLED")
    endif()
    if(ULTRACANVAS_PLUGIN_TELNET)
        add_subdirectory(Plugins/UltraNet/telnet)
        message(STATUS "  [✓] UltraNet Telnet plug-in - ENABLED")
    endif()
    if(ULTRACANVAS_PLUGIN_RTSP)
        add_subdirectory(Plugins/UltraNet/rtsp)
        message(STATUS "  [✓] UltraNet RTSP plug-in - ENABLED")
    endif()

    # MQTT — first plug-in NOT backed by libcurl. Needs Eclipse Paho's
    # libpaho-mqtt3as (async + SSL). The plug-in CMakeLists self-disables
    # when paho-mqtt-c isn't installed, so this is safe to leave ON.
    if(ULTRACANVAS_PLUGIN_MQTT)
        add_subdirectory(Plugins/UltraNet/mqtt)
        if(TARGET UltraNetMqttPlugin)
            message(STATUS "  [✓] UltraNet MQTT plug-in - ENABLED")
        else()
            message(STATUS "  [−] UltraNet MQTT plug-in - SKIPPED (paho-mqtt-c not found)")
        endif()
    endif()

    # Three more third-party-library plug-ins. Each self-disables when
    # its backend library isn't present, so leaving these ON is safe.
    if(ULTRACANVAS_PLUGIN_AMQP)
        add_subdirectory(Plugins/UltraNet/amqp)
        if(TARGET UltraNetAmqpPlugin)
            message(STATUS "  [✓] UltraNet AMQP plug-in - ENABLED")
        else()
            message(STATUS "  [−] UltraNet AMQP plug-in - SKIPPED (rabbitmq-c not found)")
        endif()
    endif()
    if(ULTRACANVAS_PLUGIN_COAP)
        add_subdirectory(Plugins/UltraNet/coap)
        if(TARGET UltraNetCoapPlugin)
            message(STATUS "  [✓] UltraNet CoAP plug-in - ENABLED")
        else()
            message(STATUS "  [−] UltraNet CoAP plug-in - SKIPPED (libcoap3 not found)")
        endif()
    endif()
    if(ULTRACANVAS_PLUGIN_SNMP)
        add_subdirectory(Plugins/UltraNet/snmp)
        if(TARGET UltraNetSnmpPlugin)
            message(STATUS "  [✓] UltraNet SNMP plug-in - ENABLED")
        else()
            message(STATUS "  [−] UltraNet SNMP plug-in - SKIPPED (net-snmp not found)")
        endif()
    endif()
    if(ULTRACANVAS_PLUGIN_SSH)
        add_subdirectory(Plugins/UltraNet/ssh)
        if(TARGET UltraNetSshPlugin)
            message(STATUS "  [✓] UltraNet SSH plug-in - ENABLED")
        else()
            message(STATUS "  [−] UltraNet SSH plug-in - SKIPPED (libssh not found)")
        endif()
    endif()
    if(ULTRACANVAS_PLUGIN_MDNS)
        add_subdirectory(Plugins/UltraNet/mdns)
        if(TARGET UltraNetMdnsPlugin)
            message(STATUS "  [✓] UltraNet mDNS plug-in - ENABLED")
        else()
            message(STATUS "  [−] UltraNet mDNS plug-in - SKIPPED (no platform backend)")
        endif()
    endif()
    if(ULTRACANVAS_PLUGIN_RTMP)
        add_subdirectory(Plugins/UltraNet/rtmp)
        message(STATUS "  [✓] UltraNet RTMP plug-in - ENABLED (runtime check for libcurl RTMP support)")
    endif()
    if(ULTRACANVAS_PLUGIN_GRPC)
        add_subdirectory(Plugins/UltraNet/grpc)
        message(STATUS "  [✓] UltraNet gRPC plug-in - ENABLED (libcurl HTTP/2 backend)")
    endif()
    if(ULTRACANVAS_PLUGIN_SIP)
        add_subdirectory(Plugins/UltraNet/sip)
        message(STATUS "  [✓] UltraNet SIP plug-in - ENABLED (UDP-native OPTIONS + MESSAGE)")
    endif()
    if(ULTRACANVAS_PLUGIN_RTP)
        add_subdirectory(Plugins/UltraNet/rtp)
        message(STATUS "  [✓] UltraNet RTP plug-in - ENABLED (UDP receiver, RFC 3550)")
    endif()

    # No plug-in resolves a core symbol from its host: everything it needs from
    # the core comes through the UltraNetPluginHost table (see
    # Plugins/UltraNet/common/UltraNetPluginHostShim.cpp). So the plug-ins link
    # with no -undefined dynamic_lookup on macOS and no core import library on
    # Windows, and either linker rejects a plug-in that starts calling the core
    # directly - on Linux the UltraNetPluginHostImports test does, and on
    # Windows it also reads each DLL's import table, which catches a plug-in
    # that was given a core import library to link against.
    #
    # Linking the core *statically* into a plug-in is the other way to get
    # it wrong, and neither check sees it: nothing is left undefined and
    # nothing is imported - the plug-in carries its own copy of the core, with
    # its own globals (the plug-in registry, the HTTP session pool, the TLS
    # trust store), next to the host's. So a plug-in target that links a core
    # library, directly or through another target, stops the configure here.
    function(_ultranet_plugin_links_core target out)
        set(_core ${ULTRACANVAS_LIB_NAME} UltraNet uc-net UltraCanvasTextUtils UltraCanvasAllFormats)
        set(_queue ${target})
        set(_seen "")
        set(_found "")
        while(_queue)
            list(POP_FRONT _queue _t)
            if(_t IN_LIST _seen OR NOT TARGET ${_t})
                continue()
            endif()
            list(APPEND _seen ${_t})
            get_target_property(_aliased ${_t} ALIASED_TARGET)
            if(_aliased)
                set(_t ${_aliased})
            endif()
            set(_libs "")
            foreach(_prop LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
                get_target_property(_v ${_t} ${_prop})
                if(_v)
                    list(APPEND _libs ${_v})
                endif()
            endforeach()
            foreach(_lib IN LISTS _libs)
                # $<LINK_ONLY:x> and similar wrappers name the target last
                string(REGEX REPLACE "^\\$<[A-Z_]+:(.*)>$" "\\1" _lib "${_lib}")
                if(_lib IN_LIST _core)
                    list(APPEND _found "${_t} -> ${_lib}")
                elseif(TARGET ${_lib})
                    list(APPEND _queue ${_lib})
                endif()
            endforeach()
        endwhile()
        set(${out} "${_found}" PARENT_SCOPE)
    endfunction()
    get_property(_ultranet_dirs DIRECTORY PROPERTY SUBDIRECTORIES)
    foreach(_dir IN LISTS _ultranet_dirs)
        if(NOT _dir MATCHES "/Plugins/UltraNet/")
            continue()
        endif()
        get_property(_targets DIRECTORY ${_dir} PROPERTY BUILDSYSTEM_TARGETS)
        foreach(_plugin IN LISTS _targets)
            get_target_property(_type ${_plugin} TYPE)
            if(NOT _type STREQUAL "MODULE_LIBRARY" AND NOT _type STREQUAL "SHARED_LIBRARY")
                continue()
            endif()
            _ultranet_plugin_links_core(${_plugin} _links)
            if(_links)
                message(FATAL_ERROR
                    "UltraNet plug-in ${_plugin} links the core (${_links}). A plug-in "
                    "reaches the core only through the UltraNetPluginHost table "
                    "(Plugins/UltraNet/common/UltraNetPluginHostShim.cpp); linking it "
                    "gives the plug-in a second copy of the core's state. Add what it "
                    "needs to the host table instead.")
            endif()
        endforeach()
    endforeach()
else()
    message(STATUS "  [−] UltraNet - DISABLED")
endif()

# ===== BUILD ULTRAWIN LIBRARY (Stage 1: Wine tier) =====
# UltraWin — Windows-application compatibility module. Stage 1 wraps Wine
# (spawned as child processes — nothing is linked): environments (prefixes),
# drive mappings, launch/supervision. Linux / ULTRA OS only; the VM tier
# (QEMU/KVM + FreeRDP RemoteApp) is Stage 2. See
# Docs/Modules/UltraWin/README.md.
if(ULTRACANVAS_ENABLE_ULTRAWIN AND ULTRACANVAS_PLATFORM STREQUAL "Linux")
    find_package(Threads REQUIRED)
    # FreeRDP: the VM tier's RemoteApp client — the one UltraWin engine that
    # IS linked (Apache-2.0). Optional: without it the module builds with
    # the VM tier's RunApp routing reporting NotSupported
    # (UltraWinCapabilities::remoteAppSupported = false). FreeRDP 3 is
    # preferred (Ubuntu 24.04+ ships its channels built in); FreeRDP 2 is
    # the fallback for hosts where 3 is not packaged (Ubuntu 22.04).
    pkg_check_modules(ULTRAWIN_FREERDP freerdp3 winpr3 freerdp-client3)
    if(ULTRAWIN_FREERDP_FOUND)
        set(ULTRAWIN_FREERDP_MAJOR 3)
        set(ULTRAWIN_FREERDP_VERSION ${ULTRAWIN_FREERDP_freerdp3_VERSION})
    else()
        pkg_check_modules(ULTRAWIN_FREERDP freerdp2 winpr2 freerdp-client2)
        if(ULTRAWIN_FREERDP_FOUND)
            set(ULTRAWIN_FREERDP_MAJOR 2)
            set(ULTRAWIN_FREERDP_VERSION ${ULTRAWIN_FREERDP_freerdp2_VERSION})
        endif()
    endif()

    set(ULTRAWIN_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraWin/UltraWinCore.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraWin/UltraWinEnvironment.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraWin/UltraWinComponents.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraWin/UltraWinAssociations.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraWin/UltraWinApp.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraWin/UltraWinQmp.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraWin/UltraWinVm.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraWin/UltraWinRdp.cpp
    )
    # The archive is uc-win; UltraWin is its home ("MODULE HOMES" above).
    add_library(uc-win STATIC ${ULTRAWIN_SOURCES})
    set_target_properties(uc-win PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        OUTPUT_NAME "ultrawin")
    target_compile_features(uc-win PUBLIC cxx_std_20)
    target_include_directories(uc-win
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include/ultracanvas/include>)
    # uc-yyjson: the vendored JSON engine behind the QMP client (shared with
    # UltraCanvasJSON — one compiled copy, see the uc-yyjson definition).
    target_link_libraries(uc-win PUBLIC Threads::Threads uc-yyjson)
    if(ULTRAWIN_FREERDP_FOUND)
        target_compile_definitions(uc-win PRIVATE
            ULTRAWIN_HAS_FREERDP=${ULTRAWIN_FREERDP_MAJOR})
        target_include_directories(uc-win PRIVATE
            ${ULTRAWIN_FREERDP_INCLUDE_DIRS})
        target_link_directories(uc-win PUBLIC
            ${ULTRAWIN_FREERDP_LIBRARY_DIRS})
        # freerdp-clientN carries freerdp_client_load_addins (the channel
        # loader the RemoteApp session uses); freerdpN/winprN the core.
        target_link_libraries(uc-win PUBLIC
            ${ULTRAWIN_FREERDP_LIBRARIES})
        message(STATUS "  [✓] uc-win RemoteApp client - ENABLED (FreeRDP ${ULTRAWIN_FREERDP_VERSION})")
    else()
        message(STATUS "  [−] uc-win RemoteApp client - DISABLED (freerdp3-dev/freerdp2-dev not found; VM-tier launches report NotSupported)")
    endif()

    _ultracanvas_module_home(UltraWin uc-win)
    # Absorbed whole into a shared core by the _ultracanvas_absorb_modules
    # call below, so apps import one copy of the module (and its process
    # registry) at runtime; a static core links the home, which is the
    # archive, PUBLIC.
    if(NOT ULTRACANVAS_BUILD_SHARED)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC UltraWin)
    endif()
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_ULTRAWIN=1)
    message(STATUS "  [✓] UltraWin - ENABLED (Wine tier; wine binary probed at runtime)")
elseif(ULTRACANVAS_ENABLE_ULTRAWIN)
    message(STATUS "  [−] UltraWin - SKIPPED (Linux/ULTRA OS only)")
else()
    message(STATUS "  [−] UltraWin - DISABLED")
endif()

# ===== BUILD ULTRADATABASE LIBRARY (Stage 1: SQLite core on libsqlite3) =====
option(ULTRACANVAS_ENABLE_DATABASE "Build the UltraDatabase data-access library" ON)
if(ULTRACANVAS_ENABLE_DATABASE)
    find_package(Threads REQUIRED)
    # SQLite is the bundled/default engine. Prefer the system library; the
    # amalgamation can be vendored later without touching callers.
    find_package(PkgConfig QUIET)
    if(EMSCRIPTEN)
        # In the browser SQLite is Emscripten's own port, and only for a page
        # that uses the module - UltraDBAdmin's (it reaches its databases
        # through a relay, and the core carries the module); every other page
        # stays without the ~0.6 MB it would add.
        if(BUILD_ULTRADBADMIN)
            set(SQLITE3_LIBRARIES "--use-port=sqlite3")
            set(SQLITE3_INCLUDE_DIRS "")
            set(SQLITE3_VERSION "(Emscripten port)")
            set(ULTRADATABASE_EMSCRIPTEN_SQLITE ON)
        endif()
    elseif(PkgConfig_FOUND)
        pkg_check_modules(SQLITE3 sqlite3)
    endif()
    if(NOT SQLITE3_FOUND AND NOT EMSCRIPTEN)
        find_path(SQLITE3_INCLUDE_DIRS sqlite3.h)
        find_library(SQLITE3_LIBRARIES NAMES sqlite3)
    endif()

    if(NOT SQLITE3_LIBRARIES)
        message(STATUS "  [−] UltraDatabase - DISABLED (libsqlite3 not found)")
    else()
        # The source list is shared with the standalone test trees; see
        # cmake/UltraDatabaseSources.cmake.
        include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/UltraDatabaseSources.cmake)
        ultradatabase_sources(ULTRADATABASE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR})

        # PostgreSQL, for the multi-user mode. Optional and soft-failing: with
        # libpq the driver registers itself, without it the same source
        # compiles to a stub and a "postgresql" connection reports that the
        # driver is missing - which is a true answer instead of a link error.
        if(PkgConfig_FOUND)
            pkg_check_modules(LIBPQ libpq)
        endif()
        if(NOT LIBPQ_FOUND)
            find_path(LIBPQ_INCLUDE_DIRS libpq-fe.h
                      PATH_SUFFIXES postgresql postgresql/16 postgresql/15)
            find_library(LIBPQ_LIBRARIES NAMES pq)
        endif()
        # MySQL / MariaDB, over MariaDB Connector/C - LGPL-2.1, so linked as
        # the shared library and never statically (THIRD_PARTY_LICENSES.md;
        # Docs/Research/UltraDBAdminDesignProposal.md §9.1). Optional and
        # soft-failing as libpq is: without it a "mysql" connection reports
        # the driver missing.
        # The packages ship libmariadb.a beside the shared library, and a
        # plain -lmariadb leaves the choice to the linker: the shared object
        # is asked for by name, and a build that finds only the archive goes
        # without the driver.
        if(PkgConfig_FOUND)
            pkg_check_modules(LIBMARIADB libmariadb)
        endif()
        if(NOT LIBMARIADB_INCLUDE_DIRS)
            find_path(LIBMARIADB_INCLUDE_DIRS mysql.h PATH_SUFFIXES mariadb)
        endif()
        find_library(LIBMARIADB_SHARED_LIBRARY
                     NAMES libmariadb.so libmariadb.dylib libmariadb.3.dylib libmariadb.dll.a
                     HINTS ${LIBMARIADB_LIBRARY_DIRS})
        unset(LIBMARIADB_LIBRARIES)
        if(LIBMARIADB_SHARED_LIBRARY)
            set(LIBMARIADB_LIBRARIES ${LIBMARIADB_SHARED_LIBRARY})
        elseif(LIBMARIADB_FOUND)
            message(STATUS "  [!] libmariadb found only as a static archive: MySQL / MariaDB driver left out "
                           "(Connector/C is LGPL-2.1 and is linked dynamically)")
        endif()
        # Microsoft SQL Server, over ODBC: the system's driver manager
        # (odbc32 on Windows, unixODBC or iODBC elsewhere) and whichever SQL
        # Server driver is installed - Microsoft's "ODBC Driver 18/17 for SQL
        # Server", or FreeTDS. Optional and soft-failing as libpq is.
        find_package(ODBC QUIET)
        # MongoDB, over the MongoDB C driver (libmongoc 1.x, Apache-2.0).
        # Optional and soft-failing too.
        if(PkgConfig_FOUND)
            pkg_check_modules(LIBMONGOC libmongoc-1.0)
        endif()
        # The archive is uc-database; UltraDatabase is its home (see
        # "MODULE HOMES" above).
        add_library(uc-database STATIC ${ULTRADATABASE_SOURCES})
        set_target_properties(uc-database PROPERTIES
            POSITION_INDEPENDENT_CODE ON
            OUTPUT_NAME "ultradatabase")
        target_compile_features(uc-database PUBLIC cxx_std_20)
        target_include_directories(uc-database
            PUBLIC
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                $<INSTALL_INTERFACE:include/ultracanvas/include>)
        target_include_directories(uc-database PRIVATE ${SQLITE3_INCLUDE_DIRS})
        target_link_libraries(uc-database PUBLIC Threads::Threads)
        if(ULTRADATABASE_EMSCRIPTEN_SQLITE)
            # The port's header comes with the flag; the page links it too.
            target_compile_options(uc-database PRIVATE --use-port=sqlite3)
            target_link_options(uc-database PUBLIC --use-port=sqlite3)
        else()
            target_link_libraries(uc-database PRIVATE ${SQLITE3_LIBRARIES})
            ultradatabase_sqlite_features(uc-database "${SQLITE3_INCLUDE_DIRS}"
                                          "${SQLITE3_LIBRARIES}" "${SQLITE3_LIBRARY_DIRS}")
        endif()
        if(LIBPQ_LIBRARIES)
            target_include_directories(uc-database PRIVATE ${LIBPQ_INCLUDE_DIRS})
            target_link_libraries(uc-database PRIVATE ${LIBPQ_LIBRARIES})
            if(LIBPQ_LIBRARY_DIRS)
                target_link_directories(uc-database PRIVATE ${LIBPQ_LIBRARY_DIRS})
            endif()
            target_compile_definitions(uc-database PRIVATE ULTRADATABASE_HAS_POSTGRES=1)
            set(ULTRADATABASE_DRIVERS_NOTE " + PostgreSQL")
        else()
            set(ULTRADATABASE_DRIVERS_NOTE " (no libpq)")
        endif()
        if(LIBMARIADB_LIBRARIES AND LIBMARIADB_INCLUDE_DIRS)
            target_include_directories(uc-database PRIVATE ${LIBMARIADB_INCLUDE_DIRS})
            target_link_libraries(uc-database PRIVATE ${LIBMARIADB_LIBRARIES})
            target_compile_definitions(uc-database PRIVATE ULTRADATABASE_HAS_MYSQL=1)
            string(APPEND ULTRADATABASE_DRIVERS_NOTE " + MySQL/MariaDB")
        else()
            string(APPEND ULTRADATABASE_DRIVERS_NOTE " (no libmariadb)")
        endif()
        if(ODBC_FOUND)
            target_link_libraries(uc-database PRIVATE ODBC::ODBC)
            target_compile_definitions(uc-database PRIVATE ULTRADATABASE_HAS_MSSQL=1)
            string(APPEND ULTRADATABASE_DRIVERS_NOTE " + SQL Server")
        else()
            string(APPEND ULTRADATABASE_DRIVERS_NOTE " (no ODBC)")
        endif()
        if(LIBMONGOC_FOUND)
            target_include_directories(uc-database PRIVATE ${LIBMONGOC_INCLUDE_DIRS})
            target_link_libraries(uc-database PRIVATE ${LIBMONGOC_LINK_LIBRARIES})
            target_compile_definitions(uc-database PRIVATE ULTRADATABASE_HAS_MONGO=1)
            string(APPEND ULTRADATABASE_DRIVERS_NOTE " + MongoDB")
        else()
            string(APPEND ULTRADATABASE_DRIVERS_NOTE " (no libmongoc)")
        endif()
        # DuckDB is found by the running program, not by the build: its driver
        # is always there and says so when the library is not
        # (UltraDatabaseDuckdb.h). It takes dlopen, no more.
        if(NOT EMSCRIPTEN)
            target_link_libraries(uc-database PRIVATE ${CMAKE_DL_LIBS})
            string(APPEND ULTRADATABASE_DRIVERS_NOTE " + DuckDB (at run time)")
        endif()
        # A server connection's `credentials` is an UltraVault key ("vault:…"),
        # never a literal password, so the drivers read it from the vault.
        # Without this link and define every password login refuses with
        # "UltraVault is not built in" - which it did until 0.9.66.
        if((LIBPQ_LIBRARIES OR LIBMARIADB_LIBRARIES OR ODBC_FOUND OR LIBMONGOC_FOUND) AND TARGET uc-vault)
            target_link_libraries(uc-database PRIVATE uc-vault)
            target_compile_definitions(uc-database PRIVATE ULTRADATABASE_HAS_VAULT=1)
            string(APPEND ULTRADATABASE_DRIVERS_NOTE " (passwords from UltraVault)")
        endif()
        # SQLite files encrypted at rest (UltraDatabaseEncryption.h): the
        # encrypting VFS seals pages with UltraCrypt. Always linked - UltraCrypt
        # is always built - and without libsodium a key is refused with
        # Unsupported at run time, never ignored.
        target_link_libraries(uc-database PRIVATE uc-crypt)
        target_compile_definitions(uc-database PRIVATE ULTRADATABASE_HAS_CRYPT=1)
        target_compile_definitions(uc-database PUBLIC ULTRACANVAS_HAS_DATABASE=1)
        _ultracanvas_module_home(UltraDatabase uc-database)

        # The NetworkMonitor activity store (core/NetworkMonitor/
        # NetworkMonitorStore.cpp) records snapshots through UltraDatabase.
        # Linked here, after the target exists; without it the store compiles
        # to stubs that report NotSupported (ULTRACANVAS_HAS_DATABASE is the
        # switch, and it is PUBLIC on this target).
        if(TARGET uc-networkmonitor)
            target_link_libraries(uc-networkmonitor PUBLIC uc-database)
        endif()

        # The core carries UltraDatabase (whole, on a shared core - see "MODULE
        # HOMES") so components/apps can persist data through it when the
        # module is enabled; the switch is on the core so an installed
        # consumer sees it too.
        if(NOT ULTRACANVAS_BUILD_SHARED)
            target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC UltraDatabase)
        endif()
        target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_HAS_DATABASE=1)
        message(STATUS "  [✓] UltraDatabase - ENABLED (SQLite ${SQLITE3_VERSION}${ULTRADATABASE_DRIVERS_NOTE})")
    endif()
else()
    message(STATUS "  [−] UltraDatabase - DISABLED")
endif()

# ===== CLIPBOARD HISTORY =====
# The persistent clipboard history (include/UltraCanvasClipboardHistory.h):
# UltraDesktop records into it and shows it in its quick panel, the
# UltraClipboard application shows and edits it. SQLite through UltraDatabase
# (which the UltraCanvas library carries), payloads encrypted with UltraCrypt.
# Built everywhere UltraCrypt is (always): without libsqlite3 the history
# reports itself unavailable (IsAvailable) and the desktop shows the
# framework's in-memory list instead.
if(TARGET UltraCrypt)
    add_library(UltraClipboardHistory STATIC
        ${CMAKE_CURRENT_SOURCE_DIR}/core/ClipboardHistory/UltraCanvasClipboardHistory.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/ClipboardHistory/UltraCanvasClipboardHistoryView.cpp)
    set_target_properties(UltraClipboardHistory PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraClipboardHistory PUBLIC cxx_std_20)
    target_include_directories(UltraClipboardHistory PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include/ultracanvas/include>)
    target_link_libraries(UltraClipboardHistory PUBLIC ${ULTRACANVAS_LIB_NAME} UltraCrypt)
    if(TARGET UltraDatabase)
        message(STATUS "  [✓] UltraClipboardHistory - ENABLED")
    else()
        message(STATUS "  [~] UltraClipboardHistory - built without a database: no history is kept")
    endif()
endif()

# ===== BUILD ULTRAMESSAGE LIBRARY (Phase 1: channel + journal) =====
# The per-user message channel (Masterfile_modules.md §12): broker, local
# socket / named pipe transport, subscriptions, recorded delivery, request /
# reply and the journal on UltraDatabase. UI-free like UltraDatabase and
# UltraVault, so tools and the test suite link it headless; an UltraCanvas
# application installs its UI dispatcher through
# include/UltraMessage/UltraMessageUltraCanvas.h (header-only).
option(ULTRACANVAS_ENABLE_ULTRAMESSAGE "Build the UltraMessage message-channel library" ON)
if(ULTRACANVAS_ENABLE_ULTRAMESSAGE AND TARGET UltraDatabase)
    find_package(Threads REQUIRED)
    set(ULTRAMESSAGE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraMessage/UltraMessageCodec.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraMessage/UltraMessageSchemas.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraMessage/UltraMessageTransport.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraMessage/UltraMessageJournal.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraMessage/UltraMessageBroker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraMessage/UltraMessageEndpoint.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraMessage/UltraMessageHelpers.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraMessage/UltraMessageAdapters.cpp
    )
    # Phase 2 feed adapters (§9). The freedesktop notification adapter mirrors
    # org.freedesktop.Notifications toasts into the feed over GDBus; it is
    # built wherever gio-2.0 is available (Linux, the BSDs) and skipped
    # elsewhere, in which case the broker simply lists no adapters.
    set(_um_gio_found FALSE)
    if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
        pkg_check_modules(UM_GIO QUIET gio-2.0)
        if(UM_GIO_FOUND)
            set(_um_gio_found TRUE)
            list(APPEND ULTRAMESSAGE_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraMessage/UltraMessageFreedesktopNotifications.cpp
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/Linux/UltraMessage/UltraMessageFreedesktopPresenter.cpp)
        endif()
    endif()
    # The Windows notification listener adapter reads the Action Center
    # through WinRT (C++/WinRT projection headers: the MSYS2 `cppwinrt`
    # package or the Windows SDK), and the presenter's toasts are shown
    # through it. Both are skipped where the headers are absent.
    set(_um_winrt_found FALSE)
    if(WIN32)
        # The presenter puts applications' notifications on screen as toasts
        # under their own AppUserModelID (UltraMessageWindowsToasts.cpp, with
        # C++/WinRT), else as tray balloons (Shell_NotifyIconW), which every
        # Windows build has.
        list(APPEND ULTRAMESSAGE_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraMessage/UltraMessageWindowsPresenter.cpp)
        include(CheckIncludeFileCXX)
        set(_um_saved_required_flags "${CMAKE_REQUIRED_FLAGS}")
        if(MSVC)
            set(CMAKE_REQUIRED_FLAGS "/std:c++20 /EHsc")
        else()
            set(CMAKE_REQUIRED_FLAGS "-std=c++20")
        endif()
        check_include_file_cxx("winrt/Windows.UI.Notifications.Management.h" UM_HAVE_CPPWINRT)
        set(CMAKE_REQUIRED_FLAGS "${_um_saved_required_flags}")
        if(UM_HAVE_CPPWINRT)
            set(_um_winrt_found TRUE)
            list(APPEND ULTRAMESSAGE_SOURCES
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraMessage/UltraMessageWindowsNotificationListener.cpp
                ${CMAKE_CURRENT_SOURCE_DIR}/OS/MSWindows/UltraMessage/UltraMessageWindowsToasts.cpp)
        endif()
    endif()
    # The macOS presenter puts applications' notifications in Notification
    # Center (UserNotifications), or shows them through osascript where the
    # broker runs outside an application bundle; every macOS build has it.
    set(_um_macos_presenter FALSE)
    if(APPLE AND NOT IOS)
        set(_um_macos_presenter TRUE)
        set(_um_macos_presenter_source
            ${CMAKE_CURRENT_SOURCE_DIR}/OS/MacOS/UltraMessage/UltraMessageMacOSPresenter.mm)
        list(APPEND ULTRAMESSAGE_SOURCES ${_um_macos_presenter_source})
        set_source_files_properties(${_um_macos_presenter_source}
            PROPERTIES LANGUAGE OBJCXX COMPILE_FLAGS "-x objective-c++ -fobjc-arc")
    endif()
    # UltraCanvasJSON lives in the core library. With a STATIC core, compile
    # it into this archive too so UltraMessage links without the widget layer
    # (a static-library duplicate the linker resolves to one copy); with a
    # SHARED core the archive is absorbed into libultracanvas, where the JSON
    # objects already are, so the DSO stays the single home of the symbols.
    # (The archive links no core either way: on a shared core it IS part of
    # the core, and an archive the core absorbs cannot depend on the core.)
    if(NOT ULTRACANVAS_BUILD_SHARED)
        list(APPEND ULTRAMESSAGE_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/core/DataFormats/UltraCanvasJSON.cpp)
    endif()
    # The archive is uc-message; UltraMessage is its home ("MODULE HOMES").
    add_library(uc-message STATIC ${ULTRAMESSAGE_SOURCES})
    set_target_properties(uc-message PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        OUTPUT_NAME "ultramessage")
    target_compile_features(uc-message PUBLIC cxx_std_20)
    target_include_directories(uc-message
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include/ultracanvas/include>)
    # uc-localisation: the reasons a person is shown for a bus that cannot be
    # hosted or joined go through Tr. By its archive name, as every module
    # archive names another ("MODULE HOMES"); UI-free, so the headless
    # programs on the bus (ultramsg) link nothing more for it.
    target_link_libraries(uc-message PUBLIC uc-database uc-localisation Threads::Threads)
    if(NOT ULTRACANVAS_BUILD_SHARED)
        target_link_libraries(uc-message PRIVATE uc-yyjson)
    endif()
    target_compile_definitions(uc-message PUBLIC ULTRACANVAS_HAS_ULTRAMESSAGE=1)
    if(WIN32)
        # advapi32: the toasts register their application for the user (HKCU).
        target_link_libraries(uc-message PUBLIC shell32 user32 advapi32)
    endif()
    if(_um_macos_presenter)
        target_link_libraries(uc-message PUBLIC "-framework Foundation" "-framework UserNotifications")
        target_compile_definitions(uc-message PUBLIC ULTRAMESSAGE_HAVE_MACOS_PRESENTER=1)
    endif()
    _ultracanvas_module_home(UltraMessage uc-message)
    if(_um_gio_found)
        # PUBLIC on purpose: the test suite drives the adapter over D-Bus
        # itself and takes gio and the switch from this target - so on a
        # shared core, where consumers link the core and not the archive,
        # the home carries gio as well.
        target_include_directories(uc-message PUBLIC ${UM_GIO_INCLUDE_DIRS})
        target_link_directories(uc-message PUBLIC ${UM_GIO_LIBRARY_DIRS})
        target_link_libraries(uc-message PUBLIC ${UM_GIO_LIBRARIES})
        target_compile_definitions(uc-message PUBLIC ULTRAMESSAGE_HAVE_GIO=1)
        if(ULTRACANVAS_BUILD_SHARED)
            target_link_directories(UltraMessage INTERFACE ${UM_GIO_LIBRARY_DIRS})
            target_link_libraries(UltraMessage INTERFACE ${UM_GIO_LIBRARIES})
        endif()
        message(STATUS "  [✓] UltraMessage - ENABLED (freedesktop notifications adapter and presenter via gio ${UM_GIO_VERSION})")
    elseif(_um_winrt_found)
        target_compile_definitions(uc-message PUBLIC ULTRAMESSAGE_HAVE_WINRT=1)
        if(MSVC)
            target_link_libraries(uc-message PUBLIC windowsapp)
        else()
            # C++/WinRT under GCC/Clang binds its imports by name: the WinRT
            # activation and string functions live in runtimeobject, COM in
            # ole32, BSTRs in oleaut32.
            target_link_libraries(uc-message PUBLIC runtimeobject ole32 oleaut32)
        endif()
        message(STATUS "  [✓] UltraMessage - ENABLED (Windows notification listener adapter and toast presenter via C++/WinRT)")
    elseif(WIN32)
        message(STATUS "  [✓] UltraMessage - ENABLED (balloon presenter; no C++/WinRT headers: no toasts, no notification listener)")
    elseif(_um_macos_presenter)
        message(STATUS "  [✓] UltraMessage - ENABLED (Notification Center presenter)")
    else()
        message(STATUS "  [✓] UltraMessage - ENABLED (no gio: no notification adapter)")
    endif()
elseif(ULTRACANVAS_ENABLE_ULTRAMESSAGE)
    message(STATUS "  [−] UltraMessage - DISABLED (needs UltraDatabase)")
else()
    message(STATUS "  [−] UltraMessage - DISABLED")
endif()

# ===== BUILD ULTRAMESSAGECENTER (the desktop message centre element) =====
# UltraCanvasMessageCenter (include/Plugins/UltraMessage/) is the feed's first
# UI consumer: one composite element built from catalogue elements on top of
# UltraMessage. It links both the widget library and the headless module, so
# it is its own target rather than part of either.
if(TARGET UltraMessage)
    add_library(UltraMessageCenter STATIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraMessage/UltraCanvasMessageCenter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraMessage/UltraCanvasNotificationToast.cpp)
    set_target_properties(UltraMessageCenter PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        OUTPUT_NAME "ultramessagecenter")
    target_compile_features(UltraMessageCenter PUBLIC cxx_std_20)
    target_include_directories(UltraMessageCenter
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include/ultracanvas/include>)
    target_link_libraries(UltraMessageCenter PUBLIC ${ULTRACANVAS_LIB_NAME} UltraMessage)
    target_compile_definitions(UltraMessageCenter PUBLIC ULTRACANVAS_HAS_MESSAGECENTER=1)
    message(STATUS "  [✓] UltraMessageCenter - ENABLED")
endif()

# ===== BUILD ULTRARTC (WebRTC peers, data channels, calls) =====
# UI-free. The engine is libdatachannel, vendored with libjuice, usrsctp,
# libsrtp and plog under third_party/libdatachannel (VENDORED.md there) and
# linked privately into the archive: no engine type reaches a public header.
# Its DTLS runs on OpenSSL; without OpenSSL the module builds from
# UltraRTCStub.cpp and every call answers Unsupported.
option(ULTRACANVAS_ENABLE_ULTRARTC "Build the UltraRTC real-time communication library" ON)
if(ULTRACANVAS_ENABLE_ULTRARTC)
    if(NOT TARGET OpenSSL::SSL)
        find_package(OpenSSL QUIET)
    endif()
    set(_ultrartc_engine FALSE)
    if(TARGET OpenSSL::SSL AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libdatachannel/CMakeLists.txt")
        # The engine's own switches, set before it reads them. Static,
        # position-independent (it ends up inside the shared core), no
        # examples, tests or WebSocket client (UltraNet carries signalling).
        set(NO_EXAMPLES ON CACHE BOOL "" FORCE)
        set(NO_TESTS ON CACHE BOOL "" FORCE)
        set(NO_WEBSOCKET ON CACHE BOOL "" FORCE)
        set(LIBSRTP_TEST_APPS OFF CACHE BOOL "" FORCE)
        set(ENABLE_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
        set(WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
        set(USE_GNUTLS OFF CACHE BOOL "" FORCE)
        set(USE_MBEDTLS OFF CACHE BOOL "" FORCE)
        set(USE_NICE OFF CACHE BOOL "" FORCE)
        set(PREFER_SYSTEM_LIB OFF CACHE BOOL "" FORCE)
        set(_ultrartc_saved_pic "${CMAKE_POSITION_INDEPENDENT_CODE}")
        set(CMAKE_POSITION_INDEPENDENT_CODE ON)
        # Its option(BUILD_SHARED_LIBS ... ON) would otherwise put ON in the
        # cache for the whole project: every later add_library() without a
        # type turned shared, and Corrosion linked the Vectorizer's vtracer_c
        # DLL instead of its archive. A plain variable here (CMP0077) keeps
        # the cache untouched; what the user set stays as it was.
        if(NOT DEFINED BUILD_SHARED_LIBS)
            set(BUILD_SHARED_LIBS OFF)
            set(_ultrartc_unset_shared TRUE)
        endif()
        add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/third_party/libdatachannel
                         ${CMAKE_CURRENT_BINARY_DIR}/third_party/libdatachannel EXCLUDE_FROM_ALL)
        if(_ultrartc_unset_shared)
            unset(BUILD_SHARED_LIBS)
            unset(_ultrartc_unset_shared)
        endif()
        set(CMAKE_POSITION_INDEPENDENT_CODE "${_ultrartc_saved_pic}")
        if(TARGET datachannel-static)
            set(_ultrartc_engine TRUE)
        endif()
    endif()

    # The archive is uc-rtc; UltraRTC is its home ("MODULE HOMES").
    if(_ultrartc_engine)
        # Call audio is Opus (raw libopus; the Ogg Opus file codecs elsewhere
        # use libopusenc / opusfile on top of it); call video is VP8 through
        # FFmpeg's libavcodec (VideoFX's dependency), with our own RTP
        # payload handlers. The device glue (UltraRTCAudioDevices.cpp,
        # UltraRTCVideoDevices.cpp) is compiled into the core library, next
        # to the recorders and player it uses.
        add_library(uc-rtc STATIC
            ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraRTC/UltraRTCEngine.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraRTC/UltraRTCOpus.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraRTC/UltraRTCVideoCodec.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraRTC/UltraRTCVp8Rtp.cpp)
        target_link_libraries(uc-rtc PRIVATE datachannel-static)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(UC_RTC_OPUS opus)
        endif()
        if(UC_RTC_OPUS_FOUND)
            target_compile_definitions(uc-rtc PRIVATE ULTRARTC_HAVE_OPUS=1)
            target_include_directories(uc-rtc PRIVATE ${UC_RTC_OPUS_INCLUDE_DIRS})
            target_link_directories(uc-rtc PUBLIC ${UC_RTC_OPUS_LIBRARY_DIRS})
            target_link_libraries(uc-rtc PUBLIC ${UC_RTC_OPUS_LIBRARIES})
        endif()
        if(PkgConfig_FOUND)
            pkg_check_modules(UC_RTC_FFMPEG libavcodec>=58.134 libavutil>=56.70 libswscale>=5.9)
        endif()
        if(UC_RTC_FFMPEG_FOUND)
            target_compile_definitions(uc-rtc PRIVATE ULTRARTC_HAVE_FFMPEG=1)
            target_include_directories(uc-rtc PRIVATE ${UC_RTC_FFMPEG_INCLUDE_DIRS})
            target_link_directories(uc-rtc PUBLIC ${UC_RTC_FFMPEG_LIBRARY_DIRS})
            target_link_libraries(uc-rtc PUBLIC ${UC_RTC_FFMPEG_LIBRARIES})
        endif()
    else()
        add_library(uc-rtc STATIC ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraRTC/UltraRTCStub.cpp)
    endif()
    set_target_properties(uc-rtc PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        OUTPUT_NAME "ultrartc")
    target_compile_features(uc-rtc PUBLIC cxx_std_20)
    target_include_directories(uc-rtc
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include/ultracanvas/include>)
    target_link_libraries(uc-rtc PUBLIC Threads::Threads)
    target_compile_definitions(uc-rtc PUBLIC ULTRACANVAS_HAS_ULTRARTC=1)
    _ultracanvas_module_home(UltraRTC uc-rtc)
    if(NOT ULTRACANVAS_BUILD_SHARED)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC UltraRTC)
        # The engine calls back into the device glue compiled into the core
        # (UltraRtcInternal::OpenCamera, OpenMicrophone, OpenSpeaker): a cycle
        # between two static archives. Declared, so CMake repeats them on the
        # link line; without it GNU ld's single pass left those three
        # undefined in ChatCube and chatcube-peer, the executables that link
        # UltraRTC, in every static build (CI builds shared and never saw it).
        target_link_libraries(uc-rtc PRIVATE ${ULTRACANVAS_LIB_NAME})
    endif()
    if(_ultrartc_engine)
        if(UC_RTC_OPUS_FOUND)
            set(_ultrartc_audio "Opus ${UC_RTC_OPUS_VERSION}")
        else()
            set(_ultrartc_audio "no Opus (pkg-config opus): audio off")
        endif()
        if(UC_RTC_FFMPEG_FOUND)
            set(_ultrartc_video "VP8 via libavcodec ${UC_RTC_FFMPEG_libavcodec_VERSION}")
        else()
            set(_ultrartc_video "no FFmpeg (libavcodec, libswscale): video off")
        endif()
        message(STATUS "  [✓] UltraRTC - ENABLED (libdatachannel, OpenSSL ${OPENSSL_VERSION}, ${_ultrartc_audio}, ${_ultrartc_video})")
    else()
        message(STATUS "  [✓] UltraRTC - ENABLED without an engine (no OpenSSL): every call answers Unsupported")
    endif()
else()
    message(STATUS "  [−] UltraRTC - DISABLED")
endif()

# ===== BUILD ULTRAIM (instant-messaging framework) =====
# UI-free: the provider registry, the event bus with its injected dispatcher
# and the loader of provider modules (Plugins/UltraIM/<name>/, which link the
# core like any library). Docs/Research/ChatCubeDirectPlan.md.
option(ULTRACANVAS_ENABLE_ULTRAIM "Build the UltraIM instant-messaging library" ON)
if(ULTRACANVAS_ENABLE_ULTRAIM)
    # The archive is uc-im; UltraIM is its home ("MODULE HOMES").
    add_library(uc-im STATIC
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraIM/UltraIMManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraIM/UltraIMSearch.cpp)
    set_target_properties(uc-im PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        OUTPUT_NAME "ultraim")
    target_compile_features(uc-im PUBLIC cxx_std_20)
    target_include_directories(uc-im
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include/ultracanvas/include>)
    target_link_libraries(uc-im PUBLIC uc-crypt Threads::Threads ${CMAKE_DL_LIBS})
    target_compile_definitions(uc-im PUBLIC ULTRACANVAS_HAS_ULTRAIM=1)
    _ultracanvas_module_home(UltraIM uc-im)
    if(NOT ULTRACANVAS_BUILD_SHARED)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC UltraIM)
    endif()
    message(STATUS "  [✓] UltraIM - ENABLED")
else()
    message(STATUS "  [−] UltraIM - DISABLED")
endif()

# Every module archive is defined by now: fold them into a shared core, in one
# call and dependents first (see "MODULE HOMES"). A static core links each
# through its home instead. VirtualFS has no dependency on the others.
set(_ultracanvas_optional_archives "")
foreach(_archive uc-im uc-rtc)
    if(TARGET ${_archive})
        list(APPEND _ultracanvas_optional_archives ${_archive})
    endif()
endforeach()
_ultracanvas_absorb_modules(
    uc-net uc-win ${_ultracanvas_optional_archives} uc-message uc-networkmonitor
    uc-database uc-vault uc-crypt uc-localisation uc-audiofx VirtualFS)

# ===== EVERY MODULE ARCHIVE LINKS ON ITS OWN (STATIC CORE) =====
# With a STATIC core, a module's public name resolves to its archive alone, so
# that archive has to carry its own dependencies. Nothing in an ordinary build
# says whether it does: every application links several archives at once, and a
# symbol one archive forgot to ask for is handed to it by another, or by the
# core, off the same link line. The gap shows only in a program whose line is
# short enough to miss it.
#
# ultradbadmin-relay was that program. uc-net had never named the
# UltraCanvasTextUtils archive whose Trim() and Base64Encode() its UltraNetMime
# objects call, and the relay - UltraDatabase, UltraVault, UltraNet,
# UltraCrypt, no window, no core - failed to link with "undefined reference to
# UltraCanvas::Trim" the day its OpenID Connect sign-in was switched on
# (#1265). Nothing in the tree would have caught it; a clean build did, months
# later.
#
# One probe program per archive does catch it: an empty main, the archive
# forced in WHOLE, and nothing else of UltraCanvas on the line. Whole matters -
# a plain link pulls only the objects whose symbols the program needs, which
# for an empty main is none at all, and would prove nothing. Forced in whole,
# every object's undefined symbols must resolve from that archive's own
# declared dependencies, which is the property the relay needed.
#
# A SHARED core is deliberately different and gets no probes: there every
# archive is absorbed into libultracanvas, a module's public name resolves to
# that one DSO, and an archive is allowed to leave its shared home to supply
# what it uses - uc-message, for instance, compiles UltraCanvasJSON in only for
# a static core, precisely so the DSO stays the single home of those symbols.
# Probing an archive on its own there would report that arrangement as a fault.
#
# Build them all with the ultracanvas-module-link-probes target; CI does, in
# the static row of the Element modules workflow. They are EXCLUDE_FROM_ALL,
# so an ordinary build does not pay for them.
if(NOT ULTRACANVAS_BUILD_SHARED AND NOT CMAKE_VERSION VERSION_LESS 3.24)
    set(_uc_probe_source ${CMAKE_CURRENT_BINARY_DIR}/ultracanvas-module-link-probe.cpp)
    file(WRITE ${_uc_probe_source}
        "// Generated by UltraCanvas/CMakeLists.txt - see \"EVERY MODULE ARCHIVE\n"
        "// LINKS ON ITS OWN\". The program does nothing: the link is the test.\n"
        "int main() { return 0; }\n")
    add_custom_target(ultracanvas-module-link-probes)
    function(_ultracanvas_module_link_probe archive)
        if(NOT TARGET ${archive})
            return()
        endif()
        get_target_property(_type ${archive} TYPE)
        if(NOT _type STREQUAL "STATIC_LIBRARY")
            return()
        endif()
        # An archive that says it depends on the core is not standalone and
        # cannot be probed. uc-rtc is the one such case, and it is deliberate:
        # its engine calls the device glue compiled into the core
        # (UltraRtcInternal::OpenCamera, OpenMicrophone, OpenSpeaker -
        # undefined in libultrartc.a, defined in the core), a cycle declared
        # above so GNU ld's single pass resolves it. Probing it would report
        # those three for ever, which is not news.
        get_target_property(_archive_links ${archive} LINK_LIBRARIES)
        if(_archive_links AND ${ULTRACANVAS_LIB_NAME} IN_LIST _archive_links)
            message(STATUS "    ${archive} depends on the core: no link probe")
            return()
        endif()
        set(_probe uc-link-probe-${archive})
        add_executable(${_probe} EXCLUDE_FROM_ALL ${_uc_probe_source})
        target_compile_features(${_probe} PRIVATE cxx_std_20)
        # Named ONCE, and whole. The reference carries the archive's own
        # declared dependencies with it, so naming it a second time plainly
        # would only put its objects on the line twice - which under
        # --whole-archive is "multiple definition", not a missing symbol.
        target_link_libraries(${_probe} PRIVATE
            "$<LINK_LIBRARY:WHOLE_ARCHIVE,${archive}>")
        # A sibling archive's own dependencies can name this one again; whole
        # wins, as it does for the shared core (see "MODULE HOMES").
        set_property(TARGET ${_probe} PROPERTY
            "LINK_LIBRARY_OVERRIDE_${archive}" WHOLE_ARCHIVE)
        set_target_properties(${_probe} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/link-probes)
        add_dependencies(ultracanvas-module-link-probes ${_probe})
    endfunction()

    # Every archive the core absorbs, and the two text-utility archives -
    # which are what uc-net was missing.
    foreach(_archive uc-net uc-win uc-im uc-rtc uc-message uc-networkmonitor
                     uc-database uc-vault uc-crypt uc-localisation uc-audiofx VirtualFS
                     UltraCanvasTextUtils UltraCanvasBase32)
        _ultracanvas_module_link_probe(${_archive})
    endforeach()
    message(STATUS "  Module archive link probes - target: ultracanvas-module-link-probes")
endif()

# ===== ULTRAIM PROVIDER: CHATCUBE DIRECT =====
# The ULTRA OS native messenger as an UltraIM provider module
# (Plugins/UltraIM/direct/, Docs/Research/ChatCubeDirectPlan.md). Its code is
# an archive so the tests can link it directly; the module is that archive
# plus the UltraIM_PluginInit entry point, loaded from <build>/Plugins/UltraIM.
if(TARGET UltraIM AND TARGET UltraRTC AND TARGET UltraNet AND TARGET UltraDatabase AND TARGET UltraVault)
    set(_ultraim_direct_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/direct)
    add_library(UltraIMDirectCore STATIC
        ${_ultraim_direct_dir}/DirectAccount.cpp
        ${_ultraim_direct_dir}/DirectCloudFiles.cpp
        ${_ultraim_direct_dir}/DirectCrypto.cpp
        ${_ultraim_direct_dir}/DirectDevices.cpp
        ${_ultraim_direct_dir}/DirectLinking.cpp
        ${_ultraim_direct_dir}/DirectLinkDevices.cpp
        ${_ultraim_direct_dir}/DirectDevicesOut.cpp
        ${_ultraim_direct_dir}/DirectSpareKey.cpp
        ${_ultraim_direct_dir}/DirectHistory.cpp
        ${_ultraim_direct_dir}/DirectOwnHistory.cpp
        ${_ultraim_direct_dir}/DirectOwnFiles.cpp
        ${_ultraim_direct_dir}/DirectOwnState.cpp
        ${_ultraim_direct_dir}/DirectSpareDevices.cpp
        ${_ultraim_direct_dir}/DirectWordList.cpp
        ${_ultraim_direct_dir}/DirectFileSeal.cpp
        ${_ultraim_direct_dir}/DirectGroups.cpp
        ${_ultraim_direct_dir}/DirectKeys.cpp
        ${_ultraim_direct_dir}/DirectOwnDevices.cpp
        ${_ultraim_direct_dir}/DirectPeerDevices.cpp
        ${_ultraim_direct_dir}/DirectPeople.cpp
        ${_ultraim_direct_dir}/DirectRatchet.cpp
        ${_ultraim_direct_dir}/DirectRoster.cpp
        ${_ultraim_direct_dir}/DirectSessions.cpp
        ${_ultraim_direct_dir}/DirectStore.cpp
        ${_ultraim_direct_dir}/DirectRelayClient.cpp
        ${_ultraim_direct_dir}/DirectCalls.cpp
        ${_ultraim_direct_dir}/DirectLan.cpp
        ${_ultraim_direct_dir}/DirectLargeFiles.cpp
        ${_ultraim_direct_dir}/DirectLinks.cpp
        ${_ultraim_direct_dir}/DirectPuzzle.cpp
        ${_ultraim_direct_dir}/DirectProvider.cpp)
    set_target_properties(UltraIMDirectCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMDirectCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMDirectCore PUBLIC ${_ultraim_direct_dir})
    target_link_libraries(UltraIMDirectCore PUBLIC
        ${ULTRACANVAS_LIB_NAME} UltraIM UltraRTC UltraNet UltraDatabase UltraVault UltraCrypt)

    add_library(UltraIMDirectPlugin MODULE ${_ultraim_direct_dir}/DirectModule.cpp)
    set_target_properties(UltraIMDirectPlugin PROPERTIES
        OUTPUT_NAME "ultraim_direct"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMDirectPlugin PRIVATE UltraIMDirectCore)
    message(STATUS "  [✓] UltraIM provider ChatCube Direct - ENABLED")
else()
    message(STATUS "  [−] UltraIM provider ChatCube Direct - DISABLED (needs UltraIM, UltraRTC, UltraNet, UltraDatabase, UltraVault)")
endif()

# ----- UltraIM provider: Matrix ------------------------------------------------
# The Matrix client-server API (Plugins/UltraIM/matrix/): password sign-in,
# /sync, direct chats and groups, receipts, typing, edits, redactions. Like
# Direct, an archive the tests link, and the module loaded from
# <build>/Plugins/UltraIM.
#
# End-to-end encryption (Olm / Megolm) is vodozemac, Matrix's audited Rust
# implementation, behind a C ABI shim (matrix/olm-c, built with Corrosion like
# the Vectorizer plugin). Without cargo the provider still builds and reads
# and writes unencrypted rooms; encrypted ones then say they cannot be read.
option(ULTRAIM_MATRIX_E2EE "Matrix provider: end-to-end encryption through vodozemac (requires cargo)" ON)
if(TARGET UltraIM AND TARGET UltraNet AND TARGET UltraVault AND TARGET UltraCrypt)
    set(_ultraim_matrix_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/matrix)
    add_library(UltraIMMatrixCore STATIC
        ${_ultraim_matrix_dir}/MatrixHttp.cpp
        ${_ultraim_matrix_dir}/MatrixOlm.cpp
        ${_ultraim_matrix_dir}/MatrixCrypto.cpp
        ${_ultraim_matrix_dir}/MatrixProvider.cpp)
    set_target_properties(UltraIMMatrixCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMMatrixCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMMatrixCore PUBLIC ${_ultraim_matrix_dir})
    target_link_libraries(UltraIMMatrixCore PUBLIC ${ULTRACANVAS_LIB_NAME} UltraIM UltraNet UltraVault UltraCrypt)

    set(_ultraim_matrix_e2ee "no (ULTRAIM_MATRIX_E2EE is OFF)")
    if(ULTRAIM_MATRIX_E2EE AND ULTRACANVAS_PLATFORM STREQUAL "WASM")
        set(_ultraim_matrix_e2ee "no (not in a WebAssembly build)")
    elseif(ULTRAIM_MATRIX_E2EE)
        find_program(CARGO_EXECUTABLE cargo)
        include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/UltraCanvasRust.cmake)
        ultracanvas_find_rust_toolchain(_uc_rust_ok _uc_rust_why)
        if(NOT CARGO_EXECUTABLE)
            set(_ultraim_matrix_e2ee "no (cargo not found; install via https://rustup.rs/)")
        elseif(NOT _uc_rust_ok)
            set(_ultraim_matrix_e2ee "no (no native Windows Rust toolchain)")
            message(STATUS "  Matrix end-to-end encryption needs a native Windows Rust toolchain. ${_uc_rust_why}")
        else()
            ultracanvas_fetch_corrosion()
            corrosion_import_crate(
                MANIFEST_PATH ${_ultraim_matrix_dir}/olm-c/Cargo.toml
                PROFILE       release
                CRATES        ultraim_olm)
            target_include_directories(UltraIMMatrixCore PRIVATE ${_ultraim_matrix_dir}/olm-c/include)
            target_compile_definitions(UltraIMMatrixCore PRIVATE ULTRAIM_HAVE_OLM=1)
            target_link_libraries(UltraIMMatrixCore PUBLIC ultraim_olm)
            # What Rust's std needs from the system, named here because
            # Corrosion's list can come through empty (see Plugins/Vectorizer).
            if(WIN32)
                target_link_libraries(UltraIMMatrixCore PUBLIC ntdll userenv ws2_32 dbghelp bcrypt)
            elseif(UNIX AND NOT APPLE)
                target_link_libraries(UltraIMMatrixCore PUBLIC pthread dl m)
            endif()
            set(_ultraim_matrix_e2ee "yes (vodozemac)")
        endif()
    endif()

    add_library(UltraIMMatrixPlugin MODULE ${_ultraim_matrix_dir}/MatrixModule.cpp)
    set_target_properties(UltraIMMatrixPlugin PROPERTIES
        OUTPUT_NAME "ultraim_matrix"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMMatrixPlugin PRIVATE UltraIMMatrixCore)
    message(STATUS "  [✓] UltraIM provider Matrix - ENABLED (end-to-end encryption: ${_ultraim_matrix_e2ee})")
else()
    message(STATUS "  [−] UltraIM provider Matrix - DISABLED (needs UltraIM, UltraNet, UltraVault, UltraCrypt)")
endif()

# ----- UltraIM provider: Mastodon ----------------------------------------------
# The direct messages of a Mastodon server over its REST API
# (Plugins/UltraIM/mastodon/): browser sign-in (OAuth), conversations polled,
# pictures, videos and sound, replies, edits, deletes. An archive the tests
# link, and the module loaded from <build>/Plugins/UltraIM.
if(TARGET UltraIM AND TARGET UltraNet AND TARGET UltraVault AND TARGET UltraCrypt)
    set(_ultraim_mastodon_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/mastodon)
    add_library(UltraIMMastodonCore STATIC ${_ultraim_mastodon_dir}/MastodonProvider.cpp)
    set_target_properties(UltraIMMastodonCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMMastodonCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMMastodonCore PUBLIC ${_ultraim_mastodon_dir})
    target_link_libraries(UltraIMMastodonCore PUBLIC ${ULTRACANVAS_LIB_NAME} UltraIM UltraNet UltraVault UltraCrypt)

    add_library(UltraIMMastodonPlugin MODULE ${_ultraim_mastodon_dir}/MastodonModule.cpp)
    set_target_properties(UltraIMMastodonPlugin PROPERTIES
        OUTPUT_NAME "ultraim_mastodon"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMMastodonPlugin PRIVATE UltraIMMastodonCore)
    message(STATUS "  [✓] UltraIM provider Mastodon - ENABLED")
else()
    message(STATUS "  [−] UltraIM provider Mastodon - DISABLED (needs UltraIM, UltraNet, UltraVault, UltraCrypt)")
endif()

# ----- UltraIM provider: Mattermost ----------------------------------------------------
# The channels and direct messages of a Mattermost server over its REST API
# (Plugins/UltraIM/mattermost/): password (with an MFA code) or a personal
# access token, channels and DMs polled, threads as replies, files, edits,
# deletes. An archive the tests link, and the module loaded from
# <build>/Plugins/UltraIM.
set(_ultraim_mattermost_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/mattermost)
if(TARGET UltraIM AND TARGET UltraNet AND TARGET UltraVault AND TARGET UltraCrypt
   AND EXISTS ${_ultraim_mattermost_dir}/MattermostModule.cpp)
    add_library(UltraIMMattermostCore STATIC ${_ultraim_mattermost_dir}/MattermostProvider.cpp)
    set_target_properties(UltraIMMattermostCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMMattermostCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMMattermostCore PUBLIC ${_ultraim_mattermost_dir})
    target_link_libraries(UltraIMMattermostCore PUBLIC ${ULTRACANVAS_LIB_NAME} UltraIM UltraNet UltraVault UltraCrypt)

    add_library(UltraIMMattermostPlugin MODULE ${_ultraim_mattermost_dir}/MattermostModule.cpp)
    set_target_properties(UltraIMMattermostPlugin PROPERTIES
        OUTPUT_NAME "ultraim_mattermost"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMMattermostPlugin PRIVATE UltraIMMattermostCore)
    message(STATUS "  [✓] UltraIM provider Mattermost - ENABLED")
else()
    message(STATUS "  [−] UltraIM provider Mattermost - DISABLED (needs UltraIM, UltraNet, UltraVault, UltraCrypt)")
endif()

# ----- UltraIM provider: Zulip ---------------------------------------------------------
# The streams and direct messages of a Zulip server over its REST API
# (Plugins/UltraIM/zulip/): password or API key, the event queue for news,
# streams by topic, direct and group messages, uploads, edits, deletes. An
# archive the tests link, and the module loaded from <build>/Plugins/UltraIM.
set(_ultraim_zulip_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/zulip)
if(TARGET UltraIM AND TARGET UltraNet AND TARGET UltraVault AND TARGET UltraCrypt
   AND EXISTS ${_ultraim_zulip_dir}/ZulipModule.cpp)
    add_library(UltraIMZulipCore STATIC ${_ultraim_zulip_dir}/ZulipProvider.cpp)
    set_target_properties(UltraIMZulipCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMZulipCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMZulipCore PUBLIC ${_ultraim_zulip_dir})
    target_link_libraries(UltraIMZulipCore PUBLIC ${ULTRACANVAS_LIB_NAME} UltraIM UltraNet UltraVault UltraCrypt)

    add_library(UltraIMZulipPlugin MODULE ${_ultraim_zulip_dir}/ZulipModule.cpp)
    set_target_properties(UltraIMZulipPlugin PROPERTIES
        OUTPUT_NAME "ultraim_zulip"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMZulipPlugin PRIVATE UltraIMZulipCore)
    message(STATUS "  [✓] UltraIM provider Zulip - ENABLED")
else()
    message(STATUS "  [−] UltraIM provider Zulip - DISABLED (needs UltraIM, UltraNet, UltraVault, UltraCrypt)")
endif()

# ----- UltraIM provider: Signal ------------------------------------------------
# Signal through signal-cli's JSON-RPC daemon (Plugins/UltraIM/signal/): this
# device linked to the phone's Signal account by a QR code, direct messages
# and groups, attachments, replies, edits, deletes. signal-cli (GPL-3.0, a
# separate program on Signal's own libsignal) is not linked: the provider
# talks HTTP to a daemon the user runs, or starts one it finds. An archive the
# tests link, and the module loaded from <build>/Plugins/UltraIM.
set(_ultraim_signal_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/signal)
if(TARGET UltraIM AND TARGET UltraNet AND TARGET UltraVault AND TARGET UltraCrypt
   AND EXISTS ${_ultraim_signal_dir}/SignalModule.cpp)
    file(GLOB _ultraim_signal_sources ${_ultraim_signal_dir}/Signal*.cpp)
    list(REMOVE_ITEM _ultraim_signal_sources ${_ultraim_signal_dir}/SignalModule.cpp)
    add_library(UltraIMSignalCore STATIC ${_ultraim_signal_sources})
    set_target_properties(UltraIMSignalCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMSignalCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMSignalCore PUBLIC ${_ultraim_signal_dir})
    target_link_libraries(UltraIMSignalCore PUBLIC ${ULTRACANVAS_LIB_NAME} UltraIM UltraNet UltraVault UltraCrypt)

    add_library(UltraIMSignalPlugin MODULE ${_ultraim_signal_dir}/SignalModule.cpp)
    set_target_properties(UltraIMSignalPlugin PROPERTIES
        OUTPUT_NAME "ultraim_signal"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMSignalPlugin PRIVATE UltraIMSignalCore)
    message(STATUS "  [✓] UltraIM provider Signal - ENABLED (needs signal-cli at run time)")
else()
    message(STATUS "  [−] UltraIM provider Signal - DISABLED (needs UltraIM, UltraNet, UltraVault, UltraCrypt)")
endif()

# ----- UltraIM provider: XMPP --------------------------------------------------
# XMPP (Jabber) over TCP (STARTTLS / direct TLS) or WebSocket (RFC 7395) through
# UltraNet (Plugins/UltraIM/xmpp/): the server found from the address's domain (SRV, XEP-0156), SCRAM sign-in, the
# roster, chats, group rooms (MUC), history (MAM), receipts and markers,
# typing, corrections, retractions, replies, HTTP upload. Stanzas parsed with
# tinyxml2 (the core's own dependency). An archive the tests link, and the
# module loaded from <build>/Plugins/UltraIM.
set(_ultraim_xmpp_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/xmpp)
if(TARGET UltraIM AND TARGET UltraNet AND TARGET UltraVault AND TARGET UltraCrypt
   AND EXISTS ${_ultraim_xmpp_dir}/XmppModule.cpp)
    file(GLOB _ultraim_xmpp_sources ${_ultraim_xmpp_dir}/Xmpp*.cpp)
    list(REMOVE_ITEM _ultraim_xmpp_sources ${_ultraim_xmpp_dir}/XmppModule.cpp)
    add_library(UltraIMXmppCore STATIC ${_ultraim_xmpp_sources})
    set_target_properties(UltraIMXmppCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMXmppCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMXmppCore PUBLIC ${_ultraim_xmpp_dir} PRIVATE ${TINYXML2_INCLUDE_DIRS})
    target_link_libraries(UltraIMXmppCore PUBLIC ${ULTRACANVAS_LIB_NAME} UltraIM UltraNet UltraVault UltraCrypt
                          PRIVATE ${TINYXML2_LIBRARIES})
    target_link_directories(UltraIMXmppCore PRIVATE ${TINYXML2_LIBRARY_DIRS})

    add_library(UltraIMXmppPlugin MODULE ${_ultraim_xmpp_dir}/XmppModule.cpp)
    set_target_properties(UltraIMXmppPlugin PROPERTIES
        OUTPUT_NAME "ultraim_xmpp"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMXmppPlugin PRIVATE UltraIMXmppCore)
    message(STATUS "  [✓] UltraIM provider XMPP - ENABLED")
else()
    message(STATUS "  [−] UltraIM provider XMPP - DISABLED (needs UltraIM, UltraNet, UltraVault, UltraCrypt)")
endif()

# ----- UltraIM provider: IRC ---------------------------------------------------
# IRC with IRCv3 (Plugins/UltraIM/irc/): TLS on 6697 through UltraNet's TCP and
# TLS, SASL sign-in, channels as groups and private messages as chats,
# server-time, echo-message, chathistory where the server has it. An archive
# the tests link, and the module loaded from <build>/Plugins/UltraIM.
set(_ultraim_irc_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/irc)
if(TARGET UltraIM AND TARGET UltraNet AND TARGET UltraVault AND TARGET UltraCrypt
   AND EXISTS ${_ultraim_irc_dir}/IrcModule.cpp)
    file(GLOB _ultraim_irc_sources ${_ultraim_irc_dir}/Irc*.cpp)
    list(REMOVE_ITEM _ultraim_irc_sources ${_ultraim_irc_dir}/IrcModule.cpp)
    add_library(UltraIMIrcCore STATIC ${_ultraim_irc_sources})
    set_target_properties(UltraIMIrcCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMIrcCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMIrcCore PUBLIC ${_ultraim_irc_dir})
    target_link_libraries(UltraIMIrcCore PUBLIC ${ULTRACANVAS_LIB_NAME} UltraIM UltraNet UltraVault UltraCrypt)

    add_library(UltraIMIrcPlugin MODULE ${_ultraim_irc_dir}/IrcModule.cpp)
    set_target_properties(UltraIMIrcPlugin PROPERTIES
        OUTPUT_NAME "ultraim_irc"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMIrcPlugin PRIVATE UltraIMIrcCore)
    message(STATUS "  [✓] UltraIM provider IRC - ENABLED")
else()
    message(STATUS "  [−] UltraIM provider IRC - DISABLED (needs UltraIM, UltraNet, UltraVault, UltraCrypt)")
endif()

# ----- UltraIM provider: Telegram ----------------------------------------------
# On TDLib through its JSON interface (Plugins/UltraIM/telegram/), loaded at
# run time: nothing of TDLib is linked, so the provider builds everywhere and
# signs in wherever a libtdjson is found (next to the plugins in tdlib/, or
# ULTRAIM_TDJSON_PATH, or the system's). The one in tdlib/ is fetched at
# configure time from the pinned tdjson wheel (cmake/UltraCanvasTdlib.cmake;
# ULTRAIM_FETCH_TDLIB, ULTRAIM_TDJSON_FILE), so a build ships with it where
# a prebuilt one exists. The application's API credentials from
# my.telegram.org can be built in; otherwise the relay hands them out
# (ChatCube), or the user gives them. TDLib's networking is its own: the
# provider hands it the proxy the applications share (UltraNet_ResolveTunnelProxy).
# Not in WebAssembly: there is no libtdjson to load there, and no loadable
# provider module either.
set(ULTRAIM_TELEGRAM_API_ID "" CACHE STRING "Telegram API ID (my.telegram.org) built into the Telegram provider")
set(ULTRAIM_TELEGRAM_API_HASH "" CACHE STRING "Telegram API hash (my.telegram.org) built into the Telegram provider")
if(EMSCRIPTEN)
    message(STATUS "  [−] UltraIM provider Telegram - SKIPPED (WebAssembly: no run-time loading of TDLib)")
elseif(TARGET UltraIM AND TARGET UltraVault AND TARGET UltraCrypt)
    set(_ultraim_telegram_dir ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraIM/telegram)
    add_library(UltraIMTelegramCore STATIC
        ${_ultraim_telegram_dir}/TdJson.cpp
        ${_ultraim_telegram_dir}/TelegramRequests.cpp
        ${_ultraim_telegram_dir}/TelegramProvider.cpp)
    set_target_properties(UltraIMTelegramCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(UltraIMTelegramCore PUBLIC cxx_std_20)
    target_include_directories(UltraIMTelegramCore PUBLIC ${_ultraim_telegram_dir})
    target_link_libraries(UltraIMTelegramCore PUBLIC ${ULTRACANVAS_LIB_NAME} UltraIM UltraVault UltraCrypt)
    # UltraNet for the proxy setting alone (UltraNet_ResolveTunnelProxy): TDLib
    # connects by itself and has to be told which proxy the applications
    # share. Without UltraNet there is no such setting, and none is told.
    if(TARGET UltraNet)
        target_link_libraries(UltraIMTelegramCore PUBLIC UltraNet)
    endif()
    if(UNIX)
        target_link_libraries(UltraIMTelegramCore PUBLIC ${CMAKE_DL_LIBS} Threads::Threads)
    endif()
    set(_ultraim_telegram_keys "not built in")
    if(ULTRAIM_TELEGRAM_API_ID AND ULTRAIM_TELEGRAM_API_HASH)
        target_compile_definitions(UltraIMTelegramCore PRIVATE
            ULTRAIM_TELEGRAM_API_ID=${ULTRAIM_TELEGRAM_API_ID}
            ULTRAIM_TELEGRAM_API_HASH="${ULTRAIM_TELEGRAM_API_HASH}")
        set(_ultraim_telegram_keys "built in")
    endif()

    add_library(UltraIMTelegramPlugin MODULE ${_ultraim_telegram_dir}/TelegramModule.cpp)
    set_target_properties(UltraIMTelegramPlugin PROPERTIES
        OUTPUT_NAME "ultraim_telegram"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/UltraIM)
    target_link_libraries(UltraIMTelegramPlugin PRIVATE UltraIMTelegramCore)
    # The libtdjson the provider loads, into <build>/Plugins/UltraIM/tdlib.
    include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/UltraCanvasTdlib.cmake)
    message(STATUS "  [✓] UltraIM provider Telegram - ENABLED (TDLib loaded at run time: ${ULTRAIM_TDLIB_STATUS}; API credentials ${_ultraim_telegram_keys})")
else()
    message(STATUS "  [−] UltraIM provider Telegram - DISABLED (needs UltraIM, UltraVault, UltraCrypt)")
endif()

# ===== BUILD PLUGINS AS SEPARATE LIBRARIES =====
set(ULTRACANVAS_PLUGIN_TARGETS "")
set(ULTRACANVAS_PLUGIN_INCLUDE_DIRS "")

# CDR Plugin
if(ULTRACANVAS_PLUGIN_CDR)
    set(ULTRACANVAS_CDR_VENDORABLE FALSE)
    # pkg-config everywhere: Linux and macOS packages, and MSYS2's
    # (mingw-w64-clang-*-librevenge, -lcms2, -icu, -boost, -libcdr) on Windows.
    find_package(PkgConfig QUIET)
    if(APPLE)
        # Homebrew's ICU is keg-only: without its pkgconfig dir, libcdr's .pc
        # (which requires icu-i18n) and the ICU check below both fail, and the
        # plugin was silently disabled on every macOS build. (In CI's vcpkg
        # prefix ICU is in the prefix itself, which is already searched.)
        ultracanvas_macos_dep_prefix(icu4c CDR_ICU_HOMEBREW_PREFIX)
        if(CDR_ICU_HOMEBREW_PREFIX AND EXISTS "${CDR_ICU_HOMEBREW_PREFIX}/lib/pkgconfig")
            set(ENV{PKG_CONFIG_PATH} "${CDR_ICU_HOMEBREW_PREFIX}/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}")
        endif()
    endif()
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBCDR libcdr-0.1)
        pkg_check_modules(LIBREVENGE librevenge-0.0)
        # The patched libcdr in third_party/libcdr needs these instead of a
        # system libcdr (see Plugins/Vector/CDR/CMakeLists.txt).
        pkg_check_modules(CDR_DEP_LCMS2 lcms2)
        pkg_check_modules(CDR_DEP_ICU icu-uc icu-i18n)
        find_path(CDR_DEP_BOOST boost/optional.hpp
                  HINTS "${ULTRACANVAS_MACOS_DEPS_PREFIX}/include" "$ENV{HOMEBREW_PREFIX}/include" /opt/homebrew/include /usr/local/include)
        if(CDR_DEP_LCMS2_FOUND AND CDR_DEP_ICU_FOUND AND CDR_DEP_BOOST)
            set(ULTRACANVAS_CDR_VENDORABLE TRUE)
        endif()
    else()
        set(LIBCDR_FOUND FALSE)
        set(LIBREVENGE_FOUND FALSE)
    endif()

    if((LIBCDR_FOUND OR ULTRACANVAS_CDR_VENDORABLE) AND LIBREVENGE_FOUND)
        add_subdirectory(Plugins/Vector/CDR)
        if(ULTRACANVAS_CDR_PLUGIN_FOUND)
            list(APPEND ULTRACANVAS_PLUGIN_TARGETS ${ULTRACANVAS_CDR_PLUGIN_TARGET})
            list(APPEND ULTRACANVAS_PLUGIN_INCLUDE_DIRS ${ULTRACANVAS_CDR_PLUGIN_INCLUDE_DIR})
            message(STATUS "  [✓] CDR Plugin - ENABLED")
        endif()
    else()
        message(STATUS "  [✗] CDR Plugin - DISABLED (missing libcdr/librevenge)")
    endif()
else()
    message(STATUS "  [−] CDR Plugin - SKIPPED (disabled by option)")
endif()

# 3D Model Formats Plugin
if(ULTRACANVAS_PLUGIN_MODELS)
    add_subdirectory(Plugins/Models)
    if(ULTRACANVAS_MODELS_PLUGIN_FOUND)
        list(APPEND ULTRACANVAS_PLUGIN_TARGETS ${ULTRACANVAS_MODELS_PLUGIN_TARGET})
        list(APPEND ULTRACANVAS_PLUGIN_INCLUDE_DIRS ${ULTRACANVAS_MODELS_PLUGIN_INCLUDE_DIR})
        message(STATUS "  [✓] Models Plugin - ENABLED")
    endif()
else()
    message(STATUS "  [−] Models Plugin - SKIPPED (disabled by option)")
endif()

if(ULTRACANVAS_PLUGIN_XAR)
    add_subdirectory(Plugins/Vector/XAR)
    if(ULTRACANVAS_XAR_PLUGIN_FOUND)
        list(APPEND ULTRACANVAS_PLUGIN_TARGETS ${ULTRACANVAS_XAR_PLUGIN_TARGET})
        list(APPEND ULTRACANVAS_PLUGIN_INCLUDE_DIRS ${ULTRACANVAS_XAR_PLUGIN_INCLUDE_DIR})
        message(STATUS "  [✓] XAR Plugin - ENABLED")
    endif()
else()
    message(STATUS "  [−] XAR Plugin - SKIPPED (disabled by option)")
endif()

if(ULTRACANVAS_PLUGIN_EPS)
    add_subdirectory(Plugins/Vector/EPS)
    if(ULTRACANVAS_EPS_PLUGIN_FOUND)
        list(APPEND ULTRACANVAS_PLUGIN_TARGETS ${ULTRACANVAS_EPS_PLUGIN_TARGET})
        list(APPEND ULTRACANVAS_PLUGIN_INCLUDE_DIRS ${ULTRACANVAS_EPS_PLUGIN_INCLUDE_DIR})
        message(STATUS "  [✓] EPS Plugin - ENABLED")
    endif()
else()
    message(STATUS "  [−] EPS Plugin - SKIPPED (disabled by option)")
endif()

if(ULTRACANVAS_PLUGIN_VECTOR)
    add_subdirectory(Plugins/Vector)
    if(ULTRACANVAS_VECTOR_PLUGIN_FOUND)
        list(APPEND ULTRACANVAS_PLUGIN_TARGETS ${ULTRACANVAS_VECTOR_PLUGIN_TARGET})
        list(APPEND ULTRACANVAS_PLUGIN_INCLUDE_DIRS ${ULTRACANVAS_VECTOR_PLUGIN_INCLUDE_DIR})
        message(STATUS "  [✓] VECTOR Plugin - ENABLED")
    endif()
else()
    message(STATUS "  [−] VECTOR Plugin - SKIPPED (disabled by option)")
endif()

# PDF Plugin (MuPDF-backed)
# MuPDF ships as a static library on most distros and has no .pc file, so
# probe via find_path / find_library. On Windows the vcpkg port exposes the
# same names.
if(ULTRACANVAS_PLUGIN_PDF)
    find_path(MUPDF_INCLUDE_DIR mupdf/fitz.h)
    find_library(MUPDF_LIBRARY      NAMES mupdf libmupdf)
    find_library(MUPDF_THIRD_LIBRARY NAMES mupdf-third libmupdf-third)
    # Companion libs MuPDF statically depends on. Most distros bundle them
    # into libmupdf-third, but some (Ubuntu 24.04+) require explicit linkage.
    find_library(JBIG2DEC_LIBRARY    NAMES jbig2dec)
    find_library(OPENJP2_LIBRARY     NAMES openjp2)
    find_library(GUMBO_LIBRARY       NAMES gumbo)
    find_library(MUJS_LIBRARY        NAMES mujs)
    find_library(HARFBUZZ_LIB        NAMES harfbuzz)
    # MuPDF on MSYS2/MinGW is built against the system FreeType/JPEG/zlib
    # (USE_SYSTEM_LIBS), so these must be linked explicitly AFTER libmupdf.a.
    # Full paths from find_library (not "-lfreetype") avoid CMake de-duplicating
    # them back to their earlier, pre-mupdf position on the link line.
    find_library(FREETYPE_LIB NAMES freetype)
    find_library(JPEG_LIB     NAMES jpeg libjpeg)
    find_library(ZLIB_LIB     NAMES z zlib)

    # MUPDF_THIRD_LIBRARY is intentionally NOT required here: it is absent for
    # DLL/import-lib MuPDF builds (MSYS2/MinGW), where the third-party deps live
    # inside the DLL. It is still linked below when present (static Linux builds).
    if(MUPDF_INCLUDE_DIR AND MUPDF_LIBRARY)
        set(MUPDF_FOUND TRUE)
    else()
        set(MUPDF_FOUND FALSE)
        # A dependency the machine does not have disables its plugin; it does
        # not fail the build. MUPDF_FOUND was computed here and then ignored:
        # the sources, the include directory and ${MUPDF_LIBRARY} were wired
        # in regardless, so a machine without MuPDF stopped at configure time
        # with "MUPDF_LIBRARY ... NOTFOUND" and no way forward but installing
        # it. That is what made an upstream package disappearing (MSYS2
        # dropped mingw-w64-x86_64-mupdf on 2026-09-17) an unfixable build
        # outage rather than a build without PDF previews.
        #
        # Everything that uses the plugin is already guarded by
        # ULTRACANVAS_PLUGIN_PDF - UltraCanvasPDFView.cpp and
        # UltraCanvasPDF_MuPDF.cpp compile to nothing without it, and the
        # filer's PDF thumbnails fall back to the type glyph - so skipping it
        # here degrades cleanly.
        message(STATUS "  [✗] PDF Plugin - DISABLED (MuPDF not found; install "
                       "libmupdf-dev / <msys_prefix>-mupdf, or pass "
                       "-DULTRACANVAS_PLUGIN_PDF=OFF to ask for this)")
    endif()
endif()

if(ULTRACANVAS_PLUGIN_PDF AND MUPDF_FOUND)
    list(APPEND ULTRACANVAS_CORE_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/UltraCanvasPDF_MuPDF.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/UltraCanvasPDFVectorImport.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/UltraCanvasPDFView.cpp
    )
    # Rebuild the library source list since we just appended.
    target_sources(${ULTRACANVAS_LIB_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/UltraCanvasPDF_MuPDF.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/UltraCanvasPDFVectorImport.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/UltraCanvasPDFView.cpp
    )
    target_include_directories(${ULTRACANVAS_LIB_NAME} PRIVATE
        ${MUPDF_INCLUDE_DIR}
    )
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC
        ULTRACANVAS_PLUGIN_PDF=1
        ULTRACANVAS_PDF_MUPDF=1
    )
    # Linking the static archives in the right order matters: dependents
    # before dependencies.
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC
        ${MUPDF_LIBRARY}
    )
    # libmupdf-third only exists for static MuPDF builds (Linux). A DLL/import-lib
    # build (MSYS2/MinGW) folds the third-party deps into the DLL, so it is absent
    # there — link it only when present.
    if(MUPDF_THIRD_LIBRARY)
        target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${MUPDF_THIRD_LIBRARY})
        # IMPORTANT: MuPDF must be built with USE_SYSTEM_LIBJPEG=yes (see the from-source build in
        # .github/workflows/build.yml and Docs/Dependencies.md). MuPDF otherwise vendors its OWN
        # libjpeg 9 (JPEG_LIB_VERSION=90) into libmupdf-third.a and globally defines jpeg_CreateDecompress;
        # with -Wl,--export-dynamic (via GTK) that v90 symbol leaks into the process and INTERPOSES
        # libvips's system libjpeg (v80), so every JPEG/AVIF thumbnail fails with "Wrong JPEG library
        # version: library is 90, caller expects 80". Using the system libjpeg (as MuPDF already does for
        # freetype/harfbuzz, which are shared with cairo/pango) leaves a single libjpeg in the process and
        # removes the conflict at the source. A linker version-script to localize only jpeg_* was tried but
        # is unusable here: MuPDF compiles its bundled third-party objects with hidden ELF visibility, so
        # any --version-script trips ld's "hidden symbol referenced by DSO" check on libvips's openjpeg.
    endif()
    foreach(_extra_lib
            MUJS_LIBRARY GUMBO_LIBRARY JBIG2DEC_LIBRARY OPENJP2_LIBRARY
            HARFBUZZ_LIB FREETYPE_LIB JPEG_LIB ZLIB_LIB)
        if(${_extra_lib})
            target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${${_extra_lib}})
        endif()
    endforeach()
    # Keep MuPDF's symbols inside the shared library instead of exporting them.
    #
    # MuPDF does not use stock Little-CMS: it bundles the lcms2mt fork, whose
    # every entry point takes an extra leading context argument. Those objects
    # come out of libmupdf-third.a with default ELF visibility, so a shared
    # libUltraCanvas.so re-exports cmsCreateTransform and friends - and because
    # it is earlier in the global lookup scope than liblcms2.so.2, ANY other
    # library in the process that calls Little-CMS is silently redirected into
    # the fork. libcdr does exactly that when it parses a CorelDRAW file: its
    # six-argument cmsCreateTransform(hInput, ...) lands on the fork's
    # seven-argument one, every argument shifts by one, and cmsGetColorSpace
    # dereferences what was meant to be a pixel-format integer. Segmentation
    # fault inside CDRDocument::parse, in a build where nothing is wrong with
    # the CDR file or with libcdr.
    #
    # This is the same class of bug as the libjpeg version clash noted above,
    # and it is not fixable the same way: MuPDF does not support building
    # against a system Little-CMS. Hiding the archives is what fixes it, and
    # --exclude-libs is the targeted form - it localizes only what these two
    # archives define, so our own symbols (and the other static archives linked
    # into the library, uc-yyjson and VirtualFS) stay exported. A whole-library
    # version script is still not usable here, for the reason given above.
    #
    # Only meaningful for an ELF shared object: a static build exports nothing,
    # and macOS resolves through two-level namespaces, so neither can interpose
    # this way. Apple's ld does not take --exclude-libs either.
    if(ULTRACANVAS_BUILD_SHARED AND UNIX AND NOT APPLE)
        target_link_options(${ULTRACANVAS_LIB_NAME} PRIVATE
            "-Wl,--exclude-libs,libmupdf.a:libmupdf-third.a")
    endif()
    message(STATUS "  [✓] PDF Plugin - ENABLED (MuPDF at ${MUPDF_LIBRARY})")
elseif(NOT ULTRACANVAS_PLUGIN_PDF)
    # The MuPDF-not-found case already said so above, so this is only the
    # option being off.
    message(STATUS "  [−] PDF Plugin - SKIPPED (disabled by option)")
endif()

# OCR Plugin. It hands libvips images to tesseract (its CMakeLists.txt
# requires vips), so the libvips-free single-threaded WebAssembly core skips it.
if(ULTRACANVAS_PLUGIN_OCR AND NOT ULTRACANVAS_HAS_VIPS)
    message(STATUS "  [✗] OCR Plugin - DISABLED (needs libvips, which a single-threaded WebAssembly build has not got)")
elseif(ULTRACANVAS_PLUGIN_OCR)
    pkg_check_modules(TESSERACT tesseract)
    pkg_check_modules(LEPTONICA lept)
    if(TESSERACT_FOUND AND LEPTONICA_FOUND)
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Documents/OCR/CMakeLists.txt)
            add_subdirectory(Plugins/Documents/OCR)
            if(ULTRACANVAS_OCR_PLUGIN_FOUND)
                list(APPEND ULTRACANVAS_PLUGIN_TARGETS ${ULTRACANVAS_OCR_PLUGIN_TARGET})
                list(APPEND ULTRACANVAS_PLUGIN_INCLUDE_DIRS ${ULTRACANVAS_OCR_PLUGIN_INCLUDE_DIR})
                message(STATUS "  [✓] OCR Plugin - ENABLED")
            endif()
        else()
            message(STATUS "  [−] OCR Plugin - NOT FOUND (CMakeLists.txt missing)")
        endif()
    else()
        message(STATUS "  [✗] OCR Plugin - DISABLED (missing tesseract/leptonica)")
    endif()
else()
    message(STATUS "  [−] OCR Plugin - SKIPPED (disabled by option)")
endif()

# Vectorizer Plugin (raster → SVG via VTracer through a Rust shim). It loads
# the raster it traces through PixelFX, which a core built with
# the single-threaded WebAssembly build has not got (the link then fails on
# PixelFX::PFXImage::FromFile), so such a core skips it.
if(ULTRACANVAS_PLUGIN_VECTORIZER AND NOT ULTRACANVAS_HAS_VIPS)
    message(STATUS "  [✗] Vectorizer Plugin - DISABLED (needs libvips, which a single-threaded WebAssembly build has not got)")
elseif(ULTRACANVAS_PLUGIN_VECTORIZER)
    find_program(CARGO_EXECUTABLE cargo)
    if(CARGO_EXECUTABLE)
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Vectorizer/CMakeLists.txt)
            add_subdirectory(Plugins/Vectorizer)
            if(ULTRACANVAS_VECTORIZER_PLUGIN_FOUND)
                list(APPEND ULTRACANVAS_PLUGIN_TARGETS ${ULTRACANVAS_VECTORIZER_PLUGIN_TARGET})
                list(APPEND ULTRACANVAS_PLUGIN_INCLUDE_DIRS ${ULTRACANVAS_VECTORIZER_PLUGIN_INCLUDE_DIR})
                message(STATUS "  [✓] Vectorizer Plugin - ENABLED (cargo: ${CARGO_EXECUTABLE})")
            endif()
        else()
            message(STATUS "  [−] Vectorizer Plugin - NOT FOUND (CMakeLists.txt missing)")
        endif()
    else()
        message(STATUS "  [✗] Vectorizer Plugin - DISABLED (cargo not found; install via https://rustup.rs/)")
    endif()
else()
    message(STATUS "  [−] Vectorizer Plugin - SKIPPED (disabled by option)")
endif()

# LaTeX Plugin (embedded MicroTeX) - ON-DEMAND dynamic module
#
# LaTeX support is a load-on-demand module, in line with UltraCanvas' goal of
# being an OS module whose plugins/file-format support are only mapped in when
# actually used. Nothing here is linked into the core library except a small
# loader: the core dlopen()s libUltraCanvasLaTeX the first time CreateLaTeXView()
# is called.
#
#   * microtex_core  : the vendored MicroTeX engine (static, path-glyph mode,
#                      GLYPH_RENDER_TYPE=1) - linked PRIVATELY into the module.
#   * UltraCanvasLaTeX: the SHARED module = backend adapter + concrete view +
#                      C ABI entry points + microtex_core. Built into the
#                      "plugins" output dir; NOT linked by the core.
#   * loader         : core/UltraCanvasLaTeXModuleLoader.cpp compiled into the
#                      core lib (the only LaTeX code the core contains).
#
# The Latin Modern Math font + its .clm2 metrics ship in media/microtex.
if(ULTRACANVAS_PLUGIN_LATEX)
    set(MICROTEX_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/microtex)

    # --- MicroTeX engine (static, private to the module) ---
    file(GLOB_RECURSE MICROTEX_CORE_SOURCES ${MICROTEX_DIR}/lib/*.cpp)
    # Exclude the C-wrapper API (not used) and the auto-font-find feature - the
    # only std::filesystem consumer. The engine is initialised with an explicit
    # FontSrcFile and driven through the C++ API.
    list(FILTER MICROTEX_CORE_SOURCES EXCLUDE REGEX "/lib/wrapper/")
    list(FILTER MICROTEX_CORE_SOURCES EXCLUDE REGEX "/otf/fontsense\\.cpp$")

    add_library(microtex_core STATIC ${MICROTEX_CORE_SOURCES})
    target_include_directories(microtex_core PUBLIC ${MICROTEX_DIR}/lib)
    target_compile_features(microtex_core PUBLIC cxx_std_17)
    target_compile_definitions(microtex_core
        PRIVATE MICROTEX_LIBRARY
        PUBLIC  GLYPH_RENDER_TYPE=1)
    set_target_properties(microtex_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    # The vendored engine uses a u8"" literal (formula_def.cpp) that is char[]
    # under C++17 but char8_t[] under C++20 (which this project forces globally),
    # breaking std::string map initialisation. Keep u8"" as char[].
    if(MSVC)
        target_compile_options(microtex_core PRIVATE /Zc:char8_t-)
    else()
        target_compile_options(microtex_core PRIVATE -fexceptions -fno-char8_t)
    endif()

    # --- The on-demand shared module ---
    add_library(UltraCanvasLaTeX MODULE
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasLaTeXBackend.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasLaTeXViewImpl.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasLaTeXModule.cpp
        # The native engine's font layer (OpenType MATH via FreeType) - Phase 0
        # of Docs/UltraCanvas/UltraCanvasLaTeXEngineProposal.md. Independent of
        # MicroTeX; Tests/MathFontTest.cpp compares it against the .clm2.
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasMathFont.cpp
        # Phase 1: the native typesetter (parser, layout, renderer, facade).
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasMathSymbols.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasMathParser.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasMathLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasMathEngine.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/LaTeX/UltraCanvasMathRender.cpp
    )
    set_target_properties(UltraCanvasLaTeX PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        # Co-locate with the core lib so the loader's "<exe>/../lib" and bare-name
        # searches find it during dev/test; installers can relocate it.
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    )
    if(WIN32)
        # The core's loader asks LoadLibrary for "UltraCanvasLaTeX.dll". Without
        # this a MinGW build names the MODULE libUltraCanvasLaTeX.dll and the
        # module is never found (same reason the chart element modules set it).
        set_target_properties(UltraCanvasLaTeX PROPERTIES PREFIX "")
    elseif(APPLE)
        # CMake gives a MODULE library the ".so" suffix on macOS; the loader
        # and package-macos.sh look for libUltraCanvasLaTeX.dylib.
        set_target_properties(UltraCanvasLaTeX PROPERTIES SUFFIX ".dylib")
    endif()
    target_include_directories(UltraCanvasLaTeX PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/include/CSSLayout
        ${MICROTEX_DIR}/lib
        ${CAIRO_INCLUDE_DIRS} ${PANGO_INCLUDE_DIRS} ${GLIB_INCLUDE_DIRS}
        ${HARFBUZZ_INCLUDE_DIRS} ${FREETYPE_INCLUDE_DIRS}
    )
    # macOS/Homebrew: cairo.pc only emits -I<prefix>/include/cairo, so the
    # `#include <cairo/cairo.h>` form (reached transitively via the core's
    # UltraCanvasRenderContext.h -> ImageCairo.h) needs the parent <prefix>/include
    # on the path. The core lib gets this incidentally from libvips' include dirs;
    # this MODULE doesn't link the (static) core on macOS, so add it explicitly.
    if(APPLE)
        target_include_directories(UltraCanvasLaTeX PRIVATE ${ULTRACANVAS_MACOS_DEPS_PREFIX}/include)
    endif()
    target_compile_definitions(UltraCanvasLaTeX PRIVATE ULTRACANVAS_PLUGIN_LATEX=1)
    if(ULTRACANVAS_LATEX_ENGINE STREQUAL "microtex")
        target_compile_definitions(UltraCanvasLaTeX PRIVATE ULTRACANVAS_LATEX_DEFAULT_ENGINE_NATIVE=0)
    else()
        target_compile_definitions(UltraCanvasLaTeX PRIVATE ULTRACANVAS_LATEX_DEFAULT_ENGINE_NATIVE=1)
    endif()
    # FreeType is linked explicitly: UltraCanvasMathFont.cpp calls it directly,
    # and with a static core the module cannot rely on the host exporting it.
    target_link_directories(UltraCanvasLaTeX PRIVATE ${FREETYPE_LIBRARY_DIRS})
    target_link_libraries(UltraCanvasLaTeX PRIVATE microtex_core ${FREETYPE_LIBRARIES})
    # The module resolves UltraCanvas core symbols (IRenderContext, UIElement,
    # GetExecutableDir, ...) at load time. When the core is a shared library we
    # record a link dependency on it; for a static core the host executable must
    # export its dynamic symbols (ENABLE_EXPORTS / -rdynamic) so RTLD_GLOBAL can
    # satisfy them - undefined references in the module are expected and allowed.
    if(ULTRACANVAS_BUILD_SHARED)
        target_link_libraries(UltraCanvasLaTeX PRIVATE ${ULTRACANVAS_LIB_NAME})
    elseif(APPLE)
        set_target_properties(UltraCanvasLaTeX PROPERTIES
            LINK_FLAGS "-undefined dynamic_lookup")
    endif()
    # NB: the module is dlopen()ed at runtime, never linked - so it is NOT added
    # to ULTRACANVAS_PLUGIN_TARGETS (which apps link against). It builds as part
    # of the default ("all") target. Because nothing links it, a single-target
    # IDE build would not rebuild it when a core interface header changes, leaving
    # a stale .so with a mismatched vtable - so the top-level CMakeLists adds an
    # explicit build-order dependency (add_dependencies, not a link) from each app
    # onto UltraCanvasLaTeX. Keep both in sync.

    # --- Loader (the only LaTeX code linked into the core) ---
    target_sources(${ULTRACANVAS_LIB_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/core/UltraCanvasLaTeXModuleLoader.cpp
    )
    target_compile_definitions(${ULTRACANVAS_LIB_NAME} PUBLIC ULTRACANVAS_PLUGIN_LATEX=1)
    target_link_libraries(${ULTRACANVAS_LIB_NAME} PUBLIC ${CMAKE_DL_LIBS})

    message(STATUS "  [✓] LaTeX Plugin - ENABLED (on-demand module: UltraCanvasLaTeX)")
else()
    message(STATUS "  [−] LaTeX Plugin - SKIPPED (disabled by option)")
endif()

# Add more plugins here...

# ===== AUTOMATIC FORMAT REGISTRATION =====
# One object library that registers every plugin built above, before main().
# An application links it and gets every format this build can read without
# writing a line; adding a plugin to the framework reaches every application
# instead of every application having to learn its name.
#
# OBJECT, not STATIC, and that is the whole trick: a linker keeps only the
# object files of a static library that something references, and nothing
# references a registrar, so in a .a this would be dropped and the
# registration would silently never happen. Every object of an OBJECT library
# is linked in.
#
# It compiles against the plugin headers but links nothing itself - the
# plugin libraries come with ULTRACANVAS_LIBRARIES - so it needs their
# include directories and a define per plugin that exists.
add_library(UltraCanvasAllFormats OBJECT
    ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/UltraCanvasAllFormats.cpp
)
target_compile_features(UltraCanvasAllFormats PRIVATE cxx_std_20)
target_include_directories(UltraCanvasAllFormats
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Plugins>
        $<INSTALL_INTERFACE:include/ultracanvas/Plugins>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${ULTRACANVAS_PLUGIN_INCLUDE_DIRS}
)
# The core library's interface include directories (Cairo and friends) reach
# it the way every plugin gets them, without linking core in.
target_include_directories(UltraCanvasAllFormats PRIVATE
    $<TARGET_PROPERTY:${ULTRACANVAS_LIB_NAME},INTERFACE_INCLUDE_DIRECTORIES>
)
target_compile_definitions(UltraCanvasAllFormats PRIVATE
    $<TARGET_PROPERTY:${ULTRACANVAS_LIB_NAME},INTERFACE_COMPILE_DEFINITIONS>
)
set(ULTRACANVAS_AUTOFORMAT_PLUGINS "")
foreach(_plugin VECTOR MODELS CDR XAR EPS)
    if(_plugin STREQUAL "VECTOR")
        set(_target UltraCanvasVectorPlugin)
    elseif(_plugin STREQUAL "MODELS")
        set(_target UltraCanvasModelsPlugin)
    else()
        set(_target UltraCanvas${_plugin}Plugin)
    endif()
    if(TARGET ${_target})
        target_compile_definitions(UltraCanvasAllFormats PRIVATE
                ULTRACANVAS_HAS_${_plugin}_PLUGIN=1)
        list(APPEND ULTRACANVAS_AUTOFORMAT_PLUGINS ${_plugin})
    endif()
endforeach()
if(ULTRACANVAS_AUTOFORMAT_PLUGINS)
    message(STATUS "  [✓] Automatic format registration: ${ULTRACANVAS_AUTOFORMAT_PLUGINS}")
else()
    message(STATUS "  [−] Automatic format registration - no format plugins built")
endif()

# ===== EXPORT VARIABLES TO PARENT =====
set(ULTRACANVAS_LIBRARY ${ULTRACANVAS_LIB_NAME} PARENT_SCOPE)
set(ULTRACANVAS_LIBRARIES ${ULTRACANVAS_LIB_NAME} ${ULTRACANVAS_PLUGIN_TARGETS} PARENT_SCOPE)
# Export the frozen core decision, not the (possibly plugin-polluted)
# LIBVIPS_FOUND — the parent uses this to gate vips-dependent demo sources.
set(LIBVIPS_FOUND ${ULTRACANVAS_HAS_VIPS} PARENT_SCOPE)
# ULTRACANVAS_HAS_LIBHEIF — whether the format inventory can ask libheif which
# HEIC / AVIF codecs decode (FileLoaderTypeListsTest holds it to that).
set(ULTRACANVAS_HAS_LIBHEIF ${ULTRACANVAS_HAS_LIBHEIF} PARENT_SCOPE)
set(ULTRACANVAS_PLUGIN_TARGETS ${ULTRACANVAS_PLUGIN_TARGETS} PARENT_SCOPE)
# Named individually as well, so an application can link one plugin without
# taking every other format's code with it (UltraPaint wants the 3D readers).
set(ULTRACANVAS_MODELS_PLUGIN_TARGET ${ULTRACANVAS_MODELS_PLUGIN_TARGET} PARENT_SCOPE)
# The automatic registrar: applications link this (as an object library, so
# $<TARGET_OBJECTS:...> or a plain link both work) to get every built format
# registered before main().
set(ULTRACANVAS_ALLFORMATS_TARGET UltraCanvasAllFormats PARENT_SCOPE)
set(ULTRACANVAS_INCLUDE_DIRS 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${ULTRACANVAS_PLUGIN_INCLUDE_DIRS}
    PARENT_SCOPE
)

# ===== INSTALLATION AND THE CMAKE PACKAGE =====
# `cmake --install` lays out the headers, the libraries and a CMake package, so
# an application outside this repository builds against the framework with
#
#     find_package(UltraCanvas CONFIG REQUIRED)
#     target_link_libraries(MyApp PRIVATE UltraCanvas::UltraCanvas)
#
# instead of add_subdirectory()-ing the whole tree (Docs/GettingStarted.md,
# step 4). Tests/PackageConsumer is the proof: CI installs into a scratch
# prefix and builds it with nothing but that find_package.
#
# What is in the export set is dictated by CMake, not chosen: every target the
# core's link interface names must be exported with it, or install(EXPORT)
# refuses to generate - and a static core's PRIVATE links count too, as
# $<LINK_ONLY:...>. So the helper archives ride along; VirtualFS and fmt are
# reached through their own packages (a cross-export-set reference resolves by
# the other set's namespace, which is why a fetched fmt is told to install
# itself above). The file-format plug-ins join the same export set from their
# own directories (install(TARGETS ... EXPORT UltraCanvasTargets) in each
# Plugins/*/CMakeLists.txt), together with what they carry - the vendored
# libcdr archive, the Rust staticlib behind the Vectorizer - and the
# UltraCanvasAllFormats registrar, so a consumer that links it has every
# installed format registered before main(), as an in-tree application does.

# The headers install as a mirror of this directory's layout under
# include/ultracanvas - include/, Plugins/, libspecific/ and OS/ side by side -
# because the public headers were written against that layout and reach
# across it: UltraCanvasImage.h includes "../libspecific/Cairo/ImageCairo.h",
# UltraCanvasApplication.h and UltraCanvasWindow.h include "../OS/<Platform>/..."
# and the chart and document headers include "Plugins/..." and
# "Documents/eBook/...". The install interface is the first two of those
# directories, exactly as the build interface above; the other two are only
# ever reached through "../". Flattening the layout instead would mean
# rewriting those includes, and the Windows and macOS builds exercise them.
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
    DESTINATION include/ultracanvas/include
    FILES_MATCHING PATTERN "*.h"
)
install(FILES ${ULTRACANVAS_GENERATED_INCLUDE_DIR}/UltraCanvasFrameworkHeadersId.h
    DESTINATION include/ultracanvas/include
)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/Plugins/
    DESTINATION include/ultracanvas/Plugins
    FILES_MATCHING PATTERN "*.h"
)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/libspecific/
    DESTINATION include/ultracanvas/libspecific
    FILES_MATCHING PATTERN "*.h"
)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/OS/
    DESTINATION include/ultracanvas/OS
    FILES_MATCHING PATTERN "*.h"
)

set(_uc_export_targets
    ${ULTRACANVAS_LIB_NAME}
    UltraCanvasTextUtils
    UltraCanvasBase32
    UltraCrypt
    UltraVault
    UltraLocalisation
    AudioFX)
# A static core keeps the JSON engine in its interface (consumers link the
# archive themselves, see the uc-yyjson link above); a shared one folds it in.
# The module homes (UltraCrypt, UltraVault, UltraLocalisation, AudioFX,
# UltraDatabase) are exported either
# way; on a static core they name their archives, which then go along, while
# on a shared core they name the core, which has already absorbed them.
if(NOT ULTRACANVAS_BUILD_SHARED)
    list(APPEND _uc_export_targets uc-yyjson uc-crypt uc-vault uc-localisation uc-audiofx)
    if(TARGET uc-database)
        list(APPEND _uc_export_targets uc-database)
    endif()
    # UltraWin: on a static core its home is in the core's link interface and
    # names the archive, so both go along; on a shared core the archive is
    # absorbed and the package needs no entry. The archive's own interface is
    # Threads, uc-yyjson and the FreeRDP -l names.
    if(TARGET UltraWin)
        list(APPEND _uc_export_targets UltraWin uc-win)
    endif()
endif()
if(TARGET UltraDatabase)
    list(APPEND _uc_export_targets UltraDatabase)
endif()
# UltraIM and UltraRTC, the messaging modules: their homes as for the others;
# on a static core their archives go along.
foreach(_uc_module_pair "UltraIM;uc-im" "UltraRTC;uc-rtc")
    list(GET _uc_module_pair 0 _uc_home)
    list(GET _uc_module_pair 1 _uc_archive)
    if(TARGET ${_uc_home})
        list(APPEND _uc_export_targets ${_uc_home})
        if(NOT ULTRACANVAS_BUILD_SHARED)
            list(APPEND _uc_export_targets ${_uc_archive})
        endif()
    endif()
endforeach()
# UltraNet: exportable only on a system libcurl, which CMake re-finds as
# CURL::libcurl. The vendored libcurl (ULTRACANVAS_USE_VENDORED_CURL, built by
# cmake/VendoredCurl.cmake) is an EXCLUDE_FROM_ALL sub-build with no
# installable package, so a link interface
# naming it cannot be exported. A shared core does not name it - UltraNet is
# folded in whole-archive and PRIVATE - so there the package is still complete,
# and the vendored libcurl.so.4 the DSO needs is installed beside it. A static
# core does name it, and then there is no package to install.
set(_uc_package_has_net OFF)
set(_uc_package_blocked "")
if(TARGET UltraNet)
    if(UC_CURL_LINK STREQUAL "CURL::libcurl")
        list(APPEND _uc_export_targets UltraNet)
        if(NOT ULTRACANVAS_BUILD_SHARED)
            list(APPEND _uc_export_targets uc-net)
        endif()
        set(_uc_package_has_net ON)
    elseif(ULTRACANVAS_BUILD_SHARED)
        install(TARGETS libcurl_shared
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
        # The installed core looks for it there, in its own directory. CMake
        # strips the build tree's run path at install time and leaves none, so
        # the loader only searched the system's directories: a debug build's
        # libcurl-d.so.4 was not found at all, and for a release build's
        # libcurl.so.4 it took the system's, the one this build rejected for
        # having no WebSockets. (macOS links the system libcurl; Windows
        # finds a DLL beside the program.)
        if(UNIX AND NOT APPLE)
            set_property(TARGET ${ULTRACANVAS_LIB_NAME} APPEND PROPERTY INSTALL_RPATH "$ORIGIN")
        endif()
    else()
        set(_uc_package_blocked
            "a static libUltraCanvas names UltraNet in its link interface, and this UltraNet links the vendored libcurl, which has no installable package - build with ULTRACANVAS_BUILD_SHARED=ON, or against a system libcurl with WebSocket support")
    endif()
endif()

# UltraRTC, likewise: its engine is the vendored libdatachannel (with libjuice,
# usrsctp and libsrtp), a sub-build with no installable package of ours. A
# shared core folds it in; a static core names it, and then there is no
# package to install. (Without OpenSSL UltraRTC is the stub, and exports.)
if(NOT _uc_package_blocked AND NOT ULTRACANVAS_BUILD_SHARED AND _ultrartc_engine)
    set(_uc_package_blocked
        "a static libUltraCanvas names UltraRTC in its link interface, and UltraRTC's engine is the vendored libdatachannel, which has no installable package - build with ULTRACANVAS_BUILD_SHARED=ON")
endif()

if(_uc_package_blocked)
    install(TARGETS ${_uc_export_targets}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    message(STATUS "  [−] CMake package (find_package(UltraCanvas)) - NOT INSTALLED: ${_uc_package_blocked}")
    # Said again by `cmake --install`, where the package is missed.
    install(CODE "message(WARNING \"This install has no CMake package, so find_package(UltraCanvas) will not find it: ${_uc_package_blocked}\")")
else()
    install(TARGETS ${_uc_export_targets}
        EXPORT UltraCanvasTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        INCLUDES DESTINATION include/ultracanvas/include)
    # The registrar is an OBJECT library (see its definition above for why);
    # its objects install under lib/ultracanvas and the import is an object
    # library too, so target_link_libraries(app UltraCanvas::UltraCanvasAllFormats)
    # links every object in, which is what makes the registration happen.
    install(TARGETS UltraCanvasAllFormats
        EXPORT UltraCanvasTargets
        OBJECTS DESTINATION ${CMAKE_INSTALL_LIBDIR}/ultracanvas)
    install(EXPORT UltraCanvasTargets
        FILE UltraCanvasTargets.cmake
        NAMESPACE UltraCanvas::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/UltraCanvas)

    # The package version is the framework's, from the first line of
    # Docs/UltraCanvas/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) - not
    # PROJECT_VERSION, which belongs to whichever project() added this
    # directory (the root, or an application in the sibling layout).
    if(DEFINED ULTRACANVAS_VERSION)
        set(ULTRACANVAS_PACKAGE_VERSION "${ULTRACANVAS_VERSION}")
    else()
        set(ULTRACANVAS_PACKAGE_VERSION "${PROJECT_VERSION}")
    endif()
    # What UltraCanvasConfig.cmake.in has to re-find on the consumer's side.
    set(ULTRACANVAS_PACKAGE_HAS_VIRTUALFS OFF)
    if(TARGET VirtualFS)
        set(ULTRACANVAS_PACKAGE_HAS_VIRTUALFS ON)
    endif()
    set(ULTRACANVAS_PACKAGE_HAS_NET ${_uc_package_has_net})
    # UltraNet's interface also names the TLS backend and the iconv shim it was
    # built with, as imported targets the consumer has to re-find.
    set(ULTRACANVAS_PACKAGE_NET_OPENSSL OFF)
    set(ULTRACANVAS_PACKAGE_NET_ICONV OFF)
    if(_uc_package_has_net)
        if(TARGET OpenSSL::SSL)
            set(ULTRACANVAS_PACKAGE_NET_OPENSSL ON)
        endif()
        if(TARGET Iconv::Iconv)
            set(ULTRACANVAS_PACKAGE_NET_ICONV ON)
        endif()
    endif()
    # The EPS plug-in names ZLIB::ZLIB, an imported target the consumer re-finds.
    set(ULTRACANVAS_PACKAGE_HAS_EPS OFF)
    if(TARGET UltraCanvasEPSPlugin)
        set(ULTRACANVAS_PACKAGE_HAS_EPS ON)
    endif()
    set(ULTRACANVAS_PACKAGE_HAS_VIPS OFF)
    if(ULTRACANVAS_HAS_VIPS)
        set(ULTRACANVAS_PACKAGE_HAS_VIPS ON)
    endif()

    include(CMakePackageConfigHelpers)
    configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/UltraCanvasConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/UltraCanvasConfig.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/UltraCanvas)
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/UltraCanvasConfigVersion.cmake
        VERSION ${ULTRACANVAS_PACKAGE_VERSION}
        COMPATIBILITY SameMajorVersion)
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/UltraCanvasConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/UltraCanvasConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/UltraCanvas)
    message(STATUS "  [✓] CMake package - ${CMAKE_INSTALL_LIBDIR}/cmake/UltraCanvas (find_package(UltraCanvas), version ${ULTRACANVAS_PACKAGE_VERSION})")
endif()

# ===== CONFIGURATION SUMMARY =====
message(STATUS "")
message(STATUS "UltraCanvas Core Configuration Summary:")
if(ULTRACANVAS_BUILD_SHARED)
    message(STATUS "  Library Type: SHARED")
else()
    message(STATUS "  Library Type: STATIC")
endif ()
message(STATUS "  Platform: ${ULTRACANVAS_PLATFORM}")
message(STATUS "  Cairo: ${CAIRO_VERSION}")
message(STATUS "  Pango: ${PANGO_VERSION}")
message(STATUS "  FreeType: ${FREETYPE_VERSION_STRING}")
if(HARFBUZZ_FOUND)
    message(STATUS "  HarfBuzz: ${HARFBUZZ_VERSION}")
endif()
if(ULTRACANVAS_HAS_VIPS)
    message(STATUS "  libvips: ${LIBVIPS_vips_VERSION}")
else()
    message(STATUS "  libvips: none - a single-threaded WebAssembly build (PNG through cairo, JPEG / BMP / GIF through stb_image)")
endif()
if(LIBRSVG_FOUND)
    message(STATUS "  librsvg: ${LIBRSVG_VERSION} (parse-once SVG documents)")
endif()
if(ULTRACANVAS_HAS_LIBHEIF)
    message(STATUS "  libheif: ${LIBHEIF_VERSION} (HEIC / AVIF offered only where they decode)")
endif()
# message(STATUS "  libgrapheme: 3.0.0 (bundled, Unicode 17.0.0)")
message(STATUS "  Plugins: ${ULTRACANVAS_PLUGIN_TARGETS}")
if(ULTRACANVAS_ENABLE_GL)
    message(STATUS "  OpenGL Surface: ENABLED")
    if(ULTRACANVAS_HAS_EGL)
        message(STATUS "    - EGL backend: YES")
    endif()
    if(ULTRACANVAS_HAS_GLX)
        message(STATUS "    - GLX backend: YES")
    endif()
    if(ULTRACANVAS_HAS_CGL)
        message(STATUS "    - CGL backend: YES")
    endif()
    if(ULTRACANVAS_HAS_WGL)
        message(STATUS "    - WGL backend: YES")
    endif()
else()
    message(STATUS "  OpenGL Surface: DISABLED")
endif()

message(STATUS "========================================")
message(STATUS "")
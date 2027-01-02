# CMakeLists.txt (Root)
# UltraCanvas Demo Application - Links against core library and plugins
# Author: UltraCanvas Framework

cmake_minimum_required(VERSION 3.16)

# Version comes from the first line of Docs/UltraCanvas/CHANGELOG.md — the same
# line the packaging scripts read for the artefact file names. Must be included
# before project(), which needs ULTRACANVAS_VERSION.
include(cmake/UltraCanvasVersion.cmake)

# Prefer Clang on Linux (GCC/MinGW is deprecated for this project). Honour an
# explicit choice: CC/CXX in the environment, -DCMAKE_CXX_COMPILER on the command
# line, or a value already in the cache all win over this default. Does not touch
# macOS (Apple Clang already), Android (NDK toolchain), or Windows (the MSYS2
# CLANG64 environment sets clang as the default compiler itself).
#
# ULTRACANVAS_MIN_CLANG_MAJOR is the floor, and it is a real one rather than a
# preference: the tree uses C++20's P1091 (capturing a structured binding in a
# lambda), which Clang implements from 16. Clang 15 and earlier reject it with
# "'x' in capture list does not name a variable" - a diagnostic that points at
# the lambda and says nothing about the compiler being too old, which is why
# this is checked here instead of being discovered one file at a time.
set(ULTRACANVAS_MIN_CLANG_MAJOR 16)
if(UNIX AND NOT APPLE AND NOT ANDROID
   AND NOT DEFINED ENV{CXX} AND NOT DEFINED CMAKE_CXX_COMPILER
   AND NOT CMAKE_TOOLCHAIN_FILE)   # a toolchain file (emcmake, the NDK) names its own compiler
    # Unversioned first: it is what CI installs and it keeps the ccache key
    # stable. Then versioned binaries `clang-NN`, newest first, for dev boxes
    # that install e.g. clang-21 without the unversioned symlink. Each
    # candidate is asked its version and skipped when it is below the floor, so
    # a machine whose `clang` is older than its `clang-NN` still configures
    # instead of failing on the first structured binding.
    set(_uc_clang_names clang
        clang-25 clang-24 clang-23 clang-22 clang-21 clang-20 clang-19 clang-18 clang-17 clang-16)
    foreach(_uc_name IN LISTS _uc_clang_names)
        unset(_uc_candidate CACHE)
        find_program(_uc_candidate NAMES ${_uc_name})
        if(NOT _uc_candidate)
            continue()
        endif()
        execute_process(COMMAND ${_uc_candidate} -dumpversion
            OUTPUT_VARIABLE _uc_ver OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET RESULT_VARIABLE _uc_rc)
        if(NOT _uc_rc EQUAL 0)
            continue()
        endif()
        if(_uc_ver VERSION_LESS ULTRACANVAS_MIN_CLANG_MAJOR)
            message(STATUS "Skipping ${_uc_candidate} (Clang ${_uc_ver} < ${ULTRACANVAS_MIN_CLANG_MAJOR})")
            continue()
        endif()
        # Found one new enough; its C++ driver must sit beside it. Keep any
        # version suffix: "clang" -> "clang++", but also "clang-21" ->
        # "clang++-21". Anchoring on "clang$" alone silently left the versioned
        # name untouched, so CMAKE_CXX_COMPILER became the C driver "clang-NN",
        # which compiles C++ fine but does NOT add -lstdc++ at link time - every
        # C++ runtime symbol then comes back undefined.
        #
        # Done as MATCH + append rather than one REGEX REPLACE with an optional
        # group and a "\1" back-reference: CMake (3.28 at least) rejects that
        # replacement outright - "out-of-range escape for regex" - so the
        # configure failed for anyone with clang installed unless they passed
        # the compiler explicitly. An unmatched suffix leaves _uc_suffix empty.
        string(REGEX MATCH "-[0-9]+$" _uc_suffix "${_uc_name}")
        set(_uc_cxx_name "clang++${_uc_suffix}")
        unset(_uc_candidate_cxx CACHE)
        find_program(_uc_candidate_cxx NAMES ${_uc_cxx_name})
        if(_uc_candidate_cxx)
            set(CMAKE_C_COMPILER   "${_uc_candidate}"     CACHE FILEPATH "C compiler")
            set(CMAKE_CXX_COMPILER "${_uc_candidate_cxx}" CACHE FILEPATH "C++ compiler")
            message(STATUS "Defaulting to Clang on Linux (${_uc_candidate_cxx}, version ${_uc_ver})")
            break()
        endif()
    endforeach()
    unset(_uc_candidate CACHE)
    unset(_uc_candidate_cxx CACHE)
endif()

project(UltraCanvasDemoApp
    VERSION ${ULTRACANVAS_VERSION}
    DESCRIPTION "UltraCanvas Framework Demo Application"
    LANGUAGES CXX
)

# Objective-C++ on macOS and iOS, here at the top because a language must be
# enabled in the highest directory that compiles it: the tests' own sources
# (Tests/SessionEndTest.mm, Tests/iOS/UltraCanvasIosUiCheck.mm) are this
# directory's, and what UltraCanvas/CMakeLists.txt enables covers only the
# core's.
if(APPLE)
    enable_language(OBJCXX)
endif()

# The floor again, now that the compiler has actually been probed. The block
# above only steers the DEFAULT choice, so this is what catches an explicit
# CC/CXX or -DCMAKE_CXX_COMPILER pointing at a Clang too old for the C++20 this
# tree is written in. "Clang" here excludes "AppleClang", which numbers its
# releases separately and whose oldest supported Xcode is already past P1091.
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
   AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS ULTRACANVAS_MIN_CLANG_MAJOR)
    message(FATAL_ERROR
        "Clang ${CMAKE_CXX_COMPILER_VERSION} is too old to build UltraCanvas: "
        "Clang ${ULTRACANVAS_MIN_CLANG_MAJOR} or newer is required.\n"
        "  Reason: C++20's P1091 (capturing a structured binding in a lambda) "
        "is used across the tree and Clang 15 and earlier reject it.\n"
        "  Compiler: ${CMAKE_CXX_COMPILER}\n"
        "  Fix: install a newer Clang (Ubuntu 22.04 carries nothing newer than "
        "14 - use https://apt.llvm.org), then point the build at it, e.g.\n"
        "         CC=clang-19 CXX=clang++-19 cmake -B build\n"
        "       or configure with -DCMAKE_C_COMPILER=... -DCMAKE_CXX_COMPILER=...")
endif()

# ---- Debug info: keep the system GNU ld happy with a new Clang ----
# We deliberately stay on the compiler's default linker (GNU ld) so the build
# matches CI and Windows. mupdf is linked statically and bundles its own lcms2mt
# fork; GNU ld (--no-copy-dt-needed-entries by default) resolves those symbols
# from the static archive, whereas LLD binds them to the system liblcms2 pulled
# in transitively by libvips - an ABI clash that SIGSEGVs the PDF viewer.
#
# The one wrinkle: clang emits DWARF5, which binutils ld < 2.40 (Ubuntu 22.04
# ships 2.38) mis-parses - "DWARF error: invalid or unhandled FORM value: 0x23"
# (DW_FORM_rnglistx) - and spams it at link. Drop such old-ld builds to DWARF4.
#
# -fdebug-default-version=4, NOT -gdwarf-4: on Clang every -gdwarf-N also
# switches debug info ON. This line used -gdwarf-4, and every Release build on
# the Linux CI leg carried full DWARF - the portable bundle's binaries were
# 907 MB unstripped against 100 MB stripped. The version flag only chooses the
# format for a build that asks for -g (Debug, RelWithDebInfo) and adds nothing
# to one that does not.
#
# The comparison is nested, not joined with AND: CMake expands
# ${CMAKE_MATCH_1} before if() evaluates MATCHES, so in one condition it read
# the previous match's leftovers and the branch was taken on any ld
# ("GNU ld 2.42 < 2.40").
if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # Ask the compiler which linker it actually drives (honours its default and any
    # -fuse-ld), not CMAKE_LINKER - that is just a path CMake happened to find and
    # is not what clang links with.
    execute_process(
        COMMAND ${CMAKE_CXX_COMPILER} -Wl,--version -x c++ /dev/null -o /dev/null
        OUTPUT_VARIABLE _uc_ld_ver ERROR_QUIET)
    if(_uc_ld_ver MATCHES "GNU ld[^0-9]*([0-9]+)\\.([0-9]+)")
        set(_uc_ld_version "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}")
        if(_uc_ld_version VERSION_LESS "2.40")
            add_compile_options(-fdebug-default-version=4)
            message(STATUS "UltraCanvas: DWARF4 for debug builds (GNU ld "
                           "${_uc_ld_version} < 2.40)")
        endif()
    endif()
endif()

message(STATUS "")
message(STATUS "========================================")
message(STATUS "   UltraCanvas Demo Application Build")
message(STATUS "========================================")
message(STATUS "")

# ===== GLOBAL SETTINGS =====
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
#set(CMAKE_CXX_EXTENSIONS OFF)

# Every file includes the standard headers it uses. libc++ 23 (LLVM 23, which
# MSYS2's CLANG64/CLANGARM64 ship since 2026-10-09) dropped most of its
# transitive includes - <string> no longer brings in <algorithm>, <cstdlib>,
# <iterator>, <optional> and more - and libc++ 24 removes the bridge that
# restored them (_LIBCPP_KEEP_TRANSITIVE_INCLUDES_LLVM23), so the tree does
# not define it: the Windows legs, which build with libc++ 23, reject a file
# that relies on a transitive include the day it is written, instead of the
# day LLVM 24 arrives.

# Build type defaults to Release
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

message(STATUS "Build Type: ${CMAKE_BUILD_TYPE}")

# Define Profile build type (based on Debug + gprof instrumentation)
set(CMAKE_C_FLAGS_PROFILE "${CMAKE_C_FLAGS_DEBUG} -pg" CACHE STRING "C flags for Profile build" FORCE)
set(CMAKE_CXX_FLAGS_PROFILE "${CMAKE_CXX_FLAGS_DEBUG} -pg" CACHE STRING "C++ flags for Profile build" FORCE)
set(CMAKE_EXE_LINKER_FLAGS_PROFILE "${CMAKE_EXE_LINKER_FLAGS_DEBUG} -pg" CACHE STRING "Linker flags for Profile build" FORCE)
set(CMAKE_SHARED_LINKER_FLAGS_PROFILE "${CMAKE_SHARED_LINKER_FLAGS_DEBUG} -pg" CACHE STRING "Shared linker flags for Profile build" FORCE)

# Build every target position-independent so the static sublibs (UltraNet,
# UltraDatabase, microtex_core, UltraMailEngine, VirtualFS) can be linked into
# the shared libUltraCanvas.so (ULTRACANVAS_BUILD_SHARED). Negligible cost on
# x86-64 and harmless for the static build.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# macOS: record only the dylibs a binary actually takes a symbol from. ld64,
# unlike GNU ld with --as-needed, writes a load command for every library on
# the link line whether the program takes a symbol from it or not. While the
# core was linked statically on macOS, every application's link line carried
# the core's whole PUBLIC dependency list - tesseract, leptonica, MuPDF, zbar,
# libcdr with boost and ICU, the audio codecs - and package-macos.sh copied
# every one of them into each .app's Frameworks/. The core is a shared
# libUltraCanvas.dylib on macOS now too (ULTRACANVAS_BUILD_SHARED), so the
# apps' link lines are short, but the flag still earns its place: the core
# itself records only the libraries it uses, and a format plug-in archive an
# app links still brings its dependency list along. Only libraries that
# supplied no symbol at link time are dropped, so nothing an app calls can go
# missing; it would only matter for a library needed purely for a side effect
# of its initializer, and none of the dependencies is that.
if(APPLE)
    add_link_options(LINKER:-dead_strip_dylibs)
endif()

# Where the macOS dependency libraries are: Homebrew's, or the vcpkg prefix CI
# builds for the oldest supported macOS (ULTRACANVAS_MACOS_DEPS_PREFIX).
include(cmake/UltraCanvasMacOSDeps.cmake)

# Output directories
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
# Executables go to the build root so the portable Linux package can place them
# alongside lib/ and share/ (see package-linux.sh).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Every application runs from that directory, and GetResourcesDir()
# (UltraCanvas/core/UltraCanvasConfig.cpp) looks for its resources in the
# platform's packaged place first (exe/Resources/ on Windows, the bundle's
# Contents/Resources/ on macOS) and then at <exe dir>/share/media and
# <exe dir>/../share/media. Give the build tree that share/, pointing at the
# repository's media/ and Docs/, so an application started straight from the
# build tree finds its icons, fonts, wallpaper and bundled documents on every
# desktop platform without an install step or a hand-made link. Links, not
# copies: media/ is over 100 MB and a link follows edits to the sources. On
# Windows a symbolic link needs Developer Mode or elevation, so a directory
# junction (which needs neither) is the second try and a copy the last; a
# copied share/ is left alone on later configures, so delete it to refresh.
# Android gets its resources from the APK and Emscripten from the preload.
if(NOT ANDROID AND NOT EMSCRIPTEN AND NOT CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
    foreach(_uc_resource media Docs)
        set(_uc_link "${CMAKE_BINARY_DIR}/share/${_uc_resource}")
        set(_uc_target "${CMAKE_SOURCE_DIR}/${_uc_resource}")
        if(NOT EXISTS "${_uc_link}")
            file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/share")
            file(CREATE_LINK "${_uc_target}" "${_uc_link}" RESULT _uc_linked SYMBOLIC)
            if(WIN32 AND NOT _uc_linked EQUAL 0)
                file(TO_NATIVE_PATH "${_uc_link}" _uc_link_native)
                file(TO_NATIVE_PATH "${_uc_target}" _uc_target_native)
                execute_process(COMMAND cmd /c mklink /J "${_uc_link_native}" "${_uc_target_native}"
                                RESULT_VARIABLE _uc_linked OUTPUT_QUIET ERROR_QUIET)
            endif()
            if(NOT _uc_linked EQUAL 0)
                message(STATUS "share/${_uc_resource}: no link possible here, copying the directory")
                file(COPY "${_uc_target}" DESTINATION "${CMAKE_BINARY_DIR}/share")
            endif()
        endif()
    endforeach()
    unset(_uc_resource)
    unset(_uc_link)
    unset(_uc_target)
    unset(_uc_linked)
endif()

# ===== ANDROID DEFAULTS (the core library and the demo) =====
# Cache defaults only (no FORCE): -D on the command line still wins, so any of
# these can be opted back in once its dependency exists in the NDK sysroot.
# The desktop app executables are meaningless in an APK (an Android app is a
# shared library loaded by the activity). DemoApp is the exception and stays
# on: it builds as libUltraCanvasDemo.so, the library the packaging template's
# manifest names (UltraCanvas/OS/Android/packaging/).
if(ANDROID)
    set(BUILD_TEXTER_APP OFF CACHE BOOL "Build the texter application")
    set(BUILD_ULTRAFILER_APP OFF CACHE BOOL "Build the UltraFiler file manager application")
    set(BUILD_ULTRAVIEWER_APP OFF CACHE BOOL "Build the UltraViewer universal media viewer application")
    set(BUILD_ULTRAPAINT_APP OFF CACHE BOOL "Build the UltraPaint bitmap editor application")
    set(BUILD_ARTCREATOR_APP OFF CACHE BOOL "Build the ArtCreator vector drawing editor application")
    set(BUILD_ULTRAAI_APP OFF CACHE BOOL "Build the UltraAI dashboard demo application")
    set(BUILD_ULTRAMAIL OFF CACHE BOOL "Build the UltraMail application")
    set(BUILD_EMAILCLEANER OFF CACHE BOOL "Build the EmailCleaner application")
    # The desktop store; its hard requirement on libsodium and SQLite would
    # stop this configure, and the Android store is a later milestone.
    set(BUILD_ULTRASTORE OFF CACHE BOOL "Build the UltraStore application")
    set(BUILD_ULTRASTOREADMIN OFF CACHE BOOL "Build the UltraStoreAdmin application")
    set(BUILD_ULTRAAISERVERADMIN OFF CACHE BOOL "Build the UltraAI ServerAdmin application")
    # AnchorPoint's GUI CMake takes Android for desktop Linux (UNIX, not
    # APPLE) and asks pkg-config for X11.
    set(BUILD_ANCHORPOINT OFF CACHE BOOL "Build the AnchorPoint application")
    set(BUILD_CSSLAYOUT_TESTS OFF CACHE BOOL "Build the CSSLayout non-UI test harness")
    # libvips is not in this list: it is part of UltraCanvas on Android as on
    # every platform, built into the sysroot with the rest of the stack
    # (UltraCanvas/OS/Android/packaging/vcpkg.json).
    # Runtime-dlopen'ed plugin DSOs don't load from outside the APK on Android
    # (investigation §4.3); MuPDF/tesseract/cargo builds are all post-phase-1.
    set(ULTRACANVAS_PLUGIN_LATEX OFF CACHE BOOL "Build LaTeX math plugin (embedded MicroTeX)")
    set(ULTRACANVAS_PLUGIN_CDR OFF CACHE BOOL "Build CDR plugin (requires libcdr)")
    set(ULTRACANVAS_PLUGIN_XAR OFF CACHE BOOL "Build XARA plugin")
    set(ULTRACANVAS_PLUGIN_EPS OFF CACHE BOOL "Build EPS (PostScript) plugin")
    # The Vector plugin (SVG, AI, DXF, DWG, EMF, WMF, ODG) is NOT in this
    # list: it is a static library on libvips, zlib and tinyxml2, all in the
    # sysroot, so it builds as everywhere - MobilePC's ArtCreator opens and
    # saves drawings with it, and UltraFiler offers Edit in ArtCreator.
    set(ULTRACANVAS_PLUGIN_PDF OFF CACHE BOOL "Build PDF plugin (requires MuPDF / libmupdf-dev)")
    set(ULTRACANVAS_PLUGIN_OCR OFF CACHE BOOL "Build OCR plugin (requires tesseract + leptonica)")
    set(ULTRACANVAS_PLUGIN_VECTORIZER OFF CACHE BOOL "Build Vectorizer plugin (raster→SVG via VTracer; requires cargo)")
    # ULTRACANVAS_ENABLE_AUDIO is deliberately NOT in this list, and stays at
    # its ON default: its backend is miniaudio, vendored in-tree rather than
    # waiting on the sysroot, and it speaks AAudio natively with OpenSL ES
    # beneath it - both reached through dlopen, so there is nothing extra to
    # link and no NDK-side dependency. Only its optional codec libraries are
    # missing from a minimal sysroot, which costs formats, not the backend.
    # ULTRACANVAS_ENABLE_VIDEO stays ON for the same reason as audio: the
    # Android backend (libspecific/Video/VideoBackendAndroid*.cpp) uses only
    # the NDK's own media, camera and AAudio libraries.
    set(ULTRACANVAS_ENABLE_DATABASE OFF CACHE BOOL "Build the UltraDatabase data-access library")
    set(ULTRACANVAS_USE_VIRTUALFS OFF CACHE BOOL "Build the VirtualFS module and the UltraCanvas bridge to it")
    # UltraNet works on Android (Linux TLS/proxy sources + mandatory c-ares)
    # but needs curl/openssl/c-ares in the sysroot; opt in explicitly.
    set(ULTRACANVAS_ENABLE_NET OFF CACHE BOOL "Build the UltraNet networking library")
    # ChatCube for Android (libChatCube.so, Apps/ChatCube/android/) is built
    # once UltraNet and UltraDatabase are switched on, against the sysroot's
    # chatcube feature (scripts/android-bootstrap-sysroot.sh --with-chatcube).
    # Its providers are linked into the app library, not loaded as modules,
    # and two of them cannot run there: Telegram's TDLib is a desktop library
    # the configure would fetch, and Matrix's end-to-end encryption is a Rust
    # crate with no Android cross-build yet (Matrix itself still builds).
    set(ULTRAIM_FETCH_TDLIB OFF CACHE BOOL "Telegram provider: download TDLib's prebuilt libtdjson (the tdjson wheel) at configure time")
    set(ULTRAIM_MATRIX_E2EE OFF CACHE BOOL "Matrix provider: end-to-end encryption through vodozemac (requires cargo)")
endif()

# ===== WEBASSEMBLY DEFAULTS (the core library and the demo as a web page) =====
# Cache defaults only (no FORCE), like the Android block: -D on the command
# line still wins. Under emcmake the root builds the core library and
# UltraCanvasDemo.html (see the demo's EMSCRIPTEN block below); the other
# applications and the sibling modules have never been compiled for the
# browser, and most of them cannot be - they are built around sockets
# (UltraNet is forced off in UltraCanvas/CMakeLists.txt), processes, D-Bus,
# the desktop's windows or FFmpeg. VirtualFS stays on: the core's archive
# bridge and FileLoader's decompression are plain C++ and the demo's Filer
# page browses archives through them. The sysroot and the flags are in
# UltraCanvas/OS/WASM/README.md.
if(EMSCRIPTEN)
    # The wasm sysroot for find_package(ZLIB) - VirtualFS below and the
    # Models plugin's FBX reader; see the file.
    include(cmake/UltraCanvasWasmSysroot.cmake)
    # One threading and exception ABI for every archive in the page's link:
    # the sysroot and the core are built -pthread -fwasm-exceptions
    # (UltraCanvas/CMakeLists.txt, WASM branch, where the core passes them on
    # to what links it), and a sibling module compiled before the core
    # without them stops the link - "--shared-memory is disallowed by
    # VirtualFSManager.cpp.o because it was not compiled with 'atomics'".
    # The thread switch is the library's (same name, same default; its own
    # option() then finds the value), declared here because this runs first.
    option(ULTRACANVAS_WASM_THREADS "WebAssembly: build with -pthread (Web Workers)" ON)
    if(ULTRACANVAS_WASM_THREADS)
        add_compile_options(-pthread -fwasm-exceptions)
    else()
        add_compile_options(-fwasm-exceptions)
    endif()
    # The UltraCanvas runtime (UltraCanvas/OS/WASM/runtime): UltraCanvas as
    # one main module that apps load as side modules, from a browser extension
    # or the site. Emscripten's dynamic linking needs every object in the main
    # module position-independent - this whole build, and a sysroot built with
    # WASM_PIC=1 (UltraCanvas/OS/WASM/build-wasm-sysroot.sh). With
    # ULTRACANVAS_WASM_THREADS=OFF the runtime any host can serve, without
    # libvips; with it ON (a sysroot built WASM_THREADS=1 WASM_PIC=1) the
    # runtime with libvips, for a cross-origin-isolated site - see
    # Docs/UltraCanvas/UltraCanvasWasmRuntime.md.
    option(ULTRACANVAS_WASM_DYNAMIC "WebAssembly: build -fPIC, and the UltraCanvas runtime that loads apps as side modules" OFF)
    if(ULTRACANVAS_WASM_DYNAMIC)
        add_compile_options(-fPIC)
    endif()
    set(BUILD_TEXTER_APP OFF CACHE BOOL "Build the texter application")
    set(BUILD_ULTRAFILER_APP OFF CACHE BOOL "Build the UltraFiler file manager application")
    set(BUILD_ULTRAVIEWER_APP OFF CACHE BOOL "Build the UltraViewer universal media viewer application")
    set(BUILD_ULTRAPAINT_APP OFF CACHE BOOL "Build the UltraPaint bitmap editor application")
    set(BUILD_ARTCREATOR_APP OFF CACHE BOOL "Build the ArtCreator vector drawing editor application")
    set(BUILD_ULTRAAI_APP OFF CACHE BOOL "Build the UltraAI dashboard demo application")
    set(BUILD_ULTRAAI_MODULE OFF CACHE BOOL "Build the UltraAI module (interfaces, registry, adapters)")
    set(BUILD_CSSLAYOUT_TESTS OFF CACHE BOOL "Build the CSSLayout non-UI test harness")
    set(ULTRACANVAS_USE_VIDEOFX OFF CACHE BOOL "Build the VideoFX video editing / conversion module")
    set(BUILD_ULTRACLOUD OFF CACHE BOOL "Build the UltraCloud module")
    set(BUILD_SMARTHOME OFF CACHE BOOL "Build the Smart Home module")
    set(BUILD_ULTRAMAIL OFF CACHE BOOL "Build the UltraMail application")
    set(BUILD_EMAILCLEANER OFF CACHE BOOL "Build the EmailCleaner application")
    set(BUILD_ULTRASOCIAL OFF CACHE BOOL "Build the UltraSocial application")
    set(BUILD_ULTRAFIBU OFF CACHE BOOL "Build the UltraFIBU accounting application")
    set(BUILD_ULTRACLEANER OFF CACHE BOOL "Build the UltraCleaner application")
    set(BUILD_ULTRACANVASSTART OFF CACHE BOOL "Build the UltraCanvasStart application")
    set(BUILD_ULTRASTORE OFF CACHE BOOL "Build the UltraStore application")
    set(BUILD_ULTRASTOREADMIN OFF CACHE BOOL "Build the UltraStoreAdmin application")
    set(BUILD_ULTRAAISERVERADMIN OFF CACHE BOOL "Build the UltraAI ServerAdmin application")
    set(BUILD_UOS_SETTINGS OFF CACHE BOOL "Build the UOS-Settings application")
    set(BUILD_UOS_LOCALISATION OFF CACHE BOOL "Build the UOS-Localisation application")
    set(BUILD_ULTRAOFFICE OFF CACHE BOOL "Build the UltraOffice application")
    set(BUILD_ULTRACLAUDE OFF CACHE BOOL "Build the UltraClaude application")
    set(BUILD_ULTRANETMONITOR OFF CACHE BOOL "Build the UltraNetMonitor application")
    set(BUILD_ULTRADBADMIN OFF CACHE BOOL "Build the UltraDBAdmin application")
    set(BUILD_ULTRAWEB OFF CACHE BOOL "Build the UltraWeb browser")
    set(BUILD_ULTRADESKTOP OFF CACHE BOOL "Build the UltraDesktop application")
    set(BUILD_ULTRACLIPBOARD OFF CACHE BOOL "Build the UltraClipboard application")
    set(BUILD_ULTRANOTIFICATIONS OFF CACHE BOOL "Build the UltraNotifications application")
    set(BUILD_ULTRASNIP OFF CACHE BOOL "Build the UltraSnip application")
    set(BUILD_ULTRATODO OFF CACHE BOOL "Build the UltraToDo application")
    set(BUILD_ULTRAALBUM OFF CACHE BOOL "Build the UltraAlbum application")
    set(BUILD_FONTFINDER OFF CACHE BOOL "Build the FontFinder application")
    set(BUILD_ULTRACHARMAP OFF CACHE BOOL "Build the UltraCharMap application")
    set(BUILD_QRREADER OFF CACHE BOOL "Build the QRreader application")
    set(BUILD_ULTRAVIDEO OFF CACHE BOOL "Build the UltraVideo application")
    set(BUILD_DEVICEEXPLORER OFF CACHE BOOL "Build the DeviceExplorer application")
    set(BUILD_ULTRADRIVERS OFF CACHE BOOL "Build the UltraDrivers application")
    set(BUILD_ULTRAAUTHENTICATOR OFF CACHE BOOL "Build the UltraAuthenticator application")
    set(BUILD_ULTRAACCOUNT OFF CACHE BOOL "Build the UltraAccount application")
    set(BUILD_ULTRAPASSWORD OFF CACHE BOOL "Build the UltraPassword application")
    set(BUILD_ANCHORPOINT OFF CACHE BOOL "Build the AnchorPoint application")
    set(BUILD_ULTRAWIN_MANAGER OFF CACHE BOOL "Build the UltraWin Manager application")
    set(BUILD_ULTRAWIN_SETUP OFF CACHE BOOL "Build the ultrawin-setup CLI tool")
    set(BUILD_ULTRAMSG_CLI OFF CACHE BOOL "Build the ultramsg command-line tool")
endif()

# ===== iOS DEFAULTS (the core library and the demo) =====
# Cache defaults only (no FORCE), like the Android and WebAssembly blocks: -D
# on the command line still wins. Phase 2 of
# Docs/UltraCanvas/iOSPortInvestigation.md: the core library and DemoApp (as
# an .app for the simulator) against the static sysroot
# scripts/ios-bootstrap-sysroot.sh builds. Every other application, the sibling
# modules and the plug-ins wait: most need a dependency the sysroot does not
# have yet (MuPDF, tesseract, libarchive, SQLite, OpenSSL), a process to spawn
# (which iOS does not allow) or a dlopen'ed module (which it does not load).
# UltraNet's plug-ins are switched off in UltraCanvas/CMakeLists.txt's iOS
# branch, where the core decides them; audio and video are on.
# UltraNet and GL surfaces are off below unless asked for
# (-DULTRACANVAS_ENABLE_NET=ON, -DULTRACANVAS_ENABLE_GL=ON): they need the
# sysroot's net and gl features (scripts/ios-bootstrap-sysroot.sh --with-net
# --with-gl), as Android's UltraNet does.
if(IOS)
    add_compile_definitions(ULTRACANVAS_IOS=1)
    # The bundle identifiers' prefix: a device build is signed with a
    # provisioning profile whose app id must match (OS/iOS/README.md,
    # "A device"), so a developer gives their own here.
    set(ULTRACANVAS_IOS_BUNDLE_PREFIX "org.ultraos" CACHE STRING
        "Prefix of the iOS apps' bundle identifiers (e.g. com.example)")
    # The privacy manifest (OS/iOS/packaging/PrivacyInfo.xcprivacy) into an
    # app bundle's root, after each link: App Store Connect refuses an app
    # whose required-reason APIs it does not explain.
    function(ultracanvas_ios_privacy_manifest target)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy
                "${CMAKE_SOURCE_DIR}/UltraCanvas/OS/iOS/packaging/PrivacyInfo.xcprivacy"
                "$<TARGET_BUNDLE_DIR:${target}>/PrivacyInfo.xcprivacy"
            VERBATIM)
    endfunction()
    # The home screen icon, from a picture of any size: an asset catalog
    # compiled into the bundle by actool after each link, as Xcode would
    # (scripts/ios-app-icon.sh).
    function(ultracanvas_ios_app_icon target icon)
        if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
            set(_platform iphonesimulator)
        else()
            set(_platform iphoneos)
        endif()
        set(_minimum "${CMAKE_OSX_DEPLOYMENT_TARGET}")
        if(NOT _minimum)
            set(_minimum 16.0)
        endif()
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND bash "${CMAKE_SOURCE_DIR}/scripts/ios-app-icon.sh" "${icon}"
                "$<TARGET_BUNDLE_DIR:${target}>" "${_platform}" "${_minimum}"
            VERBATIM)
    endfunction()
    # The build number of the iOS apps (CFBundleVersion). App Store Connect
    # takes each number once per version, so CI gives every run its own
    # (ios-build.yml); empty leaves it the version, which is right for a
    # build that is not uploaded.
    set(ULTRACANVAS_IOS_BUILD_NUMBER "" CACHE STRING
        "Build number of the iOS apps (CFBundleVersion); empty: the version")
    # The Info.plist keys Xcode writes into every app it builds and a Ninja
    # build lacks - the SDK and Xcode that built it, its platform, the oldest
    # iOS it runs on - after each link (scripts/ios-bundle-keys.sh): App
    # Store Connect refuses an upload without them.
    # A release build's program without its symbol table, as an Xcode
    # archive ships it (STRIP_STYLE all): ChatCube's falls from 70.8 to 54.6
    # MB. On iOS everything is linked into the app and no module is loaded
    # that binds to its symbols, so all of them go - unlike the macOS
    # packager's `strip -S -x` (package-macos.sh), which keeps the globals its
    # LaTeX module binds to. The unstripped program is kept first, beside the
    # build, as <build>/ios-symbols/<target>, which `atos` and a crash report
    # are read against. Debug builds keep their symbols.
    function(ultracanvas_ios_strip target)
        if(NOT CMAKE_BUILD_TYPE MATCHES "^(Release|MinSizeRel)$")
            return()
        endif()
        set(_strip "${CMAKE_STRIP}")
        if(NOT _strip)
            set(_strip strip)
        endif()
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/ios-symbols"
            COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:${target}>"
                "${CMAKE_BINARY_DIR}/ios-symbols/${target}"
            COMMAND "${_strip}" "$<TARGET_FILE:${target}>"
            VERBATIM)
    endfunction()
    function(ultracanvas_ios_bundle_keys target)
        if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
            set(_platform iphonesimulator)
        else()
            set(_platform iphoneos)
        endif()
        set(_minimum "${CMAKE_OSX_DEPLOYMENT_TARGET}")
        if(NOT _minimum)
            set(_minimum 16.0)
        endif()
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND bash "${CMAKE_SOURCE_DIR}/scripts/ios-bundle-keys.sh"
                "$<TARGET_BUNDLE_DIR:${target}>" "${_platform}" "${_minimum}"
                "${ULTRACANVAS_IOS_BUILD_NUMBER}"
            VERBATIM)
        # Every app gets these keys, and so every app is stripped as Xcode
        # would strip it.
        ultracanvas_ios_strip(${target})
    endfunction()
    # ChatCube for iPhone and iPad (ChatCube.app; Apps/ChatCube/ios/README.md)
    # when asked for: -DBUILD_CHATCUBE=ON against the sysroot's chatcube
    # feature (scripts/ios-bootstrap-sysroot.sh --with-chatcube: SQLite,
    # libsodium, Opus, and UltraNet's libraries). It switches on what it is
    # built on - UltraDatabase, UltraRTC and UltraIM, below - and needs
    # -DULTRACANVAS_ENABLE_NET=ON. Its providers are linked into the app, as
    # on Android; Telegram's TDLib and Matrix's end-to-end encryption (a Rust
    # crate) have no iOS build, and Signal is a program ChatCube would start.
    set(BUILD_CHATCUBE OFF CACHE BOOL "Build the ChatCube messenger")
    set(ULTRAIM_FETCH_TDLIB OFF CACHE BOOL "Telegram provider: download TDLib's prebuilt libtdjson (the tdjson wheel) at configure time")
    set(ULTRAIM_MATRIX_E2EE OFF CACHE BOOL "Matrix provider: end-to-end encryption through vodozemac (requires cargo)")
    set(BUILD_ULTRAPRESS OFF CACHE BOOL "Build the UltraPress engine and command line")
    set(BUILD_ULTRASITE OFF CACHE BOOL "Build the UltraSite module")
    set(BUILD_ULTRAWEB_RUNTIME OFF CACHE BOOL "Build the UltraWeb runtime, extension and sample site for browsers")
    set(BUILD_ULTRALOCALISATION_DRAFT OFF CACHE BOOL "Build the ultralocalisation-draft tool")
    set(BUILD_TEXTER_APP OFF CACHE BOOL "Build the texter application")
    # UltraFiler is an iOS app too (UltraFiler.app, below): the files in its
    # container and those the Files app hands it.
    set(BUILD_ULTRAFILER_APP ON CACHE BOOL "Build the UltraFiler file manager application")
    set(BUILD_ULTRAVIEWER_APP OFF CACHE BOOL "Build the UltraViewer universal media viewer application")
    set(BUILD_ULTRAPAINT_APP OFF CACHE BOOL "Build the UltraPaint bitmap editor application")
    set(BUILD_ARTCREATOR_APP OFF CACHE BOOL "Build the ArtCreator vector drawing editor application")
    set(BUILD_ULTRAAI_APP OFF CACHE BOOL "Build the UltraAI dashboard demo application")
    set(BUILD_ULTRAAI_MODULE OFF CACHE BOOL "Build the UltraAI module (interfaces, registry, adapters)")
    set(BUILD_CSSLAYOUT_TESTS OFF CACHE BOOL "Build the CSSLayout non-UI test harness")
    set(BUILD_ULTRACLOUD OFF CACHE BOOL "Build the UltraCloud module")
    set(BUILD_SMARTHOME OFF CACHE BOOL "Build the Smart Home module")
    set(BUILD_SMARTHOME_CENTER OFF CACHE BOOL "Build the SmartHome Center application")
    set(BUILD_ULTRAMAIL OFF CACHE BOOL "Build the UltraMail application")
    set(BUILD_EMAILCLEANER OFF CACHE BOOL "Build the EmailCleaner application")
    set(BUILD_ULTRASOCIAL OFF CACHE BOOL "Build the UltraSocial application")
    set(BUILD_ULTRAFIBU OFF CACHE BOOL "Build the UltraFIBU accounting application")
    set(BUILD_ULTRACLEANER OFF CACHE BOOL "Build the UltraCleaner application")
    set(BUILD_ULTRACANVASSTART OFF CACHE BOOL "Build the UltraCanvasStart application")
    set(BUILD_ULTRASTORE OFF CACHE BOOL "Build the UltraStore application")
    set(BUILD_ULTRASTOREADMIN OFF CACHE BOOL "Build the UltraStoreAdmin application")
    set(BUILD_ULTRAAISERVERADMIN OFF CACHE BOOL "Build the UltraAI ServerAdmin application")
    set(BUILD_UOS_SETTINGS OFF CACHE BOOL "Build the UOS-Settings application")
    set(BUILD_UOS_LOCALISATION OFF CACHE BOOL "Build the UOS-Localisation application")
    set(BUILD_ULTRACLAUDE OFF CACHE BOOL "Build the UltraClaude application")
    set(BUILD_ULTRANETMONITOR OFF CACHE BOOL "Build the UltraNetMonitor application")
    set(BUILD_ULTRADBADMIN OFF CACHE BOOL "Build the UltraDBAdmin application")
    set(BUILD_ULTRAWEB OFF CACHE BOOL "Build the UltraWeb browser")
    set(BUILD_ULTRADESKTOP OFF CACHE BOOL "Build the UltraDesktop application")
    set(BUILD_ULTRACLIPBOARD OFF CACHE BOOL "Build the UltraClipboard application")
    set(BUILD_ULTRANOTIFICATIONS OFF CACHE BOOL "Build the UltraNotifications application")
    set(BUILD_ULTRASNIP OFF CACHE BOOL "Build the UltraSnip application")
    set(BUILD_ULTRATODO OFF CACHE BOOL "Build the UltraToDo application")
    set(BUILD_ULTRAALBUM OFF CACHE BOOL "Build the UltraAlbum application")
    set(BUILD_FONTFINDER OFF CACHE BOOL "Build the FontFinder application")
    set(BUILD_ULTRACHARMAP OFF CACHE BOOL "Build the UltraCharMap application")
    # QRreader is one too (QRreader.app, Apps/QRreader/ios/README.md): the
    # camera, the photo library and what other apps hand it.
    set(BUILD_QRREADER ON CACHE BOOL "Build the QRreader application")
    set(BUILD_ULTRAVIDEO OFF CACHE BOOL "Build the UltraVideo application")
    set(BUILD_DEVICEEXPLORER OFF CACHE BOOL "Build the DeviceExplorer application")
    set(BUILD_ULTRADRIVERS OFF CACHE BOOL "Build the UltraDrivers application")
    set(BUILD_ULTRAAUTHENTICATOR OFF CACHE BOOL "Build the UltraAuthenticator application")
    set(BUILD_ULTRAACCOUNT OFF CACHE BOOL "Build the UltraAccount application")
    set(BUILD_ULTRAPASSWORD OFF CACHE BOOL "Build the UltraPassword application")
    set(BUILD_ANCHORPOINT OFF CACHE BOOL "Build the AnchorPoint application")
    set(BUILD_ULTRAWIN_MANAGER OFF CACHE BOOL "Build the UltraWin Manager application")
    set(BUILD_ULTRAWIN_SETUP OFF CACHE BOOL "Build the ultrawin-setup CLI tool")
    set(BUILD_ULTRAMSG_CLI OFF CACHE BOOL "Build the ultramsg command-line tool")
    set(ULTRACANVAS_USE_VIDEOFX OFF CACHE BOOL "Build the VideoFX video editing / conversion module")
    set(ULTRACANVAS_USE_VIRTUALFS OFF CACHE BOOL "Build the VirtualFS module and the UltraCanvas bridge to it")
    set(ULTRACANVAS_ENABLE_DATABASE ${BUILD_CHATCUBE} CACHE BOOL "Build the UltraDatabase data-access library")
    set(ULTRACANVAS_ENABLE_ULTRAWIN OFF CACHE BOOL "Build the UltraWin Windows-app compatibility library")
    set(ULTRACANVAS_ENABLE_WASM_HOST OFF CACHE BOOL "Run WebAssembly modules through wasmtime (WasmHost, UltraWeb)")
    set(ULTRACANVAS_ENABLE_ULTRAMESSAGE OFF CACHE BOOL "Build the UltraMessage message-channel library")
    # On with ChatCube (BUILD_CHATCUBE above), which is built on them.
    set(ULTRACANVAS_ENABLE_ULTRARTC ${BUILD_CHATCUBE} CACHE BOOL "Build the UltraRTC real-time communication library")
    set(ULTRACANVAS_ENABLE_ULTRAIM ${BUILD_CHATCUBE} CACHE BOOL "Build the UltraIM instant-messaging library")
    # OpenSSL, c-ares and curl come with the sysroot's net feature only.
    set(ULTRACANVAS_ENABLE_NET OFF CACHE BOOL "Build the UltraNet networking library")
    # GL surfaces need ANGLE, the sysroot's gl feature (--with-gl).
    set(ULTRACANVAS_ENABLE_GL OFF CACHE BOOL "Enable OpenGL 3D surface support")
    # Audio stays at its ON default: miniaudio is vendored and plays through
    # Core Audio, which every iOS has (UltraCanvas/CMakeLists.txt).
    set(ULTRACANVAS_PLUGIN_LATEX OFF CACHE BOOL "Build LaTeX math plugin (embedded MicroTeX)")
    set(ULTRACANVAS_PLUGIN_CDR OFF CACHE BOOL "Build CDR plugin (requires libcdr)")
    set(ULTRACANVAS_PLUGIN_XAR OFF CACHE BOOL "Build XARA plugin")
    set(ULTRACANVAS_PLUGIN_EPS OFF CACHE BOOL "Build EPS (PostScript) plugin")
    set(ULTRACANVAS_PLUGIN_VECTOR OFF CACHE BOOL "Build Vector plugin")
    set(ULTRACANVAS_PLUGIN_PDF OFF CACHE BOOL "Build PDF plugin (requires MuPDF / libmupdf-dev)")
    set(ULTRACANVAS_PLUGIN_OCR OFF CACHE BOOL "Build OCR plugin (requires tesseract + leptonica)")
    set(ULTRACANVAS_PLUGIN_VECTORIZER OFF CACHE BOOL "Build Vectorizer plugin (raster→SVG via VTracer; requires cargo)")
    set(ULTRACANVAS_PLUGIN_MODELS OFF CACHE BOOL "Build 3D model formats plugin (3DS, OBJ, PLY, DXF 3D, STEP, Alembic, COLLADA, .blend)")
endif()

# ===== BUILD OPTIONS =====
option(BUILD_TEXTER_APP "Build the texter application" ON)
option(BUILD_ULTRAFILER_APP "Build the UltraFiler file manager application" ON)
option(BUILD_ULTRAVIEWER_APP "Build the UltraViewer universal media viewer application" ON)
option(BUILD_ULTRAPAINT_APP "Build the UltraPaint bitmap editor application" ON)
option(BUILD_ARTCREATOR_APP "Build the ArtCreator vector drawing editor application" ON)
option(BUILD_FILEMANAGER_APP "Build the file manager application" OFF) # OFF: source files not yet committed
option(BUILD_DEMO_APP "Build the demo application" ON)
option(BUILD_ULTRAAI_APP "Build the UltraAI dashboard demo application" ON)
option(BUILD_ULTRAAI_MODULE "Build the UltraAI module (interfaces, registry, adapters)" ON)
option(BUILD_CSSLAYOUT_TESTS "Build the CSSLayout non-UI test harness" ON)
option(BUILD_TESTS "Build unit tests" OFF)
option(ULTRACANVAS_BUILD_NET_TESTS "Build the UltraNet test suite" OFF)
option(ULTRACANVAS_PLUGIN_CDR "Build CDR plugin (requires libcdr)" ON)
option(ULTRACANVAS_PLUGIN_XAR "Build XARA plugin" ON)
option(ULTRACANVAS_PLUGIN_EPS "Build EPS (PostScript) plugin" ON)
option(ULTRACANVAS_ENABLE_AUDIO "Build audio backend" ON)
# ON like the other format plugins. It needs libvips, zlib and tinyxml2, which
# are core's own dependencies, so it costs no new one - and off by default it
# took DXF, the DWG family, EMF and WMF out of every build made the ordinary
# way, CI's included, so a file manager could not read a drawing however it
# registered its plugins. (The Android phase-1 block above still forces it
# off: libvips is not in that sysroot, and this plugin needs it.)
option(ULTRACANVAS_PLUGIN_VECTOR "Build Vector plugin" ON)
option(ULTRACANVAS_PLUGIN_PDF "Build PDF plugin (requires MuPDF / libmupdf-dev)" ON)
option(ULTRACANVAS_PLUGIN_OCR "Build OCR plugin (requires tesseract + leptonica)" ON)
option(ULTRACANVAS_PLUGIN_VECTORIZER "Build Vectorizer plugin (raster→SVG via VTracer; requires cargo)" ON)
option(ULTRACANVAS_USE_VIRTUALFS "Build the VirtualFS module and the UltraCanvas bridge to it" ON)
# VideoFX always builds; FFmpeg (found by pkg-config) turns its engine on,
# otherwise the same API is a stub returning VideoFXResult::NotAvailable.
option(ULTRACANVAS_USE_VIDEOFX "Build the VideoFX video editing / conversion module" ON)

include(FetchContent)
include(cmake/UltraCanvasAppIcon.cmake)
include(cmake/UltraCanvasWinManifest.cmake)
include(cmake/UltraCanvasWindowsGuiApp.cmake)
include(cmake/UltraCanvasSingleInstance.cmake)
include(cmake/UltraCanvasLocale.cmake)

# ===== FIND REQUIRED PACKAGES =====
find_package(PkgConfig REQUIRED)

# ===== BUILD VIRTUALFS MODULE =====
# Independent sibling module; UltraCanvas consumes it through
# UltraCanvasVirtualFSBridge (added inside UltraCanvas/CMakeLists.txt
# when the VirtualFS target exists).
if(ULTRACANVAS_USE_VIRTUALFS)
    message(STATUS "")
    message(STATUS "── Building VirtualFS Module ──")
    add_subdirectory(VirtualFS)
endif()

# ===== BUILD VIDEOFX MODULE =====
# Independent sibling module (video probing, frames, trim / effects / join /
# export on FFmpeg). Nothing in the core links it; applications and Tests/ do.
if(ULTRACANVAS_USE_VIDEOFX)
    message(STATUS "")
    message(STATUS "── Building VideoFX Module ──")
    add_subdirectory(VideoFX)
endif()

# ===== BUILD ULTRACANVAS CORE LIBRARY =====
message(STATUS "")
message(STATUS "── Building UltraCanvas Core Library ──")
# The demo's chart pages use the typed factories of these selectable charts,
# so the demo build declares its chart set (chart engine proposal §12.11).
# A -DULTRACANVAS_CHARTS=... on the command line still wins (cache-first).
if(BUILD_DEMO_APP)
    set(ULTRACANVAS_CHARTS "ParallelCoordinate" CACHE STRING
        "Selectable charts linked into the library: 'all', empty, or a ;-list of keys")
endif()

# Which platform backends the library compiles (ULTRACANVAS_HAS_NATIVE_* and
# friends). Decided HERE, above every add_subdirectory, because the library and
# Tests/ are sibling scopes and both must agree - see the module.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/UltraCanvasPlatformFeatures.cmake")

# A build machine's private OAuth settings (the sign-in service UltraNet is
# built with), kept out of the repository - see cmake/oauth.local.cmake.example.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/oauth.local.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/oauth.local.cmake")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/oauth.local.cmake")
endif()

add_subdirectory(UltraCanvas)

# An application that uses a selectable widget's typed API (its class, its
# Create function, its style) needs that widget compiled into the core: a
# runtime module (ULTRACANVAS_WIDGETS, UltraCanvas/CMakeLists.txt "WIDGET
# SYSTEM") is reached only by name. Stops the configure, naming the widgets
# and the way out, when an application that is built would not link.
function(ultracanvas_require_widgets build_flag app_name)
    if(NOT ${build_flag})
        return()
    endif()
    get_property(compiled_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
    set(missing "")
    foreach(widget IN LISTS ARGN)
        if(NOT widget IN_LIST compiled_in)
            list(APPEND missing ${widget})
        endif()
    endforeach()
    if(missing)
        string(REPLACE ";" ", " missing_text "${missing}")
        message(FATAL_ERROR "${app_name} needs ${missing_text} compiled into the core: add "
            "them to ULTRACANVAS_WIDGETS (or use 'all'), or configure with -D${build_flag}=OFF")
    endif()
endfunction()
ultracanvas_require_widgets(BUILD_DEMO_APP DemoApp
    VideoTimeline Slideshow Album ColorPaletteManager VectorCanvas MediaViewer ProfilePicture)
ultracanvas_require_widgets(BUILD_ULTRAPAINT_APP UltraPaint ColorPaletteManager)
ultracanvas_require_widgets(BUILD_ARTCREATOR_APP ArtCreator ColorPaletteManager VectorCanvas)
ultracanvas_require_widgets(BUILD_ULTRAFILER_APP UltraFiler MediaViewer)
ultracanvas_require_widgets(BUILD_ULTRAVIEWER_APP UltraViewer MediaViewer)

# ===== WEBASSEMBLY DEMOS =====
# The browser validation apps under UltraCanvas/OS/WASM/demo/ (wasm-demo and
# the ultraos.eu front page) are ordinary UltraCanvas applications: built here
# natively they run on the desktop, so a page can be looked at before the
# hour-long wasm pipeline (wasm-build.yml) runs; built here under emcmake they
# are pages beside UltraCanvasDemo.html, from the one library build (that is
# what wasm-build.yml does). Off by default; emcmake also builds them from
# their own directory (see UltraCanvas/OS/WASM/README.md).
option(BUILD_WASM_DEMOS "Build the WebAssembly demo apps (as desktop applications natively, as pages under emcmake)" OFF)
if(BUILD_WASM_DEMOS)
    message(STATUS "")
    message(STATUS "── Building WebAssembly demos ──")
    add_subdirectory(UltraCanvas/OS/WASM/demo)
endif()

# The UltraCanvas runtime for browsers and its sample app, under emcmake
# with ULTRACANVAS_WASM_DYNAMIC (see the WebAssembly defaults block above).
if(EMSCRIPTEN AND ULTRACANVAS_WASM_DYNAMIC)
    message(STATUS "")
    message(STATUS "── Building the UltraCanvas runtime for browsers ──")
    add_subdirectory(UltraCanvas/OS/WASM/runtime)
endif()

# ===== BUILD ULTRAAI MODULE =====
# Sibling module — capability interfaces + registry + adapters. Built on
# its own switch so libraries and apps can link UltraAI_Core without
# dragging in the dashboard demo app (and vice versa).
if(BUILD_ULTRAAI_MODULE AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/UltraAI/CMakeLists.txt")
    message(STATUS "")
    message(STATUS "── Building UltraAI Module ──")
    # In-tree builds hand UltraAI the UltraNet target by default so the
    # adapter-shared library gets its UltraNetTransport; -DULTRAAI_USE_ULTRANET
    # on the command line still wins (cache-first).
    if(TARGET UltraNet)
        set(ULTRAAI_USE_ULTRANET ON CACHE BOOL
            "Enable adapters that depend on UltraNet")
    endif()
    if(TARGET UltraVault)
        set(ULTRAAI_USE_ULTRAVAULT ON CACHE BOOL
            "Enable UltraVault credential lookup")
    endif()
    # The module's own suite (mock adapters, routing, the cloud adapters
    # over scripted transports, the local runtime against a fake engine)
    # registers with CTest when asked, like every other suite.
    option(ULTRACANVAS_BUILD_ULTRAAI_TESTS "Build the UltraAI test suite" OFF)
    if(ULTRACANVAS_BUILD_ULTRAAI_TESTS)
        enable_testing()   # must be the top-level call, as for every other suite
        set(ULTRAAI_BUILD_TESTS ON CACHE BOOL "Build UltraAI unit tests" FORCE)
    endif()
    add_subdirectory(UltraAI)
endif()
    
# ===== ULTRACLOUD =====
# Cloud storage accounts, providers and share links, shared by every app
# (Mail attaches links, Filer uploads and shares, Social hosts media). The
# engine needs UltraDatabase (+ UltraNet for HTTP); the dialogs need the UI.
option(BUILD_ULTRACLOUD "Build the UltraCloud module" ON)
if(BUILD_ULTRACLOUD AND TARGET UltraDatabase)
    add_subdirectory(UltraCloud)
endif()

# ===== SMART HOME =====
# Devices, rooms, scenes and automations for the connected home. The engine and
# the public facade always build; the dashboard widgets follow the UltraCanvas
# UI library. Every protocol backend is off by default and stays that way until
# its vendor SDK is vendored — see SmartHome/STATUS.md.
option(BUILD_SMARTHOME "Build the Smart Home module" ON)
option(ULTRACANVAS_BUILD_SMARTHOME_TESTS "Build the Smart Home test suite" OFF)
# BUILD_TESTS (CI's Linux row) builds it too: the suite is headless apart from
# the widget test's device controls, which skip without a display.
if(BUILD_TESTS)
    set(ULTRACANVAS_BUILD_SMARTHOME_TESTS ON)
endif()
if(BUILD_SMARTHOME)
    if(ULTRACANVAS_BUILD_SMARTHOME_TESTS)
        enable_testing()   # must be the top-level call, as for every other suite
    endif()
    add_subdirectory(SmartHome)
endif()

# ===== ULTRAMAIL =====
# The mail application. Phase 1 builds the headless engine (LocalStore on
# UltraDatabase); UI targets are added in later phases. Enabled by default
# whenever UltraDatabase is available.
option(BUILD_ULTRAMAIL "Build the UltraMail application" ON)
# UltraMail shows files in UltraCanvasMediaViewer, by its classes.
ultracanvas_require_widgets(BUILD_ULTRAMAIL UltraMail MediaViewer)
if(BUILD_ULTRAMAIL AND TARGET UltraDatabase)
    add_subdirectory(Apps/UltraMail)
endif()

# ===== EMAILCLEANER =====
# Loads several mail accounts into an analysis database and maps who sends
# what, when. Builds on the UltraMail engine (accounts + cached bodies), so it
# is added after it and only when that target exists.
option(BUILD_EMAILCLEANER "Build the EmailCleaner application" ON)
# EmailCleaner shows files in UltraCanvasMediaViewer, by its classes.
ultracanvas_require_widgets(BUILD_EMAILCLEANER EmailCleaner MediaViewer)
if(BUILD_EMAILCLEANER AND TARGET UltraMailEngine)
    add_subdirectory(Apps/EmailCleaner)
endif()

# ===== ULTRASOCIAL =====
# Cross-posting to social networks. Phase 1 builds the headless engine
# (connectors + store + composer); UI targets are added in later phases.
option(BUILD_ULTRASOCIAL "Build the UltraSocial application" ON)
if(BUILD_ULTRASOCIAL AND TARGET UltraDatabase)
    add_subdirectory(Apps/UltraSocial)
endif()

# ===== ULTRAFIBU =====
# German double-entry accounting: DATEV, UStVA/ELSTER, One-Stop-Shop, a fiscal
# year with a free start date. Phase A1 builds the headless engine and the
# UltraFIBU CLI on top of it; the German UI follows once the framework has a
# data grid (Docs/Research/UltraFIBUDesignProposal.md).
# Off for the moment: UltraFIBU is not built and not in the distribution
# packages. -DBUILD_ULTRAFIBU=ON builds it again. The engine test suite
# (ULTRACANVAS_BUILD_ULTRAFIBU_TESTS) compiles the engine sources itself and
# still runs without it.
option(BUILD_ULTRAFIBU "Build the UltraFIBU accounting application" OFF)
if(BUILD_ULTRAFIBU AND TARGET UltraDatabase)
    add_subdirectory(Apps/UltraFIBU)
endif()

# ===== ULTRASITE =====
# The HTML + JavaScript output of a website: routes in, a folder of styled
# pages, a hashed stylesheet and hashed script modules out
# (Docs/Modules/UltraSite/README.md). UltraPress and the UltraStore admin
# backend publish through it. Headless; links the core library.
option(BUILD_ULTRASITE "Build the UltraSite module" ON)
if(BUILD_ULTRASITE AND ULTRACANVAS_LIBRARY AND TARGET ${ULTRACANVAS_LIBRARY})
    add_subdirectory(UltraSite)
endif()

# ===== ULTRAPRESS =====
# The website and shop builder that publishes WebAssembly or HTML +
# JavaScript (Docs/Research/UltraPressDesignProposal.md, the HTML output
# through UltraSite). Phase 1 begins with the
# headless engine and the `UltraPress` command line; the editor and the
# renderer follow. The engine links the core for UltraCanvasJSON and the
# HTMLReader, so it is built wherever the core is.
option(BUILD_ULTRAPRESS "Build the UltraPress engine and command line" ON)
if(BUILD_ULTRAPRESS AND ULTRACANVAS_LIBRARY AND TARGET ${ULTRACANVAS_LIBRARY})
    add_subdirectory(Apps/UltraPress)
endif()

# ===== ULTRACLEANER =====
# Removes the files macOS, Windows and Linux leave behind: temporary files,
# application and browser caches, logs, crash reports, thumbnail databases,
# package-manager downloads, build leftovers and the trash. Builds the
# headless engine plus the GUI application.
option(BUILD_ULTRACLEANER "Build the UltraCleaner application" ON)
if(BUILD_ULTRACLEANER)
    message(STATUS "")
    message(STATUS "── Building UltraCleaner ──")
    add_subdirectory(Apps/UltraCleaner)
endif()

# ===== ULTRACANVASSTART =====
# Sets a computer up for UltraCanvas development: detects the platform and
# package manager, checks and installs the development libraries, names the
# matching SDK artifact, writes a project skeleton and explains the AI
# workflow. Headless --check / --plan modes for the terminal and CI.
option(BUILD_ULTRACANVASSTART "Build the UltraCanvasStart application" ON)
if(BUILD_ULTRACANVASSTART)
    message(STATUS "")
    message(STATUS "── Building UltraCanvasStart ──")
    add_subdirectory(Apps/UltraCanvasStart)
endif()

# ===== UOS-SETTINGS =====
# The ULTRA OS settings application: settings that belong to the system rather
# than to one application, starting with where the file dialogs of all
# applications open (FileDialog.conf, UltraCanvasFileDialogSettings.h).
option(BUILD_UOS_SETTINGS "Build the UOS-Settings application" ON)
if(BUILD_UOS_SETTINGS)
    message(STATUS "")
    message(STATUS "── Building UOS-Settings ──")
    add_subdirectory(Apps/UOSSettings)
endif()

# ===== UOS-LOCALISATION =====
# The ULTRA OS translation editor: every set an application's texts come
# from in one grid, for any application and any language, in a window of
# its own (UltraCanvasLocalisationEditor). Formerly UOS-Settings' Language >
# Translations page.
option(BUILD_UOS_LOCALISATION "Build the UOS-Localisation application" ON)
if(BUILD_UOS_LOCALISATION)
    message(STATUS "")
    message(STATUS "── Building UOS-Localisation ──")
    add_subdirectory(Apps/UOSLocalisation)
endif()

# ===== ULTRAOFFICE =====
# Documents, spreadsheets and presentations in one window: a tab per file,
# marked with its kind, and the toolbar of the tab that is open
# (UltraCanvasRichTextEdit, UltraCanvasSpreadsheet, UltraCanvasMediaViewer).
option(BUILD_ULTRAOFFICE "Build the UltraOffice application" ON)
if(BUILD_ULTRAOFFICE)
    message(STATUS "")
    message(STATUS "── Building UltraOffice ──")
    add_subdirectory(Apps/UltraOffice)
endif()

# ===== ULTRACLAUDE =====
# A chat window for Claude on a Claude Pro / Max subscription: it runs the
# official Claude Code CLI as a child process and shows its streamed output,
# with a sign-in page that hands login to the CLI (claude auth login).
# Off: UltraClaude is not built by default and not in the distribution
# packages. -DBUILD_ULTRACLAUDE=ON builds it again (with its
# UltraClaudeProxyEnvironmentTest); CI builds it on a pull request labelled
# ci:UltraClaude (.github/ci-apps.json).
option(BUILD_ULTRACLAUDE "Build the UltraClaude application" OFF)
if(BUILD_ULTRACLAUDE)
    message(STATUS "")
    message(STATUS "── Building UltraClaude ──")
    add_subdirectory(Apps/UltraClaude)
endif()

# ===== CHATCUBE =====
# The ULTRA OS native messenger on UltraIM: peer-to-peer, end-to-end
# encrypted chat with no account, groups through a relay (Server/ChatCubeRelay).
option(BUILD_CHATCUBE "Build the ChatCube messenger" ON)
# ChatCube shows files in UltraCanvasMediaViewer, by its classes.
ultracanvas_require_widgets(BUILD_CHATCUBE ChatCube MediaViewer ProfilePicture)
if(BUILD_CHATCUBE)
    message(STATUS "")
    message(STATUS "── Building ChatCube ──")
    add_subdirectory(Apps/ChatCube)
endif()

# ===== MOBILEPC =====
# UltraDesktop on a TV or monitor, run by an Android phone: libMobilePC.so
# with UltraDesktop and the applications it starts, on the framework's
# desktop mode (Apps/MobilePC). Android only; elsewhere it says so and stops.
option(BUILD_MOBILEPC "Build MobilePC (Android: UltraDesktop on a TV or monitor)" ON)
if(BUILD_MOBILEPC AND ANDROID)
    message(STATUS "")
    message(STATUS "── Building MobilePC ──")
    add_subdirectory(Apps/MobilePC)
endif()

# ===== ULTRANETMONITOR =====
# Shows which processes hold which network connections, live, from the
# operating system's socket table (the NetworkMonitor module). Headless
# --list / --by-app modes for the command line, plus the GUI.
option(BUILD_ULTRANETMONITOR "Build the UltraNetMonitor application" ON)
if(BUILD_ULTRANETMONITOR)
    message(STATUS "")
    message(STATUS "── Building UltraNetMonitor ──")
    add_subdirectory(Apps/UltraNetMonitor)
endif()

# ===== ULTRADBADMIN =====
# Browse and query the databases UltraDatabase reaches - SQLite files and
# PostgreSQL servers (Docs/Research/UltraDBAdminDesignProposal.md).
option(BUILD_ULTRADBADMIN "Build the UltraDBAdmin application" ON)
if(BUILD_ULTRADBADMIN)
    message(STATUS "")
    message(STATUS "── Building UltraDBAdmin ──")
    add_subdirectory(Apps/UltraDBAdmin)
endif()

# ===== ULTRAWEB =====
# The ULTRA OS browser. This version runs WebAssembly apps that build their UI
# out of UltraCanvas elements (the WasmHost module, on wasmtime); the HTML
# reader and JavaScript follow Docs/UltraWeb/UltraWebProposal.md. A headless
# --check mode starts an app without a window.
option(BUILD_ULTRAWEB "Build the UltraWeb browser" ON)
if(BUILD_ULTRAWEB)
    message(STATUS "")
    message(STATUS "── Building UltraWeb ──")
    add_subdirectory(Apps/UltraWeb)
endif()

# The UltraWeb runtime for ordinary browsers: under emcmake, UltraWeb apps
# run in Chrome or Firefox on UltraCanvas compiled to WebAssembly, installed
# once by a browser extension or served by the site
# (Docs/UltraWeb/UltraWebInTheBrowser.md).
if(EMSCRIPTEN)
    option(BUILD_ULTRAWEB_RUNTIME "Build the UltraWeb runtime, extension and sample site for browsers" ON)
    if(BUILD_ULTRAWEB_RUNTIME)
        message(STATUS "")
        message(STATUS "── Building the UltraWeb runtime ──")
        add_subdirectory(Apps/UltraWeb/browser)
    endif()
endif()

# ===== ULTRADESKTOP =====
# The ULTRA OS desktop: taskbar with the running applications, desktop
# organiser (virtual desktops, Stickerboard, clipboard, screenshot) and the
# info panel with the devices and services, on one screen-sized window under
# everything else. Built on the UltraCanvasDesktopShell module; headless
# --windows / --apps / --devices / --screenshot modes for the command line.
option(BUILD_ULTRADESKTOP "Build the UltraDesktop application" ON)
if(BUILD_ULTRADESKTOP)
    message(STATUS "")
    message(STATUS "── Building UltraDesktop ──")
    add_subdirectory(Apps/UltraDesktop)
endif()

# ===== ULTRACLIPBOARD =====
# The clipboard history of ULTRA OS: everything copied - texts, links,
# colours, images, files - with a thumbnail and Copy / Edit / Delete on every
# entry, search, pins and the history's settings. UltraDesktop records the
# history and opens this from its quick panel (Super+V).
option(BUILD_ULTRACLIPBOARD "Build the UltraClipboard application" ON)
# UltraClipboard shows files in UltraCanvasMediaViewer, by its classes.
ultracanvas_require_widgets(BUILD_ULTRACLIPBOARD UltraClipboard MediaViewer)
if(BUILD_ULTRACLIPBOARD)
    add_subdirectory(Apps/UltraClipboard)
endif()

# ===== ULTRANOTIFICATIONS =====
# The notifications of ULTRA OS after their toast has gone: every
# notification, chat message and mail on the UltraMessage feed, to read,
# search, open and dismiss (UltraCanvasMessageCenter). UltraDesktop's bell
# opens it and shows its unread count.
option(BUILD_ULTRANOTIFICATIONS "Build the UltraNotifications application" ON)
if(BUILD_ULTRANOTIFICATIONS)
    add_subdirectory(Apps/UltraNotifications)
endif()

# ===== ULTRATODO =====
# The task list of ULTRA OS: tasks with a planned end, an estimated time, a
# description and attached files, the most urgent first, a reminder before a
# task has to be started and an alarm at its planned end.
option(BUILD_ULTRATODO "Build the UltraToDo application" ON)
if(BUILD_ULTRATODO)
    add_subdirectory(Apps/UltraToDo)
endif()

# ===== ULTRAALBUM =====
# The photos and videos of a phone by day, month and year: libUltraAlbum.so
# for its APK on Android (Apps/UltraAlbum/android), an executable that reads
# folders on a desktop. iOS and the browser have no photo library backend yet
# (UltraCanvasPhotoLibrary.h), so it is off there.
option(BUILD_ULTRAALBUM "Build the UltraAlbum application" ON)
# UltraAlbum builds the album and the media viewer by their classes.
ultracanvas_require_widgets(BUILD_ULTRAALBUM UltraAlbum Album MediaViewer)
if(BUILD_ULTRAALBUM)
    add_subdirectory(Apps/UltraAlbum)
endif()

# ===== FONTFINDER =====
# Openly licensed fonts not yet on this computer, from our own signed font
# mirror (Server/FontMirror): previewed, and installed for the user without
# administrator rights (UltraCanvasUserFonts).
option(BUILD_FONTFINDER "Build the FontFinder application" ON)
if(BUILD_FONTFINDER)
    add_subdirectory(Apps/FontFinder)
endif()

# ===== ULTRACHARMAP =====
# Every character of any font - an installed family or a font file - in a
# grid (UltraCanvasFontViewer), to insert into a text set in that font or to
# copy.
option(BUILD_ULTRACHARMAP "Build the UltraCharMap application" ON)
if(BUILD_ULTRACHARMAP)
    add_subdirectory(Apps/UltraCharMap)
endif()

# ===== QRREADER =====
# The QR codes of a picture - a file, a dropped or a pasted one, on a phone
# the camera's - read, and the link in them shown and opened. Needs the QR
# decoder (zbar).
option(BUILD_QRREADER "Build the QRreader application" ON)
if(BUILD_QRREADER)
    add_subdirectory(Apps/QRreader)
endif()

# ===== ULTRASNIP =====
# The screenshot and screen-recording tool of ULTRA OS: a rectangle, a window
# or the whole screen as a picture (clipboard, Pictures/Screenshots) or as a
# video (Videos/Screen Recordings, through VideoFX's frame recorder).
# UltraDesktop's screenshot button and Super+Shift+S start it.
option(BUILD_ULTRASNIP "Build the UltraSnip application" ON)
# UltraSnip shows files in UltraCanvasMediaViewer, by its classes.
ultracanvas_require_widgets(BUILD_ULTRASNIP UltraSnip MediaViewer)
if(BUILD_ULTRASNIP)
    add_subdirectory(Apps/UltraSnip)
endif()

# ===== VIDEOFX TEXT THROUGH ULTRACANVAS =====
# UltraCanvas's text engine as VideoFX's text renderer
# (VideoFX/ultracanvas/VideoFXUltraCanvasText.h): a text overlay naming a font
# family - an UltraVideo title, with its bold words, font, alignment and
# spacing - is drawn by the UltraCanvasRichTextEdit that types it. A library
# of its own beside VideoFX, which stays free of UltraCanvas, defined here
# where both targets exist (VideoFX is added before the framework). The
# `videofx` tool links it, so `videofx render` draws a project's titles as
# UltraVideo shows them; a VideoFX built on its own draws them plain.
if(TARGET VideoFX AND ULTRACANVAS_LIBRARY AND TARGET ${ULTRACANVAS_LIBRARY})
    add_library(VideoFXUltraCanvasText STATIC VideoFX/ultracanvas/VideoFXUltraCanvasText.cpp)
    set_target_properties(VideoFXUltraCanvasText PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(VideoFXUltraCanvasText PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/VideoFX/ultracanvas
        ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(VideoFXUltraCanvasText PUBLIC ${ULTRACANVAS_LIBRARY} VideoFX::VideoFX)
    target_compile_features(VideoFXUltraCanvasText PUBLIC cxx_std_20)
    if(TARGET videofx_cli)
        target_link_libraries(videofx_cli PRIVATE VideoFXUltraCanvasText)
        target_compile_definitions(videofx_cli PRIVATE VIDEOFX_WITH_ULTRACANVAS_TEXT=1)
    endif()
    message(STATUS "  [✓] VideoFX text through UltraCanvas (the videofx tool draws titles as UltraVideo does)")
endif()

# ===== VIDEOFX AS FILELOADER'S VIDEO CONVERTER =====
# The framework core links no video encoder, so UltraCanvasFileLoader::
# ConvertVideoFile writes only what a registered converter writes
# (MediaCodecRegistration::convertVideo). This library registers VideoFX's
# (VideoFX/ultracanvas/VideoFXUltraCanvasFormats.h): every video container the
# FFmpeg VideoFX is built on writes, so a video's Save as - the media viewer's -
# offers them. Beside VideoFX, which stays free of UltraCanvas, like the text
# renderer above; an application links it and calls
# VideoFX_RegisterWithFileLoader() at start-up.
if(TARGET VideoFX AND ULTRACANVAS_LIBRARY AND TARGET ${ULTRACANVAS_LIBRARY})
    add_library(VideoFXUltraCanvasFormats STATIC VideoFX/ultracanvas/VideoFXUltraCanvasFormats.cpp)
    set_target_properties(VideoFXUltraCanvasFormats PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(VideoFXUltraCanvasFormats PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/VideoFX/ultracanvas
        ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(VideoFXUltraCanvasFormats PUBLIC ${ULTRACANVAS_LIBRARY} VideoFX::VideoFX)
    target_compile_features(VideoFXUltraCanvasFormats PUBLIC cxx_std_20)
    message(STATUS "  [✓] VideoFX as FileLoader's video converter (a video's Save as)")
    # UltraDesktop, added above, saves the pictures its Earth card has kept as
    # a movie (UltraDesktopEarthMovie); without this its button is not there.
    if(TARGET UltraDesktop)
        target_link_libraries(UltraDesktop PRIVATE VideoFXUltraCanvasFormats)
        target_compile_definitions(UltraDesktop PRIVATE ULTRADESKTOP_HAVE_VIDEOFX=1)
        message(STATUS "  UltraDesktop: the Earth card saves movies (VideoFX)")
    endif()
endif()

# ===== ULTRAVIDEO =====
# The video editor on the VideoFX engine and the UltraCanvasVideoTimeline
# element: media bin, viewer with scrubbing, inspector, timeline, undo,
# .ultravideo projects, export (Docs/Research/UltraVideoDesignProposal.md).
option(BUILD_ULTRAVIDEO "Build the UltraVideo application" ON)
# UltraVideo uses the video timeline's and the album's typed API.
ultracanvas_require_widgets(BUILD_ULTRAVIDEO UltraVideo VideoTimeline Album)
if(BUILD_ULTRAVIDEO)
    message(STATUS "")
    message(STATUS "── Building UltraVideo ──")
    add_subdirectory(Apps/UltraVideo)
endif()

# ===== DEVICEEXPLORER =====
# Shows the devices connected to this computer - printers, scanners, cameras -
# as the IODeviceManager module finds them: a tree grouped by category,
# connection or backend on the left, the selected device's details on the
# right. A headless --list mode prints the same tree.
option(BUILD_DEVICEEXPLORER "Build the DeviceExplorer application" ON)
if(BUILD_DEVICEEXPLORER)
    message(STATUS "")
    message(STATUS "── Building DeviceExplorer ──")
    add_subdirectory(Apps/DeviceExplorer)
endif()

# ===== ULTRADRIVERS =====
# What this computer lacks to play videos, print and scan, and installing it
# through the system's packages. Linux only.
option(BUILD_ULTRADRIVERS "Build the UltraDrivers application" ON)
if(BUILD_ULTRADRIVERS)
    add_subdirectory(Apps/UltraDrivers)
endif()

# ===== SMARTHOME CENTER =====
# The home control window on the SmartHome module: rooms, devices, scenes,
# energy and activity. With no radio enabled it opens the module's simulated
# demo home. Needs the SmartHome module (BUILD_SMARTHOME, above) and its
# SmartHomeUI target's UI library.
option(BUILD_SMARTHOME_CENTER "Build the SmartHome Center application" ON)
if(BUILD_SMARTHOME_CENTER AND BUILD_SMARTHOME)
    message(STATUS "")
    message(STATUS "── Building SmartHome Center ──")
    if(BUILD_TESTS OR ULTRACANVAS_BUILD_SMARTHOME_TESTS)
        enable_testing()   # SmartHomeCenterCliTest; must be the top-level call
    endif()
    add_subdirectory(Apps/SmartHomeCenter)
endif()

# At this point, the following variables are available from UltraCanvas/CMakeLists.txt:
#   ULTRACANVAS_LIBRARY        - Main library target name
#   ULTRACANVAS_LIBRARIES      - All libraries (core + plugins)
#   ULTRACANVAS_PLUGIN_TARGETS - List of plugin targets

#   ULTRACANVAS_INCLUDE_DIRS   - All include directories

# ===== ULTRAACCOUNT =====
# The one ULTRA OS account: registration, the email and phone verified, the
# subscription, the recovery keys. Its core (the account service's client and
# the shared session) is linked by UltraAuthenticator for the recovery from a
# forgotten master password, so it comes first.
option(BUILD_ULTRAACCOUNT "Build the UltraAccount application" ON)
if(BUILD_ULTRAACCOUNT)
    add_subdirectory(Apps/UltraAccount)
endif()

# ===== ULTRAFEEDBACK =====
# Error reports, feature wishes, proposals for apps and services and
# programming inquiries, with the public board. A person signs in with their
# UltraAccount, so it comes after it; the service is the UltraStore portal's
# (Server/UltraStorePortal, under /feedback/).
option(BUILD_ULTRAFEEDBACK "Build the UltraFeedback application" ON)
if(BUILD_ULTRAFEEDBACK AND BUILD_ULTRAACCOUNT)
    add_subdirectory(Apps/UltraFeedback)
endif()

# ===== ULTRAAFFILIATES =====
# The affiliate programme of the ULTRA OS store, for the people who take part
# in it: applying, links and QR codes, the numbers, the payouts. A person signs
# in with their UltraAccount, so it comes after it; the service is the
# UltraStore portal's (Server/UltraStorePortal, under /v1/affiliates).
option(BUILD_ULTRAAFFILIATES "Build the UltraAffiliates application" ON)
if(BUILD_ULTRAAFFILIATES AND BUILD_ULTRAACCOUNT)
    add_subdirectory(Apps/UltraAffiliates)
endif()

# ===== ULTRAVERIFY =====
# What is proven of a person or an organisation: one's proofs and who was told,
# a code to show, the check of somebody else's (which needs neither an account
# nor a network), the way through a check. With UltraAffiliates' elements; the
# service is the UltraStore portal's (Server/UltraStorePortal, under
# /v1/verify).
option(BUILD_ULTRAVERIFY "Build the UltraVerify application" ON)
if(BUILD_ULTRAVERIFY AND BUILD_ULTRAAFFILIATES AND BUILD_ULTRAACCOUNT)
    add_subdirectory(Apps/UltraVerify)
endif()

# ===== THE TEAM'S APPLICATIONS =====
# UltraAdminSupport: where the team helps people - what waits for a decision,
# the conversations and the team's side of UltraFeedback, a person's page,
# orders and refunds, reports. What the team's applications share (the calls,
# the sign-in, the conversation) is Apps/UltraAdminShared, on UltraFeedback's
# core; the service is the UltraStore portal's (Server/UltraStorePortal, under
# /v1/operators, /v1/support and /feedback).
option(BUILD_ULTRAADMINSUPPORT "Build the UltraAdminSupport application" ON)
if(BUILD_ULTRAADMINSUPPORT AND TARGET UltraFeedbackCore)
    add_subdirectory(Apps/UltraAdminShared)
    add_subdirectory(Apps/UltraAdminSupport)
endif()

# ===== ULTRA OS NEWS ADMIN =====
# Where the team writes the posts of ULTRA OS News (the desktop's widget):
# through the UltraStore portal's /news/v1/admin/, signed in with an
# operator's account. On UltraFeedback's core, so it is built where that is.
option(BUILD_ULTRANEWSADMIN "Build the ULTRA OS News Admin application" ON)
if(BUILD_ULTRANEWSADMIN AND BUILD_ULTRAFEEDBACK AND BUILD_ULTRAACCOUNT)
    add_subdirectory(Apps/UltraNewsAdmin)
endif()

# ===== ULTRACLOUD ADMIN =====
# What ULTRA OS Cloud earns and what it costs, for the team: a dashboard over
# any range of days - storage used, the accounts, income, the cost by storage
# hoster - and the hosters' prices. On UltraFeedback's core (an operator's
# sign-in) and UltraAffiliates' elements; the service is the UltraStore
# portal's (Server/UltraStorePortal, under /v1/storage/admin).
option(BUILD_ULTRACLOUDADMIN "Build the UltraCloud Admin application" ON)
if(BUILD_ULTRACLOUDADMIN AND BUILD_ULTRAFEEDBACK AND BUILD_ULTRAAFFILIATES AND BUILD_ULTRAACCOUNT)
    add_subdirectory(Apps/UltraCloudAdmin)
endif()

# ===== ULTRAAUTHENTICATOR =====
# TOTP/HOTP authenticator. The core (OTP engine, otpauth:// parser, encrypted
# vault, account layer) needs only UltraCrypt and builds headless; the GUI is
# added on top when the framework is available.
option(BUILD_ULTRAAUTHENTICATOR "Build the UltraAuthenticator application" ON)
if(BUILD_ULTRAAUTHENTICATOR AND TARGET UltraCrypt)
    add_subdirectory(Apps/UltraAuthenticator)
endif()

# ===== ULTRAPASSWORD =====
# Password vault: groups in a tree, a card per password with the site's
# sign-in method, one Argon2id + XChaCha20-Poly1305 file that is also the
# export format. The core needs only UltraCrypt and builds headless; the GUI
# is added on top when the framework is available.
option(BUILD_ULTRAPASSWORD "Build the UltraPassword application" ON)
if(BUILD_ULTRAPASSWORD AND TARGET UltraCrypt)
    add_subdirectory(Apps/UltraPassword)
endif()

# ===== ULTRASTORE =====
# The ULTRA OS app store: a signed catalog of apps and the shared-library
# components they run on, the package for this machine, per-user installs
# and updates (Docs/UltraStore/README.md): one program, `ultrastore`, the
# window when started plainly and the commands when given one. It requires UltraCrypt with
# libsodium and UltraDatabase with SQLite and stops the configure without
# them - Apps/UltraStore/CMakeLists.txt says which and how to turn it off.
option(BUILD_ULTRASTORE "Build the UltraStore application" ON)
if(BUILD_ULTRASTORE)
    message(STATUS "")
    message(STATUS "── Building UltraStore ──")
    if(ANDROID OR IOS OR EMSCRIPTEN)
        # The desktop store. The stores for the phones and the browser read
        # the same catalog later; this target's requirements must not stop
        # their configures now.
        message(STATUS "  [−] UltraStore - SKIPPED (the desktop store; not built for this platform)")
    else()
        add_subdirectory(Apps/UltraStore)
    endif()
endif()

# The UltraStore web store (Apps/UltraStore/web, Docs/UltraStore/WebstoreBrief.md):
# under emcmake a side module for that runtime and the site folder the admin
# backend publishes, with the demos, since it is looked at the same way;
# natively a desktop program over a publish folder, whenever the store's core
# is built. Natively always, not only with the demos: the WebAssembly build
# runs on main alone, so this program is the one build of the web store's
# pages a pull request makes - without it a change to the store's look
# (StoreTheme.h) broke them unseen until main. On the single-threaded
# runtime alone: the store's pages are published to hosts that send no
# cross-origin isolation headers, which the threaded one needs.
if((BUILD_WASM_DEMOS AND EMSCRIPTEN AND ULTRACANVAS_WASM_DYNAMIC AND NOT ULTRACANVAS_WASM_THREADS)
   OR (NOT EMSCRIPTEN AND TARGET UltraStoreCore))
    add_subdirectory(Apps/UltraStore/web)
endif()

# ===== ULTRASTOREADMIN =====
# The store's admin backend: the apps and their settings in a database, the
# packages, the signing key, the translations, the catalog generated and
# signed (Docs/UltraStoreAdmin/README.md). On the store's core, so it is
# built where the store is.
option(BUILD_ULTRASTOREADMIN "Build the UltraStoreAdmin application" ON)
if(BUILD_ULTRASTOREADMIN AND TARGET UltraStoreCore)
    message(STATUS "")
    message(STATUS "── Building UltraStoreAdmin ──")
    add_subdirectory(Apps/UltraStoreAdmin)
endif()

# ===== ULTRAAI SERVERADMIN =====
# The super administrator's tool for an UltraAI model server
# (Server/UltraAIModelServer): which models UltraAI clients may install, their
# files, the topics, the accounts (Docs/UltraAIServerAdmin/README.md). On the
# shared core's UltraNet and UltraCrypt.
option(BUILD_ULTRAAISERVERADMIN "Build the UltraAI ServerAdmin application" ON)
if(BUILD_ULTRAAISERVERADMIN AND TARGET UltraNet AND TARGET UltraCrypt)
    message(STATUS "")
    message(STATUS "── Building UltraAI ServerAdmin ──")
    add_subdirectory(Apps/UltraAIServerAdmin)
endif()

# ===== ANCHORPOINT =====
# Peer-to-peer file sharing with no server file storage. Apps/AnchorPoint is
# also its own CMake project (core + CLI build without the framework); here it
# gets the framework's library and UltraCrypt, so the window is built wherever
# the framework is. Its command line is `anchorpoint-cli`, so it and the
# window's `AnchorPoint` stay two files in bin/ on case-insensitive file
# systems.
option(BUILD_ANCHORPOINT "Build the AnchorPoint application" ON)
if(BUILD_ANCHORPOINT AND TARGET UltraCrypt AND ULTRACANVAS_LIBRARY)
    message(STATUS "")
    message(STATUS "── Building AnchorPoint ──")
    add_subdirectory(Apps/AnchorPoint)
endif()

# ===== DEMO APPLICATION =====
if(BUILD_DEMO_APP)
    message(STATUS "")
    message(STATUS "── Building Demo Application ──")

    # Demo app source files
    if(NOT ULTRACANVAS_ENABLE_CHARTS)
        message(FATAL_ERROR "BUILD_DEMO_APP requires ULTRACANVAS_ENABLE_CHARTS=ON (the demo's chart pages need the bundled charts)")
    endif()
    set(DEMO_SOURCES
            Apps/DemoApp/main.cpp
            Apps/DemoApp/UltraCanvasDemo.cpp
            Apps/DemoApp/UltraCanvasDemoLayoutAudit.cpp
            Apps/DemoApp/UltraCanvasDemoPageKit.cpp
            Apps/DemoApp/UltraCanvasDemoExamples.cpp
            Apps/DemoApp/UltraCanvasButtonExamples.cpp
            Apps/DemoApp/UltraCanvasDropDownExamples.cpp
            Apps/DemoApp/UltraCanvasDatePickerExamples.cpp
            Apps/DemoApp/UltraCanvasAutoCompleteExamples.cpp
            Apps/DemoApp/UltraCanvasLabelExamples.cpp
            Apps/DemoApp/UltraCanvasMenuExamples.cpp
            Apps/DemoApp/UltraCanvasMenuConfigExamples.cpp
            Apps/DemoApp/UltraCanvasSettingsPageKitExamples.cpp
            Apps/DemoApp/UltraCanvasLocalisationEditorExamples.cpp
            Apps/DemoApp/UltraCanvasVectorCanvasExamples.cpp
            Apps/DemoApp/UltraCanvasSliderExamples.cpp
            Apps/DemoApp/UltraCanvasSpinnerExamples.cpp
            Apps/DemoApp/UltraCanvasTimePickerExamples.cpp
            Apps/DemoApp/UltraCanvasAlertExamples.cpp
            Apps/DemoApp/UltraCanvasNotificationToastExamples.cpp
            Apps/DemoApp/UltraCanvasPaginationExamples.cpp
            Apps/DemoApp/UltraCanvasRatingExamples.cpp
            Apps/DemoApp/UltraCanvasStepperExamples.cpp
            Apps/DemoApp/UltraCanvasChipExamples.cpp
            Apps/DemoApp/UltraCanvasChipGroupExamples.cpp
            Apps/DemoApp/UltraCanvasCardExamples.cpp
            Apps/DemoApp/UltraCanvasCollapsiblePanelExamples.cpp
            Apps/DemoApp/UltraCanvasToolPanelStackExamples.cpp
            Apps/DemoApp/UltraCanvasSidebarNavigationExamples.cpp
            Apps/DemoApp/UltraCanvasMessageCenterExamples.cpp
            Apps/DemoApp/UltraCanvasBadgeExamples.cpp
            Apps/DemoApp/UltraCanvasBusyIndicatorExamples.cpp
            Apps/DemoApp/UltraCanvasColorPickerExamples.cpp
            Apps/DemoApp/UltraCanvasColorPaletteManagerExamples.cpp
            Apps/DemoApp/UltraCanvasProfilePictureExamples.cpp
            Apps/DemoApp/UltraCanvasScrollbarExamples.cpp
            Apps/DemoApp/UltraCanvasSVGExamples.cpp
            Apps/DemoApp/UltraCanvasTabExamples.cpp
            Apps/DemoApp/UltraCanvasSplitPaneExamples.cpp
            Apps/DemoApp/UltraCanvasGroupBoxExamples.cpp
            Apps/DemoApp/UltraCanvasTooltipExamples.cpp
            Apps/DemoApp/UltraCanvasTextAreaExamples.cpp
            Apps/DemoApp/UltraCanvasTextInputExamples.cpp
            Apps/DemoApp/UltraCanvasTreeViewExamples.cpp
            Apps/DemoApp/UltraCanvasSpreadsheetExamples.cpp
            Apps/DemoApp/UltraCanvasODTExamples.cpp
            Apps/DemoApp/UltraCanvasPresentationExamples.cpp
            Apps/DemoApp/UltraCanvasWYSIWYGExamples.cpp
            Apps/DemoApp/UltraCanvasListViewExamples.cpp
            Apps/DemoApp/UltraCanvasDependenciesExamples.cpp
            Apps/DemoApp/UltraCanvasBasicChartsExamples.cpp
            Apps/DemoApp/UltraCanvasBarChartExamples.cpp
            Apps/DemoApp/UltraCanvasEngineComparisonExamples.cpp
            Apps/DemoApp/UltraCanvasEngineComparisonLines.cpp
            Apps/DemoApp/UltraCanvasEngineComparisonBars.cpp
            Apps/DemoApp/UltraCanvasEngineComparisonFinance.cpp
            Apps/DemoApp/UltraCanvasEngineComparisonPolar.cpp
            Apps/DemoApp/UltraCanvasDivergingChartExamples.cpp
            Apps/DemoApp/UltraCanvasDumbbellChartExamples.cpp
            Apps/DemoApp/UltraCanvasFunnelChartExamples.cpp
            Apps/DemoApp/UltraCanvasPyramidChartExamples.cpp
            Apps/DemoApp/UltraCanvasWatefallChartExamples.cpp
            Apps/DemoApp/UltraCanvasMekkoChartExamples.cpp
            Apps/DemoApp/UltraCanvasNestedAreaChartExamples.cpp
            Apps/DemoApp/UltraCanvasFinancialChartExamples.cpp
            Apps/DemoApp/UltraCanvasCheckboxExamples.cpp
            Apps/DemoApp/UltraCanvasDemoInfoWindow.cpp
            Apps/DemoApp/UltraCanvasSankeyExamples.cpp
            Apps/DemoApp/UltraCanvasTreeMapExamples.cpp
            Apps/DemoApp/UltraCanvasVennDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasWordCloudExamples.cpp
            Apps/DemoApp/UltraCanvasDendrogramExamples.cpp
            Apps/DemoApp/UltraCanvasBlockDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasClassDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasNodeDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasERDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasFlowChartExamples.cpp
            Apps/DemoApp/UltraCanvasPertChartExamples.cpp
            Apps/DemoApp/UltraCanvasGourceTreeExamples.cpp
            Apps/DemoApp/UltraCanvasGitGraphExamples.cpp
            Apps/DemoApp/UltraCanvasJitterPlotExamples.cpp
            Apps/DemoApp/UltraCanvasBubbleChartExamples.cpp
            Apps/DemoApp/UltraCanvasQuadrantChartExamples.cpp
            Apps/DemoApp/UltraCanvasImportancePerformanceChartExamples.cpp
            Apps/DemoApp/UltraCanvasTernaryChartExamples.cpp
            Apps/DemoApp/UltraCanvasHistogramChartExamples.cpp
            Apps/DemoApp/UltraCanvasRidgelineChartExamples.cpp
            Apps/DemoApp/UltraCanvasSpiralChartExamples.cpp
            Apps/DemoApp/UltraCanvasControlChartExamples.cpp
            Apps/DemoApp/UltraCanvasSWOTDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasPerformanceMatrixExamples.cpp
            Apps/DemoApp/UltraCanvasParliamentDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasCircleDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasTickerBoardExamples.cpp
            Apps/DemoApp/UltraCanvasFishboneDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasMatrixDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasSequenceDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasTimelineDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasTimelineChartExamples.cpp
            Apps/DemoApp/UltraCanvasGanttChartExamples.cpp
            Apps/DemoApp/UltraCanvasKanbanBoardExamples.cpp
            Apps/DemoApp/UltraCanvasPopulationChartExamples.cpp
            Apps/DemoApp/UltraCanvasSegmentedControlExamples.cpp
            Apps/DemoApp/UltraCanvasBreadcrumbExamples.cpp
            Apps/DemoApp/UltraCanvasLayoutExamples.cpp
            Apps/DemoApp/UltraCanvasLabelPlacementExamples.cpp
            Apps/DemoApp/UltraCanvasToolbarExamples.cpp
            Apps/DemoApp/UltraCanvasTabExamples.cpp
            Apps/DemoApp/UltraCanvasTextRenderingExamples.cpp
            Apps/DemoApp/UltraCanvasSpellCheckerExamples.cpp
            Apps/DemoApp/UltraCanvasPieChartExamples.cpp
            Apps/DemoApp/UltraCanvasSunburstChartExamples.cpp
            Apps/DemoApp/UltraCanvasChordChartExamples.cpp
            Apps/DemoApp/UltraCanvasCircularInfoGraphicExamples.cpp
            Apps/DemoApp/UltraCanvasRadialBarChartExamples.cpp
            Apps/DemoApp/UltraCanvasCircularProgressChartExamples.cpp
            Apps/DemoApp/UltraCanvasPolarChartExamples.cpp
            Apps/DemoApp/UltraCanvasChartEngineExamples.cpp
            Apps/DemoApp/UltraCanvasRadarChartExamples.cpp
            Apps/DemoApp/UltraCanvasParallelCoordinateChartExamples.cpp
            Apps/DemoApp/UltraCanvasHeatmapExamples.cpp
            Apps/DemoApp/UltraCanvasContourChartExamples.cpp
            Apps/DemoApp/UltraCanvasPacketDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasAdjacencyDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasArcDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasRequirementDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasMindMapExamples.cpp
            Apps/DemoApp/UltraCanvasNetworkingExamples.cpp
            Apps/DemoApp/UltraCanvasSlideshowExamples.cpp
            Apps/DemoApp/UltraCanvasAlbumExamples.cpp
            Apps/DemoApp/UltraCanvasFilerExamples.cpp
            Apps/DemoApp/UltraCanvasMediaViewerExamples.cpp
            Apps/DemoApp/UltraCanvasCompositorDiagramExamples.cpp
            Apps/DemoApp/UltraCanvasGaugeExamples.cpp
            Apps/DemoApp/UltraCanvasQRCodeExamples.cpp
            Apps/DemoApp/UltraCanvasBarcodeExamples.cpp
            Apps/DemoApp/UltraCanvasAudioExamples.cpp
            Apps/DemoApp/UltraCanvasAudioFXExamples.cpp
            Apps/DemoApp/UltraCanvasEBookExamples.cpp
            Apps/DemoApp/UltraCanvasWaveformExamples.cpp
            Apps/DemoApp/UltraCanvasVideoTimelineExamples.cpp
            Apps/DemoApp/UltraCanvasSpectrogramExamples.cpp
            Apps/DemoApp/UltraCanvasLevelMeterExamples.cpp
            Apps/DemoApp/UltraCanvasAudioAnalysisExamples.cpp
            Apps/DemoApp/UltraCanvasPDFExamples.cpp
            Apps/DemoApp/UltraCanvasAIExamples.cpp
            Apps/DemoApp/UltraCanvasFileLoaderExamples.cpp
            Apps/DemoApp/UltraCanvasLocalisationExamples.cpp
            Apps/DemoApp/UltraCanvasThemeExamples.cpp
            Apps/DemoApp/UltraCanvasSystemDialogsExamples.cpp
            Apps/DemoApp/UltraCanvasVideoExamples.cpp
            Apps/DemoApp/UltraCanvasSTLExamples.cpp
    )

    # These files depend on libvips (the performance page benchmarks its
    # codecs through vips::VImage directly), which the single-threaded
    # WebAssembly build has not got.
    if(LIBVIPS_FOUND)
        list(APPEND DEMO_SOURCES
            Apps/DemoApp/UltraCanvasBitmapFormatDemo.cpp
            Apps/DemoApp/UltraCanvasPixelFXExamples.cpp
            Apps/DemoApp/UltraCanvasImagePerformanceTest.cpp
        )
    endif()

    # The LaTeX page calls CreateLaTeXView(), whose on-demand loader
    # (core/UltraCanvasLaTeXModuleLoader.cpp) is only compiled with the plugin;
    # without it the page's registration is out too (ULTRACANVAS_PLUGIN_LATEX).
    if(ULTRACANVAS_PLUGIN_LATEX)
        list(APPEND DEMO_SOURCES Apps/DemoApp/UltraCanvasLaTeXExamples.cpp)
    endif()

    # Only include GL examples if GL support is enabled
    if(ULTRACANVAS_ENABLE_GL)
        list(APPEND DEMO_SOURCES
            Apps/DemoApp/UltraCanvasGLSurfaceExamples.cpp
            Apps/DemoApp/UltraCanvasGLModelsTab.cpp
            Apps/DemoApp/UltraCanvasGLShaderTab.cpp
            Apps/DemoApp/UltraCanvasGLZarchTab.cpp
        )
    endif()

    # Only include plugin examples if the plugins are actually built
    foreach(PLUGIN_TARGET ${ULTRACANVAS_PLUGIN_TARGETS})
        if(PLUGIN_TARGET MATCHES "CDR")
            list(APPEND DEMO_SOURCES Apps/DemoApp/UltraCanvasCDRExamples.cpp)
        endif()

        if(PLUGIN_TARGET MATCHES "XAR")
            list(APPEND DEMO_SOURCES Apps/DemoApp/UltraCanvasXARExamples.cpp)
        endif()

        if(PLUGIN_TARGET MATCHES "EPS")
            list(APPEND DEMO_SOURCES Apps/DemoApp/UltraCanvasEPSExamples.cpp)
        endif()

        if(PLUGIN_TARGET MATCHES "UltraCanvasVectorPlugin")
            list(APPEND DEMO_SOURCES Apps/DemoApp/UltraCanvasDWGExamples.cpp)
        endif()


        # The 3D format survey page. Guarded the same way its source is: it
        # calls the plugin's dispatch directly, so without the plugin there is
        # nothing for it to show and nothing for it to link against.
        if(PLUGIN_TARGET MATCHES "ModelsPlugin")
            list(APPEND DEMO_SOURCES Apps/DemoApp/UltraCanvasModelFormatsExamples.cpp)
        endif()

        if(PLUGIN_TARGET MATCHES "OCR")
            list(APPEND DEMO_SOURCES Apps/DemoApp/UltraCanvasOCRExamples.cpp)
        endif()

        if(PLUGIN_TARGET MATCHES "Vectorizer")
            list(APPEND DEMO_SOURCES Apps/DemoApp/UltraCanvasVectorizerExamples.cpp)
        endif()
    endforeach()

    if(ULTRACANVAS_PLATFORM STREQUAL "Linux")
        include_directories(
                ${X11_INCLUDE_DIRS}
                ${CAIRO_INCLUDE_DIRS}
                ${PANGO_INCLUDE_DIRS}
                ${LIBVIPS_INCLUDE_DIRS}
                ${PANGOCAIRO_INCLUDE_DIRS}
                ${FREETYPE_INCLUDE_DIRS}
                ${TINYXML2_INCLUDE_DIRS}
        )

        # ✅ ADDED: Set link directories
        link_directories(
                ${X11_LIBRARY_DIRS}
                ${CAIRO_LIBRARY_DIRS}
                ${PANGO_LIBRARY_DIRS}
                ${PANGOCAIRO_LIBRARY_DIRS}
                ${FREETYPE_LIBRARY_DIRS}
                ${TINYXML2_LIBRARY_DIRS}
                ${LIBVIPS_LIBRARY_DIRS}
        )
    elseif(ULTRACANVAS_PLATFORM STREQUAL "MacOS")
        # The dependency prefix (cmake/UltraCanvasMacOSDeps.cmake): Homebrew's,
        # or the vcpkg one CI builds.
        set(HOMEBREW_PREFIX "${ULTRACANVAS_MACOS_DEPS_PREFIX}")
        ultracanvas_macos_dep_prefix(vips _uc_vips_prefix)
        include_directories(
                ${CAIRO_INCLUDE_DIRS}
                ${PANGO_INCLUDE_DIRS}
                ${PANGOCAIRO_INCLUDE_DIRS}
                ${FREETYPE_INCLUDE_DIRS}
                ${HARFBUZZ_INCLUDE_DIRS}
                ${GLIB_INCLUDE_DIRS}
                ${LIBVIPS_INCLUDE_DIRS}
                ${TINYXML2_INCLUDE_DIRS}
                ${HOMEBREW_PREFIX}/include
                ${HOMEBREW_PREFIX}/include/pango-1.0
                ${HOMEBREW_PREFIX}/include/glib-2.0
                ${HOMEBREW_PREFIX}/lib/glib-2.0/include
                ${HOMEBREW_PREFIX}/include/harfbuzz
                ${HOMEBREW_PREFIX}/include/cairo
                ${HOMEBREW_PREFIX}/include/freetype2
        )

        link_directories(
                ${CAIRO_LIBRARY_DIRS}
                ${PANGO_LIBRARY_DIRS}
                ${PANGOCAIRO_LIBRARY_DIRS}
                ${FREETYPE_LIBRARY_DIRS}
                ${HARFBUZZ_LIBRARY_DIRS}
                ${GLIB_LIBRARY_DIRS}
                ${TINYXML2_LIBRARY_DIRS}
                ${HOMEBREW_PREFIX}/lib
                ${_uc_vips_prefix}/lib
        )
    elseif(ULTRACANVAS_PLATFORM STREQUAL "Windows")
        link_directories(
                ${CAIRO_LIBRARY_DIRS}
                ${PANGO_LIBRARY_DIRS}
                ${HARFBUZZ_LIBRARY_DIRS}
                ${GLIB_LIBRARY_DIRS}
                ${TINYXML2_LIBRARY_DIRS}
                ${FREETYPE_LIBRARY_DIRS}
        )
    endif()

    # Create executable. On Android the app is a shared library instead,
    # libUltraCanvasDemo.so, which NativeActivity loads by the manifest's
    # android.app.lib_name; main.cpp's body is then ultracanvas_app_main(),
    # called by the framework's android_main(). The core library's interface
    # carries the -u options that pull android_main's glue and the JNI entry
    # points out of the static core into it (UltraCanvas/CMakeLists.txt).
    if(ANDROID)
        add_library(UltraCanvasDemo SHARED
            ${DEMO_SOURCES}
        )
    elseif(IOS)
        # An iOS app is a bundle: UltraCanvasDemo.app, its executable, the
        # Info.plist and share/ (the resources, below). main() is the
        # framework's (OS/iOS/UltraCanvasiOSMain.mm), which calls main.cpp's
        # body as ultracanvas_app_main() once UIKit has launched.
        add_executable(UltraCanvasDemo MACOSX_BUNDLE
            ${DEMO_SOURCES}
        )
    else()
        add_executable(UltraCanvasDemo
            ${DEMO_SOURCES}
        )
    endif()
    # Export the executable's dynamic symbols so on-demand plugin modules
    # (dlopen'ed via the loader, e.g. libUltraCanvasLaTeX) can resolve
    # UltraCanvas core symbols when the core is linked statically. Not in the
    # browser: nothing is dlopen'ed there, and the setting would ask for a
    # dynamic-linking wasm build. Not on Android either: a shared library
    # exports its symbols anyway, and nothing is dlopen'ed there.
    if(NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
        set_target_properties(UltraCanvasDemo PROPERTIES ENABLE_EXPORTS ON)
    endif()

    # Include directories
    target_include_directories(UltraCanvasDemo PRIVATE
        ${ULTRACANVAS_INCLUDE_DIRS}
        ${CMAKE_CURRENT_SOURCE_DIR}/Apps/DemoApp
    )
    
    # Link against UltraCanvas core library
    target_link_libraries(UltraCanvasDemo PRIVATE
        ${ULTRACANVAS_LIBRARY}
    )

    # fmt::fmt is the core library's (UltraCanvas/CMakeLists.txt resolves it
    # and makes it visible to every directory), the same target every other
    # application links.
    target_link_libraries(UltraCanvasDemo PRIVATE fmt::fmt)

    # The message centre and notification toast pages
    # (Apps/DemoApp/UltraCanvasMessageCenterExamples.cpp,
    # UltraCanvasNotificationToastExamples.cpp) need the elements' library;
    # without UltraMessage the pages say so.
    if(TARGET UltraMessageCenter)
        target_link_libraries(UltraCanvasDemo PRIVATE UltraMessageCenter)
    endif()

    # The Smart Home entry opens the module's panel on its simulated home
    # when the widgets are built (Apps/DemoApp/UltraCanvasSmartHomeExamples.cpp);
    # otherwise it shows the module's documentation.
    if(TARGET SmartHomeUI)
        target_sources(UltraCanvasDemo PRIVATE Apps/DemoApp/UltraCanvasSmartHomeExamples.cpp)
        target_link_libraries(UltraCanvasDemo PRIVATE SmartHomeUI)
        target_compile_definitions(UltraCanvasDemo PRIVATE ULTRACANVAS_DEMO_HAS_SMARTHOME=1)
    endif()

    # Tools > Translation (Apps/DemoApp/UltraCanvasTranslationExamples.cpp)
    # runs UltraAI's offline translator, that one adapter alone, as ChatCube
    # does; ULTRAAI_ADAPTER_MARIAN need not be on for it. It brings no
    # language along; UltraNet and UltraCrypt fetch one when its button is
    # pressed. Without them the entry shows the translator's documentation.
    if(NOT EMSCRIPTEN AND TARGET UltraAI AND TARGET UltraNet AND TARGET UltraCrypt)
        if(NOT TARGET UltraAI_AdapterMarian)
            add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/UltraAI/adapters/marian"
                             "${CMAKE_CURRENT_BINARY_DIR}/demo-translator" EXCLUDE_FROM_ALL)
        endif()
        target_sources(UltraCanvasDemo PRIVATE Apps/DemoApp/UltraCanvasTranslationExamples.cpp)
        target_link_libraries(UltraCanvasDemo PRIVATE UltraAI_AdapterMarian)
        target_compile_definitions(UltraCanvasDemo PRIVATE ULTRACANVAS_DEMO_HAS_TRANSLATION=1)
    endif()

    # The IODeviceManager entry is DeviceExplorer itself: the application's
    # panel (Apps/DeviceExplorer/ui), compiled in from the same files, so the
    # page and the application cannot drift apart. Its version is named in
    # the panel's About, so the definition goes on the one page that passes
    # it. Not in the browser, on Android or on iOS, where there is no device
    # to scan.
    if(NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
        target_sources(UltraCanvasDemo PRIVATE
            Apps/DemoApp/UltraCanvasIODeviceManagerExamples.cpp
            Apps/DeviceExplorer/ui/DeviceExplorerModel.cpp
            Apps/DeviceExplorer/ui/DeviceExplorerPanel.cpp
            Apps/DeviceExplorer/ui/DeviceExplorerPrinterQuery.cpp)
        target_include_directories(UltraCanvasDemo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Apps/DeviceExplorer/ui)
        target_compile_definitions(UltraCanvasDemo PRIVATE ULTRACANVAS_DEMO_HAS_DEVICEEXPLORER=1)
        set_source_files_properties(Apps/DemoApp/UltraCanvasIODeviceManagerExamples.cpp PROPERTIES
            COMPILE_DEFINITIONS "DEVICEEXPLORER_VERSION=\"${DEVICEEXPLORER_VERSION}\"")
    endif()

    # Link against all plugin libraries
    if(ULTRACANVAS_PLUGIN_TARGETS)
        target_link_libraries(UltraCanvasDemo PRIVATE
            ${ULTRACANVAS_PLUGIN_TARGETS}
        )
        
        # Add compile definitions for available plugins
        foreach(PLUGIN_TARGET ${ULTRACANVAS_PLUGIN_TARGETS})
            string(TOUPPER ${PLUGIN_TARGET} PLUGIN_UPPER)
            target_compile_definitions(UltraCanvasDemo PRIVATE
                ${PLUGIN_UPPER}_AVAILABLE=1
            )
        endforeach()
    endif()
    
    # Compile features
    target_compile_features(UltraCanvasDemo PRIVATE cxx_std_20)
    
    # Compile definitions
    target_compile_definitions(UltraCanvasDemo PRIVATE
        ULTRACANVAS_DEMO_VERSION="${PROJECT_VERSION}"
        UCAPP_ICON_PATH="media/appicon/Demo.png"
        $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
        $<$<BOOL:${ULTRACANVAS_ENABLE_GL}>:ULTRACANVAS_ENABLE_GL=1>
        # macOS deprecated OpenGL in 10.14; silence per-call warnings in the GL demo code.
        $<$<AND:$<BOOL:${ULTRACANVAS_ENABLE_GL}>,$<BOOL:${APPLE}>>:GL_SILENCE_DEPRECATION=1>
    )

    # ===== The demo as an iOS app (Docs/UltraCanvas/iOSPortInvestigation.md) =====
    # The bundle's share/ holds what the pages read - GetResourcesDir() tries
    # <executable dir>/share/ (core/UltraCanvasConfig.cpp), and on iOS the
    # executable sits at the bundle's root. The same selection as the web
    # page below, plus the translation catalogues; copied after each link,
    # since a bundle is a plain directory. Not signed here: the simulator
    # runs an unsigned app, and a device build is signed by whoever ships it.
    if(IOS)
        set_target_properties(UltraCanvasDemo PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/OS/iOS/packaging/Info.plist.in"
            MACOSX_BUNDLE_GUI_IDENTIFIER "${ULTRACANVAS_IOS_BUNDLE_PREFIX}.UltraCanvasDemo"
            MACOSX_BUNDLE_BUNDLE_NAME "UltraCanvas Demo"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
            XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO")
        set(_uc_ios_demo_resources
            media/fonts media/icons media/appicon media/images media/vector
            media/flags media/textsamples media/diagrams media/docs)
        ultracanvas_ios_privacy_manifest(UltraCanvasDemo)
        ultracanvas_ios_bundle_keys(UltraCanvasDemo)
        ultracanvas_ios_app_icon(UltraCanvasDemo "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/Demo.png")
        foreach(_uc_dir IN LISTS _uc_ios_demo_resources)
            if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_uc_dir}")
                add_custom_command(TARGET UltraCanvasDemo POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_directory
                        "${CMAKE_CURRENT_SOURCE_DIR}/${_uc_dir}"
                        "$<TARGET_BUNDLE_DIR:UltraCanvasDemo>/share/${_uc_dir}"
                    VERBATIM)
            endif()
        endforeach()
        unset(_uc_dir)
        unset(_uc_ios_demo_resources)
        # Its own translations, not every application's (cmake/UltraCanvasLocale.cmake).
        ultracanvas_bundle_locale(UltraCanvasDemo
            DESTINATION "$<TARGET_BUNDLE_DIR:UltraCanvasDemo>/share/media/locale")
    endif()

    # ===== The demo as a web page (emcmake; UltraCanvas/OS/WASM/README.md) =====
    # The output is UltraCanvasDemo.html plus .js, .wasm, .ww.js and the .data
    # bundle holding every file the pages read: GetResourcesDir() resolves to
    # ./share/ with the virtual filesystem's cwd of /, so each directory is
    # preloaded at /share/<its repository path>, the layout package-linux.sh
    # gives the portable package. The bundle is downloaded whole before main()
    # runs, so it holds what the pages show and not the whole of media/
    # (124 MB): media/3D without its four largest folders (the 25 MB STL, the
    # 18 MB .blend, the 6.9 MB VRML and the 3.9 MB PLY, which the model
    # formats page does not list either), and no audio or video samples,
    # whose players are compiled out in the browser. The demo's own sources
    # go in for the page header's source button, as the packages ship them.
    if(EMSCRIPTEN)
        set_target_properties(UltraCanvasDemo PROPERTIES SUFFIX ".html")
        # The browser utilities (WASMURL reads ?component=... for main.cpp)
        # live under OS/WASM/, which is not on the library's include path.
        target_include_directories(UltraCanvasDemo PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas)
        set(_uc_demo_preload
            media/fonts media/icons media/appicon media/images media/vector
            media/flags media/textsamples media/ebooks media/diagrams
            media/docs
            media/3D/3DS media/3D/Alembic media/3D/COLLADA media/3D/DWG
            media/3D/DXF media/3D/FBX media/3D/MS3D media/3D/OBJ media/3D/STEP
            media/3D/X3D media/3D/XFile media/3D/spring.obj media/3D/torusknot.obj
            Docs/UltraCanvas Docs/Modules)
        foreach(_uc_dir IN LISTS _uc_demo_preload)
            if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_uc_dir}")
                target_link_options(UltraCanvasDemo PRIVATE
                    "SHELL:--preload-file ${CMAKE_CURRENT_SOURCE_DIR}/${_uc_dir}@/share/${_uc_dir}")
            endif()
        endforeach()
        unset(_uc_dir)
        unset(_uc_demo_preload)
        file(GLOB _uc_demo_sources "${CMAKE_CURRENT_SOURCE_DIR}/Apps/DemoApp/*.cpp")
        foreach(_uc_src IN LISTS _uc_demo_sources)
            get_filename_component(_uc_name "${_uc_src}" NAME)
            target_link_options(UltraCanvasDemo PRIVATE
                "SHELL:--preload-file ${_uc_src}@/share/DemoApp/${_uc_name}")
        endforeach()
        unset(_uc_src)
        unset(_uc_name)
        unset(_uc_demo_sources)
        # The page around the canvases: a loading line while the bundle
        # downloads, then the demo window filling the viewport.
        target_link_options(UltraCanvasDemo PRIVATE
            "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/Apps/DemoApp/wasm-shell.html")
        set_property(TARGET UltraCanvasDemo APPEND PROPERTY LINK_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/Apps/DemoApp/wasm-shell.html")
    endif()

    # Embed app icon in .exe (Windows only)
    ultracanvas_embed_app_icon(UltraCanvasDemo
        "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/Demo.png")

    # Embed manifest with UTF-8 active code page (Windows only) so paths with
    # characters outside the legacy ANSI code page work in all narrow APIs
    ultracanvas_embed_windows_manifest(UltraCanvasDemo)
    
    # Compiler warnings
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(UltraCanvasDemo PRIVATE
#            -Wall -Wextra
        )
    endif()
    
    # Set executable properties
#    set_target_properties(UltraCanvasDemo PROPERTIES
#        OUTPUT_NAME "UltraCanvasDemo"
#        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/..
#    )
    
    # Installation
#    install(TARGETS UltraCanvasDemo
#        RUNTIME DESTINATION bin
#    )
    
    if(ANDROID)
        message(STATUS "  Demo library: libUltraCanvasDemo.so")
    else()
        message(STATUS "  Demo executable: UltraCanvasDemo")
    endif()
endif()

# ===== UNIT TESTS =====
if(BUILD_TESTS)
    message(STATUS "")
    message(STATUS "── Building Unit Tests ──")

    enable_testing()

    # The tests are self-contained (no test framework dependency).
    add_subdirectory(Tests)
endif()

# ===== VECTOR FORMAT TESTS WITHOUT THE FULL SUITE =====
# VectorFormatsPluginTest and CDRWriterTest alone, for builds that leave
# BUILD_TESTS off (the Windows and macOS CI rows): the CorelDRAW import on
# the patched libcdr is exercised on every platform that ships it.
option(ULTRACANVAS_BUILD_VECTOR_FORMAT_TESTS "Build the vector format tests without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_VECTOR_FORMAT_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/VectorFormatsTests.cmake)
endif()

# ===== JPEG XL TEST WITHOUT THE FULL SUITE =====
# ImageJxlTest alone, for builds that leave BUILD_TESTS off (the macOS and
# Windows CI rows): the libvips each of them ships - vcpkg's on macOS, MSYS2's
# with its vips-jxl module on Windows - has to write and read JPEG XL.
option(ULTRACANVAS_BUILD_JXL_TESTS "Build ImageJxlTest without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_JXL_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/ImageJxlTests.cmake)
endif()

# ===== TEXT RENDER THREADS TEST WITHOUT THE FULL SUITE =====
# TextRenderThreadsTest alone, for builds that leave BUILD_TESTS off (the
# Windows and macOS CI rows): text drawn on several threads at once crashed on
# Windows, and each system has font files, font maps and threads of its own.
option(ULTRACANVAS_BUILD_TEXT_RENDER_TESTS "Build TextRenderThreadsTest without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_TEXT_RENDER_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/TextRenderThreadsTests.cmake)
endif()

# ===== HEIF / AVIF TEST WITHOUT THE FULL SUITE =====
# ImageHeifTest alone, for builds that leave BUILD_TESTS off (the macOS and
# Windows CI rows): the libheif each of them ships has to decode and encode
# what UC_HEIF_EXPECT says it must - and on macOS, not encode HEIC (x265 is
# GPL and stays out of the core).
option(ULTRACANVAS_BUILD_HEIF_TESTS "Build ImageHeifTest without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_HEIF_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/ImageHeifTests.cmake)
endif()

# ===== AUDIO FORMAT TESTS WITHOUT THE FULL SUITE =====
# AudioDecodeTest and AudioCodecTests alone, for builds that leave BUILD_TESTS
# off (the macOS and Windows CI rows): what the framework says it opens and
# saves, on each system's own decoder - Media Foundation, AudioToolbox - and
# on the codec libraries each package ships.
option(ULTRACANVAS_BUILD_AUDIO_FORMAT_TESTS "Build AudioDecodeTest and AudioCodecTests without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_AUDIO_FORMAT_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/AudioDecodeTests.cmake)
endif()

# ===== START PAGE AND APP SETTINGS TESTS WITHOUT THE FULL SUITE =====
# StartPageTest, AppSettingsTest and ProxySettingsTest alone, for builds that leave BUILD_TESTS
# off (the macOS and Windows CI rows): every application's start page and its
# settings file, on the platform's own path rules and settings folder.
option(ULTRACANVAS_BUILD_STARTPAGE_TESTS "Build StartPageTest, AppSettingsTest and ProxySettingsTest without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_STARTPAGE_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/StartPageTests.cmake)
endif()

# ===== FILER TESTS WITHOUT THE FULL SUITE =====
# FilerFolderPreviewTest and FilerNameEncodingTest alone, for builds that
# leave BUILD_TESTS off (the Windows CI rows): the file display lists and draws
# Thai, CJK and emoji names on the platform that converts them to UTF-16.
option(ULTRACANVAS_BUILD_FILER_TESTS "Build the Filer tests without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_FILER_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/FilerTests.cmake)
endif()

# ===== EMOJI TESTS WITHOUT THE FULL SUITE =====
# EmojiSettingsTest alone, for builds that leave BUILD_TESTS off (the Windows
# CI rows): the bundled emoji fonts and the emoji setting on the platform
# where emoji drew as boxes of hex digits.
option(ULTRACANVAS_BUILD_EMOJI_TESTS "Build EmojiSettingsTest without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_EMOJI_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/EmojiTests.cmake)
endif()

# ===== VIDEOFX TESTS WITHOUT THE FULL SUITE =====
# VideoFXTest and UltraVideoDocumentTest alone, for builds that leave
# BUILD_TESTS off (the Windows CI rows): the engine on the FFmpeg the Windows
# package ships, through the Windows file names, cache folder and fonts, and
# UltraVideo's .ultravideo file written there.
option(ULTRACANVAS_BUILD_VIDEOFX_TESTS "Build VideoFXTest and UltraVideoDocumentTest without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_VIDEOFX_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/VideoFXTests.cmake)
endif()

# ===== DESKTOP SHELL TEST WITHOUT THE FULL SUITE =====
# DesktopShellTest alone, for builds that leave BUILD_TESTS off (the Windows
# CI rows): the Win32 backend of UltraCanvasDesktopShell - the window list,
# the monitor's hooks, the screen edges, hot keys, the screenshot and the
# Start menu - is only a test on a Windows desktop.
option(ULTRACANVAS_BUILD_DESKTOPSHELL_TESTS "Build DesktopShellTest without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_DESKTOPSHELL_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/DesktopShellTests.cmake)
endif()

# ===== SESSION END TESTS WITHOUT THE FULL SUITE =====
# SessionEndTest, UltraPaintRecoveryTest and, on macOS, QuitRequestTest, for builds that leave
# BUILD_TESTS off (the macOS and Windows CI rows): each system announces the
# end of a session in its own way, and ends the process right after.
option(ULTRACANVAS_BUILD_SESSION_END_TESTS "Build the session end tests without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_SESSION_END_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/SessionEndTests.cmake)
endif()

# ===== DEVICE TLS TESTS WITHOUT THE FULL SUITE =====
# IODeviceScannerESCLLiveTest alone, for builds that leave BUILD_TESTS off
# (the macOS and Windows CI rows): trusting a device's self-signed certificate
# on first use rests on libcurl's public-key pinning and certificate capture,
# which each TLS library implements apart - OpenSSL on Linux, Apple's TLS on
# macOS, Schannel on Windows - so it is a test on every one of them.
option(ULTRACANVAS_BUILD_DEVICE_TLS_TESTS "Build the device TLS tests without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_DEVICE_TLS_TESTS AND NOT BUILD_TESTS)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/DeviceTlsTests.cmake)
endif()

# ===== VAULT TESTS WITHOUT THE FULL SUITE =====
# UltraVaultTests alone, for builds that leave BUILD_TESTS off (the Windows CI
# row): the device-key vault in a Thai-and-emoji folder is only a test where a
# folder name goes through UTF-16 and a code page.
option(ULTRACANVAS_BUILD_VAULT_TESTS "Build UltraVaultTests without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_VAULT_TESTS AND NOT BUILD_TESTS AND TARGET UltraVault)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/VaultTests.cmake)
endif()

# ===== CRYPT TESTS WITHOUT THE FULL SUITE =====
# UltraCryptTests alone, for builds that leave BUILD_TESTS off (the Windows and
# macOS CI rows): the certificate check's system roots are the operating
# system's there, and only there can a test show they were read.
option(ULTRACANVAS_BUILD_CRYPT_TESTS "Build UltraCryptTests without BUILD_TESTS" OFF)
if(ULTRACANVAS_BUILD_CRYPT_TESTS AND NOT BUILD_TESTS AND TARGET UltraCrypt)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/CryptTests.cmake)
endif()

# ===== ULTRANET TESTS =====
# Independent of BUILD_TESTS / Catch2: uses a tiny in-tree framework so it
# can run wherever UltraNet is built.
if(ULTRACANVAS_BUILD_NET_TESTS AND ULTRACANVAS_ENABLE_NET)
    enable_testing()
    add_subdirectory(Tests/UltraNet)
    message(STATUS "")
    message(STATUS "── UltraNet test suite enabled (target: UltraNetTests) ──")
endif()

# ===== ULTRANET ON iOS: THE SIMULATOR CHECK =====
# A command-line program that .github/workflows/ios-build.yml runs inside the
# simulator (`xcrun simctl spawn`): a name lookup, and TLS through libcurl and
# through UltraNet's own sockets, each accepted where it must be and refused
# where it must not (Tests/UltraNet/UltraNetIosCheck.cpp). Not the suite above,
# which loads plug-ins at run time and links the core - whose static archive
# on iOS carries the backend's main(). This links UltraNet alone.
if(IOS AND ULTRACANVAS_ENABLE_NET AND TARGET uc-net)
    add_executable(UltraNetIosCheck Tests/UltraNet/UltraNetIosCheck.cpp)
    target_compile_features(UltraNetIosCheck PRIVATE cxx_std_20)
    target_link_libraries(UltraNetIosCheck PRIVATE uc-net)
    message(STATUS "  [✓] UltraNetIosCheck - the simulator's UltraNet check")
endif()

# ===== AUDIO, VIDEO, GL AND THE UI ON iOS: THE SIMULATOR CHECK =====
# An app (Tests/iOS/UltraCanvasIosCheck.cpp) that plays a video through
# the AVFoundation backend and an MP3 through miniaudio, renders through a GL
# context when the build has GL (ANGLE), then drives a window of widgets
# through the backend's touch, trackpad and keyboard entry points and the
# document picker (Tests/iOS/UltraCanvasIosUiCheck.mm), and ends with its
# verdict: .github/workflows/ios-build.yml launches it on a booted simulator.
# An app rather than a program because the audio session it plays through is
# an app's; it links the core, whose iOS main() runs its
# ultracanvas_app_main(). The two samples go into its share/media/ under
# fixed names.
if(IOS AND ULTRACANVAS_ENABLE_AUDIO AND ULTRACANVAS_ENABLE_VIDEO)
    add_executable(UltraCanvasIosCheck MACOSX_BUNDLE
        Tests/iOS/UltraCanvasIosCheck.cpp
        Tests/iOS/UltraCanvasIosUiCheck.mm)
    set_source_files_properties(Tests/iOS/UltraCanvasIosUiCheck.mm PROPERTIES
        LANGUAGE OBJCXX
        COMPILE_OPTIONS "-fobjc-arc")
    target_compile_features(UltraCanvasIosCheck PRIVATE cxx_std_20)
    target_include_directories(UltraCanvasIosCheck PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(UltraCanvasIosCheck PRIVATE ${ULTRACANVAS_LIBRARY})
    set_target_properties(UltraCanvasIosCheck PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/OS/iOS/packaging/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${ULTRACANVAS_IOS_BUNDLE_PREFIX}.UltraCanvasIosCheck"
        MACOSX_BUNDLE_BUNDLE_NAME "UltraCanvas Media Check"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO")
    add_custom_command(TARGET UltraCanvasIosCheck POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_BUNDLE_DIR:UltraCanvasIosCheck>/share/media/videos"
            "$<TARGET_BUNDLE_DIR:UltraCanvasIosCheck>/share/media/audios"
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_CURRENT_SOURCE_DIR}/media/videos/Lola Lexy - No kings.mp4"
            "$<TARGET_BUNDLE_DIR:UltraCanvasIosCheck>/share/media/videos/sample.mp4"
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_CURRENT_SOURCE_DIR}/media/audios/the_mountain-cinematic-489998.mp3"
            "$<TARGET_BUNDLE_DIR:UltraCanvasIosCheck>/share/media/audios/sample.mp3"
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests/fixtures/audio-tone.m4a"
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests/fixtures/audio-tone-alac.m4a"
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests/fixtures/audio-tone.aac"
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests/fixtures/audio-tone.aiff"
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests/fixtures/audio-tone.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests/fixtures/audio-tone.opus"
            "$<TARGET_BUNDLE_DIR:UltraCanvasIosCheck>/share/media/audios"
        VERBATIM)
    ultracanvas_ios_privacy_manifest(UltraCanvasIosCheck)
    ultracanvas_ios_bundle_keys(UltraCanvasIosCheck)
    ultracanvas_ios_app_icon(UltraCanvasIosCheck "${CMAKE_SOURCE_DIR}/media/appicon/Demo.png")
    message(STATUS "  [✓] UltraCanvasIosCheck - the simulator's audio, video, GL and UI check")
endif()

# ===== ULTRAWIN MANAGER =====
# UltraWin Manager: the graphical front-end for Windows applications on
# ULTRA OS — environments, installed programs, and the Windows VM.
option(BUILD_ULTRAWIN_MANAGER "Build the UltraWin Manager application" ON)
if(BUILD_ULTRAWIN_MANAGER AND TARGET UltraWin)
    add_executable(UltraWinManager
        Apps/UltraWinManager/main.cpp
        Apps/UltraWinManager/UltraWinManagerWindow.cpp
    )
    # One copy per user (UltraCanvasSingleInstance.h).
    ultracanvas_single_instance(UltraWinManager)
    target_include_directories(UltraWinManager PRIVATE
        ${ULTRACANVAS_INCLUDE_DIRS}
        ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraWinManager
    )
    target_link_libraries(UltraWinManager PRIVATE
        ${ULTRACANVAS_LIBRARY}
        UltraWin
    )
    # Shown in the window title: the first line of
    # Docs/Modules/UltraWin/CHANGELOG.md (cmake/UltraCanvasVersion.cmake).
    target_compile_definitions(UltraWinManager PRIVATE
        ULTRAWIN_VERSION="${ULTRAWIN_VERSION}")
    message(STATUS "  [✓] UltraWinManager - ENABLED")
endif()

# ===== ULTRAWIN SETUP CLI =====
# ultrawin-setup: the console driver for the VM tier's real-hardware
# validation (provision from install media, boot, watch, launch). Plain
# CLI over the UltraWin API — built wherever UltraWin is.
option(BUILD_ULTRAWIN_SETUP "Build the ultrawin-setup CLI tool" ON)
if(BUILD_ULTRAWIN_SETUP AND TARGET UltraWin)
    add_executable(ultrawin-setup Apps/UltraWinSetup/main.cpp)
    target_compile_features(ultrawin-setup PRIVATE cxx_std_20)
    target_link_libraries(ultrawin-setup PRIVATE UltraWin)
    message(STATUS "  [✓] ultrawin-setup CLI - ENABLED")
endif()

# ===== ULTRAWIN TESTS =====
# Independent of BUILD_TESTS / Catch2: uses the same tiny in-tree framework
# as the UltraNet suite. Wine itself is NOT required — wine-dependent tests
# skip themselves when no binary is found.
option(ULTRACANVAS_BUILD_ULTRAWIN_TESTS "Build the UltraWin test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRAWIN_TESTS AND TARGET UltraWin)
    enable_testing()
    add_subdirectory(Tests/UltraWin)
    message(STATUS "")
    message(STATUS "── UltraWin test suite enabled (target: UltraWinTests) ──")
endif()

# ===== ULTRAMESSAGE TESTS AND COMMAND LINE =====
# Headless: the suite hosts an in-process broker on a private bus path and
# drives it over the real transport, so it runs wherever UltraMessage builds.
option(ULTRACANVAS_BUILD_ULTRAMESSAGE_TESTS "Build the UltraMessage test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRAMESSAGE_TESTS AND TARGET UltraMessage)
    enable_testing()
    add_subdirectory(Tests/UltraMessage)
    message(STATUS "")
    message(STATUS "── UltraMessage test suite enabled (target: UltraMessageTests) ──")
endif()
# ===== ULTRAIM TESTS =====
# Headless: a fake provider registered in-process and one loaded as a module.
option(ULTRACANVAS_BUILD_ULTRAIM_TESTS "Build the UltraIM test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRAIM_TESTS AND TARGET UltraIM)
    enable_testing()
    add_subdirectory(Tests/UltraIM)
    message(STATUS "")
    message(STATUS "── UltraIM test suite enabled (target: UltraIMTests) ──")
endif()
# ===== ULTRARTC TESTS =====
# Two peers in one process over host candidates: no network service needed.
option(ULTRACANVAS_BUILD_ULTRARTC_TESTS "Build the UltraRTC test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRARTC_TESTS AND TARGET UltraRTC)
    enable_testing()
    add_subdirectory(Tests/UltraRTC)
    message(STATUS "")
    message(STATUS "── UltraRTC test suite enabled (target: UltraRTCTests) ──")
endif()
option(BUILD_ULTRAMSG_CLI "Build the ultramsg command-line tool" ON)
if(BUILD_ULTRAMSG_CLI AND TARGET UltraMessage)
    add_executable(ultramsg Apps/UltraMessageCli/main.cpp)
    target_compile_features(ultramsg PRIVATE cxx_std_20)
    target_link_libraries(ultramsg PRIVATE UltraMessage)
    # A command-line tool has no window to set an icon on; on Windows the
    # .exe carries media/appicon/UltraMsg.png (the render of UltraMsg.svg).
    ultracanvas_embed_app_icon(ultramsg
        "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraMsg.png")
endif()

# ===== ULTRALOCALISATION DRAFT TOOL =====
# ultralocalisation-draft (Apps/UltraLocalisationDraft): drafts a translation
# catalogue with UltraAI's translator; scripts/translate_catalogue.py runs it
# over every set of a language. Needs the UltraAI module.
option(BUILD_ULTRALOCALISATION_DRAFT "Build the ultralocalisation-draft tool" ON)
if(BUILD_ULTRALOCALISATION_DRAFT AND BUILD_ULTRAAI_MODULE AND TARGET UltraAI_Core AND TARGET UltraLocalisation)
    add_executable(ultralocalisation-draft Apps/UltraLocalisationDraft/main.cpp)
    target_compile_features(ultralocalisation-draft PRIVATE cxx_std_20)
    target_link_libraries(ultralocalisation-draft PRIVATE UltraLocalisation UltraAI_Core)
    set_target_properties(ultralocalisation-draft PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()

# ===== ULTRADATABASE TESTS =====
# Independent of BUILD_TESTS / Catch2: uses a tiny in-tree framework so it
# can run wherever UltraDatabase is built.
option(ULTRACANVAS_BUILD_DATABASE_TESTS "Build the UltraDatabase test suite" OFF)
if(ULTRACANVAS_BUILD_DATABASE_TESTS AND TARGET UltraDatabase)
    enable_testing()
    add_subdirectory(Tests/UltraDatabase)
    message(STATUS "")
    message(STATUS "── UltraDatabase test suite enabled (target: UltraDatabaseTests) ──")
endif()

# ===== ULTRAMAIL ENGINE TESTS =====
# Headless engine tests (LocalStore on UltraDatabase); in-tree framework.
option(ULTRACANVAS_BUILD_ULTRAMAIL_TESTS "Build the UltraMail engine test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRAMAIL_TESTS AND TARGET UltraMailEngine)
    enable_testing()
    add_subdirectory(Tests/UltraMail)
    message(STATUS "")
    message(STATUS "── UltraMail engine test suite enabled (target: UltraMailEngineTests) ──")
endif()

# ===== ULTRACLOUD TESTS =====
# Headless module tests: the account store on UltraDatabase, the secret stores,
# and every provider - WebDAV, Nextcloud, FTP, Dropbox, OneDrive, Google Drive -
# driven against an injected fake instead of a server, so nothing is contacted.
# In-tree framework, no external test library. CI turns this ON.
option(ULTRACANVAS_BUILD_ULTRACLOUD_TESTS "Build the UltraCloud test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRACLOUD_TESTS AND TARGET UltraCloud)
    enable_testing()
    add_subdirectory(Tests/UltraCloud)
    message(STATUS "")
    message(STATUS "── UltraCloud test suite enabled (target: UltraCloudTests) ──")
endif()

# ===== EMAILCLEANER ENGINE TESTS =====
# Headless analysis-engine tests (text pipeline, rules, classifier, store on
# UltraDatabase, ingest over real RFC 5322 messages, analytics); in-tree
# framework, no display and no network needed.
option(ULTRACANVAS_BUILD_EMAILCLEANER_TESTS "Build the EmailCleaner engine test suite" OFF)
if(ULTRACANVAS_BUILD_EMAILCLEANER_TESTS AND TARGET EmailCleanerEngine)
    enable_testing()
    add_subdirectory(Tests/EmailCleaner)
    message(STATUS "")
    message(STATUS "── EmailCleaner engine test suite enabled (target: EmailCleanerEngineTests) ──")
endif()

# ===== ULTRASOCIAL ENGINE TESTS =====
# Headless engine tests (composer, vault, store, connectors against
# loopback fake servers); in-tree framework.
option(ULTRACANVAS_BUILD_ULTRASOCIAL_TESTS "Build the UltraSocial engine test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRASOCIAL_TESTS AND TARGET UltraSocialEngine)
    enable_testing()
    add_subdirectory(Tests/UltraSocial)
    message(STATUS "")
    message(STATUS "── UltraSocial engine test suite enabled (target: UltraSocialEngineTests) ──")
endif()

# ===== ULTRAFIBU ENGINE TESTS =====
# Headless engine tests: the calendar, a fiscal year with any start date, the
# two reporting calendars, VAT-number checking, the data-file readers and the
# store (numbering, optimistic locking, Festschreibung, roles). Compiles the
# engine sources directly, so it runs where the UI library cannot be built.
option(ULTRACANVAS_BUILD_ULTRAFIBU_TESTS "Build the UltraFIBU engine test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRAFIBU_TESTS AND TARGET UltraDatabase)
    enable_testing()
    add_subdirectory(Tests/UltraFIBU)
    message(STATUS "")
    message(STATUS "── UltraFIBU engine test suite enabled (target: UltraFIBUEngineTests) ──")
endif()

# ===== ULTRADBADMIN ENGINE TESTS =====
# The database admin's engine: the connection list and its password vault,
# cell formatting, the Browse pager, the SQL runner (with Stop). Compiles the
# engine sources directly, so it runs where the UI library cannot be built.
option(ULTRACANVAS_BUILD_ULTRADBADMIN_TESTS "Build the UltraDBAdmin engine test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRADBADMIN_TESTS AND TARGET UltraDatabase AND TARGET UltraVault)
    enable_testing()
    add_subdirectory(Tests/UltraDBAdmin)
    message(STATUS "")
    message(STATUS "── UltraDBAdmin engine test suite enabled (target: UltraDBAdminEngineTests) ──")
endif()

# ===== ULTRAPRESS ENGINE TESTS =====
# The content model, the validator, the HTML shadow, the sitemap and feed,
# the static publish of the example site. Headless; needs the core library.
option(ULTRACANVAS_BUILD_ULTRAPRESS_TESTS "Build the UltraPress engine test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRAPRESS_TESTS AND TARGET UltraPressEngine)
    enable_testing()
    add_subdirectory(Tests/UltraPress)
    message(STATUS "")
    message(STATUS "── UltraPress engine test suite enabled (target: UltraPressEngineTests) ──")
endif()

# ===== ULTRASITE TESTS =====
# The builder on fixture sites: the pages, the hashed assets, the behaviour
# modules, the link and anchor check, the budgets, the stale files.
option(ULTRACANVAS_BUILD_ULTRASITE_TESTS "Build the UltraSite test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRASITE_TESTS AND TARGET UltraSite)
    enable_testing()
    add_subdirectory(Tests/UltraSite)
    message(STATUS "")
    message(STATUS "── UltraSite test suite enabled (target: UltraSiteTests) ──")
endif()

# ===== ULTRACLEANER ENGINE TESTS =====
# Headless engine tests: the path guard, the rule table, the scanner and the
# remover, all driven over temporary trees. Enabled on its own switch.
option(ULTRACANVAS_BUILD_ULTRACLEANER_TESTS "Build the UltraCleaner engine test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRACLEANER_TESTS AND TARGET UltraCleanerEngine)
    enable_testing()
    add_subdirectory(Tests/UltraCleaner)
    message(STATUS "")
    message(STATUS "── UltraCleaner engine test suite enabled (target: UltraCleanerEngineTests) ──")
endif()

# ===== ULTRACANVASSTART ENGINE TESTS =====
# Headless tests of the setup app's engine: os-release parsing, version
# comparison, the dependency table, the install command, SDK names, the plan
# and the project scaffold. Enabled on its own switch.
option(ULTRACANVAS_BUILD_ULTRACANVASSTART_TESTS "Build the UltraCanvasStart engine test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRACANVASSTART_TESTS AND TARGET UltraCanvasStartEngine)
    enable_testing()
    add_subdirectory(Tests/UltraCanvasStart)
    message(STATUS "")
    message(STATUS "── UltraCanvasStart engine test suite enabled (target: UltraCanvasStartEngineTests) ──")
endif()

# ===== ULTRASTORE CORE TESTS =====
# Headless tests of the store's core: the platform model, the catalog's JSON,
# the Ed25519 verifier, the package resolver and the catalog client with an
# injected fetcher. Enabled on its own switch.
option(ULTRACANVAS_BUILD_ULTRASTORE_TESTS "Build the UltraStore core test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRASTORE_TESTS AND TARGET UltraStoreCore)
    enable_testing()
    add_subdirectory(Tests/UltraStore)
    message(STATUS "")
    message(STATUS "── UltraStore core test suite enabled (target: UltraStoreCoreTests) ──")
endif()

# ===== ULTRASTOREADMIN CORE TESTS =====
# The admin database, the sealed signing key, the package store, the catalog
# published and verified the way the store verifies it, the translations
# with a fake translator. Enabled on its own switch.
option(ULTRACANVAS_BUILD_ULTRASTOREADMIN_TESTS "Build the UltraStoreAdmin core test suite" OFF)
if(ULTRACANVAS_BUILD_ULTRASTOREADMIN_TESTS AND TARGET UltraStoreAdminCore)
    enable_testing()
    add_subdirectory(Tests/UltraStoreAdmin)
    message(STATUS "")
    message(STATUS "── UltraStoreAdmin core test suite enabled (target: UltraStoreAdminCoreTests) ──")
endif()

# ===== DOCUMENTATION =====
#find_package(Doxygen QUIET)
#if(DOXYGEN_FOUND)
#    option(BUILD_DOCS "Build documentation" OFF)
#    if(BUILD_DOCS)
#        add_subdirectory(Docs)
#    endif()
#endif()

if (BUILD_TEXTER_APP)
    # Create executable
    add_executable(Texter
            Apps/Texter/UltraCanvasTextEditorTranslate.cpp
            Apps/Texter/UltraCanvasTextEditor.cpp
            Apps/Texter/UltraCanvasTextEditorHelpers.cpp
            Apps/Texter/UltraCanvasTextEditorInfoFileStatistics.cpp
            Apps/Texter/UltraCanvasTextEditorSpellCheck.cpp
            Apps/Texter/UltraCanvasMarkdownSpellRanges.cpp
            Apps/Texter/UltraCanvasEncoding.cpp
            Apps/Texter/main.cpp
            Apps/Texter/UltraCanvasSearchBar.cpp
    )
    # One copy per user; a second start's files open here (UltraCanvasSingleInstance.h).
    ultracanvas_single_instance(Texter)
    # Export dynamic symbols so on-demand plugin modules can resolve core
    # symbols when the core is linked statically (see UltraCanvasDemo).
    set_target_properties(Texter PROPERTIES ENABLE_EXPORTS ON)

    # Include directories
    target_include_directories(Texter PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
    )

    # Link against UltraCanvas core library
    target_link_libraries(Texter PRIVATE
            ${ULTRACANVAS_LIBRARY}
    )
    target_link_libraries(Texter PRIVATE fmt::fmt)
    # The format plugins: a drawing or a 3D model as a picture in a document.
    if(TARGET UltraCanvasAllFormats)
        target_link_libraries(Texter PRIVATE
                ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
    endif()
    # Edit > Translate Selection... translates through UltraAI, local models
    # first, and offers the download through the module's dialog. Only in a
    # build that has the module and its UI library.
    if(TARGET UltraAI_Core AND TARGET UltraAI_UI)
        target_link_libraries(Texter PRIVATE UltraAI_Core UltraAI_UI)
        target_compile_definitions(Texter PRIVATE TEXTER_HAS_ULTRAAI=1)
    endif()

    # iconv - on Linux it's part of glibc, on macOS it needs explicit linking
if(APPLE)
    target_link_libraries(Texter PRIVATE iconv)
endif()

if(WIN32)
    target_link_libraries(Texter PRIVATE iconv)
endif()

    # Compile features
    target_compile_features(Texter PRIVATE cxx_std_20)

    # Compile definitions
    target_compile_definitions(Texter PRIVATE
            ULTRACANVAS_DEMO_VERSION="${PROJECT_VERSION}"
            # UltraTexter has its own changelog and its own version line; this
            # target must define it too, or the editor built from here would
            # report a different version than the one built from
            # Apps/Texter/CMakeLists.txt.
            ULTRATEXTER_VERSION="${ULTRATEXTER_VERSION}"
            UCAPP_ICON_PATH="media/appicon/Texter.png"
            $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
    )

    # Embed app icon in .exe (Windows only)
    ultracanvas_embed_app_icon(Texter
        "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/Texter.png")

    # Embed manifest with UTF-8 active code page (Windows only), as UltraViewer
    # does: the files to open arrive as main()'s narrow argv - from Explorer's
    # "Open with", from the MSIX package's file types, from a second start
    # handing them over - and without it a name the ANSI code page cannot hold
    # (Thai, CJK) arrived as '?'. This target has no .rc of its own; the
    # standalone UltraTexter target (Apps/Texter) embeds UltraTexter.manifest.
    ultracanvas_embed_windows_manifest(Texter)

    # Compiler warnings
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(Texter PRIVATE
                #            -Wall -Wextra
        )
    endif()

    # Set executable properties
#    set_target_properties(Texter PROPERTIES
#            OUTPUT_NAME "Texter"
#            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/..
#    )

    # The desktop entry, with the binary its Exec= / TryExec= name.
    if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
        install(TARGETS Texter RUNTIME DESTINATION bin)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/Apps/Texter/Texter.desktop
                DESTINATION share/applications)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/Texter.png
                DESTINATION share/icons/hicolor/256x256/apps)
    endif()
endif()

# ===== ULTRAFILER APPLICATION =====
# Windows Explorer style file manager: folder tree (UltraCanvasTreeView) +
# folder content (UltraCanvasFilerWidget) + media preview
# (UltraCanvasMediaViewer) in a three-pane split window.
if (BUILD_ULTRAFILER_APP)
    message(STATUS "")
    message(STATUS "── Building UltraFiler Application ──")

    set(_uc_filer_sources
            Apps/UltraFiler/main.cpp
            Apps/UltraFiler/UltraFilerWindow.cpp
            Apps/UltraFiler/UltraFilerSettingsDialog.cpp
            Apps/UltraFiler/UltraFilerPrompt.cpp
            Apps/UltraFiler/UltraFilerRunWindowsDialog.cpp
            Apps/UltraFiler/UltraFilerFindTextDialog.cpp
            Apps/UltraFiler/UltraFilerFolderExport.cpp
            Apps/UltraFiler/UltraFilerPropertiesDialogs.cpp
            Apps/UltraFiler/UltraFilerShare.cpp
            Apps/UltraFiler/UltraFilerRemoteDrives.cpp
            Apps/UltraFiler/UltraFilerDeviceProvider.cpp
            Apps/UltraFiler/UltraFilerConnectionLogWindow.cpp
            Apps/UltraFiler/UltraFilerRamDisks.cpp
            Apps/UltraFiler/UltraFilerRamDiskDialog.cpp
    )
    if(IOS)
        # UltraFiler.app, as UltraCanvasDemo.app: main() is the framework's
        # (OS/iOS/UltraCanvasiOSMain.mm), which calls main.cpp's body as
        # ultracanvas_app_main() once UIKit has launched.
        add_executable(UltraFiler MACOSX_BUNDLE ${_uc_filer_sources})
    else()
        add_executable(UltraFiler ${_uc_filer_sources})
    endif()
    unset(_uc_filer_sources)
    # One copy per user; a second start's folder opens here (UltraCanvasSingleInstance.h).
    ultracanvas_single_instance(UltraFiler)
    # Export dynamic symbols so on-demand plugin modules can resolve core
    # symbols when the core is linked statically (see UltraCanvasDemo). Not
    # on iOS, where nothing is loaded at run time (as for the demo).
    if(NOT IOS)
        set_target_properties(UltraFiler PROPERTIES ENABLE_EXPORTS ON)
    endif()

    target_include_directories(UltraFiler PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraFiler
    )

    # Remote drives ("+ Drive"): the FTP / SFTP servers and cloud accounts are
    # UltraCloud accounts, and the add-account dialog is UltraCloudUI's shared
    # one. Without the module UltraFiler still builds - the button says the
    # build cannot carry drives - so this is a target check, not a hard
    # requirement.
    #
    # Linked BEFORE the core library for the reason Apps/UltraMail/CMakeLists.txt
    # gives: UltraCloud pulls UltraCanvasJSON out of libultracanvas, and GNU ld
    # resolves a static archive left to right, so the consumer must come first.
    if(TARGET UltraCloudUI)
        target_link_libraries(UltraFiler PRIVATE UltraCloudUI)
        target_compile_definitions(UltraFiler PRIVATE ULTRAFILER_HAS_ULTRACLOUD=1)
        message(STATUS "  UltraFiler: remote drives enabled (UltraCloud)")
    else()
        message(STATUS "  UltraFiler: remote drives disabled (UltraCloudUI not built)")
    endif()

    # RAM discs ("+ Drive > RAM disc..."): VirtualFS's RAM disc API, which the
    # core library already links PUBLIC, so the define is all that is needed.
    # VirtualFS compiles a RAM disc back end only for Windows, macOS and other
    # Unix systems; anywhere else the menu item stays disabled. Not on iOS:
    # an app there mounts nothing.
    if(TARGET VirtualFS AND (WIN32 OR UNIX) AND NOT EMSCRIPTEN AND NOT IOS)
        target_compile_definitions(UltraFiler PRIVATE ULTRAFILER_HAS_RAMDISK=1)
        message(STATUS "  UltraFiler: RAM discs enabled (VirtualFS)")
    else()
        message(STATUS "  UltraFiler: RAM discs disabled (VirtualFS not built)")
    endif()

    # The preview's Repair of a damaged MP4 / MOV and a video's Save as run on
    # VideoFX where it is built (FFmpeg linked in, as in UltraViewer); linked
    # before the core library for the left-to-right reason given above.
    if(TARGET VideoFXUltraCanvasFormats)
        target_link_libraries(UltraFiler PRIVATE VideoFXUltraCanvasFormats)
        target_compile_definitions(UltraFiler PRIVATE ULTRAFILER_WITH_VIDEOFX=1)
        message(STATUS "  UltraFiler: video repair and Save as enabled (VideoFX)")
    else()
        message(STATUS "  UltraFiler: video repair by FFmpeg disabled (VideoFX not built)")
    endif()

    target_link_libraries(UltraFiler PRIVATE
            ${ULTRACANVAS_LIBRARY}
    )
    target_link_libraries(UltraFiler PRIVATE fmt::fmt)

    # Every format plugin this build produced, registered before main() with
    # no code in this application: linking the object library is the whole
    # mechanism, and a plugin added to the framework arrives here for free.
    # The plugin libraries themselves come with ULTRACANVAS_LIBRARIES.
    if(TARGET UltraCanvasAllFormats)
        target_link_libraries(UltraFiler PRIVATE
                ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
    endif()

    target_compile_features(UltraFiler PRIVATE cxx_std_20)

    target_compile_definitions(UltraFiler PRIVATE
            # UltraFiler's own version, not the framework's: read from
            # Docs/UltraFiler/CHANGELOG.md by cmake/UltraCanvasVersion.cmake,
            # never written out again here. The literal that used to stand
            # here was last touched at 0.8.0 and went on titling the window
            # "UltraFiler 0.8.0" through every release since.
            ULTRAFILER_VERSION="${ULTRAFILER_VERSION}"
            UCAPP_ICON_PATH="media/appicon/UltraFiler.png"
            $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
    )

    # Embed app icon in .exe (Windows only)
    ultracanvas_embed_app_icon(UltraFiler
        "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraFiler.png")

    # Embed the application manifest + version info (Windows only). The .rc
    # ships its own manifest, so do NOT also call
    # ultracanvas_embed_windows_manifest here (two RT_MANIFEST id=1 resources
    # would collide at resource link time).
    if(WIN32)
        target_sources(UltraFiler PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraFiler/UltraFiler.rc
        )
        # windres/rc.exe resolves the manifest path relative to the .rc file's
        # directory.
        set_source_files_properties(
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraFiler/UltraFiler.rc
            PROPERTIES
                COMPILE_FLAGS "-I${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraFiler"
        )
    endif()

    # No ultracanvas_embed_windows_manifest(UltraFiler) here: UltraFiler.rc
    # above already embeds Apps/UltraFiler/UltraFiler.manifest, which is a
    # superset of the generated one (UTF-8 code page + long paths, plus DPI
    # awareness, common controls v6 and segment heap). A second RT_MANIFEST
    # id=1 resource is a hard error with lld (CLANGARM64), even though GNU ld
    # let the duplicate through silently.

    # ===== UltraFiler as an iOS app (UltraCanvas/OS/iOS/README.md) =====
    # The bundle the way the demo's is made: the shared Info.plist, the
    # bundle identifier under ULTRACANVAS_IOS_BUNDLE_PREFIX, the privacy
    # manifest, the keys App Store Connect checks, the home screen icon,
    # and share/ with what the window reads (GetResourcesDir() is the
    # bundle's share/). The settings, the bookmarks and the folder it opens
    # first are in the app's container (HOME).
    if(IOS)
        set_target_properties(UltraFiler PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/OS/iOS/packaging/Info.plist.in"
            MACOSX_BUNDLE_GUI_IDENTIFIER "${ULTRACANVAS_IOS_BUNDLE_PREFIX}.UltraFiler"
            MACOSX_BUNDLE_BUNDLE_NAME "UltraFiler"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${ULTRAFILER_VERSION}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${ULTRAFILER_VERSION}"
            XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO")
        ultracanvas_ios_privacy_manifest(UltraFiler)
        ultracanvas_ios_bundle_keys(UltraFiler)
        ultracanvas_ios_app_icon(UltraFiler "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraFiler.png")
        # Its Documents folder is shown in the Files app (On My iPhone >
        # UltraFiler), so files reach it and leave it there; and a document
        # is opened where it lies rather than copied in.
        foreach(_uc_key IN ITEMS UIFileSharingEnabled LSSupportsOpeningDocumentsInPlace)
            add_custom_command(TARGET UltraFiler POST_BUILD
                COMMAND sh -c "/usr/libexec/PlistBuddy -c 'Add :${_uc_key} bool true' \"$1\" 2>/dev/null || /usr/libexec/PlistBuddy -c 'Set :${_uc_key} true' \"$1\""
                    sh "$<TARGET_BUNDLE_DIR:UltraFiler>/Info.plist"
                VERBATIM)
        endforeach()
        unset(_uc_key)
        foreach(_uc_dir IN ITEMS media/fonts media/icons media/appicon)
            if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_uc_dir}")
                add_custom_command(TARGET UltraFiler POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_directory
                        "${CMAKE_CURRENT_SOURCE_DIR}/${_uc_dir}"
                        "$<TARGET_BUNDLE_DIR:UltraFiler>/share/${_uc_dir}"
                    VERBATIM)
            endif()
        endforeach()
        unset(_uc_dir)
        # Its own translations, not every application's (cmake/UltraCanvasLocale.cmake).
        ultracanvas_bundle_locale(UltraFiler
            DESTINATION "$<TARGET_BUNDLE_DIR:UltraFiler>/share/media/locale")
    endif()

    # The freedesktop shortcut: the application menu entry, and what registers
    # UltraFiler as a file manager, so that a desktop - and the "Open folder"
    # of the other applications - can open folders in it.
    if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
        # Exec= / TryExec=UltraFiler are resolved against PATH, so the entry is
        # only true if the binary is installed with it.
        install(TARGETS UltraFiler RUNTIME DESTINATION bin)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraFiler/UltraFiler.desktop
                DESTINATION share/applications)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraFiler.png
                DESTINATION share/icons/hicolor/256x256/apps)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraFiler.svg
                DESTINATION share/icons/hicolor/scalable/apps)
        message(STATUS "  UltraFiler desktop entry: share/applications/UltraFiler.desktop")
    endif()

    message(STATUS "  UltraFiler executable: UltraFiler")
endif()

# ===== ULTRAVIEWER APPLICATION =====
# Universal media viewer: one full-window UltraCanvasMediaViewer displaying
# bitmaps, vector graphics, video/audio (with player transport controls),
# documents (PDF), e-books, spreadsheets, 3D models, text and UltraCanvas
# Document containers (*.ucd).
if (BUILD_ULTRAVIEWER_APP)
    message(STATUS "")
    message(STATUS "── Building UltraViewer Application ──")

    add_executable(UltraViewer
            Apps/UltraViewer/main.cpp
            Apps/UltraViewer/UltraViewerWindow.cpp
    )
    # One copy per user; a second start's files open here (UltraCanvasSingleInstance.h).
    ultracanvas_single_instance(UltraViewer)
    # Export dynamic symbols so on-demand plugin modules can resolve core
    # symbols when the core is linked statically (see UltraCanvasDemo).
    set_target_properties(UltraViewer PROPERTIES ENABLE_EXPORTS ON)

    target_include_directories(UltraViewer PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraViewer
    )

    target_link_libraries(UltraViewer PRIVATE
            ${ULTRACANVAS_LIBRARY}
    )
    target_link_libraries(UltraViewer PRIVATE fmt::fmt)

    # Every format plugin this build produced, registered before main(), as
    # in UltraFiler: without it a CorelDRAW, Xara, DXF or DWG file showed only
    # the preview bitmap stored inside it (or nothing), never the drawing,
    # and the 3D formats past STL did not open.
    if(TARGET UltraCanvasAllFormats)
        target_link_libraries(UltraViewer PRIVATE
                ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
    endif()

    # A video's Save as converts it with VideoFX where VideoFX is built: every
    # container its FFmpeg writes. Without it a video simply has no Save as.
    if(TARGET VideoFXUltraCanvasFormats)
        target_link_libraries(UltraViewer PRIVATE VideoFXUltraCanvasFormats)
        target_compile_definitions(UltraViewer PRIVATE ULTRAVIEWER_WITH_VIDEOFX=1)
    endif()

    target_compile_features(UltraViewer PRIVATE cxx_std_20)

    target_compile_definitions(UltraViewer PRIVATE
            # UltraViewer versions itself (Docs/UltraViewer/CHANGELOG.md);
            # PROJECT_VERSION here is the framework's.
            ULTRAVIEWER_VERSION="${ULTRAVIEWER_VERSION}"
            UCAPP_ICON_PATH="media/appicon/UltraViewer.png"
            $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
    )

    # Embed app icon in .exe (Windows only)
    ultracanvas_embed_app_icon(UltraViewer
        "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraViewer.png")

    # Embed manifest with UTF-8 active code page (Windows only) - the viewer
    # opens arbitrary paths, so narrow Win32/CRT calls must read them as UTF-8.
    ultracanvas_embed_windows_manifest(UltraViewer)

    # The freedesktop shortcut. This is what registers UltraViewer with the
    # desktop as a handler for the media it displays — and so what makes a
    # file opened from a filer, or dropped on its icon in a dock or taskbar,
    # arrive as an argument, the same path `UltraViewer photo.jpg` takes.
    # It is also what gives UltraFiler a name for the viewer's icon.
    if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
        # Exec=UltraViewer / TryExec=UltraViewer are resolved against PATH, so
        # the entry is only true if the binary is installed with it.
        install(TARGETS UltraViewer RUNTIME DESTINATION bin)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraViewer/UltraViewer.desktop
                DESTINATION share/applications)
        # Icon=UltraViewer is an icon *name*: it is resolved through the
        # installed themes, so the files have to land in one. The PNG is
        # rendered from the SVG, so both sizes carry the same artwork.
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraViewer.png
                DESTINATION share/icons/hicolor/256x256/apps)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraViewer.svg
                DESTINATION share/icons/hicolor/scalable/apps)
        message(STATUS "  UltraViewer desktop entry: share/applications/UltraViewer.desktop")
    endif()

    message(STATUS "  UltraViewer executable: UltraViewer")
endif()

# ===== ULTRAPAINT APPLICATION =====
# Bitmap editor on the framework's raster-editing layer (UCRasterDocument,
# brush engine, UltraCanvasPaintSurface) with PixelFX for the filters.
if (BUILD_ULTRAPAINT_APP)
    message(STATUS "")
    message(STATUS "── Building UltraPaint Application ──")
    # The Adjust panel's histogram is the chart engine's UltraCanvasHistogramChart.
    if(NOT ULTRACANVAS_ENABLE_CHARTS)
        message(FATAL_ERROR "UltraPaint needs the chart engine (the Adjust panel's histogram): configure with "
            "-DULTRACANVAS_ENABLE_CHARTS=ON, or with -DBUILD_ULTRAPAINT_APP=OFF")
    endif()

    add_executable(UltraPaint
            Apps/UltraPaint/main.cpp
            Apps/UltraPaint/UltraPaintWindow.cpp
            Apps/UltraPaint/UltraPaintTools.cpp
            Apps/UltraPaint/UltraPaintFilters.cpp
            Apps/UltraPaint/UltraPaintDialogs.cpp
            Apps/UltraPaint/UltraPaintAdjustments.cpp
            Apps/UltraPaint/UltraPaintAdjustPanel.cpp
            Apps/UltraPaint/UltraPaintRecovery.cpp
            Apps/UltraPaint/UltraPaintSettingsDialog.cpp
    )
    if(NOT EMSCRIPTEN)
        # One copy per user; a second start's files open here (UltraCanvasSingleInstance.h).
        # A page has no second copy to hand files to.
        ultracanvas_single_instance(UltraPaint)
        # Export dynamic symbols so on-demand plugin modules can resolve core
        # symbols when the core is linked statically (see UltraCanvasDemo).
        set_target_properties(UltraPaint PROPERTIES ENABLE_EXPORTS ON)
    endif()

    target_include_directories(UltraPaint PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraPaint
    )

    target_link_libraries(UltraPaint PRIVATE
            ${ULTRACANVAS_LIBRARY}
    )

    # Paste with nothing on the clipboard offers the newest image of the
    # clipboard history UltraDesktop keeps; Edit > Paste Last Copied Image.
    if(TARGET UltraClipboardHistory)
        target_link_libraries(UltraPaint PRIVATE UltraClipboardHistory)
        target_compile_definitions(UltraPaint PRIVATE ULTRAPAINT_HAVE_CLIPBOARD_HISTORY=1)
    endif()

    # The 3D model formats. Core reads STL by itself; OBJ, PLY, COLLADA, FBX,
    # X3D, Alembic, MilkShape, .blend and STEP arrive with this plugin, and
    # linking it is also what defines ULTRACANVAS_HAS_MODELS_PLUGIN so
    # main.cpp registers it. Without it, Import still works — for STL only.
    if(TARGET ${ULTRACANVAS_MODELS_PLUGIN_TARGET})
        target_link_libraries(UltraPaint PRIVATE ${ULTRACANVAS_MODELS_PLUGIN_TARGET})
    endif()

    target_compile_features(UltraPaint PRIVATE cxx_std_20)

    # ===== UltraPaint as a web page (emcmake; UltraCanvas/OS/WASM/README.md) =====
    # UltraPaint.html with its .js, .wasm and .data: the fonts, the icons and the
    # app icon preloaded at /share/ (GetResourcesDir() in the browser), and a
    # shell page of its own. Built when asked for (the root's
    # WebAssembly defaults switch the app off): -DBUILD_ULTRAPAINT_APP=ON, as the
    # baseline variant of .github/workflows/wasm-build.yml does. Open and
    # Save are the browser's file picker and downloads, through the file
    # loader (Docs/UltraCanvas/UltraCanvasWebAssembly.md).
    if(EMSCRIPTEN)
        # The tool icons are SVG, which the browser's libvips does not read:
        # the Vector plugin does. Linking it defines
        # ULTRACANVAS_HAS_VECTOR_PLUGIN, and main.cpp registers it.
        if(TARGET UltraCanvasVectorPlugin)
            target_link_libraries(UltraPaint PRIVATE UltraCanvasVectorPlugin)
        endif()
        set_target_properties(UltraPaint PROPERTIES SUFFIX ".html")
        foreach(_web_preload media/fonts media/icons media/appicon/UltraPaint.png)
            target_link_options(UltraPaint PRIVATE
                "SHELL:--preload-file ${CMAKE_CURRENT_SOURCE_DIR}/${_web_preload}@/share/${_web_preload}")
        endforeach()
        unset(_web_preload)
        target_link_options(UltraPaint PRIVATE
            "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraPaint/web/shell.html")
        set_property(TARGET UltraPaint APPEND PROPERTY LINK_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraPaint/web/shell.html")
    endif()

    target_compile_definitions(UltraPaint PRIVATE
            # UltraPaint versions itself: Docs/UltraPaint/CHANGELOG.md is the
            # single source of this number (cmake/UltraCanvasVersion.cmake).
            ULTRAPAINT_VERSION="${ULTRAPAINT_VERSION}"
            UCAPP_ICON_PATH="media/appicon/UltraPaint.png"
            $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
    )

    # Embed app icon in .exe (Windows only)
    ultracanvas_embed_app_icon(UltraPaint
        "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraPaint.png")

    # Embed manifest with UTF-8 active code page (Windows only) - the editor
    # opens arbitrary paths, so narrow Win32/CRT calls must read them as UTF-8.
    ultracanvas_embed_windows_manifest(UltraPaint)

    # The freedesktop shortcut. This is what registers UltraPaint with the
    # desktop as a handler for images, drawings and 3D models — and so what
    # makes a file dropped on its icon in a dock, a taskbar or on the desktop
    # arrive as an argument, the same path File > Open takes. The .xml names
    # the one type that is ours (.ucraster); everything else it opens is
    # already in the system MIME database.
    if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
        # Exec=UltraPaint / TryExec=UltraPaint are resolved against PATH, so
        # the entry is only true if the binary is installed with it.
        install(TARGETS UltraPaint RUNTIME DESTINATION bin)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraPaint/UltraPaint.desktop
                DESTINATION share/applications)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraPaint/UltraPaint-mimetypes.xml
                DESTINATION share/mime/packages)
        # Icon=UltraPaint is an icon *name*: it is resolved through the
        # installed themes, so the files have to land in one.
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraPaint.png
                DESTINATION share/icons/hicolor/256x256/apps)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraPaint.svg
                DESTINATION share/icons/hicolor/scalable/apps)
        message(STATUS "  UltraPaint desktop entry: share/applications/UltraPaint.desktop")
    endif()

    message(STATUS "  UltraPaint executable: UltraPaint")
endif()

# ===== ARTCREATOR APPLICATION =====
# Vector drawing editor on the framework's vector editing layer
# (VectorStorage::VectorDocument, VectorEdit, UltraCanvasVectorCanvas) with
# the Vector plugin's converters for the file formats.
if (BUILD_ARTCREATOR_APP)
    message(STATUS "")
    message(STATUS "── Building ArtCreator Application ──")

    add_executable(ArtCreator
            Apps/ArtCreator/main.cpp
            Apps/ArtCreator/ArtCreatorWindow.cpp
            Apps/ArtCreator/ArtCreatorCommands.cpp
            Apps/ArtCreator/ArtCreatorScript.cpp
            Apps/ArtCreator/ArtCreatorScriptRecorder.cpp
            Apps/ArtCreator/ArtCreatorPages.cpp
            Apps/ArtCreator/ArtCreatorTools.cpp
            Apps/ArtCreator/ArtCreatorDialogs.cpp
            Apps/ArtCreator/ArtCreatorIcon.cpp
            Apps/ArtCreator/ArtCreatorPictureEffects.cpp
    )
    if(NOT EMSCRIPTEN)
        # One copy per user; a second start's files open here (UltraCanvasSingleInstance.h).
        # A page has no second copy to hand files to.
        ultracanvas_single_instance(ArtCreator)
        set_target_properties(ArtCreator PROPERTIES ENABLE_EXPORTS ON)
    endif()

    target_include_directories(ArtCreator PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/ArtCreator
    )

    target_link_libraries(ArtCreator PRIVATE
            ${ULTRACANVAS_LIBRARY}
    )

    # The file formats. Linking the Vector plugin is also what defines
    # ULTRACANVAS_HAS_VECTOR_PLUGIN, so main.cpp registers it and the window
    # gets Open / Save; without it (the plugin is off by default) the editor
    # draws and says so on Open and Save.
    if(TARGET UltraCanvasVectorPlugin)
        target_link_libraries(ArtCreator PRIVATE UltraCanvasVectorPlugin)
        message(STATUS "  ArtCreator: Vector plugin linked (file formats available)")
    else()
        message(STATUS "  ArtCreator: no Vector plugin - build with -DULTRACANVAS_PLUGIN_VECTOR=ON for file formats")
    endif()

    # Arrange > Trace Bitmap: the Vectorizer plugin (VTracer) turns a picture
    # into shapes. Linking it defines ULTRACANVAS_HAS_VECTORIZER_PLUGIN; without
    # it the two Trace commands stay greyed.
    if(TARGET UltraCanvasVectorizerPlugin)
        target_link_libraries(ArtCreator PRIVATE UltraCanvasVectorizerPlugin)
        message(STATUS "  ArtCreator: Vectorizer plugin linked (Trace Bitmap available)")
    endif()

    target_compile_features(ArtCreator PRIVATE cxx_std_20)

    # ===== ArtCreator as a web page (emcmake; UltraCanvas/OS/WASM/README.md) =====
    # ArtCreator.html with its .js, .wasm and .data: the fonts, the icons and the
    # app icon preloaded at /share/ (GetResourcesDir() in the browser), and a
    # shell page of its own. Built when asked for (the root's
    # WebAssembly defaults switch the app off): -DBUILD_ARTCREATOR_APP=ON, as the
    # baseline variant of .github/workflows/wasm-build.yml does. Open and
    # Save are the browser's file picker and downloads, through the file
    # loader (Docs/UltraCanvas/UltraCanvasWebAssembly.md).
    if(EMSCRIPTEN)
        set_target_properties(ArtCreator PROPERTIES SUFFIX ".html")
        foreach(_web_preload media/fonts media/icons media/appicon/ArtCreator.png)
            target_link_options(ArtCreator PRIVATE
                "SHELL:--preload-file ${CMAKE_CURRENT_SOURCE_DIR}/${_web_preload}@/share/${_web_preload}")
        endforeach()
        unset(_web_preload)
        target_link_options(ArtCreator PRIVATE
            "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/Apps/ArtCreator/web/shell.html")
        set_property(TARGET ArtCreator APPEND PROPERTY LINK_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/Apps/ArtCreator/web/shell.html")
    endif()

    target_compile_definitions(ArtCreator PRIVATE
            # ArtCreator versions itself: Docs/ArtCreator/CHANGELOG.md is the
            # single source of this number (cmake/UltraCanvasVersion.cmake).
            ARTCREATOR_VERSION="${ARTCREATOR_VERSION}"
            UCAPP_ICON_PATH="media/appicon/ArtCreator.png"
            $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
    )

    ultracanvas_embed_app_icon(ArtCreator
        "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/ArtCreator.png")
    ultracanvas_embed_windows_manifest(ArtCreator)

    if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
        install(TARGETS ArtCreator RUNTIME DESTINATION bin)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/Apps/ArtCreator/ArtCreator.desktop
                DESTINATION share/applications)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/ArtCreator.png
                DESTINATION share/icons/hicolor/256x256/apps)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/ArtCreator.svg
                DESTINATION share/icons/hicolor/scalable/apps)
        message(STATUS "  ArtCreator desktop entry: share/applications/ArtCreator.desktop")
    endif()

    message(STATUS "  ArtCreator executable: ArtCreator")
endif()

# ===== ULTRAAI APPLICATION =====
# Dashboard demo for the UltraAI module: grid of icon-buttons, modal
# dialog per capability, backed by the in-process mock adapters.
if(BUILD_ULTRAAI_APP AND NOT TARGET UltraAI_Core)
    message(STATUS "UltraAIApp skipped: requires the UltraAI module (BUILD_ULTRAAI_MODULE=ON)")
endif()
if(BUILD_ULTRAAI_APP AND TARGET UltraAI_Core)
    message(STATUS "")
    message(STATUS "── Building UltraAI Dashboard Application ──")

    add_executable(UltraAIApp
        Apps/UltraAIApp/main.cpp
        Apps/UltraAIApp/UltraAIDashboard.cpp
        Apps/UltraAIApp/UltraAIServiceDialog.cpp
        Apps/UltraAIApp/UltraAIDialogs.cpp
        Apps/UltraAIApp/UltraAIEndpoints.cpp
        Apps/UltraAIApp/UltraAISettingsDialog.cpp
        Apps/UltraAIApp/UltraAIAppSettings.cpp
        Apps/UltraAIApp/UltraAISettingsWindow.cpp
        Apps/UltraAIApp/UltraAITopicsPage.cpp
        Apps/UltraAIApp/UltraAISettingsWidgets.cpp
        Apps/UltraAIApp/UltraAILocalModelsPage.cpp
        Apps/UltraAIApp/UltraAIColibriPage.cpp
        Apps/UltraAIApp/UltraAIPoolWorker.cpp
        Apps/UltraAIApp/UltraAIPoolBackground.cpp
        Apps/UltraAIApp/UltraAIPoolSharing.cpp
        Apps/UltraAIApp/UltraAIPoolPages.cpp
        Apps/UltraAIApp/UltraAILocalModelText.cpp
        Apps/UltraAIApp/UltraAIHuggingFaceDialog.cpp
        Apps/UltraAIApp/UltraAICatalogueSourcesDialog.cpp
        Apps/UltraAIApp/UltraAIChatDialog.cpp
        Apps/UltraAIApp/UltraAIImageDialog.cpp
        Apps/UltraAIApp/UltraAITranslatorDialog.cpp
        Apps/UltraAIApp/UltraAIAgentDialog.cpp
        Apps/UltraAIApp/UltraAIAgentTools.cpp
    )
    # One copy per user (UltraCanvasSingleInstance.h).
    ultracanvas_single_instance(UltraAIApp)

    target_include_directories(UltraAIApp PRIVATE
        ${ULTRACANVAS_INCLUDE_DIRS}
        ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraAIApp
    )

    target_link_libraries(UltraAIApp PRIVATE
        ${ULTRACANVAS_LIBRARY}
        UltraAI_Core
        UltraAI_Pool
    )
    if(TARGET UltraAI_UI)
        target_link_libraries(UltraAIApp PRIVATE UltraAI_UI)
    endif()
    # Every format plugin of this build, registered before main() with no
    # code here: the picture attached to a chat may be a drawing or a 3D model
    # (UltraCanvasFileLoader::LoadPictureAs).
    if(TARGET UltraCanvasAllFormats)
        target_link_libraries(UltraAIApp PRIVATE
                ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
    endif()

    if(TARGET fmt::fmt)
        target_link_libraries(UltraAIApp PRIVATE fmt::fmt)
    endif()

    target_compile_features(UltraAIApp PRIVATE cxx_std_20)

    target_compile_definitions(UltraAIApp PRIVATE
        # UltraAI versions itself: Docs/UltraAI/CHANGELOG.md is the single
        # source of this number (cmake/UltraCanvasVersion.cmake).
        ULTRAAI_APP_VERSION="${ULTRAAI_VERSION}"
        UCAPP_ICON_PATH="media/appicon/UltraAI.png"
        $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
    )

    # Embed app icon in .exe (Windows only)
    ultracanvas_embed_app_icon(UltraAIApp
        "${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraAI.png")

    # The freedesktop shortcut: the application menu entry, and the icon
    # name it carries resolved through the installed themes.
    if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
        # Exec=UltraAIApp / TryExec=UltraAIApp are resolved against PATH, so
        # the entry is only true if the binary is installed with it.
        install(TARGETS UltraAIApp RUNTIME DESTINATION bin)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraAIApp/UltraAI.desktop
                DESTINATION share/applications)
        # Icon=UltraAI is an icon *name*: it is resolved through the
        # installed themes, so the files have to land in one.
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraAI.png
                DESTINATION share/icons/hicolor/256x256/apps)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/media/appicon/UltraAI.svg
                DESTINATION share/icons/hicolor/scalable/apps)
        message(STATUS "  UltraAI desktop entry: share/applications/UltraAI.desktop")
    endif()

    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(UltraAIApp PRIVATE)
    endif()

    message(STATUS "  UltraAI executable: UltraAIApp")

    # Sharing with an Ultra AI Pool while UltraAI is closed, as the process it
    # is. Linux only: elsewhere the startup list it is in is the account's own.
    if(ULTRAAI_BUILD_TESTS AND TARGET UltraVault AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
        add_executable(ultraai_test_pool_background
            UltraAI/tests/test_pool_background.cpp
            Apps/UltraAIApp/UltraAIPoolWorker.cpp
            Apps/UltraAIApp/UltraAIPoolBackground.cpp
            Apps/UltraAIApp/UltraAIEndpoints.cpp
            Apps/UltraAIApp/UltraAIAppSettings.cpp
        )
        target_include_directories(ultraai_test_pool_background PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraAIApp
        )
        target_link_libraries(ultraai_test_pool_background PRIVATE
            ${ULTRACANVAS_LIBRARY} UltraAI_Core UltraAI_Pool)
        target_compile_features(ultraai_test_pool_background PRIVATE cxx_std_20)
        target_compile_definitions(ultraai_test_pool_background PRIVATE
            ULTRAAI_APP_VERSION="${ULTRAAI_VERSION}")
        add_test(NAME ultraai.pool_background COMMAND ultraai_test_pool_background)
        set_tests_properties(ultraai.pool_background PROPERTIES TIMEOUT 300)

        # The endpoints: their file, and what an adapter is given.
        add_executable(ultraai_test_endpoints
            UltraAI/tests/test_endpoints.cpp
            Apps/UltraAIApp/UltraAIEndpoints.cpp
            Apps/UltraAIApp/UltraAIAppSettings.cpp
        )
        target_include_directories(ultraai_test_endpoints PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraAIApp
        )
        target_link_libraries(ultraai_test_endpoints PRIVATE
            ${ULTRACANVAS_LIBRARY} UltraAI_Core)
        target_compile_features(ultraai_test_endpoints PRIVATE cxx_std_20)
        add_test(NAME ultraai.endpoints COMMAND ultraai_test_endpoints)
    endif()
endif()

if (BUILD_CSSLAYOUT_TESTS)
    add_executable(CSSLayoutTests Apps/CSSLayoutTests/main.cpp)
    target_include_directories(CSSLayoutTests PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(CSSLayoutTests PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(CSSLayoutTests PRIVATE cxx_std_20)
endif()

# ===== ULTRAMAIL GUI APPLICATION =====
# The full UI executable is defined alongside the engine in
# Apps/UltraMail/CMakeLists.txt (target: UltraMail), built whenever
# BUILD_ULTRAMAIL is ON and the UltraCanvas UI library is available.

# ===== EMAILCLEANER GUI APPLICATION =====
# Likewise defined alongside its engine in Apps/EmailCleaner/CMakeLists.txt
# (target: EmailCleaner), built whenever BUILD_EMAILCLEANER is ON and the
# UltraCanvas UI library is available.

if (BUILD_TESTS)
    # JSONTests below compiles vendored C (yyjson.c); the project() call only
    # declares CXX, so C must be enabled here - the enable_language(C) inside
    # Tests/CMakeLists.txt does not propagate up to this scope.
    enable_language(C)

    # Headless eBook viewer smoke test (links the full library).
    add_executable(EBookViewerTest Tests/EBookViewerTest.cpp)
    target_include_directories(EBookViewerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(EBookViewerTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(EBookViewerTest PRIVATE cxx_std_20)
    set_target_properties(EBookViewerTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME EBookViewerTest COMMAND EBookViewerTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # Where the HTML reader places an <img> on its line (builder + CSSLayout,
    # headless; links the full library for the image decoder).
    add_executable(HTMLImageAlignTest Tests/HTMLImageAlignTest.cpp)
    target_include_directories(HTMLImageAlignTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(HTMLImageAlignTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(HTMLImageAlignTest PRIVATE cxx_std_20)
    set_target_properties(HTMLImageAlignTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HTMLImageAlignTest COMMAND HTMLImageAlignTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # HTML tables on the CSSLayout table engine: shared columns, spans, px/%
    # widths, nowrap, mail buttons (builder + layout, headless).
    add_executable(HTMLTableLayoutTest Tests/HTMLTableLayoutTest.cpp)
    target_include_directories(HTMLTableLayoutTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(HTMLTableLayoutTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(HTMLTableLayoutTest PRIVATE cxx_std_20)
    set_target_properties(HTMLTableLayoutTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HTMLTableLayoutTest COMMAND HTMLTableLayoutTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # display: flex and grid on the CSSLayout flex / grid engines: items,
    # flex sizing, tracks, auto-fill, named areas, hostile values (builder +
    # layout, headless).
    add_executable(HTMLFlexGridLayoutTest Tests/HTMLFlexGridLayoutTest.cpp)
    target_include_directories(HTMLFlexGridLayoutTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(HTMLFlexGridLayoutTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(HTMLFlexGridLayoutTest PRIVATE cxx_std_20)
    set_target_properties(HTMLFlexGridLayoutTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HTMLFlexGridLayoutTest COMMAND HTMLFlexGridLayoutTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # UltraCanvasWebView on a fake web: loading, links, fragments, history and
    # scroll positions, error pages, late pictures (headless).
    add_executable(WebViewTest Tests/WebViewTest.cpp)
    target_include_directories(WebViewTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(WebViewTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(WebViewTest PRIVATE cxx_std_20)
    set_target_properties(WebViewTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WebViewTest COMMAND WebViewTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # <video> and <audio>: the builder's media requests and fallback content,
    # and the web view's players kept across rebuilds (headless; plays a WAV
    # when the build has a media backend).
    add_executable(HTMLMediaTest Tests/HTMLMediaTest.cpp)
    target_include_directories(HTMLMediaTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(HTMLMediaTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(HTMLMediaTest PRIVATE cxx_std_20)
    set_target_properties(HTMLMediaTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HTMLMediaTest COMMAND HTMLMediaTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # HTML forms with real widgets: encodings, the builder's widgets and their
    # places, the entry list, submit / Enter / reset, radio groups, form="id",
    # what was typed across a rebuild (headless).
    add_executable(HTMLFormsTest Tests/HTMLFormsTest.cpp)
    target_include_directories(HTMLFormsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(HTMLFormsTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_definitions(HTMLFormsTest PRIVATE UC_MEDIA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/media")
    target_compile_features(HTMLFormsTest PRIVATE cxx_std_20)
    set_target_properties(HTMLFormsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HTMLFormsTest COMMAND HTMLFormsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # A plain inline element's box: margin, border and padding as room in its
    # line, its background painted, a bordered one or a mail button as a box
    # on the line (builder + layout + paint, headless).
    add_executable(HTMLInlineBoxTest Tests/HTMLInlineBoxTest.cpp)
    target_include_directories(HTMLInlineBoxTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(HTMLInlineBoxTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(HTMLInlineBoxTest PRIVATE cxx_std_20)
    set_target_properties(HTMLInlineBoxTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HTMLInlineBoxTest COMMAND HTMLInlineBoxTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # Mutated HTML through parser, builder and layout: a crash or a hang
    # fails it (Tests/Fuzz/README.md; the parser and CSS have their own
    # targets in Tests/Fuzz, which need no UI library).
    add_executable(HTMLBuilderFuzzSmoke Tests/Fuzz/HTMLBuilderFuzz.cpp Tests/Fuzz/FuzzSmokeMain.cpp)
    target_include_directories(HTMLBuilderFuzzSmoke PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(HTMLBuilderFuzzSmoke PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(HTMLBuilderFuzzSmoke PRIVATE cxx_std_20)
    set_target_properties(HTMLBuilderFuzzSmoke PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HTMLBuilderFuzzSmoke
             COMMAND HTMLBuilderFuzzSmoke -runs=400 -max_len=16384
                     -dict=${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fuzz/html.dict
                     ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fuzz/corpus/html
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(HTMLBuilderFuzzSmoke PROPERTIES TIMEOUT 600)

    # Mutated PowerPoint 97-2003 streams through the .ppt reader: a crash or
    # a hang fails it (Tests/Fuzz/README.md).
    add_executable(PptReaderFuzzSmoke Tests/Fuzz/PptReaderFuzz.cpp Tests/Fuzz/FuzzSmokeMain.cpp)
    target_include_directories(PptReaderFuzzSmoke PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(PptReaderFuzzSmoke PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(PptReaderFuzzSmoke PRIVATE cxx_std_20)
    set_target_properties(PptReaderFuzzSmoke PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PptReaderFuzzSmoke
             COMMAND PptReaderFuzzSmoke -runs=1500 -seed=7 -max_len=131072
                     -dict=${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fuzz/ppt.dict
                     ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fuzz/corpus/ppt
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(PptReaderFuzzSmoke PROPERTIES TIMEOUT 600)

    # Every UltraCanvasUIElement constructor makes a border-box element: a
    # widget's size includes its padding and border however it was built.
    add_executable(UIElementBoxSizingTest Tests/UIElementBoxSizingTest.cpp)
    target_include_directories(UIElementBoxSizingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(UIElementBoxSizingTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(UIElementBoxSizingTest PRIVATE cxx_std_20)
    set_target_properties(UIElementBoxSizingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UIElementBoxSizingTest COMMAND UIElementBoxSizingTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # The chip group, the card, the collapsible panel and the sidebar
    # navigation: selection rules, structure, folding and geometry, laid out
    # by the CSSLayout engine and fed events, no window.
    add_executable(UIWidgetsTest Tests/UIWidgetsTest.cpp)
    target_include_directories(UIWidgetsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(UIWidgetsTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(UIWidgetsTest PRIVATE cxx_std_20)
    set_target_properties(UIWidgetsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UIWidgetsTest COMMAND UIWidgetsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # UltraCanvasJSON unit tests (DataFormats section). Compiles only the JSON
    # module and its vendored engine, so it runs headless without the UI stack.
    add_executable(JSONTests
        Tests/DataFormats/JSONTests.cpp
        UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
        UltraCanvas/third_party/yyjson/yyjson.c
    )
    target_include_directories(JSONTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/include
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/third_party/yyjson
    )
    target_compile_features(JSONTests PRIVATE cxx_std_20)
    set_target_properties(JSONTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME JSONTests COMMAND JSONTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # UltraCanvasMoney unit tests. The subject is header-only and free of every
    # other UltraCanvas header, so this target compiles one file and links
    # nothing - which is the point: the money arithmetic an accounting
    # application depends on is verifiable without the UI stack.
    add_executable(MoneyTests Tests/MoneyTests.cpp)
    target_include_directories(MoneyTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/include)
    target_compile_features(MoneyTests PRIVATE cxx_std_20)
    set_target_properties(MoneyTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MoneyTests COMMAND MoneyTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # Hardware inventory tests: formatters, identifier masking, the query
    # selector, report shape and the invariants a live capture must hold.
    # Compiles the module and its platform probe only, so it runs headless.
    if(WIN32)
        set(_uc_hardwareinfo_backend
            UltraCanvas/OS/MSWindows/UltraCanvasWindowsHardwareInfo.cpp)
    elseif(APPLE)
        set(_uc_hardwareinfo_backend
            UltraCanvas/OS/MacOS/UltraCanvasMacOSHardwareInfo.cpp)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(_uc_hardwareinfo_backend
            UltraCanvas/OS/Linux/UltraCanvasLinuxHardwareInfo.cpp)
    else()
        # No native probe: the fallback inside the module itself is linked.
        set(_uc_hardwareinfo_backend "")
    endif()
    add_executable(HardwareInfoTests
        Tests/HardwareInfoTest.cpp
        UltraCanvas/core/UltraCanvasHardwareInfo.cpp
        ${_uc_hardwareinfo_backend}
        UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
        UltraCanvas/third_party/yyjson/yyjson.c
    )
    target_include_directories(HardwareInfoTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/include
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/third_party/yyjson
    )
    target_compile_features(HardwareInfoTests PRIVATE cxx_std_20)
    # The report's texts go through Tr; UltraLocalisation is UI-free.
    target_link_libraries(HardwareInfoTests PRIVATE UltraLocalisation)
    target_compile_definitions(HardwareInfoTests PRIVATE
        HARDWAREINFO_LOCALE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/media/locale")
    if(WIN32)
        target_link_libraries(HardwareInfoTests PRIVATE
            iphlpapi wlanapi setupapi bthprops ole32 advapi32 ws2_32)
    elseif(APPLE)
        # Named directly rather than through the library's find_library results:
        # those live in the UltraCanvas/ subdirectory scope, not this one.
        target_link_libraries(HardwareInfoTests PRIVATE
            "-framework IOKit" "-framework CoreFoundation")
    endif()
    set_target_properties(HardwareInfoTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HardwareInfoTests COMMAND HardwareInfoTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # NetworkMonitor unit tests: the /proc/net parser against fixture text,
    # the per-process roll-up, endpoint formatting, and - where this platform
    # has a backend - that a socket the test opens appears in the snapshot
    # attributed to the test's own PID. Links only NetworkMonitor, so it runs
    # headless.
    add_executable(NetworkMonitorTests Tests/NetworkMonitorTests.cpp)
    target_link_libraries(NetworkMonitorTests PRIVATE NetworkMonitor)
    target_compile_features(NetworkMonitorTests PRIVATE cxx_std_20)
    set_target_properties(NetworkMonitorTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME NetworkMonitorTests COMMAND NetworkMonitorTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # AudioFX unit tests: every effect on sounds whose answer is known (tones,
    # impulses, constant levels, silence), refused parameters, the effect chain
    # and the waveform envelope. Links only AudioFX, so it runs headless.
    add_executable(AudioFXTests Tests/AudioFXTests.cpp)
    target_link_libraries(AudioFXTests PRIVATE AudioFX)
    target_compile_features(AudioFXTests PRIVATE cxx_std_20)
    set_target_properties(AudioFXTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AudioFXTests COMMAND AudioFXTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # UltraCrypt unit tests (Tests/CryptTests.cmake, shared with
    # the ULTRACANVAS_BUILD_CRYPT_TESTS option).
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/CryptTests.cmake)

    # UltraToDo's task model and store: the latest start, the order by
    # urgency, reminders and alarms given once, the task file and the
    # attachments under a Thai-and-emoji folder. Headless.
    if(TARGET UltraToDoCore)
        add_executable(UltraToDoTests Tests/UltraToDoTests.cpp)
        target_link_libraries(UltraToDoTests PRIVATE UltraToDoCore)
        set_target_properties(UltraToDoTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraToDoTests COMMAND UltraToDoTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # UltraAlbum's dates and thumbnails, and the photo library beneath them:
    # Android's listing read, EXIF dates, folders listed with their pictures.
    # Headless.
    if(TARGET UltraAlbumCore)
        add_executable(UltraAlbumTests Tests/UltraAlbumTests.cpp)
        target_link_libraries(UltraAlbumTests PRIVATE UltraAlbumCore)
        set_target_properties(UltraAlbumTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraAlbumTests COMMAND UltraAlbumTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
    # UltraAlbum's window over a gallery the test plays: what each answer to
    # the permission question shows, limited access, changes of the gallery.
    # Opens a real window, so it runs under Xvfb and skips itself without a
    # DISPLAY.
    if(TARGET UltraAlbumUi)
        add_executable(UltraAlbumWindowTest Tests/UltraAlbumWindowTest.cpp)
        target_link_libraries(UltraAlbumWindowTest PRIVATE UltraAlbumUi)
        set_target_properties(UltraAlbumWindowTest PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraAlbumWindowTest COMMAND UltraAlbumWindowTest
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # UltraDrivers' engine: what apt, CUPS and SANE print read back, what each
    # printer and scanner still needs, and the installing script run with
    # stand-ins for apt and CUPS. Headless, installs nothing.
    if(TARGET UltraDriversEngine)
        add_executable(UltraDriversTests Tests/UltraDriversTests.cpp)
        target_link_libraries(UltraDriversTests PRIVATE UltraDriversEngine)
        target_compile_definitions(UltraDriversTests PRIVATE
            ULTRADRIVERS_HELPER="${CMAKE_CURRENT_SOURCE_DIR}/media/UltraDrivers/ultradrivers-helper")
        set_target_properties(UltraDriversTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraDriversTests COMMAND UltraDriversTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # FontFinder's core: the catalogue's checks, its signature, a mirror in a
    # folder (downloads checked against their hashes, a damaged one refused),
    # the filters, and - on Linux, in a font folder of its own - a family
    # installed and taken away again. Headless.
    if(TARGET FontFinderCore)
        add_executable(FontFinderTests Tests/FontFinderTests.cpp)
        target_link_libraries(FontFinderTests PRIVATE FontFinderCore)
        target_compile_definitions(FontFinderTests PRIVATE
            ULTRACANVAS_TEST_FONTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/media/fonts")
        set_target_properties(FontFinderTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME FontFinderTests COMMAND FontFinderTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # UltraCharMap's text half: a code point written as UTF-8, UTF-16 and
    # HTML, and the Find box's forms (a character, U+20AC, &#8364; ...) read
    # back. Headless.
    if(TARGET UltraCharMapCore)
        add_executable(UltraCharMapTests Tests/UltraCharMapTests.cpp)
        target_link_libraries(UltraCharMapTests PRIVATE UltraCharMapCore)
        set_target_properties(UltraCharMapTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraCharMapTests COMMAND UltraCharMapTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # What QRreader makes of a code's content: which site a link really goes
    # to, what may be opened at all, and what stays text. Headless.
    if(TARGET QRreaderCore)
        add_executable(QRreaderTests Tests/QRreaderTests.cpp)
        target_link_libraries(QRreaderTests PRIVATE QRreaderCore)
        set_target_properties(QRreaderTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME QRreaderTests COMMAND QRreaderTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
    # QRreader's window in both its forms: a desktop's start page, a phone's
    # upright, sideways and on a small screen, a picture another app hands
    # over, the back key. Opens a real window, so it runs under Xvfb and skips
    # itself without a DISPLAY.
    if(TARGET QRreaderUi)
        add_executable(QRreaderWindowTest Tests/QRreaderWindowTest.cpp)
        target_link_libraries(QRreaderWindowTest PRIVATE QRreaderUi)
        target_compile_definitions(QRreaderWindowTest PRIVATE
            QRREADER_TEST_POSTER="${CMAKE_CURRENT_SOURCE_DIR}/Tests/QRreader/poster.jpg")
        set_target_properties(QRreaderWindowTest PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME QRreaderWindowTest COMMAND QRreaderWindowTest
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # Authenticator vault: confidentiality on disk, wrong-password refusal,
    # tamper detection over the whole container, and durability of each
    # mutation. Links only UltraCrypt and UltraLocalisation, so it runs headless.
    add_executable(UltraAuthenticatorStoreTests
        Tests/UltraAuthenticatorStoreTests.cpp
        Apps/UltraAuthenticator/store/EncryptedFileStore.cpp
        # The default vault folder, and a vault moved into it from where 0.2.6 kept it.
        Apps/UltraAuthenticator/VaultLocation.cpp
    )
    target_link_libraries(UltraAuthenticatorStoreTests PRIVATE UltraCrypt UltraLocalisation)
    target_compile_features(UltraAuthenticatorStoreTests PRIVATE cxx_std_20)
    set_target_properties(UltraAuthenticatorStoreTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraAuthenticatorStoreTests COMMAND UltraAuthenticatorStoreTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # The ULTRA OS account's client (Apps/UltraAccount/core): what it believes
    # of the account's discovery document, a token renewed and the shared
    # session written back, the recovery keys - against an account answered
    # from a table. Headless, no network.
    if(TARGET UltraAccountCore)
        add_executable(UltraAccountClientTests Tests/UltraAccountClientTests.cpp)
        target_include_directories(UltraAccountClientTests PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
        target_link_libraries(UltraAccountClientTests PRIVATE UltraAccountCore)
        target_compile_features(UltraAccountClientTests PRIVATE cxx_std_20)
        set_target_properties(UltraAccountClientTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraAccountClientTests COMMAND UltraAccountClientTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # The affiliate programme's client (Apps/UltraAffiliates/core): what it
    # asks the store, what it makes of the answers and of a refusal, a link
    # with its campaign and the address of its QR code. Headless, no network.
    if(TARGET UltraAffiliatesCore)
        add_executable(UltraAffiliatesClientTests Tests/UltraAffiliatesClientTests.cpp)
        target_include_directories(UltraAffiliatesClientTests PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
        target_link_libraries(UltraAffiliatesClientTests PRIVATE UltraAffiliatesCore)
        target_compile_features(UltraAffiliatesClientTests PRIVATE cxx_std_20)
        set_target_properties(UltraAffiliatesClientTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraAffiliatesClientTests COMMAND UltraAffiliatesClientTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # UltraVerify's core (Apps/UltraVerify/core): what it asks the service and
    # makes of the answers, a shown code checked without a network - expired,
    # changed, signed by a stranger - and the picture of a document, whose
    # covered part is black in what is sent. Headless, no network.
    if(TARGET UltraVerifyCore)
        add_executable(UltraVerifyClientTests Tests/UltraVerifyClientTests.cpp)
        target_include_directories(UltraVerifyClientTests PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
        target_link_libraries(UltraVerifyClientTests PRIVATE UltraVerifyCore)
        target_compile_features(UltraVerifyClientTests PRIVATE cxx_std_20)
        set_target_properties(UltraVerifyClientTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraVerifyClientTests COMMAND UltraVerifyClientTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # The client of the calls for the team (Apps/UltraAdminShared/core): who is
    # signed in, what waits, people, orders and refunds, reports, and what the
    # conversations tell the team. Headless, no network.
    if(TARGET UltraAdminCore)
        add_executable(UltraAdminPortalClientTests Tests/UltraAdminPortalClientTests.cpp)
        target_include_directories(UltraAdminPortalClientTests PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
        target_link_libraries(UltraAdminPortalClientTests PRIVATE UltraAdminCore)
        target_compile_features(UltraAdminPortalClientTests PRIVATE cxx_std_20)
        set_target_properties(UltraAdminPortalClientTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraAdminPortalClientTests COMMAND UltraAdminPortalClientTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # Password vault core: model, encrypted vault file / export round trips,
    # wrong-password refusal, tamper detection, CSV exchange and the
    # generator. Links only UltraCrypt and UltraLocalisation, so it runs headless.
    if(TARGET UltraPasswordCore)
        add_executable(UltraPasswordTests Tests/UltraPasswordTests.cpp)
        target_link_libraries(UltraPasswordTests PRIVATE UltraPasswordCore)
        target_compile_features(UltraPasswordTests PRIVATE cxx_std_20)
        set_target_properties(UltraPasswordTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraPasswordTests COMMAND UltraPasswordTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # UltraPassword's password card in every shipped language: Show and Hide,
    # Copy, the ways to sign in. Builds the card without a window.
    if(TARGET UltraPasswordCore AND TARGET UltraPassword)
        add_executable(UltraPasswordCardTest
            Tests/UltraPasswordCardTest.cpp
            Apps/UltraPassword/ui/EntryCard.cpp
        )
        target_include_directories(UltraPasswordCardTest PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraPassword/ui)
        target_link_libraries(UltraPasswordCardTest PRIVATE UltraPasswordCore ${ULTRACANVAS_LIBRARY})
        target_compile_features(UltraPasswordCardTest PRIVATE cxx_std_20)
        target_compile_definitions(UltraPasswordCardTest PRIVATE
            UC_LOCALE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/media/locale")
        set_target_properties(UltraPasswordCardTest PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraPasswordCardTest COMMAND UltraPasswordCardTest
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # Encrypted backup file: round trip, refusal to reuse the master password,
    # tamper detection, and that a restore never overwrites a live account.
    # Links only UltraCrypt and UltraLocalisation, so it runs headless.
    add_executable(UltraAuthenticatorExportTests
        Tests/UltraAuthenticatorExportTests.cpp
        Apps/UltraAuthenticator/AccountStore.cpp
        Apps/UltraAuthenticator/LockPolicy.cpp
        Apps/UltraAuthenticator/AccountExport.cpp
        Apps/UltraAuthenticator/store/EncryptedFileStore.cpp
        UltraCanvas/Plugins/Documents/UCDCryptoEnvelope.cpp
    )
    target_include_directories(UltraAuthenticatorExportTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraAuthenticator
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/include)
    target_link_libraries(UltraAuthenticatorExportTests PRIVATE UltraCrypt UltraLocalisation)
    target_compile_features(UltraAuthenticatorExportTests PRIVATE cxx_std_20)
    set_target_properties(UltraAuthenticatorExportTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraAuthenticatorExportTests
             COMMAND UltraAuthenticatorExportTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # UltraAuthenticator's window and every dialog in every shipped language:
    # nothing cut off, nothing over anything else, nothing left in English.
    # Opens a real window, so it runs under Xvfb and skips itself without a
    # DISPLAY.
    if(TARGET UltraAuthenticatorUi)
        add_executable(UltraAuthenticatorWindowTest Tests/UltraAuthenticatorWindowTest.cpp)
        target_link_libraries(UltraAuthenticatorWindowTest PRIVATE UltraAuthenticatorUi)
        set_target_properties(UltraAuthenticatorWindowTest PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraAuthenticatorWindowTest COMMAND UltraAuthenticatorWindowTest
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # In-memory QR decode. Unlike the suites around it this one links the whole
    # framework, because the QR plugin is compiled into the UltraCanvas library
    # rather than standing alone. It skips itself cleanly when the library was
    # built without libzbar.
    add_executable(QRCodeScanImageTests Tests/QRCodeScanImageTests.cpp)
    target_link_libraries(QRCodeScanImageTests PRIVATE ${ULTRACANVAS_LIBRARY})
    target_include_directories(QRCodeScanImageTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/include)
    target_compile_features(QRCodeScanImageTests PRIVATE cxx_std_20)
    set_target_properties(QRCodeScanImageTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME QRCodeScanImageTests COMMAND QRCodeScanImageTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # HOTP/TOTP engine and otpauth:// parser: RFC 4226 App. D and RFC 6238
    # App. B vectors, plus the provisioning-URI rejection cases. Links only
    # UltraCrypt, so it runs headless.
    add_executable(UltraOtpTests
        Tests/UltraOtpTests.cpp
    )
    target_link_libraries(UltraOtpTests PRIVATE UltraCrypt)
    target_compile_features(UltraOtpTests PRIVATE cxx_std_20)
    set_target_properties(UltraOtpTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraOtpTests COMMAND UltraOtpTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # Account layer: the boundary the UI talks to. Covers duplicate refusal,
    # HOTP counter durability across a reopen, type-mismatch refusal, and that
    # no seed, URI or label reaches the disk in the clear. Links only
    # UltraCrypt and UltraLocalisation, so it runs headless.
    add_executable(UltraAuthenticatorAccountTests
        Tests/UltraAuthenticatorAccountTests.cpp
        Apps/UltraAuthenticator/AccountStore.cpp
        Apps/UltraAuthenticator/LockPolicy.cpp
        # AccountStore now exports and imports backups, so it needs the export
        # container and the envelope underneath it.
        Apps/UltraAuthenticator/AccountExport.cpp
        UltraCanvas/Plugins/Documents/UCDCryptoEnvelope.cpp
        Apps/UltraAuthenticator/store/EncryptedFileStore.cpp
        # The printable recovery code of a vault's recovery key.
        Apps/UltraAuthenticator/RecoveryCode.cpp
    )
    target_include_directories(UltraAuthenticatorAccountTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraAuthenticator
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/include)
    target_link_libraries(UltraAuthenticatorAccountTests PRIVATE UltraCrypt UltraLocalisation)
    target_compile_features(UltraAuthenticatorAccountTests PRIVATE cxx_std_20)
    set_target_properties(UltraAuthenticatorAccountTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraAuthenticatorAccountTests
             COMMAND UltraAuthenticatorAccountTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # Authenticator lock policy and settings file: the unlock back-off
    # schedule as a pure function of failures and time, and the preferences
    # round trip with clamping of hand-edited values. No crypto, no UI.
    add_executable(UltraAuthenticatorLockTests
        Tests/UltraAuthenticatorLockTests.cpp
        Apps/UltraAuthenticator/LockPolicy.cpp
        Apps/UltraAuthenticator/Preferences.cpp
    )
    target_include_directories(UltraAuthenticatorLockTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraAuthenticator)
    target_compile_features(UltraAuthenticatorLockTests PRIVATE cxx_std_20)
    set_target_properties(UltraAuthenticatorLockTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraAuthenticatorLockTests
             COMMAND UltraAuthenticatorLockTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # Authenticator brand colours: the name of a known service matched to the
    # colour of its card's monogram, and a readable letter on every colour in
    # the table. Header-only, no crypto, no UI.
    add_executable(UltraAuthenticatorBrandColorTests
        Tests/UltraAuthenticatorBrandColorTests.cpp
    )
    target_include_directories(UltraAuthenticatorBrandColorTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Apps/UltraAuthenticator
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/include)
    target_compile_features(UltraAuthenticatorBrandColorTests PRIVATE cxx_std_20)
    set_target_properties(UltraAuthenticatorBrandColorTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraAuthenticatorBrandColorTests
             COMMAND UltraAuthenticatorBrandColorTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # UltraVault unit tests (Tests/VaultTests.cmake, shared with
    # ULTRACANVAS_BUILD_VAULT_TESTS below).
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/VaultTests.cmake)

    # Cross-module: UltraAI's ResolveApiKey resolving apiKeyVaultRef through
    # UltraVault (the path enabled by ULTRAAI_USE_ULTRAVAULT).
    if(TARGET UltraAI_AdapterShared)
        add_executable(UltraAIVaultIntegrationTests
            Tests/UltraAIVaultIntegrationTests.cpp)
        target_link_libraries(UltraAIVaultIntegrationTests PRIVATE
            UltraAI_AdapterShared UltraVault)
        target_compile_features(UltraAIVaultIntegrationTests PRIVATE cxx_std_20)
        set_target_properties(UltraAIVaultIntegrationTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME UltraAIVaultIntegrationTests
                 COMMAND UltraAIVaultIntegrationTests
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()

    # UCD document encryption envelope: round-trip, wrong password, tamper
    # detection and associated-data binding. Regression cover for the silently
    # broken encryption this replaced (Docs/Modules/UltraCrypt/README.md §1.1).
    add_executable(UCDCryptoEnvelopeTests
        Tests/UCDCryptoEnvelopeTests.cpp
        UltraCanvas/Plugins/Documents/UCDCryptoEnvelope.cpp
    )
    target_link_libraries(UCDCryptoEnvelopeTests PRIVATE UltraCrypt)
    target_include_directories(UCDCryptoEnvelopeTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/include)
    target_compile_features(UCDCryptoEnvelopeTests PRIVATE cxx_std_20)
    set_target_properties(UCDCryptoEnvelopeTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UCDCryptoEnvelopeTests COMMAND UCDCryptoEnvelopeTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # Audio encode/decode roundtrip across every save-capable format the
    # build reports (WAV always; FLAC/OGG/Opus/MP3 with their codec libs), and
    # every format it says it opens on a sample file. Both link the full
    # library but run headless - no window or device needed.
    include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/AudioDecodeTests.cmake)

    # ISO-BMFF audio demuxer (the M4A half of the AAC decode path). Builds the
    # MP4 buffers it parses in memory, so it needs neither media assets nor the
    # audio backend - just the two demuxer sources.
    add_executable(Mp4AudioDemuxTest
        Tests/Mp4AudioDemuxTest.cpp
        UltraCanvas/libspecific/Audio/Mp4AudioDemux.cpp)
    target_include_directories(Mp4AudioDemuxTest PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvas/libspecific/Audio)
    target_compile_features(Mp4AudioDemuxTest PRIVATE cxx_std_20)
    set_target_properties(Mp4AudioDemuxTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME Mp4AudioDemuxTest COMMAND Mp4AudioDemuxTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # The audio/video codec registry that drives media classification and the
    # format inventory. Links the full library so it sees the codecs this build
    # actually compiled with, and runs headless.
    add_executable(MediaCodecRegistryTest Tests/MediaCodecRegistryTest.cpp)
    target_include_directories(MediaCodecRegistryTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(MediaCodecRegistryTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(MediaCodecRegistryTest PRIVATE cxx_std_20)
    set_target_properties(MediaCodecRegistryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaCodecRegistryTest COMMAND MediaCodecRegistryTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # The video half of the codec plugin path: a synthetic in-process codec
    # driven through UltraCanvasVideoPlayer and CaptureVideoThumbnail. Needs no
    # media assets and no platform video backend.
    add_executable(VideoCodecPluginTest Tests/VideoCodecPluginTest.cpp)
    target_include_directories(VideoCodecPluginTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(VideoCodecPluginTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(VideoCodecPluginTest PRIVATE cxx_std_20)
    set_target_properties(VideoCodecPluginTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME VideoCodecPluginTest COMMAND VideoCodecPluginTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # The raster-editing layer under UltraPaint: layers, selection, brush
    # engine, document undo / redo, selection-aware PixelFX filters and the
    # PNG / .ucraster round trips. Headless; no window is created.
    add_executable(RasterEditingTest Tests/RasterEditingTest.cpp)
    target_include_directories(RasterEditingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
    target_link_libraries(RasterEditingTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(RasterEditingTest PRIVATE cxx_std_20)
    set_target_properties(RasterEditingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME RasterEditingTest COMMAND RasterEditingTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()

if (BUILD_FILEMANAGER_APP)
    set(UCFILEMANAGER_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/ListView/main.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/Apps/ListView/DemoListViewFileManager.cpp
            a.cpp
    )

    # Create executable
    add_executable(UCFileManager
            ${UCFILEMANAGER_SOURCES}
    )

    # Include directories
    target_include_directories(UCFileManager PRIVATE
            ${ULTRACANVAS_INCLUDE_DIRS}
            ${ULTRACANVAS_ROOT}/include
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    # Link against UltraCanvas core library
    target_link_libraries(UCFileManager PRIVATE
            ${ULTRACANVAS_LIBRARY}
    )

    # Link fmt library
    target_link_libraries(UCFileManager PRIVATE fmt::fmt)

    # Link against plugin libraries if available
    if(ULTRACANVAS_PLUGIN_TARGETS)
        target_link_libraries(UCFileManager PRIVATE
                ${ULTRACANVAS_PLUGIN_TARGETS}
        )
    endif()

    # Compile features
    target_compile_features(UCFileManager PRIVATE cxx_std_20)

    # Compile definitions
    target_compile_definitions(UCFileManager PRIVATE
            UCFILEMANAGER_VERSION="${PROJECT_VERSION}"
            $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
    )

    # Compiler warnings
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(UCFileManager PRIVATE
                -Wall -Wextra
        )
    endif()

    # Set executable properties
    set_target_properties(UCFileManager PROPERTIES
            OUTPUT_NAME "UCFileManager"
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/..
    )

    # Embed manifest with UTF-8 active code page (Windows only)
    ultracanvas_embed_windows_manifest(UCFileManager)
endif()

# Hide console window on Windows Release builds
# Every app whose command line only opens the window (--help and --version
# aside) is a GUI-subsystem program there, so no empty console opens beside
# it; ultracanvas_windows_gui_app() (cmake/UltraCanvasWindowsGuiApp.cmake)
# also attaches it to the prompt's console before main(), so --help and
# --version still print. UltraMail calls it in its own CMakeLists.txt, as do
# the standalone UltraTexter and AnchorPoint builds.
#
# The apps whose command-line modes print into the prompt they were typed at
# - DeviceExplorer (--list), UltraCleaner (--scan), UltraNetMonitor (--list),
# UltraCanvasStart (--check), UltraWeb (--check), UltraClaude (--print),
# UltraDesktop (--windows) and SmartHomeCenter (--list) - are GUI programs as well, each with a console
# companion beside it (ultracanvas_windows_console_companion()): <App>.com,
# which cmd and PowerShell run for the bare name, starts the .exe, waits for
# it and returns its exit code. So the prompt waits as for a console program,
# and the Start menu, Explorer and the sign-in start the .exe without a
# console window. UltraFIBU and UltraPress do the same in their own
# CMakeLists.txt. Debug builds keep the console.
if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(_uc_gui_app
            UltraCanvasDemo Texter UltraFiler UltraViewer UltraPaint ArtCreator
            UCFileManager UltraAIApp EmailCleaner UltraSocial UOSSettings
            UltraClipboard UltraNotifications UltraSnip UltraAuthenticator UltraPassword UltraVideo
            UltraDBAdmin FontFinder UltraCharMap QRreader UltraNewsAdmin UltraCloudAdmin UltraFeedback UltraAdminSupport
            UltraAccount UltraAffiliates UltraVerify UltraAlbum UltraOffice UltraToDo UltraWinManager UOSLocalisation ChatCube)
        if(TARGET ${_uc_gui_app})
            ultracanvas_windows_gui_app(${_uc_gui_app})
        endif()
    endforeach()
    unset(_uc_gui_app)
    foreach(_uc_console_app
            DeviceExplorer UltraCleaner UltraNetMonitor UltraCanvasStart UltraWeb
            UltraClaude UltraDesktop SmartHomeCenter)
        if(TARGET ${_uc_console_app})
            ultracanvas_windows_console_companion(${_uc_console_app})
        endif()
    endforeach()
    unset(_uc_console_app)
endif()

add_custom_target(copy_assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_LIST_DIR}/media ${CMAKE_CURRENT_BINARY_DIR}/share/media
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_LIST_DIR}/Docs ${CMAKE_CURRENT_BINARY_DIR}/share/Docs
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_LIST_DIR}/Apps/DemoApp ${CMAKE_CURRENT_BINARY_DIR}/share/DemoApp
)
if(BUILD_TEXTER_APP)
    add_dependencies(Texter copy_assets)
endif()
if(BUILD_DEMO_APP)
    add_dependencies(UltraCanvasDemo copy_assets)
endif()
if(BUILD_ULTRAFILER_APP)
    add_dependencies(UltraFiler copy_assets)
endif()
if(BUILD_ULTRAVIEWER_APP)
    add_dependencies(UltraViewer copy_assets)
endif()
if(TARGET UltraVideo)
    add_dependencies(UltraVideo copy_assets)
endif()
if(BUILD_ULTRAPAINT_APP)
    add_dependencies(UltraPaint copy_assets)
endif()
if(BUILD_ARTCREATOR_APP)
    add_dependencies(ArtCreator copy_assets)
endif()
if(BUILD_ULTRAAI_APP AND TARGET UltraAIApp)
    # The dashboard reads media/appicon/UltraAI.png from the resources dir,
    # which is this copy in the build tree.
    add_dependencies(UltraAIApp copy_assets)
endif()
# Same reason: both read their media/appicon/<App>.png from the resources dir,
# so the asset copy has to exist before the binary is run out of the build tree.
if(TARGET UltraNetMonitor)
    add_dependencies(UltraNetMonitor copy_assets)
endif()
if(TARGET UltraDBAdmin)
    add_dependencies(UltraDBAdmin copy_assets)
endif()
if(TARGET UltraAuthenticator)
    add_dependencies(UltraAuthenticator copy_assets)
endif()
if(TARGET UltraDrivers)
    # Its icons, and the script that installs (media/UltraDrivers/).
    add_dependencies(UltraDrivers copy_assets)
endif()
if(TARGET DeviceExplorer)
    # Reads media/appicon/DeviceExplorer.png and its tree icons from
    # media/icons/ in the resources dir.
    add_dependencies(DeviceExplorer copy_assets)
endif()

# The LaTeX plugin is a dlopen()ed CMake MODULE - never linked by any app, so
# nothing forces it to rebuild when a core interface header (e.g. IRenderContext)
# changes. A single-target IDE build then rebuilds the core but leaves a stale
# libUltraCanvasLaTeX.so whose baked-in vtable indices no longer match the core,
# crashing on the first cross-module virtual call. Take an explicit build-order
# dependency (NOT a link) so any app that can load the module always rebuilds it.
if(TARGET UltraCanvasLaTeX)
    foreach(_uc_app UltraCanvasDemo Texter UltraFiler UltraViewer UltraAIApp UCFileManager EBookViewerTest)
        if(TARGET ${_uc_app})
            add_dependencies(${_uc_app} UltraCanvasLaTeX)
        endif()
    endforeach()
endif()

# "Report a problem" starts UltraFeedback by name (UltraCanvasDesktopShell::
# LaunchProgram, which looks beside the running executable and then in the
# build tree's other output folders). Another build-order dependency, not a
# link: building and debugging one of these apps alone in an IDE builds the
# report window with it, so the menu entry has something to start.
if(TARGET UltraFeedback)
    foreach(_uc_app Texter UltraTexter UltraPaint ArtCreator UltraOffice UltraClipboard)
        if(TARGET ${_uc_app})
            add_dependencies(${_uc_app} UltraFeedback)
        endif()
    endforeach()
    unset(_uc_app)
endif()

# ===== PACKAGE CONFIGURATION =====
# UltraCanvasConfig.cmake, its version file and the UltraCanvasTargets export
# are generated and installed by UltraCanvas/CMakeLists.txt ("INSTALLATION AND
# THE CMAKE PACKAGE"), where the link interface and the dependency choices they
# describe are in scope. Tests/PackageConsumer builds against the result.

# ===== PACKAGES =====
# Not CPack: what a package must hold - every DLL an application loads, the
# ImageMagick coders renamed away from Windows system DLL names, the CA
# bundle, the vips and libheif modules - is collected by the platform
# scripts, not by install() rules, and a second collection here could only
# disagree with them. Windows: package-win.sh builds the zip and, with
# --installer, the installer from the same folder
# (Windows/Installer/UltraCanvasSetup.nsi, scripts/build-windows-installer.sh).
# Linux: package-linux.sh and appimage/. macOS: package-macos.sh.

# ===== FILE READER FUZZING =====
# CDR, XAR, ODG, EPS and icon readers: smoke runs with BUILD_TESTS, libFuzzer
# binaries under the sanitizers with ULTRACANVAS_BUILD_FUZZERS (clang); see
# Tests/Fuzz/README.md. The HTMLReader's own targets are in Tests/Fuzz.
option(ULTRACANVAS_BUILD_FUZZERS "Build the libFuzzer targets with the sanitizers (clang)" OFF)
include(${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fuzz/ReaderFuzzers.cmake)

# ===== ANOTHER PROJECT'S FOLDERS =====
# Applications and modules kept outside this repository, built as part of it:
# each folder's CMakeLists.txt is added after everything above, so it can use
# every target and every variable of this file. Another edition of an
# application lives in one (Docs/UltraCanvas/UltraCanvasAppExtension.md).
set(ULTRACANVAS_EXTRA_DIRS "" CACHE STRING
    "Folders outside this repository to build with it, absolute, separated by ';'")
foreach(_uc_extra_dir IN LISTS ULTRACANVAS_EXTRA_DIRS)
    get_filename_component(_uc_extra_name "${_uc_extra_dir}" NAME)
    message(STATUS "Extra folder: ${_uc_extra_dir}")
    add_subdirectory("${_uc_extra_dir}" "${CMAKE_BINARY_DIR}/extra/${_uc_extra_name}")
endforeach()
unset(_uc_extra_name)

# ===== FINAL CONFIGURATION SUMMARY =====
message(STATUS "")
message(STATUS "                 Configuration Summary")
message(STATUS "===============================================================")
message(STATUS "  Project:        ${PROJECT_NAME}")
message(STATUS "  Version:        ${PROJECT_VERSION}")
message(STATUS "  Build Type:     ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ Standard:   C++${CMAKE_CXX_STANDARD}")
message(STATUS "  Compiler:       ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "===============================================================")
message(STATUS "  Libraries:")
message(STATUS "    Core:         ${ULTRACANVAS_LIBRARY}")
if(ULTRACANVAS_PLUGIN_TARGETS)
message(STATUS "    Plugins:      ${ULTRACANVAS_PLUGIN_TARGETS}")
else()
message(STATUS "    Plugins:      (none)")
endif()
message(STATUS "===============================================================")
message(STATUS "  Targets:")
if(BUILD_DEMO_APP)
message(STATUS "    Demo App:     ultracanvas_demo")
endif()
if(BUILD_TESTS)
message(STATUS "    Tests:        ultracanvas_tests")
endif()
message(STATUS "===============================================================")
message(STATUS "  Output Directories:")
message(STATUS "    Binaries:     ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
message(STATUS "    Libraries:    ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
message(STATUS "===============================================================")
message(STATUS "")
message(STATUS "Build commands:")
message(STATUS "  cmake --build . --parallel")
message(STATUS "  cmake --build . --target install")
message(STATUS "")

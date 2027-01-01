#!/bin/bash
# package-win.sh - Build and create a standalone Windows distribution with all required DLLs
# Run from an MSYS2 CLANG64 (x86_64) or CLANGARM64 (arm64) shell after building the project
#
# Usage:
#   ./package-win.sh [--no-sign] [--installer] [package-name.zip]
#     --no-sign     Skip Authenticode signing of the EXEs. Signing reads the
#                   certificate's password from ULTRACANVAS_SIGN_PFX_PASSWORD
#                   (SignUltraDemo.ps1 / SignUltraTexter.ps1), and stops on
#                   the one published in the repository's history until the
#                   PFX is put under a new one (-Mode RotatePassword)
#     --installer   Also build the installer from the same folder:
#                   UltraCanvas-Setup-Windows-<version>-<arch>.exe beside the
#                   zip (scripts/build-windows-installer.sh; needs NSIS -
#                   `pacman -S mingw-w64-clang-x86_64-nsis` in CLANG64, or
#                   NSIS for Windows, which CLANGARM64 has to use; CI builds
#                   and installs it on every Windows row)
#
set -e

DO_SIGN=true
DO_INSTALLER=false
PACKAGE_ZIP=""
while [ $# -gt 0 ]; do
    case "$1" in
        --no-sign) DO_SIGN=false; shift ;;
        --installer) DO_INSTALLER=true; shift ;;
        *)         PACKAGE_ZIP="$1"; shift ;;
    esac
done

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
UC_CHANGELOG="$SCRIPT_DIR/Docs/UltraCanvas/CHANGELOG.md"
if [ ! -f "$UC_CHANGELOG" ]; then
    echo "Error: changelog not found at $UC_CHANGELOG" >&2
    exit 1
fi
VERSION=$(sed -nE '1s/^#### [0-9-]+ \*([0-9]+\.[0-9]+\.[0-9]+)\*.*/\1/p' "$UC_CHANGELOG")
if [ -z "$VERSION" ]; then
    echo "Error: could not parse version from $UC_CHANGELOG (expected '#### YYYY-MM-DD *x.y.z*')" >&2
    exit 1
fi
# MSYS2 environment root: /clang64 (Intel, CLANG64) or /clangarm64
# (ARM64, CLANGARM64). MSYSTEM_PREFIX is set by every MSYS2 login shell.
MSYS_PREFIX="${MSYSTEM_PREFIX:-/mingw64}"
MINGW_BIN="$MSYS_PREFIX/bin"
DIST_DIR="dist"

# Architecture label for the package name (aarch64 → arm64 to match the
# artifact naming used on the other platforms).
ARCH="${MSYSTEM_CARCH:-x86_64}"
[ "$ARCH" = "aarch64" ] && ARCH="arm64"

if [ -z "$PACKAGE_ZIP" ]; then
  PACKAGE_ZIP="UltraCanvas-Windows-$VERSION-$ARCH.zip"
fi

# Create output directory
rm -rf "$DIST_DIR"
mkdir -p "$DIST_DIR"

# Copy the executables (and any co-located plugin/import DLLs). Executables now
# output to the build root (CMAKE_RUNTIME_OUTPUT_DIRECTORY), not build/bin.
#
# Test and diagnostic binaries (UltraNetTests, UltraNetApiStatus, *Test(s),
# ultraai_test_*, ConsoleCompanionTest's probe and its .com, and the test
# programs not named *Test - UltraRtcApiStatus, SystemPowerProbe,
# UltraDatabaseExitClose, UltraDatabaseDuckdbExit, VectorExportFixtures,
# ultraai_fake_engine, all once in a package) must NOT ship: they are unsigned dev tools that open sockets
# and load plug-in DLLs, which behaviour-based AV heuristics flag — AVG's
# Verhaltensschutz quarantined UltraNetApiStatus.exe from the 0.3.50 package
# as IDP.Generic. End users have no use for them anyway.
# Both locations: most targets output to the build root, but some set
# RUNTIME_OUTPUT_DIRECTORY to bin/ (UltraFIBU and UltraPress do), and globbing
# only the root is why such an app is built by CI and then missing from the
# package.
# The .com files are the console companions of the applications whose command
# line prints (cmake/UltraCanvasWindowsGuiApp.cmake): UltraCleaner.com runs
# UltraCleaner.exe from a prompt and waits for it.
for exe in ./build/*.exe ./build/bin/*.exe ./build/*.com ./build/bin/*.com; do
    [ -e "$exe" ] || continue
    case "$(basename "$exe")" in
        *Test.exe|*Tests.exe|*Test.com|*Tests.com|ultraai_test_*.exe|UltraNetApiStatus.exe|\
        ConsoleCompanionProbe.exe|ConsoleCompanionProbe.com|\
        UltraRtcApiStatus.exe|SystemPowerProbe.exe|UltraDatabaseExitClose.exe|\
        UltraDatabaseDuckdbExit.exe|VectorExportFixtures.exe|ultraai_fake_engine.exe)
            echo "  Skipping test/diagnostic binary: $(basename "$exe")"
            continue ;;
        # UltraFIBU is out of the package for the moment (BUILD_ULTRAFIBU is
        # off); a build tree that still has it from an earlier build must not
        # put it back in.
        UltraFIBU.exe|UltraFIBU.com)
            echo "  Skipping (not distributed for now): $(basename "$exe")"
            continue ;;
        # The team's back-office tools (the `admin` group of
        # .github/ci-apps.json, built on a pull request labelled ci:admin)
        # are never in a public package, whatever the build tree holds.
        # A new admin app adds its program here too.
        ultrastoreadmin.exe|ultrastoreadmin.com|UltraFeedbackAdmin.exe|UltraFeedbackAdmin.com|\
        UltraNewsAdmin.exe|UltraNewsAdmin.com|UltraCloudAdmin.exe|UltraCloudAdmin.com|ultraai-serveradmin.exe|ultraai-serveradmin.com)
            echo "  Skipping (admin tool, never distributed): $(basename "$exe")"
            continue ;;
        # The team's working tools, built with the standard build (CI
        # compiles them) but of no use to a user:
        #   ultrastore-web           the web store's pages over a publish
        #                            folder, to look at a publish before it
        #                            goes out - the store team's
        #   ultralocalisation-draft  drafts a translation catalogue with
        #                            UltraAI (scripts/translate_catalogue.py)
        #   chatcube-peer            a second ChatCube Direct identity, for
        #                            trying the app without a second person
        ultrastore-web.exe|ultrastore-web.com|ultralocalisation-draft.exe|\
        ultralocalisation-draft.com|chatcube-peer.exe|chatcube-peer.com)
            echo "  Skipping (team tool, never distributed): $(basename "$exe")"
            continue ;;
    esac
    cp "$exe" "$DIST_DIR/"
done
cp ./build/*.dll "$DIST_DIR/" 2>/dev/null || true
echo "Copied EXE"

# UltraNet protocol plug-ins (ultranet_imap/smtp/...). These are dlopen'd at
# runtime; UltraMail probes <exe>/Plugins/UltraNet first, so without them mail
# fetch/send report "the IMAP plug-in was not found". Copy before the transitive
# DLL closure below so the plug-ins' own dependencies (libcurl, ...) get pulled in.
if [ -d ./build/Plugins/UltraNet ]; then
    mkdir -p "$DIST_DIR/Plugins/UltraNet"
    cp ./build/Plugins/UltraNet/*.dll "$DIST_DIR/Plugins/UltraNet/" 2>/dev/null || true
    echo "Copied UltraNet plugins"
fi
# UltraIM provider modules (ultraim_direct/matrix/telegram): ChatCube loads
# them from <exe>/Plugins/UltraIM, and without ultraim_direct it can only
# report "The ChatCube Direct module was not found". Before the DLL closure,
# like the UltraNet plug-ins, so their dependencies come along.
if [ -d ./build/Plugins/UltraIM ]; then
    mkdir -p "$DIST_DIR/Plugins/UltraIM"
    cp ./build/Plugins/UltraIM/*.dll "$DIST_DIR/Plugins/UltraIM/" 2>/dev/null || true
    echo "Copied UltraIM providers"
fi
# TDLib for the Telegram provider (cmake/UltraCanvasTdlib.cmake fetched it):
# tdjson.dll with the OpenSSL, zlib and MSVC runtime DLLs it imports under
# their hashed names, loaded from <exe>/Plugins/UltraIM/tdlib at run time.
# Not linked, so the DLL closure never sees it - copied whole.
if [ -f ./build/Plugins/UltraIM/tdlib/tdjson.dll ]; then
    mkdir -p "$DIST_DIR/Plugins/UltraIM/tdlib"
    cp ./build/Plugins/UltraIM/tdlib/* "$DIST_DIR/Plugins/UltraIM/tdlib/"
    echo "Copied TDLib (Plugins/UltraIM/tdlib)"
fi
if [ -f "$DIST_DIR/ChatCube.exe" ] && [ ! -f "$DIST_DIR/Plugins/UltraIM/ultraim_direct.dll" ]; then
    echo "Error: ChatCube.exe is packaged without Plugins/UltraIM/ultraim_direct.dll, its ChatCube Direct provider" >&2
    exit 1
fi
# Chart/Element runtime modules (MODULE DSOs on a shared-core build), if present.
if [ -d ./build/Plugins/Elements ]; then
    mkdir -p "$DIST_DIR/Plugins/Elements"
    cp ./build/Plugins/Elements/*.dll "$DIST_DIR/Plugins/Elements/" 2>/dev/null || true
    echo "Copied Elements plugins"
fi

# TLS CA bundle, for a libcurl running on OpenSSL: that backend needs an
# external PEM bundle, and its baked-in path points into the build tree, which
# does not exist on an end user's machine (every https:// then fails with
# "Problem with the SSL CA cert"). Ship cacert.pem next to the exe -
# UltraNet_ResolveCaBundlePath() probes exactly there. The MSYS2 libcurl we ship
# today runs on Schannel, though ("schannel: ..." in its errors), and there the
# bundle is deliberately NOT used: Schannel verifies against the Windows
# certificate store, and handed a CA file it would verify against that file
# alone (UltraNetHttpEasy.cpp, DiscoverCaTrust).
CACERT_DST="$DIST_DIR/cacert.pem"
CACERT_SRC=""
for cand in \
    "$MSYS_PREFIX/etc/ssl/certs/ca-bundle.crt" \
    "$MSYS_PREFIX/etc/ssl/cert.pem" \
    "$MSYS_PREFIX/ssl/certs/ca-bundle.crt" \
    "/etc/ssl/certs/ca-certificates.crt"; do
    [ -f "$cand" ] && { CACERT_SRC="$cand"; break; }
done
if [ -z "$CACERT_SRC" ] && command -v curl-config >/dev/null 2>&1; then
    c="$(curl-config --ca 2>/dev/null || true)"
    [ -n "$c" ] && [ -f "$c" ] && CACERT_SRC="$c"
fi
if [ -n "$CACERT_SRC" ]; then
    cp "$CACERT_SRC" "$CACERT_DST"
    echo "Copied CA bundle: $CACERT_SRC -> cacert.pem"
elif command -v curl >/dev/null 2>&1 && curl -fsS -o "$CACERT_DST" https://curl.se/ca/cacert.pem; then
    echo "Downloaded CA bundle from curl.se -> cacert.pem"
else
    echo "ERROR: no TLS CA bundle found and download failed; Gmail/Outlook sign-in and IMAP/SMTP would fail on end-user machines" >&2
    exit 1
fi

# The LaTeX math module is a dlopen()ed CMake MODULE, so CMake emits it to
# build/lib (LIBRARY_OUTPUT_DIRECTORY) rather than next to the executables,
# and the glob above never sees it. Ship it in lib/, which the core's loader
# probes as <exe>/lib/; its own DLL dependencies are the core DLL and the
# runtime already sitting beside the .exe (plus whatever the transitive pass
# below adds). Without it CreateLaTeXView() returns nullptr and the demo's
# LaTeX page reports "LaTeX module (UltraCanvasLaTeX.dll) not found".
LATEX_DLL=""
for cand in ./build/lib/UltraCanvasLaTeX.dll ./build/lib/libUltraCanvasLaTeX.dll; do
    if [ -f "$cand" ]; then LATEX_DLL="$cand"; break; fi
done
if [ -n "$LATEX_DLL" ]; then
    mkdir -p "$DIST_DIR/lib"
    cp "$LATEX_DLL" "$DIST_DIR/lib/UltraCanvasLaTeX.dll"
    echo "Copied LaTeX module: $(basename "$LATEX_DLL") -> lib/UltraCanvasLaTeX.dll"
else
    echo "Warning: LaTeX module not found in build/lib - this package will not render LaTeX" >&2
fi

# Refuse to package a binary Windows would refuse to run. The x86_64 and
# arm64 packages are built from the same sources with the same file list, so
# only the PE header says which is which - and a wrong-architecture, truncated
# or zero-length executable produces nothing more than Windows' "This app
# can't run on your PC" on the target machine. Checking the header here turns
# that into a failed build with the file named. (scripts/verify-pe.sh; the
# same checks run on the user's machine in uc-diagnose.ps1.)
VERIFY_ARCH="${MSYSTEM_CARCH:-x86_64}"
echo ""
echo "Verifying PE headers ($VERIFY_ARCH)..."
VERIFY_FILES=("$DIST_DIR"/*.exe "$DIST_DIR"/*.dll)
for companion in "$DIST_DIR"/*.com; do [ -e "$companion" ] && VERIFY_FILES+=("$companion"); done
[ -f "$DIST_DIR/lib/UltraCanvasLaTeX.dll" ] && VERIFY_FILES+=("$DIST_DIR/lib/UltraCanvasLaTeX.dll")
if ! "$SCRIPT_DIR/scripts/verify-pe.sh" "$VERIFY_ARCH" "${VERIFY_FILES[@]}"; then
    echo "Error: a packaged executable or DLL is not a valid $VERIFY_ARCH Windows binary (see above)" >&2
    exit 1
fi

if $DO_SIGN; then
    powershell -ExecutionPolicy Bypass -File SignUltraTexter.ps1 -Mode Sign -ExePath dist/Texter.exe
    powershell -ExecutionPolicy Bypass -File SignUltraDemo.ps1 -Mode Sign -ExePath dist/UltraCanvasDemo.exe
else
    echo "Skipping code signing (--no-sign)"
fi

# Collect all required DLLs using ldd, filtering to only MSYS2/MinGW DLLs
echo ""
echo "Collecting DLLs..."
DLL_COUNT=0

# Resolve dependencies from the PE import table STATICALLY with objdump, not
# MSYS2's ldd. ldd actually loads each module and runs its DllMain; some modules
# (ImageMagick coder modules, libheif codec plugins) deadlock in that init path
# on ARM64 and hang ldd forever. Bounding ldd with `timeout` only turned the hang
# into a ~20s stall per module, and across 130+ coder modules that overran the
# job timeout (the batch wrapper's "Terminate batch job (Y/N)?" in the log).
# objdump reads the import directory without loading anything — correct for
# dlopened plugin modules and immune to the deadlock.
if command -v objdump >/dev/null 2>&1; then
    OBJDUMP=objdump
elif command -v llvm-objdump >/dev/null 2>&1; then
    OBJDUMP=llvm-objdump          # CLANGARM64 ships llvm tools, not GNU binutils
else
    echo "Error: need objdump or llvm-objdump to resolve DLL dependencies" >&2
    exit 1
fi

# Print the MinGW-prefix dependency DLLs of a PE file as full paths (direct
# imports only; the closure loop below iterates until complete).
pe_deps() {
    "$OBJDUMP" -p "$1" 2>/dev/null \
        | sed -n 's/.*DLL Name:[[:space:]]*//p' \
        | while read -r _name; do
            [ -f "$MINGW_BIN/$_name" ] && printf '%s\n' "$MINGW_BIN/$_name"
        done
}

for EXE_PATH in $DIST_DIR/*.exe ; do
  pe_deps "$EXE_PATH" | sort -u | while read -r dll; do
      if [ ! -f "$DIST_DIR/$(basename "$dll")" ]; then
          cp "$dll" "$DIST_DIR/"
          echo "  $(basename "$dll")"
          DLL_COUNT=$((DLL_COUNT + 1))
      fi
  done
done

# Windows' own System32, for the DLL-name checks below. MSYS2 exports
# SYSTEMROOT as a Windows path (C:\WINDOWS); cygpath turns it into one this
# shell can test. Empty on a host without one, where the fixed names in
# is_system_dll_name still apply.
SYSTEM32=""
if [ -n "$SYSTEMROOT" ] && command -v cygpath >/dev/null 2>&1; then
    SYSTEM32="$(cygpath -u "$SYSTEMROOT")/System32"
elif [ -d /c/Windows/System32 ]; then
    SYSTEM32=/c/Windows/System32
fi

# Is this DLL base name one Windows itself uses? Windows keys the modules of
# a process by base name, so a DLL of ours with a system DLL's name shadows
# the real one for every later import of that name once it is in the
# process (see the ImageMagick coders below). The names known to collide on
# Windows 10 and 11 are fixed here, so every packaging machine produces the
# same package; System32 answers for anything new when it can be seen.
#   mpr.dll  Multiple Provider Router (network drives) - the one that bit
#   url.dll  Internet Shortcut shell extension
#   dpx.dll  Delta Package Expander (servicing stack)
#   vid.dll  Hyper-V virtualization infrastructure
is_system_dll_name() {
    case "$(printf '%s' "$1" | tr 'A-Z' 'a-z')" in
        mpr.dll|url.dll|dpx.dll|vid.dll) return 0 ;;
    esac
    [ -n "$SYSTEM32" ] && [ -f "$SYSTEM32/$1" ]
}

# Copy libvips modules (only the ones we need and can bundle)
VIPS_MODULE_DIR=$(ls -d $MSYS_PREFIX/lib/vips-modules-* 2>/dev/null | head -1)
if [ -d "$VIPS_MODULE_DIR" ]; then
    VIPS_MOD_DEST="$DIST_DIR/lib/$(basename "$VIPS_MODULE_DIR")"
    mkdir -p "$VIPS_MOD_DEST"
    # vips-heif: HEIF/AVIF support, vips-magick: ImageMagick bridge (BMP, etc.),
    # vips-jxl: JPEG XL (MSYS2 builds it as a module; without it libvips has
    # no jxlload / jxlsave and the apps offer no JPEG XL at all). The loop
    # below that collects transitive DLLs brings libjxl, brotli and highway.
    for mod in vips-heif.dll vips-magick.dll vips-jxl.dll; do
        [ -f "$VIPS_MODULE_DIR/$mod" ] && cp "$VIPS_MODULE_DIR/$mod" "$VIPS_MOD_DEST/"
    done
    echo "  Copied vips modules: vips-heif, vips-magick, vips-jxl"
fi

# libheif without GPL encoders. MSYS2's libheif.dll links x265 and x264 (GPL)
# and every app on the core loads it through vips-heif; CI replaces it with a
# rebuild of the same release without them, kvazaar writing HEIC (see "Rebuild
# libheif without x265 and x264" in .github/workflows/build.yml). A package
# made from a stock MSYS2 libheif is said to carry them, not refused.
if objdump -p "$MSYS_PREFIX/bin/libheif.dll" 2>/dev/null | grep -qi 'DLL Name: .*x26[45]'; then
    echo "  WARNING: libheif.dll links x264 / x265 (GPL) - MSYS2's own build, not CI's rebuild"
fi

# Copy libheif codec plugins (MSYS2 builds them into libheif.dll: none today)
if [ -d "$MSYS_PREFIX/lib/libheif" ]; then
    mkdir -p "$DIST_DIR/lib/libheif"
    cp $MSYS_PREFIX/lib/libheif/*.dll "$DIST_DIR/lib/libheif/" 2>/dev/null || true
    echo "  Copied libheif codec plugins"
fi

# Copy ImageMagick coder modules and config
cp $MSYS_PREFIX/bin/libMagickCore*.dll "$DIST_DIR/" 2>/dev/null

IM_LIB_DIR=$(ls -d $MSYS_PREFIX/lib/ImageMagick-* 2>/dev/null | head -1)
if [ -d "$IM_LIB_DIR" ]; then
    IM_BASENAME=$(basename "$IM_LIB_DIR")
    CODERS_DEST="$DIST_DIR/lib/$IM_BASENAME/modules-Q16HDRI/coders"
    mkdir -p "$CODERS_DEST"
    # Copy ALL coder modules (dll + la), not just BMP. libvips has no native
    # loader for several legacy raster formats (TGA, PSD, PCX, ICO, ...) and
    # falls back to ImageMagick's magickload for them; the supported-format
    # inventory advertises those formats whenever magickload is present. If a
    # coder module is missing, ImageMagick fails with
    # "NoDecodeDelegateForThisImageFormat" (e.g. .tga would not open at all).
    # Shipping every coder keeps what the demo advertises in sync with what it
    # can actually decode.
    #
    # But no coder may reach the process under a Windows system DLL's name.
    # ImageMagick loads every coder the first time libvips asks whether it
    # recognises a file, and Windows keys loaded modules by base name: with
    # the coder mpr.dll (the MPR: in-memory image registry) in the process,
    # any system DLL that imports "MPR.dll" by name was bound to the coder
    # instead, and its import failed - "The procedure entry point
    # WNetGetConnectionW could not be located in pcacli.dll" on UltraFiler's
    # "Delete as administrator" (pcacli.dll is what the shell loads for the
    # runas verb), the same box naming daxexec.dll when a Store app is the
    # default for a double-click. See "Entry point not found in a Windows
    # DLL" in Docs/UltraCanvas/UltraCanvasWindowsDiagnostics.md.
    #
    # mpr and url (fetch over HTTP) are pseudo-formats of no use here and are
    # dropped. A real format whose name collides (dpx: SMPTE DPX, which the
    # export dialog offers; vid) ships under another file name. ImageMagick
    # reaches a coder through its .la file, whose dlname line says which DLL
    # to load, so the rename is invisible to it; the process then holds
    # "dpx-coder.dll", a name no system DLL has. The .la travels with its
    # DLL either way, and stays behind with a dropped one, so ImageMagick
    # never lists a coder it cannot open.
    for coder in "$IM_LIB_DIR/modules-Q16HDRI/coders/"*.dll; do
        [ -e "$coder" ] || continue
        coder_name=$(basename "$coder")
        coder_la="${coder%.dll}.la"
        if ! is_system_dll_name "$coder_name"; then
            cp "$coder" "$CODERS_DEST/"
            [ -f "$coder_la" ] && cp "$coder_la" "$CODERS_DEST/"
            continue
        fi
        case "$(printf '%s' "$coder_name" | tr 'A-Z' 'a-z')" in
            mpr.dll|url.dll)
                echo "  Not shipping coder $coder_name: a Windows system DLL has that name"
                continue ;;
        esac
        if [ ! -f "$coder_la" ]; then
            echo "Error: coder $coder_name needs another file name (a Windows system DLL has this one) but has no .la beside it to carry the new name" >&2
            exit 1
        fi
        renamed="${coder_name%.dll}-coder.dll"
        cp "$coder" "$CODERS_DEST/$renamed"
        sed -e "s/^dlname='[^']*'/dlname='$renamed'/" \
            -e "s/^library_names='[^']*'/library_names='$renamed'/" \
            "$coder_la" > "$CODERS_DEST/$(basename "$coder_la")"
        if ! grep -q "^dlname='$renamed'" "$CODERS_DEST/$(basename "$coder_la")"; then
            echo "Error: could not point $(basename "$coder_la") at $renamed" >&2
            exit 1
        fi
        echo "  Coder $coder_name ships as $renamed: a Windows system DLL has that name"
    done
    if [ -d "$IM_LIB_DIR/config-Q16HDRI" ]; then
        cp -r "$IM_LIB_DIR/config-Q16HDRI" "$DIST_DIR/lib/$IM_BASENAME/"
    fi
    CODER_COUNT=$(find "$CODERS_DEST" -name '*.dll' | wc -l)
    echo "  Copied $CODER_COUNT ImageMagick coder modules from $IM_BASENAME"
fi
# Copy ImageMagick configuration XMLs
IM_ETC_DIR=$(ls -d $MSYS_PREFIX/etc/ImageMagick-* 2>/dev/null | head -1)
if [ -d "$IM_ETC_DIR" ]; then
    mkdir -p "$DIST_DIR/etc/$(basename "$IM_ETC_DIR")"
    cp "$IM_ETC_DIR"/*.xml "$DIST_DIR/etc/$(basename "$IM_ETC_DIR")/"
    echo "  Copied ImageMagick config XMLs"
fi

# Also collect DLLs needed by the DLLs/modules themselves (transitive closure),
# including the vips modules, ImageMagick coders and libheif codec plugins in
# subdirectories. Repeat full passes until one adds nothing new; objdump keeps
# each pass fast and hang-free even over the 130+ coder modules.
#
# With libmariadb.dll goes parsec.dll, the sign-in of MariaDB's PARSEC
# accounts and the one plug-in MSYS2 builds as a file of its own (the other
# sign-ins are inside the library). The library opens it by name when a server
# asks for it, so no import table has it, and looks beside the programs.
while : ; do
    if [ -f "$DIST_DIR/libmariadb.dll" ] && [ ! -f "$DIST_DIR/parsec.dll" ]; then
        if ! cp "$MSYS_PREFIX/lib/mariadb/plugin/parsec.dll" "$DIST_DIR/"; then
            echo "Error: libmariadb.dll is in the package and its plug-in parsec.dll is not in $MSYS_PREFIX/lib/mariadb/plugin - MariaDB accounts that sign in with PARSEC could not connect" >&2
            exit 1
        fi
        echo "  parsec.dll (libmariadb.dll's sign-in plug-in)"
    fi
    before=$(find "$DIST_DIR" -name '*.dll' | wc -l)
    while IFS= read -r dll; do
        pe_deps "$dll" | while read -r dep; do
            dep_name=$(basename "$dep")
            [ -f "$DIST_DIR/$dep_name" ] && continue
            cp "$dep" "$DIST_DIR/"
            echo "  $dep_name (transitive from $(basename "$dll"))"
        done
    done < <(find "$DIST_DIR" -name '*.dll')
    after=$(find "$DIST_DIR" -name '*.dll' | wc -l)
    [ "$before" = "$after" ] && break
done

# No DLL in the package may carry a Windows system DLL's name, wherever it
# sits: once such a file is in the process, every later import of that name
# lands on it instead of on the real one (the mpr.dll case above). One next
# to the executables is worse still, since the application directory comes
# before System32 in the search order. Any hit fails the build with the
# file named, so the choice - drop it or rename it - is made here and not
# by a loader box on a user's machine.
#
# The one kept choice: the Khronos loaders, vulkan-1.dll and OpenCL.dll. They
# carry the system name because they are that library - what a GPU driver
# installs into System32 under the name, the same API (the mpr.dll coder was
# an unrelated DLL that happened to share one). MSYS2's FFmpeg imports them:
# libavfilter links libplacebo, which links the Vulkan loader, and on ARM64
# ggml (FFmpeg's whisper filter) links Vulkan and OpenCL. Dropped, they would
# leave libavfilter - and with it libVideoFX and UltraVideo - unable to start
# on a PC without a GPU driver (a VM, a server); shipped, ours serves this
# process in place of the system's, where nothing else asks for them (the
# framework uses neither API).
is_khronos_loader() {
    case "$(printf '%s' "$1" | tr 'A-Z' 'a-z')" in
        vulkan-1.dll|opencl.dll) return 0 ;;
    esac
    return 1
}
echo ""
echo "Checking for DLLs named like Windows system DLLs..."
SHADOW_HITS=0
while IFS= read -r dll; do
    if is_system_dll_name "$(basename "$dll")"; then
        if is_khronos_loader "$(basename "$dll")"; then
            echo "  $dll: the Khronos loader of that name - shipped (see is_khronos_loader)"
            continue
        fi
        echo "  ERROR: $dll has a Windows system DLL's name and would shadow it in the process" >&2
        SHADOW_HITS=$((SHADOW_HITS + 1))
    fi
done < <(find "$DIST_DIR" -iname '*.dll')
if [ "$SHADOW_HITS" -gt 0 ]; then
    echo "Error: $SHADOW_HITS DLL(s) would shadow a Windows system DLL (see above); drop or rename them" >&2
    exit 1
fi
echo "  done"

# Every DLL of this build that a packaged executable or DLL imports must be in
# the package beside the executables. The copy at the top takes only the build
# root's DLLs, and the closure above follows only the MinGW prefix, so a
# library a CMakeLists sends anywhere else is left behind unnoticed:
# libVideoFX.dll went to build/bin/ until VideoFX 0.14.1, and UltraVideo.exe
# from the package stopped at start with "libVideoFX.dll was not found". Here
# that fails the build with the importer and the DLL named. One objdump per
# file and one awk at the end: a grep per import costs minutes under MSYS2.
# A DLL beside its importer counts as packaged too: tdjson.dll imports the
# OpenSSL, zlib and MSVC runtime DLLs shipped next to it in
# Plugins/UltraIM/tdlib under their hashed names, and the Telegram provider
# puts that folder on the search path when it loads them.
echo ""
echo "Checking that every DLL of this build that the package imports is in it..."
UNPACKAGED=$(
    find "$DIST_DIR" \( -iname '*.exe' -o -iname '*.dll' \) | while IFS= read -r bin; do
        bin_name=${bin##*/}
        bin_dir=${bin%/*}
        "$OBJDUMP" -p "$bin" 2>/dev/null | sed -n 's/.*DLL Name:[[:space:]]*//p' | tr -d '\r' \
            | while IFS= read -r name; do
                [ -f "$DIST_DIR/$name" ] || [ -f "$bin_dir/$name" ] || printf '%s\t%s\n' "$bin_name" "$name"
            done
    done | awk -F'\t' 'FNR == NR { built[tolower($0)] = 1; next }
                       built[tolower($2)] { print "  " $1 " imports " $2 }' \
        <(find ./build -iname '*.dll' -printf '%f\n' 2>/dev/null) -
)
if [ -n "$UNPACKAGED" ]; then
    echo "$UNPACKAGED" >&2
    echo "Error: the package lacks DLLs this build made that the files above import; build them into the build root (CMAKE_RUNTIME_OUTPUT_DIRECTORY), where the executables are and the copy above looks" >&2
    exit 1
fi
echo "  none missing"

# Copy GLib schema files if they exist (needed by some GTK/GLib apps)
#if [ -d "$MSYS_PREFIX/share/glib-2.0/schemas" ]; then
#    mkdir -p "$DIST_DIR/share/glib-2.0/schemas"
#    cp $MSYS_PREFIX/share/glib-2.0/schemas/gschemas.compiled "$DIST_DIR/share/glib-2.0/schemas/" 2>/dev/null || true
#fi

# Copy GDK-Pixbuf loaders for image format support (used by libvips)
# PIXBUF_DIR="$MSYS_PREFIX/lib/gdk-pixbuf-2.0"
# if [ -d "$PIXBUF_DIR" ]; then
#     PIXBUF_VER=$(ls "$PIXBUF_DIR" | head -1)
#     if [ -n "$PIXBUF_VER" ]; then
#         mkdir -p "$DIST_DIR/lib/gdk-pixbuf-2.0/$PIXBUF_VER/loaders"
#         cp "$PIXBUF_DIR/$PIXBUF_VER/loaders/"*.dll "$DIST_DIR/lib/gdk-pixbuf-2.0/$PIXBUF_VER/loaders/" 2>/dev/null || true
#         cp "$PIXBUF_DIR/$PIXBUF_VER/loaders.cache" "$DIST_DIR/lib/gdk-pixbuf-2.0/$PIXBUF_VER/" 2>/dev/null || true
#         echo "  Copied gdk-pixbuf loaders"
#     fi
# fi
mkdir -p $DIST_DIR/Resources/DemoApp
cp -r media Docs $DIST_DIR/Resources

# No `data/` folder in the package: it held only UltraFIBU's chart of
# accounts and tax keys, and UltraFIBU is not distributed for the moment.
# When it returns, copy Apps/UltraFIBU/data/. to "$DIST_DIR/data/" again.
# Demo "View Source" loads files from Resources/DemoApp/ (see GetResourcesDir()
# + the "DemoApp/..." paths registered in UltraCanvasDemo.cpp).
cp -r Apps/DemoApp/*.cpp $DIST_DIR/Resources/DemoApp/

# The third-party notices, beside the programs: the licences of the bundled
# code and fonts ask for them with every copy. The ZIP, the installer and the
# MSIX packages are all made of this folder.
cp "$SCRIPT_DIR/THIRD_PARTY_LICENSES.md" "$DIST_DIR/THIRD_PARTY_LICENSES.md"
echo "  Added THIRD_PARTY_LICENSES.md (the notices of what the package carries)"

# Startup troubleshooting launcher. The shipped EXEs are GUI-subsystem
# binaries, so a failure to start produces no console output — and through a
# `start`-based launcher, no exit code either. uc-diagnose.bat runs one
# attached with the framework log turned on and decodes what comes back. CRLF
# so Notepad shows it correctly. See
# Docs/UltraCanvas/UltraCanvasWindowsDiagnostics.md.
sed 's/$/\r/' "$SCRIPT_DIR/scripts/uc-diagnose.bat" > "$DIST_DIR/uc-diagnose.bat"
sed 's/$/\r/' "$SCRIPT_DIR/scripts/uc-diagnose.ps1" > "$DIST_DIR/uc-diagnose.ps1"
echo "  Added uc-diagnose.bat + uc-diagnose.ps1 (startup troubleshooting launchers)"

# The ZIP has no uninstaller, and Windows keeps the applications' notification
# registrations (name, icon, the program a click starts) for the account.
# uc-remove-registrations.cmd removes them, as the installer's uninstaller does
# (UOS-Settings --remove-notification-registrations); run before deleting the
# folder. CRLF, like the diagnose launcher.
sed 's/$/\r/' "$SCRIPT_DIR/scripts/uc-remove-registrations.cmd" > "$DIST_DIR/uc-remove-registrations.cmd"
echo "  Added uc-remove-registrations.cmd (removes the notification registrations; the ZIP has no uninstaller)"

# Which package filled this folder. The installer reads it before it installs
# over a folder that already holds framework DLLs (Windows/Installer/
# UltraCanvasSetup.nsi, CheckInstallFolder), and a program refused for a DLL
# from another build names the package it came from
# (UltraCanvasWindowsLibraryCheck.cpp). INI, CRLF: both read it with the
# Windows profile functions.
printf '[Package]\r\nName=UltraCanvas\r\nVersion=%s\r\nArch=%s\r\n' "$VERSION" "$ARCH" \
    > "$DIST_DIR/UltraCanvas-Package.ini"
echo "  Added UltraCanvas-Package.ini (which package this folder holds)"

# The ZIP holds one folder named after it, not the files themselves: extracted
# into a folder that already holds programs - "Extract here", or into a
# collection of apps - it makes a folder of its own instead of laying its
# DLLs over another package's. One libUltraCanvas.dll shared by programs from
# two builds crashed the older ones at start (ChatCube, UltraAI). dist/ is
# renamed for the zip and back: CI reads dist/ after this.
PACKAGE_FOLDER="$(basename "$PACKAGE_ZIP" .zip)"
if [ -e "$PACKAGE_FOLDER" ]; then
    echo "Error: '$PACKAGE_FOLDER' exists already; move it away (dist/ is renamed to it for the zip)" >&2
    exit 1
fi
rm -f "$PACKAGE_ZIP"   # zip -r would add to an old one, beside its old layout
mv "$DIST_DIR" "$PACKAGE_FOLDER"
trap 'mv "$PACKAGE_FOLDER" "$DIST_DIR" 2>/dev/null || true' EXIT
zip -r "$PACKAGE_ZIP" "$PACKAGE_FOLDER"
mv "$PACKAGE_FOLDER" "$DIST_DIR"
trap - EXIT
echo ""
TOTAL_DLLS=$(find "$DIST_DIR" -maxdepth 1 -name '*.dll' | wc -l)
echo "=== Package complete ==="
echo "  Files: $EXE_NAME + $TOTAL_DLLS DLLs"
echo "  Location: $DIST_DIR/"

# The installer: the same folder, installed per user with Start-menu entries,
# an Apps & features entry and the choice of UltraDesktop as the desktop.
if $DO_INSTALLER; then
    SETUP_EXE="UltraCanvas-Setup-Windows-$VERSION-$ARCH.exe"
    echo ""
    echo "Building the installer..."
    "$SCRIPT_DIR/scripts/build-windows-installer.sh" "$DIST_DIR" "$VERSION" "$ARCH" "$SETUP_EXE"
    if $DO_SIGN; then
        powershell -ExecutionPolicy Bypass -File SignUltraDemo.ps1 -Mode Sign -ExePath "$SETUP_EXE" \
            -Description "UltraCanvas Setup"
    fi
fi

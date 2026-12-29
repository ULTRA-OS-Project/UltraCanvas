#!/usr/bin/env bash
# Type-check the Android backend against REAL NDK headers (bionic, android/*,
# android_native_app_glue) without needing the cross-compiled dependency
# sysroot: NDK clang++ -fsyntax-only, with the host's cairo/pango/fontconfig/
# glib/tinyxml2 headers standing in for the sysroot's (they are architecture-
# independent aside from glibconfig.h, whose LP64 type widths match aarch64).
#
# This is the anti-rot gate from Docs/UltraCanvas/AndroidPortInvestigation.md
# §6 ("Android code is compiled from day one") until the real sysroot + full
# NDK CI build exist (§4/§5). It catches base-class signature drift, NDK API
# misuse, and __linux__/__ANDROID__ ordering regressions - not link errors.
#
# Usage: scripts/android-syntax-check.sh [NDK_ROOT]
#   NDK_ROOT defaults to $ANDROID_NDK_ROOT / $ANDROID_NDK_LATEST_HOME /
#   $ANDROID_NDK (in that order); GitHub's ubuntu runners preinstall an NDK
#   and export ANDROID_NDK_LATEST_HOME.
set -euo pipefail

repo="$(cd "$(dirname "$0")/.." && pwd)"

ndk="${1:-${ANDROID_NDK_ROOT:-${ANDROID_NDK_LATEST_HOME:-${ANDROID_NDK:-}}}}"
if [ -z "$ndk" ] || [ ! -d "$ndk" ]; then
    echo "android-syntax-check: no NDK found (pass a path or set ANDROID_NDK_ROOT)" >&2
    exit 2
fi

host_tag="linux-x86_64"
cxx="$ndk/toolchains/llvm/prebuilt/$host_tag/bin/clang++"
if [ ! -x "$cxx" ]; then
    echo "android-syntax-check: $cxx not found/executable" >&2
    exit 2
fi
target="--target=aarch64-linux-android28"

# Host headers for the not-yet-cross-compiled dependencies.
pkgs="cairo pango pangocairo fontconfig glib-2.0 tinyxml2 freetype2"
if ! hostflags="$(pkg-config --cflags $pkgs)"; then
    echo "android-syntax-check: host dev headers missing (need: $pkgs)" >&2
    exit 2
fi

# Parent-style includes (<cairo/cairo.h>, <fontconfig/fontconfig.h>,
# <tinyxml2.h>, <openssl/*.h>) resolve through /usr/include on a host
# compile, but the NDK compiler must never see /usr/include (host glibc
# headers would shadow bionic's) - so link exactly the needed entries into a
# private include root.
shim="$(mktemp -d)"
trap 'rm -rf "$shim"' EXIT
for entry in /usr/include/cairo /usr/include/fontconfig /usr/include/tinyxml2.h; do
    [ -e "$entry" ] && ln -sfn "$entry" "$shim/$(basename "$entry")"
done
# OpenSSL is split across /usr/include/openssl and the multiarch dir
# (opensslconf.h/configuration.h live in the latter on Debian/Ubuntu).
if [ -d /usr/include/openssl ]; then
    mkdir "$shim/openssl"
    ln -sfn /usr/include/openssl/* "$shim/openssl/"
    multiarch="$(gcc -print-multiarch 2>/dev/null || echo x86_64-linux-gnu)"
    if [ -d "/usr/include/$multiarch/openssl" ]; then
        ln -sfn "/usr/include/$multiarch/openssl"/* "$shim/openssl/"
    fi
fi

flags=(-std=c++20 -fsyntax-only $target
    -DULTRACANVAS_ENABLE_GL=1 -DULTRACANVAS_HAS_EGL=1
    -I "$repo/UltraCanvas/include"
    -I "$repo/UltraCanvas/core"
    -I "$repo/UltraCanvas/OS/Android"
    -I "$repo/UltraCanvas/Plugins"
    -I "$repo/UltraCanvas/third_party"
    -isystem "$ndk/sources/android/native_app_glue"
    -isystem "$shim"
    $hostflags)

# The JNI bridges need <jni.h>. Real NDK sysroots ship it; the host-compiler
# fallback (local smoke runs with a fake NDK) borrows the JDK's copy.
if ! echo '#include <jni.h>' | "$cxx" "${flags[@]}" -x c++ - 2>/dev/null; then
    jdk="${JAVA_HOME:-$(ls -d /usr/lib/jvm/java-*-openjdk-* 2>/dev/null | head -1)}"
    if [ -n "$jdk" ] && [ -e "$jdk/include/jni.h" ]; then
        flags+=(-isystem "$jdk/include" -isystem "$jdk/include/linux")
    else
        echo "android-syntax-check: no <jni.h> (NDK sysroot or JDK)" >&2
        exit 2
    fi
fi

status=0
# check <file> [extra compiler flags...]
check() {
    local file="$1"; shift
    printf '  %-58s ' "${file#"$repo"/}"
    if out="$("$cxx" "${flags[@]}" "$@" "$file" 2>&1)"; then
        echo "OK"
    else
        echo "FAIL"
        printf '%s\n' "$out" | head -40
        status=1
    fi
}

echo "android-syntax-check: NDK $ndk"
for f in "$repo"/UltraCanvas/OS/Android/*.cpp; do
    check "$f"
done

# Shared GL sources compiled into a GL-enabled Android build (GLES3 include
# branches + the GLES-safe readback path in ICompositeStrategy).
check "$repo/UltraCanvas/libspecific/GL/GLContextManager.cpp"
check "$repo/UltraCanvas/libspecific/GL/GLFramebuffer.cpp"
check "$repo/UltraCanvas/libspecific/GL/ICompositeStrategy.cpp"
check "$repo/UltraCanvas/core/UltraCanvasGLSurface.cpp"

# The embedded window manager and its title bar: core code that only the
# Android desktop mode (MobilePC) runs, so this is where it must compile.
check "$repo/UltraCanvas/core/UltraCanvasEmbeddedWindowManager.cpp"
check "$repo/UltraCanvas/core/UltraCanvasEmbeddedWindowFrame.cpp"

# The audio backend is ON for Android (miniaudio is vendored, so it does not
# wait on the sysroot, and it reaches AAudio/OpenSL ES natively), which makes
# this TU part of an Android build - and checking it compiles the whole
# MINIAUDIO_IMPLEMENTATION for aarch64, the only thing that exercises
# miniaudio's own Android paths.
check "$repo/UltraCanvas/libspecific/Audio/AudioBackendMiniaudio.cpp" -DULTRACANVAS_ENABLE_AUDIO=1
# AAC (.m4a) through the NDK's MediaCodec: no other build compiles it.
check "$repo/UltraCanvas/libspecific/Audio/AudioDecoderAndroid.cpp" \
    -DULTRACANVAS_ENABLE_AUDIO=1 -DULTRACANVAS_HAS_ANDROID_AUDIO_DECODE=1

# Video is ON for Android too: its backend uses only the NDK's own media,
# camera and AAudio libraries, so these TUs are part of an Android build.
check "$repo/UltraCanvas/libspecific/Video/VideoBackendAndroid.cpp" -DULTRACANVAS_ENABLE_VIDEO=1
check "$repo/UltraCanvas/libspecific/Video/VideoBackendAndroidCapture.cpp" -DULTRACANVAS_ENABLE_VIDEO=1

# UltraAlbum, a phone's application: its Android arms are the ones that ship.
check "$repo/UltraCanvas/core/UltraCanvasPhotoLibrary.cpp"
check "$repo/UltraCanvas/core/UltraCanvasPictureDecodeQueue.cpp"
for f in "$repo"/Apps/UltraAlbum/*.cpp "$repo"/Apps/UltraAlbum/*/*.cpp; do
    check "$f" -I "$repo/Apps/UltraAlbum" '-DULTRAALBUM_VERSION="0.0.0"'
done
# QRreader, likewise.
for f in "$repo"/Apps/QRreader/*.cpp "$repo"/Apps/QRreader/*/*.cpp; do
    check "$f" -I "$repo/Apps/QRreader" -I "$repo/Apps/QRreader/ui" '-DQRREADER_VERSION="0.0.0"'
done

# MobilePC runs on Android only: no other build compiles its control pad.
check "$repo/Apps/MobilePC/MobilePCControlPad.cpp" -I "$repo/Apps/MobilePC" '-DMOBILEPC_VERSION="0.0.0"'

# The Android UltraNet build reuses these Linux sources verbatim (their
# #ifdef __linux__ guards are satisfied by bionic) - keep them compiling
# under __ANDROID__ too.
check "$repo/UltraCanvas/OS/Linux/UltraNetSupport.cpp"
if [ -e "$shim/openssl/ssl.h" ]; then
    check "$repo/UltraCanvas/OS/Linux/UltraNetTlsImpl.cpp"
else
    echo "  (skipping UltraNetTlsImpl.cpp - no host OpenSSL headers)"
fi

exit $status

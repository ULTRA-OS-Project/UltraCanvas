#!/usr/bin/env bash
# scripts/sdk-linux-clean-consumer.sh <sdk-archive> <ultracanvasstart-archive> <out-dir>
#
# The Linux SDK on the machine of someone who has nothing else: run as root
# in a clean ubuntu:22.04 container (the sdk-linux job of
# .github/workflows/build.yml), never on a build runner, which has every
# library the framework was built with and so hides what a user would miss.
# On 2026-11-03 a user's build of UltraCanvasStart's skeleton stopped with
# "No rule to make target '/usr/lib/x86_64-linux-gnu/libmp3lame.so'": the SDK
# named a file that only the build runner had, and the CMake package test on
# that runner could not see it.
#
#   1. The desktop the standalone applications expect from the host - the
#      libraries package-linux.sh's EXCLUDE_PATTERNS leave out (glibc, the GL
#      stack, X11/xcb, Wayland, libudev) - and nothing else.
#   2. UltraCanvasStart, the standalone package from the same build: --plan,
#      then the apt-get line its install step prints, run as printed (root
#      needs no sudo), then --check, which must find nothing missing.
#   3. The SDK unpacked, and what its core still cannot load on this machine
#      added to its lib/ from UltraCanvasStart's lib/ (which holds the core's
#      whole closure), each with an $ORIGIN runpath, the core's included, so
#      an application finds them without LD_LIBRARY_PATH. A library the core
#      needs that neither has fails the job. So does one this machine has in a
#      version too old for the core, unless UltraCanvasStart's fits.
#      GStreamer's plug-ins (lib/gstreamer-1.0, sdk-bundle-deps.sh) are opened
#      by name, so the core's closure does not show what they need: of the
#      libraries beside them, those this machine lacks stay. FFmpeg is the SDK's
#      own build, under the LGPL (scripts/ffmpeg-lgpl.sh): UltraCanvasStart's
#      lib/ has Ubuntu's, under the GPL, and nothing of that may get in.
#   4. The project skeleton written by UltraCanvasStart --create and built
#      with the two commands its Build step runs; PackageConsumer, shipped in
#      the SDK, built and run; Tests/AudioDecodeTest.cpp built against the SDK
#      and run: M4A and every other sound file opens, with the SDK's codecs.
#   5. The SDK packed again into <out-dir>, under its own name: that archive,
#      with the libraries added, is what the release publishes.
#
# Version: 0.3.0 - no GPL build of FFmpeg, nor a GPL encoder, in the SDK
# Version: 0.2.0 - GStreamer's plug-ins, and a sound file of every format; a
#                  library this machine has, too old for the core, is replaced
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS
set -euo pipefail

[ $# -eq 3 ] || { echo "usage: $0 <sdk-archive> <ultracanvasstart-archive> <out-dir>" >&2; exit 2; }
SDK_ARCHIVE=$(readlink -f "$1")
START_ARCHIVE=$(readlink -f "$2")
OUT=$3
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
[ "$(id -u)" -eq 0 ] || { echo "error: run as root, in a throwaway container" >&2; exit 1; }
grep -q 'VERSION_ID="22.04"' /etc/os-release || { echo "error: not Ubuntu 22.04" >&2; exit 1; }

export DEBIAN_FRONTEND=noninteractive
WORK=/opt/sdk-clean
rm -rf "$WORK"
mkdir -p "$WORK" "$OUT"
OUT=$(readlink -f "$OUT")
group() { echo "::group::$*"; }
endgroup() { echo "::endgroup::"; }

# ---- 1. the desktop -----------------------------------------------------------
group "1. the desktop: what the standalone packages expect from the host"
apt-get update -q
# xz-utils and ca-certificates are on every desktop; the rest is the host's
# share in package-linux.sh's EXCLUDE_PATTERNS, by Ubuntu 22.04 package. patchelf
# is the one tool of this job's own (step 3); it changes no library lookup.
apt-get install -y -q --no-install-recommends \
    xz-utils ca-certificates patchelf \
    libgl1 libegl1 libopengl0 libgles2 libglx0 libgbm1 libdrm2 \
    libx11-6 libx11-xcb1 libxcb1 libxcb-render0 libxcb-shm0 \
    libwayland-client0 libwayland-cursor0 libwayland-egl1 libudev1
endgroup

# ---- 2. UltraCanvasStart sets the machine up ------------------------------------
group "2. UltraCanvasStart: --plan, its install command, --check"
mkdir -p "$WORK/start"
tar -xf "$START_ARCHIVE" -C "$WORK/start"
START=$(ls -d "$WORK"/start/UltraCanvasStart-Linux-*)
missing=$(LD_LIBRARY_PATH="$START/lib" ldd "$START/bin/UltraCanvasStart" | grep 'not found' || true)
if [ -n "$missing" ]; then
    echo "::error::the standalone UltraCanvasStart does not start on a 22.04 desktop:"
    echo "$missing"
    exit 1
fi
set +e
"$START/UltraCanvasStart" --plan > "$WORK/plan.txt" 2>&1
status=$?
set -e
cat "$WORK/plan.txt"
[ "$status" -eq 0 ] || [ "$status" -eq 2 ] || { echo "::error::UltraCanvasStart --plan exited with $status"; exit 1; }
# The install step's command, as the window and the report show it:
# "     $ sudo /usr/bin/apt-get install -y clang build-essential ...".
install_line=$(grep -m1 -E '^ +\$ (sudo )?[^ ]*apt-get install' "$WORK/plan.txt" || true)
if [ -n "$install_line" ]; then
    read -r -a install_cmd <<< "$(sed -E 's/^ +\$ (sudo )?//' <<< "$install_line")"
    echo "Running what the plan prints: ${install_cmd[*]}"
    "${install_cmd[@]}"
else
    echo "::warning::the plan has no apt-get install step on a clean 22.04"
fi
set +e
"$START/UltraCanvasStart" --check > "$WORK/check.txt" 2>&1
status=$?
set -e
cat "$WORK/check.txt"
[ "$status" -eq 0 ] || { echo "::error::UltraCanvasStart --check still finds something missing after its own install step"; exit 1; }
endgroup

# ---- 3. the SDK, with what this machine lacks -----------------------------------
group "3. the SDK: the core's run-time libraries this machine lacks"
mkdir -p "$WORK/sdk"
tar -xf "$SDK_ARCHIVE" -C "$WORK/sdk"
SDK=$(ls -d "$WORK"/sdk/UltraCanvas-SDK-Linux-*)
SDK_NAME=$(basename "$SDK")
CORE=$(readlink -f "$SDK/lib/libUltraCanvas.so")
added=0
# ldd follows the whole closure, so one pass names every missing soname;
# repeat because a library just added may need one ldd could not reach yet.
for _ in 1 2 3 4 5 6 7 8; do
    names=$(LD_LIBRARY_PATH="$SDK/lib" ldd "$CORE" | awk '/not found/ {print $1}' | sort -u)
    [ -n "$names" ] || break
    for name in $names; do
        if [ ! -e "$START/lib/$name" ]; then
            echo "::error::the core needs $name, which neither this machine nor UltraCanvasStart's lib/ has"
            exit 1
        fi
        cp -L "$START/lib/$name" "$SDK/lib/$name"
        echo "  + $name"
        added=$((added + 1))
    done
done
if LD_LIBRARY_PATH="$SDK/lib" ldd "$CORE" | grep -q 'not found'; then
    echo "::error::the core still has libraries it cannot load:"
    LD_LIBRARY_PATH="$SDK/lib" ldd "$CORE" | grep 'not found'
    exit 1
fi
# A library of the right name may still be too old. Ubuntu 22.04 has a
# libheif.so.1 of its own, 1.12, and CI builds the core with 1.19: every
# application linked and started, and ended with "undefined symbol: heif_init"
# the first time it asked which pictures it can read. ldd -r looks every
# function up: for one this machine's libraries do not have, the library of
# UltraCanvasStart's lib/ that has it goes into the SDK, with what that one
# needs and is not here.
fits() { LD_LIBRARY_PATH="$SDK/lib" ldd -r "$CORE" 2>&1 || true; }
for _ in 1 2 3 4 5 6 7 8; do
    absent=$(fits | awk '/^undefined symbol:/ {sub(/,$/, "", $3); print $3} /not found/ {print $1}' | sort -u)
    [ -n "$absent" ] || break
    for need in $absent; do
        if [ -e "$START/lib/$need" ]; then
            names=$need
        else
            names=""
            for f in "$START"/lib/*.so*; do
                if nm -D --defined-only "$f" 2>/dev/null | awk '{sub(/@.*/, "", $3); print $3}' | grep -xF "$need" > /dev/null; then
                    names="$names ${f##*/}"
                fi
            done
        fi
        if [ -z "$names" ]; then
            echo "::error::the core needs $need, which neither this machine nor UltraCanvasStart's lib/ has"
            exit 1
        fi
        for name in $names; do
            [ ! -e "$SDK/lib/$name" ] || continue
            cp -L "$START/lib/$name" "$SDK/lib/$name"
            echo "  + $name (for $need)"
            added=$((added + 1))
        done
    done
done
if fits | grep -E 'undefined symbol|not found'; then
    echo "::error::the libraries on this machine do not fit the core: see above"
    exit 1
fi
# The same for GStreamer's plug-ins, which the core opens by name. The leg
# that built the SDK put beside them every library they need and the core does
# not; one this machine has goes, one of the core's comes from UltraCanvasStart.
GST="$SDK/lib/gstreamer-1.0"
if ldd "$CORE" | grep 'libgstreamer-1.0.so' > /dev/null; then
    for name in libgstcoreelements.so gst-plugin-scanner; do
        [ -f "$GST/$name" ] || { echo "::error::the SDK has no $name in lib/gstreamer-1.0"; exit 1; }
    done
    mkdir -p "$WORK/codec-libraries"
    find "$GST" -maxdepth 1 -name '*.so.*' -exec mv -t "$WORK/codec-libraries" {} +
    codec_files=("$GST"/libgst*.so "$GST/gst-plugin-scanner")
    kept=0
    for _ in 1 2 3 4 5 6 7 8; do
        names=$(LD_LIBRARY_PATH="$GST:$SDK/lib" ldd "${codec_files[@]}" | awk '/not found/ {print $1}' | sort -u)
        [ -n "$names" ] || break
        for name in $names; do
            if [ -e "$WORK/codec-libraries/$name" ]; then
                cp -L "$WORK/codec-libraries/$name" "$GST/$name"
                kept=$((kept + 1))
            elif [ -e "$START/lib/$name" ]; then
                cp -L "$START/lib/$name" "$SDK/lib/$name"
                echo "  + $name (for the plug-ins)"
                added=$((added + 1))
            else
                echo "::error::GStreamer's plug-ins need $name, which nothing here has"
                exit 1
            fi
        done
    done
    # shellcheck disable=SC2016  # the literal $ORIGIN, which the loader expands
    find "$GST" -maxdepth 1 -type f -exec patchelf --set-rpath '$ORIGIN:$ORIGIN/..' {} \;
    echo "$(find "$GST" -name 'libgst*.so' | wc -l) GStreamer plug-ins with $kept libraries of their own, $(du -sh "$GST" | cut -f1)"
fi
# FFmpeg's libraries name their licence. One of Ubuntu's GPL build, or an
# encoder only that build brings, would put every application that ships this
# SDK's lib/ under the GPL.
gpl=$(find "$SDK/lib" \( -name 'libx26[45].so*' -o -name 'libxvidcore.so*' -o -name 'libpostproc.so*' \
                         -o -name 'libvidstab.so*' -o -name 'librubberband.so*' \) -print
      for f in "$SDK"/lib/lib{av,sw}*.so.* "$GST"/lib{av,sw}*.so.*; do
          if [ -f "$f" ] && ! grep -aq 'license: LGPL version 2.1 or later' "$f"; then echo "$f"; fi
      done)
if [ -n "$gpl" ]; then
    echo "::error::the SDK has libraries under the GPL (UC_SDK_FFMPEG, scripts/sdk-bundle-deps.sh):"
    echo "$gpl"
    exit 1
fi
# $ORIGIN on the core and on each library added: the loader looks beside the
# file that needs a library, so neither the application nor the user sets
# LD_LIBRARY_PATH. The vendored libcurl.so.4 beside the core is found the
# same way.
for f in "$SDK"/lib/*.so*; do
    [ -L "$f" ] && continue
    # shellcheck disable=SC2016  # the literal $ORIGIN, which the loader expands
    patchelf --set-rpath '$ORIGIN' "$f"
done
echo "$added libraries added to $SDK_NAME/lib"
if env -u LD_LIBRARY_PATH ldd "$CORE" | grep -q 'not found'; then
    echo "::error::without LD_LIBRARY_PATH the core still misses:"
    ldd "$CORE" | grep 'not found'
    exit 1
fi
if [ -d "$GST" ] && ldd -r "$GST"/* 2>&1 | grep -E 'not found|undefined symbol'; then
    echo "::error::without LD_LIBRARY_PATH GStreamer's plug-ins still miss what is listed above"
    exit 1
fi
endgroup

# ---- 4. an application, the way a programmer builds one --------------------------
group "4. the skeleton (UltraCanvasStart --create, the Build step's two commands)"
"$START/UltraCanvasStart" --create "$WORK/MyApp" --name MyApp --sdk "$SDK"
( cd "$WORK/MyApp" && cmake --preset default && cmake --build --preset default )
app=$(find "$WORK/MyApp/build" -maxdepth 2 -type f -name MyApp -perm -u+x | head -1)
[ -n "$app" ] || { echo "::error::the skeleton built no MyApp executable"; exit 1; }
echo "--- dependencies of $app"
ldd "$app"
if ldd "$app" | grep -q 'not found'; then
    echo "::error::the skeleton does not find every library it needs"
    exit 1
fi
endgroup

group "4. PackageConsumer, built and run"
cmake -S "$SDK/examples/PackageConsumer" -B "$WORK/consumer" -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$SDK"
cmake --build "$WORK/consumer" --parallel 2
"$WORK/consumer/PackageConsumer"
endgroup

# M4A and the others go through GStreamer's plug-ins, and this machine has none
# installed. The list GStreamer keeps of them is in the core's own place
# (GStreamerStart.cpp) and names the SDK's: the core found them, not a newer
# GStreamer, which looks beside itself, nor a plug-in the image came with.
if [ -d "$GST" ]; then
    group "4. a sound file of every format, with the SDK's codecs"
    mkdir -p "$WORK/sound"
    cat > "$WORK/sound/CMakeLists.txt" <<CMAKE
cmake_minimum_required(VERSION 3.16)
project(SdkSound LANGUAGES CXX)
find_package(UltraCanvas CONFIG REQUIRED)
add_executable(AudioDecodeTest "$REPO/Tests/AudioDecodeTest.cpp")
target_compile_definitions(AudioDecodeTest PRIVATE UC_AUDIO_FIXTURES_DIR="$REPO/Tests/fixtures")
target_link_libraries(AudioDecodeTest PRIVATE UltraCanvas::UltraCanvas)
CMAKE
    cmake -S "$WORK/sound" -B "$WORK/sound/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$SDK"
    cmake --build "$WORK/sound/build"
    env -u LD_LIBRARY_PATH XDG_CACHE_HOME="$WORK/sound/cache" \
        UC_AUDIO_EXPECT="load=m4a,aac,alac,aiff,ogg,opus save=mp3,flac,ogg,opus" \
        "$WORK/sound/build/AudioDecodeTest"
    if ! grep -raqF "$GST/libgstlibav.so" "$WORK/sound/cache/ultracanvas"; then
        echo "::error::the sound files did not open with the SDK's own GStreamer plug-ins"
        exit 1
    fi
    endgroup
fi

# ---- 5. the SDK the release publishes -------------------------------------------
group "5. pack $SDK_NAME again"
rm -f "$OUT/$SDK_NAME.tar.xz"
XZ_OPT="-T0" tar -C "$WORK/sdk" -cJf "$OUT/$SDK_NAME.tar.xz" "$SDK_NAME"
ls -la "$OUT"
endgroup
echo "OK: $SDK_NAME builds and runs an application on a clean Ubuntu 22.04 set up by UltraCanvasStart"

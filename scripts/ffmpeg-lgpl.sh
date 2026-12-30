#!/usr/bin/env bash
# scripts/ffmpeg-lgpl.sh <prefix>
#
# Builds FFmpeg's shared libraries under the LGPL (2.1 or later) into <prefix>:
# the ones the Linux SDK carries (scripts/sdk-bundle-deps.sh, UC_SDK_FFMPEG).
# Ubuntu's are configured with --enable-gpl and link x264, x265 and Xvid, so a
# program that ships them is under the GPL as a whole; an SDK is there to build
# other people's programs with. package-linux.sh keeps Ubuntu's: UltraVideo
# writes H.264 with x264.
#
# The version is the last of the series Ubuntu 22.04 has (4.4), so the files
# have the names and the symbol versions the core and gst-libav were linked
# with, and take the place of Ubuntu's.
#
# Everything FFmpeg brings itself is in: the decoders and demuxers of every
# format, its own encoders - every decoder and demuxer gst-libav has with Ubuntu's.
# Of other libraries only libvpx (BSD), whose VP8 encoder UltraRTC's video needs,
# and zlib, bzip2 and lzma, which every desktop has. No network: GStreamer and
# the core read the files. Needs git, a C compiler, make, pkg-config, nasm on
# x86-64, and libvpx's, zlib's, bzip2's and lzma's -dev packages.
#
# Version: 1.0.0
# Author: UltraCanvas Framework / ULTRA OS
set -euo pipefail

FFMPEG_VERSION=4.4.9
FFMPEG_COMMIT=35a9fd4a68569d2ec99ae99b844110666cb5ad91   # the tag n4.4.9
FFMPEG_SOURCE=https://github.com/FFmpeg/FFmpeg.git

[ $# -eq 1 ] || { echo "usage: $0 <prefix>" >&2; exit 2; }
mkdir -p "$1"
PREFIX="$(cd "$1" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# By the commit's own name, so what arrives is what was looked at.
git init -q "$WORK/src"
for attempt in 1 2 3 4; do
    if git -C "$WORK/src" fetch -q --depth 1 "$FFMPEG_SOURCE" "$FFMPEG_COMMIT"; then break; fi
    [ "$attempt" -lt 4 ] || { echo "Error: FFmpeg $FFMPEG_VERSION could not be fetched" >&2; exit 1; }
    sleep $((attempt * 5))
done
git -C "$WORK/src" -c advice.detachedHead=false checkout -q "$FFMPEG_COMMIT"

# --disable-autodetect: only what is named here, whatever this machine has.
OPTIONS=(
    --enable-shared --disable-static
    --disable-programs --disable-doc --disable-debug
    --disable-avdevice --disable-postproc --disable-network
    --disable-autodetect --enable-zlib --enable-bzlib --enable-lzma
    --enable-libvpx
)
mkdir "$WORK/build"
cd "$WORK/build"
"$WORK/src/configure" --prefix="$PREFIX" "${OPTIONS[@]}" > configure.log 2>&1 \
    || { tail -n 20 configure.log ffbuild/config.log >&2; exit 1; }
grep '^License:' configure.log
make -j"$(nproc)" > make.log 2>&1 || { tail -n 40 make.log >&2; exit 1; }
make install > install.log 2>&1 || { tail -n 20 install.log >&2; exit 1; }

# The licence, and what whoever passes the libraries on has to be able to name:
# where the source is and how they were built.
cp "$WORK/src/COPYING.LGPLv2.1" "$PREFIX/COPYING.LGPLv2.1"
cat > "$PREFIX/README.txt" <<TEXT
FFmpeg $FFMPEG_VERSION - https://ffmpeg.org

The files libavcodec, libavfilter, libavformat, libavutil, libswresample and
libswscale here are FFmpeg's, unchanged, under the GNU Lesser General Public
License, version 2.1 or later (COPYING.LGPLv2.1).

Source:  $FFMPEG_SOURCE
Commit:  $FFMPEG_COMMIT (tag n$FFMPEG_VERSION)
Built:   ./configure ${OPTIONS[*]}
         by scripts/ffmpeg-lgpl.sh of https://github.com/ULTRA-OS-Project/UltraCanvas

You may replace them with your own build of the same version series.
TEXT

for lib in "$PREFIX"/lib/lib*.so; do
    if ! grep -aq 'license: LGPL version 2.1 or later' "$lib"; then
        echo "Error: $(basename "$lib") does not call itself LGPL" >&2
        exit 1
    fi
done
echo "FFmpeg $FFMPEG_VERSION, LGPL: $(ls "$PREFIX"/lib/lib*.so | wc -l) libraries, $(du -shL "$PREFIX/lib" | cut -f1)"

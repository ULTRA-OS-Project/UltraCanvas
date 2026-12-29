#!/usr/bin/env bash
# scripts/gstreamer-plugins.sh <folder>
#
# Copies GStreamer's plug-ins from this machine into <folder>: the audio and
# video codecs of a Linux package (package-linux.sh, lib/gstreamer-1.0) and of
# the Linux SDK (scripts/sdk-bundle-deps.sh). Their libraries are the caller's.
#
# A plug-in loads only into a GStreamer of its own version or a newer one. A
# package brings the GStreamer it was built with, so on a distribution newer
# than the build machine none of the installed plug-ins fitted it: no .m4a and
# no video played, and installing gst-libav there changed nothing. The core
# looks for these beside itself when it starts GStreamer
# (UltraCanvas/libspecific/Video/GStreamerStart.cpp).
#
# Version: 1.0.0 - out of package-linux.sh, for the SDK as well
# Author: UltraCanvas Framework / ULTRA OS
set -euo pipefail

[ $# -eq 1 ] || { echo "usage: $0 <folder>" >&2; exit 2; }
TO="$1"

# By name, so that a build machine with more installed makes the same package:
# what the players and the recorder's pipelines are built from, then the
# containers and codecs. libav is FFmpeg (AAC, ALAC, H.264, ...). Not soup
# (http): it opens libsoup by itself, the host's, which does not fit the GLib
# in lib/. "a|b" is one plug-in under the names of different versions: b from
# GStreamer 1.22 on.
PLUGINS=(
    coreelements typefindfunctions playback app pbtypes audioconvert audioresample audiorate
    volume autodetect pulseaudio alsa videorate videofilter
    'videoconvert|videoconvertscale' 'videoscale|videoconvertscale'
    deinterlace overlaycomposition subparse video4linux2
    isomp4 matroska avi flv ogg wavparse id3demux apetag audioparsers
    libav vorbis opus theora flac mpg123 vpx jpeg
)

FROM="$(pkg-config --variable=pluginsdir gstreamer-1.0 2>/dev/null || true)"
FROM="${FROM:-/usr/lib/$(gcc -print-multiarch 2>/dev/null || true)/gstreamer-1.0}"
# The program GStreamer looks at a new plug-in with, in a process of its own, so
# that one that crashes does not take the application with it. Ubuntu 22.04's
# pkg-config file names a folder it is not in: the packages went without it.
SCANNER=""
for dir in "$(pkg-config --variable=pluginscannerdir gstreamer-1.0 2>/dev/null || true)" \
           "$(dirname "$FROM")/gstreamer1.0/gstreamer-1.0" "$FROM" /usr/libexec/gstreamer-1.0; do
    if [ -n "$dir" ] && [ -x "$dir/gst-plugin-scanner" ]; then
        SCANNER="$dir/gst-plugin-scanner"
        break
    fi
done
[ -n "$SCANNER" ] || { echo "Error: GStreamer's gst-plugin-scanner is not on this machine" >&2; exit 1; }

mkdir -p "$TO"
MISSING=()
for plugin in "${PLUGINS[@]}"; do
    found=false
    for name in ${plugin//|/ }; do
        [ -f "$FROM/libgst$name.so" ] || continue
        cp -L "$FROM/libgst$name.so" "$TO/"
        found=true
        break
    done
    $found || MISSING+=("$plugin")
done
cp -L "$SCANNER" "$TO/gst-plugin-scanner"
echo "  $(find "$TO" -maxdepth 1 -name 'libgst*.so' | wc -l) plug-ins"
if [ "${#MISSING[@]}" -gt 0 ]; then
    echo "  Warning: not on this machine, so what they play is not in there: ${MISSING[*]}"
    echo "           (gstreamer1.0-plugins-base, -plugins-good, -pulseaudio, -alsa and -libav have them)"
fi

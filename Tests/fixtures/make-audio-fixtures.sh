#!/usr/bin/env bash
# Tests/fixtures/make-audio-fixtures.sh
# Writes the sound files Tests/AudioDecodeTest.cpp and the iOS check read: a
# 440 Hz tone on the left and 880 Hz on the right, at half volume, in every
# format UltraCanvas opens through a library or the system's own decoder. Made
# here from nothing, so no one's recording is in the repository. Needs FFmpeg
# with libvorbis and libopus.
# Usage: Tests/fixtures/make-audio-fixtures.sh
set -euo pipefail
cd "$(dirname "$0")"

tone() { # <seconds> <rate> <output> [encoder options...]
    local seconds=$1 rate=$2 out=$3
    shift 3
    ffmpeg -hide_banner -loglevel error -y \
        -f lavfi -i "aevalsrc=0.5*sin(2*PI*440*t)|0.5*sin(2*PI*880*t):s=$rate:d=$seconds" \
        -map_metadata -1 -fflags +bitexact -flags:a +bitexact "$@" "$out"
}

tone 1   44100 audio-tone.m4a      -c:a aac -b:a 64k
tone 1   44100 audio-tone.aac      -c:a aac -b:a 64k
tone 0.5 22050 audio-tone-alac.m4a -c:a alac
tone 1   44100 audio-tone.wma      -c:a wmav2 -b:a 64k
tone 0.5 22050 audio-tone.mka      -c:a flac
tone 0.5 22050 audio-tone.aiff     -c:a pcm_s16be
tone 0.5 22050 audio-tone.aifc     -c:a pcm_f32be -f aiff
tone 1   44100 audio-tone.ogg      -c:a libvorbis -q:a 2
tone 1   48000 audio-tone.opus     -c:a libopus -b:a 48k
ls -l audio-tone*

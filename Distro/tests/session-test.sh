#!/bin/bash
# Starts the ULTRA OS session without a screen and checks that a desktop comes
# up: UltraDesktop runs, something is drawn, Super opens the applications and
# closes them again, and the session ends cleanly.
#
#   Distro/tests/session-test.sh [--build <build tree>] [--pictures <folder>]
#
# Without --build it tests the installed packages. With it, the programs of
# that build tree and this checkout's session files; nothing is installed.
# Needs labwc, grim, wtype, dbus-run-session and python3 with PIL.
set -euo pipefail

repo=$(cd "$(dirname "$0")/../.." && pwd)
session=/usr/bin/ultraos-session
build=
pictures=
while [ $# -gt 0 ]; do
    case "$1" in
        --build) build=$(cd "$2" && pwd); shift 2 ;;
        --pictures) pictures=$2; shift 2 ;;
        -h|--help) sed -n '2,12s/^# \{0,1\}//p' "$0"; exit 0 ;;
        *) echo "session-test.sh: unknown argument: $1" >&2; exit 2 ;;
    esac
done
for tool in labwc grim wtype dbus-run-session python3; do
    command -v "$tool" >/dev/null || { echo "session-test.sh: $tool is not installed" >&2; exit 2; }
done

work=$(mktemp -d)
runner=
clean_up() {
    [ -n "$runner" ] && kill "$runner" 2>/dev/null
    wait 2>/dev/null
    if [ -n "$pictures" ]; then mkdir -p "$pictures"; cp "$work"/*.png "$work/session.log" "$pictures/" 2>/dev/null; fi
    rm -rf "$work"
}
trap clean_up EXIT
mkdir -p "$work"/{home,run,config,bin}
chmod 700 "$work/run"

export HOME="$work/home" XDG_RUNTIME_DIR="$work/run" XDG_CONFIG_HOME="$work/config"
export WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS
if [ -n "$build" ]; then
    system="$repo/Distro/packages/ultraos/session"
    session="$system/bin/ultraos-session"
    export ULTRAOS_SESSION_LIBEXEC="$system/libexec"
    export ULTRACANVAS_RUNTIME_DIR="$repo"
    mkdir -p "$work/config/ultraos" "$work/data/themes/ULTRA-OS"
    cp -r "$system/labwc" "$work/config/ultraos/labwc"
    cp -r "$system/theme" "$work/data/themes/ULTRA-OS/labwc"
    export XDG_DATA_HOME="$work/data" XDG_DATA_DIRS="$work/data:/usr/local/share:/usr/share"
    for program in UltraDesktop UltraSnip UOS-Settings; do
        for candidate in "$build/$program" "$build/bin/$program"; do
            if [ -f "$candidate" ]; then ln -s "$candidate" "$work/bin/$program"; fi
        done
    done
    export PATH="$work/bin:$PATH"
fi

failures=0
check() {  # <what> <command...>
    local what=$1
    shift
    if "$@"; then echo "ok:     $what"; else echo "FAILED: $what"; failures=$((failures + 1)); fi
}
picture() { grim "$work/$1.png"; }
# Waits for a condition, thirty seconds at most.
wait_for() {
    local end=$((SECONDS + 30))
    while [ "$SECONDS" -lt "$end" ]; do
        "$@" >/dev/null 2>&1 && return 0
        sleep 0.25
    done
    return 1
}
# A picture is drawn when it is not of one colour.
is_drawn() { picture "$1" && python3 -I -c '
import sys
from PIL import Image
sys.exit(0 if len(set(Image.open(sys.argv[1]).convert("RGB").resize((160, 90)).getdata())) > 200 else 1)' "$work/$1.png"; }
# How much of two pictures differs, in percent, is above / below a limit.
differs() { python3 -I -c '
import sys
from PIL import Image, ImageChops
a, b = (Image.open(p).convert("L").resize((320, 180)) for p in sys.argv[1:3])
changed = sum(1 for v in ImageChops.difference(a, b).getdata() if v > 12) * 100 / (320 * 180)
sys.exit(0 if eval(f"{changed} {sys.argv[3]}") else 1)' "$work/$1.png" "$work/$2.png" "$3"; }
opened() { picture opened && differs desktop opened "> 25"; }
closed() { picture closed && differs desktop closed "< 10"; }

dbus-run-session -- "$session" > "$work/session.log" 2>&1 &
runner=$!
socket() {
    local file
    for file in "$work"/run/wayland-*; do
        if [ -S "$file" ]; then WAYLAND_DISPLAY=$(basename "$file"); return 0; fi
    done
    return 1
}
export WAYLAND_DISPLAY=
check "the compositor starts" wait_for socket
wait_for socket || true
export WAYLAND_DISPLAY
check "UltraDesktop draws the desktop" wait_for is_drawn desktop
sleep 3  # the bars and the icons, after the wallpaper
picture desktop
check "UltraDesktop knows the command" UltraDesktop --command applications
check "--command applications opens the Apps window" wait_for opened
wtype -k Super_L
check "Super closes it again" wait_for closed
wtype -k Super_L
check "Super opens it" wait_for opened
UltraDesktop --command applications || true
check "an unknown command is refused" sh -c '! UltraDesktop --command nonsense >/dev/null'

# The compositor of this test, never another one on the computer.
end_compositor() {
    local child
    for child in $(pgrep -P "$1"); do
        if [ "$(cat "/proc/$child/comm")" = labwc ]; then kill "$child"; else end_compositor "$child"; fi
    done
}
end_compositor "$runner"
ended() { ! kill -0 "$runner" 2>/dev/null; }
check "the session ends with the compositor" wait_for ended
runner=

if [ "$failures" -gt 0 ]; then
    echo "--- the session's log"
    tail -n 40 "$work/session.log"
    echo "session-test: $failures failure(s)"
    exit 1
fi
echo "session-test: passed"

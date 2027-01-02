#!/usr/bin/env bash
# Install MobilePC on a running emulator, give it a second display, and pass
# only if the desktop is drawn on that display, two hosted applications start
# on it, each with something to open from the APK's own media - UltraPaint a
# JPEG (libvips decoding it), UltraFiler a folder (listing it), ArtCreator an
# SVG (the Vector plug-in reading its shapes), UltraViewer a PNG (shown,
# decoded) and a sound recorded as an iPhone does (AAC in .m4a, which the
# system's own decoder reads), Texter a JSON file (its lines) - and each must report having read
# it, and the desktop moves back to the phone's screen when the display
# goes - with the process alive throughout. There, on the phone's own screen,
# a finger presses a window's title-bar buttons: close on a dialog that has
# the focus (UltraFiler's question about the phone's files), then maximize
# (the window is maximized, and restored by a second press), minimize (it is
# minimized) and close on the window that then has the focus (it closes).
#
# The second display is the emulator's simulated one (Settings > Developer
# options > Simulate secondary displays, set here through
# `settings put global overlay_display_devices`): Android offers it as a
# presentation display, exactly as it offers a monitor on a USB-C cable, so
# UltraCanvasActivity puts its Presentation there and the framework's desktop
# mode draws the desktop into it (OS/Android/UltraCanvasAndroidDesktop.cpp).
# That code logs (tag UltraCanvas) where the desktop is and its first frame
# there; MobilePC logs each application its --open arguments started, and
# what each made of what it was handed: the picture's size, the folder's
# entries, the drawing's objects, the lines of the text. The desktop mode also
# logs what a window became (minimized, maximized, restored, closed) and,
# after each frame in which they moved, where the buttons of the focused
# window's title bar are in the screen's pixels: the taps go where the last
# such line says. (Until 2026-12-06 a press on one of them was taken for a
# press on the title - the window began to move and the button did nothing -
# and no test pressed them.)
#
# Whatever happens it leaves the evidence in OUT_DIR: screenshots of the
# phone and of the second display where screencap can reach it, the whole
# logcat, the crash buffer, and the app's own lines.
#
# Usage: scripts/android-mobilepc-smoke.sh APK OUT_DIR [TIMEOUT_SECONDS]
#   adb must be on PATH with exactly one device attached.
#   TIMEOUT_SECONDS defaults to 240: the first launch unpacks the assets.
set -euo pipefail

apk="${1:?usage: android-mobilepc-smoke.sh APK OUT_DIR [TIMEOUT_SECONDS]}"
out="${2:?usage: android-mobilepc-smoke.sh APK OUT_DIR [TIMEOUT_SECONDS]}"
timeout="${3:-240}"
package="org.ultraos.mobilepc"
activity="org.ultraos.ultracanvas.UltraCanvasActivity"
display_spec="1280x720/213"
mkdir -p "$out"

collect() {
    adb exec-out screencap -p > "$out/screenshot-phone.png" || true
    # The other displays by their SurfaceFlinger ids (API 29+); the first is
    # the phone's own, the rest the simulated one.
    for id in $(adb shell dumpsys SurfaceFlinger --display-id 2>/dev/null | tr -d '\r' |
                sed -n 's/^Display \([0-9]*\).*/\1/p' | tail -n +2); do
        adb exec-out screencap -d "$id" -p > "$out/screenshot-display-$id.png" || true
    done
    adb logcat -d -v time > "$out/logcat.txt" || true
    adb logcat -d -b crash -v time > "$out/logcat-crash.txt" || true
    adb logcat -d -v time -s UltraCanvas:V UltraCanvas-stdio:V > "$out/logcat-ultracanvas.txt" || true
    adb shell settings put global overlay_display_devices null >/dev/null 2>&1 || true
}
trap collect EXIT

app_lines() { adb logcat -d -s UltraCanvas:V; }

# wait_for PATTERN SECONDS: the first app line matching PATTERN, or fail if
# the process died or the time ran out.
wait_for() {
    local pattern="$1" seconds="$2" line=""
    for ((waited = 0; waited < seconds; waited += 2)); do
        line="$(app_lines | grep -m1 -E "$pattern" || true)"
        if [ -n "$line" ]; then
            echo "android-mobilepc-smoke: ${line#*: }"
            return 0
        fi
        if [ "$waited" -gt 10 ] && [ -z "$(adb shell pidof "$package" | tr -d '\r')" ]; then
            echo "::error::MobilePC is no longer running (waiting for: $pattern)"
            adb logcat -d -b crash | tail -30 || true
            exit 1
        fi
        sleep 2
    done
    echo "::error::no '$pattern' line within ${seconds}s"
    app_lines | tail -30 || true
    exit 1
}

echo "android-mobilepc-smoke: $(adb shell getprop ro.build.version.release | tr -d '\r') " \
     "(API $(adb shell getprop ro.build.version.sdk | tr -d '\r'), $(adb shell getprop ro.product.cpu.abi | tr -d '\r'))"
adb install -r "$apk"
adb logcat -c
adb shell setprop debug.ultracanvas.log 1

# The second display first, so it is there when the desktop starts.
adb shell settings put global overlay_display_devices "$display_spec"
sleep 3
# What they open is what the APK carries - its assets are unpacked under the
# app's home, which a relative --open path is taken from - so the test needs
# no storage permission and no file pushed to the device.
picture="share/media/images/landscape.jpg"
folder="share/media/images"
drawing="share/media/appicon/MobilePC.svg"
shown="share/media/appicon/MobilePC.png"
text="share/media/locale/en/MobilePC.json"
# But the sound: no .m4a is in the APK, so the test's own goes into a folder
# every application may list, as the viewer does, and read.
sound="/data/local/tmp/ultracanvas/audio-tone.m4a"
adb shell mkdir -p "${sound%/*}"
adb push "$(dirname "$0")/../Tests/fixtures/audio-tone.m4a" "$sound"
adb shell chmod 755 "${sound%/*}"
adb shell chmod 644 "$sound"
# adb shell hands one string to the device's shell, which splits it again:
# the value is quoted for that shell too, or "ultrapaint" becomes am's
# package argument and the app gets "--launch" alone.
adb shell am start -W -n "$package/$activity" -e ultracanvas.args \
    "'--open ultrapaint $picture --open ultrafiler $folder --open artcreator $drawing --open ultraviewer $shown --open ultraviewer $sound --open texter $text'"

wait_for 'desktop mode enabled' "$timeout"
wait_for 'desktop output: the external display' 60
wait_for 'desktop frame presented on external display' 60
for app in ultrapaint ultrafiler artcreator ultraviewer texter; do
    wait_for "MobilePC: ($app did not start|started $app)" 60
    if app_lines | grep -q "MobilePC: $app did not start"; then
        echo "::error::$app did not start on the desktop"
        exit 1
    fi
done
# Each must have read what it was handed: a picture or drawing a reader
# refused leaves an empty tab and an error dialog, a folder that cannot be
# listed an empty one - not a crash - so "started" alone proves nothing.
# require_read APP WHAT PATTERN: APP's "opened WHAT (...)" line must match
# PATTERN (the size, the count) - "did not open" or no line fails.
require_read() {
    local app="$1" what="$2" pattern="$3" line
    wait_for "MobilePC: $app (opened|did not open) .*$what" 60
    line="$(app_lines | grep -m1 -E "MobilePC: $app (opened|did not open) .*$what" || true)"
    if ! echo "$line" | grep -qE "MobilePC: $app opened .*$what \\($pattern\\)"; then
        echo "::error::$app did not read $what: ${line#*: }"
        exit 1
    fi
}
require_read ultrapaint "landscape.jpg" '1000x563 px'
require_read ultrafiler "media/images" '[1-9][0-9]* entries'
require_read artcreator "MobilePC.svg" '[1-9][0-9]* objects'
require_read ultraviewer "MobilePC.png" '256x256 px'
require_read ultraviewer "audio-tone.m4a" '[1-9][0-9]* ms of sound'
require_read texter "MobilePC.json" '[1-9][0-9]* lines'
sleep 5   # the screenshots show the settled desktop
adb exec-out screencap -p > "$out/screenshot-phone-control-pad.png" || true

# The display goes: the desktop comes back to the phone's own screen. The
# log is cleared first: the desktop may have been on the phone for a moment
# at the start, before the second display's surface arrived.
adb logcat -d -v time > "$out/logcat-before-unplug.txt" || true
adb logcat -c
adb shell settings put global overlay_display_devices null
wait_for "desktop output: the phone's screen" 60
wait_for 'desktop frame presented on phone' 60
sleep 3
if [ -z "$(adb shell pidof "$package" | tr -d '\r')" ]; then
    echo "::error::MobilePC died after the second display went"
    exit 1
fi
adb exec-out screencap -p > "$out/screenshot-phone-desktop.png" || true

# ===== The title bar's buttons, pressed with a finger =====
# The desktop is on the phone's own screen now, where a tap is a press at
# that place (on the external display the phone is a touchpad).
count_of() { app_lines | grep -cE "$1" || true; }
last_line() { app_lines | grep -E "$1" | tail -n 1 || true; }

# wait_more PATTERN COUNT SECONDS: one more app line matching PATTERN than
# the COUNT there were, or fail.
wait_more() {
    local pattern="$1" before="$2" seconds="$3" line=""
    for ((waited = 0; waited < seconds; waited += 1)); do
        if [ "$(count_of "$pattern")" -gt "$before" ]; then
            line="$(last_line "$pattern")"
            echo "android-mobilepc-smoke: ${line#*: }"
            return 0
        fi
        if [ -z "$(adb shell pidof "$package" | tr -d '\r')" ]; then
            echo "::error::MobilePC is no longer running (waiting for: $pattern)"
            adb logcat -d -b crash | tail -30 || true
            exit 1
        fi
        sleep 1
    done
    echo "::error::no new '$pattern' line within ${seconds}s"
    app_lines | tail -30 || true
    exit 1
}

screen="$(adb shell wm size | tr -d '\r' | sed -n 's/.*: *\([0-9][0-9]*x[0-9][0-9]*\)$/\1/p' | tail -n 1)"
screen_w="${screen%x*}"
screen_h="${screen#*x}"

# press_title_button NAME SHOT: a tap on that button of the title bar the
# last "desktop title bar of" line describes; a screenshot before it.
press_title_button() {
    local name="$1" shot="$2" bar at x y
    bar="$(last_line 'desktop title bar of ')"
    at="$(echo "$bar" | sed -n "s/.* $name at \([0-9][0-9]*\),\([0-9][0-9]*\).*/\1 \2/p")"
    if [ -z "$at" ]; then
        echo "::error::the title bar has no $name button to press: ${bar#*: }"
        exit 1
    fi
    x="${at% *}"
    y="${at#* }"
    if [ -n "$screen_w" ] && { [ "$x" -ge "$screen_w" ] || [ "$y" -ge "$screen_h" ]; }; then
        echo "::error::the $name button is at $x,$y px, outside the ${screen} screen: ${bar#*: }"
        exit 1
    fi
    adb exec-out screencap -p > "$out/$shot" || true
    echo "android-mobilepc-smoke: a tap on $name at $x,$y px (${bar#*: })"
    adb shell input tap "$x" "$y"
}

wait_for 'desktop title bar of ' 30
sleep 2   # the bar as it is once the desktop has settled on this screen

closed="desktop window '.*' closed"
# A dialog may have the focus - UltraFiler asks at its first start whether it
# may see all of the phone's files: its title bar has the close button alone.
# It is closed by that button, as a person would close it to get at the
# windows behind: the first press of a title-bar button here.
for dialog in 1 2 3; do
    if last_line 'desktop title bar of ' | grep -q ' maximize at '; then break; fi
    before="$(count_of "$closed")"
    press_title_button close "screenshot-titlebar-0-dialog-$dialog.png"
    wait_more "$closed" "$before" 30
    sleep 2   # the window behind has the focus, and its title bar is the last line
done

# Maximize, twice: there and back. A window that came up maximized on so
# small a screen goes the other way round, so either line counts.
toggled="desktop window '.*': (maximized|restored)"
before="$(count_of "$toggled")"
press_title_button maximize screenshot-titlebar-1-before-maximize.png
wait_more "$toggled" "$before" 20
sleep 2   # not a double click; and the bar is where the window is now
before="$(count_of "$toggled")"
press_title_button maximize screenshot-titlebar-2-before-restore.png
wait_more "$toggled" "$before" 20
sleep 2

minimized="desktop window '.*': minimized"
before="$(count_of "$minimized")"
press_title_button minimize screenshot-titlebar-3-before-minimize.png
wait_more "$minimized" "$before" 20
sleep 2   # another window has the focus, and its title bar is the last line

before="$(count_of "$closed")"
press_title_button close screenshot-titlebar-4-before-close.png
wait_more "$closed" "$before" 30
sleep 2
if [ -z "$(adb shell pidof "$package" | tr -d '\r')" ]; then
    echo "::error::MobilePC died after a window was closed from its title bar"
    exit 1
fi
adb exec-out screencap -p > "$out/screenshot-titlebar-5-after-close.png" || true
echo "android-mobilepc-smoke: passed"

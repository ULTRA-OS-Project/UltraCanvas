#!/usr/bin/env bash
# Install UltraAlbum on a running emulator (or phone) whose gallery holds the
# pictures this script puts there, and go through its first day:
#   1. the first frame; the page that asks, before anything is read;
#   2. "Allow access" brings up Android's own prompt, answered "Allow all";
#   3. the grid shows the pictures, with a thumbnail made for each in view;
#   4. a tap opens the newest photo, a swipe shows the next one and a swipe
#      back the first again; a tap on it hides the bars and another brings
#      them back; the Back button closes it, and opened again the back key;
#   5. a picture that arrives while UltraAlbum runs appears by itself;
#   6. access cut down to chosen photos (Android 14's "Select photos", none
#      chosen yet): UltraAlbum says so and offers to choose some.
# UltraAlbum logs its page, the counts and where its button and grid are with
# the debug log on (UltraAlbumWindow::LogTestPlaces). Android's prompt is
# read with uiautomator.
#
# Whatever happens it leaves the evidence in OUT_DIR: numbered screenshots,
# the whole logcat, the crash buffer and the app's own lines.
#
# On a phone it adds its pictures to the phone's gallery (DCIM/UltraAlbumTest)
# and takes them out again at the end.
#
# Usage: scripts/android-emulator-ultraalbum.sh APK OUT_DIR [TIMEOUT_SECONDS]
#   adb must be on PATH with exactly one device attached, Android 14 or later.
#   TIMEOUT_SECONDS (default 240) is for the first frame: the first launch
#   after an install unpacks the APK's assets first.
set -euo pipefail

usage="usage: android-emulator-ultraalbum.sh APK OUT_DIR [TIMEOUT_SECONDS]"
apk="${1:?$usage}"
out="${2:?$usage}"
timeout="${3:-240}"
root="$(cd "$(dirname "$0")/.." && pwd)"
package="org.ultraos.ultraalbum"
activity="org.ultraos.ultracanvas.UltraCanvasActivity"
folder="/sdcard/DCIM/UltraAlbumTest"
mkdir -p "$out"

collect() {
    adb exec-out screencap -p > "$out/screenshot-last.png" || true
    adb logcat -d -v time > "$out/logcat.txt" || true
    adb logcat -d -b crash -v time > "$out/logcat-crash.txt" || true
    adb logcat -d -v time -s UltraCanvas:V UltraCanvas-stdio:V > "$out/logcat-ultracanvas.txt" || true
    adb shell rm -rf "$folder" || true
    scan || true
}
trap collect EXIT

say() { echo "android-emulator-ultraalbum: $*"; }
fail() {
    echo "::error::$*"
    applog | tail -30 || true
    exit 1
}
applog() { adb logcat -d -s UltraCanvas:V || true; }
alive() { [ -n "$(adb shell pidof "$package" | tr -d '\r')" ]; }
# The gallery reads the storage again.
scan() { adb shell content call --uri content://media --method scan_volume --arg external_primary >/dev/null; }

shots=0
shot() {
    shots=$((shots + 1))
    sleep "${2:-2}"
    adb exec-out screencap -p > "$out/$(printf '%02d' "$shots")-$1.png" || true
}

# wait_for PATTERN SECONDS: the last app line matching it, in $line.
line=""
wait_for() {
    local waited
    for ((waited = 0; waited < $2; waited += 2)); do
        line="$(applog | grep -E "$1" | tail -1 || true)"
        if [ -n "$line" ]; then
            say "${line#*: }"
            return 0
        fi
        if [ "$waited" -ge 10 ] && ! alive; then
            adb logcat -d -b crash | tail -40 || true
            fail "UltraAlbum died while waiting for: $1 (see logcat-crash.txt)"
        fi
        sleep 2
    done
    fail "no '$1' line within $2s"
}

# put FILE NAME: copies FILE into the folder on the device. The shared storage
# is ready some time after Android calls itself started (sys.boot_completed);
# until then a new file there is refused ("remote couldn't create file:
# Operation not permitted", pull request #1622), so a refused one is tried
# again for a minute.
put() {
    local tries
    for ((tries = 0; tries < 30; tries++)); do
        if adb shell mkdir -p "$folder" && adb push "$1" "$folder/$2" >/dev/null; then return 0; fi
        sleep 2
    done
    fail "the device's storage does not take ${1##*/}"
}

start() { adb shell am start -W -n "$package/$activity"; }

say "$(adb shell getprop ro.build.version.release | tr -d '\r')" \
    "(API $(adb shell getprop ro.build.version.sdk | tr -d '\r'), $(adb shell getprop ro.product.cpu.abi | tr -d '\r'))"
pictures=(landscape.jpg artist.jpg dice.jpg "UOS phone.jpg" 3d-boxes.png)
for picture in "${pictures[@]}"; do
    # Without blanks: adb hands the name to the device's shell.
    put "$root/media/images/$picture" "${picture// /-}"
done
# A video, for its length and its picture.
put "$root/media/videos/Lola Lexy - No kings.mp4" video.mp4
count=$((${#pictures[@]} + 1))
scan
adb install -r "$apk"
# Android's "Viewing full screen" card would lie over the first tap.
adb shell settings put secure immersive_mode_confirmations confirmed
adb logcat -c
adb shell setprop debug.ultracanvas.log 1
start

# 1. The first frame, and the page that asks.
wait_for 'first frame presented' "$timeout"
grep -q 'with content' <<<"$line" || fail "the first frame was blank"
scale="$(sed -n 's/.*, scale \([0-9.]*\).*/\1/p' <<<"$line")"
[ -n "$scale" ] || fail "the app did not say its scale"
# The window begins under the camera's cut-out, the taps count from the
# screen's edge: what the window lacks in height is above it.
window="$(sed -n 's/.*, window [0-9]*x\([0-9]*\),.*/\1/p' <<<"$line")"
screen="$(adb shell wm size | tr -d '\r' | sed -n 's/^Physical size: [0-9]*x\([0-9]*\)$/\1/p')"
[ -n "$window" ] && [ -n "$screen" ] || fail "the height of the window or the screen is unknown"
top=$((screen - window))
# px X / py Y: a place in the window (points, may be a sum) on the screen.
px() { awk "BEGIN { print int(($1) * $scale) }"; }
py() { awk "BEGIN { print int(($1) * $scale) + $top }"; }
wait_for 'UltraAlbum: page ask' 30
if applog | grep -q 'UltraAlbum: [0-9]* photos'; then fail "the gallery was read before access was given"; fi
wait_for 'UltraAlbum: ua-message-button at' 10
read -r x y w h < <(sed -n 's/.* at \([0-9]*\),\([0-9]*\) \([0-9]*\)x\([0-9]*\).*/\1 \2 \3 \4/p' <<<"$line")
shot ask
adb shell input tap "$(px "$x + $w / 2")" "$(py "$y + $h / 2")"

# 2. Android's prompt.
bounds=""
for _ in $(seq 15); do
    sleep 2
    adb shell uiautomator dump /sdcard/ui.xml >/dev/null 2>&1 || true
    bounds="$(adb exec-out cat /sdcard/ui.xml 2>/dev/null | tr '>' '\n' |
              sed -n 's/.*permission_allow_all_button.*bounds="\[\([0-9]*\),\([0-9]*\)\]\[\([0-9]*\),\([0-9]*\)\]".*/\1 \2 \3 \4/p' | head -1)"
    [ -n "$bounds" ] && break
done
shot prompt 0
[ -n "$bounds" ] || fail "a tap on Allow access did not bring up Android's prompt with 'Allow all'"
read -r l t r b <<<"$bounds"
adb shell input tap "$(((l + r) / 2))" "$(((t + b) / 2))"

# 3. The grid.
wait_for "UltraAlbum: $count photos and videos" 60
wait_for 'UltraAlbum: page photos$' 30
wait_for 'UltraAlbum: thumbnails made, 0 failed' 60
wait_for 'UltraAlbum: ua-library at' 10
read -r x y w h < <(sed -n 's/.* at \([0-9]*\),\([0-9]*\) \([0-9]*\)x\([0-9]*\).*/\1 \2 \3 \4/p' <<<"$line")
shot photos

# 4. The first tile, under the first header, and back.
adb shell input tap "$(px "$x + $w / 8")" "$(py "$y + 40 + $w / 8")"
wait_for 'UltraAlbum: opened ' 30
first="${line#*UltraAlbum: opened }"
[ -n "$first" ] || fail "the opened photo has no path"
shot opened 4
# A finger to the left: the next photo, and to the right: the first again.
# Sets shown to the file the viewer says it shows since: it says so for each
# one it turns to, not for the one it was opened with.
shown=""
swipe() { # swipe FROM TO, shares of the width
    adb shell input swipe "$(px "$x + $w * $1")" "$(py "$y + $h / 2")" "$(px "$x + $w * $2")" "$(py "$y + $h / 2")" 250
    sleep 3
    shown="$(applog | sed -n 's/.*UltraAlbum: showing //p' | tail -1)"
}
swipe 0.85 0.15
[ -n "$shown" ] && [ "$shown" != "$first" ] || fail "a swipe over the open photo did not show the next one"
say "swiped to $shown"
shot swiped
swipe 0.15 0.85
[ "$shown" = "$first" ] || fail "a swipe back did not show the first photo again (shows '$shown')"
adb shell input tap "$(px "$x + $w / 2")" "$(py "$y + $h / 2")"
shot tapped
adb shell input tap "$(px "$x + $w / 2")" "$(py "$y + $h / 2")"
shot tapped-again
# The Back button, in the window's upper left corner.
closings() { applog | grep -c 'UltraAlbum: back in the grid' || true; }
closed() { # closed COUNT WHAT
    local waited
    for ((waited = 0; waited < 20; waited += 2)); do
        [ "$(closings)" -ge "$1" ] && return 0
        sleep 2
    done
    fail "$2 over an open photo did not close it"
}
adb shell input tap "$(px 26)" "$(py 26)"
closed 1 "the Back button"
shot back
alive || fail "the Back button closed UltraAlbum"
adb shell input tap "$(px "$x + $w / 8")" "$(py "$y + 40 + $w / 8")"
sleep 6
adb shell input keyevent KEYCODE_BACK
closed 2 "the back key"
shot back-key
alive || fail "the back key over an open photo closed UltraAlbum"

# 5. A picture arrives.
adb push "$root/media/images/UltraCanvas-logo.png" "$folder/new.png" >/dev/null
scan
wait_for "UltraAlbum: $((count + 1)) photos and videos" 60
shot arrived 4

# 6. Chosen photos only. Taking the permissions away ends the app.
adb shell pm revoke "$package" android.permission.READ_MEDIA_IMAGES
adb shell pm revoke "$package" android.permission.READ_MEDIA_VIDEO
sleep 2
adb logcat -d -v time > "$out/logcat-before-limited.txt" || true
adb logcat -c
start
wait_for 'UltraAlbum: page empty limited' 60
shot limited
alive || fail "UltraAlbum died with access to chosen photos only"
say "passed"

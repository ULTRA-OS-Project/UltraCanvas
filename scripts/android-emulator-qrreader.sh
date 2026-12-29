#!/usr/bin/env bash
# Install QRreader on a running emulator (or phone) whose gallery holds the
# poster this script puts there (Tests/QRreader/poster.jpg), and use it:
#   1. the first frame, and the start page;
#   2. the poster handed over as a gallery's "Open with" does: its code is
#      read, and the start page is there again after the back key;
#   3. the poster shared, as a gallery's share sheet does, while QRreader
#      runs; "Open link" hands the link to the system;
#   4. "Scan with the camera": Android's own prompt, "Don't allow", which
#      QRreader says it needs; then allowed, and the camera's pictures arrive;
#      QRreader offers the zoom and the light that Android says the camera has;
#      the zoom, where there is one, doubles what is seen, and the light, where
#      there is one, is asked of the camera;
#   5. the camera opened and closed several times.
# With CAMERA_READS=1 the emulator must have the poster in the room its
# camera looks into (-camera-back virtualscene -virtualscene-poster
# wall=Tests/QRreader/poster.jpg): the camera walks up to it and QRreader
# must read it.
# QRreader logs its page, what it read and where its buttons are with the
# debug log on (QRreaderWindow::LogTestPlaces). Android's prompt is read with
# uiautomator.
#
# Whatever happens it leaves the evidence in OUT_DIR: numbered screenshots,
# the whole logcat, the crash buffer and the app's own lines.
#
# On a phone it adds the poster to the phone's gallery (DCIM/QRreaderTest) and
# takes it out again at the end.
#
# Usage: scripts/android-emulator-qrreader.sh APK OUT_DIR [TIMEOUT_SECONDS]
#   adb must be on PATH with exactly one device attached.
#   TIMEOUT_SECONDS (default 240) is for the first frame: the first launch
#   after an install unpacks the APK's assets first.
set -euo pipefail

usage="usage: android-emulator-qrreader.sh APK OUT_DIR [TIMEOUT_SECONDS]"
apk="${1:?$usage}"
out="${2:?$usage}"
timeout="${3:-240}"
root="$(cd "$(dirname "$0")/.." && pwd)"
package="org.ultraos.qrreader"
activity="org.ultraos.ultracanvas.UltraCanvasActivity"
folder="/sdcard/DCIM/QRreaderTest"
link="https://www.example.com/menu?table=5"   # what the poster says
mkdir -p "$out"

collect() {
    local result=$?
    adb exec-out screencap -p > "$out/screenshot-last.png" || true
    adb logcat -d -v time > "$out/logcat.txt" || true
    adb logcat -d -b crash -v time > "$out/logcat-crash.txt" || true
    adb logcat -d -v time -s UltraCanvas:V UltraCanvas-stdio:V > "$out/logcat-ultracanvas.txt" || true
    adb shell rm -rf "$folder" || true
    scan || true
    # Where each thread stands, should the application hang. Needs root, which
    # an emulator without Google Play gives and a phone does not.
    if [ "$result" -ne 0 ] && alive && adb root; then
        adb wait-for-device
        adb shell debuggerd -b "$(adb shell pidof "$package" | tr -d '\r')" > "$out/threads.txt" || true
    fi
}
trap collect EXIT

say() { echo "android-emulator-qrreader: $*"; }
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

# How often a line was logged, and wait until it was once more often.
count() { applog | grep -cE "$1" || true; }
line=""
wait_more() { # wait_more PATTERN COUNT SECONDS: the last such line, in $line
    local waited
    for ((waited = 0; waited < $3; waited += 2)); do
        if [ "$(count "$1")" -gt "$2" ]; then
            line="$(applog | grep -E "$1" | tail -1)"
            say "${line#*: }"
            return 0
        fi
        if [ "$waited" -ge 10 ] && ! alive; then
            adb logcat -d -b crash | tail -40 || true
            fail "QRreader died while waiting for: $1 (see logcat-crash.txt)"
        fi
        sleep 2
    done
    fail "no '$1' line within $3s"
}

# put FILE NAME: copies FILE into the folder on the device; tried for a
# minute, since the shared storage is ready some time after Android calls
# itself started.
put() {
    local tries
    for ((tries = 0; tries < 30; tries++)); do
        if adb shell mkdir -p "$folder" && adb push "$1" "$folder/$2" >/dev/null; then return 0; fi
        sleep 2
    done
    fail "the device's storage does not take ${1##*/}"
}

say "$(adb shell getprop ro.build.version.release | tr -d '\r')" \
    "(API $(adb shell getprop ro.build.version.sdk | tr -d '\r'), $(adb shell getprop ro.product.cpu.abi | tr -d '\r'))"
put "$root/Tests/QRreader/poster.jpg" qrreader-poster.jpg
scan
id=""
for _ in $(seq 15); do
    id="$(adb shell content query --uri content://media/external/images/media --projection _id:_display_name |
          tr -d '\r' | sed -n 's/.*_id=\([0-9]*\), _display_name=qrreader-poster.jpg.*/\1/p' | head -1)"
    [ -n "$id" ] && break
    sleep 2
done
[ -n "$id" ] || fail "the poster is not in the device's gallery"
picture="content://media/external/images/media/$id"
adb install -r "$apk"
# Android's "Viewing full screen" card would lie over the first tap.
adb shell settings put secure immersive_mode_confirmations confirmed
adb logcat -c
adb shell setprop debug.ultracanvas.log 1
adb shell am start -W -n "$package/$activity"

# 1. The first frame, and the start page.
wait_more 'first frame presented' 0 "$timeout"
grep -q 'with content' <<<"$line" || fail "the first frame was blank"
scale="$(sed -n 's/.*, scale \([0-9.]*\).*/\1/p' <<<"$line")"
[ -n "$scale" ] || fail "the app did not say its scale"
# The window begins under the camera's cut-out, the taps count from the
# screen's edge: what the window lacks in height is above it.
window="$(sed -n 's/.*, window [0-9]*x\([0-9]*\),.*/\1/p' <<<"$line")"
screen="$(adb shell wm size | tr -d '\r' | sed -n 's/^Physical size: [0-9]*x\([0-9]*\)$/\1/p')"
[ -n "$window" ] && [ -n "$screen" ] || fail "the height of the window or the screen is unknown"
top=$((screen - window))
# tap_place LINE: the middle of the place an "... at x,y WxH" line gives.
tap_place() {
    local x y w h
    read -r x y w h < <(sed -n 's/.* at \([0-9]*\),\([0-9]*\) \([0-9]*\)x\([0-9]*\).*/\1 \2 \3 \4/p' <<<"$1")
    [ -n "${h:-}" ] || fail "no place in: $1"
    adb shell input tap "$(awk "BEGIN { print int(($x + $w / 2) * $scale) }")" \
                        "$(awk "BEGIN { print int(($y + $h / 2) * $scale) + $top }")"
}
wait_more 'QRreader: page start' 0 30
wait_more 'QRreader: qr-scan at' 0 10
shot start

# 2. "Open with" QRreader, from another app.
read_lines='QRreader: read '
pages='QRreader: page start'
seen="$(count "$read_lines")"
adb shell am start -W -a android.intent.action.VIEW -d "$picture" -t image/jpeg \
    --grant-read-uri-permission -n "$package/$activity"
wait_more "$read_lines" "$seen" 60
[ "${line#*QRreader: read }" = "$link" ] || fail "the poster says $link, QRreader read: ${line#*QRreader: read }"
wait_more 'QRreader: page picture' 0 10
shot opened
starts="$(count "$pages")"
adb shell input keyevent KEYCODE_BACK
wait_more "$pages" "$starts" 20
shot back
alive || fail "the back key over a picture closed QRreader"

# 3. Shared with QRreader. The data beside the stream carries the permission
# to read it: a gallery's own share does that by itself, `am` does not.
seen="$(count "$read_lines")"
adb shell am start -W -a android.intent.action.SEND -d "$picture" -t image/jpeg \
    --eu android.intent.extra.STREAM "$picture" --grant-read-uri-permission -n "$package/$activity"
wait_more "$read_lines" "$seen" 60
[ "${line#*QRreader: read }" = "$link" ] || fail "the shared poster says $link, QRreader read: ${line#*QRreader: read }"
places="$(count 'QRreader: qr-open at')"
[ "$places" -gt 1 ] || wait_more 'QRreader: qr-open at' 1 10
line="$(applog | grep -E 'QRreader: qr-open at' | tail -1)"
shot shared
tap_place "$line"
sleep 5
shot link 1
if ! adb logcat -d | grep -E 'START u0 .*VIEW.*dat=https?://www\.example\.com' >/dev/null &&
   ! applog | grep -q "no app opens $link"; then
    fail "'Open link' did not hand $link to the system"
fi
say "'Open link' handed the link to the system"
# Back from the browser, if the image has one.
adb shell am start -W -n "$package/$activity" >/dev/null
sleep 2
starts="$(count "$pages")"
adb shell input keyevent KEYCODE_BACK
wait_more "$pages" "$starts" 20

# 4. The camera. prompt BUTTON: Android's question, answered.
prompt() {
    local bounds="" l t r b
    for _ in $(seq 15); do
        sleep 2
        adb shell uiautomator dump /sdcard/ui.xml >/dev/null 2>&1 || true
        bounds="$(adb exec-out cat /sdcard/ui.xml 2>/dev/null | tr '>' '\n' |
                  sed -n 's/.*'"$1"'.*bounds="\[\([0-9]*\),\([0-9]*\)\]\[\([0-9]*\),\([0-9]*\)\]".*/\1 \2 \3 \4/p' | head -1)"
        [ -n "$bounds" ] && break
    done
    shot "prompt" 0
    [ -n "$bounds" ] || fail "no Android prompt with $1"
    read -r l t r b <<<"$bounds"
    adb shell input tap "$(((l + r) / 2))" "$(((t + b) / 2))"
}
line="$(applog | grep -E 'QRreader: qr-scan at' | tail -1)"
scan_button="$line"
tap_place "$scan_button"
prompt permission_deny_button
wait_more 'QRreader: no camera' 0 30
shot refused
starts="$(count "$pages")"
adb shell input keyevent KEYCODE_BACK
wait_more "$pages" "$starts" 20
tap_place "$scan_button"
prompt permission_allow_foreground_only_button
wait_more 'QRreader: camera [0-9]+x[0-9]+' 0 60
shot camera 4
alive || fail "QRreader died with the camera open"

# Its zoom and its light, where it has them.
place_of() { applog | grep -E "QRreader: $1 at" | tail -1; }
wait_more 'QRreader: zoom to ' 0 10
offer="${line#*QRreader: }"
# As the camera itself says it: Android's description of every camera, kept
# with the screenshots, and the first one at the back held against the offer.
adb shell dumpsys media.camera > "$out/cameras.txt" || true
python3 -I - "$out/cameras.txt" "$offer" <<'PY' ||
import re, sys
text = open(sys.argv[1], encoding="utf-8", errors="replace").read()
offer = re.search(r"zoom to ([0-9.e+]+), (a|no) light", sys.argv[2])
def values(part, name):
    found = re.search(re.escape(name) + r" \([0-9a-f]+\): \w+\[\d+\]\s*\[([^\]]*)\]", part)
    return found.group(1).split() if found else None
back = None
for part in re.split(r"(?m)^== Camera HAL device ", text)[1:]:
    facing = re.search(r"Facing: (\w+)", part)
    ratio = values(part, "android.control.zoomRatioRange")
    digital = values(part, "android.scaler.availableMaxDigitalZoom")
    flash = values(part, "android.flash.info.available")
    camera = (float((ratio or digital or ["nan"])[-1]), flash[0] if flash else "unknown")
    print(f"android-emulator-qrreader: camera {part.split()[0]}, {facing.group(1) if facing else 'facing unknown'}: "
          f"zoom ratio {ratio}, digital zoom {digital}, light {camera[1]}")
    if back is None and facing and facing.group(1) == "Back":
        back = camera
if not offer or back is None or back[0] != back[0] or back[1] not in ("TRUE", "FALSE"):
    print("::warning::Android's description of the back camera could not be read: what QRreader offers is unchecked")
    sys.exit(0)
if abs(float(offer.group(1)) - max(1.0, min(back[0], 8.0))) > 0.01 or (offer.group(2) == "a") != (back[1] == "TRUE"):
    sys.exit(f"QRreader offers '{sys.argv[2]}', the camera has zoom {back[0]:g}, light {back[1]}")
PY
    fail "QRreader does not offer what the camera has"
if [ "$offer" != "zoom to 1, no light" ]; then wait_more 'QRreader: qr-(zoom0|light) at' 0 10; fi
if [ -n "$(place_of qr-zoom1)" ]; then
    adb exec-out screencap > "$out/near-1.raw"
    tap_place "$(place_of qr-zoom1)"
    wait_more 'QRreader: zoom 2$' 0 10
    shot zoom 3
    adb exec-out screencap > "$out/near-2.raw"
    adb shell dumpsys media.camera > "$out/camera-zoomed.txt" || true
    # What is seen in the middle of the preview, twice as large? The raw
    # screenshots: width, height, format and colour space, then RGBA.
    python3 -I - "$out/near-1.raw" "$out/near-2.raw" "$scale" "$top" "$(place_of qr-camera)" <<'PY' ||
import re, struct, sys
def screen(path):
    data = open(path, "rb").read()
    width, height = struct.unpack_from("<II", data)
    start = len(data) - width * height * 4
    if start not in (12, 16):
        sys.exit(f"{path}: not a raw screenshot ({len(data)} bytes, {width}x{height})")
    def light(x, y):   # of a few pixels around, 0..255
        total = 0
        for dy in (-3, 0, 3):
            for dx in (-3, 0, 3):
                at = start + ((int(y) + dy) * width + int(x) + dx) * 4
                total += data[at] + data[at + 1] + data[at + 2]
        return total / 27
    return light
once, twice = screen(sys.argv[1]), screen(sys.argv[2])
scale, top = float(sys.argv[3]), int(sys.argv[4])
x, y, w, h = (int(n) * scale for n in re.search(r"at (\d+),(\d+) (\d+)x(\d+)", sys.argv[5]).groups())
middle_x, middle_y = x + w / 2, y + h / 2 + top
# Clear of the frame's corners
points = [(w * (i / 40 - 0.35), h * (j / 40 - 0.35)) for i in range(29) for j in range(29)]
def differs(factor):
    return sum(abs(twice(middle_x + a, middle_y + b) - once(middle_x + a * factor, middle_y + b * factor))
               for a, b in points) / len(points)
enlarged, unchanged = differs(0.5), differs(1.0)
print(f"android-emulator-qrreader: at 2x the picture differs by {enlarged:.1f} from the one at 1x enlarged, "
      f"by {unchanged:.1f} from the one at 1x")
if unchanged < 3:
    sys.exit("the zoom changed nothing that is seen")
if enlarged > 0.6 * unchanged:
    sys.exit("what is seen is not the middle enlarged")
PY
        fail "the camera does not zoom"
    rm -f "$out/near-1.raw" "$out/near-2.raw"
    zooms="$(count 'QRreader: zoom 1$')"
    tap_place "$(place_of qr-zoom0)"
    wait_more 'QRreader: zoom 1$' "$zooms" 10
else
    say "this camera has no zoom to try"
fi
if [ -n "$(place_of qr-light)" ]; then
    tap_place "$(place_of qr-light)"
    wait_more 'QRreader: light on' 0 10
    shot light 2
    adb shell dumpsys media.camera > "$out/camera-lit.txt" || true
    tap_place "$(place_of qr-light)"
    wait_more 'QRreader: light off' 0 10
else
    say "this camera has no light to try"
fi

if [ "${CAMERA_READS:-0}" = 1 ]; then
    seen="$(count "$read_lines")"
    # The walk is a recording that comes with the emulator; the console wants
    # its path, and says KO with exit status 0.
    walk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}/emulator/resources/macros/Walk_to_image_room"
    [ -f "$walk" ] || fail "the emulator has no $walk: $(ls "$(dirname "$walk")" 2>&1 | tr '\n' ' ')"
    answer="$(adb emu automation play "$walk" | tr -d '\r')"
    say "the walk: $answer"
    grep -q '^OK' <<<"$answer" || fail "the emulator does not play $walk"
    for _ in 1 2 3 4 5 6; do shot walk 4; done
    wait_more "$read_lines" "$seen" 60
    [ "${line#*QRreader: read }" = "$link" ] || fail "the camera read: ${line#*QRreader: read }"
    shot scanned
fi

# 5. The camera closes with a frame just being read, which hung once: opened
# and left again and again, by the back key or because a code was read.
for turn in 1 2 3 4 5 6; do
    starts="$(count "$pages")"
    adb shell input keyevent KEYCODE_BACK
    wait_more "$pages" "$starts" 20
    cameras="$(count 'QRreader: camera [0-9]+x[0-9]+')"
    tap_place "$scan_button"
    wait_more 'QRreader: camera [0-9]+x[0-9]+' "$cameras" 30
done
say "the camera was opened and closed $turn times more"
alive || fail "QRreader died opening and closing the camera"
say "passed"

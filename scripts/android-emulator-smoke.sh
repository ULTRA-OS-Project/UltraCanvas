#!/usr/bin/env bash
# Install an UltraCanvas APK on a running emulator (or device), start it, and
# pass only if the app presents a first frame with something drawn in it.
#
# "The activity started" proves nothing: a native library that crashes still
# leaves an activity behind. The window backend logs one line the first time
# it presents a frame (OS/Android/UltraCanvasAndroidWindow.cpp, tag
# UltraCanvas), saying whether that frame has content or is one colour
# everywhere. This waits for that line, and fails when the process dies
# first, when the frame is blank, or when the time runs out - and, once the
# frame is there, when an SVG failed to load ("is not a known file format":
# the APK's libvips was built without SVG support), and when the display's
# density did not reach the frame: the surface must be exactly the window's
# size in pixels, and the scale the display's density / 160. Run on a
# high-density display (CI runs one at 420 dpi) that is what catches a
# backend drawing at the wrong scale, or a pixel short that the compositor
# then stretches. Then it taps the demo's tree filter field (the demo logs
# where it is) and types a word into it: the backend logs the element the
# first tap landed on, and the demo logs the filter's text, so a touch that
# lands in the wrong place or a key that never reaches the focused field
# fails here. Last, it turns the display to landscape and waits for a frame
# at the new size that again fills the window: the activity is kept across a
# rotation (configChanges in the manifest), so the backend must see the
# window resize in place and rebuild its surface. Then the demo is started
# once more the way the launcher starts it, with its About window, which must
# close on a tap on its OK button and uncover the main window (see
# about_window_check) - once with the display turned on its side while the
# window is open, where the button must still be on the screen, and once
# upright.
#
# Whatever happens it leaves the evidence in OUT_DIR: a screenshot, the whole
# logcat, the crash buffer, and the app's own lines (tags UltraCanvas and
# UltraCanvas-stdio) on their own.
#
# Usage: scripts/android-emulator-smoke.sh APK OUT_DIR [TIMEOUT_SECONDS]
#   adb must be on PATH with exactly one device attached (the CI job's
#   emulator, or `adb -s` exported as ANDROID_SERIAL).
#   TIMEOUT_SECONDS defaults to 240: the first launch after an install
#   unpacks the APK's assets (about 53 MB for the demo) before any frame.
set -euo pipefail

apk="${1:?usage: android-emulator-smoke.sh APK OUT_DIR [TIMEOUT_SECONDS]}"
out="${2:?usage: android-emulator-smoke.sh APK OUT_DIR [TIMEOUT_SECONDS]}"
timeout="${3:-240}"
package="org.ultraos.ultracanvas.demo"
activity="org.ultraos.ultracanvas.UltraCanvasActivity"
mkdir -p "$out"

collect() {
    adb exec-out screencap -p > "$out/screenshot.png" || true
    adb logcat -d -v time > "$out/logcat.txt" || true
    adb logcat -d -b crash -v time > "$out/logcat-crash.txt" || true
    adb logcat -d -v time -s UltraCanvas:V UltraCanvas-stdio:V > "$out/logcat-ultracanvas.txt" || true
}
trap collect EXIT

# The About window: the demo's second window, modal, shown over its main
# window when the app is started without arguments. Both cover the activity's
# one surface, so the backend keeps a stack of them and the top one has the
# screen - its frames are the ones presented and the taps are its - and says
# so in logcat each time the screen changes hands ("phone screen: window
# '...'"). The demo logs where the About window's OK button is; a tap there
# must land on that button, close the window and give the screen back to the
# main window, which then presents its own first frame. Before there was a
# stack the About window was drawn, every tap went to the main window beneath
# it, and those were thrown away because the About window is modal: the demo
# could not be used on a phone at all. On a display so small that the button
# is below its edge, the back button closes the window instead - the same
# close request, to the same window on top.
# about_window_check ROTATION NAME: the About window with the display at
# ROTATION (0 upright; 1 on its side, turned once the window is up); NAME
# goes into the lines and the screenshots.
about_window_check() {
    local rotation="$1" name="$2"
    local ok="" first="" scale="" window="" screens=0 frames=0 now_screens=0 now_frames=0
    local bx="" by="" bw="" bh="" tx="" ty="" bottom="" right="" how="" tap="" last="" turned="" waited

    # Started upright, as the launcher shows it. For the pass on its side the
    # display is turned once the About window is up, as a person turns the
    # phone: both windows on the surface are resized in place, and the one on
    # top presents the turned frame. (Started with the display already set on
    # its side, the demo came up on its side at 160 dpi and stayed upright at
    # 420 dpi: a phone's launcher is upright whatever user_rotation says.)
    adb shell settings put system user_rotation 0
    adb shell am force-stop "$package"
    sleep 3   # the display is upright again before the app measures it
    adb logcat -c
    adb shell am start -W -n "$package/$activity"
    for ((waited = 0; waited < 90; waited += 2)); do
        ok="$(adb logcat -d -s UltraCanvas:V | grep 'Demo: About OK button at' | tail -n 1 || true)"
        first="$(adb logcat -d -s UltraCanvas:V | grep -E '(first|resized) frame presented' | tail -n 1 || true)"
        [ -n "$ok" ] && [ -n "$first" ] && break
        if [ "$waited" -ge 10 ] && [ -z "$(adb shell pidof "$package" | tr -d '\r')" ]; then
            echo "::error::$package died when started with its About window (see logcat-crash.txt)"
            adb logcat -d -b crash | tail -40 || true
            exit 1
        fi
        sleep 2
    done
    if [ -z "$ok" ] || [ -z "$first" ]; then
        echo "::error::started with its About window, the demo did not present it within 90s (frame: ${first:-none}; OK button: ${ok:-not reported})"
        exit 1
    fi
    if [ "$rotation" = 1 ]; then
        sleep 2   # the About window is up before the display turns under it
        adb shell settings put system user_rotation 1
    fi
    # The frame on the screen has the orientation asked for: the first one,
    # or the one after the turn.
    turned=""
    for ((waited = 0; waited < 60; waited += 2)); do
        first="$(adb logcat -d -s UltraCanvas:V | grep -E '(first|resized) frame presented' | tail -n 1 || true)"
        window="$(sed -n 's/.*, window \([0-9]*x[0-9]*\).*/\1/p' <<<"$first")"
        if [ -n "$window" ] && [ "$rotation" = 1 ] && [ "${window%x*}" -gt "${window#*x}" ]; then
            turned=1
        elif [ -n "$window" ] && [ "$rotation" != 1 ] && [ "${window%x*}" -lt "${window#*x}" ]; then
            turned=1
        fi
        [ -n "$turned" ] && break
        if [ -z "$(adb shell pidof "$package" | tr -d '\r')" ]; then
            echo "::error::$package died when the display was turned with its About window open (see logcat-crash.txt)"
            adb logcat -d -b crash | tail -40 || true
            exit 1
        fi
        sleep 2
    done
    if [ -z "$turned" ]; then
        echo "::error::the About window is ${window:-unknown} 60s after the display was set $name: with two windows on the surface the turn was not seen as a resize"
        exit 1
    fi
    sleep 3   # the screenshot shows the About window, settled
    adb exec-out screencap -p > "$out/screenshot-about-$name.png" || true
    # Settled: the button's place in the frame that is on the screen now.
    ok="$(adb logcat -d -s UltraCanvas:V | grep 'Demo: About OK button at' | tail -n 1 || true)"
    first="$(adb logcat -d -s UltraCanvas:V | grep -E '(first|resized) frame presented' | tail -n 1 || true)"

    # The screen went to the main window when it was shown and to the About
    # window after it; only the About window, on top, has presented a frame.
    screens="$(adb logcat -d -s UltraCanvas:V | grep -c 'phone screen: window' || true)"
    frames="$(adb logcat -d -s UltraCanvas:V | grep -c 'first frame presented' || true)"
    if [ "${screens:-0}" -lt 2 ]; then
        echo "::error::with the About window open the screen changed hands ${screens:-0} time(s): the main window and then the About window were expected"
        adb logcat -d -s UltraCanvas:V | grep 'phone screen: window' || true
        exit 1
    fi

    scale="$(sed -n 's/.*, scale \([0-9.]*\).*/\1/p' <<<"$first")"
    window="$(sed -n 's/.*, window \([0-9]*x[0-9]*\).*/\1/p' <<<"$first")"
    read -r bx by bw bh < <(sed -n 's/.*Demo: About OK button at \(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) \([0-9]*\)x\([0-9]*\).*/\1 \2 \3 \4/p' <<<"$ok") || true
    if [ -z "$scale" ] || [ -z "$window" ] || [ -z "$bh" ]; then
        echo "::error::could not read the About window's frame or its OK button's place (frame: $first; button: $ok)"
        exit 1
    fi
    read -r tx ty < <(awk -v x="$bx" -v y="$by" -v w="$bw" -v h="$bh" -v s="$scale" \
        'BEGIN { printf "%d %d\n", (x + w / 2) * s, (y + h / 2) * s }')
    # The whole button, not only its middle: the window scrolls its text and
    # keeps the button in view, however small the screen.
    read -r bottom right < <(awk -v x="$bx" -v y="$by" -v w="$bw" -v h="$bh" -v s="$scale" \
        'BEGIN { printf "%d %d\n", (y + h) * s, (x + w) * s }')
    if [ "$bx" -ge 0 ] && [ "$by" -ge 0 ] && [ "$right" -le "${window%x*}" ] && [ "$bottom" -le "${window#*x}" ]; then
        adb shell input tap "$tx" "$ty"
        how="a tap on OK at $tx,$ty px ($name)"
        for ((waited = 0; waited < 20; waited += 1)); do
            tap="$(adb logcat -d -s UltraCanvas:V | grep -m1 'first tap:' || true)"
            [ -n "$tap" ] && break
            sleep 1
        done
        if [ -z "$tap" ]; then
            echo "::error::a tap at $tx,$ty px (the About window's OK button) never reached the app"
            exit 1
        fi
        echo "android-emulator-smoke: ${tap#*: }"
        if ! grep -q "element 'OkButton'" <<<"$tap"; then
            echo "::error::the tap at $tx,$ty px went to the window under the About window, or beside its OK button: ${tap#*: }"
            exit 1
        fi
    else
        echo "::error::the About window's OK button is not wholly on the screen ($name): at $bx,$by ${bw}x${bh} x $scale in the ${window} window"
        exit 1
    fi

    # The About window gone, the main window has the screen and presents the
    # first frame of its own.
    for ((waited = 0; waited < 30; waited += 1)); do
        now_screens="$(adb logcat -d -s UltraCanvas:V | grep -c 'phone screen: window' || true)"
        now_frames="$(adb logcat -d -s UltraCanvas:V | grep -c 'first frame presented' || true)"
        [ "${now_screens:-0}" -gt "${screens:-0}" ] && [ "${now_frames:-0}" -gt "${frames:-0}" ] && break
        if [ -z "$(adb shell pidof "$package" | tr -d '\r')" ]; then
            echo "::error::$package died when its About window was closed by $how (see logcat-crash.txt)"
            adb logcat -d -b crash | tail -40 || true
            exit 1
        fi
        sleep 1
    done
    if [ "${now_screens:-0}" -le "${screens:-0}" ]; then
        echo "::error::$how did not close the About window: it still has the screen"
        adb logcat -d -s UltraCanvas:V | grep 'phone screen: window' || true
        exit 1
    fi
    if [ "${now_frames:-0}" -le "${frames:-0}" ]; then
        echo "::error::the About window closed by $how, but the main window beneath presented no frame"
        exit 1
    fi
    last="$(adb logcat -d -s UltraCanvas:V | grep 'first frame presented' | tail -1 || true)"
    if ! grep -q 'with content' <<<"$last"; then
        echo "::error::the main window's frame after the About window closed was blank: ${last#*: }"
        exit 1
    fi
    sleep 2   # the screenshot shows the main window, uncovered
    adb exec-out screencap -p > "$out/screenshot-about-$name-closed.png" || true
    echo "android-emulator-smoke: $how closed the About window; the main window has the screen ($(adb logcat -d -s UltraCanvas:V | grep 'phone screen: window' | tail -1 | sed 's/.*phone screen: //'))"
}

echo "android-emulator-smoke: $(adb shell getprop ro.build.version.release | tr -d '\r') " \
     "(API $(adb shell getprop ro.build.version.sdk | tr -d '\r'), $(adb shell getprop ro.product.cpu.abi | tr -d '\r'))"
adb install -r "$apk"
adb logcat -c
# debugOutput on, to logcat: the framework's own diagnostics in the evidence.
adb shell setprop debug.ultracanvas.log 1
# --no-about: the demo's modal About window would cover the field to tap.
adb shell am start -W -n "$package/$activity" -e ultracanvas.args "--no-about"

started=0
for ((elapsed = 0; elapsed < timeout; elapsed += 2)); do
    line="$(adb logcat -d -s UltraCanvas:V | grep -m1 'first frame presented' || true)"
    if [ -n "$line" ]; then
        echo "android-emulator-smoke: ${line#*: }"
        # Leave it running a moment so the screenshot shows the settled UI.
        sleep 5
        if grep -q 'with content' <<<"$line"; then
            # "first frame presented: 1080x2337, window 1080x2337, scale 2.625, ..."
            frame="$(sed -n 's/.*first frame presented: \([0-9]*x[0-9]*\).*/\1/p' <<<"$line")"
            window="$(sed -n 's/.*, window \([0-9]*x[0-9]*\).*/\1/p' <<<"$line")"
            scale="$(sed -n 's/.*, scale \([0-9.]*\).*/\1/p' <<<"$line")"
            if [ -z "$frame" ] || [ "$frame" != "$window" ]; then
                echo "::error::the frame is ${frame:-?} but the window is ${window:-?}: the compositor stretches every frame to fit"
                exit 1
            fi
            # "Physical density: 420", or "Override density: ..." when set.
            density="$(adb shell wm density | tr -d '\r' | awk -F': ' '/density/ {d = $2} END {print d}')"
            if [ -z "$density" ] || [ -z "$scale" ] ||
               ! awk -v d="$density" -v s="$scale" 'BEGIN { e = d / 160; exit !(s - e < 0.002 && e - s < 0.002) }'; then
                echo "::error::the display is ${density:-?} dpi but the app drew at scale ${scale:-?} (expected density / 160)"
                exit 1
            fi
            echo "android-emulator-smoke: ${density} dpi, scale ${scale}, frame fills the ${window} window"
            # The demo's icons are SVG: one that libvips cannot read means the
            # APK's libvips was built without SVG support (packaging/vcpkg.json).
            svg_failures="$(adb logcat -d -s UltraCanvas:V | grep -c '\.svg.*is not a known file format' || true)"
            if [ "${svg_failures:-0}" -gt 0 ]; then
                echo "::error::$svg_failures SVG load(s) failed: libvips cannot read SVG (see logcat-ultracanvas.txt)"
                adb logcat -d -s UltraCanvas:V | grep -m3 '\.svg.*is not a known file format' || true
                exit 1
            fi
            # Tap and type: the demo logs its tree filter's place in logical
            # px ("Demo: tree filter at 4,40 232x30"); tap its middle in
            # physical px, then type a word and wait for the demo to see it.
            field="$(adb logcat -d -s UltraCanvas:V | grep -m1 'Demo: tree filter at' || true)"
            if [ -z "$field" ]; then
                echo "::error::the demo never said where its tree filter is (no 'Demo: tree filter at' line)"
                exit 1
            fi
            read -r fx fy fw fh < <(sed -n 's/.*Demo: tree filter at \(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) \([0-9]*\)x\([0-9]*\).*/\1 \2 \3 \4/p' <<<"$field")
            read -r tx ty < <(awk -v x="$fx" -v y="$fy" -v w="$fw" -v h="$fh" -v s="$scale" \
                'BEGIN { printf "%d %d\n", (x + w / 2) * s, (y + h / 2) * s }')
            if [ "$tx" -le 0 ] || [ "$ty" -le 0 ] || [ "$tx" -ge "${window%x*}" ] || [ "$ty" -ge "${window#*x}" ]; then
                echo "::error::the tree filter's middle ($tx,$ty px) is outside the ${window} window"
                exit 1
            fi
            adb shell input tap "$tx" "$ty"
            tap=""
            for ((waited = 0; waited < 20; waited += 1)); do
                tap="$(adb logcat -d -s UltraCanvas:V | grep -m1 'first tap:' || true)"
                [ -n "$tap" ] && break
                sleep 1
            done
            if [ -z "$tap" ]; then
                echo "::error::a tap at $tx,$ty px never reached the app"
                exit 1
            fi
            echo "android-emulator-smoke: ${tap#*: }"
            if ! grep -q "element 'CategoryTreeFilter'" <<<"$tap"; then
                echo "::error::the tap at $tx,$ty px (the tree filter's middle) landed elsewhere: ${tap#*: }"
                exit 1
            fi
            sleep 1   # let the field take focus before the keys arrive
            adb shell input text button
            typed=""
            for ((waited = 0; waited < 20; waited += 1)); do
                typed="$(adb logcat -d -s UltraCanvas:V | grep -m1 "Demo: tree filter 'button'" || true)"
                [ -n "$typed" ] && break
                sleep 1
            done
            if [ -z "$typed" ]; then
                echo "::error::typed 'button' into the tree filter, but the demo never saw that text"
                adb logcat -d -s UltraCanvas:V | grep "Demo: tree filter '" | tail -5 || true
                exit 1
            fi
            echo "android-emulator-smoke: typed 'button' into the tree filter"
            sleep 2   # the screenshot shows the filtered tree
            adb exec-out screencap -p > "$out/screenshot-typed.png" || true

            # Rotation in place: turn the display to landscape (auto-rotate off,
            # so nothing turns it back) and wait for a frame at the new size.
            # The keyboard that came up for the field may already have resized
            # the window: only frames logged after the turn count.
            adb exec-out screencap -p > "$out/screenshot-portrait.png" || true
            before="$(adb logcat -d -s UltraCanvas:V | grep -c 'resized frame presented' || true)"
            adb shell settings put system accelerometer_rotation 0
            adb shell settings put system user_rotation 1
            rotated=""
            for ((waited = 0; waited < 60; waited += 2)); do
                rotated="$(adb logcat -d -s UltraCanvas:V | grep 'resized frame presented' |
                           tail -n +"$((${before:-0} + 1))" |
                           awk '{ if (match($0, /presented: [0-9]+x[0-9]+/)) { split(substr($0, RSTART + 11, RLENGTH - 11), d, "x"); if (d[1] + 0 > d[2] + 0) { print; exit } } }' || true)"
                [ -n "$rotated" ] && break
                if [ -z "$(adb shell pidof "$package" | tr -d '\r')" ]; then
                    echo "::error::$package died after the display turned to landscape (see logcat-crash.txt)"
                    adb logcat -d -b crash | tail -40 || true
                    exit 1
                fi
                sleep 2
            done
            if [ -z "$rotated" ]; then
                echo "::error::no landscape frame within 60s of turning the display to landscape - the app kept its ${frame} frame, so the rotation was not seen as a resize"
                exit 1
            fi
            echo "android-emulator-smoke: ${rotated#*: }"
            rframe="$(sed -n 's/.*frame presented: \([0-9]*x[0-9]*\).*/\1/p' <<<"$rotated")"
            rwindow="$(sed -n 's/.*, window \([0-9]*x[0-9]*\).*/\1/p' <<<"$rotated")"
            if [ "$rframe" != "$rwindow" ]; then
                echo "::error::after rotating, the frame is ${rframe:-?} but the window is ${rwindow:-?}"
                exit 1
            fi
            if [ "${rframe%x*}" -le "${rframe#*x}" ]; then
                echo "::error::after turning the display to landscape the frame is ${rframe}, not landscape"
                exit 1
            fi
            if ! grep -q 'with content' <<<"$rotated"; then
                echo "::error::the first frame after rotating was blank"
                exit 1
            fi
            sleep 3   # the landscape screenshot shows the settled UI
            adb exec-out screencap -p > "$out/screenshot-landscape.png" || true
            about_window_check 1 landscape
            about_window_check 0 portrait
            echo "android-emulator-smoke: PASS"
            exit 0
        fi
        echo "::error::the first frame was blank - the app runs but drew nothing"
        exit 1
    fi
    if [ -n "$(adb shell pidof "$package" | tr -d '\r')" ]; then
        started=1
    elif [ "$started" -eq 1 ] || [ "$elapsed" -ge 10 ]; then
        # Gone, or never seen at all after ten seconds: an app that fails to
        # load its library dies before the first look.
        echo "::error::$package is not running and presented no frame (see logcat-crash.txt)"
        adb logcat -d -b crash | tail -40 || true
        adb logcat -d -s UltraCanvas:V AndroidRuntime:E | tail -20 || true
        exit 1
    fi
    sleep 2
done
echo "::error::no frame within ${timeout}s ($( [ "$started" -eq 1 ] && echo 'the process is running' || echo 'the process never started'))"
adb logcat -d -s UltraCanvas:V UltraCanvas-stdio:V | tail -40 || true
exit 1

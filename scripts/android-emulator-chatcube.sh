#!/usr/bin/env bash
# Install ChatCube's APK on a running emulator (or device), make a ChatCube ID
# on a relay, and walk the phone layout's pages - a screenshot of each - and
# pass only if every step shows what it should:
#
#   1. the first frame has content, fills the window to the pixel, at the
#      scale the display's density gives (as android-emulator-smoke.sh);
#   2. sign-up, step 1: the name field; a tap on it brings up the soft
#      keyboard, and the name is typed; Next - and the keyboard goes away: the
#      terms (step 2) have nothing to type. Their box is ticked, Continue; then
#      each house rule (step 3), scrolled up to with a finger where it is below
#      the screen's edge, and Continue - and the keyboard is up again for the
#      e-mail field, which has the focus then;
#   3. sign-up, step 4: the e-mail and phone are typed; Create my ChatCube ID;
#   4. the Chats page (the ID made, signed in on the relay): no chats yet,
#      so in the list's place the hint (No chats yet, Start a chat); its
#      picture opens the Me page, whose back arrow closes it again - the
#      hint back - and no tap has left a tooltip up (ChatCube logs
#      "ChatCube: tooltip shown" when one is), here or later;
#   5. the hint's Start a chat opens New chat, and its back arrow closes it;
#      the pencil opens it again; New group, a group's name typed, Create;
#   6. the group's chat: a tap on the composer brings up the keyboard, and the
#      composer must then be above it - the window is laid out in the part of
#      the screen the keyboard leaves (UltraCanvasAndroidWindow, "THE SOFT
#      KEYBOARD"), with a frame that still fills the window; a message is
#      typed;
#   7. the back key puts the keyboard away, and the composer goes back down;
#   8. a link in a message: an address added to the message, which is sent
#      (the group has no one else in it, so it is not delivered, but its
#      bubble shows, the address drawn as a link); a finger's drag from the
#      link opens nothing, a tap on it opens it (ChatCube logs "ChatCube:
#      link opened <address>" when it hands one to the system) - in the
#      browser, if the image has one, and then ChatCube is brought back to
#      the front and must still be running;
#   9. a finger's double tap on the message's first word: the message is
#      ours but was not sent, so it cannot be changed, and the double tap
#      must start Select text with that word chosen ("ChatCube: selection
#      <words>"), and show no report of why it was not sent (a single tap's).
#      The two taps come from one `monkey -f` script, 80 ms apart: each
#      `input tap` starts a Java program of its own on Android 11, too slow
#      for a double tap's 300 ms. The bar's Done ends Select text.
#
# It taps by what ChatCube logs with the debug log on (ChatCubeWindow::
# LogTestPlaces: "ChatCube: <id> at x,y wxh" in the window's logical px, or
# "ChatCube: <id> hidden"; cc-message-link and cc-message-word are the first
# link's and the first word's part on the line they start on), times the scale, as the demo's smoke test taps its
# tree filter. A control that is not shown in time, a tap that would land
# below the keyboard (it would go to the keyboard), the app dying, or the
# keyboard not coming up fails the run, with a line saying which.
#
# Whatever happens it leaves the evidence in OUT_DIR: the numbered
# screenshots, the whole logcat, the crash buffer, and the app's own lines
# (tags UltraCanvas and UltraCanvas-stdio) on their own.
#
# Usage: scripts/android-emulator-chatcube.sh APK OUT_DIR RELAY_URL [TIMEOUT_SECONDS]
#   RELAY_URL is a ChatCube relay (Server/ChatCubeRelay) the device reaches:
#   on the emulator the host's loopback is 10.0.2.2, so a relay the CI job
#   starts on the runner at 127.0.0.1:18790 is http://10.0.2.2:18790.
#   ChatCube is started with --relay RELAY_URL (kept as its Settings keep it).
#   adb must be on PATH with exactly one device attached.
#   TIMEOUT_SECONDS (default 240) is for the first frame: the first launch
#   after an install unpacks the APK's assets first.
set -euo pipefail

usage="usage: android-emulator-chatcube.sh APK OUT_DIR RELAY_URL [TIMEOUT_SECONDS]"
apk="${1:?$usage}"
out="${2:?$usage}"
relay="${3:?$usage}"
timeout="${4:-240}"
package="org.ultraos.chatcube"
activity="org.ultraos.ultracanvas.UltraCanvasActivity"
mkdir -p "$out"

collect() {
    adb exec-out screencap -p > "$out/screenshot-last.png" || true
    adb logcat -d -v time > "$out/logcat.txt" || true
    adb logcat -d -b crash -v time > "$out/logcat-crash.txt" || true
    adb logcat -d -v time -s UltraCanvas:V UltraCanvas-stdio:V > "$out/logcat-ultracanvas.txt" || true
}
trap collect EXIT

say() { echo "android-emulator-chatcube: $*"; }
fail() {
    echo "::error::$*"
    exit 1
}
applog() { adb logcat -d -s UltraCanvas:V || true; }
alive() { [ -n "$(adb shell pidof "$package" | tr -d '\r')" ]; }
died() {
    adb logcat -d -b crash | tail -40 || true
    adb logcat -d -s UltraCanvas:V AndroidRuntime:E | tail -20 || true
    fail "$package died $1 (see logcat-crash.txt)"
}

# A numbered screenshot, after a moment for the page to settle.
shots=0
shot() {
    shots=$((shots + 1))
    sleep "${2:-2}"
    adb exec-out screencap -p > "$out/$(printf '%02d' "$shots")-$1.png" || true
}

# "x y w h" of a control's last logged place (logical px), or nothing while
# it is hidden or was never logged.
place() {
    local line
    line="$(applog | grep "ChatCube: $1 " | tail -1 || true)"
    case "$line" in
        *" at "*) sed -n 's/.* at \(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) \([0-9]*\)x\([0-9]*\).*/\1 \2 \3 \4/p' <<<"$line" ;;
    esac
}

# wait_shown ID SECONDS [WHAT IT MEANS]
wait_shown() {
    local waited
    for ((waited = 0; waited < $2; waited += 1)); do
        [ -n "$(place "$1")" ] && return 0
        alive || died "while waiting for $1"
        sleep 1
    done
    fail "$1 was not shown within $2s${3:+ - $3}"
}

wait_hidden() {
    local waited
    for ((waited = 0; waited < $2; waited += 1)); do
        [ -z "$(place "$1")" ] && return 0
        alive || died "while waiting for $1 to go"
        sleep 1
    done
    fail "$1 was still shown after $2s${3:+ - $3}"
}

# The soft keyboard's height in px, as the backend last logged it ("keyboard:
# N px", when it changes); 0 before any.
keyboard_px() {
    local px
    px="$(applog | sed -n 's/.*keyboard: \([0-9]*\) px.*/\1/p' | tail -1)"
    echo "${px:-0}"
}

# wait_keyboard up|down SECONDS: sets kb.
kb=0
wait_keyboard() {
    local waited
    for ((waited = 0; waited < $2; waited += 1)); do
        kb="$(keyboard_px)"
        if [ "$1" = up ] && [ "$kb" -gt 0 ]; then return 0; fi
        if [ "$1" = down ] && [ "$kb" -eq 0 ]; then return 0; fi
        alive || died "while waiting for the keyboard to go $1"
        sleep 1
    done
    return 1
}

# middle ID [SECONDS]: sets tx ty - the middle of the control, in physical
# px. It must be in the window and above the keyboard, if one is up: a tap
# there would go to the keyboard. A moment first, so a page that moved has
# logged its place.
tx=0
ty=0
middle() {
    local x y w h k
    wait_shown "$1" "${2:-30}"
    sleep 1.5
    read -r x y w h <<<"$(place "$1")"
    read -r tx ty < <(awk -v x="$x" -v y="$y" -v w="$w" -v h="$h" -v s="$scale" \
        'BEGIN { printf "%d %d\n", (x + w / 2) * s, (y + h / 2) * s }')
    k="$(keyboard_px)"
    if [ "$tx" -le 0 ] || [ "$ty" -le 0 ] || [ "$tx" -ge "$win_w" ] || [ "$ty" -ge "$((win_h - k))" ]; then
        fail "$1's middle ($tx,$ty px) is not in the part of the ${win_w}x${win_h} window above the keyboard (${k} px)"
    fi
}

# tap ID [SECONDS]: a finger's tap on the middle of the control.
tap() {
    middle "$@"
    adb shell input tap "$tx" "$ty"
    say "tapped $1 at $tx,$ty px"
}

# bring_up ID BAR: drags the page up with a finger until ID is above BAR, the
# control at the foot of the screen that stays where it is.
bring_up() {
    local x y w h by bh rest tries from to
    wait_shown "$1" 10
    wait_shown "$2" 10
    for ((tries = 0; tries < 8; tries += 1)); do
        read -r x y w h <<<"$(place "$1")"
        read -r rest by rest bh <<<"$(place "$2")"
        [ "$((y + h + 24))" -lt "$by" ] && return 0
        from="$((win_h * 6 / 10))"
        to="$((win_h * 3 / 10))"
        adb shell input swipe "$((win_w / 3))" "$from" "$((win_w / 3))" "$to" 600
        sleep 1.5
    done
    fail "$1 was still below $2 after $tries swipes: the page did not scroll"
}

# Typed through the keyboard's key events; `input text` takes %s for a space.
type_text() {
    adb shell input text "${1// /%s}"
    sleep 1
}

say "$(adb shell getprop ro.build.version.release | tr -d '\r') " \
    "(API $(adb shell getprop ro.build.version.sdk | tr -d '\r'), $(adb shell getprop ro.product.cpu.abi | tr -d '\r')), relay $relay"
adb install -r "$apk"
adb logcat -c
# debugOutput on, to logcat: ChatCube logs where its controls are with it.
adb shell setprop debug.ultracanvas.log 1
# The emulator has a hardware keyboard; the soft one comes up all the same.
adb shell settings put secure show_ime_with_hard_keyboard 1
adb shell settings put system user_rotation 0
# One command line on the device, so the relay stays one argument of
# ultracanvas.args with --relay.
adb shell "am start -W -n $package/$activity -e ultracanvas.args '--relay $relay'"

# 1. The first frame.
first=""
for ((elapsed = 0; elapsed < timeout; elapsed += 2)); do
    first="$(applog | grep -m1 'first frame presented' || true)"
    [ -n "$first" ] && break
    if ! alive && [ "$elapsed" -ge 10 ]; then
        died "before its first frame"
    fi
    sleep 2
done
[ -n "$first" ] || fail "no frame within ${timeout}s"
say "${first#*: }"
grep -q 'with content' <<<"$first" || fail "the first frame was blank - the app runs but drew nothing"
frame="$(sed -n 's/.*first frame presented: \([0-9]*x[0-9]*\).*/\1/p' <<<"$first")"
window="$(sed -n 's/.*, window \([0-9]*x[0-9]*\).*/\1/p' <<<"$first")"
scale="$(sed -n 's/.*, scale \([0-9.]*\).*/\1/p' <<<"$first")"
if [ -z "$frame" ] || [ "$frame" != "$window" ]; then
    fail "the frame is ${frame:-?} but the window is ${window:-?}: the compositor stretches every frame to fit"
fi
win_w="${window%x*}"
win_h="${window#*x}"
density="$(adb shell wm density | tr -d '\r' | awk -F': ' '/density/ {d = $2} END {print d}')"
if [ -z "$density" ] || [ -z "$scale" ] ||
   ! awk -v d="$density" -v s="$scale" 'BEGIN { e = d / 160; exit !(s - e < 0.002 && e - s < 0.002) }'; then
    fail "the display is ${density:-?} dpi but the app drew at scale ${scale:-?} (expected density / 160)"
fi
say "${density} dpi, scale ${scale}, frame fills the ${window} window"

# 2. Sign-up, step 1: the name alone.
wait_shown cc-signin-name 60 "the sign-up page's first step (ChatCube logs its controls' places with debug.ultracanvas.log 1)"
shot signup-name
tap cc-signin-name
wait_keyboard up 20 || fail "a tap on the name field did not bring up the soft keyboard (no 'keyboard: N px' line)"
say "the keyboard is up: $kb px"
type_text "Android Emulator"
shot signup-name-typed
tap cc-signin-go
# Steps 2 and 3: the terms, and the house rules to tick.
wait_shown cc-terms-accept 20 "Next did not open step 2 (the terms)"
wait_keyboard down 20 || fail "the keyboard stayed up over the terms, where nothing is typed"
shot signup-terms
tap cc-terms-accept
tap cc-terms-next
# (The page's names of the rules: Apps/ChatCube/ui/ChatCubeRules.cpp.)
wait_shown cc-rule-child-abuse-box 20 "Continue did not open step 3 (the house rules), or their names have changed"
shot signup-rules
for rule in child-abuse violence hate drugs-weapons terrorism harassment intimate fraud; do
    bring_up "cc-rule-$rule-box" cc-terms-next
    tap "cc-rule-$rule-box"
done
shot signup-rules-ticked
tap cc-terms-next
wait_shown cc-signin-email 20 "Continue did not open step 4 (the e-mail, phone and how this device signs in): not every rule was ticked?"
# The e-mail field has the focus now, and the keyboard is up for it.
wait_keyboard up 20 || fail "on step 4 the keyboard did not come up, though the e-mail field has the focus"
shot signup-safety
say "the keyboard is up for the e-mail field ($kb px)"

# 3. Step 4: the e-mail and phone, then Create.
tap cc-signin-email
type_text "android@example.org"
tap cc-signin-phone
type_text "+15550100"
shot signup-safety-typed
tap cc-signin-go

# 4. The Chats page, the Me page and back.
wait_shown cc-phone-me 90 "no Chats page after Create my ChatCube ID: the ID was not made on $relay, or ChatCube could not connect to it (see the screenshot and logcat-ultracanvas.txt)"
say "the ChatCube ID was made on $relay: the Chats page is shown"
wait_shown cc-chats-empty 20 "the new ID has no chats, but its Chats page shows no hint in the list's place (No chats yet)"
wait_shown cc-chats-empty-new 5 "the empty Chats page's hint has no Start a chat button"
say "no chats yet: the Chats page shows its hint, with Start a chat"
shot chats 3
tap cc-phone-me
wait_shown cc-me 20 "the picture at the top left did not open the Me page"
shot me
tap cc-page-back
wait_hidden cc-me 20 "the Me page's back arrow did not close it"
wait_shown cc-chats-empty 20 "back from the Me page, the empty Chats page's hint did not come back"
no_tooltip() {
    if applog | grep -q 'ChatCube: tooltip shown'; then
        fail "a tap left a tooltip up ($1; see the screenshots): a finger's press must start no hover tooltip"
    fi
}
no_tooltip "the Chats page's picture, or the Me page's back arrow"

# 5. New chat - from the hint's Start a chat, then from the pencil - and
#    New group.
tap cc-chats-empty-new
wait_shown cc-new-group 20 "the hint's Start a chat did not open New chat"
wait_hidden cc-chats-empty 5 "New chat is open, but the Chats page's hint is still shown"
shot new-chat
tap cc-page-back
wait_hidden cc-new-group 20 "New chat's back arrow did not close it"
tap cc-phone-new
wait_shown cc-new-group 20 "the pencil did not open New chat"
tap cc-new-group
wait_shown cc-group-title 20 "New group did not open the group's form"
tap cc-group-title
type_text "Emulator group"
shot group-form
tap cc-group-create
wait_shown cc-input 30 "Create did not open the group's chat"
say "the group was made: its chat is open"
shot group-chat

# 6. The composer above the keyboard.
tap cc-input
wait_keyboard up 20 || fail "a tap on the composer did not bring up the soft keyboard"
sleep 2   # the window laid out again above it, and the places logged
read -r ix iy iw ih <<<"$(place cc-input)"
kb="$(keyboard_px)"
bottom="$(awk -v y="$iy" -v h="$ih" -v s="$scale" 'BEGIN { printf "%d\n", (y + h) * s }')"
if [ "$bottom" -gt "$((win_h - kb))" ]; then
    fail "with the keyboard up ($kb px) the composer reaches down to $bottom px, under the keyboard's top at $((win_h - kb)) px of $win_h"
fi
say "with the keyboard up ($kb px) the composer ends at $bottom px, above the keyboard's top at $((win_h - kb)) px"
# The frame the keyboard came up with: the buffer still the window's size
# (not stretched), the window laid out in the height above the keyboard.
up="$(applog | grep 'resized frame presented' | grep ", keyboard $kb px" | tail -1 || true)"
[ -n "$up" ] || fail "no frame was presented laid out above the $kb px keyboard (no 'resized frame presented: ..., keyboard $kb px' line)"
say "${up#*: }"
upframe="$(sed -n 's/.*frame presented: \([0-9]*x[0-9]*\).*/\1/p' <<<"$up")"
[ "$upframe" = "$window" ] || fail "with the keyboard up the frame is $upframe, not the window's $window: the compositor stretches it"
laidout="$(sed -n 's/.*laid out in [0-9]*x\([0-9]*\).*/\1/p' <<<"$up")"
if [ -z "$laidout" ] || [ "$((win_h - kb - laidout))" -gt 2 ] || [ "$((laidout - win_h + kb))" -gt 2 ]; then
    fail "with the keyboard up the window was laid out ${laidout:-?} px high, not the $((win_h - kb)) px above it"
fi
type_text "Hello from the emulator"
shot composer-keyboard
alive || died "after typing in the composer"

# 7. The keyboard away: the composer back at the bottom.
adb shell input keyevent KEYCODE_BACK
wait_keyboard down 20 || fail "the back key did not put the keyboard away (the last 'keyboard:' line says $kb px)"
sleep 2
read -r dx dy dw dh <<<"$(place cc-input)"
[ -n "$dy" ] || fail "the composer was hidden after the keyboard went (the back key closed the chat?)"
if [ "$dy" -le "$iy" ]; then
    fail "the keyboard went, but the composer stayed at y $dy (it was at $iy above the keyboard): the window was not laid out to its whole height again"
fi
say "the keyboard went; the composer is back down at y $dy (logical px)"
shot composer-no-keyboard
alive || died "after the keyboard went"

# 8. A link in a message: the message sent with an address, a finger's drag
#    from the link (nothing opens), a tap on it (it opens).
link="https://example.org/emulator"
tap cc-input
wait_keyboard up 20 || fail "a tap on the composer did not bring the soft keyboard up again"
adb shell input keyevent KEYCODE_MOVE_END
type_text " $link"
tap cc-send
wait_shown cc-message-link 30 "the message with $link was sent, but no link was drawn in its bubble (FindLinks, MessageBubbleDelegate::LinkRect)"
say "the message is in the chat, its address drawn as a link"
# The keyboard away, if Send left it up: the whole chat to tap in.
if [ "$(keyboard_px)" -gt 0 ]; then
    adb shell input keyevent KEYCODE_BACK
    wait_keyboard down 20 || fail "the back key did not put the keyboard away after the message was sent"
fi
shot link-sent
opened() { applog | grep -c "ChatCube: link opened $link" || true; }
middle cc-message-link
adb shell input swipe "$tx" "$ty" "$tx" "$((ty + win_h / 6))" 400
say "dragged a finger from cc-message-link at $tx,$ty px down by $((win_h / 6)) px"
sleep 2
alive || died "after a finger's drag from a link"
[ "$(opened)" -eq 0 ] || fail "a finger's drag from the link opened it: only a tap opens a link"
tap cc-message-link
for ((waited = 0; waited < 10; waited += 1)); do
    [ "$(opened)" -gt 0 ] && break
    sleep 1
done
[ "$(opened)" -gt 0 ] || fail "a tap on the link did not open it (no 'ChatCube: link opened $link' line)"
[ "$(opened)" -eq 1 ] || fail "one tap on the link opened it $(opened) times"
sleep 3
shot link-opened 0
front() { adb shell dumpsys window | grep -m1 mCurrentFocus | tr -d '\r' || true; }
if applog | grep -q "no app opens $link"; then
    say "the tap opened the link: ChatCube handed it to the system, which has no app for it on this image"
else
    say "the tap opened the link; in front now: $(front | sed 's/.*mCurrentFocus=//')"
fi
# Back to ChatCube, wherever the address went.
if ! front | grep -q "$package"; then
    adb shell am start -n "$package/$activity" >/dev/null
    for ((waited = 0; waited < 20; waited += 1)); do
        front | grep -q "$package" && break
        alive || died "after the link opened in another app"
        sleep 1
    done
    front | grep -q "$package" || fail "ChatCube did not come back to the front after the link opened ($(front))"
    say "ChatCube is back in front"
fi
sleep 2
alive || died "back from the link"
shot back-from-link

# 9. A finger's double tap on words that cannot be changed: Select text with
#    the word under it chosen, and no report of why the message was not sent.
selection() { applog | sed -n 's/.*ChatCube: selection //p' | tail -1; }
reports() { applog | grep -c "ChatCube: send failure report shown" || true; }
reports_before="$(reports)"
middle cc-message-word
printf 'type= raw events\ncount= 3\nspeed= 1.0\nstart data >>\nTap(%d, %d)\nUserWait(80)\nTap(%d, %d)\n' \
    "$tx" "$ty" "$tx" "$ty" > "$out/double-tap.monkey"
adb push "$out/double-tap.monkey" /data/local/tmp/cc-double-tap.monkey >/dev/null
adb shell monkey -f /data/local/tmp/cc-double-tap.monkey 1 > "$out/monkey.txt" 2>&1 || true
say "double-tapped cc-message-word at $tx,$ty px (monkey -f, 80 ms apart)"
wait_shown cc-select-bar 10 "a finger's double tap on the words of a message that was not sent did not start Select text (see monkey.txt)"
sleep 1   # past the time a single tap's report waits
selected="$(selection)"
[ "$selected" = "Hello" ] || fail "the double tap started Select text, but with '${selected:-?}' chosen, not the word under the finger, Hello"
[ "$(reports)" -eq "$reports_before" ] || fail "the double tap also showed the report of why the message was not sent (a single tap's)"
say "a double tap started Select text with 'Hello' chosen, and showed no report"
shot select-word
alive || died "after a double tap"
tap cc-select-done
wait_hidden cc-select-bar 10 "the Select text bar's Done did not end it"
[ "$(selection)" = "none" ] || fail "Select text ended, but '$(selection)' is still selected"
wait_shown cc-input 10 "Select text ended, but the composer did not come back"
say "Done ended Select text: nothing selected, the composer back"

no_tooltip "one of the taps after the Me page"
say "no tap left a tooltip up"
say "PASS"

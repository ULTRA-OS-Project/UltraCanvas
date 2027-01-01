#!/bin/bash
# Apps/ChatCube/tools/screenshot.sh
# Screenshots of ChatCube as a person sees it, with no display attached:
# a relay and a second identity ("Bob", chatcube-peer in echo mode) on this
# machine, ChatCube under Xvfb driven through XTest (tools/xinput.c) -
# sign in as Alice, add Bob, exchange two messages - and a picture of each
# stage. For checking a change to the window by eye, and for the docs.
#
#   Apps/ChatCube/tools/screenshot.sh [--dark] [--build <dir>] [--out <dir>] [--keep]
#
#   --dark        the dark look (ChatCube --dark); light otherwise
#   --build <dir> the build directory with ChatCube and chatcube-peer (build)
#   --out <dir>   where the pictures go (<build>/chatcube-screenshots/<look>)
#   --keep        leave the relay, Bob and the data folders running and in
#                 place afterwards (to drive the app further by hand)
#
# Writes signin.png, terms.png and rules.png (the terms, and the house rules
# all ticked), empty.png (signed in, no conversation open),
# chat.png (the conversation with Bob), message-menu.png (a message of ours
# right-clicked: Reply, Edit, Copy text, Delete), reply-bar.png (Bob's
# message answered: the bar over the field), reply.png (the reply sent, the
# quote in its bubble), edit.png
# (our message double-clicked: the Edit message bar), edited.png (the change
# kept, "edited" beside the time), search.png (the search field over the
# chat, its matches), menu.png (Bob's chat right-clicked
# in the list), group-menu.png (a group's menu, its Members and Bob's own
# items open), add-messenger.png (the Add messenger button's menu: the
# networks not connected yet, logo and name) and account-window.png (the
# first of them chosen: the window it signs in in), feature-menu.png (the + beside the field: the features
# behind it), screenshot-picker.png and screenshot-staged.png (Screenshot
# in that menu: the screen to choose an area from, then the picture in the
# composer) and profile.png (Edit profile). Needs: a built ChatCube and
# chatcube-peer, the relay's virtual environment
# (Server/ChatCubeRelay/.venv, see Apps/ChatCube/README.md), xvfb-run,
# ImageMagick's `import`, and a C compiler with libX11 and libXtst
# headers for the input helper (built once into <build>/chatcube-xinput).
#
# The clicks are at fixed places in the 1000x680 window ChatCube opens
# (ChatCubeWindow.cpp: Build*): a change to the sign-in card or the sidebar
# moves them, and the pictures then show where the clicks landed.
#
# Version: 0.1.21 - the terms and the house rules on the way to a new ID: terms.png, rules.png
# Version: 0.1.20 - the sign-in card in its two steps (the name, then the rest); the group's menu on its row, the
#                  first one; the messenger's sign-in window closed by a click on its first field and Escape
# Version: 0.1.19 - the group made by ticking Bob in the form's Members (the ID field is under it now)
# Version: 0.1.18 - group-menu.png: Members a row lower (Mute in the chat's menu)
# Version: 0.1.17 - the chat list four rows higher (one row of buttons: Group and Add messenger);
#                  add-messenger.png and account-window.png: that button's menu and the sign-in window
# Version: 0.1.16 - the messages a row higher (the kinds moved into the search row)
# Version: 0.1.15 - feature-menu.png: the + menu; Screenshot is behind the + by default
# Version: 0.1.14 - screenshot-picker.png and screenshot-staged.png: the screenshot button (xinput drag)
# Version: 0.1.13 - the composer clicked at its centre, y 623 (one row high now, y 601 to 646)
# Version: 0.1.12 - the chat list a row lower again (a fifth row: IRC)
# Version: 0.1.11 - the chat list a row lower again (a fourth row: Signal)
# Version: 0.1.10 - the chat list a row lower again (a third row of network buttons: Mattermost, Zulip)
# Version: 0.1.9 - Members a row lower in the group's menu (Group settings... above it)
# Version: 0.1.8 - the chat list a row lower (a second row of network buttons: Telegram, Mastodon)
# Version: 0.1.7 - the messages a row lower (the filter chips over the chat)
# Version: 0.1.6 - message-menu.png, reply.png, edit.png, edited.png and search.png: a message's menu,
#                  a reply, an edit and the search in a chat
# Version: 0.1.5 - no extra click after the menus: Escape reaches a menu's own window now (UltraCanvas 1.23.0
#                  application, 1.9.1 X11 window), so the menus close and the next click lands
# Version: 0.1.4 - the relay in the settings file (Settings > Networks > Relay; the card has no field for it
#                  now), the card's fields where they are now; menu.png and group-menu.png, the chat
#                  list's right-click menu (xinput rclick and move)
# Version: 0.1.3 - the relay offers recovery (an outbox file): profile.png shows the confirmation rows
# Version: 0.1.2 - the card's fields 21 pixels higher ("Recover my ChatCube ID" under the button)
# Version: 0.1.1 - the e-mail and phone on the sign-in card; profile.png, the Edit profile window
# Version: 0.1.0
# Last Modified: 2026-12-30
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
build="$root/build"
out=""
look=light
opt=""
keep=0
while [ $# -gt 0 ]; do
    case "$1" in
        --dark) look=dark; opt="--dark" ;;
        --build) build="$2"; shift ;;
        --out) out="$2"; shift ;;
        --keep) keep=1 ;;
        -h|--help) sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "screenshot.sh: unknown option $1" >&2; exit 2 ;;
    esac
    shift
done
[ -n "$out" ] || out="$build/chatcube-screenshots/$look"

app="$build/ChatCube"
peer="$build/chatcube-peer"
relay="$root/Server/ChatCubeRelay/.venv/bin/chatcube-relay"
for f in "$app" "$peer" "$relay"; do
    [ -x "$f" ] || { echo "screenshot.sh: $f is missing (build ChatCube and chatcube-peer, make the relay's .venv)" >&2; exit 1; }
done
for t in xvfb-run import cc; do
    command -v "$t" >/dev/null || { echo "screenshot.sh: $t is not installed" >&2; exit 1; }
done

# The input helper, built once.
xinput="$build/chatcube-xinput"
if [ ! -x "$xinput" ] || [ "$root/Apps/ChatCube/tools/xinput.c" -nt "$xinput" ]; then
    cc -O1 -o "$xinput" "$root/Apps/ChatCube/tools/xinput.c" -lX11 -lXtst
fi

mkdir -p "$out"
work="$out/work"
rm -rf "$work"
mkdir -p "$work/home" "$work/bob"
port=18790
pids=()
cleanup() {
    [ "$keep" = 1 ] && { echo "screenshot.sh: left running: relay on 127.0.0.1:$port, Bob (pids ${pids[*]})"; return; }
    for p in "${pids[@]}"; do
        kill "$p" 2>/dev/null || true
        wait "$p" 2>/dev/null || true
    done
}
trap cleanup EXIT

# A relay of our own - offering recovery, its e-mail and SMS to an outbox
# file, so Edit profile shows the confirmation rows, and letting an ID chat
# whose address nobody confirmed - and Bob, who answers everything.
CHATCUBE_RELAY_PORT=$port CHATCUBE_RELAY_DB="$work/relay.sqlite3" CHATCUBE_RELAY_OUTBOX="$work/outbox.jsonl" \
CHATCUBE_RELAY_REQUIRE_EMAIL=0 \
CHATCUBE_RELAY_RECOVERY_KEY="$(head -c 32 /dev/urandom | base64)" "$relay" > "$work/relay.log" 2>&1 &
pids+=($!)
for _ in $(seq 1 50); do
    curl -fsS "http://127.0.0.1:$port/healthz" >/dev/null 2>&1 && break
    sleep 0.2
done
curl -fsS "http://127.0.0.1:$port/healthz" >/dev/null 2>&1 ||
    { echo "screenshot.sh: the relay did not come up on 127.0.0.1:$port (see $work/relay.log)" >&2; exit 1; }
bob=$("$peer" --relay "http://127.0.0.1:$port" --data "$work/bob" --name "Bob Smith" --create --print-id \
      2>"$work/bob-create.log" | tail -1 || true)
[ ${#bob} = 32 ] || { echo "screenshot.sh: could not make Bob (see $work/relay.log)" >&2; exit 1; }
"$peer" --data "$work/bob" --relay "http://127.0.0.1:$port" --echo 600 > "$work/bob.log" 2>&1 &
pids+=($!)

# The relay ChatCube signs in through: a setting (Networks > Relay), so it
# goes into the settings file before ChatCube starts.
mkdir -p "$work/home/.config/UltraCanvas/ChatCube"
printf '{"networks": {"relay": "http://127.0.0.1:%s"}}\n' "$port" > "$work/home/.config/UltraCanvas/ChatCube/settings.json"

# ChatCube under Xvfb, driven like a person: the window is 1000x680 at the
# screen's origin.
export APP="$app" OPT="$opt" XINPUT="$xinput" OUT="$out" WORK="$work" BOB="$bob" PORT="$port"
xvfb-run -a -s "-screen 0 1200x850x24" bash -c '
    set -e
    HOME="$WORK/home" XDG_DATA_HOME="$WORK/home/.local/share" XDG_CONFIG_HOME="$WORK/home/.config" \
        "$APP" $OPT > "$WORK/chatcube.log" 2>&1 &
    app=$!
    sleep 5
    import -window root "$OUT/signin.png"
    # A new ID, in four steps: the name and Enter (Next); the terms, their box
    # and Continue; the house rules, each ticked by a click on its card (two
    # columns of four), and Continue; the e-mail, the phone and the button.
    "$XINPUT" click 499 341 type "Alice Park" key Return sleep 1200 click 300 433 sleep 400
    import -window root "$OUT/terms.png"
    "$XINPUT" click 864 649 sleep 1000
    for y in 208 294 380 467; do "$XINPUT" click 250 $y sleep 150 click 700 $y sleep 150; done
    import -window root "$OUT/rules.png"
    "$XINPUT" click 864 649 sleep 1200
    "$XINPUT" click 499 296 type "alice@example.org" \
        click 499 338 type "+49 151 2345 6789" click 499 471 sleep 4000
    import -window root "$OUT/empty.png"
    # The sidebar: the add-a-contact pill, then the first conversation row,
    # then the composer at the bottom of the window (one row high while
    # empty: y 601 to 646, clicked at its centre).
    "$XINPUT" click 120 69 type "$BOB" key Return sleep 3000
    "$XINPUT" click 160 167 sleep 1500
    "$XINPUT" click 600 623 type "Hi Bob, is the new look on your side too?" key Return sleep 3500
    "$XINPUT" type "It has avatars and a dark theme now." key Return sleep 3500
    import -window root "$OUT/chat.png"
    # A message of ours right-clicked: its menu (Escape closes it).
    "$XINPUT" rclick 800 160 sleep 1200
    import -window root "$OUT/message-menu.png"
    "$XINPUT" key Escape sleep 600
    # The first answer from Bob replied to: Reply in its menu, the bar over the
    # field, then the reply with its quote.
    "$XINPUT" rclick 500 214 sleep 1200 click 540 233 sleep 800 type "Yes, it looks great here."
    import -window root "$OUT/reply-bar.png"
    "$XINPUT" key Return sleep 3500
    import -window root "$OUT/reply.png"
    # Our second message double-clicked: its words back in the field to change.
    "$XINPUT" click 850 268 click 850 268 sleep 900
    import -window root "$OUT/edit.png"
    "$XINPUT" type " Really." key Return sleep 2500
    import -window root "$OUT/edited.png"
    # The search field over the chat; the x shows the whole chat again.
    "$XINPUT" click 630 77 type "avatars" sleep 2000
    import -window root "$OUT/search.png"
    "$XINPUT" click 967 77 sleep 1500
    # The chat with Bob right-clicked in the list: its menu (Escape closes it).
    "$XINPUT" rclick 160 161 sleep 1200
    import -window root "$OUT/menu.png"
    "$XINPUT" key Escape sleep 600
    # A group with Bob (the Group button, its name and members, Enter), then
    # its menu - it is the first row, above Bob - with Members and the items
    # for Bob open by hovering.
    "$XINPUT" click 57 111 sleep 800 click 158 151 type "ULTRA OS questions" \
        click 28 209 sleep 300 click 158 248 key Return sleep 3000
    "$XINPUT" rclick 160 161 sleep 1200 move 230 301 sleep 1200 move 420 301 move 470 329 sleep 1200
    import -window root "$OUT/group-menu.png"
    "$XINPUT" key Escape sleep 300 key Escape sleep 300 key Escape sleep 600
    # Add messenger: its menu (the networks not connected yet), then the first
    # of them - the window it signs in in, over the main one (Escape, with a
    # field of it clicked, closes it).
    "$XINPUT" click 230 111 sleep 1200
    import -window root "$OUT/add-messenger.png"
    "$XINPUT" click 200 148 sleep 2000
    import -window root "$OUT/account-window.png"
    "$XINPUT" click 499 272 key Escape sleep 800
    # The + beside the field: its menu (feature-menu.png); Screenshot in it
    # (behind the + by default): ChatCube hides, the frozen
    # screen to choose from (screenshot-picker.png), an area dragged, and the
    # picture waiting in the composer (screenshot-staged.png).
    "$XINPUT" click 357 623 sleep 1000
    import -window root "$OUT/feature-menu.png"
    "$XINPUT" click 420 530 sleep 2000
    import -window root "$OUT/screenshot-picker.png"
    "$XINPUT" drag 120 90 620 430 sleep 2000
    import -window root "$OUT/screenshot-staged.png"
    # The person button beside the ID: the Edit profile window.
    "$XINPUT" click 292 25 sleep 2500
    import -window root "$OUT/profile.png"
    kill $app
    sleep 1
'
echo "screenshot.sh: $out/signin.png, terms.png, rules.png, empty.png, chat.png, message-menu.png, reply-bar.png, reply.png, edit.png, edited.png, search.png, menu.png, group-menu.png, add-messenger.png, account-window.png, feature-menu.png, screenshot-picker.png, screenshot-staged.png, profile.png (logs in $work)"

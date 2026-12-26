#!/usr/bin/env bash
# .claude/hooks/session-start.sh
# SessionStart hook: give a cloud session the packages CI builds and tests
# with that the session's image does not carry.
#
# Why this exists. The Claude Code cloud image is a general Ubuntu 24.04 with
# the core graphics stack, but without most of what .github/workflows/build.yml
# installs on its Linux rows. CMake leaves a missing optional library out
# without a word, so a cloud session built and tested a different program than
# CI: no libsodium meant UltraCrypt refused every operation and every
# credential-vault test failed here (UltraMail, UltraSocial, AnchorPoint,
# UltraFIBU's store) while passing in CI; no FFmpeg, GStreamer, MuPDF, c-ares,
# libpq or FreeRDP meant VideoFX, the media backends, the PDF plugin, UltraNet's
# resolver, UltraFIBU's multi-user server and UltraWin were not built at all.
# A session then had to tell a real failure from a missing package. This
# installs them before the session starts, so the build and its tests mean the
# same thing here as in CI.
#
# It runs only in the cloud ($CLAUDE_CODE_REMOTE=true): a developer's own
# machine is theirs to set up. It is idempotent - packages already installed
# are skipped without touching apt (a few milliseconds) - and it never blocks
# the session: when an install fails (no network, no root, a name this
# distribution does not know) it installs what it can, says in one line what
# is missing, and exits 0.
#
# PACKAGES mirrors CI's Linux install step with Ubuntu 24.04's names. Where CI
# builds a library from source because Ubuntu 22.04 ships it too old or not at
# all (MuPDF, libopusenc, c-ares), 24.04's package is new enough and is used
# instead. Not mirrored: ccache (a CI build cache), and the services CI starts
# for its live tests - PostgreSQL, Avahi and the IPP printer - whose tests
# skip unless CI's environment asks for them. To add a package, append it.
#
# It also generates a comma-decimal locale, de_DE.UTF-8, as CI does. The tests
# that hold file formats to dot-decimal numbers (HTMLReaderTest,
# HTMLRichImportTest, ModelLocaleDecimalTest, MindMapIOTest, Model3DSTest,
# ModelMS3DTest, DiagramJsonLocaleTest) run under one and skip without it - and
# the image has none (no de_DE, checked 2026-10-15), so here they had never run.
#
# It also looks after the clone's own branch. A cloud clone is shallow, hence
# single-branch: its fetch refspec covers the default branch alone, so a
# branch pushed with `git push -u` never gets its origin/<branch> copy, and
# the two Stop hooks that compare HEAD with that copy - the repository's
# .claude/hooks/check-delivery.sh and the image's own
# ~/.claude/stop-hook-git-check.sh - read every commit on the branch as
# unpushed although the remote held them all (a session was told twice to
# push what it had already pushed). The repository's hook fetches the copy
# itself since 1.4.0; the image's hook is rewritten by the image at every
# turn, so it cannot be patched. The cure is at the root: the fetch refspec is
# widened to every branch, as a full clone has it, so a push keeps the copy
# current for any branch, and the branch the session starts on has its copy
# fetched here - both hooks then see the branch as it is on origin.
#
# Version: 1.10.0 - origin/HEAD named and fetches prune, so a branch GitHub deleted after its
#                   merge no longer reads as unpushed in the image's Stop hook
# Version: 1.9.0 - Python's websockets package (pip, as CI): the loopback server of UltraNet's
#                  WebSocket tests, twelve of which skipped here; libavahi-client-dev, without
#                  which the mDNS plug-in was not built
# Version: 1.8.0 - libc++'s headers unpacked privately for scripts/check_libcxx_syntax.py (the
#                  Windows rows' library); not installed: libc++-dev removes libunwind-dev, and GStreamer with it
# Version: 1.7.0 - xvfb, xauth and xclip, for the window tests CI runs on a virtual display
# Version: 1.6.0 - Tesseract, Leptonica and the English OCR data (the OCR plugin)
# Version: 1.5.0 - the fetch refspec widened to every branch and the session's
#                  branch copy fetched, for the Stop hooks on a shallow clone
# Version: 1.4.0 - openssh-server, for the SSH tunnel tests
# Version: 1.3.0 - the libraries of the MQTT, AMQP, CoAP, SNMP and SSH plug-ins
# Version: 1.2.0 - the de_DE.UTF-8 locale the locale tests need
# Version: 1.1.1 - Hunspell and the en_US dictionary, as CI now installs
# Version: 1.1.0 - every library CI installs, not only libsodium
# Version: 1.0.0
# Last Modified: 2026-12-26
# Author: UltraCanvas Framework
set -u

[ "${CLAUDE_CODE_REMOTE:-}" = "true" ] || exit 0

PACKAGES=(
    # toolchain and the core graphics stack
    cmake pkg-config build-essential
    libcairo2-dev libpango1.0-dev libharfbuzz-dev libvips-dev libglib2.0-dev libfreetype-dev dbus
    libtinyxml2-dev libfmt-dev
    # libheif's plug-ins: the HEVC and AV1 decoders CI installs (HEIC and
    # AVIF open; ImageFormatsTest insists), and the AV1 encoder, which CI's
    # libheif built from source links in - without it this image writes no
    # AVIF, and the store's and UltraSite's picture variants go untested
    libheif-plugin-libde265 libheif-plugin-aomdec libheif-plugin-aomenc
    # Brotli's encoder: UltraSite's .br copies (BuildOptions::precompress),
    # as CI installs libbrotli-dev for JPEG XL
    libbrotli-dev
    libx11-dev libxcursor-dev libxi-dev libgl1-mesa-dev libgtk-3-dev
    # CorelDRAW import, colour management, Unicode, barcodes
    libcdr-dev librevenge-dev zlib1g-dev libboost-dev liblcms2-dev libicu-dev libzbar-dev
    # devices: hot-plug, printing, scanning, remote desktop (UltraWin)
    libudev-dev libcups2-dev libsane-dev freerdp2-dev
    imagemagick libmagickcore-6.q16-7-extra
    # the PDF plugin: MuPDF and the libraries it links
    libmupdf-dev libjbig2dec0-dev libmujs-dev libgumbo-dev libopenjp2-7-dev libjpeg-dev
    libunwind-dev
    # media: GStreamer, FFmpeg (VideoFX), audio codecs
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev
    # GStreamer's playbin and decoders: without them every player opens
    # nothing, and HTMLMediaTest checks only the fallback content
    gstreamer1.0-plugins-base gstreamer1.0-plugins-good
    libavformat-dev libavcodec-dev libavfilter-dev libavutil-dev libswscale-dev
    libflac-dev libvorbis-dev libogg-dev libopus-dev libopusfile-dev libmp3lame-dev libopusenc-dev
    # UltraNet: curl, async DNS
    libcurl4-openssl-dev libpsl-dev libc-ares-dev
    # UltraNet's optional protocol plug-ins: MQTT (paho), AMQP (rabbitmq-c),
    # CoAP (libcoap3), SNMP (net-snmp), SSH (libssh) - as CI installs since
    # 2026-10; without them a change to one of the five compiled nowhere
    libpaho-mqtt-dev librabbitmq-dev libcoap3-dev libsnmp-dev libssh-dev
    # and its mDNS plug-in (ChatCube's people on the local network), which
    # builds on Avahi's client library - the library alone: the Avahi daemon
    # is one of the services not started here, and what needs it skips
    libavahi-client-dev
    # UltraCrypt (credential vaults), UltraDatabase (SQLite, PostgreSQL client)
    libsodium-dev libsqlite3-dev libpq-dev libmariadb-dev
    # an sshd to run the SSH tunnel tests against (a private one, on a high
    # port - see "Start an SSH server for the tunnel tests" in build.yml)
    openssh-server
    # locale-gen, for the comma-decimal locale below
    locales
    # spell checking (no native backend on Linux) and its default dictionary
    libhunspell-dev hunspell-en-us
    # the OCR plugin (Tesseract, Leptonica) and the English data its test reads with
    libtesseract-dev libleptonica-dev tesseract-ocr-eng
    # the window tests CI runs on a virtual display (xvfb-run), and xclip, the
    # other program ClipboardIncrTest copies to and from when it is installed
    xvfb xauth xclip
)

# The comma-decimal locale the locale tests run under.
COMMA_LOCALE="de_DE.UTF-8"
has_comma_locale() {
    locale -a 2>/dev/null | grep -qix -e 'de_DE.utf8' -e 'de_DE.UTF-8'
}

# The packages not installed yet, in one dpkg call.
missing_packages() {
    local installed
    installed=$(dpkg-query -W -f='${Package} ${db:Status-Status}\n' "${PACKAGES[@]}" 2>/dev/null |
                awk '$2 == "installed" { sub(/:.*/, "", $1); print $1 }')
    local p
    for p in "${PACKAGES[@]}"; do
        grep -qxF "$p" <<<"$installed" || echo "$p"
    done
}

# ---- The clone's branch ----------------------------------------------------------

# The clone keeps origin/<branch> current for every branch, as a full clone
# does: the fetch refspec is widened to all heads, so a `git push -u` of a
# branch made in this session updates its copy at once, and the branch the
# session starts on has its copy fetched here (bounded, no prompt) rather
# than on the first `git fetch`. A `git fetch` with no refspec then brings
# every branch of the remote (shallow, a few seconds); the hooks and scripts
# fetch named branches, as before. Nothing is written in a checkout that is
# not a clone of origin, and a branch the remote does not have is left alone.
# A branch GitHub deleted keeps its copy here. After a squash merge GitHub
# deletes the branch, and the session restarts it from main (AGENTS.md, rule
# 2); the copy still names the pre-merge commits, and the image's Stop hook
# counted the branch against it - three commits already on main read as
# "unpushed" (2026-12-26). That hook excludes what origin/HEAD has, but only
# when origin/HEAD exists, and a cloud clone arrives without it; its other
# rescue, asking GitHub, helps only while HEAD is exactly some branch's tip,
# which ends as soon as main gains a commit. So origin/HEAD is named here,
# locally, as the default branch's copy (symbolic-ref with a message, which
# writes the reflog that hook looks for) - every commit main has then counts
# as pushed, whatever a stale copy says. And a fetch prunes from now on, so
# the first `git fetch` after a merge drops the deleted branch's copy.
name_default_branch() {
    local repo="$1" base
    git -C "$repo" config fetch.prune true
    git -C "$repo" symbolic-ref -q refs/remotes/origin/HEAD >/dev/null 2>&1 && return 0
    for base in main master; do
        if git -C "$repo" rev-parse -q --verify "refs/remotes/origin/$base" >/dev/null 2>&1; then
            git -C "$repo" symbolic-ref -m "session-start: origin/HEAD is origin/$base" \
                refs/remotes/origin/HEAD "refs/remotes/origin/$base" 2>/dev/null
            return 0
        fi
    done
}

register_branch_copy() {
    local repo="${CLAUDE_PROJECT_DIR:-.}" branch
    git -C "$repo" rev-parse --is-inside-work-tree >/dev/null 2>&1 || return 0
    git -C "$repo" config --get remote.origin.url >/dev/null 2>&1 || return 0
    git -C "$repo" config --get-all remote.origin.fetch 2>/dev/null | grep -qxF '+refs/heads/*:refs/remotes/origin/*' ||
        git -C "$repo" config --add remote.origin.fetch '+refs/heads/*:refs/remotes/origin/*'
    name_default_branch "$repo"
    branch=$(git -C "$repo" branch --show-current 2>/dev/null)
    [ -n "$branch" ] || return 0
    git -C "$repo" rev-parse -q --verify "refs/remotes/origin/$branch" >/dev/null 2>&1 && return 0
    GIT_TERMINAL_PROMPT=0 timeout 15 git -C "$repo" fetch --quiet --no-tags origin \
        "+refs/heads/$branch:refs/remotes/origin/$branch" >/dev/null 2>&1 || true
}
register_branch_copy

# ---- libc++'s headers, for scripts/check_libcxx_syntax.py ------------------
#
# The Windows rows compile against libc++, and scripts/check_libcxx_syntax.py
# type-checks a change against it here - the one check of the Windows build a
# session can run (AGENTS.md, house rule 2). It needs libc++'s headers, which
# the image lacks. They are NOT installed: on Ubuntu 24.04 libc++-dev needs
# LLVM's libunwind-18-dev, which conflicts with the libunwind-dev that
# libgstreamer1.0-dev needs, so apt removes one for the other and GStreamer's
# pkg-config file stops resolving - the build then leaves the media backends
# out without a word (seen 2026-11-17). The script downloads the two dev
# packages and unpacks them into a private folder instead (no root, no package
# changed). A few seconds the first time; nothing once they are there.
fetch_libcxx_headers() {
    local repo="${CLAUDE_PROJECT_DIR:-.}" script
    script="$repo/scripts/check_libcxx_syntax.py"
    [ -f "$script" ] && command -v clang++ >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1 || return 0
    # Installed already, or unpacked by an earlier start: nothing to do.
    compgen -G "/usr/lib/llvm-*/include/c++/v1/__config" >/dev/null && return 0
    compgen -G "${ULTRACANVAS_LIBCXX_ROOT:-$HOME/.cache/ultracanvas/libcxx}/usr/lib/llvm-*/include/c++/v1/__config" \
        >/dev/null && return 0
    timeout 120 python3 "$script" --fetch-libcxx >>"${TMPDIR:-/tmp}/ultracanvas-session-start.log" 2>&1 ||
        echo "Cloud setup: libc++'s headers could not be fetched (see ${TMPDIR:-/tmp}/ultracanvas-session-start.log);" \
             "scripts/check_libcxx_syntax.py cannot run in this session."
}
fetch_libcxx_headers

# ---- Python's `websockets`, for UltraNet's WebSocket tests -----------------
#
# UltraNetTests starts a loopback WebSocket server in Python for its
# ws_loopback_* and ws_* tests (Tests/UltraNet/test_websocket.cpp), and CI
# installs the package it is written with ("Install python websockets
# package" in build.yml). Without it those tests skip - twelve of them here,
# checked 2026-11-18 - and the receiver thread, the frame handling, the
# pings and the size limit ran nowhere in a cloud session. It is installed
# with pip, as CI does, not from PACKAGES: the server uses the package's
# asyncio API (websockets.asyncio.server, 13.0 and later), and Ubuntu 24.04's
# python3-websockets is 10.4, which imports and then cannot start it. For the
# user, no root: nothing of the system's Python is changed. A few seconds the
# first time; nothing once it imports.
install_python_websockets() {
    command -v python3 >/dev/null 2>&1 || return 0
    python3 -c 'from websockets.asyncio.server import serve' >/dev/null 2>&1 && return 0
    local log="${TMPDIR:-/tmp}/ultracanvas-session-start.log"
    if command -v pip3 >/dev/null 2>&1 &&
       { timeout 120 pip3 install --user --quiet --break-system-packages websockets >>"$log" 2>&1 ||
         timeout 120 pip3 install --user --quiet websockets >>"$log" 2>&1; } &&
       python3 -c 'from websockets.asyncio.server import serve' >/dev/null 2>&1; then
        return 0
    fi
    echo "Cloud setup: Python's websockets package could not be installed (see $log);" \
         "UltraNet's WebSocket tests skip in this session."
}
install_python_websockets

mapfile -t missing < <(missing_packages)
need_locale=0
has_comma_locale || need_locale=1
[ "${#missing[@]}" -eq 0 ] && [ "$need_locale" -eq 0 ] && exit 0

if [ "$(id -u)" -eq 0 ]; then
    as_root=()
elif command -v sudo >/dev/null 2>&1 && sudo -n true 2>/dev/null; then
    as_root=(sudo -n)
else
    if [ "${#missing[@]}" -gt 0 ]; then
        echo "Cloud setup: cannot install ${missing[*]} (not root, no sudo);" \
             "the build leaves out what needs them and those tests skip or fail in this session."
    fi
    [ "$need_locale" -eq 1 ] &&
        echo "Cloud setup: cannot generate $COMMA_LOCALE (not root, no sudo); the locale tests skip."
    exit 0
fi

# apt's output goes to a log, not stdout: stdout of a SessionStart hook is
# added to the session's context.
log="${TMPDIR:-/tmp}/ultracanvas-session-start.log"
export DEBIAN_FRONTEND=noninteractive
apt_install() {
    ${as_root[@]+"${as_root[@]}"} apt-get install -y --no-install-recommends "$@" >>"$log" 2>&1
}
# The image's package lists may be stale or absent; refresh only when the
# first attempt fails, so a warm container does not pay for an update. One
# name apt does not know fails the whole batch, so the last resort installs
# them one at a time and keeps what it can.
if [ "${#missing[@]}" -gt 0 ] && ! apt_install "${missing[@]}"; then
    ${as_root[@]+"${as_root[@]}"} apt-get update >>"$log" 2>&1
    if ! apt_install "${missing[@]}"; then
        for p in "${missing[@]}"; do apt_install "$p" || true; done
    fi
fi

mapfile -t still < <(missing_packages)
if [ "${#still[@]}" -gt 0 ]; then
    echo "Cloud setup: installing ${still[*]} failed (see $log);" \
         "the build leaves out what needs them and those tests skip or fail in this session."
fi

# locale-gen names the locale in /etc/locale.gen and builds it into the
# archive every program reads; a second run finds it there and returns.
if [ "$need_locale" -eq 1 ]; then
    ${as_root[@]+"${as_root[@]}"} locale-gen "$COMMA_LOCALE" >>"$log" 2>&1
    has_comma_locale ||
        echo "Cloud setup: generating $COMMA_LOCALE failed (see $log); the locale tests skip."
fi
exit 0

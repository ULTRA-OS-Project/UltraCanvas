#!/bin/bash
# scripts/build-windows-installer.sh - the UltraCanvas Windows installer
# (Windows/Installer/UltraCanvasSetup.nsi) from the folder package-win.sh
# filled, so the installer and the zip ship the same files - or, with
# --app, the installer of one application on its own
# (Windows/Installer/UltraCanvasAppSetup.nsi) from the folder
# scripts/package-store-app.sh cut out of the suite for it.
#
# Usage:
#   scripts/build-windows-installer.sh <dist dir> <version> <arch> <output.exe>
#   scripts/build-windows-installer.sh --app <App> <app folder> <version> <arch> <output.exe>
#
# --app <App>: <app folder> holds <App>.exe at its top, with everything it
# loads - `scripts/package-store-app.sh <App> --installer` cuts it and calls
# this; <version> is the application's own (x.y or x.y.z, line 1 of its
# changelog). The installer is named, worded and iconed after the desktop
# entry that starts <App> (Apps/*/*.desktop: Name=, Comment=, Icon= - the
# icon is media/appicon/<Icon>.png), and installs per user into
# %LOCALAPPDATA%\Programs\<Name> with one Start-menu entry, an Apps & features
# entry of its own and nothing of the suite's (no UltraDesktop, no shell).
#
# Needs makensis: on the PATH (in the CLANG64 shell `pacman -S
# mingw-w64-clang-x86_64-nsis`; on Linux `apt install nsis` builds the same
# installer), else NSIS for Windows where its installer puts it (Program
# Files) - CLANGARM64 has no NSIS package, and the CI runners carry that one.
# MAKENSIS names another.
#
# Generates, in a temporary folder:
#   - the Start-menu list (the suite): one entry per application, where an
#     application is an executable built for the Windows GUI subsystem - read
#     from its PE header, so a command-line tool (console subsystem) never
#     gets one - less the helpers in NOT_APPLICATIONS below, which have no
#     window of their own to open;
#   - the removal list: every file it installs and every folder, deepest
#     first, so the uninstaller removes exactly those and leaves a folder
#     that still holds something of the user's;
#   - the installer's icon from media/appicon/UltraCanvas.png (with --app,
#     the application's own), when ImageMagick is there to convert it;
#   - the pictures of the desktop layout page (the suite), from the drawings
#     UOS-Settings shows for them (media/images/desktop/layout-*.svg), in the
#     sizes the page has at 100, 150 and 200 %: with rsvg-convert where there
#     is one, else ImageMagick alone. Without either the page has the names.
# Version: 0.3.0 - the desktop layout page's pictures
# Version: 0.2.0 - --app <App>: the installer of one application on its own,
#                  from the folder scripts/package-store-app.sh cut for it
# Version: 0.1.4 - the Start menu lists every program with a desktop entry,
#                  under its name - UltraDesktop and the other console-built
#                  applications included - and GUI programs without one
# Version: 0.1.3 - the folder and the output as absolute paths: makensis reads
#                  a relative one from the .nsi file's folder, not from here
# Version: 0.1.2 - makensis also from Program Files (the CI runners' NSIS)
# Version: 0.1.1 - no Start-menu entry for UltraCanvasShellGuard
# Version: 0.1.0
# Last Modified: 2026-12-30
set -e

APP=""
if [ "${1:-}" = "--app" ]; then
    APP="${2:-}"
    case "$APP" in
        ""|-*|*/*|*\\*|.*) echo "Error: --app needs an executable's name (UltraMail)" >&2; exit 2 ;;
    esac
    shift 2
fi
if [ $# -ne 4 ]; then
    echo "Usage: $0 <dist dir> <version> <arch> <output.exe>" >&2
    echo "       $0 --app <App> <app folder> <version> <arch> <output.exe>" >&2
    exit 2
fi
DIST="$1"
VERSION="$2"
ARCH="$3"
OUTFILE="$4"
SCRIPT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
if [ -n "$APP" ]; then
    NSI="$SCRIPT_DIR/Windows/Installer/UltraCanvasAppSetup.nsi"
else
    NSI="$SCRIPT_DIR/Windows/Installer/UltraCanvasSetup.nsi"
fi

if [ -z "${MAKENSIS:-}" ]; then
    if command -v makensis >/dev/null 2>&1; then
        MAKENSIS=makensis
    else
        for candidate in "/c/Program Files (x86)/NSIS/makensis.exe" "/c/Program Files/NSIS/makensis.exe"; do
            if [ -x "$candidate" ]; then MAKENSIS="$candidate"; break; fi
        done
    fi
fi
if [ -z "${MAKENSIS:-}" ]; then
    echo "Error: makensis not found. Install NSIS: in the CLANG64 shell 'pacman -S mingw-w64-clang-x86_64-nsis'," >&2
    echo "       on Windows the NSIS installer (Program Files), on Linux 'apt install nsis'." >&2
    exit 1
fi
if [ ! -d "$DIST" ] || [ -z "$(ls -A "$DIST")" ]; then
    echo "Error: '$DIST' is not a packaged folder - run package-win.sh first" >&2
    exit 1
fi
if [ -n "$APP" ]; then
    # An application's own version: x.y (Texter) or x.y.z. VIProductVersion
    # takes four numbers, so the file version is padded with zeros.
    if ! [[ "$VERSION" =~ ^[0-9]+\.[0-9]+(\.[0-9]+)?$ ]]; then
        echo "Error: version '$VERSION' is not x.y or x.y.z" >&2
        exit 1
    fi
    FILEVERSION="$VERSION"
    while [ "$(printf '%s' "$FILEVERSION" | tr -cd . | wc -c)" -lt 3 ]; do FILEVERSION="$FILEVERSION.0"; done
    if [ ! -f "$DIST/$APP.exe" ]; then
        echo "Error: '$DIST' has no $APP.exe - cut it with scripts/package-store-app.sh $APP --installer" >&2
        exit 1
    fi
else
    case "$VERSION" in
        [0-9]*.[0-9]*.[0-9]*) ;;
        *) echo "Error: version '$VERSION' is not x.y.z" >&2; exit 1 ;;
    esac
fi

# makensis reads a relative path from the .nsi file's folder
# (Windows/Installer), not from where it was started: both made absolute.
DIST="$(cd "$DIST" && pwd)"
mkdir -p "$(dirname "$OUTFILE")"
OUTFILE="$(cd "$(dirname "$OUTFILE")" && pwd)/$(basename "$OUTFILE")"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
SHORTCUTS="$WORK/shortcuts.nsh"
REMOVE="$WORK/remove.nsh"

# A path as makensis on this host reads it: a Windows path under MSYS2, the
# path itself on Linux.
native_path() {
    if command -v cygpath >/dev/null 2>&1; then cygpath -w "$1"; else echo "$1"; fi
}
# A relative path inside the install folder, as NSIS writes it.
nsis_rel() {
    printf '%s' "$1" | sed 's|^\./||; s|/|\\|g'
}
# The PE header's Subsystem field: 2 = Windows GUI, 3 = console; 0 when the
# file is no PE image. At the same offset in PE32 and PE32+: the optional
# header starts 24 bytes after "PE\0\0", Subsystem 68 bytes into it.
pe_subsystem() {
    local pe
    pe=$(od -An -tu4 -j60 -N4 "$1" 2>/dev/null | tr -d ' ')
    [ -n "$pe" ] || { echo 0; return; }
    [ "$(od -An -c -j"$pe" -N2 "$1" 2>/dev/null | tr -d ' ')" = "PE" ] || { echo 0; return; }
    od -An -tu2 -j$((pe + 92)) -N2 "$1" 2>/dev/null | tr -d ' '
}
# NSIS reads $ as a variable and " ends the string.
nsis_quote() {
    printf '%s' "$1" | sed 's/\$/$$/g; s/"/$\\"/g'
}

# ===== THE APPLICATION (--app) =====
# Named, described and iconed as its desktop entry (Apps/*/*.desktop, which
# the Linux menus read too) - the entry whose Exec= starts <App>. A name that
# is no Windows file name - it names the folder and the Start-menu entry -
# keeps the program's.
lower() { printf '%s' "$1" | tr '[:upper:]' '[:lower:]'; }
# desktop_entry_field PROGRAM KEY: KEY= of the entry that starts PROGRAM.
desktop_entry_field() {
    local entry program
    for entry in "$SCRIPT_DIR"/Apps/*/*.desktop; do
        [ -f "$entry" ] || continue
        program="$(sed -n 's/^Exec=//p' "$entry" | head -n1 | awk '{print $1}')"
        [ "$(lower "$(basename "$program")")" = "$(lower "$1")" ] || continue
        sed -n "s/^$2=//p" "$entry" | head -n1 | tr -d '\r'
        return 0
    done
}
ICON_SRC="$SCRIPT_DIR/media/appicon/UltraCanvas.png"
if [ -n "$APP" ]; then
    PRODUCT="$(desktop_entry_field "$APP" Name)"
    case "$PRODUCT" in ""|*[\\/:*?\"\<\>\|]*) PRODUCT="$APP" ;; esac
    COMMENT="$(desktop_entry_field "$APP" Comment)"
    COMMENT="${COMMENT%.}"   # the welcome page puts its own full stop
    ICON_NAME="$(desktop_entry_field "$APP" Icon)"
    if [ -f "$SCRIPT_DIR/media/appicon/${ICON_NAME:-$APP}.png" ]; then
        ICON_SRC="$SCRIPT_DIR/media/appicon/${ICON_NAME:-$APP}.png"
    fi
    echo "  Application: $PRODUCT $VERSION ($APP.exe), Start menu: $PRODUCT"
fi

# ===== THE START MENU =====
# An application is a program with a desktop entry (Apps/*/*.desktop, which
# the Linux menus read too), named as the entry names it, whatever its
# subsystem. A console companion (<App>.com) is never an entry: the Start menu
# starts the .exe.
# UltraDesktop's entry says NoDisplay - a Linux session starts the desktop -
# but on Windows the Start menu is where one starts it to try it. A GUI
# program with no entry is listed under its own name; a console program with
# none (ultramsg, videofx) is a command-line tool and is not.
# Not applications: UltraCanvasShellGuard is what the sign-in starts when
# UltraDesktop runs instead of Explorer - started from the Start menu it
# would only start UltraDesktop.
if [ -z "$APP" ]; then
    NOT_APPLICATIONS=" UltraCanvasShellGuard "
    ENTRY_NAMES="$WORK/entry-names"
    : > "$ENTRY_NAMES"
    for entry in "$SCRIPT_DIR"/Apps/*/*.desktop; do
        [ -f "$entry" ] || continue
        program="$(sed -n 's/^Exec=//p' "$entry" | head -n1 | awk '{print $1}')"
        title="$(sed -n 's/^Name=//p' "$entry" | head -n1 | tr -d '\r')"
        program="$(basename "$program")"
        [ -n "$program" ] || continue
        # A name that is no Windows file name keeps the program's.
        case "$title" in ""|*[\\/:*?\"\<\>\|]*) title="$program" ;; esac
        printf '%s\t%s\n' "$(printf '%s' "$program" | tr '[:upper:]' '[:lower:]')" "$title" >> "$ENTRY_NAMES"
    done
    : > "$SHORTCUTS"
    COUNT=0
    LISTED=""
    for exe in "$DIST"/*.exe; do
        [ -e "$exe" ] || continue
        name="$(basename "$exe" .exe)"
        case "$NOT_APPLICATIONS" in *" $name "*) continue ;; esac
        lower="$(printf '%s' "$name" | tr '[:upper:]' '[:lower:]')"
        title="$(awk -F'\t' -v p="$lower" '$1 == p { print $2; exit }' "$ENTRY_NAMES")"
        if [ -z "$title" ]; then
            [ "$(pe_subsystem "$exe")" = "2" ] || continue
            title="$name"
        fi
        printf 'CreateShortCut "$SMPROGRAMS\\${PRODUCT}\\%s.lnk" "$INSTDIR\\%s.exe"\n' \
            "$(nsis_quote "$title")" "$(nsis_quote "$name")" >> "$SHORTCUTS"
        COUNT=$((COUNT + 1))
        LISTED="$LISTED${LISTED:+, }$title"
    done
    if [ "$COUNT" -eq 0 ]; then
        echo "Error: no application in '$DIST' - nothing for the Start menu" >&2
        exit 1
    fi
    echo "  Start menu: $COUNT applications ($LISTED)"
fi

# ===== WHAT THE UNINSTALLER REMOVES =====
: > "$REMOVE"
(cd "$DIST" && find . -type f | LC_ALL=C sort) | while IFS= read -r f; do
    printf 'Delete "$INSTDIR\\%s"\n' "$(nsis_quote "$(nsis_rel "$f")")" >> "$REMOVE"
done
# Deepest first, so each folder is empty - of what was installed - by the
# time its turn comes.
(cd "$DIST" && find . -mindepth 1 -type d | awk -F/ '{ print NF "\t" $0 }' | LC_ALL=C sort -rn | cut -f2-) |
while IFS= read -r d; do
    printf 'RMDir "$INSTDIR\\%s"\n' "$(nsis_quote "$(nsis_rel "$d")")" >> "$REMOVE"
done
echo "  Uninstaller: $(grep -c '^Delete' "$REMOVE") files, $(grep -c '^RMDir' "$REMOVE") folders"

# ===== THE ICON =====
ICON_DEFINE=()
MAGICK=""
command -v magick >/dev/null 2>&1 && MAGICK="magick"
[ -z "$MAGICK" ] && command -v convert >/dev/null 2>&1 && MAGICK="convert"
if [ -n "$MAGICK" ] && [ -f "$ICON_SRC" ] &&
   "$MAGICK" "$ICON_SRC" -define icon:auto-resize=256,48,32,16 "$WORK/UltraCanvas.ico" 2>/dev/null; then
    ICON_DEFINE=("-DUC_ICON=$(native_path "$WORK/UltraCanvas.ico")")
else
    echo "  (no ImageMagick: the installer keeps NSIS's own icon)"
fi

# ===== THE DESKTOP LAYOUTS =====
# On the grey of a setup page, which the drawings' rounded corners let through.
LAYOUTS_DEFINE=()
if [ -z "$APP" ]; then
    LAYOUTS="$WORK/layouts"
    mkdir -p "$LAYOUTS"
    draw_layout() {   # <drawing> <width> <height> <bitmap>
        local from="$1"
        if command -v rsvg-convert >/dev/null 2>&1; then
            rsvg-convert -w "$2" -h "$3" "$1" -o "$WORK/layout.png" || return 1
            from="$WORK/layout.png"
        fi
        "$MAGICK" -background '#F0F0F0' "$from" -resize "$2x$3!" -flatten -type TrueColor "BMP3:$4"
    }
    if [ -n "$MAGICK" ]; then
        LAYOUTS_DEFINE=("-DUC_LAYOUTS=$(native_path "$LAYOUTS")")
        for layout in bars dock panel; do
            for size in 135x84 203x127 270x168; do
                if ! draw_layout "$SCRIPT_DIR/media/images/desktop/layout-$layout.svg" \
                        "${size%x*}" "${size#*x}" "$LAYOUTS/$layout-${size%x*}.bmp" 2>"$WORK/layout.log" ||
                   [ ! -s "$LAYOUTS/$layout-${size%x*}.bmp" ]; then
                    LAYOUTS_DEFINE=()
                    sed 's/^/  /' "$WORK/layout.log"
                fi
            done
        done
    fi
    if [ ${#LAYOUTS_DEFINE[@]} -eq 0 ]; then
        echo "  (the desktop layout page has no pictures: ImageMagick is missing or could not draw them)"
    fi
fi

# ===== BUILD =====
DEFINES=("-DUC_VERSION=$VERSION"
         "-DUC_ARCH=$ARCH"
         "-DUC_DIST=$(native_path "$DIST")"
         "-DUC_OUTFILE=$(native_path "$OUTFILE")"
         "-DUC_REMOVE=$(native_path "$REMOVE")"
         "-DUC_LICENSE=$(native_path "$SCRIPT_DIR/LICENSE")")
if [ -n "$APP" ]; then
    DEFINES+=("-DUC_APP=$APP"
              "-DUC_PRODUCT=$(nsis_quote "$PRODUCT")"
              "-DUC_FILEVERSION=$FILEVERSION")
    if [ -n "$COMMENT" ]; then DEFINES+=("-DUC_COMMENT=$(nsis_quote "$COMMENT")"); fi
else
    DEFINES+=("-DUC_SHORTCUTS=$(native_path "$SHORTCUTS")")
fi
"$MAKENSIS" -V2 -INPUTCHARSET UTF8 \
    "${DEFINES[@]}" \
    "${ICON_DEFINE[@]}" \
    "${LAYOUTS_DEFINE[@]}" \
    "$(native_path "$NSI")"
echo "  Installer: $OUTFILE"

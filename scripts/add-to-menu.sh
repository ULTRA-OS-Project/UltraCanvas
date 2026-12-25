#!/bin/sh
# add-to-menu.sh - puts the programs of this portable UltraCanvas package into
# your desktop's application menu, or takes them out again. Unpacking an
# archive cannot do that by itself, and nothing here does it unasked.
#
#   ./add-to-menu.sh            every program of the package, for you alone
#   ./add-to-menu.sh --remove   takes them out again
#
# It writes one desktop entry per program to ~/.local/share/applications
# ($XDG_DATA_HOME/applications), pointing into this folder: run it again after
# moving the folder or unpacking a newer version. An entry whose folder is gone
# hides itself, and the next run deletes it. A program that is in the menu
# already from elsewhere - your distribution, UltraStore - is left as it is.
# Which program opens a file type stays your desktop's choice.
#
# package-linux.sh puts this file at the top of the package, beside the
# programs, and their entries (Apps/*/*.desktop) in share/applications/.
# Version: 1.0.0
# Author: UltraCanvas Framework / ULTRA OS
set -eu

usage() { sed -n '2,/^$/ { /^#/!d; s/^# \{0,1\}//; p; }' "$0" | sed '/^package-linux.sh/,$d'; }

REMOVE=false
case "${1:-}" in
    "")        ;;
    --remove)  REMOVE=true ;;
    -h|--help) usage; exit 0 ;;
    *)         echo "Unknown option: $1 (--help for the options)" >&2; exit 2 ;;
esac

HERE="$(dirname "$(readlink -f "$0")")"
ENTRIES="$HERE/share/applications"
case "${XDG_DATA_HOME:-}" in
    /*) DATA="$XDG_DATA_HOME" ;;
    *)  DATA="${HOME:?HOME is not set}/.local/share" ;;   # a relative one counts as unset
esac
MENU="$DATA/applications"

# Whose entry it is: written into every one made here, read before any is
# replaced or deleted.
OWNER="X-UltraCanvas-Package"
value() { sed -n "s/^$2=//p" "$1" | head -n 1; }

if ! $REMOVE; then
    if [ ! -d "$ENTRIES" ]; then
        echo "Error: $ENTRIES is not there - start this from the unpacked UltraCanvas package" >&2
        exit 1
    fi
    # What an entry's command cannot say plainly in quotes.
    NEWLINE='
'
    case "$HERE" in
        *[\"\$\`\\%]*|*"$NEWLINE"*)
            echo "Error: a menu entry cannot name this folder:" >&2
            echo "  $HERE" >&2
            echo "Move the package to one without \" \$ \` \\ or % in its path, then run this again." >&2
            exit 1 ;;
    esac
fi

changed=false

# Entries made here before: this package's own go with --remove; one whose
# program is gone (the folder moved or deleted) goes either way.
for file in "$MENU"/*.desktop; do
    [ -f "$file" ] || continue
    package="$(value "$file" "$OWNER")"
    [ -n "$package" ] || continue
    if { $REMOVE && [ "$package" = "$HERE" ]; } || [ ! -e "$(value "$file" TryExec)" ]; then
        rm -f "$file"
        changed=true
        $REMOVE && echo "  removed  ${file##*/}"
    fi
done

# elsewhere NAME: the system's applications folder that has the entry, if any.
elsewhere() {
    old_ifs="$IFS"; IFS=:
    for dir in ${XDG_DATA_DIRS:-/usr/local/share:/usr/share}; do
        [ -n "$dir" ] && [ "$dir" != "$DATA" ] && [ -f "$dir/applications/$1" ] && { IFS="$old_ifs"; echo "$dir/applications"; return; }
    done
    IFS="$old_ifs"
}

if ! $REMOVE; then
    mkdir -p "$MENU"
    count=0
    for entry in "$ENTRIES"/*.desktop; do
        [ -f "$entry" ] || continue
        name="${entry##*/}"
        program="$(value "$entry" TryExec)"
        [ -n "$program" ] && [ -x "$HERE/$program" ] || continue
        title="$(value "$entry" Name)"
        other=""
        if [ -e "$MENU/$name" ]; then
            [ -n "$(value "$MENU/$name" "$OWNER")" ] || other="$MENU"
        else
            other="$(elsewhere "$name")"
        fi
        if [ -n "$other" ]; then
            echo "  kept     $title  ($name is in $other already, from elsewhere)"
            continue
        fi
        icon="$HERE/share/media/appicon/$(value "$entry" Icon).png"
        [ -f "$icon" ] || icon=""
        # The program, wherever the entry's commands name it, by its full path
        # in quotes; inside the quotes of `sh -c "..."` they are escaped. A
        # backslash is doubled in the file (the entry format's own escaping).
        HERE="$HERE" PROGRAM="$program" ICON="$icon" OWNER="$OWNER" awk '
            BEGIN {
                program = ENVIRON["PROGRAM"]; path = ENVIRON["HERE"] "/" program
                bs = sprintf("%c", 92); q = sprintf("%c", 34)
                inner = " " bs bs q path bs bs q " "
            }
            /^#/ || /^[ \t]*$/ { next }
            /^\[/ {
                print (started++ ? "\n" : "") $0
                if ($0 == "[Desktop Entry]") {
                    print "TryExec=" path
                    if (ENVIRON["ICON"] != "") print "Icon=" ENVIRON["ICON"]
                    print ENVIRON["OWNER"] "=" ENVIRON["HERE"]
                }
                next
            }
            /^TryExec=/ { next }
            /^Icon=/ && ENVIRON["ICON"] != "" { next }
            /^Exec=/ {
                command = substr($0, 6)
                rest = substr(command, length(program) + 1)
                if (index(command, program) == 1 && (rest == "" || substr(rest, 1, 1) == " ")) {
                    print "Exec=" q path q rest
                    next
                }
                out = ""
                while ((at = index(command, " " program " ")) > 0) {
                    out = out substr(command, 1, at - 1) inner
                    command = substr(command, at + length(program) + 2)
                }
                print "Exec=" out command
                next
            }
            { print }
        ' "$entry" > "$MENU/$name.new"
        mv -f "$MENU/$name.new" "$MENU/$name"
        changed=true
        count=$((count + 1))
        [ "$(value "$entry" NoDisplay)" = "true" ] || echo "  added    $title"
    done
    [ "$count" -gt 0 ] || { echo "Nothing was added to the menu."; exit 0; }
fi

# The list of which program opens what, for the desktops that read it (GNOME,
# Xfce); the menu itself needs nothing.
if $changed && command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database -q "$MENU" || true
fi

if $REMOVE; then
    $changed && echo "The package's programs are out of the menu." || echo "None of this package's programs was in the menu."
else
    echo "The programs are in your application menu. To take them out: \"$HERE/add-to-menu.sh\" --remove"
fi

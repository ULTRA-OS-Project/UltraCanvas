#!/bin/bash
# Lays a finished UltraCanvas build out as the files of its .deb packages.
#
#   stage-packages.sh <source tree> <build tree> <output folder>
#
# Writes <output folder>/<package>/... for every package of programs.txt, and
# for ultracanvas (libraries, plug-ins) and ultracanvas-data (media, Docs).
# debian/rules calls it with debian/ as the output folder; run by hand it
# shows what the packages would hold without building one.
#
# Where things go. The programs find their media at <own folder>/../share,
# their plug-ins at <own folder>/Plugins and each other beside themselves, so
# they stay together in one private tree and only links leave it:
#
#   /usr/lib/ultraos/bin/<program>       /usr/bin/<program> links here
#   /usr/lib/ultraos/bin/Plugins/...     UltraNet and UltraIM plug-ins
#   /usr/lib/ultraos/lib/*.so            libUltraCanvas.so and its own
#   /usr/lib/ultraos/share               links to /usr/share/ultraos
#   /usr/share/ultraos/{media,Docs,DemoApp}
#   /usr/share/applications, /usr/share/icons, /usr/share/mime
#   /usr/share/polkit-1/actions          UltraDrivers' password question
set -euo pipefail

if [ $# -ne 3 ]; then
    sed -n '2,24s/^# \{0,1\}//p' "$0"
    exit 2
fi
source_tree=$(cd "$1" && pwd)
build_tree=$(cd "$2" && pwd)
mkdir -p "$3"
output=$(cd "$3" && pwd)
here=$(cd "$(dirname "$0")" && pwd)

prefix=usr/lib/ultraos
fail() { echo "stage-packages.sh: $*" >&2; exit 1; }
for tool in patchelf python3; do
    command -v "$tool" >/dev/null || fail "$tool is not installed"
done

is_elf() { [ "$(head -c4 "$1" | tr -d '\0')" = $'\x7fELF' ]; }

# The program in the build tree: most are at its root, some in bin/.
built_program() {
    local candidate
    for candidate in "$build_tree/$1" "$build_tree/bin/$1"; do
        [ -f "$candidate" ] && [ -x "$candidate" ] && { echo "$candidate"; return 0; }
    done
    return 1
}

# --- the programs, their menu entries and their icons -------------------------

# Command lines, which have no place in a menu.
no_menu_entry=" ultramsg "
missing=()
programs=()
while read -r package program; do
    case "$package" in ''|'#'*) continue ;; esac
    if ! built=$(built_program "$program"); then
        missing+=("$program")
        continue
    fi
    programs+=("$program")
    root="$output/$package"
    install -Dm755 "$built" "$root/$prefix/bin/$program"
    patchelf --set-rpath "\$ORIGIN/../lib" "$root/$prefix/bin/$program"
    mkdir -p "$root/usr/bin"
    ln -sfn "../lib/ultraos/bin/$program" "$root/usr/bin/$program"

    entry=$(grep -lxF "TryExec=$program" "$source_tree"/Apps/*/*.desktop | head -n 1 || true)
    if [ -z "$entry" ]; then
        case "$no_menu_entry" in *" $program "*) continue ;; esac
        fail "$program has no menu entry (Apps/<App>/<App>.desktop with TryExec=$program)"
    fi
    install -Dm644 "$entry" "$root/usr/share/applications/$(basename "$entry")"
    icon=$(sed -n 's/^Icon=//p' "$entry" | head -n 1)
    picture="$source_tree/media/appicon/$icon.png"
    [ -f "$picture" ] || fail "$program: no picture for its icon '$icon' ($picture)"
    python3 -I "$here/install-icon.py" "$picture" "$root/usr/share/icons/hicolor" "$icon"
done < "$here/programs.txt"
if [ "${#missing[@]}" -gt 0 ]; then
    fail "not built, or not where a build puts programs: ${missing[*]}"
fi

# A program that another starts by name must be in one of the packages: this
# is package-linux.sh's check for the portable archive.
while IFS= read -r name; do
    case " ${programs[*]} " in *" $name "*) continue ;; esac
    if built_program "$name" >/dev/null; then
        fail "$name is started by a program of the suite, but programs.txt puts it in no package"
    fi
done < <(grep -rhoE '(LaunchProgram|FindProgram)\("[A-Za-z0-9_.-]+"' --include='*.cpp' --include='*.h' \
             "$source_tree/Apps" "$source_tree/UltraCanvas" | sed -E 's/.*\("([^"]+)"/\1/' | sort -u)

# --- the libraries and the plug-ins --------------------------------------------

core="$output/ultracanvas/$prefix"
mkdir -p "$core/lib"
compgen -G "$build_tree/lib/*.so*" >/dev/null || fail "no shared libraries in $build_tree/lib (ULTRACANVAS_BUILD_SHARED=ON?)"
cp -a "$build_tree"/lib/*.so* "$core/lib/"
[ -e "$core/lib/libUltraCanvas.so" ] || fail "libUltraCanvas.so was not built"

compgen -G "$build_tree/Plugins/UltraNet/*.so" >/dev/null || fail "no UltraNet plug-ins in $build_tree/Plugins/UltraNet"
mkdir -p "$core/bin/Plugins/UltraNet"
cp -a "$build_tree"/Plugins/UltraNet/*.so "$core/bin/Plugins/UltraNet/"

# ChatCube's networks travel with it.
messenger="$output/ultraos-apps-internet/$prefix/bin/Plugins/UltraIM"
[ -f "$build_tree/Plugins/UltraIM/ultraim_direct.so" ] || fail "ultraim_direct.so, ChatCube's own network, was not built"
mkdir -p "$messenger"
cp -a "$build_tree"/Plugins/UltraIM/*.so "$messenger/"
if [ -f "$build_tree/Plugins/UltraIM/tdlib/libtdjson.so" ]; then
    mkdir -p "$messenger/tdlib"
    cp -a "$build_tree"/Plugins/UltraIM/tdlib/. "$messenger/tdlib/"
fi

while IFS= read -r -d '' library; do
    is_elf "$library" && patchelf --set-rpath "\$ORIGIN" "$library"
done < <(find "$core/lib" -type f -print0)
while IFS= read -r -d '' library; do
    is_elf "$library" && patchelf --set-rpath "\$ORIGIN/../../../lib" "$library"
done < <(find "$core/bin/Plugins" "$messenger" -maxdepth 2 -name '*.so' -not -path '*/tdlib/*' -type f -print0)

# --- the data ------------------------------------------------------------------

ln -sfn ../../share/ultraos "$core/share"
data="$output/ultracanvas-data/usr/share/ultraos"
mkdir -p "$data/DemoApp"
cp -a "$source_tree/media" "$data/"
cp -a "$source_tree/Docs" "$data/"
cp -a "$source_tree"/Apps/DemoApp/*.cpp "$data/DemoApp/"
# What the project keeps in Docs/ for itself and no program reads.
rm -rf "$data/Docs/Research" "$data/Docs/VideoScripts"
find "$data" -type d -name changelog.d -prune -exec rm -rf {} +
find "$data" -type f -exec chmod 644 {} +
find "$data" -type d -exec chmod 755 {} +
# The script UltraDrivers runs as the administrator, and the question polkit
# asks for it. The path in the action is the one it has here.
helper=media/UltraDrivers/ultradrivers-helper
chmod 755 "$data/$helper"
action="$source_tree/Apps/UltraDrivers/org.ultraos.ultradrivers.policy"
grep -qF ">/usr/share/ultraos/$helper<" "$action" || fail "$action names another path than /usr/share/ultraos/$helper"
install -Dm644 "$action" "$output/ultraos-apps-core/usr/share/polkit-1/actions/$(basename "$action")"

types=$(find "$source_tree/Apps" -name '*-mimetypes.xml')
for file in $types; do
    install -Dm644 "$file" "$output/ultracanvas-data/usr/share/mime/packages/ultraos-$(basename "$file")"
done

echo "staged ${#programs[@]} programs, $(find "$core/lib" -name '*.so*' -type f | wc -l) libraries," \
     "$(find "$core/bin/Plugins" "$messenger" -name '*.so' -type f | wc -l) plug-ins into $output"

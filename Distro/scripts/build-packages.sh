#!/bin/bash
# Builds the .deb packages of ULTRA OS from this checkout.
#
#   Distro/scripts/build-packages.sh [options] [ultracanvas] [ultraos]
#
#   --output <folder>       where the packages go (default: dist/distro/packages)
#   --work <folder>         where they are built (default: dist/distro/build)
#   --install-build-deps    installs what the build needs first (root)
#
# "ultracanvas" is the framework, the desktop and the programs: compiled, a
# matter of hours without ccache. "ultraos" is the session, the branding, the
# sign-in screen, the installer and the lists of packages: a minute. Both by
# default. Runs on the Debian the packages are for - Distro/README.md shows
# how in a container.
set -euo pipefail
# shellcheck source=Distro/scripts/distro-common.sh
. "$(dirname "$0")/distro-common.sh"

output="$source_root/dist/distro/packages"
work="$source_root/dist/distro/build"
install_build_deps=0
sources=()
while [ $# -gt 0 ]; do
    case "$1" in
        --output) output=$2; shift 2 ;;
        --work) work=$2; shift 2 ;;
        --install-build-deps) install_build_deps=1; shift ;;
        -h|--help) sed -n '2,17s/^# \{0,1\}//p' "$0"; exit 0 ;;
        ultracanvas|ultraos) sources+=("$1"); shift ;;
        *) fail "unknown argument: $1" ;;
    esac
done
[ "${#sources[@]}" -gt 0 ] || sources=(ultraos ultracanvas)

need_debian
need_tools git dpkg-buildpackage
mkdir -p "$output" "$work"
output=$(cd "$output" && pwd)
work=$(cd "$work" && pwd)
suffix=$(commit_suffix)

# debian/changelog is made here: the project's own changelogs are the ones a
# person reads, and a package version belongs to a commit.
write_changelog() {  # <folder> <source name> <version>
    cat > "$1/debian/changelog" <<CHANGELOG
$2 ($3) $DEBIAN_CODENAME; urgency=medium

  * Built from commit $(git -C "$source_root" rev-parse HEAD).

 -- ULTRA OS <info@ultraos.eu>  $(TZ=UTC date -R -d "@$commit_seconds")
CHANGELOG
}

prepare_ultracanvas() {  # <folder>
    # The files git knows, as they are now; the build tree beside them stays,
    # so that a second run compiles only what changed.
    find "$1" -mindepth 1 -maxdepth 1 ! -name 'obj-*' -exec rm -rf {} +
    git -C "$source_root" ls-files -z --recurse-submodules |
        while IFS= read -r -d '' file; do
            if [ -e "$source_root/$file" ] || [ -L "$source_root/$file" ]; then printf '%s\0' "$file"; fi
        done | tar -C "$source_root" --null --files-from=- -cf - | tar -C "$1" -xf -
    cp -a "$distro_root/packages/ultracanvas/debian" "$1/debian"
    write_changelog "$1" ultracanvas "$(changelog_version "$source_root/Docs/UltraCanvas/CHANGELOG.md")+$suffix"
}

prepare_ultraos() {  # <folder>
    find "$1" -mindepth 1 -maxdepth 1 -exec rm -rf {} +
    cp -a "$distro_root/packages/ultraos/." "$1/"
    mkdir -p "$1/artwork/wallpapers"
    cp "$source_root/media/images/ultraos/UOS-E.png" "$1/artwork/logo.png"
    cp "$source_root/media/icons/desktop/ultraos-logo-dark.png" "$1/artwork/emblem.png"
    local letter
    for letter in A H K; do
        cp "$source_root/media/images/desktop/ULTRA OS $letter.jpg" \
            "$1/artwork/wallpapers/ultraos-${letter,,}.jpg"
    done
    cat > "$1/release" <<RELEASE
ULTRAOS_VERSION = $ULTRAOS_VERSION
DEBIAN_VERSION = $DEBIAN_VERSION
DEBIAN_CODENAME = $DEBIAN_CODENAME
RELEASE
    # Without the owner's public key there is no keyring package: an image
    # built so has no address of its own to update from.
    local key="$distro_root/keys/ultraos-archive-keyring.asc"
    if [ -f "$key" ]; then
        need_tools gpg
        gpg --dearmor < "$key" > "$1/ultraos-archive-keyring.gpg"
        cat "$1/keyring/control" >> "$1/debian/control"
    else
        echo "note: no $key - the package ultraos-archive-keyring is not built"
    fi
    write_changelog "$1" ultraos "$ULTRAOS_VERSION+$suffix"
}

for name in "${sources[@]}"; do
    log "$name"
    folder="$work/$name/source"
    mkdir -p "$folder"
    "prepare_$name" "$folder"
    if [ "$install_build_deps" = 1 ]; then
        need_tools mk-build-deps
        (cd "$work/$name" && mk-build-deps --install --remove \
            --tool 'apt-get -y --no-install-recommends' source/debian/control)
    fi
    find "$work/$name" -maxdepth 1 -type f \( -name '*.deb' -o -name '*.changes' -o -name '*.buildinfo' \) -delete
    (cd "$folder" && SOURCE_DATE_EPOCH=$commit_seconds dpkg-buildpackage --build=binary --no-sign --no-pre-clean)
    # One version of a package in the output, the one just built.
    for package in "$work/$name"/*.deb; do
        rm -f "$output/$(basename "$package" | cut -d_ -f1)"_*.deb
        cp "$package" "$output/"
    done
done

log "packages in $output"
(cd "$output" && du -h -- *.deb)

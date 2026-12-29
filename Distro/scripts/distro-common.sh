# shellcheck shell=bash
# What the scripts of Distro/scripts share: read with ".", not run.

# The Debian this ULTRA OS stands on: the stable release and its backports.
DEBIAN_CODENAME=trixie
# shellcheck disable=SC2034 # used by the scripts that read this file
DEBIAN_VERSION=13

distro_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
source_root=$(cd "$distro_root/.." && pwd)

log() { printf '\n=== %s\n' "$*"; }
fail() { printf '%s: %s\n' "$(basename "$0")" "$*" >&2; exit 1; }

# The version in the first line of a changelog: "#### YYYY-MM-DD *x.y.z*".
changelog_version() {
    local version
    version=$(sed -nE '1s/^#### [0-9-]+ \*([0-9]+(\.[0-9]+)*)\*.*/\1/p' "$1")
    [ -n "$version" ] || fail "no version in the first line of $1"
    echo "$version"
}

# ULTRA OS's own version, the one in /etc/os-release and the image's name.
# shellcheck disable=SC2034
ULTRAOS_VERSION=$(changelog_version "$source_root/Docs/UltraOSDistro/CHANGELOG.md")

# The date and the short id of the commit, which make a package version of
# every build: 0.1.0+20261228.1a2b3c4d5. A tree with changes that are not
# committed says so.
# shellcheck disable=SC2034
commit_seconds=$(git -C "$source_root" log -1 --format=%ct)
commit_suffix() {
    local suffix
    suffix="$(TZ=UTC date -d "@$commit_seconds" +%Y%m%d%H%M).$(git -C "$source_root" rev-parse --short=9 HEAD)"
    if [ -n "$(git -C "$source_root" status --porcelain --untracked-files=no)" ]; then
        suffix="$suffix.changed"
    fi
    echo "$suffix"
}

need_tools() {
    local tool missing=()
    for tool in "$@"; do
        command -v "$tool" >/dev/null 2>&1 || missing+=("$tool")
    done
    [ "${#missing[@]}" -eq 0 ] || fail "not installed: ${missing[*]}"
}

# The packages must be built on the Debian they are for: their dependencies
# are read from the libraries of the computer that builds them.
need_debian() {
    local codename
    codename=$(. /etc/os-release && echo "${VERSION_CODENAME:-}")
    [ "$codename" = "$DEBIAN_CODENAME" ] ||
        fail "this has to run on Debian $DEBIAN_VERSION ($DEBIAN_CODENAME), not on '$codename'; Distro/README.md shows how in a container"
}

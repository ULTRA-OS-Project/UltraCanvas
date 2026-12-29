#!/bin/bash
# Makes a repository of the given packages, signed with a key made for this
# test, and reads it with apt as a computer with ULTRA OS does: the signature
# holds, every package is offered, and a changed file is refused.
#
#   Distro/tests/repository-test.sh <folder of packages>
#
# On Debian, as root or not; nothing of the computer's own is changed.
# Needs reprepro, gpg and python3.
set -euo pipefail

scripts=$(cd "$(dirname "$0")/../scripts" && pwd)
packages=$(cd "${1:?usage: repository-test.sh <folder of packages>}" && pwd)
work=$(mktemp -d)
server=
clean_up() {
    [ -z "$server" ] || kill "$server" 2>/dev/null || true
    GNUPGHOME="$work/gnupg" gpgconf --kill all 2>/dev/null || true
    rm -rf "$work"
}
trap clean_up EXIT
chmod 755 "$work"
fail() { echo "FAILED: $*" >&2; exit 1; }

export GNUPGHOME="$work/gnupg"
mkdir -m 700 "$GNUPGHOME"
gpg --batch --quiet --passphrase '' --quick-generate-key 'ULTRA OS repository test' ed25519 sign 1d
key=$(gpg --batch --with-colons --list-keys | sed -n 's/^fpr:*\([0-9A-F]*\):$/\1/p' | head -n 1)
gpg --batch --armor --export "$key" > "$work/key.asc"
"$scripts/make-repository.sh" --packages "$packages" --output "$work/repository" --key "$key"

port=$(python3 -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
python3 -m http.server --bind 127.0.0.1 --directory "$work/repository" "$port" >/dev/null 2>&1 &
server=$!
for _ in $(seq 50); do
    python3 -c "import socket; socket.create_connection(('127.0.0.1', $port), 1)" 2>/dev/null && break
    sleep 0.1
done

# apt with folders of its own, and only this repository.
mkdir -p "$work/apt/state/lists/partial" "$work/apt/cache/archives/partial" "$work/apt/etc/preferences.d"
: > "$work/apt/status"
# shellcheck source=Distro/scripts/distro-common.sh
. "$scripts/distro-common.sh"
cat > "$work/apt/ultraos.sources" <<END
Types: deb
URIs: http://127.0.0.1:$port
Suites: $DEBIAN_CODENAME
Components: main
Signed-By: $work/key.asc
END
our_apt() {
    http_proxy='' "$1" -o Dir::Etc="$work/apt/etc" -o Dir::Etc::sourcelist="$work/apt/ultraos.sources" \
        -o Dir::Etc::sourceparts=- -o Dir::State="$work/apt/state" -o Dir::State::status="$work/apt/status" \
        -o Dir::Cache="$work/apt/cache" -o APT::Sandbox::User="$(id -un)" -o Acquire::Languages=none \
        -o Acquire::http::Proxy=DIRECT "${@:2}"
}
our_apt apt-get update --error-on=any || fail "apt does not accept the repository"
echo "ok:     apt accepts the signature"
absent=0
for file in "$packages"/*.deb; do
    name=$(dpkg-deb -f "$file" Package) version=$(dpkg-deb -f "$file" Version)
    our_apt apt-cache show "$name=$version" >/dev/null 2>&1 || { echo "not offered: $name $version"; absent=1; }
done
[ "$absent" = 0 ] || fail "packages are missing in the repository"
echo "ok:     every package is offered"

find "$work/repository/dists" -name 'InRelease' -exec sed -i 's/^Codename: .*/Codename: changed/' {} +
find "$work/repository/dists" -name 'Release.gpg' -delete
rm -rf "$work/apt/state/lists" && mkdir -p "$work/apt/state/lists/partial"
if our_apt apt-get update --error-on=any >/dev/null 2>&1; then
    fail "apt accepted a repository that was changed after signing"
fi
echo "ok:     a changed repository is refused"
echo "repository-test: passed"

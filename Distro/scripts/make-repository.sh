#!/bin/bash
# Makes the package repository of ULTRA OS - the folder a web server hands out
# and apt reads - from built packages.
#
#   Distro/scripts/make-repository.sh [options]
#
#   --packages <folder>   the .deb files (default: dist/distro/packages)
#   --output <folder>     the repository (default: dist/distro/repository)
#   --key <fingerprint>   sign with this key of the gpg keyring in use
#   --unsigned            leave it unsigned: for the image build and for tests,
#                         where it is read as a local folder
#
# One of --key and --unsigned is needed. Packages that are already in the
# repository stay; "apt-cache policy" then offers the older versions too.
set -euo pipefail
# shellcheck source=Distro/scripts/distro-common.sh
. "$(dirname "$0")/distro-common.sh"

packages="$source_root/dist/distro/packages"
output="$source_root/dist/distro/repository"
key=
unsigned=0
while [ $# -gt 0 ]; do
    case "$1" in
        --packages) packages=$2; shift 2 ;;
        --output) output=$2; shift 2 ;;
        --key) key=$2; shift 2 ;;
        --unsigned) unsigned=1; shift ;;
        -h|--help) sed -n '2,16s/^# \{0,1\}//p' "$0"; exit 0 ;;
        *) fail "unknown argument: $1" ;;
    esac
done
if [ -z "$key" ] && [ "$unsigned" = 0 ]; then
    fail "give --key <fingerprint>, or --unsigned for a repository only this computer reads"
fi
need_tools reprepro
compgen -G "$packages/*.deb" >/dev/null || fail "no packages in $packages (build-packages.sh makes them)"

mkdir -p "$output/conf"
{
    echo "Origin: ULTRA OS"
    echo "Label: ULTRA OS"
    echo "Suite: stable"
    echo "Codename: $DEBIAN_CODENAME"
    echo "Architectures: amd64 arm64"
    echo "Components: main"
    echo "Description: ULTRA OS on Debian $DEBIAN_VERSION ($DEBIAN_CODENAME)"
    echo "Limit: 3"
    if [ -n "$key" ]; then echo "SignWith: $key"; fi
} > "$output/conf/distributions"

# The dates in the repository say how old its lists are: apt refuses a signed
# one that was made in the future, never one that is old.
for package in "$packages"/*.deb; do
    reprepro --silent --basedir "$output" includedeb "$DEBIAN_CODENAME" "$package"
done
reprepro --basedir "$output" list "$DEBIAN_CODENAME"
if [ -n "$key" ]; then
    gpg --verify "$output/dists/$DEBIAN_CODENAME/InRelease"
fi
echo
echo "repository: $output"
echo "a web server hands out dists/ and pool/ of it; conf/ and db/ stay here"

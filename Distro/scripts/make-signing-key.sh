#!/bin/bash
# Makes the key ULTRA OS's packages are signed with. Run once, by the owner of
# the repository, on a computer that is not a build server.
#
#   Distro/scripts/make-signing-key.sh <folder for the secret key>
#
# Writes into that folder, which must be outside this repository:
#   ultraos-archive-secret.asc      the secret key, protected by a password
#   ultraos-archive-revocation.asc  what declares the key void when it is lost
# and into the repository, to be committed:
#   Distro/keys/ultraos-archive-keyring.asc   the public key
#
# Whoever has the secret key and its password can hand every ULTRA OS computer
# a package as an update. Keep both files offline, in two places; give a build
# server a signing subkey of its own (Distro/keys/README.md).
set -euo pipefail
# shellcheck source=Distro/scripts/distro-common.sh
. "$(dirname "$0")/distro-common.sh"

[ $# -eq 1 ] || { sed -n '2,17s/^# \{0,1\}//p' "$0"; exit 2; }
need_tools gpg
mkdir -p "$1"
chmod 700 "$1"
folder=$(cd "$1" && pwd)
case "$folder/" in
    "$source_root"/*) fail "$folder is inside the repository: the secret key must never be where it could be committed" ;;
esac
[ -e "$folder/ultraos-archive-secret.asc" ] && fail "$folder already holds a secret key"
public="$distro_root/keys/ultraos-archive-keyring.asc"
[ -e "$public" ] && fail "$public exists: a second key replaces the first on every computer, which needs a plan (Distro/keys/README.md)"

GNUPGHOME=$(mktemp -d)
export GNUPGHOME
trap 'gpgconf --kill all 2>/dev/null || true; rm -rf "$GNUPGHOME"' EXIT

echo "gpg asks for a password now: it protects the secret key."
gpg --quick-generate-key "ULTRA OS archive signing key <info@ultraos.eu>" ed25519 cert,sign 10y
fingerprint=$(gpg --list-keys --with-colons | awk -F: '$1 == "fpr" { print $10; exit }')
umask 077
gpg --armor --export-secret-keys "$fingerprint" > "$folder/ultraos-archive-secret.asc"
cp "$GNUPGHOME/openpgp-revocs.d/$fingerprint.rev" "$folder/ultraos-archive-revocation.asc"
umask 022
gpg --armor --export "$fingerprint" > "$public"

echo
echo "fingerprint: $fingerprint"
echo "secret key:  $folder/ultraos-archive-secret.asc   (offline, twice)"
echo "public key:  $public   (commit it)"

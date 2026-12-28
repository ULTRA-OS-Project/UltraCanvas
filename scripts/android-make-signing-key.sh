#!/usr/bin/env bash
# Make the key UltraCanvas's Android apps are signed with, once, on the
# computer of the person who keeps it. Android installs an update only over an
# app signed with the same key, so there is one key for good: a lost one means
# every phone has to uninstall before it can update.
#
# Writes four files into a new folder. Two are secret:
#   ANDROID_KEYSTORE.txt           the key and its certificate (PKCS#12, base64)
#   ANDROID_KEYSTORE_PASSWORD.txt  its password, made at random
# and says how to store each as the repository secret of the same name, which
# is where .github/workflows/android-build.yml reads them. Neither is printed.
# Two are public, and what Google asks for to register an app
# (UltraCanvas/OS/Android/packaging/README.md):
#   certificate.pem                the certificate, which every APK carries
#   fingerprint.txt                its SHA-256 fingerprint
#
# Needs only openssl: on Linux and macOS, and in Git Bash on Windows.
#
# Usage: scripts/android-make-signing-key.sh [FOLDER]
#   FOLDER  defaults to ~/ultracanvas-android-key; it must not exist yet, and
#           must not be inside a git repository
set -euo pipefail
die() { echo "android-make-signing-key: $*" >&2; exit 2; }
[ $# -le 1 ] || die "usage: $0 [FOLDER]"
folder="${1:-$HOME/ultracanvas-android-key}"
command -v openssl >/dev/null || die "openssl not found"
[ ! -e "$folder" ] || die "$folder is there already: a second key would not update apps signed with the first"
parent="$(dirname "$folder")"
[ -d "$parent" ] || die "no folder $parent"
if git -C "$parent" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    die "$folder is inside a git repository: the key must never be committed"
fi

umask 077
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
openssl rand -hex 24 | tr -d '\r\n' > "$work/password"
# The name in a file, not -subj: Git Bash turns "/CN=..." into a path.
printf '[req]\nprompt=no\ndistinguished_name=dn\n[dn]\nCN=UltraCanvas\nO=ULTRA OS\n' > "$work/req.cnf"
# 30 years: Google Play asks for a key valid past October 2033.
openssl req -x509 -newkey rsa:4096 -sha256 -days 10950 -nodes -config "$work/req.cnf" \
        -keyout "$work/key.pem" -out "$work/cert.pem" 2>/dev/null
openssl pkcs12 -export -name ultracanvas -inkey "$work/key.pem" -in "$work/cert.pem" \
        -passout "file:$work/password" -out "$work/key.p12"
mkdir "$folder"
openssl base64 -A -in "$work/key.p12" -out "$folder/ANDROID_KEYSTORE.txt"
cp "$work/password" "$folder/ANDROID_KEYSTORE_PASSWORD.txt"
cp "$work/cert.pem" "$folder/certificate.pem"
openssl x509 -in "$work/cert.pem" -noout -fingerprint -sha256 | sed 's/.*=//' > "$folder/fingerprint.txt"

repo="ULTRA-OS-Project/UltraCanvas"
cat <<EOF
The key is in $folder
SHA-256 fingerprint: $(cat "$folder/fingerprint.txt")

1. Keep a copy of the folder somewhere safe and private. A lost key cannot be
   made again.
2. Store the two ANDROID_KEYSTORE files as repository secrets, with GitHub's command line tool:

   gh secret set ANDROID_KEYSTORE --repo $repo < "$folder/ANDROID_KEYSTORE.txt"
   gh secret set ANDROID_KEYSTORE_PASSWORD --repo $repo < "$folder/ANDROID_KEYSTORE_PASSWORD.txt"

   or in the browser: https://github.com/$repo/settings/secrets/actions
   -> New repository secret; the name is the file's without .txt, the value
   everything in the file.
EOF

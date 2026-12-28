#!/usr/bin/env bash
# scripts/ci-msys2-keyring.sh - makes MSYS2's pacman keyring again when it is
# not whole. For the Windows rows of build.yml, before the first pacman call.
#
# MSYS2 makes the keyring the first time it starts (inside setup-msys2), and
# neither it nor the action notices when that fails. On 2026-12-25 it did on
# pull request #1649's windows-11-arm row: `pacman-key --init` left no trust
# database, `--populate` then refused to import the keys, the action ended
# green, and the build stopped at
#
#     error: clangarm64: key "5F94..." is unknown
#     error: failed to synchronize all databases (invalid or corrupted database (PGP signature))
#
# five times in five and a half minutes - without a keyring no attempt can
# succeed. The same row had made its keyring without trouble 90 minutes before.
#
# Whole means: a trust database, and in it every key MSYS2 trusts, signed by
# this machine's own. A key that has expired counts as whole: making the
# keyring again would not change it, and pacman says itself what it needs.
#
# Usage: msys2 ./scripts/ci-msys2-keyring.sh
# The exit status is 0 when the keyring is whole, 1 when three new ones were
# not either. The caller goes on after a 1: whether pacman can verify the
# databases is pacman's to say, and a wrong word here must not stop a build.

# setup-msys2's wrapper starts bash with -e.
set +e
set -uo pipefail

# The variables are for the tests, and for a system whose keyring has another
# name.
dir=${UC_PACMAN_GPGDIR:-/etc/pacman.d/gnupg}
name=${UC_PACMAN_KEYRING:-msys2}
trusted=${UC_PACMAN_TRUSTED:-/usr/share/pacman/keyrings/$name-trusted}
rebuilds=3

# What is wrong with the keyring, in words; nothing when it is whole.
fault() {
    local ids keys
    # Asked first: gpg makes an empty one when it finds none.
    if [ ! -s "$dir/trustdb.gpg" ]; then
        echo "it has no trust database"
        return
    fi
    ids=$(cut -d: -f1 "$trusted")
    # shellcheck disable=SC2086  # one argument for each key
    if [ -z "$ids" ] || ! keys=$(gpg --homedir "$dir" --batch --with-colons --list-keys $ids 2>/dev/null); then
        echo "a key of $trusted is missing"
        return
    fi
    # The second field is the key's validity: f(ull) once it is signed here.
    if grep -q '^pub:[-oqnm]:' <<<"$keys"; then
        echo "a key of $trusted is not signed"
    fi
}

for ((made = 0; ; made++)); do
    why=$(fault)
    if [ -z "$why" ]; then
        echo "The $name keyring is whole."
        exit 0
    fi
    if [ "$made" -ge "$rebuilds" ]; then
        echo "::warning::The $name keyring is still not whole after $made new ones: $why."
        exit 1
    fi
    echo "::warning::The $name keyring is not whole ($why): making it again."
    # From nothing: --init keeps what it finds, half-made files included. The
    # gpg-agent of the first try holds that folder.
    gpgconf --homedir "$dir" --kill all 2>/dev/null
    rm -rf "$dir"
    pacman-key --gpgdir "$dir" --init
    pacman-key --gpgdir "$dir" --populate "$name"
done

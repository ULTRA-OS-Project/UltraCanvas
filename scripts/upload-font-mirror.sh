#!/usr/bin/env bash
# scripts/upload-font-mirror.sh <mirror-dir>
# scripts/upload-font-mirror.sh --check
#
# Publishes FontFinder's font mirror - the folder `python3 -m fontmirror
# build` writes (Server/FontMirror) - on the UltraOS server, which serves
# FONTMIRROR_SFTP_DIR as the address FontFinder reads (FONTFINDER_SERVERS,
# https://fonts.ultraos.eu/v1 by default). The Font mirror publish workflow
# (.github/workflows/font-mirror-publish.yml) runs it after building and
# verifying the mirror; anyone with the account can run it the same way.
#
# It speaks SFTP only, in batch mode, like scripts/upload-sdk-website.sh: a
# web host that gives an SFTP account with no shell and no rsync is enough.
# On the server:
#
#   $FONTMIRROR_SFTP_DIR/        must exist; the script never creates it
#     files/ab/<sha256>.ttf      the fonts       } named by their content:
#     licenses/<sha256>.txt      the licences    } never change, uploaded
#     previews/<sha256>.png      the previews    } once
#     catalog.json               the font list   } replaced on every run,
#     catalog.json.sig           its signature   } last
#     .htaccess                  cache headers and types, for Apache
#     published.txt              what this script has uploaded (not served)
#
# Only what is not on the server yet goes up: published.txt lists every
# content-addressed file uploaded, and is brought up to date after each
# batch, so an upload cut off half-way goes on where it stopped. A file
# whose name is in the list is not looked at again: its name is its
# SHA-256, so it cannot have changed. Lose published.txt and the next run
# uploads everything once more, which does no harm.
#
# Each file goes up as <name>.part and is renamed once it is complete, so
# the server never serves half a font under its real name. The fonts, the
# licences and the previews go first; the signature and the catalogue last,
# renamed one right after the other, so a FontFinder never reads a
# catalogue that names a file the server does not have yet. Nothing is
# deleted: a client holding the previous catalogue can still download what
# it names (Server/FontMirror/README.md, --prune).
#
# --check uploads nothing of the mirror: it logs in, writes, renames and
# removes a probe file in FONTMIRROR_SFTP_DIR, and lists the directory. Run
# it after the settings change (the workflow's "check only").
#
# Settings, from the environment. Each FONTMIRROR_SFTP_* except the
# directory falls back to the ULTRAOS_SFTP_* of the same name - the account
# the SDKs are uploaded with (scripts/upload-sdk-website.sh) - so one
# account on one server can serve both:
#
#   FONTMIRROR_SFTP_HOST         the server's host name
#   FONTMIRROR_SFTP_PORT         its SSH port; 22 when empty
#   FONTMIRROR_SFTP_USER         the SFTP account
#   FONTMIRROR_SFTP_DIR          the mirror's directory (no fallback: never
#                                the SDKs' directory by mistake)
#   FONTMIRROR_SFTP_KEY          the account's private key, OpenSSH (secret)
#   FONTMIRROR_SFTP_KNOWN_HOSTS  the server's line(s) from
#                                `ssh-keyscan -p <port> <host>`    (secret)
#
# The host key is checked against the known hosts and never accepted on
# first sight.
#
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS
set -euo pipefail

usage() {
    echo "usage: $0 <mirror-dir>" >&2
    echo "       $0 --check" >&2
    exit 2
}

CHECK=0
if [ $# -eq 1 ] && [ "$1" = --check ]; then
    CHECK=1
elif [ $# -eq 1 ]; then
    MIRROR=$1
    [ -f "$MIRROR/catalog.json" ] && [ -f "$MIRROR/catalog.json.sig" ] || {
        echo "error: $MIRROR has no catalog.json and catalog.json.sig - is it a signed mirror?" >&2
        exit 1
    }
else
    usage
fi

# Each setting, or the SDK account's.
for name in HOST PORT USER KEY KNOWN_HOSTS; do
    own="FONTMIRROR_SFTP_$name"
    shared="ULTRAOS_SFTP_$name"
    if [ -z "${!own:-}" ] && [ -n "${!shared:-}" ]; then
        printf -v "$own" '%s' "${!shared}"
    fi
done
missing=()
for name in FONTMIRROR_SFTP_HOST FONTMIRROR_SFTP_USER FONTMIRROR_SFTP_DIR \
            FONTMIRROR_SFTP_KEY FONTMIRROR_SFTP_KNOWN_HOSTS; do
    [ -n "${!name:-}" ] || missing+=("$name")
done
if [ ${#missing[@]} -gt 0 ]; then
    echo "error: not set: ${missing[*]} (scripts/upload-font-mirror.sh names each)" >&2
    exit 1
fi
PORT=${FONTMIRROR_SFTP_PORT:-22}
[[ "$PORT" =~ ^[0-9]+$ ]] || { echo "error: FONTMIRROR_SFTP_PORT '$PORT' is not a port" >&2; exit 1; }
REMOTE_DIR=${FONTMIRROR_SFTP_DIR%/}
[ -n "$REMOTE_DIR" ] || REMOTE_DIR=/
case "$REMOTE_DIR" in
    *[[:space:]\"\'\\]*)
        echo "error: FONTMIRROR_SFTP_DIR '$REMOTE_DIR' has whitespace, a quote or a backslash" >&2
        exit 1 ;;
esac

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
( umask 077
  printf '%s\n' "$FONTMIRROR_SFTP_KEY" > "$WORK/key"
  printf '%s\n' "$FONTMIRROR_SFTP_KNOWN_HOSTS" > "$WORK/known_hosts" )

# One sftp session over $WORK/batch. The host key is checked, never learnt.
run_sftp() {
    sftp -b "$WORK/batch" -P "$PORT" -i "$WORK/key" \
        -o BatchMode=yes \
        -o IdentitiesOnly=yes \
        -o StrictHostKeyChecking=yes \
        -o UserKnownHostsFile="$WORK/known_hosts" \
        -o GlobalKnownHostsFile=/dev/null \
        -o ConnectTimeout=30 \
        -o ServerAliveInterval=30 \
        "$FONTMIRROR_SFTP_USER@$FONTMIRROR_SFTP_HOST"
}

# The same, its output shown only when the batch fails: an upload's
# '-rm' of a file not there yet says so for every new file.
run_sftp_quiet() {
    if ! run_sftp > "$WORK/sftp.log" 2>&1; then
        cat "$WORK/sftp.log" >&2
        return 1
    fi
}

if [ "$CHECK" = 1 ]; then
    probe=".upload-check-$(date -u +%Y%m%dT%H%M%SZ)-$$"
    echo "probe file written by scripts/upload-font-mirror.sh --check" > "$WORK/probe"
    {
        echo "put \"$WORK/probe\" \"$REMOTE_DIR/$probe.part\""
        echo "rename \"$REMOTE_DIR/$probe.part\" \"$REMOTE_DIR/$probe\""
        echo "ls -l $REMOTE_DIR"
        echo "rm \"$REMOTE_DIR/$probe\""
    } > "$WORK/batch"
    echo "Checking $FONTMIRROR_SFTP_USER@$FONTMIRROR_SFTP_HOST:$REMOTE_DIR (port $PORT)"
    if ! run_sftp; then
        echo "::error::the SFTP check failed - the lines above say at which step"
        echo "  'Permission denied (publickey...)': the server does not accept the key for the account"
        echo "  'Host key verification failed': the known hosts are not this server's key (ssh-keyscan -p $PORT $FONTMIRROR_SFTP_HOST)"
        echo "  'No such file' / 'Permission denied' at put or rename: FONTMIRROR_SFTP_DIR is missing or not writable for the account"
        exit 1
    fi
    echo "OK: the account can log in, write, rename and delete in $REMOTE_DIR"
    exit 0
fi

# What the server has, by the list this script keeps there. None on a
# first run: '-get'.
echo "-get \"$REMOTE_DIR/published.txt\" \"$WORK/published.there\"" > "$WORK/batch"
run_sftp_quiet
touch "$WORK/published.there"
sort -u "$WORK/published.there" > "$WORK/published"

# What the mirror has: the content-addressed files, by their path in it.
# A name that is not hex and a known extension is refused rather than
# put into an sftp batch.
( cd "$MIRROR" && find files licenses previews -type f 2>/dev/null ) | LC_ALL=C sort > "$WORK/local"
if grep -Ev '^(files/[0-9a-f]{2}/[0-9a-f]{64}\.(ttf|otf|ttc|otc)|licenses/[0-9a-f]{64}\.txt|previews/[0-9a-f]{64}\.png)$' "$WORK/local"; then
    echo "error: the lines above are not files a mirror holds" >&2
    exit 1
fi
LC_ALL=C comm -23 "$WORK/local" <(LC_ALL=C sort "$WORK/published") > "$WORK/new"
total=$(wc -l < "$WORK/new")
echo "$(wc -l < "$WORK/local") files in the mirror, $total not on the server yet"

# published.txt, put up the way every file is: as .part, then renamed.
put_published() {
    LC_ALL=C sort -u "$WORK/published" -o "$WORK/published"
    cp "$WORK/published" "$WORK/published.txt"
    chmod 644 "$WORK/published.txt"
    {
        echo "put \"$WORK/published.txt\" \"$REMOTE_DIR/published.txt.part\""
        echo "-rm \"$REMOTE_DIR/published.txt\""
        echo "rename \"$REMOTE_DIR/published.txt.part\" \"$REMOTE_DIR/published.txt\""
    } > "$WORK/batch"
    run_sftp_quiet
}

# The new files, 400 to a session; the list goes up after each.
if [ "$total" -gt 0 ]; then
    split -l 400 "$WORK/new" "$WORK/chunk."
    done_count=0
    for chunk in "$WORK"/chunk.*; do
        {
            echo "-mkdir $REMOTE_DIR/files"
            echo "-mkdir $REMOTE_DIR/licenses"
            echo "-mkdir $REMOTE_DIR/previews"
            grep '^files/' "$chunk" | cut -d/ -f2 | sort -u | while read -r sub; do
                echo "-mkdir $REMOTE_DIR/files/$sub"
            done
            while read -r path; do
                echo "put \"$MIRROR/$path\" \"$REMOTE_DIR/$path.part\""
                echo "-rm \"$REMOTE_DIR/$path\""
                echo "rename \"$REMOTE_DIR/$path.part\" \"$REMOTE_DIR/$path\""
            done < "$chunk"
        } > "$WORK/batch"
        run_sftp_quiet
        cat "$chunk" >> "$WORK/published"
        put_published
        done_count=$((done_count + $(wc -l < "$chunk")))
        echo "  $done_count of $total uploaded"
    done
fi

# The server's settings for Apache, then the signature and the catalogue,
# renamed back to back.
HERE=$(cd "$(dirname "$0")" && pwd)
cp "$HERE/font-mirror.htaccess" "$WORK/htaccess"
cp "$MIRROR/catalog.json" "$WORK/catalog.json"
cp "$MIRROR/catalog.json.sig" "$WORK/catalog.json.sig"
chmod 644 "$WORK/htaccess" "$WORK/catalog.json" "$WORK/catalog.json.sig"
{
    echo "put \"$WORK/htaccess\" \"$REMOTE_DIR/.htaccess.part\""
    echo "-rm \"$REMOTE_DIR/.htaccess\""
    echo "rename \"$REMOTE_DIR/.htaccess.part\" \"$REMOTE_DIR/.htaccess\""
    echo "put \"$WORK/catalog.json.sig\" \"$REMOTE_DIR/catalog.json.sig.part\""
    echo "put \"$WORK/catalog.json\" \"$REMOTE_DIR/catalog.json.part\""
    echo "-rm \"$REMOTE_DIR/catalog.json.sig\""
    echo "rename \"$REMOTE_DIR/catalog.json.sig.part\" \"$REMOTE_DIR/catalog.json.sig\""
    echo "-rm \"$REMOTE_DIR/catalog.json\""
    echo "rename \"$REMOTE_DIR/catalog.json.part\" \"$REMOTE_DIR/catalog.json\""
} > "$WORK/batch"
run_sftp_quiet
echo "Published: $(python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); print(len(d.get("families", [])), "families, generated", d.get("generatedAt", "?"))' "$MIRROR/catalog.json" 2>/dev/null || echo "catalog.json") at $REMOTE_DIR"

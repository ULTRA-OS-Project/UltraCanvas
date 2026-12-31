#!/usr/bin/env bash
# scripts/upload-sdk-website.sh [--keep-latest] <archive-dir> <version>
# scripts/upload-sdk-website.sh --latest <version>
# scripts/upload-sdk-website.sh --app <App> <installer-dir> <app version>
# scripts/upload-sdk-website.sh --check
#
# Puts the SDK archives of one release on the UltraOS server, which serves
# them as https://start.ultraos.eu/pub/ - the address UltraCanvasStart's
# Framework step downloads from (Apps/UltraCanvasStart/engine/StartSdk.cpp) -
# so the SDK of every version is there without anyone copying the files
# over by hand. The publish-sdk-website job of .github/workflows/build.yml
# runs it after the GitHub release has the same archives
# (Docs/UltraCanvasSDK.md).
#
# It speaks SFTP only, in batch mode: a web host that gives an SFTP account
# with no shell and no rsync is enough. On the server:
#
#   $ULTRAOS_SFTP_DIR/                 must exist; the script never creates it
#     <version>/                       created on the first upload
#       UltraCanvas-SDK-<OS>-<version>-<arch>.<ext>   the four to six archives
#       SHA256SUMS                     `sha256sum -c SHA256SUMS` checks them:
#                                      every archive of the version - also
#                                      one an earlier run put there
#     LATEST                           one line, the newest version uploaded
#     LATEST-<OS>-<arch>               one line, the newest version with an
#                                      archive for that platform
#                                      (LATEST-MacOS-arm64)
#
# LATEST and LATEST-<OS>-<arch> are how UltraCanvasStart's "Newest SDK" row
# and --update-check learn that a newer SDK exists. A release can lack an
# archive: macOS is built after the others, and only for the newest version.
# When the version LATEST names has none for its machine, UltraCanvasStart
# offers the one its platform's file names. Each is written after the
# version's files are all in place, and only when the version is not older
# than the one it names already (sort -V): a re-run of an old release does
# not move it back. --latest <version> sets them by hand - to go back to a
# version after a bad release, say - once it has checked that
# <version>/SHA256SUMS is there: LATEST, and that of each platform the
# version has an archive for. One of another platform that names a newer
# version, the bad one, is removed, until an upload writes it again.
#
# --keep-latest adds archives to a version without touching LATEST - only
# LATEST-<OS>-<arch> of what it adds: the
# release of picked rows in build.yml (the macOS SDK, which every
# release gets from a run of its own) uploads that way, and leaves LATEST to the
# version's full release build - LATEST must not send UltraCanvasStart to
# a version whose folder holds one platform's SDK. SHA256SUMS keeps the
# lines of the archives already there in either form: a run that uploads
# some of a version's archives - that one, or a re-run of the full build
# after it - must not take the others' lines away, or UltraCanvasStart
# refuses their downloads (StartSdk.cpp checks each against SHA256SUMS).
# It is read again just before it is written, after the archives, so two
# runs of one version a few minutes apart do not lose each other's lines.
#
# Each file goes up as <name>.part and is renamed to <name> once it is
# complete, so the page never serves half an archive under its real name. A
# second run for the same version replaces the files; older versions are
# left alone.
#
# --app <App> puts the Windows installers of one application on its own
# (scripts/package-store-app.sh <App> --installer, for its download page)
# beside the SDKs, under the application's own version. Run by hand: CI
# builds no application on its own.
#
#   $ULTRAOS_SFTP_DIR/apps/<App>/            created on the first upload
#     <version>/
#       <App>-Setup-Windows-<version>-<arch>.exe   x86_64, and arm64 when the
#                                      release built it
#       SHA256SUMS                     every installer of the version - also
#                                      one an earlier run put there (the ARM
#                                      row packages on a release dispatch only)
#     <App>-Setup-Windows-<arch>.exe   the newest version's installer under a
#                                      name that never changes: the link for a
#                                      download page
#     LATEST                           one line, the newest version uploaded
#
# so https://start.ultraos.eu/pub/apps/UltraMail/UltraMail-Setup-Windows-x86_64.exe
# is the newest UltraMail uploaded. The fixed names and LATEST move only to a
# version not older than the one LATEST names (sort -V), as the SDKs' do:
# a release that did not change the application uploads the same version
# again and moves nothing back. Sign the installers first
# (Docs/GettingStarted.md).
#
# --check uploads no archive: it logs in, puts a small probe file into
# ULTRAOS_SFTP_DIR, renames it the way an archive is renamed, lists the
# directory and removes the probe. That proves the key, the host key, the
# directory and the rights the upload needs, without a release
# (.github/workflows/sdk-website-check.yml runs it).
#
# Settings, from the environment (the jobs take each from the repository's
# Actions variables, or from a secret of the same name when no variable has
# it; the key and the known hosts belong in secrets):
#
#   ULTRAOS_SFTP_HOST         the server's host name
#   ULTRAOS_SFTP_PORT         its SSH port; 22 when empty
#   ULTRAOS_SFTP_USER         the SFTP account
#   ULTRAOS_SFTP_DIR          the directory the versions go under
#   ULTRAOS_SFTP_KEY          the account's private key, OpenSSH    (secret)
#   ULTRAOS_SFTP_KNOWN_HOSTS  the server's line(s) from
#                             `ssh-keyscan -p <port> <host>`        (secret)
#
# The host key is checked against ULTRAOS_SFTP_KNOWN_HOSTS and never
# accepted on first sight: a runner that connects to whatever answers would
# hand the archives - and the account - to an impostor.
#
# Version: 0.6.0 - LATEST-<OS>-<arch>, the newest version of each platform
# Version: 0.5.0 - SHA256SUMS keeps the version's other archives' lines;
#                  --keep-latest adds archives without moving LATEST
# Version: 0.4.0 - --app <App>: one application's Windows installers under
#                  apps/<App>/, with a fixed name for the newest
# Version: 0.3.0 - LATEST, the newest version, for UltraCanvasStart's update
#                  check; --latest <version> sets it by hand
# Version: 0.2.0 - --check; the settings may be variables or secrets
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS
set -euo pipefail

usage() {
    echo "usage: $0 [--keep-latest] <archive-dir> <version>" >&2
    echo "       $0 --latest <version>" >&2
    echo "       $0 --app <App> <installer-dir> <app version>" >&2
    echo "       $0 --check" >&2
    exit 2
}

CHECK=0
SET_LATEST=0
KEEP_LATEST=0
APP=""
if [ $# -eq 3 ] && [ "$1" = --keep-latest ]; then
    KEEP_LATEST=1
    shift
fi
if [ $# -eq 1 ] && [ "$1" = --check ] && [ "$KEEP_LATEST" = 0 ]; then
    CHECK=1
elif [ $# -eq 4 ] && [ "$1" = --app ] && [ "$KEEP_LATEST" = 0 ]; then
    APP=$2
    ARCHIVE_DIR=$3
    VERSION=$4
    [[ "$APP" =~ ^[A-Za-z0-9][A-Za-z0-9._-]*$ ]] || { echo "error: '$APP' is not an application's name" >&2; exit 1; }
    [ -d "$ARCHIVE_DIR" ] || { echo "error: $ARCHIVE_DIR is not a directory" >&2; exit 1; }
    # An application's own version: x.y (Texter) or x.y.z.
    [[ "$VERSION" =~ ^[0-9]+\.[0-9]+(\.[0-9]+)?$ ]] || {
        echo "error: '$VERSION' is not a version (x.y or x.y.z)" >&2
        exit 1
    }
elif [ $# -eq 2 ] && [ "$1" = --latest ] && [ "$KEEP_LATEST" = 0 ]; then
    SET_LATEST=1
    VERSION=$2
    [[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || {
        echo "error: '$VERSION' is not a version (x.y.z)" >&2
        exit 1
    }
elif [ $# -eq 2 ] && [ "${1#--}" = "$1" ]; then
    ARCHIVE_DIR=$1
    VERSION=$2
    [ -d "$ARCHIVE_DIR" ] || { echo "error: $ARCHIVE_DIR is not a directory" >&2; exit 1; }
    [[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || {
        echo "error: '$VERSION' is not a version (x.y.z)" >&2
        exit 1
    }
else
    usage
fi

missing=()
for name in ULTRAOS_SFTP_HOST ULTRAOS_SFTP_USER ULTRAOS_SFTP_DIR \
            ULTRAOS_SFTP_KEY ULTRAOS_SFTP_KNOWN_HOSTS; do
    [ -n "${!name:-}" ] || missing+=("$name")
done
if [ ${#missing[@]} -gt 0 ]; then
    echo "error: not set: ${missing[*]} (scripts/upload-sdk-website.sh names each)" >&2
    exit 1
fi
PORT=${ULTRAOS_SFTP_PORT:-22}
[[ "$PORT" =~ ^[0-9]+$ ]] || { echo "error: ULTRAOS_SFTP_PORT '$PORT' is not a port" >&2; exit 1; }
# The remote directory without a trailing slash, so "<dir>/<version>" is one
# slash whether or not the setting ended in one.
REMOTE_DIR=${ULTRAOS_SFTP_DIR%/}
[ -n "$REMOTE_DIR" ] || REMOTE_DIR=/
# sftp's batch grammar splits on whitespace and reads quotes; a path that
# needs either is refused here rather than half-understood there.
case "$REMOTE_DIR" in
    *[[:space:]\"\'\\]*)
        echo "error: ULTRAOS_SFTP_DIR '$REMOTE_DIR' has whitespace, a quote or a backslash" >&2
        exit 1 ;;
esac

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
umask 077
printf '%s\n' "$ULTRAOS_SFTP_KEY" > "$WORK/key"
printf '%s\n' "$ULTRAOS_SFTP_KNOWN_HOSTS" > "$WORK/known_hosts"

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
        "$ULTRAOS_SFTP_USER@$ULTRAOS_SFTP_HOST"
}

if [ "$CHECK" = 1 ]; then
    probe=".upload-check-$(date -u +%Y%m%dT%H%M%SZ)-$$"
    echo "probe file written by scripts/upload-sdk-website.sh --check" > "$WORK/probe"
    # No leading '-': every step must work, the way the upload needs it to.
    {
        echo "put \"$WORK/probe\" \"$REMOTE_DIR/$probe.part\""
        echo "rename \"$REMOTE_DIR/$probe.part\" \"$REMOTE_DIR/$probe\""
        echo "ls -l $REMOTE_DIR"
        echo "rm \"$REMOTE_DIR/$probe\""
    } > "$WORK/batch"
    echo "Checking $ULTRAOS_SFTP_USER@$ULTRAOS_SFTP_HOST:$REMOTE_DIR (port $PORT)"
    if ! run_sftp; then
        echo "::error::the SFTP check failed - the lines above say at which step"
        echo "  'Permission denied (publickey...)': the server does not accept ULTRAOS_SFTP_KEY for ULTRAOS_SFTP_USER"
        echo "  'Host key verification failed': ULTRAOS_SFTP_KNOWN_HOSTS is not this server's key (ssh-keyscan -p $PORT $ULTRAOS_SFTP_HOST)"
        echo "  'No such file' / 'Permission denied' at put or rename: ULTRAOS_SFTP_DIR is missing or not writable for the account"
        exit 1
    fi
    echo "OK: the account can log in, write, rename and delete in $REMOTE_DIR"
    exit 0
fi

# write_latest DIR NAME... - writes $VERSION into each NAME (LATEST,
# LATEST-<OS>-<arch>) in DIR: put as NAME.part, renamed over NAME, the way
# the archives go up, so a reader never sees half a line.
write_latest() {
    local dir=$1 name
    shift
    printf '%s\n' "$VERSION" > "$WORK/LATEST"
    chmod og+r "$WORK/LATEST"
    for name in "$@"; do
        echo "put \"$WORK/LATEST\" \"$dir/$name.part\""
        echo "-rm \"$dir/$name\""
        echo "rename \"$dir/$name.part\" \"$dir/$name\""
    done > "$WORK/batch"
    run_sftp
    for name in "$@"; do echo "$name: $VERSION"; done
}

# latest_there DIR NAME... - what each NAME in DIR names, "NAME VERSION" a
# line; no line for one that is not there (yet) or names no version. A
# missing file is no error: '-get'.
latest_there() {
    local dir=$1 name version
    shift
    rm -f "$WORK"/*.there
    for name in "$@"; do
        echo "-get \"$dir/$name\" \"$WORK/$name.there\""
    done > "$WORK/batch"
    run_sftp >/dev/null || true
    for name in "$@"; do
        [ -s "$WORK/$name.there" ] || continue
        version=$(sed -n '1{s/^\xEF\xBB\xBF//;s/[[:space:]]//g;p;q}' "$WORK/$name.there")
        [[ "$version" =~ ^[0-9]+(\.[0-9]+)+$ ]] && echo "$name $version"
    done
    return 0
}
# The LATEST-<OS>-<arch> of each SDK archive of $VERSION named on stdin.
platform_files() {
    sed -nE "s/^(.*[ *])?UltraCanvas-SDK-([A-Za-z]+)-${VERSION//./\\.}-([A-Za-z0-9_]+)\.(tar\.xz|tar\.gz|zip)\$/LATEST-\2-\3/p" | sort -u
}
# True when version $1 is newer than $VERSION.
newer_than_this() {
    [[ "$1" =~ ^[0-9]+(\.[0-9]+)+$ ]] &&
        [ "$(printf '%s\n%s\n' "$1" "$VERSION" | sort -V | tail -n 1)" != "$VERSION" ]
}

if [ -n "$APP" ]; then
    shopt -s nullglob
    installers=()
    for f in "$ARCHIVE_DIR/$APP-Setup-Windows-$VERSION-"*.exe; do
        installers+=("$(basename "$f")")
    done
    shopt -u nullglob
    if [ ${#installers[@]} -eq 0 ]; then
        echo "error: no $APP-Setup-Windows-$VERSION-*.exe in $ARCHIVE_DIR" >&2
        ls -la "$ARCHIVE_DIR" >&2
        exit 1
    fi
    base="$REMOTE_DIR/apps/$APP"
    target="$base/$VERSION"

    # SHA256SUMS: this run's installers, and the lines of any other
    # installer of the version an earlier run put there.
    rm -f "$WORK/SHA256SUMS.there"
    echo "-get \"$target/SHA256SUMS\" \"$WORK/SHA256SUMS.there\"" > "$WORK/batch"
    run_sftp >/dev/null || true
    ( cd "$ARCHIVE_DIR" && sha256sum "${installers[@]}" ) > "$WORK/SHA256SUMS.new"
    {
        if [ -s "$WORK/SHA256SUMS.there" ]; then
            awk 'NR == FNR { here[$2] = 1; next } !($2 in here)' \
                "$WORK/SHA256SUMS.new" "$WORK/SHA256SUMS.there"
        fi
        cat "$WORK/SHA256SUMS.new"
    } | sort -k 2 > "$WORK/SHA256SUMS"
    chmod og+r "$WORK/SHA256SUMS"

    {
        echo "-mkdir $REMOTE_DIR/apps"
        echo "-mkdir $base"
        echo "-mkdir $target"
        for name in "${installers[@]}" SHA256SUMS; do
            if [ "$name" = SHA256SUMS ]; then src="$WORK/SHA256SUMS"; else src="$ARCHIVE_DIR/$name"; fi
            echo "put \"$src\" \"$target/$name.part\""
            echo "-rm \"$target/$name\""
            echo "rename \"$target/$name.part\" \"$target/$name\""
        done
        echo "ls -l $target"
    } > "$WORK/batch"
    echo "Uploading ${#installers[@]} installer(s) of $APP $VERSION and SHA256SUMS to $ULTRAOS_SFTP_USER@$ULTRAOS_SFTP_HOST:$target"
    run_sftp
    echo "Done: $target"

    # The fixed names and LATEST, unless LATEST names a newer version.
    current=$(latest_there "$base" LATEST | cut -d' ' -f2)
    if newer_than_this "$current"; then
        echo "The fixed names stay at $current, and LATEST: it is newer than $VERSION"
        exit 0
    fi
    {
        for name in "${installers[@]}"; do
            arch=${name#"$APP-Setup-Windows-$VERSION-"}
            fixed="$APP-Setup-Windows-${arch%.exe}.exe"
            echo "put \"$ARCHIVE_DIR/$name\" \"$base/$fixed.part\""
            echo "-rm \"$base/$fixed\""
            echo "rename \"$base/$fixed.part\" \"$base/$fixed\""
            echo "  $base/$fixed <- $name" >&2
        done
        echo "ls -l $base"
    } > "$WORK/batch"
    run_sftp
    write_latest "$base" LATEST
    exit 0
fi

if [ "$SET_LATEST" = 1 ]; then
    # Only a version whose files are there: LATEST must never send
    # UltraCanvasStart to a folder that answers 404.
    echo "get \"$REMOTE_DIR/$VERSION/SHA256SUMS\" \"$WORK/SHA256SUMS.there\"" > "$WORK/batch"
    if ! run_sftp >/dev/null || [ ! -s "$WORK/SHA256SUMS.there" ]; then
        echo "error: $REMOTE_DIR/$VERSION/SHA256SUMS is not on the server - upload $VERSION first" >&2
        exit 1
    fi
    mapfile -t own < <(platform_files < "$WORK/SHA256SUMS.there")
    # The other platforms' files that name a newer version: that is the one
    # to get away from.
    echo "-ls -1 $REMOTE_DIR" > "$WORK/batch"
    mapfile -t others < <(run_sftp | sed -nE 's#^(.*/)?(LATEST-[A-Za-z]+-[A-Za-z0-9_]+)[[:space:]]*$#\2#p' \
                          | sort -u | grep -vxF -f <(printf '%s\n' LATEST "${own[@]}") || true)
    gone=()
    if [ ${#others[@]} -gt 0 ]; then
        while read -r name current; do
            if newer_than_this "$current"; then gone+=("$name"); fi
        done < <(latest_there "$REMOTE_DIR" "${others[@]}")
    fi
    write_latest "$REMOTE_DIR" LATEST "${own[@]}"
    if [ ${#gone[@]} -gt 0 ]; then
        printf "rm \"$REMOTE_DIR/%s\"\n" "${gone[@]}" > "$WORK/batch"
        run_sftp
        echo "Removed, newer than $VERSION, which has no such archive: ${gone[*]}"
    fi
    exit 0
fi

# The archives: the names SdkArchiveName gives, for this version only.
shopt -s nullglob
archives=()
for f in "$ARCHIVE_DIR"/UltraCanvas-SDK-*-"$VERSION"-*.tar.xz \
         "$ARCHIVE_DIR"/UltraCanvas-SDK-*-"$VERSION"-*.tar.gz \
         "$ARCHIVE_DIR"/UltraCanvas-SDK-*-"$VERSION"-*.zip; do
    archives+=("$(basename "$f")")
done
shopt -u nullglob
if [ ${#archives[@]} -eq 0 ]; then
    echo "error: no UltraCanvas-SDK-*-$VERSION-* archive in $ARCHIVE_DIR" >&2
    ls -la "$ARCHIVE_DIR" >&2
    exit 1
fi
if [ ${#archives[@]} -lt 3 ] && [ "$KEEP_LATEST" = 0 ]; then
    # The release job warns the same way: a leg that failed leaves a gap,
    # and the archives that exist are still worth publishing. Three rows
    # build every release, and Windows ARM adds one on a release dispatch
    # (build.yml). With --keep-latest some rows' archives are added, as few
    # as one: the macOS ones of every release come that way.
    echo "::warning::${#archives[@]} SDK archives for $VERSION, fewer than 3"
fi

# The archives first, each as <name>.part renamed over <name>. The batch: a
# leading '-' lets a command fail without ending the batch (the version
# directory exists on a re-run; there is no old file to remove on a first
# one). Everything else must succeed, or sftp exits non-zero.
target="$REMOTE_DIR/$VERSION"
{
    echo "-mkdir $target"
    for name in "${archives[@]}"; do
        echo "put \"$ARCHIVE_DIR/$name\" \"$target/$name.part\""
        echo "-rm \"$target/$name\""
        echo "rename \"$target/$name.part\" \"$target/$name\""
    done
} > "$WORK/batch"

echo "Uploading ${#archives[@]} archives to $ULTRAOS_SFTP_USER@$ULTRAOS_SFTP_HOST:$target"
run_sftp

# Then SHA256SUMS: this run's archives, and the lines of any other archive
# of the version an earlier run put there (see the head of this file) -
# read now, after the archives went up, not before.
rm -f "$WORK/SHA256SUMS.there"
echo "-get \"$target/SHA256SUMS\" \"$WORK/SHA256SUMS.there\"" > "$WORK/batch"
run_sftp >/dev/null || true
( cd "$ARCHIVE_DIR" && sha256sum "${archives[@]}" ) > "$WORK/SHA256SUMS.new"
{
    if [ -s "$WORK/SHA256SUMS.there" ]; then
        awk 'NR == FNR { here[$2] = 1; next } !($2 in here)' \
            "$WORK/SHA256SUMS.new" "$WORK/SHA256SUMS.there"
    fi
    cat "$WORK/SHA256SUMS.new"
} | sort -k 2 > "$WORK/SHA256SUMS"
chmod og+r "$WORK/SHA256SUMS"
kept=$(( $(wc -l < "$WORK/SHA256SUMS") - ${#archives[@]} ))
if [ "$kept" -gt 0 ]; then
    echo "SHA256SUMS keeps $kept line(s) of archives an earlier run uploaded"
fi
{
    echo "put \"$WORK/SHA256SUMS\" \"$target/SHA256SUMS.part\""
    echo "-rm \"$target/SHA256SUMS\""
    echo "rename \"$target/SHA256SUMS.part\" \"$target/SHA256SUMS\""
    echo "ls -l $target"
} > "$WORK/batch"
run_sftp
echo "Done: $target"

# LATEST and the platforms' own, once the version is complete - but for one
# that names a newer version already.
mapfile -t names < <(printf '%s\n' "${archives[@]}" | platform_files)
if [ "$KEEP_LATEST" = 1 ]; then
    echo "LATEST is left as it is (--keep-latest): the version's full release build moves it"
else
    names+=(LATEST)
fi
declare -A there=()
while read -r name current; do there[$name]=$current; done < <(latest_there "$REMOTE_DIR" "${names[@]}")
move=()
for name in "${names[@]}"; do
    if newer_than_this "${there[$name]:-}"; then
        echo "$name stays ${there[$name]}: it is newer than $VERSION"
    else
        move+=("$name")
    fi
done
if [ ${#move[@]} -gt 0 ]; then write_latest "$REMOTE_DIR" "${move[@]}"; fi

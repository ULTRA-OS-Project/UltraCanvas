#!/usr/bin/env bash
# scripts/ci-fetch-duckdb.sh - DuckDB's library, for UltraDatabase's tests.
#
# UltraDatabase loads DuckDB at run time, so no build needs it - but its tests
# do, or they skip. No runner image and no Ubuntu release carries it. This
# downloads DuckDB's own release for the machine it runs on (Linux, macOS,
# Windows under MSYS2), checks it against the SHA-256 written here, unpacks
# the library and duckdb.h into a folder and prints the library's path:
#
#   library="$(scripts/ci-fetch-duckdb.sh "$RUNNER_TEMP/duckdb")"
#   echo "ULTRADATABASE_DUCKDB_LIBRARY=$library" >> "$GITHUB_ENV"
#
# Usage:
#   scripts/ci-fetch-duckdb.sh [--previous | --oldest] FOLDER
#
#   --previous the release line before the current pin, which the driver treats
#              in its own way in places (DuckdbCursor); Linux only
#   --oldest   the oldest DuckDB the driver takes (kOldestMajor / kOldestMinor
#              in UltraDatabaseDuckdbApi.h); Linux only
#
# To move the pin: the new version and the checksums of its five archives,
# below (https://duckdb.org/install shows them). Nothing is written into the
# checkout or installed.
# Author: UltraCanvas Framework / ULTRA OS

set -euo pipefail

current=2.0.1
previous=1.5.6
oldest=1.4.4

version=$current
case "${1:-}" in
    --previous) version=$previous; shift ;;
    --oldest)   version=$oldest; shift ;;
esac
if [ $# -ne 1 ]; then
    echo "usage: ci-fetch-duckdb.sh [--previous | --oldest] FOLDER" >&2
    exit 2
fi
folder="$1"
# $RUNNER_TEMP is a Windows path there, backslashes and all.
if command -v cygpath >/dev/null 2>&1; then folder="$(cygpath -u "$folder")"; fi

case "$(uname -s)-$(uname -m)" in
    Linux-x86_64)                build=linux-amd64;   library=libduckdb.so ;;
    Linux-aarch64 | Linux-arm64) build=linux-arm64;   library=libduckdb.so ;;
    Darwin-*)                    build=osx-universal; library=libduckdb.dylib ;;
    # MSYS2 ("CLANG64_NT-10.0-20348"): the machine is that of its own programs,
    # emulated on ARM, so the environment it builds for decides.
    *_NT-*)
        library=duckdb.dll
        case "${MSYSTEM:-}" in CLANGARM64) build=windows-arm64 ;; *) build=windows-amd64 ;; esac ;;
    *) echo "ci-fetch-duckdb: no DuckDB release for $(uname -s) $(uname -m)" >&2; exit 1 ;;
esac

case "$version-$build" in
    2.0.1-linux-amd64)   sha256=e25502612fed533a243b61f23a2a574daad030e7e88906222a5f0ab30d06769e ;;
    2.0.1-linux-arm64)   sha256=811e8b4d0226f5e531f583aadc798070ffb33b350e3823be563a2ebeb2c68593 ;;
    2.0.1-osx-universal) sha256=9a4be5a2a31ad5bb8c92bf37f18d59b9c10a79b392d7848cabd6eb2e05837449 ;;
    2.0.1-windows-amd64) sha256=d51f23831423b82418ee1d5bae324484f9fbe4a2c2424fa5b6be3392453c62ce ;;
    2.0.1-windows-arm64) sha256=8b5a2b23f78f96bcf8b22204629f02f6b49e08383717338c6b5f951874d1f09e ;;
    1.5.6-linux-amd64)   sha256=b845005f5132a7d8180057c35e14a7626632258782f871a90861b19c1c03841b ;;
    1.5.6-linux-arm64)   sha256=b72ed9f05003f5e9d2015f7ceada6416b377d9dd33169cdde3c9e33897856eee ;;
    1.4.4-linux-amd64)   sha256=09cc288295964d897b47665d1898e16e8ef176cae9ea615797fc136eae15bd5d ;;
    1.4.4-linux-arm64)   sha256=768f66e0b40838d567a5524ae3901daa4823f4829fd1e6f3615d75ae55562b52 ;;
    *) echo "ci-fetch-duckdb: no checksum for DuckDB $version ($build)" >&2; exit 1 ;;
esac

# DuckDB 2 names and packs its releases otherwise than 1.x did.
case "$version" in
    1.*) archive="libduckdb-$build.zip" ;;
    *)   archive="duckdb-shared-libs-$build.tar.gz" ;;
esac

mkdir -p "$folder"
curl -fsSL --retry 5 --retry-all-errors -o "$folder/$archive" \
    "https://github.com/duckdb/duckdb/releases/download/v$version/$archive"

# Python, which every runner has: MSYS2 brings no unzip, macOS no sha256sum.
python3 -I - "$folder" "$archive" "$sha256" "$library" <<'PY'
import hashlib, pathlib, sys, tarfile, zipfile
folder, name, wanted, library = pathlib.Path(sys.argv[1]), *sys.argv[2:5]
archive = folder / name
found = hashlib.sha256(archive.read_bytes()).hexdigest()
if found != wanted:
    sys.exit(f"ci-fetch-duckdb: the download's SHA-256 is {found}, not {wanted}")
# The two files, by name and as bytes: nothing else an archive holds is written.
if name.endswith(".zip"):
    with zipfile.ZipFile(archive) as z:
        files = {member: z.read(member) for member in (library, "duckdb.h")}
else:
    with tarfile.open(archive, "r:gz") as t:
        files = {member: t.extractfile(member).read() for member in (library, "duckdb.h")}
for member, content in files.items():
    (folder / member).write_bytes(content)
archive.unlink()
PY

path="$(cd "$folder" && pwd)/$library"
if command -v cygpath >/dev/null 2>&1; then path="$(cygpath -m "$path")"; fi
echo "DuckDB $version ($build): $path" >&2
echo "$path"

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
#   scripts/ci-fetch-duckdb.sh [--oldest] FOLDER
#
#   --oldest   the oldest DuckDB the driver takes (kOldestMajor / kOldestMinor
#              in UltraDatabaseDuckdbApi.h) instead of the current pin; Linux
#              only
#
# To move the pin: the new version and the checksums of its five archives,
# below. Nothing is written into the checkout or installed.
# Version: 1.0.0
# Author: UltraCanvas Framework / ULTRA OS

set -euo pipefail

current=1.5.6
oldest=1.4.4

version=$current
if [ "${1:-}" = "--oldest" ]; then version=$oldest; shift; fi
if [ $# -ne 1 ]; then
    echo "usage: ci-fetch-duckdb.sh [--oldest] FOLDER" >&2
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
    1.5.6-linux-amd64)   sha256=b845005f5132a7d8180057c35e14a7626632258782f871a90861b19c1c03841b ;;
    1.5.6-linux-arm64)   sha256=b72ed9f05003f5e9d2015f7ceada6416b377d9dd33169cdde3c9e33897856eee ;;
    1.5.6-osx-universal) sha256=e0bc007d9b0094c0970ac1847a8601d10aad07cbd2910ce586ec810f77b638d6 ;;
    1.5.6-windows-amd64) sha256=44cf59583f9951d2cb09b1bf115a63ecb2d8901e363903029d86c7d8683fe96a ;;
    1.5.6-windows-arm64) sha256=c63285647e94c46d309b60d5dd1ff3cb2cdf9ca03e415a818ff7d8dbf838e0e8 ;;
    1.4.4-linux-amd64)   sha256=09cc288295964d897b47665d1898e16e8ef176cae9ea615797fc136eae15bd5d ;;
    1.4.4-linux-arm64)   sha256=768f66e0b40838d567a5524ae3901daa4823f4829fd1e6f3615d75ae55562b52 ;;
    *) echo "ci-fetch-duckdb: no checksum for DuckDB $version ($build)" >&2; exit 1 ;;
esac

mkdir -p "$folder"
curl -fsSL --retry 5 --retry-all-errors -o "$folder/download.zip" \
    "https://github.com/duckdb/duckdb/releases/download/v$version/libduckdb-$build.zip"

# Python, which every runner has: MSYS2 brings no unzip, macOS no sha256sum.
python3 -I - "$folder" "$sha256" "$library" <<'PY'
import hashlib, pathlib, sys, zipfile
folder, wanted, library = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3]
archive = folder / "download.zip"
found = hashlib.sha256(archive.read_bytes()).hexdigest()
if found != wanted:
    sys.exit(f"ci-fetch-duckdb: the download's SHA-256 is {found}, not {wanted}")
with zipfile.ZipFile(archive) as z:
    for name in (library, "duckdb.h"):
        (folder / name).write_bytes(z.read(name))
archive.unlink()
PY

path="$(cd "$folder" && pwd)/$library"
if command -v cygpath >/dev/null 2>&1; then path="$(cygpath -m "$path")"; fi
echo "DuckDB $version ($build): $path" >&2
echo "$path"

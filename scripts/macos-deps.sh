#!/usr/bin/env bash
# scripts/macos-deps.sh - build the libraries the macOS apps bundle, for the
# oldest macOS they support, and print the prefix they are installed in.
#
# Homebrew builds each bottle for the macOS of the machine that built it, and
# dyld refuses a library built for a newer macOS than the one running - so
# apps bundling Homebrew's libraries start only on the build machine's macOS
# and newer. This builds the same libraries with vcpkg instead, from the
# manifest, overlay ports and triplets in MacOS/deps/, with
# VCPKG_OSX_DEPLOYMENT_TARGET from the triplet (MacOS/deps/README.md).
#
# Usage: scripts/macos-deps.sh
#   Prints the install prefix (<install root>/<triplet>) as its last line.
#   Pass it to CMake as -DULTRACANVAS_MACOS_DEPS_PREFIX=<prefix> and to
#   package-macos.sh as UC_MACOS_DEPS_PREFIX=<prefix>.
#
# Environment:
#   UC_VCPKG_ROOT          vcpkg checkout (default: .vcpkg/vcpkg). Cloned at
#                          VCPKG_COMMIT below and bootstrapped when missing.
#   UC_DEPS_INSTALL_ROOT   install root (default: ~/.cache/ultracanvas/vcpkg-installed,
#                          or $XDG_CACHE_HOME/ultracanvas/... when that is set).
#                          Must be outside the source tree: the build exports
#                          the prefix's lib directory with the UltraCanvas
#                          package, and CMake's install(EXPORT) refuses a link
#                          directory inside the source or build tree.
#   UC_VCPKG_KEEP_GOING=1  build every port it can and list all failures,
#                          instead of stopping at the first
#   UC_VCPKG_ONLY_DOWNLOADS=1  download every port's sources and tools and build
#                          nothing (vcpkg install --only-downloads); prints no
#                          prefix, and fails when a source is missing. CI runs
#                          it to fill its asset cache.
#   VCPKG_BINARY_SOURCES   vcpkg's own binary cache setting (CI points it at a
#                          directory it restores and saves between runs)
#   X_VCPKG_ASSET_SOURCES  vcpkg's asset cache setting: where downloaded sources
#                          are kept and looked for first (CI points it at a
#                          directory it restores and saves between runs)
#   VCPKG_DOWNLOADS        vcpkg's own setting: its downloads folder
#   MACOSX_DEPLOYMENT_TARGET  when set, must match the triplet's target
#   UC_MACOS_ARCH          the architecture to build for, arm64 or x86_64
#                          (default: this machine's). x86_64 on Apple silicon
#                          is how CI builds the Intel libraries: the compilers
#                          are told the architecture, and Rosetta runs what a
#                          port builds and then runs.
#   UC_NET_ATTEMPTS        tries for each download of vcpkg itself (default 4)
#   UC_NET_RETRY_DELAY     seconds before the second try, doubled for each
#                          one after it (default 15)
#
# Needs Xcode's command line tools, git, and the build tools vcpkg's ports
# expect on macOS: brew install autoconf autoconf-archive automake libtool nasm pkg-config
# and, for the sources' second address (vcpkg_seed_gnu_sources.py), gzip: GNU's.

set -euo pipefail

# The vcpkg ports tree the manifest resolves against. Moving it updates every
# library to that commit's versions - check the overlays in MacOS/deps/ports
# (and drop the ones vcpkg has caught up with) when you do.
VCPKG_COMMIT=19780d9cdf84d0944cf9a318666703b89ab6629c # 2026-10-04

ROOT=$(cd "$(dirname "$0")/.." && pwd)
DEPS_DIR="$ROOT/MacOS/deps"
VCPKG_ROOT="${UC_VCPKG_ROOT:-$ROOT/.vcpkg/vcpkg}"
INSTALL_ROOT="${UC_DEPS_INSTALL_ROOT:-${XDG_CACHE_HOME:-$HOME/.cache}/ultracanvas/vcpkg-installed}"

if [ "$(uname -s)" != "Darwin" ]; then
    echo "macos-deps: this builds macOS libraries and runs on macOS only" >&2
    exit 1
fi

# The libraries are built for UC_MACOS_ARCH, this machine's architecture when
# it is not set; the tools some ports build to build themselves (vcpkg's host
# triplet) are always for this machine.
case "$(uname -m)" in
    arm64)  host=arm64-osx ;;
    x86_64) host=x64-osx ;;
    *) echo "macos-deps: unsupported architecture $(uname -m)" >&2; exit 1 ;;
esac
case "${UC_MACOS_ARCH:-$(uname -m)}" in
    arm64)  triplet=arm64-osx-ultracanvas ;;
    x86_64) triplet=x64-osx-ultracanvas ;;
    *) echo "macos-deps: UC_MACOS_ARCH=${UC_MACOS_ARCH:-} is neither arm64 nor x86_64" >&2; exit 1 ;;
esac

# The deployment target lives in the triplet; CI also exports it for its own
# compiler runs. Two numbers that must agree are checked, not trusted.
triplet_target=$(sed -nE 's/^set\(VCPKG_OSX_DEPLOYMENT_TARGET[[:space:]]+([0-9.]+)\).*/\1/p' \
    "$DEPS_DIR/triplets/$triplet.cmake")
if [ -n "${MACOSX_DEPLOYMENT_TARGET:-}" ] && [ "$MACOSX_DEPLOYMENT_TARGET" != "$triplet_target" ]; then
    echo "macos-deps: MACOSX_DEPLOYMENT_TARGET=$MACOSX_DEPLOYMENT_TARGET, but $triplet.cmake builds for $triplet_target" >&2
    exit 1
fi

# The prefix ends up in the UltraCanvas package's exported link directories,
# and CMake refuses to generate an install(EXPORT) whose link directories lie
# inside the source or build tree ("... which is prefixed in the source
# directory"). The default used to be .vcpkg/installed in the checkout, and
# every macOS build failed at configure that way. Refuse such a root here,
# before an hour of building, rather than at CMake's generate step.
mkdir -p "$INSTALL_ROOT"
INSTALL_ROOT=$(cd "$INSTALL_ROOT" && pwd -P)
case "$INSTALL_ROOT/" in
    "$(cd "$ROOT" && pwd -P)/"*)
        echo "macos-deps: the install root $INSTALL_ROOT is inside the source tree, where CMake" >&2
        echo "  refuses to export link directories from; set UC_DEPS_INSTALL_ROOT outside $ROOT" >&2
        exit 1 ;;
esac

# Runs a download again when it fails: UC_NET_ATTEMPTS tries in all, waiting
# UC_NET_RETRY_DELAY seconds before the second and twice as long before each
# one after it (15 + 30 + 60 s by default). On pull request #1492 the macOS
# Intel row stopped here at once on "fatal: unable to access
# 'https://github.com/microsoft/vcpkg/': Could not resolve host: github.com" -
# the runner's DNS was briefly down - and its only re-run then cost five
# hours. Only the download of vcpkg itself is retried here: vcpkg retries its
# own source downloads, and CI keeps those in its asset cache.
retry() {
    local attempts=${UC_NET_ATTEMPTS:-4} delay=${UC_NET_RETRY_DELAY:-15} n=1
    until "$@"; do
        if [ "$n" -ge "$attempts" ]; then
            echo "macos-deps: failed $n time(s), giving up: $*" >&2
            return 1
        fi
        echo "macos-deps: failed (try $n of $attempts), trying again in ${delay}s: $*" >&2
        sleep "$delay"
        n=$((n + 1))
        delay=$((delay * 2))
    done
}

# vcpkg at the pinned commit: a shallow fetch of that one commit, so the
# checkout costs seconds rather than vcpkg's whole history. The bootstrap
# downloads the vcpkg tool from GitHub with curl --retry, which tries again
# after a timeout or a server error but not after a host that did not
# resolve, so it is retried as well; it removes a partial download first.
if [ ! -x "$VCPKG_ROOT/vcpkg" ] || [ "$(git -C "$VCPKG_ROOT" rev-parse HEAD 2>/dev/null)" != "$VCPKG_COMMIT" ]; then
    echo "macos-deps: checking out vcpkg $VCPKG_COMMIT into $VCPKG_ROOT" >&2
    mkdir -p "$VCPKG_ROOT"
    git -C "$VCPKG_ROOT" init -q
    retry git -C "$VCPKG_ROOT" fetch -q --depth 1 https://github.com/microsoft/vcpkg "$VCPKG_COMMIT"
    git -C "$VCPKG_ROOT" checkout -q --force FETCH_HEAD
    retry "$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics >&2
fi

args=(
    install
    "--x-manifest-root=$DEPS_DIR"
    "--x-install-root=$INSTALL_ROOT"
    "--triplet=$triplet"
    "--host-triplet=$host"
    --clean-after-build
)
[ "${UC_VCPKG_KEEP_GOING:-}" = "1" ] && args+=(--keep-going)
only_downloads=0
if [ "${UC_VCPKG_ONLY_DOWNLOADS:-}" = "1" ]; then
    only_downloads=1
    args+=(--only-downloads)
fi

if [ "$only_downloads" = 1 ]; then
    echo "macos-deps: downloading the sources for $triplet (building nothing)" >&2
else
    echo "macos-deps: building for $triplet (macOS $triplet_target and newer)" >&2
fi
# The sources whose own servers fail a build now and then - GNU's, and
# gitlab.freedesktop.org, the only address of pixman, freetype and fontconfig -
# fetched from mirrors beforehand, each checked against the port's SHA512: into
# the asset cache when that is a folder (vcpkg does not add to it what it finds
# in its downloads folder), else into the downloads folder. What no mirror has,
# vcpkg downloads itself as before, so this never fails the build.
asset_cache=$(sed -nE 's|^(.*;)?x-azurl,file://([^,;]+).*$|\2|p' <<<"${X_VCPKG_ASSET_SOURCES:-}")
if [ -n "$asset_cache" ]; then
    seed_into=(--asset-cache "$asset_cache")
else
    seed_into=(--downloads "${VCPKG_DOWNLOADS:-$VCPKG_ROOT/downloads}")
fi
python3 "$ROOT/scripts/vcpkg_seed_gnu_sources.py" --vcpkg-root "$VCPKG_ROOT" \
    --manifest "$DEPS_DIR" --overlay "$DEPS_DIR/ports" "${seed_into[@]}" >&2 || true

# The ports whose source did not download, from the log $1 of an
# --only-downloads run. vcpkg ends such a run with success whatever is missing:
# nothing is built, so every port stops early, one whose download failed like
# all the others, and only the port's own message tells them apart.
missing_sources() {
    awk '
        /^Building [a-z0-9]/ { port = $2; sub(/[^a-z0-9-].*$/, "", port) }
        /Download failed, halting portfile/ ||
        /existing downloaded file had an unexpected hash/ ||
        /Command failed: .*git"? fetch / { if (!(port in named)) { named[port] = 1; print port } }
    ' "$1"
}

# Build output to stderr, so the prefix is the only thing on stdout; a copy
# is kept to find the ports that failed.
vcpkg_log=$(mktemp "${TMPDIR:-/tmp}/macos-deps.XXXXXX")
trap 'rm -f "$vcpkg_log"' EXIT
# vcpkg takes the architecture from its triplets, the libraries' and the
# host tools' each from its own. CMake's switches for an x86_64 build on
# Apple silicon, which CI sets for the application build, would reach every
# port's CMake through the environment and tell the host tools' build it is
# on an Intel Mac: they are taken out for vcpkg.
if ! env -u CMAKE_APPLE_SILICON_PROCESSOR -u CMAKE_OSX_ARCHITECTURES \
        VCPKG_ROOT="$VCPKG_ROOT" "$VCPKG_ROOT/vcpkg" "${args[@]}" 2>&1 | tee "$vcpkg_log" >&2; then
    # vcpkg names a failed port's logs but does not show them, and in CI they
    # go with the machine: print them. Every port leaves its logs in
    # buildtrees, so pick the failed ones from vcpkg's "building <port>:<triplet>
    # failed with: ..." lines and its end summary.
    failed=$(grep -oE '[a-z0-9][a-z0-9-]*:[a-z0-9-]+( failed with)?: [A-Z_]+' "$vcpkg_log" \
        | grep -vE ': (SUCCEEDED|CASCADED_[A-Z_]*)$' | cut -d: -f1 | sort -u | tr '\n' ' ' || true)
    for port in $failed; do
        for log in "$VCPKG_ROOT/buildtrees/$port"/*.log; do
            [ -f "$log" ] || continue
            echo "::group::$port/$(basename "$log") (last 80 lines)" >&2
            tail -n 80 "$log" >&2
            echo "::endgroup::" >&2
        done
    done
    echo "macos-deps: vcpkg failed; ports that failed to build: ${failed:-none named - see the vcpkg output above}" >&2
    grep -E 'failed with: |: (BUILD_FAILED|POST_BUILD_CHECKS_FAILED|FILE_CONFLICTS|CASCADED_)' "$vcpkg_log" >&2 || true
    exit 1
fi

# On pull request #1691 vcpkg ended with success without pixman's source: CI
# saved an asset cache that lacked it, and no later run would have filled it.
if [ "$only_downloads" = 1 ]; then
    missing=$(missing_sources "$vcpkg_log" | tr '\n' ' ')
    if [ -n "$missing" ]; then
        echo "macos-deps: not every source downloaded, missing: $missing" >&2
        exit 1
    fi
    echo "macos-deps: every source downloaded" >&2
    exit 0
fi

prefix="$INSTALL_ROOT/$triplet"
if [ ! -d "$prefix/lib/pkgconfig" ]; then
    echo "macos-deps: vcpkg finished but $prefix/lib/pkgconfig does not exist" >&2
    exit 1
fi
echo "$prefix"

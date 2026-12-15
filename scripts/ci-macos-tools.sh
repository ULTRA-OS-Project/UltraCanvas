#!/usr/bin/env bash
# scripts/ci-macos-tools.sh - the build tools a macOS CI job needs, installed
# without compiling them.
#
# `brew install a b c` does three things a CI job does not want. It upgrades
# every formula of the list the runner image already has to today's version,
# so the tools change under a job from one run to the next. It compiles what
# has no bottle: Homebrew stopped building bottles for x86_64 Macs in
# September 2026, and on 2026-12-12 the Intel row of the Build workflow spent
# its 15 minutes compiling cmake 4.5.1 and ccache with fifteen dependencies,
# llvm, rust and openssl among them, and went red before a line of the
# project was compiled. And it does not say whether the tools are there
# afterwards. So:
#
#   - a formula the image already has is kept at the version it has;
#   - only a missing one is installed;
#   - on an Intel Mac, ccache and ninja are not taken from Homebrew at all but
#     from their own releases (one universal file each, linking libc++ and
#     libSystem alone), pinned by version and SHA-256 below - a new version
#     is a new pair of lines here;
#   - each tool is then looked for on PATH, so a missing one fails this step
#     rather than one twenty minutes into the build.
#
# Usage:
#   scripts/ci-macos-tools.sh FORMULA...
#
#   FORMULA   a Homebrew formula: cmake pkg-config ccache autoconf
#             autoconf-archive automake libtool nasm ninja ...
#
# In a GitHub Actions job a tool taken from its own release is added to
# GITHUB_PATH for the steps that follow; RUNNER_TEMP (or TMPDIR) holds it.

set -euo pipefail

CCACHE_VERSION=4.14.4
CCACHE_SHA256=de1429cbcd37d761c5b01153aa99f6f7df7b9a6796d0bd6661bea72782954c72
NINJA_VERSION=1.13.2
NINJA_SHA256=c99048673aa765960a99cf10c6ddb9f1fad506099ff0a0e137ad8960a88f321b

if [ "$(uname -s)" != "Darwin" ]; then
    echo "ci-macos-tools: this installs macOS build tools and runs on macOS only" >&2
    exit 1
fi
if [ "$#" -eq 0 ]; then
    echo "usage: scripts/ci-macos-tools.sh FORMULA..." >&2
    exit 2
fi

work="${RUNNER_TEMP:-${TMPDIR:-/tmp}}/ci-macos-tools"
mkdir -p "$work"

# The command a formula is known by on PATH (nothing for one that installs
# no program of its own name).
command_of() {
    case "$1" in
        pkg-config|pkgconf) echo pkg-config ;;
        libtool)            echo glibtool ;;   # Apple's own libtool is another program
        autoconf-archive)   echo "" ;;         # macros only
        *)                  echo "$1" ;;
    esac
}

# The name `brew list` knows a formula by: pkg-config is an alias.
formula_of() {
    case "$1" in
        pkg-config) echo pkgconf ;;
        *)          echo "$1" ;;
    esac
}

# download URL SHA256 FILE - with curl's retries, and refused unless the
# checksum matches.
download() {
    curl -fsSL --connect-timeout 20 --retry 5 --retry-all-errors --retry-delay 10 -o "$3" "$1"
    echo "$2  $3" | shasum -a 256 -c - >&2
}

# use_dir DIR - put DIR on PATH, here and in the job's later steps.
use_dir() {
    export PATH="$1:$PATH"
    if [ -n "${GITHUB_PATH:-}" ]; then echo "$1" >> "$GITHUB_PATH"; fi
}

upstream_ccache() {
    local dir="$work/ccache-$CCACHE_VERSION-darwin"
    download "https://github.com/ccache/ccache/releases/download/v$CCACHE_VERSION/ccache-$CCACHE_VERSION-darwin.tar.gz" \
        "$CCACHE_SHA256" "$work/ccache-darwin.tar.gz"
    tar -xzf "$work/ccache-darwin.tar.gz" -C "$work"
    use_dir "$dir"
    echo "ccache $CCACHE_VERSION from its own release"
}

upstream_ninja() {
    local dir="$work/ninja-$NINJA_VERSION"
    download "https://github.com/ninja-build/ninja/releases/download/v$NINJA_VERSION/ninja-mac.zip" \
        "$NINJA_SHA256" "$work/ninja-mac.zip"
    mkdir -p "$dir"
    unzip -q -o "$work/ninja-mac.zip" -d "$dir"
    chmod +x "$dir/ninja"
    use_dir "$dir"
    echo "ninja $NINJA_VERSION from its own release"
}

# The GitHub macOS runner image pre-taps aws/tap (for aws-sam-cli), and
# Homebrew's tap-trust check prints a multi-line "not trusted" warning on
# every brew invocation while it is present. Nothing here comes from it, so
# drop the tap - Homebrew's own first suggestion, and better than trusting a
# tap that is never used. A runner image without it must not fail the step.
brew untap aws/tap 2>/dev/null || true

# Keep what is installed, and leave what depends on it alone.
export HOMEBREW_NO_INSTALL_UPGRADE=1
export HOMEBREW_NO_INSTALLED_DEPENDENTS_CHECK=1
export HOMEBREW_NO_INSTALL_CLEANUP=1

intel=false
[ "$(uname -m)" = x86_64 ] && intel=true

missing=()
for name in "$@"; do
    formula=$(formula_of "$name")
    if [ "$intel" = true ] && { [ "$name" = ccache ] || [ "$name" = ninja ]; }; then
        if command -v "$name" >/dev/null 2>&1; then
            echo "kept: $name ($(command -v "$name"))"
        else
            "upstream_$name"
        fi
    elif brew list --versions "$formula" >/dev/null 2>&1; then
        echo "kept: $(brew list --versions "$formula")"
    else
        missing+=("$name")
    fi
done

if [ "${#missing[@]}" -gt 0 ]; then
    echo "installing: ${missing[*]}"
    brew install "${missing[@]}"
fi

status=0
for name in "$@"; do
    tool=$(command_of "$name")
    [ -n "$tool" ] || continue
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "::error::ci-macos-tools: $tool ($name) is not on PATH after the install" >&2
        status=1
    fi
done
exit "$status"

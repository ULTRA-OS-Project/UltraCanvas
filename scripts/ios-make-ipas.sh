#!/usr/bin/env bash
# scripts/ios-make-ipas.sh - from apps built for iOS devices and a folder of
# provisioning profiles, make every .ipa the profiles allow: one per app and
# per kind of profile that fits it.
#
# Usage: scripts/ios-make-ipas.sh <profiles folder or file> <out folder> <App.app>...
#
#   <App>-development.ipa   a development profile: installs on the devices the
#                           profile lists, and a debugger may attach
#   <App>-adhoc.ipa         an ad hoc profile: installs on the devices it lists
#   <App>-appstore.ipa      an App Store profile: for App Store Connect and
#                           TestFlight (Transporter, or `xcrun altool
#                           --upload-app`); installs on no device directly
#   <App>-enterprise.ipa    an in-house profile
#
# Each is a signed copy: the apps given are left as they were (unsigned, if
# they were). The identity is the one in the keychain whose certificate the
# profile names, so the keychain needs each profile's certificate with its
# private key - an Apple Development one for development profiles, an Apple
# Distribution one for the rest. A profile without its identity is reported
# and passed over; it is an error only when nothing at all could be signed.
#
# .github/workflows/ios-build.yml runs this when the repository has the
# signing secrets (UltraCanvas/OS/iOS/README.md, "Signed packages from CI").
# Needs macOS with Xcode.
set -euo pipefail

usage="usage: ios-make-ipas.sh <profiles folder or file> <out folder> <App.app>..."
profiles="${1:?$usage}"
out="${2:?$usage}"
shift 2
[ "$#" -ge 1 ] || { echo "$usage" >&2; exit 2; }
[ -e "$profiles" ] || { echo "ios-make-ipas: no profiles at '$profiles'" >&2; exit 2; }

here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$out"

echo "ios-make-ipas: the profiles"
python3 "$here/ios-profile.py" list "$profiles" || { echo "ios-make-ipas: no provisioning profile in '$profiles'" >&2; exit 2; }
echo

made=0
report=""
for app in "$@"; do
    [ -f "$app/Info.plist" ] || { echo "ios-make-ipas: '$app' is not an app bundle" >&2; exit 2; }
    name="$(basename "$app" .app)"
    bundle_id="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$app/Info.plist")"
    kinds="$(python3 "$here/ios-profile.py" kinds --bundle-id "$bundle_id" "$profiles")"
    if [ -z "$kinds" ]; then
        echo "ios-make-ipas: no profile fits $name ($bundle_id) - not signed"
        report="$report| $name | $bundle_id | - | no profile fits this bundle identifier |"$'\n'
        continue
    fi
    while IFS=$'\t' read -r kind profile; do
        [ -n "$kind" ] || continue
        copy="$work/$kind/$name.app"
        mkdir -p "$work/$kind"
        ditto "$app" "$copy"
        status=0
        "$here/ios-sign-app.sh" "$copy" auto "$profile" || status=$?
        if [ "$status" -eq 3 ]; then
            echo "ios-make-ipas: $name: the $kind profile's certificate is not in the keychain - passed over"
            report="$report| $name | $bundle_id | $kind | the profile's certificate (with its key) is not in the keychain |"$'\n'
            continue
        elif [ "$status" -ne 0 ]; then
            exit "$status"
        fi
        "$here/ios-package-ipa.sh" "$copy" "$out/$name-$kind.ipa"
        made=$((made + 1))
        report="$report| $name | $bundle_id | $kind | \`$name-$kind.ipa\` ($(du -h "$out/$name-$kind.ipa" | cut -f1)) |"$'\n'
    done <<<"$kinds"
done

if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
    {
        echo "### Signed iOS packages"
        echo
        echo "| app | bundle identifier | profile | package |"
        echo "|---|---|---|---|"
        printf '%s' "$report"
        echo
    } >> "$GITHUB_STEP_SUMMARY"
fi

if [ "$made" -eq 0 ]; then
    echo "ios-make-ipas: nothing was signed: no profile fits an app's bundle identifier with its certificate in the keychain" >&2
    exit 1
fi
echo "ios-make-ipas: $made package(s) in $out"

#!/usr/bin/env bash
# scripts/ios-sign-app.sh - sign an UltraCanvas app built for iOS devices so
# it installs on an iPhone or iPad, or goes to App Store Connect: phase 6 of
# Docs/UltraCanvas/iOSPortInvestigation.md.
#
# Usage: scripts/ios-sign-app.sh <App.app> <identity|auto> <profile or folder> [kind]
#   <App.app>      the bundle the iphoneos build made (build-ios-device/...)
#   <identity>     a signing identity in the keychain, as `security
#                  find-identity -v -p codesigning` lists it, e.g.
#                  "Apple Development: Jane Doe (ABCDE12345)"; or `auto`: the
#                  identity in the keychain whose certificate the profile
#                  names
#   <profile>      a provisioning profile for the app's bundle identifier
#                  (configure with -DULTRACANVAS_IOS_BUNDLE_PREFIX=<yours>),
#                  naming the identity's certificate (and, unless it is an
#                  App Store profile, the device); or a folder of profiles,
#                  from which the best one for the app is taken
#   [kind]         with a folder: development, adhoc, appstore or enterprise,
#                  when it holds more than one kind for the app
#
# The app is built with Ninja, not Xcode, so nothing signs it during the
# build; this does what Xcode would: it puts the profile in the bundle as
# embedded.mobileprovision and signs the bundle with the entitlements the
# profile grants, the app's own identifier in place of a wildcard
# (scripts/ios-profile.py). The app links every library statically, so there
# are no frameworks inside to sign first. Then install and start it:
#   xcrun devicectl device install app --device <device> <App.app>
#   xcrun devicectl device process launch --device <device> <bundle id>
# An app signed with an App Store profile installs on no device directly: it
# is packed (scripts/ios-package-ipa.sh) and uploaded, and comes back through
# TestFlight.
#
# Needs macOS with Xcode (codesign, security, PlistBuddy, python3).
set -euo pipefail

usage="usage: ios-sign-app.sh <App.app> <identity|auto> <profile.mobileprovision or folder> [kind]"
app="${1:?$usage}"
identity="${2:?$usage}"
profile="${3:?$usage}"
kind="${4:-}"

here="$(cd "$(dirname "$0")" && pwd)"
profiles="$here/ios-profile.py"

[ -d "$app" ] && [ -f "$app/Info.plist" ] || { echo "ios-sign-app: '$app' is not an app bundle" >&2; exit 2; }
[ -e "$profile" ] || { echo "ios-sign-app: no profile at '$profile'" >&2; exit 2; }

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
buddy=/usr/libexec/PlistBuddy

bundle_id="$("$buddy" -c 'Print :CFBundleIdentifier' "$app/Info.plist")"

# A folder: the best profile in it for this app (an exact identifier before a
# wildcard, expired ones never).
if [ -d "$profile" ]; then
    pick=(pick --bundle-id "$bundle_id")
    [ -n "$kind" ] && pick+=(--kind "$kind")
    if ! chosen="$(python3 "$profiles" "${pick[@]}" "$profile")"; then
        echo "  (configure with -DULTRACANVAS_IOS_BUNDLE_PREFIX=... to match a profile; those there:)" >&2
        python3 "$profiles" list "$profile" >&2 || true
        exit 1
    fi
    profile="$chosen"
fi

# The entitlements to sign with; this also refuses a profile for another app
# (its application-identifier is <team>.<bundle id>, which may end in a
# wildcard).
if ! python3 "$profiles" entitlements --bundle-id "$bundle_id" "$profile" "$work/entitlements.plist"; then
    echo "  (configure with -DULTRACANVAS_IOS_BUNDLE_PREFIX=... to match)" >&2
    exit 1
fi
profile_kind="$(python3 "$profiles" field "$profile" kind)"
team="$(python3 "$profiles" field "$profile" team)"

# The binary must be a device binary (LC_BUILD_VERSION platform 2), not the
# simulator's (7): a simulator build signs, and then does not install.
exe="$app/$("$buddy" -c 'Print :CFBundleExecutable' "$app/Info.plist")"
platforms="$(otool -l "$exe" | awk '/cmd LC_BUILD_VERSION/ {b=1; next} b && $1=="platform" {print $2; b=0}' | sort -u | tr '\n' ' ')"
if [ "${platforms% }" != "2" ]; then
    echo "ios-sign-app: $exe is built for platform(s) ${platforms:-none}, not iOS devices (2)" >&2
    exit 1
fi

# auto: the first certificate the profile names that the keychain has an
# identity (the certificate and its private key) for.
if [ "$identity" = "auto" ]; then
    have="$(security find-identity -v -p codesigning || true)"
    identity=""
    for sha in $(python3 "$profiles" field "$profile" certificates); do
        if grep -q "$sha" <<<"$have"; then identity="$sha"; break; fi
    done
    if [ -z "$identity" ]; then
        echo "ios-sign-app: no identity in the keychain for the $profile_kind profile '$(python3 "$profiles" field "$profile" name)'" >&2
        echo "  (its certificates: $(python3 "$profiles" field "$profile" certificates | tr '\n' ' '))" >&2
        echo "  The keychain's identities:" >&2
        echo "${have:-  none}" >&2
        exit 3
    fi
fi

cp "$profile" "$app/embedded.mobileprovision"
codesign --force --sign "$identity" --entitlements "$work/entitlements.plist" \
         --generate-entitlement-der --timestamp=none "$app"
codesign --verify --strict --verbose=2 "$app"
echo "ios-sign-app: signed $app ($bundle_id, team $team, $profile_kind profile)"

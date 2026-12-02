#!/usr/bin/env bash
# scripts/ios-sign-app.sh - sign an UltraCanvas app built for iOS devices so
# it installs on an iPhone or iPad: phase 6 of
# Docs/UltraCanvas/iOSPortInvestigation.md.
#
# Usage: scripts/ios-sign-app.sh <App.app> <identity> <profile.mobileprovision>
#   <App.app>      the bundle the iphoneos build made (build-ios-device/...)
#   <identity>     a signing identity in the keychain, as `security
#                  find-identity -v -p codesigning` lists it, e.g.
#                  "Apple Development: Jane Doe (ABCDE12345)"
#   <profile>      a provisioning profile for the app's bundle identifier
#                  (configure with -DULTRACANVAS_IOS_BUNDLE_PREFIX=<yours>),
#                  listing the device and the identity's certificate
#
# The app is built with Ninja, not Xcode, so nothing signs it during the
# build; this does what Xcode would: it puts the profile in the bundle as
# embedded.mobileprovision and signs the bundle with the entitlements the
# profile grants. The app links every library statically, so there are no
# frameworks inside to sign first. Then install and start it:
#   xcrun devicectl device install app --device <device> <App.app>
#   xcrun devicectl device process launch --device <device> <bundle id>
#
# Needs macOS with Xcode (codesign, security, PlistBuddy).
set -euo pipefail

app="${1:?usage: ios-sign-app.sh <App.app> <identity> <profile.mobileprovision>}"
identity="${2:?usage: ios-sign-app.sh <App.app> <identity> <profile.mobileprovision>}"
profile="${3:?usage: ios-sign-app.sh <App.app> <identity> <profile.mobileprovision>}"

[ -d "$app" ] && [ -f "$app/Info.plist" ] || { echo "ios-sign-app: '$app' is not an app bundle" >&2; exit 2; }
[ -f "$profile" ] || { echo "ios-sign-app: no profile at '$profile'" >&2; exit 2; }

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
buddy=/usr/libexec/PlistBuddy

# The profile is a signed CMS message around a property list.
security cms -D -i "$profile" > "$work/profile.plist"
"$buddy" -x -c 'Print :Entitlements' "$work/profile.plist" > "$work/entitlements.plist"

# The profile must be for this app: its application-identifier is
# <team>.<bundle id>, where the bundle id may end in a wildcard.
app_id="$("$buddy" -c 'Print :Entitlements:application-identifier' "$work/profile.plist")"
profile_bundle="${app_id#*.}"
bundle_id="$("$buddy" -c 'Print :CFBundleIdentifier' "$app/Info.plist")"
# shellcheck disable=SC2254  # the profile's id is a pattern on purpose
case "$bundle_id" in
    $profile_bundle) ;;
    *) echo "ios-sign-app: the profile is for '$profile_bundle', the app is '$bundle_id'" >&2
       echo "  (configure with -DULTRACANVAS_IOS_BUNDLE_PREFIX=... to match)" >&2
       exit 1 ;;
esac

# The binary must be a device binary (LC_BUILD_VERSION platform 2), not the
# simulator's (7): a simulator build signs, and then does not install.
exe="$app/$("$buddy" -c 'Print :CFBundleExecutable' "$app/Info.plist")"
platforms="$(otool -l "$exe" | awk '/cmd LC_BUILD_VERSION/ {b=1; next} b && $1=="platform" {print $2; b=0}' | sort -u | tr '\n' ' ')"
if [ "${platforms% }" != "2" ]; then
    echo "ios-sign-app: $exe is built for platform(s) ${platforms:-none}, not iOS devices (2)" >&2
    exit 1
fi

cp "$profile" "$app/embedded.mobileprovision"
codesign --force --sign "$identity" --entitlements "$work/entitlements.plist" \
         --generate-entitlement-der --timestamp=none "$app"
codesign --verify --strict --verbose=2 "$app"
echo "ios-sign-app: signed $app ($bundle_id, team ${app_id%%.*})"

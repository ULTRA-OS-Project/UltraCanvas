#!/usr/bin/env bash
# scripts/ios-package-ipa.sh - pack a signed iOS app as an .ipa, the file
# Apple Configurator, an MDM, TestFlight's Transporter or `xcrun devicectl
# device install app` take.
#
# Usage: scripts/ios-package-ipa.sh <App.app> <out.ipa>
#   <App.app> signed first (scripts/ios-sign-app.sh): an .ipa is a zip of
#   Payload/<App>.app, and a signature is checked when it is installed.
#
# Needs macOS (ditto keeps the bundle's attributes and symbolic links).
set -euo pipefail

app="${1:?usage: ios-package-ipa.sh <App.app> <out.ipa>}"
out="${2:?usage: ios-package-ipa.sh <App.app> <out.ipa>}"
[ -f "$app/Info.plist" ] || { echo "ios-package-ipa: '$app' is not an app bundle" >&2; exit 2; }
if ! codesign --verify --strict "$app" 2>/dev/null; then
    echo "ios-package-ipa: '$app' is not signed (scripts/ios-sign-app.sh signs it)" >&2
    exit 1
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/Payload"
ditto "$app" "$work/Payload/$(basename "$app")"
rm -f "$out"
(cd "$work" && ditto -c -k --sequesterRsrc --keepParent Payload "payload.zip")
mv "$work/payload.zip" "$out"
echo "ios-package-ipa: $out ($(du -h "$out" | cut -f1))"

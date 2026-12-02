#!/usr/bin/env bash
# scripts/ios-app-icon.sh - give an UltraCanvas app built for iOS its home
# screen icon: what Xcode does from an asset catalog, for a Ninja build.
#
# Usage: scripts/ios-app-icon.sh <icon.png> <App.app> <iphoneos|iphonesimulator> <minimum iOS>
#
# The picture (any size, any aspect - an application's media/appicon/*.png) is
# fitted into a 1024 x 1024 square on white, the single size iOS 16 and later
# scale every icon from. actool compiles it into the bundle's Assets.car, and
# the icon keys it reports (CFBundleIcons, CFBundleIcons~ipad) are merged into
# the bundle's Info.plist. CMakeLists.txt runs this after each link of an iOS
# app. The App Store wants that 1024 picture without transparency: an app
# that ships there gives an opaque one of its own.
#
# Needs macOS with Xcode (sips, actool, PlistBuddy).
set -euo pipefail

icon="${1:?usage: ios-app-icon.sh <icon.png> <App.app> <iphoneos|iphonesimulator> <minimum iOS>}"
app="${2:?usage: ios-app-icon.sh <icon.png> <App.app> <iphoneos|iphonesimulator> <minimum iOS>}"
platform="${3:?usage: ios-app-icon.sh <icon.png> <App.app> <iphoneos|iphonesimulator> <minimum iOS>}"
minimum="${4:?usage: ios-app-icon.sh <icon.png> <App.app> <iphoneos|iphonesimulator> <minimum iOS>}"

[ -f "$icon" ] || { echo "ios-app-icon: no picture at '$icon'" >&2; exit 2; }
[ -f "$app/Info.plist" ] || { echo "ios-app-icon: '$app' is not an app bundle" >&2; exit 2; }

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
set_dir="$work/Assets.xcassets/AppIcon.appiconset"
mkdir -p "$set_dir"
printf '{ "info": { "author": "xcode", "version": 1 } }\n' > "$work/Assets.xcassets/Contents.json"
cat > "$set_dir/Contents.json" <<'JSON'
{
  "images": [
    { "filename": "icon-1024.png", "idiom": "universal", "platform": "ios", "size": "1024x1024" }
  ],
  "info": { "author": "xcode", "version": 1 }
}
JSON

# Fit within 1024 x 1024, then pad to the square.
sips -Z 1024 "$icon" --out "$work/fitted.png" >/dev/null
sips -p 1024 1024 --padColor FFFFFF "$work/fitted.png" --out "$set_dir/icon-1024.png" >/dev/null

xcrun actool "$work/Assets.xcassets" --compile "$app" \
    --platform "$platform" --minimum-deployment-target "$minimum" \
    --app-icon AppIcon --target-device iphone --target-device ipad \
    --output-partial-info-plist "$work/icon.plist" \
    --output-format human-readable-text --errors --warnings >/dev/null

# The keys actool reports, into the bundle's Info.plist (a key already there
# from an earlier link is replaced, not doubled).
for key in CFBundleIcons "CFBundleIcons~ipad"; do
    /usr/libexec/PlistBuddy -c "Delete :$key" "$app/Info.plist" 2>/dev/null || true
done
/usr/libexec/PlistBuddy -c "Merge $work/icon.plist" "$app/Info.plist" >/dev/null
[ -f "$app/Assets.car" ] || { echo "ios-app-icon: actool wrote no Assets.car into $app" >&2; exit 1; }

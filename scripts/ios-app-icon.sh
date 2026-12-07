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
# app. The square is opaque - the picture drawn over white, no alpha channel:
# the home screen shows a transparent corner black, and App Store Connect
# refuses an icon that has an alpha channel at all.
#
# Needs macOS with Xcode (swift, sips, actool, PlistBuddy).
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

# Fit within 1024 x 1024, centred on a white square with no alpha channel.
# CoreGraphics through a Swift script: sips fits and pads, but keeps the
# picture's own transparency.
cat > "$work/flatten.swift" <<'SWIFT'
import CoreGraphics
import Foundation
import ImageIO

let arguments = CommandLine.arguments
guard arguments.count == 3,
      let source = CGImageSourceCreateWithURL(URL(fileURLWithPath: arguments[1]) as CFURL, nil),
      let picture = CGImageSourceCreateImageAtIndex(source, 0, nil),
      let space = CGColorSpace(name: CGColorSpace.sRGB),
      let context = CGContext(data: nil, width: 1024, height: 1024, bitsPerComponent: 8,
                              bytesPerRow: 0, space: space,
                              bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue) else {
    exit(1)
}
let side = CGFloat(1024)
context.setFillColor(red: 1, green: 1, blue: 1, alpha: 1)
context.fill(CGRect(x: 0, y: 0, width: side, height: side))
let scale = min(side / CGFloat(picture.width), side / CGFloat(picture.height))
let width = CGFloat(picture.width) * scale
let height = CGFloat(picture.height) * scale
context.interpolationQuality = .high
context.draw(picture, in: CGRect(x: (side - width) / 2, y: (side - height) / 2,
                                 width: width, height: height))
guard let flat = context.makeImage(),
      let destination = CGImageDestinationCreateWithURL(
          URL(fileURLWithPath: arguments[2]) as CFURL, "public.png" as CFString, 1, nil) else {
    exit(1)
}
CGImageDestinationAddImage(destination, flat, nil)
exit(CGImageDestinationFinalize(destination) ? 0 : 1)
SWIFT
flat="$set_dir/icon-1024.png"
if ! xcrun --sdk macosx swift "$work/flatten.swift" "$icon" "$flat" ||
   ! sips -g hasAlpha "$flat" 2>/dev/null | grep -q 'hasAlpha: no'; then
    # The icon still shows on a device and in the simulator; only App Store
    # Connect minds the alpha channel - so a build meant for it
    # (UC_IOS_ICON_STRICT=1, as CI sets) stops here instead.
    echo "ios-app-icon: warning: could not flatten '$icon' onto white (swift); the icon keeps its transparency, which App Store Connect refuses" >&2
    [ "${UC_IOS_ICON_STRICT:-}" = "1" ] && exit 1
    sips -Z 1024 "$icon" --out "$work/fitted.png" >/dev/null
    sips -p 1024 1024 --padColor FFFFFF "$work/fitted.png" --out "$flat" >/dev/null
fi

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

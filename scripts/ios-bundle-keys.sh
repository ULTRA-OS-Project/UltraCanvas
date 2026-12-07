#!/usr/bin/env bash
# scripts/ios-bundle-keys.sh - give an UltraCanvas app built for iOS the
# Info.plist keys Xcode writes into every app it builds, for a Ninja build.
#
# Usage: scripts/ios-bundle-keys.sh <App.app> <iphoneos|iphonesimulator> <minimum iOS> [build number]
#
# App Store Connect refuses an upload without them: which SDK and Xcode built
# the app (DTSDKName, DTXcode and the rest - since 2026-04-28 it must be the
# iOS 26 SDK or later), the platform it is for (CFBundleSupportedPlatforms),
# the oldest iOS it runs on (MinimumOSVersion) and, for a device build, that
# it needs arm64. With a build number, CFBundleVersion becomes it: App Store
# Connect takes each number once per version, so CI gives every run its own
# (-DULTRACANVAS_IOS_BUILD_NUMBER); without one it stays the version.
# CMakeLists.txt runs this after each link of an iOS app.
#
# Needs macOS with Xcode (xcodebuild, xcrun, PlistBuddy).
set -euo pipefail

usage="usage: ios-bundle-keys.sh <App.app> <iphoneos|iphonesimulator> <minimum iOS> [build number]"
app="${1:?$usage}"
platform="${2:?$usage}"
minimum="${3:?$usage}"
build_number="${4:-}"

plist="$app/Info.plist"
[ -f "$plist" ] || { echo "ios-bundle-keys: '$app' is not an app bundle" >&2; exit 2; }
case "$platform" in
    iphoneos)        supported="iPhoneOS" ;;
    iphonesimulator) supported="iPhoneSimulator" ;;
    *) echo "ios-bundle-keys: the platform must be iphoneos or iphonesimulator, not '$platform'" >&2; exit 2 ;;
esac

buddy=/usr/libexec/PlistBuddy
set_string() {
    "$buddy" -c "Delete :$1" "$plist" 2>/dev/null || true
    "$buddy" -c "Add :$1 string $2" "$plist"
}
set_array() {
    "$buddy" -c "Delete :$1" "$plist" 2>/dev/null || true
    "$buddy" -c "Add :$1 array" "$plist"
    "$buddy" -c "Add :$1:0 string $2" "$plist"
}

sdk_version="$(xcrun --sdk "$platform" --show-sdk-version)"
sdk_build="$(xcrun --sdk "$platform" --show-sdk-build-version)"
platform_version="$(xcrun --sdk "$platform" --show-sdk-platform-version 2>/dev/null || echo "$sdk_version")"
# "Xcode 26.3" and "Build version 17C529"; DTXcode is the version as four
# digits: 26.3 is 2630, 16.4 is 1640, 26.0.1 is 2601.
xcode="$(xcodebuild -version)"
xcode_version="$(sed -n 's/^Xcode //p' <<<"$xcode")"
xcode_build="$(sed -n 's/^Build version //p' <<<"$xcode")"
IFS=. read -r major minor patch <<<"$xcode_version"
dt_xcode="$(printf '%02d%d%d' "${major:-0}" "${minor:-0}" "${patch:-0}")"

set_string MinimumOSVersion "$minimum"
set_array CFBundleSupportedPlatforms "$supported"
if [ "$platform" = iphoneos ]; then
    set_array UIRequiredDeviceCapabilities arm64
fi
set_string DTPlatformName "$platform"
set_string DTPlatformVersion "$platform_version"
set_string DTPlatformBuild "$sdk_build"
set_string DTSDKName "$platform$sdk_version"
set_string DTSDKBuild "$sdk_build"
set_string DTXcode "$dt_xcode"
set_string DTXcodeBuild "$xcode_build"
set_string DTCompiler com.apple.compilers.llvm.clang.1_0
set_string BuildMachineOSBuild "$(sw_vers -buildVersion)"
if [ -n "$build_number" ]; then
    set_string CFBundleVersion "$build_number"
fi

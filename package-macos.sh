#!/bin/bash
# package-macos.sh - Create the macOS UltraCanvas suite: every app in one
# folder with one shared Frameworks/ (see "Suite layout" below) that holds
# the framework itself, libUltraCanvas, next to the libraries it uses, the
# `ultramsg` command-line tool beside them, and an optional DMG.
#
# Usage: ./package-macos.sh [options]
#   --build-dir DIR    Build directory (default: build)
#   --output-dir DIR   Output directory (default: dist-macos)
#   --dmg              Also create a DMG disk image (signed, and notarized with --notarize)
#   --no-sign          Sign ad hoc instead of with the Developer ID: no certificate
#                      and no call to Apple, but every binary and bundle still carries
#                      a valid, sealed signature. The DMG is named *-unsigned.dmg and
#                      says how to open it (see "Unsigned builds" below)
#   --notarize         Notarize the suite folder (one submission) and staple each app
#                      (requires APPLE_ID, APPLE_TEAM_ID, APPLE_APP_PASSWORD env vars)
#   --start-app        Also package UltraCanvasStart on its own: a bundle with its
#                      own Frameworks/, cut out of the finished suite, signed and
#                      notarized like the suite, as a DMG of its own with --dmg
#                      (see "UltraCanvasStart on its own" below)
#   --start-dir DIR    Where that goes (default: dist-start)
#   --store-app NAME   Also cut the app NAME out of the suite on its own, as
#                      --start-app does UltraCanvasStart, for UltraStore
#                      (scripts/package-store-app.sh zips it), with the
#                      programs of scripts/companion_programs.txt (UltraFeedback)
#                      in its Contents/MacOS/; repeatable. With --dmg also as a
#                      disk image of its own, <NAME>-MacOS-<version>-<arch>.dmg
#                      in --store-dir: the download of that one application
#   --store-dir DIR    Where those go (default: dist-store-macos)
#   --mas-app NAME     Also make the Mac App Store package of the app NAME: cut
#                      out of the suite as --store-app does, under the App
#                      Sandbox, with the identifier of its App Store Connect
#                      record (mas_record_id), as
#                      <NAME>-MacAppStore-<version>-<arch>.pkg in --mas-dir -
#                      signed for the store with MAS_PROVISIONING_PROFILE,
#                      else ad hoc and named *-unsigned.pkg (see "The Mac App
#                      Store" below); repeatable
#   --mas-dir DIR      Where that goes (default: dist-mas)
#
# Environment variables:
#   MACOSX_DEPLOYMENT_TARGET  Oldest macOS the apps must run on (CI: 15.0).
#                        Written as each app's LSMinimumSystemVersion; fails
#                        if a binary in the suite needs a newer macOS. Unset,
#                        each app gets the newest minimum its binaries declare
#   UC_MACOS_ARCH        The architecture the build was made for, arm64 or
#                        x86_64, when it is not this machine's (CI's x86_64
#                        suite is built on Apple silicon). Names the images
#   APPLE_SIGN_ID        Override the default code-signing identity
#   APPLE_ID             Apple ID email (for --notarize)
#   APPLE_TEAM_ID        Apple Developer Team ID (for --notarize)
#   APPLE_APP_PASSWORD   App-specific password (for --notarize)
#   MAS_PROVISIONING_PROFILE  A Mac App Store provisioning profile for the
#                        --mas-app identifier (.provisionprofile): with it the
#                        bundle and the package are signed for App Store Connect
#   MAS_SIGN_ID          The identity the bundle is signed with for the store
#                        (default: the keychain's identity whose certificate
#                        the profile names - Apple Distribution)
#   MAS_INSTALLER_ID     The identity the package is signed with (default: the
#                        keychain's Mac Installer Distribution identity of the
#                        profile's team)
#   MAS_BUILD_NUMBER     CFBundleVersion of the Mac App Store bundle, new for
#                        every upload (CI: the run's number); default the app's
#                        own version

set -e -x -o pipefail

# ── Defaults ──────────────────────────────────────────────────────────────────

BUILD_DIR="build"
OUTPUT_DIR="dist-macos"
CREATE_DMG=false
DO_SIGN=true
NOTARIZE=false
START_APP=false
START_OUTPUT_DIR="dist-start"
STORE_APPS=()
STORE_BUNDLES=()
STORE_OUTPUT_DIR="dist-store-macos"
MAS_APPS=()
MAS_PACKAGES=()
MAS_OUTPUT_DIR="dist-mas"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ENTITLEMENTS_PATH="MacOS/entitlements.plist"
IDENTITY="${APPLE_SIGN_ID:-Developer ID Application: ULTRA OS Devolopment GmbH (29638T25M9)}"

# ── Suite layout ─────────────────────────────────────────────────────────────
#
#   <output>/UltraCanvas/
#     Frameworks/                 libUltraCanvas.1.dylib and every bundled
#                                 dylib it and the apps use, once
#     Texter.app, UltraFiler.app, ...   no Contents/Frameworks/ of their own
#     ultramsg/bin/ultramsg       the command-line tool, loading from the
#                                 same Frameworks/ (two levels up)
#     THIRD_PARTY_LICENSES.md     the notices of what the suite carries; every
#                                 .app has them in its Contents/Resources/ too
#
# Each .app used to carry its own copy of the ~90 Homebrew dylibs (95-131 MB);
# with eight apps that was ~830 MB of the same libraries, and every new app
# added another ~95 MB to the download. Now the apps' load commands point at
# @executable_path/../../../Frameworks/ - from <app>.app/Contents/MacOS/ up to
# the suite folder - so they share one copy, and a new app costs only its own
# executable and resources. verify_suite fails the run if an app ends up with
# libraries of its own or a reference outside the shared folder.
#
# The framework is in that folder too. The core used to be linked statically
# into every app on macOS, so each of the ~20 executables carried the whole
# of UltraCanvas and the modules folded into it; the build now makes the
# shared libUltraCanvas.1.dylib here as it always did on Linux and Windows
# (ULTRACANVAS_BUILD_SHARED, the CMake default), bundle_dylibs picks it up
# from <build>/lib like any other dylib, and the apps are small.
#
# The price: an app works only inside the suite folder. Install by dragging
# the whole UltraCanvas folder to /Applications, not a single app out of it.
SUITE_NAME="UltraCanvas"
APP_FW_REF="@executable_path/../../../Frameworks"
TOOL_FW_REF="@executable_path/../../Frameworks"

# ── Argument parsing ─────────────────────────────────────────────────────────

while [[ $# -gt 0 ]]; do
    case "$1" in
        --build-dir)  BUILD_DIR="$2"; shift 2 ;;
        --output-dir) OUTPUT_DIR="$2"; shift 2 ;;
        --dmg)        CREATE_DMG=true; shift ;;
        --no-sign)    DO_SIGN=false; shift ;;
        --notarize)   NOTARIZE=true; shift ;;
        --start-app)  START_APP=true; shift ;;
        --start-dir)  START_OUTPUT_DIR="$2"; shift 2 ;;
        --store-app)  STORE_APPS+=("$2"); shift 2 ;;
        --store-dir)  STORE_OUTPUT_DIR="$2"; shift 2 ;;
        --mas-app)    MAS_APPS+=("$2"); shift 2 ;;
        --mas-dir)    MAS_OUTPUT_DIR="$2"; shift 2 ;;
        -h|--help)
            sed -n '2,/^$/p' "$0" | sed 's/^# \?//'
            exit 0
            ;;
        *) echo "Unknown option: $1"; exit 1 ;;
    esac
done

# ── Version and environment ──────────────────────────────────────────────────

UC_CHANGELOG="$SCRIPT_DIR/Docs/UltraCanvas/CHANGELOG.md"
if [ ! -f "$UC_CHANGELOG" ]; then
    echo "Error: changelog not found at $UC_CHANGELOG"
    exit 1
fi
VERSION=$(sed -nE '1s/^#### [0-9-]+ \*([0-9]+\.[0-9]+\.[0-9]+)\*.*/\1/p' "$UC_CHANGELOG")
if [ -z "$VERSION" ]; then
    echo "Error: could not parse version from $UC_CHANGELOG (expected '#### YYYY-MM-DD *x.y.z*')"
    exit 1
fi

# Where the libraries the apps link live: the vcpkg prefix scripts/macos-deps.sh
# builds for MACOSX_DEPLOYMENT_TARGET (CI exports it as UC_MACOS_DEPS_PREFIX),
# or Homebrew's for a local build. Libraries from either are bundled.
HOMEBREW_PREFIX=""
if command -v brew &>/dev/null; then
    HOMEBREW_PREFIX=$(brew --prefix)
fi
DEPS_PREFIX="${UC_MACOS_DEPS_PREFIX:-$HOMEBREW_PREFIX}"
if [ -z "$DEPS_PREFIX" ]; then
    echo "Error: set UC_MACOS_DEPS_PREFIX (scripts/macos-deps.sh) or install Homebrew"
    exit 1
fi

# The build tree's own dylibs: libUltraCanvas.1.dylib (the shared core) and
# the LaTeX module. Absolute, because the load commands and LC_RPATH entries
# this is matched against are.
BUILD_LIB_DIR=""
if [ -d "$BUILD_DIR/lib" ]; then
    BUILD_LIB_DIR="$(cd "$BUILD_DIR/lib" && pwd -P)"
fi

# The architecture the images are named for: the one the build was made for.
# That is this machine's unless UC_MACOS_ARCH says otherwise - CI builds the
# x86_64 suite on an Apple silicon runner. Checked against the shared core,
# so an image never carries the name of an architecture it does not hold.
PKG_ARCH="${UC_MACOS_ARCH:-$(uname -m)}"
for core in "$BUILD_DIR/lib/libUltraCanvas.1.dylib" "$BUILD_DIR/lib/libUltraCanvas.dylib"; do
    [ -f "$core" ] || continue
    core_archs=$(lipo -archs "$core")
    if [ "$core_archs" != "$PKG_ARCH" ]; then
        echo "Error: $core is built for $core_archs, but the package is for $PKG_ARCH"
        echo "  (set UC_MACOS_ARCH to the architecture the build was configured for)"
        exit 1
    fi
    break
done

# True when $1 is a library this script bundles: one under the dependency
# prefix or Homebrew's, or one the build made (the shared core). Spelled out
# rather than as `${HOMEBREW_PREFIX}/*` in a case pattern, which an empty
# prefix would turn into `/*` - every file.
is_bundled_source() {
    local prefix
    for prefix in "$BUILD_LIB_DIR" "$DEPS_PREFIX" "$HOMEBREW_PREFIX" /opt/homebrew /usr/local; do
        [ -n "$prefix" ] || continue
        case "$1" in "$prefix"/*) return 0 ;; esac
    done
    return 1
}

# The identifier of an app's App Store Connect record, exactly as the record
# has it: App Store Connect refuses an upload whose identifier differs from
# its record's, in case too ("The bundle identifier cannot be changed from the
# current value") - ChatCube's first iOS upload was refused on 2026-12-19 for
# eu.ultraos.ChatCube against eu.ultraos.chatcube. The suite's bundle is given
# the same identifier (build_app_bundle), so the Developer ID app and the
# store's are one app to macOS, and build_mas_app refuses a bundle whose
# identifier is not this one. An app with no line here has no Mac App Store
# package (--mas-app refuses it).
mas_record_id() {
    case "$1" in
        ChatCube) echo "eu.ultraos.chatcube" ;;
    esac
}

# What an app's Mac App Store bundle answers to App Store Connect's export
# questions, which App Store Connect otherwise asks for every build: the
# first word is ITSAppUsesNonExemptEncryption - true when the app carries
# encryption of its own besides Apple's, false when it uses none or Apple's
# alone; the second, once App Store Connect has approved the app's
# encryption documents, the ITSEncryptionExportComplianceCode it shows then
# (mas_prepare_bundle writes both into the Info.plist). ChatCube encrypts
# with standard algorithms of its own - TLS, its end-to-end encryption
# (libsodium), Matrix's Olm and Megolm, Telegram's MTProto, DTLS-SRTP in
# calls - so true; by Apple's table that asks for the French encryption
# declaration where it is sold in France, and nothing else (no CCATS: no
# algorithm of its own). The answer is its maker's declaration and is not
# guessed: --mas-app refuses an app with no line here.
# (Apps/ChatCube/macos/README.md, *Export compliance*.)
mas_export_compliance_of() {
    case "$1" in
        ChatCube) echo "true" ;;
    esac
}

# The oldest macOS the apps must run on - the same variable the compiler,
# CMake and cargo read, so the code and this promise agree. See
# check_min_macos for what is checked against it.
MIN_MACOS="${MACOSX_DEPLOYMENT_TARGET:-}"
if [ -n "$MIN_MACOS" ] && ! [[ "$MIN_MACOS" =~ ^[0-9]+(\.[0-9]+){0,2}$ ]]; then
    echo "Error: MACOSX_DEPLOYMENT_TARGET='$MIN_MACOS' is not a macOS version (e.g. 15.0)"
    exit 1
fi

echo "=== UltraCanvas macOS Packager ==="
echo "  Version:         $VERSION"
echo "  Build dir:       $BUILD_DIR"
echo "  Output dir:      $OUTPUT_DIR"
echo "  Dependencies:    $DEPS_PREFIX"
echo "  Minimum macOS:   ${MIN_MACOS:-measured per app (MACOSX_DEPLOYMENT_TARGET unset)}"
echo "  Code signing:    $($DO_SIGN && echo "Developer ID" || echo "ad hoc (--no-sign)")"
echo "  Notarize:        $NOTARIZE"
echo "  Create DMG:      $CREATE_DMG"
echo "  UltraCanvasStart on its own: $($START_APP && echo "yes, to $START_OUTPUT_DIR" || echo no)"
echo "  For UltraStore on their own: ${STORE_APPS[*]:-none}${STORE_APPS[*]:+, to $STORE_OUTPUT_DIR}"
echo "  For the Mac App Store: ${MAS_APPS[*]:-none}${MAS_APPS[*]:+, to $MAS_OUTPUT_DIR ($([ -n "${MAS_PROVISIONING_PROFILE:-}" ] && echo "signed for the store" || echo "ad hoc, the package unsigned"))}"
echo ""

# ── Validate prerequisites ───────────────────────────────────────────────────

for tool in sips iconutil otool install_name_tool; do
    if ! command -v "$tool" &>/dev/null; then
        echo "Error: Required tool '$tool' not found. Install Xcode command-line tools."
        exit 1
    fi
done

# Needed with --no-sign too, which signs ad hoc (sign_code).
if ! command -v codesign &>/dev/null; then
    echo "Error: codesign not found. Install Xcode command-line tools."
    exit 1
fi

if $CREATE_DMG && ! command -v hdiutil &>/dev/null; then
    echo "Error: hdiutil not found (required for --dmg)."
    exit 1
fi

# The Mac App Store package (build_mas_app): productbuild makes it, and an app
# without an App Store Connect record has nothing to be uploaded to.
if [ "${#MAS_APPS[@]}" -gt 0 ]; then
    for tool in productbuild pkgutil python3; do
        if ! command -v "$tool" &>/dev/null; then
            echo "Error: $tool not found (required for --mas-app)."
            exit 1
        fi
    done
    for mas_app in "${MAS_APPS[@]}"; do
        if [ -z "$(mas_record_id "$mas_app")" ]; then
            echo "Error: --mas-app $mas_app: $mas_app has no App Store Connect record in mas_record_id"
            exit 1
        fi
        read -r mas_uses _ <<<"$(mas_export_compliance_of "$mas_app")"
        case "$mas_uses" in
            true|false) ;;
            *)
                echo "Error: --mas-app $mas_app: no answer to App Store Connect's export questions in mas_export_compliance_of (true or false - whether $mas_app carries encryption of its own)"
                exit 1 ;;
        esac
    done
    if [ -n "${MAS_PROVISIONING_PROFILE:-}" ] && [ ! -f "$MAS_PROVISIONING_PROFILE" ]; then
        echo "Error: MAS_PROVISIONING_PROFILE names no file: $MAS_PROVISIONING_PROFILE"
        exit 1
    fi
fi

if $NOTARIZE; then
    if ! $DO_SIGN; then
        echo "Error: --notarize requires signing (do not combine with --no-sign)"
        exit 1
    fi
    if ! command -v xcrun &>/dev/null; then
        echo "Error: xcrun not found (required for --notarize)"
        exit 1
    fi
    if [ -z "${APPLE_ID:-}" ] || [ -z "${APPLE_TEAM_ID:-}" ] || [ -z "${APPLE_APP_PASSWORD:-}" ]; then
        echo "Error: --notarize requires APPLE_ID, APPLE_TEAM_ID, and APPLE_APP_PASSWORD env vars"
        exit 1
    fi
fi

# ── Helper: Generate .icns from PNG ──────────────────────────────────────────

generate_icns() {
    local src_png="$1"
    local output_icns="$2"

    if [ ! -f "$src_png" ]; then
        echo "  Warning: Icon source not found: $src_png (skipping icon)"
        return 1
    fi

    local tmpdir
    tmpdir=$(mktemp -d)
    local iconset_dir="$tmpdir/AppIcon.iconset"
    mkdir -p "$iconset_dir"

    # Generate all required sizes
    sips -z 16 16     "$src_png" --out "$iconset_dir/icon_16x16.png"      >/dev/null 2>&1
    sips -z 32 32     "$src_png" --out "$iconset_dir/icon_16x16@2x.png"   >/dev/null 2>&1
    sips -z 32 32     "$src_png" --out "$iconset_dir/icon_32x32.png"      >/dev/null 2>&1
    sips -z 64 64     "$src_png" --out "$iconset_dir/icon_32x32@2x.png"   >/dev/null 2>&1
    sips -z 128 128   "$src_png" --out "$iconset_dir/icon_128x128.png"    >/dev/null 2>&1
    sips -z 256 256   "$src_png" --out "$iconset_dir/icon_128x128@2x.png" >/dev/null 2>&1
    sips -z 256 256   "$src_png" --out "$iconset_dir/icon_256x256.png"    >/dev/null 2>&1
    sips -z 512 512   "$src_png" --out "$iconset_dir/icon_256x256@2x.png" >/dev/null 2>&1
    sips -z 512 512   "$src_png" --out "$iconset_dir/icon_512x512.png"    >/dev/null 2>&1
    sips -z 1024 1024 "$src_png" --out "$iconset_dir/icon_512x512@2x.png" >/dev/null 2>&1

    iconutil -c icns "$iconset_dir" -o "$output_icns"
    rm -rf "$tmpdir"
    echo "  Generated icon: $(basename "$output_icns")"
}

# ── Helper: Privacy - camera, microphone, local network ─────────────────────
#
# macOS asks the user before an app opens the camera or the microphone, and
# (from macOS 15) before it reaches the local network; the prompt shows the
# reason the app's Info.plist gives. A signed app needs two things to open a
# camera or a microphone, and without either one it cannot:
#   - the usage description (NSCameraUsageDescription,
#     NSMicrophoneUsageDescription): TCC terminates an app that opens the
#     device without one;
#   - the hardened-runtime entitlement (com.apple.security.device.camera,
#     com.apple.security.device.audio-input): every app here is signed with
#     --options runtime, under which the request is refused before the user
#     is even asked.
# Neither was written until October 2026, so UltraAuthenticator's QR scan and
# the demo's recorders could not open a device in the signed, notarized suite.
# Both now follow from the one line per app below, so they cannot disagree:
# the reason goes into Info.plist (privacy_plist_entries) and the entitlement
# into what the app is signed with (write_app_entitlements).
#
# Only the apps that open a device are listed. An app that starts recording
# gets a line here; the text is what the user reads in the prompt, so it says
# what the app does with the device.
camera_usage() {
    case "$1" in
        UltraAuthenticator) echo "UltraAuthenticator uses the camera to read the QR code of an account you add. No picture is saved." ;;
        UltraVerify)        echo "UltraVerify uses the camera to read the code somebody shows you. No picture is saved or sent." ;;
        UltraCanvasDemo)    echo "The UltraCanvas Demo shows and records the camera in its video examples." ;;
        ChatCube)           echo "ChatCube uses the camera for video calls and for the video messages you record. Nothing is sent unless you send it." ;;
    esac
}

microphone_usage() {
    case "$1" in
        UltraCanvasDemo) echo "The UltraCanvas Demo records from the microphone and shows its level in its audio and video examples." ;;
        UltraSnip)       echo "UltraSnip records the microphone with a video of the screen when you switch it on in its settings." ;;
        ChatCube)        echo "ChatCube uses the microphone for calls and for the voice and video messages you record. Nothing is sent unless you send it." ;;
    esac
}

# Bluetooth and the Wi-Fi network names (UltraCanvasWireless): TCC ends an
# app that touches IOBluetooth without NSBluetoothAlwaysUsageDescription,
# and from macOS 14 CoreWLAN names the networks in reach only to an app that
# Location Services allows, which asks with NSLocationWhenInUseUsageDescription.
bluetooth_usage() {
    case "$1" in
        UltraDesktop) echo "UltraDesktop lists, pairs and connects your Bluetooth devices from its Bluetooth panel." ;;
    esac
}

location_usage() {
    case "$1" in
        UltraDesktop) echo "macOS shows the names of the Wi-Fi networks in reach only to apps allowed to use Location Services. UltraDesktop uses it for that list and nothing else." ;;
        ChatCube) echo "ChatCube puts your current position on the map when you press My position, to send it as a location. It is asked for only then and sent only when you insert it." ;;
    esac
}

# The local network is every app's: an app that prints looks for IPP printers
# on it (IODeviceManager's printer enumeration browses Bonjour), and
# DeviceExplorer looks for eSCL scanners as well. NSBonjourServices lists each
# service type the framework browses - keep it in step with
# UltraCanvasIODevicePrinterIPP.cpp and UltraCanvasIODeviceScannerESCL.cpp.
# Apple's TN3179, "Understanding local network privacy", has the rules.
BONJOUR_SERVICES=(_ipp._tcp _ipps._tcp _uscan._tcp _uscans._tcp)

# The service types app $1 announces or looks for itself, after the
# framework's: ChatCube Direct finds the people on the same network as
# _chatcube._tcp (kServiceType in Plugins/UltraIM/direct/DirectLan.cpp).
app_bonjour_services() {
    case "$1" in
        ChatCube) echo "_chatcube._tcp" ;;
    esac
}

# Why app $1 (display name $2) uses the local network, as macOS asks it.
local_network_usage() {
    case "$1" in
        ChatCube) echo "ChatCube finds the people on your network who use ChatCube, to chat and call with them directly, and connects to the printers and servers you choose." ;;
        *) echo "$2 looks for printers and scanners on your network and connects to the devices and servers on it that you choose." ;;
    esac
}

# $1 with &, < and > escaped for a plist <string>. sed rather than ${s//...}:
# bash 5.2 reads an & in a substitution's replacement as the matched text.
xml_escape() {
    printf '%s' "$1" | sed -e 's/&/\&amp;/g' -e 's/</\&lt;/g' -e 's/>/\&gt;/g'
}

# The privacy keys of app $1 (display name $2), as Info.plist lines.
privacy_plist_entries() {
    local exe_name="$1" display_name="$2" reason service
    printf '    <key>NSLocalNetworkUsageDescription</key>\n'
    printf '    <string>%s</string>\n' "$(xml_escape "$(local_network_usage "$exe_name" "$display_name")")"
    printf '    <key>NSBonjourServices</key>\n'
    printf '    <array>\n'
    # shellcheck disable=SC2207 # one service type a word
    local services=("${BONJOUR_SERVICES[@]}" $(app_bonjour_services "$exe_name"))
    for service in "${services[@]}"; do
        printf '        <string>%s</string>\n' "$service"
    done
    printf '    </array>\n'
    reason="$(camera_usage "$exe_name")"
    if [ -n "$reason" ]; then
        printf '    <key>NSCameraUsageDescription</key>\n'
        printf '    <string>%s</string>\n' "$(xml_escape "$reason")"
    fi
    reason="$(microphone_usage "$exe_name")"
    if [ -n "$reason" ]; then
        printf '    <key>NSMicrophoneUsageDescription</key>\n'
        printf '    <string>%s</string>\n' "$(xml_escape "$reason")"
    fi
    reason="$(bluetooth_usage "$exe_name")"
    if [ -n "$reason" ]; then
        printf '    <key>NSBluetoothAlwaysUsageDescription</key>\n'
        printf '    <string>%s</string>\n' "$(xml_escape "$reason")"
    fi
    reason="$(location_usage "$exe_name")"
    if [ -n "$reason" ]; then
        printf '    <key>NSLocationWhenInUseUsageDescription</key>\n'
        printf '    <string>%s</string>\n' "$(xml_escape "$reason")"
        printf '    <key>NSLocationUsageDescription</key>\n'
        printf '    <string>%s</string>\n' "$(xml_escape "$reason")"
    fi
}

# Where write_app_entitlements leaves each app's entitlements for
# codesign_bundle.
APP_ENTITLEMENTS_DIR=$(mktemp -d)

# Write the entitlements app $1 is signed with: MacOS/entitlements.plist plus
# the device entitlement of each device the app gives a reason for. A
# --no-sign run (every pull request) signs ad hoc with the same file
# (sign_code), so a pull request already carries what the release will.
write_app_entitlements() {
    local exe_name="$1"
    local out="$APP_ENTITLEMENTS_DIR/$exe_name.entitlements"
    local devices=""
    cp "$SCRIPT_DIR/$ENTITLEMENTS_PATH" "$out"
    if [ -n "$(camera_usage "$exe_name")" ]; then
        /usr/libexec/PlistBuddy -c "Add :com.apple.security.device.camera bool true" "$out"
        devices+=" camera"
    fi
    if [ -n "$(microphone_usage "$exe_name")" ]; then
        /usr/libexec/PlistBuddy -c "Add :com.apple.security.device.audio-input bool true" "$out"
        devices+=" microphone"
    fi
    if [ -n "$(location_usage "$exe_name")" ]; then
        /usr/libexec/PlistBuddy -c "Add :com.apple.security.personal-information.location bool true" "$out"
        devices+=" location"
    fi
    plutil -lint "$out"
    echo "  Entitlements written (devices:${devices:- none})"
}

# ── Helper: Generate Info.plist ──────────────────────────────────────────────

generate_plist() {
    local plist_path="$1"
    local exe_name="$2"
    local display_name="$3"
    local bundle_id="$4"
    local version="$5"
    local category="$6"
    local extra_plist_entries="$7"

    local privacy_entries
    privacy_entries="$(privacy_plist_entries "$exe_name" "$display_name")"

    # LSMinimumSystemVersion is not written here: finish_suite adds it once
    # every app and the shared Frameworks/ are in place and their minimum macOS
    # has been read (check_min_macos).
    cat > "$plist_path" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN"
  "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>${display_name}</string>
    <key>CFBundleDisplayName</key>
    <string>${display_name}</string>
    <key>CFBundleIdentifier</key>
    <string>${bundle_id}</string>
    <key>CFBundleVersion</key>
    <string>${version}</string>
    <key>CFBundleShortVersionString</key>
    <string>${version}</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleSignature</key>
    <string>????</string>
    <key>CFBundleExecutable</key>
    <string>${exe_name}</string>
    <key>CFBundleIconFile</key>
    <string>AppIcon</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>NSHumanReadableCopyright</key>
    <string>Copyright (C) 2026 ULTRA OS Development GmbH. All rights reserved.</string>
    <key>LSApplicationCategoryType</key>
    <string>${category}</string>
${privacy_entries}
${extra_plist_entries}
</dict>
</plist>
PLIST
    plutil -lint "$plist_path"
    echo "  Generated Info.plist"
}

# ── Helper: Bundle dylibs ───────────────────────────────────────────────────

# $3 is the load-command prefix the references are rewritten to
# ($APP_FW_REF for an app or its plug-in, $TOOL_FW_REF for a tool).
bundle_dylibs() {
    local exe_path="$1"
    local frameworks_dir="$2"
    local fw_ref="$3"

    echo "  Bundling dynamic libraries..."

    # Collect all dylibs using breadth-first traversal. Each queue entry is
    # "source_dir|current_path":
    #   source_dir   - directory the binary *originated* from on the host
    #                  (used to resolve @loader_path references)
    #   current_path - where we actually read the binary from (exe in MacOS/
    #                  or a copy in Frameworks/). Mach-O load commands are
    #                  preserved byte-for-byte by cp -L, so otool reads are
    #                  identical to the original.
    # Use a file-based queue since macOS ships with Bash 3.2 (no associative arrays)
    local queue_file copied_file
    queue_file=$(mktemp)
    copied_file=$(mktemp)
    echo "$(dirname "$exe_path")|$exe_path" > "$queue_file"
    local count=0

    while [ -s "$queue_file" ]; do
        local entry
        entry=$(head -1 "$queue_file")
        sed -i '' '1d' "$queue_file"

        local source_dir="${entry%%|*}"
        local current="${entry#*|}"

        # LC_RPATH entries from the binary, for resolving @rpath/... deps.
        # otool -l output format:
        #     cmd LC_RPATH
        # cmdsize NN
        #    path /opt/homebrew/opt/openexr/lib (offset 12)
        local rpaths
        rpaths=$(otool -l "$current" 2>/dev/null | awk '
            /cmd LC_RPATH/ {in_rpath=1; next}
            in_rpath && $1 == "path" {print $2; in_rpath=0}
        ')

        local deps
        deps=$(otool -L "$current" 2>/dev/null | tail -n +2 | awk '{print $1}')

        for dep in $deps; do
            # Skip system libraries
            case "$dep" in
                /System/*|/usr/lib/*|/usr/X11/*) continue ;;
                @executable_path/*) continue ;;
            esac

            local dep_basename
            dep_basename=$(basename "$dep")

            # Skip if already copied to Frameworks
            if [ -f "$frameworks_dir/$dep_basename" ]; then
                continue
            fi

            # Resolve the reference to an actual host filesystem path.
            local dep_source=""
            case "$dep" in
                @rpath/*)
                    local rel="${dep#@rpath/}"
                    # Try each LC_RPATH entry from the referring binary
                    local rpath resolved_rpath
                    for rpath in $rpaths; do
                        case "$rpath" in
                            @loader_path/*)
                                resolved_rpath="$source_dir/${rpath#@loader_path/}"
                                ;;
                            @executable_path/*)
                                continue
                                ;;
                            *)
                                resolved_rpath="$rpath"
                                ;;
                        esac
                        if [ -f "$resolved_rpath/$rel" ]; then
                            dep_source="$resolved_rpath/$rel"
                            break
                        fi
                    done
                    # Fall back to <prefix>/lib (Homebrew symlinks all
                    # kegs there, so this catches libs like libIlmThread
                    # that OpenEXR references via @rpath; a vcpkg prefix
                    # keeps every library there).
                    local fallback
                    for fallback in "$DEPS_PREFIX" "$HOMEBREW_PREFIX"; do
                        if [ -z "$dep_source" ] && [ -n "$fallback" ] && [ -f "$fallback/lib/$rel" ]; then
                            dep_source="$fallback/lib/$rel"
                        fi
                    done
                    ;;
                @loader_path/*)
                    local rel="${dep#@loader_path/}"
                    if [ -f "$source_dir/$rel" ]; then
                        dep_source="$source_dir/$rel"
                    fi
                    ;;
                /*)
                    dep_source="$dep"
                    ;;
            esac

            if [ -z "$dep_source" ] || [ ! -f "$dep_source" ]; then
                echo "  Warning: could not resolve $dep (from $(basename "$current"))"
                continue
            fi

            # Only bundle the dependency prefix's (or Homebrew's) libraries
            is_bundled_source "$dep_source" || continue

            # Resolve symlinks and copy
            local resolved_dep
            resolved_dep=$(python3 -c "import os,sys; print(os.path.realpath(sys.argv[1]))" "$dep_source" 2>/dev/null || echo "$dep_source")

            if [ -f "$resolved_dep" ]; then
                cp -L "$resolved_dep" "$frameworks_dir/$dep_basename"
                chmod 644 "$frameworks_dir/$dep_basename"
                count=$((count + 1))
                echo "$frameworks_dir/$dep_basename" >> "$copied_file"
                # Queue the copy for BFS. source_dir is the real host
                # directory so @loader_path deps resolve against siblings
                # on disk, not the (empty) Frameworks dir.
                echo "$(dirname "$resolved_dep")|$frameworks_dir/$dep_basename" >> "$queue_file"
            fi
        done
    done

    rm -f "$queue_file"

    echo "  Copied $count dylibs"

    # Fix install names
    echo "  Fixing install names..."

    # Fix the executable
    fix_install_names "$exe_path" "$frameworks_dir" "$fw_ref"

    # Fix the dylibs this call copied. In the shared suite Frameworks/ the
    # ones an earlier app brought are already rewritten, and a dylib's own
    # references are the same whichever app pulled it in.
    local dylib dylib_name
    while IFS= read -r dylib; do
        dylib_name=$(basename "$dylib")
        install_name_tool -id "$fw_ref/$dylib_name" "$dylib" 2>/dev/null || true
        fix_install_names "$dylib" "$frameworks_dir" "$fw_ref"
    done < "$copied_file"
    rm -f "$copied_file"

    echo "  Install names fixed"
}

fix_install_names() {
    local binary="$1"
    local frameworks_dir="$2"
    local fw_ref="$3"

    local deps
    deps=$(otool -L "$binary" 2>/dev/null | tail -n +2 | awk '{print $1}')

    for dep in $deps; do
        # A system library stays the system's even when a bundled one has its
        # file name: vcpkg's tesseract brings its own libcurl.4.dylib, and the
        # apps' /usr/lib/libcurl.4.dylib (Apple's, with the system's TLS and
        # certificates) must not be pointed at it.
        case "$dep" in
            /System/*|/usr/lib/*) continue ;;
        esac

        local dep_basename
        dep_basename=$(basename "$dep")

        if [ -f "$frameworks_dir/$dep_basename" ]; then
            # A library built without header padding (mupdf, croco) has room
            # for a few longer load commands and then none; the reference
            # then stays as it was, @rpath/<name>, and the run path each
            # executable carries resolves it (build_app_bundle). Said in the
            # log rather than swallowed: on 2026-10-09 eight such references
            # went unnoticed until a bundle built from the suite checked them.
            install_name_tool -change "$dep" \
                "$fw_ref/$dep_basename" \
                "$binary" 2>/dev/null \
                || echo "  $(basename "$binary") keeps $dep (install_name_tool could not lengthen it; the run path resolves it)"
        fi
    done
}

# ── Helper: Strip ────────────────────────────────────────────────────────────
#
# The Linux packager strips its binaries (--strip-unneeded, 391 -> 190 MB);
# this one shipped every executable, plug-in and dylib with its full symbol
# table. `strip -S -x` drops the debug map and the local symbols and keeps the
# global ones - the executables are linked with exported symbols that the
# dlopen()ed LaTeX module binds to, so a plain `strip` (which drops globals
# too) would break it. Runs after bundle_dylibs' install_name_tool rewrites
# and before signing: both change the file, so the signature has to come last.
#
# It also deletes the run paths into the dependency prefix: the build tree
# needs them to load vcpkg's @rpath libraries (cmake/UltraCanvasMacOSDeps.cmake),
# but a shipped binary loads from Frameworks/ and must not look on the user's
# disk for the build machine's.
delete_build_rpaths() {
    local f="$1" rp rpaths
    rpaths=$({ otool -l "$f" 2>/dev/null || true; } | awk '
        /cmd LC_RPATH/          { r = 1; next }
        r && $1 == "path"       { print $2; r = 0 }')
    for rp in $rpaths; do
        # The build tree's lib/ is the run path itself, not a file under it.
        if is_bundled_source "$rp" || [ -n "$BUILD_LIB_DIR" -a "$rp" = "$BUILD_LIB_DIR" ]; then
            install_name_tool -delete_rpath "$rp" "$f" 2>/dev/null || true
        fi
    done
}

strip_binaries() {
    local f before after
    before=$(du -sk "$@" 2>/dev/null | awk '{s+=$1} END {print s+0}')
    while IFS= read -r -d '' f; do
        # Mach-O only (the magic of a thin or fat binary), not resources.
        case "$(file -b "$f")" in
            Mach-O*)
                chmod u+w "$f"
                strip -S -x "$f" 2>/dev/null || echo "  Warning: could not strip $(basename "$f")"
                delete_build_rpaths "$f"
                ;;
        esac
    done < <(find "$@" -type f -print0 2>/dev/null)
    after=$(du -sk "$@" 2>/dev/null | awk '{s+=$1} END {print s+0}')
    echo "  Stripped binaries: $((before / 1024)) MB -> $((after / 1024)) MB"
}

# ── Helper: Minimum macOS ────────────────────────────────────────────────────
#
# Every Mach-O file records the oldest macOS it runs on (LC_BUILD_VERSION's
# minos; LC_VERSION_MIN_MACOSX in old binaries), and dyld refuses to load one
# built for a newer macOS than the running system - the executable or any
# dylib it pulls in:
#   Library not loaded: ... (built for macOS 26.0 which is newer than running OS)
# LSMinimumSystemVersion does not change that; it only has Finder refuse the
# app with a readable message instead. So an app runs on the newest minimum
# among its own binaries and the shared Frameworks/ it loads, whatever its
# Info.plist says - and the plist said 12.0 for months while the arm64 build,
# on the macOS 26 runner behind macos-latest, made apps that started only on
# macOS 26.
#
# Our own code follows MACOSX_DEPLOYMENT_TARGET, but the Homebrew dylibs carry
# whatever their bottle was built for - usually the major version of the macOS
# that built it, sometimes that machine's exact version (tesseract's arm64
# Sequoia bottle declared 15.7.5 on 2026-10-04). So the minimum is read from
# the binaries, not assumed.

# macho_min_macos and version_newer
. "$SCRIPT_DIR/scripts/macos-min-version.sh"

# Where check_min_macos records each item's minimum, for the summary table.
MIN_MACOS_LOG=$(mktemp)

# check_min_macos NAME PLIST FLOOR DIR... - read the minimum macOS of every
# Mach-O file under DIR..., fail when one needs a newer macOS than MIN_MACOS,
# and write LSMinimumSystemVersion into PLIST ("" for an item without one):
# MIN_MACOS when it is set, otherwise the newest minimum found, starting from
# FLOOR - the shared Frameworks/' minimum for an app, "" otherwise. Leaves
# that minimum in CHECKED_MIN_MACOS. Runs before signing, because editing
# Info.plist afterwards breaks the bundle's seal.
check_min_macos() {
    local name="$1" plist="$2" floor="$3"
    shift 3
    local too_new="" f v
    while IFS= read -r -d '' f; do
        case "$(file -b "$f")" in
            Mach-O*) ;;
            *) continue ;;
        esac
        v=$(macho_min_macos "$f")
        [ -n "$v" ] || continue
        if [ -z "$floor" ] || version_newer "$v" "$floor"; then
            floor="$v"
        fi
        if [ -n "$MIN_MACOS" ] && version_newer "$v" "$MIN_MACOS"; then
            too_new+="    macOS $v  ${f#"$OUTPUT_DIR"/}"$'\n'
        fi
    done < <(find "$@" -type f -print0 2>/dev/null)

    if [ -z "$floor" ]; then
        echo "  ERROR: no Mach-O file with a minimum macOS found for $name"
        exit 1
    fi

    if [ -n "$too_new" ]; then
        local msg="$name needs macOS $floor, but MACOSX_DEPLOYMENT_TARGET promises $MIN_MACOS"
        [ -n "${GITHUB_ACTIONS:-}" ] && echo "::error::$msg"
        echo "  ERROR: $msg. These binaries would not load on macOS $MIN_MACOS:"
        printf '%s' "$too_new"
        echo "  Every bundled library has to be built for $MIN_MACOS: scripts/macos-deps.sh builds"
        echo "  them (a Homebrew library carries the macOS its bottle was built for). Or raise"
        echo "  MACOSX_DEPLOYMENT_TARGET (.github/workflows/build.yml, MacOS/deps/triplets)."
        exit 1
    fi

    local declared="${MIN_MACOS:-$floor}"
    if [ -n "$plist" ]; then
        /usr/libexec/PlistBuddy -c "Add :LSMinimumSystemVersion string $declared" "$plist"
    fi
    CHECKED_MIN_MACOS="$floor"
    echo "$name $declared" >> "$MIN_MACOS_LOG"
    echo "  $name: minimum macOS $declared (newest minimum among its binaries: $floor)"
}

# ── Helper: Code sign ────────────────────────────────────────────────────────
#
# Unsigned builds. --no-sign (every pull request and manual CI run) used to
# skip codesign altogether. That left an arm64 app with the linker's
# signature on its executable and nothing else: no sealed Info.plist or
# resources, and on the dylibs whatever install_name_tool and strip had left
# of their signatures - and Apple silicon runs no code without a valid one.
# It also meant a signing failure (a stray file in a bundle, a broken seal)
# could only show up on main, in the release build. So --no-sign signs ad
# hoc, with the same options and entitlements as the Developer ID signature
# and in the same order, but without --timestamp: ad hoc needs no
# certificate and asks Apple nothing, so it brings back none of the network
# failures that took signing out of pull requests (0.8.31).
#
# Gatekeeper still refuses an ad-hoc app once a browser has downloaded it -
# on Apple silicon with "<app> is damaged and can't be opened". Only the
# Developer ID and notarization change that, and those stay on main. So the
# image says what it is in its name (UltraCanvas-MacOS-<version>-<arch>-unsigned.dmg)
# and carries a read-me with the command that opens it. Before, a pull
# request's image had exactly the release's name, 0.9.147's arm64 image
# came both signed and unsigned, and nothing told the two apart until macOS
# refused one.

# sign_code [codesign options] PATH... - sign with the Developer ID and a
# secure timestamp, or ad hoc and offline with --no-sign.
sign_code() {
    if $DO_SIGN; then
        codesign_timestamped --options runtime "$@"
    else
        codesign --force --timestamp=none --options runtime --sign - "$@"
    fi
}

# codesign_timestamped [codesign options] PATH... - sign with the Developer ID
# and a secure timestamp, with retries. Every such signature asks Apple's
# timestamp server, and a release asks it well over a hundred times: 0.9.738
# was lost on 2026-12-22 to a single "The timestamp service is not available."
# in the middle of the suite, its build and tests green on every platform.
# Only an answer about the timestamp is tried again, SIGN_ATTEMPTS times
# (default 8) with the pauses of retry_stapler, about six minutes in all; a
# signature that fails for another reason (the certificate, a stray file in
# a bundle) ends the run at once, as before. codesign names the file before
# its message ("<path>: <message>"), so the path is cut off before looking.
codesign_timestamped() {
    local attempts="${SIGN_ATTEMPTS:-8}" attempt wait output status
    for attempt in $(seq 1 "$attempts"); do
        status=0
        output=$(codesign --force --timestamp --sign "$IDENTITY" "$@" 2>&1) || status=$?
        if [ -n "$output" ]; then printf '%s\n' "$output"; fi
        if [ "$status" -eq 0 ]; then return 0; fi
        if ! printf '%s\n' "$output" | sed 's/^.*: //' | grep -i "timestamp" > /dev/null; then
            return "$status"
        fi
        if [ "$attempt" -lt "$attempts" ]; then
            wait=$((20 + (attempt - 1) * 15))
            if [ "$wait" -gt 60 ]; then wait=60; fi
            echo "  No timestamp from Apple (attempt $attempt of $attempts); signing again in $wait s"
            sleep "$wait"
        fi
    done
    echo "  ERROR: Apple's timestamp service gave no timestamp in $attempts attempts"
    return "$status"
}

codesign_bundle() {
    local app_bundle="$1"

    echo "  Signing bundle..."

    # The shared suite Frameworks/ is signed once, before any app
    # (sign_shared_frameworks); the bundle holds only its plug-ins and
    # executable.

    # Plug-in modules loaded at runtime (the LaTeX engine, UltraNet's
    # plug-ins under PlugIns/UltraNet/) are signed like the frameworks:
    # inside-out, before the executable and the bundle.
    local module
    while IFS= read -r -d '' module; do
        case "$(file -b "$module")" in Mach-O*) sign_code "$module" ;; esac
    done < <(find "$app_bundle/Contents/PlugIns" -type f -print0 2>/dev/null)

    # Sign the main executable with hardened runtime + secure timestamp.
    # A companion beside it (an app on its own for the store carries
    # UltraFeedback there) is a program of its own and gets its own app's
    # entitlements: without disable-library-validation the hardened runtime
    # would not let it load the bundle's dylibs.
    local exe main
    main="$(basename "$app_bundle" .app)"
    for exe in "$app_bundle/Contents/MacOS/"*; do
        if [ "$(basename "$exe")" != "$main" ] && \
           [ -f "$APP_ENTITLEMENTS_DIR/$(basename "$exe").entitlements" ]; then
            sign_code --entitlements "$APP_ENTITLEMENTS_DIR/$(basename "$exe").entitlements" "$exe"
        else
            sign_code "$exe"
        fi
    done

    # Sign the outer bundle with hardened runtime, secure timestamp, and the
    # app's entitlements (write_app_entitlements)
    sign_code --entitlements \
        "$APP_ENTITLEMENTS_DIR/$(basename "$app_bundle" .app).entitlements" \
        "$app_bundle"

    # Verify the final bundle, and log the entitlements it was signed with
    codesign --verify --verbose=4 --strict "$app_bundle"
    codesign --display --entitlements - "$app_bundle"

    echo "  Bundle signed"
}

# ── Helper: Notarize bundle ──────────────────────────────────────────────────

# $2 = false skips stapling: a ticket can only be stapled to a bundle, a disk
# image or an installer package, never to a bare command-line executable.
# Gatekeeper looks the notarization of such a tool up online instead.
#
# $1 may also be a disk image: notarytool takes a .dmg as it is, so only a
# bundle or a tool folder is zipped first.
# Staple the notarization ticket to a bundle or image and validate it, with
# retries. Both the staple and the validate are lookups on Apple's CloudKit
# ticket service, and from 2026-10-12 that lookup failed with "The network
# connection was lost" (stapler exit 68) on every release build from
# 0.9.253 to 0.9.265 - thirteen in a row, each after a notarization Apple
# had already accepted; in each run some bundles stapled and a later one did
# not, and in 0.9.265 a staple went through and the validate right after it
# did not. The five tries twenty seconds apart that followed were not
# enough either: 0.9.307 (the Intel leg) got UltraFiler.app stapled on the
# fifth try and then had no try left for its validate, and 0.9.348 lost all
# five on the demo image inside two minutes. So the staple and the validate
# each have a budget of their own, STAPLE_ATTEMPTS tries (default 8), and
# the pause grows from 20 s by 15 s a try to 60 s - about six minutes for
# each. A staple that worked is not repeated, only its validate; only a
# lookup that fails every time ends the run. A lookup without an answer after
# STAPLE_LIMIT seconds (default 300, where half a second is normal) is a
# failed one.
staple_bundle() {
    local target="$1"
    retry_stapler staple "$target" && retry_stapler validate "$target"
}

# run_limited SECONDS COMMAND... - runs COMMAND and stops it when it has not
# ended after SECONDS, with status 124; macOS has no timeout(1). For the calls
# to Apple: one that hangs would hold the Mac until GitHub ends the job after
# six hours, and the macOS build of every newer version waits behind it
# (0.9.816 on 2026-12-30: notarytool sat at "initiating connection to the
# Apple notary service" for three hours). A subshell, so that `set +x` keeps
# the wait out of the log and out of the caller.
run_limited() (
    set +x
    limit="$1"
    shift
    "$@" &
    pid=$!
    waited=0
    while kill -0 "$pid" 2>/dev/null; do
        if [ "$waited" -ge "$limit" ]; then
            # Not the whole command: its arguments hold the password.
            echo "  No end after $limit s, so it is stopped: $1 $2 $3"
            # xcrun's child as well, should it have one: it would hold the
            # pipe to tee open.
            pkill -P "$pid" 2>/dev/null || true
            kill "$pid" 2>/dev/null || true
            sleep 2
            pkill -9 -P "$pid" 2>/dev/null || true
            kill -9 "$pid" 2>/dev/null || true
            wait "$pid" 2>/dev/null || true
            exit 124
        fi
        sleep 1
        waited=$((waited + 1))
    done
    wait "$pid"
)

retry_stapler() {
    local action="$1" target="$2" attempt wait
    local attempts="${STAPLE_ATTEMPTS:-8}"
    for attempt in $(seq 1 "$attempts"); do
        if run_limited "${STAPLE_LIMIT:-300}" xcrun stapler "$action" "$target"; then
            return 0
        fi
        if [ "$attempt" -lt "$attempts" ]; then
            wait=$((20 + (attempt - 1) * 15))
            [ "$wait" -gt 60 ] && wait=60
            echo "  The $action of $(basename "$target") failed (attempt $attempt of $attempts); trying again in $wait s"
            sleep "$wait"
        fi
    done
    echo "  ERROR: the notarization ticket could not be $([ "$action" = validate ] && echo "validated on" || echo "stapled to") $(basename "$target") after $attempts attempts"
    return 1
}

notarize_bundle() {
    local app_bundle="$1"
    local staple="${2:-true}"
    local submit_path="$app_bundle" zip_path=""
    local submit_log
    submit_log=$(mktemp)

    if [ -d "$app_bundle" ]; then
        zip_path="${app_bundle%.app}-notarize.zip"
        submit_path="$zip_path"
        echo "  Creating zip for notarization..."
        /usr/bin/ditto -c -k --keepParent "$app_bundle" "$zip_path"
    fi

    # Submit, and wait for Apple's verdict. The runner's network dropped out
    # of that wait twice on 2026-10-09 ("The Internet connection appears to
    # be offline"), once in the suite's image and once in UltraCanvasStart's,
    # each time after the upload had succeeded and while Apple was still
    # processing - and each time it cost the whole leg and its release. So
    # the wait is resumed rather than failed: the submission id is kept from
    # the submit, and while the status is not final the wait is taken up
    # again on that id, up to NOTARY_WAIT_ATTEMPTS times (default 6) with a
    # pause between, which asks Apple nothing new. Only a submit whose upload
    # did not go through is submitted again, twice at most: one that says
    # nothing of an uploaded file - the id comes before the upload, and a wait
    # on it alone would never end.
    #
    # The submit and each wait have a time limit (run_limited), as either can
    # hang for good: NOTARY_SUBMIT_LIMIT seconds (default 1800) for a submit,
    # which takes up to 14 minutes with Apple's verdict, and five minutes more
    # than notarytool's own for a wait. A submit stopped after its upload
    # loses nothing: the wait goes on with its id.
    local submission_id="" status="" attempt
    local notary=(--apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD")
    for attempt in 1 2 3; do
        echo "  Submitting to Apple notary service (this may take a few minutes)..."
        # Tee to a temp file so we keep live progress output AND can parse
        # the result; a failed wait must not end the run here (set -e).
        run_limited "${NOTARY_SUBMIT_LIMIT:-1800}" \
            xcrun notarytool submit "$submit_path" "${notary[@]}" --wait 2>&1 | tee "$submit_log" || true
        submission_id=""
        if grep -q 'Successfully uploaded file' "$submit_log"; then
            submission_id=$(awk '/^  id:/ {print $2; exit}' "$submit_log")
        fi
        status=$(awk '/^  status:/ {print $2}' "$submit_log" | tail -n 1)
        [ -n "$submission_id" ] && break
        if [ "$attempt" -lt 3 ]; then
            echo "  The upload did not go through; submitting again in 30 s"
            sleep 30
        fi
    done
    [ -n "$zip_path" ] && rm -f "$zip_path"
    if [ -z "$submission_id" ]; then
        echo "  ERROR: the notary service took no submission"
        rm -f "$submit_log"
        exit 1
    fi

    attempt=0
    while [ "$status" != "Accepted" ] && [ "$status" != "Invalid" ] && [ "$status" != "Rejected" ]; do
        attempt=$((attempt + 1))
        if [ "$attempt" -gt "${NOTARY_WAIT_ATTEMPTS:-6}" ]; then
            echo "  ERROR: no final status for submission $submission_id after $((attempt - 1)) resumed waits (last: '${status:-none}')"
            rm -f "$submit_log"
            exit 1
        fi
        echo "  The wait on submission $submission_id ended without a final status ('${status:-none}'); resuming it in 30 s ($attempt of ${NOTARY_WAIT_ATTEMPTS:-6})"
        sleep 30
        run_limited 2100 \
            xcrun notarytool wait "$submission_id" "${notary[@]}" --timeout 30m 2>&1 | tee "$submit_log" || true
        status=$(awk '/^  status:/ {print $2}' "$submit_log" | tail -n 1)
    done
    rm -f "$submit_log"

    if [ "$status" != "Accepted" ]; then
        echo "  ERROR: Notarization status is '$status' (expected 'Accepted')"
        echo "  Fetching notarization log for submission $submission_id..."
        run_limited 300 xcrun notarytool log "$submission_id" "${notary[@]}" || true
        exit 1
    fi

    if [ "$staple" = "true" ]; then
        echo "  Stapling notarization ticket..."
        staple_bundle "$app_bundle"
    fi

    echo "  Notarized: $(basename "$app_bundle")"
}

# ── Demo sample content ──────────────────────────────────────────────────────
#
# media/ is two things: what the framework and the apps read at run time
# (icons, fonts, the MicroTeX fonts, OCR data, app icons, ...) and the DemoApp's
# sample files - 3D models, videos, pictures, vector drawings, sound, e-books.
# The samples are ~112 MB of media's ~121 MB, and every .app used to get its own
# copy: six bundles made the macOS artifact 920 MB against Linux's 190 MB, which
# ships media/ once (share/media). Only UltraCanvasDemo opens them, so only its
# bundle carries them; nothing else in the tree reads these folders (checked
# 2026-09-28 - the only other mentions are code comments).
#
# Listed here as exclusions rather than the runtime folders as inclusions, so a
# runtime folder added later is shipped by default instead of silently missing.
DEMO_SAMPLE_MEDIA=(3D videos images vector audios ebooks textsamples LaTex diagrams sample.pdf)

# Apps that never typeset LaTeX, so their bundles get neither the LaTeX module
# (PlugIns/libUltraCanvasLaTeX.dylib and the libraries it pulls into
# Frameworks/) nor its fonts (media/microtex). Neither app has a text area,
# rich-text or Markdown view of its own; the one Markdown view they reach is
# the modal dialog's message, which shows $...$ as plain text (Greek names
# substituted) when the module is absent - and their dialogs carry only their
# own status and error text. An app added to the bundle list keeps LaTeX by
# default; add it here only after checking the same.
NO_LATEX_APPS=(UltraNetMonitor DeviceExplorer SmartHomeCenter UltraMail ChatCube)

# The UltraNet plug-ins an app loads - the MODULE libraries of
# <build>/Plugins/UltraNet, named ultranet_<name> - which go into the
# bundle's Contents/PlugIns/UltraNet/, where UltraNet looks inside a bundle
# (<exe>/../PlugIns/UltraNet), with their dylibs in the shared Frameworks/.
# "all" is every plug-in the build made; nothing printed, none. Linux and
# Windows give every app all of them from one shared folder; a bundle carries
# its own, so each app names what it loads:
#   UltraMail       the mail protocols (IMAP, SMTP, POP3, JMAP) and what an
#                   account may reach besides - every one. Without them it
#                   starts and reports that the IMAP plug-in was not found.
#   DeviceExplorer  mdns: the DNS-SD browser behind its network printers
#                   (IODeviceManager's IPP enumeration) and its eSCL
#                   scanners, which it finds no other way.
#   Texter, UltraFiler, UltraCanvasDemo
#                   mdns: they print. The print dialog's choice is looked up
#                   among IODeviceManager's printers, and the network
#                   printers no CUPS queue reaches are browsed for through
#                   mdns. Every app that prints (ShowPrintDialog,
#                   PrintTextWithDialog, PrintDocumentWithDialog or
#                   IODeviceManager's printers) gets at least mdns.
# UltraNetMonitor loads none: it reads the system's socket table.
ultranet_plugins_of() {
    case "$1" in
        UltraMail)      echo "all" ;;
        DeviceExplorer|Texter|UltraFiler|UltraCanvasDemo) echo "mdns" ;;
        # ChatCube Direct finds and announces ChatCubes on the local network.
        ChatCube)       echo "mdns" ;;
    esac
}

# True when app $1 loads UltraIM's provider modules - the MODULE libraries of
# <build>/Plugins/UltraIM, ultraim_<network> - and TDLib with them
# (build_app_bundle puts them in Contents/PlugIns/UltraIM/). ChatCube alone,
# as on Linux and Windows (package-linux.sh, package-win.sh).
app_loads_ultraim() {
    [ "$1" = "ChatCube" ]
}

# True when the app $1 is in NO_LATEX_APPS.
app_without_latex() {
    local a
    for a in "${NO_LATEX_APPS[@]}"; do
        [ "$a" = "$1" ] && return 0
    done
    return 1
}

# Copy media/ into $1; with $2 = "samples" the demo sample content comes too,
# with $3 = "nolatex" the MicroTeX fonts stay out.
copy_media() {
    local dest="$1" with_samples="$2" latex="${3:-}"
    mkdir -p "$dest"
    local entry name skip s
    for entry in "$SCRIPT_DIR"/media/*; do
        name="$(basename "$entry")"
        skip=false
        [ "$latex" = "nolatex" ] && [ "$name" = "microtex" ] && skip=true
        # The bundled emoji fonts (11.7 MB) are for fontconfig; macOS draws
        # Apple Color Emoji, so no bundle carries them.
        [ "$name" = "emoji" ] && skip=true
        if [ "$with_samples" != "samples" ]; then
            for s in "${DEMO_SAMPLE_MEDIA[@]}"; do
                [ "$name" = "$s" ] && { skip=true; break; }
            done
        fi
        $skip || cp -R "$entry" "$dest/"
    done
}

# app_own_version APP - line 1 of the app's own changelog,
# Docs/<APP>/CHANGELOG.md (what scripts/package-store-app.sh names the store
# archive and the Windows installer after); the framework's version for an
# app that has none there. Defined before the bundles are made: the Mac
# App Store package (build_mas_app) is named and versioned with it too.
app_own_version() {
    local changelog="$SCRIPT_DIR/Docs/$1/CHANGELOG.md" own=""
    if [ -f "$changelog" ]; then
        own=$(sed -nE '1s/^#### [0-9-]+ \*([0-9]+(\.[0-9]+)+)\*.*/\1/p' "$changelog")
    fi
    echo "${own:-$VERSION}"
}

# ── Finding built executables ────────────────────────────────────────────────

# Prints the path of executable $1 and succeeds when it was built. Most
# targets land in the build root; some set RUNTIME_OUTPUT_DIRECTORY to bin/
# (UltraFIBU, UltraAuthenticator, UltraPassword), so look in both, as
# package-linux.sh and package-win.sh do.
find_built_exe() {
    local cand
    for cand in "$BUILD_DIR/$1" "$BUILD_DIR/bin/$1"; do
        if [ -f "$cand" ]; then echo "$cand"; return 0; fi
    done
    return 1
}

# Apps that were not built, reported at the end of the run.
SKIPPED_APPS=()

# Runs "$2..." (build_app_bundle or build_cli_tool) for executable $1 when it
# was built, and records it as skipped when it was not.
#
# The check sits outside the build function on purpose. Calling it as
# `build_app_bundle ... || echo skipped` - the obvious way to make a missing
# app non-fatal - switches `set -e` off for the function's entire body: bash
# ignores -e in any command on the left of || or &&. A failure in signing,
# iconutil or the dylib copy would then be carried past, and an unsigned or
# half-built bundle shipped. Called as a plain command, as here, every step
# inside still ends the run when it fails.
package_if_built() {
    local exe_name="$1"; shift
    if ! find_built_exe "$exe_name" >/dev/null; then
        echo "── Skipping $exe_name: not built (looked in $BUILD_DIR and $BUILD_DIR/bin) ──"
        SKIPPED_APPS+=("$exe_name")
        return 0
    fi
    "$@"
}

# ── Build one app bundle ─────────────────────────────────────────────────────

build_app_bundle() {
    local exe_name="$1"
    local display_name="$2"
    local bundle_id="$3"
    local icon_src="$4"
    local category="$5"
    local extra_plist="$6"
    local samples="${7:-}"   # "samples": the demo's sample media and sources

    local exe_path
    if ! exe_path="$(find_built_exe "$exe_name")"; then
        echo "Error: $exe_name not found in $BUILD_DIR or $BUILD_DIR/bin"
        return 1
    fi

    local app_dir="$SUITE_DIR/${exe_name}.app"
    local contents_dir="$app_dir/Contents"

    echo "── Packaging $display_name ──"

    # Create directory structure. No Contents/Frameworks/: the dylibs go to
    # the suite's shared one (see "Suite layout").
    mkdir -p "$contents_dir/MacOS"
    mkdir -p "$contents_dir/Resources"

    # PkgInfo
    echo -n "APPL????" > "$contents_dir/PkgInfo"

    # Generate .icns
    generate_icns "$SCRIPT_DIR/$icon_src" "$contents_dir/Resources/AppIcon.icns"

    # Generate Info.plist, and the entitlements codesign_bundle signs with
    generate_plist "$contents_dir/Info.plist" \
        "$exe_name" "$display_name" "$bundle_id" "$VERSION" "$category" "$extra_plist"
    write_app_entitlements "$exe_name"

    # Copy executable
    cp "$exe_path" "$contents_dir/MacOS/$exe_name"
    chmod 755 "$contents_dir/MacOS/$exe_name"
    echo "  Copied executable"

    # Copy media assets to Resources/media/ (the sample content only for the
    # demo - see DEMO_SAMPLE_MEDIA)
    if [ -d "$SCRIPT_DIR/media" ]; then
        local latex_media=""
        app_without_latex "$exe_name" && latex_media="nolatex"
        copy_media "$contents_dir/Resources/media" "$samples" "$latex_media"
        if [ "$samples" = "samples" ]; then
            echo "  Copied media assets (with the demo samples)"
        else
            echo "  Copied media assets (without the demo samples)"
        fi
    else
        echo "  Warning: media/ directory not found"
    fi

    # Copy documentation to Resources/Docs/ (used by the demo's "View Docs").
    if [ -d "$SCRIPT_DIR/Docs" ]; then
        cp -R "$SCRIPT_DIR/Docs" "$contents_dir/Resources/Docs"
        echo "  Copied documentation"
    fi

    # The third-party notices, in every bundle: the licences of the bundled
    # code and fonts ask for them with every copy, and an app cut out of the
    # suite (build_standalone_app) keeps them this way.
    cp "$SCRIPT_DIR/THIRD_PARTY_LICENSES.md" "$contents_dir/Resources/THIRD_PARTY_LICENSES.md"

    # Copy demo example sources to Resources/DemoApp/ so the demo's
    # "View Source" can load them (paths registered in UltraCanvasDemo.cpp).
    # The demo's alone: no other app has a "View Source".
    if [ "$samples" = "samples" ] && ls "$SCRIPT_DIR"/Apps/DemoApp/*.cpp >/dev/null 2>&1; then
        mkdir -p "$contents_dir/Resources/DemoApp"
        cp "$SCRIPT_DIR"/Apps/DemoApp/*.cpp "$contents_dir/Resources/DemoApp/"
        echo "  Copied demo example sources"
    fi

    # The LaTeX math module is a dlopen()ed CMake MODULE emitted to build/lib;
    # inside a bundle the core's loader probes Contents/PlugIns/ (as
    # <exe>/../PlugIns/). Without it CreateLaTeXView() returns nullptr and the
    # demo's LaTeX page reports the module as not found.
    # CMake's default suffix for a MODULE on macOS is ".so"; the build sets
    # ".dylib", but accept a tree from before that and ship it under the
    # name the loader asks for.
    local latex_module=""
    if app_without_latex "$exe_name"; then
        echo "  Skipping LaTeX module ($display_name does not typeset LaTeX)"
    else
        for cand in "$BUILD_DIR/lib/libUltraCanvasLaTeX.dylib" "$BUILD_DIR/lib/libUltraCanvasLaTeX.so"; do
            if [ -f "$cand" ]; then latex_module="$cand"; break; fi
        done
        if [ -n "$latex_module" ]; then
            mkdir -p "$contents_dir/PlugIns"
            cp "$latex_module" "$contents_dir/PlugIns/libUltraCanvasLaTeX.dylib"
            chmod 644 "$contents_dir/PlugIns/libUltraCanvasLaTeX.dylib"
            echo "  Copied LaTeX module: $(basename "$latex_module") -> PlugIns/libUltraCanvasLaTeX.dylib"
        else
            echo "  Warning: LaTeX module not found in $BUILD_DIR/lib - this bundle will not render LaTeX"
        fi
    fi

    # UltraNet's plug-ins, those the app loads (ultranet_plugins_of).
    local net_wanted net_name plugin found
    net_wanted="$(ultranet_plugins_of "$exe_name")"
    if [ -n "$net_wanted" ]; then
        mkdir -p "$contents_dir/PlugIns/UltraNet"
        for net_name in $net_wanted; do
            found=false
            for plugin in "$BUILD_DIR"/Plugins/UltraNet/*.so "$BUILD_DIR"/Plugins/UltraNet/*.dylib; do
                [ -f "$plugin" ] || continue
                if [ "$net_name" != "all" ]; then
                    case "$(basename "$plugin")" in "ultranet_$net_name".*) ;; *) continue ;; esac
                fi
                cp "$plugin" "$contents_dir/PlugIns/UltraNet/"
                chmod 644 "$contents_dir/PlugIns/UltraNet/$(basename "$plugin")"
                found=true
            done
            if ! $found; then
                echo "Error: $display_name loads UltraNet's plug-in(s) '$net_name' and $BUILD_DIR/Plugins/UltraNet has none" >&2
                return 1
            fi
        done
        echo "  Copied UltraNet plug-ins: $(ls "$contents_dir/PlugIns/UltraNet" | tr '\n' ' ')"
    fi

    # UltraIM's provider modules (app_loads_ultraim) in Contents/PlugIns/UltraIM/,
    # where ChatCube looks inside a bundle (ResolvePluginDirectory in
    # Apps/ChatCube/main.cpp), their dylibs in the shared Frameworks/ (below);
    # and TDLib, which the Telegram provider dlopens from tdlib/ there, as
    # cmake/UltraCanvasTdlib.cmake left it: libtdjson beside an OpenSSL 1.1 of
    # its own, the three reaching each other through @loader_path/. They go
    # as they are - that OpenSSL is not the suite's, so it stays out of the
    # shared Frameworks/ - but for their install names, the paths of the
    # wheel's build machine (/DLC/tdjson/.dylibs/...), which become
    # @loader_path/<name>. TDLib's notice goes to Resources/UltraIM/tdlib/:
    # a file that is no code has no place among the nested code. Without
    # ultraim_direct ChatCube can only report "The ChatCube Direct module was
    # not found", so a bundle without it fails here, as on Linux and Windows.
    if app_loads_ultraim "$exe_name"; then
        local im_dir="$contents_dir/PlugIns/UltraIM" im_module td
        mkdir -p "$im_dir"
        for im_module in "$BUILD_DIR"/Plugins/UltraIM/*.so "$BUILD_DIR"/Plugins/UltraIM/*.dylib; do
            [ -f "$im_module" ] || continue
            cp "$im_module" "$im_dir/"
            chmod 644 "$im_dir/$(basename "$im_module")"
        done
        if ! compgen -G "$im_dir/ultraim_direct.*" >/dev/null; then
            echo "Error: $display_name is packaged without ultraim_direct, its ChatCube Direct provider ($BUILD_DIR/Plugins/UltraIM has none)" >&2
            return 1
        fi
        echo "  Copied UltraIM providers: $(ls "$im_dir" | tr '\n' ' ')"
        if compgen -G "$BUILD_DIR/Plugins/UltraIM/tdlib/*.dylib" >/dev/null; then
            mkdir -p "$im_dir/tdlib"
            for td in "$BUILD_DIR"/Plugins/UltraIM/tdlib/*.dylib; do
                cp "$td" "$im_dir/tdlib/"
                chmod 644 "$im_dir/tdlib/$(basename "$td")"
                install_name_tool -id "@loader_path/$(basename "$td")" "$im_dir/tdlib/$(basename "$td")"
            done
            if [ -f "$BUILD_DIR/Plugins/UltraIM/tdlib/README.txt" ]; then
                mkdir -p "$contents_dir/Resources/UltraIM/tdlib"
                cp "$BUILD_DIR/Plugins/UltraIM/tdlib/README.txt" "$contents_dir/Resources/UltraIM/tdlib/"
            fi
            echo "  Copied TDLib: $(ls "$im_dir/tdlib" | tr '\n' ' ')"
        else
            echo "  No TDLib in $BUILD_DIR/Plugins/UltraIM/tdlib (none for this platform): Telegram signs in only where a libtdjson is found at run time"
        fi
    fi

    # Bundle Homebrew dylibs into the shared suite Frameworks/
    bundle_dylibs "$contents_dir/MacOS/$exe_name" "$SHARED_FW" "$APP_FW_REF"

    # The UltraNet plug-ins' own dependencies (libcurl, OpenSSL, ...), into
    # the shared Frameworks/ the same way as the LaTeX module's below.
    if [ -d "$contents_dir/PlugIns/UltraNet" ]; then
        local net_plugin
        for net_plugin in "$contents_dir"/PlugIns/UltraNet/*; do
            [ -f "$net_plugin" ] && bundle_dylibs "$net_plugin" "$SHARED_FW" "$APP_FW_REF"
        done
    fi

    # The UltraIM providers' own dependencies (libsodium, Opus, ...), the
    # same way. TDLib is not among them: its OpenSSL is beside it.
    if [ -d "$contents_dir/PlugIns/UltraIM" ]; then
        local im_plugin
        for im_plugin in "$contents_dir"/PlugIns/UltraIM/*; do
            [ -f "$im_plugin" ] && bundle_dylibs "$im_plugin" "$SHARED_FW" "$APP_FW_REF"
        done
    fi

    # The module's own Homebrew dependencies (cairo, pango, ...) are largely
    # the executable's, but collect and rewrite them from the module as well
    # so a dependency only it has is bundled and its load commands point into
    # the shared Frameworks/ (@executable_path resolves against the app,
    # which is right for a plugin the app loads).
    if [ -f "$contents_dir/PlugIns/libUltraCanvasLaTeX.dylib" ]; then
        bundle_dylibs "$contents_dir/PlugIns/libUltraCanvasLaTeX.dylib" "$SHARED_FW" "$APP_FW_REF"
    fi

    # PlugIns/ is absent from a bundle without the LaTeX module, and a missing
    # path makes strip_binaries' du fail - fatal under set -e -o pipefail.
    # The shared Frameworks/ is stripped once, after the last app.
    local strip_dirs=("$contents_dir/MacOS")
    [ -d "$contents_dir/PlugIns" ] && strip_dirs+=("$contents_dir/PlugIns")
    strip_binaries "${strip_dirs[@]}"

    # A run path to the shared folder, after strip_binaries has deleted the
    # build tree's. A library built without header padding (mupdf, croco)
    # keeps some of its references as @rpath/<name> - install_name_tool
    # cannot lengthen them once the padding is used up, and fix_install_names
    # lets that pass - and dyld expands @rpath against the run paths of the
    # executable, so with this one those references resolve to the shared
    # Frameworks/ too. verify_suite checks each of them against the folder.
    install_name_tool -add_rpath "$APP_FW_REF" "$contents_dir/MacOS/$exe_name"

    # Signed and notarized after the last app (finish_suite): the shared
    # Frameworks/ has to be complete and signed first.
    BUILT_APPS+=("$app_dir")

    local bundle_size
    bundle_size=$(du -sh "$app_dir" | cut -f1)
    echo "  Bundle size: $bundle_size"
    echo ""
}

# ── Package one command-line tool ────────────────────────────────────────────
#
# A command-line tool is not an .app: it ships as <name>/bin/<name> and loads
# from the suite's shared Frameworks/ two levels up, exactly as the apps do
# three levels up. It used to carry its own Frameworks/, which was small while
# the core was static; with the shared core it would have been a second copy
# of libUltraCanvas and everything it loads.

build_cli_tool() {
    local exe_name="$1"

    local exe_path
    if ! exe_path="$(find_built_exe "$exe_name")"; then
        echo "Error: $exe_name not found in $BUILD_DIR or $BUILD_DIR/bin"
        return 1
    fi

    local tool_dir="$SUITE_DIR/$exe_name"

    echo "── Packaging $exe_name (command line) ──"

    mkdir -p "$tool_dir/bin"
    cp "$exe_path" "$tool_dir/bin/$exe_name"
    chmod 755 "$tool_dir/bin/$exe_name"
    echo "  Copied executable"

    bundle_dylibs "$tool_dir/bin/$exe_name" "$SHARED_FW" "$TOOL_FW_REF"
    strip_binaries "$tool_dir/bin"
    # The run path to the shared folder, as build_app_bundle gives an app.
    install_name_tool -add_rpath "$TOOL_FW_REF" "$tool_dir/bin/$exe_name"

    # Signed after the shared Frameworks/ it loads from, and notarized with
    # the rest of the suite folder (finish_suite).
    BUILT_TOOLS+=("$tool_dir/bin/$exe_name")

    echo "  Tool size: $(du -sh "$tool_dir" | cut -f1)"
    echo ""
}

# ── Suite checks, signing and notarization ──────────────────────────────────

# Fails the run when the suite breaks its layout. Every reference in an app's
# executable, its plug-ins, the command-line tools and the shared dylibs must
# be a system library or a dylib that is in the shared Frameworks/, no app may
# carry Contents/Frameworks/ or a tool its own Frameworks/, and the shared
# core itself must be in the shared folder - an app that still carries the
# framework statically is the ~20-fold copy this layout exists to end. That
# is the rule that keeps a new app from adding another ~95 MB copy of the
# libraries: an app packaged any other way than through build_app_bundle
# trips it.
verify_suite() {
    echo "── Verifying the suite layout ──"
    local errors=0 app tool bin dep name
    for app in "${BUILT_APPS[@]}"; do
        if [ -d "$app/Contents/Frameworks" ] && \
           [ -n "$(ls -A "$app/Contents/Frameworks" 2>/dev/null)" ]; then
            echo "  ERROR: $(basename "$app") has its own Contents/Frameworks/ - apps share $SUITE_NAME/Frameworks/"
            errors=$((errors + 1))
        fi
    done
    for tool in "${BUILT_TOOLS[@]}"; do
        if [ -d "$(dirname "$tool")/../Frameworks" ]; then
            echo "  ERROR: $(basename "$tool") has its own Frameworks/ - tools share $SUITE_NAME/Frameworks/"
            errors=$((errors + 1))
        fi
    done
    if ! ls "$SHARED_FW"/libUltraCanvas.*.dylib >/dev/null 2>&1; then
        echo "  ERROR: no libUltraCanvas.*.dylib in $SUITE_NAME/Frameworks/ - the build was not a shared core (ULTRACANVAS_BUILD_SHARED=ON)"
        errors=$((errors + 1))
    fi
    while IFS= read -r -d '' bin; do
        case "$(file -b "$bin")" in Mach-O*) ;; *) continue ;; esac
        while IFS= read -r dep; do
            case "$dep" in
                /System/*|/usr/lib/*) ;;
                "$APP_FW_REF"/*|"$TOOL_FW_REF"/*|@rpath/*)
                    # @rpath/<name>: a reference fix_install_names could not
                    # lengthen, resolved through the run path each
                    # executable carries (build_app_bundle).
                    name="${dep#"$APP_FW_REF"/}"
                    name="${name#"$TOOL_FW_REF"/}"
                    name="${name#@rpath/}"
                    if [ ! -f "$SHARED_FW/$name" ]; then
                        echo "  ERROR: $(basename "$bin") needs $name, which is not in $SUITE_NAME/Frameworks/"
                        errors=$((errors + 1))
                    fi
                    ;;
                @loader_path/*)
                    # TDLib and its OpenSSL (build_app_bundle): the file
                    # beside the one that loads it - or its own install name.
                    if [ ! -f "$(dirname "$bin")/${dep#@loader_path/}" ]; then
                        echo "  ERROR: $(basename "$bin") needs ${dep#@loader_path/} beside it, which is not there"
                        errors=$((errors + 1))
                    fi
                    ;;
                /*)
                    if is_bundled_source "$dep"; then
                        echo "  ERROR: $(basename "$bin") still loads $dep from the build machine"
                        errors=$((errors + 1))
                    fi
                    ;;
            esac
        done < <(otool -L "$bin" 2>/dev/null | tail -n +2 | awk '{print $1}')
    done < <(find "$SHARED_FW" "${BUILT_APPS[@]/%//Contents/MacOS}" \
                  "${BUILT_APPS[@]/%//Contents/PlugIns}" "${BUILT_TOOLS[@]}" \
                  -type f -print0 2>/dev/null)
    if [ "$errors" -gt 0 ]; then
        echo "  $errors layout error(s) - see \"Suite layout\" at the top of this script"
        exit 1
    fi
    echo "  ${#BUILT_APPS[@]} apps and ${#BUILT_TOOLS[@]} tools share $(find "$SHARED_FW" -name '*.dylib' | wc -l | tr -d ' ') dylibs in $SUITE_NAME/Frameworks/"
}

sign_shared_frameworks() {
    echo "  Signing the shared Frameworks/..."
    local dylib
    for dylib in "$SHARED_FW/"*.dylib; do
        if [ -f "$dylib" ]; then
            sign_code "$dylib"
        fi
    done
}

# After the last app: strip the shared Frameworks/ once, check the layout and
# the minimum macOS, sign the shared Frameworks/ and then each app, and
# notarize the whole suite folder in one submission - the apps, their plug-ins,
# the shared dylibs and ultramsg - instead of one round trip to Apple per app.
# Each app then gets its ticket stapled; the folder itself cannot carry one.
finish_suite() {
    echo "── Finishing the $SUITE_NAME suite ──"
    strip_binaries "$SHARED_FW"
    verify_suite

    # Before signing, which seals the Info.plist the minimum is written to.
    # The shared Frameworks/ is read once, and each app's own executable and
    # plug-ins on top of it: every app loads from the same folder.
    echo "── Minimum macOS ──"
    check_min_macos "Frameworks/" "" "" "$SHARED_FW"
    local shared_min="$CHECKED_MIN_MACOS" app
    for app in "${BUILT_APPS[@]}"; do
        local own=("$app/Contents/MacOS")
        [ -d "$app/Contents/PlugIns" ] && own+=("$app/Contents/PlugIns")
        check_min_macos "$(basename "$app")" "$app/Contents/Info.plist" "$shared_min" "${own[@]}"
    done
    for tool in "${BUILT_TOOLS[@]}"; do
        check_min_macos "$(basename "$tool")" "" "$shared_min" "$(dirname "$tool")"
    done

    # Ad hoc with --no-sign (sign_code).
    sign_shared_frameworks
    local tool
    for tool in "${BUILT_TOOLS[@]}"; do
        echo "── Signing $(basename "$tool") ──"
        sign_code "$tool"
        codesign --verify --verbose=4 --strict "$tool"
    done
    for app in "${BUILT_APPS[@]}"; do
        echo "── Signing $(basename "$app") ──"
        codesign_bundle "$app"
    done

    if $NOTARIZE; then
        notarize_bundle "$SUITE_DIR" false
        local app
        for app in "${BUILT_APPS[@]}"; do
            echo "  Stapling $(basename "$app")..."
            staple_bundle "$app"
        done
    fi
    echo ""
}

# ── UltraCanvasStart on its own ──────────────────────────────────────────────
#
# The one bundle that leaves the suite layout, on purpose. UltraCanvasStart
# sets a Mac up for UltraCanvas development, so it has to reach a Mac that
# has nothing yet - and the suite is an image of twenty apps, half a gigabyte.
# With --start-app the finished suite's UltraCanvasStart.app is copied out
# and given a Contents/Frameworks/ of its own: the closure its executable and
# plug-in reach through the suite's shared Frameworks/, with every load
# command rewritten from @executable_path/../../../Frameworks/ (three levels
# up, the suite folder) to @executable_path/../Frameworks/ (its own). The
# copies are the suite's - stripped, the build run paths deleted - and are
# signed again, because the rewrite breaks the seal; the bundle is notarized
# and stapled in a submission of its own, since the suite's ticket covers
# the suite's files and not this copy. verify_suite never sees it: it is not
# in BUILT_APPS, and it is the exception the rule allows - one app shipped
# alone, carrying only what it loads (a fraction of the shared Frameworks/).
#
# The Resources keep the media the framework loads - the fonts, the widget
# icons, the app icons, media/lib (the default window icon and the cursors)
# - and the MicroTeX fonts of the plug-in. Docs/ and the rest of media/ go:
# the app never opens them. The archive is named like the SDKs, after the
# framework version, since the app and the SDK it fetches belong to the same
# release.
#
# --store-app NAME cuts any app of the suite out the same way, into
# --store-dir, for UltraStore: a store package is one app with what it
# loads (scripts/package-store-app.sh zips the bundle). Its Resources keep
# the translations and the emoji fonts besides (STORE_MEDIA), and its
# plug-ins - UltraNet's under PlugIns/UltraNet/ - come along with their
# closure. So do the companions (STANDALONE_COMPANIONS, from
# scripts/companion_programs.txt): the programs an app starts by name,
# UltraFeedback behind "Report a problem". In the suite UltraFeedback.app is
# beside the app and UltraCanvasDesktopShell::FindProgram finds it there; an
# app on its own has nothing beside it, and the menu entry answered
# "UltraFeedback could not be started". Each companion's executable goes in
# the app's Contents/MacOS/, next to the app's own, where FindProgram looks
# first: it shares the bundle's Frameworks/ and Resources/ (the same media),
# so it costs its executable and the few dylibs only it loads.
STANDALONE_FW_REF="@executable_path/../Frameworks"
STANDALONE_MEDIA=(fonts icons appicon lib microtex)
STORE_MEDIA=(fonts icons appicon lib locale emoji microtex)
STANDALONE_APP=""
LAST_STANDALONE_APP=""
# The programs build_standalone_app puts beside the app's executable; set for
# --store-app and --mas-app only (UltraCanvasStart has no "Report a problem").
STANDALONE_COMPANIONS=""
# True while build_standalone_app makes a Mac App Store bundle (build_mas_app).
STANDALONE_FOR_MAS=false
# How long the proof run of an app on its own may take (build_standalone_app):
# an app that does not know --version opens its window and is stopped then.
STANDALONE_RUN_LIMIT=30
# UltraCanvasStart answers --version and ends, and has to: it may take
# longer. An x86_64 bundle built on Apple silicon (UC_MACOS_ARCH, CI's Intel
# row) runs under Rosetta, which translates the program and every library
# it loads on its first launch - 23 to 25 s there, and once past 30 s, which
# failed a package that was fine.
STANDALONE_ANSWER_LIMIT=180

# build_standalone_app NAME OUT_DIR MEDIA... - NAME.app out of the suite into
# OUT_DIR, with its own Frameworks/ and the media folders named; the bundle
# is left in LAST_STANDALONE_APP.
build_standalone_app() {
    local exe_name="$1" out_dir="$2"
    shift 2
    local keep_media=("$@")
    local src_app="$SUITE_DIR/$exe_name.app"
    if [ ! -d "$src_app" ]; then
        echo "Error: $exe_name.app is not in the suite - was $exe_name built?" >&2
        exit 1
    fi
    echo "── Packaging $exe_name on its own ──"
    mkdir -p "$out_dir"
    rm -rf "$out_dir/$exe_name.app"
    local app="$out_dir/$exe_name.app"
    local contents="$app/Contents"
    local fw="$contents/Frameworks"
    cp -R "$src_app" "$app"
    mkdir -p "$fw"

    # The companions, out of their own bundles in the suite. Their load
    # commands point at the suite's Frameworks/ from the same depth as the
    # app's, so the closure and the rewrite below treat them like it.
    local companion companions=""
    for companion in $STANDALONE_COMPANIONS; do
        [ "$companion" = "$exe_name" ] && continue
        if [ ! -x "$SUITE_DIR/$companion.app/Contents/MacOS/$companion" ]; then
            echo "Error: $companion.app is not in the suite - a package of one application carries" >&2
            echo "  $companion beside it (scripts/companion_programs.txt): build $companion" >&2
            exit 1
        fi
        cp "$SUITE_DIR/$companion.app/Contents/MacOS/$companion" "$contents/MacOS/$companion"
        chmod 755 "$contents/MacOS/$companion"
        companions+=" $companion"
        echo "  Beside it: Contents/MacOS/$companion"
    done

    # The resources it loads, nothing else.
    local res="$contents/Resources" entry name keep m
    rm -rf "$res/Docs" "$res/DemoApp"
    for entry in "$res/media"/*; do
        [ -e "$entry" ] || continue
        name="$(basename "$entry")"
        keep=false
        for m in "${keep_media[@]}"; do
            [ "$name" = "$m" ] && keep=true
        done
        $keep || rm -rf "$entry"
    done

    # The closure: every dylib of the suite's Frameworks/ the executable and
    # the plug-in reach, breadth first, copied into the bundle's own.
    local queue_file count=0 current dep
    queue_file=$(mktemp)
    echo "$contents/MacOS/$exe_name" > "$queue_file"
    for companion in $companions; do echo "$contents/MacOS/$companion" >> "$queue_file"; done
    # Every plug-in, the ones in PlugIns/UltraNet/ too.
    while IFS= read -r -d '' current; do
        case "$(file -b "$current")" in Mach-O*) echo "$current" >> "$queue_file" ;; esac
    done < <(find "$contents/PlugIns" -type f -print0 2>/dev/null)
    while [ -s "$queue_file" ]; do
        current=$(head -1 "$queue_file")
        sed -i '' '1d' "$queue_file"
        for dep in $(otool -L "$current" 2>/dev/null | tail -n +2 | awk '{print $1}'); do
            # A reference the suite could not rewrite is still @rpath/<name>
            # (see "the run path" below); the file is in the shared folder
            # under that name all the same.
            case "$dep" in
                "$APP_FW_REF"/*) name="${dep#"$APP_FW_REF"/}" ;;
                @rpath/*)        name="${dep#@rpath/}" ;;
                *) continue ;;
            esac
            [ -f "$fw/$name" ] && continue
            if [ ! -f "$SHARED_FW/$name" ]; then
                echo "  ERROR: $(basename "$current") loads $name, which is not in the suite's Frameworks/" >&2
                exit 1
            fi
            cp "$SHARED_FW/$name" "$fw/$name"
            chmod 644 "$fw/$name"
            count=$((count + 1))
            echo "$fw/$name" >> "$queue_file"
        done
    done
    rm -f "$queue_file"
    echo "  Copied $count of the suite's $(find "$SHARED_FW" -name '*.dylib' | wc -l | tr -d ' ') dylibs"

    # The load commands: from the suite's shared folder to the bundle's own.
    # The new path is shorter than the old, so it always fits the load
    # command. The rewrite invalidates the suite's signatures; they are
    # made again below.
    #
    # A reference the suite left as @rpath/<name> is one install_name_tool
    # could not lengthen: a library built without header padding (mupdf,
    # croco) has room for a few longer load commands and then none, and
    # fix_install_names lets that pass. The same rewrite is tried here, and
    # where it does not fit the reference stays @rpath/<name>: the run path
    # added to the executable below resolves it to the bundle's own
    # Frameworks/, since dyld expands @rpath against the run paths of every
    # image on the load chain up to the executable.
    local bin
    while IFS= read -r -d '' bin; do
        case "$(file -b "$bin")" in Mach-O*) ;; *) continue ;; esac
        chmod u+w "$bin"
        case "$bin" in
            "$fw"/*) install_name_tool -id "$STANDALONE_FW_REF/$(basename "$bin")" "$bin" ;;
        esac
        for dep in $(otool -L "$bin" 2>/dev/null | tail -n +2 | awk '{print $1}'); do
            case "$dep" in
                "$APP_FW_REF"/*)
                    install_name_tool -change "$dep" "$STANDALONE_FW_REF/${dep#"$APP_FW_REF"/}" "$bin" ;;
                @rpath/*)
                    install_name_tool -change "$dep" "$STANDALONE_FW_REF/${dep#@rpath/}" "$bin" 2>/dev/null \
                        || echo "  $(basename "$bin") keeps $dep (no room for the longer path; the run path resolves it)" ;;
            esac
        done
    done < <(find "$contents/MacOS" "$contents/PlugIns" "$fw" -type f -print0 2>/dev/null)
    install_name_tool -add_rpath "$STANDALONE_FW_REF" "$contents/MacOS/$exe_name"
    for companion in $companions; do
        install_name_tool -add_rpath "$STANDALONE_FW_REF" "$contents/MacOS/$companion"
    done

    # Every reference now resolves inside the bundle or to the system.
    local errors=0
    while IFS= read -r -d '' bin; do
        case "$(file -b "$bin")" in Mach-O*) ;; *) continue ;; esac
        for dep in $(otool -L "$bin" 2>/dev/null | tail -n +2 | awk '{print $1}'); do
            case "$dep" in
                /System/*|/usr/lib/*) ;;
                "$STANDALONE_FW_REF"/*|@rpath/*)
                    name="${dep#"$STANDALONE_FW_REF"/}"
                    name="${name#@rpath/}"
                    if [ ! -f "$fw/$name" ]; then
                        echo "  ERROR: $(basename "$bin") needs $name, which is not in the bundle" >&2
                        errors=$((errors + 1))
                    fi ;;
                @loader_path/*)
                    # TDLib and its OpenSSL, beside each other (build_app_bundle).
                    if [ ! -f "$(dirname "$bin")/${dep#@loader_path/}" ]; then
                        echo "  ERROR: $(basename "$bin") needs ${dep#@loader_path/} beside it, which is not there" >&2
                        errors=$((errors + 1))
                    fi ;;
                *)
                    echo "  ERROR: $(basename "$bin") still loads $dep" >&2
                    errors=$((errors + 1)) ;;
            esac
        done
    done < <(find "$contents/MacOS" "$contents/PlugIns" "$fw" -type f -print0 2>/dev/null)
    if [ "$errors" -gt 0 ]; then
        echo "  $errors reference(s) outside the bundle" >&2
        exit 1
    fi

    # The minimum macOS of this bundle's own binaries. The plist keeps the
    # LSMinimumSystemVersion finish_suite wrote, computed over these files
    # and the rest of the suite's; written again it would break the plist.
    local own=("$contents/MacOS" "$fw")
    [ -d "$contents/PlugIns" ] && own+=("$contents/PlugIns")
    check_min_macos "$exe_name (on its own)" "" "" "${own[@]}"

    # Signed inside out like the suite: the dylibs, then the plug-in, the
    # executable and the bundle (codesign_bundle, with the entitlements
    # build_app_bundle wrote for this app). For the Mac App Store
    # (build_mas_app) the bundle is made the store's first - its identifier,
    # its versions - and signed ad hoc under the App Sandbox, so that the run
    # below is the sandboxed program's.
    if $STANDALONE_FOR_MAS; then
        mas_prepare_bundle "$app"
        mas_sign_bundle "$app" ""
    else
        local dylib
        for dylib in "$fw"/*.dylib; do
            [ -f "$dylib" ] && sign_code "$dylib"
        done
        codesign_bundle "$app"
    fi

    # Proof that the closure loads: the bundle runs from where it is.
    # UltraCanvasStart answers --version and ends; an app that does not know
    # the option (UltraMail, for --store-app) opens its window instead and
    # never ends - which held a CI row for hours - so the program runs in the
    # background and is stopped after STANDALONE_RUN_LIMIT seconds
    # (UltraCanvasStart: STANDALONE_ANSWER_LIMIT, as Rosetta's first launch
    # of an x86_64 bundle is slow). The
    # loader refusing a library fails the package either way; for any other
    # app than UltraCanvasStart, not answering is not a failure: every
    # reference was checked against the bundle above.
    # Each companion is run the same way, from the bundle it is now in - but
    # not in a Mac App Store bundle, where it is signed to inherit the app's
    # sandbox and stops at once when nothing sandboxed started it.
    local run_name run_out run_pid run_status waited limit run_names="$exe_name"
    $STANDALONE_FOR_MAS || run_names+=" $companions"
    for run_name in $run_names; do
        echo "  Running the packaged $run_name..."
        run_status=0
        waited=0
        limit=$STANDALONE_RUN_LIMIT
        if [ "$run_name" = "UltraCanvasStart" ]; then
            limit=$STANDALONE_ANSWER_LIMIT
        fi
        run_out=$(mktemp)
        "$contents/MacOS/$run_name" --version > "$run_out" 2>&1 < /dev/null &
        run_pid=$!
        while kill -0 "$run_pid" 2>/dev/null && [ "$waited" -lt "$limit" ]; do
            sleep 1
            waited=$((waited + 1))
        done
        if kill -0 "$run_pid" 2>/dev/null; then
            kill "$run_pid" 2>/dev/null || true
            sleep 2
            kill -9 "$run_pid" 2>/dev/null || true
        fi
        wait "$run_pid" 2>/dev/null || run_status=$?
        if grep -q 'Library not loaded\|Symbol not found' "$run_out"; then
            echo "  ERROR: $run_name does not load from the $exe_name bundle:" >&2
            cat "$run_out" >&2
            rm -f "$run_out"
            exit 1
        fi
        if [ "$run_status" -eq 0 ]; then
            echo "  $(head -1 "$run_out") (answered in about ${waited}s)"
        elif [ "$run_name" = "UltraCanvasStart" ]; then
            echo "  ERROR: $run_name --version ended with status $run_status:" >&2
            cat "$run_out" >&2
            rm -f "$run_out"
            exit 1
        else
            echo "  $run_name did not answer --version (status $run_status; stopped after ${limit}s if it was still running) - its references were checked against the bundle above"
        fi
        rm -f "$run_out"
    done

    # The store's signature and the installer package (build_mas_app); the
    # Mac App Store takes no notarized bundle - Apple signs it again.
    if $STANDALONE_FOR_MAS; then
        mas_package "$app"
    elif $NOTARIZE; then
        notarize_bundle "$app"
    fi
    LAST_STANDALONE_APP="$app"
    echo "  Bundle size: $(du -sh "$app" | cut -f1)"
    echo ""
}

# ── The Mac App Store ────────────────────────────────────────────────────────
#
# --mas-app NAME makes, out of the finished suite's NAME.app, what App Store
# Connect takes for a Mac app. build_mas_app cuts it out as --store-app does
# (build_standalone_app: its own Frameworks/, the store's media, the
# companions beside its executable) with STANDALONE_FOR_MAS set, which makes
# it the store's:
#   - the identifier of its App Store Connect record, exactly (mas_record_id:
#     one that differs, if only in case, is refused at upload);
#   - its own version, line 1 of Docs/<NAME>/CHANGELOG.md, as
#     CFBundleShortVersionString, and MAS_BUILD_NUMBER - CI gives the run's
#     number - as CFBundleVersion, which App Store Connect wants new for
#     every upload of one version (mas_prepare_bundle);
#   - the App Sandbox, in which every program from the Mac App Store runs,
#     with the entitlements of what the app does (mas_write_entitlements); a
#     companion is signed to inherit the app's sandbox, the one sandbox a
#     helper program inside a store app may have;
#   - no hardened runtime: the store does not ask for it, and under it an ad
#     hoc program could not load its ad hoc libraries;
#   - an installer package, <NAME>-MacAppStore-<version>-<arch>.pkg in
#     --mas-dir: the file `xcrun altool --upload-app -t macos` uploads
#     (mas_package).
#
# The bundle is first signed ad hoc and run so (build_standalone_app's proof
# run): the sandbox applies to an ad hoc program as to a signed one, so a
# library it keeps the program from loading fails the packaging here and not
# in App Review. A bundle signed for the store does not run on this Mac at
# all - Apple signs it again for each Mac that installs it - so that run is
# the last. With MAS_PROVISIONING_PROFILE (a Mac App Store profile for the
# identifier, checked with scripts/ios-profile.py) the bundle is then signed
# again: the profile embedded as Contents/embedded.provisionprofile, the
# identity whose certificate the profile names (Apple Distribution), and
# com.apple.application-identifier and the team among its entitlements; the
# package is signed with the team's Mac Installer Distribution identity.
# Without the profile the package is *-unsigned.pkg, which App Store Connect
# would refuse: a pull request proves that the bundle, its sandbox and the
# package are made, as --no-sign proves the suite.
#
# Only the arm64 bundle is uploaded (.github/workflows/build.yml): a Mac with
# an Intel processor does not get it until the package is made universal.

# What the App Sandbox allows app $1 besides the devices it gives a reason for
# (camera_usage, microphone_usage, location_usage): com.apple.security.<key>
# for each key printed. ChatCube: its networks and ChatCube Direct's
# connections both ways (the relay, ICE, mDNS), the files a person picks to
# send or to save (the system's panels hand the sandbox those), printing.
mas_sandbox_of() {
    case "$1" in
        ChatCube) echo "network.client network.server files.user-selected.read-write print" ;;
    esac
}

# mas_write_entitlements NAME [PREFIX TEAM] - the entitlements of NAME's Mac
# App Store bundle, as a property list on stdout: the App Sandbox, what
# mas_sandbox_of allows, the devices; with the profile's PREFIX and TEAM (the
# store's signature) the application identifier and the team, which an ad
# hoc signature must not carry - macOS ends a program that claims them
# without a profile that grants them.
mas_write_entitlements() {
    local name="$1" prefix="${2:-}" team="${3:-}" key
    local keys=(app-sandbox)
    # shellcheck disable=SC2207 # one entitlement a word
    keys+=($(mas_sandbox_of "$name"))
    if [ -n "$(camera_usage "$name")" ]; then keys+=(device.camera); fi
    if [ -n "$(microphone_usage "$name")" ]; then keys+=(device.audio-input); fi
    if [ -n "$(bluetooth_usage "$name")" ]; then keys+=(device.bluetooth); fi
    if [ -n "$(location_usage "$name")" ]; then keys+=(personal-information.location); fi
    printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?>' \
        '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">' \
        '<plist version="1.0">' '<dict>'
    for key in "${keys[@]}"; do
        printf '    <key>com.apple.security.%s</key>\n    <true/>\n' "$key"
    done
    if [ -n "$prefix" ]; then
        printf '    <key>com.apple.application-identifier</key>\n    <string>%s.%s</string>\n' \
            "$prefix" "$(mas_record_id "$name")"
        printf '    <key>com.apple.developer.team-identifier</key>\n    <string>%s</string>\n' "$team"
    fi
    printf '%s\n' '</dict>' '</plist>'
}

# The entitlements of a companion in a Mac App Store bundle (UltraFeedback):
# the app's sandbox, inherited - nothing of its own, as Apple requires of a
# helper program a sandboxed app starts.
mas_write_helper_entitlements() {
    printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?>' \
        '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">' \
        '<plist version="1.0">' '<dict>' \
        '    <key>com.apple.security.app-sandbox</key>' '    <true/>' \
        '    <key>com.apple.security.inherit</key>' '    <true/>' \
        '</dict>' '</plist>'
}

# What app $1's Mac App Store bundle leaves out, as paths under Contents/
# (patterns, one a word): ChatCube's Signal module, which starts signal-cli -
# a program outside the bundle, which the sandbox does not let it run; with
# no module ChatCube offers no Signal.
mas_left_out_of() {
    case "$1" in
        ChatCube) echo "PlugIns/UltraIM/ultraim_signal.*" ;;
    esac
}

# mas_bundle_version VERSION [BUILD] - the CFBundleVersion of a store bundle:
# BUILD (MAS_BUILD_NUMBER) when given, else VERSION; up to three numbers
# separated by dots, as App Store Connect reads it, or nothing and status 1.
mas_bundle_version() {
    local build="${2:-$1}"
    if [[ "$build" =~ ^[0-9]+(\.[0-9]+){0,2}$ ]]; then
        echo "$build"
    else
        return 1
    fi
}

# The bundle as the store has it, before any signature: the record's
# identifier (refused if the suite gave it another), the app's own version,
# the build number and the answers to the export questions
# (mas_export_compliance_of).
mas_prepare_bundle() {
    local app="$1" name plist want have version build
    name="$(basename "$app" .app)"
    plist="$app/Contents/Info.plist"
    want="$(mas_record_id "$name")"
    have="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$plist")"
    if [ "$have" != "$want" ]; then
        echo "  ERROR: $name.app is $have, its App Store Connect record $want (mas_record_id) - App Store Connect refuses an identifier that differs, in case too" >&2
        exit 1
    fi
    local patterns pattern f
    read -r -a patterns <<<"$(mas_left_out_of "$name")"
    for pattern in "${patterns[@]}"; do
        for f in "$app/Contents/"$pattern; do
            [ -e "$f" ] || continue
            rm -rf "$f"
            echo "  Left out of the Mac App Store bundle: ${f#"$app/"}"
        done
    done
    version="$(app_own_version "$name")"
    if ! build="$(mas_bundle_version "$version" "${MAS_BUILD_NUMBER:-}")"; then
        echo "  ERROR: the build number '${MAS_BUILD_NUMBER:-$version}' is not up to three numbers separated by dots (MAS_BUILD_NUMBER)" >&2
        exit 1
    fi
    /usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString $version" \
                            -c "Set :CFBundleVersion $build" "$plist"
    local uses code
    read -r uses code <<<"$(mas_export_compliance_of "$name")"
    /usr/libexec/PlistBuddy -c "Delete :ITSAppUsesNonExemptEncryption" "$plist" 2>/dev/null || true
    /usr/libexec/PlistBuddy -c "Add :ITSAppUsesNonExemptEncryption bool $uses" "$plist"
    /usr/libexec/PlistBuddy -c "Delete :ITSEncryptionExportComplianceCode" "$plist" 2>/dev/null || true
    if [ -n "$code" ]; then
        /usr/libexec/PlistBuddy -c "Add :ITSEncryptionExportComplianceCode string $code" "$plist"
    fi
    plutil -lint "$plist"
    echo "  For the Mac App Store: $want, version $version, build $build, ITSAppUsesNonExemptEncryption $uses${code:+, export compliance code $code}"
}

# mas_sign_bundle APP IDENTITY [PREFIX TEAM] - sign the Mac App Store bundle
# inside out: its dylibs and plug-ins, the companions (to inherit the app's
# sandbox), then the bundle with its entitlements. IDENTITY "" signs ad hoc.
# No timestamp: Apple signs a store app again, and it is one network call to
# Apple fewer.
mas_sign_bundle() {
    local app="$1" identity="$2" prefix="${3:-}" team="${4:-}" name f exe
    name="$(basename "$app" .app)"
    local ent="$APP_ENTITLEMENTS_DIR/$name.mas.entitlements"
    local helper_ent="$APP_ENTITLEMENTS_DIR/mas-helper.entitlements"
    mas_write_entitlements "$name" "$prefix" "$team" > "$ent"
    mas_write_helper_entitlements > "$helper_ent"
    plutil -lint "$ent" "$helper_ent"
    local sign=(codesign --force --timestamp=none --sign "${identity:--}")
    echo "  Signing for the Mac App Store ($([ -n "$identity" ] && echo "identity $identity" || echo "ad hoc"))..."
    while IFS= read -r -d '' f; do
        case "$(file -b "$f")" in Mach-O*) "${sign[@]}" "$f" ;; esac
    done < <(find "$app/Contents/Frameworks" "$app/Contents/PlugIns" -type f -print0 2>/dev/null)
    for exe in "$app/Contents/MacOS/"*; do
        [ "$(basename "$exe")" = "$name" ] && continue
        "${sign[@]}" --entitlements "$helper_ent" "$exe"
    done
    "${sign[@]}" --entitlements "$ent" "$app"
    codesign --verify --strict --verbose=2 "$app"
    codesign --display --entitlements - "$app"
}

# The identity in the keychain whose certificate profile $1 names, as the
# SHA-1 codesign takes; status 1 when the keychain has none.
mas_identity_for_profile() {
    local have sha
    have="$(security find-identity -v -p codesigning 2>/dev/null || true)"
    for sha in $(python3 "$SCRIPT_DIR/scripts/ios-profile.py" field "$1" certificates); do
        if grep -q "$sha" <<<"$have"; then echo "$sha"; return 0; fi
    done
    return 1
}

# The keychain's Mac Installer Distribution identity of team $1 (the
# certificate is still named "3rd Party Mac Developer Installer"), by name, as
# productbuild takes it; status 1 when there is none.
mas_installer_identity() {
    local line
    line="$(security find-identity -v 2>/dev/null \
        | grep -E "\"(3rd Party Mac Developer Installer|Mac Installer Distribution): .*\\($1\\)\"" \
        | head -1)" || true
    [ -n "$line" ] || return 1
    sed -E 's/^[^"]*"(.*)"[^"]*$/\1/' <<<"$line"
}

# The store's signature (with MAS_PROVISIONING_PROFILE) and the installer
# package, into --mas-dir.
mas_package() {
    local app="$1" name version profiler kind platforms prefix team identity installer pkg
    name="$(basename "$app" .app)"
    version="$(app_own_version "$name")"
    mkdir -p "$MAS_OUTPUT_DIR"
    if [ -z "${MAS_PROVISIONING_PROFILE:-}" ]; then
        pkg="$MAS_OUTPUT_DIR/$name-MacAppStore-$version-$PKG_ARCH-unsigned.pkg"
        productbuild --component "$app" /Applications "$pkg"
        echo "  Package (unsigned - App Store Connect takes only a signed one): $pkg"
        MAS_PACKAGES+=("$pkg")
        return 0
    fi

    # The profile: an App Store one, for macOS, for this identifier, not expired.
    profiler="$SCRIPT_DIR/scripts/ios-profile.py"
    kind="$(python3 "$profiler" field "$MAS_PROVISIONING_PROFILE" kind)"
    platforms="$(python3 "$profiler" field "$MAS_PROVISIONING_PROFILE" platforms)"
    if [ "$kind" != "appstore" ] || [[ " $platforms " != *" OSX "* ]]; then
        echo "  ERROR: MAS_PROVISIONING_PROFILE is a $kind profile for ${platforms:-iOS}; the Mac App Store needs a Mac App Store one (macOS, App Store distribution)" >&2
        exit 1
    fi
    if ! python3 "$profiler" pick --bundle-id "$(mas_record_id "$name")" --kind appstore \
            --platform macos "$MAS_PROVISIONING_PROFILE" >/dev/null; then
        echo "  ERROR: MAS_PROVISIONING_PROFILE is for $(python3 "$profiler" field "$MAS_PROVISIONING_PROFILE" pattern), not $(mas_record_id "$name"), or it has expired" >&2
        exit 1
    fi
    prefix="$(python3 "$profiler" field "$MAS_PROVISIONING_PROFILE" prefix)"
    team="$(python3 "$profiler" field "$MAS_PROVISIONING_PROFILE" team)"
    identity="${MAS_SIGN_ID:-}"
    if [ -z "$identity" ] && ! identity="$(mas_identity_for_profile "$MAS_PROVISIONING_PROFILE")"; then
        echo "  ERROR: no identity in the keychain for the certificate(s) the profile names ($(python3 "$profiler" field "$MAS_PROVISIONING_PROFILE" certificates | tr '\n' ' ')) - import the Apple Distribution certificate with its private key" >&2
        exit 1
    fi
    installer="${MAS_INSTALLER_ID:-}"
    if [ -z "$installer" ] && ! installer="$(mas_installer_identity "$team")"; then
        echo "  ERROR: no Mac Installer Distribution identity of team $team in the keychain - import that certificate with its private key" >&2
        exit 1
    fi

    cp "$MAS_PROVISIONING_PROFILE" "$app/Contents/embedded.provisionprofile"
    mas_sign_bundle "$app" "$identity" "$prefix" "$team"
    pkg="$MAS_OUTPUT_DIR/$name-MacAppStore-$version-$PKG_ARCH.pkg"
    productbuild --component "$app" /Applications --sign "$installer" "$pkg"
    pkgutil --check-signature "$pkg"
    echo "  Package (signed for the Mac App Store): $pkg"
    MAS_PACKAGES+=("$pkg")
}

# build_mas_app NAME - NAME's Mac App Store bundle and package, into --mas-dir.
build_mas_app() {
    STANDALONE_FOR_MAS=true
    build_standalone_app "$1" "$MAS_OUTPUT_DIR" "${STORE_MEDIA[@]}"
    STANDALONE_FOR_MAS=false
}

# ── Main ─────────────────────────────────────────────────────────────────────

# Clean and create output directory
rm -rf "$OUTPUT_DIR"
mkdir -p "$OUTPUT_DIR"
SUITE_DIR="$OUTPUT_DIR/$SUITE_NAME"
SHARED_FW="$SUITE_DIR/Frameworks"
mkdir -p "$SHARED_FW"
# The notices of the apps' and the shared Frameworks/' third-party code, where
# a person sees them; each bundle has them in its Resources/ too.
cp "$SCRIPT_DIR/THIRD_PARTY_LICENSES.md" "$SUITE_DIR/THIRD_PARTY_LICENSES.md"
BUILT_APPS=()
BUILT_TOOLS=()

# Document types for Texter (text editor)
TEXTER_DOC_TYPES='    <key>CFBundleDocumentTypes</key>
    <array>
        <dict>
            <key>CFBundleTypeName</key>
            <string>Text Document</string>
            <key>CFBundleTypeRole</key>
            <string>Editor</string>
            <key>LSItemContentTypes</key>
            <array>
                <string>public.plain-text</string>
                <string>public.utf8-plain-text</string>
                <string>net.daringfireball.markdown</string>
                <string>public.source-code</string>
            </array>
        </dict>
    </array>'

# Package Texter
package_if_built "Texter" build_app_bundle \
    "Texter" \
    "UltraCanvas Texter" \
    "com.cloverleaf.UltraCanvasTexter" \
    "media/appicon/Texter.png" \
    "public.app-category.productivity" \
    "$TEXTER_DOC_TYPES"

# Package UltraCanvasDemo
package_if_built "UltraCanvasDemo" build_app_bundle \
    "UltraCanvasDemo" \
    "UltraCanvas Demo" \
    "com.cloverleaf.UltraCanvasDemo" \
    "media/appicon/Demo.png" \
    "public.app-category.developer-tools" \
    "" \
    samples

# Document types for UltraViewer (universal media viewer). Viewer role, so
# Finder offers it under "Open With" for the media it displays without
# claiming to be their editor.
VIEWER_DOC_TYPES='    <key>CFBundleDocumentTypes</key>
    <array>
        <dict>
            <key>CFBundleTypeName</key>
            <string>Media Document</string>
            <key>CFBundleTypeRole</key>
            <string>Viewer</string>
            <key>LSHandlerRank</key>
            <string>Alternate</string>
            <key>LSItemContentTypes</key>
            <array>
                <string>public.image</string>
                <string>public.svg-image</string>
                <string>public.movie</string>
                <string>public.audio</string>
                <string>com.adobe.pdf</string>
                <string>org.idpf.epub-container</string>
                <string>org.openxmlformats.presentationml.presentation</string>
                <string>com.microsoft.powerpoint.ppt</string>
                <string>org.oasis-open.opendocument.presentation</string>
                <string>public.plain-text</string>
            </array>
        </dict>
    </array>'

# Document types for UltraFiler (file manager): a folder or a disk under
# "Open With", beside the Finder; and every other file dropped on its icon in
# the Dock, which it shows in its folder. Rank None: never picked to open such
# a file, only takes it when it is dropped.
ULTRAFILER_DOC_TYPES='    <key>CFBundleDocumentTypes</key>
    <array>
        <dict>
            <key>CFBundleTypeName</key>
            <string>Folder</string>
            <key>CFBundleTypeRole</key>
            <string>Viewer</string>
            <key>LSHandlerRank</key>
            <string>Alternate</string>
            <key>LSItemContentTypes</key>
            <array>
                <string>public.folder</string>
                <string>public.volume</string>
            </array>
        </dict>
        <dict>
            <key>CFBundleTypeName</key>
            <string>File</string>
            <key>CFBundleTypeRole</key>
            <string>Viewer</string>
            <key>LSHandlerRank</key>
            <string>None</string>
            <key>LSItemContentTypes</key>
            <array>
                <string>public.item</string>
            </array>
        </dict>
    </array>'

# Package UltraFiler (file manager)
package_if_built "UltraFiler" build_app_bundle \
    "UltraFiler" \
    "UltraFiler" \
    "com.cloverleaf.UltraFiler" \
    "media/appicon/UltraFiler.png" \
    "public.app-category.utilities" \
    "$ULTRAFILER_DOC_TYPES"

# Package UltraViewer (universal media viewer)
package_if_built "UltraViewer" build_app_bundle \
    "UltraViewer" \
    "UltraViewer" \
    "com.cloverleaf.UltraViewer" \
    "media/appicon/UltraViewer.png" \
    "public.app-category.photography" \
    "$VIEWER_DOC_TYPES"

# Package UltraNetMonitor
package_if_built "UltraNetMonitor" build_app_bundle \
    "UltraNetMonitor" \
    "UltraNetMonitor" \
    "com.cloverleaf.UltraNetMonitor" \
    "media/appicon/UltraNetMonitor.png" \
    "public.app-category.utilities" \
    ""

# Package UltraDBAdmin
package_if_built "UltraDBAdmin" build_app_bundle \
    "UltraDBAdmin" \
    "UltraDBAdmin" \
    "com.cloverleaf.UltraDBAdmin" \
    "media/appicon/UltraDBAdmin.png" \
    "public.app-category.developer-tools" \
    ""

# Package DeviceExplorer
package_if_built "DeviceExplorer" build_app_bundle \
    "DeviceExplorer" \
    "DeviceExplorer" \
    "com.cloverleaf.DeviceExplorer" \
    "media/appicon/DeviceExplorer.png" \
    "public.app-category.utilities" \
    ""

# Package SmartHome Center
package_if_built "SmartHomeCenter" build_app_bundle \
    "SmartHomeCenter" \
    "SmartHomeCenter" \
    "com.cloverleaf.SmartHomeCenter" \
    "media/appicon/SmartHomeCenter.png" \
    "public.app-category.utilities" \
    ""

# Package UltraAuthenticator and UltraPassword (both need libsodium, through
# UltraCrypt, and are not built without it).
package_if_built "UltraAuthenticator" build_app_bundle \
    "UltraAuthenticator" \
    "UltraAuthenticator" \
    "com.cloverleaf.UltraAuthenticator" \
    "media/appicon/UltraAuthenticator.png" \
    "public.app-category.utilities" \
    ""

package_if_built "UltraPassword" build_app_bundle \
    "UltraPassword" \
    "UltraPassword" \
    "com.cloverleaf.UltraPassword" \
    "media/appicon/UltraPassword.png" \
    "public.app-category.utilities" \
    ""

# Package UltraClipboard, the clipboard history (it records while it is open)
package_if_built "UltraClipboard" build_app_bundle \
    "UltraClipboard" \
    "UltraClipboard" \
    "com.cloverleaf.UltraClipboard" \
    "media/appicon/UltraClipboard.png" \
    "public.app-category.utilities" \
    ""

# Package UltraNotifications, the notifications after their toast has gone
package_if_built "UltraNotifications" build_app_bundle \
    "UltraNotifications" \
    "UltraNotifications" \
    "com.cloverleaf.UltraNotifications" \
    "media/appicon/UltraNotifications.png" \
    "public.app-category.utilities" \
    ""

# Package UltraToDo, the task list with reminders and alarms
package_if_built "UltraToDo" build_app_bundle \
    "UltraToDo" \
    "UltraToDo" \
    "com.cloverleaf.UltraToDo" \
    "media/appicon/UltraToDo.png" \
    "public.app-category.productivity" \
    ""

# Package UltraAlbum, the photos and videos by day, month and year
package_if_built "UltraAlbum" build_app_bundle \
    "UltraAlbum" \
    "UltraAlbum" \
    "com.cloverleaf.UltraAlbum" \
    "media/appicon/UltraAlbum.png" \
    "public.app-category.photography" \
    ""

# Package UltraAccount, the ULTRA OS account: sign-up, the email and phone
# verified, the subscription, the recovery keys
package_if_built "UltraAccount" build_app_bundle \
    "UltraAccount" \
    "UltraAccount" \
    "com.cloverleaf.UltraAccount" \
    "media/appicon/UltraAccount.png" \
    "public.app-category.utilities" \
    ""

# Package UltraAffiliates: the store's affiliate programme - links, QR codes,
# the numbers and the payouts
package_if_built "UltraAffiliates" build_app_bundle \
    "UltraAffiliates" \
    "UltraAffiliates" \
    "com.cloverleaf.UltraAffiliates" \
    "media/appicon/UltraAffiliates.png" \
    "public.app-category.business" \
    ""

# Package UltraVerify: who somebody is, how old they are and whom they act for,
# proven once; and the check of a code somebody shows
package_if_built "UltraVerify" build_app_bundle \
    "UltraVerify" \
    "UltraVerify" \
    "com.cloverleaf.UltraVerify" \
    "media/appicon/UltraVerify.png" \
    "public.app-category.utilities" \
    ""

# Package UltraFeedback: error reports, feature wishes, proposals and
# programming inquiries, with the public board
package_if_built "UltraFeedback" build_app_bundle \
    "UltraFeedback" \
    "UltraFeedback" \
    "com.cloverleaf.UltraFeedback" \
    "media/appicon/UltraFeedback.png" \
    "public.app-category.utilities" \
    ""

# Package UltraSnip, the screenshot and screen-recording tool (libVideoFX and
# FFmpeg go to the shared Frameworks/ with the rest)
package_if_built "UltraSnip" build_app_bundle \
    "UltraSnip" \
    "UltraSnip" \
    "com.cloverleaf.UltraSnip" \
    "media/appicon/UltraSnip.png" \
    "public.app-category.utilities" \
    ""

# Package FontFinder: openly licensed fonts from the ULTRA OS font mirror,
# tried and installed for the user (built only with libsodium and UltraNet)
package_if_built "FontFinder" build_app_bundle \
    "FontFinder" \
    "FontFinder" \
    "com.cloverleaf.FontFinder" \
    "media/appicon/FontFinder.png" \
    "public.app-category.graphics-design" \
    ""

# Document types for UltraCharMap: a font file under "Open With", beside Font
# Book.
ULTRACHARMAP_DOC_TYPES='    <key>CFBundleDocumentTypes</key>
    <array>
        <dict>
            <key>CFBundleTypeName</key>
            <string>Font</string>
            <key>CFBundleTypeRole</key>
            <string>Viewer</string>
            <key>LSHandlerRank</key>
            <string>Alternate</string>
            <key>LSItemContentTypes</key>
            <array>
                <string>public.font</string>
            </array>
        </dict>
    </array>'

# Package UltraCharMap: every character of any font, inserted into a text or
# copied
package_if_built "UltraCharMap" build_app_bundle \
    "UltraCharMap" \
    "UltraCharMap" \
    "com.cloverleaf.UltraCharMap" \
    "media/appicon/UltraCharMap.png" \
    "public.app-category.utilities" \
    "$ULTRACHARMAP_DOC_TYPES"

# Document types for QRreader: a picture under "Open With", as in its iOS app
# (Apps/QRreader/CMakeLists.txt).
QRREADER_DOC_TYPES='    <key>CFBundleDocumentTypes</key>
    <array>
        <dict>
            <key>CFBundleTypeName</key>
            <string>Picture</string>
            <key>CFBundleTypeRole</key>
            <string>Viewer</string>
            <key>LSHandlerRank</key>
            <string>Alternate</string>
            <key>LSItemContentTypes</key>
            <array>
                <string>public.image</string>
            </array>
        </dict>
    </array>'

# Package QRreader: the QR code in a picture read, and its link opened (built
# only with zbar)
package_if_built "QRreader" build_app_bundle \
    "QRreader" \
    "QRreader" \
    "com.cloverleaf.QRreader" \
    "media/appicon/QRreader.png" \
    "public.app-category.utilities" \
    "$QRREADER_DOC_TYPES"

# Document types for UltraVideo (the video editor): its own projects as the
# editor, and the media it edits under "Open With" without claiming them.
ULTRAVIDEO_DOC_TYPES='    <key>CFBundleDocumentTypes</key>
    <array>
        <dict>
            <key>CFBundleTypeName</key>
            <string>UltraVideo Project</string>
            <key>CFBundleTypeRole</key>
            <string>Editor</string>
            <key>LSHandlerRank</key>
            <string>Owner</string>
            <key>CFBundleTypeExtensions</key>
            <array>
                <string>ultravideo</string>
            </array>
        </dict>
        <dict>
            <key>CFBundleTypeName</key>
            <string>Media Document</string>
            <key>CFBundleTypeRole</key>
            <string>Editor</string>
            <key>LSHandlerRank</key>
            <string>Alternate</string>
            <key>LSItemContentTypes</key>
            <array>
                <string>public.movie</string>
                <string>public.image</string>
                <string>public.audio</string>
            </array>
        </dict>
    </array>'

# Package UltraVideo (the video editor; libVideoFX and FFmpeg go to the
# shared Frameworks/ with the rest)
package_if_built "UltraVideo" build_app_bundle \
    "UltraVideo" \
    "UltraVideo" \
    "com.cloverleaf.UltraVideo" \
    "media/appicon/UltraVideo.png" \
    "public.app-category.video" \
    "$ULTRAVIDEO_DOC_TYPES"

# Package UltraMail (Apps/UltraMail), with UltraNet's plug-ins in its
# PlugIns/UltraNet/ (ultranet_plugins_of) and no LaTeX module.
package_if_built "UltraMail" build_app_bundle \
    "UltraMail" \
    "UltraMail" \
    "com.cloverleaf.UltraMail" \
    "media/appicon/UltraMail.png" \
    "public.app-category.productivity" \
    ""

# Package UltraCanvasStart, the setup application (Apps/UltraCanvasStart).
# In the suite like every app, and with --start-app also on its own
# (build_standalone_app, after finish_suite).
package_if_built "UltraCanvasStart" build_app_bundle \
    "UltraCanvasStart" \
    "UltraCanvasStart" \
    "com.cloverleaf.UltraCanvasStart" \
    "media/appicon/UltraCanvasStart.png" \
    "public.app-category.developer-tools" \
    ""

# Package ChatCube (Apps/ChatCube), the messenger, as on Linux and Windows:
# its network providers and TDLib in PlugIns/UltraIM/ (app_loads_ultraim),
# mDNS in PlugIns/UltraNet/ for ChatCube Direct on the local network, the
# camera and the microphone for calls and messages, and the identifier of its
# App Store Connect record (mas_record_id) - with --mas-app ChatCube its Mac
# App Store package is cut out of the finished suite (build_mas_app).
package_if_built "ChatCube" build_app_bundle \
    "ChatCube" \
    "ChatCube" \
    "$(mas_record_id ChatCube)" \
    "media/appicon/ChatCube.png" \
    "public.app-category.social-networking" \
    ""

# Package the UltraMessage command line (Apps/UltraMessageCli)
package_if_built "ultramsg" build_cli_tool "ultramsg"

# Package UltraPress (Apps/UltraPress). `UltraPress` is one program, the
# commands and the editor window (two names differing only in case are one
# name on this filesystem): it goes into an app bundle, and beside it as a
# command-line tool - a starter site, the check, a page's HTML shadow, the
# static publish, the WordPress import.
package_if_built "UltraPress" build_app_bundle \
    "UltraPress" \
    "UltraPress" \
    "com.cloverleaf.UltraPress" \
    "media/appicon/UltraPress.png" \
    "public.app-category.developer-tools" \
    ""
package_if_built "UltraPress" build_cli_tool "UltraPress"

# ── What was packaged ───────────────────────────────────────────────────────

if [ "${#SKIPPED_APPS[@]}" -gt 0 ]; then
    echo "Not built, so not packaged: ${SKIPPED_APPS[*]}"
fi
# The bundles are in the suite folder, not directly in $OUTPUT_DIR.
if ! compgen -G "$SUITE_DIR/*.app" >/dev/null; then
    echo "Error: no app bundle was produced - is $BUILD_DIR the right build directory?" >&2
    exit 1
fi

# A new app goes above this line, through build_app_bundle - never with its
# own Frameworks/ (verify_suite rejects that). See "Suite layout".
finish_suite

# UltraCanvasStart on its own is cut out of the finished suite, after it,
# and so is each app for UltraStore (--store-app).
if $START_APP; then
    rm -rf "$START_OUTPUT_DIR"
    build_standalone_app "UltraCanvasStart" "$START_OUTPUT_DIR" "${STANDALONE_MEDIA[@]}"
    STANDALONE_APP="$LAST_STANDALONE_APP"
fi
if [ "${#STORE_APPS[@]}" -gt 0 ]; then
    rm -rf "$STORE_OUTPUT_DIR"
    STANDALONE_COMPANIONS="$(sed -e 's/#.*//' "$SCRIPT_DIR/scripts/companion_programs.txt" | awk 'NF { print $1 }')"
    for store_app in "${STORE_APPS[@]}"; do
        build_standalone_app "$store_app" "$STORE_OUTPUT_DIR" "${STORE_MEDIA[@]}"
        STORE_BUNDLES+=("$LAST_STANDALONE_APP")
    done
    STANDALONE_COMPANIONS=""
fi
# And each app for the Mac App Store (--mas-app), with the same companions.
if [ "${#MAS_APPS[@]}" -gt 0 ]; then
    rm -rf "$MAS_OUTPUT_DIR"
    STANDALONE_COMPANIONS="$(sed -e 's/#.*//' "$SCRIPT_DIR/scripts/companion_programs.txt" | awk 'NF { print $1 }')"
    for mas_app in "${MAS_APPS[@]}"; do
        build_mas_app "$mas_app"
    done
    STANDALONE_COMPANIONS=""
fi

# ── DMG creation ────────────────────────────────────────────────────────────

# create_dmg ITEM DIR NAME VOLNAME [TITLE] - the disk image DIR/NAME holding
# ITEM (the suite folder, or an app on its own) beside an Applications link,
# signed and notarized like what is inside it. TITLE names the product in the
# read-me of an unsigned image (default: UltraCanvas and its version).
create_dmg() {
    local item="$1" out_dir="$2" dmg_name="$3" volname="$4"
    local title="${5:-UltraCanvas $VERSION}"
    local staging="$out_dir/.dmg_staging"
    local base
    base="$(basename "$item")"
    echo "── Creating $dmg_name ──"

    rm -rf "$staging"
    mkdir -p "$staging"

    # The suite folder as one item: dragging it to Applications installs the
    # apps together with the Frameworks/ they share. An app on its own is
    # one item as well.
    cp -R "$item" "$staging/"

    # Add Applications symlink for drag-and-drop install
    ln -s /Applications "$staging/Applications"

    # Beside the item, the first thing seen on opening the image: why macOS
    # calls the apps damaged, and the command that lets them run.
    if ! $DO_SIGN; then
        local what="the apps" copy_step open_step
        if [ "$base" = "$SUITE_NAME" ]; then
            copy_step="1. Copy the whole $SUITE_NAME folder to Applications. The apps share the
   Frameworks folder inside it and do not start when moved out on their own."
            open_step="3. Open the apps from /Applications/$SUITE_NAME."
        else
            what="the app"
            copy_step="1. Copy $base to Applications."
            open_step="3. Open $base from Applications."
        fi
        cat > "$staging/Unsigned build - read me.txt" <<README
$title (${PKG_ARCH}) - unsigned build

This disk image comes from a pull request or a manual build. Its apps are
signed ad hoc, not with the project's Developer ID, and Apple has not
notarized them. Only the builds made on main are signed and notarized.

So macOS refuses to open $what once a browser has downloaded the image.
On a Mac with Apple silicon it says:

    "UltraFiler.app" is damaged and can't be opened.
    You should move it to the Trash.

Nothing is damaged: that is how macOS refuses a downloaded app that no
registered developer has signed. To run $what anyway:

$copy_step

2. In Terminal, remove the download quarantine from the copy:

       xattr -dr com.apple.quarantine /Applications/$base

$open_step

For a signed and notarized build, download the macOS artifact of a build run
on main: its name does not end in "-unsigned".
README
    fi

    # Create the compressed DMG. ULMO (LZMA) is the tightest format hdiutil
    # has: measured on CI on 2026-10-02 (arm64), ULFO (LZFSE) came to 523 MB
    # against 503 MB for the zip of the same .app folders, so only LZMA beats
    # that. It needs macOS 10.15 to open, below any macOS the apps inside
    # run on (check_min_macos). hdiutil on CI runners now and then fails
    # with "Resource busy" while the system indexes the staging folder, so it
    # gets three tries.
    local dmg_try=1
    until hdiutil create \
            -volname "$volname" \
            -srcfolder "$staging" \
            -ov -format ULMO \
            "$out_dir/$dmg_name"; do
        if [ "$dmg_try" -ge 3 ]; then
            echo "  ERROR: hdiutil create failed $dmg_try times"
            exit 1
        fi
        dmg_try=$((dmg_try + 1))
        echo "  hdiutil create failed - retrying ($dmg_try/3) in 10 s"
        sleep 10
    done

    rm -rf "$staging"

    # The image is what a user downloads and opens, so it carries the same
    # Developer ID signature as the apps inside it and, on a notarized run, its
    # own stapled ticket - Gatekeeper then checks it once, offline, on open.
    # An ad-hoc signature on the image would tell Gatekeeper nothing, so an
    # unsigned build's image stays unsigned.
    if $DO_SIGN; then
        echo "  Signing DMG..."
        codesign_timestamped "$out_dir/$dmg_name"
        codesign --verify --verbose=2 "$out_dir/$dmg_name"
    fi
    if $NOTARIZE; then
        notarize_bundle "$out_dir/$dmg_name"
    fi

    echo "  DMG created: $out_dir/$dmg_name ($(du -sh "$out_dir/$dmg_name" | cut -f1))"
    echo ""
}

if $CREATE_DMG; then
    # An ad-hoc build says so in its file and volume name: Gatekeeper refuses
    # it once downloaded, and it must not pass for the notarized release of
    # the same version (see "Unsigned builds" above sign_code).
    DMG_SUFFIX=""
    DMG_VOLNAME="UltraCanvas $VERSION"
    if ! $DO_SIGN; then
        DMG_SUFFIX="-unsigned"
        DMG_VOLNAME="UltraCanvas $VERSION (unsigned)"
    fi
    create_dmg "$SUITE_DIR" "$OUTPUT_DIR" \
        "UltraCanvas-MacOS-${VERSION}-${PKG_ARCH}${DMG_SUFFIX}.dmg" "$DMG_VOLNAME"
    # UltraCanvasStart on its own: named like the SDK archives, after the
    # framework version, in its own folder (the suite's artifact upload
    # takes every image in $OUTPUT_DIR).
    if $START_APP; then
        create_dmg "$STANDALONE_APP" "$START_OUTPUT_DIR" \
            "UltraCanvasStart-MacOS-${VERSION}-${PKG_ARCH}${DMG_SUFFIX}.dmg" \
            "UltraCanvasStart $VERSION${DMG_SUFFIX:+ (unsigned)}"
    fi
    # Each app cut out for UltraStore (--store-app) gets an image of its own
    # too: the macOS download of that one application, as UltraMail's
    # installer is on Windows (scripts/package-store-app.sh --installer). It
    # carries the bundle the store archive zips, beside it in --store-dir,
    # and is named after the app's own version, as that installer and the
    # store archive are.
    for store_bundle in "${STORE_BUNDLES[@]}"; do
        store_app="$(basename "$store_bundle" .app)"
        store_version="$(app_own_version "$store_app")"
        create_dmg "$store_bundle" "$STORE_OUTPUT_DIR" \
            "${store_app}-MacOS-${store_version}-${PKG_ARCH}${DMG_SUFFIX}.dmg" \
            "$store_app $store_version${DMG_SUFFIX:+ (unsigned)}" \
            "$store_app $store_version"
    done
fi

# ── Summary ──────────────────────────────────────────────────────────────────

echo "=== Packaging complete ==="
echo "  Output: $OUTPUT_DIR/"
ls -1 "$OUTPUT_DIR/" | while read -r item; do
    if [ -d "$OUTPUT_DIR/$item" ]; then
        echo "    $item/ ($(du -sh "$OUTPUT_DIR/$item" | cut -f1))"
    else
        echo "    $item ($(du -sh "$OUTPUT_DIR/$item" | cut -f1))"
    fi
done

# Size breakdown: each app on its own (executable, plug-ins, resources) and
# the shared Frameworks/ they all use, which is where the bulk of the download
# is, with the oldest macOS each one runs on (check_min_macos). Written to the
# job summary too when run in GitHub Actions, so a change to what the apps
# link - or to the macOS they need - shows up on the run page.
echo ""
echo "  Suite contents:"
SIZE_TABLE="| Item | Size | dylibs | Needs macOS |"$'\n'"|---|---:|---:|---:|"
for item in "$SUITE_DIR"/*.app "$SUITE_DIR/ultramsg"; do
    [ -d "$item" ] || continue
    total=$(du -sh "$item" | cut -f1)
    min_macos=$(awk -v n="$(basename "$item")" '$1 == n {print $2}' "$MIN_MACOS_LOG")
    echo "    $(basename "$item"): $total, needs macOS ${min_macos:-?}"
    SIZE_TABLE+=$'\n'"| $(basename "$item") | $total | | ${min_macos:-?} |"
done
fw_size=$(du -sh "$SHARED_FW" | cut -f1)
fw_count=$(find "$SHARED_FW" -name '*.dylib' | wc -l | tr -d ' ')
fw_min_macos=$(awk '$1 == "Frameworks/" {print $2}' "$MIN_MACOS_LOG")
echo "    Frameworks/ (shared by ${#BUILT_APPS[@]} apps): $fw_size in $fw_count dylibs, needs macOS ${fw_min_macos:-?}"
SIZE_TABLE+=$'\n'"| Frameworks/ (shared by ${#BUILT_APPS[@]} apps) | $fw_size | $fw_count | ${fw_min_macos:-?} |"
# The core on its own: the one copy of the framework every app loads.
for core in "$SHARED_FW"/libUltraCanvas.*.dylib; do
    [ -f "$core" ] || continue
    echo "    of which $(basename "$core"): $(du -sh "$core" | cut -f1)"
    SIZE_TABLE+=$'\n'"| &nbsp;&nbsp;of which $(basename "$core") | $(du -sh "$core" | cut -f1) | | |"
done
SIZE_TABLE+=$'\n'"| **$SUITE_NAME/** (unpacked) | $(du -sh "$SUITE_DIR" | cut -f1) | | |"
for dmg in "$OUTPUT_DIR"/*.dmg; do
    [ -f "$dmg" ] || continue
    SIZE_TABLE+=$'\n'"| **$(basename "$dmg")** (download) | $(du -sh "$dmg" | cut -f1) | | |"
done
if [ -n "$STANDALONE_APP" ]; then
    echo "  UltraCanvasStart on its own ($START_OUTPUT_DIR/):"
    sa_min=$(awk '$1 == "UltraCanvasStart" && $2 == "(on" {print $NF}' "$MIN_MACOS_LOG")
    sa_fw=$(find "$STANDALONE_APP/Contents/Frameworks" -name '*.dylib' | wc -l | tr -d ' ')
    echo "    $(basename "$STANDALONE_APP"): $(du -sh "$STANDALONE_APP" | cut -f1) with $sa_fw dylibs of its own, needs macOS ${sa_min:-?}"
    SIZE_TABLE+=$'\n'"| **$(basename "$STANDALONE_APP")** on its own (unpacked) | $(du -sh "$STANDALONE_APP" | cut -f1) | $sa_fw | ${sa_min:-?} |"
    for dmg in "$START_OUTPUT_DIR"/*.dmg; do
        [ -f "$dmg" ] || continue
        echo "    $(basename "$dmg"): $(du -sh "$dmg" | cut -f1)"
        SIZE_TABLE+=$'\n'"| **$(basename "$dmg")** (download) | $(du -sh "$dmg" | cut -f1) | | |"
    done
fi
if [ "${#STORE_BUNDLES[@]}" -gt 0 ]; then
    for dmg in "$STORE_OUTPUT_DIR"/*.dmg; do
        [ -f "$dmg" ] || continue
        echo "  $(basename "$dmg"): $(du -sh "$dmg" | cut -f1) ($STORE_OUTPUT_DIR/)"
        SIZE_TABLE+=$'\n'"| **$(basename "$dmg")** on its own (download) | $(du -sh "$dmg" | cut -f1) | | |"
    done
fi
for mas_pkg in "${MAS_PACKAGES[@]}"; do
    echo "  $(basename "$mas_pkg"): $(du -sh "$mas_pkg" | cut -f1) ($MAS_OUTPUT_DIR/, for the Mac App Store)"
    SIZE_TABLE+=$'\n'"| **$(basename "$mas_pkg")** (Mac App Store) | $(du -sh "$mas_pkg" | cut -f1) | | |"
done
rm -f "$MIN_MACOS_LOG"
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
    {
        echo "### macOS suite sizes (${PKG_ARCH})"
        echo ""
        echo "$SIZE_TABLE"
    } >> "$GITHUB_STEP_SUMMARY"
fi

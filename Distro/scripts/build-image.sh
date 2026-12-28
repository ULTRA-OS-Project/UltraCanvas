#!/bin/bash
# Builds the installer image of ULTRA OS for PCs: a hybrid ISO that starts
# from a USB stick or a DVD, with UEFI (Secure Boot too) and with BIOS, tries
# ULTRA OS and installs it.
#
#   sudo Distro/scripts/build-image.sh [options]
#
#   --packages <folder>   the .deb files of build-packages.sh
#                         (default: dist/distro/packages)
#   --output <folder>     where the image goes (default: dist/distro/image)
#   --work <folder>       where it is built (default: dist/distro/image-build)
#   --mirror <address>    the Debian mirror (default: http://deb.debian.org/debian)
#   --security-mirror <address>
#                         (default: http://security.debian.org/debian-security)
#   --fast                quick compression: for a test, the image is larger
#
# Needs root (it builds in a chroot), Debian 13 with live-build, and some
# 25 GB in the work folder. Distro/image/ holds what the image is made of.
set -euo pipefail
# shellcheck source=Distro/scripts/distro-common.sh
. "$(dirname "$0")/distro-common.sh"

packages="$source_root/dist/distro/packages"
output="$source_root/dist/distro/image"
work="$source_root/dist/distro/image-build"
mirror=http://deb.debian.org/debian
security_mirror=http://security.debian.org/debian-security
compression=xz
while [ $# -gt 0 ]; do
    case "$1" in
        --packages) packages=$2; shift 2 ;;
        --output) output=$2; shift 2 ;;
        --work) work=$2; shift 2 ;;
        --mirror) mirror=$2; shift 2 ;;
        --security-mirror) security_mirror=$2; shift 2 ;;
        --fast) compression=zstd; shift ;;
        -h|--help) sed -n '2,20s/^# \{0,1\}//p' "$0"; exit 0 ;;
        *) fail "unknown argument: $1" ;;
    esac
done

need_debian
need_tools lb debootstrap xorriso mksquashfs python3
[ "$(id -u)" = 0 ] || fail "has to run as root: it builds in a chroot"
for package in ultraos-desktop ultraos-hw-pc ultraos-installer ultradesktop; do
    compgen -G "$packages/${package}_*.deb" >/dev/null ||
        fail "$package is not in $packages (build-packages.sh makes the packages)"
done

mkdir -p "$output" "$work"
output=$(cd "$output" && pwd)
packages=$(cd "$packages" && pwd)
cd "$work"
# What an earlier run left; the downloaded packages (cache/) stay.
if [ -d .build ]; then lb clean; fi
rm -rf config auto local

name="ultraos-$ULTRAOS_VERSION"
log "live-build configuration ($name, $DEBIAN_CODENAME with backports)"
# The live user's name is what live-config gives it; "ultraos.install" is
# read by the installer's package (Distro/packages/ultraos/installer/live).
lb config noauto \
    --mode debian \
    --distribution "$DEBIAN_CODENAME" \
    --archive-areas "main non-free-firmware" \
    --mirror-bootstrap "$mirror" --mirror-chroot "$mirror" --mirror-binary "http://deb.debian.org/debian" \
    --mirror-chroot-security "$security_mirror" \
    --mirror-binary-security "http://security.debian.org/debian-security" \
    --security true --updates true --backports true \
    --architectures amd64 --linux-flavours amd64 \
    --linux-packages "linux-image" \
    --binary-images iso-hybrid \
    --bootloaders "grub-pc,grub-efi" --uefi-secure-boot enable \
    --bootappend-live "boot=live components quiet splash hostname=ultraos username=live user-fullname=ULTRA-OS" \
    --debian-installer none --memtest none \
    --apt-recommends true --firmware-chroot false --firmware-binary false \
    --initramfs live-boot --initsystem systemd \
    --checksums sha256 --zsync false --source false \
    --chroot-squashfs-compression-type "$compression" \
    --iso-application "ULTRA OS" --iso-publisher "ULTRA OS; https://ultraos.eu" \
    --iso-preparer "UltraCanvas/Distro" --iso-volume "ULTRA OS $ULTRAOS_VERSION" \
    --image-name "$name"

cp -a "$distro_root/image/config/." config/
# The boot menu's picture, from the project's artwork as the packages' own.
artwork=$(mktemp -d)
trap 'rm -rf "$artwork"' EXIT
mkdir -p "$artwork/in/wallpapers"
cp "$source_root/media/images/ultraos/UOS-E.png" "$artwork/in/logo.png"
cp "$source_root/media/icons/desktop/ultraos-logo-dark.png" "$artwork/in/emblem.png"
cp "$source_root/media/images/desktop/ULTRA OS A.jpg" "$artwork/in/wallpapers/a.jpg"
python3 "$distro_root/packages/ultraos/branding/make-artwork.py" "$artwork/in" "$artwork/out"

# Our own packages: live-build installs what lies here. The developers' tools
# are not for everyone's computer; the repository has them.
mkdir -p config/packages.chroot
for package in "$packages"/*.deb; do
    case "$(basename "$package")" in
        ultraos-apps-dev_*|*_arm64.deb) ;;
        *) cp "$package" config/packages.chroot/ ;;
    esac
done
# The kernel, the firmware and the compositor from the backports while the
# image is built, too: the same rule the installed system has.
cp "$distro_root/packages/ultraos/base/ultraos-backports.pref" config/archives/ultraos-backports.pref.chroot

log "building; the log is $work/build.log"
if ! lb build > build.log 2>&1; then
    tail -n 40 build.log >&2
    fail "live-build failed, see $work/build.log"
fi

image=$(find . -maxdepth 1 -name "$name*.iso" | head -n 1)
[ -n "$image" ] || fail "live-build ended without an image, see $work/build.log"
cp "$image" "$output/$name-amd64.iso"
(cd "$output" && sha256sum "$name-amd64.iso" > "$name-amd64.iso.sha256")
find . -maxdepth 1 -name '*.packages' -exec cp {} "$output/$name-amd64.packages" \;
log "$output/$name-amd64.iso ($(du -h "$output/$name-amd64.iso" | cut -f1))"

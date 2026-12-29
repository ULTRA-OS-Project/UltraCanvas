#!/bin/bash
# One part of .github/workflows/distro.yml, in a bare Debian 13:
#
#   Distro/scripts/ci-job.sh <part>
#
#   system      the packages that hold configuration, and the repository's test
#   suite       the packages of UltraCanvas and the programs
#               (with ccache in .ccache)
#   session     the session's test, without a screen; pictures in pictures/
#   image       the installer image (its working folder is removed)
#   boot <firmware> <entry>
#               starts that image in a virtual machine (boot-test.py);
#               pictures in pictures/<firmware>
#
# The packages are read from and written to dist/distro/packages, the image is
# in dist/distro/image. Needs Docker: the image of Debian comes from the first
# registry that has it (scripts/ci-pull-image.sh), with this source tree as
# /work, and the script goes on there. On a Debian that is bare already:
# "ci-job.sh --inside <part>", as root - it installs what the part needs.
set -euo pipefail
cd "$(dirname "$0")/../.."

usage() { sed -n '2,20s/^# \{0,1\}//p' "$0"; }

if [ "${1:-}" != --inside ]; then
    case "${1:-}" in
        # live-build mounts, and the virtual machine wants /dev/kvm.
        image|boot) options=(--privileged) ;;
        system|suite|session) options=() ;;
        *) usage >&2; exit 2 ;;
    esac
    debian=ultraos-ci-debian:trixie
    if ! docker image inspect "$debian" >/dev/null 2>&1; then
        scripts/ci-pull-image.sh --as "$debian" \
            mcr.microsoft.com/mirror/docker/library/debian:trixie \
            public.ecr.aws/docker/library/debian:trixie \
            debian:trixie
    fi
    exec docker run --rm "${options[@]}" -e CI=true -e GITHUB_ACTIONS="${GITHUB_ACTIONS:-}" \
        -v "$PWD":/work -w /work "$debian" bash Distro/scripts/ci-job.sh --inside "$@"
fi
shift

install() { scripts/ci-apt.sh install --no-install-recommends "$@"; }

export DEBIAN_FRONTEND=noninteractive
scripts/ci-apt.sh update
case "${1:-}" in
    system|suite|image)
        # The packages' version is made of the commit, and the source tree
        # belongs to the runner's user, its submodules too.
        install ca-certificates git
        git config --global --add safe.directory '*'
        ;;
esac

case "${1:-}" in
    system)
        install devscripts equivs gnupg python3-pil reprepro
        Distro/scripts/build-packages.sh --install-build-deps ultraos
        Distro/tests/repository-test.sh dist/distro/packages
        ;;
    suite)
        install ccache devscripts equivs python3-pil
        export CCACHE_DIR="$PWD/.ccache" CCACHE_MAXSIZE=1G
        Distro/scripts/build-packages.sh --install-build-deps ultracanvas
        ccache -s
        ;;
    session)
        # Not the installer, which is for the live medium, nor what makes a
        # computer start.
        packages=()
        for package in dist/distro/packages/*.deb; do
            case "$(basename "$package")" in
                ultraos-installer_*|ultraos-hw-pc_*) ;;
                *) packages+=("./$package") ;;
            esac
        done
        # With what the packages recommend, as on a computer.
        scripts/ci-apt.sh install "${packages[@]}" dbus-daemon grim procps python3-pil wtype
        Distro/tests/session-test.sh --pictures pictures
        ;;
    image)
        install apt-utils debootstrap live-build python3-pil squashfs-tools xorriso
        Distro/scripts/build-image.sh
        # The runner's disk has to hold the virtual machine next.
        rm -rf dist/distro/image-build
        ;;
    boot)
        install ovmf procps python3-pil qemu-system-x86 qemu-utils
        images=(dist/distro/image/*.iso)
        Distro/tests/boot-test.py --firmware "${2:?the firmware}" --entry "${3:?try or install}" \
            --pictures "pictures/$2" "${images[0]}"
        ;;
    *)
        usage >&2
        exit 2
        ;;
esac

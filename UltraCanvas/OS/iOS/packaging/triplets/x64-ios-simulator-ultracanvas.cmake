# The libraries UltraCanvas links on iOS, for the iOS simulator on an Intel
# Mac (the iphonesimulator SDK, x86_64) - which is also what a macOS virtual
# machine on a PC is: its simulator runs x86_64 apps only, and refuses the
# arm64 simulator build. The arm64 simulator triplet with the other
# architecture; keep the two in step.
# Built by scripts/ios-bootstrap-sysroot.sh simulator-x86_64
# (iOSPortInvestigation.md 4.1).
#
# Static: an iOS app may load a dynamic library only from a signed framework
# in its own bundle, and there is one process to share the libraries with, so
# static archives linked into the app are both simpler and smaller. Release
# only, as on macOS.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_BUILD_TYPE release)

set(VCPKG_CMAKE_SYSTEM_NAME iOS)
set(VCPKG_OSX_ARCHITECTURES x86_64)
# The oldest iOS the apps would run on: a placeholder until packaging decides
# (iOSPortInvestigation.md 4.1). Keep the triplets in step.
set(VCPKG_OSX_DEPLOYMENT_TARGET 16.0)
# The simulator SDK (LC_BUILD_VERSION platform 7 in every object).
set(VCPKG_OSX_SYSROOT iphonesimulator)

# Meson must not run the test programs it builds for iOS on the Mac
# (ios-meson-cross.txt says why).
set(VCPKG_MESON_CROSS_FILE "${CMAKE_CURRENT_LIST_DIR}/ios-meson-cross.txt")

# The static libintl (gettext) reads the user's languages through
# CoreFoundation, and vcpkg adds the framework to its link for macOS only:
# glib's tools failed to link with undefined _CFLocaleCopyPreferredLanguages
# and friends. Every link of every port gets it here, as one linker word:
# libtool drops a bare "-framework CoreFoundation" pair from its links (it did
# for libcroco's csslint), and passes -Wl,... through.
set(VCPKG_LINKER_FLAGS "-Wl,-framework,CoreFoundation")

# libcroco's configure insists on GNU ld's -Bsymbolic, which Apple's linker
# lacks; vcpkg turns it off for macOS only ("-Bsymbolic requested but not
# supported by ld"). PORT is set while vcpkg reads a triplet for a port.
if(PORT STREQUAL "libcroco")
    set(VCPKG_MAKE_CONFIGURE_OPTIONS "--disable-Bsymbolic")
endif()

# libtiff builds Apple frameworks by default on iOS (its tiff-framework
# option), and a static tiff.framework is not what pkg-config's -ltiff finds:
# gdk-pixbuf's tools failed with "library 'tiff' not found". A plain
# libtiff.a, like every other library here.
if(PORT STREQUAL "tiff")
    set(VCPKG_CMAKE_CONFIGURE_OPTIONS "-Dtiff-framework=OFF")
endif()

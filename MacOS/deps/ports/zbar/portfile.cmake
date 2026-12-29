# zbar is not in vcpkg. Only libzbar is built: the QR decoder behind
# UltraCanvas's zbar support. No video capture, no zbarcam/zbarimg front ends,
# no language bindings. The Android and iOS sysroots take this port too
# (UltraCanvas/OS/Android/packaging, UltraCanvas/OS/iOS/packaging).
#
# From git at the release's commit (the release tarball's host is not reachable
# from every build machine), so autoreconf generates configure.
vcpkg_from_git(
    OUT_SOURCE_PATH SOURCE_PATH
    URL https://github.com/mchehab/zbar
    REF bb05ec54eec57f8397cb13fb9161372a281a1219 # 0.23.93
    PATCHES
        # Upstream pull request 299 (commit 3fa414aa), which Homebrew applies
        # too: the image scanner's pointer arithmetic wraps around, undefined
        # behaviour that recent Clang turns into a crash on any image taller
        # than one pixel - i.e. on every QR code the apps decode.
        fix-pointer-wraparound-ub.patch
)

# libzbar's QR text decoding calls iconv(), which on macOS is in libiconv,
# not libc. autoreconf brings in gettext's iconv.m4, whose "working iconv"
# test fails on macOS 14.4 and later: Apple's iconv transliterates a character
# the target encoding lacks instead of reporting it. The macro then drops
# -liconv from LTLIBICONV, but zbar calls iconv() regardless, so libzbar fails
# to link ("Undefined symbols: _iconv"). The bug cannot affect zbar, which
# only converts to UTF-8 - every character has one - so accept the system's
# iconv, as Homebrew's zbar does.
set(options "")
if(VCPKG_TARGET_IS_OSX OR VCPKG_TARGET_IS_IOS)
    list(APPEND options am_cv_func_iconv_works=yes)
endif()

# Android's C library holds the pthread functions itself; there is no
# libpthread, which configure insists on linking. zbar uses threads for its
# camera window, not built here, and to lock its reference counts, which
# matters only when one image is used from several threads at once: the
# framework gives each scan its own scanner and image.
if(VCPKG_TARGET_IS_ANDROID)
    list(APPEND options --disable-pthread)
endif()

vcpkg_make_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    AUTORECONF
    OPTIONS
        ${options}
        --disable-video
        --disable-doc
        --disable-nls
        --without-python
        --without-qt
        --without-qt6
        --without-gtk
        --without-x
        --without-xshm
        --without-xv
        --without-imagemagick
        --without-graphicsmagick
        --without-java
        --without-dbus
        --without-jpeg
        --without-gir
        --without-npapi
)

vcpkg_make_install()

# The iOS sysroot has GNU libiconv (glib's), whose header renames iconv():
# what links the static libzbar.a needs that library, and zbar's .pc file does
# not say so. Android's C library has iconv() itself (API 28), and vcpkg
# installs no libiconv there.
if(VCPKG_TARGET_IS_IOS)
    foreach(pc IN ITEMS "${CURRENT_PACKAGES_DIR}/lib/pkgconfig/zbar.pc"
                        "${CURRENT_PACKAGES_DIR}/debug/lib/pkgconfig/zbar.pc")
        if(EXISTS "${pc}")
            file(APPEND "${pc}" "Libs.private: -liconv\n")
        endif()
    endforeach()
endif()
vcpkg_fixup_pkgconfig()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/share" "${CURRENT_PACKAGES_DIR}/share/doc" "${CURRENT_PACKAGES_DIR}/bin")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.md")

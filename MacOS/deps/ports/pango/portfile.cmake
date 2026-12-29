# vcpkg's pango port (1.58.0, at the commit scripts/macos-deps.sh pins) with
# one addition: Objective-C among the languages of the meson build on macOS.
#
# pango's meson.build adds 'objc' on Darwin (for its CoreText backend). In a
# native build meson finds the compiler itself; in a cross build - the x86_64
# libraries on an Apple silicon Mac, which is how CI builds the Intel suite -
# it takes compilers only from the cross file vcpkg writes, and vcpkg writes
# only the languages a port names:
#   meson.build:348:2: ERROR: 'objc' compiler binary not defined in cross
#   file [binaries] section
# Naming it makes vcpkg write the compiler and its flags (the architecture,
# the deployment target) for both kinds of build. Drop this overlay when
# vcpkg's port names the language itself.
string(REGEX MATCH "^([0-9]*[.][0-9]*)" VERSION_MAJOR_MINOR "${VERSION}")
vcpkg_download_distfile(SOURCE_ARCHIVE
    URLS
        "https://download.gnome.org/sources/pango/${VERSION_MAJOR_MINOR}/pango-${VERSION}.tar.xz"
        "https://www.mirrorservice.org/sites/ftp.gnome.org/pub/GNOME/sources/${PORT}/${VERSION_MAJOR_MINOR}/${PORT}-${VERSION}.tar.xz"
    FILENAME "pango-${VERSION}.tar.xz"
    SHA512 5edf537653eee47aba5de53faac8d3906894069902fc4b301fc99daff5da3f35037ca14d75e21769ef0abcafb12a031e3ea8c02cafe967b678c11977f612485f
)
vcpkg_extract_source_archive(SOURCE_PATH
    ARCHIVE "${SOURCE_ARCHIVE}"
    PATCHES
        relax-gi-requirement.diff
)

if("introspection" IN_LIST FEATURES)
    list(APPEND OPTIONS_RELEASE -Dintrospection=enabled)
    vcpkg_get_gobject_introspection_programs(PYTHON3 GIR_COMPILER GIR_SCANNER)
else()
    list(APPEND OPTIONS_RELEASE -Dintrospection=disabled)
endif()

set(PANGO_LANGUAGES C CXX)
if(VCPKG_TARGET_IS_OSX)
    list(APPEND PANGO_LANGUAGES OBJC)
endif()

vcpkg_configure_meson(
    SOURCE_PATH "${SOURCE_PATH}"
    LANGUAGES ${PANGO_LANGUAGES}
    OPTIONS
        -Ddocumentation=false
        -Dman-pages=false
        -Dbuild-testsuite=false
        -Dbuild-examples=false
        -Dfontconfig=enabled # Build with FontConfig support.
        -Dsysprof=disabled # include tracing support for sysprof
        -Dlibthai=disabled # Build with libthai support
        -Dcairo=enabled # Build with cairo support
        -Dxft=disabled # Build with xft support
        -Dfreetype=enabled # Build with freetype support
        ${OPTIONS}
    OPTIONS_RELEASE
        ${OPTIONS_RELEASE}
    OPTIONS_DEBUG
        -Dintrospection=disabled
    ADDITIONAL_BINARIES
        "glib-genmarshal='${CURRENT_HOST_INSTALLED_DIR}/tools/glib/glib-genmarshal'"
        "glib-mkenums='${CURRENT_HOST_INSTALLED_DIR}/tools/glib/glib-mkenums'"
        "g-ir-compiler='${GIR_COMPILER}'"
        "g-ir-scanner='${GIR_SCANNER}'"
)

vcpkg_install_meson(ADD_BIN_TO_PATH)
vcpkg_fixup_pkgconfig()
vcpkg_copy_pdbs()

vcpkg_copy_tools(TOOL_NAMES pango-view pango-list pango-segmentation AUTO_CLEAN)

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/COPYING")

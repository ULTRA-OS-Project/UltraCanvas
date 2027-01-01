# cmake/UltraCanvasVersion.cmake
# Single source of truth for version numbers: the first line of each CHANGELOG.
#
# The packaging scripts (build-demoapp-appimage.sh, package-win.sh,
# package-macos.sh) already parse the changelog directly, which is why the
# version in a built artefact's file name is always right. Everything compiled
# *into* the binaries used to carry a hand-maintained copy of the same number,
# refreshed only when someone remembered to run set-version.sh — so the demo
# app's info window drifted (it showed 0.3.21 against a 0.3.31 changelog).
#
# Including this module makes CMake read the same first changelog line the
# packaging scripts read, so the displayed version cannot disagree with the
# file name of the build it came from.
#
# Sets, in the including scope:
#   ULTRACANVAS_VERSION        e.g. "0.3.31"   (Docs/UltraCanvas/CHANGELOG.md)
#   ULTRACANVAS_VERSION_DATE   e.g. "2026-09-03"
#   ULTRACANVAS_VERSION_DOT4   e.g. "0.3.31.0"
#   ULTRACANVAS_VERSION_COMMA4 e.g. "0,3,31,0"
#   ULTRATEXTER_VERSION        e.g. "1.40"     (Docs/Texter/CHANGELOG.md)
#   ULTRATEXTER_VERSION_DOT4   e.g. "1.40.0.0"
#   ULTRATEXTER_VERSION_COMMA4 e.g. "1,40,0,0"
#   ULTRACLEANER_VERSION        e.g. "0.50"    (Docs/UltraCleaner/CHANGELOG.md)
#   ULTRACLEANER_VERSION_DOT4   e.g. "0.50.0.0"
#   ULTRACLEANER_VERSION_COMMA4 e.g. "0,50,0,0"
#   ULTRACANVASSTART_VERSION    e.g. "0.1.0"   (Docs/UltraCanvasStart/CHANGELOG.md)
#   ULTRASTORE_VERSION          e.g. "0.1.0"   (Docs/UltraStore/CHANGELOG.md)
#   ULTRASTOREADMIN_VERSION     e.g. "0.1.0"   (Docs/UltraStoreAdmin/CHANGELOG.md)
#
# and one <APP>_VERSION triple per application that keeps its own changelog:
#
#   ANCHORPOINT_VERSION        (Docs/AnchorPoint/CHANGELOG.md)
#   EMAILCLEANER_VERSION       (Docs/EmailCleaner/CHANGELOG.md)
#   ULTRAAI_VERSION            (Docs/UltraAI/CHANGELOG.md)
#   ULTRAAUTHENTICATOR_VERSION (Docs/UltraAuthenticator/CHANGELOG.md)
#   ULTRAFILER_VERSION         (Docs/UltraFiler/CHANGELOG.md)
#   ULTRAMAIL_VERSION          (Docs/UltraMail/CHANGELOG.md)
#   ULTRASOCIAL_VERSION        (Docs/UltraSocial/CHANGELOG.md)
#   ULTRAVIEWER_VERSION        (Docs/UltraViewer/CHANGELOG.md)
#   ULTRAVIDEO_VERSION         (Docs/UltraVideo/CHANGELOG.md)
#   ULTRAPAINT_VERSION         (Docs/UltraPaint/CHANGELOG.md)
#   ARTCREATOR_VERSION         (Docs/ArtCreator/CHANGELOG.md)
#   UOSSETTINGS_VERSION        (Docs/UOSSettings/CHANGELOG.md)
#   UOSLOCALISATION_VERSION    (Docs/UOSLocalisation/CHANGELOG.md)
#   ULTRAOFFICE_VERSION        (Docs/UltraOffice/CHANGELOG.md)
#   ULTRAWIN_VERSION           (Docs/Modules/UltraWin/CHANGELOG.md)
#   ULTRAOSDISTRO_VERSION      (Docs/UltraOSDistro/CHANGELOG.md)
#
# Each of those also gets _VERSION_DATE (the date on the same changelog line —
# when that release shipped, not when the build ran) and _DOT4 / _COMMA4
# variants. An application with its own
# changelog versions itself: it does not move when the framework releases, and
# a change to it is described in its own file. 
#
# DemoApp is deliberately NOT in this list. It is the framework's own showcase:
# it ships in the suite's packages, UltraCanvas-<OS>-<ULTRACANVAS_VERSION>-<arch>
# from the packaging scripts and CI, so it versions with the framework by design, and giving it a second
# number would be exactly the duplication this module exists to prevent.
#
# Expected first line of a changelog: `#### YYYY-MM-DD *x.y.z*`

include_guard(GLOBAL)

get_filename_component(_ULTRACANVAS_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)



# Pad a dotted version to exactly four components and emit the dotted and
# comma-separated forms Windows resource scripts want.
function(_ultracanvas_version_variants VERSION OUT_DOT4 OUT_COMMA4)
    string(REPLACE "." ";" _parts "${VERSION}")
    list(LENGTH _parts _count)
    while(_count LESS 4)
        list(APPEND _parts "0")
        math(EXPR _count "${_count} + 1")
    endwhile()
    list(SUBLIST _parts 0 4 _parts)
    string(REPLACE ";" "." _dot4 "${_parts}")
    string(REPLACE ";" "," _comma4 "${_parts}")
    set(${OUT_DOT4} "${_dot4}" PARENT_SCOPE)
    set(${OUT_COMMA4} "${_comma4}" PARENT_SCOPE)
endfunction()

# Read `#### YYYY-MM-DD *x.y.z*` from the first line of CHANGELOG. The date is
# that release's date and comes out of the same match, so an application that
# shows when its version shipped takes it from here rather than stamping the
# build clock into the binary — two builds of one release then agree.
function(_ultracanvas_version_from_changelog CHANGELOG OUT_VAR OUT_DATE)
    if(NOT EXISTS "${CHANGELOG}")
        message(FATAL_ERROR "UltraCanvas version: changelog not found at ${CHANGELOG}")
    endif()

    file(STRINGS "${CHANGELOG}" _first_line LIMIT_COUNT 1)
    string(REGEX MATCH "^#### ([0-9]+-[0-9]+-[0-9]+) \\*([0-9]+(\\.[0-9]+)*)\\*" _matched "${_first_line}")
    if(NOT _matched)
        message(FATAL_ERROR
            "UltraCanvas version: could not parse a version from the first line of\n"
            "  ${CHANGELOG}\n"
            "  got:      ${_first_line}\n"
            "  expected: '#### YYYY-MM-DD *x.y.z*'")
    endif()

    set(${OUT_VAR} "${CMAKE_MATCH_2}" PARENT_SCOPE)
    set(${OUT_DATE} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

# Declare one product: sets <PREFIX>_CHANGELOG_FILE, _VERSION, _VERSION_DATE,
# _VERSION_DOT4 and _VERSION_COMMA4, and remembers the file so the configure
# step re-runs when it gains an entry. A macro rather than a table of
# "PREFIX;path" rows, because CMake flattens a list element that contains a
# semicolon and the rows would come apart. Adding an application is one line
# below plus its changelog.
macro(_ultracanvas_declare_product PREFIX RELATIVE)
    set(${PREFIX}_CHANGELOG_FILE "${_ULTRACANVAS_REPO_ROOT}/${RELATIVE}")
    _ultracanvas_version_from_changelog("${${PREFIX}_CHANGELOG_FILE}"
        ${PREFIX}_VERSION ${PREFIX}_VERSION_DATE)
    _ultracanvas_version_variants("${${PREFIX}_VERSION}"
        ${PREFIX}_VERSION_DOT4 ${PREFIX}_VERSION_COMMA4)
    list(APPEND _ULTRACANVAS_ALL_CHANGELOGS "${${PREFIX}_CHANGELOG_FILE}")
endmacro()

set(_ULTRACANVAS_ALL_CHANGELOGS "")

# The framework itself, and the products that version with it (DemoApp).
_ultracanvas_declare_product(ULTRACANVAS         "Docs/UltraCanvas/CHANGELOG.md")

# Applications that keep their own changelog and version themselves.
_ultracanvas_declare_product(ULTRATEXTER         "Docs/Texter/CHANGELOG.md")
_ultracanvas_declare_product(ULTRACLEANER        "Docs/UltraCleaner/CHANGELOG.md")
_ultracanvas_declare_product(ULTRACANVASSTART    "Docs/UltraCanvasStart/CHANGELOG.md")
_ultracanvas_declare_product(ULTRASTORE          "Docs/UltraStore/CHANGELOG.md")
_ultracanvas_declare_product(ULTRASTOREADMIN     "Docs/UltraStoreAdmin/CHANGELOG.md")
_ultracanvas_declare_product(UOSSETTINGS         "Docs/UOSSettings/CHANGELOG.md")
_ultracanvas_declare_product(UOSLOCALISATION     "Docs/UOSLocalisation/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAOFFICE         "Docs/UltraOffice/CHANGELOG.md")
_ultracanvas_declare_product(ULTRACLAUDE         "Docs/UltraClaude/CHANGELOG.md")
_ultracanvas_declare_product(CHATCUBE            "Docs/ChatCube/CHANGELOG.md")
_ultracanvas_declare_product(ULTRANETMONITOR     "Docs/UltraNetMonitor/CHANGELOG.md")
_ultracanvas_declare_product(ULTRADBADMIN        "Docs/UltraDBAdmin/CHANGELOG.md")
_ultracanvas_declare_product(DEVICEEXPLORER      "Docs/DeviceExplorer/CHANGELOG.md")
_ultracanvas_declare_product(SMARTHOMECENTER     "Docs/SmartHomeCenter/CHANGELOG.md")
_ultracanvas_declare_product(ULTRADESKTOP        "Docs/UltraDesktop/CHANGELOG.md")
_ultracanvas_declare_product(MOBILEPC            "Docs/MobilePC/CHANGELOG.md")
_ultracanvas_declare_product(ULTRACLIPBOARD      "Docs/UltraClipboard/CHANGELOG.md")
_ultracanvas_declare_product(ULTRANOTIFICATIONS  "Docs/UltraNotifications/CHANGELOG.md")
_ultracanvas_declare_product(ULTRASNIP           "Docs/UltraSnip/CHANGELOG.md")
_ultracanvas_declare_product(ULTRATODO           "Docs/UltraToDo/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAALBUM          "Docs/UltraAlbum/CHANGELOG.md")
_ultracanvas_declare_product(FONTFINDER         "Docs/FontFinder/CHANGELOG.md")
_ultracanvas_declare_product(ULTRACHARMAP        "Docs/UltraCharMap/CHANGELOG.md")
_ultracanvas_declare_product(QRREADER            "Docs/QRreader/CHANGELOG.md")
_ultracanvas_declare_product(ANCHORPOINT         "Docs/AnchorPoint/CHANGELOG.md")
_ultracanvas_declare_product(EMAILCLEANER        "Docs/EmailCleaner/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAAI             "Docs/UltraAI/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAAISERVERADMIN  "Docs/UltraAIServerAdmin/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAAUTHENTICATOR  "Docs/UltraAuthenticator/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAACCOUNT        "Docs/UltraAccount/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAAFFILIATES     "Docs/UltraAffiliates/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAVERIFY         "Docs/UltraVerify/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAFEEDBACK       "Docs/UltraFeedback/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAFEEDBACKADMIN  "Docs/UltraFeedbackAdmin/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAADMINSUPPORT   "Docs/UltraAdminSupport/CHANGELOG.md")
_ultracanvas_declare_product(ULTRANEWSADMIN      "Docs/UltraNewsAdmin/CHANGELOG.md")
_ultracanvas_declare_product(ULTRACLOUDADMIN     "Docs/UltraCloudAdmin/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAPASSWORD       "Docs/UltraPassword/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAFILER          "Docs/UltraFiler/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAFIBU           "Docs/UltraFIBU/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAMAIL           "Docs/UltraMail/CHANGELOG.md")
_ultracanvas_declare_product(ULTRASOCIAL         "Docs/UltraSocial/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAVIEWER         "Docs/UltraViewer/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAVIDEO          "Docs/UltraVideo/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAWEB            "Docs/UltraWeb/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAPRESS          "Docs/UltraPress/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAPAINT          "Docs/UltraPaint/CHANGELOG.md")
_ultracanvas_declare_product(ARTCREATOR         "Docs/ArtCreator/CHANGELOG.md")
_ultracanvas_declare_product(ULTRAWIN            "Docs/Modules/UltraWin/CHANGELOG.md")
# The Linux distribution (Distro/): nothing compiled reads it - its scripts
# take the version from the same first line.
_ultracanvas_declare_product(ULTRAOSDISTRO       "Docs/UltraOSDistro/CHANGELOG.md")

# Re-run the configure step when a changelog gains a new entry, so an
# already-configured build tree picks the new version up instead of baking in
# whatever was current when it was first configured. Honoured by the Makefile
# and Ninja generators on the top-level directory.
if(CMAKE_SOURCE_DIR)
    set(_uc_configure_depends_dir "${CMAKE_SOURCE_DIR}")
else()
    set(_uc_configure_depends_dir "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
set_property(DIRECTORY "${_uc_configure_depends_dir}" APPEND PROPERTY
    CMAKE_CONFIGURE_DEPENDS ${_ULTRACANVAS_ALL_CHANGELOGS})

# The Windows resource scripts and manifests still hold literal version numbers
# (they are compiled by windres/rc.exe from files on disk, not generated), and
# set-version.sh writes them. Warn — on every platform, so a Linux or macOS
# configure catches it too — when they have fallen behind the changelog. Every
# other copy of a version is gone: what a binary displays comes from the
# <PREFIX>_VERSION definitions above, which are read from the changelogs here.
function(_ultracanvas_warn_if_version_stale FILE PATTERN EXPECTED WHAT)
    if(NOT EXISTS "${FILE}")
        return()
    endif()
    file(STRINGS "${FILE}" _hits REGEX "${PATTERN}")
    foreach(_line IN LISTS _hits)
        string(REGEX MATCH "${PATTERN}" _ignored "${_line}")
        if(NOT CMAKE_MATCH_1 STREQUAL "${EXPECTED}")
            message(WARNING
                "${WHAT} is ${CMAKE_MATCH_1} but the changelog says ${EXPECTED}.\n"
                "  ${FILE}\n"
                "  Run ./set-version.sh to refresh the Windows resource files.")
        endif()
    endforeach()
endfunction()

_ultracanvas_warn_if_version_stale(
    "${_ULTRACANVAS_REPO_ROOT}/Apps/Texter/UltraTexter.rc"
    "^ +FILEVERSION +([0-9,]+)" "${ULTRATEXTER_VERSION_COMMA4}"
    "UltraTexter.rc FILEVERSION")
_ultracanvas_warn_if_version_stale(
    "${_ULTRACANVAS_REPO_ROOT}/Apps/Texter/UltraTexter.manifest"
    "^        version=\"([0-9.]+)\"" "${ULTRATEXTER_VERSION_DOT4}"
    "UltraTexter.manifest assembly version")
_ultracanvas_warn_if_version_stale(
    "${_ULTRACANVAS_REPO_ROOT}/Apps/UltraFiler/UltraFiler.rc"
    "^ +FILEVERSION +([0-9,]+)" "${ULTRAFILER_VERSION_COMMA4}"
    "UltraFiler.rc FILEVERSION")
_ultracanvas_warn_if_version_stale(
    "${_ULTRACANVAS_REPO_ROOT}/Apps/UltraFiler/UltraFiler.manifest"
    "^        version=\"([0-9.]+)\"" "${ULTRAFILER_VERSION_DOT4}"
    "UltraFiler.manifest assembly version")

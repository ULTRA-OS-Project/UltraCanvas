# cmake/UltraCanvasLocale.cmake
# The translation catalogues of one application into its bundle.
#
# media/locale/ holds every application's catalogues (about 56 MB); a bundle
# that carries one application (iOS, Android, a store package) needs only the
# standard set, its own set and the base sets its catalogue names in
# "@bases" - scripts/locale_bundle.py decides which, the one rule for every
# packager. A suite installing many applications keeps the whole folder once.
#
#   ultracanvas_bundle_locale(<target> DESTINATION <dir> [APP <set>] [SETS <set>...])
#
# DESTINATION is the locale folder inside the bundle, generator expressions
# allowed ("$<TARGET_BUNDLE_DIR:ChatCube>/share/media/locale"); APP defaults
# to the target's name; SETS adds the sets of programs packaged with it.
# Runs after each link, like the bundles' other resources.

find_package(Python3 COMPONENTS Interpreter QUIET)
# The repository's root, whichever project() includes this.
get_filename_component(ULTRACANVAS_LOCALE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

function(ultracanvas_bundle_locale target)
    cmake_parse_arguments(_ubl "" "DESTINATION;APP" "SETS" ${ARGN})
    if(NOT _ubl_DESTINATION)
        message(FATAL_ERROR "ultracanvas_bundle_locale(${target}): DESTINATION is required")
    endif()
    if(NOT _ubl_APP)
        set(_ubl_APP "${target}")
    endif()
    if(NOT Python3_Interpreter_FOUND)
        message(FATAL_ERROR "ultracanvas_bundle_locale(${target}): python3 is needed to package "
                            "${_ubl_APP}'s translations (scripts/locale_bundle.py)")
    endif()
    set(_ubl_sets "")
    foreach(_ubl_set IN LISTS _ubl_SETS)
        list(APPEND _ubl_sets --set "${_ubl_set}")
    endforeach()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${Python3_EXECUTABLE}" "${ULTRACANVAS_LOCALE_ROOT}/scripts/locale_bundle.py"
            --app "${_ubl_APP}" ${_ubl_sets}
            --locale "${ULTRACANVAS_LOCALE_ROOT}/media/locale"
            --out "${_ubl_DESTINATION}"
        VERBATIM)
endfunction()

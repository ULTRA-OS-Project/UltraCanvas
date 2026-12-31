# Apps/ChatCube/cmake/ChatCubeLegalTexts.cmake
# Writes ChatCubeLegalTexts.cpp into the build folder: the terms of service and
# the privacy declaration (Docs/Legal) as string literals, so every ChatCube -
# a package, an APK, an .ipa - brings the very texts its user accepts, with no
# file to find beside it. Written again when one of them changes.
#
#   include(cmake/ChatCubeLegalTexts.cmake)
#   chatcube_legal_texts(OUT_VARIABLE)     # the .cpp to compile
#
# The four carry one version ("**Version 0.1" in their first lines): what the
# ID's owner accepted is a version, not a language.
# Version: 0.1.0
# Last Modified: 2026-12-30
# Author: UltraCanvas Framework / ULTRA OS

function(chatcube_legal_texts out)
    set(_legal "${CMAKE_SOURCE_DIR}/Docs/Legal")
    set(_version "")
    set(_body "")
    foreach(_text IN ITEMS "kTermsEnglish|Terms/ChatCube.md" "kTermsGerman|Terms/ChatCube.de.md"
                           "kPrivacyEnglish|Privacy/ChatCube.md" "kPrivacyGerman|Privacy/ChatCube.de.md")
        string(REPLACE "|" ";" _parts "${_text}")
        list(GET _parts 0 _name)
        list(GET _parts 1 _file)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_legal}/${_file}")
        file(READ "${_legal}/${_file}" _words)
        if(NOT "${_words}" MATCHES "\\*\\*Version ([0-9]+(\\.[0-9]+)*)")
            message(FATAL_ERROR "ChatCube: ${_file} says no version (\"**Version 1.0\" in its first lines)")
        endif()
        if(_version AND NOT _version STREQUAL "${CMAKE_MATCH_1}")
            message(FATAL_ERROR "ChatCube: Docs/Legal/${_file} is version ${CMAKE_MATCH_1}, the others ${_version}: "
                                "the terms and the privacy declaration have one version, in both languages")
        endif()
        set(_version "${CMAKE_MATCH_1}")
        # In pieces: a compiler need not take a literal of any length.
        string(LENGTH "${_words}" _length)
        string(APPEND _body "const char* const ${_name} =\n")
        set(_at 0)
        while(_at LESS _length)
            string(SUBSTRING "${_words}" ${_at} 8000 _piece)
            # (Only whole lines: a piece must not end inside a character.)
            string(LENGTH "${_piece}" _taken)
            math(EXPR _next "${_at} + ${_taken}")
            if(_next LESS _length)
                string(FIND "${_piece}" "\n" _cut REVERSE)
                math(EXPR _cut "${_cut} + 1")
                string(SUBSTRING "${_piece}" 0 ${_cut} _piece)
                math(EXPR _next "${_at} + ${_cut}")
            endif()
            string(APPEND _body "    R\"legal(${_piece})legal\"\n")
            set(_at ${_next})
        endwhile()
        string(APPEND _body "    ;\n")
    endforeach()
    set(_cpp "${CMAKE_CURRENT_BINARY_DIR}/ChatCubeLegalTexts.cpp")
    string(CONCAT _all "// Written by Apps/ChatCube/cmake/ChatCubeLegalTexts.cmake from Docs/Legal: do not edit.\n"
                       "#include \"ChatCubeLegalTexts.h\"\n\nnamespace ChatCube {\n\n"
                       "const char* const kLegalVersion = \"${_version}\";\n" "${_body}" "\n} // namespace ChatCube\n")
    # (Only when it changed: nothing is compiled again for a mere configure.)
    file(CONFIGURE OUTPUT "${_cpp}" CONTENT "@_all@" @ONLY)
    set(${out} "${_cpp}" PARENT_SCOPE)
endfunction()

# Apps/FontFinder/CMakeLists.txt
# FontFinder - openly licensed fonts not yet on this computer, from our own
# signed font mirror (Server/FontMirror), previewed and installed for the
# user without administrator rights (Docs/FontFinder/README.md).
#
# Two targets:
#   FontFinderCore   a static library: the catalogue, its signature, the
#                    mirror client, the installer and the filters. No
#                    window, so the tests use it headless.
#   FontFinder       the program.
#
# FontFinder requires UltraCrypt with libsodium: the font list's signature
# is checked with it, and an unchecked list is never shown. Without it the
# configure skips FontFinder rather than building one that cannot verify.
#
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] FontFinder - SKIPPED (framework not built)")
    return()
endif()
if(ANDROID OR IOS OR EMSCRIPTEN)
    # The desktop has a per-user font folder; a phone and a browser do not.
    message(STATUS "  [−] FontFinder - SKIPPED (a desktop application)")
    return()
endif()
if(NOT TARGET UltraCrypt OR NOT TARGET uc-crypt OR NOT TARGET UltraNet)
    message(STATUS "  [−] FontFinder - SKIPPED (needs UltraCrypt and UltraNet)")
    return()
endif()
get_target_property(_fontfinder_crypt_defs uc-crypt INTERFACE_COMPILE_DEFINITIONS)
if(NOT _fontfinder_crypt_defs MATCHES "ULTRACRYPT_HAVE_SODIUM")
    message(STATUS "  [−] FontFinder - SKIPPED (UltraCrypt without libsodium cannot check the font list)")
    return()
endif()

# What the build compiles in: every public key under keys/ (one per *.pub
# file, 64 hex digits) and the font servers in FONTFINDER_SERVERS, as
# initializer lists in a generated header.
set(FONTFINDER_SERVERS "https://fonts.ultraos.eu/v1" CACHE STRING
    "Font mirror base URLs compiled into FontFinder, semicolon-separated")
file(GLOB _fontfinder_key_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/keys/*.pub")
list(SORT _fontfinder_key_files)
set(FONTFINDER_BUILTIN_KEYS_INIT "")
foreach(_key_file IN LISTS _fontfinder_key_files)
    file(STRINGS "${_key_file}" _key_lines REGEX "^[0-9a-fA-F]+$")
    list(LENGTH _key_lines _key_count)
    if(_key_count EQUAL 0)
        message(FATAL_ERROR "FontFinder: ${_key_file} holds no hex key line")
    endif()
    list(GET _key_lines 0 _key_hex)
    string(TOLOWER "${_key_hex}" _key_hex)
    string(LENGTH "${_key_hex}" _key_len)
    if(NOT _key_len EQUAL 64)
        message(FATAL_ERROR "FontFinder: ${_key_file} is not a 64-digit hex public key")
    endif()
    string(APPEND FONTFINDER_BUILTIN_KEYS_INIT "\"${_key_hex}\", ")
endforeach()
set(FONTFINDER_BUILTIN_SERVERS_INIT "")
foreach(_server IN LISTS FONTFINDER_SERVERS)
    string(APPEND FONTFINDER_BUILTIN_SERVERS_INIT "\"${_server}\", ")
endforeach()
configure_file(core/FontFinderBuiltin.h.in
    "${CMAKE_CURRENT_BINARY_DIR}/generated/FontFinderBuiltin.h" @ONLY)

add_library(FontFinderCore STATIC
    core/FontCatalog.cpp
    core/FontVerify.cpp
    core/MirrorClient.cpp
    core/FontInstaller.cpp
    core/FontQuery.cpp
    core/FontPairing.cpp
    core/FontFinderSettings.cpp
)
target_include_directories(FontFinderCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(FontFinderCore PUBLIC ${ULTRACANVAS_LIBRARY} UltraNet UltraCrypt)
target_compile_features(FontFinderCore PUBLIC cxx_std_20)

add_executable(FontFinder
    main.cpp
    ui/FontFinderWindow.cpp
)

# One copy per user: a later start brings the running one forward
# (UltraCanvasSingleInstance.h).
ultracanvas_single_instance(FontFinder)

# Export dynamic symbols so on-demand plugin modules resolve core symbols
# when the core is linked statically, as the other applications do.
set_target_properties(FontFinder PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/FontFinder/CHANGELOG.md.
target_compile_definitions(FontFinder PRIVATE
    FONTFINDER_VERSION="${FONTFINDER_VERSION}")

target_include_directories(FontFinder PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui
    "${CMAKE_CURRENT_BINARY_DIR}/generated")

target_link_libraries(FontFinder PRIVATE
    FontFinderCore
    ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(FontFinder PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(FontFinder PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(FontFinder PRIVATE cxx_std_20)

set_target_properties(FontFinder PROPERTIES OUTPUT_NAME "FontFinder")

# One icon everywhere the app is drawn: main.cpp names the same file for the
# window, and the core falls back to UCAPP_ICON_PATH when an app sets none.
target_compile_definitions(FontFinder PRIVATE
    UCAPP_ICON_PATH="media/appicon/FontFinder.png")

ultracanvas_embed_windows_manifest(FontFinder)
ultracanvas_embed_app_icon(FontFinder
    "${CMAKE_SOURCE_DIR}/media/appicon/FontFinder.png")

install(TARGETS FontFinder RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/FontFinder.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/FontFinder.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/FontFinder.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] FontFinder")

# Apps/UltraCharMap/CMakeLists.txt
# UltraCharMap - every character of any font: an installed family or a font
# file, its glyphs in a grid (UltraCanvasFontViewer), each one described and
# inserted into a text set in the font, or copied.
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] UltraCharMap - SKIPPED (framework not built)")
    return()
endif()

# The text half - code points written and read in their usual forms - with
# no window, for Tests/UltraCharMapTests.cpp.
add_library(UltraCharMapCore STATIC core/CharMapText.cpp)
target_include_directories(UltraCharMapCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(UltraCharMapCore PUBLIC cxx_std_20)

add_executable(UltraCharMap
    main.cpp
    ui/CharMapWindow.cpp
)

# Export dynamic symbols so on-demand plugin modules resolve core symbols
# when the core is linked statically, as the other applications do.
set_target_properties(UltraCharMap PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/UltraCharMap/CHANGELOG.md.
target_compile_definitions(UltraCharMap PRIVATE
    ULTRACHARMAP_VERSION="${ULTRACHARMAP_VERSION}")

target_include_directories(UltraCharMap PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)

target_link_libraries(UltraCharMap PRIVATE
    UltraCharMapCore
    ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraCharMap PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(UltraCharMap PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(UltraCharMap PRIVATE cxx_std_20)

# One icon everywhere the app is drawn: main.cpp names the same file for the
# window, and the core falls back to UCAPP_ICON_PATH when an app sets none.
target_compile_definitions(UltraCharMap PRIVATE
    UCAPP_ICON_PATH="media/appicon/UltraCharMap.png")

ultracanvas_embed_windows_manifest(UltraCharMap)
ultracanvas_embed_app_icon(UltraCharMap
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraCharMap.png")

install(TARGETS UltraCharMap RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraCharMap.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraCharMap.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraCharMap.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] UltraCharMap")

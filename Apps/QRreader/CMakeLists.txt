# Apps/QRreader/CMakeLists.txt
# QRreader - the QR codes of a picture: an opened, dropped or pasted one is
# shown with its codes outlined, and the link in a code is shown and opened.
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] QRreader - SKIPPED (framework not built)")
    return()
endif()

# What a code's content is and whether it can be opened, with no window, for
# Tests/QRreaderTests.cpp.
add_library(QRreaderCore STATIC core/QRContent.cpp)
target_include_directories(QRreaderCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(QRreaderCore PUBLIC cxx_std_20)

# The framework reads QR codes with zbar and builds without it as well. A
# QRreader that can read none is worth nothing, so then there is no app.
if(NOT ZBAR_FOUND)
    message(STATUS "  [−] QRreader - SKIPPED (zbar not found: the framework reads no QR codes)")
    return()
endif()

add_executable(QRreader
    main.cpp
    ui/PictureReader.cpp
    ui/QRPictureView.cpp
    ui/QRViewfinder.cpp
    ui/QRreaderWindow.cpp
)

# Export dynamic symbols so on-demand plugin modules resolve core symbols
# when the core is linked statically, as the other applications do.
set_target_properties(QRreader PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/QRreader/CHANGELOG.md.
target_compile_definitions(QRreader PRIVATE
    QRREADER_VERSION="${QRREADER_VERSION}")

target_include_directories(QRreader PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)

target_link_libraries(QRreader PRIVATE
    QRreaderCore
    ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(QRreader PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(QRreader PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(QRreader PRIVATE cxx_std_20)

# One icon everywhere the app is drawn: main.cpp names the same file for the
# window, and the core falls back to UCAPP_ICON_PATH when an app sets none.
target_compile_definitions(QRreader PRIVATE
    UCAPP_ICON_PATH="media/appicon/QRreader.png")

ultracanvas_embed_windows_manifest(QRreader)
ultracanvas_embed_app_icon(QRreader
    "${CMAKE_SOURCE_DIR}/media/appicon/QRreader.png")

install(TARGETS QRreader RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/QRreader.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/QRreader.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/QRreader.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] QRreader")

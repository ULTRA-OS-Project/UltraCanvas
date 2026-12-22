# Apps/UltraAlbum/CMakeLists.txt
# UltraAlbum — the photos and videos of a phone by day, month and year, on
# the album widget and UltraCanvasPhotoLibrary. On Android it is
# libUltraAlbum.so, the library its APK's activity loads (android/); on a
# desktop an executable that reads folders.
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] UltraAlbum - SKIPPED (framework not built)")
    return()
endif()

# Dates and thumbnails: no window, so the tests build them on their own.
add_library(UltraAlbumCore STATIC
    core/AlbumDates.cpp
    core/ThumbnailStore.cpp
)
target_include_directories(UltraAlbumCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(UltraAlbumCore PUBLIC ${ULTRACANVAS_LIBRARY})
target_compile_features(UltraAlbumCore PUBLIC cxx_std_20)

# The window: apart from main.cpp, so that its test can open it.
add_library(UltraAlbumUi STATIC
    ui/UltraAlbumWindow.cpp
)
target_link_libraries(UltraAlbumUi PUBLIC UltraAlbumCore)
# The window title and --version read the release recorded in
# Docs/UltraAlbum/CHANGELOG.md.
target_compile_definitions(UltraAlbumUi PUBLIC ULTRAALBUM_VERSION="${ULTRAALBUM_VERSION}")

if(ANDROID)
    # Linked into the shared library the activity loads.
    set_target_properties(UltraAlbumCore UltraAlbumUi PROPERTIES POSITION_INDEPENDENT_CODE ON)
    add_library(UltraAlbum SHARED main.cpp)
    target_include_directories(UltraAlbum PRIVATE ${CMAKE_SOURCE_DIR}/UltraCanvas/OS/Android)
else()
    add_executable(UltraAlbum main.cpp)
    # One instance per user: a second start brings the running one forward
    # (UltraCanvasSingleInstance.h).
    ultracanvas_single_instance(UltraAlbum)
    # On-demand plugin modules resolve core symbols from the executable when
    # the core is linked statically.
    set_target_properties(UltraAlbum PROPERTIES ENABLE_EXPORTS ON)
endif()

target_link_libraries(UltraAlbum PRIVATE UltraAlbumUi ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraAlbum PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(UltraAlbum PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(UltraAlbum PRIVATE cxx_std_20)
target_compile_definitions(UltraAlbum PRIVATE
    UCAPP_ICON_PATH="media/appicon/UltraAlbum.png")

ultracanvas_embed_windows_manifest(UltraAlbum)
ultracanvas_embed_app_icon(UltraAlbum
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraAlbum.png")

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(TARGETS UltraAlbum RUNTIME DESTINATION bin)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraAlbum.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraAlbum.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraAlbum.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] UltraAlbum ${ULTRAALBUM_VERSION}")

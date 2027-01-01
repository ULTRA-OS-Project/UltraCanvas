# Apps/UltraDesktop/CMakeLists.txt
# UltraDesktop — the ULTRA OS desktop: taskbar, desktop organiser, info panel
# and wallpaper on one screen-sized window, built on the UltraCanvasDesktopShell
# module (UltraCanvas/include/UltraCanvasDesktopShell.h).
#
# One target, the desktop application; the headless modes (--windows, --apps,
# --devices, --screenshot) come from the module and need nothing this file adds.
#
# Version: 0.6.0 - the format plugins (UltraCanvasAllFormats): drawings and 3D models as the wallpaper
# Version: 0.5.0 - one desktop per user (ultracanvas_single_instance)
# Version: 0.4.0 - UltraNet for the widgets (ULTRADESKTOP_HAVE_NET)
# Version: 0.3.0 - the sources from UltraDesktopSources.cmake, which MobilePC shares
# Version: 0.2.0 - the clock, popup and volume panels
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

# Needs the UltraCanvas UI library, built by add_subdirectory(UltraCanvas)
# before this directory, so ${ULTRACANVAS_LIBRARY} / ${ULTRACANVAS_INCLUDE_DIRS}
# are in scope and carry the platform dependencies as PUBLIC.
if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] UltraDesktop app - SKIPPED (UltraCanvas UI library not built)")
    return()
endif()

# The sources but main.cpp are listed once, for MobilePC too.
include(${CMAKE_CURRENT_LIST_DIR}/UltraDesktopSources.cmake)

add_executable(UltraDesktop
    main.cpp
    ${ULTRADESKTOP_UI_SOURCES}
)

# Export dynamic symbols so on-demand plugin modules resolve core symbols
# when the core is linked statically, as the other applications do.
set_target_properties(UltraDesktop PROPERTIES ENABLE_EXPORTS ON)

target_include_directories(UltraDesktop PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)

# The clipboard history it records and its quick panel shows.
target_link_libraries(UltraDesktop PRIVATE UltraClipboardHistory ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraDesktop PRIVATE fmt::fmt)
endif()
# Every format plugin of this build, registered before main() with no code
# here: the wallpaper is any file FileLoader makes a picture of, a drawing or
# a 3D model included (UltraCanvasFileLoader::LoadPicture).
if(TARGET UltraCanvasAllFormats)
    target_link_libraries(UltraDesktop PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
endif()
find_package(Threads REQUIRED)
target_link_libraries(UltraDesktop PRIVATE Threads::Threads)
# One desktop per user: a second start quits, a newer build takes over
# (include/UltraCanvasSingleInstance.h).
ultracanvas_single_instance(UltraDesktop)
# The desktop draws the notifications nothing else draws (on ULTRA OS,
# UltraMessage itself is the notification server): the toast host lives with
# the message centre in UltraMessageCenter.
if(TARGET UltraMessageCenter)
    target_link_libraries(UltraDesktop PRIVATE UltraMessageCenter UltraMessage)
    target_compile_definitions(UltraDesktop PRIVATE ULTRADESKTOP_HAVE_NOTIFICATIONS=1)
endif()
# The widgets fetch the weather, news and share prices through UltraNet,
# where the build has it (not WebAssembly, nor iOS without its net feature).
if(TARGET UltraNet)
    target_link_libraries(UltraDesktop PRIVATE UltraNet)
    target_compile_definitions(UltraDesktop PRIVATE ULTRADESKTOP_HAVE_NET=1)
endif()
target_compile_features(UltraDesktop PRIVATE cxx_std_20)

# UltraDesktop versions itself, independently of the framework: the number
# comes from the first line of Docs/UltraDesktop/CHANGELOG.md through
# cmake/UltraCanvasVersion.cmake — never a literal of its own.
target_compile_definitions(UltraDesktop PRIVATE
    ULTRADESKTOP_VERSION="${ULTRADESKTOP_VERSION}"
    $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
)

# Embed the application manifest + version info (Windows only).
ultracanvas_embed_windows_manifest(UltraDesktop)

# One icon, everywhere the app is drawn. main.cpp names this same file for the
# window icon; UCAPP_ICON_PATH is the fallback the core applies when an app
# sets no icon of its own. The PNG is the 256 px render of
# media/appicon/UltraDesktop.svg, the scalable half of the pair.
target_compile_definitions(UltraDesktop PRIVATE
    UCAPP_ICON_PATH="media/appicon/UltraDesktop.png")

# Embed the app icon in the .exe (Windows only).
ultracanvas_embed_app_icon(UltraDesktop
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraDesktop.png")

# The freedesktop shortcut and the icon it names, so the desktop's own window
# carries the UltraDesktop icon and the taskbar of another desktop can match it.
if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(TARGETS UltraDesktop RUNTIME DESTINATION bin)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktop.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraDesktop.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraDesktop.svg
            DESTINATION share/icons/hicolor/scalable/apps)
    message(STATUS "  UltraDesktop desktop entry: share/applications/UltraDesktop.desktop")
endif()

message(STATUS "  [✓] UltraDesktop app - ENABLED (target: UltraDesktop)")
message(STATUS "      Version ${ULTRADESKTOP_VERSION} (Docs/UltraDesktop/CHANGELOG.md)")

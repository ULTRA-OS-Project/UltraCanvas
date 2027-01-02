# Apps/UltraDrivers/CMakeLists.txt
# UltraDrivers - what this computer lacks to play videos, print and scan, and
# installing it (Docs/UltraDrivers/README.md).
#
# Two targets:
#   UltraDriversEngine  a static library: the packages, the helper that
#                       installs them, the devices and what each needs. No
#                       window, so the tests use it headless.
#   UltraDrivers        the program.
#
# Linux only: Windows and macOS bring their own codecs and drivers.
#
# Author: UltraCanvas Framework / ULTRA OS

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] UltraDrivers - SKIPPED (a Linux desktop application)")
    return()
endif()

add_library(UltraDriversEngine STATIC
    engine/Devices.cpp
    engine/DriverPackages.cpp
    engine/DriverlessList.cpp
    engine/PrinterList.cpp
)
target_include_directories(UltraDriversEngine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine
    ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(UltraDriversEngine PUBLIC ${ULTRACANVAS_LIBRARY})
target_compile_features(UltraDriversEngine PUBLIC cxx_std_20)
# OpenPrinting's list of printers that need no driver comes over the network,
# where the build has it.
if(TARGET UltraNet)
    target_link_libraries(UltraDriversEngine PUBLIC UltraNet)
    target_compile_definitions(UltraDriversEngine PRIVATE ULTRADRIVERS_HAVE_NET=1)
endif()

add_executable(UltraDrivers
    main.cpp
    ui/UltraDriversWindow.cpp
)
# One copy per user (UltraCanvasSingleInstance.h).
ultracanvas_single_instance(UltraDrivers)

# Export dynamic symbols so on-demand plugin modules resolve core symbols
# when the core is linked statically, as the other applications do.
set_target_properties(UltraDrivers PROPERTIES ENABLE_EXPORTS ON)

target_include_directories(UltraDrivers PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)
target_link_libraries(UltraDrivers PRIVATE UltraDriversEngine ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraDrivers PRIVATE fmt::fmt)
endif()
find_package(Threads REQUIRED)
target_link_libraries(UltraDrivers PRIVATE Threads::Threads)

# The version comes from the first line of Docs/UltraDrivers/CHANGELOG.md
# (cmake/UltraCanvasVersion.cmake). The icon is the one main.cpp names; the
# core falls back to UCAPP_ICON_PATH when an app sets none.
target_compile_definitions(UltraDrivers PRIVATE
    ULTRADRIVERS_VERSION="${ULTRADRIVERS_VERSION}"
    UCAPP_ICON_PATH="media/appicon/UltraDrivers.png")

install(TARGETS UltraDrivers RUNTIME DESTINATION bin)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraDrivers.desktop
        DESTINATION share/applications)
install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraDrivers.png
        DESTINATION share/icons/hicolor/256x256/apps)
install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraDrivers.svg
        DESTINATION share/icons/hicolor/scalable/apps)

message(STATUS "  [✓] UltraDrivers app - ENABLED (target: UltraDrivers)")

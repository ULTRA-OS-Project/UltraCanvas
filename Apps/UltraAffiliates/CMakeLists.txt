# Apps/UltraAffiliates/CMakeLists.txt
# UltraAffiliates - the affiliate programme of the ULTRA OS store for the
# people who take part in it: applying, links and QR codes, the numbers,
# the products and what each pays, the payouts.
#
# Two targets:
#   UltraAffiliatesCore  static lib: the client of the programme's service
#                        (the UltraStore portal, Server/UltraStorePortal,
#                        under /v1/affiliates).
#   UltraAffiliates      the window.
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] UltraAffiliates - SKIPPED (framework not built)")
    return()
endif()
if(NOT TARGET UltraAccountCore)
    message(STATUS "  [−] UltraAffiliates - SKIPPED (needs UltraAccount: BUILD_ULTRAACCOUNT)")
    return()
endif()

add_library(UltraAffiliatesCore STATIC
    core/AffiliateClient.cpp
)
set_target_properties(UltraAffiliatesCore PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultraaffiliates_core")
target_compile_features(UltraAffiliatesCore PUBLIC cxx_std_20)
target_include_directories(UltraAffiliatesCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core)
target_include_directories(UltraAffiliatesCore PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(UltraAffiliatesCore PUBLIC UltraAccountCore ${ULTRACANVAS_LIBRARY})

add_executable(UltraAffiliates
    main.cpp
    ui/AffiliateJoin.cpp
    ui/AffiliateLinks.cpp
    ui/AffiliateNumbers.cpp
    ui/AffiliateStart.cpp
    ui/AffiliateUi.cpp
    ui/AffiliateWindow.cpp
)
set_target_properties(UltraAffiliates PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/UltraAffiliates/CHANGELOG.md.
target_compile_definitions(UltraAffiliates PRIVATE
    ULTRAAFFILIATES_VERSION="${ULTRAAFFILIATES_VERSION}"
    UCAPP_ICON_PATH="media/appicon/UltraAffiliates.png")

target_include_directories(UltraAffiliates PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(UltraAffiliates PRIVATE UltraAffiliatesCore ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraAffiliates PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(UltraAffiliates PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(UltraAffiliates PRIVATE cxx_std_20)
set_target_properties(UltraAffiliates PROPERTIES
    OUTPUT_NAME "UltraAffiliates"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# One copy per user (UltraCanvasSingleInstance.h).
ultracanvas_single_instance(UltraAffiliates)

ultracanvas_embed_windows_manifest(UltraAffiliates)
ultracanvas_embed_app_icon(UltraAffiliates
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraAffiliates.png")

install(TARGETS UltraAffiliates RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraAffiliates.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraAffiliates.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraAffiliates.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] UltraAffiliates - GUI + core")

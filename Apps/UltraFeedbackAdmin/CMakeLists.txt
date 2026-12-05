# Apps/UltraFeedbackAdmin/CMakeLists.txt
# UltraFeedback Admin - the team's side of UltraFeedback: the inbox, an
# item's triage and its conversation, duplicates merged, the numbers, the
# list of apps and libraries. On UltraFeedbackCore (Apps/UltraFeedback), whose
# AdminClient speaks to the service's /v1/admin, and on the texts and element
# helpers the UltraFeedback window has (Apps/UltraFeedback/ui/FeedbackUi).
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT TARGET UltraFeedbackCore)
    message(STATUS "  [−] UltraFeedback Admin - SKIPPED (needs UltraFeedback: BUILD_ULTRAFEEDBACK)")
    return()
endif()

add_executable(UltraFeedbackAdmin
    main.cpp
    ui/AdminWindow.cpp
    ui/AdminDialogs.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFeedback/ui/FeedbackFiles.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFeedback/ui/FeedbackUi.cpp
)
set_target_properties(UltraFeedbackAdmin PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/UltraFeedbackAdmin/CHANGELOG.md; the shared FeedbackUi.cpp names
# UltraFeedback's own.
target_compile_definitions(UltraFeedbackAdmin PRIVATE
    ULTRAFEEDBACKADMIN_VERSION="${ULTRAFEEDBACKADMIN_VERSION}"
    ULTRAFEEDBACK_VERSION="${ULTRAFEEDBACK_VERSION}"
    UCAPP_ICON_PATH="media/appicon/UltraFeedbackAdmin.png")

target_include_directories(UltraFeedbackAdmin PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(UltraFeedbackAdmin PRIVATE UltraFeedbackCore ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraFeedbackAdmin PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(UltraFeedbackAdmin PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(UltraFeedbackAdmin PRIVATE cxx_std_20)
set_target_properties(UltraFeedbackAdmin PROPERTIES
    OUTPUT_NAME "UltraFeedbackAdmin"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

ultracanvas_embed_windows_manifest(UltraFeedbackAdmin)
ultracanvas_embed_app_icon(UltraFeedbackAdmin
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraFeedbackAdmin.png")

install(TARGETS UltraFeedbackAdmin RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraFeedbackAdmin.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraFeedbackAdmin.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraFeedbackAdmin.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] UltraFeedback Admin - GUI")

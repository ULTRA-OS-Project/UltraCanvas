# Apps/UltraCloudAdmin/CMakeLists.txt
# UltraCloud Admin - what ULTRA OS Cloud earns and what it costs, for the
# team: storage used, the accounts, the income and the cost by storage hoster
# over any range of days, and the hosters' prices, through the UltraStore
# portal's /v1/storage/admin/.
#
# Two targets:
#   UltraCloudAdminCore  static lib: the client of the figures, the ranges and
#                        the settings (core/CloudAdminClient.h); the test
#                        links it.
#   UltraCloudAdmin      the window. It signs an operator in as the team's
#                        other applications do (UltraFeedbackCore's
#                        AdminClient::SignIn, the same portal session) and
#                        uses UltraAffiliates' elements - the table, the
#                        tiles, the form (Apps/UltraAffiliates/ui/AffiliateUi).
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT TARGET UltraFeedbackCore OR NOT TARGET UltraAffiliatesCore)
    message(STATUS "  [−] UltraCloud Admin - SKIPPED (needs UltraFeedback and UltraAffiliates: BUILD_ULTRAFEEDBACK, BUILD_ULTRAAFFILIATES)")
    return()
endif()

add_library(UltraCloudAdminCore STATIC
    core/CloudAdminClient.cpp
)
set_target_properties(UltraCloudAdminCore PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultracloudadmin_core")
target_compile_features(UltraCloudAdminCore PUBLIC cxx_std_20)
target_include_directories(UltraCloudAdminCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core)
target_include_directories(UltraCloudAdminCore PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(UltraCloudAdminCore PUBLIC UltraAccountCore ${ULTRACANVAS_LIBRARY})

add_executable(UltraCloudAdmin
    main.cpp
    ui/CloudAdminWindow.cpp
    ui/CloudDashboard.cpp
    ui/CloudFormDialog.cpp
    ui/CloudPlans.cpp
    ui/CloudPrices.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraAffiliates/ui/AffiliateUi.cpp
)
set_target_properties(UltraCloudAdmin PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/UltraCloudAdmin/CHANGELOG.md.
target_compile_definitions(UltraCloudAdmin PRIVATE
    ULTRACLOUDADMIN_VERSION="${ULTRACLOUDADMIN_VERSION}"
    UCAPP_ICON_PATH="media/appicon/UltraCloudAdmin.png")

target_include_directories(UltraCloudAdmin PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(UltraCloudAdmin PRIVATE UltraCloudAdminCore UltraFeedbackCore UltraAffiliatesCore ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraCloudAdmin PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(UltraCloudAdmin PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(UltraCloudAdmin PRIVATE cxx_std_20)
set_target_properties(UltraCloudAdmin PROPERTIES
    OUTPUT_NAME "UltraCloudAdmin"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

ultracanvas_embed_windows_manifest(UltraCloudAdmin)
ultracanvas_embed_app_icon(UltraCloudAdmin
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraCloudAdmin.png")

install(TARGETS UltraCloudAdmin RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraCloudAdmin.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraCloudAdmin.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraCloudAdmin.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] UltraCloud Admin - GUI + core")

# Apps/UltraNewsAdmin/CMakeLists.txt
# ULTRA OS News Admin - where the team writes the posts of ULTRA OS News (the
# desktop's widget, the store's news page and its feed): written, scheduled,
# pinned, published and withdrawn through the UltraStore portal's
# /news/v1/admin/.
#
# Two targets:
#   UltraNewsAdminCore  static lib: the client of the news service and the
#                       settings (core/NewsAdminClient.h); the test links it.
#   UltraNewsAdmin      the window. It signs an operator in as UltraFeedback
#                       Admin does (UltraFeedbackCore's AdminClient::SignIn,
#                       the same portal session) and uses UltraFeedback's
#                       element helpers (Apps/UltraFeedback/ui/FeedbackUi).
# Version: 0.2.0 - the format plugins registered (UltraCanvasAllFormats): a drawing or a 3D model as a picture
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT TARGET UltraFeedbackCore)
    message(STATUS "  [−] ULTRA OS News Admin - SKIPPED (needs UltraFeedback: BUILD_ULTRAFEEDBACK)")
    return()
endif()

add_library(UltraNewsAdminCore STATIC
    core/NewsAdminClient.cpp
)
set_target_properties(UltraNewsAdminCore PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultranewsadmin_core")
target_compile_features(UltraNewsAdminCore PUBLIC cxx_std_20)
target_include_directories(UltraNewsAdminCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core)
target_include_directories(UltraNewsAdminCore PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(UltraNewsAdminCore PUBLIC UltraAccountCore ${ULTRACANVAS_LIBRARY})

add_executable(UltraNewsAdmin
    main.cpp
    ui/NewsAdminWindow.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFeedback/ui/FeedbackUi.cpp
)
set_target_properties(UltraNewsAdmin PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/UltraNewsAdmin/CHANGELOG.md; the shared FeedbackUi.cpp names
# UltraFeedback's own.
target_compile_definitions(UltraNewsAdmin PRIVATE
    ULTRANEWSADMIN_VERSION="${ULTRANEWSADMIN_VERSION}"
    ULTRAFEEDBACK_VERSION="${ULTRAFEEDBACK_VERSION}"
    UCAPP_ICON_PATH="media/appicon/UltraNewsAdmin.png")

target_include_directories(UltraNewsAdmin PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(UltraNewsAdmin PRIVATE UltraNewsAdminCore UltraFeedbackCore ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraNewsAdmin PRIVATE fmt::fmt)
endif()
# Every format plugin of this build, registered before main() with no code
# here: the picture of a post may be a drawing or a 3D model
# (UltraCanvasFileLoader::LoadPictureAs).
if(TARGET UltraCanvasAllFormats)
    target_link_libraries(UltraNewsAdmin PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
endif()
target_compile_features(UltraNewsAdmin PRIVATE cxx_std_20)
set_target_properties(UltraNewsAdmin PROPERTIES
    OUTPUT_NAME "UltraNewsAdmin"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

ultracanvas_embed_windows_manifest(UltraNewsAdmin)
ultracanvas_embed_app_icon(UltraNewsAdmin
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraNewsAdmin.png")

install(TARGETS UltraNewsAdmin RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraNewsAdmin.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraNewsAdmin.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraNewsAdmin.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] ULTRA OS News Admin - GUI + core")

# Apps/UltraAdminSupport/CMakeLists.txt
# UltraAdminSupport - where the team helps people: what waits for a decision,
# the conversations, a person's page, orders and refunds, reports, the desk -
# publishers, releases, ads, affiliates, payouts, tax, checks, the audit log -
# and what the feedback service offers: the standard replies, the apps and
# libraries, its numbers. On UltraAdminShared (Apps/UltraAdminShared: the calls, the
# sign-in, the conversation and its triage).
# Author: UltraCanvas Framework / ULTRA OS

add_executable(UltraAdminSupport
    main.cpp
    ui/DeskLetter.cpp
    ui/DeskPage.cpp
    ui/DeskTexts.cpp
    ui/SupportConversation.cpp
    ui/SupportDesk.cpp
    ui/SupportDialogs.cpp
    ui/SupportLists.cpp
    ui/SupportOrders.cpp
    ui/SupportPeople.cpp
    ui/SupportReports.cpp
    ui/SupportService.cpp
    ui/SupportUi.cpp
    ui/SupportWindow.cpp
    ${ULTRAADMIN_UI_SOURCES}
    ${CMAKE_SOURCE_DIR}/Apps/UltraFeedback/ui/DesktopNotices.cpp
)
set_target_properties(UltraAdminSupport PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/UltraAdminSupport/CHANGELOG.md; the shared FeedbackUi.cpp names
# UltraFeedback's own.
target_compile_definitions(UltraAdminSupport PRIVATE
    ULTRAADMINSUPPORT_VERSION="${ULTRAADMINSUPPORT_VERSION}"
    ULTRAFEEDBACK_VERSION="${ULTRAFEEDBACK_VERSION}"
    UCAPP_ICON_PATH="media/appicon/UltraAdminSupport.png")

target_include_directories(UltraAdminSupport PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(UltraAdminSupport PRIVATE UltraAdminCore ${ULTRACANVAS_LIBRARY})
# What is new in the queue goes to the desktop as a notification on the
# UltraMessage bus; without the bus the window's own counts have to do.
if(TARGET UltraMessage)
    target_link_libraries(UltraAdminSupport PRIVATE UltraMessage)
    target_compile_definitions(UltraAdminSupport PRIVATE ULTRAFEEDBACK_HAVE_ULTRAMESSAGE=1)
endif()
if(TARGET fmt::fmt)
    target_link_libraries(UltraAdminSupport PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(UltraAdminSupport PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(UltraAdminSupport PRIVATE cxx_std_20)
set_target_properties(UltraAdminSupport PROPERTIES
    OUTPUT_NAME "UltraAdminSupport"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# One copy per user (UltraCanvasSingleInstance.h).
ultracanvas_single_instance(UltraAdminSupport)

ultracanvas_embed_windows_manifest(UltraAdminSupport)
ultracanvas_embed_app_icon(UltraAdminSupport
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraAdminSupport.png")

install(TARGETS UltraAdminSupport RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraAdminSupport.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraAdminSupport.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraAdminSupport.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] UltraAdminSupport - GUI")

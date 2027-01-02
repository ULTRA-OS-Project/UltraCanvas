# Apps/UltraAdminShared/CMakeLists.txt
# What the team's applications share.
#
#   UltraAdminCore   static lib: the client of the calls for the team at the
#                    UltraStore portal (Server/UltraStorePortal, /v1/operators
#                    and /v1/support) - who is signed in and which parts the
#                    roles open, what waits, people, orders, reports. On
#                    UltraFeedback's core, whose AdminClient speaks to the
#                    conversations and signs an operator in.
#
# The elements in ui/ - the sign-in, the dialog of an action, the
# conversation with its answer, the triage - are compiled into each
# application with UltraFeedback's (Apps/UltraFeedback/ui), as
# ULTRAADMIN_UI_SOURCES. Their texts are the set UltraAdminShared, which an
# application adds before it starts (UltraLocalisation::AddSet).
# Author: UltraCanvas Framework / ULTRA OS

add_library(UltraAdminCore STATIC
    core/AdminPortal.cpp
)
set_target_properties(UltraAdminCore PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultraadmin_core")
target_compile_features(UltraAdminCore PUBLIC cxx_std_20)
target_include_directories(UltraAdminCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core)
target_include_directories(UltraAdminCore PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(UltraAdminCore PUBLIC UltraFeedbackCore ${ULTRACANVAS_LIBRARY})

set(ULTRAADMIN_UI_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/ActionDialog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/AdminSignIn.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/Conversation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/Triage.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFeedback/ui/FeedbackFiles.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFeedback/ui/FeedbackUi.cpp
    PARENT_SCOPE)

# Apps/UltraVerify/CMakeLists.txt
# UltraVerify - what is proven of a person or an organisation, by whom and
# until when: one's proofs and who was told, a code to show, the check of a
# code somebody else shows, the way through a check.
#
# Two targets:
#   UltraVerifyCore  static lib: the client of the service (the UltraStore
#                    portal, Server/UltraStorePortal, under /v1/verify), the
#                    check of a shown code without a network, and the picture
#                    of a document prepared before it is sent.
#   UltraVerify      the window. It uses UltraAffiliates' elements - the
#                    section, the form, the line (Apps/UltraAffiliates/ui/
#                    AffiliateUi), as UltraCloud Admin does.
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] UltraVerify - SKIPPED (framework not built)")
    return()
endif()
if(NOT TARGET UltraAccountCore OR NOT TARGET UltraAffiliatesCore)
    message(STATUS "  [−] UltraVerify - SKIPPED (needs UltraAccount and UltraAffiliates: BUILD_ULTRAACCOUNT, BUILD_ULTRAAFFILIATES)")
    return()
endif()
if(NOT TARGET UltraCrypt)
    message(STATUS "  [−] UltraVerify - SKIPPED (UltraCrypt not built)")
    return()
endif()

add_library(UltraVerifyCore STATIC
    core/DocumentPicture.cpp
    core/ShownCode.cpp
    core/VerifyClient.cpp
)
set_target_properties(UltraVerifyCore PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultraverify_core")
target_compile_features(UltraVerifyCore PUBLIC cxx_std_20)
target_include_directories(UltraVerifyCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${ULTRACANVAS_INCLUDE_DIRS})
# UltraCrypt for the signature of a shown code; without libsodium it says that
# it has none, and the window that no code can be checked.
target_link_libraries(UltraVerifyCore PUBLIC UltraAccountCore ${ULTRACANVAS_LIBRARY} UltraCrypt)

add_executable(UltraVerify
    main.cpp
    ui/CoverPicture.cpp
    ui/VerifyCheck.cpp
    ui/VerifyGet.cpp
    ui/VerifyOrganisation.cpp
    ui/VerifyProofs.cpp
    ui/VerifyUi.cpp
    ui/VerifyWindow.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraAffiliates/ui/AffiliateUi.cpp
)
set_target_properties(UltraVerify PROPERTIES ENABLE_EXPORTS ON)

# The window title and --version read the release recorded in
# Docs/UltraVerify/CHANGELOG.md.
target_compile_definitions(UltraVerify PRIVATE
    ULTRAVERIFY_VERSION="${ULTRAVERIFY_VERSION}"
    UCAPP_ICON_PATH="media/appicon/UltraVerify.png")

target_include_directories(UltraVerify PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/Apps/UltraAffiliates/ui)
target_link_libraries(UltraVerify PRIVATE UltraVerifyCore UltraAffiliatesCore ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraVerify PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(UltraVerify PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(UltraVerify PRIVATE cxx_std_20)
set_target_properties(UltraVerify PROPERTIES
    OUTPUT_NAME "UltraVerify"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# One copy per user (UltraCanvasSingleInstance.h).
ultracanvas_single_instance(UltraVerify)

ultracanvas_embed_windows_manifest(UltraVerify)
ultracanvas_embed_app_icon(UltraVerify
    "${CMAKE_SOURCE_DIR}/media/appicon/UltraVerify.png")

install(TARGETS UltraVerify RUNTIME DESTINATION bin)

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraVerify.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraVerify.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraVerify.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] UltraVerify - GUI + core")

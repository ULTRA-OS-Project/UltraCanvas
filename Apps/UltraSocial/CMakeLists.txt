# Apps/UltraSocial/CMakeLists.txt
# UltraSocial — cross-posting to social networks (Docs/UltraSocial/Concept.md).
# Phase 1 builds the headless engine library: account store on UltraDatabase,
# credential vault, compose-once/adapt-per-network composer, and the
# Mastodon / Bluesky / Telegram connectors over UltraNet (+ UltraNetOAuth2).
# The GUI application arrives in a later phase on top of this target.
# Version: 0.2.0 - the format plugins (UltraCanvasAllFormats): a drawing or a 3D model as a post's picture
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

# The engine needs UltraDatabase (store), UltraNet (HTTP/OAuth2), and the
# UltraCanvas core for UltraCanvasJSON.
if(NOT TARGET UltraDatabase)
    message(STATUS "  [−] UltraSocial engine - SKIPPED (UltraDatabase not built)")
    return()
endif()
if(NOT TARGET UltraNet)
    message(STATUS "  [−] UltraSocial engine - SKIPPED (UltraNet not built)")
    return()
endif()

set(ULTRASOCIAL_ENGINE_SOURCES
    engine/UltraSocialTypes.cpp
    engine/UltraSocialComposer.cpp
    engine/UltraSocialStore.cpp
    engine/UltraSocialWebUtil.cpp
    engine/UltraSocialConnector.cpp
    engine/UltraSocialPublisher.cpp
    engine/UltraSocialPaths.cpp
    engine/UltraSocialPictures.cpp
    engine/UltraSocialSettings.cpp
    engine/connectors/UltraSocialMastodonConnector.cpp
    engine/connectors/UltraSocialBlueskyConnector.cpp
    engine/connectors/UltraSocialTelegramConnector.cpp
    engine/connectors/UltraSocialRedditConnector.cpp
    engine/connectors/UltraSocialXConnector.cpp
    engine/connectors/UltraSocialLinkedInConnector.cpp
    engine/connectors/UltraSocialFacebookConnector.cpp
    engine/connectors/UltraSocialDiscordConnector.cpp
)

add_library(UltraSocialEngine STATIC ${ULTRASOCIAL_ENGINE_SOURCES})
set_target_properties(UltraSocialEngine PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultrasocial_engine")
target_compile_features(UltraSocialEngine PUBLIC cxx_std_20)
target_include_directories(UltraSocialEngine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine)
target_link_libraries(UltraSocialEngine PUBLIC UltraDatabase)
# Account credentials live in UltraVault's device-key vault (Argon2id +
# XChaCha20-Poly1305 via UltraCrypt), not in a format of UltraSocial's own.
target_link_libraries(UltraSocialEngine PUBLIC UltraVault)

# The app registrations a build ships as standard (UltraSocialSettings.h).
# Empty by default: the user enters their own once, in Settings. A
# distribution that registered UltraSocial with Reddit / X / LinkedIn passes
# its ids here and nobody is asked.
set(ULTRASOCIAL_REDDIT_CLIENT_ID "" CACHE STRING "Reddit app client id UltraSocial signs in with by default")
set(ULTRASOCIAL_X_CLIENT_ID "" CACHE STRING "X app client id UltraSocial signs in with by default")
set(ULTRASOCIAL_LINKEDIN_CLIENT_ID "" CACHE STRING "LinkedIn app client id UltraSocial signs in with by default")
set(ULTRASOCIAL_LINKEDIN_CLIENT_SECRET "" CACHE STRING "LinkedIn app client secret UltraSocial signs in with by default")
target_compile_definitions(UltraSocialEngine PRIVATE
    ULTRASOCIAL_REDDIT_CLIENT_ID="${ULTRASOCIAL_REDDIT_CLIENT_ID}"
    ULTRASOCIAL_X_CLIENT_ID="${ULTRASOCIAL_X_CLIENT_ID}"
    ULTRASOCIAL_LINKEDIN_CLIENT_ID="${ULTRASOCIAL_LINKEDIN_CLIENT_ID}"
    ULTRASOCIAL_LINKEDIN_CLIENT_SECRET="${ULTRASOCIAL_LINKEDIN_CLIENT_SECRET}")

# UltraCanvasJSON lives in the UltraCanvas core library; UltraNet supplies
# HTTP/OAuth2/sockets through its home, which is the shared core that
# absorbed it or the archive under a static core ("MODULE HOMES" in
# UltraCanvas/CMakeLists.txt). The module before the core: GNU ld resolves
# left to right, and under a static core both are archives.
target_link_libraries(UltraSocialEngine PUBLIC UltraNet)
if(TARGET ${ULTRACANVAS_LIBRARY})
    target_link_libraries(UltraSocialEngine PUBLIC ${ULTRACANVAS_LIBRARY})
endif()
# DataFormats/UltraCanvasJSON.h include root.
target_include_directories(UltraSocialEngine PUBLIC
    ${CMAKE_SOURCE_DIR}/UltraCanvas/include)

message(STATUS "  [✓] UltraSocial engine - ENABLED (target: UltraSocialEngine)")

# ── UltraSocial GUI application ──────────────────────────────────────────────
# The compose window + account wizard on top of the engine. Needs the
# UltraCanvas UI library, built by add_subdirectory(UltraCanvas) before this
# directory, so ${ULTRACANVAS_LIBRARY} / ${ULTRACANVAS_INCLUDE_DIRS} are in
# scope and carry the platform deps as PUBLIC.
if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] UltraSocial GUI app - SKIPPED (UltraCanvas UI library not built)")
    return()
endif()

set(ULTRASOCIAL_UI_SOURCES
    ui/UltraSocialApp.cpp
    ui/UltraSocialAccountWizard.cpp
    ui/UltraSocialComposeView.cpp
    ui/UltraSocialStartPage.cpp
    ui/UltraSocialSettingsDialog.cpp
)

add_executable(UltraSocial main.cpp ${ULTRASOCIAL_UI_SOURCES})
# One copy per user (UltraCanvasSingleInstance.h).
ultracanvas_single_instance(UltraSocial)
target_include_directories(UltraSocial PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)
# Engine before the core: the engine (static) pulls UltraNet_* / JSON symbols
# from the core library, and GNU ld resolves left-to-right, so the provider
# must follow the consumer on the link line.
target_link_libraries(UltraSocial PRIVATE UltraSocialEngine ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(UltraSocial PRIVATE fmt::fmt)
endif()
# Every format plugin of this build, registered before main() with no code
# here: the picture of a post may be a drawing or a 3D model
# (UltraCanvasFileLoader::LoadPictureAs).
if(TARGET UltraCanvasAllFormats)
    target_link_libraries(UltraSocial PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
endif()
target_compile_features(UltraSocial PRIVATE cxx_std_20)
# The version shown in the window title: the first line of
# Docs/UltraSocial/CHANGELOG.md (cmake/UltraCanvasVersion.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/UltraCanvasVersion.cmake")
# One icon everywhere the app is drawn: main.cpp names this same file for the
# window and taskbar icon; UCAPP_ICON_PATH is the fallback the core applies
# when an app sets no icon of its own. The PNG is the 256 px render of
# media/appicon/UltraSocial.svg.
target_compile_definitions(UltraSocial PRIVATE
        ULTRASOCIAL_VERSION="${ULTRASOCIAL_VERSION}"
        UCAPP_ICON_PATH="media/appicon/UltraSocial.png")

# Embed the app icon in the .exe (Windows only): Explorer and the Windows
# taskbar read it off the binary, not from the window.
ultracanvas_embed_app_icon(UltraSocial
        "${CMAKE_SOURCE_DIR}/media/appicon/UltraSocial.png")

# The freedesktop shortcut and the icon it names (`Icon=UltraSocial` is
# resolved through the installed icon themes).
if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(TARGETS UltraSocial RUNTIME DESTINATION bin)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/UltraSocial.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraSocial.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/UltraSocial.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [✓] UltraSocial GUI app - ENABLED (target: UltraSocial)")

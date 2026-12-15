# Apps/ChatCube/CMakeLists.txt
# ChatCube - the ULTRA OS native messenger, on UltraIM. The application is
# the window; the networks are UltraIM provider modules (ChatCube Direct,
# Matrix and Telegram: UltraCanvas/Plugins/UltraIM/direct, matrix and
# telegram, built into <build>/Plugins/UltraIM).
#
# Version: 0.1.12 - ChatCubeAlerts.cpp: the chime and the desktop notification of a new message; UltraMessage
#                   (the bus the notification goes on) where there is one
# Version: 0.1.11 - rlottie built from UltraCanvas/third_party/rlottie where the system has none (Windows, macOS)
# Version: 0.1.10 - ChatCubeKeptChats.cpp: the kept chats on disk, encrypted with UltraCrypt
# Version: 0.1.9 - ChatCubeLottie.cpp: Lottie stickers and animated emoji played through rlottie, when found
# Version: 0.1.8 - ChatCubeFeatures.cpp, ChatCubeEmoji.cpp, ChatCubeLocationWindow.cpp: the feature icons
# Version: 0.1.7 - Android: libChatCube.so with the providers linked in (android/)
# Version: 0.1.6 - ChatCubeGroupWindow.cpp (the group editor)
# Version: 0.1.5 - the Mastodon module built with ChatCube
# Version: 0.1.4 - ChatCubeControls.cpp, ChatCubeProfileWindow.cpp (Edit profile)
# Version: 0.1.3 - ChatCubeSettings.cpp and ChatCubeSettingsWindow.cpp: the Settings window
# Version: 0.1.2 - VideoFX, when it is built, for the preview pictures of videos sent
# Version: 0.1.1 - ChatCubeTheme.cpp
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] ChatCube - SKIPPED (UltraCanvas UI library not built)")
    return()
endif()
if(NOT TARGET UltraIM OR NOT TARGET UltraRTC OR NOT TARGET UltraNet)
    message(STATUS "  [−] ChatCube - SKIPPED (needs UltraIM, UltraRTC and UltraNet)")
    return()
endif()

set(CHATCUBE_SOURCES
    main.cpp
    ui/ChatCubeAlerts.cpp
    ui/ChatCubeSettings.cpp
    ui/ChatCubeSettingsWindow.cpp
    ui/ChatCubeFeatures.cpp
    ui/ChatCubeEmoji.cpp
    ui/ChatCubeLocationWindow.cpp
    ui/ChatCubeLottie.cpp
    ui/ChatCubeKeptChats.cpp
    ui/ChatCubeControls.cpp
    ui/ChatCubeProfileWindow.cpp
    ui/ChatCubeGroupWindow.cpp
    ui/ChatCubeTheme.cpp
    ui/ChatCubeViews.cpp
    ui/ChatCubeWindow.cpp
)

if(ANDROID)
    # On Android the app is a shared library, libChatCube.so, which the
    # activity loads by the manifest's android.app.lib_name
    # (android/AndroidManifest.xml); main.cpp's body is then
    # ultracanvas_app_main(), called by the framework's android_main(), as
    # the demo's is. Nothing is dlopen'ed from outside an APK, and a provider
    # module would carry a second copy of the static core besides: the
    # providers are linked into the library instead and registered with
    # UltraIM at start (android/ChatCubeAndroidProviders.cpp). Telegram
    # (TDLib) and Signal (signal-cli, a Java program ChatCube starts) cannot
    # run on Android and are left out; their buttons are hidden.
    add_library(ChatCube SHARED ${CHATCUBE_SOURCES} android/ChatCubeAndroidProviders.cpp)
    # android/ for the providers' registration; the framework's Android
    # folder for UltraCanvasAndroidPermissions.h (the microphone and camera
    # prompts), which the core does not publish among its headers.
    target_include_directories(ChatCube PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/android
                                                ${CMAKE_SOURCE_DIR}/UltraCanvas/OS/Android)
    foreach(_cc_provider Direct Matrix Mastodon Mattermost Zulip Xmpp Irc)
        if(TARGET UltraIM${_cc_provider}Core)
            target_link_libraries(ChatCube PRIVATE UltraIM${_cc_provider}Core)
            string(TOUPPER "${_cc_provider}" _cc_upper)
            target_compile_definitions(ChatCube PRIVATE CHATCUBE_LINKED_${_cc_upper}=1)
            list(APPEND _cc_linked_providers ${_cc_provider})
        endif()
    endforeach()
    if(NOT TARGET UltraIMDirectCore)
        message(WARNING "ChatCube for Android without ChatCube Direct: UltraDatabase (SQLite) and UltraVault are "
                        "needed - build the sysroot with --with-chatcube and configure with "
                        "-DULTRACANVAS_ENABLE_DATABASE=ON")
    endif()
else()
    add_executable(ChatCube ${CHATCUBE_SOURCES})
    # One copy per user (UltraCanvasSingleInstance.h). An Android activity is
    # one already.
    ultracanvas_single_instance(ChatCube)
    set_target_properties(ChatCube PROPERTIES ENABLE_EXPORTS ON)
endif()

target_include_directories(ChatCube PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)
target_link_libraries(ChatCube PRIVATE ${ULTRACANVAS_LIBRARY} UltraIM UltraRTC UltraNet)
# A new message's notification on the desktop goes on the UltraMessage bus,
# which hands it to the desktop's notification service (ChatCubeAlerts.h);
# without it the chime and the taskbar still tell.
if(TARGET UltraMessage)
    target_link_libraries(ChatCube PRIVATE UltraMessage)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_HAVE_ULTRAMESSAGE=1)
endif()
# The preview picture of a video sent comes from VideoFX; without it, videos
# go without one.
if(TARGET VideoFX)
    target_link_libraries(ChatCube PRIVATE VideoFX)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_HAS_VIDEOFX=1)
endif()
# Telegram's animated stickers and animated emoji (.tgs, Lottie) play
# through rlottie, and its zlib unpacks them. The system's rlottie is used
# where there is one (Linux: librlottie-dev); elsewhere (MSYS2 and Homebrew
# have no package) the copy in UltraCanvas/third_party/rlottie is built
# with ChatCube. -DCHATCUBE_BUNDLED_RLOTTIE=OFF leaves it out: then animated
# stickers show their preview picture or their emoji.
option(CHATCUBE_BUNDLED_RLOTTIE "Build the bundled rlottie when the system has none" ON)
find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(CHATCUBE_RLOTTIE QUIET IMPORTED_TARGET rlottie)
endif()
find_package(ZLIB QUIET)
set(_chatcube_rlottie_src ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/rlottie)
if(NOT ZLIB_FOUND)
    message(STATUS "  ChatCube: zlib NOT FOUND (animated stickers show their preview picture)")
elseif(CHATCUBE_RLOTTIE_FOUND)
    target_link_libraries(ChatCube PRIVATE PkgConfig::CHATCUBE_RLOTTIE ZLIB::ZLIB)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_HAS_RLOTTIE=1)
    message(STATUS "  ChatCube: rlottie ${CHATCUBE_RLOTTIE_VERSION} (animated stickers play)")
elseif(CHATCUBE_BUNDLED_RLOTTIE AND EXISTS ${_chatcube_rlottie_src}/CMakeLists.txt)
    add_subdirectory(${_chatcube_rlottie_src}
                     ${CMAKE_BINARY_DIR}/third_party/rlottie EXCLUDE_FROM_ALL)
    target_link_libraries(ChatCube PRIVATE uc-rlottie ZLIB::ZLIB)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_HAS_RLOTTIE=1)
    message(STATUS "  ChatCube: rlottie BUNDLED third_party/rlottie (animated stickers play)")
else()
    message(STATUS "  ChatCube: rlottie NOT FOUND (animated stickers show their preview picture)")
endif()
# The kept chats are saved encrypted with UltraCrypt; without it they stay
# in memory only.
if(TARGET UltraCrypt)
    target_link_libraries(ChatCube PRIVATE UltraCrypt)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_HAS_ULTRACRYPT=1)
endif()
find_package(Threads REQUIRED)
target_link_libraries(ChatCube PRIVATE Threads::Threads)
target_compile_features(ChatCube PRIVATE cxx_std_20)
# The providers ChatCube talks through are modules: build them with the app
# (on Android they are linked in, above).
if(TARGET UltraIMDirectPlugin AND NOT ANDROID)
    add_dependencies(ChatCube UltraIMDirectPlugin)
    if(TARGET UltraIMMatrixPlugin)
        add_dependencies(ChatCube UltraIMMatrixPlugin)
    endif()
    if(TARGET UltraIMTelegramPlugin)
        add_dependencies(ChatCube UltraIMTelegramPlugin)
    endif()
    if(TARGET UltraIMMastodonPlugin)
        add_dependencies(ChatCube UltraIMMastodonPlugin)
    endif()
    if(TARGET UltraIMMattermostPlugin)
        add_dependencies(ChatCube UltraIMMattermostPlugin)
    endif()
    if(TARGET UltraIMZulipPlugin)
        add_dependencies(ChatCube UltraIMZulipPlugin)
    endif()
    if(TARGET UltraIMSignalPlugin)
        add_dependencies(ChatCube UltraIMSignalPlugin)
    endif()
    if(TARGET UltraIMXmppPlugin)
        add_dependencies(ChatCube UltraIMXmppPlugin)
    endif()
    if(TARGET UltraIMIrcPlugin)
        add_dependencies(ChatCube UltraIMIrcPlugin)
    endif()
    # The local network's discovery (mDNS) is an UltraNet plug-in.
    if(TARGET UltraNetMdnsPlugin)
        add_dependencies(ChatCube UltraNetMdnsPlugin)
    endif()
endif()

# ChatCube versions itself: the number comes from the first line of
# Docs/ChatCube/CHANGELOG.md through cmake/UltraCanvasVersion.cmake.
target_compile_definitions(ChatCube PRIVATE
    CHATCUBE_VERSION="${CHATCUBE_VERSION}"
    UCAPP_ICON_PATH="media/appicon/ChatCube.png"
    $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
)

ultracanvas_embed_windows_manifest(ChatCube)
ultracanvas_embed_app_icon(ChatCube "${CMAKE_SOURCE_DIR}/media/appicon/ChatCube.png")

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(TARGETS ChatCube RUNTIME DESTINATION bin)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/ChatCube.desktop DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/ChatCube.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/ChatCube.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

if(ANDROID)
    string(REPLACE ";" ", " _cc_linked_text "${_cc_linked_providers}")
    message(STATUS "  [✓] ChatCube - ENABLED (Android library libChatCube.so; providers linked in: ${_cc_linked_text})")
else()
    message(STATUS "  [✓] ChatCube - ENABLED (target: ChatCube)")
endif()
message(STATUS "      Version ${CHATCUBE_VERSION} (Docs/ChatCube/CHANGELOG.md)")

# chatcube-peer: a second ChatCube Direct identity on the command line, for
# trying the app and the relay without a second person (peer/main.cpp).
if(TARGET UltraIMDirectCore AND NOT ANDROID)
    add_executable(chatcube-peer peer/main.cpp)
    target_compile_features(chatcube-peer PRIVATE cxx_std_20)
    target_link_libraries(chatcube-peer PRIVATE UltraIMDirectCore)
endif()

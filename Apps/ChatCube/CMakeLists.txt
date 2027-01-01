# Apps/ChatCube/CMakeLists.txt
# ChatCube - the ULTRA OS native messenger, on UltraIM. The application is
# the window; the networks are UltraIM provider modules (ChatCube Direct,
# Matrix and Telegram: UltraCanvas/Plugins/UltraIM/direct, matrix and
# telegram, built into <build>/Plugins/UltraIM).
#
# Version: 0.1.24 - the format plugins (UltraCanvasAllFormats) on a desktop: a drawing or a 3D model as the
#                   profile picture
# Version: 0.1.23 - the terms and the privacy declaration compiled in (cmake/ChatCubeLegalTexts.cmake), and what shows
#                   them: ChatCubeRules.cpp, ChatCubeTermsPage.cpp, ChatCubeLegalWindow.cpp; ChatCubeReportWindow.cpp
# Version: 0.1.22 - rlottie's target is known outside this folder too, for a program made from ChatCube's target
#                   (ULTRACANVAS_EXTRA_DIRS)
# Version: 0.1.21 - ChatCubeCloud.cpp (large files through the ULTRA OS Cloud) and UltraCloud, where there is one
# Version: 0.1.20 - ChatCubeTranslation.cpp (messages translated on this device) and UltraAI's offline translator
# Version: 0.1.19 - ChatCubePeoplePicker.cpp (people to tick) and ChatCubeAddMembersWindow.cpp (Add members)
# Version: 0.1.18 - ChatCubeScreenShare.cpp (the screen shared in a call)
# Version: 0.1.17 - ChatCubeMarkdown.cpp (a message written in Markdown, formatted) and
#                   ChatCubeMessageWindow.cpp (a message whole, in a window of its own)
# Version: 0.1.16 - ChatCubeForwardWindow.cpp (where forwarded messages go)
# Version: 0.1.15 - ChatCubeLinks.cpp (the web addresses in a message's words)
# Version: 0.1.14 - ChatCubeSheet.cpp (menus as sheets on a phone); iOS: iPhone and iPad (the iPad-only
#                   UIDeviceFamily override is gone)
# Version: 0.1.13 - iPadOS: ChatCube.app, iPad only, with the providers linked in (linked/, as on Android)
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
    ui/ChatCubeAddMembersWindow.cpp
    ui/ChatCubeAlerts.cpp
    ui/ChatCubeCloud.cpp
    ui/ChatCubeSettings.cpp
    ui/ChatCubeSettingsWindow.cpp
    ui/ChatCubeSheet.cpp
    ui/ChatCubeFeatures.cpp
    ui/ChatCubeEmoji.cpp
    ui/ChatCubeLocationWindow.cpp
    ui/ChatCubeLinks.cpp
    ui/ChatCubeMarkdown.cpp
    ui/ChatCubeMessageWindow.cpp
    ui/ChatCubePeoplePicker.cpp
    ui/ChatCubeScreenShare.cpp
    ui/ChatCubeLottie.cpp
    ui/ChatCubeKeptChats.cpp
    ui/ChatCubeControls.cpp
    ui/ChatCubeCallDevices.cpp      # the microphone, speaker and camera chosen and tried
    ui/ChatCubeSounds.cpp           # the ring, the calling tone and the other sounds
    ui/ChatCubeProfileWindow.cpp
    ui/ChatCubeGroupWindow.cpp
    ui/ChatCubeUserWindow.cpp
    ui/ChatCubeRules.cpp            # the house rules, a report's reasons, the terms' texts
    ui/ChatCubeTermsPage.cpp        # the terms accepted and the rules ticked, before an ID is made
    ui/ChatCubeLegalWindow.cpp      # the terms and the privacy declaration, to read
    ui/ChatCubeReportWindow.cpp     # somebody reported to the relay's operator
    ui/ChatCubeForwardWindow.cpp
    ui/ChatCubeTheme.cpp
    ui/ChatCubeTranslation.cpp
    ui/ChatCubeViews.cpp
    ui/ChatCubeWindow.cpp
)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ChatCubeLegalTexts.cmake)
chatcube_legal_texts(_cc_legal_texts)
list(APPEND CHATCUBE_SOURCES ${_cc_legal_texts})
unset(_cc_legal_texts)

# Where no module can be loaded at run time - an APK has no folder to load
# from, iOS loads no code at all - the providers are linked into the app and
# registered with UltraIM at start (linked/ChatCubeLinkedProviders.cpp); a
# module would also carry a second copy of the static core. Elsewhere this is
# OFF and they are modules in Plugins/UltraIM, loaded on demand; ON there
# builds the mobile arrangement on the desktop, to try it. Telegram (TDLib)
# and Signal (signal-cli, a Java program ChatCube starts) are never linked:
# they run on neither phone system, and their buttons are hidden.
if(ANDROID OR IOS)
    set(_cc_link_default ON)
else()
    set(_cc_link_default OFF)
endif()
option(CHATCUBE_LINK_PROVIDERS "Link the UltraIM providers into ChatCube instead of loading them as modules"
       ${_cc_link_default})
unset(_cc_link_default)

if(ANDROID)
    # On Android the app is a shared library, libChatCube.so, which the
    # activity loads by the manifest's android.app.lib_name
    # (android/AndroidManifest.xml); main.cpp's body is then
    # ultracanvas_app_main(), called by the framework's android_main(), as
    # the demo's is.
    add_library(ChatCube SHARED ${CHATCUBE_SOURCES})
    # The framework's Android folder for UltraCanvasAndroidPermissions.h (the
    # microphone and camera prompts), which the core does not publish among
    # its headers.
    target_include_directories(ChatCube PRIVATE ${CMAKE_SOURCE_DIR}/UltraCanvas/OS/Android)
elseif(IOS)
    # ChatCube.app, as UltraCanvasDemo.app and UltraFiler.app: main() is the
    # framework's (OS/iOS/UltraCanvasiOSMain.mm), which calls main.cpp's body
    # as ultracanvas_app_main() once UIKit has launched; iPhone and iPad (the
    # shared Info.plist's device families) - a phone gets the compact layout.
    # The system keeps one copy of it: no single-instance lock.
    add_executable(ChatCube MACOSX_BUNDLE ${CHATCUBE_SOURCES})
else()
    add_executable(ChatCube ${CHATCUBE_SOURCES})
    # One copy per user (UltraCanvasSingleInstance.h).
    ultracanvas_single_instance(ChatCube)
    if(NOT CHATCUBE_LINK_PROVIDERS)
        # The provider modules resolve the core's symbols from the program.
        set_target_properties(ChatCube PROPERTIES ENABLE_EXPORTS ON)
    endif()
endif()

set(_cc_linked_providers "")
if(CHATCUBE_LINK_PROVIDERS)
    target_sources(ChatCube PRIVATE linked/ChatCubeLinkedProviders.cpp)
    target_include_directories(ChatCube PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/linked)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_LINKED_PROVIDERS=1)
    foreach(_cc_provider Direct Matrix Mastodon Mattermost Zulip Xmpp Irc)
        if(TARGET UltraIM${_cc_provider}Core)
            target_link_libraries(ChatCube PRIVATE UltraIM${_cc_provider}Core)
            string(TOUPPER "${_cc_provider}" _cc_upper)
            target_compile_definitions(ChatCube PRIVATE CHATCUBE_LINKED_${_cc_upper}=1)
            list(APPEND _cc_linked_providers ${_cc_provider})
        endif()
    endforeach()
    if(NOT TARGET UltraIMDirectCore)
        if(IOS)
            set(_cc_sysroot_hint "build the sysroot with scripts/ios-bootstrap-sysroot.sh --with-chatcube")
        elseif(ANDROID)
            set(_cc_sysroot_hint "build the sysroot with scripts/android-bootstrap-sysroot.sh --with-chatcube")
        else()
            set(_cc_sysroot_hint "install SQLite, libsodium and Opus")
        endif()
        message(WARNING "ChatCube with its providers linked in, but without ChatCube Direct: UltraDatabase (SQLite), "
                        "UltraRTC and UltraVault are needed - ${_cc_sysroot_hint} and configure with "
                        "-DULTRACANVAS_ENABLE_DATABASE=ON")
        unset(_cc_sysroot_hint)
    endif()
endif()

target_include_directories(ChatCube PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)
# Files larger than the relay takes go through the ULTRA OS Cloud
# (ui/ChatCubeCloud.h), by UltraCloud's engine. On a phone the module is off
# (the root CMakeLists.txt), and only its engine is built here, for fetching
# such a file: that needs no account, and signing in to one is still to come.
# Linked before the core library, whose UltraCanvasJSON it needs.
if(NOT TARGET UltraCloud AND CHATCUBE_LINK_PROVIDERS AND TARGET UltraDatabase AND TARGET UltraVault)
    add_subdirectory(${CMAKE_SOURCE_DIR}/UltraCloud ${CMAKE_BINARY_DIR}/UltraCloud EXCLUDE_FROM_ALL)
endif()
if(TARGET UltraCloud)
    target_link_libraries(ChatCube PRIVATE UltraCloud)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_HAVE_ULTRACLOUD=1)
    if(NOT ANDROID AND NOT IOS)
        target_compile_definitions(ChatCube PRIVATE CHATCUBE_CLOUD_SIGN_IN=1)
    endif()
else()
    message(STATUS "  ChatCube: UltraCloud not built (no files larger than 64 MB)")
endif()
target_link_libraries(ChatCube PRIVATE ${ULTRACANVAS_LIBRARY} UltraIM UltraRTC UltraNet)
# The profile picture may be any drawing or 3D model a format plugin reads. A
# phone, where the picture is a photo, is spared their size.
if(TARGET UltraCanvasAllFormats AND NOT ANDROID AND NOT IOS)
    target_link_libraries(ChatCube PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
endif()
# A new message's notification on the desktop goes on the UltraMessage bus,
# which hands it to the desktop's notification service (ChatCubeAlerts.h);
# without it the chime and the taskbar still tell.
if(TARGET UltraMessage)
    target_link_libraries(ChatCube PRIVATE UltraMessage)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_HAVE_ULTRAMESSAGE=1)
endif()
# Translate in a message's menu: UltraAI's offline translator, that one
# adapter alone - it needs the module's headers, neither its registry nor
# another provider. It is in the build whether or not ULTRAAI_ADAPTER_MARIAN
# offers it to the other applications; it brings no language along and
# fetches none by itself. Without UltraAI there is no Translate.
if(TARGET UltraAI AND NOT TARGET UltraAI_AdapterMarian)
    add_subdirectory("${CMAKE_SOURCE_DIR}/UltraAI/adapters/marian"
                     "${CMAKE_CURRENT_BINARY_DIR}/translator" EXCLUDE_FROM_ALL)
endif()
if(TARGET UltraAI_AdapterMarian)
    target_link_libraries(ChatCube PRIVATE UltraAI_AdapterMarian)
    target_compile_definitions(ChatCube PRIVATE CHATCUBE_HAS_TRANSLATION=1)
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
    pkg_check_modules(CHATCUBE_RLOTTIE QUIET IMPORTED_TARGET GLOBAL rlottie)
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
# (on Android and iOS they are linked in, above).
if(TARGET UltraIMDirectPlugin AND NOT CHATCUBE_LINK_PROVIDERS)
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

# ===== ChatCube.app for iPad (Apps/ChatCube/ios/README.md) =====
# The bundle the way UltraFiler's is made (the root CMakeLists.txt): the
# shared Info.plist (the microphone and camera usage strings, all four
# orientations on an iPad), narrowed to the iPad, the bundle identifier under ULTRACANVAS_IOS_BUNDLE_PREFIX
# (all lower case, `<prefix>.chatcube`: the App ID and the App Store Connect record
# are eu.ultraos.chatcube, and App Store Connect refuses an upload whose
# identifier differs from its record even in case alone), the
# privacy manifest, the keys App Store Connect checks, the home screen icon,
# and share/ with what ChatCube opens by path (the list Android's
# android/assets.txt gives; GetResourcesDir() is the bundle's share/). The
# identity, the chats and the settings are in the app's container.
if(IOS)
    set_target_properties(ChatCube PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/UltraCanvas/OS/iOS/packaging/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${ULTRACANVAS_IOS_BUNDLE_PREFIX}.chatcube"
        MACOSX_BUNDLE_BUNDLE_NAME "ChatCube"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${CHATCUBE_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${CHATCUBE_VERSION}"
        XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO")
    ultracanvas_ios_privacy_manifest(ChatCube)
    ultracanvas_ios_bundle_keys(ChatCube)
    ultracanvas_ios_app_icon(ChatCube "${CMAKE_SOURCE_DIR}/media/appicon/ChatCube.png")
    # ChatCube Direct reaches the other person straight over the local
    # network when both are on it (ICE host candidates): iOS asks first, with
    # this sentence.
    add_custom_command(TARGET ChatCube POST_BUILD
        COMMAND plutil -replace NSLocalNetworkUsageDescription -string
            "ChatCube connects straight to the people you chat with when they are on the same network."
            "$<TARGET_BUNDLE_DIR:ChatCube>/Info.plist"
        VERBATIM)
    foreach(_cc_dir IN ITEMS media/fonts media/icons media/appicon)
        if(EXISTS "${CMAKE_SOURCE_DIR}/${_cc_dir}")
            add_custom_command(TARGET ChatCube POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CMAKE_SOURCE_DIR}/${_cc_dir}"
                    "$<TARGET_BUNDLE_DIR:ChatCube>/share/${_cc_dir}"
                VERBATIM)
        endif()
    endforeach()
    unset(_cc_dir)
    # Its own translations, not every application's (cmake/UltraCanvasLocale.cmake).
    ultracanvas_bundle_locale(ChatCube
        DESTINATION "$<TARGET_BUNDLE_DIR:ChatCube>/share/media/locale")
endif()

string(REPLACE ";" ", " _cc_linked_text "${_cc_linked_providers}")
if(ANDROID)
    message(STATUS "  [✓] ChatCube - ENABLED (Android library libChatCube.so; providers linked in: ${_cc_linked_text})")
elseif(IOS)
    message(STATUS "  [✓] ChatCube - ENABLED (ChatCube.app for iPad; providers linked in: ${_cc_linked_text})")
elseif(CHATCUBE_LINK_PROVIDERS)
    message(STATUS "  [✓] ChatCube - ENABLED (target: ChatCube; providers linked in: ${_cc_linked_text})")
else()
    message(STATUS "  [✓] ChatCube - ENABLED (target: ChatCube)")
endif()
unset(_cc_linked_text)
message(STATUS "      Version ${CHATCUBE_VERSION} (Docs/ChatCube/CHANGELOG.md)")

# chatcube-peer: a second ChatCube Direct identity on the command line, for
# trying the app and the relay without a second person (peer/main.cpp).
# Not on a phone or a tablet, which run no command-line program.
if(TARGET UltraIMDirectCore AND NOT ANDROID AND NOT IOS)
    add_executable(chatcube-peer peer/main.cpp)
    target_compile_features(chatcube-peer PRIVATE cxx_std_20)
    target_link_libraries(chatcube-peer PRIVATE UltraIMDirectCore)
endif()

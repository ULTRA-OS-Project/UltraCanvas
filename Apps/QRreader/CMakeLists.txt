# Apps/QRreader/CMakeLists.txt
# QRreader - the QR codes of a picture: an opened, dropped or pasted one is
# shown with its codes outlined, and the link in a code is shown and opened.
# On Android it is libQRreader.so, the library its APK's activity loads
# (android/); on iOS QRreader.app (ios/); both also scan with the camera.
# Version: 0.2.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] QRreader - SKIPPED (framework not built)")
    return()
endif()

# What a code's content is and whether it can be opened, with no window, for
# Tests/QRreaderTests.cpp.
add_library(QRreaderCore STATIC core/QRContent.cpp)
target_include_directories(QRreaderCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(QRreaderCore PUBLIC cxx_std_20)

# The framework reads QR codes with zbar and builds without it as well. A
# QRreader that can read none is worth nothing, so then there is no app.
if(NOT ZBAR_FOUND)
    message(STATUS "  [−] QRreader - SKIPPED (zbar not found: the framework reads no QR codes)")
    return()
endif()

# The window: apart from main.cpp, so that its test can open it.
add_library(QRreaderUi STATIC
    ui/PictureReader.cpp
    ui/QRPictureView.cpp
    ui/QRViewfinder.cpp
    ui/QRreaderWindow.cpp
)
target_include_directories(QRreaderUi PUBLIC
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)
target_link_libraries(QRreaderUi PUBLIC QRreaderCore ${ULTRACANVAS_LIBRARY})
target_compile_features(QRreaderUi PUBLIC cxx_std_20)
# The window title and --version read the release recorded in
# Docs/QRreader/CHANGELOG.md.
target_compile_definitions(QRreaderUi PUBLIC QRREADER_VERSION="${QRREADER_VERSION}")

if(ANDROID)
    # Linked into the shared library the activity loads.
    set_target_properties(QRreaderCore QRreaderUi PROPERTIES POSITION_INDEPENDENT_CODE ON)
    add_library(QRreader SHARED main.cpp)
    target_include_directories(QRreader PRIVATE ${CMAKE_SOURCE_DIR}/UltraCanvas/OS/Android)
elseif(IOS)
    add_executable(QRreader MACOSX_BUNDLE main.cpp)
else()
    add_executable(QRreader main.cpp)
    # Export dynamic symbols so on-demand plugin modules resolve core symbols
    # when the core is linked statically, as the other applications do.
    set_target_properties(QRreader PROPERTIES ENABLE_EXPORTS ON)
endif()

target_link_libraries(QRreader PRIVATE QRreaderUi ${ULTRACANVAS_LIBRARY})
if(TARGET fmt::fmt)
    target_link_libraries(QRreader PRIVATE fmt::fmt)
endif()
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(QRreader PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(QRreader PRIVATE cxx_std_20)

# One icon everywhere the app is drawn: main.cpp names the same file for the
# window, and the core falls back to UCAPP_ICON_PATH when an app sets none.
target_compile_definitions(QRreader PRIVATE
    UCAPP_ICON_PATH="media/appicon/QRreader.png")

ultracanvas_embed_windows_manifest(QRreader)
ultracanvas_embed_app_icon(QRreader
    "${CMAKE_SOURCE_DIR}/media/appicon/QRreader.png")

# The iOS app bundle (UltraCanvas/OS/iOS/README.md), made as UltraFiler's is:
# the shared Info.plist, the bundle identifier under
# ULTRACANVAS_IOS_BUNDLE_PREFIX, the privacy manifest, the keys App Store
# Connect checks, the home screen icon, and share/ with what the window reads
# (GetResourcesDir() is the bundle's share/).
if(IOS)
    set_target_properties(QRreader PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/UltraCanvas/OS/iOS/packaging/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${ULTRACANVAS_IOS_BUNDLE_PREFIX}.QRreader"
        MACOSX_BUNDLE_BUNDLE_NAME "QRreader"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${QRREADER_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${QRREADER_VERSION}"
        XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO")
    # What only this app's Info.plist says: why it wants the camera, and that
    # it opens pictures - so the Files app, Mail and others offer it for one.
    # They hand it a copy (scene:openURLContexts: in UltraCanvasiOSMain.mm).
    # The blanks in the JSON are needed: CMake quotes a word for the shell when
    # it has one, and unquoted the shell expands the braces.
    add_custom_command(TARGET QRreader POST_BUILD
        COMMAND plutil -replace NSCameraUsageDescription -string
            "The camera shows the QR code you want to read. Nothing is recorded."
            "$<TARGET_BUNDLE_DIR:QRreader>/Info.plist"
        COMMAND plutil -replace CFBundleDocumentTypes -json
            "[{\"CFBundleTypeName\": \"Picture\", \"CFBundleTypeRole\": \"Viewer\", \"LSHandlerRank\": \"Alternate\", \"LSItemContentTypes\": [\"public.image\"]}]"
            "$<TARGET_BUNDLE_DIR:QRreader>/Info.plist"
        COMMAND plutil -replace LSSupportsOpeningDocumentsInPlace -bool NO
            "$<TARGET_BUNDLE_DIR:QRreader>/Info.plist"
        VERBATIM)
    ultracanvas_ios_privacy_manifest(QRreader)
    ultracanvas_ios_bundle_keys(QRreader)
    ultracanvas_ios_app_icon(QRreader "${CMAKE_SOURCE_DIR}/media/appicon/QRreader.png")
    foreach(_uc_dir IN ITEMS media/fonts media/icons)
        add_custom_command(TARGET QRreader POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_SOURCE_DIR}/${_uc_dir}"
                "$<TARGET_BUNDLE_DIR:QRreader>/share/${_uc_dir}"
            VERBATIM)
    endforeach()
    unset(_uc_dir)
    add_custom_command(TARGET QRreader POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_BUNDLE_DIR:QRreader>/share/media/appicon"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/media/appicon/QRreader.png"
            "$<TARGET_BUNDLE_DIR:QRreader>/share/media/appicon/QRreader.png"
        VERBATIM)
    # Its own translations, not every application's (cmake/UltraCanvasLocale.cmake).
    ultracanvas_bundle_locale(QRreader
        DESTINATION "$<TARGET_BUNDLE_DIR:QRreader>/share/media/locale")
endif()

if(NOT ANDROID AND NOT IOS)
    install(TARGETS QRreader RUNTIME DESTINATION bin)
endif()

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/QRreader.desktop
            DESTINATION share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/QRreader.png
            DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/media/appicon/QRreader.svg
            DESTINATION share/icons/hicolor/scalable/apps)
endif()

message(STATUS "  [+] QRreader ${QRREADER_VERSION}")

# Apps/MobilePC/CMakeLists.txt
# MobilePC - UltraDesktop on a TV or monitor, run by an Android phone. An
# Android app only: libMobilePC.so, which UltraCanvasActivity loads (its
# manifest's android.app.lib_name), carrying UltraDesktop and the
# applications its Apps window starts, all in one process, on the
# framework's desktop mode (UltraCanvas/OS/Android/UltraCanvasAndroidDesktop.h).
#
# The applications are compiled in from their own folders, each one when the
# core has the widgets it needs, and started by the entry its own main() uses
# (MobilePCHostedApps.cpp); Texter's window manager is in TexterWindowManager.h
# for that.
#
# Version: 0.3.0 - the Vector plug-in: ArtCreator opens and saves drawings
# Version: 0.2.0 - UltraFiler
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

if(NOT ANDROID)
    message(STATUS "  [−] MobilePC - SKIPPED (an Android app: configure with the NDK's toolchain)")
    return()
endif()
if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] MobilePC - SKIPPED (UltraCanvas UI library not built)")
    return()
endif()

set(_mpc_root ${CMAKE_SOURCE_DIR}/Apps)
set(_mpc_desktop ${_mpc_root}/UltraDesktop/ui)

add_library(MobilePC SHARED
    main.cpp
    MobilePCControlPad.cpp
    MobilePCHostedApps.cpp
    # UltraDesktop, as its own target builds it (Apps/UltraDesktop), less its
    # main.cpp: MobilePC makes the desktop window itself.
    ${_mpc_desktop}/UltraDesktopAppCatalogue.cpp
    ${_mpc_desktop}/UltraDesktopAppCategories.cpp
    ${_mpc_desktop}/UltraDesktopAppStarter.cpp
    ${_mpc_desktop}/UltraDesktopBluetoothPanel.cpp
    ${_mpc_desktop}/UltraDesktopCategoryBoard.cpp
    ${_mpc_desktop}/UltraDesktopClipboardPanel.cpp
    ${_mpc_desktop}/UltraDesktopClockPanel.cpp
    ${_mpc_desktop}/UltraDesktopDevicePanel.cpp
    ${_mpc_desktop}/UltraDesktopPanelTheme.cpp
    ${_mpc_desktop}/UltraDesktopPopupPanel.cpp
    ${_mpc_desktop}/UltraDesktopSettings.cpp
    ${_mpc_desktop}/UltraDesktopStickerboard.cpp
    ${_mpc_desktop}/UltraDesktopDesktopIcons.cpp
    ${_mpc_desktop}/UltraDesktopTasksWindow.cpp
    ${_mpc_desktop}/UltraDesktopVolumePanel.cpp
    ${_mpc_desktop}/UltraDesktopTrafficPanel.cpp
    ${_mpc_desktop}/UltraDesktopWifiPanel.cpp
    ${_mpc_desktop}/UltraDesktopWindow.cpp
    ${_mpc_desktop}/UltraDesktopWindowPreviews.cpp
)

# The framework's Android folder for UltraCanvasAndroidDesktop.h, which the
# core does not publish among its headers (ChatCube does the same for the
# permission prompts).
target_include_directories(MobilePC PRIVATE
    ${ULTRACANVAS_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${_mpc_desktop}
    ${CMAKE_SOURCE_DIR}/UltraCanvas/OS/Android)

target_link_libraries(MobilePC PRIVATE ${ULTRACANVAS_LIBRARY})
# The Vector plug-in: SVG, AI, DXF, DWG, EMF, WMF, ODG for ArtCreator's Open
# and Save and for UltraFiler's Edit in ArtCreator. Linking it defines
# ULTRACANVAS_HAS_VECTOR_PLUGIN, so main.cpp registers it, as ArtCreator's
# own main() does. Only this one: the other format plug-ins have not been
# built for Android yet.
if(TARGET UltraCanvasVectorPlugin)
    target_link_libraries(MobilePC PRIVATE UltraCanvasVectorPlugin)
endif()
# The clipboard history UltraDesktop records and its quick panel shows.
if(TARGET UltraClipboardHistory)
    target_link_libraries(MobilePC PRIVATE UltraClipboardHistory)
endif()
if(TARGET fmt::fmt)
    target_link_libraries(MobilePC PRIVATE fmt::fmt)
endif()
target_compile_features(MobilePC PRIVATE cxx_std_20)

# MobilePC versions itself (Docs/MobilePC/CHANGELOG.md); UltraDesktop keeps
# its own number, which its About shows.
target_compile_definitions(MobilePC PRIVATE
    MOBILEPC_VERSION="${MOBILEPC_VERSION}"
    ULTRADESKTOP_VERSION="${ULTRADESKTOP_VERSION}"
    UCAPP_ICON_PATH="media/appicon/MobilePC.png"
    $<$<CONFIG:Debug>:ULTRACANVAS_DEBUG=1>
)

# ===== THE HOSTED APPLICATIONS =====
get_property(_mpc_widgets GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
set(_mpc_apps "")

# Texter: every source but its main.cpp; its windows are kept by
# TexterWindowManager.h, as its main() keeps them.
target_sources(MobilePC PRIVATE
    ${_mpc_root}/Texter/UltraCanvasTextEditorTranslate.cpp
    ${_mpc_root}/Texter/UltraCanvasTextEditor.cpp
    ${_mpc_root}/Texter/UltraCanvasTextEditorHelpers.cpp
    ${_mpc_root}/Texter/UltraCanvasTextEditorDialogs.cpp
    ${_mpc_root}/Texter/UltraCanvasTextEditorInfoFileStatistics.cpp
    ${_mpc_root}/Texter/UltraCanvasTextEditorSpellCheck.cpp
    ${_mpc_root}/Texter/UltraCanvasMarkdownSpellRanges.cpp
    ${_mpc_root}/Texter/UltraCanvasEncoding.cpp
    ${_mpc_root}/Texter/UltraCanvasSearchBar.cpp)
target_include_directories(MobilePC PRIVATE ${_mpc_root}/Texter)
target_compile_definitions(MobilePC PRIVATE MOBILEPC_WITH_TEXTER=1
                           ULTRATEXTER_VERSION="${ULTRATEXTER_VERSION}")
list(APPEND _mpc_apps Texter)

if("MediaViewer" IN_LIST _mpc_widgets)
    target_sources(MobilePC PRIVATE ${_mpc_root}/UltraViewer/UltraViewerWindow.cpp)
    target_include_directories(MobilePC PRIVATE ${_mpc_root}/UltraViewer)
    target_compile_definitions(MobilePC PRIVATE MOBILEPC_WITH_ULTRAVIEWER=1
                               ULTRAVIEWER_VERSION="${ULTRAVIEWER_VERSION}")
    list(APPEND _mpc_apps UltraViewer)
endif()

if("ColorPaletteManager" IN_LIST _mpc_widgets)
    target_sources(MobilePC PRIVATE
        ${_mpc_root}/UltraPaint/UltraPaintWindow.cpp
        ${_mpc_root}/UltraPaint/UltraPaintTools.cpp
        ${_mpc_root}/UltraPaint/UltraPaintFilters.cpp
        ${_mpc_root}/UltraPaint/UltraPaintDialogs.cpp
        ${_mpc_root}/UltraPaint/UltraPaintSettingsDialog.cpp)
    target_include_directories(MobilePC PRIVATE ${_mpc_root}/UltraPaint)
    target_compile_definitions(MobilePC PRIVATE MOBILEPC_WITH_ULTRAPAINT=1
                               ULTRAPAINT_VERSION="${ULTRAPAINT_VERSION}")
    if(TARGET UltraClipboardHistory)
        target_compile_definitions(MobilePC PRIVATE ULTRAPAINT_HAVE_CLIPBOARD_HISTORY=1)
    endif()
    list(APPEND _mpc_apps UltraPaint)
endif()

if("ColorPaletteManager" IN_LIST _mpc_widgets AND "VectorCanvas" IN_LIST _mpc_widgets)
    target_sources(MobilePC PRIVATE
        ${_mpc_root}/ArtCreator/ArtCreatorWindow.cpp
        ${_mpc_root}/ArtCreator/ArtCreatorCommands.cpp
        ${_mpc_root}/ArtCreator/ArtCreatorTools.cpp
        ${_mpc_root}/ArtCreator/ArtCreatorDialogs.cpp
        ${_mpc_root}/ArtCreator/ArtCreatorIcon.cpp
        ${_mpc_root}/ArtCreator/ArtCreatorPictureEffects.cpp)
    target_include_directories(MobilePC PRIVATE ${_mpc_root}/ArtCreator)
    target_compile_definitions(MobilePC PRIVATE MOBILEPC_WITH_ARTCREATOR=1
                               ARTCREATOR_VERSION="${ARTCREATOR_VERSION}")
    list(APPEND _mpc_apps ArtCreator)
endif()

# UltraFiler: every source but its main.cpp. Its remote drives (UltraCloud)
# and RAM discs (VirtualFS) are left out - the "+ Drive" button says this build
# adds none - and so is the elevated "Delete as administrator" helper, which
# Android has no way to start.
if("MediaViewer" IN_LIST _mpc_widgets)
    target_sources(MobilePC PRIVATE
        ${_mpc_root}/UltraFiler/UltraFilerWindow.cpp
        ${_mpc_root}/UltraFiler/UltraFilerSettingsDialog.cpp
        ${_mpc_root}/UltraFiler/UltraFilerPrompt.cpp
        ${_mpc_root}/UltraFiler/UltraFilerRunWindowsDialog.cpp
        ${_mpc_root}/UltraFiler/UltraFilerFindTextDialog.cpp
        ${_mpc_root}/UltraFiler/UltraFilerFolderExport.cpp
        ${_mpc_root}/UltraFiler/UltraFilerPropertiesDialogs.cpp
        ${_mpc_root}/UltraFiler/UltraFilerShare.cpp
        ${_mpc_root}/UltraFiler/UltraFilerRemoteDrives.cpp
        ${_mpc_root}/UltraFiler/UltraFilerDeviceProvider.cpp
        ${_mpc_root}/UltraFiler/UltraFilerConnectionLogWindow.cpp
        ${_mpc_root}/UltraFiler/UltraFilerRamDisks.cpp
        ${_mpc_root}/UltraFiler/UltraFilerRamDiskDialog.cpp)
    target_include_directories(MobilePC PRIVATE ${_mpc_root}/UltraFiler)
    target_compile_definitions(MobilePC PRIVATE MOBILEPC_WITH_ULTRAFILER=1
                               ULTRAFILER_VERSION="${ULTRAFILER_VERSION}")
    list(APPEND _mpc_apps UltraFiler)
endif()

string(REPLACE ";" ", " _mpc_apps_text "${_mpc_apps}")
if(TARGET UltraCanvasVectorPlugin)
    set(_mpc_vector "drawings open and save (Vector plugin)")
else()
    set(_mpc_vector "no Vector plugin: ArtCreator draws but opens and saves nothing")
endif()
message(STATUS "  [✓] MobilePC - ENABLED (Android library libMobilePC.so; with UltraDesktop and ${_mpc_apps_text})")
message(STATUS "      Version ${MOBILEPC_VERSION} (Docs/MobilePC/CHANGELOG.md); ${_mpc_vector}")

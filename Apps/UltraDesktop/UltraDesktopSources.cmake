# Apps/UltraDesktop/UltraDesktopSources.cmake
# The desktop's sources, less its main.cpp, for every target that builds
# them: UltraDesktop itself and MobilePC (Apps/MobilePC), which carries the
# desktop inside its Android library and makes the desktop window itself.
# One list, so a new file reaches both - a list of MobilePC's own once left
# out a new panel and libMobilePC.so did not link.
#
# Defines ULTRADESKTOP_UI_DIR and ULTRADESKTOP_UI_SOURCES (absolute paths).
# A new source goes here, not into either CMakeLists.txt.
#
# Author: UltraCanvas Framework / ULTRA OS

set(ULTRADESKTOP_UI_DIR ${CMAKE_CURRENT_LIST_DIR}/ui)
set(ULTRADESKTOP_UI_SOURCES
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopAppCatalogue.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopAppCategories.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopAppProperties.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopAppStarter.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopApplicationMemory.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopBluetoothPanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopCardContent.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopCardDialogs.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopCategoryBoard.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopClipboardPanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopClockPanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopDevicePanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopDock.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopEarthArchive.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopEarthMovie.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopEarthPlayer.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopEdgeBar.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopHidingBar.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopPanelRow.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopLiveWallpaper.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopPanelTheme.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopPopupPanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopProgramNumbers.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopSettings.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopStickerboard.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopSystemReading.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopDesktopIcons.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopTasksWindow.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopVolumePanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWallpaperPictures.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWeatherPanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWidgetBoard.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopToolbarClock.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopClockSettings.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopCountries.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopCurrencies.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopNewsSources.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopRadio.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopEarthTiles.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWidgetFeeds.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWidgetHub.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWidgetViews.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopTrayPanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWifiPanel.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWindow.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWindowPreviews.cpp
    ${ULTRADESKTOP_UI_DIR}/UltraDesktopWindowSwitcher.cpp
)

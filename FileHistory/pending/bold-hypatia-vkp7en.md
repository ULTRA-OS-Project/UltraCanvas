## Apps/UOSSettings/ui/UOSSettingsPictures.cpp
the dock: when it is seen, its icons' size, under the pointer, the names

## Apps/UOSSettings/ui/UOSSettingsPictures.h
the dock: when it is seen, its icons' size, under the pointer, the names

## Apps/UOSSettings/ui/UOSSettingsWindow.cpp
Desktop > Dock: when it is seen, its icons' size, how far they grow under the pointer, the names over them

## Apps/UOSSettings/ui/UOSSettingsWindow.h
Desktop > Dock (BuildDockPage)

## Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
dock (DockSettings)

## Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
taskbarShow (kBarShows, the dock's too)

## Apps/UltraDesktop/ui/UltraDesktopSettings.h
dock (DockSettings): the dock's size, how far its icons grow under the pointer, their names, and when it is seen

## Apps/UltraDesktop/ui/UltraDesktopSettings.h
taskbarShow: the taskbar hides as the dock does (kBarShows, IsBarShow, BarShowLabel)

## Apps/UltraDesktop/ui/UltraDesktopWindow.cpp
the dock is a window of its own (UltraDesktopDock): the windows leave it its own height or nothing, and its icons grow under the pointer

## Apps/UltraDesktop/ui/UltraDesktopWindow.cpp
the taskbar hides as the dock does (DesktopSettings::taskbarShow, UltraDesktopHidingBar); the desktop icons, the notes and the boards keep clear of a dock and of such a taskbar

## Apps/UltraDesktop/ui/UltraDesktopWindow.h
the dock is a window of its own (DeskScreen::dock, UltraDesktopDock), its look and when it is seen in the Dock menu (DockItems); CheckDock: what is in front of it

## Apps/UltraDesktop/ui/UltraDesktopWindow.h
the taskbar hides as the dock does (DeskScreen::hidingTaskbar, UltraDesktopHidingBar), chosen in the Taskbar menu (TaskbarItems); EdgeBar, CheckEdgeBar: the one or the other; RoomOverWorkArea, FreeWorkArea

## Tests/PopupOwnWindowTest.cpp
a standing popup (a dock): above the other windows and under the menus, closed by nothing but its owner, the pointer taken only where its input region says

## Tests/UltraDesktopAppCategoriesTest.cpp
the dock's settings (DockSettings) across a save, and the height it is left

## UltraCanvas/OS/Linux/UltraCanvasLinuxWindow.cpp
a standing popup: _NET_WM_WINDOW_TYPE_DOCK, a visual with transparency, the input shape

## UltraCanvas/OS/Linux/UltraCanvasLinuxWindow.h
a standing popup is a dock to the window manager, transparent where a compositing manager runs; SetNativeInputRegion

## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandWindow.cpp
a standing popup is a layer surface over the windows; the input region; the panels, menus and tooltips of a desktop with reserved edges are where they belong, not moved aside by those; a hidden one has no role, so a compositor that configures it once more does not end the program; one that grows says its size, and a menu is not cut to the pixel it was made with

## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandWindow.h
a standing popup is a layer surface over the windows; SetNativeInputRegion

## UltraCanvas/OS/MSWindows/UltraCanvasWindowsWindow.cpp
a standing popup is shown with its pixels' own transparency (ShowLayeredSurface) instead of being cut to an outline

## UltraCanvas/OS/MSWindows/UltraCanvasWindowsWindow.h
a standing popup (a dock) is a layered window: soft edges (ShowsTransparency) and a pointer region of its own (SetNativeInputRegion)

## UltraCanvas/core/UltraCanvasButton.cpp
SetIconScale

## UltraCanvas/core/UltraCanvasToolbar.cpp
2027-01-01 - magnification: the items grow under the pointer

## UltraCanvas/core/UltraCanvasWindow.cpp
standing popups: under the menus, closed by their owner alone, cut anew as they change; a popup's window takes the pointer where its input region says

## UltraCanvas/include/UltraCanvasButton.h
SetIconScale: the icon larger for the moment, without a new layout

## UltraCanvas/include/UltraCanvasToolbar.h
2027-01-01 - the items grow under the pointer (enableMagnification, which did nothing); Magnify, IsMagnified, GetItemRestBounds

## UltraCanvas/include/UltraCanvasUIElement.h
PopupElementSettings::standing: a popup that stays open, a part of its window (a dock)

## UltraCanvas/include/UltraCanvasWindow.h
WindowConfig::standing: a popup's window that stands above the other programs' windows; SetPopupInputRegion, ShowsTransparency, TakesInputRegion

## Apps/UltraDesktop/ui/UltraDesktopDock.cpp
icons that shrink (Fit); the window, the pointer and the hiding are in UltraDesktopEdgeBar

## Apps/UltraDesktop/ui/UltraDesktopDock.h
the icons shrink where there are too many for the screen; its window and its hiding are UltraDesktopEdgeBar's

## Tests/UltraDesktopDockTest.cpp
icons that shrink; the taskbar that hides

## Apps/UOSSettings/ui/UOSSettingsPictures.h
## Apps/UOSSettings/ui/UOSSettingsPictures.cpp
TaskbarShown: when the taskbar is seen

## Apps/UOSSettings/ui/UOSSettingsWindow.h
## Apps/UOSSettings/ui/UOSSettingsWindow.cpp
Desktop > Taskbar: Visibility (taskbarShow), the dock's three choices for the taskbar

## Tests/UOSSettingsPicturesTest.cpp
the pictures of the dock's settings and of when the taskbar is seen

## Tests/UltraDesktopAppCategoriesTest.cpp
when the taskbar is seen (taskbarShow) across a save

## Tests/DesktopShellTests.cmake
WindowsLayeredPixelsTest

## Apps/UltraDesktop/UltraDesktopSources.cmake
the dock and the taskbar that hides (UltraDesktopDock, UltraDesktopEdgeBar, UltraDesktopHidingBar)

## Tests/ButtonIconPixelTest.cpp
SetIconScale: a larger icon, and a larger letter where there is none

## UltraCanvas/core/UltraCanvasButton.cpp
## UltraCanvas/include/UltraCanvasButton.h
SetIconScale: without an icon the text grows

## Apps/UltraDesktop/ui/UltraDesktopDock.cpp
## Tests/UltraDesktopDockTest.cpp
symbols and letters in the dock's ink rise over the dock with the dock's ground under them

## Apps/UltraDesktop/ui/UltraDesktopDock.cpp
the name over an icon has the theme's corners

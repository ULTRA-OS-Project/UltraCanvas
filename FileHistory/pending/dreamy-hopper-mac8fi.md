## UltraCanvas/include/UltraCanvasCommonTypes.h
## UltraCanvas/include/UltraCanvasImageCursorCache.h
## UltraCanvas/OS/Linux/UltraCanvasLinuxCursor.cpp
## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandCursor.cpp
## UltraCanvas/OS/MSWindows/UltraCanvasWindowsCursor.cpp
## UltraCanvas/OS/MacOS/UltraCanvasMacOSCursor.mm
## UltraCanvas/OS/WASM/UltraCanvasWASMApplication.cpp
## UltraCanvas/core/UltraCanvasEmbeddedWindowManager.cpp
UCMouseCursor::Eyedropper, drawn from media/lib/cursor/color-picker (kEyedropperCursorPng and its hotspot)

## UltraCanvas/core/UltraCanvasColorPicker.cpp
## UltraCanvas/include/UltraCanvasColorPicker.h
the screen pick shows UCMouseCursor::Eyedropper instead of loading the picture itself

## Apps/UltraPaint/UltraPaintTools.cpp
the eyedropper tool's pointer is UCMouseCursor::Eyedropper

## UltraCanvas/include/UltraCanvasCommonTypes.h
HSV() rounds each channel instead of cutting it off: RGB -> HSV -> RGB is exact

## UltraCanvas/include/UltraCanvasWindow.h
## UltraCanvas/core/UltraCanvasWindow.cpp
## UltraCanvas/core/UltraCanvasApplication.cpp
HoldMouseCursor / ReleaseMouseCursor: one pointer over the whole window; the hover code asks MouseCursorOver

## UltraCanvas/core/UltraCanvasColorPicker.cpp
## UltraCanvas/include/UltraCanvasColorPicker.h
the screen pick holds the eyedropper over the window (HoldMouseCursor) instead of setting it again on every move; SetWindow ends a pick

## UltraCanvas/core/UltraCanvasColorPicker.cpp
## UltraCanvas/include/UltraCanvasColorPicker.h
the pick's event filter is on the window only while a pick runs: it stayed there, and was called with a freed picker

## UltraCanvas/include/UltraCanvasWindow.h
## UltraCanvas/core/UltraCanvasWindow.cpp
event filters may come and go while they run (HandleEventFilters goes through shared filters, not the live list)

## UltraCanvas/core/UltraCanvasFilerWidget.cpp
## UltraCanvas/include/UltraCanvasFilerWidget.h
SetWindow: the compress dialog's key filter, a drag and the captured mouse go when the display leaves its window; they called the freed display

## UltraCanvas/core/UltraCanvasUIElement.cpp
SetWindow gives back the drag overlay the element drew over the window it leaves

## UltraCanvas/core/UltraCanvasImageViewer.cpp
## UltraCanvas/include/UltraCanvasImageViewer.h
the viewer closes its window when it is destroyed

## UltraCanvas/core/UltraCanvasSlideShowPlayer.cpp
## UltraCanvas/include/UltraCanvasSlideShowPlayer.h
SlideShowWindows let go of during a show closes its windows

## UltraCanvas/core/UltraCanvasSettingsPageKit.cpp
## UltraCanvas/include/UltraCanvasSettingsPageKit.h
UltraCanvasSettingsWindow let go of while it is open closes its window

## UltraCanvas/core/UltraCanvasAudioPlayerElement.cpp
## UltraCanvas/core/UltraCanvasAudioRecorderElement.cpp
## UltraCanvas/core/UltraCanvasVideoPlayerElement.cpp
## UltraCanvas/core/UltraCanvasVideoRecorderElement.cpp
## UltraCanvas/core/UltraCanvasMediaViewer.cpp
## UltraCanvas/core/UltraCanvasLocalisationEditor.cpp
## UltraCanvas/core/UltraCanvasDocumentNavigator.cpp
## UltraCanvas/core/UltraCanvasScriptWindow.cpp
a dialog's answer does not reach an element that is gone

## UltraCanvas/core/UltraCanvasFilerWidget.cpp
## UltraCanvas/include/UltraCanvasFilerWidget.h
an open question closes with the display, unanswered

## UltraCanvas/core/UltraCanvasApplication.cpp
DispatchEvent: a closed window gets no more events

## Apps/DemoApp/UltraCanvasAlbumExamples.cpp
the window a picture, video or piece of music opened closes with the page

## Apps/DemoApp/UltraCanvasDemo.cpp
Escape in a source or documentation window closes that window

## Apps/DemoApp/UltraCanvasWYSIWYGExamples.cpp
the file dialogs' answers check that the page is still there

## Apps/UltraOffice/UltraOfficePresentationHost.cpp
the end of a show does nothing once the tab is closed

## Apps/UltraDesktop/ui/UltraDesktopWidgetBoard.cpp
## Apps/UltraDesktop/ui/UltraDesktopWidgetBoard.h
Later: a task left over does nothing once the board is gone

## Apps/ArtCreator/ArtCreatorWindow.cpp
## Apps/ArtCreator/ArtCreatorWindow.h
lifeToken: the timers after a page is moved or added do nothing once the window has closed

## Tests/OwnerGoesBeforeWindowTest.cpp
new: what opened a window is destroyed while the window is up

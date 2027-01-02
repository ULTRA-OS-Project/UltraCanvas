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

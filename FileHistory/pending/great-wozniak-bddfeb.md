## UltraCanvas/libspecific/Cairo/TextEngineLock.h
## UltraCanvas/libspecific/Cairo/TextEngineLock.cpp
New: one thread at a time lays out, draws or frees text, the UI thread first; cairo can close a font file another thread is about to read

## UltraCanvas/libspecific/Cairo/UCTextLayout.cpp
Layouts are made, changed, measured and freed under TextEngineLock

## UltraCanvas/libspecific/Cairo/RenderContextCairo.cpp
Text is laid out and drawn under TextEngineLock; FillText and StrokeText leave the context's font as it was

## UltraCanvas/libspecific/Cairo/UltraCanvasPdfSurfaceCairo.cpp
A page's fonts are written under TextEngineLock

## UltraCanvas/libspecific/Cairo/SvgDocumentCairo.h
## UltraCanvas/libspecific/Cairo/SvgDocumentCairo.cpp
## UltraCanvas/libspecific/Cairo/ImageCairo.cpp
## UltraCanvas/core/UltraCanvasVectorRaster.cpp
## UltraCanvas/core/UltraCanvasMediaViewer.cpp
A drawing that may hold text is drawn under TextEngineLock

## UltraCanvas/core/UltraCanvasApplication.cpp
The UI thread goes first in the text engine; the font set changes under TextEngineLock

## UltraCanvas/core/UltraCanvasFontCoverage.cpp
## UltraCanvas/core/UltraCanvasInstalledFonts.cpp
The fonts are asked under TextEngineLock

## UltraCanvas/OS/MSWindows/UltraCanvasWindowsWindow.cpp
The taskbar badge's number is drawn under TextEngineLock

## Tests/TextRenderThreadsTest.cpp
Draws with more font files than cairo keeps open, on threads that end, and through SVG text; a part's name runs that part alone

## UltraCanvas/OS/MSWindows/UltraCanvasWindowsDiagnostics.cpp
## UltraCanvas/OS/MSWindows/UltraCanvasWindowsDiagnostics.h
A crash report says which thread crashed and where every other thread was, is also written as text beside the dump, and shows the program's own functions however deep the crash was in a library; threads that crash together make one report

## Tests/CrashReporterTest.cpp
Crashes with other threads at work, waiting and crashing in the same moment

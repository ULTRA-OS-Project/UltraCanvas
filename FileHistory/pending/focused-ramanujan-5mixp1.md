## Apps/UltraFiler/UltraFilerExtension.h
OnFilerCreated, OnViewChosen: a display type of the extension's own

## Apps/UltraFiler/UltraFilerWindow.cpp
an extension's own display type: OnFilerCreated, OnViewChosen, its types in the View list

## Apps/UltraFiler/main.cpp
a signal to quit is answered by the main loop (RequestExitFromSignal); leaving from inside the handler could crash or hang

## Apps/UltraPaint/UltraPaintWindow.cpp
unsaved images survive a quit that cannot ask (KeepUnsavedImages): a copy of each, offered at the next start and kept until the image is saved or let go

## Apps/UltraPaint/UltraPaintWindow.h
KeepUnsavedImages / OfferKeptImages: a copy of each unsaved image when UltraPaint has to quit unasked, offered at the next start (UltraPaintRecovery.h)

## Apps/UltraPaint/main.cpp
a signal to quit is answered by the main loop (RequestExitFromSignal); leaving from inside the handler could crash or hang

## Apps/UltraPaint/main.cpp
told to quit without a question (a logout, a newer copy, the display gone), a copy of each unsaved image is kept and offered at the next start; SIGHUP is answered like SIGTERM

## Apps/UltraViewer/main.cpp
a signal to quit is answered by the main loop (RequestExitFromSignal); leaving from inside the handler could crash or hang

## Apps/UltraWinManager/main.cpp
a signal to quit is answered by the main loop (RequestExitFromSignal); leaving from inside the handler could crash or hang

## UltraCanvas/OS/Linux/UltraCanvasLinuxApplication.cpp
a signal's exit request wakes the waiting loop (SetSignalWakeDescriptor)

## UltraCanvas/OS/Linux/UltraCanvasLinuxApplication.cpp
the X server gone: onDisplayLost before the process ends (XIOErrorHandler)

## UltraCanvas/OS/Linux/UltraCanvasLinuxNativeDialogs.cpp
a signal that asks the program to quit closes the open dialog (RunGtkDialog)

## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandApplication.cpp
a signal's exit request wakes the waiting loop (SetSignalWakeDescriptor)

## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandApplication.cpp
the compositor gone: onDisplayLost before the application ends (ConnectionLost)

## UltraCanvas/core/UltraCanvasApplication.cpp
RequestExitFromSignal wakes the waiting loop through the descriptor it waits on, and ends the process on a later second signal; IsExitSignalled for a loop that is not ours

## UltraCanvas/core/UltraCanvasApplication.cpp
NotifyDisplayLost: onDisplayLost once, for the backend whose connection is gone

## UltraCanvas/core/UltraCanvasFilerWidget.cpp
SetHostView: a display type the host draws

## UltraCanvas/core/UltraCanvasRasterDocument.cpp
TakeUCDCopy: a *.ucd of the image as it is now, for another thread to write

## UltraCanvas/core/UltraCanvasUCDContainer.cpp
pixels (BMAP) are packed as fast as deflate can; a file is flushed to the disk before it takes its name

## UltraCanvas/include/UltraCanvasApplication.h
RequestExitFromSignal wakes a loop that waits, and a second signal ends a program that no longer reacts

## UltraCanvas/include/UltraCanvasApplication.h
onDisplayLost: the last call before a program ends because its display server is gone

## UltraCanvas/include/UltraCanvasFilerWidget.h
SetHostView: a display type the host draws; OpenContextMenuAt

## UltraCanvas/include/UltraCanvasRasterDocument.h
TakeUCDCopy: a copy of the image as it is now, written as a *.ucd by another thread

## UltraCanvas/include/UltraCanvasUCDContainer.h
DeflateZlib's fast: pixels (BMAP) are packed fast rather than small

## Tests/ExitFromSignalTest.cpp
the display server closes the connection (onDisplayLost)

## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandApplication.h
ConnectionLost: the one way the loop ends when the compositor is gone

## Apps/UltraPaint/UltraPaintWindow.cpp
## Apps/UltraPaint/UltraPaintWindow.h
StartTimedCopies: every few minutes a copy of each image changed since its last one, written by a thread of its own

## Apps/UltraPaint/main.cpp
the timed copies of unsaved images run from the first window to the end of the main loop

## Tests/RasterEditingTest.cpp
TestTakeUCDCopy: an image taken for another thread to write

## Tests/UCDContainerTest.cpp
pixels are packed fast, anything else small

## Apps/UltraPaint/UltraPaintRecovery.cpp
## Apps/UltraPaint/UltraPaintRecovery.h
Take and Write: a copy of an image as it is now, written by another thread

## UltraCanvas/OS/MSWindows/UltraCanvasWindowsApplication.cpp
## UltraCanvas/OS/MSWindows/UltraCanvasWindowsApplication.h
WM_ENDSESSION: onApplicationExitRequest before Windows ends the process, and a RequestExit for an installer

## UltraCanvas/OS/MacOS/UltraCanvasMacOSApplication.mm
applicationShouldTerminate: a logout and Quit ask onApplicationExitRequest before AppKit ends the process

## UltraCanvas/include/UltraCanvasApplication.h
onApplicationExitRequest: who asks on each system, and what follows

## Tests/SessionEndTest.cpp
## Tests/SessionEndTest.mm
new: an application is asked before the session ends, on Windows and on macOS

## Tests/SessionEndTests.cmake
## Tests/CMakeLists.txt
SessionEndTest and UltraPaintRecoveryTest in a suite of their own, for the Windows and macOS rows

## UltraCanvas/core/UltraCanvasApplication.cpp
## UltraCanvas/include/UltraCanvasApplication.h
RequestQuit and onQuitRequest: Quit asks every window about unsaved work before the program ends

## UltraCanvas/OS/MacOS/UltraCanvasMacOSApplication.mm
Quit in the application menu and the Dock asks (RequestQuit); the end of a session is told apart by its event's reason

## Apps/UltraAuthenticator/AuthenticatorWindow.cpp
## Apps/UltraAuthenticator/AuthenticatorWindow.h
## Apps/UltraAuthenticator/main.cpp
The system's Quit ends the application from behind the lock screen and the new vault's dialog

## Tests/QuitRequestTest.cpp
new: what Quit asks, and in which order

## Tests/SessionEndTest.mm
Quit from the Dock and the menu asks the window; a logout does not

## Tests/SessionEndTests.cmake
QuitRequestTest

## CMakeLists.txt
Objective-C++ enabled at the top on macOS: the tests' own .mm did not configure there

## Tests/SessionEndTest.mm
## Tests/QuitRequestTest.cpp
the steps wait for each other; a logout may end through the main loop

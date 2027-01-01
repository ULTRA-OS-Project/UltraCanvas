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
a *.ucd written in a hurry (ExportUCDQuickly)

## UltraCanvas/core/UltraCanvasUCDContainer.cpp
Writer::SetQuick

## UltraCanvas/include/UltraCanvasApplication.h
RequestExitFromSignal wakes a loop that waits, and a second signal ends a program that no longer reacts

## UltraCanvas/include/UltraCanvasApplication.h
onDisplayLost: the last call before a program ends because its display server is gone

## UltraCanvas/include/UltraCanvasFilerWidget.h
SetHostView: a display type the host draws; OpenContextMenuAt

## UltraCanvas/include/UltraCanvasRasterDocument.h
ExportUCDQuickly: a layered copy written in a hurry

## UltraCanvas/include/UltraCanvasUCDContainer.h
Writer::SetQuick: the sections packed fast rather than small

## Tests/ExitFromSignalTest.cpp
the display server closes the connection (onDisplayLost)

## UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandApplication.h
ConnectionLost: the one way the loop ends when the compositor is gone

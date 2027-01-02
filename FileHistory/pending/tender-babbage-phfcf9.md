## Apps/UltraDesktop/ui/UltraDesktopWindow.cpp
## Apps/UltraDesktop/ui/UltraDesktopWindow.h
files dropped on a pin, a running application's button or the UltraFiler button open in that application (taskbarDrops_, OpenFilesWith); StartApplication is the pins' one way to start a program

## UltraCanvas/include/UltraCanvasDesktopEntry.h
## UltraCanvas/core/UltraCanvasDesktopEntry.cpp
DesktopEntryTakesFiles: how many files an application takes a start; DesktopEntryCommand fills in a %f inside an argument (--open=%f)

## UltraCanvas/include/UltraCanvasDesktopShell.h
## UltraCanvas/core/UltraCanvasDesktopShell.cpp
LaunchApplication starts an application that takes one file a start once for each file

## UltraCanvas/include/UltraCanvasSingleInstance.h
## UltraCanvas/core/AppEntry/UltraCanvasSingleInstance.cpp
Listen also gets the files the system hands the application itself (Finder and the Dock on macOS), unless the application has its own open-files handler

## UltraCanvas/include/UltraCanvasApplication.h
HasOpenFilesHandler; SetOpenFilesHandler is called on macOS too

## UltraCanvas/OS/MacOS/UltraCanvasMacOSApplication.mm
files opened from Finder or dropped on the icon in the Dock arrive in the open-files handler (application:openURLs:); AppKit no longer takes unknown arguments for files

## Apps/UltraCharMap/ui/CharMapWindow.h
## Apps/UltraCharMap/ui/CharMapWindow.cpp
OpenFontFile; a font opened from Finder or the Dock on macOS is shown

## package-macos.sh
document types for UltraFiler (folders, and any file dropped on its icon), UltraCharMap (fonts) and QRreader (pictures)

## Tests/DesktopEntryTest.cpp
a file code inside an argument, and how many files an entry takes

## Windows/Installer/UltraCanvasFileTypes.nsh
## scripts/windows_file_types.py
new: the file types the Windows installers register, and the list of them from the desktop entries

## Windows/Installer/UltraCanvasSetup.nsi
## Windows/Installer/UltraCanvasAppSetup.nsi
## scripts/build-windows-installer.sh
register the file types the installed applications open, and remove them again

## scripts/make_msix_layout.py
the file type tables moved to windows_file_types.py, shared with the installers

## Windows/Installer/FileTypesTest.ps1
new: installs both setups around stand-in programs on a real Windows and opens files, as Explorer and as UltraFiler do

## UltraCanvas/OS/MSWindows/UltraCanvasWindowsDefaultProgram.h
new: the class a type names as its default where the shell answers with its chooser

## UltraCanvas/OS/MSWindows/UltraCanvasWindowsFileAssociations.cpp
a type with a default and a second program offered opens with the default instead of counting as unregistered

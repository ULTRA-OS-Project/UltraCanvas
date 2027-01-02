## UltraCanvas/core/UltraCanvasModalDialog.cpp
## UltraCanvas/include/UltraCanvasModalDialog.h
the file dialog has UltraFiler's toolbar: Back, Forward, History, Favorites and Sort; Computer opens the Computer page, Home lists the home folder as UltraFiler does; 900 x 600 by default, a size remembered once the user changed it, or a percentage of the screen it opens on

## UltraCanvas/core/UltraCanvasFileDialogSettings.cpp
## UltraCanvas/include/UltraCanvasFileDialogSettings.h
remembers what the listing is ordered by and which way; the window size is the user's own or a percentage of the screen (SizeOn)

## UltraCanvas/core/UltraCanvasComputerPage.cpp
## UltraCanvas/include/UltraCanvasComputerPage.h
new: the home and cloud folders and every mounted drive on one page, for the file dialog

## UltraCanvas/core/UltraCanvasDriveCard.cpp
## UltraCanvas/include/UltraCanvasDriveCard.h
new: one drive's used and free space as a card, taken out of UltraFiler's Computer page

## UltraCanvas/include/UltraCanvasFilerHistory.h
was Apps/UltraFiler/UltraFilerSystemRecents.h: also reads the lists UltraFiler recorded and merges them with the system's, for the file dialog's History

## UltraCanvas/include/UltraCanvasVolumeSpace.h
was Apps/UltraFiler/UltraFilerVolumeSpace.h: the file dialog's Computer page reads drive sizes too

## UltraCanvas/include/UltraCanvasFilerHome.h
new: what UltraFiler's home folder lists and its folders' pictures, for UltraFiler and the file dialog

## UltraCanvas/include/UltraCanvasFilerPins.h
ReadFilerPins reads any kind of pin, not only the tree's

## UltraCanvas/core/UltraCanvasSegmentedControl.cpp
a disabled control is drawn greyed out

## UltraCanvas/core/UltraCanvasFilerWidget.cpp
no sort arrow in the Details header of a list kept in its own order

## Apps/UltraFiler/UltraFilerWindow.cpp
## Apps/UltraFiler/UltraFilerWindow.h
## Apps/UltraFiler/UltraFilerHistory.h
## Apps/UltraFiler/UltraFilerSettings.h
## Apps/UltraFiler/UltraFilerPathReading.h
## Apps/UltraFiler/UltraFilerLocations.h
## Apps/UltraFiler/UltraFilerRemotePath.h
## Apps/UltraFiler/UltraFilerLook.h
drive cards, history reading and the home folder's main folders come from the framework, shared with the file dialog

## Tests/FileDialogTest.cpp
checks the toolbar: size and percentage of the screen, Back and Forward, Computer page, home folder, History, Favorites and Sort

## Tests/FilerHistoryTest.cpp
## Tests/FilerVolumeSpaceTest.cpp
include the headers under their framework names

## UltraCanvas/core/UltraCanvasSpinner.cpp
## UltraCanvas/include/UltraCanvasSpinner.h
SetWheelNeedsFocus: on a page that scrolls the wheel steps the value only once the field has the focus

## Tests/SpinnerDropdownTest.cpp
checks the wheel, with and without SetWheelNeedsFocus

## Apps/UOSSettings/ui/UOSSettingsWindow.cpp
## Apps/UOSSettings/ui/UOSSettingsWindow.h
## Apps/UOSSettings/ui/UOSSettingsPictures.cpp
## Apps/UOSSettings/ui/UOSSettingsPictures.h
Files > File dialogs: the size file dialogs open at, customised or a percentage of the screen; the page scrolls

## Tests/UOSSettingsPicturesTest.cpp
checks the pictures of the file dialogs' size

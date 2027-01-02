## UltraCanvas/core/UltraCanvasProxySettingsDialog.cpp
MakeProxySettingsPage: the dialog's answer asks whether the page's line is still there

## Apps/DemoApp/UltraCanvasQRCodeExamples.cpp
## Apps/DemoApp/UltraCanvasTernaryChartExamples.cpp
## Apps/DemoApp/UltraCanvasPerformanceMatrixExamples.cpp
## Apps/DemoApp/UltraCanvasWYSIWYGExamples.cpp
the Open and Save dialogs' answers ask whether the page is still shown

## Apps/ArtCreator/ArtCreatorScript.cpp
## Apps/ArtCreator/ArtCreatorWindow.cpp
## Apps/ArtCreator/ArtCreatorWindow.h
## Apps/UltraPaint/UltraPaintWindow.cpp
a dialog's answer asks whether the window is still there; the destructor takes the window's callbacks and filters off

## Apps/Texter/UltraCanvasTextEditor.cpp
## Apps/Texter/UltraCanvasTextEditorSpellCheck.cpp
## Apps/Texter/UltraCanvasTextEditorTranslate.cpp
dialog answers, posted tasks and a translation ask whether the editor is still there

## Apps/UltraAuthenticator/AuthenticatorWindow.cpp
## Apps/UltraAuthenticator/AuthenticatorWindow.h
## Apps/UltraAuthenticator/ScanAccountDialog.cpp
dialog answers ask whether the window is still there; the destructor takes the window's callbacks off

## Apps/UltraDesktop/ui/UltraDesktopPopupPanel.cpp
## Apps/UltraDesktop/ui/UltraDesktopPopupPanel.h
Later() moved here from the panels, dropped with the panel; the destructor takes the key filter off

## Apps/UltraDesktop/ui/UltraDesktopBluetoothPanel.cpp
## Apps/UltraDesktop/ui/UltraDesktopBluetoothPanel.h
## Apps/UltraDesktop/ui/UltraDesktopDevicePanel.cpp
## Apps/UltraDesktop/ui/UltraDesktopTrayPanel.cpp
## Apps/UltraDesktop/ui/UltraDesktopTrayPanel.h
## Apps/UltraDesktop/ui/UltraDesktopWeatherPanel.cpp
## Apps/UltraDesktop/ui/UltraDesktopWeatherPanel.h
## Apps/UltraDesktop/ui/UltraDesktopWifiPanel.cpp
## Apps/UltraDesktop/ui/UltraDesktopWifiPanel.h
Later() is the base class's

## Apps/UltraDesktop/ui/UltraDesktopAppStarter.cpp
## Apps/UltraDesktop/ui/UltraDesktopCategoryBoard.cpp
## Apps/UltraDesktop/ui/UltraDesktopClipboardPanel.cpp
## Apps/UltraDesktop/ui/UltraDesktopClipboardPanel.h
## Apps/UltraDesktop/ui/UltraDesktopDesktopIcons.cpp
## Apps/UltraDesktop/ui/UltraDesktopTasksWindow.cpp
## Apps/UltraDesktop/ui/UltraDesktopTasksWindow.h
## Apps/UltraDesktop/ui/UltraDesktopWindowPreviews.cpp
## Apps/UltraDesktop/ui/UltraDesktopWindowPreviews.h
## Apps/UltraDesktop/ui/UltraDesktopWindowSwitcher.cpp
## Apps/UltraDesktop/ui/UltraDesktopWindowSwitcher.h
timers, answers and the window's callbacks do not outlive the object

## Apps/UltraOffice/UltraOfficeDocumentHost.cpp
## Apps/UltraOffice/UltraOfficePresentationHost.cpp
the answers of the link, chart title and chart data dialogs ask whether the tab is still open

## Apps/SmartHomeCenter/ui/SmartHomeCenterDevicePage.cpp
## Apps/SmartHomeCenter/ui/SmartHomeCenterDevicePanels.cpp
## Apps/SmartHomeCenter/ui/SmartHomeCenterPages.h
## Apps/SmartHomeCenter/ui/SmartHomeCenterRoomsPage.cpp
## Apps/SmartHomeCenter/ui/SmartHomeCenterScenesPage.cpp
## Apps/SmartHomeCenter/ui/SmartHomeCenterSettingsPage.cpp
the answers of questions and file dialogs ask whether the page is still there

## Apps/ChatCube/ui/ChatCubeAlerts.cpp
## Apps/ChatCube/ui/ChatCubeAlerts.h
## Apps/ChatCube/ui/ChatCubeMessageWindow.cpp
## Apps/ChatCube/ui/ChatCubeMessageWindow.h
a posted click and the Save dialog's answer ask whether the object is still there

## Apps/UltraMail/ui/UltraMailApp.cpp
## Apps/UltraMail/ui/UltraMailServerSettingsDialog.cpp
a dialog's answer no longer goes to a window or label that is gone

## Apps/UltraPress/ui/UltraPressHtmlSiteWindow.cpp
## Apps/UltraPress/ui/UltraPressHtmlSiteWindow.h
## Apps/UltraPress/ui/UltraPressStart.cpp
## Apps/UltraPress/ui/UltraPressStart.h
## Apps/UltraPress/ui/UltraPressWindow.cpp
## Apps/UltraPress/ui/UltraPressWindow.h
dialog answers and what Later() posts ask whether the window's object is still there

## Apps/UltraSnip/ui/UltraSnipScreenChooser.cpp
Close() takes the key filter off

## Apps/UltraVideo/UltraVideoDialogs.cpp
## Apps/UltraVideo/UltraVideoStory.cpp
a file dialog's answer asks whether the dialog behind it is still open

## Apps/DemoApp/UltraCanvasDemo.cpp
## Apps/DemoApp/UltraCanvasDemo.h
## Apps/DemoApp/UltraCanvasDemoInfoWindow.cpp
the demo's posted rebuild, timers and the Escape of its text windows ask whether their owner is still there

## UltraCanvas/core/UltraCanvasWindow.cpp
HandleEventFilters: a filter may take itself off while it runs

## UltraCanvas/core/UltraCanvasScreenAreaPicker.cpp
the window's filters ask whether the picker is still there

## UltraCanvas/core/UltraCanvasSplashScreen.cpp
the destructor stops the timeout itself (the closing window did)

## UltraCanvas/core/UltraCanvasScriptWindow.cpp
the answers of Open and of the unsaved-changes question ask whether the window is still there

## UltraCanvas/core/UltraCanvasSpreadsheetChart.cpp
Chart properties: the gallery's choice asks whether the dialog is still open

## Tests/OwnerGoesBeforeAnswerTest.cpp
new: owners destroyed before their timer, posted task or window filter runs

## UltraCanvas/include/UltraCanvasWindow.h
the event filters are shared, so that one taken off while it runs lives to its end

## Tests/UltraDesktopAppStarterTest.cpp
the Apps window closes with its starter

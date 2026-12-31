; Windows/Installer/UltraCanvasSetup.nsi
; The UltraCanvas suite's Windows installer: what a user downloads,
; double-clicks and clicks Next through, instead of unpacking a zip.
;
; It installs exactly the folder package-win.sh assembled - every
; application with the DLLs it needs, the media, the docs - so the installer
; and the zip can never disagree about what ships. Built by
; scripts/build-windows-installer.sh (package-win.sh --installer), which
; generates the two lists included below from that folder.
;
;   - For this account only: %LOCALAPPDATA%\Programs\UltraCanvas, no
;     administrator rights, no UAC prompt.
;   - A computer whose processor cannot run the programs - the arm64 setup on
;     an Intel or AMD one - is refused before anything is installed, with the
;     download it needs named (UltraCanvasCheckMachine.nsh).
;   - Start menu: a folder "UltraCanvas" with one entry per application.
;   - Apps & features: an entry with the version, the size and the
;     uninstaller.
;   - Desktop layout page: which of its three layouts UltraDesktop starts
;     with, each with the picture UOS-Settings shows for it. UltraDesktop
;     keeps the choice itself (--set-layout), so setup never writes the
;     settings file. An account that has one already is offered "Keep the
;     layout I have", chosen unless changed; a silent run takes
;     /LAYOUT=bars, dock or panel, and leaves the layout alone without it.
;   - Finish page: "Use UltraDesktop as my Windows desktop" (off unless
;     ticked) runs UltraDesktop --use-as-desktop - the switch UOS-Settings
;     and the desktop's own menu turn off again.
;   - One desktop at a time: a desktop running when the files are copied is
;     closed first (its files could not be replaced, and the new one would
;     run beside it) and started again afterwards the way it ran - the
;     session's shell, the sign-in's desktop beside Explorer, or by hand.
;     UltraDesktop itself quits when started a second time
;     (UltraCanvasSingleInstance), so the finish page's choice never opens
;     another.
;   - Every other program of the installation is closed as well before the
;     files are copied, and before the uninstaller removes them: a running
;     program holds its .exe and cannot be replaced ("Error opening file for
;     writing"). Those with a window are named first (OK closes them, Cancel
;     stops setup, with nothing closed yet) and asked to close, so what they
;     keep is saved; the background ones UltraDesktop starts with itself
;     (UltraClipboard --background, ...) are ended - the desktop started again
;     starts them again. Only programs from this folder: the same application
;     installed elsewhere keeps running. One still holding its file after
;     that is named, with Retry and Cancel.
;   - "UltraDesktop" works in Run boxes (App Paths): Task Manager's "Run new
;     task" is the way back for a desktop that stopped responding
;     (UltraDesktop --restore-desktop).
;   - Uninstall: the Windows desktop first (UltraDesktop --restore-desktop:
;     no start at sign-in, beside Explorer or instead of it, the taskbar as
;     it was - and the account's shell setting cleared here as well, should
;     UltraDesktop no longer run), then exactly the files the installer put
;     there - never anything else in the folder - and the notification
;     identities the applications registered for the account (their toasts'
;     AppUserModelIDs and activators, listed under
;     HKCU\Software\UltraCanvas\Notifications).
;
; Defines (all given by the build script):
;   UC_VERSION    the framework version, "0.9.258"
;   UC_ARCH       x86_64 or arm64
;   UC_DIST       the folder package-win.sh filled
;   UC_OUTFILE    the installer to write
;   UC_SHORTCUTS  the generated Start-menu list (CreateShortCut lines)
;   UC_REMOVE     the generated list of what to remove (Delete / RMDir lines)
;   UC_LICENSE    the licence text shown before installing
;   UC_ICON       optional: the installer's icon (.ico)
;   UC_LAYOUTS    optional: the folder with the layout page's pictures,
;                 <layout>-<width>.bmp for the widths 135, 203 and 270;
;                 without it the page has the names alone
; Version: 0.7.0 - the wrong processor is refused (UltraCanvasCheckMachine.nsh);
;                  the desktop layout page and /LAYOUT=
; Version: 0.6.1 - an update takes away the Start-menu entry Texter, now UltraTexter
; Version: 0.6.0 - every program running from the folder is closed before the
;                  files are copied or removed, not only UltraDesktop: a
;                  second install no longer stops at "Error opening file for
;                  writing" on UltraClipboard.exe (started in the background
;                  by the desktop) or on any other open program
;                  (UltraCanvasClosePrograms.nsh, shared with the
;                  single-application installer)
; Version: 0.5.3 - the uninstaller removes the activator classes in the
;                  64-bit registry view, where the programs wrote them
; Version: 0.5.2 - the uninstaller also closes a desktop still running (one
;                  started by hand) before removing the files
; Version: 0.5.1 - the uninstaller ends a shell guard that has not finished
;                  within five seconds (Explorer started if none runs)
;                  instead of waiting twenty seconds for it
; Version: 0.5.0 - a running desktop is closed before the files are copied
;                  and started again after; the finish-page checkbox label
;                  fits on its one line
; Version: 0.4.0 - the directory page warns about a folder holding another package's DLLs
; Version: 0.3.0 - the uninstaller removes the notification identities (the
;                  AppUserModelId and activator CLSID keys the list names)
; Version: 0.2.0 - instead of Explorer: the shell setting cleared on uninstall,
;                  the guard waited for; App Paths for UltraDesktop
; Version: 0.1.0
; Last Modified: 2026-12-30
; Author: UltraCanvas Framework / ULTRA OS

Unicode true
ManifestDPIAware true

; !ifndef negates each name, so "|" reads "any one of them missing".
!ifndef UC_VERSION | UC_ARCH | UC_DIST | UC_OUTFILE | UC_SHORTCUTS | UC_REMOVE | UC_LICENSE
  !error "Build through scripts/build-windows-installer.sh, which defines UC_VERSION, UC_ARCH, UC_DIST, UC_OUTFILE, UC_SHORTCUTS, UC_REMOVE and UC_LICENSE"
!endif

!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"
!include "nsDialogs.nsh"
!include "StrFunc.nsh"
${StrStr}
${UnStrStr}

!define PRODUCT "UltraCanvas"
!define PUBLISHER "ULTRA OS Development GmbH"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\UltraCanvas"
!define SETUP_KEY "Software\UltraCanvas\Setup"
!define APP_PATHS_KEY "Software\Microsoft\Windows\CurrentVersion\App Paths\UltraDesktop.exe"
; One value per notification identity: the AppUserModelID, its activator's
; CLSID as the data (UltraCanvasNotificationActivation.h).
!define NOTIFY_KEY "Software\UltraCanvas\Notifications"
!define WINLOGON_KEY "Software\Microsoft\Windows NT\CurrentVersion\Winlogon"
!define RUN_KEY "Software\Microsoft\Windows\CurrentVersion\Run"

Name "${PRODUCT}"
Var DesktopWasRunning
Var DesktopLayout        ; bars, dock or panel; "" leaves the layout as it is
Var LayoutBars           ; the layout page's four choices
Var LayoutDock
Var LayoutPanel
Var LayoutKeep           ; "" where there is no layout to keep
Var LayoutBarsPicture
Var LayoutDockPicture
Var LayoutPanelPicture
OutFile "${UC_OUTFILE}"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\UltraCanvas"
InstallDirRegKey HKCU "${SETUP_KEY}" "InstallDir"
SetCompressor /SOLID lzma
BrandingText "${PRODUCT} ${UC_VERSION} (${UC_ARCH})"
VIProductVersion "${UC_VERSION}.0"
VIAddVersionKey "ProductName" "${PRODUCT}"
VIAddVersionKey "ProductVersion" "${UC_VERSION}"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "${PRODUCT} Setup"
VIAddVersionKey "FileVersion" "${UC_VERSION}"
VIAddVersionKey "LegalCopyright" "${PUBLISHER}"

!ifdef UC_ICON
  !define MUI_ICON "${UC_ICON}"
  !define MUI_UNICON "${UC_ICON}"
!endif
!define MUI_ABORTWARNING

; ===== PAGES =====
!define MUI_WELCOMEPAGE_TEXT "This installs the ${PRODUCT} applications ${UC_VERSION} for your account - UltraDesktop, UltraFiler, UltraMail, UOS-Settings and the rest.$\r$\n$\r$\nNo administrator rights are needed, and nothing changes for other accounts on this computer."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${UC_LICENSE}"
; Before anything is copied: a folder that holds another package's DLLs.
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE CheckInstallFolder
!insertmacro MUI_PAGE_DIRECTORY
Page custom LayoutPageShow LayoutPageLeave
!insertmacro MUI_PAGE_INSTFILES
; The one choice that changes more than a folder, so it is asked last, off
; unless ticked, and says how to undo it. The checkbox is one line high (MUI2
; does not wrap it), so its label stays short and the way back is in the
; page text above it.
!define MUI_FINISHPAGE_TEXT "${PRODUCT} has been installed on your computer.$\r$\n$\r$\nTick the box below to use UltraDesktop as your Windows desktop. You can switch back to the Windows desktop any time in UOS-Settings.$\r$\n$\r$\nClick Finish to close Setup."
!define MUI_FINISHPAGE_TEXT_LARGE
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!define MUI_FINISHPAGE_RUN_TEXT "Use UltraDesktop as my Windows desktop"
!define MUI_FINISHPAGE_RUN_FUNCTION UseUltraDesktop
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; ===== START =====
!define UC_SETUP_NAME "${PRODUCT}"
!include "${__FILEDIR__}\UltraCanvasCheckMachine.nsh"

Function .onInit
  Call CheckMachine
  ; /LAYOUT=<name>: the layout page's choice for a silent run, and what the
  ; page starts with otherwise. A name UltraDesktop does not know stops setup
  ; (87, ERROR_INVALID_PARAMETER) instead of being dropped unseen.
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/LAYOUT=" $DesktopLayout
  ${If} ${Errors}
    StrCpy $DesktopLayout ""
    ClearErrors
  ${ElseIf} $DesktopLayout != "bars"
  ${AndIf} $DesktopLayout != "dock"
  ${AndIf} $DesktopLayout != "panel"
    MessageBox MB_OK|MB_ICONSTOP "/LAYOUT=$DesktopLayout is not a desktop layout. The layouts are bars, dock and panel." /SD IDOK
    SetErrorLevel 87
    Quit
  ${EndIf}
FunctionEnd

; ===== THE DESKTOP LAYOUT =====
; The layouts are those of the Layouts table in
; Apps/UltraDesktop/ui/UltraDesktopSettings.cpp, under the same names.
; UltraDesktop keeps its settings where it has always kept them
; (UltraCanvasDesktopSettingsFolder); setup only looks whether they are there.
!define DESKTOP_SETTINGS "$APPDATA\ultraos\desktop.json"
; One picture's place, in dialog units: 90 x 52 is the drawings' 160 : 100.
!define PICTURE_TOP 24u
!define PICTURE_WIDTH 90u
!define PICTURE_HEIGHT 52u

; One layout: its picture, where the build had one, over its choice.
!macro LAYOUT_CHOICE NAME LEFT LABEL CHOICE PICTURE
  !ifdef UC_LAYOUTS
    ${NSD_CreateBitmap} ${LEFT} ${PICTURE_TOP} ${PICTURE_WIDTH} ${PICTURE_HEIGHT} ""
    Pop $0
    ; The drawing made for this size: shrinking a larger one, as Windows does
    ; it, loses its thin lines. The widths are the control's at 100, 150 and
    ; 200 % - anything else takes the next larger one.
    System::Call '*(i, i, i, i)p.R1'
    System::Call 'user32::GetClientRect(p r0, p R1)'
    System::Call '*$R1(i, i, i.R2, i)'
    System::Free $R1
    InitPluginsDir
    ${If} $R2 <= 135
      File "/oname=$PLUGINSDIR\layout-${NAME}.bmp" "${UC_LAYOUTS}\${NAME}-135.bmp"
    ${ElseIf} $R2 <= 203
      File "/oname=$PLUGINSDIR\layout-${NAME}.bmp" "${UC_LAYOUTS}\${NAME}-203.bmp"
    ${Else}
      File "/oname=$PLUGINSDIR\layout-${NAME}.bmp" "${UC_LAYOUTS}\${NAME}-270.bmp"
    ${EndIf}
    ${NSD_SetStretchedBitmap} $0 "$PLUGINSDIR\layout-${NAME}.bmp" ${PICTURE}
    ${NSD_OnClick} $0 LayoutPicture_${NAME}
    ${NSD_CreateRadioButton} ${LEFT} 80u ${PICTURE_WIDTH} 10u "${LABEL}"
  !else
    ${NSD_CreateRadioButton} ${LEFT} 40u ${PICTURE_WIDTH} 10u "${LABEL}"
  !endif
  Pop ${CHOICE}
!macroend

Function LayoutPageShow
  !insertmacro MUI_HEADER_TEXT "Desktop Layout" "Choose how UltraDesktop is arranged."
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 20u "UltraDesktop is the ULTRA OS desktop, with the running programs, the clock, notes and widgets. It comes in three layouts:"
  Pop $0
  !insertmacro LAYOUT_CHOICE bars 0u "Taskbar and toolbar" $LayoutBars $LayoutBarsPicture
  !insertmacro LAYOUT_CHOICE dock 105u "Top strip and dock" $LayoutDock $LayoutDockPicture
  !insertmacro LAYOUT_CHOICE panel 210u "One panel with labels" $LayoutPanel $LayoutPanelPicture
  StrCpy $LayoutKeep ""
  ${If} ${FileExists} "${DESKTOP_SETTINGS}"
    ${NSD_CreateRadioButton} 0 98u 100% 10u "Keep the layout I have"
    Pop $LayoutKeep
  ${EndIf}
  ${NSD_CreateLabel} 0 118u 100% 20u "You can change it at any time in UOS-Settings, under Desktop > Screens and layout, or by right-clicking the desktop."
  Pop $0

  ; What was chosen before - on this page, going back and forth, or with
  ; /LAYOUT= - else the layout there is, else the one UltraDesktop comes with.
  ${If} $DesktopLayout == "dock"
    ${NSD_Check} $LayoutDock
  ${ElseIf} $DesktopLayout == "panel"
    ${NSD_Check} $LayoutPanel
  ${ElseIf} $DesktopLayout == "bars"
  ${OrIf} $LayoutKeep == ""
    ${NSD_Check} $LayoutBars
  ${Else}
    ${NSD_Check} $LayoutKeep
  ${EndIf}
  nsDialogs::Show
  !ifdef UC_LAYOUTS
    ${NSD_FreeBitmap} $LayoutBarsPicture
    ${NSD_FreeBitmap} $LayoutDockPicture
    ${NSD_FreeBitmap} $LayoutPanelPicture
  !endif
FunctionEnd

Function LayoutPageLeave
  ${NSD_GetState} $LayoutBars $0
  ${NSD_GetState} $LayoutDock $1
  ${NSD_GetState} $LayoutPanel $2
  StrCpy $DesktopLayout ""
  ${If} $1 == ${BST_CHECKED}
    StrCpy $DesktopLayout "dock"
  ${ElseIf} $2 == ${BST_CHECKED}
    StrCpy $DesktopLayout "panel"
  ${ElseIf} $0 == ${BST_CHECKED}
    StrCpy $DesktopLayout "bars"
  ${EndIf}
FunctionEnd

; A click on a picture chooses its layout. The three are one group with
; "Keep the layout I have": the others are unticked by hand, as a message to
; one button does not untick them.
!ifdef UC_LAYOUTS
!macro LAYOUT_PICTURE NAME CHOICE
Function LayoutPicture_${NAME}
  Pop $0   ; the picture
  ${NSD_Uncheck} $LayoutBars
  ${NSD_Uncheck} $LayoutDock
  ${NSD_Uncheck} $LayoutPanel
  ${If} $LayoutKeep != ""
    ${NSD_Uncheck} $LayoutKeep
  ${EndIf}
  ${NSD_Check} ${CHOICE}
  ${NSD_SetFocus} ${CHOICE}
FunctionEnd
!macroend
!insertmacro LAYOUT_PICTURE bars $LayoutBars
!insertmacro LAYOUT_PICTURE dock $LayoutDock
!insertmacro LAYOUT_PICTURE panel $LayoutPanel
!endif

; The layout chosen, kept by UltraDesktop itself: it knows its settings file,
; and the other choices in it stay. The layout it comes with needs no file
; where there is none.
Function KeepDesktopLayout
  ${If} $DesktopLayout == ""
    Return
  ${EndIf}
  ${If} $DesktopLayout == "bars"
  ${AndIfNot} ${FileExists} "${DESKTOP_SETTINGS}"
    Return
  ${EndIf}
  ${IfNot} ${FileExists} "$INSTDIR\UltraDesktop.exe"
    Return
  ${EndIf}
  DetailPrint "Desktop layout: $DesktopLayout"
  nsExec::ExecToLog /TIMEOUT=30000 '"$INSTDIR\UltraDesktop.exe" --set-layout $DesktopLayout'
  Pop $0
  ${If} $0 != "0"
    DetailPrint "UltraDesktop did not take the layout ($0). Choose it in UOS-Settings, under Desktop."
  ${EndIf}
FunctionEnd

; ===== INSTALL =====
Section "${PRODUCT}"
  ; Asked before anything is closed, so Cancel leaves everything running.
  Call AskToClosePrograms
  Call CloseRunningDesktop
  Call CloseRunningPrograms
  Call ProgramsClosed
  SetOutPath "$INSTDIR"
  File /r "${UC_DIST}\*.*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ; The Start menu: the folder, one entry per application.
  ; Texter was listed under its program's name before its desktop entry named
  ; it UltraTexter: an update takes the old one away.
  CreateDirectory "$SMPROGRAMS\${PRODUCT}"
  Delete "$SMPROGRAMS\${PRODUCT}\Texter.lnk"
  !include "${UC_SHORTCUTS}"

  ; Apps & features.
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "${PRODUCT}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${UC_VERSION}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  IfFileExists "$INSTDIR\UltraDesktop.exe" 0 +2
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\UltraDesktop.exe"
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "EstimatedSize" "$0"
  WriteRegStr HKCU "${SETUP_KEY}" "InstallDir" "$INSTDIR"

  ; "UltraDesktop" in a Run box - Task Manager's "Run new task" among them.
  IfFileExists "$INSTDIR\UltraDesktop.exe" 0 +3
    WriteRegStr HKCU "${APP_PATHS_KEY}" "" "$INSTDIR\UltraDesktop.exe"
    WriteRegStr HKCU "${APP_PATHS_KEY}" "Path" "$INSTDIR"
  Call KeepDesktopLayout
  ; The desktop closed above, back the way it ran.
  Call StartDesktopAgain
SectionEnd

; The folder chosen on the directory page. Installing into a folder that
; already holds the framework DLLs of another package or version replaces
; them, and every program there that is not part of this package then refuses
; to start ("the UltraCanvas library it loaded is from another build" -
; UltraCanvasWindowsLibraryCheck.cpp); before that check they crashed. The
; folder of this installation itself, and one holding this very version, are
; updates and pass without a question. UltraCanvas-Package.ini, which every
; package carries (package-win.sh), says what is there; a folder with the DLL
; but without it holds programs from an older package or from elsewhere.
Function CheckInstallFolder
  ReadRegStr $0 HKCU "${SETUP_KEY}" "InstallDir"
  StrCmp $0 $INSTDIR folderFine
  IfFileExists "$INSTDIR\libUltraCanvas.dll" folderHasDlls
  IfFileExists "$INSTDIR\libVideoFX.dll" folderHasDlls folderFine
folderHasDlls:
  ReadINIStr $1 "$INSTDIR\UltraCanvas-Package.ini" "Package" "Version"
  ReadINIStr $2 "$INSTDIR\UltraCanvas-Package.ini" "Package" "Arch"
  StrCmp "$1|$2" "${UC_VERSION}|${UC_ARCH}" folderFine
  StrCpy $3 "the DLLs of programs from another package (an older one, or one from elsewhere)"
  StrCmp $1 "" folderAsk
  StrCpy $3 "UltraCanvas $1 ($2)"
folderAsk:
  MessageBox MB_YESNO|MB_ICONEXCLAMATION|MB_DEFBUTTON2 \
    "This folder already holds $3:$\r$\n$\r$\n$INSTDIR$\r$\n$\r$\nInstalling ${PRODUCT} ${UC_VERSION} here replaces those DLLs, and any program in the folder that is not part of this package will no longer start. Programs from different packages should each have a folder of their own.$\r$\n$\r$\nInstall into this folder anyway?" \
    /SD IDYES IDYES folderFine
  Abort   ; back to the directory page
folderFine:
FunctionEnd

; A desktop that runs while the files are replaced: its files are in use,
; and the new desktop would start beside it. Closed here, and how it ran
; noted in $DesktopWasRunning for StartDesktopAgain - "shell" (the
; session's shell, through UltraCanvasShellGuard), "session" (started by
; the sign-in beside Explorer) or "plain" (started by hand); empty when
; none ran. As the shell, the guard goes first: it would start the desktop
; again, or Explorer, the moment the desktop ended. The desktop is asked to
; close before it is ended, so what it keeps is saved.
Function CloseRunningDesktop
  StrCpy $DesktopWasRunning ""
  Call IsDesktopRunning
  Pop $0
  StrCmp $0 "1" 0 closeDone
  StrCpy $DesktopWasRunning "plain"
  ReadRegStr $1 HKCU "${RUN_KEY}" "UltraCanvas Desktop"
  StrCmp $1 "" +2
    StrCpy $DesktopWasRunning "session"
  ReadRegStr $1 HKCU "${WINLOGON_KEY}" "Shell"
  ${StrStr} $2 $1 "UltraCanvasShellGuard.exe"
  StrCmp $2 "" closeAsk
    StrCpy $DesktopWasRunning "shell"
    nsExec::Exec 'taskkill /F /IM UltraCanvasShellGuard.exe'
    Pop $0
closeAsk:
  Call EndDesktop
closeDone:
FunctionEnd

; The same two functions for setup and for the uninstaller, whose own
; functions carry "un." (and use StrFunc's UnStrStr).
!macro DESKTOP_PROCESS_FUNCTIONS UN
; Pushes "1" when an UltraDesktop runs in this session, else "0".
Function ${UN}IsDesktopRunning
  nsExec::ExecToStack 'tasklist /FI "IMAGENAME eq UltraDesktop.exe" /NH'
  Pop $R0   ; exit code
  Pop $R1   ; what it printed
  !if "${UN}" == ""
    ${StrStr} $R2 $R1 "UltraDesktop.exe"
  !else
    ${UnStrStr} $R2 $R1 "UltraDesktop.exe"
  !endif
  StrCmp $R2 "" 0 +3
    Push "0"
    Return
  Push "1"
FunctionEnd

; Closes every running UltraDesktop: asked first, so what it keeps is
; saved, and ended after five seconds. A shell guard must be gone before
; (it starts an ended desktop again).
Function ${UN}EndDesktop
  Call ${UN}IsDesktopRunning
  Pop $0
  StrCmp $0 "1" 0 endDone
  DetailPrint "Closing the running UltraDesktop"
  nsExec::Exec 'taskkill /IM UltraDesktop.exe'
  Pop $0
  StrCpy $3 0
endWait:
  Call ${UN}IsDesktopRunning
  Pop $0
  StrCmp $0 "1" 0 endDone
  IntOp $3 $3 + 1
  IntCmp $3 10 endForce 0 endForce   ; five seconds to close
  Sleep 500
  Goto endWait
endForce:
  nsExec::Exec 'taskkill /F /IM UltraDesktop.exe'
  Pop $0
  Sleep 1000
endDone:
FunctionEnd
!macroend
!insertmacro DESKTOP_PROCESS_FUNCTIONS ""
!insertmacro DESKTOP_PROCESS_FUNCTIONS "un."

; Every other program of the folder (UltraCanvasClosePrograms.nsh): the
; desktop is not named among the open ones - CloseRunningDesktop closes it
; and starts it again, as it does when setup stops on a program that would
; not close.
!define UC_KEEP_OPEN "'UltraDesktop','UltraCanvasShellGuard'"
!define UC_PROGRAMS_KEPT StartDesktopAgain
!include "${__FILEDIR__}\UltraCanvasClosePrograms.nsh"

; The desktop CloseRunningDesktop closed, started the way it ran: what the
; sign-in starts (the shell setting, the Run entry), or the desktop alone.
Function StartDesktopAgain
  StrCmp $DesktopWasRunning "" againDone
  IfFileExists "$INSTDIR\UltraDesktop.exe" 0 againDone
  StrCmp $DesktopWasRunning "shell" 0 againSession
    ReadRegStr $0 HKCU "${WINLOGON_KEY}" "Shell"
    StrCmp $0 "" againPlain
    Exec $0
    Goto againDone
againSession:
  StrCmp $DesktopWasRunning "session" 0 againPlain
    ReadRegStr $0 HKCU "${RUN_KEY}" "UltraCanvas Desktop"
    StrCmp $0 "" againPlain
    Exec $0
    Goto againDone
againPlain:
  Exec '"$INSTDIR\UltraDesktop.exe"'
againDone:
FunctionEnd

; The finish page's choice: switched over, and the desktop started now. With
; a desktop already running, this start quits (UltraCanvasSingleInstance):
; no second one opens.
Function UseUltraDesktop
  IfFileExists "$INSTDIR\UltraDesktop.exe" 0 +2
    Exec '"$INSTDIR\UltraDesktop.exe" --use-as-desktop'
FunctionEnd

; ===== UNINSTALL =====
Section "Uninstall"
  ; The registry as the programs see it. The uninstaller is a 32-bit
  ; program, which Windows shows its own copy of Software\Classes\CLSID
  ; (Wow6432Node); the 64-bit programs (x86_64 and arm64 alike) register
  ; their notification activators in the other one. The rest of HKCU is
  ; the same in both views.
  SetRegView 64

  ; The open programs named before anything changes: Cancel leaves them
  ; and the installation as they are.
  Call un.AskToClosePrograms

  ; The Windows desktop first, whatever else fails: no start at sign-in,
  ; the taskbar as it was before the switch. A desktop the sign-in started
  ; sees the switch gone and closes within a second, so its files are free
  ; to remove when the list below gets to them.
  IfFileExists "$INSTDIR\UltraDesktop.exe" 0 +3
    ExecWait '"$INSTDIR\UltraDesktop.exe" --restore-desktop'
    Sleep 1500

  ; The same, should UltraDesktop no longer run: a shell setting naming the
  ; guard about to be deleted would leave the next sign-in without any
  ; desktop, and a start beside Explorer would point at nothing.
  ReadRegStr $0 HKCU "${WINLOGON_KEY}" "Shell"
  ${UnStrStr} $1 $0 "UltraCanvasShellGuard.exe"
  StrCmp $1 "" +2
    DeleteRegValue HKCU "${WINLOGON_KEY}" "Shell"
  DeleteRegValue HKCU "${RUN_KEY}" "UltraCanvas Desktop"

  ; As the session's shell, the guard starts Explorer once UltraDesktop has
  ; closed, then ends, and holds its own file until then: five seconds for
  ; it to finish. A guard still there after that (its desktop hung, or it
  ; did) is ended - without its children (no /T): the Explorer it started
  ; is one of them - and Explorer is started here unless one runs, so the
  ; session is never left without a desktop.
  StrCpy $2 0
  guard_wait:
    ClearErrors
    Delete "$INSTDIR\UltraCanvasShellGuard.exe"
    IfErrors 0 guard_gone
    IntOp $2 $2 + 1
    IntCmp $2 10 guard_end
    Sleep 500
    Goto guard_wait
  guard_end:
    DetailPrint "Ending UltraCanvasShellGuard"
    nsExec::Exec 'taskkill /F /IM UltraCanvasShellGuard.exe'
    Pop $0
    nsExec::ExecToStack 'tasklist /FI "IMAGENAME eq explorer.exe" /NH'
    Pop $0
    Pop $1
    ${UnStrStr} $3 $1 "explorer.exe"
    StrCmp $3 "" 0 guard_retry
      Exec '"$WINDIR\explorer.exe"'
  guard_retry:
    ; The file is free once the process has gone: a few seconds at most.
    StrCpy $2 0
  guard_retry_loop:
    Sleep 500
    ClearErrors
    Delete "$INSTDIR\UltraCanvasShellGuard.exe"
    IfErrors 0 guard_gone
    IntOp $2 $2 + 1
    IntCmp $2 10 guard_gone
    Goto guard_retry_loop
  guard_gone:

  ; A desktop still running - one started by hand, which the switch back
  ; above does not close, or one that hung - holds its files: closed like
  ; setup does, now that no guard is left to start it again.
  Call un.EndDesktop
  ; And every other program of the folder - UltraClipboard in the
  ; background among them - whose files would otherwise stay behind.
  Call un.CloseRunningPrograms
  Call un.ProgramsClosed

  RMDir /r "$SMPROGRAMS\${PRODUCT}"

  ; What the installer put there, file by file; a folder only goes when it
  ; is empty, so nothing the user keeps in it is lost.
  !include "${UC_REMOVE}"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"

  ; The notification identities: each application's toast registration
  ; (Software\Classes\AppUserModelId\<id>) and its activator's class
  ; (Software\Classes\CLSID\<clsid>), then the list naming them. Read
  ; whole first: the values are counted by index.
  StrCpy $3 0
  notify_loop:
    ClearErrors
    EnumRegValue $4 HKCU "${NOTIFY_KEY}" $3
    IfErrors notify_done
    StrCmp $4 "" notify_done
    ReadRegStr $5 HKCU "${NOTIFY_KEY}" $4
    DeleteRegKey HKCU "Software\Classes\AppUserModelId\$4"
    StrCmp $5 "" +2
      DeleteRegKey HKCU "Software\Classes\CLSID\$5"
    IntOp $3 $3 + 1
    Goto notify_loop
  notify_done:
  DeleteRegKey HKCU "${NOTIFY_KEY}"

  DeleteRegKey HKCU "${UNINSTALL_KEY}"
  DeleteRegKey HKCU "${SETUP_KEY}"
  DeleteRegKey HKCU "${APP_PATHS_KEY}"
SectionEnd

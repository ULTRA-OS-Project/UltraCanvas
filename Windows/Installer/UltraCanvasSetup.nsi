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
;   - Start menu: a folder "UltraCanvas" with one entry per application.
;   - Apps & features: an entry with the version, the size and the
;     uninstaller.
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
; Version: 0.6.0 - every program running from the folder is closed before the
;                  files are copied or removed, not only UltraDesktop: a
;                  second install no longer stops at "Error opening file for
;                  writing" on UltraClipboard.exe (started in the background
;                  by the desktop) or on any other open program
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
; Last Modified: 2026-12-19
; Author: UltraCanvas Framework / ULTRA OS

Unicode true
ManifestDPIAware true

; !ifndef negates each name, so "|" reads "any one of them missing".
!ifndef UC_VERSION | UC_ARCH | UC_DIST | UC_OUTFILE | UC_SHORTCUTS | UC_REMOVE | UC_LICENSE
  !error "Build through scripts/build-windows-installer.sh, which defines UC_VERSION, UC_ARCH, UC_DIST, UC_OUTFILE, UC_SHORTCUTS, UC_REMOVE and UC_LICENSE"
!endif

!include "MUI2.nsh"
!include "FileFunc.nsh"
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
  CreateDirectory "$SMPROGRAMS\${PRODUCT}"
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

; The programs running from the installation folder - by their path, so the
; same application installed in another folder (UltraCanvasAppSetup.nsi) is
; never touched - found and closed by Windows PowerShell, which every
; supported Windows has. The folder reaches it in the environment
; (UC_SETUP_DIR), never inside the command, where a quote in the path (the
; account O'Brien) would break it. Its 64-bit copy on a 64-bit Windows: setup
; is a 32-bit program, and a 32-bit PowerShell cannot read the path of a
; 64-bit process. Each script prints one line - the names, ", " between -
; or nothing.
;
; The open programs with a window, but the desktop: CloseRunningDesktop
; closes it, and starts it again.
!define PS_OPEN_PROGRAMS "$$d=$$env:UC_SETUP_DIR.TrimEnd('\')+'\';$$s=@(Get-Process|?{$$_.MainWindowHandle -ne 0 -and ('UltraDesktop','UltraCanvasShellGuard' -notcontains $$_.ProcessName) -and $$(try{$$_.Path.StartsWith($$d,'OrdinalIgnoreCase')}catch{$$false})}|%{$$_.ProcessName}|sort -u) -join ', ';if($$s){$$s}"
; Every program of the folder: one with a window is asked to close (its
; own question about unsaved work comes up) and given ten seconds; then
; whatever still runs - the background ones from the start - is ended.
!define PS_CLOSE_PROGRAMS "$$d=$$env:UC_SETUP_DIR.TrimEnd('\')+'\';$$l=@(Get-Process|?{$$_.Id -ne $$PID -and $$(try{$$_.Path.StartsWith($$d,'OrdinalIgnoreCase')}catch{$$false})});$$w=@($$l|?{$$_.MainWindowHandle -ne 0 -and $$_.CloseMainWindow()});$$t=(Get-Date).AddSeconds(10);foreach($$p in $$w){[void]$$p.WaitForExit([Math]::Max(0,[int]($$t-(Get-Date)).TotalMilliseconds))};foreach($$p in $$l){try{if(-not $$p.HasExited){$$p.Kill();[void]$$p.WaitForExit(5000)}}catch{}};$$s=@($$l|%{$$_.ProcessName}|sort -u) -join ', ';if($$s){$$s}"

!macro PROGRAM_PROCESS_FUNCTIONS UN
; Runs the script in $R8 on the installation folder; its line in $R1
; ("" when it printed nothing, or PowerShell did not run).
Function ${UN}RunPowerShell
  System::Call 'Kernel32::SetEnvironmentVariable(t "UC_SETUP_DIR", t "$INSTDIR")'
  StrCpy $R9 "$WINDIR\Sysnative\WindowsPowerShell\v1.0\powershell.exe"
  IfFileExists $R9 +2
    StrCpy $R9 "$SYSDIR\WindowsPowerShell\v1.0\powershell.exe"
  nsExec::ExecToStack '"$R9" -NoProfile -NonInteractive -Command "$R8"'
  Pop $R0   ; exit code, or "error" when it did not start
  Pop $R1   ; what it printed
  StrCmp $R0 "0" +3
    StrCpy $R1 ""
    Return
  ; The line without its line break.
  StrCpy $R2 $R1 "" -2
  StrCmp $R2 "$\r$\n" 0 +2
    StrCpy $R1 $R1 -2
FunctionEnd

; The programs of the folder that have a window are named before any of
; them is closed: OK closes them, Cancel stops here with everything still
; running. A silent run closes them.
Function ${UN}AskToClosePrograms
  StrCpy $R8 "${PS_OPEN_PROGRAMS}"
  Call ${UN}RunPowerShell
  StrCmp $R1 "" askDone
  MessageBox MB_OKCANCEL|MB_ICONEXCLAMATION \
    "These programs are open and use files that setup must replace or remove:$\r$\n$\r$\n$R1$\r$\n$\r$\nSave your work in them, then click OK to close them - or Cancel to stop setup." \
    /SD IDOK IDOK askDone
  Abort "Stopped: $R1 still open."
askDone:
FunctionEnd

; Closes every program running from the folder (PS_CLOSE_PROGRAMS).
Function ${UN}CloseRunningPrograms
  StrCpy $R8 "${PS_CLOSE_PROGRAMS}"
  Call ${UN}RunPowerShell
  StrCmp $R1 "" +2
    DetailPrint "Closed: $R1"
FunctionEnd

; Should one still run - PowerShell missing or kept from running, or a
; program that would not end - its .exe cannot be opened for writing: named
; here, with Retry and Cancel (Cancel in a silent run), instead of Windows'
; "Error opening file for writing" on every file it holds. The uninstaller
; itself is left out (it runs from a copy elsewhere, but an older one may
; run in place).
Function ${UN}ProgramsClosed
programsRetry:
  ClearErrors
  FindFirst $R0 $R1 "$INSTDIR\*.exe"
programsLoop:
  IfErrors programsDone
  StrCmp $R1 "" programsDone
  StrCmp $R1 "Uninstall.exe" programsNext
  FileOpen $R2 "$INSTDIR\$R1" a
  IfErrors programsBusy
  FileClose $R2
programsNext:
  ClearErrors
  FindNext $R0 $R1
  Goto programsLoop
programsBusy:
  FindClose $R0
  MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION \
    "$R1 is still running from$\r$\n$INSTDIR$\r$\n$\r$\nClose it, then click Retry. A program without a window is ended in Task Manager (Details)." \
    /SD IDCANCEL IDRETRY programsRetry
  !if "${UN}" == ""
    ; The desktop closed for the update comes back as it was.
    Call StartDesktopAgain
  !endif
  Abort "$R1 is running; close it and start again."
programsDone:
  FindClose $R0
FunctionEnd
!macroend
!insertmacro PROGRAM_PROCESS_FUNCTIONS ""
!insertmacro PROGRAM_PROCESS_FUNCTIONS "un."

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

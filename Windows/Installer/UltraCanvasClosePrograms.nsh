; Windows/Installer/UltraCanvasClosePrograms.nsh
; Closing the programs that run from an installation folder before setup
; replaces their files or the uninstaller removes them - shared by the
; suite's installer (UltraCanvasSetup.nsi) and that of one application on its
; own (UltraCanvasAppSetup.nsi).
;
; A running program holds its .exe, which can then be neither replaced nor
; removed: setup stopped at Windows' "Error opening file for writing" on the
; first one (UltraClipboard.exe, which UltraDesktop starts in the
; background). So, in this order:
;
;   AskToClosePrograms    the programs with a window are named first: OK
;                         closes them, Cancel stops with nothing closed (a
;                         silent run closes them)
;   CloseRunningPrograms  those with a window are asked to close - their own
;                         question about unsaved work comes up - and given
;                         ten seconds; whatever still runs, the background
;                         ones from the start, is ended
;   ProgramsClosed        one still holding its .exe (PowerShell missing or
;                         kept from running, a program that would not end) is
;                         named, with Retry and Cancel (Cancel in a silent
;                         run), instead of the file error
;
; and the same with "un." for the uninstaller. Only programs started from
; this folder, found by their path: the same application installed in
; another folder keeps running. Setup or the uninstaller itself is never
; among them, though an uninstaller run in place (_?=) runs from the folder.
;
; Defines, before the !include:
;   UC_KEEP_OPEN      optional: the names (PowerShell's process names,
;                     without .exe, quoted and comma-separated) that
;                     AskToClosePrograms does not name - a program setup
;                     closes and starts again on its own, as the suite's
;                     UltraDesktop
;   UC_PROGRAMS_KEPT  optional: a function of setup (not of the
;                     uninstaller) called when ProgramsClosed stops on
;                     Cancel - to start again what was closed before it
;
; Uses $R0-$R2, $R8 and $R9.
;
; Version: 0.1.0 - out of UltraCanvasSetup.nsi, for the single-application
;                  installer as well; setup and an uninstaller run in place
;                  are never among the programs closed
; Last Modified: 2026-12-19
; Author: UltraCanvas Framework / ULTRA OS

!ifndef UC_CLOSE_PROGRAMS_NSH
!define UC_CLOSE_PROGRAMS_NSH

!ifndef UC_KEEP_OPEN
  !define UC_KEEP_OPEN "''"
!endif

; The programs are found and closed by Windows PowerShell, which every
; supported Windows has. The folder reaches it in the environment
; (UC_SETUP_DIR), never inside the command, where a quote in the path (the
; account O'Brien) would break it; so does the process of setup itself
; (UC_SETUP_PID), which an uninstaller run in place is. Each script prints
; one line - the names, ", " between - or nothing.
;
; The open programs with a window, but those UC_KEEP_OPEN names.
!define PS_OPEN_PROGRAMS "$$d=$$env:UC_SETUP_DIR.TrimEnd('\')+'\';$$s=@(Get-Process|?{$$_.MainWindowHandle -ne 0 -and $$_.Id -ne [int]$$env:UC_SETUP_PID -and (${UC_KEEP_OPEN} -notcontains $$_.ProcessName) -and $$(try{$$_.Path.StartsWith($$d,'OrdinalIgnoreCase')}catch{$$false})}|%{$$_.ProcessName}|sort -u) -join ', ';if($$s){$$s}"
; Every program of the folder: one with a window is asked to close and
; given ten seconds; then whatever still runs is ended.
!define PS_CLOSE_PROGRAMS "$$d=$$env:UC_SETUP_DIR.TrimEnd('\')+'\';$$l=@(Get-Process|?{$$_.Id -ne $$PID -and $$_.Id -ne [int]$$env:UC_SETUP_PID -and $$(try{$$_.Path.StartsWith($$d,'OrdinalIgnoreCase')}catch{$$false})});$$w=@($$l|?{$$_.MainWindowHandle -ne 0 -and $$_.CloseMainWindow()});$$t=(Get-Date).AddSeconds(10);foreach($$p in $$w){[void]$$p.WaitForExit([Math]::Max(0,[int]($$t-(Get-Date)).TotalMilliseconds))};foreach($$p in $$l){try{if(-not $$p.HasExited){$$p.Kill();[void]$$p.WaitForExit(5000)}}catch{}};$$s=@($$l|%{$$_.ProcessName}|sort -u) -join ', ';if($$s){$$s}"

!macro UC_CLOSE_PROGRAMS_FUNCTIONS UN
; Runs the script in $R8 on the installation folder; its line in $R1
; ("" when it printed nothing, or PowerShell did not run). The 64-bit
; PowerShell on a 64-bit Windows: setup is a 32-bit program, and a 32-bit
; PowerShell cannot read the path of a 64-bit process.
Function ${UN}RunPowerShell
  System::Call 'Kernel32::SetEnvironmentVariable(t "UC_SETUP_DIR", t "$INSTDIR")'
  System::Call 'Kernel32::GetCurrentProcessId()i.R9'
  System::Call 'Kernel32::SetEnvironmentVariable(t "UC_SETUP_PID", t "$R9")'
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

Function ${UN}CloseRunningPrograms
  StrCpy $R8 "${PS_CLOSE_PROGRAMS}"
  Call ${UN}RunPowerShell
  StrCmp $R1 "" +2
    DetailPrint "Closed: $R1"
FunctionEnd

; The uninstaller is left out: an update runs the earlier one in place.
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
    !ifdef UC_PROGRAMS_KEPT
      Call ${UC_PROGRAMS_KEPT}
    !endif
  !endif
  Abort "$R1 is running; close it and start again."
programsDone:
  FindClose $R0
FunctionEnd
!macroend
!insertmacro UC_CLOSE_PROGRAMS_FUNCTIONS ""
!insertmacro UC_CLOSE_PROGRAMS_FUNCTIONS "un."

!endif

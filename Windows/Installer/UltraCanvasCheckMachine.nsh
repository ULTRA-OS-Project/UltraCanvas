; Windows/Installer/UltraCanvasCheckMachine.nsh
; Setup refuses a computer whose processor cannot run the programs it
; installs - shared by the suite's installer (UltraCanvasSetup.nsi) and that
; of one application on its own (UltraCanvasAppSetup.nsi).
;
; Both downloads, x86_64 and arm64, are the same 32-bit Intel program with
; different files inside (NSIS has no other), so setup itself starts on every
; Windows and says nothing of what it carries. The arm64 one put ARM programs
; on Intel and AMD computers, where Windows refuses each of them with "This
; app can't run on your PC" ("Diese App kann auf dem PC nicht ausgeführt
; werden") - words that name neither the processor nor the right download.
;
;   setup    processor (Windows)      what happens
;   arm64    ARM                      installs
;   arm64    Intel / AMD              refused, the x86_64 download named
;   x86_64   Intel / AMD, 64-bit      installs
;   x86_64   ARM, Windows 11          asked: it runs, emulated and slower than
;                                     the arm64 one (a silent run installs)
;   x86_64   ARM, Windows 10          refused: it emulates 32-bit programs only
;   either   a 32-bit Windows         refused
;
; Refused is exit code 216, Windows' own for a program of another machine
; type (ERROR_EXE_MACHINE_TYPE_MISMATCH), with nothing installed or changed.
;
; Call CheckMachine first in .onInit, before setup looks at anything else.
; Defines, before the !include: UC_ARCH (x86_64 or arm64) and UC_SETUP_NAME,
; what is being installed.
; Version: 0.1.0
; Author: UltraCanvas Framework / ULTRA OS

!ifndef UC_CHECK_MACHINE_NSH
!define UC_CHECK_MACHINE_NSH

!include "LogicLib.nsh"
!include "WinVer.nsh"
!include "x64.nsh"

!define UC_WRONG_MACHINE 216

!macro UC_REFUSE_MACHINE TEXT
  MessageBox MB_OK|MB_ICONSTOP "${TEXT}" /SD IDOK
  SetErrorLevel ${UC_WRONG_MACHINE}
  Quit
!macroend

Function CheckMachine
!if "${UC_ARCH}" == "arm64"
  ${If} ${IsNativeARM64}
    Return
  ${EndIf}
  ${If} ${IsNativeAMD64}
    !insertmacro UC_REFUSE_MACHINE "This is the setup of ${UC_SETUP_NAME} for ARM processors. This computer has an Intel or AMD processor, where the programs would not start.$\r$\n$\r$\nPlease download the setup for Intel and AMD: the name of its file ends in $\"x86_64.exe$\"."
  ${EndIf}
!else if "${UC_ARCH}" == "x86_64"
  ${If} ${IsNativeAMD64}
    Return
  ${EndIf}
  ${If} ${IsNativeARM64}
    ; x64 programs run on ARM from Windows 11 (build 22000) on.
    ${IfNot} ${AtLeastBuild} 22000
      !insertmacro UC_REFUSE_MACHINE "This is the setup of ${UC_SETUP_NAME} for Intel and AMD processors. This computer has an ARM processor, where the programs would not start.$\r$\n$\r$\nPlease download the setup for ARM: the name of its file ends in $\"arm64.exe$\"."
    ${EndIf}
    MessageBox MB_OKCANCEL|MB_ICONINFORMATION|MB_DEFBUTTON2 \
      "This is the setup of ${UC_SETUP_NAME} for Intel and AMD processors. This computer has an ARM processor: the programs run, but slower than the ones made for it.$\r$\n$\r$\nThe name of the setup for ARM ends in $\"arm64.exe$\". Click Cancel to download that one instead, or OK to install this one." \
      /SD IDOK IDOK machineFine
    SetErrorLevel ${UC_WRONG_MACHINE}
    Quit
  machineFine:
    Return
  ${EndIf}
!else
  !error "UC_ARCH is '${UC_ARCH}': UltraCanvasCheckMachine.nsh knows x86_64 and arm64"
!endif
  !insertmacro UC_REFUSE_MACHINE "${UC_SETUP_NAME} needs a 64-bit Windows, and this one is a 32-bit Windows: the programs would not start."
FunctionEnd

!endif

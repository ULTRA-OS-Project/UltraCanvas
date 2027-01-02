; Windows/Installer/UltraCanvasAppSetup.nsi
; The Windows installer of ONE application on its own - UltraMail for a
; download page, say - beside the suite's installer (UltraCanvasSetup.nsi),
; never in its place.
;
; It installs exactly the folder scripts/package-store-app.sh cut out of the
; suite for that application - the program, the DLLs its import tables
; reach, its plug-ins and companions (UltraFeedback), the media - and ran
; from there before calling it done, so the installer, the store package and
; the suite never disagree about what the application needs. Built by
; scripts/build-windows-installer.sh --app <App> (which
; `scripts/package-store-app.sh <App> --installer` calls), which generates
; the removal list included below.
;
;   - For this account only: %LOCALAPPDATA%\Programs\<Name>, no
;     administrator rights, no UAC prompt.
;   - A computer whose processor cannot run the programs - the arm64 setup on
;     an Intel or AMD one - is refused before anything is installed, with the
;     download it needs named (UltraCanvasCheckMachine.nsh).
;   - Start menu: one entry, the application under its name.
;   - Apps & features: an entry of its own - the application's own version,
;     its icon, its size and its uninstaller - apart from the suite's.
;   - "<App>" works in Run boxes (App Paths).
;   - The file types the application opens: it is offered in "Open with", and
;     takes the double-click of those nothing else opens - UltraTexter that
;     of Markdown (UltraCanvasFileTypes.nsh).
;   - Finish page: "Start <Name>", ticked.
;   - Installed over an earlier version in the same folder: that version's
;     uninstaller runs first, so a file the new version no longer has does
;     not stay behind.
;   - A program of the installation still running holds its file, which can
;     be neither replaced nor removed: setup and the uninstaller close every
;     program running from the folder first, as the suite's do
;     (UltraCanvasClosePrograms.nsh). Those with a window are named before
;     any is closed (OK closes them, Cancel stops setup - a mail client may
;     hold a message being written) and asked to close, so their own
;     question about unsaved work comes up; one in the background, which no
;     window shows, is ended. One that still holds its file is named with
;     Retry / Cancel. The same application installed in another folder - in
;     the suite's, say - keeps running.
;   - UltraCanvas-Package.ini names the package in the folder, as the suite's
;     does: a program refused for a framework DLL from another build says
;     which package it came from (UltraCanvasWindowsLibraryCheck.cpp), and
;     the directory page reads it before installing over another package.
;   - Uninstall: exactly the files the installer put there - never anything
;     else in the folder - and the notification identities of the programs
;     in this folder (their AppUserModelIDs and activators, listed under
;     HKCU\Software\UltraCanvas\Notifications), not those of the suite or of
;     another installation of the same application. The file types go as
;     well, to the suite's copy of the application where there is one.
;
; Defines (all given by the build script):
;   UC_APP          the executable's name without .exe: UltraMail
;   UC_PRODUCT      the name a person reads (the desktop entry's Name=)
;   UC_COMMENT      optional: what it does (the desktop entry's Comment=)
;   UC_VERSION      the application's own version, "0.10.107"
;   UC_FILEVERSION  the same in four parts, "0.10.107.0"
;   UC_ARCH         x86_64 or arm64
;   UC_DIST         the application's folder
;   UC_OUTFILE      the installer to write
;   UC_REMOVE       the generated list of what to remove (Delete / RMDir lines)
;   UC_FILE_TYPES   optional: the generated list of file types
;                   (scripts/windows_file_types.py); an application that opens
;                   no files has none
;   UC_LICENSE      the licence text shown before installing
;   UC_ICON         optional: the installer's icon (.ico)
; Author: UltraCanvas Framework / ULTRA OS

Unicode true
ManifestDPIAware true

; !ifndef negates each name, so "|" reads "any one of them missing".
!ifndef UC_APP | UC_PRODUCT | UC_VERSION | UC_FILEVERSION | UC_ARCH | UC_DIST | UC_OUTFILE | UC_REMOVE | UC_LICENSE
  !error "Build through scripts/build-windows-installer.sh --app <App>, which defines UC_APP, UC_PRODUCT, UC_VERSION, UC_FILEVERSION, UC_ARCH, UC_DIST, UC_OUTFILE, UC_REMOVE and UC_LICENSE"
!endif

!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "StrFunc.nsh"
${UnStrStr}

!define PUBLISHER "ULTRA OS Development GmbH"
; Keys of its own. The suite's are "UltraCanvas" and Software\UltraCanvas\Setup,
; which the suite's uninstaller deletes whole - with anything under them.
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\UltraCanvas.${UC_APP}"
!define SETUP_PARENT_KEY "Software\UltraCanvas\AppSetup"
!define SETUP_KEY "${SETUP_PARENT_KEY}\${UC_APP}"
!define APP_PATHS_KEY "Software\Microsoft\Windows\CurrentVersion\App Paths\${UC_APP}.exe"
; One value per notification identity: the AppUserModelID, its activator's
; CLSID as the data (UltraCanvasWindowsNotificationActivation.cpp). Shared
; with the suite and every other installation.
!define NOTIFY_KEY "Software\UltraCanvas\Notifications"
!define PACKAGE_INI "UltraCanvas-Package.ini"

Name "${UC_PRODUCT}"
OutFile "${UC_OUTFILE}"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\${UC_PRODUCT}"
InstallDirRegKey HKCU "${SETUP_KEY}" "InstallDir"
SetCompressor /SOLID lzma
BrandingText "${UC_PRODUCT} ${UC_VERSION} (${UC_ARCH})"
VIProductVersion "${UC_FILEVERSION}"
VIAddVersionKey "ProductName" "${UC_PRODUCT}"
VIAddVersionKey "ProductVersion" "${UC_VERSION}"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "${UC_PRODUCT} Setup"
VIAddVersionKey "FileVersion" "${UC_VERSION}"
VIAddVersionKey "LegalCopyright" "${PUBLISHER}"

!ifdef UC_ICON
  !define MUI_ICON "${UC_ICON}"
  !define MUI_UNICON "${UC_ICON}"
!endif
!define MUI_ABORTWARNING

; ===== PAGES =====
!ifdef UC_COMMENT
  !define WELCOME_WHAT "${UC_COMMENT}.$\r$\n$\r$\n"
!else
  !define WELCOME_WHAT ""
!endif
!define MUI_WELCOMEPAGE_TEXT "This installs ${UC_PRODUCT} ${UC_VERSION} for your account.$\r$\n$\r$\n${WELCOME_WHAT}No administrator rights are needed, and nothing changes for other accounts on this computer."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${UC_LICENSE}"
; Before anything is copied: a folder that holds another package's DLLs.
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE CheckInstallFolder
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\${UC_APP}.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Start ${UC_PRODUCT}"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; ===== START =====
!define UC_SETUP_NAME "${UC_PRODUCT}"
!include "${__FILEDIR__}\UltraCanvasCheckMachine.nsh"

Function .onInit
  Call CheckMachine
FunctionEnd

; ===== FILE TYPES =====
; Before the section that reads the generated list: the macros it uses are
; defined here. The suite's setup is the other installer that may have a copy
; of the application.
!ifdef UC_FILE_TYPES
  !define UC_FILE_TYPES_OTHER "Software\UltraCanvas\Setup"
  !include "${__FILEDIR__}\UltraCanvasFileTypes.nsh"
!endif

; ===== INSTALL =====
Section "${UC_PRODUCT}"
  ; Named before anything is closed, so Cancel leaves everything running.
  Call AskToClosePrograms
  Call CloseRunningPrograms
  Call ProgramsClosed
  Call RemovePreviousVersion
  SetOutPath "$INSTDIR"
  File /r "${UC_DIST}\*.*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  ; Which package filled this folder (package-win.sh writes the suite's).
  WriteINIStr "$INSTDIR\${PACKAGE_INI}" "Package" "Name" "${UC_PRODUCT}"
  WriteINIStr "$INSTDIR\${PACKAGE_INI}" "Package" "Version" "${UC_VERSION}"
  WriteINIStr "$INSTDIR\${PACKAGE_INI}" "Package" "Arch" "${UC_ARCH}"

  ; The Start menu: the application itself, no folder for one entry.
  CreateShortCut "$SMPROGRAMS\${UC_PRODUCT}.lnk" "$INSTDIR\${UC_APP}.exe"

  ; Apps & features.
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "${UC_PRODUCT}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${UC_VERSION}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\${UC_APP}.exe"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "EstimatedSize" "$0"
  WriteRegStr HKCU "${SETUP_KEY}" "InstallDir" "$INSTDIR"

  ; "<App>" in a Run box.
  WriteRegStr HKCU "${APP_PATHS_KEY}" "" "$INSTDIR\${UC_APP}.exe"
  WriteRegStr HKCU "${APP_PATHS_KEY}" "Path" "$INSTDIR"

  !ifdef UC_FILE_TYPES
    Call RegisterFileTypesStart
    !include "${UC_FILE_TYPES}"
    Call RegisterFileTypesEnd
  !endif
SectionEnd

; The folder chosen on the directory page. Installing into a folder that
; already holds the framework DLLs of another package - the suite's folder,
; another application's - replaces them, and every program there that is
; not part of this package then refuses to start ("the UltraCanvas library
; it loaded is from another build" - UltraCanvasWindowsLibraryCheck.cpp).
; This installation's own folder, and one that already holds this
; application (an earlier version, installed before its registry entry was
; lost), are updates and pass without a question. UltraCanvas-Package.ini
; says what is there; a folder with the DLL but without it holds programs
; from an older package or from elsewhere.
Function CheckInstallFolder
  ReadRegStr $0 HKCU "${SETUP_KEY}" "InstallDir"
  StrCmp $0 $INSTDIR folderFine
  IfFileExists "$INSTDIR\libUltraCanvas.dll" folderHasDlls
  IfFileExists "$INSTDIR\libVideoFX.dll" folderHasDlls folderFine
folderHasDlls:
  ReadINIStr $1 "$INSTDIR\${PACKAGE_INI}" "Package" "Name"
  ReadINIStr $2 "$INSTDIR\${PACKAGE_INI}" "Package" "Version"
  ReadINIStr $3 "$INSTDIR\${PACKAGE_INI}" "Package" "Arch"
  StrCmp "$1|$3" "${UC_PRODUCT}|${UC_ARCH}" folderFine
  StrCpy $4 "the DLLs of programs from another package (an older one, or one from elsewhere)"
  StrCmp $2 "" folderAsk
  StrCpy $4 "$1 $2 ($3)"
folderAsk:
  MessageBox MB_YESNO|MB_ICONEXCLAMATION|MB_DEFBUTTON2 \
    "This folder already holds $4:$\r$\n$\r$\n$INSTDIR$\r$\n$\r$\nInstalling ${UC_PRODUCT} ${UC_VERSION} here replaces those DLLs, and any program in the folder that is not part of this package will no longer start. Programs from different packages should each have a folder of their own.$\r$\n$\r$\nInstall into this folder anyway?" \
    /SD IDYES IDYES folderFine
  Abort   ; back to the directory page
folderFine:
FunctionEnd

; An earlier version in this same folder: its own uninstaller removes what
; it installed, silently and in place (_?=, so this setup waits for it),
; before the new files are copied - a file the new version no longer has
; would otherwise stay behind, and no uninstaller would know of it. The
; notification identities of the folder go with it; the application writes
; its own again on its next start (UltraCanvasNotificationActivation.md).
Function RemovePreviousVersion
  ReadRegStr $0 HKCU "${SETUP_KEY}" "InstallDir"
  StrCmp $0 $INSTDIR 0 previousDone
  IfFileExists "$INSTDIR\Uninstall.exe" 0 previousDone
  DetailPrint "Removing the version installed before"
  ClearErrors
  ExecWait '"$INSTDIR\Uninstall.exe" /S _?=$INSTDIR' $1
  IfErrors previousFailed
  StrCmp $1 "0" previousRemoved
previousFailed:
  ; Its files are replaced all the same; only one it had and this version
  ; has not stays behind.
  DetailPrint "The earlier version's uninstaller did not finish ($1); its files are replaced"
previousRemoved:
  Delete "$INSTDIR\Uninstall.exe"
previousDone:
FunctionEnd

; Every program running from the folder, closed before its files are
; replaced or removed: AskToClosePrograms, CloseRunningPrograms and
; ProgramsClosed, and the uninstaller's "un." ones.
!include "${__FILEDIR__}\UltraCanvasClosePrograms.nsh"

; ===== UNINSTALL =====
Section "Uninstall"
  ; The registry as the programs see it. The uninstaller is a 32-bit
  ; program, which Windows shows its own copy of Software\Classes\CLSID
  ; (Wow6432Node); the 64-bit programs (x86_64 and arm64 alike) register
  ; their notification activators in the other one. The rest of HKCU is
  ; the same in both views.
  SetRegView 64

  Call un.AskToClosePrograms
  Call un.CloseRunningPrograms
  Call un.ProgramsClosed

  Delete "$SMPROGRAMS\${UC_PRODUCT}.lnk"

  !ifdef UC_FILE_TYPES
    Call un.RemoveFileTypes
    Call un.FileTypesChanged
  !endif

  ; What the installer put there, file by file; a folder only goes when it
  ; is empty, so nothing the user keeps in it is lost.
  !include "${UC_REMOVE}"
  Delete "$INSTDIR\${PACKAGE_INI}"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"

  ; The notification identities of the programs in this folder: each one's
  ; toast registration (Software\Classes\AppUserModelId\<id>) and its
  ; activator's class (Software\Classes\CLSID\<clsid>), whose LocalServer32
  ; starts "<this folder>\<program>.exe" -ToastActivated. The list is shared
  ; with the suite and every other installation, so only those values go -
  ; the same application installed elsewhere keeps its own - and the list
  ; itself only when nothing is left in it. A removed value moves the next
  ; one to its index.
  StrCpy $3 0
  notify_loop:
    ClearErrors
    EnumRegValue $4 HKCU "${NOTIFY_KEY}" $3
    IfErrors notify_done
    StrCmp $4 "" notify_done
    ReadRegStr $5 HKCU "${NOTIFY_KEY}" $4
    StrCmp $5 "" notify_next
    ReadRegStr $6 HKCU "Software\Classes\CLSID\$5\LocalServer32" ""
    ${UnStrStr} $7 $6 '"$INSTDIR\'
    StrCmp $7 "" notify_next
    DeleteRegKey HKCU "Software\Classes\AppUserModelId\$4"
    DeleteRegKey HKCU "Software\Classes\CLSID\$5"
    DeleteRegValue HKCU "${NOTIFY_KEY}" $4
    Goto notify_loop
  notify_next:
    IntOp $3 $3 + 1
    Goto notify_loop
  notify_done:
  ; EnumRegValue names nothing when no value is left (or there is no list).
  ClearErrors
  EnumRegValue $4 HKCU "${NOTIFY_KEY}" 0
  StrCmp $4 "" 0 notify_kept
    DeleteRegKey /ifempty HKCU "${NOTIFY_KEY}"
  notify_kept:

  ; Run boxes: only while the entry is this installation's.
  ReadRegStr $0 HKCU "${APP_PATHS_KEY}" ""
  StrCmp $0 "$INSTDIR\${UC_APP}.exe" 0 app_paths_kept
    DeleteRegKey HKCU "${APP_PATHS_KEY}"
  app_paths_kept:

  DeleteRegKey HKCU "${UNINSTALL_KEY}"
  DeleteRegKey HKCU "${SETUP_KEY}"
  DeleteRegKey /ifempty HKCU "${SETUP_PARENT_KEY}"
SectionEnd

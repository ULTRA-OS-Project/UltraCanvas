- **The Windows installer no longer stops at "Error opening file for
  writing" when it is run a second time.** Setup closed only a running
  UltraDesktop before copying its files; UltraClipboard, which the desktop
  starts in the background (`--background`), and any other open program of
  the installation kept their `.exe` locked, and the update stopped on the
  first one with Abort / Retry / Ignore. Setup and the uninstaller now close
  every program running from the installation folder - found by its path, so
  the same application installed in another folder keeps running:
  - those with a window are named first (OK closes them, Cancel stops setup
    with nothing closed), asked to close so their own question about unsaved
    work comes up, and given ten seconds;
  - the background ones are ended; the desktop, started again after the
    update, starts them again;
  - one still running after that (PowerShell missing, a program that would
    not end) is named with Retry and Cancel instead of Windows' file error.
  The uninstaller left such a program's files behind; it closes them too.
  The single-application installer (`UltraCanvasAppSetup.nsi`, UltraMail's
  download) does the same instead of only Retry / Cancel until the program
  was closed by hand: both include `UltraCanvasClosePrograms.nsh`. Setup
  itself, and an uninstaller run in place (`_?=`), is never among the
  programs closed. CI installs the suite a second time over a background
  UltraClipboard and an open UOS-Settings, updates UltraMail while it is
  open, and uninstalls both with their programs running.

- **The Windows installer never leaves two desktops running.** A desktop
  that runs while UltraCanvas is installed or updated is closed before the
  files are copied - asked first, ended after five seconds; as the session's
  shell its UltraCanvasShellGuard goes first, so neither Explorer nor a
  restart steps in - and started again afterwards the way it ran (the shell,
  the sign-in's desktop beside Explorer, or by hand). Before, its files were
  in use, and the finish page's choice opened the new desktop beside the old.
- **The finish page shows the whole "Use UltraDesktop" choice.** The
  checkbox is one line high, so "(switch back any time in UOS-Settings)"
  was cut off; the label is now "Use UltraDesktop as my Windows desktop"
  and the way back is in the page text above it.
- **Uninstalling no longer waits on a stuck shell guard.** As the session's
  shell, UltraCanvasShellGuard starts Explorer once UltraDesktop has closed
  and only then frees its file; the uninstaller waited up to twenty seconds
  for that, and left the file behind when the guard hung. It now waits five,
  then ends the guard (not the Explorer it started) and starts Explorer
  itself if none runs, so the file goes and the session keeps a desktop.
- **Uninstalling closes a desktop started by hand.** Switching back to the
  Windows desktop closes only the desktop the sign-in started; one started
  from the Start menu kept running, its files stayed in use, and they were
  left in the folder. The uninstaller now closes it the way setup does -
  asked first, ended after five seconds - once the shell guard is gone, so
  nothing starts it again.

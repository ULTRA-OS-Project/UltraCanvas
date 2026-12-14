- **Computer page: a drive card has a context menu.** A right-click anywhere
  on a card - the ring, the symbol, the name, the lines under it - offers
  **Open**, **Open in new tab**, **Open prompt** (the command line, started
  on the drive), **Copy path** and **Pin** (to the tree or to Favorites),
  then what that kind of drive allows: **Safely remove** for a USB stick, a
  memory card or an external disk, **Eject RAM disc** for a RAM disc,
  **Configure drive** and **Remove drive** for an FTP server or cloud
  account - and **Refresh drives**. Safely remove writes out what the
  system still holds for the drive, unmounts every volume on it and powers
  it off (Windows' own "Safely Remove Hardware", UDisks2 on Linux, Finder's
  eject on macOS). The tree's row of such a drive offers Safely remove too.
- **Safely remove closes everything that keeps the drive.** Every view of
  the drive in the window goes first - a tab showing it is closed (the last
  one goes Home), the split view's other side leaves it, a preview of a file
  on it closes - and no folder watch of UltraFiler's is let back onto it
  until the removal is over. Explorer's windows showing the drive are closed
  too. The status line says when the drive can be pulled out.
- **When the system still refuses, UltraFiler says who holds the drive and
  what to do.** A dialog names the reason and every program using the drive,
  with the files it has open there ("Microsoft Word (4312):
  `D:\Reports\Q4 report.docx`"), a terminal whose current folder is on it,
  or a program started from it, and offers the steps: **Try again**, **Close
  programs** (each asked to quit as its Quit command would - it may still ask
  to save), **End programs** for one that did not go (what it has not saved
  is lost), **Force remove** on Windows and macOS (after a warning: the
  drive's files stay whole, what the programs using it have not saved is
  lost), or Cancel. With no program to name on Windows, it says why: "No
  program could be found that locks a file on E:. To find the programs that
  do, UltraFiler must be started with administrator rights." - started so,
  it looks into every program, the system's services included. On Linux and
  macOS it says that a program running as administrator or a system service
  may be reading the drive.

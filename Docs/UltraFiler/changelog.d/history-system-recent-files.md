- **The History lists what was used in other programs.** It showed only
  what had been opened through UltraFiler itself, so a document saved from a
  word processor, a download or a picture a messenger wrote never appeared in
  it - while Explorer's *Home > Recent* listed them all. The History view now
  reads the system's own list of recent files as well and shows both as one
  list, newest first, a file both know listed once: the Recent folder on
  Windows (what Explorer's *Recent* is drawn from), the freedesktop
  recent-files list on Linux, Spotlight's "last used" (Finder's *Recents*) on
  macOS.
  - Files go to **Files**, programs to **Apps**, and the folder each listed
    file lives in to **Folders** - the History's own rule that a folder is
    remembered once work was done in it. A folder the system merely saw
    opened stays out, as it does when it is browsed in UltraFiler.
  - The list is read in the background at start-up and again each time the
    view opens or is refreshed, so the window never waits for it; entries
    whose file is gone are left out, and a drive or share that no longer
    answers is asked once, not once per file.
  - **Clear History** hides them too. The system's list is not UltraFiler's
    to empty, so clearing remembers when it was asked (also across a
    restart) and the view shows nothing the system saw used before that.
  - *Limit of entries* bounds the merged lists. Nothing of the system's list
    is written to `history.txt`.
  - Microsoft's cloud entries in Explorer's *Recent* - files used on another
    device or in Office on the web - are not in the Recent folder and are
    not listed.

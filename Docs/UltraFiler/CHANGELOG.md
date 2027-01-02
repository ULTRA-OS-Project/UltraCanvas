#### 2027-01-02 *1.107.71*
- **An extension can bring a display type of its own.** `UltraFilerExtension`
  is told of each folder display as it is made (`OnFilerCreated`) and when the
  user chooses another display type (`OnViewChosen`); *Force-directed tree* and
  *3D* are in the *View* box on every display that has a view for them. Without
  an extension nothing changes, and a folder remembered in such a type opens
  in the one shown before.
- **UltraFiler no longer crashes or hangs when the system tells it to quit (Linux),**
  at a logout for example. It closes its windows and ends in the usual order; a
  copy left hanging kept the next start from opening.

#### 2027-01-01 *1.107.70*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*. So do the tiles and rows of the files, and the notices over them.

#### 2027-01-01 *1.107.69*
- **iOS: the preview pane shows iCloud files.** Selecting a picture, a
  drawing, a PDF or a 3D model that iCloud has not put on the iPhone
  downloads it under the pane's loading ring and then shows it - up to
  64 MB, as for a file on a drive. Before, the pane showed the folder's
  first picture in its place. A film, a book or a bigger file is not
  downloaded only to look at: the status line says to open it, which
  downloads it. Browsing in the pane with the arrow keys or a swipe reaches
  the folder's files that are not on the iPhone too, and downloads each one
  it reaches.

#### 2026-12-31 *1.107.68*
- The copyright line in the program's file properties on Windows says 2027.

#### 2026-12-31 *1.107.67*
- The folder tree and the file view have the same scrollbar, 8 px wide, as
  every other view; the tree's was a thinner one of its own.

#### 2026-12-30 *1.107.66*
- **iOS: iCloud files not on the device can be opened in another app and
  copied.** *Open with* another application downloads the selected files
  first and then hands them over. Copying, pasting, dragging or moving a file
  that is not on the iPhone - or a folder holding such files - downloads each
  one as the copy reaches it; before, such a file was left out without a
  word, and a folder's copy got iCloud's hidden placeholder files instead.
  The progress window shows the file being downloaded, and Cancel stops the
  wait.
- **iOS: thumbnails for iCloud files.** In a folder from iCloud Drive, a
  picture or document that is not on the iPhone is downloaded for its
  thumbnail when it comes into view - files up to 50 MB; a bigger one, such
  as a long video, keeps its type's icon. Scrolling past a file stops its
  download.

#### 2026-12-30 *1.107.65*
- **Another edition of UltraFiler can add to Extras and learns of the built
  window.** `UltraFilerExtension` has two more calls, `OnWindowBuilt` and
  `ExtendExtrasMenu`, and `UltraFilerWindow::VisibleFiler` is public.
  UltraFiler itself registers nothing and is unchanged.

#### 2026-12-30 *1.107.64*
- **Another edition of UltraFiler can add to the context menu of files and
  folders.** `UltraFilerExtension.h`: a feature in a source file of its own
  adds entries beside "Open with". UltraFiler itself has none and is
  unchanged.

#### 2026-12-29 *1.107.63*
- **A touchpad scrolls the file display, the folder tree and the preview by
  how far the fingers moved** on Windows, macOS, Wayland and the web - each
  small move was a whole wheel notch before, where the platform reported it
  at all. A mouse wheel scrolls as it did.
- **Preview pane: the Details panel is dark in the light look too.** Its
  facts stood black on white inside the dark frame.
- **Zooming the preview with a touchpad goes by how far the fingers moved on
  Wayland and the web as well**, not by an estimate from how fast the scroll
  events arrive.

#### 2026-12-28 *1.107.62*
- **The Attributes and Access windows are translated**, in every language:
  titles, labels, the file attributes, the permissions of owner, group and
  others. Sizes and dates are written the way the user's formats do ("1,5 Mo",
  "27/12/2026 14:05"). The labels and check boxes take the width their words
  need, so a longer one is not cut off.
- **So is the folder export**: the window, and the text it writes - the
  listing's and the CSV table's column names, the entry types, the counts at
  the end and the proposed file name. The listing's columns are counted in
  the cells a fixed-width font gives each character, so a Chinese, Japanese,
  Korean or Thai name no longer pushes them far aside.
- **So is the connection log**: the labels of the message log, the report's
  headings, the error class and the likely cause with what to do about it, and
  the counts below. What a server or a cloud service answered stays as it came,
  because that is what its support asks for.
- **Error messages of remote drives, phones and cameras, RAM discs, sharing by
  e-mail, "Open prompt", folder icons and "Run Windows program" are
  translated**, among them the refusals ("this drive is no longer configured").
  A failed sign-in now says what went wrong in the user's language in the
  connection log, the service's own words beside it.
- **Connection log:** the error report no longer says "all 0 connections worked"
  while the first connection is still under way.
- **The filter text stays visible.** The *Scan sub folder* button in the search
  field turns into an icon when its words and the typed text do not both fit,
  the way the toolbar's captions do in a narrow window. In languages with
  longer words ("Analyser les sous-dossiers") it covered the whole field, and
  what was typed could not be seen.
- **The reason behind a failure is translated, not only the sentence around
  it.** What stood in brackets or after a colon in English - "upload /a.txt:
  the storage is full (HTTP 507)", "the server's certificate has expired",
  "it exists already" for a RAM disc, the vault that did not open - is in the
  user's language, for cloud and FTP drives, archives, RAM discs, phones and
  cameras. What a server itself answered ("550 Permission denied") stays word
  for word, and the connection log's error report keeps the English reason as
  well, because that is what its support asks for.
- **The names in the *Type* column are translated**: "C++ Source",
  "Installer", "Shared Library" and others that are no format's own name.

#### 2026-12-28 *1.107.61*
- **Settings > Display > Tab style shows its looks.** Each one is drawn as an
  example strip instead of being described, and there are six in place of three:
  Filled capsule, Boxes and Line above are new. Modern is now called Outlined
  capsule and stays the default, Simple modern is Line below and Classic is
  Rounded tabs; a saved choice is kept.
- **Line below and Rounded tabs have a darker strip**, so the open tab stands out
  from it more than it did.

#### 2026-12-27 *1.107.60*
- **Extras > Open location opens in a new tab.** Every entry of the menu - a
  folder of the list, **Enter location…** (**Ctrl+L**) and the *Recent*
  locations - replaced the folder in the active tab; now that tab stays where
  it is and the location opens in a tab beside it.
- **Extras > Open location is translated**, in every language: the entries
  ("Crash dumps", "Application data", "User fonts", ...), the *System* heading
  and the hover of a folder that is not there. They were shown in English
  whatever the language.
- **The New folder, Drive and Preview buttons of the toolbar are translated**
  too, and *New folder* is as wide as its text, so a longer one ("Nouveau
  dossier") is not cut.
- **The home folder's name, the status bar and the History and Favorites tabs
  are translated**, in every language: *Home* in the tree, on the tabs and on
  the Computer page, the status bar's counts ("12 items", "1 of 404 selected",
  "3 drives, 57 GB free of 252 GB in total", "filtered by ..."), the *Files*,
  *Folders* and *Apps* tabs, the *Connection log* button's hover, and the view's
  name in the window title and the Computer page's path strip. They were shown
  in English whatever the language.
- **So are the drive cards, what a remote drive is doing and what a search did
  not find**: "77% used", "56.9 GB free of 252.0 GB", "Reading /up from ...",
  "Waiting for ... - 2 requests ahead", "3 items not downloaded", "No match for
  ... in 12 folders" with the hint on hidden folders, and the titles of the
  message boxes. The cards write their sizes the way the user's formats do
  ("56,9 Go").
- **The drive cards show the whole "free of" line**; the capacity was cut off
  ("56.9 GB free of 252.0 …").

#### 2026-12-26 *1.107.59*
- **A favorite on a USB stick or a network drive is no longer lost when the
  drive is not connected.** Opening the Favorites view threw away every entry
  it did not find on the disk, and starting UltraFiler did the same to the
  folders pinned in the tree. Such an entry now stays, greyed out, and is back
  by itself when the drive is; a double-click on it says why it does not open.
  - An entry is taken off the list when what it leads to was deleted for
    certain: its drive is there and it is not. A file deleted while UltraFiler
    was not running stays greyed out until it is unpinned, which its context
    menu offers with one click.
  - Files and folders on a drive of the **Remote Drives** section, and on a
    connected phone, can be pinned; those pins were gone at once.
  - Pins are looked up behind the window, so a network drive that is switched
    off does not hold up the start or the Favorites view.
- **The Favorites view has the preview pane.** A file selected on its **Files**
  page is shown beside the list, and so is the content of a folder selected on
  **Folders** - as in the History view and the folder display, with the same
  Preview button. Opening or leaving the view takes the pane down first, so a
  video does not play on behind the other view.
  - Refresh keeps the view's selection and scroll position, and so does an
    entry unpinned from it; the list jumped back to its top.
- **The History keeps what is on a USB stick or a network drive that is not
  connected.** Opening the History view threw away every entry it did not find
  on the disk, so a look at it with the stick pulled out cost all entries on
  the stick. They are now left out while the drive is away and are back in
  their place with it, also while the view is open. An entry is forgotten when
  its file was deleted for certain.

#### 2026-12-26 *1.107.58*
- **A click on a toolbar button leaves the keyboard in the folder listing.**
  Back, Forward, Up, Home, Refresh, Cut, Copy, Paste, Delete, the view and
  sort buttons, the round buttons over the listing and the rest each took
  the keyboard when clicked, so the listing's shortcuts went to the button:
  clicking Copy and then pressing Ctrl+V pasted nothing, and the arrow keys
  stopped moving the selection after Back. The buttons now leave the focus
  where it was, as Explorer's do; Tab still reaches them, and Space / Enter
  click them then.

#### 2026-12-25 *1.107.57*
- **UltraFiler has a desktop entry on Linux.** `UltraFiler.desktop`, installed
  by `make install` with its icon, puts it in the application menu and
  registers it as a file manager, so a desktop and the *Open folder* of the
  other UltraCanvas applications can open folders in it. Another default file
  manager stays the default until it is changed.
- **A right-click on a path bar opens a menu**: *Open folder*, *Open in new
  tab* and *Copy path*, for the folder under the pointer or, beside the
  segments, the one shown. The split view's two path bars and a remote drive's
  have it too.
- **A file on the command line opens its folder with the file selected**
  (`UltraFiler photo.jpg`), in the running UltraFiler too. *Open folder* in the
  other UltraCanvas applications uses it to show the file you were viewing.
- **Several folders on the command line open in a tab each**; only the last one
  was opened.

#### 2026-12-24 *1.107.56*
- **An upload to a cloud drive that has no room left says so** - "The cloud
  storage is full - delete files there or get more storage" - instead of a
  general server error or, on Google Drive, a refused sign-in.

#### 2026-12-22 *1.107.55*
- **The History view has the preview pane.** A file selected on its **Files**
  page is shown beside the list, as in the folder display, and so is the
  content of a folder selected on **Folders**; the pane was tied to the folder
  display hidden behind the History and never came up.
  - It follows the page: another page, another selection, a file deleted.
    Opening or leaving the History takes it down first, so a video no longer
    goes on playing behind the other view.
  - A double-click opens the file its first click chose. That click brings the
    pane up and the files move together beside it, so the second one landed on
    another file, between two, or on the pane - in the folder display as well.
  - The pane comes back at the width it had; after the split view was
    switched off it took more than half of the window.
- **The History opens at once, and is up to date when it does.** Pressing the
  clock button looked up every entry of all three lists on the disk while the
  window waited - up to 900 files, each several questions, and any of them on
  a network drive that is gone cost seconds. Only after that did it begin to
  read the system's own list, which on Windows means opening a few hundred
  shortcuts one by one: what was used in another program turned up seconds
  later, and the list jumped back to its top when it did.
  - Everything the three pages show - the system's list, which of the
    remembered entries still exist, each one's size, date and type - is now
    read in the background: when UltraFiler starts, whenever its window comes
    to the front, and again when the view is opened. The view shows what was
    read, straight from memory.
  - A list that changed is brought up to date in place: the scroll position,
    the selection and the thumbnails stay.
  - A drive that does not answer is asked once per reading, and an entry on
    it is only left out while it is away - it is forgotten, as before, when
    the History is opened without it.
- **A narrow window no longer cuts the toolbar's captions.** *View*, *Order
  by* and *Video* ("Ansicht", "Sortieren nach") are whole or not there. As
  the window narrows the search field gives way first, to a width that still
  holds the text typed and its button; then the texts in the dropdowns end in
  "…", which the list they open shows in full.
  - Then the captions turn into icons, all at once: an eye, two arrows - the
    context menu's *Sort* - and a play sign in a frame, each with its word as
    a tooltip.
  - Only after that does the Video setting go, and narrower still the Preview
    button keeps only its icon and the icons go before the chosen view and
    order would be down to a letter. The search field and the Preview button
    stay down to a window of about 630 pixels.

#### 2026-12-18 *1.107.54*
- **A double-click on a drawing starts its own program, not UltraViewer.**
  "Open pictures, audio and video in UltraViewer" took every drawing as well,
  so a Xara file opened in the viewer although the system had Xara's own
  program registered for it - and so did CorelDRAW, Illustrator and CAD
  drawings and layered images. A program's own document is worked on, not
  looked at: with *Start the registered program* chosen (the default on
  Windows), `.xar`, `.web`, `.cdr`, `.ai`, `.dwg`, `.dxf`, `.odg` and the
  other drawing formats, and the layered images `.ucd`, `.ucraster`, `.psd`,
  `.psb`, `.xcf`, `.kra` and `.ora`, now start the program this system has
  registered for them, as a double-click in Explorer does.
  - Pictures, audio and video still open in UltraViewer - SVG, the Windows
    metafiles and EPS / PostScript among the pictures.
  - A drawing nothing is registered for is shown in UltraViewer as before,
    and so is every drawing while *Show it in the preview* is chosen, so no
    double-click opens less than it did.
  - *Settings > Handling > Opening files* says so, in every language.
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

#### 2026-12-16 *1.107.53*
- **The keyboard follows the History, Favorites and Computer views.**
  Showing or leaving the History or Favorites view, picking one of their
  Files / Folders / Apps pages, and showing or leaving the Computer page
  each left the keyboard with nothing - the view that went away took the
  focus with it - or with the toolbar button just clicked, so Ctrl+V,
  Ctrl+A, Delete and F2 did nothing until the listing was clicked. The
  listing on screen now takes the keyboard after each of these, as it does
  after a tab switch; the search box and the folder tree keep it when they
  have it.

#### 2026-12-16 *1.107.52*
- **51 texts that were English in every language are translated** - the
  drive removal messages, the iOS Files app hints and others - in all 30
  languages, each read a second time by an independent reader.

#### 2026-12-15 *1.107.51*
- **Paste by keyboard works right after switching tabs.** Copying files in
  one tab and then picking another left the keyboard with nothing: hiding
  the first tab's page took the focus from its listing, and a click on a tab
  does not take it. Ctrl+V - and Ctrl+C, Ctrl+X, Ctrl+A, Delete, F2 - did
  nothing until the new listing was clicked. A tab switch now hands the
  keyboard to the new tab's listing, also when it was in the split view's
  right-hand pane (a paste there would have landed in the wrong folder); a
  text field such as the search box, or the tab strip reached with F6,
  keeps it.

#### 2026-12-15 *1.107.50*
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
  lost), or Cancel. On Linux and macOS it says that a program running as
  administrator or a system service may be reading the drive.
- **Look as administrator (Windows).** Not started as administrator,
  UltraFiler sees only the person's own programs, and the one that keeps the
  stick is often another: a program started as administrator, a service.
  With no program to name, the dialog says so and offers **Look as
  administrator**: Windows asks for permission once, a second copy of
  UltraFiler looks into every program and hands the list back - the window,
  its tabs and its selection stay as they were. Without the helper (an MSIX
  package without the elevation capability) it says UltraFiler must be
  started with administrator rights.
- **What cannot be closed is still named.** A system service, or another
  user's program, is listed with a **Can't be closed** badge and the reason
  ("a system service"); **Close programs** and **End programs** are offered
  only for the programs UltraFiler may close.
- **Close as administrator (Windows).** A program started as administrator
  is marked **Needs administrator rights to close**, and the dialog offers
  **Close as administrator**: Windows asks for permission once, and a
  second copy of UltraFiler asks the program to quit - **End as
  administrator** if it did not - then says who still holds the drive. With
  UltraFiler's own programs to close too, both buttons are offered, the
  dialog widening to fit them.
- **No dialog loses a button in a long language.** The Safely remove
  dialog worked out its own width from its labels; it now gives the width
  its message reads well at and the dialog widens to its buttons, as the
  upload-conflict question (four buttons and an "Apply to all" box) and the
  failed-transfer question (Retry, Skip, Skip All, Stop) now do too - their
  last buttons ran off the edge in German or Finnish.

#### 2026-12-14 *1.107.49*
- **The delete question looks like the copy progress window.** Del and
  Shift+Del ask in the same style now: the item's icon beside the question,
  the folder it is in as breadcrumbs (no more red monospace path), and a strip
  of figures - type, size and date for a file; size, files and folders for a
  folder, filled in while it is counted. The note on what can be undone sits
  in a tinted box, red where the item cannot go to the Recycle Bin / Trash.
  A single folder is asked about as one: *Delete folder "Downloads"?*
  (*Ordner „Downloads" löschen?*). The buttons and what they do are
  unchanged.
- **Dates show in full in the delete question's list.** The *Modified*
  column fits its dates ("12/14/2026 4:05 PM" was cut off at the minutes),
  and the name column takes the rest of the width.
- **Deleting from the folder tree lists the entries with their icons and
  dates**, as Del in the file list does - they were grey and had no date.
- **On Windows, files with Thai, Chinese, Japanese, Korean or emoji names
  have their date** in search results, in the delete question's list and
  in the questions that compare two files when a paste or a rename meets a
  name already there, and a read-only one is shown as read-only.
- **Every question about files looks like the delete question.** When a copy,
  move or delete runs into a problem, a name that is taken, an archive whose
  folder exists, or a script that can be run or opened, the question shows the
  file's icon, where it is as a path of folders, the reason
  in a box of figures and the advice in a tinted box. In German the
  *Apply to all* checkbox and the last button no longer get cut off, and long
  notes are shown in full. The *Compress* window shows its whole
  *Komprimieren* button and its hint on two lines.
- **Copying or moving several items lists them with their icons and dates.**
- **Closing UltraFiler while a copy, move or delete is still running no longer
  crashes it on the way out.** The operation is stopped as its Cancel would
  stop it, and the program ends normally.
- **"Run or open" asks in your language.** Opening an executable script asked
  whether to run it or show its contents in English, whatever language
  UltraFiler was set to.

#### 2026-12-13 *1.107.48*
- **A rename on a drive no longer waits for the uploads queued.** Renaming a
  file, deleting one or making a folder on an FTP or cloud drive while a copy
  was going up was carried out only after the last file of the copy, which on
  a slow line could be minutes - and the display went on showing the old
  name until then. Such a change now goes ahead of the uploads and downloads
  waiting and is carried out as soon as the file being sent is in. It still
  waits where it has to: a folder renamed or deleted while files are going
  into it, or a file a download has still to fetch, keeps its place behind
  them, and changes are carried out in the order they were asked for. A
  folder copied onto a drive now has its subfolders made first, then the
  files.
- **FilerFtpServerTest** runs the drive layer against a real FTP server
  (`Tests/ftp_test_server.py`, pyftpdlib): the commands a batch of uploads
  puts on the wire (one listing of the folder after the last, not one per
  file), a folder made only when missing, a refused upload reaching the Retry
  / Skip question, queued uploads dropped, and changes going ahead of the
  queue. It skips unless `ULTRAFILER_FTP_TEST_URL` names a server.

#### 2026-12-13 *1.107.47*
- **Preview pane: the info bar under the preview can be read in the light
  look, and always shows the zoom.** Its text was dark grey on the bar's
  near-black; it is light now, and the Details button matches the bar. The
  zoom percentage stands at the right, beside Details, and is no longer the
  part a narrow pane cuts off.
- **Zooming the preview with a touchpad on Windows and macOS goes by how far
  the fingers moved**, not by an estimate from how fast the scroll events
  arrive (the framework's `UCEvent::wheelNotches`).

#### 2026-12-12 *1.107.46*
- **The previewed PDF zooms from the keyboard and with Ctrl+wheel.**
  **Ctrl++** and **Ctrl+-** zoom the file in the preview pane in and out, and
  **Ctrl+0** goes back to the fit (Cmd on a Mac), wherever the keyboard focus
  is. Until now only the bare `+` / `-` / `0` did, and only after a click into
  the page: the focus stays in the file display after the click that selects
  a file, so the keys never reached the preview. The same keys zoom a
  previewed picture, drawing, word-processing document or deck.
  - **Ctrl+wheel** over the page zooms, as the plain wheel does. It used to
    scroll, which on a page that fits the pane did nothing at all - the
    gesture every PDF reader zooms with looked dead. **Shift+wheel** now
    scrolls the page and turns pages at its edges.
  - Once the preview has been clicked into, `+` / `-` / `0` / `1` are its
    own: the file display's type-ahead no longer takes a `1` to jump to a
    file called `1.pdf`.
- **A touchpad zooms the preview in steps down to a third the size.** A
  two-finger scroll arrives as dozens of wheel events a second, each of which
  zoomed as far as a whole wheel notch, so a short swipe threw the page far
  past what was wanted. Wheel events that follow each other closer than a
  wheel's notches do (under 60 ms) now count for their share of a notch, a
  third in the middle of a swipe; a mouse wheel turned notch by notch zooms
  as before. Pictures and PDF pages alike.
- **A zoomed PDF page is sharp at every step.** At about every other zoom
  step the page was drawn half a pixel off and its text came out blurred.
- The framework side - `UltraCanvasPDFView`'s wheel, `UltraCanvasWheelZoomStep`
  and the media viewer's `ZoomIn` / `ZoomOut` / `ZoomToFit` - is in the
  framework changelog.

#### 2026-12-12 *1.107.45*
- **iOS: folders from the Files app.** *+ Drive > Folder from the Files
  app...* opens the document picker for a folder outside UltraFiler's own
  container - iCloud Drive, On My iPhone, another app's documents, a server
  the Files app knows. The folder opens at once and gets a row under the
  tree's new *Files app* section, which comes back at every start with its
  access (`FolderAccess`). *Remove from the list* in a row's context menu
  forgets it and leaves the folder as it is; Delete stays off on such a row,
  as on every root. On iOS the *+ Drive* button is enabled for this even
  without UltraCloud or RAM discs.
- **iOS: iCloud files not on the device.** In a folder from iCloud Drive a
  file the iPhone has not downloaded is listed under its own name and size
  instead of being hidden, and opening it downloads it first, with the busy
  pointer, then opens it. If it cannot be downloaded the status line says
  why.

#### 2026-12-12 *1.107.44*
- **A folder opened in the folder preview takes the whole window with it.**
  The pane on the right shows the content of the folder selected in the
  folder display. Double-clicking a subfolder there (or Enter on it) used to
  move only the pane: the folder display, the path bar and the folder tree
  stayed where they were, and nothing on screen said where the pane had got
  to. Now the folder display moves to the folder the pane was showing, with
  the opened subfolder selected in it, and the pane shows the opened
  subfolder - one level down in both. The path bar, Back / Forward and the
  folder tree follow the folder display as for any navigation - the tree
  also scrolls its newly selected folder into view, since the step was made
  in the pane - every further subfolder opened in the pane repeats the step,
  and Back undoes one. On a
  drive whose folder arrives a moment later, the subfolder is selected - and
  the pane comes back up on it - as soon as the listing is in. An archive
  opened in the pane is still browsed in the pane, since the folder display
  does not preview archives.
- **The navigation row's icons are all one height.** Home, Computer, the
  split view, History and Favorites looked smaller than Back and Reload
  beside them. The house, the monitor and the heart were: their drawings
  leave a margin inside the icon box, so they stood 11 to 12 px tall next to
  Reload's 15 px, and are now drawn at 15 px. The clock and the split screen
  were already that tall but drawn in hairlines half as heavy, which read as
  smaller; the row now uses heavier copies of the same drawings
  (`clock-five-bold.svg`, `split-screen-bold.svg`).
- **The path bar's parent folders are a shade darker by default: `#D0D2D4`**
  (was `#E4E6E9`), so the segments stand out from the row they sit on.
  *Settings > Display > Path bar > Restore defaults* gives the new colour. A
  settings file that still holds the old default - every one written since
  the path bar had colours does, chosen or not - takes the new one; a colour
  of your own is kept. Under a dark theme the parent folders are the theme's
  dark grey as before.

#### 2026-12-10 *1.107.43*
- **iOS: UltraFiler runs as an iOS app.** On iOS `main()` is
  `ultracanvas_app_main`, which the framework calls once UIKit has launched,
  as in DemoApp; the window opens the app's container. The branches that
  took every Apple system for macOS are macOS only now: Open prompt and Share
  by e-mail say an iOS app cannot start another program instead of looking
  for Terminal.app, Mail.app and `/Applications`; an `.app` folder is never a
  bundle to launch or hide from the tree; no pre-1.72.4 settings folder is
  looked for; no RAM disc is offered.

#### 2026-12-06 *1.107.42*
- **Print prints more than text.** The context menu's *Print* now prints a
  picture, a drawing (SVG, DXF, EMF and the other kinds the framework reads),
  a PDF, a Word / OpenDocument text document and a presentation (PPTX, ODP,
  PPT) the way UltraViewer prints them: the print dialog, then the PDF and its
  pages for printers that cannot read PDF. A picture fills the page it prints
  on, turned to suit it. Plain text prints as before. Other kinds are still
  skipped, and the status bar counts them (framework: `PrintFileWithDialog`,
  `UltraCanvasMediaPrint.h`).
- **A password-protected PDF prints from the filer.** *Print* asks for its
  password, asking again if it is wrong, after the other selected files are
  sent. It then prints the unlocked pages. The pages go to the printer as a
  new PDF without a password, so no printer needs one. The password is used
  for that print only and is not kept.
- **A file uploaded to a drive shows its thumbnail without a download.**
  UltraFiler remembers, for every upload to an FTP, SFTP, WebDAV or cloud
  drive, the local file it came from and its size, and the drive's listing
  draws that file's thumbnail - usually already in the thumbnail cache - for
  as long as the local file is there at the same size. A file whose preview
  was fetched before shows that copy. A rename on the drive keeps the link.
  The record survives a restart (`remote-thumbnails/sources.txt` in the cache
  folder, at most 4096 uploads, the oldest dropped first).
- **A folder can be pasted or dropped onto a drive.** Paste into a drive
  folder used to say it was not a writable folder, and a dropped folder was
  left out. The folder is now made on the drive and its files uploaded into
  it, subfolders included, at most 10000 files per folder; a symbolic link to
  a folder is not followed. When a folder of that name is already there, the
  conflict question offers *Merge* (its files go into the folder on the drive,
  replacing files of the same name) besides *Keep both*; *Replace* for a
  folder merges as well. Merged, each subfolder is looked for on the drive
  when its turn comes and made only when it is not there, so a subfolder the
  drive already has is filled rather than reported as a failure.
- **The upload conflict question is in the reader's language.** The line
  naming the taken name and where it is, what *Keep both* would call the file,
  and the status bar's count of items not uploaded were English in every
  language.
- **A new folder on a drive is ready to be named.** *New folder* on a drive
  goes into rename mode as soon as the drive has made it and the listing
  shows it, as it does on this computer.
- **A failed upload or download asks what to do.** Instead of a line in the
  status bar, a dialog names the file and the folder and offers *Retry*,
  *Skip*, *Skip All* (the rest of this copy reports its failures in the status
  bar only) and *Stop* (the transfers still waiting are dropped, and the
  status bar says how many). A file being fetched to be opened still reports
  as before.
- **Each upload shows in the folder as soon as it is on the drive.** The
  folder display used to ask the server for the whole folder again after
  every file, and the next upload went first, so the display caught up only
  every other file or so - and each of those listings, slow on FTP, held the
  uploads up. A file that went through is now put into the folder's listing
  at once, from the local file's name, size and date, and the server is asked
  for the folder once, after the last upload into it. The display scrolls to
  each new file as it lands, as long as the one before is still on screen:
  scrolled elsewhere, it stays where it was put.
- **Uploads landing no longer interrupt a rename.** Each upload refreshed the
  folder display, which closed a name being typed in it - the new folder made
  on the drive while files went up, say - and lost what was typed. The
  display now waits for the rename to end, then shows what arrived meanwhile.
  The same holds for any other refresh while a name is typed.

#### 2026-12-05 *1.107.41*
- **The toolbar's New menu has icons**, the same as the file display's
  New > submenu: the folder, and a picture per document kind.

#### 2026-12-05 *1.107.40*
- **A video that will not play says why, and Repair writes a copy that does.**
  A damaged MP4 or MOV now shows *DAMAGED: cut short* (or *no movie header*,
  *unfinished recording*, *index out of reach*) in the preview's info bar.
  Before, it showed only "no audio". The Details pane explains what happened
  under *File structure*: how many bytes are missing, the file's boxes, and
  what to do, for example "a download or a copy stopped early, so download it
  again in full".
  - Where the damage leaves something to work from, a *Repair* button writes
    `<name> (repaired).mp4` beside the original, which is kept. A movie
    header hidden behind a box of the wrong size is fixed in place. A file cut
    short after its movie header is rewrapped by FFmpeg, keeping what arrived.
  - UltraFiler now links VideoFX, so that FFmpeg is built in: no `ffmpeg`
    program has to be installed or on the PATH. A video also gets *Save as* in
    every type VideoFX writes, as in UltraViewer.
  - A file with no movie header at all gets no button. No tool can rebuild an
    index that is not in the file, and the Details say so.

#### 2026-12-04 *1.107.39*
- **The folder tree's context menu and the Add drive menu have icons.** The
  tree's Copy, Delete, Paste, Pin, Unpin and Refresh show the same pictures
  as the file display's menu; Configure drive takes the settings gear, and
  Refresh drives, Eject RAM disc and the Add drive entries (FTP / SFTP
  server, Cloud storage, RAM disc, Connection log) got new line icons of
  `media/icons/menu/` - a drive under a refresh arrow, an eject mark, a
  server, a cloud, a memory module, a pulse line.

#### 2026-12-04 *1.107.38*
- **The Extras submenu has icons, like the menu it opens from.** Find text,
  Export (and its Folder content / Folder tree content / Folder tree as CSV),
  Open prompt, Open location, Set folder icon, Remove folder icon, Pin and
  Unpin each carry a line icon of `media/icons/menu/` - new ones drawn in the
  set's style (24 px, 2 px round strokes): a page under a magnifier, an
  arrow out of a tray, a
  terminal (a black screen with a prompt in terminal green, the same on a
  light and a dark menu: an icon in colour is not repainted), a map pin, a folder with a picture / with
  a cross, a pushpin and a struck-through one, a list, a folder tree, a sheet
  of cells. The filer's own Extras entries above them (Share, Attributes,
  Copy path, Access) got theirs in the framework.

#### 2026-12-02 *1.107.37*
- **A pinned folder looks like its own row in the folder tree.** Under
  "Pinned", every bookmark showed a plain folder unless the folder had an
  icon of its own, and the bare folder name: a pinned drive, File System, a
  cloud folder, a RAM disc or Home lost the icon its row has under Computer,
  and Home read "home" (the account's folder name) and File System "/". A
  bookmark now takes the icon and the name of the folder's own row - and
  keeps them once that row appears later, as the drives, cloud folders and
  RAM discs are found after the window opens.

#### 2026-12-02 *1.107.36*
- **The folder tree's scrollbar follows a section that comes or goes.**
  Unpinning the last folder hides the tree's "Pinned" section, but the
  scrollbar stayed sized for the rows the section had - a bar over nothing,
  or a scroll range past the last row. The same held for "Remote Drives",
  "RAM Discs", "WSL" and "Cloud Storage" appearing or going away. They are
  now shown and hidden through the tree's `SetNodeVisible`, which measures
  the rows again.
- **Pinning a file closes the menu.** A file - or an application, or a
  selection with a file in it - can only be pinned to Favorites, so after
  ticking Pin › To Favorites (or Unpin › To Favorites) there is nothing left
  to choose and the menu now closes. A folder can go to the Treeview and to
  Favorites, so its Pin and Unpin lists stay open for the other flag.

#### 2026-12-01 *1.107.35*
- **White text on a blue path bar segment or selected folder, never dark.**
  The text on the path bar's segments and on the folder tree's selected row
  was white or dark "whichever measures higher" by the WCAG 2 numbers, which
  gives dark text on a slightly lighter blue than the default #0078D7 -
  (0,140,230), (30,144,255) - the pairing that reads worst. It is now white
  on any colour white reaches 3:1 on, dark only on a light one (the grey
  folder segments, a pale selection), the rule the theme uses for text on
  the accent.

#### 2026-12-01 *1.107.34*
- **A program that starts UltraFiler with a folder can ask what it lists.**
  `UltraFilerWindow::EntryCountOf` gives how many entries the tab showing a
  folder lists, or says that no tab shows it - what MobilePC logs after
  handing UltraFiler a folder. Nothing changes in UltraFiler itself.

#### 2026-11-29 *1.107.33*
- **Sizes and dates as you write them.** The file list's sizes and dates,
  the status bar, a copy conflict's sizes, the RAM disks' sizes and the
  thumbnail cache's follow the system's regional settings: "1,5 MB" and
  "28.11.2026 14:05" on a German desktop, with the unit's name in the
  interface language ("1,5 Mo" in French). A whole number of units shows no
  decimal ("96 MB"); the bar-size view keeps one decimal everywhere so its
  numbers line up.

#### 2026-11-28 *1.107.32*
- **Copying: a steady time left, and the total number of items.** The time
  left is worked out from what is done and the time it took so far, so a copy
  of many small files no longer swings between seconds and hours. A copy of
  several files or folders shows Items and Size as "done / total".
- **Ctrl+C and Ctrl+X are confirmed on the status line:** "6 items copied to
  the clipboard", "\"Archive\" cut - paste it where it should go".
- **The right-click menu shows whole** when it fits the window, instead of a
  scrollbar - in search results it has one entry more.
- **Xara and CorelDRAW thumbnails show the file's own preview** - the picture
  Xara or CorelDRAW stored in it - instead of our own drawing of the file.
- **Back and Forward step through the Computer page too.** It was no step of
  the history: Back from it was greyed out after opening it from a folder, and
  Back skipped the folder it was opened from.
- **A click anywhere on a drive's ring opens the drive.** The ring answered
  only on a slice, and on Windows a click on the "used" part was reported to
  do nothing; the hole in the middle never opened it either.
- **The RAM disc and network drive symbols on the Computer page are half the
  size**, so they no longer outweigh the drive rings beside them.

#### 2026-11-26 *1.107.31*
- **The newer texts in every language.** Entries added since the
  catalogue was last translated showed in English; all 29 languages now
  have them (machine drafts, reviewed by -).

#### 2026-11-25 *1.107.30*
- **Edit in UltraPaint and Edit in ArtCreator.** Right-clicking a picture -
  or a selection of pictures - offers *Edit in UltraPaint*, right after
  *Open with*; a drawing (SVG, EPS, DXF and whatever else this build's vector
  readers take) offers *Edit in ArtCreator*. Each opens the files in that
  editor, in the window open already if there is one. An entry is there only
  where its editor is installed beside UltraFiler, and in MobilePC, which
  carries the editors itself; a file inside an archive or on a remote drive
  does not get one. Both entries and the message when an editor cannot be
  started are translated into every language UltraFiler has.
- **UltraFiler runs inside MobilePC.** The Android desktop carries it as one of
  its applications. For that its window says whether it is still open, so the
  program that carries it can hand a later start's folders to it - in new
  tabs, as a second start does on a computer - instead of opening another
  window. Nothing changes on a computer.

#### 2026-11-25 *1.107.29*
- **Favorite folders can be highlighted.** Settings > Display > *Favorite
  folders* chooses how a favorite stands out in the folder display - no
  highlight, a solid background, a border around the box, or a shade from the
  top - in one colour of your choice, with or without the heart, and shows it
  on a live preview. With the default colour the border is drawn in the
  heart's red, and under a dark theme a background or shade is a dark tint of
  it. Kept in `config.ini` as `display.favorites.highlight`,
  `display.favorites.color` and `display.favorites.heart`.

#### 2026-11-25 *1.107.28*
- **No more crash while thumbnails are made.** UltraFiler could crash ("exception
  0xC0000005 ... libcairo-2.dll") in a folder with documents or slides, as
  their thumbnails were drawn while the window drew its own text. The text of
  each thread is now kept apart (framework: text layouts per thread).

#### 2026-11-24 *1.107.27*
- **Deleting a file no longer flashes the folder.** After a delete the whole
  folder was drawn again with plain type icons, and the thumbnails came back
  a moment later. Now the deleted file simply leaves, and every other tile
  keeps its thumbnail. The same holds for a rename, a copy into the folder,
  and a change noticed by the folder watch. A file whose content changed is
  made again in the background, and its tile shows the old thumbnail until
  the new one is ready.
- **The preview stays put while you drag a selection rectangle.** Drawing a
  rectangle over the files changed the selection with every file it crossed,
  and the preview pane followed each change - opening on one file, folding
  away on the second, opening again - so the files jumped under the pointer
  mid-drag. The pane now stays as it was until the rectangle is let go, and
  then shows what it ended on.
- **Settings > Cache cut the thumbnail switches in seven languages.** Their
  labels were one line in a fixed 440 px; German "Miniaturansichten zwischen
  Programmläufen auf dem Datenträger behalten" needs about 620 px, and French,
  Italian, Spanish, Polish, Hungarian and Greek ran over as well. A longer
  label now wraps onto a second line.
- **Find text cut its prompt in nineteen languages.** "Find files in this
  folder and its sub folders that contain:" was one 428 px line (German needs
  606 px); it now wraps onto a second line.

#### 2026-11-23 *1.107.26*
- **The path bar's old colours are back, and they are settings.** The folders
  on the way to the one shown are light grey again (#E4E6E9) and the folder
  shown is the strong blue (#0078D7) with white text, as before the bar took
  the theme's grey and pale accent. Settings > Display > Path bar has a colour
  box for each - *Parent folders colour* and *Current folder colour* - that
  opens the colour picker, with the bar following while you pick, and
  *Restore defaults*. The text on each segment is white or dark, whichever
  reads on its colour. Under a dark theme the default light grey becomes the
  theme's dark grey; a colour you choose is kept in either look.
- **Word and LibreOffice documents in the preview pane.** Selecting a `.docx`,
  `.doc` or `.odt` with Preview on left the pane closed, though spreadsheets
  and presentations showed there. The pane now shows the document's pages as
  they print - fitted to the pane's width, with the page strip, zoom and
  search - and a password-protected one offers Unlock.

#### 2026-11-21 *1.107.25*
- **The drive rings follow a dark / light switch.** The Computer page's drive
  cards kept the colours of the look they were built in: switched from dark to
  light while UltraFiler was open, the percentage in each ring was white on the
  white hole - invisible - and the free part stayed near-black. The cards are
  built again in the new look on every theme change, from the sizes already
  read.
- **Drive rows in a dark theme.** The tree's drive and phone rows kept a light
  pastel band - with dark text - across a dark tree whenever the saved drive
  colour was not exactly the default (a colour picked a shade off it, as most
  settings files hold). Under a dark theme any light drive colour now keeps
  its hue and comes down to the depth of the dark ground, with light text; a
  dark colour you chose stays as it is.
- **A symbol instead of an empty ring.** On the Computer page a drive with no
  size to show no longer draws a grey ring reading "n/a": a RAM disc that is a
  folder on the system drive shows a memory chip marked RAM, an FTP / SFTP
  server the server symbol, a cloud account the cloud, and a phone or drive
  that was asked and gave no size its own symbol - drawn in the theme's ink,
  so they read on a dark page.
- **Why a phone shows no size.** A phone's card said only "Size not
  available". One that shows no storage - locked, or left on "charging only"
  when it was plugged in - now says "Unlock the phone and allow file
  transfer"; any other failure says "Size could not be read" and writes the
  device's reason to the debug output.
- **Black icons in a dark theme.** The cloud of OneDrive and Dropbox on the
  Computer page and in the tree, and the tree's network, server, FTP,
  computer and phone icons, were drawn black on the dark ground. They are
  line art with no colours of their own, and are now drawn in the theme's
  ink: light in a dark theme, dark in a light one, white on the selected row.

#### 2026-11-20 *1.107.24*
- **Run in background.** A long copy, move, delete, compress or extract can be
  sent away from its progress window: the window closes and the status bar
  shows the operation instead - "Copying ULTRA OS → Projekte · 42 %", the
  progress bar, and a Show button that brings the window back (paused work
  comes back paused). The status bar's progress bar has a dark track in dark
  mode.

#### 2026-11-20 *1.107.23*
- **A presentation's thumbnail is its first slide**, drawn - for `.pptx`
  and its kin and for `.odp`, `.otp` and `.fodp` - instead of a page of its
  outline. A password-protected deck keeps its type glyph.

#### 2026-11-20 *1.107.22*
- **Extract into a folder that exists already, with the same options as
  copying.** When the folder named in the Extract dialog is there, UltraFiler
  now asks instead of quietly making "name (2)": *Keep both* (the numbered
  folder, as before), *Extract into existing*, or *Skip*. A foldable
  *Options* panel says what happens to a file of the archive that is in the
  folder already - replace always, only when the archive's file is newer,
  older, bigger or different, or skip identical files and keep both for the
  rest. The files left as they were are listed at the end.
- **The copy, move, delete, pack and unpack window shows more, and can
  pause.** Beside the ring: what is happening, where from and to, and the file
  being handled; under it the speed, the time left, the items and the size
  done (with the totals when one folder or file is copied or deleted); and a
  Pause / Resume button. The window costs the copy nothing measurable.

#### 2026-11-19 *1.107.21*
- **Dark mode across the dialogs.** Adding an FTP / SFTP or cloud drive opens
  a dark form under a dark look (it was a white window, its checkbox label
  invisible); long context menus, dropdown lists and scrolling settings pages
  show a dark scroll bar; the connection log's Close and the "Show hidden
  files" / "Scan sub folder" buttons take the theme's accent (framework fixes).
- **Light or dark, whatever the desktop says.** *Settings > Display > Display
  mode* chooses UltraFiler's look: **As the system says** (the default, and
  what every earlier release did) follows the desktop and UOS-Settings' Look
  page, live; **Light mode** and **Dark mode** keep UltraFiler in that look.
  The desktop's accent colour, fonts and high contrast still apply. The main
  window switches at once, and the choice is kept in `config.ini` as
  `display.mode`. The settings are now read before the window is built, so a
  filer set to Dark starts dark rather than switching after it appears.
- **The settings window follows a theme change while it is open.** It kept
  the look it opened with; now it switches at once with the main window -
  from its own Display mode page as well as from the desktop - its switches
  included.
- **A RAM disc on Windows without ImDisk is no longer asked for a size.**
  Without the ImDisk driver the "RAM disc" is a folder on the system drive,
  wiped when it is ejected. The size chosen in the *New RAM disc* dialog was
  never kept to - the folder holds whatever the drive has room for - and the
  disc's card on the Computer page showed the system drive's pie (the same
  69 % and free space as C:), which read as a disc as large as the drive. The
  dialog now asks for the name alone there and says the disc has no size of
  its own; the card shows a neutral ring with *Folder on the system drive* and
  *No size of its own*. With ImDisk installed, on macOS and on Linux the size
  is asked as before.
- **Copying over existing files: replace when newer, bigger or different.**
  The question for a file that exists already has a foldable *Replace
  options* panel, and the *Copy finished* summary an *Options for copying
  again* panel - ask, keep both, replace always, or replace only when the
  copied file is newer, bigger or different. "Copy skipped items again" now
  follows that choice even with *Settings > Handling > File operations* set
  to Skip, where it used to skip every file again. A file skipped this way is
  listed as "File exists already".
- **Replace when older, and Keep both without duplicates.** The same panels
  offer *Replace only when the copied file is older* - for bringing an
  earlier version back from a backup - and *Keep both: skip files that are
  identical*, which gives every other file a numbered name ("photo (2).jpg")
  but does not copy a file that is already there unchanged.
- **Settings > Display > Thumbnails and Detail view listed the file kinds in
  English** ("Bitmaps", "Vector graphics", "Spreadsheets", ...) on every
  desktop. They are named through `UltraCanvasFilerWidget::PreviewTypeText`
  now, in the reader's language, as the folder view's Display menu names them.
- The command bar's **New ▾** menu showed "Folder" in English; it is
  translated like the folder view's New > Folder, and the documents it
  creates are named in the reader's language ("Neue Tabelle.ods").

#### 2026-11-18 *1.107.20*
- **The Delete dialog is dark under a dark theme.** The list of what is about
  to be deleted (and the list in the copy / move questions) was white with a
  light grey header inside the dark dialog, and "Delete permanently" was a
  light pink button. The list now takes the theme's dark colours, and "Delete
  permanently" is a dark button with a light red outline and label.
- **A dialog left open follows a theme change.** The delete, copy, move and
  problem dialogs (and the Save dialog's Settings) kept the look they opened
  with when the theme changed while they were open; they now switch with it,
  at the filer's own type size.
- **Word and LibreOffice documents show a real thumbnail.** A `.docx`, `.doc`
  or `.odt` file's tile was a white square with the document's first lines of
  text in small grey type, though Settings > Display > Thumbnails had Docs
  switched on. It is now the document's first page as it looks - its layout,
  fonts, pictures, colours, header and footer - the way a PDF's tile shows its
  first page.

#### 2026-11-17 *1.107.19*
- **The status line's grey half reads under a dark theme.** The text after
  the bold part ("3 drives, 424.5 GB free of 1.3 TB in total · 3 items",
  a folder's counts, a History page's) was a fixed `#6b6b73`, which almost
  vanished on the dark status strip. It now comes from the theme
  (`FilerLook::statusQuiet`): the same `#6b6b73` under the standard light
  theme, the theme's faint text colour under Dark and the high-contrast
  themes. The line is written again when the theme changes while the filer
  runs. The scroll bars, the hidden-items notice's gear and the copy / move
  dialogs' list caption and note follow the theme too, through the
  framework's file display.
- **The right-hand display of the split view is dark under a dark theme.**
  It was built at start-up, still under the light look, and stays out of
  the window until the split view is turned on - and a theme change only
  reaches what is in a window, so it kept the light colours. The right-hand
  pane now takes the current theme each time it joins the window, and the
  preview's viewers do the same when the preview pane is put up again. The
  folder preview (a folder selected with the preview on) follows the theme
  too: its own sizes set by hand had switched the following off.
- **The path bars are dark under a dark theme.** Their segments were the
  arrow style's light grey (228, 230, 233), which glared on the dark rows.
  Under Dark they are the theme's raised dark grey now, with the theme's
  hover and pressed shades, and the seam between two segments is the row's
  ground. The segment of the folder you are in keeps its strong blue with
  white text. The window's path bar and the split view's two are styled
  again on every theme change; the light and high-contrast looks are as
  before.

#### 2026-11-17 *1.107.18*
- **A hidden folder in the tree is drawn lighter.** When Extras > Open
  location, a typed location or a recent one leads into a folder the tree
  leaves out - `~/.config`, `AppData`, one outside the curated Home list -
  the tree adds its row so it can select it, in name order among its
  siblings, and now draws its name in the theme's muted text colour, so it
  reads as a folder that is normally hidden. Uses the framework's new
  `TreeNodeData::dimmed`.

#### 2026-11-16 *1.107.17*
- **The question before a move or a copy is easier to read, and comes in
  two styles.** It showed both paths in red, broke the destination in the
  middle of a folder name and made you compare two long paths to find the
  one folder that differed. It now shows the file's icon, type and size, and
  the two paths as breadcrumbs with the folder that matters in bold.
  **Settings > Display > Copy dialog style** chooses between that *Summary*
  (the default) and *Cards*, which shows the file and its destination folder
  side by side with an arrow between them and sets the other choice (*Copy
  instead*) apart from the answer. The framework half is in the UltraCanvas
  changelog (`SetTransferDialogStyle`).

#### 2026-11-14 *1.107.16*
- **The path bar is dark on a dark desktop.** The breadcrumb above the file
  display (and the one over each half of the split view) was a light grey
  strip under a dark theme; it now takes the theme's colours and follows a
  change of look while UltraFiler runs.
- **The folder tree's drive rows and selected row read in dark.** With the
  default drive colour, the drive rows are a quiet blue tint of the dark
  ground instead of a light blue band; a colour you picked yourself stays
  as it is. The selected row's text is white or dark by its background, so
  it is no longer dark blue on blue.
- **Disabled buttons no longer turn into light grey blocks in dark.** Back
  and Forward with nowhere to go, and the buttons of the Attributes, Access
  and folder export windows, use the theme's colours in every state.
- **`UltraFiler --ram-disc` shows the RAM disc, or offers to make one.** The
  first RAM disc mounted now opens in a tab (a tab on it already is switched
  to); when there is none, the *New RAM disc* dialog opens, as *+ Drive > RAM
  disc...* does. A running UltraFiler takes the request from a later start
  and comes forward. Asked before the start-up probe has answered, it waits
  for it; a system that cannot make RAM discs says so. UltraDesktop's RAM
  disc button starts it this way.
- **The view-mode dropdown's glyphs show in the dark look.** They are drawn in the dropdown's text colour (framework `SetIconsAsMask`), not black on the dark field.

#### 2026-11-14 *1.107.15*
- **File names under thumbnail tiles take up to 3 rows by default.** A fresh
  installation (or a config with no or an unreadable
  `display.file.names.lines`) now starts on *Maximum 3 rows* in Settings >
  Display > File names, instead of 2, so long names keep more of themselves
  before the "…". A choice already saved in the config is kept.

#### 2026-11-12 *1.107.14*
- **Proxy settings and the other dialogs no longer stay on top of other
  programs.** They sat above every application's windows and could not be
  sent behind them; now they stay above UltraFiler's own window only, as the
  Settings window always did. The change is in the framework's
  `DialogConfig`; see the framework changelog.

#### 2026-11-11 *1.107.13*
- **The window follows the desktop's look.** Light or dark as the desktop
  is - or as *Look* on UOS-Settings' Appearance page says - in the desktop's
  font and size, and a change while UltraFiler runs is taken at once. Every
  surface the window, its dialogs and its tab strips painted in a colour of
  their own (the tool rows and buttons, the status strip, the folder tree,
  the computer page, the search field, the New folder split button, the
  Scan sub folder button, the connection log badge) is a role of the
  framework theme now (`UltraFilerLook.h`); the file displays, dropdowns,
  menus and tree follow the theme by themselves, so a dark desktop gives a
  dark filer throughout. The window's text size is the theme's body size
  (the desktop's interface font size) rather than a fixed 9 pt. A drive row
  of the folder tree keeps its chosen background and picks its text colour
  by it, so it reads in both looks.

#### 2026-11-11 *1.107.12*
- **The toolbar's dropdowns show their entries whole.** The View, Order by
  and Video dropdowns had widths sized for the English entries, so a longer
  translation was cut off - the Video mode read *Automatisch al…* in German.
  Each now widens to its longest entry where a translation needs it, and
  keeps its width where the entries fit.
- **The toolbar's captions show in full, and *Sort* reads *Order by*.** The
  captions in front of the View, Order by and Video dropdowns had a fixed
  width, so a longer translation was cut off at every window size - German
  read *Sortie…*. Each caption now takes the width of its text and shows
  whole wherever the window has room; only when the bar is too narrow for
  everything does it shorten, after the search field has given way first.
  The sort caption is *Order by* in English (*Sortieren nach* in German).

#### 2026-11-11 *1.107.11*
- **Copying and pasting keeps the files' original dates.** A pasted, dropped
  or duplicated file - and a file moved to another drive - was dated the
  moment of the copy: on Windows its *Created* date, on Linux and macOS every
  date, and a large file or a folder lost all of them on every system. Copies
  now keep the original's modified and accessed dates everywhere and its
  created date on Windows and macOS (Linux lets no program set a creation
  date). A folder's dates are set after its contents are copied in.
- **Settings > Extras > Proxy.** FTP, SFTP, WebDAV and the cloud drives go
  through the proxy every ULTRA OS application shares - the system's until
  another is chosen - and the page opens the Proxy settings dialog to choose
  one: none, or an HTTP or SOCKS proxy with the hosts reached directly and a
  sign-in. Before, a remote drive never went through a proxy.
- **Files copied to or from a remote drive, or extracted from an archive, keep
  their dates.** An upload to an FTP, SFTP, WebDAV, Nextcloud, Dropbox,
  Google Drive or OneDrive drive was dated the moment it arrived, and a file
  copied off one the moment it landed. Now an upload keeps the file's
  modified date (and its created date on Nextcloud, Google Drive and OneDrive)
  and a download gets the date the server holds. *Extract* gives an
  unpacked file its date from the archive and, from a ZIP or 7z, its created
  date as well on Windows and macOS.
- **A video's details now say what the clip is.** The preview's Details panel
  showed only a video's name, path, size and type, and the status bar its
  name, size and position in the folder. Both now read the clip's own headers
  (MP4 / MOV, MKV / WebM, AVI) through the framework's new
  `ReadVideoFileInfo`: the status bar adds the picture size, frame rate, video
  codec, the sound (codec, sample rate, channels - or *no audio*) and the
  length; the Details panel adds the container, exact duration, bit rates,
  codec profile and level, display size and aspect ratio, frame count, bit
  depth, rotation, the sound's channels and language, the track counts and
  the file's title, encoder and creation time.
- **The file list names a film's picture size.** A video's line under its icon
  (the Length field) and in the status bar now reads
  `1:23 · 1920 × 1080 · H.264` - a phone's portrait clip upright, an
  anamorphic one at its display width - from the same header reader the
  preview's Details use, so the two never disagree; before it said the length
  and the codec only, from a parser of the list's own.

#### 2026-11-10 *1.107.10*
- **A file on a drive with no preview opens in its program.** Double-clicking
  a document, a spreadsheet, an archive or anything else on a drive that the
  preview pane does not show did nothing: the system's opener was handed the
  drive's path and found no file. It is now fetched like any download, with
  its progress on the status line, into UltraCanvas's cache folder
  (`remote-opened`, one folder per file and version) and opened with the
  program this computer opens its type with (`OpenRemoteFile`). The status
  line says changes to the copy are not saved to the drive. Opened again
  while the file on the server is unchanged, the same copy opens without a
  request; a fetch that did not finish is never opened. A program, a script,
  an installer or a launcher is not started from a drive - the dialog says to
  copy it to this computer first - since on Windows the system's opener runs
  such a file. A fetch that fails says so in a dialog, a file no longer there
  as *File not found* with its folder read again.
- **A drive's folder fetched a while ago is asked for again when opened.**
  Within a session a listing was served from the cache for good, so leaving
  a folder and coming back never showed a file another device had added or
  deleted. A listing older than two minutes (`kRemoteListingFreshFor`) is now
  shown as it was and fetched again behind it when its folder is listed, as
  a listing kept from the last run is; within the two minutes, and for a
  subfolder fetched ahead, it costs no request.
- **Configure drive saves while the server is out of reach.** Save always
  signed in first, so a drive whose server could not be reached could not
  even be renamed. Once that sign-in fails, *Save without signing in* appears
  beside Cancel and stores the settings as they are, to be tried the next
  time the drive is opened.

#### 2026-11-10 *1.107.9*
- **The path bar names a drive by its volume, and a setting says whether.**
  The path bar above the file display called a drive "D:" while the folder
  tree and the Computer page call it "My Passport Ultra (D:)". It now shows
  the same name, on the drive's own node and in the list of drives under its
  Computer entry, also over each pane of the split view. Settings > Display
  > Path bar turns it off, for a shorter strip with the letter alone (saved
  as `display.pathbar.volume.names`, on by default). The names are the ones
  the tree has already read, so the strip never waits on a disk; a drive
  whose volume has no name, and a network drive, keep the letter.

#### 2026-11-10 *1.107.8*
- **A remote drive that can no longer sign in can be deleted or mended.**
  Its row under *Remote Drives* kept *Delete* greyed out, like every root of
  the tree, and nothing offered to change its settings, so a drive whose
  password was changed on the server stayed in the tree for good, failing.
  - *Delete* on a drive's row now deletes the drive from UltraFiler, after a
    question that says the files on the server are not touched: its account
    and saved password go (`UltraFilerRemoteDrives::RemoveDrive`), and so do
    its cached listings and the requests still waiting for it - the question
    counts the uploads and downloads that are dropped. A display on the drive
    moves to Home.
  - *Configure drive* beside it opens the add-drive form filled in with the
    drive's settings (UltraCloud's new `ShowEditAccountDialog`): the kind of
    server fixed, the protocol, server, port, user, key file and folder as
    stored, and the password field empty, which keeps the saved password
    unless a new one is typed. Saving signs in first and stores only what the
    server accepts; the drive keeps its id, so open folders and pins on it
    still work, and is read again with the new settings. Its sign-ins are in
    the connection log as *Configure drive*.
- **Refresh on every folder.** A drive's folders are shown from a cache, so
  a file uploaded or deleted from another device did not show, even after
  leaving the folder and coming back. *Refresh* is now in the folder tree's
  context menu for every folder and drive row, and in the folder display's
  context menu for the folder shown or the folder right-clicked: the folder
  is read again with its tree rows and every display showing it, and on a
  drive the server is asked again, ahead of the queue, while the files it
  showed stay on screen (`RefreshFolderEverywhere`,
  `UltraFilerRemoteDrives::RefreshFolder`). The toolbar's *Refresh* does the
  same on a drive instead of blanking the folder until the answer is in.
- **A file deleted on a drive says so in a dialog.** Selecting such a file -
  a picture on Google Drive deleted from another device, say - only put
  *No preview of ...* on the status line. A preview fetch that fails now
  carries what kind of failure it was (`RemoteFailure`): a file that is not
  there opens *File not found* and its folder is read again, so the file
  leaves the display; a refused sign-in or another refusal opens *Cannot open
  the file*, pointing to the connection log. A network that does not answer
  or a service that asks to wait stays a note on the status line, and the
  dialog comes once per selection, not at every update of the pane.

#### 2026-11-10 *1.107.7*
- **The Computer page lists the remote drives and the RAM discs too.** Under
  Drives, a "Remote Drives" section has a card for each FTP / SFTP server and
  cloud account, and a "RAM Discs" section one for each RAM disc - the same
  card a drive has, opening the drive when clicked. A section shows only
  while it has a card. A RAM disc that is also a drive letter (ImDisk) is
  under RAM Discs, not Drives. A remote drive's ring stays neutral: UltraCloud
  does not say how full a server or an account is. The page's headings are
  translated now as well.
- **A drive shows its name, as Explorer does.** The folder tree and the
  drive cards on the Computer page used to call a drive by its letter alone
  ("D:"); they now show the volume's own name with it - "My Passport Ultra
  (D:)", "Windows-SSD (C:)". The name is read off the UI thread, so the
  letters show first and the names follow a moment later; a renamed volume
  is picked up on the next drive refresh. Network drives keep their letter.
- **An external USB drive no longer appears twice.** A drive such as a
  "My Passport Ultra" showed both as its letter (D:) and as a portable
  device under its own name, reached through an `ultracloud://device-…`
  path that lists the folders but draws no thumbnails and copies every file
  over WPD. Only the drive letter is listed now; phones, cameras and players
  (MTP / PTP) still come in as before.
- **The "New RAM disc" dialog shows its whole note.** The explanation under
  the size ran to more lines than its fixed box held, so its last line was
  cut off just above the buttons. The note is now measured and as tall as
  its text, the window grows to fit it, and Create and Cancel sit at the
  bottom right (`UltraFilerRamDiskDialog.cpp` 1.1.2).
- **The rest of the "New RAM disc" dialog is translated.** The notes on how
  the memory is used, how much is free, and that everything is lost on
  eject, and the messages for a missing, too long or wrongly spelt name,
  were English in every language; they now go through `Tr` (German
  included, the other languages follow with the next catalogue draft).
- **The tree's Cloud Storage, Remote Drives and RAM Discs rows do something.**
  Selecting one changed nothing. Each now opens the Computer page with its
  own section alone: the cloud folders, the remote drives' cards, or the RAM
  discs' cards. The Computer row, the breadcrumb and the Up button still show
  the whole page.

#### 2026-11-06 *1.107.6*
- **A failed cloud operation or listing says why in your language.** A
  download, upload, delete or rename that fails on a remote drive, and a
  folder that cannot be listed, used to show only the provider's English
  text ("cannot list this folder: 530 Login incorrect"). They now lead with
  a sentence in the reader's language picked by the failure's kind -
  sign-in refused, server unreachable, not found, the server's error with
  its HTTP status, rate limited - through UltraCloud's `DescribeResult`,
  and keep the provider's own words in brackets, since "550 Permission
  denied" still tells the user what to change
  (`UltraFilerRemoteDrives.cpp` 1.14.2).

#### 2026-11-06 *1.107.5*
- **Text selected in the preview pane can be copied.** Ctrl+C after
  selecting text in a previewed text file or in the Details panel copied the
  selected files instead (the file display still held the keyboard). A press
  in the text now moves the keyboard to the preview, so Ctrl+C copies the
  text, Ctrl+A selects all of it, and a right-click opens Copy / Select All.

#### 2026-11-05 *1.107.4*
- **The folder tree drops a folder deleted in the file pane, even when the
  delete stopped at a locked file first.** Windows kept such a folder listed
  until the program holding the file let go. The tree looked at the folder
  the moment the delete reported, saw it still there, and kept its row. The
  tree now also follows what a pane's folder watch sees change on disk. A
  folder that goes later, or that another program deletes or creates in a
  folder a pane shows, is brought in line as soon as the pane re-lists it.

#### 2026-11-04 *1.107.3*
- **UltraFiler in every language.** The settings window's last English
  texts - the folder tree's colours and width, the file-operation and
  thumbnail-cache captions, the cache figures, the TAR page's labels - go
  through `Tr`, the counts through `TrN`; a cache note that translated only
  its first half is one sentence now; the conflict choices' element ids no
  longer change with the language. And UltraFiler's own catalogue
  (`media/locale/<lang>/UltraFiler.json`) now exists in all thirty
  languages: until now every one of its texts - the toolbar, the menus,
  the dialogs, the status line, the whole settings window - showed in
  English whatever the language.

#### 2026-11-04 *1.107.2*
- **Deleting a folder on an external drive no longer ends in "could not be
  deleted even with administrator permission".** Windows answers "Access is
  denied" for several things that are not about permission. Read-only
  folders inside the one being deleted are one of them. So is a picture
  UltraFiler itself still held from drawing its thumbnail. UltraFiler now
  handles each of these as Explorer does, and asks for administrator rights
  only when the access list says no. The framework change is
  `UltraCanvasFileRemoval`; see the framework changelog.
- **Deleting, moving or renaming a folder while the other pane shows a
  subfolder of it works as it does with one pane.** The other pane's folder
  watch no longer holds the subfolder open while the operation runs.
- **A read-only folder is deleted without the "write-protected?" question on
  Windows**, as Explorer deletes it.
- **A pane whose folder is deleted - from the other pane or by another
  program - moves up to the nearest folder that is still there**, instead of
  showing an empty folder that no longer exists. A USB stick pulled out is
  still waited for, so plugging it back in shows its folder again.

#### 2026-11-04 *1.107.1*
- Seventeen more texts go through `Tr`: the settings window's and the
  properties' buttons, the Run Windows program dialog's environment item
  and its Wine note, the folder tree's section names, the upload
  conflict's and the eject question's buttons, the CSV export filter.

#### 2026-11-04 *1.107.0*
- **UltraFiler speaks the chosen language.** Its own texts - the toolbar's
  tooltips and drop-downs, the menus, the dialogs (Find text, New RAM disc,
  Run Windows program, the connection log, the properties), the status
  line's messages and the whole settings window - go through `Tr`, so they
  follow the language set in UOS-Settings; `media/locale/en/UltraFiler.json`
  is its set, over the *Computer* base set and the standard set. The
  settings window's start page gains **Translate UltraFiler...**, which
  opens the localisation editor on UltraFiler's own set in the language it
  runs in. Texts built from pieces in the deeper code paths (the remote
  drives' and the RAM discs' error reports) stay English until their pass.
#### 2026-11-04 *1.106.0*
- **The preview pane shows a loading ring while a file opens.** Selecting a
  file showed the previous one until the new one had been read and decoded -
  for a large picture, PDF or video long enough to look like the wrong file
  was selected, with the window not answering meanwhile. The pane now shows
  a turning ring and the file's name at once and reads the file after that
  frame (the viewer's `OpenFileWhenShown`); selections made while one loads
  replace it instead of queuing behind it, so holding an arrow key through a
  folder decodes only the file it stops on. The pane is compared with the
  file on its way (`PreviewPanePath`), so a refresh during the load does not
  start it over.

#### 2026-11-03 *1.105.0*
- **A file opened in its own viewer window shows a loading ring and its name
  until it is open**, not *No media*, and the window title follows the file
  as the arrow keys browse the folder (it was fixed to the first file). See
  the framework changelog (`OpenFileWhenShown`, `onCurrentFileChanged`).

#### 2026-11-02 *1.104.0*
- **Windows: "Linux" and "Network" in the folder tree.** Two sections after
  Computer, where Explorer has them. *Linux* lists the WSL distributions
  (`\\wsl$\Ubuntu`), each opened like a drive - and not touched before it is
  opened, since touching one starts it. *Network* lists the computers of the
  workgroup or domain and the servers of your connections; opening one lists
  its shared folders under its row and in the folder display, read off the UI
  thread. Typing `\\NAS` into the path bar opens that computer too, and it is
  kept in the section, so a NAS the network list does not show stays one
  click away. Rests on the framework's new `UltraCanvasNetworkPlaces` - see
  the UltraCanvas changelog.
- **Windows: the Network section finds the computers Explorer finds.** It
  showed only the computers of the old network browser list, which a current
  network (SMB 1 off) leaves short or empty; it now also lists the computers
  that announce themselves through WS-Discovery - other Windows PCs, NAS
  boxes running wsdd - as Explorer does. A computer on another subnet is still
  opened by typing `\\NAS` into the path bar and kept in the section.

#### 2026-11-01 *1.103.0*
- **The settings window is built on the framework's settings page kit**
  (`UltraCanvasSettingsPageKit`, framework changelog `settings-page-kit`):
  the window, the page skeleton and the controls come from it, where they
  were this window's own. Nothing changes on screen.

#### 2026-11-01 *1.102.0*
- **A folder of programs no longer shows one program's icon on all of them
  when it is first opened.** On Windows the programs that were still
  loading their icon, and the console tools that have none, drew the icon of
  whichever program came first (ArtCreator's, in the report) instead of the
  generic application icon. Fixed in the framework (see its changelog,
  `HostFileIconProbeName`).

#### 2026-11-01 *1.101.0*
- **Phones and cameras show up under Computer.** A phone, camera or media
  player plugged in over USB (MTP / PTP) has no drive letter, so UltraFiler
  never listed it while Explorer did. On Windows it now appears under
  Computer in the tree and as a card on the Computer page - with its used
  and free space, internal storage and SD card together, like a drive's card
  - as soon as it is plugged in, and goes when it is pulled out (a display showing it goes Home).
  It is browsed through the remote-drive machinery - folders from a cache
  filled by a worker, previews, copying off and onto the phone, rename,
  delete, new folder - and its account is never saved. A locked phone, or
  one on "charging only", says to unlock it and choose File transfer instead
  of showing an empty folder. On macOS an iPhone, iPad or camera appears the
  same way through Image Capture, read-only: its photos and videos open,
  preview and copy off. On Linux the phones, cameras and shares the
  desktop mounted through GVFS are listed with the drives under readable
  names. Both rest on framework changes - see the UltraCanvas changelog
  entries "UltraCanvasPortableDevices" and "Linux: the phones, cameras and
  shares the desktop mounted are volumes".

#### 2026-11-01 *1.100.0*
- **Settings > Display > New tab** decides what the "+" at the end of the tab
  strip opens: **Show current folder** (the default, as before), **Show Home
  folder**, or the new **Show Computer** - the Computer page with the drives
  and their free space, Home and the cloud folders, with the Home folder
  behind it in the new tab. The choice used to sit under Handling > Tabs with
  only the first two; a choice made there carries over.

#### 2026-10-31 *1.99.0*
- **macOS: an application could be pinned into the folder tree, and the
  tree pinned it to the wrong Favorites tab.** The tree lists every
  directory, an `.app` included. Its "Pin > To Treeview" put the application
  into the tree's Pinned section as a folder row whose click opened the
  inside of the bundle, and its "Pin > To Favorites" filed it under Folders
  rather than Apps. An application now never goes into the Pinned section -
  not from the tree's menu, the file display's Pin menu, or a drop on the
  section - and the tree pins it under Favorites > Apps like the file display
  does. Applications pinned into the tree before move to Favorites > Apps at
  the next start, with the date they were pinned.
- **macOS: the folder tree listed every application as a folder.** An `.app`
  is a directory on disk, so `/Applications` opened onto a column of
  expandable folder rows that led into the inside of each bundle - where the
  Finder's sidebar and column view show none. The tree now leaves application
  bundles out, as it leaves hidden folders out; the file display still shows
  them and starts them on a double-click. A folder that only ends in ".app"
  (no `Contents/Info.plist`) and other bundle kinds stay in the tree.

#### 2026-10-30 *1.98.0*
- **On macOS a saved file now appears at once** instead of on the next poll of
  the folder, and on every platform a file saved while a folder was being
  opened is no longer missed. Both are framework changes - see the UltraCanvas
  changelog entries "macOS gets a native folder watch (FSEvents)" and "A file
  saved into a folder just opened in the Filer was missed".
- **A file saved into the open folder by another program (a Firefox "Save
  Image As", for one) did not appear** until the folder was refreshed by hand.
  Fixed in the framework's Filer widget - see the UltraCanvas changelog entry
  "The Filer missed a file saved into the open folder".
- **macOS: a double-click on an application in the folder display did
  nothing.** An `.app` is a folder on disk that the file display launches
  instead of entering, and UltraFiler's double-click handler skipped every
  folder before looking at what it was. The application now starts, as it does
  in the Finder and already did in the preview pane's folder peek, and the
  History lists it under Apps rather than Folders.
- **macOS: a pinned application went to the Favorites' Folders tab.** Pinning
  now files an `.app` under Apps, beside the other applications, and its heart
  mark and Unpin find it there. Applications pinned earlier are moved from
  Folders to Apps at the next start, keeping the date they were pinned - left
  where they were, they could no longer have been unpinned
  (`UltraFilerFavorites::Reclassify`).
- **A double-click on a picture, an audio file or a video starts UltraViewer
  with it.** It comes first - before the registered program and before the
  preview pane - in every folder display, the split view's right-hand one and
  the folder peek in the preview pane included; a running UltraViewer shows the
  file in place of what it showed. When UltraViewer cannot be found or started,
  or the file is inside an archive or on a remote drive, the file opens the way
  it did before and the status bar says why, so a double-click never comes to
  nothing. *Settings > Handling > Opening files* has the new checkbox "Open
  pictures, audio and video in UltraViewer" (on by default;
  `handling.files.media.ultraviewer` in the settings file). Finding UltraViewer
  inside its own app bundle on macOS is a framework change - see the
  UltraCanvas changelog entry "`FindProgram` / `LaunchProgram` find a sibling
  application on macOS".

#### 2026-10-30 *1.97.0*
- **Settings > Archives > TAR** sets how Compress packs a `.tar`,
  `.tar.gz`, `.tar.bz2`, `.tar.xz` and `.tar.zst`: the compression level of
  gzip, bzip2, xz and Zstandard (their own defaults - 6, 9, 6, 3 - until
  changed), the threads of xz and Zstandard (every core by default),
  Zstandard's long mode (`--long=27`), the header format (PAX, GNU tar or
  ustar), whether each file keeps its modification time, permissions and
  owner, whether a symbolic link is stored as a link or as what it points
  to, and patterns of names to leave out (`.git`, `*.tmp`, `build/*.o`).
  *Restore defaults* puts them all back.
- **Pointing at an entry of the Compress menu shows what it packs with** -
  the equivalent command line, e.g.
  `tar --format=pax --owner=0 --group=0 --numeric-owner -cf - <files> | xz -6 -T0`,
  and what is kept of each file - so the TAR settings can be read off the
  menu itself.
- Packed files keep their own modification time and permissions (they used
  to carry the time they were packed and 0644) - see the framework
  changelog.
- **7-Zip and TAR archives get an archive icon on Windows.** Without 7-Zip
  or another program registered for them, `.7z`, `.tar`, `.tar.gz`,
  `.tar.bz2`, `.tar.xz` and `.tar.zst` files were drawn as a blank page;
  they now show UltraFiler's own archive icon with the extension on it,
  while `.zip` and every other registered type keep Explorer's icon - see
  the framework changelog.

#### 2026-10-30 *1.96.0*
- **Widening a column in the Details view moves the columns after it**
  instead of taking the width from the column on its right - dragging the
  divider at a column's right edge in the header resizes that column alone,
  and a table that grows past the window scrolls sideways (Shift+wheel, a
  sideways wheel or the scrollbar under the rows). This is the default now;
  it comes from the framework's `UltraCanvasFilerWidget` (see
  `Docs/UltraCanvas/changelog.d/filer-details-push-columns.md`).
- **The "Drive" button sits at the right end of the toolbar**, just left of
  the Settings gear, instead of between the Favorites heart and the path bar.
- **Settings > Display > File names.** How much of a long name a thumbnail
  tile shows is now a choice: *Full name* (as many rows as the name needs),
  or at most *2*, *3* or *4 rows*. With a limit, a name that needs more rows
  keeps its end - the start of the last row gives way to "…" so the extension
  stays readable - and hovering the tile shows the whole name. Every tile of a
  grid row is as tall as its longest caption, so the rows grow and shrink with
  the choice; the Details, List and Size bars views keep one line per file. The
  treemap's cells follow the same limit within the room a cell has. The
  default stays at 2 rows, the caption earlier releases drew; the choice is
  saved to `config.ini` (`display.file.names.lines` = `full`, `2`, `3` or `4`)
  and applied to every file display of the window. Needs the framework's
  `UltraCanvasFilerWidget::SetCaptionMaxLines` (see
  `Docs/UltraCanvas/changelog.d/filer-caption-max-lines.md`).

#### 2026-10-28 *1.95.0*
- **Home and Computer lead the navigation row.** The Home button moved from
  after Refresh to the first place, and a new **Computer** button beside it
  opens the Computer page (the main folders and a card per drive) in one
  click, the way the tree's Computer row and the breadcrumb's first node do.
  Both are flat, like the split-view, History and Favorites buttons: no frame,
  tinted only under the pointer. The Computer icon is a new line-style
  `media/icons/computer.svg` drawn to match `home.svg`.
- **Extras > Open location** opens the folders a user is sent to and cannot
  easily find, in the active tab. The *UltraCanvas* block lists where the
  framework writes: **Crash dumps** (`%LOCALAPPDATA%\UltraCanvas\CrashDumps`,
  or `ULTRACANVAS_CRASH_DUMP_DIR`; Windows only), **Settings**, **UltraFiler
  settings** and **Cache**. The *System* block lists the operating system's
  places: application data, temporary files, crash reports, logs, startup
  programs, fonts and `/etc` / `drivers\etc`, chosen per platform:
  - Windows: Windows Error Reporting's dumps and report archive, the Start
    menu and Startup folders, Program Files.
  - macOS: `~/Library/Logs/DiagnosticReports`, Preferences, LaunchAgents.
  - Linux: the XDG folders, `/var/crash`, the systemd core dumps.

  A folder that does not exist yet is listed greyed out, so "there are no
  crash dumps" reads at a glance. Hovering an entry shows the full path it
  opens, a greyed-out one included.
- **Enter location…** (also **Ctrl+L**, wherever the focus is) opens a
  typed folder or file the way the system writes it. It expands `%VAR%` on
  Windows (`%LOCALAPPDATA%\UltraCanvas\CrashDumps`), `$VAR` / `${VAR}`
  elsewhere, and a leading `~`. It strips the quotes "Copy as path" adds, and
  reads a relative path from the folder on screen. A file opens its folder
  with the file selected.
- A location that does not exist is reported with the path it expanded to,
  so an unset variable shows. The last ten locations that opened are kept,
  as typed, in the submenu's *Recent* block, with **Clear recent locations**.

#### 2026-10-27 *1.94.0*
- **The preview pane picks a backdrop that suits each transparent picture or
  drawing** (the media viewer's new Auto backdrop), and remembers the auto
  swatch like any other choice (`preview.transparent.auto`). An existing
  settings file with no such line starts on Auto; picking a colour or the
  checkerboard in the strip under the preview switches it off again.

#### 2026-10-25 *1.93.0*
- **Starting UltraFiler after closing it said "UltraFiler is already
  running"** on Windows, and the old copy - no window, still in Task Manager -
  had to be ended by hand. UltraFiler hosts the per-user message bus when it is
  started first, and the bus's clean-up at exit could wait for ever inside
  Windows' process shutdown, holding the lock that lets only one UltraFiler
  run; that clean-up no longer runs there. Whatever else keeps a closed
  UltraFiler from ending, the framework's exit watchdog now ends it ten
  seconds after its window closed and leaves `UltraFiler-exit-*.txt` in
  `%LOCALAPPDATA%\UltraCanvas\CrashDumps` naming the step it was stuck in, and
  a start made meanwhile waits for it and opens.

#### 2026-10-24 *1.92.0*
- **The status bar and the info bar agree on a selection's size.** The status
  bar said `103.59 KB` where the info bar and the preview said `103.6 KB`; it
  now uses the filer widget's own formatting.
- **The "items are hidden here" notice is part of the folder view**, on its
  white background instead of a grey strip, and a **gear** right of
  *Show hidden files* opens Settings straight on *Display > Home folder* (in
  any other folder: *Display > Ignored files*, the setting that hid something
  there).
- **One status bar instead of three.** The file display's own info bar is
  gone; its line - the selected file's name, type, size, pixels, date and
  attributes, or the folder's counts and size - is now the left half of the
  window's status bar, with "1 of 404 selected" beside it. What is happening
  (a drive at work, a copy that ended, a print or share result, an error, the
  sub-folder search) sits on the right and stays until the next action, so a
  message no longer hides the folder's counts. Several selected read
  "3 of 404 selected"; an error from a drive is red.

#### 2026-10-22 *1.91.0*
- **A remote drive's path bar shows the drive, not a broken local path.** The
  path bar read an FTP / SFTP / cloud drive's path as a folder on this
  computer: on Windows it showed *Computer > C: > Users > <name> >
  ultracloud:*, and the *ultracloud:* node opened a local folder that does
  not exist - an empty display, with that path in the title and the tab. A
  drive's path bar is now *Computer > FTP: <drive> > <folder> > ...*, each
  node opening that folder on the drive; the split view's pane headers
  follow it.
- **A tab on a drive's top folder is titled with the drive's name** instead of
  its raw `ultracloud://<account>/` address; a tab deeper in the drive keeps
  the folder's name.

#### 2026-10-22 *1.90.0*
- **The Rename button on a hovered file shows a "T", not a pencil.** The
  pencil looked like "edit the file"; the button renames it, so it now draws
  a text glyph. The strip's tooltips also name each button's keyboard
  shortcut (Ctrl+C, Ctrl+X, F2, Del). UltraCanvasFilerWidget does this
  (framework changelog: `filer-rename-text-glyph`).
- **Cut on a hovered file is greyed out on a drive**, as it is in the
  right-click menu: the hover button had started a cut there that could not
  be completed.
- **Copy and Cut on a hovered file flash a green checkmark** once the files
  are on the clipboard, so a press visibly landed.

#### 2026-10-21 *1.89.0*
- **Changes on an FTP drive go on the connection already open.** A delete, a
  rename, a new folder - and the rename that puts an upload in place - each
  logged in on a connection of their own: a second login per change, and on
  a server that allows one connection per address the change got in only by
  closing the drive's listing connection first (1.86.0). Now a change goes
  on the connection the drive has open, like a listing or an upload - the
  connection log shows *Using the open connection* and no new login. Two
  drives on such a server as different accounts still need a connection
  each, and now take turns for listings and transfers too: one turned away at
  the login closes the other's and gets in. UltraNet does this (framework
  changelog: `ftp-change-on-kept-connection`).

#### 2026-10-21 *1.88.0*
- **Ctrl-selecting several files leaves the preview pane as it is.** The
  pane shows a single file or folder, so the second file picked with
  Ctrl+click folded it away - widening the folder display and moving every
  file under the pointer - and deselecting back to one file opened it
  again. A selection changed with Ctrl held (Ctrl+click, a Ctrl marquee,
  Ctrl+A) now leaves the pane showing what it showed; the next selection
  made without Ctrl brings it up to date.

#### 2026-10-20 *1.87.0*
- **The preview pane shows PDFs in the PDF view, and unlocks protected
  files.** A PDF in the preview pane had been a picture of its first page; it
  is the PDF view again, pages and all, and PDFs on a remote drive are still
  fetched to preview them. A password-protected PDF or UltraCanvas layered
  image shows an **Unlock** button in the pane's info line that asks for the
  password; while the folder is browsed it is kept, so selecting the file
  again - or another one there with the same password - previews it without
  asking. The passwords are forgotten - and an unlocked preview locked again -
  when the screen locks or UltraFiler has been left alone for ten minutes,
  and an unlocked preview says *unlocked* beside *PDF* in the info line
  (framework changelog, pending entries `media-viewer-unlock` and
  `session-lock`).
- **Settings > Handling > Protected files.** How long UltraFiler may be left
  alone before the preview forgets those passwords: a slider from *Never*
  to 120 minutes, 10 by default. The screen lock forgets them whatever is
  set.

#### 2026-10-20 *1.86.0*
- **Changes on an FTP server that takes one connection at a time work.** A
  delete, a rename, a new folder - and the rename that puts an upload in
  place - each log in on an FTP connection of their own, and a server that
  allows one connection per address (vsftpd's `max_per_ip=1`, ProFTPD's
  `MaxClientsPerHost 1`) turned that one away with *421 There are too many
  connections from your internet address.* while the drive kept its listing
  connection open: the delete failed, and an upload stayed under its hidden
  part name until the next run. Now the connection kept open is closed and
  the change sent again - waiting a moment if the server is still counting
  the closed one - and the connection log says so. UltraNet does this
  (framework changelog: `ftp-change-one-connection-server`).
- **A folder the tree is reading for you is named on the status bar.**
  Expanding a drive's folder in the folder tree that was already being read
  ahead showed the thin bar on its row and nothing on the status bar, which
  went on showing the item count: a folder read ahead reports nothing. Now,
  until its subfolders are in, the status bar says what it waits for - *Reading
  /photos from Studio FTP (ftp://files.example.org) - Retrieving directory
  listing... - 3 s*, or *Waiting for Studio FTP - 1 request ahead* - after a
  transfer's progress when one is running.

#### 2026-10-20 *1.85.0*
- **A drive's folder being opened or updated no longer covers the folder
  display.** Opening a folder on an FTP, SFTP or cloud drive put a turning
  ring, *Loading folder* and a line about the connection in the middle of
  the display, and every change to the folder - an upload, a rename, a
  delete - threw its listing away, so the files vanished behind that notice
  until it had been read again: during a batch upload, for the whole batch.
  Now the display keeps what it showed and marks the wait with a thin blue
  bar sliding along its foot; the words go to the status bar - *Connecting
  to Studio FTP (ftp://files.example.org) and reading /photos - 3 s*,
  *Waiting for Studio FTP - 1 request ahead*, or after the item count,
  *updating: ...* - and the display's info line says *Loading folder...*
  rather than *0 items* until the first listing is in. After a change the
  folder is read again next, ahead of transfers still waiting, so each file
  of a batch upload appears as it lands; so does a folder opened during a
  batch, which no longer waits for the whole of it. The filer widget does the
  drawing (framework changelog: `filer-remote-loading-bar`).
- **The folder tree marks a drive's folder being read the same way.**
  Expanding a folder on a remote drive before its subfolders were known put a
  row reading *...* under it until they came; now there is no such row, and
  the folder's own row slides the same thin blue bar along its foot until
  they are in - also while a folder whose rows are shown is read again after
  a change. The tree view does the drawing (framework changelog:
  `treeview-loading-rows`).
- **An upload's last moment says *Finishing the upload...*.** Once every byte
  of an upload was sent, the status bar stood at *146 KB of 146 KB* for as
  long as the server took to take them in - on a slow line, many seconds -
  and a folder waiting behind it could show libcurl's own note, *We are
  completely uploaded and fine*, described as reading that folder. The count
  is now followed by *Finishing the upload...* (then the server's answer),
  libcurl's notes are put in plain words on the status bar (the connection
  log keeps them as they were), and a folder's wait says *Reading* only
  while the folder itself is being read.
- **A drop onto a remote folder is asked about at once, not after the
  upload in progress.** Before an upload replaces anything, the folder is
  listed afresh to see which names are taken - and that listing waited in
  the drive's one queue behind whatever was there, so a file dropped while a
  large upload was running was asked about only once that upload had ended,
  minutes later. The listing now goes ahead of everything queued, and while
  an upload or download is running it is fetched beside it on a connection
  of its own: the question appears in about a second, the transfer carrying
  on. A server that takes only one connection at a time refuses the second
  one; the listing then waits behind the transfer as before (the connection
  log says so), and the question comes when that ends. A file still on its
  way to the folder - uploading, or waiting its turn - counts as there: a
  listing read meanwhile cannot show it yet, so dropping a file of the same
  name again asks rather than replacing it later, unasked. A listing that
  the upload under way changed while it was read is read again.
- **An upload that was complete when the connection went is put in place,
  not thrown away.** An upload to an FTP or SFTP drive goes to a hidden part
  name and is renamed once the last byte is in; a connection that died in
  between left the whole file under the part name, and the next use of the
  drive deleted it as an unfinished upload. Now the error says *the upload
  is complete, but the server stopped answering before it could be renamed
  to "report.pdf" - it is given that name the next time this account
  reaches the server*, and that is what happens: the next request to the
  drive, in this run or a later one, renames it into place. If a file has
  that name by then, the upload replaces it when it finished within the
  hour - it was replacing that file - and is otherwise kept beside it as
  *report (2).pdf*, so a file written there since is never lost. Only a
  server that refuses the rename still has it removed. UltraCloud does this
  (framework changelog: `ftp-upload-cut-off-before-rename`).

#### 2026-10-20 *1.84.0*
- **A preview copy that was called off continues where it stopped.** A
  picture or a model being fetched from a drive for the preview pane gives way
  when you ask the drive for something else, when the selection moves on and
  when the window closes; until now it then started from the first byte the
  next time. What had arrived now stays in its `.part` file in the preview
  cache, and the next fetch asks only for the rest - after the request it gave
  way to, when you come back to the file, or in the next run. On an FTP drive
  that is a REST at the partial size, on a cloud drive an HTTP Range; a server
  that cannot continue sends the whole file. A copy that failed (not called
  off) is still thrown away. The preview cache's sweep - once a run, before
  the first copy is asked for - removed every partial copy; it now keeps
  those younger than a day, newest first, as long as together they stay
  under 256 MB, and removes the rest (`StaleRemotePreviewPartials`,
  `FilerRemoteCacheTest`), so a large partial copy nobody comes back for
  does not wait out the two weeks a finished copy is kept. Uses UltraCloud's
  new
  `SetThreadDownloadContinues` (framework changelog:
  `download-continues-partial-copy`).

#### 2026-10-20 *1.80.0*
- **A cloud drive's preview copy no longer holds the drive up.** What 1.75.0
  did for FTP drives now holds on Dropbox, OneDrive, Google Drive, Nextcloud
  and WebDAV too: a copy being downloaded for the preview pane is called off
  when you ask the drive for anything else (and fetched again after it), when
  the selection moves to another file, and when the window closes - also
  while the service makes it wait out a rate limit. The drive worker's abort
  check answers for the copy while it runs, and every transfer asks it, HTTP
  and FTP alike.
- **Turning the split view off retires its right-hand display.** It used to
  stay alive behind the hidden pane, its background work (thumbnails,
  previews, folder statistics, prefetch) running on, and the window waited
  for all of it when it closed. It now goes the way of a closed tab: told to
  stop, and destroyed once it has. Turning the split view on again makes a
  new display on the same folder, with the same Back / Forward history.

#### 2026-10-19 *1.78.0*
- **A Save dialog's file icon dropped on a folder here names that folder.**
  Dragging the Save dialog's file icon from another program, onto a folder
  of the listing, the listing's empty space or a folder row of the tree,
  now tells that dialog to save there. A drive's folders and the Pinned
  header are not offered.

#### 2026-10-19 *1.77.0*
- **Home button.** The navigation row has a Home button (a house) between
  Refresh and the split-view button. It opens the home folder of the host
  system - `HOME` on Linux and macOS, `USERPROFILE` on Windows - in the active
  folder display, from the History, Favorites and Computer views too.
- **A copy, move or delete says what it did on the status line.** When a copy or move
  ends - a paste, a drop onto a folder, Move to / Copy to - the status line
  says so for six seconds: `"report.pdf" moved to "alt"`, `3 files copied to
  "alt"`, `2 folders moved to "Archive"`, or `Copy cancelled - 2 of 5 items
  copied to "alt"` after a Cancel in the progress window. A delete says so
  the same way: `"report.pdf" moved to the Trash`, `3 files deleted`,
  `3 of 5 items moved to the Recycle Bin (2 left)`. Before, a short
  operation finished without a word: its refresh put the folder's item count
  straight back on the line. Opening another folder ends the note early.
  The progress window over a long copy or move is unchanged: it opens once the
  operation has run for the time set in *Settings > Handling > File
  operations* (2 seconds by default), the same window as Compress and Extract
  (framework changelog, pending entry `filer-transfer-finished`).

#### 2026-10-18 *1.76.0*
- **Quitting during an upload or a download asks first, and quits at once.**
  Closing UltraFiler while a remote drive was copying dropped every upload
  and download still waiting, without a word, and the one running kept the
  process alive with no window on screen until its last byte had gone - for
  a large file over a slow line, minutes. Now that close asks *An upload is still running — quit
  anyway?* (or *3 uploads are still running or waiting*, *A download is
  still running*), naming the file being copied, the drive and the ones
  waiting behind it. *Keep UltraFiler open* (the default, and what Return
  gives) leaves everything as it was; *Quit anyway* stops the running
  transfer where it is, drops the rest, and UltraFiler is gone within a
  second. With nothing to copy, closing asks nothing. The drive worker calls
  the transfer off through UltraNet's new per-thread abort check, and the
  question is asked only when the close would end the application
  (`UltraCanvasApplicationBase::ClosingEndsApplication`); both are in the
  framework changelog.
- **A download that fails part way leaves no half a file.** An FTP download
  writes straight into the file it was given, so one cut off - the
  connection lost, or UltraFiler quit during it - left the first part of the
  file in the folder under its full name. It is removed when the download
  fails; the name was a free one when the download was queued, so nothing
  else is touched.
- **An upload onto a name that is taken asks first.** Dropping or pasting
  a file into a folder on a drive that already held one of that name
  replaced it without a word. The folder is now listed afresh first - a
  file may have appeared there since it was opened - and each such file is
  asked about the way a paste on this computer is: *"report.pdf" already
  exists in "up" on Studio FTP*, the two sizes and dates, and *Keep both*
  (uploaded beside it as *report (2).pdf*), *Replace*, *Skip* or *Stop*,
  with *Apply to all remaining conflicts* when there are more. Settings >
  Handling's standing answer for name conflicts applies here too; a file
  never replaces a folder of its name, so that answer becomes Keep both.
- **An upload to an FTP or SFTP drive replaces a file only once it is
  complete, and one stopped part way is cleaned up.** An FTP upload writes
  straight into the file it names, so one that replaced a file destroyed
  the old version with its first byte, and one stopped part way (UltraFiler
  quit during it, or the connection broke) left the part on the server
  looking like the file. Uploads now go to a hidden part name beside the
  file (`.report.pdf.part`) and are renamed to their own name once the last
  byte is in; a server that will not rename onto an existing file (SFTP,
  some Windows servers) has the old one set aside as `.report.pdf.replaced`
  for that moment, and put back if the rename fails. What an upload that
  did not finish left - in this session or one UltraFiler did not get to
  end - is removed before the next request to that drive, and each step is
  in that request's connection-log session. The quit question says so for
  an upload to such a drive: *What was sent is removed from Studio FTP the
  next time you use it.* UltraCloud does all of this, for UltraMail's
  cloud links as well (framework changelog: `ftp-uploads-in-place`).

#### 2026-10-17 *1.75.0*
- **Closing a tab no longer waits for its folder display's workers.** A closed
  tab's display is told to stop its workers and destroyed once they have all
  ended, instead of on the spot, where its destructor waited for every one -
  a worker busy with a slow file froze the window ("Not responding") until it
  was done. Most noticeable with two tabs on the same FTP folder.
- **A preview copy no longer holds up a remote drive.** A file selected on
  an FTP drive is downloaded for the preview pane (up to 64 MB), and every
  other request to the drive - opening a folder, a refresh, a delete - waited
  behind it. The download is now called off when you ask the drive for
  anything else, and fetched again once that is done; called off for good
  when the selection moves to another file; and called off when the window
  closes, which no longer waits for it. The connection log shows it as called
  off, not as a failure.

#### 2026-10-15 *1.74.1*
- **The colour popup's picker is the framework's light picker.** Settings >
  Display > Treeview opens the colour picker with the framework's
  `ColorPickerStyle::Light()` (on the popup's own off-white) instead of a
  light style of UltraFiler's own: the same picker UltraPaint shows, with a
  deeper blue accent and lighter, cooler grey field outlines (framework
  changelog: `section-card-and-light-picker`).

#### 2026-10-14 *1.74.0*
- **Cloud drives have a connection log too.** The round network button in
  a folder display's bottom-left corner was only there on FTP / FTPS / SFTP
  drives; a cloud drive's log held one line per job, so a failed Dropbox or
  Google Drive listing said `HTTP 409` or `HTTP 403` and nothing else. The
  button is now there on every remote drive, and on a Dropbox, OneDrive,
  Google Drive, Nextcloud or WebDAV drive the message log lists what the
  drive did: each request (`Request:  POST https://api.dropboxapi.com/2/...`)
  and the service's answer with its status, its own reason for a refusal and
  how long it took (`Response: 409 Conflict - path/not_found (0.31 s)`); a
  renewed sign-in, or the service refusing the renewal (`invalid_grant`, the
  access was revoked); the pages of a long folder; and the service limiting
  requests, with how long it asks to wait. UltraCloud writes these lines
  (see the framework changelog); the drive worker puts them in the same log
  as an FTP drive's commands and replies.
  - The *Errors* report says *HTTP status 409* and *Last answer* for a cloud
    drive, not *last server reply*, and its likely cause is read from the
    HTTP status: an expired or revoked sign-in (401), a refusal (403), an
    item moved or deleted elsewhere (404), a name conflict (409), a locked
    file (412 / 423), a file too large (413), throttling (429, and Google
    Drive's 403 *userRateLimitExceeded*), the service having trouble
    (500 - 504), a full drive (507), or the service not reached at all. The
    same numbers are not read as FTP replies (an HTTP 425 is not a failed
    data connection). The diagnostics carry the request ID the service's
    support asks for.
  - A throttled request is reported as *Rate limited* rather than as a
    server error.
  - Nothing secret is logged: no access token, no password, no request or
    answer body, and no value of a URL parameter that carries a key.
  - `FilerConnectionLogTest` covers a cloud session's labels, its report, its
    hints and the status line's short form of a request.
- **A cloud service that limits requests is waited out.** When Dropbox,
  OneDrive, Google Drive, Nextcloud or a WebDAV server answers that it is
  limiting requests (429, a 503 that says when to come back, Google Drive's
  403 *userRateLimitExceeded*), the drive now waits as long as the service
  asks - or 1, 2 and 4 s when it does not say - and sends the request again,
  up to three times, instead of failing the folder at once. The status line
  and the connection log say what it is waiting for (*The service is
  limiting requests: it asks to wait 20 s - trying again in 20 s (try 2 of
  4)*). A wait longer than a minute is not sat out: the failure is reported
  with the time the service asked for. A folder read ahead is not waited
  for at all - nobody is looking at it, and reading ahead is what ran into
  the limit - and closing the window ends a wait at once. The waiting itself
  is UltraCloud's (`RateLimitPolicy`, see the framework changelog).
- **Adding a drive is in the connection log.** A sign-in from the *Add a
  cloud drive* or *Add an FTP / SFTP drive* dialog that failed left only the
  dialog's one-line message. Each attempt is now an *Add drive* session of
  the connection log, with its steps: for a cloud drive the browser sign-in
  (*Opening the sign-in page in the browser: https://www.dropbox.com/oauth2/
  authorize*, *Signed in*, or why it did not complete), then the requests
  that check the account; for an FTP drive every command and reply, as when
  browsing. A failed one counts as a failure on the log button. The *+
  Drive* menu has a *Connection log...* entry, so the log can be opened
  before there is a drive to open it from.
- **A cloud drive whose access token the service rejects signs in again by
  itself.** The access token was renewed only when it had expired by this
  computer's clock; one the service rejected anyway - revoked early, a clock
  that is off, or one that ran out while the drive waited on a service that
  limits requests - failed the folder with *sign-in rejected (HTTP 401)*. The
  token is now renewed from the drive's stored sign-in and the request made
  once more; only when the service refuses that too does the folder fail,
  with a hint to sign in again. The connection log says *The service
  rejected the access token - renewing it and trying again*.
- **Cancelling the add-drive dialog cancels the sign-in.** Pressing *Cancel*
  or closing the dialog while it waited for the browser sign-in left the
  sign-in waiting for up to five minutes - and when the user went on to
  sign in in the browser anyway, the drive was added after all, appearing
  only at the next start. The wait now ends at once and no drive is stored;
  the connection log's *Add drive* session ends with *The sign-in was
  cancelled* and does not count as a failure. Closing UltraFiler's window
  does the same for a sign-in still running, and waits up to two seconds
  for it to end. A sign-in that outlasts that - one stuck waiting on a
  server - no longer uses the drive list and the credential store after the
  window has freed them: the sign-in holds them until it ends
  (`CloudService` shared with the dialog, see the framework changelog).
- **Shorter requests on the status line.** While a cloud drive works, the
  status line showed each request's whole address, query and all. It now
  shows the method, the server and the end of the path - *Request: PROPFIND
  cloud.example.org/.../erika/Fotos Mai/* - with the folder or file name
  decoded; the connection log keeps the whole address.

#### 2026-10-14 *1.73.0*
- **One UltraFiler at a time.** Opening a folder while UltraFiler is already
  running opens it in a new tab of the running window - the tab strip's
  folders stay as they were; a tab that shows that folder already is
  switched to, and a file opens its folder - and brings the window forward
  (restored if minimised) instead of starting a second one; starting it
  without a folder brings the open window forward. Two starts at the same
  moment cannot both stay, and a copy that does not answer is reported with
  *"UltraFiler is already running"*. The *Delete as administrator* helper,
  which UltraFiler starts itself, still runs beside it. Framework:
  `UltraCanvasSingleInstance` (framework changelog: `instance-lock`).

#### 2026-10-13 *1.72.6*
- **The *+ Drive* menu opens at once.** Clicking *+ Drive* took several
  seconds before the menu with *FTP / SFTP server...*, *Cloud storage...* and
  *RAM disc...* appeared, on Windows and macOS: each click asked the system
  whether it can make RAM discs, which launches a shell (`where imdisk`,
  `command -v hdiutil`), and the same question was asked again when the
  toolbar was built at start-up and twice more when the *New RAM disc*
  dialog opened. The question is now put to the system once, on a worker
  thread right after the window is created, together with the list of RAM
  discs mounted now; the *+ Drive* button, its menu and the *RAM Discs*
  section of the folder tree are brought in line when the answer arrives,
  and every later question answers from it (framework changelog, pending
  entry `ramdisk-backing-probed-once`). Until the answer is in, the menu
  offers *RAM disc...* whenever the build has the facility; a click in that
  moment waits for the answer in the dialog, once, rather than the menu
  waiting for it every time. The sweep of *Extract and Run*'s leftover
  folders, which needs the list of discs too, rides on the same worker.
- **Listing RAM discs no longer waits on a network drive.** On Windows the
  *RAM Discs* section, refreshed on every mount and unmount, read the volume
  label of every drive letter to find ImDisk discs - a mapped network drive
  whose server is away, or an empty CD drive, held the window for as long as
  Windows took to give up. Only local fixed, removable and RAM drives from
  D: to Z: are read now; nothing else can hold an ImDisk disc (framework
  changelog, pending entry `ramdisk-backing-probed-once`).
- **The *New RAM disc* dialog reads the machine on a worker.** How much
  memory is free, which decides the sizes offered, and a name no disc uses
  yet were read on the UI thread when the dialog opened - a hardware
  information capture and a pass over the mounted discs. Both are read on a
  worker now and the dialog opens when they are in, with the busy pointer
  shown if that takes longer than a moment; a second click meanwhile does
  nothing rather than opening two dialogs.
- **Plugging a drive in or out no longer lists the drives on the UI thread.**
  Each mount or unmount, and *Refresh drives* in the tree's menu, listed the
  mounted volumes and the RAM discs while the window waited. The listing
  runs on a worker now and the tree's drive rows and the Computer page's
  drive cards are brought in line when it is in, one listing at a time;
  the Computer page itself shows from the last listing instead of making
  one of its own.

#### 2026-10-12 *1.72.5*
- **Icons no longer flicker in a maximised window.** With *Display > File
  icons = Host OS* and a folder of DLLs, a window large enough to show more
  files than the icon cache held never settled: every tile switched between
  the system's icon and the simple one, back and forth, for as long as the
  window was open, while a smaller window on the same folder was fine. The
  framework's icon cache evicted icons that were still on screen and then
  re-resolved them, and kept one copy of the library icon per file rather
  than per type (framework changelog, pending entry
  `filer-host-icons-thrash`).

#### 2026-10-12 *1.72.4*
- **The settings live in the shared UltraCanvas settings folder.** Every
  newer UltraCanvas application keeps its settings under
  `UltraCanvasSettingsFolder()` (`~/.config/UltraCanvas` on Linux,
  `%APPDATA%\UltraCanvas` on Windows, `~/Library/Application
  Support/UltraCanvas` on macOS); UltraFiler had a folder of its own beside
  it, built from a narrow `getenv("HOME")`. Its folder is
  `UltraCanvas/UltraFiler` now - `config.ini`, the history, favorites, folder
  views, folder icons and the remote drive list with it. The first run moves
  the old folder there, whole, so nothing is lost; where a move is not
  possible (another file system) it is copied and the old one left behind.

#### 2026-10-11 *1.72.3*
- **Menus follow the theme and stay clear of their buttons.** The context
  menu's line icons are painted in the entry's text colour - light on a dark
  menu, greyed with a disabled entry - while application icons in *Open
  with* keep their colours (framework changelog:
  `menu-anchors-symbolic-icons`). The New and Add drive menus open with the
  framework's `OpenMenuAnchored`: below their button, or above it when there
  is no room below.

#### 2026-10-11 *1.72.2*
- **`--help` and `--version` print again.** Both wrote to the framework's
  debug log, which a Release build keeps off, so `UltraFiler --help` printed
  nothing at all - on Linux and macOS as much as on Windows. They now write
  to stdout, and an unknown argument is reported on stderr. On Windows the
  text reaches the prompt as well: the framework attaches a GUI program to
  the prompt's console before `main()` now (framework changelog, pending
  entry `windows-gui-apps-print-help`).

#### 2026-10-10 *1.72.1*
- **Display > Tab style reaches every tab strip.** 1.71.0 dressed only the
  window's own strip; the three tabs of the History and Favorites views and
  the two of the Connection log window kept the rounded tabs whatever was
  chosen. All of them follow the setting now, at once when it changes, with
  the Modern capsule 24px tall in the 28px Connection log strip as in the
  30px window strip.

#### 2026-10-10 *1.72.0*
- **Split view: a layout of its own.**
  - **The navigation row's path bar is hidden** while the split view is on:
    each pane has a path bar of its own, and the one above only repeated
    whichever was active. It comes back with the single display.
  - **The preview pane sits under the right-hand pane's path bar**, beside
    that display, with a splitter of its own - it used to stand beside the
    pane headers as a third column from the top of the split.
  - **The two displays are equal halves.** They are put back to the same
    width when the split view opens, when the preview pane opens or closes,
    when the tree docks or leaves and when the window is resized; the
    splitter between them can still be dragged in between. With the preview
    up, the left-hand pane is as wide as the right-hand display beside it.
    Before, the preview took its width from the two displays in proportion,
    so a difference between them - left by docking the tree, or by a drag -
    stayed until the splitter was dragged back.
  - **A docked tree fits into its pane.** It used to widen its pane at the
    other display's expense; it now narrows to the room its pane leaves
    beside the display's minimum, and the other pane keeps its half.
  - **The tree buttons show plainly when the tree is docked.** Their pressed
    look was a pale blue barely different from the active pane's tinted
    header, and it turned grey while the pointer was still on the button
    after the click. It is a clear blue now, under the pointer too - so are
    the navigation row's toggles (split view, History, Favorites, Preview).
- **Split view: files dropped on a folder of the other pane go into that
  folder.** Dragged from one pane and released on a folder of the other,
  files were copied into the folder that pane showed instead - out of sight
  among its other files, without a question, so it looked as if nothing had
  happened. They now go into the folder under the pointer, and onto the
  pane's empty space into the folder it shows. While they are over the other
  pane it frames the folder they would land in, or the whole pane when that
  is its own folder. A drop across the split is a move, like a drop on a
  folder of the same pane: Ctrl copies, Shift moves, Settings > Handling >
  Drag & Drop sets what a plain drop does, and it asks first under Handling >
  File operations - moves ask by default, with Move, Copy and Cancel. A drop
  on the folder tree now shows the row it would land on while the files are
  still being dragged. Files dropped from another program onto a folder in a
  pane go into that folder too (still copied). Framework change - see
  `Docs/UltraCanvas/changelog.d/filer-drop-on-other-display.md`.
  If an earlier drop seemed to do nothing, look in the folder the target pane
  showed: the files were copied there.

#### 2026-10-10 *1.71.0*
- **Settings > Display > Tab style: Modern, Simple modern or Classic.** The
  window's tab strip can now draw its tabs as capsules floating in a
  blue-grey strip - the open tab white with a blue outline, the others
  plain text until the pointer is over them - which is *Modern* and the
  default from this release; as flat tabs with a blue line under the open
  one, *Simple modern*; or as the rounded tabs joined to the page that every
  release before this one drew, *Classic*. The choice shows at once on the
  open window and is kept in `display.tabs.style`. The tabs behave the same
  under all three: click to switch, the X or a middle click to close, drag
  to reorder, and the + at the end opens another tab. Built on the
  framework's new `TabStyle::Pill` and the `TabStyle::Modern` indicator
  colour (see the framework changelog).

#### 2026-10-10 *1.70.1*
- **Thumbnails follow a file's new content.** A picture edited and saved over
  (in an image editor, by a script, or by a camera upload overwriting it) kept
  its old thumbnail: the folder was rescanned when the save landed, but the
  thumbnail was made again from a copy of the picture still held in memory,
  and that old thumbnail was then kept on disk under the new file's date, so
  it came back on every later start too. The thumbnail is now made from the
  file as it is after the save, and a thumbnail is only kept on disk when the
  file did not change while it was being made. Thumbnails kept by earlier
  versions are made again once, so pictures already showing an old thumbnail
  are corrected on the first look. A picture caught while it was still being
  written, and so failed to show at first, gets its thumbnail once the write
  finishes, instead of keeping the type icon. The dimensions shown for a
  changed picture are its new ones. Framework changes - see
  `Docs/UltraCanvas/changelog.d/image-cache-freshness.md`.
- **The preview pane follows a file that changes while it is selected.** A
  picture, document or text file edited and saved by another program while
  UltraFiler shows it in the preview pane is shown again as it is now, a
  moment after the save - it used to keep the version it was opened with until
  something else was selected and it was selected again. A file that keeps
  changing (a log being written, a download in progress) is shown again at
  most every 2 seconds, and the last change is always shown. A video or sound
  is shown again only once its file has stopped changing for 2 seconds and it
  is not playing - reopening one starts it from the beginning, so a video that
  is still downloading is not restarted while it grows, and one being watched
  is left alone until it is paused or ends. Reopening shows the file from the
  top and at its fitted size, as selecting it does.

#### 2026-10-09 *1.70.0*
- **FTP drives log in once per burst, not once per folder.** Opening a
  folder on an FTP drive and reading its subfolders ahead used to connect
  and log in for every one of them - twice on a server without MLSD, such
  as vsftpd: once to be refused MLSD, once more for LIST. The connection log
  of opening `/` on a vsftpd server with four subfolders showed ten logins
  and 36 seconds. The drive worker now keeps the connection open between
  its jobs (UltraNet keeps it; see the framework changelog), and a server
  that refused MLSD is listed with LIST from then on, so the same five
  listings are one login and one MLSD. The connection log says *Using the
  open connection to ... - already logged in* where it used to show a new
  login. A delete, rename or new folder still logs in on a connection of its
  own, which is what keeps it acting on the entry that was chosen. The
  worker closes the connection once the drive has been quiet for 15 seconds
  (`kRemoteConnectionIdleClose`), while the server has only just answered:
  closing sends QUIT and waits for the reply, which a network that has gone
  away since never sends.
- **Folders remembered from the last run are no longer read ahead.** A
  folder's subfolders that `remote-listings.cache` still held were fetched
  again in the background every time their parent was opened, on every
  start, whether or not they were opened again. They are now shown from the
  cache and checked with the server when they are opened; only subfolders
  that are not cached at all are read ahead.
- **The connection log button moved into the folder display.** It was a
  clipboard icon at the right of the status bar, shown whenever any remote
  drive was configured - over local folders too. It is now a round button
  with the network symbol in the bottom-left corner of the folder display,
  shown only while that display is on an FTP / FTPS / SFTP drive; in the
  split view each display has its own. It sits above the display's info bar
  and hidden-items strip and follows them as they come and go
  (`UltraCanvasFilerWidget::GetBottomStripsHeight`, see the framework
  changelog). Failures not looked at yet turn it red and show as a count on
  its corner (`UltraCanvasBadge`). The error on the status line and the
  failure alert now point to it there.

#### 2026-10-09 *1.69.0*
- **Excel 97-2003 workbooks (`.xls`) show their contents.** A `.xls` file's
  thumbnail is now a small grid of its first sheet's cells, as `.xlsx` and
  `.ods` files already had, instead of the bare type icon, and selecting one
  opens it in the detail pane as a spreadsheet - with its sheets, values,
  formulas, merged cells and formatting. Excel 5.0/95 files work too, and so
  do the HTML tables, Excel 2003 XML files, renamed `.xlsx` files and text
  exports that other programs save with the `.xls` extension. `.xlsx` files
  now open in the detail pane as well: they had a thumbnail but no detail
  view. Framework changes - see
  `Docs/UltraCanvas/changelog.d/xls-workbook-reader.md`.

#### 2026-10-08 *1.68.1*
- **The folder tree follows the window's size.** The tree is kept to the
  room the file display leaves it (and the preview pane, while it is up) as
  the window is resized, not only when its rows change: making the window
  narrower narrows a tree that would otherwise squeeze the file display
  below its minimum width, and making it wider again gives the tree back the
  width it asked for - its fitted width under *Auto*, the set width under
  *Fixed width*. In 1.68.0 a tree held back by a narrow window stayed that
  narrow until a branch was next opened or closed. A divider dragged since
  the last fit keeps its width, as far as the window allows. Resizing measures
  nothing: the width the tree last asked for is simply placed again.

#### 2026-10-07 *1.68.0*
- **The folder tree fits its names.** The tree on the left is now as wide as
  the rows it shows, plus 10 px - the same as UltraMail's folder list - instead
  of starting at 280 px whatever was in it; a tree of a few short names is
  now narrower than that, so the divider goes down to 100 px (it stopped at
  170 px). It fits again whenever a branch is opened or closed, a drive, RAM
  disc or remote drive comes or goes, a folder appears or is removed, a pin
  is added, or the tree opens a branch to follow the folder display. It
  grows to 600 px at most, and never so wide that the file display (and the
  preview pane, while it is up) drops below its minimum width. In the split view the tree docked beside a display is fitted the
  same way, inside its pane. Dragging the divider still resizes the tree for
  the moment; the next fit puts it back.
- **Settings > Display > Treeview sets the width.** *Auto* is the fitted tree
  above and the default; *Fixed width* keeps the tree at the pixels set beside
  it (100 to 600, 280 to start with - typing a width chooses it), which is how
  every earlier release behaved. Saved as `tree.width.mode` / `tree.width` in
  `config.ini`; the page's *Restore defaults* (it used to be *Restore default
  colours*) puts the colours back and the width back to *Auto*. Measuring the
  rows is the framework's `UltraCanvasTreeView::GetRequiredWidth`, which
  UltraMail's folder list uses.

#### 2026-10-07 *1.67.1*
- **Windows: History and Favorites no longer forget a file with a Thai, CJK
  or emoji name.** Before listing an entry, the History and Favorites views
  check that its file is still on disk, and they handed the path to Windows
  as a plain string, which Windows reads in the ANSI code page. A name that
  code page cannot hold was "not found", so the entry was dropped - and
  written out of `history.txt` / `favorites.txt`, so it stayed gone: a file
  pinned to Favorites disappeared the first time the Favorites view was
  opened. The check now passes the path as UTF-8, like every other file call
  in UltraFiler. `FilerHistoryTest` records and pins such a file, and the
  Windows CI job runs it under code page 1252.
- **Windows: *Extras > Access > Read-only* works on a file with a Thai, CJK
  or emoji name.** It set the attribute through the same plain-string path,
  so on such a name it failed with "no such file" and left the file as it
  was. The Access window now passes the path as UTF-8 on every platform.

#### 2026-10-06 *1.67.0*
- **The host's file icons are the default.** *Settings > Display > File
  icons* now starts on **Host OS icons**, so a folder listing draws each type
  with the icon the rest of the desktop uses for it - the shell's on Windows,
  Finder's on macOS, the installed icon theme's on Linux and BSD - instead of
  UltraFiler's own folder shape and coloured sheet. **UltraFiler simple** is
  still one click away on the same page, or under *Display > File icons* in
  a file display's context menu. Nothing else about the choice changed: a
  file that shows a thumbnail of its own content keeps showing it, a program
  or shortcut keeps the icon it carries, and a type the system has no icon
  for keeps the simple one.

  Existing installations change too. Every save of 1.66.1 and earlier wrote
  `display.file.icons = simple` into the config file, whether or not anyone
  had chosen it, so the choice is now saved under
  `display.file.icons.style` and the old key is no longer read - otherwise
  every config written before today would have kept the simple icons for
  good. Someone who had picked the simple icons on purpose picks them again
  once. A system with no desktop to ask (WebAssembly, Android) draws the
  simple icons whatever the setting says, and the settings page now ticks
  that choice there rather than the greyed-out one.
- **The context menu has icons, and every tick is round.** Each entry of a
  file display's right-click menu - Open with, Copy, Cut, Paste, Delete,
  Delete Permanently, Duplicate, Rename, New, Compress, Extract, Print,
  Extras, Display, Settings - and of its *Display* submenu now has an icon,
  and *Display > Type* shows each layout with the same picture as the view
  selector in the toolbar. The labels line up behind the icons: the switches
  at the foot of *Display* (Icon-Menu, Folder previews, Info-Bar, Hidden
  files) used to start one column to the right of the submenus above them.
  A disabled entry's icon is greyed with its label.

  Every on/off entry in UltraFiler's menus - those switches, the
  *Thumbnails*, *Detail view* and *Dataset* lists, *Show in names*, the
  *Pin / Unpin* entries under *Extras* and in the folder tree's menu - is now
  drawn as a circle with its tick inside, like the round choice entries
  (*Sort*, *Type*, *File icons*) beside them, instead of a square box. Both
  are framework changes - see
  `Docs/UltraCanvas/changelog.d/menu-icons-round-checkboxes.md`.

#### 2026-10-06 *1.66.1*
- **Windows: Paste of a picture copied in another program writes a picture.**
  It wrote the clipboard's raw bitmap block as `Pasted image.bmp`, a file
  with no bitmap header that no viewer could open; it is now
  `Pasted image.png`. Copied files also go on the clipboard with the formats
  Explorer adds beside the file list, so a program that pastes files copied
  in Explorer pastes them from UltraFiler too. Both are framework changes -
  see `Docs/UltraCanvas/changelog.d/windows-clipboard-images.md`.

#### 2026-10-04 *1.66.0*
- **Every step of a remote-drive connection is on screen, and a failure can
  be read with its codes.** When an FTP connection failed, the status bar
  said "cannot list this folder" and nothing about where it stopped or what
  the server answered. Now:
  - While a drive is busy, the status bar shows the step its connection is
    at, as it happens - *Opening "pub" - Connecting to 203.0.113.7:21...*,
    *- Response: 230 Logged in*, *- Command: MLSD* - and the folder view's
    *Loading folder* notice names the same step with how long it has
    waited, so a stalled connection shows where it stalls. Uploads,
    downloads, deletes and renames show their steps until the bytes start
    moving.
  - A new **connection log** button sits at the right of the status bar
    once there is a remote drive. It counts in red the failures not looked
    at yet and opens the connection log window: an *Errors* tab with a
    Markdown report of each failed connection - the message, the error
    class with its UltraCloud code, libcurl's error number and the server's
    last reply, the likely cause (a firewall blocking the passive data
    connection, a refused password, an unknown host, a closed port, a 550,
    ...), the last steps and the diagnostics chain - and a *Message log*
    tab listing every step of every connection the way FileZilla does
    (`12:03:04  Response: 227 Entering Passive Mode (...)`), following the
    newest line. *Copy* takes the tab on show to the clipboard; passwords
    never appear (`PASS ********`). *Clear* empties it. The log is in memory
    only and keeps the last 200 connections; folders fetched ahead are
    logged too, marked as background work, and are not counted as errors.
  - A folder that could not be listed keeps its error on the status line
    ("Error: cannot list this folder: ... - every step and the error codes
    are in the connection log") instead of giving way to "0 items".
  - The *Remote drive* alert for a failed upload, delete or rename points at
    the connection log.
  - A server that goes quiet now fails after 30 seconds of inactivity, once,
    instead of being asked up to three times (or, for a data connection
    that opened and carried nothing, waited on indefinitely); a refused
    password is no longer sent three times; and an empty folder costs one
    request instead of three (framework changelog: UltraNet's FTP session
    log).
  - FTP and SFTP drives log every step; cloud drives log each job and its
    outcome.
- **Remote drives work on the very first start.** On a fresh profile
  UltraFiler's configuration folder does not exist until something is saved
  (a setting, the History), and the drive list - a database file in that
  folder - could not be created without it: the log said "remote drives
  unavailable: ... unable to open database file", the Remote Drives section
  stayed empty, and *+ Drive* answered "cannot open the drive list" until
  UltraFiler was restarted, because the failure was kept for the whole
  session. The folder is now created before the drive list is opened, and a
  failed open is tried again by the next *+ Drive* instead of being
  remembered.
- **When the credential vault cannot open, the message says why.** It said
  only "cannot open the credential vault in ..."; it now adds the reason -
  "this build has no encryption library (UltraCrypt was built without
  libsodium), so it cannot keep passwords", a folder that cannot be written,
  or a vault made with a master password (framework changelog:
  `DeviceKeyVault::GetLastUnlockStatus`). A profile folder named in Thai or
  Cyrillic now opens its vault on Windows too (same entry).
- **Settings, History, Favorites, folder icons and views, and the drive list
  are kept in a Windows profile named in any script.** UltraFiler took its
  configuration folder from the narrow `getenv("APPDATA")`, which answers in
  the ANSI code page: for a user name the code page cannot spell (Thai under
  code page 1252) the folder came back with '?' in it, nothing was saved and
  nothing read back, and the drive list and the vault - which read the
  folder as UTF-8 - could not open it even where the code page could spell
  it. The folder is read with the framework's `GetEnvUtf8` and every file in
  it opened as UTF-8 (framework changelog: `check_path_string` sees what a
  header declares, and `env-narrow`). So are the home folder the tree marks
  (`USERPROFILE`) and the System32 folder the *Open with* dialog starts in
  (`SystemRoot`).
- **A remote file named in any script can be previewed.** A preview is
  downloaded under a temporary name and then moved into the preview cache;
  that move handed the cache name to `fs::rename` as a plain string, which
  Windows reads in the ANSI code page, so for a file name outside it the
  preview failed with "cannot store the preview". It goes through
  `PathFromUtf8` now.

#### 2026-10-05 *1.65.3*
- **A RAM disc made on Windows can always be found and ejected again.** The
  name field took up to 64 characters, but on Windows a RAM disc's name has
  to fit its volume label: a longer name made a disc that was neither listed
  nor ejectable. The field now holds what the system can keep - 23
  characters on Windows, 64 elsewhere - and a name past that is refused with
  "At most 23 characters." rather than the letters-and-digits hint (framework
  changelog: a RAM disc's name fits its volume label).

#### 2026-10-05 *1.65.2*
- **Published by ULTRA OS Development GmbH.** The Windows file properties
  of `UltraFiler.exe` (Company and Copyright) and its application manifest
  (`Apps/UltraFiler/UltraFiler.{rc,manifest}`) now name the company's new name
  instead of Cloverleaf UG. See
  `Docs/UltraCanvas/changelog.d/company-name-ultra-os-development.md`.

#### 2026-10-04 *1.65.1*
- **Display > Sort is greyed out in the History and Favorites views.** Their
  lists keep their own order (most recently used first, pin order), so the
  right-click menu's Sort choices did nothing there; they are now shown
  greyed out and the submenu no longer opens - matching the toolbar's Sort
  dropdown, which these views already grey out. The Computer page's folder
  list gets the same. Built on two framework changes (framework changelog).

#### 2026-10-03 *1.65.0*
- **Favorites carry a heart in every folder.** A file, folder or app added
  to the Favorites view (*Pin > To Favorites*) now shows the Favorites
  button's red heart at the far left of its row or tile, vertically centred,
  wherever it is listed - the folder tabs, the folder preview pane and the
  History view - so a favorite can be told apart without opening the
  Favorites view. A folder pinned only into the folder tree's *Pinned*
  section is not marked. Unpinning, or *Clear Favorites* in the settings,
  takes the heart away at once. Built on the Filer widget's new favorite
  mark (framework changelog).
- **The toolbar describes the History and Favorites views, not the folder
  behind them.** Those lists keep an order of their own - History most
  recently used first, Favorites in the order things were pinned, the
  Computer page Home first - yet the Sort dropdown and the direction button
  kept showing (and changing) the hidden folder tab's sort, and the View
  dropdown showed the tab's layout and switched the tab instead of the page
  on screen. While one of these views is up, Sort now reads "Last used",
  "Order pinned" or "Home first" and is greyed out together with the
  direction button, whose arrow shows the fixed direction; View shows and
  changes the layout of the page on screen, following its Files / Folders /
  Apps tabs. Leaving the view puts the folder tab's own view and sort back.
- **Xara and other vector thumbnails in the History and Favorites views
  are drawn again.** They showed a speck at the top of the tile while the
  same file looked right in a folder: the thumbnail on disk had been drawn
  by an older build whose vector previews were scaled twice, and the cache
  kept serving it at the sizes it was made for - the History view's among
  them. Thumbnails from older builds are now redrawn once (framework
  changelog: the thumbnail disk cache records the renderer that drew each
  entry).

#### 2026-10-02 *1.64.1*
- **Pinning folders and sharing files work for names outside the Windows
  code page.** Both handed each selected path, a UTF-8 string, straight to
  `fs::is_directory` / `fs::is_regular_file`, which on Windows reads it in
  the ANSI code page, so a folder or file named in Thai, Cyrillic or with an
  emoji was treated as missing and left out. Found by the extended path
  check (framework changelog), which also fixed the same pattern in the Filer
  widget's copy, extract and rename-on-collision paths.

#### 2026-10-01 *1.64.0*
- **Thumbnail tiles that show no picture keep one size.** In a folder whose
  pictures could not be turned into thumbnails, the type icons were drawn
  smaller in some rows than in others, and pressing *Everything on* /
  *Everything off* under *Settings > Display > Thumbnails* changed which rows
  - the row had been shortened for a picture that never came. Such a tile
  now keeps the full height.
- **Settings > Extras > Cache says which thumbnails are missing.** A new line
  counts the thumbnails of the display in front that are waiting, being made,
  and could not be made, so a folder that stays on type icons can be told
  apart: still working, stuck, or files that would not decode (the log then
  names each file). When one job has been running for 10 s or more, the line
  also names that file and how long it has run.
- **Thumbnails no longer stop for good behind one stuck file.** A file that
  never finished - typically a video in a OneDrive folder that is downloaded
  before its first frame can be read - held a background worker forever, and
  once all of them were held, no folder got a thumbnail again until UltraFiler
  was restarted. After 20 s another worker takes over the rest.
- **The Cache page reads plainly.** "In memory, previews: nothing of 96 MB"
  now reads "empty (room for 96 MB)", and a filled cache "120 thumbnails,
  3.1 MB (room for 96 MB)".
- **Folder sizes and image files with Thai, CJK or other non-ASCII names**
  are read correctly on Windows. (Framework side:
  `Docs/UltraCanvas/changelog.d/filer-failed-thumbnail-row-height.md`.)
#### 2026-10-01 *1.63.0*
- **The export window chooses whether sizes and dates are shown.** Two
  checkboxes along its bottom, **File size** and **Date**, add or drop the
  size and modification date in all three exports - the listing's and the
  CSV's columns, and the brackets behind a name in the tree
  (`notes.txt  (1.2 KB, 2026-09-30 18:03)`). A change shows at once: the
  text is written again from what was already read, without walking the
  folder a second time. The tree starts with sizes only, the listing and the
  CSV with both.
- **The CSV export can mark paths as text.** Its window has a third
  checkbox, **Add text marker**: ticked, every path starts with a `'`, which
  a spreadsheet reads as "this is text" and shows the path as written.
#### 2026-10-01 *1.62.1*
- **Deleting the folder UltraFiler runs from no longer crashes it, and a
  file another program holds is no longer mistaken for a permissions
  problem.** Deleting the unpacked download the running UltraFiler had been
  started from asked *administrator permission needed* for `Resources` and
  `lib`, deleted the rest, and crashed. Now a delete that would take the
  running UltraFiler apart is refused up front (*Cannot delete: UltraFiler is
  running from here*); a folder's delete that stops at a file names that
  file (`"libvips-42.dll" in "lib" …`) with a *Stopped at:* line; a file a
  program holds gets *Delete: a file in the folder is in use* naming the
  program, with Skip / Try again and no administrator button; and a
  read-only file inside a folder is lifted and removed instead of stopping
  the delete. Framework-side, see the UltraCanvas changelog entry on the
  Filer delete queue, the dialog auto-width and the Windows crash dumps.
- **The operation dialogs use UltraFiler's font size.** Delete, copy, conflict,
  problem and summary dialogs had the dialog's default 12 over a window at 9;
  their message, buttons, details, note, *Apply to all* checkbox and entry
  list now follow the display's sizes.
- **No dialog button is pushed out of the window any more.** The *Delete:
  administrator permission needed* dialog's row - an *Apply to all* checkbox
  and four labelled buttons - was wider than the window and lost its *Stop*
  button off the right edge; a dialog now widens to its footer row.
- **A crash writes a dump.** `%LOCALAPPDATA%\UltraCanvas\CrashDumps\UltraFiler-<date>-<time>-<pid>.dmp`,
  named in the crash message box; attach it to the bug report.
#### 2026-09-30 *1.62.0*
- **The last four questions join the new dialog.** Renaming onto a name that
  is taken shows both entries side by side and asks *Replace* (red) /
  *Cancel*; an executable script's *Run* / *Open* / *Cancel* names the file;
  an archive that was extracted only in part, and what an administrator delete
  could not remove, end on the summary with the reason beside each entry.
  **Eject RAM disc** asks the same way, *Eject* red and *Cancel* beside it,
  instead of a Yes / No box. (Framework side: `Docs/UltraCanvas/CHANGELOG.md`
  0.9.106.)
#### 2026-09-30 *1.61.1*
- **A dropped copy's question shows the file's size.** The confirmation a
  Ctrl-drop (or a drop from another program) opens - *Copy* coloured, *Move*
  beside it - names the size of a single file under *From* and *Into*, as the
  move question already did for several entries.
#### 2026-09-30 *1.61.0*
- **A folder tree can be exported as CSV.** *Extras > Export > Folder tree
  as CSV* lists the folder and everything below it as a table - name, path,
  type, size in bytes and modification date and time, one row per entry -
  in the export window, and **Save…** writes it as a `.csv` file that
  spreadsheets open directly (`;`-separated, so German Excel reads the
  columns on a double-click; UTF-8 with a byte order mark, CRLF rows,
  RFC 4180 quoting).
- **The folder tree export shows file sizes.** In *Extras > Export > Folder
  tree content* every file line now ends with the file's size
  (`notes.txt  (1.2 KB)`), and the closing line adds the files' total size
  to the folder and file counts.
#### 2026-09-30 *1.60.0*
- **The copy, move and delete questions are one dialog, and the answer is the
  button.** The *File already exists*, *Cannot copy*, *Confirm delete* and
  *write-protected* dialogs each had their own layout and asked with toggle
  switches and a *Continue* button. Every question is now the same window: what
  is asked, the facts under it (from, into, reason, how much), the entries with
  their icons, and the answers as buttons - the safe one coloured and taken by
  Return, a destructive one red, *Stop* by Escape - with an *Apply to all …*
  checkbox beside them that says how many are left.
  - **A taken name shows both files side by side**, with size, date and which
    is newer, and says what *Keep both* will call the pasted one.
  - **A folder pasted over a folder is merged**, the way every other file
    manager does it: its entries go into the folder that is there, each asked
    about in turn when its own name is taken. *Replace*, which deletes the
    existing folder first, is still there - red, and saying what it deletes.
    (Before, *Replace the existing folder* was the only answer besides Keep
    both and Skip, and it wiped the existing folder.)
  - **A dropped move offers Copy beside Move**, and a dropped copy Move beside
    Copy, the requested one coloured; a Cut + Paste move asks the same
    question as a dropped move.
  - **Delete asks with two buttons**, *Move to the Recycle Bin* and *Delete
    permanently*, instead of two radios and one *Delete*; Del makes the first
    the default, Shift+Del the second. The list of what is about to go shows up
    to 200 items (ten at a time) instead of 40.
  - **A summary at the end** when something was skipped: how many were done,
    the skipped items with the reason beside each, and a button that tries
    just those again.
- **Settings > Handling > File operations** holds the standing answers:
  *Ask before* moving files (drag & drop or Cut and Paste), copying files by
  drag & drop, moving files to the Recycle Bin (off, Del goes there unasked; a
  permanent delete always asks); *When a name is already taken* (Ask / Keep
  both / Replace / Skip); *When a folder is pasted over a folder* (Merge / Ask);
  *When a file cannot be copied, moved or deleted* (Ask each time / Skip it and
  report at the end); and the progress window's delay (0 to 10 seconds, the
  busy pointer until then). The drop confirmation moved here from *Drag & Drop*
  as the first two checkboxes; its setting is unchanged. (Framework side:
  `Docs/UltraCanvas/CHANGELOG.md` 0.9.103.)
#### 2026-09-29 *1.59.0*
- **A folder can be exported as text.** *Extras > Export* in the file
  context menu has two new entries. *Folder content* lists what the selected
  folder (or the shown one, while nothing is selected) holds - name, size and
  modification date in aligned columns, with a count and total at the end.
  *Folder tree content* draws the folder and everything below it with line
  characters, the way the `tree` command does (`├──`, `└──`, `│`). Either
  opens in a text window with a **Save…** button that writes it to a `.txt`
  file. The walk runs in the background and closing the window stops it;
  links are shown with their target but never entered, hidden entries follow
  the display's *Show hidden files*, and a tree stops after 200 000 entries.
#### 2026-09-29 *1.58.0*
- **The switch for a shared extension names both of its languages.** Under
  *Settings > Display > Thumbnails > Text*, `cls` now reads "VBA / LaTeX", `m`
  "MATLAB / Objective-C" and `pl` "Perl / Prolog", instead of only one
  of the two languages.
- **`.pl` files are named Perl or Prolog by what they hold.** Both languages
  use `.pl`, and which one a file was called was left to chance. The Type
  column now reads the file's first lines: a `#` line, `use`, `my` or POD is
  "Perl Text"; a `%` comment or a `:-` rule is "Prolog Text". A file that
  gives no clue is Perl.
#### 2026-09-28 *1.57.0*
- **Programs inside archives run.** A double-click on a program inside a zip
  (or any archive UltraFiler opens) used to do nothing: its path is virtual,
  and Windows cannot start a program from inside a zip any more than
  Explorer can. Now UltraFiler unpacks the archive into a temporary run
  folder - on a RAM disc when one with room is mounted - and starts the
  program there with the files that came with it beside it; *Extract and
  Run* in the entry's context menu does the same. The folder is deleted once
  the program and everything it started have ended (a setup that hands over
  to a second stage counts as running until that is done too), and a folder
  left behind because UltraFiler closed first is removed at the next start.
  On Windows this covers `.exe`, `.com`, `.bat`, `.cmd` and `.msi`, a
  program that needs administrator rights shows the UAC prompt, and a
  downloaded archive's "from the internet" mark is carried over so
  SmartScreen still checks the program; on Linux and macOS it covers
  entries the archive marks executable, and AppImages. See the framework
  changelog for the details.

#### 2026-09-27 *1.56.1*
- **No more "Illegal byte sequence" crash on Windows.** Opening a folder that
  holds a file or folder whose name has characters outside the Windows
  system code page (for example an emoji, a Chinese name or an accented
  letter on a Thai Windows 10) quit UltraFiler with *Unhandled exception:
  filesystem error: in __wide_to_char: Illegal byte sequence*. Names are now
  converted to and from UTF-8 without going through the code page, in the
  folder listing and in every file operation, the tree, the breadcrumb,
  search, history and the remote drives. See the framework changelog entry
  for the details.

#### 2026-09-27 *1.56.0*
- **RAM discs.** *+ Drive* has a third choice, *RAM disc...*: a second
  dialog asks for the disc's name and size, offering only sizes that fit in
  the memory free right now, and the new disc opens in the folder view and
  appears under a new **RAM Discs** section of the tree. It is VirtualFS's
  RAM disc, so it is a real path every program can use: a directory on the
  `/dev/shm` tmpfs on Linux, an `hdiutil ram://` volume on macOS, an ImDisk
  drive on Windows - or, on Windows without ImDisk, a folder in `%TEMP%`
  that is wiped on eject, which the dialog warns about and the tree row
  marks *on disk*. A disc stays until it is ejected with *Eject RAM disc* in
  its row's context menu (asked first, since everything on it is lost), and
  one left by an earlier run shows up again at start-up. On Linux the size
  is checked against free memory but not reserved or enforced - all discs
  share `/dev/shm`, and the dialog says so.
- **+ Drive works without UltraCloud.** The button used to be disabled in a
  build without UltraCloud; it now stays usable when RAM discs are
  available, with the FTP and cloud choices shown disabled.
#### 2026-09-27 *1.55.0*
- **FTP drives prefetch subfolders and remember them.** Opening a folder on
  an FTP / SFTP drive now also lists its first 24 visible subfolders in the
  background. These requests wait behind anything the user asks for and stay
  out of the status line, so opening one of those subfolders is usually
  instant instead of a fresh login. A prefetch that fails is dropped, and the
  folder is asked for again when it is opened. When the window closes, the
  drive listings (the 512 most recently used folders; names, sizes and dates
  only) are saved to `remote-listings.cache` in the config directory. On the
  next start a remembered folder shows at once and is checked with the
  server in the background. Only FTP drives do this; the metered cloud
  providers do not. The rules and the file format are in
  `UltraFilerRemoteCache.h` and are tested by `FilerRemoteCacheTest`.
- **Preview pictures, vector drawings and 3D models on FTP and cloud drives.**
  Selecting such a file on a remote drive while the preview is on now
  downloads it into a preview cache (`remote-previews` under UltraCanvas's
  per-user cache folder) and shows the copy. The download goes ahead of
  anything already queued; the status line shows its progress. If the
  selection moves on before a download starts, that download is dropped.
  Copies are kept, and one that hasn't been looked at for two weeks is
  deleted. Looking at the same file again, in this session or a later one,
  costs no transfer. A file that changed on the server is fetched again,
  because the copy is keyed by path, size and date. Files over 64 MB are not
  fetched just for a preview, and the status line says so; so does a failed
  download, and *Refresh* retries it. Other file kinds on a drive (video,
  audio, documents, text) are not previewed: double-clicking one opens it
  instead of showing an empty pane.
- **Renaming, deleting and creating folders on FTP drives works again** in
  subfolders and for names with spaces or accents. The fix is in UltraNet;
  see the framework changelog entry *FTP rename, delete and new folder work
  in subfolders*. SFTP drives can now rename, delete and create folders at
  all.
- **FTP drives show their protocol in the folder tree.** An FTP-family
  drive's row now starts with how it connects: `FTP: Backup NAS`,
  `FTPS: …`, `FTPES: …` or `SFTP: …`. The label comes from the server
  address's scheme, so servers that look alike by name are easy to tell
  apart, including whether the password travels unencrypted (plain FTP).
  A name that already starts with the label is not labelled twice. Cloud
  drives keep their names.

#### 2026-09-25 *1.54.0*
- **R, Scala, MATLAB and VBA files show their text too.** Their languages
  were written into the syntax highlighter but switched off, so `.r`,
  `.rmd`, `.scala`, `.sc`, `.sbt`, `.m`, `.vba`, `.cls` and `.frm` files
  still drew the blank sheet. The highlighter now has them switched on,
  so each of them shows its miniature page, gets a switch under Text, and
  is named after its language ("MATLAB Text"). `.bas` stays BASIC.
- **`.cls` and `.m` files are named after what they are.** Both extensions
  belong to two languages: `.cls` to VBA and LaTeX, `.m` to MATLAB and
  Objective-C. The Type column now reads the first lines of such a file and
  says "LaTeX Text" or "Objective-C Text" where that is what it holds, and
  the detail view no longer colours a LaTeX class as VBA code.
#### 2026-09-25 *1.53.0*
- **Find text: Match case and file patterns.** *Extras > Find text* opens a
  dialog of its own instead of the one-line prompt: besides the text it asks
  **In files named** - patterns such as `*.cpp; *.h` (`*`, `?`; separated by
  `;`, `,` or blanks; empty for every file), checked before a file is opened,
  so a narrowed search reads only the files it names - and **Match case**,
  which compares the text byte for byte. The dialog opens with the previous
  search's entries, and the status line names the patterns and the case
  option along with the text.

#### 2026-09-24 *1.52.0*
- **Every source-text type shows its miniature page, and has its own switch.**
  Swift, SQL, Rust, Ruby, PHP, Lua, Kotlin, Java, Go, C#, CSS, Pascal and the
  assembler files (asm, arm, 68k, ...) drew a blank sheet on their thumbnail
  tile, while cpp, py, js and yaml showed the first lines of their text. The
  file display only knew 19 text types. It now takes every extension the
  syntax highlighter knows, so all of them show their text. **Settings >
  Display > Thumbnails > Text** lists each one as a checkbox, so single types
  can be switched back to the plain icon.
  - **The Thumbnails and Detail view settings pages could not be scrolled.**
    Since containers stopped scrolling unless asked (framework 0.9.x, the same
    day as 1.45.0), those two pages were cut off at the window's foot with no
    scrollbar and no wheel scrolling. Every kind below Vector graphics - 3D,
    PDF, Text, Docs, Spreadsheets, Videos, Audio, Fonts - could not be reached.
    The pages opt in to scrolling again.
#### 2026-09-24 *1.51.0*
- **Delete moves to the Trash now, and asks which it should be.** The delete
  confirmation offers **Move to the Trash** and **Delete permanently** as two
  radio buttons; Del opens it on the trash, Shift+Del on the permanent delete,
  as in Explorer. (The framework side - the trash itself and the dialog - is
  in the UltraCanvas changelog.)
  - The toolbar's delete button asked "Delete X?" in a box of its own and then
    the widget asked again. It now opens the widget's confirmation directly.
  - The folder tree's **Delete** used its own "Delete X and everything in it?"
    box and always deleted for good; it now opens the same confirmation, with
    the trash choice and the preview of what the folder holds.
- **An open Settings window follows the file display's context menu.** The
  menu's *Display > Thumbnails*, *Detail view*, *File extensions*, *File
  icons* and *Folder previews* write straight into the settings, but the
  Settings pages read them only once, when the window was built. A
  Settings window left open kept showing, for example, *Bitmaps* ticked on
  the Detail view page after a click in the menu had switched the detail
  pane off for every JPG and PNG (`display.detailview.kinds.off = bitmaps`
  in config.ini). The window now re-reads those settings whenever the menu
  changes one: the kind and format ticks of both pages, the extension and
  badge choices, the file-icon choice and the folder-previews box.
- **Scan sub folder found nothing inside hidden folders, and did not say
  so.** Searching "UltraFiler" from `C:\Users\<name>` came back with "No
  entries", although `AppData\Roaming\UltraFiler` is right there: `AppData`
  is a hidden folder, and the walk skipped every hidden entry and never went
  into it. (The same happens under `.config` on Linux.) The search matches
  folders as well as files; it was the hidden folder on the way that hid the
  result.
  - The search now follows the display's **Show hidden files** setting
    (Settings > Display > Files, or the context menu's *Display > Hidden
    files*): with hidden files shown, hidden folders are searched and hidden
    matches listed.
  - With them hidden, the walk still leaves them out, as Explorer does, but
    says so. The status line ends with *1 hidden folder was not searched
    (AppData)*. When nothing was found, the middle of the display says the
    same and where to turn hidden files on, instead of a bare "No entries". A
    search with no match and nothing left out says *No match for "X" in N
    folders.*
- **An archive extracted only in part says which entries it skipped.**
  Extraction now refuses entries that would land outside the destination
  folder (see the UltraCanvas changelog). The status line used to say only
  "Extraction failed for X", even though everything else had been unpacked.
  An **Extraction Incomplete** dialog now lists every skipped entry and why.
#### 2026-09-24 *1.50.0*
- **Files can be taken off a drive now, and the status line counts them down.**
  1.49.0 gave every job on a drive a line in the status strip and a progress
  bar, and FTP learned to report its bytes in both directions - but only one
  direction existed. There was no way to fetch a file off a drive at all, so
  the download half of that reporting had nothing to describe. Dragging
  entries from a drive onto a local folder now copies them down, and says so
  the same way an upload does: `Downloading "clip.mp4" - 3.2 MB of 8.0 MB`,
  with the bar in the status strip following the bytes and sliding when the
  server did not say how big the file is.
  - **Two places take the drop**: a local folder row in the tree, and the
    folder a display is showing. Both used to hand the dragged
    `ultracloud://` path to the local move machinery, which asked
    `std::filesystem` about a path no disk has and did nothing; a drop that
    carries entries from a drive and files from this computer at once is now
    split, and each half goes its own way.
  - **A download never overwrites.** The name is settled before the request
    goes out, using the same rule the display's "Keep both" paste uses, so a
    file already in that folder is left alone and the copy lands beside it as
    "name (2)".
  - **A folder is refused, not half-fetched.** A tree is not one transfer, the
    same way it is not one upload; the entry's own listing is still cached, so
    saying so costs a lookup rather than a request.
  - Each file is one queued job, so a drop of five reports `(4 more queued)`
    and the folder they land in is refreshed once each has arrived.

#### 2026-09-23 *1.49.0*
- **The status line says what a drive is doing, and a transfer gets a bar.**
  1.46.0 gave the folder area its own message while a listing is on its way.
  This is the other half: the status strip, and the jobs that are not
  listings. A drive is the one place in this file manager where the answer to
  "why is nothing happening?" is "a server is thinking about it", and an
  upload, a delete or a rename still said nothing at all - and nothing
  anywhere said how far a transfer had got. Every job the drives run now
  reports itself as it starts -
  `Opening "Videos" - receiving folder data...`, `Uploading "clip.mp4" - 3.2 MB
  of 8.0 MB`, `Deleting ... on the drive` - with what is still queued behind it
  (`(2 more queued)`), so a drop of five files does not read as one.
  - **The status strip is a row now**, the line of text on the left and the
    framework's progress bar - `UltraCanvasGaugeDiagramElement` in
    `GaugeMode::LinearBar` - on the right. The bar is there only while a file
    is actually moving: a listing is one round trip with nothing to count, and
    an empty bar sitting in the status line at all times is furniture rather
    than information.
  - **A server that does not say how big the file is** gets "3.2 MB sent" in
    the words and the gauge's indeterminate slide in the bar: there is no
    progress to draw, but the transfer is running and the bar says so. The
    slide is the gauge's own timer, so it keeps moving between the byte
    reports rather than freezing whenever a chunk is in flight.
  - **The report is said before the job runs, not after.** The whole point is
    to fill the wait, and a report that arrives with the answer fills nothing.
    Bytes are thinned to one report every 80 ms on the way to the UI thread -
    libcurl counts bytes, not milestones - with the first and last of each job
    forced through.
  - It is said whatever the window is showing: the History view, the Computer
    page, another tab. What a server is doing is the one thing in this window
    the user cannot see for themselves.
  - The drives share the process-wide UltraNet transfer callbacks while a
    transfer runs and put the previous ones back afterwards. An upload is no
    reason to deafen the rest of the application.

#### 2026-09-23 *1.48.0*
- **An FTP drive's folders appear under it in the tree.** A remote drive was a
  leaf: it had no expand button, and opening it listed its folders on the right
  while its row in the tree stayed empty. The tree deliberately refused to go
  further, because a remote folder's children have to be fetched from a server
  and the tree cannot wait on one while it paints.
  - **It no longer has to wait.** The drives already keep a listing cache whose
    misses are filled by a worker (that is how the folder display shows a
    server without blocking), so the tree reads the same cache: a hit fills the
    row now, a miss only queues the fetch, and the arriving listing - the very
    one that refreshes the display - fills the row when it lands. Opening a
    drive is therefore enough to make its folders appear beneath it, and
    expanding the row without opening it works too.
  - **Folders inside a drive expand in turn**, down as far as the server goes,
    each one fetched only when it is asked for.
  - **The expand button is offered rather than probed for.** Asking whether a
    remote folder has subfolders means listing it, which would be one round
    trip per row before the user has asked to see any of them; the button is
    there from the start and withdrawn again when the listing turns out to
    hold no folders.
  - **The rows follow the drive.** A folder created, renamed or deleted on it
    updates them, a folder that is gone from the server leaves the tree with
    its subtree, a drive that is removed takes its rows with it, and the tree
    follows the display into a remote subfolder once the row to select exists.
  - **A remote path never reaches the local reconcile.** `RefreshTreeFolder`
    answers `is_directory` for the folder it is given; for a path on a server
    that is "no", and the row - with everything under it - would have been
    dropped from the tree the moment anything changed inside it.

#### 2026-09-23 *1.47.0*
- **Drop files onto a remote folder in the display to upload them, too.**
  1.46.0 let a drop on the drive's tree row upload; now a drop onto the
  folder shown in a display does the same - from another program, or from
  the other display of the split view. The status bar says how many files
  are on their way to which drive and folder, and what was left out and why
  (a folder, a remote entry). Moving or copying between two places on the
  same drive is still not offered, and says so. Needs the framework change
  that adds the widget's `remoteUpload` hook.

#### 2026-09-23 *1.46.0*
- **A remote folder being fetched shows progress, not "Folder is empty!".**
  Opening a folder on an FTP, SFTP or cloud drive now shows a turning progress
  ring with "Loading folder" and a line about what is going on: "Waiting for
  Backup NAS - 2 requests ahead" while the fetch is queued behind other
  requests, then "Connecting to Backup NAS (ftp://nas.local) and reading
  /photos", with a seconds count once the server keeps it waiting. The line
  updates as the fetch moves along; the listing replaces it when it lands.
  A folder the server refused shows the reason (a rejected login, an
  unreachable host) in the folder area instead of an empty folder. Needs
  framework 0.9.41 (the widget's `remoteListingStatus` hook).
- **Split view: the docked tree's width moves with the tree.** Docking the
  folder tree into a pane widens that pane by the tree's width at the other
  display's expense, and undocking it (or docking it on the other side) gives
  that width back - the display beside the tree used to stay squeezed after
  the tree had gone. The "Folder tree" tooltip no longer lingers over the
  docked tree after the click (framework 0.9.41).
- **Drop files onto a remote drive's row in the folder tree to upload them.**
  The row takes local files the way a folder row takes a move, when the
  drive can take uploads (an FTP drive can; so can a Nextcloud or Dropbox
  drive, which cannot otherwise be changed from here). Each file goes up as
  its own request under its own name, the status bar says how many are on
  their way, and the folder re-lists from the server as they land; a
  refusal comes back as the server's own message. Folders are not uploaded
  (a tree is not one transfer) and remote entries have no local file to
  send: both are counted in the status bar with the reason.
- **Dot-entries on a remote drive are hidden like local ones.** A `.git`
  folder or `.htaccess` on a server was listed on every display while the
  same name on a disk was hidden; the listing now marks them hidden, so
  Display > Hidden files and the display's own toggle govern both alike.

#### 2026-09-22 *1.45.0*
- **Extras > Find text: search inside files.** A new first item in the file
  context menu's *Extras* submenu asks for a text and lists every file in the
  shown folder and its sub folders that contains it. It runs on the
  background walk behind *Scan sub folder*: matches land in the same result
  display (with *Open path* on each entry) while it searches, the status bar
  counts files found and files read, and the search field's *Stop* button
  ends it. The comparison ignores the case of ASCII letters; binary files,
  files over 64 MB, hidden entries and links are skipped. Local folders only.
- **Case-insensitive name comparisons no longer rely on undefined behaviour.**
  The sub-folder name search, the folder tree's sort and the folder-icon keys
  (Windows) lowercased with `::tolower` on plain `char`, which is undefined
  for the bytes of a non-ASCII (UTF-8) name. They now go through
  `unsigned char`; what matches and how folders sort is unchanged.

#### 2026-09-22 *1.44.1*
- **Remote-drive credentials are actually saved now.** UltraFiler handed its
  drive passwords and tokens to UltraCloud's `VaultSecretStore` but never
  opened a vault for it to write into, so every store was refused and a drive
  had to be signed in to again on each start. UltraFiler now has a vault of
  its own — `ultrafiler.vault` and `device.key` under the configuration
  directory, the framework's `UltraVault::DeviceKeyVault` (0.9.23), unlocked
  without a prompt — and the secret store writes into it under UltraCloud's
  `cloud.<accountId>.*` keys. Credentials a build without UltraVault kept in
  `remote-drive-secrets/` are carried into the vault on the first start and
  the files removed. When the vault cannot be opened the remote-drive list
  says so instead of silently forgetting every sign-in.

#### 2026-09-19 *1.44.0*
- **Split view: two folder displays side by side.** A split-screen button in
  the navigation row, left of the clock, replaces the folder tree and the one
  folder display with two displays next to each other: the active tab's on
  the left, a second display of its own on the right - one that is in no
  tab, has its own Back / Forward history, and opens on the folder it last
  showed. A draggable splitter sits between them, and the preview pane, when
  it opens, takes its width from the right-hand display.

  Each pane has a header row: a **folder-tree button** and the pane's own
  breadcrumb, which navigates that pane. The tree button docks the folder
  tree down the left of that display, under its header, and takes it away
  again (so does Esc). There is one tree, so pressing the other pane's button
  moves it over; a docked tree follows and navigates the display it sits
  beside.

  The display clicked last is the active one - its header is tinted - and it
  is what the toolbars, the search field, the status bar and the preview act
  on, exactly as they act on the active tab. Clicking a tab makes the
  left-hand pane active again; the Computer page always opens in the
  left-hand pane. Files drag and drop between the two displays like between
  any two displays of the window. Every setting that reaches "every tab" - a
  changed Display or Handling setting, a vanished volume, a deleted folder -
  reaches the right-hand display too.

  The switch and the right-hand display's folder are saved with the settings
  (`view.split`, `view.split.second.folder`), so the next start opens the
  pair as it was left. Turning the split view off brings the tree pane back
  as wide as it was.

- The command bar's **Preview** toggle now carries a picture icon: the
  split-screen icon it used to share is the split view's.

#### 2026-09-19 *1.43.0*
- **Remote drives are writable: delete, rename and new folder.** A drive added
  through **+ Drive** could be browsed and nothing more; now the three commands
  that act on what is *on* the drive work against the server. Deleting asks
  first, exactly as a local delete does, and a folder goes with `RMD` where a
  file goes with `DELE` - the display already knows which it is, so no round
  trip is spent finding out. **F2** renames in place. **New folder** creates one,
  named after what the folder already holds, and you can rename it once it
  appears.

  Nothing waits on the server while the window paints: each change is queued,
  the folder it touched is dropped from the cache, and the display refetches
  when the answer arrives. A refusal is reported in the server's own words -
  "550 Permission denied" says what to change where "it did not work" says
  nothing - and deleting a dozen entries that all fail the same way is one
  dialog, not a dozen.

  **What a drive can take depends on the drive**, and it says so before you
  try: FTP, FTPS and SFTP can be changed, while a Nextcloud, WebDAV, Dropbox,
  OneDrive or Google Drive account is still read-only here and draws its
  entries with the read-only badge. That follows the provider's own
  capabilities rather than a list kept in the file manager.

  **Copying files to or from a drive is not in this yet.** A transfer needs the
  progress window, the conflict questions and the Cancel that copying already
  has, and that machinery is built on the local filesystem throughout; giving
  it a second backend is its own change rather than a fourth hook. Duplicate,
  paste and New > *document* therefore still say a remote drive cannot take
  them.

  Built on framework 0.8.93's `remoteDelete` / `remoteRename` /
  `remoteMakeDirectory` hooks and the `CloudService` change verbs added with
  them.

#### 2026-09-17 *1.42.0*
- **UltraFiler can now use your desktop's own file icons.** Until now a file
  with no preview of its own was drawn as a coloured sheet with its extension
  on it, and a folder as a drawn folder shape - the same picture on every
  machine, and like nothing else on any of them. **Settings > Display > File
  icons** now chooses between them:

  - **UltraFiler simple** - the drawn folder and sheet. The default, and what
    every earlier release showed.
  - **Host OS icons** - what this system draws for the type: the shell's icons
    on Windows, Finder's on macOS, the installed icon theme's on Linux and
    BSD. A PDF gets the document icon, an archive the package icon, a
    spreadsheet the spreadsheet icon - the same pictures as the rest of the
    desktop, because they come from the same place.

  It is also in each file display's own **Display > File icons** context menu,
  beside File extensions.

  What it does not touch: a file that shows a thumbnail of its own content
  goes on showing it, and a program or shortcut goes on showing the icon it
  carries inside itself - those are the file's own picture rather than its
  type's, and Explorer and the Finder prefer them too. A folder you gave an
  icon with **Extras > Set folder icon**, and the main user folders with icons
  of their own, keep them either way.

  A file type this system has no icon for keeps the simple one, and so does
  every icon until its lookup lands, so the window never waits on the desktop
  and never shows an empty box. On a system with no desktop to ask the choice
  is greyed out and says why. With host icons on, a folder is drawn with the
  system's folder icon - so the pictures inside it no longer peek out of it,
  since there is no drawn folder left to peek out of.

  The setting is saved like every other (`display.file.icons` in the config
  file). Framework change, see UltraCanvas 0.8.84; the application's own part
  is the settings page, the config key and the menu wiring.

- **Fixed: the Display settings were ignored by every file display created
  after start-up.** They are pushed into the displays that exist when the
  settings file is read - which at start-up is the folder preview alone,
  because the tabs are built after it. The first tab, every tab opened later,
  and the History, Favorites and Computer displays therefore browsed with the
  built-in defaults until the user happened to change a setting, at which
  point the whole set was pushed in and they jumped. So a saved **Thumbnails**
  or **Detail view** selection, the **File extensions** switches and
  **Folder previews** all came back wrong after a restart. Each display is now
  given the settings as it is wired up, whenever it is created.

  Found while adding File icons above: it was the reason a saved choice of
  host icons did nothing until the settings window was opened.

#### 2026-09-17 *1.41.0*
- The per-application plugin list is gone. UltraFiler links
  `UltraCanvasAllFormats` and every format plugin the build produced registers
  itself before `main()` - no includes, no defines, no registration calls in
  `main.cpp`, and nothing to update when a plugin is added to the framework.
  Needs framework 0.8.83.
- With the preview tests now asking the graphics registry as well (also
  0.8.83), the formats only a registered plugin can draw stop being greyed on
  Display > Thumbnails and Display > Detail view: the CorelDRAW files libcdr
  parses, `.ccx` and `.cdt` included, which the previous release could
  register but not show.

#### 2026-09-17 *1.40.0*
- **"+ Drive": an FTP / SFTP server or a cloud account as a place you can
  browse.** The navigation row has a new **Drive** button. It offers two
  kinds - *FTP / SFTP server...* and *Cloud storage...* - because the two are
  configured quite differently: a server you type a host, a user and a
  password for, against an account you sign in to through the browser. Either
  choice opens UltraCloud's shared add-account dialog with only that kind's
  providers in it, so neither list is padded with the other's.

  What you add appears under a new **Remote Drives** section of the folder
  tree, between the cloud sync folders and the real drives. The distinction is
  deliberate: **Cloud Storage** above it lists the folders a sync client has
  already put on this disk, which work with the network off, while a remote
  drive is the server itself. Like *Pinned* and *Cloud Storage*, the section
  stays hidden while there is nothing in it.

  Clicking a drive browses it in the folder display - names, sizes, dates,
  folders first - with the icons any local file of the same name would get.
  Up climbs back through the server's folders and steps out to the Computer
  page at the drive's root; **Refresh** on a remote folder asks the server
  again rather than repainting what was cached.

  The server is never waited on while the window paints: a folder that has not
  been fetched yet shows empty for the moment, a worker fetches it, and the
  display fills itself in when the answer lands. An unreachable server costs
  that one folder a message, not a frozen file manager.

  **Read-only for now.** Delete, rename, duplicate, paste, new folder and new
  file all answer that a remote drive can be browsed but not changed, rather
  than failing obscurely. Uploading and deleting on a drive is the next step.

  Credentials go where the rest of the system keeps secrets - UltraVault, or
  the per-app obfuscated file in a build without it - and never into the drive
  list itself. A build made without UltraCloud has the button disabled and
  says why, rather than offering something it cannot do.

  Built on framework 0.8.82's `isRemotePath` / `remoteListing` hooks and the
  add-account dialog's new provider filter; UltraFiler's own part is
  `UltraFilerRemoteDrives` (the drive list, the listing cache and its worker)
  and `UltraFilerRemotePath.h` (the `ultracloud://<account><path>` scheme).
#### 2026-09-17 *1.39.2*
- **Programs and libraries are told apart on sight.** The framework's file
  display now carries a `Library` category of its own, so `.dll`, `.so` and
  `.dylib` are steel grey against the dark red of `.exe` and the installers,
  and the Type column calls `core.dll` a *Dynamic Link Library* instead of a
  *Library Program*. The whole file-type palette moves with it: hue says which
  family a file belongs to, brightness says how efficient its format is (AVIF
  over JPEG over GIF, Opus over MP3, WebM over AVI), and lossless formats sit
  beside their lossy siblings instead of being a duller shade of them.
- The History view's *Apps* tab asks the category rather than matching its own
  list of program extensions — the list existed only because the old category
  counted libraries as programs.
#### 2026-09-17 *1.39.1*
- **The Cloud Storage section no longer gives up after one look.** The folder
  tree's cloud lookup marks itself busy while it runs so two cannot overlap,
  but three of its ways out - finding no cloud folders at all, and either kind
  of failure reading a provider's registry or configuration - forgot to clear
  that mark. The first such lookup left it set for the rest of the session, and
  every later one returned at the door without looking.

  On a machine with no sync client installed the very first lookup finds
  nothing, so this was the normal case: from then on plugging in a drive never
  re-checked for cloud folders - which is exactly what the re-check exists for,
  a Google Drive that mounts as its own drive letter. A provider that threw
  cost the section permanently instead of for that one attempt.

  The mark is now released on every path out of the lookup, and where the
  results are handed to the window it is released once they have been applied,
  so a lookup still cannot overlap with the one before it.
#### 2026-09-17 *1.39.0*
- **Copying, moving and deleting show their progress.** An operation that is
  still running two seconds after it started now opens a window with a ring,
  the percentage, the name of the file being handled and a **Cancel** button -
  the same window compressing and extracting have had all along. Anything
  quicker still passes without one, so copying a text file does not flash a
  dialog at you.

  It covers every way of starting one: **Ctrl+V** and the context menu's
  Paste, **Delete**, **Duplicate**, dragging files between the panes or from
  another program, and the folder tree's own **Delete folder** - which until
  now removed the folder with the window frozen and nothing to look at.

  And UltraFiler no longer stands still while it happens: the work runs in the
  background, so the file display goes on painting and scrolling while a few
  gigabytes are on the move. **Cancel** stops it at the next file - what was
  already copied, moved or deleted stays, and the file the cancel interrupted
  is cleaned up rather than left half-written.

  Framework change, see UltraCanvas 0.8.77; the application's own part is the
  folder tree's delete, which now goes through the filer widget so it gets the
  window and the "cannot delete" dialog like every other delete.
#### 2026-09-17 *1.38.0*
- **Deleting a file that needs administrator rights now works, the way it does
  in Explorer.** A file or folder whose permissions grant deletion only to
  administrators used to fail with "Access is denied", and the dialog's
  offers — *Try again* and *Skip* — could not get past that. Now that dialog
  is **Administrator Permission Needed** with **Delete as administrator**
  preselected: Windows puts up its consent prompt, and on *Yes* the entry is
  deleted. Several such entries in one delete are collected and cost one
  prompt at the end, whatever "do this for all remaining items" was set to;
  what still cannot be deleted even then (a file owned by TrustedInstaller, one
  in use by a running program) is listed with the system's reason. Declining
  the prompt leaves everything in place. Built on framework 0.8.74's
  `UltraCanvasElevatedFileOperations`; UltraFiler's `main.cpp` runs the
  elevated helper before any window exists.
#### 2026-09-17 *1.37.0*
- The CorelDRAW, Xara and EPS viewer plugins are linked and registered too,
  after the Vector plugin rather than before it: both read some of the same
  extensions, the graphics registry's last registration owns them, and for
  those the dedicated viewers are the better reader - libcdr parses CorelDRAW
  files no converter here writes, the XAR plugin covers the compressed Xara
  files the converter's reader does not, and the EPS plugin interprets
  PostScript instead of looking for a preview bitmap in it. The Vector plugin
  keeps what only it reads (DXF, the DWG family, EMF, WMF) and stays the only
  writer, since saving matches on GetSaveExtensions instead.
- Measured, so as not to overstate it: on a build of this container - where
  libcdr is absent, so the CDR plugin is not built - registering XAR and EPS
  changes **nothing** on the Display > Thumbnails and Display > Detail view
  pages. Their formats were already covered, xar through the Vector plugin's
  reader and eps/ps through libvips. The registration is what a build WITH
  libcdr needs to gain cdr/cmx/ccx/cdt in the FileLoader inventory, and what
  gives `LoadGraphicsFile` and the vector rasterizer a real reader for them.
  Lighting up the two settings pages for ccx/cmx needs one more thing, which
  is not in this release: the Filer's and the media viewer's preview tests ask
  the vector preview seam and the embedded-preview probe, never the graphics
  registry, so a format only a registered plugin can draw is still greyed.

#### 2026-09-16 *1.36.0*
- **UltraFiler registered no format plugins at all.** A plugin reads nothing
  until an application links and registers it, and this one linked only the
  core library - so the entire Vector matrix (DXF, DWG and the rest) and every
  3D format but STL previewed as a plain type glyph, greyed themselves out on
  the Display > Thumbnails and Display > Detail view settings pages, and
  produced no detail pane when selected. The readers were compiled into the
  build and sitting idle. Reported as "selecting a DWG file doesn't produce a
  detailed window section", which is exactly what it was.
- The Vector and Models plugins are now linked and registered at startup,
  before the main window, since the settings pages read what the build can
  show when they are first built. Each is an optional CMake target
  (`ULTRACANVAS_PLUGIN_VECTOR`, `ULTRACANVAS_PLUGIN_MODELS`), so each is
  picked up only where it was built and `main.cpp` registers it behind the
  matching define - a build without them behaves exactly as before.
- With both registered, 23 formats change from greyed to live on those two
  pages: dxf, dwg, dwt, dws, sv$, emf, wmf, and sixteen 3D formats (3ds, obj,
  ply, dae, fbx, x, ms3d, blend, abc, step/stp/p21, x3d/x3dv, wrl/vrml). What
  stays greyed now stays greyed for a reason this build can name: no PDF
  plugin, no video or audio backend, no reader for glTF/GLB/3MF, and no
  picture inside an audio file or a Corel .ccx/.cmx to show.
- Needs framework 0.8.73, which is where the drawings become showable at all:
  the vector preview seam, the media viewer's vector view and the Filer's
  vector thumbnails. The lighter greyed-out colour on the settings pages -
  the disabled switches used to be drawn darker than the live ones - is from
  the same release.
#### 2026-09-17 *1.36.0*
- **The History view's lists have a length you can set.** *Settings > Extras >
  History & Favorites* gains **Limit of entries**, a slider from 10 to 1000
  entries; it ships at 300, the length the lists always had, so nothing changes
  until it is moved.

  The limit counts **per section**: *Files*, *Folders* and *Apps* each keep that
  many. That is the point of capping them separately — a morning of opening
  documents cannot push out the applications you launch once a week.

  Lowering it takes effect **now**, not at the next start: the entries past the
  new limit are dropped and `history.txt` is rewritten at its new length, and
  the History view is refreshed if it is the one on screen. A limit that only
  applied after a restart would, to the person who just moved the slider, look
  like it had done nothing. Raising it back does not bring the forgotten
  entries back — they are gone from the file. *Restore default limit* in the
  bottom bar puts it back to 300.

  The lists themselves were already saved whenever one of them changed and read
  back at start-up; a shorter limit set while UltraFiler was not running (the
  config file edited by hand, settings arriving from another machine) is now
  applied as the file is read, rather than after the first entry happens to be
  recorded into it.

#### 2026-09-15 *1.35.0*
- **Settings > Extras > Cache: what UltraFiler is holding, and whether it
  should.** A page beside *Open prompt* and *History & Favorites* with two
  switches and four figures.

  The switches are **Keep thumbnails on disk between runs** (on) and
  **Compress thumbnails held in memory** (off - roughly a quarter the size,
  at the cost of unpacking each tile as it comes on screen). Both apply to
  every open tab straight away and are saved, like every other setting here.

  The figures are what is held against what may be held: what is on disk, the
  previews in memory and their ceiling, the application icons and *their*
  ceiling - they have their own so that a folder of photos cannot push the
  programs' icons out - and, with compression on, the tiles unpacked for
  drawing. The ceilings are the framework's own numbers, asked for rather than
  written down here, so this page cannot fall out of step with them. The path
  the files are kept at is shown under the figures.

  **Empty cache** deletes them all and frees the memory; **Refresh** re-reads
  the figures, which is worth a press after emptying, because whatever is on
  screen is decoded again immediately and goes straight back into the cache.

#### 2026-09-15 *1.34.1*
- **Thumbnails come back, and they come back fast.** Two framework changes
  carry to UltraFiler here (see framework 0.8.62); nothing changed in the
  application itself.

  The first is the reason thumbnails could stop appearing altogether. The
  shared image cache miscounted the bytes it held, in a way that could wrap its
  total to an enormous number — after which it evicted everything on every
  insert and effectively cached nothing, so every picture in a folder was
  decoded again on every repaint. It looked like a cache that was full, and in
  the sense that mattered it was: permanently, and with nothing in it. Browsing
  a folder with animated GIF or WebP files in it was enough to trigger it.

  The second is that finished thumbnails are now kept **between runs**, in
  `%LOCALAPPDATA%\UltraCanvas\thumbnails` on Windows (`~/Library/Caches/…` on
  macOS, `$XDG_CACHE_HOME/…` elsewhere), so the folder that cost minutes of
  decoding on its first visit draws from disk on every visit after it,
  restarts included. A thumbnail whose file has since been edited is never
  served — the entry records what it was made from — so this cannot show a
  stale picture.

  The cache looks after its own size: an entry is stamped with the day it was
  last served, and entries not served for **two weeks** are deleted at startup.
  A folder you keep visiting keeps its thumbnails; one you opened once pays for
  itself and then goes away. Application icons are not stored — Windows
  produces those faster than a file read, and an upgraded program must not show
  yesterday's icon.

#### 2026-09-14 *1.34.0*
- **The folder the detail pane is showing can be moved into the folder
  display with one click.** Clicking a folder shows what is in it in the
  detail pane on the right, which answers "what is in there?" without leaving
  the folder you are in - but the pane is a narrow strip, and the way on from
  it was to go back and double-click the folder after all. A round button now
  floats over the middle of the pane's left edge, pointing at the display it
  moves the folder to: click it and the folder display opens that folder full
  width, and the pane - with nothing left to preview - folds away. It takes
  whatever the pane shows at that moment, so a subfolder entered inside the
  pane is moved across just as the clicked folder is. It appears only while
  the pane holds a folder; a previewed file never shows it.

#### 2026-09-14 *1.33.0*
- **Sti_Trace.log, and clutter like it, can finally be got rid of.** The file
  is the Windows Still Image service's trace log: any program that talks to a
  scanner or camera has it written into the profile, and because it carries no
  hidden attribute and no leading dot, neither *Display > Files > Show hidden
  files* nor the Home folder curation could touch it - it sat in the Home
  folder with no setting anywhere that would remove it.
  **Settings > Display > Ignored files** is that setting. It ships with a
  built-in list - `Sti_Trace.log`, `desktop.ini`, `Thumbs.db`, `ehthumbs.db`,
  `ntuser.dat*`, `ntuser.ini`, `.DS_Store`, `._*`, `.Trash-*`, `.directory` -
  on by default and each pattern switchable on its own, plus a field for the
  user's own patterns (globs: `*` for any run of characters, `?` for one,
  matched ignoring case, so `*.bak` covers every backup file). The list is one
  list for every platform on purpose: a Windows share browsed from Linux or
  macOS carries `Thumbs.db` and `desktop.ini` with no hidden attribute to
  filter on. *Apply them* chooses between **Only in the Home folder** (the
  default, where the clutter collects) and **In every folder**. Stored as
  `display.ignored.builtin`, `display.ignored.builtin.off`,
  `display.ignored.patterns` and `display.ignored.scope`; the built-in list is
  persisted as what is switched OFF, so a pattern a later release adds starts
  on rather than absent. "Restore the built-in list" re-ticks the built-ins and
  leaves the patterns the user typed alone.
- **Nothing disappears silently.** An ignored file is only left out of the
  display - it is not moved or deleted, a search still finds it, a path typed
  into the address bar still opens it, and *Show hidden files* brings it back.
  While a folder is holding an ignored name back it says so on the strip along
  its foot, in *every* folder rather than only the Home folder; a folder that
  merely leaves out its dot names stays quiet, the way every file manager does.
  (Framework side: `Docs/UltraCanvas/CHANGELOG.md` 0.8.46.)

#### 2026-09-13 *1.32.0*
- **The Home folder now says when it is hiding something, and hidden files
  have a setting.** The home folder is the one folder UltraFiler holds two
  things back in: what the system calls hidden (`NTUSER.DAT`, the profile
  junctions, every dot name), and - with *Display > Home folder* on its
  Windows default - every subfolder that is not one of the main user folders.
  Nothing said so, so a home folder could look emptier than it is. While its
  display is leaving anything out it now carries a strip across its foot:
  "7 items are hidden here", and a **Show hidden files** button that reveals
  them for that display. It appears in the Home folder only - everywhere else
  just the platform's hidden entries are missing, which is what every file
  manager does and needs no announcement - and it goes away the moment
  nothing is held back.
- **Settings > Display > Files > Show hidden files** makes that choice
  permanent: off by default, as it ships, and when on every folder display
  starts out showing hidden entries (which also shows the Home folder whole,
  whatever *Display > Home folder* says - the switch means "show me
  everything"). It is a starting point, not a clamp: a single display can
  still be switched by its own *Display > Hidden files* context-menu entry or
  by the Home folder's button, and changing an unrelated setting no longer
  pulls that display back. The folder tree leaves hidden folders out either
  way. Stored as `display.files.show.hidden` in the config file.
- **The settings pages showed their explanations half-cut.** The line under
  each page title and the notes block at its foot were drawn one line tall
  with the text clipped through them. The cause was in the layout engine,
  not in the settings window - see the framework changelog for 0.8.43
  (wrapped text in a flex column) - and every page is legible with that fix.

#### 2026-09-13 *1.31.0*
- **Folder icons show the first pictures inside the folder**, peeking out of
  the folder the way Explorer's folder icons do, in every thumbnail view. Up
  to two of the folder's first pictures by name stand in the open folder,
  drawn from the same thumbnails the files themselves get, so the *Settings >
  Display > Thumbnails* switches govern them too: a kind switched off never
  shows inside a folder either. The well-known user folders and any folder
  given an icon through *Extras > Set folder icon* keep their icon. The
  context menu's *Display > Folder previews* and a checkbox at the top of
  *Settings > Display > Thumbnails* turn it off - each shown folder costs one
  listing in the background, which is worth avoiding on a slow network
  volume - and the choice is saved as `display.folder.previews`. (Framework
  side: `Docs/UltraCanvas/CHANGELOG.md` 0.8.39.)
- **The folder tree now follows what happens to folders in the file display.**
  Cutting a folder with `Ctrl+X` and pasting it into another folder moved it on
  disk and in the file display, but the tree kept showing it - with everything
  under it - where it used to be, and the folder it moved into never grew a row
  for it. Deleting a folder left its row behind in the same way, and a new
  folder never appeared in the tree at all. Only restarting UltraFiler put the
  tree right.
- Every change the user makes to a folder's content now re-syncs that folder's
  rows with the disk: rows whose folder is gone leave together with their
  subtrees, rows that appeared are inserted in name order, and a folder row
  gains or loses its expand button accordingly. A folder the tree has not
  scanned yet is not scanned for this - only the expand button it would be
  drawn with is put right - so the tree stays as lazy as it was.
- It covers every place such a change can come from: the file display of any
  tab, the folder preview pane, the History and Favorites lists, the tree's own
  Paste item and a drop onto a tree row. Creating, renaming and duplicating a
  folder reach the tree through the same path as moving and deleting one.
- **A tab showing the folder something was cut out of now re-lists it**, and so
  does the folder preview pane. Cutting a folder in one tab and pasting it in
  another left the first tab listing a folder that was no longer there; every
  display of a folder whose content changed is now re-listed, wherever the
  change was made. The display that made the change is not scanned twice.
- A pin pointing at a folder that has been moved away or deleted leaves the
  tree's Pinned section, exactly as it does when the folder is deleted through
  the tree's context menu. (Framework side:
  `Docs/UltraCanvas/CHANGELOG.md` 0.8.39.)

#### 2026-09-12 *1.30.0*
- **A double-click starts the program the file type is assigned to.** On
  Windows a double-click means one thing - the file opens in the program
  registered for it - and UltraFiler did not do it: every file the preview
  could show was shown in the preview instead, and the registration was never
  even asked about. *Settings > Handling > Opening files* now chooses between
  **Start the registered program** and **Show it in the preview**, and it
  ships set to the registered program on Windows (what Explorer does) and to
  the preview on Linux and macOS (what every earlier release did everywhere).
  The choice is saved as `handling.files.double.click`. A file type this
  system has no program for is previewed whichever way it is set, so the
  setting can never turn a double-click into nothing happening; a file that
  cannot be previewed - a program, an installer, a file type UltraFiler does
  not read - still goes to the system as before; and the context menu's *Open
  with* is unchanged.
- **What counts as "a program is registered for this" is now the default
  program**, not any application that offered to open the type. On Windows
  the difference is the whole answer: a file type nothing is registered for
  enumerates half the machine, so "is this assigned to a program" was
  answering yes for everything. The font viewer rule - a font file opens in
  the system's viewer when there is one, and in UltraFiler's own window when
  there is not - was reading the same wrong answer.
- **Opening a file on Windows now reports why when it fails**, instead of
  "Could not open". The status line names the reason the shell gave - the
  file was not found, access was denied, another program is holding it, the
  registered program did not answer - and a file type with no program behind
  it puts up Windows' own "How do you want to open this file?" chooser,
  exactly as a double-click in Explorer does. (Framework side:
  `Docs/UltraCanvas/CHANGELOG.md` 0.8.34.)
- **A double-click with the right mouse button no longer opens the file it is
  on.** Windows reports a double-click for the right and middle buttons too,
  and a second right-click on a file is aiming at the context menu.

#### 2026-09-11 *1.29.0*
- **The toolbar's View picker comes before Sort, and every entry shows its
  layout.** The two pickers sat the other way round, so choosing how the folder
  is drawn - the more frequent of the two, and the one the eye goes to first -
  meant reading past the sort field to reach it; *View* now stands immediately
  after the search box, with *Sort* and its direction arrow behind it. The
  eight entries were plain text, which left *Details*, *List* and the four
  icon sizes to be told apart by name alone; each now carries a glyph of what
  it produces - a row of labelled lines for *Details*, two flowing columns for
  *List*, a 4x4 / 3x3 / 2x2 / single tile grid for the four icon sizes, a
  descending bar chart for *Size bars* and a nest of proportional rectangles
  for *Treemap* - so the list reads as a set of layouts, and the closed picker
  shows the current one's glyph beside its name. The eight icons are new:
  `media/icons/view-*.svg`.

#### 2026-09-10 *1.28.0*
- **A dragged-and-dropped move asks first.** Dropping files onto a folder of
  the file display carried the move out the moment the button came up, and a
  drag is the one file operation that starts by accident - a press that
  wandered a few pixels on the way somewhere else - so the first sign of it was
  a folder that had quietly emptied itself into a neighbour. *Settings >
  Handling > Drag & Drop* now carries **Confirmation**: **Always**, **Only when
  files are moved** (the new default) or **None**, the silent drop earlier
  releases had. The question names how many entries are about to be moved or
  copied and into which folder, with that folder's full path underneath -
  a drop lands on whatever was under the cursor - and nothing is touched until
  it is answered. Files dragged in from another program are copies, so only
  *Always* asks about those. (Framework side:
  `Docs/UltraCanvas/CHANGELOG.md` 0.8.1.)
- **The settings window opens on its sections instead of inside one.** The tree
  led with a *Settings* row that held everything and stood for nothing, below
  it every section and every page was already open, and the window opened on
  *Display > Treeview* - one page of eleven, picked because it happened to be
  first. Now the three sections - **Display**, **Handling**, **Extras** - are
  the top level of the list, all three closed, and the page beside them says
  what each one holds. Opening a section still moves straight on to its first
  page, and a page opened from elsewhere in the application (the file display's
  *File formats...* entries) opens its section on the way.
- **History & Favorites moved into Extras.** It was a section of its own, one
  row deep, sitting beside the three that group everything else; it is now the
  second page of *Extras*, next to *Open prompt*. What it does is unchanged.

#### 2026-09-10 *1.27.0*
- **The "+" of the tab strip can open the Home folder instead of the folder
  in front of you.** Opening a tab has always meant "the same folder once
  more", which is what a second view of the folder being worked in wants, and
  exactly wrong when the new tab is meant to start somewhere else entirely -
  every one of those began with a walk back up out of the folder the tab
  inherited. *Settings > Handling > Tabs* now chooses between the two: **New
  view of the current folder** (the default, unchanged behaviour) or **Open
  the Home folder**. Only the "+" follows the setting - a tab opened on a
  folder that was named, such as the containing folder of a search result or
  an entry of the History or Favorites view, still opens on that folder - and
  the choice is saved as `handling.tabs.new.tab` in the config file.
#### 2026-09-10 *1.26.0*
- **The Home tab is called Home.** A folder tab is named after the folder it
  shows, and the home folder is named after the account that owns it - so the
  tab the file manager opens on carried a login name and said nothing about
  what was in it. It now reads **Home**, with the home icon beside it: the
  same mark the folder tree's Home row and the Computer page's Home tile
  carry, so the three places that lead to that folder finally look alike.
  Every other tab is unchanged - it keeps the folder's own name and no icon.
  The name follows the tab: navigating into the home folder renames the tab
  and puts the icon on, leaving it takes both away again. The Computer page's
  Home tile, which carried the account name under the same icon, now reads
  *Home* as well (framework side: `displayNameProvider`,
  `Docs/UltraCanvas/CHANGELOG.md` 0.8.0) - the folder it opens, its name and
  what can be done with it are unchanged, only what the tile is labelled.
- **A tab says which of the user's places it is in.** The main user folders -
  Desktop, Documents, Downloads, Music, Pictures and Videos - now put their
  icon on the tab, the same icons the folder tree and the file display already
  draw for them: the monitor for Desktop, the download arrow, the picture, the
  notes, the play mark, the document. A tab keeps the icon *inside* the folder
  too, so one three folders deep in Downloads still shows the download mark -
  which is the whole use of a mark on a tab, and what the folder name alone
  ("2024") does not tell. The nearest folder wins, so a Pictures folder kept
  inside Documents shows the picture icon rather than the document one, and
  the home folder is deliberately not inherited downwards: everything the user
  has is under it, and an icon on every tab marks nothing.
- **A home icon with the user in it.** The plain black house has been replaced
  by `home-user.svg` - a house with its occupant, in the flat two-tone shape
  of the folder icons - in the tree, on the Computer page's Home tile and on
  the new Home tab alike. (Framework side: `Docs/UltraCanvas/CHANGELOG.md`
  0.8.0.)
- **The New folder arrow is worth aiming at.** The split button's menu section
  was marked with a "▾" character, which the text renderer drew a few
  pixels across inside a section nearly thirty wide: it read as a speck rather
  than as the "there is more here" arrow it is. It now carries the framework's
  `dropdown.svg` at 14 px, in the button's own text color, centered in its
  section. Nothing about what the button does has changed - the primary
  section still creates a folder, the arrow still lists the other kinds.

#### 2026-09-09 *1.25.0*
- **Double-clicking a font opens it, full size, in its own window.** A font was
  the one previewable kind whose whole point is the part the preview pane
  cannot hold: the pane shows a two-letter specimen, and what you
  double-clicked for is every glyph in the file. It now opens in a viewer
  window (`UltraCanvasMediaViewerWindow`) over the file manager, with the
  range picker, the size control and the arrow keys walking the rest of the
  folder — unless this system has an application registered for the file, in
  which case that opens it, the way Explorer would. Single-click still shows
  the font in the preview pane, and every other kind of file behaves exactly
  as before. The window is reused, so double-clicking through a folder of
  fonts leaves one window open rather than one per font; Escape closes it.
#### 2026-09-09 *1.24.0*
- **The search field kept its button and lost its text when the window got
  narrow.** Reducing the window width squeezed the search field away entirely
  and left a clipped sliver of the blue "Scan sub folder" button where the
  whole search control used to be — nothing to type in, and a button too
  narrow to read. A flex row shrinks its shrinkable child first, so the text
  input gave up all its width while the fixed-width button kept its 118 px.
  The button is the one of the two that can be done without: Enter runs the
  same scan, and the file display still offers it in the middle of an empty
  result. So the search box now reports when it no longer has room for the
  button *and* a readable field, and the button goes instead of the field.
  Widening the window brings it straight back. The answer is only known once
  the layout engine has sized the box, but acting on it *inside* that pass
  leaves the text input zero-wide for good — a trap now written down in
  `Docs/CSSLayout.md` — so the box reports and the window applies it on the
  next turn of the event loop.
#### 2026-09-09 *1.23.0*
- **Double-clicking a program or a document now shows that it is starting.**
  The launch itself is instant, the application appearing is not, and until
  it did the window looked exactly as it does when a double-click was missed.
  A second after the double-click the pointer changes to the arrow-with-busy-
  sign shape, and it returns to normal by itself — so a program that opens
  at once never changes the pointer, and a slow one no longer invites a
  second double-click. Windows programs launched through UltraWin use it too,
  with the long wait a first launch needs while its Windows environment is
  prepared, and put the pointer back the moment the run actually starts.
  (Framework side: `Docs/UltraCanvas/CHANGELOG.md` 0.3.111.)

#### 2026-09-08 *1.22.0*
- **The settings window reads the same on every page.** The pages had grown
  one at a time and it showed: a title smaller than the choices under it,
  choice labels in a different size from the checkboxes, explanations mixed
  in among the controls at the same size as the choices, a radio label cut
  off at the page's edge, and a *Restore default ...* button sitting wherever
  the page happened to end. Every page is now built the same way: a bold
  title, one line saying what the choice is about, the controls, all in one
  text size, and the notes that explain the setting set apart in a tinted
  block with an accent bar at the foot of the page, a step smaller and
  greyed, so what is acted on and what is read about it are never
  confused. Texts wrap instead of being cut off.
  - The *Restore default colours* / *Restore default widths* button of a
    page now sits at the left end of the window's bottom bar, opposite
    *Close*, the same spot on every page that has one; it is hidden while
    the shown page has nothing to restore.
  - Clicking a heading in the tree (*Display*, *Handling*, *Extras*, or
    *Settings* itself) moves on to its first page: a heading has no page of
    its own, so it and its first entry used to show the same content with
    two different rows selected.
- **Media Viewer > Transparent Images is gone.** The backdrop behind a
  transparent image is chosen from the colour strip the preview shows right
  under the picture, which previews the choice in place; the page that
  duplicated it with a full colour picker had nothing left to do. The
  setting itself is unchanged and still saved from the strip.

#### 2026-09-06 *1.21.0*
- **The file display says when a file is in use.** A file another program is
  holding — a running program, a document something has open, an archive being
  read — now wears a small padlock in the corner of its icon, carries `X`
  among its attributes and is described in the info bar ("In use by another
  program (cannot be replaced)"). That is the answer to a copy, a rename or a
  delete that fails with *"the action can't be completed because the file is
  open in another program"*, given **before** the attempt instead of after it.
  A file that is merely open somewhere without blocking anything — the normal
  state on Linux and macOS, where an open file can still be replaced — is
  marked `O` and wears no padlock, because it is information, not an obstacle.
  Nothing is written by the check: the file is opened for the access an
  overwrite would need, with every sharing flag granted, and closed again.
- **Attributes names the program.** For a single file the Attributes dialog
  adds an "In use" row that says which program is holding it ("In use by
  Firefox (1234)") wherever the system can be asked — Windows through the
  Restart Manager, Linux through `/proc`. That is the one question a file
  manager could never answer and the user always has.
- **Settings > Display > Files in use** turns the marking off. It costs one
  extra open per shown file, which is worth avoiding on a slow network volume;
  the page also says so, and disables itself where the system cannot answer.
  Everything is probed in the background, so a folder never opens slower for
  it.
- **UltraFiler no longer holds its own folder open.** A program's working
  directory is an open handle on that folder, and on Windows that alone stops
  the folder being renamed, replaced or deleted — so starting UltraFiler by
  double-clicking it made its own folder impossible to overwrite with a newer
  version for as long as it ran, with an error blaming a folder whose files
  all looked free. UltraFiler now moves its working directory to the home
  folder at start-up. A folder given on the command line is resolved before
  the move, so a relative path still means what it did.
- **A closed preview lets go of the file it was showing.** Closing the preview
  pane stopped playback of a video or a track but left the decoder holding the
  file, which on Windows blocked renaming, replacing or deleting exactly the
  file the user had just been looking at. The preview now unloads it
  (framework 0.3.106).
- **Browsing into an archive no longer locks it.** The archive stayed open
  behind the scenes after being listed, so on Windows a `.zip` that had been
  looked into could not be overwritten or renamed for the rest of the session
  — and deleting a file *inside* one failed, because that rewrites the archive
  and renames the new file over the old (framework 0.3.106).
- **The tree's Computer entry opens a page of its own.** Clicking *Computer*
  used to do nothing — it was a header over Home, Cloud Storage and the
  drives. It now replaces the folder display with the machine's places:
  **Folders** — Home and every Cloud Storage folder as folder tiles, which
  open on a double-click and carry the usual context menu — and **Drives** —
  one card per mounted volume with a **pie chart of used against free
  space**: green while there is room, amber past 75 %, red past 90 %, the
  percentage in the middle, the drive's name as the button that opens it,
  *232.9 GB free of 476.2 GB* and the mount point under it. The sizes are
  read on a worker thread, so a network share that stopped answering delays
  its own card and never the window, and the cards follow mounts and
  unmounts like the tree's drive rows do. The status bar sums the drives and
  the window title says *Computer*.
- **Up from a drive root goes to the Computer page**, the way Explorer's Up
  from a drive lands on *This PC*; the Up button is no longer greyed out at
  a root. The breadcrumb's leading *Computer* node opens the page too
  (framework 0.3.106: `FolderBreadcrumbOptions::onComputerClick`), and its
  dropdown still lists the drives. Esc, any navigation, Back / Forward or a
  tab switch returns to the folder display, with the tree, the breadcrumb
  and the status bar describing the folder again.

#### 2026-09-05 *1.20.0*
- **Windows shortcuts show the icon of the program they start.** A Desktop or
  Start-Menu folder full of `.lnk` files was a wall of identical grey "LNK"
  sheets that said nothing about any of them. Each one is now read: the tile
  carries the icon the shortcut names — the application's own icon, or the
  `.ico` a browser wrote for a web shortcut — with a small arrow badge in the
  corner marking it as a shortcut, the type column says `Shortcut`, and the
  info column and info bar show what it points at. A shortcut also groups and
  colours as the thing it stands for, so one to a folder sits with the
  folders. This works wherever the files are: a mounted Windows disk, a
  folder synced from a Windows machine, or the `drive_c` of an UltraWin
  environment — the icons are read out of the files themselves rather than
  asked of a Windows shell (framework 0.3.101: `UltraCanvasShellLink.h` and
  `UltraCanvasIconResource.h`).
- **Double-clicking a shortcut starts what it points at.** A shortcut to a
  folder opens that folder; a shortcut to a program runs it through the
  UltraWin environment it belongs to, the same way a double-clicked `.exe`
  already did — through Wine's `start`, so the arguments and working
  directory the shortcut carries are kept. A shortcut to a *document* is not
  a Windows program: it opens with whatever this system opens that document
  with. A shortcut to a program also
  counts as an application in the History and Favorites lists, which is what
  a Start-Menu entry is.
- **Attributes shows what a shortcut is.** For a `.lnk` the dialog adds the
  target, the arguments, the folder it starts in and its comment, plus where
  that target lives on **this** system — or "not found on this system" when
  the shortcut points at a program this machine does not have.

#### 2026-09-04 *1.19.2*
- **The main user folders have icons of their own — in the file display, not
  only in the tree.** Desktop, Documents, Downloads, Music, Pictures and
  Videos are drawn from `media/icons/user-desktop.svg`,
  `folder-documents.svg`, `folder-download.svg`, `folder-music.svg`,
  `folder-images.svg` and `folder-videos.svg` instead of the generic folder
  shape, so the Home folder reads at a glance the way Explorer's and Finder's
  do. The tree and the display now take them from the same place, so they
  cannot drift apart, and a redirected or localized folder ("Bilder", a
  Documents folder moved into OneDrive) gets its icon like any other — the
  match is on the resolved path, not on the name.
- **Extras > Set folder icon: any folder can have any picture as its icon.**
  The entry opens the file dialog filtered to the image formats this build can
  actually read, and the chosen picture — SVG, PNG, JPEG, WebP, QOI, whatever
  the image pipeline loads — is converted once to a 256 px QOI file in the
  application's config directory (`~/.config/UltraFiler/foldericons`,
  `%APPDATA%\UltraFiler\foldericons`, `~/Library/Application
  Support/UltraFiler/foldericons`). It is that copy the filer draws, so the
  icon keeps working when the original is moved, renamed or deleted, and it
  costs no format plugin to decode. The icon shows everywhere the folder does:
  every tab, the folder preview, the History and Favorites lists, its row in
  the folder tree and its bookmark under the tree's Pinned section. With
  several folders selected they all get it; with nothing selected the shown
  folder does. **Extras > Remove folder icon** takes it away again (and
  deletes the converted file) — it is enabled only while one of the selected
  folders actually carries one. A folder the user set an icon on keeps it over
  the built-in icon of a main user folder, which is the point of setting one
  on Pictures.
- The mapping lives in `foldericons.txt` beside the settings, as one
  tab-separated line per folder, and an entry whose converted icon has gone
  missing is dropped on load rather than drawn as nothing.

#### 2026-09-04 *1.19.1*
- **The folder tree shows its connecting lines again.** The tree was built with
  `TreeLineStyle::NoLine`, so a deep folder opened alongside its neighbours left
  the rows below it indented against nothing: which folder a subfolder belonged
  to was a matter of counting indents. Dotted connectors are back, in a gray
  that carries the structure without competing with the folder icons.
- **Folders with and without subfolders now start at the same place.** A folder
  with a `+` had its icon and name pushed one button width to the right of a
  folder without one, so a plain folder looked like it sat a half-level to the
  left of the folder above it. The framework now reserves the expander slot on
  every row (see `Docs/UltraCanvas/CHANGELOG.md` 0.3.99), and the tree lines up
  down each level.

#### 2026-09-04 *1.19.0*
- **Settings > Display > File extensions.** Two switches on one page: whether
  the file display's names still end in their extension, and what the thumbnail
  tiles show about the file type instead — nothing, a bar across the foot of the
  icon with the extension at its right end, or that tag on its own in the
  corner. Hiding the extension only changes what is drawn: renaming, sorting,
  the Type column and every file operation keep using the real name, so a
  hidden extension can neither be lost nor duplicated by a rename, and a name
  whose tail is a version rather than a type (`UCDemo-Windows-0.3.27-x86_64`),
  a dot file and a folder with a dot in it are all left alone. Both settings are
  saved to `config.ini` (`display.extensions.in.names`,
  `display.extensions.badge`) and applied to every file display of the window;
  the display's own `Display > File extensions` submenu carries the same
  switches, and flipping one there is the same setting saved the same way.
- **A file display opened later starts configured.** The Display > Thumbnails
  and Display > Detail view switches were pushed into the file displays that
  existed when a setting changed, so a tab opened afterwards — and the History
  and Favorites lists — came up with everything switched on regardless of what
  was saved, until the next settings change swept them up. Every newly created
  display now takes the saved Display settings at creation.

#### 2026-09-04 *1.18.2*
- **Application icons stay on screen.** In a folder holding both large previews
  and many executables — a program's install directory, say — the `.exe` and
  `.dll` icons could vanish partway through browsing and not come back, leaving
  a wall of generic EXE/DLL glyphs. The cause and the fix are entirely in the
  framework's thumbnail cache: see framework 0.3.98. Nothing changed in
  UltraFiler itself; this release is what carries the fix to it.

#### 2026-09-03 *1.18.1*
- **The Fonts kind persists.** The framework grew a tenth preview kind — font
  files, thumbnailed as a line of their own glyphs — and both list-of-files
  pages show it and its twelve formats without any change here, because they
  are built from what the widget reports. Its kind switch was the one thing
  that did not survive a restart: the config file names the kinds it stores
  rather than storing a mask, so a kind with no name is simply not written and
  comes back on. `fonts` is now one of those names, and Settings > Display >
  Thumbnails > Fonts stays switched off across launches like every other kind.

#### 2026-09-03 *1.18.0*
- **Settings > Display > Thumbnails and Settings > Display > Detail view: two
  lists of files.** Each page shows the nine file kinds as one checkbox each
  and, under every kind, the individual formats belonging to it — so a single
  format (an EPS on a slow share, a PSD that takes a second to decode) can be
  excluded without losing the thumbnails of everything else in its kind. A
  format this build cannot show is listed but greyed, because seeing that
  `dxf` is unsupported here is what explains a missing thumbnail, which an
  omitted row would not. Both pages carry *Everything on* / *Everything off*.
  The file display's own `Display > Thumbnails` and `Display > Detail view`
  submenus keep the quick per-kind switches and end with *File formats…*,
  which opens the matching page. It is all one setting: a switch flipped in
  either place is saved to `config.ini` (`display.thumbnails.kinds.off`,
  `display.thumbnails.formats.off`, `display.detailview.kinds.off`,
  `display.detailview.formats.off`) and applied to every file display of the
  window — each tab, the folder preview, and the History and Favorites lists.
- **The lists hold every format this build can open.** They are built from the
  FileLoader's own inventory (plus the file display's format table), so what
  the application can open and what the lists can switch cannot drift apart —
  audio files, which had fallen through entirely, are in both lists now, and
  the *Audio* group of *Detail view* is what turns the player pane on and off.
  Both settings are persisted as what is switched **off**, so a format or a
  kind a later version adds arrives switched on rather than missing from an
  existing `config.ini`.
- **The detail pane follows those switches.** It used to open for whatever the
  media viewer could show, which is why switching a kind off left the pane
  showing the very files whose thumbnails had just been switched off. A
  double-click follows the same rule: a file the detail view is switched off
  for opens in its application instead of in the pane.
- **EPS files have thumbnails and a detail view; CorelDRAW and Xara files have
  a detail view.** See framework 0.3.94 — the filer widget and the media viewer
  are framework code, so the work is described there.

#### 2026-09-02 *1.17.1*
- **UltraFiler called itself 0.8.0.** The window title, the `--version` output
  and the Windows file properties all came from a literal in the build files
  that was last edited when the app was at 0.8.0 — so every release since
  reported a version thirteen entries out of date, and the number a bug report
  quoted said nothing about which build it came from. The version now comes
  from the first line of this changelog like every other application's
  (`cmake/UltraCanvasVersion.cmake` already read it and already exported
  `ULTRAFILER_VERSION`; nothing consumed it). `UltraFiler.rc` and
  `UltraFiler.manifest` carry the matching number: those two are compiled from
  disk by windres, so they stay literal — but `./set-version.sh` now writes
  them and a CMake configure on any platform warns when they fall behind
  (framework 0.3.92).
- Thumbnails and vector graphics: see framework 0.3.92. The filer widget is
  framework code, so the fixes are described there.

#### 2026-09-01 *1.17.0*
- **Drives connected while UltraFiler is running now appear in the tree.** The
  drive rows were enumerated exactly once, at start-up, and there was no path
  back to that code: the *Computer* node is marked as already scanned, so
  collapsing and re-expanding it does nothing, and the toolbar's *Refresh*
  re-lists only the file pane. A USB stick, a card, an optical disc, a network
  share or a disk image plugged in afterwards was therefore invisible until
  UltraFiler was restarted — while the path strip's *Computer* dropdown, which
  re-reads the volume list every time it opens, showed it. `RefreshDriveNodes()`
  brings the rows back in line with what is mounted, driven by the framework's
  new `UltraCanvasVolumeMonitor`, so the operating system says when (no
  background polling). *Refresh drives* in the tree's context menu runs the same
  pass by hand.
- **A volume that is removed no longer leaves a dead row and a stuck tab.** Its
  row went on sitting in the tree, painted as a drive and leading into a folder
  that was gone; a tab inside it just showed an empty listing, and could not be
  left by going up, because its parent had gone too. The row and everything the
  tree remembered about it are dropped, any tab inside the volume moves back to
  the home folder, and the status bar names the volume that disconnected.
  Plugging the same stick back in gives a freshly scanned tree rather than the
  one the window last saw.
- **`/run/media` and `/Volumes` were never scanned.** The tree looked only at
  `/media` and `/mnt`, so on Fedora, RHEL, Arch and openSUSE — where udisks2
  mounts under `/run/media` — a stick was missing from the tree even after a
  restart, and on macOS, where every removable volume lands in `/Volumes`, no
  removable volume ever appeared at all. Both are covered now, together with the
  per-user directory level (`/media/bob/USB STICK`) for each.
- **The Cloud Storage lookup is repeated when a volume appears**, so a Google
  Drive that mounts as its own drive letter reaches the section instead of
  needing a restart. It ran exactly once, at tree build.
- Requires framework 0.3.91 (`UltraCanvasVolumeMonitor`, the folder watcher's
  failure callback, and the `UltraCanvasTreeView::RemoveNode()` fix that
  removing a populated drive row depends on).

#### 2026-09-01 *1.16.0*
- **The sub-folder search runs in the background and shows its matches while
  it walks.** Pressing "Search in sub folders" started a
  `recursive_directory_iterator` walk on the **UI thread**: the window stopped
  answering for as long as the tree took, which on a large volume was long
  enough for the desktop to report the application as not responding — and the
  walk followed reparse points, so a Windows profile's compatibility junctions
  ("Documents and Settings", "All Users") could send it round in circles until
  it fell over. The scan is now a worker thread with an explicit folder stack:
  symlinks and junctions are never entered, there is a depth cap on top of
  that, every directory error is contained rather than thrown, and the walk
  stops at 20 000 matches. Matches reach the display in batches roughly five
  times a second through the new
  `UltraCanvasFilerWidget::AppendToFileList()`, which keeps the scroll
  position and the selection — so results can be opened while the rest is
  still being found. The status bar counts matches and scanned folders as they
  arrive.
- **A "Scan sub folder" button inside the search field.** It appears as soon
  as there is something to search for and starts the same scan as Enter; while
  the scan runs it reads **Stop** and ends it, keeping what was found. The
  folder display's centered escalation button now carries the same wording.
  Editing the query, navigating, switching or closing the tab and clearing the
  field all end a running scan.
- Fixed: pressing Enter in the search field emptied the field. Dropping the
  as-you-type filter made the widget report a refresh, and the handler for
  that copied the widget's (now empty) filter text back into the field,
  because the tab was not yet marked as showing a search.

#### 2026-09-01 *1.15.1*
- **Fix: "UltraFiler crashed: exception 0xC00000FF … in ntdll.dll" /
  "exception 0x20474343 … in KERNELBASE.dll" on opening a folder.** Both
  dialogs are the Windows crash reporter's view of one thing: a C++ exception
  thrown where nothing could catch it — inside the window procedure, where an
  event handler on x64 cannot unwind back to `main()`'s `try`/`catch`, or on a
  background thread. Framework 0.3.90 catches the first at the window
  procedure and guards the filer widget's workers; this version does the same
  for UltraFiler's own threads. The subfolder probe that decides which tree
  folders get an expand button, the cloud-storage discovery and the Windows
  program launcher each catch what their work throws, log it (with the folder
  it happened on) and carry on. The probe and the tree's subfolder listing
  also step their directory iterators with the error-code overload: the
  range-for form throws when a read fails part-way through, which a removable
  or network drive can do at any time. An error in an event handler is now
  reported once in a dialog and logged after that; set
  `ULTRACANVAS_DEBUG_LOG` to a file path to capture the operation, file and
  error text if it recurs.

#### 2026-08-31 *1.15.0*
- **UltraFiler keeps its own changelog from here.** Everything up to and
  including this version shipped as part of a framework release and is recorded
  in [`Docs/UltraCanvas/CHANGELOG.md`](../UltraCanvas/CHANGELOG.md) — nothing
  was rewritten or moved, so that history stays where it was published. From
  now on a change to the file manager (`Apps/UltraFiler`) is described here and
  carries this file's version, and UltraFiler no longer moves when the
  framework releases.
- A framework change UltraFiler needs still belongs in the framework changelog.
  Cross-reference it from here when a release depends on it; never describe one
  change in two files under two version numbers.

<!--
Version source of truth: the first line of this file, format
`#### YYYY-MM-DD *x.y.z*`, read by cmake/UltraCanvasVersion.cmake.
-->

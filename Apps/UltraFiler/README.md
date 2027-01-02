# UltraFiler

A Windows Explorer style file manager built entirely from UltraCanvas
components:

This app versions itself: [`Docs/UltraFiler/CHANGELOG.md`](../../Docs/UltraFiler/CHANGELOG.md).

| Area | Component |
|---|---|
| Folder tree (left pane) | `UltraCanvasTreeView` — lazily populated filesystem tree (a curated Home, Cloud Storage, drives / mounted volumes) |
| Folder tabs (window top bar) | `UltraCanvasTabbedContainer` with its pages detached into the folder pane (`SetContentHost`), so the tab strip is the topmost bar of the window and its "+" ends the tab list |
| Folder content (center pane) | one `UltraCanvasFilerWidget` per tab, the active one shown in the tab strip's content host — details / list / thumbnail grids / size bars / treemap views, full file context menu, clipboard and drag & drop interop |
| Detail / preview (right pane) | `UltraCanvasMediaViewer` for a selected file — images, video, audio, PDFs, spreadsheets, 3D models and text files — and a second small-thumbnail `UltraCanvasFilerWidget` showing the content of a selected folder; the two share the pane |
| Path bar | `UltraCanvasBreadcrumb` via the shared `BuildFolderBreadcrumb` helper |
| Split view (two displays side by side) | a second `UltraCanvasFilerWidget` in a pane of the same `UltraCanvasSplitPane`, each display under a header row of a folder-tree `UltraCanvasButton` and its own `UltraCanvasBreadcrumb`; the one folder tree docks into whichever pane's button was pressed |
| Search field | a container holding an `UltraCanvasTextInput` — driving `UltraCanvasFilerWidget::SetNameFilter()` as-you-type — and the in-field **Scan sub folder** `UltraCanvasButton`, which starts the background sub-folder scan whose matches arrive through `ShowFileList()` / `AppendToFileList()` |
| History view | `UltraCanvasTabbedContainer` (Files / Folders / Apps) hosting one small-thumbnail `UltraCanvasFilerWidget` per tab, fed with `ShowFileList()` from `UltraFilerHistory` - what UltraFiler recorded, merged with the system's own recent files (`UltraCanvasFileLoader::ListSystemRecentFiles`, sorted by `UltraCanvasFilerHistory.h` on a worker thread) |
| Favorites view | the same tabbed layout, fed with `ShowFileList()` from `UltraFilerFavorites` (the pinned paths) |
| Panes | `UltraCanvasSplitPane` with draggable splitters |

## Features

- **Tabs:** the tab strip is the topmost bar of the window — above the
  toolbars, browser style — and its tabs name the folder each one shows. The
  **"+" at the end of the tab list** opens an additional tab — on the folder
  the active tab is showing, on the Home folder, or on the Computer page,
  whichever *Settings > Display > New tab* is set to. Every tab has its own folder view, Back /
  Forward history, sort and view settings; tabs can be reordered by dragging
  and closed (the last one stays open). The strip stays visible while the
  History or Favorites view replaces the folder display, so clicking a tab
  returns to browsing it.
  home folder is the exception: its tab reads **Home**, under the home icon,
  rather than the account name the folder is named after — the same name and
  mark the folder tree's Home row and the Computer page's Home tile carry. A
  tab in one of the main user folders — Desktop, Documents, Downloads, Music,
  Pictures, Videos — carries that folder's icon, and keeps it *inside* the
  folder as well, so a tab deep in Downloads still says which of the user's
  places it is in; the nearest one wins where they are nested. The
  **"+" at the end of the tab list** opens an additional tab on the current
  folder. Every tab has its own folder view, Back / Forward history, sort and
  view settings; tabs can be reordered by dragging and closed (the last one
  stays open). The strip stays visible while the History or Favorites view
  replaces the folder display, so clicking a tab returns to browsing it.
- **Navigation:** the row starts with two flat buttons, **Home** (the home
  folder) and **Computer** (the Computer page: the main folders and a card
  per drive). A right-click on a drive's card opens its menu: Open, Open in
  new tab, Open prompt, Copy path, Pin, then **Safely remove** for a USB
  stick, a memory card or an external disk (its volumes unmounted and the
  drive powered off, so it can be pulled out; the tree's row of such a drive
  offers it too), Eject RAM disc for a RAM disc, Configure / Remove drive for
  an FTP server or cloud account, and Refresh drives. Then come Back / Forward history (per tab), Up, Refresh, the Split
  view toggle (see below), clickable breadcrumb path (each segment's dropdown
  lists sibling folders; a right-click offers Open folder, Open in new tab and
  Copy path, beside the segments for the folder shown), folder tree with lazy expansion, and the History
  toggle (see below).
- **The desktop's look.** The window is light or dark as the desktop is -
  Windows' and macOS' light or dark mode, the desktop's theme on Linux - or
  as *Look* on UOS-Settings' Appearance page says, in the desktop's font and
  size, and a change while UltraFiler runs is taken at once. Every surface
  of the window, its dialogs and its tab strips is a role of the framework
  theme (`UltraFilerLook.h`); the drive rows of the folder tree keep the
  colour chosen under Settings > Display.
- **Split view:** the split-screen button in the navigation row (left of the
  clock) shows **two folder displays side by side** in place of the folder
  tree and the single display: the active tab's display on the left and a
  second display on the right, which has a Back / Forward history of its own
  and is in no tab. The two displays are **equal halves**: they are put back
  to the same width when the split view opens, when the preview pane opens
  or closes, when the tree docks or leaves and when the window is resized,
  and the splitter between them can still be dragged in between. Each pane
  carries a **header row** of a folder-tree button and the pane's own path
  bar, which navigates that pane - so the navigation row's path bar is
  hidden while the split view is on. Turning the split view off **retires the
  right-hand display** the way a closed tab's is retired: its background work
  is told to stop and the display is destroyed once it has, so nothing runs
  on behind the hidden pane and the window never waits for it. Turning the
  split view on again makes a new display on the same folder, with the same
  Back / Forward history. The **preview pane** sits under the
  right-hand pane's path bar, beside that display, with a splitter of its
  own; the two displays stay equal beside it. The **tree button** docks the
  folder tree down the left of that display, under its header, and takes it
  away again (also **Esc**); the button is highlighted while the tree is
  docked there. There is one tree, so pressing the other pane's button moves
  it over. A docked tree fits into its pane - the display beside it narrows,
  the other pane keeps its half - and follows and navigates the display it
  sits beside. **The display clicked
  last is the active one** — its header is tinted — and it is what the
  navigation row, the command bar, the search field, the status bar and the
  preview pane act on, exactly as they act on the active tab; clicking a tab
  makes the left-hand pane active again, and the Computer page always opens
  in the left-hand pane. **Files drag and drop between the two displays**:
  released on a folder of the other display they go into that folder, and
  on its empty space into the folder it shows. While they are over it, the
  other display frames the folder they would land in (the whole display for
  its own folder). It is a move, as a drop on a folder of the same display
  is - Ctrl copies, Shift moves, and Settings > Handling > Drag & Drop sets
  the plain drop - and it asks first under the same confirmation (Handling >
  File operations; moves ask by default). The right-hand display's folder
  and the switch itself are saved with the settings (`view.split`,
  `view.split.second.folder`), so the next start opens the pair as it was
  left. Pressing the button again brings the tree pane back as wide as it
  was.
- **Search:** typing in the field filters the shown folder **as-you-type**
  (case-insensitive name filter, no disk walk; the status bar notes the
  filter). A **Scan sub folder** button appears *inside* the search field as
  soon as there is something to search for; it — like **Enter** in the field,
  and like the centered **Scan sub folder** button the folder display shows
  when nothing in the folder matches — scans the current folder and everything
  under it for names containing the text (case-insensitive, up to 20 000
  matches). What was typed comes before the button: its words are shown only
  while they and the whole text fit the field, and turn into an icon where
  they do not - in a narrow window, with a long text, or in a language with
  longer words.
  The scan runs on a worker thread and its matches appear **while it walks**,
  in batches, so the window stays usable and results can be opened before it
  finishes; the status bar counts matches and scanned folders as they come in.
  While a scan runs the in-field button reads **Stop** and ends it, keeping
  what was found. Symlinks and directory junctions are never entered (a
  reparse-point loop cannot make the scan run forever) and hidden entries are
  skipped, as in the folder tree. The matches are displayed in the tab's
  current view mode, with a *Path* column after the name in Details view, and
  the context menu's first entry, **Open path (in new tab)**, opens the
  selected match's folder in a new tab. Clearing the field, editing the query,
  navigating, switching tabs or closing the tab ends the scan and returns to
  the normal folder display. Each tab keeps its own search.
- **Type-ahead:** a letter typed anywhere outside a text field selects the
  first entry in the visible listing whose name starts with it; pressing the
  same letter again walks on to the next such entry (wrapping), Explorer
  style.
- **History:** the clock button in the navigation row replaces the folder tree
  and folder display with the History view — a tabbed container with **Files**,
  **Folders** and **Apps** tabs, each a filer widget in *small thumbnails* mode
  listing the recently used paths (most recent first) instead of a folder's
  content. Files and applications are remembered as they are opened
  (double-click / Enter). A folder is remembered only once **work has been
  done in it** — a file opened there, or something created, pasted, dropped in
  or out, renamed, duplicated, deleted, packed or extracted; browsing through
  a folder does not put it in the list. An entry whose file has meanwhile been
  deleted drops out of the list. One whose drive is not connected - a USB stick
  pulled out, a network drive switched off - is only left out, and is back in
  its place when the drive is.
  **What other programs used is listed too.** A document saved from a word
  processor, a download, a picture a messenger wrote were never opened
  through UltraFiler, so its own record cannot hold them - the system's list
  of recent files does: the Recent folder that Explorer's *Home > Recent*
  shows on Windows, the freedesktop recent-files list (`recently-used.xbel`)
  on Linux, Spotlight's "last used" (Finder's *Recents*) on macOS. The History
  view reads that list in the background at start-up and again each time it
  opens or is refreshed, and shows both as one: newest first, a file both
  know listed once. Files go to **Files**, programs to **Apps**, and the
  folder each of those files lives in to **Folders** - a file used there is
  work done there - while a folder the system merely saw opened stays out,
  as it does when browsed in UltraFiler. Entries whose file is gone are left
  out, and a drive or share that does not answer is asked once, off the UI
  thread. Nothing of the system's list is copied into `history.txt`. Activating a tile leaves the History view
  and shows the entry in the folder display — a folder is opened, a file is
  selected inside the folder it lives in (so the preview picks it up when it is
  media); the context menu's **Open path (in new tab)** opens its folder in a
  new tab instead. Clicking the clock again, **Esc**, or
  any browsing action (navigation, search, a file command) returns to the
  folder view. The lists survive restarts — they are written to `history.txt`
  next to the settings whenever one of them changes, and read back at start-up,
  so nothing is lost if UltraFiler is killed rather than closed. Each list keeps
  the number of entries *Settings > Extras > History & Favorites > Limit of
  entries* is set to (10–1000, 300 by default), counted per section, with the
  oldest dropping off the end; *Settings ▸ Clear History* empties them. The
  system's list is not UltraFiler's to empty - other programs read it - so
  clearing notes the moment instead (a `cleared` line in `history.txt`) and
  the view shows nothing the system saw used before it; what is used
  afterwards is listed again.
- **Edit in UltraPaint / Edit in ArtCreator:** the file context menu has
  **Edit in UltraPaint** right after *Open with* when every selected entry is
  a picture, and **Edit in ArtCreator** when every one is a drawing a vector
  reader of this build takes (SVG, EPS, DXF, CDR, ... - whatever
  `UltraCanvasFileLoader::CanLoadVectorDocument` answers for). Each needs the
  files on the disk (not inside an archive, not on a remote drive) and the
  editor startable - beside UltraFiler, on the `PATH`, or carried by the same
  program (MobilePC). It starts the editor with the files; a copy already
  running takes them (`BuildOpenMenuItems`, the folder displays'
  `openMenuProvider`).
- **Favorites (pinning):** the heart button next to the clock shows the
  Favorites view — the same **Files** / **Folders** / **Apps** layout as the
  History view, but listing what was pinned deliberately instead of what was
  used recently. The file context menu's **Extras** submenu does the pinning:
  its **Pin** and **Unpin** submenus each offer **To Favorites** — acting on
  the selection of the visible view (or, with nothing selected, the folder
  currently shown) — and **To Treeview** (folders only), which pins the
  folder into the folder tree's **Pinned** section, where it navigates like a
  bookmark on click. The entries are check items whose flag shows whether the
  selection is pinned there right now; Pin is enabled while something is
  still unpinned, Unpin while something is pinned. Entries keep the order
  they were pinned in, and drop out when what they lead to is deleted. An
  entry whose drive is not connected - a USB stick pulled out, a network
  drive switched off - stays, greyed out, in the view and in the tree's
  **Pinned** section, and is back the moment the drive is; until then a
  double-click says why it does not open, and its context menu has **Copy
  path** and **Unpin**. The same goes for a file that was deleted while
  UltraFiler was not running: it cannot be told from one whose drive is away.
  Right-clicking the folder tree opens its context menu: **Copy** /
  **Delete** (with confirmation) / **Paste** act on the folder under the
  cursor — Paste only when a folder is under the cursor and the clipboard
  holds files, Delete never on the top-level roots but a remote drive's
  row, where it deletes the drive from UltraFiler (see *Remote drives* below)
  — a **Pin** submenu whose
  **To Treeview** / **To Favorites** flags directly toggle where that folder
  is pinned, and **Unpin** (pinned entries only) removes the bookmark
  without touching the folder. **Refresh** reads the folder under the
  cursor again, with its rows in the tree and every display showing it; on a
  remote drive that means asking the server again. A remote drive's row also
  has **Configure drive**. The pins survive restarts — they are stored
  next to the settings as `favorites.txt` — and *Settings ▸ Clear Favorites*
  empties them (History and Favorites are separate stores).
- **Command bar:** the **New folder ▾** split button — its primary section
  creates a folder (also **Ctrl+F**, and *New > Folder* at the top of the
  file display's context menu), its arrow opens a menu with the same entries
  as the context menu's *New >* submenu (Folder, then Text / Doc /
  Spreadsheet / Bitmap / Vector / Audio / Video); inline rename starts
  automatically, and creating anything first ends the search (field, live
  filter and result display), so the fresh entry is visible — Cut / Copy /
  Paste (system clipboard interop), Rename, Delete (with confirmation),
  view type selection (every entry carries an icon of the layout it
  selects), sort field + direction, video preview mode, Preview toggle.
- **Live folder:** the file display rescans by itself when the folder changes
  behind it — another application saving a file into it, a download finishing,
  a script deleting one. The check runs on a background worker, and the refresh
  waits for any interaction it would interrupt (an open rename editor, a drag,
  a context menu, a file operation and its dialog).
- **Folder views:** the view type and sort order are remembered **per folder**,
  so a picture folder can stay on large thumbnails by date while a source folder
  stays on details by name. Entering a folder puts its own settings back; a
  folder that has none keeps whatever the previous one used. They are stored
  next to the settings as `folderviews.txt` (the 400 most recently entered
  folders) and *Settings > Extras > History & Favorites > Clear Folder views*
  forgets them.
- **Folder tree:** a **Pinned** section on top — above *Computer*, open, and
  shown only while something is pinned — then *Computer* with Home, **Cloud
  Storage** and the drives / volumes below it.
  - **Computer is a page of its own.** Clicking the entry (or *Up* from a
    drive root, or the breadcrumb's leading *Computer* node) replaces the
    folder display with the machine's places: **Folders** — Home and every
    Cloud Storage folder as folder tiles, which open on a double-click and
    carry the usual context menu — and **Drives** — one card per mounted
    volume with a **pie chart of used against free space** (green while there
    is room, amber past 75 %, red past 90 %, the percentage in the middle),
    the drive's name as the button that opens it, *232.9 GB free of 476.2 GB*
    and the mount point. The sizes are read off the UI thread, so a network
    share that stopped answering delays its own card and nothing else, and
    the cards follow mounts and unmounts like the tree's drive rows. The
    status bar sums the drives; Esc, any navigation or a tab switch returns
    to the folder display.
  - **Home** follows *Settings > Display > Home folder*. Curated (the Windows
    default), it lists the user's main folders — Desktop, Documents, Downloads,
    Music, Pictures, Videos — and stops there, so a profile does not spill
    *3D Objects*, *Saved Games*, *Links* and every working folder into the
    tree; *Show all content* (the Linux / macOS default) lists every subfolder,
    with the main folders keeping their icons. The paths come from the platform
    (`SHGetKnownFolderPath`, the macOS home layout, `xdg-user-dirs`), so a
    redirected or localized folder — *Bilder*, a Documents folder moved into
    OneDrive — is the one listed, under its own icon.
  - The **folder display follows the same setting**: curated, showing the home
    folder lists the main folders (wherever they physically live) plus the
    folder's files, and nothing else. **Display > Hidden files** in the context
    menu always reveals the full physical listing — that toggle means "show me
    everything", whatever the setting says.
  - **The home folder says what it is holding back.** While its display leaves
    anything out — the profile's hidden files (`NTUSER.DAT`, the
    profile junctions), the clutter *Display > Ignored files* drops
    (`Sti_Trace.log` and its like) and the subfolders the curation drops — a
    strip across the foot of the file display reads
    *"7 items are hidden here"* and carries a **Show hidden files** button that
    reveals them for that display. Another folder shows the strip only when an
    *ignored* name was dropped there — a setting's doing, which the user has no
    other way of noticing; a folder that merely leaves out its dot names stays
    quiet, as every file manager does. *Settings > Display > Files > Show
    hidden files* is the same choice made permanently, for every display.
  - **Cloud Storage** collects the sync folders this machine actually has —
    OneDrive (personal and every business tenant), Google Drive, Dropbox
    (personal and business) and iCloud Drive — instead of leaving them
    scattered through the profile, and instead of hiding a Google Drive that
    mounted as a virtual drive letter among the real drives. Each provider is
    asked where it put its folder (`UltraCanvas::GetCloudStorageFolders()`);
    the section is hidden entirely when there is nothing to show, and the
    lookup runs off the UI thread, so the window never waits for it. Like the
    drive roots, the cloud roots keep *Delete* disabled in the context menu —
    deleting one would sync the deletion to every other device. The lookup is
    repeated when a volume appears, because a cloud folder can arrive with one
    (that Google Drive mounted as its own drive letter).
  - **The drives follow the machine.** A USB stick, a card, an optical disc, a
    network share or a disk image connected while UltraFiler is running gets
    its row straight away, and loses it again when it is removed — the tree is
    not the start-up snapshot it used to be. The operating system reports the
    change (`UltraCanvasVolumeMonitor`: `WM_DEVICECHANGE` on Windows,
    `/proc/self/mountinfo` on Linux, `NSWorkspace` on macOS), so there is
    nothing polling in the background. A tab left inside a volume that went
    away is moved back to the home folder rather than showing a listing that
    no longer exists, and the status bar says which volume disconnected.
    *Refresh drives* in the tree's context menu runs the same pass by hand.
  - Volumes are looked for where each platform puts them: the drive letters on
    Windows, and `/media`, `/run/media` (both also one level down, for the
    per-user directory udisks creates), `/Volumes` and `/mnt` elsewhere.
    `/run/media` is the udisks2 location on Fedora, RHEL, Arch and openSUSE,
    and `/Volumes` is where every removable volume on macOS lands — neither
    used to be looked at, so on those systems a stick was missing from the
    tree even after a restart.
  - **Linux and Network (Windows).** Two sections after **Computer**, where
    Explorer has them. **Linux** lists the installed WSL distributions
    (`\\wsl$\Ubuntu`); a row is not probed — touching a distribution starts
    it — and its folders are listed when it is opened. **Network** lists the
    computers the Windows network knows for the workgroup or domain, the
    ones that announce themselves through WS-Discovery (as Explorer shows
    them: current Windows, NAS boxes running wsdd) and the servers of your
    own connections; opening a computer lists its shared
    folders (hidden and administrative shares left out) under its row and in
    the folder display, each then an ordinary folder. Typing `\\NAS` into the
    path bar opens that computer the same way, and it is kept in the section
    for next time — a computer on another subnet, which no announcement
    reaches, is always reachable by name. Clicking **Network** looks for computers again.
  - **Phones and cameras.** A phone, camera or media player plugged in over
    USB (MTP / PTP) gets no drive letter, so it was never listed. On Windows
    it now appears under **Computer** — in the tree, with a phone or camera
    icon, and as a card on the Computer page with its used and free space
    (internal storage and SD card together) like a drive's — the moment it
    is plugged in,
    and goes when it is pulled out (a display showing it goes Home). It is
    browsed like a remote drive: folders open from a cache filled by a worker,
    pictures and videos preview, files copy off the phone and onto it by
    dragging them out or in, and rename, delete and new folder work. A locked phone,
    or one left on "charging only", shows a note saying to unlock it and pick
    *File transfer* rather than an empty folder. On Linux, what the desktop
    mounted through GVFS — a phone, a camera, an iPhone, an SMB or SFTP share
    opened in the desktop's file manager — is listed with the drives under a
    readable name (`Google Pixel 8`, `photos on nas`). On macOS an iPhone,
    an iPad or a camera appears the same way through Image Capture —
    read-only: its photos and videos open, preview and copy off, but nothing
    is put on it, and its card shows no free space. macOS has no MTP of its
    own; there an Android phone needs a third-party tool.
  - **Remote drive rows say what they are.** An FTP-family drive's row in
    the tree starts with its protocol, taken from the server address:
    `FTP: Backup NAS`, `FTPS: …`, `FTPES: …` or `SFTP: …`.
  - **A drive can be changed or deleted, signed in or not.** *Configure
    drive* in a drive row's context menu opens the add-drive form filled in
    with the drive's settings - the kind of server fixed, the password field
    empty, which keeps the saved password unless a new one is typed. Saving
    signs in with what the form holds and keeps it only if the server
    accepts it, so a password changed on the server (or a moved server, a
    new port) is mended there; a cloud drive is saved without signing in
    unless *Sign in again* is ticked. The drive keeps its place - open
    folders and pins on it still work - and is read again with the new
    settings. When the server cannot be reached, *Save without signing in*
    appears after the failed sign-in and stores the settings as they are,
    to be tried the next time the drive is opened. *Delete* on the same row,
    after a question, removes the drive
    from UltraFiler: its settings and saved password go, the files on the
    server are not touched, a display on it moves to Home, and an upload or
    download still waiting for it is dropped (the question counts them).
    Both work on a drive that can no longer sign in, which is when they are
    needed.
  - **Refresh asks the server again.** A drive's folders are shown from a
    cache. A folder fetched more than two minutes ago is shown as it was and
    asked for again behind it when it is opened, so leaving a folder and
    coming back shows what another device changed; within the two minutes
    it costs no request. *Refresh* - the toolbar button, a folder row's context menu
    in the tree, or the folder display's context menu (the folder shown, or
    the folder right-clicked) - fetches it again, ahead of anything queued,
    while the files it showed stay on screen: a file added or deleted from
    another device appears or goes.
  - **A file with no preview opens in its program.** Double-clicking (or
    Enter on) a document, a spreadsheet, an archive or any other file on a
    drive that the preview pane does not show fetches it - with its progress
    on the status line, like any download - into UltraCanvas's cache folder
    (`remote-opened`) and opens the copy with the program this computer
    opens its type with. The status line says that changes to the copy are
    not saved to the drive. Opened again while the file on the server is
    unchanged, the same copy opens without a request. A program, a script,
    an installer or a launcher is not started from a drive: a dialog says
    to copy it to this computer first.
  - **A file that is gone says so.** Selecting a picture, drawing, PDF or
    model on a drive fetches it for the preview; when the server answers that
    the file is no longer there - deleted from another device since the
    folder was listed - a dialog says so and the folder is read again, so
    the file leaves the display. A refused sign-in or another refusal that
    will not pass by itself is a dialog too, pointing to the connection log;
    a network that does not answer, or a service that asks to wait, stays a
    note on the status line.
  - **FTP drives work ahead and remember.** Opening a folder on an FTP / SFTP
    drive (*+ Drive*) also fetches its first 24 visible subfolders in the
    background, one level deep. These fetches wait behind anything you ask
    for and do not show in the status line, so opening one of those
    subfolders next shows its contents straight away. When the window
    closes, the drive listings are written to `remote-listings.cache` next
    to the settings (the 512 most recently used folders; only names, sizes
    and dates are stored, never credentials). On the next start a folder
    from that file shows at once and is checked with the server in the
    background when it is opened; a remembered folder is not fetched ahead
    again. Cloud drives (Nextcloud, Dropbox, …) do neither, because
    their providers limit API calls. *Refresh* on a remote folder still asks
    the server directly.
  - **One login per burst.** The drive's requests run one after another on
    one connection: a folder and the subfolders fetched ahead after it are
    one login, not one each, and a server that has refused `MLSD` (vsftpd
    does) is asked with `LIST` from then on rather than refused again on
    every folder. The connection log shows *Using the open connection to
    ... - already logged in* for a request that needed no login. The
    connection is closed once the drive has been quiet for 15 seconds.
  - **Every connection step is shown, and kept.** While a drive is busy the
    status bar shows the step its connection is at — *Connecting to
    203.0.113.7:21...*, *Response: 230 Logged in*, *Command: MLSD* — and,
    for a folder being opened or updated, what it waits for with how long it
    has waited. The folder display itself is not covered: a thin blue bar
    slides along its foot while the folder is fetched, over the files it
    showed before (after an upload, a rename or a delete they stay on screen
    until the update is in, and each file of a batch upload appears as it
    lands), or over an empty area the first time; in the folder tree, a
    drive's folder whose subfolders are being read slides the same bar along
    its own row, and the status bar says what it waits for when you expanded
    it. Every job (opening a folder, an upload, a delete, a
    folder fetched ahead) is recorded in the **connection log**: the round
    button with the network symbol in the bottom-left corner of a folder
    display opens it. It is there only while that display shows a folder on
    a remote drive — FTP / FTPS / SFTP or a cloud drive (in the split view
    each display has its own), sits above the display's info bar, and turns
    red with a count on its corner for the failures not looked at yet. Its
    *Errors* tab is a Markdown report of each failure — the message, the
    error class, the codes (libcurl's error number and the server's last
    reply, or a cloud service's HTTP status), the likely cause, the last
    steps and the diagnostics chain; its *Message log* tab lists every step
    of every connection the way an FTP client does
    (`12:03:04  Response: 227 Entering Passive Mode (...)`). Both are in
    the user's language; what a server or service sent, the commands and
    libcurl's words stay as they came. *Copy* takes
    the tab on show for a mail to whoever runs the server; passwords never
    appear (`PASS ********`). A folder that could not be listed keeps its
    error on the status line. The log is in memory only (the last 200
    connections).
  - **Cloud drives log their requests too.** On a Dropbox, OneDrive, Google
    Drive, Nextcloud, WebDAV or Cloudflare R2 drive the message log lists
    each request the drive makes and the service's answer, with how long it took
    (`Request:  POST https://api.dropboxapi.com/2/files/list_folder`,
    `Response: 409 Conflict - path/not_found (0.31 s)`), when the sign-in
    was renewed or the renewal refused, which page of a long folder is being
    read, and when the service is limiting requests and how long it asks to
    wait. A failure's report carries the service's own reason, its HTTP
    status, the request ID its support asks for, and a likely cause read
    from the status (a 401 asks for a new sign-in, a 507 says the storage is
    full). No access token, password or request body is ever written to the
    log. While the drive works, the status line shows the request short -
    *Request: PROPFIND cloud.example.org/.../erika/Fotos Mai/* - and the log
    keeps the whole address.
  - **Quitting during a transfer asks first.** Closing UltraFiler while an
    upload or a download is running, or waiting its turn, on a remote drive
    asks *An upload is still running — quit anyway?*, naming the file and the
    drive. *Keep UltraFiler open* (the default) changes nothing; *Quit anyway*
    stops the running one where it is and drops the rest, and UltraFiler is
    gone within a second rather than staying in the background until the
    upload is done. A download stopped part way leaves no half a file.
  - **An upload onto a taken name asks first.** A file dropped or pasted
    into a folder on a drive that already holds one of that name is asked
    about the way a local paste is - Keep both (uploaded as "name (2)"),
    Replace, Skip or Stop, with Apply to all - after a fresh look at the
    folder, so a file put there since it was opened counts too. Settings >
    Handling's standing answer applies. The look goes ahead of everything
    queued for the drive, and beside an upload or download in progress on a
    connection of its own, so the question comes in about a second rather
    than when that transfer ends (a server that takes one connection at a
    time has it wait behind the transfer instead). A file still uploading to
    that folder, or waiting to, counts as there.
  - **An FTP upload replaces a file only once it is complete.** An upload to
    an FTP or SFTP drive goes to a hidden part name (`.name.part`) and is
    renamed to its own name when the last byte is in, so the file it
    replaces stays whole until then; what one that did not finish left is
    removed before the next request to the drive, in this session or a later
    one. One that was complete when the connection went, before its rename,
    is given its name by that request instead - replacing the file there if
    it finished within the hour, otherwise beside it as "name (2)". UltraCloud
    does this (`UltraCloudUploads.h`), and its steps are in the connection
    log.
  - **A service that limits requests is waited out.** When a cloud service
    answers that it is limiting requests, the drive waits as long as it
    asks (1, 2, 4 s when it does not say) and asks again, up to three times;
    the status line says what it is waiting for. A wait of more than a
    minute is reported as the failure instead, a folder read ahead is not
    waited for, and closing the window ends a wait at once.
  - **Adding a drive is logged too.** Each sign-in from the *Add a cloud
    drive* or *Add an FTP / SFTP drive* dialog is an *Add drive* session of
    the connection log - the browser sign-in's steps or the FTP commands and
    replies, and the requests that check the account - so a sign-in that
    failed can be read step by step. *+ Drive > Connection log...* opens the
    log when no folder display is on a drive. *Cancel*, or closing the
    dialog or the window, ends a sign-in still waiting for the browser at
    once, and no drive is added.
  - **A rejected sign-in is renewed by itself.** When a cloud service
    rejects the drive's access token before it was due to expire, the drive
    renews it from its stored sign-in and asks again; only when that is
    refused too does it ask for a new sign-in.
  - **Remote files preview too.** A picture, a vector drawing (SVG, DXF,
    CorelDRAW, EPS, ...) or a 3D model (STL, OBJ, ...) selected on an FTP or
    cloud drive is downloaded into `remote-previews` under UltraCanvas's
    cache folder and shown in the preview pane. The copy is kept for two
    weeks after its last use and fetched again if the file changes on the
    server. Files over 64 MB are not fetched for a preview. Video, audio,
    documents and text on a drive are not previewed. A copy being fetched
    never holds the drive up, on an FTP drive or a cloud drive alike: it is
    called off when you ask the drive for anything else (and fetched again
    after that), when the selection moves to another file, and when the
    window closes - also while a cloud service makes it wait out a rate
    limit. A copy that was called off part-way keeps what had arrived, and
    the next fetch of that file continues from there instead of starting
    over (FTP's REST, an HTTP Range; a server that cannot continue sends the
    whole file). A partial copy is kept for a day, and 256 MB of them at
    most - the newest first; the cache's sweep removes the rest.
  - **RAM discs.** *+ Drive > RAM disc...* asks for a name and a size and
    creates a disc in memory (VirtualFS's RAM disc API, wrapped by
    `UltraFilerRamDisks`), which then opens in the folder view and gets a row
    under **RAM Discs** in the tree. The sizes offered stop at what the
    machine can give right now. What the size means depends on the platform,
    and the dialog says which: on macOS (`hdiutil ram://`) and on Windows with
    ImDisk installed the memory is reserved when the disc is made; on Linux
    every disc is a private directory on the `/dev/shm` tmpfs, which uses
    memory only as files are written, so the size is checked against what is
    free but not enforced; on Windows without ImDisk the disc is a folder in
    `%TEMP%` on the system drive, wiped on eject, with no size of its own - it
    holds what that drive has room for - so the dialog asks for its name alone,
    its row says *on disk*, and its card on the Computer page says *No size of
    its own* rather than showing the system drive's pie. A disc stays until it
    is ejected — *Eject RAM disc* in its row's context menu, after a question
    naming it — or the machine restarts, and one left by an earlier run is
    found again at start-up. Its row keeps *Delete* disabled like the other
    roots; tabs inside a disc move to Home when it is ejected.
    `UltraFiler --ram-disc` (UltraDesktop's RAM disc button) opens the first
    disc mounted, or the *New RAM disc* dialog when there is none.
- **Archives:** packing and unpacking run in the background behind a progress
  window: a ring with the percentage, the file being handled and Cancel.
  Cancelling a pack removes the half-written archive; cancelling an unpack keeps
  what it already wrote.
- **Programs inside archives:** a double-click on a program inside an archive
  (or *Extract and Run* in its context menu) unpacks the archive into a
  temporary run folder — on a RAM disc when one with room is mounted — and
  starts the program there, with the files that came with it beside it. The
  folder is deleted once the program, and whatever it started, has ended; one
  left behind because UltraFiler closed first is removed at the next start.
  On Windows that covers `.exe`, `.com`, `.bat`, `.cmd` and `.msi`, and a
  downloaded archive's "from the internet" mark is carried over so
  SmartScreen still checks the program; on Linux and macOS, entries the
  archive marks executable and AppImages.
- **File display:** everything `UltraCanvasFilerWidget` offers — sortable
  Details columns, thumbnail grids with async decoding, the size-bar and
  treemap views, hover icon menu, selection info bar, archive browsing
  (VirtualFS), compress / extract, drag & drop to and from other
  applications. Dropping dragged files onto a folder shown in the view moves
  them there; *Settings > Handling > Drag & Drop* switches that to copying.
  Ctrl at the drop always copies and Shift always moves. A move asks before it
  is carried out — a drag is easy to start by accident — which the same
  settings page turns off, or extends to copies. A move takes the
  dragged files out of the selection first, so the preview lets go of the file
  before it is renamed away.
- **Preview:** selecting a single previewable file shows it in the preview
  pane; double-click / Enter opens it there too. **Clicking a folder shows
  that folder's content in the same pane** — a small-thumbnail folder
  listing instead of a file preview, so a folder can be peeked into without
  leaving the one on display. The peek is live: **opening a subfolder in it
  (double-click or Enter) takes the whole window one level down** — the
  folder display moves to the folder the pane was showing, with the opened
  subfolder selected in it, and the pane shows the opened subfolder. The
  path bar, Back / Forward and the folder tree follow the folder display as
  for any navigation (the tree also scrolls its newly selected folder into
  view), so they always say where the pane is looking: one level below the
  folder on display. Opening another subfolder in the pane
  repeats the step, and **Back** undoes one. (An archive opened in the pane
  is browsed in the pane, as the folder display does not preview archives.)
  A file activated in it opens with its OS default
  application (a picture, audio file or video with UltraViewer), files can be dropped into it, and its context menu offers
  the usual file commands (only the hover icon menu stays off). Selecting
  more files with **Ctrl** held (Ctrl+click, a Ctrl marquee, Ctrl+A) leaves
  the pane as it is, so the window does not rearrange itself while a
  multiple selection is gathered; the next selection made without Ctrl
  updates it. While
  nothing previewable is selected the pane folds away, so the folder
  display always gets the whole width — the Preview toggle only enables /
  disables the feature, and **Esc** closes an open preview (turning the
  toggle off). The pane takes its width from the folder display only, so
  the folder tree and its splitter never move when the preview opens or
  closes; the width the pane is dragged to is restored on reopen, and the
  selected file is kept scrolled into view when the narrowed folder display
  would cut it off.
  The viewer provides zoom, rotation, color adjustments, slideshow, and
  per-kind views for documents, spreadsheets, models, audio and video.
  **Zooming the previewed file** - a PDF or another document shown as pages,
  a picture, a drawing: the **mouse wheel** over it zooms about the pointer,
  and so does **Ctrl+wheel**; over a PDF, **Shift+wheel** scrolls the page
  and turns pages at its edges. A touchpad's two-finger scroll zooms by
  how far the fingers moved on Windows, macOS, Wayland and the web, and on
  X11 in steps down to a third the size of a wheel notch's. The zoom reached stands at
  the right of the bar under the preview, beside Details. From the keyboard, **Ctrl++**
  and **Ctrl+-** step in and out and **Ctrl+0** goes back to the fit (Cmd on
  a Mac), wherever the focus is - it stays in the file display after the
  click that selected the file. Once the preview has been clicked into, the
  bare **+** / **-** / **0** / **1** (actual size) work as well, and are not
  taken for the file display's type-ahead.
  A file with real transparency - an alpha channel that is used, or a vector
  document (SVG) - shows a strip of backdrop colours right under the picture:
  greys and colours to click, and the checkered swatch to go back to the
  transparency pattern. What is picked there is saved, so the next preview
  opens with it; the strip is the only place this is set.
  While the preview is enabled, **deleting the previewed file selects its
  neighbour** (the next entry, or the previous one when it was the last), so
  the pane moves on to that file instead of folding away and snapping the
  folder display back to full width. The hover icon menu's Copy / Cut /
  Rename / Delete buttons act on the entry under the cursor without selecting
  it, so pressing one never re-targets or pops open the preview.
- **Video preview mode:** the command bar "Video" dropdown selects how a
  selected video plays in the preview: *Autoplay* (full playback with
  sound, the default), *5 s clip* (a five-second muted preview in the
  `UltraCanvasAlbum` hover style, then pause) or *Still image* (paused
  first frame).
- **Pictures, audio and video open in UltraViewer:** double-click / Enter on
  one of them starts UltraViewer with it (a running UltraViewer shows it in
  place of what it showed), ahead of everything below. UltraViewer is looked
  for next to UltraFiler, beside its app bundle on macOS, and on `PATH`; when
  it is not there - or the file is inside an archive or on a remote drive -
  the file opens the way any other file does, and the status bar says why.
  *Settings > Handling > Opening files* switches it off.
  **A drawing program's own document is not a picture.** A Xara, CorelDRAW,
  Illustrator or CAD drawing (`.xar`, `.cdr`, `.ai`, `.dwg`, `.dxf`, `.odg`,
  ...) and a layered image (`.ucd`, `.psd`, `.xcf`, ...) are worked on, in
  the program they belong to: with *Start the registered program* chosen (the
  default on Windows) a double-click starts the program this system has
  registered for the file, as Explorer does, and UltraViewer shows it only
  when nothing is registered. The vector formats that are pictures - SVG,
  the Windows metafiles, EPS / PostScript - stay with UltraViewer. With
  *Show it in the preview* chosen, UltraViewer takes drawings as before
  (`UltraFilerOpenRules.h`).
- **Open files:** double-click / Enter either starts the program this system
  has registered for the file, exactly as a double-click in Explorer or the
  Finder does, or shows the file in the preview pane —
  *Settings > Handling > Opening files* chooses, and it ships set to the
  registered program on Windows and to the preview on Linux and macOS. A file
  type nothing is registered for is previewed whichever is set, so a
  double-click never comes to nothing; a file that cannot be previewed always
  goes to the system (`UltraCanvasFileAssociations`), and on Windows a type
  with no program behind it puts up the shell's own "How do you want to open
  this file?" chooser, again as Explorer does. **Open with >** is the first
  entry of the context menu, and
  clicking it does the same as a double-click — opens the selection with the
  default application; its submenu lists all registered applications for the
  selection (default first, with icons) plus **Other application…**, a
  file-dialog picker. Launches are detached, so closing UltraFiler leaves the
  opened applications running. The application lists
  are prewarmed in the background while a folder is shown, so the menu opens
  without any lookup delay.
- **Status bar:** entry count of the folder, selection count and summed size.
- **Folder icons:** the main user folders — Desktop, Documents, Downloads,
  Music, Pictures and Videos — are shown with icons of their own instead of
  the generic folder shape, in the file display and in the folder tree alike.
  **Extras > Set folder icon** gives *any* folder a picture of the user's
  choosing: it opens the file dialog filtered to the image formats the build
  can read, and converts the chosen file to a QOI icon kept in the config
  directory (`~/.config/UltraCanvas/UltraFiler/foldericons`), so the icon survives the
  original being moved or deleted. It is drawn everywhere the folder appears —
  every tab, the folder preview, the History and Favorites lists, the tree row
  and its Pinned bookmark — and beats the built-in icon of a main user folder.
  **Extras > Remove folder icon** takes it away again.
- **Extras > Find text…** (in the file context menu's Extras submenu): lists
  every file in the shown folder and its sub folders that contains a text.
  The dialog asks for the text, **In files named** — file-name patterns such
  as `*.cpp; *.h` (`*` any characters, `?` one; separated by `;`, `,` or
  blanks; empty for every file; the case of the name does not matter) — and
  **Match case**. The dialog remembers its last entries until UltraFiler
  closes. Results land in the same result display the search field's
  *Scan sub folder* fills, while the walk goes on; the status bar names the
  text, the patterns and the case option and counts the files found and
  read, and the field's *Stop* button ends it. Without *Match case* the
  comparison ignores the case of ASCII letters; other characters match
  exactly (UTF-8 bytes). Links, binary files (a NUL byte in the first 8 KB)
  and files over 64 MB are skipped, and so are hidden entries unless the
  display shows hidden files. Local folders only — the
  item is disabled on a remote drive and in the History, Favorites and
  Computer views.
- **Extras > Export > Folder content / Folder tree content / Folder tree as
  CSV** (in the file context menu's Extras submenu): writes a folder out as
  text and opens it in a text window with **Save…** and **Close**. The folder is the selected
  one, or the shown folder while nothing is selected; the items are disabled
  for any other selection, on a remote drive and inside an archive.
  *Folder content* lists what the folder holds — name, size (`<DIR>` for a
  folder) and modification date in aligned columns, folders first — with a
  count and the total size at the end. *Folder tree content* draws the
  folder and everything below it with line characters, the way the `tree`
  command does (`├──`, `└──`, `│`), folders marked with a trailing `/` and
  each file followed by its size (`notes.txt  (1.2 KB)`), and ends with the
  number of folders and files and the files' total size. Links and junctions are shown
  with their target (`name -> target`) but never entered, a folder that
  cannot be read says so in its place, hidden entries are left out unless
  the display shows hidden files, and a tree stops after 200 000 entries.
  The text is built in the background — the window says *Reading …* until it
  is ready — and closing the window stops it. The text is shown in a
  fixed-width font and can be edited before **Save…** writes it (UTF-8) to
  a file of your choosing, proposed as `<folder> - content.txt` /
  `<folder> - tree.txt`. Several export windows can be open at once.
  Two checkboxes along the bottom of the window choose what is shown besides
  the names: **File size** and **Date** (the modification date). Changing
  one writes the text again at once from what was already read — the folder
  is not walked a second time — and replaces any edit made in the text. In
  the listing they add or drop the *Size* and *Modified* columns and the
  total size; in the tree they put the size of a file and the date of any
  entry in brackets behind its name (`notes.txt  (1.2 KB, 2026-09-30 18:03)`);
  in the CSV they add or drop the *Size* and *Modified* columns. The listing
  and the CSV start with both ticked, the tree with *File size* only. The
  CSV window has a third checkbox, **Add text marker** (off at first): it
  puts a `'` in front of every path (`'C:\Users\…`), the spreadsheet's
  mark for "this is text", so the path is shown as written instead of being
  read as something else.
  *Folder tree as CSV* writes the same walk as a table for a spreadsheet:
  a `Name;Path;Type;Size;Modified` header and one row per folder and file,
  each folder followed by its content. *Type* is `Folder`, `Link`, or the
  file's extension in capitals (`PDF file`; `File` without one); *Size* is
  in plain bytes, empty for folders; *Modified* is local time as
  `YYYY-MM-DD HH:MM:SS`. Fields are separated by `;`, and a field holding a
  `;`, a comma, a quote or a line break is quoted (RFC 4180 quoting). There
  is no heading, and a tree over 200 000 entries ends without a note, so the file stays a clean table. **Save…** proposes
  `<folder> - files.csv` and writes it with CRLF line ends and a UTF-8 byte
  order mark, so Excel opens non-ASCII names correctly. The semicolon is
  what a spreadsheet set up for a decimal comma expects (German Excel opens
  the file with a double-click); one set up for `,` asks for the separator
  in its import dialog. All of these texts are in the user's language - the
  column names, *Type*'s words, the counts, the proposed file names - while
  the dates keep the form shown here in every language.
- **Extras > Open prompt** (in the file context menu's Extras submenu):
  starts the operating system's command line program
  in the folder of the active tab, detached from UltraFiler (closing the file
  manager leaves the terminal running). Without configuration it uses the
  platform default — `%COMSPEC%` (cmd.exe) on Windows, Terminal.app on macOS,
  `$TERMINAL` or the first installed terminal emulator on Linux.
- **Extras > Open location** (in the file context menu's Extras submenu):
  opens the folders a user is sent to and cannot easily find. Every entry -
  a folder of the list, a typed location, a *Recent* one - opens in a new
  tab, so the active tab stays on its folder. The list is built per platform
  (`UltraFilerLocations.h`), in two blocks:
  - *UltraCanvas*: **Crash dumps** (`%LOCALAPPDATA%\UltraCanvas\CrashDumps`,
    or `ULTRACANVAS_CRASH_DUMP_DIR`; Windows only, where the crash reporter
    writes minidumps), **Settings**, **UltraFiler settings** and **Cache**.
  - *System*: application data, temporary files, the system's crash reports,
    logs, startup programs, programs, fonts and the network configuration.
    On Windows that includes `%LOCALAPPDATA%\CrashDumps`, the WER report
    archive and the Start menu's Startup folder; on macOS
    `~/Library/Logs/DiagnosticReports` and `~/Library/LaunchAgents`; on Linux
    the XDG folders, `/var/crash`, `/var/lib/systemd/coredump` and
    `~/.config/autostart`.

  A folder that does not exist is listed disabled: "no crash dumps yet" is
  an answer too. Hovering an entry shows the full path it opens, disabled
  ones included; a *Recent* entry shows what its variables expand to.
  **Enter location…** (also **Ctrl+L**, wherever the focus is) asks for a
  folder or file:
  - It expands `%VAR%` on Windows (`%LOCALAPPDATA%\UltraCanvas\CrashDumps`),
    `$VAR` / `${VAR}` on macOS and Linux (`$XDG_CONFIG_HOME/autostart`), and
    a leading `~`. Each convention applies only on its own system: `$` is
    part of a Windows name (`\\server\C$`), `%` of a Linux one.
  - It strips the quotes "Copy as path" puts around a path. A relative path
    is read from the folder on screen, and a file opens its folder with the
    file selected.
  - When nothing is there, the message shows the path the text expanded to,
    so a variable that is not set stands out.
  - The last ten locations that opened are kept as typed (variables
    unexpanded) in the submenu's *Recent* block, with **Clear recent
    locations**. The dialog starts with the newest.

## Settings

The **Settings > Settings...** menu entry opens the settings window: a tree of
pages on the left, the selected page on the right. Its top level is the three
sections — *Display*, *Handling*, *Extras* — and the window opens with all
three closed, on a start page saying what each holds. Every page reads the same
way: a title, one line saying what the choice is about, the controls, and the
notes explaining the setting set apart in a tinted block at the foot of the
page. A page's *Restore default ...* button sits at the left end of the
window's bottom bar, opposite *Close*. Clicking a section opens it and moves on
to its first page, since a section has no page of its own. Every change applies
to the running application immediately and is saved to the config file in
UltraFiler's folder of the shared UltraCanvas settings folder
(`~/.config/UltraCanvas/UltraFiler/config.ini`,
`%APPDATA%\UltraCanvas\UltraFiler\config.ini`,
`~/Library/Application Support/UltraCanvas/UltraFiler/config.ini`). A folder
from before 1.72.4 (`~/.config/UltraFiler` and the like) is moved there, whole,
the first time the new version runs.

| Page | Setting |
|---|---|
| Display > Display mode | Whether UltraFiler is light or dark: **As the system says** (the default) follows the desktop - and UOS-Settings' Look page - and switches with it while UltraFiler runs; **Light mode** and **Dark mode** keep it in that look whatever the desktop says, with the desktop's accent colour, fonts and high contrast still applied. The change shows at once, in the main window and in an open settings window. Stored as `display.mode` (`system` / `light` / `dark`) |
| Display > Treeview | The folder tree's colours: the row background of the drive entries and the highlight of the selected folder, each picked with `UltraCanvasColorPicker`. And its width: **Auto** (the default) fits the tree to the rows it shows, 10 px wider than the longest, and fits it again as branches open and close and drives come and go - up to 600 px, never squeezing the file display below its minimum, and following the window as it is resized; **Fixed width** keeps it at the pixels set beside it (100–600, 280 to start with). Dragging the divider still resizes the tree for the moment |
| Display > Tab style | How the window's tab strip draws its tabs, picked from the framework's designs (`UltraCanvasTabDesign`), each shown by an example strip: **Filled capsule**, the open tab a capsule in the accent colour; **Outlined capsule** (the default; "Modern" until 1.107.59), the open one white with an accent outline and the others plain text until the pointer is over them; **Boxes**, every tab outlined and the open one tinted; **Line below** (was "Simple modern"), flat tabs with an accent line under the open one; **Line above**, the same with the line over it; or **Rounded tabs** (was "Classic"), joined to the page. A settings file with one of the three old names keeps its look. The choice dresses every tab strip UltraFiler shows - the window's own, the History and Favorites views' and the Connection log window's - and shows at once on the open window; the tabs behave the same under all of them |
| Display > New tab | **Display options** — what the **"+"** at the end of the tab strip opens: **Show current folder** (the default), **Show Home folder**, or **Show Computer** (the Computer page, with the Home folder behind it in the tab). Only the "+" follows this; a tab opened on a named folder — the containing folder of a search result, an entry of the History or Favorites view — still opens on that folder |
| Display > Home folder | What the Home folder shows, in the folder tree and the file display alike: **Show all content**, or **Show only predefined folders** (Desktop, Documents, Downloads, Music, Pictures, Videos, resolved through the platform). Defaults: curated on Windows — a profile there carries a dozen system folders — show all on Linux and macOS |
| Display > Files | **Show hidden files** — whether the file displays list what the platform calls hidden: a dot name everywhere, the hidden attribute on Windows (`NTUSER.DAT`, the profile junctions), the hidden flag on macOS. Off by default, as every file manager ships. It is what each folder display *starts* with: one display can still be switched on its own (its **Display > Hidden files** context-menu entry, or the Home folder's **Show hidden files** button) without changing the setting. Showing hidden files also shows the Home folder whole, whatever *Display > Home folder* says; the folder tree leaves hidden folders out either way |
| Display > Ignored files | **Hide known clutter files** — the built-in pattern list (`Sti_Trace.log`, `desktop.ini`, `Thumbs.db`, `ehthumbs.db`, `ntuser.dat*`, `ntuser.ini`, `.DS_Store`, `._*`, `.Trash-*`, `.directory`), each switchable on its own — plus **own patterns** typed into the field below it (globs: `*` any run, `?` one character, matched ignoring case), and whether they apply **only in the Home folder** (the default) or **in every folder**. This is what leaves out the clutter no hidden-file setting can reach, because the system gave it an ordinary unhidden name. Nothing is moved or deleted: an ignored file is only left out of the display, a search still finds it, and *Show hidden files* brings it back |
| Display > File icons | Whose icons the file display draws for a file that shows no picture of its own: **Host OS icons**, what this desktop draws for the type (the shell's icons on Windows, Finder's on macOS, the installed icon theme's on Linux and BSD), so a folder listing looks like the rest of the desktop — the default since 1.67.0 — or **UltraFiler simple**, the drawn folder shape and the coloured sheet with the extension on it, the same on every platform and what releases before 1.67.0 drew. A system with no desktop to ask (WebAssembly, Android) draws the simple icons either way. Either way a file that shows a thumbnail of its own content keeps showing it, and a program or shortcut keeps the icon it carries inside itself. A type this system has no icon for keeps the simple one, and so does every icon until its lookup lands — the display never waits for the host. With host icons on, a folder is drawn with the system's folder icon, so the pictures inside it no longer peek out of it |
| Display > PDF Inventory | **PDF-Inventory thumbnails width** — how wide the page thumbnails beside a PDF shown in the preview are: a fixed width in pixels (a slider from 32 to 120 px, 56 px by default) or a share of the preview's own width (5–40 %, 25 % by default), so the inventory grows with the window. Moving either slider selects its mode |
| Handling > Drag & Drop | **Drop on folder** — whether dragging files onto a folder of the file display moves them (the default) or copies them. Ctrl at the drop always copies, Shift always moves. **Confirmation** — whether the drop asks before it is carried out: **Always**, **Only when files are moved** (the default) or **None**. The question names how many entries are about to be moved or copied and into which folder; files dragged in from another program are copies, so only *Always* asks about those |
| Handling > Opening files | **Double-click (or Enter) on a file** — **Start the registered program**, the way Explorer and the Finder do (the default on Windows), or **Show it in the preview**, keeping the file inside UltraFiler (the default on Linux and macOS). A file type this system has no program for is previewed either way, so the setting never turns a double-click into nothing happening; a file that cannot be previewed always goes to the system, and the context menu's *Open with* starts a program whichever is set. Above the two, **Open pictures, audio and video in UltraViewer** (on by default) sends those to UltraViewer first; a drawing program's own document - a `.xar`, a `.cdr`, a CAD drawing, a layered image - is not among them when *Start the registered program* is chosen and a program is registered for it: that program starts |
| Handling > Protected files | **Forget passwords after** — how long UltraFiler may go without a key press, click or mouse movement before the preview forgets the passwords its **Unlock** was given and shows a file it unlocked locked again: a slider from *Never* to 120 minutes, 10 by default. Locking the screen forgets them at once whatever is set; *Never* leaves only that |
| Extras > Open prompt | The command line application started by **Extras > Open prompt** |
| Extras > History & Favorites | **Limit of entries** — how many entries each of the History view's three lists keeps: a slider from 10 to 1000, 300 by default. The limit counts *per section*, so Files, Folders and Apps each keep that many and a day of opening documents cannot push the remembered applications out. Lowering it takes effect at once — the oldest entries past the new limit are dropped and `history.txt` rewritten, not left on disk until some later restart. The limit is the view's, so it also bounds what is shown of the system's own recent files. Also clears the recently-used lists (and hides what the system's list held until then - that list itself is left alone), the pinned entries, and the per-folder view settings |

On the *Open prompt* page the folder button next to the path field opens the
file dialog filtered to applications (`*.exe`, `*.com`, `*.bat`, `*.cmd` on
Windows, `*.app` on macOS, all files on Linux); the chosen program lands in the
field and **Save app** stores it. **Use system default** clears the setting so
the platform's own command line program is used again, and **Test** starts the
program in the field right away to check the path.

## Usage

```bash
UltraFiler                  # opens the home folder
UltraFiler /path/to/folder  # opens a specific folder
UltraFiler Docs Pictures    # opens each folder in a tab
```

One UltraFiler runs per user. Starting it again while it is running opens the
folder in a new tab of the running window (a tab that already shows it is
switched to; a file opens its folder) instead of starting a second copy, and a
start without a folder brings the window forward.

## FAQ

**Can UltraFiler access iCloud?** Yes. It shows the iCloud Drive folder once
Apple's own software has synced it onto the computer:

- On **macOS**, it finds the iCloud Drive folder in your home folder (under
  `~/Library`) and lists it under **Cloud Storage** in the sidebar.
- On **Windows**, it lists the `iCloudDrive` folder in your user profile, which
  is there only if Apple's iCloud for Windows app is installed and signed in.
- On **Linux**, there is no iCloud entry, because Apple does not make an iCloud
  app for Linux.

The folder is browsed like any other, and Apple's software syncs the changes.
UltraFiler does not sign in to iCloud itself: Apple offers no public iCloud
Drive interface an app could sign in to, so UltraCloud has no iCloud account
type.

## Building

Built by the top-level CMake project when `BUILD_ULTRAFILER_APP` is `ON`
(the default):

```bash
mkdir build && cd build && cmake .. && make UltraFiler
```

On Linux, `make install` also places `UltraFiler.desktop` in
`share/applications` and the app icon in the `hicolor` icon theme. That puts
UltraFiler in the application menu and registers it as a file manager
(`Categories=...FileManager`, `MimeType=inode/directory`): a desktop without
another one opens folders in it, and so does *Open folder* in the other
UltraCanvas applications, with the file you were viewing selected. The
portable package registers it with `./add-to-menu.sh`. Where another file
manager is the default, it stays
so until you change it:

```bash
xdg-mime default UltraFiler.desktop inode/directory
```

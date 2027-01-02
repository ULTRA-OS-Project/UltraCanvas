#### 2027-01-02 *1.0.22*
- **UltraViewer quits in the usual order when the system tells it to (Linux),** at a
  logout for example. It left from inside the signal's handler, where a program
  can crash or hang.

#### 2026-12-16 *1.0.21*
- **A program that starts UltraViewer with a picture can ask whether it is
  on show.** `UltraViewerWindow::ShownImageSize` says whether the viewer
  shows that picture, decoded, and its size - what MobilePC logs after handing
  UltraViewer a picture. Nothing changes in UltraViewer itself.

#### 2026-12-12 *1.0.20*
- **A theme of its own: System, Light or Dark.** A Theme row in the settings dialog behind the viewer's gear. System follows the desktop, Light and Dark hold for UltraViewer alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-10 *1.0.19*
- **Full screen.** The new button beside the slideshow controls, **F11**, or
  *Display > Full screen* in the menu a right-click on the picture opens
  shows the file alone on the whole screen, without the bars. **Escape**
  ends it. The right-click menu also browses, starts and pauses the
  slideshow, and zooms.
- **The slideshow button turns into a pause button while the slideshow
  plays**, and a click on the picture pauses it.
  (Framework: the Media Viewer's full screen and context menu.)

#### 2026-12-06 *1.0.18*
- **Print.** The printer button next to *Open*, or **Ctrl+P**, prints the
  picture as it is shown (with its adjustments, turn and mirror), a drawing,
  a PDF, a Word / OpenDocument text document or a presentation. A picture
  fills the page it prints on, turned to suit it. A presentation prints one
  slide per page and leaves out hidden slides. A PDF opened with its password
  prints too, from the pages you unlocked. The button is greyed for videos,
  sounds, 3D models and the other kinds UltraViewer cannot print yet.
  (Framework: the Media Viewer's *Print*.)

#### 2026-12-02 *1.0.17*
- **Auto-replay.** The repeat button beside Slideshow plays the whole list
  and starts it again at the front - videos and sounds move on when they
  end - and UltraViewer remembers it (`playback.autoreplay` in its
  settings). With it off, the slideshow stops on the last file.
- **Details say only what is in the file.** An SVG shows its own size and
  units, view box, the program that made it and its metadata, not the
  rendering's channels and 72 dpi; a file without metadata has no Metadata
  section; a GIF says whether it has a transparent colour.
- **A sound shows what it is.** Details lists its length, sample rate,
  channels, bit depth or bit rate, encoder and its tags - title, artist,
  album, track, genre, the cover - and the bar under the player reads
  "Artist - Title · MP3 192 kb/s 44.1 kHz Stereo · 3:45".

#### 2026-11-26 *1.0.16*
- **PowerPoint 97-2003 decks.** A `.ppt` (and a `.pps` show or a `.pot`
  template) shows its slides, its outline with **O** and its slide show with
  **F5**, like a `.pptx` or an `.odp`; the desktop entry offers UltraViewer
  for them.

#### 2026-11-20 *1.0.15*
- **A presentation shows its slides, and has a slide show.** A `.pptx` or
  `.odp` opens as its slides - drawn with their fonts, pictures, tables,
  charts and SmartArt - with the thumbnail strip, zoom and search, the
  speaker notes of the slide shown on the info bar. **F5** starts a
  full-screen slide show from the first slide, **Shift+F5** from the one
  shown; the arrows, Space and Page Up / Down move through it, **Escape**
  ends it. **O** shows the outline of the slides instead, and back.

#### 2026-11-19 *1.0.14*
- **Presentations open: `.pptx` and `.odp`** (and `.pptm`, `.ppsx`, `.ppsm`,
  `.potx`, `.potm`, `.otp`, `.fodp`) as the outline of their slides - each
  slide's number and title, its bullets, tables, pictures' descriptions and
  speaker notes - through the framework's media viewer. A password-protected
  deck shows *password-protected* and the **Unlock** button, as a protected
  PDF does; its password is kept for the folder like theirs.
- UltraViewer is offered under *Open with* for decks: the desktop entry's
  MimeType, the macOS bundle's document types and the Windows package's file
  types name them.
- A deck's tables span the view instead of a hundred pixels, their header
  words no longer broken over two lines (the framework's Markdown view).
- The **Unlock** dialog shows the Unlock button's lock centred above the
  password field (the framework's dialog), in the light and the dark look.

#### 2026-11-15 *1.0.13*
- **An SVG or another drawing can be saved** - as SVG, PDF, EPS, DXF and
  the other vector types, or as any bitmap type at any size; on Windows an
  SVG had no Save at all. **A sound can be saved** as WAV, MP3, FLAC, Ogg
  Vorbis or Opus. The toolbar's zoom, rotate, mirror, curves and slideshow
  icons are as large as the others, and the Save dialog's *Settings* text
  is no longer larger than its fields (see the framework changelog).
- **A video can be saved in another type.** UltraViewer registers VideoFX's
  converter at start-up (`VideoFX_RegisterWithFileLoader`, where VideoFX is
  built), so the toolbar's *Save as* is there for a film the player opened
  and offers every container this build's FFmpeg writes - MP4, MOV,
  Matroska, WebM, AVI. The conversion runs behind a progress ring with
  Cancel; see the framework changelog.

#### 2026-11-03 *1.0.12*
- **Started with a file, the window appears at once**, showing a turning ring
  and the file's name instead of waiting for the folder to be read - and
  never *No media*, which is now only for a viewer started with nothing
  (`OpenFileWhenShown` and its kin, see the framework changelog). A second
  start's files are shown the same way.
- **The window title names the file on show**: `<file> - UltraViewer
  <version>`, following the arrow keys.

#### 2026-10-27 *1.0.11*
- **A CorelDRAW, Xara, DXF or DWG file shows the drawing.** UltraViewer
  registered none of the framework's format plugins, so a CDR showed only the
  small preview bitmap stored inside it, a DXF or DWG nothing, and a 3D model
  opened only as STL. It now links `UltraCanvasAllFormats`, as UltraFiler
  does, and every format plugin the build produced is registered before
  `main()`: drawings open in the vector view, sharp at any zoom, and the 3D
  formats of the Models plugin open in the 3D view.

#### 2026-10-20 *1.0.10*
- **Password-protected files open with their password.** A protected PDF or
  UltraCanvas layered image (`.ucd`) shows an **Unlock** button in the bar at
  the bottom (and a lock in the toolbar; Enter does the same): it asks for the
  password, again if it is not right, and then shows the file - the PDF with
  all its pages, the image at full size. Until then a `.ucd` shows its
  thumbnail and a PDF a note saying it is protected. Browsing a folder never
  asks on its own, and a password once given is kept while the folder is
  browsed: going back to the file - or on to another one there with the same
  password - shows it without asking again; opening another folder forgets
  it (framework changelog, pending entry `media-viewer-unlock`).
- **Passwords don't outlive you stepping away.** When the screen locks - or
  UltraViewer has had no key or mouse input for ten minutes - the passwords
  it kept are forgotten, and a file shown unlocked goes back behind its
  Unlock button. A file opened with its password says so: *unlocked* beside
  *PDF* (or *UC DOCUMENT*) in the bar at the bottom, and in the Details
  (framework changelog, pending entry `session-lock`).
- **Settings: how long before the passwords are forgotten.** A gear at the
  right end of the bottom bar opens UltraViewer's settings, where *Forget
  passwords after* takes 1 minute to 2 hours, or *Never* (the screen lock
  still forgets them). The choice applies at once and is kept in
  `UltraViewer/config.ini` of the UltraCanvas settings folder.
- **The viewer's own notes are dark.** What it says about a file it shows no
  picture of - a `.ucd`'s summary, a protected PDF's note - was printed on a
  white page in the dark window; it is in the viewer's colours now, laid out
  like the Details panel.
- **PDFs show every page again.** A PDF had been shown as a picture of its
  first page; it opens in the PDF view again, with the page strip and page
  zoom.
- **A layered `.ucd` image shows whole.** Its layers are drawn at full size
  instead of the small thumbnail stored in the file (pending entry
  `media-viewer-layered-ucd`).

#### 2026-10-20 *1.0.9*
- **A .txt shows what it holds.** A text file whose name names no language
  (`.txt`, `.text`) is shown as the language its content is written in - a
  Python snippet saved as `notes.txt` is highlighted as Python, a Markdown
  `README.txt` is rendered - and stays plain when it is prose. Framework:
  `UltraCanvasMediaViewer` with `DetectLanguageFromContent` (framework
  changelog: `detect-language-from-content`).

#### 2026-10-19 *1.0.8*
- **One compact toolbar.** The two toolbar rows at the top are one row now,
  with smaller, flat icons, so the picture gets the room back. The Details
  (info) button is gone from the toolbar; the one at the bottom right of the
  window opens the same panel. Framework: `UltraCanvasMediaViewer` (framework
  changelog: `media-viewer-one-toolbar`).

#### 2026-10-14 *1.0.7*
- **One UltraViewer at a time.** Opening a file while UltraViewer is already
  running opens it in the running copy (in the viewer, in place of what it
  showed) instead of starting a second one; starting it without a file brings
  the open window forward. Two starts at the same moment cannot both stay, and
  a copy that does not answer is reported with *"UltraViewer is already
  running"*. Framework: `UltraCanvasSingleInstance` (framework changelog:
  `instance-lock`).

#### 2026-10-13 *1.0.6*
- **Save image as: every type this build writes, at another size, with the
  type's settings.** The Save dialog offered six types of the viewer's own
  (PNG, JPEG, WebP, TIFF, AVIF, BMP); it now offers the framework's
  FileLoader list - every bitmap type this build writes, GIF, HEIC, QOI and
  icons among them. And its Settings button showed no size field here: the
  viewer never told it how big the picture was. A bitmap type's Settings now
  start with the picture's size - as shown, so a picture turned
  a quarter starts on its turned sides - and the file is written at the size
  chosen, with the type's settings (JPEG quality, PNG compression ...), which
  the viewer ignored before. A drawing (SVG) has no pixel size of its own: it
  is offered at its size on the page and drawn again at the size chosen, so it
  stays sharp at any size instead of being stretched (framework changelog,
  pending entry `save-size-for-drawings-and-the-viewer`).

#### 2026-10-10 *1.0.5*
- **`--help` and `--version` print again.** Both wrote to the framework's
  debug log, which a Release build keeps off, so `UltraViewer --help` printed
  nothing at all - on Linux and macOS as much as on Windows. They now write
  to stdout, and an unknown argument is reported on stderr. On Windows the
  text reaches the prompt as well: the framework attaches a GUI program to
  the prompt's console before `main()` now (framework changelog, pending
  entry `windows-gui-apps-print-help`).

#### 2026-10-06 *1.0.4*
- **Save image as saves an SVG.** Saving a drawing wrote nothing: the dialog
  offered `<name>.svg`, which the viewer cannot write, and the failure showed
  only in the info line at the bottom. It now offers `<name>.png` and says in
  a message when a save fails. The fix is in the framework's media viewer
  (`Docs/UltraCanvas/changelog.d/media-viewer-save-svg.md`); the viewer
  therefore shows message boxes now - a failed save and a replace prompt -
  which follow the framework-dialog setting like its file dialogs.
- **The file type chosen in Save image as is the format saved.** Picking JPEG
  and typing `photo` saved nothing - a name without an extension is no format
  the viewer knows - and the type list was ignored; it now saves `photo.jpg`.
  The dialog also starts on the type of the file shown (a JPEG opens on
  JPEG) and renames the file when another type is picked. Framework change:
  0.9.176 ("A Save dialog gives the name the chosen file type's
  extension").
- **A failed save leaves no empty file.** Saving as AVIF on a build without
  an AV1 encoder left a 0-byte `.avif` behind, and the same failure over an
  existing file emptied it. The image is now written to a temporary file and
  put in place only when complete. Framework change:
  `Docs/UltraCanvas/changelog.d/image-save-staged.md`.

#### 2026-10-01 *1.0.3*
- **Open and Save use the framework's new file dialog.** The toolbar's Open
  button showed the platform's picker, because `main.cpp` turned native
  dialogs on and `UltraCanvasFileLoader`'s file dialogs follow that setting.
  It is now off, so Open (several files at once, as before) and Save image as
  open `UltraCanvasFileDialog`: the folder tree, the filer-widget listing with
  its Details / list / icon views, and the same look on every platform. The
  viewer shows no message boxes, so nothing else changes.
- **Open picks file types with toggle buttons.** Below the file name the
  dialog has a row of buttons - Images, Audio, Video, Documents, Text and
  All files - instead of a dropdown of extension lists. Turn on as many as
  you want; the listing shows the files any of them matches. All except All
  files start on, so every file the viewer can open is listed from the
  start. Each button holds every extension of that kind the viewer opens,
  including what a plugin or codec adds: Images covers bitmaps, vector
  drawings and 3D models, Text covers plain text and every programming
  language the viewer highlights, and Documents holds PDFs, spreadsheets,
  e-books and fonts. Hover over the buttons for the extensions.

#### 2026-09-28 *1.0.2*
- **The version is in the window title** — `UltraViewer 1.0.2` — so a screenshot or a
  bug report says which build it came from. The number is this changelog's
  first line, as everywhere else (`cmake/UltraCanvasVersion.cmake`). The build also stops passing the framework's version as `ULTRAVIEWER_VERSION`: it is now UltraViewer's own, from this file.

#### 2026-09-19 *1.0.1*
- **UltraViewer has a new icon.** The four coloured arcs around a black play
  button (`media/appicon/UltraViewer.svg`) replace the purple picture-frame
  tile everywhere the viewer is drawn: the window and the taskbar entry that
  follows it (`SetDefaultWindowIcon` and the `UCAPP_ICON_PATH` fallback), the
  icon compiled into the Windows `.exe`, and the launcher in an application
  menu and in a filer. Only the SVG had been redrawn, and that is the
  *scalable* half of a pair - the window icon, the `.ico` the build generates
  and the `256x256` entry `make install` writes all read
  `media/appicon/UltraViewer.png`, which still held the old artwork. The PNG
  is now rendered from the SVG (padded to a square on a transparent
  background; the drawing is 131 x 128 units), so the scalable and the
  fixed-size icon agree at every size.
- **UltraViewer has a desktop entry.** `Apps/UltraViewer/UltraViewer.desktop`
  is installed to `share/applications`, with the PNG and the SVG installed to
  `share/icons/hicolor/256x256/apps` and `share/icons/hicolor/scalable/apps`.
  `Icon=UltraViewer` is an icon *name* resolved through the installed themes,
  and UltraFiler finds an application's icon by reading its desktop entry, so
  without one the viewer had no icon in the filer at all - the new artwork
  would have shown in the window and nowhere else. The entry also registers
  the viewer with the desktop for the media it displays (`Exec=UltraViewer
  %F`, matching the paths `main()` already accepts), so a file opened from a
  filer arrives the same way `UltraViewer photo.jpg` does.

#### 2026-08-31 *1.0.0*
- **UltraViewer keeps its own changelog from here.** Everything up to and
  including this version shipped as part of a framework release and is recorded
  in [`Docs/UltraCanvas/CHANGELOG.md`](../UltraCanvas/CHANGELOG.md) — nothing
  was rewritten or moved, so that history stays where it was published. From
  now on a change to the universal media viewer (`Apps/UltraViewer`) is
  described here and carries this file's version, and UltraViewer no longer
  moves when the framework releases.
- A framework change UltraViewer needs still belongs in the framework
  changelog. Cross-reference it from here when a release depends on it; never
  describe one change in two files under two version numbers.

<!--
Version source of truth: the first line of this file, format
`#### YYYY-MM-DD *x.y.z*`, read by cmake/UltraCanvasVersion.cmake.
-->

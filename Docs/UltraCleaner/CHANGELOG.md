#### 2027-01-01 *0.72*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2026-12-12 *0.71*
- **A theme of its own: System, Light or Dark.** A Theme button beside the title opens the choice. System follows the desktop, Light and Dark hold for UltraCleaner alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-29 *0.70*
- **Sizes as you write them.** The free space, the recoverable sizes and the
  volumes' sizes follow the system's regional settings ("1,5 GB" in German)
  and are counted in units of 1024, as UltraFiler counts them.

#### 2026-11-21 *0.69*
- **System-wide crash dumps on Windows.** *Crash reports* covered only the
  signed-in user's `CrashDumps` and Windows Error Reporting folders. Three
  rules add the machine's own: the Error Reporting archive and queue under
  `%ProgramData%\Microsoft\Windows\WER`, the `*.dmp` files in
  `%SystemRoot%\Minidump` and `%SystemRoot%\LiveKernelReports` (the dump
  files only - the per-component folders stay), and
  `%SystemRoot%\MEMORY.DMP`, the full memory dump of the last blue screen and
  often several gigabytes. All three need an administrator, skip anything
  from the last day, and start unticked. Rules can name `{PROGRAMDATA}` now,
  and that folder is protected like the Windows folder.

#### 2026-11-15 *0.68*
- **The registry findings list keeps its place.** Cleaning, restoring or
  rescanning lists the findings again, and the view fell back to the first row
  each time - on a list of hundreds, the entry just acted on was gone from the
  screen. The list now stays where it was (the framework's
  `TreeRebuildScope`).

#### 2026-10-27 *0.67*
- **Paths are shown with one kind of separator on Windows.** The rule roots
  are spelled with '/', and Windows joins a folder and a name with a
  backslash. So every item the scanner found read like
  `C:/Users/x/AppData/Local/Temp\stale.bin`, and the window and the clean
  report showed it that way; album pictures could too, under a folder
  spelled with '/'. Items and pictures now come out with '/' throughout
  (`WithForwardSlashes`), the engine's spelling for every path it hands out.
  Only Windows is changed: on Linux and macOS a backslash is a legal
  character in a file name and stays. The recycle bin gets its native
  backslashes as before.
- **The test suite's temp tree takes any file name.** `TempTree` built its
  paths with the narrow path conversions, which on Windows read the ANSI code
  page, so a test could not name a folder in Thai or with an emoji. It goes
  through `PathFromUtf8` / `PathToUtf8` now, and the Thai and emoji wildcard
  test uses it directly.

#### 2026-10-17 *0.66*
- **Windows registry cleaning.** A new *Windows registry* tab (and
  `--registry`, `--registry --fix --yes`, `--registry-restore <file>`) finds
  entries that point at programs, files and folders that are gone: leftover
  uninstall entries, startup commands, App Paths, shared-DLL counters,
  Explorer's MUI cache, help-file and installer-folder records, and per-user
  COM classes. An entry counts only when its target is provably missing from
  a fixed disk, outside the Windows folder; removable drives, shares, bare
  program names, Windows Installer products and system components are never
  judged. Every ticked entry is re-checked, written to a `.reg` backup under
  `%LOCALAPPDATA%\UltraCleaner\RegistryBackups`, and only then removed; no
  backup, no removal. `test_registry.cpp` runs every check, the guard, the
  backup and the cleaner against an in-memory registry.

#### 2026-10-16 *0.65*
- **On Linux and macOS a `\` in a name is no longer read as a folder
  separator.** The path guard compared paths after turning every `\` into
  `/`, so `/home/user/.cache\x` - a file in the home folder - counted as
  inside `~/.cache`, and a folder a wildcard rule matched was scanned under
  the wrong name; a trailing `\` was stripped as if it were a separator.
  `\` separates a path's parts on Windows only, and only there is it turned
  into `/` or stripped (`IsSeparator` and `ToForwardSlashes` in
  `UltraCleanerPaths.cpp`). `test_paths.cpp` checks both sides.

#### 2026-10-15 *0.64*
- **No console window on Windows when it is started from the Start menu or
  Explorer.** `UltraCleaner.exe` is a GUI program now. Beside it,
  `UltraCleaner.com` is its console companion, which a prompt runs for the
  bare name: `UltraCleaner --scan` starts the `.exe`, waits for it and
  returns its exit code, as before. Typed as `UltraCleaner.exe`, the prompt
  no longer waits (framework changelog: `windows-console-companions`).

#### 2026-10-14 *0.63*
- **Wildcard rules find caches under a folder named outside the Windows code
  page.** A rule root with a `*` in it - the browser-profile and container
  caches - is expanded by listing the folder above the wildcard. That folder
  went to the filesystem as narrow text, which Windows reads in the ANSI code
  page. So under a Thai or emoji user name the listing failed and the rule
  found nothing. It goes through `PathFromUtf8` now, like every other path
  the engine opens. `WildcardExpansionListsFoldersNamedOutsideTheCodePage`
  covers it.
- **On macOS the temp-file rules found nothing.** The safety guard held each
  rule root only with its symlinks resolved. The scanner reports what it
  finds under the root's own spelling, so every item under a root reached
  through a link was refused as "outside the allowed roots". On macOS that is
  `$TMPDIR` (`/var/folders/...`, where `/var` is a link to `/private/var`) and
  `/tmp`. The guard now holds both spellings and accepts a path inside
  either. The check that a link in an item's path cannot lead out of the
  roots still compares only resolved paths, and the remover rebuilds its
  guard from the roots as named. Three tests cover it: the guard, the scanner
  and the remover, each with a root reached through a link. The first macOS
  CI run of the suite found this. Every scan and clean test came up empty
  there, and one of them then wrote to the first item of an empty list and
  crashed the run before it printed a line. Those tests now check the count
  first, and the test runner flushes its output after every test. Two trash
  tests also built their trash in the Linux spot (`~/.local/share/Trash/files`).
  On macOS the trash is `~/.Trash`, so the remover rightly saw no trash
  there; the tests now use the platform's folder.
- **The engine suite runs in CI**, on Linux, macOS and Windows, so the case
  above is checked on the system it fails on (framework changelog:
  `macos-opengl-optional-cleaner-tests-in-ci`). Its first Windows run failed
  one test, `ScannerHonoursTheAgeFilter`, on path text, not on the cleaning:
  the scanner joins a root and a name with a backslash there, and the test
  compared that against a path written with '/'. It now compares them through
  `NormalizeForCompare`, as the engine itself does.

#### 2026-10-12 *0.62*
- **One UltraCleaner at a time.** Starting UltraCleaner while it is already
  running brings the open window forward (restored if minimised; an open
  dialog comes forward with it) instead of opening a second copy - also when
  the second start names an album folder. Two starts at the same moment
  cannot both stay, and a copy that does not answer is reported with
  *"UltraCleaner is already running"*. Command-line modes (`--help`,
  `--version`, `--rules`, `--scan`, `--clean`, `--album`) are unaffected.
  Framework: `UltraCanvasSingleInstance` (framework changelog:
  `instance-lock`).

#### 2026-10-09 *0.61*
- **New app icon.** The trash can is filled with a white-to-green gradient,
  with ribs down its side and the red cross drawn straight on it in place of
  the green disc (`media/appicon/UltraCleaner.svg`, the uploaded artwork).
  `media/appicon/UltraCleaner.png` is re-rendered from it at 256 px through
  librsvg, padded to a square on a transparent background as before. The
  window and taskbar icon, the Windows `.exe` icon and the `hicolor` theme
  icons are all made from this pair, so every one of them changes with it.

#### 2026-10-08 *0.60*
- **The sandboxed-cache rule says when macOS keeps it out, and how to let it
  in.** From macOS 27 the system refuses every other developer's app
  container without asking. The rule that clears
  `~/Library/Containers/*/Data/Library/Caches` therefore found nothing and
  said nothing: the expansion dropped each refused container as if it had
  no cache folder. The scanner now tells the system's refusal ("operation
  not permitted", `EPERM`) from a folder's own permissions, and counts it in
  `ScanReport::blockedPaths`, with the rules it hit in `blockedRules`. The
  count covers any rule root macOS refuses in the same way, such as
  privacy-protected Safari data. The status line and `--scan` say how many
  locations macOS kept back and from which rules. They also say to turn
  UltraCleaner on under System Settings › Privacy & Security › Full Disk
  Access, or Terminal when UltraCleaner is started from it. The window
  offers to open that page once a session.

#### 2026-10-05 *0.59*
- **The profile's cache, temporary and app-data folders are found under any
  user name.** Every location the cleaner scans - and the Windows folder it
  must never touch - came from the narrow `getenv` (`USERPROFILE`, `TEMP`,
  `LOCALAPPDATA`, `APPDATA`, `SystemRoot` ...), which answers in the ANSI
  code page. For a user name outside it those folders came back with `?` in
  them, so their junk was never found. They are read with the framework's
  `GetEnvUtf8` now, the same UTF-8 the scanner and the remover take
  (framework changelog: `env-narrow`).

#### 2026-10-02 *0.58*
- **Moving to the trash works for names outside the Windows code page.**
  Picking a free name in the trash and moving the item there joined the
  name onto the trash folder as a plain string, which Windows converts in
  its ANSI code page - a file named in Thai, Cyrillic or with an emoji was
  looked for, and moved, under a mangled name. Every part now goes through
  `PathFromUtf8`; found by the extended path check (framework changelog).

#### 2026-09-30 *0.57*
- **A failure no longer ends the clean.** The remover stopped after fifty
  failures. On Windows the temp directory holds more files than that which
  another program still has open, so a clean of 1400 items removed six,
  reported "some items could not be removed" and never reached the caches
  behind them. Every failure is now recorded and the run goes on to the last
  item (`RemoverKeepsGoingPastAnyNumberOfFailures` in the test suite);
  `RemovalOptions::failureLimit` is gone.
- **The cleaning pages scan themselves.** The System junk tab starts its scan
  the first time it is opened, whether from the tab strip or the overview's
  button, and a photo folder is looked through as soon as it is chosen (or as
  soon as the window opens when the folder came from the command line). A
  later tab switch keeps the list and its ticks; the Scan buttons repeat a
  scan.
- **"Simulate" is gone from the window.** The dropdown offers *Move to Trash*
  (the default) and *Delete permanently*; both are confirmed in a dialog that
  names what goes, which is what the dry run was for. The engine keeps the
  mode for the command line, where `--clean` still simulates by default.
- **The results dialog scrolls and groups its failures.** The run's outcome
  used to go through the platform's message box, which neither scrolls nor
  wraps well, so fifty failures were cut off at "…and 37 more" (twelve were
  shown, and the count was off by one). The result is now the framework's own
  dialog, laid out as Markdown: the summary, then one heading per distinct
  reason with the paths under it, so forty-nine files another process holds
  open read as one heading and a list rather than forty-nine copies of the
  same sentence. The list scrolls past the screen's height. The Photo albums
  tab reports its failures the same way; it reported none before.
- **Every dialog is the framework's own.** The app asked for native dialogs,
  so its confirmations and notices were the platform's message boxes while
  the results dialog was not. `main.cpp` now leaves native dialogs off and
  all of them share one style. The photo-folder picker included: it is the
  framework's file dialog in its folder mode, opening on the folder chosen
  last time, else the user's Pictures folder. (Needs the framework change
  that makes `UltraCanvasFileLoader`'s dialogs honour the setting; see the
  framework changelog.)

#### 2026-09-29 *0.56*
- **Ctrl-C and SIGTERM exit in order.** The signal handler called
  `RequestExit()` (which logs and runs a callback) and then `std::exit`,
  running the static destructors under live threads. It now makes the one
  call a handler may, `UltraCanvasApplicationBase::RequestExitFromSignal()`,
  and the main loop turns it into the same shutdown as a closed window.

#### 2026-09-20 *0.55*
- **One version number, one place.** This changelog's first line is now the
  only place UltraCleaner's version lives: the build reads it
  (`cmake/UltraCanvasVersion.cmake`) and passes it to the sources. The
  `"0.0-dev"` fallbacks in `main.cpp` and `ui/UltraCleanerWindow.cpp` are
  gone; a build without the definition now fails at compile time instead of
  reporting 0.0-dev. No functional change otherwise.

#### 2026-09-19 *0.54*
- **UltraCleaner has an icon.** The trash can with the green disc and red
  cross (`media/appicon/UltraCleaner.svg`) is drawn everywhere the app is
  shown: the window and the taskbar entry that follows it
  (`SetDefaultWindowIcon` and the `UCAPP_ICON_PATH` fallback), the icon
  compiled into the Windows `.exe`, and the launcher in an application menu
  and in a filer. Until now the app set no icon at all, so every one of those
  surfaces wore the generic UltraCanvas or executable glyph. The PNG the
  fixed-size consumers read is rendered from the SVG (padded to a square on a
  transparent background; the drawing is 243 x 257 units), so the scalable and
  the fixed-size icon agree at every size.
- **UltraCleaner has a desktop entry.** `Apps/UltraCleaner/UltraCleaner.desktop`
  is installed to `share/applications`, with the PNG and the SVG installed to
  `share/icons/hicolor/256x256/apps` and `share/icons/hicolor/scalable/apps`.
  `Icon=UltraCleaner` is an icon *name* resolved through the installed themes,
  and UltraFiler finds an application's icon by reading its desktop entry, so
  without one the new artwork would show in the window and nowhere else.
  `Exec=UltraCleaner %f` matches the one bare path `main()` already accepts (a
  folder to open as an album); no MIME type is claimed.

#### 2026-09-03 *0.53*
- **System junk tab: the two panels are laid out again, and a wider window is
  a wider table.** Both group boxes were built with a construction origin —
  `CreateGroupBox("ucCategoryBox", 12, 48, …)` — and UltraCanvasUIElement
  reads a non-zero (x, y) as "place this absolutely". That took them straight
  out of the flex row that was meant to size them, with two visible results.
  They kept their construction offset, so the pair sat 48 pixels low and their
  bottoms reached down over the summary and status lines beneath them. And
  they kept their construction width, so "Exactly what would go" stayed 590
  pixels wide on a maximized window while the space it should have filled sat
  empty beside it. Neither box carries an origin or a literal size now.
  - **A split pane, not a flex row.** The divider between "What to clean" and
    "Exactly what would go" is a real one the user can drag, and the detail
    side takes every pixel a resize adds. The category column is a fixed-size
    pane rather than a weighted one, so it keeps its reading width instead of
    growing a share it cannot use; on a window too narrow to seat both it
    gives ground down to 260 pixels. Dragging the divider pins it, and the
    window stops setting its place from then on.
  - **The table's columns share the width.** Location — the one cell whose
    text has no length limit — is flexible and takes the slack, so a wider
    window shows more of each path rather than more empty column. The other
    four take the width their known shape needs. Every boundary was already
    draggable; the header band is now light enough to see the grips on, and
    rules are drawn between the columns.
  - **The sections are separated rather than crowded.** Each box wears a
    captioned header strip over a bordered body, the toolbar's "what the run
    does" and "what the run covers" halves are parted by a rule, and the
    summary and status lines sit in their own band under one — measured
    before the boxes above them are grown, so nothing can reach over them
    again.
#### 2026-08-25 *0.52*
- **Layout fixes, all three reported from a Windows build.**
  - **Category rows were drawn over their own descriptions.** Each
    description was created with a hard-coded 46-pixel box — "two wrapped
    lines at this width", true only at the width and font it was written
    against. Windows' wider metrics push the same text to three or four
    lines, which spill out of the box while the flex column still advances by
    46, so the next category's checkbox and size badge land on top of the
    previous description. The panel is now a block container: only the block
    path measures a wrapping label against a definite width, so the
    descriptions get the height they actually occupy. Reproduced on Linux by
    narrowing the panel, and fixed there too.
  - **The toolbar was clipped along its top edge.** Scan / Stop / the mode
    dropdown / Clean… sat at an absolute offset inside the tab page, which
    assumes a tab strip of a particular height. The page is a flex column
    now, so the toolbar is laid out into whatever content area the tab
    provides instead of being positioned into it.
  - **The window ignored being resized.** Every size came from two constants
    and nothing listened for a resize, so enlarging the window left the app
    at its opening size with grey space around it. The window now re-lays its
    tab container on `onWindowResize`, and the panels take the height that
    comes free.
- The size badge no longer gives way before the category title when a row is
  tight: the number is what the row exists to show.
- Known limitation: the panels still do not widen when the window does.
  `UltraCanvasTabbedContainer` updates its content area's height on resize
  but not its width, so the page cannot be told it has more room. That is a
  framework fix, not an application one.

#### 2026-08-24 *0.51*
- **"Move to trash" emptied nothing when what was selected was the trash.**
  The Trash category has been in the cleaning tab since the first release,
  but ticking it with the removal mode set to *Move to trash* moved the trash
  into itself: each file was renamed beside itself, a second `.trashinfo` was
  written for it (down to `olddoc.txt.trashinfo.trashinfo`), the trash ended
  up **larger** than before, and the report claimed the space had been freed
  — on a real run here, "3 items, 50 KB freed" against a trash that grew from
  72 KB to 84 KB. Items already inside the trash are now left alone and
  counted separately, and both the window and the `--clean` output name the
  reason: emptying the trash is what *Delete permanently* is for. The Windows
  recycle bin follows the same rule, where that mode used to reach
  `SHEmptyRecycleBinW` and empty it for good — a permanent delete from the
  gentlest of the three modes.
- The Overview's "Clean system junk" card now mentions the trash, which the
  tab behind it has always covered.

#### 2026-08-23 *0.50*
- **UltraCleaner opens on a picture of your drives.** The app used to open
  on a list of cleanup rules, which asks the user to decide what to clean
  before telling them whether anything needs cleaning. The new **Overview**
  tab answers that first: one `UltraCanvasCircularProgressChart` per mounted
  volume, coloured green below 75% used, amber to 90% and red above it, so
  the state of the machine reads before any number does. Below the drives, a
  one-line verdict names the fullest drive and how much is left, and two
  buttons — *Clean system junk* and *Find duplicate photos* — lead into the
  two tabs that do the work, each with a sentence saying what it will and
  will not remove. Volumes come from a new `ListVolumes()` (`/proc/self/mounts`
  on Linux, `getmntinfo` on macOS, `GetLogicalDriveStringsW` on Windows;
  capacity from `std::filesystem::space`), which skips pseudo filesystems
  and puts the system volume first.
- **UltraCleaner finds duplicate and near-duplicate photographs.** A second
  half to the app: alongside rule-driven system junk, a **Photo albums**
  tab that groups pictures which are the same, or shots of the same
  moment, and proposes which one of each group to keep. Reviewed as
  groups of thumbnails rather than a file list, because deciding one by
  one across a thousand photos is not a thing anyone finishes.
  - **Two questions kept apart.** Byte-identical files and files whose
    decoded pixels match are facts — removing one loses nothing. Shots
    that merely look alike are judgements, never pre-selected.
  - **Two signals, both required.** Each picture reduces to a DCT pHash
    (composition, survives rescaling), a dHash, a 4×4 grid of mean
    colours and Laplacian variance. pHash and the colour grid must both
    agree, because either alone is not enough: on a 60-photograph
    reference album pHash could not separate a true burst member from an
    unrelated photo of the same person — both 14 bits away — while the
    colour grid put them at 100% and 81%. The grid scores the *fraction*
    of cells that agree rather than a summed distance, so a changing
    background behind a fixed subject cannot veto a real match.
  - **Three levels**, measured rather than guessed: Duplicates only
    (6 bits / 90%), Same moment (14 / 85%, the default, which reproduced
    every known group with no false positive) and Same scene (22 / 80%).
    Re-levelling costs only the comparisons, so the control is instant
    rather than a rescan.
  - **Screenshots are excluded from similarity.** They share their whole
    layout with every other capture of the same application and differ
    only in text, which these descriptors discard: on a real set two
    unrelated bank transfers scored 8 bits apart while the same transfer
    captured twice, one cropped, scored 36. The ranking inverts, so no
    threshold helps. They are matched only when byte-identical.
  - **Keeper selection prefers resolution over sharpness.** Downscaling
    raises Laplacian variance, so a small web copy looks "sharper" than
    its original; ranking on sharpness first made the scanner propose
    keeping a 479×670 copy over the 1197×1662 it came from.
  - Removal reuses the existing Remover, inheriting the PathGuard, trash
    support and simulate-by-default posture. CLI: `--album <folder>`
    with `--level` and `--within`; a bare folder path opens the window on
    that album.

---

UltraCleaner versions itself from this file, independently of the UltraCanvas
framework it is built on: `cmake/UltraCanvasVersion.cmake` reads the first
line above and defines `ULTRACLEANER_VERSION`, which the window title and
`--version` print. Framework changes the app needs still belong in
[`Docs/UltraCanvas/CHANGELOG.md`](../UltraCanvas/CHANGELOG.md).

The app's first release predates this file and was written against the
framework changelog; it is still there, under *0.3.56*.

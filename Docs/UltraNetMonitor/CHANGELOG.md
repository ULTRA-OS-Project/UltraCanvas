#### 2026-12-12 *0.20*
- **A theme of its own: System, Light or Dark.** A Theme button at the end of the toolbar opens the choice. System follows the desktop, Light and Dark hold for UltraNetMonitor alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-14 *0.19*
- **No bright divider in dark.** The bar between the process list and the
  connection list was a fixed light grey with a light handle; it now takes
  the theme's colours. The tables, the columns and the toolbars keep
  following the theme when the look changes while UltraNetMonitor runs.

#### 2026-11-02 *0.18*
- **The History tab is never blank for want of a click.** Selecting the tab
  reads the store over the chosen range, as Names and Events already
  refreshed themselves on selection; before, it waited for Refresh and showed
  "Nothing loaded yet" over flows recorded in an earlier run. After *Record*
  the tab also reads itself once a few snapshots are in, while it is in
  front, so the first rows appear without a second click; Refresh still
  re-reads at any time. The idle line names the store's path, as the loaded
  one does, so the place the record will live is known before anything is
  recorded.
- **No "…" on buttons.** *Info* and *Purge* say what they do, as the house
  rule asks of every button; the status lines that point at Info follow.
  *Purge* still asks a second time, as "Confirm purge", before it deletes.
- **Smaller table text.** The five tables - processes, connections, recorded
  flows, names and events - are set in 11 pt over 22 px rows, down from
  12 pt over 24 px, so a screen holds more of them; the headers keep their
  10 pt.

#### 2026-10-15 *0.17*
- **No console window on Windows when it is started from the Start menu or
  Explorer.** `UltraNetMonitor.exe` is a GUI program now. Beside it,
  `UltraNetMonitor.com` is its console companion, which a prompt runs for
  the bare name: `UltraNetMonitor --list` starts the `.exe`, waits for it
  and returns its exit code, as before. Typed as `UltraNetMonitor.exe`, the
  prompt no longer waits (framework changelog:
  `windows-console-companions`).

#### 2026-10-13 *0.16*
- **The activity store is found in a home folder named in any script.**
  `HOME` and `XDG_DATA_HOME` were read through the narrow `getenv`, which
  on Windows answers in the ANSI code page; they go through the framework's
  `GetEnvUtf8` now, as `LOCALAPPDATA` already did, so every variable the
  store's folder comes from is read the same way (framework changelog:
  `env-narrow`).

#### 2026-10-13 *0.15*
- **One UltraNetMonitor at a time.** Starting UltraNetMonitor while it is
  already running brings the open window forward (restored if minimised; an
  open dialog comes forward with it) instead of opening a second copy. Two
  starts at the same moment cannot both stay, and a copy that does not answer
  is reported with *"UltraNetMonitor is already running"*. A second start
  claims before the name sources start, so it never runs a DNS proxy of its
  own. Command-line modes (`--list`, `--by-app`, `--names`, `--capabilities`,
  `--events`, `--record`, `--history`, `--dns`, `--events-history`,
  `--totals`, `--store-stats`, `--purge`, `--version`, `--help`) are
  unaffected. Framework: `UltraCanvasSingleInstance` (framework changelog:
  `instance-lock`).

#### 2026-10-12 *0.14*
- **The window starts at the toolbar.** The line above it - the version,
  the backend and the state of every source, cut off at the window's width
  - is gone. The version stays in the title bar; the rest is under *Info…*
  on the toolbar, a dialog that lists the backend and what it can see,
  every name and event source with its count or the full error it failed
  with, the notes from start-up and the activity store's path.
- **Buttons are as wide as their label.** Every toolbar button is sized
  from its text by the layout instead of a fixed width, so "All
  applications", "Show recorded" and "Stop recording" are no longer cut to
  "All applicati…", and a translation fits without a width to adjust. The
  status text beside them gives way first.
- **Each tab's bar sits clear of the frame.** The tab pages are padded, so
  a bar is as far from the tab frame as its list is from the bar, instead
  of touching the frame's top edge.
- **Status lines say what, Info… says why.** The Names and Events tabs'
  lines name each source with its count, or with one word - "stopped", a
  name source's "failed", an event source's "idle" - and end in "details
  under Info…" when one did; the error itself - "Starting
  the ETW session: error 5 (an elevated token is needed to trace the DNS
  client)" on the Names tab - is in the dialog and in the line's tooltip,
  not on the line. The main status line keeps the headline of the
  attribution note ("20 processes could not be opened in the last
  snapshot") and puts the explanation in its tooltip.
- **The Via column says "to" and "from", not "→" and "←".** The UI font
  has no arrows, and on a Windows machine without a fallback font for them
  each drew as a box before the process name. A client's flow to a local
  proxy reads "to AVGSvc (5992)", the proxy's accepted side "from
  thunderbird (4120)", and the proxy's own connections "for UltraMail
  (3588)" as before. This follows the framework's rule of a word or a
  character the font has, never a glyph it lacks (framework changelog,
  *drawn marks*), rather than bundling an emoji font for two arrows.
- **No version literal outside the changelog.** The sources carried stale
  `// Version: 0.10.0` header comments; they are gone, as the versioning
  rule asks.

#### 2026-10-05 *0.13*
- **The activity store opens in a Windows profile named in any script.**
  `%LOCALAPPDATA%\UltraNetMonitor\activity.db` was found through the narrow
  `getenv("LOCALAPPDATA")`, which answers in the ANSI code page, so a user
  name outside it turned into `?` and the store could not be created. It is
  read with the framework's `GetEnvUtf8` now (framework changelog:
  `env-narrow`).

#### 2026-09-29 *0.12*
- **`--debug-layout` logs the Live tab's lists.** After every snapshot the
  window writes each list's bounds, row count, row height, content and
  viewport height, scroll range and offset, and whether its scrollbar shows
  and where, to the framework's debug stream - a file when
  `ULTRACANVAS_DEBUG_LOG=<path>` is set, which a Windows build has no
  console for. It is for the report of a connection list without a
  scrollbar (framework: the list view now also refreshes a stale scrollbar
  before it paints, and says so in the same stream).
- **Windows: events name the process the socket table names.** A connect
  or close event from a process the monitor may not open read `pid 4720`
  on the Events tab while the Live tab said `AvastSvc`; both now come from
  the same process list (framework change).

#### 2026-09-23 *0.11*
- **The Events tab shows the loopback chain.** A *Via* column on the events
  (NetworkMonitor 0.9, with the framework change that gives connection
  events their loopback chain), read as on the other tabs: a mail client's
  connection to the antivirus proxy opens as "→ AvastSvc (4720)", the
  proxy's accepted side as "← thunderbird (4120)", and the proxy's own
  connection to the mail server as "for thunderbird (4120)" - on the closed
  event too, after the sockets are gone. *Show recorded* reads the chain
  back from the store, the filter box searches it, `--events` and
  `--events-history` print it, and `--events-history --csv` writes
  `loopback_role`, `local_peer` and `for`.

#### 2026-09-23 *0.10*
- **The History tab says whom a flow was for.** A *Via* column on the
  history shows the loopback chain each recorded flow was last seen with
  (NetworkMonitor 0.8, with the framework change that keeps loopback chains
  in the activity store): "→ AvastSvc (4720)" on the mail client's flow to
  the proxy, "← thunderbird (4120)" on the proxy's side, and "for
  thunderbird (4120)" on the proxy's flows to the mail server - kept after
  the client's own socket is gone, so last Tuesday's history still names the
  application behind the proxy. The history's search finds those flows by
  the client's name, `--history` prints the column, `--history --csv` writes
  `loopback_role`, `local_peer` and `for`, and `--totals` shows the last
  *for* a day's flows carried. The store migrates in place on the first run.

#### 2026-09-23 *0.9*
- **Who is behind the proxy.** A *Via* column on the connection list and
  the process list decodes loopback chains (NetworkMonitor 0.7, framework
  0.9.40): a mail client's connection to 127.0.0.1:12993 reads
  "→ AvastSvc (4720)", the proxy's accepted socket "← thunderbird (4120)",
  and the proxy's own connections to the mail server "for thunderbird
  (4120)" - the applications that traffic is really for, an inference the
  tooltip labels as such. The process list's *Via* says what an
  application talks through, or whom a service serves. Both CSV exports
  gain the same columns, and `--list` / `--by-app` show them.
- **Names for the processes Windows will not open.** A service the
  monitor may not open, run unelevated, is named from the process list
  instead of "pid 4720"; the tooltip says its path and user still need
  elevation.

#### 2026-09-23 *0.8*
- **Export.** A right click on the process list opens a menu with
  *Export → App list…* and *Export → App list details…* (NetworkMonitor 0.6,
  framework 0.9.39). Both write a CSV to the file chosen in the native
  save dialog: the app list is one row per application as the list shows
  it, in its current sort order, with the connection, established,
  listening and peer counts, the distinct peer addresses and hosts, and the
  byte totals where every connection had them; the details are one row per
  connection, grouped by application in that order, with both endpoints,
  the host and its source, the state and the counters. A dialog says how
  many rows went where, or why the file could not be written.
  - **Headless too.** `--list --csv <file>` and `--by-app --csv <file>`
    write the same two files instead of printing.

#### 2026-09-23 *0.7*
- **Events.** Connections as they open and close, not only as the next
  snapshot finds them (NetworkMonitor 0.5, framework 0.9.38): a new
  *Events* tab lists every event the sources report, newest first, with
  the time to the millisecond, whether the connection was opened here or
  accepted from a peer, the application, both endpoints, the host, and on
  a closed event the bytes it moved where the source counts them. *Show
  recorded* switches the tab to what the store holds over the History
  tab's range; *Clear* empties the live list.
  - **Two sources.** The snapshot differ runs everywhere (`--no-diff`
    turns it off, `--diff-interval <ms>` sets its pace, 250 ms by default)
    and reports what appeared and what went between two reads of the
    socket table - so it misses connections shorter than its interval,
    and says so. The platform's own source does not: on Linux the
    kernel's connection tracker (`nf_conntrack`), which needs root and a
    firewall rule that has activated it; on Windows, run elevated, the
    kernel's network events, which also bring the byte counters the
    Windows socket table lacks. The subtitle names what is running.
  - **Recorded.** While recording, every event goes into the store beside
    the flows and the DNS observations; `--events-history` prints them
    with the `--history` filters (`--csv` exports), `--store-stats` counts
    them, and an older store gains the table on open.
  - **Headless.** `--events` prints events as they happen until Ctrl-C or
    `--seconds`; `--capabilities` lists the event sources.
  - The store's directory is now created for its owner alone (`0700`) on
    Linux and macOS; `%LOCALAPPDATA%` is per-user already.
  - Ctrl-C in the window no longer exits from inside the signal handler,
    which ran the static destructors while the worker and the sources'
    threads were alive: the handler sets the framework's signal flag
    (`RequestExitFromSignal`, framework 0.9.38) and the window shuts down
    in order.

#### 2026-09-22 *0.6*
- **Names.** Connections carry the domain name behind the peer where a name
  source has seen one (NetworkMonitor 0.4, framework 0.9.21): a *Host*
  column on the Live connection list and the History flows, the peers'
  names in the process list's tooltip, and a new *Names* tab listing every
  address the sources have named, with the source, when it was observed
  and how long it is kept. A name that came from reverse DNS shows a
  trailing *?* and says so on hover: it is a guess at the host, not what
  the application asked for; a name from a DNS query the monitor saw is
  shown plain.
  - **Three sources.** Reverse DNS runs by default (`--no-rdns` turns it
    off) and never looks up loopback, link-local or private addresses.
    `--dns-proxy [<port>]` runs the local DNS proxy on 127.0.0.1 - port 53
    needs privilege; any other port needs the system resolver pointed at
    it - and learns the name behind every query that passes through, over
    UDP and TCP, forwarding to the system's resolver or `--upstream <ip>`.
    On Windows, run elevated, the DNS client's own events are the third
    source, and the only one that knows which process asked; the *Asked
    by* column shows it.
  - **Recorded.** While recording, every DNS observation goes into the
    store beside the flows, and a flow keeps the best name it was seen
    with. `--dns` prints the recorded observations with the `--history`
    filters, `--history` and `--totals` show the host, the CSV gains
    `remote_name` and `name_source` columns, and `--store-stats` counts the
    observations. An activity store written by 0.3 opens and gains the
    columns.
  - **Headless.** `--names` prints the name table; `--list`, `--by-app` and
    `--names` take `--resolve` to wait up to three seconds for reverse DNS
    first; `--capabilities` lists the name sources and the system resolver.

#### 2026-09-22 *0.5*
- **UltraNetMonitor has an app icon.** The uploaded artwork — throughput bars
  over a globe — is `media/appicon/UltraNetMonitor.svg`, and
  `media/appicon/UltraNetMonitor.png` is its 256 px render. It arrived as
  `NetMonitor.svg`; it is named for the application now, because the name is
  not decorative: `Icon=UltraNetMonitor` in the desktop entry is resolved
  through the installed icon themes, so the file has to be called what the
  entry asks for. The Xara export was a page, not an icon — a non-square
  `viewBox` in pt, a Times New Roman declaration no glyph in the file uses, an
  empty `<defs>` and an SVG 1.1 DTD reference a parser may try to fetch off the
  network. The drawing is kept verbatim; only the root element was rewritten,
  onto a square canvas with the small margin the other app icons have.
- **It is drawn everywhere the app is shown.** `main.cpp` hands the PNG to
  `SetDefaultWindowIcon` for the window and the taskbar entry that follows it;
  `UCAPP_ICON_PATH` names the same file as the core's fallback, so a window
  never comes up unbranded; `ultracanvas_embed_app_icon` builds the `.exe`
  icon Explorer and the Windows taskbar read off the binary itself. A
  freedesktop entry (`Apps/UltraNetMonitor/UltraNetMonitor.desktop`) puts the
  monitor in the application menu, and the install rules place the PNG in
  `share/icons/hicolor/256x256/apps` and the SVG in
  `share/icons/hicolor/scalable/apps` so that name resolves — the route
  UltraFiler takes to show an application's own icon. The app now takes the
  build's asset copy as a dependency, so the PNG is in its resources dir when
  it runs out of the build tree. `install(TARGETS)` came with it: `TryExec` is
  resolved against `PATH`, so the entry is only true if the binary is
  installed alongside it.

#### 2026-09-20 *0.4*
- **One version number, one place.** This changelog's first line is now the
  only place UltraNetMonitor's version lives: the build reads it
  (`cmake/UltraCanvasVersion.cmake`) and passes it to the sources. The
  `"0.0-dev"` fallbacks in `main.cpp` and `ui/UltraNetMonitorWindow.cpp` are
  gone; a build without the definition now fails at compile time instead of
  reporting 0.0-dev. No functional change otherwise.

#### 2026-09-19 *0.3*
- **It remembers.** A *Record* toggle on the toolbar writes every snapshot
  into the activity store (NetworkMonitor 0.3, framework 0.9.13) at the
  platform's per-user data path — `%LOCALAPPDATA%\UltraNetMonitor`,
  `~/Library/Application Support/UltraNetMonitor`, `$XDG_DATA_HOME/UltraNetMonitor`
  — and a new *History* tab shows what was recorded over the last hour, day,
  week or month: one row per flow with first and last sighting, how many
  snapshots saw it, its last state and its latest counters, sortable and
  filterable like the live lists. *Purge…* asks twice before it deletes.
  Retention is applied when recording starts and stops and when the window
  closes: flows older than 30 days become daily totals, and those age out
  after a year.
  - **Headless too.** `--record [<db>] [--seconds n] [--interval ms]` records
    until Ctrl-C; `--history`, `--totals` and `--store-stats` read the store
    back, `--history --csv <file>` exports it, and `--purge` needs `--yes`.
    `--capabilities` now says whether this build has a store at all.

#### 2026-09-19 *0.2*
- **Windows and macOS, and bytes on Linux.** The window and the command
  line now open on all three desktop platforms (NetworkMonitor 0.2, framework
  0.8.99): IP Helper on Windows, libproc on macOS. Two new columns, *Sent*
  and *Received*, on both lists and in `--list` / `--by-app`, filled on Linux
  from netlink `sock_diag` and shown as a dash — never a zero — where a
  backend collects no counter; the subtitle says which. Sorting the byte
  columns sorts by the number, with the uncounted rows last.
  - The usage text and the notes after `--list` now speak of "elevated"
    rather than "root", since the Windows backend reports the same limit in
    its own terms.

#### 2026-09-19 *0.1*
- **First build: the connection table, live, with the process behind each
  socket.** UltraNetMonitor is the application on top of the NetworkMonitor
  module (framework 0.8.98): a window with the machine's processes on the
  left — connection, established, listening and peer counts, busiest first —
  and every socket on the right with its application, PID, protocol, local
  and remote endpoints, state and owning user. Both lists sort on a header
  click; the connection list filters as you type, and selecting an
  application narrows it to that one. A background thread takes a snapshot
  every second and the window applies it on the UI thread; *Pause* freezes
  the picture for reading.
  - **What it cannot see, it says.** The status line names the backend and
    whether the monitor can attribute every process or only its own user's:
    not running as root, sockets of other users' processes still appear, as
    *(unattributed)*, with the owning UID.
  - **Headless too.** `--list` prints the connection table and `--by-app` the
    per-process roll-up, `--capabilities` what this machine can deliver, so
    it is usable over ssh and checkable in CI. Linux only in this build; the
    window opens on every platform and reports *No NetworkMonitor backend*
    where there is none yet.

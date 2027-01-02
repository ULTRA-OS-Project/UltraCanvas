#### 2027-01-02 *0.8.11*
- **A lost connection is explained in the system's language** on the error page
  and in the list of downloads, no longer in the network library's English.

#### 2026-12-28 *0.8.10*
- **Readable in the dark look.** The downloads panel's states ("Saved - 146 KB",
  the progress, a failure), the title of an error, and an app's question for the
  camera or microphone kept the light look's colours on a dark window: dark grey
  and dark red on black, white on pale yellow. They follow the theme now, and
  the panel's frame is no longer a bright line.
- **A settings window.** The toolbar's *Settings* button opens it; it takes the
  place of the *Theme* button, whose choice - System, Light or Dark - is its
  first page.
- **Settings > Display > Tab style:** six looks for the tabs, each shown by an
  example - rounded tabs (as until now, set apart more from the strip), a filled
  or an outlined capsule, boxes, a line below or above the open tab. A pick
  shows at once and is kept.
- **UltraWeb speaks the user's language.** The toolbar (*Open*, *Reload*,
  *Downloads*), the tooltips, *New tab*, the status bar, the downloads panel,
  the file dialogs and every error message were English whatever the language;
  they are translated into all 30, and each button is as wide as its text.
- Sizes and numbers follow the language ("1,5 MB von 20 MB (7 %)"), and a whole
  size has no decimal: "20 MB", not "20.0 MB".

#### 2026-12-12 *0.8.9*
- **A theme of its own: System, Light or Dark.** A Theme button in the toolbar opens the choice. System follows the desktop, Light and Dark hold for UltraWeb alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-26 *0.8.8*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-13 *0.8.7*
- **Apps can make audio and video calls (element ABI version 4).** A
  WebAssembly app adds audio (Opus) and video (VP8) tracks to a peer
  (`uc_rtc_audio_add`, `uc_rtc_video_add`) and makes the offer
  (`uc_rtc_offer`). It plays what it receives (`uc_rtc_playback`) and shows
  the pictures in a new element kind, `VideoTile`
  (`uc_rtc_video_show`). Pictures go from the engine straight to the tile
  and never pass through the app's memory. `uc_rtc_track_enabled` mutes a
  track or turns its picture off.
- **The camera and the microphone ask first.** An app's first
  `uc_rtc_camera` or `uc_rtc_microphone` shows a bar above it in its tab:
  "x.org wants to use your camera", with **Allow** and **Block**. The app
  hears the answer as `UC_RTC_PERMISSION`. The answer is kept for the
  app's origin (`<settings folder>/UltraWeb/permissions.txt`), so the bar
  asks once. **Ctrl+Shift+Delete** forgets these answers along with the
  cookies.
- Apps built for version 3 run unchanged. An app that asks for version 4
  is refused with a message by an UltraWeb that has only version 3.
  `Docs/UltraWeb/UltraWebRTCIntegration.md` marks step W3 done.

#### 2026-11-12 *0.8.6*
- **Apps can open WebSockets (element ABI version 3, `uc_ws_*`).** A
  WebAssembly app opens `ws:` / `wss:` sockets through UltraNet, with TLS
  verified, and sends and receives text or bytes. The rules are a
  browser's: the request carries the app's origin in an `Origin` header
  and the server decides; no cookies are sent; an https app opens `wss:`
  only. `UC_EVENT_WS` says when a socket opens, closes or fails, or when a
  message arrives while none was waiting. The app then reads with
  `uc_ws_receive` until none is left. Limits: 8 sockets, 1 MB a message,
  4 MB unread (`host/UltraWebSocket.cpp`, `UltraWebNetworkSocket.cpp`).
- **Apps can connect peer to peer (`uc_rtc_*`).** WebRTC peer connections
  and data channels run through UltraRTC, DTLS-encrypted. The app does its
  own signalling: it sends the descriptions and candidates it polls to the
  other side, and hands back what arrives. Negotiation is automatic.
  An app from the network connects through TURN relays only, so the other
  side never learns this machine's local addresses. Limits: 4 peers, 16
  channels a peer, 256 KB a message (`host/UltraWebRtc.cpp`,
  `UltraWebNetworkRtc.cpp`).
- Closing a tab closes its app's sockets ("going away") and hangs up its
  peers. In the browser runtime both answer `UC_ERR_DENIED` for now.
  `Docs/UltraWeb/UltraWebRTCIntegration.md` marks steps W1 and W2 done
  (`Tests/UltraWebRealtimeTest.cpp`).

#### 2026-10-28 *0.8.5*
- **UltraWeb apps run in Chrome too (prototype).** The UltraWeb runtime
  (`Apps/UltraWeb/browser`) is UltraCanvas compiled with Emscripten around
  UltraWeb's own element-ABI code, unchanged: it runs the same `app.wasm`
  UltraWeb runs, on the browser's WebAssembly engine, in an ordinary page.
  A Manifest V3 extension installs the runtime once, so a site sends only
  its app (the sample app is 4 KB); a site can also serve the runtime
  itself for visitors without the extension. `ultraweb-loader.js` picks
  whichever is there. Fetch goes through the page's `fetch()` under the
  same rules, storage into IndexedDB, the clipboard through the browser's.
  Tested end to end in Chromium (`Apps/UltraWeb/browser/test/runtime-test.mjs`,
  in the `wasm-build.yml` single-threaded variant). This answers question 5
  of the proposal: `Docs/UltraWeb/UltraWebInTheBrowser.md`.
- The UltraNet fetch service moved from `host/UltraWebFetch.cpp` to
  `host/UltraWebNetworkFetch.cpp`, so the fetch rules build without UltraNet.

#### 2026-10-22 *0.8.4*
- **Cookies: a site can keep you logged in.** UltraWeb sent and kept no
  cookies, so every login was forgotten by the next page. Now what a
  server's `Set-Cookie` stores goes back with the next request to its site:
  the page, its style sheets and pictures, a form's POST, and a large
  download. The rules are RFC 6265bis (`Expires` / `Max-Age` up to 400 days,
  `Domain`, `Path`, `Secure`, `SameSite`, the `__Secure-` / `__Host-`
  prefixes). There are **no third-party cookies**: a picture from another
  site neither sends nor sets one. Redirects are followed one hop at a time,
  so the cookie a login's redirect sets goes with the next request. Cookies
  with an expiry are kept in `<settings folder>/UltraWeb/cookies.txt`, and
  session cookies end when UltraWeb quits. **Ctrl+Shift+Delete** clears them
  all. The rules are UltraNet's `UltraNetCookieJar` (framework changelog:
  `html-video-audio`).
- **Video and audio play on pages.** `<video>` and `<audio>` show the
  framework's video player, with play / pause, seeking and volume. It plays
  http(s) streams (an https page plays no http stream), and local files on
  a local page. The player keeps playing when the page is built again (a new
  width, pictures arriving) and stops when the page is left. `autoplay`
  starts only muted clips; sound waits for a click. Without a media
  framework, or for a source it cannot open, the element's fallback content
  shows instead (framework changelog: `html-video-audio`).
- **`UltraWeb --page`** keeps the cookies of its one load, so a site that
  sets a cookie and redirects shows its page instead of a redirect loop.
- **Plan: calls through UltraRTC.** `Docs/UltraWeb/UltraWebRTCIntegration.md`
  sets out how UltraRTC reaches UltraWeb: WebSockets and `uc_rtc_*` imports
  for WebAssembly apps first, the JavaScript `RTCPeerConnection` once pages
  run scripts.

#### 2026-10-16 *0.8.3*
- **A local file with a `\` in its name opens on Linux and macOS.** A path
  typed in the address bar or given on the command line became a `file://`
  URL with every `\` turned into `/`, so `notes\draft.html` was looked for as
  `notes/draft.html` and did not open. There a `\` is part of the name and
  goes into the URL as `%5C`; on Windows it still separates folders
  (`ToPageUrl`).

#### 2026-10-15 *0.8.2*
- **No console window on Windows when it is started from the Start menu or
  Explorer.** `UltraWeb.exe` is a GUI program now. Beside it, `UltraWeb.com`
  is its console companion, which a prompt runs for the bare name: `UltraWeb
  --check` starts the `.exe`, waits for it and returns its exit code, as
  before. Typed as `UltraWeb.exe`, the prompt no longer waits (framework
  changelog: `windows-console-companions`).

#### 2026-10-15 *0.8.1*
- **Apps run on Windows.** UltraWeb built with MSYS2 (CLANG64 or
  CLANGARM64) said "This UltraWeb cannot run apps": it had no WebAssembly
  engine. The build now compiles wasmtime itself there; it needs
  `mingw-w64-clang-x86_64-rust` and a few minutes the first time.
- **Back and forward show arrows on Windows.** They were the characters
  ← and →, which Windows' UI font does not have, so they showed as empty
  boxes. They are now icons (`media/icons/ultraweb`), greyed out while
  there is nowhere to go.

#### 2026-10-14 *0.8.0*
- **Links that ask for a new window open in a new tab.** This covers
  `target="_blank"`, a target naming a window, and links without a target
  on a page with `<base target="_blank">`. The new tab becomes the active
  one, and the page the link was on stays in its own tab with its history.
  `_self`, `_parent` and `_top` open in the same tab, and `mailto:` still
  goes to the system's mail client.
  - Built on the web view's new `onOpenInNewWindow` (framework); the tab
    passes such links to the window (`UltraWebTab::Host::onOpenInNewTab`).

#### 2026-10-14 *0.7.0*
- **Tabs.** A tab strip above the toolbar. Each tab has its own page and
  back / forward history, or its own running app, and the toolbar, the
  status line and the window title follow the active one.
  - **+** on the strip or **Ctrl+T** opens an empty tab with the address
    bar focused. A tab's **×** or **Ctrl+W** closes it, but the last tab
    stays. **Ctrl+Tab** / **Ctrl+Shift+Tab** switch tabs, and **Ctrl+L**
    selects the address. Tabs can be dragged to reorder them.
  - A tab is named after its page's title, or its address for an app.
  - New `ui/UltraWebTab`, which holds what was the whole window's page or
    app, and `UltraWebTabTest`, which drives one without a window.
- **Download speed and time left.** A running download's row reads
  "4.8 MB of 20.0 MB (23%) - 1.8 MB/s, 9 s left". The speed is smoothed
  over the last seconds.
- **Long file names are shortened.** A name longer than 36 characters is cut
  in the middle with "…", keeping its start and its extension, so the
  progress keeps its room. The whole name shows as the row's tooltip.

#### 2026-10-13 *0.6.1*
- **A large download is no longer cut off after 30 seconds.** A streamed
  download ran under UltraNet's 30-second whole-transfer limit, so any file
  that took longer to arrive failed part-way with a timeout. Now the file is
  written by UltraNet itself (`outputFilePath`, UltraNet 0.3.0) with no time
  limit at all: a download is as long as the file is large, and only
  a server that stops sending for 30 seconds ends it, as a failed download
  that leaves no part file. The progress figures are UltraNet's, with "so
  far" when the server gave no size.

#### 2026-10-12 *0.6.0*
- **The downloads list.** A **Downloads** button on the toolbar shows or
  hides a panel above the status bar. It reads "Downloads (2)" while two
  run, and the panel opens by itself when a large download starts.
  - Each download of this run has a row: its name, then its progress
    ("5.3 MB of 20.0 MB (26%)", rewritten as it goes) or how it ended
    ("Saved", "Failed: why", "Cancelled").
  - A running download can be cancelled. A saved one can be opened, or its
    folder shown, with the system's default application. A finished one
    can be removed from the list (the file stays), and **Clear finished**
    removes them all.
  - New `host/UltraWebDownloadList` (the list, no UI) and
    `ui/UltraWebDownloadsPanel`. `UltraWebDownloadsTest` covers both,
    clicking the panel's buttons.

#### 2026-10-12 *0.5.0*
- **Downloads.** A link to anything that is no page - a PDF, a zip, an
  answer the server marks `Content-Disposition: attachment` - opens the
  save dialog in the Downloads folder, named as the server or the address
  says. Before, the status bar only said it was not a page.
  - Up to 16 MB, the file is saved from what was fetched. A larger one is
    fetched again and streamed to disk, with its progress in the status
    bar.
  - It is written as `<name>.part` and renamed when complete. A failed or
    cancelled download leaves no file, and closing the window cancels
    the ones still running.
  - The page stays on show, with its address and history.
  - New `host/UltraWebDownloads` and its `UltraWebDownloadsTest`, which
    downloads from a loopback server.

#### 2026-10-12 *0.4.1*
- **File uploads.** A form's file input is a "Choose file…" button that
  opens the file dialog (filtered by the input's `accept` list), and the
  chosen files are sent as multipart file parts with their names, types
  and bytes.
- **Labels.** A click on a `<label>`'s text acts on its control: a checkbox
  toggles, a radio is chosen, a file input opens the dialog, a field takes
  the focus.

#### 2026-10-12 *0.4.0*
- **Forms.** A page's form can be filled in and sent. Its controls are the
  framework's widgets: text and password fields, text areas, checkboxes,
  radio groups, dropdowns and buttons, on the line with their labels.
  - A submit button, or Enter in a field, sends the form. A GET form opens
    its action with the fields as the query. A POST form sends them through
    UltraNet as `application/x-www-form-urlencoded`, `multipart/form-data`
    or `text/plain`, and shows the answer. Reset puts the page's values back.
  - What was typed survives the page being built again (a new window width,
    pictures arriving), focus included.
  - Back from a POST answer reloads its address by GET.
  - Not yet: file uploads, and clicking a `<label>`'s text to toggle its box.
- **`@import`** in style sheets, and the margins, padding, backgrounds and
  borders of inline elements (`<mark>`, tags, links spaced apart, mail
  buttons), come with the framework's HTML reader.

#### 2026-10-12 *0.3.0*
- **Web pages.** An address that is not an app opens as a page, laid out by
  the framework's HTML reader as native elements (`UltraCanvasWebView`), with
  no JavaScript: http(s) through UltraNet with TLS verification on and no
  cookies, local files and folders, plain text and pictures. A `.wasm` or
  `.wat` address, `about:`, and a page address that serves
  `application/wasm` still run as apps.
  - The page's charset comes from its BOM, Content-Type or `<meta>`, else
    UTF-8 or Windows-1252. `<base href>` is honoured. Linked style sheets
    load before the page shows and pictures after it.
  - An https page loads no http resources, and a web page no local files.
  - Links: a `#fragment` scrolls. `mailto:` and other schemes go to the
    system.
  - Back and forward keep each page's scroll position.
  - A page that cannot be loaded shows an error page saying why.
  - The status bar shows the link under the pointer.
- **Back and forward buttons** in the toolbar, for pages.
- **`--page <address>`** loads a page without a window and prints its title,
  address, status, charset, warnings and text.
- The framework pieces are `HTML::PageLoader`, `UltraCanvasWebView` and
  `UltraNet_ConvertToUtf8` (see the framework changelog).

#### 2026-10-06 *0.2.0*
- **Apps get timers, fetch, storage and the clipboard (element ABI v2).**
  Beside its elements an app may now start timers (`uc_timer_start`), fetch
  over http(s) (`uc_fetch` and its status, body, headers and close), keep
  key/value data across runs (`uc_storage_*`, 5 MB per origin, on disk under
  the settings folder) and copy text to the clipboard (`uc_clipboard_write`,
  only while it handles a click, a toggle or an edit). Timers and finished
  fetches arrive through `uc_event` with handle 0. Fetch follows a browser's
  rules without cookies: no http from an https app, any request to the app's
  own origin, to another origin only simple ones, and their answers only
  when the server allows the app's origin (CORS), with only the headers it
  exposes. A refused fetch or clipboard write says why on the console. A v1
  app runs unchanged; a v2 app exports `uc_abi_version()` returning 2, so
  UltraWeb 0.1.0 refuses it with a message. `about:demo` counts into storage,
  copies what was typed and shows a timer.
- **Nothing is stretched unless the app asks.** A container stretched every
  child across it, so a button given a width in a column, or a text input's
  240 px, went full width. Children now sit at their own size, at the start;
  the new `UC_PROP_ALIGN` (start, center, end, stretch) is how an app asks
  for something else, and even stretch leaves a child with a set width at
  that width. This is the framework's layout engine's rule now, for every
  app (see the framework changelog).
- **An app no longer inherits the last one's root.** Padding, gap,
  direction, alignment and background an app set on its root stayed for the
  next app opened in the window; the root goes back to the window's setup
  when an app goes.
- **An app cut off while downloading is an error.** A transfer that broke
  after the server's first line (a timeout, a lost connection) used to hand
  over the part that had arrived as if it were the app; UltraWeb now says
  it could not load it.
- `--check` runs `uc_main` as a first visit would: storage empty and not
  kept, timers that never fire, no fetch or clipboard.

#### 2026-10-06 *0.1.0*
- **UltraWeb runs WebAssembly apps.** The first version of the ULTRA OS
  browser loads a `.wasm` (or WebAssembly text) app from `about:demo`, a file
  path, a `file://` URL or an `https://` URL, and runs it in a sandbox: the
  app builds its UI out of real UltraCanvas elements - containers, labels,
  buttons, text inputs, checkboxes - through the element ABI in
  `UltraWeb/guest/ultraweb.h`, and holds only handles to them. An app that
  traps or runs one call for longer than two seconds is stopped and its error
  shown, and its memory cannot grow past 256 MB, so it can neither crash nor
  freeze the browser. `about:demo` is
  built in, and `UltraWeb --check <address>` starts an app without a window.
  HTML pages and JavaScript come in later phases
  (`Docs/UltraWeb/UltraWebProposal.md`). Runs on Linux in this version; the
  framework's WasmHost module, on wasmtime 49, is what it is built on (see the
  framework changelog).

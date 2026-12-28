# UltraWeb

**Status:** Phases 1 and 2 under way. UltraWeb 0.3.0 runs WebAssembly
apps on Linux, with timers, fetch, storage, the clipboard, WebSockets,
peer-to-peer data channels and audio and video calls, and shows web pages
through the HTML reader, with cookies, video and audio, without JavaScript.
**Last Modified:** 2026-12-27
**Author:** UltraCanvas Framework / ULTRA OS

UltraWeb is the ULTRA OS browser. It shows **web pages** - HTML and CSS
laid out as native UltraCanvas elements by the framework's HTML reader, with
links, pictures, back and forward, and no JavaScript yet ([Web
pages](#web-pages)) - and it runs **WebAssembly apps
that build their UI out of UltraCanvas elements**: a URL or a file names a
`.wasm` module, UltraWeb runs it in a sandbox, and the module creates real
UltraCanvas elements — containers, labels, buttons, text inputs, checkboxes —
through the *element ABI*, holding only handles to them. Beside its
elements an app may start timers, fetch from the network under a browser's
rules, keep data across runs, copy text to the clipboard, talk over
WebSockets, and connect to another app peer to peer over WebRTC data
channels (UltraRTC). React or
Angular apps, through a JavaScript engine compiled to WebAssembly, come in
later phases: the plan, the measurements behind it and the
architecture are in [`UltraWebProposal.md`](UltraWebProposal.md). The same
apps also run in Chrome through the UltraWeb runtime, installed once by a
browser extension or served by the site (prototype:
[`UltraWebInTheBrowser.md`](UltraWebInTheBrowser.md)).

## Running it

```bash
UltraWeb                      # opens about:demo
UltraWeb https://example.org/ # a web page
UltraWeb ~/docs/index.html    # a local page (or a folder, listed)
UltraWeb ~/apps/counter.wasm  # a local app (binary .wasm or WebAssembly text)
UltraWeb https://example.org/app.wasm
UltraWeb --check about:demo   # start an app without a window, print what it built
UltraWeb --page example.org   # load a page without a window, print its text
```

The address bar takes the same: a web address (`example.org` is read as
`https://`), a path, a `file://` URL, `about:demo`, or the address of an
app. An address ending in `.wasm` or `.wat`, and `about:` ones, are apps;
everything else opens as a page, and a page address that turns out to serve
`application/wasm` runs as an app. Pages and apps fetched over the network
come through UltraNet with TLS verification on. The status bar shows the
page's address (or the link under the pointer), or what app is running, how
many elements it holds and the engine.

**Tabs.** Each tab holds its own page, with its own back / forward history,
or its own running app; the tab strip sits above the toolbar, which acts on
the active tab. The **+** at the end of the strip, or **Ctrl+T**, opens an
empty tab with the address bar ready for typing; a tab's **×**, or
**Ctrl+W**, closes it (the last tab stays). **Ctrl+Tab** and
**Ctrl+Shift+Tab** go to the next and previous tab, **Ctrl+L** selects the
address. Tabs can be dragged along the strip to reorder them. A tab shows
its page's title (its address for an app); the window's title follows the
active tab. An app in a background tab keeps running. A link that asks for
a new window - `target="_blank"`, a named target, or a page's
`<base target="_blank">` - opens in a new tab, which becomes the active one.

**Settings.** The **Settings** button at the end of the toolbar opens the
settings window. *Display > Theme* is UltraWeb's own look - as the desktop,
light or dark. *Display > Tab style* is how the tabs look: six designs, each
shown by an example - rounded tabs (the default), a filled or an outlined
capsule, boxes, a line below or above the open tab. A choice shows at once
and is kept: the theme by the framework, the tabs' design as `tabDesign` in
`<settings folder>/UltraWeb/settings.json`.

`--check` loads local addresses only (about:, paths, `file://`), starts the
app with an invisible root, and exits 0 when it started — useful for an app's
own build checks. It runs `uc_main` as a first visit would, offline: storage
starts empty and is not kept, timers are accepted and never fire, and fetch
and the clipboard answer `UC_ERR_DENIED`.

`--page` loads a page the way the window does, without a window, and prints
its title, final address, status, charset, warnings and text. It exits 1 for
a failed load or an HTTP error status.

**Language.** The window speaks the user's language: toolbar, tabs, status
bar, downloads, dialogs and error pages, sizes and numbers as the language
writes them. An app's own texts and a web page's are its author's; the log
an app writes and the reason the network library gives for a failed
connection stay English.

## Web pages

A page is fetched by `HTML::PageLoader` and shown by `UltraCanvasWebView`,
both framework pieces (`Docs/UltraCanvas/UltraCanvasHTMLReader.md`):

- **Loading.** The page's charset is read from its BOM, its `Content-Type`,
  or a `<meta charset>`, else it is taken to be UTF-8 when it is and
  Windows-1252 when it is not. Every charset UltraNet's iconv knows is read.
  `<base href>` is honoured. Linked style sheets and the sheets they
  `@import` (up to 32) are fetched before the page is shown, with their
  `url()`s made absolute. Pictures
  load after it, and the page is built again as they arrive.
- **What a page may load.** An http(s) page loads http(s) and `data:`
  resources, an https page no http ones (mixed content), and only a local
  page loads local files. Pages, style sheets and pictures are limited to
  16 MB each, and to 512 resources per page.
- **Cookies.** What a server's `Set-Cookie` stores goes back with the next
  request to its site - the page, its style sheets and pictures, a form's
  POST, a download - so a site can keep its reader logged in. The rules are
  RFC 6265bis: `Expires` and `Max-Age` (at most 400 days), `Domain` and
  `Path`, `Secure` (only over https, and only set over https), `SameSite`
  (`None` needs `Secure`), and the `__Secure-` / `__Host-` prefixes. A
  `Domain` naming a whole suffix (`Domain=co.uk`) is refused. **No
  third-party cookies:** a picture or a style sheet from another site than
  the page's neither sends nor sets one. Redirects are followed one hop at a
  time, so the cookie a login's redirect sets goes with the next request.
  Cookies with an expiry are kept in `<settings folder>/UltraWeb/cookies.txt`
  (`~/.config/UltraCanvas/UltraWeb/cookies.txt` on Linux), session cookies
  end when UltraWeb quits; at most 50 per domain and 3,000 in all, oldest out
  first. **Ctrl+Shift+Delete** clears them all. Sites are told apart by
  their last two labels (three under a generic second level of a country,
  `example.co.uk`; one more under shared hosting suffixes such as
  `github.io`), not by the Public Suffix List. A form's POST to another site
  carries that site's cookies whatever their `SameSite` says - without
  JavaScript a form is only ever sent by the reader's own click. WebAssembly
  apps have no cookies (their fetch is `credentials: "omit"`, below).
- **Video and audio.** `<video>` and `<audio>` play in the framework's video
  player (GStreamer, Media Foundation or AVFoundation), with its play /
  pause, seek bar, time and volume: the first `src` or `<source>` the page
  may load, streamed from http(s) - an https page plays no http stream - or
  a local file from a local page. A rebuild of the page (a new width,
  pictures arriving) keeps it playing; leaving the page stops it. `autoplay`
  starts only a `muted` element (the looping clips pages use as moving
  pictures); anything with sound waits for a click. Sized by CSS or the
  `width` / `height` attributes, else 640 x 360. A build without a media
  framework, or a source the player cannot open, shows the element's
  fallback content (usually a download link). The stream does not go
  through UltraNet, so it carries no cookies; `poster` is not shown yet.
- **Links.** A `#fragment` scrolls without a reload. http(s) links open in
  the view. A local page may open local files. `mailto:`, `tel:` and other
  schemes go to the system's handler. `javascript:` does nothing.
- **History.** Back and forward keep each page's scroll position.
- **Other content.** Plain text shows as text, a picture on a page of its
  own, a folder as a list of its files. A page that cannot be loaded shows
  an error page saying why.
- **Downloads.** A link to anything else - a PDF, a zip, an answer the
  server marks `Content-Disposition: attachment` - opens the save dialog
  in the Downloads folder, named as the server or the address says (the
  name cleaned of folders and hidden dots). The page stays on show, with
  its address and history. A file up to 16 MB is saved from what was
  fetched; a larger one is fetched again and streamed to disk, for as long
  as it takes - there is no time limit, only a server that stops sending for
  30 seconds ends it. A file is written as `<name>.part` and renamed when
  complete, so a broken download leaves no file that looks whole; downloads
  still running when the window closes are cancelled. Nothing is opened
  after it is saved.
- **The downloads list.** The toolbar's **Downloads** button (it reads
  "Downloads (2)" while two run) shows or hides a panel above the status
  bar, which opens by itself when a streamed download starts. Each
  download of this run has a row: its name, then how far it got
  ("5.3 MB of 20 MB (26%) - 1.8 MB/s, 9 s left", rewritten as it goes:
  the speed is smoothed over the last seconds, the time left follows from
  it, and with no size from the server it reads "3 MB so far -
  1.8 MB/s") or how it ended
  ("Saved - 20 MB", "Failed: the server answered 404", "Cancelled").
  A running one has **Cancel**; a saved one **Open** and **Show folder**,
  which go to the system's default application; a finished one
  **Remove**, which drops the row and keeps the file. **Clear finished**
  drops every finished row. A name longer than 36 characters is cut in the
  middle with "…" - keeping its start and its extension - so the state
  keeps its room; the whole name is the row's tooltip. The list is not kept
  across runs.
- **Forms.** Text and password fields, text areas, checkboxes, radio
  groups, dropdowns and buttons are real widgets. A submit button or Enter
  sends the form: GET opens the action with the fields as its query, POST
  sends them (urlencoded, multipart or plain text) and shows the answer.
  What was typed survives a rebuild of the page. A file input opens the
  file dialog and its files are uploaded as multipart parts; a click on a
  `<label>`'s text acts on its control.
- **No JavaScript.** `<script>` is not run, `<noscript>` is shown.
- **Layout** is the HTML reader's: blocks, inline text, tables, floats,
  flex and grid, backgrounds, `@media` at the window's width (the page is
  built again when the width changes). See the reader's doc for its limits.

### The sandbox

| What an app can do | How |
|---|---|
| Build and change its UI | the element ABI below; every handle, pointer and length is checked |
| Hear what the user does | `uc_listen` + its `uc_event` export (click, text change, Enter, toggle) |
| Run code later, or every so often | `uc_timer_start` / `uc_timer_stop`: up to 256 timers, 4 ms at the shortest |
| Talk to its server, and to others that allow it | `uc_fetch`: http(s) through UltraNet, TLS verified, no cookies — same origin freely, other origins under CORS (below) |
| Remember things across runs | `uc_storage_*`: key/value bytes, 5 MB per origin, kept on disk |
| Copy text for the user | `uc_clipboard_write`, only while it handles a click, a toggle or an edit |
| Keep a connection to its server open | `uc_ws_*`: WebSockets (ws / wss) through UltraNet, TLS verified, no cookies, the app's origin in an `Origin` header (below) |
| Talk to another app directly | `uc_rtc_*`: WebRTC peer connections and data channels through UltraRTC, DTLS-encrypted; the app does its own signalling (below) |
| Make a call | `uc_rtc_audio_add` / `uc_rtc_video_add`: audio and video tracks; the camera and the microphone **only once the user allows it** in the tab's bar; pictures in a `VideoTile` (below) |
| Log | `uc_log` (stderr in this version, where UltraWeb also says why it refused a fetch or a clipboard write) |
| Clocks, random numbers, stdout/stderr | WASI preview 1 |

What it cannot do: open files (WASI has no preopened directories), read the
environment, the arguments or the clipboard, send cookies or reach a URL the
fetch rules below forbid, or touch an element it did not create. Limits per
app: **2 s per call** into it (a call that runs longer is interrupted and the
app stopped), **256 MB** of memory (a `memory.grow` past it fails),
**20,000 elements**, **1 MB** per text property, **16 fetches** open at
once (a finished one counts until it is closed), **8 WebSockets**, **4
peers** with **16 channels** and **4 audio and 4 video tracks** each. An app that traps, or is
stopped, is torn down and its error shown in its place; it cannot crash or
freeze the browser.

#### The fetch rules

They are a browser's `fetch` with `credentials: "omit"`, decided in
`Apps/UltraWeb/host/UltraWebFetch.cpp`:

- **Schemes:** http and https only. An **https app cannot fetch http**, and
  a redirect to http (or to any other scheme) is refused as well.
- **The app's origin** is the scheme, host and port it was loaded from. A
  relative URL is resolved against the app's address (RFC 3986), so
  `uc_fetch("data.json")` from `https://x.org/app/main.wasm` asks
  `https://x.org/app/data.json`. A request to the app's own origin may use
  any method (`GET`, `POST`, `PUT`, `DELETE`, `PATCH`, `HEAD`) and content
  type, and its answer — every header but `Set-Cookie` — reaches the app.
- **Another origin** gets an `Origin` header and only *simple* requests:
  `GET`, `HEAD`, or `POST` as `text/plain`, `application/x-www-form-urlencoded`
  or `multipart/form-data`. Anything else would need a CORS preflight, which
  UltraWeb does not send yet, so it is refused before it leaves. The answer
  reaches the app only when the server sent `Access-Control-Allow-Origin: *`
  or the app's own origin, and then only the CORS-safelisted headers
  (`Content-Type`, `Content-Length`, `Cache-Control`, `Content-Language`,
  `Expires`, `Last-Modified`, `Pragma`) and those it lists in
  `Access-Control-Expose-Headers`. A redirect to another origin is judged
  the same way, by where it ended.
- **An app from a file or about:** has no origin: it can fetch absolute
  http(s) URLs only, every one counts as another origin, and only
  `Access-Control-Allow-Origin: *` lets the answer in (it sends
  `Origin: null`, which a server's `null` does not match).
- A URL with a user name or password in it is refused; up to 5 redirects
  are followed; a response may be 16 MB, a request body 4 MB, a request
  30 s. A transfer cut off midway (a timeout, a lost connection) is a
  failure, `UC_ERR_NETWORK`, never a short body.

#### Storage

One store per origin — for an app from a file, per file, whatever path
named it; for `about:demo`, its own — under
`<settings folder>/UltraWeb/storage/` (`~/.config/UltraCanvas/UltraWeb/storage`
on Linux), one JSON file each with keys and values in base64, since they
are bytes. A store is written a turn after a change and when the app
closes, through a temporary file and a rename. Keys up to 1 KB; 5 MB per
store, keys and values counted plus 32 bytes per key; a `uc_storage_set`
that would go past it fails and leaves the old value.

#### WebSockets

`uc_ws_open` takes a `ws:` or `wss:` address (an `http(s):` one counts as
`ws(s):`), or one relative to the app's address, and a comma-separated list
of subprotocols. The rules are a browser's: there is no CORS for
WebSockets, so the request carries the app's origin in an `Origin` header
(`null` for an app from a file or about:) and the **server** decides
whether to accept it; no cookies are sent; an https app opens `wss:` only.
`UC_EVENT_WS` comes when the socket opens, when it closes or fails, and when
a message arrives while none was waiting - the app reads with
`uc_ws_receive` until `UC_ERR_NOT_FOUND`, so a burst of messages is one call
into it, not one each. A message is 1 MB at most either way, and up to 4 MB
of unread messages wait (past that the oldest go, and the console says
so). `uc_ws_state` is `UC_WS_CONNECTING`, `UC_WS_OPEN`, `UC_WS_CLOSED` (with
`uc_ws_close_code` the code the other side gave) or the failure
(`UC_ERR_NETWORK`, `UC_ERR_LIMIT` for a message over 1 MB). `uc_ws_close`
sends 1000 or an application code (3000-4999) and forgets the socket. A
handshake blocks, so each socket connects on a thread of its own; UltraNet
reports every socket of the process through one set of callbacks, which
UltraWeb's router fronts, handing other modules' sockets on
(`host/UltraWebNetworkSocket.cpp`).

#### Peer connections

`uc_rtc_peer_open` takes an `RTCConfiguration`-shaped JSON
(`{"iceServers": [{"urls": ..., "username": ..., "credential": ...}]}`; up
to 8 `stun:`, `turn:` or `turns:` addresses) and opens a peer on UltraRTC;
`uc_rtc_channel_open` opens a data channel (ordered or not, reliable or
with a resend limit). Negotiation is automatic: the first channel makes the
offer, a remote offer makes the answer. **The app does the signalling**: it
sends what `UC_RTC_LOCAL_DESCRIPTION` and `UC_RTC_CANDIDATE` events carry to
the other side - over a WebSocket or a fetch - and hands what comes back to
`uc_rtc_set_remote` and `uc_rtc_add_candidate`, untouched, so the DTLS
fingerprint check holds end to end. Every event of a peer - descriptions,
candidates, the connection state, channels opening and closing, messages -
waits in the peer's queue: `UC_EVENT_RTC` (detail: the peer) says there is
one, and `uc_rtc_poll` reads them, as `uc_ws_receive` reads messages. An app
from the network connects through **TURN relays only**, so the other side
never learns this machine's local addresses (browsers hide them behind mDNS
names, which UltraRTC cannot yet); an app from a file or about: may connect
directly. Limits: 256 KB a message, 1,000 events waiting a peer (past that
the oldest messages go). The engine's events are posted to the UI thread;
UltraWeb installs no process-wide dispatcher (`host/UltraWebNetworkRtc.cpp`).

#### Calls (ABI v4)

An app adds audio (Opus) and video (VP8) tracks to a peer -
`uc_rtc_audio_add(peer, mid, direction)` and `uc_rtc_video_add(peer, mid,
direction, width, height, fps, kbps)` - on both sides with the same media
id, then the side that calls makes the offer with `uc_rtc_offer` (tracks do
not start a negotiation by themselves; the answer follows by itself). A track
the other side added and this side has not arrives as `UC_RTC_TRACK`, and
`UC_RTC_TRACK_OPEN` / `UC_RTC_TRACK_CLOSE` say when media flows and stops.
Received audio plays with `uc_rtc_playback`; received pictures show in a
**`VideoTile`** element (`uc_create("VideoTile")`; its `TEXT` is the caption
without a picture, `UC_PROP_FIT` contain or cover, `UC_PROP_MIRRORED`) with
`uc_rtc_video_show(track, tile)`. The pixels go from the engine to the tile
on their own thread, never through the app's memory, so a call costs the
app nothing of its 2 s per call. `uc_rtc_track_enabled` mutes a track or
turns its camera picture off while the device keeps running.

**The camera and the microphone are the user's.** The first
`uc_rtc_camera(track, on, selfView)` or `uc_rtc_microphone(track, on)` of an
app shows a bar above the app in its tab - "x.org wants to use your camera",
**Allow** / **Block** - and the call returns at once; what became of it
arrives as `UC_RTC_PERMISSION` (on, blocked, or allowed but the device would
not open). The answer is kept for the app's origin in
`<settings folder>/UltraWeb/permissions.txt`, so the bar asks once; an app
the user blocked is refused at once (`UC_ERR_DENIED`) after that.
**Ctrl+Shift+Delete** forgets these answers with the cookies. The camera's
own pictures show, mirrored, in the `selfView` tile. Closing the peer, or
the tab, stops the devices.

## Writing an app

The contract is one C header, [`UltraWeb/guest/ultraweb.h`](../../UltraWeb/guest/ultraweb.h):
element kinds, property and event ids, error codes, and the imports (module
`ultracanvas`). The host includes the same header, so the numbers cannot
disagree. The model:

- The host owns the elements; the app holds `uint32_t` handles.
  `UC_ROOT_HANDLE` (1) is the app's area of the window, a flex column.
- The app exports `uc_main()`, which builds the UI and returns, and — if it
  listens to anything — `uc_event(handle, event, detail)`. It is a WASI
  *reactor*: no `main`, its state lives between calls.
- Strings cross as (pointer, length) in the app's own memory, UTF-8.
- Every import returns `UC_OK` or a negative `UC_ERR_*`; nothing an app
  passes can crash the host.
- Changes the app makes do not raise events back into it.
- Events of the app itself — a timer firing, a fetch finishing — come
  through the same `uc_event`, with handle `UC_NO_HANDLE` (0), event
  `UC_EVENT_TIMER` or `UC_EVENT_FETCH`, and the timer's or the fetch's id
  as the detail. They never arrive while the app is inside a call: one that
  is ready meanwhile waits until the call has returned.

A counter in C:

```c
#include "ultraweb.h"
#include <stdio.h>
#include <string.h>

static uint32_t button, label;
static int clicks;

static uint32_t Add(uint32_t parent, const char* kind) {
    uint32_t h = uc_create(kind, strlen(kind));
    uc_insert(parent, h, UC_NO_HANDLE);
    return h;
}
static void SetText(uint32_t h, const char* text) { uc_set_text(h, UC_PROP_TEXT, text, strlen(text)); }

UC_EXPORT(uc_main) void uc_main(void) {
    uc_set_number(UC_ROOT_HANDLE, UC_PROP_PADDING, 16);
    uint32_t row = Add(UC_ROOT_HANDLE, UC_KIND_CONTAINER);
    uc_set_number(row, UC_PROP_DIRECTION, UC_DIRECTION_ROW);
    uc_set_number(row, UC_PROP_GAP, 12);
    button = Add(row, UC_KIND_BUTTON);
    SetText(button, "Count");
    uc_listen(button, UC_EVENT_CLICK);
    label = Add(row, UC_KIND_LABEL);
    SetText(label, "Clicked 0 times");
}

UC_EXPORT(uc_event) void uc_event(uint32_t handle, uint32_t event, int32_t detail) {
    if (handle == button && event == UC_EVENT_CLICK) {
        char text[64];
        snprintf(text, sizeof text, "Clicked %d times", ++clicks);
        SetText(label, text);
    }
}
```

Timers, fetch and storage, in a few more lines — a clock that keeps its
start time across runs and reads a greeting from its own server:

```c
static int32_t tick, hello;
static uint32_t clock_label, greeting;

UC_EXPORT(uc_abi_version) int32_t uc_abi_version(void) { return 2; }   /* the services are v2 */

UC_EXPORT(uc_main) void uc_main(void) {
    clock_label = Add(UC_ROOT_HANDLE, UC_KIND_LABEL);
    greeting = Add(UC_ROOT_HANDLE, UC_KIND_LABEL);
    char first[32];
    int32_t n = uc_storage_get("first-run", 9, first, sizeof first);   /* UC_ERR_NOT_FOUND the first time */
    if (n < 0) uc_storage_set("first-run", 9, "today", 5);
    tick = uc_timer_start(1000, 1);                                    /* every second */
    hello = uc_fetch("hello.txt", 9, UC_METHOD_GET, 0, 0, 0, 0);       /* relative: the app's own origin */
}

UC_EXPORT(uc_event) void uc_event(uint32_t handle, uint32_t event, int32_t detail) {
    static int seconds;
    if (handle == UC_NO_HANDLE && event == UC_EVENT_TIMER && detail == tick) {
        char text[32];
        snprintf(text, sizeof text, "%d s", ++seconds);
        SetText(clock_label, text);
    } else if (handle == UC_NO_HANDLE && event == UC_EVENT_FETCH && detail == hello) {
        char body[256];
        if (uc_fetch_status(hello) == 200) {
            int32_t length = uc_fetch_body(hello, body, sizeof body - 1);
            body[length < (int32_t)sizeof body - 1 ? length : (int32_t)sizeof body - 1] = 0;
            SetText(greeting, body);
        }
        uc_fetch_close(hello);
    }
}
```

Build it with [wasi-sdk](https://github.com/WebAssembly/wasi-sdk) (version 34
was used to verify everything here):

```bash
<wasi-sdk>/bin/clang --target=wasm32-wasip1 -O2 -mexec-model=reactor \
    -I UltraWeb/guest counter.c -o counter.wasm
UltraWeb --check counter.wasm && UltraWeb counter.wasm
```

C++ with exceptions needs the standard exception encoding, which is what
wasmtime runs:

```bash
SYSROOT=<wasi-sdk>/share/wasi-sysroot
<wasi-sdk>/bin/clang++ --target=wasm32-wasip1 --sysroot=$SYSROOT -O2 -mexec-model=reactor \
    -fwasm-exceptions -mllvm -wasm-use-legacy-eh=false -L$SYSROOT/lib/wasm32-wasip1/eh -lunwind \
    -I UltraWeb/guest app.cpp -o app.wasm
```

An app may also be WebAssembly text: [`about:demo`](../../Apps/UltraWeb/host/generate_demo_app.py)
is one, generated so its string offsets cannot drift. An app built for a
newer ABI can export `uc_abi_version()`, returning the `UC_ABI_VERSION` it
needs; an older UltraWeb then refuses it with a message instead of failing
in the middle.

### Element ABI at a glance (v4)

| Kind (`uc_create`) | Text properties | Number properties | Events |
|---|---|---|---|
| `Container` (flex column; row with `UC_PROP_DIRECTION`) | — | `DIRECTION`, `GAP`, `PADDING`, `ALIGN`, `BACKGROUND` | — |
| `Label` (wraps at its width) | `TEXT` | `FONT_SIZE`, `TEXT_COLOR`, `BACKGROUND` | — |
| `Button` | `TEXT` | `FONT_SIZE` | `CLICK` |
| `TextInput` (240 × 28 unless sized; `WIDTH` 0 makes it automatic) | `TEXT`, `PLACEHOLDER` | `FONT_SIZE` | `CHANGE`, `SUBMIT` |
| `Checkbox` | `TEXT` | `CHECKED` | `TOGGLE` (detail 1 / 0) |
| `VideoTile` (v4; 320 × 240 unless sized) | `TEXT` (the caption without a picture) | `FIT` (`UC_FIT_CONTAIN` / `COVER`), `MIRRORED` | — |
| every kind | | `ENABLED`, `VISIBLE`, `WIDTH`, `HEIGHT` (px, 0 = automatic), `GROW` | |

The root takes the container properties too. Nothing is stretched unless
the app asks: a container puts each child at its own size, at the start of
its cross axis (the left of a column, the top of a row). `UC_PROP_ALIGN`
says otherwise — `UC_ALIGN_CENTER`, `UC_ALIGN_END`, or `UC_ALIGN_STRETCH`,
which fills the column's width (the row's height) for every child whose size
on that axis is automatic; a child with a set width keeps it, so a full-width
text input is one with `WIDTH` 0 in a stretching column. Text still wraps at
the width it has. What an app sets on the root goes when the app goes, so
the next one starts from the window's defaults. `uc_get_number` of
`WIDTH` / `HEIGHT` answers the laid-out size, and `uc_bounds` the box in the
app area — both as of the last layout pass, so not yet right after a change
(a synchronous layout flush is Phase 4 of the plan). Colours are `0xRRGGBBAA`.

| Service | Imports | Arrives as |
|---|---|---|
| Timers | `uc_timer_start(delayMs, repeat)` → id, `uc_timer_stop(id)` | `uc_event(0, UC_EVENT_TIMER, id)` |
| Fetch | `uc_fetch(url, method, body, contentType)` → id; `uc_fetch_status`, `uc_fetch_body`, `uc_fetch_header`, `uc_fetch_close` | `uc_event(0, UC_EVENT_FETCH, id)` once, finished or failed |
| Storage | `uc_storage_get`, `uc_storage_set`, `uc_storage_remove`, `uc_storage_key(index)`, `uc_storage_clear` | — |
| Clipboard | `uc_clipboard_write(text)` | — |
| WebSockets (v3) | `uc_ws_open(url, protocols)` → id; `uc_ws_state`, `uc_ws_send(data, binary)`, `uc_ws_receive`, `uc_ws_close_code`, `uc_ws_close(code, reason)` | `uc_event(0, UC_EVENT_WS, id)`: opened, closed or failed, or a message while none waited |
| Peers (v3) | `uc_rtc_peer_open(config)` → id; `uc_rtc_set_remote`, `uc_rtc_add_candidate`, `uc_rtc_channel_open` → channel id, `uc_rtc_send`, `uc_rtc_channel_close`, `uc_rtc_poll`, `uc_rtc_peer_close` | `uc_event(0, UC_EVENT_RTC, peer)` when an event waits where none did |
| Calls (v4) | `uc_rtc_audio_add`, `uc_rtc_video_add` → track id; `uc_rtc_offer`, `uc_rtc_microphone`, `uc_rtc_camera(track, on, selfView)`, `uc_rtc_playback`, `uc_rtc_video_show(track, tile)`, `uc_rtc_track_enabled` | the peer's events: `UC_RTC_TRACK`, `TRACK_OPEN`, `TRACK_CLOSE`, `PERMISSION` |

An app that uses the v3 services exports `uc_abi_version` returning 3, one
that makes calls 4. The
results a service adds to the element ABI's: `UC_ERR_NOT_FOUND` (no such
key, header, timer, fetch, socket, peer or channel, or nothing waiting), `UC_ERR_DENIED` (the sandbox does not allow
it, or this UltraWeb lacks the service), `UC_ERR_NETWORK` (no complete
answer). `uc_fetch_status` is the HTTP status (an error status such as 404
is an answer, not a failure), 0 while running, or the failure. Everything
an import copies out works like `uc_get_text`: at most the capacity, and the
full length returned.

## How it is built

```
Apps/UltraWeb/
├── main.cpp                  window, --check, --page, --version
├── ui/UltraWebWindow.*       tab strip, address bar, back / forward, downloads, settings, status bar; shortcuts
├── ui/UltraWebTab.*          one tab: its area (UC_ROOT_HANDLE) or web view, history, title, status
├── ui/UltraWebDownloadsPanel.*  the downloads panel: a row per download, Cancel / Open / Show folder / Remove
└── host/
    ├── UltraWebGuest.*       the bridge: handle table, the imports, events → uc_event, timers, fetches
    ├── UltraWebFetch.*       the fetch rules (origin, mixed content, CORS)
    ├── UltraWebNetworkFetch.cpp  the UltraNet service that sends an app's fetch
    ├── UltraWebSocket.*      the WebSocket rules (ws / wss, mixed content, origin, subprotocols)
    ├── UltraWebNetworkSocket.cpp  the UltraNet service that opens an app's WebSockets
    ├── UltraWebRtc.*         the peer interface and its rules (configuration, TURN-only from the network)
    ├── UltraWebNetworkRtc.cpp  the UltraRTC service behind an app's peers and calls
    ├── UltraWebPermissions.*  what the user answered for an app's camera and microphone, per origin
    ├── UltraWebStorage.*     the per-origin store and its file
    ├── UltraWebLoader.*      address → module bytes (about:, file, file://, http(s) via UltraNet)
    ├── UltraWebPages.*       the page services (UltraNet, files, URLs, charsets, redirects); app or page?
    ├── UltraWebCookies.*     the jar every tab shares (UltraNetCookieJar, which holds the rules)
    ├── UltraWebDownloads.*   saving a download: bytes through a part file, or streamed via UltraNet
    ├── UltraWebDownloadList.*  this run's downloads and their states (no UI)
    ├── UltraWebDemoApp.h     about:demo (generated by generate_demo_app.py)
    └── generate_demo_app.py
Apps/UltraWeb/browser/        the runtime for Chrome and Firefox, its extension and a sample site
                              (UltraWebInTheBrowser.md)
UltraWeb/guest/ultraweb.h     the ABI, shared by host and guests
UltraCanvas/{include,core}/WasmHost/   the WebAssembly runner (Masterfile_modules.md §15)
```

- **WasmHost** wraps wasmtime 49.0.2 (its prebuilt C API, downloaded and
  hash-checked by `cmake/UltraCanvasWasmtime.cmake`, or
  `-DULTRACANVAS_WASMTIME_DIR=<unpacked c-api>` offline). On by default on
  Linux and on Windows (MSYS2 CLANG64 / CLANGARM64). wasmtime publishes no
  library for that Windows ABI (`gnullvm`), so there the build compiles
  its C API from wasmtime's source release with Cargo: that needs the
  native Rust toolchain (`pacman -S mingw-w64-clang-x86_64-rust`, or
  `-aarch64`) and takes a few minutes the first time. On macOS it is
  opt-in (`-DULTRACANVAS_ENABLE_WASM_HOST=ON`) and not yet built in CI.
  Without an engine UltraWeb starts and says it cannot run apps, and how
  to get one. The binary is about
  38 MB, most of it the statically linked engine.
- A guest runs on the UI thread. A failure after start is reported on a
  later turn, never from inside the element callback that ran the guest, and
  an element a guest releases while its own callback runs (a button removing
  itself) is kept alive until that call has unwound.
- The services are handed to the bridge (`GuestServices`): the window gives
  it the application's timers, UltraNet, a store on disk, the system
  clipboard and UltraRTC; the tests give it fakes. Timer and network
  callbacks hold the guest weakly, and its destructor stops its timers,
  cancels its fetches, closes its sockets ("going away") and its peers (a
  closed tab is a hung-up call) and writes its store, so nothing reaches an
  app that is gone.
- Tests: `Tests/WasmHostTest.cpp` (the runner) and
  `Tests/UltraWebGuestTest.cpp` (the bridge, the fetch rules, the store and
  the loader, against inline guests and `about:demo`, with fake timers,
  network and clipboard); neither needs a display, a network or a wasm
  toolchain. Pages: `Tests/HTMLPageLoaderTest.cpp` and
  `Tests/WebViewTest.cpp`, against a fake web; `Tests/UltraWebRealtimeTest.cpp`,
  WebSockets, peers and calls - the rules, guests against fake services
  (tracks, the permission answers, pictures into a tile), the permission
  store, then UltraNet against a loopback WebSocket server and two UltraRTC
  peers exchanging data-channel messages and video in one process;
  `Tests/UltraWebTabTest.cpp` also shows the permission bar;
  `Tests/HTMLMediaTest.cpp`,
  video and audio; `Tests/UltraWebCookiesTest.cpp`, the page services with
  cookies against a loopback server (the jar's rules:
  `Tests/UltraNet/test_cookie_jar.cpp`).

## Not yet

In the order of the plan (Phase 1 of `UltraWebProposal.md` §10, then the
later phases): manifests, `<link rel="ultraweb-app">` and `.ucpkg` packages;
a compiled-module cache; per-app permissions — with them reading the
clipboard, fetching beyond the app's origin without CORS, a larger store,
and keeping a private-network address from a public app; CORS preflight
requests; C++ element proxies generated from the framework headers; the
macOS, Windows and packaging builds. For pages (Phase 2): bookmarks, a
history, the downloads list and the open tabs kept across runs; a cookie
manager (one site's cookies, blocking a site); a `<video>`'s poster and
text tracks; then modern layout beyond flex and grid, the live DOM, and
JavaScript. For real-time apps ([`UltraWebRTCIntegration.md`](UltraWebRTCIntegration.md)):
`about:call`, a built-in two-tab call (W4); choosing the camera and the
microphone (UltraRTC opens the defaults); a mark on the tab while a device
runs; then WebRTC for pages once JavaScript arrives.

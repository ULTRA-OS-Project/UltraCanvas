# ULTRA OS modules and libraries: an overview

A short summary of every module and library in the ULTRA OS / UltraCanvas
project: what each one is for, what it can do, and how far it has been built.
The authoritative registry, with the full public function surface of every
module, is [`Masterfile_modules.md`](../Masterfile_modules.md). Each module's
own documentation is under `Docs/Modules/<Name>/` or `Docs/UltraCanvas/`. For
how UltraCanvas compares with Qt, GTK and others, see
[UltraCanvasComparison.md](UltraCanvasComparison.md).

Most modules are built on well-established open-source libraries rather
than written from scratch: the module gives applications one stable API and
keeps the library behind it out of its public headers, so a library can be
replaced without touching the applications. A few, such as SmartHome,
UltraCloud and FileLoader, need no third-party library at all. The libraries
each module uses are listed at the end of this document, in
[Open-source libraries the modules build on](#open-source-libraries-the-modules-build-on).

**Status legend:** ✅ implemented and in the build · 🟡 partly implemented ·
📝 specified or proposed only

---

## Overview table

| Module | Purpose in one line | Status |
|---|---|---|
| [UltraCanvas core](#ultracanvas-core) | Cross-platform C++20 UI, rendering, layout and events | ✅ |
| [Chart and diagram plugins](#chart-diagram-and-code-plugins) | About 70 charts, diagrams, gauges and codes as UI elements | ✅ |
| [UltraLocalisation](#ultralocalisation) | The text of every application in the person's language: `Tr`, catalogues, plurals, regional formats | ✅ |
| [FileLoader](#fileloader) | Loads, saves and converts every user file through one facade | ✅ |
| [File-format plugins](#file-format-plugins) | Vector, document, 3D-model, video and text format readers and writers | ✅ |
| [HTMLReader](#htmlreader) | HTML + CSS parsed and laid out as native elements | ✅ |
| [PixelFX](#pixelfx) | Bitmap processing and analysis engine | ✅ |
| [AudioFX](#audiofx) | Effects on sound: dynamics, loudness, filters, equalisers, noise reduction, echo, reverb, modulation, speed, time stretch | 🟡 |
| [VideoFX](#videofx) | Headless video editing and export on FFmpeg | ✅ |
| [IODeviceManager](#iodevicemanager) | Printers, scanners and cameras behind one API | 🟡 |
| [OCR](#ocr) | Text recognition in images and scanned pages | 🟡 |
| [Vectorizer](#vectorizer) | Bitmap to SVG tracing | ✅ |
| [QRCode and Barcode](#qrcode-and-barcode) | Generating QR codes and 1D barcodes | ✅ |
| [UltraNet](#ultranet) | Networking: HTTP(S), WebSocket, FTP, TCP/UDP, TLS, DNS | ✅ |
| [NetworkMonitor](#networkmonitor) | System-wide socket table with the owning process | ✅ |
| [UltraDatabase](#ultradatabase) | Named database connections with mandatory parameter binding | 🟡 |
| [UltraCrypt](#ultracrypt) | Hashing, AEAD encryption, key derivation, secure random | ✅ |
| [UltraVault](#ultravault) | System-wide store for credentials and secrets | 🟡 |
| [VirtualFS](#virtualfs) | Archives as folders, compression, RAM discs | ✅ |
| [UltraCloud](#ultracloud) | Cloud storage accounts, uploads and share links | ✅ |
| [UltraSite](#ultrasite) | Builds a website's finished HTML, CSS and scripts for any static host | ✅ |
| [UltraAI](#ultraai) | Provider-agnostic AI: LLM, speech, vision, generation | ✅ |
| [UltraMessage](#ultramessage) | Messages, notifications and commands between applications | 🟡 |
| [UltraIM](#ultraim) | Instant messaging: one API over ChatCube Direct, Matrix, Telegram, Mastodon, Mattermost, Zulip, Signal, XMPP and IRC | ✅ |
| [UltraRTC](#ultrartc) | Real-time communication (WebRTC): peer-to-peer links, data channels, audio and video calls | ✅ |
| [WasmHost](#wasmhost) | Sandboxed WebAssembly runtime for applications | 🟡 |
| [UltraWin](#ultrawin) | Windows applications on Linux as native windows | 🟡 |
| [UltraAndroid](#ultraandroid) | Android applications on Linux as native windows | 📝 |
| [UltraScript](#ultrascript) | Scripting and automation language (an AppleScript equivalent) | 🟡 |
| [SmartHome](#smarthome) | Smart-home devices: Matter, Thread, Zigbee, Z-Wave, KNX | ✅ |
| [OAuth sign-in service](#oauth-sign-in-service) | Server that brokers OAuth2 sign-ins for mail and cloud | ✅ |

---

## UI and rendering

### UltraCanvas core

**Purpose:** the universal UI layer of ULTRA OS. One C++20 code base
renders every application on Windows, Linux, macOS, WebAssembly (experimental)
and Android (in progress). It is one shared library per platform, and most
UI-free modules are linked into it.

**Capabilities:**
- About 60 UI elements: text inputs, code and Markdown editor, rich-text
  editor with ODT/DOCX round trips, buttons, choices, sliders, menus,
  toolbars, tabs, split panes, a virtualised list and table view, tree view,
  file browser, date / time / colour pickers, dialogs, tooltips, toasts,
  media players and recorders, a video timeline, an image viewer, a paint
  surface and a vector editing canvas.
- Cairo + Pango + HarfBuzz rendering: gradients, paths, compositing, HiDPI,
  Unicode and complex scripts, plus an OpenGL surface.
- A CSS-style layout engine (Flex, Grid, Block), a theme with colour roles
  for light and dark, event bubbling and capture, drag and drop, clipboard.
- Accessibility bridges for AT-SPI, UI Automation and NSAccessibility.
- Desktop integration: file associations, trash, single instance, folder
  watching, volume monitor, hardware info, spell checker, printing,
  shortcuts and app bundles, host file icons.
- Raster editing (`UCRasterDocument`: layers, selection, brush engine) and
  vector editing (`VectorStorage`, Bézier paths, gradient editor).
- Data formats: JSON (yyjson), vector and 3D-model storage, a CAD palette.

**Docs:** `Docs/UltraCanvas/UltraCanvasUIElements.md` (the element catalogue)
and about 100 component docs in `Docs/UltraCanvas/`.

### Chart, diagram and code plugins

**Purpose:** ready-made visualisation elements in the same library, under
`UltraCanvas/Plugins/{Charts,Diagrams,QRCode,Barcode}`.

**Capabilities:**
- **About 35 chart types:** line, bar, area, scatter, pie and donut,
  sunburst, treemap, bubble, funnel, waterfall, Marimekko, radar, polar,
  heatmap, contour and 3D surface, 3D scatter, spectrogram, candlesticks,
  Gantt, Kanban, timeline. A chart engine lets you write new chart types.
- **32 diagram types (26 diagrams and 6 infographics):** flow chart, UML class and sequence, ER, SysML
  requirements, PERT, mind map, Sankey, Venn, word cloud, fishbone, git
  graph, node editor, parliament, matrices / House of Quality, ticker board,
  gauges (including the framework's progress bar).

**Docs:** every chart, diagram and infographic by name, with its variants:
[UltraCanvasShowcaseCatalogue.md](UltraCanvasShowcaseCatalogue.md).

### UltraLocalisation

**Purpose:** shows the text of every application in the person's language.
`Tr("Save")` looks up the translation of the English text written in the
code, so no application has its own translation system.

**Capabilities:**
- Four calls: `Tr`, `TrC` (with a context, `"button|Open"`), `TrN` (plurals
  by the language's CLDR rule) and `TrF` (placeholders `{0}`, `{1}`, ...).
- Three layers of JSON catalogues, looked up in order: the application's own
  set, the base sets of its kind (video editing, banking, shopping, ...) and
  the standard set, then the English text itself. A catalogue in the
  settings folder's `locale/` overrides the shipped one.
- Regional tags fall back step by step (`zh-Hant-TW` → `zh-Hant` → `zh`).
- The language comes from `--lang`, `ULTRACANVAS_LANG`, `Language.conf` or
  the desktop's languages, and can change while the application runs.
- Numbers, dates, times and sizes written the way the person's region writes
  them.
- Catalogues in about thirty languages, drafted with UltraAI
  (`ultralocalisation-draft`) and checked in CI; the localisation editor
  (`UltraCanvasLocalisationEditor`, the UOS-Localisation app) shows every
  set in one grid to review and merge.

**Docs:** `Docs/Modules/UltraLocalisation/README.md`,
`Docs/UltraCanvas/UltraCanvasLocalisationEditor.md`.

---

## Files and media

### FileLoader

**Purpose:** the one way an application loads, saves or converts a user
file, so no application has its own format list or reader code.

**Capabilities:**
- Loads from paths or `http(s)://` URLs. Decompresses gzip, zlib,
  Zstandard and LZ4 transparently.
- Keeps a runtime inventory of which formats the current build reads and
  writes, and which plugin provides each one. Every Open / Save dialog's
  file types come from it.
- Stores save settings per format (JPEG quality, PNG compression, TIFF codec
  and so on) once, for every application.
- Lets an application register its own codecs (`RegisterMediaCodec`).

**Docs:** `Docs/Modules/FileLoader/README.md`, `formats.md` (the full
load / save matrix).

### File-format plugins

**Purpose:** the per-format readers and writers behind FileLoader, under
`UltraCanvas/Plugins/`.

**Capabilities:**
- **Vector:** SVG, XAR, EPS, CDR, PDF, EMF, WMF, AI, DXF, and DWG (a native
  decoder for R13 to R2018).
- **Documents:** ODT and DOCX (read and write), DOC, legacy XLS (OLE2,
  including encrypted Office files), eBooks, LaTeX documents and formulas,
  PDF through MuPDF (view, search, print), Markdown.
- **3D models:** STL, OBJ, PLY, 3DS, FBX, COLLADA, STEP, X3D, Blend,
  Alembic, MS3D, DirectX `.x`. They are rendered to bitmaps or shown in the
  STL element.
- **Video:** WebM, plus the platform media frameworks for playback.

### HTMLReader

**Purpose:** the framework's single implementation of reading HTML and CSS.

**Capabilities:** an HTML parser and document model, CSS style sheets and
the cascade, building native UltraCanvas elements from a page, a page loader,
HTML forms (filled in and submitted), import into rich documents, and the
`UltraCanvasWebView` element. There is no JavaScript. UltraWeb and the
Markdown / rich-text paths use it.

### PixelFX

**Purpose:** the bitmap processing and analysis engine, built on libvips.

**Capabilities:** more than 300 operations in 14 categories: arithmetic,
colour-space conversion (RGB, HSV, Lab, CMYK, XYZ …), format and bit-depth
casts, filtering (convolution, edges, blur, sharpen), histograms,
morphology, FFT / frequency domain, geometric transforms, and metadata
decoding (EXIF and others). UltraPaint and UltraViewer use it.

**Docs:** `Docs/Modules/PixelFX/README.md`.

### AudioFX

**Purpose:** effects on decoded sound, for every application: a buffer of
float samples and one function per effect.

**Capabilities:** 26 effects - gain, normalize, compressor, limiter, gate, fades;
matching the loudness; reducing steady noise, learnt or found by itself;
low-pass, high-pass, band-pass, bass and treble shelf; a parametric and a
ten-band graphic equaliser; echo and reverb; tremolo, flanger and vibrato;
saturation and bit crush; speed, tempo at the same pitch (time stretch) and
reverse - effect chains, loudness in LUFS
with range and true peak (EBU R 128), the peak and the waveform envelope, and a bridge that loads, saves and plays
through the framework's own sound. Part of the shared core on every platform,
with KissFFT compiled in. The demo app's *Audio FX* page is a live playground
on it: choose a track, apply an effect, hear and see the result.

**Planned:** expander, pitch shift as one function, spectrum and tempo, removing clicks, processing in blocks for long
files and live sound.

**Docs:** `Docs/Modules/AudioFX/README.md`.

### VideoFX

**Purpose:** headless video editing and conversion on FFmpeg. It is a
shared library of its own, so FFmpeg stays out of the core.

**Capabilities:**
- Probing media and pulling frames.
- A segment timeline with trim, speed, 26 effect types and 30 transitions.
- Text, image and picture-in-picture overlays.
- Pan and zoom on stills, with built-in face detection to keep faces in
  shot, and one-call slideshows.
- Background music with fades, looping and ducking.
- Joins and export, run as a job on a worker thread.

UltraVideo is built on it.

**Docs:** `Docs/Modules/VideoFX/README.md`.

### IODeviceManager

**Purpose:** one API for the peripherals an application operates.

**Capabilities:** discovering devices, sessions, configuration and work.
Today that means:
- **Printers:** Linux, macOS and Windows, plus driverless IPP printers on
  every platform.
- **Scanners:** Linux, plus eSCL network scanners on every platform.
- **Webcams:** Linux.

Each category adds its own operations (`ScannerDevice`, `CameraDevice`,
`PrinterDevice`). DeviceExplorer is built on it.

**Docs:** `Docs/Modules/IODeviceManager/` (`Architecture.md`, `Gaps.md`).

### OCR

**Purpose:** extracting machine-readable text from images and scanned
pages, local-first.

**Capabilities:** a plugin under `UltraCanvas/Plugins/Documents/OCR` with
engine selection, a Tesseract engine, a language catalogue, image bridging
and exporters (version 0.1). UltraAI's vision analysers are the planned
cloud alternative.

**Docs:** `Docs/Modules/OCR/`.

### Vectorizer

**Purpose:** turning bitmaps into vector graphics.

**Capabilities:** traces PNG, JPEG, WebP, TIFF or any libvips image into
colour or black-and-white SVG (phase 1 implemented). Next it is planned for
the image element ("Trace bitmap…") and the PDF viewer.

**Docs:** `Docs/Modules/Vectorizer/`.

### QRCode and Barcode

**Purpose:** machine-readable codes as UI elements.

**Capabilities:**
- **QR codes:** configurable error correction, URLs, vCards, Wi-Fi and
  custom data, with styling, and export to PNG, SVG or PDF.
- **1D barcodes:** EAN, UPC, Code 39/128, ITF, Codabar and others, with the
  human-readable line.

**Docs:** `Docs/Modules/QRCode/`, `Docs/UltraCanvas/UltraCanvasBarcodeElement.md`.

---

## Networking, data and security

### UltraNet

**Purpose:** every kind of network communication for clients and servers,
behind one consistently named API (`UltraNet_*`). TLS verification is on by
default.

**Capabilities:**
- HTTP(S): synchronous and asynchronous (streaming, cancel, pause, resume,
  transfer statistics), downloads and uploads, server-sent events.
- WebSocket, FTP / FTPS / SFTP, TCP / UDP, TLS, DNS.
- OAuth2 with PKCE through the system browser, and a shared app registry.

Protocol plugins live under `Plugins/UltraNet/`.

**Docs:** `Docs/Modules/UltraNet/README.md`.

### NetworkMonitor

**Purpose:** the operating system's socket table with the process behind
every connection, as a library (what `ss -p` / `netstat -p` show). It only
observes; it never blocks or changes traffic.

**Capabilities:** Linux (netlink `sock_diag`), Windows and macOS back ends,
persistence, host-name resolution and change events (phase 2 complete).
UltraNetMonitor is built on it.

**Docs:** `Docs/Modules/NetworkMonitor/README.md`.

### UltraDatabase

**Purpose:** unified database access through named connections that an
application defines once. Values are always bound as parameters, so SQL
injection through the API is impossible, and credentials come from
UltraVault.

**Capabilities:**
- Queries (synchronous and asynchronous), prepared statements,
  transactions, cursors, cancellation and versioned migrations.
- SQLite is bundled. The PostgreSQL, MySQL / MariaDB, Microsoft SQL Server
  and MongoDB drivers are implemented, each built in where its client library
  is found. The DuckDB driver, for analytics on local data, is always built
  and loads DuckDB's library at run time where there is one.
- A Redis / Valkey driver and connection pooling are planned.

**Docs:** `Docs/Modules/UltraDatabase/README.md`.

### UltraCrypt

**Purpose:** the single place where cryptography is implemented, for data at
rest and data integrity. There is one cipher and one key-derivation
function, and no algorithm menu.

**Capabilities (on libsodium):**
- Secure buffers, secure zeroing, constant-time comparison, a CSPRNG.
- SHA-1 and SHA-2 hashes and HMAC.
- XChaCha20-Poly1305 AEAD, with Argon2id and HKDF for keys.
- Base16 / Base32 / Base64.

Tested against published test vectors.

**Docs:** `Docs/Modules/UltraCrypt/README.md`.

### UltraVault

**Purpose:** the system-wide home for API keys, tokens and passphrases, so
no application stores its own secrets.

**Capabilities:** `Put` / `Get` / `Delete` / `List`, with namespaced keys
(`vendor.app.purpose`) and ACLs. It has a memory back end and an encrypted
file back end (Argon2id + XChaCha20-Poly1305, tamper-evident). UltraAI,
UltraCloud and UltraDatabase take their credentials from it. Back ends for
the platform keychains are planned.

**Docs:** `Docs/Modules/UltraVault/`.

### VirtualFS

**Purpose:** archives and scratch storage. Files inside archives, including
archives nested inside archives, are reached as if they were ordinary
folders.

**Capabilities:**
- Archive traversal and format detection on libarchive.
- Entry caching and password handling.
- Raw buffer compression.
- RAM discs: native on Linux and macOS; on Windows through ImDisk if it is
  installed, otherwise storage-backed.

**Docs:** `Docs/Modules/VirtualFS/README.md`.

### UltraCloud

**Purpose:** cloud accounts and "upload this and give me a share link", so
no application talks to a cloud provider on its own.

**Capabilities:**
- Providers: Nextcloud / ownCloud, generic WebDAV, Dropbox, OneDrive,
  Google Drive (OAuth2 + PKCE, with automatic token refresh), FTP / FTPS /
  SFTP.
- Operations: list, upload, download, share links (with password and
  expiry), delete and rename.
- Accounts are stored in UltraDatabase and secrets in UltraVault.
- Shared add-account and link-picker dialogs, and provider plugin libraries.

**Docs:** `Docs/Modules/UltraCloud/README.md`.

### UltraSite

**Purpose:** turns a list of a website's pages into a folder any static host
serves: finished HTML pages, one stylesheet and small script modules.

**Capabilities:**
- Every page is final HTML when it reaches the browser and works with
  JavaScript turned off; the scripts only add behaviour.
- Content-hashed assets cached for good, the sitemap, the 404 page and the
  host's cache and security rules.
- The build fails on a broken link or anchor, or a page over its size budget.
- Compressed `.gz` and `.br` copies, picture variants in AVIF and WebP, and a
  preview server.
- Used by UltraPress and the UltraStore web store; also builds documentation
  sites.

**Docs:** `Docs/Modules/UltraSite/README.md`.

---

## AI, messaging and runtimes

### UltraAI

**Purpose:** provider-agnostic AI. Applications ask for a capability, and the
user chooses a cloud service or a local model.

**Capabilities:**
- Text LLMs, embeddings, speech-to-text, text-to-speech and vision.
- Image, video and music generation, translation and code assist.
- Adapters: Anthropic, OpenAI and OpenAI-compatible servers, Qwen (local
  and hosted), llama.cpp, Ollama, vLLM, ComfyUI, ElevenLabs, MiniMax, and a mock for
  tests.
- API keys are resolved through UltraVault.

**Docs:** `Docs/Modules/UltraAI/README.md`.

### UltraMessage

**Purpose:** the message channel of ULTRA OS, modelled on the RISC OS Wimp.
Applications send each other structured messages (broadcast or targeted,
recorded delivery that bounces when unacknowledged, reply by return),
receive what the platform publishes, and expose commands that scripts and
AI agents may call.

**Capabilities:** a broker with in-process hosting and lock-file election,
a Unix-socket / named-pipe transport, `Post` / `PostRecorded` / `Request` /
`Reply`, a journal, and a bridge to the UI (phase 1 done, phase 2 feed
adapters started). The desktop message centre and the notification toasts
use it.

**Docs:** `Docs/Modules/UltraMessage/`.

### UltraIM

**Purpose:** instant messaging without a UI of its own: one API
(`UltraIM_*`) over every network, each network a provider module loaded on
demand - the networks in use at start (`ultraim-providers.txt` in the data
folder), the others when they are asked for.

**Capabilities:** sign-in in steps (codes, a QR code, the browser), the
conversations of every network merged, messages, replies, edits, deletes,
attachments with progress, ticks, typing, presence, search, groups, calls
where the network has them; events through one dispatcher onto the UI
thread. Providers: ChatCube Direct (its own relay and peer to peer), Matrix,
Telegram (TDLib), Mastodon, Mattermost, Zulip, Signal (signal-cli), XMPP
(TCP or WebSocket) and IRC, each tested against a stand-in server.

**Docs:** `Docs/Modules/UltraIM/README.md`.

### UltraRTC

**Purpose:** real-time communication (WebRTC) behind an UltraCanvas-owned
API (`UltraRtc_*`), so no engine type appears in an application.

**Capabilities:**
- Peer connections, data channels, and audio and video calls.
- DTLS always on, with the remote certificate checked against the
  fingerprint in the signed offer, so a relay in the middle cannot listen in.
- Events delivered through one dispatcher onto the UI thread.
- First user: ChatCube Direct, for peer-to-peer chat and calls.

**Docs:** `Docs/Modules/UltraRTC/README.md`.

### WasmHost

**Purpose:** runs WebAssembly modules for UltraCanvas applications, safely.

**Capabilities:** compiling from binary or text format, linking the host
functions an application offers, WASI preview 1 with nothing granted, a
memory cap per instance and a time limit per call. It wraps wasmtime, which
can be replaced. It is on by default on Linux and Windows (phase 1).
UltraWeb is its first user.

### UltraWin

**Purpose:** runs Windows applications on Linux / ULTRA OS as single native
windows, never a Windows desktop, with the user's home folder mapped as
`U:`.

**Capabilities (stage 1):** isolated Wine environments with persisted drive
mappings, launching and supervising applications, and a component installer
(a winetricks wrapper). Wine runs as a child process, so no GPL code is
linked. A QEMU/KVM + FreeRDP virtual-machine tier is planned.

**Docs:** `Docs/Modules/UltraWin/README.md`.

### UltraAndroid

**Purpose:** runs other people's Android applications on Linux / ULTRA OS as
single native windows, with the user's folders at one fixed mount point. It
is not the Android back end, which runs UltraCanvas applications *on*
Android.

**Status:** specified only. It plans a host-side stage, a container tier
and a VM tier behind one API.

### UltraScript

**Purpose:** the scripting language of ULTRA OS, a cross-platform
equivalent of AppleScript for automating UltraCanvas applications.

**Planned capabilities:** three syntax styles (Modern, Natural, Classic), a
recorder that turns user actions into script code, an SDEF-compatible
dictionary generated from element metadata, and a Script Editor
application.

**Status:** in part. Scripts in the Modern syntax run inside an application,
ArtCreator being the first (`Docs/Modules/UltraScript/README.md`). The
recorder, the other two syntaxes, the shared Script Editor and scripts that
reach other applications are specified only
(`Docs/Research/UltraScriptSpecification.md`).

---

## Home and server

### SmartHome

**Purpose:** controlling smart-home devices from ULTRA OS.

**Capabilities:** a `SmartHomeManager` (device registry, command queue,
threads), a dashboard panel, device cards and other widgets. It has
protocol back ends for Matter, Thread, Zigbee, Z-Wave and KNX.

**Status:** the engine and UI targets build, and all five protocol back
ends are on by default. Each is written in-tree (Matter's controller stack and
crypto, Thread discovery over mDNS, Zigbee's ASH / EZSP, the Z-Wave Serial API
with S0 / S2 security, KNXnet/IP), so no vendor SDK is needed.
SmartHomeCenter is the application on it.

**Docs:** `SmartHome/STATUS.md`, `Docs/Modules/Smarthome/README.md`.

### OAuth sign-in service

**Purpose:** a small FastAPI server (`Server/OAuthCallback`, running at
`oauth-callback.ultraos.eu`). It stands between the applications and the
OAuth2 providers: Google, Microsoft and Yahoo mail for UltraMail, and Google
Drive, OneDrive and Dropbox for UltraCloud.

---

## Applications built on the modules

These are not libraries, but they show the modules in use. Each one
versions itself with its own changelog in `Docs/<App>/`. Each application is described in
more detail in [UltraOSApplicationOverview.md](UltraOSApplicationOverview.md).

| Application | What it is | Main modules |
|---|---|---|
| DemoApp | Showcase of every element and module | all |
| Texter | Text and code editor with tabs | core, FileLoader |
| UltraFiler | Windows Explorer-style file manager | core, VirtualFS, FileLoader |
| UltraViewer | Universal media viewer | core (`UltraCanvasMediaViewer`), FileLoader |
| UltraPaint | Bitmap editor (Paint Shop Pro / GIMP class) | raster editing, PixelFX |
| ArtCreator | Vector illustration program (Xara / ArtWorks class) | vector editing |
| UltraVideo | Video editor | VideoFX |
| UltraMail | Mail client | UltraNet, UltraDatabase, UltraVault, UltraCloud |
| EmailCleaner | Clean-up of large, old mailboxes | UltraNet, UltraDatabase |
| UltraSocial | Posting to social networks | UltraNet, UltraDatabase, UltraVault, UltraCrypt |
| ChatCube | Messenger: its own encrypted chats and calls, and eight more networks | UltraIM, UltraRTC, UltraNet, UltraVault |
| UltraWeb | Browser for web pages and WebAssembly apps | HTMLReader, WasmHost |
| UltraPress | Website and shop builder that publishes WebAssembly | UltraNet, UltraCloud |
| UltraAIApp | Dashboard for the AI services | UltraAI |
| UltraClaude | Desktop chat with Claude through the Claude Code CLI | core |
| UltraPassword | Password vault | UltraCrypt |
| UltraAuthenticator | TOTP / HOTP sign-in codes | UltraCrypt |
| UltraClipboard | Clipboard history | core |
| UltraCleaner | Removes caches, temporary files and leftovers | core |
| UltraNetMonitor | Live view of which process holds which connection | NetworkMonitor |
| DeviceExplorer | Printers, scanners and cameras | IODeviceManager |
| AnchorPoint | Peer-to-peer file sharing without server storage | UltraNet, UltraCrypt |
| UltraFIBU | German double-entry accounting (DATEV, ELSTER) | UltraDatabase, UltraCrypt, UltraCloud |
| UltraDesktop | The ULTRA OS desktop (also beside or instead of Explorer) | core, UltraMessage |
| UOS-Settings | System settings of ULTRA OS | core |
| UltraWinManager / UltraWinSetup | Windows-application management | UltraWin |
| UltraCanvasStart | Sets a computer up for writing UltraCanvas apps | core |
| CoderBox | Programming environment for C, C++ and Pascal: build, run and debug (own repository) | core, GDB |
| UltraMessageCli | Command-line client for UltraMessage | UltraMessage |
| UltraOffice | Documents, spreadsheets and presentations in one window | core, FileLoader |
| UltraStore | The app store | UltraNet, UltraCrypt, UltraDatabase |
| UOS-Localisation | The translation editor | UltraLocalisation |
| UltraNotifications | Every notification after its pop-up has gone | UltraMessage |
| UltraToDo | Task list, the most urgent first | UltraMessage, FileLoader |
| UltraDrivers | Codecs for videos, drivers for printers and scanners | core (`CheckMediaFormats`) |
| UltraSnip | Screenshots and screen recordings | core (`DesktopShell`), VideoFX |
| UltraAlbum | Photo and video album for phones | core (`UltraCanvasPhotoLibrary`, `UltraCanvasAlbum`, `UltraCanvasMediaViewer`) |
| FontFinder | Openly licensed fonts to try and install | UltraNet, UltraCrypt |
| UltraCharMap | Every character of a font, to insert or copy | core |
| QRreader | The QR code in a picture, read and its link opened | core (`UltraCanvasQRCode`) |
| UltraAccount | The one ULTRA OS account | UltraNet |
| UltraAffiliates | The store's affiliate programme: links, QR codes, numbers, payouts | UltraNet (through UltraAccount), Charts |
| UltraVerify | Who somebody is, how old they are and whom they act for, proven once; a code to show and to check | UltraNet (through UltraAccount), UltraCrypt |
| UltraFeedback | Error reports, wishes and proposals to the team | UltraNet (through UltraAccount) |
| SmartHomeCenter | Every room and device of the home in one window | SmartHome |
| MobilePC | An Android phone as a desktop computer on a TV or monitor | core (Android back end) |
| UltraDBAdmin | Database browser and SQL console, also in a browser | UltraDatabase, UltraVault |
| ultralocalisation-draft | Drafts a translation catalogue | UltraLocalisation, UltraAI |
| UltraStoreAdmin, UltraAdminSupport, UltraNewsAdmin, UltraCloudAdmin, UltraAI ServerAdmin | The team's internal admin tools | UltraNet, UltraCrypt, UltraDatabase |

---

## Open-source libraries the modules build on

The libraries behind each module. *Optional* means the module still builds
without the library and reports the missing feature at run time; *runtime
only* means the program is started as a separate process, never linked;
*bundled* means a copy is kept in the repository. Versions, platforms and
packages are in [Dependencies.md](Dependencies.md), and the licences in
[`THIRD_PARTY_LICENSES.md`](../THIRD_PARTY_LICENSES.md).

| Module | Open-source libraries |
|---|---|
| UltraCanvas core | Cairo (2D rendering), Pango, HarfBuzz, FreeType and FontConfig (text and fonts), GLib, GTK 3 (Linux dialogs and printing), libvips with libpng, libjpeg-turbo, libtiff, libwebp, libnsgif, libheif and libjxl (images), librsvg (optional, SVG), QOI and stb_image (bundled, QOI and BMP), TinyXML2, fmt, miniaudio (bundled), libFLAC, libvorbis with libogg, libopusenc, opusfile and LAME (optional, audio files), GStreamer (optional, video on Linux), yyjson, miniz, KissFFT and qrcodegen (bundled), Hunspell and Enchant (optional, spell checking); the Ubuntu, Inter, Manrope and Noto emoji fonts |
| Chart and diagram plugins | None beyond the core |
| UltraLocalisation | yyjson (bundled) |
| FileLoader | None beyond the core |
| File-format plugins | MuPDF with mujs and gumbo (PDF), libcdr and librevenge (CorelDRAW, bundled and patched), LCMS2 and ICU (optional), MicroTeX (LaTeX formulas) |
| HTMLReader | None beyond the core |
| PixelFX | libvips |
| AudioFX | None |
| VideoFX | FFmpeg (libavformat, libavcodec, libavfilter, libavutil, libswscale; optional), nlohmann/json (bundled), OpenCV's face-detection data (no OpenCV code linked) |
| IODeviceManager | CUPS (printers), SANE (scanners), V4L2 (cameras), libudev (hot-plug); all optional |
| OCR | Tesseract with Leptonica; its language data (tessdata_fast) is downloaded when a language is first used |
| Vectorizer | VTracer |
| QRCode and Barcode | qrcodegen (bundled), zbar (optional, decoding) |
| UltraNet | libcurl, OpenSSL (on Linux; Windows and macOS use the system's TLS), c-ares (optional, DNS), nlohmann/json (bundled, JMAP); optional plug-ins: Paho MQTT C (MQTT), rabbitmq-c (AMQP), libcoap (CoAP), Net-SNMP (SNMP), libssh (SSH), Avahi (mDNS on Linux) |
| NetworkMonitor | None beyond the core |
| UltraDatabase | SQLite, libpq (PostgreSQL, optional), MariaDB Connector/C (MySQL / MariaDB, optional), ODBC (SQL Server; the system's on Windows, unixODBC elsewhere, optional), libmongoc (MongoDB, optional), libduckdb (DuckDB, loaded at run time, optional) |
| UltraCrypt | libsodium, OpenSSL 3 libcrypto (X.509, S/MIME, PKCS #12; optional), mlkem-native (bundled, post-quantum key exchange) |
| UltraVault | None beyond the core (encryption through UltraCrypt) |
| VirtualFS | libarchive, zlib, Zstandard, LZ4 and Brotli (optional) |
| UltraCloud | None beyond the core (yyjson for the providers' JSON) |
| UltraSite | zlib, Brotli (optional), libsodium through UltraCrypt (optional), libvips (picture variants) |
| UltraAI | nlohmann/json (bundled), llama.cpp and ggml (local models; the local runtime is runtime only), Moonshine Voice with ONNX Runtime (local text-to-speech, optional), Mozilla's Firefox Translations models (offline translation; downloaded only when the user asks, the engine is in-tree) |
| UltraMessage | None beyond the core |
| UltraIM | TDLib (Telegram; downloaded and loaded at run time), signal-cli (Signal, runtime only), vodozemac (Matrix's end-to-end encryption, Rust) |
| UltraRTC | libdatachannel with libjuice, usrsctp, libsrtp and plog (bundled), OpenSSL, Opus (audio, optional), FFmpeg (VP8 video, optional) |
| WasmHost | wasmtime |
| UltraWin | Wine and winetricks (runtime only), QEMU with KVM (VM tier, runtime only), FreeRDP (VM tier), yyjson (bundled) |
| UltraAndroid | Not built yet |
| UltraScript | None: the parser, executor and standard library are written in-tree, part of the core |
| SmartHome | None: Matter, Thread, Zigbee, Z-Wave and KNX are written in-tree; TweetNaCl (bundled, Z-Wave security) and the Matter root certificates are the only outside parts |
| OAuth sign-in service | FastAPI (a Python server) |

Two applications add libraries of their own: UltraMail's signed and
encrypted mail uses GPGME with GnuPG (OpenPGP), and ChatCube uses rlottie
for animated stickers.

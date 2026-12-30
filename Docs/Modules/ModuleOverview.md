# ULTRA OS Modules — Overview

ULTRA OS is built on **UltraCanvas**, the cross-platform C++20 UI and
rendering framework. Next to it sit the modules below: libraries that give
every ULTRA OS application the same services (AI, files, networking,
databases, security, messaging, media, ...) through one stable API each, so
no application has to build its own.

This page first lists the modules in short, then describes each in more
detail. The authoritative registry, with each module's full public function
surface and rules, is [`Masterfile_modules.md`](../../Masterfile_modules.md);
most modules also have their own README under `Docs/Modules/<Module>/`.
The registry numbers UltraCanvas §1; the *Registry* column gives each
module's section there.

---

## Module short list

| # | Module | In one line | Registry |
|---|---|---|---|
| 1 | [UltraAI](#1-ultraai) | AI for every application — chat, vision, speech, image/video/music generation, translation, code help and agents — on any provider, cloud or local; plus the Ultra AI Pool, where people lend their computer's AI to universities and schools. | §2 |
| 2 | [FileLoader](#2-fileloader) | One way to load, save and convert files: paths and URLs, compression, file dialogs, format inventory and save settings. | §3 |
| 3 | [UltraNet](#3-ultranet) | Networking for clients and servers: HTTP, WebSocket, FTP, TCP/UDP, TLS, DNS, OAuth2, proxies, plus protocol plug-ins. | §4 |
| 4 | [UltraDatabase](#4-ultradatabase) | Named database connections over SQLite, PostgreSQL, MySQL/MariaDB, SQL Server, MongoDB and DuckDB, with parameter binding always. | §5 |
| 5 | [UltraWin](#5-ultrawin) | Runs Windows applications on Linux / ULTRA OS as native windows (Wine, later a QEMU/KVM tier). | §6 |
| 6 | [UltraCrypt](#6-ultracrypt) | All cryptography: hashing, MACs, authenticated encryption, signatures, key derivation, random numbers, X.509 / CMS, one-time passwords. | §7 |
| 7 | [UltraVault](#7-ultravault) | The one system home for API keys, tokens and passphrases. | §8 |
| 8 | [VirtualFS](#8-virtualfs) | Archives as folders (40+ formats, nested), compression codecs and RAM discs. | §9 |
| 9 | [UltraCloud](#9-ultracloud) | Cloud storage accounts and "upload and give me a share link" — Nextcloud, WebDAV, Dropbox, OneDrive, Google Drive, FTP/SFTP. | §10 |
| 10 | [UltraAndroid](#10-ultraandroid) | Runs Android applications on Linux / ULTRA OS as native windows. | §11 |
| 11 | [UltraMessage](#11-ultramessage) | The message channel between applications (modelled on RISC OS Wimp messages), the notification feed and the desktop message centre. | §12 |
| 12 | [UltraScript](#12-ultrascript) | The scripting language for automating applications — the cross-platform answer to AppleScript — in three syntaxes, with a recorder. | §13 |
| 13 | [VideoFX](#13-videofx) | Video editing and conversion on FFmpeg: probe, frames, timeline, effects, transitions, overlays, export. | §14 |
| 14 | [WasmHost](#14-wasmhost) | Runs WebAssembly modules in a sandbox with memory and time limits. | §15 |
| 15 | [UltraIM](#15-ultraim) | Instant messaging framework: one API, every network a provider plug-in (ChatCube Direct, Matrix, Telegram, Signal, XMPP, ...). | §16 |
| 16 | [UltraRTC](#16-ultrartc) | Real-time communication: WebRTC peers, data channels, audio and video calls. | §17 |
| 17 | [UltraLocalisation](#17-ultralocalisation) | Every application's text in the person's language (`Tr("…")` over layered JSON catalogues). | §18 |
| 18 | [UltraSite](#18-ultrasite) | Builds static websites and documentation sites (HTML + JavaScript) the way Docusaurus does. | §19 |
| 19 | [AudioFX](#19-audiofx) | Effects on decoded sound: dynamics, filters, equalisers, noise reduction, reverb, time stretch, loudness measurement. | §20 |
| 20 | [PixelFX](#20-pixelfx) | Bitmap processing on libvips: colour, filters, geometry, morphology, FFT, drawing, metadata — pictures larger than memory included. | §21 |
| 21 | [IODeviceManager](#21-iodevicemanager) | One API for the devices an application operates: scanners, cameras and printers, local and on the network. | §22 |
| 22 | [SmartHome](#22-smarthome) | The smart home: Matter, Thread, Zigbee, Z-Wave and KNX devices, rooms, scenes, automations, presence and the dashboard widgets. | §23 |

---

## Module details

Each section gives the module's purpose, what it offers, what it is built
on, how far it is implemented, and where its code and documentation live.

### 1. UltraAI

**Purpose.** Provider-agnostic AI capabilities for every ULTRA OS
application. The OS owns AI the way it owns audio or networking: one API for
applications, swappable backends underneath, so users can switch between
cloud and local models without rebuilding an application.

**What it offers.**
- Ten capability interfaces: `ITextLLM` (chat, multimodal input, tool calls,
  structured output, streaming), `IEmbeddings`, `ISpeechToText`,
  `ITextToSpeech`, `IImageGen`, `IVisionAnalyzer` (captions, detection,
  OCR, VQA, ...), `ITranslator`, `IVideoGen`, `IMusicGen`, `ICodeAssist`.
- **Agents** (`UltraAIAgent.h`): the model ↔ tool loop over any text model,
  with tool permissions, turn limits, streaming and sub-agents.
- **Batches** (`UltraAIBatch.h`): many chat requests sent as one job at
  about half the price (Anthropic and OpenAI batch APIs).
- **Local runtime** (`UltraAILocalRuntime.h`): downloads an inference engine
  and a model on demand, runs it as a loopback process shared between
  applications, and remembers which model the user wants per topic (chat,
  code, translation, ...). The `UltraAI_UI` library is the "Get a local
  model" dialog.
- Translation is served through any text model; a programmable mock adapter
  ships with every interface, so applications and tests run offline.

**Ultra AI Pool.** Universities and schools that cannot pay for AI ask
questions; computers and AI services that people lend answer them, free of
charge. Nothing is bought, earned or owed: an administrator approves donors
and institutions, and each institution has a daily allowance of tokens.
- **Giving** — in UltraAI, *Settings > Ultra AI Pool > Share this computer*:
  join a pool, then tick what may answer — installed local models, an Ollama
  or LM Studio on the computer or its network, or an AI service whose terms
  allow it, with a daily token limit. By default the computer shares only
  while nobody is using it and while it is plugged in.
- **Capacity and map** — the connected computers and services, tokens a
  second, answers today, a world map of the offers and the institutions,
  and the last 24 hours.
- **Safe by design** — the computer connects outward, so no port is opened;
  an API key never leaves the donor's computer; a question is plain text with
  nothing about who asked (e-mail addresses and phone numbers are removed;
  names are not).
- **The library** (`UltraAIPool.h`, target `UltraAI_Pool`): `PoolClient`
  (capacity, join, the donor's own entry, leave) and `PoolShare`, the worker
  that answers questions on its own thread.
- **Asking** — with an institution's access key, a pool is an ordinary
  OpenAI-compatible chat endpoint; students use its `/chat` page.
- **The server** is `Server/UltraAIPool` (FastAPI on SQLite): it takes
  offers, checks each with a test question, and hands each question to the
  fastest free computer without letting a large university keep a small one
  waiting.
- **Limits** — text chat only; sharing runs while UltraAI is open (no
  background service); an NPU is reported but not used yet.

**Built on.** UltraNet for HTTP/SSE, UltraVault for API keys and the pool
token. The model catalogue comes from `Server/UltraAIModelServer`, managed
with the UltraAI ServerAdmin application.

**Where.** `UltraAI/`, the pool in `UltraAI/pool/` and `Server/UltraAIPool/` ·
docs `Docs/Modules/UltraAI/` (`README.md`, `Agents.md`, `Batches.md`,
`LocalRuntime.md`, `Adapters.md`, `Pool.md`), the pool server's
`Server/UltraAIPool/README.md`.

### 2. FileLoader

**Purpose.** The universal facade for loading, saving and converting files.
Every file a user opens or saves goes through it, so applications never deal
with formats, compression or dialogs on their own.

**What it offers.**
- `UltraCanvasFileLoader::LoadFile(pathOrUrl)` — local paths and
  `http(s)://` URLs; gzip / zlib / Zstandard / LZ4 content is decompressed
  transparently.
- File dialogs (native or the framework's own) whose file types come from
  the format inventory (`AddLoadTypes`, `AddSaveTypes`, ...), never from an
  application's own list.
- Per-format **save settings** (JPEG quality, PNG compression, TIFF codec,
  ...) kept for every application in `SaveSettings.conf`.
- Documents, presentations (.pptx / .odp / .ppt), audio (`SaveAudio`,
  `ConvertAudioFile`), video (`ConvertVideoFile`, with VideoFX as the
  converter) and vector drawings (`SaveVectorDocument`).
- `ExtractText` — the words of any file as plain text: documents, PDFs,
  spreadsheets, pictures (OCR hook) and recordings (speech-to-text hook).

**Built on.** VirtualFS for decompression, UltraNet for URLs, the format
plug-ins under `UltraCanvas/Plugins/`.

**Where.** Part of the UltraCanvas core · docs `Docs/Modules/FileLoader/README.md`.

### 3. UltraNet

**Purpose.** All client and server network communication, wrapped so the
backing libraries can be extended or replaced without touching callers.

**What it offers.**
- HTTP (all verbs, sync and async, streaming, download/upload with resume,
  pause/cancel, transfer stats), Server-Sent Events, sessions and a
  browser-grade cookie jar.
- WebSocket, FTP / FTPS / SFTP, TCP and UDP sockets, TLS layering, DNS
  (with per-call name servers), URL parsing and building.
- OAuth2 with PKCE, a process-wide OAuth app registry and a sign-in service
  client (one Google registration serves Gmail and Google Drive).
- System proxy detection (environment, GNOME/KDE, WPAD/PAC, macOS) for
  every connection, SOCKS and HTTP CONNECT tunnels.
- Plug-ins (`Plugins/UltraNet/`): mail (SMTP, IMAP, POP3), MQTT, AMQP, SSH
  with port forwarding, Telnet, LDAP, RTSP/RTMP/SIP, CoAP, SNMP, mDNS,
  gRPC, HTTP/3, WebDAV.

**Rules.** TLS verification is on by default; blocking calls return
`UltraNetResult`, connections are `UltraNetHandle`s.

**Built on.** libcurl, OpenSSL, libssh2, c-ares.

**Where.** `UltraCanvas/core/UltraNet`, `UltraNet/` · docs
`Docs/Modules/UltraNet/README.md`, `ApiStatus.md` (the `UltraNetApiStatus`
probe reports what works on a given machine).

### 4. UltraDatabase

**Purpose.** A unified database layer. Applications define **named
connections** once and use them everywhere; the engine behind a name is a
configuration detail.

**What it offers.**
- Queries (synchronous and asynchronous), prepared statements,
  transactions, cursors (server-side on PostgreSQL), batch scripts,
  versioned migrations, cancelling from any thread, statement observers.
- Schema introspection (schemas, tables, columns, keys, indexes, triggers)
  and server administration (sessions, settings, sizes).
- Document-store verbs for MongoDB (`UltraDb_Doc*`).
- SSH-bastion tunnels and a **relay** driver: every call goes as JSON to a
  relay beside the database (how UltraDBAdmin's browser build reaches its
  databases).

**Rules.** Parameter binding always — SQL text and values travel
separately, so injection is impossible through the API; credentials come
from UltraVault; TLS verified by default.

**Engines.** SQLite bundled; PostgreSQL (libpq), MySQL/MariaDB
(libmariadb), Microsoft SQL Server (ODBC) and MongoDB (libmongoc) built into
the module wherever their client library is found; DuckDB, for analytics on
local data, in every build, its library loaded at run time where there is one.
Every driver implements `IUltraDbDriverPlugin`, so adding an engine changes no
caller. Planned: Redis, connection pooling, and drivers as loadable plug-ins.

**Where.** `UltraCanvas/{include,core}/UltraDatabase/` (the drivers are the
`UltraDatabase<Engine>Driver.cpp` files there) · docs
`Docs/Modules/UltraDatabase/README.md`.

### 5. UltraWin

**Purpose.** Runs Windows applications on Linux / ULTRA OS, each as a
single native window — never a Windows desktop — with the user's own home
folder visible as drive `U:`.

**What it offers.**
- Environments (isolated Wine prefixes with persisted drive mappings),
  folder mapping, and which environment a program belongs to.
- Launching `.exe`, `.msi` and `.lnk`, with supervision (state, wait,
  close, kill) and the Start-Menu programs an installer created.
- Component installation (VC++ runtimes, fonts, .NET, DXVK, ... through
  winetricks).
- Stage 2: one shared headless QEMU/KVM Windows guest, with applications
  shown as RemoteApp windows over FreeRDP and the home folder shared by
  virtiofs.

**Rules.** Engines are spawned, never linked (licensing stays outside the
framework); Wine's `Z:` → `/` exposure is off by default.

**Status.** Stage 1 (Wine tier) implemented; the VM tier is partly built,
the RemoteApp view and compatibility routing are planned. Linux only.

**Where.** docs `Docs/Modules/UltraWin/README.md`, design
`Docs/Research/UltraWinDesignProposal.md`.

### 6. UltraCrypt

**Purpose.** The single place where cryptography is implemented, so no
application, plug-in or module writes its own. Scope: data at rest and data
integrity, plus X.509 certificates and CMS for S/MIME.

**What it offers.**
- Hashing (SHA-1 legacy-only, SHA-2; one-shot, streaming and file), HMAC.
- Authenticated encryption: **XChaCha20-Poly1305** for everything
  UltraCanvas writes; AES-GCM, AES-CBC and AES-CTR only for reading or
  writing formats defined elsewhere.
- Key derivation: **Argon2id** and HKDF; PBKDF2 for foreign formats.
- Ed25519 signatures (data and files), X25519 key exchange.
- A CSPRNG that never falls back, UUIDs, secure zeroing, constant-time
  compare, hex / Base32.
- One-time passwords (HOTP / TOTP, `otpauth://` URIs) — used by
  UltraAuthenticator and ChatCube Direct's sign-in.

**Rules.** One cipher and one KDF, no algorithm menu; secrets travel in
`UltraCryptSecureBuffer` (zeroized, page-locked); nonces generated by the
module.

**Built on.** libsodium; OpenSSL 3 optional for X.509 / CMS. Without
libsodium every call fails closed.

**Where.** `UltraCanvas/{include,core}/UltraCrypt/` · docs
`Docs/Modules/UltraCrypt/README.md`.

### 7. UltraVault

**Purpose.** The single system-level home for credentials and secrets — API
keys, tokens, passphrases — so no application or module stores its own.

**What it offers.**
- `Put` / `Get` / `Delete` / `List` of secrets under namespaced keys
  (`<vendor>.<app>.<purpose>`, e.g. `ai.anthropic.api_key`), with an ACL
  and a MIME type per secret.
- `DeviceKeyVault`: a per-application encrypted vault file, unlocked by an
  owner-only device key or a master / primary password, with per-account
  passwords and OAuth2 token sets. UltraMail and UltraSocial use it as
  one-line profiles.

**Built on.** UltraCrypt (Argon2id + XChaCha20-Poly1305 file backend).

**Status.** v0.1: memory and encrypted-file backends. Planned: the
platform keychains (libsecret, macOS Keychain, Windows Credential Manager).

**Where.** `UltraCanvas/{include,core}/UltraVault/` · docs
`Docs/Modules/UltraVault/README.md`.

### 8. VirtualFS

**Purpose.** The virtual file system: archive traversal, format detection,
decompression, caching, password handling and RAM discs in one place, so no
one opens a ZIP by hand. Files inside archives — even archives inside
archives — are reached as if they were ordinary folders.

**What it offers.**
- Read, list, query, extract, create, add to and delete from archives;
  validate and test them; path helpers; a cache.
- 40+ formats through libarchive (ZIP, 7z, TAR family, RAR read-only,
  ISO/UDF, CAB, CPIO, DEB, RPM, ...); new formats arrive as an
  `IVirtualFSProvider`.
- Raw buffer compression: Deflate, Zstd, LZ4, Brotli.
- RAM discs: tmpfs on Linux, `ram://` on macOS, ImDisk on Windows (a disc
  always says whether it is really in memory).

**Where.** `VirtualFS/` · docs `Docs/Modules/VirtualFS/README.md`, full
function list `VirtualFS/VirtualFS_Master_Registry_V1.md`.

### 9. UltraCloud

**Purpose.** The single home for cloud storage accounts, the default
account, and "upload this and give me a share link".

**What it offers.**
- Providers behind `ICloudProvider` (list, upload, download, make folder,
  share link, sign in, delete, rename): Nextcloud / ownCloud, generic
  WebDAV, Dropbox, OneDrive, Google Drive (OAuth2 + PKCE), FTP / FTPS /
  SFTP, and an in-memory demo provider; more as plug-in libraries.
- `CloudService`, the application-facing facade, and `UltraCloudUI` with
  the shared add-account and link-picker dialogs.

**Built on.** UltraNet (HTTP, OAuth2), UltraDatabase (accounts), UltraVault
(secrets).

**Where.** `UltraCloud/` · docs `Docs/Modules/UltraCloud/README.md`.

### 10. UltraAndroid

**Purpose.** Runs other people's Android applications on Linux / ULTRA OS,
each as a native window — never an Android home screen — with the user's
folders shared at one fixed mount point. (The opposite of
`UltraCanvas/OS/Android/`, which runs UltraCanvas applications *on*
Android.)

**Planned surface.** Inspecting an APK and its compatibility (stage 1);
runtime images, starting and stopping the runtime, shared folders,
installing, running and supervising apps (stage 2, container tier); a VM
tier, launcher entries, per-window audio and clipboard (stage 3).

**Rules.** Engines (Waydroid-class LXC container, Cuttlefish / AOSP
emulator under KVM) are spawned, never linked; Google Play and ARM
translation layers are detected, never shipped.

**Status.** Specified only — no code yet. Linux only.

**Where.** design `Docs/Research/UltraAndroidDesignProposal.md`.

### 11. UltraMessage

**Purpose.** The message channel of ULTRA OS: applications send structured
messages to each other, receive what other applications and the platform
publish, and offer commands that other programs, scripts and AI agents may
invoke. The model is the RISC OS Wimp message system (broadcast or targeted,
recorded delivery, reply by return).

**What it offers.**
- One broker per user session; post, recorded post, request / reply,
  subscribe; delivery on the UI thread.
- A journal of messages (query, mark read, dismiss, delete,
  conversations, retention, export) and well-known topics with schemas
  (`messaging.message`, `mail.message`, `system.notification`, ...).
- Adapters to the platform notification systems (freedesktop on Linux, the
  Windows notification listener), presenters that show notifications
  natively, and the toast host for ULTRA OS.
- The desktop **message centre** element (`UltraCanvasMessageCenter`).
- The `ultramsg` command-line tool.
- Later: registered commands with user consent (the AppleScript-class
  surface), D-Bus / Apple Events adapters.

**Status.** Phase 1 implemented, Phase 2 (feed adapters) partly; Phase 3
(commands) planned.

**Where.** `UltraCanvas/{include,core}/UltraMessage/` · docs
`Docs/Modules/UltraMessage/README.md`, design
`Docs/Research/UltraMessageDesignProposal.md`.

### 12. UltraScript

**Purpose.** The scripting language of ULTRA OS — the cross-platform answer
to AppleScript for automating UltraCanvas applications and repeating tasks
across them. A script can do what an application offers and nothing else:
no way from the language to files, the network or native code.

**What it offers.**
- Three syntax styles — Modern, Natural and Classic — with detection of
  which one a script is in and a writer that turns a script into another.
- Objects an application describes for scripts (`IUltraScriptable`,
  `UltraScriptClassOf<T>`), typed properties and commands, and a dictionary
  generated from them.
- An executor with limits on time, depth, text and output, and a standard
  library.
- A recorder that writes a script of what a person does.
- Other applications: `application("X")` / `tell application "X"` controls
  another application — its windows, elements and menus — once its user
  has allowed it, over UltraMessage.

**Status.** Scripting inside one application and of others from it is
implemented; **ArtCreator** is the first application with it (*Script*
menu). Not yet: the Script Editor that all applications share, recording
across applications, message handlers and schedules.

**Where.** `UltraCanvas/{include,core}/UltraScript/` · docs
`Docs/Modules/UltraScript/README.md`, specification
`Docs/Research/UltraScriptSpecification.md`, ArtCreator's
`Docs/ArtCreator/Scripting.md`.

### 13. VideoFX

**Purpose.** Video editing and conversion — headless, without any UI
dependency, and a shared library of its own so FFmpeg is loaded only by
applications that do video. (Playback and recording for the UI stay in the
UltraCanvas core.)

**What it offers.**
- Probing media, extracting frames and thumbnails, waveforms.
- A segment timeline: trim, speed, 26 effect types, 30 transitions, text /
  image / video overlays (picture-in-picture), still images with pan and
  zoom (keeping faces in shot), one-call slideshows.
- Background music with fades, looping and ducking; voice-overs; beat
  detection with slideshows that change on the beat.
- Export presets (web MP4, WebM, animated GIF, ProRes master, MP3, WAV),
  lossless cut, hardware encoders (NVENC, Quick Sync, VA-API, AMF,
  VideoToolbox, Media Foundation), proxy media, previews of any frame.
- Project files (`.vfxproj`), a frame recorder for live sources (screen
  recording), and the `videofx` command-line tool.
- FileLoader's video converter (`VideoFX_RegisterWithFileLoader`).

**Built on.** FFmpeg 4.4 – 9.x (optional; without it every call returns
`NotAvailable`).

**Where.** `VideoFX/` · docs `Docs/Modules/VideoFX/README.md`.

### 14. WasmHost

**Purpose.** Runs WebAssembly modules for UltraCanvas applications: compile
(binary or text), link the host functions the application offers,
instantiate with WASI preview 1 and nothing granted, and call exports — with
a memory cap per instance and a time limit per call. Every failure ends in a
status, never a crash or a hang of the host.

**Built on.** wasmtime (linked privately, replaceable); in a browser the
browser's own WebAssembly engine.

**Status.** Phase 1; on by default on Linux and Windows. First user:
UltraWeb.

**Where.** `UltraCanvas/{include,core}/WasmHost/` · docs
`Docs/UltraWeb/UltraWeb.md`.

### 15. UltraIM

**Purpose.** The instant-messaging framework: one UI-free API through which
an application signs in to messengers, lists conversations, sends and
receives messages and places calls, whatever the network.

**What it offers.**
- Sign-in (including multi-step and browser sign-in), conversations,
  messages, search, text / files / pictures / videos / stickers / voice
  notes, edits, deletes, read marks, typing.
- Voice and video calls, groups, people on the local network, encryption
  key export / import, account profile, sign-in protection and recovery.
- Providers as loadable plug-ins: **ChatCube Direct** (the native ULTRA OS
  peer-to-peer, end-to-end encrypted messenger), **Matrix** (with
  end-to-end encryption), **Telegram** (TDLib), **Signal** (signal-cli),
  **XMPP**, **IRC**, **Mastodon**, **Mattermost**, **Zulip**.

**Rules.** Networking only through UltraNet and UltraRTC; credentials and
keys through UltraVault; events delivered through the application's
dispatcher.

**Where.** `UltraCanvas/{include,core}/UltraIM/`, providers in
`UltraCanvas/Plugins/UltraIM/` · docs `Docs/Modules/UltraIM/README.md`.
First consumer: the ChatCube application.

### 16. UltraRTC

**Purpose.** Real-time communication behind one UltraCanvas-owned API:
WebRTC peer connections, data channels, and audio and video calls.

**What it offers.**
- Peers, offers / answers, ICE, data channels with text and binary
  messages.
- Opus audio tracks with microphone and speaker.
- VP8 video tracks with the camera, shown with the `UltraCanvasVideoTile`
  element.
- `UltraRtcApiStatus`, a probe that reports what works on a machine.

**Built on.** libdatachannel (with libjuice, usrsctp, libsrtp), libopus,
FFmpeg for VP8; DTLS mandatory.

**Status.** Phases 1 – 3 (data, audio, video) implemented.

**Where.** `UltraCanvas/{include,core}/UltraRTC/` · docs
`Docs/Modules/UltraRTC/README.md`.

### 17. UltraLocalisation

**Purpose.** The text of every application in the person's language.

**What it offers.**
- `Tr("Save")`, `TrC` (with a context), `TrN` (plurals by the language's
  CLDR rules), `TrF` (placeholders).
- Three layers of JSON catalogues, looked up in order: the application's
  own, the base sets of its kind (video editing, banking, shopping, ...)
  and the standard set; regional tags fall back (`zh-Hant-TW` → `zh`).
- Language choice from `--lang`, `ULTRACANVAS_LANG`, `Language.conf` or the
  desktop, with live switching.
- Machine-drafted catalogues in thirty languages, the localisation editor
  (UOS-Localisation), and scripts that extract and check the catalogues.

**Where.** `UltraCanvas/{include,core}/UltraLocalisation/`, catalogues
`media/locale/` · docs `Docs/Modules/UltraLocalisation/README.md`.

### 18. UltraSite

**Purpose.** Turns a list of routes into a static website (HTML +
JavaScript) that any static host can serve, written the way Docusaurus
writes a site.

**What it offers.**
- Complete, styled pages with layouts, design tokens with light and dark
  looks, content-hashed stylesheets and scripts, per-page behaviour
  modules; works with JavaScript off.
- sitemap, robots.txt, 404 page, cache headers and a strict
  Content-Security-Policy, prerendering hints.
- Documentation sites from a Markdown folder: sidebar, table of contents,
  code highlighting, admonitions, tabs, search per language, versioned
  docs.
- Responsive pictures (AVIF / WebP), precompressed copies, a build that
  fails on broken links or oversize pages, and a local preview server.

**Built on.** The UltraCanvas core library (JSON, HTMLReader, UltraCrypt),
zlib, UltraNet for the preview server.

**Where.** `UltraSite/` · docs `Docs/Modules/UltraSite/README.md`. Used by
UltraPress and the UltraStore web store.

### 19. AudioFX

**Purpose.** Effects on decoded sound: a buffer of float samples, one
function per effect that changes it in place, a chain that runs several in a
row, and the envelope a waveform display draws. UI-free, with no library to
link — part of the shared core on every platform.

**What it offers.**
- Volume and dynamics: gain, normalise, compressor, limiter, loudness
  normalisation (LUFS), gate, fades.
- Filters (low / high / band pass, shelves), a parametric and a ten-band
  graphic equaliser with the curve for the screen.
- Noise reduction (learned or automatic profile), delay, reverb, tremolo,
  flanger, vibrato, saturation, bit crush.
- Time: speed, time stretch (pitch kept), reverse.
- Measuring: loudness per ITU-R BS.1770 / EBU R 128, peak, waveform data.
- A bridge to `UCAudio` and FileLoader for loading and saving.

**Status.** Whole buffers in memory; live processing and streaming are not
built yet.

**Built on.** KissFFT, compiled in.

**Where.** `UltraCanvas/{include,core}/AudioFX/` · docs
`Docs/Modules/AudioFX/README.md`.

### 20. PixelFX

**Purpose.** The framework's engine for processing and analysing pictures —
used by any application that works on a whole bitmap (UltraPaint,
UltraViewer, ...).

**What it offers.**
- `PFXImage`, the image every operation takes and returns, and operations
  as free functions grouped by subject: `Arithmetic` (maths, statistics,
  blending), `Colour` (colour spaces, histograms, colour to transparency),
  `Conversion` (cast, crop, smart crop, embed, join, zoom), `Convolution`
  (blur, sharpen, edges, custom kernels), `Resample` (resize, thumbnails,
  rotate, flip, affine, deskew), `Morphology`, `Fourier` (FFT), `Draw`
  (shapes, flood fill, magic wand), `Generate` (gradients, noise, text, test
  patterns).
- `FileIO` — loading and saving every picture type FileLoader handles, PDF
  pages included.
- `Header` — the metadata a file carries (EXIF, IPTC, XMP, ICC), tidied
  for a person.

**Built on.** libvips: demand-driven, multi-threaded and streaming, so
pictures larger than memory are processed in tiles. Compiled into the
UltraCanvas core wherever libvips is found.

**Where.** `UltraCanvas/PixelFX/`, `UltraCanvas/include/PixelFX/` · docs
`Docs/Modules/PixelFX/README.md`.

### 21. IODeviceManager

**Purpose.** The peripherals an application *operates*: it discovers
devices, opens a session with one and does work with it — scanning a page,
capturing a frame, printing a document. (UltraCanvasHardwareInfo only
*describes* the computer.)

**What it offers.**
- One API per kind of device — `ScannerDevice`, `CameraDevice`,
  `PrinterDevice` on a common `IODevice` base — whichever backend found it.
- Several backends per category, merged into one list; hot-plug where the
  platform reports it.
- Driverless network devices on every platform: IPP printers (IPP
  Everywhere, AirPrint, Mopria) and eSCL scanners, found over DNS-SD, with
  the device's certificate trusted on first use.
- Printing through the platform (CUPS, the Windows spooler) or through
  GutenPrint, which is run as a separate program rather than linked.
- The DeviceExplorer application shows every device the module finds.

**Status.** Printers on Linux, macOS and Windows plus network printers
everywhere; scanners on Linux plus network scanners everywhere; webcams on
Linux. Other categories (audio, storage, GPIO) and platform backends are
planned.

**Where.** `UltraCanvas/{include,core}/IODeviceManager/`, backends under
`UltraCanvas/OS/<Platform>/` · docs `Docs/Modules/IODeviceManager/`
(`README.md`, `Architecture.md`, `Gaps.md`).

### 22. SmartHome

**Purpose.** The smart home in one API: an application finds, pairs and
controls lights, switches, thermostats, locks, blinds and sensors, whatever
radio or bus they use.

**What it offers.**
- `SmartHomeAPI`, the facade: protocols, discovery and pairing, devices
  and their typed state, sensor readings and history, energy use.
- Rooms, scenes, automations, and presence (who is home, home location,
  sun times).
- A store (`smarthome.db` on UltraDatabase / SQLite) with settings, rooms,
  scenes, automations and the event log.
- Protocol backends written in-tree, with no third-party stack: **Matter**,
  **Thread**, **Zigbee**, **Z-Wave** and **KNX**, plus a simulated home for
  demos and tests.
- `SmartHomeUI`: the dashboard panel (devices, rooms, scenes, automations,
  a network map), device cards, controls, dialogs and editors, built from
  UltraCanvas elements. The SmartHome Center application is the module in a
  window of its own.

**Status.** Partly implemented: the engine, facade, store, automations,
rooms, simulated home and widgets are built and tested; the radio backends
build but have not yet been tested on hardware.

**Where.** `SmartHome/` · docs `Docs/Modules/Smarthome/README.md`,
`SmartHome/STATUS.md`.

---

## Not in this list

The registry describes these inside its UltraCanvas entry (§1).

- **Plug-ins** (`UltraCanvas/Plugins/`) — part of UltraCanvas, and every
  one is available to applications:
  - *elements* — charts, diagrams, barcodes, QR codes, LaTeX and maths,
    Markdown, the timeline chart, the PDF view, and ready-made widgets
    (album, slideshow, media viewer, profile picture, colour palette
    manager, vector canvas, video timeline);
  - *file formats*, reached through FileLoader — documents (PDF, DOCX / DOC
    / ODT, EPUB / FB2 / MOBI, LaTeX), vector (SVG, AI, EPS, CDR, XAR, DXF,
    DWG, EMF / WMF, ODG), 3D models (OBJ, STL, FBX, STEP, COLLADA, ...),
    WebM, plus text recognition (OCR) and raster-to-vector tracing;
  - *module providers* — UltraNet's protocols, UltraIM's messengers,
    UltraMessage's message centre.

  The registry's §1 *Plug-ins section* lists every folder with its docs.
- **NetworkMonitor** — shows the system's network connections and their
  processes; it serves one application's view (UltraNetMonitor) rather than
  other applications.
- **Other framework components** such as DataFormats (JSON, vector
  documents), HTMLReader and the raster editing layer — documented with the
  UltraCanvas framework.

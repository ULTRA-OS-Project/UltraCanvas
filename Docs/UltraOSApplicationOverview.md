# ULTRA OS applications: an overview

A short summary of every application in `Apps/`: what each one is for, what
it can do, which modules it is built on and how far it has come. The facts
come from each application's README and docs, the first line of its
changelog and its build file. The modules themselves are summarised in
[UltraOSModuleOverview.md](UltraOSModuleOverview.md).

Every application versions itself: the first line of its changelog,
`Docs/<App>/CHANGELOG.md`, is its version. The versions below are those
first lines as of 2026-10-18; for the applications added on 2026-12-23
(UltraSnip, FontFinder, UltraCharMap, UltraAccount, SmartHomeCenter, MobilePC,
UltraFeedback, the three internal admin tools, UltraDBAdmin and
ultralocalisation-draft) as of that day, for UltraAffiliates as of 2026-12-26
for QRreader as of 2026-12-27, for UltraVerify as of 2027-01-01 and for UltraDrivers as of 2027-01-02, with the
date beside each.

---

## Overview table

| Application | What it is | Version | Main modules |
|---|---|---|---|
| **Creative and media** | | | |
| [UltraPaint](#ultrapaint) | Bitmap editor (Paint Shop Pro / GIMP class) | 0.2.25 | PaintSurface, PixelFX |
| [ArtCreator](#artcreator) | Vector drawing editor (Xara Designer / ArtWorks class) | 0.7.3 | VectorEdit, Vector plugin |
| [UltraVideo](#ultravideo) | Video editor with timeline and one-button export | 0.7.0 | VideoFX |
| [UltraViewer](#ultraviewer) | Universal media viewer | 1.0.7 | MediaViewer |
| [UltraSnip](#ultrasnip) | Screenshots and screen recordings | 0.1.19 | DesktopShell, VideoFX |
| [UltraAlbum](#ultraalbum) | Photo and video album for phones, by day, month and year | 0.1.0 | PhotoLibrary, Album, MediaViewer |
| **Documents and files** | | | |
| [UltraOffice](#ultraoffice) | Documents, spreadsheets and presentations in one window | 0.1.0 | RichTextEdit, Spreadsheet, SlideEdit, FileLoader |
| [Texter](#texter) | Text, code and word-processing editor | 1.67 | TextArea, RichTextEdit, FileLoader |
| [UltraFiler](#ultrafiler) | Windows Explorer-style file manager | 1.75.0 | FilerWidget, VirtualFS, UltraCloud |
| [AnchorPoint](#anchorpoint) | Peer-to-peer file transfer | 0.2.4 | UltraCrypt |
| [FontFinder](#fontfinder) | Openly licensed fonts to try and install | 0.1.4 | UltraNet, UltraCrypt |
| [UltraCharMap](#ultracharmap) | Every character of a font, to insert or copy | 0.1.2 | core |
| [QRreader](#qrreader) | The QR code in a picture, read and its link opened | 0.1.0 | QRCode |
| **Web and publishing** | | | |
| [UltraWeb](#ultraweb) | Browser for web pages and WebAssembly apps | 0.8.3 | HTMLReader, WasmHost, UltraNet |
| [UltraPress](#ultrapress) | Website and shop builder (WordPress class) | 0.8.2 | UltraCloud, UltraNet |
| **Communication** | | | |
| [UltraMail](#ultramail) | Email client | 0.10.59 | UltraNet, UltraDatabase, UltraVault, UltraMessage |
| [EmailCleaner](#emailcleaner) | Mailbox analysis and clean-up | 0.4.8 | UltraMail engine, UltraDatabase |
| [UltraSocial](#ultrasocial) | Cross-posting to social networks | 0.2.2 | UltraNet, UltraDatabase, UltraVault |
| [ChatCube](#chatcube) | Messenger: its own encrypted chats and calls, and nine networks in one window | 0.1.30 | UltraIM, UltraRTC, UltraNet, UltraVault |
| **Security** | | | |
| [UltraPassword](#ultrapassword) | Password vault | 0.1.4 | UltraCrypt |
| [UltraAuthenticator](#ultraauthenticator) | TOTP / HOTP two-factor codes | 0.2.8 | UltraCrypt |
| [UltraAccount](#ultraaccount) | The one ULTRA OS account: purchases, recovery, cloud and AI services | 0.2.2 | UltraNet |
| **AI** | | | |
| [UltraAIApp](#ultraaiapp) | Dashboard for the UltraAI services | 0.1.15 | UltraAI |
| [UltraClaude](#ultraclaude) | Desktop chat with Claude on a Pro / Max subscription | 0.4.2 | core |
| **Business** | | | |
| [UltraFIBU](#ultrafibu) | German double-entry bookkeeping | 0.24.5 | UltraDatabase, UltraCrypt |
| **Home** | | | |
| [SmartHomeCenter](#smarthomecenter) | Every room and device of the home in one window | 0.1.4 | SmartHome |
| [MobilePC](#mobilepc) | An Android phone as a desktop computer on a TV or monitor | 0.1.7 | Android back end, UltraDesktop |
| **Desktop and system** | | | |
| [UltraDesktop](#ultradesktop) | The ULTRA OS desktop | 0.4.1 | DesktopShell, ClipboardHistory, UltraMessage |
| [UltraStore](#ultrastore) | The app store: the window, a signed catalog, per-user installs, updates | 0.1.2 | UltraNet, UltraCrypt, UltraDatabase |
| [UltraAffiliates](#ultraaffiliates) | Earning with what a person recommends from the store: links, QR codes, numbers, payouts | 0.1.0 | UltraAccount core, Charts |
| [UltraVerify](#ultraverify) | Who somebody is, how old they are and whom they act for, proven once; a code to show and to check | 0.1.0 | UltraAccount core, UltraCrypt, QRCode, CameraCapture |
| [UltraStoreAdmin](#ultrastoreadmin) | The store's admin backend: apps and settings, packages, the signing key, translations, the signed catalog | 0.1.0 | UltraStore core, UltraDatabase, UltraCrypt, UltraAI |
| [UltraAdminSupport](#ultraadminsupport) | Where the team helps people (internal) | 0.1.0 | UltraFeedback and UltraAccount cores |
| [UltraNewsAdmin](#ultranewsadmin) | Writes ULTRA OS News (internal) | 0.1.0 | UltraAccount core |
| [UltraCloudAdmin](#ultracloudadmin) | What ULTRA OS Cloud earns and costs (internal) | 0.1.0 | UltraFeedback, UltraAffiliates and UltraAccount cores |
| [UltraAI ServerAdmin](#ultraai-serveradmin) | Which models an UltraAI model server offers (internal) | 0.1.4 | UltraNet, UltraCrypt |
| [UltraDrivers](#ultradrivers) | Codecs for videos and audio, drivers for printers and scanners | 0.1.0 (2027-01-02) | core |
| [UOS-Settings](#uos-settings) | System settings | 0.5.0 | core |
| [UOS-Localisation](#uos-localisation) | The translation editor: every set of an application's texts in one grid | 0.1.0 | core, UltraLocalisation |
| [UltraClipboard](#ultraclipboard) | Clipboard history | 0.1.5 | ClipboardHistory |
| [UltraNotifications](#ultranotifications) | Every notification after its pop-up has gone | 0.1.6 | UltraMessage |
| [UltraToDo](#ultratodo) | Task list, the most urgent first | 0.1.4 | UltraMessage, FileLoader |
| [UltraFeedback](#ultrafeedback) | Error reports, wishes and proposals to the ULTRA OS team | 0.1.5 | UltraAccount core |
| [UltraCleaner](#ultracleaner) | Removes caches, temporary files and leftovers | 0.66 | core |
| [UltraNetMonitor](#ultranetmonitor) | Which process holds which network connection | 0.17 | NetworkMonitor |
| [DeviceExplorer](#deviceexplorer) | Printers, scanners and cameras | 0.2.2 | IODeviceManager |
| [UltraWinManager](#ultrawinmanager) | Runs Windows applications on Linux | 0.1.2 (UltraWin) | UltraWin |
| [UltraWinSetup](#ultrawinsetup) | Command line for the UltraWin VM tier | 0.1.2 (UltraWin) | UltraWin |
| [UltraMessageCli](#ultramessagecli) | Command line for the UltraMessage bus | no changelog | UltraMessage |
| **Developer** | | | |
| [UltraCanvasStart](#ultracanvasstart) | Sets a computer up for UltraCanvas development | 0.4.3 | core |
| [DemoApp](#demoapp) | Showcase of every element, chart and format | 0.9.337 (framework) | everything |
| [CoderBox](#coderbox) | Programming environment: C, C++ and Pascal, build, run and debug (own repository) | 0.0.2 | core, GDB |
| [UltraDBAdmin](#ultradbadmin) | Database browser and SQL console (phpMyAdmin class), also in a browser | 0.17 | UltraDatabase, UltraVault |
| [ultralocalisation-draft](#ultralocalisation-draft) | Drafts a language's translation catalogue with UltraAI | 1.0.0 (no changelog) | UltraLocalisation, UltraAI |
| [CSSLayoutTests](#csslayouttests) | Tests for the CSS layout engine | no changelog | CSSLayout |

---

## Creative and media

### UltraPaint

**Purpose:** a bitmap editor with layers, selections, brushes and shapes. Its
feature-gap analysis aims it at the Paint Shop Pro / GIMP class.

**Capabilities:**
- A grouped tool palette: selections (including lasso and magic wand),
  brushes, airbrush, lines, shapes, smudge, clone, dodge / burn, fill,
  gradient, text.
- Layers with opacity, blend modes and locks, plus text layers.
- Adjustments: levels, curves, hue / saturation, posterise, colour to alpha.
- Filters: blurs, sharpen, edge detection, noise, pixelate, oil paint,
  erode / dilate.
- Opens and saves every raster format FileLoader lists. Layered files are
  saved as `.ucd` (UCD 2.1) or `.ucraster`.
- Imports vector drawings and 3D models, pastes from the clipboard history,
  and has a magnifier.

**Built on:** `UltraCanvasPaintSurface`, PixelFX (libvips), the clipboard
history and the Models plugin (both optional).
**Version:** 0.2.25 (2026-10-16).

### ArtCreator

**Purpose:** a vector drawing editor of the Xara Designer / ArtWorks class,
built on the framework's vector editing layer, which other editors can
reuse.

**Capabilities:**
- 19 tools, including selector, shape editor, pen, freehand, line,
  rectangle, ellipse, polygon / star and text.
- Effects: fill and transparency ramps, shadow, feather, contour, bevel,
  blend, mould.
- Rulers, guides, grid and snapping. Arrange, group, align and layers.
- Icon mode: pixel grid, snapping to pixels, a preview, export at icon sizes.
- Scripts in UltraScript: an editor, one undo step per script
  (`Docs/ArtCreator/Scripting.md`).
- Opens SVG, XAR, EMF, WMF, DXF and DWG. Saves XAR (native), SVG, DXF, EMF
  and WMF. Exports PDF, AI, EPS, CDR and bitmaps at any size.

**Built on:** VectorStorage, VectorEdit, the Bézier path model, the vector
canvas, the gradient editor and the Vector plugin.
**Version:** 0.7.3 (2026-10-17).
**Notes:** without the Vector plugin it can draw but has no file formats.
The later phases are listed in `Docs/Research/ArtCreatorVectorCanvasProposal.md`.

### UltraVideo

**Purpose:** a video editor for ULTRA OS and the other UltraCanvas desktops:
clips, photos and music on one timeline, a live preview and one-button
export.

**Capabilities:**
- A media bin for video, photos (including HEIC and camera raw) and songs.
- A viewer with scrubbing, playing through proxies on a background thread.
- A timeline with titles, an overlay-video lane, a voice-and-sound lane,
  music, transitions and fades.
- A "Make a story" wizard and an inspector with Clip, Audio and Project tabs.
- Undo / redo. Projects are `.ultravideo` JSON files, which the `videofx
  render` command can also render.
- Export presets: MP4 (720p, 1080p, 4K), WebM, GIF, ProRes, MP3. Export runs
  in the background and can be cancelled.

**Built on:** VideoFX (FFmpeg), the video timeline and timecode field
elements, and GStreamer for the draft player.
**Version:** 0.7.0 (2026-10-16).
**Notes:** it is not built without VideoFX. The roadmap is in
`UltraVideoDesignProposal.md` §11.

### UltraViewer

**Purpose:** a universal media viewer: one full-window
`UltraCanvasMediaViewer` that shows every kind of media the framework
reads.

**Capabilities:**
- Bitmaps (JPEG, PNG, animated GIF, WebP, HEIC, AVIF, JXL, PSD, EXR and
  more) through libvips, and SVG through librsvg.
- Video and audio playback with play, pause, seek and volume.
- PDF, eBooks (EPUB, FB2, MOBI, AZW), spreadsheets (ODS, CSV), STL models,
  text and Markdown.
- Browsing a folder or a playlist, a slideshow with transitions, drag and
  drop.
- Image tools: zoom, rotate, mirror, colour adjustments, sharpen, save as.

**Built on:** MediaViewer, PDFView, EBookViewer, the spreadsheet and STL
elements.
**Version:** 1.0.7 (2026-10-14).
**Notes:** `.ucd` files show only their embedded thumbnail for now. Full
rendering is planned for the UCD v2 engine.

---

### UltraSnip

**Purpose:** screenshots and screen recordings, what the Snipping Tool is on
Windows.

**Capabilities:**
- A picture or a video of an area you drag out, a window you click, or the
  whole screen.
- Started from the screenshot button on UltraDesktop's right bar or with
  `Super+Shift+S` in any window.
- A picture goes to the clipboard and the Pictures folder; a video is
  written to the Videos folder while it is recorded.

**Built on:** DesktopShell (the screen capture), VideoFX (the recording).
**Version:** 0.1.19 (2026-12-16).

## Documents and files

### Texter

**Purpose:** UltraTexter, a text editor with tabs and autosave that also
edits word-processing documents.

**Capabilities:**
- Tabs, autosave (every 60 s by default), and one running copy (a second
  start's files open in it).
- Syntax highlighting and a Markdown toolbar and side bar.
- Word-processing tabs for `.odt` and `.docx` (and `.doc`, read only):
  styles, tables with merged cells, footnotes, comments, tracked changes,
  columns.
- Spell checking, Find / Replace, a search-as-you-type bar, Go to line.
- Character encodings through iconv, and file statistics.
- PDF view (through MuPDF, optional) and printing.

**Built on:** TextArea, RichTextEdit, TabbedContainer, PDFView, FileLoader.
**Version:** 1.67 (2026-10-14).
**Docs:** [Apps/Texter/README.md](../Apps/Texter/README.md).

### UltraOffice

**Purpose:** one window for the office documents: text documents,
spreadsheets and presentations, each in a tab marked with its kind.

**Capabilities:**
- Documents in page view (RichTextEdit): styles, fonts, lists, alignment,
  tables, pictures, links, footnotes, contents; .odt and .docx read and
  written, .doc, Markdown and LaTeX read; Export as PDF and Print.
- Spreadsheets (Spreadsheet): number formats, sort, filter, fill, SUM,
  freeze panes; .ods, .xlsx, .csv and .tsv read and written, .xls read.
- Presentations (.pptx, .odp) edited in the slide editor (slides from
  layouts, shapes moved, resized and turned, text in place, pictures),
  presented full screen, exported as PDF and printed.
- The toolbar follows the tab; a Start tab with the recent files; new
  files saved as Office Open XML or OpenDocument.

**Built on:** RichTextEdit, Spreadsheet, SlideEdit and FileLoader.
**Version:** 0.1.0 (2026-11-25).
**Docs:** [UltraOffice/README.md](UltraOffice/README.md).

### UltraFiler

**Purpose:** a Windows Explorer-style file manager built entirely from
UltraCanvas elements.

**Capabilities:**
- Browser-style tabs, a folder tree loaded on demand, a breadcrumb path
  bar, view and sort settings per folder.
- Views: details, list, thumbnails, size bars, treemap. A split view shows
  two folders, with drag and drop between them.
- A preview pane for images, video, audio, PDF, spreadsheets, 3D models and
  text.
- Search that filters as you type, a background scan of sub-folders,
  type-ahead, History and Favorites.
- Remote drives: FTP, FTPS, SFTP, Dropbox, OneDrive, Google Drive,
  Nextcloud and WebDAV, with a connection log and cached listings.
- RAM discs, packing and unpacking archives, finding text in files.

**Built on:** FilerWidget, TreeView, MediaViewer, SplitPane, VirtualFS,
UltraCloud (optional).
**Version:** 1.75.0 (2026-10-17).
**Notes:** Windows, Linux and macOS. Without UltraCloud there are no remote
drives. On Windows without ImDisk a RAM disc is only a folder.

### AnchorPoint

**Purpose:** peer-to-peer file transfer directly from one computer to
another, with no file storage on a server.

**Capabilities:**
- A simple transfer protocol (Hello / Offer / Accept / Chunk / Done /
  Verified) with 256 KiB chunks and a SHA-256 check of the whole file.
- Interrupted transfers resume where they stopped.
- Incoming file names are cleaned, so a peer cannot write outside the save
  folder.
- A command-line program and a window with live progress.

**Built on:** UltraCrypt, plain sockets behind a transport interface.
**Version:** 0.2.4 (2026-10-14).
**Notes:** works on a local network. Internet use (signalling, STUN hole
punching, a relay, end-to-end encryption, pairing codes) is planned for
milestone 3.

---

### FontFinder

**Purpose:** openly licensed fonts that are not installed yet, to try with
your own words and install with one click.

**Capabilities:**
- Only fonts under the SIL Open Font License, Apache 2.0 or the Ubuntu Font
  Licence, from the ULTRA OS font mirror (a copy of Google Fonts).
- Previews in your own text, fonts that go well together, side-by-side
  comparison.
- The font list is signed and every downloaded file is checked against it.

**Built on:** UltraNet, UltraCrypt; the font mirror server
(`Server/FontMirror`).
**Version:** 0.1.4 (2026-12-16).

### UltraCharMap

**Purpose:** the character map: every character of any font, installed or
not, to put into a text or on the clipboard.

**Capabilities:**
- Accented letters, currency signs, arrows, mathematical signs, dingbat
  symbols and emoji.
- Finding a character by name, with what is known about it shown beside it.

**Built on:** core.
**Version:** 0.1.2 (2026-12-16).

### QRreader

**Purpose:** reads the QR code in a picture - a photo of a poster, a
screenshot, a code somebody sent - and opens the link in it.

**Capabilities:**
- A picture is opened as a file, dropped on the window or pasted.
- The codes are outlined in the picture; beside it stands what each one
  says, a link with the site it really goes to.
- Nothing opens by itself, and only web, mail and phone addresses open at
  all. The pictures stay on the computer.
- On Android and iOS it reads through the camera as well, and takes pictures
  other apps share with it.

**Built on:** the framework's QR code reader (`QRCodeUtils::ScanQRCodePicture`,
zbar); the camera support on a phone.
**Version:** 0.1.0 (2026-12-27).

## Web and publishing

### UltraWeb

**Purpose:** the ULTRA OS browser. It shows HTML / CSS pages as native
UltraCanvas elements, and runs WebAssembly apps that build their UI from
UltraCanvas elements.

**Capabilities:**
- Web pages through the framework's HTML reader: character sets, style
  sheets, pictures, links, back and forward.
- Forms (POST), file uploads, downloads and a downloads list.
- Tabs with their own history.
- A sandbox for WebAssembly apps: timers, fetch under browser rules, storage
  per site, clipboard writes.
- `--check` and `--page` modes that run without a window.

**Built on:** WasmHost (wasmtime), UltraNet, the HTML page loader and
`UltraCanvasWebView`.
**Version:** 0.8.3 (2026-10-16).
**Notes:** no JavaScript yet. Bookmarks, history, per-app permissions and
packaged macOS / Windows builds are still to come.

### UltraPress

**Purpose:** the website and shop builder of ULTRA OS, of the WordPress
class. Published pages are meant to be rendered by the framework compiled to
WebAssembly, with a plain HTML version of every page for search engines and
screen readers.

**Capabilities:**
- One `ultrapress` program: commands (`new`, `check`, `page`, `publish`,
  `import`, `hosts`) and an editor window.
- A block editor (heading, text, rich text, hero, picture, columns, card,
  features) with a live re-render, and text edited in place on the page.
- A site is a folder of JSON files, published as static files.
- A WordPress export importer and a media library.
- Uploads only the changed files to an FTP, SFTP, WebDAV or Nextcloud host.

**Built on:** its own engine, renderer and hosting libraries, UltraCloud,
UltraNet.
**Version:** 0.8.2 (2026-10-16).
**Notes:** phase 1. The WebAssembly renderer, new pages and menus from the
window, undo, newsletters and the phase 2 server side (forms, sign-ups) are
not built yet.

---

## Communication

### UltraMail

**Purpose:** the ULTRA OS email client for everyday mail accounts.

**Capabilities:**
- An account wizard that finds server settings itself (provider presets and
  Mozilla autoconfig), and OAuth2 browser sign-in for Gmail, Outlook and
  Yahoo.
- IMAP sync into a local store, background sync, flags kept in step both
  ways.
- A composer with Reply, Forward, rich text and signatures. Sending goes
  through an outbox that retries.
- Sender badges (contact, business, new, advertisement, spam, scam) and a
  check of each message for phishing and known scam patterns.
- HTML mail drawn natively through the CSS layout engine (no web view),
  attachments in the media viewer, inline images.
- An address book, one-click unsubscribe, copy buttons for one-time codes,
  new-mail alerts on the desktop feed.

**Built on:** UltraDatabase, UltraNet (IMAP / SMTP / POP3 / JMAP plugins),
UltraVault, UltraCrypt, UltraMessage, UltraCloud (optional, for cloud links),
HTMLReader.
**Version:** 0.10.59 (2026-10-17).
**Notes:** the docs describe it as phase 1–2, in progress.

### EmailCleaner

**Purpose:** analyses mailboxes to show who fills them and with what kind of
mail, for cleaning up cluttered or spam-heavy accounts.

**Capabilities:**
- Loads several accounts into an analysis database, from UltraMail's cache
  or from accounts added in EmailCleaner (app password).
- A keyword classifier for advertising, adult content, romance scams,
  phishing, financial fraud and executable attachments. It undoes
  obfuscation tricks first, and its rules are in an editable file.
- A sender map (treemap by sending domain) and a timetable (weekday × hour
  heatmap, traffic over time).
- A detail view with the evidence behind each verdict.
- Actions on a selected block: block the sender, move to trash, unsubscribe.

**Built on:** the UltraMail engine, UltraDatabase, UltraNet, UltraVault.
**Version:** 0.4.8 (2026-10-13).
**Notes:** accounts that need OAuth have to be set up in UltraMail first.

### UltraSocial

**Purpose:** write one post and publish it to several social networks.

**Capabilities:**
- One draft, adapted to each network (character limits, cutting at word
  boundaries, media and caption limits).
- Mastodon, Bluesky, Telegram, Reddit, X, LinkedIn and Facebook Pages.
- OAuth2 / PKCE sign-in, or pasted tokens and app passwords.
- Image posts on Mastodon, Bluesky, X and Facebook; Telegram photos and
  albums.
- "Post later" with a queue and up to 5 retries, and a history of recent
  posts with links.

**Built on:** UltraNet (HTTP, OAuth2), UltraDatabase, UltraVault, UltraCrypt.
**Version:** 0.2.2 (2026-10-12).
**Notes:** Instagram, Reddit media, LinkedIn images and AI adaptation of
drafts are still open.

### ChatCube

**Purpose:** the ULTRA OS messenger - its own end-to-end encrypted chats and
calls, and the other messengers in the same window.

**Capabilities:**
- ChatCube Direct: an ID that is a key made on the computer, chats peer to
  peer when both sides are online and through a relay otherwise, groups
  (public ones too), voice and video calls, a password and authenticator
  code to protect the ID, recovery by e-mail.
- Eight more networks, each a module loaded only once it is used: Matrix
  (encrypted rooms included), Telegram, Mastodon direct messages, the team
  chats Mattermost and Zulip, Signal (as a linked device through
  signal-cli), XMPP (TLS or WebSocket) and IRC (IRCv3, TLS).
- Texts, replies, edits, deletes, pictures, videos, files, voice and video
  messages with a progress bar; ticks, typing (in the list too, with names
  in groups), search through a chat's history and filters for pictures,
  videos, sound, files and links.
- An address in *Add* goes to the network it belongs to, and asks which when
  more than one could take it; a status line says where each network stands.

**Built on:** UltraIM (the provider modules), UltraRTC (calls), UltraNet,
UltraVault, FileLoader, the QR code element.
**Version:** 0.1.30 (2026-11-18).
**Notes:** Signal needs signal-cli installed; calls are ChatCube Direct's
only. The relay server is `Server/ChatCubeRelay`. Docs:
`Apps/ChatCube/README.md`, `Docs/Modules/UltraIM/README.md`.

---

## Security

### UltraPassword

**Purpose:** the ULTRA OS password vault: every password in one encrypted
file, organised in a tree of groups.

**Capabilities:**
- Groups nested to any depth, a card per password, search across the vault.
- Records how each site signs you in, with a rating from Weak to Very
  strong.
- A password generator with a strength meter. Copied passwords are cleared
  from the clipboard after 30 seconds.
- Argon2id + XChaCha20-Poly1305, atomic writes, file mode 0600.
- Locks on demand, after 5 minutes idle or when minimised, with a growing
  wait after wrong passwords.
- Export as a vault file or CSV. Import from Chrome, Edge, Firefox or
  Bitwarden CSV.

**Built on:** UltraCrypt.
**Version:** 0.1.4 (2026-10-13).
**Notes:** its docs say it cannot protect against malware running as the
same user while the vault is unlocked.

### UltraAuthenticator

**Purpose:** generates offline TOTP / HOTP sign-in codes (the codes Google
Authenticator and Aegis produce), kept in a vault behind a master password.

**Capabilities:**
- Adds accounts by QR code (camera, image file or screen) or by typing the
  setup key, with a strict `otpauth://` parser.
- An encrypted vault (Argon2id + XChaCha20-Poly1305). Seeds are wiped from
  memory right after each code is computed.
- A lock screen with a growing wait, locking when idle or minimised, and an
  option to hide codes until clicked.
- A password-protected "Show key" to move an account to another device.
- Encrypted backup and restore with its own passphrase.

**Built on:** UltraCrypt, libzbar for QR decoding, the camera support.
**Version:** 0.2.8 (2026-10-13).
**Notes:** it depends on a correct system clock and cannot recover a lost
master password.

---

### UltraAccount

**Purpose:** the one account a person has across ULTRA OS: the store's
purchases, UltraAuthenticator's recovery from a forgotten master password,
and next cloud storage and the paid AI services.

**Capabilities:**
- A small window to sign up, sign in and manage the profile.
- `UltraAccountCore`, the client every application that needs the account
  links.
- Kept by the UltraStore portal, an OpenID Connect provider
  (`https://account.ultraos.eu`).

**Built on:** UltraNet; the UltraStore portal.
**Version:** 0.2.2 (2026-12-12).

## AI

### UltraAIApp

**Purpose:** the dashboard for the UltraAI module: a grid of service tiles,
each opening a dialog that tries out one AI capability.

**Capabilities:**
- Ten services: chat, embeddings, speech to text, text to speech,
  translation, image generation, vision, video generation, music generation,
  code assist.
- A chat dialog and a translator dialog (source language, formality).
- A settings window to choose providers, allow a cloud fallback and edit
  endpoints.
- Uses the module's providers: Anthropic, OpenAI-compatible servers, local
  Qwen / Ollama / llama.cpp, hosted Qwen, ComfyUI, MiniMax, and mocks.
- Ultra AI Pool: shares this computer's models, or an AI service, with
  universities and schools that cannot pay for AI, while nobody uses it; shows
  the pool's capacity and a map of offers and users
  (`Server/UltraAIPool`).

**Built on:** UltraAI (with UltraNet and UltraVault).
**Version:** 0.1.15 (2026-10-16).
**Notes:** described in its build file as a dashboard demo. Services run
locally by default.

### UltraClaude

**Purpose:** a desktop chat window for Claude that runs on a Claude Pro or
Max subscription. It drives the official Claude Code CLI and never holds an
API key or token itself.

**Capabilities:**
- Sign-in through `claude auth login`, and log out from the app.
- A list of chats, each resuming the same CLI session in its own folder.
- A choice of model, permission mode (Ask / Accept edits / Plan / Allow
  everything) and working folder.
- Answers streamed as they arrive, with a Stop button.
- A badge per chat counting the lines not yet in the repository's default
  branch.
- Headless `--print`, `--list-chats` and `--count-lines` modes.

**Built on:** the UltraCanvas core. It runs the CLI as a child process.
**Version:** 0.4.2 (2026-10-15).
**Notes:** needs `claude` on the PATH.

---

## Business

### UltraFIBU

**Purpose:** German double-entry bookkeeping (Finanzbuchhaltung) with a
German interface, for small businesses.

**Capabilities:**
- Company setup with any fiscal-year start, SKR03 / SKR04 charts of
  accounts, tax keys.
- Documents (Belege) through draft, posting, payment and reversal. Journal,
  account balances, a GoBD audit log, period locking.
- DATEV import and export with file checking.
- Bank statement import and payment matching.
- UStVA calculation with an ELSTER XML file, and One-Stop-Shop.
- Customers and suppliers with EU VAT-ID checks, invoice PDFs, and an
  `ultrafibu` command line.

**Built on:** UltraDatabase (SQLite, or PostgreSQL for several users),
UltraCrypt, UltraVault, the PDF writer.
**Version:** 0.24.5 (2026-10-15).
**Notes:** it does not file tax returns itself. The ELSTER output is an XML
file for manual upload; the ERiC library is not included.

---

## Home

### SmartHomeCenter

**Purpose:** the home control window: every room and device, the scenes, the
power drawn and what happened, in one window.

**Capabilities:**
- The same view whatever radio the SmartHome module drives: Matter, Thread,
  Zigbee, Z-Wave or KNX.
- Rooms, devices, scenes, power use and a history of events.
- With no radio enabled it opens a simulated demo home (30 devices in 8
  rooms) and says so.

**Built on:** SmartHome (`SmartHomeAPI`, SmartHomeUI).
**Version:** 0.1.4 (2026-12-17).

### MobilePC

**Purpose:** turns an Android phone or tablet into a desktop computer on a TV
or monitor.

**Capabilities:**
- Shows UltraDesktop at full size on the screen and runs the UltraCanvas
  desktop applications in windows on it.
- The phone becomes the control pad: a touchpad and a keyboard. A Bluetooth
  or USB mouse and keyboard work too.
- One Android app carrying the desktop and the applications it starts.

**Built on:** the Android back end's desktop mode, EmbeddedWindowManager,
HostedApps, UltraDesktop.
**Version:** 0.1.7 (2026-12-16).

## Desktop and system

### UltraStore

**Purpose:** the ULTRA OS app store: lists the UltraCanvas applications
from a signed catalog, installs the build for the machine with the shared
libraries it needs, keeps everything up to date and removes it again. One
program, `UltraStore`: the window when started plainly, the commands when
given one.

**Capabilities:**
- The window: Discover (search, cards with Install / Open / Update /
  Remove), Categories, Installed (with the shared runtimes and the clean-up),
  Updates (one or all), an app's details with screenshots and release notes,
  Settings (channel, language, servers, trusted keys); the download queue
  with progress, pause and cancel in a panel along the bottom.
- Knows the machine: os, processor, OS version, glibc, distribution, Rosetta.
- Reads the catalog of apps and the runtime / library components they run
  on, each release with a package per target and the exact component
  versions it was built against, plus the admin backend's settings:
  minimum OS version, pricing, update period, visibility, lifecycle, flags.
- Checks the catalog's Ed25519 signature against the trusted keys and refuses
  a catalog older than the one already seen; checks packages by SHA-256.
- Picks the package for the machine and lays out the install plan with the
  shared components first, skipping what is installed.
- Fetches the catalog from the first mirror that answers and caches it for
  offline use.
- Installs: downloads through UltraNet (resumed, hash-checked), unpacks
  through VirtualFS into a per-user tree, remembers every version in a
  registry on UltraDatabase, updates, removes, collects what nothing needs.
- Next: payment. Design: `Docs/UltraStore/README.md`.

### UltraStoreAdmin

**Purpose:** the store's admin backend, run by the people who publish:
keeps the apps, runtimes and libraries with every setting the catalog
carries, the publishers, the files behind the packages and the signing key;
translates the texts; generates, signs and lays out the catalog for the web
server. One program, `ultrastoreadmin`: the window when started plainly,
the commands when given one.

**Capabilities (0.1.0):**
- Apps and components as the catalog's own objects in an UltraDatabase
  file: imported from JSON or built up setting by setting, texts per
  language, releases with their dependencies, packages per target.
- Packages copied into a package store under their SHA-256, size and hash
  measured, the entry to start suggested from the archive's listing.
- The signing key generated on the machine, its seed sealed with a
  passphrase (Argon2id, XChaCha20-Poly1305), the public half exported for
  the store; retired keys do not sign.
- Translation into every official language through UltraAI, what it
  translated marked for the store.
- `publish`: the catalog with the next sequence, free packages under
  `packages/`, paid ones under `restricted/` (served through short-lived
  signed URLs later), the media beside it, signed, and verified with the
  store's own reader and verifier before the sequence is recorded.
- The window: the apps and components in a sidebar, the form with every
  setting, the texts per language with translation, the pictures, the
  releases with their packages, the publish page with its warnings, the
  keys and the settings.
- Upload of the publish folder to the host over SFTP, FTPS, FTP or HTTPS
  PUT, what changed only, the catalog last.
- Affiliates and codes: partners with a share of the sales their codes
  make and a recruit share one level down, discount codes, QR codes and
  links, the sales ledger and the report. Design:
  `Docs/UltraStoreAdmin/README.md`.
- The payment service it reported sales from (`Server/UltraStorePay`) was
  removed 2026-12-04: the UltraStore portal (`Server/UltraStorePortal`)
  sells - Stripe or Skrill Quick Checkout, the signed report verified, the licence
  and the receipt, the signed download URLs - and keeps its own sales.

### UltraAffiliates

**Purpose:** the affiliate programme of the ULTRA OS store, for the people
who take part in it: they recommend what the store sells and earn a share of
what is bought through their links.

**Capabilities:**
- Applying, the phone code and the state of the review, signed in with the
  UltraAccount.
- Links with campaigns and their QR codes as SVG or PNG; every product with
  what a link to it pays.
- The numbers of a period, the money in each currency, the commissions, the
  payouts with their statements, the affiliates a person brought in.
- `UltraAffiliatesCore`, the client of the store portal's affiliate service.

**Built on:** UltraAccount core, the chart engine; the UltraStore portal
(`/v1/affiliates`).
**Version:** 0.1.0 (2026-12-26).

### UltraVerify

**Purpose:** a person proves once who they are, how old they are or for which
organisation they may act, and shows it where it is asked for, without showing
a document there.

**Capabilities:**
- *My proofs*: what is proven and until when, the mark beside the name, which
  service was told what, with a button that ends it, and one proof as a QR
  code that is good for five minutes.
- *Check*: a code somebody shows, read with the camera, from a picture or from
  its address; without an account, and without a network once the keys are there.
- *Organisation*: a company, an association, a school, a university or an
  authority, who may act for it, and the proof of its website.
- *Get verified*: by video call or with a picture of the document, whose number
  is covered on the device before it is sent.
- `UltraVerifyCore`, the client of the service and the check of a code.

**Built on:** UltraAccount core, UltraCrypt, the QR code and camera elements;
the UltraStore portal (`/v1/verify`).
**Version:** 0.1.0 (2027-01-01).

### UltraAdminSupport

**Purpose:** where the team helps people: what waits for a decision, the
questions and the feedback people sent, and beside a conversation the
account, the purchase or the report it is about, with what can be done. An
internal tool, never in a public package. It replaced UltraFeedback Admin.

**Built on:** UltraFeedback and UltraAccount cores; the UltraStore portal
(`/v1/operators`, `/v1/support` and its feedback service).
**Version:** 0.1.0 (2027-01-01).

### UltraNewsAdmin

**Purpose:** where the team writes ULTRA OS News: releases, updates, security
notices, events. Published posts appear in UltraDesktop's *ULTRA OS News*
widget, on the store's news page and in its Atom feed. An internal tool,
never in a public package.

**Built on:** UltraAccount core; the UltraStore portal.
**Version:** 0.1.0 (2026-12-16).

### UltraCloudAdmin

**Purpose:** where the team sees what ULTRA OS Cloud earns and what it costs:
the storage used, the accounts that pay, the income, the cost of each storage
hoster and what is left, now and over any range of days; and where the plans
people buy and the prices of the hosters are kept. An internal tool, never in a public package.

**Built on:** UltraFeedback, UltraAffiliates and UltraAccount cores; the
UltraStore portal.
**Version:** 0.1.0 (2026-12-29).

### UltraAI ServerAdmin

**Purpose:** the super administrator's tool for an UltraAI model server:
which AI models clients may install, the files behind them, which models
are offered for which topic, and who may change it. A window and the same
operations on the command line. An internal tool.

**Built on:** UltraNet, UltraCrypt; the UltraAI model server
(`Server/UltraAIModelServer`).
**Version:** 0.1.4 (2026-12-12).

### UltraDesktop

**Purpose:** the ULTRA OS desktop: one screen-sized window under all other
windows, holding the taskbar, the desktop organiser, the info panel and the
wallpaper.

**Capabilities:**
- A taskbar (left by default, or top or bottom) with system buttons and the
  running applications.
- A right bar with virtual desktops, a sticker board, notes and a screenshot
  button.
- Records every copy into an encrypted clipboard history (leaving out copies
  password managers mark as secret), with a quick panel on `Super+V`.
- An info panel: mail count, network traffic, VPN, Bluetooth, Wi-Fi, USB,
  keyboard, webcam, microphone, battery.
- Draws notifications as toasts (UltraMessage is the notification server).
- On Windows it can run beside Explorer or instead of it, and you can always
  switch back.

**Built on:** DesktopShell, ClipboardHistory, UltraMessage and the message
centre.
**Version:** 0.4.1 (2026-10-15).
**Notes:** back ends for X11 (Linux, BSD) and Win32. On macOS it runs, but
the running-apps group stays empty.

### UOS-Settings

**Purpose:** the ULTRA OS settings application, for settings that belong to
the system rather than to one app.

**Capabilities:**
- A page tree with the selected page beside it. There is no Apply button:
  every change is saved at once.
- Eight sections by subject, each with its icon; what a choice looks like is
  shown, so it is chosen by its picture.
- Appearance: light or dark, accent, font; the wallpaper; emoji.
- Desktop: the layout and the bars of each screen, the taskbar's and the
  toolbar's order, the widgets, the Sticker board.
- Apps: the Apps window, what starts with the desktop; on Windows, what starts
  at sign-in (the Windows desktop, UltraDesktop beside Explorer, or
  UltraDesktop instead of Explorer).
- Files: the file manager and the RAM disc; one shared last-used folder or one
  per application.
- Power, Language, Notifications.
- Network: the proxy, and the scanner and printer certificates trusted on
  first use, which can be forgotten.

**Built on:** the UltraCanvas core and UltraDesktop's settings code.
**Version:** 0.5.0 (2026-10-15).

### UOS-Localisation

**Purpose:** the ULTRA OS translation editor, for translating any
application into any language.

**Capabilities:**
- Every set an application's texts come from (its own, its base sets, the
  standard set) in one grid, with where each shown text comes from.
- A panel beside the grid with the selected row whole and its edit; a
  comparison language; search and filters (untranslated, drafts,
  overrides, collisions, changed).
- Takes base sets, promotes and demotes rows between the application and a
  base; saves into the source tree or the settings folder; exports JSON or
  gettext PO.
- Formerly UOS-Settings' Language > Translations page.

**Built on:** the UltraCanvas core (UltraCanvasLocalisationEditor) and
UltraLocalisation.
**Version:** 0.1.0 (2026-11-22).

### UltraClipboard

**Purpose:** the full clipboard history viewer: find, reuse, edit, save or
pin anything you copied.

**Capabilities:**
- Pinned entries first, then Today / Yesterday / Earlier, with thumbnails.
- Copy, Edit, Save as and Delete on every entry, with Undo for 8 seconds.
- Search (ignoring case and accents) and filters: text, images, files,
  links, pinned.
- Save as text, HTML, ODT or DOCX, any image type, or as the copied files.
- Shares its history with UltraDesktop's quick panel, and records while it
  is open where no UltraDesktop is running.

**Built on:** ClipboardHistory.
**Version:** 0.1.5 (2026-10-14).

### UltraNotifications

**Purpose:** the notifications after their pop-up has gone: every
notification, chat message and mail on the UltraMessage feed, to read again,
search, open and dismiss.

**Capabilities:**
- All / Chats / Mail / System, the sources with their unread counts, search
  and filters; the selected one in full with its own buttons.
- *Open* takes a mail to UltraMail, a ChatCube chat to ChatCube, and does a
  notification's first action; *Dismiss* also closes its pop-up.
- Runs without a window (`--background`, UltraDesktop's *Start with the
  desktop*) and counts the unread for the desktop's bell.

**Built on:** UltraMessage, UltraCanvasMessageCenter.
**Version:** 0.1.0 (2026-11-06).

### UltraToDo

**Purpose:** the task list: tasks with a planned end, an estimated time, a
description and attached files, the most urgent first.

**Capabilities:**
- A round + writes a task; each task is a pastel panel with round corners,
  coloured by how urgent it is.
- Ordered by the latest start (planned end minus estimated time), overdue
  tasks first.
- Files attached as to a mail, copied with the task and shown as
  thumbnails: chosen, dropped on a task, or pasted with Ctrl+V - a copied
  picture as well.
- A daily check that warns of overdue tasks and tasks to start until they
  are done, also when the computer starts, wakes up or is unlocked.
- Any number of reminders and alarms a task - before or at the latest start,
  before, at or after the planned end, or on a date - as desktop
  notifications and in the window; `--background` keeps them running without
  the window.

**Built on:** UltraMessage (notifications), FileLoader (the file dialogs).
**Version:** 0.1.0 (2026-11-17).

### UltraAlbum

**Purpose:** the photos and videos of a phone in one grid, by day, month and
year. A phone's application first: Android now, iOS to follow.

**Capabilities:**
- Reads the phone's gallery after the permission prompt, all of it or the
  photos the user chose (Android 14), and follows its changes.
- Date headers that stay in sight, a scroll handle naming the month, a pinch
  for the number of columns, hold and drag to select.
- Thumbnails made on demand and kept in a cache of up to 500 MB; no internet
  permission.
- On a computer it reads the Pictures and Videos folders.

**Built on:** UltraCanvasPhotoLibrary, UltraCanvasAlbum,
UltraCanvasMediaViewer.
**Version:** 0.1.0 (2026-12-22).

### UltraCleaner

**Purpose:** finds and removes the leftovers macOS, Windows and Linux leave
behind, and shows the exact paths before it deletes anything.

**Capabilities:**
- An overview with a usage chart per drive.
- Rule-driven clean-up of temporary files, caches, logs, crash reports,
  thumbnails, package downloads, build leftovers and the trash.
- Only removes paths a rule named, and checks each one twice (when found and
  when removed). Modes: simulate, move to trash, delete permanently.
- Photo albums: identical files, identical images, and similar shots found
  by perceptual hashing.
- On Windows: registry entries that point at missing files, removed after a
  backup, with restore.
- A command line and tests share the same engine.

**Built on:** its own headless engine, the UltraCanvas core for image
decoding.
**Version:** 0.66 (2026-10-17).

### UltraFeedback

**Purpose:** where a person tells the ULTRA OS project something: an error,
a feature wish, an app or service proposal, or a programming task to ask
about.

**Capabilities:**
- The public board and roadmap, readable without signing in.
- Sending, voting, following and commenting with an ULTRA OS account.
- `UltraFeedbackCore`, the client of the store portal's feedback service.

**Built on:** UltraAccount core; the UltraStore portal (`/feedback/`).
**Version:** 0.1.5 (2026-12-16).

### UltraNetMonitor

**Purpose:** shows live which processes hold which network connections, the
view `ss -p` gives, in a window. It only observes and never blocks traffic.

**Capabilities:**
- A live process list beside a connection list, refreshed every second,
  sortable and filterable.
- A "Via" column that follows loopback chains through local proxies, VPNs
  and antivirus software.
- Host names, and open / close events.
- Recording into a history (hour, day, week, month) with roll-ups after 30
  days.
- CSV export, and many command-line options (`--list`, `--by-app`,
  `--history` and others).

**Built on:** NetworkMonitor, UltraDatabase (SQLite).
**Version:** 0.17 (2026-10-15).
**Notes:** without elevation only your own processes are attributed. Byte
counts exist only on Linux.

### DeviceExplorer

**Purpose:** the user interface of IODeviceManager: shows the printers,
scanners and cameras connected to the computer.

**Capabilities:**
- A device tree, groupable by category and filterable, with details
  (General, Connection, Status).
- Scans on a worker thread, then follows hot-plugging.
- Asks a selected printer for its status and ink / toner levels.
- Back ends: CUPS, the Windows spooler, SANE, V4L2, and IPP / eSCL network
  devices.
- Read-only: it never prints, scans or changes a setting.

**Built on:** IODeviceManager.
**Version:** 0.2.2 (2026-10-15).
**Notes:** local scanners and cameras only on Linux. Audio, storage, serial,
Bluetooth and GPIO devices wait on new IODeviceManager back ends.

### UltraDrivers

**Purpose:** installs what a Linux computer lacks to play videos and audio,
print and scan.

**Capabilities:**
- Shows by a symbol which kinds of video and audio file play here and, for each
  that does not, names the decoder that is missing; installs them one by one or
  all together.
- Recognises the printers and scanners on USB: ready, needing a driver, needing
  only to be set up, or known to work without one. Sets a printer up and prints
  the test page.
- Finds the driver of any printer by maker and model in OpenPrinting's lists -
  some 6000 with a driver, some 13,000 that need none - and says what the printer understands (PostScript, PCL ...), how a
  page gets to it (CUPS, Ghostscript, Gutenprint ...) and how well it works.
- Lists every printer and scanner driver of the package source, by maker.
- The video player's Install button opens it.

**Built on:** core (`CheckMediaFormats`, `UltraCanvasSettingsWindow`).
**Version:** 0.1.0 (2027-01-02).
**Notes:** Linux only, and it installs only on Debian and the systems made from
it. Drivers a maker offers only on its own website are not installed; the
program opens the site.

### UltraWinManager

**Purpose:** the graphical front end for running Windows applications on
ULTRA OS through the UltraWin module.

**Capabilities:**
- Environments: isolated Wine prefixes, component installs, launching a
  `.exe` or `.msi` into an environment.
- Programs: the installed Start-menu programs of all environments, started
  by double-click.
- Windows VM: provisioning from install media, start / suspend / resume /
  stop.
- Shows which engines the host has (Wine, winetricks, QEMU, KVM) and how to
  get the missing ones.

**Built on:** UltraWin.
**Version:** follows the UltraWin changelog, 0.1.2 (2026-10-12).
**Notes:** Linux / ULTRA OS only. The Wine tier works; the VM tier has not
been validated on real hardware yet.

### UltraWinSetup

**Purpose:** `ultrawin-setup`, a command-line tool that drives the UltraWin
VM tier.

**Capabilities:** `status`, `provision` from a Windows ISO and the virtio
drivers, `start` / `stop` / `suspend` / `resume` / `watch`, `run` a program
in the VM or under Wine, install components, list programs.

**Built on:** UltraWin (no UI).
**Version:** follows the UltraWin changelog, 0.1.2 (2026-10-12).
**Notes:** Linux only. You supply your own Windows licence and ISO.

### UltraMessageCli

**Purpose:** `ultramsg`, the command line for the UltraMessage bus, for shell
scripts and tests (the equivalent of `osascript` or `busctl`).

**Capabilities:** `post` a message, `tail` live messages, `query` the
journal, list `conversations` and `endpoints`, `mark-read`, `dismiss`,
`delete`, `export`. It starts a broker itself if none is running.

**Built on:** UltraMessage (no UI).
**Version:** no changelog (source header 0.1.0).
**Notes:** local to one user session; it is not a network protocol.

---

## Developer

### UltraCanvasStart

**Purpose:** sets a computer up for UltraCanvas development: the application
form of [GettingStarted.md](GettingStarted.md), for programmers on a machine
with nothing installed yet.

**Capabilities:**
- Six steps: your computer, features, tools (checked and installed),
  framework (prebuilt SDK or built from source), project, build.
- Writes a project skeleton: `CMakeLists.txt`, `main.cpp`, presets, README,
  and an instruction file for the AI assistant you choose.
- A headless command line (`--check`, `--plan`, `--create`) that CI runs.
- Shipped as standalone archives for Linux, Windows and macOS.

**Built on:** its own engine library on the UltraCanvas core.
**Version:** 0.4.3 (2026-10-17).
**Notes:** it can only check and install for the platform it runs on.

### DemoApp

**Purpose:** the framework's showcase (`UltraCanvasDemo`): every element,
chart, diagram, module and file format, one page at a time.

**Capabilities:**
- 131 example pages: input elements, menus, pickers, tree and list views,
  tabs, the spreadsheet, the ODT and rich-text editors.
- Chart and diagram pages, media and format pages (SVG, CDR, DWG, barcodes,
  audio, PixelFX, AudioFX, AI).
- OpenGL pages (models, shaders).
- The message centre and notification toasts.
- Builds for the browser through Emscripten.

**Built on:** the whole framework and every plugin.
**Version:** the framework version, 0.9.337 (2026-10-18).

### CoderBox

**Purpose:** the programming environment of ULTRA OS. It lives in its own
repository, [ULTRA-OS-Project/CoderBox](https://github.com/ULTRA-OS-Project/CoderBox),
not under `Apps/`.

**Capabilities:**
- A tabbed code editor with syntax highlighting, find and replace, and a
  project tree; opens a folder and builds a CMake project in it.
- Build, rebuild, clean, Build & Run, with Build / Errors / Warnings /
  Application output tabs.
- C, C++ and Pascal (the GCC and FreePascal plugins). Plugins for seven more
  languages are in the source but not built.
- GDB debugging: breakpoints in the gutter, stepping, the call stack and the
  variables of each frame.

**Built on:** UltraCanvas (a submodule), GDB, CMake.
**Version:** 0.0.2 (2026-07-15).
**Docs:** [CoderBox/README.md](CoderBox/README.md), which also lists what is
not there yet.

### CSSLayoutTests

**Purpose:** a test program without UI for the CSS layout engine, for
framework developers.

**Capabilities:** 35 test cases covering block stacking, absolute / fixed /
relative positioning, Flex (grow, wrap, gaps, nesting), Grid (fixed, `fr`
and auto tracks, spans), invalidation and caching, and intrinsic sizing.

**Built on:** CSSLayout.
**Version:** no changelog (source header 1.4.0).

### UltraDBAdmin

**Purpose:** browse and query databases in the spirit of phpMyAdmin, as a
desktop application and, compiled to WebAssembly, in a browser.

**Capabilities:**
- SQLite, PostgreSQL, MySQL / MariaDB and Microsoft SQL Server, and the
  documents of MongoDB servers.
- A SQL console; editing rows and table structure; importing rows and SQL
  files; exporting tables, results and whole schemas.
- Create, copy, rename, empty and drop objects; a schema's relations as an
  ER diagram, its triggers and routines; the server's sessions and settings.

**Built on:** UltraDatabase, UltraVault.
**Version:** 0.17 (2026-12-15).

### ultralocalisation-draft

**Purpose:** a command-line tool that drafts a translation catalogue with
UltraAI (`Apps/UltraLocalisationDraft`).

**Capabilities:**
- Translates every entry of an English catalogue that the target language
  lacks, through any text-LLM or translation provider UltraAI has.
- Marks the result as a draft until a person reviews it; keeps plural forms
  and placeholders intact, and leaves out a translation that lost one.
- `scripts/translate_catalogue.py` runs it over every set of a language; the
  localisation editor's drafting button is the same step.

**Built on:** UltraLocalisation, UltraAI.
**Version:** 1.0.0 (source header; no changelog).

# ULTRA OS is not just a Linux distro – it has unique features no other Linux has

Most Linux distributions are assembled the same way. You take the kernel, add a desktop such as GNOME or KDE, and then fill the menus with applications from a dozen different projects. Each of those applications brings its own toolkit, its own file dialogs, its own idea of where passwords go and its own way of talking to the network. The result works, but it never quite feels like one system.

ULTRA OS starts from the other end. It still runs on the Linux kernel, but everything a person sees and uses is built on one foundation: **UltraCanvas**, a C++20 GUI and rendering framework, and a set of shared modules underneath it. The desktop, the file manager, the mail client, the office suite and the settings all speak the same language because they are built from the same parts.

## One GUI, from the desktop to the smallest dialog

UltraCanvas isn't a theme laid over GTK or Qt. It is the toolkit itself:

- about 60 UI elements;
- around 70 chart, diagram and gauge elements;
- a CSS-style layout engine (Flex, Grid, Block);
- Cairo, Pango and HarfBuzz rendering with full Unicode and HiDPI support;
- light and dark themes built on colour roles;
- accessibility bridges.

Every ULTRA OS application uses it, so a button, a file dialog or a context menu looks and behaves the same everywhere. When the theme, the language or the number format changes, it changes for the whole system at once.

The same framework also runs on Windows, macOS and in the browser through WebAssembly. An application written for ULTRA OS isn't locked in.

## Every Linux application, and most Windows applications too

Being built on its own foundation doesn't cost ULTRA OS any compatibility. **ULTRA OS runs all Linux applications.** Anything packaged for Linux, from LibreOffice and Firefox to GIMP, Blender and developer tools, runs on it just as on any other distribution.

On top of that, **UltraWin uses Wine to run most Windows applications** as well. Each Windows program gets its own isolated Wine environment, with your home folder mapped as `U:`. It appears as an ordinary single window on your desktop, not as a Windows desktop inside a window. A virtual-machine tier for the programs Wine can't run is planned. So moving to ULTRA OS doesn't mean leaving your existing software behind.

## Built on modules, not on a pile of libraries

Below the interface sit more than twenty modules that every application shares. None of them reinvents what another one already does:

- **FileLoader**: the single way any application opens, saves or converts a user file. Every Open and Save dialog gets its list of formats from it, save settings such as JPEG quality are kept once for the whole system, and a format plugin installed once is offered in every application.
- **UltraNet**: all networking behind one API: HTTP(S), WebSocket, FTP/SFTP, TCP/UDP, DNS and OAuth2 sign-in. TLS verification is on by default.
- **UltraCrypt**: the one place where cryptography lives: XChaCha20-Poly1305, Argon2id, HKDF and SHA-2 on libsodium. It deliberately has no menu of algorithms to get wrong.
- **UltraVault**: a system-wide encrypted store for API keys, tokens and passwords, so no application keeps its own secrets in a config file.
- **UltraAI**: AI by capability rather than by vendor. An application asks for "speech to text" or "translate this", and the person decides whether that runs on a local model (llama.cpp, Ollama, vLLM) or a cloud service (Anthropic, OpenAI and others).
- **VirtualFS**: archives, even archives inside archives, open like ordinary folders, alongside native RAM discs.
- **UltraLocalisation**: every application in the person's language from shared translation layers, with numbers, dates and sizes in their regional format.
- **UltraDatabase, UltraCloud, VideoFX, PixelFX, HTMLReader, UltraIM, UltraRTC, NetworkMonitor, WasmHost** and more cover data, cloud storage, video, images, the web, messaging, calls, network monitoring and sandboxed WebAssembly.

Because every application uses the same modules, a fix or a new feature reaches all of them at once. Add support for a new image format, and UltraPaint, UltraViewer, UltraFiler's previews and UltraOffice can all open it the same day.

## Features you won't find elsewhere

**An application message system.** UltraMessage is modelled on the RISC OS Wimp. Applications send each other structured messages: broadcast or targeted, with recorded delivery that bounces back when nobody answers, and replies by return. Applications also expose commands that scripts and AI agents can call. The desktop's message centre and notifications already run on it.

**Windows programs as native windows.** Through UltraWin, a Windows application sits on the ULTRA OS desktop like any other program: its own window, your own files, no second desktop. UltraAndroid, which would do the same for Android apps, is still at the specification stage.

**One file manager that understands everything.** UltraFiler browses archives, cloud accounts and RAM discs as folders. It previews pictures, documents, spreadsheets, 3D models, e-books, fonts, video and audio without starting another program, and its drive cards show at a glance what fills a disk.

**Every network in one messenger.** ChatCube has its own end-to-end encrypted chats and calls, and through UltraIM it also brings Matrix, Telegram, Mastodon, Mattermost, Zulip, Signal, XMPP and IRC into one window.

**A complete set of its own applications.** There are more than thirty, all on the same foundation:

- UltraOffice for documents, spreadsheets and presentations;
- UltraPaint and ArtCreator for bitmap and vector art;
- UltraVideo, a video editor;
- UltraMail with EmailCleaner, which analyses a mailbox and cleans it up;
- UltraPress for websites and shops;
- UltraPassword and UltraAuthenticator for passwords and two-factor codes;
- UltraFIBU for bookkeeping;
- UltraStore, an app store with a signed catalogue;
- UOS-Settings for the system and UOS-Localisation for translations.

**Quality enforced by the build.** The project's own checks run on every change. They refuse a file path that would break on a Thai or emoji folder name, a number written to a file in the reader's locale, a hand-drawn control that should be a framework element, and interface text that bypasses translation. Mistakes that other systems fix one application at a time are blocked here for all of them.

## Why it matters

A traditional distribution is a well-curated collection. ULTRA OS is closer to what classic personal computer systems were: one design, one toolkit, one set of services, with applications that work together because they share the same parts. It keeps everything Linux does well (the kernel, the drivers and every Linux application) and through UltraWin it adds most Windows software as well. On top of that it brings the coherence Linux desktops have usually lacked.

That is why ULTRA OS is more than another Linux distro. It is a complete operating environment built on UltraCanvas and its modules, and it is designed to grow as one system.

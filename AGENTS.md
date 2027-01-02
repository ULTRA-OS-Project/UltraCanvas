# AGENTS.md — guidance for AI coding assistants

This file tells AI assistants (Claude, Copilot, Cursor, Windsurf, …) how to
work productively in this repository and in applications built on it.
Human-oriented docs start at [README.md](README.md).

## What this repository is

UltraCanvas is a modular, cross-platform **C++20 UI and rendering framework**
(Windows, Linux, macOS, WebAssembly, ULTRA OS) plus sibling modules. Each
module gives every application one API for one service; the § is its entry
in the registry, [`Masterfile_modules.md`](Masterfile_modules.md):

| § | Module | Purpose | Where |
|---|---|---|---|
| 1 | UltraCanvas | UI widgets, layout, rendering, events, and the framework services and plug-ins below | `UltraCanvas/{include,core,libspecific,OS/<Platform>,Plugins}` |
| 2 | UltraAI | Provider-agnostic AI capabilities (LLM, STT, TTS, vision, image/video/music gen, translation, agents, batches, local models, the Ultra AI Pool) | `UltraAI/`, `Docs/Modules/UltraAI` |
| 3 | FileLoader | Universal file load/save/convert facade - every file a user loads or saves | `Docs/Modules/FileLoader` |
| 4 | UltraNet | Networking (HTTP, WebSocket, FTP, TCP/UDP, TLS, DNS, OAuth2, proxies) and protocol plug-ins | `UltraCanvas/core/UltraNet`, `Docs/Modules/UltraNet` |
| 5 | UltraDatabase | Named connections over SQLite, PostgreSQL, MySQL/MariaDB, SQL Server, MongoDB, DuckDB | `UltraCanvas/{include,core}/UltraDatabase`, `Docs/Modules/UltraDatabase` |
| 6 | UltraWin | Windows applications on Linux as native windows (Wine, QEMU/KVM) | `UltraCanvas/{include,core}/UltraWin`, `Docs/Modules/UltraWin` |
| 7 | UltraCrypt | Hashing, AEAD, signatures, key derivation, random, X.509/CMS, one-time passwords | `UltraCanvas/{include,core}/UltraCrypt`, `Docs/Modules/UltraCrypt` |
| 8 | UltraVault | Credential and secret storage | `UltraCanvas/{include,core}/UltraVault`, `Docs/Modules/UltraVault` |
| 9 | VirtualFS | Virtual filesystem: archives as folders, compression, RAM discs | `VirtualFS/` |
| 10 | UltraCloud | Cloud storage accounts and share links | `UltraCloud/`, `Docs/Modules/UltraCloud` |
| 11 | UltraAndroid | Android applications on Linux as native windows (specified, not built) | `Docs/Research/UltraAndroidDesignProposal.md` |
| 12 | UltraMessage | Messages between applications, the notification feed, the message centre | `UltraCanvas/{include,core}/UltraMessage`, `Docs/Modules/UltraMessage` |
| 13 | UltraScript | Scripting language for automating applications (three syntaxes, recorder) | `UltraCanvas/{include,core}/UltraScript`, `Docs/Modules/UltraScript` |
| 14 | VideoFX | Video probing, frames, trim / effects / joins / export (on FFmpeg) | `VideoFX/`, `Docs/Modules/VideoFX` |
| 15 | WasmHost | Sandboxed WebAssembly with memory and time limits | `UltraCanvas/{include,core}/WasmHost` |
| 16 | UltraIM | Instant messaging, every network a provider plug-in | `UltraCanvas/{include,core}/UltraIM`, `Docs/Modules/UltraIM` |
| 17 | UltraRTC | WebRTC peers, data channels, audio and video calls | `UltraCanvas/{include,core}/UltraRTC`, `Docs/Modules/UltraRTC` |
| 18 | UltraLocalisation | Every application's text in the person's language (`Tr`) | `UltraCanvas/{include,core}/UltraLocalisation`, `Docs/Modules/UltraLocalisation` |
| 19 | UltraSite | Static websites and documentation sites (HTML + JavaScript) | `UltraSite/`, `Docs/Modules/UltraSite` |
| 20 | AudioFX | Effects on decoded sound: dynamics, loudness, filters, equalisers, noise reduction, echo, reverb, modulation, speed, time stretch | `UltraCanvas/{include,core}/AudioFX`, `Docs/Modules/AudioFX` |
| 21 | PixelFX | Bitmap processing and analysis (on libvips) | `UltraCanvas/{PixelFX,include/PixelFX}`, `Docs/Modules/PixelFX` |
| 22 | IODeviceManager | Scanners, cameras and printers, local and on the network | `UltraCanvas/{include,core}/IODeviceManager`, `Docs/Modules/IODeviceManager` |
| 23 | SmartHome | Smart-home devices (Matter, Thread, Zigbee, Z-Wave, KNX), rooms, scenes, automations, widgets | `SmartHome/`, `Docs/Modules/Smarthome` |

**Inside UltraCanvas (§1), not modules of their own - and just as available
to an application.** Look here before writing any of it yourself:

| Part | What it gives an application | Where to look |
|---|---|---|
| Plug-ins | Elements: charts (line, bar, pie, financial, Gantt, ...), diagrams (flow, UML, ER, mind map, Sankey, ...), barcodes, QR codes, LaTeX and maths, Markdown, timeline, PDF view, ready-made widgets (album, slideshow, media viewer, ...). Formats: documents (PDF, DOCX/DOC/ODT, EPUB/FB2/MOBI, LaTeX), vector (SVG, AI, EPS, CDR, XAR, DXF, DWG, EMF/WMF, ODG), 3D models (OBJ, STL, FBX, STEP, ...), WebM; text recognition (OCR); raster-to-vector tracing. Also the providers of UltraNet, UltraIM and UltraMessage | registry §1 *Plug-ins section* (every folder of `UltraCanvas/Plugins/`); elements in `Docs/UltraCanvas/UltraCanvasUIElements.md` (*Charts, diagrams and codes*); formats only through FileLoader (§3) |
| NetworkMonitor | The system's socket table with the process behind every connection (not UltraNet: observes other processes) | registry §1 *NetworkMonitor section*, `Docs/Modules/NetworkMonitor` |
| Framework services | DataFormats (JSON, vector documents and geometry), HTMLReader, raster editing, hardware information, spell checking, printing, and the rest of §1 | registry §1, `Docs/UltraCanvas/` |

The registry - purpose and public function surface of every module, and in
§1 of the framework's own services and plug-ins - is authoritative. Read it
before adding cross-module code. A one-page summary of the modules is
[`Docs/Modules/ModuleOverview.md`](Docs/Modules/ModuleOverview.md).

## Documentation map (read before using a component)

- `Docs/UltraCanvas/UltraCanvasUIElements.md` — **the UI element catalogue:
  what exists, and which element to use for what.** Start here when building
  UI; the per-component docs below only help once you know the name.
- `Docs/UltraCanvasShowcaseCatalogue.md` — every page of the DemoApp's tree
  (elements, bitmap and vector formats, charts, diagrams, infographics, 3D,
  audio, video, documents, tools, widgets, modules) by name, with its
  variants and the counts per category. **Generated** from
  `Apps/DemoApp/UltraCanvasDemo.cpp`: after adding, renaming or removing a demo
  page, run `python3 scripts/generate_showcase_catalogue.py` and commit the
  page; CI runs it with `--check`.
- `Docs/UltraCanvas/` — ~100 per-component/per-subsystem docs with buildable
  C++ examples. Naming: `UltraCanvas<Component>.md` or
  `UltraCanvas<Component>Examples.md` (e.g. `UltraCanvasButtonExamples.md`,
  `UltraCanvasLineChartElement.md`, `UltraCanvasJSON.md`).
  **Consult the matching doc before writing code that uses a component —
  do not guess APIs from other frameworks.**
- `Docs/Modules/<Name>/README.md` — sibling-module docs (UltraAI, UltraNet,
  UltraDatabase, FileLoader, VirtualFS, OCR, PDF, QRCode, …). The UltraAI,
  UltraNet and VirtualFS ones are mirrors of `<Name>/README.md`: edit the
  module's copy, run `python3 scripts/generate_llms_txt.py` and commit the
  mirror it rewrites; CI fails when a mirror is stale (`MIRRORED_READMES` in
  the script lists them).
- `Docs/CSSLayout.md`, `Docs/Dependencies.md` — layout engine and
  third-party dependency policy.
- `llms.txt` / `llms-full.txt` (repo root, generated) — machine-readable
  index / full concatenation of the docs corpus for LLM consumption.
  **Written on `main`, never by a branch**: `.github/workflows/llms-regenerate.yml`
  regenerates them after every docs change lands, and `source-checks.yml` refuses
  a pull request that changes them. They are the whole corpus, so two docs
  pull requests that each carried them always conflicted there - the
  changelog's line 1 all over again, with the same cure. Running
  `python3 scripts/generate_llms_txt.py` locally is fine (it also rewrites
  the README mirrors, which ARE committed); leave the two files out of the
  commit (`git checkout origin/main -- llms.txt llms-full.txt`).
- `Docs/Wiki/` — the wiki. The guide pages are written by hand; the element
  reference (`Elements/`, `Groups/`, `Element-Index.md`, `Callback-Index.md`,
  `_Sidebar.md` and the counts on `Home.md`) is generated from the headers and
  the element catalogue by `scripts/generate_wiki.py`. **Written on `main`**:
  the same job as `llms.txt` regenerates it after a header or docs change
  lands, so a branch that changes a public header need not rerun it, and one
  that does may leave the pages out (`check_pr_overlap.py` reports a conflict
  in them as generated). `--check` says whether it is current.
- Every document the demo app opens (the `Docs/....md` paths in
  `Apps/DemoApp/*.cpp`) starts with a generated `## Contents` inventory
  linking each `##` / `###` section. After adding, renaming or removing a
  section, run `python3 scripts/generate_doc_toc.py`; CI runs it with
  `--check`, which also fails when a
  demo page names a `Docs/....md` that does not exist. Never edit the list by
  hand, and never put prose inside it - it is rewritten up to the next
  heading.
- A demo page is built with `Apps/DemoApp/UltraCanvasDemoPageKit.h`
  (`DemoKit::CreatePage`, cards, wrapping text, no fixed-size labels). Linux
  CI runs `UltraCanvasDemo --audit-layout` and `--audit-layout --pseudo-loc`
  (every text ~40% longer) on a virtual display and fails on a label or
  button narrower than its text, or content cut off without a scrollbar.
  The audit measures in the bundled Ubuntu 12, whatever the desktop's font.
  Run both before pushing a page (`--audit-page <id>` for one page).

## Core conventions

- **Language:** C++20 (Objective-C++ for macOS backends). Build: CMake ≥ 3.16.
- **Naming:** PascalCase for all identifiers (`GetText`, `SetStyle`,
  `UltraCanvasButton`). New APIs must be understandable from their names.
- **Namespace:** framework code lives in `namespace UltraCanvas`.
- **Widget creation:** widgets are `std::shared_ptr`-managed; use the factory
  helpers where they exist:

  ```cpp
  auto button = CreateButton("MyButton", 100, 50, 120, 40, "Click Me");   // identifier, x, y, w, h, text
  // equivalent: std::make_shared<UltraCanvasButton>("MyButton", 100, 50, 120, 40, "Click Me")
  // There is no numeric id argument on any element factory or constructor.
  ```

- **One string is an element's identifier.** An element built from one
  string takes it as its identifier - `UltraCanvasContainer("Row")`,
  `UltraCanvasLabel("CountLabel")` - and its text, where it has one, comes
  second or from `SetText`: `("InfoTitle", Tr("About"))`, and `("", Tr("..."))`
  for a label that needs no name. `UltraCanvasLabel` was the exception until
  2026-11 - its one string was the text - and eleven callers here had handed
  it a name (the dialog's icon, Texter's status bar, the HTML builder,
  `LabelBuilder`) against one that handed it text; `UltraCanvasCheckbox`,
  `UltraCanvasRadio` and `UltraCanvasSwitch` were built the same way. All
  four take the identifier now, as the other 38 elements with a one-string
  constructor always did. The constructors cannot refuse the old use, since
  both are one string: a label built from `Tr("...")` alone still compiles
  and shows nothing. `scripts/check_label_identifiers.py` refuses that in CI
  (`source-checks.yml`; no baseline), and refuses a new element whose
  one-string constructor takes a text; for what it cannot read - a
  variable - the framework says so on `debugOutput`
  (`WarnIfIdentifierReadsAsText`). An identifier that really reads as text
  says so with `// label-identifier-ok: <why>`.
- **Never hand-roll a UI element** — see
  [Build UI out of UltraCanvas elements](#build-ui-out-of-ultracanvas-elements)
  below. If the thing you are drawing takes input, shows a picture or presents
  a value, it is an element: use the framework's, or add one.
- **HTML, CSS and HTML entities are read through the HTMLReader module
  (`UltraCanvas/{include,core}/HTMLReader/`, always built) and nowhere else.**
  It has the parser and DOM (`HTML::Parser`, `HTML::Document`), the CSS
  parser with selector matching for any tree (`HTML::StyleSheet`,
  `HTML::MatchingRules<Traits>`), the cascade (`HTML::StyleResolver`), the
  builder of native element trees (`HTML::ElementBuilder`), the importer into
  an editable `UCRichDocument` (`ImportHTMLToRichDocument`), and the two
  helpers that keep being rewritten: `HTML::DecodeEntities` and
  `HTML::ExtractPlainText`. Do not write another tag stripper, entity table,
  `style=""` splitter or selector matcher — seven had accumulated by
  2026-10, in the Filer preview, two places in UltraMail, EmailCleaner, the
  rich document's paste path and two SVG readers, each with a different
  handful of entities. A tree of your own (SVG, XML) matches CSS selectors by
  supplying a ten-line Traits type, not a matcher. What the module lacks is
  added to it, so the next caller finds it. `scripts/check_html_reuse.py`
  enforces this in CI (`source-checks.yml`); `scripts/html_reuse_baseline.txt`
  listed the sites that predated the rule; it has been empty since
  2026-10-08 and stays so. A site that must
  stay says why with `// html-reuse-exempt: <why>`. Doc:
  `Docs/UltraCanvas/UltraCanvasHTMLReader.md`.
- **Application bootstrap:** apps are built around `UltraCanvasApplication`
  (see `Apps/Texter/main.cpp` and `Apps/DemoApp/` for canonical structure).
  A phone starts an application with no command line: files another app
  opens with it or shares with it come through `SetOpenFilesHandler`
  (`Apps/QRreader`).
- **Platform separation:** platform-specific code goes only under
  `UltraCanvas/OS/<Platform>/`; shared logic in `UltraCanvas/core/`;
  library-specific rendering backends in `UltraCanvas/libspecific/`.
- **Wrapped engines:** public engines are always wrapped behind an
  UltraCanvas-owned API (e.g. `UltraCanvasJSON` wraps yyjson) so backing
  implementations can be swapped. Never expose a third-party type in a
  public header; never call vendored libraries directly from app code.
- **UltraNet/UltraDatabase rules:** TLS verification ON by default;
  blocking ops return `UltraNetResult`/`UltraDbResult`; connection/handle
  ops return `UltraNetHandle`/`UltraDbHandle`; SQL uses parameter binding
  only. Follow existing naming patterns when adding protocols/drivers.
- **Numbers in file formats are dot-decimal, never locale-decimal.** Parse
  them with `TryParseFloat` / `ParseFloatClassic` (`UltraCanvasTextUtils.h`),
  never `std::stof` / `std::stod` / `atof` / `strtod`, and format them through
  a `std::locale::classic()`-imbued stream, never `snprintf("%f")` or
  `std::to_string(double)`. Those all honour `LC_NUMERIC`, and the Linux
  backend calls `setlocale(LC_ALL, "")` for XIM — so on a comma-decimal
  desktop an SVG `opacity="0.25"` read as 0 and the shape vanished, and the
  SVG writer emitted `M 1,5`, which reads back as the point (1, 5). This has
  now been fixed three times - in CSS, in SVG, and across the file-format
  readers and writers in 0.9.42 - which is why the rule is now checked rather
  than remembered: `scripts/check_locale_numbers.py` blocks a new one, and
  `scripts/locale_numbers_baseline.txt` lists the sites still to fix. A number
  a person typed or reads follows their locale on purpose: write it with
  `UltraLocalisation::FormatNumber` / `FormatInteger` / `FormatPercent` /
  `FormatFileSize` / `FormatDate` / `FormatTime` and read it with
  `ParseNumber` (the person's regional settings, `Docs/Modules/UltraLocalisation/README.md`),
  or say so at the site with `// locale-ok: <why>`.
- **A list a person reads is sorted with `UltraLocalisation::CompareText`**, or
  with `CompareNatural` where names have numbers in them ("Part 2" before
  "Part 10") - never with `<` or by comparing `std::tolower`ed texts, which put
  "Übersetzer" after "Zoom". It is the order of the interface's language
  (`Docs/Modules/UltraLocalisation/README.md`, *The order of names*); a list model
  gets it from `UltraCanvasListSortFilterProxy`. A key a program looks up is
  compared by its bytes: its order must not change with the language. A filter
  or search field asks `UltraLocalisation::ContainsText`, not a `find` in
  `std::tolower`ed texts, to which "über" is not in "Übersetzer"; "uber" finds
  it there as well.
- **Every file the user loads or saves goes through `UltraCanvasFileLoader`.**
  An application built on UltraCanvas opens, saves, imports and exports
  through FileLoader: its dialogs (`OpenFileDialog`, `SaveFileDialog`), its
  readers and writers (`LoadVectorDocument` / `SaveVectorDocument`,
  `LoadTextDocument`, the image writer it hands options to), its format
  inventory (`GetSupportedFormats`, `CanSaveImage`) and its save settings
  (`GetSaveSettings`, `GetImageExportOptions`, the Save dialog's Settings).
  That is what gives the user every format this build reads and writes -
  a plugin registered once is offered everywhere - and the conversions
  between them: a drawing saved as a bitmap is
  `SaveVectorDocument(document, path, size, ...)` with the types from
  `AddVectorDocumentSaveTypes`, drawn at the size the Settings give; a place
  that shows one picture (a desktop's background, a card) takes bitmaps,
  drawings and 3D models alike - `AddPictureLoadTypes(opts)` in its dialog,
  `LoadPicture(path, request, error)` for the pixels in its exact size - not
  the Bitmap category alone - and a picture sent out as a file (a mail, a
  website, a post) takes them, too: `LoadPictureAs(path, formats, picture,
  error)` converts to a type the receiver shows. A
  dialog's file types are `AddLoadTypes(opts, label, {categories})` and
  `AddSaveTypes(opts, category)` (`AddImageSaveTypes`,
  `AddTextDocumentLoadTypes` / `AddTextDocumentSaveTypes`); a codec the
  application brings itself joins them through `RegisterMediaCodec`, as
  UltraVideo's FFmpeg engine does. Never a list of formats an application
  keeps for itself, a writer it calls directly, or a raster step of its own
  for something FileLoader does. What
  FileLoader cannot yet do is added to FileLoader, not worked around in the
  application. The exception is the program's own internal files - its
  settings, caches, logs, state, a temporary file - which it reads and writes
  directly.
- **File paths and names are UTF-8, on every platform, in every
  application.** Any file or folder name must work, whatever script it is
  in: Thai, CJK, Cyrillic, emoji, accents. Convert between
  `std::filesystem::path` and `std::string` only with `PathToUtf8(p)` and
  `PathFromUtf8(s)`, and open a UTF-8 path with `OpenFileUtf8(s, mode)`
  instead of `std::fopen` (all three are in `UltraCanvasPathUtf8.h`, which is
  header-only, C++17 and has no link dependency, so headless engines and
  VirtualFS use it too). Never write `p.string()`, `p.generic_string()` or
  `fs::path(someString)`. On Windows the builds use libc++, where those go
  through the ANSI code page: `.string()` *throws* ("filesystem error: in
  __wide_to_char: Illegal byte sequence") on a name the code page cannot
  hold, and `fs::path(utf8)` quietly names a different file. That is how
  UltraFiler quit on a Thai Windows 10 machine the moment it opened a folder.
  The manifests' UTF-8 `activeCodePage` does not make this safe, because
  Windows before 10 version 1903 ignores it. For the same reason, hand a
  path to a Win32 call through the `W` API (`LoadLibraryW(p.c_str())`), not
  the `A` one. `scripts/check_path_string.py` enforces this in CI
  (`source-checks.yml`), and `scripts/path_string_baseline.txt` is empty and
  must stay that way. A path built from a wide string or a `std::u8string`
  is already correct; say so at the site with `// path-string-ok: <why>`.
  The implicit forms are just as wrong and are checked too: a UTF-8 string
  handed straight to `fs::exists(str)`, `fs::remove(str, ec)`,
  `fs::directory_iterator(str)`, `std::ifstream f(str)`, `f.open(str)` or
  `fs::path p = str;` converts through the code page as well (`path-implicit`),
  and so does a string joined onto a path with `/` or `/=`:
  `PathFromUtf8(dir) / accountId / folder` cached UltraMail's bodies under a
  mangled folder name on Windows until 0.10.18 - write
  `PathFromUtf8(dir) / PathFromUtf8(accountId) / PathFromUtf8(folder)`. A bare
  literal (`/ "mail"`) is ASCII and fine. `fopen(name, mode)` reads the name
  in the code page too (`fopen-narrow`). Write
  `fs::exists(PathFromUtf8(str))` and `OpenFileUtf8(name, mode)`.
  `PathFromUtf8` also takes a C string, a `string_view` and a path (passed
  through), so wrapping is never wrong. The check reads the file's own
  declarations and those of the repository headers it includes directly to
  tell a string from a path - so a class member declared in its header and a
  call to a function declared as returning `std::string`
  (`fs::exists(DeviceKeyPath())`) count - and reads a call that spans lines
  whole. A member access (`env.accountId`) is looked up through the whole
  include chain, since the struct is often a header or two further down. A
  string it still cannot see the type of (an `auto`, a member declared two
  different ways, a type from outside the repository) is review's to catch.
  A string that is not UTF-8 to begin with is not fixed by wrapping it in
  `PathFromUtf8`. The environment is the common case: Windows keeps the
  profile folders and the user's name there (`APPDATA`, `LOCALAPPDATA`,
  `USERPROFILE`, `TEMP`, `USERNAME` ...), and the narrow `getenv` /
  `_dupenv_s` answers in the ANSI code page. Read every variable with
  `GetEnvUtf8(name)` (`UltraCanvasPathUtf8.h`): UTF-8 on every platform, from
  `GetEnvironmentVariableW` on Windows. The check reports a narrow read
  (`env-narrow`) - of one of those names, anywhere in Windows-only code, or
  through a helper of the same file that reads narrowly - except for a
  deliberate one that says why (`// path-string-ok: ASCII 0/1 flag`). An
  `...A` Win32 call (`GetVolumeInformationA`, `GetTempPathA`) has the same
  problem and is review's to catch: call the `...W` one and convert with
  `PathToUtf8` or `PathUtf8Detail::Utf16ToUtf8`.
  `Tests/PathUtf8Test.cpp` runs every one of these calls on a Thai-and-emoji
  folder in Windows CI, under code page 1252.
- **No function of ours is named like a Win32 A/W macro.** `<windows.h>`
  `#define`s thousands of names to their `W` variant (`CreateFile` →
  `CreateFileW`, `LoadImage`, `SendMessage`, `GetMessage`, `ReplaceText`, …),
  and the macro renames our methods too — but only in the files that see
  windows.h. The declaring and the calling file then disagree and the Windows
  link fails with an undefined `…W` symbol that Linux and macOS never show;
  `UltraCanvasPdfSurface::CreateFile` broke both Windows builds that way.
  Pick another name (`CreateForFile`, `LoadImageFile`). A name the framework
  must keep is made safe by an `#undef` in the Windows platform headers next
  to the existing `#undef DrawText` (`UltraCanvasWindowsApplication.h`,
  `UltraCanvasWindowsWindow.h`). `scripts/check_platform_names.py` enforces
  this in CI (`source-checks.yml`) from the name list in
  `scripts/win32_aw_macros.txt`; `scripts/platform_names_baseline.txt` holds
  the sites that predate the check and only shrinks. A site that is correct as it
  stands says so with `// win32-name-ok: <why>`.
- **Nor like a Win32 object-like macro.** `<windows.h>` also `#define`s
  ordinary-looking words: `near`, `far`, `NEAR` and `FAR` to nothing
  (`<minwindef.h>`, so every file that sees windows.h), `IN`, `OUT` and
  `OPTIONAL` to nothing, `interface` to `struct`, `small` to `char` (the
  COM and RPC headers), and `ERROR`, `DELETE`, `TRANSPARENT`, `ABSOLUTE`
  and more to numbers. A lambda, variable, member or enumerator of that name
  compiles on Linux and macOS and fails on Windows ("expected
  unqualified-id"): `auto near = [&](...)` in the spreadsheet charts broke
  both Windows builds. Say what it is instead - `closeTo`, `distant`,
  `onHandle`. `scripts/check_platform_names.py` enforces this in CI (its
  `win32-macro` rule) from the hand-kept list in
  `scripts/win32_object_macros.txt`; the `small` and `interface` sites that
  predate it are in `scripts/platform_names_baseline.txt` and only shrink.
  A site that is correct as it stands says so with `// win32-name-ok: <why>`.
- **No identifier is named like an X11 macro.** On Linux and BSD the window
  headers reach `<X11/Xlib.h>`, which `#define`s `None`, `Success`, `Status`,
  `Bool`, `Always`, `NoValue`, `Above`, `Below`, `True`, `False` and a few
  hundred more as object-like macros, so an enumerator, method or member of
  that name compiles in the files that include X11 after it and fails
  ("expected identifier") in the one that includes a window header first.
  Say what the value means instead - `ErrorCode::Ok`, `BorderStyle::NoBorder`,
  `ArcEdgeType::AboveBaseline` - and never add an `#undef None` guard: it
  only moves the failure to the next file. `scripts/check_platform_names.py`
  enforces this in CI (`source-checks.yml`, the same check as the Win32 one)
  from the name list in `scripts/x11_macro_names.txt` (generated from the X11
  headers); its X11 entries in `scripts/platform_names_baseline.txt` are none
  and stay so. A site that is
  correct as it stands says so with `// x11-name-ok: <why>`.
- **Nor like an Objective-C runtime name.** The macOS and iOS glue is
  Objective-C++, and every C++ header a `.mm` file includes is parsed with
  `<objc/objc.h>` in effect: `YES`, `NO`, `nil` and `Nil` are macros that
  rewrite any identifier of that name, and `id`, `Class`, `SEL`, `IMP`,
  `BOOL` and `Protocol` are global typedefs that a file-scope declaration
  of the same name redefines. Inside a namespace, a class, an enum or a
  parameter list those six are free (`struct S { int id; }` is fine), so
  the rule is: no enumerator or member named `YES` / `NO` / `nil` / `Nil`,
  and nothing at file scope named like the types - put it in a namespace.
  Foundation also brings `<MacTypes.h>`, which puts `Rect`, `Point`,
  `Boolean`, `Byte`, `Size`, `Handle`, `Ptr`, `Fixed`, `Style`, `OSErr`,
  `UInt8`, `Str255` and a hundred more typedefs, and the Style constants
  `normal`, `bold`, `italic`, ..., at global scope, and `kInvalidID` as a
  macro: the same file-scope rule covers them, from the list
  `scripts/mactypes_global_names.txt` generated from that header.
  `scripts/check_platform_names.py` enforces this in CI (`source-checks.yml`,
  the same check again); its Objective-C entries in
  `scripts/platform_names_baseline.txt` are none and stay so. A site that is
  correct as it stands says so with `// objc-name-ok: <why>`.
- **An inline body in a public header uses all its parameters.** It is
  compiled into every file that includes the header, so a parameter it
  leaves unused warns in every build with `-Wextra` (the Models plugin, the
  tests, Texter, AnchorPoint). A default virtual body that ignores one marks
  it `(void)name;`, as `UltraCanvasRenderContext.h` does; the signature and
  the name stay. `PublicHeadersUnusedParamTest` (Tests/CMakeLists.txt)
  includes the framework's public headers with `-Werror=unused-parameter`,
  so a new one fails the build there.
- **Windows open over the window they come from.** Every window except an
  application's first opens on the monitor of the window it was opened
  from - never where the platform puts a window with no position, which is
  the primary monitor on Windows (`CW_USEDEFAULT`) and the main screen on
  macOS, wherever the person is working. A parent alone does not place a
  window on those platforms; a position does. After `Create()` (or
  `CreateWindow(config)`) and before `Show()`:
  - a dialog, tool window or panel that belongs to a window: give it that
    window as its parent - `config.parentWindow` before `Create()`, or
    `SetTransientParent(owner)` after it - and call
    `CenterOnParent(owner)`. `Create()` centres a `Standard` or `Dialog`
    window made with a `parentWindow` and no `config.x` / `config.y` on its
    parent by itself; a parent set later with `SetTransientParent` places
    nothing, so `CenterOnParent` follows it;
  - an independent window opened from another (a second document window,
    a compose window, a viewer, a log, the main window a start window hands
    over to): `CenterOnParent(origin)` with no parent, or
    `CenterOnActiveWindow()` where the code does not hold the origin - it
    centres over the focused window, else the first visible one, and leaves
    the application's first window alone;
  - a window with a place of its own (a popup at its anchor, a panel at a
    screen edge, a chooser on the pointer's monitor): `config.x` /
    `config.y` or `SetWindowPosition`, worked out from that monitor
    (`GetScreenBounds` of the window it belongs to,
    `UltraCanvasDesktopShell::ListScreens`), never from the primary's.

  An application's first window opens on the monitor the application was
  started from without any code of its own (`UltraCanvasLaunchScreen.h`):
  leave `config.x` / `config.y` unset, and start other programs with
  `UltraCanvasDesktopShell::LaunchProgram` / `LaunchApplication`, which hand
  the monitor on. A window that is open already and asked for again from
  another monitor moves there with `MoveToScreenOfWindow(origin)`.

  `CenterOnScreen()` centres on the screen the window is on - for a new
  window, wherever the platform put it - so it is no substitute;
  `CenterOnScreenOfWindow(origin)` is. Messages and modal dialogs through
  `UltraCanvasDialogManager` / `UltraCanvasModalDialog::ShowModal` take the
  parent they are given, else `FindActiveWindow()`, and place themselves:
  pass the parent where it is at hand. A real case: the MediaViewer's
  Curves window was made with neither, and opened on the primary monitor
  while the viewer was on the second.
- **Third-party code** is vendored under `UltraCanvas/third_party/` — do not
  modify it, and record licenses in `THIRD_PARTY_LICENSES.md`. A library, font
  or online source that is added, dropped or swapped is also named in
  `Docs/Dependencies.md` and on the Demo's *Dependencies & Third Party* page
  (`Apps/DemoApp/UltraCanvasDependenciesExamples.cpp`), in the same change.

## Build UI out of UltraCanvas elements

The framework ships ~60 UI elements in `UltraCanvas/include/`, plus ~70 more
under `UltraCanvas/include/Plugins/` — charts, diagrams, gauges, codes and
document views, in the same library. New UI is assembled from them; it is not
painted from scratch. This is the single most-repeated mistake in this
repository, so the rule is a prohibition rather than a lookup:

> **If it takes input, shows a picture, or presents a value, it is an
> element.** Never build one out of `ctx->DrawText` / `FillRoundedRectangle`
> plus a private buffer, caret, `hovered`/`focused` flag or key handler. Take
> the element from the catalogue, or add a new one to
> `UltraCanvas/{include,core}` so the next caller finds it too.

Hand-rolled controls look fine in a screenshot and then fail everywhere the
framework already solved the problem: no caret or selection, no clipboard, no
undo, no IME or multi-byte input, no keyboard-focus semantics, no theming, no
DPI scaling, no tooltip. A real case: the Filer's compress dialog painted its
own name field, so the name could only be appended to and backspaced at the
end, and it stopped answering the keyboard entirely as soon as another element
took the focus.

**[`Docs/UltraCanvas/UltraCanvasUIElements.md`](Docs/UltraCanvas/UltraCanvasUIElements.md)
is the catalogue** — every element, what it is for, and its defining header,
including the ones under `Plugins/`. Start there; the per-component docs only
help once you know the name. Searching `include/` alone is how a second
progress bar came to be written in 2026-09 while
`UltraCanvasGaugeDiagramElement` sat in `include/Plugins/Diagrams/`. The ones
reinvented most often:

| You need | Element |
|---|---|
| Text entry (single line / multi-line / with suggestions / tags / numeric) | `UltraCanvasTextInput`, `UltraCanvasTextArea`, `UltraCanvasAutoComplete`, `UltraCanvasTagInput`, `UltraCanvasSpinner` |
| A button | `UltraCanvasButton` |
| Checkbox, radio, on-off switch | `UltraCanvasCheckbox`, `UltraCanvasRadio`, `UltraCanvasSwitch` |
| Pick one of a list | `UltraCanvasDropdown`, `UltraCanvasSegmentedControl` |
| A value on a range | `UltraCanvasSlider`, `UltraCanvasRating`, `UltraCanvasStepper` |
| Static text, status pill | `UltraCanvasLabel`, `UltraCanvasBadge`, `UltraCanvasChip` |
| Show an image / any media file | `UltraCanvasImageElement`, `UltraCanvasMediaViewer` |
| Scrolling, panes, tabs, toolbars | `UltraCanvasContainer`, `UltraCanvasSplitPane`, `UltraCanvasTabbedContainer`, `UltraCanvasToolbar` |
| Menus, modal dialogs, tooltips | `UltraCanvasMenu`, `UltraCanvasModalDialog`, `UltraCanvasTooltipManager` |
| **A progress bar, or any gauge** | `UltraCanvasGaugeDiagramElement` in `GaugeMode::LinearBar` — `Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h` |
| A chart, a diagram, a QR code or a barcode | one of the ~70 plugin elements — see the catalogue's *Charts, diagrams and codes* section |

Two exceptions only: a **self-rendered view** may paint its own *content*
(`UltraCanvasFilerWidget`, `UltraCanvasAlbum`, charts) — but it still adds real
elements as children for fields, buttons and pickers; and **the element itself**
naturally owns its buffer and caret. Declare any other exception in the source:

```cpp
// ui-reuse-exempt: <why this one paints directly>
```

`scripts/check_ui_reuse.py` enforces this and runs in CI, and
`scripts/check_element_catalogue.py` enforces the other half of it: an element
that exists but is not on that page cannot be reused, because nobody can find
it.
`scripts/ui_reuse_baseline.txt` — which records pre-existing offenders — is
empty, and the intent is that it stays empty. Do not add to it to silence a
finding.

A second rule follows from using the elements: **a callback stored on a widget
must not capture a `std::shared_ptr` to that widget, or to any container above
it.** The widget owns the callback, so the callback owning it back closes a
cycle neither end escapes and the whole subtree leaks. Capture the
back-reference raw — `[button = button.get(), status]` — which is valid for as
long as the callback can run, because the thing holding the callback is the
thing being pointed at. Captures pointing the other way (a popup the lambda
keeps alive, a sibling it updates, `make_shared` state) are ownership, not a
cycle, and stay `shared_ptr`. It makes no difference where the `shared_ptr`
came from or how the lambda is stored: a parameter the function was handed
(`AddRadioButton(std::shared_ptr<UltraCanvasRadio> button)` storing
`[this, button]` on `button` leaked every radio), a setter
(`x->SetOnClick(...)`) as much as an assignment (`x->onClick = ...`), and
`[=]` or `[p = x]` as much as `[x]`. `scripts/check_callback_cycles.py`
enforces this and runs in CI; a genuine exception opts out with
`// callback-cycle-exempt: <why>`.

That raw back-reference is right on a widget and wrong anywhere that lives on
after it: **a callback handed to a dialog, a timer, the UI thread's queue or a
window must ask whether its object is still there, or be taken off when the
object goes.** A tab closed or a page changed with a question still open has
the answer run on freed memory; the Filer, the colour picker and the media
viewer each crashed that way.

- **The answer of a dialog, a posted task, a one-shot timer** asks:
  `[this, here = weak_from_this()](...) { if (here.expired()) return; ... }` -
  with a widget instead of `this`, `here = label->weak_from_this()`; in a class
  that is no element, a `std::shared_ptr<std::atomic<bool>>` the destructor
  sets to false.
- **A callback left with a window** (`onWindowClosed`, `eventCallback`,
  `SetEventCallback`, `InstallWindowEventFilter`) goes with the object: the
  destructor closes the window or takes the callback off. An element does it in
  `SetWindow()` - an element leaving its window is told so there, and its
  destructor no longer has a window to ask.
- **A periodic timer, a listener** is stopped or removed in the destructor.

`scripts/check_callback_lifetime.py` enforces this and runs in CI. It reads
text, not types: a site whose object really cannot go first says why, in the
comment above it: `// callback-lifetime-ok: <why the object is still there>`.
`scripts/callback_lifetime_baseline.txt` holds the sites that were there when
the check was written; do not add to it to silence a finding.

## Building and testing

```bash
# Ubuntu/Debian deps (the libheif plug-ins exist from Ubuntu 24.04 on:
# HEIC and AVIF decode only with the first two, and ImageFormatsTest
# insists; AVIF is written - picture variants - only with aomenc)
sudo apt install build-essential cmake libcairo2-dev libpango1.0-dev \
    libfreetype6-dev libvips-dev libharfbuzz-dev clang \
    libheif-plugin-libde265 libheif-plugin-aomdec libheif-plugin-aomenc libjxl-dev
# macOS deps
brew install cmake cairo pango freetype vips harfbuzz

mkdir build && cd build && cmake .. && make
```

The executables land in `build/`, and configuring also links
`build/share/media` and `build/share/Docs` to the repository's directories
(a symlink; on Windows a directory junction when a symlink needs privileges
the build does not have, and a copy as the last resort), which is where
`GetResourcesDir()` looks after the platform's packaged place
(`exe/Resources/` on Windows, the bundle's `Contents/Resources/` on macOS).
An application started straight from the build tree therefore finds its
icons, fonts, wallpapers and bundled documents on every desktop platform
without an install step.

The project now defaults to Clang on Linux, so install the `clang` package
alongside the existing deps. The build uses the system default linker (GNU ld,
same as CI); with a newer Clang on an older distro it automatically drops to
DWARF4 so binutils 2.38's `ld` does not choke on clang's DWARF5 output.

The full 3-OS dependency lists are in `.github/workflows/build.yml`. CI
installs Ubuntu packages with `scripts/ci-apt.sh install`, not
`sudo apt-get install`: it stops and retries a download that has stopped
dead, which apt itself waits out for as long as the job lasts. The build's
Linux legs, the Wayland row (`wayland-build.yml`) and both rows of
`element-modules.yml` (one cache, which its static row saves, and the Wayland
row's until it has one) also restore the packages the last run on `main` downloaded
(`ci-apt.sh cache-in` / `cache-out`, saved on `main` only), so a slow mirror
serves only what changed.
The Windows rows run `scripts/ci-msys2-keyring.sh` before their first pacman
call: MSYS2's first start can fail to make the keyring without anyone
noticing, and without it every download fails its verification, however often
it is repeated.
The repository has 10 GB of Actions cache, and GitHub evicts past that.
`cache-prune.yml` (`scripts/prune_actions_caches.py`) deletes every
run-numbered entry (a key ending in `${{ github.run_id }}`) but the newest of
its kind, and closed pull requests' caches, after each build. Two rules for a
new cache: a key that grows with every run ends in the run id, so the prune
recognises it; and no leg's `restore-keys` prefix may be the start of another
leg's key. `vcpkg-macos-15-` once matched `vcpkg-macos-15-intel-...`, and the
arm64 leg restored x86_64 libraries and rebuilt them all, and
`apt-debs-ubuntu-22.04-` matched `apt-debs-ubuntu-22.04-arm-...`, so the
x86_64 leg fetched every package from a slow mirror; name a leg by its
runner and its architecture (`vcpkg-${{ matrix.os }}-${{ matrix.arch_label }}-`).
`scripts/check_cache_keys.py` enforces both in CI (`source-checks.yml`): a
`restore-keys` prefix that ends at `${{ matrix.os }}` is a finding;
a key ending in a commit hash or carrying `github.run_number` is never
pruned, the combined `actions/cache` with a run-numbered key saves on every
run of every branch (restore on every run, save on `main` alone), and a
workflow that saves run-numbered caches must be on `cache-prune.yml`'s list.
A release build saves its ccache only when it compiled something, and merges
that land within minutes of each other are folded and released together:
a merge that adds a `changelog.d/` entry starts `changelog-fold.yml`, which
folds ten minutes later unless another such merge cancels the wait and starts
its own, and twenty minutes after the oldest pending entry at the latest. Its
ten-minute schedule is only the fallback: GitHub ran it every six to ten
hours, and until a fold builds, every pull request recompiles what was merged
since the last one (main's ccache is saved by release builds alone).
`downstream-update.yml` tells a repository that has this one as a submodule
of every commit on `main`, once two repository secrets say which (its header
names them). A push made with `GITHUB_TOKEN` starts no workflow, so it lists
the workflows that commit to `main` by name: rename one, or add one, and
change that list too.
A pull request builds two rows - Linux x86_64 and Windows x86_64 - and main
builds Linux arm64 as well, where the release is made. **macOS is not in the standard build** (since 2026-12-29): its row took
131 minutes in the median, Linux and Windows 47 and 41, and its runners are
the scarcest. The label `ci:macos` builds both macOS rows, Apple silicon and
Intel, on a pull request; adding it starts a run. Give a pull request that
label when it changes macOS code (`UltraCanvas/OS/MacOS/`, `MacOS/`,
`package-macos.sh`, `scripts/macos-deps.sh`, a `.mm` file, an `__APPLE__`
branch) or what it builds behaves differently there, or when the user asks
for macOS - and leave it off otherwise. `ci:distro` does not build macOS. A
pull request without the label has not been compiled on macOS: say so when
you report it green, and run `scripts/check_libcxx_syntax.py` on what
changed. **A release does not wait for macOS either**: the release build
publishes the other platforms, and its `release-macos` job then starts a run
for macOS arm64 alone, "Build - macos-arm64 (release)", which adds its
archives to the version's release some hours later. An error no pull request
built shows in that run, and only the macOS archives are missing until it is
fixed; look at the newest of those runs in the Actions list, because no
commit status speaks for them. It runs on `main`, or on the version's tag
once `main`'s `build.yml` is no longer that version's. Only the newest version
is built: one of those runs builds, the newest waits, and a version that a newer
one follows meanwhile gets no macOS archives. A version that is built twice -
a fold of applications alone keeps the framework's number - gets its macOS run
from the later build, and a push without a new number none when the release has
its macOS archives. A Build dispatched by
hand has no macOS row either unless it is a release or ticks one of the macOS
inputs below. Windows ARM is built on a release
dispatch (changelog-fold.yml's, the run that makes nearly every release -
not a plain push to main), with
the `ci:distro` label, and on a dispatch with the `windows_arm` input; outside
a release build it builds and tests but skips its half-hour installer, the
MSIX and UltraCanvasStart. The sixth, macOS Intel, is not built on main
either, only when asked for: a pull request labelled `ci:macos` (or
`ci:macos-intel`, that row alone), or a Build dispatch with its `intel`
input (a release dispatch with it set gets the x86_64 macOS archives from
its macOS run, beside the arm64 ones). One platform alone is a Build
dispatch with its one-row input: `macos-arm64`, `macos-intel`,
`linux-x86_64`, `linux-arm64`, `windows-x86_64`, `windows-arm64` - the rows
ticked and nothing else (the other inputs' rows do not apply), e.g. an
x86_64 macOS disk image of a branch or of main, uploaded as the run's
`UltraCanvas-MacOS-<version>-x86_64-unsigned` artifact. Such a run is named
"Build - <rows>", has a concurrency group of its own and is left out of a
commit's "Build result" like the scheduled warm-up; Windows arm64 builds
and tests there but does not package outside a release. With `release`
set as well (on main, `sha` the version's commit once main has moved on)
it is a release of those rows alone - "Build - macos-intel (release)":
signed and notarized, and their SDK and UltraCanvasStart archives are
added to that version's GitHub release and website folder beside the
others (the full release build's notes win over the ones it writes when
it makes the release first; the website's `SHA256SUMS` keeps every
platform's line, and its `LATEST` is left to the full build). That is
how a release made without the Intel row gets its x86_64 macOS archives
afterwards. A full release also starts `android-build.yml`, which attaches
UltraAlbum's, ChatCube's, MobilePC's and QRreader's APKs to it, signed with the project's key
(`UltraCanvas/OS/Android/packaging/README.md`, *Signing*). Android and iOS are their own workflows
(android-build.yml, ios-build.yml): Run workflow on either builds that
platform alone. It is built on the Apple silicon
runner, not on GitHub's Intel one (which ends in 2027, has no Homebrew
bottles any more, and took up to three hours a run): the row is told its
architecture (`UC_MACOS_ARCH`, CMake's `CMAKE_APPLE_SILICON_PROCESSOR`),
Rosetta runs its tests, and a step reads the architecture back from what
was built. It is still a second whole macOS build on the scarce macOS
runners, so it stays opt-in. A scheduled Build run on main (Mondays and Thursdays, 03:17 UTC) builds
that row alone to keep its ccache and vcpkg libraries warm - a pull request
restores only main's caches, and without it every Intel run started
cold, about three and a half hours; build-result.yml leaves those runs out
of a commit's "Build result". The `ci:distro` label asks for Linux arm64 and Windows ARM on a pull
request (the distribution build); adding the label starts a run with its
rows. Ask
for `ci:distro` when a change touches what only those rows would catch - a
platform layer, the packaging, a bundled library, or code that behaves
differently by platform (rule 8 of *Branch and pull-request rules*) - with
`ci:macos` as well where it touches macOS, and add `ci:distro` when the
user asks for a "distro build" with a pull request. One row alone is its
own label, named as the dispatch's one-row inputs: `ci:macos-arm64`,
`ci:macos-intel`, `ci:linux-x86_64`, `ci:linux-arm64`, `ci:windows-x86_64`,
`ci:windows-arm64` - each ADDS its row to the pull request's build (Linux
arm64 without Windows ARM, say, or macOS arm64 without the Intel row) and
never takes a standard row away; the x86_64 Linux and Windows
ones name rows a pull request always builds. A left-out row reports
under its own name, so a required check never waits on it - and it reports
**success** after a few seconds, with a notice that it was not built: a
green row is not a build unless it ran for minutes.
A label the Build does not read - `ci:wasm`, `ci:emulator`, `ci:ios`, or one that
does not start with `ci:` - starts a Build run too (GitHub cannot filter by
label), but that run skips every job, cancels nothing (a concurrency group
of its own) and never sets "Build result"; the pull request's build goes on.
The Android build (`android-build.yml`) builds arm64-v8a alone on a pull
request; x86_64 and the emulator jobs that run it - the demo at two
densities, MobilePC on a second display - run on `main`, the weekly run and a
manual dispatch, and on a pull request labelled `ci:emulator`. Ask for
`ci:emulator` on a change to the Android layer or to what MobilePC carries,
so it is seen running on a device before it merges rather than after;
adding the label starts a run with those jobs. Without it they are left out
under the names *android emulator (${{ matrix.label }})* and *android
emulator (MobilePC, second display)*, reported **skipped**.
**Apps outside the standard build.** Every app built makes every row
longer, so an app whose code few pull requests touch can be taken out of the
standard build: it is listed in `.github/ci-apps.json` with the CMake options
that build it and its tests (UltraFIBU, since 2026-12-05; UltraClaude, since
2026-12-15). The Build gate
passes those options OFF - on pull requests and on main alike - unless a pull
request carries the label `ci:<app>` (any letter case: `ci:UltraFIBU`,
`ci:UltraClaude`) or a
Build dispatch names the app in its `apps` input; then they are ON and the
app's tests run on every row built. An entry can be a group: `admin` is the
team's back-office tools (UltraStoreAdmin, UltraFeedback Admin, UltraAI
ServerAdmin, since 2026-12-16; ULTRA OS News Admin, since 2026-12-25;
UltraCloud Admin, since 2026-12-29), label
`ci:admin`, and is marked
`"packaged": false` - it never ships: main leaves it off, the gate refuses a
release dispatch that names it, and `package-win.sh` skips its programs by
name. A new admin app joins that group (its options in the file, its
program in `package-win.sh`'s skip list), never the standard build.
UltraDBAdmin is a product for users and stays in the standard build. Adding the label starts a run. Label a
pull request `ci:<app>` whenever it changes that app, or code the app
compiles directly from the framework (UltraFIBU compiles the PDF writer and
VectorStorage itself) - nothing else builds it. To take another app out,
add it to the file; a step that runs its tests or checks them by name asks
`contains(fromJSON(needs.gate.outputs.apps), '<app>')`.
There is no nightly run (switched off on 2026-11-25; `build.yml`'s `on:`
says how to turn it back on). A change in a runner image or in the
libraries the runners install fresh (MSYS2, Homebrew, apt) therefore shows
first on the next merge or pull request: a row that goes red on a change
that cannot have caused it is that, not the change.
The Android build (`android-build.yml`) builds arm64-v8a alone on a pull
request; the x86_64 build, ChatCube's two and the three emulator jobs run
on main (a push, the weekly run, a dispatch).
**iOS is built only for iOS-only code, or when it is asked for** (since
2026-12-28), because it takes two macOS runners, the scarcest.
`ios-build.yml` runs on main when a push changes code only iOS apps are made
of (`UltraCanvas/OS/iOS/`, `scripts/ios-*`, `Tests/iOS/`), and on a pull
request labelled `ci:ios` - on each push; adding the label starts a run. Give
a pull request that label only when it changes that code, or when the user
asks for an iOS build. **ChatCube is not a reason**, although it is an iPhone
and iPad app too, and neither is shared code that an iOS app happens to link
(the core, UltraNet, UltraAI's adapters, a `CMakeLists.txt`): #1689 was
labelled for that and turned red on 2026-12-28 only because GitHub twice had
no Mac for its `ios (device)` job. When a pull request carries the label
without such a reason, take it off and cancel its waiting iOS run; no check
of `main` waits for it. Publishing ChatCube for iPhone or iPad needs no
iOS build beforehand: it is this workflow with the *testflight* box ticked,
which builds the app and uploads it only when that build succeeded. (By
hand: Actions tab -> *Run workflow*, against any branch.) An app made for iPhone or iPad alone adds its folder to the `paths`
of `ios-build.yml`; one that is a desktop program too does not.
The WebAssembly build (`wasm-build.yml`) runs on main and on a pull request
labelled `ci:wasm` - every variant, on each push; adding the label starts a
run. Label a pull request `ci:wasm` when it changes the browser build: the
WebAssembly backend (`UltraCanvas/OS/WASM/`), its sysroot, the `EMSCRIPTEN`
branches of the CMake files or the code, or an app built as a page or on
the runtime (UltraPaint, ArtCreator, UltraDBAdmin, the UltraStore web store,
UltraWeb). On desktop rows those apps are in the standard build; the
browser builds them only here. Without the label a pull request's run is
all skipped jobs.
ULTRA OS, the Linux distribution (`Distro/`, `distro.yml`): a change there has
its names checked and its configuration packages built on Debian. The suite's
packages, the session's test and the installer image take hours and are made
only on *Run workflow* or on a pull request labelled `distro:image`. A new
program goes into `Distro/packages/ultracanvas/programs.txt` as well as into
`package-linux.sh`; `Distro/tests/check-distro.py` says so when it is missing.
UltraAI builds standalone: `cmake -S UltraAI -B build -DULTRAAI_BUILD_TESTS=ON`
then `ctest --test-dir build`. With `-DULTRAAI_ADAPTER_LLAMACPP=ON` the
llama.cpp adapter is built (the engine is fetched from GitHub, or taken from
`ULTRAAI_LLAMACPP_SOURCE_DIR`) and its test runs on a model the build
generates (`UltraAI/tests/make_tiny_llama_gguf.py`, needs Python with
numpy); `ultraai-llamacpp.yml` runs that in CI, since the build rows never
compile the adapter. With `-DULTRAAI_ADAPTER_MOONSHINE=ON` the Moonshine
text-to-speech adapter is built on Moonshine's prebuilt library (fetched
from GitHub, or `ULTRAAI_MOONSHINE_LIBRARY_DIR`), and with
`-DULTRAAI_MOONSHINE_TEST_ASSETS=ON` its test fetches the German voice
(47 MB) and speaks; `ultraai-moonshine.yml` runs that in CI, on Linux
x86_64 only. `scripts/tts_roundtrip.py` measures how well a voice is
understood (speak, transcribe with whisper.cpp, count the wrong words). Framework tests live under `Tests/`.

**Downloads in CI retry.** Apt installs go through `ci-apt.sh`; every other
download a CI step makes retries too: a file through
`curl -fsSL --retry 5 --retry-all-errors` into a file (never piped straight
into `tar`), and a tool with no retry of its own - a `git clone`, a
submodule update, `emsdk install`, an installer script - through
`scripts/ci-retry.sh [--clean DIR] -- <command>`, three tries 30 s and 60 s
apart, `--clean` emptying a clone's folder between them. A bare `wget` of
`llvm.sh` once failed both Linux legs in under a second. A container image
comes through `scripts/ci-pull-image.sh --as <local name> <image> [<image>
...]`: the same image from several registries, the first that answers, then
`docker run <local name>` - never a job `container:`, a `services:` entry or
a `docker run` of a bare Docker Hub name, which hang on one registry (Docker
Hub turned the SDK job away twice in a minute; Amazon's public registry
limits by address too). `scripts/tests/test_ci_pull_image.py` fails a
workflow that does. DuckDB, which UltraDatabase loads at run time and no
runner has, comes through `scripts/ci-fetch-duckdb.sh`, pinned by checksum.

**Cloud sessions.** The Claude Code cloud image is a general Ubuntu 24.04
without most of the libraries CI installs, and CMake leaves a missing optional
library out without a word - so `.claude/settings.json` also runs
`.claude/hooks/session-start.sh` on `SessionStart`. In the cloud only
(`$CLAUDE_CODE_REMOTE=true`) it installs every package in its `PACKAGES` list
that is not installed: CI's Linux list (`.github/workflows/build.yml`) under
Ubuntu 24.04's names, with 24.04's own MuPDF, libopusenc and c-ares where CI
builds them from source - the libraries of the MQTT, AMQP, CoAP, SNMP and
SSH plug-ins among them, which neither installed until 2026-10, so a change
to one of those five compiled nowhere, and Avahi's client library, without
which the mDNS plug-in was not built here. It also installs Python's
`websockets` package with pip, as CI does - not from that list: the loopback
server of UltraNet's WebSocket tests needs the package's 13.0 API and
Ubuntu's own is older - so those twelve tests run here instead of skipping. Without it, UltraCrypt built without libsodium and
every credential-vault test failed here while passing in CI, and VideoFX, the
PDF plugin, UltraWin, UltraNet's resolver and UltraFIBU's multi-user server
were not built at all. A cold container takes about a minute, a warm one a
fraction of a second; it never blocks the session, and when an install fails
it says so in one line in the session's context. It also unpacks libc++'s headers into a private folder for
`scripts/check_libcxx_syntax.py` (`--fetch-libcxx`), rather than installing
`libc++-dev`: on 24.04 that removes the `libunwind-dev` GStreamer's dev
package needs, and the build silently loses its media backends. It also generates the
comma-decimal locale `de_DE.UTF-8`, as CI's Linux rows do: the tests that hold
file formats to dot-decimal numbers (`HTMLReaderTest`, `ModelLocaleDecimalTest`,
`DiagramJsonLocaleTest` and the rest) skip without one, and the image has none.
The services CI starts for
its live tests (PostgreSQL, Avahi, the IPP printer) are not set up; those
tests skip. A test that fails here but passes in CI because a library is
missing is fixed by adding the package to that list, not by treating the
failure as expected; re-run `cmake` on a build directory configured before
the install. To build what CI builds, configure with the options of CI's
*Configure CMake (macOS/Linux)* step. The same hook widens the clone's fetch refspec to
every branch and fetches the session branch's `origin/<branch>` copy: a cloud
clone is shallow and single-branch, and without that copy both Stop hooks -
the repository's and the image's own `~/.claude/stop-hook-git-check.sh`,
which the image rewrites every turn - reported a pushed branch as unpushed.

**Tests that need a display.** A few tests under `Tests/` open a real window
and read the composited pixels back (`CaretStackingTest`,
`TextMetricsScreenshotTest`, `TextAreaSpellCheckTest`). They skip themselves
without a `DISPLAY`, so a bare CI machine passes them; to run one, give it a
display with `xvfb-run -a ./build/bin/TextMetricsScreenshotTest`. Two things
about a window under Xvfb catch people out:

- There is no window manager, so the window is never activated, and a window
  that is never activated draws no caret and reports no focused element. That
  is correct behaviour, not a bug in the test. A test that needs focus hands the
  application the activation event the backend would have delivered and then
  focuses the element: `DisplayTest::FocusElement(app, window, element)` in
  `Tests/DisplayTestSupport.h` does both and says whether it worked. Driving
  it from outside with `xdotool windowfocus` works too but is slower and needs
  another package.
- There is no event loop unless the test runs one, so frames are driven by
  hand: `DisplayTest::Frame(window, {elements})` marks them dirty and renders
  once, and `DisplayTest::WaitForCaret` drives frames until the shared caret is
  claimed. A text input shows its caret only while nothing is selected, so
  measure the caret before making a selection.

A skip passes, so a window test that only ever skips in CI checks nothing:
`FileDialogTest` failed on every display from 0.9.541 until 2026-11-15
while CI's plain `ctest` reported it green. So a new window test does two
things. It joins one of the *Run ... on a virtual display (Linux)* steps in
`.github/workflows/build.yml`: the framework's own go in *Run the framework
window tests*, whose list is checked against what ctest registers. And it
fails rather than skips when `ULTRACANVAS_TEST_DISPLAY_REQUIRED` is set,
which those steps do: its skip asks `DisplayTest::DisplayRequired()`
(`Tests/DisplayRequired.h`, which includes nothing of the framework's and
which `DisplayTestSupport.h` brings along) first.
`scripts/check_window_tests.py` enforces both in CI (`source-checks.yml`) for
every test source that reads `DISPLAY` or calls `XOpenDisplay`. A source
that is no window test says so with `// window-test-exempt: <why>`, and one
ctest entry of several built from a source - a mode of the binary that opens
no window - with `// window-test-exempt(<ctest name>): <why>`.

A program's start-up and shut-down under Xvfb need no X client to send the
close: `ULTRACANVAS_CLOSE_AFTER_MS=2000 xvfb-run -a ./build/bin/ultrapress`
opens the window, runs two seconds, closes it the way the window manager's
close button would (`onWindowClosing` may refuse, `onWindowClosed` runs, the
settings are written) and ends. `UltraCanvasApplication::CloseAllWindows()`
is the same from inside a test.

The light or the dark look - or a font, an accent, a text scale, high
contrast - is chosen for one run with `ULTRACANVAS_HOST_APPEARANCE`, which
stands in for the desktop's settings
(`Docs/UltraCanvas/UltraCanvasHostAppearance.md`):
`ULTRACANVAS_HOST_APPEARANCE=dark xvfb-run -a ./build/UltraToDo` shows the
dark look with no change to the code, and `=light` the light one. An
application that follows the host (the default policy) or builds its own
theme from it (`SetThemeProvider`) takes it; one fixed at
`ThemePolicy::Light` or `Dark` keeps its look. Screenshot a page in both
before calling it theme compliant.

`TextMetricsScreenshotTest` doubles as the screenshot fixture for the
text-metrics and crisp-border rules: with `ULTRACANVAS_SCREENSHOT_DIR=<dir>` it
writes the window as PPM files (the caret, a selection, the popup menu) that
any image tool converts. With `GDK_SCALE=2` it renders at 2x and skips its
pixel assertions, which are written for whole logical pixels; the PPM is
still read back at logical size, so for the actual 2x pixels take an X
screenshot of the Xvfb display instead (`import -window root shot.png`).

`-DULTRACANVAS_BUILD_NET_TESTS=ON` adds two UltraNet binaries: `UltraNetTests`
(pass/fail suite) and `UltraNetApiStatus`, which probes every public
`UltraNet_*` entry point and prints WORKING / IMPLEMENTED / NOT IMPLEMENTED /
BROKEN per function — run it before assuming a networking API is usable in a
given build. See `Docs/Modules/UltraNet/ApiStatus.md`.

### One shared core, on every platform

The framework is **one shared library per platform** - `libUltraCanvas.so`,
`libUltraCanvas.dylib`, `libUltraCanvas.dll` (`ULTRACANVAS_BUILD_SHARED`, the
default and what every CI row passes) - and the UI-free modules are **inside
it**: UltraNet, UltraWin, UltraCrypt, UltraVault, UltraDatabase, UltraMessage,
NetworkMonitor, AudioFX and VirtualFS are each built as a static archive that the
shared core absorbs whole (`$<LINK_LIBRARY:WHOLE_ARCHIVE,…>`, "MODULE HOMES" in
`UltraCanvas/CMakeLists.txt`), so the core exports their complete API and
every running application shares one copy of the code and its global state.
Until October 2026 the core was static on macOS, so each of the ~20 `.app`
executables carried the whole framework, and on Linux and Windows an app that
linked a module archive next to the shared core got a second copy of that
module - two registries, two connection tables. The rules:

- **Link a module by its public name** - `UltraNet`, `UltraWin`,
  `UltraDatabase`, `UltraVault`, `UltraCrypt`, `UltraMessage`,
  `NetworkMonitor`, `AudioFX` - never by its archive (`uc-net`, `uc-database`, …). The
  public name is an INTERFACE target that resolves to the shared core, or to
  the archive under a static core, and carries the module's headers and
  switches either way. Only `UltraCanvas/CMakeLists.txt` and the other
  archives name an archive - and the one exception, a test that must put the
  archive in a rescanned link group with a *static* core
  (`Tests/UltraNet/CMakeLists.txt` says why), names it only on that branch.
- **A new UI-free module follows the pattern**: `add_library(uc-<name> STATIC …)`,
  dependencies on other modules by *their* archive names,
  `_ultracanvas_module_home(<Name> uc-<name>)`, and its archive added to the
  one `_ultracanvas_absorb_modules(…)` call, dependents before the modules
  they use. A module that links the core (UltraClipboardHistory,
  UltraMessageCenter) is not absorbed; it links the core and the homes it needs.
- **Do not link a module archive and the core on one line**, and do not add a
  `_uc_core_shared` conditional of your own: that was the workaround for
  UltraNet and UltraWin before they had homes, and every one of them is gone
  (UltraMail, UltraSocial, UltraCanvasStart, UltraWeb, UltraCloud and the
  tests simply link `UltraNet` now).

### Packaging a new app for macOS

`package-macos.sh` ships the apps as one suite folder, `UltraCanvas/`, with a
single shared `Frameworks/` that every `.app` loads its dylibs from
(`@executable_path/../../../Frameworks/`) - the shared core,
`libUltraCanvas.1.dylib`, among them. Linux (`lib/`) and Windows (one
`dist/` folder) already shared their libraries; macOS gave each `.app` its own
copy of the ~90 Homebrew dylibs, so every new app added ~95 MB to the
download - two apps added in October 2026 took the macOS DMG from 431 MB back
to 556 MB - and, until October 2026, its own statically linked copy of the
framework on top. The rules:

- **Add an app with a `build_app_bundle` call** in `package-macos.sh`, above
  `finish_suite`. That is the whole job: its libraries go to the shared
  `Frameworks/`, and it is signed and notarized with the suite.
- **Never give an app its own `Contents/Frameworks/`**, copy dylibs into a
  bundle by hand, or point a load command anywhere but the shared folder.
  `verify_suite` fails the packaging run (and CI) when an app carries
  `Contents/Frameworks/`, when a binary needs a dylib missing from the shared
  folder, when one still loads from Homebrew or the build tree, or when the
  shared folder holds no `libUltraCanvas.*.dylib` - a static core on macOS is
  a packaging error now, not a configuration.
- **A command-line tool** goes through `build_cli_tool`: it lands in the suite
  folder as `<name>/bin/<name>` and loads from the same shared `Frameworks/`
  (`@executable_path/../../Frameworks`), never from a folder of its own.
- **Check the size** in the job summary - "macOS suite sizes", and "Package
  sizes" on the Linux and Windows rows, which list the core library, the sum
  of the application executables and each one: a new app should add roughly
  its executable and resources, a few MB - not a second copy of the libraries
  or of the framework.
- **Do not write `LSMinimumSystemVersion` yourself.** `finish_suite` reads the
  minimum macOS from the app's binaries and the shared `Frameworks/`, writes
  it into the app's `Info.plist`, and fails when something needs a newer
  macOS than `MACOSX_DEPLOYMENT_TARGET` (CI: 14.0) - dyld refuses such a
  binary whatever the plist says.
- **An app that opens the camera or the microphone gets a line in
  `camera_usage` / `microphone_usage`** in `package-macos.sh`, with the
  reason the user reads in the macOS prompt. That one line writes the
  `NS*UsageDescription` key into its `Info.plist` and the hardened-runtime
  device entitlement into what it is signed with. A signed app needs both:
  without the key TCC terminates it, and without the entitlement the device
  is refused before the user is asked. Do not add device entitlements to
  `MacOS/entitlements.plist`, which every app is signed with. Every app gets
  the local-network reason and `NSBonjourServices`, because any app that
  prints browses for IPP printers. A new Bonjour service type the framework
  browses goes into `BONJOUR_SERVICES` there; one an app announces or looks
  for itself (ChatCube Direct's `_chatcube._tcp`) into
  `app_bonjour_services`, with its reason in `local_network_usage`.
- **An app that loads UltraNet's plug-ins (IMAP, SMTP, mDNS, ...) gets a line
  in `ultranet_plugins_of`** in `package-macos.sh`, naming the plug-ins it
  loads (`all`, or names such as `mdns`): its bundle gets them from
  `<build>/Plugins/UltraNet/` in `Contents/PlugIns/UltraNet/`, where UltraNet
  looks inside a bundle, with their libraries in the shared `Frameworks/`.
  On Linux and Windows every app finds every plug-in in one shared folder; a
  bundle carries only its own, so an app left out finds none - UltraMail
  reported no IMAP plug-in, DeviceExplorer found no network printer or eSCL
  scanner. A plug-in the framework loads for an app counts as the app's:
  every app that prints (`ShowPrintDialog`, `PrintTextWithDialog`,
  `PrintDocumentWithDialog`, or IODeviceManager's printers) names at least
  `mdns`, the DNS-SD browse behind the network printers the print dialog's
  choice is looked up among.
- **An app published in UltraStore is cut out of the suite with
  `--store-app <App>`**, the one exception to the shared folder besides
  UltraCanvasStart: a bundle in `dist-store-macos/` with a
  `Contents/Frameworks/` of its own holding exactly what it loads, which
  `scripts/package-store-app.sh <App>` zips (`Docs/UltraStore/README.md`,
  *Packaging an application for the store*). It is never put back into the
  suite.
- **An app for the Mac App Store is cut out with `--mas-app <App>`** the
  same way, then made the store's: the identifier of its App Store Connect
  record in `mas_record_id` (exactly - App Store Connect compares the case;
  the suite's bundle is built with it), the App Sandbox with what the app
  does in `mas_sandbox_of` (the devices come from the usage lines above),
  what the sandbox cannot run in `mas_left_out_of`, its answer to App
  Store Connect's export questions in `mas_export_compliance_of` (its
  maker's declaration - `--mas-app` refuses an app without one), and an installer
  package in `dist-mas/`, signed for the store when `MAS_PROVISIONING_PROFILE`
  names its profile. In the code, `RunsInMacAppSandbox()` is that program:
  the framework's file dialogs are the system's panels there, `OpenURL`
  goes through `NSWorkspace` and `SetLaunchAtLogin` through `SMAppService`;
  an app must not start another program there. ChatCube is the one so far
  (`Apps/ChatCube/macos/README.md`).
- **A library a new app needs goes into `MacOS/deps/vcpkg.json`**, not into
  a `brew install` in CI: the libraries CI bundles are built with vcpkg for
  that macOS (`MacOS/deps/README.md`), and one taken from Homebrew carries the
  runner's macOS and fails the check above.
- The apps only run inside the suite folder; users install by dragging the
  whole `UltraCanvas` folder to Applications. Say so wherever the macOS
  install is described.

### Packaging a new app for Windows (MSIX)

`package-win.sh` copies every `.exe` into `dist/`, and the zip, the installer
and the MSIX (`package-win-msix.sh`) are all built from that one folder. The
MSIX is one package for the whole suite. **Never give an app its own MSIX:**
it would carry a copy of all the shared DLLs. The one exception is an app
published in the Microsoft Store as a product of its own (UltraTexter):
`./package-win-msix.sh --app <Program>` cuts it out of `dist/` with only what
it loads, under the app's own version and Partner Center identity, beside the
suite package and never in its place (*One application on its own* in
`Docs/UltraCanvas/UltraCanvasWindowsMSIX.md`). An app gets its Start menu
entry in the MSIX under the installer's rule, read from the same sources:
its desktop entry (`Apps/<App>/<App>.desktop`: `Name=`, `Comment=`, `Icon=`)
or, without one, a GUI-subsystem `.exe`. So a new app needs nothing added for
the MSIX. The Linux package's `add-to-menu.sh` and UltraStore's menu entries
come from the same desktop entry: `package-linux.sh` refuses an app without one
(a command line goes in its `NO_MENU_ENTRY`). Inside the package, the app's folder is read-only, it starts in
System32 rather than its own folder, and its registry writes stay inside the
package. Read *What changes inside a package* in
`Docs/UltraCanvas/UltraCanvasWindowsMSIX.md` before an app writes next to its
`.exe`, opens a relative path, or registers itself with Windows.

An app offered **as a download of its own** (UltraMail on a website) gets an
installer of its own the same way: `scripts/package-store-app.sh <App>
--installer` builds `<App>-Setup-Windows-<v>-<arch>.exe` from the folder it
cuts out of `dist/` for the store (`Windows/Installer/UltraCanvasAppSetup.nsi`),
beside the suite's installer and never in its place. Never add an app to
`UltraCanvasSetup.nsi` or give it a hand-made folder: what the app loads comes
from the same cut as its store package (*Packaging an application for the
store* in `Docs/UltraStore/README.md`), and its name and icon from its desktop
entry.

## Versioning

The **first line of a changelog is the single source of truth** for a version,
and **every application keeps its own changelog and versions itself**. The
framework changelog covers the framework — `UltraCanvas/`, the modules, the
build system, CI — plus DemoApp, which is the framework's showcase and ships in
the suite's packages, `UltraCanvas-<OS>-<ULTRACANVAS_VERSION>-<arch>`.

| Changelog | Drives |
|---|---|
| `Docs/UltraCanvas/CHANGELOG.md` | UltraCanvas core, the modules, the build system, DemoApp |
| `Docs/AnchorPoint/CHANGELOG.md` | AnchorPoint |
| `Docs/ChatCube/CHANGELOG.md` | ChatCube — the ULTRA OS messenger |
| `Docs/ArtCreator/CHANGELOG.md` | ArtCreator |
| `Docs/DeviceExplorer/CHANGELOG.md` | DeviceExplorer |
| `Docs/SmartHomeCenter/CHANGELOG.md` | SmartHome Center — the home control window |
| `Docs/UltraDesktop/CHANGELOG.md` | UltraDesktop — the ULTRA OS desktop |
| `Docs/MobilePC/CHANGELOG.md` | MobilePC — UltraDesktop on a TV or monitor, run by an Android phone |
| `Docs/EmailCleaner/CHANGELOG.md` | EmailCleaner |
| `Docs/Modules/UltraWin/CHANGELOG.md` | UltraWin — the Windows tier, UltraWinManager and UltraWinSetup |
| `Docs/Texter/CHANGELOG.md` | UltraTexter |
| `Docs/UltraAI/CHANGELOG.md` | UltraAI and its dashboard app |
| `Docs/UltraAIServerAdmin/CHANGELOG.md` | UltraAI ServerAdmin — the model server's admin tool |
| `Docs/UltraAuthenticator/CHANGELOG.md` | UltraAuthenticator |
| `Docs/UltraAccount/CHANGELOG.md` | UltraAccount — the ULTRA OS account: sign-up, email and phone, subscription |
| `Docs/UltraAffiliates/CHANGELOG.md` | UltraAffiliates — the store's affiliate programme: links and QR codes, the numbers, the payouts |
| `Docs/UltraFeedback/CHANGELOG.md` | UltraFeedback — error reports, feature wishes, proposals and programming inquiries, with a public board |
| `Docs/UltraFeedbackAdmin/CHANGELOG.md` | UltraFeedback Admin — the team's triage, answers, merges and product list |
| `Docs/UltraNewsAdmin/CHANGELOG.md` | ULTRA OS News Admin — the team writes, schedules and publishes the posts of ULTRA OS News |
| `Docs/UltraCloudAdmin/CHANGELOG.md` | UltraCloud Admin — the team sees what ULTRA OS Cloud earns and costs, and keeps its plans and the storage hosters' prices |
| `Docs/UltraCleaner/CHANGELOG.md` | UltraCleaner |
| `Docs/UltraClaude/CHANGELOG.md` | UltraClaude — chat with Claude through the Claude Code CLI |
| `Docs/UltraClipboard/CHANGELOG.md` | UltraClipboard — the clipboard history |
| `Docs/UltraNotifications/CHANGELOG.md` | UltraNotifications — the notifications after their pop-up |
| `Docs/UltraSnip/CHANGELOG.md` | UltraSnip — screenshots and screen recordings |
| `Docs/FontFinder/CHANGELOG.md` | FontFinder — openly licensed fonts, tried and installed from the ULTRA OS font mirror |
| `Docs/UltraCharMap/CHANGELOG.md` | UltraCharMap — the character map: every character of any font, inserted into a text or copied |
| `Docs/QRreader/CHANGELOG.md` | QRreader — reads the QR code in a picture that is opened, dropped or pasted, and opens its link |
| `Docs/UltraToDo/CHANGELOG.md` | UltraToDo — the task list, with reminders and alarms |
| `Docs/UltraAlbum/CHANGELOG.md` | UltraAlbum — the phone's photos and videos, by day, month and year |
| `Docs/UOSSettings/CHANGELOG.md` | UOS-Settings — the ULTRA OS settings |
| `Docs/UOSLocalisation/CHANGELOG.md` | UOS-Localisation — the ULTRA OS translation editor |
| `Docs/UltraOffice/CHANGELOG.md` | UltraOffice — documents, spreadsheets and presentations |
| `Docs/UltraFiler/CHANGELOG.md` | UltraFiler |
| `Docs/UltraMail/CHANGELOG.md` | UltraMail |
| `Docs/UltraNetMonitor/CHANGELOG.md` | UltraNetMonitor |
| `Docs/UltraDBAdmin/CHANGELOG.md` | UltraDBAdmin — the database browser |
| `Docs/UltraPassword/CHANGELOG.md` | UltraPassword — the password vault |
| `Docs/UltraStore/CHANGELOG.md` | UltraStore — the app store |
| `Docs/UltraStoreAdmin/CHANGELOG.md` | UltraStoreAdmin — the store's admin backend |
| `Docs/UltraPaint/CHANGELOG.md` | UltraPaint |
| `Docs/UltraSocial/CHANGELOG.md` | UltraSocial |
| `Docs/UltraViewer/CHANGELOG.md` | UltraViewer |
| `Docs/UltraVideo/CHANGELOG.md` | UltraVideo — the video editor |
| `Docs/UltraWeb/CHANGELOG.md` | UltraWeb — the browser for WebAssembly apps |
| `Docs/UltraPress/CHANGELOG.md` | UltraPress — the website and shop builder that publishes WebAssembly |
| `Docs/UltraOSDistro/CHANGELOG.md` | ULTRA OS, the Linux distribution (`Distro/`): packages, session, installer image |

**The history of a single source file** is in [`FileHistory/`](FileHistory/README.md),
one page per file: `python3 scripts/file_history.py show <file>` prints what
moved in it without the changelog. A change adds a note with
`python3 scripts/file_history.py note <file>... -m "what changed"`, which writes
`FileHistory/pending/<branch>.md` - no number, no date: `changelog-fold.yml`
adds both on `main`, as for the changelogs. **Never write a `// Version:` or
`// Last Modified:` line into a file's head**, its comment or the string a
Python file starts with (CI refuses it, `file_history.py check`; `file_history.py take` moves one that is there): until
the end of 2026 the histories were such lines, and every two branches that
touched one file conflicted there.

Format: `#### YYYY-MM-DD *x.y.z*`. **You do not write that line at all, for
the framework or for an application**: drop your bullets in a new file in the
`changelog.d/` next to the product's changelog —
[`Docs/UltraCanvas/changelog.d/`](Docs/UltraCanvas/changelog.d/README.md) for
the framework, `Docs/<App>/changelog.d/` for an app — with no header and no
number, and CI assigns each product's number on `main` after the merge (see
*Pending entries* below). Do **not** hand-edit a version number anywhere else,
and never introduce a new literal copy of one:

- `cmake/UltraCanvasVersion.cmake` parses the first line of each file at
  configure time and sets one `<PREFIX>_VERSION` per row of the table above —
  `ULTRACANVAS_VERSION`, `EMAILCLEANER_VERSION`, `ULTRAFILER_VERSION` and the
  rest — plus `_DOT4` / `_COMMA4` variants for Windows resources and
  `<PREFIX>_VERSION_DATE`, the date on that same changelog line. An
  application that shows when its version shipped takes it from there: it is
  the release's date, so every build of one release agrees, which a build
  clock would not. Adding an
  application is one `_ultracanvas_declare_product()` line there plus its
  changelog file. It feeds every `project(VERSION …)` and the matching compile
  definitions. Several of those variables have no consumer yet; they are set
  anyway so that when an app needs to show its version it reads it from the
  changelog rather than growing a second copy of the number. Editing a
  changelog re-triggers the configure step, so existing build trees follow
  along.
- Code that displays a version reads those defines —
  `UltraCanvas::versionString` (`UltraCanvasUtils.cpp`, shown in the demo app's
  info window), `UltraCanvasTextEditor::version` (shown in Texter's splash) and
  `ULTRACLEANER_VERSION` (UltraCleaner's window title, header line and
  `--version`).
- **Every app shows its version in its main window title** — `"UltraMail "
  ULTRAMAIL_VERSION`, and `"<document> - UltraPaint " ULTRAPAINT_VERSION` where
  the title follows the open document — so a screenshot or bug report names the
  build. A new app passes its `<APP>_VERSION` as a compile definition from its
  CMake target and guards it with `#ifndef … #error` rather than a fallback
  string.
- An app versions itself: it does not move when the framework releases, and a
  change to it belongs in its own file, not in the framework's. A framework
  change an app needs still goes in `Docs/UltraCanvas/CHANGELOG.md` — including
  one a host application outside this repository asked for, which lands in
  `UltraCanvas/OS/<Platform>/` and `UltraCanvas/core/`, not in that host.
  Cross-reference such a change from the app's changelog when a release
  depends on it; never describe it in two files with two versions.
- The app changelogs were split out of the framework's on 2026-08-31.
  EmailCleaner's two entries were moved across verbatim (framework 0.3.87 and
  0.3.88 now point at them); every other app's earlier history was left where
  it was published, so `Docs/UltraCanvas/CHANGELOG.md` remains the record of
  what shipped in each framework release. Do not backfill it into the app
  files — that would put one change in two places under two numbers.
- **Button text never ends with an ellipsis.** A button that opens a dialog
  or a page says what it does - *Choose*, *Export .pub*, *Buy*, *Add
  release* - not *Choose…*. The trailing "…" belongs to a status line that
  says something is still running ("Fetching the catalog…") and to a
  shortened value ("0415eff860c9…"), never to a control's label.
- **Pending entries: every product's number is assigned on `main`, not by
  you.** Line 1 of a shared file was the most contended line in the
  repository, and two open pull requests collided there every time, in one of
  two ways. Either a branch picked the next number, `main` released past it
  while the branch waited for review, and it merged carrying a number *lower*
  than versions already released below it — the product's version then goes
  backwards. Or two branches wrote the same `#### <date> *x.y.z*` line, git
  merged both bullet lists under the one header with no conflict, and two
  releases shared a number while the version never incremented. Both happened
  repeatedly; the file still carries sixteen duplicated numbers from before
  any of this was checked, and on 2026-09-23 one branch was renumbered five
  times in a morning (0.9.23 → 0.9.27 → 0.9.28 → 0.9.29 → 0.9.31), each
  renumber throwing away a six-platform CI matrix, with 0.9.29 consumed and
  lost in the churn. The app changelogs went the same way once several
  branches touched one app: on 2026-10-21 one pull request (#924) was
  renumbered five times (UltraFiler 1.77.1 → 1.83.0 → 1.87.0, UltraPaint
  0.2.26 → 0.2.27), conflicting each time on line 1 of the changelog and of
  UltraFiler's `.rc` and `.manifest`.
  So the routine case no longer touches line 1: write
  `Docs/UltraCanvas/changelog.d/<change-name>.md` for a framework change and
  `Docs/<App>/changelog.d/<change-name>.md` for an app change (the directory
  next to the changelog in the table above; create it with your first entry),
  containing just the bullets. Two branches adding two files cannot collide,
  there is nothing to renumber when `main` moves, and
  `.github/workflows/changelog-fold.yml` folds whatever is pending into each
  product's `CHANGELOG.md` under that product's next version once it lands —
  `scripts/fold_changelog.py` does the same locally if you want to see it.
  It also tags its commit `v<version>` for the release: hours later, when the
  build has ended, GitHub may refuse to (403, see *Tag the version* in the
  workflow). So a tag without a release is a version whose build failed or is
  still going, or an old one: `release-prune.yml`
  (`scripts/prune_releases.py`) deletes every release but those of the newest
  five versions, the newest two `x.y.0` and the newest with macOS archives, and
  leaves the tags. A release
  whose files something downloads needs a tag that is not a bare
  `v<x>.<y>.<z>` (`translation-models-r1`), or it is deleted with them.
  The next version keeps each file's own habit: the component that changed
  between its two latest releases is bumped (UltraFiler 1.88.0 → 1.89.0,
  UltraPaint 0.2.28 → 0.2.29, Texter 1.69 → 1.70, the framework a patch).
  Name the file after the change, not the branch. Never put a `####` header in
  one: a number chosen on a branch is the collision this ends, and
  `scripts/check_changelog.py` refuses it.
  A release that must carry a *specific* number — a hand-cut hotfix — can
  still be written straight into the changelog as a top entry, and the same
  rules apply to it: unique, and above every version below it.
  Run `git fetch origin main` and then
  `python3 scripts/check_changelog.py --base origin/main` before pushing; CI
  runs it too. The check compares a top entry with line 1 of `main`'s copy of
  the file, so it is only as current as your `origin/main` - an unfetched one
  lets a stale number through. It also refuses a number more than ten past
  the release before it: open pull requests each hold one number, so a small
  gap is normal, but 0.9.120 over a `main` on 0.9.32 once passed the
  "strictly greater" rule and would have become the released version.
  GitHub's *Update branch* button cannot renumber a top entry: it merges
  `main` into the branch and, when `main` has meanwhile released the number
  the branch chose, folds the two entries under the one header (or leaves a
  conflict marker in line 1) — and the guard then fails on the very merge
  that was meant to fix it. When the check goes red after such a merge, fix
  it locally: merge `main`, split the shared header back into two entries,
  give the branch's entry the next free number, and push. A pending
  `changelog.d/` entry has none of this to do.
- **Do not add a version number to a compile definition that anything but its
  own consumers see.** `ULTRACANVAS_VERSION` was `PUBLIC` on the core library,
  so it sat on the compile command line of 621 of the build's 1136 objects
  although exactly two sources read it — and every changelog edit, in any pull
  request, rebuilt nearly the whole tree and invalidated every other branch's
  cache. It is attached to those two sources with
  `set_source_files_properties` now. A version a new consumer needs goes on
  that list, not into the target's interface.
- The packaging scripts (`package-linux.sh`, which writes the portable
  `UltraCanvas-Linux-<version>-<arch>.tar.gz`, `package-win.sh`,
  `package-macos.sh`) parse the same line for artefact file names.
- Only the Windows resource files still hold literals, because windres reads
  them from disk: `Apps/Texter/UltraTexter.{rc,manifest}` and
  `Apps/UltraFiler/UltraFiler.{rc,manifest}`. The fold runs `./set-version.sh`
  and commits them with the new line 1, so a branch with a `changelog.d/`
  entry leaves them alone. Run it yourself only after a hand-written top entry
  for either app (the hotfix case); a CMake configure on any platform warns
  when they are stale, and `scripts/check_changelog.py` (CI's `source-checks.yml`)
  fails the pull request - the warning alone let UltraFiler 1.72.4 ship with
  a 1.72.3 version resource. Nothing else may hold a literal — UltraFiler's compile
  definition did, and titled its window `UltraFiler 0.8.0` for thirteen
  releases while its changelog said 1.17.0.

## House rules for AI-generated changes

1. Match the style of the file you are editing; PascalCase everywhere.
2. **Before painting any UI, check whether the element already exists** — the
   catalogue is
   [`Docs/UltraCanvas/UltraCanvasUIElements.md`](Docs/UltraCanvas/UltraCanvasUIElements.md),
   and it covers `include/Plugins/` as well as `include/`: searching one
   directory is how a second progress bar got written while the gauge sat in
   the other. Writing `DrawText` / `FillRoundedRectangle` plus a private
   buffer, caret or `hovered` flag to make a control is a defect, not a
   shortcut. Run `python3 scripts/check_ui_reuse.py` before pushing; CI runs
   it too. Adding an element? Add its row to the catalogue in the same change
   — `python3 scripts/check_element_catalogue.py` fails without it.
   Wiring a callback on that element? It must not capture a `shared_ptr` to
   the element or to a container above it — capture it raw. Run
   `python3 scripts/check_callback_cycles.py`; CI runs that too.
   Handing a callback to a dialog, a timer, `PostToUIThread` or a window? It
   can run after its object is gone: it asks first
   (`here = weak_from_this()`), or the destructor takes it off. Run
   `python3 scripts/check_callback_lifetime.py`; CI runs that too.
   Building a label, a checkbox, a radio button or a switch? One string
   alone is its identifier, as on every element; its text goes second,
   `("InfoTitle", Tr("About"))` or `("", Tr("..."))`. Adding an element? Its
   one-string constructor takes the identifier too. Run
   `python3 scripts/check_label_identifiers.py`; CI runs that too.
   Writing a number into a file format or a protocol? Read it with
   `TryParseFloat` / `ParseFloatClassic` and write it with
   `FormatFloatClassic` - or `FormatFixedClassic` where the format counts
   decimal places rather than significant digits, which the drawing formats
   do - never `std::stof` / `atof` / `std::to_string(double)` /
   `snprintf("%g")`. Streaming it instead of formatting it to a string? Hold
   a `ClassicNumbers` over the stream for as long as you are writing, or a
   `ScopedPrecision` where the digit count matters too (both in
   `UltraCanvasTextUtils.h`; a stream you own outright is imbued where it is
   declared instead). A stream renders through the *C++ global* locale, which
   is a different switch from the C one and the one a host sets to honour the
   desktop's language, and `<<` of a plain `int` is grouped by it as well - a
   STEP entity id or an OBJ face index written as `1.000` breaks a file that
   carries no decimal number anywhere. Run
   `python3 scripts/check_locale_numbers.py`; CI runs that too, but it reads
   one file at a time and cannot see the locale of a stream a writer was
   handed, so `Tests/ModelLocaleDecimalTest.cpp` and
   `Tests/VectorLocaleTest.cpp` are what hold the writers to it: each writes
   one document in two locales and compares the bytes, and a new writer
   belongs in whichever of the two fits (`Tests/LocaleTestSupport.h` is the
   shared half). Naming a function? Not after a Win32 A/W macro (`CreateFile`,
   `LoadImage`, `SendMessage`), nor a Win32 object-like one (`near`, `far`,
   `interface`, `small`, `IN`, `ERROR`), nor after an X11 macro (`None`, `Success`,
   `Status`, `Bool`, `Above`), nor `YES` / `NO` / `nil`, nor `id` / `Class` /
   `BOOL` at file scope — run `python3 scripts/check_platform_names.py`; CI
   runs that too. Changing UltraIM's provider interface
   (`UltraIMPlugins.h`) or a type in `UltraIMTypes.h`? Bump
   `ULTRAIM_PLUGIN_HOST_ABI_VERSION` - the provider modules are called through
   that vtable and those structs, and the host loads only a module of its own
   version. Changing `UltraCanvasElementPlugins.h`? Bump
   `ULTRACANVAS_PLUGIN_HOST_ABI_VERSION` for a member appended to the host
   table, or the `ucN` of `ULTRACANVAS_FRAMEWORK_ABI_TAG` for a type that
   crosses to the plug-ins. Then run `python3 scripts/check_plugin_abi.py
   --update`; CI runs the check. Changing C++ the Windows build compiles
   (anything but an OS arm)? Run `python3 scripts/check_libcxx_syntax.py <dir
   or file>`: the Windows builds compile against libc++, which refuses what
   libstdc++ lets through (`std::to_string` of a file time's tick count,
   say), and the script type-checks the units under that path against libc++
   with the build's own flags - a module in seconds, the whole tree in twenty
   minutes. Reading HTML,
   CSS or an `&entity;`? Through the
   HTMLReader module (`HTML::Parser`, `HTML::StyleSheet`,
   `HTML::ExtractPlainText`, `HTML::DecodeEntities`), never a stripper or
   entity table of your own — run `python3 scripts/check_html_reuse.py`; CI
   runs that too. Posting a `system.notification` from an application? It
   also calls `UltraCanvas::RegisterNotificationActivator` at its start and
   gives the notification a `launch`, or a click on its Windows toast does
   nothing once the broker host has quit
   (`UltraCanvasNotificationActivation.h`); and it gets a row in
   `NOTIFICATION_ACTIVATORS` in `scripts/make_msix_layout.py`, which declares
   the activator in the MSIX package's manifest — run
   `python3 scripts/check_notification_activators.py`; CI runs that too. Writing text a person reads in a window? Through `Tr`
   (`UltraLocalisation/UltraLocalisation.h`: `Tr("Save")`, `TrC`, `TrN`, `TrNC`,
   `TrF`), never a bare literal in a label, a menu or a dialog — then run
   `python3 scripts/extract_ui_strings.py` so the English catalogues under
   `media/locale/en/` carry the key, and `python3
   scripts/check_locale_catalogues.py --base origin/main`; CI runs that too.
   **A text that lands brings its translations with it, in every language:**
   the check fails on a standard entry (`media/locale/en/Standard.json`) any
   language lacks, and - with `--base`, as CI runs it on a pull request - on
   a text the branch adds to any other set, an application's or a base set,
   that a language can show no translation for (a regional variant such as
   `pt-BR` counts its parent's; a text a set below translates counts too).
   Until 2026-12-15 only the standard set was held to this, and sixteen
   catalogues had grown about 1,350 texts that every language showed in
   English. **A text that moves into a shared set leaves stale entries
   behind:** when a second program comes to use a text an application had
   alone, the extractor lists it under the application's `@inherited` and
   every translation's entry for it becomes a key nobody reads - which the
   check fails on `main` even though neither pull request was wrong alone
   (2026-12-16: "Pinned", 30 catalogues). The finding names the case
   (`is now a text of the standard set`) and the two repairs: remove the
   entries, or - where the application means something else by the word -
   give its text an entry of its own (`TrC("applications", "Pinned")`) and
   rename the key in every language. **A key a catalogue holds twice is
   a finding too:** two branches that each add the same text to a catalogue
   that is not in sorted order merge, without a conflict, into a file with
   both lines; a JSON parser and the program keep the later one and say
   nothing, so the earlier is a translation nobody sees (2026-12-16:
   "Interlaced" and "RLE compression" in 29 standard catalogues, 9 of them
   with two different translations). `python3 scripts/locale_gaps.py dedupe`
   removes the earlier entry and prints the pairs that differed, and
   `scripts/merge_main.py` does the same after merging `main`. A pull request
   is failed for such a key; on `main`, where it can only come from two clean
   pull requests meeting, the Source checks run reports it as a note
   (`--duplicates note`) and `locale-dedupe.yml` removes the earlier entry in
   a commit of its own - so this case does not turn `main` red.
   `python3 scripts/locale_gaps.py list` says what is
   missing, `export <folder>` writes a work list per language, `check` and
   `merge` put the translations back; `scripts/translate_catalogue.py`
   drafts through UltraAI where a provider is configured, and where none is,
   hand each language's list to a translator who reads that language's
   catalogues first, then to a second reader - a short text with two
   meanings is where a first draft goes wrong (new catalogues are marked
   `machine draft … reviewed by -` like the rest). A word every
   application has is in `Standard.json` or a base set already (the
   proposal's appendices): an application's own catalogue holds only what
   is its own. The extractor never removes a standard text, so one the
   framework stops using stays, translated in every language:
   `python3 scripts/extract_ui_strings.py --unused` lists them - the left
   over ones to retire (remove the line from `en/Standard.json` and every
   translation's), apart from a text a source passes to `Tr` through a
   variable and the appendix's vocabulary, which stay. The demo app is no exception: its pages have gone through
   `Tr` since 0.9.516, `scripts/extract_ui_strings.py` builds its catalogue
   (`media/locale/en/UltraCanvasDemo.json`, translated in every language
   under `media/locale/`), and `check_locale_catalogues.py` fails a pull
   request whose demo page adds a text without rerunning the extractor -
   so a new demo page wraps its texts and reruns it like any application.
   What a demo page leaves bare is what no reader translates: element ids,
   code samples and parser input, proper names in sample data, and strings
   the code compares or looks up. **A catalogue under `media/locale/en/` that conflicts in a
   merge is never merged by hand:** whichever branch merges second merges
   the base and runs `python3 scripts/extract_ui_strings.py` - it rebuilds a
   conflicted catalogue from both sides git keeps (its `@bases` and other
   metadata), their merge base (a text one side retired stays retired) and
   the merged sources - then `git add`s it.
   `check_pr_overlap.py` reports such a file as *rebuilt*, not as a
   conflict. (A hand-merge, or the script before it learned this, can drop
   `@bases`, and the application then stops inheriting its base set without
   any check noticing.) The hand-curated base sets under `base/` are not
   generated: a conflict there is a real one. The translated catalogues
   (`media/locale/<language>/`) conflict in the same merge - two branches'
   keys sort next to each other in all thirty of them - and are not rebuilt
   from anything: `python3 scripts/merge_main.py` does the whole merge, the
   extractor for the English catalogue and then each translation key by key
   in the English catalogue's order (rule 4 of *Branch and pull-request
   rules*).
3. Check `Docs/UltraCanvas/<Component>*.md` (or `llms.txt`) before using a
   component; if you add or change public API, update the matching doc in
   the same change. Then run `python3 scripts/check_doc_examples.py <doc>`:
   it compiles the doc's C++ against the headers and reports each function,
   field or signature the headers don't have (Linux, clang++). All
   `*Examples.md` docs pass it. CI runs it over every doc under
   `Docs/UltraCanvas/` but the changelog, and over the module docs listed in
   `CHECKED_MODULE_DOCS` in the script (`Docs/Modules/` AudioFX, FileLoader,
   UltraCrypt, UltraIM, UltraLocalisation, UltraMessage, UltraNet, UltraRTC and
   UltraSite so far)
   (`--all --strict`, `doc-examples.yml`) whenever a doc or a public header
   changes, and fails on any finding a component doc has. A module doc
   joins that list once its examples compile, and is fixed, not baselined. The design documents (a Proposal,
   Plan or Investigation) describe APIs not written yet, so their findings
   are listed in `scripts/doc_examples_baseline.txt` until the API exists;
   a component doc must never be added there. Writing one of those APIs
   makes its entries stop being found, which fails the check until the file
   is rewritten in the same change: `--all --update-baseline`, or
   `--update-baseline <doc>...` for the docs changed, with the others'
   entries kept. Those are the only ways to write the file - each doc's
   entries end in a line that signs them, and a block edited by hand fails
   the check naming the doc to regenerate.
   Changing a header can therefore fail a doc you did not touch: fix that
   doc in the same change. A name a snippet takes from the application - a
   `window`, a callback the reader writes, a version macro - is declared in
   a `<!-- doc-check: ... -->` comment with its real type, never a framework
   API that does not exist.
   A header's usage example is checked only when it opts in: a
   `// doc-check: example` line above it (and `// doc-check: <declarations>`
   for the names it assumes) puts it in the same CI run, at the header's own
   lines. Mark an example worth keeping right; leave a sketch with `...` in
   it unmarked.
4. Keep platform-independent logic out of `OS/<Platform>/` and vice versa.
5. Do not introduce new third-party dependencies without updating
   `Docs/Dependencies.md`, `master_dependencies.yaml` and
   `THIRD_PARTY_LICENSES.md`.
6. Docs changes: regenerate the `## Contents` inventories
   (`python3 scripts/generate_doc_toc.py`) and, after editing a module
   README, its mirror (`python3 scripts/generate_llms_txt.py`). Do **not**
   commit `llms.txt` / `llms-full.txt`: `main` regenerates them after the
   merge, and CI refuses a pull request that changes them.
7. **A script under `scripts/` runs on Python 3.10**, the `python3` of the
   `ubuntu-22.04` runners that the workflows run it on, even when your own
   Python is newer. Use no syntax from 3.11 or later, such as a backslash or
   the f-string's own quote inside an f-string's `{...}`, or `except*`.
   Use no library added since 3.10, such as `tomllib` or `typing.Self`. On
   2026-12-03 one such f-string in `generate_wiki.py` stopped
   `llms-regenerate.yml` before it reached `llms.txt`. The source checks run
   `scripts/tests/test_scripts_compile.py` on 3.10, which catches the syntax
   but not a library call. Run a script you changed on 3.10 if you can
   (`uv run --no-project --python 3.10 python scripts/<script>.py`).

## Reporting back (AI sessions)

Finish every reply that reports work — the end of a task, a check-in, a
status update — with these three blocks, in this order, after the prose that
says what happened. They are headings, not prose: a reader scanning for "what
now" must find it without reading the report.

```markdown
## Delivery
...

## Next Task
...

## Other recommendations
...
```

1. **`## Delivery`** — where the code actually IS, every time any code was
   written. **Run `git status --short` and `git diff --shortstat <base>...HEAD`
   before writing it** and report what they print, not what you remember: the
   whole point is to catch the gap between what you believe you delivered and
   what the repository holds.

   Three facts, in this order of danger:

   - **Is anything still uncommitted?** This is the one that loses work.
     These sessions run in a container that is reclaimed when the session
     ends, and its clone goes with it: a file edited and not committed is not
     "pending", it is *gone*, and a reply that describes it as written reads
     as a delivery that never existed. **Never end a reply reporting finished
     work while an edit to a tracked file is uncommitted.** Commit it — or,
     if it is genuinely not ready, say in this block, in as many words, that
     it is uncommitted and will be lost. A clean `git status` is the normal
     end state; anything else is stated, never left for the reader to
     discover.
   - **How much, and is it pushed?** Files changed and `+added/-removed`
     lines from `git diff --shortstat`, then the branch name and short SHA —
     or plainly that the commits are local and unpushed. A commit that never
     left the container dies with it exactly as an uncommitted edit does.
   - **Is it a pull request?** The number and link, or the words **no pull
     request** — never silence. "Pushed" is not "in review": a branch nobody
     has opened a PR for reaches no reviewer and no `main`, and a reader told
     a change is "done and pushed" will reasonably assume otherwise. If a PR
     exists, say its state too (open / merged / CI red / waiting on review),
     because an open PR that is failing is not delivered either.

   **This one is checked, not remembered.** `.claude/settings.json` (committed,
   so every clone has it) runs `.claude/hooks/check-delivery.sh` on `Stop`: a
   turn that would end with an uncommitted tracked file or an unpushed commit
   is blocked once, with the offending paths and commits listed (a commit
   the default branch already has is never listed: after a squash merge the
   restarted branch carries `main`'s merge commit, which is delivered). Stopping
   again is allowed — the check refuses silence, not unfinished work — so
   commit and push, or write the block and say what you are leaving behind.
   The same script runs on `SessionStart` with `--brief`, which restates the
   rule and reports anything a previous session left behind.

   Write it even when the answer is unwelcome — *"3 commits, 20 files,
   +1130/−85, pushed to `claude/…`, **no pull request**"* and *"the parser
   change is written but **not committed**"* are exactly the lines that must
   not be left out. Omit the block only for a reply that changed no code at
   all (a question answered, a file read).
2. **`## Next Task`** — what happens next, and who does it. One or two lines:
   the next step you intend to take, the thing you are waiting on (a CI run, a
   review, a merge), or the decision you need from the user. When the work is
   finished and nothing follows, write `None — <what was delivered> is
   complete.` Never leave the block out because the answer is "nothing": an
   explicit "none" is the difference between finished and forgotten.
3. **`## Other recommendations`** — defects and smells found *outside* the
   change you were asked to make: a bug in another module, a stale document, a
   test asserting something untrue, a dependency that no longer resolves.
   One bullet each, naming the file or module, what is wrong, and why it was
   not fixed here. Write `None.` when a session turned up nothing.

**A question or an offer to the user lives inside these blocks, never in a
paragraph of its own after them.** The user reads the blocks as the list of
what is open; a suggestion repeated as a loose sentence under them reads as a
second, separate list. An offer to do something outside the task ("Should I
fix the Profile window's placement too?") is the bullet in `## Other
recommendations` that names that defect, ending in the question; a decision
the next step waits on is the `## Next Task` line. Nothing stands between the
last block and the closing line.

Two rules about the third block, because it is the one that goes wrong:

- **Finding something is not permission to fix it.** Out-of-scope repairs
  belong in this block, not in the diff — unless the user asks for them, or
  the change cannot work without them, in which case say so in the prose.
- **It is not a place to park work you were asked to do.** Anything inside the
  task's scope gets finished or explicitly reported as blocked; it does not
  become a recommendation.

### The closing line

The **last reply before the chat waits for the user** — every chat, whether
or not code was written in it — ends with one line, after the three blocks:

```
Code needs to be PRed (N lines)
```

`N` is how many lines this checkout differs from the default branch:
insertions plus deletions of the working tree against the merge base, plus
every line of an untracked, non-ignored file — committed, uncommitted and
untracked alike, because all of it still has to reach a pull request. Measure
it, do not recall it:

```
git fetch origin main
git diff --shortstat $(git merge-base origin/main HEAD)
git ls-files -z --others --exclude-standard | xargs -0 -r cat | wc -l
```

Write `(0 lines)` when nothing differs — a missing line and a zero are not the
same thing to a reader. When a pull request is already open for the branch,
keep the line and add ` — open as PR #<n>` after it, so "needs to be PRed"
is never read as "nobody has opened one" when someone has.

**This one is checked too.** The same `Stop` hook,
`.claude/hooks/check-delivery.sh`, measures `N` itself and reads the reply
being finished (`last_assistant_message`, or the transcript's last assistant
text on older Claude Code builds). A reply whose last non-blank line is not
`Code needs to be PRed (N lines)` with the measured `N` is blocked once, with
the line it found and the line it expected; surrounding backticks or bold and
the ` — open as PR #<n>` suffix are accepted. The `Stop` form does not
fetch `main`, so it measures against `origin/main` as the clone last saw it -
fetch before measuring and the two agree. (It does fetch the branch's own
copy once when the clone lacks it: a cloud clone is shallow and single-branch,
so a branch pushed with `-u` had no `origin/<branch>` and every commit on it
read as unpushed although the remote held them all.) The `SessionStart --brief` message
fetches the default branch first (a clone can arrive with an `origin/main`
older than the commit its branch was cut from, which counts all of main's
newer commits as this checkout's), then states the rule and the current `N`;
if the fetch fails it says the figure may be stale.

`Next Task` and `Other recommendations` describe the repository, not the
conversation. "Waiting for the test suite" belongs in `Next Task`; "the
Alembic reader drops transforms" belongs in `Other recommendations` whether or
not anyone asked about Alembic. `Delivery` is the exception: it describes
where the work sits right now, and it is the block a reader checks to find out
whether anything they were told about has actually reached anyone.

## Branch and pull-request rules (AI sessions)

Why these exist: in a long session the working branch's PR can be merged
mid-session (which deletes the branch on GitHub). A later `git push` then
silently *recreates* the branch — but a merged PR never receives new
commits, so everything pushed after the merge is stranded on an untracked
branch and never reaches `main`. This has happened; the rules below prevent
a repeat.

For assistants:

1. **Check the branch before every follow-up push.** Run
   `git ls-remote origin <branch>` first. If the branch is gone from the
   remote — or the push output says `* [new branch]` where an update to an
   existing branch was expected — the PR was merged (or closed) and the
   branch deleted. Do not just push and move on.
2. **Never stack new work onto merged history.** When the branch's PR is
   merged: `git fetch origin main`, rebase the still-unmerged commits onto
   `origin/main` (keep the same branch name), push with
   `--force-with-lease`, and tell the user a **new** PR is needed — a
   merged/closed PR cannot track new commits, and GitHub will not reopen it
   for a recreated branch.
3. **Confirm delivery after pushing, and say so unprompted.** Run

   ```
   python3 scripts/check_publication.py          # this branch
   python3 scripts/check_publication.py --all    # every branch on the remote
   ```

   It fetches `main` and the branch first (a stale `origin/main` otherwise
   makes already-merged commits look undelivered), lists the commits on the
   branch that are not in `main`, and exits 1 when there are any — or when the
   branch is gone from the remote, which usually means its PR was merged and
   the branch deleted (rule 2 applies). Then verify on GitHub that an *open* PR has this branch as
   its head and that its head is the commit just pushed, and report the PR
   number and head SHA.

   "Pushed" is not "delivered" — only a commit reachable from an open PR (or
   `main`) counts. If there is no open PR, **say so in the reply, without
   being asked**: name the branch, the number of commits, and that they are
   not in `main` and will not reach it until a PR is opened and merged. Do
   this at the end of every session that pushed, and whenever the user
   reports that a change "did not arrive" — that report is almost always
   this, and the first thing to check is whether `main` has the code at all
   (`git fetch origin main && git log origin/main --oneline -- <file>`), not
   the code itself.

   Not opening a PR unasked is the rule; leaving the user to *discover* that
   nothing was published is not. A session that ends with unpublished commits
   and no warning has produced nothing.
4. **Keep the base fresh.** Before the rebase in rule 2, always fetch —
   `main` usually moved while the session ran; resolve conflicts locally so
   the new PR is mergeable from the start.

   **Ask who else is in the files when a task starts, not when it ends:**

   ```
   python3 scripts/check_pr_overlap.py --paths <file or folder> ...
   ```

   lists the open pull requests - and the branches pushed to in the last
   three days that have none yet, which is what most work in progress is -
   that change those files or anything under those folders. Run it as soon as
   you know where a task will work, before the first edit; nothing of your own
   branch is compared, so it answers on an empty branch. When it names one,
   read what that work does (the pull request's description,
   `git diff origin/main...origin/<branch> -- <file>`). The same task or the
   same lines: stop and tell the user - build on that branch, wait for it, or
   split the work. Only the same file: carry on, and say in the reply that the
   branches meet there. `.claude/hooks/check-overlap.sh` asks for you the
   first time a session edits each file (a `PostToolUse` hook; once per file,
   three times per branch, never blocking) - but it only knows a file once
   you have changed it, and the folder you are about to work in is known
   sooner. Two sessions once built the same decompression limit and the same
   five fuzz targets, each for a day, and met at the second one's pull request
   (#1492); most of the second's work was put aside.

   **Check the other open pull requests before opening one, and before every
   push to one:**

   ```
   python3 scripts/check_pr_overlap.py                          # gh lists the open PRs
   python3 scripts/check_pr_overlap.py --branches <head> ...    # heads from the GitHub tools
   ```

   Without `gh`, list the open pull requests with
   `mcp__github__list_pull_requests` (state open) and pass their head branches.
   For each one the script simulates the order GitHub will see - that branch
   merged into `main` first, this one on top - and reports what would really
   conflict, a version two branches both put at the top of one application
   changelog (git can merge that with no conflict and ship two releases under
   one number), generated files to regenerate rather than merge, conflicts
   that are resolved *by rule* (below), and the files both touch that merge
   cleanly. Exit 1 means a real conflict or a version
   collision: agree the merge order with the other branch's author (say so in
   the PR description), or reshape the change - additive edits, a change's own
   text in a file of its own (the `changelog.d/` pattern), no reformatting of
   lines another branch is editing - before pushing. A conflict found here
   costs a minute; found on GitHub it costs a merge, a regenerate and the whole
   CI matrix, and on a busy day it is found again an hour later.

   **When `main` has overtaken the branch, take it in with the script, not by
   hand:**

   ```
   python3 scripts/merge_main.py                 # merge origin/main, resolve, leave it staged
   python3 scripts/merge_main.py -m "Merge main into the <purpose> branch, and take <what>"
   ```

   Most of what conflicts when a pull request is overtaken is two changes
   written into the same place, not two changes that disagree: both branches
   added keys that sort side by side in a translated catalogue. The script
   starts the merge (or goes on with one in progress) and resolves those by
   rule - a branch from before the file histories moved to `FileHistory/`: the
   `// Version:` lines it wrote become a pending note there, main's head is
   kept (its first run still uses the branch's own older copy of the script
   and lists those files as conflicts: run it a second time); the English
   catalogues rebuilt by `extract_ui_strings.py`, each
   translated one merged key by key in their order; main's copy of a
   generated file; the version in a `pyproject.toml` when the branch's is above
   main's. **Django migrations that both sides added to one application** (the
   UltraStore portal's `<app>/migrations/0003_*.py`) do not conflict in git at
   all - two files, two names - and Django then runs neither: the script puts
   this branch's after main's newest, with a new number, a new `dependencies`
   entry and every mention of the old name, and leaves main's alone, because a
   server may have run them. Where the merge was made without the script, or
   by one from before this rule, run it once more: it finds nothing to merge
   and renumbers. Do not write a merge migration for it. What is left is
   listed and exits 1: two changes to the same lines of code, which a person decides - then the script is run again
   and finishes what waited on them. It commits only with `-m` (rule 6: the
   subject is yours) and never pushes: build and run the checks first, as
   after any merge. `check_pr_overlap.py` reports these conflicts as *by
   rule*, not as conflicts - no merge order needs agreeing for them, only
   that whichever branch merges second runs the script. (#1519 was overtaken
   three times in eight hours - a catalogue in 31 languages, three Version
   lines, a Version line with one real conflict - each resolved by hand
   and each for another whole CI run.)

   **A block moved to another file takes what `main` added to it.** When one
   side moved a block of `CMakeLists.txt` into a file of its own (an
   `include(cmake/<Name>.cmake)` where the block was) and the other side added
   a line to the block where it was, git reports an ordinary conflict - the
   `include` against the whole block - and taking the moving side looks right,
   because the block is in the new file. The other side's new line is in
   neither: it is gone, and nothing fails at compile time, since a missing
   `set(ULTRACANVAS_HAS_...)` or `option(...)` only turns a feature off. So
   whichever branch merges second compares the block it drops with the moved
   file and carries the new lines over (`git diff <merge-base> origin/main --
   CMakeLists.txt` shows what `main` added). `scripts/check_merge_drops.py`
   checks it: every code line one side added to a build file (`CMakeLists.txt`,
   `*.cmake`) must be somewhere in the merge's build files - where it was, or
   in the file its block moved to - unless both sides put another value in the
   place of the same one and the merge keeps one of them, or both edited one
   line of a list and the merge has it with both edits. Two lines that each add
   something (`list(APPEND ...)`, a test, a library of a target) are both
   needed. `merge_main.py` runs it on the staged merge and
   does not commit one that leaves a line out; *Source checks* runs it on every
   merge commit a pull request carries (`--base FETCH_HEAD --head <the
   pull request's head>`). A line meant to go is named in the merge commit's
   message, `Dropped on purpose: <line> - <why>`. (#1504 moved the platform
   features into `cmake/UltraCanvasPlatformFeatures.cmake` while `main` added
   `ULTRACANVAS_HAS_NATIVE_USER_FONTS` for FontFinder; the plain resolution
   would have built every platform without the user-font install.)

5. **CI needs an open PR.** The Build and llms.txt workflows run on pull
   requests and on pushes to `main` — *not* on pushes to feature branches.
   A commit pushed to a `claude/**` branch with no open PR gets no 3-OS
   validation. Open the PR (draft counts) or dispatch the workflow manually
   against the branch when a change needs checking before review.

6. **Titles say what changed and why — never the branch name.** Session
   branches get random names (`claude/exciting-davinci-v0zksb`) that tell a
   reader of `git log` nothing. So:

   - **PR title**: `<Module or area>: <what changes, and why>`, in the same
     style as commit subjects — e.g. `check_changelog: refuse a version behind
     the base branch's, not only equal`. Never the branch name, a session
     nickname, `WIP`, `Update <file>`, `Fixes` or any other word that does
     not describe the change. When follow-up pushes change what the PR does,
     update the title (and description) to match.
   - **Merge commits you create** (bringing `main` into the branch): write the
     subject yourself with `git merge -m`, naming the branch's purpose and the
     reason for the merge — e.g. `Merge main into the UltraCalendar proposal
     branch, and take 0.9.28`. Never keep git's default
     `Merge branch 'main' into claude/<random-name>`.
   - **Commit subjects** follow the same rule: the reason for the change, not
     the tool, session or branch that produced it.

7. **Put the PR number at the front of the chat title.** As soon as you open
   a pull request, rename the session so its title starts with the number:
   `#<n> <current title>` — e.g. `#412 UltraMail: wrap long subjects in the
   list`. In a Claude Code Remote session call `set_session_title` (the
   Claude Code Remote MCP server, which builds name either
   `mcp__claude-code-remote__…` or `mcp__Claude_Code_Remote__…` — the same
   tool) right after `create_pull_request` returns;
   where no such tool exists, tell the user the number to add instead. One
   number per chat: when a later PR replaces a merged or closed one (rule 2),
   swap the old number for the new one rather than stacking them, and never
   rename to the bare number — keep the rest of the title so the chat list
   still says what the work is. `.claude/hooks/check-chat-title.sh` enforces
   this in Claude Code Remote sessions: on `PostToolUse` it records the PR a
   session opens and the number each `set_session_title` gives it, and on
   `Stop` it blocks once when the PR the session opened — or the one its
   closing line names with ` — open as PR #<n>`, which covers a PR opened
   from the Claude UI — is not the number the title was given.

8. **Label a platform-specific change `ci:distro` - and read the rows before
   "green".** A pull request builds Linux x86_64 and Windows x86_64;
   macOS is built only with the `ci:macos` label, which builds Apple silicon
   and Intel (a release builds Apple silicon in a run of its own), Linux
   arm64 only on `main` or with the `ci:distro` label, and Windows ARM only
   on a release dispatch or with `ci:distro` (*Building and testing*). Each
   row also has a label of its own that adds it alone (`ci:linux-arm64`,
   `ci:windows-arm64`, `ci:macos-arm64`, ...). Add `ci:distro` when you open the PR (or right after -
   adding it starts a run with those rows), and `ci:macos` as well when the
   change touches macOS, whenever the change:

   - touches a platform layer (`UltraCanvas/OS/<Platform>/`), the
     packaging, CI's build, or a bundled library; or
   - is code whose behaviour differs by platform even outside those
     directories - file names and paths (what Windows refuses, what macOS
     takes as one name), line endings, locale, byte order, `#ifdef _WIN32` /
     `__APPLE__` branches, ARM-specific intrinsics; or
   - the user asks for a "distro build".

   A change to the Android layer (`UltraCanvas/OS/Android/`) or to what
   MobilePC carries also gets `ci:emulator`: a pull request otherwise builds
   arm64 alone and runs no emulator (*Building and testing*).

   iOS is the other way round: leave `ci:ios` off unless the pull request
   changes iOS-only code or the user asks for an iOS build - a change to
   ChatCube is no reason (*Building and testing*).

   And when you report CI or merge "on green", count only the rows that
   built: a row the PR leaves out reports **success** in a few seconds with
   the notice *"... is built on main and on a pull request labelled
   ci:distro"* (or, for macOS, *"... is built in a run of its own for each
   release and on a pull request labelled ci:macos"*, and for its Intel row *"... is
   built only when asked for"*). Say which rows built
   and which were left out, and treat
   "Build result" (the commit status `build-result.yml` keeps) as the
   verdict of the Build run - it is green only when that run succeeded with
   jobs. "Build result" *pending* after the Build run has ended is late, not
   red: its job needs a runner of its own and waits behind every build leg
   of the account (`actions/workflows/build-result.yml/runs` shows it
   queued; on 2026-12-15 nineteen of them waited, the oldest for 35 minutes,
   and #1558's was still pending 20 minutes after its run had ended green).
   Do not re-run the Build or push to move it. Read the verdict it will
   write from the run itself - the newest Build run of the head commit that
   was not cancelled concluded `success`, and the rows the pull request
   builds ran for minutes - and say in the report that the status was still
   pending. *Pending* with "Attempt 2 of 6 got no machine - next try after
   18:30 UTC: build (macos-15, Release)" is a job GitHub dropped because it
   had no machine for it: no code ran, so there is nothing to fix, and it is
   repeated without you - the first drop at once, the later ones after 20,
   40, 60 and 120 minutes (`RERUN_WAITS` in `build-result.yml`;
   `scripts/rerun_dropped_builds.py` starts them when a Build run ends, or on
   an hourly timer). Only the build of a pull request's current head is
   repeated: a commit a push has replaced is left as it is - its re-run
   would cancel the new head's build (#1643, 2026-12-24) - so look at the
   head commit's run, not at the one before it. *Red* with "GitHub never
   started ... in 6 attempts" is
   the end of that: re-run the failed jobs by hand, or say that the row was
   not built. A release build is repeated the same way, without a status on
   its commit (GitHub sends no event for a run the changelog fold
   dispatched): the newest one that lost only such jobs, until its version or
   a newer one is out - see its attempts in the Actions list. So is the
   newest macOS run of a release, apart from the release builds.
   Before re-running a cancelled Build run, look for a newer run of the
   same commit still going (`actions/workflows/build.yml/runs?head_sha=`,
   and the pull request's checks): a re-run joins the branch's concurrency
   group and cancels it. (#1243 changed Windows and macOS file naming without the label: its
   Windows ARM and macOS Intel rows read green after three seconds and were
   first built on `main`.)

For maintainers:

9. **Merge with the PR title, not the branch name.** GitHub's default merge
   commit is `Merge pull request #N from <owner>/<branch>`, which puts the
   branch's random words into `main`'s history. In the repository's
   *Settings → General → Pull Requests*, set the merge-commit default message
   to **Pull request title** (or *Pull request title and description*), and
   squash merges to **Pull request title** as well. Until that is set, edit
   the commit message in the merge dialog before confirming.

10. **Do not merge a session's PR while the session may still push to it.**
    Merge after the session says it is done — or, if merging early, tell the
    session so it restarts from `main` and opens a fresh PR for the rest.

For assistants again (the number is the next free one, so that the numbers
above keep their meaning):

11. **One pull request per piece of work, opened when it is complete - not
    one per step.** A pull request starts a Build - Linux and Windows,
    and macOS with `ci:macos` - when it opens and again at every push to it,
    and such a push cancels the Build that was running; its merge starts `main`'s builds on
    top. The Builds are not charged for (the repository is public), but the
    account runs only so many jobs at once and few of them on macOS, so
    every Build makes the other pull requests wait. On 2026-12-25 one
    pull-request Build took 188 minutes of machines (Linux 68, Windows 76,
    macOS 44 - #1656); a session that delivered ChatCube on several devices
    as a pull request per step had started eight Builds from one branch
    (four green, three cancelled by its own next push, one red); and merging
    one of its two open pull requests put the other in conflict and built it
    a second time (#1656, #1658). So:
    - Work that comes in steps stays on one branch, each step a commit of
      its own. A step is verified where the session runs - built, its tests
      run, its checks from `scripts/` run - not by GitHub.
    - Push after each step with no pull request open. The work is safe on
      GitHub, and a push to a branch without a pull request starts nothing
      (rule 5).
    - Open the pull request when the whole piece is done, and do first what
      would otherwise cost a second Build: merge `main` in (rule 4), run
      the checks CI runs, and compile what changed as another platform's
      compiler sees it (`scripts/check_libcxx_syntax.py`; a block that one
      platform leaves out - `#if !defined(_WIN32)` - is read with that
      platform's eyes too: #1656's first Build was red for a test outside
      such a block).
    - A red Build is fixed in one push: read every failed row before the
      first fix goes up.
    - Push to an open pull request only what it needs to become green or
      mergeable, and merge `main` into it only when GitHub says it
      conflicts.
    - One open pull request per set of files: merge it before the next one
      that touches them opens.

    An earlier pull request is right when something has to be live first -
    a relay or server change the applications then need - or when somebody
    waits for that part.

# Blood Browser: Port It, Embed It, or Fork It?

**Date:** 2027-01-02
**Status:** Investigation, no code changes. The source was read at commit
`f6350bf` (2027-01-02). The measurements are of the published Linux program,
version 0.1.14, run without network access. Nothing was built from source.
**Scope:** whether [Blood Browser](https://github.com/context-dot-dev/blood-browser)
can become part of UltraCanvas or UltraWeb, and whether its code belongs in
this repository.

---

## 1. Answer

- **Do not copy the code into this repository, and do not fork it.** It is not
  C or C++. It is about 350,000 lines of *Blood*, a pre-alpha language whose
  authors promise no backward compatibility before 1.0. Our build could not
  compile it, and we could not maintain it.
- **Do not port it.** Translating it to C++ means rewriting a browser engine.
  UltraWeb's own plan ([`UltraWebProposal.md`](../UltraWeb/UltraWebProposal.md),
  Phases 3-5) needs far less, and it ends in UltraCanvas elements, which this
  engine does not produce.
- **Do not ship it as UltraWeb's engine now.** It is a headless browser for
  scraping and automation. It has no Windows server mode, sandbox, audio,
  video or input-method support, and animation ran at 16 frames a second on
  our test page (§4).
- **It could become an optional "open in full engine" tab** (§8 of the
  proposal): a separate, pinned program that UltraWeb starts and drives. That
  needs no fork either. §5 has the design, §6 the conditions for a second look.
- **Its design is worth learning from.** It supports two choices in our plan
  and shows one mistake to avoid (§7).

## 2. What it is

| | |
|---|---|
| Purpose | Headless browser for scraping, automation and AI agents |
| Engine | Written from scratch: HTML, CSS, layout, painting, fonts, JavaScript, WebGL, TLS. No Chromium |
| Language | [Blood](https://github.com/anomalyco/blood) 0.0.21 |
| Size | 354,000 lines without tests, of which about 72,000 are generated code and data tables; one 28.6 MB program |
| Licence | MIT. Parts carry other terms: Unicode, OFL, W3C, BSD, and MPL 2.0 for one file (`pkg/net/suffixes.blood`) |
| Age | Public history starts 2026-12-25; 861 commits in the nine days since |
| Support | "Only the latest release gets fixes" (`SECURITY.md`) |
| Building | About 20 GB of memory and 5 to 20 minutes (`install.sh`) |

**Conformance, as its authors report it:** 99.4% of test262 (JavaScript), 71%
of the web-platform-tests harness files it runs and 67% of their reference
renderings. Common Playwright and Puppeteer scripts run unmodified.

**Platforms:**

| | Blood Browser | What UltraWeb could use |
|---|---|---|
| Linux x86-64, arm64 | Full; x86-64 needs AVX2, arm64 needs Armv8.2 | Everything |
| macOS, Apple silicon | Full | Everything |
| macOS, Intel | No release | Nothing |
| Windows x86-64 | Experimental, one-shot commands only | No interactive page |
| Windows ARM, Android, iOS, browser | No release | Nothing |

## 3. Why not in our repository

| Way in | What it would take | Verdict |
|---|---|---|
| Vendor under `third_party/` | The Blood compiler on every CI machine, 20 GB builds, and no build for most of our platforms | No |
| Our own fork | The same, plus merging about a hundred commits a day or missing the security fixes | No |
| Port to C++ | A rewrite of 282,000 hand-written lines, a derived work that must carry the MIT notice | No |
| Link it as a library | Blood can build shared libraries with a C header (not static ones on Windows). The engine has no C interface, so we would write and keep one in Blood. It would also put unaudited page code inside our process | Not now |
| Separate pinned program | Download one release by version and SHA-256, as the build already does for wasmtime, and talk to it over a local connection | The only practical way |

MIT permits all five, so the licence does not decide this. If UltraWeb ever
depends on a release, keep a copy of that release and its source in case the
project disappears. That copy is an archive, in a repository of its own.

## 4. Measurements

4-core x86-64 cloud container, default settings. Chromium is the headless build that comes with
Playwright, on the same machine.

### 4.1 React

The React 19.3 table of our [feasibility study](../UltraWeb/Feasibility/README.md):
the same application and the same checks, median of 3, milliseconds of script
time. Blood Browser and Chromium use their own DOM; QuickJS-ng uses the
study's JavaScript DOM.

| Operation | Chromium | Blood Browser | QuickJS-ng native |
|---|---:|---:|---:|
| Create 1,000 rows | 12.7 | 153 | 538 |
| Update every 10th | 4.5 | 13.2 | 30.3 |
| Select | 1.2 | 5.5 | 11.2 |
| Swap | 8.7 | 71.5 | 76.1 |
| Remove | 0.9 | 5.6 | 10.9 |
| Create 10,000 rows | 364 | **fails** | 15,700 |

- With layout forced after each step, Blood Browser takes 162 ms to create
  1,000 rows and Chromium takes 53 ms.
- Creating 10,000 rows ends in "Script execution timed out". Release 0.1.14
  stops a script after 5 seconds. The `--settle-ms` switch that its
  documentation names for this is not in that release.
- Part of QuickJS-ng's time is its JavaScript DOM (57% of creating rows in the
  study), so the engines are closer than the table looks.

### 4.2 As an interactive page

A page with 400 cards at 1280 x 800, driven over the DevTools protocol, with
JPEG frames sent back - the way UltraWeb would embed it. Median milliseconds
from input to the next frame:

| | Chromium | Blood Browser |
|---|---:|---:|
| Typing a character | 19 | 36 |
| Mouse wheel | 18 | 32 |
| Hover that changes a card | 20 | 93 |
| Animation, frames a second | 60 | **16** |

Its frame stream also never goes above about 30 frames a second
(`CAST_GAP`, `pkg/app/cdp_screencast.blood`).

### 4.3 Rendering

One page with flexbox, grid, `position`, `clamp()`, gradients, shadows and form
controls, filled in by JavaScript, looked the same as in Chromium: 0.43% of the
pixels differed noticeably. It is one page, not a conformance result.

### 4.4 Who does the networking

With its network removed, the program loaded an `https://` page, a style sheet,
a module script and a `fetch` POST, all answered by the client through the
protocol's request interception. So **UltraNet could do all of its networking**:
our TLS, our cookie rules and our mixed-content rules, and none of its
unaudited TLS. It also runs over a pipe, with no network interface and no open
port. WebSockets were not tested.

### 4.5 What a desktop browser needs and it lacks

- **Sandbox.** Page processes are no security boundary, by its own account, and
  there has been no audit.
- **Audio and video**, and WebRTC.
- **Input methods.** It takes finished text, but refuses composition
  (`Input.imeSetComposition`), so Chinese, Japanese and Korean text does not
  show while it is being typed.
- **The system clipboard.** Its clipboard is private to each page.
- **Long-lived pages.** Removed DOM nodes are not freed until the page closes,
  so an application that stays open runs into the memory limit.

## 5. If UltraWeb uses it: a full-engine tab

```
UltraWeb tab ── EngineView element ── DevTools protocol over a pipe
                                            │
             blood-browser (separate process, no network of its own)
                    │ every request held      │ frames, title, address
                    ▼                         ▼
             UltraNet (TLS, cookies)     drawn into the element
```

- **Optional and downloaded on request**, pinned by version and SHA-256, never
  updated by itself. The package does not grow.
- **All requests go through UltraNet** (§4.4). On Linux the process can start
  with no network access at all.
- **Behind an interface of our own**, as WasmHost hides wasmtime, so that
  WebView2, WKWebView or WebKitGTK can stand behind the same tab. On Windows
  only such an engine could today.
- **The page stays a picture:** no UltraCanvas elements, no theme, and
  accessibility only if its tree is carried over.

The system web views of §8 remain the better fallback for users now: full
compatibility, media, input methods, and security updates from the system.

## 6. When to look again

All of these, for the tab in §5:

1. The DevTools server runs on Windows x86-64.
2. Pages run in a real sandbox.
3. Composition input exists, and animation reaches 30 frames a second on a page
   like §4.2's.
4. Blood has a stable release, or Blood Browser supports releases for longer
   than until the next one.

## 7. What to take from it now

Ideas, not code. A translated file would be a derived work, and would need its
MIT notice in `THIRD_PARTY_LICENSES.md`.

- **The DOM belongs in native code** (§7.4 of the proposal). React creates 1,000
  rows in 153 ms here against 538 ms with a JavaScript DOM.
- **Inline caches pay** (§7.5). Its JavaScript engine is mostly an interpreter
  with hidden classes and inline caches, the change our proposal considers for
  QuickJS.
- **Compute style and layout only when something reads them.** Each result is
  kept with the document version it was made for; a geometry query costs
  nothing when nothing changed. This is the `FlushLayout()` Phase 4 needs.
- **Restyle only what a changed sheet matches**, by editing the rule index in
  place (`pkg/css/splice.blood`).
- **Avoid its node arena that never frees.** Reuse the slots of removed nodes.
- **Measure with web-platform-tests.** Its runner compares pinned selections
  between versions, which Phases 3 and 4 need too.

## 8. Sources

- Blood Browser at `f6350bf`: `README.md`, `SECURITY.md`, `THIRD-PARTY.md`,
  `docs/ARCHITECTURE.md`, `CDP.md`, `CONFORMANCE.md`, `SUPPORT.md`, `WINDOWS.md`
- Blood at `v0.0.21`: `README.md`, `.github/SECURITY.md`, `docs/guide/ffi.md`,
  `docs/targets.md`
- The program measured: npm package `@context-dot-dev/blood-browser-linux-x64`
  0.1.14, checked against the registry's SHA-512

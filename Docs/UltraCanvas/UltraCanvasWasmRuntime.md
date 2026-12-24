# UltraCanvas Runtime for Browsers

**Status:** Prototype, working in Chromium. Firefox not yet tried.
**Last Modified:** 2026-12-16
**Author:** UltraCanvas Framework / ULTRA OS
**Reads with:** [`UltraCanvasWebAssembly.md`](UltraCanvasWebAssembly.md)
(UltraCanvas as an Emscripten page, the platform this builds on),
[`UltraCanvas/OS/WASM/README.md`](../../UltraCanvas/OS/WASM/README.md) (the
sysroot and the flags), [`Docs/UltraWeb/UltraWebInTheBrowser.md`](../UltraWeb/UltraWebInTheBrowser.md)
(the small UltraWeb app interface in the browser).

An UltraCanvas application for the browser is normally one Emscripten
page with the whole framework linked in: cairo, pango, glib, the fonts and
UltraCanvas, several megabytes for every app on every site. The UltraCanvas
runtime splits that in two:

- **The runtime** is UltraCanvas, linked once into an Emscripten *main
  module* that exports the whole C++ API. A browser extension installs it
  once; a site can also serve it itself.
- **An app** is a *side module*: the app's own code only, compiled against
  the UltraCanvas headers with the ordinary C++ API - `CreateWindow`,
  `UltraCanvasButton`, its own `UltraCanvasUIElement` subclasses - and its
  ordinary `main()`. The runtime loads it with `dlopen` and calls that
  `main()`.

## Contents

- [What an app looks like](#what-an-app-looks-like)
- [Building](#building)
- [Trying it](#trying-it)
  - [The applications on it](#the-applications-on-it)
- [How it works](#how-it-works)
  - [The main module](#the-main-module)
  - [The extension](#the-extension)
  - [The loader](#the-loader)
- [What a visitor downloads](#what-a-visitor-downloads)
- [Tests](#tests)
- [Limits of the prototype](#limits-of-the-prototype)
- [What would make it a product](#what-would-make-it-a-product)

## What an app looks like

Any UltraCanvas `main()`, unchanged:

```cpp
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasWindow.h"

using namespace UltraCanvas;

int main(int, char* argv[]) {
    static UltraCanvasApplication app;   // static: Run() never returns in a browser
    if (!app.Initialize(argv[0])) return 1;
    WindowConfig config;
    config.title = "Hello";
    auto window = CreateWindow(config);
    auto button = CreateButton("Count", 20, 90, 200, 40, "Count");
    button->SetOnClick([]() { /* ... */ });
    window->AddChild(button);
    window->Show();
    app.Run();
    return 0;
}
```

The sample, [`UltraCanvas/OS/WASM/runtime/examples/hello-app.cpp`](../../UltraCanvas/OS/WASM/runtime/examples/hello-app.cpp),
adds a checkbox and an element of its own - a subclass of
`UltraCanvasUIElement` that draws itself and takes clicks - so a factory,
`shared_ptr`, `std::function` callbacks and virtual overrides all cross
from the app into the runtime and back.

## Building

The runtime comes in two builds, and needs a position-independent wasm
sysroot for either: Emscripten's dynamic linking requires every object in
the main module to be compiled with `-fPIC`, cairo and pango included.

| | Sysroot | What it has | Where it runs |
|---|---|---|---|
| **Single-threaded** (`ULTRACANVAS_WASM_THREADS=OFF`) | `WASM_THREADS=0 WASM_PIC=1` | no libvips: UltraPaint without its filters, Curves, Colour to Alpha and bitmap types | any host |
| **Threaded** (`ULTRACANVAS_WASM_THREADS=ON`) | `WASM_THREADS=1 WASM_PIC=1` | libvips: UltraPaint whole, but for 3D models | a cross-origin-isolated page (below) |

The single-threaded one:

```bash
source /path/to/emsdk/emsdk_env.sh
WASM_THREADS=0 WASM_PIC=1 UltraCanvas/OS/WASM/build-wasm-sysroot.sh /path/to/wasm-sysroot-pic
export PKG_CONFIG_PATH=/path/to/wasm-sysroot-pic/lib/pkgconfig:/path/to/wasm-sysroot-pic/share/pkgconfig
export PKG_CONFIG_LIBDIR=$PKG_CONFIG_PATH
emcmake cmake -S UltraCanvas/OS/WASM/runtime -B build-ucr -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ucr
```

From the repository root it is the same with `-DULTRACANVAS_WASM_THREADS=OFF
-DULTRACANVAS_WASM_DYNAMIC=ON`, which compiles the whole build `-fPIC` and
adds `UltraCanvas/OS/WASM/runtime`.

The threaded one is the same with `WASM_THREADS=1` for the sysroot and
`-DULTRACANVAS_WASM_THREADS=ON` (the root's default) for the build. Its
apps are linked `-pthread` too (`ultracanvas_wasm_app` does that), and it
runs only in a page that is cross-origin isolated: the site sends
`Cross-Origin-Opener-Policy: same-origin` and
`Cross-Origin-Embedder-Policy: require-corp` with every page, as for any
threaded Emscripten page. `python3 -m http.server` does not;
[`UltraCanvas/OS/WASM/demo/serve.py`](../../UltraCanvas/OS/WASM/demo/serve.py)
does. The UltraStore web store is built on the
single-threaded runtime alone: its pages go to hosts that send no such
headers.

An app of your own is one CMake call, from
[`cmake/UltraCanvasWasmApp.cmake`](../../cmake/UltraCanvasWasmApp.cmake):

```cmake
include(cmake/UltraCanvasWasmApp.cmake)
ultracanvas_wasm_app(my-app main.cpp MyWindow.cpp)   # -> my-app.wasm
```

It compiles the sources with the library's include directories, definitions
and options, and links them as a side module (`-sSIDE_MODULE=1`), not with
the library. Two more arguments cover a real application:

```cmake
ultracanvas_wasm_app(my-app main.cpp MyWindow.cpp
    USES  UltraCanvasVectorPlugin                     # compiled as if linked with it
    FILES media/icons@/share/media/icons              # the app's file package
          media/appicon/MyApp.png@/share/media/appicon/MyApp.png)
```

- `USES` names libraries the runtime carries besides the core (the Vector
  plugin): the app is compiled with their headers and definitions
  (`ULTRACANVAS_HAS_VECTOR_PLUGIN`), as linking them would on the desktop,
  and their code is the runtime's.
- `FILES` lists what the app reads from the virtual file system, each as
  `<path under the repository>@<where it goes>`. Emscripten's
  `file_packager` packs them into `my-app.files.data` and its list,
  `my-app.files.json`; the loader's `data-files="my-app.files"` writes them
  in before the app starts. `GetResourcesDir()` is `/share/` in a browser.

## Trying it

The build directory holds:

| Path | What it is |
|---|---|
| `ultracanvas-extension/` | the extension: in Chrome, *Extensions → Developer mode → Load unpacked*; in Firefox, *about:debugging → Load Temporary Add-on* (pick `manifest.json`) |
| `site/` | a sample site: `index.html` (runtime from the extension, else from `site/runtime/`), `extension-only.html` (needs the extension), the loader and `hello-app.wasm`; and two applications, `UltraPaint.html` and `ArtCreator.html`, each with its `.wasm` and its file package (`UCR_APPS`, below) |

Serve `site/` with any static server (`python3 -m http.server -d build-ucr/site 8080`;
for the threaded runtime `python3 UltraCanvas/OS/WASM/demo/serve.py`, run
in `site/`) and open `http://localhost:8080/`, `http://localhost:8080/UltraPaint.html`
or `http://localhost:8080/ArtCreator.html`.

### The applications on it

`UCR_APPS` (on by default, and only where the build has the Vector plugin)
builds UltraPaint and ArtCreator on the runtime: the same sources as their
pages and their desktop builds, as side modules (`UltraPaint-app`,
`ArtCreator-app`), each with the icons and its app icon as its file package
and a page from
[`site/app.html.in`](../../UltraCanvas/OS/WASM/runtime/site/app.html.in) with
the window at its top left. On the threaded runtime UltraPaint has
libvips: its filters, Curves, Colour to Alpha, Export with Options and the
bitmap types (Save as proposes `untitled.png`). It has not the import of 3D
models: the Models plugin is not in the runtime. On the single-threaded
runtime there is no libvips, so those say they need it, and of the bitmap
types UltraPaint saves only its own layered `.ucd` (Save as proposes
`untitled.ucd`). Drawing works on both, and Open and Save through the
browser's file picker and downloads: UltraPaint saves and opens again what
it saves, ArtCreator saves `.xar`, `.svg`, `.dxf`, `.emf` and `.wmf` and
opens `.xar` and `.svg` (the XAR plugin, zlib alone, is in every browser
build).

## How it works

```
 page (the site's origin)
 ├── ultracanvas-loader.js        the site's: finds the runtime, fetches the app
 ├── ultracanvas-runtime.js/.wasm  UltraCanvas + cairo + pango + glib, MAIN_MODULE
 │     └── dlopen("/app/app.wasm") the app, a SIDE_MODULE, linked against it
 │           └── main()            the app's own, as on the desktop
 └── <canvas>                      what UltraCanvas draws, as on any Emscripten page
```

### The main module

[`UltraCanvas/OS/WASM/runtime/UltraCanvasWasmRuntime.cpp`](../../UltraCanvas/OS/WASM/runtime/UltraCanvasWasmRuntime.cpp)
is a `main()` that only tells the page it is ready, and
`uc_runtime_start_app(path)`, which `dlopen`s the app, finds its `main()`
(`__main_argc_argv` in WebAssembly) and calls it. The app's `Run()` starts
the browser's main loop, so the call ends in Emscripten's `unwind`, which the
loader expects.

The link (`-sMAIN_MODULE=1`) takes the UltraCanvas archive whole, since an
app may use any of it, and exports every symbol, the C and C++ standard
libraries' included. The Vector plugin goes in whole too, where the build
has it: the drawing formats for an app that registers them, and the reader
of SVG icons in a build without libvips. The C++ exception personality routine is exported by
name: nothing in the main module refers to it, and without it an app that
catches an exception fails to load.

What crosses the module boundary, as checked: with UltraCanvas, the
sample app's factory calls and `shared_ptr`s, `std::function` callbacks
called by the runtime, an `UltraCanvasUIElement` subclass whose `Render`
and `OnEvent` overrides the runtime calls, and a C++ exception thrown in
the runtime's C++ library and caught in the app; on a small library first,
also `dynamic_cast` of a runtime object in the app.

One link detail: glib defines `g_strcmp0`, which pango uses, in its test
utilities, and they refer to `g_io_channel_unix_new`, which glib's browser
build lacks. An ordinary link never notices; a main module exports what it
links, so the runtime defines that one function as a stub that stops with a
message if it is ever called. libvips, in the threaded runtime, brings gio
objects that refer to more of the same (`g_app_info_*_impl`,
`g_unix_fd_message_*`, `g_unix_input_stream_new`), stubbed the same way.

The threaded runtime is linked with `-sCROSS_ORIGIN=1`: its workers start
from a blob that imports the runtime's script, since a page may not start a
worker from the extension's address. Emscripten's link calls dynamic linking
with threads experimental; the end-to-end test runs both, from the site and
from the extension.

### The extension

[`UltraCanvas/OS/WASM/runtime/extension/`](../../UltraCanvas/OS/WASM/runtime/extension/):
a Manifest V3 extension that carries the runtime as web-accessible files and
one content script, which puts the runtime's address, version and kind on
`<html data-ultracanvas-runtime data-ultracanvas-runtime-version
data-ultracanvas-runtime-threads>` (`1` for the threaded runtime) before
the page's scripts run. The extension never fetches or runs a site's code:
the page loads the runtime from the extension's address and starts its app
itself, which keeps the extension within the stores' rule against remotely
hosted code.

### The loader

[`UltraCanvas/OS/WASM/runtime/site/ultracanvas-loader.js`](../../UltraCanvas/OS/WASM/runtime/site/ultracanvas-loader.js):

```html
<script src="ultracanvas-loader.js" data-app="my-app.wasm" data-runtime="runtime/"
        data-runtime-version="0.9.523"></script>
```

It takes the extension's runtime when it is there - and, with
`data-runtime-version`, only when it is the version the app was built
against - and the site's `data-runtime` copy otherwise. An app built for
the threaded runtime carries `data-runtime-threads="1"` (the build writes
it into the pages): the loader takes an extension's runtime only when it is
of the same kind, and on a page that is not cross-origin isolated it stops
with a line naming the two headers the site must send. It fetches the app
while the runtime starts, writes it into the virtual file system and calls
`uc_runtime_start_app`. With `data-files="my-app.files"` it fetches the
app's file package too, `my-app.files.json` and `my-app.files.data`, and
writes each file the list names where it says before the app starts. `<html>` then carries
`data-ultracanvas-runtime-source` (`extension` or `site`) and
`data-ultracanvas-state` (`running` or `failed`).

## What a visitor downloads

Measured by the end-to-end test and `gzip -9` (Release, single-threaded,
every bundled font), for the sample app:

| | Once per browser | Each app, each site |
|---|---|---|
| **The runtime with the extension** | 9.9 MB, installed with the extension: `.wasm` 7.6 MB, fonts in `.data` 2.2 MB, `.js` 0.13 MB (31.6 MB unpacked) | **8.5 KB**: the app (27 KB unpacked), plus the 4 KB loader |
| The runtime from the site, no extension | - | 9.9 MB on the first visit to each site, and the app |
| The same app as one ordinary Emscripten page | - | 4.0 MB: `.wasm` 1.8 MB, `.data` 2.2 MB |

The runtime is about two and a half ordinary pages, so the extension pays
for itself from the third UltraCanvas app or site a visitor opens; after
that each app costs its own code only.

For the two applications on it (`gzip -9`; the pages from the WebAssembly
workflow's baseline variant, the runtime and the side modules from a local
build of the dynamic one, 2026-12-14):

| | UltraPaint | ArtCreator | Both |
|---|---|---|---|
| As pages of their own (`UltraPaint.html`, `ArtCreator.html`) | 11.5 MB | 10.1 MB | 21.6 MB |
| On the runtime, with the extension | **0.80 MB**: `.wasm` 0.26 MB, file package 0.54 MB | **0.90 MB**: `.wasm` 0.37 MB, file package 0.53 MB | **1.7 MB** |
| On the runtime, from the site | 10.7 MB, the runtime's 9.9 MB included | 10.8 MB | 11.6 MB |

The runtime with the Vector plugin in it is 9.9 MB (`.wasm` 9.56 MB, 0.38 MB
more than without the plugin). The comparison is not like for like: a page
is the threaded build with libvips (UltraPaint's filters and bitmap formats)
and every bundled font, the runtime single-threaded with two fonts cut to
Latin, Greek and Cyrillic.

The threaded runtime (`gzip -9`, a local build of 2026-12-16, fonts
`subset`) is 12.0 MB: `.wasm` 11.7 MB, `.js` 0.14 MB, `.data` 0.19 MB. The
single-threaded one built alongside is 10.5 MB (`.wasm` 10.1 MB, the XAR
plugin now in it). On the threaded runtime UltraPaint's `.wasm` is 0.30 MB
and ArtCreator's 0.41 MB, their file packages as above.

The runtime is larger than one page because it keeps and exports
everything: the whole UltraCanvas archive, and with `-sMAIN_MODULE=1` every
symbol of cairo, pango, glib, harfbuzz and the C and C++ libraries too.
Exporting only the UltraCanvas API and what apps need of the standard
library (`-sMAIN_MODULE=2` with a list) is the first thing to measure next.

## Tests

`UltraCanvas/OS/WASM/runtime/test/runtime-test.mjs`, in Chromium through
Playwright:

```bash
node UltraCanvas/OS/WASM/runtime/test/runtime-test.mjs build-ucr
```

- the sample site without the extension: the runtime comes from the site,
  and the app's button, checkbox and own element answer real clicks;
- the extension-only page without the extension: it asks for it;
- both pages with the extension: the runtime comes from it, the app answers
  clicks, and the site sends no runtime;
- `UltraPaint.html` and `ArtCreator.html`, where the site has them: each
  app and its file package load on the runtime, and its window presents a
  frame with a clean console. The test lists what each page sent of its
  own. In UltraPaint it draws a stroke and saves: Save as proposes
  `untitled.png` on the threaded runtime, the PNG settings with their
  preview open centred on the page, and after Enter the download is a PNG
  libvips wrote; `untitled.ucd`, without settings, on the single-threaded
  one;
- on the threaded runtime, the sample page served without the isolation
  headers: the loader names the headers the site must send.

The test serves the threaded build's pages with
`Cross-Origin-Opener-Policy` and `Cross-Origin-Embedder-Policy`, as a site
must, and finds which build it has from `site/index.html`.

Branded Google Chrome no longer loads unpacked extensions from the command
line (Chrome 137), so the test runs Playwright's Chromium.

The `wasm-build.yml` workflow runs it in its `dynamic` variant (the
single-threaded runtime) and its `dynamic-threads` variant (the threaded
one), each on the folder it uploads first as the run's
`ultracanvas-runtime-<variant>` artifact: `site/` (the loader, the two pages, `hello-app.wasm`, the two
applications and the runtime under `runtime/`) and `ultracanvas-extension/`, with a
`README.txt`. Unzip it, serve `site/` with any static host
(`python3 -m http.server --bind 127.0.0.1 8080`; the threaded artifact
carries `serve.py`, which sends the two headers) and the sample app runs;
load `ultracanvas-extension/` unpacked for the extension's side. The
test's screenshots and console logs are `ultracanvas-runtime-smoke-<variant>`.

## Limits of the prototype

- **An app is bound to its runtime's build.** The side module refers to the
  library's symbols by name and to its classes' layout as compiled, so an
  app runs on the UltraCanvas version, Emscripten version and flags it was
  built with. `data-runtime-version` makes the loader fall back to the
  site's copy when the extension's differs; a stable binary interface
  across releases does not exist yet.
- **Two runtimes, not one.** The threaded runtime, the one with libvips,
  runs in a cross-origin-isolated page alone, so a site that cannot send
  the two headers serves the single-threaded one, without libvips
  (UltraCanvasWebAssembly.md). An app is built for one of them, and an
  extension carries one: an app for the other kind takes the site's copy.
  Emscripten calls dynamic linking with threads experimental.
- **The core and the Vector plugin.** The main module carries the
  UltraCanvas library and the Vector plugin whole, but not the other
  plugin libraries (Models, the charts' and widgets' modules): an app that
  calls into them fails to load with the missing symbol named.
- **One app per page, in the window it creates.** As on any UltraCanvas
  page.
- **Resources.** The runtime carries fonts: by default Manrope and Inter
  cut to Latin, Greek and Cyrillic (`UCR_FONTS=subset`, 332 KB, made with
  fonttools' `pyftsubset` at build time), or every file of `media/fonts`
  with `UCR_FONTS=all`. An app's own files (images, data, its translation
  catalogues) come in its file package (`FILES`, the loader's
  `data-files`), or are its own to fetch; the UltraStore web store fetches
  its catalogues into `media/locale/` and calls `UltraLocalisation::Load`.
  UltraPaint and ArtCreator each carry the whole of `media/icons` in their
  package, framework icons included; moving the icons the framework's own
  dialogs use into the runtime would leave each app only its own.
- **The UI-free modules an app may call** - UltraLocalisation and
  UltraCrypt (with libsodium from the sysroot) - are in the main module
  whole, not only what the library's own code pulls from them.
- **Firefox and Safari** are untried.

## What would make it a product

1. **A versioned binary interface**: the runtime's version in the app
   module, checked at load, and a promise of which releases keep it.
2. **The demo application as a side module**, with its resources. The
   first large apps, UltraPaint and ArtCreator, run on it (`UCR_APPS`).
3. **Plugins**: the chart and model plugins in the main module, as the
   Vector plugin is, or loaded as side modules of their own.
4. **One extension** for UltraCanvas apps and UltraWeb apps
   (Docs/UltraWeb/UltraWebInTheBrowser.md), both on this runtime.
5. **Store packaging**, and a narrower content script.

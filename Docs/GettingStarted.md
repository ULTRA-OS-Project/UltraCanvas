# Getting started: building an application with UltraCanvas and an AI assistant

**Version:** 1.0.3
**Last Modified:** 2026-10-10
**Author:** UltraCanvas Framework

This page is the step list for a programmer who has never built on UltraCanvas
and wants to ship an application with it, using an AI coding assistant for most
of the typing. It is written around **Claude Code**, because the repository
carries its configuration (`CLAUDE.md`, `AGENTS.md`, `.claude/settings.json`
and the hooks), but every step names what to do with another assistant too.

**Choose your platform as you read.** Every step that differs by operating
system offers one collapsed section per OS: Linux, macOS and Windows. Open the
one you work on; open another to see what a colleague on that platform does.
UltraCanvasStart, the setup application (`Apps/UltraCanvasStart`), offers
the same choice under its first step, preselected to the machine it runs on,
and then walks through the rest: it checks and installs the packages below,
downloads the matching SDK, writes the project skeleton of step 3 and
prepares the first prompt for the assistant. `UltraCanvasStart --check` does the checking in a terminal.

**On a computer with nothing yet, start with UltraCanvasStart.** Every
release of the framework carries it on its own, built for each platform:
`UltraCanvasStart-<OS>-<version>-<arch>` under
`https://github.com/ULTRA-OS-Project/UltraCanvas/releases` (a `.tar.xz` on
Linux, a `.zip` on Windows, a signed `.dmg` on macOS). Unpack it, start it,
and it does steps 1 to 3 below; the steps stay here for reading what it does
and for doing it by hand.

If you have no compiler at all and work through an AI assistant and GitHub
only, read [`GettingStarted-Cloud.md`](GettingStarted-Cloud.md) alongside
this: it says where each step happens when CI is the compiler.

The short version: **the repository already teaches the assistant how to work
here.** Your job is to build it once, keep the assistant pointed at the docs,
ask for one bounded change at a time, and run the checks before every push.
Skip a step and the assistant starts guessing APIs from other frameworks,
hand-paints controls, or leaves work in a container that is thrown away.

---

## Step 1 — Install the toolchain

UltraCanvas is C++20 built with CMake ≥ 3.16. Pick your platform.

<details>
<summary><b>Linux</b> — Ubuntu / Debian, Clang is the default compiler</summary>

```bash
sudo apt install build-essential cmake pkg-config clang \
    libcairo2-dev libpango1.0-dev libharfbuzz-dev libfreetype6-dev \
    libvips-dev libglib2.0-dev libtinyxml2-dev libfmt-dev \
    libx11-dev libxcursor-dev libgl1-mesa-dev libgtk-3-dev
```

Optional plug-ins add their libraries: `libcdr-dev librevenge-dev` with
`libboost-dev liblcms2-dev libicu-dev` for CDR, `libzbar-dev` for barcode
decoding, `libsodium-dev` for UltraCrypt, `libtesseract-dev libleptonica-dev`
for OCR, a Rust toolchain for the Vectorizer, and `libmupdf-dev` for PDF
(Ubuntu 22.04's is too old; CI builds MuPDF 1.23 from source). Phone photos
(HEIC) need libheif's HEVC decoder, `libheif-plugin-libde265`; with
`libheif-dev`, which `libvips-dev` brings along, the build asks libheif and
offers HEIC only where it decodes. The complete
list is the *Install dependencies (Linux)* step in `.github/workflows/build.yml`.
Other distributions use the same library names under their package manager.

</details>

<details>
<summary><b>macOS</b> — Xcode Command Line Tools and Homebrew, Apple Silicon or Intel</summary>

```bash
xcode-select --install          # Apple Clang, git, make
brew install cmake pkg-config cairo pango harfbuzz vips glib freetype tinyxml2

# Optional: the libraries the CI build adds for the plug-ins
brew install libcdr librevenge boost little-cms2 icu4c   # CDR plug-in
brew install zbar                                         # barcode decoding
brew install mupdf                                        # PDF plug-in
brew install c-ares libsodium                             # UltraNet DNS, UltraCrypt
brew install leptonica tesseract                          # OCR plug-in
brew install flac libvorbis opus opusfile libopusenc lame # audio codecs
```

Homebrew's ICU is keg-only; the CDR plug-in's CMake adds its `pkgconfig`
directory itself. Apps built this way run on the macOS you build on and newer.
CI builds the same libraries with vcpkg instead, for macOS 14 and newer, from
the list in `MacOS/deps/vcpkg.json`; `MacOS/deps/README.md` shows how to do
that locally (`scripts/macos-deps.sh`).

</details>

<details>
<summary><b>Windows</b> — MSYS2 CLANG64 (x86_64) or CLANGARM64 (Windows on ARM)</summary>

The supported toolchain is MSYS2 with the **CLANG64** environment: Clang,
libc++, Ninja. That is what CI builds and what `package-win.sh` packages from;
MSVC and the MINGW64 gcc environment are not supported. Install MSYS2 from
<https://www.msys2.org>, open the **MSYS2 CLANG64** shell, and:

```bash
pacman -Syu          # close and reopen the shell if it asks you to
pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-cmake \
    mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-pkgconf \
    mingw-w64-clang-x86_64-cppwinrt \
    mingw-w64-clang-x86_64-cairo mingw-w64-clang-x86_64-pango \
    mingw-w64-clang-x86_64-harfbuzz mingw-w64-clang-x86_64-glib2 \
    mingw-w64-clang-x86_64-freetype mingw-w64-clang-x86_64-tinyxml2 \
    mingw-w64-clang-x86_64-libiconv mingw-w64-clang-x86_64-zlib \
    mingw-w64-clang-x86_64-libvips mingw-w64-clang-x86_64-glew \
    mingw-w64-clang-x86_64-fmt mingw-w64-clang-x86_64-curl-winssl \
    git zip

# Optional: what the CI build adds for the plug-ins
pacman -S mingw-w64-clang-x86_64-rust                                  # Vectorizer
pacman -S mingw-w64-clang-x86_64-libcdr mingw-w64-clang-x86_64-librevenge \
    mingw-w64-clang-x86_64-lcms2 mingw-w64-clang-x86_64-icu \
    mingw-w64-clang-x86_64-boost                                       # CDR plug-in
pacman -S mingw-w64-clang-x86_64-mupdf mingw-w64-clang-x86_64-libmupdf # PDF plug-in
pacman -S mingw-w64-clang-x86_64-leptonica mingw-w64-clang-x86_64-tesseract-ocr  # OCR
```

On Windows on ARM replace `mingw-w64-clang-x86_64-` with
`mingw-w64-clang-aarch64-` and use the CLANGARM64 shell. The complete list is
the *Setup MSYS2 (Windows)* step in `.github/workflows/build.yml`.
`build-win.cmd` in the repository root carries the same list.

Two Windows-specific rules the checks enforce: file paths go through
`PathFromUtf8` / `PathToUtf8` / `OpenFileUtf8`, never `p.string()` or
`fs::path(str)`, because libc++ converts those through the ANSI code page and a
Thai or emoji file name then names a different file; and no function may carry
the name of a Win32 A/W macro (`CreateFile`, `LoadImage`, `SendMessage`),
because `<windows.h>` renames it in some translation units and the link fails
only on Windows.

</details>

Every optional plug-in can be switched off with `-DULTRACANVAS_PLUGIN_<NAME>=OFF`
when you do not need it, and `Docs/Dependencies.md` says which library each
feature pulls in. If you would rather not build the framework at all, the SDK
([`UltraCanvasSDK.md`](UltraCanvasSDK.md)) is the framework already built for
each of these platforms; the compiler and the libraries above are still needed.

## Step 2 — Clone and build the whole tree once

```bash
git clone https://github.com/ULTRA-OS-Project/UltraCanvas.git
cd UltraCanvas
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/bin/UltraCanvasDemo
```

<details>
<summary><b>Linux</b></summary>

The core builds as a shared library by default, as CI does; the demo and the
other applications sit in `build/bin/`.

</details>

<details>
<summary><b>macOS</b></summary>

The core builds as a shared library by default, as it does on Linux and as CI
does; `build/lib/libUltraCanvas.dylib` is what every application loads. The
applications are plain executables under `build/bin/`; `package-macos.sh`
turns them into bundles in step 10, with the core in the suite's shared
`Frameworks/`.

</details>

<details>
<summary><b>Windows</b></summary>

Run the two commands in the MSYS2 CLANG64 shell with `-G Ninja`, and start
`./build/bin/UltraCanvasDemo.exe`. `build-win.cmd` is the same for a plain
command prompt with the MSYS2 `bin` directory on `PATH`. In a Release build
the executables are GUI-subsystem programs, so they print nothing to a console
(the few with command-line modes, such as DeviceExplorer, have a console
companion, `DeviceExplorer.com`, which a prompt runs for the bare name and
waits for);
`Docs/UltraCanvas/UltraCanvasWindowsDiagnostics.md` explains how to see what a
build that will not start is doing, and `scripts/uc-diagnose.ps1` collects it.

</details>

Build everything the first time, even though you only want your own app. Two
reasons:

- **The demo application is the live catalogue.** Every element, chart,
  diagram and module has a page in `UltraCanvasDemo`, and the source of each
  page is one file under `Apps/DemoApp/` (`UltraCanvasButtonExamples.cpp`,
  `UltraCanvasLineChartExamples.cpp`, …). When you want to know what a
  widget looks like and how it is wired, open the page and then the file.
  `UltraCanvasDemo --component <id>` (the id a page is registered with in
  `UltraCanvasDemo.cpp`, e.g. `listview`) starts on that page and without
  the About window, so a page can be screenshotted by a script; `--no-about`
  leaves the About window out on the default page.
- **A green build is your baseline.** When the assistant's first change
  breaks the build you want to know it was the change.

Turn off the applications you do not need afterwards to shorten rebuilds:
`-DBUILD_ULTRAFILER_APP=OFF -DBUILD_ULTRAPAINT_APP=OFF …` (the full option
list is at the top of the root `CMakeLists.txt`).

## Step 3 — Point the AI assistant at the repository's own guidance

The repository is written to be read by an assistant. Make sure yours actually
reads it.

**Claude Code** (terminal, desktop, web, or IDE extension):

1. Open the repository root. Claude Code loads `CLAUDE.md` automatically, and
   that file sends it to `AGENTS.md`, the module registry and the docs map.
   Nothing to configure.
2. `.claude/settings.json` is committed, so every clone gets the same hooks
   and permissions: a `SessionStart` hook that restates the delivery rule, a
   `Stop` hook (`.claude/hooks/check-delivery.sh`) that refuses to end a
   turn silently on uncommitted or unpushed work, and pre-approved read-only
   `git` and `scripts/check_*.py` commands so the checks run without
   prompting. Leave the file in place; it is what keeps a long session
   honest.
3. The first thing to say in a fresh session is what you are building, which
   platforms it must run on and which modules you expect to use. The
   assistant then knows which docs to read before writing anything.

**Any other assistant** (Copilot, Cursor, Windsurf, ChatGPT, Gemini, …):

- `AGENTS.md` is the vendor-neutral file; most agents pick it up by name.
  If yours does not, paste it into the system prompt or project instructions.
- `llms.txt` at the repo root is an index of the whole docs corpus with one
  line per document; `llms-full.txt` is the entire corpus concatenated.
  Upload `llms-full.txt` to a Claude.ai Project, a custom GPT or a Gemini
  Gem and the chat can answer API questions without the repository open.
- `context7.json` registers the docs with Context7, so an agent with the
  Context7 MCP server resolves `ultracanvas` to the real docs.
- There is no vendored MCP documentation server yet; `Docs/AI-Agent-Integration.md`
  is the plan for one.

**Your own app, outside this repository:** keep UltraCanvas as a git
submodule and copy `CLAUDE.md`/`AGENTS.md` (or a two-line pointer to the
submodule's copies) into your root. An assistant that cannot open
`Docs/UltraCanvas/` will invent `canvas->AddButton(...)`-style APIs.

## Step 4 — Decide where the app lives, then create the skeleton

Two layouts are supported.

| Layout | When | How it links |
|---|---|---|
| **In-tree**, `Apps/<Name>/` | The app belongs to the ULTRA OS family or you want the six-platform CI to build it | One `option(BUILD_<NAME>)` + `add_subdirectory(Apps/<Name>)` block in the root `CMakeLists.txt`, after the framework; link `${ULTRACANVAS_LIBRARY}` |
| **Out-of-tree**, your own repo | A product that merely depends on the framework | Download the SDK for your platform from the release of the current version (`https://github.com/ULTRA-OS-Project/UltraCanvas/releases`, or UltraCanvasStart's *Download* button; [`UltraCanvasSDK.md`](UltraCanvasSDK.md)), or install the framework yourself once (`cmake --install build --prefix <prefix>`), then `find_package(UltraCanvas CONFIG REQUIRED)` and link `UltraCanvas::UltraCanvas`; point `CMAKE_PREFIX_PATH` at the prefix. The alternative is a submodule plus `add_subdirectory()` with the bundled apps switched off, which exports `ULTRACANVAS_LIBRARY`, `ULTRACANVAS_PLUGIN_TARGETS` and `ULTRACANVAS_INCLUDE_DIRS` to the parent scope (`Apps/Texter/CMakeLists.txt` shows the sibling-directory form) |

Both routes are validated on every pull request: CI builds the in-tree
applications, and it installs the framework into a scratch prefix and builds
`Tests/PackageConsumer` against it with nothing but `find_package`. That
directory is the complete out-of-tree starting point, two files long:

```cmake
cmake_minimum_required(VERSION 3.16)
project(MyApp LANGUAGES CXX)
find_package(UltraCanvas CONFIG REQUIRED)
add_executable(MyApp main.cpp)
target_link_libraries(MyApp PRIVATE UltraCanvas::UltraCanvas)
```

The package carries the whole element catalogue, FileLoader, JSON, and
UltraDatabase and UltraNet when the installed build enabled them, plus
`UltraCanvas::UltraCrypt` and `UltraCanvas::UltraVault` as separate targets.
The file-format plug-ins the build produced (CDR, XAR, EPS, the vector and
3D-model converters, OCR, Vectorizer) are imported as
`UltraCanvas::UltraCanvas<Name>Plugin` and listed in
`ULTRACANVAS_PLUGIN_TARGETS`; link that list plus
`UltraCanvas::UltraCanvasAllFormats` and every format is registered with
FileLoader before `main()`, exactly as in-tree applications do it. The
package re-finds cairo, pango, freetype, glib, tinyxml2 and libvips through
pkg-config on your machine, so the `-dev` packages from step 1 are needed
there too. A static framework built against the vendored libcurl cannot be
packaged at all and says so at configure time; build it shared, or against
a system libcurl with WebSocket support.

Ask the assistant to **copy a small existing app, not to invent a structure**.
`Apps/UltraAuthenticator/` is the cleanest template: a headless core library,
a GUI target on top, `--version` from the changelog, an icon, a desktop entry.
The minimum is this:

`Apps/MyApp/CMakeLists.txt`

```cmake
if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] MyApp - SKIPPED (framework not built)")
    return()
endif()

add_executable(MyApp main.cpp MyAppWindow.cpp)

# The version is the first line of Docs/MyApp/CHANGELOG.md, read by
# cmake/UltraCanvasVersion.cmake once the app is declared there.
target_compile_definitions(MyApp PRIVATE MYAPP_VERSION="${MYAPP_VERSION}")

target_include_directories(MyApp PRIVATE ${ULTRACANVAS_INCLUDE_DIRS}
                                         ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(MyApp PRIVATE ${ULTRACANVAS_LIBRARY})
if(ULTRACANVAS_PLUGIN_TARGETS)
    target_link_libraries(MyApp PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS})
endif()
target_compile_features(MyApp PRIVATE cxx_std_20)
set_target_properties(MyApp PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
install(TARGETS MyApp RUNTIME DESTINATION bin)
```

`Apps/MyApp/main.cpp`

<!-- doc-check: #define MYAPP_VERSION "1.0.0" -->

```cpp
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"

#ifdef __linux__
#include <X11/Xlib.h>
#include <csignal>
#endif
#include <iostream>

#ifndef MYAPP_VERSION
#error "MYAPP_VERSION must come from the CMake target (see cmake/UltraCanvasVersion.cmake)"
#endif

using namespace UltraCanvas;

#ifdef __linux__
// The one call a signal handler may make; Run() turns it into RequestExit().
static void OnSignal(int) { UltraCanvasApplicationBase::RequestExitFromSignal(); }
#endif

int main(int argc, char* argv[]) {
#ifdef __linux__
    XInitThreads();
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);
#endif

    UltraCanvasApplication app;
    if (!app.Initialize("MyApp")) {
        std::cerr << "Failed to initialize UltraCanvas\n";
        return EXIT_FAILURE;
    }

    WindowConfig config;
    config.title  = "MyApp " MYAPP_VERSION;   // every app shows its version in the title
    config.width  = 800;
    config.height = 600;
    auto window = CreateWindow(config);

    auto label  = CreateLabel("greeting", 20, 20, 300, 24, "Hello from UltraCanvas");
    auto button = CreateButton("quit", 20, 60, 120, 32, "Quit");
    // Capture the window raw: the button lives inside it, and a shared_ptr
    // here would close an ownership cycle (scripts/check_callback_cycles.py).
    button->onClick = [&app]() { app.RequestExit(); };

    window->AddChild(label);
    window->AddChild(button);
    window->Show();

    app.Run();
    return EXIT_SUCCESS;
}

#ifdef _WIN32
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { return main(__argc, __argv); }
#endif
```

The `#ifdef` blocks are the whole of what differs per platform in an
application's entry point: Linux needs X11 threading and the signal handlers,
Windows needs `WinMain` because the executables are GUI-subsystem programs,
and macOS needs neither. On Windows also call `ultracanvas_windows_gui_app(MyApp)`
(`cmake/UltraCanvasWindowsGuiApp.cmake`), which makes a Release build a
GUI-subsystem program, so no console opens beside the window, and still lets
`--help` print into the prompt it was typed at (for an app in this repository,
add it to the list under *Hide console window on Windows Release builds* in the
root `CMakeLists.txt`; an app whose command-line modes print into the prompt
goes on the list of console companions there,
`ultracanvas_windows_console_companion()`), and embed the icon in the `.exe` with
`ultracanvas_embed_app_icon(MyApp media/appicon/MyApp.png)`, which is what
Explorer and the taskbar read.

Then, in the same change: a `Docs/MyApp/CHANGELOG.md` whose first line is
`#### 2026-10-01 *0.1.0*`, one `_ultracanvas_declare_product()` line in
`cmake/UltraCanvasVersion.cmake`, and the `option()`/`add_subdirectory()`
block in the root `CMakeLists.txt`. That is the whole registration; the
version then flows from the changelog into the title and `--version`.

## Step 5 — Build the UI from the element catalogue

This is where AI-written code goes wrong most often, so the rule is a
prohibition: **if it takes input, shows a picture or presents a value, it is
an element.** The assistant must not paint a text field, button, progress bar
or gauge with `DrawText` / `FillRoundedRectangle` and a private buffer.

The working order for every screen:

1. Read `Docs/UltraCanvas/UltraCanvasUIElements.md` — the catalogue of the
   ~60 core elements and ~70 plugin elements (charts, diagrams, gauges,
   codes, document views), each with its header.
2. For each element you will use, read its `Docs/UltraCanvas/UltraCanvas<Name>*.md`
   and, for a non-trivial one, its page in `Apps/DemoApp/`.
3. Lay out with the layout engine (`CSSLayout/CSSLayout.h`), not with
   hand-computed coordinates: a container's `layout` is a flex row, a flex
   column or a grid (`layout.SetFlexRow()`, `SetFlexColumn()`, `SetGrid()`)
   and each child sizes itself through its `layoutItem`
   (`Docs/UltraCanvas/UltraCanvasLayoutExamples.md`, reference in
   `Docs/CSSLayout.md`). Inside a self-rendered view, position children
   with `PlaceChildAt()`, never `SetBounds()`.
4. Use the factories (`CreateButton`, `CreateTextInput`, …) and keep every
   widget `std::shared_ptr`-managed.
5. Dialogs, menus, tooltips and toasts come from `UltraCanvasModalDialog`,
   `UltraCanvasMenu`, `UltraCanvasTooltipManager` and
   `UltraCanvasDialogManager`; a progress bar is
   `UltraCanvasGaugeDiagramElement` in `GaugeMode::LinearBar`.

A prompt that gets this right names the element:

> Add a settings dialog to MyApp using `UltraCanvasModalDialog`, with an
> `UltraCanvasTextInput` for the server name, an `UltraCanvasSpinner` for
> the port and an `UltraCanvasSwitch` for TLS. Read the three component
> docs in `Docs/UltraCanvas/` first and follow the dialog keyboard rules in
> `UltraCanvasDialogKeyboard.md`.

A prompt that gets it wrong says "draw a settings panel".

Four conventions the checks enforce, and that the assistant must be told
about when it works on an out-of-tree app (in-tree it reads them from
`AGENTS.md`):

- A callback stored on a widget captures that widget, or any container above
  it, as a raw pointer, never as a `shared_ptr`.
- File paths are UTF-8 everywhere: `PathToUtf8` / `PathFromUtf8` /
  `OpenFileUtf8` from `UltraCanvasPathUtf8.h`, never `p.string()` or
  `fs::path(str)`.
- Numbers in file formats and protocols are dot-decimal: `TryParseFloat` /
  `FormatFloatClassic`, never `std::stof` / `std::to_string(double)`.
- No function named like a Win32 A/W macro (`CreateFile`, `LoadImage`,
  `SendMessage`), and platform code only under `UltraCanvas/OS/<Platform>/`.

## Step 6 — Add the modules you need, through their public surfaces

Every module is wrapped behind an UltraCanvas-owned API; app code never calls
a vendored third-party library directly. Read the module's entry in
`Masterfile_modules.md` and its `Docs/Modules/<Name>/README.md` before asking
the assistant to use it, and tell the assistant to do the same.

| You need | Module | CMake target | Doc |
|---|---|---|---|
| HTTP, WebSocket, FTP, TCP/UDP, TLS, DNS | UltraNet | `UltraNet` (built when `ULTRACANVAS_ENABLE_NET=ON`) | `Docs/Modules/UltraNet/README.md`; run `UltraNetApiStatus` before relying on an endpoint |
| SQLite / PostgreSQL with parameter binding, migrations | UltraDatabase | `UltraDatabase` | `Docs/Modules/UltraDatabase/README.md` |
| Chat, embeddings, speech, image/video/music generation, vision, translation, code assist | UltraAI | `UltraAI::UltraAI` (+ `UltraAI::Core`) | `Docs/Modules/UltraAI/README.md`, `Docs/UltraCanvas/UltraCanvasAIExamples.md` |
| Open or save any image, audio, video, document, 3D model | FileLoader | part of the core library; link `UltraCanvasAllFormats` to register every built format before `main()` | `Docs/Modules/FileLoader/README.md` |
| Encryption, sealed envelopes, secure buffers | UltraCrypt | `UltraCrypt` | `Docs/Modules/UltraCrypt/` |
| Secrets and API keys | UltraVault | with UltraCrypt | `Docs/Modules/UltraVault/` |
| Virtual filesystem, archives, compression | VirtualFS | `VirtualFS::VirtualFS` | `Docs/Modules/VirtualFS/` |
| Video probe, trim, effects, export | VideoFX | `VideoFX::VideoFX` | `Docs/Modules/VideoFX/` |
| Notifications and the message centre | UltraMessage | `UltraMessage`, `UltraMessageCenter` | `Docs/Modules/UltraMessage/` |
| JSON | UltraCanvasJSON (core) | core | `Docs/UltraCanvas/UltraCanvasJSON.md` |
| Cloud sync, OCR, QR codes, PDF, smart-home, network monitor, Windows tier | UltraCloud, OCR, QRCode, PDF, SmartHome, NetworkMonitor, UltraWin | see each README | `Docs/Modules/<Name>/` |

Two rules carry across all of them: **TLS verification stays on by default**
and **SQL uses parameter binding only**. An assistant that proposes
`verify = false` or string-concatenated SQL is to be corrected, not merged.

If your application itself talks to Claude (an in-app assistant, a summariser,
a translator), use UltraAI's `ITextLLM` with the `anthropic` adapter rather
than calling the HTTP API by hand: the adapter owns the key vault, retries,
SSE streaming and tool calls, and the `mock` adapter lets your tests run with
no network.

## Step 7 — Verify before every push

Run what CI runs, locally, and make the assistant run it too. The
`.claude/settings.json` permissions pre-approve exactly these commands so
Claude Code never has to ask.

```bash
cmake --build build --parallel                # it still builds
python3 scripts/check_ui_reuse.py --strict    # no hand-painted controls
python3 scripts/check_callback_cycles.py      # no shared_ptr cycles in callbacks
python3 scripts/check_path_string.py          # UTF-8 paths only
python3 scripts/check_locale_numbers.py       # dot-decimal in file formats
python3 scripts/check_platform_names.py       # no Win32 A/W, X11 or Objective-C name collisions
python3 scripts/check_element_catalogue.py    # every element is on the catalogue page
git fetch origin main && python3 scripts/check_changelog.py --base origin/main
```

Tests live under `Tests/` (`-DBUILD_TESTS=ON`, then `ctest --test-dir build`);
module suites have their own switches (`ULTRACANVAS_BUILD_NET_TESTS`,
`ULTRACANVAS_BUILD_DATABASE_TESTS`, …). An app with logic worth testing
splits it into a headless core library the way UltraAuthenticator does, so
the tests run in CI without a display.

Then **run the app and look at it.** A screenshot from the assistant is
evidence; a description of what it "should" look like is not.

## Step 8 — Version, document, regenerate

- **The app's changelog is its version.** After the first entry, a change is
  `Docs/MyApp/changelog.d/<change-name>.md` holding bullets with no header;
  CI folds it into `Docs/MyApp/CHANGELOG.md` under the app's next
  `#### YYYY-MM-DD *x.y.z*` line on `main`, and nothing else is hand-edited.
  A framework change the app needed goes in
  `Docs/UltraCanvas/changelog.d/<change-name>.md` the same way.
- **A new or changed public API gets its doc in the same change**:
  `Docs/UltraCanvas/UltraCanvas<Name>.md` for a component, a row on the
  catalogue page for a new element, the module README for a module.
- **After any docs edit**: `python3 scripts/generate_doc_toc.py`, and after
  editing a module README, `python3 scripts/generate_llms_txt.py` to refresh
  its mirror under `Docs/Modules/` (commit the mirror). Leave `llms.txt` and
  `llms-full.txt` alone - the script rewrites them too, so put them back with
  `git checkout origin/main -- llms.txt llms-full.txt`: `main` regenerates
  them after the merge (they are what the next assistant session reads), and
  CI refuses a pull request that changes them.
- A new third-party dependency is recorded in `Docs/Dependencies.md`,
  `master_dependencies.yaml` and `THIRD_PARTY_LICENSES.md`, or it does not go
  in.

## Step 9 — Work in bounded sessions, on a branch, through a pull request

How you drive the assistant matters as much as what it knows.

1. **One change per session.** "Add the settings dialog" is a session; "build
   the app" is not. A session that runs for hours loses the thread, and its
   container is discarded at the end, so work that was never pushed is
   gone, not pending.
2. **Branch, commit, push, then open a pull request.** CI (`build.yml`, the
   checks, the llms sync) runs on pull requests and on `main`, not on a bare
   feature branch. A branch with no PR gets no CI validation.
   Titles say what changed and why, never the branch name.
3. **Read the `## Delivery` block.** Every reply from an assistant session
   here ends with three blocks (`## Delivery`, `## Next Task`,
   `## Other recommendations`) and the line `Code needs to be PRed (N lines)`.
   The `Stop` hook measures `N` and blocks a reply that misreports it. If
   `Delivery` says *uncommitted* or *no pull request*, nothing has reached
   anyone yet; act on it.
4. **Do not merge while the session may still push.** A merged PR cannot
   receive new commits; a session that keeps pushing to a merged branch
   strands its work. Merge when the session says it is done, or tell it to
   restart from `main`.
5. **When the assistant pushes back, read why.** `AGENTS.md` tells it to
   state a concern and continue, and to put out-of-scope defects under
   `## Other recommendations` rather than fix them silently. Those bullets
   are your backlog.

## Step 10 — Package

<details>
<summary><b>Linux</b></summary>

`./package-linux.sh` builds a portable tree with every application and a
shared `lib/` holding the dependent `.so` files, paid for once; `appimage/`
builds a single-application AppImage.

</details>

<details>
<summary><b>macOS</b></summary>

`./package-macos.sh` builds the application bundle and a disk image for an
unsigned, local build. `./package_and_notarize-macos.sh` produces the signed and
notarised bundle a release ships; it needs a Developer ID certificate in the
keychain and the notarisation credentials the script names. CI runs it only on
pushes to `main`; pull requests get the unsigned bundle. `--no-sign` signs ad
hoc, so the bundles still carry a valid signature, and names the disk image
`UCDemo-MacOS-<version>-<arch>-unsigned.dmg`. Once a browser has downloaded
such an image, macOS refuses its apps - on Apple silicon with *"… is damaged
and can't be opened"*. Nothing is damaged: copy the `UltraCanvas` folder to
Applications and run `xattr -dr com.apple.quarantine /Applications/UltraCanvas`,
as the read-me inside the image says.
`Docs/UltraCanvas/UltraCanvasMacBundle.md` explains the bundle layout, the
`Info.plist`, icons, and how web locations and aliases are handled.

**One application on its own, for a download page:**
`./package-macos.sh --dmg --store-app <App>` (UltraMail, say) cuts the
application out of the suite with a `Contents/Frameworks/` of its own and
puts it in a disk image of its own beside the bundle,
`dist-store-macos/<App>-MacOS-<version>-<arch>.dmg` (`-unsigned` with
`--no-sign`); `<version>` is the application's own, from its changelog. Its
user drags the one app to Applications. CI makes UltraMail's on every macOS
row it builds and uploads it as the `UltraMail-MacOS-<arch>` artifact
(`-unsigned` off a release build): arm64 always, x86_64 when the run builds
the Intel row (the `ci:macos-intel` label, or a dispatch with `intel` set).

An app runs on the oldest macOS that *all* of its binaries allow, and that
includes the libraries in the suite's shared `Frameworks/`: macOS refuses to
load a library built for a newer version than its own. Homebrew builds its
libraries for the macOS of the machine that built them, so a suite you package
from Homebrew runs on the macOS you built it on and newer. The suite CI
publishes runs on **macOS 14 and later**: CI builds the libraries with vcpkg
for `MACOSX_DEPLOYMENT_TARGET=14.0` (`MacOS/deps/README.md`) and passes their
prefix as `UC_MACOS_DEPS_PREFIX`. `package-macos.sh` reads the minimum from
every binary it packages, writes it into each app as `LSMinimumSystemVersion`,
and fails when `MACOSX_DEPLOYMENT_TARGET` is set and something needs a newer
macOS.

macOS asks before an app opens the camera or the microphone, or reaches the
local network, and the prompt shows the reason in the app's `Info.plist`.
`package-macos.sh` writes the local-network reason and the Bonjour service
types the framework browses into every app, because any app that prints looks
for network printers. An app that opens the camera or the microphone is listed
in `camera_usage` / `microphone_usage` in the script. That one line gives it
the usage description and the hardened-runtime device entitlement it is
signed with. A signed app needs both: without the description macOS terminates
it, and without the entitlement the device is refused.

</details>

<details>
<summary><b>Windows</b></summary>

`./package-win.sh`, run from the CLANG64 or CLANGARM64 shell after the build,
collects every application with the DLLs it needs into one standalone zip.
`--installer` also builds `UltraCanvas-Setup-Windows-<version>-<arch>.exe`
from the same folder (`Windows/Installer/UltraCanvasSetup.nsi`, through
`scripts/build-windows-installer.sh`; first `pacman -S mingw-w64-clang-x86_64-nsis`
in CLANG64, or NSIS for Windows, which CLANGARM64 has to use, as it has no NSIS
package). CI builds the installer on both Windows rows, installs and
uninstalls it once, and uploads it as an artifact. It installs for
the current account without administrator rights, into
`%LOCALAPPDATA%\Programs\UltraCanvas`. Every GUI program gets a Start-menu
entry, and the suite gets an *Apps & features* entry. The finish page offers
UltraDesktop as the Windows desktop. The uninstaller gives the Windows desktop
back first, then removes exactly the files it installed.
`--no-sign` skips Authenticode signing when no certificate is present;
`SignUltraDemo.ps1` and `SignUltraTexter.ps1` are the signing scripts the
release uses. They read the certificate's password from
`ULTRACANVAS_SIGN_PFX_PASSWORD` - set it in the shell, or as a secret on a
build machine - and stop, saying so, when it is not set. The `.pfx` they
export next to themselves is ignored by git: it holds the private key.
Until 2026-10 the password was written into the scripts, so it is in the
repository's history: on the signing machine, set a new one in
`ULTRACANVAS_SIGN_PFX_PASSWORD` and run each script once with
`-Mode RotatePassword`. It exports the same certificate and key again under the
new password, opens the result once to prove it, and replaces the old `.pfx`.
When the certificate is not in the account's store, it also needs the old
password, in `ULTRACANVAS_SIGN_OLD_PFX_PASSWORD`. Every mode that takes the
password refuses the published one, so on a machine still using it `-Mode Sign` - and with it
`package-win.sh` - stops and names these steps instead of signing; `--no-sign`
still packages. Delete any other copy of the old `.pfx` - it still opens with
the old password - and update the build machines' secret. The version in the `.exe` resource and the manifest comes from
the app's changelog line; only the Windows resource files still carry a literal
copy, because `windres` reads them from disk: the changelog fold on `main`
runs `./set-version.sh` for the apps listed in it, and you run it yourself
only after a hand-written top entry; the CMake configure warns when they are stale and
`scripts/check_changelog.py` fails CI on it.

**One application on its own, for a download page:**
`scripts/package-store-app.sh <App> --installer` (UltraMail, say), run after
`./package-win.sh` in the same shell (with NSIS, as for `--installer`), cuts
the application out of `dist/` with exactly what it loads - its DLLs,
plug-ins, the report window (UltraFeedback), the media - runs it from there,
and builds `dist-store/<App>-Setup-Windows-<version>-<arch>.exe` from that
folder (`Windows/Installer/UltraCanvasAppSetup.nsi`, through
`scripts/build-windows-installer.sh --app <App>`), beside the store archive.
`<version>` is the application's own, from its changelog. It installs for the
current account into `%LOCALAPPDATA%\Programs\<Name>`, with one Start-menu
entry and an *Apps & features* entry of its own, named and iconed after the
app's desktop entry (`Apps/<App>/<App>.desktop`), and has nothing of the
suite's desktop. Installed again over an earlier version, it runs that
version's uninstaller first. Its uninstaller removes exactly its own files,
and only the notification registrations of programs in its own folder. CI
builds UltraMail's wherever a Windows row packages (x86_64 always, ARM on a
release build), installs, updates and uninstalls it once, and uploads it as
the `UltraMail-Setup-Windows-<arch>` artifact. A release build of `main`
publishes it as well: it is attached to the GitHub release `v<version>`
beside the SDKs, and put on the UltraOS server with them
(`scripts/upload-sdk-website.sh --app UltraMail`, once `ULTRAOS_SFTP_HOST`
is set). There the newest version keeps a name that never changes, the link
for a download page:
`https://start.ultraos.eu/pub/apps/UltraMail/UltraMail-Setup-Windows-x86_64.exe`
(`-arm64.exe` once a release dispatch has built the ARM row). Each version
stays in `apps/UltraMail/<version>/`, with a `SHA256SUMS`.

Windows SmartScreen warns about an unsigned download, and about one signed
with the self-signed certificate of `SignUltraDemo.ps1`. So before a release
or the website gets the installer, the `sign-ultramail` job of
`.github/workflows/build.yml` signs it with **Azure Artifact Signing** (the
service Microsoft called Trusted Signing until 2025). The job runs on an x64
runner, because the signing action does not run on Windows ARM; it signs the
arm64 installer from there too. Set up once, in the Azure portal: an Artifact
Signing account, the company's identity validation, a *Public Trust*
certificate profile, and an app registration with the *Artifact Signing
Certificate Profile Signer* role on the account. The app registration needs
a federated credential for GitHub Actions on this repository's `main` branch
(`repo:ULTRA-OS-Project/UltraCanvas:ref:refs/heads/main`), so no client
secret is stored. Then, in the repository's *Settings > Secrets and
variables > Actions*, each as a variable or a secret:

| Setting | What it is |
|---|---|
| `AZURE_SIGNING_ENDPOINT` | the signing account's regional endpoint, `https://<region>.codesigning.azure.net/` |
| `AZURE_SIGNING_ACCOUNT` | the Artifact Signing account's name |
| `AZURE_SIGNING_PROFILE` | its Public Trust certificate profile's name |
| `AZURE_CLIENT_ID`, `AZURE_TENANT_ID`, `AZURE_SUBSCRIPTION_ID` | the app registration, its tenant, the subscription |

Until `AZURE_SIGNING_ENDPOINT` is set, the installer is published unsigned,
and the job says so. Once it is set, a missing setting fails the job. So does
a signature that does not verify, or one without a timestamp: an Artifact
Signing certificate is valid for three days, and only the timestamp keeps the
signature good after that. A failed signing publishes no installer at all,
rather than an unsigned one, and holds up nothing else. To sign an installer
built by hand, sign it with a code-signing certificate from a public
certificate authority (`signtool sign /fd SHA256 /tr <timestamp URL> /td
SHA256 ...`).

</details>

WebAssembly is experimental: `Docs/UltraCanvas/UltraCanvasWebAssembly.md`
lists what differs in the browser (`Run()` never returns, no synchronous file
pickers, text-only clipboard).

---

## Prompt recipes for Claude Code

What to say, in the order a project needs it. Each one names the documents the
assistant must read, which is what stops it guessing.

**Starting the app**

> Create a new application `Apps/MyApp` modelled on `Apps/UltraAuthenticator`:
> a headless core library plus a GUI target, `--version` from
> `Docs/MyApp/CHANGELOG.md` through `cmake/UltraCanvasVersion.cmake`, the
> version in the window title, an icon under `media/appicon/`, and the
> `option()` block in the root `CMakeLists.txt`. It should open one window with
> an `UltraCanvasToolbar` and an `UltraCanvasSplitPane`. Read `AGENTS.md`,
> `Docs/UltraCanvas/UltraCanvasUIElements.md` and the two component docs first.

**Adding a screen**

> Add an import page: an `UltraCanvasListView` of the files on the left and an
> `UltraCanvasMediaViewer` preview on the right, inside the existing split
> pane. Files are chosen with `UltraCanvasDialogManager`. Read
> `UltraCanvasListViewExamples.md` and `UltraCanvasMediaViewer.md` before
> writing code, and lay the toolbar row out as a flex row (`layout.SetFlexRow()`).

**Using a module**

> Fetch the catalogue JSON over HTTPS with UltraNet (`Docs/Modules/UltraNet/README.md`,
> `Masterfile_modules.md` §UltraNet), parse it with `UltraCanvasJSON`, and
> cache it in an UltraDatabase SQLite table with parameter binding. Keep TLS
> verification on. Add a test under `Tests/` that runs against the mock.

**Before pushing**

> Run the build and every `scripts/check_*.py`, fix what they report, run
> `scripts/check_pr_overlap.py` against the other open pull requests, commit
> with a subject that says what changed and why, push, and report the
> `## Delivery` block.

**When something looks wrong**

> Run `./build/bin/MyApp`, take a screenshot of the import page, and compare it
> with `Apps/DemoApp`'s list view page. Tell me what differs before changing
> anything.

## Checklist

- [ ] Toolchain installed; the full tree builds and `UltraCanvasDemo` runs
- [ ] The assistant has read `AGENTS.md` (Claude Code: automatic via `CLAUDE.md`)
- [ ] App skeleton copied from an existing app (in-tree) or from `Tests/PackageConsumer` (out-of-tree); changelog, version line and CMake option in place
- [ ] Every control comes from the catalogue; layouts from the layout engines
- [ ] Modules used only through their public surfaces; TLS on, SQL bound
- [ ] Build and all `scripts/check_*.py` are green locally
- [ ] Docs updated in the same change (`llms.txt` is regenerated on `main`)
- [ ] Committed, pushed, pull request open, `## Delivery` block read
- [ ] App run and looked at on each platform you ship to

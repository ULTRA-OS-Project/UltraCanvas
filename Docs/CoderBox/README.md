# CoderBox: an overview

CoderBox is the programming environment (IDE) of ULTRA OS, written with
UltraCanvas. This page says what it does **today**, as the source shows it,
so that documentation, promotion and video scripts can check their claims
against it.

| | |
|---|---|
| Repository | [ULTRA-OS-Project/CoderBox](https://github.com/ULTRA-OS-Project/CoderBox) (its own repository, not under `Apps/` here) |
| Checked against | commit `93ad8fa` (2026-07-27) |
| Version | **0.0.2** (first line of its `Docs/CHANGELOG.md`). `CoderBox.h` says 2.0.0 and `CMakeLists.txt` says 1.0.0; the changelog is the one this repository's applications go by |
| Licence | MIT |
| Built on | UltraCanvas (a git submodule), GDB for debugging, CMake for building |
| Platforms | Linux; Windows (MSYS2 MinGW64, `build-win.cmd`, `package-win.sh`); macOS has a branch in `CMakeLists.txt` |
| On the ULTRA OS web page | listed in the "ULTRA OS" (complete OS based on Linux) package, see `UltraCanvas/OS/WASM/demo/ultraos-frontpage.cpp` |

---

## What it can do

### Editing

- A code editor per file, in tabs, with line numbers and syntax highlighting.
  The language is chosen from the file name (the UltraCanvas text area's
  `SetProgrammingLanguageByFilename`); an unknown extension opens as plain
  text.
- Find and replace with search history, next / previous match and "replace
  all" (Ctrl+F, Ctrl+H). The read-only output console has its own find bar.
- A project tree of the opened folder (build folders such as `build` and
  `cmake-build-debug` are hidden).
- Configuration dialog: editor font and size, and how the debugger shows
  variables.
- The last session is restored at start-up.

### Building and running

- Open a folder (File > Open Folder, or the toolbar's Open). If it holds a
  `CMakeLists.txt`, it becomes a CMake project: CoderBox configures it on the
  first build and then runs `cmake --build`.
- Build (Ctrl+B), Rebuild (Ctrl+Shift+B), Clean, **Build & Run** (Ctrl+F5)
  and Stop (Shift+F5). All open files are saved before a build.
- A Debug / Release choice and a target choice on the toolbar.
- The output console has tabs for Build, Errors, Warnings, Messages, the
  running program's own output (Application) and Debug. The status bar
  counts errors and warnings.
- A project file format of its own, `.ucproj` (JSON), opened when it is
  given on the command line.

### Compiler plugins

Nine language plugins are in the source; **two are built**:

| Language | Plugin | Built by default |
|---|---|---|
| C / C++ (GCC, G++, Clang) | `UCGCCPlugin` | **yes** |
| Pascal (FreePascal, Object Pascal, Delphi mode) | `UCFreePascalPlugin` | **yes** |
| Rust (Cargo), Python, Java, Go, C#, Fortran, Lua | `UCRustPlugin`, `UCPythonPlugin`, … | no: `CMakeLists.txt` turns them off because their source does not compile yet ("broken raw strings, missing helper functions, stale type references") |

So today **CoderBox teaches C, C++ and Pascal**. The other languages are
planned, not shipped: a script or a page must not promise them.

### Debugging (GDB)

Added in 0.0.2. The Debug button builds the project and starts the program
under GDB; pressed again it stops the session.

- **Breakpoints:** click the line-number gutter to set or clear one. They are
  kept for files that are not open.
- **Stepping:** Continue, Pause, Step Over, Step Into, Step Out and Stop, on
  the debug toolbar and on keys (F7 Step Into, F8 Step Over, Shift+F8 Step
  Out, F9 Continue, Shift+F9 start / restart).
- **Where am I:** the current line is marked in the editor.
- **Call stack and variables:** the Debug tab shows the call stack on the
  left; picking a frame shows its arguments and local variables on the
  right, expandable, as columns (Name / Type / Value) or single lines, flat
  or grouped by current line, block and function.
- The program's own output goes to the Application tab.

C, C++ and Pascal programs are compiled with debug information (`-g`; for
FreePascal `-g -gl -gw`), so all three can be stepped through.

---

## Not there yet

These are in the menus or in the source tree, but have no effect or are not
built at commit `93ad8fa`:

- **Menu entries with no handler:** File > New File, New Project, Save As,
  Close File, Close Project; Edit > Go to Line; Build > Next / Previous
  Error, CMake Configure, CMake Build; the View toggles; everything in the
  Project menu; Help > About. (Undo, redo and the clipboard keys work in the
  editor itself.) A new program is started by opening a folder that holds a
  `CMakeLists.txt`.
- **Debugger parts not built:** LLDB, the Debug Adapter Protocol client and
  server, registers, memory, disassembly, threads, watch expressions in the
  UI, value-on-hover and the exception dialog. `CMakeLists.txt` builds the
  GDB path only ("GDB-only this iteration").
- **Test explorer:** GoogleTest and Catch2 adapters are in `Debug/Testing/`
  but are not built.
- The seven language plugins listed above.

---

## What this means for an education pitch

Safe to say:

- Write code, press **Build & Run**, see the result in the same window.
- Set a breakpoint with one click, step through the program line by line,
  and watch the variables change.
- Learn **C, C++ and Pascal**, from a first exercise to a CMake project.
- It is written with UltraCanvas, the same framework students can use for
  their own applications, and it is open source (MIT).

Not safe to say yet:

- Python, Rust, Java, Go, C#, Fortran or Lua.
- "Start a new project from a template" or a project wizard.
- Unit-test integration, memory or register views.

Re-check this page against the CoderBox repository before a release: its
changelog's first line gives the version, and the `option(CODERBOX_PLUGIN_…)`
and `CODERBOX_DEBUG_SOURCES` lists in its `CMakeLists.txt` say what is built.

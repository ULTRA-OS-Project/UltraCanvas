# Diagnosing a Windows Build That Will Not Start

What to do when a packaged UltraCanvas application — the demo, UltraFiler,
UltraViewer, Texter, or a host application such as the Ladybird port that
embeds the framework — starts on one Windows machine and does nothing at all
on another.

## Why the failure is silent

Windows applications built from this repository are linked as **GUI-subsystem**
executables (`set_target_properties(... WIN32_EXECUTABLE TRUE)` in
`CMakeLists.txt`). That includes the apps whose command-line modes print into
the prompt they were typed at (UltraDesktop, DeviceExplorer, UltraCleaner,
UltraNetMonitor and a few more, listed there). Each of those has a console
companion beside it, `<App>.com`, which a prompt runs for the bare name: it
starts the `.exe`, waits and hands back the exit code (see *Console
companions* below). A GUI-subsystem process is not given a console, so:

- `std::cerr`, `printf` and the framework's `debugOutput` have nowhere to write;
- an unhandled exception kills the process without printing anything;
- the process exit code is discarded by the usual launcher.

Launchers make this worse by design. A launcher of the shape

```bat
@echo off
set "HERE=%~dp0"
start "" "%HERE%bin\App.exe" %*
```

uses `start`, which **detaches** the child: the shell prompt returns
immediately whether the application came up or died in its first millisecond,
and `ERRORLEVEL` never reflects what happened.

So this transcript contains no error at all:

```
PS C:\...\Ladybird> .\Ladybird.bat
PS C:\...\Ladybird>
```

The prompt returning at once is `start` doing its job. (A preceding
*"The command … was not found. However, it exists in the current location …
type `.\App.bat` instead"* is unrelated — that is PowerShell declining to run
a command from the current directory, and it is fixed by the `.\`, which the
transcript above already does.)

Everything below exists to turn that silence into a message.

## 1. Run a diagnostic launcher

Two ship in the Windows package. Which one you want depends on the symptom:

| Symptom | Use |
|---|---|
| Windows says **"This app can't run on your PC"** | either — both check the file's PE header first, see [below](#this-app-cant-run-on-your-pc) |
| The app exits immediately, or you just want the exit code | `uc-diagnose.bat` |
| **No window ever appears**, or you don't know whether it died or is stuck | `uc-diagnose.ps1` |

`scripts/uc-diagnose.bat` runs the executable **attached** so the exit code
survives, enables the framework log, prints the Windows build number, and
checks the executable for a Mark of the Web:

```bat
uc-diagnose.bat
uc-diagnose.bat bin\Ladybird.exe https://example.com
```

With no argument it picks the single `.exe` beside it, or in `bin\`. It writes
`uc-diagnose.log` next to itself and prints it at the end, then decodes the
exit code:

```
===========================================================
Exit code: -1073741515
Meaning  : 0xC0000135 STATUS_DLL_NOT_FOUND - a required DLL is missing.
===========================================================
```

`scripts/uc-diagnose.ps1` answers the question the batch file cannot: **is the
process dead, or alive and stuck?** Those two look identical from the outside —
no window, nothing on screen — and have nothing in common as bugs.

```powershell
.\uc-diagnose.ps1
.\uc-diagnose.ps1 .\bin\Ladybird.exe https://example.com
```

It launches the executable, watches for up to 20 seconds, and reports one of
three verdicts: the process **exited** (with the decoded exit code), a **window
appeared** (it works), or the process is **alive with no window** — plus the
child processes it spawned, any Windows event-log entry naming it, and the
framework log. It leaves the process running so you can inspect it. Windows
PowerShell 5.1 and PowerShell 7 both work, and it changes nothing on the
machine.

## 2. Turn on the log by hand

The launcher only sets one environment variable, and any shell can do the same:

```bat
set ULTRACANVAS_DEBUG_LOG=%TEMP%\ultracanvas.log
bin\App.exe
```

```powershell
$env:ULTRACANVAS_DEBUG_LOG = "$env:TEMP\ultracanvas.log"
.\bin\App.exe
```

One trap in that PowerShell form: **PowerShell does not wait for a
GUI-subsystem process.** It returns to the prompt immediately, and
`$LASTEXITCODE` is left over from whatever ran before — it is not the app's
exit code. (`cmd` and batch files do wait, which is why `uc-diagnose.bat` can
read `%ERRORLEVEL%`.) To get the real code from PowerShell, wait explicitly:

```powershell
$p = Start-Process .\bin\App.exe -Wait -PassThru
'0x{0:X8}' -f $p.ExitCode
```

Note that `Start-Process -PassThru` **without** `-Wait` returns an object whose
`ExitCode` may read 0 even for a process that exited non-zero — enough to
report a crash as a clean exit. `uc-diagnose.ps1` therefore starts the process
through `[System.Diagnostics.Process]::Start`, which keeps the OS handle open
and reports the true code.

| `ULTRACANVAS_DEBUG_LOG` | Effect |
|---|---|
| *unset* | Debug builds log to stderr; Release builds log nothing. |
| `0`, `off`, `no`, `none`, `false` | Off, in every build configuration. |
| `1`, `on`, `yes`, `true`, `stderr`, `logcat`, `-` | On, to stderr. (`logcat` is a keyword on every platform so it is never mistaken for a filename; it only means anything on Android.) |
| *any other value* | On, appending to that file. |

This works in **Release** builds. It used to not: `debugOutput` compiled to a
do-nothing stream unless `ULTRACANVAS_DEBUG` was defined, which meant the
packaged binaries users actually run were the only ones that could not be
diagnosed. The sink is now chosen at runtime
(`UltraCanvas/include/UltraCanvasDebug.h`), so a shipped binary can be asked
for a log without rebuilding it.

Two related variables:

| Variable | Effect |
|---|---|
| `ULTRACANVAS_NO_ERROR_DIALOG=1` | Suppresses the startup-failure and crash message boxes. Set it in helper processes (a browser's content process, a test runner, CI) so a failure logs and exits instead of blocking on a dialog nobody will click. |
| `FONTCONFIG_FILE` | Read, not written, by the framework. It is logged in the startup banner because a launcher pointing it at a file that does not exist is a common packaging mistake. |

A healthy start begins like this:

```
[10:14:02.113] UltraCanvas: ===== startup =====
[10:14:02.113] UltraCanvas: app          = Ladybird
[10:14:02.113] UltraCanvas: os           = Windows 11 (10.0 build 26100)
[10:14:02.113] UltraCanvas: architecture = 64-bit process on x64
[10:14:02.113] UltraCanvas: executable   = C:\...\Ladybird\bin\Ladybird.exe
[10:14:02.113] UltraCanvas: working dir  = C:\...\Ladybird
[10:14:02.114] UltraCanvas: Windows Application initialized successfully
```

The `os` line is what a "works on 10, not on 11" report needs, and it is not
guessable from `GetVersionEx`: an application without a compatibility manifest
is told it is running on 6.2, so the framework reads the true build number
through `RtlGetVersion`.

## 3. Read what came out

**A log with a `FATAL` line.** Initialisation failed and named the step. The
same text is shown in a message box, so the user sees it even without a
console.

```
[10:14:02.115] UltraCanvas: FATAL Could not register the window class
"UltraCanvas_Ladybird_Main": 1410 (Class already exists)
```

**A log ending in a crash line.** The unhandled-exception filter recorded the
exception code, the faulting address and — most usefully — the module that
address belongs to:

```
Ladybird crashed: exception 0xC0000005 (ACCESS_VIOLATION) at
0x00007FFB1C2E4A10 (ig9icd64.dll+0x2E4A10) in C:\Windows\System32\ig9icd64.dll.
Windows 11 (10.0 build 26100)
```

A driver, a codec or a third-party DLL in that field means the framework was
the victim, not the cause.

**Where in our code, and how it got there.** The address alone cannot be
traced back to a function: a DLL loads at a different address on every start.
So the line also gives the offset into the module, which is the same on every
start, and the function. The name comes from two places, and the nearer of
the two at or below the address wins:

- **The module's export table.** `libUltraCanvas.dll` is linked with
  `WINDOWS_EXPORT_ALL_SYMBOLS`, so every function of the framework with
  external linkage is in it.
- **The COFF symbol table of the module's file.** A MinGW link (GNU ld or
  lld) keeps it unless the binary is stripped with `-s`, and it names what
  no export table does: every function of an application's `.exe`, which
  exports nothing, and code with internal linkage in any module — a lambda
  (`ArtCreatorWindow::BuildToolPalette::{lambda}`), a class or helper in an
  anonymous namespace (`(anonymous namespace)::ShapeEditorTool::Load`), a
  `static` function. The table is not loaded with the module, so the
  reporter reads it from the file the module was loaded from, after checking
  that the file is still that module: a binary rebuilt or replaced while the
  program ran gives offsets without names rather than names from another
  build.

On x64 the box and the log then list the call stack, one caller per
line, walked with the same unwind tables Windows' own exception dispatch uses.
The shape of it (the names and numbers are made up):

```
MyApp crashed: exception 0xC0000005 (ACCESS_VIOLATION) at
0x00007FFB1212C86D (libUltraCanvas.dll+0x12C86D UltraCanvas::UltraCanvasExample::Update+0x3D)
in C:\Apps\MyApp\libUltraCanvas.dll. Windows 11 (10.0 build 26200)
Crashed on the interface's thread (4120).
Call stack:
  #0 libUltraCanvas.dll+0x12C86D UltraCanvas::UltraCanvasExample::Update+0x3D
  #1 libUltraCanvas.dll+0x12F0A2 UltraCanvas::UltraCanvasExample::OnEvent+0x5B2
  #2 MyApp.exe+0x1C40 UltraCanvas::MyAppWindow::BuildToolbar::{lambda}+0x30
  #3 kernel32.dll+0x17374 BaseThreadInitThunk+0x14
  #4 ntdll.dll+0x4CC91 RtlUserThreadStart+0x21
```

The names are demangled to the qualified name only, without the parameters.
A frame in a stripped module that exports nothing (an application's `.exe`
linked with `-s`) has the offset alone. A first frame that is a bare address in no module — the
program called through a freed object — is followed by the caller that made
that call. The walk stops at a frame it cannot unwind, and is skipped for a
stack overflow, whose filter runs on what is left of the exhausted stack;
ARM64 builds name the faulting function without the call stack.

The box shows the first ten callers and, below them, the first four that are
the program's own code (the `.exe` or `libUltraCanvas.dll`): a crash in
FreeType is sixteen callers of FreeType, cairo and Pango away from the function
that drew the text. The `.txt` beside the dump and the log have up to 48.

**Which thread, and what the others were doing.** Every report says whether the
interface's thread crashed or another one, and where each of the others was. A
crash in code that is right is often another thread's doing - it closed or
freed what this one was reading - and the crashed thread alone then shows only
the victim (the names and numbers are made up):

```
Crashed on a background thread (7304, "page worker").
Call stack:
  #0 libfreetype-6.dll+0x2C4C ft_hash_num_lookup+0x3C
  ...
  #19 libUltraCanvas.dll+0x3A1180 UltraCanvas::RenderContextCairo::DrawTextLayout+0x1C0
The interface's thread (4120) meanwhile:
  #0 libfreetype-6.dll+0x1B20 FT_Done_Face+0x40
  ...
  #17 libUltraCanvas.dll+0x39F0A0 UltraCanvas::UCTextLayout::GetLayoutExtents+0x50
Other threads: 1 at work, 11 waiting.
```

- *waiting* is a thread that stands in a system call which does nothing but
  wait: an idle worker, a lock, the message loop. Everything else is *at work*.
- *crashed in the same moment* is a thread that crashed while this report was
  being made. There is one report for all of them.
- The name is the one the thread gave itself (`SetThreadDescription`, or
  `pthread_setname_np`); most have none.
- The box has room for the interface's thread and one more: one that crashed
  too, else one at work. The `.txt` and the log list up to 64.

The other threads are looked at first of all, before the dump is written, and
still run on for the fraction of a millisecond that takes to begin: the
function a busy thread is shown in may be a few after the one that did the
harm. A thread of the reporter's own, which waits from the start of the
program, stops them one at a time and lets each go on at once; after three
seconds the report goes on with what it has, so a thread stopped while it held
a lock cannot hold up the report.

**A program that ended itself.** `abort()` is no fault, so there is no address
to name; the report gives the reason instead, and the call stack the way there
(the names and numbers are made up):

```
MyApp crashed: the program ended itself (abort). Windows 11 (10.0 build 26200)
Reason: a C++ exception that nothing could catch: std::bad_alloc
Crashed on a background thread (7304).
Call stack:
  #0 libUltraCanvas.dll+0x3A71C4 UltraCanvas::(anonymous namespace)::AbortReporter+0x34
  #1 ucrtbase.dll+0x220BD raise+0xED
  #2 ucrtbase.dll+0x25DCF abort+0x1F
  ...
  #9 libUltraCanvas.dll+0x12F0A2 UltraCanvas::UltraCanvasExample::Load+0x5B2
Memory: 7912 MB in use by the program; 24102 of 24410 MB by all
```

Everything that ends in `abort()` arrives here:

- a C++ exception that nothing catches - on a worker thread, or leaving a
  destructor or a `noexcept` function. The reason is the exception's text.
- a `std::thread` destroyed while it still runs, a failed `assert()`, a pure
  virtual call.
- a GLib fatal error. A block of memory GLib (and with it libvips and Pango)
  cannot get is one.

`HEAP_CORRUPTION` (0xC0000374) is the other end Windows makes without asking
the filter: the program wrote outside a block of memory or freed one twice.
The call stack names the code that noticed, which is rarely the code that did
it.

The *Memory* line is in every report: what the program had committed, and what
all programs had of what the system can give. The second pair close together
means the system had run out, which ends several programs in the same moment.

Up to version 1.2.1 of the reporter these ends closed the window with no
message, no log line and no dump. A stack overflow could do the same: its
report runs on what is left of the exhausted stack, which Windows keeps to a
few kilobytes unless asked for more. The interface's thread now asks for
128 KB; any other thread has Windows' own reserve, so its stack overflow may
go unreported.
`CrashReporterTest` crashes a program in each of these ways on the Windows CI
rows, with other threads at work, waiting and crashing beside it.

**The crash dump.** The reporter writes a minidump before it shows the
message box, and beside it the report as text, with every thread. The box
names both files:

```
Crash dump: C:\Users\me\AppData\Local\UltraCanvas\CrashDumps\UltraFiler-20261001-143052-4120.dmp
This report with every thread: C:\Users\me\AppData\Local\UltraCanvas\CrashDumps\UltraFiler-20261001-143052-4120.txt
Attach both to the bug report.
```

The `.txt` is a few kilobytes and holds no memory of the program, only the
names of functions, modules and files; it is written even when the dump
failed.

That is `%LOCALAPPDATA%\UltraCanvas\CrashDumps\<app>-<date>-<time>-<pid>.dmp`
— paste `%LOCALAPPDATA%\UltraCanvas\CrashDumps` into Explorer's address bar
to get there. The dump holds every thread's stack, the module list with
versions, the memory the stacks point at and the modules' globals, which is
what a debugger needs to say *where* the crash was and *how it got there*,
and it is written with `MiniDumpWriteDump` from the `dbghelp.dll` every
Windows ships (resolved at startup, since a crash handler can load nothing).
Expect a few to a few tens of megabytes; a full memory dump is deliberately
not taken.

A second process writes it: the program starts itself once more with
`--ultracanvas-write-crash-dump ...`, and that process writes the dump while
it is still loading, before any code of the application runs, and ends. It
opens no window and writes only dumps of its own program. When it meets the
crashed program in the middle of loading a library it tries again, up to 20
times; if that fails too, the report is written without a dump. Up to version
1.3.0 of the reporter the crashed program wrote the dump itself, which stops
its other threads; when one of them was just allocating memory or loading a
library, the program hung with an empty dump instead of ending. It still
writes it itself where no second process can be started.

To read one: open it in WinDbg (`File → Open Crash Dump`, then
`!analyze -v`; `.ecxr` and `k` for the faulting stack), or in Visual Studio
(`File → Open`, *Debug with Native Only*). With the matching `.pdb` or the
unstripped build beside it the stack has names; without them it still has
the module and the offset of every frame, which `objdump` or `llvm-symbolizer`
on the shipped binary turns into source lines.

Two variables adjust it:

| Variable | Effect |
|---|---|
| `ULTRACANVAS_CRASH_DUMP_DIR` | Another folder for the dumps (created if missing). |
| `ULTRACANVAS_NO_CRASH_DUMP=1` | Write no dump and no text - a test runner, a process that must not leave files behind. |

Windows' own dumps are a separate mechanism and off by default for a desktop
program: Windows Error Reporting only keeps a `Report.wer` (the exception code
and the faulting module, no stack) under `%LOCALAPPDATA%\Microsoft\Windows\WER\ReportArchive`,
and **Event Viewer → Windows Logs → Application** records the same two facts
as an *Application Error* event. A second dump from Windows itself, for a
crash the reporter could not see (one in the loader, one before
`InstallWindowsCrashReporter` ran, or a direct `__fastfail`), needs the LocalDumps registry key:

```
reg add "HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\UltraFiler.exe" /v DumpFolder /t REG_EXPAND_SZ /d "%LOCALAPPDATA%\CrashDumps" /f
reg add "HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\UltraFiler.exe" /v DumpType /t REG_DWORD /d 2 /f
```

(from an administrator prompt; `DumpType` 2 is a full dump, 1 a mini dump).
Those land in `%LOCALAPPDATA%\CrashDumps\UltraFiler.exe.<pid>.dmp`.

**No log at all.** The process died before any UltraCanvas code ran, so the
problem is the loader, not the application. Go to the exit code and to
**Event Viewer → Windows Logs → Application**, which records an entry naming
the executable and the failing module. If there is no exit code either —
Windows showed *"This app can't run on your PC"* instead of starting anything —
see [that section](#this-app-cant-run-on-your-pc): the file itself is being
rejected, and the launchers' header check says why.

**A log file that exists but is empty.** Worth separating from the case above:
creating the file *succeeded*, so the process ran far enough to open one. That
rules out a loader failure, a missing DLL and a policy block — all of which
kill the process before it can touch the filesystem. Either the binary predates
0.3.80 and does not honour `ULTRACANVAS_DEBUG_LOG` (the file is then the
application's own log, opened and never flushed), or the process stopped
between opening it and the first flushed line. Go to the next section.

## "This app can't run on your PC"

A blue dialog from Windows itself — *This app can't run on your PC. To find a
version for your PC, check with the software publisher.* (in Thai
*โปรแกรมนี้ไม่สามารถทำงานในพีซีของคุณได้*, in German *Diese App kann auf dem PC
nicht ausgeführt werden*) — is a different failure from everything else in this
document. It is `CreateProcess` failing with `ERROR_BAD_EXE_FORMAT` (193) or
`ERROR_EXE_MACHINE_TYPE_MISMATCH` (216): Windows read the file's PE header,
decided it cannot map it, and **never created a process**. So there is no exit
code, no crash, no event-log entry, no framework log and no DLL involved — the
executable itself is what Windows rejects, and every executable in the package
is rejected the same way. Nothing the application does at run time can cause
it, and neither can a missing DLL (that is `0xC0000135`) or a mismatched one
(`0xC000007B`, which shows a different dialog naming the application).

The header can be wrong in only a few ways, and all of them are visible without
running anything:

1. **Built for another CPU architecture.** CI produces an `x86_64` and an
   `arm64` Windows package from the same sources; the file lists are identical
   and only the PE header differs. The arm64 package on an ordinary x64 PC
   gives exactly this dialog for every `.exe` in it. (The reverse — the x86_64
   package on an ARM64 machine — runs under emulation on Windows 11 and gives
   this dialog on Windows 10, which cannot emulate x64.) Check the name of the
   ZIP you downloaded: `UltraCanvas-Windows-<version>-x86_64.zip` is the one for an
   Intel/AMD machine.
2. **A truncated or empty file.** A download that stopped early, or an
   extraction that gave up part-way (some tools stop silently on a long path
   or a name with characters they cannot handle), leaves an `.exe` whose
   header parses but whose sections run past the end of the file. Windows
   treats that as a bad format. A 0-byte file is the extreme case.
3. **A subsystem version newer than the installed Windows.** Not something
   the MinGW toolchain produces on its own (it links 5.02 or 6.00), but it is
   the check the loader makes, so the scripts make it too.

Both launchers now read the header before they do anything else and name the
reason:

```
=== Executable header ===
Built for   : ARM64 (PE32+), GUI subsystem 6.00, 11 sections
File size   : 21843456 bytes

[X] Windows will refuse to start this file with "This app can't run on your PC"
    (ERROR_BAD_EXE_FORMAT). It never becomes a process, so there is no exit
    code, no event-log entry and no log to read. The reason:
    - this executable is built for ARM64 but this machine is x64. It is the
      arm64 package; the one for this PC is the x86_64 package
      (UltraCanvas-Windows-<version>-x86_64.zip).
```

`uc-diagnose.ps1 -CheckOnly .\UltraFiler.exe` does only this check (and the
[DLL-name check](#entry-point-not-found-in-a-windows-dll)) and exits
0 or 1; `uc-diagnose.bat` runs it automatically before launching.

**Why an older package "still works".** A report of the shape "0.3.109 starts,
the current build shows this dialog" sounds like a regression in the sources,
and the first instinct is to diff the two builds. Diff the two *files* first:
if the working one is x64 and the failing one ARM64, or the failing one is
shorter than its section table says, the sources were never involved. The
build itself guards against shipping such a file — `package-win.sh` runs
`scripts/verify-pe.sh` over every `.exe` and `.dll` before zipping and fails
the package if any is built for the wrong architecture, truncated, or has a
header Windows would not load — so a package that CI published contains
correct files, and what arrived on the machine is what to look at.

## ILLEGAL_INSTRUCTION: built for a CPU this machine is not

```
Ladybird crashed: exception 0xC000001D (ILLEGAL_INSTRUCTION (binary uses CPU
instructions this machine lacks)) at 0x00007FF8355D3793 in
C:\...\Ladybird\bin\lagom-gfx.dll. Windows 11 (10.0 build 26200)
This CPU: AMD Ryzen 5 5500U with Radeon Graphics (x86-64-v3) [SSE4.2 AVX AVX2
FMA BMI2 AES SHA]
Bytes at the fault: C4 E3 F9 CE 05 83 D1 03 00 00 C5 F9 D7 C0 3D FF
The binary was built for a CPU this one is not. Rebuild it with
-march=x86-64-v3 instead of -march=native (or /arch:AVX*). ...
```

Nothing is wrong with the code at that address. The compiler emitted an
instruction the machine will not execute, and the loader was happy to map it —
the fault only happens when execution reaches it. Which is why this crash tends
to land in a *graphics* or *image* library: those are where the vector code is.

The reporter prints four things that settle it between them:

- **the module** — which library was compiled too aggressively;
- **the x86-64 level** — the highest psABI microarchitecture level this machine
  satisfies. It is the actionable number, because `-march=x86-64-v<N>` means
  exactly that set: a build targeting it is guaranteed to run here;
- **the feature list** — read from CPUID, covering the extensions that actually
  break a `-march=native` build;
- **the bytes at the fault** — enough to identify the instruction.

### Reading the bytes

Do not stop at the prefix. `62` is EVEX and does imply AVX-512, but `C4`/`C5`
is VEX, which encodes far more than AVX and AVX2 — GFNI, VAES, VPCLMULQDQ and
BMI are all VEX-encoded. **A CPU can have every feature in the list and still
refuse a VEX instruction.** Decode it rather than guessing; any disassembler
will take raw bytes:

```sh
printf 'C4E3F9CE0583D1030000C5F9D7C0' | ... > f.bin   # bytes, hex, no spaces
objdump -D -b binary -m i386:x86-64 -M intel f.bin
```

The example above decodes to `vgf2p8affineqb xmm0, xmm0, [rip+0x3d183], 0` —
a **GFNI** instruction, on a CPU whose list says `AVX2` and does not say `GFNI`.
That is the whole bug, and reading `C4` as "AVX2, which this CPU has" would have
sent you looking in the wrong place.

### The three causes

1. **The build machine had a newer CPU than the target.** `-march=native` bakes
   in whatever the *builder's* processor supported. Build with the level the
   reporter names instead. Never ship `-march=native` binaries.
2. **An opt-in extension outside every `-march` level.** GFNI, VAES, VPCLMULQDQ
   and SHA belong to *no* `x86-64-v1..v4` level — no `-march=x86-64-vN` will
   ever emit them, and nothing but `-march=native` (or an explicit `-mgfni` and
   friends) picks them up. This is the nastiest version of the bug, because the
   target CPU can be modern and fully AVX2-capable and still fault. AMD added
   GFNI in Zen 4; Intel in Ice Lake and Tremont. A Zen 2 or Zen 3 laptop chip
   has AVX2 and no GFNI.
3. **The binary is x64 running under emulation on an ARM64 machine.** The
   reporter appends `EMULATED: x64 image on a ARM64 machine` when it detects
   this (via `IsWow64Process2`). Windows on ARM emulates a *subset* of x86:
   AVX-512 is not available at all, and AVX/AVX2 only on recent builds. The fix
   is to ship a native ARM64 build; lowering the baseline only helps if the
   emulator covers what is left.

Picking a level: `-march=x86-64-v2` (SSE4.2, POPCNT) runs on anything that runs
Windows 10 or 11. `-march=x86-64-v3` adds AVX2, FMA and BMI2 — good performance,
but it excludes pre-2015 hardware, some current low-power parts and many virtual
machines. `v4` requires AVX-512 and is not a sensible shipping target. When in
doubt ship `v2`; when the reporter says `v3`, `v3` is safe *for that machine*.

**This is the failure most likely to be misread as an operating-system
problem.** "Works on Windows 10, crashes on Windows 11" is what you observe when
the two machines also differ in CPU — which they usually do, because the
Windows 11 machine is a different box. The OS is a coincidence; the instruction
set is the cause. The banner's `cpu` line records this on every start, so
comparing two machines is a diff of two log files rather than a guess.

## Alive but no window

If `uc-diagnose.ps1` reports the process is still running after 20 seconds with
no window, nothing crashed. There is no exit code to read and there will be no
event-log entry — their absence is evidence, not a dead end. The process is
blocked, or spinning, before it gets as far as creating a window.

The CPU time the script prints splits the two cases:

- **Near zero and not growing** — blocked on a wait that never completes.
- **Climbing steadily** — spinning in the event loop.

For an application that merely *uses* UltraCanvas, suspect its own startup
work. For an application that **embeds** UltraCanvas and drives it from its own
event loop — a browser, an editor host, anything with helper processes — the
usual cause is the event loop not servicing something the application is
waiting on.

The specific case to check first is file-descriptor watches.
`UltraCanvasApplicationBase::AddFdWatch()` lets a host register sockets (IPC to
a content or helper process, most often) so the toolkit's own wait services
them, instead of the host needing a second event loop. A platform backend that
does not fold those descriptors into its native wait leaves every registered
callback unfired: the host sits waiting for an IPC reply that the loop is never
going to deliver, and no window is ever created. From the outside that is
indistinguishable from a hang.

Both backends now do this — Linux through the `select()` in
`CollectAndProcessNativeEvents()`, Windows through
`UltraCanvasWindowsApplication::PollAndServiceFdWatches()`, which polls the
registered Winsock sockets around the `MsgWaitForMultipleObjectsEx` wait and
bounds that wait so level-triggered readiness is picked up promptly. **The
Windows side arrived in 0.3.81; before that the Windows loop ignored fd-watches
entirely while Linux honoured them.** A host built against an older Windows
UltraCanvas will hang exactly as described here, and the same host will run on
Linux, which makes the bug look like a platform difference in the host rather
than a missing piece of the backend.

So: if a host application hangs before its first window on Windows, check what
it is built against before looking anywhere else.

## Slow to start, or a window that stays black

A window is never shown black on Windows: `Show()` draws its first frame
before the window appears (`UltraCanvasWindowBase::RenderBeforeShow()`, the
layout and paint of `UpdateAndRender()` for a window not yet shown), and a
window's surface starts in its `backgroundColor`. Before, `Show()` painted the
window from a surface nothing had been drawn into - zeros, black - and the
content came with the event loop's first frame. So what remains to find is
why the window is late, and an application can help itself by doing before
`Show()` only what its first frame shows, and the rest after it (UltraMail's
`FinishStartup`).

Nor does a cold font cache hold the first window any longer. The generated
`fonts.conf` names `C:\Windows\Fonts` and the user's font folder; with a cold
fontconfig cache (the first start on a computer, after Windows changed its
fonts, after the cache was cleaned) fontconfig opens every font file in them
before any text can be laid out - many seconds. So fontconfig starts with the
bundled fonts alone (`fonts-startup.conf`) and the full set (`fonts.conf`) is
scanned on a thread. `LoadBundledFontsNative()` waits up to 400 ms for it
(`AdoptSystemFontsWithin`): a warm cache ends well within that, and the full
set is used from the start. Otherwise the application starts with the bundled
fonts and Windows' symbol fonts (Segoe UI Symbol, Segoe UI Emoji and Cambria
Math, for the UI's marks, emoji and mathematical symbols), and every window
switches to the full set when the scan ends - laid out and drawn again
(`RefreshAfterFontChange()`), so a character the start's fonts lacked does not
stay a box. `GetSystemFontScanStatus()` says which happened, and
`SetSystemFontsSwitchedHandler()` hears of the switch.

The font folders are named by path (`GenerateWindowsFontFoldersConfig()`:
`%SystemRoot%\fonts`, `%LOCALAPPDATA%\Microsoft\Windows\Fonts` and
fontconfig's cache folder), not by fontconfig's keywords (`WINDOWSFONTDIR` and
the others): how a fontconfig resolves those in a config read from memory has
changed between versions, and one it cannot resolve failed the whole config -
the system fonts were then never loaded. Once the full set is in use,
`FONTCONFIG_FILE` names its `fonts.conf`, so a reload of fontconfig's
configuration by any library reads the full set rather than the start's
bundled fonts alone. A set with folders of its own but without Windows' (a
`fonts.conf` beside the program) gets them added.

Named is not read: fontconfig keeps a cache of each folder and trusts it as
long as the folder's time stamp is unchanged, and `C:\Windows\Fonts` seldom
changes - a cache that once came out empty (a scan that failed, another
program's fontconfig writing to the same cache folder) left every later start
with the bundled fonts alone. So the scan counts the fonts it has from the
Windows font folder; with none while the folder holds font files, it reads the
folder again past its cache (`FcDirCacheUnlink`, a new build), and as a last
resort adds its files one by one. An error in one element of the scan's
configuration no longer discards the rest of it.

The debug log (`ULTRACANVAS_DEBUG_LOG`) says how it went:

- "UltraCanvas: N system and M application font files, K of them from the
  Windows font folder (C:/WINDOWS/fonts), which is named" - at the start;
  "named when the scan ends" while the scan still runs.
- "UltraCanvas: the system font scan has K fonts from C:/WINDOWS/fonts (F font
  files there)", and when K was 0, "... read again past its cache: K fonts"
  or "... added file by file: K fonts".
- "UltraCanvas: the font set in use has K fonts from C:/WINDOWS/fonts" after
  the windows switched to the full set.

Text goes through Pango's fontconfig font map on every thread: the main
thread's is made in `LoadBundledFontsNative()`, and `PANGOCAIRO_BACKEND=fc` is
set once it exists, so a worker thread (or libvips and librsvg laying out
text) gets one too rather than Pango's Win32 map, which never reads fontconfig
and draws a box for any character its font lacks. The debug log
(`ULTRACANVAS_DEBUG_LOG`) names the map: "UltraCanvas: text font map
PangoCairoFcFontMap ...".

One thread at a time is in the text engine. A font map belongs to its thread,
the font files under it do not: cairo keeps ten of them open for the whole
process, and to open another it closes one without making sure that no other
thread is about to read it. An application that drew text on two threads with
more than ten font files between them - a file dialog's thumbnails next to its
labels - could end in an access violation inside `libfreetype-6.dll`, below
`FT_Load_Glyph` and `cairo_scaled_font_glyph_extents`, with a different
function on top from one crash to the next. `TextEngineLock`
(`libspecific/Cairo/TextEngineLock.h`) is held around every layout, drawing
and release of text, and the UI thread goes before the others. Code that calls
Pango, or draws text through cairo or librsvg, without going through
`IRenderContext` and `ITextLayout` has to hold it too.

An application that starts but takes ten seconds to show anything - its
console window alone on screen, or nothing - spends that time in one of
three places: the framework's own initialisation, the application's start-up
work, or the first frame. Two hooks tell them apart without a profiler; both
work on every platform and in Release builds.

**`UltraCanvasApplicationBase::GetStartupTimings()`** lists each step of
`Initialize()` with its time, in the order they ran: `fontconfig setup`,
`image subsystem`, `native backend`, `bundled and system fonts` (on Windows
the scan of the system font folder, which takes seconds when fontconfig has
to rebuild its cache), `clipboard`, `default window icon`. The same lines go to
`debugOutput` ("UltraCanvas: startup step ... took N ms"), so
`ULTRACANVAS_DEBUG_LOG` shows them too.

**`UltraCanvasWindowBase::onFrameRendered`** is called after every frame that
laid out or painted something, with a `WindowFrameTiming`: `layoutMs`
(measure and arrange; 0 when the layout was still valid), `paintMs` (the
elements in the dirty rectangles, and popups), `compositeMs` (popups, caret
and tooltip onto the native surface), `dirtyRects` and `laidOut`. While it is
unset nothing is timed.

```cpp
#include "UltraCanvasApplication.h"
#include <iostream>

int main() {
    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("MyApp")) return 1;
    for (const auto& step : app.GetStartupTimings())
        std::cerr << "startup step " << step.stage << ": " << step.ms << " ms\n";

    UltraCanvas::WindowConfig config;
    auto window = UltraCanvas::CreateWindow(config);
    window->onFrameRendered = [](const UltraCanvas::WindowFrameTiming& frame) {
        const double total = frame.layoutMs + frame.paintMs + frame.compositeMs;
        if (total >= 100)
            std::cerr << "slow frame: layout " << frame.layoutMs << " ms, painting "
                      << frame.paintMs << " ms\n";
    };
    window->Show();
    app.Run();
}
```

UltraMail prints both, with its own steps, in its timing trace
(`Apps/UltraMail/engine/UltraMailTrace.h`, `Docs/UltraMail/CHANGELOG.md`
0.10.35).

## "Windows cannot access the specified device, path, or file"

Explorer shows this dialog (Thai: *Windows ไม่สามารถเข้าถึงอุปกรณ์ เส้นทาง หรือแฟ้มที่ระบุได้*)
with the full path of the executable as its title. Unlike the other failures
on this page, it comes from Explorer before the process exists. No log is
written and `uc-diagnose.bat` has nothing to show. In 0.9.70 it was reported
for `UltraCleaner.exe` and `UltraNetMonitor.exe` while UltraFiler, from the
same folder, started normally.

Almost every time, endpoint protection is the cause. Microsoft Defender or a
third-party product has quarantined or blocked the file, often at the moment
it was launched. These two are exactly what behaviour heuristics look for in
an unsigned binary: a tool that deletes files in bulk, and a tool that lists
every process's sockets. See also item 3 of the next section.

1. Check that the file still exists. If the `.exe` is gone from the folder,
   it was quarantined.
2. Windows Security → Virus & threat protection → *Protection history*
   names the file and the detection. Restore it and add an exclusion for
   the folder, or check the quarantine log of whatever AV product is
   installed.
3. Clear Mark of the Web for the whole unpacked folder:
   `Get-ChildItem -Recurse . | Unblock-File`.
4. Rule out a damaged extraction by extracting the ZIP again with Explorer
   or 7-Zip, into a folder under the user's profile.

What fixes this for good is Authenticode-signing every executable with a
certificate from a trusted CA. `package-win.sh` signs only `Texter.exe` and
`UltraCanvasDemo.exe`, only when run without `--no-sign`, and CI always
passes `--no-sign`. The PowerShell signing scripts can create only a
self-signed certificate, which does not help against AV or SmartScreen.

## A crash at start, or "from another build", beside other programs' DLLs

A program is compiled against the framework's headers - the size of every
class, the place of every member - and runs against the `libUltraCanvas.dll`
Windows finds first, which is the one beside the `.exe`. A folder that
collects programs from several packages keeps one DLL for all of them, from
whichever was copied last. While every function a program names is still in
that DLL the loader says nothing, and the program crashed at its first call
whose classes had changed: *"ChatCube crashed: exception 0xC0000005 ...
ChatCube.exe+0x1463D"*, with nothing that points at the DLL.

Every Windows program that links the framework now checks before `main()`
- before its own static objects - that the DLL reports the version it was
built for (`UltraCanvas_LibraryVersion()`, plain C, so it can be asked
whatever the classes look like). When it does not, the program says so and
exits with `0xC0000139`:

```
ChatCube.exe cannot start: the UltraCanvas library it loaded is from another build.

Loaded: C:\Users\me\Downloads\ULTRA OS Apps\libUltraCanvas.dll (version 0.9.380)
Needed: version 0.9.402
```

A DLL from before the check reads *"an older version, which does not report
its number"*. When the DLL's folder carries `UltraCanvas-Package.ini` - every
package does, naming its product, version and architecture - a line says which
package filled it: *"That folder holds the UltraCanvas 0.9.380 package
(x86_64)."* The cure is the same either way: keep each program with the
DLLs it was shipped with - unpack every package into a folder of its own - or
copy the DLLs of the newest package over the folder's. The check is compiled
into each program from `OS/MSWindows/AppEntry/UltraCanvasWindowsLibraryCheck.cpp`
through a wrapper the build writes (an `INTERFACE` source of the core, for
executables only), so an application's CMake needs nothing for it; with
`ULTRACANVAS_NO_ERROR_DIALOG=1` the text goes to stderr instead of a box.

Two things keep packages apart in the first place. The ZIP (`package-win.sh`)
holds one folder named after it - `UltraCanvas-Windows-<version>-<arch>\` - instead
of the files themselves, so extracting it into a folder of programs makes a
folder of its own. And the installer's folder page reads the marker: a folder
that holds `libUltraCanvas.dll` or `libVideoFX.dll` from another version or
another package (or without a marker) gets a question before anything is
copied - *"This folder already holds UltraCanvas 0.9.380 (x86_64) ... Install
into this folder anyway?"*, *No* by default. Its own earlier installation and a
folder holding this very version are updates and pass without one.

The same check covers every framework DLL that says which build it is:
`libVideoFX.dll`, and VirtualFS when it is built as a DLL of its own (by
default it is inside `libUltraCanvas.dll`). Their versions are not bumped for
every change, so they answer a **build id** instead - the version and a hash of
their public headers, `0.16.0+da8e16e4d19c` - which changes whenever a class a
program compiles against does, and not with line endings. A framework library
added as a DLL gets the same with one call after its `add_library`:

```cmake
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/UltraCanvasLibraryBuildId.cmake" OPTIONAL)
if(COMMAND ultracanvas_library_build_id)
    ultracanvas_library_build_id(MyLib "MyLib" "${PROJECT_VERSION}"
                                 "${CMAKE_CURRENT_SOURCE_DIR}/include" MyLib_LibraryBuild)
endif()
```

The hash is taken when CMake configures: a header edited without a reconfigure
keeps the old id on both sides, so nothing is refused that should not be, and
a packaging build always configures afresh. Third-party DLLs - the C++
runtime, cairo, FFmpeg and the rest - are not checked; the same cure applies to
them.

## "Entry point not found" in a Windows DLL

While the application is running - not at start - a box titled with the
executable's name says *The procedure entry point `WNetGetConnectionW` could
not be located in the dynamic link library `C:\WINDOWS\SYSTEM32\pcacli.dll`*
(German: *Der Prozedureinsprungpunkt ... wurde in der DLL ... nicht
gefunden*). In UltraFiler it appeared right after the UAC consent prompt of
"Delete as administrator" (0.9.92), and earlier on a double-click that opened
a picture in Photos, naming `daxexec.dll` (0.9.83). Both are the same bug.

The DLL named is the *importer*: a Windows component that the shell loaded
into our process and that imports `WNetGetConnectionW` from `MPR.dll`. That
import failed because the process already held a module called `mpr.dll` -
ImageMagick's coder for its `MPR:` pseudo-format, shipped as
`lib\ImageMagick-*\modules-Q16HDRI\coders\mpr.dll`. ImageMagick loads every
coder the first time libvips asks it whether it recognises a file, and the
Windows loader keys the modules of a process by base name: a later import of
`MPR.dll` by name is answered with the module already loaded under that name,
wherever it came from, and the coder has no `WNetGetConnectionW` to offer.
Explorer never shows the box because Explorer never loads that coder.

`package-win.sh` lets no coder into the package under such a name. `mpr.dll`
and `url.dll` are pseudo-formats of no use here and are dropped, with their
`.la` files. A real format whose name collides - `dpx.dll` (SMPTE DPX) and
`vid.dll` on Windows 10 and 11, plus whatever else the packaging machine's
`System32` turns up - ships as `<name>-coder.dll`, and its `.la` is rewritten
to point there: ImageMagick opens a coder through the `.la` (`dlname=` names
the file to load), so the rename costs it nothing, and the process holds a
module called `dpx-coder.dll`, a name no system DLL has. The build then refuses
a package that carries a system DLL's name anywhere.

A package already extracted repairs itself: before the image subsystem
starts, the application applies the same two rules to its own coder folder
(`UltraCanvasCoderModuleRepair`, see
[`UltraCanvasCoderModuleRepair.md`](UltraCanvasCoderModuleRepair.md)) and
logs every file it deleted or renamed. That also covers a newer package
extracted over an older folder, which keeps the old coders. Only a folder the
process cannot write is left as it is; `uc-diagnose.ps1 -CheckOnly` lists
such files under *DLLs named like Windows system DLLs*, and deleting them
(with the `.la` beside each) by hand fixes that installation.

The general rule for anyone adding a DLL to the package: **no DLL may carry
the base name of a Windows system DLL**, in a subdirectory or not. A plug-in
loaded by full path is affected exactly like one next to the executable - the
name is what the loader matches on.

## Windows 11 differences worth checking first

Nothing in `UltraCanvas/OS/MSWindows/` branches on the Windows version — the
DPI entry point is resolved dynamically and everything else is version-neutral
— so a Windows-11-only failure is almost always environmental. In rough order
of how often they bite:

1. **Smart App Control.** Windows 11 only, on by default on clean installs,
   and it blocks unsigned or unrecognised executables *without a dialog* —
   the exact reported symptom. Check Windows Security → App & browser control
   → Smart App Control; if it is On, switch it Off and try again. The
   long-term fix is Authenticode signing (see `SignUltraDemo.ps1`).
2. **Mark of the Web.** Files extracted from a downloaded ZIP carry a
   `Zone.Identifier` stream that Windows 11 enforces much harder than Windows
   10. Clear it for the whole folder:
   `Get-ChildItem -Recurse .\Ladybird | Unblock-File`.
3. **Endpoint protection.** Behaviour-based heuristics quarantine unsigned
   binaries that open sockets or load plug-in DLLs — the reason
   `package-win.sh` refuses to ship the test and diagnostic executables at all.
   Check the AV product's quarantine log.
4. **A different CPU, not a different Windows.** The Windows 11 machine is
   usually also different hardware. Exception `0xC000001D`
   (`ILLEGAL_INSTRUCTION`) means the binary uses instructions this CPU does not
   have — see [ILLEGAL_INSTRUCTION](#illegal_instruction-built-for-a-cpu-this-machine-is-not)
   above, which is the most common real cause of a "works on 10, not on 11"
   report and has nothing to do with the OS version.
5. **A different GPU driver.** OpenGL surfaces go through WGL
   (`GLContextManagerWGL_MSWindows.cpp`), which needs a vendor driver for a
   3.x core context; Microsoft's fallback renderer only offers OpenGL 1.1.
   This is logged, not fatal, but it is worth ruling out on a VM or a machine
   running on the Microsoft Basic Display Adapter.

## Still running after its window closed

A program whose last window has closed ends its main loop and shuts down. If
something in that shutdown waits for ever - a thread joined that never
finishes, a lock nobody gives back - the process stays: no window, no
taskbar button, still in Task Manager, still holding its files. A
single-instance application then answers every new start with *"<App> is
already running"*, because the old copy holds the lock.

The **exit watchdog** ends that. When the main loop has ended,
`UltraCanvasWindowsApplication` arms it (`ArmWindowsExitWatchdog()`); if the
process is still there ten seconds later, it writes where the main thread
stood and ends the process with exit code 124. The report goes to the
`ULTRACANVAS_DEBUG_LOG` file when one is set, and always to the crash-dump
folder, beside a minidump of every thread:

```
%LOCALAPPDATA%\UltraCanvas\CrashDumps\UltraFiler-exit-20261025-090836-264.txt
%LOCALAPPDATA%\UltraCanvas\CrashDumps\UltraFiler-exit-20261025-090836-264.dmp
```

```
UltraFiler was still running 10 s after its main loop ended (its last window had
closed), so it has been ended. Windows 11 (10.0 build 26200)
Main thread:
  #0 ntdll.dll+0x55624 NtWaitForMultipleObjects+0x14
  #1 kernelbase.dll+0x74374 WaitForSingleObject+0x34
  #2 UltraFiler.exe+0x3D66C pthread_join+0xBC
  #3 UltraFiler.exe+0xD0FB7 std::thread::join+0x17
  #4 UltraFiler.exe+0x167D UltraCanvas::UltraFilerWindow::~UltraFilerWindow+0xD
```

The frames are named as in a crash report (see *Where in our code* above), so
the `.txt` alone says which step of the shutdown never finished; attach it,
and the `.dmp`, to the bug report. A single-instance start keeps trying for
fifteen seconds, longer than the watchdog's ten, so a start made just after
the close opens once the old copy has been ended.

`ULTRACANVAS_EXIT_WATCHDOG_SECONDS` sets the wait in whole seconds; `0` arms
no watchdog. The watchdog cannot act once `ExitProcess` has begun (Windows
kills every other thread, the watchdog with them), which is why code that runs
then - a DLL's at-exit handlers, at `DLL_PROCESS_DETACH` - must not wait on
anything: UltraMessage's at-exit shutdown does nothing at that point for that
reason.

## Exit codes

`uc-diagnose.bat` decodes these; the table is here for the cases where you run
the executable yourself. `cmd` reports an NTSTATUS as a signed 32-bit integer,
which is why the decimal column looks the way it does.

| Hex | Decimal | Meaning |
|---|---|---|
| `0xC0000135` | -1073741515 | `STATUS_DLL_NOT_FOUND` — a required DLL is missing from the package. |
| `0xC0000139` | -1073741511 | `STATUS_ENTRYPOINT_NOT_FOUND` — a DLL was found but is the wrong version; usually an older copy earlier on `PATH`, or beside the `.exe` from another package. Also what a program exits with when `libUltraCanvas.dll` is not the version it was built for (see *A crash at start ... beside other programs' DLLs*). |
| `0xC0000142` | -1073741502 | `STATUS_DLL_INIT_FAILED` — a DLL loaded but its initialiser failed. |
| `0xC000007B` | -1073741701 | `STATUS_INVALID_IMAGE_FORMAT` — 32/64-bit mismatch between the EXE and a DLL. |
| `0xC0000005` | -1073741819 | `ACCESS_VIOLATION` — crash; the log names the faulting module. |
| `0xC000001D` | -1073741795 | `ILLEGAL_INSTRUCTION` — binary built for a CPU this machine is not. |
| `0xC00000FD` | -1073741571 | `STATUS_STACK_OVERFLOW`. |
| `0xC0000409` | -1073740791 | `STATUS_STACK_BUFFER_OVERRUN` — a security check aborted the process. |
| `0xC0000022` | -1073741790 | `STATUS_ACCESS_DENIED` — something refused to let the process run. On Windows 11, suspect Smart App Control first. |
| `0x7C` | 124 | Ended by the exit watchdog: still running ten seconds after its main loop ended. The `-exit-*.txt` beside the dump says where it stood (see *Still running after its window closed*). |

## Writing a launcher that does not hide failures

A launcher may legitimately want the detached, no-console behaviour — that is
what a desktop shortcut should do. It should not be the *only* way to start the
application. Ship both: the quiet launcher for normal use, and
`uc-diagnose.bat` beside it. If you write your own, the two rules are

- run the executable directly (`"%HERE%bin\App.exe" %*`) rather than through
  `start` whenever you want the exit code, and
- set `ULTRACANVAS_DEBUG_LOG` to a writable path so a failure leaves a trace
  even when the window never appears.

`FONTCONFIG_FILE` needs no launcher help. The framework calls
`SetupBundledFontconfig()` before anything touches fontconfig; it checks
whether the configured file actually exists and writes a working one into
`%LOCALAPPDATA%\UltraCanvas\fontconfig` when it does not — including when a
launcher points the variable at a path that was never packaged.

## API

Declared in `UltraCanvas/include/UltraCanvasDebug.h`:

```cpp
bool IsDebugOutputEnabled();                     // is anything reaching a sink?
void SetDebugOutputFile(const std::string& path); // redirect; "" returns to stderr
void SetDebugOutputEnabled(bool enabled);
```

Declared in `UltraCanvas/include/UltraCanvasApplication.h` and
`UltraCanvasWindow.h` (every platform; see *Slow to start* above):

```cpp
void UltraCanvasWindowBase::RenderBeforeShow();   // a backend's Show() draws the first frame first
bool AdoptSystemFontsWithin(int waitMs);           // Windows: the background font scan, if it ends in time
SystemFontScanStatus GetSystemFontScanStatus();    // started, finished, succeeded, adoptedAtStart, ms
void SetSystemFontsSwitchedHandler(std::function<void(const SystemFontScanStatus&)> handler);
struct StartupStageTiming { std::string stage; double ms; };
const std::vector<StartupStageTiming>& UltraCanvasApplicationBase::GetStartupTimings() const;

struct WindowFrameTiming { double layoutMs, paintMs, compositeMs; int dirtyRects; bool laidOut; };
std::function<void(const WindowFrameTiming&)> UltraCanvasWindowBase::onFrameRendered;
```

Declared in `UltraCanvas/OS/MSWindows/UltraCanvasWindowsDiagnostics.h`
(Windows only; called for you by `UltraCanvasWindowsApplication::InitializeNative()`):

```cpp
#include "../OS/MSWindows/UltraCanvasWindowsDiagnostics.h"   // from UltraCanvas/include

bool        AttachParentConsole();
bool        ReleaseOwnConsole();     // closes a console only this process is attached to, unless debugOutput is on
std::string GetWindowsVersionString();
void        LogWindowsStartupBanner(const std::string& appName);
void        InstallWindowsCrashReporter(const std::string& appName);   // the filter, abort(), a corrupted heap: the log line, the minidump, the box
void        ReportWindowsStartupFailure(const std::string& stage, const std::string& detail);
std::string DescribeWin32Error(unsigned long error);
void        ArmWindowsExitWatchdog();      // RunAfterMainLoop(): end the process if it does not end
void        DisarmWindowsExitWatchdog();   // InitializeNative(): initialised again
```

`InitializeNative()` attaches as the window opens, which is after `main()`
has printed `--help`, `--version` or a bad argument. A target made a GUI
program with `ultracanvas_windows_gui_app()` (`cmake/UltraCanvasWindowsGuiApp.cmake`)
therefore also gets `OS/MSWindows/AppEntry/UltraCanvasWindowsAttachConsole.cpp`
compiled in, which calls `AttachParentConsole()` before `main()`. It is part of
the executable, not of the core: a DLL's static initialisers run under the
loader lock.

### Console companions

A prompt waits for a console program and sees its exit code; for a GUI
program it does neither. An application whose command line prints - a
listing, a check, commands - is therefore made a GUI program with
`ultracanvas_windows_console_companion(MyApp)` rather than
`ultracanvas_windows_gui_app()`. That also builds `MyApp.com` beside
`MyApp.exe` from `OS/MSWindows/AppEntry/UltraCanvasConsoleCompanion.cpp`: a
small console program that starts the `.exe` with its own command line, waits
for it and returns its exit code. It links nothing of the framework and its C++
runtime statically, as Visual Studio's `devenv.com` does for `devenv.exe`.

- cmd and PowerShell try `.COM` before `.EXE` (`PATHEXT`), so `MyApp --list`
  typed at a prompt, or in a batch file, runs the companion. The prompt waits,
  and `%ERRORLEVEL%` / `$LASTEXITCODE` is the application's.
- The Start menu, Explorer, a double-click and the sign-in start `MyApp.exe`:
  no console window opens.
- Typed as `MyApp.exe`, it is the GUI program, and the prompt does not wait.
- With all three standard handles on a console, the companion hands the
  `.exe` none, and the `.exe` attaches to the console before `main()`. Input
  and Ctrl+C then work as in a console program.
- With any of them redirected (`> file`, a pipe, a script capturing the
  output), the companion hands the `.exe` its three handles, and Ctrl+C ends
  it.

`ConsoleCompanionTest` (`Tests/ConsoleCompanionTest.cpp`, on the Windows CI
rows) checks both cases on real Windows. For the console case it starts itself
again in a hidden console of its own, types a line into it, reads the screen
back and presses Ctrl+C there.

An application embedding the framework in its own `WinMain` gets all of this by
calling `UltraCanvasApplication::Initialize()` as usual; nothing extra is
required.

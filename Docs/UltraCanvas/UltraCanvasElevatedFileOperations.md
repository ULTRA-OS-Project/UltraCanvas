# UltraCanvasElevatedFileOperations

<!-- doc-check: int argc; char** argv; std::string path; -->

**"Delete as administrator"** — the retry Explorer offers when a delete answers
*You need permission to perform this action*: Windows asks for consent (the
UAC prompt) and the operation runs again with administrator rights.

```cpp
#include "UltraCanvasElevatedFileOperations.h"
#include "UltraCanvasPathUtf8.h"

// 1. At the very top of main(), before any UI:
int helperExit = 0;
if (ElevatedFileOperations::RunHelperIfRequested(argc, argv, helperExit))
    return helperExit;

// 2. Where a delete fails:
std::error_code ec;
std::filesystem::remove_all(PathFromUtf8(path), ec);   // path: absolute, UTF-8
if (ec && ElevatedFileOperations::IsAvailable() &&
    ElevatedFileOperations::IsPermissionFailure(ec)) {
    auto result = ElevatedFileOperations::DeleteElevated({path});   // blocks
    if (result.outcome == ElevatedFileOperations::ElevatedOutcome::Completed &&
        result.failures.empty()) { /* gone */ }
}
```

`UltraCanvasFilerWidget` does step 2 for you: its delete-problem dialog gains a
**Delete as administrator** choice wherever step 1 has been done (see
[Delete problems](UltraCanvasFilerWidget.md#delete-problems-locked--failing-entries)).
UltraFiler does step 1 in its `main.cpp`.

## Why a second process

A running process cannot raise its own rights. What Explorer's shield button
does — and what this module does — is start **a second copy of the same
executable** through the shell's `runas` verb. Windows shows its consent prompt
on the secure desktop (nothing in the application can answer it), and on *Yes*
the copy starts elevated, sees the helper flag on its command line, deletes what
it was told to, and exits without ever creating a window.

`RunHelperIfRequested` is the host's half of that contract. Called first thing
in `main()`, it turns the elevated copy into that helper before any UI exists.
It is also what makes `IsAvailable()` true: a host that never calls it never
offers the retry, because relaunching an executable that would open a second
main window instead of deleting anything helps nobody. The DemoApp's Filer
page, for example, keeps the plain *Try again / Skip* choice.

## What it does not do

- **Change the user's rights for anything else.** The elevated process lives
  for the one operation and exits. The application itself stays a standard
  user's process.
- **Remember the consent.** Every retry asks again, exactly as Explorer does.
- **Delete anything the user did not name.** The helper takes the absolute
  paths on its command line and nothing else; a relative path is refused and
  reported, not resolved against whatever the elevated process's working
  directory happens to be. The one file it reads is one it writes — the
  report — and only after the deletes.
- **Get past a file in use.** "In use by another program" is not a
  permission problem, and on Windows it often arrives as the same *Access is
  denied*: a running program's executable, or a picture an image library
  keeps memory-mapped, refuses its delete to an administrator too.
  `IsPermissionFailure` only reads the error code, so it cannot tell. The
  widget asks [UltraCanvasFileRemoval](UltraCanvasFileRemoval.md) instead
  and offers the retry only for `FileRemovalProblem::NotPermitted`. Use that
  for a new caller as well.
- **Help when already elevated.** When the process runs as administrator and
  the system still says no (a file owned by TrustedInstaller, say), asking
  again cannot change the answer, so `IsAvailable()` is false then.

## API

| Function | Purpose |
|---|---|
| `RunHelperIfRequested(argc, argv, exitCode)` | Host side, first in `main()`. True: this process was the helper, the work is done, return `exitCode`. False: an ordinary start. Calling it at all installs the retry. |
| `IsAvailable()` | A backend exists, the helper is installed, this process is not already elevated, and it may start an elevated process at all: on Windows, a copy running from an MSIX package only when the package declares the restricted capability `allowElevation` ([UltraCanvasWindowsMSIX](UltraCanvasWindowsMSIX.md)). |
| `ProcessIsElevated()` | Whether the process runs with administrator rights (Windows): its token is elevated and runs at high integrity or above - a token restricted from an elevated one (`runas /trustlevel`, SAFER's "normal user") keeps the elevation flag but is a plain user's at medium integrity, and counts as not elevated. False elsewhere. |
| `IsPermissionFailure(ec)` | Is this `std::error_code` from a filesystem call the refusal administrator rights may resolve (`ERROR_ACCESS_DENIED` / `EACCES`)? |
| `DeleteElevated(paths)` | Delete these entries (files, or folders with everything in them) through the helper. **Blocks** until the consent prompt is answered and the helper has exited — run it off the UI thread. One prompt for the whole list. |
| `RegisterHelperTask(flag, task)` | Another module's work for the helper: `task(reportFile, arguments)` runs in the elevated copy when it is started with `flag`. Register from a static initialiser, so every copy of the program knows the task before `main()` runs. False for a malformed flag (it must start `--uc-elevated-`, without spaces or quotes), one already taken, or the delete helper's own. See [Other work as administrator](#other-work-as-administrator). |
| `RunElevatedTask(flag, arguments)` | Runs the task registered under `flag` in an elevated copy - one consent prompt - and returns `ElevatedTaskResult { outcome, error, exitCode, report }`: the task's exit code and what it wrote into the report file. **Blocks**, like `DeleteElevated`. `Failed` for a flag nobody registered or arguments too long for one command line; `Unavailable` where `IsAvailable()` is false. |

`DeleteElevated` returns an `ElevatedDeleteResult`:

| `outcome` | Meaning |
|---|---|
| `Completed` | The helper ran. `failures` lists what it still could not delete, each with the system's own reason (*"The process cannot access the file because it is being used by another process"*). Empty = everything went. |
| `Declined` | The user answered *No* to the consent prompt (or it timed out). Nothing was touched. |
| `Failed` | The helper could not be started; `error` says why. |
| `Unavailable` | No backend on this platform, the host never called `RunHelperIfRequested`, or the process is already elevated. |

What the helper *did* delete is not reported: the caller reads it off the disk
(`std::filesystem::exists`), which is also the truth when the helper died
before it could write anything.

## The helper's contract

```
<exe> --uc-elevated-delete <report file> <absolute path>...
```

The helper deletes each path in order through `RemoveFileSystemTree`
([UltraCanvasFileRemoval](UltraCanvasFileRemoval.md)). It lifts read-only
attributes on files and folders as it goes, since Windows refuses to delete
either while the bit is set, and counts an entry that is already delete
pending as gone. It writes
one `<path>\t<reason>` line per failure into the report file (UTF-8, LF) —
the reason naming the entry inside that refused (`IMG_0001.JPG: in use by a
program (…)`), and an empty file for a clean run, so the caller can tell
*nothing failed* from
*the helper never got this far* — and exits `0` when everything went, `1` when
something is left, `2` when the arguments made no sense.

The caller creates the report file in its own temp folder before the launch
(`GetTempFileName`), passes its name, reads and deletes it afterwards. The
command line is the only input: paths are quoted the way
`CommandLineToArgvW` unquotes them (`QuoteCommandLineArgument`), and a list too
long for one command line is split (`SplitIntoCommandLines`) — each part is
one launch and therefore one consent prompt, which only a selection of many
thousands of protected entries ever reaches.

The helper's argv comes from `GetCommandLineW`, not from the C runtime's narrow
`argv`: on a Windows older than 1903, where the manifest's UTF-8 code page does
not apply, the narrow one mangles a path with characters outside the system
code page.

## Other work as administrator

The helper is not only for deletes. A module with something else that needs
administrator rights registers a task under a flag of its own, and the
elevated copy runs it instead of the delete:

<!-- doc-check: std::vector<std::string> mountPoints; -->

```cpp
namespace {
int ListAsAdministrator(const std::string& reportFile, const std::vector<std::string>& arguments) {
    // Runs in the elevated copy: do the work, write the answer into reportFile.
    return arguments.empty() ? 2 : 0;   // the exit code RunElevatedTask hands back
}
[[maybe_unused]] const bool registered =
    ElevatedFileOperations::RegisterHelperTask("--uc-elevated-example", &ListAsAdministrator);
}

// In the program that asks, on a worker thread:
auto result = ElevatedFileOperations::RunElevatedTask("--uc-elevated-example", mountPoints);
if (result.outcome == ElevatedFileOperations::ElevatedOutcome::Completed) { /* read result.report */ }
```

```
<exe> <flag> <report file> <argument>...
```

The contract is the delete's: the command line is the only input (quoted with
`QuoteCommandLineArgument`), the caller creates the report file in its temp
folder and deletes it after reading, and the copy exits without a window.
Only a registered flag is ever started elevated - an unknown one would open
the whole application as administrator - and `RunHelperIfRequested` must
still be called first in `main()`, since that is where the copy finds the
task. `RunHelperIfRequested` answers a registered flag without a report file
with exit code `2`.

[UltraCanvasRemovableDrives](UltraCanvasRemovableDrives.md#looking-as-administrator)
uses it to list the programs holding a drive (`--uc-elevated-drive-holders`)
and to close one only an administrator may close
(`--uc-elevated-close-holders`): UltraFiler's *Look as administrator* and
*Close as administrator*.

## Backends

| Platform | Backend |
|---|---|
| Windows | `ShellExecuteEx` with the `"runas"` verb + the process token's `TokenElevation`, in `OS/MSWindows/UltraCanvasWindowsElevatedFileOperations.cpp`. |
| Linux, macOS, WebAssembly | None: `IsAvailable()` is false, and `DeleteElevated` and `RunElevatedTask` answer `Unavailable`. The platform-free half (the helper's delete, the encodings) lives in `core/UltraCanvasElevatedFileOperations.cpp` and is what `Tests/ElevatedFileOperationsTest.cpp` exercises everywhere. |

A `pkexec` / authorization-services backend for the Unix desktops would slot in
behind the same `Native*` functions.

The Windows backend turns the loader's hard-error boxes off on its worker
thread around the launch (`SetThreadErrorMode`, as the file-associations
backend does): the `runas` verb has the shell load system DLLs of its own
(`pcacli.dll`, the Program Compatibility Assistant client), and one that fails
to resolve an import is reported through `ShellExecuteEx`'s error code, in the
caller's dialog, rather than as a modal box behind the progress window. The
one known way for that to happen - a DLL in the package carrying a Windows
system DLL's name, which the loader then answers imports of that name with -
is kept out of the package by `package-win.sh`; see [*"Entry point not found"
in a Windows DLL*](UltraCanvasWindowsDiagnostics.md#entry-point-not-found-in-a-windows-dll).

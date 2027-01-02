# UltraCanvasFileAssociations

Cross-platform "Open with" service: asks the operating system which
applications are registered for a file, and launches files with the default
or a chosen application — always detached, so closing the caller never takes
the launched program down. Design rationale and the phase plan live in
[`UltraCanvasFileAssociationsProposal.md`](UltraCanvasFileAssociationsProposal.md).

Header: `include/UltraCanvasFileAssociations.h` — everything lives in
`namespace UltraCanvas::FileAssociations` plus the `FileAssociationApp`
struct. The per-platform backends are internal
(`UltraCanvasFileAssociationsBackend.h`, implemented under `OS/<Platform>/`).

## Platform coverage

| Platform | Enumeration | Default open | Launch picked app |
|---|---|---|---|
| Linux / BSD | ✓ freedesktop (shared-mime-info, mimeapps.list, .desktop, mimeinfo.cache; plain text parsing, no GIO/GTK dependency) | ✓ registered handler, `xdg-open` fallback | ✓ |
| Windows | ✓ shell association APIs (`SHAssocEnumHandlers` + `IAssocHandler`, the list Explorer's own "Open with" shows; default from `AssocQueryString`, added to the list when the enumeration misses it) | ✓ ShellExecuteEx "open" on a native path, under COM, with the shell's "Open with" chooser as the no-association fallback | ✓ `IAssocHandler::Invoke` on the selection |
| macOS | ✓ NSWorkspace / Launch Services (`URLsForApplicationsToOpenContentType:`, default from `URLForApplicationToOpenContentType:`; needs macOS 12) | ✓ `URLForApplicationToOpenURL:` + `openURLs:withApplicationAtURL:` (`/usr/bin/open` below macOS 10.15) | ✓ `openURLs:withApplicationAtURL:` |
| WASM | — (empty) | — (error) | — (error) |

`Terminal=true` desktop entries are skipped on Linux (Explorer and Finder do
not offer terminal programs either). Windows and macOS resolve candidates
per file extension; a file without one (`Makefile`) has no associations
there, while Linux still types it through its literal-name globs. On macOS
before 12 the type-by-extension lookup does not exist, so enumeration
reports nothing and the menu falls back to the manual entries plus the
"Other application…" picker.

## API

```cpp
struct FileAssociationApp {
    std::string id;        // stable key: .desktop id / ProgID / bundle path
    std::string name;      // "LibreOffice Writer"
    std::string iconPath;  // resolved icon image file, may be empty
    bool isDefault;        // what a default open would launch
};
```

- `GetApplicationsForFiles(paths)` — the applications registered for **all**
  of the given files (intersection across their types), ordered as the OS
  prefers them for the first file, its default application first. Cache-served
  when prewarmed; a cold call resolves synchronously, bounded by the distinct
  file types in the selection.
- `HasDefaultApplication(path)` — does the OS name a **default** application
  for this file, i.e. would opening it start a program? Ask this before
  handling a file some other way (a viewer of your own, a preview pane): the
  candidate list answers a different question, since it also carries the
  applications that merely offer to open the type. Cache-served like the
  list.
- `GetMimeType(path)` — the freedesktop MIME name the system knows this file
  by (`text/plain`, `application/zip`), matched by file name — the extension,
  or a literal name like `makefile` — and never by reading the file.
- `GetMimeGenericIcon(mime)` — the **generic** icon name that type falls back
  to when nothing has an icon for the type itself: `application/pdf` is drawn
  as `x-office-document`, a tarball as `package-x-generic`. The type database
  carries these as exceptions to the rule that a type falls back to its media
  type's generic icon (`image/*` → `image-x-generic`), so `""` means "the rule
  applies", not "no icon".

  Both are empty on Windows and macOS, which associate by extension and by
  UTI and keep no MIME database to ask. They are therefore a Linux/BSD service
  in practice, exposed because the freedesktop icon-naming rules need them —
  see [`UltraCanvasHostFileIcons.md`](UltraCanvasHostFileIcons.md), which is
  what asks.
- `OpenWithDefaultApplication(paths, outError)` — Explorer / Finder
  double-click semantics. A selection spanning several types launches each
  type's default handler once with its files. On Windows a file type with no
  registered program puts up the shell's own "How do you want to open this
  file?" chooser, exactly as a double-click in Explorer does; the choice made
  there is registered by the shell, so the next open needs no chooser. A
  chooser closed without a choice is not reported as an error, and a launch
  that does fail reports the reason the shell gave (file not found, access
  denied, the program did not answer) rather than a bare "could not open".
  On macOS the application Finder would use is resolved **before** anything is
  launched (`URLForApplicationToOpenURL:`), so a file type with nothing
  registered is reported instead of vanishing: spawning `/usr/bin/open` — what
  this used to do — cannot report anything at all, because a detached spawn
  never sees the exit code of what it started. Files are grouped by the
  application that will open them, so a mixed selection still opens one window
  per application.
  A **folder** opens in the file manager. On Linux/BSD that is the default the
  user or the desktop set for `inode/directory`, else an installed program of
  the category `FileManager`, else UltraFiler where it is installed beside the
  program or on the PATH (a portable package registers nothing until its
  `add-to-menu.sh` is run), else whatever
  `xdg-open` answers with: image viewers and editors register for folders too, and a folder called
  `Holiday.jpg` is still a folder.
- `CanOpenFolders()` — whether this platform has a file manager to hand a
  folder to: false in the browser, on Android and on iOS, where an *Open
  folder* entry should not be offered.
- `ShowInFileManager(path, outError)` — opens the folder a file or a folder
  lies in with it selected ("Show in folder"): Explorer on Windows, Finder on
  macOS. On Linux/BSD UltraFiler is given the file where it is the file
  manager (see above); every other one is asked over D-Bus
  (`org.freedesktop.FileManager1`, which Files, Dolphin, Nemo, Caja and Thunar
  answer), and without an answer the folder opens with nothing selected. When
  the file is gone, its folder opens. Not where `CanOpenFolders()` is false.
- `OpenWithApplication(app, paths, outError)` — launch a specific enumerated
  application.
- `OpenWithApplicationPath(applicationPath, paths, outError)` — launch an
  application the user picked in a file dialog (an executable; a `.app`
  bundle on macOS). The picker UI lives with the caller — set it up with
  `GetApplicationFilter()` (platform file-type filter) and
  `GetApplicationsDirectory()` (where applications live).
- `PrewarmAsync()` — parse the association database on the service's
  background worker. The worker only exists once a `Prewarm*` function is
  called: applications that never use file associations pay nothing.
- `PrewarmExtensionsAsync(extensions)` — pre-resolve candidate lists (and
  icons) for these lowercase extensions on the worker.

All launches detach via `LaunchDetachedProcess`
(`UltraCanvasUtils.h`: POSIX double-fork + `setsid`, Windows
`CreateProcess` into a detached process group).

On Linux/BSD, `OpenWithApplicationPath` accepts a **`.desktop` file** as well
as a program: running the file itself would fail (it is text, not a
program), so the entry is read and the command it names is what runs, with
its own `Path=` as the working directory. That is what makes the file
dialog's "Other application…" work when the user picks a launcher out of
`/usr/share/applications`, and it is how the file display activates a
desktop entry it lists.

Reading those files — the `[Desktop Entry]` group, its localized `Name=`, and
the icon-theme lookup behind `Icon=` — is
[`UltraCanvasDesktopEntry`](UltraCanvasDesktopEntry.md)'s, not this service's:
the file display draws the very same launchers and must agree with the menu
about what they are called and what they look like.

### Files from elsewhere

`RunsCodeWhenOpened(fileName)` says whether opening a file of that name would
run code: a program, a script, an installer, a shortcut or a disk image
(`.exe`, `.bat`, `.js`, `.ps1`, `.lnk`, `.msi`, `.iso` on Windows, `.app`,
`.pkg`, `.dmg` on macOS, `.sh`, `.desktop`, `.appimage`, `.deb` on Linux,
and script languages an association may run). It judges by the name alone,
case-insensitively, after the trailing dots and spaces Windows ignores - a
mail attachment or a download has no execute permission to look at. A mail
reader or a preview offers such a file to be saved and never hands it to
`OpenWithDefaultApplication`: UltraMail's attachments and the media
viewer's message attachments both ask it, and UltraMail's threat scanner
names such an attachment with it. It is header-only
(`UltraCanvasRunsCodeWhenOpened.h`, included by this header), so a headless
module that does not link the UltraCanvas library - UltraMail's engine - asks
the very same question.

```cpp
if (UltraCanvas::FileAssociations::RunsCodeWhenOpened("invoice.pdf.exe")) {
    // offer to save it; do not open it
}
```

### File types the Windows setup registers

This service asks which program opens a file; on Windows our own programs are
among the answers because the installers register them, the suite's and one
application's (`Windows/Installer/UltraCanvasFileTypes.nsh`), for the account
alone:

- **What opens what** comes from the desktop entries' `MimeType=`, and which
  application is first for a type from ULTRA OS's own list
  (`ultraos-mimeapps.list`). `scripts/windows_file_types.py` turns both into
  Windows' extensions. A new MIME type needs a row in its `EXTENSIONS`; its
  test names the one that is missing.
- **The double-click** goes to ours only where nothing opens the type: not
  where the user chose a program, a program is the default, another one
  offers itself, or Windows opens the kind of file itself. Of several of our
  applications, the first in ULTRA OS's list gets it.
- **Markdown** (`.md`, `.markdown`, `.mkd`) goes to UltraTexter also where
  another program only offers itself. A choice the user made and another
  program's default still stand.
- ***Open with*** and *Settings > Apps > Default apps* list ours for the types
  it takes and for those the user has chosen a program for, whose choice
  stands. For any other type ours is reached through *Choose another app >
  Choose an app on your PC*.

**Windows asks when two programs want a type.** From Windows 8 on, a second
program offered for a type (`OpenWithProgids`, *Default apps*) makes Explorer
put up its chooser instead of starting the default, until the user has picked
one. No installer can pick for them. So ours is not offered for a type that
opens in another program nobody chose - a `.docx` keeps starting Word without a
question - and for Markdown Explorer may ask once, with UltraTexter in the
list.
UltraFiler does not ask: where the shell answers with its chooser,
`HasDefaultApplication` and `OpenWithDefaultApplication` go by the default the
type itself names (`OS/MSWindows/UltraCanvasWindowsDefaultProgram.h`).
`Windows/Installer/FileTypesTest.ps1` opens files on a real Windows to check
all of it (`.github/workflows/windows-setup.yml`).

The uninstaller removes its own registrations and nothing else. With the suite
and an application's own setup both installed, the one installed last opens
the files, and uninstalling it hands them to the other. To change a type's
program: *Open with > Choose another app* in Explorer, or *Default apps*.

The MSIX package declares its file types in its manifest instead and never
becomes a default ([UltraCanvasWindowsMSIX](UltraCanvasWindowsMSIX.md)).

## Prewarm / caching model

Lookups are cached per extension and served under a mutex, so
`GetApplicationsForFiles` from the UI thread is an O(1) map read once warm.
`UltraCanvasFilerWidget` drives the warm-up automatically: constructing the
first widget calls `PrewarmAsync()`, and every folder scan passes the
folder's distinct extensions to `PrewarmExtensionsAsync()`. The Linux index
re-checks its source files' mtimes (`mimeapps.list`, `mimeinfo.cache`,
`globs2`, the applications directories) and rebuilds — dropping the
extension cache — when anything changed. Windows and macOS have no parseable
database to watch, so their entries expire after a minute instead: the next
lookup re-reads the registry / Launch Services, which is why a default
association changed while the application runs shows up in the menu shortly
after.

Application icons on those two platforms are extracted once and kept as PNG
files (`%LOCALAPPDATA%\UltraCanvas\openwith-icons`,
`~/Library/Caches/UltraCanvas/openwith-icons`), keyed by icon source, so the
extraction survives both the expiry above and a restart. Linux `.desktop`
icons already resolve to theme files and need no extraction.

Because that cache outlives the process it is also **expired**: an entry is
keyed by where its icon came from, so an application that is upgraded, moved
or uninstalled orphans its PNG — nothing will ever ask for that key again.
Each file carries the day it was last served as its modification time (the
one timestamp worth trusting; Windows stopped maintaining last-access times
by default with Vista), rewritten at most once a day so a menu that opens
repeatedly costs no disk writes. The first lookup in a process sweeps the
directory and deletes everything not served for **two weeks**, along with any
`.tmp` left by an interrupted write; nothing else in there is touched. A
swept icon that turns out to still be wanted is simply extracted again. The
policy is `kIconCacheMaxAge` / `SweepIconCache` / `StampIconCacheFile` in
`UltraCanvasFileAssociationsBackend.h`, implemented once in
`core/UltraCanvasFileAssociations.cpp` so both platforms expire on the same
rule.

## Example

```cpp
#include "UltraCanvasFileAssociations.h"
using namespace UltraCanvas;

std::vector<std::string> files = {"/home/me/report.odt"};

// Menu construction: enumerate, default first.
for (const FileAssociationApp& app :
     FileAssociations::GetApplicationsForFiles(files)) {
    printf("%s%s  (icon: %s)\n", app.name.c_str(),
           app.isDefault ? "  [default]" : "", app.iconPath.c_str());
}

// Double-click semantics.
std::string error;
if (!FileAssociations::OpenWithDefaultApplication(files, error))
    fprintf(stderr, "%s\n", error.c_str());
```

`UltraCanvasFilerWidget` wires all of this into its context menu — see
[`UltraCanvasFilerWidget.md`](UltraCanvasFilerWidget.md#context-menu) — so
applications embedding the filer get a working "Open with >" without any
code.

## Version

- 1.5.1 (2027-01-02): Windows - a type that names a default program opens with
  it although another program also offers itself and the shell would ask.
- 1.5.0 (2026-12-24): `CanOpenFolders`; on Linux/BSD a folder opens in the
  file manager, whatever its name ends in and whichever other program
  registers for folders. With no program registered and no `xdg-open`, a
  default open fails with a reason instead of doing nothing.
- 1.4.1 (2026-10-30): `RunsCodeWhenOpened` is header-only
  (`UltraCanvasRunsCodeWhenOpened.h`), for UltraMail's threat scanner.
- 1.4.0 (2026-10-30): `RunsCodeWhenOpened` - files a mail reader or a preview
  must not open.
- 1.2.3 (2026-10-01): the Windows `explorer.exe` detour of 1.2.2 is gone. It
  answered a registered handler that would not start from our process by
  starting it from Explorer's, which hid the reason; the reason was the
  packaged `mpr.dll` coder, kept out of the package since and repaired in an
  installed one on start ([`UltraCanvasCoderModuleRepair.md`](UltraCanvasCoderModuleRepair.md)).
  A default open that fails now names the shell's error. The loader's
  hard-error box stays off on the launching thread.
- 1.2.2 (2026-09-29): Windows launches no longer put up the loader's modal
  "entry point not found" box: the shell loads a packaged app's activation
  DLL (`daxexec.dll`, for Photos and other Store apps) into the calling
  process, and hard-error boxes are now off on that thread around every
  launch. When the default open still fails for a registered handler, the
  file is handed to `explorer.exe`, which activates the app from its own
  process (removed again in 1.2.3). (Why the import failed at all - a packaged ImageMagick coder
  named `mpr.dll` shadowing the system's - is a packaging bug, fixed the
  same day; see [*"Entry point not found" in a Windows
  DLL*](UltraCanvasWindowsDiagnostics.md#entry-point-not-found-in-a-windows-dll).)
- 1.2.1 (2026-09-12): macOS default open goes through Launch Services
  (`URLForApplicationToOpenURL:` + `openURLs:withApplicationAtURL:`) instead of
  spawning `/usr/bin/open`, so "nothing is registered for this file type" is
  an answer the caller gets rather than a launch that silently does nothing.
  Paths are made absolute first, on that path and on the pre-10.15 fallback.
- 1.2.0 (2026-09-12): `HasDefaultApplication()`. Windows default-open
  reworked: COM initialized around `ShellExecuteEx` (its verb handlers are
  COM objects), a full native path instead of whatever spelling the caller
  carried, the shell's "Open with" chooser for a type with no handler, and
  the shell's own reason in the error text. The program the registry names
  as the default is added to the candidate list when the handler enumeration
  does not report it, and `OpenWith.exe` — what the shell answers with when
  nothing is registered — is no longer mistaken for a registered program.
- 1.1.0 (2026-08-24): P2 + P3 — Windows (`SHAssocEnumHandlers` /
  `IAssocHandler`, icon extraction to PNG) and macOS (NSWorkspace /
  Launch Services) enumeration backends. "Open with >" now lists real
  applications on all three desktop platforms.
- 1.0.0 (2026-08-16): P1 — service + Linux/BSD backend, prewarm worker,
  Windows/macOS default-open placeholders.

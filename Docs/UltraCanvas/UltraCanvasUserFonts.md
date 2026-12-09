# UltraCanvasUserFonts

Installing a font for the person signed in - what a font manager's *Install*
does - and taking it away again, on Linux and the BSDs, Windows and macOS. No
administrator is asked: the font goes into the user's own font folder, where
every program the user starts afterwards finds it, and is made available in
the calling program straight away.

```cpp
#include "UltraCanvasUserFonts.h"

// A download the program saved under its hash, installed under a real name.
std::string downloadedPath = "/home/me/.cache/FontFinder/3f1c9a.ttf";

UserFontInstallOptions options;
options.fileName = "PlayfairDisplay-Regular.ttf";

UserFontInstallResult installed;
std::string error;
if (!InstallUserFontFile(downloadedPath, options, installed, error)) {
    // error: a short, user-readable reason; nothing was left half installed
}
// installed.installedPath - where it is now, for UninstallUserFontFile
// installed.families      - {"Playfair Display"}

if (!UninstallUserFontFile(installed.installedPath, error)) {
    // error: not one of the user's fonts, or (Windows) a program holds it open
}
```

FontFinder, the font browser, is the first user.

## Calls

| Call | Meaning |
|---|---|
| `UserFontInstallAvailable()` | Whether this platform, and this kind of install, can install fonts for the user. False on Android, iOS and WebAssembly, in a Flatpak or a Snap, in an MSIX package, in a macOS App Sandbox, and on Windows before 10 version 1809 - leave *Install* out, or show it disabled with a word on why. |
| `GetUserFontDirectory()` | The user's font folder (UTF-8), whether or not it exists yet; empty where nothing is available. |
| `InstallUserFontFile(source, options, result, error)` | Copies the file into the font folder and tells the system. False with a reason in `error` when it could not; a file the system refused is deleted again. |
| `UninstallUserFontFile(path, error)` | Tells the system and deletes the file. Only a file in the user's font folder is ever taken away - not a system font, not a file elsewhere, not one reached through a link or a `..` out of the folder. False with a reason in `error`; the font is then still installed. |
| `IsUserFontFile(path)` | Whether `path` is a font file in the user's font folder - one `UninstallUserFontFile` would take away. |
| `GetUserFontFiles()` | Every font file in the user's font folder, subfolders included, sorted. |

`UserFontInstallOptions`:

| Field | Meaning |
|---|---|
| `fileName` | The file's name in the font folder, without a folder. Empty: the source's own name. One name in one folder on every platform: no `/`, `\`, `:` or other character Windows reserves, not starting with a dot, ending in `.ttf`, `.otf`, `.ttc` or `.otc`. |
| `replaceExisting` | A different file of that name already installed is replaced; false (the default) refuses to. The same bytes already there are never an error. |
| `makeAvailableHere` | The font is also registered in this program (`RegisterFontFile`, `UltraCanvasApplication.h`), where an application is running; true by default. |

`UserFontInstallResult`:

| Field | Meaning |
|---|---|
| `installedPath` | Where the font is now (UTF-8). |
| `families` | The families the file brings, each once, from its name records. |
| `alreadyInstalled` | The same file was installed already: nothing was copied, and the install only made sure the system and this program have it. |
| `replaced` | A different file of that name was replaced. |

## What is installed

Only a font file every platform's font system takes: FreeType must read it
(`ReadFontFileInfo`, `UltraCanvasFontFile.h`), and it must be TrueType or
OpenType outlines - a single font (`.ttf`, `.otf`) or a collection (`.ttc`,
`.otc`). What the file is decides, not its name: a page of HTML that a failed
download saved as `.ttf` is refused, and so are a web font (WOFF, WOFF2), a
Type 1 font and a bitmap font, so a font installed here is a font on every
platform. The file is copied under a hidden temporary name in the font folder
and renamed into place, so a program scanning the folder meanwhile never
sees half a font.

## Backends

| Platform | Where the font goes |
|---|---|
| Linux, BSD | `$XDG_DATA_HOME/fonts` (`~/.local/share/fonts`), the folder fontconfig's standard configuration reads for the user. Nothing is registered - the font is installed by being there - and the folder's fontconfig cache is rebuilt after an install and an uninstall, so the next program finds the font from the cache. Not available in a Flatpak or a Snap, whose data folder is their own. |
| Windows | `%LOCALAPPDATA%\Microsoft\Windows\Fonts` and a value naming the file under `HKCU\Software\Microsoft\Windows NT\CurrentVersion\Fonts` ("Playfair Display Regular (TrueType)"), the per-user install Explorer's *Install* performs and Windows loads at sign-in; then `AddFontResourceEx` for the running session and a posted `WM_FONTCHANGE`. Not available before Windows 10 version 1809 (build 17763), which reads no per-user fonts, nor in an MSIX package, whose writes to `HKCU` and `%LOCALAPPDATA%` stay inside the package. |
| macOS | `~/Library/Fonts`, which the system's font service watches: a file put there is a font of every program, as with a font dragged in in the Finder. Not available in an App Sandbox. |
| Android, iOS, WebAssembly | None: `UserFontInstallAvailable()` is false and the calls fail (the fallback in `core/UltraCanvasUserFonts.cpp`, `ULTRACANVAS_HAS_NATIVE_USER_FONTS` unset). |

## Things to know

- **Call from the UI thread.** Making the font available in this program
  changes the text stack's global state, as `RegisterFontFile` does. The
  files are small; a download belongs on a worker, the install does not
  need one. A program that installs from a worker passes
  `makeAvailableHere = false` and calls `RegisterFontFile` on the UI thread
  itself.
- **An uninstalled font lingers where it is in use.** A running text stack
  cannot drop one file's faces, so this program - and on Linux and macOS any
  program that has the font open - keeps drawing it until it is restarted;
  `GetInstalledFontCatalogue()` keeps listing it here until then. A font
  manager that shows what is installed keeps its own record of what it
  installed and uninstalled.
- **Windows: a font in use cannot be deleted.** When another program holds
  the file open, `UninstallUserFontFile` puts the font's registration back
  and answers that it is in use; it is still installed.
- **The same font twice.** Two files of the same family under two names are
  two installs; the system picks one. Install a family's files under stable
  names (the font's own file names) and replace them with
  `replaceExisting` rather than adding new ones beside them.

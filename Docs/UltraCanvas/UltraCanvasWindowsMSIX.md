# Packaging the Windows Applications as MSIX

How the Windows build becomes one MSIX package, with a Start menu entry for
each application. This page covers building the package in each of its three
modes, putting it into the Microsoft Store, and what changes for an
application once it runs from a package.

The zip and the installer that `package-win.sh` builds stay as they are. The
MSIX is built from the same `dist/` folder, so all three ship the same files.
The MSIX adds a manifest and the logos.

One application can also be a package of its own, for a product of its own in
the Store: `./package-win-msix.sh --app Texter` builds UltraTexter's. See
*One application on its own* below.

## Which route to the Store

The Microsoft Store takes a Win32 application in two shapes, and both are
open to this repository now that `package-win.sh --installer` builds an NSIS
installer (`Windows/Installer/UltraCanvasSetup.nsi`). That installer is per
user, needs no administrator rights, and installs silently with `/S`.

| | MSIX (this page) | EXE installer (`UltraCanvas-Setup-Windows-*.exe`) |
|---|---|---|
| What we upload | the `.msix` itself, to Partner Center | a URL to the installer on our own server, plus its silent switch (`/S`) |
| Code signing | **the Store signs it**: no certificate needed | the installer **and every `.exe` and `.dll` in it** must be signed with a certificate from a CA in Microsoft's Trusted Root Program. `dist/` holds hundreds of DLLs, including about 130 ImageMagick coder modules. The signing scripts make only a self-signed certificate today |
| Hosting | Microsoft's CDN | ours, at a versioned URL whose file must never change after submission (a GitHub release asset can be one) |
| Updates | the Store delivers them | a new versioned URL for each release |
| UltraDesktop in place of the Windows desktop | **not possible**, and UltraDesktop says so: see *What changes inside a package* | works: the installer even offers it on its finish page |
| UltraFiler's *Delete as administrator* | only with a capability the Store grants on request | works |

What decides it is the certificate. With MSIX, the suite can be in the Store
without buying one, but UltraDesktop cannot take over the desktop from the
Store version. The installer route keeps everything working, but needs a
CA-issued code-signing certificate and a signature on each of several hundred
files. The two routes can coexist: the installer from our own download page,
the MSIX in the Store.

## Building it

Run it in the MSYS2 CLANG64 (x64) or CLANGARM64 (arm64) shell, after the
normal Windows packaging:

```bash
./package-win.sh --no-sign          # builds dist/
./package-win-msix.sh               # --mode test, the default
```

The package lands in `dist-msix/` as
`UltraCanvas-Windows-<version>-<arch>[-test|-store].msix`. The version comes
from the first line of `Docs/UltraCanvas/CHANGELOG.md`, with a `.0` appended,
because MSIX takes four numbers and the Store reserves the fourth. The
architecture is the one `dist/` was built for.

It needs the Windows SDK (`makeappx.exe`, `makepri.exe`, `signtool.exe`),
Python 3 and ImageMagick. The script finds the newest SDK under
`Program Files (x86)\Windows Kits\10\bin`. If the SDK is somewhere else, set
`WINDOWS_SDK_BIN` to the folder that holds `makeappx.exe`. The GitHub x64 and
ARM64 Windows runners have all three tools installed.

### The three modes

| Mode | Signed? | Identity | Install it with | For |
|---|---|---|---|---|
| `--mode test` (default) | no | ours, plus Microsoft's "unsigned" OID | `Add-AppxPackage -AllowUnsigned <file>` in an **elevated** PowerShell, Windows 11 only | trying a build as a packaged app; never distribute it |
| `--mode store` | no | Partner Center's: `MSIX_IDENTITY_NAME`, `MSIX_PUBLISHER`, `MSIX_PUBLISHER_DISPLAY_NAME` | the Store | uploading to Partner Center, which signs it |
| `--mode signed` | yes, with `MSIX_SIGN_PFX` + `MSIX_SIGN_PASSWORD` or `MSIX_SIGN_THUMBPRINT` | `MSIX_PUBLISHER` = the certificate's subject, exactly | double-click | distribution outside the Store |

In a package, the publisher is a certificate subject (`CN=...`), and Windows
refuses a signature whose certificate subject differs from it in any letter.
This is why `store` mode refuses to run without Partner Center's values:
an upload with any other identity is rejected. In `signed` mode, set
`MSIX_PUBLISHER` to the subject of the certificate you sign with.

`--mode signed` with the self-signed certificate from `SignUltraDemo.ps1`
produces a package that installs only on a machine that trusts that
certificate. To trust it, import it into *Local Machine > Trusted People*.
This is fine for a test machine, but it is no way to ship to users.

### CI

`build.yml` builds the test package on both Windows legs of every run and
uploads it as `UltraCanvas-Windows-MSIX-<version>-<arch>`. A release build
(main) also builds the Store package, once the repository has Partner
Center's identity in its Actions **variables**:

| Variable | Partner Center, the app's *Product identity* page |
|---|---|
| `MSIX_IDENTITY_NAME` | *Package/Identity/Name* **without** its last part, `.UltraCanvas` (see below) |
| `MSIX_PUBLISHER` | *Package/Identity/Publisher* (`CN=` and a GUID) |
| `MSIX_PUBLISHER_DISPLAY_NAME` | *Package/Properties/PublisherDisplayName* |

These values are public: they are written into every package. Keep them in
variables, not secrets.

`MSIX_IDENTITY_NAME` is only the first part of the identity name.
`package-win-msix.sh` adds a dot and the package's name to it, in every mode:

| Package | Partner Center shows, for example | Set `MSIX_IDENTITY_NAME` to | The package gets |
|---|---|---|---|
| the suite | `12345Example.UltraCanvas` | `12345Example` | `12345Example.UltraCanvas` |
| `--app Texter` | `12345Example.UltraTexter` | `12345Example` | `12345Example.UltraTexter` |
| `--app UltraCanvasDemo` | `12345Example.UltraCanvasDemo` | `12345Example` | `12345Example.UltraCanvasDemo` |

With the full name in it, the last part is there twice
(`12345Example.UltraTexter.UltraTexter`), and Partner Center refuses the
upload because the identity is not the product's. The package's name is the
one its file name starts with. If Partner Center's name ends in anything else,
no value of the variable gives the right identity: the name has to be changed
in the `case` beside Texter's in `package-win-msix.sh`.

### One application on its own

The suite is one package (see *What is in the package*), with one exception:
an application that is a product of its own in the Microsoft Store.
UltraTexter is the first.

```bash
./package-win.sh --no-sign                    # builds dist/, as for the suite
./package-win-msix.sh --app Texter            # --mode test, the default
```

`--app` takes the program's name as `dist/` has it, without `.exe`. The
package lands in `dist-msix/` as
`UltraTexter-Windows-<version>-<arch>[-test|-store].msix`. The three modes
work as for the suite. What differs:

| | The suite | `--app Texter` |
|---|---|---|
| Files | everything in `dist/` | `Texter.exe`, `UltraFeedback.exe` and what they load (below) |
| Start menu | one entry for each application | one entry, **UltraTexter** (UltraFeedback is an application of the package without one; in the Store package only a file) |
| Version | the framework's (`Docs/UltraCanvas/CHANGELOG.md`) | the application's own (`Docs/Texter/CHANGELOG.md`): 1.94 becomes 1.94.0.0 |
| Identity | `ULTRAOSDevelopment.UltraCanvas`, or the suite product's from Partner Center | `ULTRAOSDevelopment.UltraTexter`, or the UltraTexter product's from Partner Center |
| Package name | UltraCanvas | UltraTexter (`MSIX_DISPLAY_NAME` for another) |

What it loads is cut out of `dist/` by `scripts/make_msix_layout.py --app`,
the way `scripts/package-store-app.sh` cuts an application out for
UltraStore:

- the program, and its console companion (`Texter.com`);
- `UltraFeedback.exe`, beside it: *Report a problem* starts it by name from
  the program's own folder, and a package without it answered *UltraFeedback
  could not be started*. `scripts/companion_programs.txt` lists the programs
  carried this way; `dist/` without one fails the layout. It is an
  application of the package as well, hidden from the Start menu
  (`AppListEntry="none"`) and with its toast activator, and UltraTexter
  starts it as that application, under its own AppUserModelID - see *From
  the MSIX package* in
  [UltraCanvasNotificationActivation](UltraCanvasNotificationActivation.md).
  The `--mode store` package is the exception: there it is only a file (see
  *"Specifies a headless app"* below);
- the DLLs the import tables of these reach inside `dist/`, and theirs in turn
  (`scripts/pe_imports.py`);
- every plug-in family under `Plugins/` except UltraIM, which is ChatCube's,
  with the DLLs they import;
- `lib/` and `etc/`: the modules that libraries open at run time and no
  import table names (the LaTeX module, libvips' loaders, ImageMagick's
  coders and their configuration), with the DLLs they import;
- `Resources/media/`: `fonts`, `icons`, `appicon`, `lib`, `locale`, `emoji`,
  `microtex` and `docs` (`APP_MEDIA` in the script). The demo's samples,
  videos and 3D scenes stay out, and so does `Resources/Docs`. The demo's own
  package (`--app UltraCanvasDemo`) has what its pages show: the complete
  `Resources/media/`, `Resources/Docs/` and `Resources/DemoApp/` (*View
  Source*), and UltraTexter's has `Resources/Docs/Texter/`, the changelog its
  *Info > Changes* opens - `APP_RESOURCES` in the script, which a test holds
  against the paths each application's sources name;
- `cacert.pem`, `UltraCanvas-Package.ini` and `THIRD_PARTY_LICENSES.md`.

The other programs are not in it. An application that starts another program
of the suite does not find it in a package of its own, unless that program is
a companion (above). Texter starts UltraFeedback, which is one, and no other.

Two packages are two sets of settings: a packaged program's writes to
`%APPDATA%` stay with its package, so UltraTexter from its own package and
Texter from the suite package do not see each other's settings when both are
installed.

Adding a second application means nothing in the scripts, unless the Store
is to list it under another name than its program's: that name goes into the
`case` beside Texter's in `package-win-msix.sh`. It is also the last part of
the package's identity name.

CI builds UltraTexter's test package on every packaged Windows run, into the
same `UltraCanvas-Windows-MSIX-<version>-<arch>` artifact. A release build
also builds its Store package once the repository has the UltraTexter
product's *Package/Identity/Name*, without the `.UltraTexter` at its end, in
the Actions variable `MSIX_TEXTER_IDENTITY_NAME`. The publisher and its display name belong to the
Partner Center account, not to the product, so `MSIX_PUBLISHER` and
`MSIX_PUBLISHER_DISPLAY_NAME` serve both.

## Into the Store

1. In Partner Center, create the app and reserve its name. Copy the three
   identity values above into the repository's Actions variables, the identity
   name without its last part.
2. Let a release build run, or run `--mode store` locally. Take
   `UltraCanvas-Windows-<version>-x86_64-store.msix` and the `arm64` one.
3. In the submission's *Packages* page, upload both. The Store offers each
   device the one that matches its architecture.
4. In the submission, the *runFullTrust* capability asks for a reason. Give
   this one: these are desktop (Win32) applications.
5. Each later submission needs a higher version. The framework version rises
   with every release, so this happens without extra steps.

### UltraTexter as its own product

1. In Partner Center, create a second product (*MSIX or PWA app*) and reserve
   the name **UltraTexter**. The package carries that name, and Partner
   Center refuses a package whose name is not one the product has reserved.
   For another name, build with `MSIX_DISPLAY_NAME` set to it.
2. Open the product's *Product identity* page. Locally, build the package
   with its three values, the identity name without the `.UltraTexter` at its
   end (the script adds it):

   ```bash
   export MSIX_IDENTITY_NAME="<Package/Identity/Name without .UltraTexter>"
   export MSIX_PUBLISHER="<Package/Identity/Publisher>"
   export MSIX_PUBLISHER_DISPLAY_NAME="<Package/Properties/PublisherDisplayName>"
   ./package-win.sh --no-sign
   ./package-win-msix.sh --app Texter --mode store
   ```

   Or put the same value into the Actions variable `MSIX_TEXTER_IDENTITY_NAME`
   (the other two are set for the suite already) and take
   `UltraTexter-Windows-<version>-x86_64-store.msix` and the `arm64` one from
   a release build's `UltraCanvas-Windows-MSIX-<version>-<arch>` artifacts.
3. Upload both in the submission's *Packages* page, and give the
   *runFullTrust* reason as for the suite.
4. Each later submission needs a higher version, and here the version is
   UltraTexter's own: it does not rise when only the framework changed. To
   resubmit such a build, set `MSIX_VERSION` to a higher `x.y.z`, for example
   `MSIX_VERSION=1.94.1` after 1.94.

### "Specifies a headless app"

Partner Center refuses an upload with *Package acceptance validation error:
The package file ... specifies a headless app. You don't have permission to
create a headless app* when **any** `<Application>` in the manifest has
`AppListEntry="none"`, also one beside an application with a Start menu entry.
The message reads as if the attribute were missing. It is the attribute that
has to go, unless Microsoft has given the product the *HeadlessAppBypass*
waiver.

A package of one application (`--app`) had such an entry: UltraFeedback, the
companion beside the program. So `--mode store` (`make_msix_layout.py
--store`) declares only the application itself. `UltraFeedback.exe` is still
in the package, and *Report a problem* starts it as a plain process. What that
costs: its notifications are headed with the application's name, and a click
on one after UltraFeedback has quit does not start it again. The `test` and
`signed` packages, which do not go through Partner Center, keep the hidden
application.

## What changes inside a package

The applications run as ordinary full-trust Win32 programs, but Windows
handles four things differently for a packaged program. The table says how
each one affects the applications in this repository as of this writing.

| Inside a package | Effect here |
|---|---|
| The install folder (`C:\Program Files\WindowsApps\...`) is **read-only** | Fine. Everything next to the `.exe` is only read: `Resources/`, `data/`, `lib/`, `Plugins/`, `cacert.pem`. Fonts, caches, crash dumps and settings go to `%APPDATA%` / `%LOCALAPPDATA%`. The one exception is the ImageMagick coder repair (`UltraCanvasCoderModuleRepair.cpp`), which renames coders in place. It does nothing on a `package-win.sh` package, because that script already renamed them. |
| Registry writes under `HKEY_CURRENT_USER` **stay inside the package** | **UltraDesktop** takes over the desktop through two such values: the `Run` key (beside Explorer) and Winlogon's `Shell` (instead of Explorer, through UltraCanvasShellGuard). From a package both land in the package's own registry, which sign-in never reads, so a packaged copy cannot do it. It knows this: `UltraCanvasDesktopShell::CanReplaceSystemDesktop()` is false from a package, `GetSystemDesktopSwitchUnavailableReason()` says why, and UltraDesktop's settings menu and UOS-Settings' Desktop page show that sentence where the switch would be, pointing to the installer. UltraDesktop still runs as a trial window and has its Start menu entry, as in the installer. **Toast notifications** register their AppUserModelID and COM activator under `HKEY_CURRENT_USER\Software\Classes` outside a package. From the package nothing is written. The manifest declares each activator (`windows.comServer` and `windows.toastNotificationActivation`, from `NOTIFICATION_ACTIVATORS` in the script), and the presenter shows each toast under the posting application's own package identity - see *From the MSIX package* in [UltraCanvasNotificationActivation](UltraCanvasNotificationActivation.md). Not yet tried on Windows. File associations come from the manifest, and OAuth sign-in uses a loopback listener, not a URL scheme. |
| The program starts with **System32 as its working folder**, not its own folder | Fine. A package cannot choose the working folder (Microsoft's Package Support Framework can), so nothing may depend on it. **UltraNet's plug-in folder** defaults to `Plugins/UltraNet` beside the executable, or one or two folders above it (`UltraNetPlugins.cpp`), and never to the working folder unless the executable's own path is unknown. Network printer and scanner discovery (the mDNS plug-in, used by DeviceExplorer) finds its plug-in. **The file dialog** with no folder remembered opens in the working folder, unless that is the Windows folder or the root of the drive: then it opens in the home folder (`IsSystemStartFolder` in `UltraCanvasModalDialog.cpp`). |
| Writes to `%APPDATA%` / `%LOCALAPPDATA%` are kept per package | Fine within the package. All the applications share one package, so they still see each other's settings (`%APPDATA%\UltraCanvas`, `%APPDATA%\ultraos`). They read what an unpackaged copy wrote before. |

Two more points:

- **Elevation.** UltraFiler's *Delete as administrator* restarts its own
  `.exe` with `runas`. A packaged program can do that only with the
  restricted capability `allowElevation`. Microsoft grants that capability
  to Store apps only on request, with a written justification, so the
  manifest does not declare it unless asked: `MSIX_ALLOW_ELEVATION=1`
  (`make_msix_layout.py --allow-elevation`), for a sideloaded or enterprise
  package. Without it, `ElevatedFileOperations::IsAvailable()` is false in
  the package, so the Filer does not offer the command. A permission error
  then ends with *Skip*, as on the platforms without the retry.
  `OS/MSWindows/UltraCanvasWindowsPackage.h` reads the installed
  `AppxManifest.xml` to tell. Whether `runas` works in a package that does
  declare it has not been tried on Windows yet.
- **Non-ASCII file names.** When a file type association opens a file,
  Windows passes the file to the application as its first argument, which a
  MinGW program reads as a narrow `argv` in the active code page. Texter and
  UltraViewer embed the framework's manifest with the UTF-8 code page
  (`ultracanvas_embed_windows_manifest`), so a Thai or CJK name arrives
  intact. Windows honours that manifest from Windows 10 1903 on, which is
  why the package's minimum Windows is 1903 (`--min-version 10.0.18362.0`).

## What is in the package

`scripts/make_msix_layout.py` builds the package layout from `dist/`:

- **Everything in `dist/`**, except `uc-diagnose.bat` / `.ps1`. Those start an
  `.exe` from its own folder, and Windows does not allow that inside
  `C:\Program Files\WindowsApps`.
- **`AppxManifest.xml`**: the identity, and one `<Application>` (one Start
  menu entry) for each application. Which programs are applications follows
  the installer's Start menu rule (`scripts/build-windows-installer.sh`), so
  the two list the same programs:
  - a program with a desktop entry (`Apps/*/*.desktop`) is one, under the
    entry's `Name=`, with its `Comment=` as the description and its `Icon=`
    from `media/appicon/`;
  - a GUI program without a desktop entry is one under its own name, with
    the icon CMake embeds in it;
  - a console program without a desktop entry (`ultramsg`, `videofx`) is a
    command-line tool and is not one, and neither is UltraCanvasShellGuard.

  A program without an entry still ships in the package.
- **File associations** for Texter (text and source code) and UltraViewer
  (images, video, audio, PDF, e-books, `.ucd`). These put the applications in
  Explorer's *Open with* list, the way `package-macos.sh` declares their
  document types on macOS. The package never makes them the default; only
  the user does. A package names file types by extension, not by MIME type,
  so `FILE_TYPES` in the script spells them out. Windows refuses some
  extensions in a package (`.bat`, `.cmd`, `.js`, `.ps1` and others that run
  code), so they are left out.
- **`Assets/`**: the Start menu, taskbar and Store logos, rendered from
  `media/appicon/` (the same PNGs CMake embeds in each `.exe`). They come in
  each display scale (`scale-100` to `scale-400`) and at each exact taskbar
  size (`targetsize-16` to `-256`). The exact-size icons also come in
  `altform-unplated` versions, so the taskbar draws the icon itself and not
  the icon on an accent-coloured square.
- **`resources.pri`**: built by `makepri`. It tells Windows which of those
  files to draw at which size.

The whole suite is one package, because the applications share the same
hundreds of DLLs. A package per application would carry its own copy of all
of them. The macOS suite folder was made one shared folder for the same
reason (see *Packaging a new app for macOS* in `AGENTS.md`). The exception is
an application published in the Store as a product of its own, which
`--app` cuts out with only what it loads (*One application on its own*
above); it is never a replacement for the suite package.

### Adding an application

Nothing to do here. A new application with a desktop entry, or built as a
GUI program, gets its Start menu entry in the package as it does in the
installer. The Application Id is the `.exe` name with everything but letters
and digits removed, so `UOS-Settings` becomes `UOSSettings`, and the script
refuses two programs that end up with the same Id. Opening file types from
Explorer is the one thing to add by hand, in `FILE_TYPES`.

### Checking a manifest without Windows

`makeappx` runs only on Windows. Microsoft's open-source
[MSIX SDK](https://github.com/microsoft/msix-packaging) builds a `makemsix`
on Linux and macOS that validates `AppxManifest.xml` against the same
schemas. Build it with `./makelinux.sh --pack --skip-tests`. It needs ICU,
and CMake 3.29 or newer. Run it on a layout from `make_msix_layout.py`:

```bash
python3 scripts/make_msix_layout.py --dist dist --layout /tmp/layout \
    --pri-root /tmp/pri --pri-config /tmp/priconfig.xml --version 0.9.347 \
    --arch x64 --identity-name ULTRAOSDevelopment.UltraCanvas \
    --publisher "CN=Test" --publisher-display-name Test --unsigned-test
LD_LIBRARY_PATH=<sdk>/.vs/lib <sdk>/.vs/bin/makemsix pack -d /tmp/layout -p /tmp/t.msix
```

A manifest that breaks the schema fails here with the line and the rule it
broke, for example an Application Id with a `-` in it.
